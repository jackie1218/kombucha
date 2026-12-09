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
#include "winstring.h"
#include "errhandlingapi.h"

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
static struct list reg_factory_cookies = LIST_INIT(reg_factory_cookies);

struct reg_factory_cookie
{
    struct list global_cookie_entry;
    struct list entries;
};

struct reg_factory_entry
{
    struct list global_entry;
    struct list cookie_entry;
    HSTRING classid;
    PFNGETACTIVATIONFACTORY callback;
};

static PFNGETACTIVATIONFACTORY find_registered_factory(const WCHAR *classid)
{
    struct reg_factory_entry *entry;
    PFNGETACTIVATIONFACTORY callback = NULL;

    AcquireSRWLockShared(&reg_factories_lock);
    LIST_FOR_EACH_ENTRY(entry, &reg_factories, struct reg_factory_entry, global_entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(entry->classid, NULL), classid))
        {
            callback = entry->callback;
            break;
        }
    }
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
                            if (is_safe_relative_path(rel))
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

static BOOL find_appx_manifest_path(WCHAR *manifest_out, DWORD manifest_cap,
                                    WCHAR *root_out, DWORD root_cap)
{
    WCHAR buf[MAX_PATH];
    DWORD len;
    WCHAR *slash;

    /* Priority 1: explicit WINE_APPX_MANIFEST override (checked dynamically) */
    len = GetEnvironmentVariableW(L"WINE_APPX_MANIFEST", buf, ARRAY_SIZE(buf));
    if (len > 0 && len < ARRAY_SIZE(buf) && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES)
    {
        if (wcslen(buf) + 1 <= manifest_cap)
        {
            wcscpy(manifest_out, buf);
            slash = wcsrchr(buf, '\\');
            if (!slash) slash = wcsrchr(buf, '/');
            if (slash)
            {
                size_t rlen = (size_t)(slash - buf);
                if (rlen + 1 <= root_cap)
                {
                    memcpy(root_out, buf, rlen * sizeof(WCHAR));
                    root_out[rlen] = 0;
                    return TRUE;
                }
            }
            else if (GetCurrentDirectoryW(root_cap, root_out))
            {
                return TRUE;
            }
        }
    }

    /* Priority 2 & 3: cached process identity / adjacent AppxManifest.xml */
    InitOnceExecuteOnce(&pkg_manifest_once, init_process_package_manifest, NULL, NULL);
    if (pkg_has_manifest &&
        wcslen(pkg_manifest_path_cached) + 1 <= manifest_cap &&
        wcslen(pkg_root_path_cached) + 1 <= root_cap)
    {
        wcscpy(manifest_out, pkg_manifest_path_cached);
        wcscpy(root_out, pkg_root_path_cached);
        return TRUE;
    }

    return FALSE;
}

static HRESULT lookup_class_info(const WCHAR *classid, struct class_info *info)
{
    ACTCTX_SECTION_KEYED_DATA data;
    WCHAR manifest_path[MAX_PATH], package_root[MAX_PATH];
    HKEY hkey_root, hkey_class;
    DWORD type, size, dword_val;
    HRESULT hr;
    WCHAR *buf = NULL;

    memset(info, 0, sizeof(*info));

    /* Tier 2: AppxManifest.xml in-process servers */
    if (find_appx_manifest_path(manifest_path, ARRAY_SIZE(manifest_path),
                                package_root, ARRAY_SIZE(package_root)))
    {
        if (lookup_class_in_manifest(manifest_path, package_root, classid, info))
            return S_OK;
    }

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
        free_class_info(&info);
        return REGDB_E_CLASSNOTREG;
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
            ERR("Failed to load activation factory DLL %s, hr %#lx\n", debugstr_w(info.dll_path), hr);
            free_class_info(&info);
            return hr;
        }

        TRACE("Found library %s for class %s (origin %d)\n", debugstr_w(info.dll_path), debugstr_hstring(classid), info.origin);

        hr = pDllGetActivationFactory(classid, &factory);
        apartment_release_activation_factory_dll(dll);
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
        entry->callback = callbacks[i];
        list_add_tail(&cookie_obj->entries, &entry->cookie_entry);
    }

    AcquireSRWLockExclusive(&reg_factories_lock);
    LIST_FOR_EACH_ENTRY(entry, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
    {
        struct reg_factory_entry *existing;
        const WCHAR *cid = WindowsGetStringRawBuffer(entry->classid, NULL);

        LIST_FOR_EACH_ENTRY(existing, &reg_factories, struct reg_factory_entry, global_entry)
        {
            if (!wcscmp(WindowsGetStringRawBuffer(existing->classid, NULL), cid))
            {
                ReleaseSRWLockExclusive(&reg_factories_lock);
                hr = CO_E_OBJISREG;
                goto fail;
            }
        }
    }
    LIST_FOR_EACH_ENTRY(entry, &cookie_obj->entries, struct reg_factory_entry, cookie_entry)
        list_add_tail(&reg_factories, &entry->global_entry);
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
                list_remove(&entry->global_entry);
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
 *      DllGetActivationFactory (combase.@)
 */
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    FIXME("(%s, %p): stub\n", debugstr_hstring(classid), factory);

    if (factory)
        *factory = NULL;
    return REGDB_E_CLASSNOTREG;
}
