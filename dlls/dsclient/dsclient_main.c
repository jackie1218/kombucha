/*
 * Data Sharing Client API (dsclient.dll)
 *
 * Copyright 2026 Kombucha Contributors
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "rpc.h"

#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(dsclient);

struct ds_token_entry
{
    struct list entry;
    WCHAR *token;
    WCHAR *file_path;
    DWORD permissions;
    DWORD flags;
    ULONGLONG expiry_tick;
};

static CRITICAL_SECTION ds_tokens_cs;
static CRITICAL_SECTION_DEBUG ds_tokens_cs_debug =
{
    0, 0, &ds_tokens_cs,
    { &ds_tokens_cs_debug.ProcessLocksList, &ds_tokens_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": ds_tokens_cs") }
};
static CRITICAL_SECTION ds_tokens_cs = { &ds_tokens_cs_debug, -1, 0, 0, 0, 0 };

static struct list ds_tokens = LIST_INIT(ds_tokens);

static WCHAR *ds_dup_cotaskmem_str(const WCHAR *src)
{
    size_t len;
    WCHAR *dst;

    if (!src) return NULL;
    len = (wcslen(src) + 1) * sizeof(WCHAR);
    dst = CoTaskMemAlloc(len);
    if (dst) memcpy(dst, src, len);
    return dst;
}

static WCHAR *ds_dup_heap_str(const WCHAR *src)
{
    size_t len;
    WCHAR *dst;

    if (!src) return NULL;
    len = (wcslen(src) + 1) * sizeof(WCHAR);
    dst = malloc(len);
    if (dst) memcpy(dst, src, len);
    return dst;
}

static void ds_free_token_entry(struct ds_token_entry *item)
{
    if (!item) return;
    free(item->token);
    free(item->file_path);
    free(item);
}

static struct ds_token_entry *ds_find_token_locked(const WCHAR *token)
{
    struct ds_token_entry *item;
    ULONGLONG now = GetTickCount64();

    LIST_FOR_EACH_ENTRY(item, &ds_tokens, struct ds_token_entry, entry)
    {
        if (!wcsicmp(item->token, token))
        {
            if (item->expiry_tick && now >= item->expiry_tick)
                return NULL;
            return item;
        }
    }
    return NULL;
}

void WINAPI DSFreeString(WCHAR *str)
{
    TRACE("(%p)\n", str);
    CoTaskMemFree(str);
}

HRESULT WINAPI DSCreateSharedFileToken(const WCHAR *file_path, const void *scope,
                                       DWORD permissions, DWORD lifetime_sec, WCHAR **token_out)
{
    struct ds_token_entry *item;
    WCHAR guid_buf[64];
    UUID uuid;
    WCHAR *out_str;

    TRACE("(%s, %p, %#lx, %lu, %p)\n", debugstr_w(file_path), scope,
          permissions, lifetime_sec, token_out);

    if (!token_out) return E_INVALIDARG;
    *token_out = NULL;
    if (!file_path || !file_path[0]) return E_INVALIDARG;

    {
        RPC_STATUS status = UuidCreate(&uuid);
        if (status != RPC_S_OK && status != RPC_S_UUID_LOCAL_ONLY)
            return E_FAIL;
    }

    if (!StringFromGUID2(&uuid, guid_buf, ARRAY_SIZE(guid_buf)))
        return E_FAIL;

    item = calloc(1, sizeof(*item));
    if (!item) return E_OUTOFMEMORY;

    item->token = ds_dup_heap_str(guid_buf);
    item->file_path = ds_dup_heap_str(file_path);
    item->permissions = permissions;
    item->flags = 0;
    item->expiry_tick = lifetime_sec ? (GetTickCount64() + (ULONGLONG)lifetime_sec * 1000) : 0;

    out_str = ds_dup_cotaskmem_str(guid_buf);
    if (!item->token || !item->file_path || !out_str)
    {
        CoTaskMemFree(out_str);
        ds_free_token_entry(item);
        return E_OUTOFMEMORY;
    }

    EnterCriticalSection(&ds_tokens_cs);
    list_add_tail(&ds_tokens, &item->entry);
    LeaveCriticalSection(&ds_tokens_cs);

    *token_out = out_str;
    return S_OK;
}

HRESULT WINAPI DSGetSharedFileName(const WCHAR *token, WCHAR **file_name)
{
    struct ds_token_entry *item;
    WCHAR *dup = NULL;

    TRACE("(%s, %p)\n", debugstr_w(token), file_name);

    if (!file_name) return E_INVALIDARG;
    *file_name = NULL;
    if (!token || !token[0]) return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    item = ds_find_token_locked(token);
    if (item) dup = ds_dup_cotaskmem_str(item->file_path);
    LeaveCriticalSection(&ds_tokens_cs);

    if (!item) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (!dup) return E_OUTOFMEMORY;

    *file_name = dup;
    return S_OK;
}

HRESULT WINAPI DSCopyFromSharedFile(const WCHAR *token, const WCHAR *dest_path)
{
    struct ds_token_entry *item;
    WCHAR *src_path = NULL;
    BOOL ok;

    TRACE("(%s, %s)\n", debugstr_w(token), debugstr_w(dest_path));

    if (!token || !token[0] || !dest_path || !dest_path[0])
        return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    item = ds_find_token_locked(token);
    if (item) src_path = ds_dup_heap_str(item->file_path);
    LeaveCriticalSection(&ds_tokens_cs);

    if (!item) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (!src_path) return E_OUTOFMEMORY;

    ok = CopyFileW(src_path, dest_path, FALSE);
    free(src_path);
    return ok ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

HRESULT WINAPI DSOpenSharedFile(const WCHAR *token, DWORD access, HANDLE *file_handle)
{
    struct ds_token_entry *item;
    WCHAR *src_path = NULL;
    HANDLE handle;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(token), access, file_handle);

    if (!file_handle) return E_INVALIDARG;
    *file_handle = INVALID_HANDLE_VALUE;
    if (!token || !token[0]) return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    item = ds_find_token_locked(token);
    if (item) src_path = ds_dup_heap_str(item->file_path);
    LeaveCriticalSection(&ds_tokens_cs);

    if (!item) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (!src_path) return E_OUTOFMEMORY;

    handle = CreateFileW(src_path, access ? access : GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    free(src_path);
    if (handle == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    *file_handle = handle;
    return S_OK;
}

HRESULT WINAPI DSDelegateSharingToken(const WCHAR *token, const void *scope)
{
    struct ds_token_entry *item;
    BOOL found;

    FIXME("(%s, %p) semi-stub\n", debugstr_w(token), scope);

    if (!token || !token[0]) return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    item = ds_find_token_locked(token);
    found = (item != NULL);
    LeaveCriticalSection(&ds_tokens_cs);

    return found ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DSGetSharingTokenInformation(const WCHAR *token, DWORD *permissions,
                                            WCHAR **file_name, WCHAR **owner_info)
{
    struct ds_token_entry *item;
    WCHAR *dup_path = NULL;
    DWORD perms = 0;

    FIXME("(%s, %p, %p, %p) semi-stub\n", debugstr_w(token), permissions, file_name, owner_info);

    if (permissions) *permissions = 0;
    if (file_name) *file_name = NULL;
    if (owner_info) *owner_info = NULL;
    if (!token || !token[0]) return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    item = ds_find_token_locked(token);
    if (item)
    {
        perms = item->permissions;
        if (file_name) dup_path = ds_dup_cotaskmem_str(item->file_path);
    }
    LeaveCriticalSection(&ds_tokens_cs);

    if (!item) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (file_name && !dup_path) return E_OUTOFMEMORY;

    if (permissions) *permissions = perms;
    if (file_name) *file_name = dup_path;
    return S_OK;
}

HRESULT WINAPI DSRemoveSharingToken(const WCHAR *token)
{
    struct ds_token_entry *item, *next;
    BOOL removed = FALSE;

    TRACE("(%s)\n", debugstr_w(token));

    if (!token || !token[0]) return E_INVALIDARG;

    EnterCriticalSection(&ds_tokens_cs);
    LIST_FOR_EACH_ENTRY_SAFE(item, next, &ds_tokens, struct ds_token_entry, entry)
    {
        if (!wcsicmp(item->token, token))
        {
            list_remove(&item->entry);
            ds_free_token_entry(item);
            removed = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&ds_tokens_cs);

    return removed ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DSRemoveExpiredTokens(void)
{
    struct ds_token_entry *item, *next;
    ULONGLONG now = GetTickCount64();

    TRACE("()\n");

    EnterCriticalSection(&ds_tokens_cs);
    LIST_FOR_EACH_ENTRY_SAFE(item, next, &ds_tokens, struct ds_token_entry, entry)
    {
        if (item->expiry_tick && now >= item->expiry_tick)
        {
            list_remove(&item->entry);
            ds_free_token_entry(item);
        }
    }
    LeaveCriticalSection(&ds_tokens_cs);

    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            struct ds_token_entry *item, *next;
            EnterCriticalSection(&ds_tokens_cs);
            LIST_FOR_EACH_ENTRY_SAFE(item, next, &ds_tokens, struct ds_token_entry, entry)
            {
                list_remove(&item->entry);
                ds_free_token_entry(item);
            }
            LeaveCriticalSection(&ds_tokens_cs);
            DeleteCriticalSection(&ds_tokens_cs);
        }
        break;
    }
    return TRUE;
}
