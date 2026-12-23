/*
 * Copyright (C) 2024 Mohamad Al-Jaf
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

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Security_Authentication_OnlineId
#include "windows.security.authentication.onlineid.h"

#include "wine/test.h"

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    IUnknown_Release( unk );
}

static void test_AuthenticatorStatics(void)
{
    static const WCHAR *authenticator_statics_name = L"Windows.Security.Authentication.OnlineId.OnlineIdSystemAuthenticator";
    IOnlineIdSystemAuthenticatorForUser *authenticator_for_user = (void *)0xdeadbeef;
    IOnlineIdSystemAuthenticatorStatics *authenticator_statics = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( authenticator_statics_name, wcslen( authenticator_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( authenticator_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_IOnlineIdSystemAuthenticatorStatics, (void **)&authenticator_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IOnlineIdSystemAuthenticatorStatics_get_Default( authenticator_statics, NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    hr = IOnlineIdSystemAuthenticatorStatics_get_Default( authenticator_statics, &authenticator_for_user );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( authenticator_for_user, &IID_IAgileObject );

    {
        GUID app_id = { 0x11223344, 0x5566, 0x7788, { 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x00 } };
        GUID got_id = { 0 };
        IOnlineIdServiceTicketRequestFactory *req_factory = NULL;
        IOnlineIdServiceTicketRequest *req = NULL;
        IAsyncOperation_OnlineIdSystemTicketResult *op = NULL;
        IOnlineIdSystemTicketResult *res = NULL;
        IOnlineIdSystemIdentity *ident = (void *)0xdeadbeef;
        OnlineIdSystemTicketStatus st = OnlineIdSystemTicketStatus_Success;
        HRESULT ext_err = S_OK;
        HSTRING req_cls, svc, pol;

        hr = IOnlineIdSystemAuthenticatorForUser_put_ApplicationId( authenticator_for_user, app_id );
        ok( hr == S_OK, "put_ApplicationId got hr %#lx.\n", hr );
        hr = IOnlineIdSystemAuthenticatorForUser_get_ApplicationId( authenticator_for_user, &got_id );
        ok( hr == S_OK && IsEqualGUID( &app_id, &got_id ), "get_ApplicationId got hr %#lx.\n", hr );

        WindowsCreateString( L"Windows.Security.Authentication.OnlineId.OnlineIdServiceTicketRequest", 69, &req_cls );
        hr = RoGetActivationFactory( req_cls, &IID_IOnlineIdServiceTicketRequestFactory, (void **)&req_factory );
        WindowsDeleteString( req_cls );
        ok( hr == S_OK && req_factory != NULL, "got hr %#lx.\n", hr );

        WindowsCreateString( L"dcat.update.microsoft.com", 25, &svc );
        WindowsCreateString( L"MBI_SSL", 7, &pol );
        hr = IOnlineIdServiceTicketRequestFactory_CreateOnlineIdServiceTicketRequest( req_factory, svc, pol, &req );
        WindowsDeleteString( svc );
        WindowsDeleteString( pol );
        IOnlineIdServiceTicketRequestFactory_Release( req_factory );
        ok( hr == S_OK && req != NULL, "CreateOnlineIdServiceTicketRequest got hr %#lx.\n", hr );

        hr = IOnlineIdSystemAuthenticatorForUser_GetTicketAsync( authenticator_for_user, req, &op );
        ok( hr == S_OK && op != NULL, "GetTicketAsync got hr %#lx.\n", hr );
        hr = IAsyncOperation_OnlineIdSystemTicketResult_GetResults( op, &res );
        ok( hr == S_OK && res != NULL, "GetResults got hr %#lx.\n", hr );
        hr = IOnlineIdSystemTicketResult_get_Status( res, &st );
        ok( hr == S_OK && st == OnlineIdSystemTicketStatus_Error, "status got %d.\n", st );
        hr = IOnlineIdSystemTicketResult_get_ExtendedError( res, &ext_err );
        ok( hr == S_OK && ext_err == (HRESULT)0x80860006, "extended_error got %#lx.\n", ext_err );
        hr = IOnlineIdSystemTicketResult_get_Identity( res, &ident );
        ok( hr == S_OK && ident == NULL, "identity got %p.\n", ident );

        IOnlineIdSystemTicketResult_Release( res );
        IAsyncOperation_OnlineIdSystemTicketResult_Release( op );
        IOnlineIdServiceTicketRequest_Release( req );
    }

    IOnlineIdSystemAuthenticatorForUser_Release( authenticator_for_user );
    ref = IOnlineIdSystemAuthenticatorStatics_Release( authenticator_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_TicketStatics(void)
{
    static const WCHAR *ticket_statics_name = L"Windows.Security.Authentication.OnlineId.OnlineIdServiceTicketRequest";
    IOnlineIdServiceTicketRequest *ticket_statics = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( ticket_statics_name, wcslen( ticket_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( ticket_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_IOnlineIdServiceTicketRequestFactory, (void **)&ticket_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    {
        IOnlineIdServiceTicketRequestFactory *req_factory = (IOnlineIdServiceTicketRequestFactory *)ticket_statics;
        IOnlineIdServiceTicketRequest *req = NULL;
        HSTRING svc, pol, out;

        WindowsCreateString( L"purchase.mp.microsoft.com", 25, &svc );
        WindowsCreateString( L"MBI_SSL", 7, &pol );
        hr = IOnlineIdServiceTicketRequestFactory_CreateOnlineIdServiceTicketRequest( req_factory, svc, pol, &req );
        ok( hr == S_OK && req != NULL, "CreateOnlineIdServiceTicketRequest got %#lx.\n", hr );
        hr = IOnlineIdServiceTicketRequest_get_Service( req, &out );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"purchase.mp.microsoft.com" ),
            "get_Service mismatch.\n" );
        WindowsDeleteString( out );
        hr = IOnlineIdServiceTicketRequest_get_Policy( req, &out );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"MBI_SSL" ),
            "get_Policy mismatch.\n" );
        WindowsDeleteString( out );
        IOnlineIdServiceTicketRequest_Release( req );

        hr = IOnlineIdServiceTicketRequestFactory_CreateOnlineIdServiceTicketRequestAdvanced( req_factory, svc, &req );
        ok( hr == S_OK && req != NULL, "CreateOnlineIdServiceTicketRequestAdvanced got %#lx.\n", hr );
        hr = IOnlineIdServiceTicketRequest_get_Policy( req, &out );
        ok( hr == S_OK && WindowsIsStringEmpty( out ), "advanced get_Policy should be empty.\n" );
        WindowsDeleteString( out );
        IOnlineIdServiceTicketRequest_Release( req );

        WindowsDeleteString( svc );
        WindowsDeleteString( pol );
    }

    ref = IOnlineIdServiceTicketRequest_Release( ticket_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void reg_set_sz( HKEY hkey, const WCHAR *name, const WCHAR *val )
{
    RegSetValueExW( hkey, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen( val ) + 1) * sizeof(WCHAR)) );
}

static void test_PersistedOnlineIdTicket(void)
{
    static const WCHAR test_key_path[] = L"Software\\Wine\\WebAccountManager\\Accounts\\unit-test-onlineid-acct";
    static const WCHAR auth_cls[] = L"Windows.Security.Authentication.OnlineId.OnlineIdSystemAuthenticator";
    static const WCHAR req_cls[] = L"Windows.Security.Authentication.OnlineId.OnlineIdServiceTicketRequest";
    IActivationFactory *factory = NULL;
    IOnlineIdSystemAuthenticatorStatics *statics = NULL;
    IOnlineIdSystemAuthenticatorForUser *auth_user = NULL;
    IOnlineIdServiceTicketRequestFactory *req_factory = NULL;
    IOnlineIdServiceTicketRequest *req = NULL;
    IAsyncOperation_OnlineIdSystemTicketResult *op = NULL;
    IOnlineIdSystemTicketResult *res = NULL;
    IOnlineIdSystemIdentity *ident = NULL;
    IOnlineIdServiceTicket *ticket = NULL;
    OnlineIdSystemTicketStatus st = OnlineIdSystemTicketStatus_Error;
    ULONGLONG future_exp = 4102444800ULL;
    HSTRING cls, svc, pol, out;
    HKEY hkey = NULL;
    HRESULT hr;

    if (RegCreateKeyExW( HKEY_CURRENT_USER, test_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL ) != ERROR_SUCCESS)
        return;

    reg_set_sz( hkey, L"ProviderId", L"https://login.microsoft.com" );
    reg_set_sz( hkey, L"Authority", L"consumers" );
    reg_set_sz( hkey, L"AccountId", L"unit-test-onlineid-acct" );
    reg_set_sz( hkey, L"UserName", L"onlineid.tester@outlook.com" );
    reg_set_sz( hkey, L"CachedScope", L"service::www.microsoft.com::mbi_ssl" );
    reg_set_sz( hkey, L"CachedToken", L"EwAoA8l6BAAUonlineid_cached_ticket" );
    RegSetValueExW( hkey, L"CachedExpiresAt", 0, REG_QWORD, (const BYTE *)&future_exp, sizeof(future_exp) );
    RegCloseKey( hkey );

    WindowsCreateString( auth_cls, wcslen( auth_cls ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoGetActivationFactory auth_cls got %#lx.\n", hr );
    if (hr != S_OK) goto cleanup;

    hr = IActivationFactory_QueryInterface( factory, &IID_IOnlineIdSystemAuthenticatorStatics, (void **)&statics );
    ok( hr == S_OK, "QI statics got %#lx.\n", hr );
    hr = IOnlineIdSystemAuthenticatorStatics_get_Default( statics, &auth_user );
    ok( hr == S_OK && auth_user != NULL, "get_Default got %#lx.\n", hr );

    WindowsCreateString( req_cls, wcslen( req_cls ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IOnlineIdServiceTicketRequestFactory, (void **)&req_factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK && req_factory != NULL, "req factory got %#lx.\n", hr );

    WindowsCreateString( L"www.microsoft.com", 17, &svc );
    WindowsCreateString( L"mbi_ssl", 7, &pol );
    hr = IOnlineIdServiceTicketRequestFactory_CreateOnlineIdServiceTicketRequest( req_factory, svc, pol, &req );
    WindowsDeleteString( svc );
    WindowsDeleteString( pol );
    IOnlineIdServiceTicketRequestFactory_Release( req_factory );
    ok( hr == S_OK && req != NULL, "CreateOnlineIdServiceTicketRequest got %#lx.\n", hr );

    hr = IOnlineIdSystemAuthenticatorForUser_GetTicketAsync( auth_user, req, &op );
    ok( hr == S_OK && op != NULL, "GetTicketAsync got %#lx.\n", hr );
    hr = IAsyncOperation_OnlineIdSystemTicketResult_GetResults( op, &res );
    IAsyncOperation_OnlineIdSystemTicketResult_Release( op );
    ok( hr == S_OK && res != NULL, "GetResults got %#lx.\n", hr );

    hr = IOnlineIdSystemTicketResult_get_Status( res, &st );
    ok( hr == S_OK && st == OnlineIdSystemTicketStatus_Success, "cached ticket status got %d.\n", st );
    hr = IOnlineIdSystemTicketResult_get_Identity( res, &ident );
    ok( hr == S_OK && ident != NULL, "cached ticket identity got %#lx, %p.\n", hr, ident );
    if (ident)
    {
        hr = IOnlineIdSystemIdentity_get_Id( ident, &out );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"unit-test-onlineid-acct" ),
            "identity Id mismatch.\n" );
        WindowsDeleteString( out );

        hr = IOnlineIdSystemIdentity_get_Ticket( ident, &ticket );
        ok( hr == S_OK && ticket != NULL, "get_Ticket got %#lx, %p.\n", hr, ticket );
        if (ticket)
        {
            hr = IOnlineIdServiceTicket_get_Value( ticket, &out );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"EwAoA8l6BAAUonlineid_cached_ticket" ),
                "ticket Value mismatch.\n" );
            WindowsDeleteString( out );
            IOnlineIdServiceTicket_Release( ticket );
        }
        IOnlineIdSystemIdentity_Release( ident );
    }

    IOnlineIdSystemTicketResult_Release( res );
    IOnlineIdServiceTicketRequest_Release( req );
    IOnlineIdSystemAuthenticatorForUser_Release( auth_user );
    IOnlineIdSystemAuthenticatorStatics_Release( statics );
    IActivationFactory_Release( factory );

cleanup:
    RegDeleteKeyW( HKEY_CURRENT_USER, test_key_path );
}

START_TEST(onlineid)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_AuthenticatorStatics();
    test_TicketStatics();
    test_PersistedOnlineIdTicket();

    RoUninitialize();
}
