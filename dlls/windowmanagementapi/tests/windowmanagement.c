/*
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
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Composition
#define WIDL_using_Windows_UI_WindowManagement
#define WIDL_using_Windows_UI_WindowManagement_Preview
#include "windows.foundation.h"
#include "windows.system.h"
#include "windows.ui.h"
#include "windows.ui.composition.h"
#include "windows.ui.windowmanagement.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

static void test_presentation_configs(void)
{
    IInspectable *inst = NULL;
    IAppWindowPresentationConfiguration *base = NULL;
    IFullScreenPresentationConfiguration *fs = NULL;
    IUnknown *unk = NULL;
    AppWindowPresentationKind kind;
    boolean excl;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_DefaultPresentationConfiguration,
                              wcslen( RuntimeClass_Windows_UI_WindowManagement_DefaultPresentationConfiguration ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK && inst != NULL, "DefaultPresentationConfiguration failed: %#lx\n", hr );
    if (inst)
    {
        hr = IInspectable_QueryInterface( inst, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker hr %#lx\n", hr );
        hr = IInspectable_QueryInterface( inst, &IID_IAppWindowPresentationConfiguration, (void **)&base );
        ok( hr == S_OK && base != NULL, "QI base failed: %#lx\n", hr );
        if (base)
        {
            hr = IAppWindowPresentationConfiguration_get_Kind( base, &kind );
            ok( hr == S_OK && kind == AppWindowPresentationKind_Default, "kind %d hr %#lx\n", kind, hr );
            IAppWindowPresentationConfiguration_Release( base );
        }
        IInspectable_Release( inst );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_CompactOverlayPresentationConfiguration,
                              wcslen( RuntimeClass_Windows_UI_WindowManagement_CompactOverlayPresentationConfiguration ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK && inst != NULL, "CompactOverlay failed: %#lx\n", hr );
    if (inst)
    {
        hr = IInspectable_QueryInterface( inst, &IID_IAppWindowPresentationConfiguration, (void **)&base );
        ok( hr == S_OK && base != NULL, "QI base failed: %#lx\n", hr );
        if (base)
        {
            hr = IAppWindowPresentationConfiguration_get_Kind( base, &kind );
            ok( hr == S_OK && kind == AppWindowPresentationKind_CompactOverlay, "kind %d hr %#lx\n", kind, hr );
            IAppWindowPresentationConfiguration_Release( base );
        }
        IInspectable_Release( inst );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_FullScreenPresentationConfiguration,
                              wcslen( RuntimeClass_Windows_UI_WindowManagement_FullScreenPresentationConfiguration ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK && inst != NULL, "FullScreen failed: %#lx\n", hr );
    if (inst)
    {
        hr = IInspectable_QueryInterface( inst, &IID_IFullScreenPresentationConfiguration, (void **)&fs );
        ok( hr == S_OK && fs != NULL, "QI IFullScreen failed: %#lx\n", hr );
        if (fs)
        {
            hr = IFullScreenPresentationConfiguration_put_IsExclusive( fs, TRUE );
            ok( hr == S_OK, "put_IsExclusive hr %#lx\n", hr );
            excl = FALSE;
            hr = IFullScreenPresentationConfiguration_get_IsExclusive( fs, &excl );
            ok( hr == S_OK && excl == TRUE, "get_IsExclusive %d hr %#lx\n", excl, hr );
            IFullScreenPresentationConfiguration_Release( fs );
        }
        IInspectable_Release( inst );
    }
}

static void test_appwindow_and_env(void)
{
    IAppWindowStatics *statics = NULL;
    IAsyncOperation_AppWindow *op = NULL;
    IAppWindow *aw = NULL;
    IAppWindowPresenter *pres = NULL;
    IAppWindowTitleBar *tb = NULL;
    IWindowingEnvironmentStatics *westatics = NULL;
    IVectorView_WindowingEnvironment *envs = NULL;
    IWindowingEnvironment *env = NULL;
    IVectorView_DisplayRegion *regions = NULL;
    UINT32 count = 0;
    boolean ok_flag = FALSE;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindow,
                              wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindow ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IAppWindowStatics, (void **)&statics );
    WindowsDeleteString( str );
    ok( hr == S_OK && statics != NULL, "AppWindowStatics failed: %#lx\n", hr );
    if (statics)
    {
        hr = IAppWindowStatics_TryCreateAsync( statics, &op );
        ok( hr == S_OK && op != NULL, "TryCreateAsync failed: %#lx\n", hr );
        if (op)
        {
            hr = IAsyncOperation_AppWindow_GetResults( op, &aw );
            ok( hr == S_OK && aw != NULL, "GetResults failed: %#lx\n", hr );
            if (aw)
            {
                hr = IAppWindow_get_Presenter( aw, &pres );
                ok( hr == S_OK && pres != NULL, "get_Presenter failed: %#lx\n", hr );
                if (pres)
                {
                    hr = IAppWindowPresenter_RequestPresentationByKind( pres, AppWindowPresentationKind_FullScreen, &ok_flag );
                    ok( hr == S_OK && ok_flag == TRUE, "RequestPresentationByKind failed: %#lx\n", hr );
                    IAppWindowPresenter_Release( pres );
                }
                hr = IAppWindow_get_TitleBar( aw, &tb );
                ok( hr == S_OK && tb != NULL, "get_TitleBar failed: %#lx\n", hr );
                if (tb)
                {
                    hr = IAppWindowTitleBar_put_ExtendsContentIntoTitleBar( tb, TRUE );
                    ok( hr == S_OK, "put_ExtendsContentIntoTitleBar failed: %#lx\n", hr );
                    IAppWindowTitleBar_Release( tb );
                }
                IAppWindow_Release( aw );
            }
            IAsyncOperation_AppWindow_Release( op );
        }
        IAppWindowStatics_Release( statics );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment,
                              wcslen( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IWindowingEnvironmentStatics, (void **)&westatics );
    WindowsDeleteString( str );
    ok( hr == S_OK && westatics != NULL, "WindowingEnvironmentStatics failed: %#lx\n", hr );
    if (westatics)
    {
        hr = IWindowingEnvironmentStatics_FindAll( westatics, &envs );
        ok( hr == S_OK && envs != NULL, "FindAll failed: %#lx\n", hr );
        if (envs)
        {
            hr = IVectorView_WindowingEnvironment_get_Size( envs, &count );
            ok( hr == S_OK && count >= 1, "Size %u hr %#lx\n", count, hr );
            hr = IVectorView_WindowingEnvironment_GetAt( envs, 0, &env );
            ok( hr == S_OK && env != NULL, "GetAt failed: %#lx\n", hr );
            if (env)
            {
                hr = IWindowingEnvironment_GetDisplayRegions( env, &regions );
                ok( hr == S_OK && regions != NULL, "GetDisplayRegions failed: %#lx\n", hr );
                if (regions)
                {
                    hr = IVectorView_DisplayRegion_get_Size( regions, &count );
                    ok( hr == S_OK && count >= 1, "DisplayRegions size %u hr %#lx\n", count, hr );
                    IVectorView_DisplayRegion_Release( regions );
                }
                IWindowingEnvironment_Release( env );
            }
            IVectorView_WindowingEnvironment_Release( envs );
        }
        IWindowingEnvironmentStatics_Release( westatics );
    }
}

START_TEST(windowmanagement)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );
    test_presentation_configs();
    test_appwindow_and_env();
    RoUninitialize();
}
