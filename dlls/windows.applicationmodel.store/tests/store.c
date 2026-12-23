/*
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

#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_ApplicationModel
#include "windows.applicationmodel.h"
#define WIDL_using_Windows_ApplicationModel_Store
#define WIDL_using_Windows_ApplicationModel_Store_LicenseManagement
#define WIDL_using_Windows_ApplicationModel_Store_Preview
#include "windows.applicationmodel.store.h"
#define WIDL_using_Windows_Services_Store
#include "windows.services.store.h"

#include "wine/test.h"

static void test_StoreConfiguration(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_Store_Preview_StoreConfiguration;
    IActivationFactory *factory = NULL;
    IStoreConfigurationStatics *cfg1 = NULL;
    IStoreConfigurationStatics2 *cfg2 = NULL;
    IStoreConfigurationStatics3 *cfg3 = NULL;
    IStoreConfigurationStatics4 *cfg4 = NULL;
    IStoreConfigurationStatics5 *cfg5 = NULL;
    IStoreHardwareManufacturerInfo *hw = NULL;
    IAsyncOperation_IVectorView_StoreSystemFeature *filter_op = NULL;
    IVectorView_StoreSystemFeature *unsupported = NULL;
    IAgileObject *agile = NULL;
    HSTRING str, test_id, out_id = NULL, mfr = NULL, model = NULL;
    boolean flag = FALSE;
    UINT32 count = 99;
    HRESULT hr;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(StoreConfiguration) got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    hr = IActivationFactory_QueryInterface(factory, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    if (agile) IAgileObject_Release(agile);

    hr = IActivationFactory_QueryInterface(factory, &IID_IStoreConfigurationStatics, (void **)&cfg1);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStoreConfigurationStatics2, (void **)&cfg2);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStoreConfigurationStatics3, (void **)&cfg3);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStoreConfigurationStatics4, (void **)&cfg4);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IStoreConfigurationStatics5, (void **)&cfg5);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    if (cfg1 && cfg3 && cfg4)
    {
        hr = WindowsCreateString(L"test-web-account-id", 19, &test_id);
        ok(hr == S_OK, "got hr %#lx.\n", hr);

        hr = IStoreConfigurationStatics_SetStoreWebAccountId(cfg1, test_id);
        ok(hr == S_OK, "got hr %#lx.\n", hr);

        hr = IStoreConfigurationStatics3_HasStoreWebAccount(cfg3, &flag);
        ok(hr == S_OK && flag == TRUE, "HasStoreWebAccount got hr %#lx, flag %d.\n", hr, flag);

        flag = FALSE;
        hr = IStoreConfigurationStatics_IsStoreWebAccountId(cfg1, test_id, &flag);
        ok(hr == S_OK && flag == TRUE, "IsStoreWebAccountId got hr %#lx, flag %d.\n", hr, flag);

        hr = IStoreConfigurationStatics4_GetStoreWebAccountId(cfg4, &out_id);
        ok(hr == S_OK && out_id != NULL, "GetStoreWebAccountId got hr %#lx.\n", hr);
        if (out_id)
        {
            ok(!wcscmp(WindowsGetStringRawBuffer(out_id, NULL), L"test-web-account-id"),
                    "unexpected web account id.\n");
            WindowsDeleteString(out_id);
        }

        /* Clean up test value */
        hr = IStoreConfigurationStatics_SetStoreWebAccountId(cfg1, NULL);
        ok(hr == S_OK, "got hr %#lx.\n", hr);
        WindowsDeleteString(test_id);

        flag = TRUE;
        hr = IStoreConfigurationStatics4_ShouldRestrictToEnterpriseStoreOnly(cfg4, &flag);
        ok(hr == S_OK && flag == FALSE, "got hr %#lx, flag %d.\n", hr, flag);
    }

    if (cfg1)
    {
        hr = IStoreConfigurationStatics_get_HardwareManufacturerInfo(cfg1, &hw);
        ok(hr == S_OK && hw != NULL, "HardwareManufacturerInfo got hr %#lx.\n", hr);
        if (hw)
        {
            hr = IStoreHardwareManufacturerInfo_get_ManufacturerName(hw, &mfr);
            ok(hr == S_OK, "got hr %#lx.\n", hr);
            hr = IStoreHardwareManufacturerInfo_get_ModelName(hw, &model);
            ok(hr == S_OK, "got hr %#lx.\n", hr);
            WindowsDeleteString(mfr);
            WindowsDeleteString(model);
            IStoreHardwareManufacturerInfo_Release(hw);
        }

        hr = IStoreConfigurationStatics_FilterUnsupportedSystemFeaturesAsync(cfg1, NULL, &filter_op);
        ok(hr == S_OK && filter_op != NULL, "FilterUnsupportedSystemFeaturesAsync got hr %#lx.\n", hr);
        if (filter_op)
        {
            hr = IAsyncOperation_IVectorView_StoreSystemFeature_GetResults(filter_op, &unsupported);
            ok(hr == S_OK && unsupported != NULL, "GetResults got hr %#lx.\n", hr);
            if (unsupported)
            {
                hr = IVectorView_StoreSystemFeature_get_Size(unsupported, &count);
                ok(hr == S_OK && count == 0, "got hr %#lx, count %u.\n", hr, count);
                IVectorView_StoreSystemFeature_Release(unsupported);
            }
            IAsyncOperation_IVectorView_StoreSystemFeature_Release(filter_op);
        }
    }

    if (cfg5)
    {
        hr = IStoreConfigurationStatics5_IsPinToDesktopSupported(cfg5, &flag);
        ok(hr == S_OK, "got hr %#lx.\n", hr);
        hr = IStoreConfigurationStatics5_IsPinToTaskbarSupported(cfg5, &flag);
        ok(hr == S_OK, "got hr %#lx.\n", hr);
        hr = IStoreConfigurationStatics5_IsPinToStartSupported(cfg5, &flag);
        ok(hr == S_OK, "got hr %#lx.\n", hr);
    }

    if (cfg5) IStoreConfigurationStatics5_Release(cfg5);
    if (cfg4) IStoreConfigurationStatics4_Release(cfg4);
    if (cfg3) IStoreConfigurationStatics3_Release(cfg3);
    if (cfg2) IStoreConfigurationStatics2_Release(cfg2);
    if (cfg1) IStoreConfigurationStatics_Release(cfg1);
    IActivationFactory_Release(factory);
}

static void test_LicenseManager(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_Store_LicenseManagement_LicenseManager;
    IActivationFactory *factory = NULL;
    ILicenseManagerStatics *lm1 = NULL;
    ILicenseManagerStatics2 *lm2 = NULL;
    IAsyncOperation_LicenseSatisfactionResult *sat_op = NULL;
    ILicenseSatisfactionResult *sat_res = NULL;
    IMapView_HSTRING_LicenseSatisfactionInfo *infos = NULL;
    IAsyncAction *refresh_action = NULL;
    HSTRING str;
    UINT32 size = 99;
    HRESULT hr, ext_err = E_FAIL;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(LicenseManager) got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    hr = IActivationFactory_QueryInterface(factory, &IID_ILicenseManagerStatics, (void **)&lm1);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_ILicenseManagerStatics2, (void **)&lm2);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    if (lm1)
    {
        hr = ILicenseManagerStatics_GetSatisfactionInfosAsync(lm1, NULL, NULL, &sat_op);
        ok(hr == S_OK && sat_op != NULL, "GetSatisfactionInfosAsync got hr %#lx.\n", hr);
        if (sat_op)
        {
            hr = IAsyncOperation_LicenseSatisfactionResult_GetResults(sat_op, &sat_res);
            ok(hr == S_OK && sat_res != NULL, "GetResults got hr %#lx.\n", hr);
            if (sat_res)
            {
                hr = ILicenseSatisfactionResult_get_ExtendedError(sat_res, &ext_err);
                ok(hr == S_OK && ext_err == S_OK, "got hr %#lx, ext_err %#lx.\n", hr, ext_err);
                hr = ILicenseSatisfactionResult_get_LicenseSatisfactionInfos(sat_res, &infos);
                ok(hr == S_OK && infos != NULL, "got hr %#lx.\n", hr);
                if (infos)
                {
                    hr = IMapView_HSTRING_LicenseSatisfactionInfo_get_Size(infos, &size);
                    ok(hr == S_OK && size == 0, "got hr %#lx, size %u.\n", hr, size);
                    IMapView_HSTRING_LicenseSatisfactionInfo_Release(infos);
                }
                ILicenseSatisfactionResult_Release(sat_res);
            }
            IAsyncOperation_LicenseSatisfactionResult_Release(sat_op);
        }
        ILicenseManagerStatics_Release(lm1);
    }

    if (lm2)
    {
        hr = ILicenseManagerStatics2_RefreshLicensesAsync(lm2, LicenseRefreshOption_AllLicenses, &refresh_action);
        ok(hr == S_OK && refresh_action != NULL, "RefreshLicensesAsync got hr %#lx.\n", hr);
        if (refresh_action)
        {
            hr = IAsyncAction_GetResults(refresh_action);
            ok(hr == S_OK, "GetResults got hr %#lx.\n", hr);
            IAsyncAction_Release(refresh_action);
        }
        ILicenseManagerStatics2_Release(lm2);
    }

    IActivationFactory_Release(factory);
}

static void test_StoreContext(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_Services_Store_StoreContext;
    IStoreContextStatics *statics = NULL;
    IStoreContext *ctx = NULL;
    IStoreContext2 *ctx2 = NULL;
    IStoreContext3 *ctx3 = NULL;
    IStoreContext4 *ctx4 = NULL;
    IStoreContext5 *ctx5 = NULL;
    IAsyncOperation_StoreAppLicense *lic_op = NULL;
    IStoreAppLicense *lic = NULL;
    IStoreAppLicense2 *lic2 = NULL;
    IMapView_HSTRING_StoreLicense *addons = NULL;
    IAsyncOperation_IVectorView_StorePackageUpdate *upd_op = NULL;
    IVectorView_StorePackageUpdate *updates = NULL;
    IAsyncOperation_StoreProductResult *prod_op = NULL;
    IStoreProductResult *prod_res = NULL;
    IStoreProduct *prod = NULL;
    IAsyncOperation_StoreProductQueryResult *q_op = NULL;
    IStoreProductQueryResult *q_res = NULL;
    IMapView_HSTRING_StoreProduct *prods = NULL;
    HSTRING str;
    boolean is_trial = TRUE, is_disc = TRUE;
    UINT32 count = 99;
    HRESULT hr, ext_err = E_FAIL;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_IStoreContextStatics, (void **)&statics);
    WindowsDeleteString(str);
    ok(hr == S_OK && statics != NULL, "RoGetActivationFactory(StoreContext) got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    hr = IStoreContextStatics_GetDefault(statics, &ctx);
    ok(hr == S_OK && ctx != NULL, "GetDefault got hr %#lx.\n", hr);
    if (ctx)
    {
        ok(IStoreContext_QueryInterface(ctx, &IID_IStoreContext2, (void **)&ctx2) == S_OK, "IStoreContext2\n");
        ok(IStoreContext_QueryInterface(ctx, &IID_IStoreContext3, (void **)&ctx3) == S_OK, "IStoreContext3\n");
        ok(IStoreContext_QueryInterface(ctx, &IID_IStoreContext4, (void **)&ctx4) == S_OK, "IStoreContext4\n");
        ok(IStoreContext_QueryInterface(ctx, &IID_IStoreContext5, (void **)&ctx5) == S_OK, "IStoreContext5\n");

        hr = IStoreContext_GetAppLicenseAsync(ctx, &lic_op);
        ok(hr == S_OK && lic_op != NULL, "GetAppLicenseAsync got hr %#lx.\n", hr);
        if (lic_op)
        {
            hr = IAsyncOperation_StoreAppLicense_GetResults(lic_op, &lic);
            ok(hr == S_OK && lic != NULL, "GetResults got hr %#lx.\n", hr);
            if (lic)
            {
                hr = IStoreAppLicense_get_IsTrial(lic, &is_trial);
                ok(hr == S_OK && is_trial == FALSE, "got hr %#lx.\n", hr);
                hr = IStoreAppLicense_get_AddOnLicenses(lic, &addons);
                ok(hr == S_OK && addons != NULL, "got hr %#lx.\n", hr);
                if (addons) IMapView_HSTRING_StoreLicense_Release(addons);
                hr = IStoreAppLicense_QueryInterface(lic, &IID_IStoreAppLicense2, (void **)&lic2);
                ok(hr == S_OK && lic2 != NULL, "IStoreAppLicense2 got hr %#lx.\n", hr);
                if (lic2)
                {
                    hr = IStoreAppLicense2_get_IsDiscLicense(lic2, &is_disc);
                    ok(hr == S_OK && is_disc == FALSE, "got hr %#lx.\n", hr);
                    IStoreAppLicense2_Release(lic2);
                }
                IStoreAppLicense_Release(lic);
            }
            IAsyncOperation_StoreAppLicense_Release(lic_op);
        }

        hr = IStoreContext_GetAppAndOptionalStorePackageUpdatesAsync(ctx, &upd_op);
        ok(hr == S_OK && upd_op != NULL, "GetAppAndOptionalStorePackageUpdatesAsync got hr %#lx.\n", hr);
        if (upd_op)
        {
            hr = IAsyncOperation_IVectorView_StorePackageUpdate_GetResults(upd_op, &updates);
            ok(hr == S_OK && updates != NULL, "got hr %#lx.\n", hr);
            if (updates)
            {
                hr = IVectorView_StorePackageUpdate_get_Size(updates, &count);
                ok(hr == S_OK && count == 0, "got hr %#lx, count %u.\n", hr, count);
                IVectorView_StorePackageUpdate_Release(updates);
            }
            IAsyncOperation_IVectorView_StorePackageUpdate_Release(upd_op);
        }

        hr = IStoreContext_GetStoreProductForCurrentAppAsync(ctx, &prod_op);
        ok(hr == S_OK && prod_op != NULL, "GetStoreProductForCurrentAppAsync got hr %#lx.\n", hr);
        if (prod_op)
        {
            hr = IAsyncOperation_StoreProductResult_GetResults(prod_op, &prod_res);
            ok(hr == S_OK && prod_res != NULL, "got hr %#lx.\n", hr);
            if (prod_res)
            {
                hr = IStoreProductResult_get_ExtendedError(prod_res, &ext_err);
                ok(hr == S_OK && ext_err == S_OK, "got hr %#lx, ext_err %#lx.\n", hr, ext_err);
                hr = IStoreProductResult_get_Product(prod_res, &prod);
                ok(hr == S_OK && prod != NULL, "got hr %#lx.\n", hr);
                if (prod) IStoreProduct_Release(prod);
                IStoreProductResult_Release(prod_res);
            }
            IAsyncOperation_StoreProductResult_Release(prod_op);
        }

        hr = IStoreContext_GetStoreProductsAsync(ctx, NULL, NULL, &q_op);
        ok(hr == S_OK && q_op != NULL, "GetStoreProductsAsync got hr %#lx.\n", hr);
        if (q_op)
        {
            hr = IAsyncOperation_StoreProductQueryResult_GetResults(q_op, &q_res);
            ok(hr == S_OK && q_res != NULL, "got hr %#lx.\n", hr);
            if (q_res)
            {
                hr = IStoreProductQueryResult_get_Products(q_res, &prods);
                ok(hr == S_OK && prods != NULL, "got hr %#lx.\n", hr);
                if (prods)
                {
                    hr = IMapView_HSTRING_StoreProduct_get_Size(prods, &count);
                    ok(hr == S_OK && count == 0, "got hr %#lx, count %u.\n", hr, count);
                    IMapView_HSTRING_StoreProduct_Release(prods);
                }
                IStoreProductQueryResult_Release(q_res);
            }
            IAsyncOperation_StoreProductQueryResult_Release(q_op);
        }

        if (ctx5) IStoreContext5_Release(ctx5);
        if (ctx4) IStoreContext4_Release(ctx4);
        if (ctx3) IStoreContext3_Release(ctx3);
        if (ctx2) IStoreContext2_Release(ctx2);
        IStoreContext_Release(ctx);
    }

    IStoreContextStatics_Release(statics);
}

static void test_CurrentApp(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_Store_CurrentApp;
    ICurrentApp *app = NULL;
    ILicenseInformation *lic = NULL;
    IAsyncOperation_ListingInformation *lst_op = NULL;
    IListingInformation *lst = NULL;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    hr = RoGetActivationFactory(str, &IID_ICurrentApp, (void **)&app);
    WindowsDeleteString(str);
    ok(hr == S_OK && app != NULL, "RoGetActivationFactory(CurrentApp) got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    hr = ICurrentApp_get_LicenseInformation(app, &lic);
    ok(hr == S_OK && lic != NULL, "got hr %#lx.\n", hr);
    if (lic) ILicenseInformation_Release(lic);

    hr = ICurrentApp_LoadListingInformationAsync(app, &lst_op);
    ok(hr == S_OK && lst_op != NULL, "got hr %#lx.\n", hr);
    if (lst_op)
    {
        hr = IAsyncOperation_ListingInformation_GetResults(lst_op, &lst);
        ok(hr == S_OK && lst != NULL, "got hr %#lx.\n", hr);
        if (lst) IListingInformation_Release(lst);
        IAsyncOperation_ListingInformation_Release(lst_op);
    }

    ICurrentApp_Release(app);
}

START_TEST(store)
{
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize got hr %#lx.\n", hr);

    test_StoreConfiguration();
    test_LicenseManager();
    test_StoreContext();
    test_CurrentApp();

    RoUninitialize();
}
