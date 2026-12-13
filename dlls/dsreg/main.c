/*
 * Azure AD / Workplace Device Registration (dsreg.dll)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dsreg);

HRESULT WINAPI DsrBeginDelegatedWorkplaceJoin(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceAndResourceAccountJoin(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceAndResourceAccountJoinEx(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, p7);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceJoin(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceJoinEx(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceUnjoin(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDeviceUpdate(void *p1, void *p2)
{
    FIXME("(%p, %p) stub\n", p1, p2);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginDiscover(const WCHAR *upn, void *p2, void *p3, void *p4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(upn), p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginPreprovisionedDeviceJoin(void *p1, void *p2, void *p3, void *p4)
{
    FIXME("(%p, %p, %p, %p) stub\n", p1, p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginPreprovisionedDeviceJoinEx(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginRecovery(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginWorkplaceJoin(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginWorkplaceUnjoin(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginWorkplaceUpdate(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrBeginWorkplaceUpdateAik(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrCLI(int argc, WCHAR **argv, void *p3, void *p4)
{
    FIXME("(%d, %p, %p, %p) stub\n", argc, argv, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrCanCurrentUserProvisionNgcKey(BOOL *can_provision)
{
    TRACE("(%p)\n", can_provision);
    if (!can_provision)
        return E_INVALIDARG;
    *can_provision = FALSE;
    return S_OK;
}

HRESULT WINAPI DsrCanCurrentUserResetNgcKey(const WCHAR *upn, BOOL *can_reset, DWORD *reason)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(upn), can_reset, reason);
    if (!can_reset)
        return E_INVALIDARG;
    *can_reset = FALSE;
    if (reason)
        *reason = 0;
    return S_OK;
}

HRESULT WINAPI DsrDeviceHostNameUpdate(const WCHAR *hostname, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(hostname), flags);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrEndRecovery(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

void WINAPI DsrFreeCxhScenarioInfo(void *info)
{
    TRACE("(%p)\n", info);
    if (info)
        HeapFree(GetProcessHeap(), 0, info);
}

void WINAPI DsrFreeDiscoveryMetadata(void *metadata)
{
    TRACE("(%p)\n", metadata);
    if (metadata)
        HeapFree(GetProcessHeap(), 0, metadata);
}

void WINAPI DsrFreeJoinInfo(void *join_info)
{
    TRACE("(%p)\n", join_info);
    if (join_info)
        HeapFree(GetProcessHeap(), 0, join_info);
}

void WINAPI DsrFreeJoinInfoEx(void *join_info)
{
    TRACE("(%p)\n", join_info);
    if (join_info)
        HeapFree(GetProcessHeap(), 0, join_info);
}

HRESULT WINAPI DsrGetCurrentUserNgcProvisionStatus(DWORD *status, void *extra)
{
    FIXME("(%p, %p) stub\n", status, extra);
    if (!status)
        return E_INVALIDARG;
    *status = 0;
    return S_OK;
}

HRESULT WINAPI DsrGetCxhScenarioInfo(const WCHAR *scenario, void **info)
{
    FIXME("(%s, %p) stub\n", debugstr_w(scenario), info);
    if (!info)
        return E_INVALIDARG;
    *info = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DsrGetDomainRegistrationConfig(const WCHAR *domain, void *config)
{
    FIXME("(%s, %p) stub\n", debugstr_w(domain), config);
    if (!config)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DsrGetJoinInfo(const WCHAR *tenant_id, void **join_info)
{
    TRACE("(%s, %p)\n", debugstr_w(tenant_id), join_info);
    if (!join_info)
        return E_INVALIDARG;
    *join_info = NULL;
    return S_OK;
}

HRESULT WINAPI DsrGetJoinInfoEx(const WCHAR *tenant_id, DWORD flags, void **join_info)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(tenant_id), flags, join_info);
    if (!join_info)
        return E_INVALIDARG;
    *join_info = NULL;
    return S_OK;
}

HRESULT WINAPI DsrGetPrtAuthorityInfo(const WCHAR *authority, void *info)
{
    FIXME("(%s, %p) stub\n", debugstr_w(authority), info);
    if (!info)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DsrGetResourceAccount(void *info)
{
    FIXME("(%p) stub\n", info);
    if (!info)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DsrGetResourceAccountInfo(const WCHAR *account, void *p2, void *p3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(account), p2, p3);
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI DsrIsDeviceJoined(BOOL *is_joined, BOOL *is_workplace_joined)
{
    TRACE("(%p, %p)\n", is_joined, is_workplace_joined);
    if (is_joined)
        *is_joined = FALSE;
    if (is_workplace_joined)
        *is_workplace_joined = FALSE;
    return S_OK;
}

HRESULT WINAPI DsrIsDeviceJoinedEx(void *param, BOOL *is_joined, BOOL *is_workplace_joined)
{
    TRACE("(%p, %p, %p)\n", param, is_joined, is_workplace_joined);
    if (is_joined)
        *is_joined = FALSE;
    if (is_workplace_joined)
        *is_workplace_joined = FALSE;
    return S_OK;
}

HRESULT WINAPI DsrIsWorkplaceJoined(const WCHAR *upn, BOOL *is_joined, void *extra)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(upn), is_joined, extra);
    if (is_joined)
        *is_joined = FALSE;
    return S_OK;
}

HRESULT WINAPI DsrProvisionResourceAccountCredentials(void *p1, void *p2, void *p3, void *p4)
{
    FIXME("(%p, %p, %p, %p) stub\n", p1, p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrRemoveResourceAccountCredentials(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DsrSaveDeviceTokenProperties(void *props)
{
    FIXME("(%p) stub\n", props);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI DsrSaveWorkplaceTokenProperties(void *props)
{
    FIXME("(%p) stub\n", props);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT __cdecl DsrWriteAutoJoinSvcAdminEvent(DWORD event_id, DWORD count, ...)
{
    TRACE("(%lu, %lu, ...)\n", event_id, count);
    return S_OK;
}

HRESULT __cdecl DsrWriteAutoJoinSvcDebugEvent(DWORD event_id, DWORD count, ...)
{
    TRACE("(%lu, %lu, ...)\n", event_id, count);
    return S_OK;
}

HRESULT WINAPI DsrWriteAutoJoinSvcTriggerEvent(DWORD event_id)
{
    TRACE("(%lu)\n", event_id);
    return S_OK;
}

HRESULT WINAPI FidoDeregisterKey(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, p7);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FidoRegisterKey(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6,
        void *p7, void *p8, void *p9, void *p10, void *p11, void *p12, void *p13, void *p14,
        void *p15, void *p16)
{
    FIXME("(%p, %p, %p, %p, ...) stub\n", p1, p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI NgcDeregisterKey(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, p7);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI NgcGetKeyId(const WCHAR *key_name, WCHAR **key_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_name), key_id);
    if (!key_id)
        return E_INVALIDARG;
    *key_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI NgcGetLogonCertPolicy(const WCHAR *upn, void *p2, void *p3, void *p4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(upn), p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI NgcGetStatistics(void *stats)
{
    FIXME("(%p) stub\n", stats);
    if (!stats)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI NgcIncrementPinRetryAttempts(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI NgcNeedProvision(BOOL *need_provision)
{
    TRACE("(%p)\n", need_provision);
    if (!need_provision)
        return E_INVALIDARG;
    *need_provision = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcNeedProvisionForAccount(BOOL *need_provision)
{
    TRACE("(%p)\n", need_provision);
    if (!need_provision)
        return E_INVALIDARG;
    *need_provision = FALSE;
    return S_OK;
}

HRESULT WINAPI NgcReadRegistryValue(const WCHAR *value_name, DWORD *value)
{
    FIXME("(%s, %p) stub\n", debugstr_w(value_name), value);
    if (!value_name || !value)
        return E_INVALIDARG;
    *value = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI NgcRegisterKey(DWORD flags, void *p2, void *p3, void *p4, void *p5,
        void *p6, void *p7, void *p8, void *p9, void *p10)
{
    FIXME("(%#lx, %p, %p, %p, ...) stub\n", flags, p2, p3, p4);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI NgcResetPinRetryAttempts(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI NgcUpdateCertEnrollStatistics(void *stats)
{
    FIXME("(%p) stub\n", stats);
    return S_OK;
}

HRESULT WINAPI NgcUpdateStatistics(void *stats)
{
    FIXME("(%p) stub\n", stats);
    return S_OK;
}
