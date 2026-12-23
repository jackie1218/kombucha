/*
 * WinRT Windows.Security.Authentication.Web.Core - Token, Result & Monitor Classes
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webcore);

/* =====================================================================
 * WebProviderError
 * ===================================================================== */
struct web_provider_error
{
    IWebProviderError IWebProviderError_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 error_code;
    HSTRING error_message;
    IMap_HSTRING_HSTRING *properties;
};

static inline struct web_provider_error *wpe_from_iface( IWebProviderError *i )
{
    return CONTAINING_RECORD( i, struct web_provider_error, IWebProviderError_iface );
}

static HRESULT WINAPI wpe_QueryInterface( IWebProviderError *iface, REFIID iid, void **out )
{
    struct web_provider_error *impl = wpe_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebProviderError ))
    {
        *out = &impl->IWebProviderError_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wpe_AddRef( IWebProviderError *i ) { return InterlockedIncrement( &wpe_from_iface( i )->ref ); }
static ULONG WINAPI wpe_Release( IWebProviderError *i )
{
    struct web_provider_error *impl = wpe_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->error_message );
        if (impl->properties) IMap_HSTRING_HSTRING_Release( impl->properties );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wpe_GetIids( IWebProviderError *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebProviderError };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI wpe_GetRuntimeClassName( IWebProviderError *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_WebProviderError;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI wpe_GetTrustLevel( IWebProviderError *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI wpe_get_ErrorCode( IWebProviderError *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = wpe_from_iface( iface )->error_code;
    return S_OK;
}

static HRESULT WINAPI wpe_get_ErrorMessage( IWebProviderError *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( wpe_from_iface( iface )->error_message, value );
}

static HRESULT WINAPI wpe_get_Properties( IWebProviderError *iface, IMap_HSTRING_HSTRING **value )
{
    struct web_provider_error *impl = wpe_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->properties;
    IMap_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static const IWebProviderErrorVtbl wpe_vtbl =
{
    wpe_QueryInterface, wpe_AddRef, wpe_Release, wpe_GetIids, wpe_GetRuntimeClassName, wpe_GetTrustLevel,
    wpe_get_ErrorCode, wpe_get_ErrorMessage, wpe_get_Properties,
};

struct wpe_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebProviderErrorFactory IWebProviderErrorFactory_iface;
    LONG ref;
};

static inline struct wpe_factory *wpef_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct wpe_factory, IActivationFactory_iface ); }
static inline struct wpe_factory *wpef_from_f( IWebProviderErrorFactory *i ) { return CONTAINING_RECORD( i, struct wpe_factory, IWebProviderErrorFactory_iface ); }

static HRESULT WINAPI wpef_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct wpe_factory *impl = wpef_from_af( iface );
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
    if (IsEqualGUID( iid, &IID_IWebProviderErrorFactory ))
    {
        *out = &impl->IWebProviderErrorFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wpef_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &wpef_from_af( i )->ref ); }
static ULONG WINAPI wpef_Release( IActivationFactory *i ) { return InterlockedDecrement( &wpef_from_af( i )->ref ); }
static HRESULT WINAPI wpef_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IWebProviderErrorFactory };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI wpef_GetRCN( IActivationFactory *i, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI wpef_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI wpef_ActivateInstance( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl wpef_vtbl =
{
    wpef_QueryInterface, wpef_AddRef, wpef_Release, wpef_GetIids, wpef_GetRCN, wpef_GetTL, wpef_ActivateInstance,
};

static HRESULT WINAPI wpeff_QI( IWebProviderErrorFactory *i, REFIID iid, void **o ) { return wpef_QueryInterface( &wpef_from_f( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI wpeff_AddRef( IWebProviderErrorFactory *i ) { return wpef_AddRef( &wpef_from_f( i )->IActivationFactory_iface ); }
static ULONG WINAPI wpeff_Release( IWebProviderErrorFactory *i ) { return wpef_Release( &wpef_from_f( i )->IActivationFactory_iface ); }
static HRESULT WINAPI wpeff_GetIids( IWebProviderErrorFactory *i, ULONG *c, IID **id ) { return wpef_GetIids( &wpef_from_f( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI wpeff_GetRCN( IWebProviderErrorFactory *i, HSTRING *n ) { return wpef_GetRCN( &wpef_from_f( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI wpeff_GetTL( IWebProviderErrorFactory *i, TrustLevel *l ) { return wpef_GetTL( &wpef_from_f( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI wpeff_Create( IWebProviderErrorFactory *iface, UINT32 error_code, HSTRING error_message,
                                    IWebProviderError **out )
{
    struct web_provider_error *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebProviderError_iface.lpVtbl = &wpe_vtbl;
    impl->ref = 1;
    impl->error_code = error_code;
    InterlockedIncrement( &webcore_module_ref );

    if (FAILED(hr = webcore_dup_hstring_or_empty( error_message, &impl->error_message )) ||
        FAILED(hr = webcore_string_map_create( &impl->properties )))
    {
        IWebProviderError_Release( &impl->IWebProviderError_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebProviderError_iface, &impl->ftm );
    *out = &impl->IWebProviderError_iface;
    return S_OK;
}

static const IWebProviderErrorFactoryVtbl wpeff_vtbl =
{
    wpeff_QI, wpeff_AddRef, wpeff_Release, wpeff_GetIids, wpeff_GetRCN, wpeff_GetTL, wpeff_Create,
};

static struct wpe_factory wpe_factory_singleton = { { &wpef_vtbl }, { &wpeff_vtbl }, 1 };
IActivationFactory *web_provider_error_factory = &wpe_factory_singleton.IActivationFactory_iface;

/* =====================================================================
 * WebTokenRequest
 * ===================================================================== */
struct web_token_request
{
    IWebTokenRequest IWebTokenRequest_iface;
    IWebTokenRequest2 IWebTokenRequest2_iface;
    IWebTokenRequest3 IWebTokenRequest3_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;

    IWebAccountProvider *provider;
    HSTRING scope;
    HSTRING client_id;
    WebTokenRequestPromptType prompt_type;
    IMap_HSTRING_HSTRING *properties;
    IMap_HSTRING_HSTRING *app_properties;
    HSTRING correlation_id;
};

static inline struct web_token_request *wtr_from_1( IWebTokenRequest *i ) { return CONTAINING_RECORD( i, struct web_token_request, IWebTokenRequest_iface ); }
static inline struct web_token_request *wtr_from_2( IWebTokenRequest2 *i ) { return CONTAINING_RECORD( i, struct web_token_request, IWebTokenRequest2_iface ); }
static inline struct web_token_request *wtr_from_3( IWebTokenRequest3 *i ) { return CONTAINING_RECORD( i, struct web_token_request, IWebTokenRequest3_iface ); }

static HRESULT WINAPI wtr_QueryInterface( IWebTokenRequest *iface, REFIID iid, void **out )
{
    struct web_token_request *impl = wtr_from_1( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebTokenRequest ))
    {
        *out = &impl->IWebTokenRequest_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebTokenRequest2 ))
    {
        *out = &impl->IWebTokenRequest2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebTokenRequest3 ))
    {
        *out = &impl->IWebTokenRequest3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wtr_AddRef( IWebTokenRequest *i ) { return InterlockedIncrement( &wtr_from_1( i )->ref ); }
static ULONG WINAPI wtr_Release( IWebTokenRequest *i )
{
    struct web_token_request *impl = wtr_from_1( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->provider) IWebAccountProvider_Release( impl->provider );
        WindowsDeleteString( impl->scope );
        WindowsDeleteString( impl->client_id );
        if (impl->properties) IMap_HSTRING_HSTRING_Release( impl->properties );
        if (impl->app_properties) IMap_HSTRING_HSTRING_Release( impl->app_properties );
        WindowsDeleteString( impl->correlation_id );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wtr_GetIids( IWebTokenRequest *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebTokenRequest, IID_IWebTokenRequest2, IID_IWebTokenRequest3 };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI wtr_GetRCN( IWebTokenRequest *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_WebTokenRequest;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI wtr_GetTL( IWebTokenRequest *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI wtr_get_WebAccountProvider( IWebTokenRequest *iface, IWebAccountProvider **value )
{
    struct web_token_request *impl = wtr_from_1( iface );
    if (!value) return E_POINTER;
    *value = impl->provider;
    if (*value) IWebAccountProvider_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wtr_get_Scope( IWebTokenRequest *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( wtr_from_1( iface )->scope, value );
}

static HRESULT WINAPI wtr_get_ClientId( IWebTokenRequest *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( wtr_from_1( iface )->client_id, value );
}

static HRESULT WINAPI wtr_get_PromptType( IWebTokenRequest *iface, WebTokenRequestPromptType *value )
{
    if (!value) return E_POINTER;
    *value = wtr_from_1( iface )->prompt_type;
    return S_OK;
}

static HRESULT WINAPI wtr_get_Properties( IWebTokenRequest *iface, IMap_HSTRING_HSTRING **value )
{
    struct web_token_request *impl = wtr_from_1( iface );
    if (!value) return E_POINTER;
    *value = impl->properties;
    IMap_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static const IWebTokenRequestVtbl wtr_vtbl =
{
    wtr_QueryInterface, wtr_AddRef, wtr_Release, wtr_GetIids, wtr_GetRCN, wtr_GetTL,
    wtr_get_WebAccountProvider, wtr_get_Scope, wtr_get_ClientId, wtr_get_PromptType, wtr_get_Properties,
};

static HRESULT WINAPI wtr2_QI( IWebTokenRequest2 *i, REFIID iid, void **o ) { return wtr_QueryInterface( &wtr_from_2( i )->IWebTokenRequest_iface, iid, o ); }
static ULONG WINAPI wtr2_AddRef( IWebTokenRequest2 *i ) { return wtr_AddRef( &wtr_from_2( i )->IWebTokenRequest_iface ); }
static ULONG WINAPI wtr2_Release( IWebTokenRequest2 *i ) { return wtr_Release( &wtr_from_2( i )->IWebTokenRequest_iface ); }
static HRESULT WINAPI wtr2_GetIids( IWebTokenRequest2 *i, ULONG *c, IID **id ) { return wtr_GetIids( &wtr_from_2( i )->IWebTokenRequest_iface, c, id ); }
static HRESULT WINAPI wtr2_GetRCN( IWebTokenRequest2 *i, HSTRING *n ) { return wtr_GetRCN( &wtr_from_2( i )->IWebTokenRequest_iface, n ); }
static HRESULT WINAPI wtr2_GetTL( IWebTokenRequest2 *i, TrustLevel *l ) { return wtr_GetTL( &wtr_from_2( i )->IWebTokenRequest_iface, l ); }

static HRESULT WINAPI wtr2_get_AppProperties( IWebTokenRequest2 *iface, IMap_HSTRING_HSTRING **value )
{
    struct web_token_request *impl = wtr_from_2( iface );
    if (!value) return E_POINTER;
    *value = impl->app_properties;
    IMap_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static const IWebTokenRequest2Vtbl wtr2_vtbl =
{
    wtr2_QI, wtr2_AddRef, wtr2_Release, wtr2_GetIids, wtr2_GetRCN, wtr2_GetTL,
    wtr2_get_AppProperties,
};

static HRESULT WINAPI wtr3_QI( IWebTokenRequest3 *i, REFIID iid, void **o ) { return wtr_QueryInterface( &wtr_from_3( i )->IWebTokenRequest_iface, iid, o ); }
static ULONG WINAPI wtr3_AddRef( IWebTokenRequest3 *i ) { return wtr_AddRef( &wtr_from_3( i )->IWebTokenRequest_iface ); }
static ULONG WINAPI wtr3_Release( IWebTokenRequest3 *i ) { return wtr_Release( &wtr_from_3( i )->IWebTokenRequest_iface ); }
static HRESULT WINAPI wtr3_GetIids( IWebTokenRequest3 *i, ULONG *c, IID **id ) { return wtr_GetIids( &wtr_from_3( i )->IWebTokenRequest_iface, c, id ); }
static HRESULT WINAPI wtr3_GetRCN( IWebTokenRequest3 *i, HSTRING *n ) { return wtr_GetRCN( &wtr_from_3( i )->IWebTokenRequest_iface, n ); }
static HRESULT WINAPI wtr3_GetTL( IWebTokenRequest3 *i, TrustLevel *l ) { return wtr_GetTL( &wtr_from_3( i )->IWebTokenRequest_iface, l ); }

static HRESULT WINAPI wtr3_get_CorrelationId( IWebTokenRequest3 *iface, HSTRING *value )
{
    struct web_token_request *impl = wtr_from_3( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    hr = webcore_dup_hstring_or_empty( impl->correlation_id, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI wtr3_put_CorrelationId( IWebTokenRequest3 *iface, HSTRING value )
{
    struct web_token_request *impl = wtr_from_3( iface );
    HSTRING dup = NULL;
    HRESULT hr;
    if (value && FAILED(hr = WindowsDuplicateString( value, &dup ))) return hr;
    AcquireSRWLockExclusive( &impl->lock );
    WindowsDeleteString( impl->correlation_id );
    impl->correlation_id = dup;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IWebTokenRequest3Vtbl wtr3_vtbl =
{
    wtr3_QI, wtr3_AddRef, wtr3_Release, wtr3_GetIids, wtr3_GetRCN, wtr3_GetTL,
    wtr3_get_CorrelationId, wtr3_put_CorrelationId,
};

static HRESULT web_token_request_create_internal( IWebAccountProvider *provider, HSTRING scope, HSTRING client_id,
                                                  WebTokenRequestPromptType prompt_type, IWebTokenRequest **out )
{
    struct web_token_request *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!provider) return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebTokenRequest_iface.lpVtbl = &wtr_vtbl;
    impl->IWebTokenRequest2_iface.lpVtbl = &wtr2_vtbl;
    impl->IWebTokenRequest3_iface.lpVtbl = &wtr3_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->provider = provider;
    IWebAccountProvider_AddRef( provider );
    impl->prompt_type = prompt_type;
    InterlockedIncrement( &webcore_module_ref );

    if (FAILED(hr = webcore_dup_hstring_or_empty( scope, &impl->scope )) ||
        FAILED(hr = webcore_dup_hstring_or_empty( client_id, &impl->client_id )) ||
        FAILED(hr = webcore_string_map_create( &impl->properties )) ||
        FAILED(hr = webcore_string_map_create( &impl->app_properties )))
    {
        IWebTokenRequest_Release( &impl->IWebTokenRequest_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebTokenRequest_iface, &impl->ftm );
    *out = &impl->IWebTokenRequest_iface;
    return S_OK;
}

struct wtr_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebTokenRequestFactory IWebTokenRequestFactory_iface;
    LONG ref;
};

static inline struct wtr_factory *wtrf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct wtr_factory, IActivationFactory_iface ); }
static inline struct wtr_factory *wtrf_from_f( IWebTokenRequestFactory *i ) { return CONTAINING_RECORD( i, struct wtr_factory, IWebTokenRequestFactory_iface ); }

static HRESULT WINAPI wtrf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct wtr_factory *impl = wtrf_from_af( iface );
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
    if (IsEqualGUID( iid, &IID_IWebTokenRequestFactory ))
    {
        *out = &impl->IWebTokenRequestFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wtrf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &wtrf_from_af( i )->ref ); }
static ULONG WINAPI wtrf_Release( IActivationFactory *i ) { return InterlockedDecrement( &wtrf_from_af( i )->ref ); }
static HRESULT WINAPI wtrf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IWebTokenRequestFactory };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI wtrf_GetRCN( IActivationFactory *i, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI wtrf_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI wtrf_ActivateInstance( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl wtrf_vtbl =
{
    wtrf_QueryInterface, wtrf_AddRef, wtrf_Release, wtrf_GetIids, wtrf_GetRCN, wtrf_GetTL, wtrf_ActivateInstance,
};

static HRESULT WINAPI wtrff_QI( IWebTokenRequestFactory *i, REFIID iid, void **o ) { return wtrf_QueryInterface( &wtrf_from_f( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI wtrff_AddRef( IWebTokenRequestFactory *i ) { return wtrf_AddRef( &wtrf_from_f( i )->IActivationFactory_iface ); }
static ULONG WINAPI wtrff_Release( IWebTokenRequestFactory *i ) { return wtrf_Release( &wtrf_from_f( i )->IActivationFactory_iface ); }
static HRESULT WINAPI wtrff_GetIids( IWebTokenRequestFactory *i, ULONG *c, IID **id ) { return wtrf_GetIids( &wtrf_from_f( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI wtrff_GetRCN( IWebTokenRequestFactory *i, HSTRING *n ) { return wtrf_GetRCN( &wtrf_from_f( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI wtrff_GetTL( IWebTokenRequestFactory *i, TrustLevel *l ) { return wtrf_GetTL( &wtrf_from_f( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI wtrff_Create( IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                    HSTRING scope, HSTRING client_id, IWebTokenRequest **out )
{
    return web_token_request_create_internal( provider, scope, client_id, WebTokenRequestPromptType_Default, out );
}

static HRESULT WINAPI wtrff_CreateWithPromptType( IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                  HSTRING scope, HSTRING client_id,
                                                  WebTokenRequestPromptType prompt_type, IWebTokenRequest **out )
{
    return web_token_request_create_internal( provider, scope, client_id, prompt_type, out );
}

static HRESULT WINAPI wtrff_CreateWithProvider( IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                                IWebTokenRequest **out )
{
    return web_token_request_create_internal( provider, NULL, NULL, WebTokenRequestPromptType_Default, out );
}

static HRESULT WINAPI wtrff_CreateWithScope( IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
                                             HSTRING scope, IWebTokenRequest **out )
{
    return web_token_request_create_internal( provider, scope, NULL, WebTokenRequestPromptType_Default, out );
}

static const IWebTokenRequestFactoryVtbl wtrff_vtbl =
{
    wtrff_QI, wtrff_AddRef, wtrff_Release, wtrff_GetIids, wtrff_GetRCN, wtrff_GetTL,
    wtrff_Create, wtrff_CreateWithPromptType, wtrff_CreateWithProvider, wtrff_CreateWithScope,
};

static struct wtr_factory wtr_factory_singleton = { { &wtrf_vtbl }, { &wtrff_vtbl }, 1 };
IActivationFactory *web_token_request_factory = &wtr_factory_singleton.IActivationFactory_iface;

/* =====================================================================
 * WebTokenResponse
 * ===================================================================== */
struct web_token_response
{
    IWebTokenResponse IWebTokenResponse_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING token;
    IWebAccount *account;
    IWebProviderError *error;
    IMap_HSTRING_HSTRING *properties;
};

static inline struct web_token_response *wresp_from_iface( IWebTokenResponse *i )
{
    return CONTAINING_RECORD( i, struct web_token_response, IWebTokenResponse_iface );
}

static HRESULT WINAPI wresp_QueryInterface( IWebTokenResponse *iface, REFIID iid, void **out )
{
    struct web_token_response *impl = wresp_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebTokenResponse ))
    {
        *out = &impl->IWebTokenResponse_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wresp_AddRef( IWebTokenResponse *i ) { return InterlockedIncrement( &wresp_from_iface( i )->ref ); }
static ULONG WINAPI wresp_Release( IWebTokenResponse *i )
{
    struct web_token_response *impl = wresp_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->token );
        if (impl->account) IWebAccount_Release( impl->account );
        if (impl->error) IWebProviderError_Release( impl->error );
        if (impl->properties) IMap_HSTRING_HSTRING_Release( impl->properties );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wresp_GetIids( IWebTokenResponse *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebTokenResponse };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI wresp_GetRCN( IWebTokenResponse *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_WebTokenResponse;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI wresp_GetTL( IWebTokenResponse *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI wresp_get_Token( IWebTokenResponse *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( wresp_from_iface( iface )->token, value );
}

static HRESULT WINAPI wresp_get_ProviderError( IWebTokenResponse *iface, IWebProviderError **value )
{
    struct web_token_response *impl = wresp_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->error;
    if (*value) IWebProviderError_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wresp_get_WebAccount( IWebTokenResponse *iface, IWebAccount **value )
{
    struct web_token_response *impl = wresp_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->account;
    if (*value) IWebAccount_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wresp_get_Properties( IWebTokenResponse *iface, IMap_HSTRING_HSTRING **value )
{
    struct web_token_response *impl = wresp_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->properties;
    IMap_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static const IWebTokenResponseVtbl wresp_vtbl =
{
    wresp_QueryInterface, wresp_AddRef, wresp_Release, wresp_GetIids, wresp_GetRCN, wresp_GetTL,
    wresp_get_Token, wresp_get_ProviderError, wresp_get_WebAccount, wresp_get_Properties,
};

static HRESULT web_token_response_create_internal( HSTRING token, IWebAccount *account, IWebProviderError *error,
                                                   IWebTokenResponse **out )
{
    struct web_token_response *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebTokenResponse_iface.lpVtbl = &wresp_vtbl;
    impl->ref = 1;
    InterlockedIncrement( &webcore_module_ref );

    if (account) { impl->account = account; IWebAccount_AddRef( account ); }
    if (error) { impl->error = error; IWebProviderError_AddRef( error ); }
    if (FAILED(hr = webcore_dup_hstring_or_empty( token, &impl->token )) ||
        FAILED(hr = webcore_string_map_create( &impl->properties )))
    {
        IWebTokenResponse_Release( &impl->IWebTokenResponse_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebTokenResponse_iface, &impl->ftm );
    *out = &impl->IWebTokenResponse_iface;
    return S_OK;
}

HRESULT web_token_response_create( HSTRING token, IWebAccount *account, IWebProviderError *error,
                                   IWebTokenResponse **out )
{
    return web_token_response_create_internal( token, account, error, out );
}

static void insert_prop_wstr( IMap_HSTRING_HSTRING *map, const WCHAR *key, const WCHAR *val )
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

/* =====================================================================
 * Broker-backed Windows.Security.Credentials.WebAccount
 * ===================================================================== */
struct broker_web_account
{
    IWebAccount IWebAccount_iface;
    IWebAccount2 IWebAccount2_iface;
    IUnknown *ftm;
    LONG ref;

    IWebAccountProvider *provider;
    HSTRING id;
    HSTRING user_name;
    WebAccountState state;
    IMapView_HSTRING_HSTRING *props_view;
};

static inline struct broker_web_account *bwa_from_1( IWebAccount *i )
{
    return CONTAINING_RECORD( i, struct broker_web_account, IWebAccount_iface );
}

static inline struct broker_web_account *bwa_from_2( IWebAccount2 *i )
{
    return CONTAINING_RECORD( i, struct broker_web_account, IWebAccount2_iface );
}

static HRESULT WINAPI bwa_QueryInterface( IWebAccount *iface, REFIID iid, void **out )
{
    struct broker_web_account *impl = bwa_from_1( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebAccount ))
    {
        *out = &impl->IWebAccount_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccount2 ))
    {
        *out = &impl->IWebAccount2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bwa_AddRef( IWebAccount *i ) { return InterlockedIncrement( &bwa_from_1( i )->ref ); }
static ULONG WINAPI bwa_Release( IWebAccount *i )
{
    struct broker_web_account *impl = bwa_from_1( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->provider) IWebAccountProvider_Release( impl->provider );
        WindowsDeleteString( impl->id );
        WindowsDeleteString( impl->user_name );
        if (impl->props_view) IMapView_HSTRING_HSTRING_Release( impl->props_view );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI bwa_GetIids( IWebAccount *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebAccount, IID_IWebAccount2 };
    return webcore_alloc_iids( list, ARRAY_SIZE( list ), c, id );
}

static HRESULT WINAPI bwa_GetRCN( IWebAccount *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Credentials_WebAccount;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI bwa_GetTL( IWebAccount *i, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bwa_get_WebAccountProvider( IWebAccount *iface, IWebAccountProvider **value )
{
    struct broker_web_account *impl = bwa_from_1( iface );
    if (!value) return E_POINTER;
    *value = impl->provider;
    if (*value) IWebAccountProvider_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI bwa_get_UserName( IWebAccount *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( bwa_from_1( iface )->user_name, value );
}

static HRESULT WINAPI bwa_get_State( IWebAccount *iface, WebAccountState *value )
{
    if (!value) return E_POINTER;
    *value = bwa_from_1( iface )->state;
    return S_OK;
}

static const IWebAccountVtbl bwa_vtbl =
{
    bwa_QueryInterface, bwa_AddRef, bwa_Release, bwa_GetIids, bwa_GetRCN, bwa_GetTL,
    bwa_get_WebAccountProvider, bwa_get_UserName, bwa_get_State,
};

static HRESULT WINAPI bwa2_QI( IWebAccount2 *i, REFIID iid, void **o ) { return bwa_QueryInterface( &bwa_from_2( i )->IWebAccount_iface, iid, o ); }
static ULONG WINAPI bwa2_AddRef( IWebAccount2 *i ) { return bwa_AddRef( &bwa_from_2( i )->IWebAccount_iface ); }
static ULONG WINAPI bwa2_Release( IWebAccount2 *i ) { return bwa_Release( &bwa_from_2( i )->IWebAccount_iface ); }
static HRESULT WINAPI bwa2_GetIids( IWebAccount2 *i, ULONG *c, IID **id ) { return bwa_GetIids( &bwa_from_2( i )->IWebAccount_iface, c, id ); }
static HRESULT WINAPI bwa2_GetRCN( IWebAccount2 *i, HSTRING *n ) { return bwa_GetRCN( &bwa_from_2( i )->IWebAccount_iface, n ); }
static HRESULT WINAPI bwa2_GetTL( IWebAccount2 *i, TrustLevel *l ) { return bwa_GetTL( &bwa_from_2( i )->IWebAccount_iface, l ); }

static HRESULT WINAPI bwa2_get_Id( IWebAccount2 *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( bwa_from_2( iface )->id, value );
}

static HRESULT WINAPI bwa2_get_Properties( IWebAccount2 *iface, IMapView_HSTRING_HSTRING **value )
{
    struct broker_web_account *impl = bwa_from_2( iface );
    if (!value) return E_POINTER;
    *value = impl->props_view;
    if (*value) IMapView_HSTRING_HSTRING_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI bwa2_GetPictureAsync( IWebAccount2 *iface, WebAccountPictureSize desired_size,
                                            IAsyncOperation_IRandomAccessStream **async_info )
{
    TRACE( "iface %p, desired_size %d, async_info %p.\n", iface, desired_size, async_info );
    if (!async_info) return E_POINTER;
    return webcore_async_op_create( &IID_IAsyncOperation_IRandomAccessStream,
                                    HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), NULL, (void **)async_info );
}

static HRESULT WINAPI bwa2_SignOutAsync( IWebAccount2 *iface, IAsyncAction **async_info )
{
    struct broker_web_account *impl = bwa_from_2( iface );
    const WCHAR *id_str = impl->id ? WindowsGetStringRawBuffer( impl->id, NULL ) : NULL;
    TRACE( "iface %p, id %s, async_info %p.\n", iface, debugstr_w( id_str ), async_info );
    impl->state = WebAccountState_None;
    if (id_str && id_str[0]) webcore_store_delete_account( id_str );
    return webcore_async_action_create( S_OK, async_info );
}

static HRESULT WINAPI bwa2_SignOutWithClientIdAsync( IWebAccount2 *iface, HSTRING client_id, IAsyncAction **async_info )
{
    return bwa2_SignOutAsync( iface, async_info );
}

static const IWebAccount2Vtbl bwa2_vtbl =
{
    bwa2_QI, bwa2_AddRef, bwa2_Release, bwa2_GetIids, bwa2_GetRCN, bwa2_GetTL,
    bwa2_get_Id, bwa2_get_Properties, bwa2_GetPictureAsync, bwa2_SignOutAsync, bwa2_SignOutWithClientIdAsync,
};

HRESULT webcore_web_account_create( IWebAccountProvider *provider, const WCHAR *account_id,
                                    const WCHAR *user_name, const WCHAR *display_name,
                                    const WCHAR *authority, IWebAccount **out )
{
    struct broker_web_account *impl;
    IMap_HSTRING_HSTRING *map = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!provider) return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccount_iface.lpVtbl = &bwa_vtbl;
    impl->IWebAccount2_iface.lpVtbl = &bwa2_vtbl;
    impl->ref = 1;
    impl->provider = provider;
    IWebAccountProvider_AddRef( provider );
    impl->state = WebAccountState_Connected;
    InterlockedIncrement( &webcore_module_ref );

    if (FAILED(hr = WindowsCreateString( account_id ? account_id : L"", account_id ? wcslen( account_id ) : 0, &impl->id )) ||
        FAILED(hr = WindowsCreateString( user_name ? user_name : L"", user_name ? wcslen( user_name ) : 0, &impl->user_name )) ||
        FAILED(hr = webcore_string_map_create( &map )))
    {
        if (map) IMap_HSTRING_HSTRING_Release( map );
        IWebAccount_Release( &impl->IWebAccount_iface );
        return hr;
    }

    insert_prop_wstr( map, L"AccountId", account_id );
    insert_prop_wstr( map, L"CID", account_id );
    insert_prop_wstr( map, L"OID", account_id );
    insert_prop_wstr( map, L"UserName", user_name );
    insert_prop_wstr( map, L"SignInName", user_name );
    insert_prop_wstr( map, L"MemberName", user_name );
    insert_prop_wstr( map, L"DisplayName", (display_name && display_name[0]) ? display_name : user_name );
    insert_prop_wstr( map, L"Authority", authority );

    hr = IMap_HSTRING_HSTRING_GetView( map, &impl->props_view );
    IMap_HSTRING_HSTRING_Release( map );
    if (FAILED(hr))
    {
        IWebAccount_Release( &impl->IWebAccount_iface );
        return hr;
    }

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebAccount_iface, &impl->ftm );
    *out = &impl->IWebAccount_iface;
    return S_OK;
}

struct wresp_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebTokenResponseFactory IWebTokenResponseFactory_iface;
    LONG ref;
};

static inline struct wresp_factory *wrespf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct wresp_factory, IActivationFactory_iface ); }
static inline struct wresp_factory *wrespf_from_f( IWebTokenResponseFactory *i ) { return CONTAINING_RECORD( i, struct wresp_factory, IWebTokenResponseFactory_iface ); }

static HRESULT WINAPI wrespf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct wresp_factory *impl = wrespf_from_af( iface );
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
    if (IsEqualGUID( iid, &IID_IWebTokenResponseFactory ))
    {
        *out = &impl->IWebTokenResponseFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wrespf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &wrespf_from_af( i )->ref ); }
static ULONG WINAPI wrespf_Release( IActivationFactory *i ) { return InterlockedDecrement( &wrespf_from_af( i )->ref ); }
static HRESULT WINAPI wrespf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IWebTokenResponseFactory };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI wrespf_GetRCN( IActivationFactory *i, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI wrespf_GetTL( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI wrespf_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    IWebTokenResponse *resp = NULL;
    HRESULT hr;
    if (!inst) return E_POINTER;
    *inst = NULL;
    hr = web_token_response_create_internal( NULL, NULL, NULL, &resp );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)resp;
    return hr;
}

static const IActivationFactoryVtbl wrespf_vtbl =
{
    wrespf_QueryInterface, wrespf_AddRef, wrespf_Release, wrespf_GetIids, wrespf_GetRCN, wrespf_GetTL, wrespf_ActivateInstance,
};

static HRESULT WINAPI wrespff_QI( IWebTokenResponseFactory *i, REFIID iid, void **o ) { return wrespf_QueryInterface( &wrespf_from_f( i )->IActivationFactory_iface, iid, o ); }
static ULONG WINAPI wrespff_AddRef( IWebTokenResponseFactory *i ) { return wrespf_AddRef( &wrespf_from_f( i )->IActivationFactory_iface ); }
static ULONG WINAPI wrespff_Release( IWebTokenResponseFactory *i ) { return wrespf_Release( &wrespf_from_f( i )->IActivationFactory_iface ); }
static HRESULT WINAPI wrespff_GetIids( IWebTokenResponseFactory *i, ULONG *c, IID **id ) { return wrespf_GetIids( &wrespf_from_f( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI wrespff_GetRCN( IWebTokenResponseFactory *i, HSTRING *n ) { return wrespf_GetRCN( &wrespf_from_f( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI wrespff_GetTL( IWebTokenResponseFactory *i, TrustLevel *l ) { return wrespf_GetTL( &wrespf_from_f( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI wrespff_CreateWithToken( IWebTokenResponseFactory *iface, HSTRING token, IWebTokenResponse **out )
{
    return web_token_response_create_internal( token, NULL, NULL, out );
}

static HRESULT WINAPI wrespff_CreateWithTokenAndAccount( IWebTokenResponseFactory *iface, HSTRING token,
                                                         IWebAccount *account, IWebTokenResponse **out )
{
    return web_token_response_create_internal( token, account, NULL, out );
}

static HRESULT WINAPI wrespff_CreateWithTokenAccountAndError( IWebTokenResponseFactory *iface, HSTRING token,
                                                              IWebAccount *account, IWebProviderError *error,
                                                              IWebTokenResponse **out )
{
    return web_token_response_create_internal( token, account, error, out );
}

static const IWebTokenResponseFactoryVtbl wrespff_vtbl =
{
    wrespff_QI, wrespff_AddRef, wrespff_Release, wrespff_GetIids, wrespff_GetRCN, wrespff_GetTL,
    wrespff_CreateWithToken, wrespff_CreateWithTokenAndAccount, wrespff_CreateWithTokenAccountAndError,
};

static struct wresp_factory wresp_factory_singleton = { { &wrespf_vtbl }, { &wrespff_vtbl }, 1 };
IActivationFactory *web_token_response_factory = &wresp_factory_singleton.IActivationFactory_iface;

/* =====================================================================
 * WebTokenRequestResult
 * ===================================================================== */
struct web_token_request_result
{
    IWebTokenRequestResult IWebTokenRequestResult_iface;
    IUnknown *ftm;
    LONG ref;
    WebTokenRequestStatus status;
    IWebProviderError *error;
    IVectorView_WebTokenResponse *responses;
};

static inline struct web_token_request_result *wres_from_iface( IWebTokenRequestResult *i )
{
    return CONTAINING_RECORD( i, struct web_token_request_result, IWebTokenRequestResult_iface );
}

static HRESULT WINAPI wres_QueryInterface( IWebTokenRequestResult *iface, REFIID iid, void **out )
{
    struct web_token_request_result *impl = wres_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebTokenRequestResult ))
    {
        *out = &impl->IWebTokenRequestResult_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wres_AddRef( IWebTokenRequestResult *i ) { return InterlockedIncrement( &wres_from_iface( i )->ref ); }
static ULONG WINAPI wres_Release( IWebTokenRequestResult *i )
{
    struct web_token_request_result *impl = wres_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->error) IWebProviderError_Release( impl->error );
        if (impl->responses) IVectorView_WebTokenResponse_Release( impl->responses );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wres_GetIids( IWebTokenRequestResult *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebTokenRequestResult };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI wres_GetRCN( IWebTokenRequestResult *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_WebTokenRequestResult;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI wres_GetTL( IWebTokenRequestResult *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI wres_get_ResponseData( IWebTokenRequestResult *iface, IVectorView_WebTokenResponse **value )
{
    struct web_token_request_result *impl = wres_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->responses;
    if (*value) IVectorView_WebTokenResponse_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wres_get_ResponseStatus( IWebTokenRequestResult *iface, WebTokenRequestStatus *value )
{
    if (!value) return E_POINTER;
    *value = wres_from_iface( iface )->status;
    return S_OK;
}

static HRESULT WINAPI wres_get_ResponseError( IWebTokenRequestResult *iface, IWebProviderError **value )
{
    struct web_token_request_result *impl = wres_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->error;
    if (*value) IWebProviderError_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI wres_InvalidateCacheAsync( IWebTokenRequestResult *iface, IAsyncAction **async_info )
{
    TRACE( "iface %p, async_info %p.\n", iface, async_info );
    return webcore_async_action_create( S_OK, async_info );
}

static const IWebTokenRequestResultVtbl wres_vtbl =
{
    wres_QueryInterface, wres_AddRef, wres_Release, wres_GetIids, wres_GetRCN, wres_GetTL,
    wres_get_ResponseData, wres_get_ResponseStatus, wres_get_ResponseError, wres_InvalidateCacheAsync,
};

HRESULT web_token_request_result_create( WebTokenRequestStatus status, IWebProviderError *error,
                                         IWebTokenResponse **responses, UINT32 count,
                                         IWebTokenRequestResult **out )
{
    struct web_token_request_result *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebTokenRequestResult_iface.lpVtbl = &wres_vtbl;
    impl->ref = 1;
    impl->status = status;
    if (error) { impl->error = error; IWebProviderError_AddRef( error ); }
    InterlockedIncrement( &webcore_module_ref );

    hr = webcore_vector_view_create( &IID_IVectorView_WebTokenResponse,
                                     &IID_IIterable_WebTokenResponse,
                                     &IID_IIterator_WebTokenResponse,
                                     (IUnknown **)responses, count, (void **)&impl->responses );
    if (FAILED(hr))
    {
        IWebTokenRequestResult_Release( &impl->IWebTokenRequestResult_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebTokenRequestResult_iface, &impl->ftm );
    *out = &impl->IWebTokenRequestResult_iface;
    return S_OK;
}

/* =====================================================================
 * FindAllAccountsResult
 * ===================================================================== */
struct find_all_accounts_result
{
    IFindAllAccountsResult IFindAllAccountsResult_iface;
    IUnknown *ftm;
    LONG ref;
    FindAllWebAccountsStatus status;
    IWebProviderError *error;
    IVectorView_WebAccount *accounts;
};

static inline struct find_all_accounts_result *faar_from_iface( IFindAllAccountsResult *i )
{
    return CONTAINING_RECORD( i, struct find_all_accounts_result, IFindAllAccountsResult_iface );
}

static HRESULT WINAPI faar_QueryInterface( IFindAllAccountsResult *iface, REFIID iid, void **out )
{
    struct find_all_accounts_result *impl = faar_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IFindAllAccountsResult ))
    {
        *out = &impl->IFindAllAccountsResult_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI faar_AddRef( IFindAllAccountsResult *i ) { return InterlockedIncrement( &faar_from_iface( i )->ref ); }
static ULONG WINAPI faar_Release( IFindAllAccountsResult *i )
{
    struct find_all_accounts_result *impl = faar_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->error) IWebProviderError_Release( impl->error );
        if (impl->accounts) IVectorView_WebAccount_Release( impl->accounts );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI faar_GetIids( IFindAllAccountsResult *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IFindAllAccountsResult };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI faar_GetRCN( IFindAllAccountsResult *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_FindAllAccountsResult;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI faar_GetTL( IFindAllAccountsResult *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI faar_get_Accounts( IFindAllAccountsResult *iface, IVectorView_WebAccount **value )
{
    struct find_all_accounts_result *impl = faar_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->accounts;
    if (*value) IVectorView_WebAccount_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI faar_get_Status( IFindAllAccountsResult *iface, FindAllWebAccountsStatus *value )
{
    if (!value) return E_POINTER;
    *value = faar_from_iface( iface )->status;
    return S_OK;
}

static HRESULT WINAPI faar_get_ProviderError( IFindAllAccountsResult *iface, IWebProviderError **value )
{
    struct find_all_accounts_result *impl = faar_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->error;
    if (*value) IWebProviderError_AddRef( *value );
    return S_OK;
}

static const IFindAllAccountsResultVtbl faar_vtbl =
{
    faar_QueryInterface, faar_AddRef, faar_Release, faar_GetIids, faar_GetRCN, faar_GetTL,
    faar_get_Accounts, faar_get_Status, faar_get_ProviderError,
};

HRESULT find_all_accounts_result_create( FindAllWebAccountsStatus status, IWebProviderError *error,
                                         IWebAccount **accounts, UINT32 count,
                                         IFindAllAccountsResult **out )
{
    struct find_all_accounts_result *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IFindAllAccountsResult_iface.lpVtbl = &faar_vtbl;
    impl->ref = 1;
    impl->status = status;
    if (error) { impl->error = error; IWebProviderError_AddRef( error ); }
    InterlockedIncrement( &webcore_module_ref );

    hr = webcore_vector_view_create( &IID_IVectorView_WebAccount,
                                     &IID_IIterable_WebAccount,
                                     &IID_IIterator_WebAccount,
                                     (IUnknown **)accounts, count, (void **)&impl->accounts );
    if (FAILED(hr))
    {
        IFindAllAccountsResult_Release( &impl->IFindAllAccountsResult_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IFindAllAccountsResult_iface, &impl->ftm );
    *out = &impl->IFindAllAccountsResult_iface;
    return S_OK;
}

/* =====================================================================
 * WebAccountMonitor
 * ===================================================================== */
struct monitor_handler_node
{
    INT64 token;
    IUnknown *handler;
    struct monitor_handler_node *next;
};

struct web_account_monitor
{
    IWebAccountMonitor IWebAccountMonitor_iface;
    IWebAccountMonitor2 IWebAccountMonitor2_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    LONG64 next_token;
    struct monitor_handler_node *updated_handlers;
    struct monitor_handler_node *removed_handlers;
    struct monitor_handler_node *default_changed_handlers;
    struct monitor_handler_node *picture_updated_handlers;
};

static inline struct web_account_monitor *mon_from_1( IWebAccountMonitor *i ) { return CONTAINING_RECORD( i, struct web_account_monitor, IWebAccountMonitor_iface ); }
static inline struct web_account_monitor *mon_from_2( IWebAccountMonitor2 *i ) { return CONTAINING_RECORD( i, struct web_account_monitor, IWebAccountMonitor2_iface ); }

static void free_handler_list( struct monitor_handler_node *head )
{
    while (head)
    {
        struct monitor_handler_node *next = head->next;
        if (head->handler) IUnknown_Release( head->handler );
        free( head );
        head = next;
    }
}

static HRESULT add_handler( struct web_account_monitor *impl, struct monitor_handler_node **head,
                            IUnknown *handler, EventRegistrationToken *token )
{
    struct monitor_handler_node *node;
    if (!handler || !token) return E_INVALIDARG;
    if (!(node = calloc( 1, sizeof(*node) ))) return E_OUTOFMEMORY;
    node->token = InterlockedIncrement64( &impl->next_token );
    node->handler = handler;
    IUnknown_AddRef( handler );
    AcquireSRWLockExclusive( &impl->lock );
    node->next = *head;
    *head = node;
    ReleaseSRWLockExclusive( &impl->lock );
    token->value = node->token;
    return S_OK;
}

static HRESULT remove_handler( struct web_account_monitor *impl, struct monitor_handler_node **head,
                               EventRegistrationToken token )
{
    struct monitor_handler_node **pp, *found = NULL;
    AcquireSRWLockExclusive( &impl->lock );
    for (pp = head; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->token == token.value)
        {
            found = *pp;
            *pp = found->next;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );
    if (found)
    {
        if (found->handler) IUnknown_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static HRESULT WINAPI mon_QueryInterface( IWebAccountMonitor *iface, REFIID iid, void **out )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWebAccountMonitor ))
    {
        *out = &impl->IWebAccountMonitor_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWebAccountMonitor2 ))
    {
        *out = &impl->IWebAccountMonitor2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mon_AddRef( IWebAccountMonitor *i ) { return InterlockedIncrement( &mon_from_1( i )->ref ); }
static ULONG WINAPI mon_Release( IWebAccountMonitor *i )
{
    struct web_account_monitor *impl = mon_from_1( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free_handler_list( impl->updated_handlers );
        free_handler_list( impl->removed_handlers );
        free_handler_list( impl->default_changed_handlers );
        free_handler_list( impl->picture_updated_handlers );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI mon_GetIids( IWebAccountMonitor *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IWebAccountMonitor, IID_IWebAccountMonitor2 };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI mon_GetRCN( IWebAccountMonitor *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_Web_Core_WebAccountMonitor;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI mon_GetTL( IWebAccountMonitor *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI mon_add_Updated( IWebAccountMonitor *iface,
                                       ITypedEventHandler_WebAccountMonitor_WebAccountEventArgs *handler,
                                       EventRegistrationToken *token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return add_handler( impl, &impl->updated_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI mon_remove_Updated( IWebAccountMonitor *iface, EventRegistrationToken token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return remove_handler( impl, &impl->updated_handlers, token );
}

static HRESULT WINAPI mon_add_Removed( IWebAccountMonitor *iface,
                                       ITypedEventHandler_WebAccountMonitor_WebAccountEventArgs *handler,
                                       EventRegistrationToken *token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return add_handler( impl, &impl->removed_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI mon_remove_Removed( IWebAccountMonitor *iface, EventRegistrationToken token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return remove_handler( impl, &impl->removed_handlers, token );
}

static HRESULT WINAPI mon_add_DefaultSignInAccountChanged( IWebAccountMonitor *iface,
                                                           ITypedEventHandler_WebAccountMonitor_IInspectable *handler,
                                                           EventRegistrationToken *token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return add_handler( impl, &impl->default_changed_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI mon_remove_DefaultSignInAccountChanged( IWebAccountMonitor *iface, EventRegistrationToken token )
{
    struct web_account_monitor *impl = mon_from_1( iface );
    return remove_handler( impl, &impl->default_changed_handlers, token );
}

static const IWebAccountMonitorVtbl mon_vtbl =
{
    mon_QueryInterface, mon_AddRef, mon_Release, mon_GetIids, mon_GetRCN, mon_GetTL,
    mon_add_Updated, mon_remove_Updated, mon_add_Removed, mon_remove_Removed,
    mon_add_DefaultSignInAccountChanged, mon_remove_DefaultSignInAccountChanged,
};

static HRESULT WINAPI mon2_QI( IWebAccountMonitor2 *i, REFIID iid, void **o ) { return mon_QueryInterface( &mon_from_2( i )->IWebAccountMonitor_iface, iid, o ); }
static ULONG WINAPI mon2_AddRef( IWebAccountMonitor2 *i ) { return mon_AddRef( &mon_from_2( i )->IWebAccountMonitor_iface ); }
static ULONG WINAPI mon2_Release( IWebAccountMonitor2 *i ) { return mon_Release( &mon_from_2( i )->IWebAccountMonitor_iface ); }
static HRESULT WINAPI mon2_GetIids( IWebAccountMonitor2 *i, ULONG *c, IID **id ) { return mon_GetIids( &mon_from_2( i )->IWebAccountMonitor_iface, c, id ); }
static HRESULT WINAPI mon2_GetRCN( IWebAccountMonitor2 *i, HSTRING *n ) { return mon_GetRCN( &mon_from_2( i )->IWebAccountMonitor_iface, n ); }
static HRESULT WINAPI mon2_GetTL( IWebAccountMonitor2 *i, TrustLevel *l ) { return mon_GetTL( &mon_from_2( i )->IWebAccountMonitor_iface, l ); }

static HRESULT WINAPI mon2_add_AccountPictureUpdated( IWebAccountMonitor2 *iface,
                                                      ITypedEventHandler_WebAccountMonitor_WebAccountEventArgs *handler,
                                                      EventRegistrationToken *token )
{
    struct web_account_monitor *impl = mon_from_2( iface );
    return add_handler( impl, &impl->picture_updated_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI mon2_remove_AccountPictureUpdated( IWebAccountMonitor2 *iface, EventRegistrationToken token )
{
    struct web_account_monitor *impl = mon_from_2( iface );
    return remove_handler( impl, &impl->picture_updated_handlers, token );
}

static const IWebAccountMonitor2Vtbl mon2_vtbl =
{
    mon2_QI, mon2_AddRef, mon2_Release, mon2_GetIids, mon2_GetRCN, mon2_GetTL,
    mon2_add_AccountPictureUpdated, mon2_remove_AccountPictureUpdated,
};

HRESULT web_account_monitor_create( IWebAccountMonitor **out )
{
    struct web_account_monitor *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccountMonitor_iface.lpVtbl = &mon_vtbl;
    impl->IWebAccountMonitor2_iface.lpVtbl = &mon2_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebAccountMonitor_iface, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = &impl->IWebAccountMonitor_iface;
    return S_OK;
}
