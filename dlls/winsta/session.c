/*
 * Winstation session management, messaging, shadow, and virtual channel APIs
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "wine/debug.h"
#include "winsta.h"

WINE_DEFAULT_DEBUG_CHANNEL(winsta);

static BOOL g_child_sessions_enabled = FALSE;

/* Session state & control */
BOOLEAN WINAPI WinStationConnectW(HANDLE server, ULONG logon_id, ULONG target_logon_id,
                                  LPWSTR password, BOOLEAN wait)
{
    TRACE("(%p, %lu, %lu, %p, %u)\n", server, logon_id, target_logon_id, password, wait);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationConnectA(HANDLE server, ULONG logon_id, ULONG target_logon_id,
                                  LPSTR password, BOOLEAN wait)
{
    TRACE("(%p, %lu, %lu, %p, %u)\n", server, logon_id, target_logon_id, password, wait);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationConnectEx(PVOID a, PVOID b)
{
    TRACE("(%p, %p)\n", a, b);
    SetLastError(ERROR_INVALID_FUNCTION);
    return TRUE;
}

BOOLEAN WINAPI WinStationConnectCallback(HANDLE server, ULONG logon_id, ULONG target_logon_id,
                                         PVOID callback, PVOID context)
{
    TRACE("(%p, %lu, %lu, %p, %p)\n", server, logon_id, target_logon_id, callback, context);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationConnectAndLockDesktop(HANDLE server, ULONG logon_id)
{
    TRACE("(%p, %lu)\n", server, logon_id);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationDisconnect(HANDLE server, ULONG logon_id, BOOLEAN wait)
{
    TRACE("(%p, %lu, %u)\n", server, logon_id, wait);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationReset(HANDLE server, ULONG logon_id, BOOLEAN wait)
{
    TRACE("(%p, %lu, %u)\n", server, logon_id, wait);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationRenameW(HANDLE server, LPWSTR old_name, LPWSTR new_name)
{
    TRACE("(%p, %s, %s)\n", server, debugstr_w(old_name), debugstr_w(new_name));
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!old_name || !new_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOLEAN WINAPI WinStationRenameA(HANDLE server, LPSTR old_name, LPSTR new_name)
{
    TRACE("(%p, %s, %s)\n", server, debugstr_a(old_name), debugstr_a(new_name));
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!old_name || !new_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOLEAN WINAPI WinStationAutoReconnect(ULONG flags)
{
    TRACE("(%#lx)\n", flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationCheckAccess(HANDLE token, ULONG session_id, ACCESS_MASK desired_access)
{
    TRACE("(%p, %lu, %#lx)\n", token, session_id, desired_access);
    return TRUE;
}

BOOLEAN WINAPI WinStationCheckLoopBack(HANDLE server, ULONG logon_id, ULONG target_logon_id,
                                       PBOOLEAN is_loopback)
{
    TRACE("(%p, %lu, %lu, %p)\n", server, logon_id, target_logon_id, is_loopback);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (is_loopback)
        *is_loopback = FALSE;
    return TRUE;
}

BOOLEAN WINAPI WinStationIsSessionPermitted(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOLEAN WINAPI WinStationIsHelpAssistantSession(HANDLE server, ULONG logon_id)
{
    TRACE("(%p, %lu)\n", server, logon_id);
    return FALSE;
}

BOOLEAN WINAPI WinStationIsBoundToCacheTerminal(PBOOLEAN bound)
{
    TRACE("(%p)\n", bound);
    if (!bound)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *bound = FALSE;
    return TRUE;
}

BOOLEAN WINAPI WinStationConsumeCacheSession(void)
{
    TRACE("()\n");
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

/* Child / headless / container / glass sessions */
BOOLEAN WINAPI WinStationEnableChildSessions(BOOLEAN enable)
{
    TRACE("(%u)\n", enable);
    g_child_sessions_enabled = enable ? TRUE : FALSE;
    return TRUE;
}

BOOLEAN WINAPI WinStationIsChildSessionsEnabled(PBOOLEAN enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *enabled = g_child_sessions_enabled ? TRUE : FALSE;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetChildSessionId(PULONG session_id)
{
    TRACE("(%p)\n", session_id);
    if (!session_id)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *session_id = 0xFFFFFFFF;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetParentSessionId(ULONG session_id, PULONG parent_id)
{
    TRACE("(%lu, %p)\n", session_id, parent_id);
    if (!parent_id)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *parent_id = 0xFFFFFFFF;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationCreateChildSessionTransport(LPCWSTR name, PVOID out)
{
    TRACE("(%s, %p)\n", debugstr_w(name), out);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationCreateAgentSessionTransport(LPCWSTR name, PVOID out)
{
    TRACE("(%s, %p)\n", debugstr_w(name), out);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationCreateHeadlessSession(PVOID params, PULONG session_id)
{
    TRACE("(%p, %p)\n", params, session_id);
    if (session_id) *session_id = 0xFFFFFFFF;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationStopHeadlessSession(ULONG session_id)
{
    TRACE("(%lu)\n", session_id);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationEnumerateContainerSessions(PVOID *sessions, PULONG count)
{
    TRACE("(%p, %p)\n", sessions, count);
    if (!sessions || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *sessions = NULL;
    *count = 0;
    return TRUE;
}

HRESULT WINAPI WinStationPreCreateGlassReplacementSession(ULONG a, PVOID b, PULONG session_id)
{
    TRACE("(%lu, %p, %p)\n", a, b, session_id);
    if (session_id) *session_id = 0xFFFFFFFF;
    return E_NOTIMPL;
}

HRESULT WINAPI WinStationPreCreateGlassReplacementSessionEx(ULONG a, PVOID b, PVOID c, PULONG session_id)
{
    TRACE("(%lu, %p, %p, %p)\n", a, b, c, session_id);
    if (session_id) *session_id = 0xFFFFFFFF;
    return E_NOTIMPL;
}

HRESULT WINAPI WinStationTerminateGlassReplacementSession(ULONG session_id)
{
    TRACE("(%lu)\n", session_id);
    return E_NOTIMPL;
}

/* Session capabilities, properties, terminal info, and user data */
BOOLEAN WINAPI WinStationGetCurrentSessionCapabilities(ULONG flags, PULONG capabilities)
{
    TRACE("(%#lx, %p)\n", flags, capabilities);
    if (!capabilities)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *capabilities = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetCurrentSessionTerminalName(LPWSTR name)
{
    TRACE("(%p)\n", name);
    if (!name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    lstrcpyW(name, L"Console");
    return TRUE;
}

BOOLEAN WINAPI WinStationGetConnectionProperty(ULONG session_id, const GUID *prop_id, PVOID *val_out)
{
    TRACE("(%lu, %s, %p)\n", session_id, debugstr_guid(prop_id), val_out);
    if (val_out) *val_out = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetCurrentSessionConnectionProperty(const GUID *prop_id, PVOID *val_out)
{
    return WinStationGetConnectionProperty(winsta_get_console_session_id(), prop_id, val_out);
}

BOOLEAN WINAPI WinStationGetDeviceId(HANDLE server, ULONG logon_id, LPWSTR buf, PULONG buf_len)
{
    TRACE("(%p, %lu, %p, %p)\n", server, logon_id, buf, buf_len);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (buf_len) *buf_len = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetInitialApplication(HANDLE server, ULONG logon_id, LPWSTR app,
                                               ULONG app_len, PULONG ret_len)
{
    TRACE("(%p, %lu, %p, %lu, %p)\n", server, logon_id, app, app_len, ret_len);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (app && app_len) app[0] = 0;
    if (ret_len) *ret_len = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetInitialApplicationEnvironmentVariables(ULONG logon_id, PVOID *env_out)
{
    TRACE("(%lu, %p)\n", logon_id, env_out);
    if (env_out) *env_out = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetSpecialSessionFlags(ULONG session_id, PULONG flags)
{
    TRACE("(%lu, %p)\n", session_id, flags);
    if (!flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *flags = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetMachinePolicy(HANDLE server, PVOID policy)
{
    TRACE("(%p, %p)\n", server, policy);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!policy)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationGetUserProfile(HANDLE server, ULONG logon_id, PVOID profile, PVOID out)
{
    TRACE("(%p, %lu, %p, %p)\n", server, logon_id, profile, out);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetUserCertificates(PVOID *certs)
{
    TRACE("(%p)\n", certs);
    if (certs) *certs = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetUserCredentials(PVOID *creds)
{
    TRACE("(%p)\n", creds);
    if (creds) *creds = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationQueryLogonCredentialsW(PVOID creds)
{
    TRACE("(%p)\n", creds);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetRedirectAuthInfo(ULONG a, ULONG b, PVOID c, PULONG d, PVOID e, PULONG f)
{
    TRACE("(%lu, %lu, %p, %p, %p, %p)\n", a, b, c, d, e, f);
    if (d) *d = 0;
    if (f) *f = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetRestrictedLogonInfo(ULONG session_id, PVOID info)
{
    TRACE("(%lu, %p)\n", session_id, info);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationQuerySessionVirtualIP(HANDLE server, ULONG logon_id, ULONG family, PVOID addr)
{
    TRACE("(%p, %lu, %lu, %p)\n", server, logon_id, family, addr);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationQueryAllowConcurrentConnections(void)
{
    TRACE("()\n");
    SetLastError(ERROR_INVALID_FUNCTION);
    return FALSE;
}

BOOLEAN WINAPI WinStationQueryEnforcementCore(HANDLE server, LPCWSTR policy, PVOID a, PVOID b,
                                              PVOID c, PVOID d)
{
    TRACE("(%p, %s, %p, %p, %p, %p)\n", server, debugstr_w(policy), a, b, c, d);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationQueryUpdateRequired(HANDLE server, PBOOLEAN required)
{
    TRACE("(%p, %p)\n", server, required);
    if (required) *required = FALSE;
    return TRUE;
}

/* Shadowing */
BOOLEAN WINAPI WinStationShadow(HANDLE server, LPWSTR target_server, ULONG target_logon_id,
                                BYTE hotkey, USHORT hotkey_mod)
{
    TRACE("(%p, %s, %lu, %u, %u)\n", server, debugstr_w(target_server), target_logon_id,
          hotkey, hotkey_mod);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationShadowStop(HANDLE server, ULONG logon_id, BOOLEAN wait)
{
    TRACE("(%p, %lu, %u)\n", server, logon_id, wait);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationShadowStop2(void)
{
    TRACE("()\n");
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

HRESULT WINAPI WinStationShadowAccessCheck(ULONG session_id, ULONG flags)
{
    TRACE("(%lu, %#lx)\n", session_id, flags);
    return E_ACCESSDENIED;
}

HRESULT WINAPI WinStationRcmShadow2(ULONG a, ULONG b, ULONG c, ULONG d, PVOID e, PVOID f)
{
    TRACE("(%lu, %lu, %lu, %lu, %p, %p)\n", a, b, c, d, e, f);
    return E_NOTIMPL;
}

/* Messaging & Virtual Channels */
BOOLEAN WINAPI WinStationSendMessageW(HANDLE server, ULONG logon_id, LPWSTR title, ULONG title_len,
                                      LPWSTR message, ULONG msg_len, ULONG style, ULONG timeout,
                                      PULONG response, BOOLEAN do_not_wait)
{
    TRACE("(%p, %lu, %s, %s, %#lx, %lu)\n", server, logon_id, debugstr_w(title),
          debugstr_w(message), style, timeout);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (response)
        *response = 1; /* IDOK */
    return TRUE;
}

BOOLEAN WINAPI WinStationSendMessageA(HANDLE server, ULONG logon_id, LPSTR title, ULONG title_len,
                                      LPSTR message, ULONG msg_len, ULONG style, ULONG timeout,
                                      PULONG response, BOOLEAN do_not_wait)
{
    TRACE("(%p, %lu, %s, %s, %#lx, %lu)\n", server, logon_id, debugstr_a(title),
          debugstr_a(message), style, timeout);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (response)
        *response = 1; /* IDOK */
    return TRUE;
}

BOOLEAN WINAPI WinStationSendWindowMessage(HANDLE server, ULONG logon_id, ULONG timeout,
                                           ULONG flags, ULONG msg, ULONG wparam, ULONG lparam,
                                           PULONG result)
{
    TRACE("(%p, %lu, %lu, %#lx, %#lx, %#lx, %#lx, %p)\n", server, logon_id, timeout,
          flags, msg, wparam, lparam, result);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (result) *result = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationBroadcastSystemMessage(HANDLE server, BOOLEAN send_to_all, ULONG session_id,
                                                ULONG timeout, DWORD flags, DWORD *recipients,
                                                ULONG msg, WPARAM wparam, LPARAM lparam,
                                                LONG *response)
{
    TRACE("(%p, %u, %lu, %lu, %#lx, %p, %#lx)\n", server, send_to_all, session_id, timeout,
          flags, recipients, msg);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (response) *response = 1;
    return TRUE;
}

HANDLE WINAPI WinStationVirtualOpen(HANDLE server, ULONG logon_id, LPSTR virtual_name)
{
    TRACE("(%p, %lu, %s)\n", server, logon_id, debugstr_a(virtual_name));
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

HANDLE WINAPI WinStationVirtualOpenEx(HANDLE server, ULONG logon_id, LPSTR virtual_name, ULONG flags)
{
    TRACE("(%p, %lu, %s, %#lx)\n", server, logon_id, debugstr_a(virtual_name), flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

/* Shutdown, events, services session switching, winlogon/redirect/render */
BOOLEAN WINAPI WinStationShutdownSystem(HANDLE server, ULONG shutdown_flags)
{
    TRACE("(%p, %#lx)\n", server, shutdown_flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_PRIVILEGE_NOT_HELD);
    return FALSE;
}

BOOLEAN WINAPI WinStationSystemShutdownStarted(ULONG flags)
{
    TRACE("(%#lx)\n", flags);
    return TRUE;
}

BOOLEAN WINAPI WinStationSystemShutdownWait(ULONG timeout, PULONG flags)
{
    TRACE("(%lu, %p)\n", timeout, flags);
    if (flags) *flags = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationWaitSystemEvent(HANDLE server, ULONG event_mask, PULONG event_flags)
{
    TRACE("(%p, %#lx, %p)\n", server, event_mask, event_flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!event_flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *event_flags = 0;
    return TRUE;
}

HRESULT WINAPI WinStationSwitchToServicesSession(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI WinStationRevertFromServicesSession(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI WinStationReportLoggedOnCompleted(void)
{
    TRACE("()\n");
    return S_OK;
}

BOOLEAN WINAPI WinStationReportUIResult(ULONG a, ULONG b, ULONG c)
{
    TRACE("(%lu, %lu, %lu)\n", a, b, c);
    return TRUE;
}

BOOLEAN WINAPI WinStationGetLastWinlogonNotification(ULONG a, PVOID b, PVOID c, PVOID d, PVOID e)
{
    TRACE("(%lu, %p, %p, %p, %p)\n", a, b, c, d, e);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationSetLastWinlogonNotification(ULONG a, PVOID b, ULONG c)
{
    TRACE("(%lu, %p, %lu)\n", a, b, c);
    return TRUE;
}

BOOLEAN WINAPI WinStationSetAutologonPassword(LPCWSTR user, LPCWSTR password)
{
    TRACE("(%s, %p)\n", debugstr_w(user), password);
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOLEAN WINAPI WinStationSetPoolCount(HANDLE server, ULONG logon_id, ULONG count)
{
    TRACE("(%p, %lu, %lu)\n", server, logon_id, count);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

HRESULT WINAPI WinStationSetRenderHint(UINT64 *hint_id, HWND hwnd, DWORD flags, DWORD data_len, BYTE *data)
{
    TRACE("(%p, %p, %#lx, %lu, %p)\n", hint_id, hwnd, flags, data_len, data);
    if (hint_id)
        *hint_id = 0;
    return S_OK;
}

BOOLEAN WINAPI WinStationNegotiateSession(HANDLE server, ULONG logon_id, ULONG a, PVOID b, PVOID c, PVOID d)
{
    TRACE("(%p, %lu, %lu, %p, %p, %p)\n", server, logon_id, a, b, c, d);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationNtsdDebug(HANDLE server, ULONG logon_id, ULONG process_id, ULONG dbg_port, PVOID reserved)
{
    TRACE("(%p, %lu, %lu, %lu, %p)\n", server, logon_id, process_id, dbg_port, reserved);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationUserLoginAccessCheck(HANDLE server, ULONG logon_id, HANDLE token, ACCESS_MASK access)
{
    TRACE("(%p, %lu, %p, %#lx)\n", server, logon_id, token, access);
    return TRUE;
}

BOOLEAN WINAPI WinStationVerify(HANDLE server, ULONG a, PVOID b, ULONG c, PVOID d, PULONG e)
{
    TRACE("(%p, %lu, %p, %lu, %p, %p)\n", server, a, b, c, d, e);
    if (e) *e = 0;
    return FALSE;
}

/* Logon / Shell redirection helpers */
HRESULT WINAPI WinStationRedirectErrorMessage(ULONG a, LPCWSTR b)
{
    TRACE("(%lu, %s)\n", a, debugstr_w(b));
    return S_OK;
}

HRESULT WINAPI WinStationRedirectLogonBeginPainting(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI WinStationRedirectLogonError(ULONG a, ULONG b, LPCWSTR c, LPCWSTR d, ULONG e, PULONG f)
{
    TRACE("(%lu, %lu, %s, %s, %lu, %p)\n", a, b, debugstr_w(c), debugstr_w(d), e, f);
    if (f) *f = 0;
    return S_OK;
}

HRESULT WINAPI WinStationRedirectLogonMessage(LPCWSTR a, LPCWSTR b, ULONG c, PULONG d)
{
    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(a), debugstr_w(b), c, d);
    if (d) *d = 0;
    return S_OK;
}

HRESULT WINAPI WinStationRedirectLogonStatus(LPCWSTR status, PULONG flags)
{
    TRACE("(%s, %p)\n", debugstr_w(status), flags);
    return S_OK;
}

HRESULT WINAPI WinStationRedirectShellExecute(LPCWSTR verb, LPCWSTR file, LPCWSTR params)
{
    TRACE("(%s, %s, %s)\n", debugstr_w(verb), debugstr_w(file), debugstr_w(params));
    return E_NOTIMPL;
}
