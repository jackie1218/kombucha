/*
 * Copyright 2026 Kombucha Contributors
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
#include <stdarg.h>
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Core_Preview
#include "windows.ui.core.h"

#include "wine/test.h"

typedef __FIEventHandler_1_Windows__CUI__CCore__CBackRequestedEventArgs IBackRequestedHandler;
typedef __FIEventHandler_1_Windows__CUI__CCore__CBackRequestedEventArgsVtbl IBackRequestedHandlerVtbl;
typedef __FIEventHandler_1_Windows__CUI__CCore__CPreview__CSystemNavigationCloseRequestedPreviewEventArgs ICloseRequestedHandler;
typedef __FIEventHandler_1_Windows__CUI__CCore__CPreview__CSystemNavigationCloseRequestedPreviewEventArgsVtbl ICloseRequestedHandlerVtbl;

static HRESULT WINAPI test_back_handler_QI(IBackRequestedHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID___FIEventHandler_1_Windows__CUI__CCore__CBackRequestedEventArgs))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static LONG back_handler_ref = 1;

static ULONG WINAPI test_back_handler_AddRef(IBackRequestedHandler *iface)
{
    return InterlockedIncrement(&back_handler_ref);
}

static ULONG WINAPI test_back_handler_Release(IBackRequestedHandler *iface)
{
    return InterlockedDecrement(&back_handler_ref);
}

static HRESULT WINAPI test_back_handler_Invoke(IBackRequestedHandler *iface, IInspectable *sender,
                                               IBackRequestedEventArgs *args)
{
    return S_OK;
}

static const IBackRequestedHandlerVtbl test_back_handler_vtbl =
{
    test_back_handler_QI,
    test_back_handler_AddRef,
    test_back_handler_Release,
    test_back_handler_Invoke,
};

static IBackRequestedHandler test_back_handler = { &test_back_handler_vtbl };

static LONG close_handler_ref = 1;

static HRESULT WINAPI test_close_handler_QI(ICloseRequestedHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID___FIEventHandler_1_Windows__CUI__CCore__CPreview__CSystemNavigationCloseRequestedPreviewEventArgs))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_close_handler_AddRef(ICloseRequestedHandler *iface)
{
    return InterlockedIncrement(&close_handler_ref);
}

static ULONG WINAPI test_close_handler_Release(ICloseRequestedHandler *iface)
{
    return InterlockedDecrement(&close_handler_ref);
}

static HRESULT WINAPI test_close_handler_Invoke(ICloseRequestedHandler *iface, IInspectable *sender,
                                                ISystemNavigationCloseRequestedPreviewEventArgs *args)
{
    return S_OK;
}

static const ICloseRequestedHandlerVtbl test_close_handler_vtbl =
{
    test_close_handler_QI,
    test_close_handler_AddRef,
    test_close_handler_Release,
    test_close_handler_Invoke,
};

static ICloseRequestedHandler test_close_handler = { &test_close_handler_vtbl };

static void test_system_navigation_manager(void)
{
    HSTRING hcls = NULL, hname = NULL;
    IActivationFactory *af = NULL;
    ISystemNavigationManagerStatics *statics = NULL;
    ISystemNavigationManager *mgr = NULL, *mgr_same = NULL;
    ISystemNavigationManager2 *mgr2 = NULL;
    IAgileObject *agile = NULL;
    AppViewBackButtonVisibility vis;
    EventRegistrationToken tok1 = {0}, tok2 = {0};
    TrustLevel trust;
    ULONG iid_count = 0;
    IID *iids = NULL;
    HRESULT hr;

    hr = WindowsCreateString(RuntimeClass_Windows_UI_Core_SystemNavigationManager,
                             (UINT32)wcslen(RuntimeClass_Windows_UI_Core_SystemNavigationManager), &hcls);
    ok(hr == S_OK, "WindowsCreateString got %#lx\n", hr);

    hr = RoGetActivationFactory(hcls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(hcls);
    ok(hr == S_OK && af != NULL, "RoGetActivationFactory SystemNavigationManager got %#lx\n", hr);
    if (FAILED(hr) || !af) return;

    hr = IActivationFactory_QueryInterface(af, &IID_ISystemNavigationManagerStatics, (void **)&statics);
    ok(hr == S_OK && statics != NULL, "QI ISystemNavigationManagerStatics got %#lx\n", hr);

    hr = ISystemNavigationManagerStatics_GetForCurrentView(statics, &mgr);
    ok(hr == S_OK && mgr != NULL, "GetForCurrentView got %#lx\n", hr);

    hr = ISystemNavigationManagerStatics_GetForCurrentView(statics, &mgr_same);
    ok(hr == S_OK && mgr_same == mgr, "GetForCurrentView should return same instance on thread\n");
    if (mgr_same) ISystemNavigationManager_Release(mgr_same);

    hr = ISystemNavigationManager_QueryInterface(mgr, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK && agile != NULL, "QI IAgileObject got %#lx\n", hr);
    if (agile) IAgileObject_Release(agile);

    hr = ISystemNavigationManager_GetRuntimeClassName(mgr, &hname);
    ok(hr == S_OK && hname != NULL &&
       !wcscmp(WindowsGetStringRawBuffer(hname, NULL), RuntimeClass_Windows_UI_Core_SystemNavigationManager),
       "GetRuntimeClassName got %#lx\n", hr);
    WindowsDeleteString(hname);

    hr = ISystemNavigationManager_GetTrustLevel(mgr, &trust);
    ok(hr == S_OK && trust == BaseTrust, "GetTrustLevel got %#lx %d\n", hr, trust);

    hr = ISystemNavigationManager_GetIids(mgr, &iid_count, &iids);
    ok(hr == S_OK && iid_count >= 2 && iids != NULL, "GetIids got %#lx count=%lu\n", hr, iid_count);
    CoTaskMemFree(iids);

    hr = ISystemNavigationManager_QueryInterface(mgr, &IID_ISystemNavigationManager2, (void **)&mgr2);
    ok(hr == S_OK && mgr2 != NULL, "QI ISystemNavigationManager2 got %#lx\n", hr);

    vis = (AppViewBackButtonVisibility)99;
    hr = ISystemNavigationManager2_get_AppViewBackButtonVisibility(mgr2, &vis);
    ok(hr == S_OK && vis == AppViewBackButtonVisibility_Collapsed,
       "default AppViewBackButtonVisibility got %#lx vis=%d\n", hr, vis);

    hr = ISystemNavigationManager2_put_AppViewBackButtonVisibility(mgr2, AppViewBackButtonVisibility_Visible);
    ok(hr == S_OK, "put Visible got %#lx\n", hr);
    hr = ISystemNavigationManager2_get_AppViewBackButtonVisibility(mgr2, &vis);
    ok(hr == S_OK && vis == AppViewBackButtonVisibility_Visible, "get Visible got %#lx vis=%d\n", hr, vis);

    hr = ISystemNavigationManager2_put_AppViewBackButtonVisibility(mgr2, AppViewBackButtonVisibility_Disabled);
    ok(hr == S_OK, "put Disabled got %#lx\n", hr);
    hr = ISystemNavigationManager2_get_AppViewBackButtonVisibility(mgr2, &vis);
    ok(hr == S_OK && vis == AppViewBackButtonVisibility_Disabled, "get Disabled got %#lx vis=%d\n", hr, vis);

    hr = ISystemNavigationManager_add_BackRequested(mgr, NULL, &tok1);
    ok(hr == E_INVALIDARG, "add_BackRequested(NULL) got %#lx\n", hr);

    back_handler_ref = 1;
    hr = ISystemNavigationManager_add_BackRequested(mgr, &test_back_handler, &tok1);
    ok(hr == S_OK && tok1.value != 0 && back_handler_ref == 2,
       "add_BackRequested 1 got %#lx tok=%I64d ref=%ld\n", hr, tok1.value, back_handler_ref);

    hr = ISystemNavigationManager_add_BackRequested(mgr, &test_back_handler, &tok2);
    ok(hr == S_OK && tok2.value != 0 && tok2.value != tok1.value && back_handler_ref == 3,
       "add_BackRequested 2 got %#lx tok=%I64d ref=%ld\n", hr, tok2.value, back_handler_ref);

    hr = ISystemNavigationManager_remove_BackRequested(mgr, tok1);
    ok(hr == S_OK && back_handler_ref == 2, "remove_BackRequested 1 got %#lx ref=%ld\n", hr, back_handler_ref);

    hr = ISystemNavigationManager_remove_BackRequested(mgr, tok1);
    ok(hr == S_OK && back_handler_ref == 2, "duplicate remove got %#lx ref=%ld\n", hr, back_handler_ref);

    hr = ISystemNavigationManager_remove_BackRequested(mgr, tok2);
    ok(hr == S_OK && back_handler_ref == 1, "remove_BackRequested 2 got %#lx ref=%ld\n", hr, back_handler_ref);

    ISystemNavigationManager2_Release(mgr2);
    ISystemNavigationManager_Release(mgr);
    ISystemNavigationManagerStatics_Release(statics);
    IActivationFactory_Release(af);
}

static void test_system_navigation_manager_preview(void)
{
    HSTRING hcls = NULL, hname = NULL;
    IActivationFactory *af = NULL;
    ISystemNavigationManagerPreviewStatics *statics = NULL;
    ISystemNavigationManagerPreview *mgr = NULL, *mgr_same = NULL;
    IAgileObject *agile = NULL;
    EventRegistrationToken tok = {0};
    HRESULT hr;

    hr = WindowsCreateString(RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview,
                             (UINT32)wcslen(RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview),
                             &hcls);
    ok(hr == S_OK, "WindowsCreateString preview got %#lx\n", hr);

    hr = RoGetActivationFactory(hcls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(hcls);
    ok(hr == S_OK && af != NULL, "RoGetActivationFactory SystemNavigationManagerPreview got %#lx\n", hr);
    if (FAILED(hr) || !af) return;

    hr = IActivationFactory_QueryInterface(af, &IID_ISystemNavigationManagerPreviewStatics, (void **)&statics);
    ok(hr == S_OK && statics != NULL, "QI ISystemNavigationManagerPreviewStatics got %#lx\n", hr);

    hr = ISystemNavigationManagerPreviewStatics_GetForCurrentView(statics, &mgr);
    ok(hr == S_OK && mgr != NULL, "Preview GetForCurrentView got %#lx\n", hr);

    hr = ISystemNavigationManagerPreviewStatics_GetForCurrentView(statics, &mgr_same);
    ok(hr == S_OK && mgr_same == mgr, "Preview GetForCurrentView should return same instance\n");
    if (mgr_same) ISystemNavigationManagerPreview_Release(mgr_same);

    hr = ISystemNavigationManagerPreview_QueryInterface(mgr, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK && agile != NULL, "Preview QI IAgileObject got %#lx\n", hr);
    if (agile) IAgileObject_Release(agile);

    hr = ISystemNavigationManagerPreview_GetRuntimeClassName(mgr, &hname);
    ok(hr == S_OK && hname != NULL &&
       !wcscmp(WindowsGetStringRawBuffer(hname, NULL),
               RuntimeClass_Windows_UI_Core_Preview_SystemNavigationManagerPreview),
       "Preview GetRuntimeClassName got %#lx\n", hr);
    WindowsDeleteString(hname);

    close_handler_ref = 1;
    hr = ISystemNavigationManagerPreview_add_CloseRequested(mgr, &test_close_handler, &tok);
    ok(hr == S_OK && tok.value != 0 && close_handler_ref == 2,
       "add_CloseRequested got %#lx tok=%I64d ref=%ld\n", hr, tok.value, close_handler_ref);

    hr = ISystemNavigationManagerPreview_remove_CloseRequested(mgr, tok);
    ok(hr == S_OK && close_handler_ref == 1,
       "remove_CloseRequested got %#lx ref=%ld\n", hr, close_handler_ref);

    ISystemNavigationManagerPreview_Release(mgr);
    ISystemNavigationManagerPreviewStatics_Release(statics);
    IActivationFactory_Release(af);
}

START_TEST(coreuicomponents)
{
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize got %#lx\n", hr);

    test_system_navigation_manager();
    test_system_navigation_manager_preview();

    RoUninitialize();
}
