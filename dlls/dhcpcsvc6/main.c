/*
 * DHCPv6 Client API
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dhcpcsvc6);

void WINAPI Dhcpv6CApiInitialize(DWORD *version)
{
    TRACE("(%p)\n", version);
    if (version) *version = 2;
}

void WINAPI Dhcpv6CApiCleanup(void)
{
    TRACE("()\n");
}

DWORD WINAPI Dhcpv6AcquireParameters(LPWSTR adapter_name)
{
    FIXME("(%s): stub\n", debugstr_w(adapter_name));
    if (!adapter_name) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6CancelOperation(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI Dhcpv6EnableDhcp(LPWSTR adapter_name, BOOL enable)
{
    FIXME("(%s, %d): stub\n", debugstr_w(adapter_name), enable);
    if (!adapter_name) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6EnableTracing(BOOL enable)
{
    FIXME("(%d): stub\n", enable);
    return ERROR_SUCCESS;
}

void WINAPI Dhcpv6FreeCachedParamsData(void *data, void *reserved)
{
    TRACE("(%p, %p)\n", data, reserved);
    HeapFree(GetProcessHeap(), 0, data);
}

void WINAPI Dhcpv6FreeCachedParamsDataEx(void *data)
{
    TRACE("(%p)\n", data);
    HeapFree(GetProcessHeap(), 0, data);
}

void WINAPI Dhcpv6FreeLeaseInfo(void *lease_info)
{
    TRACE("(%p)\n", lease_info);
    HeapFree(GetProcessHeap(), 0, lease_info);
}

void WINAPI Dhcpv6FreeLeaseInfoArray(DWORD count, void **lease_info_array)
{
    DWORD i;
    TRACE("(%lu, %p)\n", count, lease_info_array);
    if (!lease_info_array) return;
    for (i = 0; i < count; i++)
        HeapFree(GetProcessHeap(), 0, lease_info_array[i]);
    HeapFree(GetProcessHeap(), 0, lease_info_array);
}

DWORD WINAPI Dhcpv6GetTraceArray(void *trace_array)
{
    FIXME("(%p): stub\n", trace_array);
    if (!trace_array) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6GetUserClasses(DWORD reserved, LPWSTR adapter_name, DWORD *count, void *classes)
{
    FIXME("(%lu, %s, %p, %p): stub\n", reserved, debugstr_w(adapter_name), count, classes);
    if (count) *count = 0;
    if (!adapter_name || !count) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6IsEnabled(LPWSTR adapter_name, BOOL *enabled)
{
    FIXME("(%s, %p): stub\n", debugstr_w(adapter_name), enabled);
    if (!adapter_name || !enabled) return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI Dhcpv6QueryLeaseInfo(LPWSTR adapter_name, void **lease_info)
{
    FIXME("(%s, %p): stub\n", debugstr_w(adapter_name), lease_info);
    if (lease_info) *lease_info = NULL;
    if (!adapter_name || !lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Dhcpv6QueryLeaseInfoArray(DWORD *count, void ***lease_info_array, void *reserved)
{
    FIXME("(%p, %p, %p): stub\n", count, lease_info_array, reserved);
    if (count) *count = 0;
    if (lease_info_array) *lease_info_array = NULL;
    if (!count || !lease_info_array) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI Dhcpv6ReleaseParameters(LPWSTR adapter_name)
{
    FIXME("(%s): stub\n", debugstr_w(adapter_name));
    if (!adapter_name) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6ReleasePrefix(LPWSTR adapter_name, void *class_id, void *prefix_lease_info)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(adapter_name), class_id, prefix_lease_info);
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6ReleasePrefixEx(LPWSTR adapter_name, void *class_id, void *prefix_lease_info, DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx): stub\n", debugstr_w(adapter_name), class_id, prefix_lease_info, flags);
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RenewPrefix(LPWSTR adapter_name, void *class_id, void *prefix_lease_info,
                               DWORD *time_to_wait, DWORD quick_refresh)
{
    FIXME("(%s, %p, %p, %p, %lu): stub\n",
          debugstr_w(adapter_name), class_id, prefix_lease_info, time_to_wait, quick_refresh);
    if (time_to_wait) *time_to_wait = 0;
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RenewPrefixEx(LPWSTR adapter_name, void *class_id, void *prefix_lease_info,
                                 DWORD *time_to_wait, DWORD quick_refresh, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %lu, %#lx): stub\n",
          debugstr_w(adapter_name), class_id, prefix_lease_info, time_to_wait, quick_refresh, flags);
    if (time_to_wait) *time_to_wait = 0;
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RequestCachedParams(DWORD flags, LPWSTR adapter_name, void *class_id,
                                       void *recvd_params, void *reserved)
{
    FIXME("(%#lx, %s, %p, %p, %p): stub\n", flags, debugstr_w(adapter_name), class_id, recvd_params, reserved);
    if (!adapter_name || !recvd_params) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RequestCachedParamsEx(DWORD flags, LPWSTR adapter_name, void *class_id,
                                         void *recvd_params, void *reserved)
{
    FIXME("(%#lx, %s, %p, %p, %p): stub\n", flags, debugstr_w(adapter_name), class_id, recvd_params, reserved);
    if (!adapter_name || !recvd_params) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RequestParams(BOOL force_new_inform, void *reserved, LPWSTR adapter_name,
                                 void *class_id, void *recd_params, BYTE *buffer,
                                 DWORD *size, DWORD flags)
{
    FIXME("(%d, %p, %s, %p, %p, %p, %p, %#lx): stub\n",
          force_new_inform, reserved, debugstr_w(adapter_name), class_id, recd_params, buffer, size, flags);
    if (size) *size = 0;
    if (!adapter_name || !size) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RequestPrefix(LPWSTR adapter_name, void *class_id, void *prefix_lease_info,
                                 DWORD *time_to_wait)
{
    FIXME("(%s, %p, %p, %p): stub\n", debugstr_w(adapter_name), class_id, prefix_lease_info, time_to_wait);
    if (time_to_wait) *time_to_wait = 0;
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6RequestPrefixEx(LPWSTR adapter_name, void *class_id, void *prefix_lease_info,
                                   DWORD *time_to_wait, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %#lx): stub\n", debugstr_w(adapter_name), class_id, prefix_lease_info, time_to_wait, flags);
    if (time_to_wait) *time_to_wait = 0;
    if (!adapter_name || !prefix_lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI Dhcpv6SetUserClass(DWORD reserved, LPWSTR adapter_name, void *class_id)
{
    FIXME("(%lu, %s, %p): stub\n", reserved, debugstr_w(adapter_name), class_id);
    if (!adapter_name) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
