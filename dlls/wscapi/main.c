/*
 * Windows Security Center API (wscapi.dll)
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wscapi);

/* Standard WSC COM CLSID/IID/LIBID data exports */
const GUID CLSID_WSCDefaultProduct = { 0x2981a36e, 0xf22d, 0x11e5, { 0x9c, 0xe9, 0x5e, 0x55, 0x17, 0x50, 0x7c, 0x66 } };
const GUID CLSID_WSCProductList = { 0x17072f7b, 0x9abe, 0x4a74, { 0xa2, 0x61, 0x1e, 0xb7, 0x6b, 0x55, 0x10, 0x7a } };
const GUID IID_IWSCDefaultProduct = { 0x0476d69c, 0xf21a, 0x11e5, { 0x9c, 0xe9, 0x5e, 0x55, 0x17, 0x50, 0x7c, 0x66 } };
const GUID IID_IWSCProductList = { 0x722a338c, 0x6e8e, 0x4e72, { 0xac, 0x27, 0x14, 0x17, 0xfb, 0x0c, 0x81, 0xc2 } };
const GUID IID_IWscProduct = { 0x8c38232e, 0x3a45, 0x4a27, { 0x92, 0xb0, 0x1a, 0x16, 0xa9, 0x75, 0xf6, 0x69 } };
const GUID LIBID_wscAPILib = { 0xb52a4496, 0x7753, 0x4f74, { 0xbe, 0x64, 0xc2, 0x07, 0x2e, 0x30, 0x81, 0x22 } };

#define WSC_REG_MAGIC 0x57534352 /* 'WSCR' */

struct wsc_registration
{
    DWORD magic;
    void *callback;
    void *context;
    DWORD flags;
};

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI WscGetAntiMalwareUri(WCHAR **uri)
{
    FIXME("(%p) stub\n", uri);
    if (uri)
        *uri = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WscGetSecurityProviderHealth(DWORD providers, DWORD *health)
{
    TRACE("(%#lx, %p)\n", providers, health);
    if (!health)
        return E_INVALIDARG;
    *health = 0; /* WSC_SECURITY_PROVIDER_HEALTH_GOOD */
    return S_OK;
}

HRESULT WINAPI WscQueryAntiMalwareUri(void)
{
    FIXME("() stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI WscRegisterForChanges(void *reserved, HANDLE *registration,
        LPTHREAD_START_ROUTINE callback, void *context)
{
    struct wsc_registration *reg;

    TRACE("(%p, %p, %p, %p)\n", reserved, registration, callback, context);
    if (reserved || !registration || !callback)
        return E_INVALIDARG;

    reg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*reg));
    if (!reg)
        return E_OUTOFMEMORY;

    reg->magic = WSC_REG_MAGIC;
    reg->callback = callback;
    reg->context = context;
    *registration = reg;
    return S_OK;
}

HRESULT WINAPI WscRegisterForUserNotifications(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI WscUnRegisterChanges(HANDLE registration)
{
    struct wsc_registration *reg = registration;

    TRACE("(%p)\n", registration);
    if (!reg || reg->magic != WSC_REG_MAGIC)
        return E_INVALIDARG;
    reg->magic = 0;
    HeapFree(GetProcessHeap(), 0, reg);
    return S_OK;
}

HRESULT WINAPI wscAntiSpywareGetStatus(void **products, DWORD *count)
{
    FIXME("(%p, %p) stub\n", products, count);
    if (!products || !count)
        return E_INVALIDARG;
    *products = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI wscAntiVirusExpiredBeyondThreshold(ULONGLONG threshold, BOOL *expired)
{
    FIXME("(%I64u, %p) stub\n", threshold, expired);
    if (!expired)
        return E_INVALIDARG;
    *expired = FALSE;
    return S_OK;
}

HRESULT WINAPI wscAntiVirusGetStatus(void **products, DWORD *count)
{
    FIXME("(%p, %p) stub\n", products, count);
    if (!products || !count)
        return E_INVALIDARG;
    *products = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI wscAutoUpdatesEnableScheduledMode(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI wscAutoUpdatesGetStatus(DWORD *status)
{
    FIXME("(%p) stub\n", status);
    if (!status)
        return E_INVALIDARG;
    *status = 0;
    return S_OK;
}

HRESULT WINAPI wscFirewallGetStatus(void **products, DWORD *count)
{
    FIXME("(%p, %p) stub\n", products, count);
    if (!products || !count)
        return E_INVALIDARG;
    *products = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI wscGeneralSecurityGetStatus(void *status, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", status, flags);
    if (!status)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI wscGetAlertStatus(DWORD *status, DWORD *flags)
{
    FIXME("(%p, %p) stub\n", status, flags);
    if (status)
        *status = 0;
    if (flags)
        *flags = 0;
    return S_OK;
}

HRESULT WINAPI wscIcfEnable(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI wscIeSettingsFix(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI wscInitiateOfflineCleaning(const WCHAR *product_id, const WCHAR *param)
{
    FIXME("(%s, %s) stub\n", debugstr_w(product_id), debugstr_w(param));
    return E_NOTIMPL;
}

HRESULT WINAPI wscIsDefenderAntivirusSupported(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI wscLaunchAdminMakeDefaultUI(const WCHAR *product_id)
{
    FIXME("(%s) stub\n", debugstr_w(product_id));
    return E_NOTIMPL;
}

HRESULT WINAPI wscLuaSettingsFix(void *param)
{
    FIXME("(%p) stub\n", param);
    return S_OK;
}

HRESULT WINAPI wscMakeDefaultProductRequest(DWORD provider)
{
    FIXME("(%#lx) stub\n", provider);
    return E_NOTIMPL;
}

HRESULT WINAPI wscNotifyUserForNearExpiration(DWORD days)
{
    FIXME("(%lu) stub\n", days);
    return S_OK;
}

HRESULT WINAPI wscOverrideComponentStatus(DWORD component, DWORD status)
{
    FIXME("(%#lx, %#lx) stub\n", component, status);
    return S_OK;
}

HRESULT WINAPI wscPing(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI wscProductInfoFree(void *products, DWORD count)
{
    TRACE("(%p, %lu)\n", products, count);
    return S_OK;
}

HRESULT WINAPI wscRegisterChangeNotification(HANDLE *registration, DWORD flags)
{
    struct wsc_registration *reg;

    TRACE("(%p, %#lx)\n", registration, flags);
    if (!registration)
        return E_INVALIDARG;

    reg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*reg));
    if (!reg)
        return E_OUTOFMEMORY;

    reg->magic = WSC_REG_MAGIC;
    reg->flags = flags;
    *registration = reg;
    return S_OK;
}

HRESULT WINAPI wscRegisterSecurityProduct(DWORD provider, const WCHAR *display_name,
        const WCHAR *exe_path, DWORD flags, DWORD reserved)
{
    FIXME("(%#lx, %s, %s, %#lx, %#lx) stub\n", provider, debugstr_w(display_name),
          debugstr_w(exe_path), flags, reserved);
    if (!display_name)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI wscSetDefaultProduct(DWORD provider, const WCHAR *product_id)
{
    FIXME("(%#lx, %s) stub\n", provider, debugstr_w(product_id));
    return E_NOTIMPL;
}

HRESULT WINAPI wscShowAMSCN(DWORD flags, void *param)
{
    FIXME("(%#lx, %p) stub\n", flags, param);
    return S_OK;
}

HRESULT WINAPI wscUnRegisterChangeNotification(HANDLE registration)
{
    return WscUnRegisterChanges(registration);
}

HRESULT WINAPI wscUnregisterSecurityProduct(DWORD provider)
{
    FIXME("(%#lx) stub\n", provider);
    return E_NOTIMPL;
}

HRESULT WINAPI wscUpdateProductStatus(DWORD provider, DWORD status, DWORD signature_status)
{
    FIXME("(%#lx, %#lx, %#lx) stub\n", provider, status, signature_status);
    return E_NOTIMPL;
}

HRESULT WINAPI wscUpdateProductSubStatus(DWORD provider, DWORD sub_status)
{
    FIXME("(%#lx, %#lx) stub\n", provider, sub_status);
    return E_NOTIMPL;
}
