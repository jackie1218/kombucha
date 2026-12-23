/* WinRT Windows.Web.Http HttpMethod & HttpCookie / HttpCookieManager
 *
 * Copyright 2026 Kombucha contributors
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

/* ======================== HttpMethod ======================== */

struct http_method
{
    IHttpMethod IHttpMethod_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING method;
};

static inline struct http_method *impl_from_IHttpMethod( IHttpMethod *iface )
{
    return CONTAINING_RECORD( iface, struct http_method, IHttpMethod_iface );
}

static HRESULT WINAPI http_method_QueryInterface( IHttpMethod *iface, REFIID iid, void **out )
{
    struct http_method *impl = impl_from_IHttpMethod( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IHttpMethod ))
    {
        *out = &impl->IHttpMethod_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->IStringable_iface;
        IStringable_AddRef( &impl->IStringable_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpMethod_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_method_AddRef( IHttpMethod *iface )
{
    struct http_method *impl = impl_from_IHttpMethod( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI http_method_Release( IHttpMethod *iface )
{
    struct http_method *impl = impl_from_IHttpMethod( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->method );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_method_GetIids( IHttpMethod *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpMethod, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_method_GetRuntimeClassName( IHttpMethod *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpMethod, name );
}

static HRESULT WINAPI http_method_GetTrustLevel( IHttpMethod *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_method_get_Method( IHttpMethod *iface, HSTRING *value )
{
    struct http_method *impl = impl_from_IHttpMethod( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->method, value );
}

static const IHttpMethodVtbl http_method_vtbl =
{
    http_method_QueryInterface,
    http_method_AddRef,
    http_method_Release,
    http_method_GetIids,
    http_method_GetRuntimeClassName,
    http_method_GetTrustLevel,
    http_method_get_Method,
};

DEFINE_IINSPECTABLE( http_method_stringable, IStringable, struct http_method, IHttpMethod_iface )

static HRESULT WINAPI http_method_stringable_ToString( IStringable *iface, HSTRING *value )
{
    struct http_method *impl = impl_from_IStringable( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->method, value );
}

static const IStringableVtbl http_method_stringable_vtbl =
{
    http_method_stringable_QueryInterface,
    http_method_stringable_AddRef,
    http_method_stringable_Release,
    http_method_stringable_GetIids,
    http_method_stringable_GetRuntimeClassName,
    http_method_stringable_GetTrustLevel,
    http_method_stringable_ToString,
};

HRESULT http_method_create( const WCHAR *method, IHttpMethod **out )
{
    struct http_method *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    if (!method || !*method) return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpMethod_iface.lpVtbl = &http_method_vtbl;
    impl->IStringable_iface.lpVtbl = &http_method_stringable_vtbl;
    impl->ref = 1;

    if (FAILED(hr = http_make_hstring( method, &impl->method )))
    {
        free( impl );
        return hr;
    }

    *out = &impl->IHttpMethod_iface;
    return S_OK;
}

/* HttpMethod ActivationFactory / Factory / Statics */
struct http_method_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpMethodFactory IHttpMethodFactory_iface;
    IHttpMethodStatics IHttpMethodStatics_iface;
};

static inline struct http_method_factory_impl *impl_from_method_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct http_method_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI method_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct http_method_factory_impl *impl = impl_from_method_af( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IHttpMethodFactory ))
    {
        *out = &impl->IHttpMethodFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IHttpMethodStatics ))
    {
        *out = &impl->IHttpMethodStatics_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI method_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI method_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI method_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpMethodFactory, IID_IHttpMethodStatics };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI method_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpMethod, name );
}
static HRESULT WINAPI method_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI method_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl method_af_vtbl =
{
    method_af_QueryInterface,
    method_af_AddRef,
    method_af_Release,
    method_af_GetIids,
    method_af_GetRuntimeClassName,
    method_af_GetTrustLevel,
    method_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( method_factory, IHttpMethodFactory, struct http_method_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI method_factory_Create( IHttpMethodFactory *iface, HSTRING method, IHttpMethod **out )
{
    const WCHAR *buf;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!method) return E_INVALIDARG;
    buf = WindowsGetStringRawBuffer( method, NULL );
    if (!buf || !*buf) return E_INVALIDARG;
    return http_method_create( buf, out );
}

static const IHttpMethodFactoryVtbl method_factory_vtbl =
{
    method_factory_QueryInterface,
    method_factory_AddRef,
    method_factory_Release,
    method_factory_GetIids,
    method_factory_GetRuntimeClassName,
    method_factory_GetTrustLevel,
    method_factory_Create,
};

DEFINE_IINSPECTABLE( method_statics, IHttpMethodStatics, struct http_method_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI method_statics_get_Delete( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"DELETE", val ); }
static HRESULT WINAPI method_statics_get_Get( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"GET", val ); }
static HRESULT WINAPI method_statics_get_Head( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"HEAD", val ); }
static HRESULT WINAPI method_statics_get_Options( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"OPTIONS", val ); }
static HRESULT WINAPI method_statics_get_Patch( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"PATCH", val ); }
static HRESULT WINAPI method_statics_get_Post( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"POST", val ); }
static HRESULT WINAPI method_statics_get_Put( IHttpMethodStatics *iface, IHttpMethod **val ) { return http_method_create( L"PUT", val ); }

static const IHttpMethodStaticsVtbl method_statics_vtbl =
{
    method_statics_QueryInterface,
    method_statics_AddRef,
    method_statics_Release,
    method_statics_GetIids,
    method_statics_GetRuntimeClassName,
    method_statics_GetTrustLevel,
    method_statics_get_Delete,
    method_statics_get_Get,
    method_statics_get_Head,
    method_statics_get_Options,
    method_statics_get_Patch,
    method_statics_get_Post,
    method_statics_get_Put,
};

static struct http_method_factory_impl method_factory_singleton =
{
    { &method_af_vtbl },
    { &method_factory_vtbl },
    { &method_statics_vtbl },
};
IActivationFactory *http_method_factory = &method_factory_singleton.IActivationFactory_iface;

/* ======================== HttpCookie ======================== */

struct http_cookie
{
    IHttpCookie IHttpCookie_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING name;
    HSTRING domain;
    HSTRING path;
    HSTRING value;
    IReference_DateTime *expires;
    boolean http_only;
    boolean secure;
};

static inline struct http_cookie *impl_from_IHttpCookie( IHttpCookie *iface )
{
    return CONTAINING_RECORD( iface, struct http_cookie, IHttpCookie_iface );
}

static HRESULT WINAPI http_cookie_QueryInterface( IHttpCookie *iface, REFIID iid, void **out )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IHttpCookie ))
    {
        *out = &impl->IHttpCookie_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->IStringable_iface;
        IStringable_AddRef( &impl->IStringable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpCookie_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_cookie_AddRef( IHttpCookie *iface )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI http_cookie_Release( IHttpCookie *iface )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        WindowsDeleteString( impl->domain );
        WindowsDeleteString( impl->path );
        WindowsDeleteString( impl->value );
        if (impl->expires) IReference_DateTime_Release( impl->expires );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_cookie_GetIids( IHttpCookie *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpCookie, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_cookie_GetRuntimeClassName( IHttpCookie *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpCookie, name );
}

static HRESULT WINAPI http_cookie_GetTrustLevel( IHttpCookie *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_cookie_get_Name( IHttpCookie *iface, HSTRING *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    return WindowsDuplicateString( impl->name, val );
}

static HRESULT WINAPI http_cookie_get_Domain( IHttpCookie *iface, HSTRING *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    return WindowsDuplicateString( impl->domain, val );
}

static HRESULT WINAPI http_cookie_get_Path( IHttpCookie *iface, HSTRING *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    return WindowsDuplicateString( impl->path, val );
}

static HRESULT WINAPI http_cookie_get_Expires( IHttpCookie *iface, IReference_DateTime **val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->expires;
    if (*val) IReference_DateTime_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_cookie_put_Expires( IHttpCookie *iface, IReference_DateTime *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs );
    old = impl->expires;
    impl->expires = val;
    if (val) IReference_DateTime_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}

static HRESULT WINAPI http_cookie_get_HttpOnly( IHttpCookie *iface, boolean *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->http_only;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_cookie_put_HttpOnly( IHttpCookie *iface, boolean val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    EnterCriticalSection( &impl->cs );
    impl->http_only = val;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_cookie_get_Secure( IHttpCookie *iface, boolean *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->secure;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_cookie_put_Secure( IHttpCookie *iface, boolean val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    EnterCriticalSection( &impl->cs );
    impl->secure = val;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_cookie_get_Value( IHttpCookie *iface, HSTRING *val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    HRESULT hr;
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->value, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI http_cookie_put_Value( IHttpCookie *iface, HSTRING val )
{
    struct http_cookie *impl = impl_from_IHttpCookie( iface );
    HSTRING dup = NULL, old;
    HRESULT hr;
    if (val && FAILED(hr = WindowsDuplicateString( val, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    old = impl->value;
    impl->value = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}

static const IHttpCookieVtbl http_cookie_vtbl =
{
    http_cookie_QueryInterface,
    http_cookie_AddRef,
    http_cookie_Release,
    http_cookie_GetIids,
    http_cookie_GetRuntimeClassName,
    http_cookie_GetTrustLevel,
    http_cookie_get_Name,
    http_cookie_get_Domain,
    http_cookie_get_Path,
    http_cookie_get_Expires,
    http_cookie_put_Expires,
    http_cookie_get_HttpOnly,
    http_cookie_put_HttpOnly,
    http_cookie_get_Secure,
    http_cookie_put_Secure,
    http_cookie_get_Value,
    http_cookie_put_Value,
};

DEFINE_IINSPECTABLE_( http_cookie_str, IStringable, struct http_cookie,
        impl_from_cookie_str, IStringable_iface, &impl->IHttpCookie_iface )

static HRESULT WINAPI http_cookie_str_ToString( IStringable *iface, HSTRING *out )
{
    struct http_cookie *impl = impl_from_cookie_str( iface );
    const WCHAR *n, *v;
    WCHAR *buf;
    size_t len;
    HRESULT hr;

    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    n = WindowsGetStringRawBuffer( impl->name, NULL );
    v = WindowsGetStringRawBuffer( impl->value, NULL );
    len = wcslen( n ) + 1 + wcslen( v ) + 1;
    buf = malloc( len * sizeof(WCHAR) );
    if (buf)
    {
        wcscpy( buf, n );
        wcscat( buf, L"=" );
        wcscat( buf, v );
    }
    LeaveCriticalSection( &impl->cs );
    if (!buf) return E_OUTOFMEMORY;
    hr = http_make_hstring( buf, out );
    free( buf );
    return hr;
}

static const IStringableVtbl http_cookie_str_vtbl =
{
    http_cookie_str_QueryInterface,
    http_cookie_str_AddRef,
    http_cookie_str_Release,
    http_cookie_str_GetIids,
    http_cookie_str_GetRuntimeClassName,
    http_cookie_str_GetTrustLevel,
    http_cookie_str_ToString,
};

HRESULT http_cookie_create( const WCHAR *name, const WCHAR *domain, const WCHAR *path, IHttpCookie **out )
{
    struct http_cookie *impl;
    if (!out) return E_POINTER;
    if (!name || !*name || !domain || !*domain) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpCookie_iface.lpVtbl = &http_cookie_vtbl;
    impl->IStringable_iface.lpVtbl = &http_cookie_str_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    http_make_hstring( name, &impl->name );
    http_make_hstring( domain, &impl->domain );
    http_make_hstring( (path && *path) ? path : L"/", &impl->path );
    *out = &impl->IHttpCookie_iface;
    return S_OK;
}

/* HttpCookie factory */
struct http_cookie_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpCookieFactory IHttpCookieFactory_iface;
};

static inline struct http_cookie_factory_impl *impl_from_cookie_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct http_cookie_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI cookie_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct http_cookie_factory_impl *impl = impl_from_cookie_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IHttpCookieFactory ))
    {
        *out = &impl->IHttpCookieFactory_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cookie_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI cookie_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI cookie_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpCookieFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI cookie_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpCookie, name );
}
static HRESULT WINAPI cookie_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI cookie_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl cookie_af_vtbl =
{
    cookie_af_QueryInterface,
    cookie_af_AddRef,
    cookie_af_Release,
    cookie_af_GetIids,
    cookie_af_GetRuntimeClassName,
    cookie_af_GetTrustLevel,
    cookie_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( cookie_factory, IHttpCookieFactory, struct http_cookie_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI cookie_factory_Create( IHttpCookieFactory *iface, HSTRING name,
        HSTRING domain, HSTRING path, IHttpCookie **cookie )
{
    return http_cookie_create( WindowsGetStringRawBuffer( name, NULL ),
            WindowsGetStringRawBuffer( domain, NULL ),
            WindowsGetStringRawBuffer( path, NULL ), cookie );
}

static const IHttpCookieFactoryVtbl cookie_factory_vtbl =
{
    cookie_factory_QueryInterface,
    cookie_factory_AddRef,
    cookie_factory_Release,
    cookie_factory_GetIids,
    cookie_factory_GetRuntimeClassName,
    cookie_factory_GetTrustLevel,
    cookie_factory_Create,
};

static struct http_cookie_factory_impl cookie_factory_singleton =
{
    { &cookie_af_vtbl },
    { &cookie_factory_vtbl },
};
IActivationFactory *http_cookie_factory = &cookie_factory_singleton.IActivationFactory_iface;

/* ======================== HttpCookieCollection (IVectorView<HttpCookie*>) ======================== */

struct cookie_collection
{
    IVectorView_HttpCookie IVectorView_iface;
    IIterable_HttpCookie IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    IHttpCookie **items;
    UINT32 count;
};

struct cookie_iterator
{
    IIterator_HttpCookie IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    struct cookie_collection *col;
    UINT32 index;
};

static inline struct cookie_iterator *impl_from_cookie_iter( IIterator_HttpCookie *iface )
{
    return CONTAINING_RECORD( iface, struct cookie_iterator, IIterator_iface );
}

static HRESULT WINAPI cookie_iter_QueryInterface( IIterator_HttpCookie *iface, REFIID iid, void **out )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_HttpCookie ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IIterator_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cookie_iter_AddRef( IIterator_HttpCookie *iface )
{
    return InterlockedIncrement( &impl_from_cookie_iter( iface )->ref );
}
static ULONG WINAPI cookie_iter_Release( IIterator_HttpCookie *iface )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVectorView_HttpCookie_Release( &impl->col->IVectorView_iface );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cookie_iter_GetIids( IIterator_HttpCookie *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_HttpCookie };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI cookie_iter_GetRuntimeClassName( IIterator_HttpCookie *iface, HSTRING *name )
{
    return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<Windows.Web.Http.HttpCookie>", name );
}
static HRESULT WINAPI cookie_iter_GetTrustLevel( IIterator_HttpCookie *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI cookie_iter_get_Current( IIterator_HttpCookie *iface, IHttpCookie **val )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index >= impl->col->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->col->items[impl->index];
    IHttpCookie_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI cookie_iter_get_HasCurrent( IIterator_HttpCookie *iface, boolean *val )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    if (!val) return E_POINTER;
    *val = impl->index < impl->col->count;
    return S_OK;
}
static HRESULT WINAPI cookie_iter_MoveNext( IIterator_HttpCookie *iface, boolean *val )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index < impl->col->count) impl->index++;
    *val = impl->index < impl->col->count;
    return S_OK;
}
static HRESULT WINAPI cookie_iter_GetMany( IIterator_HttpCookie *iface, UINT32 cap, IHttpCookie **items, UINT32 *actual )
{
    struct cookie_iterator *impl = impl_from_cookie_iter( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->col->count)
    {
        items[n] = impl->col->items[impl->index++];
        IHttpCookie_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_HttpCookieVtbl cookie_iter_vtbl =
{
    cookie_iter_QueryInterface,
    cookie_iter_AddRef,
    cookie_iter_Release,
    cookie_iter_GetIids,
    cookie_iter_GetRuntimeClassName,
    cookie_iter_GetTrustLevel,
    cookie_iter_get_Current,
    cookie_iter_get_HasCurrent,
    cookie_iter_MoveNext,
    cookie_iter_GetMany,
};

static inline struct cookie_collection *impl_from_cookie_col( IVectorView_HttpCookie *iface )
{
    return CONTAINING_RECORD( iface, struct cookie_collection, IVectorView_iface );
}

static HRESULT WINAPI cookie_col_QueryInterface( IVectorView_HttpCookie *iface, REFIID iid, void **out )
{
    struct cookie_collection *impl = impl_from_cookie_col( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_HttpCookie ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_HttpCookie ))
    {
        *out = &impl->IIterable_iface;
        IIterable_HttpCookie_AddRef( &impl->IIterable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IVectorView_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cookie_col_AddRef( IVectorView_HttpCookie *iface )
{
    return InterlockedIncrement( &impl_from_cookie_col( iface )->ref );
}
static ULONG WINAPI cookie_col_Release( IVectorView_HttpCookie *iface )
{
    struct cookie_collection *impl = impl_from_cookie_col( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IHttpCookie_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cookie_col_GetIids( IVectorView_HttpCookie *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IVectorView_HttpCookie, IID_IIterable_HttpCookie };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI cookie_col_GetRuntimeClassName( IVectorView_HttpCookie *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpCookieCollection, name );
}
static HRESULT WINAPI cookie_col_GetTrustLevel( IVectorView_HttpCookie *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI cookie_col_GetAt( IVectorView_HttpCookie *iface, UINT32 idx, IHttpCookie **val )
{
    struct cookie_collection *impl = impl_from_cookie_col( iface );
    if (!val) return E_POINTER;
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    IHttpCookie_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI cookie_col_get_Size( IVectorView_HttpCookie *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = impl_from_cookie_col( iface )->count;
    return S_OK;
}
static HRESULT WINAPI cookie_col_IndexOf( IVectorView_HttpCookie *iface, IHttpCookie *val, UINT32 *idx, boolean *found )
{
    struct cookie_collection *impl = impl_from_cookie_col( iface );
    UINT32 i;
    if (!idx || !found) return E_POINTER;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == val) { *idx = i; *found = TRUE; return S_OK; }
    }
    *idx = 0;
    *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI cookie_col_GetMany( IVectorView_HttpCookie *iface, UINT32 start, UINT32 cap, IHttpCookie **items, UINT32 *actual )
{
    struct cookie_collection *impl = impl_from_cookie_col( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IHttpCookie_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_HttpCookieVtbl cookie_col_vtbl =
{
    cookie_col_QueryInterface,
    cookie_col_AddRef,
    cookie_col_Release,
    cookie_col_GetIids,
    cookie_col_GetRuntimeClassName,
    cookie_col_GetTrustLevel,
    cookie_col_GetAt,
    cookie_col_get_Size,
    cookie_col_IndexOf,
    cookie_col_GetMany,
};

DEFINE_IINSPECTABLE_( cookie_iter_able, IIterable_HttpCookie, struct cookie_collection,
        impl_from_cookie_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI cookie_iter_able_First( IIterable_HttpCookie *iface, IIterator_HttpCookie **first )
{
    struct cookie_collection *col = impl_from_cookie_iterable( iface );
    struct cookie_iterator *it;
    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &cookie_iter_vtbl;
    it->ref = 1;
    it->col = col;
    IVectorView_HttpCookie_AddRef( &col->IVectorView_iface );
    *first = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_HttpCookieVtbl cookie_iterable_vtbl =
{
    cookie_iter_able_QueryInterface,
    cookie_iter_able_AddRef,
    cookie_iter_able_Release,
    cookie_iter_able_GetIids,
    cookie_iter_able_GetRuntimeClassName,
    cookie_iter_able_GetTrustLevel,
    cookie_iter_able_First,
};

/* ======================== HttpCookieManager ======================== */

struct cookie_entry
{
    struct list entry;
    IHttpCookie *cookie;
};

struct http_cookie_manager
{
    IHttpCookieManager IHttpCookieManager_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    struct list cookies;
};

static inline struct http_cookie_manager *impl_from_IHttpCookieManager( IHttpCookieManager *iface )
{
    return CONTAINING_RECORD( iface, struct http_cookie_manager, IHttpCookieManager_iface );
}

static BOOL cookie_matches_key( IHttpCookie *a, IHttpCookie *b )
{
    HSTRING na = NULL, nb = NULL, da = NULL, db = NULL, pa = NULL, pb = NULL;
    BOOL match = FALSE;

    IHttpCookie_get_Name( a, &na );
    IHttpCookie_get_Name( b, &nb );
    IHttpCookie_get_Domain( a, &da );
    IHttpCookie_get_Domain( b, &db );
    IHttpCookie_get_Path( a, &pa );
    IHttpCookie_get_Path( b, &pb );

    if (!wcscmp( WindowsGetStringRawBuffer( na, NULL ), WindowsGetStringRawBuffer( nb, NULL ) ) &&
        !_wcsicmp( WindowsGetStringRawBuffer( da, NULL ), WindowsGetStringRawBuffer( db, NULL ) ) &&
        !wcscmp( WindowsGetStringRawBuffer( pa, NULL ), WindowsGetStringRawBuffer( pb, NULL ) ))
        match = TRUE;

    WindowsDeleteString( na ); WindowsDeleteString( nb );
    WindowsDeleteString( da ); WindowsDeleteString( db );
    WindowsDeleteString( pa ); WindowsDeleteString( pb );
    return match;
}

static BOOL domain_matches( const WCHAR *cookie_domain, const WCHAR *host )
{
    size_t cd_len, h_len;
    if (!cookie_domain || !*cookie_domain || !host || !*host) return FALSE;
    if (cookie_domain[0] == '.') cookie_domain++;
    cd_len = wcslen( cookie_domain );
    h_len = wcslen( host );
    if (h_len == cd_len) return !_wcsicmp( host, cookie_domain );
    if (h_len > cd_len && host[h_len - cd_len - 1] == '.')
        return !_wcsicmp( host + h_len - cd_len, cookie_domain );
    return FALSE;
}

static BOOL path_matches( const WCHAR *cookie_path, const WCHAR *req_path )
{
    size_t cp_len;
    if (!cookie_path || !*cookie_path) return TRUE;
    if (!req_path || !*req_path) req_path = L"/";
    cp_len = wcslen( cookie_path );
    if (wcsncmp( req_path, cookie_path, cp_len )) return FALSE;
    if (cookie_path[cp_len - 1] == '/' || req_path[cp_len] == 0 || req_path[cp_len] == '/')
        return TRUE;
    return FALSE;
}

static HRESULT WINAPI cookie_mgr_QueryInterface( IHttpCookieManager *iface, REFIID iid, void **out )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpCookieManager ))
    {
        *out = &impl->IHttpCookieManager_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpCookieManager_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cookie_mgr_AddRef( IHttpCookieManager *iface )
{
    return InterlockedIncrement( &impl_from_IHttpCookieManager( iface )->ref );
}

static ULONG WINAPI cookie_mgr_Release( IHttpCookieManager *iface )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct cookie_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->cookies, struct cookie_entry, entry )
        {
            list_remove( &e->entry );
            IHttpCookie_Release( e->cookie );
            free( e );
        }
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI cookie_mgr_GetIids( IHttpCookieManager *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpCookieManager };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cookie_mgr_GetRuntimeClassName( IHttpCookieManager *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpCookieManager, name );
}

static HRESULT WINAPI cookie_mgr_GetTrustLevel( IHttpCookieManager *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cookie_mgr_SetCookieWithThirdParty( IHttpCookieManager *iface,
        IHttpCookie *cookie, boolean third_party, boolean *replaced )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( iface );
    struct cookie_entry *e;
    boolean rep = FALSE;

    if (!cookie || !replaced) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( e, &impl->cookies, struct cookie_entry, entry )
    {
        if (cookie_matches_key( e->cookie, cookie ))
        {
            IHttpCookie_Release( e->cookie );
            e->cookie = cookie;
            IHttpCookie_AddRef( cookie );
            rep = TRUE;
            break;
        }
    }
    if (!rep)
    {
        e = malloc( sizeof(*e) );
        if (!e)
        {
            LeaveCriticalSection( &impl->cs );
            return E_OUTOFMEMORY;
        }
        e->cookie = cookie;
        IHttpCookie_AddRef( cookie );
        list_add_tail( &impl->cookies, &e->entry );
    }
    LeaveCriticalSection( &impl->cs );
    *replaced = rep;
    return S_OK;
}

static HRESULT WINAPI cookie_mgr_SetCookie( IHttpCookieManager *iface, IHttpCookie *cookie, boolean *replaced )
{
    return cookie_mgr_SetCookieWithThirdParty( iface, cookie, FALSE, replaced );
}

static HRESULT WINAPI cookie_mgr_DeleteCookie( IHttpCookieManager *iface, IHttpCookie *cookie )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( iface );
    struct cookie_entry *e, *next;
    if (!cookie) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->cookies, struct cookie_entry, entry )
    {
        if (cookie_matches_key( e->cookie, cookie ))
        {
            list_remove( &e->entry );
            IHttpCookie_Release( e->cookie );
            free( e );
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI cookie_mgr_GetCookies( IHttpCookieManager *iface, IUriRuntimeClass *uri,
        IVectorView_HttpCookie **value )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( iface );
    struct cookie_collection *col;
    struct cookie_entry *e;
    HSTRING h_host = NULL, h_path = NULL, h_scheme = NULL;
    const WCHAR *host, *path, *scheme;
    BOOL is_https;
    UINT32 cap = 0;

    if (!uri || !value) return E_INVALIDARG;
    *value = NULL;

    IUriRuntimeClass_get_Host( uri, &h_host );
    IUriRuntimeClass_get_Path( uri, &h_path );
    IUriRuntimeClass_get_SchemeName( uri, &h_scheme );
    host = WindowsGetStringRawBuffer( h_host, NULL );
    path = WindowsGetStringRawBuffer( h_path, NULL );
    scheme = WindowsGetStringRawBuffer( h_scheme, NULL );
    is_https = !_wcsicmp( scheme, L"https" );

    if (!(col = calloc( 1, sizeof(*col) )))
    {
        WindowsDeleteString( h_host ); WindowsDeleteString( h_path ); WindowsDeleteString( h_scheme );
        return E_OUTOFMEMORY;
    }
    col->IVectorView_iface.lpVtbl = &cookie_col_vtbl;
    col->IIterable_iface.lpVtbl = &cookie_iterable_vtbl;
    col->ref = 1;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( e, &impl->cookies, struct cookie_entry, entry )
    {
        HSTRING cd = NULL, cp = NULL;
        boolean sec = FALSE;
        IHttpCookie_get_Domain( e->cookie, &cd );
        IHttpCookie_get_Path( e->cookie, &cp );
        IHttpCookie_get_Secure( e->cookie, &sec );
        if ((!sec || is_https) &&
            domain_matches( WindowsGetStringRawBuffer( cd, NULL ), host ) &&
            path_matches( WindowsGetStringRawBuffer( cp, NULL ), path ))
        {
            if (col->count == cap)
            {
                UINT32 new_cap = cap ? cap * 2 : 8;
                IHttpCookie **ni = realloc( col->items, new_cap * sizeof(*ni) );
                if (ni) { col->items = ni; cap = new_cap; }
            }
            if (col->count < cap)
            {
                col->items[col->count++] = e->cookie;
                IHttpCookie_AddRef( e->cookie );
            }
        }
        WindowsDeleteString( cd );
        WindowsDeleteString( cp );
    }
    LeaveCriticalSection( &impl->cs );

    WindowsDeleteString( h_host );
    WindowsDeleteString( h_path );
    WindowsDeleteString( h_scheme );
    *value = &col->IVectorView_iface;
    return S_OK;
}

static const IHttpCookieManagerVtbl cookie_mgr_vtbl =
{
    cookie_mgr_QueryInterface,
    cookie_mgr_AddRef,
    cookie_mgr_Release,
    cookie_mgr_GetIids,
    cookie_mgr_GetRuntimeClassName,
    cookie_mgr_GetTrustLevel,
    cookie_mgr_SetCookie,
    cookie_mgr_SetCookieWithThirdParty,
    cookie_mgr_DeleteCookie,
    cookie_mgr_GetCookies,
};

HRESULT http_cookie_manager_create( IHttpCookieManager **out )
{
    struct http_cookie_manager *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpCookieManager_iface.lpVtbl = &cookie_mgr_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->cookies );
    *out = &impl->IHttpCookieManager_iface;
    return S_OK;
}

void http_cookie_manager_ingest_set_cookie( IHttpCookieManager *mgr, const WCHAR *host,
        const WCHAR *path, const WCHAR *header_val )
{
    const WCHAR *eq, *semi, *p;
    WCHAR *name = NULL, *val = NULL, *domain = NULL, *cpath = NULL;
    BOOL http_only = FALSE, secure = FALSE;
    IHttpCookie *cookie = NULL;
    boolean replaced = FALSE;

    if (!mgr || !host || !header_val) return;
    while (*header_val == ' ' || *header_val == '\t') header_val++;
    eq = wcschr( header_val, '=' );
    if (!eq || eq == header_val) return;
    semi = wcschr( eq + 1, ';' );

    name = calloc( (size_t)(eq - header_val) + 1, sizeof(WCHAR) );
    if (!name) return;
    memcpy( name, header_val, (size_t)(eq - header_val) * sizeof(WCHAR) );

    if (semi)
    {
        val = calloc( (size_t)(semi - (eq + 1)) + 1, sizeof(WCHAR) );
        if (val) memcpy( val, eq + 1, (size_t)(semi - (eq + 1)) * sizeof(WCHAR) );
    }
    else
    {
        val = _wcsdup( eq + 1 );
    }

    p = semi;
    while (p && *p == ';')
    {
        const WCHAR *next, *aeq;
        size_t alen;
        p++;
        while (*p == ' ' || *p == '\t') p++;
        next = wcschr( p, ';' );
        alen = next ? (size_t)(next - p) : wcslen( p );
        aeq = wmemchr( p, '=', alen );
        if (aeq)
        {
            size_t klen = (size_t)(aeq - p);
            const WCHAR *av = aeq + 1;
            size_t vlen = alen - klen - 1;
            if (klen == 6 && !_wcsnicmp( p, L"domain", 6 ) && vlen > 0)
            {
                free( domain );
                domain = calloc( vlen + 1, sizeof(WCHAR) );
                if (domain) memcpy( domain, av, vlen * sizeof(WCHAR) );
            }
            else if (klen == 4 && !_wcsnicmp( p, L"path", 4 ) && vlen > 0)
            {
                free( cpath );
                cpath = calloc( vlen + 1, sizeof(WCHAR) );
                if (cpath) memcpy( cpath, av, vlen * sizeof(WCHAR) );
            }
        }
        else
        {
            if (alen == 8 && !_wcsnicmp( p, L"httponly", 8 )) http_only = TRUE;
            else if (alen == 6 && !_wcsnicmp( p, L"secure", 6 )) secure = TRUE;
        }
        p = next;
    }

    if (SUCCEEDED(http_cookie_create( name, domain ? domain : host, cpath ? cpath : (path && *path ? path : L"/"), &cookie )))
    {
        HSTRING hval = NULL;
        if (val) http_make_hstring( val, &hval );
        IHttpCookie_put_Value( cookie, hval );
        WindowsDeleteString( hval );
        IHttpCookie_put_HttpOnly( cookie, http_only );
        IHttpCookie_put_Secure( cookie, secure );
        IHttpCookieManager_SetCookie( mgr, cookie, &replaced );
        IHttpCookie_Release( cookie );
    }

    free( name );
    free( val );
    free( domain );
    free( cpath );
}

WCHAR *http_cookie_manager_build_cookie_header( IHttpCookieManager *mgr, const WCHAR *host,
        const WCHAR *path, BOOL is_https )
{
    struct http_cookie_manager *impl = impl_from_IHttpCookieManager( mgr );
    struct cookie_entry *e;
    WCHAR *out = NULL;
    size_t len = 0, cap = 0;

    if (!mgr || !host) return NULL;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( e, &impl->cookies, struct cookie_entry, entry )
    {
        HSTRING cd = NULL, cp = NULL, cn = NULL, cv = NULL;
        boolean sec = FALSE;
        IHttpCookie_get_Domain( e->cookie, &cd );
        IHttpCookie_get_Path( e->cookie, &cp );
        IHttpCookie_get_Secure( e->cookie, &sec );
        if ((!sec || is_https) &&
            domain_matches( WindowsGetStringRawBuffer( cd, NULL ), host ) &&
            path_matches( WindowsGetStringRawBuffer( cp, NULL ), path ))
        {
            const WCHAR *n, *v;
            size_t need;
            IHttpCookie_get_Name( e->cookie, &cn );
            IHttpCookie_get_Value( e->cookie, &cv );
            n = WindowsGetStringRawBuffer( cn, NULL );
            v = WindowsGetStringRawBuffer( cv, NULL );
            need = (len ? 2 : 0) + wcslen( n ) + 1 + wcslen( v ) + 1;
            if (len + need > cap)
            {
                size_t new_cap = (len + need) * 2;
                WCHAR *nb = realloc( out, new_cap * sizeof(WCHAR) );
                if (nb) { out = nb; cap = new_cap; }
            }
            if (out && len + need <= cap)
            {
                if (len) { memcpy( out + len, L"; ", 2 * sizeof(WCHAR) ); len += 2; }
                memcpy( out + len, n, wcslen( n ) * sizeof(WCHAR) ); len += wcslen( n );
                out[len++] = '=';
                memcpy( out + len, v, wcslen( v ) * sizeof(WCHAR) ); len += wcslen( v );
                out[len] = 0;
            }
            WindowsDeleteString( cn );
            WindowsDeleteString( cv );
        }
        WindowsDeleteString( cd );
        WindowsDeleteString( cp );
    }
    LeaveCriticalSection( &impl->cs );
    return out;
}
