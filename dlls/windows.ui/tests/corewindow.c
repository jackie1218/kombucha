/*
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "wine/test.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_ViewManagement
#define WIDL_using_Windows_ApplicationModel_Core
/* Included before initguid.h since uisettings.c already defines these GUIDs. */
#include "windows.foundation.h"
#include "windows.system.h"
#include "windows.ui.h"
#include "windows.ui.input.h"
#include "windows.ui.core.h"
#include "windows.ui.viewmanagement.h"

#include "initguid.h"
#include "corewindow.h"
#include "windows.applicationmodel.core.h"

struct test_window_id
{
    UINT64 Value;
};

typedef HRESULT (WINAPI *pGetWindowIdFromWindow)( HWND hwnd, struct test_window_id *window_id );
typedef HRESULT (WINAPI *pGetWindowFromWindowId)( struct test_window_id window_id, HWND *hwnd );

#define check_interface( obj, iid, exp ) check_interface_( __LINE__, obj, iid, exp )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *unk, *iface = obj;
    HRESULT hr, expected_hr;

    expected_hr = supported ? S_OK : E_NOINTERFACE;
    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == expected_hr, "Got hr %#lx, expected %#lx.\n", hr, expected_hr );
    if (SUCCEEDED( hr ))
        IUnknown_Release( unk );
}

static void test_CoreWindow(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_UI_Core_CoreWindow;
    ICoreWindowStatic *core_window_static;
    IActivationFactory *factory;
    ICoreWindow *core_window;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    WindowsDeleteString( str );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_ICoreWindowStatic, TRUE );

    /* Test ICoreWindowStatic */
    hr = IActivationFactory_QueryInterface( factory, &IID_ICoreWindowStatic, (void **)&core_window_static );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );

    /* Crash on Windows */
    if (0)
    {
    hr = ICoreWindowStatic_GetForCurrentThread( core_window_static, 0 );
    ok( hr == E_INVALIDARG, "Got unexpected hr %#lx.\n", hr );
    }

    /* Non-view thread returns S_OK + NULL */
    core_window = (ICoreWindow *)0xdeadbeef;
    hr = ICoreWindowStatic_GetForCurrentThread( core_window_static, &core_window );
    ok( hr == S_OK, "Got unexpected hr %#lx.\n", hr );
    ok( core_window == NULL, "Got unexpected core_window.\n" );

    ICoreWindowStatic_Release( core_window_static );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "Got unexpected ref %ld.\n", ref );
}

static void test_WindowId_Exports(void)
{
    HMODULE mod;
    pGetWindowIdFromWindow p_id_from_hwnd;
    pGetWindowFromWindowId p_hwnd_from_id;
    struct test_window_id wid;
    HWND hwnd, out_hwnd;
    HRESULT hr;

    mod = LoadLibraryW( L"windows.ui.dll" );
    ok( mod != NULL, "LoadLibraryW(windows.ui.dll) failed, err %lu.\n", GetLastError() );
    if (!mod) return;

    p_id_from_hwnd = (pGetWindowIdFromWindow)GetProcAddress( mod, "GetWindowIdFromWindow" );
    p_hwnd_from_id = (pGetWindowFromWindowId)GetProcAddress( mod, "GetWindowFromWindowId" );
    ok( p_id_from_hwnd != NULL, "GetWindowIdFromWindow not exported.\n" );
    ok( p_hwnd_from_id != NULL, "GetWindowFromWindowId not exported.\n" );

    if (p_id_from_hwnd && p_hwnd_from_id)
    {
        hwnd = CreateWindowExW( 0, L"STATIC", L"WindowIdTest", WS_OVERLAPPEDWINDOW,
                                0, 0, 100, 100, NULL, NULL, NULL, NULL );
        ok( hwnd != NULL, "CreateWindowExW failed.\n" );

        hr = p_id_from_hwnd( hwnd, NULL );
        ok( hr == E_POINTER, "Got hr %#lx.\n", hr );

        wid.Value = 0;
        hr = p_id_from_hwnd( hwnd, &wid );
        ok( hr == S_OK, "Got hr %#lx.\n", hr );
        ok( wid.Value != 0, "Expected non-zero WindowId.\n" );

        hr = p_hwnd_from_id( wid, NULL );
        ok( hr == E_POINTER, "Got hr %#lx.\n", hr );

        out_hwnd = NULL;
        hr = p_hwnd_from_id( wid, &out_hwnd );
        ok( hr == S_OK && out_hwnd == hwnd, "Got hr %#lx, hwnd %p (expected %p).\n", hr, out_hwnd, hwnd );

        /* NULL HWND round-trip */
        wid.Value = 0xdeadbeef;
        hr = p_id_from_hwnd( NULL, &wid );
        ok( hr == S_OK && wid.Value == 0, "NULL HWND wid hr %#lx val %I64x.\n", hr, wid.Value );
        out_hwnd = (HWND)(INT_PTR)1;
        hr = p_hwnd_from_id( wid, &out_hwnd );
        ok( hr == S_OK && out_hwnd == NULL, "Zero wid hwnd hr %#lx hwnd %p.\n", hr, out_hwnd );

        DestroyWindow( hwnd );
    }

    FreeLibrary( mod );
}

static void test_CoreCursor(void)
{
    ICoreCursorFactory *factory = NULL;
    ICoreCursor *cursor = NULL;
    CoreCursorType type = CoreCursorType_Arrow;
    UINT32 id = 999;
    TrustLevel trust = PartialTrust;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreCursor,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreCursor ), &str );
    ok( hr == S_OK, "WindowsCreateString hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_ICoreCursorFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(CoreCursor) hr %#lx.\n", hr );
    if (FAILED( hr )) return;

    hr = ICoreCursorFactory_GetTrustLevel( factory, &trust );
    ok( hr == S_OK && trust == BaseTrust, "GetTrustLevel hr %#lx trust %d.\n", hr, trust );

    hr = ICoreCursorFactory_CreateCursor( factory, CoreCursorType_Hand, 0, NULL );
    ok( hr == E_POINTER, "CreateCursor(NULL) hr %#lx.\n", hr );

    hr = ICoreCursorFactory_CreateCursor( factory, CoreCursorType_Hand, 7, &cursor );
    ok( hr == S_OK && cursor != NULL, "CreateCursor hr %#lx.\n", hr );
    hr = ICoreCursor_get_Type( cursor, &type );
    ok( hr == S_OK && type == CoreCursorType_Hand, "get_Type hr %#lx type %d.\n", hr, type );
    hr = ICoreCursor_get_Id( cursor, &id );
    ok( hr == S_OK && id == 7, "get_Id hr %#lx id %u.\n", hr, id );

    ref = ICoreCursor_Release( cursor );
    ok( ref == 0, "Got ref %ld.\n", ref );

    ICoreCursorFactory_Release( factory );
}

/* ============================================================================
 * UI-02 & UI-03: CoreWindow + ICoreWindowInterop + CoreDispatcher inside View
 * ============================================================================ */

struct ui_test_state
{
    ICoreWindow *cw;
    ICoreDispatcher *dispatcher;

    LONG activated_count;
    CoreWindowActivationState last_activation_state;
    LONG visibility_count;
    boolean last_visible;
    LONG size_changed_count;
    Size last_size;
    LONG key_down_count;
    VirtualKey last_key_down;
    CorePhysicalKeyStatus last_key_down_status;
    LONG key_up_count;
    VirtualKey last_key_up;
    CorePhysicalKeyStatus last_key_up_status;
    LONG char_count;
    BOOL saw_char_z;
    LONG accel_count;
    BOOL saw_accel_keydown_a;
    BOOL saw_accel_keyup_a;
    BOOL saw_accel_char_z;
    LONG pointer_entered_count;
    LONG pointer_moved_count;
    BOOL saw_expected_move;
    FLOAT expected_move_x;
    FLOAT expected_move_y;
    LONG pointer_pressed_count;
    boolean pressed_in_contact;
    boolean pressed_left;
    UINT32 pressed_id;
    LONG pointer_released_count;
    boolean released_in_contact;
    LONG pointer_wheel_count;
    LONG pointer_capture_lost_count;
    INT32 last_wheel_delta;
    boolean last_wheel_horiz;
    LONG input_enabled_count;
    boolean last_input_enabled;
    LONG closed_count;
    ICoreWindow *release_cw_in_closed;
    ICoreDispatcher *release_disp_in_cb;
    LONG self_release_cb_ran;

    /* Dispatcher priority ordering log */
    char order_log[32];
    LONG order_len;
    LONG wake_ran;
};

static struct ui_test_state g_ui;

static void log_order_char( char c )
{
    LONG idx = InterlockedIncrement( &g_ui.order_len ) - 1;
    if (idx >= 0 && idx < (LONG)(sizeof(g_ui.order_log) - 1))
    {
        g_ui.order_log[idx] = c;
        g_ui.order_log[idx + 1] = 0;
    }
}

/* Generic minimal COM handler implementations */
struct cw_activated_handler { ITypedEventHandler_CoreWindow_WindowActivatedEventArgs iface; LONG ref; };
static HRESULT WINAPI h_act_QI( ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_WindowActivatedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_act_AddRef( ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *i ) { return 2; }
static ULONG WINAPI h_act_Release( ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *i ) { return 1; }
static HRESULT WINAPI h_act_Invoke( ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *i,
        ICoreWindow *sender, IWindowActivatedEventArgs *args )
{
    IWindowActivatedEventArgs_get_WindowActivationState( args, &g_ui.last_activation_state );
    InterlockedIncrement( &g_ui.activated_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_WindowActivatedEventArgsVtbl h_act_vtbl =
{ h_act_QI, h_act_AddRef, h_act_Release, h_act_Invoke };

struct cw_vis_handler { ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs iface; LONG ref; };
static HRESULT WINAPI h_vis_QI( ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_vis_AddRef( ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *i ) { return 2; }
static ULONG WINAPI h_vis_Release( ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *i ) { return 1; }
static HRESULT WINAPI h_vis_Invoke( ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *i,
        ICoreWindow *sender, IVisibilityChangedEventArgs *args )
{
    IVisibilityChangedEventArgs_get_Visible( args, &g_ui.last_visible );
    InterlockedIncrement( &g_ui.visibility_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_VisibilityChangedEventArgsVtbl h_vis_vtbl =
{ h_vis_QI, h_vis_AddRef, h_vis_Release, h_vis_Invoke };

struct cw_size_handler { ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs iface; LONG ref; };
static HRESULT WINAPI h_size_QI( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_size_AddRef( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i ) { return 2; }
static ULONG WINAPI h_size_Release( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i ) { return 1; }
static HRESULT WINAPI h_size_Invoke( ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *i,
        ICoreWindow *sender, IWindowSizeChangedEventArgs *args )
{
    IWindowSizeChangedEventArgs_get_Size( args, &g_ui.last_size );
    InterlockedIncrement( &g_ui.size_changed_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgsVtbl h_size_vtbl =
{ h_size_QI, h_size_AddRef, h_size_Release, h_size_Invoke };

struct cw_key_handler { ITypedEventHandler_CoreWindow_KeyEventArgs iface; BOOL is_up; };
static HRESULT WINAPI h_key_QI( ITypedEventHandler_CoreWindow_KeyEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_KeyEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_key_AddRef( ITypedEventHandler_CoreWindow_KeyEventArgs *i ) { return 2; }
static ULONG WINAPI h_key_Release( ITypedEventHandler_CoreWindow_KeyEventArgs *i ) { return 1; }
static HRESULT WINAPI h_key_Invoke( ITypedEventHandler_CoreWindow_KeyEventArgs *i,
        ICoreWindow *sender, IKeyEventArgs *args )
{
    struct cw_key_handler *h = CONTAINING_RECORD( i, struct cw_key_handler, iface );
    if (h->is_up)
    {
        IKeyEventArgs_get_VirtualKey( args, &g_ui.last_key_up );
        IKeyEventArgs_get_KeyStatus( args, &g_ui.last_key_up_status );
        InterlockedIncrement( &g_ui.key_up_count );
    }
    else
    {
        IKeyEventArgs_get_VirtualKey( args, &g_ui.last_key_down );
        IKeyEventArgs_get_KeyStatus( args, &g_ui.last_key_down_status );
        InterlockedIncrement( &g_ui.key_down_count );
    }
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_KeyEventArgsVtbl h_key_vtbl =
{ h_key_QI, h_key_AddRef, h_key_Release, h_key_Invoke };

struct cw_char_handler { ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs iface; };
static HRESULT WINAPI h_char_QI( ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_char_AddRef( ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *i ) { return 2; }
static ULONG WINAPI h_char_Release( ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *i ) { return 1; }
static HRESULT WINAPI h_char_Invoke( ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *i,
        ICoreWindow *sender, ICharacterReceivedEventArgs *args )
{
    UINT32 ch = 0;
    ICharacterReceivedEventArgs_get_KeyCode( args, &ch );
    if (ch == 'z') g_ui.saw_char_z = TRUE;
    InterlockedIncrement( &g_ui.char_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_CharacterReceivedEventArgsVtbl h_char_vtbl =
{ h_char_QI, h_char_AddRef, h_char_Release, h_char_Invoke };

struct cd_accel_handler { ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs iface; };
static HRESULT WINAPI h_accel_QI( ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_accel_AddRef( ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *i ) { return 2; }
static ULONG WINAPI h_accel_Release( ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *i ) { return 1; }
static HRESULT WINAPI h_accel_Invoke( ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *i,
        ICoreDispatcher *sender, IAcceleratorKeyEventArgs *args )
{
    CoreAcceleratorKeyEventType etype = CoreAcceleratorKeyEventType_KeyDown;
    VirtualKey vk = VirtualKey_None;
    IAcceleratorKeyEventArgs_get_EventType( args, &etype );
    IAcceleratorKeyEventArgs_get_VirtualKey( args, &vk );
    if (etype == CoreAcceleratorKeyEventType_KeyDown && vk == VirtualKey_A)
        g_ui.saw_accel_keydown_a = TRUE;
    else if (etype == CoreAcceleratorKeyEventType_KeyUp && vk == VirtualKey_A)
        g_ui.saw_accel_keyup_a = TRUE;
    else if (etype == CoreAcceleratorKeyEventType_Character && vk == (VirtualKey)'z')
        g_ui.saw_accel_char_z = TRUE;
    InterlockedIncrement( &g_ui.accel_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgsVtbl h_accel_vtbl =
{ h_accel_QI, h_accel_AddRef, h_accel_Release, h_accel_Invoke };

enum ptr_kind { PTR_ENTER, PTR_MOVE, PTR_PRESS, PTR_RELEASE, PTR_WHEEL, PTR_CAPTURE_LOST };
struct cw_ptr_handler { ITypedEventHandler_CoreWindow_PointerEventArgs iface; enum ptr_kind kind; };
static HRESULT WINAPI h_ptr_QI( ITypedEventHandler_CoreWindow_PointerEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_ptr_AddRef( ITypedEventHandler_CoreWindow_PointerEventArgs *i ) { return 2; }
static ULONG WINAPI h_ptr_Release( ITypedEventHandler_CoreWindow_PointerEventArgs *i ) { return 1; }
static HRESULT WINAPI h_ptr_Invoke( ITypedEventHandler_CoreWindow_PointerEventArgs *i,
        ICoreWindow *sender, IPointerEventArgs *args )
{
    struct cw_ptr_handler *h = CONTAINING_RECORD( i, struct cw_ptr_handler, iface );
    IPointerPoint *pt = NULL;
    IPointerPointProperties *props = NULL;

    if (SUCCEEDED( IPointerEventArgs_get_CurrentPoint( args, &pt ) ) && pt)
    {
        IPointerPoint_get_Properties( pt, &props );
        switch (h->kind)
        {
        case PTR_ENTER:
            InterlockedIncrement( &g_ui.pointer_entered_count );
            break;
        case PTR_MOVE:
        {
            Point pos = { 0 };
            IPointerPoint_get_Position( pt, &pos );
            if (fabsf( pos.X - g_ui.expected_move_x ) < 0.5f
                && fabsf( pos.Y - g_ui.expected_move_y ) < 0.5f)
                g_ui.saw_expected_move = TRUE;
            InterlockedIncrement( &g_ui.pointer_moved_count );
            break;
        }
        case PTR_PRESS:
        {
            IVector_PointerPoint *pts = NULL;
            UINT32 npts = 0;
            IPointerPoint_get_IsInContact( pt, &g_ui.pressed_in_contact );
            IPointerPoint_get_pointer_id( pt, &g_ui.pressed_id );
            if (props) IPointerPointProperties_get_IsLeftButtonPressed( props, &g_ui.pressed_left );
            if (SUCCEEDED( IPointerEventArgs_GetIntermediatePoints( args, &pts ) ) && pts)
            {
                IVector_PointerPoint_get_Size( pts, &npts );
                ok( npts == 1, "GetIntermediatePoints size=%u\n", npts );
                IVector_PointerPoint_Release( pts );
            }
            else
            {
                ok( 0, "GetIntermediatePoints failed\n" );
            }
            InterlockedIncrement( &g_ui.pointer_pressed_count );
            break;
        }
        case PTR_RELEASE:
            IPointerPoint_get_IsInContact( pt, &g_ui.released_in_contact );
            InterlockedIncrement( &g_ui.pointer_released_count );
            break;
        case PTR_WHEEL:
            if (props)
            {
                IPointerPointProperties_get_MouseWheelDelta( props, &g_ui.last_wheel_delta );
                IPointerPointProperties_get_IsHorizontalMouseWheel( props, &g_ui.last_wheel_horiz );
            }
            InterlockedIncrement( &g_ui.pointer_wheel_count );
            break;
        case PTR_CAPTURE_LOST:
            InterlockedIncrement( &g_ui.pointer_capture_lost_count );
            break;
        }
        if (props) IPointerPointProperties_Release( props );
        IPointerPoint_Release( pt );
    }
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_PointerEventArgsVtbl h_ptr_vtbl =
{ h_ptr_QI, h_ptr_AddRef, h_ptr_Release, h_ptr_Invoke };

struct cw_ie_handler { ITypedEventHandler_CoreWindow_InputEnabledEventArgs iface; };
static HRESULT WINAPI h_ie_QI( ITypedEventHandler_CoreWindow_InputEnabledEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_InputEnabledEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_ie_AddRef( ITypedEventHandler_CoreWindow_InputEnabledEventArgs *i ) { return 2; }
static ULONG WINAPI h_ie_Release( ITypedEventHandler_CoreWindow_InputEnabledEventArgs *i ) { return 1; }
static HRESULT WINAPI h_ie_Invoke( ITypedEventHandler_CoreWindow_InputEnabledEventArgs *i,
        ICoreWindow *sender, IInputEnabledEventArgs *args )
{
    IInputEnabledEventArgs_get_InputEnabled( args, &g_ui.last_input_enabled );
    InterlockedIncrement( &g_ui.input_enabled_count );
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_InputEnabledEventArgsVtbl h_ie_vtbl =
{ h_ie_QI, h_ie_AddRef, h_ie_Release, h_ie_Invoke };

struct cw_closed_handler { ITypedEventHandler_CoreWindow_CoreWindowEventArgs iface; };
static HRESULT WINAPI h_closed_QI( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_ITypedEventHandler_CoreWindow_CoreWindowEventArgs ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI h_closed_AddRef( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i ) { return 2; }
static ULONG WINAPI h_closed_Release( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i ) { return 1; }
static HRESULT WINAPI h_closed_Invoke( ITypedEventHandler_CoreWindow_CoreWindowEventArgs *i,
        ICoreWindow *sender, ICoreWindowEventArgs *args )
{
    InterlockedIncrement( &g_ui.closed_count );
    if (g_ui.release_cw_in_closed)
    {
        ICoreWindow *cw = g_ui.release_cw_in_closed;
        g_ui.release_cw_in_closed = NULL;
        ICoreWindow_Release( cw );
    }
    return S_OK;
}
static const struct ITypedEventHandler_CoreWindow_CoreWindowEventArgsVtbl h_closed_vtbl =
{ h_closed_QI, h_closed_AddRef, h_closed_Release, h_closed_Invoke };

/* DispatchedHandler & IdleDispatchedHandler */
struct test_dispatched_handler
{
    IDispatchedHandler iface;
    LONG ref;
    char tag;
    HRESULT result_hr;
    BOOL set_wake;
    BOOL release_disp;
};
static HRESULT WINAPI dh_QI( IDispatchedHandler *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_IDispatchedHandler ))
    { *o = i; IDispatchedHandler_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dh_AddRef( IDispatchedHandler *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct test_dispatched_handler, iface )->ref );
}
static ULONG WINAPI dh_Release( IDispatchedHandler *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct test_dispatched_handler, iface )->ref );
}
static HRESULT WINAPI dh_Invoke( IDispatchedHandler *i )
{
    struct test_dispatched_handler *h = CONTAINING_RECORD( i, struct test_dispatched_handler, iface );
    if (h->tag) log_order_char( h->tag );
    if (h->set_wake) InterlockedIncrement( &g_ui.wake_ran );
    if (h->release_disp && g_ui.release_disp_in_cb)
    {
        ICoreDispatcher *d = g_ui.release_disp_in_cb;
        g_ui.release_disp_in_cb = NULL;
        ICoreDispatcher_Release( d );
        InterlockedIncrement( &g_ui.self_release_cb_ran );
    }
    return h->result_hr;
}
static const struct IDispatchedHandlerVtbl dh_vtbl = { dh_QI, dh_AddRef, dh_Release, dh_Invoke };

struct test_idle_handler
{
    IIdleDispatchedHandler iface;
    LONG ref;
    char tag;
    boolean saw_idle;
};
static HRESULT WINAPI idh_QI( IIdleDispatchedHandler *i, REFIID r, void **o )
{
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject )
        || IsEqualGUID( r, &IID_IIdleDispatchedHandler ))
    { *o = i; IIdleDispatchedHandler_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI idh_AddRef( IIdleDispatchedHandler *i )
{
    return InterlockedIncrement( &CONTAINING_RECORD( i, struct test_idle_handler, iface )->ref );
}
static ULONG WINAPI idh_Release( IIdleDispatchedHandler *i )
{
    return InterlockedDecrement( &CONTAINING_RECORD( i, struct test_idle_handler, iface )->ref );
}
static HRESULT WINAPI idh_Invoke( IIdleDispatchedHandler *i, IIdleDispatchedHandlerArgs *args )
{
    struct test_idle_handler *h = CONTAINING_RECORD( i, struct test_idle_handler, iface );
    IIdleDispatchedHandlerArgs_get_IsDispatcherIdle( args, &h->saw_idle );
    log_order_char( h->tag );
    return S_OK;
}
static const struct IIdleDispatchedHandlerVtbl idh_vtbl = { idh_QI, idh_AddRef, idh_Release, idh_Invoke };

struct worker_enqueue_ctx
{
    ICoreDispatcher *dispatcher;
    IAsyncAction *op_low;
    IAsyncAction *op_norm;
    IAsyncAction *op_high1;
    IAsyncAction *op_high2;
    IAsyncAction *op_fail;
    IAsyncAction *op_idle;
    IAsyncOperation_boolean *op_try;
    struct test_dispatched_handler h_low;
    struct test_dispatched_handler h_norm;
    struct test_dispatched_handler h_high1;
    struct test_dispatched_handler h_high2;
    struct test_dispatched_handler h_fail;
    struct test_dispatched_handler h_try;
    struct test_idle_handler h_idle;
};

static DWORD WINAPI worker_enqueue_proc( void *param )
{
    struct worker_enqueue_ctx *ctx = param;
    ICoreDispatcher2 *disp2 = NULL;
    boolean has_access = TRUE;
    HRESULT hr;

    hr = ICoreDispatcher_get_HasThreadAccess( ctx->dispatcher, &has_access );
    ok( hr == S_OK && !has_access, "Worker HasThreadAccess hr %#lx val %d.\n", hr, has_access );

    hr = ICoreDispatcher_ProcessEvents( ctx->dispatcher, CoreProcessEventsOption_ProcessAllIfPresent );
    ok( hr == RPC_E_WRONG_THREAD, "Worker ProcessEvents expected RPC_E_WRONG_THREAD, got %#lx.\n", hr );

    hr = ICoreDispatcher_RunAsync( ctx->dispatcher, CoreDispatcherPriority_Low, &ctx->h_low.iface, &ctx->op_low );
    ok( hr == S_OK && ctx->op_low != NULL, "RunAsync(Low) hr %#lx.\n", hr );
    hr = ICoreDispatcher_RunAsync( ctx->dispatcher, CoreDispatcherPriority_Normal, &ctx->h_norm.iface, &ctx->op_norm );
    ok( hr == S_OK && ctx->op_norm != NULL, "RunAsync(Normal) hr %#lx.\n", hr );
    hr = ICoreDispatcher_RunAsync( ctx->dispatcher, CoreDispatcherPriority_High, &ctx->h_high1.iface, &ctx->op_high1 );
    ok( hr == S_OK && ctx->op_high1 != NULL, "RunAsync(High1) hr %#lx.\n", hr );
    hr = ICoreDispatcher_RunAsync( ctx->dispatcher, CoreDispatcherPriority_High, &ctx->h_high2.iface, &ctx->op_high2 );
    ok( hr == S_OK && ctx->op_high2 != NULL, "RunAsync(High2) hr %#lx.\n", hr );
    hr = ICoreDispatcher_RunAsync( ctx->dispatcher, CoreDispatcherPriority_Normal, &ctx->h_fail.iface, &ctx->op_fail );
    ok( hr == S_OK && ctx->op_fail != NULL, "RunAsync(Fail) hr %#lx.\n", hr );
    hr = ICoreDispatcher_RunIdleAsync( ctx->dispatcher, &ctx->h_idle.iface, &ctx->op_idle );
    ok( hr == S_OK && ctx->op_idle != NULL, "RunIdleAsync hr %#lx.\n", hr );

    hr = ICoreDispatcher_QueryInterface( ctx->dispatcher, &IID_ICoreDispatcher2, (void **)&disp2 );
    ok( hr == S_OK, "QI ICoreDispatcher2 hr %#lx.\n", hr );
    hr = ICoreDispatcher2_TryRunAsync( disp2, CoreDispatcherPriority_Normal, &ctx->h_try.iface, &ctx->op_try );
    ok( hr == S_OK && ctx->op_try != NULL, "TryRunAsync hr %#lx.\n", hr );
    ICoreDispatcher2_Release( disp2 );
    return 0;
}

static DWORD WINAPI worker_wake_proc( void *param )
{
    struct test_dispatched_handler *h = param;
    IAsyncAction *op = NULL;
    Sleep( 30 );
    ICoreDispatcher_RunAsync( g_ui.dispatcher, CoreDispatcherPriority_Normal, &h->iface, &op );
    if (op) IAsyncAction_Release( op );
    return 0;
}

static DWORD WINAPI worker_stop_proc( void *param )
{
    ICoreDispatcherWithTaskPriority *prio = param;
    Sleep( 25 );
    ICoreDispatcherWithTaskPriority_StopProcessEvents( prio );
    return 0;
}

/* IFrameworkView + IFrameworkViewSource for running inside CoreApplication::Run */
struct ui_framework_view
{
    IFrameworkView IFrameworkView_iface;
    IFrameworkViewSource IFrameworkViewSource_iface;
    LONG ref;
};

static HRESULT WINAPI fv_QI( IFrameworkView *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IFrameworkView ))
    {
        *out = iface;
        IFrameworkView_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI fv_AddRef( IFrameworkView *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct ui_framework_view, IFrameworkView_iface )->ref );
}
static ULONG WINAPI fv_Release( IFrameworkView *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct ui_framework_view, IFrameworkView_iface )->ref );
}
static HRESULT WINAPI fv_GetIids( IFrameworkView *iface, ULONG *c, IID **i ) { *c = 0; *i = NULL; return S_OK; }
static HRESULT WINAPI fv_GetRuntimeClassName( IFrameworkView *iface, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI fv_GetTrustLevel( IFrameworkView *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fv_Initialize( IFrameworkView *iface, ICoreApplicationView *view ) { return S_OK; }
static HRESULT WINAPI fv_SetWindow( IFrameworkView *iface, ICoreWindow *window )
{
    g_ui.cw = window;
    ICoreWindow_AddRef( window );
    return S_OK;
}
static HRESULT WINAPI fv_Load( IFrameworkView *iface, HSTRING entry ) { return S_OK; }
static HRESULT WINAPI fv_Uninitialize( IFrameworkView *iface )
{
    if (g_ui.cw) { ICoreWindow_Release( g_ui.cw ); g_ui.cw = NULL; }
    if (g_ui.dispatcher) { ICoreDispatcher_Release( g_ui.dispatcher ); g_ui.dispatcher = NULL; }
    return S_OK;
}

static HRESULT WINAPI fv_Run( IFrameworkView *iface )
{
    ICoreWindowStatic *cw_static = NULL;
    ICoreWindow *cw_cur = NULL;
    ICoreWindow5 *cw5 = NULL;
    ICoreWindowInterop *interop = NULL;
    ICoreDispatcher *disp = NULL;
    ICoreDispatcherWithTaskPriority *disp_prio = NULL;
    ICoreAcceleratorKeys *accel = NULL;
    IPropertySet *custom_props = NULL;
    IDispatcherQueue *dq = NULL;
    ICoreCursorFactory *cursor_factory = NULL;
    ICoreCursor *cursor = NULL, *cursor_got = NULL;
    static struct cw_activated_handler h_act = { { &h_act_vtbl }, 1 };
    static struct cw_vis_handler h_vis = { { &h_vis_vtbl }, 1 };
    static struct cw_size_handler h_size = { { &h_size_vtbl }, 1 };
    static struct cw_key_handler h_kdown = { { &h_key_vtbl }, FALSE };
    static struct cw_key_handler h_kup = { { &h_key_vtbl }, TRUE };
    static struct cw_char_handler h_char = { { &h_char_vtbl } };
    static struct cd_accel_handler h_accel = { { &h_accel_vtbl } };
    static struct cw_ptr_handler h_penter = { { &h_ptr_vtbl }, PTR_ENTER };
    static struct cw_ptr_handler h_pmove = { { &h_ptr_vtbl }, PTR_MOVE };
    static struct cw_ptr_handler h_ppress = { { &h_ptr_vtbl }, PTR_PRESS };
    static struct cw_ptr_handler h_prel = { { &h_ptr_vtbl }, PTR_RELEASE };
    static struct cw_ptr_handler h_pwheel = { { &h_ptr_vtbl }, PTR_WHEEL };
    static struct cw_ptr_handler h_pcaplost = { { &h_ptr_vtbl }, PTR_CAPTURE_LOST };
    static struct cw_ie_handler h_ie = { { &h_ie_vtbl } };
    static struct cw_closed_handler h_closed = { { &h_closed_vtbl } };
    EventRegistrationToken tok_act, tok_vis, tok_size, tok_kdown, tok_kup, tok_char, tok_accel;
    EventRegistrationToken tok_penter, tok_pmove, tok_ppress, tok_prel, tok_pwheel, tok_pcaplost, tok_ie, tok_closed;
    HWND hwnd = NULL;
    UINT dpi;
    boolean vis = TRUE, has_access = FALSE, should_yield = FALSE, try_res = FALSE;
    Rect bounds = { 0 };
    CoreWindowActivationMode act_mode = CoreWindowActivationMode_None;
    struct worker_enqueue_ctx wctx;
    struct test_dispatched_handler wake_h = { { &dh_vtbl }, 1, 0, S_OK, TRUE };
    HANDLE th;
    IAsyncInfo *ainfo = NULL;
    AsyncStatus status;
    HRESULT err_code, hr;
    HSTRING str;

    /* UI-02: CoreWindow::GetForCurrentThread & interfaces */
    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &str );
    ok( hr == S_OK, "WindowsCreateString hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_ICoreWindowStatic, (void **)&cw_static );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(CoreWindow) hr %#lx.\n", hr );

    hr = ICoreWindowStatic_GetForCurrentThread( cw_static, &cw_cur );
    ok( hr == S_OK && cw_cur == g_ui.cw, "GetForCurrentThread hr %#lx cw %p expected %p.\n", hr, cw_cur, g_ui.cw );
    ICoreWindowStatic_Release( cw_static );

    check_interface( cw_cur, &IID_ICoreWindow, TRUE );
    check_interface( cw_cur, &IID_ICoreWindow2, TRUE );
    check_interface( cw_cur, &IID_ICoreWindow3, TRUE );
    check_interface( cw_cur, &IID_ICoreWindow4, TRUE );
    check_interface( cw_cur, &IID_ICoreWindow5, TRUE );
    check_interface( cw_cur, &IID_ICoreWindowWithContext, TRUE );
    check_interface( cw_cur, &IID_ICorePointerRedirector, TRUE );
    check_interface( cw_cur, &IID_ICoreWindowInterop, TRUE );
    check_interface( cw_cur, &IID_IAgileObject, FALSE );
    {
        static const GUID iid_ref_tracker = { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };
        ICoreWindowWithContext *cw_ctx = NULL;
        IUIContext *uictx1 = NULL, *uictx2 = NULL;

        check_interface( cw_cur, &iid_ref_tracker, FALSE );
        hr = ICoreWindow_QueryInterface( cw_cur, &IID_ICoreWindowWithContext, (void **)&cw_ctx );
        ok( hr == S_OK && cw_ctx != NULL, "QI ICoreWindowWithContext hr %#lx.\n", hr );
        if (cw_ctx)
        {
            hr = ICoreWindowWithContext_get_UIContext( cw_ctx, &uictx1 );
            ok( hr == S_OK && uictx1 != NULL, "get_UIContext 1 hr %#lx.\n", hr );
            hr = ICoreWindowWithContext_get_UIContext( cw_ctx, &uictx2 );
            ok( hr == S_OK && uictx2 == uictx1, "get_UIContext 2 hr %#lx.\n", hr );
            if (uictx2) IUIContext_Release( uictx2 );
            if (uictx1) IUIContext_Release( uictx1 );
            ICoreWindowWithContext_Release( cw_ctx );
        }
    }

    hr = ICoreWindow_QueryInterface( cw_cur, &IID_ICoreWindowInterop, (void **)&interop );
    ok( hr == S_OK, "QI ICoreWindowInterop hr %#lx.\n", hr );
    hr = ICoreWindowInterop_get_WindowHandle( interop, &hwnd );
    ok( hr == S_OK && hwnd != NULL && IsWindow( hwnd ), "get_WindowHandle hr %#lx hwnd %p.\n", hr, hwnd );
    ICoreWindowInterop_Release( interop );

    dpi = GetDpiForWindow( hwnd );
    if (!dpi) dpi = 96;

    hr = ICoreWindow_get_Dispatcher( cw_cur, &disp );
    ok( hr == S_OK && disp != NULL, "get_Dispatcher hr %#lx.\n", hr );
    g_ui.dispatcher = disp;
    ICoreDispatcher_AddRef( disp );

    check_interface( disp, &IID_ICoreDispatcher, TRUE );
    check_interface( disp, &IID_ICoreDispatcher2, TRUE );
    check_interface( disp, &IID_ICoreDispatcherWithTaskPriority, TRUE );
    check_interface( disp, &IID_ICoreAcceleratorKeys, TRUE );
    check_interface( disp, &IID_IAgileObject, TRUE );

    /* Initially hidden before Activate() */
    hr = ICoreWindow_get_Visible( cw_cur, &vis );
    ok( hr == S_OK && !vis, "Expected Visible=FALSE before Activate, got %d (hr %#lx).\n", vis, hr );

    /* Subscribe to events */
    ok( ICoreWindow_add_Activated( cw_cur, &h_act.iface, &tok_act ) == S_OK, "add_Activated failed.\n" );
    ok( ICoreWindow_add_VisibilityChanged( cw_cur, &h_vis.iface, &tok_vis ) == S_OK, "add_VisibilityChanged failed.\n" );
    ok( ICoreWindow_add_SizeChanged( cw_cur, &h_size.iface, &tok_size ) == S_OK, "add_SizeChanged failed.\n" );
    ok( ICoreWindow_add_KeyDown( cw_cur, &h_kdown.iface, &tok_kdown ) == S_OK, "add_KeyDown failed.\n" );
    ok( ICoreWindow_add_KeyUp( cw_cur, &h_kup.iface, &tok_kup ) == S_OK, "add_KeyUp failed.\n" );
    ok( ICoreWindow_add_CharacterReceived( cw_cur, &h_char.iface, &tok_char ) == S_OK, "add_CharacterReceived failed.\n" );
    ok( ICoreWindow_add_PointerEntered( cw_cur, &h_penter.iface, &tok_penter ) == S_OK, "add_PointerEntered failed.\n" );
    ok( ICoreWindow_add_PointerMoved( cw_cur, &h_pmove.iface, &tok_pmove ) == S_OK, "add_PointerMoved failed.\n" );
    ok( ICoreWindow_add_PointerPressed( cw_cur, &h_ppress.iface, &tok_ppress ) == S_OK, "add_PointerPressed failed.\n" );
    ok( ICoreWindow_add_PointerReleased( cw_cur, &h_prel.iface, &tok_prel ) == S_OK, "add_PointerReleased failed.\n" );
    ok( ICoreWindow_add_PointerWheelChanged( cw_cur, &h_pwheel.iface, &tok_pwheel ) == S_OK, "add_PointerWheelChanged failed.\n" );
    ok( ICoreWindow_add_PointerCaptureLost( cw_cur, &h_pcaplost.iface, &tok_pcaplost ) == S_OK, "add_PointerCaptureLost failed.\n" );
    ok( ICoreWindow_add_InputEnabled( cw_cur, &h_ie.iface, &tok_ie ) == S_OK, "add_InputEnabled failed.\n" );
    ok( ICoreWindow_add_Closed( cw_cur, &h_closed.iface, &tok_closed ) == S_OK, "add_Closed failed.\n" );

    hr = ICoreDispatcher_QueryInterface( disp, &IID_ICoreAcceleratorKeys, (void **)&accel );
    ok( hr == S_OK, "QI ICoreAcceleratorKeys hr %#lx.\n", hr );
    ok( ICoreAcceleratorKeys_add_AcceleratorKeyActivated( accel, &h_accel.iface, &tok_accel ) == S_OK,
        "add_AcceleratorKeyActivated failed.\n" );

    /* Activate() */
    hr = ICoreWindow_Activate( cw_cur );
    ok( hr == S_OK, "Activate hr %#lx.\n", hr );
    hr = ICoreWindow_get_Visible( cw_cur, &vis );
    ok( hr == S_OK && vis, "Expected Visible=TRUE after Activate, got %d.\n", vis );
    ok( g_ui.activated_count >= 1, "Expected Activated event after Activate.\n" );
    ok( g_ui.visibility_count >= 1 && g_ui.last_visible, "Expected VisibilityChanged(TRUE).\n" );

    hr = ICoreWindow_QueryInterface( cw_cur, &IID_ICoreWindow5, (void **)&cw5 );
    ok( hr == S_OK, "QI ICoreWindow5 hr %#lx.\n", hr );
    hr = ICoreWindow5_get_ActivationMode( cw5, &act_mode );
    ok( hr == S_OK && act_mode == CoreWindowActivationMode_ActivatedInForeground,
        "ActivationMode hr %#lx mode %d.\n", hr, act_mode );
    hr = ICoreWindow5_get_DispatcherQueue( cw5, &dq );
    ok( hr == S_OK && dq != NULL, "ICoreWindow5::get_DispatcherQueue hr %#lx dq %p.\n", hr, dq );
    if (dq) IDispatcherQueue_Release( dq );
    ICoreWindow5_Release( cw5 );

    hr = ICoreWindow_get_Bounds( cw_cur, &bounds );
    ok( hr == S_OK && bounds.Width > 0.0f && bounds.Height > 0.0f,
        "Bounds hr %#lx (%f x %f).\n", hr, bounds.Width, bounds.Height );

    hr = ICoreWindow_get_CustomProperties( cw_cur, &custom_props );
    ok( hr == S_OK && custom_props != NULL, "CustomProperties hr %#lx.\n", hr );
    if (custom_props) IPropertySet_Release( custom_props );

    /* PointerCursor round-trip */
    WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreCursor,
                         wcslen( RuntimeClass_Windows_UI_Core_CoreCursor ), &str );
    if (SUCCEEDED( RoGetActivationFactory( str, &IID_ICoreCursorFactory, (void **)&cursor_factory ) ))
    {
        if (SUCCEEDED( ICoreCursorFactory_CreateCursor( cursor_factory, CoreCursorType_IBeam, 0, &cursor ) ))
        {
            ok( ICoreWindow_put_PointerCursor( cw_cur, cursor ) == S_OK, "put_PointerCursor failed.\n" );
            ok( ICoreWindow_get_PointerCursor( cw_cur, &cursor_got ) == S_OK && cursor_got == cursor,
                "get_PointerCursor mismatch.\n" );
            if (cursor_got) ICoreCursor_Release( cursor_got );
            ICoreCursor_Release( cursor );
        }
        ICoreCursorFactory_Release( cursor_factory );
    }
    WindowsDeleteString( str );

    /* InputEnabled toggle */
    ok( ICoreWindow_put_IsInputEnabled( cw_cur, FALSE ) == S_OK, "put_IsInputEnabled(FALSE) failed.\n" );
    ok( g_ui.input_enabled_count == 1 && !g_ui.last_input_enabled, "InputEnabled(FALSE) did not fire.\n" );
    ok( ICoreWindow_put_IsInputEnabled( cw_cur, TRUE ) == S_OK, "put_IsInputEnabled(TRUE) failed.\n" );
    ok( g_ui.input_enabled_count == 2 && g_ui.last_input_enabled, "InputEnabled(TRUE) did not fire.\n" );

    /* Win32 input & size translation (drain any initial X11 activation/pointer msgs first) */
    ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessAllIfPresent );
    g_ui.expected_move_x = 48.0f * 96.0f / (FLOAT)dpi;
    g_ui.expected_move_y = 96.0f * 96.0f / (FLOAT)dpi;

    PostMessageW( hwnd, WM_KEYDOWN, 'A', (1) | (0x1E << 16) );
    PostMessageW( hwnd, WM_CHAR, 'z', (1) | (0x2C << 16) );
    PostMessageW( hwnd, WM_KEYUP, 'A', (1) | (0x1E << 16) | (1u << 30) | (1u << 31) );
    PostMessageW( hwnd, WM_MOUSEMOVE, 0, MAKELPARAM( 48, 96 ) );
    PostMessageW( hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 48, 96 ) );
    PostMessageW( hwnd, WM_LBUTTONUP, 0, MAKELPARAM( 48, 96 ) );
    PostMessageW( hwnd, WM_MOUSEWHEEL, MAKEWPARAM( 0, WHEEL_DELTA ), MAKELPARAM( 48, 96 ) );
    hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessAllIfPresent );
    ok( hr == S_OK, "ProcessAllIfPresent hr %#lx.\n", hr );

    SendMessageW( hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM( 480, 360 ) );

    ok( g_ui.key_down_count == 1 && g_ui.last_key_down == VirtualKey_A
        && g_ui.last_key_down_status.RepeatCount == 1
        && g_ui.last_key_down_status.ScanCode == 0x1E
        && !g_ui.last_key_down_status.IsKeyReleased,
        "KeyDown mismatch: cnt=%ld vk=%d rep=%u scan=%u rel=%d.\n",
        g_ui.key_down_count, g_ui.last_key_down, g_ui.last_key_down_status.RepeatCount,
        g_ui.last_key_down_status.ScanCode, g_ui.last_key_down_status.IsKeyReleased );
    ok( g_ui.char_count >= 1 && g_ui.saw_char_z,
        "CharacterReceived mismatch: cnt=%ld saw_z=%d.\n", g_ui.char_count, g_ui.saw_char_z );
    ok( g_ui.key_up_count == 1 && g_ui.last_key_up == VirtualKey_A
        && g_ui.last_key_up_status.WasKeyDown && g_ui.last_key_up_status.IsKeyReleased,
        "KeyUp mismatch: cnt=%ld vk=%d was=%d rel=%d.\n",
        g_ui.key_up_count, g_ui.last_key_up, g_ui.last_key_up_status.WasKeyDown,
        g_ui.last_key_up_status.IsKeyReleased );
    ok( g_ui.accel_count >= 3 && g_ui.saw_accel_keydown_a && g_ui.saw_accel_keyup_a && g_ui.saw_accel_char_z,
        "AcceleratorKeyActivated mismatch: cnt=%ld dn=%d up=%d ch=%d.\n",
        g_ui.accel_count, g_ui.saw_accel_keydown_a, g_ui.saw_accel_keyup_a, g_ui.saw_accel_char_z );
    ok( g_ui.pointer_entered_count >= 1, "Expected PointerEntered>=1, got %ld.\n", g_ui.pointer_entered_count );
    ok( g_ui.pointer_moved_count >= 1 && g_ui.saw_expected_move,
        "PointerMoved mismatch: cnt=%ld saw_expected=%d.\n",
        g_ui.pointer_moved_count, g_ui.saw_expected_move );
    ok( g_ui.pointer_pressed_count == 1 && g_ui.pressed_in_contact && g_ui.pressed_left && g_ui.pressed_id == 1,
        "PointerPressed mismatch: cnt=%ld contact=%d left=%d id=%u.\n",
        g_ui.pointer_pressed_count, g_ui.pressed_in_contact, g_ui.pressed_left, g_ui.pressed_id );
    ok( g_ui.pointer_released_count == 1 && !g_ui.released_in_contact,
        "PointerReleased mismatch: cnt=%ld contact=%d.\n",
        g_ui.pointer_released_count, g_ui.released_in_contact );
    ok( g_ui.pointer_wheel_count == 1 && g_ui.last_wheel_delta == WHEEL_DELTA && !g_ui.last_wheel_horiz,
        "PointerWheel mismatch: cnt=%ld delta=%d horiz=%d.\n",
        g_ui.pointer_wheel_count, g_ui.last_wheel_delta, g_ui.last_wheel_horiz );
    ok( g_ui.size_changed_count >= 1
        && fabsf( g_ui.last_size.Width - (480.0f * 96.0f / dpi) ) < 0.5f
        && fabsf( g_ui.last_size.Height - (360.0f * 96.0f / dpi) ) < 0.5f,
        "SizeChanged mismatch: cnt=%ld (%f x %f).\n",
        g_ui.size_changed_count, g_ui.last_size.Width, g_ui.last_size.Height );

    /* PointerCaptureLost must NOT fire for Win32 SetCapture/ReleaseCapture or WM_CAPTURECHANGED
     * unless CoreWindow::SetPointerCapture() was explicitly acquired and lost externally. */
    SetCapture( hwnd );
    ReleaseCapture();
    SendMessageW( hwnd, WM_CAPTURECHANGED, 0, 0 );
    ok( g_ui.pointer_capture_lost_count == 0,
        "Spurious PointerCaptureLost without SetPointerCapture: cnt=%ld.\n", g_ui.pointer_capture_lost_count );

    ok( ICoreWindow_SetPointerCapture( cw_cur ) == S_OK, "SetPointerCapture failed.\n" );
    ok( ICoreWindow_ReleasePointerCapture( cw_cur ) == S_OK, "ReleasePointerCapture failed.\n" );
    ok( g_ui.pointer_capture_lost_count == 0,
        "ReleasePointerCapture should not fire PointerCaptureLost: cnt=%ld.\n", g_ui.pointer_capture_lost_count );

    ok( ICoreWindow_SetPointerCapture( cw_cur ) == S_OK, "SetPointerCapture(2) failed.\n" );
    SendMessageW( hwnd, WM_CAPTURECHANGED, 0, 0 );
    ok( g_ui.pointer_capture_lost_count == 1,
        "Expected PointerCaptureLost=1 on external capture loss, got %ld.\n", g_ui.pointer_capture_lost_count );
    SendMessageW( hwnd, WM_CAPTURECHANGED, 0, 0 );
    ok( g_ui.pointer_capture_lost_count == 1,
        "Duplicate WM_CAPTURECHANGED should not refire PointerCaptureLost, got %ld.\n", g_ui.pointer_capture_lost_count );

    /* Minimize -> Restore visibility round-trip */
    SendMessageW( hwnd, WM_SIZE, SIZE_MINIMIZED, 0 );
    ok( !g_ui.last_visible, "Expected VisibilityChanged(FALSE) on SIZE_MINIMIZED.\n" );
    SendMessageW( hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM( 480, 360 ) );
    ok( g_ui.last_visible, "Expected VisibilityChanged(TRUE) on restore after SIZE_MINIMIZED.\n" );

    /* UI-03: CoreDispatcher priorities & all 4 CoreProcessEventsOption modes */
    hr = ICoreDispatcher_get_HasThreadAccess( disp, &has_access );
    ok( hr == S_OK && has_access, "UI thread HasThreadAccess hr %#lx val %d.\n", hr, has_access );
    hr = ICoreDispatcher_ProcessEvents( disp, (CoreProcessEventsOption)99 );
    ok( hr == E_INVALIDARG, "Invalid ProcessEvents option hr %#lx.\n", hr );

    memset( &wctx, 0, sizeof(wctx) );
    wctx.dispatcher = disp;
    wctx.h_low.iface.lpVtbl = &dh_vtbl; wctx.h_low.ref = 1; wctx.h_low.tag = 'L'; wctx.h_low.result_hr = S_OK;
    wctx.h_norm.iface.lpVtbl = &dh_vtbl; wctx.h_norm.ref = 1; wctx.h_norm.tag = 'N'; wctx.h_norm.result_hr = S_OK;
    wctx.h_high1.iface.lpVtbl = &dh_vtbl; wctx.h_high1.ref = 1; wctx.h_high1.tag = 'H'; wctx.h_high1.result_hr = S_OK;
    wctx.h_high2.iface.lpVtbl = &dh_vtbl; wctx.h_high2.ref = 1; wctx.h_high2.tag = 'h'; wctx.h_high2.result_hr = S_OK;
    wctx.h_fail.iface.lpVtbl = &dh_vtbl; wctx.h_fail.ref = 1; wctx.h_fail.tag = 'F'; wctx.h_fail.result_hr = E_FAIL;
    wctx.h_try.iface.lpVtbl = &dh_vtbl; wctx.h_try.ref = 1; wctx.h_try.tag = 'T'; wctx.h_try.result_hr = S_OK;
    wctx.h_idle.iface.lpVtbl = &idh_vtbl; wctx.h_idle.ref = 1; wctx.h_idle.tag = 'I';

    th = CreateThread( NULL, 0, worker_enqueue_proc, &wctx, 0, NULL );
    ok( th != NULL, "CreateThread failed.\n" );
    WaitForSingleObject( th, 5000 );
    CloseHandle( th );

    hr = ICoreDispatcher_QueryInterface( disp, &IID_ICoreDispatcherWithTaskPriority, (void **)&disp_prio );
    ok( hr == S_OK, "QI ICoreDispatcherWithTaskPriority hr %#lx.\n", hr );
    hr = ICoreDispatcherWithTaskPriority_ShouldYieldToPriority( disp_prio, CoreDispatcherPriority_High, &should_yield );
    ok( hr == S_OK && should_yield, "Expected ShouldYieldToPriority(High)=TRUE.\n" );

    /* Mode 1: ProcessOneIfPresent — executes exactly 1 highest-priority item */
    hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessOneIfPresent );
    ok( hr == S_OK, "ProcessOneIfPresent hr %#lx.\n", hr );
    ok( !strcmp( g_ui.order_log, "H" ), "Expected 'H' after ProcessOneIfPresent, got '%s'.\n", g_ui.order_log );

    /* Mode 2: ProcessAllIfPresent — drains remaining in strict priority FIFO order */
    hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessAllIfPresent );
    ok( hr == S_OK, "ProcessAllIfPresent hr %#lx.\n", hr );
    ok( !strcmp( g_ui.order_log, "HhNFTLI" ), "Expected 'HhNFTLI', got '%s'.\n", g_ui.order_log );
    ok( wctx.h_idle.saw_idle, "Expected IdleDispatchedHandlerArgs::IsDispatcherIdle=TRUE.\n" );

    /* Verify IAsyncAction completion & error propagation */
    hr = IAsyncAction_QueryInterface( wctx.op_high1, &IID_IAsyncInfo, (void **)&ainfo );
    ok( hr == S_OK, "QI IAsyncInfo hr %#lx.\n", hr );
    ok( IAsyncInfo_get_Status( ainfo, &status ) == S_OK && status == Completed, "High1 status %d.\n", status );
    ok( IAsyncInfo_get_ErrorCode( ainfo, &err_code ) == S_OK && err_code == S_OK, "High1 err %#lx.\n", err_code );
    ok( IAsyncAction_GetResults( wctx.op_high1 ) == S_OK, "High1 GetResults failed.\n" );
    IAsyncInfo_Release( ainfo );

    hr = IAsyncAction_QueryInterface( wctx.op_fail, &IID_IAsyncInfo, (void **)&ainfo );
    ok( hr == S_OK, "QI IAsyncInfo(fail) hr %#lx.\n", hr );
    ok( IAsyncInfo_get_Status( ainfo, &status ) == S_OK && status == Error, "Fail status %d.\n", status );
    ok( IAsyncInfo_get_ErrorCode( ainfo, &err_code ) == S_OK && err_code == E_FAIL, "Fail err %#lx.\n", err_code );
    ok( IAsyncAction_GetResults( wctx.op_fail ) == E_FAIL, "Fail GetResults expected E_FAIL.\n" );
    IAsyncInfo_Release( ainfo );

    hr = IAsyncOperation_boolean_GetResults( wctx.op_try, &try_res );
    ok( hr == S_OK && try_res, "TryRunAsync GetResults hr %#lx res %d.\n", hr, try_res );

    IAsyncAction_Release( wctx.op_low );
    IAsyncAction_Release( wctx.op_norm );
    IAsyncAction_Release( wctx.op_high1 );
    IAsyncAction_Release( wctx.op_high2 );
    IAsyncAction_Release( wctx.op_fail );
    IAsyncAction_Release( wctx.op_idle );
    IAsyncOperation_boolean_Release( wctx.op_try );

    /* Mode 3: ProcessOneAndAllPending — blocks until worker posts work */
    th = CreateThread( NULL, 0, worker_wake_proc, &wake_h, 0, NULL );
    ok( th != NULL, "CreateThread(wake) failed.\n" );
    while (!g_ui.wake_ran)
    {
        hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessOneAndAllPending );
        ok( hr == S_OK, "ProcessOneAndAllPending hr %#lx.\n", hr );
    }
    WaitForSingleObject( th, 5000 );
    CloseHandle( th );
    ok( g_ui.wake_ran == 1, "Expected wake_ran=1, got %ld.\n", g_ui.wake_ran );

    /* Re-entrancy hardening: drop caller's dispatcher ref inside a RunAsync callback */
    {
        static struct test_dispatched_handler rel_h = { { &dh_vtbl }, 1, 0, S_OK, FALSE, TRUE };
        IAsyncAction *rel_op = NULL;

        ICoreDispatcher_AddRef( disp );
        g_ui.release_disp_in_cb = disp;
        hr = ICoreDispatcher_RunAsync( disp, CoreDispatcherPriority_Normal, &rel_h.iface, &rel_op );
        ok( hr == S_OK && rel_op != NULL, "RunAsync(rel_disp) hr %#lx.\n", hr );
        hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessAllIfPresent );
        ok( hr == S_OK && g_ui.self_release_cb_ran == 1 && g_ui.release_disp_in_cb == NULL,
            "Re-entrant dispatcher release hr %#lx ran %ld.\n", hr, g_ui.self_release_cb_ran );
        if (rel_op) IAsyncAction_Release( rel_op );
    }

    /* Mode 4: ProcessUntilQuit — exits cleanly on StopProcessEvents() */
    th = CreateThread( NULL, 0, worker_stop_proc, disp_prio, 0, NULL );
    ok( th != NULL, "CreateThread(stop) failed.\n" );
    hr = ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessUntilQuit );
    ok( hr == S_OK, "ProcessUntilQuit hr %#lx.\n", hr );
    WaitForSingleObject( th, 5000 );
    CloseHandle( th );

    ICoreDispatcherWithTaskPriority_Release( disp_prio );

    /* Re-entrancy hardening: drop a CoreWindow ref inside Closed handler during Close() */
    ICoreWindow_AddRef( cw_cur );
    g_ui.release_cw_in_closed = cw_cur;
    hr = ICoreWindow_Close( cw_cur );
    ok( hr == S_OK, "CoreWindow::Close hr %#lx.\n", hr );
    ok( g_ui.closed_count == 1 && g_ui.release_cw_in_closed == NULL,
        "Expected Closed=1 and ref released, got %ld %p.\n", g_ui.closed_count, g_ui.release_cw_in_closed );

    /* Unregister event handlers cleanly */
    ok( ICoreWindow_remove_Activated( cw_cur, tok_act ) == S_OK, "remove_Activated failed.\n" );
    ok( ICoreWindow_remove_VisibilityChanged( cw_cur, tok_vis ) == S_OK, "remove_VisibilityChanged failed.\n" );
    ok( ICoreWindow_remove_SizeChanged( cw_cur, tok_size ) == S_OK, "remove_SizeChanged failed.\n" );
    ok( ICoreWindow_remove_KeyDown( cw_cur, tok_kdown ) == S_OK, "remove_KeyDown failed.\n" );
    ok( ICoreWindow_remove_KeyUp( cw_cur, tok_kup ) == S_OK, "remove_KeyUp failed.\n" );
    ok( ICoreWindow_remove_CharacterReceived( cw_cur, tok_char ) == S_OK, "remove_CharacterReceived failed.\n" );
    ok( ICoreWindow_remove_PointerEntered( cw_cur, tok_penter ) == S_OK, "remove_PointerEntered failed.\n" );
    ok( ICoreWindow_remove_PointerMoved( cw_cur, tok_pmove ) == S_OK, "remove_PointerMoved failed.\n" );
    ok( ICoreWindow_remove_PointerPressed( cw_cur, tok_ppress ) == S_OK, "remove_PointerPressed failed.\n" );
    ok( ICoreWindow_remove_PointerReleased( cw_cur, tok_prel ) == S_OK, "remove_PointerReleased failed.\n" );
    ok( ICoreWindow_remove_PointerWheelChanged( cw_cur, tok_pwheel ) == S_OK, "remove_PointerWheelChanged failed.\n" );
    ok( ICoreWindow_remove_PointerCaptureLost( cw_cur, tok_pcaplost ) == S_OK, "remove_PointerCaptureLost failed.\n" );
    ok( ICoreWindow_remove_InputEnabled( cw_cur, tok_ie ) == S_OK, "remove_InputEnabled failed.\n" );
    ok( ICoreWindow_remove_Closed( cw_cur, tok_closed ) == S_OK, "remove_Closed failed.\n" );
    ok( ICoreAcceleratorKeys_remove_AcceleratorKeyActivated( accel, tok_accel ) == S_OK,
        "remove_AcceleratorKeyActivated failed.\n" );
    ICoreAcceleratorKeys_Release( accel );

    ICoreDispatcher_Release( disp );
    ICoreWindow_Release( cw_cur );
    return S_OK;
}

static const struct IFrameworkViewVtbl fv_vtbl =
{
    fv_QI, fv_AddRef, fv_Release, fv_GetIids, fv_GetRuntimeClassName, fv_GetTrustLevel,
    fv_Initialize, fv_SetWindow, fv_Load, fv_Run, fv_Uninitialize,
};

static HRESULT WINAPI fvs_QI( IFrameworkViewSource *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IFrameworkViewSource ))
    {
        *out = iface;
        IFrameworkViewSource_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI fvs_AddRef( IFrameworkViewSource *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct ui_framework_view, IFrameworkViewSource_iface )->ref );
}
static ULONG WINAPI fvs_Release( IFrameworkViewSource *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct ui_framework_view, IFrameworkViewSource_iface )->ref );
}
static HRESULT WINAPI fvs_GetIids( IFrameworkViewSource *iface, ULONG *c, IID **i ) { *c = 0; *i = NULL; return S_OK; }
static HRESULT WINAPI fvs_GetRuntimeClassName( IFrameworkViewSource *iface, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI fvs_GetTrustLevel( IFrameworkViewSource *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fvs_CreateView( IFrameworkViewSource *iface, IFrameworkView **view )
{
    struct ui_framework_view *impl = CONTAINING_RECORD( iface, struct ui_framework_view, IFrameworkViewSource_iface );
    *view = &impl->IFrameworkView_iface;
    IFrameworkView_AddRef( *view );
    return S_OK;
}
static const struct IFrameworkViewSourceVtbl fvs_vtbl =
{
    fvs_QI, fvs_AddRef, fvs_Release, fvs_GetIids, fvs_GetRuntimeClassName, fvs_GetTrustLevel,
    fvs_CreateView,
};

static DWORD WINAPI ui_thread_proc( void *param )
{
    struct ui_framework_view fv = { { &fv_vtbl }, { &fvs_vtbl }, 1 };
    ICoreApplication *core_app = NULL;
    HSTRING str;
    HRESULT hr;

    hr = RoInitialize( RO_INIT_SINGLETHREADED );
    ok( hr == S_OK, "UI thread RoInitialize(STA) hr %#lx.\n", hr );

    hr = WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                              wcslen( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication ), &str );
    ok( hr == S_OK, "WindowsCreateString hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_ICoreApplication, (void **)&core_app );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory(CoreApplication) hr %#lx.\n", hr );

    if (SUCCEEDED( hr ))
    {
        hr = ICoreApplication_Run( core_app, &fv.IFrameworkViewSource_iface );
        ok( hr == S_OK, "CoreApplication::Run hr %#lx.\n", hr );
        ICoreApplication_Release( core_app );
    }

    RoUninitialize();
    return 0;
}

static void test_CoreWindow_and_CoreDispatcher(void)
{
    HANDLE th;
    DWORD wait;

    memset( &g_ui, 0, sizeof(g_ui) );
    th = CreateThread( NULL, 0, ui_thread_proc, NULL, 0, NULL );
    ok( th != NULL, "CreateThread(ui) failed.\n" );
    wait = WaitForSingleObject( th, 15000 );
    ok( wait == WAIT_OBJECT_0, "UI thread wait returned %#lx.\n", wait );
    CloseHandle( th );
}

START_TEST(corewindow)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_CoreWindow();
    test_WindowId_Exports();
    test_CoreCursor();
    test_CoreWindow_and_CoreDispatcher();

    RoUninitialize();
}
