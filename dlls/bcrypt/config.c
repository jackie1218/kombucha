/*
 * CNG Configuration & Provider Resolution (bcrypt.dll)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "bcrypt.h"
#include "ncrypt.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcrypt);

struct cfg_property
{
    WCHAR *name;
    BYTE  *value;
    ULONG  value_len;
};

struct cfg_function
{
    ULONG  iface;
    WCHAR *name;
    ULONG  flags;
    WCHAR **providers;
    ULONG  provider_count;
    struct cfg_property *props;
    ULONG  prop_count;
};

struct cfg_context
{
    ULONG  table;
    WCHAR *name;
    ULONG  flags;
    struct cfg_function *funcs;
    ULONG  func_count;
};

struct cfg_iface_reg
{
    ULONG  iface;
    ULONG  flags;
    WCHAR **funcs;
    ULONG  func_count;
};

struct cfg_image_reg
{
    WCHAR *image;
    struct cfg_iface_reg *ifaces;
    ULONG  iface_count;
};

struct cfg_provider
{
    WCHAR *name;
    WCHAR **aliases;
    ULONG  alias_count;
    BOOL   has_um;
    struct cfg_image_reg um;
    BOOL   has_km;
    struct cfg_image_reg km;
};

static CRITICAL_SECTION cfg_cs;
static CRITICAL_SECTION_DEBUG cfg_cs_debug =
{
    0, 0, &cfg_cs,
    { &cfg_cs_debug.ProcessLocksList, &cfg_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": cfg_cs") }
};
static CRITICAL_SECTION cfg_cs = { &cfg_cs_debug, -1, 0, 0, 0, 0 };

static INIT_ONCE cfg_init_once = INIT_ONCE_STATIC_INIT;
static struct cfg_provider *g_providers;
static ULONG g_provider_count;
static struct cfg_context *g_contexts;
static ULONG g_context_count;

static inline ULONG align_ptr_size( ULONG off )
{
    ULONG align = sizeof(void *);
    return (off + align - 1) & ~(align - 1);
}

static inline ULONG wstr_bytes( const WCHAR *s )
{
    return (wcslen( s ) + 1) * sizeof(WCHAR);
}

static BOOL is_valid_table( ULONG table )
{
    return table == CRYPT_LOCAL || table == CRYPT_DOMAIN;
}

static BOOL is_valid_interface( ULONG iface, BOOL allow_zero )
{
    if (allow_zero && !iface) return TRUE;
    if (iface >= BCRYPT_CIPHER_INTERFACE && iface <= BCRYPT_KEY_ENCAPSULATION_INTERFACE) return TRUE;
    if (iface >= NCRYPT_KEY_STORAGE_INTERFACE && iface <= NCRYPT_KEY_PROTECTION_INTERFACE) return TRUE;
    return FALSE;
}

static BOOL is_nonempty_str( const WCHAR *s )
{
    return s != NULL && s[0] != 0;
}

static NTSTATUS alloc_config_buffer( ULONG required, ULONG size_query_min, ULONG *pcb, void **ppbuf, BYTE **out )
{
    BYTE *buf;

    if (!pcb) return STATUS_INVALID_PARAMETER;

    if (!ppbuf)
    {
        *pcb = (required < size_query_min) ? size_query_min : required;
        *out = NULL;
        return STATUS_SUCCESS;
    }

    if (*ppbuf)
    {
        if (*pcb < required)
        {
            *pcb = required;
            return STATUS_BUFFER_TOO_SMALL;
        }
        *pcb = required;
        *out = *ppbuf;
        return STATUS_SUCCESS;
    }

    if (!(buf = calloc( 1, required ? required : 1 ))) return STATUS_NO_MEMORY;
    *ppbuf = buf;
    *pcb = required;
    *out = buf;
    return STATUS_SUCCESS;
}

static struct cfg_provider *add_provider_entry( const WCHAR *name, const WCHAR *um_image )
{
    struct cfg_provider *tmp, *p;

    if (!(tmp = realloc( g_providers, (g_provider_count + 1) * sizeof(*tmp) ))) return NULL;
    g_providers = tmp;
    p = &g_providers[g_provider_count++];
    memset( p, 0, sizeof(*p) );
    p->name = wcsdup( name );
    if (um_image)
    {
        p->has_um = TRUE;
        p->um.image = wcsdup( um_image );
    }
    return p;
}

static void add_provider_iface( struct cfg_provider *p, BOOL km, ULONG iface, const LPCWSTR *funcs, ULONG count )
{
    struct cfg_image_reg *img = km ? &p->km : &p->um;
    struct cfg_iface_reg *tmp, *ir;
    ULONG i;

    if (!(tmp = realloc( img->ifaces, (img->iface_count + 1) * sizeof(*tmp) ))) return;
    img->ifaces = tmp;
    ir = &img->ifaces[img->iface_count++];
    ir->iface = iface;
    ir->flags = 0;
    ir->func_count = count;
    ir->funcs = count ? calloc( count, sizeof(WCHAR *) ) : NULL;
    for (i = 0; i < count; i++)
        ir->funcs[i] = wcsdup( funcs[i] );
}

static struct cfg_context *add_context_entry( ULONG table, const WCHAR *name )
{
    struct cfg_context *tmp, *c;

    if (!(tmp = realloc( g_contexts, (g_context_count + 1) * sizeof(*tmp) ))) return NULL;
    g_contexts = tmp;
    c = &g_contexts[g_context_count++];
    memset( c, 0, sizeof(*c) );
    c->table = table;
    c->name = wcsdup( name );
    return c;
}

static struct cfg_function *find_context_func( struct cfg_context *ctx, ULONG iface, const WCHAR *func )
{
    ULONG i;
    for (i = 0; i < ctx->func_count; i++)
    {
        if (ctx->funcs[i].iface == iface && !wcsicmp( ctx->funcs[i].name, func ))
            return &ctx->funcs[i];
    }
    return NULL;
}

static struct cfg_function *add_context_func( struct cfg_context *ctx, ULONG iface, const WCHAR *func,
                                              ULONG pos, const WCHAR *default_prov )
{
    struct cfg_function *tmp, *f;
    ULONG idx;

    if ((f = find_context_func( ctx, iface, func ))) return f;

    if (!(tmp = realloc( ctx->funcs, (ctx->func_count + 1) * sizeof(*tmp) ))) return NULL;
    ctx->funcs = tmp;

    if (pos == CRYPT_PRIORITY_TOP) idx = 0;
    else if (pos == CRYPT_PRIORITY_BOTTOM || pos >= ctx->func_count) idx = ctx->func_count;
    else idx = pos;

    if (idx < ctx->func_count)
        memmove( &ctx->funcs[idx + 1], &ctx->funcs[idx], (ctx->func_count - idx) * sizeof(*tmp) );
    ctx->func_count++;

    f = &ctx->funcs[idx];
    memset( f, 0, sizeof(*f) );
    f->iface = iface;
    f->name = wcsdup( func );
    if (default_prov)
    {
        f->providers = malloc( sizeof(WCHAR *) );
        f->providers[0] = wcsdup( default_prov );
        f->provider_count = 1;
    }
    return f;
}

static void add_func_provider_entry( struct cfg_function *f, const WCHAR *provider, ULONG pos )
{
    WCHAR **tmp;
    ULONG i, idx;

    for (i = 0; i < f->provider_count; i++)
        if (!wcsicmp( f->providers[i], provider )) return;

    if (!(tmp = realloc( f->providers, (f->provider_count + 1) * sizeof(WCHAR *) ))) return;
    f->providers = tmp;

    if (pos == CRYPT_PRIORITY_TOP) idx = 0;
    else if (pos == CRYPT_PRIORITY_BOTTOM || pos >= f->provider_count) idx = f->provider_count;
    else idx = pos;

    if (idx < f->provider_count)
        memmove( &f->providers[idx + 1], &f->providers[idx], (f->provider_count - idx) * sizeof(WCHAR *) );
    f->providers[idx] = wcsdup( provider );
    f->provider_count++;
}

static BOOL CALLBACK init_default_config( INIT_ONCE *once, void *param, void **context )
{
    static const LPCWSTR cipher_funcs[] =
    {
        L"AES", L"3DES", L"3DES_112", L"DES", L"DESX", L"RC2", L"RC4", L"XTS-AES", L"CHACHA20_POLY1305"
    };
    static const LPCWSTR hash_funcs[] =
    {
        L"SHA1", L"SHA256", L"SHA384", L"SHA512", L"MD2", L"MD4", L"MD5",
        L"AES-GMAC", L"AES-CMAC", L"SHA3-256", L"SHA3-384", L"SHA3-512",
        L"CSHAKE128", L"CSHAKE256", L"KMAC128", L"KMAC256", L"SHAKE128", L"SHAKE256"
    };
    static const LPCWSTR asym_funcs[] = { L"RSA" };
    static const LPCWSTR sa_funcs[] = { L"DH", L"ECDH", L"ECDH_P256", L"ECDH_P384", L"ECDH_P521" };
    static const LPCWSTR sig_funcs[] =
    {
        L"RSA_SIGN", L"DSA", L"ECDSA", L"ECDSA_P256", L"ECDSA_P384", L"ECDSA_P521",
        L"ML-DSA", L"Composite-ML-DSA"
    };
    static const LPCWSTR rng_funcs[] = { L"RNG", L"FIPS186DSARNG", L"DUALECRNG" };
    static const LPCWSTR kdf_funcs[] =
    {
        L"SP800_108_CTR_HMAC", L"SP800_56A_CONCAT", L"PBKDF2",
        L"CAPI_KDF", L"TLS1_1_KDF", L"TLS1_2_KDF", L"HKDF"
    };
    static const LPCWSTR kem_funcs[] = { L"ML-KEM", L"Composite-ML-KEM" };
    static const LPCWSTR ksp_funcs[] = { L"KEY_STORAGE" };
    static const LPCWSTR prot_funcs[] = { L"KEY_PROTECTION" };
    static const LPCWSTR ssl_prov_funcs[] = { L"SSL" };
    static const LPCWSTR ssl_cipher_suites[] =
    {
        L"TLS_AES_256_GCM_SHA384",
        L"TLS_AES_128_GCM_SHA256",
        L"TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384",
        L"TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256",
        L"TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384",
        L"TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256",
        L"TLS_DHE_RSA_WITH_AES_256_GCM_SHA384",
        L"TLS_DHE_RSA_WITH_AES_128_GCM_SHA256",
        L"TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384",
        L"TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256",
        L"TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA384",
        L"TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256",
        L"TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA",
        L"TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA",
        L"TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA",
        L"TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA",
        L"TLS_RSA_WITH_AES_256_GCM_SHA384",
        L"TLS_RSA_WITH_AES_128_GCM_SHA256",
        L"TLS_RSA_WITH_AES_256_CBC_SHA256",
        L"TLS_RSA_WITH_AES_128_CBC_SHA256",
        L"TLS_RSA_WITH_AES_256_CBC_SHA",
        L"TLS_RSA_WITH_AES_128_CBC_SHA",
    };
    static const LPCWSTR ssl_sig_algs[] =
    {
        L"RSA/SHA256", L"RSA/SHA384", L"RSA/SHA512",
        L"ECDSA/SHA256", L"ECDSA/SHA384", L"ECDSA/SHA512",
        L"RSA/SHA1", L"ECDSA/SHA1",
    };
    struct cfg_provider *prim, *ksp, *ssl_prov;
    struct cfg_context *def_ctx, *ssl_ctx;
    ULONG i;

    prim = add_provider_entry( MS_PRIMITIVE_PROVIDER, L"bcryptprimitives.dll" );
    if (prim)
    {
        add_provider_iface( prim, FALSE, BCRYPT_CIPHER_INTERFACE, cipher_funcs, ARRAY_SIZE(cipher_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_HASH_INTERFACE, hash_funcs, ARRAY_SIZE(hash_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_ASYMMETRIC_ENCRYPTION_INTERFACE, asym_funcs, ARRAY_SIZE(asym_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_SECRET_AGREEMENT_INTERFACE, sa_funcs, ARRAY_SIZE(sa_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_SIGNATURE_INTERFACE, sig_funcs, ARRAY_SIZE(sig_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_RNG_INTERFACE, rng_funcs, ARRAY_SIZE(rng_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_KEY_DERIVATION_INTERFACE, kdf_funcs, ARRAY_SIZE(kdf_funcs) );
        add_provider_iface( prim, FALSE, BCRYPT_KEY_ENCAPSULATION_INTERFACE, kem_funcs, ARRAY_SIZE(kem_funcs) );
    }

    ksp = add_provider_entry( L"Microsoft Software Key Storage Provider", L"ncrypt.dll" );
    if (ksp)
    {
        add_provider_iface( ksp, FALSE, NCRYPT_KEY_STORAGE_INTERFACE, ksp_funcs, ARRAY_SIZE(ksp_funcs) );
        add_provider_iface( ksp, FALSE, NCRYPT_KEY_PROTECTION_INTERFACE, prot_funcs, ARRAY_SIZE(prot_funcs) );
    }

    ssl_prov = add_provider_entry( L"Microsoft SSL Protocol Provider", L"ncrypt.dll" );
    if (ssl_prov)
    {
        add_provider_iface( ssl_prov, FALSE, NCRYPT_SCHANNEL_INTERFACE, ssl_prov_funcs, ARRAY_SIZE(ssl_prov_funcs) );
    }

    def_ctx = add_context_entry( CRYPT_LOCAL, L"Default" );
    if (def_ctx)
    {
        for (i = 0; i < ARRAY_SIZE(cipher_funcs); i++)
            add_context_func( def_ctx, BCRYPT_CIPHER_INTERFACE, cipher_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(hash_funcs); i++)
            add_context_func( def_ctx, BCRYPT_HASH_INTERFACE, hash_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(asym_funcs); i++)
            add_context_func( def_ctx, BCRYPT_ASYMMETRIC_ENCRYPTION_INTERFACE, asym_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(sa_funcs); i++)
            add_context_func( def_ctx, BCRYPT_SECRET_AGREEMENT_INTERFACE, sa_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(sig_funcs); i++)
            add_context_func( def_ctx, BCRYPT_SIGNATURE_INTERFACE, sig_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(rng_funcs); i++)
            add_context_func( def_ctx, BCRYPT_RNG_INTERFACE, rng_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(kdf_funcs); i++)
            add_context_func( def_ctx, BCRYPT_KEY_DERIVATION_INTERFACE, kdf_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        for (i = 0; i < ARRAY_SIZE(kem_funcs); i++)
            add_context_func( def_ctx, BCRYPT_KEY_ENCAPSULATION_INTERFACE, kem_funcs[i], CRYPT_PRIORITY_BOTTOM, MS_PRIMITIVE_PROVIDER );
        add_context_func( def_ctx, NCRYPT_KEY_STORAGE_INTERFACE, L"KEY_STORAGE", CRYPT_PRIORITY_BOTTOM,
                          L"Microsoft Software Key Storage Provider" );
        add_context_func( def_ctx, NCRYPT_KEY_PROTECTION_INTERFACE, L"KEY_PROTECTION", CRYPT_PRIORITY_BOTTOM,
                          L"Microsoft Software Key Storage Provider" );
    }

    ssl_ctx = add_context_entry( CRYPT_LOCAL, L"SSL" );
    if (ssl_ctx)
    {
        for (i = 0; i < ARRAY_SIZE(ssl_cipher_suites); i++)
            add_context_func( ssl_ctx, NCRYPT_SCHANNEL_INTERFACE, ssl_cipher_suites[i], CRYPT_PRIORITY_BOTTOM,
                              L"Microsoft SSL Protocol Provider" );
        for (i = 0; i < ARRAY_SIZE(ssl_sig_algs); i++)
            add_context_func( ssl_ctx, NCRYPT_SCHANNEL_SIGNATURE_INTERFACE, ssl_sig_algs[i], CRYPT_PRIORITY_BOTTOM,
                              L"Microsoft SSL Protocol Provider" );
    }

    return TRUE;
}

static void ensure_config_init( void )
{
    InitOnceExecuteOnce( &cfg_init_once, init_default_config, NULL, NULL );
}

static struct cfg_context *find_context( ULONG table, const WCHAR *name )
{
    ULONG i;
    for (i = 0; i < g_context_count; i++)
    {
        if (g_contexts[i].table == table && !wcsicmp( g_contexts[i].name, name ))
            return &g_contexts[i];
    }
    return NULL;
}

static struct cfg_provider *find_provider( const WCHAR *name )
{
    ULONG i, j;
    for (i = 0; i < g_provider_count; i++)
    {
        if (!wcsicmp( g_providers[i].name, name )) return &g_providers[i];
        for (j = 0; j < g_providers[i].alias_count; j++)
            if (!wcsicmp( g_providers[i].aliases[j], name )) return &g_providers[i];
    }
    return NULL;
}

static void free_image_reg( struct cfg_image_reg *img )
{
    ULONG i, j;
    free( img->image );
    for (i = 0; i < img->iface_count; i++)
    {
        for (j = 0; j < img->ifaces[i].func_count; j++)
            free( img->ifaces[i].funcs[j] );
        free( img->ifaces[i].funcs );
    }
    free( img->ifaces );
    memset( img, 0, sizeof(*img) );
}

static void copy_image_reg( struct cfg_image_reg *dst, const CRYPT_IMAGE_REG *src )
{
    ULONG i, j;
    memset( dst, 0, sizeof(*dst) );
    if (src->pszImage) dst->image = wcsdup( src->pszImage );
    if (src->cInterfaces && src->rgpInterfaces)
    {
        dst->ifaces = calloc( src->cInterfaces, sizeof(*dst->ifaces) );
        dst->iface_count = src->cInterfaces;
        for (i = 0; i < src->cInterfaces; i++)
        {
            const CRYPT_INTERFACE_REG *sir = src->rgpInterfaces[i];
            if (!sir) continue;
            dst->ifaces[i].iface = sir->dwInterface;
            dst->ifaces[i].flags = sir->dwFlags;
            dst->ifaces[i].func_count = sir->cFunctions;
            if (sir->cFunctions && sir->rgpszFunctions)
            {
                dst->ifaces[i].funcs = calloc( sir->cFunctions, sizeof(WCHAR *) );
                for (j = 0; j < sir->cFunctions; j++)
                    dst->ifaces[i].funcs[j] = sir->rgpszFunctions[j] ? wcsdup( sir->rgpszFunctions[j] ) : wcsdup( L"" );
            }
        }
    }
}

NTSTATUS WINAPI BCryptRegisterProvider( LPCWSTR provider, ULONG flags, PCRYPT_PROVIDER_REG reg )
{
    struct cfg_provider *p;
    ULONG i;

    TRACE( "%s, %#lx, %p\n", debugstr_w(provider), flags, reg );

    if (!is_nonempty_str( provider ) || !reg) return STATUS_INVALID_PARAMETER;
    if (flags & ~CRYPT_OVERWRITE) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    p = find_provider( provider );
    if (p && !(flags & CRYPT_OVERWRITE))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_OBJECT_NAME_COLLISION;
    }

    if (p)
    {
        for (i = 0; i < p->alias_count; i++) free( p->aliases[i] );
        free( p->aliases );
        p->aliases = NULL;
        p->alias_count = 0;
        free_image_reg( &p->um );
        free_image_reg( &p->km );
        p->has_um = FALSE;
        p->has_km = FALSE;
    }
    else if (!(p = add_provider_entry( provider, NULL )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NO_MEMORY;
    }

    if (reg->cAliases && reg->rgpszAliases)
    {
        p->aliases = calloc( reg->cAliases, sizeof(WCHAR *) );
        p->alias_count = reg->cAliases;
        for (i = 0; i < reg->cAliases; i++)
            p->aliases[i] = reg->rgpszAliases[i] ? wcsdup( reg->rgpszAliases[i] ) : wcsdup( L"" );
    }
    if (reg->pUM)
    {
        p->has_um = TRUE;
        copy_image_reg( &p->um, reg->pUM );
    }
    if (reg->pKM)
    {
        p->has_km = TRUE;
        copy_image_reg( &p->km, reg->pKM );
    }

    LeaveCriticalSection( &cfg_cs );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BCryptUnregisterProvider( LPCWSTR provider )
{
    ULONG i, j;

    TRACE( "%s\n", debugstr_w(provider) );

    if (!is_nonempty_str( provider )) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    for (i = 0; i < g_provider_count; i++)
    {
        if (!wcsicmp( g_providers[i].name, provider ))
        {
            free( g_providers[i].name );
            for (j = 0; j < g_providers[i].alias_count; j++) free( g_providers[i].aliases[j] );
            free( g_providers[i].aliases );
            free_image_reg( &g_providers[i].um );
            free_image_reg( &g_providers[i].km );
            if (i + 1 < g_provider_count)
                memmove( &g_providers[i], &g_providers[i + 1], (g_provider_count - i - 1) * sizeof(*g_providers) );
            g_provider_count--;
            LeaveCriticalSection( &cfg_cs );
            return STATUS_SUCCESS;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BCryptAddContextFunction( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func, ULONG pos )
{
    struct cfg_context *ctx;

    TRACE( "%#lx, %s, %#lx, %s, %lu\n", table, debugstr_w(ctx_name), iface, debugstr_w(func), pos );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ))
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    add_context_func( ctx, iface, func, pos, NULL );
    LeaveCriticalSection( &cfg_cs );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BCryptRemoveContextFunction( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func )
{
    struct cfg_context *ctx;
    ULONG i, j;

    TRACE( "%#lx, %s, %#lx, %s\n", table, debugstr_w(ctx_name), iface, debugstr_w(func) );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ))
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    for (i = 0; i < ctx->func_count; i++)
    {
        if (ctx->funcs[i].iface == iface && !wcsicmp( ctx->funcs[i].name, func ))
        {
            free( ctx->funcs[i].name );
            for (j = 0; j < ctx->funcs[i].provider_count; j++) free( ctx->funcs[i].providers[j] );
            free( ctx->funcs[i].providers );
            for (j = 0; j < ctx->funcs[i].prop_count; j++)
            {
                free( ctx->funcs[i].props[j].name );
                free( ctx->funcs[i].props[j].value );
            }
            free( ctx->funcs[i].props );
            if (i + 1 < ctx->func_count)
                memmove( &ctx->funcs[i], &ctx->funcs[i + 1], (ctx->func_count - i - 1) * sizeof(*ctx->funcs) );
            ctx->func_count--;
            LeaveCriticalSection( &cfg_cs );
            return STATUS_SUCCESS;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BCryptAddContextFunctionProvider( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                  LPCWSTR provider, ULONG pos )
{
    struct cfg_context *ctx;
    struct cfg_function *f;

    TRACE( "%#lx, %s, %#lx, %s, %s, %lu\n", table, debugstr_w(ctx_name), iface, debugstr_w(func),
           debugstr_w(provider), pos );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ) || !is_nonempty_str( provider ))
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }
    if (!(f = find_context_func( ctx, iface, func )))
        f = add_context_func( ctx, iface, func, CRYPT_PRIORITY_BOTTOM, NULL );
    if (f) add_func_provider_entry( f, provider, pos );

    LeaveCriticalSection( &cfg_cs );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BCryptRemoveContextFunctionProvider( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                     LPCWSTR provider )
{
    struct cfg_context *ctx;
    struct cfg_function *f;
    ULONG i;

    TRACE( "%#lx, %s, %#lx, %s, %s\n", table, debugstr_w(ctx_name), iface, debugstr_w(func), debugstr_w(provider) );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ) || !is_nonempty_str( provider ))
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )) || !(f = find_context_func( ctx, iface, func )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    for (i = 0; i < f->provider_count; i++)
    {
        if (!wcsicmp( f->providers[i], provider ))
        {
            free( f->providers[i] );
            if (i + 1 < f->provider_count)
                memmove( &f->providers[i], &f->providers[i + 1], (f->provider_count - i - 1) * sizeof(WCHAR *) );
            f->provider_count--;
            LeaveCriticalSection( &cfg_cs );
            return STATUS_SUCCESS;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BCryptSetContextFunctionProperty( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                  LPCWSTR prop, ULONG value_len, PUCHAR value )
{
    struct cfg_context *ctx;
    struct cfg_function *f;
    struct cfg_property *p = NULL, *tmp;
    ULONG i;

    TRACE( "%#lx, %s, %#lx, %s, %s, %lu, %p\n", table, debugstr_w(ctx_name), iface,
           debugstr_w(func), debugstr_w(prop), value_len, value );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) || !is_valid_interface( iface, FALSE ) ||
        !is_nonempty_str( func ) || !is_nonempty_str( prop ))
        return STATUS_INVALID_PARAMETER;
    if (value_len && !value) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )) || !(f = find_context_func( ctx, iface, func )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    for (i = 0; i < f->prop_count; i++)
    {
        if (!wcsicmp( f->props[i].name, prop ))
        {
            p = &f->props[i];
            break;
        }
    }

    if (!value || !value_len)
    {
        if (p)
        {
            free( p->name );
            free( p->value );
            if (i + 1 < f->prop_count)
                memmove( &f->props[i], &f->props[i + 1], (f->prop_count - i - 1) * sizeof(*f->props) );
            f->prop_count--;
        }
        LeaveCriticalSection( &cfg_cs );
        return STATUS_SUCCESS;
    }

    if (!p)
    {
        if (!(tmp = realloc( f->props, (f->prop_count + 1) * sizeof(*tmp) )))
        {
            LeaveCriticalSection( &cfg_cs );
            return STATUS_NO_MEMORY;
        }
        f->props = tmp;
        p = &f->props[f->prop_count++];
        p->name = wcsdup( prop );
        p->value = NULL;
        p->value_len = 0;
    }

    free( p->value );
    p->value = malloc( value_len );
    if (!p->value)
    {
        p->value_len = 0;
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NO_MEMORY;
    }
    memcpy( p->value, value, value_len );
    p->value_len = value_len;

    LeaveCriticalSection( &cfg_cs );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BCryptEnumRegisteredProviders( ULONG *pcbBuffer, PCRYPT_PROVIDERS *ppBuffer )
{
    ULONG i, off, required;
    BYTE *buf = NULL;
    CRYPT_PROVIDERS *out;
    NTSTATUS status;

    TRACE( "%p, %p\n", pcbBuffer, ppBuffer );

    if (!pcbBuffer) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    off = align_ptr_size( sizeof(CRYPT_PROVIDERS) );
    off += g_provider_count * sizeof(PWSTR);
    for (i = 0; i < g_provider_count; i++)
        off += wstr_bytes( g_providers[i].name );
    required = off;

    status = alloc_config_buffer( required, 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        WCHAR **ptrs;
        BYTE *str_ptr;

        out = (CRYPT_PROVIDERS *)buf;
        out->cProviders = g_provider_count;
        off = align_ptr_size( sizeof(CRYPT_PROVIDERS) );
        ptrs = (WCHAR **)(buf + off);
        out->rgpszProviders = g_provider_count ? ptrs : NULL;
        str_ptr = (BYTE *)(ptrs + g_provider_count);

        for (i = 0; i < g_provider_count; i++)
        {
            ULONG len = wstr_bytes( g_providers[i].name );
            ptrs[i] = (WCHAR *)str_ptr;
            memcpy( str_ptr, g_providers[i].name, len );
            str_ptr += len;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptEnumContexts( ULONG table, ULONG *pcbBuffer, PCRYPT_CONTEXTS *ppBuffer )
{
    ULONG i, count = 0, off, required;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%#lx, %p, %p\n", table, pcbBuffer, ppBuffer );

    if (!is_valid_table( table ) || !pcbBuffer) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    off = align_ptr_size( sizeof(CRYPT_CONTEXTS) );
    for (i = 0; i < g_context_count; i++)
    {
        if (g_contexts[i].table != table) continue;
        count++;
        off += sizeof(PWSTR);
    }
    for (i = 0; i < g_context_count; i++)
    {
        if (g_contexts[i].table != table) continue;
        off += wstr_bytes( g_contexts[i].name );
    }
    required = off;

    status = alloc_config_buffer( required, 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_CONTEXTS *out = (CRYPT_CONTEXTS *)buf;
        WCHAR **ptrs;
        BYTE *str_ptr;
        ULONG idx = 0;

        out->cContexts = count;
        off = align_ptr_size( sizeof(CRYPT_CONTEXTS) );
        ptrs = (WCHAR **)(buf + off);
        out->rgpszContexts = count ? ptrs : NULL;
        str_ptr = (BYTE *)(ptrs + count);

        for (i = 0; i < g_context_count; i++)
        {
            ULONG len;
            if (g_contexts[i].table != table) continue;
            len = wstr_bytes( g_contexts[i].name );
            ptrs[idx++] = (WCHAR *)str_ptr;
            memcpy( str_ptr, g_contexts[i].name, len );
            str_ptr += len;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptEnumContextFunctions( ULONG table, const WCHAR *ctx_name, ULONG iface, ULONG *buflen,
                                            CRYPT_CONTEXT_FUNCTIONS **buffer )
{
    struct cfg_context *ctx;
    ULONG i, count = 0, off, required;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%#lx, %s, %#lx, %p, %p\n", table, debugstr_w(ctx_name), iface, buflen, buffer );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !buflen)
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    off = align_ptr_size( sizeof(CRYPT_CONTEXT_FUNCTIONS) );
    for (i = 0; i < ctx->func_count; i++)
    {
        if (ctx->funcs[i].iface != iface) continue;
        count++;
        off += sizeof(WCHAR *);
    }
    for (i = 0; i < ctx->func_count; i++)
    {
        if (ctx->funcs[i].iface != iface) continue;
        off += wstr_bytes( ctx->funcs[i].name );
    }
    required = off;

    status = alloc_config_buffer( required, 0, buflen, (void **)buffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_CONTEXT_FUNCTIONS *out = (CRYPT_CONTEXT_FUNCTIONS *)buf;
        WCHAR **ptrs;
        BYTE *str_ptr;
        ULONG idx = 0;

        out->cFunctions = count;
        off = align_ptr_size( sizeof(CRYPT_CONTEXT_FUNCTIONS) );
        ptrs = (WCHAR **)(buf + off);
        out->rgpszFunctions = count ? ptrs : NULL;
        str_ptr = (BYTE *)(ptrs + count);

        for (i = 0; i < ctx->func_count; i++)
        {
            ULONG len;
            if (ctx->funcs[i].iface != iface) continue;
            len = wstr_bytes( ctx->funcs[i].name );
            ptrs[idx++] = (WCHAR *)str_ptr;
            memcpy( str_ptr, ctx->funcs[i].name, len );
            str_ptr += len;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptEnumContextFunctionProviders( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                    ULONG *pcbBuffer, PCRYPT_CONTEXT_FUNCTION_PROVIDERS *ppBuffer )
{
    struct cfg_context *ctx;
    struct cfg_function *f;
    ULONG i, off, required;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%#lx, %s, %#lx, %s, %p, %p\n", table, debugstr_w(ctx_name), iface, debugstr_w(func), pcbBuffer, ppBuffer );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ) || !pcbBuffer)
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )) || !(f = find_context_func( ctx, iface, func )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    off = align_ptr_size( sizeof(CRYPT_CONTEXT_FUNCTION_PROVIDERS) );
    off += f->provider_count * sizeof(PWSTR);
    for (i = 0; i < f->provider_count; i++)
        off += wstr_bytes( f->providers[i] );
    required = off;

    status = alloc_config_buffer( required, 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_CONTEXT_FUNCTION_PROVIDERS *out = (CRYPT_CONTEXT_FUNCTION_PROVIDERS *)buf;
        WCHAR **ptrs;
        BYTE *str_ptr;

        out->cProviders = f->provider_count;
        off = align_ptr_size( sizeof(CRYPT_CONTEXT_FUNCTION_PROVIDERS) );
        ptrs = (WCHAR **)(buf + off);
        out->rgpszProviders = f->provider_count ? ptrs : NULL;
        str_ptr = (BYTE *)(ptrs + f->provider_count);

        for (i = 0; i < f->provider_count; i++)
        {
            ULONG len = wstr_bytes( f->providers[i] );
            ptrs[i] = (WCHAR *)str_ptr;
            memcpy( str_ptr, f->providers[i], len );
            str_ptr += len;
        }
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptQueryContextConfiguration( ULONG table, LPCWSTR ctx_name, ULONG *pcbBuffer,
                                                 PCRYPT_CONTEXT_CONFIG *ppBuffer )
{
    struct cfg_context *ctx;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%#lx, %s, %p, %p\n", table, debugstr_w(ctx_name), pcbBuffer, ppBuffer );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) || !pcbBuffer)
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    status = alloc_config_buffer( sizeof(CRYPT_CONTEXT_CONFIG), 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_CONTEXT_CONFIG *out = (CRYPT_CONTEXT_CONFIG *)buf;
        out->dwFlags = ctx->flags;
        out->dwReserved = 0;
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptQueryContextFunctionConfiguration( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                         ULONG *pcbBuffer, PCRYPT_CONTEXT_FUNCTION_CONFIG *ppBuffer )
{
    struct cfg_context *ctx;
    struct cfg_function *f;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%#lx, %s, %#lx, %s, %p, %p\n", table, debugstr_w(ctx_name), iface, debugstr_w(func), pcbBuffer, ppBuffer );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) ||
        !is_valid_interface( iface, FALSE ) || !is_nonempty_str( func ) || !pcbBuffer)
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )) || !(f = find_context_func( ctx, iface, func )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    status = alloc_config_buffer( sizeof(CRYPT_CONTEXT_FUNCTION_CONFIG), 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_CONTEXT_FUNCTION_CONFIG *out = (CRYPT_CONTEXT_FUNCTION_CONFIG *)buf;
        out->dwFlags = f->flags;
        out->dwReserved = 0;
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

NTSTATUS WINAPI BCryptQueryContextFunctionProperty( ULONG table, LPCWSTR ctx_name, ULONG iface, LPCWSTR func,
                                                    LPCWSTR prop, ULONG *pcbValue, PUCHAR *ppbValue )
{
    struct cfg_context *ctx;
    struct cfg_function *f;
    struct cfg_property *p = NULL;
    BYTE *buf = NULL;
    ULONG i;
    NTSTATUS status;

    TRACE( "%#lx, %s, %#lx, %s, %s, %p, %p\n", table, debugstr_w(ctx_name), iface,
           debugstr_w(func), debugstr_w(prop), pcbValue, ppbValue );

    if (!is_valid_table( table ) || !is_nonempty_str( ctx_name ) || !is_valid_interface( iface, FALSE ) ||
        !is_nonempty_str( func ) || !is_nonempty_str( prop ) || !pcbValue)
        return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( table, ctx_name )) || !(f = find_context_func( ctx, iface, func )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    for (i = 0; i < f->prop_count; i++)
    {
        if (!wcsicmp( f->props[i].name, prop ))
        {
            p = &f->props[i];
            break;
        }
    }

    if (!p)
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    status = alloc_config_buffer( p->value_len, 8, pcbValue, (void **)ppbValue, &buf );
    if (status == STATUS_SUCCESS && buf)
        memcpy( buf, p->value, p->value_len );

    LeaveCriticalSection( &cfg_cs );
    return status;
}

static ULONG calc_image_reg_size( const struct cfg_image_reg *img, ULONG filter_iface, ULONG *match_count )
{
    ULONG i, j, count = 0, sz = 0;

    for (i = 0; i < img->iface_count; i++)
    {
        if (filter_iface && img->ifaces[i].iface != filter_iface) continue;
        count++;
    }
    *match_count = count;
    if (!count) return 0;

    sz = align_ptr_size( sizeof(CRYPT_IMAGE_REG) );
    sz += count * sizeof(PCRYPT_INTERFACE_REG);
    for (i = 0; i < img->iface_count; i++)
    {
        if (filter_iface && img->ifaces[i].iface != filter_iface) continue;
        sz += align_ptr_size( sizeof(CRYPT_INTERFACE_REG) );
        sz += img->ifaces[i].func_count * sizeof(PWSTR);
    }
    if (img->image) sz += align_ptr_size( wstr_bytes( img->image ) );
    for (i = 0; i < img->iface_count; i++)
    {
        if (filter_iface && img->ifaces[i].iface != filter_iface) continue;
        for (j = 0; j < img->ifaces[i].func_count; j++)
            sz += align_ptr_size( wstr_bytes( img->ifaces[i].funcs[j] ) );
    }
    return sz;
}

static BYTE *pack_image_reg( BYTE *cur, const struct cfg_image_reg *img, ULONG filter_iface,
                             ULONG match_count, CRYPT_IMAGE_REG **out_img )
{
    CRYPT_IMAGE_REG *dst;
    PCRYPT_INTERFACE_REG *iface_ptrs;
    ULONG i, j, idx = 0;

    dst = (CRYPT_IMAGE_REG *)cur;
    *out_img = dst;
    cur += align_ptr_size( sizeof(CRYPT_IMAGE_REG) );

    dst->cInterfaces = match_count;
    iface_ptrs = (PCRYPT_INTERFACE_REG *)cur;
    dst->rgpInterfaces = match_count ? iface_ptrs : NULL;
    cur += match_count * sizeof(PCRYPT_INTERFACE_REG);

    for (i = 0; i < img->iface_count; i++)
    {
        CRYPT_INTERFACE_REG *ir;
        if (filter_iface && img->ifaces[i].iface != filter_iface) continue;
        ir = (CRYPT_INTERFACE_REG *)cur;
        iface_ptrs[idx++] = ir;
        cur += align_ptr_size( sizeof(CRYPT_INTERFACE_REG) );
        ir->dwInterface = img->ifaces[i].iface;
        ir->dwFlags = img->ifaces[i].flags;
        ir->cFunctions = img->ifaces[i].func_count;
        ir->rgpszFunctions = ir->cFunctions ? (PWSTR *)cur : NULL;
        cur += ir->cFunctions * sizeof(PWSTR);
    }

    if (img->image)
    {
        ULONG len = wstr_bytes( img->image );
        dst->pszImage = (PWSTR)cur;
        memcpy( cur, img->image, len );
        cur += align_ptr_size( len );
    }
    else dst->pszImage = NULL;

    idx = 0;
    for (i = 0; i < img->iface_count; i++)
    {
        CRYPT_INTERFACE_REG *ir;
        if (filter_iface && img->ifaces[i].iface != filter_iface) continue;
        ir = iface_ptrs[idx++];
        for (j = 0; j < img->ifaces[i].func_count; j++)
        {
            ULONG len = wstr_bytes( img->ifaces[i].funcs[j] );
            ir->rgpszFunctions[j] = (PWSTR)cur;
            memcpy( cur, img->ifaces[i].funcs[j], len );
            cur += align_ptr_size( len );
        }
    }
    return cur;
}

NTSTATUS WINAPI BCryptQueryProviderRegistration( LPCWSTR provider, ULONG mode, ULONG iface,
                                                 ULONG *pcbBuffer, PCRYPT_PROVIDER_REG *ppBuffer )
{
    struct cfg_provider *p;
    BOOL want_um, want_km;
    ULONG um_matches = 0, km_matches = 0, um_sz = 0, km_sz = 0;
    ULONG i, required;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%s, %#lx, %#lx, %p, %p\n", debugstr_w(provider), mode, iface, pcbBuffer, ppBuffer );

    if (!is_nonempty_str( provider ) || !pcbBuffer) return STATUS_INVALID_PARAMETER;
    if (mode < CRYPT_UM || mode > CRYPT_ANY) return STATUS_INVALID_PARAMETER;
    if (!is_valid_interface( iface, TRUE )) return STATUS_INVALID_PARAMETER;

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(p = find_provider( provider )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    want_um = (mode == CRYPT_UM || mode == CRYPT_MM || mode == CRYPT_ANY) && p->has_um;
    want_km = (mode == CRYPT_KM || mode == CRYPT_MM || mode == CRYPT_ANY) && p->has_km;

    if (want_um) um_sz = calc_image_reg_size( &p->um, iface, &um_matches );
    if (want_km) km_sz = calc_image_reg_size( &p->km, iface, &km_matches );

    if (mode == CRYPT_MM && (!um_matches || !km_matches))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }
    if (!um_matches && !km_matches)
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    required = align_ptr_size( sizeof(CRYPT_PROVIDER_REG) );
    required += p->alias_count * sizeof(PWSTR);
    for (i = 0; i < p->alias_count; i++)
        required += align_ptr_size( wstr_bytes( p->aliases[i] ) );
    required += um_sz + km_sz;

    status = alloc_config_buffer( required, 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_PROVIDER_REG *out = (CRYPT_PROVIDER_REG *)buf;
        BYTE *cur = buf + align_ptr_size( sizeof(CRYPT_PROVIDER_REG) );

        out->cAliases = p->alias_count;
        out->rgpszAliases = p->alias_count ? (PWSTR *)cur : NULL;
        cur += p->alias_count * sizeof(PWSTR);
        for (i = 0; i < p->alias_count; i++)
        {
            ULONG len = wstr_bytes( p->aliases[i] );
            out->rgpszAliases[i] = (PWSTR)cur;
            memcpy( cur, p->aliases[i], len );
            cur += align_ptr_size( len );
        }

        if (um_matches) cur = pack_image_reg( cur, &p->um, iface, um_matches, &out->pUM );
        else out->pUM = NULL;

        if (km_matches) cur = pack_image_reg( cur, &p->km, iface, km_matches, &out->pKM );
        else out->pKM = NULL;
    }

    LeaveCriticalSection( &cfg_cs );
    return status;
}

struct resolved_item
{
    ULONG iface;
    const WCHAR *func;
    const WCHAR *provider;
    const WCHAR *um_image;
    const WCHAR *km_image;
    const struct cfg_property *props;
    ULONG prop_count;
};

static BOOL provider_supports( const struct cfg_provider *p, ULONG mode, ULONG iface, const WCHAR *func,
                               const WCHAR **um_image, const WCHAR **km_image )
{
    BOOL um_ok = FALSE, km_ok = FALSE;
    ULONG i, j;

    *um_image = NULL;
    *km_image = NULL;

    if (p->has_um && (mode == CRYPT_UM || mode == CRYPT_MM))
    {
        for (i = 0; i < p->um.iface_count && !um_ok; i++)
        {
            if (p->um.ifaces[i].iface != iface) continue;
            for (j = 0; j < p->um.ifaces[i].func_count; j++)
            {
                if (!wcsicmp( p->um.ifaces[i].funcs[j], func ))
                {
                    um_ok = TRUE;
                    *um_image = p->um.image;
                    break;
                }
            }
        }
    }

    if (p->has_km && (mode == CRYPT_KM || mode == CRYPT_MM))
    {
        for (i = 0; i < p->km.iface_count && !km_ok; i++)
        {
            if (p->km.ifaces[i].iface != iface) continue;
            for (j = 0; j < p->km.ifaces[i].func_count; j++)
            {
                if (!wcsicmp( p->km.ifaces[i].funcs[j], func ))
                {
                    km_ok = TRUE;
                    *km_image = p->km.image;
                    break;
                }
            }
        }
    }

    if (mode == CRYPT_UM) return um_ok;
    if (mode == CRYPT_KM) return km_ok;
    if (mode == CRYPT_MM) return um_ok && km_ok;
    return FALSE;
}

static BOOL item_exists( const struct resolved_item *items, ULONG count, ULONG iface,
                         const WCHAR *func, const WCHAR *prov, BOOL any_prov )
{
    ULONG i;
    for (i = 0; i < count; i++)
    {
        if (items[i].iface != iface) continue;
        if (wcsicmp( items[i].func, func )) continue;
        if (any_prov || !wcsicmp( items[i].provider, prov )) return TRUE;
    }
    return FALSE;
}

NTSTATUS WINAPI BCryptResolveProviders( LPCWSTR ctx_name, ULONG iface, LPCWSTR func, LPCWSTR provider,
                                        ULONG mode, ULONG flags, ULONG *pcbBuffer, PCRYPT_PROVIDER_REFS *ppBuffer )
{
    struct cfg_context *ctx;
    struct resolved_item *items = NULL, *tmp;
    ULONG item_count = 0, item_cap = 0;
    ULONG i, j, k, required;
    BYTE *buf = NULL;
    NTSTATUS status;

    TRACE( "%s, %#lx, %s, %s, %#lx, %#lx, %p, %p\n", debugstr_w(ctx_name), iface, debugstr_w(func),
           debugstr_w(provider), mode, flags, pcbBuffer, ppBuffer );

    if (!pcbBuffer) return STATUS_INVALID_PARAMETER;
    if (mode < CRYPT_UM || mode > CRYPT_MM) return STATUS_INVALID_PARAMETER; /* CRYPT_ANY rejected */
    if (flags & ~(CRYPT_ALL_FUNCTIONS | CRYPT_ALL_PROVIDERS)) return STATUS_INVALID_PARAMETER;
    if (!is_valid_interface( iface, TRUE )) return STATUS_INVALID_PARAMETER;
    if (ctx_name && !ctx_name[0]) return STATUS_INVALID_PARAMETER;
    if (func && !func[0]) return STATUS_INVALID_PARAMETER;
    if (provider && !provider[0]) return STATUS_INVALID_PARAMETER;

    if (!ctx_name) ctx_name = L"Default";

    ensure_config_init();
    EnterCriticalSection( &cfg_cs );

    if (!(ctx = find_context( CRYPT_LOCAL, ctx_name )))
    {
        LeaveCriticalSection( &cfg_cs );
        return STATUS_NOT_FOUND;
    }

    /* 1. Match functions in context priority order */
    for (i = 0; i < ctx->func_count; i++)
    {
        const struct cfg_function *f = &ctx->funcs[i];
        if (iface && f->iface != iface) continue;
        if (func && wcsicmp( f->name, func )) continue;

        /* First try explicit provider priority list on the context function */
        for (j = 0; j < f->provider_count; j++)
        {
            const struct cfg_provider *p = find_provider( f->providers[j] );
            const WCHAR *um_img, *km_img;
            if (!p) continue;
            if (provider && wcsicmp( p->name, provider )) continue;
            if (!provider_supports( p, mode, f->iface, f->name, &um_img, &km_img )) continue;
            if (item_exists( items, item_count, f->iface, f->name, p->name, !(flags & CRYPT_ALL_PROVIDERS) ))
                continue;

            if (item_count == item_cap)
            {
                ULONG new_cap = item_cap ? item_cap * 2 : 16;
                if (!(tmp = realloc( items, new_cap * sizeof(*tmp) )))
                {
                    free( items );
                    LeaveCriticalSection( &cfg_cs );
                    return STATUS_NO_MEMORY;
                }
                items = tmp;
                item_cap = new_cap;
            }
            items[item_count].iface = f->iface;
            items[item_count].func = f->name;
            items[item_count].provider = p->name;
            items[item_count].um_image = um_img;
            items[item_count].km_image = km_img;
            items[item_count].props = f->props;
            items[item_count].prop_count = f->prop_count;
            item_count++;

            if (!(flags & CRYPT_ALL_PROVIDERS)) break;
        }

        /* Also scan all registered providers supporting this function if CRYPT_ALL_PROVIDERS or none matched yet */
        for (j = 0; j < g_provider_count; j++)
        {
            const struct cfg_provider *p = &g_providers[j];
            const WCHAR *um_img, *km_img;
            if (provider && wcsicmp( p->name, provider )) continue;
            if (!provider_supports( p, mode, f->iface, f->name, &um_img, &km_img )) continue;
            if (item_exists( items, item_count, f->iface, f->name, p->name, !(flags & CRYPT_ALL_PROVIDERS) ))
                continue;

            if (item_count == item_cap)
            {
                ULONG new_cap = item_cap ? item_cap * 2 : 16;
                if (!(tmp = realloc( items, new_cap * sizeof(*tmp) )))
                {
                    free( items );
                    LeaveCriticalSection( &cfg_cs );
                    return STATUS_NO_MEMORY;
                }
                items = tmp;
                item_cap = new_cap;
            }
            items[item_count].iface = f->iface;
            items[item_count].func = f->name;
            items[item_count].provider = p->name;
            items[item_count].um_image = um_img;
            items[item_count].km_image = km_img;
            items[item_count].props = f->props;
            items[item_count].prop_count = f->prop_count;
            item_count++;

            if (!(flags & CRYPT_ALL_PROVIDERS)) break;
        }
    }

    /* 2. If CRYPT_ALL_FUNCTIONS, also include registered functions not explicitly listed in context */
    if (flags & CRYPT_ALL_FUNCTIONS)
    {
        for (i = 0; i < g_provider_count; i++)
        {
            const struct cfg_provider *p = &g_providers[i];
            const struct cfg_image_reg *img = (mode == CRYPT_KM) ? &p->km : &p->um;
            if (provider && wcsicmp( p->name, provider )) continue;
            if ((mode == CRYPT_KM && !p->has_km) || (mode != CRYPT_KM && !p->has_um)) continue;

            for (j = 0; j < img->iface_count; j++)
            {
                if (iface && img->ifaces[j].iface != iface) continue;
                for (k = 0; k < img->ifaces[j].func_count; k++)
                {
                    const WCHAR *fn = img->ifaces[j].funcs[k];
                    const WCHAR *um_img, *km_img;
                    if (func && wcsicmp( fn, func )) continue;
                    if (!provider_supports( p, mode, img->ifaces[j].iface, fn, &um_img, &km_img )) continue;
                    if (item_exists( items, item_count, img->ifaces[j].iface, fn, p->name,
                                     !(flags & CRYPT_ALL_PROVIDERS) ))
                        continue;

                    if (item_count == item_cap)
                    {
                        ULONG new_cap = item_cap ? item_cap * 2 : 16;
                        if (!(tmp = realloc( items, new_cap * sizeof(*tmp) )))
                        {
                            free( items );
                            LeaveCriticalSection( &cfg_cs );
                            return STATUS_NO_MEMORY;
                        }
                        items = tmp;
                        item_cap = new_cap;
                    }
                    items[item_count].iface = img->ifaces[j].iface;
                    items[item_count].func = fn;
                    items[item_count].provider = p->name;
                    items[item_count].um_image = um_img;
                    items[item_count].km_image = km_img;
                    items[item_count].props = NULL;
                    items[item_count].prop_count = 0;
                    item_count++;
                }
            }
        }
    }

    /* Calculate exact packed size */
    required = align_ptr_size( sizeof(CRYPT_PROVIDER_REFS) );
    required += item_count * sizeof(PCRYPT_PROVIDER_REF);
    for (i = 0; i < item_count; i++)
    {
        required += align_ptr_size( sizeof(CRYPT_PROVIDER_REF) );
        required += align_ptr_size( wstr_bytes( items[i].func ) );
        required += align_ptr_size( wstr_bytes( items[i].provider ) );
        if (items[i].um_image)
        {
            required += align_ptr_size( sizeof(CRYPT_IMAGE_REF) );
            required += align_ptr_size( wstr_bytes( items[i].um_image ) );
        }
        if (items[i].km_image)
        {
            required += align_ptr_size( sizeof(CRYPT_IMAGE_REF) );
            required += align_ptr_size( wstr_bytes( items[i].km_image ) );
        }
        if (items[i].prop_count)
        {
            required += items[i].prop_count * sizeof(PCRYPT_PROPERTY_REF);
            for (j = 0; j < items[i].prop_count; j++)
            {
                required += align_ptr_size( sizeof(CRYPT_PROPERTY_REF) );
                required += align_ptr_size( wstr_bytes( items[i].props[j].name ) );
                required += align_ptr_size( items[i].props[j].value_len );
            }
        }
    }

    status = alloc_config_buffer( required, 0, pcbBuffer, (void **)ppBuffer, &buf );
    if (status == STATUS_SUCCESS && buf)
    {
        CRYPT_PROVIDER_REFS *out = (CRYPT_PROVIDER_REFS *)buf;
        BYTE *cur = buf + align_ptr_size( sizeof(CRYPT_PROVIDER_REFS) );
        PCRYPT_PROVIDER_REF *ref_ptrs;

        out->cProviders = item_count;
        ref_ptrs = (PCRYPT_PROVIDER_REF *)cur;
        out->rgpProviders = item_count ? ref_ptrs : NULL;
        cur += item_count * sizeof(PCRYPT_PROVIDER_REF);

        for (i = 0; i < item_count; i++)
        {
            CRYPT_PROVIDER_REF *ref = (CRYPT_PROVIDER_REF *)cur;
            ULONG len;

            ref_ptrs[i] = ref;
            cur += align_ptr_size( sizeof(CRYPT_PROVIDER_REF) );
            ref->dwInterface = items[i].iface;

            len = wstr_bytes( items[i].func );
            ref->pszFunction = (PWSTR)cur;
            memcpy( cur, items[i].func, len );
            cur += align_ptr_size( len );

            len = wstr_bytes( items[i].provider );
            ref->pszProvider = (PWSTR)cur;
            memcpy( cur, items[i].provider, len );
            cur += align_ptr_size( len );

            if (items[i].um_image)
            {
                CRYPT_IMAGE_REF *iref = (CRYPT_IMAGE_REF *)cur;
                ref->pUM = iref;
                cur += align_ptr_size( sizeof(CRYPT_IMAGE_REF) );
                len = wstr_bytes( items[i].um_image );
                iref->pszImage = (PWSTR)cur;
                iref->dwFlags = 0;
                memcpy( cur, items[i].um_image, len );
                cur += align_ptr_size( len );
            }
            else ref->pUM = NULL;

            if (items[i].km_image)
            {
                CRYPT_IMAGE_REF *iref = (CRYPT_IMAGE_REF *)cur;
                ref->pKM = iref;
                cur += align_ptr_size( sizeof(CRYPT_IMAGE_REF) );
                len = wstr_bytes( items[i].km_image );
                iref->pszImage = (PWSTR)cur;
                iref->dwFlags = 0;
                memcpy( cur, items[i].km_image, len );
                cur += align_ptr_size( len );
            }
            else ref->pKM = NULL;

            ref->cProperties = items[i].prop_count;
            if (items[i].prop_count)
            {
                PCRYPT_PROPERTY_REF *pptrs = (PCRYPT_PROPERTY_REF *)cur;
                ref->rgpProperties = pptrs;
                cur += items[i].prop_count * sizeof(PCRYPT_PROPERTY_REF);
                for (j = 0; j < items[i].prop_count; j++)
                {
                    CRYPT_PROPERTY_REF *pref = (CRYPT_PROPERTY_REF *)cur;
                    pptrs[j] = pref;
                    cur += align_ptr_size( sizeof(CRYPT_PROPERTY_REF) );

                    len = wstr_bytes( items[i].props[j].name );
                    pref->pszProperty = (PWSTR)cur;
                    memcpy( cur, items[i].props[j].name, len );
                    cur += align_ptr_size( len );

                    pref->cbValue = items[i].props[j].value_len;
                    pref->pbValue = cur;
                    memcpy( cur, items[i].props[j].value, pref->cbValue );
                    cur += align_ptr_size( pref->cbValue );
                }
            }
            else ref->rgpProperties = NULL;
        }
    }

    free( items );
    LeaveCriticalSection( &cfg_cs );
    return status;
}
