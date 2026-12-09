/*
 * Copyright 2026 Zhiyi Zhang for CodeWeavers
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
#include <math.h>
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "wine/test.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Graphics_Display
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.graphics.display.h"

#define check_interface( obj, iid, supported ) _check_interface( __LINE__, obj, iid, supported )
static void _check_interface( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *iface = obj, *unknown;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unknown );
    ok_(__FILE__, line)( hr == S_OK || (!supported && hr == E_NOINTERFACE), "Got unexpected hr %#lx.\n", hr );
    if (SUCCEEDED( hr ))
        IUnknown_Release( unknown );
}

struct display_event_handler
{
    ITypedEventHandler_DisplayInformation_IInspectable iface;
    LONG ref;
    LONG count;
    IDisplayInformation *last_sender;
};

static inline struct display_event_handler *handler_from_iface(
        ITypedEventHandler_DisplayInformation_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct display_event_handler, iface );
}

static HRESULT WINAPI display_handler_QueryInterface(
        ITypedEventHandler_DisplayInformation_IInspectable *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject )
        || IsEqualGUID( iid, &IID_ITypedEventHandler_DisplayInformation_IInspectable ))
    {
        *out = iface;
        ITypedEventHandler_DisplayInformation_IInspectable_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI display_handler_AddRef(
        ITypedEventHandler_DisplayInformation_IInspectable *iface )
{
    return InterlockedIncrement( &handler_from_iface( iface )->ref );
}

static ULONG WINAPI display_handler_Release(
        ITypedEventHandler_DisplayInformation_IInspectable *iface )
{
    return InterlockedDecrement( &handler_from_iface( iface )->ref );
}

static HRESULT WINAPI display_handler_Invoke(
        ITypedEventHandler_DisplayInformation_IInspectable *iface,
        IDisplayInformation *sender, IInspectable *args )
{
    struct display_event_handler *impl = handler_from_iface( iface );
    impl->last_sender = sender;
    InterlockedIncrement( &impl->count );
    return S_OK;
}

static const struct ITypedEventHandler_DisplayInformation_IInspectableVtbl display_handler_vtbl =
{
    display_handler_QueryInterface,
    display_handler_AddRef,
    display_handler_Release,
    display_handler_Invoke,
};

struct stream_completed_handler
{
    IAsyncOperationCompletedHandler_IRandomAccessStream iface;
    LONG ref;
    LONG count;
    AsyncStatus status;
    IAsyncOperation_IRandomAccessStream *release_on_invoke;
};

static inline struct stream_completed_handler *stream_handler_from_iface(
        IAsyncOperationCompletedHandler_IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct stream_completed_handler, iface );
}

static HRESULT WINAPI stream_handler_QueryInterface(
        IAsyncOperationCompletedHandler_IRandomAccessStream *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject )
        || IsEqualGUID( iid, &IID_IAsyncOperationCompletedHandler_IRandomAccessStream ))
    {
        *out = iface;
        IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI stream_handler_AddRef(
        IAsyncOperationCompletedHandler_IRandomAccessStream *iface )
{
    return InterlockedIncrement( &stream_handler_from_iface( iface )->ref );
}

static ULONG WINAPI stream_handler_Release(
        IAsyncOperationCompletedHandler_IRandomAccessStream *iface )
{
    return InterlockedDecrement( &stream_handler_from_iface( iface )->ref );
}

static HRESULT WINAPI stream_handler_Invoke(
        IAsyncOperationCompletedHandler_IRandomAccessStream *iface,
        IAsyncOperation_IRandomAccessStream *info, AsyncStatus status )
{
    struct stream_completed_handler *impl = stream_handler_from_iface( iface );
    impl->status = status;
    InterlockedIncrement( &impl->count );
    if (impl->release_on_invoke)
    {
        IAsyncOperation_IRandomAccessStream *op = impl->release_on_invoke;
        impl->release_on_invoke = NULL;
        IAsyncOperation_IRandomAccessStream_Release( op );
    }
    return S_OK;
}

static const struct IAsyncOperationCompletedHandler_IRandomAccessStreamVtbl stream_handler_vtbl =
{
    stream_handler_QueryInterface,
    stream_handler_AddRef,
    stream_handler_Release,
    stream_handler_Invoke,
};

static void test_DisplayInformationStatics(void)
{
    IActivationFactory *factory;
    IDisplayInformationStatics *statics;
    IDisplayInformation *di;
    DisplayOrientations prefs;
    EventRegistrationToken tok;
    TrustLevel trust;
    HSTRING str = NULL;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                              wcslen( RuntimeClass_Windows_Graphics_Display_DisplayInformation ), &str );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n",
                  wine_dbgstr_w(RuntimeClass_Windows_Graphics_Display_DisplayInformation) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_IDisplayInformationStatics, TRUE );
    check_interface( factory, &IID_IDisplayInformationStaticsInterop, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );

    trust = PartialTrust;
    hr = IActivationFactory_GetTrustLevel( factory, &trust );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    ok( trust == BaseTrust, "Got unexpected trust %d.\n", trust );

    hr = IActivationFactory_QueryInterface( factory, &IID_IDisplayInformationStatics, (void **)&statics );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );

    /* UI-01: Non-view thread GetForCurrentView error semantics */
    hr = IDisplayInformationStatics_GetForCurrentView( statics, NULL );
    ok( hr == E_POINTER, "Got unexpected hr %#lx.\n", hr );

    di = (IDisplayInformation *)0xdeadbeef;
    hr = IDisplayInformationStatics_GetForCurrentView( statics, &di );
    ok( hr == HRESULT_FROM_WIN32( ERROR_NOT_FOUND ), "Got unexpected hr %#lx.\n", hr );
    ok( di == NULL, "Expected NULL display info, got %p.\n", di );

    /* AutoRotationPreferences */
    prefs = DisplayOrientations_Landscape;
    hr = IDisplayInformationStatics_get_AutoRotationPreferences( statics, &prefs );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    ok( prefs == DisplayOrientations_None, "Got unexpected prefs %#x.\n", prefs );

    hr = IDisplayInformationStatics_put_AutoRotationPreferences( statics,
            DisplayOrientations_Landscape | DisplayOrientations_Portrait );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    hr = IDisplayInformationStatics_get_AutoRotationPreferences( statics, &prefs );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    ok( prefs == (DisplayOrientations_Landscape | DisplayOrientations_Portrait),
        "Got unexpected prefs %#x.\n", prefs );
    hr = IDisplayInformationStatics_put_AutoRotationPreferences( statics, DisplayOrientations_None );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );

    /* DisplayContentsInvalidated validation */
    hr = IDisplayInformationStatics_add_DisplayContentsInvalidated( statics, NULL, &tok );
    ok( hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr );
    hr = IDisplayInformationStatics_add_DisplayContentsInvalidated( statics, NULL, NULL );
    ok( hr == E_POINTER, "Got unexpected hr %#lx.\n", hr );

    IDisplayInformationStatics_Release( statics );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "Got unexpected refcount %ld.\n", ref );
}

static void check_display_info_metrics( IDisplayInformation *di )
{
    IDisplayInformation2 *di2 = NULL;
    IDisplayInformation3 *di3 = NULL;
    IDisplayInformation4 *di4 = NULL;
    IDisplayInformation5 *di5 = NULL;
    IAdvancedColorInfo *aci = NULL;
    IReference_DOUBLE *diag = NULL;
    IAsyncOperation_IRandomAccessStream *color_op = NULL;
    IAsyncInfo *async_info = NULL;
    IRandomAccessStream *stream = (IRandomAccessStream *)0xdeadbeef;
    struct stream_completed_handler completed = { { &stream_handler_vtbl }, 1, 0, Started };
    FLOAT logical_dpi = 0.0f, raw_x = -1.0f, raw_y = -1.0f, fval = 0.0f;
    DOUBLE raw_per_view = 0.0;
    ResolutionScale scale = ResolutionScale_Invalid;
    DisplayOrientations cur_orient = DisplayOrientations_None, nat_orient = DisplayOrientations_None;
    UINT32 screen_w = 0, screen_h = 0;
    boolean stereo = TRUE, bval = TRUE;
    AdvancedColorKind kind = AdvancedColorKind_HighDynamicRange;
    Point pt;
    AsyncStatus status = Started;
    HRESULT async_err = E_FAIL;
    HSTRING class_name = NULL;
    TrustLevel trust = PartialTrust;
    HRESULT hr;

    check_interface( di, &IID_IUnknown, TRUE );
    check_interface( di, &IID_IInspectable, TRUE );
    check_interface( di, &IID_IAgileObject, TRUE );
    check_interface( di, &IID_IDisplayInformation, TRUE );
    check_interface( di, &IID_IDisplayInformation2, TRUE );
    check_interface( di, &IID_IDisplayInformation3, TRUE );
    check_interface( di, &IID_IDisplayInformation4, TRUE );
    check_interface( di, &IID_IDisplayInformation5, TRUE );

    hr = IDisplayInformation_GetTrustLevel( di, &trust );
    ok( hr == S_OK && trust == BaseTrust, "GetTrustLevel hr %#lx trust %d.\n", hr, trust );
    hr = IDisplayInformation_GetRuntimeClassName( di, &class_name );
    ok( hr == S_OK, "GetRuntimeClassName hr %#lx.\n", hr );
    ok( !wcscmp( WindowsGetStringRawBuffer( class_name, NULL ),
                 RuntimeClass_Windows_Graphics_Display_DisplayInformation ),
        "Unexpected class name %s.\n", debugstr_hstring( class_name ) );
    WindowsDeleteString( class_name );

    hr = IDisplayInformation_get_LogicalDpi( di, &logical_dpi );
    ok( hr == S_OK, "get_LogicalDpi hr %#lx.\n", hr );
    ok( logical_dpi >= 96.0f, "Expected LogicalDpi >= 96.0, got %f.\n", logical_dpi );

    hr = IDisplayInformation_get_ResolutionScale( di, &scale );
    ok( hr == S_OK, "get_ResolutionScale hr %#lx.\n", hr );
    ok( scale >= ResolutionScale_Scale100Percent, "Expected scale >= 100, got %d.\n", scale );

    hr = IDisplayInformation_get_CurrentOrientation( di, &cur_orient );
    ok( hr == S_OK, "get_CurrentOrientation hr %#lx.\n", hr );
    ok( cur_orient != DisplayOrientations_None, "Expected non-None CurrentOrientation.\n" );

    hr = IDisplayInformation_get_NativeOrientation( di, &nat_orient );
    ok( hr == S_OK, "get_NativeOrientation hr %#lx.\n", hr );
    ok( nat_orient != DisplayOrientations_None, "Expected non-None NativeOrientation.\n" );

    hr = IDisplayInformation_get_RawDpiX( di, &raw_x );
    ok( hr == S_OK && raw_x >= 0.0f, "get_RawDpiX hr %#lx val %f.\n", hr, raw_x );
    hr = IDisplayInformation_get_RawDpiY( di, &raw_y );
    ok( hr == S_OK && raw_y >= 0.0f, "get_RawDpiY hr %#lx val %f.\n", hr, raw_y );

    hr = IDisplayInformation_get_StereoEnabled( di, &stereo );
    ok( hr == S_OK && !stereo, "get_StereoEnabled hr %#lx stereo %d.\n", hr, stereo );

    /* IDisplayInformation2 */
    hr = IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation2, (void **)&di2 );
    ok( hr == S_OK, "QI IDisplayInformation2 hr %#lx.\n", hr );
    hr = IDisplayInformation2_get_RawPixelsPerViewPixel( di2, &raw_per_view );
    ok( hr == S_OK, "get_RawPixelsPerViewPixel hr %#lx.\n", hr );
    ok( fabs( raw_per_view - ((double)logical_dpi / 96.0) ) < 0.001,
        "RawPixelsPerViewPixel %f != LogicalDpi/96 (%f).\n", raw_per_view, logical_dpi / 96.0 );
    IDisplayInformation2_Release( di2 );

    /* IDisplayInformation3 */
    hr = IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation3, (void **)&di3 );
    ok( hr == S_OK, "QI IDisplayInformation3 hr %#lx.\n", hr );
    hr = IDisplayInformation3_get_DiagonalSizeInInches( di3, &diag );
    ok( hr == S_OK, "get_DiagonalSizeInInches hr %#lx.\n", hr );
    if (diag)
    {
        DOUBLE inches = 0.0;
        hr = IReference_DOUBLE_get_Value( diag, &inches );
        ok( hr == S_OK && inches > 0.0, "DiagonalSizeInInches hr %#lx val %f.\n", hr, inches );
        IReference_DOUBLE_Release( diag );
    }
    IDisplayInformation3_Release( di3 );

    /* IDisplayInformation4 */
    hr = IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation4, (void **)&di4 );
    ok( hr == S_OK, "QI IDisplayInformation4 hr %#lx.\n", hr );
    hr = IDisplayInformation4_get_ScreenWidthInRawPixels( di4, &screen_w );
    ok( hr == S_OK && screen_w > 0, "ScreenWidthInRawPixels hr %#lx w %u.\n", hr, screen_w );
    hr = IDisplayInformation4_get_ScreenHeightInRawPixels( di4, &screen_h );
    ok( hr == S_OK && screen_h > 0, "ScreenHeightInRawPixels hr %#lx h %u.\n", hr, screen_h );
    IDisplayInformation4_Release( di4 );

    /* GetColorProfileAsync */
    hr = IDisplayInformation_GetColorProfileAsync( di, &color_op );
    ok( hr == S_OK && color_op != NULL, "GetColorProfileAsync hr %#lx op %p.\n", hr, color_op );
    hr = IAsyncOperation_IRandomAccessStream_QueryInterface( color_op, &IID_IAsyncInfo, (void **)&async_info );
    ok( hr == S_OK, "QI IAsyncInfo hr %#lx.\n", hr );
    hr = IAsyncInfo_get_Status( async_info, &status );
    ok( hr == S_OK && status == Completed, "Status hr %#lx status %d.\n", hr, status );
    hr = IAsyncInfo_get_ErrorCode( async_info, &async_err );
    ok( hr == S_OK && async_err == S_OK, "ErrorCode hr %#lx err %#lx.\n", hr, async_err );
    hr = IAsyncOperation_IRandomAccessStream_put_Completed( color_op, &completed.iface );
    ok( hr == S_OK && completed.count == 1 && completed.status == Completed,
        "put_Completed hr %#lx count %ld status %d.\n", hr, completed.count, completed.status );
    hr = IAsyncOperation_IRandomAccessStream_GetResults( color_op, &stream );
    ok( hr == S_OK && stream == NULL, "GetResults hr %#lx stream %p.\n", hr, stream );
    IAsyncInfo_Release( async_info );
    IAsyncOperation_IRandomAccessStream_Release( color_op );

    /* Self-releasing Completed handler drops last ref inside Invoke (must not UAF) */
    {
        struct stream_completed_handler self_rel = { { &stream_handler_vtbl }, 1, 0, Started, NULL };
        IAsyncOperation_IRandomAccessStream *op2 = NULL;

        hr = IDisplayInformation_GetColorProfileAsync( di, &op2 );
        ok( hr == S_OK && op2 != NULL, "GetColorProfileAsync(2) hr %#lx.\n", hr );
        self_rel.release_on_invoke = op2;
        hr = IAsyncOperation_IRandomAccessStream_put_Completed( op2, &self_rel.iface );
        ok( hr == S_OK && self_rel.count == 1 && self_rel.release_on_invoke == NULL,
            "Self-releasing put_Completed hr %#lx count %ld.\n", hr, self_rel.count );
    }

    /* IDisplayInformation5 + AdvancedColorInfo */
    hr = IDisplayInformation_QueryInterface( di, &IID_IDisplayInformation5, (void **)&di5 );
    ok( hr == S_OK, "QI IDisplayInformation5 hr %#lx.\n", hr );
    hr = IDisplayInformation5_GetAdvancedColorInfo( di5, &aci );
    ok( hr == S_OK && aci != NULL, "GetAdvancedColorInfo hr %#lx aci %p.\n", hr, aci );
    hr = IAdvancedColorInfo_get_CurrentAdvancedColorKind( aci, &kind );
    ok( hr == S_OK && kind == AdvancedColorKind_StandardDynamicRange,
        "CurrentAdvancedColorKind hr %#lx kind %d.\n", hr, kind );
    hr = IAdvancedColorInfo_get_RedPrimary( aci, &pt );
    ok( hr == S_OK && fabsf( pt.X - 0.64f ) < 0.001f && fabsf( pt.Y - 0.33f ) < 0.001f,
        "RedPrimary hr %#lx (%f,%f).\n", hr, pt.X, pt.Y );
    hr = IAdvancedColorInfo_get_GreenPrimary( aci, &pt );
    ok( hr == S_OK && fabsf( pt.X - 0.30f ) < 0.001f && fabsf( pt.Y - 0.60f ) < 0.001f,
        "GreenPrimary hr %#lx (%f,%f).\n", hr, pt.X, pt.Y );
    hr = IAdvancedColorInfo_get_BluePrimary( aci, &pt );
    ok( hr == S_OK && fabsf( pt.X - 0.15f ) < 0.001f && fabsf( pt.Y - 0.06f ) < 0.001f,
        "BluePrimary hr %#lx (%f,%f).\n", hr, pt.X, pt.Y );
    hr = IAdvancedColorInfo_get_WhitePoint( aci, &pt );
    ok( hr == S_OK && fabsf( pt.X - 0.3127f ) < 0.001f && fabsf( pt.Y - 0.3290f ) < 0.001f,
        "WhitePoint hr %#lx (%f,%f).\n", hr, pt.X, pt.Y );
    hr = IAdvancedColorInfo_get_SdrWhiteLevelInNits( aci, &fval );
    ok( hr == S_OK && fabsf( fval - 80.0f ) < 0.01f, "SdrWhiteLevel hr %#lx val %f.\n", hr, fval );
    hr = IAdvancedColorInfo_get_MaxLuminanceInNits( aci, &fval );
    ok( hr == S_OK && fval > 0.0f, "MaxLuminance hr %#lx val %f.\n", hr, fval );
    hr = IAdvancedColorInfo_get_MinLuminanceInNits( aci, &fval );
    ok( hr == S_OK && fval >= 0.0f, "MinLuminance hr %#lx val %f.\n", hr, fval );
    hr = IAdvancedColorInfo_IsHdrMetadataFormatCurrentlySupported( aci, HdrMetadataFormat_Hdr10, &bval );
    ok( hr == S_OK && !bval, "IsHdrMetadataFormatCurrentlySupported hr %#lx bval %d.\n", hr, bval );
    hr = IAdvancedColorInfo_IsAdvancedColorKindAvailable( aci, AdvancedColorKind_StandardDynamicRange, &bval );
    ok( hr == S_OK && bval, "IsAdvancedColorKindAvailable(SDR) hr %#lx bval %d.\n", hr, bval );
    hr = IAdvancedColorInfo_IsAdvancedColorKindAvailable( aci, AdvancedColorKind_HighDynamicRange, &bval );
    ok( hr == S_OK && !bval, "IsAdvancedColorKindAvailable(HDR) hr %#lx bval %d.\n", hr, bval );
    IAdvancedColorInfo_Release( aci );
    IDisplayInformation5_Release( di5 );
}

static void test_DisplayInformationInterop(void)
{
    IDisplayInformationStaticsInterop *interop = NULL;
    IDisplayInformation *di = NULL, *di2 = NULL;
    struct display_event_handler dpi_handler = { { &display_handler_vtbl }, 1, 0, NULL };
    EventRegistrationToken dpi_tok = { 0 };
    POINT pt = { 0, 0 };
    HMONITOR hmon;
    HWND hwnd;
    RECT rc = { 0, 0, 300, 200 };
    HSTRING str = NULL;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                              wcslen( RuntimeClass_Windows_Graphics_Display_DisplayInformation ), &str );
    ok( hr == S_OK, "WindowsCreateString hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IDisplayInformationStaticsInterop, (void **)&interop );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(Interop) hr %#lx.\n", hr );

    /* Argument validation */
    hr = IDisplayInformationStaticsInterop_GetForWindow( interop, NULL, &IID_IDisplayInformation, (void **)&di );
    ok( hr == E_INVALIDARG && di == NULL, "GetForWindow(NULL) hr %#lx.\n", hr );
    hr = IDisplayInformationStaticsInterop_GetForWindow( interop, (HWND)(INT_PTR)0x1234,
                                                         &IID_IDisplayInformation, (void **)&di );
    ok( hr == E_INVALIDARG && di == NULL, "GetForWindow(invalid) hr %#lx.\n", hr );
    hr = IDisplayInformationStaticsInterop_GetForMonitor( interop, NULL, &IID_IDisplayInformation, (void **)&di );
    ok( hr == E_INVALIDARG && di == NULL, "GetForMonitor(NULL) hr %#lx.\n", hr );

    /* GetForWindow with real HWND */
    hwnd = CreateWindowExW( 0, L"STATIC", L"DisplayInfoTest", WS_OVERLAPPEDWINDOW,
                            10, 10, 320, 240, NULL, NULL, NULL, NULL );
    ok( hwnd != NULL, "CreateWindowExW failed, err %lu.\n", GetLastError() );

    hr = IDisplayInformationStaticsInterop_GetForWindow( interop, hwnd, &IID_IDisplayInformation, NULL );
    ok( hr == E_POINTER, "GetForWindow(NULL out) hr %#lx.\n", hr );

    hr = IDisplayInformationStaticsInterop_GetForWindow( interop, hwnd, &IID_IDisplayInformation, (void **)&di );
    ok( hr == S_OK && di != NULL, "GetForWindow hr %#lx di %p.\n", hr, di );

    /* Cached per-HWND singleton */
    hr = IDisplayInformationStaticsInterop_GetForWindow( interop, hwnd, &IID_IDisplayInformation, (void **)&di2 );
    ok( hr == S_OK && di2 == di, "Expected cached singleton %p, got %p (hr %#lx).\n", di, di2, hr );
    IDisplayInformation_Release( di2 );

    check_display_info_metrics( di );

    /* Verify DpiChanged event fires on WM_DPICHANGED */
    hr = IDisplayInformation_add_DpiChanged( di, &dpi_handler.iface, &dpi_tok );
    ok( hr == S_OK && dpi_tok.value != 0, "add_DpiChanged hr %#lx.\n", hr );
    SendMessageW( hwnd, WM_DPICHANGED, MAKEWPARAM( 144, 144 ), (LPARAM)&rc );
    ok( dpi_handler.count == 1 && dpi_handler.last_sender == di,
        "Expected DpiChanged count=1 sender=%p, got %ld %p.\n", di, dpi_handler.count, dpi_handler.last_sender );
    hr = IDisplayInformation_remove_DpiChanged( di, dpi_tok );
    ok( hr == S_OK, "remove_DpiChanged hr %#lx.\n", hr );
    SendMessageW( hwnd, WM_DPICHANGED, MAKEWPARAM( 96, 96 ), (LPARAM)&rc );
    ok( dpi_handler.count == 1, "Expected count unchanged after remove, got %ld.\n", dpi_handler.count );

    IDisplayInformation_Release( di );
    DestroyWindow( hwnd );

    /* GetForMonitor */
    hmon = MonitorFromPoint( pt, MONITOR_DEFAULTTOPRIMARY );
    ok( hmon != NULL, "MonitorFromPoint failed.\n" );
    hr = IDisplayInformationStaticsInterop_GetForMonitor( interop, hmon, &IID_IDisplayInformation, NULL );
    ok( hr == E_POINTER, "GetForMonitor(NULL out) hr %#lx.\n", hr );

    hr = IDisplayInformationStaticsInterop_GetForMonitor( interop, hmon, &IID_IDisplayInformation, (void **)&di );
    ok( hr == S_OK && di != NULL, "GetForMonitor hr %#lx di %p.\n", hr, di );
    check_display_info_metrics( di );
    ref = IDisplayInformation_Release( di );
    ok( ref == 0, "Expected monitor di ref 0, got %ld.\n", ref );

    IDisplayInformationStaticsInterop_Release( interop );
}

START_TEST(graphics)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_DisplayInformationStatics();
    test_DisplayInformationInterop();

    RoUninitialize();
}
