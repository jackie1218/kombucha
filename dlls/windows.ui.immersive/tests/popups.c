/*
 * Unit tests for windows.ui.immersive.dll (Windows.UI.Popups)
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI_Popups
#include "windows.foundation.h"
#include "windows.ui.popups.h"

#include "wine/test.h"

static const IID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

static const IID IID_IInitializeWithWindow_test =
    {0x3e68d4bd, 0x7135, 0x4d10, {0x80, 0x18, 0x9f, 0xb6, 0xd9, 0xf3, 0x3f, 0xa1}};

typedef struct test_IInitializeWithWindow test_IInitializeWithWindow;
typedef struct test_IInitializeWithWindowVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_IInitializeWithWindow *This, REFIID riid, void **ppvObject );
    ULONG (STDMETHODCALLTYPE *AddRef)( test_IInitializeWithWindow *This );
    ULONG (STDMETHODCALLTYPE *Release)( test_IInitializeWithWindow *This );
    HRESULT (STDMETHODCALLTYPE *Initialize)( test_IInitializeWithWindow *This, HWND hwnd );
    END_INTERFACE
} test_IInitializeWithWindowVtbl;
struct test_IInitializeWithWindow
{
    CONST_VTBL test_IInitializeWithWindowVtbl *lpVtbl;
};

#define check_interface( obj, iid, supported ) check_interface_( __LINE__, obj, iid, supported )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *iface = obj;
    IUnknown *unk = (void *)0xdeadbeef;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    if (supported)
    {
        ok_(__FILE__, line)( hr == S_OK && unk != NULL, "expected S_OK, got hr %#lx, unk %p.\n", hr, unk );
        if (SUCCEEDED(hr) && unk) IUnknown_Release( unk );
    }
    else
    {
        ok_(__FILE__, line)( hr == E_NOINTERFACE && unk == NULL, "expected E_NOINTERFACE, got hr %#lx, unk %p.\n", hr, unk );
    }
}

/* Mock IUICommandInvokedHandler */
struct mock_invoked_handler
{
    IUICommandInvokedHandler IUICommandInvokedHandler_iface;
    LONG ref;
    LONG invoke_count;
};

static inline struct mock_invoked_handler *mih_from_iface( IUICommandInvokedHandler *i )
{
    return CONTAINING_RECORD( i, struct mock_invoked_handler, IUICommandInvokedHandler_iface );
}

static HRESULT WINAPI mih_QI( IUICommandInvokedHandler *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IUICommandInvokedHandler ))
    {
        *out = iface;
        IUICommandInvokedHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mih_AddRef( IUICommandInvokedHandler *iface )
{
    return InterlockedIncrement( &mih_from_iface( iface )->ref );
}

static ULONG WINAPI mih_Release( IUICommandInvokedHandler *iface )
{
    return InterlockedDecrement( &mih_from_iface( iface )->ref );
}

static HRESULT WINAPI mih_Invoke( IUICommandInvokedHandler *iface, IUICommand *command )
{
    InterlockedIncrement( &mih_from_iface( iface )->invoke_count );
    return S_OK;
}

static const IUICommandInvokedHandlerVtbl mock_handler_vtbl =
{
    mih_QI,
    mih_AddRef,
    mih_Release,
    mih_Invoke,
};

static void test_UICommand( void )
{
    IActivationFactory *factory = NULL;
    IUICommandFactory *cmd_factory = NULL;
    IInspectable *insp = NULL, *got_id = NULL;
    IUICommand *cmd = NULL, *cmd2 = NULL;
    IUICommandInvokedHandler *got_handler = NULL;
    struct mock_invoked_handler handler = { { &mock_handler_vtbl }, 1, 0 };
    HSTRING cls, label, out_label;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommand,
                              (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommand ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.UI.Popups.UICommand not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &insp );
    ok( hr == S_OK && insp != NULL, "ActivateInstance got %#lx.\n", hr );
    check_interface( insp, &IID_IReferenceTracker_test, FALSE );
    check_interface( insp, &IID_IUICommand, TRUE );
    hr = IInspectable_QueryInterface( insp, &IID_IUICommand, (void **)&cmd );
    ok( hr == S_OK, "QI IUICommand got %#lx.\n", hr );

    WindowsCreateString( L"Retry", 5, &label );
    hr = IUICommand_put_Label( cmd, label );
    ok( hr == S_OK, "put_Label got %#lx.\n", hr );
    out_label = NULL;
    hr = IUICommand_get_Label( cmd, &out_label );
    ok( hr == S_OK && out_label != NULL, "get_Label got %#lx.\n", hr );
    ok( !wcscmp( WindowsGetStringRawBuffer( out_label, NULL ), L"Retry" ), "label mismatch.\n" );
    WindowsDeleteString( out_label );

    hr = IActivationFactory_QueryInterface( factory, &IID_IUICommandFactory, (void **)&cmd_factory );
    ok( hr == S_OK, "QI IUICommandFactory got %#lx.\n", hr );

    hr = IUICommandFactory_CreateWithHandlerAndId( cmd_factory, label,
                                                   &handler.IUICommandInvokedHandler_iface,
                                                   insp, &cmd2 );
    ok( hr == S_OK && cmd2 != NULL, "CreateWithHandlerAndId got %#lx.\n", hr );
    check_interface( cmd2, &IID_IReferenceTracker_test, FALSE );

    hr = IUICommand_get_Invoked( cmd2, &got_handler );
    ok( hr == S_OK && got_handler == &handler.IUICommandInvokedHandler_iface, "get_Invoked got %#lx.\n", hr );
    if (got_handler) IUICommandInvokedHandler_Release( got_handler );

    hr = IUICommand_get_Id( cmd2, &got_id );
    ok( hr == S_OK && got_id == insp, "get_Id got %#lx.\n", hr );
    if (got_id) IInspectable_Release( got_id );

    WindowsDeleteString( label );
    IUICommand_Release( cmd2 );
    IUICommand_Release( cmd );
    IInspectable_Release( insp );
    IUICommandFactory_Release( cmd_factory );
    IActivationFactory_Release( factory );
}

static void test_UICommandSeparator( void )
{
    IActivationFactory *factory = NULL;
    IInspectable *insp = NULL, *id = (void *)0xdeadbeef;
    IUICommand *sep = NULL;
    IUICommandInvokedHandler *inv = (void *)0xdeadbeef;
    HSTRING cls, label = (void *)0xdeadbeef, tmp;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommandSeparator,
                              (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommandSeparator ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.UI.Popups.UICommandSeparator not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &insp );
    ok( hr == S_OK && insp != NULL, "ActivateInstance got %#lx.\n", hr );
    check_interface( insp, &IID_IReferenceTracker_test, FALSE );

    hr = IInspectable_QueryInterface( insp, &IID_IUICommand, (void **)&sep );
    ok( hr == S_OK, "QI IUICommand got %#lx.\n", hr );

    hr = IUICommand_get_Label( sep, &label );
    ok( hr == S_OK && WindowsIsStringEmpty( label ), "separator label got %#lx.\n", hr );
    hr = IUICommand_get_Invoked( sep, &inv );
    ok( hr == S_OK && inv == NULL, "separator invoked got %#lx, %p.\n", hr, inv );
    hr = IUICommand_get_Id( sep, &id );
    ok( hr == S_OK && id == NULL, "separator id got %#lx, %p.\n", hr, id );

    WindowsCreateString( L"x", 1, &tmp );
    hr = IUICommand_put_Label( sep, tmp );
    ok( hr == E_NOTIMPL, "separator put_Label got %#lx.\n", hr );
    WindowsDeleteString( tmp );
    hr = IUICommand_put_Invoked( sep, NULL );
    ok( hr == E_NOTIMPL, "separator put_Invoked got %#lx.\n", hr );
    hr = IUICommand_put_Id( sep, NULL );
    ok( hr == E_NOTIMPL, "separator put_Id got %#lx.\n", hr );

    IUICommand_Release( sep );
    IInspectable_Release( insp );
    IActivationFactory_Release( factory );
}

static void test_MessageDialog( void )
{
    IActivationFactory *factory = NULL, *cmd_af = NULL;
    IMessageDialogFactory *dlg_factory = NULL;
    IUICommandFactory *cmd_factory = NULL;
    IMessageDialog *dlg = NULL;
    test_IInitializeWithWindow *iww = NULL;
    __FIVector_1_Windows__CUI__CPopups__CIUICommand *cmds = NULL;
    __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *view = NULL;
    __FIIterable_1_Windows__CUI__CPopups__CIUICommand *iterable = NULL;
    __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iter = NULL;
    IUICommand *c[4] = { NULL };
    IUICommand *got_cmd = NULL;
    HSTRING cls, content, title, out_str, lbl;
    UINT32 idx = 0, size = 0, i;
    MessageDialogOptions opts;
    BOOLEAN found = FALSE;
    boolean has_cur = FALSE;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Popups_MessageDialog,
                              (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_MessageDialog ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.UI.Popups.MessageDialog not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IMessageDialogFactory, (void **)&dlg_factory );
    ok( hr == S_OK, "QI IMessageDialogFactory got %#lx.\n", hr );

    WindowsCreateString( L"Hello Content", 13, &content );
    WindowsCreateString( L"Hello Title", 11, &title );
    hr = IMessageDialogFactory_CreateWithTitle( dlg_factory, content, title, &dlg );
    ok( hr == S_OK && dlg != NULL, "CreateWithTitle got %#lx.\n", hr );
    check_interface( dlg, &IID_IReferenceTracker_test, FALSE );
    check_interface( dlg, &IID_IInitializeWithWindow_test, TRUE );

    out_str = NULL;
    hr = IMessageDialog_get_Content( dlg, &out_str );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Hello Content" ), "content mismatch.\n" );
    WindowsDeleteString( out_str );

    out_str = NULL;
    hr = IMessageDialog_get_Title( dlg, &out_str );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Hello Title" ), "title mismatch.\n" );
    WindowsDeleteString( out_str );

    hr = IMessageDialog_get_DefaultCommandIndex( dlg, &idx );
    ok( hr == S_OK && idx == 0, "default DefaultCommandIndex got %#lx, %u.\n", hr, idx );
    hr = IMessageDialog_get_CancelCommandIndex( dlg, &idx );
    ok( hr == S_OK && idx == 0xffffffff, "default CancelCommandIndex got %#lx, %#x.\n", hr, idx );
    hr = IMessageDialog_get_Options( dlg, &opts );
    ok( hr == S_OK && opts == MessageDialogOptions_None, "default Options got %#lx, %u.\n", hr, opts );

    hr = IMessageDialog_put_DefaultCommandIndex( dlg, 1 );
    ok( hr == S_OK, "put_DefaultCommandIndex got %#lx.\n", hr );
    hr = IMessageDialog_put_CancelCommandIndex( dlg, 2 );
    ok( hr == S_OK, "put_CancelCommandIndex got %#lx.\n", hr );
    hr = IMessageDialog_put_Options( dlg, MessageDialogOptions_AcceptUserInputAfterDelay );
    ok( hr == S_OK, "put_Options got %#lx.\n", hr );

    hr = IMessageDialog_QueryInterface( dlg, &IID_IInitializeWithWindow_test, (void **)&iww );
    ok( hr == S_OK && iww != NULL, "QI IInitializeWithWindow got %#lx.\n", hr );
    hr = iww->lpVtbl->Initialize( iww, NULL );
    ok( hr == S_OK, "IInitializeWithWindow::Initialize got %#lx.\n", hr );
    iww->lpVtbl->Release( iww );

    /* Commands vector CRUD & max 3 limit */
    hr = IMessageDialog_get_Commands( dlg, &cmds );
    ok( hr == S_OK && cmds != NULL, "get_Commands got %#lx.\n", hr );
    check_interface( cmds, &IID_IReferenceTracker_test, FALSE );
    check_interface( cmds, &IID___FIVector_1_Windows__CUI__CPopups__CIUICommand, TRUE );

    WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommand,
                         (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommand ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&cmd_af );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( cmd_af, &IID_IUICommandFactory, (void **)&cmd_factory );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    WindowsCreateString( L"Btn", 3, &lbl );
    for (i = 0; i < 4; i++)
    {
        hr = IUICommandFactory_Create( cmd_factory, lbl, &c[i] );
        ok( hr == S_OK, "Create cmd %u got %#lx.\n", i, hr );
    }
    WindowsDeleteString( lbl );

    for (i = 0; i < 3; i++)
    {
        hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_Append( cmds, c[i] );
        ok( hr == S_OK, "Append %u got %#lx.\n", i, hr );
    }
    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_Append( cmds, c[3] );
    ok( hr == E_BOUNDS, "Append 4th command should fail E_BOUNDS, got %#lx.\n", hr );

    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_get_Size( cmds, &size );
    ok( hr == S_OK && size == 3, "size got %#lx, %u.\n", hr, size );
    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_IndexOf( cmds, c[1], &idx, &found );
    ok( hr == S_OK && found && idx == 1, "IndexOf got %#lx, found %d, idx %u.\n", hr, found, idx );

    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_GetView( cmds, &view );
    ok( hr == S_OK && view != NULL, "GetView got %#lx.\n", hr );
    check_interface( view, &IID_IReferenceTracker_test, FALSE );
    hr = __FIVectorView_1_Windows__CUI__CPopups__CIUICommand_get_Size( view, &size );
    ok( hr == S_OK && size == 3, "view size got %#lx, %u.\n", hr, size );

    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_QueryInterface(
        cmds, &IID___FIIterable_1_Windows__CUI__CPopups__CIUICommand, (void **)&iterable );
    ok( hr == S_OK, "QI IIterable got %#lx.\n", hr );
    hr = __FIIterable_1_Windows__CUI__CPopups__CIUICommand_First( iterable, &iter );
    ok( hr == S_OK && iter != NULL, "First got %#lx.\n", hr );
    hr = __FIIterator_1_Windows__CUI__CPopups__CIUICommand_get_HasCurrent( iter, &has_cur );
    ok( hr == S_OK && has_cur == TRUE, "HasCurrent got %#lx.\n", hr );
    hr = __FIIterator_1_Windows__CUI__CPopups__CIUICommand_get_Current( iter, &got_cmd );
    ok( hr == S_OK && got_cmd == c[0], "Current got %#lx.\n", hr );
    if (got_cmd) IUICommand_Release( got_cmd );

    __FIIterator_1_Windows__CUI__CPopups__CIUICommand_Release( iter );
    __FIIterable_1_Windows__CUI__CPopups__CIUICommand_Release( iterable );
    __FIVectorView_1_Windows__CUI__CPopups__CIUICommand_Release( view );
    for (i = 0; i < 4; i++)
        if (c[i]) IUICommand_Release( c[i] );
    __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( cmds );
    IUICommandFactory_Release( cmd_factory );
    IActivationFactory_Release( cmd_af );
    WindowsDeleteString( content );
    WindowsDeleteString( title );
    IMessageDialog_Release( dlg );
    IMessageDialogFactory_Release( dlg_factory );
    IActivationFactory_Release( factory );
}

static void test_PopupMenu( void )
{
    IActivationFactory *factory = NULL, *cmd_af = NULL;
    IInspectable *insp = NULL;
    IPopupMenu *menu = NULL;
    __FIVector_1_Windows__CUI__CPopups__CIUICommand *cmds = NULL;
    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *op = NULL;
    IAsyncInfo *ainfo = NULL;
    AsyncStatus astatus;
    IUICommand *cmd = NULL, *res_cmd = (void *)0xdeadbeef;
    Point pt = { 10.0f, 20.0f };
    HSTRING cls;
    UINT32 i, size = 0;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Popups_PopupMenu,
                              (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_PopupMenu ), &cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "Windows.UI.Popups.PopupMenu not registered.\n" );
        return;
    }

    check_interface( factory, &IID_IReferenceTracker_test, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &insp );
    ok( hr == S_OK && insp != NULL, "ActivateInstance got %#lx.\n", hr );
    check_interface( insp, &IID_IReferenceTracker_test, FALSE );
    check_interface( insp, &IID_IInitializeWithWindow_test, TRUE );

    hr = IInspectable_QueryInterface( insp, &IID_IPopupMenu, (void **)&menu );
    ok( hr == S_OK, "QI IPopupMenu got %#lx.\n", hr );

    hr = IPopupMenu_get_Commands( menu, &cmds );
    ok( hr == S_OK && cmds != NULL, "get_Commands got %#lx.\n", hr );
    check_interface( cmds, &IID_IReferenceTracker_test, FALSE );

    WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommand,
                         (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommand ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&cmd_af );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    for (i = 0; i < 7; i++)
    {
        IInspectable *ci = NULL;
        hr = IActivationFactory_ActivateInstance( cmd_af, &ci );
        ok( hr == S_OK, "ActivateInstance cmd %u got %#lx.\n", i, hr );
        hr = IInspectable_QueryInterface( ci, &IID_IUICommand, (void **)&cmd );
        ok( hr == S_OK, "QI cmd %u got %#lx.\n", i, hr );
        hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_Append( cmds, cmd );
        if (i < 6)
            ok( hr == S_OK, "PopupMenu Append %u got %#lx.\n", i, hr );
        else
            ok( hr == E_BOUNDS, "PopupMenu Append 7th should return E_BOUNDS, got %#lx.\n", hr );
        IUICommand_Release( cmd );
        IInspectable_Release( ci );
    }

    hr = __FIVector_1_Windows__CUI__CPopups__CIUICommand_get_Size( cmds, &size );
    ok( hr == S_OK && size == 6, "PopupMenu Commands size got %#lx, %u.\n", hr, size );

    /* ShowAsync with no HWND initialized completes immediately with NULL */
    hr = IPopupMenu_ShowAsync( menu, pt, &op );
    ok( hr == S_OK && op != NULL, "ShowAsync got %#lx.\n", hr );
    check_interface( op, &IID_IReferenceTracker_test, FALSE );
    hr = __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_QueryInterface( op, &IID_IAsyncInfo, (void **)&ainfo );
    ok( hr == S_OK, "QI IAsyncInfo got %#lx.\n", hr );
    hr = IAsyncInfo_get_Status( ainfo, &astatus );
    ok( hr == S_OK && astatus == Completed, "status got %#lx, %d.\n", hr, astatus );
    hr = __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_GetResults( op, &res_cmd );
    ok( hr == S_OK && res_cmd == NULL, "GetResults got %#lx, %p.\n", hr, res_cmd );

    IAsyncInfo_Release( ainfo );
    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_Release( op );
    IActivationFactory_Release( cmd_af );
    __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( cmds );
    IPopupMenu_Release( menu );
    IInspectable_Release( insp );
    IActivationFactory_Release( factory );
}

START_TEST( popups )
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx.\n", hr );

    test_UICommand();
    test_UICommandSeparator();
    test_MessageDialog();
    test_PopupMenu();

    RoUninitialize();
}
