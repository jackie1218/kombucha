/*
 * Remote Access Connection Manager (RASMAN)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "raserror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rasman);

struct ras_ipaddr
{
    BYTE data[20];
};

static LONG rasman_refcount = 0;

BOOL WINAPI IsRasmanProcess(void)
{
    TRACE("()\n");
    return FALSE;
}

DWORD WINAPI RasInitialize(void)
{
    TRACE("()\n");
    InterlockedIncrement(&rasman_refcount);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasInitializeNoWait(void)
{
    TRACE("()\n");
    InterlockedIncrement(&rasman_refcount);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasmanUninitialize(void)
{
    TRACE("()\n");
    if (rasman_refcount > 0)
        InterlockedDecrement(&rasman_refcount);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasReferenceRasman(BOOL reference)
{
    TRACE("(%d)\n", reference);
    if (reference)
        InterlockedIncrement(&rasman_refcount);
    else if (rasman_refcount > 0)
        InterlockedDecrement(&rasman_refcount);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetNumPortOpen(void)
{
    TRACE("()\n");
    return 0;
}

DWORD WINAPI RasGetBuffer(BYTE **buffer, WORD *size)
{
    DWORD alloc_size;
    BYTE *mem;

    TRACE("(%p, %p)\n", buffer, size);

    if (!buffer || !size)
        return ERROR_INVALID_PARAMETER;

    alloc_size = *size ? *size : 1500;
    mem = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, alloc_size);
    if (!mem)
        return ERROR_OUTOFMEMORY;

    *buffer = mem;
    *size = (WORD)alloc_size;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasFreeBuffer(BYTE *buffer)
{
    TRACE("(%p)\n", buffer);

    if (!buffer)
        return ERROR_INVALID_PARAMETER;

    HeapFree(GetProcessHeap(), 0, buffer);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasPortEnum(BYTE *reserved, BYTE *buffer, DWORD *size, DWORD *entries)
{
    TRACE("(%p, %p, %p, %p)\n", reserved, buffer, size, entries);

    if (!size || !entries)
        return ERROR_INVALID_PARAMETER;

    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasDeviceEnum(BYTE *reserved, LPSTR device_type, BYTE *buffer, DWORD *size, DWORD *entries)
{
    TRACE("(%p, %s, %p, %p, %p)\n", reserved, debugstr_a(device_type), buffer, size, entries);

    if (!size || !entries)
        return ERROR_INVALID_PARAMETER;

    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasConnectionEnum(BYTE *reserved, DWORD *size, DWORD *entries)
{
    TRACE("(%p, %p, %p)\n", reserved, size, entries);

    if (!size || !entries)
        return ERROR_INVALID_PARAMETER;

    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumLanNets(DWORD *count, BYTE *lana)
{
    TRACE("(%p, %p)\n", count, lana);

    if (!count)
        return ERROR_INVALID_PARAMETER;

    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasProtocolEnum(BYTE *reserved, BYTE *buffer, DWORD *size)
{
    TRACE("(%p, %p, %p)\n", reserved, buffer, size);

    if (!size)
        return ERROR_INVALID_PARAMETER;

    *size = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasActivateRoute(HANDLE port, DWORD protocol, PVOID info, PVOID config)
{
    FIXME("(%p, %lu, %p, %p): stub\n", port, protocol, info, config);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasActivateRouteEx(HANDLE port, DWORD protocol, PVOID info, PVOID config, DWORD framing)
{
    FIXME("(%p, %lu, %p, %p, %#lx): stub\n", port, protocol, info, config, framing);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasActivateRouteEx2(HANDLE port, DWORD protocol, PVOID info, PVOID config, DWORD framing)
{
    FIXME("(%p, %lu, %p, %p, %#lx): stub\n", port, protocol, info, config, framing);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasAllocateRoute(HANDLE port, DWORD protocol, BOOL wrknet, PVOID info)
{
    FIXME("(%p, %lu, %d, %p): stub\n", port, protocol, wrknet, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasDeAllocateRoute(HANDLE port, DWORD protocol)
{
    FIXME("(%p, %lu): stub\n", port, protocol);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasAddConnectionPort(HANDLE conn, HANDLE port, DWORD subentry)
{
    FIXME("(%p, %p, %lu): stub\n", conn, port, subentry);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasAddNotification(HANDLE port, HANDLE event, DWORD flags)
{
    FIXME("(%p, %p, %#lx): stub\n", port, event, flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasAddNotificationEx(HANDLE port, HANDLE event, PVOID arg3, GUID guid,
                                  DWORD flags, PVOID context)
{
    FIXME("(%p, %p, %p, %s, %#lx, %p): stub\n", port, event, arg3,
          debugstr_guid(&guid), flags, context);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasRemoveNotificationEx(HANDLE handle)
{
    FIXME("(%p): stub\n", handle);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRequestNotification(HANDLE port, HANDLE event)
{
    FIXME("(%p, %p): stub\n", port, event);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasAllocInterfaceLuidIndex(DWORD if_type, PVOID luid_index)
{
    FIXME("(%lu, %p): stub\n", if_type, luid_index);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasFreeInterfaceLuidIndex(DWORD if_type, PVOID luid_index)
{
    FIXME("(%lu, %p): stub\n", if_type, luid_index);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasApplyPostConnectActions(HANDLE conn)
{
    FIXME("(%p): stub\n", conn);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasBundleClearStatistics(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasBundleClearStatisticsEx(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasBundleGetPort(HANDLE bundle, HANDLE *port)
{
    FIXME("(%p, %p): stub\n", bundle, port);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasBundleGetStatistics(HANDLE port, BYTE *stat, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, stat, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasBundleGetStatisticsEx(HANDLE port, BYTE *stat, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, stat, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasClearPortUserData(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasCompressionGetInfo(HANDLE port, PVOID send_info, PVOID recv_info)
{
    FIXME("(%p, %p, %p): stub\n", port, send_info, recv_info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasCompressionSetInfo(HANDLE port, PVOID send_info, PVOID recv_info)
{
    FIXME("(%p, %p, %p): stub\n", port, send_info, recv_info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasConnectionGetStatistics(HANDLE conn, PVOID stat)
{
    FIXME("(%p, %p): stub\n", conn, stat);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasCreateConnection(HANDLE *conn, DWORD subentries, DWORD *subentry_ids,
                                 DWORD flags, DWORD dial_mode, PVOID guid_entry,
                                 PVOID pbk_path, PVOID entry_name, PVOID ref_entry,
                                 PVOID user_data, PVOID arg11)
{
    FIXME("(%p, %lu, %p, %#lx, %lu, %p, %p, %p, %p, %p, %p): stub\n",
          conn, subentries, subentry_ids, flags, dial_mode, guid_entry,
          pbk_path, entry_name, ref_entry, user_data, arg11);
    if (conn) *conn = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasDestroyConnection(HANDLE conn)
{
    FIXME("(%p): stub\n", conn);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasRefConnection(HANDLE conn, BOOL add_ref, DWORD *refcount)
{
    FIXME("(%p, %d, %p): stub\n", conn, add_ref, refcount);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasDeleteIkev2PskPolicy(PVOID policy)
{
    FIXME("(%p): stub\n", policy);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasPlumbIkev2PskPolicy(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasDeviceConnect(HANDLE port, LPSTR device_type, LPSTR device_name,
                              DWORD timeout, HANDLE notifier)
{
    FIXME("(%p, %s, %s, %lu, %p): stub\n", port, debugstr_a(device_type),
          debugstr_a(device_name), timeout, notifier);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasDeviceGetInfo(HANDLE port, LPSTR device_type, LPSTR device_name,
                              BYTE *info, DWORD *size)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", port, debugstr_a(device_type),
          debugstr_a(device_name), info, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasDeviceSetInfo(HANDLE port, LPSTR device_type, LPSTR device_name, PVOID info)
{
    FIXME("(%p, %s, %s, %p): stub\n", port, debugstr_a(device_type), debugstr_a(device_name), info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasDeviceSetInfoSafe(HANDLE port, LPSTR device_type, LPSTR device_name, PVOID info)
{
    FIXME("(%p, %s, %s, %p): stub\n", port, debugstr_a(device_type), debugstr_a(device_name), info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasDoIke(HANDLE port, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", port, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasEnableIpSec(HANDLE port, BOOL enable, BOOL server, DWORD flags)
{
    FIXME("(%p, %d, %d, %#lx): stub\n", port, enable, server, flags);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasEnumConnectionPorts(HANDLE conn, BYTE *ports, DWORD *size, DWORD *entries)
{
    FIXME("(%p, %p, %p, %p): stub\n", conn, ports, size, entries);
    if (size) *size = 0;
    if (entries) *entries = 0;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasFindPrerequisiteEntry(HANDLE conn, HANDLE *prereq)
{
    FIXME("(%p, %p): stub\n", conn, prereq);
    return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
}

DWORD WINAPI RasPortBundle(HANDLE port1, HANDLE port2)
{
    FIXME("(%p, %p): stub\n", port1, port2);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortCancelReceive(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortClearStatistics(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortClose(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasServerPortClose(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortConnectComplete(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortDisconnect(HANDLE port, HANDLE event)
{
    FIXME("(%p, %p): stub\n", port, event);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortEnumProtocols(HANDLE port, PVOID protocols, DWORD *count)
{
    FIXME("(%p, %p, %p): stub\n", port, protocols, count);
    if (count) *count = 0;
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortFree(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetBundle(HANDLE port, HANDLE *bundle, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", port, bundle, arg3);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetBundledPort(HANDLE port, HANDLE *bundled_port)
{
    FIXME("(%p, %p): stub\n", port, bundled_port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetFramingEx(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetInfo(HANDLE port, BYTE *info, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, info, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetProtocolCompression(HANDLE port, DWORD protocol, PVOID send_info, PVOID recv_info)
{
    FIXME("(%p, %lu, %p, %p): stub\n", port, protocol, send_info, recv_info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetStatistics(HANDLE port, BYTE *stat, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, stat, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortGetStatisticsEx(HANDLE port, BYTE *stat, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, stat, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortListen(HANDLE port, DWORD timeout, HANDLE notifier)
{
    FIXME("(%p, %lu, %p): stub\n", port, timeout, notifier);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortOpen(LPSTR port_name, HANDLE *port, HANDLE notifier)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_a(port_name), port, notifier);
    if (port) *port = NULL;
    return ERROR_PORT_NOT_FOUND;
}

DWORD WINAPI RasPortOpenEx(LPSTR port_name, DWORD open_flags, HANDLE *port, HANDLE notifier, DWORD *open_instances)
{
    FIXME("(%s, %#lx, %p, %p, %p): stub\n", debugstr_a(port_name), open_flags, port, notifier, open_instances);
    if (port) *port = NULL;
    return ERROR_PORT_NOT_FOUND;
}

DWORD WINAPI RasPortReceive(HANDLE port, BYTE *buffer, WORD *size, DWORD timeout, HANDLE notifier)
{
    FIXME("(%p, %p, %p, %lu, %p): stub\n", port, buffer, size, timeout, notifier);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortReceiveEx(HANDLE port, BYTE *buffer, WORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, buffer, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortReserve(LPSTR port_name, HANDLE *port)
{
    FIXME("(%s, %p): stub\n", debugstr_a(port_name), port);
    if (port) *port = NULL;
    return ERROR_PORT_NOT_FOUND;
}

DWORD WINAPI RasPortRetrieveUserData(HANDLE port, BYTE *data, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, data, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortSend(HANDLE port, BYTE *buffer, WORD size)
{
    FIXME("(%p, %p, %u): stub\n", port, buffer, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortSetFraming(HANDLE port, DWORD send_bits, DWORD recv_bits, DWORD send_accm)
{
    FIXME("(%p, %#lx, %#lx, %#lx): stub\n", port, send_bits, recv_bits, send_accm);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortSetFramingEx(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortSetInfo(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortSetProtocolCompression(HANDLE port, DWORD protocol, PVOID send_info, PVOID recv_info)
{
    FIXME("(%p, %lu, %p, %p): stub\n", port, protocol, send_info, recv_info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasPortStoreUserData(HANDLE port, BYTE *data, DWORD size)
{
    FIXME("(%p, %p, %lu): stub\n", port, data, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolCallback(HANDLE port, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", port, arg2);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolChangePassword(HANDLE port, LPCWSTR user, LPCWSTR old_pw, LPCWSTR new_pw)
{
    FIXME("(%p, %s, %p, %p): stub\n", port, debugstr_w(user), old_pw, new_pw);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasProtocolGetInfo(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolRetry(HANDLE port, LPCWSTR user, LPCWSTR password, LPCWSTR domain)
{
    FIXME("(%p, %s, %p, %s): stub\n", port, debugstr_w(user), password, debugstr_w(domain));
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolStart(HANDLE port, PVOID arg2, PVOID arg3, DWORD arg4,
                              PVOID arg5, PVOID arg6, PVOID arg7, DWORD arg8,
                              DWORD arg9, PVOID arg10, DWORD arg11, PVOID arg12,
                              PVOID arg13, PVOID arg14)
{
    FIXME("(%p, %p, %p, %#lx, %p, %p, %p, %#lx, %#lx, %p, %#lx, %p, %p, %p): stub\n",
          port, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11, arg12, arg13, arg14);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolStarted(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolStop(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasProtocolUpdateConnection(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetTunnelEndPoints(HANDLE port, DWORD flags, struct ras_ipaddr local_ep,
                                   struct ras_ipaddr remote_ep)
{
    FIXME("(%p, %#lx, %p, %p): stub\n", port, flags, &local_ep, &remote_ep);
    return ERROR_PORT_NOT_OPEN;
}
