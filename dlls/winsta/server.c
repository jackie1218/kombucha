/*
 * Winstation server licensing, counters, and internal _WinStation* APIs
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winternl.h"
#include "wine/debug.h"
#include "winsta.h"

WINE_DEFAULT_DEBUG_CHANNEL(winsta);

#define LIC_SERVER_MAGIC 0x574C4943 /* 'WLIC' */

struct licensing_handle
{
    DWORD magic;
    ULONG active_policy;
};

static BOOL g_inet_connector_enabled = FALSE;

static struct licensing_handle *validate_lic(HANDLE h)
{
    struct licensing_handle *lh = (struct licensing_handle *)h;
    if (!lh || lh->magic != LIC_SERVER_MAGIC)
        return NULL;
    return lh;
}

/* Server Licensing APIs */
HANDLE WINAPI ServerLicensingOpenW(LPWSTR server_name)
{
    struct licensing_handle *lh;

    TRACE("(%s)\n", debugstr_w(server_name));

    lh = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*lh));
    if (!lh)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    lh->magic = LIC_SERVER_MAGIC;
    lh->active_policy = 5; /* Per-user / default local workstation policy */
    return (HANDLE)lh;
}

HANDLE WINAPI ServerLicensingOpenA(LPSTR server_name)
{
    WCHAR name_w[MAX_COMPUTERNAME_LENGTH + 3];

    TRACE("(%s)\n", debugstr_a(server_name));

    if (!server_name || !*server_name)
        return ServerLicensingOpenW(NULL);

    if (!MultiByteToWideChar(CP_ACP, 0, server_name, -1, name_w, ARRAY_SIZE(name_w)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    return ServerLicensingOpenW(name_w);
}

void WINAPI ServerLicensingClose(HANDLE server)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p)\n", server);
    if (!lh)
        return;
    lh->magic = 0;
    HeapFree(GetProcessHeap(), 0, lh);
}

NTSTATUS WINAPI ServerLicensingLoadPolicy(HANDLE server, ULONG policy_id)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p, %lu)\n", server, policy_id);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    lh->active_policy = policy_id;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingUnloadPolicy(HANDLE server, ULONG policy_id)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p, %lu)\n", server, policy_id);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingSetPolicy(HANDLE server, ULONG policy_id, PULONG status_out)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p, %lu, %p)\n", server, policy_id, status_out);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    lh->active_policy = policy_id;
    if (status_out)
        *status_out = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingGetPolicy(HANDLE server, PULONG policy_id)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p, %p)\n", server, policy_id);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    if (!policy_id)
        return STATUS_INVALID_PARAMETER;
    *policy_id = lh->active_policy;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingDeactivateCurrentPolicy(HANDLE server)
{
    struct licensing_handle *lh = validate_lic(server);

    TRACE("(%p)\n", server);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    lh->active_policy = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingGetAvailablePolicyIds(HANDLE server, PULONG *policy_ids, PULONG count)
{
    struct licensing_handle *lh = validate_lic(server);
    PULONG arr;

    TRACE("(%p, %p, %p)\n", server, policy_ids, count);
    if (!lh)
        return STATUS_INVALID_HANDLE;
    if (!policy_ids || !count)
        return STATUS_INVALID_PARAMETER;

    arr = HeapAlloc(GetProcessHeap(), 0, sizeof(ULONG));
    if (!arr)
        return STATUS_NO_MEMORY;
    arr[0] = lh->active_policy;
    *policy_ids = arr;
    *count = 1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI ServerLicensingGetPolicyInformationW(HANDLE server, ULONG policy_id,
                                                     PULONG version, PVOID *info)
{
    TRACE("(%p, %lu, %p, %p)\n", server, policy_id, version, info);
    if (!validate_lic(server))
        return STATUS_INVALID_HANDLE;
    if (info) *info = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI ServerLicensingGetPolicyInformationA(HANDLE server, ULONG policy_id,
                                                     PULONG version, PVOID *info)
{
    return ServerLicensingGetPolicyInformationW(server, policy_id, version, info);
}

void WINAPI ServerLicensingFreePolicyInformation(PVOID *info)
{
    TRACE("(%p)\n", info);
    if (info && *info)
    {
        HeapFree(GetProcessHeap(), 0, *info);
        *info = NULL;
    }
}

HRESULT WINAPI ServerLicensingGetAadInfo(HANDLE server, PVOID a, PVOID b, PVOID c)
{
    TRACE("(%p, %p, %p, %p)\n", server, a, b, c);
    return E_NOTIMPL;
}

HRESULT WINAPI ServerLicensingSetAadInfo(HANDLE server, PVOID a, PVOID b, PVOID c)
{
    TRACE("(%p, %p, %p, %p)\n", server, a, b, c);
    return E_NOTIMPL;
}

/* Internet Connector & License APIs */
BOOLEAN WINAPI ServerGetInternetConnectorStatus(HANDLE server, PBOOLEAN enabled, PULONG flags)
{
    TRACE("(%p, %p, %p)\n", server, enabled, flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (enabled) *enabled = g_inet_connector_enabled ? TRUE : FALSE;
    if (flags) *flags = 0;
    return TRUE;
}

BOOLEAN WINAPI ServerSetInternetConnectorStatus(HANDLE server, BOOLEAN enabled, ULONG flags)
{
    TRACE("(%p, %u, %#lx)\n", server, enabled, flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    g_inet_connector_enabled = enabled ? TRUE : FALSE;
    return TRUE;
}

BOOLEAN WINAPI ServerQueryInetConnectorInformationW(HANDLE server, PVOID info, ULONG len, PULONG ret_len)
{
    TRACE("(%p, %p, %lu, %p)\n", server, info, len, ret_len);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (info && len) memset(info, 0, len);
    if (ret_len) *ret_len = len;
    return TRUE;
}

BOOLEAN WINAPI ServerQueryInetConnectorInformationA(HANDLE server, PVOID info, ULONG len, PULONG ret_len)
{
    return ServerQueryInetConnectorInformationW(server, info, len, ret_len);
}

BOOLEAN WINAPI WinStationActivateLicense(HANDLE server, PVOID a, ULONG b, PVOID c)
{
    TRACE("(%p, %p, %lu, %p)\n", server, a, b, c);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationEnumerateLicenses(HANDLE server, PVOID a, PULONG count)
{
    TRACE("(%p, %p, %p)\n", server, a, count);
    if (count) *count = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationGenerateLicense(HANDLE server, PVOID a, ULONG b, PVOID c)
{
    TRACE("(%p, %p, %lu, %p)\n", server, a, b, c);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationInstallLicense(HANDLE server, PVOID a, ULONG b)
{
    TRACE("(%p, %p, %lu)\n", server, a, b);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI WinStationQueryLicense(HANDLE server, PVOID a, ULONG b)
{
    TRACE("(%p, %p, %lu)\n", server, a, b);
    if (a && b) memset(a, 0, b);
    return TRUE;
}

BOOLEAN WINAPI WinStationRemoveLicense(HANDLE server, PVOID a, ULONG b)
{
    TRACE("(%p, %p, %lu)\n", server, a, b);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/* LAN Adapter, Counters, Remote Assistance */
BOOLEAN WINAPI WinStationGetLanAdapterNameW(HANDLE server, ULONG lana, ULONG len,
                                            LPWSTR name, PULONG ret_len, PVOID reserved)
{
    TRACE("(%p, %lu, %lu, %p, %p, %p)\n", server, lana, len, name, ret_len, reserved);
    if (name && len) name[0] = 0;
    if (ret_len) *ret_len = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetLanAdapterNameA(HANDLE server, ULONG lana, ULONG len,
                                            LPSTR name, PULONG ret_len, PVOID reserved)
{
    TRACE("(%p, %lu, %lu, %p, %p, %p)\n", server, lana, len, name, ret_len, reserved);
    if (name && len) name[0] = 0;
    if (ret_len) *ret_len = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationGetTermSrvCountersValue(HANDLE server, ULONG count, PVOID counters)
{
    TRACE("(%p, %lu, %p)\n", server, count, counters);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!counters)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI RemoteAssistancePrepareSystemRestore(PVOID reserved)
{
    TRACE("(%p)\n", reserved);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/* Internal _NWLogon* and _WinStation* APIs */
BOOLEAN WINAPI _NWLogonQueryAdmin(PVOID a, PVOID b, PVOID c)
{
    TRACE("(%p, %p, %p)\n", a, b, c);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _NWLogonSetAdmin(PVOID a, PVOID b, PVOID c)
{
    TRACE("(%p, %p, %p)\n", a, b, c);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationAnnoyancePopup(ULONG a, PVOID b)
{
    TRACE("(%lu, %p)\n", a, b);
    return TRUE;
}

BOOLEAN WINAPI _WinStationBeepOpen(ULONG a, ULONG b, HANDLE *out)
{
    TRACE("(%lu, %lu, %p)\n", a, b, out);
    if (out) *out = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationBreakPoint(HANDLE server, ULONG logon_id, ULONG flags)
{
    TRACE("(%p, %lu, %#lx)\n", server, logon_id, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationCallback(HANDLE server, ULONG logon_id, LPWSTR phone)
{
    TRACE("(%p, %lu, %s)\n", server, logon_id, debugstr_w(phone));
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationCheckForApplicationName(PVOID a, PVOID b, PVOID c, PVOID d,
                                                  PVOID e, PVOID f, PVOID g, PVOID h,
                                                  PVOID i, PVOID j, PVOID k, PVOID l)
{
    TRACE("()\n");
    return FALSE;
}

BOOLEAN WINAPI _WinStationFUSCanRemoteUserDisconnect(ULONG session_id, LPCWSTR user, LPCWSTR domain)
{
    TRACE("(%lu, %s, %s)\n", session_id, debugstr_w(user), debugstr_w(domain));
    return FALSE;
}

BOOLEAN WINAPI _WinStationGetApplicationInfo(HANDLE server, ULONG logon_id, PVOID info, PULONG ret_len)
{
    TRACE("(%p, %lu, %p, %p)\n", server, logon_id, info, ret_len);
    if (ret_len) *ret_len = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI _WinStationNotifyDisconnectPipe(void)
{
    TRACE("()\n");
    SetLastError(ERROR_INVALID_FUNCTION);
    return FALSE;
}

BOOLEAN WINAPI _WinStationNotifyLogoff(void)
{
    TRACE("()\n");
    SetLastError(ERROR_INVALID_FUNCTION);
    return FALSE;
}

BOOLEAN WINAPI _WinStationNotifyLogon(BOOLEAN f_admin, HANDLE token, LPCWSTR domain, LPCWSTR user,
                                      LPCWSTR password, ULONG flags, PVOID config, PVOID reserved)
{
    TRACE("(%u, %p, %s, %s, %#lx)\n", f_admin, token, debugstr_w(domain), debugstr_w(user), flags);
    return TRUE;
}

BOOLEAN WINAPI _WinStationNotifyNewSession(HANDLE server, ULONG logon_id)
{
    TRACE("(%p, %lu)\n", server, logon_id);
    return TRUE;
}

HANDLE WINAPI _WinStationOpenSessionDirectory(HANDLE server, LPWSTR name)
{
    TRACE("(%p, %s)\n", server, debugstr_w(name));
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

BOOLEAN WINAPI _WinStationReInitializeSecurity(HANDLE server)
{
    TRACE("(%p)\n", server);
    return TRUE;
}

BOOLEAN WINAPI _WinStationReadRegistry(PVOID a)
{
    TRACE("(%p)\n", a);
    return TRUE;
}

BOOLEAN WINAPI _WinStationSessionInitialized(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOLEAN WINAPI _WinStationShadowTarget(HANDLE server, ULONG logon_id, ULONG flags, PVOID a,
                                       PVOID b, PVOID c, PVOID d, PVOID e, PVOID f, PVOID g)
{
    TRACE("(%p, %lu, %#lx)\n", server, logon_id, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationShadowTarget2(HANDLE server, ULONG logon_id, ULONG flags, PVOID a,
                                        PVOID b, PVOID c, PVOID d, PVOID e, PVOID f, PVOID g,
                                        PVOID h, PVOID i)
{
    TRACE("(%p, %lu, %#lx)\n", server, logon_id, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationShadowTargetSetup(HANDLE server, ULONG logon_id)
{
    TRACE("(%p, %lu)\n", server, logon_id);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOLEAN WINAPI _WinStationUpdateClientCachedCredentials(HANDLE server, ULONG logon_id, PVOID a,
                                                        PVOID b, PVOID c, PVOID d, PVOID e)
{
    TRACE("(%p, %lu)\n", server, logon_id);
    return TRUE;
}

BOOLEAN WINAPI _WinStationUpdateSettings(HANDLE server, ULONG a, ULONG b)
{
    TRACE("(%p, %lu, %lu)\n", server, a, b);
    return TRUE;
}

BOOLEAN WINAPI _WinStationUpdateUserConfig(PVOID config)
{
    TRACE("(%p)\n", config);
    return TRUE;
}

BOOLEAN WINAPI _WinStationWaitForConnect(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOLEAN WINAPI _WinStationWaitForConnectEx(PVOID a, PVOID b, PVOID c, PVOID d)
{
    TRACE("(%p, %p, %p, %p)\n", a, b, c, d);
    return TRUE;
}
