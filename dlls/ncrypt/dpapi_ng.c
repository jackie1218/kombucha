/*
 * DPAPI-NG (CNG Data Protection API) implementation for ncrypt.dll
 *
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
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winreg.h"
#include "sddl.h"
#include "bcrypt.h"
#include "ncrypt.h"
#include "ncryptprotect.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ncrypt);

extern SECURITY_STATUS ncrypt_map_ntstatus(NTSTATUS status);

#define MAGIC_DESCRIPTOR  0x4e445343u /* 'NDSC' */
#define MAGIC_STREAM      0x4e535452u /* 'NSTR' */

#define MAX_OR_CLAUSES    8
#define MAX_AND_RULES     8
#define MAX_HEADER_BYTES  0x7ffffff0u
#define STREAM_CHUNK_SIZE 4096u
#define MAX_BCRYPT_CHUNK  0x10000000u

static const WCHAR named_desc_subkey[] = L"Software\\Microsoft\\Cryptography\\NProtect\\NamedDescriptors";
static const WCHAR local_key_subkey[]  = L"Software\\Microsoft\\Cryptography\\NProtect\\LocalKey";

/* DER OID value bytes (without tag/len) */
static const BYTE oid_enveloped_data[] = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x07,0x03 }; /* 1.2.840.113549.1.7.3 */
static const BYTE oid_data[]           = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x07,0x01 }; /* 1.2.840.113549.1.7.1 */
static const BYTE oid_aes256_gcm[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2e }; /* 2.16.840.1.101.3.4.1.46 */
static const BYTE oid_aes192_gcm[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x1a }; /* 2.16.840.1.101.3.4.1.26 */
static const BYTE oid_aes128_gcm[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x06 }; /* 2.16.840.1.101.3.4.1.6 */
static const BYTE oid_aes256_wrap[]    = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2d }; /* 2.16.840.1.101.3.4.1.45 */
static const BYTE oid_aes256_cbc[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2a }; /* 2.16.840.1.101.3.4.1.42 */
static const BYTE oid_aes192_cbc[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x16 }; /* 2.16.840.1.101.3.4.1.22 */
static const BYTE oid_aes128_cbc[]     = { 0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x02 }; /* 2.16.840.1.101.3.4.1.2 */
static const BYTE oid_3des_cbc[]       = { 0x2a,0x86,0x48,0x86,0xf7,0x0d,0x03,0x07 };      /* 1.2.840.113549.3.7 */
static const BYTE oid_des_cbc[]        = { 0x2b,0x0e,0x03,0x02,0x07 };                     /* 1.3.14.3.2.7 */
static const BYTE oid_dpaping_and[]    = { 0x2b,0x06,0x01,0x04,0x01,0x82,0x37,0x4a,0x01,0x04 }; /* 1.3.6.1.4.1.311.74.1.4 */
static const BYTE oid_dpaping_single[] = { 0x2b,0x06,0x01,0x04,0x01,0x82,0x37,0x4a,0x01,0x05 }; /* 1.3.6.1.4.1.311.74.1.5 */

struct dpapi_rule
{
    WCHAR *type;
    WCHAR *value;
};

struct dpapi_clause
{
    DWORD             num_rules;
    struct dpapi_rule rules[MAX_AND_RULES];
};

struct protection_descriptor
{
    DWORD               magic;
    DWORD               num_clauses;
    struct dpapi_clause clauses[MAX_OR_CLAUSES];
};

/* Dynamic byte buffer */
struct byte_buf
{
    BYTE  *data;
    SIZE_T len;
    SIZE_T cap;
};

static BOOL buf_reserve(struct byte_buf *b, SIZE_T extra)
{
    SIZE_T need = b->len + extra;
    SIZE_T new_cap;
    BYTE *tmp;

    if (need < b->len) return FALSE;
    if (need <= b->cap) return TRUE;
    new_cap = b->cap ? b->cap : 256;
    while (new_cap < need)
    {
        if (new_cap > ((SIZE_T)-1) / 2) { new_cap = need; break; }
        new_cap *= 2;
    }
    tmp = realloc(b->data, new_cap);
    if (!tmp) return FALSE;
    b->data = tmp;
    b->cap = new_cap;
    return TRUE;
}

static BOOL buf_append(struct byte_buf *b, const void *src, SIZE_T len)
{
    if (!len) return TRUE;
    if (!buf_reserve(b, len)) return FALSE;
    memcpy(b->data + b->len, src, len);
    b->len += len;
    return TRUE;
}

static BOOL buf_append_byte(struct byte_buf *b, BYTE v)
{
    return buf_append(b, &v, 1);
}

static void buf_free(struct byte_buf *b)
{
    if (b->data) SecureZeroMemory(b->data, b->cap);
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

/* ASN.1 DER encoding helpers */
static BOOL der_append_len(struct byte_buf *b, SIZE_T len)
{
    if ((ULONGLONG)len > 0xffffffffu)
        return FALSE;
    if (len < 0x80)
        return buf_append_byte(b, (BYTE)len);
    if (len <= 0xff)
    {
        BYTE tmp[2] = { 0x81, (BYTE)len };
        return buf_append(b, tmp, 2);
    }
    if (len <= 0xffff)
    {
        BYTE tmp[3] = { 0x82, (BYTE)(len >> 8), (BYTE)len };
        return buf_append(b, tmp, 3);
    }
    if (len <= 0xffffff)
    {
        BYTE tmp[4] = { 0x83, (BYTE)(len >> 16), (BYTE)(len >> 8), (BYTE)len };
        return buf_append(b, tmp, 4);
    }
    {
        BYTE tmp[5] = { 0x84, (BYTE)(len >> 24), (BYTE)(len >> 16), (BYTE)(len >> 8), (BYTE)len };
        return buf_append(b, tmp, 5);
    }
}

static BOOL der_append_tlv(struct byte_buf *b, BYTE tag, const void *val, SIZE_T len)
{
    return buf_append_byte(b, tag) && der_append_len(b, len) && buf_append(b, val, len);
}

static BOOL der_wrap(BYTE tag, const struct byte_buf *inner, struct byte_buf *out)
{
    return der_append_tlv(out, tag, inner->data, inner->len);
}

static BOOL der_append_utf8_from_wstr(struct byte_buf *b, const WCHAR *wstr)
{
    int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
    char *utf8;
    BOOL ok;
    if (utf8_len <= 0) return FALSE;
    utf8 = malloc(utf8_len);
    if (!utf8) return FALSE;
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, utf8, utf8_len, NULL, NULL);
    ok = der_append_tlv(b, 0x0c /* UTF8String */, utf8, (SIZE_T)(utf8_len - 1));
    free(utf8);
    return ok;
}

static WCHAR *wstr_from_utf8(const BYTE *data, SIZE_T len)
{
    int wlen;
    WCHAR *out;
    if (!len) return wcsdup(L"");
    if (len > (SIZE_T)0x7fffffff) return NULL;
    wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)len, NULL, 0);
    if (wlen <= 0 || (SIZE_T)wlen >= (~(SIZE_T)0) / sizeof(WCHAR)) return NULL;
    out = malloc(((SIZE_T)wlen + 1) * sizeof(WCHAR));
    if (!out) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)len, out, wlen);
    out[wlen] = 0;
    return out;
}

/* ASN.1 BER/DER TLV header parser */
enum tlv_status
{
    TLV_OK = 0,
    TLV_NEED_MORE = 1,
    TLV_BAD = 2,
};

struct tlv_hdr
{
    BYTE   tag;
    BOOL   indefinite;
    SIZE_T val_len;
    SIZE_T hdr_len;
};

static enum tlv_status parse_tlv_hdr(const BYTE *buf, SIZE_T avail, struct tlv_hdr *out)
{
    BYTE len_byte;
    SIZE_T nbytes, i, val_len = 0;

    if (avail < 2) return TLV_NEED_MORE;
    out->tag = buf[0];
    len_byte = buf[1];
    if (len_byte == 0x80)
    {
        if (!(out->tag & 0x20)) return TLV_BAD; /* primitive cannot be indefinite */
        out->indefinite = TRUE;
        out->val_len = 0;
        out->hdr_len = 2;
        return TLV_OK;
    }
    if ((len_byte & 0x80) == 0)
    {
        out->indefinite = FALSE;
        out->val_len = len_byte;
        out->hdr_len = 2;
        return TLV_OK;
    }
    nbytes = len_byte & 0x7f;
    if (nbytes == 0 || nbytes > 4) return TLV_BAD;
    if (avail < 2 + nbytes) return TLV_NEED_MORE;
    for (i = 0; i < nbytes; i++)
        val_len = (val_len << 8) | buf[2 + i];
    out->indefinite = FALSE;
    out->val_len = val_len;
    out->hdr_len = 2 + nbytes;
    return TLV_OK;
}

static enum tlv_status parse_tlv_definite(const BYTE *buf, SIZE_T avail, BYTE expected_tag,
                                          const BYTE **val_out, SIZE_T *len_out, SIZE_T *consumed_out)
{
    struct tlv_hdr h;
    enum tlv_status st = parse_tlv_hdr(buf, avail, &h);
    if (st != TLV_OK) return st;
    if (h.tag != expected_tag || h.indefinite) return TLV_BAD;
    if (h.val_len > avail - h.hdr_len) return TLV_NEED_MORE;
    if (val_out) *val_out = buf + h.hdr_len;
    if (len_out) *len_out = h.val_len;
    if (consumed_out) *consumed_out = h.hdr_len + h.val_len;
    return TLV_OK;
}

/* Allocator helper */
static SECURITY_STATUS validate_alloc_para(const NCRYPT_ALLOC_PARA *para, BOOL require_free)
{
    if (!para) return ERROR_SUCCESS;
    if (para->cbSize != sizeof(NCRYPT_ALLOC_PARA) || !para->pfnAlloc)
        return NTE_INVALID_PARAMETER;
    if (require_free && !para->pfnFree)
        return NTE_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

static void *alloc_with_para(const NCRYPT_ALLOC_PARA *para, SIZE_T size)
{
    if (para && para->pfnAlloc) return para->pfnAlloc(size);
    return LocalAlloc(LPTR, size);
}

static void free_with_para(const NCRYPT_ALLOC_PARA *para, void *ptr)
{
    if (!ptr) return;
    if (para && para->pfnFree) para->pfnFree(ptr);
    else LocalFree(ptr);
}

/* Descriptor object lifecycle */
static struct protection_descriptor *get_descriptor(NCRYPT_DESCRIPTOR_HANDLE h)
{
    struct protection_descriptor *d = (struct protection_descriptor *)h;
    if (!d || d->magic != MAGIC_DESCRIPTOR) return NULL;
    return d;
}

static void free_descriptor(struct protection_descriptor *d)
{
    DWORD c, r;
    if (!d) return;
    d->magic = 0;
    for (c = 0; c < d->num_clauses; c++)
    {
        for (r = 0; r < d->clauses[c].num_rules; r++)
        {
            free(d->clauses[c].rules[r].type);
            free(d->clauses[c].rules[r].value);
        }
    }
    free(d);
}

static WCHAR *wcsndup_local(const WCHAR *s, SIZE_T len)
{
    WCHAR *out = malloc((len + 1) * sizeof(WCHAR));
    if (!out) return NULL;
    if (len) memcpy(out, s, len * sizeof(WCHAR));
    out[len] = 0;
    return out;
}

static SECURITY_STATUS validate_rule_protector(const WCHAR *type, const WCHAR *value)
{
    if (!wcsicmp(type, L"LOCAL"))
    {
        if (!wcsicmp(value, L"user") || !wcsicmp(value, L"machine"))
            return ERROR_SUCCESS;
        return NTE_BAD_DATA;
    }
    if (!wcsicmp(type, L"SID"))
    {
        if (value[0] == 'S' && value[1] == '-')
            return ERROR_SUCCESS;
        return NTE_BAD_DATA;
    }
    if (!wcsicmp(type, L"CERTIFICATE"))
        return ERROR_SUCCESS;
    return NTE_NOT_FOUND;
}

static SECURITY_STATUS parse_descriptor_string(const WCHAR *str, BOOL validate_protectors,
                                               struct protection_descriptor **out_desc)
{
    struct protection_descriptor *d;
    const WCHAR *p = str;
    DWORD clause_idx = 0, rule_idx = 0, cert_count = 0;

    if (!str || !*str) return NTE_INVALID_PARAMETER;

    d = calloc(1, sizeof(*d));
    if (!d) return NTE_NO_MEMORY;
    d->magic = MAGIC_DESCRIPTOR;

    for (;;)
    {
        const WCHAR *type_start, *type_end, *val_start, *val_end;
        WCHAR *type_str, *val_str;
        SECURITY_STATUS st;

        while (*p == ' ') p++;
        if (!*p) { free_descriptor(d); return NTE_BAD_DATA; }

        /* Parse rule type */
        type_start = p;
        while (*p && *p != ' ' && *p != '=')
        {
            if (*p == '"') { free_descriptor(d); return NTE_BAD_DATA; }
            p++;
        }
        type_end = p;
        if (type_end == type_start) { free_descriptor(d); return NTE_BAD_DATA; }

        while (*p == ' ') p++;
        if (*p != '=') { free_descriptor(d); return NTE_BAD_DATA; }
        p++; /* skip '=' */

        while (*p == ' ') p++;
        if (!*p) { free_descriptor(d); return NTE_BAD_DATA; }

        /* Parse rule value */
        if (*p == '"')
        {
            p++;
            val_start = p;
            while (*p && *p != '"') p++;
            if (*p != '"') { free_descriptor(d); return NTE_BAD_DATA; }
            val_end = p;
            p++; /* skip closing '"' */
            if (*p && *p != ' ') { free_descriptor(d); return NTE_BAD_DATA; }
        }
        else
        {
            val_start = p;
            while (*p && *p != ' ')
            {
                if (*p == '"') { free_descriptor(d); return NTE_BAD_DATA; }
                p++;
            }
            val_end = p;
            if (val_end == val_start) { free_descriptor(d); return NTE_BAD_DATA; }
        }

        type_str = wcsndup_local(type_start, (SIZE_T)(type_end - type_start));
        val_str  = wcsndup_local(val_start, (SIZE_T)(val_end - val_start));
        if (!type_str || !val_str)
        {
            free(type_str);
            free(val_str);
            free_descriptor(d);
            return NTE_NO_MEMORY;
        }

        if (!wcsicmp(type_str, L"CERTIFICATE"))
        {
            cert_count++;
            if (cert_count > 1)
            {
                free(type_str);
                free(val_str);
                free_descriptor(d);
                return NTE_NOT_SUPPORTED;
            }
        }

        if (validate_protectors)
        {
            st = validate_rule_protector(type_str, val_str);
            if (st != ERROR_SUCCESS)
            {
                free(type_str);
                free(val_str);
                free_descriptor(d);
                return st;
            }
        }

        if (rule_idx >= MAX_AND_RULES)
        {
            free(type_str);
            free(val_str);
            free_descriptor(d);
            return NTE_BAD_DATA;
        }

        d->clauses[clause_idx].rules[rule_idx].type  = type_str;
        d->clauses[clause_idx].rules[rule_idx].value = val_str;
        rule_idx++;
        d->clauses[clause_idx].num_rules = rule_idx;
        d->num_clauses = clause_idx + 1;

        while (*p == ' ') p++;
        if (!*p) break;

        /* Parse boolean operator: must be exact ASCII uppercase "AND" or "OR" */
        {
            const WCHAR *op_start = p;
            SIZE_T op_len;
            while (*p && *p != ' ') p++;
            op_len = (SIZE_T)(p - op_start);
            if (op_len == 3 && !wcsncmp(op_start, L"AND", 3))
            {
                if (rule_idx >= MAX_AND_RULES) { free_descriptor(d); return NTE_BAD_DATA; }
            }
            else if (op_len == 2 && !wcsncmp(op_start, L"OR", 2))
            {
                clause_idx++;
                rule_idx = 0;
                if (clause_idx >= MAX_OR_CLAUSES) { free_descriptor(d); return NTE_BAD_DATA; }
            }
            else
            {
                free_descriptor(d);
                return NTE_BAD_DATA;
            }
        }
    }

    if (out_desc) *out_desc = d;
    else free_descriptor(d);
    return ERROR_SUCCESS;
}

/* Local master key management (HKCU for LOCAL=user, HKLM for LOCAL=machine) */
static CRITICAL_SECTION dpapi_key_cs;
static CRITICAL_SECTION_DEBUG dpapi_key_cs_debug =
{
    0, 0, &dpapi_key_cs,
    { &dpapi_key_cs_debug.ProcessLocksList, &dpapi_key_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": dpapi_key_cs") }
};
static CRITICAL_SECTION dpapi_key_cs = { &dpapi_key_cs_debug, -1, 0, 0, 0, 0 };

static BOOL fallback_user_init, fallback_machine_init;
static BYTE fallback_user_key[32], fallback_machine_key[32];

static SECURITY_STATUS get_local_master_key(BOOL is_machine, BYTE key_out[32])
{
    HKEY root = is_machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY hkey = NULL;
    DWORD type = 0, size = 32;
    LONG rc;

    EnterCriticalSection(&dpapi_key_cs);

    rc = RegOpenKeyExW(root, local_key_subkey, 0, KEY_QUERY_VALUE, &hkey);
    if (rc == ERROR_SUCCESS)
    {
        rc = RegQueryValueExW(hkey, L"MasterKey", NULL, &type, key_out, &size);
        RegCloseKey(hkey);
        if (rc == ERROR_SUCCESS && type == REG_BINARY && size == 32)
        {
            LeaveCriticalSection(&dpapi_key_cs);
            return ERROR_SUCCESS;
        }
    }

    if (is_machine && fallback_machine_init)
    {
        memcpy(key_out, fallback_machine_key, 32);
        LeaveCriticalSection(&dpapi_key_cs);
        return ERROR_SUCCESS;
    }
    if (!is_machine && fallback_user_init)
    {
        memcpy(key_out, fallback_user_key, 32);
        LeaveCriticalSection(&dpapi_key_cs);
        return ERROR_SUCCESS;
    }

    if (BCryptGenRandom(NULL, key_out, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS)
    {
        LeaveCriticalSection(&dpapi_key_cs);
        return NTE_INTERNAL_ERROR;
    }

    rc = RegCreateKeyExW(root, local_key_subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
    if (rc == ERROR_SUCCESS)
    {
        RegSetValueExW(hkey, L"MasterKey", 0, REG_BINARY, key_out, 32);
        RegCloseKey(hkey);
    }

    if (is_machine)
    {
        memcpy(fallback_machine_key, key_out, 32);
        fallback_machine_init = TRUE;
    }
    else
    {
        memcpy(fallback_user_key, key_out, 32);
        fallback_user_init = TRUE;
    }

    LeaveCriticalSection(&dpapi_key_cs);
    return ERROR_SUCCESS;
}

static BOOL sid_matches_current_user(const WCHAR *sid_str)
{
    HANDLE token = NULL;
    BYTE buf[256];
    DWORD len = sizeof(buf);
    TOKEN_USER *tu = (TOKEN_USER *)buf;
    WCHAR *cur_sid = NULL;
    BOOL match = FALSE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return FALSE;
    if (GetTokenInformation(token, TokenUser, tu, len, &len) &&
        ConvertSidToStringSidW(tu->User.Sid, &cur_sid))
    {
        match = !wcsicmp(cur_sid, sid_str);
        LocalFree(cur_sid);
    }
    CloseHandle(token);
    return match;
}

static SECURITY_STATUS aes_gcm_oneshot(const BYTE *key_bytes, ULONG key_len,
                                       const BYTE *nonce, ULONG nonce_len,
                                       const BYTE *aad, ULONG aad_len,
                                       const BYTE *in, ULONG in_len,
                                       BYTE *out, BYTE *tag, ULONG tag_len,
                                       BOOL encrypt)
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BYTE dummy = 0;
    ULONG out_len = 0;
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (status != STATUS_SUCCESS) return ncrypt_map_ntstatus(status);
    status = BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_GCM,
                               sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    if (status == STATUS_SUCCESS)
        status = BCryptGenerateSymmetricKey(alg, &key, NULL, 0, (UCHAR *)key_bytes, key_len, 0);
    if (status == STATUS_SUCCESS)
    {
        memset(&info, 0, sizeof(info));
        info.cbSize = sizeof(info);
        info.dwInfoVersion = BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION;
        info.pbNonce = (UCHAR *)nonce;
        info.cbNonce = nonce_len;
        info.pbAuthData = (UCHAR *)aad;
        info.cbAuthData = aad_len;
        info.pbTag = tag;
        info.cbTag = tag_len;

        if (encrypt)
            status = BCryptEncrypt(key, (UCHAR *)(in_len ? in : NULL), in_len, &info, NULL, 0,
                                   in_len ? out : &dummy, in_len, &out_len, 0);
        else
            status = BCryptDecrypt(key, (UCHAR *)(in_len ? in : NULL), in_len, &info, NULL, 0,
                                   in_len ? out : &dummy, in_len, &out_len, 0);
    }
    if (key) BCryptDestroyKey(key);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return ncrypt_map_ntstatus(status);
}

static SECURITY_STATUS resolve_rule_scope(const struct dpapi_rule *rule, BOOL *is_machine,
                                          const char **aad_tag)
{
    if (!wcsicmp(rule->type, L"LOCAL"))
    {
        if (!wcsicmp(rule->value, L"user"))
        {
            *is_machine = FALSE;
            *aad_tag = "DPAPING:LOCAL=user";
            return ERROR_SUCCESS;
        }
        if (!wcsicmp(rule->value, L"machine"))
        {
            *is_machine = TRUE;
            *aad_tag = "DPAPING:LOCAL=machine";
            return ERROR_SUCCESS;
        }
        return NTE_BAD_DATA;
    }
    if (!wcsicmp(rule->type, L"SID"))
    {
        if (!sid_matches_current_user(rule->value))
            return NTE_NOT_FOUND;
        *is_machine = FALSE;
        *aad_tag = "DPAPING:SID=user";
        return ERROR_SUCCESS;
    }
    return NTE_NOT_SUPPORTED;
}

static SECURITY_STATUS protect_with_rule(const struct dpapi_rule *rule, const BYTE *secret, DWORD secret_len,
                                         BYTE **out_blob, DWORD *out_len)
{
    BOOL is_machine = FALSE;
    const char *aad = NULL;
    BYTE master_key[32], nonce[12], *blob;
    SECURITY_STATUS st;

    st = resolve_rule_scope(rule, &is_machine, &aad);
    if (st != ERROR_SUCCESS) return st;

    st = get_local_master_key(is_machine, master_key);
    if (st != ERROR_SUCCESS) return st;

    if (BCryptGenRandom(NULL, nonce, sizeof(nonce), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS)
    {
        SecureZeroMemory(master_key, sizeof(master_key));
        return NTE_INTERNAL_ERROR;
    }

    blob = malloc(12 + secret_len + 16);
    if (!blob)
    {
        SecureZeroMemory(master_key, sizeof(master_key));
        return NTE_NO_MEMORY;
    }

    memcpy(blob, nonce, 12);
    st = aes_gcm_oneshot(master_key, 32, nonce, 12, (const BYTE *)aad, (ULONG)strlen(aad),
                         secret, secret_len, blob + 12, blob + 12 + secret_len, 16, TRUE);
    SecureZeroMemory(master_key, sizeof(master_key));
    if (st != ERROR_SUCCESS)
    {
        free(blob);
        return st;
    }

    *out_blob = blob;
    *out_len = 12 + secret_len + 16;
    return ERROR_SUCCESS;
}

static SECURITY_STATUS unprotect_with_rule(const struct dpapi_rule *rule, const BYTE *blob, DWORD blob_len,
                                           BYTE *secret_out, DWORD expected_len)
{
    BOOL is_machine = FALSE;
    const char *aad = NULL;
    BYTE master_key[32], tag[16];
    SECURITY_STATUS st;

    if (blob_len != 12 + expected_len + 16) return NTE_DECRYPTION_FAILURE;

    st = resolve_rule_scope(rule, &is_machine, &aad);
    if (st != ERROR_SUCCESS) return NTE_DECRYPTION_FAILURE;

    st = get_local_master_key(is_machine, master_key);
    if (st != ERROR_SUCCESS) return NTE_DECRYPTION_FAILURE;

    memcpy(tag, blob + 12 + expected_len, 16);
    st = aes_gcm_oneshot(master_key, 32, blob, 12, (const BYTE *)aad, (ULONG)strlen(aad),
                         blob + 12, expected_len, secret_out, tag, 16, FALSE);
    SecureZeroMemory(master_key, sizeof(master_key));
    if (st != ERROR_SUCCESS)
    {
        SecureZeroMemory(secret_out, expected_len);
        return NTE_DECRYPTION_FAILURE;
    }
    return ERROR_SUCCESS;
}

/* RFC 3394 AES-256 Key Wrap / Unwrap via BCRYPT_AES_WRAP_KEY_BLOB */
static SECURITY_STATUS aes256_wrap_cek(const BYTE kek[32], const BYTE cek[32], BYTE wrapped[40])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE kek_h = NULL, cek_h = NULL;
    ULONG out_len = 0;
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptGenerateSymmetricKey(alg, &kek_h, NULL, 0, (UCHAR *)kek, 32, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptGenerateSymmetricKey(alg, &cek_h, NULL, 0, (UCHAR *)cek, 32, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptExportKey(cek_h, kek_h, BCRYPT_AES_WRAP_KEY_BLOB, wrapped, 40, &out_len, 0);

    if (cek_h) BCryptDestroyKey(cek_h);
    if (kek_h) BCryptDestroyKey(kek_h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (status != STATUS_SUCCESS || out_len != 40) return NTE_INTERNAL_ERROR;
    return ERROR_SUCCESS;
}

static SECURITY_STATUS aes256_unwrap_cek(const BYTE kek[32], const BYTE *wrapped, DWORD wrapped_len, BYTE cek[32])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE kek_h = NULL, cek_h = NULL;
    BYTE kblob[sizeof(BCRYPT_KEY_DATA_BLOB_HEADER) + 32];
    ULONG out_len = 0;
    NTSTATUS status;

    if (wrapped_len != 40) return NTE_DECRYPTION_FAILURE;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptGenerateSymmetricKey(alg, &kek_h, NULL, 0, (UCHAR *)kek, 32, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptImportKey(alg, kek_h, BCRYPT_AES_WRAP_KEY_BLOB, &cek_h, NULL, 0,
                                 (UCHAR *)wrapped, wrapped_len, 0);
    if (status == STATUS_SUCCESS)
        status = BCryptExportKey(cek_h, NULL, BCRYPT_KEY_DATA_BLOB, kblob, sizeof(kblob), &out_len, 0);

    if (cek_h) BCryptDestroyKey(cek_h);
    if (kek_h) BCryptDestroyKey(kek_h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);

    if (status != STATUS_SUCCESS || out_len != sizeof(kblob))
    {
        SecureZeroMemory(kblob, sizeof(kblob));
        return NTE_DECRYPTION_FAILURE;
    }
    memcpy(cek, kblob + sizeof(BCRYPT_KEY_DATA_BLOB_HEADER), 32);
    SecureZeroMemory(kblob, sizeof(kblob));
    return ERROR_SUCCESS;
}

/* Encode RecipientInfos SET for a descriptor */
static SECURITY_STATUS encode_recipient_infos(const struct protection_descriptor *desc, const BYTE cek[32],
                                              struct byte_buf *out_set)
{
    struct byte_buf set_body = {0};
    DWORD c, r;
    SECURITY_STATUS st = ERROR_SUCCESS;

    for (c = 0; c < desc->num_clauses; c++)
    {
        const struct dpapi_clause *clause = &desc->clauses[c];
        struct byte_buf ori = {0}, val_seq = {0};

        if (clause->num_rules == 1)
        {
            BYTE *pblob = NULL;
            DWORD pblob_len = 0;

            st = protect_with_rule(&clause->rules[0], cek, 32, &pblob, &pblob_len);
            if (st != ERROR_SUCCESS) goto fail_clause;

            if (!der_append_utf8_from_wstr(&val_seq, clause->rules[0].type) ||
                !der_append_utf8_from_wstr(&val_seq, clause->rules[0].value) ||
                !der_append_tlv(&val_seq, 0x04, pblob, pblob_len) ||
                !der_append_tlv(&ori, 0x06, oid_dpaping_single, sizeof(oid_dpaping_single)) ||
                !der_wrap(0x30, &val_seq, &ori) ||
                !der_wrap(0xa4, &ori, &set_body))
            {
                free(pblob);
                st = NTE_NO_MEMORY;
                goto fail_clause;
            }
            free(pblob);
        }
        else
        {
            BYTE shares[MAX_AND_RULES * 32], kek[32], wrapped_cek[40];
            struct byte_buf shares_seq = {0}, wrap_alg = {0};

            if (BCryptGenRandom(NULL, shares, clause->num_rules * 32,
                                BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS)
            {
                st = NTE_INTERNAL_ERROR;
                goto fail_clause;
            }

            for (r = 0; r < clause->num_rules; r++)
            {
                BYTE *pblob = NULL;
                DWORD pblob_len = 0;
                struct byte_buf item = {0};

                st = protect_with_rule(&clause->rules[r], shares + r * 32, 32, &pblob, &pblob_len);
                if (st != ERROR_SUCCESS)
                {
                    SecureZeroMemory(shares, sizeof(shares));
                    buf_free(&shares_seq);
                    goto fail_clause;
                }
                if (!der_append_utf8_from_wstr(&item, clause->rules[r].type) ||
                    !der_append_utf8_from_wstr(&item, clause->rules[r].value) ||
                    !der_append_tlv(&item, 0x04, pblob, pblob_len) ||
                    !der_wrap(0x30, &item, &shares_seq))
                {
                    free(pblob);
                    buf_free(&item);
                    SecureZeroMemory(shares, sizeof(shares));
                    buf_free(&shares_seq);
                    st = NTE_NO_MEMORY;
                    goto fail_clause;
                }
                free(pblob);
                buf_free(&item);
            }

            /* KEK = SHA256(S_0 || ... || S_{k-1}) */
            if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, shares, clause->num_rules * 32,
                           kek, sizeof(kek)) != STATUS_SUCCESS)
            {
                SecureZeroMemory(shares, sizeof(shares));
                buf_free(&shares_seq);
                st = NTE_INTERNAL_ERROR;
                goto fail_clause;
            }
            SecureZeroMemory(shares, sizeof(shares));

            st = aes256_wrap_cek(kek, cek, wrapped_cek);
            SecureZeroMemory(kek, sizeof(kek));
            if (st != ERROR_SUCCESS)
            {
                buf_free(&shares_seq);
                goto fail_clause;
            }

            if (!der_append_tlv(&wrap_alg, 0x06, oid_aes256_wrap, sizeof(oid_aes256_wrap)) ||
                !der_wrap(0x30, &wrap_alg, &val_seq) ||
                !der_append_tlv(&val_seq, 0x04, wrapped_cek, sizeof(wrapped_cek)) ||
                !der_wrap(0x30, &shares_seq, &val_seq) ||
                !der_append_tlv(&ori, 0x06, oid_dpaping_and, sizeof(oid_dpaping_and)) ||
                !der_wrap(0x30, &val_seq, &ori) ||
                !der_wrap(0xa4, &ori, &set_body))
            {
                buf_free(&wrap_alg);
                buf_free(&shares_seq);
                st = NTE_NO_MEMORY;
                goto fail_clause;
            }
            buf_free(&wrap_alg);
            buf_free(&shares_seq);
        }

        buf_free(&ori);
        buf_free(&val_seq);
        continue;

    fail_clause:
        buf_free(&ori);
        buf_free(&val_seq);
        buf_free(&set_body);
        return st;
    }

    if (!der_wrap(0x31 /* SET */, &set_body, out_set))
    {
        buf_free(&set_body);
        return NTE_NO_MEMORY;
    }
    buf_free(&set_body);
    return ERROR_SUCCESS;
}

static BOOL encode_aes256_gcm_alg_id(const BYTE nonce[12], struct byte_buf *out)
{
    struct byte_buf params = {0}, alg = {0};
    BYTE icv_len = 16;
    BOOL ok;

    ok = der_append_tlv(&params, 0x04, nonce, 12) &&
         der_append_tlv(&params, 0x02, &icv_len, 1) &&
         der_append_tlv(&alg, 0x06, oid_aes256_gcm, sizeof(oid_aes256_gcm)) &&
         der_wrap(0x30, &params, &alg) &&
         der_wrap(0x30, &alg, out);

    buf_free(&params);
    buf_free(&alg);
    return ok;
}

/* Parsed CMS header representation */
enum cms_cipher_kind
{
    CMS_CIPHER_AES256_GCM,
    CMS_CIPHER_AES192_GCM,
    CMS_CIPHER_AES128_GCM,
    CMS_CIPHER_AES256_CBC,
    CMS_CIPHER_AES192_CBC,
    CMS_CIPHER_AES128_CBC,
    CMS_CIPHER_3DES_CBC,
    CMS_CIPHER_DES_CBC,
};

struct parsed_share
{
    struct dpapi_rule rule;
    BYTE             *pblob;
    DWORD             pblob_len;
};

struct parsed_recipient
{
    BOOL                is_and;
    BYTE                wrapped_cek[40];
    DWORD               wrapped_cek_len;
    DWORD               num_shares;
    struct parsed_share shares[MAX_AND_RULES];
};

struct parsed_cms_header
{
    DWORD                   num_recipients;
    struct parsed_recipient recipients[MAX_OR_CLAUSES];
    enum cms_cipher_kind    cipher;
    DWORD                   cek_len;
    DWORD                   block_len;
    BOOL                    is_gcm;
    BYTE                    iv_or_nonce[16];
    DWORD                   iv_or_nonce_len;
    DWORD                   tag_len;
    BOOL                    content_constructed;
    BOOL                    content_indefinite;
    SIZE_T                  content_def_len;
    DWORD                   open_indef_containers; /* excluding content [0] itself */
    SIZE_T                  header_consumed;
};

static void free_parsed_cms_header(struct parsed_cms_header *h)
{
    DWORD i, j;
    for (i = 0; i < h->num_recipients; i++)
    {
        for (j = 0; j < h->recipients[i].num_shares; j++)
        {
            free(h->recipients[i].shares[j].rule.type);
            free(h->recipients[i].shares[j].rule.value);
            free(h->recipients[i].shares[j].pblob);
        }
    }
    memset(h, 0, sizeof(*h));
}

static struct protection_descriptor *descriptor_from_parsed_header(const struct parsed_cms_header *h)
{
    struct protection_descriptor *d = calloc(1, sizeof(*d));
    DWORD i, j;
    if (!d) return NULL;
    d->magic = MAGIC_DESCRIPTOR;
    d->num_clauses = h->num_recipients;
    for (i = 0; i < h->num_recipients; i++)
    {
        d->clauses[i].num_rules = h->recipients[i].num_shares;
        for (j = 0; j < h->recipients[i].num_shares; j++)
        {
            d->clauses[i].rules[j].type = wcsdup(h->recipients[i].shares[j].rule.type);
            d->clauses[i].rules[j].value = wcsdup(h->recipients[i].shares[j].rule.value);
            if (!d->clauses[i].rules[j].type || !d->clauses[i].rules[j].value)
            {
                free_descriptor(d);
                return NULL;
            }
        }
    }
    return d;
}

static BOOL parse_single_share_seq(const BYTE *buf, SIZE_T len, struct parsed_share *out)
{
    const BYTE *p = buf, *end = buf + len;
    const BYTE *v;
    SIZE_T vl, c;

    if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x0c, &v, &vl, &c) != TLV_OK) return FALSE;
    if (!(out->rule.type = wstr_from_utf8(v, vl))) return FALSE;
    p += c;

    if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x0c, &v, &vl, &c) != TLV_OK) return FALSE;
    if (!(out->rule.value = wstr_from_utf8(v, vl))) return FALSE;
    p += c;

    if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x04, &v, &vl, &c) != TLV_OK) return FALSE;
    out->pblob = malloc(vl ? vl : 1);
    if (!out->pblob) return FALSE;
    if (vl) memcpy(out->pblob, v, vl);
    out->pblob_len = (DWORD)vl;
    return TRUE;
}

static BOOL parse_recipient_infos_set(const BYTE *buf, SIZE_T len, struct parsed_cms_header *h)
{
    const BYTE *p = buf, *end = buf + len;

    while (p < end)
    {
        const BYTE *ori, *oid, *val, *sp;
        SIZE_T ori_len, oid_len, val_len, c;
        struct parsed_recipient *rec;

        if (h->num_recipients >= MAX_OR_CLAUSES) return FALSE;
        if (parse_tlv_definite(p, (SIZE_T)(end - p), 0xa4, &ori, &ori_len, &c) != TLV_OK)
            return FALSE;
        p += c;

        rec = &h->recipients[h->num_recipients++];
        sp = ori;
        if (parse_tlv_definite(sp, ori_len, 0x06, &oid, &oid_len, &c) != TLV_OK)
            return FALSE;
        sp += c;

        if (parse_tlv_definite(sp, (SIZE_T)(ori + ori_len - sp), 0x30, &val, &val_len, &c) != TLV_OK)
            return FALSE;

        if (oid_len == sizeof(oid_dpaping_single) && !memcmp(oid, oid_dpaping_single, oid_len))
        {
            rec->is_and = FALSE;
            rec->num_shares = 1;
            if (!parse_single_share_seq(val, val_len, &rec->shares[0]))
                return FALSE;
        }
        else if (oid_len == sizeof(oid_dpaping_and) && !memcmp(oid, oid_dpaping_and, oid_len))
        {
            const BYTE *vp = val, *vend = val + val_len;
            const BYTE *wa, *wc, *sseq, *it;
            SIZE_T wa_len, wc_len, sseq_len, it_len;

            rec->is_and = TRUE;
            /* wrapAlg AlgorithmIdentifier */
            if (parse_tlv_definite(vp, (SIZE_T)(vend - vp), 0x30, &wa, &wa_len, &c) != TLV_OK)
                return FALSE;
            vp += c;
            /* wrappedCek OCTET STRING */
            if (parse_tlv_definite(vp, (SIZE_T)(vend - vp), 0x04, &wc, &wc_len, &c) != TLV_OK ||
                wc_len > sizeof(rec->wrapped_cek))
                return FALSE;
            memcpy(rec->wrapped_cek, wc, wc_len);
            rec->wrapped_cek_len = (DWORD)wc_len;
            vp += c;
            /* shares SEQUENCE OF SEQUENCE */
            if (parse_tlv_definite(vp, (SIZE_T)(vend - vp), 0x30, &sseq, &sseq_len, &c) != TLV_OK)
                return FALSE;

            vp = sseq;
            vend = sseq + sseq_len;
            while (vp < vend)
            {
                if (rec->num_shares >= MAX_AND_RULES) return FALSE;
                if (parse_tlv_definite(vp, (SIZE_T)(vend - vp), 0x30, &it, &it_len, &c) != TLV_OK)
                    return FALSE;
                vp += c;
                if (!parse_single_share_seq(it, it_len, &rec->shares[rec->num_shares++]))
                    return FALSE;
            }
            if (rec->num_shares == 0) return FALSE;
        }
        else
        {
            return FALSE;
        }
    }
    return h->num_recipients > 0;
}

static BOOL parse_content_enc_alg(const BYTE *buf, SIZE_T len, struct parsed_cms_header *h)
{
    const BYTE *p = buf, *end = buf + len;
    const BYTE *oid, *par;
    SIZE_T oid_len, par_len, c;

    if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x06, &oid, &oid_len, &c) != TLV_OK)
        return FALSE;
    p += c;

    if (oid_len == sizeof(oid_aes256_gcm) && !memcmp(oid, oid_aes256_gcm, oid_len))
    { h->cipher = CMS_CIPHER_AES256_GCM; h->cek_len = 32; h->block_len = 16; h->is_gcm = TRUE; }
    else if (oid_len == sizeof(oid_aes192_gcm) && !memcmp(oid, oid_aes192_gcm, oid_len))
    { h->cipher = CMS_CIPHER_AES192_GCM; h->cek_len = 24; h->block_len = 16; h->is_gcm = TRUE; }
    else if (oid_len == sizeof(oid_aes128_gcm) && !memcmp(oid, oid_aes128_gcm, oid_len))
    { h->cipher = CMS_CIPHER_AES128_GCM; h->cek_len = 16; h->block_len = 16; h->is_gcm = TRUE; }
    else if (oid_len == sizeof(oid_aes256_cbc) && !memcmp(oid, oid_aes256_cbc, oid_len))
    { h->cipher = CMS_CIPHER_AES256_CBC; h->cek_len = 32; h->block_len = 16; h->is_gcm = FALSE; }
    else if (oid_len == sizeof(oid_aes192_cbc) && !memcmp(oid, oid_aes192_cbc, oid_len))
    { h->cipher = CMS_CIPHER_AES192_CBC; h->cek_len = 24; h->block_len = 16; h->is_gcm = FALSE; }
    else if (oid_len == sizeof(oid_aes128_cbc) && !memcmp(oid, oid_aes128_cbc, oid_len))
    { h->cipher = CMS_CIPHER_AES128_CBC; h->cek_len = 16; h->block_len = 16; h->is_gcm = FALSE; }
    else if (oid_len == sizeof(oid_3des_cbc) && !memcmp(oid, oid_3des_cbc, oid_len))
    { h->cipher = CMS_CIPHER_3DES_CBC; h->cek_len = 24; h->block_len = 8; h->is_gcm = FALSE; }
    else if (oid_len == sizeof(oid_des_cbc) && !memcmp(oid, oid_des_cbc, oid_len))
    { h->cipher = CMS_CIPHER_DES_CBC; h->cek_len = 8; h->block_len = 8; h->is_gcm = FALSE; }
    else return FALSE;

    if (h->is_gcm)
    {
        const BYTE *gp, *gend, *nv;
        SIZE_T nlen;
        if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x30, &par, &par_len, &c) != TLV_OK)
            return FALSE;
        gp = par;
        gend = par + par_len;
        if (parse_tlv_definite(gp, (SIZE_T)(gend - gp), 0x04, &nv, &nlen, &c) != TLV_OK ||
            nlen == 0 || nlen > sizeof(h->iv_or_nonce))
            return FALSE;
        memcpy(h->iv_or_nonce, nv, nlen);
        h->iv_or_nonce_len = (DWORD)nlen;
        gp += c;
        h->tag_len = 12; /* RFC 5084 default */
        if (gp < gend)
        {
            const BYTE *iv;
            SIZE_T ilen;
            if (parse_tlv_definite(gp, (SIZE_T)(gend - gp), 0x02, &iv, &ilen, &c) != TLV_OK ||
                ilen != 1 || iv[0] < 12 || iv[0] > 16)
                return FALSE;
            h->tag_len = iv[0];
        }
    }
    else
    {
        if (parse_tlv_definite(p, (SIZE_T)(end - p), 0x04, &par, &par_len, &c) != TLV_OK ||
            par_len != h->block_len)
            return FALSE;
        memcpy(h->iv_or_nonce, par, par_len);
        h->iv_or_nonce_len = (DWORD)par_len;
        h->tag_len = 0;
    }

    return TRUE;
}

static enum tlv_status parse_cms_header(const BYTE *buf, SIZE_T avail, struct parsed_cms_header *h)
{
    SIZE_T pos = 0, c;
    struct tlv_hdr th;
    enum tlv_status st;
    const BYTE *v;
    SIZE_T vl;

    memset(h, 0, sizeof(*h));

    if (!avail) return TLV_NEED_MORE;
    if (buf[0] != 0x30) return TLV_BAD;

    /* 1. ContentInfo SEQUENCE */
    if ((st = parse_tlv_hdr(buf + pos, avail - pos, &th)) != TLV_OK) return st;
    if (th.tag != 0x30) return TLV_BAD;
    if (th.indefinite) h->open_indef_containers++;
    pos += th.hdr_len;

    /* 2. contentType = id-envelopedData */
    if ((st = parse_tlv_definite(buf + pos, avail - pos, 0x06, &v, &vl, &c)) != TLV_OK) return st;
    if (vl != sizeof(oid_enveloped_data) || memcmp(v, oid_enveloped_data, vl)) return TLV_BAD;
    pos += c;

    /* 3. [0] EXPLICIT content */
    if ((st = parse_tlv_hdr(buf + pos, avail - pos, &th)) != TLV_OK) return st;
    if (th.tag != 0xa0) return TLV_BAD;
    if (th.indefinite) h->open_indef_containers++;
    pos += th.hdr_len;

    /* 4. EnvelopedData SEQUENCE */
    if ((st = parse_tlv_hdr(buf + pos, avail - pos, &th)) != TLV_OK) return st;
    if (th.tag != 0x30) return TLV_BAD;
    if (th.indefinite) h->open_indef_containers++;
    pos += th.hdr_len;

    /* 5. version INTEGER (2) */
    if ((st = parse_tlv_definite(buf + pos, avail - pos, 0x02, &v, &vl, &c)) != TLV_OK) return st;
    if (vl != 1 || v[0] != 2) return TLV_BAD;
    pos += c;

    /* 6. recipientInfos SET */
    if ((st = parse_tlv_definite(buf + pos, avail - pos, 0x31, &v, &vl, &c)) != TLV_OK) return st;
    if (!parse_recipient_infos_set(v, vl, h))
    {
        free_parsed_cms_header(h);
        return TLV_BAD;
    }
    pos += c;

    /* 7. encryptedContentInfo SEQUENCE */
    if ((st = parse_tlv_hdr(buf + pos, avail - pos, &th)) != TLV_OK)
    {
        free_parsed_cms_header(h);
        return st;
    }
    if (th.tag != 0x30) { free_parsed_cms_header(h); return TLV_BAD; }
    if (th.indefinite) h->open_indef_containers++;
    pos += th.hdr_len;

    /* 8. encryptedContentInfo.contentType = id-data */
    if ((st = parse_tlv_definite(buf + pos, avail - pos, 0x06, &v, &vl, &c)) != TLV_OK)
    {
        free_parsed_cms_header(h);
        return st;
    }
    if (vl != sizeof(oid_data) || memcmp(v, oid_data, vl))
    {
        free_parsed_cms_header(h);
        return TLV_BAD;
    }
    pos += c;

    /* 9. contentEncryptionAlgorithm AlgorithmIdentifier */
    if ((st = parse_tlv_definite(buf + pos, avail - pos, 0x30, &v, &vl, &c)) != TLV_OK)
    {
        free_parsed_cms_header(h);
        return st;
    }
    if (!parse_content_enc_alg(v, vl, h))
    {
        free_parsed_cms_header(h);
        return TLV_BAD;
    }
    pos += c;

    /* 10. encryptedContent [0] IMPLICIT (0x80 primitive definite OR 0xA0 constructed) */
    if ((st = parse_tlv_hdr(buf + pos, avail - pos, &th)) != TLV_OK)
    {
        free_parsed_cms_header(h);
        return st;
    }
    if (th.tag == 0x80 && !th.indefinite)
    {
        h->content_constructed = FALSE;
        h->content_indefinite = FALSE;
        h->content_def_len = th.val_len;
    }
    else if (th.tag == 0xa0)
    {
        h->content_constructed = TRUE;
        h->content_indefinite = th.indefinite;
        h->content_def_len = th.val_len;
    }
    else
    {
        free_parsed_cms_header(h);
        return TLV_BAD;
    }
    pos += th.hdr_len;
    h->header_consumed = pos;
    return TLV_OK;
}

static SECURITY_STATUS unwrap_cek_from_header(const struct parsed_cms_header *h, BYTE cek_out[32])
{
    DWORD i, j;

    for (i = 0; i < h->num_recipients; i++)
    {
        const struct parsed_recipient *rec = &h->recipients[i];
        if (!rec->is_and)
        {
            if (unprotect_with_rule(&rec->shares[0].rule, rec->shares[0].pblob, rec->shares[0].pblob_len,
                                    cek_out, h->cek_len) == ERROR_SUCCESS)
                return ERROR_SUCCESS;
        }
        else
        {
            BYTE shares[MAX_AND_RULES * 32], kek[32];
            BOOL all_ok = TRUE;

            for (j = 0; j < rec->num_shares; j++)
            {
                if (unprotect_with_rule(&rec->shares[j].rule, rec->shares[j].pblob, rec->shares[j].pblob_len,
                                        shares + j * 32, 32) != ERROR_SUCCESS)
                {
                    all_ok = FALSE;
                    break;
                }
            }
            if (all_ok)
            {
                if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, shares, rec->num_shares * 32,
                               kek, sizeof(kek)) == STATUS_SUCCESS &&
                    aes256_unwrap_cek(kek, rec->wrapped_cek, rec->wrapped_cek_len, cek_out) == ERROR_SUCCESS)
                {
                    SecureZeroMemory(shares, sizeof(shares));
                    SecureZeroMemory(kek, sizeof(kek));
                    return ERROR_SUCCESS;
                }
                SecureZeroMemory(kek, sizeof(kek));
            }
            SecureZeroMemory(shares, sizeof(shares));
        }
    }

    SecureZeroMemory(cek_out, 32);
    return NTE_DECRYPTION_FAILURE;
}

static const WCHAR *cms_cipher_bcrypt_alg(enum cms_cipher_kind k)
{
    switch (k)
    {
    case CMS_CIPHER_3DES_CBC: return BCRYPT_3DES_ALGORITHM;
    case CMS_CIPHER_DES_CBC:  return BCRYPT_DES_ALGORITHM;
    default:                  return BCRYPT_AES_ALGORITHM;
    }
}

/* ============================================================================
 * Descriptor & Named Descriptor Registry APIs
 * ============================================================================ */

SECURITY_STATUS WINAPI NCryptCreateProtectionDescriptor(LPCWSTR pszDescriptorString, DWORD dwFlags,
                                                        NCRYPT_DESCRIPTOR_HANDLE *phDescriptor)
{
    struct protection_descriptor *desc = NULL;
    WCHAR *resolved = NULL;
    SECURITY_STATUS st;

    TRACE("(%s, %#lx, %p)\n", wine_dbgstr_w(pszDescriptorString), dwFlags, phDescriptor);

    if (!phDescriptor || !pszDescriptorString || !*pszDescriptorString)
        return NTE_INVALID_PARAMETER;
    if (dwFlags & ~(NCRYPT_NAMED_DESCRIPTOR_FLAG | NCRYPT_MACHINE_KEY_FLAG))
        return NTE_BAD_FLAGS;

    *phDescriptor = NULL;

    if (dwFlags & NCRYPT_NAMED_DESCRIPTOR_FLAG)
    {
        SIZE_T req = 0;
        st = NCryptQueryProtectionDescriptorName(pszDescriptorString, NULL, &req,
                                                 dwFlags & NCRYPT_MACHINE_KEY_FLAG);
        if (st != ERROR_SUCCESS) return st;
        if (req <= 1) return NTE_NOT_FOUND;
        resolved = malloc(req * sizeof(WCHAR));
        if (!resolved) return NTE_NO_MEMORY;
        st = NCryptQueryProtectionDescriptorName(pszDescriptorString, resolved, &req,
                                                 dwFlags & NCRYPT_MACHINE_KEY_FLAG);
        if (st != ERROR_SUCCESS)
        {
            free(resolved);
            return st;
        }
        pszDescriptorString = resolved;
    }

    st = parse_descriptor_string(pszDescriptorString, TRUE, &desc);
    free(resolved);
    if (st != ERROR_SUCCESS) return st;

    *phDescriptor = (NCRYPT_DESCRIPTOR_HANDLE)desc;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptCloseProtectionDescriptor(NCRYPT_DESCRIPTOR_HANDLE hDescriptor)
{
    struct protection_descriptor *desc = get_descriptor(hDescriptor);

    TRACE("(%p)\n", hDescriptor);

    if (!desc) return NTE_INVALID_HANDLE;
    free_descriptor(desc);
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptGetProtectionDescriptorInfo(NCRYPT_DESCRIPTOR_HANDLE hDescriptor,
                                                         const NCRYPT_ALLOC_PARA *pMemPara,
                                                         DWORD dwInfoType, void **ppvInfo)
{
    struct protection_descriptor *desc;
    SIZE_T total_wchars = 1;
    DWORD c, r;
    WCHAR *out, *p;
    SECURITY_STATUS st;

    TRACE("(%p, %p, %#lx, %p)\n", hDescriptor, pMemPara, dwInfoType, ppvInfo);

    if (!ppvInfo) return NTE_INVALID_PARAMETER;
    if (!(desc = get_descriptor(hDescriptor))) return NTE_INVALID_HANDLE;
    *ppvInfo = NULL;

    if (dwInfoType != NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING)
        return NTE_NOT_SUPPORTED;
    if ((st = validate_alloc_para(pMemPara, FALSE)) != ERROR_SUCCESS)
        return st;

    for (c = 0; c < desc->num_clauses; c++)
    {
        if (c > 0) total_wchars += 2; /* "OR" */
        for (r = 0; r < desc->clauses[c].num_rules; r++)
        {
            if (r > 0) total_wchars += 3; /* "AND" */
            total_wchars += wcslen(desc->clauses[c].rules[r].type) + 1 +
                            wcslen(desc->clauses[c].rules[r].value);
        }
    }

    out = alloc_with_para(pMemPara, total_wchars * sizeof(WCHAR));
    if (!out) return NTE_NO_MEMORY;

    p = out;
    for (c = 0; c < desc->num_clauses; c++)
    {
        if (c > 0) { memcpy(p, L"OR", 2 * sizeof(WCHAR)); p += 2; }
        for (r = 0; r < desc->clauses[c].num_rules; r++)
        {
            SIZE_T tlen = wcslen(desc->clauses[c].rules[r].type);
            SIZE_T vlen = wcslen(desc->clauses[c].rules[r].value);
            if (r > 0) { memcpy(p, L"AND", 3 * sizeof(WCHAR)); p += 3; }
            memcpy(p, desc->clauses[c].rules[r].type, tlen * sizeof(WCHAR));
            p += tlen;
            *p++ = '=';
            memcpy(p, desc->clauses[c].rules[r].value, vlen * sizeof(WCHAR));
            p += vlen;
        }
    }
    *p = 0;

    *ppvInfo = out;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptRegisterProtectionDescriptorName(LPCWSTR pszName, LPCWSTR pszDescriptorString,
                                                              DWORD dwFlags)
{
    HKEY root, hkey = NULL;
    LONG rc;

    TRACE("(%s, %s, %#lx)\n", wine_dbgstr_w(pszName), wine_dbgstr_w(pszDescriptorString), dwFlags);

    if (!pszName || !*pszName) return NTE_INVALID_PARAMETER;
    if (dwFlags & ~NCRYPT_MACHINE_KEY_FLAG) return NTE_BAD_FLAGS;

    root = (dwFlags & NCRYPT_MACHINE_KEY_FLAG) ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;

    if (!pszDescriptorString || !*pszDescriptorString)
    {
        rc = RegOpenKeyExW(root, named_desc_subkey, 0, KEY_SET_VALUE, &hkey);
        if (rc != ERROR_SUCCESS) return HRESULT_FROM_WIN32(rc);
        rc = RegDeleteValueW(hkey, pszName);
        RegCloseKey(hkey);
        return rc == ERROR_SUCCESS ? ERROR_SUCCESS : HRESULT_FROM_WIN32(rc);
    }

    {
        SECURITY_STATUS st = parse_descriptor_string(pszDescriptorString, FALSE, NULL);
        if (st != ERROR_SUCCESS) return st;
    }

    rc = RegCreateKeyExW(root, named_desc_subkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
    if (rc != ERROR_SUCCESS) return HRESULT_FROM_WIN32(rc);

    rc = RegSetValueExW(hkey, pszName, 0, REG_SZ, (const BYTE *)pszDescriptorString,
                        (DWORD)((wcslen(pszDescriptorString) + 1) * sizeof(WCHAR)));
    RegCloseKey(hkey);
    return rc == ERROR_SUCCESS ? ERROR_SUCCESS : HRESULT_FROM_WIN32(rc);
}

SECURITY_STATUS WINAPI NCryptQueryProtectionDescriptorName(LPCWSTR pszName, LPWSTR pDescriptorString,
                                                           SIZE_T *pcDescriptorString, DWORD dwFlags)
{
    HKEY root, hkey = NULL;
    DWORD type = 0, cb = 0, out_cb, max_wchars;
    SIZE_T req_wchars, wchars;
    LONG rc;

    TRACE("(%s, %p, %p, %#lx)\n", wine_dbgstr_w(pszName), pDescriptorString, pcDescriptorString, dwFlags);

    if (!pszName || !*pszName || !pcDescriptorString) return NTE_INVALID_PARAMETER;
    if (dwFlags & ~NCRYPT_MACHINE_KEY_FLAG) return NTE_BAD_FLAGS;

    root = (dwFlags & NCRYPT_MACHINE_KEY_FLAG) ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    rc = RegOpenKeyExW(root, named_desc_subkey, 0, KEY_QUERY_VALUE, &hkey);
    if (rc != ERROR_SUCCESS) return NTE_NOT_FOUND;

    rc = RegQueryValueExW(hkey, pszName, NULL, &type, NULL, &cb);
    if (rc != ERROR_SUCCESS || type != REG_SZ || cb < sizeof(WCHAR))
    {
        RegCloseKey(hkey);
        return NTE_NOT_FOUND;
    }

    req_wchars = (SIZE_T)(((ULONGLONG)cb + sizeof(WCHAR) - 1) / sizeof(WCHAR));
    if (!pDescriptorString)
    {
        RegCloseKey(hkey);
        *pcDescriptorString = req_wchars;
        return ERROR_SUCCESS;
    }

    if (*pcDescriptorString < req_wchars)
    {
        RegCloseKey(hkey);
        *pcDescriptorString = req_wchars;
        return NTE_BUFFER_TOO_SMALL;
    }

    max_wchars = MAXDWORD / sizeof(WCHAR);
    out_cb = (DWORD)((*pcDescriptorString > max_wchars ? max_wchars : *pcDescriptorString) * sizeof(WCHAR));
    rc = RegQueryValueExW(hkey, pszName, NULL, &type, (BYTE *)pDescriptorString, &out_cb);
    RegCloseKey(hkey);
    if (rc == ERROR_MORE_DATA)
    {
        *pcDescriptorString = (SIZE_T)(((ULONGLONG)out_cb + sizeof(WCHAR) - 1) / sizeof(WCHAR));
        return NTE_BUFFER_TOO_SMALL;
    }
    if (rc != ERROR_SUCCESS) return HRESULT_FROM_WIN32(rc);
    if (type != REG_SZ) return NTE_NOT_FOUND;

    wchars = out_cb / sizeof(WCHAR);
    if (wchars == 0 || pDescriptorString[wchars - 1] != 0)
    {
        if (wchars >= *pcDescriptorString)
        {
            *pcDescriptorString = wchars + 1;
            return NTE_BUFFER_TOO_SMALL;
        }
        pDescriptorString[wchars++] = 0;
    }

    *pcDescriptorString = wchars;
    return ERROR_SUCCESS;
}

/* ============================================================================
 * One-Shot Protect & Unprotect APIs
 * ============================================================================ */

SECURITY_STATUS WINAPI NCryptProtectSecret(NCRYPT_DESCRIPTOR_HANDLE hDescriptor, DWORD dwFlags,
                                           const BYTE *pbData, ULONG cbData,
                                           const NCRYPT_ALLOC_PARA *pMemPara, HWND hWnd,
                                           BYTE **ppbProtectedBlob, ULONG *pcbProtectedBlob)
{
    struct protection_descriptor *desc;
    BYTE cek[32], nonce[12], *ct_and_tag = NULL, *out_blob;
    struct byte_buf recip_set = {0}, alg_id = {0}, eci = {0}, ed = {0}, content_tag = {0}, ci = {0};
    BYTE ver = 2;
    SECURITY_STATUS st;

    TRACE("(%p, %#lx, %p, %lu, %p, %p, %p, %p)\n", hDescriptor, dwFlags, pbData, cbData,
          pMemPara, hWnd, ppbProtectedBlob, pcbProtectedBlob);

    if (!ppbProtectedBlob || !pcbProtectedBlob) return NTE_INVALID_PARAMETER;
    *ppbProtectedBlob = NULL;
    *pcbProtectedBlob = 0;

    if (!pbData || !cbData || cbData > MAXDWORD - 16) return NTE_INVALID_PARAMETER;
    if (dwFlags & ~NCRYPT_SILENT_FLAG) return NTE_BAD_FLAGS;
    if (!(desc = get_descriptor(hDescriptor))) return NTE_INVALID_HANDLE;
    if ((st = validate_alloc_para(pMemPara, TRUE)) != ERROR_SUCCESS) return st;

    if (BCryptGenRandom(NULL, cek, sizeof(cek), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS ||
        BCryptGenRandom(NULL, nonce, sizeof(nonce), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS)
    {
        st = NTE_INTERNAL_ERROR;
        goto cleanup;
    }

    st = encode_recipient_infos(desc, cek, &recip_set);
    if (st != ERROR_SUCCESS) goto cleanup;

    ct_and_tag = malloc((SIZE_T)cbData + 16);
    if (!ct_and_tag) { st = NTE_NO_MEMORY; goto cleanup; }

    st = aes_gcm_oneshot(cek, 32, nonce, 12, NULL, 0, pbData, cbData, ct_and_tag, ct_and_tag + cbData, 16, TRUE);
    if (st != ERROR_SUCCESS) goto cleanup;

    if (!encode_aes256_gcm_alg_id(nonce, &alg_id) ||
        !der_append_tlv(&eci, 0x06, oid_data, sizeof(oid_data)) ||
        !buf_append(&eci, alg_id.data, alg_id.len) ||
        !der_append_tlv(&eci, 0x80, ct_and_tag, (SIZE_T)cbData + 16) ||
        !der_append_tlv(&ed, 0x02, &ver, 1) ||
        !buf_append(&ed, recip_set.data, recip_set.len) ||
        !der_wrap(0x30, &eci, &ed) ||
        !der_wrap(0x30, &ed, &content_tag) ||
        !der_append_tlv(&ci, 0x06, oid_enveloped_data, sizeof(oid_enveloped_data)) ||
        !der_wrap(0xa0, &content_tag, &ci))
    {
        st = NTE_NO_MEMORY;
        goto cleanup;
    }

    {
        struct byte_buf final_der = {0};
        if (!der_wrap(0x30, &ci, &final_der) || (ULONGLONG)final_der.len > MAXDWORD)
        {
            buf_free(&final_der);
            st = NTE_NO_MEMORY;
            goto cleanup;
        }
        out_blob = alloc_with_para(pMemPara, final_der.len);
        if (!out_blob)
        {
            buf_free(&final_der);
            st = NTE_NO_MEMORY;
            goto cleanup;
        }
        memcpy(out_blob, final_der.data, final_der.len);
        *ppbProtectedBlob = out_blob;
        *pcbProtectedBlob = (ULONG)final_der.len;
        buf_free(&final_der);
    }

    st = ERROR_SUCCESS;

cleanup:
    SecureZeroMemory(cek, sizeof(cek));
    free(ct_and_tag);
    buf_free(&recip_set);
    buf_free(&alg_id);
    buf_free(&eci);
    buf_free(&ed);
    buf_free(&content_tag);
    buf_free(&ci);
    return st;
}

static SECURITY_STATUS extract_cms_payload_bytes(const BYTE *buf, SIZE_T avail, const struct parsed_cms_header *h,
                                                 struct byte_buf *ct_out)
{
    SIZE_T pos = h->header_consumed;

    if (!h->content_constructed)
    {
        if (h->content_def_len > avail - pos) return NTE_BAD_DATA;
        if (!buf_append(ct_out, buf + pos, h->content_def_len)) return NTE_NO_MEMORY;
        pos += h->content_def_len;
    }
    else if (h->content_indefinite)
    {
        for (;;)
        {
            const BYTE *v;
            SIZE_T vl, c;
            if (avail - pos < 2) return NTE_BAD_DATA;
            if (buf[pos] == 0x00 && buf[pos + 1] == 0x00)
            {
                pos += 2;
                break;
            }
            if (parse_tlv_definite(buf + pos, avail - pos, 0x04, &v, &vl, &c) != TLV_OK)
                return NTE_BAD_DATA;
            if (!buf_append(ct_out, v, vl)) return NTE_NO_MEMORY;
            pos += c;
        }
    }
    else
    {
        SIZE_T end = pos + h->content_def_len;
        if (h->content_def_len > avail - pos) return NTE_BAD_DATA;
        while (pos < end)
        {
            const BYTE *v;
            SIZE_T vl, c;
            if (parse_tlv_definite(buf + pos, end - pos, 0x04, &v, &vl, &c) != TLV_OK)
                return NTE_BAD_DATA;
            if (!buf_append(ct_out, v, vl)) return NTE_NO_MEMORY;
            pos += c;
        }
    }

    /* Consume EOC markers for open indefinite containers */
    {
        DWORD i;
        for (i = 0; i < h->open_indef_containers; i++)
        {
            if (avail - pos < 2 || buf[pos] != 0x00 || buf[pos + 1] != 0x00)
                return NTE_BAD_DATA;
            pos += 2;
        }
    }

    if (pos != avail) return NTE_BAD_DATA;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptUnprotectSecret(NCRYPT_DESCRIPTOR_HANDLE *phDescriptor, DWORD dwFlags,
                                             const BYTE *pbProtectedBlob, ULONG cbProtectedBlob,
                                             const NCRYPT_ALLOC_PARA *pMemPara, HWND hWnd,
                                             BYTE **ppbData, ULONG *pcbData)
{
    struct parsed_cms_header hdr;
    struct protection_descriptor *desc = NULL;
    struct byte_buf ct = {0};
    BYTE cek[32], *pt = NULL;
    DWORD pt_len = 0;
    SECURITY_STATUS st;

    TRACE("(%p, %#lx, %p, %lu, %p, %p, %p, %p)\n", phDescriptor, dwFlags, pbProtectedBlob,
          cbProtectedBlob, pMemPara, hWnd, ppbData, pcbData);

    if (!pbProtectedBlob || !cbProtectedBlob || !ppbData || !pcbData)
        return NTE_INVALID_PARAMETER;
    *ppbData = NULL;
    *pcbData = 0;
    if (phDescriptor) *phDescriptor = NULL;

    if (dwFlags & ~(NCRYPT_UNPROTECT_NO_DECRYPT | NCRYPT_SILENT_FLAG))
        return NTE_BAD_FLAGS;
    if ((st = validate_alloc_para(pMemPara, TRUE)) != ERROR_SUCCESS)
        return st;

    if (parse_cms_header(pbProtectedBlob, cbProtectedBlob, &hdr) != TLV_OK)
        return NTE_BAD_DATA;

    if (phDescriptor)
    {
        desc = descriptor_from_parsed_header(&hdr);
        if (!desc)
        {
            free_parsed_cms_header(&hdr);
            return NTE_NO_MEMORY;
        }
    }

    if (dwFlags & NCRYPT_UNPROTECT_NO_DECRYPT)
    {
        if (phDescriptor) *phDescriptor = (NCRYPT_DESCRIPTOR_HANDLE)desc;
        free_parsed_cms_header(&hdr);
        return ERROR_SUCCESS;
    }

    st = extract_cms_payload_bytes(pbProtectedBlob, cbProtectedBlob, &hdr, &ct);
    if (st != ERROR_SUCCESS) goto fail;

    st = unwrap_cek_from_header(&hdr, cek);
    if (st != ERROR_SUCCESS) goto fail;

    if (hdr.is_gcm)
    {
        BYTE tag[16];
        if (ct.len < hdr.tag_len) { st = NTE_BAD_DATA; goto fail; }
        pt_len = (DWORD)(ct.len - hdr.tag_len);
        pt = alloc_with_para(pMemPara, pt_len ? pt_len : 1);
        if (!pt) { st = NTE_NO_MEMORY; goto fail; }
        memcpy(tag, ct.data + pt_len, hdr.tag_len);
        st = aes_gcm_oneshot(cek, hdr.cek_len, hdr.iv_or_nonce, hdr.iv_or_nonce_len,
                             NULL, 0, ct.data, pt_len, pt, tag, hdr.tag_len, FALSE);
        if (st != ERROR_SUCCESS)
        {
            SecureZeroMemory(pt, pt_len ? pt_len : 1);
            free_with_para(pMemPara, pt);
            pt = NULL;
            st = NTE_DECRYPTION_FAILURE;
            goto fail;
        }
    }
    else
    {
        BCRYPT_ALG_HANDLE alg = NULL;
        BCRYPT_KEY_HANDLE key = NULL;
        BYTE iv[16];
        ULONG out_len = 0;
        NTSTATUS nt;

        if (!ct.len || (ct.len % hdr.block_len) != 0) { st = NTE_DECRYPTION_FAILURE; goto fail; }
        pt = alloc_with_para(pMemPara, ct.len);
        if (!pt) { st = NTE_NO_MEMORY; goto fail; }
        memcpy(iv, hdr.iv_or_nonce, hdr.iv_or_nonce_len);

        nt = BCryptOpenAlgorithmProvider(&alg, cms_cipher_bcrypt_alg(hdr.cipher), NULL, 0);
        if (nt == STATUS_SUCCESS)
            nt = BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_CBC,
                                   sizeof(BCRYPT_CHAIN_MODE_CBC), 0);
        if (nt == STATUS_SUCCESS)
            nt = BCryptGenerateSymmetricKey(alg, &key, NULL, 0, cek, hdr.cek_len, 0);
        if (nt == STATUS_SUCCESS)
            nt = BCryptDecrypt(key, ct.data, (ULONG)ct.len, NULL, iv, hdr.iv_or_nonce_len,
                               pt, (ULONG)ct.len, &out_len, BCRYPT_BLOCK_PADDING);
        if (key) BCryptDestroyKey(key);
        if (alg) BCryptCloseAlgorithmProvider(alg, 0);
        if (nt != STATUS_SUCCESS)
        {
            SecureZeroMemory(pt, ct.len);
            free_with_para(pMemPara, pt);
            pt = NULL;
            st = NTE_DECRYPTION_FAILURE;
            goto fail;
        }
        if (out_len < ct.len)
            SecureZeroMemory(pt + out_len, ct.len - out_len);
        pt_len = out_len;
    }

    SecureZeroMemory(cek, sizeof(cek));
    buf_free(&ct);
    free_parsed_cms_header(&hdr);

    *ppbData = pt;
    *pcbData = pt_len;
    if (phDescriptor) *phDescriptor = (NCRYPT_DESCRIPTOR_HANDLE)desc;
    return ERROR_SUCCESS;

fail:
    SecureZeroMemory(cek, sizeof(cek));
    buf_free(&ct);
    free_descriptor(desc);
    free_parsed_cms_header(&hdr);
    return st;
}

/* ============================================================================
 * Streaming Protect & Unprotect APIs
 * ============================================================================ */

enum stream_dir
{
    STREAM_PROTECT,
    STREAM_UNPROTECT,
};

enum unprotect_phase
{
    UNP_HEADER,
    UNP_PAYLOAD,
    UNP_SKIP_DECRYPT,
};

enum chunk_parse_state
{
    CHUNK_TAG,
    CHUNK_EOC_SECOND,
    CHUNK_LEN_FIRST,
    CHUNK_LEN_MORE,
    CHUNK_DATA,
    CHUNK_OUTER_EOC,
    CHUNK_DONE,
};

struct protect_stream
{
    DWORD                          magic;
    enum stream_dir                dir;
    BOOL                           is_ex;
    BOOL                           no_decrypt;
    BOOL                           finalized;
    BOOL                           failed;
    ULONGLONG                      total_bytes;
    PFNCryptStreamOutputCallback   cb;
    PFNCryptStreamOutputCallbackEx cb_ex;
    void                          *cb_ctxt;
    /* Cipher state */
    BCRYPT_ALG_HANDLE              alg;
    BCRYPT_KEY_HANDLE              key;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth_info;
    BYTE                           cek[32];
    BYTE                           nonce_or_iv[16];
    BYTE                           mac_ctx[16];
    BYTE                           tag[16];
    BOOL                           is_gcm;
    DWORD                          block_len;
    DWORD                          tag_len;
    /* Protect buffering */
    struct byte_buf                pt_buf;
    /* Unprotect state */
    enum unprotect_phase           phase;
    struct byte_buf                hdr_buf;
    struct parsed_cms_header       cms_hdr;
    BOOL                           has_cms_hdr;
    struct byte_buf                ct_buf;
    /* Payload framing state */
    SIZE_T                         def_remaining;
    enum chunk_parse_state         cstate;
    SIZE_T                         chunk_len_bytes_left;
    SIZE_T                         chunk_data_left;
    SIZE_T                         constructed_def_left;
    DWORD                          outer_eocs_needed;
    DWORD                          outer_eoc_byte_idx;
};

static struct protect_stream *get_stream(NCRYPT_STREAM_HANDLE h)
{
    struct protect_stream *s = (struct protect_stream *)h;
    if (!s || s->magic != MAGIC_STREAM) return NULL;
    return s;
}

static void free_stream(struct protect_stream *s)
{
    if (!s) return;
    s->magic = 0;
    if (s->key) BCryptDestroyKey(s->key);
    if (s->alg) BCryptCloseAlgorithmProvider(s->alg, 0);
    SecureZeroMemory(s->cek, sizeof(s->cek));
    SecureZeroMemory(s->nonce_or_iv, sizeof(s->nonce_or_iv));
    SecureZeroMemory(s->mac_ctx, sizeof(s->mac_ctx));
    SecureZeroMemory(s->tag, sizeof(s->tag));
    buf_free(&s->pt_buf);
    buf_free(&s->hdr_buf);
    buf_free(&s->ct_buf);
    if (s->has_cms_hdr) free_parsed_cms_header(&s->cms_hdr);
    free(s);
}

static SECURITY_STATUS invoke_stream_cb(struct protect_stream *s, const BYTE *data, SIZE_T len,
                                        NCRYPT_DESCRIPTOR_HANDLE hDesc, BOOL fFinal)
{
    if (s->is_ex)
        return s->cb_ex(s->cb_ctxt, data, len, hDesc, fFinal);
    return s->cb(s->cb_ctxt, data, len, fFinal);
}

SECURITY_STATUS WINAPI NCryptStreamOpenToProtect(NCRYPT_DESCRIPTOR_HANDLE hDescriptor, DWORD dwFlags,
                                                 HWND hWnd, NCRYPT_PROTECT_STREAM_INFO *pStreamInfo,
                                                 NCRYPT_STREAM_HANDLE *phStream)
{
    static const DWORD allowed_flags = NCRYPT_SILENT_FLAG | 0x80u | NCRYPT_PROTECT_STREAM_CALL;
    struct protection_descriptor *desc;
    struct protect_stream *s = NULL;
    struct byte_buf recip_set = {0}, alg_id = {0}, hdr = {0};
    BYTE ver = 2;
    NTSTATUS nt;
    SECURITY_STATUS st;

    TRACE("(%p, %#lx, %p, %p, %p)\n", hDescriptor, dwFlags, hWnd, pStreamInfo, phStream);

    if (!phStream || !pStreamInfo || !pStreamInfo->pfnStreamOutput)
        return NTE_INVALID_PARAMETER;
    *phStream = NULL;

    if (!(desc = get_descriptor(hDescriptor))) return NTE_INVALID_HANDLE;
    if (dwFlags & ~allowed_flags) return NTE_BAD_FLAGS;

    s = calloc(1, sizeof(*s));
    if (!s) return NTE_NO_MEMORY;
    s->magic = MAGIC_STREAM;
    s->dir = STREAM_PROTECT;
    s->cb = pStreamInfo->pfnStreamOutput;
    s->cb_ctxt = pStreamInfo->pvCallbackCtxt;
    s->is_gcm = TRUE;
    s->block_len = 16;
    s->tag_len = 16;

    if (BCryptGenRandom(NULL, s->cek, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS ||
        BCryptGenRandom(NULL, s->nonce_or_iv, 12, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != STATUS_SUCCESS)
    {
        st = NTE_INTERNAL_ERROR;
        goto fail;
    }

    st = encode_recipient_infos(desc, s->cek, &recip_set);
    if (st != ERROR_SUCCESS) goto fail;

    nt = BCryptOpenAlgorithmProvider(&s->alg, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (nt == STATUS_SUCCESS)
        nt = BCryptSetProperty(s->alg, BCRYPT_CHAINING_MODE, (UCHAR *)BCRYPT_CHAIN_MODE_GCM,
                               sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    if (nt == STATUS_SUCCESS)
        nt = BCryptGenerateSymmetricKey(s->alg, &s->key, NULL, 0, s->cek, 32, 0);
    if (nt != STATUS_SUCCESS)
    {
        st = ncrypt_map_ntstatus(nt);
        goto fail;
    }

    memset(&s->auth_info, 0, sizeof(s->auth_info));
    s->auth_info.cbSize = sizeof(s->auth_info);
    s->auth_info.dwInfoVersion = BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION;
    s->auth_info.pbNonce = s->nonce_or_iv;
    s->auth_info.cbNonce = 12;
    s->auth_info.pbTag = s->tag;
    s->auth_info.cbTag = 16;
    s->auth_info.pbMacContext = s->mac_ctx;
    s->auth_info.cbMacContext = sizeof(s->mac_ctx);
    s->auth_info.dwFlags = BCRYPT_AUTH_MODE_CHAIN_CALLS_FLAG;

    /* Build indefinite-length BER CMS header up through [0] constructed encryptedContent (A0 80) */
    if (!encode_aes256_gcm_alg_id(s->nonce_or_iv, &alg_id) ||
        !buf_append(&hdr, "\x30\x80", 2) ||
        !der_append_tlv(&hdr, 0x06, oid_enveloped_data, sizeof(oid_enveloped_data)) ||
        !buf_append(&hdr, "\xa0\x80\x30\x80", 4) ||
        !der_append_tlv(&hdr, 0x02, &ver, 1) ||
        !buf_append(&hdr, recip_set.data, recip_set.len) ||
        !buf_append(&hdr, "\x30\x80", 2) ||
        !der_append_tlv(&hdr, 0x06, oid_data, sizeof(oid_data)) ||
        !buf_append(&hdr, alg_id.data, alg_id.len) ||
        !buf_append(&hdr, "\xa0\x80", 2))
    {
        st = NTE_NO_MEMORY;
        goto fail;
    }

    /* Immediately emit CMS header inside OpenToProtect */
    st = invoke_stream_cb(s, hdr.data, hdr.len, NULL, FALSE);
    buf_free(&hdr);
    buf_free(&recip_set);
    buf_free(&alg_id);
    if (st != ERROR_SUCCESS)
    {
        free_stream(s);
        return st;
    }

    *phStream = (NCRYPT_STREAM_HANDLE)s;
    return ERROR_SUCCESS;

fail:
    buf_free(&hdr);
    buf_free(&recip_set);
    buf_free(&alg_id);
    free_stream(s);
    return st;
}

SECURITY_STATUS WINAPI NCryptStreamOpenToUnprotect(NCRYPT_PROTECT_STREAM_INFO *pStreamInfo, DWORD dwFlags,
                                                   HWND hWnd, NCRYPT_STREAM_HANDLE *phStream)
{
    static const DWORD allowed_flags = NCRYPT_SILENT_FLAG | 0x80u | NCRYPT_PROTECT_STREAM_CALL;
    struct protect_stream *s;

    TRACE("(%p, %#lx, %p, %p)\n", pStreamInfo, dwFlags, hWnd, phStream);

    if (!phStream || !pStreamInfo || !pStreamInfo->pfnStreamOutput)
        return NTE_INVALID_PARAMETER;
    *phStream = NULL;
    if (dwFlags & ~allowed_flags) return NTE_BAD_FLAGS;

    s = calloc(1, sizeof(*s));
    if (!s) return NTE_NO_MEMORY;
    s->magic = MAGIC_STREAM;
    s->dir = STREAM_UNPROTECT;
    s->is_ex = FALSE;
    s->cb = pStreamInfo->pfnStreamOutput;
    s->cb_ctxt = pStreamInfo->pvCallbackCtxt;
    s->phase = UNP_HEADER;

    *phStream = (NCRYPT_STREAM_HANDLE)s;
    return ERROR_SUCCESS;
}

SECURITY_STATUS WINAPI NCryptStreamOpenToUnprotectEx(NCRYPT_PROTECT_STREAM_INFO_EX *pStreamInfo, DWORD dwFlags,
                                                     HWND hWnd, NCRYPT_STREAM_HANDLE *phStream)
{
    static const DWORD allowed_flags = NCRYPT_UNPROTECT_NO_DECRYPT | NCRYPT_SILENT_FLAG | 0x80u;
    struct protect_stream *s;

    TRACE("(%p, %#lx, %p, %p)\n", pStreamInfo, dwFlags, hWnd, phStream);

    if (!phStream || !pStreamInfo || !pStreamInfo->pfnStreamOutputEx)
        return NTE_INVALID_PARAMETER;
    *phStream = NULL;
    if (dwFlags & ~allowed_flags) return NTE_BAD_FLAGS;

    s = calloc(1, sizeof(*s));
    if (!s) return NTE_NO_MEMORY;
    s->magic = MAGIC_STREAM;
    s->dir = STREAM_UNPROTECT;
    s->is_ex = TRUE;
    s->no_decrypt = !!(dwFlags & NCRYPT_UNPROTECT_NO_DECRYPT);
    s->cb_ex = pStreamInfo->pfnStreamOutputEx;
    s->cb_ctxt = pStreamInfo->pvCallbackCtxt;
    s->phase = UNP_HEADER;

    *phStream = (NCRYPT_STREAM_HANDLE)s;
    return ERROR_SUCCESS;
}

static SECURITY_STATUS stream_protect_update(struct protect_stream *s, const BYTE *pbData, SIZE_T cbData, BOOL fFinal)
{
    SECURITY_STATUS st;
    NTSTATUS nt;

    if (cbData && !buf_append(&s->pt_buf, pbData, cbData))
        return NTE_NO_MEMORY;

    /* Emit full 4096-byte (16-byte aligned) chunks while streaming */
    while (s->pt_buf.len >= STREAM_CHUNK_SIZE && (!fFinal || s->pt_buf.len > STREAM_CHUNK_SIZE))
    {
        BYTE ct[STREAM_CHUNK_SIZE];
        struct byte_buf tlv = {0};
        ULONG out_len = 0;

        nt = BCryptEncrypt(s->key, s->pt_buf.data, STREAM_CHUNK_SIZE, &s->auth_info,
                           NULL, 0, ct, sizeof(ct), &out_len, 0);
        if (nt != STATUS_SUCCESS) return ncrypt_map_ntstatus(nt);

        if (!der_append_tlv(&tlv, 0x04, ct, out_len))
        {
            buf_free(&tlv);
            return NTE_NO_MEMORY;
        }

        s->pt_buf.len -= STREAM_CHUNK_SIZE;
        if (s->pt_buf.len)
            memmove(s->pt_buf.data, s->pt_buf.data + STREAM_CHUNK_SIZE, s->pt_buf.len);

        st = invoke_stream_cb(s, tlv.data, tlv.len, NULL, FALSE);
        buf_free(&tlv);
        if (st != ERROR_SUCCESS) return st;
    }

    if (fFinal)
    {
        SIZE_T rem = s->pt_buf.len;
        BYTE *ct_and_tag = malloc(rem + 16);
        BYTE dummy = 0;
        ULONG out_len = 0;
        struct byte_buf final_buf = {0};
        static const BYTE eoc5[10] = { 0,0, 0,0, 0,0, 0,0, 0,0 };

        if (!ct_and_tag) return NTE_NO_MEMORY;

        s->auth_info.dwFlags &= ~BCRYPT_AUTH_MODE_CHAIN_CALLS_FLAG;
        nt = BCryptEncrypt(s->key, rem ? s->pt_buf.data : NULL, (ULONG)rem, &s->auth_info,
                           NULL, 0, rem ? ct_and_tag : &dummy, (ULONG)rem, &out_len, 0);
        if (nt != STATUS_SUCCESS)
        {
            free(ct_and_tag);
            return ncrypt_map_ntstatus(nt);
        }
        memcpy(ct_and_tag + out_len, s->tag, 16);

        if (!der_append_tlv(&final_buf, 0x04, ct_and_tag, (SIZE_T)out_len + 16) ||
            !buf_append(&final_buf, eoc5, sizeof(eoc5)))
        {
            free(ct_and_tag);
            buf_free(&final_buf);
            return NTE_NO_MEMORY;
        }
        free(ct_and_tag);
        s->pt_buf.len = 0;
        s->finalized = TRUE;

        st = invoke_stream_cb(s, final_buf.data, final_buf.len, NULL, TRUE);
        buf_free(&final_buf);
        return st;
    }

    return ERROR_SUCCESS;
}

static SECURITY_STATUS feed_payload_bytes(struct protect_stream *s, const BYTE *data, SIZE_T len)
{
    SIZE_T pos = 0;

    if (!s->cms_hdr.content_constructed)
    {
        if (s->cstate == CHUNK_DATA && s->def_remaining > 0)
        {
            SIZE_T take = min(len, s->def_remaining);
            if (take && !buf_append(&s->ct_buf, data, take)) return NTE_NO_MEMORY;
            pos += take;
            s->def_remaining -= take;
            if (s->def_remaining == 0)
                s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
        }
    }

    while (pos < len)
    {
        BYTE b = data[pos];
        switch (s->cstate)
        {
        case CHUNK_TAG:
            if (!s->cms_hdr.content_indefinite && s->constructed_def_left == 0)
            {
                s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
                continue;
            }
            if (b == 0x00 && s->cms_hdr.content_indefinite)
            {
                pos++;
                s->cstate = CHUNK_EOC_SECOND;
            }
            else if (b == 0x04)
            {
                if (!s->cms_hdr.content_indefinite)
                {
                    if (s->constructed_def_left < 2) return NTE_BAD_DATA;
                    s->constructed_def_left--;
                }
                pos++;
                s->cstate = CHUNK_LEN_FIRST;
            }
            else
            {
                return NTE_BAD_DATA;
            }
            break;

        case CHUNK_EOC_SECOND:
            if (b != 0x00) return NTE_BAD_DATA;
            pos++;
            s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
            break;

        case CHUNK_LEN_FIRST:
            pos++;
            if (!s->cms_hdr.content_indefinite) s->constructed_def_left--;
            if ((b & 0x80) == 0)
            {
                s->chunk_data_left = b;
                if (!s->cms_hdr.content_indefinite && s->chunk_data_left > s->constructed_def_left)
                    return NTE_BAD_DATA;
                if (s->chunk_data_left)
                    s->cstate = CHUNK_DATA;
                else if (!s->cms_hdr.content_indefinite && s->constructed_def_left == 0)
                    s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
                else
                    s->cstate = CHUNK_TAG;
            }
            else
            {
                SIZE_T nb = b & 0x7f;
                if (nb == 0 || nb > 4) return NTE_BAD_DATA;
                if (!s->cms_hdr.content_indefinite && s->constructed_def_left < nb)
                    return NTE_BAD_DATA;
                s->chunk_len_bytes_left = nb;
                s->chunk_data_left = 0;
                s->cstate = CHUNK_LEN_MORE;
            }
            break;

        case CHUNK_LEN_MORE:
            pos++;
            if (!s->cms_hdr.content_indefinite) s->constructed_def_left--;
            s->chunk_data_left = (s->chunk_data_left << 8) | b;
            s->chunk_len_bytes_left--;
            if (s->chunk_len_bytes_left == 0)
            {
                if (!s->cms_hdr.content_indefinite && s->chunk_data_left > s->constructed_def_left)
                    return NTE_BAD_DATA;
                if (s->chunk_data_left)
                    s->cstate = CHUNK_DATA;
                else if (!s->cms_hdr.content_indefinite && s->constructed_def_left == 0)
                    s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
                else
                    s->cstate = CHUNK_TAG;
            }
            break;

        case CHUNK_DATA:
        {
            SIZE_T take = min(len - pos, s->chunk_data_left);
            if (!buf_append(&s->ct_buf, data + pos, take)) return NTE_NO_MEMORY;
            pos += take;
            s->chunk_data_left -= take;
            if (!s->cms_hdr.content_indefinite) s->constructed_def_left -= take;
            if (s->chunk_data_left == 0)
            {
                if (!s->cms_hdr.content_indefinite && s->constructed_def_left == 0)
                    s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
                else
                    s->cstate = CHUNK_TAG;
            }
            break;
        }

        case CHUNK_OUTER_EOC:
            if (b != 0x00) return NTE_BAD_DATA;
            pos++;
            s->outer_eoc_byte_idx++;
            if (s->outer_eoc_byte_idx == s->outer_eocs_needed * 2)
                s->cstate = CHUNK_DONE;
            break;

        case CHUNK_DONE:
            return NTE_BAD_DATA;
        }
    }

    return ERROR_SUCCESS;
}

static SECURITY_STATUS stream_unprotect_process_ct(struct protect_stream *s, BOOL fFinal)
{
    NTSTATUS nt;
    SECURITY_STATUS st;

    if (s->is_gcm)
    {
        /* While streaming, hold back trailing tag_len bytes and decrypt 16-byte aligned chunks */
        while (!fFinal && s->ct_buf.len >= s->tag_len + 16)
        {
            SIZE_T avail = (s->ct_buf.len - s->tag_len) & ~(SIZE_T)15;
            ULONG chunk, out_len = 0;
            BYTE *pt;
            if (!avail) break;
            chunk = avail > MAX_BCRYPT_CHUNK ? MAX_BCRYPT_CHUNK : (ULONG)avail;
            pt = malloc(chunk);
            if (!pt) return NTE_NO_MEMORY;
            nt = BCryptDecrypt(s->key, s->ct_buf.data, chunk, &s->auth_info,
                               NULL, 0, pt, chunk, &out_len, 0);
            if (nt != STATUS_SUCCESS)
            {
                SecureZeroMemory(pt, chunk);
                free(pt);
                return NTE_DECRYPTION_FAILURE;
            }
            s->ct_buf.len -= chunk;
            if (s->ct_buf.len)
                memmove(s->ct_buf.data, s->ct_buf.data + chunk, s->ct_buf.len);
            st = invoke_stream_cb(s, pt, out_len, NULL, FALSE);
            SecureZeroMemory(pt, chunk);
            free(pt);
            if (st != ERROR_SUCCESS) return st;
        }

        if (fFinal)
        {
            SIZE_T pt_len;
            BYTE *pt = NULL, dummy = 0;
            ULONG out_len = 0;

            if (s->cstate != CHUNK_DONE) return NTE_BAD_DATA;
            if (s->ct_buf.len < s->tag_len) return NTE_BAD_DATA;

            while (s->ct_buf.len - s->tag_len > MAX_BCRYPT_CHUNK)
            {
                BYTE *chunk_pt = malloc(MAX_BCRYPT_CHUNK);
                ULONG chunk_out = 0;
                if (!chunk_pt) return NTE_NO_MEMORY;
                nt = BCryptDecrypt(s->key, s->ct_buf.data, MAX_BCRYPT_CHUNK, &s->auth_info,
                                   NULL, 0, chunk_pt, MAX_BCRYPT_CHUNK, &chunk_out, 0);
                if (nt != STATUS_SUCCESS)
                {
                    SecureZeroMemory(chunk_pt, MAX_BCRYPT_CHUNK);
                    free(chunk_pt);
                    return NTE_DECRYPTION_FAILURE;
                }
                s->ct_buf.len -= MAX_BCRYPT_CHUNK;
                memmove(s->ct_buf.data, s->ct_buf.data + MAX_BCRYPT_CHUNK, s->ct_buf.len);
                st = invoke_stream_cb(s, chunk_pt, chunk_out, NULL, FALSE);
                SecureZeroMemory(chunk_pt, MAX_BCRYPT_CHUNK);
                free(chunk_pt);
                if (st != ERROR_SUCCESS) return st;
            }

            pt_len = s->ct_buf.len - s->tag_len;
            memcpy(s->tag, s->ct_buf.data + pt_len, s->tag_len);
            if (pt_len && !(pt = malloc(pt_len))) return NTE_NO_MEMORY;

            s->auth_info.dwFlags &= ~BCRYPT_AUTH_MODE_CHAIN_CALLS_FLAG;
            nt = BCryptDecrypt(s->key, pt_len ? s->ct_buf.data : NULL, (ULONG)pt_len, &s->auth_info,
                               NULL, 0, pt_len ? pt : &dummy, (ULONG)pt_len, &out_len, 0);
            if (nt != STATUS_SUCCESS)
            {
                if (pt) { SecureZeroMemory(pt, pt_len); free(pt); }
                return NTE_DECRYPTION_FAILURE;
            }

            s->ct_buf.len = 0;
            s->finalized = TRUE;
            st = invoke_stream_cb(s, pt, out_len, NULL, TRUE);
            if (pt) { SecureZeroMemory(pt, pt_len); free(pt); }
            return st;
        }
    }
    else
    {
        /* CBC mode: hold back at least 1 block until fFinal for PKCS#7 unpadding */
        while (!fFinal && s->ct_buf.len > s->block_len)
        {
            SIZE_T avail = ((s->ct_buf.len - 1) / s->block_len) * s->block_len;
            ULONG chunk, out_len = 0;
            BYTE *pt;
            if (!avail) break;
            chunk = avail > MAX_BCRYPT_CHUNK ? MAX_BCRYPT_CHUNK : (ULONG)avail;
            pt = malloc(chunk);
            if (!pt) return NTE_NO_MEMORY;
            nt = BCryptDecrypt(s->key, s->ct_buf.data, chunk, NULL,
                               s->nonce_or_iv, s->block_len, pt, chunk, &out_len, 0);
            if (nt != STATUS_SUCCESS)
            {
                SecureZeroMemory(pt, chunk);
                free(pt);
                return NTE_DECRYPTION_FAILURE;
            }
            s->ct_buf.len -= chunk;
            if (s->ct_buf.len)
                memmove(s->ct_buf.data, s->ct_buf.data + chunk, s->ct_buf.len);
            st = invoke_stream_cb(s, pt, out_len, NULL, FALSE);
            SecureZeroMemory(pt, chunk);
            free(pt);
            if (st != ERROR_SUCCESS) return st;
        }

        if (fFinal)
        {
            SIZE_T ct_len;
            BYTE *pt;
            ULONG out_len = 0;

            if (s->cstate != CHUNK_DONE) return NTE_BAD_DATA;
            if (!s->ct_buf.len || (s->ct_buf.len % s->block_len) != 0)
                return NTE_DECRYPTION_FAILURE;

            while (s->ct_buf.len > MAX_BCRYPT_CHUNK)
            {
                BYTE *chunk_pt = malloc(MAX_BCRYPT_CHUNK);
                ULONG chunk_out = 0;
                if (!chunk_pt) return NTE_NO_MEMORY;
                nt = BCryptDecrypt(s->key, s->ct_buf.data, MAX_BCRYPT_CHUNK, NULL,
                                   s->nonce_or_iv, s->block_len, chunk_pt, MAX_BCRYPT_CHUNK, &chunk_out, 0);
                if (nt != STATUS_SUCCESS)
                {
                    SecureZeroMemory(chunk_pt, MAX_BCRYPT_CHUNK);
                    free(chunk_pt);
                    return NTE_DECRYPTION_FAILURE;
                }
                s->ct_buf.len -= MAX_BCRYPT_CHUNK;
                memmove(s->ct_buf.data, s->ct_buf.data + MAX_BCRYPT_CHUNK, s->ct_buf.len);
                st = invoke_stream_cb(s, chunk_pt, chunk_out, NULL, FALSE);
                SecureZeroMemory(chunk_pt, MAX_BCRYPT_CHUNK);
                free(chunk_pt);
                if (st != ERROR_SUCCESS) return st;
            }

            ct_len = s->ct_buf.len;
            pt = malloc(ct_len);
            if (!pt) return NTE_NO_MEMORY;
            nt = BCryptDecrypt(s->key, s->ct_buf.data, (ULONG)ct_len, NULL,
                               s->nonce_or_iv, s->block_len, pt, (ULONG)ct_len, &out_len,
                               BCRYPT_BLOCK_PADDING);
            if (nt != STATUS_SUCCESS)
            {
                SecureZeroMemory(pt, ct_len);
                free(pt);
                return NTE_DECRYPTION_FAILURE;
            }
            s->ct_buf.len = 0;
            s->finalized = TRUE;
            st = invoke_stream_cb(s, pt, out_len, NULL, TRUE);
            SecureZeroMemory(pt, ct_len);
            free(pt);
            return st;
        }
    }

    return ERROR_SUCCESS;
}

static SECURITY_STATUS stream_unprotect_update(struct protect_stream *s, const BYTE *pbData, SIZE_T cbData, BOOL fFinal)
{
    SECURITY_STATUS st;

    if (s->phase == UNP_SKIP_DECRYPT)
    {
        if (fFinal) s->finalized = TRUE;
        return ERROR_SUCCESS;
    }

    if (s->phase == UNP_HEADER)
    {
        enum tlv_status tst;
        SIZE_T tail_len;
        BYTE *tail = NULL;

        if (cbData && !buf_append(&s->hdr_buf, pbData, cbData))
        {
            st = NTE_NO_MEMORY;
            goto header_fail;
        }
        if (s->hdr_buf.len > MAX_HEADER_BYTES || (s->hdr_buf.len > 0 && s->hdr_buf.data[0] != 0x30))
        {
            st = NTE_BAD_DATA;
            goto header_fail;
        }

        tst = parse_cms_header(s->hdr_buf.data, s->hdr_buf.len, &s->cms_hdr);
        if (tst == TLV_BAD)
        {
            st = NTE_BAD_DATA;
            goto header_fail;
        }
        if (tst == TLV_NEED_MORE)
        {
            if (fFinal)
            {
                st = NTE_BAD_DATA;
                goto header_fail;
            }
            return ERROR_SUCCESS;
        }

        s->has_cms_hdr = TRUE;

        /* Deliver descriptor via Ex callback if requested */
        if (s->is_ex)
        {
            struct protection_descriptor *desc = descriptor_from_parsed_header(&s->cms_hdr);
            if (!desc)
            {
                st = NTE_NO_MEMORY;
                goto header_fail;
            }
            st = invoke_stream_cb(s, NULL, 0, (NCRYPT_DESCRIPTOR_HANDLE)desc,
                                  s->no_decrypt ? fFinal : FALSE);
            if (st != ERROR_SUCCESS)
            {
                free_descriptor(desc);
                goto header_fail;
            }
        }

        if (s->no_decrypt)
        {
            s->phase = UNP_SKIP_DECRYPT;
            if (fFinal) s->finalized = TRUE;
            buf_free(&s->hdr_buf);
            return ERROR_SUCCESS;
        }

        st = unwrap_cek_from_header(&s->cms_hdr, s->cek);
        if (st != ERROR_SUCCESS) goto header_fail;

        /* Initialize streaming cipher */
        {
            NTSTATUS nt;
            const WCHAR *mode = s->cms_hdr.is_gcm ? BCRYPT_CHAIN_MODE_GCM : BCRYPT_CHAIN_MODE_CBC;
            ULONG mode_size = s->cms_hdr.is_gcm ? sizeof(BCRYPT_CHAIN_MODE_GCM) : sizeof(BCRYPT_CHAIN_MODE_CBC);

            s->is_gcm = s->cms_hdr.is_gcm;
            s->block_len = s->cms_hdr.block_len;
            s->tag_len = s->cms_hdr.tag_len;
            memcpy(s->nonce_or_iv, s->cms_hdr.iv_or_nonce, s->cms_hdr.iv_or_nonce_len);

            nt = BCryptOpenAlgorithmProvider(&s->alg, cms_cipher_bcrypt_alg(s->cms_hdr.cipher), NULL, 0);
            if (nt == STATUS_SUCCESS)
                nt = BCryptSetProperty(s->alg, BCRYPT_CHAINING_MODE, (UCHAR *)mode, mode_size, 0);
            if (nt == STATUS_SUCCESS)
                nt = BCryptGenerateSymmetricKey(s->alg, &s->key, NULL, 0, s->cek, s->cms_hdr.cek_len, 0);
            if (nt != STATUS_SUCCESS)
            {
                st = ncrypt_map_ntstatus(nt);
                goto header_fail;
            }

            if (s->is_gcm)
            {
                memset(&s->auth_info, 0, sizeof(s->auth_info));
                s->auth_info.cbSize = sizeof(s->auth_info);
                s->auth_info.dwInfoVersion = BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO_VERSION;
                s->auth_info.pbNonce = s->nonce_or_iv;
                s->auth_info.cbNonce = s->cms_hdr.iv_or_nonce_len;
                s->auth_info.pbTag = s->tag;
                s->auth_info.cbTag = s->tag_len;
                s->auth_info.pbMacContext = s->mac_ctx;
                s->auth_info.cbMacContext = sizeof(s->mac_ctx);
                s->auth_info.dwFlags = BCRYPT_AUTH_MODE_CHAIN_CALLS_FLAG;
            }
        }

        s->outer_eocs_needed = s->cms_hdr.open_indef_containers;
        s->outer_eoc_byte_idx = 0;
        if (!s->cms_hdr.content_constructed)
        {
            s->def_remaining = s->cms_hdr.content_def_len;
            s->cstate = (s->def_remaining == 0) ? (s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE) : CHUNK_DATA;
        }
        else
        {
            s->constructed_def_left = s->cms_hdr.content_def_len;
            if (!s->cms_hdr.content_indefinite && s->constructed_def_left == 0)
                s->cstate = s->outer_eocs_needed ? CHUNK_OUTER_EOC : CHUNK_DONE;
            else
                s->cstate = CHUNK_TAG;
        }

        tail_len = s->hdr_buf.len - s->cms_hdr.header_consumed;
        if (tail_len)
        {
            tail = malloc(tail_len);
            if (!tail)
            {
                st = NTE_NO_MEMORY;
                goto header_fail;
            }
            memcpy(tail, s->hdr_buf.data + s->cms_hdr.header_consumed, tail_len);
        }
        buf_free(&s->hdr_buf);
        s->phase = UNP_PAYLOAD;

        if (tail)
        {
            st = feed_payload_bytes(s, tail, tail_len);
            free(tail);
            if (st != ERROR_SUCCESS)
            {
                s->failed = TRUE;
                return st;
            }
        }

        st = stream_unprotect_process_ct(s, fFinal);
        if (st != ERROR_SUCCESS) s->failed = TRUE;
        return st;

    header_fail:
        if (s->key) { BCryptDestroyKey(s->key); s->key = NULL; }
        if (s->alg) { BCryptCloseAlgorithmProvider(s->alg, 0); s->alg = NULL; }
        SecureZeroMemory(s->cek, sizeof(s->cek));
        SecureZeroMemory(s->nonce_or_iv, sizeof(s->nonce_or_iv));
        SecureZeroMemory(s->mac_ctx, sizeof(s->mac_ctx));
        SecureZeroMemory(s->tag, sizeof(s->tag));
        buf_free(&s->hdr_buf);
        if (s->has_cms_hdr)
        {
            free_parsed_cms_header(&s->cms_hdr);
            s->has_cms_hdr = FALSE;
        }
        s->failed = TRUE;
        return st;
    }

    /* UNP_PAYLOAD */
    if (cbData)
    {
        st = feed_payload_bytes(s, pbData, cbData);
        if (st != ERROR_SUCCESS)
        {
            s->failed = TRUE;
            return st;
        }
    }
    st = stream_unprotect_process_ct(s, fFinal);
    if (st != ERROR_SUCCESS) s->failed = TRUE;
    return st;
}

SECURITY_STATUS WINAPI NCryptStreamUpdate(NCRYPT_STREAM_HANDLE hStream, const BYTE *pbData,
                                          SIZE_T cbData, BOOL fFinal)
{
    struct protect_stream *s = get_stream(hStream);

    TRACE("(%p, %p, %Iu, %d)\n", hStream, pbData, cbData, fFinal);

    if (!s || s->finalized || s->failed) return NTE_INVALID_HANDLE;
    if (!pbData && cbData) return NTE_INVALID_PARAMETER;
    if (s->total_bytes + cbData < s->total_bytes) return STATUS_INTEGER_OVERFLOW;
    s->total_bytes += cbData;

    if (s->dir == STREAM_PROTECT)
        return stream_protect_update(s, pbData, cbData, fFinal);
    return stream_unprotect_update(s, pbData, cbData, fFinal);
}

SECURITY_STATUS WINAPI NCryptStreamClose(NCRYPT_STREAM_HANDLE hStream)
{
    struct protect_stream *s = get_stream(hStream);

    TRACE("(%p)\n", hStream);

    if (!s) return NTE_INVALID_HANDLE;
    free_stream(s);
    return ERROR_SUCCESS;
}
