/*
 * WinRT Windows.ApplicationModel.Store Implementation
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

#include "initguid.h"
#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(store);

LONG store_module_ref = 0;

HRESULT store_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

HRESULT store_create_hstring_from_wstr(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

HRESULT store_dup_hstring(HSTRING src, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!src)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsDuplicateString(src, out);
}

HRESULT store_get_current_pfn(WCHAR *buf, UINT32 *len)
{
    LONG res;

    if (!buf || !len || !*len) return E_INVALIDARG;
    res = GetCurrentPackageFamilyName(len, buf);
    if (res != ERROR_SUCCESS)
    {
        buf[0] = 0;
        return HRESULT_FROM_WIN32(res);
    }
    return S_OK;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", store_module_ref);
    return store_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);

    /* Windows.ApplicationModel.Store.Preview */
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_StoreConfiguration))
        return IActivationFactory_QueryInterface(store_configuration_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_WebAuthenticationCoreManagerHelper))
        return IActivationFactory_QueryInterface(web_auth_helper_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_StorePreview))
        return IActivationFactory_QueryInterface(store_preview_factory, &IID_IActivationFactory, (void **)factory);

    /* Windows.ApplicationModel.Store.LicenseManagement */
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_LicenseManagement_LicenseManager))
        return IActivationFactory_QueryInterface(license_manager_factory, &IID_IActivationFactory, (void **)factory);

    /* Windows.Services.Store */
    if (!wcscmp(buffer, RuntimeClass_Windows_Services_Store_StoreContext))
        return IActivationFactory_QueryInterface(store_context_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_Services_Store_StorePurchaseProperties))
        return IActivationFactory_QueryInterface(store_purchase_properties_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_Services_Store_StorePackageInstallOptions))
        return IActivationFactory_QueryInterface(store_package_install_options_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_Services_Store_StoreProductOptions))
        return IActivationFactory_QueryInterface(store_product_options_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_Services_Store_StoreRequestHelper))
        return IActivationFactory_QueryInterface(store_request_helper_factory, &IID_IActivationFactory, (void **)factory);

    /* Windows.ApplicationModel.Store */
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_CurrentApp))
        return IActivationFactory_QueryInterface(current_app_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_ProductPurchaseDisplayProperties))
        return IActivationFactory_QueryInterface(product_purchase_display_properties_factory, &IID_IActivationFactory, (void **)factory);

    FIXME("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
