/*
 * Unit tests for windows.security.authentication.web.core.dll
 *
 * Copyright (C) 2026 Kombucha Contributors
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
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"
#define WIDL_using_Windows_Security_Authentication_Web_Core
#include "windows.security.authentication.web.core.h"

#include "wine/test.h"

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk = NULL;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    if (unk) IUnknown_Release( unk );
}

static HSTRING make_hstr( const WCHAR *s )
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString( s, wcslen( s ), &h );
    ok( hr == S_OK, "WindowsCreateString failed %#lx\n", hr );
    return h;
}

static void test_WebAuthenticationCoreManager( void )
{
    IActivationFactory *factory = NULL;
    IWebAuthenticationCoreManagerStatics *s1 = NULL;
    IWebAuthenticationCoreManagerStatics2 *s2 = NULL;
    IWebAuthenticationCoreManagerStatics3 *s3 = NULL;
    IWebAuthenticationCoreManagerStatics4 *s4 = NULL;
    IAsyncOperation_WebAccountProvider *prov_op = NULL;
    IWebAccountProvider *provider = NULL;
    IWebAccountProvider2 *provider2 = NULL;
    IWebAccountProvider4 *provider4 = NULL;
    IAsyncOperation_FindAllAccountsResult *find_all_op = NULL;
    IFindAllAccountsResult *find_all_res = NULL;
    IVectorView_WebAccount *accounts = NULL;
    IAsyncOperation_WebAccount *find_acct_op = NULL;
    IWebAccount *account = (void *)0xdeadbeef;
    IWebTokenRequestFactory *req_factory = NULL;
    IWebTokenRequest *req = NULL;
    IWebTokenRequest2 *req2 = NULL;
    IWebTokenRequest3 *req3 = NULL;
    IMap_HSTRING_HSTRING *props = NULL;
    IAsyncOperation_WebTokenRequestResult *tok_op = NULL;
    IWebTokenRequestResult *tok_res = NULL;
    IVectorView_WebTokenResponse *resps = NULL;
    IAsyncAction *inv_op = NULL;
    IWebAccountMonitor *monitor = NULL;
    IWebAccountMonitor2 *monitor2 = NULL;
    HSTRING cls, pid, auth, scope, cid, key, val, out;
    FindAllWebAccountsStatus fa_status;
    WebTokenRequestStatus tr_status;
    UINT32 count = 99;
    boolean bval = FALSE;
    HRESULT hr;

    cls = make_hstr( L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager" );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "WebAuthenticationCoreManager not registered, skipping tests.\n" );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics, (void **)&s1 );
    ok( hr == S_OK, "QI Statics1 got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics2, (void **)&s2 );
    ok( hr == S_OK, "QI Statics2 got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics3, (void **)&s3 );
    ok( hr == S_OK, "QI Statics3 got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics4, (void **)&s4 );
    ok( hr == S_OK, "QI Statics4 got %#lx\n", hr );

    /* 1. Built-in MSA consumers provider lookup */
    pid = make_hstr( L"https://login.microsoft.com" );
    auth = make_hstr( L"consumers" );
    hr = IWebAuthenticationCoreManagerStatics_FindAccountProviderWithAuthorityAsync( s1, pid, auth, &prov_op );
    ok( hr == S_OK && prov_op != NULL, "FindAccountProviderWithAuthorityAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebAccountProvider_GetResults( prov_op, &provider );
    ok( hr == S_OK && provider != NULL, "GetResults provider got %#lx, %p\n", hr, provider );
    IAsyncOperation_WebAccountProvider_Release( prov_op );

    hr = IWebAccountProvider_get_Id( provider, &out );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"https://login.microsoft.com" ),
        "provider Id mismatch\n" );
    WindowsDeleteString( out );

    hr = IWebAccountProvider_QueryInterface( provider, &IID_IWebAccountProvider2, (void **)&provider2 );
    ok( hr == S_OK, "QI provider2 got %#lx\n", hr );
    hr = IWebAccountProvider2_get_Authority( provider2, &out );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"consumers" ),
        "provider Authority mismatch\n" );
    WindowsDeleteString( out );
    IWebAccountProvider2_Release( provider2 );

    hr = IWebAccountProvider_QueryInterface( provider, &IID_IWebAccountProvider4, (void **)&provider4 );
    ok( hr == S_OK, "QI provider4 got %#lx\n", hr );
    hr = IWebAccountProvider4_get_IsSystemProvider( provider4, &bval );
    ok( hr == S_OK && bval == TRUE, "IsSystemProvider got %#lx, %d\n", hr, bval );
    IWebAccountProvider4_Release( provider4 );
    WindowsDeleteString( auth );

    /* 2. Organizations provider via Statics4 */
    auth = make_hstr( L"organizations" );
    hr = IWebAuthenticationCoreManagerStatics4_FindSystemAccountProviderWithAuthorityAsync( s4, pid, auth, &prov_op );
    ok( hr == S_OK && prov_op != NULL, "FindSystemAccountProviderWithAuthorityAsync got %#lx\n", hr );
    {
        IWebAccountProvider *org_prov = NULL;
        hr = IAsyncOperation_WebAccountProvider_GetResults( prov_op, &org_prov );
        ok( hr == S_OK && org_prov != NULL, "GetResults org provider got %#lx\n", hr );
        if (org_prov)
        {
            hr = IWebAccountProvider_QueryInterface( org_prov, &IID_IWebAccountProvider2, (void **)&provider2 );
            ok( hr == S_OK, "QI org provider2 got %#lx\n", hr );
            hr = IWebAccountProvider2_get_Authority( provider2, &out );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"organizations" ),
                "org Authority mismatch\n" );
            WindowsDeleteString( out );
            IWebAccountProvider2_Release( provider2 );
            IWebAccountProvider_Release( org_prov );
        }
    }
    IAsyncOperation_WebAccountProvider_Release( prov_op );
    WindowsDeleteString( auth );
    WindowsDeleteString( pid );

    /* 3. Unknown provider returns NULL cleanly */
    pid = make_hstr( L"https://unknown.example.invalid" );
    hr = IWebAuthenticationCoreManagerStatics_FindAccountProviderAsync( s1, pid, &prov_op );
    ok( hr == S_OK && prov_op != NULL, "FindAccountProviderAsync unknown got %#lx\n", hr );
    {
        IWebAccountProvider *unk_prov = (void *)0xdeadbeef;
        hr = IAsyncOperation_WebAccountProvider_GetResults( prov_op, &unk_prov );
        ok( hr == S_OK && unk_prov == NULL, "unknown provider got %#lx, %p\n", hr, unk_prov );
    }
    IAsyncOperation_WebAccountProvider_Release( prov_op );
    WindowsDeleteString( pid );

    /* 4. FindAllAccountsAsync returns Success + empty vector */
    hr = IWebAuthenticationCoreManagerStatics4_FindAllAccountsAsync( s4, provider, &find_all_op );
    ok( hr == S_OK && find_all_op != NULL, "FindAllAccountsAsync got %#lx\n", hr );
    hr = IAsyncOperation_FindAllAccountsResult_GetResults( find_all_op, &find_all_res );
    ok( hr == S_OK && find_all_res != NULL, "FindAllAccountsResult got %#lx\n", hr );
    IAsyncOperation_FindAllAccountsResult_Release( find_all_op );

    hr = IFindAllAccountsResult_get_Status( find_all_res, &fa_status );
    ok( hr == S_OK && fa_status == FindAllWebAccountsStatus_Success, "FindAll status got %d\n", fa_status );
    hr = IFindAllAccountsResult_get_Accounts( find_all_res, &accounts );
    ok( hr == S_OK && accounts != NULL, "get_Accounts got %#lx\n", hr );
    hr = IVectorView_WebAccount_get_Size( accounts, &count );
    ok( hr == S_OK && count == 0, "accounts size got %u\n", count );
    IVectorView_WebAccount_Release( accounts );
    IFindAllAccountsResult_Release( find_all_res );

    /* 5. FindAccountAsync returns NULL when not signed in */
    cid = make_hstr( L"nonexistent-id" );
    hr = IWebAuthenticationCoreManagerStatics_FindAccountAsync( s1, provider, cid, &find_acct_op );
    WindowsDeleteString( cid );
    ok( hr == S_OK && find_acct_op != NULL, "FindAccountAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebAccount_GetResults( find_acct_op, &account );
    ok( hr == S_OK && account == NULL, "FindAccountAsync result got %#lx, %p\n", hr, account );
    IAsyncOperation_WebAccount_Release( find_acct_op );

    /* 6. WebTokenRequest creation, properties, correlation ID, and GetTokenSilentlyAsync */
    cls = make_hstr( L"Windows.Security.Authentication.Web.Core.WebTokenRequest" );
    hr = RoGetActivationFactory( cls, &IID_IWebTokenRequestFactory, (void **)&req_factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK && req_factory != NULL, "WebTokenRequest factory got %#lx\n", hr );

    scope = make_hstr( L"service::dcat.update.microsoft.com::MBI_SSL" );
    cid = make_hstr( L"store-client" );
    hr = IWebTokenRequestFactory_Create( req_factory, provider, scope, cid, &req );
    ok( hr == S_OK && req != NULL, "WebTokenRequest.Create got %#lx\n", hr );
    WindowsDeleteString( scope );
    WindowsDeleteString( cid );
    IWebTokenRequestFactory_Release( req_factory );

    hr = IWebTokenRequest_get_Properties( req, &props );
    ok( hr == S_OK && props != NULL, "get_Properties got %#lx\n", hr );
    key = make_hstr( L"resource" );
    val = make_hstr( L"https://store.microsoft.com" );
    hr = IMap_HSTRING_HSTRING_Insert( props, key, val, &bval );
    ok( hr == S_OK && !bval, "Insert property got %#lx, %d\n", hr, bval );
    hr = IMap_HSTRING_HSTRING_Lookup( props, key, &out );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"https://store.microsoft.com" ),
        "Lookup property mismatch\n" );
    WindowsDeleteString( out );
    WindowsDeleteString( key );
    WindowsDeleteString( val );
    IMap_HSTRING_HSTRING_Release( props );

    hr = IWebTokenRequest_QueryInterface( req, &IID_IWebTokenRequest2, (void **)&req2 );
    ok( hr == S_OK, "QI IWebTokenRequest2 got %#lx\n", hr );
    hr = IWebTokenRequest2_get_AppProperties( req2, &props );
    ok( hr == S_OK && props != NULL, "get_AppProperties got %#lx\n", hr );
    IMap_HSTRING_HSTRING_Release( props );
    IWebTokenRequest2_Release( req2 );

    hr = IWebTokenRequest_QueryInterface( req, &IID_IWebTokenRequest3, (void **)&req3 );
    ok( hr == S_OK, "QI IWebTokenRequest3 got %#lx\n", hr );
    val = make_hstr( L"corr-1234" );
    hr = IWebTokenRequest3_put_CorrelationId( req3, val );
    ok( hr == S_OK, "put_CorrelationId got %#lx\n", hr );
    hr = IWebTokenRequest3_get_CorrelationId( req3, &out );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"corr-1234" ),
        "CorrelationId mismatch\n" );
    WindowsDeleteString( out );
    WindowsDeleteString( val );
    IWebTokenRequest3_Release( req3 );

    hr = IWebAuthenticationCoreManagerStatics_GetTokenSilentlyAsync( s1, req, &tok_op );
    ok( hr == S_OK && tok_op != NULL, "GetTokenSilentlyAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebTokenRequestResult_GetResults( tok_op, &tok_res );
    ok( hr == S_OK && tok_res != NULL, "GetTokenSilentlyAsync result got %#lx\n", hr );
    IAsyncOperation_WebTokenRequestResult_Release( tok_op );

    hr = IWebTokenRequestResult_get_ResponseStatus( tok_res, &tr_status );
    ok( hr == S_OK && tr_status == WebTokenRequestStatus_UserInteractionRequired,
        "GetTokenSilentlyAsync status got %d\n", tr_status );
    hr = IWebTokenRequestResult_get_ResponseData( tok_res, &resps );
    ok( hr == S_OK && resps != NULL, "get_ResponseData got %#lx\n", hr );
    hr = IVectorView_WebTokenResponse_get_Size( resps, &count );
    ok( hr == S_OK && count == 0, "ResponseData size got %u\n", count );
    IVectorView_WebTokenResponse_Release( resps );
    hr = IWebTokenRequestResult_InvalidateCacheAsync( tok_res, &inv_op );
    ok( hr == S_OK && inv_op != NULL, "InvalidateCacheAsync got %#lx\n", hr );
    hr = IAsyncAction_GetResults( inv_op );
    ok( hr == S_OK, "InvalidateCacheAsync GetResults got %#lx\n", hr );
    IAsyncAction_Release( inv_op );
    IWebTokenRequestResult_Release( tok_res );

    /* 7. CreateWebAccountMonitor */
    hr = IWebAuthenticationCoreManagerStatics3_CreateWebAccountMonitor( s3, NULL, &monitor );
    ok( hr == S_OK && monitor != NULL, "CreateWebAccountMonitor got %#lx\n", hr );
    hr = IWebAccountMonitor_QueryInterface( monitor, &IID_IWebAccountMonitor2, (void **)&monitor2 );
    ok( hr == S_OK && monitor2 != NULL, "QI monitor2 got %#lx\n", hr );
    IWebAccountMonitor2_Release( monitor2 );
    IWebAccountMonitor_Release( monitor );

    IWebTokenRequest_Release( req );
    IWebAccountProvider_Release( provider );
    IWebAuthenticationCoreManagerStatics4_Release( s4 );
    IWebAuthenticationCoreManagerStatics3_Release( s3 );
    IWebAuthenticationCoreManagerStatics2_Release( s2 );
    IWebAuthenticationCoreManagerStatics_Release( s1 );
    IActivationFactory_Release( factory );
}

static void reg_set_sz( HKEY hkey, const WCHAR *name, const WCHAR *val )
{
    RegSetValueExW( hkey, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen( val ) + 1) * sizeof(WCHAR)) );
}

static void test_PersistedAccountAndSignOut( void )
{
    static const WCHAR test_key_path[] = L"Software\\Wine\\WebAccountManager\\Accounts\\unit-test-msa-id";
    static const WCHAR test_scope[] = L"service::www.microsoft.com::mbi_ssl";
    static const WCHAR test_token[] = L"EwAoA8l6BAAUunit_test_cached_token";
    IActivationFactory *factory = NULL;
    IWebAuthenticationCoreManagerStatics *s1 = NULL;
    IWebAuthenticationCoreManagerStatics4 *s4 = NULL;
    IAsyncOperation_WebAccountProvider *prov_op = NULL;
    IWebAccountProvider *provider = NULL;
    IAsyncOperation_WebAccount *find_op = NULL;
    IWebAccount *account = NULL;
    IWebAccount2 *account2 = NULL;
    IAsyncOperation_FindAllAccountsResult *find_all_op = NULL;
    IFindAllAccountsResult *find_all_res = NULL;
    IVectorView_WebAccount *accounts = NULL;
    IWebTokenRequestFactory *req_factory = NULL;
    IWebTokenRequest *req = NULL;
    IAsyncOperation_WebTokenRequestResult *tok_op = NULL;
    IWebTokenRequestResult *tok_res = NULL;
    IVectorView_WebTokenResponse *resps = NULL;
    IWebTokenResponse *resp = NULL;
    IMapView_HSTRING_HSTRING *acct_props = NULL;
    IAsyncAction *signout_op = NULL;
    WebAccountState state = WebAccountState_None;
    WebTokenRequestStatus tr_status = WebTokenRequestStatus_ProviderError;
    ULONGLONG future_exp = 4102444800ULL; /* year 2100 */
    HSTRING cls, pid, auth, id_h, scope, cid, out, key;
    UINT32 count = 0;
    HKEY hkey = NULL;
    LSTATUS st;
    HRESULT hr;

    st = RegCreateKeyExW( HKEY_CURRENT_USER, test_key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL );
    ok( st == ERROR_SUCCESS, "RegCreateKeyExW failed %ld\n", st );
    if (st != ERROR_SUCCESS) return;

    reg_set_sz( hkey, L"ProviderId", L"https://login.microsoft.com" );
    reg_set_sz( hkey, L"Authority", L"consumers" );
    reg_set_sz( hkey, L"AccountId", L"unit-test-msa-id" );
    reg_set_sz( hkey, L"UserName", L"unit.tester@outlook.com" );
    reg_set_sz( hkey, L"DisplayName", L"Unit Tester" );
    reg_set_sz( hkey, L"ClientId", L"0000000048093EE3" );
    reg_set_sz( hkey, L"RefreshToken", L"M.C500_unit_test_refresh" );
    reg_set_sz( hkey, L"CachedScope", test_scope );
    reg_set_sz( hkey, L"CachedToken", test_token );
    RegSetValueExW( hkey, L"CachedExpiresAt", 0, REG_QWORD, (const BYTE *)&future_exp, sizeof(future_exp) );
    RegCloseKey( hkey );

    cls = make_hstr( L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager" );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    if (hr != S_OK) goto cleanup;

    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics, (void **)&s1 );
    ok( hr == S_OK, "QI s1 got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerStatics4, (void **)&s4 );
    ok( hr == S_OK, "QI s4 got %#lx\n", hr );

    pid = make_hstr( L"https://login.microsoft.com" );
    auth = make_hstr( L"consumers" );
    hr = IWebAuthenticationCoreManagerStatics_FindAccountProviderWithAuthorityAsync( s1, pid, auth, &prov_op );
    WindowsDeleteString( pid );
    WindowsDeleteString( auth );
    ok( hr == S_OK && prov_op != NULL, "FindAccountProviderWithAuthorityAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebAccountProvider_GetResults( prov_op, &provider );
    IAsyncOperation_WebAccountProvider_Release( prov_op );
    ok( hr == S_OK && provider != NULL, "GetResults provider got %#lx\n", hr );

    /* FindAccountAsync locates persisted account */
    id_h = make_hstr( L"unit-test-msa-id" );
    hr = IWebAuthenticationCoreManagerStatics_FindAccountAsync( s1, provider, id_h, &find_op );
    WindowsDeleteString( id_h );
    ok( hr == S_OK && find_op != NULL, "FindAccountAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebAccount_GetResults( find_op, &account );
    IAsyncOperation_WebAccount_Release( find_op );
    ok( hr == S_OK && account != NULL, "FindAccountAsync result got %#lx, %p\n", hr, account );

    if (account)
    {
        hr = IWebAccount_get_UserName( account, &out );
        ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"unit.tester@outlook.com" ),
            "UserName mismatch\n" );
        WindowsDeleteString( out );

        hr = IWebAccount_get_State( account, &state );
        ok( hr == S_OK && state == WebAccountState_Connected, "State got %d\n", state );

        hr = IWebAccount_QueryInterface( account, &IID_IWebAccount2, (void **)&account2 );
        ok( hr == S_OK && account2 != NULL, "QI IWebAccount2 got %#lx\n", hr );
        if (account2)
        {
            hr = IWebAccount2_get_Id( account2, &out );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"unit-test-msa-id" ),
                "Id mismatch\n" );
            WindowsDeleteString( out );

            hr = IWebAccount2_get_Properties( account2, &acct_props );
            ok( hr == S_OK && acct_props != NULL, "get_Properties got %#lx\n", hr );
            if (acct_props)
            {
                key = make_hstr( L"DisplayName" );
                hr = IMapView_HSTRING_HSTRING_Lookup( acct_props, key, &out );
                WindowsDeleteString( key );
                ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), L"Unit Tester" ),
                    "DisplayName property mismatch\n" );
                WindowsDeleteString( out );
                IMapView_HSTRING_HSTRING_Release( acct_props );
            }
        }
    }

    /* FindAllAccountsAsync includes persisted account */
    hr = IWebAuthenticationCoreManagerStatics4_FindAllAccountsAsync( s4, provider, &find_all_op );
    ok( hr == S_OK && find_all_op != NULL, "FindAllAccountsAsync got %#lx\n", hr );
    hr = IAsyncOperation_FindAllAccountsResult_GetResults( find_all_op, &find_all_res );
    IAsyncOperation_FindAllAccountsResult_Release( find_all_op );
    ok( hr == S_OK && find_all_res != NULL, "FindAllAccountsResult got %#lx\n", hr );
    hr = IFindAllAccountsResult_get_Accounts( find_all_res, &accounts );
    ok( hr == S_OK && accounts != NULL, "get_Accounts got %#lx\n", hr );
    hr = IVectorView_WebAccount_get_Size( accounts, &count );
    ok( hr == S_OK && count >= 1, "FindAllAccounts size got %u\n", count );
    IVectorView_WebAccount_Release( accounts );
    IFindAllAccountsResult_Release( find_all_res );

    /* GetTokenSilentlyAsync returns cached valid token immediately */
    cls = make_hstr( L"Windows.Security.Authentication.Web.Core.WebTokenRequest" );
    hr = RoGetActivationFactory( cls, &IID_IWebTokenRequestFactory, (void **)&req_factory );
    WindowsDeleteString( cls );
    ok( hr == S_OK && req_factory != NULL, "WebTokenRequest factory got %#lx\n", hr );
    scope = make_hstr( test_scope );
    cid = make_hstr( L"{d6d5a677-0872-4ab0-9442-bb792fce85c5}" );
    hr = IWebTokenRequestFactory_Create( req_factory, provider, scope, cid, &req );
    WindowsDeleteString( scope );
    WindowsDeleteString( cid );
    IWebTokenRequestFactory_Release( req_factory );
    ok( hr == S_OK && req != NULL, "WebTokenRequest.Create got %#lx\n", hr );

    hr = IWebAuthenticationCoreManagerStatics_GetTokenSilentlyAsync( s1, req, &tok_op );
    ok( hr == S_OK && tok_op != NULL, "GetTokenSilentlyAsync got %#lx\n", hr );
    hr = IAsyncOperation_WebTokenRequestResult_GetResults( tok_op, &tok_res );
    IAsyncOperation_WebTokenRequestResult_Release( tok_op );
    ok( hr == S_OK && tok_res != NULL, "GetTokenSilentlyAsync GetResults got %#lx\n", hr );
    hr = IWebTokenRequestResult_get_ResponseStatus( tok_res, &tr_status );
    ok( hr == S_OK && tr_status == WebTokenRequestStatus_Success, "silent status got %d\n", tr_status );
    hr = IWebTokenRequestResult_get_ResponseData( tok_res, &resps );
    ok( hr == S_OK && resps != NULL, "ResponseData got %#lx\n", hr );
    hr = IVectorView_WebTokenResponse_get_Size( resps, &count );
    ok( hr == S_OK && count == 1, "ResponseData count got %u\n", count );
    if (count == 1)
    {
        hr = IVectorView_WebTokenResponse_GetAt( resps, 0, &resp );
        ok( hr == S_OK && resp != NULL, "GetAt(0) got %#lx\n", hr );
        if (resp)
        {
            IWebAccount *resp_acct = NULL;
            hr = IWebTokenResponse_get_Token( resp, &out );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out, NULL ), test_token ),
                "cached token mismatch\n" );
            WindowsDeleteString( out );
            hr = IWebTokenResponse_get_WebAccount( resp, &resp_acct );
            ok( hr == S_OK && resp_acct != NULL, "Response WebAccount got %#lx, %p\n", hr, resp_acct );
            if (resp_acct) IWebAccount_Release( resp_acct );
            IWebTokenResponse_Release( resp );
        }
    }
    IVectorView_WebTokenResponse_Release( resps );
    IWebTokenRequestResult_Release( tok_res );
    IWebTokenRequest_Release( req );

    /* SignOutAsync deletes persisted account from HKCU */
    if (account2)
    {
        IWebAccount *after = (void *)0xdeadbeef;
        hr = IWebAccount2_SignOutAsync( account2, &signout_op );
        ok( hr == S_OK && signout_op != NULL, "SignOutAsync got %#lx\n", hr );
        if (signout_op)
        {
            hr = IAsyncAction_GetResults( signout_op );
            ok( hr == S_OK, "SignOutAsync GetResults got %#lx\n", hr );
            IAsyncAction_Release( signout_op );
        }

        id_h = make_hstr( L"unit-test-msa-id" );
        hr = IWebAuthenticationCoreManagerStatics_FindAccountAsync( s1, provider, id_h, &find_op );
        WindowsDeleteString( id_h );
        ok( hr == S_OK && find_op != NULL, "FindAccountAsync after signout got %#lx\n", hr );
        hr = IAsyncOperation_WebAccount_GetResults( find_op, &after );
        IAsyncOperation_WebAccount_Release( find_op );
        ok( hr == S_OK && after == NULL, "account still present after signout: %p\n", after );
        if (after && after != (void *)0xdeadbeef) IWebAccount_Release( after );
        IWebAccount2_Release( account2 );
    }

    if (account) IWebAccount_Release( account );
    IWebAccountProvider_Release( provider );
    IWebAuthenticationCoreManagerStatics4_Release( s4 );
    IWebAuthenticationCoreManagerStatics_Release( s1 );
    IActivationFactory_Release( factory );

cleanup:
    RegDeleteKeyW( HKEY_CURRENT_USER, test_key_path );
}

static const IID IID_IWebAuthenticationCoreManagerInterop_test =
{
    0xf4b8e804, 0x811e, 0x4436, { 0xb6, 0x9c, 0x44, 0xcb, 0x67, 0xb7, 0x20, 0x84 }
};

typedef struct test_IWebAuthenticationCoreManagerInterop test_IWebAuthenticationCoreManagerInterop;
struct test_IWebAuthenticationCoreManagerInteropVtbl
{
    HRESULT (WINAPI *QueryInterface)( test_IWebAuthenticationCoreManagerInterop *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( test_IWebAuthenticationCoreManagerInterop * );
    ULONG (WINAPI *Release)( test_IWebAuthenticationCoreManagerInterop * );
    HRESULT (WINAPI *GetIids)( test_IWebAuthenticationCoreManagerInterop *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( test_IWebAuthenticationCoreManagerInterop *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( test_IWebAuthenticationCoreManagerInterop *, TrustLevel * );
    HRESULT (WINAPI *RequestTokenForWindowAsync)( test_IWebAuthenticationCoreManagerInterop *, HWND, IInspectable *, REFIID, void ** );
    HRESULT (WINAPI *RequestTokenWithWebAccountForWindowAsync)( test_IWebAuthenticationCoreManagerInterop *, HWND, IInspectable *, IInspectable *, REFIID, void ** );
};
struct test_IWebAuthenticationCoreManagerInterop
{
    const struct test_IWebAuthenticationCoreManagerInteropVtbl *lpVtbl;
};

static void test_WebAuthenticationCoreManagerInterop( void )
{
    IActivationFactory *factory = NULL;
    test_IWebAuthenticationCoreManagerInterop *interop = NULL;
    IAsyncOperation_WebTokenRequestResult *op = (void *)0xdeadbeef;
    HSTRING cls;
    HRESULT hr;

    cls = make_hstr( L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager" );
    hr = RoGetActivationFactory( cls, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( cls );
    if (hr != S_OK) return;

    hr = IActivationFactory_QueryInterface( factory, &IID_IWebAuthenticationCoreManagerInterop_test, (void **)&interop );
    ok( hr == S_OK && interop != NULL, "QI IWebAuthenticationCoreManagerInterop got %#lx\n", hr );
    if (interop)
    {
        hr = interop->lpVtbl->RequestTokenForWindowAsync( interop, NULL, NULL,
                                                          &IID_IAsyncOperation_WebTokenRequestResult, NULL );
        ok( hr == E_POINTER, "RequestTokenForWindowAsync NULL out got %#lx\n", hr );

        hr = interop->lpVtbl->RequestTokenForWindowAsync( interop, NULL, NULL,
                                                          &IID_IAsyncOperation_WebTokenRequestResult, (void **)&op );
        ok( hr == E_INVALIDARG && op == NULL, "RequestTokenForWindowAsync NULL req got %#lx, %p\n", hr, op );

        op = (void *)0xdeadbeef;
        hr = interop->lpVtbl->RequestTokenWithWebAccountForWindowAsync( interop, NULL, NULL, NULL,
                                                                        &IID_IAsyncOperation_WebTokenRequestResult, NULL );
        ok( hr == E_POINTER, "RequestTokenWithWebAccountForWindowAsync NULL out got %#lx\n", hr );

        hr = interop->lpVtbl->RequestTokenWithWebAccountForWindowAsync( interop, NULL, NULL, NULL,
                                                                        &IID_IAsyncOperation_WebTokenRequestResult, (void **)&op );
        ok( hr == E_INVALIDARG && op == NULL, "RequestTokenWithWebAccountForWindowAsync NULL req got %#lx, %p\n", hr, op );

        interop->lpVtbl->Release( interop );
    }

    IActivationFactory_Release( factory );
}

START_TEST(webcore)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed %#lx\n", hr );
    test_WebAuthenticationCoreManager();
    test_PersistedAccountAndSignOut();
    test_WebAuthenticationCoreManagerInterop();
    RoUninitialize();
}
