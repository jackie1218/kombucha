/*
 * Mobile Device Management Registration API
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

WINE_DEFAULT_DEBUG_CHANNEL(mdmreg);

#define MENROLL_E_DEVICENOTENROLLED      ((HRESULT)0x8018000a)
#define MENROLL_E_NOTSUPPORTED           ((HRESULT)0x80180025)
#define DeviceRegistrationBasicInfo      1

HRESULT WINAPI FindDiscoveryService(const WCHAR *upn, DWORD *count, WCHAR ***urls)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(upn), count, urls);

    if (!upn || !count || !urls)
        return E_INVALIDARG;

    *count = 0;
    *urls = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DiscoverManagementServiceEx(const WCHAR *upn, const WCHAR *discovery_uri,
        void **mgmt_info)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(upn), debugstr_w(discovery_uri), mgmt_info);

    if (!upn || !mgmt_info)
        return E_INVALIDARG;

    *mgmt_info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DiscoverManagementService(const WCHAR *upn, void **mgmt_info)
{
    TRACE("(%s, %p)\n", debugstr_w(upn), mgmt_info);
    return DiscoverManagementServiceEx(upn, NULL, mgmt_info);
}

HRESULT WINAPI GetDeviceManagementConfigInfo(const WCHAR *provider_id, DWORD *cch,
        WCHAR *config_info)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(provider_id), cch, config_info);

    if (!provider_id || !cch)
        return E_INVALIDARG;

    *cch = 0;
    if (config_info)
        config_info[0] = 0;
    return MENROLL_E_DEVICENOTENROLLED;
}

HRESULT WINAPI GetDeviceRegistrationInfo(DWORD info_class, void **pp_info)
{
    FIXME("(%lu, %p) stub\n", info_class, pp_info);

    if (info_class != DeviceRegistrationBasicInfo || !pp_info)
        return E_INVALIDARG;

    *pp_info = NULL;
    return MENROLL_E_DEVICENOTENROLLED;
}

HRESULT WINAPI GetManagementAppHyperlink(DWORD cch, WCHAR *hyperlink)
{
    FIXME("(%lu, %p) stub\n", cch, hyperlink);

    if (!cch || !hyperlink)
        return E_INVALIDARG;

    hyperlink[0] = 0;
    return MENROLL_E_DEVICENOTENROLLED;
}

HRESULT WINAPI IsDeviceRegisteredWithManagement(BOOL *registered, DWORD cch_upn, WCHAR *upn)
{
    TRACE("(%p, %lu, %p)\n", registered, cch_upn, upn);

    if (!registered)
        return E_INVALIDARG;

    *registered = FALSE;
    if (upn && cch_upn)
        upn[0] = 0;
    return S_OK;
}

HRESULT WINAPI IsManagementRegistrationAllowed(BOOL *allowed)
{
    TRACE("(%p)\n", allowed);

    if (!allowed)
        return E_INVALIDARG;

    *allowed = FALSE;
    return S_OK;
}

HRESULT WINAPI IsMdmUxWithoutAadAllowed(BOOL *allowed)
{
    TRACE("(%p)\n", allowed);

    if (!allowed)
        return E_INVALIDARG;

    *allowed = FALSE;
    return S_OK;
}

HRESULT WINAPI RegisterDeviceWithManagement(const WCHAR *upn, const WCHAR *mdm_service_uri,
        const WCHAR *access_token)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(upn), debugstr_w(mdm_service_uri), access_token);

    if (!upn || !mdm_service_uri || !access_token)
        return E_INVALIDARG;

    return MENROLL_E_NOTSUPPORTED;
}

HRESULT WINAPI RegisterDeviceWithManagementUsingAADCredentials(HANDLE user_token)
{
    FIXME("(%p) stub\n", user_token);
    return MENROLL_E_NOTSUPPORTED;
}

HRESULT WINAPI RegisterDeviceWithManagementUsingAADDeviceCredentials(void)
{
    FIXME("() stub\n");
    return MENROLL_E_NOTSUPPORTED;
}

HRESULT WINAPI RegisterDeviceWithManagementUsingAADDeviceCredentials2(const WCHAR *mdm_app_id)
{
    FIXME("(%s) stub\n", debugstr_w(mdm_app_id));
    return MENROLL_E_NOTSUPPORTED;
}

HRESULT WINAPI SetDeviceManagementConfigInfo(const WCHAR *provider_id, const WCHAR *config_info)
{
    FIXME("(%s, %s) stub\n", debugstr_w(provider_id), debugstr_w(config_info));

    if (!provider_id)
        return E_INVALIDARG;

    return MENROLL_E_DEVICENOTENROLLED;
}

HRESULT WINAPI SetManagedExternally(BOOL is_managed_externally)
{
    FIXME("(%d) stub\n", is_managed_externally);
    return E_NOTIMPL;
}

HRESULT WINAPI UnregisterDeviceWithManagement(const WCHAR *enrollment_id)
{
    FIXME("(%s) stub\n", debugstr_w(enrollment_id));
    return MENROLL_E_DEVICENOTENROLLED;
}
