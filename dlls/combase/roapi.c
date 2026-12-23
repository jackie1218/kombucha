/*
 * Copyright 2014 Martin Storsjo
 * Copyright 2016 Michael Müller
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
#define COBJMACROS
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "objbase.h"
#include "oleauto.h"
#include "ctxtcall.h"
#include "comsvcs.h"
#include "initguid.h"
#include "roapi.h"
#include "roparameterizediid.h"
#include "roerrorapi.h"
#include "weakreference.h"
#include "winstring.h"
#include "errhandlingapi.h"
#include "appmodel.h"
#include "winsvc.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Diagnostics
#include "windows.foundation.diagnostics.h"

#include "combase_private.h"

#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(combase);

#define EXCEPTION_RO_ORIGINATEERROR  0x40080201u
#define EXCEPTION_RO_TRANSFORMERROR  0x40080202u
#define RO_ERROR_MAX_MESSAGE_LEN     512u
#define RO_CLASSID_MAX_LEN           256u
#define RO_ERROR_REPORTING_VALID_MASK 0x0000000Fu

DEFINE_GUID(IID_IActivatableClassRegistration, 0x9371ae03, 0x64b0, 0x4f7c, 0x82, 0x3a, 0x1e, 0x8b, 0x12, 0x35, 0x2c, 0x44);
DEFINE_GUID(IID_ILanguageExceptionErrorInfo,   0x04a2dbf3, 0xdf83, 0x116c, 0x09, 0x46, 0x08, 0x12, 0xab, 0xf6, 0xe0, 0x7d);
DEFINE_GUID(IID_ILanguageExceptionErrorInfo2,  0x5746e5c4, 0x5b97, 0x424c, 0xb6, 0x20, 0x28, 0x22, 0x91, 0x57, 0x34, 0xdd);
DEFINE_GUID(IID_IRestrictedErrorInfoContext,   0x22bf789e, 0x94f7, 0x460f, 0xa3, 0x89, 0xd1, 0xfa, 0x18, 0x93, 0x9d, 0x55);

/* WinRT ActivationType / RegistrationScope / ThreadingType */
typedef enum
{
    ActivationType_InProcess    = 0,
    ActivationType_OutOfProcess = 1,
} ActivationType;

typedef enum
{
    RegistrationScope_PerMachine = 0,
    RegistrationScope_PerUser    = 1,
    RegistrationScope_InboxApp   = 2,
} RegistrationScope;

typedef enum
{
    ThreadingType_BOTH = 0,
    ThreadingType_STA  = 1,
    ThreadingType_MTA  = 2,
} ThreadingType;

typedef struct IActivatableClassRegistration IActivatableClassRegistration;

typedef struct IActivatableClassRegistrationVtbl
{
    HRESULT (WINAPI *QueryInterface)(IActivatableClassRegistration *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(IActivatableClassRegistration *iface);
    ULONG   (WINAPI *Release)(IActivatableClassRegistration *iface);
    HRESULT (WINAPI *GetIids)(IActivatableClassRegistration *iface, ULONG *iid_count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IActivatableClassRegistration *iface, HSTRING *class_name);
    HRESULT (WINAPI *GetTrustLevel)(IActivatableClassRegistration *iface, TrustLevel *trust_level);
    HRESULT (WINAPI *get_ActivatableClassId)(IActivatableClassRegistration *iface, HSTRING *class_id);
    HRESULT (WINAPI *get_ActivationType)(IActivatableClassRegistration *iface, ActivationType *activation_type);
    HRESULT (WINAPI *get_RegistrationScope)(IActivatableClassRegistration *iface, RegistrationScope *scope);
    HRESULT (WINAPI *get_Attributes)(IActivatableClassRegistration *iface, void **attributes);
    HRESULT (WINAPI *get_DllPath)(IActivatableClassRegistration *iface, HSTRING *dll_path);
    HRESULT (WINAPI *get_ThreadingType)(IActivatableClassRegistration *iface, ThreadingType *threading_type);
    HRESULT (WINAPI *get_TrustLevel)(IActivatableClassRegistration *iface, TrustLevel *trust_level);
    HRESULT (WINAPI *get_ServerName)(IActivatableClassRegistration *iface, HSTRING *server_name);
} IActivatableClassRegistrationVtbl;

struct IActivatableClassRegistration
{
    const IActivatableClassRegistrationVtbl *lpVtbl;
};

typedef struct ILanguageExceptionErrorInfo2 ILanguageExceptionErrorInfo2;

typedef struct ILanguageExceptionErrorInfo2Vtbl
{
    HRESULT (WINAPI *QueryInterface)(ILanguageExceptionErrorInfo2 *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(ILanguageExceptionErrorInfo2 *iface);
    ULONG   (WINAPI *Release)(ILanguageExceptionErrorInfo2 *iface);
    HRESULT (WINAPI *GetLanguageException)(ILanguageExceptionErrorInfo2 *iface, IUnknown **language_exception);
    HRESULT (WINAPI *GetPreviousLanguageExceptionErrorInfo)(ILanguageExceptionErrorInfo2 *iface,
            ILanguageExceptionErrorInfo2 **previous);
    HRESULT (WINAPI *CapturePropagationContext)(ILanguageExceptionErrorInfo2 *iface, IUnknown *language_exception);
    HRESULT (WINAPI *GetPropagationContextHead)(ILanguageExceptionErrorInfo2 *iface,
            ILanguageExceptionErrorInfo2 **head);
} ILanguageExceptionErrorInfo2Vtbl;

struct ILanguageExceptionErrorInfo2
{
    const ILanguageExceptionErrorInfo2Vtbl *lpVtbl;
};

typedef struct IRestrictedErrorInfoContext IRestrictedErrorInfoContext;

typedef struct IRestrictedErrorInfoContextVtbl
{
    HRESULT (WINAPI *QueryInterface)(IRestrictedErrorInfoContext *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(IRestrictedErrorInfoContext *iface);
    ULONG   (WINAPI *Release)(IRestrictedErrorInfoContext *iface);
    HRESULT (WINAPI *GetContext)(IRestrictedErrorInfoContext *iface, UINT64 *context);
} IRestrictedErrorInfoContextVtbl;

struct IRestrictedErrorInfoContext
{
    const IRestrictedErrorInfoContextVtbl *lpVtbl;
};

/***********************************************************************
 *      Helpers: classid validation & dynamic factory registration
 */
static BOOL is_valid_classid(HSTRING classid)
{
    UINT32 len = 0;
    BOOL has_null = FALSE;

    if (!classid)
        return FALSE;

    WindowsGetStringRawBuffer(classid, &len);
    if (!len || len > RO_CLASSID_MAX_LEN)
        return FALSE;

    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return FALSE;

    return TRUE;
}

static SRWLOCK reg_factories_lock = SRWLOCK_INIT;
static struct list reg_factories = LIST_INIT(reg_factories);
static struct combase_hash reg_factories_hash;
static struct list reg_factory_cookies = LIST_INIT(reg_factory_cookies);

struct reg_factory_cookie
{
    struct list global_cookie_entry;
    struct list entries;
};

struct reg_factory_entry
{
    struct list global_entry;
    struct list hash_entry;
    struct list cookie_entry;
    HSTRING classid;
    DWORD classid_hash;
    PFNGETACTIVATIONFACTORY callback;
};

static void reg_factories_hash_grow(void)
{
    size_t new_count = reg_factories_hash.bucket_count ? reg_factories_hash.bucket_count * 2 : 32;
    struct list *new_buckets;
    struct reg_factory_entry *entry;
    size_t i;

    new_buckets = malloc(new_count * sizeof(*new_buckets));
    if (!new_buckets) return;
    for (i = 0; i < new_count; i++)
        list_init(&new_buckets[i]);

    reg_factories_hash.count = 0;
    LIST_FOR_EACH_ENTRY(entry, &reg_factories, struct reg_factory_entry, global_entry)
    {
        if (entry->hash_entry.next != &entry->hash_entry)
            list_remove(&entry->hash_entry);
        list_add_head(&new_buckets[entry->classid_hash & (new_count - 1)], &entry->hash_entry);
        reg_factories_hash.count++;
    }

    free(reg_factories_hash.buckets);
    reg_factories_hash.buckets = new_buckets;
    reg_factories_hash.bucket_count = new_count;
}

static struct reg_factory_entry *find_registered_factory_locked(const WCHAR *classid, DWORD hash)
{
    struct reg_factory_entry *entry;

    if (reg_factories_hash.buckets)
    {
        struct list *bucket = &reg_factories_hash.buckets[hash & (reg_factories_hash.bucket_count - 1)];
        LIST_FOR_EACH_ENTRY(entry, bucket, struct reg_factory_entry, hash_entry)
        {
            if (entry->classid_hash == hash && !wcscmp(WindowsGetStringRawBuffer(entry->classid, NULL), classid))
                return entry;
        }
    }
    else
    {
        LIST_FOR_EACH_ENTRY(entry, &reg_factories, struct reg_factory_entry, global_entry)
        {
            if (entry->classid_hash == hash && !wcscmp(WindowsGetStringRawBuffer(entry->classid, NULL), classid))
                return entry;
        }
    }
    return NULL;
}

static PFNGETACTIVATIONFACTORY find_registered_factory(const WCHAR *classid)
{
    struct reg_factory_entry *entry;
    PFNGETACTIVATIONFACTORY callback = NULL;
    DWORD hash = combase_hash_wstr(classid);

    AcquireSRWLockShared(&reg_factories_lock);
    entry = find_registered_factory_locked(classid, hash);
    if (entry) callback = entry->callback;
    ReleaseSRWLockShared(&reg_factories_lock);
    return callback;
}

/***********************************************************************
 *      AppxManifest.xml in-process server discovery (Tier 2)
 */
struct activatable_class_data
{
    ULONG size;
    DWORD unk;
    DWORD module_len;
    DWORD module_offset;
    DWORD threading_model;
};

enum class_origin
{
    CLASS_ORIGIN_APPX,
    CLASS_ORIGIN_ACTCTX,
    CLASS_ORIGIN_REGISTRY,
};

struct class_info
{
    enum class_origin origin;
    WCHAR *dll_path;
    WCHAR *server_name;
    ActivationType activation_type;
    RegistrationScope scope;
    ThreadingType threading_type;
    TrustLevel trust_level;
    BOOL has_trust_level;
};

static void free_class_info(struct class_info *info)
{
    free(info->dll_path);
    free(info->server_name);
    memset(info, 0, sizeof(*info));
}

static BOOL is_safe_relative_path(const WCHAR *path)
{
    const WCHAR *p = path;

    if (!p || !*p)
        return FALSE;
    if (p[0] == '\\' || p[0] == '/' || wcschr(p, ':'))
        return FALSE;

    while (*p)
    {
        const WCHAR *seg = p;
        size_t len = 0, trimmed;

        while (p[len] && p[len] != '\\' && p[len] != '/')
        {
            if (p[len] < 0x20)
                return FALSE;
            len++;
        }
        trimmed = len;
        while (trimmed > 0 && (seg[trimmed - 1] == ' ' || seg[trimmed - 1] == '.'))
            trimmed--;
        if (!trimmed && len > 0)
            return FALSE;
        if (len == 2 && seg[0] == '.' && seg[1] == '.')
            return FALSE;
        p += len;
        while (*p == '\\' || *p == '/')
            p++;
    }
    return TRUE;
}

static WCHAR *get_final_path_dup(const WCHAR *path)
{
    HANDLE h;
    DWORD needed, res;
    WCHAR *buf;

    h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;

    needed = GetFinalPathNameByHandleW(h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!needed)
    {
        CloseHandle(h);
        return NULL;
    }

    buf = malloc((needed + 1) * sizeof(WCHAR));
    if (!buf)
    {
        CloseHandle(h);
        return NULL;
    }

    res = GetFinalPathNameByHandleW(h, buf, needed + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(h);
    if (!res || res >= needed + 1)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

static BOOL verify_path_within_root(const WCHAR *root, const WCHAR *candidate)
{
    WCHAR *final_root, *final_cand;
    size_t rlen;
    BOOL ok = FALSE;

    final_cand = get_final_path_dup(candidate);
    if (!final_cand)
    {
        /* LoadLibraryExW auto-appends .dll when no extension/trailing dot is given;
         * resolve candidate + ".dll" as well, and fail closed if neither resolves. */
        size_t clen = wcslen(candidate);
        WCHAR *with_dll = malloc((clen + 5) * sizeof(WCHAR));
        if (with_dll)
        {
            memcpy(with_dll, candidate, clen * sizeof(WCHAR));
            memcpy(with_dll + clen, L".dll", 5 * sizeof(WCHAR));
            final_cand = get_final_path_dup(with_dll);
            free(with_dll);
        }
        if (!final_cand)
            return FALSE;
    }

    final_root = get_final_path_dup(root);
    if (final_root)
    {
        rlen = wcslen(final_root);
        while (rlen > 0 && (final_root[rlen - 1] == '\\' || final_root[rlen - 1] == '/'))
            rlen--;
        if (rlen > 0 && !wcsnicmp(final_cand, final_root, rlen) &&
            (final_cand[rlen] == '\\' || final_cand[rlen] == '/'))
            ok = TRUE;
        free(final_root);
    }

    free(final_cand);
    return ok;
}

static BOOL read_file_to_wide(const WCHAR *path, WCHAR **out_text, size_t *out_len)
{
    HANDLE file;
    LARGE_INTEGER file_size;
    DWORD bytes_read = 0;
    BYTE *raw;
    WCHAR *wbuf;
    int wlen;

    *out_text = NULL;
    *out_len = 0;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!GetFileSizeEx(file, &file_size) || file_size.QuadPart <= 0 || file_size.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(file);
        return FALSE;
    }

    raw = malloc((size_t)file_size.QuadPart + 2);
    if (!raw)
    {
        CloseHandle(file);
        return FALSE;
    }

    if (!ReadFile(file, raw, (DWORD)file_size.QuadPart, &bytes_read, NULL) || bytes_read != (DWORD)file_size.QuadPart)
    {
        free(raw);
        CloseHandle(file);
        return FALSE;
    }
    CloseHandle(file);
    raw[bytes_read] = 0;
    raw[bytes_read + 1] = 0;

    if (bytes_read >= 2 && ((raw[0] == 0xFF && raw[1] == 0xFE) || (raw[0] == 0xFE && raw[1] == 0xFF)))
    {
        BOOL is_be = (raw[0] == 0xFE);
        size_t chars, i;

        if (bytes_read == 2 || ((bytes_read - 2) & 1))
        {
            free(raw);
            return FALSE;
        }
        chars = (bytes_read - 2) / sizeof(WCHAR);
        wbuf = malloc((chars + 1) * sizeof(WCHAR));
        if (!wbuf)
        {
            free(raw);
            return FALSE;
        }
        if (is_be)
        {
            for (i = 0; i < chars; i++)
                wbuf[i] = ((WCHAR)raw[2 + i * 2] << 8) | raw[2 + i * 2 + 1];
        }
        else
            memcpy(wbuf, raw + 2, chars * sizeof(WCHAR));
        wbuf[chars] = 0;
        free(raw);
        *out_text = wbuf;
        *out_len = chars;
        return TRUE;
    }
    else
    {
        const char *utf8 = (const char *)raw;
        DWORD utf8_len = bytes_read;

        if (utf8_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            utf8 += 3;
            utf8_len -= 3;
        }
        wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, utf8_len, NULL, 0);
        if (wlen <= 0)
        {
            free(raw);
            return FALSE;
        }
        wbuf = malloc((wlen + 1) * sizeof(WCHAR));
        if (!wbuf)
        {
            free(raw);
            return FALSE;
        }
        MultiByteToWideChar(CP_UTF8, 0, utf8, utf8_len, wbuf, wlen);
        wbuf[wlen] = 0;
        free(raw);
        *out_text = wbuf;
        *out_len = (size_t)wlen;
        return TRUE;
    }
}

static BOOL xml_is_space(WCHAR c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static BOOL xml_is_name_char(WCHAR c)
{
    return c && !xml_is_space(c) && c != '>' && c != '/' && c != '=' && c != '<' && c != '"' && c != '\'';
}

static BOOL xml_local_name_eq(const WCHAR *name, size_t len, const WCHAR *expected)
{
    const WCHAR *colon = wmemchr(name, ':', len);
    if (colon)
    {
        len -= (size_t)(colon - name) + 1;
        name = colon + 1;
    }
    return wcslen(expected) == len && !wmemcmp(name, expected, len);
}

static BOOL xml_find_attr(const WCHAR *attrs, size_t attrs_len, const WCHAR *attr_name,
                          const WCHAR **val_out, size_t *val_len_out)
{
    const WCHAR *p = attrs, *end = attrs + attrs_len;

    while (p < end)
    {
        const WCHAR *name_start, *val_start;
        size_t name_len, val_len;
        WCHAR quote;

        while (p < end && xml_is_space(*p)) p++;
        if (p >= end || *p == '/' || *p == '>') break;

        name_start = p;
        while (p < end && xml_is_name_char(*p)) p++;
        name_len = (size_t)(p - name_start);

        while (p < end && xml_is_space(*p)) p++;
        if (p >= end || *p != '=')
        {
            while (p < end && !xml_is_space(*p)) p++;
            continue;
        }
        p++;
        while (p < end && xml_is_space(*p)) p++;
        if (p >= end || (*p != '"' && *p != '\'')) break;
        quote = *p++;
        val_start = p;
        while (p < end && *p != quote) p++;
        val_len = (size_t)(p - val_start);
        if (p < end && *p == quote) p++;

        if (xml_local_name_eq(name_start, name_len, attr_name))
        {
            *val_out = val_start;
            *val_len_out = val_len;
            return TRUE;
        }
    }
    return FALSE;
}

static WCHAR *join_package_path(const WCHAR *root, const WCHAR *rel, size_t rel_len)
{
    size_t root_len = wcslen(root);
    size_t i;
    WCHAR *out;

    while (root_len > 0 && (root[root_len - 1] == '\\' || root[root_len - 1] == '/'))
        root_len--;

    out = malloc((root_len + 1 + rel_len + 1) * sizeof(WCHAR));
    if (!out)
        return NULL;

    memcpy(out, root, root_len * sizeof(WCHAR));
    out[root_len] = '\\';
    for (i = 0; i < rel_len; i++)
        out[root_len + 1 + i] = (rel[i] == '/') ? '\\' : rel[i];
    out[root_len + 1 + rel_len] = 0;
    return out;
}

static BOOL lookup_class_in_manifest(const WCHAR *manifest_path, const WCHAR *package_root,
                                     const WCHAR *classid, struct class_info *info)
{
    WCHAR *xml = NULL;
    size_t xml_len = 0;
    const WCHAR *p, *end;
    BOOL in_ext = FALSE, in_server = FALSE, in_path = FALSE;
    const WCHAR *cur_path = NULL;
    size_t cur_path_len = 0;
    BOOL matched = FALSE;
    ThreadingType matched_threading = ThreadingType_BOTH;

    if (!read_file_to_wide(manifest_path, &xml, &xml_len))
        return FALSE;

    p = xml;
    end = xml + xml_len;

    while (p < end)
    {
        const WCHAR *lt = wmemchr(p, '<', (size_t)(end - p));
        if (!lt)
            break;

        if (in_path)
        {
            const WCHAR *tstart = p, *tend = lt;
            while (tstart < tend && xml_is_space(*tstart)) tstart++;
            while (tend > tstart && xml_is_space(tend[-1])) tend--;
            cur_path = tstart;
            cur_path_len = (size_t)(tend - tstart);
            in_path = FALSE;
        }

        p = lt + 1;
        if (p >= end)
            break;

        if (*p == '!')
        {
            if (end - p >= 3 && p[1] == '-' && p[2] == '-')
            {
                const WCHAR *ce = wcsstr(p + 3, L"-->");
                p = ce ? ce + 3 : end;
            }
            else if (end - p >= 8 && !wcsncmp(p + 1, L"[CDATA[", 7))
            {
                const WCHAR *ce = wcsstr(p + 8, L"]]>");
                p = ce ? ce + 3 : end;
            }
            else
            {
                const WCHAR *gt = wmemchr(p, '>', (size_t)(end - p));
                p = gt ? gt + 1 : end;
            }
            continue;
        }
        if (*p == '?')
        {
            const WCHAR *pe = wcsstr(p + 1, L"?>");
            p = pe ? pe + 2 : end;
            continue;
        }

        {
            BOOL closing = FALSE, self_closing = FALSE;
            const WCHAR *name_start, *attrs_start, *gt;
            size_t name_len, attrs_len;

            if (*p == '/')
            {
                closing = TRUE;
                p++;
            }

            while (p < end && xml_is_space(*p)) p++;
            name_start = p;
            while (p < end && xml_is_name_char(*p)) p++;
            name_len = (size_t)(p - name_start);
            attrs_start = p;

            /* Find tag end respecting quoted attributes */
            gt = p;
            while (gt < end && *gt != '>')
            {
                if (*gt == '"' || *gt == '\'')
                {
                    WCHAR q = *gt++;
                    while (gt < end && *gt != q) gt++;
                    if (gt < end) gt++;
                }
                else
                    gt++;
            }
            if (gt >= end)
                break;

            attrs_len = (size_t)(gt - attrs_start);
            if (!closing && gt > attrs_start && gt[-1] == '/')
            {
                self_closing = TRUE;
                attrs_len--;
            }

            if (closing)
            {
                if (in_server && xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    if (matched && cur_path && cur_path_len > 0)
                    {
                        WCHAR *rel = malloc((cur_path_len + 1) * sizeof(WCHAR));
                        if (rel)
                        {
                            memcpy(rel, cur_path, cur_path_len * sizeof(WCHAR));
                            rel[cur_path_len] = 0;
                            if (!wcsicmp(rel, L"CLRHost.dll") || !wcsicmp(rel, L"clrhost"))
                            {
                                free(rel);
                                info->origin = CLASS_ORIGIN_APPX;
                                info->dll_path = wcsdup(L"CLRHost.dll");
                                info->activation_type = ActivationType_InProcess;
                                info->scope = RegistrationScope_PerUser;
                                info->threading_type = matched_threading;
                                info->trust_level = BaseTrust;
                                info->has_trust_level = TRUE;
                                free(xml);
                                return info->dll_path != NULL;
                            }
                            else if (is_safe_relative_path(rel))
                            {
                                WCHAR *joined = join_package_path(package_root, rel, cur_path_len);
                                free(rel);
                                if (joined && verify_path_within_root(package_root, joined))
                                {
                                    info->origin = CLASS_ORIGIN_APPX;
                                    info->dll_path = joined;
                                    info->activation_type = ActivationType_InProcess;
                                    info->scope = RegistrationScope_PerUser;
                                    info->threading_type = matched_threading;
                                    info->trust_level = BaseTrust;
                                    info->has_trust_level = TRUE;
                                    free(xml);
                                    return TRUE;
                                }
                                free(joined);
                                free(xml);
                                return FALSE;
                            }
                            free(rel);
                        }
                    }
                    in_server = FALSE;
                    matched = FALSE;
                    cur_path = NULL;
                    cur_path_len = 0;
                }
                else if (in_ext && xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    in_ext = FALSE;
                    in_server = FALSE;
                    matched = FALSE;
                }
            }
            else
            {
                if (!in_ext && !self_closing && xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    const WCHAR *cat = NULL;
                    size_t cat_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"Category", &cat, &cat_len) &&
                        cat_len == wcslen(L"windows.activatableClass.inProcessServer") &&
                        !wcsnicmp(cat, L"windows.activatableClass.inProcessServer", cat_len))
                    {
                        in_ext = TRUE;
                    }
                }
                else if (in_ext && !in_server && !self_closing &&
                         xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    in_server = TRUE;
                    cur_path = NULL;
                    cur_path_len = 0;
                    matched = FALSE;
                }
                else if (in_server && !self_closing && xml_local_name_eq(name_start, name_len, L"Path"))
                {
                    in_path = TRUE;
                }
                else if (in_server && xml_local_name_eq(name_start, name_len, L"ActivatableClass"))
                {
                    const WCHAR *cid = NULL, *tm = NULL;
                    size_t cid_len = 0, tm_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"ActivatableClassId", &cid, &cid_len) &&
                        cid_len == wcslen(classid) && !wmemcmp(cid, classid, cid_len))
                    {
                        matched = TRUE;
                        matched_threading = ThreadingType_BOTH;
                        if (xml_find_attr(attrs_start, attrs_len, L"ThreadingModel", &tm, &tm_len))
                        {
                            if (tm_len == 3 && !wcsnicmp(tm, L"sta", 3))
                                matched_threading = ThreadingType_STA;
                            else if (tm_len == 3 && !wcsnicmp(tm, L"mta", 3))
                                matched_threading = ThreadingType_MTA;
                        }
                    }
                }
            }

            p = gt + 1;
        }
    }

    free(xml);
    return FALSE;
}

static INIT_ONCE pkg_manifest_once = INIT_ONCE_STATIC_INIT;
static BOOL pkg_has_manifest;
static WCHAR pkg_manifest_path_cached[MAX_PATH];
static WCHAR pkg_root_path_cached[MAX_PATH];

static BOOL WINAPI init_process_package_manifest(INIT_ONCE *once, void *param, void **ctx)
{
    typedef NTSTATUS (WINAPI *pRtlQueryPackageIdentity)(HANDLE, PWSTR, SIZE_T *, PWSTR, SIZE_T *, BOOLEAN *);
    typedef LONG (WINAPI *pGetCurrentPackagePath)(UINT32 *, PWSTR);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll");
    pRtlQueryPackageIdentity fn_query = ntdll ? (void *)GetProcAddress(ntdll, "RtlQueryPackageIdentity") : NULL;
    pGetCurrentPackagePath fn_path = kernelbase ? (void *)GetProcAddress(kernelbase, "GetCurrentPackagePath") : NULL;
    BOOLEAN packaged = FALSE;
    WCHAR buf[MAX_PATH];
    DWORD len;
    WCHAR *slash;

    if (fn_query && fn_path)
    {
        WCHAR pkg_full[256];
        SIZE_T full_bytes = sizeof(pkg_full);
        if (fn_query(GetCurrentProcessToken(), pkg_full, &full_bytes, NULL, NULL, &packaged) == 0 && packaged)
        {
            UINT32 path_len = ARRAY_SIZE(buf);
            if (fn_path(&path_len, buf) == ERROR_SUCCESS && path_len > 1)
            {
                WCHAR cand[MAX_PATH];
                if (swprintf(cand, ARRAY_SIZE(cand), L"%s\\AppxManifest.xml", buf) > 0 &&
                    GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES)
                {
                    wcscpy(pkg_manifest_path_cached, cand);
                    wcscpy(pkg_root_path_cached, buf);
                    pkg_has_manifest = TRUE;
                    return TRUE;
                }
            }
        }
    }

    len = GetModuleFileNameW(NULL, buf, ARRAY_SIZE(buf));
    if (len > 0 && len < ARRAY_SIZE(buf))
    {
        slash = wcsrchr(buf, '\\');
        if (slash)
        {
            WCHAR cand[MAX_PATH];
            *slash = 0;
            if (swprintf(cand, ARRAY_SIZE(cand), L"%s\\AppxManifest.xml", buf) > 0 &&
                GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES)
            {
                wcscpy(pkg_manifest_path_cached, cand);
                wcscpy(pkg_root_path_cached, buf);
                pkg_has_manifest = TRUE;
                return TRUE;
            }
            slash = wcsrchr(buf, '\\');
            if (slash)
            {
                *slash = 0;
                if (swprintf(cand, ARRAY_SIZE(cand), L"%s\\AppxManifest.xml", buf) > 0 &&
                    GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES)
                {
                    wcscpy(pkg_manifest_path_cached, cand);
                    wcscpy(pkg_root_path_cached, buf);
                    pkg_has_manifest = TRUE;
                    return TRUE;
                }
            }
        }
    }

    return TRUE;
}

struct pkg_class_entry
{
    WCHAR *classid;
    WCHAR *dll_path;
    ThreadingType threading_type;
};

struct pkg_com_server_entry
{
    CLSID clsid;
    WCHAR *path;
};

struct pkg_ps_iface_entry
{
    IID iid;
    CLSID ps_clsid;
};

struct pkg_class_cache
{
    struct pkg_class_entry *entries;
    size_t count;
    size_t capacity;
    size_t *entries_ht;
    size_t entries_ht_size;
    struct pkg_com_server_entry *local_servers;
    size_t local_count;
    size_t local_cap;
    size_t *local_ht;
    size_t local_ht_size;
    struct pkg_com_server_entry *inproc_servers;
    size_t inproc_count;
    size_t inproc_cap;
    size_t *inproc_ht;
    size_t inproc_ht_size;
    struct pkg_ps_iface_entry *ps_ifaces;
    size_t ps_count;
    size_t ps_cap;
    size_t *ps_ht;
    size_t ps_ht_size;
    UINT32 graph_rev_id;
    BOOL valid;
};

static SRWLOCK pkg_cache_lock = SRWLOCK_INIT;
static struct pkg_class_cache pkg_class_cache;

static void pkg_class_cache_clear(struct pkg_class_cache *cache)
{
    size_t i;

    for (i = 0; i < cache->count; i++)
    {
        free(cache->entries[i].classid);
        free(cache->entries[i].dll_path);
    }
    free(cache->entries);
    cache->entries = NULL;
    cache->count = 0;
    cache->capacity = 0;
    free(cache->entries_ht);
    cache->entries_ht = NULL;
    cache->entries_ht_size = 0;

    for (i = 0; i < cache->local_count; i++)
        free(cache->local_servers[i].path);
    free(cache->local_servers);
    cache->local_servers = NULL;
    cache->local_count = 0;
    cache->local_cap = 0;
    free(cache->local_ht);
    cache->local_ht = NULL;
    cache->local_ht_size = 0;

    for (i = 0; i < cache->inproc_count; i++)
        free(cache->inproc_servers[i].path);
    free(cache->inproc_servers);
    cache->inproc_servers = NULL;
    cache->inproc_count = 0;
    cache->inproc_cap = 0;
    free(cache->inproc_ht);
    cache->inproc_ht = NULL;
    cache->inproc_ht_size = 0;

    free(cache->ps_ifaces);
    cache->ps_ifaces = NULL;
    cache->ps_count = 0;
    cache->ps_cap = 0;
    free(cache->ps_ht);
    cache->ps_ht = NULL;
    cache->ps_ht_size = 0;

    cache->valid = FALSE;
}

static BOOL parse_guid_attr(const WCHAR *str, size_t len, GUID *out)
{
    WCHAR buf[40];
    if (!str || !len || len >= 39) return FALSE;
    if (str[0] == '{')
    {
        memcpy(buf, str, len * sizeof(WCHAR));
        buf[len] = 0;
    }
    else
    {
        buf[0] = '{';
        memcpy(buf + 1, str, len * sizeof(WCHAR));
        buf[len + 1] = '}';
        buf[len + 2] = 0;
    }
    return SUCCEEDED(CLSIDFromString(buf, out));
}

static void pkg_com_server_add(struct pkg_com_server_entry **arr, size_t *count, size_t *cap,
                               REFCLSID clsid, const WCHAR *path)
{
    size_t i;
    WCHAR *copy;

    for (i = 0; i < *count; i++)
        if (IsEqualCLSID(&(*arr)[i].clsid, clsid))
            return;

    if (*count == *cap)
    {
        size_t nc = *cap ? *cap * 2 : 16;
        struct pkg_com_server_entry *na = realloc(*arr, nc * sizeof(*na));
        if (!na) return;
        *arr = na;
        *cap = nc;
    }
    if (!(copy = wcsdup(path))) return;
    (*arr)[*count].clsid = *clsid;
    (*arr)[*count].path = copy;
    (*count)++;
}

static void pkg_ps_iface_add(struct pkg_class_cache *cache, REFIID iid, REFCLSID ps_clsid)
{
    size_t i;

    for (i = 0; i < cache->ps_count; i++)
        if (IsEqualIID(&cache->ps_ifaces[i].iid, iid))
            return;

    if (cache->ps_count == cache->ps_cap)
    {
        size_t nc = cache->ps_cap ? cache->ps_cap * 2 : 16;
        struct pkg_ps_iface_entry *na = realloc(cache->ps_ifaces, nc * sizeof(*na));
        if (!na) return;
        cache->ps_ifaces = na;
        cache->ps_cap = nc;
    }
    cache->ps_ifaces[cache->ps_count].iid = *iid;
    cache->ps_ifaces[cache->ps_count].ps_clsid = *ps_clsid;
    cache->ps_count++;
}

static BOOL pkg_class_cache_add(struct pkg_class_cache *cache, const WCHAR *classid, size_t classid_len,
                                const WCHAR *dll_path, ThreadingType threading_type)
{
    size_t i;
    WCHAR *cid_copy, *dll_copy;

    for (i = 0; i < cache->count; i++)
    {
        if (wcslen(cache->entries[i].classid) == classid_len &&
            !wmemcmp(cache->entries[i].classid, classid, classid_len))
            return TRUE; /* first package in graph wins */
    }

    if (cache->count == cache->capacity)
    {
        size_t new_cap = cache->capacity ? cache->capacity * 2 : 64;
        struct pkg_class_entry *new_arr = realloc(cache->entries, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return FALSE;
        cache->entries = new_arr;
        cache->capacity = new_cap;
    }

    cid_copy = malloc((classid_len + 1) * sizeof(WCHAR));
    dll_copy = wcsdup(dll_path);
    if (!cid_copy || !dll_copy)
    {
        free(cid_copy);
        free(dll_copy);
        return FALSE;
    }
    memcpy(cid_copy, classid, classid_len * sizeof(WCHAR));
    cid_copy[classid_len] = 0;

    cache->entries[cache->count].classid = cid_copy;
    cache->entries[cache->count].dll_path = dll_copy;
    cache->entries[cache->count].threading_type = threading_type;
    cache->count++;
    return TRUE;
}

struct pending_server_class
{
    const WCHAR *cid;
    size_t cid_len;
    ThreadingType threading;
};

static void parse_manifest_classes_into_cache(const WCHAR *manifest_path, const WCHAR *package_root,
                                              struct pkg_class_cache *cache)
{
    WCHAR *xml = NULL;
    size_t xml_len = 0;
    const WCHAR *p, *end;
    BOOL in_ext = FALSE, in_server = FALSE, in_path = FALSE;
    BOOL in_com_ext = FALSE, in_exe_server = FALSE, in_com_inproc = FALSE;
    BOOL in_ps_ext = FALSE, in_proxystub = FALSE, in_ps_path = FALSE;
    const WCHAR *cur_path = NULL;
    size_t cur_path_len = 0;
    WCHAR *cur_exe_full = NULL;
    WCHAR *cur_com_inproc_full = NULL;
    CLSID cur_ps_clsid;
    BOOL cur_ps_has_clsid = FALSE;
    const WCHAR *cur_ps_path = NULL;
    size_t cur_ps_path_len = 0;
    IID *pending_ps_iids = NULL;
    size_t pending_ps_count = 0, pending_ps_cap = 0;
    struct pending_server_class *pending = NULL;
    size_t pending_count = 0, pending_cap = 0;

    if (!manifest_path || !package_root || !*package_root)
        return;

    if (!read_file_to_wide(manifest_path, &xml, &xml_len))
        return;

    p = xml;
    end = xml + xml_len;

    while (p < end)
    {
        const WCHAR *lt = wmemchr(p, '<', (size_t)(end - p));
        if (!lt)
            break;

        if (in_path)
        {
            const WCHAR *tstart = p, *tend = lt;
            while (tstart < tend && xml_is_space(*tstart)) tstart++;
            while (tend > tstart && xml_is_space(tend[-1])) tend--;
            cur_path = tstart;
            cur_path_len = (size_t)(tend - tstart);
            in_path = FALSE;
        }
        else if (in_ps_path)
        {
            const WCHAR *tstart = p, *tend = lt;
            while (tstart < tend && xml_is_space(*tstart)) tstart++;
            while (tend > tstart && xml_is_space(tend[-1])) tend--;
            cur_ps_path = tstart;
            cur_ps_path_len = (size_t)(tend - tstart);
            in_ps_path = FALSE;
        }

        p = lt + 1;
        if (p >= end)
            break;

        if (*p == '!')
        {
            if (end - p >= 3 && p[1] == '-' && p[2] == '-')
            {
                const WCHAR *ce = wcsstr(p + 3, L"-->");
                p = ce ? ce + 3 : end;
            }
            else if (end - p >= 8 && !wcsncmp(p + 1, L"[CDATA[", 7))
            {
                const WCHAR *ce = wcsstr(p + 8, L"]]>");
                p = ce ? ce + 3 : end;
            }
            else
            {
                const WCHAR *gt = wmemchr(p, '>', (size_t)(end - p));
                p = gt ? gt + 1 : end;
            }
            continue;
        }
        if (*p == '?')
        {
            const WCHAR *pe = wcsstr(p + 1, L"?>");
            p = pe ? pe + 2 : end;
            continue;
        }

        {
            BOOL closing = FALSE, self_closing = FALSE;
            const WCHAR *name_start, *attrs_start, *gt;
            size_t name_len, attrs_len;

            if (*p == '/')
            {
                closing = TRUE;
                p++;
            }

            while (p < end && xml_is_space(*p)) p++;
            name_start = p;
            while (p < end && xml_is_name_char(*p)) p++;
            name_len = (size_t)(p - name_start);
            attrs_start = p;

            gt = p;
            while (gt < end && *gt != '>')
            {
                if (*gt == '"' || *gt == '\'')
                {
                    WCHAR q = *gt++;
                    while (gt < end && *gt != q) gt++;
                    if (gt < end) gt++;
                }
                else
                    gt++;
            }
            if (gt >= end)
                break;

            attrs_len = (size_t)(gt - attrs_start);
            if (!closing && gt > attrs_start && gt[-1] == '/')
            {
                self_closing = TRUE;
                attrs_len--;
            }

            if (closing)
            {
                if (in_server && xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    if (pending_count > 0 && cur_path && cur_path_len > 0)
                    {
                        WCHAR *rel = malloc((cur_path_len + 1) * sizeof(WCHAR));
                        if (rel)
                        {
                            memcpy(rel, cur_path, cur_path_len * sizeof(WCHAR));
                            rel[cur_path_len] = 0;
                            if (!wcsicmp(rel, L"CLRHost.dll") || !wcsicmp(rel, L"clrhost"))
                            {
                                size_t idx;
                                free(rel);
                                for (idx = 0; idx < pending_count; idx++)
                                {
                                    pkg_class_cache_add(cache, pending[idx].cid, pending[idx].cid_len,
                                                        L"CLRHost.dll", pending[idx].threading);
                                }
                            }
                            else if (is_safe_relative_path(rel))
                            {
                                WCHAR *joined = join_package_path(package_root, rel, cur_path_len);
                                free(rel);
                                if (joined && verify_path_within_root(package_root, joined))
                                {
                                    size_t idx;
                                    for (idx = 0; idx < pending_count; idx++)
                                    {
                                        pkg_class_cache_add(cache, pending[idx].cid, pending[idx].cid_len,
                                                            joined, pending[idx].threading);
                                    }
                                }
                                free(joined);
                            }
                            else
                            {
                                free(rel);
                            }
                        }
                    }
                    in_server = FALSE;
                    cur_path = NULL;
                    cur_path_len = 0;
                    pending_count = 0;
                }
                else if (in_ext && xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    in_ext = FALSE;
                    in_server = FALSE;
                    pending_count = 0;
                }
                else if (in_exe_server && xml_local_name_eq(name_start, name_len, L"ExeServer"))
                {
                    in_exe_server = FALSE;
                    free(cur_exe_full);
                    cur_exe_full = NULL;
                }
                else if (in_com_inproc && xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    in_com_inproc = FALSE;
                    free(cur_com_inproc_full);
                    cur_com_inproc_full = NULL;
                }
                else if (in_com_ext && xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    in_com_ext = FALSE;
                    in_exe_server = FALSE;
                    in_com_inproc = FALSE;
                    free(cur_exe_full);
                    cur_exe_full = NULL;
                    free(cur_com_inproc_full);
                    cur_com_inproc_full = NULL;
                }
                else if (in_proxystub && xml_local_name_eq(name_start, name_len, L"ProxyStub"))
                {
                    if (cur_ps_has_clsid && cur_ps_path && cur_ps_path_len > 0)
                    {
                        WCHAR *rel = malloc((cur_ps_path_len + 1) * sizeof(WCHAR));
                        if (rel)
                        {
                            memcpy(rel, cur_ps_path, cur_ps_path_len * sizeof(WCHAR));
                            rel[cur_ps_path_len] = 0;
                            if (is_safe_relative_path(rel))
                            {
                                WCHAR *joined = join_package_path(package_root, rel, cur_ps_path_len);
                                if (joined && verify_path_within_root(package_root, joined))
                                {
                                    size_t idx;
                                    pkg_com_server_add(&cache->inproc_servers, &cache->inproc_count,
                                                       &cache->inproc_cap, &cur_ps_clsid, joined);
                                    for (idx = 0; idx < pending_ps_count; idx++)
                                        pkg_ps_iface_add(cache, &pending_ps_iids[idx], &cur_ps_clsid);
                                }
                                free(joined);
                            }
                            free(rel);
                        }
                    }
                    in_proxystub = FALSE;
                    cur_ps_has_clsid = FALSE;
                    cur_ps_path = NULL;
                    cur_ps_path_len = 0;
                    pending_ps_count = 0;
                }
                else if (in_ps_ext && xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    in_ps_ext = FALSE;
                    in_proxystub = FALSE;
                    cur_ps_has_clsid = FALSE;
                    pending_ps_count = 0;
                }
            }
            else
            {
                if (!in_ext && !in_com_ext && !in_ps_ext && !self_closing &&
                    xml_local_name_eq(name_start, name_len, L"Extension"))
                {
                    const WCHAR *cat = NULL;
                    size_t cat_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"Category", &cat, &cat_len))
                    {
                        if (cat_len == wcslen(L"windows.activatableClass.inProcessServer") &&
                            !wcsnicmp(cat, L"windows.activatableClass.inProcessServer", cat_len))
                            in_ext = TRUE;
                        else if (cat_len == wcslen(L"windows.comServer") &&
                                 !wcsnicmp(cat, L"windows.comServer", cat_len))
                            in_com_ext = TRUE;
                        else if (cat_len == wcslen(L"windows.activatableClass.proxyStub") &&
                                 !wcsnicmp(cat, L"windows.activatableClass.proxyStub", cat_len))
                            in_ps_ext = TRUE;
                    }
                }
                else if (in_com_ext && !in_exe_server && !self_closing &&
                         xml_local_name_eq(name_start, name_len, L"ExeServer"))
                {
                    const WCHAR *exe = NULL;
                    size_t exe_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"Executable", &exe, &exe_len) && exe_len > 0)
                    {
                        WCHAR *rel = malloc((exe_len + 1) * sizeof(WCHAR));
                        if (rel)
                        {
                            memcpy(rel, exe, exe_len * sizeof(WCHAR));
                            rel[exe_len] = 0;
                            if (is_safe_relative_path(rel))
                            {
                                WCHAR *joined = join_package_path(package_root, rel, exe_len);
                                if (joined && verify_path_within_root(package_root, joined))
                                {
                                    free(cur_exe_full);
                                    cur_exe_full = joined;
                                    in_exe_server = TRUE;
                                }
                                else
                                    free(joined);
                            }
                            free(rel);
                        }
                    }
                }
                else if (in_com_ext && !in_com_inproc && !self_closing &&
                         xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    const WCHAR *pth = NULL;
                    size_t pth_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"Path", &pth, &pth_len) && pth_len > 0)
                    {
                        WCHAR *rel = malloc((pth_len + 1) * sizeof(WCHAR));
                        if (rel)
                        {
                            memcpy(rel, pth, pth_len * sizeof(WCHAR));
                            rel[pth_len] = 0;
                            if (is_safe_relative_path(rel))
                            {
                                WCHAR *joined = join_package_path(package_root, rel, pth_len);
                                if (joined && verify_path_within_root(package_root, joined))
                                {
                                    free(cur_com_inproc_full);
                                    cur_com_inproc_full = joined;
                                    in_com_inproc = TRUE;
                                }
                                else
                                    free(joined);
                            }
                            free(rel);
                        }
                    }
                }
                else if ((in_exe_server || in_com_inproc) && xml_local_name_eq(name_start, name_len, L"Class"))
                {
                    const WCHAR *id = NULL;
                    size_t id_len = 0;
                    CLSID clsid;
                    if (xml_find_attr(attrs_start, attrs_len, L"Id", &id, &id_len) &&
                        parse_guid_attr(id, id_len, &clsid))
                    {
                        if (in_exe_server && cur_exe_full)
                            pkg_com_server_add(&cache->local_servers, &cache->local_count,
                                               &cache->local_cap, &clsid, cur_exe_full);
                        else if (in_com_inproc && cur_com_inproc_full)
                            pkg_com_server_add(&cache->inproc_servers, &cache->inproc_count,
                                               &cache->inproc_cap, &clsid, cur_com_inproc_full);
                    }
                }
                else if (in_ps_ext && !in_proxystub && !self_closing &&
                         xml_local_name_eq(name_start, name_len, L"ProxyStub"))
                {
                    const WCHAR *cid = NULL;
                    size_t cid_len = 0;
                    cur_ps_has_clsid = FALSE;
                    cur_ps_path = NULL;
                    cur_ps_path_len = 0;
                    pending_ps_count = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"ClassId", &cid, &cid_len) &&
                        parse_guid_attr(cid, cid_len, &cur_ps_clsid))
                    {
                        cur_ps_has_clsid = TRUE;
                        in_proxystub = TRUE;
                    }
                }
                else if (in_proxystub && !self_closing && xml_local_name_eq(name_start, name_len, L"Path"))
                {
                    in_ps_path = TRUE;
                }
                else if (in_proxystub && xml_local_name_eq(name_start, name_len, L"Interface"))
                {
                    const WCHAR *iid_str = NULL;
                    size_t iid_len = 0;
                    IID iid;
                    if (xml_find_attr(attrs_start, attrs_len, L"InterfaceId", &iid_str, &iid_len) &&
                        parse_guid_attr(iid_str, iid_len, &iid))
                    {
                        if (pending_ps_count == pending_ps_cap)
                        {
                            size_t nc = pending_ps_cap ? pending_ps_cap * 2 : 16;
                            IID *na = realloc(pending_ps_iids, nc * sizeof(*na));
                            if (na)
                            {
                                pending_ps_iids = na;
                                pending_ps_cap = nc;
                            }
                        }
                        if (pending_ps_count < pending_ps_cap)
                            pending_ps_iids[pending_ps_count++] = iid;
                    }
                }
                else if (in_ext && !in_server && !self_closing &&
                         xml_local_name_eq(name_start, name_len, L"InProcessServer"))
                {
                    in_server = TRUE;
                    cur_path = NULL;
                    cur_path_len = 0;
                    pending_count = 0;
                }
                else if (in_server && !self_closing && xml_local_name_eq(name_start, name_len, L"Path"))
                {
                    in_path = TRUE;
                }
                else if (in_server && xml_local_name_eq(name_start, name_len, L"ActivatableClass"))
                {
                    const WCHAR *cid = NULL, *tm = NULL;
                    size_t cid_len = 0, tm_len = 0;
                    if (xml_find_attr(attrs_start, attrs_len, L"ActivatableClassId", &cid, &cid_len) &&
                        cid_len > 0)
                    {
                        ThreadingType threading = ThreadingType_BOTH;
                        if (xml_find_attr(attrs_start, attrs_len, L"ThreadingModel", &tm, &tm_len))
                        {
                            if (tm_len == 3 && !wcsnicmp(tm, L"sta", 3))
                                threading = ThreadingType_STA;
                            else if (tm_len == 3 && !wcsnicmp(tm, L"mta", 3))
                                threading = ThreadingType_MTA;
                        }
                        if (pending_count == pending_cap)
                        {
                            size_t new_cap = pending_cap ? pending_cap * 2 : 16;
                            struct pending_server_class *na = realloc(pending, new_cap * sizeof(*na));
                            if (na)
                            {
                                pending = na;
                                pending_cap = new_cap;
                            }
                        }
                        if (pending_count < pending_cap)
                        {
                            pending[pending_count].cid = cid;
                            pending[pending_count].cid_len = cid_len;
                            pending[pending_count].threading = threading;
                            pending_count++;
                        }
                    }
                }
            }

            p = gt + 1;
        }
    }

    free(cur_exe_full);
    free(cur_com_inproc_full);
    free(pending_ps_iids);
    free(pending);
    free(xml);
}

static void rebuild_package_graph_class_cache(UINT32 rev_id)
{
    typedef LONG (WINAPI *pGetCurrentPackageInfo)(UINT32, UINT32 *, BYTE *, UINT32 *);
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll");
    pGetCurrentPackageInfo fn_get_info = kernelbase ? (void *)GetProcAddress(kernelbase, "GetCurrentPackageInfo") : NULL;
    BOOL loaded_from_graph = FALSE;

    pkg_class_cache_clear(&pkg_class_cache);

    if (fn_get_info)
    {
        UINT32 flags = PACKAGE_FILTER_HEAD | PACKAGE_FILTER_DIRECT | PACKAGE_FILTER_STATIC | PACKAGE_FILTER_DYNAMIC;
        UINT32 buf_size = 0, count = 0;
        LONG res = fn_get_info(flags, &buf_size, NULL, &count);

        if (res == ERROR_INSUFFICIENT_BUFFER && buf_size > 0)
        {
            BYTE *buf = malloc(buf_size);
            if (buf)
            {
                if (fn_get_info(flags, &buf_size, buf, &count) == ERROR_SUCCESS && count > 0)
                {
                    const PACKAGE_INFO *infos = (const PACKAGE_INFO *)buf;
                    UINT32 i;

                    loaded_from_graph = TRUE;
                    for (i = 0; i < count; i++)
                    {
                        if (infos[i].path && infos[i].path[0])
                        {
                            WCHAR *manifest = join_package_path(infos[i].path, L"AppxManifest.xml",
                                                                wcslen(L"AppxManifest.xml"));
                            if (manifest)
                            {
                                if (GetFileAttributesW(manifest) != INVALID_FILE_ATTRIBUTES)
                                    parse_manifest_classes_into_cache(manifest, infos[i].path, &pkg_class_cache);
                                free(manifest);
                            }
                        }
                    }
                }
                free(buf);
            }
        }
    }

    if (!loaded_from_graph)
    {
        InitOnceExecuteOnce(&pkg_manifest_once, init_process_package_manifest, NULL, NULL);
        if (pkg_has_manifest)
            parse_manifest_classes_into_cache(pkg_manifest_path_cached, pkg_root_path_cached, &pkg_class_cache);
    }

    pkg_class_cache.graph_rev_id = rev_id;
    pkg_class_cache.valid = TRUE;
    TRACE("Rebuilt AppxManifest class cache (rev %u): %zu activatable classes, %zu ExeServers, %zu Inproc/PS, %zu PS interfaces\n",
          rev_id, pkg_class_cache.count, pkg_class_cache.local_count,
          pkg_class_cache.inproc_count, pkg_class_cache.ps_count);
}

static size_t next_pow2_ht(size_t count)
{
    size_t sz = 16;
    while (sz < count * 2) sz *= 2;
    return sz;
}

static void pkg_class_cache_build_hashes(struct pkg_class_cache *cache)
{
    size_t i;

    if (cache->count)
    {
        size_t sz = next_pow2_ht(cache->count);
        size_t *ht = calloc(sz, sizeof(*ht));
        if (ht)
        {
            for (i = 0; i < cache->count; i++)
            {
                size_t slot = combase_hash_wstr(cache->entries[i].classid) & (sz - 1);
                while (ht[slot]) slot = (slot + 1) & (sz - 1);
                ht[slot] = i + 1;
            }
            cache->entries_ht = ht;
            cache->entries_ht_size = sz;
        }
    }

    if (cache->local_count)
    {
        size_t sz = next_pow2_ht(cache->local_count);
        size_t *ht = calloc(sz, sizeof(*ht));
        if (ht)
        {
            for (i = 0; i < cache->local_count; i++)
            {
                size_t slot = combase_hash_guid(&cache->local_servers[i].clsid) & (sz - 1);
                while (ht[slot]) slot = (slot + 1) & (sz - 1);
                ht[slot] = i + 1;
            }
            cache->local_ht = ht;
            cache->local_ht_size = sz;
        }
    }

    if (cache->inproc_count)
    {
        size_t sz = next_pow2_ht(cache->inproc_count);
        size_t *ht = calloc(sz, sizeof(*ht));
        if (ht)
        {
            for (i = 0; i < cache->inproc_count; i++)
            {
                size_t slot = combase_hash_guid(&cache->inproc_servers[i].clsid) & (sz - 1);
                while (ht[slot]) slot = (slot + 1) & (sz - 1);
                ht[slot] = i + 1;
            }
            cache->inproc_ht = ht;
            cache->inproc_ht_size = sz;
        }
    }

    if (cache->ps_count)
    {
        size_t sz = next_pow2_ht(cache->ps_count);
        size_t *ht = calloc(sz, sizeof(*ht));
        if (ht)
        {
            for (i = 0; i < cache->ps_count; i++)
            {
                size_t slot = combase_hash_guid(&cache->ps_ifaces[i].iid) & (sz - 1);
                while (ht[slot]) slot = (slot + 1) & (sz - 1);
                ht[slot] = i + 1;
            }
            cache->ps_ht = ht;
            cache->ps_ht_size = sz;
        }
    }
}

typedef UINT32 (WINAPI *pGetPackageGraphRevisionId)(void);
static pGetPackageGraphRevisionId cached_GetPackageGraphRevisionId;

static BOOL CALLBACK init_pkg_graph_rev_fn(INIT_ONCE *once, void *param, void **ctx)
{
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll");
    if (kernelbase)
        cached_GetPackageGraphRevisionId = (void *)GetProcAddress(kernelbase, "GetPackageGraphRevisionId");
    return TRUE;
}

static UINT32 get_package_graph_revision_id(void)
{
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;

    InitOnceExecuteOnce(&once, init_pkg_graph_rev_fn, NULL, NULL);
    return cached_GetPackageGraphRevisionId ? cached_GetPackageGraphRevisionId() : 1;
}

static void ensure_pkg_class_cache_locked_shared(void)
{
    UINT32 rev_id = get_package_graph_revision_id();

    AcquireSRWLockShared(&pkg_cache_lock);
    if (!pkg_class_cache.valid || pkg_class_cache.graph_rev_id != rev_id)
    {
        ReleaseSRWLockShared(&pkg_cache_lock);
        AcquireSRWLockExclusive(&pkg_cache_lock);
        if (!pkg_class_cache.valid || pkg_class_cache.graph_rev_id != rev_id)
        {
            rebuild_package_graph_class_cache(rev_id);
            pkg_class_cache_build_hashes(&pkg_class_cache);
        }
        ReleaseSRWLockExclusive(&pkg_cache_lock);
        AcquireSRWLockShared(&pkg_cache_lock);
    }
}

BOOL combase_pkg_lookup_local_server(REFCLSID clsid, WCHAR *out_path, DWORD out_len)
{
    size_t i;
    BOOL found = FALSE;

    if (!clsid || !out_path || !out_len) return FALSE;
    ensure_pkg_class_cache_locked_shared();
    if (pkg_class_cache.local_ht)
    {
        size_t mask = pkg_class_cache.local_ht_size - 1;
        size_t slot = combase_hash_guid(clsid) & mask;
        while (pkg_class_cache.local_ht[slot])
        {
            size_t idx = pkg_class_cache.local_ht[slot] - 1;
            if (IsEqualCLSID(&pkg_class_cache.local_servers[idx].clsid, clsid))
            {
                lstrcpynW(out_path, pkg_class_cache.local_servers[idx].path, out_len);
                found = TRUE;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }
    else
    {
        for (i = 0; i < pkg_class_cache.local_count; i++)
        {
            if (IsEqualCLSID(&pkg_class_cache.local_servers[i].clsid, clsid))
            {
                lstrcpynW(out_path, pkg_class_cache.local_servers[i].path, out_len);
                found = TRUE;
                break;
            }
        }
    }
    ReleaseSRWLockShared(&pkg_cache_lock);
    return found;
}

BOOL combase_pkg_lookup_inproc_server(REFCLSID clsid, WCHAR *out_path, DWORD out_len)
{
    size_t i;
    BOOL found = FALSE;

    if (!clsid || !out_path || !out_len) return FALSE;
    ensure_pkg_class_cache_locked_shared();
    if (pkg_class_cache.inproc_ht)
    {
        size_t mask = pkg_class_cache.inproc_ht_size - 1;
        size_t slot = combase_hash_guid(clsid) & mask;
        while (pkg_class_cache.inproc_ht[slot])
        {
            size_t idx = pkg_class_cache.inproc_ht[slot] - 1;
            if (IsEqualCLSID(&pkg_class_cache.inproc_servers[idx].clsid, clsid))
            {
                lstrcpynW(out_path, pkg_class_cache.inproc_servers[idx].path, out_len);
                found = TRUE;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }
    else
    {
        for (i = 0; i < pkg_class_cache.inproc_count; i++)
        {
            if (IsEqualCLSID(&pkg_class_cache.inproc_servers[i].clsid, clsid))
            {
                lstrcpynW(out_path, pkg_class_cache.inproc_servers[i].path, out_len);
                found = TRUE;
                break;
            }
        }
    }
    ReleaseSRWLockShared(&pkg_cache_lock);
    return found;
}

BOOL combase_pkg_lookup_ps_clsid(REFIID iid, CLSID *out_clsid)
{
    size_t i;
    BOOL found = FALSE;

    if (!iid || !out_clsid) return FALSE;
    ensure_pkg_class_cache_locked_shared();
    if (pkg_class_cache.ps_ht)
    {
        size_t mask = pkg_class_cache.ps_ht_size - 1;
        size_t slot = combase_hash_guid(iid) & mask;
        while (pkg_class_cache.ps_ht[slot])
        {
            size_t idx = pkg_class_cache.ps_ht[slot] - 1;
            if (IsEqualIID(&pkg_class_cache.ps_ifaces[idx].iid, iid))
            {
                *out_clsid = pkg_class_cache.ps_ifaces[idx].ps_clsid;
                found = TRUE;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }
    else
    {
        for (i = 0; i < pkg_class_cache.ps_count; i++)
        {
            if (IsEqualIID(&pkg_class_cache.ps_ifaces[i].iid, iid))
            {
                *out_clsid = pkg_class_cache.ps_ifaces[i].ps_clsid;
                found = TRUE;
                break;
            }
        }
    }
    ReleaseSRWLockShared(&pkg_cache_lock);
    return found;
}

static BOOL lookup_class_in_package_graph(const WCHAR *classid, struct class_info *info)
{
    WCHAR env_buf[MAX_PATH];
    DWORD env_len;
    size_t i;

    /* Priority 1: explicit WINE_APPX_MANIFEST override (checked dynamically) */
    env_len = GetEnvironmentVariableW(L"WINE_APPX_MANIFEST", env_buf, ARRAY_SIZE(env_buf));
    if (env_len > 0 && env_len < ARRAY_SIZE(env_buf) &&
        GetFileAttributesW(env_buf) != INVALID_FILE_ATTRIBUTES)
    {
        WCHAR root[MAX_PATH];
        WCHAR *slash = wcsrchr(env_buf, '\\');
        if (!slash) slash = wcsrchr(env_buf, '/');
        if (slash && (size_t)(slash - env_buf) < ARRAY_SIZE(root))
        {
            size_t rlen = (size_t)(slash - env_buf);
            memcpy(root, env_buf, rlen * sizeof(WCHAR));
            root[rlen] = 0;
            if (lookup_class_in_manifest(env_buf, root, classid, info))
                return TRUE;
        }
        else if (!slash && GetCurrentDirectoryW(ARRAY_SIZE(root), root))
        {
            if (lookup_class_in_manifest(env_buf, root, classid, info))
                return TRUE;
        }
    }

    /* Priority 2: cached multi-package graph manifests (refreshed on graph revision bump) */
    ensure_pkg_class_cache_locked_shared();

    if (pkg_class_cache.entries_ht)
    {
        size_t mask = pkg_class_cache.entries_ht_size - 1;
        size_t slot = combase_hash_wstr(classid) & mask;
        while (pkg_class_cache.entries_ht[slot])
        {
            size_t idx = pkg_class_cache.entries_ht[slot] - 1;
            if (!wcscmp(pkg_class_cache.entries[idx].classid, classid))
            {
                WCHAR *dll_copy = wcsdup(pkg_class_cache.entries[idx].dll_path);
                ThreadingType threading = pkg_class_cache.entries[idx].threading_type;
                ReleaseSRWLockShared(&pkg_cache_lock);
                if (!dll_copy)
                    return FALSE;
                info->origin = CLASS_ORIGIN_APPX;
                info->dll_path = dll_copy;
                info->activation_type = ActivationType_InProcess;
                info->scope = RegistrationScope_PerUser;
                info->threading_type = threading;
                info->trust_level = BaseTrust;
                info->has_trust_level = TRUE;
                return TRUE;
            }
            slot = (slot + 1) & mask;
        }
    }
    else
    {
        for (i = 0; i < pkg_class_cache.count; i++)
        {
            if (!wcscmp(pkg_class_cache.entries[i].classid, classid))
            {
                WCHAR *dll_copy = wcsdup(pkg_class_cache.entries[i].dll_path);
                ThreadingType threading = pkg_class_cache.entries[i].threading_type;
                ReleaseSRWLockShared(&pkg_cache_lock);
                if (!dll_copy)
                    return FALSE;
                info->origin = CLASS_ORIGIN_APPX;
                info->dll_path = dll_copy;
                info->activation_type = ActivationType_InProcess;
                info->scope = RegistrationScope_PerUser;
                info->threading_type = threading;
                info->trust_level = BaseTrust;
                info->has_trust_level = TRUE;
                return TRUE;
            }
        }
    }

    ReleaseSRWLockShared(&pkg_cache_lock);
    return FALSE;
}

static WCHAR *read_reg_expanded_string(HKEY hkey, const WCHAR *value_name)
{
    DWORD type = 0, size = 0;
    WCHAR *buf;

    if (RegQueryValueExW(hkey, value_name, NULL, &type, NULL, &size) || !size)
        return NULL;
    if (type != REG_SZ && type != REG_EXPAND_SZ)
        return NULL;
    if (!(buf = malloc(size + sizeof(WCHAR))))
        return NULL;
    if (RegQueryValueExW(hkey, value_name, NULL, NULL, (BYTE *)buf, &size))
    {
        free(buf);
        return NULL;
    }
    buf[size / sizeof(WCHAR)] = 0;

    if (type == REG_EXPAND_SZ)
    {
        DWORD len = ExpandEnvironmentStringsW(buf, NULL, 0);
        if (len > 0)
        {
            WCHAR *expanded = malloc(len * sizeof(WCHAR));
            if (expanded)
            {
                ExpandEnvironmentStringsW(buf, expanded, len);
                free(buf);
                return expanded;
            }
        }
    }
    return buf;
}

static void try_start_winrt_service(const WCHAR *service_name)
{
    SC_HANDLE scm, svc;
    SERVICE_STATUS status;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm)
        return;

    svc = OpenServiceW(scm, service_name, SERVICE_QUERY_STATUS | SERVICE_START);
    if (svc)
    {
        if (QueryServiceStatus(svc, &status) && status.dwCurrentState == SERVICE_STOPPED)
            StartServiceW(svc, 0, NULL);
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
}

static BOOL resolve_oop_server_dll(const WCHAR *server_name, WCHAR **dll_path_out)
{
    HKEY hkey_srv = NULL;
    WCHAR key_path[512];
    DWORD type = 0, size = 0, server_type = 0;
    WCHAR *dll_path = NULL;

    *dll_path_out = NULL;
    if (!server_name || !*server_name)
        return FALSE;

    if (swprintf(key_path, ARRAY_SIZE(key_path),
                 L"Software\\Microsoft\\WindowsRuntime\\Server\\%s", server_name) <= 0)
        return FALSE;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hkey_srv))
        return FALSE;

    /* Direct DllPath override on server key, if present */
    dll_path = read_reg_expanded_string(hkey_srv, L"DllPath");
    if (dll_path && *dll_path)
    {
        RegCloseKey(hkey_srv);
        *dll_path_out = dll_path;
        return TRUE;
    }
    free(dll_path);
    dll_path = NULL;

    size = sizeof(server_type);
    if (!RegQueryValueExW(hkey_srv, L"ServerType", NULL, &type, (BYTE *)&server_type, &size) &&
        type == REG_DWORD && server_type == 2)
    {
        WCHAR *svc_name = read_reg_expanded_string(hkey_srv, L"ServiceName");
        if (svc_name && *svc_name)
        {
            WCHAR params_key[512];
            HKEY hkey_params = NULL;

            try_start_winrt_service(svc_name);

            if (swprintf(params_key, ARRAY_SIZE(params_key),
                         L"SYSTEM\\CurrentControlSet\\Services\\%s\\Parameters", svc_name) > 0 &&
                !RegOpenKeyExW(HKEY_LOCAL_MACHINE, params_key, 0, KEY_READ, &hkey_params))
            {
                dll_path = read_reg_expanded_string(hkey_params, L"ServiceDll");
                RegCloseKey(hkey_params);
            }
        }
        free(svc_name);
    }

    RegCloseKey(hkey_srv);

    if (dll_path && *dll_path)
    {
        *dll_path_out = dll_path;
        return TRUE;
    }
    free(dll_path);
    return FALSE;
}

static HRESULT lookup_class_info(const WCHAR *classid, struct class_info *info)
{
    ACTCTX_SECTION_KEYED_DATA data;
    HKEY hkey_root, hkey_class;
    DWORD type, size, dword_val;
    HRESULT hr;
    WCHAR *buf = NULL;

    memset(info, 0, sizeof(*info));

    /* Tier 2: AppxManifest.xml in-process servers across entire process package graph */
    if (lookup_class_in_package_graph(classid, info))
        return S_OK;

    /* Tier 3: Win32 Registration-Free WinRT SxS Activation Context */
    data.cbSize = sizeof(data);
    if (FindActCtxSectionStringW(FIND_ACTCTX_SECTION_KEY_RETURN_HACTCTX, NULL,
            ACTIVATION_CONTEXT_SECTION_WINRT_ACTIVATABLE_CLASSES, classid, &data))
    {
        struct activatable_class_data *activatable_class = (struct activatable_class_data *)data.lpData;
        const WCHAR *ptr = (const WCHAR *)((const BYTE *)data.lpSectionBase + activatable_class->module_offset);

        info->origin = CLASS_ORIGIN_ACTCTX;
        info->dll_path = wcsdup(ptr);
        info->activation_type = ActivationType_InProcess;
        info->scope = RegistrationScope_PerUser;
        info->threading_type = (ThreadingType)activatable_class->threading_model;
        info->trust_level = BaseTrust;
        info->has_trust_level = TRUE;
        if (data.hActCtx)
            ReleaseActCtx(data.hActCtx);
        return info->dll_path ? S_OK : E_OUTOFMEMORY;
    }

    /* Tier 4: System Registry */
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\WindowsRuntime\\ActivatableClassId",
                      0, KEY_READ, &hkey_root))
        return REGDB_E_READREGDB;
    if (RegOpenKeyExW(hkey_root, classid, 0, KEY_READ, &hkey_class))
    {
        WARN("Class %s not found in registry\n", debugstr_w(classid));
        RegCloseKey(hkey_root);
        return REGDB_E_CLASSNOTREG;
    }
    RegCloseKey(hkey_root);

    info->origin = CLASS_ORIGIN_REGISTRY;
    info->scope = RegistrationScope_PerMachine;
    info->activation_type = ActivationType_InProcess;
    info->threading_type = ThreadingType_BOTH;
    info->trust_level = BaseTrust;
    info->has_trust_level = FALSE;

    size = sizeof(dword_val);
    if (!RegQueryValueExW(hkey_class, L"ActivationType", NULL, &type, (BYTE *)&dword_val, &size) && type == REG_DWORD)
        info->activation_type = (ActivationType)dword_val;

    size = sizeof(dword_val);
    if (!RegQueryValueExW(hkey_class, L"Threading", NULL, &type, (BYTE *)&dword_val, &size) && type == REG_DWORD)
        info->threading_type = (ThreadingType)dword_val;

    size = sizeof(dword_val);
    if (!RegQueryValueExW(hkey_class, L"TrustLevel", NULL, &type, (BYTE *)&dword_val, &size) && type == REG_DWORD)
    {
        info->trust_level = (TrustLevel)dword_val;
        info->has_trust_level = TRUE;
    }

    if (!RegQueryValueExW(hkey_class, L"Server", NULL, &type, NULL, &size) && type == REG_SZ && size > 0)
    {
        WCHAR *srv = malloc(size);
        if (srv)
        {
            if (!RegQueryValueExW(hkey_class, L"Server", NULL, NULL, (BYTE *)srv, &size))
                info->server_name = srv;
            else
                free(srv);
        }
    }

    /* load (and expand) DllPath registry value */
    if (RegQueryValueExW(hkey_class, L"DllPath", NULL, &type, NULL, &size))
    {
        if (info->activation_type == ActivationType_OutOfProcess)
        {
            RegCloseKey(hkey_class);
            return S_OK;
        }
        hr = REGDB_E_READREGDB;
        goto done;
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ)
    {
        hr = REGDB_E_READREGDB;
        goto done;
    }
    if (!(buf = malloc(size)))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    if (RegQueryValueExW(hkey_class, L"DllPath", NULL, NULL, (BYTE *)buf, &size))
    {
        hr = REGDB_E_READREGDB;
        goto done;
    }
    if (type == REG_EXPAND_SZ)
    {
        WCHAR *expanded;
        DWORD len = ExpandEnvironmentStringsW(buf, NULL, 0);
        if (!(expanded = malloc(len * sizeof(WCHAR))))
        {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        ExpandEnvironmentStringsW(buf, expanded, len);
        free(buf);
        buf = expanded;
    }

    info->dll_path = buf;
    RegCloseKey(hkey_class);
    return S_OK;

done:
    free(buf);
    free_class_info(info);
    RegCloseKey(hkey_class);
    return hr;
}

static HRESULT verify_factory_trust_level(IActivationFactory *factory, enum class_origin origin,
                                          BOOL has_required_trust, TrustLevel required_trust)
{
    TrustLevel actual_trust = BaseTrust;
    HRESULT hr;

    hr = IActivationFactory_GetTrustLevel(factory, &actual_trust);
    if (FAILED(hr))
    {
        /* Built-in HKLM Wine classes without an explicit TrustLevel registry key
         * may still return E_NOTIMPL until updated across all Wine DLLs. */
        if (origin == CLASS_ORIGIN_REGISTRY && !has_required_trust && hr == E_NOTIMPL)
        {
            WARN("Ignoring E_NOTIMPL from GetTrustLevel on registry factory %p\n", factory);
            return S_OK;
        }
        return hr;
    }

    if (has_required_trust && actual_trust < required_trust)
        return E_ACCESSDENIED;

    return S_OK;
}

/***********************************************************************
 *      RoInitialize (combase.@)
 */
HRESULT WINAPI RoInitialize(RO_INIT_TYPE type)
{
    switch (type)
    {
    case RO_INIT_SINGLETHREADED:
        return CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    case RO_INIT_MULTITHREADED:
        return CoInitializeEx(NULL, COINIT_MULTITHREADED);
    default:
        WARN("Invalid RO_INIT_TYPE %d\n", type);
        return E_INVALIDARG;
    }
}

/***********************************************************************
 *      RoUninitialize (combase.@)
 */
void WINAPI RoUninitialize(void)
{
    CoUninitialize();
}

static HRESULT clrhost_get_activation_factory(HSTRING classid, IActivationFactory **out);

/***********************************************************************
 *      RoGetActivationFactory (combase.@)
 */
HRESULT WINAPI DECLSPEC_HOTPATCH RoGetActivationFactory(HSTRING classid, REFIID iid, void **class_factory)
{
    PFNGETACTIVATIONFACTORY pDllGetActivationFactory;
    IActivationFactory *factory = NULL;
    struct class_info info;
    struct tlsdata *tlsdata = NULL;
    struct apartment *apt = NULL;
    const WCHAR *classid_str;
    HRESULT hr;

    TRACE("(%s, %s, %p)\n", debugstr_hstring(classid), debugstr_guid(iid), class_factory);

    if (class_factory)
        *class_factory = NULL;

    if (!iid || !class_factory)
        return E_INVALIDARG;

    if (RtlDllShutdownInProgress())
        return HRESULT_FROM_WIN32(ERROR_SHUTDOWN_IN_PROGRESS);

    if (SUCCEEDED(com_get_tlsdata(&tlsdata)) && tlsdata->in_apt_shutdown)
        return E_UNEXPECTED;

    if (FAILED(hr = ensure_mta()))
        return hr;

    if (!is_valid_classid(classid))
        return E_INVALIDARG;

    classid_str = WindowsGetStringRawBuffer(classid, NULL);

    /* Tier 1: Process-local dynamically registered activation factories */
    if ((pDllGetActivationFactory = find_registered_factory(classid_str)))
    {
        hr = pDllGetActivationFactory(classid, &factory);
        if (SUCCEEDED(hr))
        {
            hr = verify_factory_trust_level(factory, CLASS_ORIGIN_APPX, FALSE, BaseTrust);
            if (SUCCEEDED(hr))
                hr = IActivationFactory_QueryInterface(factory, iid, class_factory);
            IActivationFactory_Release(factory);
        }
        return hr;
    }

    /* Tiers 2-4: AppxManifest.xml -> SxS ActCtx -> System Registry */
    hr = lookup_class_info(classid_str, &info);
    if (FAILED(hr))
    {
        WARN("Failed to find library for %s, hr %#lx\n", debugstr_hstring(classid), hr);
        return hr;
    }

    if (!info.dll_path)
    {
        if (info.activation_type == ActivationType_OutOfProcess && info.server_name)
        {
            WCHAR *oop_dll = NULL;
            if (resolve_oop_server_dll(info.server_name, &oop_dll))
            {
                TRACE("Resolved OOP WinRT server %s for %s to %s\n",
                      debugstr_w(info.server_name), debugstr_hstring(classid), debugstr_w(oop_dll));
                info.dll_path = oop_dll;
            }
            else
            {
                WARN("Out-of-process WinRT server %s for class %s could not be resolved\n",
                     debugstr_w(info.server_name), debugstr_hstring(classid));
                free_class_info(&info);
                return REGDB_E_CLASSNOTREG;
            }
        }
        else
        {
            free_class_info(&info);
            return REGDB_E_CLASSNOTREG;
        }
    }

    if (!(apt = apartment_get_current_or_mta()))
    {
        free_class_info(&info);
        return CO_E_NOTINITIALIZED;
    }

    {
        struct opendll *dll = NULL;

        hr = apartment_get_activation_factory_dll(apt, info.dll_path, (void **)&pDllGetActivationFactory, &dll);
        apartment_release(apt);
        if (FAILED(hr))
        {
            if (!wcsicmp(info.dll_path, L"CLRHost.dll"))
            {
                TRACE("Falling back to builtin metadata-driven CLRHost for %s\n", debugstr_hstring(classid));
                hr = clrhost_get_activation_factory(classid, &factory);
            }
            else
            {
                ERR("Failed to load activation factory DLL %s, hr %#lx\n", debugstr_w(info.dll_path), hr);
                free_class_info(&info);
                return hr;
            }
        }
        else
        {
            TRACE("Found library %s for class %s (origin %d)\n", debugstr_w(info.dll_path), debugstr_hstring(classid), info.origin);

            hr = pDllGetActivationFactory(classid, &factory);
            apartment_release_activation_factory_dll(dll);
        }
    }
    if (SUCCEEDED(hr))
    {
        hr = verify_factory_trust_level(factory, info.origin, info.has_trust_level, info.trust_level);
        if (SUCCEEDED(hr))
            hr = IActivationFactory_QueryInterface(factory, iid, class_factory);
        IActivationFactory_Release(factory);
    }
    else
    {
        WARN("Class %s not found in %s, hr %#lx\n", debugstr_hstring(classid), debugstr_w(info.dll_path), hr);
    }

    free_class_info(&info);
    return hr;
}

/***********************************************************************
 *      RoActivateInstance (combase.@)
 */
HRESULT WINAPI RoActivateInstance(HSTRING classid, IInspectable **instance)
{
    IActivationFactory *factory;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), instance);

    if (!instance)
        return E_INVALIDARG;
    *instance = NULL;

    hr = RoGetActivationFactory(classid, &IID_IActivationFactory, (void **)&factory);
    if (SUCCEEDED(hr))
    {
        hr = IActivationFactory_ActivateInstance(factory, instance);
        IActivationFactory_Release(factory);
    }

    return hr;
}

/***********************************************************************
 *      RoRegisterActivationFactories (combase.@)
 */
HRESULT WINAPI RoRegisterActivationFactories(HSTRING *classes, PFNGETACTIVATIONFACTORY *callbacks,
                                             UINT32 count, RO_REGISTRATION_COOKIE *cookie)
{
    struct reg_factory_cookie *cookie_obj;
    struct reg_factory_entry *entry, *next;
    UINT32 i, j;
    HRESULT hr;

    TRACE("(%p, %p, %u, %p)\n", classes, callbacks, count, cookie);

    if (!cookie)
        return E_INVALIDARG;
    *cookie = NULL;

    if (FAILED(hr = ensure_mta()))
        return hr;

    if (!count || !classes || !callbacks)
        return E_INVALIDARG;

    for (i = 0; i < count; i++)
    {
        if (!is_valid_classid(classes[i]) || !callbacks[i])
            return E_INVALIDARG;
        for (j = 0; j < i; j++)
        {
            if (!wcscmp(WindowsGetStringRawBuffer(classes[i], NULL),
                        WindowsGetStringRawBuffer(classes[j], NULL)))
                return CO_E_OBJISREG;
        }
    }

    if (!(cookie_obj = malloc(sizeof(*cookie_obj))))
        return E_OUTOFMEMORY;
    list_init(&cookie_obj->entries);

    for (i = 0; i < count; i++)
    {
        entry = calloc(1, sizeof(*entry));
        if (!entry)
        {
            hr = E_OUTOFMEMORY;
            goto fail;
        }
        hr = WindowsDuplicateString(classes[i], &entry->classid);
        if (FAILED(hr))
        {
            free(entry);
            goto fail;
        }
        entry->classid_hash = combase_hash_wstr(WindowsGetStringRawBuffer(entry->classid, NULL));
        list_init(&entry->hash_entry);
        entry->callback = callbacks[i];
        list_add_tail(&cookie_obj->entries, &entry->cookie_entry);
    }

    AcquireSRWLockExclusive(&reg_factories_lock);
    LIST_FOR_EACH_ENTRY(entry, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
    {
        const WCHAR *cid = WindowsGetStringRawBuffer(entry->classid, NULL);

        if (find_registered_factory_locked(cid, entry->classid_hash))
        {
            ReleaseSRWLockExclusive(&reg_factories_lock);
            hr = CO_E_OBJISREG;
            goto fail;
        }
    }
    LIST_FOR_EACH_ENTRY(entry, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
    {
        list_add_tail(&reg_factories, &entry->global_entry);
        if (!reg_factories_hash.buckets || (reg_factories_hash.count + 1) * 4 >= reg_factories_hash.bucket_count * 3)
            reg_factories_hash_grow();
        if (reg_factories_hash.buckets && entry->hash_entry.next == &entry->hash_entry)
        {
            list_add_head(&reg_factories_hash.buckets[entry->classid_hash & (reg_factories_hash.bucket_count - 1)],
                          &entry->hash_entry);
            reg_factories_hash.count++;
        }
    }
    list_add_tail(&reg_factory_cookies, &cookie_obj->global_cookie_entry);
    ReleaseSRWLockExclusive(&reg_factories_lock);

    *cookie = (RO_REGISTRATION_COOKIE)cookie_obj;
    return S_OK;

fail:
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
    {
        list_remove(&entry->cookie_entry);
        WindowsDeleteString(entry->classid);
        free(entry);
    }
    free(cookie_obj);
    return hr;
}

/***********************************************************************
 *      RoRevokeActivationFactories (combase.@)
 */
void WINAPI RoRevokeActivationFactories(RO_REGISTRATION_COOKIE cookie)
{
    struct reg_factory_cookie *cur, *cookie_obj = NULL;
    struct reg_factory_entry *entry, *next;

    TRACE("(%p)\n", cookie);

    if (!cookie || RtlDllShutdownInProgress())
        return;

    AcquireSRWLockExclusive(&reg_factories_lock);
    LIST_FOR_EACH_ENTRY(cur, &reg_factory_cookies, struct reg_factory_cookie, global_cookie_entry)
    {
        if (cur == (struct reg_factory_cookie *)cookie)
        {
            list_remove(&cur->global_cookie_entry);
            cookie_obj = cur;
            LIST_FOR_EACH_ENTRY(entry, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
            {
                list_remove(&entry->global_entry);
                if (entry->hash_entry.next != &entry->hash_entry)
                {
                    list_remove(&entry->hash_entry);
                    reg_factories_hash.count--;
                }
            }
            break;
        }
    }
    ReleaseSRWLockExclusive(&reg_factories_lock);

    if (!cookie_obj)
        return;

    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
    {
        list_remove(&entry->cookie_entry);
        WindowsDeleteString(entry->classid);
        free(entry);
    }
    free(cookie_obj);
}

/***********************************************************************
 *      IActivatableClassRegistration & RoGetActivatableClassRegistration
 */
struct activatable_class_reg
{
    IActivatableClassRegistration IActivatableClassRegistration_iface;
    LONG ref;
    HSTRING class_id;
    HSTRING dll_path;
    HSTRING server_name;
    ActivationType activation_type;
    RegistrationScope scope;
    ThreadingType threading_type;
    TrustLevel trust_level;
};

static inline struct activatable_class_reg *impl_from_IActivatableClassRegistration(IActivatableClassRegistration *iface)
{
    return CONTAINING_RECORD(iface, struct activatable_class_reg, IActivatableClassRegistration_iface);
}

static HRESULT WINAPI class_reg_QueryInterface(IActivatableClassRegistration *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IActivatableClassRegistration))
    {
        *ppv = iface;
        iface->lpVtbl->AddRef(iface);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI class_reg_AddRef(IActivatableClassRegistration *iface)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI class_reg_Release(IActivatableClassRegistration *iface)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        WindowsDeleteString(impl->class_id);
        WindowsDeleteString(impl->dll_path);
        WindowsDeleteString(impl->server_name);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI class_reg_GetIids(IActivatableClassRegistration *iface, ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    *out = IID_IActivatableClassRegistration;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI class_reg_GetRuntimeClassName(IActivatableClassRegistration *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.ActivatableClassRegistration";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI class_reg_GetTrustLevel(IActivatableClassRegistration *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI class_reg_get_ActivatableClassId(IActivatableClassRegistration *iface, HSTRING *class_id)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    return WindowsDuplicateString(impl->class_id, class_id);
}

static HRESULT WINAPI class_reg_get_ActivationType(IActivatableClassRegistration *iface, ActivationType *activation_type)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    if (!activation_type) return E_POINTER;
    *activation_type = impl->activation_type;
    return S_OK;
}

static HRESULT WINAPI class_reg_get_RegistrationScope(IActivatableClassRegistration *iface, RegistrationScope *scope)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    if (!scope) return E_POINTER;
    *scope = impl->scope;
    return S_OK;
}

static HRESULT WINAPI class_reg_get_Attributes(IActivatableClassRegistration *iface, void **attributes)
{
    if (!attributes) return E_POINTER;
    *attributes = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI class_reg_get_DllPath(IActivatableClassRegistration *iface, HSTRING *dll_path)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    return WindowsDuplicateString(impl->dll_path, dll_path);
}

static HRESULT WINAPI class_reg_get_ThreadingType(IActivatableClassRegistration *iface, ThreadingType *threading_type)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    if (!threading_type) return E_POINTER;
    *threading_type = impl->threading_type;
    return S_OK;
}

static HRESULT WINAPI class_reg_get_TrustLevel(IActivatableClassRegistration *iface, TrustLevel *trust_level)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    if (!trust_level) return E_POINTER;
    *trust_level = impl->trust_level;
    return S_OK;
}

static HRESULT WINAPI class_reg_get_ServerName(IActivatableClassRegistration *iface, HSTRING *server_name)
{
    struct activatable_class_reg *impl = impl_from_IActivatableClassRegistration(iface);
    return WindowsDuplicateString(impl->server_name, server_name);
}

static const IActivatableClassRegistrationVtbl class_reg_vtbl =
{
    class_reg_QueryInterface,
    class_reg_AddRef,
    class_reg_Release,
    class_reg_GetIids,
    class_reg_GetRuntimeClassName,
    class_reg_GetTrustLevel,
    class_reg_get_ActivatableClassId,
    class_reg_get_ActivationType,
    class_reg_get_RegistrationScope,
    class_reg_get_Attributes,
    class_reg_get_DllPath,
    class_reg_get_ThreadingType,
    class_reg_get_TrustLevel,
    class_reg_get_ServerName,
};

/***********************************************************************
 *      RoGetActivatableClassRegistration (combase.@)
 */
HRESULT WINAPI RoGetActivatableClassRegistration(HSTRING classid, IActivatableClassRegistration **out)
{
    struct activatable_class_reg *impl;
    struct class_info info;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), out);

    if (!out)
        return E_INVALIDARG;
    *out = NULL;

    if (!is_valid_classid(classid))
        return E_INVALIDARG;

    hr = lookup_class_info(WindowsGetStringRawBuffer(classid, NULL), &info);
    if (FAILED(hr))
        return hr;

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        free_class_info(&info);
        return E_OUTOFMEMORY;
    }

    impl->IActivatableClassRegistration_iface.lpVtbl = &class_reg_vtbl;
    impl->ref = 1;
    impl->activation_type = info.activation_type;
    impl->scope = info.scope;
    impl->threading_type = info.threading_type;
    impl->trust_level = info.trust_level;

    hr = WindowsDuplicateString(classid, &impl->class_id);
    if (SUCCEEDED(hr) && info.dll_path)
        hr = WindowsCreateString(info.dll_path, wcslen(info.dll_path), &impl->dll_path);
    if (SUCCEEDED(hr) && info.server_name)
        hr = WindowsCreateString(info.server_name, wcslen(info.server_name), &impl->server_name);

    free_class_info(&info);

    if (FAILED(hr))
    {
        class_reg_Release(&impl->IActivatableClassRegistration_iface);
        return hr;
    }

    *out = &impl->IActivatableClassRegistration_iface;
    return S_OK;
}

/***********************************************************************
 *      RFC 3174 SHA-1 & RoGetParameterizedTypeInstanceIID (UUIDv5)
 */
struct sha1_ctx
{
    UINT32 state[5];
    UINT64 count;
    BYTE buffer[64];
};

static UINT32 sha1_rol(UINT32 value, unsigned int bits)
{
    return (value << bits) | (value >> (32 - bits));
}

static void sha1_transform(UINT32 state[5], const BYTE block[64])
{
    UINT32 w[80], a, b, c, d, e, f, k, temp;
    unsigned int i;

    for (i = 0; i < 16; i++)
    {
        w[i] = ((UINT32)block[i * 4] << 24) |
               ((UINT32)block[i * 4 + 1] << 16) |
               ((UINT32)block[i * 4 + 2] << 8) |
               ((UINT32)block[i * 4 + 3]);
    }
    for (i = 16; i < 80; i++)
        w[i] = sha1_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];

    for (i = 0; i < 80; i++)
    {
        if (i < 20)
        {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999u;
        }
        else if (i < 40)
        {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        }
        else if (i < 60)
        {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        }
        else
        {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        temp = sha1_rol(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = sha1_rol(b, 30);
        b = a;
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

static void sha1_init(struct sha1_ctx *ctx)
{
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xEFCDAB89u;
    ctx->state[2] = 0x98BADCFEu;
    ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xC3D2E1F0u;
    ctx->count = 0;
}

static void sha1_update(struct sha1_ctx *ctx, const BYTE *data, size_t len)
{
    size_t idx = (size_t)(ctx->count & 63);
    ctx->count += len;

    if (idx && idx + len >= 64)
    {
        memcpy(ctx->buffer + idx, data, 64 - idx);
        sha1_transform(ctx->state, ctx->buffer);
        data += 64 - idx;
        len -= 64 - idx;
        idx = 0;
    }
    while (len >= 64)
    {
        sha1_transform(ctx->state, data);
        data += 64;
        len -= 64;
    }
    if (len)
        memcpy(ctx->buffer + idx, data, len);
}

static void sha1_final(struct sha1_ctx *ctx, BYTE digest[20])
{
    UINT64 bits = ctx->count * 8;
    BYTE pad = 0x80;
    BYTE zero = 0;
    BYTE len_be[8];
    unsigned int i;

    for (i = 0; i < 8; i++)
        len_be[i] = (BYTE)((bits >> (56 - i * 8)) & 0xFF);

    sha1_update(ctx, &pad, 1);
    while ((ctx->count & 63) != 56)
        sha1_update(ctx, &zero, 1);
    sha1_update(ctx, len_be, 8);

    for (i = 0; i < 5; i++)
    {
        digest[i * 4]     = (BYTE)((ctx->state[i] >> 24) & 0xFF);
        digest[i * 4 + 1] = (BYTE)((ctx->state[i] >> 16) & 0xFF);
        digest[i * 4 + 2] = (BYTE)((ctx->state[i] >> 8) & 0xFF);
        digest[i * 4 + 3] = (BYTE)(ctx->state[i] & 0xFF);
    }
}

struct sig_buf
{
    char *data;
    size_t len;
    size_t cap;
};

#define MAX_PARAM_SIG_LEN (1u << 20)

static BOOL sig_append_n(struct sig_buf *sb, const char *str, size_t n)
{
    size_t needed;

    if (n >= MAX_PARAM_SIG_LEN || sb->len > MAX_PARAM_SIG_LEN - 1 - n)
        return FALSE;
    needed = sb->len + n + 1;
    if (needed > sb->cap)
    {
        size_t new_cap = sb->cap ? sb->cap : 128;
        char *new_data;
        while (new_cap < needed)
            new_cap = (new_cap >= MAX_PARAM_SIG_LEN / 2) ? MAX_PARAM_SIG_LEN : new_cap * 2;
        new_data = realloc(sb->data, new_cap);
        if (!new_data)
            return FALSE;
        sb->data = new_data;
        sb->cap = new_cap;
    }
    memcpy(sb->data + sb->len, str, n);
    sb->len += n;
    sb->data[sb->len] = 0;
    return TRUE;
}

static BOOL sig_append(struct sig_buf *sb, const char *str)
{
    return sig_append_n(sb, str, strlen(str));
}

static BOOL sig_append_wstr(struct sig_buf *sb, const WCHAR *wstr)
{
    int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);
    char *tmp;
    BOOL ok;

    if (utf8_len <= 1)
        return TRUE;
    tmp = malloc(utf8_len);
    if (!tmp)
        return FALSE;
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, tmp, utf8_len, NULL, NULL);
    ok = sig_append_n(sb, tmp, (size_t)(utf8_len - 1));
    free(tmp);
    return ok;
}

static BOOL sig_append_guid(struct sig_buf *sb, const GUID *g)
{
    char buf[40];
    snprintf(buf, sizeof(buf), "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
             g->Data1, g->Data2, g->Data3,
             g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3],
             g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
    return sig_append(sb, buf);
}

enum md_builder_kind
{
    MD_KIND_NONE = 0,
    MD_KIND_INTERFACE,
    MD_KIND_DELEGATE,
    MD_KIND_IFACE_GROUP_SIMPLE,
    MD_KIND_IFACE_GROUP_PARAM,
    MD_KIND_RC_SIMPLE,
    MD_KIND_RC_PARAM,
    MD_KIND_STRUCT,
    MD_KIND_ENUM,
    MD_KIND_PARAM_INTERFACE,
    MD_KIND_PARAM_DELEGATE,
};

struct md_builder
{
    IRoSimpleMetaDataBuilder IRoSimpleMetaDataBuilder_iface;
    enum md_builder_kind kind;
    GUID iid;
    BOOL has_iid;
    UINT32 count;
    WCHAR *type_name;
    WCHAR *default_name;
    WCHAR **elements;
};

static inline struct md_builder *impl_from_IRoSimpleMetaDataBuilder(IRoSimpleMetaDataBuilder *iface)
{
    return CONTAINING_RECORD(iface, struct md_builder, IRoSimpleMetaDataBuilder_iface);
}

static void md_builder_reset(struct md_builder *b)
{
    UINT32 i;
    free(b->type_name);
    free(b->default_name);
    if (b->elements)
    {
        for (i = 0; i < b->count; i++)
            free(b->elements[i]);
        free(b->elements);
    }
    b->kind = MD_KIND_NONE;
    b->has_iid = FALSE;
    b->count = 0;
    b->type_name = NULL;
    b->default_name = NULL;
    b->elements = NULL;
}

static HRESULT md_builder_copy_elements(struct md_builder *b, UINT32 count, const WCHAR **elems)
{
    UINT32 i;
    if (!count)
        return S_OK;
    if (!elems)
        return E_INVALIDARG;
    b->elements = calloc(count, sizeof(WCHAR *));
    if (!b->elements)
        return E_OUTOFMEMORY;
    b->count = count;
    for (i = 0; i < count; i++)
    {
        if (!elems[i])
            return E_INVALIDARG;
        if (!(b->elements[i] = wcsdup(elems[i])))
            return E_OUTOFMEMORY;
    }
    return S_OK;
}

static HRESULT WINAPI md_SetWinRtInterface(IRoSimpleMetaDataBuilder *iface, GUID iid)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    b->kind = MD_KIND_INTERFACE;
    b->iid = iid;
    b->has_iid = TRUE;
    return S_OK;
}

static HRESULT WINAPI md_SetDelegate(IRoSimpleMetaDataBuilder *iface, GUID iid)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    b->kind = MD_KIND_DELEGATE;
    b->iid = iid;
    b->has_iid = TRUE;
    return S_OK;
}

static HRESULT WINAPI md_SetInterfaceGroupSimpleDefault(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, const WCHAR *default_name, const GUID *default_iid)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    if (!typename || (!default_name && !default_iid))
        return E_INVALIDARG;
    b->kind = MD_KIND_IFACE_GROUP_SIMPLE;
    if (!(b->type_name = wcsdup(typename)))
        return E_OUTOFMEMORY;
    if (default_name && !(b->default_name = wcsdup(default_name)))
        return E_OUTOFMEMORY;
    if (default_iid)
    {
        b->iid = *default_iid;
        b->has_iid = TRUE;
    }
    return S_OK;
}

static HRESULT WINAPI md_SetInterfaceGroupParameterizedDefault(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, UINT32 count, const WCHAR **elements)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    HRESULT hr;
    md_builder_reset(b);
    if (!typename || !count || !elements)
        return E_INVALIDARG;
    b->kind = MD_KIND_IFACE_GROUP_PARAM;
    if (!(b->type_name = wcsdup(typename)))
        return E_OUTOFMEMORY;
    if (FAILED(hr = md_builder_copy_elements(b, count, elements)))
        md_builder_reset(b);
    return hr;
}

static HRESULT WINAPI md_SetRuntimeClassSimpleDefault(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, const WCHAR *default_name, const GUID *default_iid)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    if (!typename || (!default_name && !default_iid))
        return E_INVALIDARG;
    b->kind = MD_KIND_RC_SIMPLE;
    if (!(b->type_name = wcsdup(typename)))
        return E_OUTOFMEMORY;
    if (default_name && !(b->default_name = wcsdup(default_name)))
        return E_OUTOFMEMORY;
    if (default_iid)
    {
        b->iid = *default_iid;
        b->has_iid = TRUE;
    }
    return S_OK;
}

static HRESULT WINAPI md_SetRuntimeClassParameterizedDefault(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, UINT32 count, const WCHAR **elements)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    HRESULT hr;
    md_builder_reset(b);
    if (!typename || !count || !elements)
        return E_INVALIDARG;
    b->kind = MD_KIND_RC_PARAM;
    if (!(b->type_name = wcsdup(typename)))
        return E_OUTOFMEMORY;
    if (FAILED(hr = md_builder_copy_elements(b, count, elements)))
        md_builder_reset(b);
    return hr;
}

static HRESULT WINAPI md_SetStruct(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, UINT32 field_count, const WCHAR **field_typenames)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    HRESULT hr;
    md_builder_reset(b);
    if (!typename || !field_count || !field_typenames)
        return E_INVALIDARG;
    b->kind = MD_KIND_STRUCT;
    if (!(b->type_name = wcsdup(typename)))
        return E_OUTOFMEMORY;
    if (FAILED(hr = md_builder_copy_elements(b, field_count, field_typenames)))
        md_builder_reset(b);
    return hr;
}

static HRESULT WINAPI md_SetEnum(IRoSimpleMetaDataBuilder *iface,
        const WCHAR *typename, const WCHAR *base_type)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    if (!typename || !base_type)
        return E_INVALIDARG;
    b->kind = MD_KIND_ENUM;
    if (!(b->type_name = wcsdup(typename)) || !(b->default_name = wcsdup(base_type)))
    {
        md_builder_reset(b);
        return E_OUTOFMEMORY;
    }
    return S_OK;
}

static HRESULT WINAPI md_SetParameterizedInterface(IRoSimpleMetaDataBuilder *iface, GUID iid, UINT32 arg_count)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    if (!arg_count)
        return E_INVALIDARG;
    b->kind = MD_KIND_PARAM_INTERFACE;
    b->iid = iid;
    b->has_iid = TRUE;
    b->count = arg_count;
    return S_OK;
}

static HRESULT WINAPI md_SetParameterizedDelegate(IRoSimpleMetaDataBuilder *iface, GUID iid, UINT32 arg_count)
{
    struct md_builder *b = impl_from_IRoSimpleMetaDataBuilder(iface);
    md_builder_reset(b);
    if (!arg_count)
        return E_INVALIDARG;
    b->kind = MD_KIND_PARAM_DELEGATE;
    b->iid = iid;
    b->has_iid = TRUE;
    b->count = arg_count;
    return S_OK;
}

static const IRoSimpleMetaDataBuilderVtbl md_builder_vtbl =
{
    md_SetWinRtInterface,
    md_SetDelegate,
    md_SetInterfaceGroupSimpleDefault,
    md_SetInterfaceGroupParameterizedDefault,
    md_SetRuntimeClassSimpleDefault,
    md_SetRuntimeClassParameterizedDefault,
    md_SetStruct,
    md_SetEnum,
    md_SetParameterizedInterface,
    md_SetParameterizedDelegate,
};

static const char *lookup_primitive_sig(const WCHAR *name)
{
    static const struct { const WCHAR *name; const char *sig; } primitives[] =
    {
        { L"Boolean",       "b1" },
        { L"UInt8",         "u1" },
        { L"Int16",         "i2" },
        { L"UInt16",        "u2" },
        { L"Int32",         "i4" },
        { L"UInt32",        "u4" },
        { L"Int64",         "i8" },
        { L"UInt64",        "u8" },
        { L"Single",        "f4" },
        { L"Double",        "f8" },
        { L"Char16",        "c2" },
        { L"String",        "string" },
        { L"Guid",          "g16" },
        { L"Object",        "cinterface(IInspectable)" },
        { L"IInspectable",  "cinterface(IInspectable)" },
    };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(primitives); i++)
        if (!wcscmp(name, primitives[i].name))
            return primitives[i].sig;
    return NULL;
}

static HRESULT build_type_signature(UINT32 count, const WCHAR **elements, UINT32 *pos,
                                    const IRoMetaDataLocator *locator, struct sig_buf *sb,
                                    BOOL is_root, unsigned int depth)
{
    struct md_builder builder;
    const WCHAR *elem;
    const char *prim;
    HRESULT hr = S_OK;
    UINT32 i;

    if (depth > 64)
        return RO_E_METADATA_INVALID_TYPE_FORMAT;
    if (*pos >= count || !elements[*pos] || !elements[*pos][0])
        return E_INVALIDARG;

    elem = elements[(*pos)++];
    if (!is_root && (prim = lookup_primitive_sig(elem)))
        return sig_append(sb, prim) ? S_OK : E_OUTOFMEMORY;

    memset(&builder, 0, sizeof(builder));
    builder.IRoSimpleMetaDataBuilder_iface.lpVtbl = &md_builder_vtbl;

    hr = IRoMetaDataLocator_Locate((IRoMetaDataLocator *)locator, elem, &builder.IRoSimpleMetaDataBuilder_iface);
    if (FAILED(hr))
    {
        md_builder_reset(&builder);
        return hr;
    }

    if (is_root && builder.kind != MD_KIND_PARAM_INTERFACE && builder.kind != MD_KIND_PARAM_DELEGATE)
    {
        /* Non-parameterized top-level type cannot be instantiated as parameterized IID unless requested;
         * if it's a concrete interface/delegate/rc, still emit or reject?
         * WinRT RoGetParameterizedTypeInstanceIID requires a parameterized interface or delegate at root,
         * EXCEPT when a non-parameterized type is passed, Windows returns E_INVALIDARG. */
        md_builder_reset(&builder);
        return E_INVALIDARG;
    }

    switch (builder.kind)
    {
    case MD_KIND_INTERFACE:
        if (!sig_append_guid(sb, &builder.iid))
            hr = E_OUTOFMEMORY;
        break;

    case MD_KIND_DELEGATE:
        if (!sig_append(sb, "delegate(") || !sig_append_guid(sb, &builder.iid) || !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;

    case MD_KIND_IFACE_GROUP_SIMPLE:
        if (builder.has_iid)
        {
            if (!sig_append_guid(sb, &builder.iid))
                hr = E_OUTOFMEMORY;
        }
        else
        {
            const WCHAR *def_elem = builder.default_name;
            UINT32 sub_pos = 0;
            hr = build_type_signature(1, &def_elem, &sub_pos, locator, sb, FALSE, depth + 1);
        }
        break;

    case MD_KIND_IFACE_GROUP_PARAM:
    {
        UINT32 sub_pos = 0;
        hr = build_type_signature(builder.count, (const WCHAR **)builder.elements, &sub_pos, locator, sb, FALSE, depth + 1);
        if (SUCCEEDED(hr) && sub_pos != builder.count)
            hr = E_INVALIDARG;
        break;
    }

    case MD_KIND_RC_SIMPLE:
        if (!sig_append(sb, "rc(") || !sig_append_wstr(sb, builder.type_name) || !sig_append(sb, ";"))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        if (builder.has_iid)
        {
            if (!sig_append_guid(sb, &builder.iid))
                hr = E_OUTOFMEMORY;
        }
        else
        {
            const WCHAR *def_elem = builder.default_name;
            UINT32 sub_pos = 0;
            hr = build_type_signature(1, &def_elem, &sub_pos, locator, sb, FALSE, depth + 1);
        }
        if (SUCCEEDED(hr) && !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;

    case MD_KIND_RC_PARAM:
    {
        UINT32 sub_pos = 0;
        if (!sig_append(sb, "rc(") || !sig_append_wstr(sb, builder.type_name) || !sig_append(sb, ";"))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        hr = build_type_signature(builder.count, (const WCHAR **)builder.elements, &sub_pos, locator, sb, FALSE, depth + 1);
        if (SUCCEEDED(hr) && sub_pos != builder.count)
            hr = E_INVALIDARG;
        if (SUCCEEDED(hr) && !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;
    }

    case MD_KIND_STRUCT:
        if (!sig_append(sb, "struct(") || !sig_append_wstr(sb, builder.type_name))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        for (i = 0; i < builder.count && SUCCEEDED(hr); i++)
        {
            const WCHAR *field_elem = builder.elements[i];
            UINT32 sub_pos = 0;
            if (!sig_append(sb, ";"))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            hr = build_type_signature(1, &field_elem, &sub_pos, locator, sb, FALSE, depth + 1);
        }
        if (SUCCEEDED(hr) && !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;

    case MD_KIND_ENUM:
        prim = lookup_primitive_sig(builder.default_name);
        if (!prim || (strcmp(prim, "i4") && strcmp(prim, "u4")))
        {
            hr = E_INVALIDARG;
            break;
        }
        if (!sig_append(sb, "enum(") || !sig_append_wstr(sb, builder.type_name) ||
            !sig_append(sb, ";") || !sig_append(sb, prim) || !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;

    case MD_KIND_PARAM_INTERFACE:
    case MD_KIND_PARAM_DELEGATE:
    {
        BOOL wrap_delegate = (!is_root && builder.kind == MD_KIND_PARAM_DELEGATE);
        if (wrap_delegate && !sig_append(sb, "delegate("))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        if (!sig_append(sb, "pinterface(") || !sig_append_guid(sb, &builder.iid))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        for (i = 0; i < builder.count && SUCCEEDED(hr); i++)
        {
            if (!sig_append(sb, ";"))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            hr = build_type_signature(count, elements, pos, locator, sb, FALSE, depth + 1);
        }
        if (SUCCEEDED(hr) && !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        if (SUCCEEDED(hr) && wrap_delegate && !sig_append(sb, ")"))
            hr = E_OUTOFMEMORY;
        break;
    }

    default:
        hr = E_INVALIDARG;
        break;
    }

    md_builder_reset(&builder);
    return hr;
}

struct param_iid_extra
{
    char sig[1];
};

/***********************************************************************
 *      RoGetParameterizedTypeInstanceIID (combase.@)
 */
HRESULT WINAPI RoGetParameterizedTypeInstanceIID(UINT32 name_element_count, const WCHAR **name_elements,
                                                 const IRoMetaDataLocator *meta_data_locator, GUID *iid,
                                                 ROPARAMIIDHANDLE *extra)
{
    static const BYTE winrt_ns_be[16] =
    {
        0x11, 0xf4, 0x7a, 0xd5, 0x7b, 0x73, 0x42, 0xc0,
        0xab, 0xae, 0x87, 0x8b, 0x1e, 0x16, 0xad, 0xee
    };
    struct sig_buf sb = {0};
    struct sha1_ctx sha1;
    BYTE digest[20];
    UINT32 pos = 0;
    HRESULT hr;

    TRACE("(%u, %p, %p, %p, %p)\n", name_element_count, name_elements, meta_data_locator, iid, extra);

    if (iid) *iid = GUID_NULL;
    if (extra) *extra = NULL;

    if (!iid || !name_element_count || !name_elements || !meta_data_locator)
        return E_INVALIDARG;

    hr = build_type_signature(name_element_count, name_elements, &pos, meta_data_locator, &sb, TRUE, 0);
    if (SUCCEEDED(hr) && pos != name_element_count)
        hr = E_INVALIDARG;

    if (FAILED(hr))
    {
        free(sb.data);
        return hr;
    }

    sha1_init(&sha1);
    sha1_update(&sha1, winrt_ns_be, sizeof(winrt_ns_be));
    sha1_update(&sha1, (const BYTE *)sb.data, sb.len);
    sha1_final(&sha1, digest);

    iid->Data1 = ((UINT32)digest[0] << 24) | ((UINT32)digest[1] << 16) | ((UINT32)digest[2] << 8) | digest[3];
    iid->Data2 = ((UINT16)digest[4] << 8) | digest[5];
    iid->Data3 = ((((UINT16)digest[6] << 8) | digest[7]) & 0x0FFFu) | 0x5000u;
    memcpy(iid->Data4, digest + 8, 8);
    iid->Data4[0] = (iid->Data4[0] & 0x3Fu) | 0x80u;

    if (extra)
    {
        struct param_iid_extra *ext = malloc(offsetof(struct param_iid_extra, sig[sb.len + 1]));
        if (!ext)
        {
            free(sb.data);
            *iid = GUID_NULL;
            return E_OUTOFMEMORY;
        }
        memcpy(ext->sig, sb.data, sb.len + 1);
        *extra = (ROPARAMIIDHANDLE)ext;
    }

    free(sb.data);
    return S_OK;
}

/***********************************************************************
 *      RoFreeParameterizedTypeExtra (combase.@)
 */
void WINAPI RoFreeParameterizedTypeExtra(ROPARAMIIDHANDLE extra)
{
    TRACE("(%p)\n", extra);
    free(extra);
}

/***********************************************************************
 *      RoParameterizedTypeExtraGetTypeSignature (combase.@)
 */
const char * WINAPI RoParameterizedTypeExtraGetTypeSignature(ROPARAMIIDHANDLE extra)
{
    const struct param_iid_extra *ext = (const struct param_iid_extra *)extra;
    TRACE("(%p)\n", extra);
    if (!ext)
        return NULL;
    return ext->sig;
}

/***********************************************************************
 *      IAgileReference & RoGetAgileReference
 */
struct agile_reference
{
    IAgileReference IAgileReference_iface;
    enum AgileReferenceOptions option;
    IID iid;
    IStream *marshal_stream;
    CRITICAL_SECTION cs;
    IUnknown *obj;
    BOOLEAN is_agile;
    IUnknown *ctx;
    LONG ref;
};

static HRESULT marshal_object_in_agile_reference(struct agile_reference *ref, REFIID riid, IUnknown *obj)
{
    HRESULT hr;

    hr = CreateStreamOnHGlobal(0, TRUE, &ref->marshal_stream);
    if (FAILED(hr))
        return hr;

    hr = CoMarshalInterface(ref->marshal_stream, riid, obj, MSHCTX_INPROC, NULL, MSHLFLAGS_TABLESTRONG);
    if (FAILED(hr))
    {
        IStream_Release(ref->marshal_stream);
        ref->marshal_stream = NULL;
    }
    return hr;
}

static inline struct agile_reference *impl_from_IAgileReference(IAgileReference *iface)
{
    return CONTAINING_RECORD(iface, struct agile_reference, IAgileReference_iface);
}

static HRESULT WINAPI agile_ref_QueryInterface(IAgileReference *iface, REFIID riid, void **obj)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), obj);

    if (!riid || !obj) return E_INVALIDARG;

    if (IsEqualGUID(riid, &IID_IUnknown)
        || IsEqualGUID(riid, &IID_IAgileObject)
        || IsEqualGUID(riid, &IID_IAgileReference))
    {
        IUnknown_AddRef(iface);
        *obj = iface;
        return S_OK;
    }

    *obj = NULL;
    FIXME("interface %s is not implemented\n", debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI agile_ref_AddRef(IAgileReference *iface)
{
    struct agile_reference *impl = impl_from_IAgileReference(iface);
    return InterlockedIncrement(&impl->ref);
}

struct release_context_params
{
    IUnknown *obj;
};

static HRESULT WINAPI release_object_in_context(ComCallData *arg)
{
    struct release_context_params *params = (struct release_context_params *)arg;
    IUnknown_Release(params->obj);
    return S_OK;
}

static ULONG WINAPI agile_ref_Release(IAgileReference *iface)
{
    struct agile_reference *impl = impl_from_IAgileReference(iface);
    LONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        TRACE("destroying %p\n", iface);

        if (impl->obj)
        {
            void *cur_ctx = NULL;
            if (impl->is_agile || (SUCCEEDED(CoGetContextToken((ULONG_PTR *)&cur_ctx)) && cur_ctx == impl->ctx))
            {
                IUnknown_Release(impl->obj);
            }
            else if (impl->ctx)
            {
                IContextCallback *ctx_cb;
                if (SUCCEEDED(IUnknown_QueryInterface(impl->ctx, &IID_IContextCallback, (void **)&ctx_cb)))
                {
                    struct release_context_params params = { impl->obj };
                    if (FAILED(IContextCallback_ContextCallback(ctx_cb, release_object_in_context,
                            (ComCallData *)&params, &IID_IContextCallback, 5, NULL)))
                        IUnknown_Release(impl->obj);
                    IContextCallback_Release(ctx_cb);
                }
                else
                    IUnknown_Release(impl->obj);
            }
            else
                IUnknown_Release(impl->obj);
        }

        if (impl->marshal_stream)
        {
            LARGE_INTEGER zero = {0};

            IStream_Seek(impl->marshal_stream, zero, STREAM_SEEK_SET, NULL);
            CoReleaseMarshalData(impl->marshal_stream);
            IStream_Release(impl->marshal_stream);
        }
        DeleteCriticalSection(&impl->cs);
        free(impl);
    }

    return ref;
}

struct marshal_context_params
{
    struct agile_reference *impl;
    REFIID iid;
};

static HRESULT WINAPI marshal_object_in_context(ComCallData *arg)
{
    struct marshal_context_params *params = (struct marshal_context_params *)arg;
    return marshal_object_in_agile_reference(params->impl, params->iid, params->impl->obj);
}

static HRESULT WINAPI agile_ref_Resolve(IAgileReference *iface, REFIID riid, void **obj)
{
    struct agile_reference *impl = impl_from_IAgileReference(iface);
    LARGE_INTEGER zero = {0};
    void *cur_ctx;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), obj);

    if (!obj || !riid)
        return E_INVALIDARG;
    *obj = NULL;

    if (impl->is_agile)
        return IUnknown_QueryInterface(impl->obj, riid, obj);

    if (FAILED(hr = CoGetContextToken((ULONG_PTR *)&cur_ctx)))
        return hr;

    EnterCriticalSection(&impl->cs);
    if (impl->option == AGILEREFERENCE_DELAYEDMARSHAL && impl->marshal_stream == NULL)
    {
        if (cur_ctx == impl->ctx)
        {
            IUnknown *direct_obj = impl->obj;
            LeaveCriticalSection(&impl->cs);
            return IUnknown_QueryInterface(direct_obj, riid, obj);
        }
        else
        {
            struct marshal_context_params params = { impl, &impl->iid };
            IContextCallback *ctx;

            if (FAILED(hr = IUnknown_QueryInterface(impl->ctx, &IID_IContextCallback, (void **)&ctx)))
            {
                LeaveCriticalSection(&impl->cs);
                return hr;
            }

            hr = IContextCallback_ContextCallback(ctx, marshal_object_in_context, (ComCallData *)&params,
                                                  &IID_IContextCallback, 5, NULL);
            IContextCallback_Release(ctx);
            if (FAILED(hr))
            {
                LeaveCriticalSection(&impl->cs);
                return hr;
            }
        }
    }

    if (SUCCEEDED(hr = IStream_Seek(impl->marshal_stream, zero, STREAM_SEEK_SET, NULL)))
        hr = CoUnmarshalInterface(impl->marshal_stream, riid, obj);

    LeaveCriticalSection(&impl->cs);
    return hr;
}

static const IAgileReferenceVtbl agile_ref_vtbl =
{
    agile_ref_QueryInterface,
    agile_ref_AddRef,
    agile_ref_Release,
    agile_ref_Resolve,
};

static BOOL object_has_interface(IUnknown *obj, REFIID iid)
{
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface(obj, iid, (void **)&unk);
    if (SUCCEEDED(hr))
        IUnknown_Release(unk);
    return SUCCEEDED(hr);
}

/***********************************************************************
 *      RoGetAgileReference (combase.@)
 */
HRESULT WINAPI RoGetAgileReference(enum AgileReferenceOptions option, REFIID riid, IUnknown *obj,
                                   IAgileReference **agile_reference)
{
    struct apartment *apt;
    struct agile_reference *impl;
    HRESULT hr;

    TRACE("(%d, %s, %p, %p).\n", option, debugstr_guid(riid), obj, agile_reference);

    if (option != AGILEREFERENCE_DEFAULT && option != AGILEREFERENCE_DELAYEDMARSHAL)
        return E_INVALIDARG;
    if (!riid || !obj || !agile_reference)
        return E_INVALIDARG;

    if (!(apt = apartment_get_current_or_mta()))
    {
        ERR("Apartment not initialized\n");
        return CO_E_NOTINITIALIZED;
    }
    rpc_start_remoting(apt);
    apartment_release(apt);

    if (!object_has_interface(obj, riid))
        return E_NOINTERFACE;
    if (object_has_interface(obj, &IID_INoMarshal))
        return CO_E_NOT_SUPPORTED;

    impl = calloc(1, sizeof(*impl));
    if (!impl)
        return E_OUTOFMEMORY;

    impl->IAgileReference_iface.lpVtbl = &agile_ref_vtbl;
    impl->option = option;
    impl->iid = *riid;
    impl->is_agile = object_has_interface(obj, &IID_IAgileObject);
    impl->ref = 1;
    if (FAILED(hr = CoGetContextToken((ULONG_PTR *)&impl->ctx)))
    {
        free(impl);
        return hr;
    }

    if (option == AGILEREFERENCE_DELAYEDMARSHAL || impl->is_agile)
    {
        impl->obj = obj;
        IUnknown_AddRef(impl->obj);
    }
    else if (option == AGILEREFERENCE_DEFAULT)
    {
        if (FAILED(hr = marshal_object_in_agile_reference(impl, riid, obj)))
        {
            free(impl);
            return hr;
        }
    }

    InitializeCriticalSection(&impl->cs);

    *agile_reference = &impl->IAgileReference_iface;
    return S_OK;
}

/***********************************************************************
 *      Apartment Identifier & Shutdown Callbacks
 */
HRESULT WINAPI RoGetApartmentIdentifier(UINT64 *identifier)
{
    struct apartment *apt;

    TRACE("(%p)\n", identifier);

    if (!identifier)
        return E_INVALIDARG;
    *identifier = 0;

    if (!(apt = apartment_get_current_or_mta()))
        return CO_E_NOTINITIALIZED;

    *identifier = apartment_get_id(apt);
    apartment_release(apt);
    return S_OK;
}

HRESULT WINAPI RoRegisterForApartmentShutdown(IApartmentShutdown *callback,
        UINT64 *identifier, APARTMENT_SHUTDOWN_REGISTRATION_COOKIE *cookie)
{
    struct tlsdata *tlsdata = NULL;
    struct apartment *apt;
    void *raw_cookie = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", callback, identifier, cookie);

    if (identifier) *identifier = 0;
    if (cookie) *cookie = NULL;

    if (!callback || !identifier || !cookie)
        return E_INVALIDARG;

    if (RtlDllShutdownInProgress())
        return E_UNEXPECTED;

    if (SUCCEEDED(com_get_tlsdata(&tlsdata)) && tlsdata->in_apt_shutdown)
    {
        RoOriginateError(E_UNEXPECTED, NULL);
        return E_UNEXPECTED;
    }

    if (!(apt = apartment_get_current_or_mta()))
        return CO_E_NOTINITIALIZED;

    hr = apartment_register_shutdown(apt, callback, &raw_cookie);
    if (SUCCEEDED(hr))
    {
        *identifier = apartment_get_id(apt);
        *cookie = (APARTMENT_SHUTDOWN_REGISTRATION_COOKIE)raw_cookie;
    }

    apartment_release(apt);
    return hr;
}

HRESULT WINAPI RoUnregisterForApartmentShutdown(APARTMENT_SHUTDOWN_REGISTRATION_COOKIE cookie)
{
    struct tlsdata *tlsdata = NULL;
    struct apartment *apt;
    HRESULT hr;

    TRACE("(%p)\n", cookie);

    if (RtlDllShutdownInProgress())
        return E_UNEXPECTED;

    if (SUCCEEDED(com_get_tlsdata(&tlsdata)) && tlsdata->in_apt_shutdown)
        return E_UNEXPECTED;

    if (!cookie)
        return E_INVALIDARG;

    if (!(apt = apartment_get_current_or_mta()))
        return CO_E_NOTINITIALIZED;

    hr = apartment_unregister_shutdown(apt, cookie);
    apartment_release(apt);
    return hr;
}

/***********************************************************************
 *      RoGetServerActivatableClasses (combase.@)
 */
HRESULT WINAPI RoGetServerActivatableClasses(HSTRING name, HSTRING **classes, DWORD *count)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_hstring(name), classes, count);

    if (classes)
        *classes = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

/***********************************************************************
 *      WinRT Restricted Error Info & Error Origination / Transformation
 */
static LONG error_reporting_flags = RO_ERROR_REPORTING_USESETERRORINFO;

struct restricted_error_info
{
    IErrorInfo IErrorInfo_iface;
    IRestrictedErrorInfo IRestrictedErrorInfo_iface;
    ILanguageExceptionErrorInfo2 ILanguageExceptionErrorInfo2_iface;
    IRestrictedErrorInfoContext IRestrictedErrorInfoContext_iface;
    LONG ref;

    HRESULT error;
    WCHAR *fallback_desc;
    WCHAR *restricted_desc;
    WCHAR *sid;
    IUnknown *lang_ex;
    IRestrictedErrorInfo *prev_error;
    void *stack_frames[64];
    USHORT stack_depth;
};

static inline struct restricted_error_info *impl_from_rei_IErrorInfo(IErrorInfo *iface)
{
    return CONTAINING_RECORD(iface, struct restricted_error_info, IErrorInfo_iface);
}

static inline struct restricted_error_info *impl_from_IRestrictedErrorInfo(IRestrictedErrorInfo *iface)
{
    return CONTAINING_RECORD(iface, struct restricted_error_info, IRestrictedErrorInfo_iface);
}

static inline struct restricted_error_info *impl_from_ILanguageExceptionErrorInfo2(ILanguageExceptionErrorInfo2 *iface)
{
    return CONTAINING_RECORD(iface, struct restricted_error_info, ILanguageExceptionErrorInfo2_iface);
}

static inline struct restricted_error_info *impl_from_IRestrictedErrorInfoContext(IRestrictedErrorInfoContext *iface)
{
    return CONTAINING_RECORD(iface, struct restricted_error_info, IRestrictedErrorInfoContext_iface);
}

static HRESULT WINAPI rei_QueryInterface(IErrorInfo *iface, REFIID riid, void **ppv)
{
    struct restricted_error_info *impl = impl_from_rei_IErrorInfo(iface);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IErrorInfo) || IsEqualIID(riid, &IID_IAgileObject))
        *ppv = &impl->IErrorInfo_iface;
    else if (IsEqualIID(riid, &IID_IRestrictedErrorInfo))
        *ppv = &impl->IRestrictedErrorInfo_iface;
    else if (IsEqualIID(riid, &IID_ILanguageExceptionErrorInfo) || IsEqualIID(riid, &IID_ILanguageExceptionErrorInfo2))
        *ppv = &impl->ILanguageExceptionErrorInfo2_iface;
    else if (IsEqualIID(riid, &IID_IRestrictedErrorInfoContext))
        *ppv = &impl->IRestrictedErrorInfoContext_iface;
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*ppv);
    return S_OK;
}

static ULONG WINAPI rei_AddRef(IErrorInfo *iface)
{
    struct restricted_error_info *impl = impl_from_rei_IErrorInfo(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI rei_Release(IErrorInfo *iface)
{
    struct restricted_error_info *impl = impl_from_rei_IErrorInfo(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        free(impl->fallback_desc);
        free(impl->restricted_desc);
        free(impl->sid);
        if (impl->lang_ex)
            IUnknown_Release(impl->lang_ex);
        if (impl->prev_error)
            IRestrictedErrorInfo_Release(impl->prev_error);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI rei_GetGUID(IErrorInfo *iface, GUID *guid)
{
    if (!guid) return E_POINTER;
    *guid = GUID_NULL;
    return S_OK;
}

static HRESULT WINAPI rei_GetSource(IErrorInfo *iface, BSTR *source)
{
    if (!source) return E_POINTER;
    *source = NULL;
    return S_OK;
}

static HRESULT WINAPI rei_GetDescription(IErrorInfo *iface, BSTR *desc)
{
    struct restricted_error_info *impl = impl_from_rei_IErrorInfo(iface);
    const WCHAR *text;
    if (!desc) return E_POINTER;
    text = (impl->restricted_desc && impl->restricted_desc[0]) ? impl->restricted_desc : impl->fallback_desc;
    *desc = text ? SysAllocString(text) : NULL;
    return S_OK;
}

static HRESULT WINAPI rei_GetHelpFile(IErrorInfo *iface, BSTR *helpfile)
{
    if (!helpfile) return E_POINTER;
    *helpfile = NULL;
    return S_OK;
}

static HRESULT WINAPI rei_GetHelpContext(IErrorInfo *iface, DWORD *ctx)
{
    if (!ctx) return E_POINTER;
    *ctx = 0;
    return S_OK;
}

static const IErrorInfoVtbl rei_errorinfo_vtbl =
{
    rei_QueryInterface,
    rei_AddRef,
    rei_Release,
    rei_GetGUID,
    rei_GetSource,
    rei_GetDescription,
    rei_GetHelpFile,
    rei_GetHelpContext,
};

static HRESULT WINAPI rei_restricted_QueryInterface(IRestrictedErrorInfo *iface, REFIID riid, void **ppv)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfo(iface);
    return IErrorInfo_QueryInterface(&impl->IErrorInfo_iface, riid, ppv);
}

static ULONG WINAPI rei_restricted_AddRef(IRestrictedErrorInfo *iface)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfo(iface);
    return IErrorInfo_AddRef(&impl->IErrorInfo_iface);
}

static ULONG WINAPI rei_restricted_Release(IRestrictedErrorInfo *iface)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfo(iface);
    return IErrorInfo_Release(&impl->IErrorInfo_iface);
}

static HRESULT WINAPI rei_restricted_GetErrorDetails(IRestrictedErrorInfo *iface, BSTR *desc,
        HRESULT *error, BSTR *restricted_desc, BSTR *sid)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfo(iface);

    if (!desc || !error || !restricted_desc || !sid)
        return E_POINTER;

    *error = impl->error;
    *desc = SysAllocString(impl->fallback_desc ? impl->fallback_desc : L"");
    *restricted_desc = impl->restricted_desc ? SysAllocString(impl->restricted_desc) : SysAllocString(L"");
    *sid = impl->sid ? SysAllocString(impl->sid) : NULL;
    return S_OK;
}

static HRESULT WINAPI rei_restricted_GetReference(IRestrictedErrorInfo *iface, BSTR *reference)
{
    if (!reference)
        return E_POINTER;
    *reference = NULL;
    return S_OK;
}

static const IRestrictedErrorInfoVtbl rei_restricted_vtbl =
{
    rei_restricted_QueryInterface,
    rei_restricted_AddRef,
    rei_restricted_Release,
    rei_restricted_GetErrorDetails,
    rei_restricted_GetReference,
};

static HRESULT WINAPI rei_lang_QueryInterface(ILanguageExceptionErrorInfo2 *iface, REFIID riid, void **ppv)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    return IErrorInfo_QueryInterface(&impl->IErrorInfo_iface, riid, ppv);
}

static ULONG WINAPI rei_lang_AddRef(ILanguageExceptionErrorInfo2 *iface)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    return IErrorInfo_AddRef(&impl->IErrorInfo_iface);
}

static ULONG WINAPI rei_lang_Release(ILanguageExceptionErrorInfo2 *iface)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    return IErrorInfo_Release(&impl->IErrorInfo_iface);
}

static HRESULT WINAPI rei_lang_GetLanguageException(ILanguageExceptionErrorInfo2 *iface, IUnknown **lang_ex)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    IUnknown *ex;

    if (!lang_ex) return E_POINTER;
    ex = InterlockedCompareExchangePointer((void **)&impl->lang_ex, NULL, NULL);
    *lang_ex = ex;
    if (ex)
        IUnknown_AddRef(ex);
    return S_OK;
}

static HRESULT WINAPI rei_lang_GetPrevious(ILanguageExceptionErrorInfo2 *iface, ILanguageExceptionErrorInfo2 **previous)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    if (!previous) return E_POINTER;
    *previous = NULL;
    if (!impl->prev_error)
        return S_OK;
    return IRestrictedErrorInfo_QueryInterface(impl->prev_error, &IID_ILanguageExceptionErrorInfo2, (void **)previous);
}

static HRESULT WINAPI rei_lang_CapturePropagationContext(ILanguageExceptionErrorInfo2 *iface, IUnknown *lang_ex)
{
    struct restricted_error_info *impl = impl_from_ILanguageExceptionErrorInfo2(iface);
    if (lang_ex)
    {
        IUnknown_AddRef(lang_ex);
        if (InterlockedCompareExchangePointer((void **)&impl->lang_ex, lang_ex, NULL) != NULL)
            IUnknown_Release(lang_ex);
    }
    impl->stack_depth = RtlCaptureStackBackTrace(1, ARRAY_SIZE(impl->stack_frames), impl->stack_frames, NULL);
    return S_OK;
}

static HRESULT WINAPI rei_lang_GetPropagationContextHead(ILanguageExceptionErrorInfo2 *iface, ILanguageExceptionErrorInfo2 **head)
{
    ILanguageExceptionErrorInfo2 *cur = iface, *prev = NULL;
    unsigned int hops;
    HRESULT hr;

    if (!head) return E_POINTER;
    cur->lpVtbl->AddRef(cur);
    for (hops = 0; hops < 256; hops++)
    {
        prev = NULL;
        hr = cur->lpVtbl->GetPreviousLanguageExceptionErrorInfo(cur, &prev);
        if (FAILED(hr) || !prev)
            break;
        cur->lpVtbl->Release(cur);
        cur = prev;
    }
    *head = cur;
    return S_OK;
}

static const ILanguageExceptionErrorInfo2Vtbl rei_lang_vtbl =
{
    rei_lang_QueryInterface,
    rei_lang_AddRef,
    rei_lang_Release,
    rei_lang_GetLanguageException,
    rei_lang_GetPrevious,
    rei_lang_CapturePropagationContext,
    rei_lang_GetPropagationContextHead,
};

static HRESULT WINAPI rei_ctx_QueryInterface(IRestrictedErrorInfoContext *iface, REFIID riid, void **ppv)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfoContext(iface);
    return IErrorInfo_QueryInterface(&impl->IErrorInfo_iface, riid, ppv);
}

static ULONG WINAPI rei_ctx_AddRef(IRestrictedErrorInfoContext *iface)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfoContext(iface);
    return IErrorInfo_AddRef(&impl->IErrorInfo_iface);
}

static ULONG WINAPI rei_ctx_Release(IRestrictedErrorInfoContext *iface)
{
    struct restricted_error_info *impl = impl_from_IRestrictedErrorInfoContext(iface);
    return IErrorInfo_Release(&impl->IErrorInfo_iface);
}

static HRESULT WINAPI rei_ctx_GetContext(IRestrictedErrorInfoContext *iface, UINT64 *context)
{
    if (!context) return E_POINTER;
    *context = (UINT64)(ULONG_PTR)iface;
    return S_OK;
}

static const IRestrictedErrorInfoContextVtbl rei_ctx_vtbl =
{
    rei_ctx_QueryInterface,
    rei_ctx_AddRef,
    rei_ctx_Release,
    rei_ctx_GetContext,
};

static WCHAR *format_fallback_error_desc(HRESULT error)
{
    WCHAR *msg = NULL;
    DWORD len;

    len = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                         NULL, (DWORD)error, 0, (WCHAR *)&msg, 0, NULL);
    if (len && msg)
    {
        WCHAR *copy;
        while (len > 0 && (msg[len - 1] == '\r' || msg[len - 1] == '\n'))
            msg[--len] = 0;
        copy = wcsdup(msg);
        LocalFree(msg);
        return copy;
    }
    if (msg)
        LocalFree(msg);
    return wcsdup(L"");
}

static struct restricted_error_info *create_restricted_error_info(HRESULT error, const WCHAR *msg, size_t msg_len,
        IUnknown *lang_ex, IRestrictedErrorInfo *prev_error)
{
    struct restricted_error_info *impl = calloc(1, sizeof(*impl));
    if (!impl)
        return NULL;

    impl->IErrorInfo_iface.lpVtbl = &rei_errorinfo_vtbl;
    impl->IRestrictedErrorInfo_iface.lpVtbl = &rei_restricted_vtbl;
    impl->ILanguageExceptionErrorInfo2_iface.lpVtbl = &rei_lang_vtbl;
    impl->IRestrictedErrorInfoContext_iface.lpVtbl = &rei_ctx_vtbl;
    impl->ref = 1;
    impl->error = error;
    impl->fallback_desc = format_fallback_error_desc(error);

    if (msg && msg_len > 0)
    {
        if (msg_len > RO_ERROR_MAX_MESSAGE_LEN)
            msg_len = RO_ERROR_MAX_MESSAGE_LEN;
        impl->restricted_desc = malloc((msg_len + 1) * sizeof(WCHAR));
        if (impl->restricted_desc)
        {
            memcpy(impl->restricted_desc, msg, msg_len * sizeof(WCHAR));
            impl->restricted_desc[msg_len] = 0;
        }
    }

    if (lang_ex)
    {
        impl->lang_ex = lang_ex;
        IUnknown_AddRef(lang_ex);
    }
    if (prev_error)
    {
        impl->prev_error = prev_error;
        IRestrictedErrorInfo_AddRef(prev_error);
    }

    impl->stack_depth = RtlCaptureStackBackTrace(1, ARRAY_SIZE(impl->stack_frames), impl->stack_frames, NULL);
    return impl;
}

static BOOL originate_error_common(HRESULT error, const WCHAR *msg, size_t msg_len, IUnknown *lang_ex)
{
    UINT32 flags;
    BOOL reported = FALSE;

    if (SUCCEEDED(error))
        return FALSE;

    if (!msg)
        msg_len = 0;
    else if (msg_len > RO_ERROR_MAX_MESSAGE_LEN)
        msg_len = RO_ERROR_MAX_MESSAGE_LEN;

    flags = (UINT32)InterlockedCompareExchange(&error_reporting_flags, 0, 0);

    if ((flags & RO_ERROR_REPORTING_FORCEEXCEPTIONS) && !(flags & RO_ERROR_REPORTING_SUPPRESSEXCEPTIONS))
    {
        ULONG_PTR args[3] = { (ULONG_PTR)(DWORD)error, (ULONG_PTR)msg_len, (ULONG_PTR)msg };
        RaiseException(EXCEPTION_RO_ORIGINATEERROR, 0, ARRAY_SIZE(args), args);
        reported = TRUE;
    }

    if ((flags & RO_ERROR_REPORTING_USESETERRORINFO) && !(flags & RO_ERROR_REPORTING_SUPPRESSSETERRORINFO))
    {
        struct restricted_error_info *info = create_restricted_error_info(error, msg, msg_len, lang_ex, NULL);
        if (info)
        {
            com_set_error_info(&info->IErrorInfo_iface);
            IErrorInfo_Release(&info->IErrorInfo_iface);
            reported = TRUE;
        }
    }

    return reported;
}

static BOOL transform_error_common(HRESULT old_error, HRESULT new_error, const WCHAR *msg, size_t msg_len)
{
    UINT32 flags;

    if (old_error == new_error || (SUCCEEDED(old_error) && SUCCEEDED(new_error)))
        return FALSE;

    if (!msg)
        msg_len = 0;
    else if (msg_len > RO_ERROR_MAX_MESSAGE_LEN)
        msg_len = RO_ERROR_MAX_MESSAGE_LEN;

    flags = (UINT32)InterlockedCompareExchange(&error_reporting_flags, 0, 0);

    if (SUCCEEDED(new_error))
    {
        RoClearError();
        if ((flags & RO_ERROR_REPORTING_FORCEEXCEPTIONS) && !(flags & RO_ERROR_REPORTING_SUPPRESSEXCEPTIONS))
        {
            ULONG_PTR args[4] = { (ULONG_PTR)(DWORD)old_error, (ULONG_PTR)(DWORD)new_error,
                                  (ULONG_PTR)msg_len, (ULONG_PTR)msg };
            RaiseException(EXCEPTION_RO_TRANSFORMERROR, 0, ARRAY_SIZE(args), args);
        }
        return TRUE;
    }

    if ((flags & RO_ERROR_REPORTING_FORCEEXCEPTIONS) && !(flags & RO_ERROR_REPORTING_SUPPRESSEXCEPTIONS))
    {
        ULONG_PTR args[4] = { (ULONG_PTR)(DWORD)old_error, (ULONG_PTR)(DWORD)new_error,
                              (ULONG_PTR)msg_len, (ULONG_PTR)msg };
        RaiseException(EXCEPTION_RO_TRANSFORMERROR, 0, ARRAY_SIZE(args), args);
    }

    if ((flags & RO_ERROR_REPORTING_USESETERRORINFO) && !(flags & RO_ERROR_REPORTING_SUPPRESSSETERRORINFO))
    {
        IRestrictedErrorInfo *prev = NULL;
        struct restricted_error_info *info;

        if (GetRestrictedErrorInfo(&prev) == S_OK && prev)
        {
            BSTR d = NULL, rd = NULL, sid = NULL;
            HRESULT stored_hr = S_OK;
            if (FAILED(IRestrictedErrorInfo_GetErrorDetails(prev, &d, &stored_hr, &rd, &sid)) || stored_hr != old_error)
            {
                IRestrictedErrorInfo_Release(prev);
                prev = NULL;
            }
            SysFreeString(d);
            SysFreeString(rd);
            SysFreeString(sid);
        }

        info = create_restricted_error_info(new_error, msg, msg_len, NULL, prev);
        if (prev)
            IRestrictedErrorInfo_Release(prev);
        if (info)
        {
            com_set_error_info(&info->IErrorInfo_iface);
            IErrorInfo_Release(&info->IErrorInfo_iface);
        }
    }

    return TRUE;
}

/***********************************************************************
 *      GetRestrictedErrorInfo (combase.@)
 */
HRESULT WINAPI GetRestrictedErrorInfo(IRestrictedErrorInfo **info)
{
    IErrorInfo *ei = NULL;
    HRESULT hr;

    TRACE("(%p)\n", info);

    if (!info)
        return E_POINTER;
    *info = NULL;

    hr = com_get_error_info(&ei);
    if (hr != S_OK || !ei)
        return S_FALSE;

    hr = IErrorInfo_QueryInterface(ei, &IID_IRestrictedErrorInfo, (void **)info);
    IErrorInfo_Release(ei);
    return SUCCEEDED(hr) ? S_OK : S_FALSE;
}

/***********************************************************************
 *      SetRestrictedErrorInfo (combase.@)
 */
HRESULT WINAPI SetRestrictedErrorInfo(IRestrictedErrorInfo *info)
{
    IErrorInfo *ei = NULL;
    HRESULT hr;

    TRACE("(%p)\n", info);

    if (!info)
        return com_set_error_info(NULL);

    hr = IRestrictedErrorInfo_QueryInterface(info, &IID_IErrorInfo, (void **)&ei);
    if (FAILED(hr))
        return hr;

    hr = com_set_error_info(ei);
    IErrorInfo_Release(ei);
    return hr;
}

/***********************************************************************
 *      RoClearError (combase.@)
 */
void WINAPI RoClearError(void)
{
    TRACE("()\n");
    com_set_error_info(NULL);
}

/***********************************************************************
 *      RoOriginateLanguageException (combase.@)
 */
BOOL WINAPI RoOriginateLanguageException(HRESULT error, HSTRING message, IUnknown *language_exception)
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer(message, &len);
    TRACE("(%#lx, %s, %p)\n", error, debugstr_hstring(message), language_exception);
    return originate_error_common(error, buf, len, language_exception);
}

/***********************************************************************
 *      RoOriginateError (combase.@)
 */
BOOL WINAPI RoOriginateError(HRESULT error, HSTRING message)
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer(message, &len);
    TRACE("(%#lx, %s)\n", error, debugstr_hstring(message));
    return originate_error_common(error, buf, len, NULL);
}

/***********************************************************************
 *      RoOriginateErrorW (combase.@)
 */
BOOL WINAPI RoOriginateErrorW(HRESULT error, UINT max_len, const WCHAR *message)
{
    size_t len = 0;

    TRACE("(%#lx, %u, %p)\n", error, max_len, message);

    if (message)
    {
        size_t limit = (!max_len || max_len > RO_ERROR_MAX_MESSAGE_LEN) ? RO_ERROR_MAX_MESSAGE_LEN : max_len;
        len = wcsnlen(message, limit);
    }
    return originate_error_common(error, message, len, NULL);
}

/***********************************************************************
 *      RoTransformError (combase.@)
 */
BOOL WINAPI RoTransformError(HRESULT old_error, HRESULT new_error, HSTRING message)
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer(message, &len);
    TRACE("(%#lx, %#lx, %s)\n", old_error, new_error, debugstr_hstring(message));
    return transform_error_common(old_error, new_error, buf, len);
}

/***********************************************************************
 *      RoTransformErrorW (combase.@)
 */
BOOL WINAPI RoTransformErrorW(HRESULT old_error, HRESULT new_error, UINT max_len, const WCHAR *message)
{
    size_t len = 0;

    TRACE("(%#lx, %#lx, %u, %p)\n", old_error, new_error, max_len, message);

    if (message)
    {
        size_t limit = (!max_len || max_len > RO_ERROR_MAX_MESSAGE_LEN) ? RO_ERROR_MAX_MESSAGE_LEN : max_len;
        len = wcsnlen(message, limit);
    }
    return transform_error_common(old_error, new_error, message, len);
}

/***********************************************************************
 *      RoCaptureErrorContext (combase.@)
 */
HRESULT WINAPI RoCaptureErrorContext(HRESULT hr)
{
    IErrorInfo *ei = NULL;
    IRestrictedErrorInfo *rei = NULL;
    BOOL matched = FALSE;

    TRACE("(%#lx)\n", hr);

    if (com_get_error_info(&ei) == S_OK && ei)
    {
        if (SUCCEEDED(IErrorInfo_QueryInterface(ei, &IID_IRestrictedErrorInfo, (void **)&rei)))
        {
            BSTR d = NULL, rd = NULL, sid = NULL;
            HRESULT stored_hr = S_OK;
            if (SUCCEEDED(IRestrictedErrorInfo_GetErrorDetails(rei, &d, &stored_hr, &rd, &sid)) && stored_hr == hr)
            {
                ILanguageExceptionErrorInfo2 *lang2 = NULL;
                matched = TRUE;
                if (SUCCEEDED(IRestrictedErrorInfo_QueryInterface(rei, &IID_ILanguageExceptionErrorInfo2, (void **)&lang2)))
                {
                    lang2->lpVtbl->CapturePropagationContext(lang2, NULL);
                    lang2->lpVtbl->Release(lang2);
                }
            }
            SysFreeString(d);
            SysFreeString(rd);
            SysFreeString(sid);
            IRestrictedErrorInfo_Release(rei);
        }

        if (matched)
            com_set_error_info(ei);
        IErrorInfo_Release(ei);
    }

    if (!matched)
        RoOriginateError(hr, NULL);

    return S_OK;
}

/***********************************************************************
 *      RoGetMatchingRestrictedErrorInfo (combase.@)
 */
HRESULT WINAPI RoGetMatchingRestrictedErrorInfo(HRESULT hr_in, IRestrictedErrorInfo **out)
{
    IRestrictedErrorInfo *info = NULL;

    TRACE("(%#lx, %p)\n", hr_in, out);

    if (!out)
        return E_POINTER;
    *out = NULL;

    if (GetRestrictedErrorInfo(&info) == S_OK && info)
    {
        BSTR d = NULL, rd = NULL, sid = NULL;
        HRESULT stored_hr = S_OK;
        HRESULT hr = IRestrictedErrorInfo_GetErrorDetails(info, &d, &stored_hr, &rd, &sid);
        SysFreeString(d);
        SysFreeString(rd);
        SysFreeString(sid);
        if (FAILED(hr) || stored_hr != hr_in)
        {
            IRestrictedErrorInfo_Release(info);
            info = NULL;
        }
    }

    if (!info)
    {
        RoOriginateError(hr_in, NULL);
        GetRestrictedErrorInfo(&info);
    }

    if (!info)
        return E_UNEXPECTED;

    *out = info;
    return S_OK;
}

/***********************************************************************
 *      RoReportUnhandledError (combase.@)
 */
HRESULT WINAPI RoReportUnhandledError(IRestrictedErrorInfo *info)
{
    TRACE("(%p)\n", info);
    return S_OK;
}

/***********************************************************************
 *      RoReportFailedDelegate (combase.@)
 */
HRESULT WINAPI RoReportFailedDelegate(IUnknown *delegate, IRestrictedErrorInfo *info)
{
    TRACE("(%p, %p)\n", delegate, info);
    if (!delegate || !info)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      RoResolveRestrictedErrorInfoReference (combase.@)
 */
HRESULT WINAPI RoResolveRestrictedErrorInfoReference(const WCHAR *reference, IRestrictedErrorInfo **info)
{
    FIXME("(%s, %p): stub\n", debugstr_w(reference), info);
    if (!reference || !info)
        return E_INVALIDARG;
    *info = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      IsErrorPropagationEnabled (combase.@)
 */
BOOL WINAPI IsErrorPropagationEnabled(void)
{
    return TRUE;
}

/***********************************************************************
 *      RoSetErrorReportingFlags (combase.@)
 */
HRESULT WINAPI RoSetErrorReportingFlags(UINT32 flags)
{
    TRACE("(%#x)\n", flags);

    if (flags & ~RO_ERROR_REPORTING_VALID_MASK)
        return E_INVALIDARG;

    InterlockedExchange(&error_reporting_flags, (LONG)flags);
    return S_OK;
}

/***********************************************************************
 *      RoGetErrorReportingFlags (combase.@)
 */
HRESULT WINAPI RoGetErrorReportingFlags(UINT32 *flags)
{
    TRACE("(%p)\n", flags);

    if (!flags)
        return E_POINTER;

    *flags = (UINT32)InterlockedCompareExchange(&error_reporting_flags, 0, 0);
    return S_OK;
}

/***********************************************************************
 *      RoFailFastWithErrorContextInternal2 (combase.@)
 */
void WINAPI RoFailFastWithErrorContextInternal2(HRESULT error, ULONG exception_count, void *information)
{
    EXCEPTION_RECORD rec;

    TRACE("(%#lx, %lu, %p)\n", error, exception_count, information);

    memset(&rec, 0, sizeof(rec));
    rec.ExceptionCode = (DWORD)error;
    rec.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
    RaiseFailFastException(&rec, NULL, 0);
}

/***********************************************************************
 *      RoFailFastWithErrorContext (combase.@)
 */
void WINAPI RoFailFastWithErrorContext(HRESULT hr)
{
    IRestrictedErrorInfo *info = NULL;
    EXCEPTION_RECORD rec;

    TRACE("(%#lx)\n", hr);

    if (SUCCEEDED(RoGetMatchingRestrictedErrorInfo(hr, &info)) && info)
        IRestrictedErrorInfo_Release(info);

    memset(&rec, 0, sizeof(rec));
    rec.ExceptionCode = (DWORD)hr;
    rec.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
    RaiseFailFastException(&rec, NULL, 0);
}

/***********************************************************************
 *      CleanupTlsOleState (combase.@)
 */
void WINAPI CleanupTlsOleState(void *unknown)
{
    FIXME("(%p): stub\n", unknown);
}

/***********************************************************************
 *      Windows.Foundation.Diagnostics.AsyncCausalityTracer
 */
struct causality_status_handler
{
    struct list entry;
    INT64 token;
    IEventHandler_TracingStatusChangedEventArgs *handler;
};

struct async_causality_tracer_statics
{
    IActivationFactory IActivationFactory_iface;
    IAsyncCausalityTracerStatics IAsyncCausalityTracerStatics_iface;
    IUnknown *ftm;
    SRWLOCK lock;
    struct list handlers;
    BOOL handlers_init;
    INT64 next_token;
};

static struct async_causality_tracer_statics async_causality_tracer_statics;

static inline struct async_causality_tracer_statics *impl_from_causality_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct async_causality_tracer_statics, IActivationFactory_iface);
}

static inline struct async_causality_tracer_statics *impl_from_IAsyncCausalityTracerStatics(IAsyncCausalityTracerStatics *iface)
{
    return CONTAINING_RECORD(iface, struct async_causality_tracer_statics, IAsyncCausalityTracerStatics_iface);
}

static HRESULT WINAPI causality_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct async_causality_tracer_statics *impl = impl_from_causality_factory(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IAsyncCausalityTracerStatics))
    {
        *out = &impl->IAsyncCausalityTracerStatics_iface;
        IAsyncCausalityTracerStatics_AddRef(&impl->IAsyncCausalityTracerStatics_iface);
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IMarshal))
    {
        IUnknown *ftm = ReadPointerAcquire((void *volatile *)&impl->ftm);
        if (!ftm)
        {
            HRESULT hr = CoCreateFreeThreadedMarshaler((IUnknown *)iface, &ftm);
            if (FAILED(hr)) return hr;
            if (InterlockedCompareExchangePointer((void *volatile *)&impl->ftm, ftm, NULL))
            {
                IUnknown_Release(ftm);
                ftm = ReadPointerAcquire((void *volatile *)&impl->ftm);
            }
        }
        return IUnknown_QueryInterface(ftm, iid, out);
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI causality_factory_AddRef(IActivationFactory *iface)
{
    return 2;
}

static ULONG WINAPI causality_factory_Release(IActivationFactory *iface)
{
    return 1;
}

static HRESULT WINAPI causality_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(2 * sizeof(*out));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IActivationFactory;
    out[1] = IID_IAsyncCausalityTracerStatics;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI causality_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Diagnostics.AsyncCausalityTracer";
    if (!class_name) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI causality_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI causality_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    TRACE("(%p, %p)\n", iface, instance);
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl causality_factory_vtbl =
{
    causality_factory_QueryInterface,
    causality_factory_AddRef,
    causality_factory_Release,
    causality_factory_GetIids,
    causality_factory_GetRuntimeClassName,
    causality_factory_GetTrustLevel,
    causality_factory_ActivateInstance,
};

static HRESULT WINAPI causality_statics_QueryInterface(IAsyncCausalityTracerStatics *iface, REFIID iid, void **out)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    return causality_factory_QueryInterface(&impl->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI causality_statics_AddRef(IAsyncCausalityTracerStatics *iface)
{
    return 2;
}

static ULONG WINAPI causality_statics_Release(IAsyncCausalityTracerStatics *iface)
{
    return 1;
}

static HRESULT WINAPI causality_statics_GetIids(IAsyncCausalityTracerStatics *iface, ULONG *iid_count, IID **iids)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    return causality_factory_GetIids(&impl->IActivationFactory_iface, iid_count, iids);
}

static HRESULT WINAPI causality_statics_GetRuntimeClassName(IAsyncCausalityTracerStatics *iface, HSTRING *class_name)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    return causality_factory_GetRuntimeClassName(&impl->IActivationFactory_iface, class_name);
}

static HRESULT WINAPI causality_statics_GetTrustLevel(IAsyncCausalityTracerStatics *iface, TrustLevel *trust_level)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    return causality_factory_GetTrustLevel(&impl->IActivationFactory_iface, trust_level);
}

static BOOL causality_valid_trace_level(CausalityTraceLevel level)
{
    return level == CausalityTraceLevel_Required ||
           level == CausalityTraceLevel_Important ||
           level == CausalityTraceLevel_Verbose;
}

static BOOL causality_valid_source(CausalitySource source)
{
    return source == CausalitySource_Application ||
           source == CausalitySource_Library ||
           source == CausalitySource_System;
}

static HRESULT WINAPI causality_statics_TraceOperationCreation(
    IAsyncCausalityTracerStatics *iface,
    CausalityTraceLevel trace_level,
    CausalitySource source,
    GUID platform_id,
    UINT64 operation_id,
    HSTRING operation_name,
    UINT64 related_context)
{
    TRACE("(%p, %d, %d, %s, %I64u, %s, %I64u)\n", iface, trace_level, source,
          debugstr_guid(&platform_id), operation_id, debugstr_hstring(operation_name), related_context);

    if (!causality_valid_trace_level(trace_level) || !causality_valid_source(source))
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI causality_statics_TraceOperationCompletion(
    IAsyncCausalityTracerStatics *iface,
    CausalityTraceLevel trace_level,
    CausalitySource source,
    GUID platform_id,
    UINT64 operation_id,
    AsyncStatus status)
{
    TRACE("(%p, %d, %d, %s, %I64u, %d)\n", iface, trace_level, source,
          debugstr_guid(&platform_id), operation_id, status);

    if (!causality_valid_trace_level(trace_level) || !causality_valid_source(source))
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI causality_statics_TraceOperationRelation(
    IAsyncCausalityTracerStatics *iface,
    CausalityTraceLevel trace_level,
    CausalitySource source,
    GUID platform_id,
    UINT64 operation_id,
    CausalityRelation relation)
{
    TRACE("(%p, %d, %d, %s, %I64u, %d)\n", iface, trace_level, source,
          debugstr_guid(&platform_id), operation_id, relation);

    if (!causality_valid_trace_level(trace_level) || !causality_valid_source(source))
        return E_INVALIDARG;
    if (relation < CausalityRelation_AssignDelegate || relation > CausalityRelation_Error)
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI causality_statics_TraceSynchronousWorkStart(
    IAsyncCausalityTracerStatics *iface,
    CausalityTraceLevel trace_level,
    CausalitySource source,
    GUID platform_id,
    UINT64 operation_id,
    CausalitySynchronousWork work)
{
    TRACE("(%p, %d, %d, %s, %I64u, %d)\n", iface, trace_level, source,
          debugstr_guid(&platform_id), operation_id, work);

    if (!causality_valid_trace_level(trace_level) || !causality_valid_source(source))
        return E_INVALIDARG;
    if (work < CausalitySynchronousWork_CompletionNotification || work > CausalitySynchronousWork_Execution)
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI causality_statics_TraceSynchronousWorkCompletion(
    IAsyncCausalityTracerStatics *iface,
    CausalityTraceLevel trace_level,
    CausalitySource source,
    CausalitySynchronousWork work)
{
    TRACE("(%p, %d, %d, %d)\n", iface, trace_level, source, work);

    if (!causality_valid_trace_level(trace_level) || !causality_valid_source(source))
        return E_INVALIDARG;
    if (work < CausalitySynchronousWork_CompletionNotification || work > CausalitySynchronousWork_Execution)
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI causality_statics_add_TracingStatusChanged(
    IAsyncCausalityTracerStatics *iface,
    IEventHandler_TracingStatusChangedEventArgs *handler,
    EventRegistrationToken *cookie)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    struct causality_status_handler *entry;

    TRACE("(%p, %p, %p)\n", iface, handler, cookie);

    if (!cookie) return E_POINTER;
    cookie->value = 0;
    if (!handler) return E_INVALIDARG;

    entry = calloc(1, sizeof(*entry));
    if (!entry) return E_OUTOFMEMORY;

    IEventHandler_TracingStatusChangedEventArgs_AddRef(handler);
    entry->handler = handler;

    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->handlers_init)
    {
        list_init(&impl->handlers);
        impl->handlers_init = TRUE;
    }
    entry->token = ++impl->next_token;
    list_add_tail(&impl->handlers, &entry->entry);
    ReleaseSRWLockExclusive(&impl->lock);

    cookie->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI causality_statics_remove_TracingStatusChanged(
    IAsyncCausalityTracerStatics *iface,
    EventRegistrationToken cookie)
{
    struct async_causality_tracer_statics *impl = impl_from_IAsyncCausalityTracerStatics(iface);
    struct causality_status_handler *entry, *found = NULL;

    TRACE("(%p, %I64d)\n", iface, cookie.value);

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handlers_init)
    {
        LIST_FOR_EACH_ENTRY(entry, &impl->handlers, struct causality_status_handler, entry)
        {
            if (entry->token == cookie.value)
            {
                list_remove(&entry->entry);
                found = entry;
                break;
            }
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (found)
    {
        IEventHandler_TracingStatusChangedEventArgs_Release(found->handler);
        free(found);
    }
    return S_OK;
}

static const IAsyncCausalityTracerStaticsVtbl causality_statics_vtbl =
{
    causality_statics_QueryInterface,
    causality_statics_AddRef,
    causality_statics_Release,
    causality_statics_GetIids,
    causality_statics_GetRuntimeClassName,
    causality_statics_GetTrustLevel,
    causality_statics_TraceOperationCreation,
    causality_statics_TraceOperationCompletion,
    causality_statics_TraceOperationRelation,
    causality_statics_TraceSynchronousWorkStart,
    causality_statics_TraceSynchronousWorkCompletion,
    causality_statics_add_TracingStatusChanged,
    causality_statics_remove_TracingStatusChanged,
};

static struct async_causality_tracer_statics async_causality_tracer_statics =
{
    { &causality_factory_vtbl },
    { &causality_statics_vtbl },
    NULL,
    SRWLOCK_INIT,
};

/***********************************************************************
 *      DllGetActivationFactory (combase.@)
 */
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), factory);

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer(classid, NULL);
    if (!wcscmp(name, RuntimeClass_Windows_Foundation_Diagnostics_AsyncCausalityTracer))
    {
        *factory = &async_causality_tracer_statics.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }

    FIXME("(%s, %p): unknown class\n", debugstr_hstring(classid), factory);
    return REGDB_E_CLASSNOTREG;
}

/* =========================================================================
 * Built-in Proxy/Stub Factory for IInspectable and IActivationFactory
 * ========================================================================= */

const CLSID CLSID_WinRTPSFactoryBuffer =
    { 0x00000349, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

const CLSID CLSID_UniversalMarshaler =
    { 0x00000355, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

BOOL winrt_is_builtin_ps_iid(REFIID riid)
{
    return IsEqualIID(riid, &IID_IInspectable) || IsEqualIID(riid, &IID_IActivationFactory);
}

#define UNI_MAX_METHODS     64
#define UNI_MAX_PARAMS      10
#define CLRHOST_MAX_METHODS 128
#define CLRHOST_MAX_PARAMS  24

enum winrt_param_kind
{
    WPT_SCALAR = 0,     /* POD primitive or struct: size bytes */
    WPT_HSTRING = 1,
    WPT_IFACE = 2,
};

struct winrt_param_desc
{
    enum winrt_param_kind kind;
    BOOL is_out;
    BOOL is_array;
    UINT32 size;
    UINT32 elem_size;
    IID iid;
};

struct winrt_method_meta
{
    char name[64];
    UINT32 param_count;
    UINT32 i386_stack_bytes;
    struct winrt_param_desc params[CLRHOST_MAX_PARAMS];
};

struct winrt_iface_meta
{
    IID iid;
    char name[128];
    BOOL is_delegate;
    BOOL is_async_op;
    UINT32 method_count;
    struct winrt_method_meta *methods;
    void **clrhost_vtbl;
};

struct winrt_stub;
#ifdef __x86_64__
static const struct winrt_iface_meta *winrt_universal_find_iid(REFIID riid);
#endif
static HRESULT uni_stub_invoke(struct winrt_stub *impl, IUnknown *srv, RPCOLEMESSAGE *msg, IRpcChannelBuffer *chan);

struct winrt_proxy;

struct winrt_proxy_weak
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    struct winrt_proxy *proxy;
};

struct winrt_proxy
{
    IRpcProxyBuffer IRpcProxyBuffer_iface;
    IActivationFactory IActivationFactory_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    IID iid;
    const struct winrt_iface_meta *meta;
    IUnknown *outer;
    IRpcChannelBuffer *channel;
    struct winrt_proxy_weak *weak;
    SRWLOCK lock;
};

static inline struct winrt_proxy *winrt_proxy_from_IRpcProxyBuffer(IRpcProxyBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct winrt_proxy, IRpcProxyBuffer_iface);
}

static inline struct winrt_proxy *winrt_proxy_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct winrt_proxy, IActivationFactory_iface);
}

static inline struct winrt_proxy *winrt_proxy_from_IWeakReferenceSource(IWeakReferenceSource *iface)
{
    return CONTAINING_RECORD(iface, struct winrt_proxy, IWeakReferenceSource_iface);
}

static HRESULT WINAPI winrt_proxy_weak_QueryInterface(IWeakReference *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IWeakReference))
    {
        *out = iface;
        IWeakReference_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI winrt_proxy_weak_AddRef(IWeakReference *iface)
{
    struct winrt_proxy_weak *impl = CONTAINING_RECORD(iface, struct winrt_proxy_weak, IWeakReference_iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI winrt_proxy_weak_Release(IWeakReference *iface)
{
    struct winrt_proxy_weak *impl = CONTAINING_RECORD(iface, struct winrt_proxy_weak, IWeakReference_iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) free(impl);
    return ref;
}

static HRESULT WINAPI winrt_proxy_QueryInterface(IActivationFactory *iface, REFIID riid, void **out);
static ULONG WINAPI winrt_proxy_AddRef(IActivationFactory *iface);
static ULONG WINAPI winrt_proxy_Release(IActivationFactory *iface);

static HRESULT WINAPI winrt_proxy_weak_Resolve(IWeakReference *iface, REFIID riid, IInspectable **out)
{
    struct winrt_proxy_weak *impl = CONTAINING_RECORD(iface, struct winrt_proxy_weak, IWeakReference_iface);
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared(&impl->lock);
    if (impl->proxy && impl->proxy->channel)
        hr = winrt_proxy_QueryInterface(&impl->proxy->IActivationFactory_iface, riid, (void **)out);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IWeakReferenceVtbl winrt_proxy_weak_vtbl =
{
    winrt_proxy_weak_QueryInterface,
    winrt_proxy_weak_AddRef,
    winrt_proxy_weak_Release,
    winrt_proxy_weak_Resolve,
};

static HRESULT WINAPI winrt_proxy_wrs_QueryInterface(IWeakReferenceSource *iface, REFIID riid, void **out)
{
    struct winrt_proxy *impl = winrt_proxy_from_IWeakReferenceSource(iface);
    return winrt_proxy_QueryInterface(&impl->IActivationFactory_iface, riid, out);
}

static ULONG WINAPI winrt_proxy_wrs_AddRef(IWeakReferenceSource *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IWeakReferenceSource(iface);
    return winrt_proxy_AddRef(&impl->IActivationFactory_iface);
}

static ULONG WINAPI winrt_proxy_wrs_Release(IWeakReferenceSource *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IWeakReferenceSource(iface);
    return winrt_proxy_Release(&impl->IActivationFactory_iface);
}

static HRESULT WINAPI winrt_proxy_wrs_GetWeakReference(IWeakReferenceSource *iface, IWeakReference **out)
{
    struct winrt_proxy *impl = winrt_proxy_from_IWeakReferenceSource(iface);
    struct winrt_proxy_weak *w;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->weak)
    {
        if (!(w = calloc(1, sizeof(*w))))
        {
            ReleaseSRWLockExclusive(&impl->lock);
            return E_OUTOFMEMORY;
        }
        w->IWeakReference_iface.lpVtbl = &winrt_proxy_weak_vtbl;
        w->ref = 1;
        InitializeSRWLock(&w->lock);
        w->proxy = impl->channel ? impl : NULL;
        impl->weak = w;
    }
    w = impl->weak;
    IWeakReference_AddRef(&w->IWeakReference_iface);
    ReleaseSRWLockExclusive(&impl->lock);

    *out = &w->IWeakReference_iface;
    return S_OK;
}

static const IWeakReferenceSourceVtbl winrt_proxy_wrs_vtbl =
{
    winrt_proxy_wrs_QueryInterface,
    winrt_proxy_wrs_AddRef,
    winrt_proxy_wrs_Release,
    winrt_proxy_wrs_GetWeakReference,
};

static void winrt_proxy_invalidate_weak(struct winrt_proxy *impl)
{
    struct winrt_proxy_weak *w;

    AcquireSRWLockShared(&impl->lock);
    w = impl->weak;
    if (w) IWeakReference_AddRef(&w->IWeakReference_iface);
    ReleaseSRWLockShared(&impl->lock);

    if (w)
    {
        AcquireSRWLockExclusive(&w->lock);
        w->proxy = NULL;
        ReleaseSRWLockExclusive(&w->lock);
        IWeakReference_Release(&w->IWeakReference_iface);
    }
}

static HRESULT WINAPI winrt_proxy_buf_QueryInterface(IRpcProxyBuffer *iface, REFIID riid, void **out)
{
    struct winrt_proxy *impl = winrt_proxy_from_IRpcProxyBuffer(iface);

    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IRpcProxyBuffer))
    {
        *out = &impl->IRpcProxyBuffer_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualIID(riid, &impl->iid) || IsEqualIID(riid, &IID_IInspectable))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualIID(riid, &IID_IWeakReferenceSource))
    {
        *out = &impl->IWeakReferenceSource_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI winrt_proxy_buf_AddRef(IRpcProxyBuffer *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IRpcProxyBuffer(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI winrt_proxy_buf_Release(IRpcProxyBuffer *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IRpcProxyBuffer(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        winrt_proxy_invalidate_weak(impl);
        if (impl->weak)
        {
            IWeakReference_Release(&impl->weak->IWeakReference_iface);
            impl->weak = NULL;
        }
        if (impl->channel)
        {
            IRpcChannelBuffer_Release(impl->channel);
            impl->channel = NULL;
        }
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI winrt_proxy_buf_Connect(IRpcProxyBuffer *iface, IRpcChannelBuffer *channel)
{
    struct winrt_proxy *impl = winrt_proxy_from_IRpcProxyBuffer(iface);
    IRpcChannelBuffer *old;

    if (!channel) return E_INVALIDARG;
    IRpcChannelBuffer_AddRef(channel);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->channel;
    impl->channel = channel;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IRpcChannelBuffer_Release(old);
    return S_OK;
}

static void WINAPI winrt_proxy_buf_Disconnect(IRpcProxyBuffer *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IRpcProxyBuffer(iface);
    IRpcChannelBuffer *old;

    winrt_proxy_invalidate_weak(impl);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->channel;
    impl->channel = NULL;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IRpcChannelBuffer_Release(old);
}

static const IRpcProxyBufferVtbl winrt_proxy_buf_vtbl =
{
    winrt_proxy_buf_QueryInterface,
    winrt_proxy_buf_AddRef,
    winrt_proxy_buf_Release,
    winrt_proxy_buf_Connect,
    winrt_proxy_buf_Disconnect,
};

static HRESULT winrt_proxy_get_channel(struct winrt_proxy *impl, IRpcChannelBuffer **chan_out)
{
    IRpcChannelBuffer *chan;

    AcquireSRWLockShared(&impl->lock);
    chan = impl->channel;
    if (chan) IRpcChannelBuffer_AddRef(chan);
    ReleaseSRWLockShared(&impl->lock);

    if (!chan) return CO_E_OBJNOTCONNECTED;
    *chan_out = chan;
    return S_OK;
}

static HRESULT WINAPI winrt_proxy_QueryInterface(IActivationFactory *iface, REFIID riid, void **out)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);
    HRESULT hr;

    if (IsEqualIID(riid, &IID_IWeakReferenceSource))
    {
        if (!out) return E_POINTER;
        *out = &impl->IWeakReferenceSource_iface;
        winrt_proxy_AddRef(iface);
        return S_OK;
    }

    if (impl->outer)
        hr = IUnknown_QueryInterface(impl->outer, riid, out);
    else
        hr = winrt_proxy_buf_QueryInterface(&impl->IRpcProxyBuffer_iface, riid, out);
    if (FAILED(hr))
        TRACE("proxy %p (iid %s) QI(%s) failed: %#lx.\n", iface, debugstr_guid(&impl->iid), debugstr_guid(riid), hr);
    return hr;
}

static ULONG WINAPI winrt_proxy_AddRef(IActivationFactory *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);

    if (impl->outer)
        return IUnknown_AddRef(impl->outer);
    return winrt_proxy_buf_AddRef(&impl->IRpcProxyBuffer_iface);
}

static ULONG WINAPI winrt_proxy_Release(IActivationFactory *iface)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);

    if (impl->outer)
        return IUnknown_Release(impl->outer);
    return winrt_proxy_buf_Release(&impl->IRpcProxyBuffer_iface);
}

static HRESULT WINAPI winrt_proxy_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);
    IRpcChannelBuffer *chan;
    RPCOLEMESSAGE msg;
    ULONG status = 0;
    HRESULT hr;

    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;

    if (FAILED(hr = winrt_proxy_get_channel(impl, &chan))) return hr;

    memset(&msg, 0, sizeof(msg));
    msg.dataRepresentation = NDR_LOCAL_DATA_REPRESENTATION;
    msg.iMethod = 3;
    msg.cbBuffer = 0;

    hr = IRpcChannelBuffer_GetBuffer(chan, &msg, &impl->iid);
    if (SUCCEEDED(hr))
    {
        hr = IRpcChannelBuffer_SendReceive(chan, &msg, &status);
        if (SUCCEEDED(hr))
        {
            if (msg.cbBuffer < sizeof(HRESULT) + sizeof(ULONG))
                hr = RPC_E_INVALID_HEADER;
            else
            {
                const BYTE *p = msg.Buffer;
                HRESULT remote_hr;
                ULONG count;

                memcpy(&remote_hr, p, sizeof(HRESULT));
                p += sizeof(HRESULT);
                memcpy(&count, p, sizeof(ULONG));
                p += sizeof(ULONG);

                if (FAILED(remote_hr))
                    hr = remote_hr;
                else if ((SIZE_T)count > (msg.cbBuffer - sizeof(HRESULT) - sizeof(ULONG)) / sizeof(IID))
                    hr = RPC_E_INVALID_HEADER;
                else
                {
                    IID *arr = NULL;
                    if (count)
                    {
                        arr = CoTaskMemAlloc((SIZE_T)count * sizeof(IID));
                        if (!arr)
                            hr = E_OUTOFMEMORY;
                        else
                            memcpy(arr, p, (SIZE_T)count * sizeof(IID));
                    }
                    if (SUCCEEDED(hr))
                    {
                        *iid_count = count;
                        *iids = arr;
                        hr = remote_hr;
                    }
                }
            }
        }
        IRpcChannelBuffer_FreeBuffer(chan, &msg);
    }
    IRpcChannelBuffer_Release(chan);
    return hr;
}

static HRESULT WINAPI winrt_proxy_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);
    IRpcChannelBuffer *chan;
    RPCOLEMESSAGE msg;
    ULONG status = 0;
    HRESULT hr;

    if (!class_name) return E_POINTER;
    *class_name = NULL;

    if (FAILED(hr = winrt_proxy_get_channel(impl, &chan))) return hr;

    memset(&msg, 0, sizeof(msg));
    msg.dataRepresentation = NDR_LOCAL_DATA_REPRESENTATION;
    msg.iMethod = 4;
    msg.cbBuffer = 0;

    hr = IRpcChannelBuffer_GetBuffer(chan, &msg, &impl->iid);
    if (SUCCEEDED(hr))
    {
        hr = IRpcChannelBuffer_SendReceive(chan, &msg, &status);
        if (SUCCEEDED(hr))
        {
            if (msg.cbBuffer < sizeof(HRESULT) + 2 * sizeof(ULONG))
                hr = RPC_E_INVALID_HEADER;
            else
            {
                const BYTE *p = msg.Buffer;
                HRESULT remote_hr;
                ULONG has_str, len;

                memcpy(&remote_hr, p, sizeof(HRESULT));
                p += sizeof(HRESULT);
                memcpy(&has_str, p, sizeof(ULONG));
                p += sizeof(ULONG);
                memcpy(&len, p, sizeof(ULONG));
                p += sizeof(ULONG);

                if (FAILED(remote_hr))
                    hr = remote_hr;
                else if (has_str)
                {
                    if ((SIZE_T)len > (msg.cbBuffer - sizeof(HRESULT) - 2 * sizeof(ULONG)) / sizeof(WCHAR))
                        hr = RPC_E_INVALID_HEADER;
                    else
                        hr = WindowsCreateString((const WCHAR *)p, len, class_name);
                }
                else
                    hr = remote_hr;
            }
        }
        IRpcChannelBuffer_FreeBuffer(chan, &msg);
    }
    IRpcChannelBuffer_Release(chan);
    return hr;
}

static HRESULT WINAPI winrt_proxy_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);
    IRpcChannelBuffer *chan;
    RPCOLEMESSAGE msg;
    ULONG status = 0;
    HRESULT hr;

    if (!trust_level) return E_POINTER;

    if (FAILED(hr = winrt_proxy_get_channel(impl, &chan))) return hr;

    memset(&msg, 0, sizeof(msg));
    msg.dataRepresentation = NDR_LOCAL_DATA_REPRESENTATION;
    msg.iMethod = 5;
    msg.cbBuffer = 0;

    hr = IRpcChannelBuffer_GetBuffer(chan, &msg, &impl->iid);
    if (SUCCEEDED(hr))
    {
        hr = IRpcChannelBuffer_SendReceive(chan, &msg, &status);
        if (SUCCEEDED(hr))
        {
            if (msg.cbBuffer < sizeof(HRESULT) + sizeof(ULONG))
                hr = RPC_E_INVALID_HEADER;
            else
            {
                const BYTE *p = msg.Buffer;
                HRESULT remote_hr;
                ULONG level;

                memcpy(&remote_hr, p, sizeof(HRESULT));
                p += sizeof(HRESULT);
                memcpy(&level, p, sizeof(ULONG));
                if (SUCCEEDED(remote_hr))
                    *trust_level = (TrustLevel)level;
                hr = remote_hr;
            }
        }
        IRpcChannelBuffer_FreeBuffer(chan, &msg);
    }
    IRpcChannelBuffer_Release(chan);
    return hr;
}

static HRESULT WINAPI winrt_proxy_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory(iface);
    IRpcChannelBuffer *chan;
    RPCOLEMESSAGE msg;
    ULONG status = 0;
    HRESULT hr;

    if (!instance) return E_POINTER;
    *instance = NULL;

    if (FAILED(hr = winrt_proxy_get_channel(impl, &chan))) return hr;

    memset(&msg, 0, sizeof(msg));
    msg.dataRepresentation = NDR_LOCAL_DATA_REPRESENTATION;
    msg.iMethod = 6;
    msg.cbBuffer = 0;

    hr = IRpcChannelBuffer_GetBuffer(chan, &msg, &impl->iid);
    if (SUCCEEDED(hr))
    {
        hr = IRpcChannelBuffer_SendReceive(chan, &msg, &status);
        if (SUCCEEDED(hr))
        {
            if (msg.cbBuffer < sizeof(HRESULT) + sizeof(ULONG))
                hr = RPC_E_INVALID_HEADER;
            else
            {
                const BYTE *p = msg.Buffer;
                HRESULT remote_hr;
                ULONG obj_len;

                memcpy(&remote_hr, p, sizeof(HRESULT));
                p += sizeof(HRESULT);
                memcpy(&obj_len, p, sizeof(ULONG));
                p += sizeof(ULONG);

                if (FAILED(remote_hr))
                    hr = remote_hr;
                else if (obj_len > msg.cbBuffer - sizeof(HRESULT) - sizeof(ULONG))
                    hr = RPC_E_INVALID_HEADER;
                else if (obj_len > 0)
                {
                    IStream *stm = NULL;
                    hr = CreateStreamOnHGlobal(NULL, TRUE, &stm);
                    if (SUCCEEDED(hr))
                    {
                        LARGE_INTEGER zero;
                        zero.QuadPart = 0;
                        hr = IStream_Write(stm, p, obj_len, NULL);
                        if (SUCCEEDED(hr))
                            hr = IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
                        if (SUCCEEDED(hr))
                            hr = CoUnmarshalInterface(stm, &IID_IInspectable, (void **)instance);
                        IStream_Release(stm);
                    }
                }
                else
                    hr = remote_hr;
            }
        }
        IRpcChannelBuffer_FreeBuffer(chan, &msg);
    }
    IRpcChannelBuffer_Release(chan);
    return hr;
}

static const IActivationFactoryVtbl winrt_proxy_af_vtbl =
{
    winrt_proxy_QueryInterface,
    winrt_proxy_AddRef,
    winrt_proxy_Release,
    winrt_proxy_GetIids,
    winrt_proxy_GetRuntimeClassName,
    winrt_proxy_GetTrustLevel,
    winrt_proxy_ActivateInstance,
};

struct winrt_stub
{
    IRpcStubBuffer IRpcStubBuffer_iface;
    LONG ref;
    IID iid;
    const struct winrt_iface_meta *meta;
    IUnknown *server;
    SRWLOCK lock;
};

static inline struct winrt_stub *winrt_stub_from_IRpcStubBuffer(IRpcStubBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct winrt_stub, IRpcStubBuffer_iface);
}

static HRESULT WINAPI winrt_stub_QueryInterface(IRpcStubBuffer *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IRpcStubBuffer))
    {
        *out = iface;
        IRpcStubBuffer_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI winrt_stub_AddRef(IRpcStubBuffer *iface)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI winrt_stub_Release(IRpcStubBuffer *iface)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->server)
        {
            IUnknown_Release(impl->server);
            impl->server = NULL;
        }
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI winrt_stub_Connect(IRpcStubBuffer *iface, IUnknown *punk_server)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    IUnknown *srv = NULL, *old;
    HRESULT hr;

    if (!punk_server) return E_INVALIDARG;
    hr = IUnknown_QueryInterface(punk_server, &impl->iid, (void **)&srv);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    old = impl->server;
    impl->server = srv;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUnknown_Release(old);
    return S_OK;
}

static void WINAPI winrt_stub_Disconnect(IRpcStubBuffer *iface)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    IUnknown *old;

    AcquireSRWLockExclusive(&impl->lock);
    old = impl->server;
    impl->server = NULL;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUnknown_Release(old);
}

static HRESULT WINAPI winrt_stub_Invoke(IRpcStubBuffer *iface, RPCOLEMESSAGE *msg, IRpcChannelBuffer *chan)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    IUnknown *srv;
    HRESULT hr;

    AcquireSRWLockShared(&impl->lock);
    srv = impl->server;
    if (srv) IUnknown_AddRef(srv);
    ReleaseSRWLockShared(&impl->lock);

    if (!srv) return RPC_E_SERVER_DIED;

    switch (msg->iMethod)
    {
    case 3: /* IInspectable::GetIids (or Delegate::Invoke) */
    {
        ULONG count = 0;
        IID *iids = NULL;
        HRESULT call_hr;
        ULONG data_len;

        if (impl->meta && impl->meta->is_delegate)
        {
            hr = uni_stub_invoke(impl, srv, msg, chan);
            break;
        }
        call_hr = IInspectable_GetIids((IInspectable *)srv, &count, &iids);
        data_len = (SUCCEEDED(call_hr) && iids) ? count * sizeof(IID) : 0;

        if (!iids) count = 0;
        msg->cbBuffer = sizeof(HRESULT) + sizeof(ULONG) + data_len;
        hr = IRpcChannelBuffer_GetBuffer(chan, msg, &impl->iid);
        if (SUCCEEDED(hr))
        {
            BYTE *p = msg->Buffer;
            memcpy(p, &call_hr, sizeof(HRESULT));
            p += sizeof(HRESULT);
            memcpy(p, &count, sizeof(ULONG));
            p += sizeof(ULONG);
            if (data_len) memcpy(p, iids, data_len);
        }
        CoTaskMemFree(iids);
        break;
    }
    case 4: /* IInspectable::GetRuntimeClassName */
    {
        HSTRING hstr = NULL;
        HRESULT call_hr = IInspectable_GetRuntimeClassName((IInspectable *)srv, &hstr);
        ULONG has_str = (SUCCEEDED(call_hr) && hstr != NULL) ? 1 : 0;
        UINT32 len = 0;
        const WCHAR *raw = has_str ? WindowsGetStringRawBuffer(hstr, &len) : NULL;
        ULONG str_bytes = has_str ? len * sizeof(WCHAR) : 0;

        msg->cbBuffer = sizeof(HRESULT) + 2 * sizeof(ULONG) + str_bytes;
        hr = IRpcChannelBuffer_GetBuffer(chan, msg, &impl->iid);
        if (SUCCEEDED(hr))
        {
            BYTE *p = msg->Buffer;
            ULONG out_len = len;
            memcpy(p, &call_hr, sizeof(HRESULT));
            p += sizeof(HRESULT);
            memcpy(p, &has_str, sizeof(ULONG));
            p += sizeof(ULONG);
            memcpy(p, &out_len, sizeof(ULONG));
            p += sizeof(ULONG);
            if (str_bytes && raw) memcpy(p, raw, str_bytes);
        }
        WindowsDeleteString(hstr);
        break;
    }
    case 5: /* IInspectable::GetTrustLevel */
    {
        TrustLevel level = BaseTrust;
        HRESULT call_hr = IInspectable_GetTrustLevel((IInspectable *)srv, &level);

        msg->cbBuffer = sizeof(HRESULT) + sizeof(ULONG);
        hr = IRpcChannelBuffer_GetBuffer(chan, msg, &impl->iid);
        if (SUCCEEDED(hr))
        {
            BYTE *p = msg->Buffer;
            ULONG out_level = (ULONG)level;
            memcpy(p, &call_hr, sizeof(HRESULT));
            p += sizeof(HRESULT);
            memcpy(p, &out_level, sizeof(ULONG));
        }
        break;
    }
    case 6: /* IActivationFactory::ActivateInstance (or Universal Marshaler method 0) */
    {
        IInspectable *inst = NULL;
        IStream *stm = NULL;
        HGLOBAL hglob = NULL;
        ULONG obj_len = 0;
        HRESULT call_hr;

        if (impl->meta)
        {
            hr = uni_stub_invoke(impl, srv, msg, chan);
            break;
        }
        if (!IsEqualIID(&impl->iid, &IID_IActivationFactory))
        {
            WARN("winrt_stub_Invoke: unexpected iMethod %lu on non-meta iid %s.\n", msg->iMethod, debugstr_guid(&impl->iid));
            hr = RPC_E_UNEXPECTED;
            break;
        }

        call_hr = IActivationFactory_ActivateInstance((IActivationFactory *)srv, &inst);
        if (SUCCEEDED(call_hr) && inst)
        {
            DWORD dest_ctx = MSHCTX_LOCAL;
            void *dest_ctx_data = NULL;

            IRpcChannelBuffer_GetDestCtx(chan, &dest_ctx, &dest_ctx_data);
            call_hr = CreateStreamOnHGlobal(NULL, TRUE, &stm);
            if (SUCCEEDED(call_hr))
            {
                call_hr = CoMarshalInterface(stm, &IID_IInspectable, (IUnknown *)inst,
                                             dest_ctx, dest_ctx_data, MSHLFLAGS_NORMAL);
                if (SUCCEEDED(call_hr))
                {
                    LARGE_INTEGER zero;
                    ULARGE_INTEGER pos;
                    zero.QuadPart = 0;
                    pos.QuadPart = 0;
                    IStream_Seek(stm, zero, STREAM_SEEK_CUR, &pos);
                    obj_len = (ULONG)pos.QuadPart;
                    GetHGlobalFromStream(stm, &hglob);
                }
            }
            IInspectable_Release(inst);
        }

        msg->cbBuffer = sizeof(HRESULT) + sizeof(ULONG) + (SUCCEEDED(call_hr) ? obj_len : 0);
        hr = IRpcChannelBuffer_GetBuffer(chan, msg, &impl->iid);
        if (SUCCEEDED(hr))
        {
            BYTE *p = msg->Buffer;
            ULONG out_len = SUCCEEDED(call_hr) ? obj_len : 0;
            memcpy(p, &call_hr, sizeof(HRESULT));
            p += sizeof(HRESULT);
            memcpy(p, &out_len, sizeof(ULONG));
            p += sizeof(ULONG);
            if (out_len && hglob)
            {
                void *src = GlobalLock(hglob);
                if (src)
                {
                    memcpy(p, src, out_len);
                    GlobalUnlock(hglob);
                }
            }
        }
        if (stm) IStream_Release(stm);
        break;
    }
    default:
        if (impl->meta && msg->iMethod >= 6)
            hr = uni_stub_invoke(impl, srv, msg, chan);
        else
        {
            WARN("winrt_stub_Invoke: unexpected default iMethod %lu on iid %s (meta %p).\n",
                 msg->iMethod, debugstr_guid(&impl->iid), impl->meta);
            hr = RPC_E_UNEXPECTED;
        }
        break;
    }

    IUnknown_Release(srv);
    return hr;
}

static IRpcStubBuffer * WINAPI winrt_stub_IsIIDSupported(IRpcStubBuffer *iface, REFIID riid)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    if (IsEqualIID(riid, &impl->iid))
    {
        IRpcStubBuffer_AddRef(iface);
        return iface;
    }
    return NULL;
}

static ULONG WINAPI winrt_stub_CountRefs(IRpcStubBuffer *iface)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    ULONG count;

    AcquireSRWLockShared(&impl->lock);
    count = impl->server ? 1 : 0;
    ReleaseSRWLockShared(&impl->lock);
    return count;
}

static HRESULT WINAPI winrt_stub_DebugServerQueryInterface(IRpcStubBuffer *iface, void **ppv)
{
    struct winrt_stub *impl = winrt_stub_from_IRpcStubBuffer(iface);
    if (!ppv) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    *ppv = impl->server;
    ReleaseSRWLockShared(&impl->lock);
    return *ppv ? S_OK : E_UNEXPECTED;
}

static void WINAPI winrt_stub_DebugServerRelease(IRpcStubBuffer *iface, void *pv)
{
}

static const IRpcStubBufferVtbl winrt_stub_vtbl =
{
    winrt_stub_QueryInterface,
    winrt_stub_AddRef,
    winrt_stub_Release,
    winrt_stub_Connect,
    winrt_stub_Disconnect,
    winrt_stub_Invoke,
    winrt_stub_IsIIDSupported,
    winrt_stub_CountRefs,
    winrt_stub_DebugServerQueryInterface,
    winrt_stub_DebugServerRelease,
};

static HRESULT WINAPI winrt_psfactory_QueryInterface(IPSFactoryBuffer *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPSFactoryBuffer))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI winrt_psfactory_AddRef(IPSFactoryBuffer *iface)
{
    return 2;
}

static ULONG WINAPI winrt_psfactory_Release(IPSFactoryBuffer *iface)
{
    return 1;
}

#ifdef __x86_64__

/* =========================================================================
 * Clean-Room WinRT Metadata-Driven Universal Marshaler (x86_64)
 * ========================================================================= */

struct uni_buf
{
    BYTE *data;
    SIZE_T len;
    SIZE_T cap;
};

static BOOL uni_buf_append(struct uni_buf *b, const void *src, SIZE_T n)
{
    if (!n) return TRUE;
    if (b->len + n > b->cap)
    {
        SIZE_T ncap = b->cap ? b->cap * 2 : 256;
        BYTE *nd;
        while (ncap < b->len + n) ncap *= 2;
        nd = realloc(b->data, ncap);
        if (!nd) return FALSE;
        b->data = nd;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
    return TRUE;
}

static BOOL uni_buf_write_u32(struct uni_buf *b, UINT32 v)
{
    return uni_buf_append(b, &v, sizeof(v));
}

struct uni_reader
{
    const BYTE *p;
    SIZE_T rem;
};

static BOOL uni_read_bytes(struct uni_reader *r, void *dst, SIZE_T n)
{
    if (r->rem < n) return FALSE;
    if (n && dst) memcpy(dst, r->p, n);
    r->p += n;
    r->rem -= n;
    return TRUE;
}

static BOOL uni_read_u32(struct uni_reader *r, UINT32 *out)
{
    return uni_read_bytes(r, out, sizeof(*out));
}

static HRESULT uni_marshal_hstring(struct uni_buf *b, HSTRING hstr)
{
    UINT32 len = 0;
    const WCHAR *raw = hstr ? WindowsGetStringRawBuffer(hstr, &len) : NULL;
    UINT32 has_str = hstr ? 1 : 0;

    if (!uni_buf_write_u32(b, has_str)) return E_OUTOFMEMORY;
    if (!uni_buf_write_u32(b, len)) return E_OUTOFMEMORY;
    if (has_str && len && !uni_buf_append(b, raw, (SIZE_T)len * sizeof(WCHAR))) return E_OUTOFMEMORY;
    return S_OK;
}

static HRESULT uni_unmarshal_hstring(struct uni_reader *r, HSTRING *out)
{
    UINT32 has_str = 0, len = 0;
    const WCHAR *raw;

    *out = NULL;
    if (!uni_read_u32(r, &has_str) || !uni_read_u32(r, &len)) return RPC_E_INVALID_HEADER;
    if (!has_str) return S_OK;
    if ((SIZE_T)len > r->rem / sizeof(WCHAR)) return RPC_E_INVALID_HEADER;
    raw = (const WCHAR *)r->p;
    r->p += (SIZE_T)len * sizeof(WCHAR);
    r->rem -= (SIZE_T)len * sizeof(WCHAR);
    return WindowsCreateString(raw, len, out);
}

static HRESULT uni_marshal_iface(struct uni_buf *b, IRpcChannelBuffer *chan, REFIID preferred_iid, IUnknown *punk)
{
    DWORD dest_ctx = MSHCTX_LOCAL;
    void *dest_ctx_data = NULL;
    IStream *stm = NULL;
    HGLOBAL hglob = NULL;
    LARGE_INTEGER zero;
    ULARGE_INTEGER pos;
    UINT32 obj_len = 0;
    const IID *miid;
    HRESULT hr;

    if (!punk)
        return uni_buf_write_u32(b, 0) ? S_OK : E_OUTOFMEMORY;

    IRpcChannelBuffer_GetDestCtx(chan, &dest_ctx, &dest_ctx_data);
    hr = CreateStreamOnHGlobal(NULL, TRUE, &stm);
    if (FAILED(hr)) return hr;

    if (preferred_iid && !IsEqualIID(preferred_iid, &GUID_NULL) && !IsEqualIID(preferred_iid, &IID_IInspectable))
        miid = preferred_iid;
    else
    {
        IInspectable *insp = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(punk, &IID_IInspectable, (void **)&insp)))
        {
            IInspectable_Release(insp);
            miid = &IID_IInspectable;
        }
        else
            miid = &IID_IUnknown;
    }
    hr = CoMarshalInterface(stm, miid, punk, dest_ctx, dest_ctx_data, MSHLFLAGS_NORMAL);
    if (FAILED(hr) && !IsEqualIID(miid, &IID_IInspectable) && !IsEqualIID(miid, &IID_IUnknown))
    {
        IInspectable *insp = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(punk, &IID_IInspectable, (void **)&insp)))
        {
            IInspectable_Release(insp);
            zero.QuadPart = 0;
            IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
            hr = CoMarshalInterface(stm, &IID_IInspectable, punk, dest_ctx, dest_ctx_data, MSHLFLAGS_NORMAL);
        }
    }
    if (FAILED(hr) && !IsEqualIID(miid, &IID_IUnknown))
    {
        zero.QuadPart = 0;
        IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
        hr = CoMarshalInterface(stm, &IID_IUnknown, punk, dest_ctx, dest_ctx_data, MSHLFLAGS_NORMAL);
    }
    if (SUCCEEDED(hr))
    {
        zero.QuadPart = 0;
        pos.QuadPart = 0;
        IStream_Seek(stm, zero, STREAM_SEEK_CUR, &pos);
        obj_len = (UINT32)pos.QuadPart;
        GetHGlobalFromStream(stm, &hglob);
        if (!uni_buf_write_u32(b, obj_len))
            hr = E_OUTOFMEMORY;
        else if (obj_len && hglob)
        {
            void *src = GlobalLock(hglob);
            if (!src || !uni_buf_append(b, src, obj_len))
                hr = E_OUTOFMEMORY;
            if (src) GlobalUnlock(hglob);
        }
    }
    IStream_Release(stm);
    return hr;
}

static HRESULT uni_unmarshal_iface(struct uni_reader *r, REFIID preferred_iid, void **out)
{
    UINT32 obj_len = 0;
    IStream *stm = NULL;
    LARGE_INTEGER zero;
    HRESULT hr;

    *out = NULL;
    if (!uni_read_u32(r, &obj_len)) return RPC_E_INVALID_HEADER;
    if (!obj_len) return S_OK;
    if (obj_len > r->rem) return RPC_E_INVALID_HEADER;

    hr = CreateStreamOnHGlobal(NULL, TRUE, &stm);
    if (FAILED(hr)) return hr;
    hr = IStream_Write(stm, r->p, obj_len, NULL);
    r->p += obj_len;
    r->rem -= obj_len;
    if (SUCCEEDED(hr))
    {
        zero.QuadPart = 0;
        hr = IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
    }
    if (SUCCEEDED(hr))
    {
        if (preferred_iid && !IsEqualIID(preferred_iid, &GUID_NULL) && !IsEqualIID(preferred_iid, &IID_IInspectable))
            hr = CoUnmarshalInterface(stm, preferred_iid, out);
        else
        {
            IUnknown *unk = NULL;
            hr = CoUnmarshalInterface(stm, &IID_IUnknown, (void **)&unk);
            if (SUCCEEDED(hr) && unk)
            {
                if (SUCCEEDED(IUnknown_QueryInterface(unk, &IID_IInspectable, out)))
                    IUnknown_Release(unk);
                else
                    *out = unk;
            }
        }
    }
    IStream_Release(stm);
    return hr;
}

static BOOL uni_scalar_by_val_x64(UINT32 sz)
{
    return sz == 1 || sz == 2 || sz == 4 || sz == 8;
}

static HRESULT uni_proxy_dispatch(void *iface, UINT32 method_idx, UINT_PTR *args)
{
    struct winrt_proxy *impl = winrt_proxy_from_IActivationFactory((IActivationFactory *)iface);
    const struct winrt_method_meta *m;
    IRpcChannelBuffer *chan = NULL;
    struct uni_buf req = {0};
    RPCOLEMESSAGE msg;
    ULONG status = 0;
    HRESULT hr;
    UINT32 i;

    if (!impl->meta || method_idx >= impl->meta->method_count)
    {
        WARN("uni_stub_invoke: out-of-range method_idx %u (count %u) on iid %s.\n",
             method_idx, impl->meta ? impl->meta->method_count : 0, debugstr_guid(&impl->iid));
        return RPC_E_UNEXPECTED;
    }
    m = &impl->meta->methods[method_idx];

    if (FAILED(hr = winrt_proxy_get_channel(impl, &chan))) return hr;

    /* Serialize [in] arguments */
    for (i = 0; i < m->param_count; i++)
    {
        const struct winrt_param_desc *p = &m->params[i];
        if (p->is_out) continue;
        if (p->kind == WPT_HSTRING)
            hr = uni_marshal_hstring(&req, (HSTRING)args[i]);
        else if (p->kind == WPT_IFACE)
            hr = uni_marshal_iface(&req, chan, &p->iid, (IUnknown *)args[i]);
        else
        {
            if (uni_scalar_by_val_x64(p->size))
            {
                UINT64 v = (UINT64)args[i];
                if (!uni_buf_append(&req, &v, p->size)) hr = E_OUTOFMEMORY;
            }
            else
            {
                const void *ptr = (const void *)args[i];
                if (!ptr) hr = E_POINTER;
                else if (!uni_buf_append(&req, ptr, p->size)) hr = E_OUTOFMEMORY;
            }
        }
        if (FAILED(hr)) break;
    }

    if (SUCCEEDED(hr))
    {
        memset(&msg, 0, sizeof(msg));
        msg.dataRepresentation = NDR_LOCAL_DATA_REPRESENTATION;
        msg.iMethod = (impl->meta->is_delegate ? 3 : 6) + method_idx;
        msg.cbBuffer = (ULONG)req.len;

        hr = IRpcChannelBuffer_GetBuffer(chan, &msg, &impl->iid);
        if (SUCCEEDED(hr))
        {
            if (req.len) memcpy(msg.Buffer, req.data, req.len);
            hr = IRpcChannelBuffer_SendReceive(chan, &msg, &status);
            if (SUCCEEDED(hr))
            {
                struct uni_reader r;
                HRESULT remote_hr = E_FAIL;

                r.p = msg.Buffer;
                r.rem = msg.cbBuffer;
                if (!uni_read_bytes(&r, &remote_hr, sizeof(remote_hr)))
                    hr = RPC_E_INVALID_HEADER;
                else if (FAILED(remote_hr))
                    hr = remote_hr;
                else
                {
                    hr = remote_hr;
                    for (i = 0; i < m->param_count; i++)
                    {
                        const struct winrt_param_desc *p = &m->params[i];
                        void *dst;
                        if (!p->is_out) continue;
                        dst = (void *)args[i];
                        if (!dst) continue;
                        if (p->kind == WPT_HSTRING)
                            hr = uni_unmarshal_hstring(&r, (HSTRING *)dst);
                        else if (p->kind == WPT_IFACE)
                            hr = uni_unmarshal_iface(&r, &p->iid, (void **)dst);
                        else
                        {
                            if (!uni_read_bytes(&r, dst, p->size))
                                hr = RPC_E_INVALID_HEADER;
                        }
                        if (FAILED(hr)) break;
                    }
                    if (SUCCEEDED(hr)) hr = remote_hr;
                }
            }
            IRpcChannelBuffer_FreeBuffer(chan, &msg);
        }
    }

    free(req.data);
    IRpcChannelBuffer_Release(chan);
    if (FAILED(hr))
        TRACE("uni_proxy_dispatch iid %s method %u failed: %#lx.\n", debugstr_guid(&impl->iid), method_idx, hr);
    return hr;
}

typedef HRESULT (WINAPI *uni_fn0_t)(void *);
typedef HRESULT (WINAPI *uni_fn1_t)(void *, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn2_t)(void *, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn3_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn4_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn5_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn6_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn7_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn8_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn9_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);
typedef HRESULT (WINAPI *uni_fn10_t)(void *, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR, UINT_PTR);

static HRESULT uni_stub_invoke(struct winrt_stub *impl, IUnknown *srv, RPCOLEMESSAGE *msg, IRpcChannelBuffer *chan)
{
    UINT32 base_slot = (impl->meta && impl->meta->is_delegate) ? 3 : 6;
    UINT32 method_idx = msg->iMethod - base_slot;
    const struct winrt_method_meta *m;
    struct uni_reader r;
    struct uni_buf resp = {0};
    UINT_PTR cargs[UNI_MAX_PARAMS];
    void *allocs[UNI_MAX_PARAMS];
    HSTRING in_hstrs[UNI_MAX_PARAMS];
    IUnknown *in_unks[UNI_MAX_PARAMS];
    HRESULT hr = S_OK, call_hr = E_FAIL;
    void *fn;
    UINT32 i;

    if (!impl->meta || method_idx >= impl->meta->method_count)
    {
        WARN("uni_stub_invoke: out-of-range method_idx %u (count %u) on iid %s.\n",
             method_idx, impl->meta ? impl->meta->method_count : 0, debugstr_guid(&impl->iid));
        return RPC_E_UNEXPECTED;
    }
    m = &impl->meta->methods[method_idx];

    memset(cargs, 0, sizeof(cargs));
    memset(allocs, 0, sizeof(allocs));
    memset(in_hstrs, 0, sizeof(in_hstrs));
    memset(in_unks, 0, sizeof(in_unks));

    r.p = msg->Buffer;
    r.rem = msg->cbBuffer;

    for (i = 0; i < m->param_count; i++)
    {
        const struct winrt_param_desc *p = &m->params[i];
        if (p->is_out)
        {
            SIZE_T sz = (p->kind == WPT_HSTRING || p->kind == WPT_IFACE) ? sizeof(void *) : max(p->size, 8u);
            allocs[i] = calloc(1, sz);
            if (!allocs[i]) { hr = E_OUTOFMEMORY; break; }
            cargs[i] = (UINT_PTR)allocs[i];
        }
        else if (p->kind == WPT_HSTRING)
        {
            hr = uni_unmarshal_hstring(&r, &in_hstrs[i]);
            if (FAILED(hr)) break;
            cargs[i] = (UINT_PTR)in_hstrs[i];
        }
        else if (p->kind == WPT_IFACE)
        {
            hr = uni_unmarshal_iface(&r, &p->iid, (void **)&in_unks[i]);
            if (FAILED(hr)) break;
            cargs[i] = (UINT_PTR)in_unks[i];
        }
        else
        {
            if (uni_scalar_by_val_x64(p->size))
            {
                UINT64 v = 0;
                if (!uni_read_bytes(&r, &v, p->size)) { hr = RPC_E_INVALID_HEADER; break; }
                cargs[i] = (UINT_PTR)v;
            }
            else
            {
                allocs[i] = calloc(1, max(p->size, 1u));
                if (!allocs[i]) { hr = E_OUTOFMEMORY; break; }
                if (!uni_read_bytes(&r, allocs[i], p->size)) { hr = RPC_E_INVALID_HEADER; break; }
                cargs[i] = (UINT_PTR)allocs[i];
            }
        }
    }

    if (SUCCEEDED(hr))
    {
        fn = (*(void ***)srv)[base_slot + method_idx];
        switch (m->param_count)
        {
        case 0:  call_hr = ((uni_fn0_t)fn)(srv); break;
        case 1:  call_hr = ((uni_fn1_t)fn)(srv, cargs[0]); break;
        case 2:  call_hr = ((uni_fn2_t)fn)(srv, cargs[0], cargs[1]); break;
        case 3:  call_hr = ((uni_fn3_t)fn)(srv, cargs[0], cargs[1], cargs[2]); break;
        case 4:  call_hr = ((uni_fn4_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3]); break;
        case 5:  call_hr = ((uni_fn5_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4]); break;
        case 6:  call_hr = ((uni_fn6_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4], cargs[5]); break;
        case 7:  call_hr = ((uni_fn7_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4], cargs[5], cargs[6]); break;
        case 8:  call_hr = ((uni_fn8_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4], cargs[5], cargs[6], cargs[7]); break;
        case 9:  call_hr = ((uni_fn9_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4], cargs[5], cargs[6], cargs[7], cargs[8]); break;
        case 10: call_hr = ((uni_fn10_t)fn)(srv, cargs[0], cargs[1], cargs[2], cargs[3], cargs[4], cargs[5], cargs[6], cargs[7], cargs[8], cargs[9]); break;
        default: call_hr = RPC_E_UNEXPECTED; break;
        }

        if (!uni_buf_append(&resp, &call_hr, sizeof(call_hr)))
            hr = E_OUTOFMEMORY;
        else if (SUCCEEDED(call_hr))
        {
            for (i = 0; i < m->param_count; i++)
            {
                const struct winrt_param_desc *p = &m->params[i];
                if (!p->is_out) continue;
                if (p->kind == WPT_HSTRING)
                {
                    HSTRING out_s = *(HSTRING *)allocs[i];
                    hr = uni_marshal_hstring(&resp, out_s);
                    WindowsDeleteString(out_s);
                    *(HSTRING *)allocs[i] = NULL;
                }
                else if (p->kind == WPT_IFACE)
                {
                    IUnknown *out_u = *(IUnknown **)allocs[i];
                    hr = uni_marshal_iface(&resp, chan, &p->iid, out_u);
                    if (out_u) IUnknown_Release(out_u);
                    *(IUnknown **)allocs[i] = NULL;
                }
                else
                {
                    if (!uni_buf_append(&resp, allocs[i], p->size))
                        hr = E_OUTOFMEMORY;
                }
                if (FAILED(hr)) break;
            }
        }
        else
        {
            /* Still release any out refs if callee set them */
            for (i = 0; i < m->param_count; i++)
            {
                const struct winrt_param_desc *p = &m->params[i];
                if (!p->is_out || !allocs[i]) continue;
                if (p->kind == WPT_HSTRING && *(HSTRING *)allocs[i])
                    WindowsDeleteString(*(HSTRING *)allocs[i]);
                else if (p->kind == WPT_IFACE && *(IUnknown **)allocs[i])
                    IUnknown_Release(*(IUnknown **)allocs[i]);
            }
        }
    }

    for (i = 0; i < m->param_count; i++)
    {
        if (in_hstrs[i]) WindowsDeleteString(in_hstrs[i]);
        if (in_unks[i]) IUnknown_Release(in_unks[i]);
        free(allocs[i]);
    }

    if (SUCCEEDED(hr))
    {
        msg->cbBuffer = (ULONG)resp.len;
        hr = IRpcChannelBuffer_GetBuffer(chan, msg, &impl->iid);
        if (SUCCEEDED(hr) && resp.len)
            memcpy(msg->Buffer, resp.data, resp.len);
    }

    free(resp.data);
    return hr;
}

#define DEFINE_UNI_THUNK(idx) \
    static HRESULT WINAPI uni_thunk_##idx(void *iface, UINT_PTR a0, UINT_PTR a1, UINT_PTR a2, UINT_PTR a3, \
            UINT_PTR a4, UINT_PTR a5, UINT_PTR a6, UINT_PTR a7, UINT_PTR a8, UINT_PTR a9) \
    { \
        UINT_PTR args[UNI_MAX_PARAMS] = { a0, a1, a2, a3, a4, a5, a6, a7, a8, a9 }; \
        return uni_proxy_dispatch(iface, idx, args); \
    }

DEFINE_UNI_THUNK(0)  DEFINE_UNI_THUNK(1)  DEFINE_UNI_THUNK(2)  DEFINE_UNI_THUNK(3)
DEFINE_UNI_THUNK(4)  DEFINE_UNI_THUNK(5)  DEFINE_UNI_THUNK(6)  DEFINE_UNI_THUNK(7)
DEFINE_UNI_THUNK(8)  DEFINE_UNI_THUNK(9)  DEFINE_UNI_THUNK(10) DEFINE_UNI_THUNK(11)
DEFINE_UNI_THUNK(12) DEFINE_UNI_THUNK(13) DEFINE_UNI_THUNK(14) DEFINE_UNI_THUNK(15)
DEFINE_UNI_THUNK(16) DEFINE_UNI_THUNK(17) DEFINE_UNI_THUNK(18) DEFINE_UNI_THUNK(19)
DEFINE_UNI_THUNK(20) DEFINE_UNI_THUNK(21) DEFINE_UNI_THUNK(22) DEFINE_UNI_THUNK(23)
DEFINE_UNI_THUNK(24) DEFINE_UNI_THUNK(25) DEFINE_UNI_THUNK(26) DEFINE_UNI_THUNK(27)
DEFINE_UNI_THUNK(28) DEFINE_UNI_THUNK(29) DEFINE_UNI_THUNK(30) DEFINE_UNI_THUNK(31)
DEFINE_UNI_THUNK(32) DEFINE_UNI_THUNK(33) DEFINE_UNI_THUNK(34) DEFINE_UNI_THUNK(35)
DEFINE_UNI_THUNK(36) DEFINE_UNI_THUNK(37) DEFINE_UNI_THUNK(38) DEFINE_UNI_THUNK(39)
DEFINE_UNI_THUNK(40) DEFINE_UNI_THUNK(41) DEFINE_UNI_THUNK(42) DEFINE_UNI_THUNK(43)
DEFINE_UNI_THUNK(44) DEFINE_UNI_THUNK(45) DEFINE_UNI_THUNK(46) DEFINE_UNI_THUNK(47)
DEFINE_UNI_THUNK(48) DEFINE_UNI_THUNK(49) DEFINE_UNI_THUNK(50) DEFINE_UNI_THUNK(51)
DEFINE_UNI_THUNK(52) DEFINE_UNI_THUNK(53) DEFINE_UNI_THUNK(54) DEFINE_UNI_THUNK(55)
DEFINE_UNI_THUNK(56) DEFINE_UNI_THUNK(57) DEFINE_UNI_THUNK(58) DEFINE_UNI_THUNK(59)
DEFINE_UNI_THUNK(60) DEFINE_UNI_THUNK(61) DEFINE_UNI_THUNK(62) DEFINE_UNI_THUNK(63)

static const void * const winrt_uni_vtbl[6 + UNI_MAX_METHODS] =
{
    winrt_proxy_QueryInterface,
    winrt_proxy_AddRef,
    winrt_proxy_Release,
    winrt_proxy_GetIids,
    winrt_proxy_GetRuntimeClassName,
    winrt_proxy_GetTrustLevel,
    uni_thunk_0,  uni_thunk_1,  uni_thunk_2,  uni_thunk_3,
    uni_thunk_4,  uni_thunk_5,  uni_thunk_6,  uni_thunk_7,
    uni_thunk_8,  uni_thunk_9,  uni_thunk_10, uni_thunk_11,
    uni_thunk_12, uni_thunk_13, uni_thunk_14, uni_thunk_15,
    uni_thunk_16, uni_thunk_17, uni_thunk_18, uni_thunk_19,
    uni_thunk_20, uni_thunk_21, uni_thunk_22, uni_thunk_23,
    uni_thunk_24, uni_thunk_25, uni_thunk_26, uni_thunk_27,
    uni_thunk_28, uni_thunk_29, uni_thunk_30, uni_thunk_31,
    uni_thunk_32, uni_thunk_33, uni_thunk_34, uni_thunk_35,
    uni_thunk_36, uni_thunk_37, uni_thunk_38, uni_thunk_39,
    uni_thunk_40, uni_thunk_41, uni_thunk_42, uni_thunk_43,
    uni_thunk_44, uni_thunk_45, uni_thunk_46, uni_thunk_47,
    uni_thunk_48, uni_thunk_49, uni_thunk_50, uni_thunk_51,
    uni_thunk_52, uni_thunk_53, uni_thunk_54, uni_thunk_55,
    uni_thunk_56, uni_thunk_57, uni_thunk_58, uni_thunk_59,
    uni_thunk_60, uni_thunk_61, uni_thunk_62, uni_thunk_63,
};

static const void * const winrt_uni_delegate_vtbl[4] =
{
    winrt_proxy_QueryInterface,
    winrt_proxy_AddRef,
    winrt_proxy_Release,
    uni_thunk_0,
};

#else /* !__x86_64__ */

static HRESULT uni_stub_invoke(struct winrt_stub *impl, IUnknown *srv, RPCOLEMESSAGE *msg, IRpcChannelBuffer *chan)
{
    return E_NOTIMPL;
}

#endif /* __x86_64__ */

/* --- ECMA-335 .winmd Metadata Parser --- */

struct winrt_name_iid
{
    char name[192];
    IID iid;
};

struct winrt_class_defiface
{
    char cls_name[192];
    char iface_name[192];
};

static SRWLOCK winrt_uni_lock = SRWLOCK_INIT;
static BOOL winrt_uni_loaded = FALSE;
static struct winrt_iface_meta *winrt_uni_ifaces = NULL;
static SIZE_T winrt_uni_count = 0;
static SIZE_T winrt_uni_cap = 0;
static struct winrt_name_iid *winrt_uni_names = NULL;
static SIZE_T winrt_uni_name_count = 0;
static SIZE_T winrt_uni_name_cap = 0;
static struct winrt_class_defiface *winrt_uni_clsdefs = NULL;
static SIZE_T winrt_uni_clsdef_count = 0;
static SIZE_T winrt_uni_clsdef_cap = 0;

static void winrt_uni_add_name_iid(const char *ns, const char *nm, REFIID iid)
{
    char full[192];
    SIZE_T i;

    if (!nm || !nm[0]) return;
    if (ns && ns[0])
        snprintf(full, sizeof(full), "%s.%s", ns, nm);
    else
        snprintf(full, sizeof(full), "%s", nm);

    for (i = 0; i < winrt_uni_name_count; i++)
        if (!strcmp(winrt_uni_names[i].name, full)) return;

    if (winrt_uni_name_count == winrt_uni_name_cap)
    {
        SIZE_T ncap = winrt_uni_name_cap ? winrt_uni_name_cap * 2 : 256;
        struct winrt_name_iid *na = realloc(winrt_uni_names, ncap * sizeof(*na));
        if (!na) return;
        winrt_uni_names = na;
        winrt_uni_name_cap = ncap;
    }
    strcpy(winrt_uni_names[winrt_uni_name_count].name, full);
    winrt_uni_names[winrt_uni_name_count].iid = *iid;
    winrt_uni_name_count++;
}

static BOOL winrt_uni_lookup_name_iid(const char *ns, const char *nm, IID *out)
{
    char full[192];
    SIZE_T i;

    if (!nm || !nm[0]) return FALSE;
    if (ns && ns[0])
        snprintf(full, sizeof(full), "%s.%s", ns, nm);
    else
        snprintf(full, sizeof(full), "%s", nm);

    for (i = 0; i < winrt_uni_name_count; i++)
    {
        if (!strcmp(winrt_uni_names[i].name, full))
        {
            *out = winrt_uni_names[i].iid;
            return TRUE;
        }
    }
    return FALSE;
}

static void winrt_uni_add_clsdef(const char *cls_ns, const char *cls_nm, const char *if_ns, const char *if_nm)
{
    if (winrt_uni_clsdef_count == winrt_uni_clsdef_cap)
    {
        SIZE_T ncap = winrt_uni_clsdef_cap ? winrt_uni_clsdef_cap * 2 : 128;
        struct winrt_class_defiface *na = realloc(winrt_uni_clsdefs, ncap * sizeof(*na));
        if (!na) return;
        winrt_uni_clsdefs = na;
        winrt_uni_clsdef_cap = ncap;
    }
    if (cls_ns && cls_ns[0])
        snprintf(winrt_uni_clsdefs[winrt_uni_clsdef_count].cls_name, 192, "%s.%s", cls_ns, cls_nm);
    else
        snprintf(winrt_uni_clsdefs[winrt_uni_clsdef_count].cls_name, 192, "%s", cls_nm);
    if (if_ns && if_ns[0])
        snprintf(winrt_uni_clsdefs[winrt_uni_clsdef_count].iface_name, 192, "%s.%s", if_ns, if_nm);
    else
        snprintf(winrt_uni_clsdefs[winrt_uni_clsdef_count].iface_name, 192, "%s", if_nm);
    winrt_uni_clsdef_count++;
}

static BOOL winrt_uni_add_iface(struct winrt_iface_meta *meta)
{
    SIZE_T i;
    UINT32 m, p;
    for (i = 0; i < winrt_uni_count; i++)
    {
        if (IsEqualIID(&winrt_uni_ifaces[i].iid, &meta->iid))
        {
            free(meta->methods);
            return TRUE;
        }
    }
    for (m = 0; m < meta->method_count && meta->methods; m++)
    {
        UINT32 stk = 4; /* i386 this pointer */
        for (p = 0; p < meta->methods[m].param_count; p++)
        {
            const struct winrt_param_desc *pd = &meta->methods[m].params[p];
            if (pd->is_out || pd->kind == WPT_HSTRING || pd->kind == WPT_IFACE)
                stk += 4;
            else
                stk += (pd->size ? ((pd->size + 3) & ~3u) : 4);
        }
        meta->methods[m].i386_stack_bytes = stk;
    }
    if (winrt_uni_count == winrt_uni_cap)
    {
        SIZE_T ncap = winrt_uni_cap ? winrt_uni_cap * 2 : 64;
        struct winrt_iface_meta *na = realloc(winrt_uni_ifaces, ncap * sizeof(*na));
        if (!na) { free(meta->methods); return FALSE; }
        winrt_uni_ifaces = na;
        winrt_uni_cap = ncap;
    }
    winrt_uni_ifaces[winrt_uni_count++] = *meta;
    return TRUE;
}

static UINT16 wm_u16(const BYTE *d, SIZE_T off) { UINT16 v; memcpy(&v, d + off, 2); return v; }
static UINT32 wm_u32(const BYTE *d, SIZE_T off) { UINT32 v; memcpy(&v, d + off, 4); return v; }
static UINT64 wm_u64(const BYTE *d, SIZE_T off) { UINT64 v; memcpy(&v, d + off, 8); return v; }
static UINT32 wm_rd(const BYTE *d, SIZE_T off, UINT32 sz) { return sz == 4 ? wm_u32(d, off) : wm_u16(d, off); }

static UINT32 wm_read_cu(const BYTE *b, SIZE_T len, SIZE_T *pos)
{
    BYTE b0;
    if (*pos >= len) return 0;
    b0 = b[(*pos)++];
    if ((b0 & 0x80) == 0) return b0;
    if ((b0 & 0xc0) == 0x80)
    {
        if (*pos >= len) return 0;
        return ((UINT32)(b0 & 0x3f) << 8) | b[(*pos)++];
    }
    if (*pos + 3 > len) return 0;
    {
        UINT32 v = ((UINT32)(b0 & 0x1f) << 24) | ((UINT32)b[*pos] << 16) |
                   ((UINT32)b[*pos + 1] << 8) | b[*pos + 2];
        *pos += 3;
        return v;
    }
}

struct wm_ctx
{
    const BYTE *data;
    SIZE_T size;
    SIZE_T str_off, str_sz;
    SIZE_T blob_off, blob_sz;
    UINT32 si, gi, bi;
    UINT32 rc[64];
    UINT32 rs[64];
    SIZE_T toff[64];
    UINT32 tdor, hc, catype, res_scope, mref_parent;
    IID *td_guids;      /* 1-based [1..rc[0x02]] */
    BOOL *td_has_guid;
    UINT32 *td_vsize;   /* ValueType byte size */
};

static const char *wm_str(const struct wm_ctx *c, UINT32 idx)
{
    if (idx >= c->str_sz) return "";
    return (const char *)(c->data + c->str_off + idx);
}

static const BYTE *wm_blob(const struct wm_ctx *c, UINT32 idx, SIZE_T *out_len)
{
    SIZE_T pos = 0;
    UINT32 l;
    *out_len = 0;
    if (idx >= c->blob_sz) return NULL;
    l = wm_read_cu(c->data + c->blob_off + idx, c->blob_sz - idx, &pos);
    if (idx + pos + l > c->blob_sz) return NULL;
    *out_len = l;
    return c->data + c->blob_off + idx + pos;
}

static UINT32 wm_tsz(const struct wm_ctx *c, int tid) { return c->rc[tid] >= 65536 ? 4 : 2; }
static UINT32 wm_csz(const struct wm_ctx *c, const int *tids, int n, int bits)
{
    UINT32 m = 0;
    int i;
    for (i = 0; i < n; i++) if (c->rc[tids[i]] > m) m = c->rc[tids[i]];
    return m >= (1u << (16 - bits)) ? 4 : 2;
}

static void winrt_uni_fmt_guid(const IID *g, char out[40])
{
    snprintf(out, 40, "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
             (unsigned long)g->Data1, g->Data2, g->Data3,
             g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3],
             g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

static void winrt_uni_piid_from_sig(const char *sig, IID *out)
{
    static const BYTE winrt_ns_be[16] =
    {
        0x11, 0xf4, 0x7a, 0xd5, 0x7b, 0x73, 0x42, 0xc0,
        0xab, 0xae, 0x87, 0x8b, 0x1e, 0x16, 0xad, 0xee
    };
    struct sha1_ctx sha1;
    BYTE digest[20];

    sha1_init(&sha1);
    sha1_update(&sha1, winrt_ns_be, sizeof(winrt_ns_be));
    sha1_update(&sha1, (const BYTE *)sig, strlen(sig));
    sha1_final(&sha1, digest);

    out->Data1 = ((UINT32)digest[0] << 24) | ((UINT32)digest[1] << 16) |
                 ((UINT32)digest[2] << 8)  | (UINT32)digest[3];
    out->Data2 = ((UINT16)digest[4] << 8)  | (UINT16)digest[5];
    out->Data3 = ((((UINT16)digest[6] << 8) | (UINT16)digest[7]) & 0x0fff) | 0x5000;
    out->Data4[0] = (digest[8] & 0x3f) | 0x80;
    memcpy(&out->Data4[1], &digest[9], 7);
}

static BOOL winrt_uni_is_runtimeclass(const char *full)
{
    SIZE_T i;
    for (i = 0; i < winrt_uni_clsdef_count; i++)
        if (!strcmp(winrt_uni_clsdefs[i].cls_name, full)) return TRUE;
    return FALSE;
}

static void wm_parse_type_sig(const struct wm_ctx *c, const BYTE *b, SIZE_T len, SIZE_T *pos,
                              struct winrt_param_desc *out, char *sig_out, size_t sig_cap,
                              char *base_name_out, size_t base_name_cap)
{
    BYTE t;

    if (sig_out && sig_cap) sig_out[0] = 0;
    if (base_name_out && base_name_cap) base_name_out[0] = 0;
    if (*pos >= len) return;
    t = b[(*pos)++];
    while (t == 0x1f || t == 0x20) /* CMOD_REQD / CMOD_OPT */
    {
        wm_read_cu(b, len, pos);
        if (*pos >= len) return;
        t = b[(*pos)++];
    }

    switch (t)
    {
    case 0x01: /* VOID */
        out->kind = WPT_SCALAR; out->size = 0;
        break;
    case 0x02: /* BOOLEAN */
        out->kind = WPT_SCALAR; out->size = 1;
        if (sig_out) snprintf(sig_out, sig_cap, "b1");
        break;
    case 0x03: /* CHAR */
        out->kind = WPT_SCALAR; out->size = 2;
        if (sig_out) snprintf(sig_out, sig_cap, "c2");
        break;
    case 0x04: /* I1 */
    case 0x05: /* U1 */
        out->kind = WPT_SCALAR; out->size = 1;
        if (sig_out) snprintf(sig_out, sig_cap, t == 0x04 ? "i1" : "u1");
        break;
    case 0x06: /* I2 */
    case 0x07: /* U2 */
        out->kind = WPT_SCALAR; out->size = 2;
        if (sig_out) snprintf(sig_out, sig_cap, t == 0x06 ? "i2" : "u2");
        break;
    case 0x08: /* I4 */
    case 0x09: /* U4 */
    case 0x0c: /* R4 */
        out->kind = WPT_SCALAR; out->size = 4;
        if (sig_out) snprintf(sig_out, sig_cap, t == 0x08 ? "i4" : (t == 0x09 ? "u4" : "f4"));
        break;
    case 0x0a: /* I8 */
    case 0x0b: /* U8 */
    case 0x0d: /* R8 */
        out->kind = WPT_SCALAR; out->size = 8;
        if (sig_out) snprintf(sig_out, sig_cap, t == 0x0a ? "i8" : (t == 0x0b ? "u8" : "f8"));
        break;
    case 0x0e: /* STRING */
        out->kind = WPT_HSTRING; out->size = sizeof(HSTRING);
        if (sig_out) snprintf(sig_out, sig_cap, "string");
        break;
    case 0x10: /* BYREF */
        out->is_out = TRUE;
        wm_parse_type_sig(c, b, len, pos, out, sig_out, sig_cap, base_name_out, base_name_cap);
        break;
    case 0x11: /* VALUETYPE */
    {
        UINT32 tok = wm_read_cu(b, len, pos);
        UINT32 tag = tok & 3, idx = tok >> 2;
        const char *ns = "", *nm = "";
        out->kind = WPT_SCALAR;
        out->size = 4;
        if (tag == 0 && idx >= 1 && idx <= c->rc[0x02])
        {
            SIZE_T o = c->toff[0x02] + (SIZE_T)(idx - 1) * c->rs[0x02];
            nm = wm_str(c, wm_rd(c->data, o + 4, c->si));
            ns = wm_str(c, wm_rd(c->data, o + 4 + c->si, c->si));
            out->size = c->td_vsize[idx] ? c->td_vsize[idx] : 4;
        }
        else if (tag == 1 && idx >= 1 && idx <= c->rc[0x01])
        {
            SIZE_T o = c->toff[0x01] + (SIZE_T)(idx - 1) * c->rs[0x01];
            nm = wm_str(c, wm_rd(c->data, o + c->res_scope, c->si));
            ns = wm_str(c, wm_rd(c->data, o + c->res_scope + c->si, c->si));
            if (!strcmp(nm, "Guid")) out->size = 16;
            else if (!strcmp(nm, "EventRegistrationToken") || !strcmp(nm, "DateTime") ||
                     !strcmp(nm, "TimeSpan") || !strcmp(nm, "DeploymentProgress") ||
                     !strcmp(nm, "Point") || !strcmp(nm, "Size"))
                out->size = 8;
            else if (!strcmp(nm, "Rect"))
                out->size = 16;
            else
                out->size = 4;
        }
        if (sig_out && nm[0])
        {
            if (!strcmp(nm, "Guid")) snprintf(sig_out, sig_cap, "g16");
            else if (!strcmp(nm, "DateTime")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.DateTime;i8)");
            else if (!strcmp(nm, "TimeSpan")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.TimeSpan;i8)");
            else if (!strcmp(nm, "Point")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.Point;f4;f4)");
            else if (!strcmp(nm, "Size")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.Size;f4;f4)");
            else if (!strcmp(nm, "Rect")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.Rect;f4;f4;f4;f4)");
            else if (!strcmp(nm, "EventRegistrationToken")) snprintf(sig_out, sig_cap, "struct(Windows.Foundation.EventRegistrationToken;i8)");
            else if (ns[0]) snprintf(sig_out, sig_cap, "enum(%s.%s;i4)", ns, nm);
            else snprintf(sig_out, sig_cap, "enum(%s;i4)", nm);
        }
        break;
    }
    case 0x12: /* CLASS / INTERFACE */
    {
        UINT32 tok = wm_read_cu(b, len, pos);
        UINT32 tag = tok & 3, idx = tok >> 2;
        const char *ns = "", *nm = "";
        char full[192] = "";
        out->kind = WPT_IFACE;
        out->size = sizeof(void *);
        out->iid = IID_IInspectable;
        if (tag == 0 && idx >= 1 && idx <= c->rc[0x02])
        {
            SIZE_T o = c->toff[0x02] + (SIZE_T)(idx - 1) * c->rs[0x02];
            nm = wm_str(c, wm_rd(c->data, o + 4, c->si));
            ns = wm_str(c, wm_rd(c->data, o + 4 + c->si, c->si));
            if (c->td_has_guid[idx])
                out->iid = c->td_guids[idx];
            else
                winrt_uni_lookup_name_iid(ns, nm, &out->iid);
        }
        else if (tag == 1 && idx >= 1 && idx <= c->rc[0x01])
        {
            SIZE_T o = c->toff[0x01] + (SIZE_T)(idx - 1) * c->rs[0x01];
            nm = wm_str(c, wm_rd(c->data, o + c->res_scope, c->si));
            ns = wm_str(c, wm_rd(c->data, o + c->res_scope + c->si, c->si));
            winrt_uni_lookup_name_iid(ns, nm, &out->iid);
        }
        if (ns[0] && nm[0]) snprintf(full, sizeof(full), "%s.%s", ns, nm);
        else if (nm[0]) snprintf(full, sizeof(full), "%s", nm);
        if (base_name_out && base_name_cap)
            snprintf(base_name_out, base_name_cap, "%s", full);
        if (sig_out)
        {
            if (!IsEqualIID(&out->iid, &IID_IInspectable) && !IsEqualIID(&out->iid, &GUID_NULL))
            {
                char gbuf[40];
                winrt_uni_fmt_guid(&out->iid, gbuf);
                if (full[0] && winrt_uni_is_runtimeclass(full))
                    snprintf(sig_out, sig_cap, "rc(%s;%s)", full, gbuf);
                else
                    snprintf(sig_out, sig_cap, "%s", gbuf);
            }
            else if (full[0])
                snprintf(sig_out, sig_cap, "cinterface(IInspectable)");
        }
        break;
    }
    case 0x15: /* GENERICINST */
    {
        struct winrt_param_desc base_d, args_d[4];
        char base_name[192] = "";
        char arg_sigs[4][256];
        UINT32 n, k;

        memset(&base_d, 0, sizeof(base_d));
        memset(args_d, 0, sizeof(args_d));
        memset(arg_sigs, 0, sizeof(arg_sigs));
        wm_parse_type_sig(c, b, len, pos, &base_d, NULL, 0, base_name, sizeof(base_name));
        n = wm_read_cu(b, len, pos);
        for (k = 0; k < n; k++)
        {
            if (k < 4)
                wm_parse_type_sig(c, b, len, pos, &args_d[k], arg_sigs[k], sizeof(arg_sigs[k]), NULL, 0);
            else
            {
                struct winrt_param_desc dummy;
                memset(&dummy, 0, sizeof(dummy));
                wm_parse_type_sig(c, b, len, pos, &dummy, NULL, 0, NULL, 0);
            }
        }
        out->kind = WPT_IFACE;
        out->size = sizeof(void *);
        out->iid = IID_IInspectable;

        if (!strcmp(base_name, "Windows.Foundation.IAsyncOperation`1") && n == 1 && arg_sigs[0][0])
        {
            char op_sig[512], h_sig[512];
            IID op_piid, h_piid;
            struct winrt_iface_meta m;

            snprintf(op_sig, sizeof(op_sig), "pinterface({9fc2b0bb-e446-44e2-aa61-9cab8f636af2};%s)", arg_sigs[0]);
            snprintf(h_sig, sizeof(h_sig), "pinterface({fcdcf02c-e5d8-4478-915a-4d90b74b83a5};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(op_sig, &op_piid);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            out->iid = op_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", op_sig);

            /* Register AsyncOperationCompletedHandler<T> delegate */
            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = op_piid;
                m.methods[0].params[1].kind = WPT_SCALAR; m.methods[0].params[1].size = 4;
                winrt_uni_add_iface(&m);
            }

            /* Register IAsyncOperation<T> */
            memset(&m, 0, sizeof(m));
            m.iid = op_piid;
            m.is_async_op = TRUE;
            snprintf(m.name, sizeof(m.name), "IAsyncOperation<...>");
            m.method_count = 3;
            if ((m.methods = calloc(3, sizeof(*m.methods))))
            {
                /* [0] put_Completed([in] handler) */
                lstrcpynA(m.methods[0].name, "put_Completed", sizeof(m.methods[0].name));
                m.methods[0].param_count = 1;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = h_piid;
                /* [1] get_Completed([out] handler) */
                lstrcpynA(m.methods[1].name, "get_Completed", sizeof(m.methods[1].name));
                m.methods[1].param_count = 1;
                m.methods[1].params[0].kind = WPT_IFACE; m.methods[1].params[0].is_out = TRUE; m.methods[1].params[0].size = sizeof(void *); m.methods[1].params[0].iid = h_piid;
                /* [2] GetResults([out] T) */
                lstrcpynA(m.methods[2].name, "GetResults", sizeof(m.methods[2].name));
                m.methods[2].param_count = 1;
                m.methods[2].params[0] = args_d[0];
                m.methods[2].params[0].is_out = TRUE;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.EventHandler`1") && n == 1 && arg_sigs[0][0])
        {
            char h_sig[512];
            IID h_piid;
            struct winrt_iface_meta m;

            snprintf(h_sig, sizeof(h_sig), "pinterface({9de1c535-6ae1-11e0-84e1-18a905bcc53f};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            out->iid = h_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", h_sig);

            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = IID_IInspectable;
                m.methods[0].params[1] = args_d[0];
                m.methods[0].params[1].is_out = FALSE;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.TypedEventHandler`2") && n == 2 && arg_sigs[0][0] && arg_sigs[1][0])
        {
            char h_sig[512];
            IID h_piid;
            struct winrt_iface_meta m;

            snprintf(h_sig, sizeof(h_sig), "pinterface({9de1c534-6ae1-11e0-84e1-18a905bcc53f};%s;%s)", arg_sigs[0], arg_sigs[1]);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            out->iid = h_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", h_sig);

            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0] = args_d[0]; m.methods[0].params[0].is_out = FALSE;
                m.methods[0].params[1] = args_d[1]; m.methods[0].params[1].is_out = FALSE;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.Collections.IVectorView`1") && n == 1 && arg_sigs[0][0])
        {
            char v_sig[512];
            IID v_piid;
            struct winrt_iface_meta m;

            snprintf(v_sig, sizeof(v_sig), "pinterface({bbe1fa4c-b0e3-4583-baef-1f1b2e483e56};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(v_sig, &v_piid);
            out->iid = v_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", v_sig);

            memset(&m, 0, sizeof(m));
            m.iid = v_piid;
            m.method_count = 3;
            if ((m.methods = calloc(3, sizeof(*m.methods))))
            {
                /* [0] GetAt([in] u4, [out] T) */
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_SCALAR; m.methods[0].params[0].size = 4;
                m.methods[0].params[1] = args_d[0]; m.methods[0].params[1].is_out = TRUE;
                /* [1] get_Size([out] u4) */
                m.methods[1].param_count = 1;
                m.methods[1].params[0].kind = WPT_SCALAR; m.methods[1].params[0].is_out = TRUE; m.methods[1].params[0].size = 4;
                /* [2] IndexOf([in] T, [out] u4, [out] bool) */
                m.methods[2].param_count = 3;
                m.methods[2].params[0] = args_d[0]; m.methods[2].params[0].is_out = FALSE;
                m.methods[2].params[1].kind = WPT_SCALAR; m.methods[2].params[1].is_out = TRUE; m.methods[2].params[1].size = 4;
                m.methods[2].params[2].kind = WPT_SCALAR; m.methods[2].params[2].is_out = TRUE; m.methods[2].params[2].size = 1;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.Collections.VectorChangedEventHandler`1") && n == 1 && arg_sigs[0][0])
        {
            static const IID iid_vce = { 0x575933df, 0x34fe, 0x4480, { 0xaf, 0x15, 0x07, 0x69, 0x1f, 0x3d, 0x5d, 0x9b } };
            char h_sig[512], v_sig[512];
            IID h_piid, v_piid;
            struct winrt_iface_meta m;

            snprintf(h_sig, sizeof(h_sig), "pinterface({0c051752-9fbf-4c70-aa0c-0e4c82d9a761};%s)", arg_sigs[0]);
            snprintf(v_sig, sizeof(v_sig), "pinterface({5917eb53-50b4-4a0d-b309-65862b3f1dbc};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            winrt_uni_piid_from_sig(v_sig, &v_piid);
            out->iid = h_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", h_sig);

            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = v_piid;
                m.methods[0].params[1].kind = WPT_IFACE; m.methods[0].params[1].size = sizeof(void *); m.methods[0].params[1].iid = iid_vce;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.Collections.IObservableVector`1") && n == 1 && arg_sigs[0][0])
        {
            static const IID iid_vce = { 0x575933df, 0x34fe, 0x4480, { 0xaf, 0x15, 0x07, 0x69, 0x1f, 0x3d, 0x5d, 0x9b } };
            char h_sig[512], v_sig[512];
            IID h_piid, v_piid;
            struct winrt_iface_meta m;

            snprintf(h_sig, sizeof(h_sig), "pinterface({0c051752-9fbf-4c70-aa0c-0e4c82d9a761};%s)", arg_sigs[0]);
            snprintf(v_sig, sizeof(v_sig), "pinterface({5917eb53-50b4-4a0d-b309-65862b3f1dbc};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            winrt_uni_piid_from_sig(v_sig, &v_piid);
            out->iid = v_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", v_sig);

            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = v_piid;
                m.methods[0].params[1].kind = WPT_IFACE; m.methods[0].params[1].size = sizeof(void *); m.methods[0].params[1].iid = iid_vce;
                winrt_uni_add_iface(&m);
            }

            memset(&m, 0, sizeof(m));
            m.iid = v_piid;
            m.method_count = 2;
            if ((m.methods = calloc(2, sizeof(*m.methods))))
            {
                /* [0] add_VectorChanged([in] handler, [out] EventRegistrationToken) */
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = h_piid;
                m.methods[0].params[1].kind = WPT_SCALAR; m.methods[0].params[1].is_out = TRUE; m.methods[0].params[1].size = 8;
                /* [1] remove_VectorChanged([in] EventRegistrationToken) */
                m.methods[1].param_count = 1;
                m.methods[1].params[0].kind = WPT_SCALAR; m.methods[1].params[0].size = 8;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.Collections.MapChangedEventHandler`2") && n == 2 && arg_sigs[0][0] && arg_sigs[1][0])
        {
            char h_sig[512], map_sig[512], arg_sig[512];
            IID h_piid, map_piid, arg_piid;
            struct winrt_iface_meta m;

            snprintf(h_sig, sizeof(h_sig), "pinterface({179517f3-94ee-41f8-bddc-768a895544f3};%s;%s)", arg_sigs[0], arg_sigs[1]);
            snprintf(map_sig, sizeof(map_sig), "pinterface({65df2bf5-bf39-41b5-8ceb-28460b0f6c53};%s;%s)", arg_sigs[0], arg_sigs[1]);
            snprintf(arg_sig, sizeof(arg_sig), "pinterface({9939f4df-050a-4c0f-aa60-77075f9c4777};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(h_sig, &h_piid);
            winrt_uni_piid_from_sig(map_sig, &map_piid);
            winrt_uni_piid_from_sig(arg_sig, &arg_piid);
            out->iid = h_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", h_sig);

            memset(&m, 0, sizeof(m));
            m.iid = h_piid;
            m.is_delegate = TRUE;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 2;
                m.methods[0].params[0].kind = WPT_IFACE; m.methods[0].params[0].size = sizeof(void *); m.methods[0].params[0].iid = map_piid;
                m.methods[0].params[1].kind = WPT_IFACE; m.methods[0].params[1].size = sizeof(void *); m.methods[0].params[1].iid = arg_piid;
                winrt_uni_add_iface(&m);
            }
        }
        else if (!strcmp(base_name, "Windows.Foundation.IReference`1") && n == 1 && arg_sigs[0][0])
        {
            char r_sig[512];
            IID r_piid;
            struct winrt_iface_meta m;

            snprintf(r_sig, sizeof(r_sig), "pinterface({61c17706-2d65-11e0-9ae8-d48564015472};%s)", arg_sigs[0]);
            winrt_uni_piid_from_sig(r_sig, &r_piid);
            out->iid = r_piid;
            if (sig_out) snprintf(sig_out, sig_cap, "%s", r_sig);

            memset(&m, 0, sizeof(m));
            m.iid = r_piid;
            m.method_count = 1;
            if ((m.methods = calloc(1, sizeof(*m.methods))))
            {
                m.methods[0].param_count = 1;
                m.methods[0].params[0] = args_d[0]; m.methods[0].params[0].is_out = TRUE;
                winrt_uni_add_iface(&m);
            }
        }
        break;
    }
    case 0x1c: /* OBJECT */
        out->kind = WPT_IFACE;
        out->size = sizeof(void *);
        out->iid = IID_IInspectable;
        if (sig_out) snprintf(sig_out, sig_cap, "cinterface(IInspectable)");
        break;
    case 0x1d: /* SZARRAY */
    {
        struct winrt_param_desc elem;
        memset(&elem, 0, sizeof(elem));
        wm_parse_type_sig(c, b, len, pos, &elem, NULL, 0, NULL, 0);
        out->kind = WPT_SCALAR;
        out->size = sizeof(void *);
        out->elem_size = elem.size ? elem.size : sizeof(void *);
        out->is_array = TRUE;
        break;
    }
    default:
        out->kind = WPT_SCALAR;
        out->size = sizeof(void *);
        break;
    }
}

static void wm_parse_type(const struct wm_ctx *c, const BYTE *b, SIZE_T len, SIZE_T *pos,
                          struct winrt_param_desc *out)
{
    wm_parse_type_sig(c, b, len, pos, out, NULL, 0, NULL, 0);
}

static UINT32 wm_field_size(const struct wm_ctx *c, const BYTE *sig, SIZE_T len)
{
    struct winrt_param_desc d;
    SIZE_T pos = 1; /* skip FIELD calling conv 0x06 */
    if (!sig || len < 2) return 4;
    memset(&d, 0, sizeof(d));
    wm_parse_type(c, sig, len, &pos, &d);
    return d.size ? d.size : 4;
}

static void winmd_parse_buffer(const BYTE *data, SIZE_T size, BOOL names_only)
{
    struct wm_ctx c;
    UINT32 pe_off, opt_off, dd_off, cli_rva, md_rva, ver_len;
    UINT16 num_sec, opt_sz, magic, nstreams;
    SIZE_T cli_off = 0, md_off = 0, pos, t_off = 0;
    BYTE hs;
    UINT64 valid;
    int tid;
    UINT32 i;
    BOOL *guid_mref = NULL, *def_mref = NULL;

    memset(&c, 0, sizeof(c));
    c.data = data;
    c.size = size;

    if (size < 0x100 || data[0] != 'M' || data[1] != 'Z') return;
    pe_off = wm_u32(data, 0x3c);
    if (pe_off + 0x18 > size || memcmp(data + pe_off, "PE\0\0", 4)) return;
    num_sec = wm_u16(data, pe_off + 6);
    opt_sz = wm_u16(data, pe_off + 20);
    opt_off = pe_off + 24;
    if (opt_off + opt_sz + (SIZE_T)num_sec * 40 > size) return;
    magic = wm_u16(data, opt_off);
    dd_off = opt_off + (magic == 0x20b ? 112 : 96);
    if (dd_off + 15 * 8 > size) return;
    cli_rva = wm_u32(data, dd_off + 14 * 8);
    if (!cli_rva) return;

    /* RVA -> file offset helper */
    for (i = 0; i < num_sec; i++)
    {
        SIZE_T so = opt_off + opt_sz + (SIZE_T)i * 40;
        UINT32 vsz = wm_u32(data, so + 8), va = wm_u32(data, so + 12);
        UINT32 rsz = wm_u32(data, so + 16), rptr = wm_u32(data, so + 20);
        UINT32 span = max(vsz, rsz);
        if (cli_rva >= va && cli_rva < va + span) { cli_off = rptr + (cli_rva - va); break; }
    }
    if (!cli_off || cli_off + 16 > size) return;
    md_rva = wm_u32(data, cli_off + 8);
    for (i = 0; i < num_sec; i++)
    {
        SIZE_T so = opt_off + opt_sz + (SIZE_T)i * 40;
        UINT32 vsz = wm_u32(data, so + 8), va = wm_u32(data, so + 12);
        UINT32 rsz = wm_u32(data, so + 16), rptr = wm_u32(data, so + 20);
        UINT32 span = max(vsz, rsz);
        if (md_rva >= va && md_rva < va + span) { md_off = rptr + (md_rva - va); break; }
    }
    if (!md_off || md_off + 20 > size || memcmp(data + md_off, "BSJB", 4)) return;

    ver_len = wm_u32(data, md_off + 12);
    pos = (md_off + 16 + ver_len + 3) & ~(SIZE_T)3;
    if (pos + 4 > size) return;
    nstreams = wm_u16(data, pos + 2);
    pos += 4;
    for (i = 0; i < nstreams && pos + 8 < size; i++)
    {
        UINT32 soff = wm_u32(data, pos), ssz = wm_u32(data, pos + 4);
        const char *sname = (const char *)(data + pos + 8);
        SIZE_T slen = 0;
        pos += 8;
        while (pos + slen < size && sname[slen]) slen++;
        pos = (pos + slen + 4) & ~(SIZE_T)3;
        if (md_off + soff + ssz > size) continue;
        if (!strcmp(sname, "#Strings")) { c.str_off = md_off + soff; c.str_sz = ssz; }
        else if (!strcmp(sname, "#Blob")) { c.blob_off = md_off + soff; c.blob_sz = ssz; }
        else if (!strcmp(sname, "#~")) { t_off = md_off + soff; }
    }
    if (!t_off || !c.str_off || !c.blob_off || t_off + 24 > size) return;

    hs = data[t_off + 6];
    c.si = (hs & 1) ? 4 : 2;
    c.gi = (hs & 2) ? 4 : 2;
    c.bi = (hs & 4) ? 4 : 2;
    valid = wm_u64(data, t_off + 8);
    pos = t_off + 24;
    for (tid = 0; tid < 64; tid++)
    {
        if (valid & ((UINT64)1 << tid))
        {
            if (pos + 4 > size) return;
            c.rc[tid] = wm_u32(data, pos);
            pos += 4;
        }
    }
    if (!c.rc[0x02] || !c.rc[0x06]) return;

    {
        static const int tdor_t[] = {0x02, 0x01, 0x1b};
        static const int hc_t[] = {0x06,0x04,0x01,0x02,0x08,0x09,0x0a,0x00,0x0e,0x17,0x14,0x11,0x1a,0x1b,0x20,0x23,0x26,0x27,0x28};
        static const int cat_t[] = {0x06, 0x0a};
        static const int hcon_t[] = {0x04, 0x08, 0x17};
        static const int rs_t[] = {0x00, 0x1a, 0x23, 0x01};
        static const int mrp_t[] = {0x02, 0x01, 0x1a, 0x06, 0x1b};
        static const int hsem_t[] = {0x14, 0x17};
        static const int mdr_t[] = {0x06, 0x0a};
        static const int mfwd_t[] = {0x04, 0x06};
        static const int impl_t[] = {0x26, 0x23, 0x27};
        static const int hdec_t[] = {0x02, 0x06, 0x20};
        static const int hfm_t[] = {0x04, 0x08};
        static const int torm_t[] = {0x02, 0x06};
        UINT32 hcon = wm_csz(&c, hcon_t, ARRAY_SIZE(hcon_t), 2);
        UINT32 hsem = wm_csz(&c, hsem_t, ARRAY_SIZE(hsem_t), 1);
        UINT32 mdr = wm_csz(&c, mdr_t, ARRAY_SIZE(mdr_t), 1);
        UINT32 mfwd = wm_csz(&c, mfwd_t, ARRAY_SIZE(mfwd_t), 1);
        UINT32 ic = wm_csz(&c, impl_t, ARRAY_SIZE(impl_t), 2);
        UINT32 hdec = wm_csz(&c, hdec_t, ARRAY_SIZE(hdec_t), 2);
        UINT32 hfm = wm_csz(&c, hfm_t, ARRAY_SIZE(hfm_t), 1);
        UINT32 torm = wm_csz(&c, torm_t, ARRAY_SIZE(torm_t), 1);

        c.tdor = wm_csz(&c, tdor_t, ARRAY_SIZE(tdor_t), 2);
        c.hc = wm_csz(&c, hc_t, ARRAY_SIZE(hc_t), 5);
        c.catype = wm_csz(&c, cat_t, ARRAY_SIZE(cat_t), 3);
        c.res_scope = wm_csz(&c, rs_t, ARRAY_SIZE(rs_t), 2);
        c.mref_parent = wm_csz(&c, mrp_t, ARRAY_SIZE(mrp_t), 3);

        c.rs[0x00] = 2 + c.si + c.gi * 3;
        c.rs[0x01] = c.res_scope + c.si * 2;
        c.rs[0x02] = 4 + c.si * 2 + c.tdor + wm_tsz(&c, 0x04) + wm_tsz(&c, 0x06);
        c.rs[0x04] = 2 + c.si + c.bi;
        c.rs[0x06] = 4 + 2 + 2 + c.si + c.bi + wm_tsz(&c, 0x08);
        c.rs[0x08] = 2 + 2 + c.si;
        c.rs[0x09] = wm_tsz(&c, 0x02) + c.tdor;
        c.rs[0x0a] = c.mref_parent + c.si + c.bi;
        c.rs[0x0b] = 2 + hcon + c.bi;
        c.rs[0x0c] = c.hc + c.catype + c.bi;
        c.rs[0x0d] = hfm + c.bi;
        c.rs[0x0e] = 2 + hdec + c.bi;
        c.rs[0x0f] = 2 + 4 + wm_tsz(&c, 0x02);
        c.rs[0x10] = 4 + wm_tsz(&c, 0x04);
        c.rs[0x11] = c.bi;
        c.rs[0x12] = wm_tsz(&c, 0x02) + wm_tsz(&c, 0x14);
        c.rs[0x14] = 2 + c.si + c.tdor;
        c.rs[0x15] = wm_tsz(&c, 0x02) + wm_tsz(&c, 0x17);
        c.rs[0x17] = 2 + c.si + c.bi;
        c.rs[0x18] = 2 + wm_tsz(&c, 0x06) + hsem;
        c.rs[0x19] = wm_tsz(&c, 0x02) + mdr * 2;
        c.rs[0x1a] = c.si;
        c.rs[0x1b] = c.bi;
        c.rs[0x1c] = 2 + mfwd + c.si + wm_tsz(&c, 0x1a);
        c.rs[0x1d] = 4 + wm_tsz(&c, 0x04);
        c.rs[0x20] = 4 + 8 + 4 + c.bi + c.si * 2;
        c.rs[0x23] = 8 + 4 + c.bi + c.si * 2 + c.bi;
        c.rs[0x26] = 4 + c.si + c.bi;
        c.rs[0x27] = 4 + 4 + c.si * 2 + ic;
        c.rs[0x28] = 4 + 4 + c.si + ic;
        c.rs[0x29] = wm_tsz(&c, 0x02) * 2;
        c.rs[0x2a] = 2 + 2 + torm + c.si;
        c.rs[0x2b] = mdr + c.bi;
        c.rs[0x2c] = wm_tsz(&c, 0x2a) + c.tdor;
    }

    for (tid = 0; tid < 64; tid++)
    {
        if (c.rc[tid])
        {
            if (!c.rs[tid] || pos + (SIZE_T)c.rc[tid] * c.rs[tid] > size) return;
            c.toff[tid] = pos;
            pos += (SIZE_T)c.rc[tid] * c.rs[tid];
        }
    }

    c.td_guids = calloc(c.rc[0x02] + 1, sizeof(IID));
    c.td_has_guid = calloc(c.rc[0x02] + 1, sizeof(BOOL));
    c.td_vsize = calloc(c.rc[0x02] + 1, sizeof(UINT32));
    guid_mref = calloc(c.rc[0x0a] + 1, sizeof(BOOL));
    def_mref = calloc(c.rc[0x0a] + 1, sizeof(BOOL));
    if (!c.td_guids || !c.td_has_guid || !c.td_vsize || !guid_mref || !def_mref)
        goto cleanup;

    /* Pass 1: Identify GuidAttribute and DefaultAttribute MemberRefs */
    for (i = 1; i <= c.rc[0x0a]; i++)
    {
        SIZE_T o = c.toff[0x0a] + (SIZE_T)(i - 1) * c.rs[0x0a];
        UINT32 par = wm_rd(data, o, c.mref_parent);
        if ((par & 7) == 1)
        {
            UINT32 tr = par >> 3;
            if (tr >= 1 && tr <= c.rc[0x01])
            {
                SIZE_T tro = c.toff[0x01] + (SIZE_T)(tr - 1) * c.rs[0x01];
                const char *nm = wm_str(&c, wm_rd(data, tro + c.res_scope, c.si));
                const char *ns = wm_str(&c, wm_rd(data, tro + c.res_scope + c.si, c.si));
                if (!strcmp(ns, "Windows.Foundation.Metadata"))
                {
                    if (!strcmp(nm, "GuidAttribute")) guid_mref[i] = TRUE;
                    else if (!strcmp(nm, "DefaultAttribute")) def_mref[i] = TRUE;
                }
            }
        }
    }

    /* Pass 2: Extract GuidAttribute on TypeDefs */
    for (i = 1; i <= c.rc[0x0c]; i++)
    {
        SIZE_T o = c.toff[0x0c] + (SIZE_T)(i - 1) * c.rs[0x0c];
        UINT32 par = wm_rd(data, o, c.hc);
        UINT32 ct = wm_rd(data, o + c.hc, c.catype);
        UINT32 val = wm_rd(data, o + c.hc + c.catype, c.bi);
        if ((par & 0x1f) == 3 && (ct & 7) == 3 && (ct >> 3) <= c.rc[0x0a] && guid_mref[ct >> 3])
        {
            UINT32 td = par >> 5;
            SIZE_T blen = 0;
            const BYTE *b = wm_blob(&c, val, &blen);
            if (td >= 1 && td <= c.rc[0x02] && b && blen >= 18)
            {
                IID g;
                g.Data1 = wm_u32(b, 2);
                g.Data2 = wm_u16(b, 6);
                g.Data3 = wm_u16(b, 8);
                memcpy(g.Data4, b + 10, 8);
                c.td_guids[td] = g;
                c.td_has_guid[td] = TRUE;
                if (names_only)
                {
                    SIZE_T tdo = c.toff[0x02] + (SIZE_T)(td - 1) * c.rs[0x02];
                    const char *nm = wm_str(&c, wm_rd(data, tdo + 4, c.si));
                    const char *ns = wm_str(&c, wm_rd(data, tdo + 4 + c.si, c.si));
                    winrt_uni_add_name_iid(ns, nm, &g);
                }
            }
        }
    }

    /* Pass 3: Resolve runtimeclass default interface GUIDs via InterfaceImpl + DefaultAttribute */
    if (c.rc[0x09] && names_only)
    {
        for (i = 1; i <= c.rc[0x0c]; i++)
        {
            SIZE_T o = c.toff[0x0c] + (SIZE_T)(i - 1) * c.rs[0x0c];
            UINT32 par = wm_rd(data, o, c.hc);
            UINT32 ct = wm_rd(data, o + c.hc, c.catype);
            if ((par & 0x1f) == 5 && (ct & 7) == 3 && (ct >> 3) <= c.rc[0x0a] && def_mref[ct >> 3])
            {
                UINT32 ii = par >> 5;
                if (ii >= 1 && ii <= c.rc[0x09])
                {
                    SIZE_T iio = c.toff[0x09] + (SIZE_T)(ii - 1) * c.rs[0x09];
                    UINT32 cls = wm_rd(data, iio, wm_tsz(&c, 0x02));
                    UINT32 itok = wm_rd(data, iio + wm_tsz(&c, 0x02), c.tdor);
                    if (cls >= 1 && cls <= c.rc[0x02])
                    {
                        SIZE_T clso = c.toff[0x02] + (SIZE_T)(cls - 1) * c.rs[0x02];
                        const char *cnm = wm_str(&c, wm_rd(data, clso + 4, c.si));
                        const char *cns = wm_str(&c, wm_rd(data, clso + 4 + c.si, c.si));
                        if ((itok & 3) == 0 && (itok >> 2) >= 1 && (itok >> 2) <= c.rc[0x02])
                        {
                            SIZE_T io = c.toff[0x02] + (SIZE_T)((itok >> 2) - 1) * c.rs[0x02];
                            const char *inm = wm_str(&c, wm_rd(data, io + 4, c.si));
                            const char *ins = wm_str(&c, wm_rd(data, io + 4 + c.si, c.si));
                            winrt_uni_add_clsdef(cns, cnm, ins, inm);
                        }
                        else if ((itok & 3) == 1 && (itok >> 2) >= 1 && (itok >> 2) <= c.rc[0x01])
                        {
                            SIZE_T tro = c.toff[0x01] + (SIZE_T)((itok >> 2) - 1) * c.rs[0x01];
                            const char *inm = wm_str(&c, wm_rd(data, tro + c.res_scope, c.si));
                            const char *ins = wm_str(&c, wm_rd(data, tro + c.res_scope + c.si, c.si));
                            winrt_uni_add_clsdef(cns, cnm, ins, inm);
                        }
                    }
                }
            }
        }
    }

    if (names_only) goto cleanup;

    /* Pass 4: Compute ValueType sizes (2 passes for nested structs) */
    for (tid = 0; tid < 2; tid++)
    {
        for (i = 1; i <= c.rc[0x02]; i++)
        {
            SIZE_T o = c.toff[0x02] + (SIZE_T)(i - 1) * c.rs[0x02];
            UINT32 ext = wm_rd(data, o + 4 + c.si * 2, c.tdor);
            if ((ext & 3) == 1 && (ext >> 2) >= 1 && (ext >> 2) <= c.rc[0x01])
            {
                SIZE_T tro = c.toff[0x01] + (SIZE_T)((ext >> 2) - 1) * c.rs[0x01];
                const char *bnm = wm_str(&c, wm_rd(data, tro + c.res_scope, c.si));
                if (!strcmp(bnm, "Enum"))
                    c.td_vsize[i] = 4;
                else if (!strcmp(bnm, "ValueType"))
                {
                    UINT32 fs = wm_rd(data, o + 4 + c.si * 2 + c.tdor, wm_tsz(&c, 0x04));
                    UINT32 fe = (i < c.rc[0x02])
                        ? wm_rd(data, c.toff[0x02] + (SIZE_T)i * c.rs[0x02] + 4 + c.si * 2 + c.tdor, wm_tsz(&c, 0x04))
                        : (c.rc[0x04] + 1);
                    UINT32 total = 0, max_al = 1, f;
                    for (f = fs; f < fe && f <= c.rc[0x04]; f++)
                    {
                        SIZE_T fo = c.toff[0x04] + (SIZE_T)(f - 1) * c.rs[0x04];
                        SIZE_T flen = 0;
                        const BYTE *fsig;
                        UINT32 fsz, al;
                        if (wm_u16(data, fo) & 0x0010) continue; /* skip fdStatic */
                        fsig = wm_blob(&c, wm_rd(data, fo + 2 + c.si, c.bi), &flen);
                        fsz = wm_field_size(&c, fsig, flen);
                        al = min(fsz, 8u);
                        if (al > max_al) max_al = al;
                        total = (total + al - 1) & ~(al - 1);
                        total += fsz;
                    }
                    total = (total + max_al - 1) & ~(max_al - 1);
                    c.td_vsize[i] = total ? total : 4;
                }
            }
        }
    }

    /* Pass 5: Register every interface and delegate TypeDef with GuidAttribute */
    for (i = 1; i <= c.rc[0x02]; i++)
    {
        SIZE_T o = c.toff[0x02] + (SIZE_T)(i - 1) * c.rs[0x02];
        UINT32 flags = wm_u32(data, o);
        UINT32 ms, me, mcount, m, out_m;
        BOOL is_delegate = FALSE;
        struct winrt_iface_meta im;

        if (!c.td_has_guid[i]) continue;
        if (!(flags & 0x20))
        {
            UINT32 ext = wm_rd(data, o + 4 + c.si * 2, c.tdor);
            if ((ext & 3) == 1 && (ext >> 2) >= 1 && (ext >> 2) <= c.rc[0x01])
            {
                SIZE_T tro = c.toff[0x01] + (SIZE_T)((ext >> 2) - 1) * c.rs[0x01];
                const char *bnm = wm_str(&c, wm_rd(data, tro + c.res_scope, c.si));
                if (!strcmp(bnm, "MulticastDelegate"))
                    is_delegate = TRUE;
            }
            if (!is_delegate) continue;
        }
        ms = wm_rd(data, o + 4 + c.si * 2 + c.tdor + wm_tsz(&c, 0x04), wm_tsz(&c, 0x06));
        me = (i < c.rc[0x02])
            ? wm_rd(data, c.toff[0x02] + (SIZE_T)i * c.rs[0x02] + 4 + c.si * 2 + c.tdor + wm_tsz(&c, 0x04), wm_tsz(&c, 0x06))
            : (c.rc[0x06] + 1);
        if (me < ms) continue;
        mcount = me - ms;
        if (mcount > CLRHOST_MAX_METHODS) mcount = CLRHOST_MAX_METHODS;

        memset(&im, 0, sizeof(im));
        im.iid = c.td_guids[i];
        {
            const char *inm = wm_str(&c, wm_rd(data, o + 4, c.si));
            const char *ins = wm_str(&c, wm_rd(data, o + 4 + c.si, c.si));
            if (ins[0]) snprintf(im.name, sizeof(im.name), "%s.%s", ins, inm);
            else snprintf(im.name, sizeof(im.name), "%s", inm);
        }
        im.is_delegate = is_delegate;
        im.method_count = is_delegate ? 1 : mcount;
        im.methods = calloc(max(im.method_count, 1u), sizeof(*im.methods));
        if (!im.methods) continue;

        out_m = 0;
        for (m = 0; m < mcount; m++)
        {
            UINT32 mid = ms + m;
            SIZE_T mo = c.toff[0x06] + (SIZE_T)(mid - 1) * c.rs[0x06];
            SIZE_T slen = 0, spos = 1;
            const char *mname = wm_str(&c, wm_rd(data, mo + 8, c.si));
            const BYTE *sig = wm_blob(&c, wm_rd(data, mo + 8 + c.si, c.bi), &slen);
            UINT32 ps = wm_rd(data, mo + 8 + c.si + c.bi, wm_tsz(&c, 0x08));
            UINT32 pe = (mid < c.rc[0x06])
                ? wm_rd(data, c.toff[0x06] + (SIZE_T)mid * c.rs[0x06] + 8 + c.si + c.bi, wm_tsz(&c, 0x08))
                : (c.rc[0x08] + 1);
            struct winrt_param_desc ret_d;
            UINT32 pc, k, out_idx = 0;

            if (is_delegate && strcmp(mname, "Invoke")) continue;
            if (out_m >= im.method_count) break;

            lstrcpynA(im.methods[out_m].name, mname, sizeof(im.methods[out_m].name));
            if (!sig || slen < 3) { out_m++; continue; }
            pc = wm_read_cu(sig, slen, &spos);
            memset(&ret_d, 0, sizeof(ret_d));
            wm_parse_type(&c, sig, slen, &spos, &ret_d);

            for (k = 0; k < pc; k++)
            {
                struct winrt_param_desc pd;
                UINT32 prow;
                memset(&pd, 0, sizeof(pd));
                wm_parse_type(&c, sig, slen, &spos, &pd);
                for (prow = ps; prow < pe && prow <= c.rc[0x08]; prow++)
                {
                    SIZE_T po = c.toff[0x08] + (SIZE_T)(prow - 1) * c.rs[0x08];
                    UINT16 pflags = wm_u16(data, po);
                    UINT16 pseq = wm_u16(data, po + 2);
                    if (pseq == k + 1 && (pflags & 0x0002))
                        pd.is_out = TRUE;
                }
                if (pd.is_array)
                {
                    struct winrt_param_desc len_p = { WPT_SCALAR, pd.is_out, FALSE, 4, 0, {0} };
                    if (out_idx < CLRHOST_MAX_PARAMS) im.methods[out_m].params[out_idx++] = len_p;
                    if (out_idx < CLRHOST_MAX_PARAMS) im.methods[out_m].params[out_idx++] = pd;
                }
                else if (out_idx < CLRHOST_MAX_PARAMS)
                    im.methods[out_m].params[out_idx++] = pd;
            }
            if (ret_d.size != 0)
            {
                ret_d.is_out = TRUE;
                if (ret_d.is_array)
                {
                    struct winrt_param_desc len_p = { WPT_SCALAR, TRUE, FALSE, 4, 0, {0} };
                    if (out_idx < CLRHOST_MAX_PARAMS) im.methods[out_m].params[out_idx++] = len_p;
                    if (out_idx < CLRHOST_MAX_PARAMS) im.methods[out_m].params[out_idx++] = ret_d;
                }
                else if (out_idx < CLRHOST_MAX_PARAMS)
                    im.methods[out_m].params[out_idx++] = ret_d;
            }
            im.methods[out_m].param_count = out_idx;
            out_m++;
        }
        if (is_delegate && !out_m)
        {
            free(im.methods);
            continue;
        }
        winrt_uni_add_iface(&im);
    }

cleanup:
    free(c.td_guids);
    free(c.td_has_guid);
    free(c.td_vsize);
    free(guid_mref);
    free(def_mref);
}

static void winmd_scan_directory(const WCHAR *dir, BOOL names_only)
{
    WCHAR pattern[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hfind;

    if (wcslen(dir) + 10 >= MAX_PATH) return;
    swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\*.winmd", dir);
    hfind = FindFirstFileW(pattern, &fd);
    if (hfind == INVALID_HANDLE_VALUE) return;

    do
    {
        HANDLE hf;
        LARGE_INTEGER fsz;
        BYTE *buf;
        DWORD rd = 0;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (wcslen(dir) + 1 + wcslen(fd.cFileName) >= MAX_PATH) continue;
        swprintf(path, ARRAY_SIZE(path), L"%s\\%s", dir, fd.cFileName);
        hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (hf == INVALID_HANDLE_VALUE) continue;
        if (GetFileSizeEx(hf, &fsz) && fsz.QuadPart > 0 && fsz.QuadPart < 32 * 1024 * 1024)
        {
            buf = malloc((SIZE_T)fsz.QuadPart);
            if (buf)
            {
                if (ReadFile(hf, buf, (DWORD)fsz.QuadPart, &rd, NULL) && rd == (DWORD)fsz.QuadPart)
                    winmd_parse_buffer(buf, rd, names_only);
                free(buf);
            }
        }
        CloseHandle(hf);
    } while (FindNextFileW(hfind, &fd));

    FindClose(hfind);
}

static void winrt_uni_register_builtins(void)
{
    static const IID iid_closable = { 0x30d5a829, 0x7fa4, 0x4026, { 0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e } };
    static const IID iid_async_info = { 0x00000036, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
    static const IID iid_async_action = { 0x5a648006, 0x843a, 0x4da9, { 0x86, 0x5b, 0x9d, 0x26, 0xe5, 0xdf, 0xad, 0x7b } };
    static const IID iid_async_action_handler = { 0xa4ed5c81, 0x76c9, 0x40bd, { 0x8b, 0xe6, 0xb1, 0xd9, 0x0f, 0xb2, 0x0a, 0xe7 } };
    struct winrt_iface_meta im;

    winrt_uni_add_name_iid("Windows.Foundation", "IClosable", &iid_closable);
    winrt_uni_add_name_iid("Windows.Foundation", "IAsyncInfo", &iid_async_info);
    winrt_uni_add_name_iid("Windows.Foundation", "IAsyncAction", &iid_async_action);
    winrt_uni_add_name_iid("Windows.Foundation", "AsyncActionCompletedHandler", &iid_async_action_handler);

    /* IClosable: Close() */
    memset(&im, 0, sizeof(im));
    im.iid = iid_closable;
    im.method_count = 1;
    im.methods = calloc(1, sizeof(*im.methods));
    if (im.methods) winrt_uni_add_iface(&im);

    /* IAsyncInfo: get_Id(u4*), get_Status(u4*), get_ErrorCode(i4*), Cancel(), Close() */
    memset(&im, 0, sizeof(im));
    im.iid = iid_async_info;
    im.method_count = 5;
    im.methods = calloc(5, sizeof(*im.methods));
    if (im.methods)
    {
        im.methods[0].param_count = 1; im.methods[0].params[0].kind = WPT_SCALAR; im.methods[0].params[0].size = 4; im.methods[0].params[0].is_out = TRUE;
        im.methods[1].param_count = 1; im.methods[1].params[0].kind = WPT_SCALAR; im.methods[1].params[0].size = 4; im.methods[1].params[0].is_out = TRUE;
        im.methods[2].param_count = 1; im.methods[2].params[0].kind = WPT_SCALAR; im.methods[2].params[0].size = 4; im.methods[2].params[0].is_out = TRUE;
        winrt_uni_add_iface(&im);
    }

    /* IAsyncAction: put_Completed(AsyncActionCompletedHandler*), get_Completed(AsyncActionCompletedHandler**), GetResults() */
    memset(&im, 0, sizeof(im));
    im.iid = iid_async_action;
    im.is_async_op = TRUE;
    lstrcpynA(im.name, "Windows.Foundation.IAsyncAction", sizeof(im.name));
    im.method_count = 3;
    im.methods = calloc(3, sizeof(*im.methods));
    if (im.methods)
    {
        lstrcpynA(im.methods[0].name, "put_Completed", sizeof(im.methods[0].name));
        im.methods[0].param_count = 1; im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = iid_async_action_handler;
        lstrcpynA(im.methods[1].name, "get_Completed", sizeof(im.methods[1].name));
        im.methods[1].param_count = 1; im.methods[1].params[0].kind = WPT_IFACE; im.methods[1].params[0].size = sizeof(void *); im.methods[1].params[0].iid = iid_async_action_handler; im.methods[1].params[0].is_out = TRUE;
        lstrcpynA(im.methods[2].name, "GetResults", sizeof(im.methods[2].name));
        winrt_uni_add_iface(&im);
    }

    /* AsyncActionCompletedHandler (delegate, slot 3): Invoke(IAsyncAction*, AsyncStatus) */
    memset(&im, 0, sizeof(im));
    im.iid = iid_async_action_handler;
    im.is_delegate = TRUE;
    im.method_count = 1;
    im.methods = calloc(1, sizeof(*im.methods));
    if (im.methods)
    {
        im.methods[0].param_count = 2;
        im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = iid_async_action;
        im.methods[0].params[1].kind = WPT_SCALAR; im.methods[0].params[1].size = 4;
        winrt_uni_add_iface(&im);
    }

    /* VectorChangedEventHandler<IInspectable> ({b423a801-d35e-56b9-813b-00889536cb98}) */
    {
        static const IID iid_vce = { 0x575933df, 0x34fe, 0x4480, { 0xaf, 0x15, 0x07, 0x69, 0x1f, 0x3d, 0x5d, 0x9b } };
        static const IID iid_obs_vec_obj = { 0x7b81c56a, 0x0985, 0x518d, { 0xba, 0xa9, 0x0d, 0xa9, 0xae, 0x00, 0x9f, 0x65 } };
        static const IID iid_vec_chg_obj = { 0xb423a801, 0xd35e, 0x56b9, { 0x81, 0x3b, 0x00, 0x88, 0x95, 0x36, 0xcb, 0x98 } };
        static const IID iid_ev_obj = { 0xc50898f6, 0xc536, 0x5f47, { 0x85, 0x83, 0x8b, 0x2c, 0x24, 0x38, 0xa1, 0x3b } };
        static const IID iid_tev_obj = { 0xc7e65ce2, 0xfad5, 0x5e3b, { 0x9c, 0x58, 0x18, 0x6c, 0xa8, 0xc1, 0xdd, 0x57 } };
        static const IID iid_map_chg_str_obj = { 0x24f981e5, 0xddca, 0x538d, { 0xaa, 0xda, 0xa5, 0x99, 0x06, 0x08, 0x4c, 0xf1 } };

        memset(&im, 0, sizeof(im));
        im.iid = iid_vec_chg_obj;
        im.is_delegate = TRUE;
        im.method_count = 1;
        if ((im.methods = calloc(1, sizeof(*im.methods))))
        {
            im.methods[0].param_count = 2;
            im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = iid_obs_vec_obj;
            im.methods[0].params[1].kind = WPT_IFACE; im.methods[0].params[1].size = sizeof(void *); im.methods[0].params[1].iid = iid_vce;
            winrt_uni_add_iface(&im);
        }

        memset(&im, 0, sizeof(im));
        im.iid = iid_obs_vec_obj;
        im.method_count = 2;
        if ((im.methods = calloc(2, sizeof(*im.methods))))
        {
            im.methods[0].param_count = 2;
            im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = iid_vec_chg_obj;
            im.methods[0].params[1].kind = WPT_SCALAR; im.methods[0].params[1].is_out = TRUE; im.methods[0].params[1].size = 8;
            im.methods[1].param_count = 1;
            im.methods[1].params[0].kind = WPT_SCALAR; im.methods[1].params[0].size = 8;
            winrt_uni_add_iface(&im);
        }

        memset(&im, 0, sizeof(im));
        im.iid = iid_ev_obj;
        im.is_delegate = TRUE;
        im.method_count = 1;
        if ((im.methods = calloc(1, sizeof(*im.methods))))
        {
            im.methods[0].param_count = 2;
            im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = IID_IInspectable;
            im.methods[0].params[1].kind = WPT_IFACE; im.methods[0].params[1].size = sizeof(void *); im.methods[0].params[1].iid = IID_IInspectable;
            winrt_uni_add_iface(&im);
        }

        memset(&im, 0, sizeof(im));
        im.iid = iid_tev_obj;
        im.is_delegate = TRUE;
        im.method_count = 1;
        if ((im.methods = calloc(1, sizeof(*im.methods))))
        {
            im.methods[0].param_count = 2;
            im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = IID_IInspectable;
            im.methods[0].params[1].kind = WPT_IFACE; im.methods[0].params[1].size = sizeof(void *); im.methods[0].params[1].iid = IID_IInspectable;
            winrt_uni_add_iface(&im);
        }

        memset(&im, 0, sizeof(im));
        im.iid = iid_map_chg_str_obj;
        im.is_delegate = TRUE;
        im.method_count = 1;
        if ((im.methods = calloc(1, sizeof(*im.methods))))
        {
            im.methods[0].param_count = 2;
            im.methods[0].params[0].kind = WPT_IFACE; im.methods[0].params[0].size = sizeof(void *); im.methods[0].params[0].iid = IID_IInspectable;
            im.methods[0].params[1].kind = WPT_IFACE; im.methods[0].params[1].size = sizeof(void *); im.methods[0].params[1].iid = IID_IInspectable;
            winrt_uni_add_iface(&im);
        }
    }
}

static void winrt_uni_ensure_loaded(void)
{
    WCHAR exe_path[MAX_PATH];
    WCHAR *slash;

    AcquireSRWLockShared(&winrt_uni_lock);
    if (winrt_uni_loaded)
    {
        ReleaseSRWLockShared(&winrt_uni_lock);
        return;
    }
    ReleaseSRWLockShared(&winrt_uni_lock);

    AcquireSRWLockExclusive(&winrt_uni_lock);
    if (!winrt_uni_loaded)
    {
        winrt_uni_register_builtins();
        if (GetModuleFileNameW(NULL, exe_path, ARRAY_SIZE(exe_path)))
        {
            slash = wcsrchr(exe_path, '\\');
            if (slash)
            {
                SIZE_T i;
                *slash = 0;
                /* Pass A: collect all interface & runtimeclass default-interface names */
                winmd_scan_directory(exe_path, TRUE);
                for (i = 0; i < winrt_uni_clsdef_count; i++)
                {
                    IID iid;
                    if (winrt_uni_lookup_name_iid(NULL, winrt_uni_clsdefs[i].iface_name, &iid))
                        winrt_uni_add_name_iid(NULL, winrt_uni_clsdefs[i].cls_name, &iid);
                }
                /* Pass B: parse all interface method signatures with resolved default IIDs */
                winmd_scan_directory(exe_path, FALSE);
            }
        }
        TRACE("Universal Marshaler indexed %Iu WinRT interfaces (%Iu named types) from package .winmd files.\n",
              winrt_uni_count, winrt_uni_name_count);
        winrt_uni_loaded = TRUE;
    }
    ReleaseSRWLockExclusive(&winrt_uni_lock);
}

static struct winrt_iface_meta *winrt_universal_find_iid_mut(REFIID riid)
{
    SIZE_T i;
    struct winrt_iface_meta *res = NULL;

    winrt_uni_ensure_loaded();
    AcquireSRWLockShared(&winrt_uni_lock);
    for (i = 0; i < winrt_uni_count; i++)
    {
        if (IsEqualIID(&winrt_uni_ifaces[i].iid, riid))
        {
            res = &winrt_uni_ifaces[i];
            break;
        }
    }
    ReleaseSRWLockShared(&winrt_uni_lock);
    return res;
}

#ifdef __x86_64__
static const struct winrt_iface_meta *winrt_universal_find_iid(REFIID riid)
{
    return winrt_universal_find_iid_mut(riid);
}
#endif

/* =========================================================================
 * Clean-Room Metadata-Driven CLRHost Fallback (i386 + x86_64)
 * ========================================================================= */

struct clrhost_obj;

struct clrhost_tearoff
{
    void **lpVtbl;
    LONG ref;
    struct clrhost_obj *parent;
    const struct winrt_iface_meta *meta;
};

struct clrhost_weak
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    struct clrhost_obj *obj;
};

struct clrhost_obj
{
    IActivationFactory IActivationFactory_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    BOOL is_factory;
    HSTRING classid;
    struct clrhost_weak *weak;
};

static inline struct clrhost_obj *clrhost_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct clrhost_obj, IActivationFactory_iface);
}

static inline struct clrhost_obj *clrhost_from_IWeakReferenceSource(IWeakReferenceSource *iface)
{
    return CONTAINING_RECORD(iface, struct clrhost_obj, IWeakReferenceSource_iface);
}

static inline struct clrhost_obj *clrhost_from_IAgileObject(IAgileObject *iface)
{
    return CONTAINING_RECORD(iface, struct clrhost_obj, IAgileObject_iface);
}

static inline struct clrhost_weak *clrhost_weak_from_IWeakReference(IWeakReference *iface)
{
    return CONTAINING_RECORD(iface, struct clrhost_weak, IWeakReference_iface);
}

static HRESULT clrhost_create_obj(HSTRING classid, BOOL is_factory, struct clrhost_obj **out);
static HRESULT clrhost_create_tearoff(struct clrhost_obj *parent, struct winrt_iface_meta *meta, void **out);

static HRESULT WINAPI clrhost_weak_QueryInterface(IWeakReference *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IWeakReference))
    {
        *out = iface;
        IWeakReference_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI clrhost_weak_AddRef(IWeakReference *iface)
{
    struct clrhost_weak *w = clrhost_weak_from_IWeakReference(iface);
    return InterlockedIncrement(&w->ref);
}

static ULONG WINAPI clrhost_weak_Release(IWeakReference *iface)
{
    struct clrhost_weak *w = clrhost_weak_from_IWeakReference(iface);
    ULONG ref = InterlockedDecrement(&w->ref);
    if (!ref) free(w);
    return ref;
}

static HRESULT WINAPI clrhost_weak_Resolve(IWeakReference *iface, REFIID riid, IInspectable **out)
{
    struct clrhost_weak *w = clrhost_weak_from_IWeakReference(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&w->lock);
    if (w->obj && InterlockedIncrement(&w->obj->ref) > 1)
    {
        struct clrhost_obj *obj = w->obj;
        ReleaseSRWLockShared(&w->lock);
        hr = IActivationFactory_QueryInterface(&obj->IActivationFactory_iface, riid, (void **)out);
        IActivationFactory_Release(&obj->IActivationFactory_iface);
        return hr;
    }
    if (w->obj) InterlockedDecrement(&w->obj->ref);
    ReleaseSRWLockShared(&w->lock);
    return S_OK;
}

static const IWeakReferenceVtbl clrhost_weak_vtbl =
{
    clrhost_weak_QueryInterface,
    clrhost_weak_AddRef,
    clrhost_weak_Release,
    clrhost_weak_Resolve,
};

static HRESULT WINAPI clrhost_obj_QueryInterface(IActivationFactory *iface, REFIID riid, void **out)
{
    struct clrhost_obj *obj = clrhost_from_IActivationFactory(iface);
    struct winrt_iface_meta *meta;

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IInspectable) ||
        (obj->is_factory && IsEqualIID(riid, &IID_IActivationFactory)))
    {
        *out = &obj->IActivationFactory_iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }
    if (IsEqualIID(riid, &IID_IWeakReferenceSource))
    {
        *out = &obj->IWeakReferenceSource_iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }
    if (IsEqualIID(riid, &IID_IAgileObject))
    {
        *out = &obj->IAgileObject_iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }

    meta = winrt_universal_find_iid_mut(riid);
    if (meta)
        return clrhost_create_tearoff(obj, meta, out);

    WARN("CLRHost QI on %s: unknown IID %s\n", debugstr_hstring(obj->classid), debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI clrhost_obj_AddRef(IActivationFactory *iface)
{
    struct clrhost_obj *obj = clrhost_from_IActivationFactory(iface);
    return InterlockedIncrement(&obj->ref);
}

static ULONG WINAPI clrhost_obj_Release(IActivationFactory *iface)
{
    struct clrhost_obj *obj = clrhost_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&obj->ref);
    if (!ref)
    {
        if (obj->weak)
        {
            AcquireSRWLockExclusive(&obj->weak->lock);
            obj->weak->obj = NULL;
            ReleaseSRWLockExclusive(&obj->weak->lock);
            IWeakReference_Release(&obj->weak->IWeakReference_iface);
        }
        WindowsDeleteString(obj->classid);
        free(obj);
    }
    return ref;
}

static HRESULT WINAPI clrhost_obj_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI clrhost_obj_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    struct clrhost_obj *obj = clrhost_from_IActivationFactory(iface);
    if (!name) return E_POINTER;
    return WindowsDuplicateString(obj->classid, name);
}

static HRESULT WINAPI clrhost_obj_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI clrhost_obj_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct clrhost_obj *obj = clrhost_from_IActivationFactory(iface);
    struct clrhost_obj *inst = NULL;
    HRESULT hr;

    TRACE("CLRHost ActivateInstance(%s)\n", debugstr_hstring(obj->classid));
    if (!instance) return E_POINTER;
    *instance = NULL;

    hr = clrhost_create_obj(obj->classid, FALSE, &inst);
    if (FAILED(hr)) return hr;
    *instance = (IInspectable *)&inst->IActivationFactory_iface;
    return S_OK;
}

static const IActivationFactoryVtbl clrhost_obj_vtbl =
{
    clrhost_obj_QueryInterface,
    clrhost_obj_AddRef,
    clrhost_obj_Release,
    clrhost_obj_GetIids,
    clrhost_obj_GetRuntimeClassName,
    clrhost_obj_GetTrustLevel,
    clrhost_obj_ActivateInstance,
};

static HRESULT WINAPI clrhost_wrs_QueryInterface(IWeakReferenceSource *iface, REFIID riid, void **out)
{
    struct clrhost_obj *obj = clrhost_from_IWeakReferenceSource(iface);
    return clrhost_obj_QueryInterface(&obj->IActivationFactory_iface, riid, out);
}

static ULONG WINAPI clrhost_wrs_AddRef(IWeakReferenceSource *iface)
{
    struct clrhost_obj *obj = clrhost_from_IWeakReferenceSource(iface);
    return clrhost_obj_AddRef(&obj->IActivationFactory_iface);
}

static ULONG WINAPI clrhost_wrs_Release(IWeakReferenceSource *iface)
{
    struct clrhost_obj *obj = clrhost_from_IWeakReferenceSource(iface);
    return clrhost_obj_Release(&obj->IActivationFactory_iface);
}

static HRESULT WINAPI clrhost_wrs_GetWeakReference(IWeakReferenceSource *iface, IWeakReference **out)
{
    struct clrhost_obj *obj = clrhost_from_IWeakReferenceSource(iface);
    if (!out) return E_POINTER;
    if (!obj->weak)
    {
        struct clrhost_weak *w = calloc(1, sizeof(*w));
        if (!w) return E_OUTOFMEMORY;
        w->IWeakReference_iface.lpVtbl = &clrhost_weak_vtbl;
        w->ref = 1;
        w->obj = obj;
        InitializeSRWLock(&w->lock);
        if (InterlockedCompareExchangePointer((void **)&obj->weak, w, NULL))
            free(w);
    }
    *out = &obj->weak->IWeakReference_iface;
    IWeakReference_AddRef(*out);
    return S_OK;
}

static const IWeakReferenceSourceVtbl clrhost_wrs_vtbl =
{
    clrhost_wrs_QueryInterface,
    clrhost_wrs_AddRef,
    clrhost_wrs_Release,
    clrhost_wrs_GetWeakReference,
};

static HRESULT WINAPI clrhost_agile_QueryInterface(IAgileObject *iface, REFIID riid, void **out)
{
    struct clrhost_obj *obj = clrhost_from_IAgileObject(iface);
    return clrhost_obj_QueryInterface(&obj->IActivationFactory_iface, riid, out);
}

static ULONG WINAPI clrhost_agile_AddRef(IAgileObject *iface)
{
    struct clrhost_obj *obj = clrhost_from_IAgileObject(iface);
    return clrhost_obj_AddRef(&obj->IActivationFactory_iface);
}

static ULONG WINAPI clrhost_agile_Release(IAgileObject *iface)
{
    struct clrhost_obj *obj = clrhost_from_IAgileObject(iface);
    return clrhost_obj_Release(&obj->IActivationFactory_iface);
}

static const IAgileObjectVtbl clrhost_agile_vtbl =
{
    clrhost_agile_QueryInterface,
    clrhost_agile_AddRef,
    clrhost_agile_Release,
};

static HRESULT WINAPI clrhost_tearoff_QueryInterface(void *iface, REFIID riid, void **out)
{
    struct clrhost_tearoff *t = iface;
    if (!out) return E_POINTER;
    if (IsEqualIID(riid, &t->meta->iid))
    {
        *out = t;
        InterlockedIncrement(&t->ref);
        return S_OK;
    }
    return clrhost_obj_QueryInterface(&t->parent->IActivationFactory_iface, riid, out);
}

static ULONG WINAPI clrhost_tearoff_AddRef(void *iface)
{
    struct clrhost_tearoff *t = iface;
    return InterlockedIncrement(&t->ref);
}

static ULONG WINAPI clrhost_tearoff_Release(void *iface)
{
    struct clrhost_tearoff *t = iface;
    ULONG ref = InterlockedDecrement(&t->ref);
    if (!ref)
    {
        clrhost_obj_Release(&t->parent->IActivationFactory_iface);
        free(t);
    }
    return ref;
}

static HRESULT WINAPI clrhost_tearoff_GetIids(void *iface, ULONG *count, IID **iids)
{
    struct clrhost_tearoff *t = iface;
    return clrhost_obj_GetIids(&t->parent->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI clrhost_tearoff_GetRuntimeClassName(void *iface, HSTRING *name)
{
    struct clrhost_tearoff *t = iface;
    return clrhost_obj_GetRuntimeClassName(&t->parent->IActivationFactory_iface, name);
}

static HRESULT WINAPI clrhost_tearoff_GetTrustLevel(void *iface, TrustLevel *level)
{
    struct clrhost_tearoff *t = iface;
    return clrhost_obj_GetTrustLevel(&t->parent->IActivationFactory_iface, level);
}

static HRESULT clrhost_dispatch_common(struct clrhost_tearoff *t, UINT32 method_idx, const BYTE *args_base, BOOL is_i386)
{
    static const IID iid_async_info = { 0x00000036, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
    const struct winrt_iface_meta *meta = t->meta;
    const struct winrt_method_meta *m;
    SIZE_T off = 0;
    UINT32 i;

    if (!meta || method_idx >= meta->method_count)
        return E_NOTIMPL;
    m = &meta->methods[method_idx];

    WARN("CLRHost stub call: %s [%s]::%s (slot %u, %u params)\n",
         debugstr_hstring(t->parent->classid), meta->name[0] ? meta->name : debugstr_guid(&meta->iid),
         m->name[0] ? m->name : "?", (meta->is_delegate ? 3 : 6) + method_idx, m->param_count);

    /* Special handling for IAsyncInfo::get_Status -> Completed (1) */
    if (IsEqualIID(&meta->iid, &iid_async_info) && method_idx == 1)
    {
        UINT32 *out_status = *(UINT32 **)args_base;
        if (out_status) *out_status = 1; /* AsyncStatus_Completed */
        return S_OK;
    }

    /* Special handling for IAsyncAction / IAsyncOperation<T> put_Completed(handler) */
    if (meta->is_async_op && method_idx == 0 && m->param_count >= 1)
    {
        IUnknown *handler = *(IUnknown **)args_base;
        if (handler)
        {
            typedef HRESULT (WINAPI *pInvoke)(IUnknown *, void *, UINT32);
            pInvoke invoke = (pInvoke)(*(void ***)handler)[3];
            invoke(handler, t, 1); /* AsyncStatus_Completed */
        }
        return S_OK;
    }

    for (i = 0; i < m->param_count; i++)
    {
        const struct winrt_param_desc *p = &m->params[i];
        SIZE_T slot_sz;

        if (!is_i386 && i >= 16) break;
        if (is_i386)
            slot_sz = (p->is_out || p->kind == WPT_HSTRING || p->kind == WPT_IFACE) ? 4 : (p->size ? ((p->size + 3) & ~3u) : 4);
        else
            slot_sz = 8;

        /* WinRT ReceiveArray out-parameter pair: (UINT32 *__len, T **__data).
         * Allocate a small CoTaskMemAlloc-backed zeroed array instead of returning
         * (0, NULL), which causes C++/CX Platform::Array<T>^ wrappers to wrap a
         * nullptr and throw Platform::NullReferenceException on element access. */
        if (i + 1 < m->param_count && (is_i386 || i + 1 < 16) && p->is_out && !p->is_array &&
            m->params[i + 1].is_out && m->params[i + 1].is_array)
        {
            const struct winrt_param_desc *arr_p = &m->params[i + 1];
            UINT32 *out_len = *(UINT32 **)(args_base + off);
            SIZE_T next_off = off + slot_sz;
            void **out_arr = *(void ***)(args_base + next_off);
            UINT32 elem_sz = arr_p->elem_size ? arr_p->elem_size : sizeof(void *);
            const UINT32 default_count = 4;

            if (out_len) *out_len = 0;
            if (out_arr) *out_arr = NULL;
            if (out_len && out_arr)
            {
                void *buf = CoTaskMemAlloc((SIZE_T)default_count * elem_sz);
                if (!buf) return E_OUTOFMEMORY;
                memset(buf, 0, (SIZE_T)default_count * elem_sz);
                *out_len = default_count;
                *out_arr = buf;
            }
            i++;
            off = next_off + (is_i386 ? 4 : 8);
            continue;
        }

        if (p->is_out)
        {
            void *out_ptr = *(void **)(args_base + off);
            if (out_ptr)
            {
                if (p->kind == WPT_HSTRING)
                {
                    *(HSTRING *)out_ptr = NULL;
                }
                else if (p->kind == WPT_IFACE)
                {
                    struct winrt_iface_meta *ret_meta = winrt_universal_find_iid_mut(&p->iid);
                    if (ret_meta)
                    {
                        struct clrhost_obj *sub = NULL;
                        if (SUCCEEDED(clrhost_create_obj(t->parent->classid, FALSE, &sub)))
                        {
                            if (FAILED(clrhost_create_tearoff(sub, ret_meta, (void **)out_ptr)))
                                *(void **)out_ptr = NULL;
                            clrhost_obj_Release(&sub->IActivationFactory_iface);
                        }
                        else
                            *(void **)out_ptr = NULL;
                    }
                    else
                        *(void **)out_ptr = NULL;
                }
                else
                {
                    memset(out_ptr, 0, p->size ? p->size : 4);
                }
            }
        }
        off += slot_sz;
    }

    return S_OK;
}

#ifdef __i386__

static HRESULT __cdecl clrhost_dispatch_i386(struct clrhost_tearoff *t, UINT32 method_idx, const BYTE *args_base)
{
    return clrhost_dispatch_common(t, method_idx, args_base, TRUE);
}

static BYTE *clrhost_thunk_page = NULL;
static SIZE_T clrhost_thunk_used = 0;
static SIZE_T clrhost_thunk_cap = 0;

static void *clrhost_alloc_i386_thunk(UINT32 method_idx, UINT32 stack_bytes)
{
    BYTE *code;
    UINT32 fn_addr = (UINT32)(UINT_PTR)clrhost_dispatch_i386;
    UINT16 ret_bytes = (UINT16)stack_bytes;

    if (!clrhost_thunk_page || clrhost_thunk_used + 32 > clrhost_thunk_cap)
    {
        clrhost_thunk_page = VirtualAlloc(NULL, 65536, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!clrhost_thunk_page) return NULL;
        clrhost_thunk_used = 0;
        clrhost_thunk_cap = 65536;
    }

    code = clrhost_thunk_page + clrhost_thunk_used;
    clrhost_thunk_used += 32;

    /* lea eax, [esp+8] */
    code[0] = 0x8d; code[1] = 0x44; code[2] = 0x24; code[3] = 0x08;
    /* push eax */
    code[4] = 0x50;
    /* push imm32(method_idx) */
    code[5] = 0x68; memcpy(code + 6, &method_idx, 4);
    /* push dword ptr [esp+12] (this) */
    code[10] = 0xff; code[11] = 0x74; code[12] = 0x24; code[13] = 0x0c;
    /* mov eax, imm32(clrhost_dispatch_i386) */
    code[14] = 0xb8; memcpy(code + 15, &fn_addr, 4);
    /* call eax */
    code[19] = 0xff; code[20] = 0xd0;
    /* add esp, 12 */
    code[21] = 0x83; code[22] = 0xc4; code[23] = 0x0c;
    /* ret imm16(stack_bytes) */
    code[24] = 0xc2; memcpy(code + 25, &ret_bytes, 2);

    FlushInstructionCache(GetCurrentProcess(), code, 27);
    return code;
}

#else /* __x86_64__ / other */

#define DEFINE_CLRHOST_THUNK(idx) \
    static HRESULT WINAPI clrhost_x64_thunk_##idx(void *iface, UINT_PTR a0, UINT_PTR a1, UINT_PTR a2, UINT_PTR a3, \
            UINT_PTR a4, UINT_PTR a5, UINT_PTR a6, UINT_PTR a7, UINT_PTR a8, UINT_PTR a9, \
            UINT_PTR a10, UINT_PTR a11, UINT_PTR a12, UINT_PTR a13, UINT_PTR a14, UINT_PTR a15) \
    { \
        UINT_PTR args[16] = { a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15 }; \
        return clrhost_dispatch_common(iface, idx, (const BYTE *)args, FALSE); \
    }

DEFINE_CLRHOST_THUNK(0)   DEFINE_CLRHOST_THUNK(1)   DEFINE_CLRHOST_THUNK(2)   DEFINE_CLRHOST_THUNK(3)
DEFINE_CLRHOST_THUNK(4)   DEFINE_CLRHOST_THUNK(5)   DEFINE_CLRHOST_THUNK(6)   DEFINE_CLRHOST_THUNK(7)
DEFINE_CLRHOST_THUNK(8)   DEFINE_CLRHOST_THUNK(9)   DEFINE_CLRHOST_THUNK(10)  DEFINE_CLRHOST_THUNK(11)
DEFINE_CLRHOST_THUNK(12)  DEFINE_CLRHOST_THUNK(13)  DEFINE_CLRHOST_THUNK(14)  DEFINE_CLRHOST_THUNK(15)
DEFINE_CLRHOST_THUNK(16)  DEFINE_CLRHOST_THUNK(17)  DEFINE_CLRHOST_THUNK(18)  DEFINE_CLRHOST_THUNK(19)
DEFINE_CLRHOST_THUNK(20)  DEFINE_CLRHOST_THUNK(21)  DEFINE_CLRHOST_THUNK(22)  DEFINE_CLRHOST_THUNK(23)
DEFINE_CLRHOST_THUNK(24)  DEFINE_CLRHOST_THUNK(25)  DEFINE_CLRHOST_THUNK(26)  DEFINE_CLRHOST_THUNK(27)
DEFINE_CLRHOST_THUNK(28)  DEFINE_CLRHOST_THUNK(29)  DEFINE_CLRHOST_THUNK(30)  DEFINE_CLRHOST_THUNK(31)
DEFINE_CLRHOST_THUNK(32)  DEFINE_CLRHOST_THUNK(33)  DEFINE_CLRHOST_THUNK(34)  DEFINE_CLRHOST_THUNK(35)
DEFINE_CLRHOST_THUNK(36)  DEFINE_CLRHOST_THUNK(37)  DEFINE_CLRHOST_THUNK(38)  DEFINE_CLRHOST_THUNK(39)
DEFINE_CLRHOST_THUNK(40)  DEFINE_CLRHOST_THUNK(41)  DEFINE_CLRHOST_THUNK(42)  DEFINE_CLRHOST_THUNK(43)
DEFINE_CLRHOST_THUNK(44)  DEFINE_CLRHOST_THUNK(45)  DEFINE_CLRHOST_THUNK(46)  DEFINE_CLRHOST_THUNK(47)
DEFINE_CLRHOST_THUNK(48)  DEFINE_CLRHOST_THUNK(49)  DEFINE_CLRHOST_THUNK(50)  DEFINE_CLRHOST_THUNK(51)
DEFINE_CLRHOST_THUNK(52)  DEFINE_CLRHOST_THUNK(53)  DEFINE_CLRHOST_THUNK(54)  DEFINE_CLRHOST_THUNK(55)
DEFINE_CLRHOST_THUNK(56)  DEFINE_CLRHOST_THUNK(57)  DEFINE_CLRHOST_THUNK(58)  DEFINE_CLRHOST_THUNK(59)
DEFINE_CLRHOST_THUNK(60)  DEFINE_CLRHOST_THUNK(61)  DEFINE_CLRHOST_THUNK(62)  DEFINE_CLRHOST_THUNK(63)
DEFINE_CLRHOST_THUNK(64)  DEFINE_CLRHOST_THUNK(65)  DEFINE_CLRHOST_THUNK(66)  DEFINE_CLRHOST_THUNK(67)
DEFINE_CLRHOST_THUNK(68)  DEFINE_CLRHOST_THUNK(69)  DEFINE_CLRHOST_THUNK(70)  DEFINE_CLRHOST_THUNK(71)
DEFINE_CLRHOST_THUNK(72)  DEFINE_CLRHOST_THUNK(73)  DEFINE_CLRHOST_THUNK(74)  DEFINE_CLRHOST_THUNK(75)
DEFINE_CLRHOST_THUNK(76)  DEFINE_CLRHOST_THUNK(77)  DEFINE_CLRHOST_THUNK(78)  DEFINE_CLRHOST_THUNK(79)
DEFINE_CLRHOST_THUNK(80)  DEFINE_CLRHOST_THUNK(81)  DEFINE_CLRHOST_THUNK(82)  DEFINE_CLRHOST_THUNK(83)
DEFINE_CLRHOST_THUNK(84)  DEFINE_CLRHOST_THUNK(85)  DEFINE_CLRHOST_THUNK(86)  DEFINE_CLRHOST_THUNK(87)
DEFINE_CLRHOST_THUNK(88)  DEFINE_CLRHOST_THUNK(89)  DEFINE_CLRHOST_THUNK(90)  DEFINE_CLRHOST_THUNK(91)
DEFINE_CLRHOST_THUNK(92)  DEFINE_CLRHOST_THUNK(93)  DEFINE_CLRHOST_THUNK(94)  DEFINE_CLRHOST_THUNK(95)
DEFINE_CLRHOST_THUNK(96)  DEFINE_CLRHOST_THUNK(97)  DEFINE_CLRHOST_THUNK(98)  DEFINE_CLRHOST_THUNK(99)
DEFINE_CLRHOST_THUNK(100) DEFINE_CLRHOST_THUNK(101) DEFINE_CLRHOST_THUNK(102) DEFINE_CLRHOST_THUNK(103)
DEFINE_CLRHOST_THUNK(104) DEFINE_CLRHOST_THUNK(105) DEFINE_CLRHOST_THUNK(106) DEFINE_CLRHOST_THUNK(107)
DEFINE_CLRHOST_THUNK(108) DEFINE_CLRHOST_THUNK(109) DEFINE_CLRHOST_THUNK(110) DEFINE_CLRHOST_THUNK(111)
DEFINE_CLRHOST_THUNK(112) DEFINE_CLRHOST_THUNK(113) DEFINE_CLRHOST_THUNK(114) DEFINE_CLRHOST_THUNK(115)
DEFINE_CLRHOST_THUNK(116) DEFINE_CLRHOST_THUNK(117) DEFINE_CLRHOST_THUNK(118) DEFINE_CLRHOST_THUNK(119)
DEFINE_CLRHOST_THUNK(120) DEFINE_CLRHOST_THUNK(121) DEFINE_CLRHOST_THUNK(122) DEFINE_CLRHOST_THUNK(123)
DEFINE_CLRHOST_THUNK(124) DEFINE_CLRHOST_THUNK(125) DEFINE_CLRHOST_THUNK(126) DEFINE_CLRHOST_THUNK(127)

static void * const clrhost_x64_thunks[CLRHOST_MAX_METHODS] =
{
    clrhost_x64_thunk_0,   clrhost_x64_thunk_1,   clrhost_x64_thunk_2,   clrhost_x64_thunk_3,
    clrhost_x64_thunk_4,   clrhost_x64_thunk_5,   clrhost_x64_thunk_6,   clrhost_x64_thunk_7,
    clrhost_x64_thunk_8,   clrhost_x64_thunk_9,   clrhost_x64_thunk_10,  clrhost_x64_thunk_11,
    clrhost_x64_thunk_12,  clrhost_x64_thunk_13,  clrhost_x64_thunk_14,  clrhost_x64_thunk_15,
    clrhost_x64_thunk_16,  clrhost_x64_thunk_17,  clrhost_x64_thunk_18,  clrhost_x64_thunk_19,
    clrhost_x64_thunk_20,  clrhost_x64_thunk_21,  clrhost_x64_thunk_22,  clrhost_x64_thunk_23,
    clrhost_x64_thunk_24,  clrhost_x64_thunk_25,  clrhost_x64_thunk_26,  clrhost_x64_thunk_27,
    clrhost_x64_thunk_28,  clrhost_x64_thunk_29,  clrhost_x64_thunk_30,  clrhost_x64_thunk_31,
    clrhost_x64_thunk_32,  clrhost_x64_thunk_33,  clrhost_x64_thunk_34,  clrhost_x64_thunk_35,
    clrhost_x64_thunk_36,  clrhost_x64_thunk_37,  clrhost_x64_thunk_38,  clrhost_x64_thunk_39,
    clrhost_x64_thunk_40,  clrhost_x64_thunk_41,  clrhost_x64_thunk_42,  clrhost_x64_thunk_43,
    clrhost_x64_thunk_44,  clrhost_x64_thunk_45,  clrhost_x64_thunk_46,  clrhost_x64_thunk_47,
    clrhost_x64_thunk_48,  clrhost_x64_thunk_49,  clrhost_x64_thunk_50,  clrhost_x64_thunk_51,
    clrhost_x64_thunk_52,  clrhost_x64_thunk_53,  clrhost_x64_thunk_54,  clrhost_x64_thunk_55,
    clrhost_x64_thunk_56,  clrhost_x64_thunk_57,  clrhost_x64_thunk_58,  clrhost_x64_thunk_59,
    clrhost_x64_thunk_60,  clrhost_x64_thunk_61,  clrhost_x64_thunk_62,  clrhost_x64_thunk_63,
    clrhost_x64_thunk_64,  clrhost_x64_thunk_65,  clrhost_x64_thunk_66,  clrhost_x64_thunk_67,
    clrhost_x64_thunk_68,  clrhost_x64_thunk_69,  clrhost_x64_thunk_70,  clrhost_x64_thunk_71,
    clrhost_x64_thunk_72,  clrhost_x64_thunk_73,  clrhost_x64_thunk_74,  clrhost_x64_thunk_75,
    clrhost_x64_thunk_76,  clrhost_x64_thunk_77,  clrhost_x64_thunk_78,  clrhost_x64_thunk_79,
    clrhost_x64_thunk_80,  clrhost_x64_thunk_81,  clrhost_x64_thunk_82,  clrhost_x64_thunk_83,
    clrhost_x64_thunk_84,  clrhost_x64_thunk_85,  clrhost_x64_thunk_86,  clrhost_x64_thunk_87,
    clrhost_x64_thunk_88,  clrhost_x64_thunk_89,  clrhost_x64_thunk_90,  clrhost_x64_thunk_91,
    clrhost_x64_thunk_92,  clrhost_x64_thunk_93,  clrhost_x64_thunk_94,  clrhost_x64_thunk_95,
    clrhost_x64_thunk_96,  clrhost_x64_thunk_97,  clrhost_x64_thunk_98,  clrhost_x64_thunk_99,
    clrhost_x64_thunk_100, clrhost_x64_thunk_101, clrhost_x64_thunk_102, clrhost_x64_thunk_103,
    clrhost_x64_thunk_104, clrhost_x64_thunk_105, clrhost_x64_thunk_106, clrhost_x64_thunk_107,
    clrhost_x64_thunk_108, clrhost_x64_thunk_109, clrhost_x64_thunk_110, clrhost_x64_thunk_111,
    clrhost_x64_thunk_112, clrhost_x64_thunk_113, clrhost_x64_thunk_114, clrhost_x64_thunk_115,
    clrhost_x64_thunk_116, clrhost_x64_thunk_117, clrhost_x64_thunk_118, clrhost_x64_thunk_119,
    clrhost_x64_thunk_120, clrhost_x64_thunk_121, clrhost_x64_thunk_122, clrhost_x64_thunk_123,
    clrhost_x64_thunk_124, clrhost_x64_thunk_125, clrhost_x64_thunk_126, clrhost_x64_thunk_127,
};

#endif

static void **clrhost_get_or_build_vtbl(struct winrt_iface_meta *meta)
{
    UINT32 base_slots = meta->is_delegate ? 3 : 6;
    UINT32 i;
    void **vtbl;

    AcquireSRWLockExclusive(&winrt_uni_lock);
    if (meta->clrhost_vtbl)
    {
        vtbl = meta->clrhost_vtbl;
        ReleaseSRWLockExclusive(&winrt_uni_lock);
        return vtbl;
    }

    vtbl = calloc(base_slots + meta->method_count, sizeof(void *));
    if (!vtbl)
    {
        ReleaseSRWLockExclusive(&winrt_uni_lock);
        return NULL;
    }

    vtbl[0] = clrhost_tearoff_QueryInterface;
    vtbl[1] = clrhost_tearoff_AddRef;
    vtbl[2] = clrhost_tearoff_Release;
    if (!meta->is_delegate)
    {
        vtbl[3] = clrhost_tearoff_GetIids;
        vtbl[4] = clrhost_tearoff_GetRuntimeClassName;
        vtbl[5] = clrhost_tearoff_GetTrustLevel;
    }
    for (i = 0; i < meta->method_count; i++)
    {
#ifdef __i386__
        vtbl[base_slots + i] = clrhost_alloc_i386_thunk(i, meta->methods[i].i386_stack_bytes);
#else
        vtbl[base_slots + i] = (i < CLRHOST_MAX_METHODS) ? clrhost_x64_thunks[i] : NULL;
#endif
    }
    meta->clrhost_vtbl = vtbl;
    ReleaseSRWLockExclusive(&winrt_uni_lock);
    return vtbl;
}

static HRESULT clrhost_create_tearoff(struct clrhost_obj *parent, struct winrt_iface_meta *meta, void **out)
{
    struct clrhost_tearoff *t;
    void **vtbl = clrhost_get_or_build_vtbl(meta);
    if (!vtbl) return E_OUTOFMEMORY;
    t = calloc(1, sizeof(*t));
    if (!t) return E_OUTOFMEMORY;
    t->lpVtbl = vtbl;
    t->ref = 1;
    t->parent = parent;
    t->meta = meta;
    clrhost_obj_AddRef(&parent->IActivationFactory_iface);
    *out = t;
    return S_OK;
}

static HRESULT clrhost_create_obj(HSTRING classid, BOOL is_factory, struct clrhost_obj **out)
{
    struct clrhost_obj *obj = calloc(1, sizeof(*obj));
    if (!obj) return E_OUTOFMEMORY;
    obj->IActivationFactory_iface.lpVtbl = &clrhost_obj_vtbl;
    obj->IWeakReferenceSource_iface.lpVtbl = &clrhost_wrs_vtbl;
    obj->IAgileObject_iface.lpVtbl = &clrhost_agile_vtbl;
    obj->ref = 1;
    obj->is_factory = is_factory;
    WindowsDuplicateString(classid, &obj->classid);
    *out = obj;
    return S_OK;
}

static HRESULT clrhost_get_activation_factory(HSTRING classid, IActivationFactory **out)
{
    struct clrhost_obj *obj = NULL;
    HRESULT hr;

    winrt_uni_ensure_loaded();
    hr = clrhost_create_obj(classid, TRUE, &obj);
    if (FAILED(hr)) return hr;
    *out = &obj->IActivationFactory_iface;
    return S_OK;
}

BOOL winrt_universal_has_iid(REFIID riid)
{
#ifdef __x86_64__
    return winrt_universal_find_iid(riid) != NULL;
#else
    return FALSE;
#endif
}

static HRESULT WINAPI winrt_psfactory_CreateProxy(IPSFactoryBuffer *iface, IUnknown *outer, REFIID riid,
        IRpcProxyBuffer **proxy_out, void **iface_out)
{
    struct winrt_proxy *impl;
    const struct winrt_iface_meta *meta = NULL;

    TRACE("outer %p, riid %s, proxy_out %p, iface_out %p.\n", outer, debugstr_guid(riid), proxy_out, iface_out);

    if (!proxy_out || !iface_out) return E_POINTER;
    *proxy_out = NULL;
    *iface_out = NULL;

    if (!winrt_is_builtin_ps_iid(riid))
    {
#ifdef __x86_64__
        meta = winrt_universal_find_iid(riid);
#endif
        if (!meta)
        {
            WARN("CreateProxy: unknown WinRT IID %s.\n", debugstr_guid(riid));
            return E_NOINTERFACE;
        }
    }

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IRpcProxyBuffer_iface.lpVtbl = &winrt_proxy_buf_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &winrt_proxy_wrs_vtbl;
#ifdef __x86_64__
    impl->IActivationFactory_iface.lpVtbl = meta
        ? (const IActivationFactoryVtbl *)(meta->is_delegate ? winrt_uni_delegate_vtbl : winrt_uni_vtbl)
        : &winrt_proxy_af_vtbl;
#else
    impl->IActivationFactory_iface.lpVtbl = &winrt_proxy_af_vtbl;
#endif
    impl->ref = 1;
    impl->iid = *riid;
    impl->meta = meta;
    impl->outer = outer;
    InitializeSRWLock(&impl->lock);

    *proxy_out = &impl->IRpcProxyBuffer_iface;
    *iface_out = &impl->IActivationFactory_iface;
    IUnknown_AddRef((IUnknown *)*iface_out);
    return S_OK;
}

static HRESULT WINAPI winrt_psfactory_CreateStub(IPSFactoryBuffer *iface, REFIID riid,
        IUnknown *punk_server, IRpcStubBuffer **stub_out)
{
    struct winrt_stub *impl;
    const struct winrt_iface_meta *meta = NULL;
    HRESULT hr;

    TRACE("riid %s, punk_server %p, stub_out %p.\n", debugstr_guid(riid), punk_server, stub_out);

    if (!stub_out) return E_POINTER;
    *stub_out = NULL;

    if (!winrt_is_builtin_ps_iid(riid))
    {
#ifdef __x86_64__
        meta = winrt_universal_find_iid(riid);
#endif
        if (!meta)
        {
            WARN("CreateStub: unknown WinRT IID %s.\n", debugstr_guid(riid));
            return E_NOINTERFACE;
        }
    }

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IRpcStubBuffer_iface.lpVtbl = &winrt_stub_vtbl;
    impl->ref = 1;
    impl->iid = *riid;
    impl->meta = meta;
    InitializeSRWLock(&impl->lock);

    if (punk_server)
    {
        hr = IUnknown_QueryInterface(punk_server, riid, (void **)&impl->server);
        if (FAILED(hr))
        {
            free(impl);
            return hr;
        }
    }

    *stub_out = &impl->IRpcStubBuffer_iface;
    return S_OK;
}

static const IPSFactoryBufferVtbl winrt_psfactory_vtbl =
{
    winrt_psfactory_QueryInterface,
    winrt_psfactory_AddRef,
    winrt_psfactory_Release,
    winrt_psfactory_CreateProxy,
    winrt_psfactory_CreateStub,
};

static IPSFactoryBuffer winrt_psfactory = { &winrt_psfactory_vtbl };

HRESULT winrt_psfactory_get_class_object(REFIID riid, void **obj)
{
    return IPSFactoryBuffer_QueryInterface(&winrt_psfactory, riid, obj);
}
