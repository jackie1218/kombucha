/*
 * Network Setup API library (netsetupapi.dll)
 *
 * Copyright 2026 Wine contributors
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(netsetupapi);

#define NETSETUP_SESSION_MAGIC 0x4e535345
#define NETSETUP_QUERY_MAGIC   0x4e535155

struct netsetup_session
{
    DWORD magic;
    DWORD flags;
};

struct netsetup_query
{
    DWORD magic;
    DWORD obj_type;
};

static struct netsetup_session *get_session(HANDLE handle)
{
    struct netsetup_session *s = (struct netsetup_session *)handle;

    if (!s || s == INVALID_HANDLE_VALUE || s->magic != NETSETUP_SESSION_MAGIC)
        return NULL;
    return s;
}

static struct netsetup_query *get_query(HANDLE handle)
{
    struct netsetup_query *q = (struct netsetup_query *)handle;

    if (!q || q == INVALID_HANDLE_VALUE || q->magic != NETSETUP_QUERY_MAGIC)
        return NULL;
    return q;
}

HRESULT WINAPI NetSetupSetFilterClassTopDriver(const WCHAR *filter_class, const WCHAR *driver_name)
{
    FIXME("(%s, %s)\n", debugstr_w(filter_class), debugstr_w(driver_name));
    if (!filter_class || !driver_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NetSetupGetFilterClassTopDriver(const WCHAR *filter_class, WCHAR **driver_name)
{
    FIXME("(%s, %p)\n", debugstr_w(filter_class), driver_name);
    if (driver_name) *driver_name = NULL;
    if (!filter_class || !driver_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI NetSetupSetFilterClassBottomDriver(const WCHAR *filter_class, const WCHAR *driver_name)
{
    FIXME("(%s, %s)\n", debugstr_w(filter_class), debugstr_w(driver_name));
    if (!filter_class || !driver_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NetSetupGetFilterClassBottomDriver(const WCHAR *filter_class, WCHAR **driver_name)
{
    FIXME("(%s, %p)\n", debugstr_w(filter_class), driver_name);
    if (driver_name) *driver_name = NULL;
    if (!filter_class || !driver_name) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI NetSetupResetFilterClassTopDriver(const WCHAR *filter_class)
{
    FIXME("(%s)\n", debugstr_w(filter_class));
    if (!filter_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI NetSetupResetFilterClassBottomDriver(const WCHAR *filter_class)
{
    FIXME("(%s)\n", debugstr_w(filter_class));
    if (!filter_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

DWORD WINAPI NetSetupInitialize(const void *params, HANDLE *session_handle)
{
    struct netsetup_session *s;

    TRACE("(%p, %p)\n", params, session_handle);
    if (!session_handle) return ERROR_INVALID_PARAMETER;
    *session_handle = NULL;

    s = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*s));
    if (!s) return ERROR_OUTOFMEMORY;
    s->magic = NETSETUP_SESSION_MAGIC;
    *session_handle = (HANDLE)s;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupClose(HANDLE session_handle)
{
    struct netsetup_session *s;

    TRACE("(%p)\n", session_handle);
    s = get_session(session_handle);
    if (!s) return ERROR_INVALID_HANDLE;

    s->magic = 0;
    HeapFree(GetProcessHeap(), 0, s);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupCommit(HANDLE session_handle)
{
    TRACE("(%p)\n", session_handle);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupRollback(HANDLE session_handle)
{
    TRACE("(%p)\n", session_handle);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupValidateTransaction(HANDLE session_handle)
{
    TRACE("(%p)\n", session_handle);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupSynchronizeDevices(HANDLE session_handle)
{
    FIXME("(%p)\n", session_handle);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupCreateObject(HANDLE session_handle, DWORD obj_type, const void *props,
        DWORD prop_count, GUID *object_id)
{
    FIXME("(%p, %lu, %p, %lu, %p)\n", session_handle, obj_type, props, prop_count, object_id);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    if (!object_id) return ERROR_INVALID_PARAMETER;
    memset(object_id, 0, sizeof(*object_id));
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI NetSetupCreateObjectQuery(HANDLE session_handle, DWORD obj_type, DWORD flags,
        const void *props, DWORD prop_count, const void *filters, DWORD filter_count,
        void *callback, void *context, HANDLE *query_handle, void *reserved)
{
    struct netsetup_query *q;

    FIXME("(%p, %lu, %#lx, %p, %lu, %p, %lu, %p, %p, %p, %p)\n", session_handle, obj_type, flags,
            props, prop_count, filters, filter_count, callback, context, query_handle, reserved);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    if (!query_handle) return ERROR_INVALID_PARAMETER;
    *query_handle = NULL;

    q = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*q));
    if (!q) return ERROR_OUTOFMEMORY;
    q->magic = NETSETUP_QUERY_MAGIC;
    q->obj_type = obj_type;
    *query_handle = (HANDLE)q;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupCloseObjectQuery(HANDLE query_handle)
{
    struct netsetup_query *q;

    TRACE("(%p)\n", query_handle);
    q = get_query(query_handle);
    if (!q) return ERROR_INVALID_HANDLE;

    q->magic = 0;
    HeapFree(GetProcessHeap(), 0, q);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupDeleteObject(HANDLE session_handle, DWORD obj_type, GUID object_id)
{
    FIXME("(%p, %lu, %s)\n", session_handle, obj_type, debugstr_guid(&object_id));
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

void WINAPI NetSetupFreeObjectProperties(DWORD prop_count, void *props)
{
    TRACE("(%lu, %p)\n", prop_count, props);
    if (props) HeapFree(GetProcessHeap(), 0, props);
}

void WINAPI NetSetupFreeObjects(DWORD obj_count, void *objs)
{
    TRACE("(%lu, %p)\n", obj_count, objs);
    if (objs) HeapFree(GetProcessHeap(), 0, objs);
}

void WINAPI NetSetupFreeSerializedFilter(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer) HeapFree(GetProcessHeap(), 0, buffer);
}

DWORD WINAPI NetSetupGetObjectProperties(HANDLE session_handle, DWORD obj_type, GUID object_id,
        DWORD flags, const void *keys, void *key_count_or_ptr, void **props, DWORD *prop_count)
{
    FIXME("(%p, %lu, %s, %#lx, %p, %p, %p, %p)\n", session_handle, obj_type, debugstr_guid(&object_id),
            flags, keys, key_count_or_ptr, props, prop_count);
    if (props) *props = NULL;
    if (prop_count) *prop_count = 0;
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetSetupGetObjectPropertyKeys(HANDLE session_handle, DWORD obj_type, GUID object_id,
        DWORD flags, void *arg5, void **keys, DWORD *key_count)
{
    FIXME("(%p, %lu, %s, %#lx, %p, %p, %p)\n", session_handle, obj_type, debugstr_guid(&object_id),
            flags, arg5, keys, key_count);
    if (keys) *keys = NULL;
    if (key_count) *key_count = 0;
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetSetupGetObjects(HANDLE session_handle, DWORD obj_type, DWORD flags, const void *props,
        DWORD prop_count, const void *filters, DWORD filter_count, void **objects, DWORD *obj_count,
        void *reserved)
{
    FIXME("(%p, %lu, %#lx, %p, %lu, %p, %lu, %p, %p, %p)\n", session_handle, obj_type, flags,
            props, prop_count, filters, filter_count, objects, obj_count, reserved);
    if (objects) *objects = NULL;
    if (obj_count) *obj_count = 0;
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetSetupOpenAdvancedPropertyKey(HANDLE session_handle, const WCHAR *keyword,
        DWORD arg3, DWORD arg4, void *out_key)
{
    FIXME("(%p, %s, %#lx, %#lx, %p)\n", session_handle, debugstr_w(keyword), arg3, arg4, out_key);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    if (!keyword || !out_key) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetSetupSerializeFilter(const void *filters, DWORD filter_count, void **buffer, DWORD *buffer_size)
{
    FIXME("(%p, %lu, %p, %p)\n", filters, filter_count, buffer, buffer_size);
    if (buffer) *buffer = NULL;
    if (buffer_size) *buffer_size = 0;
    if (!filters || !buffer || !buffer_size) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI NetSetupSetKeywordValue(HANDLE session_handle, DWORD obj_type, GUID object_id,
        const WCHAR *keyword, DWORD value_type, const void *value, DWORD value_size)
{
    FIXME("(%p, %lu, %s, %s, %lu, %p, %lu)\n", session_handle, obj_type, debugstr_guid(&object_id),
            debugstr_w(keyword), value_type, value, value_size);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    if (!keyword) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetSetupSetObjectProperties(HANDLE session_handle, DWORD obj_type, GUID object_id,
        DWORD prop_count, const void *props)
{
    FIXME("(%p, %lu, %s, %lu, %p)\n", session_handle, obj_type, debugstr_guid(&object_id),
            prop_count, props);
    if (!get_session(session_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

HRESULT WINAPI OnMachineUILanguageInit(void *arg1, void *arg2)
{
    FIXME("(%p, %p)\n", arg1, arg2);
    return S_OK;
}

HRESULT WINAPI OnMachineUILanguageSwitch(void *arg1, const WCHAR *old_lang, const WCHAR *new_lang)
{
    FIXME("(%p, %s, %s)\n", arg1, debugstr_w(old_lang), debugstr_w(new_lang));
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
