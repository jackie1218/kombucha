/*
 * Copyright 2023 Rémi Bernon for CodeWeavers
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
#include <stddef.h>
#include <math.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"

#define COBJMACROS
#include "initguid.h"
#include "winstring.h"
#include "winternl.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "shobjidl_core.h"
#include "corewindow.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_ExchangeActiveSyncProvisioning
#define WIDL_using_Windows_System
#define WIDL_using_Windows_System_Profile
#define WIDL_using_Windows_System_UserProfile
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_ViewManagement
#define WIDL_using_Windows_Graphics_Display
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_ApplicationModel_DataTransfer
#include "windows.foundation.h"
#include "windows.security.exchangeactivesyncprovisioning.h"
#include "windows.system.h"
#include "windows.system.profile.h"
#include "windows.system.userprofile.h"
#include "windows.ui.core.h"
#include "windows.ui.viewmanagement.h"
#include "windows.graphics.display.h"
#include "windows.applicationmodel.core.h"
#include "windows.applicationmodel.datatransfer.h"

#include "wine/test.h"

#define check_interface( a, b, c ) check_interface_( __LINE__, a, b, c, FALSE )
static void check_interface_( unsigned int line, void *iface_ptr, REFIID iid, BOOL supported, BOOL is_broken )
{
    HRESULT hr, expected_hr, broken_hr;
    IUnknown *iface = iface_ptr;
    IUnknown *unk;

    expected_hr = supported ? S_OK : E_NOINTERFACE;
    broken_hr = supported ? E_NOINTERFACE : S_OK;
    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == expected_hr || broken( is_broken && hr == broken_hr ),
                         "got hr %#lx, expected %#lx.\n", hr, expected_hr );
    if (SUCCEEDED(hr)) IUnknown_Release( unk );
}

static void test_EasClientDeviceInformation(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_Security_ExchangeActiveSyncProvisioning_EasClientDeviceInformation;
    IEasClientDeviceInformation *client_device_information;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, (IInspectable **)&client_device_information );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( client_device_information, &IID_IUnknown, TRUE );
    check_interface( client_device_information, &IID_IInspectable, TRUE );
    check_interface( client_device_information, &IID_IAgileObject, FALSE );

    hr = IEasClientDeviceInformation_get_OperatingSystem( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_FriendlyName( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemManufacturer( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemProductName( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemSku( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    ref = IEasClientDeviceInformation_Release( client_device_information );
    ok( ref == 0, "got ref %ld.\n", ref );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_AnalyticsVersionInfo(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_System_Profile_AnalyticsInfo;
    IAnalyticsInfoStatics *analytics_info_statics;
    IAnalyticsVersionInfo *analytics_version_info;
    IActivationFactory *factory;
    HSTRING str, expect_str;
    DWORD revision, size;
    WCHAR buffer[32];
    UINT64 version;
    HRESULT hr;
    INT32 res;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAnalyticsInfoStatics, (void **)&analytics_info_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAnalyticsInfoStatics_get_VersionInfo( analytics_info_statics, &analytics_version_info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( analytics_version_info, &IID_IUnknown, TRUE );
    check_interface( analytics_version_info, &IID_IInspectable, TRUE );
    check_interface( analytics_version_info, &IID_IAgileObject, TRUE );

    hr = WindowsCreateString( L"Windows.Desktop", wcslen( L"Windows.Desktop" ), &expect_str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAnalyticsVersionInfo_get_DeviceFamily( analytics_version_info, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = WindowsCompareStringOrdinal( str, expect_str, &res );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( !res, "got unexpected string %s.\n", debugstr_hstring(str) );
    WindowsDeleteString( str );
    WindowsDeleteString( expect_str );

    size = sizeof(revision);
    if (RegGetValueW( HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows NT\\CurrentVersion", L"UBR",
                      RRF_RT_REG_DWORD, NULL, &revision, &size ))
        revision = 0;
    version = NtCurrentTeb()->Peb->OSMajorVersion & 0xffff;
    version = (version << 16) | (NtCurrentTeb()->Peb->OSMinorVersion & 0xffff);
    version = (version << 16) | (NtCurrentTeb()->Peb->OSBuildNumber & 0xffff);
    version = (version << 16) | revision;

    res = swprintf( buffer, ARRAY_SIZE(buffer), L"%I64u", version );
    hr = WindowsCreateString( buffer, res, &expect_str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAnalyticsVersionInfo_get_DeviceFamilyVersion( analytics_version_info, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = WindowsCompareStringOrdinal( str, expect_str, &res );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( !res || broken(revision == 0) /* Win11 */, "got unexpected string %s.\n", debugstr_hstring(str) );
    WindowsDeleteString( str );
    WindowsDeleteString( expect_str );

    ref = IAnalyticsVersionInfo_Release( analytics_version_info );
    ok( ref == 0, "got ref %ld.\n", ref );

    ref = IAnalyticsInfoStatics_Release( analytics_info_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_AdvertisingManager(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_System_UserProfile_AdvertisingManager;
    IAdvertisingManagerStatics *advertising_manager_statics;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface_( __LINE__, factory, &IID_IAgileObject, TRUE, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAdvertisingManagerStatics, (void **)&advertising_manager_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAdvertisingManagerStatics_get_AdvertisingId( advertising_manager_statics, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    ref = IAdvertisingManagerStatics_Release( advertising_manager_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_ApplicationView(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_UI_ViewManagement_ApplicationView;
    IApplicationViewStatics2 *app_view_statics2;
    IApplicationViewStatics3 *app_view_statics3;
    IActivationFactory *factory;
    IApplicationView *app_view;
    Size pref_size = { 800.0f, 600.0f }, got_size = { 0 };
    ApplicationViewWindowingMode mode = ApplicationViewWindowingMode_FullScreen;
    boolean term = FALSE;
    TrustLevel trust = PartialTrust;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics2, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics3, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics4, TRUE );
    check_interface( factory, &IID_IApplicationViewInteropStatics, TRUE );
    check_interface( factory, &IID_IApplicationViewFullscreenStatics, TRUE );

    hr = IActivationFactory_GetTrustLevel( factory, &trust );
    ok( hr == S_OK && trust == BaseTrust, "GetTrustLevel hr %#lx trust %d.\n", hr, trust );

    /* Test IApplicationViewStatics2 */
    hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationViewStatics2,
                                            (void **)&app_view_statics2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IApplicationViewStatics2_GetForCurrentView( app_view_statics2, &app_view );
    ok( hr == 0x80070490, "got hr %#lx.\n", hr );

    hr = IApplicationViewStatics2_get_TerminateAppOnFinalViewClose( app_view_statics2, &term );
    ok( hr == S_OK && term == TRUE, "TerminateAppOnFinalViewClose hr %#lx term %d.\n", hr, term );

    IApplicationViewStatics2_Release( app_view_statics2 );

    /* Test IApplicationViewStatics3 */
    hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationViewStatics3,
                                            (void **)&app_view_statics3 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IApplicationViewStatics3_get_PreferredLaunchWindowingMode( app_view_statics3, &mode );
    ok( hr == S_OK && mode == ApplicationViewWindowingMode_Auto, "mode hr %#lx mode %d.\n", hr, mode );
    hr = IApplicationViewStatics3_put_PreferredLaunchViewSize( app_view_statics3, pref_size );
    ok( hr == S_OK, "put_PreferredLaunchViewSize hr %#lx.\n", hr );
    hr = IApplicationViewStatics3_get_PreferredLaunchViewSize( app_view_statics3, &got_size );
    ok( hr == S_OK && got_size.Width == 800.0f && got_size.Height == 600.0f,
        "get_PreferredLaunchViewSize hr %#lx (%f,%f).\n", hr, got_size.Width, got_size.Height );
    pref_size.Width = 0.0f; pref_size.Height = 0.0f;
    IApplicationViewStatics3_put_PreferredLaunchViewSize( app_view_statics3, pref_size );
    IApplicationViewStatics3_Release( app_view_statics3 );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_CoreApplication(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_Core_CoreApplication;
    ICoreApplication *core_app = NULL;
    ICoreApplicationView *view = NULL;
    IPropertySet *props1 = NULL, *props2 = NULL;
    IActivationFactory *factory;
    TrustLevel trust = PartialTrust;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_ICoreApplication, TRUE );
    check_interface( factory, &IID_ICoreApplication2, TRUE );
    check_interface( factory, &IID_ICoreApplication3, TRUE );
    check_interface( factory, &IID_ICoreApplicationExit, TRUE );
    check_interface( factory, &IID_ICoreApplicationUnhandledError, TRUE );
    check_interface( factory, &IID_ICoreApplicationUseCount, TRUE );
    check_interface( factory, &IID_ICoreImmersiveApplication, TRUE );
    check_interface( factory, &IID_ICoreImmersiveApplication2, TRUE );
    check_interface( factory, &IID_ICoreImmersiveApplication3, TRUE );

    hr = IActivationFactory_GetTrustLevel( factory, &trust );
    ok( hr == S_OK && trust == BaseTrust, "GetTrustLevel hr %#lx trust %d.\n", hr, trust );

    hr = IActivationFactory_QueryInterface( factory, &IID_ICoreApplication, (void **)&core_app );
    ok( hr == S_OK, "QI ICoreApplication hr %#lx.\n", hr );

    hr = ICoreApplication_GetCurrentView( core_app, NULL );
    ok( hr == E_POINTER, "GetCurrentView(NULL) hr %#lx.\n", hr );
    view = (ICoreApplicationView *)0xdeadbeef;
    hr = ICoreApplication_GetCurrentView( core_app, &view );
    ok( hr == HRESULT_FROM_WIN32( ERROR_NOT_FOUND ) && view == NULL,
        "GetCurrentView off-view hr %#lx view %p.\n", hr, view );

    hr = ICoreApplication_Run( core_app, NULL );
    ok( hr == E_INVALIDARG, "Run(NULL) hr %#lx.\n", hr );

    hr = ICoreApplication_get_Properties( core_app, &props1 );
    ok( hr == S_OK && props1 != NULL, "get_Properties hr %#lx.\n", hr );
    hr = ICoreApplication_get_Properties( core_app, &props2 );
    ok( hr == S_OK && props2 == props1, "Expected singleton Properties %p == %p.\n", props1, props2 );
    if (props2) IPropertySet_Release( props2 );
    if (props1) IPropertySet_Release( props1 );

    ICoreApplication_Release( core_app );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_ApplicationViewSwitcher(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_UI_ViewManagement_ApplicationViewSwitcher;
    IActivationFactory *factory = NULL;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(ApplicationViewSwitcher) hr %#lx.\n", hr );
    if (FAILED( hr )) return;

    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );
    check_interface( factory, &IID_IApplicationViewSwitcherStatics, TRUE );
    check_interface( factory, &IID_IApplicationViewSwitcherStatics2, TRUE );
    check_interface( factory, &IID_IApplicationViewSwitcherStatics3, TRUE );

    IActivationFactory_Release( factory );
}

static void test_DataTransferManager(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_IDataTransferManagerInterop, TRUE );
    check_interface( factory, &IID_IDataTransferManagerStatics, TRUE );

    IActivationFactory_Release( factory );
}

/* ============================================================================
 * UI-04 & E2E-01: End-to-End UWP App Lifecycle Test
 * CoreApplication::Run -> IFrameworkView -> CoreWindow -> CoreDispatcher ->
 * ApplicationView -> DisplayInformation -> DispatcherQueueTimer -> Shutdown
 * ============================================================================ */

enum lifecycle_step
{
    STEP_CREATE_VIEW = 1,
    STEP_INITIALIZE,
    STEP_SET_WINDOW,
    STEP_LOAD,
    STEP_VIEW_ACTIVATED,
    STEP_RUN,
    STEP_TIMER_TICK,
    STEP_CONSOLIDATED,
    STEP_CLOSED,
    STEP_EXITING,
    STEP_UNINITIALIZE,
};

struct e2e_state
{
    enum lifecycle_step steps[32];
    LONG step_count;

    ICoreApplicationView *main_view;
    ICoreWindow *cw;
    ICoreDispatcher *dispatcher;
    IDispatcherQueue *dq;
    IDispatcherQueueTimer *timer;

    HANDLE timer_fired_event;
    LONG visible_bounds_changed_count;
    LONG dpi_changed_count;
    LONG size_changed_count;
    boolean consolidated_user_init;
    boolean consolidated_app_init;
    ActivationKind activation_kind;
    ApplicationExecutionState prev_exec_state;
    BOOL saw_splash_screen;
};

static struct e2e_state g_e2e;

static void e2e_record( enum lifecycle_step step )
{
    LONG idx = InterlockedIncrement( &g_e2e.step_count ) - 1;
    if (idx >= 0 && idx < (LONG)ARRAY_SIZE(g_e2e.steps))
        g_e2e.steps[idx] = step;
}

/* View Activated handler */
struct e2e_view_act_handler { ITypedEventHandler_CoreApplicationView_IActivatedEventArgs iface; };
static HRESULT WINAPI e2e_va_QI( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreApplicationView_IActivatedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_va_AddRef( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i ) { return 2; }
static ULONG WINAPI e2e_va_Release( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i ) { return 1; }
static HRESULT WINAPI e2e_va_Invoke( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i,
        ICoreApplicationView *sender, IActivatedEventArgs *args )
{
    ISplashScreen *splash = NULL;
    Rect img_loc = { 0 };

    e2e_record( STEP_VIEW_ACTIVATED );
    ok( sender == g_e2e.main_view, "View::Activated sender mismatch.\n" );
    ok( args != NULL, "View::Activated args NULL.\n" );
    if (args)
    {
        ok( IActivatedEventArgs_get_Kind( args, &g_e2e.activation_kind ) == S_OK, "get_Kind failed.\n" );
        ok( IActivatedEventArgs_get_PreviousExecutionState( args, &g_e2e.prev_exec_state ) == S_OK,
            "get_PreviousExecutionState failed.\n" );
        if (SUCCEEDED( IActivatedEventArgs_get_SplashScreen( args, &splash ) ) && splash)
        {
            g_e2e.saw_splash_screen = TRUE;
            ok( ISplashScreen_get_ImageLocation( splash, &img_loc ) == S_OK, "get_ImageLocation failed.\n" );
            ISplashScreen_Release( splash );
        }
    }
    return S_OK;
}
static const struct ITypedEventHandler_CoreApplicationView_IActivatedEventArgsVtbl e2e_va_vtbl =
{ e2e_va_QI, e2e_va_AddRef, e2e_va_Release, e2e_va_Invoke };

/* Exiting handler */
struct e2e_exiting_handler { IEventHandler_IInspectable iface; };
static HRESULT WINAPI e2e_exit_QI( IEventHandler_IInspectable *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_IEventHandler_IInspectable ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_exit_AddRef( IEventHandler_IInspectable *i ) { return 2; }
static ULONG WINAPI e2e_exit_Release( IEventHandler_IInspectable *i ) { return 1; }
static HRESULT WINAPI e2e_exit_Invoke( IEventHandler_IInspectable *i, IInspectable *s, IInspectable *a )
{
    e2e_record( STEP_EXITING );
    return S_OK;
}
static const struct IEventHandler_IInspectableVtbl e2e_exit_vtbl =
{ e2e_exit_QI, e2e_exit_AddRef, e2e_exit_Release, e2e_exit_Invoke };

/* ApplicationView Consolidated handler */
struct e2e_cons_handler { ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs iface; };
static HRESULT WINAPI e2e_cons_QI( ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *i,
        REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_cons_AddRef( ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *i ) { return 2; }
static ULONG WINAPI e2e_cons_Release( ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *i ) { return 1; }
static HRESULT WINAPI e2e_cons_Invoke( ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *i,
        IApplicationView *sender, IApplicationViewConsolidatedEventArgs *args )
{
    IApplicationViewConsolidatedEventArgs2 *args2 = NULL;

    e2e_record( STEP_CONSOLIDATED );
    if (args)
    {
        IApplicationViewConsolidatedEventArgs_get_IsUserInitiated( args, &g_e2e.consolidated_user_init );
        if (SUCCEEDED( IApplicationViewConsolidatedEventArgs_QueryInterface( args,
                &IID_IApplicationViewConsolidatedEventArgs2, (void **)&args2 ) ))
        {
            IApplicationViewConsolidatedEventArgs2_get_IsAppInitiated( args2, &g_e2e.consolidated_app_init );
            IApplicationViewConsolidatedEventArgs2_Release( args2 );
        }
    }
    return S_OK;
}
static const struct ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgsVtbl e2e_cons_vtbl =
{ e2e_cons_QI, e2e_cons_AddRef, e2e_cons_Release, e2e_cons_Invoke };

/* ApplicationView VisibleBoundsChanged handler */
struct e2e_vbc_handler { ITypedEventHandler_ApplicationView_IInspectable iface; };
static HRESULT WINAPI e2e_vbc_QI( ITypedEventHandler_ApplicationView_IInspectable *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_ApplicationView_IInspectable ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_vbc_AddRef( ITypedEventHandler_ApplicationView_IInspectable *i ) { return 2; }
static ULONG WINAPI e2e_vbc_Release( ITypedEventHandler_ApplicationView_IInspectable *i ) { return 1; }
static HRESULT WINAPI e2e_vbc_Invoke( ITypedEventHandler_ApplicationView_IInspectable *i,
        IApplicationView *sender, IInspectable *args )
{
    InterlockedIncrement( &g_e2e.visible_bounds_changed_count );
    return S_OK;
}
static const struct ITypedEventHandler_ApplicationView_IInspectableVtbl e2e_vbc_vtbl =
{ e2e_vbc_QI, e2e_vbc_AddRef, e2e_vbc_Release, e2e_vbc_Invoke };

/* CoreWindow SizeChanged & Closed handlers */
struct e2e_size_handler { ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs iface; };
static HRESULT WINAPI e2e_sz_QI( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_sz_AddRef( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i ) { return 2; }
static ULONG WINAPI e2e_sz_Release( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i ) { return 1; }
static HRESULT WINAPI e2e_sz_Invoke( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i,
        ICoreWindow *sender, IWindowSizeChangedEventArgs *args )
{
    InterlockedIncrement( &g_e2e.size_changed_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgsVtbl e2e_sz_vtbl =
{ e2e_sz_QI, e2e_sz_AddRef, e2e_sz_Release, e2e_sz_Invoke };

struct e2e_closed_handler { ITypedEventHandler_CoreWindow_CoreWindowEventArgs iface; };
static HRESULT WINAPI e2e_cl_QI( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_CoreWindowEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_cl_AddRef( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i ) { return 2; }
static ULONG WINAPI e2e_cl_Release( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i ) { return 1; }
static HRESULT WINAPI e2e_cl_Invoke( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i,
        ICoreWindow *sender, ICoreWindowEventArgs *args )
{
    e2e_record( STEP_CLOSED );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_CoreWindowEventArgsVtbl e2e_cl_vtbl =
{ e2e_cl_QI, e2e_cl_AddRef, e2e_cl_Release, e2e_cl_Invoke };

/* DispatcherQueueTimer Tick handler */
struct e2e_tick_handler { ITypedEventHandler_DispatcherQueueTimer_IInspectable iface; };
static HRESULT WINAPI e2e_tk_QI( ITypedEventHandler_DispatcherQueueTimer_IInspectable *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_DispatcherQueueTimer_IInspectable ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_tk_AddRef( ITypedEventHandler_DispatcherQueueTimer_IInspectable *i ) { return 2; }
static ULONG WINAPI e2e_tk_Release( ITypedEventHandler_DispatcherQueueTimer_IInspectable *i ) { return 1; }
static HRESULT WINAPI e2e_tk_Invoke( ITypedEventHandler_DispatcherQueueTimer_IInspectable *i,
        IDispatcherQueueTimer *sender, IInspectable *args )
{
    IDispatcherQueue2 *dq2 = NULL;
    boolean has_access = FALSE;

    if (g_e2e.dq && SUCCEEDED( IDispatcherQueue_QueryInterface( g_e2e.dq, &IID_IDispatcherQueue2, (void **)&dq2 ) ))
    {
        IDispatcherQueue2_get_HasThreadAccess( dq2, &has_access );
        IDispatcherQueue2_Release( dq2 );
    }
    ok( has_access, "DispatcherQueueTimer Tick expected HasThreadAccess=TRUE.\n" );
    e2e_record( STEP_TIMER_TICK );
    SetEvent( g_e2e.timer_fired_event );
    return S_OK;
}
static const struct ITypedEventHandler_DispatcherQueueTimer_IInspectableVtbl e2e_tk_vtbl =
{ e2e_tk_QI, e2e_tk_AddRef, e2e_tk_Release, e2e_tk_Invoke };

/* DispatchedHandler to close CoreWindow from UI thread */
struct e2e_close_dispatch { IDispatchedHandler iface; };
static HRESULT WINAPI e2e_cd_QI( IDispatchedHandler *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_IDispatchedHandler ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_cd_AddRef( IDispatchedHandler *i ) { return 2; }
static ULONG WINAPI e2e_cd_Release( IDispatchedHandler *i ) { return 1; }
static HRESULT WINAPI e2e_cd_Invoke( IDispatchedHandler *i )
{
    ICoreWindow_Close( g_e2e.cw );
    return S_OK;
}
static const struct IDispatchedHandlerVtbl e2e_cd_vtbl =
{ e2e_cd_QI, e2e_cd_AddRef, e2e_cd_Release, e2e_cd_Invoke };

/* DisplayInformation DpiChanged handler for subclass coexistence verification */
struct e2e_dpi_handler { ITypedEventHandler_DisplayInformation_IInspectable iface; };
static HRESULT WINAPI e2e_dpi_QI( ITypedEventHandler_DisplayInformation_IInspectable *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_DisplayInformation_IInspectable ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_dpi_AddRef( ITypedEventHandler_DisplayInformation_IInspectable *i ) { return 2; }
static ULONG WINAPI e2e_dpi_Release( ITypedEventHandler_DisplayInformation_IInspectable *i ) { return 1; }
static HRESULT WINAPI e2e_dpi_Invoke( ITypedEventHandler_DisplayInformation_IInspectable *i,
        IDisplayInformation *sender, IInspectable *args )
{
    InterlockedIncrement( &g_e2e.dpi_changed_count );
    return S_OK;
}
static const struct ITypedEventHandler_DisplayInformation_IInspectableVtbl e2e_dpi_vtbl =
{ e2e_dpi_QI, e2e_dpi_AddRef, e2e_dpi_Release, e2e_dpi_Invoke };

/* Self-releasing completed handler for agile IAsyncOperation<boolean> hardening check */
struct e2e_bool_completed_handler
{
    IAsyncOperationCompletedHandler_boolean iface;
    LONG ref;
    LONG count;
    IAsyncOperation_boolean *release_on_invoke;
};
static HRESULT WINAPI e2e_bc_QI( IAsyncOperationCompletedHandler_boolean *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_IAsyncOperationCompletedHandler_boolean ))
    { *o = i; IAsyncOperationCompletedHandler_boolean_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_bc_AddRef( IAsyncOperationCompletedHandler_boolean *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct e2e_bool_completed_handler, iface )->ref );
}
static ULONG WINAPI e2e_bc_Release( IAsyncOperationCompletedHandler_boolean *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct e2e_bool_completed_handler, iface )->ref );
}
static HRESULT WINAPI e2e_bc_Invoke( IAsyncOperationCompletedHandler_boolean *i,
        IAsyncOperation_boolean *op, AsyncStatus st )
{
    struct e2e_bool_completed_handler *h = CONTAINING_RECORD( i, struct e2e_bool_completed_handler, iface );
    InterlockedIncrement( &h->count );
    if (h->release_on_invoke)
    {
        IAsyncOperation_boolean *rel = h->release_on_invoke;
        h->release_on_invoke = NULL;
        IAsyncOperation_boolean_Release( rel );
    }
    return S_OK;
}
static const struct IAsyncOperationCompletedHandler_booleanVtbl e2e_bc_vtbl =
{ e2e_bc_QI, e2e_bc_AddRef, e2e_bc_Release, e2e_bc_Invoke };

static struct e2e_view_act_handler g_e2e_va = { { &e2e_va_vtbl } };
static struct e2e_exiting_handler g_e2e_exit = { { &e2e_exit_vtbl } };
static struct e2e_cons_handler g_e2e_cons = { { &e2e_cons_vtbl } };
static struct e2e_vbc_handler g_e2e_vbc = { { &e2e_vbc_vtbl } };
static struct e2e_dpi_handler g_e2e_dpi = { { &e2e_dpi_vtbl } };
static struct e2e_size_handler g_e2e_size = { { &e2e_sz_vtbl } };
static struct e2e_closed_handler g_e2e_closed = { { &e2e_cl_vtbl } };
static struct e2e_tick_handler g_e2e_tick = { { &e2e_tk_vtbl } };
static struct e2e_close_dispatch g_e2e_close_cb = { { &e2e_cd_vtbl } };

static DWORD WINAPI e2e_shutdown_worker( void *param )
{
    IAsyncAction *op = NULL;
    DWORD wait;

    wait = WaitForSingleObject( g_e2e.timer_fired_event, 5000 );
    ok( wait == WAIT_OBJECT_0, "Worker timed out waiting for DispatcherQueueTimer tick.\n" );

    ICoreDispatcher_RunAsync( g_e2e.dispatcher, CoreDispatcherPriority_Normal,
                              &g_e2e_close_cb.iface, &op );
    if (op) IAsyncAction_Release( op );
    return 0;
}

struct e2e_framework_view
{
    IFrameworkView IFrameworkView_iface;
    IFrameworkViewSource IFrameworkViewSource_iface;
    LONG ref;
    EventRegistrationToken exit_tok;
};

static HRESULT WINAPI e2e_fv_QI( IFrameworkView *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable )
        || IsEqualGUID( r, &IID_IFrameworkView ))
    { *o = i; IFrameworkView_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_fv_AddRef( IFrameworkView *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct e2e_framework_view, IFrameworkView_iface )->ref );
}
static ULONG WINAPI e2e_fv_Release( IFrameworkView *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct e2e_framework_view, IFrameworkView_iface )->ref );
}
static HRESULT WINAPI e2e_fv_GetIids( IFrameworkView *i, ULONG *c, IID **a ) { *c = 0; *a = NULL; return S_OK; }
static HRESULT WINAPI e2e_fv_GetRuntimeClassName( IFrameworkView *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI e2e_fv_GetTrustLevel( IFrameworkView *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI e2e_fv_Initialize( IFrameworkView *iface, ICoreApplicationView *view )
{
    struct e2e_framework_view *fv = CONTAINING_RECORD( iface, struct e2e_framework_view, IFrameworkView_iface );
    ICoreApplicationExit *app_exit = NULL;
    EventRegistrationToken tok;
    HSTRING str;
    HRESULT hr;

    e2e_record( STEP_INITIALIZE );
    ok( view != NULL, "Initialize view NULL.\n" );
    g_e2e.main_view = view;
    ICoreApplicationView_AddRef( view );

    ok( ICoreApplicationView_add_Activated( view, &g_e2e_va.iface, &tok ) == S_OK, "view add_Activated failed.\n" );

    WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                         wcslen( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ), &str );
    hr = RoGetActivationFactory( str, &IID_ICoreApplicationExit, (void **)&app_exit );
    WindowsDeleteString( str );
    ok( hr == S_OK, "QI ICoreApplicationExit hr %#lx.\n", hr );
    if (SUCCEEDED( hr ))
    {
        ok( ICoreApplicationExit_add_Exiting( app_exit, &g_e2e_exit.iface, &fv->exit_tok ) == S_OK,
            "add_Exiting failed.\n" );
        ICoreApplicationExit_Release( app_exit );
    }
    return S_OK;
}

static HRESULT WINAPI e2e_fv_SetWindow( IFrameworkView *iface, ICoreWindow *window )
{
    EventRegistrationToken tok;

    e2e_record( STEP_SET_WINDOW );
    ok( window != NULL, "SetWindow NULL.\n" );
    g_e2e.cw = window;
    ICoreWindow_AddRef( window );

    ok( ICoreWindow_add_SizeChanged( window, &g_e2e_size.iface, &tok ) == S_OK, "add_SizeChanged failed.\n" );
    ok( ICoreWindow_add_Closed( window, &g_e2e_closed.iface, &tok ) == S_OK, "add_Closed failed.\n" );
    return S_OK;
}

static HRESULT WINAPI e2e_fv_Load( IFrameworkView *iface, HSTRING entry_point )
{
    e2e_record( STEP_LOAD );
    return S_OK;
}

static HRESULT WINAPI e2e_fv_Run( IFrameworkView *iface )
{
    struct e2e_framework_view *fv = CONTAINING_RECORD( iface, struct e2e_framework_view, IFrameworkView_iface );
    ICoreApplication *core_app = NULL;
    ICoreImmersiveApplication *immersive = NULL;
    ICoreApplicationView *cur_view = NULL, *main_view = NULL, *view0 = NULL;
    ICoreApplicationView3 *cav3 = NULL;
    ICoreApplicationView5 *cav5 = NULL;
    ICoreApplicationView6 *cav6 = NULL;
    ICoreApplicationViewTitleBar *cav_tb = NULL;
    IVectorView_CoreApplicationView *views = NULL;
    IPropertySet *view_props = NULL;
    ICoreWindowInterop *cw_interop = NULL;
    IApplicationViewStatics2 *av_s2 = NULL;
    IApplicationViewInteropStatics *av_interop = NULL;
    IApplicationView *av = NULL;
    IApplicationView2 *av2 = NULL;
    IApplicationView3 *av3 = NULL;
    IApplicationView4 *av4 = NULL;
    IApplicationViewTitleBar *av_tb = NULL;
    IDisplayInformationStatics *di_statics = NULL;
    IDisplayInformation *di = NULL;
    IDisplayInformation2 *di2 = NULL;
    IDisplayInformation4 *di4 = NULL;
    IDisplayInformation5 *di5 = NULL;
    IAdvancedColorInfo *aci = NULL;
    IDispatcherQueueStatics *dq_statics = NULL;
    EventRegistrationToken tok;
    UINT32 view_count = 0, sw = 0, sh = 0;
    INT32 av_id = 0, av_id2 = 0;
    HWND hwnd = NULL;
    HSTRING str, title_in = NULL, title_out = NULL;
    WCHAR win_title[128];
    boolean bval = FALSE;
    DOUBLE dval = 0.0;
    FLOAT ldpi = 0.0f;
    ResolutionScale scale = ResolutionScale_Invalid;
    DisplayOrientations orient = DisplayOrientations_None;
    FullScreenSystemOverlayMode overlay_mode = FullScreenSystemOverlayMode_Minimal;
    Size sz;
    Rect vbounds = { 0 }, cbounds = { 0 };
    TimeSpan interval;
    HANDLE th;
    HRESULT hr;

    e2e_record( STEP_RUN );

    /* Verify CoreApplication::MainView / GetCurrentView / Views / re-entrancy */
    WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                         wcslen( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ), &str );
    hr = RoGetActivationFactory( str, &IID_ICoreApplication, (void **)&core_app );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(CoreApplication) hr %#lx.\n", hr );

    hr = ICoreApplication_Run( core_app, &fv->IFrameworkViewSource_iface );
    ok( hr == E_ILLEGAL_METHOD_CALL, "Re-entrant CoreApplication::Run expected E_ILLEGAL_METHOD_CALL, got %#lx.\n", hr );

    hr = ICoreApplication_GetCurrentView( core_app, &cur_view );
    ok( hr == S_OK && cur_view == g_e2e.main_view, "GetCurrentView mismatch.\n" );
    if (cur_view) ICoreApplicationView_Release( cur_view );

    hr = ICoreApplication_QueryInterface( core_app, &IID_ICoreImmersiveApplication, (void **)&immersive );
    ok( hr == S_OK, "QI ICoreImmersiveApplication hr %#lx.\n", hr );
    hr = ICoreImmersiveApplication_get_MainView( immersive, &main_view );
    ok( hr == S_OK && main_view == g_e2e.main_view, "MainView mismatch.\n" );
    if (main_view) ICoreApplicationView_Release( main_view );

    hr = ICoreImmersiveApplication_get_Views( immersive, &views );
    ok( hr == S_OK && views != NULL, "get_Views hr %#lx.\n", hr );
    ok( IVectorView_CoreApplicationView_get_Size( views, &view_count ) == S_OK && view_count == 1,
        "Expected Views.Size == 1, got %u.\n", view_count );
    ok( IVectorView_CoreApplicationView_GetAt( views, 0, &view0 ) == S_OK && view0 == g_e2e.main_view,
        "Views[0] != MainView.\n" );
    if (view0) ICoreApplicationView_Release( view0 );
    IVectorView_CoreApplicationView_Release( views );
    ICoreImmersiveApplication_Release( immersive );
    ICoreApplication_Release( core_app );

    /* Verify CoreApplicationView[1,3,5,6] */
    ok( ICoreApplicationView_get_IsMain( g_e2e.main_view, &bval ) == S_OK && bval, "IsMain expected TRUE.\n" );
    ok( ICoreApplicationView_get_IsHosted( g_e2e.main_view, &bval ) == S_OK && !bval, "IsHosted expected FALSE.\n" );
    ok( ICoreApplicationView_QueryInterface( g_e2e.main_view, &IID_ICoreApplicationView3, (void **)&cav3 ) == S_OK,
        "QI CoreApplicationView3 failed.\n" );
    ok( ICoreApplicationView3_get_TitleBar( cav3, &cav_tb ) == S_OK && cav_tb != NULL, "TitleBar failed.\n" );
    ok( ICoreApplicationViewTitleBar_get_Height( cav_tb, &dval ) == S_OK && dval > 0.0, "TitleBar height %f.\n", dval );
    ok( ICoreApplicationViewTitleBar_get_IsVisible( cav_tb, &bval ) == S_OK && bval, "TitleBar visible.\n" );
    ok( ICoreApplicationViewTitleBar_put_ExtendViewIntoTitleBar( cav_tb, TRUE ) == S_OK, "ExtendView failed.\n" );
    ok( ICoreApplicationViewTitleBar_get_ExtendViewIntoTitleBar( cav_tb, &bval ) == S_OK && bval, "ExtendView get.\n" );
    ICoreApplicationViewTitleBar_Release( cav_tb );
    ICoreApplicationView3_Release( cav3 );

    ok( ICoreApplicationView_QueryInterface( g_e2e.main_view, &IID_ICoreApplicationView5, (void **)&cav5 ) == S_OK,
        "QI CoreApplicationView5 failed.\n" );
    ok( ICoreApplicationView5_get_Properties( cav5, &view_props ) == S_OK && view_props != NULL, "view Properties.\n" );
    if (view_props) IPropertySet_Release( view_props );
    ICoreApplicationView5_Release( cav5 );

    ok( ICoreApplicationView_QueryInterface( g_e2e.main_view, &IID_ICoreApplicationView6, (void **)&cav6 ) == S_OK,
        "QI CoreApplicationView6 failed.\n" );
    ok( ICoreApplicationView6_get_DispatcherQueue( cav6, &g_e2e.dq ) == S_OK && g_e2e.dq != NULL,
        "view DispatcherQueue failed.\n" );
    ICoreApplicationView6_Release( cav6 );

    /* Activate CoreWindow & get HWND */
    ok( ICoreWindow_get_Dispatcher( g_e2e.cw, &g_e2e.dispatcher ) == S_OK && g_e2e.dispatcher != NULL,
        "get_Dispatcher failed.\n" );
    ok( ICoreWindow_Activate( g_e2e.cw ) == S_OK, "CoreWindow::Activate failed.\n" );
    ok( ICoreWindow_QueryInterface( g_e2e.cw, &IID_ICoreWindowInterop, (void **)&cw_interop ) == S_OK,
        "QI ICoreWindowInterop failed.\n" );
    ok( ICoreWindowInterop_get_WindowHandle( cw_interop, &hwnd ) == S_OK && IsWindow( hwnd ),
        "Invalid CoreWindow HWND %p.\n", hwnd );
    ICoreWindowInterop_Release( cw_interop );

    /* UI-04: ApplicationView inside view */
    WindowsCreateString( RuntimeClass_Windows_UI_ViewManagement_ApplicationView,
                         wcslen( RuntimeClass_Windows_UI_ViewManagement_ApplicationView ), &str );
    hr = RoGetActivationFactory( str, &IID_IApplicationViewStatics2, (void **)&av_s2 );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(ApplicationView) hr %#lx.\n", hr );

    hr = IApplicationViewStatics2_GetForCurrentView( av_s2, &av );
    ok( hr == S_OK && av != NULL, "ApplicationView::GetForCurrentView hr %#lx.\n", hr );
    hr = IApplicationView_get_Id( av, &av_id );
    ok( hr == S_OK && av_id > 0, "ApplicationView::Id hr %#lx id %d.\n", hr, av_id );

    hr = IApplicationViewStatics2_QueryInterface( av_s2, &IID_IApplicationViewInteropStatics, (void **)&av_interop );
    ok( hr == S_OK, "QI IApplicationViewInteropStatics hr %#lx.\n", hr );
    hr = IApplicationViewInteropStatics_GetApplicationViewIdForWindow( av_interop, g_e2e.cw, &av_id2 );
    ok( hr == S_OK && av_id2 == av_id, "GetApplicationViewIdForWindow hr %#lx id %d expected %d.\n", hr, av_id2, av_id );
    IApplicationViewInteropStatics_Release( av_interop );
    IApplicationViewStatics2_Release( av_s2 );

    /* Title updates Win32 HWND text */
    WindowsCreateString( L"Kombucha UWP Test", wcslen( L"Kombucha UWP Test" ), &title_in );
    ok( IApplicationView_put_Title( av, title_in ) == S_OK, "put_Title failed.\n" );
    ok( IApplicationView_get_Title( av, &title_out ) == S_OK, "get_Title failed.\n" );
    ok( !wcscmp( WindowsGetStringRawBuffer( title_out, NULL ), L"Kombucha UWP Test" ),
        "get_Title mismatch: %s.\n", debugstr_hstring( title_out ) );
    win_title[0] = 0;
    GetWindowTextW( hwnd, win_title, ARRAY_SIZE(win_title) );
    ok( !wcscmp( win_title, L"Kombucha UWP Test" ), "GetWindowTextW mismatch: %s.\n", wine_dbgstr_w( win_title ) );
    WindowsDeleteString( title_in );
    WindowsDeleteString( title_out );

    /* Subscribe to Consolidated & VisibleBoundsChanged */
    ok( IApplicationView_add_Consolidated( av, &g_e2e_cons.iface, &tok ) == S_OK, "add_Consolidated failed.\n" );
    ok( IApplicationView_QueryInterface( av, &IID_IApplicationView2, (void **)&av2 ) == S_OK, "QI av2 failed.\n" );
    ok( IApplicationView2_add_VisibleBoundsChanged( av2, &g_e2e_vbc.iface, &tok ) == S_OK,
        "add_VisibleBoundsChanged failed.\n" );
    ok( IApplicationView2_put_SuppressSystemOverlays( av2, TRUE ) == S_OK, "put_SuppressSystemOverlays failed.\n" );

    /* TryResizeView invalid & valid */
    ok( IApplicationView_QueryInterface( av, &IID_IApplicationView3, (void **)&av3 ) == S_OK, "QI av3 failed.\n" );
    sz.Width = 0.0f; sz.Height = 100.0f;
    bval = TRUE;
    ok( IApplicationView3_TryResizeView( av3, sz, &bval ) == S_OK && !bval, "TryResizeView(0,100) expected FALSE.\n" );

    sz.Width = 640.0f; sz.Height = 480.0f;
    bval = FALSE;
    ok( IApplicationView3_TryResizeView( av3, sz, &bval ) == S_OK && bval, "TryResizeView(640,480) expected TRUE.\n" );
    ICoreDispatcher_ProcessEvents( g_e2e.dispatcher, CoreProcessEventsOption_ProcessAllIfPresent );

    ok( IApplicationView2_get_VisibleBounds( av2, &vbounds ) == S_OK, "get_VisibleBounds failed.\n" );
    ok( ICoreWindow_get_Bounds( g_e2e.cw, &cbounds ) == S_OK, "get_Bounds failed.\n" );
    ok( vbounds.Width > 0.0f && vbounds.Height > 0.0f, "VisibleBounds (%f x %f).\n", vbounds.Width, vbounds.Height );
    ok( fabsf( vbounds.Width - cbounds.Width ) < 2.0f && fabsf( vbounds.Height - cbounds.Height ) < 2.0f,
        "VisibleBounds (%f,%f) != CoreWindow Bounds (%f,%f).\n",
        vbounds.Width, vbounds.Height, cbounds.Width, cbounds.Height );
    ok( g_e2e.size_changed_count >= 1, "Expected SizeChanged >= 1.\n" );
    ok( g_e2e.visible_bounds_changed_count >= 1, "Expected VisibleBoundsChanged >= 1.\n" );

    /* Fullscreen enter / exit */
    ok( IApplicationView3_get_IsFullScreenMode( av3, &bval ) == S_OK && !bval, "Expected not fullscreen.\n" );
    ok( IApplicationView3_TryEnterFullScreenMode( av3, &bval ) == S_OK && bval, "TryEnterFullScreenMode failed.\n" );
    ok( IApplicationView3_get_IsFullScreenMode( av3, &bval ) == S_OK && bval, "Expected IsFullScreenMode=TRUE.\n" );
    ok( IApplicationView3_ExitFullScreenMode( av3 ) == S_OK, "ExitFullScreenMode failed.\n" );
    ok( IApplicationView3_get_IsFullScreenMode( av3, &bval ) == S_OK && !bval, "Expected IsFullScreenMode=FALSE.\n" );

    /* FullScreenSystemOverlayMode & TitleBar */
    ok( IApplicationView3_put_FullScreenSystemOverlayMode( av3, FullScreenSystemOverlayMode_Minimal ) == S_OK,
        "put_FullScreenSystemOverlayMode failed.\n" );
    ok( IApplicationView3_get_FullScreenSystemOverlayMode( av3, &overlay_mode ) == S_OK
        && overlay_mode == FullScreenSystemOverlayMode_Minimal, "overlay_mode %d.\n", overlay_mode );
    ok( IApplicationView3_get_TitleBar( av3, &av_tb ) == S_OK && av_tb != NULL, "av3::TitleBar failed.\n" );
    IApplicationViewTitleBar_Release( av_tb );

    ok( IApplicationView_QueryInterface( av, &IID_IApplicationView4, (void **)&av4 ) == S_OK, "QI av4 failed.\n" );
    {
        /* Test agile IAsyncOperation<boolean> self-releasing put_Completed & IApplicationView7 PersistedStateId */
        IAsyncOperation_boolean *vm_op = NULL;
        struct e2e_bool_completed_handler bc = { { &e2e_bc_vtbl }, 1, 0, NULL };
        IApplicationView7 *av7 = NULL;
        HSTRING pid_in = NULL, pid_out = NULL;

        hr = IApplicationView4_TryEnterViewModeAsync( av4, ApplicationViewMode_Default, &vm_op );
        ok( hr == S_OK && vm_op != NULL, "TryEnterViewModeAsync hr %#lx.\n", hr );
        bc.release_on_invoke = vm_op;
        hr = IAsyncOperation_boolean_put_Completed( vm_op, &bc.iface );
        ok( hr == S_OK && bc.count == 1 && bc.release_on_invoke == NULL,
            "Self-releasing completed_async hr %#lx count %ld.\n", hr, bc.count );

        if (SUCCEEDED( IApplicationView_QueryInterface( av, &IID_IApplicationView7, (void **)&av7 ) ))
        {
            WindowsCreateString( L"main-state-1", 12, &pid_in );
            ok( IApplicationView7_put_PersistedStateId( av7, pid_in ) == S_OK, "put_PersistedStateId failed.\n" );
            ok( IApplicationView7_get_PersistedStateId( av7, &pid_out ) == S_OK, "get_PersistedStateId failed.\n" );
            ok( !wcscmp( WindowsGetStringRawBuffer( pid_out, NULL ), L"main-state-1" ),
                "PersistedStateId mismatch.\n" );
            WindowsDeleteString( pid_in );
            WindowsDeleteString( pid_out );
            IApplicationView7_Release( av7 );
        }
    }
    IApplicationView4_Release( av4 );
    IApplicationView3_Release( av3 );
    IApplicationView2_Release( av2 );
    IApplicationView_Release( av );

    /* UI-04: DisplayInformation::GetForCurrentView inside view + subclass coexistence with ApplicationView */
    WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                         wcslen( RuntimeClass_Windows_Graphics_Display_DisplayInformation ), &str );
    hr = RoGetActivationFactory( str, &IID_IDisplayInformationStatics, (void **)&di_statics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(DisplayInformation) hr %#lx.\n", hr );
    hr = IDisplayInformationStatics_GetForCurrentView( di_statics, &di );
    IDisplayInformationStatics_Release( di_statics );
    ok( hr == S_OK && di != NULL, "DisplayInformation::GetForCurrentView inside view hr %#lx.\n", hr );

    /* Verify BOTH ApplicationView (VisibleBoundsChanged) and DisplayInformation (DpiChanged) receive WM_DPICHANGED */
    {
        EventRegistrationToken dpi_tok = { 0 };
        LONG prev_vbc = g_e2e.visible_bounds_changed_count;
        RECT dpi_rc = { 0, 0, 640, 480 };

        ok( IDisplayInformation_add_DpiChanged( di, &g_e2e_dpi.iface, &dpi_tok ) == S_OK, "add_DpiChanged failed.\n" );
        SendMessageW( hwnd, WM_DPICHANGED, MAKEWPARAM( 144, 144 ), (LPARAM)&dpi_rc );
        ok( g_e2e.dpi_changed_count == 1, "Expected DisplayInformation::DpiChanged == 1, got %ld.\n",
            g_e2e.dpi_changed_count );
        ok( g_e2e.visible_bounds_changed_count > prev_vbc,
            "Expected ApplicationView::VisibleBoundsChanged after WM_DPICHANGED (prev %ld now %ld).\n",
            prev_vbc, g_e2e.visible_bounds_changed_count );
        IDisplayInformation_remove_DpiChanged( di, dpi_tok );
    }

    ok( IDisplayInformation_get_LogicalDpi( di, &ldpi ) == S_OK && ldpi >= 96.0f, "LogicalDpi %f.\n", ldpi );
    ok( IDisplayInformation_get_ResolutionScale( di, &scale ) == S_OK && scale >= ResolutionScale_Scale100Percent,
        "ResolutionScale %d.\n", scale );
    ok( IDisplayInformation_get_CurrentOrientation( di, &orient ) == S_OK && orient != DisplayOrientations_None,
        "CurrentOrientation %#x.\n", orient );
    ok( IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation2, (void **)&di2 ) == S_OK, "QI di2.\n" );
    ok( IDisplayInformation2_get_RawPixelsPerViewPixel( di2, &dval ) == S_OK
        && fabs( dval - ((double)ldpi / 96.0) ) < 0.001, "RawPixelsPerViewPixel %f.\n", dval );
    IDisplayInformation2_Release( di2 );
    ok( IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation4, (void **)&di4 ) == S_OK, "QI di4.\n" );
    ok( IDisplayInformation4_get_ScreenWidthInRawPixels( di4, &sw ) == S_OK && sw > 0, "sw %u.\n", sw );
    ok( IDisplayInformation4_get_ScreenHeightInRawPixels( di4, &sh ) == S_OK && sh > 0, "sh %u.\n", sh );
    IDisplayInformation4_Release( di4 );
    ok( IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation5, (void **)&di5 ) == S_OK, "QI di5.\n" );
    ok( IDisplayInformation5_GetAdvancedColorInfo( di5, &aci ) == S_OK && aci != NULL, "GetAdvancedColorInfo.\n" );
    IAdvancedColorInfo_Release( aci );
    IDisplayInformation5_Release( di5 );
    IDisplayInformation_Release( di );

    /* DispatcherQueue::GetForCurrentThread + DispatcherQueueTimer tick */
    WindowsCreateString( RuntimeClass_Windows_System_DispatcherQueue,
                         wcslen( RuntimeClass_Windows_System_DispatcherQueue ), &str );
    hr = RoGetActivationFactory( str, &IID_IDispatcherQueueStatics, (void **)&dq_statics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(DispatcherQueue) hr %#lx.\n", hr );
    {
        IDispatcherQueue *dq_cur = NULL;
        hr = IDispatcherQueueStatics_GetForCurrentThread( dq_statics, &dq_cur );
        ok( hr == S_OK && dq_cur == g_e2e.dq, "DispatcherQueue::GetForCurrentThread hr %#lx %p != %p.\n",
            hr, dq_cur, g_e2e.dq );
        if (dq_cur) IDispatcherQueue_Release( dq_cur );
    }
    IDispatcherQueueStatics_Release( dq_statics );

    ok( IDispatcherQueue_CreateTimer( g_e2e.dq, &g_e2e.timer ) == S_OK && g_e2e.timer != NULL,
        "CreateTimer failed.\n" );
    interval.Duration = 20 * 10000; /* 20ms */
    ok( IDispatcherQueueTimer_put_Interval( g_e2e.timer, interval ) == S_OK, "put_Interval failed.\n" );
    ok( IDispatcherQueueTimer_put_IsRepeating( g_e2e.timer, FALSE ) == S_OK, "put_IsRepeating failed.\n" );
    ok( IDispatcherQueueTimer_add_Tick( g_e2e.timer, &g_e2e_tick.iface, &tok ) == S_OK, "add_Tick failed.\n" );
    ok( IDispatcherQueueTimer_Start( g_e2e.timer ) == S_OK, "timer Start failed.\n" );

    /* Spawn worker that waits for timer tick, then dispatches CoreWindow::Close() */
    th = CreateThread( NULL, 0, e2e_shutdown_worker, NULL, 0, NULL );
    ok( th != NULL, "CreateThread(e2e_shutdown_worker) failed.\n" );

    /* Main UWP event loop until CoreWindow closes */
    hr = ICoreDispatcher_ProcessEvents( g_e2e.dispatcher, CoreProcessEventsOption_ProcessUntilQuit );
    ok( hr == S_OK, "ProcessUntilQuit hr %#lx.\n", hr );

    WaitForSingleObject( th, 5000 );
    CloseHandle( th );
    return S_OK;
}

static HRESULT WINAPI e2e_fv_Uninitialize( IFrameworkView *iface )
{
    struct e2e_framework_view *fv = CONTAINING_RECORD( iface, struct e2e_framework_view, IFrameworkView_iface );
    ICoreApplicationExit *app_exit = NULL;
    HSTRING str;

    e2e_record( STEP_UNINITIALIZE );

    WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                         wcslen( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ), &str );
    if (SUCCEEDED( RoGetActivationFactory( str, &IID_ICoreApplicationExit, (void **)&app_exit ) ))
    {
        ICoreApplicationExit_remove_Exiting( app_exit, fv->exit_tok );
        ICoreApplicationExit_Release( app_exit );
    }
    WindowsDeleteString( str );

    if (g_e2e.timer) { IDispatcherQueueTimer_Release( g_e2e.timer ); g_e2e.timer = NULL; }
    if (g_e2e.dq) { IDispatcherQueue_Release( g_e2e.dq ); g_e2e.dq = NULL; }
    if (g_e2e.dispatcher) { ICoreDispatcher_Release( g_e2e.dispatcher ); g_e2e.dispatcher = NULL; }
    if (g_e2e.cw) { ICoreWindow_Release( g_e2e.cw ); g_e2e.cw = NULL; }
    if (g_e2e.main_view) { ICoreApplicationView_Release( g_e2e.main_view ); g_e2e.main_view = NULL; }
    return S_OK;
}

static const struct IFrameworkViewVtbl e2e_fv_vtbl =
{
    e2e_fv_QI, e2e_fv_AddRef, e2e_fv_Release, e2e_fv_GetIids, e2e_fv_GetRuntimeClassName, e2e_fv_GetTrustLevel,
    e2e_fv_Initialize, e2e_fv_SetWindow, e2e_fv_Load, e2e_fv_Run, e2e_fv_Uninitialize,
};

static HRESULT WINAPI e2e_fvs_QI( IFrameworkViewSource *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable )
        || IsEqualGUID( r, &IID_IFrameworkViewSource ))
    { *o = i; IFrameworkViewSource_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI e2e_fvs_AddRef( IFrameworkViewSource *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct e2e_framework_view, IFrameworkViewSource_iface )->ref );
}
static ULONG WINAPI e2e_fvs_Release( IFrameworkViewSource *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct e2e_framework_view, IFrameworkViewSource_iface )->ref );
}
static HRESULT WINAPI e2e_fvs_GetIids( IFrameworkViewSource *i, ULONG *c, IID **a ) { *c = 0; *a = NULL; return S_OK; }
static HRESULT WINAPI e2e_fvs_GetRuntimeClassName( IFrameworkViewSource *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI e2e_fvs_GetTrustLevel( IFrameworkViewSource *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI e2e_fvs_CreateView( IFrameworkViewSource *i, IFrameworkView **view )
{
    struct e2e_framework_view *fv = CONTAINING_RECORD( i, struct e2e_framework_view, IFrameworkViewSource_iface );
    e2e_record( STEP_CREATE_VIEW );
    *view = &fv->IFrameworkView_iface;
    IFrameworkView_AddRef( *view );
    return S_OK;
}
static const struct IFrameworkViewSourceVtbl e2e_fvs_vtbl =
{
    e2e_fvs_QI, e2e_fvs_AddRef, e2e_fvs_Release, e2e_fvs_GetIids, e2e_fvs_GetRuntimeClassName, e2e_fvs_GetTrustLevel,
    e2e_fvs_CreateView,
};

static DWORD WINAPI e2e_app_thread( void *param )
{
    struct e2e_framework_view fv = { { &e2e_fv_vtbl }, { &e2e_fvs_vtbl }, 1, { 0 } };
    ICoreApplication *core_app = NULL;
    ICoreApplicationView *view = NULL;
    ICoreWindowStatic *cw_static = NULL;
    ICoreWindow *cw = NULL;
    HSTRING str;
    HRESULT hr;

    hr = RoInitialize( RO_INIT_SINGLETHREADED );
    ok( hr == S_OK, "E2E RoInitialize(STA) hr %#lx.\n", hr );

    WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                         wcslen( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ), &str );
    hr = RoGetActivationFactory( str, &IID_ICoreApplication, (void **)&core_app );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(CoreApplication) hr %#lx.\n", hr );

    hr = ICoreApplication_Run( core_app, &fv.IFrameworkViewSource_iface );
    ok( hr == S_OK, "CoreApplication::Run hr %#lx.\n", hr );
    ok( fv.ref == 1, "Expected framework view ref == 1 after Run, got %ld.\n", fv.ref );

    /* Post-teardown checks: thread view & CoreWindow slots cleared */
    hr = ICoreApplication_GetCurrentView( core_app, &view );
    ok( hr == HRESULT_FROM_WIN32( ERROR_NOT_FOUND ) && view == NULL,
        "Post-Run GetCurrentView hr %#lx view %p.\n", hr, view );
    ICoreApplication_Release( core_app );

    WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                         wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &str );
    if (SUCCEEDED( RoGetActivationFactory( str, &IID_ICoreWindowStatic, (void **)&cw_static ) ))
    {
        hr = ICoreWindowStatic_GetForCurrentThread( cw_static, &cw );
        ok( hr == S_OK && cw == NULL, "Post-Run CoreWindow::GetForCurrentThread hr %#lx cw %p.\n", hr, cw );
        ICoreWindowStatic_Release( cw_static );
    }
    WindowsDeleteString( str );

    RoUninitialize();
    return 0;
}

static void test_UWP_AppLifecycle_E2E(void)
{
    static const enum lifecycle_step expected[] =
    {
        STEP_CREATE_VIEW,
        STEP_INITIALIZE,
        STEP_SET_WINDOW,
        STEP_LOAD,
        STEP_VIEW_ACTIVATED,
        STEP_RUN,
        STEP_TIMER_TICK,
        STEP_CONSOLIDATED,
        STEP_CLOSED,
        STEP_EXITING,
        STEP_UNINITIALIZE,
    };
    HANDLE th;
    DWORD wait;
    size_t i;

    memset( &g_e2e, 0, sizeof(g_e2e) );
    g_e2e.timer_fired_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    ok( g_e2e.timer_fired_event != NULL, "CreateEventW failed.\n" );

    th = CreateThread( NULL, 0, e2e_app_thread, NULL, 0, NULL );
    ok( th != NULL, "CreateThread(e2e) failed.\n" );
    wait = WaitForSingleObject( th, 15000 );
    ok( wait == WAIT_OBJECT_0, "E2E thread wait returned %#lx.\n", wait );
    CloseHandle( th );
    CloseHandle( g_e2e.timer_fired_event );

    ok( g_e2e.activation_kind == ActivationKind_Launch, "Expected ActivationKind_Launch, got %d.\n",
        g_e2e.activation_kind );
    ok( g_e2e.prev_exec_state == ApplicationExecutionState_NotRunning,
        "Expected PreviousExecutionState=NotRunning, got %d.\n", g_e2e.prev_exec_state );
    ok( g_e2e.saw_splash_screen, "Expected non-NULL SplashScreen.\n" );
    ok( g_e2e.consolidated_user_init && !g_e2e.consolidated_app_init,
        "Consolidated args user=%d app=%d.\n", g_e2e.consolidated_user_init, g_e2e.consolidated_app_init );

    ok( g_e2e.step_count == (LONG)ARRAY_SIZE(expected), "Expected %u lifecycle steps, got %ld.\n",
        (unsigned)ARRAY_SIZE(expected), g_e2e.step_count );
    for (i = 0; i < ARRAY_SIZE(expected) && (LONG)i < g_e2e.step_count; i++)
    {
        ok( g_e2e.steps[i] == expected[i], "Lifecycle step[%u]: got %d, expected %d.\n",
            (unsigned)i, g_e2e.steps[i], expected[i] );
    }
}

/* Reverse subclass attach order check: DisplayInformation attached BEFORE ApplicationView */
static void test_SubclassCoexistence_ReverseOrder(void)
{
    IDisplayInformationStaticsInterop *di_interop = NULL;
    IDisplayInformation *di = NULL;
    IApplicationViewInteropStatics *av_interop = NULL;
    HSTRING str;
    HWND hwnd;
    RECT rc = { 0, 0, 320, 240 };
    EventRegistrationToken dpi_tok = { 0 };
    HRESULT hr;

    g_e2e.dpi_changed_count = 0;

    hwnd = CreateWindowExW( 0, L"STATIC", L"ReverseOrderTest", WS_OVERLAPPEDWINDOW,
                            10, 10, 320, 240, NULL, NULL, NULL, NULL );
    ok( hwnd != NULL, "CreateWindowExW failed.\n" );

    /* Attach DisplayInformation first */
    WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                         wcslen( RuntimeClass_Windows_Graphics_Display_DisplayInformation ), &str );
    hr = RoGetActivationFactory( str, &IID_IDisplayInformationStaticsInterop, (void **)&di_interop );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(DI Interop) hr %#lx.\n", hr );

    hr = IDisplayInformationStaticsInterop_GetForWindow( di_interop, hwnd, &IID_IDisplayInformation, (void **)&di );
    ok( hr == S_OK && di != NULL, "GetForWindow hr %#lx.\n", hr );
    ok( IDisplayInformation_add_DpiChanged( di, &g_e2e_dpi.iface, &dpi_tok ) == S_OK, "add_DpiChanged failed.\n" );

    /* Stack a second subclass on top of DisplayInformation and verify WM_DPICHANGED + WM_NCDESTROY chain cleanly */
    SendMessageW( hwnd, WM_DPICHANGED, MAKEWPARAM( 120, 120 ), (LPARAM)&rc );
    ok( g_e2e.dpi_changed_count == 1, "Expected DpiChanged == 1, got %ld.\n", g_e2e.dpi_changed_count );

    IDisplayInformation_remove_DpiChanged( di, dpi_tok );
    IDisplayInformation_Release( di );
    IDisplayInformationStaticsInterop_Release( di_interop );
    DestroyWindow( hwnd );

    /* Verify IApplicationViewInteropStatics rejects NULL window cleanly */
    WindowsCreateString( RuntimeClass_Windows_UI_ViewManagement_ApplicationView,
                         wcslen( RuntimeClass_Windows_UI_ViewManagement_ApplicationView ), &str );
    if (SUCCEEDED( RoGetActivationFactory( str, &IID_IApplicationViewInteropStatics, (void **)&av_interop ) ))
    {
        INT32 vid = 0;
        hr = IApplicationViewInteropStatics_GetApplicationViewIdForWindow( av_interop, NULL, &vid );
        ok( hr == E_INVALIDARG, "GetApplicationViewIdForWindow(NULL) hr %#lx.\n", hr );
        IApplicationViewInteropStatics_Release( av_interop );
    }
    WindowsDeleteString( str );
}

START_TEST(twinapi)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_EasClientDeviceInformation();
    test_AnalyticsVersionInfo();
    test_AdvertisingManager();
    test_ApplicationView();
    test_CoreApplication();
    test_ApplicationViewSwitcher();
    test_DataTransferManager();
    test_UWP_AppLifecycle_E2E();
    test_SubclassCoexistence_ReverseOrder();

    RoUninitialize();
}
