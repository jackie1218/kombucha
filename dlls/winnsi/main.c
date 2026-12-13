/*
 * Network Store Interface RPC Client (winnsi.dll)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winsock2.h"
#include "ws2ipdef.h"
#include "iphlpapi.h"
#include "netiodef.h"
#include "wine/nsi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winnsi);

extern DWORD WINAPI NsiRegisterChangeNotification(const NPI_MODULEID *module, DWORD table,
        void *callback, DWORD initial, void *context, HANDLE *handle);
extern DWORD WINAPI NsiRegisterChangeNotificationEx(void *params);
extern DWORD WINAPI NsiDeregisterChangeNotification(const NPI_MODULEID *module, DWORD table,
        HANDLE handle);
extern DWORD WINAPI NsiDeregisterChangeNotificationEx(void *params);
extern DWORD WINAPI NsiSetAllParameters(DWORD store, DWORD action, const NPI_MODULEID *module,
        DWORD table, void *key, DWORD key_size, void *rw_data, DWORD rw_size);
extern DWORD WINAPI NsiSetAllParametersEx(void *params);
extern DWORD WINAPI NsiSetParameter(DWORD store, DWORD action, const NPI_MODULEID *module,
        DWORD table, void *key, DWORD key_size, DWORD param_type, void *data,
        DWORD data_size, DWORD data_offset);
extern DWORD WINAPI NsiSetParameterEx(void *params);

#define NSI_LOCAL_HANDLE ((HANDLE)(ULONG_PTR)0x4e534901)

HANDLE WINAPI NsiConnectToServer(const WCHAR *server)
{
    TRACE("(%s)\n", debugstr_w(server));
    if (server && server[0])
    {
        FIXME("remote server %s not supported\n", debugstr_w(server));
        SetLastError(ERROR_NOT_SUPPORTED);
        return NULL;
    }
    return NSI_LOCAL_HANDLE;
}

void WINAPI NsiDisconnectFromServer(HANDLE handle)
{
    TRACE("(%p)\n", handle);
}

DWORD WINAPI NsiRpcEnumerateObjectsAllParameters(HANDLE handle, DWORD store, DWORD action,
        const NPI_MODULEID *module, DWORD table, void *key_data, DWORD key_size,
        void *rw_data, DWORD rw_size, void *dynamic_data, DWORD dynamic_size,
        void *static_data, DWORD static_size, DWORD *count)
{
    TRACE("(%p, %lu, %lu, %p, %lu, ...)\n", handle, store, action, module, table);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiEnumerateObjectsAllParameters(store, action, module, table, key_data, key_size,
            rw_data, rw_size, dynamic_data, dynamic_size, static_data, static_size, count);
}

DWORD WINAPI NsiRpcGetAllParameters(HANDLE handle, DWORD store, const NPI_MODULEID *module,
        DWORD table, const void *key, DWORD key_size, void *rw_data, DWORD rw_size,
        void *dynamic_data, DWORD dynamic_size, void *static_data, DWORD static_size)
{
    TRACE("(%p, %lu, %p, %lu, ...)\n", handle, store, module, table);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiGetAllParameters(store, module, table, key, key_size, rw_data, rw_size,
            dynamic_data, dynamic_size, static_data, static_size);
}

DWORD WINAPI NsiRpcGetAllParametersEx(HANDLE handle, struct nsi_get_all_parameters_ex *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiGetAllParametersEx(params);
}

DWORD WINAPI NsiRpcGetParameter(HANDLE handle, DWORD store, const NPI_MODULEID *module,
        DWORD table, const void *key, DWORD key_size, DWORD param_type, void *data,
        DWORD data_size, DWORD data_offset)
{
    TRACE("(%p, %lu, %p, %lu, ...)\n", handle, store, module, table);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiGetParameter(store, module, table, key, key_size, param_type, data,
            data_size, data_offset);
}

DWORD WINAPI NsiRpcGetParameterEx(HANDLE handle, struct nsi_get_parameter_ex *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiGetParameterEx(params);
}

DWORD WINAPI NsiRpcSetAllParameters(HANDLE handle, DWORD store, DWORD action,
        const NPI_MODULEID *module, DWORD table, void *key, DWORD key_size,
        void *rw_data, DWORD rw_size)
{
    TRACE("(%p, %lu, %lu, %p, %lu, ...)\n", handle, store, action, module, table);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiSetAllParameters(store, action, module, table, key, key_size, rw_data, rw_size);
}

DWORD WINAPI NsiRpcSetAllParametersEx(HANDLE handle, void *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiSetAllParametersEx(params);
}

DWORD WINAPI NsiRpcSetParameter(HANDLE handle, DWORD store, DWORD action,
        const NPI_MODULEID *module, DWORD table, void *key, DWORD key_size,
        DWORD param_type, void *data, DWORD data_size, DWORD data_offset)
{
    TRACE("(%p, %lu, %lu, %p, %lu, ...)\n", handle, store, action, module, table);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiSetParameter(store, action, module, table, key, key_size, param_type,
            data, data_size, data_offset);
}

DWORD WINAPI NsiRpcSetParameterEx(HANDLE handle, void *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiSetParameterEx(params);
}

DWORD WINAPI NsiRpcRegisterChangeNotification(HANDLE handle, const NPI_MODULEID *module,
        DWORD table, void *callback, DWORD initial, void *context, HANDLE *notify_handle)
{
    TRACE("(%p, %p, %lu, %p, %lu, %p, %p)\n", handle, module, table, callback,
          initial, context, notify_handle);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiRegisterChangeNotification(module, table, callback, initial, context, notify_handle);
}

DWORD WINAPI NsiRpcRegisterChangeNotificationEx(HANDLE handle, void *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiRegisterChangeNotificationEx(params);
}

DWORD WINAPI NsiRpcDeregisterChangeNotification(HANDLE handle, const NPI_MODULEID *module,
        DWORD table, HANDLE notify_handle)
{
    TRACE("(%p, %p, %lu, %p)\n", handle, module, table, notify_handle);
    if (!handle) return ERROR_INVALID_HANDLE;
    return NsiDeregisterChangeNotification(module, table, notify_handle);
}

DWORD WINAPI NsiRpcDeregisterChangeNotificationEx(HANDLE handle, void *params)
{
    TRACE("(%p, %p)\n", handle, params);
    if (!handle) return ERROR_INVALID_HANDLE;
    if (!params) return ERROR_INVALID_PARAMETER;
    return NsiDeregisterChangeNotificationEx(params);
}
