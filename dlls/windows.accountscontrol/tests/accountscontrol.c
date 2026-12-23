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
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI_Popups
#define WIDL_using_Windows_UI_ApplicationSettings
#include "windows.foundation.h"
#include "windows.security.credentials.h"
#include "windows.system.h"
#include "windows.ui.popups.h"
#include "windows.ui.applicationsettings.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

DEFINE_GUID( IID_IAccountsSettingsPaneInterop_test, 0xd3ee12ad, 0x3865, 0x4362, 0x97, 0x46, 0xb7, 0x5a, 0x68, 0x2d, 0xf0, 0xe6 );

struct test_req_handler
{
    ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs iface;
    LONG ref;
    int called;
    IAccountsSettingsPaneEventDeferral *saved_deferral;
    BOOL take_deferral;
};

static inline struct test_req_handler *req_from( ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *i )
{
    return CONTAINING_RECORD( i, struct test_req_handler, iface );
}

static HRESULT WINAPI req_QI( ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs ))
    {
        *out = iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI req_AddRef( ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *iface )
{
    return InterlockedIncrement( &req_from( iface )->ref );
}

static ULONG WINAPI req_Release( ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *iface )
{
    return InterlockedDecrement( &req_from( iface )->ref );
}

static HRESULT WINAPI req_Invoke( ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgs *iface,
    IAccountsSettingsPane *sender, IAccountsSettingsPaneCommandsRequestedEventArgs *args )
{
    struct test_req_handler *impl = req_from( iface );
    IVector_WebAccountCommand *wac_vec = NULL;
    IVector_WebAccountProviderCommand *wapc_vec = NULL;
    HSTRING header;
    HRESULT hr;

    impl->called++;
    hr = WindowsCreateString( L"Sign in", 7, &header );
    ok( hr == S_OK, "WindowsCreateString failed: %#lx\n", hr );
    hr = IAccountsSettingsPaneCommandsRequestedEventArgs_put_HeaderText( args, header );
    ok( hr == S_OK, "put_HeaderText failed: %#lx\n", hr );
    WindowsDeleteString( header );

    hr = IAccountsSettingsPaneCommandsRequestedEventArgs_get_WebAccountCommands( args, &wac_vec );
    ok( hr == S_OK && wac_vec != NULL, "get_WebAccountCommands failed: %#lx\n", hr );
    if (wac_vec) IVector_WebAccountCommand_Release( wac_vec );

    hr = IAccountsSettingsPaneCommandsRequestedEventArgs_get_WebAccountProviderCommands( args, &wapc_vec );
    ok( hr == S_OK && wapc_vec != NULL, "get_WebAccountProviderCommands failed: %#lx\n", hr );
    if (wapc_vec) IVector_WebAccountProviderCommand_Release( wapc_vec );

    if (impl->take_deferral)
    {
        hr = IAccountsSettingsPaneCommandsRequestedEventArgs_GetDeferral( args, &impl->saved_deferral );
        ok( hr == S_OK && impl->saved_deferral != NULL, "GetDeferral failed: %#lx\n", hr );
    }
    return S_OK;
}

static const struct ITypedEventHandler_AccountsSettingsPane_AccountsSettingsPaneCommandsRequestedEventArgsVtbl req_vtbl =
{
    req_QI, req_AddRef, req_Release, req_Invoke,
};

static void test_accounts_settings_pane(void)
{
    IAccountsSettingsPaneStatics *statics = NULL;
    IAccountsSettingsPaneStatics2 *statics2 = NULL;
    IAccountsSettingsPaneStatics3 *statics3 = NULL;
    IAccountsSettingsPane *pane = NULL;
    IAccountsSettingsPane *pane2 = NULL;
    IAsyncAction *action = NULL;
    IAsyncInfo *info = NULL;
    IUnknown *unk = NULL;
    AsyncStatus status;
    EventRegistrationToken token = {0};
    struct test_req_handler handler = { {&req_vtbl}, 1, 0, NULL, TRUE };
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IAccountsSettingsPaneStatics, (void **)&statics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory AccountsSettingsPane failed: %#lx\n", hr );
    if (FAILED(hr)) return;

    hr = IAccountsSettingsPaneStatics_QueryInterface( statics, &IID_IAccountsSettingsPaneInterop_test, (void **)&unk );
    ok( hr == S_OK && unk != NULL, "QI IAccountsSettingsPaneInterop failed: %#lx\n", hr );
    if (unk) IUnknown_Release( unk );

    hr = IAccountsSettingsPaneStatics_QueryInterface( statics, &IID_IAccountsSettingsPaneStatics2, (void **)&statics2 );
    ok( hr == S_OK && statics2 != NULL, "QI Statics2 failed: %#lx\n", hr );

    hr = IAccountsSettingsPaneStatics_QueryInterface( statics, &IID_IAccountsSettingsPaneStatics3, (void **)&statics3 );
    ok( hr == S_OK && statics3 != NULL, "QI Statics3 failed: %#lx\n", hr );

    hr = IAccountsSettingsPaneStatics_GetForCurrentView( statics, &pane );
    ok( hr == S_OK && pane != NULL, "GetForCurrentView failed: %#lx\n", hr );

    hr = IAccountsSettingsPaneStatics_GetForCurrentView( statics, &pane2 );
    ok( hr == S_OK && pane2 == pane, "GetForCurrentView should return per-thread singleton\n" );
    if (pane2) IAccountsSettingsPane_Release( pane2 );

    hr = IAccountsSettingsPane_QueryInterface( pane, &IID_IReferenceTracker_test, (void **)&unk );
    ok( hr == E_NOINTERFACE, "IReferenceTracker should fail: %#lx\n", hr );

    hr = IAccountsSettingsPane_add_AccountCommandsRequested( pane, &handler.iface, &token );
    ok( hr == S_OK && token.value != 0, "add_AccountCommandsRequested failed: %#lx\n", hr );

    hr = IAccountsSettingsPaneStatics2_ShowManageAccountsAsync( statics2, &action );
    ok( hr == S_OK && action != NULL, "ShowManageAccountsAsync failed: %#lx\n", hr );
    ok( handler.called == 1, "expected handler called once, got %d\n", handler.called );

    hr = IAsyncAction_QueryInterface( action, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "QI IAsyncInfo failed: %#lx\n", hr );
    hr = IAsyncInfo_get_Status( info, &status );
    ok( hr == S_OK && status == Started, "expected Started while deferral active, got %d\n", status );

    ok( handler.saved_deferral != NULL, "expected deferral\n" );
    if (handler.saved_deferral)
    {
        hr = IAccountsSettingsPaneEventDeferral_Complete( handler.saved_deferral );
        ok( hr == S_OK, "Complete failed: %#lx\n", hr );
        IAccountsSettingsPaneEventDeferral_Release( handler.saved_deferral );
        handler.saved_deferral = NULL;
    }

    hr = IAsyncInfo_get_Status( info, &status );
    ok( hr == S_OK && status == Completed, "expected Completed after deferral, got %d\n", status );

    IAsyncInfo_Release( info );
    IAsyncAction_Release( action );

    hr = IAccountsSettingsPane_remove_AccountCommandsRequested( pane, token );
    ok( hr == S_OK, "remove failed: %#lx\n", hr );

    IAccountsSettingsPane_Release( pane );
    if (statics3) IAccountsSettingsPaneStatics3_Release( statics3 );
    if (statics2) IAccountsSettingsPaneStatics2_Release( statics2 );
    IAccountsSettingsPaneStatics_Release( statics );
}

static void test_commands(void)
{
    IWebAccountCommandFactory *wacf = NULL;
    IWebAccountCommand *wac = NULL;
    IWebAccountProviderCommandFactory *wapcf = NULL;
    IWebAccountProviderCommand *wapc = NULL;
    ISettingsCommandStatics *scs = NULL;
    IUICommand *sc = NULL;
    SupportedWebAccountActions actions;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountCommand ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IWebAccountCommandFactory, (void **)&wacf );
    WindowsDeleteString( str );
    ok( hr == S_OK && wacf != NULL, "WebAccountCommandFactory failed: %#lx\n", hr );
    if (wacf)
    {
        hr = IWebAccountCommandFactory_CreateWebAccountCommand( wacf, NULL, NULL,
            SupportedWebAccountActions_Manage | SupportedWebAccountActions_Remove, &wac );
        ok( hr == S_OK && wac != NULL, "CreateWebAccountCommand failed: %#lx\n", hr );
        if (wac)
        {
            hr = IWebAccountCommand_get_Actions( wac, &actions );
            ok( hr == S_OK && actions == (SupportedWebAccountActions_Manage | SupportedWebAccountActions_Remove),
                "actions %#x hr %#lx\n", actions, hr );
            IWebAccountCommand_Release( wac );
        }
        IWebAccountCommandFactory_Release( wacf );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_WebAccountProviderCommand ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IWebAccountProviderCommandFactory, (void **)&wapcf );
    WindowsDeleteString( str );
    ok( hr == S_OK && wapcf != NULL, "WebAccountProviderCommandFactory failed: %#lx\n", hr );
    if (wapcf)
    {
        hr = IWebAccountProviderCommandFactory_CreateWebAccountProviderCommand( wapcf, NULL, NULL, &wapc );
        ok( hr == S_OK && wapc != NULL, "CreateWebAccountProviderCommand failed: %#lx\n", hr );
        if (wapc) IWebAccountProviderCommand_Release( wapc );
        IWebAccountProviderCommandFactory_Release( wapcf );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_SettingsCommand ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_ISettingsCommandStatics, (void **)&scs );
    WindowsDeleteString( str );
    ok( hr == S_OK && scs != NULL, "SettingsCommandStatics failed: %#lx\n", hr );
    if (scs)
    {
        hr = ISettingsCommandStatics_get_AccountsCommand( scs, &sc );
        ok( hr == S_OK && sc != NULL, "get_AccountsCommand failed: %#lx\n", hr );
        if (sc) IUICommand_Release( sc );
        ISettingsCommandStatics_Release( scs );
    }
}

typedef struct test_IAccountsSettingsPaneInterop test_IAccountsSettingsPaneInterop;
struct test_IAccountsSettingsPaneInteropVtbl
{
    HRESULT (WINAPI *QueryInterface)( test_IAccountsSettingsPaneInterop *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( test_IAccountsSettingsPaneInterop * );
    ULONG (WINAPI *Release)( test_IAccountsSettingsPaneInterop * );
    HRESULT (WINAPI *GetIids)( test_IAccountsSettingsPaneInterop *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( test_IAccountsSettingsPaneInterop *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( test_IAccountsSettingsPaneInterop *, TrustLevel * );
    HRESULT (WINAPI *GetForWindow)( test_IAccountsSettingsPaneInterop *, HWND, REFIID, void ** );
    HRESULT (WINAPI *ShowManageAccountsForWindowAsync)( test_IAccountsSettingsPaneInterop *, HWND, REFIID, void ** );
    HRESULT (WINAPI *ShowAddAccountForWindowAsync)( test_IAccountsSettingsPaneInterop *, HWND, REFIID, void ** );
};
struct test_IAccountsSettingsPaneInterop
{
    const struct test_IAccountsSettingsPaneInteropVtbl *lpVtbl;
};

struct interop_thread_ctx
{
    HWND hwnd;
    IAccountsSettingsPane *expected_pane;
    BOOL same_pane;
    HRESULT hr_manage;
    HRESULT hr_add;
    AsyncStatus manage_status;
    AsyncStatus add_status;
};

static DWORD WINAPI interop_worker_proc( void *param )
{
    struct interop_thread_ctx *ctx = param;
    test_IAccountsSettingsPaneInterop *interop = NULL;
    IAccountsSettingsPane *pane = NULL;
    IAsyncAction *action = NULL;
    IAsyncInfo *info = NULL;
    HSTRING str;
    HRESULT hr;

    RoInitialize( RO_INIT_MULTITHREADED );
    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane ), &str );
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory( str, &IID_IAccountsSettingsPaneInterop_test, (void **)&interop );
        WindowsDeleteString( str );
    }
    if (SUCCEEDED(hr) && interop)
    {
        if (SUCCEEDED(interop->lpVtbl->GetForWindow( interop, ctx->hwnd, &IID_IAccountsSettingsPane, (void **)&pane )))
        {
            ctx->same_pane = (pane == ctx->expected_pane);
            IAccountsSettingsPane_Release( pane );
        }

        ctx->hr_manage = interop->lpVtbl->ShowManageAccountsForWindowAsync( interop, ctx->hwnd, &IID_IAsyncAction, (void **)&action );
        if (SUCCEEDED(ctx->hr_manage) && action)
        {
            if (SUCCEEDED(IAsyncAction_QueryInterface( action, &IID_IAsyncInfo, (void **)&info )))
            {
                IAsyncInfo_get_Status( info, &ctx->manage_status );
                IAsyncInfo_Release( info );
            }
            IAsyncAction_Release( action );
            action = NULL;
        }

        ctx->hr_add = interop->lpVtbl->ShowAddAccountForWindowAsync( interop, ctx->hwnd, &IID_IAsyncAction, (void **)&action );
        if (SUCCEEDED(ctx->hr_add) && action)
        {
            if (SUCCEEDED(IAsyncAction_QueryInterface( action, &IID_IAsyncInfo, (void **)&info )))
            {
                IAsyncInfo_get_Status( info, &ctx->add_status );
                IAsyncInfo_Release( info );
            }
            IAsyncAction_Release( action );
        }

        interop->lpVtbl->Release( interop );
    }
    RoUninitialize();
    return 0;
}

static void test_accounts_settings_pane_interop(void)
{
    typedef HWND (WINAPI *pCreateWindowExW)( DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID );
    typedef BOOL (WINAPI *pDestroyWindow)( HWND );
    test_IAccountsSettingsPaneInterop *interop = NULL;
    IAccountsSettingsPane *pane1 = NULL, *pane2 = NULL;
    struct test_req_handler handler = { {&req_vtbl}, 1, 0, NULL, FALSE };
    struct interop_thread_ctx ctx;
    EventRegistrationToken token = {0};
    HMODULE user32;
    pCreateWindowExW fn_create_window;
    pDestroyWindow fn_destroy_window;
    HWND hwnd;
    HANDLE thread;
    HSTRING str;
    HRESULT hr;

    user32 = LoadLibraryW( L"user32.dll" );
    ok( user32 != NULL, "LoadLibraryW(user32.dll) failed\n" );
    if (!user32) return;
    fn_create_window = (pCreateWindowExW)GetProcAddress( user32, "CreateWindowExW" );
    fn_destroy_window = (pDestroyWindow)GetProcAddress( user32, "DestroyWindow" );
    ok( fn_create_window && fn_destroy_window, "user32 window procs missing\n" );
    if (!fn_create_window || !fn_destroy_window) { FreeLibrary( user32 ); return; }

    hwnd = fn_create_window( 0, L"STATIC", L"", 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL );
    ok( hwnd != NULL, "CreateWindowExW failed\n" );
    if (!hwnd) { FreeLibrary( user32 ); return; }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane,
                              wcslen( RuntimeClass_Windows_UI_ApplicationSettings_AccountsSettingsPane ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IAccountsSettingsPaneInterop_test, (void **)&interop );
    WindowsDeleteString( str );
    ok( hr == S_OK && interop != NULL, "RoGetActivationFactory Interop failed: %#lx\n", hr );
    if (FAILED(hr) || !interop)
    {
        fn_destroy_window( hwnd );
        FreeLibrary( user32 );
        return;
    }

    hr = interop->lpVtbl->GetForWindow( interop, hwnd, &IID_IAccountsSettingsPane, (void **)&pane1 );
    ok( hr == S_OK && pane1 != NULL, "GetForWindow 1 failed: %#lx\n", hr );
    hr = interop->lpVtbl->GetForWindow( interop, hwnd, &IID_IAccountsSettingsPane, (void **)&pane2 );
    ok( hr == S_OK && pane2 == pane1, "GetForWindow should return per-HWND singleton\n" );
    if (pane2) IAccountsSettingsPane_Release( pane2 );

    hr = IAccountsSettingsPane_add_AccountCommandsRequested( pane1, &handler.iface, &token );
    ok( hr == S_OK && token.value != 0, "add_AccountCommandsRequested failed: %#lx\n", hr );

    memset( &ctx, 0, sizeof(ctx) );
    ctx.hwnd = hwnd;
    ctx.expected_pane = pane1;
    thread = CreateThread( NULL, 0, interop_worker_proc, &ctx, 0, NULL );
    ok( thread != NULL, "CreateThread failed\n" );
    if (thread)
    {
        ok( WaitForSingleObject( thread, 5000 ) == WAIT_OBJECT_0, "worker wait failed\n" );
        CloseHandle( thread );
    }

    ok( ctx.same_pane, "cross-thread GetForWindow returned different pane\n" );
    ok( ctx.hr_manage == S_OK && ctx.manage_status == Completed,
        "ShowManageAccountsForWindowAsync got hr %#lx status %d\n", ctx.hr_manage, ctx.manage_status );
    ok( ctx.hr_add == S_OK && ctx.add_status == Completed,
        "ShowAddAccountForWindowAsync got hr %#lx status %d\n", ctx.hr_add, ctx.add_status );
    ok( handler.called == 2, "expected handler called twice cross-thread, got %d\n", handler.called );

    IAccountsSettingsPane_remove_AccountCommandsRequested( pane1, token );
    IAccountsSettingsPane_Release( pane1 );
    interop->lpVtbl->Release( interop );
    fn_destroy_window( hwnd );
    FreeLibrary( user32 );
}

START_TEST(accountscontrol)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );
    test_accounts_settings_pane();
    test_accounts_settings_pane_interop();
    test_commands();
    RoUninitialize();
}
