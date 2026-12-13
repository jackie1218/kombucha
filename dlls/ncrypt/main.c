/*
 * New cryptographic library (ncrypt.dll)
 *
 * Copyright 2016 Alex Henrie
 * Copyright 2026 Wine Contributors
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "wincrypt.h"
#include "bcrypt.h"
#include "ncrypt.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ncrypt);

#define MAGIC_PROVIDER  0x4e435250u /* 'NCRP' */
#define MAGIC_KEY       0x4e43524bu /* 'NCRK' */
#define MAGIC_SECRET    0x4e435253u /* 'NCRS' */

enum ksp_alg_id
{
    KSP_ALG_RSA,
    KSP_ALG_DH,
    KSP_ALG_DSA,
    KSP_ALG_ECDH,
    KSP_ALG_ECDH_P256,
    KSP_ALG_ECDH_P384,
    KSP_ALG_ECDH_P521,
    KSP_ALG_ECDSA,
    KSP_ALG_ECDSA_P256,
    KSP_ALG_ECDSA_P384,
    KSP_ALG_ECDSA_P521,
    KSP_ALG_AES,
    KSP_ALG_RC2,
    KSP_ALG_3DES,
    KSP_ALG_DES,
    KSP_ALG_DESX,
    KSP_ALG_3DES_112,
    KSP_ALG_SP800108_CTR_HMAC,
    KSP_ALG_SP80056A_CONCAT,
    KSP_ALG_PBKDF2,
    KSP_ALG_CAPI_KDF,
    KSP_ALG_MLDSA,
    KSP_ALG_COMPOSITE_MLDSA,
    KSP_ALG_MLKEM,
    KSP_ALG_COMPOSITE_MLKEM,
    /* Additional BCrypt KDFs supported for NCryptKeyDerivation (not listed in KSP NCryptEnumAlgorithms) */
    KSP_ALG_TLS1_1_KDF,
    KSP_ALG_TLS1_2_KDF,
    KSP_ALG_HKDF,
};

struct ksp_alg_info
{
    enum ksp_alg_id          id;
    const WCHAR             *name;
    const WCHAR             *group;
    DWORD                    dwClass;
    DWORD                    filter_ops;
    DWORD                    reported_ops;
    DWORD                    default_legacy_spec;
    NCRYPT_SUPPORTED_LENGTHS lengths;
    DWORD                    block_bytes;
    BOOL                     in_enum;
};

static const struct ksp_alg_info ksp_algorithms[] =
{
    { KSP_ALG_RSA,               BCRYPT_RSA_ALGORITHM,               L"RSA",              BCRYPT_ASYMMETRIC_ENCRYPTION_INTERFACE, 0x14, 0x14, AT_KEYEXCHANGE, { 512, 16384,  8, 1024  },  0, TRUE },
    { KSP_ALG_DH,                BCRYPT_DH_ALGORITHM,                L"DH",               BCRYPT_SECRET_AGREEMENT_INTERFACE,      0x08, 0x08, AT_KEYEXCHANGE, { 512,  4096,  8, 1024  },  0, TRUE },
    { KSP_ALG_DSA,               BCRYPT_DSA_ALGORITHM,               L"DSA",              BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, AT_SIGNATURE,   { 512,  3072, 64, 1024  },  0, TRUE },
    { KSP_ALG_ECDH,              BCRYPT_ECDH_ALGORITHM,              L"ECDH",             BCRYPT_SECRET_AGREEMENT_INTERFACE,      0x08, 0x18, 0,              { 112,   528,  1,    0  },  0, TRUE },
    { KSP_ALG_ECDH_P256,         BCRYPT_ECDH_P256_ALGORITHM,         L"ECDH",             BCRYPT_SECRET_AGREEMENT_INTERFACE,      0x08, 0x18, 0,              { 256,   256,  0,  256  },  0, TRUE },
    { KSP_ALG_ECDH_P384,         BCRYPT_ECDH_P384_ALGORITHM,         L"ECDH",             BCRYPT_SECRET_AGREEMENT_INTERFACE,      0x08, 0x18, 0,              { 384,   384,  0,  384  },  0, TRUE },
    { KSP_ALG_ECDH_P521,         BCRYPT_ECDH_P521_ALGORITHM,         L"ECDH",             BCRYPT_SECRET_AGREEMENT_INTERFACE,      0x08, 0x18, 0,              { 521,   521,  0,  521  },  0, TRUE },
    { KSP_ALG_ECDSA,             BCRYPT_ECDSA_ALGORITHM,             L"ECDSA",            BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, 0,              { 112,   528,  1,    0  },  0, TRUE },
    { KSP_ALG_ECDSA_P256,        BCRYPT_ECDSA_P256_ALGORITHM,        L"ECDSA",            BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, 0,              { 256,   256,  0,  256  },  0, TRUE },
    { KSP_ALG_ECDSA_P384,        BCRYPT_ECDSA_P384_ALGORITHM,        L"ECDSA",            BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, 0,              { 384,   384,  0,  384  },  0, TRUE },
    { KSP_ALG_ECDSA_P521,        BCRYPT_ECDSA_P521_ALGORITHM,        L"ECDSA",            BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, 0,              { 521,   521,  0,  521  },  0, TRUE },
    { KSP_ALG_AES,               BCRYPT_AES_ALGORITHM,               L"AES",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              { 128,   256, 64,  256  }, 16, TRUE },
    { KSP_ALG_RC2,               BCRYPT_RC2_ALGORITHM,               L"RC2",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              {  16,   128,  8,  128  },  8, TRUE },
    { KSP_ALG_3DES,              BCRYPT_3DES_ALGORITHM,              L"DES",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              { 192,   192,  0,  192  },  8, TRUE },
    { KSP_ALG_DES,               BCRYPT_DES_ALGORITHM,               L"DES",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              {  64,    64,  0,   64  },  8, TRUE },
    { KSP_ALG_DESX,              BCRYPT_DESX_ALGORITHM,              L"DES",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              { 192,   192,  0,  192  },  8, TRUE },
    { KSP_ALG_3DES_112,          BCRYPT_3DES_112_ALGORITHM,          L"DES",              BCRYPT_CIPHER_INTERFACE,                0x01, 0x01, 0,              { 128,   128,  0,  128  },  8, TRUE },
    { KSP_ALG_SP800108_CTR_HMAC, BCRYPT_SP800108_CTR_HMAC_ALGORITHM, L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, TRUE },
    { KSP_ALG_SP80056A_CONCAT,   BCRYPT_SP80056A_CONCAT_ALGORITHM,   L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, TRUE },
    { KSP_ALG_PBKDF2,            BCRYPT_PBKDF2_ALGORITHM,            L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, TRUE },
    { KSP_ALG_CAPI_KDF,          BCRYPT_CAPI_KDF_ALGORITHM,          L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, TRUE },
    { KSP_ALG_MLDSA,             BCRYPT_MLDSA_ALGORITHM,             L"ML-DSA",           BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, AT_SIGNATURE,   {   0,     0,  0,    0  },  0, TRUE },
    { KSP_ALG_COMPOSITE_MLDSA,   L"Composite-ML-DSA",                L"Composite-ML-DSA", BCRYPT_SIGNATURE_INTERFACE,             0x10, 0x10, AT_SIGNATURE,   {   0,     0,  0,    0  },  0, TRUE },
    { KSP_ALG_MLKEM,             BCRYPT_MLKEM_ALGORITHM,             L"ML-KEM",           BCRYPT_KEY_ENCAPSULATION_INTERFACE,     0x80, 0x80, 0,              {   0,     0,  0,    0  },  0, TRUE },
    { KSP_ALG_COMPOSITE_MLKEM,   L"Composite-ML-KEM",                L"Composite-ML-KEM", BCRYPT_KEY_ENCAPSULATION_INTERFACE,     0x80, 0x80, 0,              {   0,     0,  0,    0  },  0, TRUE },
    /* Non-enumerated BCrypt KDF algorithms */
    { KSP_ALG_TLS1_1_KDF,        BCRYPT_TLS1_1_KDF_ALGORITHM,        L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, FALSE },
    { KSP_ALG_TLS1_2_KDF,        BCRYPT_TLS1_2_KDF_ALGORITHM,        L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, FALSE },
    { KSP_ALG_HKDF,              BCRYPT_HKDF_ALGORITHM,              L"KEY_DERIVATION",   BCRYPT_KEY_DERIVATION_INTERFACE,        0x40, 0x40, 0,              {   0, 16384,  8, 16384 },  0, FALSE },
};

struct custom_prop
{
    WCHAR *name;
    BYTE  *value;
    DWORD  size;
};

struct object
{
    DWORD               magic;
    LONG                refs;
    DWORD               num_custom_props;
    struct custom_prop *custom_props;
};

struct provider
{
    struct object obj;
    WCHAR        *name;
    WCHAR        *use_context;
    BYTE         *alt_storage_loc;
    DWORD         alt_storage_loc_size;
};

struct key
{
    struct object              obj;
    const struct ksp_alg_info *alg;
    struct provider           *provider;
    BCRYPT_KEY_HANDLE          bcrypt_key;
    BOOL                       is_finalized;
    BOOL                       is_imported;
    BOOL                       is_persisted;
    BOOL                       is_machine;
    BOOL                       has_modified;
    FILETIME                   last_modified;
    WCHAR                     *name;
    WCHAR                     *unique_name;
    DWORD                      legacy_keyspec;
    DWORD                      bitlen;
    DWORD                      export_policy;
    DWORD                      key_usage;
    /* Optional user-settable properties */
    BYTE                      *ui_policy;
    DWORD                      ui_policy_size;
    BOOL                       has_hwnd;
    HWND                       hwnd;
    WCHAR                     *use_context;
    BYTE                      *cert_blob;
    DWORD                      cert_blob_size;
    WCHAR                     *ecc_curve_name;
    BYTE                      *sec_descr;
    DWORD                      sec_descr_size;
    /* Symmetric / DH / KDF pending properties */
    WCHAR                      chain_mode[32];
    BYTE                       iv[16];
    DWORD                      iv_len;
    BYTE                      *dh_params;
    DWORD                      dh_params_size;
    BYTE                      *kdf_secret;
    DWORD                      kdf_secret_size;
    BYTE                      *sym_secret;
    DWORD                      sym_secret_size;
};

struct secret
{
    struct object        obj;
    struct provider     *provider;
    BCRYPT_SECRET_HANDLE bcrypt_secret;
};

struct persisted_key_entry
{
    WCHAR                     *name;
    WCHAR                     *unique_name;
    BOOL                       is_machine;
    const struct ksp_alg_info *alg;
    WCHAR                     *ecc_curve_name;
    DWORD                      legacy_keyspec;
    DWORD                      bitlen;
    DWORD                      export_policy;
    DWORD                      key_usage;
    FILETIME                   last_modified;
    WCHAR                      chain_mode[32];
    BYTE                      *sym_secret;
    DWORD                      sym_secret_size;
    BYTE                      *kdf_secret;
    DWORD                      kdf_secret_size;
    WCHAR                     *export_blob_type;
    BYTE                      *export_blob;
    DWORD                      export_blob_size;
    DWORD                      num_custom_props;
    struct custom_prop        *custom_props;
};

static CRITICAL_SECTION store_cs;
static CRITICAL_SECTION_DEBUG store_cs_debug =
{
    0, 0, &store_cs,
    { &store_cs_debug.ProcessLocksList, &store_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": store_cs") }
};
static CRITICAL_SECTION store_cs = { &store_cs_debug, -1, 0, 0, 0, 0 };

static struct persisted_key_entry *persisted_keys;
static DWORD persisted_key_count;
static DWORD persisted_key_cap;

SECURITY_STATUS ncrypt_map_ntstatus(NTSTATUS status)
{
    if ((status & 0xffff0000u) == 0x80090000u)
        return (SECURITY_STATUS)status;

    switch (status)
    {
    case STATUS_SUCCESS:                 return ERROR_SUCCESS;
    case STATUS_INVALID_HANDLE:          return NTE_INVALID_HANDLE;
    case STATUS_INVALID_PARAMETER:       return NTE_INVALID_PARAMETER;
    case STATUS_INVALID_BUFFER_SIZE:     return NTE_INVALID_PARAMETER;
    case STATUS_NO_MEMORY:
    case STATUS_INSUFFICIENT_RESOURCES:  return NTE_NO_MEMORY;
    case STATUS_BUFFER_TOO_SMALL:        return NTE_BUFFER_TOO_SMALL;
    case STATUS_NOT_SUPPORTED:           return NTE_NOT_SUPPORTED;
    case STATUS_INTERNAL_ERROR:          return NTE_INTERNAL_ERROR;
    case STATUS_AUTH_TAG_MISMATCH:       return NTE_DECRYPTION_FAILURE;
    case STATUS_INVALID_SIGNATURE:       return NTE_BAD_SIGNATURE;
    case STATUS_DLL_NOT_FOUND:           return NTE_PROV_DLL_NOT_FOUND;
    case STATUS_INVALID_IMAGE_FORMAT:
    case STATUS_ENTRYPOINT_NOT_FOUND:
    case STATUS_DLL_INIT_FAILED:
    case STATUS_UNSUCCESSFUL:            return NTE_FAIL;
    case STATUS_OBJECT_NAME_NOT_FOUND:
    case STATUS_NOT_FOUND:               return NTE_NOT_FOUND;
    case STATUS_ACCESS_DENIED:           return NTE_PERM;
    case STATUS_DATA_ERROR:              return NTE_BAD_DATA;
    default:
        FIXME("unhandled status %#lx\n", status);
        return NTE_FAIL;
    }
}

static const struct ksp_alg_info *find_alg_by_name(const WCHAR *name, BOOL include_extra)
{
    unsigned int i;
    if (!name) return NULL;
    for (i = 0; i < ARRAY_SIZE(ksp_algorithms); i++)
    {
        if (!include_extra && !ksp_algorithms[i].in_enum) continue;
        if (!wcscmp(ksp_algorithms[i].name, name)) return &ksp_algorithms[i];
    }
    return NULL;
}

static const struct ksp_alg_info *find_alg_by_id(enum ksp_alg_id id)
{
    unsigned int i;
    for (i = 0; i < ARRAY_SIZE(ksp_algorithms); i++)
        if (ksp_algorithms[i].id == id) return &ksp_algorithms[i];
    return NULL;
}

static struct provider *get_provider(NCRYPT_HANDLE h)
{
    struct provider *p = (struct provider *)h;
    if (!p || p->obj.magic != MAGIC_PROVIDER) return NULL;
    return p;
}

static struct key *get_key(NCRYPT_HANDLE h)
{
    struct key *k = (struct key *)h;
    if (!k || k->obj.magic != MAGIC_KEY) return NULL;
    return k;
}

static struct secret *get_secret(NCRYPT_HANDLE h)
{
    struct secret *s = (struct secret *)h;
    if (!s || s->obj.magic != MAGIC_SECRET) return NULL;
    return s;
}

static struct object *get_any_object(NCRYPT_HANDLE h)
{
    struct object *o = (struct object *)h;
    if (!o) return NULL;
    if (o->magic == MAGIC_PROVIDER || o->magic == MAGIC_KEY || o->magic == MAGIC_SECRET)
        return o;
    return NULL;
}

static void provider_addref(struct provider *p)
{
    if (p) InterlockedIncrement(&p->obj.refs);
}

static BOOL has_nul_wchar(const BYTE *buf, DWORD cb)
{
    const WCHAR *w = (const WCHAR *)buf;
    DWORD i, count;
    if (!buf || cb < sizeof(WCHAR)) return FALSE;
    count = cb / sizeof(WCHAR);
    for (i = 0; i < count; i++)
        if (!w[i]) return TRUE;
    return FALSE;
}

static void free_custom_props(struct custom_prop *props, DWORD count)
{
    DWORD i;
    for (i = 0; i < count; i++)
    {
        free(props[i].name);
        free(props[i].value);
    }
    free(props);
}

static struct custom_prop *find_custom_prop(struct object *obj, const WCHAR *name)
{
    DWORD i;
    for (i = 0; i < obj->num_custom_props; i++)
        if (!wcscmp(obj->custom_props[i].name, name))
            return &obj->custom_props[i];
    return NULL;
}

static SECURITY_STATUS set_custom_prop(struct object *obj, const WCHAR *name, const BYTE *val, DWORD size)
{
    struct custom_prop *p;
    DWORD i;

    if (!size)
    {
        for (i = 0; i < obj->num_custom_props; i++)
        {
            if (!wcscmp(obj->custom_props[i].name, name))
            {
                free(obj->custom_props[i].name);
                free(obj->custom_props[i].value);
                if (i + 1 < obj->num_custom_props)
                    memmove(&obj->custom_props[i], &obj->custom_props[i + 1],
                            (obj->num_custom_props - i - 1) * sizeof(*obj->custom_props));
                obj->num_custom_props--;
                return ERROR_SUCCESS;
            }
        }
        return ERROR_SUCCESS;
    }

    if ((p = find_custom_prop(obj, name)))
    {
        BYTE *copy = malloc(size);
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, val, size);
        free(p->value);
        p->value = copy;
        p->size = size;
        return ERROR_SUCCESS;
    }

    if (obj->num_custom_props == MAXDWORD ||
        (SIZE_T)(obj->num_custom_props + 1) > (~(SIZE_T)0) / sizeof(*p))
        return NTE_NO_MEMORY;
    p = realloc(obj->custom_props, (SIZE_T)(obj->num_custom_props + 1) * sizeof(*p));
    if (!p) return NTE_NO_MEMORY;
    obj->custom_props = p;
    p = &obj->custom_props[obj->num_custom_props];
    p->name = wcsdup(name);
    p->value = malloc(size);
    if (!p->name || !p->value)
    {
        free(p->name);
        free(p->value);
        return NTE_NO_MEMORY;
    }
    memcpy(p->value, val, size);
    p->size = size;
    obj->num_custom_props++;
    return ERROR_SUCCESS;
}

static SECURITY_STATUS copy_custom_props(const struct custom_prop *src, DWORD count,
                                         struct custom_prop **dst_out, DWORD *dst_count)
{
    struct custom_prop *dst;
    DWORD i;
    *dst_out = NULL;
    *dst_count = 0;
    if (!count) return ERROR_SUCCESS;
    dst = calloc(count, sizeof(*dst));
    if (!dst) return NTE_NO_MEMORY;
    for (i = 0; i < count; i++)
    {
        dst[i].name = wcsdup(src[i].name);
        dst[i].value = malloc(src[i].size);
        if (!dst[i].name || !dst[i].value)
        {
            free_custom_props(dst, i + 1);
            return NTE_NO_MEMORY;
        }
        memcpy(dst[i].value, src[i].value, src[i].size);
        dst[i].size = src[i].size;
    }
    *dst_out = dst;
    *dst_count = count;
    return ERROR_SUCCESS;
}

static void free_persisted_entry(struct persisted_key_entry *e)
{
    free(e->name);
    free(e->unique_name);
    free(e->ecc_curve_name);
    if (e->sym_secret) SecureZeroMemory(e->sym_secret, e->sym_secret_size);
    free(e->sym_secret);
    if (e->kdf_secret) SecureZeroMemory(e->kdf_secret, e->kdf_secret_size);
    free(e->kdf_secret);
    free(e->export_blob_type);
    if (e->export_blob) SecureZeroMemory(e->export_blob, e->export_blob_size);
    free(e->export_blob);
    free_custom_props(e->custom_props, e->num_custom_props);
}

static struct persisted_key_entry *find_persisted_entry_locked(const WCHAR *name, BOOL is_machine)
{
    DWORD i;
    for (i = 0; i < persisted_key_count; i++)
    {
        if (persisted_keys[i].is_machine == is_machine && !wcsicmp(persisted_keys[i].name, name))
            return &persisted_keys[i];
    }
    return NULL;
}

static WCHAR *make_unique_name(const WCHAR *name)
{
    ULONG hash = 2166136261u;
    const WCHAR *p;
    WCHAR *out;
    for (p = name; *p; p++)
    {
        hash ^= (ULONG)*p;
        hash *= 16777619u;
    }
    out = malloc((wcslen(name) + 32) * sizeof(WCHAR));
    if (!out) return NULL;
    swprintf(out, wcslen(name) + 32, L"%08lx_%ls", hash, name);
    return out;
}

static SECURITY_STATUS save_persisted_key(struct key *key)
{
    struct persisted_key_entry entry, *existing;
    SECURITY_STATUS st;
    NTSTATUS status;
    ULONG size = 0;

    if (!key->is_persisted || !key->name) return ERROR_SUCCESS;

    memset(&entry, 0, sizeof(entry));
    entry.name = wcsdup(key->name);
    entry.unique_name = wcsdup(key->unique_name ? key->unique_name : key->name);
    if (key->ecc_curve_name)
    {
        entry.ecc_curve_name = wcsdup(key->ecc_curve_name);
        if (!entry.ecc_curve_name)
        {
            free_persisted_entry(&entry);
            return NTE_NO_MEMORY;
        }
    }
    entry.is_machine = key->is_machine;
    entry.alg = key->alg;
    entry.legacy_keyspec = key->legacy_keyspec;
    entry.bitlen = key->bitlen;
    entry.export_policy = key->export_policy;
    entry.key_usage = key->key_usage;
    entry.last_modified = key->last_modified;
    wcscpy(entry.chain_mode, key->chain_mode);

    if (!entry.name || !entry.unique_name)
    {
        free_persisted_entry(&entry);
        return NTE_NO_MEMORY;
    }

    if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE && key->sym_secret)
    {
        entry.sym_secret = malloc(key->sym_secret_size ? key->sym_secret_size : 1);
        if (!entry.sym_secret) { free_persisted_entry(&entry); return NTE_NO_MEMORY; }
        if (key->sym_secret_size) memcpy(entry.sym_secret, key->sym_secret, key->sym_secret_size);
        entry.sym_secret_size = key->sym_secret_size;
    }
    else if (key->alg->dwClass == BCRYPT_KEY_DERIVATION_INTERFACE && key->kdf_secret)
    {
        entry.kdf_secret = malloc(key->kdf_secret_size ? key->kdf_secret_size : 1);
        if (!entry.kdf_secret) { free_persisted_entry(&entry); return NTE_NO_MEMORY; }
        if (key->kdf_secret_size) memcpy(entry.kdf_secret, key->kdf_secret, key->kdf_secret_size);
        entry.kdf_secret_size = key->kdf_secret_size;
    }
    else if (key->bcrypt_key)
    {
        const WCHAR *btype = BCRYPT_PRIVATE_KEY_BLOB;
        if (key->alg->id == KSP_ALG_RSA) btype = BCRYPT_RSAFULLPRIVATE_BLOB;
        else if (key->alg->id == KSP_ALG_DH) btype = BCRYPT_DH_PRIVATE_BLOB;
        else if (key->alg->id == KSP_ALG_DSA) btype = BCRYPT_DSA_PRIVATE_BLOB;
        else if (key->alg->dwClass == BCRYPT_SECRET_AGREEMENT_INTERFACE ||
                 key->alg->dwClass == BCRYPT_SIGNATURE_INTERFACE)
            btype = BCRYPT_ECCPRIVATE_BLOB;

        status = BCryptExportKey(key->bcrypt_key, NULL, btype, NULL, 0, &size, 0);
        if (status != STATUS_SUCCESS && key->alg->id == KSP_ALG_RSA)
        {
            btype = BCRYPT_RSAPUBLIC_BLOB;
            status = BCryptExportKey(key->bcrypt_key, NULL, btype, NULL, 0, &size, 0);
        }
        else if (status != STATUS_SUCCESS && (key->alg->dwClass == BCRYPT_SECRET_AGREEMENT_INTERFACE ||
                                              key->alg->dwClass == BCRYPT_SIGNATURE_INTERFACE))
        {
            btype = BCRYPT_ECCPUBLIC_BLOB;
            status = BCryptExportKey(key->bcrypt_key, NULL, btype, NULL, 0, &size, 0);
        }
        if (status == STATUS_SUCCESS && size)
        {
            entry.export_blob_type = wcsdup(btype);
            entry.export_blob = malloc(size);
            if (!entry.export_blob_type || !entry.export_blob)
            {
                free_persisted_entry(&entry);
                return NTE_NO_MEMORY;
            }
            status = BCryptExportKey(key->bcrypt_key, NULL, btype, entry.export_blob, size, &size, 0);
            if (status != STATUS_SUCCESS)
            {
                free_persisted_entry(&entry);
                return ncrypt_map_ntstatus(status);
            }
            entry.export_blob_size = size;
        }
    }

    st = copy_custom_props(key->obj.custom_props, key->obj.num_custom_props,
                           &entry.custom_props, &entry.num_custom_props);
    if (st != ERROR_SUCCESS)
    {
        free_persisted_entry(&entry);
        return st;
    }

    EnterCriticalSection(&store_cs);
    existing = find_persisted_entry_locked(key->name, key->is_machine);
    if (existing)
    {
        free_persisted_entry(existing);
        *existing = entry;
    }
    else
    {
        if (persisted_key_count == persisted_key_cap)
        {
            DWORD new_cap;
            struct persisted_key_entry *tmp;
            if (persisted_key_cap > MAXDWORD / 2)
            {
                LeaveCriticalSection(&store_cs);
                free_persisted_entry(&entry);
                return NTE_NO_MEMORY;
            }
            new_cap = persisted_key_cap ? persisted_key_cap * 2 : 16;
            if ((SIZE_T)new_cap > (~(SIZE_T)0) / sizeof(*tmp))
            {
                LeaveCriticalSection(&store_cs);
                free_persisted_entry(&entry);
                return NTE_NO_MEMORY;
            }
            tmp = realloc(persisted_keys, (SIZE_T)new_cap * sizeof(*tmp));
            if (!tmp)
            {
                LeaveCriticalSection(&store_cs);
                free_persisted_entry(&entry);
                return NTE_NO_MEMORY;
            }
            persisted_keys = tmp;
            persisted_key_cap = new_cap;
        }
        persisted_keys[persisted_key_count++] = entry;
    }
    LeaveCriticalSection(&store_cs);
    return ERROR_SUCCESS;
}

static void remove_persisted_key(const WCHAR *name, BOOL is_machine)
{
    DWORD i;
    if (!name) return;
    EnterCriticalSection(&store_cs);
    for (i = 0; i < persisted_key_count; i++)
    {
        if (persisted_keys[i].is_machine == is_machine && !wcsicmp(persisted_keys[i].name, name))
        {
            free_persisted_entry(&persisted_keys[i]);
            if (i + 1 < persisted_key_count)
                memmove(&persisted_keys[i], &persisted_keys[i + 1],
                        (persisted_key_count - i - 1) * sizeof(*persisted_keys));
            persisted_key_count--;
            break;
        }
    }
    LeaveCriticalSection(&store_cs);
}

static struct key *allocate_key_object(const struct ksp_alg_info *alg, struct provider *prov, BOOL is_machine)
{
    struct key *key = calloc(1, sizeof(*key));
    if (!key) return NULL;
    key->obj.magic = MAGIC_KEY;
    key->obj.refs = 1;
    key->alg = alg;
    key->provider = prov;
    provider_addref(prov);
    key->is_machine = is_machine;
    key->legacy_keyspec = alg->default_legacy_spec;
    key->bitlen = alg->lengths.dwDefaultLength;
    key->export_policy = 0;
    key->key_usage = NCRYPT_ALLOW_ALL_USAGES;
    if (alg->dwClass == BCRYPT_CIPHER_INTERFACE)
        wcscpy(key->chain_mode, BCRYPT_CHAIN_MODE_CBC);
    return key;
}

static void free_provider_object(struct provider *p)
{
    if (InterlockedDecrement(&p->obj.refs) > 0) return;
    p->obj.magic = 0;
    free(p->name);
    free(p->use_context);
    free(p->alt_storage_loc);
    free_custom_props(p->obj.custom_props, p->obj.num_custom_props);
    free(p);
}

static void free_key_object(struct key *k)
{
    k->obj.magic = 0;
    if (k->bcrypt_key) BCryptDestroyKey(k->bcrypt_key);
    if (k->provider) free_provider_object(k->provider);
    free(k->name);
    free(k->unique_name);
    free(k->ui_policy);
    free(k->use_context);
    free(k->cert_blob);
    free(k->ecc_curve_name);
    free(k->sec_descr);
    free(k->dh_params);
    if (k->kdf_secret) SecureZeroMemory(k->kdf_secret, k->kdf_secret_size);
    free(k->kdf_secret);
    if (k->sym_secret) SecureZeroMemory(k->sym_secret, k->sym_secret_size);
    free(k->sym_secret);
    free_custom_props(k->obj.custom_props, k->obj.num_custom_props);
    free(k);
}

static SECURITY_STATUS copy_prop_out(const void *src, DWORD src_size, BYTE *output, DWORD outsize, DWORD *result)
{
    *result = src_size;
    if (!output) return ERROR_SUCCESS;
    if (outsize < src_size) return NTE_BUFFER_TOO_SMALL;
    if (src_size) memcpy(output, src, src_size);
    return ERROR_SUCCESS;
}

static SECURITY_STATUS copy_wstr_out(const WCHAR *str, BYTE *output, DWORD outsize, DWORD *result)
{
    return copy_prop_out(str, (wcslen(str) + 1) * sizeof(WCHAR), output, outsize, result);
}

static SECURITY_STATUS copy_dword_out(DWORD val, BYTE *output, DWORD outsize, DWORD *result)
{
    return copy_prop_out(&val, sizeof(val), output, outsize, result);
}

static BOOL is_valid_bitlen(const NCRYPT_SUPPORTED_LENGTHS *l, DWORD val)
{
    if (l->dwMinLength == 0 && l->dwMaxLength == 0) return TRUE;
    if (val < l->dwMinLength || val > l->dwMaxLength) return FALSE;
    if (l->dwIncrement == 0) return val == l->dwMinLength;
    return ((val - l->dwMinLength) % l->dwIncrement) == 0;
}

SECURITY_STATUS WINAPI NCryptOpenStorageProvider(NCRYPT_PROV_HANDLE *handle, const WCHAR *name, DWORD flags)
{
    struct provider *provider;

    TRACE("(%p, %s, %#lx)\n", handle, wine_dbgstr_w(name), flags);

    if (!handle) return NTE_INVALID_PARAMETER;
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (name && *name && wcscmp(name, MS_KEY_STORAGE_PROVIDER))
    {
        FIXME("unsupported provider %s\n", wine_dbgstr_w(name));
        return NTE_PROV_DLL_NOT_FOUND;
    }

    if (!(provider = calloc(1, sizeof(*provider)))) return NTE_NO_MEMORY;
    provider->obj.magic = MAGIC_PROVIDER;
    provider->obj.refs = 1;
    provider->name = wcsdup(MS_KEY_STORAGE_PROVIDER);
    if (!provider->name)
    {
        free(provider);
        return NTE_NO_MEMORY;
    }

    *handle = (NCRYPT_PROV_HANDLE)provider;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptEnumStorageProviders(DWORD *provider_count, NCryptProviderName **provider_list,
                                                  DWORD flags)
{
    CRYPT_PROVIDER_REFS *refs = NULL;
    ULONG cb = 0, i, count;
    SIZE_T total_size;
    NCryptProviderName *out;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %#lx)\n", provider_count, provider_list, flags);

    if (!provider_count || !provider_list) return NTE_INVALID_PARAMETER;
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;

    status = BCryptResolveProviders(NULL, NCRYPT_KEY_STORAGE_INTERFACE, L"KEY_STORAGE", NULL,
                                    CRYPT_UM, CRYPT_ALL_PROVIDERS, &cb, &refs);
    if (status != STATUS_SUCCESS || !refs || !refs->cProviders)
    {
        if (refs) BCryptFreeBuffer(refs);
        /* Fallback to built-in Software KSP */
        total_size = sizeof(NCryptProviderName) + sizeof(MS_KEY_STORAGE_PROVIDER);
        out = calloc(1, total_size);
        if (!out) return NTE_NO_MEMORY;
        cursor = (BYTE *)(out + 1);
        memcpy(cursor, MS_KEY_STORAGE_PROVIDER, sizeof(MS_KEY_STORAGE_PROVIDER));
        out[0].pszName = (LPWSTR)cursor;
        out[0].pszComment = NULL;
        *provider_count = 1;
        *provider_list = out;
        return ERROR_SUCCESS;
    }

    count = refs->cProviders;
    total_size = count * sizeof(NCryptProviderName);
    for (i = 0; i < count; i++)
        total_size += (wcslen(refs->rgpProviders[i]->pszProvider) + 1) * sizeof(WCHAR);

    out = calloc(1, total_size);
    if (!out)
    {
        BCryptFreeBuffer(refs);
        return NTE_NO_MEMORY;
    }

    cursor = (BYTE *)(out + count);
    for (i = 0; i < count; i++)
    {
        SIZE_T len = (wcslen(refs->rgpProviders[i]->pszProvider) + 1) * sizeof(WCHAR);
        memcpy(cursor, refs->rgpProviders[i]->pszProvider, len);
        out[i].pszName = (LPWSTR)cursor;
        out[i].pszComment = NULL;
        cursor += len;
    }

    BCryptFreeBuffer(refs);
    *provider_count = count;
    *provider_list = out;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptEnumAlgorithms(NCRYPT_PROV_HANDLE hProvider, DWORD alg_ops,
                                            DWORD *alg_count, NCryptAlgorithmName **alg_list, DWORD flags)
{
    struct provider *prov = get_provider(hProvider);
    DWORD count = 0, i, idx = 0;
    SIZE_T total_size;
    NCryptAlgorithmName *out;
    BYTE *cursor;

    TRACE("(%#Ix, %#lx, %p, %p, %#lx)\n", hProvider, alg_ops, alg_count, alg_list, flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (!alg_count || !alg_list) return NTE_INVALID_PARAMETER;
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;

    for (i = 0; i < ARRAY_SIZE(ksp_algorithms); i++)
    {
        if (!ksp_algorithms[i].in_enum) continue;
        if (!alg_ops || (ksp_algorithms[i].filter_ops & alg_ops))
            count++;
    }

    if (alg_ops && !count) return NTE_NOT_SUPPORTED;

    total_size = count * sizeof(NCryptAlgorithmName);
    for (i = 0; i < ARRAY_SIZE(ksp_algorithms); i++)
    {
        if (!ksp_algorithms[i].in_enum) continue;
        if (!alg_ops || (ksp_algorithms[i].filter_ops & alg_ops))
            total_size += (wcslen(ksp_algorithms[i].name) + 1) * sizeof(WCHAR);
    }

    out = calloc(1, total_size);
    if (!out) return NTE_NO_MEMORY;

    cursor = (BYTE *)(out + count);
    for (i = 0; i < ARRAY_SIZE(ksp_algorithms); i++)
    {
        SIZE_T len;
        if (!ksp_algorithms[i].in_enum) continue;
        if (alg_ops && !(ksp_algorithms[i].filter_ops & alg_ops)) continue;

        len = (wcslen(ksp_algorithms[i].name) + 1) * sizeof(WCHAR);
        memcpy(cursor, ksp_algorithms[i].name, len);
        out[idx].pszName = (LPWSTR)cursor;
        out[idx].dwClass = ksp_algorithms[i].dwClass;
        out[idx].dwAlgOperations = ksp_algorithms[i].reported_ops;
        out[idx].dwFlags = 0;
        cursor += len;
        idx++;
    }

    *alg_count = count;
    *alg_list = out;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptIsAlgSupported(NCRYPT_PROV_HANDLE hProvider, const WCHAR *algid, DWORD flags)
{
    struct provider *prov = get_provider(hProvider);

    TRACE("(%#Ix, %s, %#lx)\n", hProvider, wine_dbgstr_w(algid), flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (!algid) return HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER);
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (!*algid) return NTE_NOT_SUPPORTED;

    if (find_alg_by_name(algid, FALSE)) return ERROR_SUCCESS;
    return NTE_NOT_SUPPORTED;
}

BOOL WINAPI NCryptIsKeyHandle(NCRYPT_KEY_HANDLE hKey)
{
    return get_key(hKey) != NULL;
}

SECURITY_STATUS WINAPI NCryptFreeBuffer(PVOID buf)
{
    TRACE("(%p)\n", buf);
    free(buf);
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptFreeObject(NCRYPT_HANDLE handle)
{
    struct object *obj = get_any_object(handle);

    TRACE("(%#Ix)\n", handle);

    if (!obj) return NTE_INVALID_HANDLE;

    switch (obj->magic)
    {
    case MAGIC_KEY:
        free_key_object((struct key *)obj);
        return ERROR_SUCCESS;

    case MAGIC_PROVIDER:
        free_provider_object((struct provider *)obj);
        return ERROR_SUCCESS;

    case MAGIC_SECRET:
    {
        struct secret *s = (struct secret *)obj;
        s->obj.magic = 0;
        if (s->bcrypt_secret) BCryptDestroySecret(s->bcrypt_secret);
        if (s->provider) free_provider_object(s->provider);
        free_custom_props(s->obj.custom_props, s->obj.num_custom_props);
        free(s);
        return ERROR_SUCCESS;
    }

    default:
        return NTE_INVALID_HANDLE;
    }
}

SECURITY_STATUS WINAPI NCryptCreatePersistedKey(NCRYPT_PROV_HANDLE hProvider, NCRYPT_KEY_HANDLE *handle,
                                                const WCHAR *algid, const WCHAR *name, DWORD keyspec, DWORD flags)
{
    static const DWORD allowed_flags = NCRYPT_MACHINE_KEY_FLAG | NCRYPT_SILENT_FLAG |
                                       NCRYPT_OVERWRITE_KEY_FLAG | 0x74000;
    struct provider *prov = get_provider(hProvider);
    const struct ksp_alg_info *alg;
    struct key *key;
    BOOL is_machine;

    TRACE("(%#Ix, %p, %s, %s, %#lx, %#lx)\n", hProvider, handle, wine_dbgstr_w(algid), wine_dbgstr_w(name),
          keyspec, flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (!algid) return HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER);
    if (!handle || !*algid) return NTE_INVALID_PARAMETER;
    if (flags & ~allowed_flags) return NTE_BAD_FLAGS;

    is_machine = !!(flags & NCRYPT_MACHINE_KEY_FLAG);

    if (name && *name)
    {
        if (!wcsncmp(name, L"\\\\~\\", 4) || wcslen(name) > 260)
            return NTE_INVALID_PARAMETER;

        if (!(flags & NCRYPT_OVERWRITE_KEY_FLAG))
        {
            BOOL exists;
            EnterCriticalSection(&store_cs);
            exists = find_persisted_entry_locked(name, is_machine) != NULL;
            LeaveCriticalSection(&store_cs);
            if (exists) return NTE_EXISTS;
        }
    }

    if (!(alg = find_alg_by_name(algid, TRUE)))
        return NTE_NOT_SUPPORTED;

    if (keyspec != 0)
    {
        if (keyspec != AT_KEYEXCHANGE && keyspec != AT_SIGNATURE)
            return NTE_INVALID_PARAMETER;
        if (alg->id == KSP_ALG_DSA && keyspec != AT_SIGNATURE)
            return NTE_INVALID_PARAMETER;
    }

    if (!(key = allocate_key_object(alg, prov, is_machine)))
        return NTE_NO_MEMORY;

    if (keyspec) key->legacy_keyspec = keyspec;

    if (name && *name)
    {
        key->is_persisted = TRUE;
        key->name = wcsdup(name);
        key->unique_name = make_unique_name(name);
        if (!key->name || !key->unique_name)
        {
            free_key_object(key);
            return NTE_NO_MEMORY;
        }
    }

    *handle = (NCRYPT_KEY_HANDLE)key;
    return ERROR_SUCCESS;
}

static const WCHAR *resolve_bcrypt_alg_name(const struct key *key)
{
    if (key->alg->id == KSP_ALG_ECDH)
    {
        if (key->ecc_curve_name)
        {
            if (!wcsicmp(key->ecc_curve_name, L"nistP384") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP384R1))
                return BCRYPT_ECDH_P384_ALGORITHM;
            if (!wcsicmp(key->ecc_curve_name, L"nistP521") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP521R1))
                return BCRYPT_ECDH_P521_ALGORITHM;
        }
        return BCRYPT_ECDH_P256_ALGORITHM;
    }
    if (key->alg->id == KSP_ALG_ECDSA)
    {
        if (key->ecc_curve_name)
        {
            if (!wcsicmp(key->ecc_curve_name, L"nistP384") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP384R1))
                return BCRYPT_ECDSA_P384_ALGORITHM;
            if (!wcsicmp(key->ecc_curve_name, L"nistP521") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP521R1))
                return BCRYPT_ECDSA_P521_ALGORITHM;
        }
        return BCRYPT_ECDSA_P256_ALGORITHM;
    }
    return key->alg->name;
}

SECURITY_STATUS WINAPI NCryptFinalizeKey(NCRYPT_KEY_HANDLE handle, DWORD flags)
{
    static const DWORD allowed_flags = NCRYPT_SILENT_FLAG | NCRYPT_WRITE_KEY_TO_LEGACY_STORE_FLAG | 0x00000008;
    struct key *key = get_key(handle);
    BCRYPT_ALG_HANDLE balg = NULL;
    const WCHAR *alg_name;
    NTSTATUS status;

    TRACE("(%#Ix, %#lx)\n", handle, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (key->is_finalized) return NTE_INVALID_HANDLE;
    if (flags & ~allowed_flags) return NTE_BAD_FLAGS;

    alg_name = resolve_bcrypt_alg_name(key);
    status = BCryptOpenAlgorithmProvider(&balg, alg_name, NULL, 0);
    if (status != STATUS_SUCCESS) return ncrypt_map_ntstatus(status);

    if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE)
    {
        DWORD key_bytes = key->bitlen / 8;
        if (!key_bytes) key_bytes = 16;

        if (key->chain_mode[0])
        {
            status = BCryptSetProperty(balg, BCRYPT_CHAINING_MODE, (UCHAR *)key->chain_mode,
                                       (wcslen(key->chain_mode) + 1) * sizeof(WCHAR), 0);
            if (status != STATUS_SUCCESS)
            {
                BCryptCloseAlgorithmProvider(balg, 0);
                return ncrypt_map_ntstatus(status);
            }
        }

        if (!key->sym_secret)
        {
            key->sym_secret = malloc(key_bytes);
            if (!key->sym_secret)
            {
                BCryptCloseAlgorithmProvider(balg, 0);
                return NTE_NO_MEMORY;
            }
            key->sym_secret_size = key_bytes;
            status = BCryptGenRandom(NULL, key->sym_secret, key_bytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            if (status != STATUS_SUCCESS)
            {
                SecureZeroMemory(key->sym_secret, key->sym_secret_size);
                free(key->sym_secret);
                key->sym_secret = NULL;
                key->sym_secret_size = 0;
                BCryptCloseAlgorithmProvider(balg, 0);
                return ncrypt_map_ntstatus(status);
            }
        }

        status = BCryptGenerateSymmetricKey(balg, &key->bcrypt_key, NULL, 0,
                                            key->sym_secret, key->sym_secret_size, 0);
        if (status == STATUS_SUCCESS && key->iv_len)
            BCryptSetProperty(key->bcrypt_key, BCRYPT_INITIALIZATION_VECTOR, key->iv, key->iv_len, 0);
    }
    else if (key->alg->dwClass == BCRYPT_KEY_DERIVATION_INTERFACE)
    {
        if (!key->kdf_secret)
        {
            key->kdf_secret = malloc(32);
            if (!key->kdf_secret)
            {
                BCryptCloseAlgorithmProvider(balg, 0);
                return NTE_NO_MEMORY;
            }
            key->kdf_secret_size = 32;
            status = BCryptGenRandom(NULL, key->kdf_secret, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            if (status != STATUS_SUCCESS)
            {
                SecureZeroMemory(key->kdf_secret, key->kdf_secret_size);
                free(key->kdf_secret);
                key->kdf_secret = NULL;
                key->kdf_secret_size = 0;
                BCryptCloseAlgorithmProvider(balg, 0);
                return ncrypt_map_ntstatus(status);
            }
        }
        status = BCryptGenerateSymmetricKey(balg, &key->bcrypt_key, NULL, 0,
                                            key->kdf_secret, key->kdf_secret_size, 0);
    }
    else
    {
        DWORD bitlen = key->bitlen ? key->bitlen : key->alg->lengths.dwDefaultLength;
        if (key->alg->id == KSP_ALG_ECDH || key->alg->id == KSP_ALG_ECDSA)
        {
            if (key->ecc_curve_name)
            {
                if (!wcsicmp(key->ecc_curve_name, L"nistP384") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP384R1))
                    bitlen = 384;
                else if (!wcsicmp(key->ecc_curve_name, L"nistP521") || !wcsicmp(key->ecc_curve_name, BCRYPT_ECC_CURVE_SECP521R1))
                    bitlen = 521;
                else
                    bitlen = 256;
            }
            else if (!bitlen)
            {
                bitlen = 256;
            }
        }
        key->bitlen = bitlen;

        status = BCryptGenerateKeyPair(balg, &key->bcrypt_key, bitlen, 0);
        if (status == STATUS_SUCCESS && key->alg->id == KSP_ALG_DH && key->dh_params)
            status = BCryptSetProperty(key->bcrypt_key, BCRYPT_DH_PARAMETERS,
                                       key->dh_params, key->dh_params_size, 0);
        if (status == STATUS_SUCCESS)
            status = BCryptFinalizeKeyPair(key->bcrypt_key, 0);
    }

    BCryptCloseAlgorithmProvider(balg, 0);

    if (status != STATUS_SUCCESS)
    {
        if (key->bcrypt_key)
        {
            BCryptDestroyKey(key->bcrypt_key);
            key->bcrypt_key = NULL;
        }
        return ncrypt_map_ntstatus(status);
    }

    if (key->is_persisted)
    {
        SECURITY_STATUS save_st;
        GetSystemTimeAsFileTime(&key->last_modified);
        key->has_modified = TRUE;
        save_st = save_persisted_key(key);
        if (save_st != ERROR_SUCCESS)
        {
            if (key->bcrypt_key)
            {
                BCryptDestroyKey(key->bcrypt_key);
                key->bcrypt_key = NULL;
            }
            return save_st;
        }
    }

    key->is_finalized = TRUE;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptOpenKey(NCRYPT_PROV_HANDLE hProvider, NCRYPT_KEY_HANDLE *phKey,
                                     const WCHAR *name, DWORD keyspec, DWORD flags)
{
    struct provider *prov = get_provider(hProvider);
    struct persisted_key_entry *entry;
    struct key *key = NULL;
    BCRYPT_ALG_HANDLE balg = NULL;
    NTSTATUS status = STATUS_SUCCESS;
    BOOL is_machine;

    TRACE("(%#Ix, %p, %s, %#lx, %#lx)\n", hProvider, phKey, wine_dbgstr_w(name), keyspec, flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (!phKey || !name || !*name) return NTE_INVALID_PARAMETER;
    if (flags & ~(NCRYPT_MACHINE_KEY_FLAG | NCRYPT_SILENT_FLAG)) return NTE_BAD_FLAGS;

    is_machine = !!(flags & NCRYPT_MACHINE_KEY_FLAG);

    EnterCriticalSection(&store_cs);
    entry = find_persisted_entry_locked(name, is_machine);
    if (!entry)
    {
        LeaveCriticalSection(&store_cs);
        return NTE_BAD_KEYSET;
    }

    key = allocate_key_object(entry->alg, prov, is_machine);
    if (!key)
    {
        LeaveCriticalSection(&store_cs);
        return NTE_NO_MEMORY;
    }

    key->is_persisted = TRUE;
    key->name = wcsdup(entry->name);
    key->unique_name = wcsdup(entry->unique_name);
    if (entry->ecc_curve_name)
        key->ecc_curve_name = wcsdup(entry->ecc_curve_name);
    if (!key->name || !key->unique_name || (entry->ecc_curve_name && !key->ecc_curve_name))
    {
        LeaveCriticalSection(&store_cs);
        free_key_object(key);
        return NTE_NO_MEMORY;
    }
    key->legacy_keyspec = entry->legacy_keyspec;
    key->bitlen = entry->bitlen;
    key->export_policy = entry->export_policy;
    key->key_usage = entry->key_usage;
    key->last_modified = entry->last_modified;
    key->has_modified = TRUE;
    wcscpy(key->chain_mode, entry->chain_mode);
    {
        SECURITY_STATUS prop_st = copy_custom_props(entry->custom_props, entry->num_custom_props,
                                                    &key->obj.custom_props, &key->obj.num_custom_props);
        if (prop_st != ERROR_SUCCESS)
        {
            LeaveCriticalSection(&store_cs);
            free_key_object(key);
            return prop_st;
        }
    }

    if (entry->alg->dwClass == BCRYPT_CIPHER_INTERFACE && entry->sym_secret)
    {
        key->sym_secret = malloc(entry->sym_secret_size ? entry->sym_secret_size : 1);
        if (!key->sym_secret)
        {
            LeaveCriticalSection(&store_cs);
            free_key_object(key);
            return NTE_NO_MEMORY;
        }
        if (entry->sym_secret_size)
            memcpy(key->sym_secret, entry->sym_secret, entry->sym_secret_size);
        key->sym_secret_size = entry->sym_secret_size;
        status = BCryptOpenAlgorithmProvider(&balg, entry->alg->name, NULL, 0);
        if (status == STATUS_SUCCESS && key->chain_mode[0])
            status = BCryptSetProperty(balg, BCRYPT_CHAINING_MODE, (UCHAR *)key->chain_mode,
                                       (wcslen(key->chain_mode) + 1) * sizeof(WCHAR), 0);
        if (status == STATUS_SUCCESS)
            status = BCryptGenerateSymmetricKey(balg, &key->bcrypt_key, NULL, 0,
                                                key->sym_secret, key->sym_secret_size, 0);
        if (balg) BCryptCloseAlgorithmProvider(balg, 0);
    }
    else if (entry->alg->dwClass == BCRYPT_KEY_DERIVATION_INTERFACE && entry->kdf_secret)
    {
        key->kdf_secret = malloc(entry->kdf_secret_size ? entry->kdf_secret_size : 1);
        if (!key->kdf_secret)
        {
            LeaveCriticalSection(&store_cs);
            free_key_object(key);
            return NTE_NO_MEMORY;
        }
        if (entry->kdf_secret_size)
            memcpy(key->kdf_secret, entry->kdf_secret, entry->kdf_secret_size);
        key->kdf_secret_size = entry->kdf_secret_size;
        status = BCryptOpenAlgorithmProvider(&balg, entry->alg->name, NULL, 0);
        if (status == STATUS_SUCCESS)
            status = BCryptGenerateSymmetricKey(balg, &key->bcrypt_key, NULL, 0,
                                                key->kdf_secret, key->kdf_secret_size, 0);
        if (balg) BCryptCloseAlgorithmProvider(balg, 0);
    }
    else if (entry->export_blob && entry->export_blob_type)
    {
        status = BCryptOpenAlgorithmProvider(&balg, resolve_bcrypt_alg_name(key), NULL, 0);
        if (status == STATUS_SUCCESS)
            status = BCryptImportKeyPair(balg, NULL, entry->export_blob_type, &key->bcrypt_key,
                                         entry->export_blob, entry->export_blob_size, 0);
        if (balg) BCryptCloseAlgorithmProvider(balg, 0);
    }

    LeaveCriticalSection(&store_cs);

    if (status != STATUS_SUCCESS)
    {
        free_key_object(key);
        return ncrypt_map_ntstatus(status);
    }

    key->is_finalized = TRUE;
    *phKey = (NCRYPT_KEY_HANDLE)key;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptDeleteKey(NCRYPT_KEY_HANDLE hKey, DWORD flags)
{
    struct key *key = get_key(hKey);

    TRACE("(%#Ix, %#lx)\n", hKey, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;

    if (key->is_persisted && key->name)
        remove_persisted_key(key->name, key->is_machine);

    free_key_object(key);
    return ERROR_SUCCESS;
}

struct enum_keys_state
{
    DWORD index;
};

SECURITY_STATUS WINAPI NCryptEnumKeys(NCRYPT_PROV_HANDLE hProvider, const WCHAR *scope,
                                      NCryptKeyName **key_name, PVOID *enum_state, DWORD flags)
{
    struct provider *prov = get_provider(hProvider);
    struct enum_keys_state *st;
    BOOL is_machine;
    DWORD i;

    TRACE("(%#Ix, %s, %p, %p, %#lx)\n", hProvider, wine_dbgstr_w(scope), key_name, enum_state, flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (!key_name || !enum_state) return NTE_INVALID_PARAMETER;
    if (flags & ~(NCRYPT_MACHINE_KEY_FLAG | NCRYPT_SILENT_FLAG)) return NTE_BAD_FLAGS;

    is_machine = !!(flags & NCRYPT_MACHINE_KEY_FLAG);

    if (!*enum_state)
    {
        st = calloc(1, sizeof(*st));
        if (!st) return NTE_NO_MEMORY;
        *enum_state = st;
    }
    else
    {
        st = (struct enum_keys_state *)*enum_state;
    }

    EnterCriticalSection(&store_cs);
    for (i = st->index; i < persisted_key_count; i++)
    {
        if (persisted_keys[i].is_machine == is_machine)
        {
            SIZE_T name_len = (wcslen(persisted_keys[i].name) + 1) * sizeof(WCHAR);
            SIZE_T alg_len = (wcslen(persisted_keys[i].alg->name) + 1) * sizeof(WCHAR);
            NCryptKeyName *out = calloc(1, sizeof(*out) + name_len + alg_len);
            if (!out)
            {
                LeaveCriticalSection(&store_cs);
                return NTE_NO_MEMORY;
            }
            out->pszName = (LPWSTR)(out + 1);
            memcpy(out->pszName, persisted_keys[i].name, name_len);
            out->pszAlgid = (LPWSTR)((BYTE *)out->pszName + name_len);
            memcpy(out->pszAlgid, persisted_keys[i].alg->name, alg_len);
            out->dwLegacyKeySpec = persisted_keys[i].legacy_keyspec;
            out->dwFlags = is_machine ? NCRYPT_MACHINE_KEY_FLAG : 0;
            st->index = i + 1;
            LeaveCriticalSection(&store_cs);
            *key_name = out;
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&store_cs);
    return NTE_NO_MORE_ITEMS;
}

static SECURITY_STATUS get_provider_property(struct provider *prov, const WCHAR *name, BYTE *output,
                                             DWORD outsize, DWORD *result, DWORD flags)
{
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;

    if (!wcscmp(name, NCRYPT_IMPL_TYPE_PROPERTY))
        return copy_dword_out(NCRYPT_IMPL_SOFTWARE_FLAG | NCRYPT_IMPL_VIRTUAL_ISOLATION_FLAG, output, outsize, result);
    if (!wcscmp(name, NCRYPT_MAX_NAME_LENGTH_PROPERTY))
        return copy_dword_out(MAX_PATH, output, outsize, result);
    if (!wcscmp(name, NCRYPT_NAME_PROPERTY))
        return copy_wstr_out(prov->name, output, outsize, result);
    if (!wcscmp(name, NCRYPT_VERSION_PROPERTY))
        return copy_dword_out(0x00010000, output, outsize, result);
    if (!wcscmp(name, NCRYPT_SECURITY_DESCR_SUPPORT_PROPERTY))
        return copy_dword_out(1, output, outsize, result);
    if (!wcscmp(name, NCRYPT_USE_CONTEXT_PROPERTY))
    {
        if (!prov->use_context) return NTE_NOT_FOUND;
        return copy_wstr_out(prov->use_context, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_PCP_ALTERNATE_KEY_STORAGE_LOCATION_PROPERTY))
    {
        if (!prov->alt_storage_loc) return NTE_NOT_FOUND;
        return copy_prop_out(prov->alt_storage_loc, prov->alt_storage_loc_size, output, outsize, result);
    }
    return NTE_NOT_SUPPORTED;
}

static SECURITY_STATUS get_key_property(struct key *key, const WCHAR *name, BYTE *output,
                                        DWORD outsize, DWORD *result, DWORD flags)
{
    if (!wcscmp(name, NCRYPT_SECURITY_DESCR_PROPERTY))
    {
        if ((flags & ~0x5fu) || !(flags & 0x1fu))
            return NTE_BAD_FLAGS;
        if (!key->is_persisted)
            return NTE_NOT_SUPPORTED;
        if (!key->sec_descr)
            return NTE_NOT_FOUND;
        return copy_prop_out(key->sec_descr, key->sec_descr_size, output, outsize, result);
    }

    if (flags & ~(NCRYPT_SILENT_FLAG | NCRYPT_PERSIST_FLAG))
        return NTE_BAD_FLAGS;

    if (!wcscmp(name, NCRYPT_NAME_PROPERTY))
    {
        if (!key->is_persisted || !key->name) return NTE_NOT_SUPPORTED;
        return copy_wstr_out(key->name, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_UNIQUE_NAME_PROPERTY))
    {
        if (!key->is_persisted || !key->unique_name) return NTE_NOT_SUPPORTED;
        return copy_wstr_out(key->unique_name, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_ALGORITHM_PROPERTY))
        return copy_wstr_out(key->alg->name, output, outsize, result);
    if (!wcscmp(name, NCRYPT_ALGORITHM_GROUP_PROPERTY))
        return copy_wstr_out(key->alg->group, output, outsize, result);
    if (!wcscmp(name, NCRYPT_LENGTH_PROPERTY))
        return copy_dword_out(key->bitlen, output, outsize, result);
    if (!wcscmp(name, NCRYPT_LENGTHS_PROPERTY))
        return copy_prop_out(&key->alg->lengths, sizeof(key->alg->lengths), output, outsize, result);
    if (!wcscmp(name, NCRYPT_BLOCK_LENGTH_PROPERTY))
    {
        DWORD blen = 0;
        if (key->alg->id == KSP_ALG_RSA) blen = key->bitlen / 8;
        else if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE) blen = key->alg->block_bytes;
        return copy_dword_out(blen, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_EXPORT_POLICY_PROPERTY))
        return copy_dword_out(key->export_policy, output, outsize, result);
    if (!wcscmp(name, NCRYPT_KEY_USAGE_PROPERTY))
        return copy_dword_out(key->key_usage, output, outsize, result);
    if (!wcscmp(name, NCRYPT_KEY_TYPE_PROPERTY))
        return copy_dword_out(key->is_machine ? NCRYPT_MACHINE_KEY_FLAG : 0, output, outsize, result);
    if (!wcscmp(name, NCRYPT_PROVIDER_HANDLE_PROPERTY))
    {
        NCRYPT_PROV_HANDLE ph = (NCRYPT_PROV_HANDLE)key->provider;
        SECURITY_STATUS ret = copy_prop_out(&ph, sizeof(ph), output, outsize, result);
        if (ret == ERROR_SUCCESS && output) provider_addref(key->provider);
        return ret;
    }
    if (!wcscmp(name, NCRYPT_UI_POLICY_PROPERTY))
    {
        if (!key->ui_policy) return NTE_NOT_FOUND;
        return copy_prop_out(key->ui_policy, key->ui_policy_size, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_WINDOW_HANDLE_PROPERTY))
    {
        if (!key->has_hwnd) return NTE_NOT_FOUND;
        return copy_prop_out(&key->hwnd, sizeof(key->hwnd), output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_USE_CONTEXT_PROPERTY))
    {
        if (!key->use_context) return NTE_NOT_FOUND;
        return copy_wstr_out(key->use_context, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_LAST_MODIFIED_PROPERTY))
    {
        if (!key->has_modified) return NTE_NOT_FOUND;
        return copy_prop_out(&key->last_modified, sizeof(key->last_modified), output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_CERTIFICATE_PROPERTY))
    {
        if (!key->cert_blob) return NTE_NOT_FOUND;
        return copy_prop_out(key->cert_blob, key->cert_blob_size, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_ECC_CURVE_NAME_PROPERTY))
    {
        if (!key->ecc_curve_name) return NTE_NOT_FOUND;
        return copy_wstr_out(key->ecc_curve_name, output, outsize, result);
    }
    if (!wcscmp(name, BCRYPT_SIGNATURE_LENGTH))
    {
        if (key->alg->id == KSP_ALG_RSA)
            return copy_dword_out(key->bitlen / 8, output, outsize, result);
        if (key->bcrypt_key && (key->alg->dwClass == BCRYPT_SIGNATURE_INTERFACE))
            return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));
        return NTE_NOT_SUPPORTED;
    }
    if (!wcscmp(name, BCRYPT_PUBLIC_KEY_LENGTH))
    {
        if (key->alg->dwClass == BCRYPT_ASYMMETRIC_ENCRYPTION_INTERFACE ||
            key->alg->dwClass == BCRYPT_SIGNATURE_INTERFACE ||
            key->alg->dwClass == BCRYPT_SECRET_AGREEMENT_INTERFACE)
            return copy_dword_out(key->bitlen, output, outsize, result);
        return NTE_NOT_SUPPORTED;
    }
    if (!wcscmp(name, BCRYPT_CHAINING_MODE))
    {
        if (key->alg->dwClass != BCRYPT_CIPHER_INTERFACE) return NTE_NOT_SUPPORTED;
        if (key->bcrypt_key)
            return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));
        return copy_wstr_out(key->chain_mode, output, outsize, result);
    }
    if (!wcscmp(name, BCRYPT_INITIALIZATION_VECTOR))
    {
        if (key->alg->dwClass != BCRYPT_CIPHER_INTERFACE) return NTE_NOT_SUPPORTED;
        if (key->bcrypt_key)
            return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));
        return copy_prop_out(key->iv, key->alg->block_bytes, output, outsize, result);
    }
    if (!wcscmp(name, BCRYPT_AUTH_TAG_LENGTH))
    {
        if (key->alg->id != KSP_ALG_AES) return NTE_NOT_SUPPORTED;
        if (key->bcrypt_key)
            return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));
        return NTE_NOT_SUPPORTED;
    }
    if (!wcscmp(name, BCRYPT_DH_PARAMETERS))
    {
        if (key->alg->id != KSP_ALG_DH) return NTE_NOT_SUPPORTED;
        if (key->bcrypt_key)
            return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));
        if (!key->dh_params) return NTE_NOT_FOUND;
        return copy_prop_out(key->dh_params, key->dh_params_size, output, outsize, result);
    }
    if (!wcscmp(name, NCRYPT_KDF_SECRET_VALUE))
    {
        if (key->alg->dwClass != BCRYPT_KEY_DERIVATION_INTERFACE) return NTE_NOT_SUPPORTED;
        if (!key->kdf_secret) return NTE_NOT_FOUND;
        return copy_prop_out(key->kdf_secret, key->kdf_secret_size, output, outsize, result);
    }
    if (!wcscmp(name, BCRYPT_HKDF_HASH_ALGORITHM) && key->alg->id == KSP_ALG_HKDF && key->bcrypt_key)
        return ncrypt_map_ntstatus(BCryptGetProperty(key->bcrypt_key, name, output, outsize, result, 0));

    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptGetProperty(NCRYPT_HANDLE handle, const WCHAR *name, BYTE *output,
                                         DWORD outsize, DWORD *result, DWORD flags)
{
    struct object *obj = get_any_object(handle);

    TRACE("(%#Ix, %s, %p, %lu, %p, %#lx)\n", handle, wine_dbgstr_w(name), output, outsize, result, flags);

    if (!obj) return NTE_INVALID_HANDLE;
    if (!name || !*name || !result) return NTE_INVALID_PARAMETER;

    if (flags & NCRYPT_PERSIST_ONLY_FLAG)
    {
        struct custom_prop *p;
        if (flags & ~(NCRYPT_PERSIST_ONLY_FLAG | NCRYPT_SILENT_FLAG))
            return NTE_BAD_FLAGS;
        if (!(p = find_custom_prop(obj, name)))
            return NTE_NOT_FOUND;
        return copy_prop_out(p->value, p->size, output, outsize, result);
    }

    switch (obj->magic)
    {
    case MAGIC_PROVIDER:
        return get_provider_property((struct provider *)obj, name, output, outsize, result, flags);
    case MAGIC_KEY:
        return get_key_property((struct key *)obj, name, output, outsize, result, flags);
    case MAGIC_SECRET:
    {
        struct secret *s = (struct secret *)obj;
        if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
        if (!wcscmp(name, BCRYPT_HKDF_HASH_ALGORITHM))
            return ncrypt_map_ntstatus(BCryptGetProperty(s->bcrypt_secret, name, output, outsize, result, 0));
        return NTE_NOT_SUPPORTED;
    }
    default:
        return NTE_INVALID_HANDLE;
    }
}

static SECURITY_STATUS set_provider_property(struct provider *prov, const WCHAR *name, BYTE *input,
                                             DWORD insize, DWORD flags)
{
    if (flags & ~(NCRYPT_SILENT_FLAG | NCRYPT_PERSIST_FLAG)) return NTE_BAD_FLAGS;

    if (!wcscmp(name, NCRYPT_USE_CONTEXT_PROPERTY))
    {
        WCHAR *copy;
        if (!input || insize < sizeof(WCHAR) || insize > MAXDWORD - sizeof(WCHAR)) return NTE_INVALID_PARAMETER;
        copy = calloc(1, (SIZE_T)insize + sizeof(WCHAR));
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, input, insize);
        free(prov->use_context);
        prov->use_context = copy;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_PCP_ALTERNATE_KEY_STORAGE_LOCATION_PROPERTY))
    {
        BYTE *copy;
        if (insize && !input) return NTE_INVALID_PARAMETER;
        copy = insize ? malloc(insize) : NULL;
        if (insize && !copy) return NTE_NO_MEMORY;
        if (insize) memcpy(copy, input, insize);
        free(prov->alt_storage_loc);
        prov->alt_storage_loc = copy;
        prov->alt_storage_loc_size = insize;
        return ERROR_SUCCESS;
    }
    return NTE_NOT_SUPPORTED;
}

static SECURITY_STATUS set_key_property(struct key *key, const WCHAR *name, BYTE *input, DWORD insize, DWORD flags)
{
    if (!wcscmp(name, NCRYPT_SECURITY_DESCR_PROPERTY))
    {
        BYTE *copy;
        if ((flags & ~(0x1fu | NCRYPT_SILENT_FLAG | NCRYPT_PERSIST_FLAG)) || !(flags & 0x1fu))
            return NTE_BAD_FLAGS;
        if (insize && !input) return NTE_INVALID_PARAMETER;
        copy = insize ? malloc(insize) : NULL;
        if (insize && !copy) return NTE_NO_MEMORY;
        if (insize) memcpy(copy, input, insize);
        free(key->sec_descr);
        key->sec_descr = copy;
        key->sec_descr_size = insize;
        return ERROR_SUCCESS;
    }

    if (flags & ~(NCRYPT_SILENT_FLAG | NCRYPT_PERSIST_FLAG))
        return NTE_BAD_FLAGS;

    if (!wcscmp(name, NCRYPT_LENGTH_PROPERTY))
    {
        DWORD val;
        if (!input || insize != sizeof(DWORD)) return NTE_INVALID_PARAMETER;
        val = *(const DWORD *)input;
        if (!is_valid_bitlen(&key->alg->lengths, val)) return NTE_INVALID_PARAMETER;
        if (key->is_finalized && !key->is_imported) return NTE_BAD_KEY_STATE;
        key->bitlen = val;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_EXPORT_POLICY_PROPERTY))
    {
        DWORD val;
        if (!input || insize != sizeof(DWORD)) return NTE_INVALID_PARAMETER;
        val = *(const DWORD *)input;
        if (val & ~0x0fu) return NTE_INVALID_PARAMETER;
        key->export_policy = val;
        if (key->is_finalized && key->is_persisted && (flags & NCRYPT_PERSIST_FLAG))
        {
            SECURITY_STATUS save_st = save_persisted_key(key);
            if (save_st != ERROR_SUCCESS) return save_st;
        }
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_KEY_USAGE_PROPERTY))
    {
        if (!input || insize != sizeof(DWORD)) return NTE_INVALID_PARAMETER;
        key->key_usage = *(const DWORD *)input;
        if (key->is_finalized && key->is_persisted && (flags & NCRYPT_PERSIST_FLAG))
        {
            SECURITY_STATUS save_st = save_persisted_key(key);
            if (save_st != ERROR_SUCCESS) return save_st;
        }
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_UI_POLICY_PROPERTY))
    {
        BYTE *copy;
        if (!input || insize < sizeof(NCRYPT_UI_POLICY)) return NTE_INVALID_PARAMETER;
        copy = malloc(insize);
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, input, insize);
        free(key->ui_policy);
        key->ui_policy = copy;
        key->ui_policy_size = insize;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_WINDOW_HANDLE_PROPERTY))
    {
        if (!input || insize != sizeof(HWND)) return NTE_INVALID_PARAMETER;
        key->hwnd = *(const HWND *)input;
        key->has_hwnd = TRUE;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_USE_CONTEXT_PROPERTY))
    {
        WCHAR *copy;
        if (!input || insize < sizeof(WCHAR) || insize > MAXDWORD - sizeof(WCHAR)) return NTE_INVALID_PARAMETER;
        copy = calloc(1, (SIZE_T)insize + sizeof(WCHAR));
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, input, insize);
        free(key->use_context);
        key->use_context = copy;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_CERTIFICATE_PROPERTY))
    {
        BYTE *copy;
        if (insize && !input) return NTE_INVALID_PARAMETER;
        copy = insize ? malloc(insize) : NULL;
        if (insize && !copy) return NTE_NO_MEMORY;
        if (insize) memcpy(copy, input, insize);
        free(key->cert_blob);
        key->cert_blob = copy;
        key->cert_blob_size = insize;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_ECC_CURVE_NAME_PROPERTY))
    {
        WCHAR *copy;
        if (key->alg->id != KSP_ALG_ECDH && key->alg->id != KSP_ALG_ECDSA)
            return NTE_NOT_SUPPORTED;
        if (key->is_finalized) return NTE_BAD_KEY_STATE;
        if (!input || insize < sizeof(WCHAR) || insize > MAXDWORD - sizeof(WCHAR)) return NTE_INVALID_PARAMETER;
        copy = calloc(1, (SIZE_T)insize + sizeof(WCHAR));
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, input, insize);
        free(key->ecc_curve_name);
        key->ecc_curve_name = copy;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, BCRYPT_CHAINING_MODE))
    {
        const WCHAR *mode = (const WCHAR *)input;
        if (key->alg->dwClass != BCRYPT_CIPHER_INTERFACE) return NTE_NOT_SUPPORTED;
        if (!has_nul_wchar(input, insize)) return NTE_INVALID_PARAMETER;
        if (wcscmp(mode, BCRYPT_CHAIN_MODE_CBC) && wcscmp(mode, BCRYPT_CHAIN_MODE_ECB) &&
            wcscmp(mode, BCRYPT_CHAIN_MODE_CFB) &&
            !(key->alg->id == KSP_ALG_AES && (!wcscmp(mode, BCRYPT_CHAIN_MODE_GCM) ||
                                              !wcscmp(mode, BCRYPT_CHAIN_MODE_CCM))))
            return NTE_NOT_SUPPORTED;
        if (key->bcrypt_key)
        {
            NTSTATUS status = BCryptSetProperty(key->bcrypt_key, name, input, insize, 0);
            if (status != STATUS_SUCCESS) return ncrypt_map_ntstatus(status);
        }
        wcscpy(key->chain_mode, mode);
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, BCRYPT_INITIALIZATION_VECTOR))
    {
        if (key->alg->dwClass != BCRYPT_CIPHER_INTERFACE) return NTE_NOT_SUPPORTED;
        if (!input || insize != key->alg->block_bytes || insize > sizeof(key->iv))
            return NTE_INVALID_PARAMETER;
        if (key->bcrypt_key)
        {
            NTSTATUS status = BCryptSetProperty(key->bcrypt_key, name, input, insize, 0);
            if (status != STATUS_SUCCESS) return ncrypt_map_ntstatus(status);
        }
        memcpy(key->iv, input, insize);
        key->iv_len = insize;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, BCRYPT_DH_PARAMETERS))
    {
        BYTE *copy;
        if (key->alg->id != KSP_ALG_DH) return NTE_NOT_SUPPORTED;
        if (!input || !insize) return NTE_INVALID_PARAMETER;
        if (key->bcrypt_key)
            return ncrypt_map_ntstatus(BCryptSetProperty(key->bcrypt_key, name, input, insize, 0));
        copy = malloc(insize);
        if (!copy) return NTE_NO_MEMORY;
        memcpy(copy, input, insize);
        free(key->dh_params);
        key->dh_params = copy;
        key->dh_params_size = insize;
        return ERROR_SUCCESS;
    }
    if (!wcscmp(name, NCRYPT_KDF_SECRET_VALUE))
    {
        BYTE *copy;
        if (key->alg->dwClass != BCRYPT_KEY_DERIVATION_INTERFACE) return NTE_NOT_SUPPORTED;
        if (key->is_finalized) return NTE_BAD_KEY_STATE;
        if (insize && !input) return NTE_INVALID_PARAMETER;
        copy = insize ? malloc(insize) : calloc(1, 1);
        if (!copy) return NTE_NO_MEMORY;
        if (insize) memcpy(copy, input, insize);
        if (key->kdf_secret) SecureZeroMemory(key->kdf_secret, key->kdf_secret_size);
        free(key->kdf_secret);
        key->kdf_secret = copy;
        key->kdf_secret_size = insize;
        return ERROR_SUCCESS;
    }
    if (key->alg->id == KSP_ALG_HKDF &&
        (!wcscmp(name, BCRYPT_HKDF_HASH_ALGORITHM) ||
         !wcscmp(name, BCRYPT_HKDF_SALT_AND_FINALIZE) ||
         !wcscmp(name, BCRYPT_HKDF_PRK_AND_FINALIZE)))
    {
        if (!key->bcrypt_key) return NTE_BAD_KEY_STATE;
        return ncrypt_map_ntstatus(BCryptSetProperty(key->bcrypt_key, name, input, insize, 0));
    }

    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptSetProperty(NCRYPT_HANDLE handle, const WCHAR *name, BYTE *input,
                                         DWORD insize, DWORD flags)
{
    struct object *obj = get_any_object(handle);

    TRACE("(%#Ix, %s, %p, %lu, %#lx)\n", handle, wine_dbgstr_w(name), input, insize, flags);

    if (!obj) return NTE_INVALID_HANDLE;
    if (!name || !*name) return NTE_INVALID_PARAMETER;

    if (flags & NCRYPT_PERSIST_ONLY_FLAG)
    {
        SIZE_T namelen = wcslen(name);
        SECURITY_STATUS ret;
        if (flags & ~(NCRYPT_PERSIST_ONLY_FLAG | NCRYPT_PERSIST_FLAG | NCRYPT_SILENT_FLAG))
            return NTE_BAD_FLAGS;
        if (namelen < 1 || namelen > 64 || insize >= 0x80000000u || (insize > 0 && !input))
            return NTE_INVALID_PARAMETER;
        ret = set_custom_prop(obj, name, input, insize);
        if (ret == ERROR_SUCCESS && obj->magic == MAGIC_KEY && (flags & NCRYPT_PERSIST_FLAG))
        {
            struct key *k = (struct key *)obj;
            if (k->is_finalized && k->is_persisted) ret = save_persisted_key(k);
        }
        return ret;
    }

    switch (obj->magic)
    {
    case MAGIC_PROVIDER:
        return set_provider_property((struct provider *)obj, name, input, insize, flags);
    case MAGIC_KEY:
        return set_key_property((struct key *)obj, name, input, insize, flags);
    case MAGIC_SECRET:
    {
        struct secret *s = (struct secret *)obj;
        if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
        if (!wcscmp(name, BCRYPT_HKDF_HASH_ALGORITHM) ||
            !wcscmp(name, BCRYPT_HKDF_SALT_AND_FINALIZE) ||
            !wcscmp(name, BCRYPT_HKDF_PRK_AND_FINALIZE))
            return ncrypt_map_ntstatus(BCryptSetProperty(s->bcrypt_secret, name, input, insize, 0));
        return NTE_NOT_SUPPORTED;
    }
    default:
        return NTE_INVALID_HANDLE;
    }
}

SECURITY_STATUS WINAPI NCryptEncrypt(NCRYPT_KEY_HANDLE handle, BYTE *input, DWORD insize, void *padding,
                                     BYTE *output, DWORD outsize, DWORD *result, DWORD flags)
{
    struct key *key = get_key(handle);
    NTSTATUS status;

    TRACE("(%#Ix, %p, %lu, %p, %p, %lu, %p, %#lx)\n", handle, input, insize, padding, output, outsize, result, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;

    if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE)
    {
        if (flags & ~(BCRYPT_BLOCK_PADDING | NCRYPT_SILENT_FLAG)) return NTE_BAD_FLAGS;
    }
    else
    {
        if (flags & ~(NCRYPT_NO_PADDING_FLAG | NCRYPT_PAD_OAEP_FLAG | NCRYPT_PAD_PKCS1_FLAG | NCRYPT_SILENT_FLAG))
            return NTE_BAD_FLAGS;
    }

    status = BCryptEncrypt(key->bcrypt_key, input, insize, padding, NULL, 0, output, outsize, result,
                           flags & ~NCRYPT_SILENT_FLAG);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptDecrypt(NCRYPT_KEY_HANDLE handle, BYTE *input, DWORD insize, void *padding,
                                     BYTE *output, DWORD outsize, DWORD *result, DWORD flags)
{
    struct key *key = get_key(handle);
    NTSTATUS status;

    TRACE("(%#Ix, %p, %lu, %p, %p, %lu, %p, %#lx)\n", handle, input, insize, padding, output, outsize, result, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;

    if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE)
    {
        if (flags & ~(BCRYPT_BLOCK_PADDING | NCRYPT_SILENT_FLAG)) return NTE_BAD_FLAGS;
    }
    else
    {
        if (flags & ~(NCRYPT_NO_PADDING_FLAG | NCRYPT_PAD_OAEP_FLAG | NCRYPT_PAD_PKCS1_FLAG | NCRYPT_SILENT_FLAG))
            return NTE_BAD_FLAGS;
    }

    if (!(key->key_usage & NCRYPT_ALLOW_DECRYPT_FLAG))
        return NTE_PERM;

    status = BCryptDecrypt(key->bcrypt_key, input, insize, padding, NULL, 0, output, outsize, result,
                           flags & ~NCRYPT_SILENT_FLAG);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptImportKey(NCRYPT_PROV_HANDLE hProvider, NCRYPT_KEY_HANDLE decrypt_key,
                                       const WCHAR *type, NCryptBufferDesc *params, NCRYPT_KEY_HANDLE *handle,
                                       BYTE *data, DWORD datasize, DWORD flags)
{
    static const DWORD allowed_flags = NCRYPT_SILENT_FLAG | NCRYPT_MACHINE_KEY_FLAG |
                                       NCRYPT_OVERWRITE_KEY_FLAG | NCRYPT_DO_NOT_FINALIZE_FLAG;
    struct provider *prov = get_provider(hProvider);
    const BCRYPT_KEY_BLOB *header = (const BCRYPT_KEY_BLOB *)data;
    const struct ksp_alg_info *alg = NULL;
    struct key *key;
    BCRYPT_ALG_HANDLE balg = NULL;
    const WCHAR *key_name = NULL, *alg_param = NULL;
    ULONG bitlen = 0, i;
    NTSTATUS status;

    TRACE("(%#Ix, %#Ix, %s, %p, %p, %p, %lu, %#lx)\n", hProvider, decrypt_key, wine_dbgstr_w(type),
          params, handle, data, datasize, flags);

    if (!prov) return NTE_INVALID_HANDLE;
    if (decrypt_key)
    {
        FIXME("Key blob decryption not implemented\n");
        return NTE_NOT_SUPPORTED;
    }
    if (flags & ~allowed_flags) return NTE_BAD_FLAGS;
    if (!type || !handle || !data || datasize < sizeof(BCRYPT_KEY_BLOB))
        return NTE_INVALID_PARAMETER;

    if (params)
    {
        if (params->cBuffers && !params->pBuffers) return NTE_INVALID_PARAMETER;
        for (i = 0; i < params->cBuffers; i++)
        {
            if (params->pBuffers[i].BufferType == NCRYPTBUFFER_PKCS_KEY_NAME && params->pBuffers[i].pvBuffer)
            {
                if (!has_nul_wchar(params->pBuffers[i].pvBuffer, params->pBuffers[i].cbBuffer))
                    return NTE_INVALID_PARAMETER;
                key_name = (const WCHAR *)params->pBuffers[i].pvBuffer;
            }
            else if (params->pBuffers[i].BufferType == NCRYPTBUFFER_PKCS_ALG_ID && params->pBuffers[i].pvBuffer)
            {
                if (!has_nul_wchar(params->pBuffers[i].pvBuffer, params->pBuffers[i].cbBuffer))
                    return NTE_INVALID_PARAMETER;
                alg_param = (const WCHAR *)params->pBuffers[i].pvBuffer;
            }
        }
    }

    if (key_name && *key_name)
    {
        if (!wcsncmp(key_name, L"\\\\~\\", 4) || wcslen(key_name) > 260)
            return NTE_INVALID_PARAMETER;

        if (!(flags & NCRYPT_OVERWRITE_KEY_FLAG))
        {
            BOOL exists;
            EnterCriticalSection(&store_cs);
            exists = find_persisted_entry_locked(key_name, !!(flags & NCRYPT_MACHINE_KEY_FLAG)) != NULL;
            LeaveCriticalSection(&store_cs);
            if (exists) return NTE_EXISTS;
        }
    }

    if (!wcscmp(type, BCRYPT_KEY_DATA_BLOB))
    {
        const BCRYPT_KEY_DATA_BLOB_HEADER *kh = (const BCRYPT_KEY_DATA_BLOB_HEADER *)data;
        if (datasize < sizeof(*kh) || kh->dwMagic != BCRYPT_KEY_DATA_BLOB_MAGIC ||
            kh->dwVersion != BCRYPT_KEY_DATA_BLOB_VERSION1 ||
            datasize - sizeof(*kh) < kh->cbKeyData ||
            kh->cbKeyData > MAXDWORD / 8)
            return NTE_BAD_DATA;
        alg = alg_param ? find_alg_by_name(alg_param, TRUE) : find_alg_by_id(KSP_ALG_AES);
        if (!alg) return NTE_NOT_SUPPORTED;
        bitlen = kh->cbKeyData * 8;

        if (!(key = allocate_key_object(alg, prov, !!(flags & NCRYPT_MACHINE_KEY_FLAG))))
            return NTE_NO_MEMORY;
        key->bitlen = bitlen;
        key->is_imported = TRUE;

        status = BCryptOpenAlgorithmProvider(&balg, alg->name, NULL, 0);
        if (status == STATUS_SUCCESS)
            status = BCryptGenerateSymmetricKey(balg, &key->bcrypt_key, NULL, 0,
                                                (UCHAR *)(kh + 1), kh->cbKeyData, 0);
        if (balg) BCryptCloseAlgorithmProvider(balg, 0);
        if (status != STATUS_SUCCESS)
        {
            free_key_object(key);
            return ncrypt_map_ntstatus(status);
        }

        if (alg->dwClass == BCRYPT_CIPHER_INTERFACE)
        {
            key->sym_secret = malloc(kh->cbKeyData ? kh->cbKeyData : 1);
            if (!key->sym_secret)
            {
                free_key_object(key);
                return NTE_NO_MEMORY;
            }
            if (kh->cbKeyData) memcpy(key->sym_secret, kh + 1, kh->cbKeyData);
            key->sym_secret_size = kh->cbKeyData;
        }
        else if (alg->dwClass == BCRYPT_KEY_DERIVATION_INTERFACE)
        {
            key->kdf_secret = malloc(kh->cbKeyData ? kh->cbKeyData : 1);
            if (!key->kdf_secret)
            {
                free_key_object(key);
                return NTE_NO_MEMORY;
            }
            if (kh->cbKeyData) memcpy(key->kdf_secret, kh + 1, kh->cbKeyData);
            key->kdf_secret_size = kh->cbKeyData;
        }
    }
    else
    {
        switch (header->Magic)
        {
        case BCRYPT_RSAFULLPRIVATE_MAGIC:
        case BCRYPT_RSAPRIVATE_MAGIC:
        case BCRYPT_RSAPUBLIC_MAGIC:
            if (datasize < sizeof(BCRYPT_RSAKEY_BLOB)) return NTE_BAD_DATA;
            alg = find_alg_by_id(KSP_ALG_RSA);
            bitlen = ((const BCRYPT_RSAKEY_BLOB *)data)->BitLength;
            break;
        case BCRYPT_DH_PUBLIC_MAGIC:
        case BCRYPT_DH_PRIVATE_MAGIC:
            if (datasize < sizeof(BCRYPT_DH_KEY_BLOB)) return NTE_BAD_DATA;
            if (((const BCRYPT_DH_KEY_BLOB *)data)->cbKey > MAXDWORD / 8) return NTE_BAD_DATA;
            alg = find_alg_by_id(KSP_ALG_DH);
            bitlen = ((const BCRYPT_DH_KEY_BLOB *)data)->cbKey * 8;
            break;
        case BCRYPT_DSA_PUBLIC_MAGIC:
        case BCRYPT_DSA_PRIVATE_MAGIC:
            if (datasize < sizeof(BCRYPT_DSA_KEY_BLOB)) return NTE_BAD_DATA;
            if (((const BCRYPT_DSA_KEY_BLOB *)data)->cbKey > MAXDWORD / 8) return NTE_BAD_DATA;
            alg = find_alg_by_id(KSP_ALG_DSA);
            bitlen = ((const BCRYPT_DSA_KEY_BLOB *)data)->cbKey * 8;
            break;
        case BCRYPT_DSA_PUBLIC_MAGIC_V2:
        case BCRYPT_DSA_PRIVATE_MAGIC_V2:
            if (datasize < sizeof(BCRYPT_DSA_KEY_BLOB_V2)) return NTE_BAD_DATA;
            if (((const BCRYPT_DSA_KEY_BLOB_V2 *)data)->cbKey > MAXDWORD / 8) return NTE_BAD_DATA;
            alg = find_alg_by_id(KSP_ALG_DSA);
            bitlen = ((const BCRYPT_DSA_KEY_BLOB_V2 *)data)->cbKey * 8;
            break;
        case BCRYPT_ECDH_PUBLIC_P256_MAGIC:
        case BCRYPT_ECDH_PRIVATE_P256_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDH_P256);
            bitlen = 256;
            break;
        case BCRYPT_ECDH_PUBLIC_P384_MAGIC:
        case BCRYPT_ECDH_PRIVATE_P384_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDH_P384);
            bitlen = 384;
            break;
        case BCRYPT_ECDH_PUBLIC_P521_MAGIC:
        case BCRYPT_ECDH_PRIVATE_P521_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDH_P521);
            bitlen = 521;
            break;
        case BCRYPT_ECDSA_PUBLIC_P256_MAGIC:
        case BCRYPT_ECDSA_PRIVATE_P256_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDSA_P256);
            bitlen = 256;
            break;
        case BCRYPT_ECDSA_PUBLIC_P384_MAGIC:
        case BCRYPT_ECDSA_PRIVATE_P384_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDSA_P384);
            bitlen = 384;
            break;
        case BCRYPT_ECDSA_PUBLIC_P521_MAGIC:
        case BCRYPT_ECDSA_PRIVATE_P521_MAGIC:
            alg = find_alg_by_id(KSP_ALG_ECDSA_P521);
            bitlen = 521;
            break;
        default:
            FIXME("Unhandled key magic %#lx\n", header->Magic);
            return NTE_INVALID_PARAMETER;
        }

        if (!(key = allocate_key_object(alg, prov, !!(flags & NCRYPT_MACHINE_KEY_FLAG))))
            return NTE_NO_MEMORY;
        key->bitlen = bitlen;
        key->is_imported = TRUE;

        status = BCryptOpenAlgorithmProvider(&balg, alg->name, NULL, 0);
        if (status == STATUS_SUCCESS)
            status = BCryptImportKeyPair(balg, NULL, type, &key->bcrypt_key, data, datasize, 0);
        if (balg) BCryptCloseAlgorithmProvider(balg, 0);
        if (status != STATUS_SUCCESS)
        {
            free_key_object(key);
            return ncrypt_map_ntstatus(status);
        }
    }

    if (key_name && *key_name)
    {
        key->is_persisted = TRUE;
        key->name = wcsdup(key_name);
        key->unique_name = make_unique_name(key_name);
        if (!key->name || !key->unique_name)
        {
            free_key_object(key);
            return NTE_NO_MEMORY;
        }
    }

    key->is_finalized = !(flags & NCRYPT_DO_NOT_FINALIZE_FLAG);
    if (key->is_finalized && key->is_persisted)
    {
        SECURITY_STATUS save_st;
        GetSystemTimeAsFileTime(&key->last_modified);
        key->has_modified = TRUE;
        save_st = save_persisted_key(key);
        if (save_st != ERROR_SUCCESS)
        {
            free_key_object(key);
            return save_st;
        }
    }

    *handle = (NCRYPT_KEY_HANDLE)key;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptExportKey(NCRYPT_KEY_HANDLE handle, NCRYPT_KEY_HANDLE encrypt_key, const WCHAR *type,
                                       NCryptBufferDesc *params, BYTE *output, DWORD output_len, DWORD *ret_len,
                                       DWORD flags)
{
    struct key *key = get_key(handle);

    TRACE("(%#Ix, %#Ix, %s, %p, %p, %lu, %p, %#lx)\n", handle, encrypt_key, wine_dbgstr_w(type), params, output,
          output_len, ret_len, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;
    if (encrypt_key)
    {
        FIXME("Key blob encryption not implemented\n");
        return NTE_NOT_SUPPORTED;
    }
    if (params)
    {
        FIXME("Parameter information not implemented\n");
        return NTE_NOT_SUPPORTED;
    }
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (!type || !ret_len) return NTE_INVALID_PARAMETER;

    return ncrypt_map_ntstatus(BCryptExportKey(key->bcrypt_key, NULL, type, output, output_len, ret_len, 0));
}

SECURITY_STATUS WINAPI NCryptSignHash(NCRYPT_KEY_HANDLE handle, void *padding, BYTE *value, DWORD value_len,
                                      BYTE *sig, DWORD sig_len, DWORD *ret_len, DWORD flags)
{
    struct key *key = get_key(handle);

    TRACE("(%#Ix, %p, %p, %lu, %p, %lu, %p, %#lx)\n", handle, padding, value, value_len, sig, sig_len, ret_len, flags);

    if (!key) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;
    if (flags & ~(NCRYPT_PAD_PKCS1_FLAG | NCRYPT_PAD_PSS_FLAG | NCRYPT_SILENT_FLAG))
        return NTE_BAD_FLAGS;
    if (!(key->key_usage & NCRYPT_ALLOW_SIGNING_FLAG))
        return NTE_PERM;

    return ncrypt_map_ntstatus(BCryptSignHash(key->bcrypt_key, padding, value, value_len, sig, sig_len, ret_len,
                                              flags & ~NCRYPT_SILENT_FLAG));
}

SECURITY_STATUS WINAPI NCryptVerifySignature(NCRYPT_KEY_HANDLE handle, void *padding, BYTE *hash, DWORD hash_size,
                                             BYTE *signature, DWORD signature_size, DWORD flags)
{
    struct key *key = get_key(handle);

    TRACE("(%#Ix, %p, %p, %lu, %p, %lu, %#lx)\n", handle, padding, hash, hash_size, signature, signature_size, flags);

    if (!hash_size || !signature_size) return NTE_INVALID_PARAMETER;
    if (!hash || !signature) return HRESULT_FROM_WIN32(RPC_X_NULL_REF_POINTER);
    if (!key) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;
    if (key->alg->dwClass == BCRYPT_CIPHER_INTERFACE || key->alg->dwClass == BCRYPT_KEY_DERIVATION_INTERFACE)
        return NTE_NOT_SUPPORTED;

    return ncrypt_map_ntstatus(BCryptVerifySignature(key->bcrypt_key, padding, hash, hash_size,
                                                     signature, signature_size, flags & ~NCRYPT_SILENT_FLAG));
}

SECURITY_STATUS WINAPI NCryptSecretAgreement(NCRYPT_KEY_HANDLE hPrivKey, NCRYPT_KEY_HANDLE hPubKey,
                                             NCRYPT_SECRET_HANDLE *phAgreedSecret, DWORD flags)
{
    struct key *priv = get_key(hPrivKey);
    struct key *pub = get_key(hPubKey);
    struct secret *s;
    BCRYPT_SECRET_HANDLE bsecret = NULL;
    NTSTATUS status;

    TRACE("(%#Ix, %#Ix, %p, %#lx)\n", hPrivKey, hPubKey, phAgreedSecret, flags);

    if (!priv || !pub) return NTE_INVALID_HANDLE;
    if (!priv->is_finalized || !pub->is_finalized) return NTE_BAD_KEY_STATE;
    if (!phAgreedSecret) return NTE_INVALID_PARAMETER;
    if (flags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;

    if (priv->provider != pub->provider) return NTE_INVALID_HANDLE;

    if (!(priv->key_usage & NCRYPT_ALLOW_KEY_AGREEMENT_FLAG) ||
        !(pub->key_usage & NCRYPT_ALLOW_KEY_AGREEMENT_FLAG))
        return NTE_PERM;

    if (priv->alg->dwClass != BCRYPT_SECRET_AGREEMENT_INTERFACE ||
        pub->alg->dwClass != BCRYPT_SECRET_AGREEMENT_INTERFACE)
        return NTE_BAD_ALGID;

    if (priv->alg->id != pub->alg->id &&
        wcscmp(priv->alg->group, pub->alg->group))
        return NTE_INVALID_PARAMETER;

    status = BCryptSecretAgreement(priv->bcrypt_key, pub->bcrypt_key, &bsecret, 0);
    if (status != STATUS_SUCCESS) return ncrypt_map_ntstatus(status);

    if (!(s = calloc(1, sizeof(*s))))
    {
        BCryptDestroySecret(bsecret);
        return NTE_NO_MEMORY;
    }
    s->obj.magic = MAGIC_SECRET;
    s->obj.refs = 1;
    s->provider = priv->provider;
    provider_addref(s->provider);
    s->bcrypt_secret = bsecret;

    *phAgreedSecret = (NCRYPT_SECRET_HANDLE)s;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptDeriveKey(NCRYPT_SECRET_HANDLE hSharedSecret, LPCWSTR pwszKDF,
                                       NCryptBufferDesc *pParameterList, PBYTE pbDerivedKey,
                                       DWORD cbDerivedKey, DWORD *pcbResult, ULONG flags)
{
    struct secret *s = get_secret(hSharedSecret);
    NTSTATUS status;

    TRACE("(%#Ix, %s, %p, %p, %lu, %p, %#lx)\n", hSharedSecret, wine_dbgstr_w(pwszKDF),
          pParameterList, pbDerivedKey, cbDerivedKey, pcbResult, flags);

    if (!s) return NTE_INVALID_HANDLE;
    if (!pwszKDF || !*pwszKDF || !pcbResult) return NTE_INVALID_PARAMETER;
    if (flags & ~(KDF_USE_SECRET_AS_HMAC_KEY_FLAG | NCRYPT_SILENT_FLAG)) return NTE_BAD_FLAGS;

    if (pParameterList)
    {
        if (pParameterList->ulVersion != NCRYPTBUFFER_VERSION) return NTE_INVALID_PARAMETER;
        if (pParameterList->cBuffers && !pParameterList->pBuffers) return NTE_INVALID_PARAMETER;
    }

    status = BCryptDeriveKey(s->bcrypt_secret, pwszKDF, (BCryptBufferDesc *)pParameterList,
                             pbDerivedKey, cbDerivedKey, pcbResult,
                             flags & KDF_USE_SECRET_AS_HMAC_KEY_FLAG);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptKeyDerivation(NCRYPT_KEY_HANDLE hKey, NCryptBufferDesc *pParameterList,
                                           PUCHAR pbDerivedKey, DWORD cbDerivedKey,
                                           DWORD *pcbResult, ULONG flags)
{
    struct key *key;
    NTSTATUS status;

    TRACE("(%#Ix, %p, %p, %lu, %p, %#lx)\n", hKey, pParameterList, pbDerivedKey, cbDerivedKey, pcbResult, flags);

    /* Strict router precedence: output params validated BEFORE hKey */
    if (!pcbResult || !pbDerivedKey || !cbDerivedKey)
        return NTE_INVALID_PARAMETER;

    if (!(key = get_key(hKey)))
        return NTE_INVALID_HANDLE;

    if (!key->is_finalized)
        return NTE_BAD_KEY_STATE;

    if (pParameterList)
    {
        if (pParameterList->ulVersion != NCRYPTBUFFER_VERSION) return NTE_INVALID_PARAMETER;
        if (pParameterList->cBuffers && !pParameterList->pBuffers) return NTE_INVALID_PARAMETER;
    }
    else if (key->alg->id != KSP_ALG_HKDF)
    {
        return NTE_INVALID_PARAMETER;
    }

    if (flags & ~(BCRYPT_CAPI_AES_FLAG | NCRYPT_SILENT_FLAG))
        return NTE_BAD_FLAGS;

    if (key->alg->dwClass != BCRYPT_KEY_DERIVATION_INTERFACE)
        return NTE_NOT_SUPPORTED;

    status = BCryptKeyDerivation(key->bcrypt_key, (BCryptBufferDesc *)pParameterList,
                                 pbDerivedKey, cbDerivedKey, pcbResult,
                                 flags & BCRYPT_CAPI_AES_FLAG);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptEncapsulate(NCRYPT_KEY_HANDLE hKey, PBYTE pbSecretKey, DWORD cbSecretKey,
                                         DWORD *pcbSecretKey, PBYTE pbCipherText, DWORD cbCipherText,
                                         DWORD *pcbCipherText, DWORD dwFlags)
{
    struct key *key;
    NTSTATUS status;

    TRACE("(%#Ix, %p, %lu, %p, %p, %lu, %p, %#lx)\n", hKey, pbSecretKey, cbSecretKey,
          pcbSecretKey, pbCipherText, cbCipherText, pcbCipherText, dwFlags);

    if (!pcbSecretKey || !pcbCipherText) return NTE_INVALID_PARAMETER;
    if (!(key = get_key(hKey))) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;
    if (dwFlags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (key->alg->dwClass != BCRYPT_KEY_ENCAPSULATION_INTERFACE) return NTE_NOT_SUPPORTED;

    status = BCryptEncapsulate(key->bcrypt_key, pbSecretKey, cbSecretKey, pcbSecretKey,
                               pbCipherText, cbCipherText, pcbCipherText, 0);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptDecapsulate(NCRYPT_KEY_HANDLE hKey, PBYTE pbCipherText, DWORD cbCipherText,
                                         PBYTE pbSecretKey, DWORD cbSecretKey, DWORD *pcbSecretKey,
                                         DWORD dwFlags)
{
    struct key *key;
    NTSTATUS status;

    TRACE("(%#Ix, %p, %lu, %p, %lu, %p, %#lx)\n", hKey, pbCipherText, cbCipherText,
          pbSecretKey, cbSecretKey, pcbSecretKey, dwFlags);

    if (!pbCipherText || !cbCipherText || !pcbSecretKey) return NTE_INVALID_PARAMETER;
    if (!(key = get_key(hKey))) return NTE_INVALID_HANDLE;
    if (!key->is_finalized) return NTE_BAD_KEY_STATE;
    if (dwFlags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (key->alg->dwClass != BCRYPT_KEY_ENCAPSULATION_INTERFACE) return NTE_NOT_SUPPORTED;

    status = BCryptDecapsulate(key->bcrypt_key, pbCipherText, cbCipherText,
                               pbSecretKey, cbSecretKey, pcbSecretKey, 0);
    return ncrypt_map_ntstatus(status);
}

SECURITY_STATUS WINAPI NCryptNotifyChangeKey(NCRYPT_PROV_HANDLE hProvider, HANDLE *phEvent, DWORD dwFlags)
{
    struct provider *prov;

    TRACE("(%#Ix, %p, %#lx)\n", hProvider, phEvent, dwFlags);

    if (!(prov = get_provider(hProvider))) return NTE_INVALID_HANDLE;
    if (!phEvent) return NTE_INVALID_PARAMETER;
    if (dwFlags & ~(NCRYPT_REGISTER_NOTIFY_FLAG | NCRYPT_UNREGISTER_NOTIFY_FLAG | NCRYPT_MACHINE_KEY_FLAG))
        return NTE_BAD_FLAGS;

    if (dwFlags & NCRYPT_UNREGISTER_NOTIFY_FLAG)
    {
        if (!*phEvent) return NTE_INVALID_PARAMETER;
        CloseHandle(*phEvent);
        *phEvent = NULL;
        return ERROR_SUCCESS;
    }

    if (dwFlags & NCRYPT_REGISTER_NOTIFY_FLAG)
    {
        HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (!ev) return NTE_NO_MEMORY;
        *phEvent = ev;
        return ERROR_SUCCESS;
    }

    return NTE_BAD_FLAGS;
}

SECURITY_STATUS WINAPI NCryptTranslateHandle(NCRYPT_PROV_HANDLE *phProvider, NCRYPT_KEY_HANDLE *phKey,
                                             ULONG_PTR hLegacyProv, NCRYPT_KEY_HANDLE hKey2,
                                             DWORD dwLegacyKeySpec, DWORD dwFlags)
{
    FIXME("(%p, %p, %#Ix, %#Ix, %#lx, %#lx): stub\n", phProvider, phKey, hLegacyProv, hKey2, dwLegacyKeySpec, dwFlags);
    if (!phProvider && !phKey) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptOpenKeyProtector(void **protector, LPCWSTR name, DWORD flags)
{
    FIXME("(%p, %s, %#lx): stub\n", protector, wine_dbgstr_w(name), flags);
    if (!protector) return NTE_INVALID_PARAMETER;
    *protector = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptCloseKeyProtector(void *protector)
{
    FIXME("(%p): stub\n", protector);
    if (!protector) return NTE_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptDuplicateKeyProtectorHandle(void *src, void **dst, DWORD flags)
{
    FIXME("(%p, %p, %#lx): stub\n", src, dst, flags);
    if (!src) return NTE_INVALID_HANDLE;
    if (!dst) return NTE_INVALID_PARAMETER;
    *dst = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptProtectKey(void *protector, NCRYPT_KEY_HANDLE key, BYTE *in, DWORD in_len,
                                        BYTE *out, DWORD out_len, DWORD *res_len, DWORD flags)
{
    FIXME("(%p, %#Ix, %p, %lu, %p, %lu, %p, %#lx): stub\n", protector, key, in, in_len, out, out_len, res_len, flags);
    if (!protector) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptUnprotectKey(void *protector, BYTE *in, DWORD in_len, BYTE *out, DWORD out_len,
                                          DWORD *res_len, DWORD flags)
{
    FIXME("(%p, %p, %lu, %p, %lu, %p, %#lx): stub\n", protector, in, in_len, out, out_len, res_len, flags);
    if (!protector) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptCreateClaim(NCRYPT_KEY_HANDLE subject, NCRYPT_KEY_HANDLE auth, DWORD claim_type,
                                         NCryptBufferDesc *params, BYTE *blob, DWORD blob_len, DWORD *res_len, DWORD flags)
{
    FIXME("(%#Ix, %#Ix, %lu, %p, %p, %lu, %p, %#lx): stub\n", subject, auth, claim_type, params, blob, blob_len, res_len, flags);
    if (!get_key(subject)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptVerifyClaim(NCRYPT_KEY_HANDLE subject, NCRYPT_KEY_HANDLE auth, DWORD claim_type,
                                         NCryptBufferDesc *params, BYTE *blob, DWORD blob_len,
                                         NCryptBufferDesc *output, DWORD flags)
{
    FIXME("(%#Ix, %#Ix, %lu, %p, %p, %lu, %p, %#lx): stub\n", subject, auth, claim_type, params, blob, blob_len, output, flags);
    if (!get_key(subject)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI NCryptSetAuditingInterface(void *iface)
{
    FIXME("(%p): stub\n", iface);
    if (!iface) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI GetKeyStorageInterface(LPCWSTR provider, void **table, DWORD flags)
{
    FIXME("(%s, %p, %#lx): stub\n", wine_dbgstr_w(provider), table, flags);
    if (!table) return NTE_INVALID_PARAMETER;
    *table = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI GetSChannelInterface(LPCWSTR provider, void **table, DWORD flags)
{
    FIXME("(%s, %p, %#lx): stub\n", wine_dbgstr_w(provider), table, flags);
    if (!table) return NTE_INVALID_PARAMETER;
    *table = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI GetIsolationServerInterface(LPCWSTR provider, void **table, DWORD flags)
{
    FIXME("(%s, %p, %#lx): stub\n", wine_dbgstr_w(provider), table, flags);
    if (!table) return NTE_INVALID_PARAMETER;
    *table = NULL;
    return NTE_NOT_SUPPORTED;
}

/* Schannel SSL protocol provider APIs */
#define SSL_PROVIDER_MAGIC 0x53534c50

struct ssl_provider
{
    DWORD magic;
    LONG  refcount;
};

static struct ssl_provider *get_ssl_provider(NCRYPT_PROV_HANDLE h)
{
    struct ssl_provider *p = (struct ssl_provider *)h;
    if (!p || p->magic != SSL_PROVIDER_MAGIC) return NULL;
    return p;
}

static const NCRYPT_SSL_CIPHER_SUITE default_ssl_suites[] =
{
    { 0x00000800, 0x1302, 0x1302, L"TLS_AES_256_GCM_SHA384", L"AES", 256, 16, L"SHA384", 384, L"", 0, 0, L"", 0 },
    { 0x00000800, 0x1301, 0x1301, L"TLS_AES_128_GCM_SHA256", L"AES", 128, 16, L"SHA256", 256, L"", 0, 0, L"", 0 },
    { 0x00000800, 0x1303, 0x1303, L"TLS_CHACHA20_POLY1305_SHA256", L"CHACHA20_POLY1305", 256, 1, L"SHA256", 256, L"", 0, 0, L"", 0 },
    { 0x00000303, 0xc030, 0xc030, L"TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384", L"AES", 256, 16, L"SHA384", 384, L"ECDH", 256, 521, L"RSA", 1 },
    { 0x00000303, 0xc02f, 0xc02f, L"TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256", L"AES", 128, 16, L"SHA256", 256, L"ECDH", 256, 521, L"RSA", 1 },
    { 0x00000303, 0xc02c, 0xc02c, L"TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384", L"AES", 256, 16, L"SHA384", 384, L"ECDH", 256, 521, L"ECDSA", 0 },
    { 0x00000303, 0xc02b, 0xc02b, L"TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256", L"AES", 128, 16, L"SHA256", 256, L"ECDH", 256, 521, L"ECDSA", 0 },
};

SECURITY_STATUS WINAPI SslOpenProvider(NCRYPT_PROV_HANDLE *phSslProvider, LPCWSTR pszProviderName, DWORD dwFlags)
{
    struct ssl_provider *p;

    TRACE("(%p, %s, %#lx)\n", phSslProvider, wine_dbgstr_w(pszProviderName), dwFlags);

    if (!phSslProvider) return NTE_INVALID_PARAMETER;
    if (dwFlags) return NTE_BAD_FLAGS;
    if (pszProviderName && wcscmp(pszProviderName, MS_SCHANNEL_PROVIDER))
        return NTE_PROV_DLL_NOT_FOUND;

    if (!(p = calloc(1, sizeof(*p)))) return NTE_NO_MEMORY;
    p->magic = SSL_PROVIDER_MAGIC;
    p->refcount = 1;
    *phSslProvider = (NCRYPT_PROV_HANDLE)p;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslFreeBuffer(PVOID pvInput)
{
    free(pvInput);
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslFreeObject(NCRYPT_HANDLE hObject, DWORD dwFlags)
{
    struct ssl_provider *p = get_ssl_provider(hObject);

    TRACE("(%#Ix, %#lx)\n", hObject, dwFlags);

    if (dwFlags) return NTE_BAD_FLAGS;
    if (!p) return NTE_INVALID_HANDLE;

    if (!InterlockedDecrement(&p->refcount))
    {
        p->magic = 0;
        free(p);
    }
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslIncrementProviderReferenceCount(NCRYPT_PROV_HANDLE hSslProvider)
{
    struct ssl_provider *p = get_ssl_provider(hSslProvider);
    if (!p) return NTE_INVALID_HANDLE;
    InterlockedIncrement(&p->refcount);
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslDecrementProviderReferenceCount(NCRYPT_PROV_HANDLE hSslProvider)
{
    return SslFreeObject(hSslProvider, 0);
}

SECURITY_STATUS WINAPI SslEnumProtocolProviders(DWORD *pdwProviderCount, NCryptProviderName **ppProviderList, DWORD dwFlags)
{
    static const WCHAR prov_name[] = MS_SCHANNEL_PROVIDER;
    static const WCHAR prov_comment[] = L"";
    SIZE_T total;
    BYTE *buf;
    NCryptProviderName *list;

    TRACE("(%p, %p, %#lx)\n", pdwProviderCount, ppProviderList, dwFlags);

    if (!pdwProviderCount || !ppProviderList) return NTE_INVALID_PARAMETER;
    if (dwFlags) return NTE_BAD_FLAGS;

    total = sizeof(*list) + sizeof(prov_name) + sizeof(prov_comment);
    if (!(buf = calloc(1, total))) return NTE_NO_MEMORY;

    list = (NCryptProviderName *)buf;
    list->pszName = (LPWSTR)(buf + sizeof(*list));
    memcpy(list->pszName, prov_name, sizeof(prov_name));
    list->pszComment = (LPWSTR)(buf + sizeof(*list) + sizeof(prov_name));
    memcpy(list->pszComment, prov_comment, sizeof(prov_comment));

    *pdwProviderCount = 1;
    *ppProviderList = list;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslEnumCipherSuites(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPrivateKey,
                                           NCRYPT_SSL_CIPHER_SUITE **ppCipherSuite, PVOID *ppEnumState, DWORD dwFlags)
{
    ULONG_PTR idx;
    NCRYPT_SSL_CIPHER_SUITE *suite;

    TRACE("(%#Ix, %#Ix, %p, %p, %#lx)\n", hSslProvider, hPrivateKey, ppCipherSuite, ppEnumState, dwFlags);

    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!ppCipherSuite || !ppEnumState) return NTE_INVALID_PARAMETER;

    idx = (ULONG_PTR)*ppEnumState;
    if (idx >= ARRAY_SIZE(default_ssl_suites))
    {
        *ppCipherSuite = NULL;
        return NTE_NO_MORE_ITEMS;
    }

    if (!(suite = malloc(sizeof(*suite)))) return NTE_NO_MEMORY;
    *suite = default_ssl_suites[idx];
    *ppCipherSuite = suite;
    *ppEnumState = (PVOID)(idx + 1);
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslEnumCipherSuitesEx(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPrivateKey,
                                             NCRYPT_SSL_CIPHER_SUITE **ppCipherSuite, PVOID *ppEnumState, DWORD dwFlags)
{
    return SslEnumCipherSuites(hSslProvider, hPrivateKey, ppCipherSuite, ppEnumState, dwFlags);
}

SECURITY_STATUS WINAPI SslLookupCipherSuiteInfo(NCRYPT_PROV_HANDLE hSslProvider, DWORD dwProtocol,
                                                DWORD dwCipherSuite, DWORD dwKeyType,
                                                NCRYPT_SSL_CIPHER_SUITE *pCipherSuite, DWORD dwFlags)
{
    SIZE_T i;

    TRACE("(%#Ix, %#lx, %#lx, %#lx, %p, %#lx)\n", hSslProvider, dwProtocol, dwCipherSuite, dwKeyType, pCipherSuite, dwFlags);

    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pCipherSuite) return NTE_INVALID_PARAMETER;

    for (i = 0; i < ARRAY_SIZE(default_ssl_suites); i++)
    {
        if (default_ssl_suites[i].dwCipherSuite == dwCipherSuite &&
            (!dwProtocol || default_ssl_suites[i].dwProtocol == dwProtocol))
        {
            *pCipherSuite = default_ssl_suites[i];
            return ERROR_SUCCESS;
        }
    }
    return NTE_NOT_FOUND;
}

SECURITY_STATUS WINAPI SslLookupCipherLengths(NCRYPT_PROV_HANDLE hSslProvider, DWORD dwProtocol, DWORD dwCipherSuite,
                                              DWORD dwKeyType, NCRYPT_SSL_CIPHER_LENGTHS *pCipherLengths,
                                              DWORD cbCipherLengths, DWORD dwFlags)
{
    TRACE("(%#Ix, %#lx, %#lx, %#lx, %p, %lu, %#lx)\n", hSslProvider, dwProtocol, dwCipherSuite, dwKeyType, pCipherLengths, cbCipherLengths, dwFlags);

    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pCipherLengths || cbCipherLengths < sizeof(*pCipherLengths)) return NTE_INVALID_PARAMETER;

    memset(pCipherLengths, 0, sizeof(*pCipherLengths));
    pCipherLengths->cbLength = sizeof(*pCipherLengths);
    pCipherLengths->dwHeaderLen = 5;
    pCipherLengths->dwFixedTrailerLen = 16;
    pCipherLengths->dwMaxVariableTrailerLen = 0;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslGetCipherSuitePRFHashAlgorithm(NCRYPT_PROV_HANDLE hSslProvider, DWORD dwProtocol,
                                                         DWORD dwCipherSuite, DWORD dwKeyType,
                                                         WCHAR szPRFHash[NCRYPT_SSL_MAX_NAME_SIZE], DWORD dwFlags)
{
    SIZE_T i;

    TRACE("(%#Ix, %#lx, %#lx, %#lx, %p, %#lx)\n", hSslProvider, dwProtocol, dwCipherSuite, dwKeyType, szPRFHash, dwFlags);

    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!szPRFHash) return NTE_INVALID_PARAMETER;

    for (i = 0; i < ARRAY_SIZE(default_ssl_suites); i++)
    {
        if (default_ssl_suites[i].dwCipherSuite == dwCipherSuite)
        {
            wcscpy(szPRFHash, default_ssl_suites[i].szHash);
            return ERROR_SUCCESS;
        }
    }
    wcscpy(szPRFHash, L"SHA256");
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI SslGetProviderProperty(NCRYPT_PROV_HANDLE hSslProvider, LPCWSTR pszProperty,
                                              PBYTE *ppbOutput, DWORD *pcbOutput, PVOID *ppEnumState, DWORD dwFlags)
{
    FIXME("(%#Ix, %s, %p, %p, %p, %#lx): stub\n", hSslProvider, wine_dbgstr_w(pszProperty), ppbOutput, pcbOutput, ppEnumState, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pszProperty || !ppbOutput || !pcbOutput) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslGetKeyProperty(NCRYPT_KEY_HANDLE hKey, LPCWSTR pszProperty, PBYTE *ppbOutput,
                                         DWORD *pcbOutput, DWORD dwFlags)
{
    FIXME("(%#Ix, %s, %p, %p, %#lx): stub\n", hKey, wine_dbgstr_w(pszProperty), ppbOutput, pcbOutput, dwFlags);
    if (!hKey) return NTE_INVALID_HANDLE;
    if (!pszProperty || !ppbOutput || !pcbOutput) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslEnumEccCurves(NCRYPT_PROV_HANDLE hSslProvider, DWORD *pdwCurveCount, void **ppCurveList, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %p, %#lx): stub\n", hSslProvider, pdwCurveCount, ppCurveList, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pdwCurveCount || !ppCurveList) return NTE_INVALID_PARAMETER;
    *pdwCurveCount = 0;
    *ppCurveList = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslEnumGroups(NCRYPT_PROV_HANDLE hSslProvider, DWORD *pdwGroupCount, void **ppGroupList, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %p, %#lx): stub\n", hSslProvider, pdwGroupCount, ppGroupList, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pdwGroupCount || !ppGroupList) return NTE_INVALID_PARAMETER;
    *pdwGroupCount = 0;
    *ppGroupList = NULL;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslChangeNotify(HANDLE hEvent, DWORD dwFlags)
{
    FIXME("(%p, %#lx): stub\n", hEvent, dwFlags);
    if (!hEvent) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslOpenPrivateKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE *phPrivateKey,
                                         void *pCertContext, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %p, %#lx): stub\n", hSslProvider, phPrivateKey, pCertContext, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!phPrivateKey) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslCreateHandshakeHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_HASH_HANDLE *phHandshakeHash,
                                              DWORD dwProtocol, DWORD dwCipherSuite, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %#lx, %#lx, %#lx): stub\n", hSslProvider, phHandshakeHash, dwProtocol, dwCipherSuite, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslHashHandshake(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_HASH_HANDLE hHandshakeHash,
                                        PBYTE pbInput, DWORD cbInput, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %#lx): stub\n", hSslProvider, hHandshakeHash, pbInput, cbInput, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslDuplicateTranscriptHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_HASH_HANDLE hHash,
                                                  NCRYPT_HASH_HANDLE *phNewHash, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %#lx): stub\n", hSslProvider, hHash, phNewHash, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslCreateClientAuthHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_HASH_HANDLE *phHandshakeHash,
                                               DWORD dwProtocol, DWORD dwCipherSuite, LPCWSTR pszHashAlgId, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %#lx, %#lx, %s, %#lx): stub\n", hSslProvider, phHandshakeHash, dwProtocol, dwCipherSuite, wine_dbgstr_w(pszHashAlgId), dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslComputeClientAuthHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                                NCRYPT_HASH_HANDLE hHandshakeHash, LPCWSTR pszAlgId,
                                                PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %s, %p, %lu, %p, %#lx): stub\n", hSslProvider, hMasterKey, hHandshakeHash, wine_dbgstr_w(pszAlgId), pbOutput, cbOutput, pcbResult, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslComputeEapKeyBlock(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                             PBYTE pbRandoms, DWORD cbRandoms, PBYTE pbOutput, DWORD cbOutput,
                                             DWORD *pcbResult, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %lu, %p, %#lx): stub\n", hSslProvider, hMasterKey, pbRandoms, cbRandoms, pbOutput, cbOutput, pcbResult, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslComputeFinishedHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                              NCRYPT_HASH_HANDLE hHandshakeHash, PBYTE pbOutput, DWORD cbOutput, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %lu, %#lx): stub\n", hSslProvider, hMasterKey, hHandshakeHash, pbOutput, cbOutput, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslComputeSessionHash(NCRYPT_PROV_HANDLE hSslProvider, DWORD dwProtocol, DWORD dwCipherSuite,
                                             NCRYPT_HASH_HANDLE hHandshakeHash, PBYTE pbOutput, DWORD cbOutput, DWORD dwFlags)
{
    FIXME("(%#Ix, %#lx, %#lx, %#Ix, %p, %lu, %#lx): stub\n", hSslProvider, dwProtocol, dwCipherSuite, hHandshakeHash, pbOutput, cbOutput, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslCreateEphemeralKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE *phEphemeralKey,
                                             DWORD dwProtocol, DWORD dwCipherSuite, DWORD dwKeyType, DWORD dwKeyBitLen,
                                             PBYTE pbParams, DWORD cbParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %#lx, %#lx, %#lx, %lu, %p, %lu, %#lx): stub\n", hSslProvider, phEphemeralKey, dwProtocol, dwCipherSuite, dwKeyType, dwKeyBitLen, pbParams, cbParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslEncryptPacket(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hKey, PBYTE pbInput, DWORD cbInput,
                                        PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult, ULONGLONG SequenceNumber,
                                        DWORD dwContentType, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %lu, %p, %I64u, %lu, %#lx): stub\n", hSslProvider, hKey, pbInput, cbInput, pbOutput, cbOutput, pcbResult, SequenceNumber, dwContentType, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslDecryptPacket(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hKey, PBYTE pbInput, DWORD cbInput,
                                        PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult, ULONGLONG SequenceNumber,
                                        DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %lu, %p, %I64u, %#lx): stub\n", hSslProvider, hKey, pbInput, cbInput, pbOutput, cbOutput, pcbResult, SequenceNumber, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExportKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hKey, LPCWSTR pszBlobType,
                                    PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %s, %p, %lu, %p, %#lx): stub\n", hSslProvider, hKey, wine_dbgstr_w(pszBlobType), pbOutput, cbOutput, pcbResult, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExportKeyingMaterial(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                               LPCSTR sLabel, PBYTE pbRandoms, DWORD cbRandoms,
                                               PBYTE pbContextValue, WORD cbContextValue, PBYTE pbOutput,
                                               DWORD cbOutput, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %s, %p, %lu, %p, %u, %p, %lu, %#lx): stub\n", hSslProvider, hMasterKey, wine_dbgstr_a(sLabel), pbRandoms, cbRandoms, pbContextValue, cbContextValue, pbOutput, cbOutput, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslGenerateMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPrivateKey,
                                            NCRYPT_KEY_HANDLE hPublicKey, NCRYPT_KEY_HANDLE *phMasterKey,
                                            DWORD dwProtocol, DWORD dwCipherSuite, NCryptBufferDesc *pParameterList,
                                            PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %#lx, %#lx, %p, %p, %lu, %p, %#lx): stub\n", hSslProvider, hPrivateKey, hPublicKey, phMasterKey, dwProtocol, dwCipherSuite, pParameterList, pbOutput, cbOutput, pcbResult, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslGeneratePreMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPublicKey,
                                               NCRYPT_KEY_HANDLE hPrivateKey, NCRYPT_KEY_HANDLE *phMasterKey,
                                               DWORD dwProtocol, DWORD dwCipherSuite, NCryptBufferDesc *pParameterList,
                                               PBYTE pbOutput, DWORD cbOutput, DWORD *pcbResult)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %#lx, %#lx, %p, %p, %lu, %p): stub\n", hSslProvider, hPublicKey, hPrivateKey, phMasterKey, dwProtocol, dwCipherSuite, pParameterList, pbOutput, cbOutput, pcbResult);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslGenerateSessionKeys(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                              NCRYPT_KEY_HANDLE *phReadKey, NCRYPT_KEY_HANDLE *phWriteKey,
                                              NCryptBufferDesc *pParameterList, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %p, %p, %#lx): stub\n", hSslProvider, hMasterKey, phReadKey, phWriteKey, pParameterList, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslImportKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE *phKey, LPCWSTR pszBlobType,
                                    PBYTE pbKeyBlob, DWORD cbKeyBlob, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %s, %p, %lu, %#lx): stub\n", hSslProvider, phKey, wine_dbgstr_w(pszBlobType), pbKeyBlob, cbKeyBlob, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslImportMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPrivateKey,
                                          NCRYPT_KEY_HANDLE *phMasterKey, DWORD dwProtocol, DWORD dwCipherSuite,
                                          NCryptBufferDesc *pParameterList, PBYTE pbEncryptedKey, DWORD cbEncryptedKey,
                                          DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %#lx, %#lx, %p, %p, %lu, %#lx): stub\n", hSslProvider, hPrivateKey, phMasterKey, dwProtocol, dwCipherSuite, pParameterList, pbEncryptedKey, cbEncryptedKey, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslSignHash(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPrivateKey, PBYTE pbHashValue,
                                   DWORD cbHashValue, PBYTE pbSignature, DWORD cbSignature, DWORD *pcbResult, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %lu, %p, %#lx): stub\n", hSslProvider, hPrivateKey, pbHashValue, cbHashValue, pbSignature, cbSignature, pcbResult, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslVerifySignature(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPublicKey, PBYTE pbHashValue,
                                          DWORD cbHashValue, PBYTE pbSignature, DWORD cbSignature, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %lu, %#lx): stub\n", hSslProvider, hPublicKey, pbHashValue, cbHashValue, pbSignature, cbSignature, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslCombineKeys(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hKey1, NCRYPT_KEY_HANDLE hKey2,
                                      NCRYPT_KEY_HANDLE *phOutKey, LPCWSTR pszAlg, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %s, %#lx): stub\n", hSslProvider, hKey1, hKey2, phOutKey, wine_dbgstr_w(pszAlg), dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslDeriveSessionTicketKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hResumptionKey,
                                                 PBYTE pbNonce, DWORD cbNonce, NCRYPT_KEY_HANDLE *phKey,
                                                 LPCWSTR pszHashAlg, PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %s, %p, %#lx): stub\n", hSslProvider, hResumptionKey, pbNonce, cbNonce, phKey, wine_dbgstr_w(pszHashAlg), pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandBinderKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hEarlyKey,
                                          NCRYPT_KEY_HANDLE *phBinderKey, LPCWSTR pszLabel, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %s, %#lx): stub\n", hSslProvider, hEarlyKey, phBinderKey, wine_dbgstr_w(pszLabel), dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandExporterMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                                  NCRYPT_HASH_HANDLE hHash, NCRYPT_KEY_HANDLE *phOutKey,
                                                  LPCWSTR pszLabel, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %s, %#lx): stub\n", hSslProvider, hMasterKey, hHash, phOutKey, wine_dbgstr_w(pszLabel), dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandNextGenTrafficKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hTrafficKey,
                                                  NCRYPT_KEY_HANDLE *phNextKey, PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %p, %#lx): stub\n", hSslProvider, hTrafficKey, phNextKey, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandPreSharedKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hResumptionKey,
                                             PBYTE pbNonce, DWORD cbNonce, NCRYPT_KEY_HANDLE *phPsk,
                                             PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %lu, %p, %p, %#lx): stub\n", hSslProvider, hResumptionKey, pbNonce, cbNonce, phPsk, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandResumptionMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hMasterKey,
                                                    NCRYPT_HASH_HANDLE hHash, NCRYPT_KEY_HANDLE *phOutKey,
                                                    PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %p, %#lx): stub\n", hSslProvider, hMasterKey, hHash, phOutKey, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandTrafficKeys(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hSecret,
                                            NCRYPT_HASH_HANDLE hHash, NCRYPT_KEY_HANDLE *phClientKey,
                                            NCRYPT_KEY_HANDLE *phServerKey, PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %p, %p, %#lx): stub\n", hSslProvider, hSecret, hHash, phClientKey, phServerKey, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExpandWriteKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hTrafficKey,
                                         NCRYPT_KEY_HANDLE *phWriteKey, PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %p, %#lx): stub\n", hSslProvider, hTrafficKey, phWriteKey, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExtractEarlyKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hPsk,
                                          NCRYPT_KEY_HANDLE *phEarlyKey, DWORD dwProtocol, DWORD dwCipherSuite,
                                          PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %#lx, %#lx, %p, %#lx): stub\n", hSslProvider, hPsk, phEarlyKey, dwProtocol, dwCipherSuite, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExtractHandshakeKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hEarlyKey,
                                              NCRYPT_KEY_HANDLE hSharedSecret, NCRYPT_KEY_HANDLE *phHandshakeKey,
                                              DWORD dwProtocol, DWORD dwCipherSuite, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %#Ix, %p, %#lx, %#lx, %#lx): stub\n", hSslProvider, hEarlyKey, hSharedSecret, phHandshakeKey, dwProtocol, dwCipherSuite, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslExtractMasterKey(NCRYPT_PROV_HANDLE hSslProvider, NCRYPT_KEY_HANDLE hHandshakeKey,
                                           NCRYPT_KEY_HANDLE *phMasterKey, PVOID pParams, DWORD dwFlags)
{
    FIXME("(%#Ix, %#Ix, %p, %p, %#lx): stub\n", hSslProvider, hHandshakeKey, phMasterKey, pParams, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslGetSessionTicketProtectionHeaderSize(NCRYPT_PROV_HANDLE hSslProvider, PVOID pParams,
                                                               DWORD *pcbHeader, DWORD dwFlags)
{
    FIXME("(%#Ix, %p, %p, %#lx): stub\n", hSslProvider, pParams, pcbHeader, dwFlags);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    if (!pcbHeader) return NTE_INVALID_PARAMETER;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslProtectSessionTicket(NCRYPT_PROV_HANDLE hSslProvider, PVOID pParams, PBYTE pbIn, DWORD cbIn,
                                               PBYTE pbOut, DWORD cbOut, DWORD *pcbResult)
{
    FIXME("(%#Ix, %p, %p, %lu, %p, %lu, %p): stub\n", hSslProvider, pParams, pbIn, cbIn, pbOut, cbOut, pcbResult);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}

SECURITY_STATUS WINAPI SslUnprotectSessionTicket(NCRYPT_PROV_HANDLE hSslProvider, PVOID pParams, PBYTE pbIn, DWORD cbIn,
                                                 PBYTE pbOut, DWORD cbOut, DWORD *pcbResult)
{
    FIXME("(%#Ix, %p, %p, %lu, %p, %lu, %p): stub\n", hSslProvider, pParams, pbIn, cbIn, pbOut, cbOut, pcbResult);
    if (!get_ssl_provider(hSslProvider)) return NTE_INVALID_HANDLE;
    return NTE_NOT_SUPPORTED;
}
