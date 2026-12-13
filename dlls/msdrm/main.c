/*
 * Windows Rights Management Client (msdrm.dll)
 *
 * Copyright 2021 Vijay Kiran Kamuju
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

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msdrm);

typedef ULONG DRMHANDLE;
typedef ULONG DRMHSESSION;
typedef ULONG DRMENVHANDLE;
typedef ULONG DRMPUBHANDLE;
typedef ULONG DRMQUERYHANDLE;

#define DRMHANDLE_INVALID 0

/* Standard AD RMS HRESULT codes */
#define E_DRM_INVALID_LICENSE                ((HRESULT)0x8004cf00)
#define E_DRM_INFO_NOT_IN_LICENSE            ((HRESULT)0x8004cf01)
#define E_DRM_INVALID_LICENSE_SIGNATURE      ((HRESULT)0x8004cf02)
#define E_DRM_ENCRYPTION_NOT_PERMITTED       ((HRESULT)0x8004cf04)
#define E_DRM_RIGHT_NOT_GRANTED              ((HRESULT)0x8004cf05)
#define E_DRM_INVALID_VERSION                ((HRESULT)0x8004cf06)
#define E_DRM_INVALID_ENCODING_TYPE          ((HRESULT)0x8004cf07)
#define E_DRM_INVALID_NUMERICAL_VALUE        ((HRESULT)0x8004cf08)
#define E_DRM_INVALID_ALGORITHM_TYPE         ((HRESULT)0x8004cf09)
#define E_DRM_ENV_NOT_LOADED                 ((HRESULT)0x8004cf0a)
#define E_DRM_ENV_CANNOT_LOAD                ((HRESULT)0x8004cf0b)
#define E_DRM_TOO_MANY_LOADED_ENVIRONMENTS   ((HRESULT)0x8004cf0c)
#define E_DRM_INCOMPATIBLE_OBJECTS           ((HRESULT)0x8004cf0e)
#define E_DRM_LIB_FAIL                       ((HRESULT)0x8004cf0f)
#define E_DRM_ENABLING_PRINCIPAL_FAILURE     ((HRESULT)0x8004cf10)
#define E_DRM_RECORD_NOT_FOUND               ((HRESULT)0x8004cf11)
#define E_DRM_NO_MORE_DATA                   ((HRESULT)0x8004cf13)
#define E_DRM_OUT_OF_QUOTA                   ((HRESULT)0x8004cf14)
#define E_DRM_AUTHENTICATION_FAILED          ((HRESULT)0x8004cf15)
#define E_DRM_SERVER_ERROR                   ((HRESULT)0x8004cf16)
#define E_DRM_INSTALLATION_FAILED            ((HRESULT)0x8004cf17)
#define E_DRM_HID_CORRUPTED                  ((HRESULT)0x8004cf18)
#define E_DRM_INVALID_SERVER_RESPONSE        ((HRESULT)0x8004cf19)
#define E_DRM_SERVICE_NOT_FOUND              ((HRESULT)0x8004cf1a)
#define E_DRM_USE_DEFAULT                    ((HRESULT)0x8004cf1b)
#define E_DRM_INSUFFICIENT_BUFFER            ((HRESULT)0x8004cf1c)
#define E_DRM_INVALID_HANDLE                 ((HRESULT)0x8004cf2c)
#define E_DRM_NEEDS_MACHINE_ACTIVATION       ((HRESULT)0x8004cf52)
#define E_DRM_NEEDS_GROUPIDENTITY_ACTIVATION ((HRESULT)0x8004cf53)
#define E_DRM_ACTIVATIONFAILED               ((HRESULT)0x8004cf54)
#define E_DRM_NOT_SET                        ((HRESULT)0x8004cf60)
#define E_DRM_METADATA_NOT_SET               ((HRESULT)0x8004cf61)
#define E_DRM_REVOCATIONINFO_NOT_SET         ((HRESULT)0x8004cf62)
#define E_DRM_INVALID_TIMEINFO               ((HRESULT)0x8004cf63)
#define E_DRM_RIGHT_NOT_SET                  ((HRESULT)0x8004cf64)
#define E_DRM_GLOBAL_OPTION_ALREADY_SET      ((HRESULT)0x8004cf76)

#define DRMVERSIONSTRUCTVERSION 1

typedef struct _DRM_CLIENT_VERSION_INFO
{
    UINT uStructVersion;
    DWORD dwVersion[4];
    WCHAR wszHierarchy[256];
    WCHAR wszProductId[256];
    WCHAR wszProductDescription[256];
} DRM_CLIENT_VERSION_INFO;

enum drm_handle_kind
{
    DRM_KIND_FREE = 0,
    DRM_KIND_ENV,
    DRM_KIND_LIBRARY,
    DRM_KIND_CLIENT_SESSION,
    DRM_KIND_STORAGE_SESSION,
    DRM_KIND_USER,
    DRM_KIND_RIGHT,
    DRM_KIND_ISSUANCE_LICENSE,
    DRM_KIND_QUERY,
    DRM_KIND_GENERIC,
};

struct drm_kv
{
    WCHAR *name;
    WCHAR *value;
};

struct drm_name_desc
{
    UINT lcid;
    WCHAR *name;
    WCHAR *desc;
};

struct drm_usage_policy
{
    UINT type;
    BOOL exclusion;
    WCHAR *name;
    WCHAR *min_ver;
    WCHAR *max_ver;
    WCHAR *pub_key;
    WCHAR *digest_alg;
    BYTE *digest;
    UINT digest_len;
};

struct drm_user_right_pair
{
    DRMHANDLE user;
    DRMHANDLE right;
};

struct drm_obj
{
    enum drm_handle_kind kind;
    LONG refcount;

    /* Library */
    HMODULE hmod;

    /* User */
    WCHAR *user_name;
    WCHAR *user_id;
    WCHAR *user_id_type;

    /* Right */
    WCHAR *right_name;
    BOOL has_from;
    SYSTEMTIME time_from;
    BOOL has_until;
    SYSTEMTIME time_until;
    struct drm_kv *ext_info;
    UINT ext_info_count;

    /* Issuance license */
    WCHAR *ref_name;
    WCHAR *ref_url;
    DRMHANDLE owner;
    BOOL has_interval;
    UINT interval_days;

    BOOL has_metadata;
    WCHAR *content_id;
    WCHAR *content_id_type;
    WCHAR *sku_id;
    WCHAR *sku_id_type;
    WCHAR *content_type;
    WCHAR *content_name;

    BOOL has_revocation;
    WCHAR *rev_id;
    WCHAR *rev_id_type;
    WCHAR *rev_url;
    SYSTEMTIME rev_freq;
    WCHAR *rev_name;
    WCHAR *rev_pub_key;

    struct drm_name_desc *names;
    UINT name_count;

    struct drm_kv *app_data;
    UINT app_data_count;

    struct drm_usage_policy *policies;
    UINT policy_count;

    struct drm_user_right_pair *grants;
    UINT grant_count;
};

#define MAX_DRM_HANDLES 1024
#define MAX_PROTECTED_WINDOWS 256

static CRITICAL_SECTION drm_cs;
static CRITICAL_SECTION_DEBUG drm_cs_debug =
{
    0, 0, &drm_cs,
    { &drm_cs_debug.ProcessLocksList, &drm_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": drm_cs") }
};
static CRITICAL_SECTION drm_cs = { &drm_cs_debug, -1, 0, 0, 0, 0 };

static struct drm_obj *drm_handles[MAX_DRM_HANDLES];
static HWND protected_windows[MAX_PROTECTED_WINDOWS];
static UINT protected_window_count;
static BOOL global_winhttp_set;
static BOOL global_server_box_set;

static void *drm_alloc(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void *drm_realloc(void *ptr, SIZE_T size)
{
    if (!ptr) return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ptr, size);
}

static void drm_free(void *ptr)
{
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

static WCHAR *drm_strdup(const WCHAR *src)
{
    SIZE_T len;
    WCHAR *dst;
    if (!src) return NULL;
    len = (lstrlenW(src) + 1) * sizeof(WCHAR);
    dst = drm_alloc(len);
    if (dst) memcpy(dst, src, len);
    return dst;
}

static HRESULT copy_wstr_out(const WCHAR *src, UINT *len_inout, WCHAR *buf)
{
    UINT needed;
    if (!len_inout) return E_INVALIDARG;
    needed = src ? (UINT)(lstrlenW(src) + 1) : 1;
    if (!buf)
    {
        *len_inout = needed;
        return S_OK;
    }
    if (*len_inout < needed)
    {
        *len_inout = needed;
        return E_DRM_INSUFFICIENT_BUFFER;
    }
    if (src)
        memcpy(buf, src, needed * sizeof(WCHAR));
    else
        buf[0] = 0;
    *len_inout = needed;
    return S_OK;
}

static void free_drm_obj_locked(struct drm_obj *obj);

static DRMHANDLE alloc_handle_locked(enum drm_handle_kind kind, struct drm_obj **out_obj)
{
    UINT i;
    struct drm_obj *obj;

    for (i = 1; i < MAX_DRM_HANDLES; i++)
    {
        if (!drm_handles[i])
        {
            obj = drm_alloc(sizeof(*obj));
            if (!obj) return DRMHANDLE_INVALID;
            obj->kind = kind;
            obj->refcount = 1;
            drm_handles[i] = obj;
            if (out_obj) *out_obj = obj;
            return (DRMHANDLE)i;
        }
    }
    return DRMHANDLE_INVALID;
}

static struct drm_obj *lookup_handle_locked(DRMHANDLE h, enum drm_handle_kind expected)
{
    struct drm_obj *obj;
    if (!h || h >= MAX_DRM_HANDLES) return NULL;
    obj = drm_handles[h];
    if (!obj) return NULL;
    if (expected != DRM_KIND_FREE && obj->kind != expected) return NULL;
    return obj;
}

static HRESULT close_handle_kind(DRMHANDLE h, enum drm_handle_kind expected)
{
    struct drm_obj *obj;
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(h, expected);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    drm_handles[h] = NULL;
    if (--obj->refcount <= 0)
        free_drm_obj_locked(obj);
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

static HRESULT dup_handle_kind(DRMHANDLE h, enum drm_handle_kind expected, DRMHANDLE *out)
{
    struct drm_obj *obj;
    UINT i;
    if (!out) return E_INVALIDARG;
    *out = DRMHANDLE_INVALID;
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(h, expected);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 1; i < MAX_DRM_HANDLES; i++)
    {
        if (!drm_handles[i])
        {
            obj->refcount++;
            drm_handles[i] = obj;
            *out = (DRMHANDLE)i;
            LeaveCriticalSection(&drm_cs);
            return S_OK;
        }
    }
    LeaveCriticalSection(&drm_cs);
    return E_OUTOFMEMORY;
}

static void free_drm_obj_locked(struct drm_obj *obj)
{
    UINT i;
    if (!obj) return;
    if (obj->hmod) FreeLibrary(obj->hmod);
    drm_free(obj->user_name);
    drm_free(obj->user_id);
    drm_free(obj->user_id_type);
    drm_free(obj->right_name);
    for (i = 0; i < obj->ext_info_count; i++)
    {
        drm_free(obj->ext_info[i].name);
        drm_free(obj->ext_info[i].value);
    }
    drm_free(obj->ext_info);
    drm_free(obj->ref_name);
    drm_free(obj->ref_url);
    drm_free(obj->content_id);
    drm_free(obj->content_id_type);
    drm_free(obj->sku_id);
    drm_free(obj->sku_id_type);
    drm_free(obj->content_type);
    drm_free(obj->content_name);
    drm_free(obj->rev_id);
    drm_free(obj->rev_id_type);
    drm_free(obj->rev_url);
    drm_free(obj->rev_name);
    drm_free(obj->rev_pub_key);
    for (i = 0; i < obj->name_count; i++)
    {
        drm_free(obj->names[i].name);
        drm_free(obj->names[i].desc);
    }
    drm_free(obj->names);
    for (i = 0; i < obj->app_data_count; i++)
    {
        drm_free(obj->app_data[i].name);
        drm_free(obj->app_data[i].value);
    }
    drm_free(obj->app_data);
    for (i = 0; i < obj->policy_count; i++)
    {
        drm_free(obj->policies[i].name);
        drm_free(obj->policies[i].min_ver);
        drm_free(obj->policies[i].max_ver);
        drm_free(obj->policies[i].pub_key);
        drm_free(obj->policies[i].digest_alg);
        drm_free(obj->policies[i].digest);
    }
    drm_free(obj->policies);
    drm_free(obj->grants);
    drm_free(obj);
}

/* Base64 helpers for DRMEncode / DRMDecode */
static const WCHAR b64_chars[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_val(WCHAR c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

/***********************************************************************
 * DRMRegisterContent (msdrm.@)
 */
HRESULT WINAPI DRMRegisterContent(BOOL value)
{
    FIXME("(%u): stub\n", value);
    return S_OK;
}

/***********************************************************************
 * DRMGetClientVersion (msdrm.@)
 */
HRESULT WINAPI DRMGetClientVersion(DRM_CLIENT_VERSION_INFO *version)
{
    TRACE("(%p)\n", version);
    if (!version) return E_INVALIDARG;
    if (version->uStructVersion != DRMVERSIONSTRUCTVERSION) return E_INVALIDARG;

    version->dwVersion[0] = 6;
    version->dwVersion[1] = 1;
    version->dwVersion[2] = 0;
    version->dwVersion[3] = 0;
    lstrcpynW(version->wszHierarchy, L"Production", ARRAY_SIZE(version->wszHierarchy));
    lstrcpynW(version->wszProductId, L"AD RMS Client", ARRAY_SIZE(version->wszProductId));
    lstrcpynW(version->wszProductDescription, L"Windows Rights Management Client", ARRAY_SIZE(version->wszProductDescription));
    return S_OK;
}

/***********************************************************************
 * DRMSetGlobalOptions (msdrm.@)
 */
HRESULT WINAPI DRMSetGlobalOptions(UINT option, void *data, DWORD len)
{
    TRACE("(%u, %p, %lu)\n", option, data, len);
    EnterCriticalSection(&drm_cs);
    switch (option)
    {
    case 0: /* DRMGLOBALOPTIONS_USE_WINHTTP */
    case 1: /* DRMGLOBALOPTIONS_USE_SERVERSECURITYPROCESSOR */
        if (option == 0)
        {
            if (global_winhttp_set)
            {
                LeaveCriticalSection(&drm_cs);
                return E_DRM_GLOBAL_OPTION_ALREADY_SET;
            }
            global_winhttp_set = TRUE;
        }
        else
        {
            if (global_server_box_set)
            {
                LeaveCriticalSection(&drm_cs);
                return E_DRM_GLOBAL_OPTION_ALREADY_SET;
            }
            global_server_box_set = TRUE;
        }
        LeaveCriticalSection(&drm_cs);
        return S_OK;
    default:
        LeaveCriticalSection(&drm_cs);
        return E_INVALIDARG;
    }
}

/***********************************************************************
 * DRMInitEnvironment (msdrm.@)
 */
HRESULT WINAPI DRMInitEnvironment(UINT sec_provider_type, UINT spec, LPCWSTR sec_provider,
                                  LPCWSTR manifest_creds, LPCWSTR machine_creds,
                                  DRMENVHANDLE *env, DRMHANDLE *default_lib)
{
    DRMHANDLE h_env, h_lib;

    FIXME("(%u, %u, %s, %s, %s, %p, %p)\n", sec_provider_type, spec,
          debugstr_w(sec_provider), debugstr_w(manifest_creds),
          debugstr_w(machine_creds), env, default_lib);

    if (!env || !default_lib) return E_INVALIDARG;
    *env = DRMHANDLE_INVALID;
    *default_lib = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    h_env = alloc_handle_locked(DRM_KIND_ENV, NULL);
    if (!h_env)
    {
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    h_lib = alloc_handle_locked(DRM_KIND_LIBRARY, NULL);
    if (!h_lib)
    {
        free_drm_obj_locked(drm_handles[h_env]);
        drm_handles[h_env] = NULL;
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    *env = h_env;
    *default_lib = h_lib;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMCloseEnvironmentHandle (msdrm.@)
 */
HRESULT WINAPI DRMCloseEnvironmentHandle(DRMENVHANDLE env)
{
    TRACE("(%lu)\n", env);
    return close_handle_kind(env, DRM_KIND_ENV);
}

/***********************************************************************
 * DRMDuplicateEnvironmentHandle (msdrm.@)
 */
HRESULT WINAPI DRMDuplicateEnvironmentHandle(DRMENVHANDLE to_copy, DRMENVHANDLE *copy)
{
    TRACE("(%lu, %p)\n", to_copy, copy);
    return dup_handle_kind(to_copy, DRM_KIND_ENV, copy);
}

/***********************************************************************
 * DRMCloseHandle (msdrm.@)
 */
HRESULT WINAPI DRMCloseHandle(DRMHANDLE handle)
{
    TRACE("(%lu)\n", handle);
    return close_handle_kind(handle, DRM_KIND_FREE);
}

/***********************************************************************
 * DRMDuplicateHandle (msdrm.@)
 */
HRESULT WINAPI DRMDuplicateHandle(DRMHANDLE to_copy, DRMHANDLE *copy)
{
    TRACE("(%lu, %p)\n", to_copy, copy);
    return dup_handle_kind(to_copy, DRM_KIND_FREE, copy);
}

/***********************************************************************
 * DRMClosePubHandle (msdrm.@)
 */
HRESULT WINAPI DRMClosePubHandle(DRMPUBHANDLE pub)
{
    TRACE("(%lu)\n", pub);
    return close_handle_kind(pub, DRM_KIND_FREE);
}

/***********************************************************************
 * DRMDuplicatePubHandle (msdrm.@)
 */
HRESULT WINAPI DRMDuplicatePubHandle(DRMPUBHANDLE pub_in, DRMPUBHANDLE *pub_out)
{
    TRACE("(%lu, %p)\n", pub_in, pub_out);
    return dup_handle_kind(pub_in, DRM_KIND_FREE, pub_out);
}

/***********************************************************************
 * DRMCloseQueryHandle (msdrm.@)
 */
HRESULT WINAPI DRMCloseQueryHandle(DRMQUERYHANDLE query)
{
    TRACE("(%lu)\n", query);
    return close_handle_kind(query, DRM_KIND_QUERY);
}

/***********************************************************************
 * DRMCreateClientSession (msdrm.@)
 */
HRESULT WINAPI DRMCreateClientSession(void *callback, UINT callback_version,
                                      LPCWSTR provider_type, LPCWSTR group_id,
                                      DRMHSESSION *client)
{
    DRMHANDLE h;
    FIXME("(%p, %u, %s, %s, %p)\n", callback, callback_version,
          debugstr_w(provider_type), debugstr_w(group_id), client);

    if (!callback || !client) return E_INVALIDARG;
    *client = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    h = alloc_handle_locked(DRM_KIND_CLIENT_SESSION, NULL);
    LeaveCriticalSection(&drm_cs);
    if (!h) return E_OUTOFMEMORY;

    *client = h;
    return S_OK;
}

/***********************************************************************
 * DRMCreateLicenseStorageSession (msdrm.@)
 */
HRESULT WINAPI DRMCreateLicenseStorageSession(DRMENVHANDLE env, DRMHANDLE default_lib,
                                              DRMHSESSION client, UINT flags,
                                              LPCWSTR issuance_license, DRMHSESSION *storage)
{
    DRMHANDLE h;
    FIXME("(%lu, %lu, %lu, %#x, %s, %p)\n", env, default_lib, client, flags,
          debugstr_w(issuance_license), storage);

    if (!storage || !issuance_license) return E_INVALIDARG;
    *storage = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV) ||
        !lookup_handle_locked(default_lib, DRM_KIND_FREE) ||
        !lookup_handle_locked(client, DRM_KIND_CLIENT_SESSION))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    h = alloc_handle_locked(DRM_KIND_STORAGE_SESSION, NULL);
    LeaveCriticalSection(&drm_cs);
    if (!h) return E_OUTOFMEMORY;

    *storage = h;
    return S_OK;
}

/***********************************************************************
 * DRMCloseSession (msdrm.@)
 */
HRESULT WINAPI DRMCloseSession(DRMHSESSION session)
{
    struct drm_obj *obj;
    TRACE("(%lu)\n", session);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(session, DRM_KIND_FREE);
    if (!obj || (obj->kind != DRM_KIND_CLIENT_SESSION && obj->kind != DRM_KIND_STORAGE_SESSION))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    drm_handles[session] = NULL;
    if (--obj->refcount <= 0)
        free_drm_obj_locked(obj);
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMDuplicateSession (msdrm.@)
 */
HRESULT WINAPI DRMDuplicateSession(DRMHSESSION session_in, DRMHSESSION *session_out)
{
    struct drm_obj *obj;
    UINT i;
    TRACE("(%lu, %p)\n", session_in, session_out);
    if (!session_out) return E_INVALIDARG;
    *session_out = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(session_in, DRM_KIND_FREE);
    if (!obj || (obj->kind != DRM_KIND_CLIENT_SESSION && obj->kind != DRM_KIND_STORAGE_SESSION))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 1; i < MAX_DRM_HANDLES; i++)
    {
        if (!drm_handles[i])
        {
            obj->refcount++;
            drm_handles[i] = obj;
            *session_out = (DRMHSESSION)i;
            LeaveCriticalSection(&drm_cs);
            return S_OK;
        }
    }
    LeaveCriticalSection(&drm_cs);
    return E_OUTOFMEMORY;
}

/***********************************************************************
 * DRMLoadLibrary (msdrm.@)
 */
HRESULT WINAPI DRMLoadLibrary(DRMENVHANDLE env, UINT spec, LPCWSTR lib_provider,
                              LPCWSTR credentials, DRMHANDLE *library)
{
    struct drm_obj *obj = NULL;
    DRMHANDLE h;
    HMODULE hmod = NULL;

    FIXME("(%lu, %u, %s, %s, %p)\n", env, spec, debugstr_w(lib_provider),
          debugstr_w(credentials), library);

    if (!library || !lib_provider) return E_INVALIDARG;
    *library = DRMHANDLE_INVALID;

    hmod = LoadLibraryW(lib_provider);
    if (!hmod) return E_DRM_LIB_FAIL;

    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV))
    {
        LeaveCriticalSection(&drm_cs);
        FreeLibrary(hmod);
        return E_DRM_INVALID_HANDLE;
    }
    h = alloc_handle_locked(DRM_KIND_LIBRARY, &obj);
    if (!h)
    {
        LeaveCriticalSection(&drm_cs);
        FreeLibrary(hmod);
        return E_OUTOFMEMORY;
    }
    obj->hmod = hmod;
    *library = h;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetProcAddress (msdrm.@)
 */
HRESULT WINAPI DRMGetProcAddress(DRMHANDLE library, LPCWSTR proc_name, void **proc_addr)
{
    struct drm_obj *obj;
    HMODULE hmod;
    char ansi_name[256];
    int len;

    TRACE("(%lu, %s, %p)\n", library, debugstr_w(proc_name), proc_addr);
    if (!proc_name || !proc_addr) return E_INVALIDARG;
    *proc_addr = NULL;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(library, DRM_KIND_LIBRARY);
    hmod = obj ? obj->hmod : NULL;
    LeaveCriticalSection(&drm_cs);

    if (!obj) return E_DRM_INVALID_HANDLE;
    if (!hmod) return E_DRM_LIB_FAIL;

    len = WideCharToMultiByte(CP_ACP, 0, proc_name, -1, ansi_name, sizeof(ansi_name), NULL, NULL);
    if (len <= 0) return E_INVALIDARG;

    *proc_addr = (void *)GetProcAddress(hmod, ansi_name);
    return *proc_addr ? S_OK : HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
}

/***********************************************************************
 * DRMCheckSecurity (msdrm.@)
 */
HRESULT WINAPI DRMCheckSecurity(DRMENVHANDLE env, UINT level)
{
    TRACE("(%lu, %u)\n", env, level);
    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetTime (msdrm.@)
 */
HRESULT WINAPI DRMGetTime(DRMENVHANDLE env, UINT timer_id_type, SYSTEMTIME *time_obj)
{
    TRACE("(%lu, %u, %p)\n", env, timer_id_type, time_obj);
    if (!time_obj) return E_INVALIDARG;
    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    LeaveCriticalSection(&drm_cs);
    GetSystemTime(time_obj);
    return S_OK;
}

/***********************************************************************
 * DRMRegisterProtectedWindow (msdrm.@)
 */
HRESULT WINAPI DRMRegisterProtectedWindow(DRMENVHANDLE env, HWND hwnd)
{
    UINT i;
    TRACE("(%lu, %p)\n", env, hwnd);
    if (!hwnd) return E_INVALIDARG;

    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 0; i < protected_window_count; i++)
    {
        if (protected_windows[i] == hwnd)
        {
            LeaveCriticalSection(&drm_cs);
            return S_OK;
        }
    }
    if (protected_window_count < MAX_PROTECTED_WINDOWS)
        protected_windows[protected_window_count++] = hwnd;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMIsWindowProtected (msdrm.@)
 */
HRESULT WINAPI DRMIsWindowProtected(HWND hwnd, BOOL *is_protected)
{
    UINT i;
    TRACE("(%p, %p)\n", hwnd, is_protected);
    if (!is_protected) return E_INVALIDARG;
    *is_protected = FALSE;
    if (!hwnd) return E_INVALIDARG;

    EnterCriticalSection(&drm_cs);
    for (i = 0; i < protected_window_count; i++)
    {
        if (protected_windows[i] == hwnd)
        {
            *is_protected = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMEncode (msdrm.@)
 */
HRESULT WINAPI DRMEncode(LPCWSTR alg_id, UINT data_len, const BYTE *decoded,
                         UINT *encoded_len, WCHAR *encoded)
{
    UINT needed, i, j;

    TRACE("(%s, %u, %p, %p, %p)\n", debugstr_w(alg_id), data_len, decoded, encoded_len, encoded);
    if (!alg_id || !encoded_len) return E_INVALIDARG;
    if (data_len && !decoded) return E_INVALIDARG;
    if (lstrcmpiW(alg_id, L"base64") != 0) return E_DRM_INVALID_ALGORITHM_TYPE;

    needed = ((data_len + 2) / 3) * 4 + 1;
    if (!encoded)
    {
        *encoded_len = needed;
        return S_OK;
    }
    if (*encoded_len < needed)
    {
        *encoded_len = needed;
        return E_DRM_INSUFFICIENT_BUFFER;
    }

    for (i = 0, j = 0; i < data_len; i += 3)
    {
        UINT v = ((UINT)decoded[i]) << 16;
        if (i + 1 < data_len) v |= ((UINT)decoded[i + 1]) << 8;
        if (i + 2 < data_len) v |= ((UINT)decoded[i + 2]);
        encoded[j++] = b64_chars[(v >> 18) & 0x3f];
        encoded[j++] = b64_chars[(v >> 12) & 0x3f];
        encoded[j++] = (i + 1 < data_len) ? b64_chars[(v >> 6) & 0x3f] : '=';
        encoded[j++] = (i + 2 < data_len) ? b64_chars[v & 0x3f] : '=';
    }
    encoded[j] = 0;
    *encoded_len = needed;
    return S_OK;
}

/***********************************************************************
 * DRMDecode (msdrm.@)
 */
HRESULT WINAPI DRMDecode(LPCWSTR alg_id, LPCWSTR encoded, UINT *decoded_len, BYTE *decoded)
{
    UINT slen, out_len = 0, i;
    int vals[4];
    UINT vcount = 0;

    TRACE("(%s, %s, %p, %p)\n", debugstr_w(alg_id), debugstr_w(encoded), decoded_len, decoded);
    if (!alg_id || !encoded || !decoded_len) return E_INVALIDARG;
    if (lstrcmpiW(alg_id, L"base64") != 0) return E_DRM_INVALID_ALGORITHM_TYPE;

    slen = lstrlenW(encoded);
    for (i = 0; i < slen; i++)
    {
        WCHAR c = encoded[i];
        int v;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=')
        {
            vals[vcount++] = -2;
        }
        else
        {
            v = b64_val(c);
            if (v < 0) return E_INVALIDARG;
            vals[vcount++] = v;
        }
        if (vcount == 4)
        {
            if (vals[0] < 0 || vals[1] < 0) return E_INVALIDARG;
            out_len += 1;
            if (vals[2] >= 0) out_len += 1;
            if (vals[3] >= 0) out_len += 1;
            vcount = 0;
        }
    }
    if (vcount != 0) return E_INVALIDARG;

    if (!decoded)
    {
        *decoded_len = out_len;
        return S_OK;
    }
    if (*decoded_len < out_len)
    {
        *decoded_len = out_len;
        return E_DRM_INSUFFICIENT_BUFFER;
    }

    out_len = 0;
    vcount = 0;
    for (i = 0; i < slen; i++)
    {
        WCHAR c = encoded[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        vals[vcount++] = (c == '=') ? -2 : b64_val(c);
        if (vcount == 4)
        {
            decoded[out_len++] = (BYTE)((vals[0] << 2) | (vals[1] >> 4));
            if (vals[2] >= 0)
                decoded[out_len++] = (BYTE)(((vals[1] & 0xf) << 4) | (vals[2] >> 2));
            if (vals[3] >= 0)
                decoded[out_len++] = (BYTE)(((vals[2] & 0x3) << 6) | vals[3]);
            vcount = 0;
        }
    }
    *decoded_len = out_len;
    return S_OK;
}

/* Certificate chain helpers (XrML chains are wrapped in <XrML ...>...</XrML> or separated by XML roots) */
static const WCHAR chain_open_tag[] = L"<XrML";
static const WCHAR chain_close_tag[] = L"</XrML>";

static UINT count_certs_in_chain(LPCWSTR chain)
{
    UINT count = 0;
    LPCWSTR p = chain;
    if (!chain || !*chain) return 0;
    while ((p = wcsstr(p, chain_open_tag)) != NULL)
    {
        count++;
        p += ARRAY_SIZE(chain_open_tag) - 1;
    }
    return count ? count : 1;
}

/***********************************************************************
 * DRMGetCertificateChainCount (msdrm.@)
 */
HRESULT WINAPI DRMGetCertificateChainCount(LPCWSTR chain, UINT *cert_count)
{
    TRACE("(%s, %p)\n", debugstr_w(chain), cert_count);
    if (!chain || !*chain || !cert_count) return E_INVALIDARG;
    *cert_count = count_certs_in_chain(chain);
    return S_OK;
}

/***********************************************************************
 * DRMConstructCertificateChain (msdrm.@)
 */
HRESULT WINAPI DRMConstructCertificateChain(UINT cert_count, LPCWSTR *certs,
                                            UINT *chain_len, WCHAR *chain)
{
    UINT i, needed = 1;
    WCHAR *p;

    TRACE("(%u, %p, %p, %p)\n", cert_count, certs, chain_len, chain);
    if (!cert_count || !certs || !chain_len) return E_INVALIDARG;

    for (i = 0; i < cert_count; i++)
    {
        if (!certs[i]) return E_INVALIDARG;
        needed += lstrlenW(certs[i]);
    }
    if (!chain)
    {
        *chain_len = needed;
        return S_OK;
    }
    if (*chain_len < needed)
    {
        *chain_len = needed;
        return E_DRM_INSUFFICIENT_BUFFER;
    }

    p = chain;
    for (i = 0; i < cert_count; i++)
    {
        UINT len = lstrlenW(certs[i]);
        memcpy(p, certs[i], len * sizeof(WCHAR));
        p += len;
    }
    *p = 0;
    *chain_len = needed;
    return S_OK;
}

/***********************************************************************
 * DRMDeconstructCertificateChain (msdrm.@)
 */
HRESULT WINAPI DRMDeconstructCertificateChain(LPCWSTR chain, UINT which,
                                              UINT *cert_len, WCHAR *cert)
{
    LPCWSTR p = chain, start = NULL, end = NULL;
    UINT idx = 0, len;

    TRACE("(%s, %u, %p, %p)\n", debugstr_w(chain), which, cert_len, cert);
    if (!chain || !*chain || !cert_len) return E_INVALIDARG;

    while ((p = wcsstr(p, chain_open_tag)) != NULL)
    {
        if (idx == which)
        {
            start = p;
            end = wcsstr(p, chain_close_tag);
            if (end) end += ARRAY_SIZE(chain_close_tag) - 1;
            else end = p + lstrlenW(p);
            break;
        }
        idx++;
        p += ARRAY_SIZE(chain_open_tag) - 1;
    }

    if (!start)
    {
        if (which == 0 && idx == 0)
        {
            start = chain;
            end = chain + lstrlenW(chain);
        }
        else
            return E_DRM_NO_MORE_DATA;
    }

    len = (UINT)(end - start) + 1;
    if (!cert)
    {
        *cert_len = len;
        return S_OK;
    }
    if (*cert_len < len)
    {
        *cert_len = len;
        return E_DRM_INSUFFICIENT_BUFFER;
    }
    memcpy(cert, start, (len - 1) * sizeof(WCHAR));
    cert[len - 1] = 0;
    *cert_len = len;
    return S_OK;
}

/***********************************************************************
 * DRMCreateUser (msdrm.@)
 */
HRESULT WINAPI DRMCreateUser(LPCWSTR user_name, LPCWSTR user_id, LPCWSTR user_id_type,
                             DRMPUBHANDLE *user)
{
    struct drm_obj *obj = NULL;
    DRMHANDLE h;

    TRACE("(%s, %s, %s, %p)\n", debugstr_w(user_name), debugstr_w(user_id),
          debugstr_w(user_id_type), user);
    if (!user) return E_INVALIDARG;
    if (!user_name && !user_id) return E_INVALIDARG;
    *user = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    h = alloc_handle_locked(DRM_KIND_USER, &obj);
    if (!h)
    {
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    obj->user_name = drm_strdup(user_name);
    obj->user_id = drm_strdup(user_id);
    obj->user_id_type = drm_strdup(user_id_type);
    *user = h;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetUserInfo (msdrm.@)
 */
HRESULT WINAPI DRMGetUserInfo(DRMPUBHANDLE user, UINT *name_len, WCHAR *name,
                              UINT *id_len, WCHAR *id, UINT *id_type_len, WCHAR *id_type)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, %p, %p, %p, %p, %p, %p)\n", user, name_len, name, id_len, id, id_type_len, id_type);

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(user, DRM_KIND_USER);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (name_len)
    {
        hr2 = copy_wstr_out(obj->user_name, name_len, name);
        if (FAILED(hr2)) hr = hr2;
    }
    if (id_len)
    {
        hr2 = copy_wstr_out(obj->user_id, id_len, id);
        if (FAILED(hr2)) hr = hr2;
    }
    if (id_type_len)
    {
        hr2 = copy_wstr_out(obj->user_id_type, id_type_len, id_type);
        if (FAILED(hr2)) hr = hr2;
    }
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMCreateRight (msdrm.@)
 */
HRESULT WINAPI DRMCreateRight(LPCWSTR right_name, const SYSTEMTIME *from, const SYSTEMTIME *until,
                              UINT ext_count, LPCWSTR *ext_names, LPCWSTR *ext_values,
                              DRMPUBHANDLE *right)
{
    struct drm_obj *obj = NULL;
    DRMHANDLE h;
    UINT i;

    TRACE("(%s, %p, %p, %u, %p, %p, %p)\n", debugstr_w(right_name), from, until,
          ext_count, ext_names, ext_values, right);
    if (!right_name || !*right_name || !right) return E_INVALIDARG;
    if (ext_count && (!ext_names || !ext_values)) return E_INVALIDARG;
    *right = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    h = alloc_handle_locked(DRM_KIND_RIGHT, &obj);
    if (!h)
    {
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    obj->right_name = drm_strdup(right_name);
    if (from) { obj->has_from = TRUE; obj->time_from = *from; }
    if (until) { obj->has_until = TRUE; obj->time_until = *until; }
    if (ext_count)
    {
        obj->ext_info = drm_alloc(ext_count * sizeof(*obj->ext_info));
        if (obj->ext_info)
        {
            obj->ext_info_count = ext_count;
            for (i = 0; i < ext_count; i++)
            {
                obj->ext_info[i].name = drm_strdup(ext_names[i]);
                obj->ext_info[i].value = drm_strdup(ext_values[i]);
            }
        }
    }
    *right = h;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetRightInfo (msdrm.@)
 */
HRESULT WINAPI DRMGetRightInfo(DRMPUBHANDLE right, UINT *name_len, WCHAR *name,
                               SYSTEMTIME *from, SYSTEMTIME *until)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK;

    TRACE("(%lu, %p, %p, %p, %p)\n", right, name_len, name, from, until);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(right, DRM_KIND_RIGHT);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (name_len)
        hr = copy_wstr_out(obj->right_name, name_len, name);
    if (from)
    {
        if (obj->has_from) *from = obj->time_from;
        else memset(from, 0, sizeof(*from));
    }
    if (until)
    {
        if (obj->has_until) *until = obj->time_until;
        else memset(until, 0, sizeof(*until));
    }
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMGetRightExtendedInfo (msdrm.@)
 */
HRESULT WINAPI DRMGetRightExtendedInfo(DRMPUBHANDLE right, UINT index,
                                       UINT *name_len, WCHAR *name,
                                       UINT *val_len, WCHAR *val)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, %u, %p, %p, %p, %p)\n", right, index, name_len, name, val_len, val);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(right, DRM_KIND_RIGHT);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (index >= obj->ext_info_count)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_NO_MORE_DATA;
    }
    if (name_len)
    {
        hr2 = copy_wstr_out(obj->ext_info[index].name, name_len, name);
        if (FAILED(hr2)) hr = hr2;
    }
    if (val_len)
    {
        hr2 = copy_wstr_out(obj->ext_info[index].value, val_len, val);
        if (FAILED(hr2)) hr = hr2;
    }
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMCreateIssuanceLicense (msdrm.@)
 */
HRESULT WINAPI DRMCreateIssuanceLicense(const SYSTEMTIME *from, const SYSTEMTIME *until,
                                        LPCWSTR ref_name, LPCWSTR ref_url,
                                        DRMPUBHANDLE owner, LPCWSTR issuance_license,
                                        DRMHANDLE bound_license, DRMPUBHANDLE *out)
{
    struct drm_obj *obj = NULL;
    DRMHANDLE h;

    TRACE("(%p, %p, %s, %s, %lu, %s, %lu, %p)\n", from, until, debugstr_w(ref_name),
          debugstr_w(ref_url), owner, debugstr_w(issuance_license), bound_license, out);
    if (!out) return E_INVALIDARG;
    *out = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    h = alloc_handle_locked(DRM_KIND_ISSUANCE_LICENSE, &obj);
    if (!h)
    {
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    if (from) { obj->has_from = TRUE; obj->time_from = *from; }
    if (until) { obj->has_until = TRUE; obj->time_until = *until; }
    obj->ref_name = drm_strdup(ref_name);
    obj->ref_url = drm_strdup(ref_url);
    obj->owner = owner;
    *out = h;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMAddRightWithUser (msdrm.@)
 */
HRESULT WINAPI DRMAddRightWithUser(DRMPUBHANDLE lic, DRMPUBHANDLE right, DRMPUBHANDLE user)
{
    struct drm_obj *obj;
    struct drm_user_right_pair *p;

    TRACE("(%lu, %lu, %lu)\n", lic, right, user);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj || !lookup_handle_locked(right, DRM_KIND_RIGHT) || !lookup_handle_locked(user, DRM_KIND_USER))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    p = drm_realloc(obj->grants, (obj->grant_count + 1) * sizeof(*p));
    if (!p)
    {
        LeaveCriticalSection(&drm_cs);
        return E_OUTOFMEMORY;
    }
    obj->grants = p;
    obj->grants[obj->grant_count].user = user;
    obj->grants[obj->grant_count].right = right;
    obj->grant_count++;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMClearAllRights (msdrm.@)
 */
HRESULT WINAPI DRMClearAllRights(DRMPUBHANDLE lic)
{
    struct drm_obj *obj;
    TRACE("(%lu)\n", lic);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    drm_free(obj->grants);
    obj->grants = NULL;
    obj->grant_count = 0;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetUsers (msdrm.@)
 */
HRESULT WINAPI DRMGetUsers(DRMPUBHANDLE lic, UINT index, DRMPUBHANDLE *user)
{
    struct drm_obj *obj;
    UINT i, j, unique = 0;

    TRACE("(%lu, %u, %p)\n", lic, index, user);
    if (!user) return E_INVALIDARG;
    *user = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 0; i < obj->grant_count; i++)
    {
        BOOL seen = FALSE;
        for (j = 0; j < i; j++)
        {
            if (obj->grants[j].user == obj->grants[i].user)
            {
                seen = TRUE;
                break;
            }
        }
        if (seen) continue;
        if (unique == index)
        {
            DRMHANDLE u = obj->grants[i].user;
            LeaveCriticalSection(&drm_cs);
            return dup_handle_kind(u, DRM_KIND_USER, user);
        }
        unique++;
    }
    LeaveCriticalSection(&drm_cs);
    return E_DRM_NO_MORE_DATA;
}

/***********************************************************************
 * DRMGetUserRights (msdrm.@)
 */
HRESULT WINAPI DRMGetUserRights(DRMPUBHANDLE lic, DRMPUBHANDLE user, UINT index, DRMPUBHANDLE *right)
{
    struct drm_obj *obj;
    UINT i, match = 0;

    TRACE("(%lu, %lu, %u, %p)\n", lic, user, index, right);
    if (!right) return E_INVALIDARG;
    *right = DRMHANDLE_INVALID;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj || !lookup_handle_locked(user, DRM_KIND_USER))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 0; i < obj->grant_count; i++)
    {
        if (obj->grants[i].user == user)
        {
            if (match == index)
            {
                DRMHANDLE r = obj->grants[i].right;
                LeaveCriticalSection(&drm_cs);
                return dup_handle_kind(r, DRM_KIND_RIGHT, right);
            }
            match++;
        }
    }
    LeaveCriticalSection(&drm_cs);
    return E_DRM_NO_MORE_DATA;
}

/***********************************************************************
 * DRMSetIntervalTime (msdrm.@)
 */
HRESULT WINAPI DRMSetIntervalTime(DRMPUBHANDLE lic, UINT days)
{
    struct drm_obj *obj;
    TRACE("(%lu, %u)\n", lic, days);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    obj->has_interval = TRUE;
    obj->interval_days = days;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetIntervalTime (msdrm.@)
 */
HRESULT WINAPI DRMGetIntervalTime(DRMPUBHANDLE lic, UINT *days)
{
    struct drm_obj *obj;
    TRACE("(%lu, %p)\n", lic, days);
    if (!days) return E_INVALIDARG;
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (!obj->has_interval)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_NOT_SET;
    }
    *days = obj->interval_days;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMSetMetaData (msdrm.@)
 */
HRESULT WINAPI DRMSetMetaData(DRMPUBHANDLE lic, LPCWSTR content_id, LPCWSTR content_id_type,
                              LPCWSTR sku_id, LPCWSTR sku_id_type,
                              LPCWSTR content_type, LPCWSTR content_name)
{
    struct drm_obj *obj;
    TRACE("(%lu, %s, %s, %s, %s, %s, %s)\n", lic, debugstr_w(content_id),
          debugstr_w(content_id_type), debugstr_w(sku_id), debugstr_w(sku_id_type),
          debugstr_w(content_type), debugstr_w(content_name));
    if (!content_id) return E_INVALIDARG;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    drm_free(obj->content_id); obj->content_id = drm_strdup(content_id);
    drm_free(obj->content_id_type); obj->content_id_type = drm_strdup(content_id_type);
    drm_free(obj->sku_id); obj->sku_id = drm_strdup(sku_id);
    drm_free(obj->sku_id_type); obj->sku_id_type = drm_strdup(sku_id_type);
    drm_free(obj->content_type); obj->content_type = drm_strdup(content_type);
    drm_free(obj->content_name); obj->content_name = drm_strdup(content_name);
    obj->has_metadata = TRUE;
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetMetaData (msdrm.@)
 */
HRESULT WINAPI DRMGetMetaData(DRMPUBHANDLE lic,
                              UINT *cid_len, WCHAR *cid,
                              UINT *cid_type_len, WCHAR *cid_type,
                              UINT *sku_len, WCHAR *sku,
                              UINT *sku_type_len, WCHAR *sku_type,
                              UINT *ctype_len, WCHAR *ctype,
                              UINT *cname_len, WCHAR *cname)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, ...)\n", lic);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (!obj->has_metadata)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_METADATA_NOT_SET;
    }
    if (cid_len && FAILED(hr2 = copy_wstr_out(obj->content_id, cid_len, cid))) hr = hr2;
    if (cid_type_len && FAILED(hr2 = copy_wstr_out(obj->content_id_type, cid_type_len, cid_type))) hr = hr2;
    if (sku_len && FAILED(hr2 = copy_wstr_out(obj->sku_id, sku_len, sku))) hr = hr2;
    if (sku_type_len && FAILED(hr2 = copy_wstr_out(obj->sku_id_type, sku_type_len, sku_type))) hr = hr2;
    if (ctype_len && FAILED(hr2 = copy_wstr_out(obj->content_type, ctype_len, ctype))) hr = hr2;
    if (cname_len && FAILED(hr2 = copy_wstr_out(obj->content_name, cname_len, cname))) hr = hr2;
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMSetNameAndDescription (msdrm.@)
 */
HRESULT WINAPI DRMSetNameAndDescription(DRMPUBHANDLE lic, BOOL del, UINT lcid,
                                        LPCWSTR name, LPCWSTR desc)
{
    struct drm_obj *obj;
    UINT i;

    TRACE("(%lu, %u, %u, %s, %s)\n", lic, del, lcid, debugstr_w(name), debugstr_w(desc));
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 0; i < obj->name_count; i++)
    {
        if (obj->names[i].lcid == lcid)
        {
            drm_free(obj->names[i].name);
            drm_free(obj->names[i].desc);
            if (del)
            {
                memmove(&obj->names[i], &obj->names[i + 1],
                        (obj->name_count - i - 1) * sizeof(*obj->names));
                obj->name_count--;
            }
            else
            {
                obj->names[i].name = drm_strdup(name);
                obj->names[i].desc = drm_strdup(desc);
            }
            LeaveCriticalSection(&drm_cs);
            return S_OK;
        }
    }
    if (!del)
    {
        struct drm_name_desc *arr = drm_realloc(obj->names, (obj->name_count + 1) * sizeof(*arr));
        if (!arr)
        {
            LeaveCriticalSection(&drm_cs);
            return E_OUTOFMEMORY;
        }
        obj->names = arr;
        obj->names[obj->name_count].lcid = lcid;
        obj->names[obj->name_count].name = drm_strdup(name);
        obj->names[obj->name_count].desc = drm_strdup(desc);
        obj->name_count++;
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetNameAndDescription (msdrm.@)
 */
HRESULT WINAPI DRMGetNameAndDescription(DRMPUBHANDLE lic, UINT index, UINT *lcid,
                                        UINT *name_len, WCHAR *name,
                                        UINT *desc_len, WCHAR *desc)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, %u, %p, %p, %p, %p, %p)\n", lic, index, lcid, name_len, name, desc_len, desc);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (index >= obj->name_count)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_NO_MORE_DATA;
    }
    if (lcid) *lcid = obj->names[index].lcid;
    if (name_len && FAILED(hr2 = copy_wstr_out(obj->names[index].name, name_len, name))) hr = hr2;
    if (desc_len && FAILED(hr2 = copy_wstr_out(obj->names[index].desc, desc_len, desc))) hr = hr2;
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMSetApplicationSpecificData (msdrm.@)
 */
HRESULT WINAPI DRMSetApplicationSpecificData(DRMPUBHANDLE lic, BOOL del,
                                             LPCWSTR name, LPCWSTR value)
{
    struct drm_obj *obj;
    UINT i;

    TRACE("(%lu, %u, %s, %s)\n", lic, del, debugstr_w(name), debugstr_w(value));
    if (!name || !*name) return E_INVALIDARG;

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    for (i = 0; i < obj->app_data_count; i++)
    {
        if (!lstrcmpW(obj->app_data[i].name, name))
        {
            drm_free(obj->app_data[i].value);
            if (del)
            {
                drm_free(obj->app_data[i].name);
                memmove(&obj->app_data[i], &obj->app_data[i + 1],
                        (obj->app_data_count - i - 1) * sizeof(*obj->app_data));
                obj->app_data_count--;
            }
            else
                obj->app_data[i].value = drm_strdup(value);
            LeaveCriticalSection(&drm_cs);
            return S_OK;
        }
    }
    if (!del)
    {
        struct drm_kv *arr = drm_realloc(obj->app_data, (obj->app_data_count + 1) * sizeof(*arr));
        if (!arr)
        {
            LeaveCriticalSection(&drm_cs);
            return E_OUTOFMEMORY;
        }
        obj->app_data = arr;
        obj->app_data[obj->app_data_count].name = drm_strdup(name);
        obj->app_data[obj->app_data_count].value = drm_strdup(value);
        obj->app_data_count++;
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetApplicationSpecificData (msdrm.@)
 */
HRESULT WINAPI DRMGetApplicationSpecificData(DRMPUBHANDLE lic, UINT index,
                                             UINT *name_len, WCHAR *name,
                                             UINT *val_len, WCHAR *val)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, %u, %p, %p, %p, %p)\n", lic, index, name_len, name, val_len, val);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (index >= obj->app_data_count)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_NO_MORE_DATA;
    }
    if (name_len && FAILED(hr2 = copy_wstr_out(obj->app_data[index].name, name_len, name))) hr = hr2;
    if (val_len && FAILED(hr2 = copy_wstr_out(obj->app_data[index].value, val_len, val))) hr = hr2;
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMSetRevocationPoint (msdrm.@)
 */
HRESULT WINAPI DRMSetRevocationPoint(DRMPUBHANDLE lic, BOOL del, LPCWSTR id, LPCWSTR id_type,
                                     LPCWSTR url, const SYSTEMTIME *freq,
                                     LPCWSTR name, LPCWSTR pub_key)
{
    struct drm_obj *obj;
    TRACE("(%lu, %u, %s, %s, %s, %p, %s, %s)\n", lic, del, debugstr_w(id),
          debugstr_w(id_type), debugstr_w(url), freq, debugstr_w(name), debugstr_w(pub_key));

    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    drm_free(obj->rev_id); obj->rev_id = NULL;
    drm_free(obj->rev_id_type); obj->rev_id_type = NULL;
    drm_free(obj->rev_url); obj->rev_url = NULL;
    drm_free(obj->rev_name); obj->rev_name = NULL;
    drm_free(obj->rev_pub_key); obj->rev_pub_key = NULL;
    if (del)
    {
        obj->has_revocation = FALSE;
    }
    else
    {
        obj->rev_id = drm_strdup(id);
        obj->rev_id_type = drm_strdup(id_type);
        obj->rev_url = drm_strdup(url);
        if (freq) obj->rev_freq = *freq;
        else memset(&obj->rev_freq, 0, sizeof(obj->rev_freq));
        obj->rev_name = drm_strdup(name);
        obj->rev_pub_key = drm_strdup(pub_key);
        obj->has_revocation = TRUE;
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetRevocationPoint (msdrm.@)
 */
HRESULT WINAPI DRMGetRevocationPoint(DRMPUBHANDLE lic, UINT *id_len, WCHAR *id,
                                     UINT *id_type_len, WCHAR *id_type,
                                     UINT *url_len, WCHAR *url, SYSTEMTIME *freq,
                                     UINT *name_len, WCHAR *name,
                                     UINT *pub_key_len, WCHAR *pub_key)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, ...)\n", lic);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (!obj->has_revocation)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_REVOCATIONINFO_NOT_SET;
    }
    if (id_len && FAILED(hr2 = copy_wstr_out(obj->rev_id, id_len, id))) hr = hr2;
    if (id_type_len && FAILED(hr2 = copy_wstr_out(obj->rev_id_type, id_type_len, id_type))) hr = hr2;
    if (url_len && FAILED(hr2 = copy_wstr_out(obj->rev_url, url_len, url))) hr = hr2;
    if (freq) *freq = obj->rev_freq;
    if (name_len && FAILED(hr2 = copy_wstr_out(obj->rev_name, name_len, name))) hr = hr2;
    if (pub_key_len && FAILED(hr2 = copy_wstr_out(obj->rev_pub_key, pub_key_len, pub_key))) hr = hr2;
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMSetUsagePolicy (msdrm.@)
 */
HRESULT WINAPI DRMSetUsagePolicy(DRMPUBHANDLE lic, UINT policy_type, BOOL del, BOOL exclusion,
                                 LPCWSTR name, LPCWSTR min_ver, LPCWSTR max_ver,
                                 LPCWSTR pub_key, LPCWSTR digest_alg,
                                 const BYTE *digest, UINT digest_len)
{
    struct drm_obj *obj;
    UINT i;

    TRACE("(%lu, %u, %u, %u, %s, ...)\n", lic, policy_type, del, exclusion, debugstr_w(name));
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (del)
    {
        for (i = 0; i < obj->policy_count; i++)
        {
            if (obj->policies[i].type == policy_type &&
                (!name || (obj->policies[i].name && !lstrcmpW(obj->policies[i].name, name))))
            {
                drm_free(obj->policies[i].name);
                drm_free(obj->policies[i].min_ver);
                drm_free(obj->policies[i].max_ver);
                drm_free(obj->policies[i].pub_key);
                drm_free(obj->policies[i].digest_alg);
                drm_free(obj->policies[i].digest);
                memmove(&obj->policies[i], &obj->policies[i + 1],
                        (obj->policy_count - i - 1) * sizeof(*obj->policies));
                obj->policy_count--;
                break;
            }
        }
    }
    else
    {
        struct drm_usage_policy *arr = drm_realloc(obj->policies, (obj->policy_count + 1) * sizeof(*arr));
        struct drm_usage_policy *p;
        if (!arr)
        {
            LeaveCriticalSection(&drm_cs);
            return E_OUTOFMEMORY;
        }
        obj->policies = arr;
        p = &obj->policies[obj->policy_count++];
        p->type = policy_type;
        p->exclusion = exclusion;
        p->name = drm_strdup(name);
        p->min_ver = drm_strdup(min_ver);
        p->max_ver = drm_strdup(max_ver);
        p->pub_key = drm_strdup(pub_key);
        p->digest_alg = drm_strdup(digest_alg);
        if (digest && digest_len)
        {
            p->digest = drm_alloc(digest_len);
            if (p->digest)
            {
                memcpy(p->digest, digest, digest_len);
                p->digest_len = digest_len;
            }
        }
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

/***********************************************************************
 * DRMGetUsagePolicy (msdrm.@)
 */
HRESULT WINAPI DRMGetUsagePolicy(DRMPUBHANDLE lic, UINT index, UINT *policy_type, BOOL *exclusion,
                                 UINT *name_len, WCHAR *name,
                                 UINT *min_len, WCHAR *min_ver,
                                 UINT *max_len, WCHAR *max_ver,
                                 UINT *pk_len, WCHAR *pub_key,
                                 UINT *alg_len, WCHAR *digest_alg,
                                 UINT *digest_len, BYTE *digest)
{
    struct drm_obj *obj;
    struct drm_usage_policy *p;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, %u, ...)\n", lic, index);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (index >= obj->policy_count)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_NO_MORE_DATA;
    }
    p = &obj->policies[index];
    if (policy_type) *policy_type = p->type;
    if (exclusion) *exclusion = p->exclusion;
    if (name_len && FAILED(hr2 = copy_wstr_out(p->name, name_len, name))) hr = hr2;
    if (min_len && FAILED(hr2 = copy_wstr_out(p->min_ver, min_len, min_ver))) hr = hr2;
    if (max_len && FAILED(hr2 = copy_wstr_out(p->max_ver, max_len, max_ver))) hr = hr2;
    if (pk_len && FAILED(hr2 = copy_wstr_out(p->pub_key, pk_len, pub_key))) hr = hr2;
    if (alg_len && FAILED(hr2 = copy_wstr_out(p->digest_alg, alg_len, digest_alg))) hr = hr2;
    if (digest_len)
    {
        if (!digest)
            *digest_len = p->digest_len;
        else if (*digest_len < p->digest_len)
        {
            *digest_len = p->digest_len;
            hr = E_DRM_INSUFFICIENT_BUFFER;
        }
        else
        {
            if (p->digest_len && p->digest) memcpy(digest, p->digest, p->digest_len);
            *digest_len = p->digest_len;
        }
    }
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/***********************************************************************
 * DRMGetIssuanceLicenseInfo (msdrm.@)
 */
HRESULT WINAPI DRMGetIssuanceLicenseInfo(DRMPUBHANDLE lic, SYSTEMTIME *from, SYSTEMTIME *until,
                                         UINT flags, UINT *dp_name_len, WCHAR *dp_name,
                                         UINT *dp_url_len, WCHAR *dp_url,
                                         DRMPUBHANDLE *owner, BOOL *official)
{
    struct drm_obj *obj;
    HRESULT hr = S_OK, hr2;

    TRACE("(%lu, ...)\n", lic);
    EnterCriticalSection(&drm_cs);
    obj = lookup_handle_locked(lic, DRM_KIND_ISSUANCE_LICENSE);
    if (!obj)
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    if (from)
    {
        if (obj->has_from) *from = obj->time_from;
        else memset(from, 0, sizeof(*from));
    }
    if (until)
    {
        if (obj->has_until) *until = obj->time_until;
        else memset(until, 0, sizeof(*until));
    }
    if (dp_name_len && FAILED(hr2 = copy_wstr_out(obj->ref_name, dp_name_len, dp_name))) hr = hr2;
    if (dp_url_len && FAILED(hr2 = copy_wstr_out(obj->ref_url, dp_url_len, dp_url))) hr = hr2;
    if (owner) *owner = obj->owner;
    if (official) *official = FALSE;
    LeaveCriticalSection(&drm_cs);
    return hr;
}

/* Activation, licensing, crypto, and query APIs */

HRESULT WINAPI DRMAcquireAdvisories(DRMHSESSION storage, LPCWSTR license, LPCWSTR url, void *ctx)
{
    FIXME("(%lu, %s, %s, %p): stub\n", storage, debugstr_w(license), debugstr_w(url), ctx);
    if (!license) return E_INVALIDARG;
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMAcquireIssuanceLicenseTemplate(DRMHSESSION client, UINT flags, void *reserved,
                                                 UINT count, LPCWSTR *template_ids, LPCWSTR url, void *ctx)
{
    FIXME("(%lu, %#x, %p, %u, %p, %s, %p): stub\n", client, flags, reserved, count, template_ids, debugstr_w(url), ctx);
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMAcquireLicense(DRMHSESSION session, UINT flags, LPCWSTR gic, LPCWSTR rights,
                                 LPCWSTR custom_data, LPCWSTR url, void *ctx)
{
    FIXME("(%lu, %#x, %s, %s, %s, %s, %p): stub\n", session, flags, debugstr_w(gic),
          debugstr_w(rights), debugstr_w(custom_data), debugstr_w(url), ctx);
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMActivate(DRMHSESSION client, UINT flags, UINT lang_id, void *server,
                           void *ctx, HWND parent)
{
    FIXME("(%lu, %#x, %u, %p, %p, %p): stub\n", client, flags, lang_id, server, ctx, parent);
    return E_DRM_ACTIVATIONFAILED;
}

HRESULT WINAPI DRMAddLicense(DRMHSESSION storage, UINT flags, LPCWSTR license)
{
    FIXME("(%lu, %#x, %s): stub\n", storage, flags, debugstr_w(license));
    if (!license) return E_INVALIDARG;
    return E_DRM_INVALID_LICENSE;
}

HRESULT WINAPI DRMAttest(DRMHANDLE principal, LPCWSTR data, UINT type, UINT *len, WCHAR *blob)
{
    TRACE("(%lu, %s, %u, %p, %p)\n", principal, debugstr_w(data), type, len, blob);
    return E_NOTIMPL;
}

HRESULT WINAPI DRMCreateBoundLicense(DRMENVHANDLE env, void *params, LPCWSTR chain,
                                     DRMHANDLE *bound_license, DRMHANDLE *error_log)
{
    FIXME("(%lu, %p, %s, %p, %p): stub\n", env, params, debugstr_w(chain), bound_license, error_log);
    if (!params || !chain || !bound_license) return E_INVALIDARG;
    *bound_license = DRMHANDLE_INVALID;
    if (error_log) *error_log = DRMHANDLE_INVALID;
    return E_DRM_INVALID_LICENSE;
}

HRESULT WINAPI DRMCreateEnablingBitsDecryptor(DRMHANDLE bound_license, LPCWSTR right,
                                              DRMHANDLE aux_lib, LPCWSTR aux_plug,
                                              DRMHANDLE *decryptor)
{
    FIXME("(%lu, %s, %lu, %s, %p): stub\n", bound_license, debugstr_w(right), aux_lib,
          debugstr_w(aux_plug), decryptor);
    if (!decryptor) return E_INVALIDARG;
    *decryptor = DRMHANDLE_INVALID;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMCreateEnablingBitsEncryptor(DRMHANDLE bound_license, LPCWSTR right,
                                              DRMHANDLE aux_lib, LPCWSTR aux_plug,
                                              DRMHANDLE *encryptor)
{
    FIXME("(%lu, %s, %lu, %s, %p): stub\n", bound_license, debugstr_w(right), aux_lib,
          debugstr_w(aux_plug), encryptor);
    if (!encryptor) return E_INVALIDARG;
    *encryptor = DRMHANDLE_INVALID;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMCreateEnablingPrincipal(DRMENVHANDLE env, DRMHANDLE library, LPCWSTR object,
                                          void *id_principal, LPCWSTR credentials,
                                          DRMHANDLE *principal)
{
    FIXME("(%lu, %lu, %s, %p, %s, %p): stub\n", env, library, debugstr_w(object),
          id_principal, debugstr_w(credentials), principal);
    if (!principal) return E_INVALIDARG;
    *principal = DRMHANDLE_INVALID;
    return E_DRM_ENABLING_PRINCIPAL_FAILURE;
}

HRESULT WINAPI DRMDecrypt(DRMHANDLE crypto, UINT pos, UINT in_bytes, const BYTE *in_data,
                          UINT *out_bytes, BYTE *out_data)
{
    FIXME("(%lu, %u, %u, %p, %p, %p): stub\n", crypto, pos, in_bytes, in_data, out_bytes, out_data);
    if (!out_bytes) return E_INVALIDARG;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMDeleteLicense(DRMHSESSION session, LPCWSTR license_id)
{
    FIXME("(%lu, %s): stub\n", session, debugstr_w(license_id));
    if (!license_id) return E_INVALIDARG;
    return E_DRM_RECORD_NOT_FOUND;
}

HRESULT WINAPI DRMEncrypt(DRMHANDLE crypto, UINT pos, UINT in_bytes, const BYTE *in_data,
                          UINT *out_bytes, BYTE *out_data)
{
    FIXME("(%lu, %u, %u, %p, %p, %p): stub\n", crypto, pos, in_bytes, in_data, out_bytes, out_data);
    if (!out_bytes) return E_INVALIDARG;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMEnumerateLicense(DRMHSESSION session, UINT flags, UINT index,
                                   BOOL *shared, UINT *cert_len, WCHAR *cert)
{
    FIXME("(%lu, %#x, %u, %p, %p, %p): stub\n", session, flags, index, shared, cert_len, cert);
    if (!cert_len) return E_INVALIDARG;
    return E_DRM_NO_MORE_DATA;
}

HRESULT WINAPI DRMGetBoundLicenseAttribute(DRMHANDLE query_root, LPCWSTR attr, UINT which,
                                           UINT *encoding, UINT *buf_len, BYTE *buf)
{
    FIXME("(%lu, %s, %u, %p, %p, %p): stub\n", query_root, debugstr_w(attr), which, encoding, buf_len, buf);
    if (!attr || !buf_len) return E_INVALIDARG;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetBoundLicenseAttributeCount(DRMHANDLE query_root, LPCWSTR attr, UINT *count)
{
    FIXME("(%lu, %s, %p): stub\n", query_root, debugstr_w(attr), count);
    if (!attr || !count) return E_INVALIDARG;
    *count = 0;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetBoundLicenseObject(DRMHANDLE query_root, LPCWSTR subobj_type, UINT which,
                                        DRMHANDLE *subobj)
{
    FIXME("(%lu, %s, %u, %p): stub\n", query_root, debugstr_w(subobj_type), which, subobj);
    if (!subobj_type || !subobj) return E_INVALIDARG;
    *subobj = DRMHANDLE_INVALID;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetBoundLicenseObjectCount(DRMHANDLE query_root, LPCWSTR subobj_type, UINT *count)
{
    FIXME("(%lu, %s, %p): stub\n", query_root, debugstr_w(subobj_type), count);
    if (!subobj_type || !count) return E_INVALIDARG;
    *count = 0;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetEnvironmentInfo(DRMENVHANDLE env, LPCWSTR attr, UINT *encoding,
                                     UINT *buf_len, BYTE *buf)
{
    FIXME("(%lu, %s, %p, %p, %p): stub\n", env, debugstr_w(attr), encoding, buf_len, buf);
    if (!attr || !buf_len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DRMGetInfo(DRMHANDLE handle, LPCWSTR attr, UINT *encoding,
                          UINT *buf_len, BYTE *buf)
{
    FIXME("(%lu, %s, %p, %p, %p): stub\n", handle, debugstr_w(attr), encoding, buf_len, buf);
    if (!attr || !buf_len) return E_INVALIDARG;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetIssuanceLicenseTemplate(DRMPUBHANDLE lic, UINT *len, WCHAR *tmpl)
{
    FIXME("(%lu, %p, %p): stub\n", lic, len, tmpl);
    if (!len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DRMGetOwnerLicense(DRMPUBHANDLE lic, UINT *len, WCHAR *owner_lic)
{
    FIXME("(%lu, %p, %p): stub\n", lic, len, owner_lic);
    if (!len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DRMGetSecurityProvider(UINT flags, UINT *type_len, WCHAR *type,
                                      UINT *path_len, WCHAR *path)
{
    HRESULT hr = S_OK, hr2;
    TRACE("(%#x, %p, %p, %p, %p)\n", flags, type_len, type, path_len, path);
    if (!type_len || !path_len) return E_INVALIDARG;
    if (FAILED(hr2 = copy_wstr_out(L"SoftwareSecProc", type_len, type))) hr = hr2;
    if (FAILED(hr2 = copy_wstr_out(L"msdrm.dll", path_len, path))) hr = hr2;
    return hr;
}

HRESULT WINAPI DRMGetServiceLocation(DRMHSESSION client, UINT service_type, UINT service_loc,
                                     LPCWSTR issuance_lic, UINT *url_len, WCHAR *url)
{
    FIXME("(%lu, %u, %u, %s, %p, %p): stub\n", client, service_type, service_loc,
          debugstr_w(issuance_lic), url_len, url);
    if (!url_len) return E_INVALIDARG;
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMGetSignedIssuanceLicense(DRMENVHANDLE env, DRMPUBHANDLE lic, UINT flags,
                                           BYTE *sym_key, UINT sym_key_len, LPCWSTR sym_key_type,
                                           LPCWSTR clc, void *callback, LPCWSTR url, void *ctx)
{
    FIXME("(%lu, %lu, %#x, %p, %u, %s, %s, %p, %s, %p): stub\n", env, lic, flags, sym_key,
          sym_key_len, debugstr_w(sym_key_type), debugstr_w(clc), callback, debugstr_w(url), ctx);
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMGetSignedIssuanceLicenseEx(DRMENVHANDLE env, DRMPUBHANDLE lic, UINT flags,
                                             BYTE *sym_key, UINT sym_key_len, LPCWSTR sym_key_type,
                                             void *reserved, DRMHANDLE principal,
                                             DRMHANDLE bound_clc, void *callback, void *ctx)
{
    FIXME("(%lu, %lu, %#x, %p, %u, %s, %p, %lu, %lu, %p, %p): stub\n", env, lic, flags, sym_key,
          sym_key_len, debugstr_w(sym_key_type), reserved, principal, bound_clc, callback, ctx);
    return E_DRM_SERVICE_NOT_FOUND;
}

HRESULT WINAPI DRMGetUnboundLicenseAttribute(DRMQUERYHANDLE query_root, LPCWSTR attr_type,
                                             UINT which, UINT *encoding, UINT *buf_len, BYTE *buf)
{
    FIXME("(%lu, %s, %u, %p, %p, %p): stub\n", query_root, debugstr_w(attr_type), which,
          encoding, buf_len, buf);
    if (!attr_type || !buf_len) return E_INVALIDARG;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetUnboundLicenseAttributeCount(DRMQUERYHANDLE query_root, LPCWSTR attr_type,
                                                  UINT *count)
{
    FIXME("(%lu, %s, %p): stub\n", query_root, debugstr_w(attr_type), count);
    if (!attr_type || !count) return E_INVALIDARG;
    *count = 0;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetUnboundLicenseObject(DRMQUERYHANDLE query_root, LPCWSTR subobj_type,
                                          UINT which, DRMQUERYHANDLE *subobj)
{
    FIXME("(%lu, %s, %u, %p): stub\n", query_root, debugstr_w(subobj_type), which, subobj);
    if (!subobj_type || !subobj) return E_INVALIDARG;
    *subobj = DRMHANDLE_INVALID;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMGetUnboundLicenseObjectCount(DRMQUERYHANDLE query_root, LPCWSTR subobj_type,
                                               UINT *count)
{
    FIXME("(%lu, %s, %p): stub\n", query_root, debugstr_w(subobj_type), count);
    if (!subobj_type || !count) return E_INVALIDARG;
    *count = 0;
    return E_DRM_INVALID_HANDLE;
}

HRESULT WINAPI DRMIsActivated(DRMHSESSION client, UINT flags, void *act_serv_info)
{
    FIXME("(%lu, %#x, %p): stub\n", client, flags, act_serv_info);
    if (flags == 1) return E_DRM_NEEDS_MACHINE_ACTIVATION;
    if (flags == 2) return E_DRM_NEEDS_GROUPIDENTITY_ACTIVATION;
    return E_INVALIDARG;
}

HRESULT WINAPI DRMParseUnboundLicense(LPCWSTR cert, DRMQUERYHANDLE *query_root)
{
    FIXME("(%s, %p): stub\n", debugstr_w(cert), query_root);
    if (!cert || !*cert || !query_root) return E_INVALIDARG;
    *query_root = DRMHANDLE_INVALID;
    return E_DRM_INVALID_LICENSE;
}

HRESULT WINAPI DRMRegisterRevocationList(DRMENVHANDLE env, LPCWSTR rev_list)
{
    FIXME("(%lu, %s): stub\n", env, debugstr_w(rev_list));
    EnterCriticalSection(&drm_cs);
    if (!lookup_handle_locked(env, DRM_KIND_ENV))
    {
        LeaveCriticalSection(&drm_cs);
        return E_DRM_INVALID_HANDLE;
    }
    LeaveCriticalSection(&drm_cs);
    return S_OK;
}

HRESULT WINAPI DRMRepair(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

HRESULT WINAPI DRMVerify(LPCWSTR data, UINT *attested_len, WCHAR *attested, UINT *type,
                         UINT *principal_len, WCHAR *principal,
                         UINT *manifest_len, WCHAR *manifest)
{
    TRACE("(%s, %p, %p, %p, %p, %p, %p, %p)\n", debugstr_w(data), attested_len, attested,
          type, principal_len, principal, manifest_len, manifest);
    return E_NOTIMPL;
}

/* Protected File (DRMp*) exports */

HRESULT WINAPI DRMpCloseFile(void *file_handle)
{
    TRACE("(%p)\n", file_handle);
    if (!file_handle) return E_INVALIDARG;
    drm_free(file_handle);
    return S_OK;
}

HRESULT WINAPI DRMpFileInitialize(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI DRMpFileIsProtected(LPCWSTR file_path, BOOL *is_protected)
{
    FIXME("(%s, %p): stub\n", debugstr_w(file_path), is_protected);
    if (!file_path || !is_protected) return E_INVALIDARG;
    *is_protected = FALSE;
    return S_OK;
}

HRESULT WINAPI DRMpFileProtect(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5, void *arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6);
    if (!arg1) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DRMpFileUnprotect(void *arg1, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    if (!arg1 || !arg3) return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI DRMpFreeMemory(void *ptr)
{
    TRACE("(%p)\n", ptr);
    drm_free(ptr);
}

HRESULT WINAPI __AddMachineCertToLicenseStore(void *arg1, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    if (!arg2) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
