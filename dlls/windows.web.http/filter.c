/* WinRT Windows.Web.Http.Filters.HttpBaseProtocolFilter + WinHTTP Backend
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

WINE_DEFAULT_DEBUG_CHANNEL(http);

/* ======================== IVector<ChainValidationResult> ======================== */

struct cvr_vec
{
    IVector_ChainValidationResult IVector_iface;
    IVectorView_ChainValidationResult IVectorView_iface;
    IIterable_ChainValidationResult IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    ChainValidationResult *items;
    UINT32 count;
    UINT32 cap;
};

struct cvr_iter
{
    IIterator_ChainValidationResult iface;
    IUnknown *ftm;
    LONG ref;
    ChainValidationResult *items;
    UINT32 count;
    UINT32 index;
};

static inline struct cvr_iter *impl_from_cvr_iter( IIterator_ChainValidationResult *i )
{ return CONTAINING_RECORD( i, struct cvr_iter, iface ); }
static HRESULT WINAPI cvr_iter_QI( IIterator_ChainValidationResult *iface, REFIID iid, void **out )
{
    struct cvr_iter *impl = impl_from_cvr_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_ChainValidationResult ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cvr_iter_AddRef( IIterator_ChainValidationResult *i ) { return InterlockedIncrement( &impl_from_cvr_iter( i )->ref ); }
static ULONG WINAPI cvr_iter_Release( IIterator_ChainValidationResult *i )
{
    struct cvr_iter *impl = impl_from_cvr_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { free( impl->items ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cvr_iter_GetIids( IIterator_ChainValidationResult *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IIterator_ChainValidationResult }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cvr_iter_GetRuntimeClassName( IIterator_ChainValidationResult *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<ChainValidationResult>", n ); }
static HRESULT WINAPI cvr_iter_GetTrustLevel( IIterator_ChainValidationResult *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cvr_iter_get_Current( IIterator_ChainValidationResult *i, ChainValidationResult *v )
{
    struct cvr_iter *impl = impl_from_cvr_iter( i );
    if (impl->index >= impl->count) return E_BOUNDS;
    *v = impl->items[impl->index];
    return S_OK;
}
static HRESULT WINAPI cvr_iter_get_HasCurrent( IIterator_ChainValidationResult *i, boolean *v )
{ *v = impl_from_cvr_iter( i )->index < impl_from_cvr_iter( i )->count; return S_OK; }
static HRESULT WINAPI cvr_iter_MoveNext( IIterator_ChainValidationResult *i, boolean *v )
{
    struct cvr_iter *impl = impl_from_cvr_iter( i );
    if (impl->index < impl->count) impl->index++;
    *v = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI cvr_iter_GetMany( IIterator_ChainValidationResult *i, UINT32 cap, ChainValidationResult *items, UINT32 *actual )
{
    struct cvr_iter *impl = impl_from_cvr_iter( i );
    UINT32 n = 0;
    while (n < cap && impl->index < impl->count) items[n++] = impl->items[impl->index++];
    *actual = n;
    return S_OK;
}
static const IIterator_ChainValidationResultVtbl cvr_iter_vtbl =
{ cvr_iter_QI, cvr_iter_AddRef, cvr_iter_Release, cvr_iter_GetIids, cvr_iter_GetRuntimeClassName, cvr_iter_GetTrustLevel, cvr_iter_get_Current, cvr_iter_get_HasCurrent, cvr_iter_MoveNext, cvr_iter_GetMany };

static inline struct cvr_vec *impl_from_cvr( IVector_ChainValidationResult *i )
{ return CONTAINING_RECORD( i, struct cvr_vec, IVector_iface ); }
static HRESULT WINAPI cvr_QI( IVector_ChainValidationResult *iface, REFIID iid, void **out )
{
    struct cvr_vec *impl = impl_from_cvr( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVector_ChainValidationResult ))
    { *out = &impl->IVector_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IVectorView_ChainValidationResult ))
    { *out = &impl->IVectorView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_ChainValidationResult ))
    { *out = &impl->IIterable_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IVector_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cvr_AddRef( IVector_ChainValidationResult *i ) { return InterlockedIncrement( &impl_from_cvr( i )->ref ); }
static ULONG WINAPI cvr_Release( IVector_ChainValidationResult *i )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { free( impl->items ); if (impl->ftm) IUnknown_Release( impl->ftm ); DeleteCriticalSection( &impl->cs ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cvr_GetIids( IVector_ChainValidationResult *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IVector_ChainValidationResult, IID_IIterable_ChainValidationResult }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cvr_GetRuntimeClassName( IVector_ChainValidationResult *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IVector`1<ChainValidationResult>", n ); }
static HRESULT WINAPI cvr_GetTrustLevel( IVector_ChainValidationResult *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cvr_GetAt( IVector_ChainValidationResult *i, UINT32 idx, ChainValidationResult *v )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    *v = impl->items[idx];
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_get_Size( IVector_ChainValidationResult *i, UINT32 *s )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs ); *s = impl->count; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_GetView( IVector_ChainValidationResult *i, IVectorView_ChainValidationResult **v )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    *v = &impl->IVectorView_iface;
    IVectorView_ChainValidationResult_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI cvr_IndexOf( IVector_ChainValidationResult *i, ChainValidationResult val, UINT32 *idx, boolean *found )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    UINT32 k;
    *idx = 0; *found = FALSE;
    EnterCriticalSection( &impl->cs );
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; break; }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_SetAt( IVector_ChainValidationResult *i, UINT32 idx, ChainValidationResult val )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    impl->items[idx] = val;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_InsertAt( IVector_ChainValidationResult *i, UINT32 idx, ChainValidationResult val )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs );
    if (idx > impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        ChainValidationResult *ni = realloc( impl->items, ncap * sizeof(*ni) );
        if (!ni) { LeaveCriticalSection( &impl->cs ); return E_OUTOFMEMORY; }
        impl->items = ni; impl->cap = ncap;
    }
    if (idx < impl->count) memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    impl->count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_RemoveAt( IVector_ChainValidationResult *i, UINT32 idx )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    if (idx + 1 < impl->count) memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_Append( IVector_ChainValidationResult *i, ChainValidationResult val )
{ return cvr_InsertAt( i, impl_from_cvr( i )->count, val ); }
static HRESULT WINAPI cvr_RemoveAtEnd( IVector_ChainValidationResult *i )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs );
    if (!impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    impl->count--;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_Clear( IVector_ChainValidationResult *i )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    EnterCriticalSection( &impl->cs ); impl->count = 0; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cvr_GetMany( IVector_ChainValidationResult *i, UINT32 start, UINT32 cap, ChainValidationResult *items, UINT32 *actual )
{
    struct cvr_vec *impl = impl_from_cvr( i );
    UINT32 n = 0;
    EnterCriticalSection( &impl->cs );
    while (n < cap && start + n < impl->count) items[n] = impl->items[start + n], n++;
    LeaveCriticalSection( &impl->cs );
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI cvr_ReplaceAll( IVector_ChainValidationResult *i, UINT32 c, ChainValidationResult *items )
{
    UINT32 k;
    cvr_Clear( i );
    for (k = 0; k < c; k++) cvr_Append( i, items[k] );
    return S_OK;
}
static const IVector_ChainValidationResultVtbl cvr_vtbl =
{
    cvr_QI, cvr_AddRef, cvr_Release, cvr_GetIids, cvr_GetRuntimeClassName, cvr_GetTrustLevel,
    cvr_GetAt, cvr_get_Size, cvr_GetView, cvr_IndexOf, cvr_SetAt, cvr_InsertAt, cvr_RemoveAt,
    cvr_Append, cvr_RemoveAtEnd, cvr_Clear, cvr_GetMany, cvr_ReplaceAll,
};

DEFINE_IINSPECTABLE_( cvr_view, IVectorView_ChainValidationResult, struct cvr_vec, impl_from_cvr_view, IVectorView_iface, &impl->IVector_iface )
static HRESULT WINAPI cvr_view_GetAt( IVectorView_ChainValidationResult *i, UINT32 idx, ChainValidationResult *v ) { return cvr_GetAt( &impl_from_cvr_view( i )->IVector_iface, idx, v ); }
static HRESULT WINAPI cvr_view_get_Size( IVectorView_ChainValidationResult *i, UINT32 *s ) { return cvr_get_Size( &impl_from_cvr_view( i )->IVector_iface, s ); }
static HRESULT WINAPI cvr_view_IndexOf( IVectorView_ChainValidationResult *i, ChainValidationResult val, UINT32 *idx, boolean *f ) { return cvr_IndexOf( &impl_from_cvr_view( i )->IVector_iface, val, idx, f ); }
static HRESULT WINAPI cvr_view_GetMany( IVectorView_ChainValidationResult *i, UINT32 start, UINT32 cap, ChainValidationResult *items, UINT32 *a ) { return cvr_GetMany( &impl_from_cvr_view( i )->IVector_iface, start, cap, items, a ); }
static const IVectorView_ChainValidationResultVtbl cvr_view_vtbl =
{ cvr_view_QueryInterface, cvr_view_AddRef, cvr_view_Release, cvr_view_GetIids, cvr_view_GetRuntimeClassName, cvr_view_GetTrustLevel, cvr_view_GetAt, cvr_view_get_Size, cvr_view_IndexOf, cvr_view_GetMany };

DEFINE_IINSPECTABLE_( cvr_iterable, IIterable_ChainValidationResult, struct cvr_vec, impl_from_cvr_iterable, IIterable_iface, &impl->IVector_iface )
static HRESULT WINAPI cvr_iterable_First( IIterable_ChainValidationResult *i, IIterator_ChainValidationResult **first )
{
    struct cvr_vec *impl = impl_from_cvr_iterable( i );
    struct cvr_iter *it = calloc( 1, sizeof(*it) );
    if (!it) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &cvr_iter_vtbl;
    it->ref = 1;
    EnterCriticalSection( &impl->cs );
    if (impl->count)
    {
        it->items = malloc( impl->count * sizeof(*it->items) );
        if (it->items) { memcpy( it->items, impl->items, impl->count * sizeof(*it->items) ); it->count = impl->count; }
    }
    LeaveCriticalSection( &impl->cs );
    *first = &it->iface;
    return S_OK;
}
static const IIterable_ChainValidationResultVtbl cvr_iterable_vtbl =
{ cvr_iterable_QueryInterface, cvr_iterable_AddRef, cvr_iterable_Release, cvr_iterable_GetIids, cvr_iterable_GetRuntimeClassName, cvr_iterable_GetTrustLevel, cvr_iterable_First };

static HRESULT cvr_vec_create( IVector_ChainValidationResult **out )
{
    struct cvr_vec *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IVector_iface.lpVtbl = &cvr_vtbl;
    impl->IVectorView_iface.lpVtbl = &cvr_view_vtbl;
    impl->IIterable_iface.lpVtbl = &cvr_iterable_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    *out = &impl->IVector_iface;
    return S_OK;
}

/* ======================== HttpCacheControl ======================== */

struct http_cache_control
{
    IHttpCacheControl IHttpCacheControl_iface;
    IUnknown *ftm;
    LONG ref;
    HttpCacheReadBehavior read_behavior;
    HttpCacheWriteBehavior write_behavior;
};
static inline struct http_cache_control *impl_from_cc( IHttpCacheControl *iface )
{ return CONTAINING_RECORD( iface, struct http_cache_control, IHttpCacheControl_iface ); }
static HRESULT WINAPI cc_QI( IHttpCacheControl *iface, REFIID iid, void **out )
{
    struct http_cache_control *impl = impl_from_cc( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpCacheControl ))
    { *out = &impl->IHttpCacheControl_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpCacheControl_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cc_AddRef( IHttpCacheControl *iface ) { return InterlockedIncrement( &impl_from_cc( iface )->ref ); }
static ULONG WINAPI cc_Release( IHttpCacheControl *iface )
{
    struct http_cache_control *impl = impl_from_cc( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cc_GetIids( IHttpCacheControl *iface, ULONG *c, IID **id )
{ const IID list[] = { IID_IHttpCacheControl }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cc_GetRuntimeClassName( IHttpCacheControl *iface, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Filters_HttpCacheControl, n ); }
static HRESULT WINAPI cc_GetTrustLevel( IHttpCacheControl *iface, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cc_get_ReadBehavior( IHttpCacheControl *iface, HttpCacheReadBehavior *v )
{ *v = impl_from_cc( iface )->read_behavior; return S_OK; }
static HRESULT WINAPI cc_put_ReadBehavior( IHttpCacheControl *iface, HttpCacheReadBehavior v )
{ impl_from_cc( iface )->read_behavior = v; return S_OK; }
static HRESULT WINAPI cc_get_WriteBehavior( IHttpCacheControl *iface, HttpCacheWriteBehavior *v )
{ *v = impl_from_cc( iface )->write_behavior; return S_OK; }
static HRESULT WINAPI cc_put_WriteBehavior( IHttpCacheControl *iface, HttpCacheWriteBehavior v )
{ impl_from_cc( iface )->write_behavior = v; return S_OK; }
static const IHttpCacheControlVtbl cc_vtbl =
{ cc_QI, cc_AddRef, cc_Release, cc_GetIids, cc_GetRuntimeClassName, cc_GetTrustLevel, cc_get_ReadBehavior, cc_put_ReadBehavior, cc_get_WriteBehavior, cc_put_WriteBehavior };

static HRESULT http_cache_control_create( IHttpCacheControl **out )
{
    struct http_cache_control *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IHttpCacheControl_iface.lpVtbl = &cc_vtbl;
    impl->ref = 1;
    impl->read_behavior = HttpCacheReadBehavior_Default;
    impl->write_behavior = HttpCacheWriteBehavior_Default;
    *out = &impl->IHttpCacheControl_iface;
    return S_OK;
}

/* ======================== HttpServerCustomValidationRequestedEventArgs ======================== */

/* ======================== In-proc ICertificate / ICertificateChain / IVectorView<Certificate> ======================== */

struct http_cert
{
    ICertificate iface;
    IUnknown *ftm;
    LONG ref;
    PCCERT_CONTEXT ctx;
    HSTRING friendly_name;
};

struct cert_vec_view
{
    IVectorView_Certificate IVectorView_iface;
    IIterable_Certificate IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    ICertificate **items;
    UINT32 count;
};

struct cert_vec_iter
{
    IIterator_Certificate iface;
    IUnknown *ftm;
    LONG ref;
    struct cert_vec_view *view;
    UINT32 pos;
};

struct http_cert_chain
{
    ICertificateChain iface;
    IUnknown *ftm;
    LONG ref;
    ChainValidationResult status;
    ICertificate **certs;
    UINT32 count;
};

struct http_cert_chain_op
{
    IAsyncOperation_CertificateChain IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    ICertificateChain *result;
    IAsyncOperationCompletedHandler_CertificateChain *handler;
    HRESULT hr;
    UINT32 id;
};

struct http_hstr_vec_view
{
    IVectorView_HSTRING IVectorView_iface;
    IIterable_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *items;
    UINT32 count;
};

struct http_hstr_vec_iter
{
    IIterator_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    struct http_hstr_vec_view *view;
    UINT32 pos;
};

static HRESULT http_cert_create( PCCERT_CONTEXT ctx, ICertificate **out );

static inline struct http_hstr_vec_iter *impl_from_hv_iter( IIterator_HSTRING *i )
{ return CONTAINING_RECORD( i, struct http_hstr_vec_iter, iface ); }
static inline struct http_hstr_vec_view *impl_from_hv_view( IVectorView_HSTRING *i )
{ return CONTAINING_RECORD( i, struct http_hstr_vec_view, IVectorView_iface ); }

static HRESULT WINAPI hv_iter_QI( IIterator_HSTRING *iface, REFIID iid, void **out )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_HSTRING ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI hv_iter_AddRef( IIterator_HSTRING *i ) { return InterlockedIncrement( &impl_from_hv_iter( i )->ref ); }
static ULONG WINAPI hv_iter_Release( IIterator_HSTRING *i )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVectorView_HSTRING_Release( &impl->view->IVectorView_iface );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hv_iter_GetIids( IIterator_HSTRING *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IIterator_HSTRING }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI hv_iter_GetRuntimeClassName( IIterator_HSTRING *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<String>", n ); }
static HRESULT WINAPI hv_iter_GetTrustLevel( IIterator_HSTRING *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI hv_iter_get_Current( IIterator_HSTRING *i, HSTRING *v )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( i );
    if (!v) return E_POINTER;
    if (impl->pos >= impl->view->count) { *v = NULL; return E_BOUNDS; }
    return WindowsDuplicateString( impl->view->items[impl->pos], v );
}
static HRESULT WINAPI hv_iter_get_HasCurrent( IIterator_HSTRING *i, boolean *v )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( i );
    if (!v) return E_POINTER;
    *v = impl->pos < impl->view->count;
    return S_OK;
}
static HRESULT WINAPI hv_iter_MoveNext( IIterator_HSTRING *i, boolean *v )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( i );
    if (impl->pos < impl->view->count) impl->pos++;
    if (v) *v = impl->pos < impl->view->count;
    return S_OK;
}
static HRESULT WINAPI hv_iter_GetMany( IIterator_HSTRING *i, UINT32 cap, HSTRING *buf, UINT32 *actual )
{
    struct http_hstr_vec_iter *impl = impl_from_hv_iter( i );
    UINT32 n = 0;
    while (n < cap && impl->pos < impl->view->count)
    {
        WindowsDuplicateString( impl->view->items[impl->pos++], &buf[n++] );
    }
    if (actual) *actual = n;
    return S_OK;
}
static const IIterator_HSTRINGVtbl hv_iter_vtbl =
{
    hv_iter_QI, hv_iter_AddRef, hv_iter_Release,
    hv_iter_GetIids, hv_iter_GetRuntimeClassName, hv_iter_GetTrustLevel,
    hv_iter_get_Current, hv_iter_get_HasCurrent, hv_iter_MoveNext, hv_iter_GetMany,
};

static HRESULT WINAPI hv_view_QI( IVectorView_HSTRING *iface, REFIID iid, void **out )
{
    struct http_hstr_vec_view *impl = impl_from_hv_view( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_HSTRING ))
    { *out = &impl->IVectorView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_HSTRING ))
    { *out = &impl->IIterable_iface; IIterable_HSTRING_AddRef( &impl->IIterable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IVectorView_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI hv_view_AddRef( IVectorView_HSTRING *i ) { return InterlockedIncrement( &impl_from_hv_view( i )->ref ); }
static ULONG WINAPI hv_view_Release( IVectorView_HSTRING *i )
{
    struct http_hstr_vec_view *impl = impl_from_hv_view( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) WindowsDeleteString( impl->items[k] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hv_view_GetIids( IVectorView_HSTRING *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI hv_view_GetRuntimeClassName( IVectorView_HSTRING *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IVectorView`1<String>", n ); }
static HRESULT WINAPI hv_view_GetTrustLevel( IVectorView_HSTRING *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI hv_view_GetAt( IVectorView_HSTRING *i, UINT32 idx, HSTRING *v )
{
    struct http_hstr_vec_view *impl = impl_from_hv_view( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    return WindowsDuplicateString( impl->items[idx], v );
}
static HRESULT WINAPI hv_view_get_Size( IVectorView_HSTRING *i, UINT32 *sz )
{ if (!sz) return E_POINTER; *sz = impl_from_hv_view( i )->count; return S_OK; }
static HRESULT WINAPI hv_view_IndexOf( IVectorView_HSTRING *i, HSTRING val, UINT32 *idx, boolean *found )
{
    struct http_hstr_vec_view *impl = impl_from_hv_view( i );
    UINT32 k;
    INT32 cmp;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal( impl->items[k], val, &cmp )) && cmp == 0)
        { if (idx) *idx = k; if (found) *found = TRUE; return S_OK; }
    }
    if (idx) *idx = 0;
    if (found) *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI hv_view_GetMany( IVectorView_HSTRING *i, UINT32 start, UINT32 cap, HSTRING *buf, UINT32 *actual )
{
    struct http_hstr_vec_view *impl = impl_from_hv_view( i );
    UINT32 n = 0;
    while (n < cap && start + n < impl->count)
    {
        WindowsDuplicateString( impl->items[start + n], &buf[n] );
        n++;
    }
    if (actual) *actual = n;
    return S_OK;
}
static const IVectorView_HSTRINGVtbl hv_view_vtbl =
{
    hv_view_QI, hv_view_AddRef, hv_view_Release,
    hv_view_GetIids, hv_view_GetRuntimeClassName, hv_view_GetTrustLevel,
    hv_view_GetAt, hv_view_get_Size, hv_view_IndexOf, hv_view_GetMany,
};

DEFINE_IINSPECTABLE_( hv_iter_able, IIterable_HSTRING, struct http_hstr_vec_view,
        impl_from_hv_iterable, IIterable_iface, &impl->IVectorView_iface )
static HRESULT WINAPI hv_iter_able_First( IIterable_HSTRING *i, IIterator_HSTRING **out )
{
    struct http_hstr_vec_view *view = impl_from_hv_iterable( i );
    struct http_hstr_vec_iter *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &hv_iter_vtbl;
    it->ref = 1;
    it->view = view;
    IVectorView_HSTRING_AddRef( &view->IVectorView_iface );
    *out = &it->iface;
    return S_OK;
}
static const IIterable_HSTRINGVtbl hv_iterable_vtbl =
{
    hv_iter_able_QueryInterface, hv_iter_able_AddRef, hv_iter_able_Release,
    hv_iter_able_GetIids, hv_iter_able_GetRuntimeClassName, hv_iter_able_GetTrustLevel,
    hv_iter_able_First,
};

static inline struct cert_vec_iter *impl_from_cv_iter( IIterator_Certificate *i )
{ return CONTAINING_RECORD( i, struct cert_vec_iter, iface ); }
static inline struct cert_vec_view *impl_from_cv_view( IVectorView_Certificate *i )
{ return CONTAINING_RECORD( i, struct cert_vec_view, IVectorView_iface ); }

static HRESULT WINAPI cv_iter_QI( IIterator_Certificate *iface, REFIID iid, void **out )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_Certificate ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cv_iter_AddRef( IIterator_Certificate *i ) { return InterlockedIncrement( &impl_from_cv_iter( i )->ref ); }
static ULONG WINAPI cv_iter_Release( IIterator_Certificate *i )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVectorView_Certificate_Release( &impl->view->IVectorView_iface );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cv_iter_GetIids( IIterator_Certificate *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IIterator_Certificate }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cv_iter_GetRuntimeClassName( IIterator_Certificate *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<Windows.Security.Cryptography.Certificates.Certificate>", n ); }
static HRESULT WINAPI cv_iter_GetTrustLevel( IIterator_Certificate *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cv_iter_get_Current( IIterator_Certificate *i, ICertificate **v )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( i );
    if (!v) return E_POINTER;
    if (impl->pos >= impl->view->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->view->items[impl->pos];
    ICertificate_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI cv_iter_get_HasCurrent( IIterator_Certificate *i, boolean *v )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( i );
    if (!v) return E_POINTER;
    *v = impl->pos < impl->view->count;
    return S_OK;
}
static HRESULT WINAPI cv_iter_MoveNext( IIterator_Certificate *i, boolean *v )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( i );
    if (impl->pos < impl->view->count) impl->pos++;
    if (v) *v = impl->pos < impl->view->count;
    return S_OK;
}
static HRESULT WINAPI cv_iter_GetMany( IIterator_Certificate *i, UINT32 cap, ICertificate **buf, UINT32 *actual )
{
    struct cert_vec_iter *impl = impl_from_cv_iter( i );
    UINT32 n = 0;
    while (n < cap && impl->pos < impl->view->count)
    {
        buf[n] = impl->view->items[impl->pos++];
        ICertificate_AddRef( buf[n] );
        n++;
    }
    if (actual) *actual = n;
    return S_OK;
}
static const IIterator_CertificateVtbl cv_iter_vtbl =
{
    cv_iter_QI, cv_iter_AddRef, cv_iter_Release,
    cv_iter_GetIids, cv_iter_GetRuntimeClassName, cv_iter_GetTrustLevel,
    cv_iter_get_Current, cv_iter_get_HasCurrent, cv_iter_MoveNext, cv_iter_GetMany,
};

static HRESULT WINAPI cv_view_QI( IVectorView_Certificate *iface, REFIID iid, void **out )
{
    struct cert_vec_view *impl = impl_from_cv_view( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_Certificate ))
    { *out = &impl->IVectorView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_Certificate ))
    { *out = &impl->IIterable_iface; IIterable_Certificate_AddRef( &impl->IIterable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IVectorView_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cv_view_AddRef( IVectorView_Certificate *i ) { return InterlockedIncrement( &impl_from_cv_view( i )->ref ); }
static ULONG WINAPI cv_view_Release( IVectorView_Certificate *i )
{
    struct cert_vec_view *impl = impl_from_cv_view( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) ICertificate_Release( impl->items[k] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cv_view_GetIids( IVectorView_Certificate *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IVectorView_Certificate, IID_IIterable_Certificate }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cv_view_GetRuntimeClassName( IVectorView_Certificate *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.Collections.IVectorView`1<Windows.Security.Cryptography.Certificates.Certificate>", n ); }
static HRESULT WINAPI cv_view_GetTrustLevel( IVectorView_Certificate *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cv_view_GetAt( IVectorView_Certificate *i, UINT32 idx, ICertificate **v )
{
    struct cert_vec_view *impl = impl_from_cv_view( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[idx];
    ICertificate_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI cv_view_get_Size( IVectorView_Certificate *i, UINT32 *sz )
{ if (!sz) return E_POINTER; *sz = impl_from_cv_view( i )->count; return S_OK; }
static HRESULT WINAPI cv_view_IndexOf( IVectorView_Certificate *i, ICertificate *val, UINT32 *idx, boolean *found )
{
    struct cert_vec_view *impl = impl_from_cv_view( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == val)
        { if (idx) *idx = k; if (found) *found = TRUE; return S_OK; }
    }
    if (idx) *idx = 0;
    if (found) *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI cv_view_GetMany( IVectorView_Certificate *i, UINT32 start, UINT32 cap, ICertificate **buf, UINT32 *actual )
{
    struct cert_vec_view *impl = impl_from_cv_view( i );
    UINT32 n = 0;
    while (n < cap && start + n < impl->count)
    {
        buf[n] = impl->items[start + n];
        ICertificate_AddRef( buf[n] );
        n++;
    }
    if (actual) *actual = n;
    return S_OK;
}
static const IVectorView_CertificateVtbl cv_view_vtbl =
{
    cv_view_QI, cv_view_AddRef, cv_view_Release,
    cv_view_GetIids, cv_view_GetRuntimeClassName, cv_view_GetTrustLevel,
    cv_view_GetAt, cv_view_get_Size, cv_view_IndexOf, cv_view_GetMany,
};

DEFINE_IINSPECTABLE_( cv_iterable, IIterable_Certificate, struct cert_vec_view,
        impl_from_cv_iterable, IIterable_iface, &impl->IVectorView_iface )
static HRESULT WINAPI cv_iterable_First( IIterable_Certificate *i, IIterator_Certificate **out )
{
    struct cert_vec_view *view = impl_from_cv_iterable( i );
    struct cert_vec_iter *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &cv_iter_vtbl;
    it->ref = 1;
    it->view = view;
    IVectorView_Certificate_AddRef( &view->IVectorView_iface );
    *out = &it->iface;
    return S_OK;
}
static const IIterable_CertificateVtbl cv_iterable_vtbl =
{
    cv_iterable_QueryInterface, cv_iterable_AddRef, cv_iterable_Release,
    cv_iterable_GetIids, cv_iterable_GetRuntimeClassName, cv_iterable_GetTrustLevel,
    cv_iterable_First,
};

static HRESULT cert_vec_view_create( ICertificate **items, UINT32 count, IVectorView_Certificate **out )
{
    struct cert_vec_view *v;
    UINT32 k;
    if (!(v = calloc( 1, sizeof(*v) ))) return E_OUTOFMEMORY;
    v->IVectorView_iface.lpVtbl = &cv_view_vtbl;
    v->IIterable_iface.lpVtbl = &cv_iterable_vtbl;
    v->ref = 1;
    if (count)
    {
        v->items = malloc( count * sizeof(*v->items) );
        if (!v->items) { free( v ); return E_OUTOFMEMORY; }
        for (k = 0; k < count; k++)
        {
            v->items[k] = items[k];
            ICertificate_AddRef( items[k] );
        }
        v->count = count;
    }
    *out = &v->IVectorView_iface;
    return S_OK;
}

static inline struct http_cert_chain *impl_from_cert_chain( ICertificateChain *i )
{ return CONTAINING_RECORD( i, struct http_cert_chain, iface ); }
static HRESULT WINAPI cert_chain_QI( ICertificateChain *iface, REFIID iid, void **out )
{
    struct http_cert_chain *impl = impl_from_cert_chain( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICertificateChain ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cert_chain_AddRef( ICertificateChain *i ) { return InterlockedIncrement( &impl_from_cert_chain( i )->ref ); }
static ULONG WINAPI cert_chain_Release( ICertificateChain *i )
{
    struct http_cert_chain *impl = impl_from_cert_chain( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) ICertificate_Release( impl->certs[k] );
        free( impl->certs );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cert_chain_GetIids( ICertificateChain *i, ULONG *c, IID **id )
{ const IID list[] = { IID_ICertificateChain }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cert_chain_GetRuntimeClassName( ICertificateChain *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Security_Cryptography_Certificates_CertificateChain, n ); }
static HRESULT WINAPI cert_chain_GetTrustLevel( ICertificateChain *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cert_chain_Validate( ICertificateChain *i, ChainValidationResult *status )
{
    if (!status) return E_POINTER;
    *status = impl_from_cert_chain( i )->status;
    return S_OK;
}
static HRESULT WINAPI cert_chain_GetCertificates( ICertificateChain *i, boolean include_root, IVectorView_Certificate **out )
{
    struct http_cert_chain *impl = impl_from_cert_chain( i );
    UINT32 n = impl->count;
    if (!out) return E_POINTER;
    if (!include_root && n > 1) n--;
    return cert_vec_view_create( impl->certs, n, out );
}
static const ICertificateChainVtbl cert_chain_vtbl =
{
    cert_chain_QI, cert_chain_AddRef, cert_chain_Release,
    cert_chain_GetIids, cert_chain_GetRuntimeClassName, cert_chain_GetTrustLevel,
    cert_chain_Validate, cert_chain_GetCertificates,
};

static inline struct http_cert_chain_op *impl_from_chain_op( IAsyncOperation_CertificateChain *i )
{ return CONTAINING_RECORD( i, struct http_cert_chain_op, IAsyncOperation_iface ); }
static HRESULT WINAPI chain_op_QI( IAsyncOperation_CertificateChain *iface, REFIID iid, void **out )
{
    struct http_cert_chain_op *impl = impl_from_chain_op( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_CertificateChain ))
    { *out = &impl->IAsyncOperation_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    { *out = &impl->IAsyncInfo_iface; IAsyncInfo_AddRef( &impl->IAsyncInfo_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IAsyncOperation_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI chain_op_AddRef( IAsyncOperation_CertificateChain *i ) { return InterlockedIncrement( &impl_from_chain_op( i )->ref ); }
static ULONG WINAPI chain_op_Release( IAsyncOperation_CertificateChain *i )
{
    struct http_cert_chain_op *impl = impl_from_chain_op( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) ICertificateChain_Release( impl->result );
        if (impl->handler) IAsyncOperationCompletedHandler_CertificateChain_Release( impl->handler );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI chain_op_GetIids( IAsyncOperation_CertificateChain *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IAsyncOperation_CertificateChain, IID_IAsyncInfo }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI chain_op_GetRuntimeClassName( IAsyncOperation_CertificateChain *i, HSTRING *n )
{ return http_make_hstring( L"Windows.Foundation.IAsyncOperation`1<Windows.Security.Cryptography.Certificates.CertificateChain>", n ); }
static HRESULT WINAPI chain_op_GetTrustLevel( IAsyncOperation_CertificateChain *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI chain_op_put_Completed( IAsyncOperation_CertificateChain *i, IAsyncOperationCompletedHandler_CertificateChain *h )
{
    struct http_cert_chain_op *impl = impl_from_chain_op( i );
    if (impl->handler) return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    impl->handler = h;
    if (h)
    {
        IAsyncOperationCompletedHandler_CertificateChain_AddRef( h );
        IAsyncOperationCompletedHandler_CertificateChain_Invoke( h, i, SUCCEEDED(impl->hr) ? Completed : Error );
    }
    return S_OK;
}
static HRESULT WINAPI chain_op_get_Completed( IAsyncOperation_CertificateChain *i, IAsyncOperationCompletedHandler_CertificateChain **h )
{
    struct http_cert_chain_op *impl = impl_from_chain_op( i );
    if (!h) return E_POINTER;
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_CertificateChain_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI chain_op_GetResults( IAsyncOperation_CertificateChain *i, ICertificateChain **res )
{
    struct http_cert_chain_op *impl = impl_from_chain_op( i );
    if (!res) return E_POINTER;
    if (FAILED(impl->hr)) { *res = NULL; return impl->hr; }
    *res = impl->result;
    if (*res) ICertificateChain_AddRef( *res );
    return S_OK;
}
static const IAsyncOperation_CertificateChainVtbl chain_op_vtbl =
{
    chain_op_QI, chain_op_AddRef, chain_op_Release,
    chain_op_GetIids, chain_op_GetRuntimeClassName, chain_op_GetTrustLevel,
    chain_op_put_Completed, chain_op_get_Completed, chain_op_GetResults,
};

DEFINE_IINSPECTABLE_( chain_op_info, IAsyncInfo, struct http_cert_chain_op,
        impl_from_chain_op_info, IAsyncInfo_iface, &impl->IAsyncOperation_iface )
static HRESULT WINAPI chain_op_info_get_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_chain_op_info( i )->id; return S_OK; }
static HRESULT WINAPI chain_op_info_get_Status( IAsyncInfo *i, AsyncStatus *st )
{ *st = SUCCEEDED(impl_from_chain_op_info( i )->hr) ? Completed : Error; return S_OK; }
static HRESULT WINAPI chain_op_info_get_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = impl_from_chain_op_info( i )->hr; return S_OK; }
static HRESULT WINAPI chain_op_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI chain_op_info_Close( IAsyncInfo *i ) { return S_OK; }
static const IAsyncInfoVtbl chain_op_info_vtbl =
{
    chain_op_info_QueryInterface, chain_op_info_AddRef, chain_op_info_Release,
    chain_op_info_GetIids, chain_op_info_GetRuntimeClassName, chain_op_info_GetTrustLevel,
    chain_op_info_get_Id, chain_op_info_get_Status, chain_op_info_get_ErrorCode,
    chain_op_info_Cancel, chain_op_info_Close,
};

static ChainValidationResult map_cert_chain_error( DWORD err )
{
    if (!err) return ChainValidationResult_Success;
    if (err & CERT_TRUST_IS_UNTRUSTED_ROOT) return ChainValidationResult_Untrusted;
    if (err & CERT_TRUST_IS_REVOKED) return ChainValidationResult_Revoked;
    if (err & CERT_TRUST_IS_NOT_TIME_VALID) return ChainValidationResult_Expired;
    if (err & CERT_TRUST_IS_PARTIAL_CHAIN) return ChainValidationResult_IncompleteChain;
    if (err & CERT_TRUST_IS_NOT_SIGNATURE_VALID) return ChainValidationResult_InvalidSignature;
    if (err & CERT_TRUST_IS_NOT_VALID_FOR_USAGE) return ChainValidationResult_WrongUsage;
    if (err & CERT_TRUST_INVALID_BASIC_CONSTRAINTS) return ChainValidationResult_BasicConstraintsError;
    return ChainValidationResult_OtherErrors;
}

static HRESULT build_cert_chain_obj( PCCERT_CONTEXT ctx, ICertificateChain **out )
{
    struct http_cert_chain *chain;
    CERT_CHAIN_PARA para;
    PCCERT_CHAIN_CONTEXT chain_ctx = NULL;

    if (!(chain = calloc( 1, sizeof(*chain) ))) return E_OUTOFMEMORY;
    chain->iface.lpVtbl = &cert_chain_vtbl;
    chain->ref = 1;
    chain->status = ChainValidationResult_Success;

    memset( &para, 0, sizeof(para) );
    para.cbSize = sizeof(para);
    if (CertGetCertificateChain( NULL, ctx, NULL, ctx->hCertStore, &para, 0, NULL, &chain_ctx ) && chain_ctx)
    {
        chain->status = map_cert_chain_error( chain_ctx->TrustStatus.dwErrorStatus );
        if (chain_ctx->cChain > 0 && chain_ctx->rgpChain[0]->cElement > 0)
        {
            PCERT_SIMPLE_CHAIN sc = chain_ctx->rgpChain[0];
            UINT32 k;
            chain->certs = calloc( sc->cElement, sizeof(*chain->certs) );
            if (chain->certs)
            {
                for (k = 0; k < sc->cElement; k++)
                {
                    ICertificate *c = NULL;
                    if (SUCCEEDED(http_cert_create( sc->rgpElement[k]->pCertContext, &c )))
                        chain->certs[chain->count++] = c;
                }
            }
        }
        CertFreeCertificateChain( chain_ctx );
    }
    else
    {
        ICertificate *c = NULL;
        if (SUCCEEDED(http_cert_create( ctx, &c )))
        {
            chain->certs = malloc( sizeof(*chain->certs) );
            if (chain->certs) { chain->certs[0] = c; chain->count = 1; }
            else ICertificate_Release( c );
        }
    }

    *out = &chain->iface;
    return S_OK;
}

static inline struct http_cert *impl_from_http_cert( ICertificate *i )
{ return CONTAINING_RECORD( i, struct http_cert, iface ); }

static HRESULT WINAPI http_cert_QI( ICertificate *iface, REFIID iid, void **out )
{
    struct http_cert *impl = impl_from_http_cert( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICertificate ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI http_cert_AddRef( ICertificate *i ) { return InterlockedIncrement( &impl_from_http_cert( i )->ref ); }
static ULONG WINAPI http_cert_Release( ICertificate *i )
{
    struct http_cert *impl = impl_from_http_cert( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ctx) CertFreeCertificateContext( impl->ctx );
        WindowsDeleteString( impl->friendly_name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI http_cert_GetIids( ICertificate *i, ULONG *c, IID **id )
{ const IID list[] = { IID_ICertificate }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI http_cert_GetRuntimeClassName( ICertificate *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Security_Cryptography_Certificates_Certificate, n ); }
static HRESULT WINAPI http_cert_GetTrustLevel( ICertificate *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }

static HRESULT http_cert_build_chain_common( ICertificate *i, IAsyncOperation_CertificateChain **out )
{
    struct http_cert *impl = impl_from_http_cert( i );
    struct http_cert_chain_op *op;
    static LONG next_id = 1000;
    if (!out) return E_POINTER;
    if (!(op = calloc( 1, sizeof(*op) ))) return E_OUTOFMEMORY;
    op->IAsyncOperation_iface.lpVtbl = &chain_op_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &chain_op_info_vtbl;
    op->ref = 1;
    op->id = (UINT32)InterlockedIncrement( &next_id );
    op->hr = build_cert_chain_obj( impl->ctx, &op->result );
    *out = &op->IAsyncOperation_iface;
    return S_OK;
}
static HRESULT WINAPI http_cert_BuildChainAsync( ICertificate *i, IIterable_Certificate *certs,
        IAsyncOperation_CertificateChain **out )
{ return http_cert_build_chain_common( i, out ); }
static HRESULT WINAPI http_cert_BuildChainWithParametersAsync( ICertificate *i, IIterable_Certificate *certs,
        IChainBuildingParameters *params, IAsyncOperation_CertificateChain **out )
{ return http_cert_build_chain_common( i, out ); }
static HRESULT WINAPI http_cert_get_SerialNumber( ICertificate *i, UINT32 *size, BYTE **val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    DWORD len = impl->ctx->pCertInfo->SerialNumber.cbData, k;
    BYTE *buf;
    if (!size || !val) return E_POINTER;
    buf = CoTaskMemAlloc( len ? len : 1 );
    if (!buf) return E_OUTOFMEMORY;
    /* CryptoAPI stores SerialNumber little-endian; WinRT returns big-endian */
    for (k = 0; k < len; k++)
        buf[k] = impl->ctx->pCertInfo->SerialNumber.pbData[len - 1 - k];
    *size = len;
    *val = buf;
    return S_OK;
}
static HRESULT WINAPI http_cert_GetHashValueWithAlgorithm( ICertificate *i, HSTRING alg, UINT32 *size, BYTE **val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    const WCHAR *alg_str = alg ? WindowsGetStringRawBuffer( alg, NULL ) : L"SHA1";
    DWORD prop_id = CERT_SHA1_HASH_PROP_ID;
    DWORD cb = 0;
    BYTE *buf;
    if (!size || !val) return E_POINTER;
    if (alg_str && !_wcsicmp( alg_str, L"SHA256" ))
    {
        if (!CryptHashCertificate( 0, CALG_SHA_256, 0, impl->ctx->pbCertEncoded, impl->ctx->cbCertEncoded, NULL, &cb ) || !cb)
            return HRESULT_FROM_WIN32( GetLastError() );
        buf = CoTaskMemAlloc( cb );
        if (!buf) return E_OUTOFMEMORY;
        if (!CryptHashCertificate( 0, CALG_SHA_256, 0, impl->ctx->pbCertEncoded, impl->ctx->cbCertEncoded, buf, &cb ))
        {
            CoTaskMemFree( buf );
            return HRESULT_FROM_WIN32( GetLastError() );
        }
        *size = cb;
        *val = buf;
        return S_OK;
    }
    if (alg_str && !_wcsicmp( alg_str, L"MD5" )) prop_id = CERT_MD5_HASH_PROP_ID;
    if (!CertGetCertificateContextProperty( impl->ctx, prop_id, NULL, &cb ) || !cb)
        return HRESULT_FROM_WIN32( GetLastError() );
    buf = CoTaskMemAlloc( cb );
    if (!buf) return E_OUTOFMEMORY;
    if (!CertGetCertificateContextProperty( impl->ctx, prop_id, buf, &cb ))
    {
        CoTaskMemFree( buf );
        return HRESULT_FROM_WIN32( GetLastError() );
    }
    *size = cb;
    *val = buf;
    return S_OK;
}
static HRESULT WINAPI http_cert_GetHashValue( ICertificate *i, UINT32 *size, BYTE **val )
{ return http_cert_GetHashValueWithAlgorithm( i, NULL, size, val ); }
static HRESULT WINAPI http_cert_GetCertificateBlob( ICertificate *i, IBuffer **val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    if (!val) return E_POINTER;
    return http_buffer_create( impl->ctx->pbCertEncoded, impl->ctx->cbCertEncoded, val );
}
static HRESULT WINAPI http_cert_get_Subject( ICertificate *i, HSTRING *val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    WCHAR buf[1024];
    if (!val) return E_POINTER;
    buf[0] = 0;
    CertGetNameStringW( impl->ctx, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, NULL, buf, ARRAY_SIZE(buf) );
    return http_make_hstring( buf, val );
}
static HRESULT WINAPI http_cert_get_Issuer( ICertificate *i, HSTRING *val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    WCHAR buf[1024];
    if (!val) return E_POINTER;
    buf[0] = 0;
    CertGetNameStringW( impl->ctx, CERT_NAME_SIMPLE_DISPLAY_TYPE, CERT_NAME_ISSUER_FLAG, NULL, buf, ARRAY_SIZE(buf) );
    return http_make_hstring( buf, val );
}
static HRESULT WINAPI http_cert_get_HasPrivateKey( ICertificate *i, boolean *val )
{ if (!val) return E_POINTER; *val = FALSE; return S_OK; }
static HRESULT WINAPI http_cert_get_IsStronglyProtected( ICertificate *i, boolean *val )
{ if (!val) return E_POINTER; *val = FALSE; return S_OK; }
static HRESULT WINAPI http_cert_get_ValidFrom( ICertificate *i, DateTime *val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    ULARGE_INTEGER ui;
    if (!val) return E_POINTER;
    ui.LowPart = impl->ctx->pCertInfo->NotBefore.dwLowDateTime;
    ui.HighPart = impl->ctx->pCertInfo->NotBefore.dwHighDateTime;
    val->UniversalTime = (INT64)ui.QuadPart;
    return S_OK;
}
static HRESULT WINAPI http_cert_get_ValidTo( ICertificate *i, DateTime *val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    ULARGE_INTEGER ui;
    if (!val) return E_POINTER;
    ui.LowPart = impl->ctx->pCertInfo->NotAfter.dwLowDateTime;
    ui.HighPart = impl->ctx->pCertInfo->NotAfter.dwHighDateTime;
    val->UniversalTime = (INT64)ui.QuadPart;
    return S_OK;
}
static HRESULT WINAPI http_cert_get_EnhancedKeyUsages( ICertificate *i, IVectorView_HSTRING **val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    struct http_hstr_vec_view *view;
    DWORD cb = 0;
    if (!val) return E_POINTER;
    if (!(view = calloc( 1, sizeof(*view) ))) return E_OUTOFMEMORY;
    view->IVectorView_iface.lpVtbl = &hv_view_vtbl;
    view->IIterable_iface.lpVtbl = &hv_iterable_vtbl;
    view->ref = 1;
    if (CertGetEnhancedKeyUsage( impl->ctx, 0, NULL, &cb ) && cb)
    {
        PCERT_ENHKEY_USAGE eku = malloc( cb );
        if (eku && CertGetEnhancedKeyUsage( impl->ctx, 0, eku, &cb ) && eku->cUsageIdentifier)
        {
            DWORD k;
            view->items = calloc( eku->cUsageIdentifier, sizeof(*view->items) );
            if (view->items)
            {
                for (k = 0; k < eku->cUsageIdentifier; k++)
                {
                    WCHAR woid[128];
                    int wlen = MultiByteToWideChar( CP_ACP, 0, eku->rgpszUsageIdentifier[k], -1, woid, ARRAY_SIZE(woid) );
                    if (wlen > 0 && SUCCEEDED(http_make_hstring( woid, &view->items[view->count] )))
                        view->count++;
                }
            }
        }
        free( eku );
    }
    *val = &view->IVectorView_iface;
    return S_OK;
}
static HRESULT WINAPI http_cert_put_FriendlyName( ICertificate *i, HSTRING val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    WindowsDeleteString( impl->friendly_name );
    impl->friendly_name = NULL;
    if (val) return WindowsDuplicateString( val, &impl->friendly_name );
    return S_OK;
}
static HRESULT WINAPI http_cert_get_FriendlyName( ICertificate *i, HSTRING *val )
{
    struct http_cert *impl = impl_from_http_cert( i );
    if (!val) return E_POINTER;
    if (impl->friendly_name) return WindowsDuplicateString( impl->friendly_name, val );
    return http_make_hstring( L"", val );
}
static const ICertificateVtbl http_cert_vtbl =
{
    http_cert_QI, http_cert_AddRef, http_cert_Release,
    http_cert_GetIids, http_cert_GetRuntimeClassName, http_cert_GetTrustLevel,
    http_cert_BuildChainAsync, http_cert_BuildChainWithParametersAsync,
    http_cert_get_SerialNumber, http_cert_GetHashValue, http_cert_GetHashValueWithAlgorithm,
    http_cert_GetCertificateBlob, http_cert_get_Subject, http_cert_get_Issuer,
    http_cert_get_HasPrivateKey, http_cert_get_IsStronglyProtected,
    http_cert_get_ValidFrom, http_cert_get_ValidTo, http_cert_get_EnhancedKeyUsages,
    http_cert_put_FriendlyName, http_cert_get_FriendlyName,
};

static HRESULT http_cert_create( PCCERT_CONTEXT ctx, ICertificate **out )
{
    struct http_cert *c;
    if (!ctx || !out) return E_INVALIDARG;
    if (!(c = calloc( 1, sizeof(*c) ))) return E_OUTOFMEMORY;
    c->iface.lpVtbl = &http_cert_vtbl;
    c->ref = 1;
    c->ctx = CertDuplicateCertificateContext( ctx );
    *out = &c->iface;
    return S_OK;
}

struct custom_val_args
{
    IHttpServerCustomValidationRequestedEventArgs iface;
    IUnknown *ftm;
    LONG ref;
    IHttpRequestMessage *request;
    ICertificate *server_cert;
    IVectorView_Certificate *intermediate_certs;
    IVector_ChainValidationResult *errors_vec;
    SocketSslErrorSeverity severity;
    BOOL rejected;
    LONG deferrals;
    HANDLE deferral_done;
};

struct custom_val_deferral
{
    IDeferral IDeferral_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    struct custom_val_args *args;
    BOOL completed;
};

static inline struct custom_val_deferral *impl_from_cvd( IDeferral *i )
{ return CONTAINING_RECORD( i, struct custom_val_deferral, IDeferral_iface ); }
static void cvd_finish( struct custom_val_deferral *d )
{
    if (!InterlockedExchange( (LONG *)&d->completed, TRUE ))
    {
        if (InterlockedDecrement( &d->args->deferrals ) == 0 && d->args->deferral_done)
            SetEvent( d->args->deferral_done );
    }
}
static HRESULT WINAPI cvd_QI( IDeferral *iface, REFIID iid, void **out )
{
    struct custom_val_deferral *impl = impl_from_cvd( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IDeferral ))
    { *out = &impl->IDeferral_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable ))
    { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IDeferral_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cvd_AddRef( IDeferral *i ) { return InterlockedIncrement( &impl_from_cvd( i )->ref ); }
static ULONG WINAPI cvd_Release( IDeferral *i )
{
    struct custom_val_deferral *impl = impl_from_cvd( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        cvd_finish( impl );
        IHttpServerCustomValidationRequestedEventArgs_Release( &impl->args->iface );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cvd_GetIids( IDeferral *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IDeferral, IID_IClosable }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cvd_GetRuntimeClassName( IDeferral *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Foundation_Deferral, n ); }
static HRESULT WINAPI cvd_GetTrustLevel( IDeferral *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cvd_Complete( IDeferral *i )
{ cvd_finish( impl_from_cvd( i ) ); return S_OK; }
static const IDeferralVtbl cvd_vtbl =
{ cvd_QI, cvd_AddRef, cvd_Release, cvd_GetIids, cvd_GetRuntimeClassName, cvd_GetTrustLevel, cvd_Complete };

DEFINE_IINSPECTABLE( cvd_close, IClosable, struct custom_val_deferral, IDeferral_iface )
static HRESULT WINAPI cvd_close_Close( IClosable *i )
{ cvd_finish( impl_from_IClosable( i ) ); return S_OK; }
static const IClosableVtbl cvd_close_vtbl =
{ cvd_close_QueryInterface, cvd_close_AddRef, cvd_close_Release, cvd_close_GetIids, cvd_close_GetRuntimeClassName, cvd_close_GetTrustLevel, cvd_close_Close };

static inline struct custom_val_args *impl_from_cva( IHttpServerCustomValidationRequestedEventArgs *i )
{ return CONTAINING_RECORD( i, struct custom_val_args, iface ); }
static HRESULT WINAPI cva_QI( IHttpServerCustomValidationRequestedEventArgs *iface, REFIID iid, void **out )
{
    struct custom_val_args *impl = impl_from_cva( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpServerCustomValidationRequestedEventArgs ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cva_AddRef( IHttpServerCustomValidationRequestedEventArgs *i ) { return InterlockedIncrement( &impl_from_cva( i )->ref ); }
static ULONG WINAPI cva_Release( IHttpServerCustomValidationRequestedEventArgs *i )
{
    struct custom_val_args *impl = impl_from_cva( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->request) IHttpRequestMessage_Release( impl->request );
        if (impl->server_cert) ICertificate_Release( impl->server_cert );
        if (impl->intermediate_certs) IVectorView_Certificate_Release( impl->intermediate_certs );
        if (impl->errors_vec) IVector_ChainValidationResult_Release( impl->errors_vec );
        if (impl->deferral_done) CloseHandle( impl->deferral_done );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cva_GetIids( IHttpServerCustomValidationRequestedEventArgs *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IHttpServerCustomValidationRequestedEventArgs }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI cva_GetRuntimeClassName( IHttpServerCustomValidationRequestedEventArgs *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Filters_HttpServerCustomValidationRequestedEventArgs, n ); }
static HRESULT WINAPI cva_GetTrustLevel( IHttpServerCustomValidationRequestedEventArgs *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cva_get_RequestMessage( IHttpServerCustomValidationRequestedEventArgs *i, IHttpRequestMessage **v )
{ *v = impl_from_cva( i )->request; if (*v) IHttpRequestMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cva_get_ServerCertificate( IHttpServerCustomValidationRequestedEventArgs *i, ICertificate **v )
{
    struct custom_val_args *impl = impl_from_cva( i );
    if (!v) return E_POINTER;
    *v = impl->server_cert;
    if (*v) ICertificate_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI cva_get_ServerCertificateErrorSeverity( IHttpServerCustomValidationRequestedEventArgs *i, SocketSslErrorSeverity *v )
{ *v = impl_from_cva( i )->severity; return S_OK; }
static HRESULT WINAPI cva_get_ServerCertificateErrors( IHttpServerCustomValidationRequestedEventArgs *i, IVectorView_ChainValidationResult **v )
{ return IVector_ChainValidationResult_GetView( impl_from_cva( i )->errors_vec, v ); }
static HRESULT WINAPI cva_get_ServerIntermediateCertificates( IHttpServerCustomValidationRequestedEventArgs *i, IVectorView_Certificate **v )
{
    struct custom_val_args *impl = impl_from_cva( i );
    if (!v) return E_POINTER;
    if (impl->intermediate_certs)
    {
        *v = impl->intermediate_certs;
        IVectorView_Certificate_AddRef( *v );
        return S_OK;
    }
    return cert_vec_view_create( NULL, 0, v );
}
static HRESULT WINAPI cva_Reject( IHttpServerCustomValidationRequestedEventArgs *i )
{ impl_from_cva( i )->rejected = TRUE; return S_OK; }
static HRESULT WINAPI cva_GetDeferral( IHttpServerCustomValidationRequestedEventArgs *i, IDeferral **out )
{
    struct custom_val_args *impl = impl_from_cva( i );
    struct custom_val_deferral *d = calloc( 1, sizeof(*d) );
    if (!d) return E_OUTOFMEMORY;
    d->IDeferral_iface.lpVtbl = &cvd_vtbl;
    d->IClosable_iface.lpVtbl = &cvd_close_vtbl;
    d->ref = 1;
    d->args = impl;
    IHttpServerCustomValidationRequestedEventArgs_AddRef( &impl->iface );
    InterlockedIncrement( &impl->deferrals );
    if (impl->deferral_done) ResetEvent( impl->deferral_done );
    *out = &d->IDeferral_iface;
    return S_OK;
}
static const IHttpServerCustomValidationRequestedEventArgsVtbl cva_vtbl =
{
    cva_QI, cva_AddRef, cva_Release, cva_GetIids, cva_GetRuntimeClassName, cva_GetTrustLevel,
    cva_get_RequestMessage, cva_get_ServerCertificate, cva_get_ServerCertificateErrorSeverity,
    cva_get_ServerCertificateErrors, cva_get_ServerIntermediateCertificates, cva_Reject, cva_GetDeferral,
};

/* ======================== HttpBaseProtocolFilter ======================== */

struct validation_handler_entry
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs *handler;
};

struct http_base_filter
{
    IHttpBaseProtocolFilter IHttpBaseProtocolFilter_iface;
    IHttpBaseProtocolFilter2 IHttpBaseProtocolFilter2_iface;
    IHttpBaseProtocolFilter3 IHttpBaseProtocolFilter3_iface;
    IHttpBaseProtocolFilter4 IHttpBaseProtocolFilter4_iface;
    IHttpBaseProtocolFilter5 IHttpBaseProtocolFilter5_iface;
    IHttpFilter IHttpFilter_iface;
    IClosable IClosable_iface;
    struct http_weak_source weak_src;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL closed;

    boolean allow_auto_redirect;
    boolean allow_ui;
    boolean automatic_decompression;
    UINT32 max_connections_per_server;
    boolean use_proxy;
    HttpVersion max_version;
    HttpCookieUsageBehavior cookie_usage_behavior;

    IHttpCacheControl *cache_control;
    IHttpCookieManager *cookie_manager;
    ICertificate *client_cert;
    IVector_ChainValidationResult *ignorable_errors;
    IPasswordCredential *proxy_cred;
    IPasswordCredential *server_cred;
    IUser *user;

    INT64 next_token;
    struct list validation_handlers;
};

static inline struct http_base_filter *impl_from_filter( IHttpBaseProtocolFilter *iface )
{ return CONTAINING_RECORD( iface, struct http_base_filter, IHttpBaseProtocolFilter_iface ); }

static HRESULT WINAPI filter_QI( IHttpBaseProtocolFilter *iface, REFIID iid, void **out )
{
    struct http_base_filter *impl = impl_from_filter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter ))
    { *out = &impl->IHttpBaseProtocolFilter_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter2 ))
    { *out = &impl->IHttpBaseProtocolFilter2_iface; IHttpBaseProtocolFilter2_AddRef( &impl->IHttpBaseProtocolFilter2_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter3 ))
    { *out = &impl->IHttpBaseProtocolFilter3_iface; IHttpBaseProtocolFilter3_AddRef( &impl->IHttpBaseProtocolFilter3_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter4 ))
    { *out = &impl->IHttpBaseProtocolFilter4_iface; IHttpBaseProtocolFilter4_AddRef( &impl->IHttpBaseProtocolFilter4_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter5 ))
    { *out = &impl->IHttpBaseProtocolFilter5_iface; IHttpBaseProtocolFilter5_AddRef( &impl->IHttpBaseProtocolFilter5_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpFilter ))
    { *out = &impl->IHttpFilter_iface; IHttpFilter_AddRef( &impl->IHttpFilter_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable ))
    { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (http_is_weak_ref_source_iid( iid ))
    { *out = &impl->weak_src.IWeakReferenceSource_iface; IHttpBaseProtocolFilter_AddRef( iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpBaseProtocolFilter_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}

static ULONG WINAPI filter_AddRef( IHttpBaseProtocolFilter *iface ) { return InterlockedIncrement( &impl_from_filter( iface )->ref ); }
static ULONG WINAPI filter_Release( IHttpBaseProtocolFilter *iface )
{
    struct http_base_filter *impl = impl_from_filter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct validation_handler_entry *e, *next;
        http_weak_source_invalidate( &impl->weak_src );
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->validation_handlers, struct validation_handler_entry, entry )
        {
            list_remove( &e->entry );
            ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_Release( e->handler );
            free( e );
        }
        if (impl->cache_control) IHttpCacheControl_Release( impl->cache_control );
        if (impl->cookie_manager) IHttpCookieManager_Release( impl->cookie_manager );
        if (impl->client_cert) ICertificate_Release( impl->client_cert );
        if (impl->ignorable_errors) IVector_ChainValidationResult_Release( impl->ignorable_errors );
        if (impl->proxy_cred) IPasswordCredential_Release( impl->proxy_cred );
        if (impl->server_cred) IPasswordCredential_Release( impl->server_cred );
        if (impl->user) IUser_Release( impl->user );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI filter_GetIids( IHttpBaseProtocolFilter *iface, ULONG *c, IID **id )
{
    const IID list[] =
    {
        IID_IHttpBaseProtocolFilter, IID_IHttpBaseProtocolFilter2, IID_IHttpBaseProtocolFilter3,
        IID_IHttpBaseProtocolFilter4, IID_IHttpBaseProtocolFilter5, IID_IHttpFilter, IID_IClosable,
    };
    return http_copy_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI filter_GetRuntimeClassName( IHttpBaseProtocolFilter *iface, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Filters_HttpBaseProtocolFilter, n ); }
static HRESULT WINAPI filter_GetTrustLevel( IHttpBaseProtocolFilter *iface, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI filter_get_AllowAutoRedirect( IHttpBaseProtocolFilter *i, boolean *v ) { *v = impl_from_filter( i )->allow_auto_redirect; return S_OK; }
static HRESULT WINAPI filter_put_AllowAutoRedirect( IHttpBaseProtocolFilter *i, boolean v ) { impl_from_filter( i )->allow_auto_redirect = v; return S_OK; }
static HRESULT WINAPI filter_get_AllowUI( IHttpBaseProtocolFilter *i, boolean *v ) { *v = impl_from_filter( i )->allow_ui; return S_OK; }
static HRESULT WINAPI filter_put_AllowUI( IHttpBaseProtocolFilter *i, boolean v ) { impl_from_filter( i )->allow_ui = v; return S_OK; }
static HRESULT WINAPI filter_get_AutomaticDecompression( IHttpBaseProtocolFilter *i, boolean *v ) { *v = impl_from_filter( i )->automatic_decompression; return S_OK; }
static HRESULT WINAPI filter_put_AutomaticDecompression( IHttpBaseProtocolFilter *i, boolean v ) { impl_from_filter( i )->automatic_decompression = v; return S_OK; }
static HRESULT WINAPI filter_get_CacheControl( IHttpBaseProtocolFilter *i, IHttpCacheControl **v )
{ *v = impl_from_filter( i )->cache_control; IHttpCacheControl_AddRef( *v ); return S_OK; }
static HRESULT WINAPI filter_get_CookieManager( IHttpBaseProtocolFilter *i, IHttpCookieManager **v )
{ *v = impl_from_filter( i )->cookie_manager; IHttpCookieManager_AddRef( *v ); return S_OK; }
static HRESULT WINAPI filter_get_ClientCertificate( IHttpBaseProtocolFilter *i, ICertificate **v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    EnterCriticalSection( &impl->cs ); *v = impl->client_cert; if (*v) ICertificate_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI filter_put_ClientCertificate( IHttpBaseProtocolFilter *i, ICertificate *v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    ICertificate *old;
    EnterCriticalSection( &impl->cs ); old = impl->client_cert; impl->client_cert = v; if (v) ICertificate_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) ICertificate_Release( old );
    return S_OK;
}
static HRESULT WINAPI filter_get_IgnorableServerCertificateErrors( IHttpBaseProtocolFilter *i, IVector_ChainValidationResult **v )
{ *v = impl_from_filter( i )->ignorable_errors; IVector_ChainValidationResult_AddRef( *v ); return S_OK; }
static HRESULT WINAPI filter_get_MaxConnectionsPerServer( IHttpBaseProtocolFilter *i, UINT32 *v )
{ *v = impl_from_filter( i )->max_connections_per_server; return S_OK; }
static HRESULT WINAPI filter_put_MaxConnectionsPerServer( IHttpBaseProtocolFilter *i, UINT32 v )
{ if (!v) return E_INVALIDARG; impl_from_filter( i )->max_connections_per_server = v; return S_OK; }
static HRESULT WINAPI filter_get_ProxyCredential( IHttpBaseProtocolFilter *i, IPasswordCredential **v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    EnterCriticalSection( &impl->cs ); *v = impl->proxy_cred; if (*v) IPasswordCredential_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI filter_put_ProxyCredential( IHttpBaseProtocolFilter *i, IPasswordCredential *v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    IPasswordCredential *old;
    EnterCriticalSection( &impl->cs ); old = impl->proxy_cred; impl->proxy_cred = v; if (v) IPasswordCredential_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IPasswordCredential_Release( old );
    return S_OK;
}
static HRESULT WINAPI filter_get_ServerCredential( IHttpBaseProtocolFilter *i, IPasswordCredential **v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    EnterCriticalSection( &impl->cs ); *v = impl->server_cred; if (*v) IPasswordCredential_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI filter_put_ServerCredential( IHttpBaseProtocolFilter *i, IPasswordCredential *v )
{
    struct http_base_filter *impl = impl_from_filter( i );
    IPasswordCredential *old;
    EnterCriticalSection( &impl->cs ); old = impl->server_cred; impl->server_cred = v; if (v) IPasswordCredential_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IPasswordCredential_Release( old );
    return S_OK;
}
static HRESULT WINAPI filter_get_UseProxy( IHttpBaseProtocolFilter *i, boolean *v ) { *v = impl_from_filter( i )->use_proxy; return S_OK; }
static HRESULT WINAPI filter_put_UseProxy( IHttpBaseProtocolFilter *i, boolean v ) { impl_from_filter( i )->use_proxy = v; return S_OK; }

static const IHttpBaseProtocolFilterVtbl filter_vtbl =
{
    filter_QI, filter_AddRef, filter_Release, filter_GetIids, filter_GetRuntimeClassName, filter_GetTrustLevel,
    filter_get_AllowAutoRedirect, filter_put_AllowAutoRedirect,
    filter_get_AllowUI, filter_put_AllowUI,
    filter_get_AutomaticDecompression, filter_put_AutomaticDecompression,
    filter_get_CacheControl, filter_get_CookieManager,
    filter_get_ClientCertificate, filter_put_ClientCertificate,
    filter_get_IgnorableServerCertificateErrors,
    filter_get_MaxConnectionsPerServer, filter_put_MaxConnectionsPerServer,
    filter_get_ProxyCredential, filter_put_ProxyCredential,
    filter_get_ServerCredential, filter_put_ServerCredential,
    filter_get_UseProxy, filter_put_UseProxy,
};

DEFINE_IINSPECTABLE( filter2, IHttpBaseProtocolFilter2, struct http_base_filter, IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter2_get_MaxVersion( IHttpBaseProtocolFilter2 *i, HttpVersion *v ) { *v = impl_from_IHttpBaseProtocolFilter2( i )->max_version; return S_OK; }
static HRESULT WINAPI filter2_put_MaxVersion( IHttpBaseProtocolFilter2 *i, HttpVersion v ) { impl_from_IHttpBaseProtocolFilter2( i )->max_version = v; return S_OK; }
static const IHttpBaseProtocolFilter2Vtbl filter2_vtbl =
{ filter2_QueryInterface, filter2_AddRef, filter2_Release, filter2_GetIids, filter2_GetRuntimeClassName, filter2_GetTrustLevel, filter2_get_MaxVersion, filter2_put_MaxVersion };

DEFINE_IINSPECTABLE( filter3, IHttpBaseProtocolFilter3, struct http_base_filter, IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter3_get_CookieUsageBehavior( IHttpBaseProtocolFilter3 *i, HttpCookieUsageBehavior *v ) { *v = impl_from_IHttpBaseProtocolFilter3( i )->cookie_usage_behavior; return S_OK; }
static HRESULT WINAPI filter3_put_CookieUsageBehavior( IHttpBaseProtocolFilter3 *i, HttpCookieUsageBehavior v ) { impl_from_IHttpBaseProtocolFilter3( i )->cookie_usage_behavior = v; return S_OK; }
static const IHttpBaseProtocolFilter3Vtbl filter3_vtbl =
{ filter3_QueryInterface, filter3_AddRef, filter3_Release, filter3_GetIids, filter3_GetRuntimeClassName, filter3_GetTrustLevel, filter3_get_CookieUsageBehavior, filter3_put_CookieUsageBehavior };

DEFINE_IINSPECTABLE( filter4, IHttpBaseProtocolFilter4, struct http_base_filter, IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter4_add_ServerCustomValidationRequested( IHttpBaseProtocolFilter4 *i,
        ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs *handler,
        EventRegistrationToken *token )
{
    struct http_base_filter *impl = impl_from_IHttpBaseProtocolFilter4( i );
    struct validation_handler_entry *e;
    if (!handler || !token) return E_INVALIDARG;
    if (!(e = calloc( 1, sizeof(*e) ))) return E_OUTOFMEMORY;
    e->handler = handler;
    ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_AddRef( handler );
    EnterCriticalSection( &impl->cs );
    e->token = ++impl->next_token;
    list_add_tail( &impl->validation_handlers, &e->entry );
    LeaveCriticalSection( &impl->cs );
    token->value = e->token;
    return S_OK;
}
static HRESULT WINAPI filter4_remove_ServerCustomValidationRequested( IHttpBaseProtocolFilter4 *i, EventRegistrationToken token )
{
    struct http_base_filter *impl = impl_from_IHttpBaseProtocolFilter4( i );
    struct validation_handler_entry *e, *next;
    ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs *rel = NULL;
    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->validation_handlers, struct validation_handler_entry, entry )
    {
        if (e->token == token.value)
        {
            list_remove( &e->entry );
            rel = e->handler;
            free( e );
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    if (rel) ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_Release( rel );
    return S_OK;
}
static HRESULT WINAPI filter4_ClearAuthenticationCache( IHttpBaseProtocolFilter4 *i )
{
    TRACE( "iface %p.\n", i );
    return S_OK;
}
static const IHttpBaseProtocolFilter4Vtbl filter4_vtbl =
{
    filter4_QueryInterface, filter4_AddRef, filter4_Release,
    filter4_GetIids, filter4_GetRuntimeClassName, filter4_GetTrustLevel,
    filter4_add_ServerCustomValidationRequested, filter4_remove_ServerCustomValidationRequested,
    filter4_ClearAuthenticationCache,
};

DEFINE_IINSPECTABLE( filter5, IHttpBaseProtocolFilter5, struct http_base_filter, IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter5_get_User( IHttpBaseProtocolFilter5 *i, IUser **v )
{
    struct http_base_filter *impl = impl_from_IHttpBaseProtocolFilter5( i );
    EnterCriticalSection( &impl->cs ); *v = impl->user; if (*v) IUser_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IHttpBaseProtocolFilter5Vtbl filter5_vtbl =
{ filter5_QueryInterface, filter5_AddRef, filter5_Release, filter5_GetIids, filter5_GetRuntimeClassName, filter5_GetTrustLevel, filter5_get_User };

/* ======================== Real WinHTTP SendRequestAsync Engine ======================== */

struct winhttp_send_ctx
{
    struct http_base_filter *filter;
    IHttpRequestMessage *request;
    HttpCompletionOption option;
    CRITICAL_SECTION hcs;
    HINTERNET h_session;
    HINTERNET h_connect;
    HINTERNET h_request;
};

static void winhttp_send_cancel( void *raw )
{
    struct winhttp_send_ctx *ctx = raw;
    HINTERNET hreq;
    EnterCriticalSection( &ctx->hcs );
    hreq = ctx->h_request;
    ctx->h_request = NULL;
    LeaveCriticalSection( &ctx->hcs );
    if (hreq) WinHttpCloseHandle( hreq );
}

static void winhttp_send_free_ctx( void *raw )
{
    struct winhttp_send_ctx *ctx = raw;
    if (ctx->h_request) WinHttpCloseHandle( ctx->h_request );
    if (ctx->h_connect) WinHttpCloseHandle( ctx->h_connect );
    if (ctx->h_session) WinHttpCloseHandle( ctx->h_session );
    if (ctx->request) IHttpRequestMessage_Release( ctx->request );
    if (ctx->filter) IHttpBaseProtocolFilter_Release( &ctx->filter->IHttpBaseProtocolFilter_iface );
    DeleteCriticalSection( &ctx->hcs );
    free( ctx );
}

static BOOL invoke_custom_validation( struct http_base_filter *filter, IHttpRequestMessage *request, HINTERNET h_request )
{
    struct validation_handler_entry *e;
    ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs **handlers = NULL;
    UINT32 count = 0, i;
    struct custom_val_args *args;
    BOOL accepted = TRUE;

    EnterCriticalSection( &filter->cs );
    LIST_FOR_EACH_ENTRY( e, &filter->validation_handlers, struct validation_handler_entry, entry ) count++;
    if (count)
    {
        handlers = malloc( count * sizeof(*handlers) );
        if (handlers)
        {
            count = 0;
            LIST_FOR_EACH_ENTRY( e, &filter->validation_handlers, struct validation_handler_entry, entry )
            {
                handlers[count++] = e->handler;
                ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_AddRef( e->handler );
            }
        }
        else count = 0;
    }
    LeaveCriticalSection( &filter->cs );

    if (!count) return TRUE;

    args = calloc( 1, sizeof(*args) );
    if (args)
    {
        PCCERT_CONTEXT cert_ctx = NULL;
        DWORD cert_size = sizeof(cert_ctx);

        args->iface.lpVtbl = &cva_vtbl;
        args->ref = 1;
        args->request = request;
        IHttpRequestMessage_AddRef( request );
        cvr_vec_create( &args->errors_vec );
        args->severity = SocketSslErrorSeverity_None;
        args->deferral_done = CreateEventW( NULL, TRUE, TRUE, NULL );

        if (h_request && WinHttpQueryOption( h_request, WINHTTP_OPTION_SERVER_CERT_CONTEXT, &cert_ctx, &cert_size ) && cert_ctx)
        {
            CERT_CHAIN_PARA para;
            PCCERT_CHAIN_CONTEXT chain_ctx = NULL;

            http_cert_create( cert_ctx, &args->server_cert );
            memset( &para, 0, sizeof(para) );
            para.cbSize = sizeof(para);
            if (CertGetCertificateChain( NULL, cert_ctx, NULL, cert_ctx->hCertStore, &para, 0, NULL, &chain_ctx ) && chain_ctx)
            {
                if (chain_ctx->cChain > 0 && chain_ctx->rgpChain[0]->cElement > 1)
                {
                    PCERT_SIMPLE_CHAIN sc = chain_ctx->rgpChain[0];
                    UINT32 inter_count = sc->cElement - 1, k, built = 0;
                    ICertificate **inter = calloc( inter_count, sizeof(*inter) );
                    if (inter)
                    {
                        for (k = 1; k < sc->cElement; k++)
                        {
                            if (SUCCEEDED(http_cert_create( sc->rgpElement[k]->pCertContext, &inter[built] )))
                                built++;
                        }
                        cert_vec_view_create( inter, built, &args->intermediate_certs );
                        for (k = 0; k < built; k++) ICertificate_Release( inter[k] );
                        free( inter );
                    }
                }
                CertFreeCertificateChain( chain_ctx );
            }
            CertFreeCertificateContext( cert_ctx );
        }
        if (!args->intermediate_certs)
            cert_vec_view_create( NULL, 0, &args->intermediate_certs );

        for (i = 0; i < count; i++)
            ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_Invoke(
                    handlers[i], &filter->IHttpBaseProtocolFilter_iface, &args->iface );

        if (args->deferral_done)
            WaitForSingleObject( args->deferral_done, 30000 );

        accepted = !args->rejected;
        IHttpServerCustomValidationRequestedEventArgs_Release( &args->iface );
    }

    for (i = 0; i < count; i++)
        ITypedEventHandler_HttpBaseProtocolFilter_HttpServerCustomValidationRequestedEventArgs_Release( handlers[i] );
    free( handlers );
    return accepted;
}

static void parse_response_headers_into_msg( const WCHAR *raw_headers, IHttpResponseMessage *resp,
        IHttpContent *content, IHttpCookieManager *cookie_mgr, BOOL use_cookies,
        const WCHAR *host, const WCHAR *path, BOOL auto_decompressed )
{
    IHttpResponseHeaderCollection *resp_hdrs = NULL;
    IHttpContentHeaderCollection *cont_hdrs = NULL;
    const WCHAR *line = raw_headers;
    BOOL first_line = TRUE;

    if (!raw_headers) return;
    IHttpResponseMessage_get_Headers( resp, &resp_hdrs );
    if (content) IHttpContent_get_Headers( content, &cont_hdrs );

    while (*line)
    {
        const WCHAR *eol = wcsstr( line, L"\r\n" );
        size_t llen = eol ? (size_t)(eol - line) : wcslen( line );
        if (first_line)
        {
            first_line = FALSE;
        }
        else if (llen > 0)
        {
            const WCHAR *colon = wmemchr( line, ':', llen );
            if (colon && colon > line)
            {
                size_t klen = (size_t)(colon - line);
                const WCHAR *vstart = colon + 1;
                size_t vlen = llen - klen - 1;
                WCHAR *k = malloc( (klen + 1) * sizeof(WCHAR) );
                WCHAR *v;
                while (vlen > 0 && (*vstart == ' ' || *vstart == '\t')) { vstart++; vlen--; }
                v = malloc( (vlen + 1) * sizeof(WCHAR) );
                if (k && v)
                {
                    HSTRING hk = NULL, hv = NULL;
                    boolean ok = FALSE;
                    memcpy( k, line, klen * sizeof(WCHAR) ); k[klen] = 0;
                    memcpy( v, vstart, vlen * sizeof(WCHAR) ); v[vlen] = 0;

                    if (auto_decompressed && !_wcsicmp( k, L"Content-Encoding" ))
                    {
                        free( k ); free( v );
                        if (!eol) break;
                        line = eol + 2;
                        continue;
                    }

                    if (use_cookies && cookie_mgr && !_wcsicmp( k, L"Set-Cookie" ))
                        http_cookie_manager_ingest_set_cookie( cookie_mgr, host, path, v );

                    http_make_hstring( k, &hk );
                    http_make_hstring( v, &hv );
                    if (http_is_content_header_name( k ))
                    {
                        if (cont_hdrs)
                            IHttpContentHeaderCollection_TryAppendWithoutValidation( cont_hdrs, hk, hv, &ok );
                    }
                    else if (resp_hdrs)
                    {
                        IHttpResponseHeaderCollection_TryAppendWithoutValidation( resp_hdrs, hk, hv, &ok );
                    }
                    WindowsDeleteString( hk );
                    WindowsDeleteString( hv );
                }
                free( k ); free( v );
            }
        }
        if (!eol) break;
        line = eol + 2;
    }

    if (resp_hdrs) IHttpResponseHeaderCollection_Release( resp_hdrs );
    if (cont_hdrs) IHttpContentHeaderCollection_Release( cont_hdrs );
}

static void winhttp_send_work( struct http_async *op, void *raw )
{
    struct winhttp_send_ctx *ctx = raw;
    struct http_base_filter *filter = ctx->filter;
    IUriRuntimeClass *uri = NULL;
    IHttpMethod *method_obj = NULL;
    IHttpContent *req_content = NULL;
    IHttpRequestHeaderCollection *req_hdrs = NULL;
    HSTRING h_scheme = NULL, h_host = NULL, h_path = NULL, h_query = NULL, h_method = NULL;
    INT32 port = 0;
    const WCHAR *scheme, *host, *path, *query, *method_str;
    WCHAR *target = NULL;
    BOOL is_https;
    DWORD access_type;
    HINTERNET h_session = NULL, h_connect = NULL, h_request = NULL;
    BYTE *body = NULL;
    UINT32 body_len = 0;
    WCHAR *raw_req_hdrs = NULL, *raw_content_hdrs = NULL, *cookie_hdr = NULL;
    HttpProgress prog;
    DWORD status_code = 0, dw_size, flags;
    WCHAR status_text[256];
    WCHAR *resp_raw_hdrs = NULL;
    BYTE *resp_body = NULL;
    UINT32 resp_len = 0, resp_cap = 0;
    UINT64 content_length_val = 0;
    BOOL has_content_length = FALSE;
    IHttpResponseMessage *resp_msg = NULL;
    IHttpContent *resp_content = NULL;
    HRESULT hr = S_OK;

    memset( &prog, 0, sizeof(prog) );

    if (FAILED(hr = IHttpRequestMessage_get_RequestUri( ctx->request, &uri )) || !uri)
    {
        http_async_complete_iface( op, E_INVALIDARG, NULL );
        return;
    }

    IHttpRequestMessage_get_Method( ctx->request, &method_obj );
    if (method_obj) IHttpMethod_get_Method( method_obj, &h_method );
    method_str = (h_method && WindowsGetStringLen( h_method )) ? WindowsGetStringRawBuffer( h_method, NULL ) : L"GET";

    IUriRuntimeClass_get_SchemeName( uri, &h_scheme );
    IUriRuntimeClass_get_Host( uri, &h_host );
    IUriRuntimeClass_get_Port( uri, &port );
    IUriRuntimeClass_get_Path( uri, &h_path );
    IUriRuntimeClass_get_Query( uri, &h_query );

    scheme = WindowsGetStringRawBuffer( h_scheme, NULL );
    host = WindowsGetStringRawBuffer( h_host, NULL );
    path = WindowsGetStringRawBuffer( h_path, NULL );
    query = WindowsGetStringRawBuffer( h_query, NULL );

    if (!host || !*host)
    {
        hr = E_INVALIDARG;
        goto cleanup;
    }

    is_https = !_wcsicmp( scheme, L"https" );
    if (port <= 0) port = is_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;

    {
        size_t tlen = (path && *path ? wcslen( path ) : 1) + (query ? wcslen( query ) : 0) + 1;
        target = malloc( tlen * sizeof(WCHAR) );
        if (!target) { hr = E_OUTOFMEMORY; goto cleanup; }
        wcscpy( target, (path && *path) ? path : L"/" );
        if (query && *query) wcscat( target, query );
    }

    if (http_async_is_canceled( op )) { hr = E_ABORT; goto cleanup; }

    prog.Stage = HttpProgressStage_DetectingProxy;
    http_async_report_http_progress( op, &prog );

    access_type = filter->use_proxy ? WINHTTP_ACCESS_TYPE_DEFAULT_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY;
    h_session = WinHttpOpen( L"Windows.Web.Http/1.0", access_type, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!h_session && access_type != WINHTTP_ACCESS_TYPE_NO_PROXY)
        h_session = WinHttpOpen( L"Windows.Web.Http/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!h_session)
    {
        hr = http_map_winhttp_error( GetLastError() );
        goto cleanup;
    }

    EnterCriticalSection( &ctx->hcs );
    ctx->h_session = h_session;
    LeaveCriticalSection( &ctx->hcs );

    {
        DWORD max_conns = filter->max_connections_per_server;
        if (max_conns > 0)
            WinHttpSetOption( h_session, WINHTTP_OPTION_MAX_CONNS_PER_SERVER, &max_conns, sizeof(max_conns) );
    }

    prog.Stage = HttpProgressStage_ConnectingToServer;
    http_async_report_http_progress( op, &prog );

    h_connect = WinHttpConnect( h_session, host, (INTERNET_PORT)port, 0 );
    if (!h_connect)
    {
        hr = http_map_winhttp_error( GetLastError() );
        goto cleanup;
    }
    EnterCriticalSection( &ctx->hcs );
    ctx->h_connect = h_connect;
    LeaveCriticalSection( &ctx->hcs );

    flags = is_https ? WINHTTP_FLAG_SECURE : 0;
    h_request = WinHttpOpenRequest( h_connect, method_str, target, NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, flags );
    if (!h_request)
    {
        hr = http_map_winhttp_error( GetLastError() );
        goto cleanup;
    }
    EnterCriticalSection( &ctx->hcs );
    ctx->h_request = h_request;
    LeaveCriticalSection( &ctx->hcs );

    if (!filter->allow_auto_redirect)
    {
        DWORD opt = WINHTTP_DISABLE_REDIRECTS;
        WinHttpSetOption( h_request, WINHTTP_OPTION_DISABLE_FEATURE, &opt, sizeof(opt) );
    }
    if (filter->automatic_decompression)
    {
        DWORD decomp = WINHTTP_DECOMPRESSION_FLAG_ALL;
        WinHttpSetOption( h_request, WINHTTP_OPTION_DECOMPRESSION, &decomp, sizeof(decomp) );
    }
    if (is_https && filter->ignorable_errors)
    {
        UINT32 err_count = 0, i;
        DWORD sec_flags = 0;
        IVector_ChainValidationResult_get_Size( filter->ignorable_errors, &err_count );
        for (i = 0; i < err_count; i++)
        {
            ChainValidationResult r = ChainValidationResult_Success;
            if (SUCCEEDED(IVector_ChainValidationResult_GetAt( filter->ignorable_errors, i, &r )))
            {
                if (r == ChainValidationResult_Untrusted || r == ChainValidationResult_IncompleteChain)
                    sec_flags |= SECURITY_FLAG_IGNORE_UNKNOWN_CA;
                else if (r == ChainValidationResult_Expired)
                    sec_flags |= SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
                else if (r == ChainValidationResult_InvalidName)
                    sec_flags |= SECURITY_FLAG_IGNORE_CERT_CN_INVALID;
                else if (r == ChainValidationResult_WrongUsage)
                    sec_flags |= SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
            }
        }
        if (sec_flags)
            WinHttpSetOption( h_request, WINHTTP_OPTION_SECURITY_FLAGS, &sec_flags, sizeof(sec_flags) );
    }

    /* Credentials if configured */
    if (filter->server_cred)
    {
        HSTRING hu = NULL, hp = NULL;
        IPasswordCredential_get_UserName( filter->server_cred, &hu );
        IPasswordCredential_get_Password( filter->server_cred, &hp );
        if (hu && WindowsGetStringLen( hu ))
            WinHttpSetCredentials( h_request, WINHTTP_AUTH_TARGET_SERVER, WINHTTP_AUTH_SCHEME_BASIC,
                    WindowsGetStringRawBuffer( hu, NULL ), WindowsGetStringRawBuffer( hp, NULL ), NULL );
        WindowsDeleteString( hu ); WindowsDeleteString( hp );
    }

    /* Add request headers */
    if (SUCCEEDED(IHttpRequestMessage_get_Headers( ctx->request, &req_hdrs )) && req_hdrs)
    {
        if (SUCCEEDED(http_headers_serialize_raw( (IInspectable *)req_hdrs, &raw_req_hdrs )) && raw_req_hdrs && *raw_req_hdrs)
            WinHttpAddRequestHeaders( h_request, raw_req_hdrs, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE );
    }

    /* Add Cookie header from CookieManager */
    if (filter->cookie_usage_behavior == HttpCookieUsageBehavior_Default && filter->cookie_manager)
    {
        cookie_hdr = http_cookie_manager_build_cookie_header( filter->cookie_manager, host, path, is_https );
        if (cookie_hdr && *cookie_hdr)
        {
            size_t clen = wcslen( cookie_hdr ) + 16;
            WCHAR *full = malloc( clen * sizeof(WCHAR) );
            if (full)
            {
                swprintf( full, clen, L"Cookie: %s\r\n", cookie_hdr );
                WinHttpAddRequestHeaders( h_request, full, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD );
                free( full );
            }
        }
    }

    /* Request content + content headers */
    if (SUCCEEDED(IHttpRequestMessage_get_Content( ctx->request, &req_content )) && req_content)
    {
        IHttpContentHeaderCollection *chdrs = NULL;
        if (SUCCEEDED(IHttpContent_get_Headers( req_content, &chdrs )) && chdrs)
        {
            if (SUCCEEDED(http_headers_serialize_raw( (IInspectable *)chdrs, &raw_content_hdrs )) && raw_content_hdrs && *raw_content_hdrs)
                WinHttpAddRequestHeaders( h_request, raw_content_hdrs, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE );
            IHttpContentHeaderCollection_Release( chdrs );
        }
        if (FAILED(hr = http_content_read_all_bytes( req_content, &body, &body_len )))
            goto cleanup;
    }

    if (http_async_is_canceled( op )) { hr = E_ABORT; goto cleanup; }

    prog.Stage = HttpProgressStage_SendingHeaders;
    if (body_len) http_iref_uint64_create( body_len, &prog.TotalBytesToSend );
    http_async_report_http_progress( op, &prog );

    if (!WinHttpSendRequest( h_request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            body ? body : WINHTTP_NO_REQUEST_DATA, body_len, body_len, 0 ))
    {
        hr = http_map_winhttp_error( GetLastError() );
        goto cleanup;
    }

    prog.BytesSent = body_len;
    prog.Stage = HttpProgressStage_WaitingForResponse;
    http_async_report_http_progress( op, &prog );

    if (!WinHttpReceiveResponse( h_request, NULL ))
    {
        hr = http_map_winhttp_error( GetLastError() );
        goto cleanup;
    }

    /* Invoke ServerCustomValidationRequested on HTTPS if handlers are registered */
    if (is_https && !invoke_custom_validation( filter, ctx->request, h_request ))
    {
        hr = E_ABORT;
        goto cleanup;
    }

    prog.Stage = HttpProgressStage_ReceivingHeaders;
    http_async_report_http_progress( op, &prog );

    dw_size = sizeof(status_code);
    if (!WinHttpQueryHeaders( h_request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &dw_size, WINHTTP_NO_HEADER_INDEX ))
        status_code = 200;

    if (FAILED(hr = http_response_message_create( (HttpStatusCode)status_code, &resp_msg )))
        goto cleanup;

    IHttpResponseMessage_put_RequestMessage( resp_msg, ctx->request );
    IHttpResponseMessage_put_Source( resp_msg, HttpResponseMessageSource_Network );

    dw_size = sizeof(status_text);
    if (WinHttpQueryHeaders( h_request, WINHTTP_QUERY_STATUS_TEXT,
            WINHTTP_HEADER_NAME_BY_INDEX, status_text, &dw_size, WINHTTP_NO_HEADER_INDEX ))
    {
        HSTRING hst = NULL;
        http_make_hstring( status_text, &hst );
        IHttpResponseMessage_put_ReasonPhrase( resp_msg, hst );
        WindowsDeleteString( hst );
    }

    /* Query Content-Length if present */
    {
        WCHAR cl_buf[64];
        dw_size = sizeof(cl_buf);
        if (WinHttpQueryHeaders( h_request, WINHTTP_QUERY_CONTENT_LENGTH,
                WINHTTP_HEADER_NAME_BY_INDEX, cl_buf, &dw_size, WINHTTP_NO_HEADER_INDEX ))
        {
            content_length_val = wcstoull( cl_buf, NULL, 10 );
            has_content_length = TRUE;
            http_iref_uint64_create( content_length_val, &prog.TotalBytesToReceive );
        }
    }

    /* Query all raw response headers */
    dw_size = 0;
    WinHttpQueryHeaders( h_request, WINHTTP_QUERY_RAW_HEADERS_CRLF,
            WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &dw_size, WINHTTP_NO_HEADER_INDEX );
    if (dw_size > 0)
    {
        resp_raw_hdrs = calloc( 1, dw_size + sizeof(WCHAR) );
        if (resp_raw_hdrs)
            WinHttpQueryHeaders( h_request, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                    WINHTTP_HEADER_NAME_BY_INDEX, resp_raw_hdrs, &dw_size, WINHTTP_NO_HEADER_INDEX );
    }

    /* Read response body */
    prog.Stage = HttpProgressStage_ReceivingContent;
    http_async_report_http_progress( op, &prog );

    for (;;)
    {
        DWORD avail = 0, read = 0;
        if (http_async_is_canceled( op )) { hr = E_ABORT; goto cleanup; }
        if (!WinHttpQueryDataAvailable( h_request, &avail ))
        {
            DWORD err = GetLastError();
            if (err == ERROR_WINHTTP_OPERATION_CANCELLED) hr = E_ABORT;
            else hr = http_map_winhttp_error( err );
            goto cleanup;
        }
        if (avail == 0) break;

        if (resp_len + avail > resp_cap)
        {
            UINT32 ncap = (resp_len + avail) * 2;
            BYTE *nb = realloc( resp_body, ncap );
            if (!nb) { hr = E_OUTOFMEMORY; goto cleanup; }
            resp_body = nb;
            resp_cap = ncap;
        }

        if (!WinHttpReadData( h_request, resp_body + resp_len, avail, &read ))
        {
            hr = http_map_winhttp_error( GetLastError() );
            goto cleanup;
        }
        if (read == 0) break;
        resp_len += read;
        prog.BytesReceived = resp_len;
        http_async_report_http_progress( op, &prog );
    }

    if (FAILED(hr = http_bytes_content_create( resp_body, resp_len, &resp_content )))
        goto cleanup;

    parse_response_headers_into_msg( resp_raw_hdrs, resp_msg, resp_content,
            filter->cookie_manager, filter->cookie_usage_behavior == HttpCookieUsageBehavior_Default,
            host, path, filter->automatic_decompression );
    if (!has_content_length || resp_len > 0)
    {
        IHttpContentHeaderCollection *ch = NULL;
        if (SUCCEEDED(IHttpContent_get_Headers( resp_content, &ch )) && ch)
        {
            IReference_UINT64 *cl_ref = NULL;
            if (SUCCEEDED(http_iref_uint64_create( resp_len, &cl_ref )))
            {
                IHttpContentHeaderCollection_put_ContentLength( ch, cl_ref );
                IReference_UINT64_Release( cl_ref );
            }
            IHttpContentHeaderCollection_Release( ch );
        }
    }

    IHttpResponseMessage_put_Content( resp_msg, resp_content );

    prog.Stage = HttpProgressStage_None;
    http_async_report_http_progress( op, &prog );

cleanup:
    if (prog.TotalBytesToSend) IReference_UINT64_Release( prog.TotalBytesToSend );
    if (prog.TotalBytesToReceive) IReference_UINT64_Release( prog.TotalBytesToReceive );
    free( resp_body );
    free( resp_raw_hdrs );
    free( body );
    free( raw_req_hdrs );
    free( raw_content_hdrs );
    free( cookie_hdr );
    free( target );
    if (resp_content) IHttpContent_Release( resp_content );
    if (req_content) IHttpContent_Release( req_content );
    if (req_hdrs) IHttpRequestHeaderCollection_Release( req_hdrs );
    if (method_obj) IHttpMethod_Release( method_obj );
    if (uri) IUriRuntimeClass_Release( uri );
    WindowsDeleteString( h_scheme );
    WindowsDeleteString( h_host );
    WindowsDeleteString( h_path );
    WindowsDeleteString( h_query );
    WindowsDeleteString( h_method );

    if (SUCCEEDED(hr))
        http_async_complete_iface( op, S_OK, (IUnknown *)resp_msg );
    else
        http_async_complete_iface( op, hr, NULL );

    if (resp_msg) IHttpResponseMessage_Release( resp_msg );
}

BOOL http_base_protocol_filter_is_ours( IHttpBaseProtocolFilter *iface )
{
    return iface && iface->lpVtbl == &filter_vtbl;
}

HRESULT http_base_protocol_filter_send_with_option( IHttpBaseProtocolFilter *iface,
        IHttpRequestMessage *request, HttpCompletionOption option,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **out )
{
    struct http_base_filter *impl = impl_from_filter( iface );
    struct winhttp_send_ctx *ctx;

    if (!request || !out) return E_INVALIDARG;
    *out = NULL;
    if (impl->closed) return RO_E_CLOSED;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    InitializeCriticalSection( &ctx->hcs );
    ctx->filter = impl;
    IHttpBaseProtocolFilter_AddRef( &impl->IHttpBaseProtocolFilter_iface );
    ctx->request = request;
    IHttpRequestMessage_AddRef( request );
    ctx->option = option;

    return http_async_start( &IID_IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Web.Http.HttpResponseMessage, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, HTTP_ASYNC_PROG_HTTP,
            winhttp_send_work, winhttp_send_cancel, winhttp_send_free_ctx, ctx, (void **)out );
}

DEFINE_IINSPECTABLE( filter_ihttp, IHttpFilter, struct http_base_filter, IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter_ihttp_SendRequestAsync( IHttpFilter *iface, IHttpRequestMessage *request,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{
    struct http_base_filter *impl = impl_from_IHttpFilter( iface );
    return http_base_protocol_filter_send_with_option( &impl->IHttpBaseProtocolFilter_iface,
            request, HttpCompletionOption_ResponseContentRead, op );
}
static const IHttpFilterVtbl filter_ihttp_vtbl =
{ filter_ihttp_QueryInterface, filter_ihttp_AddRef, filter_ihttp_Release, filter_ihttp_GetIids, filter_ihttp_GetRuntimeClassName, filter_ihttp_GetTrustLevel, filter_ihttp_SendRequestAsync };

DEFINE_IINSPECTABLE_( filter_close, IClosable, struct http_base_filter,
        impl_from_filter_close, IClosable_iface, &impl->IHttpBaseProtocolFilter_iface )
static HRESULT WINAPI filter_close_Close( IClosable *iface )
{
    struct http_base_filter *impl = impl_from_filter_close( iface );
    EnterCriticalSection( &impl->cs ); impl->closed = TRUE; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IClosableVtbl filter_close_vtbl =
{ filter_close_QueryInterface, filter_close_AddRef, filter_close_Release, filter_close_GetIids, filter_close_GetRuntimeClassName, filter_close_GetTrustLevel, filter_close_Close };

HRESULT http_base_protocol_filter_create( IHttpBaseProtocolFilter **out )
{
    struct http_base_filter *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpBaseProtocolFilter_iface.lpVtbl = &filter_vtbl;
    impl->IHttpBaseProtocolFilter2_iface.lpVtbl = &filter2_vtbl;
    impl->IHttpBaseProtocolFilter3_iface.lpVtbl = &filter3_vtbl;
    impl->IHttpBaseProtocolFilter4_iface.lpVtbl = &filter4_vtbl;
    impl->IHttpBaseProtocolFilter5_iface.lpVtbl = &filter5_vtbl;
    impl->IHttpFilter_iface.lpVtbl = &filter_ihttp_vtbl;
    impl->IClosable_iface.lpVtbl = &filter_close_vtbl;
    impl->ref = 1;
    http_weak_source_init( &impl->weak_src, (IUnknown *)&impl->IHttpBaseProtocolFilter_iface, &impl->ref );
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->validation_handlers );

    /* Win11 default values */
    impl->allow_auto_redirect = TRUE;
    impl->allow_ui = TRUE;
    impl->automatic_decompression = TRUE;
    impl->max_connections_per_server = 6;
    impl->use_proxy = TRUE;
    impl->max_version = HttpVersion_Http20;
    impl->cookie_usage_behavior = HttpCookieUsageBehavior_Default;

    if (FAILED(hr = http_cache_control_create( &impl->cache_control )) ||
        FAILED(hr = http_cookie_manager_create( &impl->cookie_manager )) ||
        FAILED(hr = cvr_vec_create( &impl->ignorable_errors )))
    {
        IHttpBaseProtocolFilter_Release( &impl->IHttpBaseProtocolFilter_iface );
        return hr;
    }

    *out = &impl->IHttpBaseProtocolFilter_iface;
    return S_OK;
}

/* HttpBaseProtocolFilter ActivationFactory + Statics */
struct filter_af
{
    IActivationFactory IActivationFactory_iface;
    IHttpBaseProtocolFilterStatics IHttpBaseProtocolFilterStatics_iface;
};
static inline struct filter_af *impl_from_filter_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct filter_af, IActivationFactory_iface ); }
static HRESULT WINAPI filter_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct filter_af *impl = impl_from_filter_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBaseProtocolFilterStatics ))
    { *out = &impl->IHttpBaseProtocolFilterStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI filter_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI filter_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI filter_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IHttpBaseProtocolFilterStatics }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI filter_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Filters_HttpBaseProtocolFilter, n ); }
static HRESULT WINAPI filter_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI filter_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    IHttpBaseProtocolFilter *f = NULL;
    HRESULT hr = http_base_protocol_filter_create( &f );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)f;
    return hr;
}
static const IActivationFactoryVtbl filter_af_vtbl =
{ filter_af_QI, filter_af_AddRef, filter_af_Release, filter_af_GetIids, filter_af_GetRuntimeClassName, filter_af_GetTrustLevel, filter_af_ActivateInstance };

DEFINE_IINSPECTABLE( filter_sta, IHttpBaseProtocolFilterStatics, struct filter_af, IActivationFactory_iface )
static HRESULT WINAPI filter_sta_CreateForUser( IHttpBaseProtocolFilterStatics *i, IUser *user, IHttpBaseProtocolFilter **out )
{
    IHttpBaseProtocolFilter *f = NULL;
    HRESULT hr = http_base_protocol_filter_create( &f );
    if (SUCCEEDED(hr) && user)
    {
        struct http_base_filter *impl = impl_from_filter( f );
        impl->user = user;
        IUser_AddRef( user );
    }
    if (SUCCEEDED(hr)) *out = f;
    return hr;
}
static const IHttpBaseProtocolFilterStaticsVtbl filter_sta_vtbl =
{ filter_sta_QueryInterface, filter_sta_AddRef, filter_sta_Release, filter_sta_GetIids, filter_sta_GetRuntimeClassName, filter_sta_GetTrustLevel, filter_sta_CreateForUser };

static struct filter_af filter_af_singleton = { { &filter_af_vtbl }, { &filter_sta_vtbl } };
IActivationFactory *http_base_protocol_filter_factory = &filter_af_singleton.IActivationFactory_iface;
