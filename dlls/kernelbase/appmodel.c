/*
 * AppModel / AppX / MSIX Package Identity & Activation
 *
 * Copyright 2026 Wine Project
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
#include <stdio.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winnls.h"
#include "winternl.h"
#include "winerror.h"
#include "appmodel.h"

#include "kernelbase.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(ver);

#define APPX_MAX_MANIFEST_SIZE  (4 * 1024 * 1024)
#define APPX_MAX_XML_DEPTH      64
#define APPX_MAX_APPLICATIONS   64
#define APPX_MAX_DEPENDENCIES   64
#define APPX_MAX_GRAPH_PACKAGES 64
#define APPX_MAX_SIBLING_DIRS   128
#define APPX_MAX_REG_SUBKEYS    256

#define APPX_ENTRY_MAIN         0x0001u
#define APPX_ENTRY_DIRECT       0x0002u
#define APPX_ENTRY_FRAMEWORK    0x0004u
#define APPX_ENTRY_RESOURCE     0x0008u
#define APPX_ENTRY_BUNDLE       0x0010u
#define APPX_ENTRY_OPTIONAL     0x0020u
#define APPX_ENTRY_DYNAMIC      0x0040u

struct parsed_package_full_name
{
    const WCHAR *name;
    size_t       name_len;
    PACKAGE_VERSION version;
    UINT32       arch;
    const WCHAR *resource_id;
    size_t       resource_len;
    const WCHAR *publisher_id;
};

struct appx_dependency_decl
{
    WCHAR name[PACKAGE_NAME_MAX_LENGTH + 1];
    PACKAGE_VERSION min_version;
    WCHAR publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    BOOL has_publisher;
};

struct appx_app_info
{
    WCHAR id[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH];
    WCHAR aumid[APPLICATION_USER_MODEL_ID_MAX_LENGTH];
    WCHAR *executable;
    WCHAR *entry_point;
    BOOL is_uwp;
};

struct appx_package_entry
{
    WCHAR name[PACKAGE_NAME_MAX_LENGTH + 1];
    WCHAR *publisher;
    WCHAR resource_id[PACKAGE_RESOURCEID_MAX_LENGTH + 1];
    WCHAR publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    PACKAGE_VERSION version;
    UINT32 arch;
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    WCHAR *path;
    UINT32 flags;
};

struct parsed_appx_manifest
{
    BOOL has_identity;
    struct appx_package_entry pkg;
    struct appx_app_info apps[APPX_MAX_APPLICATIONS];
    UINT32 app_count;
    struct appx_dependency_decl deps[APPX_MAX_DEPENDENCIES];
    UINT32 dep_count;
};

struct appx_process_state
{
    BOOL has_package;
    BOOL is_uwp;
    UINT32 package_count;
    struct appx_package_entry packages[APPX_MAX_GRAPH_PACKAGES];
    UINT32 app_count;
    struct appx_app_info apps[APPX_MAX_APPLICATIONS];
    WCHAR active_praid[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH];
    WCHAR active_aumid[APPLICATION_USER_MODEL_ID_MAX_LENGTH];
};

struct _PACKAGE_INFO_REFERENCE
{
    struct list entry;
    LONG refcount;
    BOOL closed;
    UINT32 package_count;
    struct appx_package_entry packages[APPX_MAX_GRAPH_PACKAGES];
};

static INIT_ONCE process_package_once = INIT_ONCE_STATIC_INIT;
static struct appx_process_state process_package_state;
static RTL_SRWLOCK package_info_lock = RTL_SRWLOCK_INIT;
static struct list package_info_list = LIST_INIT( package_info_list );
static RTL_SRWLOCK dyn_dep_lock = RTL_SRWLOCK_INIT;
static struct list dyn_dep_defs = LIST_INIT( dyn_dep_defs );
static struct list dyn_dep_ctxs = LIST_INIT( dyn_dep_ctxs );
static volatile LONG dyn_dep_next_seq = 0;

struct dyn_pkg_dep_def
{
    struct list entry;
    WCHAR dep_id[128];
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    PACKAGE_VERSION min_version;
    DWORD arch_mask;
    DWORD lifetime;
    DWORD options;
};

struct dyn_pkg_dep_ctx
{
    struct list entry;
    WCHAR dep_id[128];
    INT32 rank;
    DWORD options;
    void *dll_cookie;
    struct appx_package_entry pkg;
};

/* =========================================================================
 * String Grammar, Validation & FIPS 180-4 SHA-256 + Base32 Publisher ID
 * ========================================================================= */

static inline WCHAR ascii_tolower( WCHAR c )
{
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

static BOOL ascii_eq_ci( const WCHAR *a, size_t len, const char *b )
{
    size_t i;

    for (i = 0; i < len; i++)
    {
        if (!b[i] || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)b[i]) return FALSE;
    }
    return b[len] == 0;
}

static BOOL ascii_starts_with_ci( const WCHAR *a, size_t len, const char *prefix )
{
    size_t i;

    for (i = 0; prefix[i]; i++)
    {
        if (i >= len || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)prefix[i]) return FALSE;
    }
    return TRUE;
}

static BOOL ascii_contains_ci( const WCHAR *a, size_t len, const char *sub )
{
    size_t sub_len = strlen( sub ), i;

    if (len < sub_len) return FALSE;
    for (i = 0; i <= len - sub_len; i++)
    {
        if (ascii_starts_with_ci( a + i, len - i, sub )) return TRUE;
    }
    return FALSE;
}

static BOOL is_valid_package_identifier( const WCHAR *str, size_t len, BOOL is_resource, UINT32 arch )
{
    static const char * const reserved_exact[] =
    {
        ".", "..", "con", "prn", "aux", "nul",
        "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
        "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"
    };
    static const char * const reserved_prefix[] =
    {
        "con.", "prn.", "aux.", "nul.",
        "com1.", "com2.", "com3.", "com4.", "com5.", "com6.", "com7.", "com8.", "com9.",
        "lpt1.", "lpt2.", "lpt3.", "lpt4.", "lpt5.", "lpt6.", "lpt7.", "lpt8.", "lpt9.",
        "xn--"
    };
    size_t i;

    if (is_resource)
    {
        if (len == 0) return TRUE;
        if (len > PACKAGE_RESOURCEID_MAX_LENGTH) return FALSE;
        if (len == 1 && str[0] == '~')
            return arch == PROCESSOR_ARCHITECTURE_NEUTRAL;
    }
    else
    {
        if (len < PACKAGE_NAME_MIN_LENGTH || len > PACKAGE_NAME_MAX_LENGTH) return FALSE;
    }

    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return FALSE;
    }

    if (str[len - 1] == '.') return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_exact); i++)
        if (ascii_eq_ci( str, len, reserved_exact[i] )) return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_prefix); i++)
        if (ascii_starts_with_ci( str, len, reserved_prefix[i] )) return FALSE;

    if (ascii_contains_ci( str, len, ".xn--" )) return FALSE;

    return TRUE;
}

static BOOL is_valid_publisher_id( const WCHAR *str, size_t len )
{
    size_t i;

    if (len != PACKAGE_PUBLISHERID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = ascii_tolower( str[i] );
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'z' && c != 'i' && c != 'l' && c != 'o' && c != 'u')))
            return FALSE;
    }
    return TRUE;
}

static BOOL is_valid_praid( const WCHAR *str, size_t len )
{
    size_t i;

    if (len < 1 || len >= PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.'))
            return FALSE;
    }
    return TRUE;
}

static inline UINT32 sha256_rotr( UINT32 x, unsigned int n )
{
    return (x >> n) | (x << (32 - n));
}

static void sha256_transform( UINT32 state[8], const BYTE block[64] )
{
    static const UINT32 k[64] =
    {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };
    UINT32 w[64], a, b, c, d, e, f, g, h;
    unsigned int i;

    for (i = 0; i < 16; i++)
    {
        w[i] = ((UINT32)block[i * 4] << 24) | ((UINT32)block[i * 4 + 1] << 16) |
               ((UINT32)block[i * 4 + 2] << 8) | (UINT32)block[i * 4 + 3];
    }
    for (i = 16; i < 64; i++)
    {
        UINT32 s0 = sha256_rotr( w[i - 15], 7 ) ^ sha256_rotr( w[i - 15], 18 ) ^ (w[i - 15] >> 3);
        UINT32 s1 = sha256_rotr( w[i - 2], 17 ) ^ sha256_rotr( w[i - 2], 19 ) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    a = state[0]; b = state[1]; c = state[2]; d = state[3];
    e = state[4]; f = state[5]; g = state[6]; h = state[7];

    for (i = 0; i < 64; i++)
    {
        UINT32 s1 = sha256_rotr( e, 6 ) ^ sha256_rotr( e, 11 ) ^ sha256_rotr( e, 25 );
        UINT32 ch = (e & f) ^ ((~e) & g);
        UINT32 t1 = h + s1 + ch + k[i] + w[i];
        UINT32 s0 = sha256_rotr( a, 2 ) ^ sha256_rotr( a, 13 ) ^ sha256_rotr( a, 22 );
        UINT32 maj = (a & b) ^ (a & c) ^ (b & c);
        UINT32 t2 = s0 + maj;

        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static void sha256_compute( const BYTE *data, size_t len, BYTE digest[32] )
{
    UINT32 state[8] =
    {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    BYTE tail[128];
    size_t pos = 0, rem, pad_len;
    UINT64 bit_len = (UINT64)len * 8;
    unsigned int i;

    while (len - pos >= 64)
    {
        sha256_transform( state, data + pos );
        pos += 64;
    }

    rem = len - pos;
    memset( tail, 0, sizeof(tail) );
    if (rem) memcpy( tail, data + pos, rem );
    tail[rem] = 0x80;
    pad_len = (rem < 56) ? 64 : 128;

    for (i = 0; i < 8; i++)
        tail[pad_len - 1 - i] = (BYTE)(bit_len >> (i * 8));

    sha256_transform( state, tail );
    if (pad_len == 128) sha256_transform( state, tail + 64 );

    for (i = 0; i < 8; i++)
    {
        digest[i * 4]     = (BYTE)(state[i] >> 24);
        digest[i * 4 + 1] = (BYTE)(state[i] >> 16);
        digest[i * 4 + 2] = (BYTE)(state[i] >> 8);
        digest[i * 4 + 3] = (BYTE)state[i];
    }
}

static BOOL derive_publisher_id( const WCHAR *publisher, WCHAR out[14] )
{
    static const char alpha[32] = "0123456789abcdefghjkmnpqrstvwxyz";
    BYTE h[32];
    size_t len;

    if (!publisher) return FALSE;
    len = wcslen( publisher );
    if (len < 3 || len > PACKAGE_PUBLISHER_MAX_LENGTH) return FALSE;

    sha256_compute( (const BYTE *)publisher, len * sizeof(WCHAR), h );

    out[0]  = alpha[h[0] >> 3];
    out[1]  = alpha[((h[0] & 0x07) << 2) | (h[1] >> 6)];
    out[2]  = alpha[(h[1] >> 1) & 0x1F];
    out[3]  = alpha[((h[1] & 0x01) << 4) | (h[2] >> 4)];
    out[4]  = alpha[((h[2] & 0x0F) << 1) | (h[3] >> 7)];
    out[5]  = alpha[(h[3] >> 2) & 0x1F];
    out[6]  = alpha[((h[3] & 0x03) << 3) | (h[4] >> 5)];
    out[7]  = alpha[h[4] & 0x1F];
    out[8]  = alpha[h[5] >> 3];
    out[9]  = alpha[((h[5] & 0x07) << 2) | (h[6] >> 6)];
    out[10] = alpha[(h[6] >> 1) & 0x1F];
    out[11] = alpha[((h[6] & 0x01) << 4) | (h[7] >> 4)];
    out[12] = alpha[(h[7] & 0x0F) << 1];
    out[13] = 0;
    return TRUE;
}

static BOOL get_package_id_publisher_id( const PACKAGE_ID *id, WCHAR out[14] )
{
    if (id->publisherId)
    {
        size_t len = wcslen( id->publisherId );
        if (!is_valid_publisher_id( id->publisherId, len )) return FALSE;
        memcpy( out, id->publisherId, 14 * sizeof(WCHAR) );
        return TRUE;
    }
    return derive_publisher_id( id->publisher, out );
}

static const struct
{
    UINT32 code;
    const WCHAR *name;
}
arch_names[] =
{
    { PROCESSOR_ARCHITECTURE_INTEL,         L"x86" },
    { PROCESSOR_ARCHITECTURE_ARM,           L"arm" },
    { PROCESSOR_ARCHITECTURE_AMD64,         L"x64" },
    { PROCESSOR_ARCHITECTURE_NEUTRAL,       L"neutral" },
    { PROCESSOR_ARCHITECTURE_ARM64,         L"arm64" },
    { PROCESSOR_ARCHITECTURE_IA32_ON_ARM64, L"x86a64" },
    { PROCESSOR_ARCHITECTURE_UNKNOWN,       L"unknown" },
};

static UINT32 processor_arch_from_string( const WCHAR *str, size_t len )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); ++i)
    {
        size_t alen = wcslen( arch_names[i].name );
        if (alen == len)
        {
            size_t j;
            for (j = 0; j < len; j++)
                if (ascii_tolower( str[j] ) != arch_names[i].name[j]) break;
            if (j == len) return arch_names[i].code;
        }
    }
    return ~0u;
}

static const WCHAR *processor_arch_from_code( UINT32 code )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); ++i)
        if (arch_names[i].code == code)
            return arch_names[i].name;

    return NULL;
}

static BOOL parse_package_version( const WCHAR *str, size_t len, PACKAGE_VERSION *ver )
{
    USHORT parts[4];
    size_t pos = 0;
    int part;

    if (len < PACKAGE_VERSION_MIN_LENGTH || len > PACKAGE_VERSION_MAX_LENGTH) return FALSE;

    for (part = 0; part < 4; part++)
    {
        UINT32 val = 0;
        int digits = 0;

        while (pos < len && str[pos] >= '0' && str[pos] <= '9')
        {
            if (++digits > 5) return FALSE;
            val = val * 10 + (str[pos] - '0');
            if (val > 65535) return FALSE;
            pos++;
        }
        if (digits == 0) return FALSE;
        parts[part] = (USHORT)val;

        if (part < 3)
        {
            if (pos >= len || str[pos] != '.') return FALSE;
            pos++;
        }
    }
    if (pos != len) return FALSE;

    ver->Major    = parts[0];
    ver->Minor    = parts[1];
    ver->Build    = parts[2];
    ver->Revision = parts[3];
    return TRUE;
}

static BOOL parse_package_full_name( const WCHAR *full_name, struct parsed_package_full_name *out )
{
    const WCHAR *p1, *p2, *p3, *p4, *pub;
    size_t name_len, ver_len, arch_len, res_len, pub_len;
    UINT32 arch;

    if (!full_name) return FALSE;

    if (!(p1 = wcschr( full_name, '_' ))) return FALSE;
    if (!(p2 = wcschr( p1 + 1, '_' ))) return FALSE;
    if (!(p3 = wcschr( p2 + 1, '_' ))) return FALSE;
    if (!(p4 = wcschr( p3 + 1, '_' ))) return FALSE;

    name_len = p1 - full_name;
    ver_len  = p2 - (p1 + 1);
    arch_len = p3 - (p2 + 1);
    res_len  = p4 - (p3 + 1);
    pub      = p4 + 1;
    pub_len  = wcslen( pub );

    if (!is_valid_package_identifier( full_name, name_len, FALSE, 0 )) return FALSE;
    if (!parse_package_version( p1 + 1, ver_len, &out->version )) return FALSE;
    if ((arch = processor_arch_from_string( p2 + 1, arch_len )) == ~0u) return FALSE;
    if (!is_valid_package_identifier( p3 + 1, res_len, TRUE, arch )) return FALSE;
    if (!is_valid_publisher_id( pub, pub_len )) return FALSE;

    out->name         = full_name;
    out->name_len     = name_len;
    out->arch         = arch;
    out->resource_id  = p3 + 1;
    out->resource_len = res_len;
    out->publisher_id = pub;
    return TRUE;
}

static BOOL parse_package_family_name( const WCHAR *family_name, const WCHAR **name_out,
                                       size_t *name_len_out, const WCHAR **pub_out )
{
    const WCHAR *sep, *pub;
    size_t name_len, pub_len;

    if (!family_name) return FALSE;
    if (!(sep = wcschr( family_name, '_' ))) return FALSE;

    name_len = sep - family_name;
    pub      = sep + 1;
    pub_len  = wcslen( pub );

    if (!is_valid_package_identifier( family_name, name_len, FALSE, 0 )) return FALSE;
    if (!is_valid_publisher_id( pub, pub_len )) return FALSE;

    if (name_out) *name_out = family_name;
    if (name_len_out) *name_len_out = name_len;
    if (pub_out) *pub_out = pub;
    return TRUE;
}

/* =========================================================================
 * Allocation, Path & XML Manifest Helpers
 * ========================================================================= */

static WCHAR *heap_strdupW( const WCHAR *str )
{
    size_t len;
    WCHAR *out;

    if (!str) return NULL;
    len = wcslen( str );
    out = HeapAlloc( GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR) );
    if (out) memcpy( out, str, (len + 1) * sizeof(WCHAR) );
    return out;
}

static void free_package_entry( struct appx_package_entry *pkg )
{
    HeapFree( GetProcessHeap(), 0, pkg->publisher );
    HeapFree( GetProcessHeap(), 0, pkg->path );
    memset( pkg, 0, sizeof(*pkg) );
}

static BOOL copy_package_entry( struct appx_package_entry *dst, const struct appx_package_entry *src )
{
    *dst = *src;
    dst->publisher = NULL;
    dst->path = NULL;
    if (src->publisher && !(dst->publisher = heap_strdupW( src->publisher )))
        return FALSE;
    if (src->path && !(dst->path = heap_strdupW( src->path )))
    {
        HeapFree( GetProcessHeap(), 0, dst->publisher );
        dst->publisher = NULL;
        return FALSE;
    }
    return TRUE;
}

static void free_parsed_manifest( struct parsed_appx_manifest *m )
{
    UINT32 i;

    free_package_entry( &m->pkg );
    for (i = 0; i < m->app_count; i++)
    {
        HeapFree( GetProcessHeap(), 0, m->apps[i].executable );
        HeapFree( GetProcessHeap(), 0, m->apps[i].entry_point );
    }
    memset( m, 0, sizeof(*m) );
}

static void free_process_state( struct appx_process_state *st )
{
    UINT32 i;

    for (i = 0; i < st->package_count; i++)
        free_package_entry( &st->packages[i] );
    for (i = 0; i < st->app_count; i++)
    {
        HeapFree( GetProcessHeap(), 0, st->apps[i].executable );
        HeapFree( GetProcessHeap(), 0, st->apps[i].entry_point );
    }
    memset( st, 0, sizeof(*st) );
}

static WCHAR *query_env_var_dup( const WCHAR *name )
{
    DWORD len = GetEnvironmentVariableW( name, NULL, 0 );
    WCHAR *buf;

    if (!len) return NULL;
    buf = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (!buf) return NULL;
    if (!GetEnvironmentVariableW( name, buf, len ) || !*buf)
    {
        HeapFree( GetProcessHeap(), 0, buf );
        return NULL;
    }
    return buf;
}

static WCHAR *canonicalize_dir_path( const WCHAR *path )
{
    DWORD len;
    WCHAR *full;
    size_t i, flen;

    if (!path || !*path) return NULL;
    len = GetFullPathNameW( path, 0, NULL, NULL );
    if (!len) return NULL;

    full = HeapAlloc( GetProcessHeap(), 0, (len + 2) * sizeof(WCHAR) );
    if (!full) return NULL;
    flen = GetFullPathNameW( path, len + 1, full, NULL );
    if (!flen || flen >= len + 1)
    {
        HeapFree( GetProcessHeap(), 0, full );
        return NULL;
    }

    for (i = 0; i < flen; i++)
        if (full[i] == '/') full[i] = '\\';

    while (flen > 3 && full[flen - 1] == '\\')
        full[--flen] = 0;
    if (flen == 2 && full[1] == ':')
    {
        full[2] = '\\';
        full[3] = 0;
    }
    return full;
}

static BOOL get_parent_directory( const WCHAR *path, WCHAR **dir_out, const WCHAR **rel_out )
{
    size_t len = wcslen( path ), cut;
    WCHAR *dir;

    while (len > 0 && (path[len - 1] == '\\' || path[len - 1] == '/')) len--;
    cut = len;
    while (cut > 0 && path[cut - 1] != '\\' && path[cut - 1] != '/') cut--;
    if (cut == 0) return FALSE;

    if (cut == 3 && path[1] == ':')
    {
        dir = HeapAlloc( GetProcessHeap(), 0, 4 * sizeof(WCHAR) );
        if (!dir) return FALSE;
        dir[0] = path[0];
        dir[1] = ':';
        dir[2] = '\\';
        dir[3] = 0;
        if (rel_out) *rel_out = path + 3;
        *dir_out = dir;
        return TRUE;
    }
    if (cut == 2 && path[1] == ':') return FALSE;

    dir = HeapAlloc( GetProcessHeap(), 0, cut * sizeof(WCHAR) );
    if (!dir) return FALSE;
    memcpy( dir, path, (cut - 1) * sizeof(WCHAR) );
    dir[cut - 1] = 0;
    if (rel_out) *rel_out = path + cut;
    *dir_out = dir;
    return TRUE;
}

static WCHAR *join_path_2( const WCHAR *dir, const WCHAR *leaf )
{
    size_t dlen = wcslen( dir ), llen = wcslen( leaf );
    BOOL need_sep = (dlen > 0 && dir[dlen - 1] != '\\' && dir[dlen - 1] != '/');
    WCHAR *out = HeapAlloc( GetProcessHeap(), 0, (dlen + (need_sep ? 1 : 0) + llen + 1) * sizeof(WCHAR) );

    if (!out) return NULL;
    memcpy( out, dir, dlen * sizeof(WCHAR) );
    if (need_sep) out[dlen++] = '\\';
    memcpy( out + dlen, leaf, (llen + 1) * sizeof(WCHAR) );
    return out;
}

static BOOL read_manifest_file( const WCHAR *path, WCHAR **xml_out, size_t *chars_out )
{
    HANDLE file;
    LARGE_INTEGER size;
    BYTE *raw = NULL;
    WCHAR *wide = NULL;
    DWORD total_read = 0, raw_size;
    size_t chars = 0;

    *xml_out = NULL;
    *chars_out = 0;

    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (file == INVALID_HANDLE_VALUE) return FALSE;

    if (!GetFileSizeEx( file, &size ) || size.QuadPart <= 0 || size.QuadPart > APPX_MAX_MANIFEST_SIZE)
    {
        CloseHandle( file );
        return FALSE;
    }

    raw_size = (DWORD)size.QuadPart;
    raw = HeapAlloc( GetProcessHeap(), 0, raw_size + 2 );
    if (!raw)
    {
        CloseHandle( file );
        return FALSE;
    }

    while (total_read < raw_size)
    {
        DWORD chunk = 0;
        if (!ReadFile( file, raw + total_read, raw_size - total_read, &chunk, NULL ))
        {
            CloseHandle( file );
            HeapFree( GetProcessHeap(), 0, raw );
            return FALSE;
        }
        if (!chunk) break;
        total_read += chunk;
    }
    CloseHandle( file );

    if (!total_read)
    {
        HeapFree( GetProcessHeap(), 0, raw );
        return FALSE;
    }

    if (total_read >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        if (total_read <= 2 || ((total_read - 2) & 1))
        {
            HeapFree( GetProcessHeap(), 0, raw );
            return FALSE;
        }
        chars = (total_read - 2) / sizeof(WCHAR);
        wide = HeapAlloc( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
        if (wide)
        {
            memcpy( wide, raw + 2, chars * sizeof(WCHAR) );
            wide[chars] = 0;
        }
    }
    else if (total_read >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
    {
        size_t i;
        if (total_read <= 2 || ((total_read - 2) & 1))
        {
            HeapFree( GetProcessHeap(), 0, raw );
            return FALSE;
        }
        chars = (total_read - 2) / sizeof(WCHAR);
        wide = HeapAlloc( GetProcessHeap(), 0, (chars + 1) * sizeof(WCHAR) );
        if (wide)
        {
            for (i = 0; i < chars; i++)
                wide[i] = ((WCHAR)raw[2 + i * 2] << 8) | (WCHAR)raw[2 + i * 2 + 1];
            wide[chars] = 0;
        }
    }
    else
    {
        const char *src = (const char *)raw;
        DWORD src_len = total_read;
        int needed;

        if (src_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            src += 3;
            src_len -= 3;
        }

        needed = MultiByteToWideChar( CP_UTF8, 0, src, (int)src_len, NULL, 0 );
        if (needed > 0)
        {
            wide = HeapAlloc( GetProcessHeap(), 0, (needed + 1) * sizeof(WCHAR) );
            if (wide)
            {
                chars = (size_t)MultiByteToWideChar( CP_UTF8, 0, src, (int)src_len, wide, needed );
                wide[chars] = 0;
            }
        }
    }

    HeapFree( GetProcessHeap(), 0, raw );
    if (!wide) return FALSE;
    *xml_out = wide;
    *chars_out = chars;
    return TRUE;
}

static inline BOOL is_xml_space( WCHAR c )
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static WCHAR *xml_unescape_dup( const WCHAR *src, size_t len )
{
    WCHAR *out = HeapAlloc( GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR) );
    size_t i = 0, o = 0;

    if (!out) return NULL;
    while (i < len)
    {
        if (src[i] == '&')
        {
            size_t semi = i + 1;
            while (semi < len && src[semi] != ';' && semi - i <= 12) semi++;
            if (semi < len && src[semi] == ';')
            {
                const WCHAR *ent = src + i + 1;
                size_t elen = semi - (i + 1);
                if (elen == 3 && !wcsncmp( ent, L"amp", 3 )) { out[o++] = '&'; i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp( ent, L"lt", 2 ))  { out[o++] = '<'; i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp( ent, L"gt", 2 ))  { out[o++] = '>'; i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp( ent, L"quot", 4 )) { out[o++] = '"'; i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp( ent, L"apos", 4 )) { out[o++] = '\''; i = semi + 1; continue; }
                if (elen >= 2 && ent[0] == '#')
                {
                    UINT32 cp = 0;
                    size_t k;
                    BOOL ok = TRUE;
                    if (ent[1] == 'x' || ent[1] == 'X')
                    {
                        if (elen < 3) ok = FALSE;
                        for (k = 2; ok && k < elen; k++)
                        {
                            WCHAR ch = ent[k];
                            cp <<= 4;
                            if (ch >= '0' && ch <= '9') cp |= ch - '0';
                            else if (ch >= 'a' && ch <= 'f') cp |= ch - 'a' + 10;
                            else if (ch >= 'A' && ch <= 'F') cp |= ch - 'A' + 10;
                            else ok = FALSE;
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    else
                    {
                        for (k = 1; ok && k < elen; k++)
                        {
                            if (ent[k] < '0' || ent[k] > '9') { ok = FALSE; break; }
                            cp = cp * 10 + (ent[k] - '0');
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    if (ok && cp > 0 && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF))
                    {
                        if (cp <= 0xFFFF)
                        {
                            out[o++] = (WCHAR)cp;
                        }
                        else
                        {
                            UINT32 v = cp - 0x10000;
                            out[o++] = (WCHAR)(0xD800 + (v >> 10));
                            out[o++] = (WCHAR)(0xDC00 + (v & 0x3FF));
                        }
                        i = semi + 1;
                        continue;
                    }
                }
            }
        }
        out[o++] = src[i++];
    }
    out[o] = 0;
    return out;
}

static void xml_local_name( const WCHAR *raw, size_t raw_len, const WCHAR **local, size_t *local_len )
{
    size_t i, colon = raw_len;

    for (i = 0; i < raw_len; i++)
        if (raw[i] == ':') colon = i;

    if (colon < raw_len)
    {
        *local = raw + colon + 1;
        *local_len = raw_len - colon - 1;
    }
    else
    {
        *local = raw;
        *local_len = raw_len;
    }
}

static BOOL xml_name_eq( const WCHAR *a, size_t alen, const WCHAR *b )
{
    size_t blen = wcslen( b );
    return alen == blen && !wcsncmp( a, b, alen );
}

static BOOL populate_package_names( struct appx_package_entry *pkg )
{
    const WCHAR *arch_str = processor_arch_from_code( pkg->arch );
    int n;

    if (!arch_str) return FALSE;
    n = swprintf( pkg->full_name, ARRAY_SIZE(pkg->full_name), L"%s_%u.%u.%u.%u_%s_%s_%s",
                  pkg->name, pkg->version.Major, pkg->version.Minor,
                  pkg->version.Build, pkg->version.Revision, arch_str,
                  pkg->resource_id, pkg->publisher_id );
    if (n < 0) return FALSE;

    n = swprintf( pkg->family_name, ARRAY_SIZE(pkg->family_name), L"%s_%s",
                  pkg->name, pkg->publisher_id );
    if (n < 0) return FALSE;
    return TRUE;
}

static BOOL parse_appx_manifest_xml( const WCHAR *xml, size_t xml_len, struct parsed_appx_manifest *out )
{
    const WCHAR *p = xml, *end = xml + xml_len;
    const WCHAR *stack_ptr[APPX_MAX_XML_DEPTH];
    size_t stack_len[APPX_MAX_XML_DEPTH];
    int depth = 0;

    memset( out, 0, sizeof(*out) );
    out->pkg.arch = PROCESSOR_ARCHITECTURE_NEUTRAL;

    while (p < end)
    {
        const WCHAR *lt;

        for (lt = p; lt < end && *lt != '<'; lt++) {}
        if (lt > p && depth == 3 &&
            xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
            xml_name_eq( stack_ptr[1], stack_len[1], L"Properties" ))
        {
            const WCHAR *ts = p, *te = lt;
            while (ts < te && is_xml_space( *ts )) ts++;
            while (te > ts && is_xml_space( *(te - 1) )) te--;
            if (xml_name_eq( stack_ptr[2], stack_len[2], L"Framework" ) &&
                ascii_eq_ci( ts, te - ts, "true" ))
            {
                out->pkg.flags |= APPX_ENTRY_FRAMEWORK;
            }
            else if (xml_name_eq( stack_ptr[2], stack_len[2], L"ResourcePackage" ) &&
                     ascii_eq_ci( ts, te - ts, "true" ))
            {
                out->pkg.flags |= APPX_ENTRY_RESOURCE;
            }
        }

        if (lt >= end) break;
        p = lt + 1;
        if (p >= end) break;

        if (*p == '!')
        {
            if (end - p >= 3 && p[1] == '-' && p[2] == '-')
            {
                p += 3;
                while (end - p >= 3 && !(p[0] == '-' && p[1] == '-' && p[2] == '>')) p++;
                if (end - p >= 3) p += 3;
                else { free_parsed_manifest( out ); return FALSE; }
            }
            else if (end - p >= 8 && !wcsncmp( p + 1, L"[CDATA[", 7 ))
            {
                p += 8;
                while (end - p >= 3 && !(p[0] == ']' && p[1] == ']' && p[2] == '>')) p++;
                if (end - p >= 3) p += 3;
                else { free_parsed_manifest( out ); return FALSE; }
            }
            else
            {
                while (p < end && *p != '>') p++;
                if (p < end) p++;
                else { free_parsed_manifest( out ); return FALSE; }
            }
            continue;
        }

        if (*p == '?')
        {
            p++;
            while (end - p >= 2 && !(p[0] == '?' && p[1] == '>')) p++;
            if (end - p >= 2) p += 2;
            else { free_parsed_manifest( out ); return FALSE; }
            continue;
        }

        if (*p == '/')
        {
            p++;
            while (p < end && *p != '>') p++;
            if (p < end) p++;
            else { free_parsed_manifest( out ); return FALSE; }
            if (depth > 0) depth--;
            continue;
        }

        {
            const WCHAR *tag_start = p, *local_tag;
            size_t tag_len, local_len;
            BOOL self_closing = FALSE, tag_closed = FALSE;
            BOOL is_identity = FALSE, is_application = FALSE, is_dependency = FALSE;
            WCHAR *id_name = NULL, *id_pub = NULL, *id_ver = NULL, *id_arch = NULL, *id_res = NULL;
            WCHAR *app_id = NULL, *app_exe = NULL, *app_ep = NULL;
            WCHAR *dep_name = NULL, *dep_minver = NULL, *dep_pub = NULL;

            while (p < end && !is_xml_space( *p ) && *p != '>' && *p != '/') p++;
            tag_len = p - tag_start;
            xml_local_name( tag_start, tag_len, &local_tag, &local_len );

            if (depth == 1 && xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
                xml_name_eq( local_tag, local_len, L"Identity" ))
            {
                is_identity = TRUE;
            }
            else if (depth == 2 && xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
                     xml_name_eq( stack_ptr[1], stack_len[1], L"Applications" ) &&
                     xml_name_eq( local_tag, local_len, L"Application" ))
            {
                is_application = TRUE;
            }
            else if (depth == 2 && xml_name_eq( stack_ptr[0], stack_len[0], L"Package" ) &&
                     xml_name_eq( stack_ptr[1], stack_len[1], L"Dependencies" ) &&
                     xml_name_eq( local_tag, local_len, L"PackageDependency" ))
            {
                is_dependency = TRUE;
            }

            while (p < end)
            {
                const WCHAR *aname_start, *alocal, *val_start;
                size_t aname_len, alocal_len, val_len;
                WCHAR quote;

                while (p < end && is_xml_space( *p )) p++;
                if (p >= end) break;
                if (*p == '/')
                {
                    self_closing = TRUE;
                    p++;
                    while (p < end && *p != '>') p++;
                    if (p < end)
                    {
                        tag_closed = TRUE;
                        p++;
                    }
                    break;
                }
                if (*p == '>')
                {
                    tag_closed = TRUE;
                    p++;
                    break;
                }

                aname_start = p;
                while (p < end && !is_xml_space( *p ) && *p != '=' && *p != '>' && *p != '/') p++;
                aname_len = p - aname_start;
                while (p < end && is_xml_space( *p )) p++;
                if (p >= end || *p != '=')
                {
                    while (p < end && *p != '>' && *p != '/' && !is_xml_space( *p )) p++;
                    continue;
                }
                p++;
                while (p < end && is_xml_space( *p )) p++;
                if (p >= end || (*p != '"' && *p != '\''))
                {
                    while (p < end && !is_xml_space( *p ) && *p != '>' && *p != '/') p++;
                    continue;
                }
                quote = *p++;
                val_start = p;
                while (p < end && *p != quote) p++;
                if (p >= end) break;
                val_len = p - val_start;
                p++;

                if (aname_len >= 5 && !wcsncmp( aname_start, L"xmlns", 5 ) &&
                    (aname_len == 5 || aname_start[5] == ':'))
                    continue;

                xml_local_name( aname_start, aname_len, &alocal, &alocal_len );

                if (is_identity)
                {
                    if (xml_name_eq( alocal, alocal_len, L"Name" ) && !id_name)
                        id_name = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Publisher" ) && !id_pub)
                        id_pub = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Version" ) && !id_ver)
                        id_ver = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"ProcessorArchitecture" ) && !id_arch)
                        id_arch = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"ResourceId" ) && !id_res)
                        id_res = xml_unescape_dup( val_start, val_len );
                }
                else if (is_application)
                {
                    if (xml_name_eq( alocal, alocal_len, L"Id" ) && !app_id)
                        app_id = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Executable" ) && !app_exe)
                        app_exe = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"EntryPoint" ) && !app_ep)
                        app_ep = xml_unescape_dup( val_start, val_len );
                }
                else if (is_dependency)
                {
                    if (xml_name_eq( alocal, alocal_len, L"Name" ) && !dep_name)
                        dep_name = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"MinVersion" ) && !dep_minver)
                        dep_minver = xml_unescape_dup( val_start, val_len );
                    else if (xml_name_eq( alocal, alocal_len, L"Publisher" ) && !dep_pub)
                        dep_pub = xml_unescape_dup( val_start, val_len );
                }
            }

            if (!tag_closed)
            {
                HeapFree( GetProcessHeap(), 0, id_name );
                HeapFree( GetProcessHeap(), 0, id_pub );
                HeapFree( GetProcessHeap(), 0, id_ver );
                HeapFree( GetProcessHeap(), 0, id_arch );
                HeapFree( GetProcessHeap(), 0, id_res );
                HeapFree( GetProcessHeap(), 0, app_id );
                HeapFree( GetProcessHeap(), 0, app_exe );
                HeapFree( GetProcessHeap(), 0, app_ep );
                HeapFree( GetProcessHeap(), 0, dep_name );
                HeapFree( GetProcessHeap(), 0, dep_minver );
                HeapFree( GetProcessHeap(), 0, dep_pub );
                free_parsed_manifest( out );
                return FALSE;
            }

            if (is_identity && !out->has_identity)
            {
                UINT32 arch = PROCESSOR_ARCHITECTURE_NEUTRAL;
                PACKAGE_VERSION ver;
                WCHAR pub_id[14];
                BOOL ok = TRUE;

                if (id_arch && *id_arch)
                {
                    arch = processor_arch_from_string( id_arch, wcslen( id_arch ) );
                    if (arch == ~0u) ok = FALSE;
                }
                if (ok && id_res && *id_res && !is_valid_package_identifier( id_res, wcslen( id_res ), TRUE, arch ))
                    ok = FALSE;

                if (ok && id_name && is_valid_package_identifier( id_name, wcslen( id_name ), FALSE, 0 ) &&
                    id_pub && derive_publisher_id( id_pub, pub_id ) &&
                    id_ver && parse_package_version( id_ver, wcslen( id_ver ), &ver ))
                {
                    wcscpy( out->pkg.name, id_name );
                    out->pkg.publisher = id_pub;
                    id_pub = NULL;
                    out->pkg.version = ver;
                    out->pkg.arch = arch;
                    if (id_res && *id_res) wcscpy( out->pkg.resource_id, id_res );
                    else out->pkg.resource_id[0] = 0;
                    memcpy( out->pkg.publisher_id, pub_id, sizeof(pub_id) );
                    if (populate_package_names( &out->pkg ))
                        out->has_identity = TRUE;
                }
            }
            else if (is_application && out->app_count < APPX_MAX_APPLICATIONS)
            {
                struct appx_app_info *ae = &out->apps[out->app_count];
                if (app_id && is_valid_praid( app_id, wcslen( app_id ) ))
                    wcscpy( ae->id, app_id );
                else
                    wcscpy( ae->id, L"App" );
                ae->executable = app_exe;
                app_exe = NULL;
                ae->entry_point = app_ep;
                app_ep = NULL;
                ae->is_uwp = (ae->entry_point && *ae->entry_point &&
                              wcsicmp( ae->entry_point, L"Windows.FullTrustApplication" ) != 0);
                out->app_count++;
            }
            else if (is_dependency && out->dep_count < APPX_MAX_DEPENDENCIES)
            {
                struct appx_dependency_decl *dep = &out->deps[out->dep_count];
                PACKAGE_VERSION min_ver;

                memset( &min_ver, 0, sizeof(min_ver) );
                if (dep_name && is_valid_package_identifier( dep_name, wcslen( dep_name ), FALSE, 0 ))
                {
                    BOOL ok = TRUE;
                    if (dep_minver && *dep_minver &&
                        !parse_package_version( dep_minver, wcslen( dep_minver ), &min_ver ))
                        ok = FALSE;
                    if (ok && dep_pub && *dep_pub)
                    {
                        if (derive_publisher_id( dep_pub, dep->publisher_id ))
                            dep->has_publisher = TRUE;
                        else
                            ok = FALSE;
                    }
                    else
                    {
                        dep->has_publisher = FALSE;
                        dep->publisher_id[0] = 0;
                    }
                    if (ok)
                    {
                        wcscpy( dep->name, dep_name );
                        dep->min_version = min_ver;
                        out->dep_count++;
                    }
                }
            }

            HeapFree( GetProcessHeap(), 0, id_name );
            HeapFree( GetProcessHeap(), 0, id_pub );
            HeapFree( GetProcessHeap(), 0, id_ver );
            HeapFree( GetProcessHeap(), 0, id_arch );
            HeapFree( GetProcessHeap(), 0, id_res );
            HeapFree( GetProcessHeap(), 0, app_id );
            HeapFree( GetProcessHeap(), 0, app_exe );
            HeapFree( GetProcessHeap(), 0, app_ep );
            HeapFree( GetProcessHeap(), 0, dep_name );
            HeapFree( GetProcessHeap(), 0, dep_minver );
            HeapFree( GetProcessHeap(), 0, dep_pub );

            if (!self_closing)
            {
                if (depth >= APPX_MAX_XML_DEPTH)
                {
                    free_parsed_manifest( out );
                    return FALSE;
                }
                stack_ptr[depth] = local_tag;
                stack_len[depth] = local_len;
                depth++;
            }
        }
    }

    if (!out->has_identity)
    {
        free_parsed_manifest( out );
        return FALSE;
    }
    return TRUE;
}

static BOOL load_manifest_from_file( const WCHAR *manifest_path, const WCHAR *root_override,
                                     struct parsed_appx_manifest *out )
{
    WCHAR *xml = NULL, *parent = NULL, *canon_root = NULL;
    size_t xml_len = 0;

    if (!read_manifest_file( manifest_path, &xml, &xml_len ))
        return FALSE;

    if (!parse_appx_manifest_xml( xml, xml_len, out ))
    {
        HeapFree( GetProcessHeap(), 0, xml );
        return FALSE;
    }
    HeapFree( GetProcessHeap(), 0, xml );

    if (root_override)
    {
        canon_root = canonicalize_dir_path( root_override );
    }
    else if (get_parent_directory( manifest_path, &parent, NULL ))
    {
        canon_root = canonicalize_dir_path( parent );
        HeapFree( GetProcessHeap(), 0, parent );
    }

    if (!canon_root)
    {
        free_parsed_manifest( out );
        return FALSE;
    }
    out->pkg.path = canon_root;
    return TRUE;
}

static WCHAR *lookup_registered_package_path( const WCHAR *full_name )
{
    static const WCHAR reg_prefix[] = L"Software\\Wine\\AppX\\Packages\\";
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    static const WCHAR * const value_names[2] = { L"Path", L"InstallLocation" };
    size_t fn_len = wcslen( full_name );
    WCHAR *subkey;
    int r, v;

    subkey = HeapAlloc( GetProcessHeap(), 0, (ARRAY_SIZE(reg_prefix) + fn_len) * sizeof(WCHAR) );
    if (!subkey) return NULL;
    memcpy( subkey, reg_prefix, (ARRAY_SIZE(reg_prefix) - 1) * sizeof(WCHAR) );
    memcpy( subkey + ARRAY_SIZE(reg_prefix) - 1, full_name, (fn_len + 1) * sizeof(WCHAR) );

    for (r = 0; r < 2; r++)
    {
        HKEY key = NULL;
        if (RegOpenKeyExW( roots[r], subkey, 0, KEY_READ, &key ) != ERROR_SUCCESS)
            continue;

        for (v = 0; v < 2; v++)
        {
            DWORD type = 0, cb = 0;
            if (RegQueryValueExW( key, value_names[v], NULL, &type, NULL, &cb ) == ERROR_SUCCESS &&
                (type == REG_SZ || type == REG_EXPAND_SZ) && cb >= sizeof(WCHAR) && cb <= 65536)
            {
                DWORD alloc_cb = cb;
                WCHAR *buf = HeapAlloc( GetProcessHeap(), 0, alloc_cb + sizeof(WCHAR) );
                if (buf)
                {
                    if (RegQueryValueExW( key, value_names[v], NULL, &type, (BYTE *)buf, &cb ) == ERROR_SUCCESS &&
                        (type == REG_SZ || type == REG_EXPAND_SZ) && cb >= sizeof(WCHAR) && cb <= alloc_cb)
                    {
                        WCHAR *canon;
                        DWORD attrs;
                        buf[cb / sizeof(WCHAR)] = 0;
                        canon = canonicalize_dir_path( buf );
                        HeapFree( GetProcessHeap(), 0, buf );
                        if (canon)
                        {
                            attrs = GetFileAttributesW( canon );
                            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
                            {
                                RegCloseKey( key );
                                HeapFree( GetProcessHeap(), 0, subkey );
                                return canon;
                            }
                            HeapFree( GetProcessHeap(), 0, canon );
                        }
                    }
                    else
                    {
                        HeapFree( GetProcessHeap(), 0, buf );
                    }
                }
            }
        }
        RegCloseKey( key );
    }

    HeapFree( GetProcessHeap(), 0, subkey );
    return NULL;
}

static BOOL build_package_entry_from_fullname( const WCHAR *full_name, const WCHAR *dir_path,
                                               struct appx_package_entry *out )
{
    struct parsed_package_full_name parsed;
    WCHAR *manifest_path;

    memset( out, 0, sizeof(*out) );
    if (!parse_package_full_name( full_name, &parsed )) return FALSE;

    if (dir_path && (manifest_path = join_path_2( dir_path, L"AppxManifest.xml" )))
    {
        struct parsed_appx_manifest *manifest = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*manifest) );
        if (manifest && load_manifest_from_file( manifest_path, dir_path, manifest ))
        {
            HeapFree( GetProcessHeap(), 0, manifest_path );
            if (!wcsicmp( manifest->pkg.full_name, full_name ))
            {
                *out = manifest->pkg;
                manifest->pkg.publisher = NULL;
                manifest->pkg.path = NULL;
                free_parsed_manifest( manifest );
                HeapFree( GetProcessHeap(), 0, manifest );
                return TRUE;
            }
            free_parsed_manifest( manifest );
        }
        else
        {
            HeapFree( GetProcessHeap(), 0, manifest_path );
        }
        HeapFree( GetProcessHeap(), 0, manifest );
    }

    memcpy( out->name, parsed.name, parsed.name_len * sizeof(WCHAR) );
    out->name[parsed.name_len] = 0;
    out->version = parsed.version;
    out->arch = parsed.arch;
    if (parsed.resource_len)
        memcpy( out->resource_id, parsed.resource_id, parsed.resource_len * sizeof(WCHAR) );
    out->resource_id[parsed.resource_len] = 0;
    memcpy( out->publisher_id, parsed.publisher_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    if (!populate_package_names( out )) return FALSE;
    if (dir_path)
    {
        out->path = canonicalize_dir_path( dir_path );
        if (!out->path) return FALSE;
    }
    return TRUE;
}

static BOOL package_already_in_list( const struct appx_package_entry *list, UINT32 count, const WCHAR *full_name )
{
    UINT32 i;
    for (i = 0; i < count; i++)
        if (!wcsicmp( list[i].full_name, full_name )) return TRUE;
    return FALSE;
}

static UINT32 get_current_process_package_arch( void )
{
#if defined(__x86_64__)
    return PROCESSOR_ARCHITECTURE_AMD64;
#elif defined(__i386__)
    return PROCESSOR_ARCHITECTURE_INTEL;
#elif defined(__aarch64__)
    return PROCESSOR_ARCHITECTURE_ARM64;
#elif defined(__arm__)
    return PROCESSOR_ARCHITECTURE_ARM;
#else
    return PROCESSOR_ARCHITECTURE_NEUTRAL;
#endif
}

static BOOL arch_matches_process( UINT32 arch )
{
    return arch == get_current_process_package_arch() || arch == PROCESSOR_ARCHITECTURE_NEUTRAL;
}

static BOOL arch_matches_mask( UINT32 arch, DWORD arch_mask )
{
    if (!arch_mask)
        return arch_matches_process( arch );

    switch (arch)
    {
    case PROCESSOR_ARCHITECTURE_NEUTRAL: return (arch_mask & 0x01) != 0;
    case PROCESSOR_ARCHITECTURE_INTEL:   return (arch_mask & 0x02) != 0;
    case PROCESSOR_ARCHITECTURE_AMD64:   return (arch_mask & 0x04) != 0;
    case PROCESSOR_ARCHITECTURE_ARM:     return (arch_mask & 0x08) != 0;
    case PROCESSOR_ARCHITECTURE_ARM64:   return (arch_mask & 0x10) != 0;
    default:                             return FALSE;
    }
}

static BOOL is_better_dep_candidate( UINT32 cand_arch, UINT64 cand_ver,
                                     UINT32 best_arch, UINT64 best_ver )
{
    UINT32 proc_arch = get_current_process_package_arch();
    BOOL cand_exact = (cand_arch == proc_arch);
    BOOL best_exact = (best_arch == proc_arch);

    if (cand_exact != best_exact) return cand_exact;
    return cand_ver > best_ver;
}

static BOOL lookup_registered_package_is_framework( const WCHAR *full_name )
{
    static const WCHAR reg_prefix[] = L"Software\\Wine\\AppX\\Packages\\";
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    size_t fn_len = wcslen( full_name );
    WCHAR *subkey;
    int r;
    BOOL is_fw = FALSE;

    subkey = HeapAlloc( GetProcessHeap(), 0, (ARRAY_SIZE(reg_prefix) + fn_len) * sizeof(WCHAR) );
    if (!subkey) return FALSE;
    memcpy( subkey, reg_prefix, (ARRAY_SIZE(reg_prefix) - 1) * sizeof(WCHAR) );
    memcpy( subkey + ARRAY_SIZE(reg_prefix) - 1, full_name, (fn_len + 1) * sizeof(WCHAR) );

    for (r = 0; r < 2; r++)
    {
        HKEY key = NULL;
        DWORD type = 0, val = 0, cb = sizeof(val);
        if (RegOpenKeyExW( roots[r], subkey, 0, KEY_READ, &key ) != ERROR_SUCCESS)
            continue;
        if (RegQueryValueExW( key, L"Framework", NULL, &type, (BYTE *)&val, &cb ) == ERROR_SUCCESS &&
            type == REG_DWORD)
        {
            is_fw = (val != 0);
            RegCloseKey( key );
            break;
        }
        RegCloseKey( key );
    }

    HeapFree( GetProcessHeap(), 0, subkey );
    return is_fw;
}

static void resolve_manifest_dependencies_depth( const struct appx_dependency_decl *deps, UINT32 dep_count,
                                                 const WCHAR *root_dir, struct appx_package_entry *list,
                                                 UINT32 *list_count, UINT32 depth )
{
    static const HKEY reg_roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    WCHAR *parent_dir = NULL;
    UINT32 d;

    if (!dep_count || !root_dir || depth >= 4) return;
    get_parent_directory( root_dir, &parent_dir, NULL );

    for (d = 0; d < dep_count && *list_count < APPX_MAX_GRAPH_PACKAGES; d++)
    {
        const struct appx_dependency_decl *dep = &deps[d];
        struct appx_package_entry best;
        BOOL have_best = FALSE;
        int r;

        memset( &best, 0, sizeof(best) );

        /* 1. Search registered packages in HKCU / HKLM */
        for (r = 0; r < 2; r++)
        {
            HKEY pkg_root = NULL;
            DWORD idx;

            if (RegOpenKeyExW( reg_roots[r], L"Software\\Wine\\AppX\\Packages", 0,
                               KEY_READ, &pkg_root ) != ERROR_SUCCESS)
                continue;

            for (idx = 0; idx < APPX_MAX_REG_SUBKEYS; idx++)
            {
                WCHAR key_name[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
                DWORD name_len = ARRAY_SIZE(key_name);
                struct parsed_package_full_name parsed;
                WCHAR *reg_path;
                struct appx_package_entry cand;

                if (RegEnumKeyExW( pkg_root, idx, key_name, &name_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
                    break;
                if (!parse_package_full_name( key_name, &parsed )) continue;
                if (!arch_matches_process( parsed.arch )) continue;
                if (parsed.name_len != wcslen( dep->name ) || wcsnicmp( parsed.name, dep->name, parsed.name_len ))
                    continue;
                if (parsed.version.Version < dep->min_version.Version) continue;
                if (dep->has_publisher && wcsicmp( parsed.publisher_id, dep->publisher_id )) continue;
                if (have_best && !is_better_dep_candidate( parsed.arch, parsed.version.Version,
                                                           best.arch, best.version.Version ))
                    continue;

                reg_path = lookup_registered_package_path( key_name );
                if (!reg_path) continue;

                if (build_package_entry_from_fullname( key_name, reg_path, &cand ))
                {
                    if (!(cand.flags & APPX_ENTRY_FRAMEWORK) && lookup_registered_package_is_framework( key_name ))
                        cand.flags |= APPX_ENTRY_FRAMEWORK;
                    if (have_best) free_package_entry( &best );
                    best = cand;
                    have_best = TRUE;
                }
                HeapFree( GetProcessHeap(), 0, reg_path );
            }
            RegCloseKey( pkg_root );
        }

        /* 2. Search sibling directories of PackageRoot */
        if (parent_dir)
        {
            WCHAR *pattern = join_path_2( parent_dir, L"*" );
            if (pattern)
            {
                WIN32_FIND_DATAW fd;
                HANDLE hfind = FindFirstFileW( pattern, &fd );
                struct parsed_appx_manifest *sib = NULL;
                UINT32 scanned = 0;

                HeapFree( GetProcessHeap(), 0, pattern );
                if (hfind != INVALID_HANDLE_VALUE)
                    sib = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sib) );
                if (hfind != INVALID_HANDLE_VALUE && sib)
                {
                    do
                    {
                        WCHAR *sib_dir, *sib_manifest;

                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                        if (!wcscmp( fd.cFileName, L"." ) || !wcscmp( fd.cFileName, L".." )) continue;
                        if (++scanned > APPX_MAX_SIBLING_DIRS) break;

                        sib_dir = join_path_2( parent_dir, fd.cFileName );
                        if (!sib_dir) continue;
                        if (!wcsicmp( sib_dir, root_dir ))
                        {
                            HeapFree( GetProcessHeap(), 0, sib_dir );
                            continue;
                        }
                        sib_manifest = join_path_2( sib_dir, L"AppxManifest.xml" );
                        if (sib_manifest && load_manifest_from_file( sib_manifest, sib_dir, sib ))
                        {
                            BOOL match = arch_matches_process( sib->pkg.arch ) &&
                                         !wcsicmp( sib->pkg.name, dep->name ) &&
                                         sib->pkg.version.Version >= dep->min_version.Version &&
                                         (!dep->has_publisher || !wcsicmp( sib->pkg.publisher_id, dep->publisher_id )) &&
                                         (!have_best || is_better_dep_candidate( sib->pkg.arch, sib->pkg.version.Version,
                                                                                 best.arch, best.version.Version ));
                            if (match)
                            {
                                if (have_best) free_package_entry( &best );
                                best = sib->pkg;
                                sib->pkg.publisher = NULL;
                                sib->pkg.path = NULL;
                                have_best = TRUE;
                            }
                            free_parsed_manifest( sib );
                        }
                        HeapFree( GetProcessHeap(), 0, sib_manifest );
                        HeapFree( GetProcessHeap(), 0, sib_dir );
                    }
                    while (FindNextFileW( hfind, &fd ));
                }
                HeapFree( GetProcessHeap(), 0, sib );
                if (hfind != INVALID_HANDLE_VALUE) FindClose( hfind );
            }
        }

        if (have_best)
        {
            if (!package_already_in_list( list, *list_count, best.full_name ))
            {
                const WCHAR *dep_path = best.path;
                best.flags |= APPX_ENTRY_DIRECT;
                list[(*list_count)++] = best;

                /* Transitive framework dependency resolution */
                if (depth + 1 < 4 && dep_path && *list_count < APPX_MAX_GRAPH_PACKAGES)
                {
                    WCHAR *dep_manifest_path = join_path_2( dep_path, L"AppxManifest.xml" );
                    if (dep_manifest_path)
                    {
                        struct parsed_appx_manifest *dep_m = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*dep_m) );
                        if (dep_m && load_manifest_from_file( dep_manifest_path, dep_path, dep_m ))
                        {
                            if (dep_m->dep_count > 0)
                                resolve_manifest_dependencies_depth( dep_m->deps, dep_m->dep_count, dep_path,
                                                                     list, list_count, depth + 1 );
                            free_parsed_manifest( dep_m );
                        }
                        HeapFree( GetProcessHeap(), 0, dep_m );
                        HeapFree( GetProcessHeap(), 0, dep_manifest_path );
                    }
                }
            }
            else
            {
                free_package_entry( &best );
            }
        }
    }

    HeapFree( GetProcessHeap(), 0, parent_dir );
}

static void resolve_manifest_dependencies( const struct appx_dependency_decl *deps, UINT32 dep_count,
                                           const WCHAR *root_dir, struct appx_package_entry *list,
                                           UINT32 *list_count )
{
    resolve_manifest_dependencies_depth( deps, dep_count, root_dir, list, list_count, 0 );
}

static void register_package_graph_dll_dirs( const struct appx_process_state *st )
{
    UINT32 i;
    BOOL added_any = FALSE;

    if (!st || !st->has_package || st->package_count <= 1)
        return;

    for (i = 1; i < st->package_count; i++)
    {
        if (st->packages[i].path && st->packages[i].path[0])
        {
            UNICODE_STRING ustr;
            void *cookie = NULL;
            RtlInitUnicodeString( &ustr, st->packages[i].path );
            if (LdrAddDllDirectory( &ustr, &cookie ) == STATUS_SUCCESS)
            {
                TRACE( "Added framework dependency DLL directory %s (cookie %p)\n",
                       debugstr_w(st->packages[i].path), cookie );
                added_any = TRUE;
            }
        }
    }

    if (added_any)
        LdrSetDefaultDllDirectories( LOAD_LIBRARY_SEARCH_DEFAULT_DIRS );
}

static BOOL rel_path_eq_ci( const WCHAR *a, const WCHAR *b )
{
    if (!a || !b) return FALSE;
    while (a[0] == '.' && (a[1] == '\\' || a[1] == '/')) a += 2;
    while (*a == '\\' || *a == '/') a++;
    while (b[0] == '.' && (b[1] == '\\' || b[1] == '/')) b += 2;
    while (*b == '\\' || *b == '/') b++;

    while (*a && *b)
    {
        WCHAR ca = (*a == '/') ? '\\' : ascii_tolower( *a );
        WCHAR cb = (*b == '/') ? '\\' : ascii_tolower( *b );
        if (ca != cb) return FALSE;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

static BOOL populate_state_from_manifest( struct parsed_appx_manifest *m, const WCHAR *exe_rel_path,
                                          const WCHAR *env_appid, BOOL require_exe_match,
                                          BOOL resolve_deps, struct appx_process_state *st )
{
    int selected = -1;
    UINT32 i;

    if (require_exe_match)
    {
        BOOL matched = FALSE;
        for (i = 0; i < m->app_count; i++)
        {
            if (rel_path_eq_ci( m->apps[i].executable, exe_rel_path ))
            {
                selected = (int)i;
                matched = TRUE;
                break;
            }
        }
        if (!matched) return FALSE;
    }

    if (env_appid && *env_appid)
    {
        for (i = 0; i < m->app_count; i++)
        {
            if (!wcsicmp( m->apps[i].id, env_appid ))
            {
                selected = (int)i;
                break;
            }
        }
    }

    if (selected < 0 && exe_rel_path && *exe_rel_path)
    {
        for (i = 0; i < m->app_count; i++)
        {
            if (rel_path_eq_ci( m->apps[i].executable, exe_rel_path ))
            {
                selected = (int)i;
                break;
            }
        }
    }

    if (selected < 0 && m->app_count > 0)
        selected = 0;

    /* Transfer main package to packages[0] */
    st->packages[0] = m->pkg;
    st->packages[0].flags |= APPX_ENTRY_MAIN | APPX_ENTRY_DIRECT;
    m->pkg.publisher = NULL;
    m->pkg.path = NULL;
    st->package_count = 1;

    /* Move selected app to apps[0] so GetCurrentPackageApplicationContext(0, ...) returns active app */
    if (m->app_count > 0)
    {
        UINT32 dst_idx = 0;
        if (selected >= 0)
        {
            st->apps[dst_idx++] = m->apps[selected];
            m->apps[selected].executable = NULL;
            m->apps[selected].entry_point = NULL;
        }
        for (i = 0; i < m->app_count; i++)
        {
            if ((int)i == selected) continue;
            st->apps[dst_idx++] = m->apps[i];
            m->apps[i].executable = NULL;
            m->apps[i].entry_point = NULL;
        }
        st->app_count = dst_idx;
        for (i = 0; i < st->app_count; i++)
        {
            swprintf( st->apps[i].aumid, ARRAY_SIZE(st->apps[i].aumid), L"%s!%s",
                      st->packages[0].family_name, st->apps[i].id );
        }
        wcscpy( st->active_praid, st->apps[0].id );
        wcscpy( st->active_aumid, st->apps[0].aumid );
        st->is_uwp = st->apps[0].is_uwp;
    }
    else
    {
        if (env_appid && is_valid_praid( env_appid, wcslen( env_appid ) ))
            wcscpy( st->active_praid, env_appid );
        else
            wcscpy( st->active_praid, L"App" );
        swprintf( st->active_aumid, ARRAY_SIZE(st->active_aumid), L"%s!%s",
                  st->packages[0].family_name, st->active_praid );
        st->is_uwp = FALSE;
    }

    if (resolve_deps && m->dep_count > 0)
        resolve_manifest_dependencies( m->deps, m->dep_count, st->packages[0].path,
                                       st->packages, &st->package_count );

    st->has_package = TRUE;
    return TRUE;
}

static BOOL discover_package_for_exe( const WCHAR *exe_path, const WCHAR *env_appid,
                                      BOOL resolve_deps, struct appx_process_state *st )
{
    WCHAR *exe_dir = NULL, *parent_dir = NULL, *manifest_path = NULL;
    const WCHAR *exe_rel = NULL;
    struct parsed_appx_manifest *manifest = NULL;
    BOOL ret = FALSE;

    if (!exe_path || !get_parent_directory( exe_path, &exe_dir, &exe_rel ))
        return FALSE;

    manifest = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*manifest) );
    if (!manifest) goto done;

    /* Check <ExeDir>\AppxManifest.xml */
    if ((manifest_path = join_path_2( exe_dir, L"AppxManifest.xml" )))
    {
        if (load_manifest_from_file( manifest_path, exe_dir, manifest ))
        {
            ret = populate_state_from_manifest( manifest, exe_rel, env_appid, FALSE, resolve_deps, st );
            free_parsed_manifest( manifest );
        }
        HeapFree( GetProcessHeap(), 0, manifest_path );
        if (ret) goto done;
    }

    /* Check <ExeDir>\..\AppxManifest.xml (requires matching <Application Executable="...">) */
    if (get_parent_directory( exe_dir, &parent_dir, NULL ))
    {
        size_t plen = wcslen( parent_dir );
        const WCHAR *sub_rel = exe_path + plen;
        while (*sub_rel == '\\' || *sub_rel == '/') sub_rel++;

        if ((manifest_path = join_path_2( parent_dir, L"AppxManifest.xml" )))
        {
            if (load_manifest_from_file( manifest_path, parent_dir, manifest ))
            {
                ret = populate_state_from_manifest( manifest, sub_rel, env_appid, TRUE, resolve_deps, st );
                free_parsed_manifest( manifest );
            }
            HeapFree( GetProcessHeap(), 0, manifest_path );
        }
    }

done:
    HeapFree( GetProcessHeap(), 0, manifest );
    HeapFree( GetProcessHeap(), 0, parent_dir );
    HeapFree( GetProcessHeap(), 0, exe_dir );
    return ret;
}

static WCHAR *get_current_exe_path(void)
{
    DWORD cap = MAX_PATH;

    for (;;)
    {
        WCHAR *buf = HeapAlloc( GetProcessHeap(), 0, cap * sizeof(WCHAR) );
        DWORD len;

        if (!buf) return NULL;
        len = GetModuleFileNameW( NULL, buf, cap );
        if (!len)
        {
            HeapFree( GetProcessHeap(), 0, buf );
            return NULL;
        }
        if (len < cap - 1) return buf;
        HeapFree( GetProcessHeap(), 0, buf );
        if (cap >= 32768) return NULL;
        cap *= 2;
    }
}

static BOOL CALLBACK init_process_package_state( INIT_ONCE *once, void *param, void **context )
{
    WCHAR *env_manifest = NULL, *env_appid = NULL, *env_fullname = NULL;
    WCHAR *env_pkgpath = NULL, *env_desktop = NULL, *exe_path = NULL;
    struct parsed_appx_manifest *manifest = NULL;

    memset( &process_package_state, 0, sizeof(process_package_state) );

    env_appid = query_env_var_dup( L"WINE_APPX_APPID" );
    env_manifest = query_env_var_dup( L"WINE_APPX_MANIFEST" );
    exe_path = get_current_exe_path();

    /* Priority 1: Explicit WINE_APPX_MANIFEST override */
    if (env_manifest)
    {
        manifest = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*manifest) );
        if (manifest && load_manifest_from_file( env_manifest, NULL, manifest ))
        {
            const WCHAR *rel = NULL;
            if (exe_path && manifest->pkg.path)
            {
                size_t rlen = wcslen( manifest->pkg.path );
                if (rlen > 0 && !wcsnicmp( exe_path, manifest->pkg.path, rlen ))
                {
                    if (manifest->pkg.path[rlen - 1] == '\\' || manifest->pkg.path[rlen - 1] == '/')
                        rel = exe_path + rlen;
                    else if (exe_path[rlen] == '\\' || exe_path[rlen] == '/')
                        rel = exe_path + rlen + 1;
                }
            }
            populate_state_from_manifest( manifest, rel, env_appid, FALSE, TRUE, &process_package_state );
            free_parsed_manifest( manifest );
        }
        goto done;
    }

    /* Priority 2: Adjacent <ExeDir>\AppxManifest.xml or <ExeDir>\..\AppxManifest.xml */
    if (exe_path && discover_package_for_exe( exe_path, env_appid, TRUE, &process_package_state ))
        goto done;

    /* Priority 3: Explicit WINE_PACKAGE_FULL_NAME override */
    env_fullname = query_env_var_dup( L"WINE_PACKAGE_FULL_NAME" );
    if (env_fullname && parse_package_full_name( env_fullname, &(struct parsed_package_full_name){0} ))
    {
        WCHAR *dir = NULL;
        WCHAR *mpath = NULL;

        env_pkgpath = query_env_var_dup( L"WINE_PACKAGE_PATH" );
        if (env_pkgpath)
            dir = canonicalize_dir_path( env_pkgpath );
        if (!dir)
            dir = lookup_registered_package_path( env_fullname );
        if (!dir && exe_path)
            get_parent_directory( exe_path, &dir, NULL );

        if (dir && (mpath = join_path_2( dir, L"AppxManifest.xml" )))
        {
            manifest = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*manifest) );
            if (manifest && load_manifest_from_file( mpath, dir, manifest ))
            {
                if (populate_state_from_manifest( manifest, NULL, env_appid, FALSE, TRUE,
                                                  &process_package_state ))
                {
                    wcscpy( process_package_state.packages[0].full_name, env_fullname );
                    free_parsed_manifest( manifest );
                    HeapFree( GetProcessHeap(), 0, mpath );
                    HeapFree( GetProcessHeap(), 0, dir );
                    goto done;
                }
                free_parsed_manifest( manifest );
            }
            HeapFree( GetProcessHeap(), 0, mpath );
        }

        if (build_package_entry_from_fullname( env_fullname, dir, &process_package_state.packages[0] ))
        {
            process_package_state.packages[0].flags |= APPX_ENTRY_MAIN | APPX_ENTRY_DIRECT;
            process_package_state.package_count = 1;
            if (env_appid && is_valid_praid( env_appid, wcslen( env_appid ) ))
                wcscpy( process_package_state.active_praid, env_appid );
            else
                wcscpy( process_package_state.active_praid, L"App" );
            swprintf( process_package_state.active_aumid, ARRAY_SIZE(process_package_state.active_aumid),
                      L"%s!%s", process_package_state.packages[0].family_name,
                      process_package_state.active_praid );

            wcscpy( process_package_state.apps[0].id, process_package_state.active_praid );
            wcscpy( process_package_state.apps[0].aumid, process_package_state.active_aumid );
            env_desktop = query_env_var_dup( L"WINE_APPX_DESKTOP" );
            process_package_state.is_uwp = !(env_desktop && !wcscmp( env_desktop, L"1" ));
            process_package_state.apps[0].is_uwp = process_package_state.is_uwp;
            process_package_state.app_count = 1;
            process_package_state.has_package = TRUE;
        }
        HeapFree( GetProcessHeap(), 0, dir );
    }

done:
    if (process_package_state.has_package)
        register_package_graph_dll_dirs( &process_package_state );

    HeapFree( GetProcessHeap(), 0, manifest );
    HeapFree( GetProcessHeap(), 0, env_desktop );
    HeapFree( GetProcessHeap(), 0, env_pkgpath );
    HeapFree( GetProcessHeap(), 0, env_fullname );
    HeapFree( GetProcessHeap(), 0, env_manifest );
    HeapFree( GetProcessHeap(), 0, env_appid );
    HeapFree( GetProcessHeap(), 0, exe_path );
    return TRUE;
}

static const struct appx_process_state *get_process_package_state(void)
{
    InitOnceExecuteOnce( &process_package_once, init_process_package_state, NULL, NULL );
    return &process_package_state;
}

/* =========================================================================
 * Internal Helpers Called by main.c (AppPolicyGet*) & loader.c
 * ========================================================================= */

void appmodel_get_process_policy_mode( BOOL *is_packaged, BOOL *is_uwp )
{
    const struct appx_process_state *st = get_process_package_state();
    *is_packaged = st->has_package;
    *is_uwp = st->has_package && st->is_uwp;
}

static BOOL is_path_within_root( const WCHAR *root, const WCHAR *candidate )
{
    size_t rlen = wcslen( root );
    size_t clen = wcslen( candidate );

    if (!rlen || clen <= rlen) return FALSE;
    if (wcsnicmp( candidate, root, rlen )) return FALSE;
    if (root[rlen - 1] == '\\') return TRUE;
    return candidate[rlen] == '\\';
}

static WCHAR *get_final_path_by_handle_dup( HANDLE h )
{
    DWORD len = GetFinalPathNameByHandleW( h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
    WCHAR *buf;
    DWORD res;
    size_t i;

    if (!len) return NULL;
    buf = HeapAlloc( GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR) );
    if (!buf) return NULL;
    res = GetFinalPathNameByHandleW( h, buf, len + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS );
    if (!res || res > len)
    {
        HeapFree( GetProcessHeap(), 0, buf );
        return NULL;
    }
    buf[res] = 0;
    for (i = 0; i < res; i++)
        if (buf[i] == '/') buf[i] = '\\';
    return buf;
}

static BOOL verify_final_path_within_root( const WCHAR *root, const WCHAR *target )
{
    HANDLE hroot, htarget;
    WCHAR *final_root = NULL, *final_target = NULL;
    BOOL ok = FALSE;
    size_t rlen;

    hroot = CreateFileW( root, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
    if (hroot == INVALID_HANDLE_VALUE) return FALSE;

    htarget = CreateFileW( target, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
    if (htarget == INVALID_HANDLE_VALUE)
    {
        CloseHandle( hroot );
        return FALSE;
    }

    final_root = get_final_path_by_handle_dup( hroot );
    final_target = get_final_path_by_handle_dup( htarget );
    CloseHandle( htarget );
    CloseHandle( hroot );

    if (final_root && final_target)
    {
        rlen = wcslen( final_root );
        while (rlen > 7 && final_root[rlen - 1] == '\\')
            final_root[--rlen] = 0;
        if (rlen > 3 && final_root[1] == ':' && final_root[rlen - 1] == '\\')
            final_root[--rlen] = 0;
        ok = is_path_within_root( final_root, final_target );
    }

    HeapFree( GetProcessHeap(), 0, final_target );
    HeapFree( GetProcessHeap(), 0, final_root );
    return ok;
}

BOOL appmodel_resolve_packaged_library( const WCHAR *rel_name, WCHAR **resolved_out, DWORD *err_out )
{
    const struct appx_process_state *st;
    const WCHAR *p;
    size_t len;
    UINT32 i;

    *resolved_out = NULL;
    *err_out = ERROR_SUCCESS;

    /* Argument validation runs BEFORE package context check */
    if (!rel_name || !*rel_name)
    {
        *err_out = ERROR_INVALID_PARAMETER;
        return FALSE;
    }

    len = wcslen( rel_name );
    if (rel_name[0] == '\\' || rel_name[0] == '/' ||
        rel_name[len - 1] == '\\' || rel_name[len - 1] == '/')
    {
        *err_out = ERROR_INVALID_PARAMETER;
        return FALSE;
    }

    /* Reject control chars, drive/ADS colons, and ".." / trailing-space/dot traversal segments */
    p = rel_name;
    while (*p)
    {
        const WCHAR *seg = p;
        size_t seg_len, trim;

        while (*p && *p != '\\' && *p != '/')
        {
            if (*p == ':' || *p < 0x20)
            {
                *err_out = ERROR_INVALID_PARAMETER;
                return FALSE;
            }
            p++;
        }
        seg_len = p - seg;
        trim = seg_len;
        while (trim > 0 && seg[trim - 1] == ' ') trim--;
        if (trim == 2 && seg[0] == '.' && seg[1] == '.')
        {
            *err_out = ERROR_INVALID_PARAMETER;
            return FALSE;
        }
        while (trim > 0 && (seg[trim - 1] == ' ' || seg[trim - 1] == '.')) trim--;
        if (trim == 0 && seg_len > 0 && !(seg_len == 1 && seg[0] == '.'))
        {
            *err_out = ERROR_INVALID_PARAMETER;
            return FALSE;
        }
        if (*p) p++;
    }

    st = get_process_package_state();
    {
        struct appx_package_entry combined[APPX_MAX_GRAPH_PACKAGES];
        UINT32 combined_count = 0;
        struct dyn_pkg_dep_ctx *ctx;

        RtlAcquireSRWLockShared( &dyn_dep_lock );
        if (st->has_package)
        {
            for (i = 0; i < st->package_count && combined_count < APPX_MAX_GRAPH_PACKAGES; i++)
                combined[combined_count++] = st->packages[i];
        }
        LIST_FOR_EACH_ENTRY( ctx, &dyn_dep_ctxs, struct dyn_pkg_dep_ctx, entry )
        {
            if (combined_count < APPX_MAX_GRAPH_PACKAGES &&
                !package_already_in_list( combined, combined_count, ctx->pkg.full_name ))
                combined[combined_count++] = ctx->pkg;
        }

        if (combined_count == 0)
        {
            RtlReleaseSRWLockShared( &dyn_dep_lock );
            *err_out = APPMODEL_ERROR_NO_PACKAGE;
            return FALSE;
        }

        for (i = 0; i < combined_count; i++)
        {
            const WCHAR *root = combined[i].path;
            WCHAR *joined, *canon;
            DWORD full_len, res_len, attrs;
            size_t j;
            const WCHAR *leaf;
            BOOL has_dot;

            if (!root || !*root) continue;

            joined = join_path_2( root, rel_name );
            if (!joined) continue;
            for (j = 0; joined[j]; j++)
                if (joined[j] == '/') joined[j] = '\\';

            full_len = GetFullPathNameW( joined, 0, NULL, NULL );
            if (!full_len)
            {
                HeapFree( GetProcessHeap(), 0, joined );
                continue;
            }
            canon = HeapAlloc( GetProcessHeap(), 0, (full_len + 5) * sizeof(WCHAR) );
            if (!canon)
            {
                HeapFree( GetProcessHeap(), 0, joined );
                continue;
            }
            res_len = GetFullPathNameW( joined, full_len + 1, canon, NULL );
            HeapFree( GetProcessHeap(), 0, joined );
            if (!res_len || res_len >= full_len)
            {
                HeapFree( GetProcessHeap(), 0, canon );
                continue;
            }

            if (!is_path_within_root( root, canon ))
            {
                HeapFree( GetProcessHeap(), 0, canon );
                RtlReleaseSRWLockShared( &dyn_dep_lock );
                *err_out = ERROR_INVALID_PARAMETER;
                return FALSE;
            }

            attrs = GetFileAttributesW( canon );
            if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
            {
                if (!verify_final_path_within_root( root, canon ))
                {
                    HeapFree( GetProcessHeap(), 0, canon );
                    RtlReleaseSRWLockShared( &dyn_dep_lock );
                    *err_out = ERROR_INVALID_PARAMETER;
                    return FALSE;
                }
                RtlReleaseSRWLockShared( &dyn_dep_lock );
                *resolved_out = canon;
                return TRUE;
            }

            /* Try appending ".dll" if leaf filename has no extension */
            leaf = wcsrchr( canon, '\\' );
            leaf = leaf ? leaf + 1 : canon;
            has_dot = (wcschr( leaf, '.' ) != NULL);
            if (!has_dot)
            {
                wcscat( canon, L".dll" );
                attrs = GetFileAttributesW( canon );
                if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
                {
                    if (!verify_final_path_within_root( root, canon ))
                    {
                        HeapFree( GetProcessHeap(), 0, canon );
                        RtlReleaseSRWLockShared( &dyn_dep_lock );
                        *err_out = ERROR_INVALID_PARAMETER;
                        return FALSE;
                    }
                    RtlReleaseSRWLockShared( &dyn_dep_lock );
                    *resolved_out = canon;
                    return TRUE;
                }
            }

            HeapFree( GetProcessHeap(), 0, canon );
        }
        RtlReleaseSRWLockShared( &dyn_dep_lock );
    }

    *err_out = ERROR_MOD_NOT_FOUND;
    return FALSE;
}

/* =========================================================================
 * Output Formatting & Buffer Packing Helpers
 * ========================================================================= */

static LONG copy_out_wstr( const WCHAR *src, UINT32 *length, WCHAR *dst )
{
    UINT32 req = (UINT32)wcslen( src ) + 1;

    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    memcpy( dst, src, req * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

static LONG pack_package_id( const struct appx_package_entry *pkg, BOOL include_publisher,
                             UINT32 *buffer_length, BYTE *buffer )
{
    PACKAGE_ID *id = (PACKAGE_ID *)buffer;
    size_t name_len = wcslen( pkg->name );
    BOOL has_pub = include_publisher && pkg->publisher != NULL;
    size_t pub_len = has_pub ? wcslen( pkg->publisher ) : 0;
    size_t res_len = wcslen( pkg->resource_id );
    UINT32 size, cap;

    size = (UINT32)sizeof(*id) +
           (UINT32)((name_len + 1 + (has_pub ? pub_len + 1 : 0) +
                     res_len + 1 + PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR));
    cap = *buffer_length;
    *buffer_length = size;
    if (cap < size)
        return ERROR_INSUFFICIENT_BUFFER;

    memset( id, 0, sizeof(*id) );
    id->processorArchitecture = pkg->arch;
    id->version = pkg->version;
    buffer += sizeof(*id);

    id->name = (WCHAR *)buffer;
    memcpy( id->name, pkg->name, (name_len + 1) * sizeof(WCHAR) );
    buffer += (name_len + 1) * sizeof(WCHAR);

    if (has_pub)
    {
        id->publisher = (WCHAR *)buffer;
        memcpy( id->publisher, pkg->publisher, (pub_len + 1) * sizeof(WCHAR) );
        buffer += (pub_len + 1) * sizeof(WCHAR);
    }

    id->resourceId = (WCHAR *)buffer;
    memcpy( id->resourceId, pkg->resource_id, (res_len + 1) * sizeof(WCHAR) );
    buffer += (res_len + 1) * sizeof(WCHAR);

    id->publisherId = (WCHAR *)buffer;
    memcpy( id->publisherId, pkg->publisher_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    return ERROR_SUCCESS;
}

static BOOL package_matches_filter( const struct appx_package_entry *pkg, UINT32 flags )
{
    UINT32 eff = flags;
    UINT32 type_mask;

    if (!(eff & (PACKAGE_FILTER_STATIC | PACKAGE_FILTER_DYNAMIC)))
        eff |= PACKAGE_FILTER_STATIC;

    if (pkg->flags & APPX_ENTRY_DYNAMIC)
    {
        if (!(eff & PACKAGE_FILTER_DYNAMIC)) return FALSE;
    }
    else
    {
        if (!(eff & PACKAGE_FILTER_STATIC)) return FALSE;
    }

    type_mask = flags & (PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT |
                         PACKAGE_FILTER_RESOURCE | PACKAGE_FILTER_BUNDLE |
                         PACKAGE_FILTER_OPTIONAL);
    if (!type_mask) return TRUE;

    if ((type_mask & PACKAGE_FILTER_HEAD) && (pkg->flags & APPX_ENTRY_MAIN)) return TRUE;
    if ((type_mask & PACKAGE_FILTER_DIRECT) && (pkg->flags & (APPX_ENTRY_MAIN | APPX_ENTRY_DIRECT))) return TRUE;
    if ((type_mask & PACKAGE_FILTER_RESOURCE) && (pkg->flags & APPX_ENTRY_RESOURCE)) return TRUE;
    if ((type_mask & PACKAGE_FILTER_BUNDLE) && (pkg->flags & APPX_ENTRY_BUNDLE)) return TRUE;
    if ((type_mask & PACKAGE_FILTER_OPTIONAL) && (pkg->flags & APPX_ENTRY_OPTIONAL)) return TRUE;
    return FALSE;
}

static LONG pack_package_info_list( const struct appx_package_entry *pkgs, UINT32 pkg_count,
                                    UINT32 flags, PackagePathType path_type,
                                    UINT32 *buffer_length, BYTE *buffer, UINT32 *count )
{
    UINT32 matched_indices[APPX_MAX_GRAPH_PACKAGES];
    UINT32 matched = 0, i;
    size_t req = 0;
    BOOL include_path = (path_type != PackagePathType_MachineExternal &&
                         path_type != PackagePathType_UserExternal);
    UINT32 cap;
    PACKAGE_INFO *infos;
    BYTE *str_ptr;

    for (i = 0; i < pkg_count && matched < ARRAY_SIZE(matched_indices); i++)
    {
        if (package_matches_filter( &pkgs[i], flags ))
            matched_indices[matched++] = i;
    }

    if (matched == 0)
    {
        *buffer_length = 0;
        if (count) *count = 0;
        return ERROR_SUCCESS;
    }

    req = (size_t)matched * sizeof(PACKAGE_INFO);
    for (i = 0; i < matched; i++)
    {
        const struct appx_package_entry *e = &pkgs[matched_indices[i]];
        if (include_path && e->path)
            req += (wcslen( e->path ) + 1) * sizeof(WCHAR);
        req += (wcslen( e->full_name ) + 1) * sizeof(WCHAR);
        req += (wcslen( e->family_name ) + 1) * sizeof(WCHAR);
        req += (wcslen( e->name ) + 1) * sizeof(WCHAR);
        if (e->publisher)
            req += (wcslen( e->publisher ) + 1) * sizeof(WCHAR);
        req += (wcslen( e->resource_id ) + 1) * sizeof(WCHAR);
        req += (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR);
    }

    if (req > 0x7FFFFFFFu)
        return ERROR_OUTOFMEMORY;

    cap = *buffer_length;
    *buffer_length = (UINT32)req;
    if (count) *count = matched;
    if (cap < req)
        return ERROR_INSUFFICIENT_BUFFER;

    infos = (PACKAGE_INFO *)buffer;
    str_ptr = buffer + matched * sizeof(PACKAGE_INFO);
    memset( infos, 0, matched * sizeof(PACKAGE_INFO) );

    for (i = 0; i < matched; i++)
    {
        const struct appx_package_entry *e = &pkgs[matched_indices[i]];
        PACKAGE_INFO *pi = &infos[i];
        size_t len;

        pi->reserved = 0;
        pi->flags = 0;

        if (include_path && e->path)
        {
            len = (wcslen( e->path ) + 1) * sizeof(WCHAR);
            pi->path = (WCHAR *)str_ptr;
            memcpy( str_ptr, e->path, len );
            str_ptr += len;
        }

        len = (wcslen( e->full_name ) + 1) * sizeof(WCHAR);
        pi->packageFullName = (WCHAR *)str_ptr;
        memcpy( str_ptr, e->full_name, len );
        str_ptr += len;

        len = (wcslen( e->family_name ) + 1) * sizeof(WCHAR);
        pi->packageFamilyName = (WCHAR *)str_ptr;
        memcpy( str_ptr, e->family_name, len );
        str_ptr += len;

        pi->packageId.reserved = 0;
        pi->packageId.processorArchitecture = e->arch;
        pi->packageId.version = e->version;

        len = (wcslen( e->name ) + 1) * sizeof(WCHAR);
        pi->packageId.name = (WCHAR *)str_ptr;
        memcpy( str_ptr, e->name, len );
        str_ptr += len;

        if (e->publisher)
        {
            len = (wcslen( e->publisher ) + 1) * sizeof(WCHAR);
            pi->packageId.publisher = (WCHAR *)str_ptr;
            memcpy( str_ptr, e->publisher, len );
            str_ptr += len;
        }

        len = (wcslen( e->resource_id ) + 1) * sizeof(WCHAR);
        pi->packageId.resourceId = (WCHAR *)str_ptr;
        memcpy( str_ptr, e->resource_id, len );
        str_ptr += len;

        len = (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR);
        pi->packageId.publisherId = (WCHAR *)str_ptr;
        memcpy( str_ptr, e->publisher_id, len );
        str_ptr += len;
    }

    return ERROR_SUCCESS;
}

static LONG validate_process_handle_for_appmodel( HANDLE process )
{
    HANDLE token;

    if (!process) return ERROR_INVALID_PARAMETER;
    if (process == GetCurrentProcess()) return ERROR_SUCCESS;
    if (!OpenProcessToken( process, TOKEN_QUERY, &token ))
        return GetLastError();
    CloseHandle( token );
    return ERROR_SUCCESS;
}

static struct appx_process_state *query_target_process_package( HANDLE process )
{
    DWORD cap = MAX_PATH;
    WCHAR *exe_path = NULL;
    struct appx_process_state *out;

    for (;;)
    {
        DWORD size = cap;
        exe_path = HeapAlloc( GetProcessHeap(), 0, cap * sizeof(WCHAR) );
        if (!exe_path) return NULL;
        if (QueryFullProcessImageNameW( process, 0, exe_path, &size ))
            break;
        HeapFree( GetProcessHeap(), 0, exe_path );
        exe_path = NULL;
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || cap >= 32768)
            return NULL;
        cap *= 2;
    }

    out = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out) );
    if (out && !discover_package_for_exe( exe_path, NULL, FALSE, out ))
    {
        free_process_state( out );
        HeapFree( GetProcessHeap(), 0, out );
        out = NULL;
    }
    HeapFree( GetProcessHeap(), 0, exe_path );
    return out;
}

static void destroy_package_info_ref( struct _PACKAGE_INFO_REFERENCE *handle )
{
    UINT32 i;

    for (i = 0; i < handle->package_count; i++)
        free_package_entry( &handle->packages[i] );
    HeapFree( GetProcessHeap(), 0, handle );
}

static struct _PACKAGE_INFO_REFERENCE *acquire_package_info_ref( PACKAGE_INFO_REFERENCE ref )
{
    struct _PACKAGE_INFO_REFERENCE *cur, *found = NULL;

    if (!ref) return NULL;
    RtlAcquireSRWLockExclusive( &package_info_lock );
    LIST_FOR_EACH_ENTRY( cur, &package_info_list, struct _PACKAGE_INFO_REFERENCE, entry )
    {
        if (cur == ref && !cur->closed)
        {
            cur->refcount++;
            found = cur;
            break;
        }
    }
    RtlReleaseSRWLockExclusive( &package_info_lock );
    return found;
}

static void release_package_info_ref( struct _PACKAGE_INFO_REFERENCE *handle )
{
    LONG refs;

    RtlAcquireSRWLockExclusive( &package_info_lock );
    refs = --handle->refcount;
    RtlReleaseSRWLockExclusive( &package_info_lock );
    if (refs == 0) destroy_package_info_ref( handle );
}

static BOOL find_package_by_fullname( const WCHAR *full_name, struct appx_package_entry *out,
                                      BOOL *is_current_main_out )
{
    const struct appx_process_state *st = get_process_package_state();
    WCHAR *reg_path;
    UINT32 i;

    if (is_current_main_out) *is_current_main_out = FALSE;

    if (st->has_package)
    {
        for (i = 0; i < st->package_count; i++)
        {
            if (!wcsicmp( st->packages[i].full_name, full_name ))
            {
                if (is_current_main_out && i == 0) *is_current_main_out = TRUE;
                return copy_package_entry( out, &st->packages[i] );
            }
        }
    }

    reg_path = lookup_registered_package_path( full_name );
    if (reg_path)
    {
        BOOL ok = build_package_entry_from_fullname( full_name, reg_path, out );
        HeapFree( GetProcessHeap(), 0, reg_path );
        if (ok)
        {
            out->flags |= APPX_ENTRY_MAIN | APPX_ENTRY_DIRECT;
            return TRUE;
        }
    }
    return FALSE;
}

/* =========================================================================
 * Exported AppModel APIs
 * ========================================================================= */

/***********************************************************************
 *         GetCurrentApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentApplicationUserModelId( UINT32 *length, WCHAR *id )
{
    const struct appx_process_state *st;

    TRACE( "(%p %p)\n", length, id );
    if (!length || (*length && !id)) return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_APPLICATION;
    return copy_out_wstr( st->active_aumid, length, id );
}

/***********************************************************************
 *         GetCurrentPackageApplicationContext   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackageApplicationContext( INT32 index, VOID *reserved,
                                                 PACKAGE_APPLICATION_CONTEXT_REFERENCE *ctx )
{
    const struct appx_process_state *st;

    TRACE( "(%d %p %p)\n", index, reserved, ctx );
    if (!ctx || reserved) return ERROR_INVALID_PARAMETER;
    *ctx = NULL;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_PACKAGE;
    if (!st->app_count) return ERROR_NOT_FOUND;
    if (index < 0 || (UINT32)index >= st->app_count) return ERROR_INVALID_INDEX;

    *ctx = (PACKAGE_APPLICATION_CONTEXT_REFERENCE)&st->apps[index];
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetCurrentPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageFamilyName( UINT32 *length, WCHAR *name )
{
    const struct appx_process_state *st;

    TRACE( "(%p %p)\n", length, name );
    if (!length || (*length && !name)) return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_PACKAGE;
    return copy_out_wstr( st->packages[0].family_name, length, name );
}

/***********************************************************************
 *         GetCurrentPackageFullName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageFullName( UINT32 *length, WCHAR *name )
{
    const struct appx_process_state *st;

    TRACE( "(%p %p)\n", length, name );
    if (!length || (*length && !name)) return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_PACKAGE;
    return copy_out_wstr( st->packages[0].full_name, length, name );
}

/***********************************************************************
 *         GetCurrentPackageId   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageId( UINT32 *len, BYTE *buffer )
{
    const struct appx_process_state *st;

    TRACE( "(%p %p)\n", len, buffer );
    if (!len || (*len && !buffer)) return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_PACKAGE;
    return pack_package_id( &st->packages[0], TRUE, len, buffer );
}

/***********************************************************************
 *         GetCurrentPackageInfo2   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackageInfo2( UINT32 flags, PackagePathType path_type, UINT32 *buffer_size,
                                    BYTE *buffer, UINT32 *count )
{
    const struct appx_process_state *st;
    struct appx_package_entry combined[APPX_MAX_GRAPH_PACKAGES];
    UINT32 combined_count = 0, i;
    struct dyn_pkg_dep_ctx *ctx;
    BOOL has_dyn = FALSE;
    LONG ret;

    TRACE( "(%#x %d %p %p %p)\n", flags, path_type, buffer_size, buffer, count );
    if (!buffer_size || (*buffer_size && !buffer) || (buffer && !count) ||
        (UINT32)path_type > PackagePathType_EffectiveExternal)
        return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();

    RtlAcquireSRWLockShared( &dyn_dep_lock );
    if (st->has_package)
    {
        for (i = 0; i < st->package_count && combined_count < APPX_MAX_GRAPH_PACKAGES; i++)
            combined[combined_count++] = st->packages[i];
    }
    LIST_FOR_EACH_ENTRY( ctx, &dyn_dep_ctxs, struct dyn_pkg_dep_ctx, entry )
    {
        has_dyn = TRUE;
        if (combined_count < APPX_MAX_GRAPH_PACKAGES &&
            !package_already_in_list( combined, combined_count, ctx->pkg.full_name ))
            combined[combined_count++] = ctx->pkg;
    }

    if (!st->has_package && !has_dyn)
    {
        RtlReleaseSRWLockShared( &dyn_dep_lock );
        return APPMODEL_ERROR_NO_PACKAGE;
    }

    ret = pack_package_info_list( combined, combined_count, flags, path_type,
                                  buffer_size, buffer, count );
    RtlReleaseSRWLockShared( &dyn_dep_lock );
    return ret;
}

/***********************************************************************
 *         GetCurrentPackageInfo   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackageInfo( const UINT32 flags, UINT32 *buffer_size, BYTE *buffer, UINT32 *count )
{
    return GetCurrentPackageInfo2( flags, PackagePathType_Install, buffer_size, buffer, count );
}

/***********************************************************************
 *         GetCurrentPackagePath2   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackagePath2( PackagePathType path_type, UINT32 *length, WCHAR *path )
{
    const struct appx_process_state *st;

    TRACE( "(%d %p %p)\n", path_type, length, path );
    if (!length || (*length && !path) || (UINT32)path_type > PackagePathType_EffectiveExternal)
        return ERROR_INVALID_PARAMETER;

    st = get_process_package_state();
    if (!st->has_package) return APPMODEL_ERROR_NO_PACKAGE;

    if (path_type == PackagePathType_MachineExternal || path_type == PackagePathType_UserExternal)
        return ERROR_NOT_FOUND;
    if (!st->packages[0].path) return ERROR_NOT_FOUND;

    return copy_out_wstr( st->packages[0].path, length, path );
}

/***********************************************************************
 *         GetCurrentPackagePath   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackagePath( UINT32 *length, WCHAR *path )
{
    return GetCurrentPackagePath2( PackagePathType_Install, length, path );
}

/***********************************************************************
 *         GetApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI GetApplicationUserModelId( HANDLE process, UINT32 *length, WCHAR *id )
{
    struct appx_process_state *target;
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, id );
    if (!process || !length || (*length && !id)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;

    if (process == GetCurrentProcess() || GetProcessId( process ) == GetCurrentProcessId())
        return GetCurrentApplicationUserModelId( length, id );

    if (!(target = query_target_process_package( process )))
        return APPMODEL_ERROR_NO_APPLICATION;

    ret = copy_out_wstr( target->active_aumid, length, id );
    free_process_state( target );
    HeapFree( GetProcessHeap(), 0, target );
    return ret;
}

/***********************************************************************
 *         GetPackageFullName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetPackageFullName( HANDLE process, UINT32 *length, WCHAR *name )
{
    struct appx_process_state *target;
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, name );
    if (!process || !length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;

    if (process == GetCurrentProcess() || GetProcessId( process ) == GetCurrentProcessId())
        return GetCurrentPackageFullName( length, name );

    if (!(target = query_target_process_package( process )))
        return APPMODEL_ERROR_NO_PACKAGE;

    ret = copy_out_wstr( target->packages[0].full_name, length, name );
    free_process_state( target );
    HeapFree( GetProcessHeap(), 0, target );
    return ret;
}

/***********************************************************************
 *         GetPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetPackageFamilyName( HANDLE process, UINT32 *length, WCHAR *name )
{
    struct appx_process_state *target;
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, name );
    if (!process || !length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;

    if (process == GetCurrentProcess() || GetProcessId( process ) == GetCurrentProcessId())
        return GetCurrentPackageFamilyName( length, name );

    if (!(target = query_target_process_package( process )))
        return APPMODEL_ERROR_NO_PACKAGE;

    ret = copy_out_wstr( target->packages[0].family_name, length, name );
    free_process_state( target );
    HeapFree( GetProcessHeap(), 0, target );
    return ret;
}

/***********************************************************************
 *         GetPackageId   (kernelbase.@)
 */
LONG WINAPI GetPackageId( HANDLE process, UINT32 *length, BYTE *buffer )
{
    struct appx_process_state *target;
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, buffer );
    if (!process || !length || (*length && !buffer)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;

    if (process == GetCurrentProcess() || GetProcessId( process ) == GetCurrentProcessId())
        return GetCurrentPackageId( length, buffer );

    if (!(target = query_target_process_package( process )))
        return APPMODEL_ERROR_NO_PACKAGE;

    ret = pack_package_id( &target->packages[0], TRUE, length, buffer );
    free_process_state( target );
    HeapFree( GetProcessHeap(), 0, target );
    return ret;
}

/***********************************************************************
 *         GetPackagePath   (kernelbase.@)
 */
LONG WINAPI GetPackagePath( const PACKAGE_ID *id, UINT32 reserved, UINT32 *length, WCHAR *path )
{
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    UINT32 fn_len = ARRAY_SIZE(full_name);
    LONG ret;

    TRACE( "(%p %#x %p %p)\n", id, reserved, length, path );
    if (!id || reserved || !length || (*length && !path)) return ERROR_INVALID_PARAMETER;

    ret = PackageFullNameFromId( id, &fn_len, full_name );
    if (ret != ERROR_SUCCESS)
        return ERROR_INVALID_PARAMETER;

    return GetPackagePathByFullName( full_name, length, path );
}

/***********************************************************************
 *         GetPackagePathByFullName2   (kernelbase.@)
 */
LONG WINAPI GetPackagePathByFullName2( const WCHAR *name, PackagePathType path_type,
                                       UINT32 *len, WCHAR *path )
{
    struct parsed_package_full_name parsed;
    struct appx_package_entry pkg;
    LONG ret;

    TRACE( "(%s %d %p %p)\n", debugstr_w(name), path_type, len, path );
    if (!name || !len || (*len && !path) || (UINT32)path_type > PackagePathType_EffectiveExternal)
        return ERROR_INVALID_PARAMETER;
    if (!parse_package_full_name( name, &parsed )) return ERROR_INVALID_PARAMETER;

    if (!find_package_by_fullname( name, &pkg, NULL ))
        return ERROR_NOT_FOUND;

    if (path_type == PackagePathType_MachineExternal || path_type == PackagePathType_UserExternal || !pkg.path)
        ret = ERROR_NOT_FOUND;
    else
        ret = copy_out_wstr( pkg.path, len, path );

    free_package_entry( &pkg );
    return ret;
}

/***********************************************************************
 *         GetPackagePathByFullName   (kernelbase.@)
 */
LONG WINAPI GetPackagePathByFullName( const WCHAR *name, UINT32 *len, WCHAR *path )
{
    return GetPackagePathByFullName2( name, PackagePathType_Install, len, path );
}

/***********************************************************************
 *         OpenPackageInfoByFullName   (kernelbase.@)
 */
LONG WINAPI OpenPackageInfoByFullName( const WCHAR *full_name, UINT32 reserved, PACKAGE_INFO_REFERENCE *ref )
{
    struct parsed_package_full_name parsed;
    struct appx_package_entry pkg;
    struct _PACKAGE_INFO_REFERENCE *handle;
    BOOL is_current_main = FALSE;

    TRACE( "(%s %#x %p)\n", debugstr_w(full_name), reserved, ref );
    if (!full_name || !ref || reserved) return ERROR_INVALID_PARAMETER;
    if (!parse_package_full_name( full_name, &parsed )) return ERROR_INVALID_PARAMETER;

    if (!find_package_by_fullname( full_name, &pkg, &is_current_main ))
        return ERROR_NOT_FOUND;

    handle = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*handle) );
    if (!handle)
    {
        free_package_entry( &pkg );
        return ERROR_OUTOFMEMORY;
    }
    handle->refcount = 1;
    handle->closed = FALSE;

    if (is_current_main)
    {
        const struct appx_process_state *st = get_process_package_state();
        UINT32 i;

        free_package_entry( &pkg );
        for (i = 0; i < st->package_count; i++)
        {
            if (!copy_package_entry( &handle->packages[i], &st->packages[i] ))
            {
                destroy_package_info_ref( handle );
                return ERROR_OUTOFMEMORY;
            }
            handle->package_count++;
        }
    }
    else
    {
        WCHAR *mpath = pkg.path ? join_path_2( pkg.path, L"AppxManifest.xml" ) : NULL;

        pkg.flags |= APPX_ENTRY_MAIN | APPX_ENTRY_DIRECT;
        handle->packages[0] = pkg;
        handle->package_count = 1;

        if (mpath)
        {
            struct parsed_appx_manifest *manifest = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*manifest) );
            if (manifest && load_manifest_from_file( mpath, pkg.path, manifest ))
            {
                if (manifest->dep_count > 0)
                    resolve_manifest_dependencies( manifest->deps, manifest->dep_count, pkg.path,
                                                   handle->packages, &handle->package_count );
                free_parsed_manifest( manifest );
            }
            HeapFree( GetProcessHeap(), 0, manifest );
            HeapFree( GetProcessHeap(), 0, mpath );
        }
    }

    RtlAcquireSRWLockExclusive( &package_info_lock );
    list_add_tail( &package_info_list, &handle->entry );
    RtlReleaseSRWLockExclusive( &package_info_lock );

    *ref = handle;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetPackageInfo2   (kernelbase.@)
 */
LONG WINAPI GetPackageInfo2( PACKAGE_INFO_REFERENCE ref, UINT32 flags, PackagePathType path_type,
                             UINT32 *buffer_length, BYTE *buffer, UINT32 *count )
{
    struct _PACKAGE_INFO_REFERENCE *handle;
    LONG ret;

    TRACE( "(%p %#x %d %p %p %p)\n", ref, flags, path_type, buffer_length, buffer, count );
    if (!ref || !buffer_length || (*buffer_length && !buffer) || (buffer && !count) ||
        (UINT32)path_type > PackagePathType_EffectiveExternal)
        return ERROR_INVALID_PARAMETER;

    if (!(handle = acquire_package_info_ref( ref )))
        return ERROR_INVALID_PARAMETER;

    ret = pack_package_info_list( handle->packages, handle->package_count, flags, path_type,
                                  buffer_length, buffer, count );
    release_package_info_ref( handle );
    return ret;
}

/***********************************************************************
 *         GetPackageInfo   (kernelbase.@)
 */
LONG WINAPI GetPackageInfo( PACKAGE_INFO_REFERENCE ref, UINT32 flags, UINT32 *buffer_length,
                            BYTE *buffer, UINT32 *count )
{
    return GetPackageInfo2( ref, flags, PackagePathType_Install, buffer_length, buffer, count );
}

/***********************************************************************
 *         ClosePackageInfo   (kernelbase.@)
 */
LONG WINAPI ClosePackageInfo( PACKAGE_INFO_REFERENCE ref )
{
    struct _PACKAGE_INFO_REFERENCE *cur, *found = NULL;
    LONG refs = 0;

    TRACE( "(%p)\n", ref );
    if (!ref) return ERROR_INVALID_PARAMETER;

    RtlAcquireSRWLockExclusive( &package_info_lock );
    LIST_FOR_EACH_ENTRY( cur, &package_info_list, struct _PACKAGE_INFO_REFERENCE, entry )
    {
        if (cur == ref)
        {
            list_remove( &cur->entry );
            cur->closed = TRUE;
            refs = --cur->refcount;
            found = cur;
            break;
        }
    }
    RtlReleaseSRWLockExclusive( &package_info_lock );

    if (!found) return ERROR_INVALID_PARAMETER;
    if (refs == 0) destroy_package_info_ref( found );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetPackagesByPackageFamily   (kernelbase.@)
 */
LONG WINAPI DECLSPEC_HOTPATCH GetPackagesByPackageFamily( const WCHAR *family_name, UINT32 *count,
                                                          WCHAR *full_names, UINT32 *buffer_len, WCHAR *buffer )
{
    static const HKEY reg_roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    const WCHAR *fam_name = NULL, *fam_pub = NULL;
    size_t fam_name_len = 0;
    WCHAR found[APPX_MAX_GRAPH_PACKAGES][PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    UINT32 found_count = 0, needed_chars = 0, i;
    int r;

    TRACE( "(%s %p %p %p %p)\n", debugstr_w(family_name), count, full_names, buffer_len, buffer );

    if (!family_name || !count || !buffer_len)
        return ERROR_INVALID_PARAMETER;
    if ((*count && !full_names) || (*buffer_len && !buffer))
        return ERROR_INVALID_PARAMETER;
    if (!parse_package_family_name( family_name, &fam_name, &fam_name_len, &fam_pub ))
        return ERROR_INVALID_PARAMETER;

    for (r = 0; r < 2; r++)
    {
        HKEY pkg_root = NULL;
        DWORD idx;

        if (RegOpenKeyExW( reg_roots[r], L"Software\\Wine\\AppX\\Packages", 0, KEY_READ, &pkg_root ) != ERROR_SUCCESS)
            continue;

        for (idx = 0; idx < APPX_MAX_REG_SUBKEYS && found_count < APPX_MAX_GRAPH_PACKAGES; idx++)
        {
            WCHAR key_name[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
            DWORD name_len = ARRAY_SIZE(key_name);
            struct parsed_package_full_name parsed;
            BOOL dup = FALSE;

            if (RegEnumKeyExW( pkg_root, idx, key_name, &name_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
                break;
            if (!parse_package_full_name( key_name, &parsed ))
                continue;
            if (parsed.name_len != fam_name_len || wcsnicmp( parsed.name, fam_name, fam_name_len ))
                continue;
            if (wcsicmp( parsed.publisher_id, fam_pub ))
                continue;

            for (i = 0; i < found_count; i++)
            {
                if (!wcsicmp( found[i], key_name )) { dup = TRUE; break; }
            }
            if (dup) continue;

            wcscpy( found[found_count++], key_name );
            needed_chars += (UINT32)wcslen( key_name ) + 1;
        }
        RegCloseKey( pkg_root );
    }

    if (found_count == 0)
    {
        *count = 0;
        *buffer_len = 0;
        return ERROR_SUCCESS;
    }

    if (*count < found_count || *buffer_len < needed_chars)
    {
        *count = found_count;
        *buffer_len = needed_chars;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    {
        WCHAR **ptrs = (WCHAR **)full_names;
        WCHAR *dst = buffer;

        for (i = 0; i < found_count; i++)
        {
            size_t len = wcslen( found[i] ) + 1;
            ptrs[i] = dst;
            memcpy( dst, found[i], len * sizeof(WCHAR) );
            dst += len;
        }
    }

    *count = found_count;
    *buffer_len = needed_chars;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackagePublisherIdFromPublisher   (kernelbase.@)
 */
LONG WINAPI PackagePublisherIdFromPublisher( const WCHAR *publisher, UINT32 *length, WCHAR *publisher_id )
{
    WCHAR derived[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    size_t len;

    TRACE( "(%s %p %p)\n", debugstr_w(publisher), length, publisher_id );

    if (!publisher) return ERROR_INVALID_PARAMETER;
    len = wcslen( publisher );
    if (len < 3 || len > PACKAGE_PUBLISHER_MAX_LENGTH) return ERROR_INVALID_PARAMETER;
    if (!length || (*length && !publisher_id)) return ERROR_INVALID_PARAMETER;

    if (*length < PACKAGE_PUBLISHERID_MAX_LENGTH + 1)
    {
        *length = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    if (!derive_publisher_id( publisher, derived ))
        return ERROR_INVALID_PARAMETER;

    memcpy( publisher_id, derived, sizeof(derived) );
    *length = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageIdFromFullName   (kernelbase.@)
 */
LONG WINAPI PackageIdFromFullName( const WCHAR *full_name, UINT32 flags, UINT32 *buffer_length, BYTE *buffer )
{
    struct parsed_package_full_name parsed;
    PACKAGE_ID *id = (PACKAGE_ID *)buffer;
    UINT32 size, buffer_size;

    TRACE( "full_name %s, flags %#x, buffer_length %p, buffer %p.\n",
           debugstr_w(full_name), flags, buffer_length, buffer );

    if (!full_name || !buffer_length || (*buffer_length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_full_name( full_name, &parsed ))
        return ERROR_INVALID_PARAMETER;

    if (flags & PACKAGE_INFORMATION_FULL)
    {
        struct appx_package_entry pkg;
        LONG ret;

        if (!find_package_by_fullname( full_name, &pkg, NULL ))
            return ERROR_NOT_FOUND;

        ret = pack_package_id( &pkg, TRUE, buffer_length, buffer );
        free_package_entry( &pkg );
        return ret;
    }

    if (flags)
        FIXME( "Flags %#x are not supported.\n", flags );

    size = sizeof(*id) + (UINT32)((parsed.name_len + 1 + parsed.resource_len + 1 +
                                   PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR));
    buffer_size = *buffer_length;
    *buffer_length = size;
    if (buffer_size < size)
        return ERROR_INSUFFICIENT_BUFFER;

    memset( id, 0, sizeof(*id) );
    id->processorArchitecture = parsed.arch;
    id->version = parsed.version;
    buffer += sizeof(*id);

    id->name = (WCHAR *)buffer;
    memcpy( id->name, parsed.name, parsed.name_len * sizeof(WCHAR) );
    id->name[parsed.name_len] = 0;
    buffer += (parsed.name_len + 1) * sizeof(WCHAR);

    id->resourceId = (WCHAR *)buffer;
    if (parsed.resource_len)
        memcpy( id->resourceId, parsed.resource_id, parsed.resource_len * sizeof(WCHAR) );
    id->resourceId[parsed.resource_len] = 0;
    buffer += (parsed.resource_len + 1) * sizeof(WCHAR);

    id->publisherId = (WCHAR *)buffer;
    memcpy( id->publisherId, parsed.publisher_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );

    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFullNameFromId   (kernelbase.@)
 */
LONG WINAPI PackageFullNameFromId( const PACKAGE_ID *id, UINT32 *length, WCHAR *buffer )
{
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR pub_id[14];
    const WCHAR *arch, *res;
    size_t name_len, res_len;
    UINT32 req;
    int written;

    TRACE( "id %p, length %p, buffer %p\n", id, length, buffer );

    if (!id || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!id->name)
        return ERROR_INVALID_PARAMETER;
    name_len = wcslen( id->name );
    if (!is_valid_package_identifier( id->name, name_len, FALSE, 0 ))
        return ERROR_INVALID_PARAMETER;

    if (!(arch = processor_arch_from_code( id->processorArchitecture )))
        return ERROR_INVALID_PARAMETER;

    res = id->resourceId ? id->resourceId : L"";
    res_len = wcslen( res );
    if (!is_valid_package_identifier( res, res_len, TRUE, id->processorArchitecture ))
        return ERROR_INVALID_PARAMETER;

    if (!get_package_id_publisher_id( id, pub_id ))
        return ERROR_INVALID_PARAMETER;

    written = swprintf( full_name, ARRAY_SIZE(full_name), L"%s_%u.%u.%u.%u_%s_%s_%s",
                        id->name, id->version.Major, id->version.Minor,
                        id->version.Build, id->version.Revision, arch, res, pub_id );
    if (written < 0)
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)written + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, full_name, req * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFamilyNameFromId   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromId( const PACKAGE_ID *id, UINT32 *length, WCHAR *buffer )
{
    WCHAR pub_id[14];
    size_t name_len;
    UINT32 req;

    TRACE( "id %p, length %p, buffer %p\n", id, length, buffer );

    if (!id || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!id->name)
        return ERROR_INVALID_PARAMETER;
    name_len = wcslen( id->name );
    if (!is_valid_package_identifier( id->name, name_len, FALSE, 0 ))
        return ERROR_INVALID_PARAMETER;

    if (!get_package_id_publisher_id( id, pub_id ))
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)name_len + 1 + PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, id->name, name_len * sizeof(WCHAR) );
    buffer[name_len] = '_';
    memcpy( buffer + name_len + 1, pub_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFamilyNameFromFullName   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromFullName( const WCHAR *full_name, UINT32 *length, WCHAR *buffer )
{
    struct parsed_package_full_name parsed;
    UINT32 req;

    TRACE( "full_name %s, length %p, buffer %p\n", debugstr_w(full_name), length, buffer );

    if (!full_name || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_full_name( full_name, &parsed ))
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)parsed.name_len + 1 + PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, parsed.name, parsed.name_len * sizeof(WCHAR) );
    buffer[parsed.name_len] = '_';
    memcpy( buffer + parsed.name_len + 1, parsed.publisher_id,
            (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageNameAndPublisherIdFromFamilyName   (kernelbase.@)
 */
LONG WINAPI PackageNameAndPublisherIdFromFamilyName( const WCHAR *family_name, UINT32 *name_length,
                                                     WCHAR *name, UINT32 *pub_length, WCHAR *pub_id )
{
    const WCHAR *parsed_name, *parsed_pub;
    size_t parsed_name_len;
    UINT32 req_name, req_pub;

    TRACE( "family_name %s, name_length %p, name %p, pub_length %p, pub_id %p\n",
           debugstr_w(family_name), name_length, name, pub_length, pub_id );

    if (!family_name || !name_length || (*name_length && !name) ||
        !pub_length || (*pub_length && !pub_id))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_family_name( family_name, &parsed_name, &parsed_name_len, &parsed_pub ))
        return ERROR_INVALID_PARAMETER;

    req_name = (UINT32)parsed_name_len + 1;
    req_pub  = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;

    if (*name_length < req_name || *pub_length < req_pub)
    {
        *name_length = req_name;
        *pub_length  = req_pub;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( name, parsed_name, parsed_name_len * sizeof(WCHAR) );
    name[parsed_name_len] = 0;
    memcpy( pub_id, parsed_pub, req_pub * sizeof(WCHAR) );
    *name_length = req_name;
    *pub_length  = req_pub;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         FormatApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI FormatApplicationUserModelId( const WCHAR *family_name, const WCHAR *praid,
                                          UINT32 *length, WCHAR *aumid )
{
    size_t pfn_len, praid_len;
    UINT32 req;

    TRACE( "family_name %s, praid %s, length %p, aumid %p\n",
           debugstr_w(family_name), debugstr_w(praid), length, aumid );

    if (!family_name || !praid || !length || (*length && !aumid))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_family_name( family_name, NULL, NULL, NULL ))
        return ERROR_INVALID_PARAMETER;

    praid_len = wcslen( praid );
    if (!is_valid_praid( praid, praid_len ))
        return ERROR_INVALID_PARAMETER;

    pfn_len = wcslen( family_name );
    req = (UINT32)(pfn_len + 1 + praid_len + 1);
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( aumid, family_name, pfn_len * sizeof(WCHAR) );
    aumid[pfn_len] = '!';
    memcpy( aumid + pfn_len + 1, praid, (praid_len + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         ParseApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI ParseApplicationUserModelId( const WCHAR *aumid, UINT32 *pfn_length, WCHAR *pfn,
                                         UINT32 *praid_length, WCHAR *praid )
{
    const WCHAR *bang, *praid_str;
    WCHAR pfn_tmp[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    size_t pfn_len, praid_len;
    UINT32 req_pfn, req_praid;

    TRACE( "aumid %s, pfn_length %p, pfn %p, praid_length %p, praid %p\n",
           debugstr_w(aumid), pfn_length, pfn, praid_length, praid );

    if (!aumid || !pfn_length || (*pfn_length && !pfn) ||
        !praid_length || (*praid_length && !praid))
        return ERROR_INVALID_PARAMETER;

    if (!(bang = wcschr( aumid, '!' )))
        return ERROR_INVALID_PARAMETER;

    pfn_len = bang - aumid;
    if (pfn_len < PACKAGE_FAMILY_NAME_MIN_LENGTH || pfn_len > PACKAGE_FAMILY_NAME_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    memcpy( pfn_tmp, aumid, pfn_len * sizeof(WCHAR) );
    pfn_tmp[pfn_len] = 0;
    if (!parse_package_family_name( pfn_tmp, NULL, NULL, NULL ))
        return ERROR_INVALID_PARAMETER;

    praid_str = bang + 1;
    praid_len = wcslen( praid_str );
    if (!is_valid_praid( praid_str, praid_len ))
        return ERROR_INVALID_PARAMETER;

    req_pfn   = (UINT32)pfn_len + 1;
    req_praid = (UINT32)praid_len + 1;

    if (*pfn_length < req_pfn || *praid_length < req_praid)
    {
        *pfn_length   = req_pfn;
        *praid_length = req_praid;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( pfn, pfn_tmp, req_pfn * sizeof(WCHAR) );
    memcpy( praid, praid_str, req_praid * sizeof(WCHAR) );
    *pfn_length   = req_pfn;
    *praid_length = req_praid;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         VerifyApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI VerifyApplicationUserModelId( const WCHAR *aumid )
{
    UINT32 pfn_len = 0, praid_len = 0;
    LONG ret;

    TRACE( "(%s)\n", debugstr_w(aumid) );
    if (!aumid) return ERROR_INVALID_PARAMETER;
    ret = ParseApplicationUserModelId( aumid, &pfn_len, NULL, &praid_len, NULL );
    return (ret == ERROR_INSUFFICIENT_BUFFER) ? ERROR_SUCCESS : ret;
}

/***********************************************************************
 *         VerifyPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFamilyName( const WCHAR *family_name )
{
    TRACE( "(%s)\n", debugstr_w(family_name) );
    if (!family_name) return ERROR_INVALID_PARAMETER;
    return parse_package_family_name( family_name, NULL, NULL, NULL ) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         VerifyPackageFullName   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFullName( const WCHAR *full_name )
{
    struct parsed_package_full_name parsed;

    TRACE( "(%s)\n", debugstr_w(full_name) );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return parse_package_full_name( full_name, &parsed ) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         VerifyPackageId   (kernelbase.@)
 */
LONG WINAPI VerifyPackageId( const PACKAGE_ID *id )
{
    UINT32 len = 0;
    LONG ret;

    TRACE( "(%p)\n", id );
    if (!id) return ERROR_INVALID_PARAMETER;
    ret = PackageFullNameFromId( id, &len, NULL );
    return (ret == ERROR_INSUFFICIENT_BUFFER) ? ERROR_SUCCESS : ret;
}


static WCHAR *appmodel_atow( const char *str )
{
    int len;
    WCHAR *buf;

    if (!str) return NULL;
    len = MultiByteToWideChar( CP_ACP, 0, str, -1, NULL, 0 );
    if (!len) return NULL;
    buf = RtlAllocateHeap( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (buf) MultiByteToWideChar( CP_ACP, 0, str, -1, buf, len );
    return buf;
}

static LONG appmodel_wtoa_buf( const WCHAR *src, UINT32 *len_inout, char *dst )
{
    int req;

    if (!len_inout || (*len_inout && !dst)) return ERROR_INVALID_PARAMETER;
    req = WideCharToMultiByte( CP_ACP, 0, src, -1, NULL, 0, NULL, NULL );
    if (!req) return GetLastError();
    if (*len_inout < (UINT32)req)
    {
        *len_inout = (UINT32)req;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    WideCharToMultiByte( CP_ACP, 0, src, -1, dst, *len_inout, NULL, NULL );
    *len_inout = (UINT32)req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         FormatApplicationUserModelIdA   (kernelbase.@)
 */
LONG WINAPI FormatApplicationUserModelIdA( const char *family_name, const char *praid,
                                           UINT32 *length, char *aumid )
{
    WCHAR *pfnW, *praidW, outW[APPLICATION_USER_MODEL_ID_MAX_LENGTH + 1];
    UINT32 lenW = ARRAY_SIZE(outW);
    LONG ret;

    if (!family_name || !praid || !length || (*length && !aumid))
        return ERROR_INVALID_PARAMETER;
    pfnW = appmodel_atow( family_name );
    praidW = appmodel_atow( praid );
    if (!pfnW || !praidW)
    {
        RtlFreeHeap( GetProcessHeap(), 0, pfnW );
        RtlFreeHeap( GetProcessHeap(), 0, praidW );
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    ret = FormatApplicationUserModelId( pfnW, praidW, &lenW, outW );
    RtlFreeHeap( GetProcessHeap(), 0, pfnW );
    RtlFreeHeap( GetProcessHeap(), 0, praidW );
    if (ret != ERROR_SUCCESS) return ret;
    return appmodel_wtoa_buf( outW, length, aumid );
}

/***********************************************************************
 *         ParseApplicationUserModelIdA   (kernelbase.@)
 */
LONG WINAPI ParseApplicationUserModelIdA( const char *aumid, UINT32 *pfn_len, char *pfn,
                                          UINT32 *praid_len, char *praid )
{
    WCHAR *aumidW;
    WCHAR pfnW[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    WCHAR praidW[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH + 1];
    UINT32 pfn_lenW = ARRAY_SIZE(pfnW), praid_lenW = ARRAY_SIZE(praidW);
    LONG ret, r1, r2;

    if (!aumid || !pfn_len || (*pfn_len && !pfn) || !praid_len || (*praid_len && !praid))
        return ERROR_INVALID_PARAMETER;
    if (!(aumidW = appmodel_atow( aumid ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = ParseApplicationUserModelId( aumidW, &pfn_lenW, pfnW, &praid_lenW, praidW );
    RtlFreeHeap( GetProcessHeap(), 0, aumidW );
    if (ret != ERROR_SUCCESS) return ret;

    r1 = appmodel_wtoa_buf( pfnW, pfn_len, pfn );
    r2 = appmodel_wtoa_buf( praidW, praid_len, praid );
    if (r1 != ERROR_SUCCESS) return r1;
    return r2;
}

/***********************************************************************
 *         VerifyApplicationUserModelIdA   (kernelbase.@)
 */
LONG WINAPI VerifyApplicationUserModelIdA( const char *aumid )
{
    WCHAR *aumidW;
    LONG ret;

    if (!aumid) return ERROR_INVALID_PARAMETER;
    if (!(aumidW = appmodel_atow( aumid ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyApplicationUserModelId( aumidW );
    RtlFreeHeap( GetProcessHeap(), 0, aumidW );
    return ret;
}

/***********************************************************************
 *         PackageFamilyNameFromFullNameA   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromFullNameA( const char *full_name, UINT32 *len, char *family_name )
{
    WCHAR *fullW, outW[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 lenW = ARRAY_SIZE(outW);
    LONG ret;

    if (!full_name || !len || (*len && !family_name)) return ERROR_INVALID_PARAMETER;
    if (!(fullW = appmodel_atow( full_name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = PackageFamilyNameFromFullName( fullW, &lenW, outW );
    RtlFreeHeap( GetProcessHeap(), 0, fullW );
    if (ret != ERROR_SUCCESS) return ret;
    return appmodel_wtoa_buf( outW, len, family_name );
}

typedef struct _PACKAGE_IDA_LOCAL
{
    UINT32 reserved;
    UINT32 processorArchitecture;
    PACKAGE_VERSION version;
    char *name;
    char *publisher;
    char *resourceId;
    char *publisherId;
} PACKAGE_IDA_LOCAL;

static LONG package_id_atow( const PACKAGE_IDA_LOCAL *idA, PACKAGE_ID *idW )
{
    memset( idW, 0, sizeof(*idW) );
    idW->reserved = idA->reserved;
    idW->processorArchitecture = idA->processorArchitecture;
    idW->version = idA->version;
    if (idA->name && !(idW->name = appmodel_atow( idA->name ))) return ERROR_NOT_ENOUGH_MEMORY;
    if (idA->publisher && !(idW->publisher = appmodel_atow( idA->publisher ))) return ERROR_NOT_ENOUGH_MEMORY;
    if (idA->resourceId && !(idW->resourceId = appmodel_atow( idA->resourceId ))) return ERROR_NOT_ENOUGH_MEMORY;
    if (idA->publisherId && !(idW->publisherId = appmodel_atow( idA->publisherId ))) return ERROR_NOT_ENOUGH_MEMORY;
    return ERROR_SUCCESS;
}

static void package_id_freeW( PACKAGE_ID *idW )
{
    RtlFreeHeap( GetProcessHeap(), 0, idW->name );
    RtlFreeHeap( GetProcessHeap(), 0, idW->publisher );
    RtlFreeHeap( GetProcessHeap(), 0, idW->resourceId );
    RtlFreeHeap( GetProcessHeap(), 0, idW->publisherId );
}

/***********************************************************************
 *         PackageFamilyNameFromIdA   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromIdA( const PACKAGE_IDA_LOCAL *id, UINT32 *len, char *family_name )
{
    PACKAGE_ID idW;
    WCHAR outW[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 lenW = ARRAY_SIZE(outW);
    LONG ret;

    if (!id || !len || (*len && !family_name)) return ERROR_INVALID_PARAMETER;
    ret = package_id_atow( id, &idW );
    if (!ret) ret = PackageFamilyNameFromId( &idW, &lenW, outW );
    package_id_freeW( &idW );
    if (ret != ERROR_SUCCESS) return ret;
    return appmodel_wtoa_buf( outW, len, family_name );
}

/***********************************************************************
 *         PackageFullNameFromIdA   (kernelbase.@)
 */
LONG WINAPI PackageFullNameFromIdA( const PACKAGE_IDA_LOCAL *id, UINT32 *len, char *full_name )
{
    PACKAGE_ID idW;
    WCHAR outW[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    UINT32 lenW = ARRAY_SIZE(outW);
    LONG ret;

    if (!id || !len || (*len && !full_name)) return ERROR_INVALID_PARAMETER;
    ret = package_id_atow( id, &idW );
    if (!ret) ret = PackageFullNameFromId( &idW, &lenW, outW );
    package_id_freeW( &idW );
    if (ret != ERROR_SUCCESS) return ret;
    return appmodel_wtoa_buf( outW, len, full_name );
}

/***********************************************************************
 *         PackageIdFromFullNameA   (kernelbase.@)
 */
LONG WINAPI PackageIdFromFullNameA( const char *full_name, UINT32 flags, UINT32 *buf_len, BYTE *buf )
{
    WCHAR *fullW;
    BYTE tmp[1024];
    UINT32 tmp_len = sizeof(tmp);
    const PACKAGE_ID *idW;
    PACKAGE_IDA_LOCAL *idA;
    UINT32 needed;
    char *p;
    int n_len, res_len, pub_len;
    LONG ret;

    if (!full_name || !buf_len || (*buf_len && !buf)) return ERROR_INVALID_PARAMETER;
    if (!(fullW = appmodel_atow( full_name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = PackageIdFromFullName( fullW, flags, &tmp_len, tmp );
    RtlFreeHeap( GetProcessHeap(), 0, fullW );
    if (ret != ERROR_SUCCESS) return ret;

    idW = (const PACKAGE_ID *)tmp;
    n_len = idW->name ? WideCharToMultiByte( CP_ACP, 0, idW->name, -1, NULL, 0, NULL, NULL ) : 0;
    res_len = idW->resourceId ? WideCharToMultiByte( CP_ACP, 0, idW->resourceId, -1, NULL, 0, NULL, NULL ) : 0;
    pub_len = idW->publisherId ? WideCharToMultiByte( CP_ACP, 0, idW->publisherId, -1, NULL, 0, NULL, NULL ) : 0;
    needed = (UINT32)(sizeof(*idA) + n_len + res_len + pub_len);

    if (*buf_len < needed)
    {
        *buf_len = needed;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    idA = (PACKAGE_IDA_LOCAL *)buf;
    memset( idA, 0, sizeof(*idA) );
    idA->reserved = idW->reserved;
    idA->processorArchitecture = idW->processorArchitecture;
    idA->version = idW->version;
    p = (char *)(idA + 1);
    if (n_len)
    {
        idA->name = p;
        WideCharToMultiByte( CP_ACP, 0, idW->name, -1, p, n_len, NULL, NULL );
        p += n_len;
    }
    if (res_len)
    {
        idA->resourceId = p;
        WideCharToMultiByte( CP_ACP, 0, idW->resourceId, -1, p, res_len, NULL, NULL );
        p += res_len;
    }
    if (pub_len)
    {
        idA->publisherId = p;
        WideCharToMultiByte( CP_ACP, 0, idW->publisherId, -1, p, pub_len, NULL, NULL );
    }
    *buf_len = needed;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageNameAndPublisherIdFromFamilyNameA   (kernelbase.@)
 */
LONG WINAPI PackageNameAndPublisherIdFromFamilyNameA( const char *family_name, UINT32 *name_len,
                                                      char *name, UINT32 *pub_len, char *pub_id )
{
    WCHAR *pfnW, nameW[PACKAGE_NAME_MAX_LENGTH + 1], pubW[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    UINT32 nW = ARRAY_SIZE(nameW), pW = ARRAY_SIZE(pubW);
    LONG ret, r1, r2;

    if (!family_name || !name_len || (*name_len && !name) || !pub_len || (*pub_len && !pub_id))
        return ERROR_INVALID_PARAMETER;
    if (!(pfnW = appmodel_atow( family_name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = PackageNameAndPublisherIdFromFamilyName( pfnW, &nW, nameW, &pW, pubW );
    RtlFreeHeap( GetProcessHeap(), 0, pfnW );
    if (ret != ERROR_SUCCESS) return ret;

    r1 = appmodel_wtoa_buf( nameW, name_len, name );
    r2 = appmodel_wtoa_buf( pubW, pub_len, pub_id );
    return r1 ? r1 : r2;
}

/***********************************************************************
 *         VerifyPackageFamilyNameA   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFamilyNameA( const char *family_name )
{
    WCHAR *pfnW;
    LONG ret;

    if (!family_name) return ERROR_INVALID_PARAMETER;
    if (!(pfnW = appmodel_atow( family_name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyPackageFamilyName( pfnW );
    RtlFreeHeap( GetProcessHeap(), 0, pfnW );
    return ret;
}

/***********************************************************************
 *         VerifyPackageFullNameA   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFullNameA( const char *full_name )
{
    WCHAR *fullW;
    LONG ret;

    if (!full_name) return ERROR_INVALID_PARAMETER;
    if (!(fullW = appmodel_atow( full_name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyPackageFullName( fullW );
    RtlFreeHeap( GetProcessHeap(), 0, fullW );
    return ret;
}

/***********************************************************************
 *         VerifyPackageIdA   (kernelbase.@)
 */
LONG WINAPI VerifyPackageIdA( const PACKAGE_IDA_LOCAL *id )
{
    PACKAGE_ID idW;
    LONG ret;

    if (!id) return ERROR_INVALID_PARAMETER;
    ret = package_id_atow( id, &idW );
    if (!ret) ret = VerifyPackageId( &idW );
    package_id_freeW( &idW );
    return ret;
}

/***********************************************************************
 *         VerifyPackageName   (kernelbase.@)
 */
LONG WINAPI VerifyPackageName( const WCHAR *name )
{
    size_t len, i;

    if (!name) return ERROR_INVALID_PARAMETER;
    len = wcslen( name );
    if (len < PACKAGE_NAME_MIN_LENGTH || len > PACKAGE_NAME_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;
    for (i = 0; i < len; i++)
    {
        WCHAR c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return ERROR_INVALID_PARAMETER;
    }
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         VerifyPackageNameA   (kernelbase.@)
 */
LONG WINAPI VerifyPackageNameA( const char *name )
{
    WCHAR *nameW;
    LONG ret;

    if (!name) return ERROR_INVALID_PARAMETER;
    if (!(nameW = appmodel_atow( name ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyPackageName( nameW );
    RtlFreeHeap( GetProcessHeap(), 0, nameW );
    return ret;
}

/***********************************************************************
 *         VerifyPackagePublisher   (kernelbase.@)
 */
LONG WINAPI VerifyPackagePublisher( const WCHAR *publisher, UINT32 *length )
{
    size_t len;

    if (!publisher) return ERROR_INVALID_PARAMETER;
    len = wcslen( publisher );
    if (len < PACKAGE_PUBLISHER_MIN_LENGTH || len > PACKAGE_PUBLISHER_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;
    if (length) *length = (UINT32)len;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         VerifyPackagePublisherA   (kernelbase.@)
 */
LONG WINAPI VerifyPackagePublisherA( const char *publisher, UINT32 *length )
{
    WCHAR *pubW;
    LONG ret;

    if (!publisher) return ERROR_INVALID_PARAMETER;
    if (!(pubW = appmodel_atow( publisher ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyPackagePublisher( pubW, length );
    RtlFreeHeap( GetProcessHeap(), 0, pubW );
    return ret;
}

/***********************************************************************
 *         VerifyPackageRelativeApplicationId   (kernelbase.@)
 */
LONG WINAPI VerifyPackageRelativeApplicationId( const WCHAR *praid )
{
    if (!praid) return ERROR_INVALID_PARAMETER;
    return is_valid_praid( praid, wcslen( praid )) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         VerifyPackageRelativeApplicationIdA   (kernelbase.@)
 */
LONG WINAPI VerifyPackageRelativeApplicationIdA( const char *praid )
{
    WCHAR *praidW;
    LONG ret;

    if (!praid) return ERROR_INVALID_PARAMETER;
    if (!(praidW = appmodel_atow( praid ))) return ERROR_NOT_ENOUGH_MEMORY;
    ret = VerifyPackageRelativeApplicationId( praidW );
    RtlFreeHeap( GetProcessHeap(), 0, praidW );
    return ret;
}

/***********************************************************************
 *         GetAppModelVersion   (kernelbase.@)
 */
LONG WINAPI GetAppModelVersion( UINT32 *version )
{
    TRACE( "(%p)\n", version );
    if (!version) return ERROR_INVALID_PARAMETER;
    *version = 0x00010000;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetCurrentPackageInfo3   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackageInfo3( UINT32 flags, UINT32 info_type, UINT32 *buf_len, void *buf, UINT32 *count )
{
    TRACE( "(0x%08x, %u, %p, %p, %p)\n", flags, info_type, buf_len, buf, count );
    return GetCurrentPackageInfo2( flags, PackagePathType_Effective, buf_len, buf, count );
}

/***********************************************************************
 *         GetPackageInfo3   (kernelbase.@)
 */
LONG WINAPI GetPackageInfo3( PACKAGE_INFO_REFERENCE ref, UINT32 flags, UINT32 info_type,
                             UINT32 *buf_len, void *buf, UINT32 *count )
{
    TRACE( "(%p, 0x%08x, %u, %p, %p, %p)\n", ref, flags, info_type, buf_len, buf, count );
    return GetPackageInfo2( ref, flags, PackagePathType_Effective, buf_len, buf, count );
}

/***********************************************************************
 *         GetPackageFullNameFromToken   (kernelbase.@)
 */
LONG WINAPI GetPackageFullNameFromToken( HANDLE token, UINT32 *len, WCHAR *full_name )
{
    TRACE( "(%p, %p, %p)\n", token, len, full_name );
    if (!len || (*len && !full_name)) return ERROR_INVALID_PARAMETER;
    return GetCurrentPackageFullName( len, full_name );
}

/***********************************************************************
 *         GetPackageFamilyNameFromToken   (kernelbase.@)
 */
LONG WINAPI GetPackageFamilyNameFromToken( HANDLE token, UINT32 *len, WCHAR *family_name )
{
    TRACE( "(%p, %p, %p)\n", token, len, family_name );
    if (!len || (*len && !family_name)) return ERROR_INVALID_PARAMETER;
    return GetCurrentPackageFamilyName( len, family_name );
}

/***********************************************************************
 *         GetApplicationUserModelIdFromToken   (kernelbase.@)
 */
LONG WINAPI GetApplicationUserModelIdFromToken( HANDLE token, UINT32 *len, WCHAR *aumid )
{
    TRACE( "(%p, %p, %p)\n", token, len, aumid );
    if (!len || (*len && !aumid)) return ERROR_INVALID_PARAMETER;
    return GetCurrentApplicationUserModelId( len, aumid );
}

/***********************************************************************
 *         FindPackagesByPackageFamily   (kernelbase.@)
 */
LONG WINAPI FindPackagesByPackageFamily( const WCHAR *family_name, UINT32 filters, UINT32 *count,
                                         WCHAR **full_names, UINT32 *buf_len, WCHAR *buf, UINT32 *props )
{
    TRACE( "(%s, 0x%08x, %p, %p, %p, %p, %p)\n",
           debugstr_w(family_name), filters, count, full_names, buf_len, buf, props );
    if (!family_name || !count || !buf_len) return ERROR_INVALID_PARAMETER;
    *count = 0;
    *buf_len = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetPackageApplicationIds   (kernelbase.@)
 */
LONG WINAPI GetPackageApplicationIds( PACKAGE_INFO_REFERENCE ref, UINT32 *buf_len, BYTE *buf, UINT32 *count )
{
    TRACE( "(%p, %p, %p, %p)\n", ref, buf_len, buf, count );
    if (!ref || !buf_len) return ERROR_INVALID_PARAMETER;
    *buf_len = 0;
    if (count) *count = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetStagedPackagePathByFullName   (kernelbase.@)
 */
LONG WINAPI GetStagedPackagePathByFullName( const WCHAR *full_name, UINT32 *path_len, WCHAR *path )
{
    return GetPackagePathByFullName( full_name, path_len, path );
}

/***********************************************************************
 *         GetStagedPackagePathByFullName2   (kernelbase.@)
 */
LONG WINAPI GetStagedPackagePathByFullName2( const WCHAR *full_name, PackagePathType path_type,
                                             UINT32 *path_len, WCHAR *path )
{
    return GetPackagePathByFullName2( full_name, path_type, path_len, path );
}

/***********************************************************************
 *         GetStagedPackageOrigin   (kernelbase.@)
 */
LONG WINAPI GetStagedPackageOrigin( const WCHAR *full_name, DWORD *origin )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), origin );
    if (!full_name || !origin) return ERROR_INVALID_PARAMETER;
    *origin = 0; /* PackageOrigin_Unknown */
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *         GetStagedPackageOrigin2   (kernelbase.@)
 */
LONG WINAPI GetStagedPackageOrigin2( const WCHAR *full_name, DWORD *origin )
{
    return GetStagedPackageOrigin( full_name, origin );
}

/***********************************************************************
 *         GetPackageStatus   (kernelbase.@)
 */
LONG WINAPI GetPackageStatus( const WCHAR *full_name, UINT32 *status )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), status );
    if (!full_name || !status) return ERROR_INVALID_PARAMETER;
    *status = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetPackageStatusForUser   (kernelbase.@)
 */
LONG WINAPI GetPackageStatusForUser( PSID user_sid, const WCHAR *full_name, UINT32 *status )
{
    TRACE( "(%p, %s, %p)\n", user_sid, debugstr_w(full_name), status );
    return GetPackageStatus( full_name, status );
}

/***********************************************************************
 *         OpenPackageInfoByFullNameForUser   (kernelbase.@)
 */
LONG WINAPI OpenPackageInfoByFullNameForUser( PSID user_sid, const WCHAR *full_name,
                                              UINT32 reserved, PACKAGE_INFO_REFERENCE *ref )
{
    return OpenPackageInfoByFullName( full_name, reserved, ref );
}

/***********************************************************************
 *         OpenPackageInfoByFullNameForMachine   (kernelbase.@)
 */
LONG WINAPI OpenPackageInfoByFullNameForMachine( const WCHAR *full_name, UINT32 reserved,
                                                 PACKAGE_INFO_REFERENCE *ref )
{
    return OpenPackageInfoByFullName( full_name, reserved, ref );
}

/***********************************************************************
 *         GetPackageOSMaxVersionTested   (kernelbase.@)
 */
LONG WINAPI GetPackageOSMaxVersionTested( PACKAGE_INFO_REFERENCE ref, UINT64 *version )
{
    TRACE( "(%p, %p)\n", ref, version );
    if (!ref || !version) return ERROR_INVALID_PARAMETER;
    *version = ((UINT64)10 << 48) | ((UINT64)0 << 32) | ((UINT64)26100 << 16);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         AppXGetOSMaxVersionTested   (kernelbase.@)
 */
HRESULT WINAPI AppXGetOSMaxVersionTested( const WCHAR *full_name, UINT64 *version )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), version );
    if (!version) return E_INVALIDARG;
    *version = ((UINT64)10 << 48) | ((UINT64)0 << 32) | ((UINT64)26100 << 16);
    return S_OK;
}

/***********************************************************************
 *         AppXGetOSMinVersion   (kernelbase.@)
 */
HRESULT WINAPI AppXGetOSMinVersion( const WCHAR *full_name, UINT64 *version )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), version );
    if (!version) return E_INVALIDARG;
    *version = ((UINT64)10 << 48);
    return S_OK;
}

/***********************************************************************
 *         AppXFreeMemory   (kernelbase.@)
 */
void WINAPI AppXFreeMemory( void *ptr )
{
    if (ptr) RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

/***********************************************************************
 *         AppXCheckPplSupport   (kernelbase.@)
 */
HRESULT WINAPI AppXCheckPplSupport( const WCHAR *full_name, BOOL *supported )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), supported );
    if (!supported) return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

/***********************************************************************
 *         CheckIsMSIXPackage   (kernelbase.@)
 */
HRESULT WINAPI CheckIsMSIXPackage( const WCHAR *full_name, BOOL *is_msix )
{
    static const WCHAR reg_prefix[] = L"Software\\Wine\\AppX\\Packages\\";
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    WCHAR *subkey;
    size_t fn_len;
    int r;

    TRACE( "(%s, %p)\n", debugstr_w(full_name), is_msix );
    if (!full_name || !is_msix) return E_INVALIDARG;
    *is_msix = FALSE;

    fn_len = wcslen( full_name );
    subkey = HeapAlloc( GetProcessHeap(), 0, (ARRAY_SIZE(reg_prefix) + fn_len) * sizeof(WCHAR) );
    if (!subkey) return E_OUTOFMEMORY;
    memcpy( subkey, reg_prefix, (ARRAY_SIZE(reg_prefix) - 1) * sizeof(WCHAR) );
    memcpy( subkey + ARRAY_SIZE(reg_prefix) - 1, full_name, (fn_len + 1) * sizeof(WCHAR) );

    for (r = 0; r < 2; r++)
    {
        HKEY key = NULL;
        DWORD val = 0, type = 0, cb = sizeof(val);
        if (RegOpenKeyExW( roots[r], subkey, 0, KEY_READ, &key ) == ERROR_SUCCESS)
        {
            if (RegQueryValueExW( key, L"IsMsix", NULL, &type, (BYTE *)&val, &cb ) == ERROR_SUCCESS &&
                type == REG_DWORD)
                *is_msix = (val != 0);
            else
                *is_msix = TRUE;
            RegCloseKey( key );
            break;
        }
    }

    HeapFree( GetProcessHeap(), 0, subkey );
    return S_OK;
}

static volatile LONG pkg_graph_rev_id = 1;

/***********************************************************************
 *         GetPackageGraphRevisionId   (kernelbase.@)
 */
UINT32 WINAPI GetPackageGraphRevisionId( void )
{
    return (UINT32)pkg_graph_rev_id;
}

static WCHAR *heap_strdup_w( const WCHAR *src )
{
    size_t len = wcslen( src ) + 1;
    WCHAR *dst = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (dst) memcpy( dst, src, len * sizeof(WCHAR) );
    return dst;
}

static BOOL resolve_package_by_family( const WCHAR *family_name, PACKAGE_VERSION min_ver,
                                       DWORD arch_mask, struct appx_package_entry *out )
{
    static const HKEY reg_roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    const WCHAR *sep;
    size_t name_len;
    const WCHAR *pub_id;
    struct appx_package_entry best;
    BOOL have_best = FALSE;
    int r;

    memset( out, 0, sizeof(*out) );
    if (!family_name || !*family_name) return FALSE;
    sep = wcsrchr( family_name, '_' );
    if (!sep || sep == family_name || wcslen( sep + 1 ) != PACKAGE_PUBLISHERID_MAX_LENGTH)
        return FALSE;

    name_len = (size_t)(sep - family_name);
    pub_id = sep + 1;
    memset( &best, 0, sizeof(best) );

    for (r = 0; r < 2; r++)
    {
        HKEY pkg_root = NULL;
        DWORD idx;

        if (RegOpenKeyExW( reg_roots[r], L"Software\\Wine\\AppX\\Packages", 0,
                           KEY_READ, &pkg_root ) != ERROR_SUCCESS)
            continue;

        for (idx = 0; idx < APPX_MAX_REG_SUBKEYS; idx++)
        {
            WCHAR key_name[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
            DWORD key_len = ARRAY_SIZE(key_name);
            struct parsed_package_full_name parsed;
            WCHAR *reg_path;
            struct appx_package_entry cand;

            if (RegEnumKeyExW( pkg_root, idx, key_name, &key_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
                break;
            if (!parse_package_full_name( key_name, &parsed )) continue;
            if (!arch_matches_mask( parsed.arch, arch_mask )) continue;
            if (parsed.name_len != name_len || wcsnicmp( parsed.name, family_name, name_len )) continue;
            if (wcsicmp( parsed.publisher_id, pub_id )) continue;
            if (parsed.version.Version < min_ver.Version) continue;
            if (have_best && !is_better_dep_candidate( parsed.arch, parsed.version.Version,
                                                       best.arch, best.version.Version ))
                continue;

            reg_path = lookup_registered_package_path( key_name );
            if (!reg_path) continue;

            if (build_package_entry_from_fullname( key_name, reg_path, &cand ))
            {
                if (!(cand.flags & APPX_ENTRY_FRAMEWORK) && lookup_registered_package_is_framework( key_name ))
                    cand.flags |= APPX_ENTRY_FRAMEWORK;
                if (have_best) free_package_entry( &best );
                best = cand;
                have_best = TRUE;
            }
            HeapFree( GetProcessHeap(), 0, reg_path );
        }
        RegCloseKey( pkg_root );
    }

    if (!have_best) return FALSE;
    *out = best;
    return TRUE;
}

static BOOL lookup_dyn_dep_def_locked( const WCHAR *dep_id, WCHAR *family_out, size_t family_cap,
                                       PACKAGE_VERSION *min_ver_out, DWORD *arch_mask_out )
{
    struct dyn_pkg_dep_def *def;
    WCHAR reg_key[256];
    HKEY hk = NULL;

    LIST_FOR_EACH_ENTRY( def, &dyn_dep_defs, struct dyn_pkg_dep_def, entry )
    {
        if (!wcscmp( def->dep_id, dep_id ))
        {
            lstrcpynW( family_out, def->family_name, (int)family_cap );
            family_out[family_cap - 1] = 0;
            *min_ver_out = def->min_version;
            *arch_mask_out = def->arch_mask;
            return TRUE;
        }
    }

    if (swprintf( reg_key, ARRAY_SIZE(reg_key), L"Software\\Wine\\AppX\\DynamicDependencies\\%s", dep_id ) > 0 &&
        RegOpenKeyExW( HKEY_CURRENT_USER, reg_key, 0, KEY_READ, &hk ) == ERROR_SUCCESS)
    {
        DWORD type = 0, cb = (DWORD)(family_cap * sizeof(WCHAR));
        UINT64 ver = 0;
        DWORD arch = 0;
        BOOL ok = FALSE;

        if (RegQueryValueExW( hk, L"FamilyName", NULL, &type, (BYTE *)family_out, &cb ) == ERROR_SUCCESS &&
            type == REG_SZ && family_out[0])
        {
            family_out[family_cap - 1] = 0;
            cb = sizeof(ver);
            RegQueryValueExW( hk, L"MinVersion", NULL, &type, (BYTE *)&ver, &cb );
            cb = sizeof(arch);
            RegQueryValueExW( hk, L"ArchMask", NULL, &type, (BYTE *)&arch, &cb );
            min_ver_out->Version = ver;
            *arch_mask_out = arch;
            ok = TRUE;
        }
        RegCloseKey( hk );
        return ok;
    }

    return FALSE;
}

/***********************************************************************
 *         TryCreatePackageDependency   (kernelbase.@)
 */
HRESULT WINAPI TryCreatePackageDependency( PSID user, const WCHAR *pkg_family, PACKAGE_VERSION min_ver,
                                           DWORD arch, DWORD lifetime, const WCHAR *artifact,
                                           DWORD options, WCHAR **dep_id )
{
    struct appx_package_entry resolved;
    struct dyn_pkg_dep_def *def;
    WCHAR id_buf[128];
    WCHAR *ret_id;
    LONG seq;
    BOOL found;

    TRACE( "(%p, %s, %I64u, %lu, %lu, %s, 0x%08lx, %p)\n",
           user, debugstr_w(pkg_family), min_ver.Version, arch, lifetime, debugstr_w(artifact), options, dep_id );

    if (!pkg_family || !*pkg_family || !dep_id) return E_INVALIDARG;
    *dep_id = NULL;
    if (wcslen( pkg_family ) > PACKAGE_FAMILY_NAME_MAX_LENGTH) return E_INVALIDARG;

    found = resolve_package_by_family( pkg_family, min_ver, arch, &resolved );
    if (found)
        free_package_entry( &resolved );
    else if (!(options & 1 /* CreatePackageDependencyOptions_DoNotVerifyDependencyResolution */))
        return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    seq = InterlockedIncrement( &dyn_dep_next_seq );
    swprintf( id_buf, ARRAY_SIZE(id_buf), L"WinePkgDep_%lu_%ld", GetCurrentProcessId(), seq );

    def = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*def) );
    if (!def) return E_OUTOFMEMORY;
    wcscpy( def->dep_id, id_buf );
    wcscpy( def->family_name, pkg_family );
    def->min_version = min_ver;
    def->arch_mask = arch;
    def->lifetime = lifetime;
    def->options = options;

    ret_id = heap_strdup_w( id_buf );
    if (!ret_id)
    {
        HeapFree( GetProcessHeap(), 0, def );
        return E_OUTOFMEMORY;
    }

    RtlAcquireSRWLockExclusive( &dyn_dep_lock );
    list_add_tail( &dyn_dep_defs, &def->entry );
    RtlReleaseSRWLockExclusive( &dyn_dep_lock );

    /* Persist definition metadata in HKCU for cross-call resolution */
    {
        WCHAR reg_key[256];
        HKEY hk = NULL;
        if (swprintf( reg_key, ARRAY_SIZE(reg_key), L"Software\\Wine\\AppX\\DynamicDependencies\\%s", id_buf ) > 0 &&
            RegCreateKeyExW( HKEY_CURRENT_USER, reg_key, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL ) == ERROR_SUCCESS)
        {
            RegSetValueExW( hk, L"FamilyName", 0, REG_SZ, (const BYTE *)pkg_family,
                            (DWORD)((wcslen( pkg_family ) + 1) * sizeof(WCHAR)) );
            RegSetValueExW( hk, L"MinVersion", 0, REG_QWORD, (const BYTE *)&min_ver.Version, sizeof(min_ver.Version) );
            RegSetValueExW( hk, L"ArchMask", 0, REG_DWORD, (const BYTE *)&arch, sizeof(arch) );
            RegCloseKey( hk );
        }
    }

    *dep_id = ret_id;
    return S_OK;
}

/***********************************************************************
 *         TryCreatePackageDependency2   (kernelbase.@)
 */
HRESULT WINAPI TryCreatePackageDependency2( PSID user, const WCHAR *pkg_family, PACKAGE_VERSION min_ver,
                                            DWORD arch, DWORD lifetime, const WCHAR *artifact,
                                            DWORD options, const WCHAR *extra, WCHAR **dep_id )
{
    return TryCreatePackageDependency( user, pkg_family, min_ver, arch, lifetime, artifact, options, dep_id );
}

/***********************************************************************
 *         DeletePackageDependency   (kernelbase.@)
 */
HRESULT WINAPI DeletePackageDependency( const WCHAR *dep_id )
{
    struct dyn_pkg_dep_def *def, *next;
    WCHAR reg_key[256];

    TRACE( "(%s)\n", debugstr_w(dep_id) );
    if (!dep_id || !*dep_id) return E_INVALIDARG;

    RtlAcquireSRWLockExclusive( &dyn_dep_lock );
    LIST_FOR_EACH_ENTRY_SAFE( def, next, &dyn_dep_defs, struct dyn_pkg_dep_def, entry )
    {
        if (!wcscmp( def->dep_id, dep_id ))
        {
            list_remove( &def->entry );
            HeapFree( GetProcessHeap(), 0, def );
            break;
        }
    }
    RtlReleaseSRWLockExclusive( &dyn_dep_lock );

    if (swprintf( reg_key, ARRAY_SIZE(reg_key), L"Software\\Wine\\AppX\\DynamicDependencies\\%s", dep_id ) > 0)
        RegDeleteKeyExW( HKEY_CURRENT_USER, reg_key, 0, 0 );

    return S_OK;
}

/***********************************************************************
 *         AddPackageDependency   (kernelbase.@)
 */
HRESULT WINAPI AddPackageDependency( const WCHAR *dep_id, INT32 rank, DWORD options,
                                     HANDLE *ctx, WCHAR **pkg_full_name )
{
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    PACKAGE_VERSION min_ver;
    DWORD arch_mask = 0;
    struct dyn_pkg_dep_ctx *ctx_obj, *iter;
    struct list *insert_before = NULL;
    WCHAR *full_copy = NULL;
    BOOL found;

    TRACE( "(%s, %d, 0x%08lx, %p, %p)\n", debugstr_w(dep_id), rank, options, ctx, pkg_full_name );
    if (!dep_id || !*dep_id || !ctx) return E_INVALIDARG;
    *ctx = NULL;
    if (pkg_full_name) *pkg_full_name = NULL;

    RtlAcquireSRWLockShared( &dyn_dep_lock );
    found = lookup_dyn_dep_def_locked( dep_id, family_name, ARRAY_SIZE(family_name), &min_ver, &arch_mask );
    RtlReleaseSRWLockShared( &dyn_dep_lock );
    if (!found) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    ctx_obj = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx_obj) );
    if (!ctx_obj) return E_OUTOFMEMORY;

    if (!resolve_package_by_family( family_name, min_ver, arch_mask, &ctx_obj->pkg ))
    {
        HeapFree( GetProcessHeap(), 0, ctx_obj );
        return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
    }

    ctx_obj->pkg.flags |= APPX_ENTRY_DYNAMIC | APPX_ENTRY_DIRECT;
    lstrcpynW( ctx_obj->dep_id, dep_id, ARRAY_SIZE(ctx_obj->dep_id) );
    ctx_obj->rank = rank;
    ctx_obj->options = options;

    if (pkg_full_name)
    {
        full_copy = heap_strdup_w( ctx_obj->pkg.full_name );
        if (!full_copy)
        {
            free_package_entry( &ctx_obj->pkg );
            HeapFree( GetProcessHeap(), 0, ctx_obj );
            return E_OUTOFMEMORY;
        }
    }

    if (ctx_obj->pkg.path && ctx_obj->pkg.path[0])
    {
        UNICODE_STRING ustr;
        RtlInitUnicodeString( &ustr, ctx_obj->pkg.path );
        if (LdrAddDllDirectory( &ustr, &ctx_obj->dll_cookie ) != STATUS_SUCCESS)
            ctx_obj->dll_cookie = NULL;
    }

    RtlAcquireSRWLockExclusive( &dyn_dep_lock );
    LIST_FOR_EACH_ENTRY( iter, &dyn_dep_ctxs, struct dyn_pkg_dep_ctx, entry )
    {
        if (rank < iter->rank ||
            (rank == iter->rank && (options & 1 /* AddPackageDependencyOptions_PrependIfRankCollision */)))
        {
            insert_before = &iter->entry;
            break;
        }
    }
    if (insert_before)
        list_add_before( insert_before, &ctx_obj->entry );
    else
        list_add_tail( &dyn_dep_ctxs, &ctx_obj->entry );
    RtlReleaseSRWLockExclusive( &dyn_dep_lock );

    InterlockedIncrement( &pkg_graph_rev_id );

    *ctx = (HANDLE)ctx_obj;
    if (pkg_full_name) *pkg_full_name = full_copy;
    return S_OK;
}

/***********************************************************************
 *         AddPackageDependency2   (kernelbase.@)
 */
HRESULT WINAPI AddPackageDependency2( const WCHAR *dep_id, INT32 rank, DWORD options,
                                      HANDLE *ctx, WCHAR **pkg_full_name )
{
    return AddPackageDependency( dep_id, rank, options, ctx, pkg_full_name );
}

/***********************************************************************
 *         RemovePackageDependency   (kernelbase.@)
 */
HRESULT WINAPI RemovePackageDependency( HANDLE ctx )
{
    struct dyn_pkg_dep_ctx *iter, *found = NULL;

    TRACE( "(%p)\n", ctx );
    if (!ctx) return E_INVALIDARG;

    RtlAcquireSRWLockExclusive( &dyn_dep_lock );
    LIST_FOR_EACH_ENTRY( iter, &dyn_dep_ctxs, struct dyn_pkg_dep_ctx, entry )
    {
        if ((HANDLE)iter == ctx)
        {
            list_remove( &iter->entry );
            found = iter;
            break;
        }
    }
    RtlReleaseSRWLockExclusive( &dyn_dep_lock );

    if (!found) return E_INVALIDARG;

    if (found->dll_cookie)
        LdrRemoveDllDirectory( found->dll_cookie );
    free_package_entry( &found->pkg );
    HeapFree( GetProcessHeap(), 0, found );

    InterlockedIncrement( &pkg_graph_rev_id );
    return S_OK;
}

/***********************************************************************
 *         GetResolvedPackageFullNameForPackageDependency   (kernelbase.@)
 */
HRESULT WINAPI GetResolvedPackageFullNameForPackageDependency( const WCHAR *dep_id, WCHAR **full_name )
{
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    PACKAGE_VERSION min_ver;
    DWORD arch_mask = 0;
    struct appx_package_entry resolved;
    WCHAR *copy;
    BOOL found;

    TRACE( "(%s, %p)\n", debugstr_w(dep_id), full_name );
    if (!dep_id || !*dep_id || !full_name) return E_INVALIDARG;
    *full_name = NULL;

    RtlAcquireSRWLockShared( &dyn_dep_lock );
    found = lookup_dyn_dep_def_locked( dep_id, family_name, ARRAY_SIZE(family_name), &min_ver, &arch_mask );
    RtlReleaseSRWLockShared( &dyn_dep_lock );
    if (!found) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    if (!resolve_package_by_family( family_name, min_ver, arch_mask, &resolved ))
        return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    copy = heap_strdup_w( resolved.full_name );
    free_package_entry( &resolved );
    if (!copy) return E_OUTOFMEMORY;

    *full_name = copy;
    return S_OK;
}

/***********************************************************************
 *         GetResolvedPackageFullNameForPackageDependency2   (kernelbase.@)
 */
HRESULT WINAPI GetResolvedPackageFullNameForPackageDependency2( const WCHAR *dep_id, WCHAR **full_name )
{
    return GetResolvedPackageFullNameForPackageDependency( dep_id, full_name );
}

/***********************************************************************
 *         GetIdForPackageDependencyContext   (kernelbase.@)
 */
HRESULT WINAPI GetIdForPackageDependencyContext( HANDLE ctx, WCHAR **dep_id )
{
    struct dyn_pkg_dep_ctx *iter;
    WCHAR *copy = NULL;

    TRACE( "(%p, %p)\n", ctx, dep_id );
    if (!ctx || !dep_id) return E_INVALIDARG;
    *dep_id = NULL;

    RtlAcquireSRWLockShared( &dyn_dep_lock );
    LIST_FOR_EACH_ENTRY( iter, &dyn_dep_ctxs, struct dyn_pkg_dep_ctx, entry )
    {
        if ((HANDLE)iter == ctx)
        {
            copy = heap_strdup_w( iter->dep_id );
            break;
        }
    }
    RtlReleaseSRWLockShared( &dyn_dep_lock );

    if (!copy) return E_INVALIDARG;
    *dep_id = copy;
    return S_OK;
}

/***********************************************************************
 *         OpenState   (kernelbase.@)
 */
HANDLE WINAPI OpenState( void )
{
    TRACE( "()\n" );
    SetLastError( APPMODEL_ERROR_NO_PACKAGE );
    return NULL;
}

/***********************************************************************
 *         OpenStateExplicit   (kernelbase.@)
 */
HANDLE WINAPI OpenStateExplicit( HANDLE token, const WCHAR *full_name )
{
    TRACE( "(%p, %s)\n", token, debugstr_w(full_name) );
    SetLastError( ERROR_NOT_FOUND );
    return NULL;
}

/***********************************************************************
 *         CloseState   (kernelbase.@)
 */
BOOL WINAPI CloseState( HANDLE state )
{
    TRACE( "(%p)\n", state );
    if (!state)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *         GetStateFolder   (kernelbase.@)
 */
BOOL WINAPI GetStateFolder( HANDLE state, DWORD folder_type, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %lu, %p, %p)\n", state, folder_type, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

/***********************************************************************
 *         GetSystemAppDataFolder   (kernelbase.@)
 */
BOOL WINAPI GetSystemAppDataFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

/***********************************************************************
 *         GetSystemAppDataKey   (kernelbase.@)
 */
LONG WINAPI GetSystemAppDataKey( HANDLE state, HKEY *key, void *reserved1, void *reserved2 )
{
    TRACE( "(%p, %p, %p, %p)\n", state, key, reserved1, reserved2 );
    if (key) *key = NULL;
    return ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *         Process State Manager (PSM) key helpers
 */
static BOOL parse_psm_key( const WCHAR *key, const WCHAR **pkg, size_t *pkg_len,
                           const WCHAR **app, size_t *app_len,
                           const WCHAR **dyn, size_t *dyn_len )
{
    const WCHAR *p1, *p2, *end;

    if (!key || !*key) return FALSE;
    p1 = wcschr( key, '+' );
    if (!p1 || p1 == key) return FALSE;
    end = p1 + 1;
    if (!*end) return FALSE;
    p2 = wcschr( end, '+' );
    if (p2)
    {
        if (p2 == end || !p2[1]) return FALSE;
        if (wcschr( p2 + 1, '+' )) return FALSE;
        *pkg = key;
        *pkg_len = p1 - key;
        *app = end;
        *app_len = p2 - end;
        *dyn = p2 + 1;
        *dyn_len = wcslen( p2 + 1 );
    }
    else
    {
        *pkg = key;
        *pkg_len = p1 - key;
        *app = end;
        *app_len = wcslen( end );
        *dyn = NULL;
        *dyn_len = 0;
    }
    return TRUE;
}

static NTSTATUS copy_wstr_slice_nt( const WCHAR *src, size_t len, WCHAR *dst, ULONG *dst_len )
{
    ULONG needed = (ULONG)(len + 1);
    if (!dst_len) return STATUS_INVALID_PARAMETER;
    if (!dst || *dst_len < needed)
    {
        *dst_len = needed;
        return STATUS_BUFFER_TOO_SMALL;
    }
    memcpy( dst, src, len * sizeof(WCHAR) );
    dst[len] = 0;
    *dst_len = needed;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *         PsmIsValidKey   (kernelbase.@)
 */
BOOLEAN WINAPI PsmIsValidKey( const WCHAR *key )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;

    TRACE( "(%s)\n", debugstr_w(key) );
    return parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len );
}

/***********************************************************************
 *         PsmIsDynamicKey   (kernelbase.@)
 */
BOOLEAN WINAPI PsmIsDynamicKey( const WCHAR *key )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;

    TRACE( "(%s)\n", debugstr_w(key) );
    if (!parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len )) return FALSE;
    return dyn != NULL;
}

/***********************************************************************
 *         PsmEqualPackage   (kernelbase.@)
 */
BOOLEAN WINAPI PsmEqualPackage( const WCHAR *key1, const WCHAR *key2 )
{
    const WCHAR *p1, *a1, *d1, *p2, *a2, *d2;
    size_t pl1, al1, dl1, pl2, al2, dl2;

    TRACE( "(%s, %s)\n", debugstr_w(key1), debugstr_w(key2) );
    if (!parse_psm_key( key1, &p1, &pl1, &a1, &al1, &d1, &dl1 )) return FALSE;
    if (!parse_psm_key( key2, &p2, &pl2, &a2, &al2, &d2, &dl2 )) return FALSE;
    if (pl1 != pl2) return FALSE;
    return CompareStringOrdinal( p1, (int)pl1, p2, (int)pl2, TRUE ) == CSTR_EQUAL;
}

/***********************************************************************
 *         PsmEqualApplication   (kernelbase.@)
 */
BOOLEAN WINAPI PsmEqualApplication( const WCHAR *key1, const WCHAR *key2 )
{
    const WCHAR *p1, *a1, *d1, *p2, *a2, *d2;
    size_t pl1, al1, dl1, pl2, al2, dl2;

    TRACE( "(%s, %s)\n", debugstr_w(key1), debugstr_w(key2) );
    if (!parse_psm_key( key1, &p1, &pl1, &a1, &al1, &d1, &dl1 )) return FALSE;
    if (!parse_psm_key( key2, &p2, &pl2, &a2, &al2, &d2, &dl2 )) return FALSE;
    if (pl1 != pl2 || al1 != al2) return FALSE;
    return CompareStringOrdinal( p1, (int)pl1, p2, (int)pl2, TRUE ) == CSTR_EQUAL &&
           CompareStringOrdinal( a1, (int)al1, a2, (int)al2, TRUE ) == CSTR_EQUAL;
}

/***********************************************************************
 *         PsmIsChildKey   (kernelbase.@)
 */
BOOLEAN WINAPI PsmIsChildKey( const WCHAR *parent_key, const WCHAR *child_key )
{
    TRACE( "(%s, %s)\n", debugstr_w(parent_key), debugstr_w(child_key) );
    if (!PsmIsValidKey( parent_key ) || PsmIsDynamicKey( parent_key )) return FALSE;
    if (!PsmIsDynamicKey( child_key )) return FALSE;
    return PsmEqualApplication( parent_key, child_key );
}

/***********************************************************************
 *         PsmCreateKey   (kernelbase.@)
 */
NTSTATUS WINAPI PsmCreateKey( const WCHAR *full_name, const WCHAR *app_id, WCHAR *key_buf, ULONG *key_len )
{
    size_t flen, alen;
    ULONG needed;

    TRACE( "(%s, %s, %p, %p)\n", debugstr_w(full_name), debugstr_w(app_id), key_buf, key_len );
    if (!full_name || !*full_name || !app_id || !*app_id || !key_len)
        return STATUS_INVALID_PARAMETER;

    flen = wcslen( full_name );
    alen = wcslen( app_id );
    needed = (ULONG)(flen + 1 + alen + 1);
    if (!key_buf || *key_len < needed)
    {
        *key_len = needed;
        return STATUS_BUFFER_TOO_SMALL;
    }
    memcpy( key_buf, full_name, flen * sizeof(WCHAR) );
    key_buf[flen] = '+';
    memcpy( key_buf + flen + 1, app_id, (alen + 1) * sizeof(WCHAR) );
    *key_len = needed;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *         PsmCreateKeyWithDynamicId   (kernelbase.@)
 */
NTSTATUS WINAPI PsmCreateKeyWithDynamicId( const WCHAR *full_name, const WCHAR *app_id,
                                           const GUID *dynamic_id, WCHAR *key_buf, ULONG *key_len )
{
    UNICODE_STRING guid_str;
    size_t flen, alen, glen;
    ULONG needed;
    NTSTATUS status;

    TRACE( "(%s, %s, %s, %p, %p)\n", debugstr_w(full_name), debugstr_w(app_id),
           debugstr_guid(dynamic_id), key_buf, key_len );
    if (!dynamic_id)
        return PsmCreateKey( full_name, app_id, key_buf, key_len );
    if (!full_name || !*full_name || !app_id || !*app_id || !key_len)
        return STATUS_INVALID_PARAMETER;

    status = RtlStringFromGUID( dynamic_id, &guid_str );
    if (status) return status;

    flen = wcslen( full_name );
    alen = wcslen( app_id );
    glen = guid_str.Length / sizeof(WCHAR);
    needed = (ULONG)(flen + 1 + alen + 1 + glen + 1);
    if (!key_buf || *key_len < needed)
    {
        *key_len = needed;
        RtlFreeUnicodeString( &guid_str );
        return STATUS_BUFFER_TOO_SMALL;
    }
    memcpy( key_buf, full_name, flen * sizeof(WCHAR) );
    key_buf[flen] = '+';
    memcpy( key_buf + flen + 1, app_id, alen * sizeof(WCHAR) );
    key_buf[flen + 1 + alen] = '+';
    memcpy( key_buf + flen + 1 + alen + 1, guid_str.Buffer, glen * sizeof(WCHAR) );
    key_buf[needed - 1] = 0;
    *key_len = needed;
    RtlFreeUnicodeString( &guid_str );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *         PsmGetPackageFullNameFromKey   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetPackageFullNameFromKey( const WCHAR *key, WCHAR *buf, ULONG *len )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;

    TRACE( "(%s, %p, %p)\n", debugstr_w(key), buf, len );
    if (!parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len ))
        return STATUS_INVALID_PARAMETER;
    return copy_wstr_slice_nt( pkg, pkg_len, buf, len );
}

/***********************************************************************
 *         PsmGetApplicationNameFromKey   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetApplicationNameFromKey( const WCHAR *key, WCHAR *buf, ULONG *len )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;

    TRACE( "(%s, %p, %p)\n", debugstr_w(key), buf, len );
    if (!parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len ))
        return STATUS_INVALID_PARAMETER;
    return copy_wstr_slice_nt( app, app_len, buf, len );
}

/***********************************************************************
 *         PsmGetAumidFromKey   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetAumidFromKey( const WCHAR *key, WCHAR *buf, ULONG *len )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 fam_len = ARRAY_SIZE(family_name);
    ULONG needed;
    LONG err;

    TRACE( "(%s, %p, %p)\n", debugstr_w(key), buf, len );
    if (!len || !parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len ))
        return STATUS_INVALID_PARAMETER;
    if (pkg_len >= ARRAY_SIZE(full_name))
        return STATUS_INVALID_PARAMETER;

    memcpy( full_name, pkg, pkg_len * sizeof(WCHAR) );
    full_name[pkg_len] = 0;
    err = PackageFamilyNameFromFullName( full_name, &fam_len, family_name );
    if (err != ERROR_SUCCESS) return STATUS_INVALID_PARAMETER;

    needed = (fam_len - 1) + 1 + (ULONG)app_len + 1;
    if (!buf || *len < needed)
    {
        *len = needed;
        return STATUS_BUFFER_TOO_SMALL;
    }
    memcpy( buf, family_name, (fam_len - 1) * sizeof(WCHAR) );
    buf[fam_len - 1] = '!';
    memcpy( buf + fam_len, app, app_len * sizeof(WCHAR) );
    buf[needed - 1] = 0;
    *len = needed;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *         PsmGetDynamicIdFromKey   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetDynamicIdFromKey( const WCHAR *key, GUID *dynamic_id )
{
    const WCHAR *pkg, *app, *dyn;
    size_t pkg_len, app_len, dyn_len;
    UNICODE_STRING str;

    TRACE( "(%s, %p)\n", debugstr_w(key), dynamic_id );
    if (!dynamic_id || !parse_psm_key( key, &pkg, &pkg_len, &app, &app_len, &dyn, &dyn_len ))
        return STATUS_INVALID_PARAMETER;
    if (!dyn) return STATUS_NOT_FOUND;

    RtlInitUnicodeString( &str, dyn );
    return RtlGUIDFromString( &str, dynamic_id );
}

/***********************************************************************
 *         PsmGetKeyFromToken   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetKeyFromToken( HANDLE token, WCHAR *buf, ULONG *len, ULONG *flags )
{
    TRACE( "(%p, %p, %p, %p)\n", token, buf, len, flags );
    if (!token || !len) return STATUS_INVALID_PARAMETER;
    if (flags) *flags = 0;
    return STATUS_NOT_FOUND;
}

/***********************************************************************
 *         PsmGetKeyFromProcess   (kernelbase.@)
 */
NTSTATUS WINAPI PsmGetKeyFromProcess( HANDLE process, WCHAR *buf, ULONG *len, ULONG *flags )
{
    TRACE( "(%p, %p, %p, %p)\n", process, buf, len, flags );
    if (!process || !len) return STATUS_INVALID_PARAMETER;
    if (flags) *flags = 0;
    return STATUS_NOT_FOUND;
}

/***********************************************************************
 *         State Repository APIs
 */
BOOL WINAPI AcquireStateLock( HANDLE lock, DWORD flags, DWORD timeout )
{
    TRACE( "(%p, %#lx, %lu)\n", lock, flags, timeout );
    SetLastError( lock ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI CheckIfStateChangeNotificationExists( HANDLE state, BOOL *exists )
{
    TRACE( "(%p, %p)\n", state, exists );
    if (exists) *exists = FALSE;
    SetLastError( state ? ERROR_NOT_FOUND : ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI CloseStateAtom( HANDLE atom )
{
    TRACE( "(%p)\n", atom );
    if (!atom) { SetLastError( ERROR_INVALID_HANDLE ); return FALSE; }
    return TRUE;
}

BOOL WINAPI CloseStateChangeNotification( HANDLE notification )
{
    TRACE( "(%p)\n", notification );
    if (!notification) { SetLastError( ERROR_INVALID_HANDLE ); return FALSE; }
    return TRUE;
}

BOOL WINAPI CloseStateContainer( HANDLE container )
{
    TRACE( "(%p)\n", container );
    if (!container) { SetLastError( ERROR_INVALID_HANDLE ); return FALSE; }
    return TRUE;
}

BOOL WINAPI CloseStateLock( HANDLE lock )
{
    TRACE( "(%p)\n", lock );
    if (!lock) { SetLastError( ERROR_INVALID_HANDLE ); return FALSE; }
    return TRUE;
}

BOOL WINAPI CommitStateAtom( HANDLE atom, HANDLE container, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", atom, container, flags );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

HANDLE WINAPI CreateStateAtom( void )
{
    TRACE( "()\n" );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return NULL;
}

HANDLE WINAPI CreateStateChangeNotification( HANDLE state )
{
    TRACE( "(%p)\n", state );
    SetLastError( state ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_HANDLE );
    return NULL;
}

HANDLE WINAPI CreateStateContainer( HANDLE state, DWORD scope, const WCHAR *name, DWORD disposition )
{
    TRACE( "(%p, %lu, %s, %#lx)\n", state, scope, debugstr_w(name), disposition );
    SetLastError( state ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_HANDLE );
    return NULL;
}

HANDLE WINAPI CreateStateLock( HANDLE state )
{
    TRACE( "(%p)\n", state );
    SetLastError( state ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_HANDLE );
    return NULL;
}

HANDLE WINAPI CreateStateSubcontainer( HANDLE container, const WCHAR *name, DWORD disposition )
{
    TRACE( "(%p, %s, %#lx)\n", container, debugstr_w(name), disposition );
    SetLastError( container ? ERROR_CALL_NOT_IMPLEMENTED : ERROR_INVALID_HANDLE );
    return NULL;
}

BOOL WINAPI DeleteStateAtomValue( HANDLE atom, const WCHAR *name )
{
    TRACE( "(%p, %s)\n", atom, debugstr_w(name) );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI DeleteStateContainer( HANDLE container, const WCHAR *name )
{
    TRACE( "(%p, %s)\n", container, debugstr_w(name) );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI DeleteStateContainerValue( HANDLE container, const WCHAR *name )
{
    TRACE( "(%p, %s)\n", container, debugstr_w(name) );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

HANDLE WINAPI DuplicateStateContainerHandle( HANDLE container )
{
    TRACE( "(%p)\n", container );
    SetLastError( ERROR_INVALID_HANDLE );
    return NULL;
}

BOOL WINAPI EnumerateStateAtomValues( HANDLE atom, void *buffer, UINT32 *size )
{
    TRACE( "(%p, %p, %p)\n", atom, buffer, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI EnumerateStateContainerItems( HANDLE container, DWORD flags, void *buffer, UINT32 *size )
{
    TRACE( "(%p, %#lx, %p, %p)\n", container, flags, buffer, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetAppDataFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetHivePath( HANDLE state, DWORD hive_id, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %lu, %p, %p)\n", state, hive_id, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetPublisherCacheFolder( HANDLE state, const WCHAR *folder_name, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %s, %p, %p)\n", state, debugstr_w(folder_name), path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetPublisherRootFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetRoamingLastObservedChangeTime( HANDLE state, FILETIME *time )
{
    TRACE( "(%p, %p)\n", state, time );
    if (time) memset( time, 0, sizeof(*time) );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetSecureSystemAppDataFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetSerializedAtomBytes( HANDLE atom, BYTE *buffer, UINT32 *size )
{
    TRACE( "(%p, %p, %p)\n", atom, buffer, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetSharedLocalFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetStateContainerDepth( HANDLE container, UINT32 *depth )
{
    TRACE( "(%p, %p)\n", container, depth );
    if (depth) *depth = 0;
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetStateRootFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetStateRootFolderBase( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetStateSettingsFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI GetStateVersion( HANDLE state, UINT32 *version, BOOL *has_version )
{
    TRACE( "(%p, %p, %p)\n", state, version, has_version );
    if (version) *version = 0;
    if (has_version) *has_version = FALSE;
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

LONG WINAPI GetSystemMetadataPath( UINT32 *len, WCHAR *path )
{
    TRACE( "(%p, %p)\n", len, path );
    if (!len) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetSystemMetadataPathForPackage( const WCHAR *full_name, UINT32 *len, WCHAR *path )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(full_name), len, path );
    if (!full_name || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetSystemMetadataPathForPackageFamily( const WCHAR *family_name, UINT32 *len, WCHAR *path )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(family_name), len, path );
    if (!family_name || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

BOOL WINAPI GetSystemStateRootFolder( HANDLE state, WCHAR *path, UINT32 *len )
{
    TRACE( "(%p, %p, %p)\n", state, path, len );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

HANDLE WINAPI OpenStateAtom( const BYTE *data, UINT32 size )
{
    TRACE( "(%p, %u)\n", data, size );
    SetLastError( ERROR_INVALID_PARAMETER );
    return NULL;
}

HANDLE WINAPI OpenStateExplicitForUserSid( PSID user_sid, const WCHAR *full_name )
{
    TRACE( "(%p, %s)\n", user_sid, debugstr_w(full_name) );
    SetLastError( ERROR_NOT_FOUND );
    return NULL;
}

HANDLE WINAPI OpenStateExplicitForUserSidString( const WCHAR *sid_str, const WCHAR *full_name )
{
    TRACE( "(%s, %s)\n", debugstr_w(sid_str), debugstr_w(full_name) );
    SetLastError( ERROR_NOT_FOUND );
    return NULL;
}

BOOL WINAPI OverrideRoamingDataModificationTimesInRange( HANDLE state, const FILETIME *start_time,
                                                         const FILETIME *end_time, const FILETIME *override_time )
{
    TRACE( "(%p, %p, %p, %p)\n", state, start_time, end_time, override_time );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI PublishStateChangeNotification( HANDLE notification )
{
    TRACE( "(%p)\n", notification );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI QueryStateAtomValueInfo( HANDLE atom, const WCHAR *name, void *info )
{
    TRACE( "(%p, %s, %p)\n", atom, debugstr_w(name), info );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI QueryStateContainerCreatedNew( HANDLE container, BOOL *created_new )
{
    TRACE( "(%p, %p)\n", container, created_new );
    if (created_new) *created_new = FALSE;
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI QueryStateContainerItemInfo( HANDLE container, const WCHAR *name, void *info )
{
    TRACE( "(%p, %s, %p)\n", container, debugstr_w(name), info );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI ReadStateAtomValue( HANDLE atom, const WCHAR *name, DWORD *type, void *data, UINT32 *size )
{
    TRACE( "(%p, %s, %p, %p, %p)\n", atom, debugstr_w(name), type, data, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI ReadStateContainerValue( HANDLE container, const WCHAR *name, DWORD *type, void *data, UINT32 *size )
{
    TRACE( "(%p, %s, %p, %p, %p)\n", container, debugstr_w(name), type, data, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI RegisterStateChangeNotification( HANDLE notification, const WCHAR *name )
{
    TRACE( "(%p, %s)\n", notification, debugstr_w(name) );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI RegisterStateLock( HANDLE state )
{
    TRACE( "(%p)\n", state );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI ReleaseStateLock( HANDLE lock )
{
    TRACE( "(%p)\n", lock );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI ResetState( HANDLE state )
{
    TRACE( "(%p)\n", state );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI SaveStateRootFolderPath( HANDLE state, const WCHAR *path )
{
    TRACE( "(%p, %s)\n", state, debugstr_w(path) );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI SetRoamingLastObservedChangeTime( HANDLE state, const FILETIME *time )
{
    TRACE( "(%p, %p)\n", state, time );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI SetStateVersion( HANDLE state, UINT32 version )
{
    TRACE( "(%p, %u)\n", state, version );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

LONG WINAPI SharedLocalIsEnabled( BOOL *enabled )
{
    TRACE( "(%p)\n", enabled );
    if (!enabled) return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return ERROR_SUCCESS;
}

BOOL WINAPI SubscribeStateChangeNotification( HANDLE notification, void *callback, void *context )
{
    TRACE( "(%p, %p, %p)\n", notification, callback, context );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI UnregisterStateChangeNotification( HANDLE notification )
{
    TRACE( "(%p)\n", notification );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI UnregisterStateLock( HANDLE state, DWORD flags )
{
    TRACE( "(%p, %#lx)\n", state, flags );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI UnsubscribeStateChangeNotification( HANDLE notification )
{
    TRACE( "(%p)\n", notification );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI WriteStateAtomValue( HANDLE atom, const WCHAR *name, DWORD type, const void *data, UINT32 size )
{
    TRACE( "(%p, %s, %lu, %p, %u)\n", atom, debugstr_w(name), type, data, size );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI WriteStateContainerValue( HANDLE container, const WCHAR *name, DWORD type,
                                      const void *data, UINT32 size, DWORD flags )
{
    TRACE( "(%p, %s, %lu, %p, %u, %#lx)\n", container, debugstr_w(name), type, data, size, flags );
    SetLastError( ERROR_INVALID_HANDLE );
    return FALSE;
}

/***********************************************************************
 *         Package / AppX / Extension / Protocol / MSIX APIs
 */
HRESULT WINAPI AddDependencyToProcessPackageGraph( const WCHAR *dep_id, INT32 rank, DWORD options, void **context )
{
    TRACE( "(%s, %d, %#lx, %p)\n", debugstr_w(dep_id), rank, options, context );
    if (context) *context = NULL;
    if (!dep_id || !context) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AddExtensionProgId( const WCHAR *aumid, const WCHAR *prog_id, const WCHAR *category, void *reserved )
{
    TRACE( "(%s, %s, %s, %p)\n", debugstr_w(aumid), debugstr_w(prog_id), debugstr_w(category), reserved );
    if (!aumid || !prog_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddPackageNameAliasesByPackageDependency( const WCHAR *dep_id, UINT32 count, const void *aliases )
{
    TRACE( "(%s, %u, %p)\n", debugstr_w(dep_id), count, aliases );
    if (!dep_id) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AddPackageNameAliasesByPackageFullName( const WCHAR *full_name, UINT32 count, const void *aliases )
{
    TRACE( "(%s, %u, %p)\n", debugstr_w(full_name), count, aliases );
    if (!full_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AppXGetApplicationData( const WCHAR *full_name, const WCHAR *app_id, void *p3, void *p4,
                                       void *p5, void *p6, void *p7, void *p8 )
{
    TRACE( "(%s, %s, %p, %p, %p, %p, %p, %p)\n", debugstr_w(full_name), debugstr_w(app_id), p3, p4, p5, p6, p7, p8 );
    if (!full_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AppXGetDevelopmentMode( const WCHAR *full_name, BOOL *dev_mode )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), dev_mode );
    if (!full_name || !dev_mode) return E_INVALIDARG;
    *dev_mode = FALSE;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AppXGetPackageCapabilities( const WCHAR *full_name, void *p2, void *p3, void *p4 )
{
    TRACE( "(%s, %p, %p, %p)\n", debugstr_w(full_name), p2, p3, p4 );
    if (!full_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI AppXGetPackageSid( const WCHAR *moniker, PSID *sid )
{
    TRACE( "(%s, %p)\n", debugstr_w(moniker), sid );
    if (sid) *sid = NULL;
    if (!moniker || !sid) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
}

HRESULT WINAPI AppXLookupDisplayName( const WCHAR *moniker, WCHAR **display_name )
{
    TRACE( "(%s, %p)\n", debugstr_w(moniker), display_name );
    if (display_name) *display_name = NULL;
    if (!moniker || !display_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
}

HRESULT WINAPI AppXLookupMoniker( const WCHAR *full_name, WCHAR **moniker )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), moniker );
    if (moniker) *moniker = NULL;
    if (!full_name || !moniker) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
}

NTSTATUS WINAPI AppXPostSuccessExtension( void *context, HANDLE process )
{
    TRACE( "(%p, %p)\n", context, process );
    return STATUS_SUCCESS;
}

HRESULT WINAPI AppXPreCreationExtension( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6, void *p7 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6, p7 );
    return E_NOTIMPL;
}

void WINAPI AppXReleaseAppXContext( void *context )
{
    TRACE( "(%p)\n", context );
}

HRESULT WINAPI AppXUpdatePackageCapabilities( void *p1, void *p2, void *p3, void *p4 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
    return E_NOTIMPL;
}

LONG WINAPI ApplicationUserModelIdFromProductId( const GUID *product_id, UINT32 *len, WCHAR *aumid )
{
    TRACE( "(%s, %p, %p)\n", debugstr_guid(product_id), len, aumid );
    if (!product_id || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI CouldMultiUserAppsBehaviorBePossibleForPackage( const WCHAR *full_name, BOOL *possible )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), possible );
    if (!full_name || !possible) return E_INVALIDARG;
    *possible = FALSE;
    return S_OK;
}

HRESULT WINAPI EnumerateExtensionNames( const WCHAR *category, const WCHAR *filter, DWORD index,
                                        WCHAR *buf, UINT32 *len, void *reserved )
{
    TRACE( "(%s, %s, %lu, %p, %p, %p)\n", debugstr_w(category), debugstr_w(filter), index, buf, len, reserved );
    if (!category || !len) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NO_MORE_ITEMS );
}

HRESULT WINAPI ExtensionProgIdExists( const WCHAR *prog_id, const WCHAR *category, BOOL *exists )
{
    TRACE( "(%s, %s, %p)\n", debugstr_w(prog_id), debugstr_w(category), exists );
    if (exists) *exists = FALSE;
    if (!prog_id || !exists) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI FindPackageDependency( const WCHAR *dep_id, void *p2, void *p3 )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(dep_id), p2, p3 );
    if (!dep_id) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI GetAlternatePackageRoots( UINT32 *len, WCHAR *buffer )
{
    TRACE( "(%p, %p)\n", len, buffer );
    if (!len) return E_INVALIDARG;
    return E_NOTIMPL;
}

LONG WINAPI GetCurrentPackageApplicationResourcesContext( UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%u, %#lx, %p)\n", index, flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetCurrentPackageContext( UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%u, %#lx, %p)\n", index, flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetCurrentPackageGlobalizationContext( UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%u, %#lx, %p)\n", index, flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

HRESULT WINAPI GetCurrentPackageInfo_PackageNameAliases( DWORD flags, UINT32 *len, BYTE *buffer, UINT32 *count )
{
    TRACE( "(%#lx, %p, %p, %p)\n", flags, len, buffer, count );
    if (count) *count = 0;
    if (!len) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
}

LONG WINAPI GetCurrentPackageResourcesContext( UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%u, %#lx, %p)\n", index, flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetCurrentPackageSecurityContext( DWORD flags, void **context )
{
    TRACE( "(%#lx, %p)\n", flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetCurrentTargetPlatformContext( DWORD flags, void **context )
{
    TRACE( "(%#lx, %p)\n", flags, context );
    if (context) *context = NULL;
    return APPMODEL_ERROR_NO_PACKAGE;
}

LONG WINAPI GetEffectivePackageStatusForUser( PSID user_sid, const WCHAR *full_name, UINT32 *status )
{
    TRACE( "(%p, %s, %p)\n", user_sid, debugstr_w(full_name), status );
    if (!full_name || !status) return ERROR_INVALID_PARAMETER;
    *status = 0;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetEffectivePackageStatusForUserSid( PSID user_sid, const WCHAR *full_name, UINT32 *status )
{
    TRACE( "(%p, %s, %p)\n", user_sid, debugstr_w(full_name), status );
    if (!full_name || !status) return ERROR_INVALID_PARAMETER;
    *status = 0;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI GetExtensionApplicationUserModelId( const WCHAR *category, const WCHAR *name, DWORD flags,
                                                   WCHAR *buf, UINT32 *len )
{
    TRACE( "(%s, %s, %#lx, %p, %p)\n", debugstr_w(category), debugstr_w(name), flags, buf, len );
    if (!category || !name || !len) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI GetExtensionProgIds( const WCHAR *aumid, const WCHAR *category, void *p3, void *p4, void *p5 )
{
    TRACE( "(%s, %s, %p, %p, %p)\n", debugstr_w(aumid), debugstr_w(category), p3, p4, p5 );
    return E_NOTIMPL;
}

HRESULT WINAPI GetExtensionProperty( const WCHAR *aumid, const WCHAR *category, const WCHAR *ext_id,
                                     const WCHAR *prop_name, DWORD *type, void *buf, UINT32 *size )
{
    TRACE( "(%s, %s, %s, %s, %p, %p, %p)\n", debugstr_w(aumid), debugstr_w(category),
           debugstr_w(ext_id), debugstr_w(prop_name), type, buf, size );
    if (!category || !prop_name || !size) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI GetExtensionProperty2( const WCHAR *aumid, const WCHAR *category, const WCHAR *ext_id,
                                      const WCHAR *prop_name, DWORD flags, DWORD *type, void *buf, UINT32 *size )
{
    TRACE( "(%s, %s, %s, %s, %#lx, %p, %p, %p)\n", debugstr_w(aumid), debugstr_w(category),
           debugstr_w(ext_id), debugstr_w(prop_name), flags, type, buf, size );
    if (!category || !prop_name || !size) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI GetPackageApplicationContext( void *pkg_ref, UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%p, %u, %#lx, %p)\n", pkg_ref, index, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageApplicationProperty( void *context, UINT32 prop_id, UINT32 *size, void *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, size, value );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageApplicationPropertyString( void *context, UINT32 prop_id, UINT32 *len, WCHAR *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, len, value );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageApplicationResourcesContext( void *pkg_ref, UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%p, %u, %#lx, %p)\n", pkg_ref, index, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageContext( void *pkg_ref, UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%p, %u, %#lx, %p)\n", pkg_ref, index, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

HRESULT WINAPI GetPackageDependencyInformation( const WCHAR *dep_id, void *p2, void *p3, void *p4,
                                                void *p5, void *p6, void *p7, void *p8, void *p9 )
{
    TRACE( "(%s, %p, %p, %p, %p, %p, %p, %p, %p)\n", debugstr_w(dep_id), p2, p3, p4, p5, p6, p7, p8, p9 );
    if (!dep_id) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI GetPackageFamilyNameFromFilePath( const WCHAR *path, UINT32 *len, WCHAR *family_name )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(path), len, family_name );
    if (!path || !len) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

HRESULT WINAPI GetPackageFamilyNameFromProgId( const WCHAR *prog_id, UINT32 *len, WCHAR *family_name )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(prog_id), len, family_name );
    if (!prog_id || !len) return E_INVALIDARG;
    return E_NOTIMPL;
}

LONG WINAPI GetPackageGlobalizationContext( void *pkg_ref, UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%p, %u, %#lx, %p)\n", pkg_ref, index, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageGlobalizationProperty( void *context, UINT32 prop_id, UINT32 *size, void *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, size, value );
    return ERROR_INVALID_PARAMETER;
}

HRESULT WINAPI GetPackageNameAliasesByPackageFullName( const WCHAR *full_name, UINT32 *count, void **aliases )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(full_name), count, aliases );
    if (count) *count = 0;
    if (aliases) *aliases = NULL;
    if (!full_name || !count || !aliases) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI GetPackagePathOnVolume( const WCHAR *full_name, const WCHAR *volume, UINT32 *len, WCHAR *path )
{
    TRACE( "(%s, %s, %p, %p)\n", debugstr_w(full_name), debugstr_w(volume), len, path );
    if (!full_name || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetPackageProperty( void *context, UINT32 prop_id, UINT32 *size, void *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, size, value );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackagePropertyString( void *context, UINT32 prop_id, UINT32 *len, WCHAR *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, len, value );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageResourcesContext( void *pkg_ref, UINT32 index, DWORD flags, void **context )
{
    TRACE( "(%p, %u, %#lx, %p)\n", pkg_ref, index, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageResourcesProperty( void *context, UINT32 prop_id, UINT32 *size, void *value, UINT32 *flags )
{
    TRACE( "(%p, %u, %p, %p, %p)\n", context, prop_id, size, value, flags );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageSecurityContext( void *pkg_ref, DWORD flags, void **context )
{
    TRACE( "(%p, %#lx, %p)\n", pkg_ref, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageSecurityProperty( void *context, UINT32 prop_id, UINT32 *size, void *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, size, value );
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI GetPackageStatusForUserSid( PSID user_sid, const WCHAR *full_name, UINT32 *status )
{
    TRACE( "(%p, %s, %p)\n", user_sid, debugstr_w(full_name), status );
    if (!full_name || !status) return ERROR_INVALID_PARAMETER;
    *status = 0;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetPackageTargetPlatformProperty( void *context, UINT32 prop_id, UINT32 *size, void *value )
{
    TRACE( "(%p, %u, %p, %p)\n", context, prop_id, size, value );
    return ERROR_INVALID_PARAMETER;
}

HRESULT WINAPI GetPackageVolumeSisPath( const WCHAR *volume, UINT32 *len, WCHAR *path )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(volume), len, path );
    if (!volume || !len) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI GetPackagedDataForFile( const WCHAR *path, DWORD flags, void **data, UINT32 *size )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(path), flags, data, size );
    if (data) *data = NULL;
    if (size) *size = 0;
    if (!path) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
}

HRESULT WINAPI GetProcessesUsingPackageDependency( const WCHAR *dep_id, DWORD flags, UINT32 *count,
                                                   DWORD *pids, void *reserved )
{
    TRACE( "(%s, %#lx, %p, %p, %p)\n", debugstr_w(dep_id), flags, count, pids, reserved );
    if (count) *count = 0;
    if (!dep_id || !count) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI GetProtocolAumid( const WCHAR *protocol, DWORD flags, UINT32 *len, WCHAR *aumid )
{
    TRACE( "(%s, %#lx, %p, %p)\n", debugstr_w(protocol), flags, len, aumid );
    if (!protocol || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetProtocolProperty( const WCHAR *protocol, const WCHAR *prop_name, DWORD flags,
                                 DWORD *type, void *buf, UINT32 *size )
{
    TRACE( "(%s, %s, %#lx, %p, %p, %p)\n", debugstr_w(protocol), debugstr_w(prop_name), flags, type, buf, size );
    if (!protocol || !prop_name || !size) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI GetTargetPlatformContext( void *pkg_ref, DWORD flags, void **context )
{
    TRACE( "(%p, %#lx, %p)\n", pkg_ref, flags, context );
    if (context) *context = NULL;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI IncrementPackageStatusVersion( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

LONG WINAPI InvalidateAppModelVersionCache( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

HRESULT WINAPI IsOnDemandRegistrationSupportedForExtensionCategory( const WCHAR *category, BOOL *supported )
{
    TRACE( "(%s, %p)\n", debugstr_w(category), supported );
    if (!category || !supported) return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

BOOL WINAPI IsPackageFeatureSupported( UINT32 feature_id )
{
    TRACE( "(%u)\n", feature_id );
    return FALSE;
}

HRESULT WINAPI MsixIsSystemPackageByAppUserModelId( const WCHAR *aumid, BOOL *is_system, void *reserved )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(aumid), is_system, reserved );
    if (is_system) *is_system = FALSE;
    if (!aumid || !is_system) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MsixIsSystemPackageByPackageFullName( const WCHAR *full_name, BOOL *is_system )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), is_system );
    if (is_system) *is_system = FALSE;
    if (!full_name || !is_system) return E_INVALIDARG;
    return S_OK;
}

LONG WINAPI PackageFamilyNameFromProductId( const GUID *product_id, UINT32 *len, WCHAR *family_name )
{
    TRACE( "(%s, %p, %p)\n", debugstr_guid(product_id), len, family_name );
    if (!product_id || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI PackageFullNameFromProductId( const GUID *product_id, UINT32 *len, WCHAR *full_name,
                                          void *p4, void *p5 )
{
    TRACE( "(%s, %p, %p, %p, %p)\n", debugstr_guid(product_id), len, full_name, p4, p5 );
    if (!product_id || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI PackageIdFromProductId( const GUID *product_id, DWORD flags, UINT32 *size, BYTE *buf,
                                    void *p5, void *p6 )
{
    TRACE( "(%s, %#lx, %p, %p, %p, %p)\n", debugstr_guid(product_id), flags, size, buf, p5, p6 );
    if (!product_id || !size) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI PackageIsEffectiveSupportedUsersMultiple( const WCHAR *full_name, BOOL *multiple )
{
    TRACE( "(%s, %p)\n", debugstr_w(full_name), multiple );
    if (!full_name || !multiple) return E_INVALIDARG;
    *multiple = FALSE;
    return S_OK;
}

LONG WINAPI PackagePublisherAddUserIfNecessary( const WCHAR *full_name, PSID user_sid, DWORD flags )
{
    TRACE( "(%s, %p, %#lx)\n", debugstr_w(full_name), user_sid, flags );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

LONG WINAPI PackageRelativeApplicationIdFromProductId( const GUID *product_id, UINT32 *len, WCHAR *app_id )
{
    TRACE( "(%s, %p, %p)\n", debugstr_guid(product_id), len, app_id );
    if (!product_id || !len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI PackageSidFromFamilyName( const WCHAR *family_name, PSID *sid )
{
    TRACE( "(%s, %p)\n", debugstr_w(family_name), sid );
    if (sid) *sid = NULL;
    if (!family_name || !sid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI PackageSidFromProductId( const GUID *product_id, PSID *sid )
{
    TRACE( "(%s, %p)\n", debugstr_guid(product_id), sid );
    if (sid) *sid = NULL;
    if (!product_id || !sid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI ProductIdFromPackageFamilyName( const WCHAR *family_name, GUID *product_id )
{
    TRACE( "(%s, %p)\n", debugstr_w(family_name), product_id );
    if (!family_name || !product_id) return E_INVALIDARG;
    memset( product_id, 0, sizeof(*product_id) );
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

HRESULT WINAPI PublisherFromPackageFullName( const WCHAR *full_name, UINT32 *len, WCHAR *publisher )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(full_name), len, publisher );
    if (!full_name || !len) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI RefreshPackageInfo( DWORD flags )
{
    TRACE( "(%#lx)\n", flags );
    return APPMODEL_ERROR_NO_PACKAGE;
}

void WINAPI ReleasePackagedDataForFile( void *data )
{
    TRACE( "(%p)\n", data );
}

HRESULT WINAPI RemoveExtensionProgIds( const WCHAR *aumid )
{
    TRACE( "(%s)\n", debugstr_w(aumid) );
    if (!aumid) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

LONG WINAPI RemovePackageStatus( const WCHAR *full_name )
{
    TRACE( "(%s)\n", debugstr_w(full_name) );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI RemovePackageStatusForUser( PSID user_sid, const WCHAR *full_name )
{
    TRACE( "(%p, %s)\n", user_sid, debugstr_w(full_name) );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI SaveAlternatePackageRootPath( const WCHAR *path )
{
    TRACE( "(%s)\n", debugstr_w(path) );
    return E_NOTIMPL;
}

HRESULT WINAPI SetExtensionProperty( const WCHAR *aumid, const WCHAR *category, const WCHAR *ext_id,
                                     const WCHAR *prop_name, DWORD type, const void *value )
{
    TRACE( "(%s, %s, %s, %s, %lu, %p)\n", debugstr_w(aumid), debugstr_w(category),
           debugstr_w(ext_id), debugstr_w(prop_name), type, value );
    if (!category || !prop_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

LONG WINAPI SetIsDeveloperModeEnabled( BOOL enabled )
{
    TRACE( "(%u)\n", enabled );
    return ERROR_ACCESS_DENIED;
}

LONG WINAPI SetIsSideloadingEnabled( BOOL enabled )
{
    TRACE( "(%u)\n", enabled );
    return ERROR_ACCESS_DENIED;
}

LONG WINAPI SetProtocolProperty( const WCHAR *protocol, const WCHAR *prop_name, DWORD type,
                                 const void *data, UINT32 size )
{
    TRACE( "(%s, %s, %lu, %p, %u)\n", debugstr_w(protocol), debugstr_w(prop_name), type, data, size );
    if (!protocol || !prop_name) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

LONG WINAPI UpdatePackageStatus( const WCHAR *full_name, UINT32 status, UINT32 mask )
{
    TRACE( "(%s, %#x, %#x)\n", debugstr_w(full_name), status, mask );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI UpdatePackageStatusForUser( PSID user_sid, const WCHAR *full_name, UINT32 status, UINT32 mask )
{
    TRACE( "(%p, %s, %#x, %#x)\n", user_sid, debugstr_w(full_name), status, mask );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LONG WINAPI UpdatePackageStatusForUserSid( PSID user_sid, const WCHAR *full_name, UINT32 status, UINT32 mask )
{
    TRACE( "(%p, %s, %#x, %#x)\n", user_sid, debugstr_w(full_name), status, mask );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}
