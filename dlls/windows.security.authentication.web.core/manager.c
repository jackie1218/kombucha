/*
 * WinRT Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager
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

#include <stdio.h>
#include "private.h"
#include "winuser.h"
#include "wingdi.h"
#include "shellapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webcore);

#define WEBCORE_EDIT_CODE_ID     3001
#define WEBCORE_BTN_OPEN_ID      3002
#define WEBCORE_BTN_COPY_ID      3003
#define WEBCORE_BTN_RETRY_ID     3004
#define WEBCORE_BTN_CANCEL_ID    3005

#define WM_WEBCORE_CODE_READY    (WM_APP + 1)
#define WM_WEBCORE_AUTH_SUCCESS  (WM_APP + 2)
#define WM_WEBCORE_AUTH_CANCEL   (WM_APP + 3)
#define WM_WEBCORE_AUTH_ERROR    (WM_APP + 4)

/* =====================================================================
 * System WebAccountProvider returned by FindAccountProvider* / FindSystemAccountProvider*
 * ===================================================================== */
struct system_provider
{
    IWebAccountProvider IWebAccountProvider_iface;
    IWebAccountProvider2 IWebAccountProvider2_iface;
    IWebAccountProvider3 IWebAccountProvider3_iface;
    IWebAccountProvider4 IWebAccountProvider4_iface;
    IUnknown *ftm;
    LONG ref;

    HSTRING id;
    HSTRING display_name;
    HSTRING display_purpose;
    HSTRING authority;
    IUser *user;
    boolean is_system_provider;
};

static inline struct system_provider *sp_from_1( IWebAccountProvider *i ) { return CONTAINING_RECORD( i, struct system_provider, IWebAccountProvider_iface ); }
static inline struct system_provider *sp_from_2( IWebAccountProvider2 *i ) { return CONTAINING_RECORD( i, struct system_provider, IWebAccountProvider2_iface ); }
static inline struct system_provider *sp_from_3( IWebAccountProvider3 *i ) { return CONTAINING_RECORD( i, struct system_provider, IWebAccountProvider3_iface ); }
static inline struct system_provider *sp_from_4( IWebAccountProvider4 *i ) { return CONTAINING_RECORD( i, struct system_provider, IWebAccountProvider4_iface ); }

static HRESULT WINAPI sp_QueryInterface( IWebAccountProvider *iface, REFIID iid, void **out )
{
    struct system_provider *impl = sp_from_1( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebAccountProvider ))
    {
        *out = &impl->IWebAccountProvider_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountProvider2 ))
    {
        *out = &impl->IWebAccountProvider2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountProvider3 ))
    {
        *out = &impl->IWebAccountProvider3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountProvider4 ))
    {
        *out = &impl->IWebAccountProvider4_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sp_AddRef( IWebAccountProvider *i ) { return InterlockedIncrement( &sp_from_1( i )->ref ); }
static ULONG WINAPI sp_Release( IWebAccountProvider *i )
{
    struct system_provider *impl = sp_from_1( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->id );
        WindowsDeleteString( impl->display_name );
        WindowsDeleteString( impl->display_purpose );
        WindowsDeleteString( impl->authority );
        if (impl->user) IUser_Release( impl->user );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI sp_GetIids( IWebAccountProvider *i, ULONG *c, IID **id )
{
    const IID list[] =
    {
        IID_IWebAccountProvider,
        IID_IWebAccountProvider2,
        IID_IWebAccountProvider3,
        IID_IWebAccountProvider4,
    };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI sp_GetRCN( IWebAccountProvider *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Credentials_WebAccountProvider;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI sp_GetTL( IWebAccountProvider *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sp_get_Id( IWebAccountProvider *i, HSTRING *v )
{
    if (!v) return E_POINTER;
    return webcore_dup_hstring_or_empty( sp_from_1( i )->id, v );
}

static HRESULT WINAPI sp_get_DisplayName( IWebAccountProvider *i, HSTRING *v )
{
    if (!v) return E_POINTER;
    return webcore_dup_hstring_or_empty( sp_from_1( i )->display_name, v );
}

static HRESULT WINAPI sp_get_IconUri( IWebAccountProvider *i, IUriRuntimeClass **v )
{
    if (!v) return E_POINTER;
    *v = NULL;
    return S_OK;
}

static const IWebAccountProviderVtbl sp_vtbl =
{
    sp_QueryInterface, sp_AddRef, sp_Release, sp_GetIids, sp_GetRCN, sp_GetTL,
    sp_get_Id, sp_get_DisplayName, sp_get_IconUri,
};

static HRESULT WINAPI sp2_QI( IWebAccountProvider2 *i, REFIID iid, void **o ) { return sp_QueryInterface( &sp_from_2( i )->IWebAccountProvider_iface, iid, o ); }
static ULONG WINAPI sp2_AddRef( IWebAccountProvider2 *i ) { return sp_AddRef( &sp_from_2( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI sp2_Release( IWebAccountProvider2 *i ) { return sp_Release( &sp_from_2( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI sp2_GetIids( IWebAccountProvider2 *i, ULONG *c, IID **id ) { return sp_GetIids( &sp_from_2( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI sp2_GetRCN( IWebAccountProvider2 *i, HSTRING *n ) { return sp_GetRCN( &sp_from_2( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI sp2_GetTL( IWebAccountProvider2 *i, TrustLevel *l ) { return sp_GetTL( &sp_from_2( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI sp2_get_DisplayPurpose( IWebAccountProvider2 *i, HSTRING *v )
{
    if (!v) return E_POINTER;
    return webcore_dup_hstring_or_empty( sp_from_2( i )->display_purpose, v );
}

static HRESULT WINAPI sp2_get_Authority( IWebAccountProvider2 *i, HSTRING *v )
{
    if (!v) return E_POINTER;
    return webcore_dup_hstring_or_empty( sp_from_2( i )->authority, v );
}

static const IWebAccountProvider2Vtbl sp2_vtbl =
{
    sp2_QI, sp2_AddRef, sp2_Release, sp2_GetIids, sp2_GetRCN, sp2_GetTL,
    sp2_get_DisplayPurpose, sp2_get_Authority,
};

static HRESULT WINAPI sp3_QI( IWebAccountProvider3 *i, REFIID iid, void **o ) { return sp_QueryInterface( &sp_from_3( i )->IWebAccountProvider_iface, iid, o ); }
static ULONG WINAPI sp3_AddRef( IWebAccountProvider3 *i ) { return sp_AddRef( &sp_from_3( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI sp3_Release( IWebAccountProvider3 *i ) { return sp_Release( &sp_from_3( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI sp3_GetIids( IWebAccountProvider3 *i, ULONG *c, IID **id ) { return sp_GetIids( &sp_from_3( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI sp3_GetRCN( IWebAccountProvider3 *i, HSTRING *n ) { return sp_GetRCN( &sp_from_3( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI sp3_GetTL( IWebAccountProvider3 *i, TrustLevel *l ) { return sp_GetTL( &sp_from_3( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI sp3_get_User( IWebAccountProvider3 *i, IUser **user )
{
    struct system_provider *impl = sp_from_3( i );
    if (!user) return E_POINTER;
    *user = impl->user;
    if (*user) IUser_AddRef( *user );
    return S_OK;
}

static const IWebAccountProvider3Vtbl sp3_vtbl =
{
    sp3_QI, sp3_AddRef, sp3_Release, sp3_GetIids, sp3_GetRCN, sp3_GetTL,
    sp3_get_User,
};

static HRESULT WINAPI sp4_QI( IWebAccountProvider4 *i, REFIID iid, void **o ) { return sp_QueryInterface( &sp_from_4( i )->IWebAccountProvider_iface, iid, o ); }
static ULONG WINAPI sp4_AddRef( IWebAccountProvider4 *i ) { return sp_AddRef( &sp_from_4( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI sp4_Release( IWebAccountProvider4 *i ) { return sp_Release( &sp_from_4( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI sp4_GetIids( IWebAccountProvider4 *i, ULONG *c, IID **id ) { return sp_GetIids( &sp_from_4( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI sp4_GetRCN( IWebAccountProvider4 *i, HSTRING *n ) { return sp_GetRCN( &sp_from_4( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI sp4_GetTL( IWebAccountProvider4 *i, TrustLevel *l ) { return sp_GetTL( &sp_from_4( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI sp4_get_IsSystemProvider( IWebAccountProvider4 *i, boolean *v )
{
    if (!v) return E_POINTER;
    *v = sp_from_4( i )->is_system_provider;
    return S_OK;
}

static const IWebAccountProvider4Vtbl sp4_vtbl =
{
    sp4_QI, sp4_AddRef, sp4_Release, sp4_GetIids, sp4_GetRCN, sp4_GetTL,
    sp4_get_IsSystemProvider,
};

static HRESULT resolve_builtin_provider( HSTRING provider_id, HSTRING authority, IUser *user,
                                         IWebAccountProvider **out )
{
    const WCHAR *pid_str, *auth_str;
    const WCHAR *canon_id = L"https://login.microsoft.com";
    const WCHAR *canon_auth;
    const WCHAR *display_name;
    struct system_provider *impl;
    HRESULT hr;

    *out = NULL;
    if (WindowsIsStringEmpty( provider_id )) return S_OK;

    pid_str = WindowsGetStringRawBuffer( provider_id, NULL );
    auth_str = WindowsIsStringEmpty( authority ) ? L"" : WindowsGetStringRawBuffer( authority, NULL );

    if (!wcsicmp( pid_str, L"https://login.microsoft.com" ) ||
        !wcsicmp( pid_str, L"https://login.live.com" ) ||
        !wcsicmp( pid_str, L"https://login.windows.net" ))
    {
        if (!auth_str[0] || !wcsicmp( auth_str, L"consumers" ) ||
            !wcsicmp( auth_str, L"https://login.microsoftonline.com/consumers" ))
        {
            canon_auth = L"consumers";
            display_name = L"Microsoft account";
        }
        else if (!wcsicmp( auth_str, L"organizations" ) ||
                 !wcsicmp( auth_str, L"https://login.microsoftonline.com/organizations" ))
        {
            canon_auth = L"organizations";
            display_name = L"Work or school account";
        }
        else
        {
            canon_auth = auth_str;
            display_name = L"Work or school account";
        }
    }
    else
    {
        TRACE( "unknown provider %s (authority %s), returning NULL.\n",
               debugstr_hstring( provider_id ), debugstr_hstring( authority ) );
        return S_OK;
    }

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccountProvider_iface.lpVtbl = &sp_vtbl;
    impl->IWebAccountProvider2_iface.lpVtbl = &sp2_vtbl;
    impl->IWebAccountProvider3_iface.lpVtbl = &sp3_vtbl;
    impl->IWebAccountProvider4_iface.lpVtbl = &sp4_vtbl;
    impl->ref = 1;
    impl->is_system_provider = TRUE;
    if (user) { impl->user = user; IUser_AddRef( user ); }
    InterlockedIncrement( &webcore_module_ref );

    if (FAILED(hr = WindowsCreateString( canon_id, wcslen( canon_id ), &impl->id )) ||
        FAILED(hr = WindowsCreateString( display_name, wcslen( display_name ), &impl->display_name )) ||
        FAILED(hr = WindowsCreateString( display_name, wcslen( display_name ), &impl->display_purpose )) ||
        FAILED(hr = WindowsCreateString( canon_auth, wcslen( canon_auth ), &impl->authority )))
    {
        IWebAccountProvider_Release( &impl->IWebAccountProvider_iface );
        return hr;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebAccountProvider_iface, &impl->ftm );
    *out = &impl->IWebAccountProvider_iface;
    return S_OK;
}

/* =====================================================================
 * IWebAuthenticationCoreManagerStatics5 (UniversalApiContract 19.0)
 * ===================================================================== */
static const IID local_IID_IWebAuthenticationCoreManagerStatics5 =
    { 0xd07c1ded, 0x270f, 0x4554, { 0x99, 0x66, 0x27, 0xb7, 0xdf, 0x05, 0xb9, 0x65 } };

typedef struct local_IWebAuthenticationCoreManagerStatics5 local_IWebAuthenticationCoreManagerStatics5;
struct local_IWebAuthenticationCoreManagerStatics5Vtbl
{
    HRESULT (WINAPI *QueryInterface)( local_IWebAuthenticationCoreManagerStatics5 *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( local_IWebAuthenticationCoreManagerStatics5 * );
    ULONG   (WINAPI *Release)( local_IWebAuthenticationCoreManagerStatics5 * );
    HRESULT (WINAPI *GetIids)( local_IWebAuthenticationCoreManagerStatics5 *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( local_IWebAuthenticationCoreManagerStatics5 *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( local_IWebAuthenticationCoreManagerStatics5 *, TrustLevel * );
    HRESULT (WINAPI *AddAccountWithTransferTokenAsync)( local_IWebAuthenticationCoreManagerStatics5 *, IInspectable *, IInspectable ** );
};
struct local_IWebAuthenticationCoreManagerStatics5
{
    const struct local_IWebAuthenticationCoreManagerStatics5Vtbl *lpVtbl;
};

/* =====================================================================
 * IWebAuthenticationCoreManagerInterop {f4b8e804-811e-4436-b69c-44cb67b72084}
 * ===================================================================== */
static const IID local_IID_IWebAuthenticationCoreManagerInterop =
    { 0xf4b8e804, 0x811e, 0x4436, { 0xb6, 0x9c, 0x44, 0xcb, 0x67, 0xb7, 0x20, 0x84 } };

typedef struct local_IWebAuthenticationCoreManagerInterop local_IWebAuthenticationCoreManagerInterop;
struct local_IWebAuthenticationCoreManagerInteropVtbl
{
    HRESULT (WINAPI *QueryInterface)( local_IWebAuthenticationCoreManagerInterop *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( local_IWebAuthenticationCoreManagerInterop * );
    ULONG   (WINAPI *Release)( local_IWebAuthenticationCoreManagerInterop * );
    HRESULT (WINAPI *GetIids)( local_IWebAuthenticationCoreManagerInterop *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( local_IWebAuthenticationCoreManagerInterop *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( local_IWebAuthenticationCoreManagerInterop *, TrustLevel * );
    HRESULT (WINAPI *RequestTokenForWindowAsync)( local_IWebAuthenticationCoreManagerInterop *, HWND, IInspectable *, REFIID, void ** );
    HRESULT (WINAPI *RequestTokenWithWebAccountForWindowAsync)( local_IWebAuthenticationCoreManagerInterop *, HWND, IInspectable *, IInspectable *, REFIID, void ** );
};
struct local_IWebAuthenticationCoreManagerInterop
{
    const struct local_IWebAuthenticationCoreManagerInteropVtbl *lpVtbl;
};

/* =====================================================================
 * WebAuthenticationCoreManager Statics Factory
 * ===================================================================== */
struct manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IWebAuthenticationCoreManagerStatics IStatics_iface;
    IWebAuthenticationCoreManagerStatics2 IStatics2_iface;
    IWebAuthenticationCoreManagerStatics3 IStatics3_iface;
    IWebAuthenticationCoreManagerStatics4 IStatics4_iface;
    local_IWebAuthenticationCoreManagerStatics5 IStatics5_iface;
    local_IWebAuthenticationCoreManagerInterop IInterop_iface;
    LONG ref;
};

static inline struct manager_statics *mgr_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct manager_statics, IActivationFactory_iface ); }
static inline struct manager_statics *mgr_from_s1( IWebAuthenticationCoreManagerStatics *i ) { return CONTAINING_RECORD( i, struct manager_statics, IStatics_iface ); }
static inline struct manager_statics *mgr_from_s2( IWebAuthenticationCoreManagerStatics2 *i ) { return CONTAINING_RECORD( i, struct manager_statics, IStatics2_iface ); }
static inline struct manager_statics *mgr_from_s3( IWebAuthenticationCoreManagerStatics3 *i ) { return CONTAINING_RECORD( i, struct manager_statics, IStatics3_iface ); }
static inline struct manager_statics *mgr_from_s4( IWebAuthenticationCoreManagerStatics4 *i ) { return CONTAINING_RECORD( i, struct manager_statics, IStatics4_iface ); }
static inline struct manager_statics *mgr_from_s5( local_IWebAuthenticationCoreManagerStatics5 *i ) { return CONTAINING_RECORD( i, struct manager_statics, IStatics5_iface ); }
static inline struct manager_statics *mgr_from_interop( local_IWebAuthenticationCoreManagerInterop *i ) { return CONTAINING_RECORD( i, struct manager_statics, IInterop_iface ); }

static HRESULT WINAPI mgr_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct manager_statics *impl = mgr_from_af( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAuthenticationCoreManagerStatics ))
    {
        *out = &impl->IStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAuthenticationCoreManagerStatics2 ))
    {
        *out = &impl->IStatics2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAuthenticationCoreManagerStatics3 ))
    {
        *out = &impl->IStatics3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAuthenticationCoreManagerStatics4 ))
    {
        *out = &impl->IStatics4_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &local_IID_IWebAuthenticationCoreManagerStatics5 ))
    {
        *out = &impl->IStatics5_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &local_IID_IWebAuthenticationCoreManagerInterop ))
    {
        *out = &impl->IInterop_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mgr_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &mgr_from_af( i )->ref ); }
static ULONG WINAPI mgr_Release( IActivationFactory *i ) { return InterlockedDecrement( &mgr_from_af( i )->ref ); }

static HRESULT WINAPI mgr_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IWebAuthenticationCoreManagerStatics,
        IID_IWebAuthenticationCoreManagerStatics2,
        IID_IWebAuthenticationCoreManagerStatics3,
        IID_IWebAuthenticationCoreManagerStatics4,
    };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI mgr_GetRCN( IActivationFactory *i, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI mgr_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mgr_ActivateInstance( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl mgr_af_vtbl =
{
    mgr_QueryInterface, mgr_AddRef, mgr_Release, mgr_GetIids, mgr_GetRCN, mgr_GetTL, mgr_ActivateInstance,
};

/* Statics 1 */
static HRESULT WINAPI s1_QI( IWebAuthenticationCoreManagerStatics *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_s1( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI s1_AddRef( IWebAuthenticationCoreManagerStatics *i ) { return mgr_AddRef( &mgr_from_s1( i )->IActivationFactory_iface ); }
static ULONG WINAPI s1_Release( IWebAuthenticationCoreManagerStatics *i ) { return mgr_Release( &mgr_from_s1( i )->IActivationFactory_iface ); }
static HRESULT WINAPI s1_GetIids( IWebAuthenticationCoreManagerStatics *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_s1( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI s1_GetRCN( IWebAuthenticationCoreManagerStatics *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_s1( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI s1_GetTL( IWebAuthenticationCoreManagerStatics *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_s1( i )->IActivationFactory_iface, l ); }

static HRESULT complete_token_request( WebTokenRequestStatus status, IAsyncOperation_WebTokenRequestResult **out )
{
    IWebTokenRequestResult *res = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    hr = web_token_request_result_create( status, NULL, NULL, 0, &res );
    if (FAILED(hr)) return hr;
    return webcore_async_op_create( &IID_IAsyncOperation_WebTokenRequestResult, S_OK, (IUnknown *)res, (void **)out );
}

static void trace_string_map( const char *label, IMap_HSTRING_HSTRING *map )
{
    IIterable_IKeyValuePair_HSTRING_HSTRING *iter_able = NULL;
    IIterator_IKeyValuePair_HSTRING_HSTRING *iter = NULL;
    boolean has_cur = FALSE;

    if (!map) return;
    if (FAILED(IMap_HSTRING_HSTRING_QueryInterface( map, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iter_able )))
        return;
    if (SUCCEEDED(IIterable_IKeyValuePair_HSTRING_HSTRING_First( iter_able, &iter )) && iter)
    {
        while (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent( iter, &has_cur )) && has_cur)
        {
            IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
            if (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current( iter, &kvp )) && kvp)
            {
                HSTRING k = NULL, v = NULL;
                IKeyValuePair_HSTRING_HSTRING_get_Key( kvp, &k );
                IKeyValuePair_HSTRING_HSTRING_get_Value( kvp, &v );
                TRACE( "  %s[%s] = %s\n", label, debugstr_hstring( k ), debugstr_hstring( v ) );
                WindowsDeleteString( k );
                WindowsDeleteString( v );
                IKeyValuePair_HSTRING_HSTRING_Release( kvp );
            }
            if (FAILED(IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext( iter, &has_cur )) || !has_cur)
                break;
        }
        IIterator_IKeyValuePair_HSTRING_HSTRING_Release( iter );
    }
    IIterable_IKeyValuePair_HSTRING_HSTRING_Release( iter_able );
}

static void trace_web_token_request( const char *fn, IWebTokenRequest *request )
{
    HSTRING scope = NULL, client_id = NULL, prov_id = NULL, prov_auth = NULL;
    IWebAccountProvider *prov = NULL;
    IWebAccountProvider2 *prov2 = NULL;
    IMap_HSTRING_HSTRING *props = NULL;
    IWebTokenRequest2 *req2 = NULL;
    WebTokenRequestPromptType prompt = 0;

    if (!request) return;
    IWebTokenRequest_get_Scope( request, &scope );
    IWebTokenRequest_get_ClientId( request, &client_id );
    IWebTokenRequest_get_PromptType( request, &prompt );
    if (SUCCEEDED(IWebTokenRequest_get_WebAccountProvider( request, &prov )) && prov)
    {
        IWebAccountProvider_get_Id( prov, &prov_id );
        if (SUCCEEDED(IWebAccountProvider_QueryInterface( prov, &IID_IWebAccountProvider2, (void **)&prov2 )) && prov2)
        {
            IWebAccountProvider2_get_Authority( prov2, &prov_auth );
            IWebAccountProvider2_Release( prov2 );
        }
        IWebAccountProvider_Release( prov );
    }
    TRACE( "%s: provider=%s authority=%s client_id=%s scope=%s prompt=%d\n",
           fn, debugstr_hstring( prov_id ), debugstr_hstring( prov_auth ),
           debugstr_hstring( client_id ), debugstr_hstring( scope ), prompt );
    if (SUCCEEDED(IWebTokenRequest_get_Properties( request, &props )) && props)
    {
        trace_string_map( "prop", props );
        IMap_HSTRING_HSTRING_Release( props );
    }
    if (SUCCEEDED(IWebTokenRequest_QueryInterface( request, &IID_IWebTokenRequest2, (void **)&req2 )) && req2)
    {
        IMap_HSTRING_HSTRING *ap = NULL;
        if (SUCCEEDED(IWebTokenRequest2_get_AppProperties( req2, &ap )) && ap)
        {
            trace_string_map( "app_prop", ap );
            IMap_HSTRING_HSTRING_Release( ap );
        }
        IWebTokenRequest2_Release( req2 );
    }
    WindowsDeleteString( scope );
    WindowsDeleteString( client_id );
    WindowsDeleteString( prov_id );
    WindowsDeleteString( prov_auth );
}

static void get_provider_strings( IWebAccountProvider *prov, WCHAR *id_buf, SIZE_T id_len,
                                  WCHAR *auth_buf, SIZE_T auth_len, WCHAR *dn_buf, SIZE_T dn_len )
{
    HSTRING h = NULL;
    IWebAccountProvider2 *prov2 = NULL;

    if (id_buf && id_len) id_buf[0] = 0;
    if (auth_buf && auth_len) auth_buf[0] = 0;
    if (dn_buf && dn_len) dn_buf[0] = 0;
    if (!prov) return;

    if (id_buf && id_len && SUCCEEDED(IWebAccountProvider_get_Id( prov, &h )) && h)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( h, NULL );
        if (s) lstrcpynW( id_buf, s, (int)id_len );
        WindowsDeleteString( h );
        h = NULL;
    }
    if (dn_buf && dn_len && SUCCEEDED(IWebAccountProvider_get_DisplayName( prov, &h )) && h)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( h, NULL );
        if (s) lstrcpynW( dn_buf, s, (int)dn_len );
        WindowsDeleteString( h );
        h = NULL;
    }
    if (auth_buf && auth_len &&
        SUCCEEDED(IWebAccountProvider_QueryInterface( prov, &IID_IWebAccountProvider2, (void **)&prov2 )) && prov2)
    {
        if (SUCCEEDED(IWebAccountProvider2_get_Authority( prov2, &h )) && h)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( h, NULL );
            if (s) lstrcpynW( auth_buf, s, (int)auth_len );
            WindowsDeleteString( h );
        }
        IWebAccountProvider2_Release( prov2 );
    }
}

static void insert_resp_prop( IMap_HSTRING_HSTRING *map, const WCHAR *key, const WCHAR *val )
{
    HSTRING hk = NULL, hv = NULL;
    boolean replaced = FALSE;
    if (!map || !key || !val || !val[0]) return;
    if (SUCCEEDED(WindowsCreateString( key, wcslen( key ), &hk )) &&
        SUCCEEDED(WindowsCreateString( val, wcslen( val ), &hv )))
    {
        IMap_HSTRING_HSTRING_Insert( map, hk, hv, &replaced );
    }
    WindowsDeleteString( hk );
    WindowsDeleteString( hv );
}

static HRESULT build_success_token_result( IWebAccountProvider *provider, const WCHAR *authority,
                                           const struct webcore_oauth_token *tok,
                                           IWebTokenRequestResult **out_res )
{
    IWebAccount *acct = NULL;
    IWebTokenResponse *resp = NULL;
    IMap_HSTRING_HSTRING *rprops = NULL;
    HSTRING htok = NULL;
    WCHAR exp_buf[32];
    HRESULT hr;

    *out_res = NULL;
    if (!provider || !tok || !tok->access_token) return E_INVALIDARG;

    hr = webcore_web_account_create( provider, tok->account_id, tok->user_name,
                                     tok->display_name, authority, &acct );
    if (FAILED(hr)) return hr;

    hr = WindowsCreateString( tok->access_token, wcslen( tok->access_token ), &htok );
    if (FAILED(hr)) { IWebAccount_Release( acct ); return hr; }

    hr = web_token_response_create( htok, acct, NULL, &resp );
    WindowsDeleteString( htok );
    IWebAccount_Release( acct );
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(IWebTokenResponse_get_Properties( resp, &rprops )) && rprops)
    {
        insert_resp_prop( rprops, L"AccountId", tok->account_id );
        insert_resp_prop( rprops, L"CID", tok->account_id );
        insert_resp_prop( rprops, L"OID", tok->account_id );
        insert_resp_prop( rprops, L"UserName", tok->user_name );
        insert_resp_prop( rprops, L"DisplayName", tok->display_name[0] ? tok->display_name : tok->user_name );
        swprintf( exp_buf, ARRAY_SIZE( exp_buf ), L"%lu", tok->expires_in ? tok->expires_in : 3600 );
        insert_resp_prop( rprops, L"Expiration", exp_buf );
        if (tok->id_token && tok->id_token[0])
            insert_resp_prop( rprops, L"id_token", tok->id_token );
        IMap_HSTRING_HSTRING_Release( rprops );
    }

    hr = web_token_request_result_create( WebTokenRequestStatus_Success, NULL, &resp, 1, out_res );
    IWebTokenResponse_Release( resp );
    return hr;
}

struct wc_silent_work
{
    void *async_op;
    IWebAccountProvider *provider;
    WCHAR provider_id[256];
    WCHAR authority[128];
    WCHAR scope[512];
    struct webcore_stored_account acct;
};

static DWORD WINAPI wc_silent_refresh_thread( void *param )
{
    struct wc_silent_work *w = param;
    struct webcore_oauth_token tok;
    IWebTokenRequestResult *res = NULL;
    HRESULT hr;

    memset( &tok, 0, sizeof(tok) );
    hr = webcore_oauth_refresh_token( w->authority, w->acct.client_id, w->acct.refresh_token, w->scope, &tok );
    if (SUCCEEDED(hr))
    {
        if (!tok.account_id[0] || !wcscmp( tok.account_id, L"msa-user" ))
            lstrcpynW( tok.account_id, w->acct.account_id, ARRAY_SIZE( tok.account_id ) );
        if (!tok.user_name[0] || !wcscmp( tok.user_name, tok.account_id ))
            lstrcpynW( tok.user_name, w->acct.user_name, ARRAY_SIZE( tok.user_name ) );
        if (!tok.display_name[0] || !wcscmp( tok.display_name, tok.user_name ))
            lstrcpynW( tok.display_name, w->acct.display_name, ARRAY_SIZE( tok.display_name ) );

        webcore_store_save_account( w->provider_id, w->authority, w->acct.client_id, w->scope, &tok );

        if (SUCCEEDED(build_success_token_result( w->provider, w->authority, &tok, &res )))
            webcore_async_op_complete( w->async_op, S_OK, (IUnknown *)res );
        else if (SUCCEEDED(web_token_request_result_create( WebTokenRequestStatus_UserInteractionRequired, NULL, NULL, 0, &res )))
            webcore_async_op_complete( w->async_op, S_OK, (IUnknown *)res );
        else
            webcore_async_op_complete( w->async_op, E_OUTOFMEMORY, NULL );
        webcore_oauth_token_free( &tok );
    }
    else
    {
        if (SUCCEEDED(web_token_request_result_create( WebTokenRequestStatus_UserInteractionRequired, NULL, NULL, 0, &res )))
            webcore_async_op_complete( w->async_op, S_OK, (IUnknown *)res );
        else
            webcore_async_op_complete( w->async_op, E_OUTOFMEMORY, NULL );
    }

    if (w->provider) IWebAccountProvider_Release( w->provider );
    webcore_stored_account_free( &w->acct );
    IUnknown_Release( (IUnknown *)w->async_op );
    free( w );
    return 0;
}

static ULONGLONG now_unix_sec( void )
{
    FILETIME ft;
    ULARGE_INTEGER ui;
    GetSystemTimeAsFileTime( &ft );
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    if (ui.QuadPart < 116444736000000000ULL) return 0;
    return (ui.QuadPart - 116444736000000000ULL) / 10000000ULL;
}

static HRESULT get_token_silently_common( IWebTokenRequest *request, IWebAccount *web_account,
                                          IAsyncOperation_WebTokenRequestResult **async_info )
{
    IWebAccountProvider *prov = NULL;
    IWebAccount2 *acct2 = NULL;
    WCHAR prov_id[256], authority[128], scope_buf[512], acct_id[128];
    HSTRING hscope = NULL, hid = NULL;
    struct webcore_stored_account stored;
    void *op = NULL;
    struct wc_silent_work *w;
    HANDLE thr;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!request) return E_INVALIDARG;

    acct_id[0] = 0;
    scope_buf[0] = 0;
    if (SUCCEEDED(IWebTokenRequest_get_WebAccountProvider( request, &prov )) && prov)
        get_provider_strings( prov, prov_id, ARRAY_SIZE( prov_id ), authority, ARRAY_SIZE( authority ), NULL, 0 );
    else
        return complete_token_request( WebTokenRequestStatus_UserInteractionRequired, async_info );

    if (SUCCEEDED(IWebTokenRequest_get_Scope( request, &hscope )) && hscope)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( hscope, NULL );
        if (s) lstrcpynW( scope_buf, s, ARRAY_SIZE( scope_buf ) );
        WindowsDeleteString( hscope );
    }

    if (web_account &&
        SUCCEEDED(IWebAccount_QueryInterface( web_account, &IID_IWebAccount2, (void **)&acct2 )) && acct2)
    {
        if (SUCCEEDED(IWebAccount2_get_Id( acct2, &hid )) && hid)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( hid, NULL );
            if (s) lstrcpynW( acct_id, s, ARRAY_SIZE( acct_id ) );
            WindowsDeleteString( hid );
        }
        IWebAccount2_Release( acct2 );
    }

    if (!webcore_store_load_account( prov_id, authority, acct_id[0] ? acct_id : NULL, &stored ))
    {
        IWebAccountProvider_Release( prov );
        return complete_token_request( WebTokenRequestStatus_UserInteractionRequired, async_info );
    }

    /* Fast path: return valid cached token if scope matches and not expired */
    if (stored.cached_token && stored.cached_token[0] &&
        stored.cached_scope && !wcsicmp( stored.cached_scope, scope_buf ) &&
        stored.cached_expires_at > now_unix_sec() + 30)
    {
        struct webcore_oauth_token tok;
        IWebTokenRequestResult *res = NULL;
        memset( &tok, 0, sizeof(tok) );
        tok.access_token = stored.cached_token;
        lstrcpynW( tok.account_id, stored.account_id, ARRAY_SIZE( tok.account_id ) );
        lstrcpynW( tok.user_name, stored.user_name, ARRAY_SIZE( tok.user_name ) );
        lstrcpynW( tok.display_name, stored.display_name, ARRAY_SIZE( tok.display_name ) );
        tok.expires_in = (DWORD)(stored.cached_expires_at - now_unix_sec());
        hr = build_success_token_result( prov, authority, &tok, &res );
        IWebAccountProvider_Release( prov );
        webcore_stored_account_free( &stored );
        if (FAILED(hr)) return hr;
        return webcore_async_op_create( &IID_IAsyncOperation_WebTokenRequestResult, S_OK, (IUnknown *)res, (void **)async_info );
    }

    if (!stored.refresh_token || !stored.refresh_token[0])
    {
        IWebAccountProvider_Release( prov );
        webcore_stored_account_free( &stored );
        return complete_token_request( WebTokenRequestStatus_UserInteractionRequired, async_info );
    }

    hr = webcore_async_op_create_pending( &IID_IAsyncOperation_WebTokenRequestResult, &op );
    if (FAILED(hr))
    {
        IWebAccountProvider_Release( prov );
        webcore_stored_account_free( &stored );
        return hr;
    }

    w = calloc( 1, sizeof(*w) );
    if (!w)
    {
        IWebAccountProvider_Release( prov );
        webcore_stored_account_free( &stored );
        IUnknown_Release( (IUnknown *)op );
        return E_OUTOFMEMORY;
    }
    w->async_op = op;
    IUnknown_AddRef( (IUnknown *)op );
    w->provider = prov;
    lstrcpynW( w->provider_id, prov_id, ARRAY_SIZE( w->provider_id ) );
    lstrcpynW( w->authority, authority, ARRAY_SIZE( w->authority ) );
    lstrcpynW( w->scope, scope_buf, ARRAY_SIZE( w->scope ) );
    w->acct = stored;

    thr = CreateThread( NULL, 0, wc_silent_refresh_thread, w, 0, NULL );
    if (!thr)
    {
        IWebAccountProvider_Release( w->provider );
        webcore_stored_account_free( &w->acct );
        IUnknown_Release( (IUnknown *)op );
        free( w );
        IUnknown_Release( (IUnknown *)op );
        return complete_token_request( WebTokenRequestStatus_UserInteractionRequired, async_info );
    }
    CloseHandle( thr );
    *async_info = (IAsyncOperation_WebTokenRequestResult *)op;
    return S_OK;
}

static HRESULT WINAPI s1_GetTokenSilentlyAsync( IWebAuthenticationCoreManagerStatics *iface,
                                                IWebTokenRequest *request,
                                                IAsyncOperation_WebTokenRequestResult **async_info )
{
    TRACE( "iface %p, request %p, async_info %p.\n", iface, request, async_info );
    trace_web_token_request( "GetTokenSilentlyAsync", request );
    return get_token_silently_common( request, NULL, async_info );
}

static HRESULT WINAPI s1_GetTokenSilentlyWithWebAccountAsync( IWebAuthenticationCoreManagerStatics *iface,
                                                              IWebTokenRequest *request,
                                                              IWebAccount *web_account,
                                                              IAsyncOperation_WebTokenRequestResult **async_info )
{
    TRACE( "iface %p, request %p, web_account %p, async_info %p.\n", iface, request, web_account, async_info );
    trace_web_token_request( "GetTokenSilentlyWithWebAccountAsync", request );
    return get_token_silently_common( request, web_account, async_info );
}

struct wc_find_hwnd_ctx
{
    DWORD pid;
    HWND found;
};

static BOOL CALLBACK wc_enum_visible_window( HWND hwnd, LPARAM lparam )
{
    struct wc_find_hwnd_ctx *ctx = (struct wc_find_hwnd_ctx *)lparam;
    DWORD pid = 0;
    RECT rc;

    if (!IsWindowVisible( hwnd )) return TRUE;
    GetWindowThreadProcessId( hwnd, &pid );
    if (pid != ctx->pid) return TRUE;
    if (GetWindowLongW( hwnd, GWL_EXSTYLE ) & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindowRect( hwnd, &rc ) && (rc.right - rc.left) >= 200 && (rc.bottom - rc.top) >= 150)
    {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

static HWND wc_find_interactive_owner( void )
{
    DWORD self_pid = GetCurrentProcessId();
    DWORD pid = 0;
    HWND cand;
    struct wc_find_hwnd_ctx ctx;

    cand = GetForegroundWindow();
    if (cand && IsWindow( cand ) && IsWindowVisible( cand ))
    {
        GetWindowThreadProcessId( cand, &pid );
        if (pid == self_pid) return cand;
    }
    cand = GetActiveWindow();
    if (cand && IsWindow( cand ) && IsWindowVisible( cand ))
    {
        GetWindowThreadProcessId( cand, &pid );
        if (pid == self_pid) return cand;
    }
    ctx.pid = self_pid;
    ctx.found = NULL;
    EnumWindows( wc_enum_visible_window, (LPARAM)&ctx );
    return ctx.found;
}

struct wc_signin_state
{
    LONG ref;
    SRWLOCK lock;
    void *async_op;
    IWebAccountProvider *provider;
    HWND owner_hwnd;
    HWND dlg_hwnd;
    HWND url_hwnd;
    HWND code_hwnd;
    HWND status_hwnd;
    HWND btn_open;
    HWND btn_copy;
    HWND btn_retry;
    HFONT title_font;
    HFONT code_font;
    HFONT body_font;
    HBRUSH bg_brush;
    HANDLE cancel_event;
    WCHAR provider_id[256];
    WCHAR authority[128];
    WCHAR provider_name[128];
    WCHAR client_id[128];
    WCHAR scope[512];
    WCHAR user_code[64];
    WCHAR verification_uri[512];
    WCHAR last_error[512];
    struct webcore_oauth_token result_token;
    BOOL completed;
    BOOL has_code;
    BOOL use_bootstrap_scope;
};

static void wc_signin_addref( struct wc_signin_state *st )
{
    InterlockedIncrement( &st->ref );
}

static void wc_signin_release( struct wc_signin_state *st )
{
    if (!st) return;
    if (!InterlockedDecrement( &st->ref ))
    {
        if (st->cancel_event) CloseHandle( st->cancel_event );
        if (st->provider) IWebAccountProvider_Release( st->provider );
        if (st->async_op) IUnknown_Release( (IUnknown *)st->async_op );
        if (st->title_font) DeleteObject( st->title_font );
        if (st->code_font) DeleteObject( st->code_font );
        if (st->body_font) DeleteObject( st->body_font );
        if (st->bg_brush) DeleteObject( st->bg_brush );
        webcore_oauth_token_free( &st->result_token );
        free( st );
    }
}

static void copy_wstr_to_clipboard( HWND hwnd, const WCHAR *text )
{
    SIZE_T bytes;
    HGLOBAL hmem;
    WCHAR *dst;

    if (!text || !text[0]) return;
    bytes = (wcslen( text ) + 1) * sizeof(WCHAR);
    hmem = GlobalAlloc( GMEM_MOVEABLE, bytes );
    if (!hmem) return;
    dst = GlobalLock( hmem );
    if (dst)
    {
        memcpy( dst, text, bytes );
        GlobalUnlock( hmem );
    }
    if (OpenClipboard( hwnd ))
    {
        EmptyClipboard();
        if (!SetClipboardData( CF_UNICODETEXT, hmem ))
            GlobalFree( hmem );
        CloseClipboard();
    }
    else
    {
        GlobalFree( hmem );
    }
}

static void wc_signin_finish( HWND hwnd, struct wc_signin_state *st, WebTokenRequestStatus status )
{
    IWebTokenRequestResult *res = NULL;
    void *op;

    if (!st) return;
    AcquireSRWLockExclusive( &st->lock );
    if (st->completed)
    {
        ReleaseSRWLockExclusive( &st->lock );
        return;
    }
    st->completed = TRUE;
    op = st->async_op;
    st->async_op = NULL;
    ReleaseSRWLockExclusive( &st->lock );

    if (st->cancel_event) SetEvent( st->cancel_event );

    if (hwnd && IsWindow( hwnd )) ShowWindow( hwnd, SW_HIDE );
    if (st->owner_hwnd && IsWindow( st->owner_hwnd ))
        SetForegroundWindow( st->owner_hwnd );

    if (op)
    {
        HRESULT hr = E_FAIL;
        if (status == WebTokenRequestStatus_Success && st->result_token.access_token)
            hr = build_success_token_result( st->provider, st->authority, &st->result_token, &res );
        if (FAILED(hr))
            hr = web_token_request_result_create( status == WebTokenRequestStatus_Success ? WebTokenRequestStatus_ProviderError : status,
                                                  NULL, NULL, 0, &res );
        if (SUCCEEDED(hr))
            webcore_async_op_complete( op, S_OK, (IUnknown *)res );
        else
            webcore_async_op_complete( op, E_OUTOFMEMORY, NULL );
        IUnknown_Release( (IUnknown *)op );
    }

    if (hwnd && IsWindow( hwnd )) DestroyWindow( hwnd );
}

static DWORD WINAPI wc_oauth_worker_proc( void *param )
{
    struct wc_signin_state *st = param;
    struct webcore_device_code dc;
    WCHAR err_buf[512];
    DWORD interval_ms;
    ULONGLONG deadline;
    HRESULT hr;

    const WCHAR *req_scope = st->use_bootstrap_scope ? L"service::user.auth.xboxlive.com::MBI_SSL" : st->scope;

    memset( &dc, 0, sizeof(dc) );
    err_buf[0] = 0;

    hr = webcore_oauth_start_device_code( st->provider_id, st->authority, st->client_id, req_scope,
                                          &dc, err_buf, ARRAY_SIZE( err_buf ) );
    if (WaitForSingleObject( st->cancel_event, 0 ) == WAIT_OBJECT_0)
    {
        wc_signin_release( st );
        return 0;
    }

    if (FAILED(hr))
    {
        AcquireSRWLockExclusive( &st->lock );
        lstrcpynW( st->last_error, err_buf[0] ? err_buf : L"Could not contact Microsoft sign-in service.",
                   ARRAY_SIZE( st->last_error ) );
        ReleaseSRWLockExclusive( &st->lock );
        if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
            PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_ERROR, 0, 0 );
        wc_signin_release( st );
        return 0;
    }

    AcquireSRWLockExclusive( &st->lock );
    lstrcpynW( st->user_code, dc.user_code, ARRAY_SIZE( st->user_code ) );
    lstrcpynW( st->verification_uri, dc.verification_uri, ARRAY_SIZE( st->verification_uri ) );
    st->has_code = TRUE;
    ReleaseSRWLockExclusive( &st->lock );

    if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
        PostMessageW( st->dlg_hwnd, WM_WEBCORE_CODE_READY, 0, 0 );

    interval_ms = (dc.interval_sec ? dc.interval_sec : 5) * 1000;
    deadline = GetTickCount64() + (ULONGLONG)(dc.expires_in ? dc.expires_in : 900) * 1000ULL;

    for (;;)
    {
        struct webcore_oauth_token tok;
        char oauth_err[64];
        WCHAR err_desc[512];
        DWORD wr;

        wr = WaitForSingleObject( st->cancel_event, interval_ms );
        if (wr == WAIT_OBJECT_0) break;

        if (GetTickCount64() >= deadline)
        {
            AcquireSRWLockExclusive( &st->lock );
            lstrcpynW( st->last_error, L"Sign-in code expired. Click 'New Code' to try again.",
                       ARRAY_SIZE( st->last_error ) );
            ReleaseSRWLockExclusive( &st->lock );
            if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
                PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_ERROR, 0, 0 );
            break;
        }

        memset( &tok, 0, sizeof(tok) );
        oauth_err[0] = 0;
        err_desc[0] = 0;
        hr = webcore_oauth_poll_device_code( &dc, &tok, oauth_err, sizeof(oauth_err), err_desc, ARRAY_SIZE( err_desc ) );

        if (WaitForSingleObject( st->cancel_event, 0 ) == WAIT_OBJECT_0)
        {
            webcore_oauth_token_free( &tok );
            break;
        }

        if (SUCCEEDED(hr))
        {
            WCHAR cid_w[128];
            MultiByteToWideChar( CP_UTF8, 0, dc.client_id, -1, cid_w, ARRAY_SIZE( cid_w ) );
            cid_w[ARRAY_SIZE( cid_w ) - 1] = 0;

            if (st->use_bootstrap_scope && tok.refresh_token && tok.refresh_token[0] &&
                st->scope[0] && wcsicmp( st->scope, L"service::user.auth.xboxlive.com::MBI_SSL" ) != 0)
            {
                struct webcore_oauth_token exchanged;
                memset( &exchanged, 0, sizeof(exchanged) );
                if (SUCCEEDED(webcore_oauth_refresh_token( st->authority, cid_w, tok.refresh_token, st->scope, &exchanged )))
                {
                    if (!exchanged.refresh_token && tok.refresh_token)
                        exchanged.refresh_token = wcsdup( tok.refresh_token );
                    if ((!exchanged.account_id[0] || !wcscmp( exchanged.account_id, L"msa-user" )) && tok.account_id[0])
                        lstrcpynW( exchanged.account_id, tok.account_id, ARRAY_SIZE( exchanged.account_id ) );
                    if ((!exchanged.user_name[0] || !wcscmp( exchanged.user_name, L"msa-user" )) && tok.user_name[0])
                        lstrcpynW( exchanged.user_name, tok.user_name, ARRAY_SIZE( exchanged.user_name ) );
                    if ((!exchanged.display_name[0] || !wcscmp( exchanged.display_name, L"msa-user" )) && tok.display_name[0])
                        lstrcpynW( exchanged.display_name, tok.display_name, ARRAY_SIZE( exchanged.display_name ) );
                    webcore_oauth_token_free( &tok );
                    tok = exchanged;
                }
            }

            webcore_store_save_account( st->provider_id, st->authority, cid_w, st->scope, &tok );

            AcquireSRWLockExclusive( &st->lock );
            webcore_oauth_token_free( &st->result_token );
            st->result_token = tok;
            ReleaseSRWLockExclusive( &st->lock );

            if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
                PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_SUCCESS, 0, 0 );
            break;
        }

        if (!strcmp( oauth_err, "authorization_pending" ))
            continue;
        if (!strcmp( oauth_err, "slow_down" ))
        {
            interval_ms += 5000;
            continue;
        }
        if (!strcmp( oauth_err, "access_denied" ))
        {
            if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
                PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_CANCEL, 0, 0 );
            break;
        }
        if (!strcmp( oauth_err, "expired_token" ) || !strcmp( oauth_err, "bad_verification_code" ))
        {
            AcquireSRWLockExclusive( &st->lock );
            lstrcpynW( st->last_error, L"Sign-in code expired. Click 'New Code' to generate another code.",
                       ARRAY_SIZE( st->last_error ) );
            ReleaseSRWLockExclusive( &st->lock );
            if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
                PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_ERROR, 0, 0 );
            break;
        }
        if (oauth_err[0])
        {
            BOOL scope_denied = (!strcmp( oauth_err, "invalid_scope" ) ||
                                 !strcmp( oauth_err, "unauthorized_client" ) ||
                                 wcsstr( err_desc, L"scopes requested are unauthorized" ) != NULL);
            AcquireSRWLockExclusive( &st->lock );
            if (scope_denied && dc.is_msa && !st->use_bootstrap_scope &&
                wcsicmp( st->scope, L"service::user.auth.xboxlive.com::MBI_SSL" ) != 0)
            {
                st->use_bootstrap_scope = TRUE;
                lstrcpynW( st->last_error,
                           L"Scope rejected directly by Microsoft. Click 'New Code' to sign in via fallback scope.",
                           ARRAY_SIZE( st->last_error ) );
            }
            else if (err_desc[0])
                lstrcpynW( st->last_error, err_desc, ARRAY_SIZE( st->last_error ) );
            else
                swprintf( st->last_error, ARRAY_SIZE( st->last_error ), L"Sign-in error: %hs", oauth_err );
            ReleaseSRWLockExclusive( &st->lock );
            if (st->dlg_hwnd && IsWindow( st->dlg_hwnd ))
                PostMessageW( st->dlg_hwnd, WM_WEBCORE_AUTH_ERROR, 0, 0 );
            break;
        }
    }

    wc_signin_release( st );
    return 0;
}

static void wc_start_oauth_worker( struct wc_signin_state *st )
{
    HANDLE thr;
    if (!st) return;
    ResetEvent( st->cancel_event );
    wc_signin_addref( st );
    thr = CreateThread( NULL, 0, wc_oauth_worker_proc, st, 0, NULL );
    if (thr) CloseHandle( thr );
    else wc_signin_release( st );
}

static LRESULT CALLBACK wc_signin_wndproc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct wc_signin_state *st = (struct wc_signin_state *)GetWindowLongPtrW( hwnd, GWLP_USERDATA );

    switch (msg)
    {
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    {
        HDC hdc = (HDC)wparam;
        SetBkMode( hdc, TRANSPARENT );
        SetTextColor( hdc, RGB( 26, 26, 26 ) );
        if (st && st->bg_brush) return (LRESULT)st->bg_brush;
        return (LRESULT)GetStockObject( WHITE_BRUSH );
    }
    case WM_ERASEBKGND:
    {
        RECT rc;
        GetClientRect( hwnd, &rc );
        FillRect( (HDC)wparam, &rc, (st && st->bg_brush) ? st->bg_brush : (HBRUSH)GetStockObject( WHITE_BRUSH ) );
        return 1;
    }
    case WM_WEBCORE_CODE_READY:
        if (st)
        {
            WCHAR code[64], uri[512], line[640];
            AcquireSRWLockShared( &st->lock );
            lstrcpynW( code, st->user_code, ARRAY_SIZE( code ) );
            lstrcpynW( uri, st->verification_uri, ARRAY_SIZE( uri ) );
            ReleaseSRWLockShared( &st->lock );

            swprintf( line, ARRAY_SIZE( line ), L"1. Open %s in your browser, then enter this code:", uri );
            if (st->url_hwnd) SetWindowTextW( st->url_hwnd, line );
            if (st->code_hwnd) SetWindowTextW( st->code_hwnd, code );
            if (st->status_hwnd) SetWindowTextW( st->status_hwnd, L"Waiting for you to complete sign-in in your browser..." );
            if (st->btn_open) EnableWindow( st->btn_open, TRUE );
            if (st->btn_copy) EnableWindow( st->btn_copy, TRUE );
            if (st->btn_retry) EnableWindow( st->btn_retry, FALSE );
            if (st->btn_open) SetFocus( st->btn_open );
        }
        return 0;
    case WM_WEBCORE_AUTH_SUCCESS:
        if (st && st->status_hwnd)
            SetWindowTextW( st->status_hwnd, L"Signed in! Completing..." );
        wc_signin_finish( hwnd, st, WebTokenRequestStatus_Success );
        return 0;
    case WM_WEBCORE_AUTH_CANCEL:
        wc_signin_finish( hwnd, st, WebTokenRequestStatus_UserCancel );
        return 0;
    case WM_WEBCORE_AUTH_ERROR:
        if (st)
        {
            WCHAR err[512];
            AcquireSRWLockShared( &st->lock );
            lstrcpynW( err, st->last_error, ARRAY_SIZE( err ) );
            ReleaseSRWLockShared( &st->lock );
            if (st->status_hwnd) SetWindowTextW( st->status_hwnd, err );
            if (st->btn_retry) EnableWindow( st->btn_retry, TRUE );
        }
        return 0;
    case WM_COMMAND:
    {
        WORD id = LOWORD( wparam );
        if (id == WEBCORE_BTN_CANCEL_ID || id == IDCANCEL)
        {
            wc_signin_finish( hwnd, st, WebTokenRequestStatus_UserCancel );
            return 0;
        }
        if (id == WEBCORE_BTN_OPEN_ID || id == IDOK)
        {
            if (st && st->has_code)
            {
                WCHAR code[64], uri[512];
                AcquireSRWLockShared( &st->lock );
                lstrcpynW( code, st->user_code, ARRAY_SIZE( code ) );
                lstrcpynW( uri, st->verification_uri, ARRAY_SIZE( uri ) );
                ReleaseSRWLockShared( &st->lock );
                copy_wstr_to_clipboard( hwnd, code );
                ShellExecuteW( hwnd, L"open", uri, NULL, NULL, SW_SHOWNORMAL );
                if (st->status_hwnd)
                    SetWindowTextW( st->status_hwnd, L"Code copied & browser opened. Paste the code and sign in..." );
            }
            return 0;
        }
        if (id == WEBCORE_BTN_COPY_ID)
        {
            if (st && st->has_code)
            {
                WCHAR code[64];
                AcquireSRWLockShared( &st->lock );
                lstrcpynW( code, st->user_code, ARRAY_SIZE( code ) );
                ReleaseSRWLockShared( &st->lock );
                copy_wstr_to_clipboard( hwnd, code );
                if (st->status_hwnd)
                    SetWindowTextW( st->status_hwnd, L"Code copied to clipboard! Waiting for sign-in in your browser..." );
            }
            return 0;
        }
        if (id == WEBCORE_BTN_RETRY_ID)
        {
            if (st)
            {
                if (st->code_hwnd) SetWindowTextW( st->code_hwnd, L"Loading..." );
                if (st->status_hwnd) SetWindowTextW( st->status_hwnd, L"Requesting a new sign-in code from Microsoft..." );
                if (st->btn_open) EnableWindow( st->btn_open, FALSE );
                if (st->btn_copy) EnableWindow( st->btn_copy, FALSE );
                if (st->btn_retry) EnableWindow( st->btn_retry, FALSE );
                wc_start_oauth_worker( st );
            }
            return 0;
        }
        break;
    }
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE)
        {
            wc_signin_finish( hwnd, st, WebTokenRequestStatus_UserCancel );
            return 0;
        }
        break;
    case WM_CLOSE:
        wc_signin_finish( hwnd, st, WebTokenRequestStatus_UserCancel );
        return 0;
    case WM_NCDESTROY:
        if (st)
        {
            st->dlg_hwnd = NULL;
            if (!st->completed) wc_signin_finish( NULL, st, WebTokenRequestStatus_UserCancel );
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            wc_signin_release( st );
        }
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

static HWND wc_create_signin_window( struct wc_signin_state *st )
{
    static const WCHAR cls[] = L"WineWebCoreSignInDialog";
    static LONG registered = 0;
    RECT orc;
    int win_w = 480, win_h = 286, x = 200, y = 180;
    HWND hwnd, ctrl, parent_hwnd = NULL;

    if (!InterlockedCompareExchange( &registered, 1, 0 ))
    {
        WNDCLASSW wc;
        memset( &wc, 0, sizeof(wc) );
        wc.lpfnWndProc = wc_signin_wndproc;
        wc.hInstance = GetModuleHandleW( NULL );
        wc.hCursor = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
        wc.hbrBackground = (HBRUSH)GetStockObject( WHITE_BRUSH );
        wc.lpszClassName = cls;
        RegisterClassW( &wc );
    }

    if (st->owner_hwnd && IsWindow( st->owner_hwnd ) && IsWindowVisible( st->owner_hwnd ) &&
        GetWindowRect( st->owner_hwnd, &orc ) && (orc.right - orc.left) >= 100 && (orc.bottom - orc.top) >= 100)
    {
        x = orc.left + ((orc.right - orc.left) - win_w) / 2;
        y = orc.top + ((orc.bottom - orc.top) - win_h) / 2;
        parent_hwnd = st->owner_hwnd;
    }
    else
    {
        int scr_w = GetSystemMetrics( SM_CXSCREEN );
        int scr_h = GetSystemMetrics( SM_CYSCREEN );
        if (scr_w > win_w) x = (scr_w - win_w) / 2;
        if (scr_h > win_h) y = (scr_h - win_h) / 2;
    }

    st->bg_brush = CreateSolidBrush( RGB( 255, 255, 255 ) );
    st->title_font = CreateFontW( -20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI" );
    st->code_font = CreateFontW( -24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas" );
    st->body_font = CreateFontW( -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI" );

    hwnd = CreateWindowExW( WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, cls, L"Microsoft account",
                            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                            x, y, win_w, win_h, parent_hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (!hwnd) return NULL;

    st->dlg_hwnd = hwnd;
    wc_signin_addref( st );
    SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)st );

    ctrl = CreateWindowExW( 0, L"STATIC", st->provider_name, WS_CHILD | WS_VISIBLE | SS_LEFT,
                            24, 16, win_w - 64, 28, hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (ctrl && st->title_font) SendMessageW( ctrl, WM_SETFONT, (WPARAM)st->title_font, FALSE );

    st->url_hwnd = CreateWindowExW( 0, L"STATIC",
                                    L"1. Open https://www.microsoft.com/link in your browser, then enter this code:",
                                    WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    24, 52, win_w - 64, 36, hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (st->url_hwnd && st->body_font) SendMessageW( st->url_hwnd, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    st->code_hwnd = CreateWindowExW( WS_EX_CLIENTEDGE, L"EDIT", L"Loading...",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_CENTER | ES_READONLY,
                                     24, 94, win_w - 64, 42,
                                     hwnd, (HMENU)(UINT_PTR)WEBCORE_EDIT_CODE_ID,
                                     GetModuleHandleW( NULL ), NULL );
    if (st->code_hwnd && st->code_font) SendMessageW( st->code_hwnd, WM_SETFONT, (WPARAM)st->code_font, FALSE );

    st->status_hwnd = CreateWindowExW( 0, L"STATIC", L"Connecting to Microsoft sign-in service...",
                                       WS_CHILD | WS_VISIBLE | SS_LEFT,
                                       24, 146, win_w - 64, 40, hwnd, NULL, GetModuleHandleW( NULL ), NULL );
    if (st->status_hwnd && st->body_font) SendMessageW( st->status_hwnd, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    st->btn_open = CreateWindowExW( 0, L"BUTTON", L"Open Browser",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED | BS_DEFPUSHBUTTON,
                                    24, 198, 120, 32,
                                    hwnd, (HMENU)(UINT_PTR)WEBCORE_BTN_OPEN_ID,
                                    GetModuleHandleW( NULL ), NULL );
    if (st->btn_open && st->body_font) SendMessageW( st->btn_open, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    st->btn_copy = CreateWindowExW( 0, L"BUTTON", L"Copy Code",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED | BS_PUSHBUTTON,
                                    154, 198, 96, 32,
                                    hwnd, (HMENU)(UINT_PTR)WEBCORE_BTN_COPY_ID,
                                    GetModuleHandleW( NULL ), NULL );
    if (st->btn_copy && st->body_font) SendMessageW( st->btn_copy, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    st->btn_retry = CreateWindowExW( 0, L"BUTTON", L"New Code",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED | BS_PUSHBUTTON,
                                     260, 198, 90, 32,
                                     hwnd, (HMENU)(UINT_PTR)WEBCORE_BTN_RETRY_ID,
                                     GetModuleHandleW( NULL ), NULL );
    if (st->btn_retry && st->body_font) SendMessageW( st->btn_retry, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    ctrl = CreateWindowExW( 0, L"BUTTON", L"Cancel",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                            360, 198, 84, 32,
                            hwnd, (HMENU)(UINT_PTR)WEBCORE_BTN_CANCEL_ID,
                            GetModuleHandleW( NULL ), NULL );
    if (ctrl && st->body_font) SendMessageW( ctrl, WM_SETFONT, (WPARAM)st->body_font, FALSE );

    ShowWindow( hwnd, SW_SHOW );
    UpdateWindow( hwnd );
    SetForegroundWindow( hwnd );
    wc_start_oauth_worker( st );
    return hwnd;
}

static DWORD WINAPI wc_signin_thread_proc( void *param )
{
    struct wc_signin_state *st = param;
    HWND hwnd = wc_create_signin_window( st );
    MSG msg;

    if (!hwnd)
    {
        wc_signin_finish( NULL, st, WebTokenRequestStatus_UserCancel );
        wc_signin_release( st );
        return 0;
    }

    while (IsWindow( hwnd ) && GetMessageW( &msg, NULL, 0, 0 ) > 0)
    {
        if (!IsDialogMessageW( hwnd, &msg ))
        {
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }
    }
    wc_signin_release( st );
    return 0;
}

static HRESULT request_token_interactive_for_window( HWND hint_hwnd, IWebTokenRequest *request,
                                                     IAsyncOperation_WebTokenRequestResult **async_info )
{
    HWND owner;
    void *op = NULL;
    struct wc_signin_state *st;
    IWebAccountProvider *prov = NULL;
    HSTRING hscope = NULL, hcid = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    if (!request) return E_INVALIDARG;

    if (hint_hwnd && IsWindow( hint_hwnd ))
        owner = hint_hwnd;
    else
        owner = wc_find_interactive_owner();
    if (!owner)
        return complete_token_request( WebTokenRequestStatus_UserCancel, async_info );

    hr = webcore_async_op_create_pending( &IID_IAsyncOperation_WebTokenRequestResult, &op );
    if (FAILED(hr)) return hr;

    st = calloc( 1, sizeof(*st) );
    if (!st)
    {
        IUnknown_Release( (IUnknown *)op );
        return E_OUTOFMEMORY;
    }

    st->ref = 1;
    InitializeSRWLock( &st->lock );
    st->cancel_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    st->async_op = op;
    IUnknown_AddRef( (IUnknown *)op );
    st->owner_hwnd = owner;
    lstrcpynW( st->provider_name, L"Sign in to Microsoft account", ARRAY_SIZE( st->provider_name ) );

    if (SUCCEEDED(IWebTokenRequest_get_WebAccountProvider( request, &prov )) && prov)
    {
        st->provider = prov;
        get_provider_strings( prov, st->provider_id, ARRAY_SIZE( st->provider_id ),
                              st->authority, ARRAY_SIZE( st->authority ),
                              st->provider_name, ARRAY_SIZE( st->provider_name ) );
        if (!st->provider_name[0])
            lstrcpynW( st->provider_name, L"Sign in to Microsoft account", ARRAY_SIZE( st->provider_name ) );
    }
    if (SUCCEEDED(IWebTokenRequest_get_Scope( request, &hscope )) && hscope)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( hscope, NULL );
        if (s) lstrcpynW( st->scope, s, ARRAY_SIZE( st->scope ) );
        WindowsDeleteString( hscope );
    }
    if (SUCCEEDED(IWebTokenRequest_get_ClientId( request, &hcid )) && hcid)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( hcid, NULL );
        if (s) lstrcpynW( st->client_id, s, ARRAY_SIZE( st->client_id ) );
        WindowsDeleteString( hcid );
    }

    if (GetWindowThreadProcessId( owner, NULL ) == GetCurrentThreadId() && IsWindowVisible( owner ))
    {
        HWND hwnd = wc_create_signin_window( st );
        wc_signin_release( st );
        if (!hwnd)
        {
            IUnknown_Release( (IUnknown *)op );
            return complete_token_request( WebTokenRequestStatus_UserCancel, async_info );
        }
    }
    else
    {
        HANDLE thr = CreateThread( NULL, 0, wc_signin_thread_proc, st, 0, NULL );
        if (!thr)
        {
            wc_signin_finish( NULL, st, WebTokenRequestStatus_UserCancel );
            wc_signin_release( st );
            IUnknown_Release( (IUnknown *)op );
            return complete_token_request( WebTokenRequestStatus_UserCancel, async_info );
        }
        CloseHandle( thr );
    }

    *async_info = (IAsyncOperation_WebTokenRequestResult *)op;
    return S_OK;
}

static HRESULT request_token_interactive( IWebTokenRequest *request, IAsyncOperation_WebTokenRequestResult **async_info )
{
    return request_token_interactive_for_window( NULL, request, async_info );
}

static HRESULT WINAPI s1_RequestTokenAsync( IWebAuthenticationCoreManagerStatics *iface,
                                            IWebTokenRequest *request,
                                            IAsyncOperation_WebTokenRequestResult **async_info )
{
    TRACE( "iface %p, request %p, async_info %p.\n", iface, request, async_info );
    trace_web_token_request( "RequestTokenAsync", request );
    return request_token_interactive( request, async_info );
}

static HRESULT WINAPI s1_RequestTokenWithWebAccountAsync( IWebAuthenticationCoreManagerStatics *iface,
                                                          IWebTokenRequest *request,
                                                          IWebAccount *web_account,
                                                          IAsyncOperation_WebTokenRequestResult **async_info )
{
    TRACE( "iface %p, request %p, web_account %p, async_info %p.\n", iface, request, web_account, async_info );
    trace_web_token_request( "RequestTokenWithWebAccountAsync", request );
    return request_token_interactive( request, async_info );
}

static HRESULT WINAPI s1_FindAccountAsync( IWebAuthenticationCoreManagerStatics *iface,
                                           IWebAccountProvider *provider, HSTRING web_account_id,
                                           IAsyncOperation_WebAccount **async_info )
{
    WCHAR prov_id[256], authority[128];
    const WCHAR *id_str = web_account_id ? WindowsGetStringRawBuffer( web_account_id, NULL ) : NULL;
    struct webcore_stored_account stored;
    IWebAccount *acct = NULL;

    TRACE( "iface %p, provider %p, web_account_id %s, async_info %p.\n",
           iface, provider, debugstr_hstring( web_account_id ), async_info );
    if (!async_info) return E_POINTER;
    if (!provider) return E_INVALIDARG;

    get_provider_strings( provider, prov_id, ARRAY_SIZE( prov_id ), authority, ARRAY_SIZE( authority ), NULL, 0 );
    if (id_str && id_str[0] && webcore_store_load_account( prov_id, authority, id_str, &stored ))
    {
        webcore_web_account_create( provider, stored.account_id, stored.user_name,
                                    stored.display_name, stored.authority, &acct );
        webcore_stored_account_free( &stored );
    }
    return webcore_async_op_create( &IID_IAsyncOperation_WebAccount, S_OK, (IUnknown *)acct, (void **)async_info );
}

static HRESULT find_provider_async_common( HSTRING provider_id, HSTRING authority, IUser *user,
                                           IAsyncOperation_WebAccountProvider **async_info )
{
    IWebAccountProvider *provider = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    hr = resolve_builtin_provider( provider_id, authority, user, &provider );
    if (FAILED(hr)) return hr;
    return webcore_async_op_create( &IID_IAsyncOperation_WebAccountProvider, S_OK, (IUnknown *)provider, (void **)async_info );
}

static HRESULT WINAPI s1_FindAccountProviderAsync( IWebAuthenticationCoreManagerStatics *iface,
                                                   HSTRING provider_id,
                                                   IAsyncOperation_WebAccountProvider **async_info )
{
    TRACE( "iface %p, provider_id %s, async_info %p.\n", iface, debugstr_hstring( provider_id ), async_info );
    return find_provider_async_common( provider_id, NULL, NULL, async_info );
}

static HRESULT WINAPI s1_FindAccountProviderWithAuthorityAsync( IWebAuthenticationCoreManagerStatics *iface,
                                                                HSTRING provider_id, HSTRING authority,
                                                                IAsyncOperation_WebAccountProvider **async_info )
{
    TRACE( "iface %p, provider_id %s, authority %s, async_info %p.\n",
           iface, debugstr_hstring( provider_id ), debugstr_hstring( authority ), async_info );
    return find_provider_async_common( provider_id, authority, NULL, async_info );
}

static const IWebAuthenticationCoreManagerStaticsVtbl s1_vtbl =
{
    s1_QI, s1_AddRef, s1_Release, s1_GetIids, s1_GetRCN, s1_GetTL,
    s1_GetTokenSilentlyAsync,
    s1_GetTokenSilentlyWithWebAccountAsync,
    s1_RequestTokenAsync,
    s1_RequestTokenWithWebAccountAsync,
    s1_FindAccountAsync,
    s1_FindAccountProviderAsync,
    s1_FindAccountProviderWithAuthorityAsync,
};

/* Statics 2 */
static HRESULT WINAPI s2_QI( IWebAuthenticationCoreManagerStatics2 *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_s2( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI s2_AddRef( IWebAuthenticationCoreManagerStatics2 *i ) { return mgr_AddRef( &mgr_from_s2( i )->IActivationFactory_iface ); }
static ULONG WINAPI s2_Release( IWebAuthenticationCoreManagerStatics2 *i ) { return mgr_Release( &mgr_from_s2( i )->IActivationFactory_iface ); }
static HRESULT WINAPI s2_GetIids( IWebAuthenticationCoreManagerStatics2 *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_s2( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI s2_GetRCN( IWebAuthenticationCoreManagerStatics2 *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_s2( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI s2_GetTL( IWebAuthenticationCoreManagerStatics2 *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_s2( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI s2_FindAccountProviderWithAuthorityForUserAsync( IWebAuthenticationCoreManagerStatics2 *iface,
                                                                       HSTRING provider_id, HSTRING authority,
                                                                       IUser *user,
                                                                       IAsyncOperation_WebAccountProvider **async_info )
{
    TRACE( "iface %p, provider_id %s, authority %s, user %p, async_info %p.\n",
           iface, debugstr_hstring( provider_id ), debugstr_hstring( authority ), user, async_info );
    return find_provider_async_common( provider_id, authority, user, async_info );
}

static const IWebAuthenticationCoreManagerStatics2Vtbl s2_vtbl =
{
    s2_QI, s2_AddRef, s2_Release, s2_GetIids, s2_GetRCN, s2_GetTL,
    s2_FindAccountProviderWithAuthorityForUserAsync,
};

/* Statics 3 */
static HRESULT WINAPI s3_QI( IWebAuthenticationCoreManagerStatics3 *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_s3( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI s3_AddRef( IWebAuthenticationCoreManagerStatics3 *i ) { return mgr_AddRef( &mgr_from_s3( i )->IActivationFactory_iface ); }
static ULONG WINAPI s3_Release( IWebAuthenticationCoreManagerStatics3 *i ) { return mgr_Release( &mgr_from_s3( i )->IActivationFactory_iface ); }
static HRESULT WINAPI s3_GetIids( IWebAuthenticationCoreManagerStatics3 *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_s3( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI s3_GetRCN( IWebAuthenticationCoreManagerStatics3 *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_s3( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI s3_GetTL( IWebAuthenticationCoreManagerStatics3 *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_s3( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI s3_CreateWebAccountMonitor( IWebAuthenticationCoreManagerStatics3 *iface,
                                                  IIterable_WebAccount *web_accounts,
                                                  IWebAccountMonitor **result )
{
    TRACE( "iface %p, web_accounts %p, result %p.\n", iface, web_accounts, result );
    return web_account_monitor_create( result );
}

static const IWebAuthenticationCoreManagerStatics3Vtbl s3_vtbl =
{
    s3_QI, s3_AddRef, s3_Release, s3_GetIids, s3_GetRCN, s3_GetTL,
    s3_CreateWebAccountMonitor,
};

/* Statics 4 */
static HRESULT WINAPI s4_QI( IWebAuthenticationCoreManagerStatics4 *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_s4( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI s4_AddRef( IWebAuthenticationCoreManagerStatics4 *i ) { return mgr_AddRef( &mgr_from_s4( i )->IActivationFactory_iface ); }
static ULONG WINAPI s4_Release( IWebAuthenticationCoreManagerStatics4 *i ) { return mgr_Release( &mgr_from_s4( i )->IActivationFactory_iface ); }
static HRESULT WINAPI s4_GetIids( IWebAuthenticationCoreManagerStatics4 *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_s4( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI s4_GetRCN( IWebAuthenticationCoreManagerStatics4 *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_s4( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI s4_GetTL( IWebAuthenticationCoreManagerStatics4 *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_s4( i )->IActivationFactory_iface, l ); }

static HRESULT complete_find_all_accounts( IWebAccountProvider *provider, IAsyncOperation_FindAllAccountsResult **operation )
{
    IFindAllAccountsResult *res = NULL;
    WCHAR prov_id[256], authority[128];
    struct webcore_stored_account *stored_list = NULL;
    IWebAccount **accounts = NULL;
    UINT32 count, actual = 0, i;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;

    get_provider_strings( provider, prov_id, ARRAY_SIZE( prov_id ), authority, ARRAY_SIZE( authority ), NULL, 0 );
    count = webcore_store_list_accounts( prov_id, authority, &stored_list );
    if (count > 0)
    {
        accounts = calloc( count, sizeof(*accounts) );
        if (accounts)
        {
            for (i = 0; i < count; i++)
            {
                if (SUCCEEDED(webcore_web_account_create( provider, stored_list[i].account_id,
                                                          stored_list[i].user_name,
                                                          stored_list[i].display_name,
                                                          stored_list[i].authority, &accounts[actual] )))
                    actual++;
            }
        }
        for (i = 0; i < count; i++) webcore_stored_account_free( &stored_list[i] );
        free( stored_list );
    }

    hr = find_all_accounts_result_create( FindAllWebAccountsStatus_Success, NULL, accounts, actual, &res );
    if (accounts)
    {
        for (i = 0; i < actual; i++) IWebAccount_Release( accounts[i] );
        free( accounts );
    }
    if (FAILED(hr)) return hr;
    return webcore_async_op_create( &IID_IAsyncOperation_FindAllAccountsResult, S_OK, (IUnknown *)res, (void **)operation );
}

static HRESULT WINAPI s4_FindAllAccountsAsync( IWebAuthenticationCoreManagerStatics4 *iface,
                                               IWebAccountProvider *provider,
                                               IAsyncOperation_FindAllAccountsResult **operation )
{
    TRACE( "iface %p, provider %p, operation %p.\n", iface, provider, operation );
    if (!operation) return E_POINTER;
    if (!provider) return E_INVALIDARG;
    return complete_find_all_accounts( provider, operation );
}

static HRESULT WINAPI s4_FindAllAccountsWithClientIdAsync( IWebAuthenticationCoreManagerStatics4 *iface,
                                                           IWebAccountProvider *provider, HSTRING client_id,
                                                           IAsyncOperation_FindAllAccountsResult **operation )
{
    TRACE( "iface %p, provider %p, client_id %s, operation %p.\n",
           iface, provider, debugstr_hstring( client_id ), operation );
    if (!operation) return E_POINTER;
    if (!provider) return E_INVALIDARG;
    return complete_find_all_accounts( provider, operation );
}

static HRESULT WINAPI s4_FindSystemAccountProviderAsync( IWebAuthenticationCoreManagerStatics4 *iface,
                                                         HSTRING provider_id,
                                                         IAsyncOperation_WebAccountProvider **operation )
{
    TRACE( "iface %p, provider_id %s, operation %p.\n", iface, debugstr_hstring( provider_id ), operation );
    return find_provider_async_common( provider_id, NULL, NULL, operation );
}

static HRESULT WINAPI s4_FindSystemAccountProviderWithAuthorityAsync( IWebAuthenticationCoreManagerStatics4 *iface,
                                                                      HSTRING provider_id, HSTRING authority,
                                                                      IAsyncOperation_WebAccountProvider **operation )
{
    TRACE( "iface %p, provider_id %s, authority %s, operation %p.\n",
           iface, debugstr_hstring( provider_id ), debugstr_hstring( authority ), operation );
    return find_provider_async_common( provider_id, authority, NULL, operation );
}

static HRESULT WINAPI s4_FindSystemAccountProviderWithAuthorityForUserAsync( IWebAuthenticationCoreManagerStatics4 *iface,
                                                                             HSTRING provider_id, HSTRING authority,
                                                                             IUser *user,
                                                                             IAsyncOperation_WebAccountProvider **operation )
{
    TRACE( "iface %p, provider_id %s, authority %s, user %p, operation %p.\n",
           iface, debugstr_hstring( provider_id ), debugstr_hstring( authority ), user, operation );
    return find_provider_async_common( provider_id, authority, user, operation );
}

static const IWebAuthenticationCoreManagerStatics4Vtbl s4_vtbl =
{
    s4_QI, s4_AddRef, s4_Release, s4_GetIids, s4_GetRCN, s4_GetTL,
    s4_FindAllAccountsAsync,
    s4_FindAllAccountsWithClientIdAsync,
    s4_FindSystemAccountProviderAsync,
    s4_FindSystemAccountProviderWithAuthorityAsync,
    s4_FindSystemAccountProviderWithAuthorityForUserAsync,
};

/* Statics 5 */
static HRESULT WINAPI s5_QI( local_IWebAuthenticationCoreManagerStatics5 *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_s5( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI s5_AddRef( local_IWebAuthenticationCoreManagerStatics5 *i ) { return mgr_AddRef( &mgr_from_s5( i )->IActivationFactory_iface ); }
static ULONG WINAPI s5_Release( local_IWebAuthenticationCoreManagerStatics5 *i ) { return mgr_Release( &mgr_from_s5( i )->IActivationFactory_iface ); }
static HRESULT WINAPI s5_GetIids( local_IWebAuthenticationCoreManagerStatics5 *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_s5( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI s5_GetRCN( local_IWebAuthenticationCoreManagerStatics5 *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_s5( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI s5_GetTL( local_IWebAuthenticationCoreManagerStatics5 *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_s5( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI s5_AddAccountWithTransferTokenAsync( local_IWebAuthenticationCoreManagerStatics5 *iface,
                                                           IInspectable *request, IInspectable **operation )
{
    FIXME( "iface %p, request %p, operation %p stub!\n", iface, request, operation );
    if (operation) *operation = NULL;
    return E_NOTIMPL;
}

static const struct local_IWebAuthenticationCoreManagerStatics5Vtbl s5_vtbl =
{
    s5_QI, s5_AddRef, s5_Release, s5_GetIids, s5_GetRCN, s5_GetTL,
    s5_AddAccountWithTransferTokenAsync,
};

/* Interop */
static HRESULT WINAPI interop_QI( local_IWebAuthenticationCoreManagerInterop *i, REFIID iid, void **o ) { return mgr_QueryInterface( &mgr_from_interop( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI interop_AddRef( local_IWebAuthenticationCoreManagerInterop *i ) { return mgr_AddRef( &mgr_from_interop( i )->IActivationFactory_iface ); }
static ULONG WINAPI interop_Release( local_IWebAuthenticationCoreManagerInterop *i ) { return mgr_Release( &mgr_from_interop( i )->IActivationFactory_iface ); }
static HRESULT WINAPI interop_GetIids( local_IWebAuthenticationCoreManagerInterop *i, ULONG *c, IID **id ) { return mgr_GetIids( &mgr_from_interop( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI interop_GetRCN( local_IWebAuthenticationCoreManagerInterop *i, HSTRING *n ) { return mgr_GetRCN( &mgr_from_interop( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI interop_GetTL( local_IWebAuthenticationCoreManagerInterop *i, TrustLevel *l ) { return mgr_GetTL( &mgr_from_interop( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI interop_RequestTokenForWindowAsync( local_IWebAuthenticationCoreManagerInterop *iface,
                                                          HWND app_window, IInspectable *request_insp,
                                                          REFIID riid, void **async_info )
{
    IWebTokenRequest *request = NULL;
    IAsyncOperation_WebTokenRequestResult *op = NULL;
    HRESULT hr;

    TRACE( "iface %p, app_window %p, request %p, riid %s, async_info %p.\n",
           iface, app_window, request_insp, debugstr_guid( riid ), async_info );

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!request_insp || !riid) return E_INVALIDARG;

    hr = IInspectable_QueryInterface( request_insp, &IID_IWebTokenRequest, (void **)&request );
    if (FAILED(hr)) return hr;

    trace_web_token_request( "RequestTokenForWindowAsync", request );
    hr = request_token_interactive_for_window( app_window, request, &op );
    IWebTokenRequest_Release( request );
    if (FAILED(hr)) return hr;

    hr = IAsyncOperation_WebTokenRequestResult_QueryInterface( op, riid, async_info );
    IAsyncOperation_WebTokenRequestResult_Release( op );
    return hr;
}

static HRESULT WINAPI interop_RequestTokenWithWebAccountForWindowAsync( local_IWebAuthenticationCoreManagerInterop *iface,
                                                                        HWND app_window, IInspectable *request_insp,
                                                                        IInspectable *web_account_insp,
                                                                        REFIID riid, void **async_info )
{
    IWebTokenRequest *request = NULL;
    IAsyncOperation_WebTokenRequestResult *op = NULL;
    HRESULT hr;

    TRACE( "iface %p, app_window %p, request %p, web_account %p, riid %s, async_info %p.\n",
           iface, app_window, request_insp, web_account_insp, debugstr_guid( riid ), async_info );

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!request_insp || !riid) return E_INVALIDARG;

    hr = IInspectable_QueryInterface( request_insp, &IID_IWebTokenRequest, (void **)&request );
    if (FAILED(hr)) return hr;

    trace_web_token_request( "RequestTokenWithWebAccountForWindowAsync", request );
    hr = request_token_interactive_for_window( app_window, request, &op );
    IWebTokenRequest_Release( request );
    if (FAILED(hr)) return hr;

    hr = IAsyncOperation_WebTokenRequestResult_QueryInterface( op, riid, async_info );
    IAsyncOperation_WebTokenRequestResult_Release( op );
    return hr;
}

static const struct local_IWebAuthenticationCoreManagerInteropVtbl interop_vtbl =
{
    interop_QI, interop_AddRef, interop_Release, interop_GetIids, interop_GetRCN, interop_GetTL,
    interop_RequestTokenForWindowAsync,
    interop_RequestTokenWithWebAccountForWindowAsync,
};

static struct manager_statics mgr_statics_singleton =
{
    { &mgr_af_vtbl },
    { &s1_vtbl },
    { &s2_vtbl },
    { &s3_vtbl },
    { &s4_vtbl },
    { &s5_vtbl },
    { &interop_vtbl },
    1,
};

IActivationFactory *web_auth_core_manager_factory = &mgr_statics_singleton.IActivationFactory_iface;
