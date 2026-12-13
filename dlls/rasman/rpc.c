/*
 * Remote Access Connection Manager (RASMAN) - RPC, Config, and Security Helpers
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
#include "raserror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rasman);

DWORD WINAPI RasGetAutoTriggerData(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasGetCalledIdInfo(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasGetConnectInfo(HANDLE port, BYTE *buffer, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", port, buffer, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetConnectionParams(HANDLE conn, PVOID params)
{
    FIXME("(%p, %p): stub\n", conn, params);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetConnectionUserData(HANDLE conn, DWORD tag, BYTE *data, DWORD *size)
{
    FIXME("(%p, %#lx, %p, %p): stub\n", conn, tag, data, size);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetCustomScriptDll(PVOID arg1)
{
    FIXME("(%p): stub\n", arg1);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetDevConfig(HANDLE port, LPSTR device_type, BYTE *config, DWORD *size, PVOID arg5)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", port, debugstr_a(device_type), config, size, arg5);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetDevConfigEx(HANDLE port, LPSTR device_type, BYTE *config, DWORD *size)
{
    FIXME("(%p, %s, %p, %p): stub\n", port, debugstr_a(device_type), config, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetDeviceConfigInfo(HANDLE port, DWORD *version, DWORD *size, DWORD *count, BYTE *data)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", port, version, size, count, data);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetDeviceName(DWORD device_type, LPSTR name)
{
    FIXME("(%lu, %p): stub\n", device_type, name);
    return ERROR_DEVICE_DOES_NOT_EXIST;
}

DWORD WINAPI RasGetDeviceNameW(DWORD device_type, LPWSTR name)
{
    FIXME("(%lu, %p): stub\n", device_type, name);
    return ERROR_DEVICE_DOES_NOT_EXIST;
}

DWORD WINAPI RasGetUnicodeDeviceName(DWORD device_type, LPWSTR name)
{
    FIXME("(%lu, %p): stub\n", device_type, name);
    return ERROR_DEVICE_DOES_NOT_EXIST;
}

DWORD WINAPI RasGetDialMachineEventContext(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasGetDialParams(DWORD uid, DWORD *mask, PVOID params)
{
    FIXME("(%lu, %p, %p): stub\n", uid, mask, params);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetEapUIData(HANDLE token, PVOID pbk, PVOID entry, PVOID data, DWORD *size, PVOID arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p): stub\n", token, pbk, entry, data, size, arg6);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetEapUserInfo(HANDLE token, PVOID pbk, PVOID entry, DWORD flags, BYTE *info, DWORD *size)
{
    FIXME("(%p, %p, %p, %#lx, %p, %p): stub\n", token, pbk, entry, flags, info, size);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetFramingCapabilities(HANDLE port, PVOID caps)
{
    FIXME("(%p, %p): stub\n", port, caps);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetHConnFromEntry(HANDLE *conn, LPCWSTR pbk, LPCWSTR entry)
{
    FIXME("(%p, %s, %s): stub\n", conn, debugstr_w(pbk), debugstr_w(entry));
    if (conn) *conn = NULL;
    return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
}

DWORD WINAPI RasGetHportFromConnection(HANDLE conn, HANDLE *port)
{
    FIXME("(%p, %p): stub\n", conn, port);
    if (port) *port = NULL;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetInfo(PVOID reserved, HANDLE port, PVOID info)
{
    FIXME("(%p, %p, %p): stub\n", reserved, port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetInfoEx(PVOID reserved, PVOID info, DWORD *count)
{
    FIXME("(%p, %p, %p): stub\n", reserved, info, count);
    if (count) *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetKey(HANDLE port, PVOID arg2, PVOID arg3, PVOID arg4)
{
    FIXME("(%p, %p, %p, %p): stub\n", port, arg2, arg3, arg4);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetNdiswanDriverCaps(PVOID reserved, PVOID caps)
{
    FIXME("(%p, %p): stub\n", reserved, caps);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasGetNotificationEntry(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetPortDialParams(HANDLE port, DWORD *mask, PVOID params)
{
    FIXME("(%p, %p, %p): stub\n", port, mask, params);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetPortUserData(HANDLE port, DWORD tag, BYTE *data, DWORD *size)
{
    FIXME("(%p, %#lx, %p, %p): stub\n", port, tag, data, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetProtocolInfo(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetTimeSinceLastActivity(HANDLE port, DWORD *time_ms)
{
    FIXME("(%p, %p): stub\n", port, time_ms);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasGetTriggerAuthData(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasGetUserCredentials(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4,
                                   PVOID arg5, PVOID arg6, PVOID arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RasIsPulseDial(HANDLE port, BOOL *pulse)
{
    FIXME("(%p, %p): stub\n", port, pulse);
    if (pulse) *pulse = FALSE;
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasIsTrustedCustomDll(LPCWSTR path, BOOL *trusted, PVOID reserved)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(path), trusted, reserved);
    if (trusted) *trusted = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasLinkGetStatistics(HANDLE conn, HANDLE subentry, PVOID stat)
{
    FIXME("(%p, %p, %p): stub\n", conn, subentry, stat);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasNQMEnterNotify(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRPCBind(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasReferenceCustomCount(HANDLE conn, BOOL add_ref, DWORD *count, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %d, %p, %p, %p): stub\n", conn, add_ref, count, arg4, arg5);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasRegisterPnPEvent(HANDLE event, BOOL register_event)
{
    FIXME("(%p, %d): stub\n", event, register_event);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRegisterPnPHandler(PVOID handler, DWORD op, BOOL register_handler)
{
    FIXME("(%p, %lu, %d): stub\n", handler, op, register_handler);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRegisterRedialCallback(PVOID callback)
{
    FIXME("(%p): stub\n", callback);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcConnect(LPCWSTR server_name, HANDLE *server)
{
    FIXME("(%s, %p): stub\n", debugstr_w(server_name), server);
    if (!server) return ERROR_INVALID_PARAMETER;
    *server = (HANDLE)(ULONG_PTR)1;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcConnectServer(LPCWSTR server_name, HANDLE *server)
{
    return RasRpcConnect(server_name, server);
}

DWORD WINAPI RasRpcDisconnect(HANDLE server)
{
    FIXME("(%p): stub\n", server);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcDisconnectServer(HANDLE server)
{
    return RasRpcDisconnect(server);
}

DWORD WINAPI RasRpcDeleteEntry(HANDLE server, LPCWSTR pbk, LPCWSTR entry)
{
    FIXME("(%p, %s, %s): stub\n", server, debugstr_w(pbk), debugstr_w(entry));
    return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
}

DWORD WINAPI RasRpcRemoteRasDeleteEntry(HANDLE server, LPCWSTR pbk, LPCWSTR entry)
{
    return RasRpcDeleteEntry(server, pbk, entry);
}

DWORD WINAPI RasRpcDeviceEnum(HANDLE server, LPSTR device_type, BYTE *buffer, DWORD *size, DWORD *entries)
{
    TRACE("(%p, %s, %p, %p, %p)\n", server, debugstr_a(device_type), buffer, size, entries);
    if (!size || !entries) return ERROR_INVALID_PARAMETER;
    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcEnumConnections(HANDLE server, BYTE *buffer, DWORD *size, DWORD *entries, DWORD level)
{
    TRACE("(%p, %p, %p, %p, %lu)\n", server, buffer, size, entries, level);
    if (!size || !entries) return ERROR_INVALID_PARAMETER;
    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcGetCountryInfo(HANDLE server, BYTE *info, DWORD *size)
{
    FIXME("(%p, %p, %p): stub\n", server, info, size);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasRpcGetDevConfig(HANDLE server, HANDLE port, LPSTR device_type, BYTE *config, DWORD *size)
{
    FIXME("(%p, %p, %s, %p, %p): stub\n", server, port, debugstr_a(device_type), config, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasRpcGetErrorString(DWORD error, LPWSTR buffer, DWORD size, PVOID reserved)
{
    FIXME("(%lu, %p, %lu, %p): stub\n", error, buffer, size, reserved);
    if (!buffer || !size) return ERROR_INVALID_PARAMETER;
    buffer[0] = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcGetInstalledProtocols(HANDLE server)
{
    TRACE("(%p)\n", server);
    return 0;
}

DWORD WINAPI RasRpcGetInstalledProtocolsEx(HANDLE server, BOOL router, BOOL client, BOOL ras_server)
{
    TRACE("(%p, %d, %d, %d)\n", server, router, client, ras_server);
    return 0;
}

DWORD WINAPI RasRpcGetSystemDirectory(HANDLE server, LPWSTR buffer, DWORD size)
{
    UINT len;

    TRACE("(%p, %p, %lu)\n", server, buffer, size);
    if (!buffer || !size) return ERROR_INVALID_PARAMETER;

    len = GetSystemDirectoryW(buffer, size);
    if (!len) return GetLastError();
    if (len >= size) return ERROR_INSUFFICIENT_BUFFER;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcRemoteGetSystemDirectory(HANDLE server, LPWSTR buffer, DWORD size)
{
    return RasRpcGetSystemDirectory(server, buffer, size);
}

DWORD WINAPI RasRpcGetUserPreferences(HANDLE server, PVOID prefs, DWORD mode)
{
    FIXME("(%p, %p, %lu): stub\n", server, prefs, mode);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasRpcRemoteGetUserPreferences(HANDLE server, PVOID prefs, DWORD mode)
{
    return RasRpcGetUserPreferences(server, prefs, mode);
}

DWORD WINAPI RasRpcSetUserPreferences(HANDLE server, PVOID prefs, DWORD mode)
{
    FIXME("(%p, %p, %lu): stub\n", server, prefs, mode);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasRpcRemoteSetUserPreferences(HANDLE server, PVOID prefs, DWORD mode)
{
    return RasRpcSetUserPreferences(server, prefs, mode);
}

DWORD WINAPI RasRpcGetVersion(HANDLE server, DWORD *version)
{
    TRACE("(%p, %p)\n", server, version);
    if (!version) return ERROR_INVALID_PARAMETER;
    *version = 5;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcPortEnum(HANDLE server, BYTE *buffer, DWORD *size, DWORD *entries)
{
    TRACE("(%p, %p, %p, %p)\n", server, buffer, size, entries);
    if (!size || !entries) return ERROR_INVALID_PARAMETER;
    *size = 0;
    *entries = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRpcPortGetInfo(HANDLE server, HANDLE port, BYTE *info, DWORD *size)
{
    FIXME("(%p, %p, %p, %p): stub\n", server, port, info, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasRpcUnloadDll(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSecurityDialogGetInfo(HANDLE port, PVOID info)
{
    FIXME("(%p, %p): stub\n", port, info);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSecurityDialogReceive(HANDLE port, BYTE *buffer, WORD *size, DWORD timeout, HANDLE event)
{
    FIXME("(%p, %p, %p, %lu, %p): stub\n", port, buffer, size, timeout, event);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSecurityDialogSend(HANDLE port, BYTE *buffer, WORD size)
{
    FIXME("(%p, %p, %u): stub\n", port, buffer, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSendCreds(HANDLE port, PVOID creds)
{
    FIXME("(%p, %p): stub\n", port, creds);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSendNotification(PVOID notif)
{
    FIXME("(%p): stub\n", notif);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSendProtocolResultToRasman(HANDLE port, PVOID result)
{
    FIXME("(%p, %p): stub\n", port, result);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetAddressDisable(LPCWSTR address, BOOL disable)
{
    FIXME("(%s, %d): stub\n", debugstr_w(address), disable);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetAdvConnectionParams(PVOID params)
{
    FIXME("(%p): stub\n", params);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetCachedCredentials(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetCalledIdInfo(PVOID arg1, PVOID arg2, PVOID arg3, DWORD arg4)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetCommSettings(HANDLE port, PVOID settings, PVOID reserved)
{
    FIXME("(%p, %p, %p): stub\n", port, settings, reserved);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetConnectionParams(HANDLE conn, PVOID params)
{
    FIXME("(%p, %p): stub\n", conn, params);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasSetConnectionUserData(HANDLE conn, DWORD tag, BYTE *data, DWORD size)
{
    FIXME("(%p, %#lx, %p, %lu): stub\n", conn, tag, data, size);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasSetDevConfig(HANDLE port, LPSTR device_type, BYTE *config, DWORD size)
{
    FIXME("(%p, %s, %p, %lu): stub\n", port, debugstr_a(device_type), config, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetDeviceConfigInfo(HANDLE port, DWORD *version, DWORD size, BYTE *data)
{
    FIXME("(%p, %p, %lu, %p): stub\n", port, version, size, data);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetDialMachineEventHandle(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4,
                                          PVOID arg5, PVOID arg6, PVOID arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetDialParams(DWORD uid, DWORD mask, PVOID params, BOOL delete_user)
{
    FIXME("(%lu, %#lx, %p, %d): stub\n", uid, mask, params, delete_user);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetEapInfo(HANDLE port, DWORD subentry, DWORD size, BYTE *data, DWORD flags, PVOID arg6)
{
    FIXME("(%p, %lu, %lu, %p, %#lx, %p): stub\n", port, subentry, size, data, flags, arg6);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetEapUIData(HANDLE token, PVOID pbk, PVOID entry, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", token, pbk, entry, flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetEapUserInfo(HANDLE token, PVOID pbk, PVOID entry, DWORD flags,
                               BYTE *info, DWORD size, DWORD arg7)
{
    FIXME("(%p, %p, %p, %#lx, %p, %lu, %#lx): stub\n", token, pbk, entry, flags, info, size, arg7);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetEncPassword(HANDLE port, LPCWSTR password, DWORD flags)
{
    FIXME("(%p, %p, %#lx): stub\n", port, password, flags);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetIPAddresses(HANDLE port, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", port, arg2, arg3, arg4, arg5);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetKey(HANDLE port, PVOID arg2, PVOID arg3, DWORD arg4)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", port, arg2, arg3, arg4);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetPortUserData(HANDLE port, DWORD tag, BYTE *data, DWORD size)
{
    FIXME("(%p, %#lx, %p, %lu): stub\n", port, tag, data, size);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetRouterUsage(HANDLE port, BOOL router)
{
    FIXME("(%p, %d): stub\n", port, router);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasSetTriggerAuthData(PVOID arg1, PVOID arg2, PVOID arg3, DWORD arg4)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSetVpnClientConnectionType(PVOID arg1, PVOID arg2, DWORD arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %lu, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSignalActionRequired(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5, PVOID arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasSignalMonitorThreadExit(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSignalNewConnection(HANDLE conn)
{
    FIXME("(%p): stub\n", conn);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasStartProtocolRenegotiation(HANDLE port)
{
    FIXME("(%p): stub\n", port);
    return ERROR_PORT_NOT_OPEN;
}

DWORD WINAPI RasStartRasAutoIfRequired(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasUpdateAutoTriggerRegKeys(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4,
                                         PVOID arg5, PVOID arg6, PVOID arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasUpdateAutoTriggerRegKeysEx(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4,
                                           PVOID arg5, PVOID arg6, PVOID arg7, PVOID arg8)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasUpdateDefaultRouteSettings(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasUpdateQoSPolicies(PVOID arg1)
{
    FIXME("(%p): stub\n", arg1);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasVpnIkeGetNewTunnelId(PVOID tunnel_id)
{
    FIXME("(%p): stub\n", tunnel_id);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RasVpnIkeGetPCscf(PVOID pcscf)
{
    FIXME("(%p): stub\n", pcscf);
    return ERROR_NOT_SUPPORTED;
}
