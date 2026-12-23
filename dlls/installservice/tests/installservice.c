/*
 * Unit tests for Microsoft Store Install Service (InstallService.dll)
 *
 * Copyright (C) 2026 Wine contributors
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
#include "winreg.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Management_Deployment
#include "windows.management.deployment.h"
#define WIDL_using_Windows_ApplicationModel_Store_Preview_InstallControl
#include "windows.applicationmodel.store.preview.installcontrol.h"

#include "wine/test.h"

DEFINE_GUID(CLSID_InstallServiceUserBroker,
            0x082bc1fc, 0x591a, 0x4a9e, 0x9d, 0x90, 0x8a, 0xb6, 0x89, 0xf4, 0x95, 0x19);

typedef HRESULT (WINAPI *pDllGetActivationFactory_t)(HSTRING, IActivationFactory **);
typedef HRESULT (WINAPI *pDllGetClassObject_t)(REFCLSID, REFIID, void **);
typedef HRESULT (WINAPI *pDllCanUnloadNow_t)(void);

static pDllGetActivationFactory_t pDllGetActivationFactory;
static pDllGetClassObject_t pDllGetClassObject;
static pDllCanUnloadNow_t pDllCanUnloadNow;

static HSTRING make_hstring(const WCHAR *str)
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString(str, wcslen(str), &h);
    ok(hr == S_OK, "WindowsCreateString failed: %#lx\n", hr);
    return h;
}

/* ============================================================================
 * Test async completion handler for IAsyncOperation<boolean>
 * ============================================================================ */

struct bool_completed_handler
{
    IAsyncOperationCompletedHandler_boolean iface;
    LONG ref;
    LONG invoked;
    AsyncStatus status;
};

static HRESULT WINAPI bool_handler_QueryInterface(IAsyncOperationCompletedHandler_boolean *iface,
                                                  REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperationCompletedHandler_boolean))
    {
        *out = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bool_handler_AddRef(IAsyncOperationCompletedHandler_boolean *iface)
{
    struct bool_completed_handler *impl = CONTAINING_RECORD(iface, struct bool_completed_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI bool_handler_Release(IAsyncOperationCompletedHandler_boolean *iface)
{
    struct bool_completed_handler *impl = CONTAINING_RECORD(iface, struct bool_completed_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI bool_handler_Invoke(IAsyncOperationCompletedHandler_boolean *iface,
                                          IAsyncOperation_boolean *op, AsyncStatus status)
{
    struct bool_completed_handler *impl = CONTAINING_RECORD(iface, struct bool_completed_handler, iface);
    InterlockedIncrement(&impl->invoked);
    impl->status = status;
    return S_OK;
}

static IAsyncOperationCompletedHandler_booleanVtbl bool_handler_vtbl =
{
    bool_handler_QueryInterface,
    bool_handler_AddRef,
    bool_handler_Release,
    bool_handler_Invoke,
};

/* ============================================================================
 * Test event handlers for manager and item events
 * ============================================================================ */

struct manager_event_handler
{
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs iface;
    LONG ref;
    LONG count;
    HSTRING last_product_id;
};

static HRESULT WINAPI mgr_handler_QueryInterface(
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *iface,
    REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs))
    {
        *out = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mgr_handler_AddRef(
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *iface)
{
    struct manager_event_handler *impl = CONTAINING_RECORD(iface, struct manager_event_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI mgr_handler_Release(
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *iface)
{
    struct manager_event_handler *impl = CONTAINING_RECORD(iface, struct manager_event_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI mgr_handler_Invoke(
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *iface,
    IAppInstallManager *sender, IAppInstallManagerItemEventArgs *args)
{
    struct manager_event_handler *impl = CONTAINING_RECORD(iface, struct manager_event_handler, iface);
    IAppInstallItem *item = NULL;
    HSTRING pid = NULL;

    ok(sender != NULL, "expected non-NULL sender\n");
    ok(args != NULL, "expected non-NULL args\n");
    if (args && SUCCEEDED(IAppInstallManagerItemEventArgs_get_Item(args, &item)) && item)
    {
        if (SUCCEEDED(IAppInstallItem_get_ProductId(item, &pid)))
        {
            if (impl->last_product_id) WindowsDeleteString(impl->last_product_id);
            impl->last_product_id = pid;
        }
        IAppInstallItem_Release(item);
    }
    InterlockedIncrement(&impl->count);
    return S_OK;
}

static ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgsVtbl mgr_handler_vtbl =
{
    mgr_handler_QueryInterface,
    mgr_handler_AddRef,
    mgr_handler_Release,
    mgr_handler_Invoke,
};

struct item_event_handler
{
    ITypedEventHandler_AppInstallItem_IInspectable iface;
    LONG ref;
    LONG count;
};

static HRESULT WINAPI item_handler_QueryInterface(
    ITypedEventHandler_AppInstallItem_IInspectable *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ITypedEventHandler_AppInstallItem_IInspectable))
    {
        *out = iface;
        IUnknown_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI item_handler_AddRef(ITypedEventHandler_AppInstallItem_IInspectable *iface)
{
    struct item_event_handler *impl = CONTAINING_RECORD(iface, struct item_event_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI item_handler_Release(ITypedEventHandler_AppInstallItem_IInspectable *iface)
{
    struct item_event_handler *impl = CONTAINING_RECORD(iface, struct item_event_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI item_handler_Invoke(ITypedEventHandler_AppInstallItem_IInspectable *iface,
                                          IAppInstallItem *sender, IInspectable *args)
{
    struct item_event_handler *impl = CONTAINING_RECORD(iface, struct item_event_handler, iface);
    ok(sender != NULL, "expected non-NULL item sender\n");
    InterlockedIncrement(&impl->count);
    return S_OK;
}

static ITypedEventHandler_AppInstallItem_IInspectableVtbl item_handler_vtbl =
{
    item_handler_QueryInterface,
    item_handler_AddRef,
    item_handler_Release,
    item_handler_Invoke,
};

static HRESULT activate_class(const WCHAR *class_name, IInspectable **out)
{
    HSTRING hclass = make_hstring(class_name);
    IActivationFactory *factory = NULL;
    HRESULT hr;

    hr = pDllGetActivationFactory(hclass, &factory);
    WindowsDeleteString(hclass);
    if (FAILED(hr)) return hr;

    hr = IActivationFactory_ActivateInstance(factory, out);
    IActivationFactory_Release(factory);
    return hr;
}

static void test_exports_and_factories(void)
{
    static const WCHAR *const internal_classes[] =
    {
        L"Windows.ApplicationModel.Store.Preview.InstallControl.Internal.InstallAppInfo",
        L"Windows.Internal.InstallService.Control.InstallServiceControl",
        L"WindowsUpdate.Internal.InstallControl",
        L"WindowsUpdate.Internal.AppOffloadSettings",
    };
    IActivationFactory *factory = NULL;
    IClassFactory *cf = NULL;
    IInspectable *obj = NULL;
    HSTRING hstr;
    HRESULT hr;
    UINT i;

    hr = pDllGetActivationFactory(NULL, &factory);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    hstr = make_hstring(L"Windows.ApplicationModel.Store.Preview.InstallControl.NonExistent");
    hr = pDllGetActivationFactory(hstr, &factory);
    ok(hr == CLASS_E_CLASSNOTAVAILABLE, "got %#lx\n", hr);
    WindowsDeleteString(hstr);

    for (i = 0; i < ARRAY_SIZE(internal_classes); i++)
    {
        HSTRING rcn = NULL;
        TrustLevel trust = FullTrust;

        obj = NULL;
        hr = activate_class(internal_classes[i], &obj);
        ok(hr == S_OK && obj != NULL, "activate %s failed: %#lx\n", wine_dbgstr_w(internal_classes[i]), hr);
        if (obj)
        {
            hr = IInspectable_GetRuntimeClassName(obj, &rcn);
            ok(hr == S_OK && rcn != NULL, "GetRuntimeClassName failed: %#lx\n", hr);
            if (rcn)
            {
                ok(!wcscmp(WindowsGetStringRawBuffer(rcn, NULL), internal_classes[i]),
                   "got %s\n", wine_dbgstr_w(WindowsGetStringRawBuffer(rcn, NULL)));
                WindowsDeleteString(rcn);
            }
            hr = IInspectable_GetTrustLevel(obj, &trust);
            ok(hr == S_OK && trust == BaseTrust, "got %#lx, %d\n", hr, trust);
            IInspectable_Release(obj);
        }
    }

    hr = pDllGetClassObject(&CLSID_InstallServiceUserBroker, &IID_IClassFactory, (void **)&cf);
    ok(hr == S_OK && cf != NULL, "DllGetClassObject(UserBroker) failed: %#lx\n", hr);
    if (cf)
    {
        IUnknown *broker = NULL;
        hr = IClassFactory_CreateInstance(cf, NULL, &IID_IUnknown, (void **)&broker);
        ok(hr == S_OK && broker != NULL, "CreateInstance failed: %#lx\n", hr);
        if (broker) IUnknown_Release(broker);
        IClassFactory_Release(cf);
    }

    hr = pDllGetClassObject(&IID_IUnknown, &IID_IClassFactory, (void **)&cf);
    ok(hr == CLASS_E_CLASSNOTAVAILABLE, "got %#lx\n", hr);
}

static void test_options(void)
{
    IInspectable *insp = NULL;
    IAppInstallOptions *opts = NULL;
    IAppInstallOptions2 *opts2 = NULL;
    IAppUpdateOptions *uopts = NULL;
    IAppUpdateOptions2 *uopts2 = NULL;
    HSTRING in_str, out_str = NULL;
    boolean bval = FALSE;
    AppInstallationToastNotificationMode toast = AppInstallationToastNotificationMode_Default;
    HRESULT hr;

    hr = activate_class(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallOptions, &insp);
    ok(hr == S_OK && insp != NULL, "activate AppInstallOptions failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    hr = IInspectable_QueryInterface(insp, &IID_IAppInstallOptions, (void **)&opts);
    ok(hr == S_OK, "QI IAppInstallOptions failed: %#lx\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IAppInstallOptions2, (void **)&opts2);
    ok(hr == S_OK, "QI IAppInstallOptions2 failed: %#lx\n", hr);
    IInspectable_Release(insp);

    in_str = make_hstring(L"cat-123");
    hr = IAppInstallOptions_put_CatalogId(opts, in_str);
    ok(hr == S_OK, "got %#lx\n", hr);
    WindowsDeleteString(in_str);
    hr = IAppInstallOptions_get_CatalogId(opts, &out_str);
    ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"cat-123"), "got %#lx\n", hr);
    WindowsDeleteString(out_str);

    ok(IAppInstallOptions_put_Repair(opts, TRUE) == S_OK, "put_Repair failed\n");
    ok(IAppInstallOptions_get_Repair(opts, &bval) == S_OK && bval == TRUE, "get_Repair failed\n");
    ok(IAppInstallOptions_put_LaunchAfterInstall(opts, TRUE) == S_OK, "put_LaunchAfterInstall failed\n");
    ok(IAppInstallOptions_get_LaunchAfterInstall(opts, &bval) == S_OK && bval == TRUE, "get_LaunchAfterInstall failed\n");

    ok(IAppInstallOptions2_put_PinToStartAfterInstall(opts2, TRUE) == S_OK, "put_PinToStart failed\n");
    ok(IAppInstallOptions2_get_PinToStartAfterInstall(opts2, &bval) == S_OK && bval == TRUE, "get_PinToStart failed\n");
    ok(IAppInstallOptions2_put_CompletedInstallToastNotificationMode(opts2, AppInstallationToastNotificationMode_NoToast) == S_OK,
       "put_Toast failed\n");
    ok(IAppInstallOptions2_get_CompletedInstallToastNotificationMode(opts2, &toast) == S_OK &&
       toast == AppInstallationToastNotificationMode_NoToast, "get_Toast failed\n");

    in_str = make_hstring(L"camp-42");
    ok(IAppInstallOptions2_put_CampaignId(opts2, in_str) == S_OK, "put_CampaignId failed\n");
    WindowsDeleteString(in_str);
    out_str = NULL;
    ok(IAppInstallOptions2_get_CampaignId(opts2, &out_str) == S_OK &&
       !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"camp-42"), "get_CampaignId failed\n");
    WindowsDeleteString(out_str);

    IAppInstallOptions2_Release(opts2);
    IAppInstallOptions_Release(opts);

    insp = NULL;
    hr = activate_class(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppUpdateOptions, &insp);
    ok(hr == S_OK && insp != NULL, "activate AppUpdateOptions failed: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IInspectable_QueryInterface(insp, &IID_IAppUpdateOptions, (void **)&uopts);
        ok(hr == S_OK, "QI IAppUpdateOptions failed: %#lx\n", hr);
        hr = IInspectable_QueryInterface(insp, &IID_IAppUpdateOptions2, (void **)&uopts2);
        ok(hr == S_OK, "QI IAppUpdateOptions2 failed: %#lx\n", hr);
        IInspectable_Release(insp);

        ok(IAppUpdateOptions_put_AllowForcedAppRestart(uopts, TRUE) == S_OK, "put_AllowForcedAppRestart failed\n");
        bval = FALSE;
        ok(IAppUpdateOptions_get_AllowForcedAppRestart(uopts, &bval) == S_OK && bval == TRUE, "get_AllowForcedAppRestart failed\n");
        ok(IAppUpdateOptions2_put_AutomaticallyDownloadAndInstallUpdateIfFound(uopts2, TRUE) == S_OK, "put_AutoDownload failed\n");
        bval = FALSE;
        ok(IAppUpdateOptions2_get_AutomaticallyDownloadAndInstallUpdateIfFound(uopts2, &bval) == S_OK && bval == TRUE,
           "get_AutoDownload failed\n");

        IAppUpdateOptions2_Release(uopts2);
        IAppUpdateOptions_Release(uopts);
    }
}

static void test_app_install_manager(void)
{
    IInspectable *insp = NULL;
    IAppInstallManager *mgr = NULL;
    IAppInstallManager2 *mgr2 = NULL;
    IAppInstallManager3 *mgr3 = NULL;
    IAppInstallManager4 *mgr4 = NULL;
    IAppInstallManager5 *mgr5 = NULL;
    IAppInstallManager6 *mgr6 = NULL;
    IAppInstallManager7 *mgr7 = NULL;
    IAsyncOperation_boolean *bool_op = NULL;
    IAsyncInfo *async_info = NULL;
    IAsyncOperation_AppInstallItem *item_op = NULL;
    IAsyncOperation_IVectorView_AppInstallItem *items_op = NULL;
    IAsyncOperation_GetEntitlementResult *ent_op = NULL;
    IGetEntitlementResult *ent = NULL;
    IGetEntitlementResult2 *ent2 = NULL;
    IVectorView_AppInstallItem *view = NULL;
    IAppInstallItem *item1 = NULL, *item2 = NULL;
    IAppInstallStatus *status = NULL;
    IAppInstallStatus2 *status2 = NULL;
    IAppInstallStatus3 *status3 = NULL;
    IAppInstallItem4 *item4 = NULL;
    IAppInstallItem5 *item5 = NULL;
    struct bool_completed_handler bool_handler = { { &bool_handler_vtbl }, 1, 0, Started };
    struct manager_event_handler mgr_status_cb = { { &mgr_handler_vtbl }, 1, 0, NULL };
    struct manager_event_handler mgr_comp_cb = { { &mgr_handler_vtbl }, 1, 0, NULL };
    struct item_event_handler item_status_cb = { { &item_handler_vtbl }, 1, 0 };
    struct item_event_handler item_comp_cb = { { &item_handler_vtbl }, 1, 0 };
    EventRegistrationToken mgr_tok1 = { 0 }, mgr_tok2 = { 0 }, item_tok1 = { 0 }, item_tok2 = { 0 };
    AutoUpdateSetting orig_setting = AutoUpdateSetting_Enabled, setting = AutoUpdateSetting_Disabled;
    AppInstallState install_state = AppInstallState_Error;
    AppInstallType install_type = AppInstallType_Install;
    GetEntitlementStatus ent_status = GetEntitlementStatus_ServerError;
    AsyncStatus async_status = Started;
    boolean bval = FALSE;
    UINT32 count = 0;
    HSTRING h1, h2, h3, out_str = NULL;
    HRESULT hr;

    hr = activate_class(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManager, &insp);
    ok(hr == S_OK && insp != NULL, "activate AppInstallManager failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager, (void **)&mgr) == S_OK, "QI 1 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager2, (void **)&mgr2) == S_OK, "QI 2 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager3, (void **)&mgr3) == S_OK, "QI 3 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager4, (void **)&mgr4) == S_OK, "QI 4 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager5, (void **)&mgr5) == S_OK, "QI 5 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager6, (void **)&mgr6) == S_OK, "QI 6 failed\n");
    ok(IInspectable_QueryInterface(insp, &IID_IAppInstallManager7, (void **)&mgr7) == S_OK, "QI 7 failed\n");
    IInspectable_Release(insp);

    /* CanInstallForAllUsers */
    hr = IAppInstallManager7_get_CanInstallForAllUsers(mgr7, &bval);
    ok(hr == S_OK && bval == TRUE, "CanInstallForAllUsers: hr=%#lx val=%d\n", hr, bval);

    /* AutoUpdateSetting persistence */
    hr = IAppInstallManager_get_AutoUpdateSetting(mgr, &orig_setting);
    ok(hr == S_OK, "get_AutoUpdateSetting failed: %#lx\n", hr);
    hr = IAppInstallManager_put_AutoUpdateSetting(mgr, AutoUpdateSetting_Disabled);
    ok(hr == S_OK, "put_AutoUpdateSetting(Disabled) failed: %#lx\n", hr);
    hr = IAppInstallManager_get_AutoUpdateSetting(mgr, &setting);
    ok(hr == S_OK && setting == AutoUpdateSetting_Disabled, "got %#lx, %d\n", hr, setting);
    hr = IAppInstallManager_put_AutoUpdateSetting(mgr, (AutoUpdateSetting)99);
    ok(hr == E_INVALIDARG, "expected E_INVALIDARG, got %#lx\n", hr);
    IAppInstallManager_put_AutoUpdateSetting(mgr, orig_setting);

    /* Policy & applicability async ops */
    h1 = make_hstring(L"Microsoft.WindowsStore");
    h2 = make_hstring(L"CN=Microsoft Corporation");
    hr = IAppInstallManager_IsStoreBlockedByPolicyAsync(mgr, h1, h2, &bool_op);
    ok(hr == S_OK && bool_op != NULL, "IsStoreBlockedByPolicyAsync failed: %#lx\n", hr);
    WindowsDeleteString(h1);
    WindowsDeleteString(h2);

    hr = IAsyncOperation_boolean_QueryInterface(bool_op, &IID_IAsyncInfo, (void **)&async_info);
    ok(hr == S_OK && async_info != NULL, "QI IAsyncInfo failed: %#lx\n", hr);
    hr = IAsyncInfo_get_Status(async_info, &async_status);
    ok(hr == S_OK && async_status == Completed, "got %#lx, %d\n", hr, async_status);
    hr = IAsyncOperation_boolean_put_Completed(bool_op, &bool_handler.iface);
    ok(hr == S_OK && bool_handler.invoked == 1 && bool_handler.status == Completed,
       "put_Completed: hr=%#lx invoked=%ld\n", hr, bool_handler.invoked);
    hr = IAsyncOperation_boolean_put_Completed(bool_op, &bool_handler.iface);
    ok(hr == E_ILLEGAL_DELEGATE_ASSIGNMENT, "duplicate put_Completed got %#lx\n", hr);
    bval = TRUE;
    hr = IAsyncOperation_boolean_GetResults(bool_op, &bval);
    ok(hr == S_OK && bval == FALSE, "IsStoreBlockedByPolicyAsync result: hr=%#lx val=%d\n", hr, bval);
    IAsyncInfo_Close(async_info);
    IAsyncInfo_Release(async_info);
    IAsyncOperation_boolean_Release(bool_op);

    h1 = make_hstring(L"9WZDNCRFJBMP");
    hr = IAppInstallManager_GetIsAppAllowedToInstallAsync(mgr, h1, &bool_op);
    ok(hr == S_OK && bool_op != NULL, "GetIsAppAllowedToInstallAsync failed: %#lx\n", hr);
    bval = FALSE;
    ok(IAsyncOperation_boolean_GetResults(bool_op, &bval) == S_OK && bval == TRUE, "expected TRUE\n");
    IAsyncOperation_boolean_Release(bool_op);

    h2 = make_hstring(L"0010");
    hr = IAppInstallManager_GetIsApplicableAsync(mgr, h1, h2, &bool_op);
    ok(hr == S_OK && bool_op != NULL, "GetIsApplicableAsync failed: %#lx\n", hr);
    bval = FALSE;
    ok(IAsyncOperation_boolean_GetResults(bool_op, &bval) == S_OK && bval == TRUE, "expected TRUE\n");
    IAsyncOperation_boolean_Release(bool_op);

    /* SearchForUpdatesAsync -> NULL, SearchForAllUpdatesAsync -> empty view */
    hr = IAppInstallManager_SearchForUpdatesAsync(mgr, h1, h2, &item_op);
    ok(hr == S_OK && item_op != NULL, "SearchForUpdatesAsync failed: %#lx\n", hr);
    item1 = (IAppInstallItem *)0xdeadbeef;
    ok(IAsyncOperation_AppInstallItem_GetResults(item_op, &item1) == S_OK && item1 == NULL,
       "expected NULL update item\n");
    IAsyncOperation_AppInstallItem_Release(item_op);

    hr = IAppInstallManager_SearchForAllUpdatesAsync(mgr, &items_op);
    ok(hr == S_OK && items_op != NULL, "SearchForAllUpdatesAsync failed: %#lx\n", hr);
    ok(IAsyncOperation_IVectorView_AppInstallItem_GetResults(items_op, &view) == S_OK && view != NULL,
       "expected non-NULL empty view\n");
    ok(IVectorView_AppInstallItem_get_Size(view, &count) == S_OK && count == 0, "expected 0 updates, got %u\n", count);
    IVectorView_AppInstallItem_Release(view);
    IAsyncOperation_IVectorView_AppInstallItem_Release(items_op);

    /* GetFreeUserEntitlementAsync */
    h3 = make_hstring(L"cv-1");
    hr = IAppInstallManager4_GetFreeUserEntitlementAsync(mgr4, h1, h2, h3, &ent_op);
    ok(hr == S_OK && ent_op != NULL, "GetFreeUserEntitlementAsync failed: %#lx\n", hr);
    ok(IAsyncOperation_GetEntitlementResult_GetResults(ent_op, &ent) == S_OK && ent != NULL, "GetResults failed\n");
    ok(IGetEntitlementResult_get_Status(ent, &ent_status) == S_OK && ent_status == GetEntitlementStatus_Succeeded,
       "got status %d\n", ent_status);
    ok(IGetEntitlementResult_QueryInterface(ent, &IID_IGetEntitlementResult2, (void **)&ent2) == S_OK, "QI ent2 failed\n");
    ok(IGetEntitlementResult2_get_IsAlreadyOwned(ent2, &bval) == S_OK && bval == FALSE, "got IsAlreadyOwned=%d\n", bval);
    IGetEntitlementResult2_Release(ent2);
    IGetEntitlementResult_Release(ent);
    IAsyncOperation_GetEntitlementResult_Release(ent_op);

    /* Event handlers & install lifecycle */
    ok(IAppInstallManager_add_ItemStatusChanged(mgr, &mgr_status_cb.iface, &mgr_tok1) == S_OK, "add status failed\n");
    ok(IAppInstallManager_add_ItemCompleted(mgr, &mgr_comp_cb.iface, &mgr_tok2) == S_OK, "add completed failed\n");

    hr = IAppInstallManager_StartAppInstallAsync(mgr, h1, h2, FALSE, FALSE, &item_op);
    ok(hr == S_OK && item_op != NULL, "StartAppInstallAsync failed: %#lx\n", hr);
    ok(IAsyncOperation_AppInstallItem_GetResults(item_op, &item1) == S_OK && item1 != NULL, "GetResults failed\n");
    IAsyncOperation_AppInstallItem_Release(item_op);
    ok(mgr_status_cb.count == 1, "expected 1 status event on start, got %ld\n", mgr_status_cb.count);

    ok(IAppInstallItem_get_ProductId(item1, &out_str) == S_OK &&
       !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"9WZDNCRFJBMP"), "wrong ProductId\n");
    WindowsDeleteString(out_str);
    ok(IAppInstallItem_get_InstallType(item1, &install_type) == S_OK && install_type == AppInstallType_Install,
       "wrong InstallType %d\n", install_type);

    ok(IAppInstallItem_GetCurrentStatus(item1, &status) == S_OK && status != NULL, "GetCurrentStatus failed\n");
    ok(IAppInstallStatus_get_InstallState(status, &install_state) == S_OK && install_state == AppInstallState_Pending,
       "expected Pending, got %d\n", install_state);
    ok(IAppInstallStatus_QueryInterface(status, &IID_IAppInstallStatus2, (void **)&status2) == S_OK, "QI status2\n");
    ok(IAppInstallStatus_QueryInterface(status, &IID_IAppInstallStatus3, (void **)&status3) == S_OK, "QI status3\n");
    IAppInstallStatus3_Release(status3);
    IAppInstallStatus2_Release(status2);
    IAppInstallStatus_Release(status);

    /* Start a second install with options */
    {
        IInspectable *opt_insp = NULL;
        IAppInstallOptions *opts = NULL;
        IAppInstallOptions2 *opts2 = NULL;
        HSTRING pid2 = make_hstring(L"9NBLGGH4NNS1");

        ok(activate_class(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallOptions, &opt_insp) == S_OK,
           "activate options failed\n");
        IInspectable_QueryInterface(opt_insp, &IID_IAppInstallOptions, (void **)&opts);
        IInspectable_QueryInterface(opt_insp, &IID_IAppInstallOptions2, (void **)&opts2);
        IInspectable_Release(opt_insp);
        IAppInstallOptions_put_Repair(opts, TRUE);
        IAppInstallOptions_put_LaunchAfterInstall(opts, TRUE);
        IAppInstallOptions2_put_PinToStartAfterInstall(opts2, TRUE);

        hr = IAppInstallManager6_StartProductInstallWithOptionsAsync(mgr6, pid2, NULL, NULL, h3, opts, &items_op);
        ok(hr == S_OK && items_op != NULL, "StartProductInstallWithOptionsAsync failed: %#lx\n", hr);
        ok(IAsyncOperation_IVectorView_AppInstallItem_GetResults(items_op, &view) == S_OK && view != NULL, "GetResults failed\n");
        ok(IVectorView_AppInstallItem_get_Size(view, &count) == S_OK && count == 1, "expected 1 item, got %u\n", count);
        ok(IVectorView_AppInstallItem_GetAt(view, 0, &item2) == S_OK && item2 != NULL, "GetAt(0) failed\n");
        IVectorView_AppInstallItem_Release(view);
        IAsyncOperation_IVectorView_AppInstallItem_Release(items_op);

        ok(IAppInstallItem_get_InstallType(item2, &install_type) == S_OK && install_type == AppInstallType_Repair,
           "expected Repair, got %d\n", install_type);
        ok(IAppInstallItem_QueryInterface(item2, &IID_IAppInstallItem4, (void **)&item4) == S_OK, "QI item4\n");
        ok(IAppInstallItem4_get_LaunchAfterInstall(item4, &bval) == S_OK && bval == TRUE, "LaunchAfterInstall not propagated\n");
        IAppInstallItem4_Release(item4);
        ok(IAppInstallItem_QueryInterface(item2, &IID_IAppInstallItem5, (void **)&item5) == S_OK, "QI item5\n");
        ok(IAppInstallItem5_get_PinToStartAfterInstall(item5, &bval) == S_OK && bval == TRUE, "PinToStart not propagated\n");
        IAppInstallItem5_Release(item5);

        /* Verify MoveToFrontOfDownloadQueue reorders active items */
        ok(IAppInstallManager3_MoveToFrontOfDownloadQueue(mgr3, pid2, h3) == S_OK, "MoveToFront failed\n");
        ok(IAppInstallManager5_get_AppInstallItemsWithGroupSupport(mgr5, &view) == S_OK, "get_AppInstallItemsWithGroupSupport failed\n");
        ok(IVectorView_AppInstallItem_get_Size(view, &count) == S_OK && count == 2, "expected 2 items, got %u\n", count);
        {
            IAppInstallItem *first_item = NULL;
            HSTRING first_pid = NULL;
            ok(IVectorView_AppInstallItem_GetAt(view, 0, &first_item) == S_OK, "GetAt(0) failed\n");
            IAppInstallItem_get_ProductId(first_item, &first_pid);
            ok(!wcscmp(WindowsGetStringRawBuffer(first_pid, NULL), L"9NBLGGH4NNS1"),
               "expected 9NBLGGH4NNS1 at front\n");
            WindowsDeleteString(first_pid);
            IAppInstallItem_Release(first_item);
        }
        IVectorView_AppInstallItem_Release(view);

        IAppInstallOptions2_Release(opts2);
        IAppInstallOptions_Release(opts);
        WindowsDeleteString(pid2);
    }

    /* Pause / Restart / Cancel on item1 */
    ok(IAppInstallItem_add_StatusChanged(item1, &item_status_cb.iface, &item_tok1) == S_OK, "item add status\n");
    ok(IAppInstallItem_add_Completed(item1, &item_comp_cb.iface, &item_tok2) == S_OK, "item add completed\n");

    ok(IAppInstallManager_Pause(mgr, h1) == S_OK, "Pause failed\n");
    ok(IAppInstallItem_GetCurrentStatus(item1, &status) == S_OK, "GetCurrentStatus failed\n");
    ok(IAppInstallStatus_get_InstallState(status, &install_state) == S_OK && install_state == AppInstallState_Paused,
       "expected Paused, got %d\n", install_state);
    IAppInstallStatus_Release(status);
    ok(item_status_cb.count == 1, "expected 1 item status callback, got %ld\n", item_status_cb.count);

    ok(IAppInstallManager2_RestartWithTelemetry(mgr2, h1, h3) == S_OK, "Restart failed\n");
    ok(IAppInstallItem_GetCurrentStatus(item1, &status) == S_OK, "GetCurrentStatus failed\n");
    ok(IAppInstallStatus_get_InstallState(status, &install_state) == S_OK && install_state == AppInstallState_Starting,
       "expected Starting, got %d\n", install_state);
    IAppInstallStatus_Release(status);
    ok(item_status_cb.count == 2, "expected 2 item status callbacks, got %ld\n", item_status_cb.count);

    ok(IAppInstallManager_Cancel(mgr, h1) == S_OK, "Cancel failed\n");
    ok(IAppInstallItem_GetCurrentStatus(item1, &status) == S_OK, "GetCurrentStatus failed\n");
    ok(IAppInstallStatus_get_InstallState(status, &install_state) == S_OK && install_state == AppInstallState_Canceled,
       "expected Canceled, got %d\n", install_state);
    IAppInstallStatus_Release(status);
    ok(item_comp_cb.count == 1, "expected 1 item completed callback, got %ld\n", item_comp_cb.count);
    ok(mgr_comp_cb.count == 1, "expected 1 manager completed callback, got %ld\n", mgr_comp_cb.count);

    /* Remaining active items should be 1 */
    ok(IAppInstallManager_get_AppInstallItems(mgr, &view) == S_OK, "get_AppInstallItems failed\n");
    ok(IVectorView_AppInstallItem_get_Size(view, &count) == S_OK && count == 1, "expected 1 active item, got %u\n", count);
    IVectorView_AppInstallItem_Release(view);

    /* Cancel second item and clean up */
    ok(IAppInstallItem_Cancel(item2) == S_OK, "item2 Cancel failed\n");
    ok(IAppInstallManager_get_AppInstallItems(mgr, &view) == S_OK, "get_AppInstallItems failed\n");
    ok(IVectorView_AppInstallItem_get_Size(view, &count) == S_OK && count == 0, "expected 0 active items, got %u\n", count);
    IVectorView_AppInstallItem_Release(view);

    /* Verify SKU-qualified product IDs (e.g. "9NCBCSZSJRSB/0010") normalize & match base BigId */
    {
        HSTRING sku_pid = make_hstring(L"9NCBCSZSJRSB/0010");
        HSTRING base_pid = make_hstring(L"9NCBCSZSJRSB");
        IAppInstallItem *sku_item = NULL;
        HSTRING got_pid = NULL;

        hr = IAppInstallManager6_StartProductInstallWithOptionsAsync(mgr6, sku_pid, NULL, NULL, h3, NULL, &items_op);
        ok(hr == S_OK && items_op != NULL, "StartProductInstallWithOptionsAsync(sku) failed: %#lx\n", hr);
        ok(IAsyncOperation_IVectorView_AppInstallItem_GetResults(items_op, &view) == S_OK && view != NULL, "GetResults failed\n");
        ok(IVectorView_AppInstallItem_GetAt(view, 0, &sku_item) == S_OK && sku_item != NULL, "GetAt(0) failed\n");
        IVectorView_AppInstallItem_Release(view);
        IAsyncOperation_IVectorView_AppInstallItem_Release(items_op);

        ok(IAppInstallItem_get_ProductId(sku_item, &got_pid) == S_OK &&
           !wcscmp(WindowsGetStringRawBuffer(got_pid, NULL), L"9NCBCSZSJRSB"),
           "expected normalized ProductId 9NCBCSZSJRSB, got %s\n",
           wine_dbgstr_w(WindowsGetStringRawBuffer(got_pid, NULL)));
        WindowsDeleteString(got_pid);

        ok(IAppInstallManager3_MoveToFrontOfDownloadQueue(mgr3, base_pid, h3) == S_OK, "MoveToFront(base) failed\n");
        ok(IAppInstallManager_Cancel(mgr, base_pid) == S_OK, "Cancel(base) failed\n");
        ok(IAppInstallItem_GetCurrentStatus(sku_item, &status) == S_OK, "GetCurrentStatus failed\n");
        ok(IAppInstallStatus_get_InstallState(status, &install_state) == S_OK && install_state == AppInstallState_Canceled,
           "expected Canceled via base_pid, got %d\n", install_state);
        IAppInstallStatus_Release(status);

        IAppInstallItem_Release(sku_item);
        WindowsDeleteString(sku_pid);
        WindowsDeleteString(base_pid);
    }

    IAppInstallItem_remove_StatusChanged(item1, item_tok1);
    IAppInstallItem_remove_Completed(item1, item_tok2);
    IAppInstallManager_remove_ItemStatusChanged(mgr, mgr_tok1);
    IAppInstallManager_remove_ItemCompleted(mgr, mgr_tok2);

    if (mgr_status_cb.last_product_id) WindowsDeleteString(mgr_status_cb.last_product_id);
    if (mgr_comp_cb.last_product_id) WindowsDeleteString(mgr_comp_cb.last_product_id);

    IAppInstallItem_Release(item1);
    IAppInstallItem_Release(item2);
    WindowsDeleteString(h1);
    WindowsDeleteString(h2);
    WindowsDeleteString(h3);

    IAppInstallManager7_Release(mgr7);
    IAppInstallManager6_Release(mgr6);
    IAppInstallManager5_Release(mgr5);
    IAppInstallManager4_Release(mgr4);
    IAppInstallManager3_Release(mgr3);
    IAppInstallManager2_Release(mgr2);
    IAppInstallManager_Release(mgr);
}

START_TEST(installservice)
{
    HMODULE hmod;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK || hr == S_FALSE, "RoInitialize failed: %#lx\n", hr);

    hmod = LoadLibraryW(L"installservice.dll");
    ok(hmod != NULL, "failed to load installservice.dll: %lu\n", GetLastError());
    if (!hmod)
    {
        RoUninitialize();
        return;
    }

    pDllGetActivationFactory = (void *)GetProcAddress(hmod, "DllGetActivationFactory");
    pDllGetClassObject = (void *)GetProcAddress(hmod, "DllGetClassObject");
    pDllCanUnloadNow = (void *)GetProcAddress(hmod, "DllCanUnloadNow");
    ok(pDllGetActivationFactory != NULL, "missing DllGetActivationFactory\n");
    ok(pDllGetClassObject != NULL, "missing DllGetClassObject\n");
    ok(pDllCanUnloadNow != NULL, "missing DllCanUnloadNow\n");

    if (pDllGetActivationFactory && pDllGetClassObject && pDllCanUnloadNow)
    {
        test_exports_and_factories();
        test_options();
        test_app_install_manager();

        hr = pDllCanUnloadNow();
        ok(hr == S_OK, "DllCanUnloadNow returned %#lx (leaked module refs!)\n", hr);
    }

    FreeLibrary(hmod);
    RoUninitialize();
}
