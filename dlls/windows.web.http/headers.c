/* WinRT Windows.Web.Http.Headers Implementation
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

/* ======================== Utility Helpers ======================== */

static WCHAR *dup_trimmed( const WCHAR *s, size_t len )
{
    WCHAR *out;
    while (len > 0 && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) { s++; len--; }
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n')) len--;
    out = malloc( (len + 1) * sizeof(WCHAR) );
    if (!out) return NULL;
    if (len) memcpy( out, s, len * sizeof(WCHAR) );
    out[len] = 0;
    return out;
}

static HRESULT wbuf_append( WCHAR **buf, size_t *len, size_t *cap, const WCHAR *str )
{
    size_t slen = str ? wcslen( str ) : 0;
    if (!slen) return S_OK;
    if (*len + slen + 1 > *cap)
    {
        size_t ncap = (*len + slen + 1) * 2;
        WCHAR *nb = realloc( *buf, ncap * sizeof(WCHAR) );
        if (!nb) return E_OUTOFMEMORY;
        *buf = nb;
        *cap = ncap;
    }
    memcpy( *buf + *len, str, slen * sizeof(WCHAR) );
    *len += slen;
    (*buf)[*len] = 0;
    return S_OK;
}

static BOOL is_valid_token( const WCHAR *s )
{
    if (!s || !*s) return FALSE;
    while (*s)
    {
        WCHAR c = *s++;
        if (c <= 32 || c >= 127 || wcschr( L"()<>@,;:\\\"/[]?={}", c )) return FALSE;
    }
    return TRUE;
}

BOOL http_is_content_header_name( const WCHAR *name )
{
    static const WCHAR * const content_names[] =
    {
        L"Content-Disposition",
        L"Content-Encoding",
        L"Content-Language",
        L"Content-Length",
        L"Content-Location",
        L"Content-MD5",
        L"Content-Range",
        L"Content-Type",
        L"Expires",
        L"Last-Modified",
    };
    unsigned int i;
    if (!name) return FALSE;
    for (i = 0; i < ARRAY_SIZE(content_names); i++)
        if (!_wcsicmp( name, content_names[i] )) return TRUE;
    return FALSE;
}

/* ======================== Generic Object IVector<T> / IVectorView<T> / IIterable<T> / IIterator<T> ======================== */

typedef HRESULT (*hdr_parse_item_fn)( const WCHAR *input, IInspectable **out );

struct hdr_vec;

typedef struct IGenericObjIter IGenericObjIter;
typedef struct IGenericObjIterVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjIter *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericObjIter * );
    ULONG (WINAPI *Release)( IGenericObjIter * );
    HRESULT (WINAPI *GetIids)( IGenericObjIter *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjIter *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjIter *, TrustLevel * );
    HRESULT (WINAPI *get_Current)( IGenericObjIter *, IInspectable ** );
    HRESULT (WINAPI *get_HasCurrent)( IGenericObjIter *, boolean * );
    HRESULT (WINAPI *MoveNext)( IGenericObjIter *, boolean * );
    HRESULT (WINAPI *GetMany)( IGenericObjIter *, UINT32, IInspectable **, UINT32 * );
} IGenericObjIterVtbl;
struct IGenericObjIter { const IGenericObjIterVtbl *lpVtbl; };

typedef struct IGenericObjIterable IGenericObjIterable;
typedef struct IGenericObjIterableVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjIterable *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericObjIterable * );
    ULONG (WINAPI *Release)( IGenericObjIterable * );
    HRESULT (WINAPI *GetIids)( IGenericObjIterable *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjIterable *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjIterable *, TrustLevel * );
    HRESULT (WINAPI *First)( IGenericObjIterable *, IGenericObjIter ** );
} IGenericObjIterableVtbl;
struct IGenericObjIterable { const IGenericObjIterableVtbl *lpVtbl; };

typedef struct IGenericObjVecView IGenericObjVecView;
typedef struct IGenericObjVecViewVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjVecView *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericObjVecView * );
    ULONG (WINAPI *Release)( IGenericObjVecView * );
    HRESULT (WINAPI *GetIids)( IGenericObjVecView *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjVecView *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjVecView *, TrustLevel * );
    HRESULT (WINAPI *GetAt)( IGenericObjVecView *, UINT32, IInspectable ** );
    HRESULT (WINAPI *get_Size)( IGenericObjVecView *, UINT32 * );
    HRESULT (WINAPI *IndexOf)( IGenericObjVecView *, IInspectable *, UINT32 *, boolean * );
    HRESULT (WINAPI *GetMany)( IGenericObjVecView *, UINT32, UINT32, IInspectable **, UINT32 * );
} IGenericObjVecViewVtbl;
struct IGenericObjVecView { const IGenericObjVecViewVtbl *lpVtbl; };

typedef struct IGenericObjVec IGenericObjVec;
typedef struct IGenericObjVecVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjVec *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericObjVec * );
    ULONG (WINAPI *Release)( IGenericObjVec * );
    HRESULT (WINAPI *GetIids)( IGenericObjVec *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjVec *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjVec *, TrustLevel * );
    HRESULT (WINAPI *GetAt)( IGenericObjVec *, UINT32, IInspectable ** );
    HRESULT (WINAPI *get_Size)( IGenericObjVec *, UINT32 * );
    HRESULT (WINAPI *GetView)( IGenericObjVec *, IGenericObjVecView ** );
    HRESULT (WINAPI *IndexOf)( IGenericObjVec *, IInspectable *, UINT32 *, boolean * );
    HRESULT (WINAPI *SetAt)( IGenericObjVec *, UINT32, IInspectable * );
    HRESULT (WINAPI *InsertAt)( IGenericObjVec *, UINT32, IInspectable * );
    HRESULT (WINAPI *RemoveAt)( IGenericObjVec *, UINT32 );
    HRESULT (WINAPI *Append)( IGenericObjVec *, IInspectable * );
    HRESULT (WINAPI *RemoveAtEnd)( IGenericObjVec * );
    HRESULT (WINAPI *Clear)( IGenericObjVec * );
    HRESULT (WINAPI *GetMany)( IGenericObjVec *, UINT32, UINT32, IInspectable **, UINT32 * );
    HRESULT (WINAPI *ReplaceAll)( IGenericObjVec *, UINT32, IInspectable ** );
} IGenericObjVecVtbl;
struct IGenericObjVec { const IGenericObjVecVtbl *lpVtbl; };

typedef struct IGenericParseCol IGenericParseCol;
typedef struct IGenericParseColVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericParseCol *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericParseCol * );
    ULONG (WINAPI *Release)( IGenericParseCol * );
    HRESULT (WINAPI *GetIids)( IGenericParseCol *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericParseCol *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericParseCol *, TrustLevel * );
    HRESULT (WINAPI *ParseAdd)( IGenericParseCol *, HSTRING );
    HRESULT (WINAPI *TryParseAdd)( IGenericParseCol *, HSTRING, boolean * );
} IGenericParseColVtbl;
struct IGenericParseCol { const IGenericParseColVtbl *lpVtbl; };

struct hdr_vec_iter
{
    IGenericObjIter iter_iface;
    IUnknown *ftm;
    LONG ref;
    IID iter_iid;
    IInspectable **items;
    UINT32 count;
    UINT32 index;
};

struct hdr_vec_view
{
    IGenericObjVecView view_iface;
    IGenericObjIterable iterable_iface;
    IUnknown *ftm;
    LONG ref;
    IID view_iid;
    IID iterable_iid;
    IID iter_iid;
    IInspectable **items;
    UINT32 count;
};

struct hdr_vec
{
    IGenericParseCol col_iface;
    IHttpCacheDirectiveHeaderValueCollection cache_iface;
    IGenericObjVec vec_iface;
    IGenericObjIterable iterable_iface;
    IStringable str_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;

    const WCHAR *class_name;
    const WCHAR *sep;
    IID col_iid;
    IID vec_iid;
    IID view_iid;
    IID iterable_iid;
    IID iter_iid;
    BOOL is_cache_directive;
    hdr_parse_item_fn parse_fn;

    IInspectable **items;
    UINT32 count;
    UINT32 cap;

    /* For HttpCacheDirectiveHeaderValueCollection */
    IReference_TimeSpan *max_age;
    IReference_TimeSpan *max_stale;
    IReference_TimeSpan *min_fresh;
    IReference_TimeSpan *shared_max_age;
};

/* Iterator methods */
static inline struct hdr_vec_iter *impl_from_hv_iter( IGenericObjIter *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_vec_iter, iter_iface );
}
static HRESULT WINAPI hv_iter_QI( IGenericObjIter *iface, REFIID iid, void **out )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->iter_iid ))
    { *out = &impl->iter_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iter_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI hv_iter_AddRef( IGenericObjIter *iface ) { return InterlockedIncrement( &impl_from_hv_iter( iface )->ref ); }
static ULONG WINAPI hv_iter_Release( IGenericObjIter *iface )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) if (impl->items[i]) IInspectable_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hv_iter_GetIids( IGenericObjIter *iface, ULONG *count, IID **iids )
{
    const IID list[] = { impl_from_hv_iter( iface )->iter_iid };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI hv_iter_GetRuntimeClassName( IGenericObjIter *iface, HSTRING *name )
{
    return http_make_hstring( L"Windows.Foundation.Collections.IIterator", name );
}
static HRESULT WINAPI hv_iter_GetTrustLevel( IGenericObjIter *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI hv_iter_get_Current( IGenericObjIter *iface, IInspectable **val )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[impl->index];
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI hv_iter_get_HasCurrent( IGenericObjIter *iface, boolean *val )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    if (!val) return E_POINTER;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI hv_iter_MoveNext( IGenericObjIter *iface, boolean *val )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI hv_iter_GetMany( IGenericObjIter *iface, UINT32 cap, IInspectable **items, UINT32 *actual )
{
    struct hdr_vec_iter *impl = impl_from_hv_iter( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        if (items[n]) IInspectable_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IGenericObjIterVtbl hv_iter_vtbl =
{
    hv_iter_QI, hv_iter_AddRef, hv_iter_Release, hv_iter_GetIids,
    hv_iter_GetRuntimeClassName, hv_iter_GetTrustLevel,
    hv_iter_get_Current, hv_iter_get_HasCurrent, hv_iter_MoveNext, hv_iter_GetMany,
};

static HRESULT hv_iter_create( REFIID iter_iid, IInspectable * const *src, UINT32 count, IGenericObjIter **out )
{
    struct hdr_vec_iter *it;
    UINT32 i;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iter_iface.lpVtbl = &hv_iter_vtbl;
    it->ref = 1;
    it->iter_iid = *iter_iid;
    if (count)
    {
        it->items = malloc( count * sizeof(*it->items) );
        if (!it->items) { free( it ); return E_OUTOFMEMORY; }
        for (i = 0; i < count; i++)
        {
            it->items[i] = src[i];
            if (src[i]) IInspectable_AddRef( src[i] );
        }
        it->count = count;
    }
    *out = &it->iter_iface;
    return S_OK;
}

/* VectorView methods */
static inline struct hdr_vec_view *impl_from_hv_view( IGenericObjVecView *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_vec_view, view_iface );
}
static HRESULT WINAPI hv_view_QI( IGenericObjVecView *iface, REFIID iid, void **out )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->view_iid ))
    { *out = &impl->view_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &impl->iterable_iid ))
    { *out = &impl->iterable_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->view_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI hv_view_AddRef( IGenericObjVecView *iface ) { return InterlockedIncrement( &impl_from_hv_view( iface )->ref ); }
static ULONG WINAPI hv_view_Release( IGenericObjVecView *iface )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) if (impl->items[i]) IInspectable_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hv_view_GetIids( IGenericObjVecView *iface, ULONG *count, IID **iids )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    const IID list[] = { impl->view_iid, impl->iterable_iid };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI hv_view_GetRuntimeClassName( IGenericObjVecView *iface, HSTRING *name )
{
    return http_make_hstring( L"Windows.Foundation.Collections.IVectorView", name );
}
static HRESULT WINAPI hv_view_GetTrustLevel( IGenericObjVecView *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI hv_view_GetAt( IGenericObjVecView *iface, UINT32 idx, IInspectable **val )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    if (!val) return E_POINTER;
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI hv_view_get_Size( IGenericObjVecView *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = impl_from_hv_view( iface )->count;
    return S_OK;
}
static HRESULT WINAPI hv_view_IndexOf( IGenericObjVecView *iface, IInspectable *val, UINT32 *idx, boolean *found )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    UINT32 i;
    if (!idx || !found) return E_POINTER;
    for (i = 0; i < impl->count; i++)
        if (impl->items[i] == val) { *idx = i; *found = TRUE; return S_OK; }
    *idx = 0; *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI hv_view_GetMany( IGenericObjVecView *iface, UINT32 start, UINT32 cap, IInspectable **items, UINT32 *actual )
{
    struct hdr_vec_view *impl = impl_from_hv_view( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IInspectable_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IGenericObjVecViewVtbl hv_view_vtbl =
{
    hv_view_QI, hv_view_AddRef, hv_view_Release, hv_view_GetIids,
    hv_view_GetRuntimeClassName, hv_view_GetTrustLevel,
    hv_view_GetAt, hv_view_get_Size, hv_view_IndexOf, hv_view_GetMany,
};

DEFINE_IINSPECTABLE_( hv_view_iter, IGenericObjIterable, struct hdr_vec_view,
        impl_from_hv_view_iter, iterable_iface, &impl->view_iface )
static HRESULT WINAPI hv_view_iter_First( IGenericObjIterable *iface, IGenericObjIter **first )
{
    struct hdr_vec_view *impl = impl_from_hv_view_iter( iface );
    if (!first) return E_POINTER;
    return hv_iter_create( &impl->iter_iid, impl->items, impl->count, first );
}
static const IGenericObjIterableVtbl hv_view_iterable_vtbl =
{
    hv_view_iter_QueryInterface, hv_view_iter_AddRef, hv_view_iter_Release,
    hv_view_iter_GetIids, hv_view_iter_GetRuntimeClassName, hv_view_iter_GetTrustLevel,
    hv_view_iter_First,
};

/* Vector & Collection methods */
static inline struct hdr_vec *impl_from_hv_col( IGenericParseCol *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_vec, col_iface );
}

static HRESULT WINAPI hv_col_QI( IGenericParseCol *iface, REFIID iid, void **out )
{
    struct hdr_vec *impl = impl_from_hv_col( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = impl->is_cache_directive ? (void *)&impl->cache_iface : (void *)&impl->col_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (impl->is_cache_directive && IsEqualGUID( iid, &IID_IHttpCacheDirectiveHeaderValueCollection ))
    {
        *out = &impl->cache_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (!impl->is_cache_directive && !IsEqualGUID( &impl->col_iid, &GUID_NULL ) && IsEqualGUID( iid, &impl->col_iid ))
    {
        *out = &impl->col_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &impl->vec_iid ))
    {
        *out = &impl->vec_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &impl->iterable_iid ))
    {
        *out = &impl->iterable_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->str_iface;
        IStringable_AddRef( &impl->str_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->col_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hv_col_AddRef( IGenericParseCol *iface )
{
    return InterlockedIncrement( &impl_from_hv_col( iface )->ref );
}

static ULONG WINAPI hv_col_Release( IGenericParseCol *iface )
{
    struct hdr_vec *impl = impl_from_hv_col( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IInspectable_Release( impl->items[i] );
        free( impl->items );
        if (impl->max_age) IReference_TimeSpan_Release( impl->max_age );
        if (impl->max_stale) IReference_TimeSpan_Release( impl->max_stale );
        if (impl->min_fresh) IReference_TimeSpan_Release( impl->min_fresh );
        if (impl->shared_max_age) IReference_TimeSpan_Release( impl->shared_max_age );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI hv_col_GetIids( IGenericParseCol *iface, ULONG *count, IID **iids )
{
    struct hdr_vec *impl = impl_from_hv_col( iface );
    const IID list[] = { impl->col_iid, impl->vec_iid, impl->iterable_iid, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI hv_col_GetRuntimeClassName( IGenericParseCol *iface, HSTRING *name )
{
    return http_make_hstring( impl_from_hv_col( iface )->class_name, name );
}

static HRESULT WINAPI hv_col_GetTrustLevel( IGenericParseCol *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT hv_append_item( struct hdr_vec *impl, IInspectable *item )
{
    EnterCriticalSection( &impl->cs );
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        IInspectable **ni = realloc( impl->items, ncap * sizeof(*ni) );
        if (!ni) { LeaveCriticalSection( &impl->cs ); return E_OUTOFMEMORY; }
        impl->items = ni;
        impl->cap = ncap;
    }
    impl->items[impl->count++] = item;
    if (item) IInspectable_AddRef( item );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT hv_parse_add_impl( struct hdr_vec *impl, HSTRING input )
{
    const WCHAR *raw = WindowsGetStringRawBuffer( input, NULL );
    IInspectable *item = NULL;
    HRESULT hr;

    if (!raw || !*raw) return E_INVALIDARG;
    if (!impl->parse_fn) return E_NOTIMPL;
    if (FAILED(hr = impl->parse_fn( raw, &item ))) return hr;
    hr = hv_append_item( impl, item );
    if (item) IInspectable_Release( item );
    return hr;
}

static HRESULT WINAPI hv_col_ParseAdd( IGenericParseCol *iface, HSTRING input )
{
    return hv_parse_add_impl( impl_from_hv_col( iface ), input );
}

static HRESULT WINAPI hv_col_TryParseAdd( IGenericParseCol *iface, HSTRING input, boolean *ok )
{
    if (!ok) return E_POINTER;
    *ok = SUCCEEDED(hv_parse_add_impl( impl_from_hv_col( iface ), input ));
    return S_OK;
}

static const IGenericParseColVtbl hv_col_vtbl =
{
    hv_col_QI, hv_col_AddRef, hv_col_Release, hv_col_GetIids,
    hv_col_GetRuntimeClassName, hv_col_GetTrustLevel,
    hv_col_ParseAdd, hv_col_TryParseAdd,
};

/* IHttpCacheDirectiveHeaderValueCollection methods */
DEFINE_IINSPECTABLE_( hv_cache, IHttpCacheDirectiveHeaderValueCollection, struct hdr_vec,
        impl_from_hv_cache, cache_iface, &impl->col_iface )

static HRESULT WINAPI hv_cache_get_MaxAge( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan **val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->max_age;
    if (*val) IReference_TimeSpan_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_cache_put_MaxAge( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan *val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    IReference_TimeSpan *old;
    EnterCriticalSection( &impl->cs );
    old = impl->max_age;
    impl->max_age = val;
    if (val) IReference_TimeSpan_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_TimeSpan_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_cache_get_MaxStale( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan **val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->max_stale;
    if (*val) IReference_TimeSpan_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_cache_put_MaxStale( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan *val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    IReference_TimeSpan *old;
    EnterCriticalSection( &impl->cs );
    old = impl->max_stale;
    impl->max_stale = val;
    if (val) IReference_TimeSpan_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_TimeSpan_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_cache_get_MinFresh( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan **val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->min_fresh;
    if (*val) IReference_TimeSpan_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_cache_put_MinFresh( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan *val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    IReference_TimeSpan *old;
    EnterCriticalSection( &impl->cs );
    old = impl->min_fresh;
    impl->min_fresh = val;
    if (val) IReference_TimeSpan_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_TimeSpan_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_cache_get_SharedMaxAge( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan **val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->shared_max_age;
    if (*val) IReference_TimeSpan_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_cache_put_SharedMaxAge( IHttpCacheDirectiveHeaderValueCollection *iface, IReference_TimeSpan *val )
{
    struct hdr_vec *impl = impl_from_hv_cache( iface );
    IReference_TimeSpan *old;
    EnterCriticalSection( &impl->cs );
    old = impl->shared_max_age;
    impl->shared_max_age = val;
    if (val) IReference_TimeSpan_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_TimeSpan_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_cache_ParseAdd( IHttpCacheDirectiveHeaderValueCollection *iface, HSTRING input )
{
    return hv_parse_add_impl( impl_from_hv_cache( iface ), input );
}
static HRESULT WINAPI hv_cache_TryParseAdd( IHttpCacheDirectiveHeaderValueCollection *iface, HSTRING input, boolean *ok )
{
    if (!ok) return E_POINTER;
    *ok = SUCCEEDED(hv_parse_add_impl( impl_from_hv_cache( iface ), input ));
    return S_OK;
}
static const IHttpCacheDirectiveHeaderValueCollectionVtbl hv_cache_vtbl =
{
    hv_cache_QueryInterface, hv_cache_AddRef, hv_cache_Release,
    hv_cache_GetIids, hv_cache_GetRuntimeClassName, hv_cache_GetTrustLevel,
    hv_cache_get_MaxAge, hv_cache_put_MaxAge,
    hv_cache_get_MaxStale, hv_cache_put_MaxStale,
    hv_cache_get_MinFresh, hv_cache_put_MinFresh,
    hv_cache_get_SharedMaxAge, hv_cache_put_SharedMaxAge,
    hv_cache_ParseAdd, hv_cache_TryParseAdd,
};

/* IVector methods on hdr_vec */
DEFINE_IINSPECTABLE_( hv_vec, IGenericObjVec, struct hdr_vec, impl_from_hv_vec, vec_iface, &impl->col_iface )

static HRESULT WINAPI hv_vec_GetAt( IGenericObjVec *iface, UINT32 idx, IInspectable **val )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    if (*val) IInspectable_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_vec_get_Size( IGenericObjVec *iface, UINT32 *size )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    if (!size) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *size = impl->count;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_vec_GetView( IGenericObjVec *iface, IGenericObjVecView **view )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    struct hdr_vec_view *v;
    UINT32 i;
    if (!view) return E_POINTER;
    if (!(v = calloc( 1, sizeof(*v) ))) return E_OUTOFMEMORY;
    v->view_iface.lpVtbl = &hv_view_vtbl;
    v->iterable_iface.lpVtbl = &hv_view_iterable_vtbl;
    v->ref = 1;
    v->view_iid = impl->view_iid;
    v->iterable_iid = impl->iterable_iid;
    v->iter_iid = impl->iter_iid;
    EnterCriticalSection( &impl->cs );
    if (impl->count)
    {
        v->items = malloc( impl->count * sizeof(*v->items) );
        if (v->items)
        {
            for (i = 0; i < impl->count; i++)
            {
                v->items[i] = impl->items[i];
                if (v->items[i]) IInspectable_AddRef( v->items[i] );
            }
            v->count = impl->count;
        }
    }
    LeaveCriticalSection( &impl->cs );
    *view = &v->view_iface;
    return S_OK;
}
static HRESULT WINAPI hv_vec_IndexOf( IGenericObjVec *iface, IInspectable *val, UINT32 *idx, boolean *found )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    UINT32 i;
    if (!idx || !found) return E_POINTER;
    *idx = 0; *found = FALSE;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
        if (impl->items[i] == val) { *idx = i; *found = TRUE; break; }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_vec_SetAt( IGenericObjVec *iface, UINT32 idx, IInspectable *val )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    IInspectable *old;
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    old = impl->items[idx];
    impl->items[idx] = val;
    if (val) IInspectable_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IInspectable_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_vec_InsertAt( IGenericObjVec *iface, UINT32 idx, IInspectable *val )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    EnterCriticalSection( &impl->cs );
    if (idx > impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        IInspectable **ni = realloc( impl->items, ncap * sizeof(*ni) );
        if (!ni) { LeaveCriticalSection( &impl->cs ); return E_OUTOFMEMORY; }
        impl->items = ni; impl->cap = ncap;
    }
    if (idx < impl->count)
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    if (val) IInspectable_AddRef( val );
    impl->count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hv_vec_RemoveAt( IGenericObjVec *iface, UINT32 idx )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    IInspectable *old;
    EnterCriticalSection( &impl->cs );
    if (idx >= impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    old = impl->items[idx];
    if (idx + 1 < impl->count)
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    LeaveCriticalSection( &impl->cs );
    if (old) IInspectable_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_vec_Append( IGenericObjVec *iface, IInspectable *val )
{
    return hv_append_item( impl_from_hv_vec( iface ), val );
}
static HRESULT WINAPI hv_vec_RemoveAtEnd( IGenericObjVec *iface )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    IInspectable *old;
    EnterCriticalSection( &impl->cs );
    if (!impl->count) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    old = impl->items[--impl->count];
    LeaveCriticalSection( &impl->cs );
    if (old) IInspectable_Release( old );
    return S_OK;
}
static HRESULT WINAPI hv_vec_Clear( IGenericObjVec *iface )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    IInspectable **old;
    UINT32 n, i;
    EnterCriticalSection( &impl->cs );
    old = impl->items; n = impl->count;
    impl->items = NULL; impl->count = 0; impl->cap = 0;
    LeaveCriticalSection( &impl->cs );
    for (i = 0; i < n; i++) if (old[i]) IInspectable_Release( old[i] );
    free( old );
    return S_OK;
}
static HRESULT WINAPI hv_vec_GetMany( IGenericObjVec *iface, UINT32 start, UINT32 cap, IInspectable **items, UINT32 *actual )
{
    struct hdr_vec *impl = impl_from_hv_vec( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IInspectable_AddRef( items[n] );
        n++;
    }
    LeaveCriticalSection( &impl->cs );
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI hv_vec_ReplaceAll( IGenericObjVec *iface, UINT32 count, IInspectable **items )
{
    UINT32 i;
    hv_vec_Clear( iface );
    for (i = 0; i < count; i++)
        hv_vec_Append( iface, items[i] );
    return S_OK;
}
static const IGenericObjVecVtbl hv_vec_vtbl =
{
    hv_vec_QueryInterface, hv_vec_AddRef, hv_vec_Release,
    hv_vec_GetIids, hv_vec_GetRuntimeClassName, hv_vec_GetTrustLevel,
    hv_vec_GetAt, hv_vec_get_Size, hv_vec_GetView, hv_vec_IndexOf,
    hv_vec_SetAt, hv_vec_InsertAt, hv_vec_RemoveAt, hv_vec_Append,
    hv_vec_RemoveAtEnd, hv_vec_Clear, hv_vec_GetMany, hv_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_( hv_iterable, IGenericObjIterable, struct hdr_vec,
        impl_from_hv_iterable, iterable_iface, &impl->col_iface )
static HRESULT WINAPI hv_iterable_First( IGenericObjIterable *iface, IGenericObjIter **first )
{
    struct hdr_vec *impl = impl_from_hv_iterable( iface );
    HRESULT hr;
    if (!first) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = hv_iter_create( &impl->iter_iid, impl->items, impl->count, first );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static const IGenericObjIterableVtbl hv_iterable_vtbl =
{
    hv_iterable_QueryInterface, hv_iterable_AddRef, hv_iterable_Release,
    hv_iterable_GetIids, hv_iterable_GetRuntimeClassName, hv_iterable_GetTrustLevel,
    hv_iterable_First,
};

DEFINE_IINSPECTABLE_( hv_str, IStringable, struct hdr_vec, impl_from_hv_str, str_iface, &impl->col_iface )
static HRESULT WINAPI hv_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_vec *impl = impl_from_hv_str( iface );
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count && SUCCEEDED(hr); i++)
    {
        IStringable *s = NULL;
        if (impl->items[i] && SUCCEEDED(IInspectable_QueryInterface( impl->items[i], &IID_IStringable, (void **)&s )))
        {
            HSTRING hs = NULL;
            if (SUCCEEDED(IStringable_ToString( s, &hs )) && hs)
            {
                if (len > 0) hr = wbuf_append( &buf, &len, &cap, impl->sep );
                if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( hs, NULL ) );
                WindowsDeleteString( hs );
            }
            IStringable_Release( s );
        }
    }
    if (impl->is_cache_directive)
    {
        struct { const WCHAR *name; IReference_TimeSpan *ts; } dirs[] =
        {
            { L"max-age", impl->max_age },
            { L"max-stale", impl->max_stale },
            { L"min-fresh", impl->min_fresh },
            { L"s-maxage", impl->shared_max_age },
        };
        unsigned int d;
        for (d = 0; d < ARRAY_SIZE(dirs) && SUCCEEDED(hr); d++)
        {
            if (dirs[d].ts)
            {
                TimeSpan ts = { 0 };
                WCHAR tmp[64];
                IReference_TimeSpan_get_Value( dirs[d].ts, &ts );
                swprintf( tmp, ARRAY_SIZE(tmp), L"%s=%lld", dirs[d].name, (long long)(ts.Duration / 10000000LL) );
                if (len > 0) hr = wbuf_append( &buf, &len, &cap, impl->sep );
                if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, tmp );
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl hv_str_vtbl =
{
    hv_str_QueryInterface, hv_str_AddRef, hv_str_Release,
    hv_str_GetIids, hv_str_GetRuntimeClassName, hv_str_GetTrustLevel,
    hv_str_ToString,
};

static HRESULT hdr_vec_create( const WCHAR *class_name, const WCHAR *sep, REFIID col_iid,
        REFIID vec_iid, REFIID view_iid, REFIID iterable_iid, REFIID iter_iid,
        BOOL is_cache, hdr_parse_item_fn parse_fn, void **out )
{
    struct hdr_vec *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->col_iface.lpVtbl = &hv_col_vtbl;
    impl->cache_iface.lpVtbl = &hv_cache_vtbl;
    impl->vec_iface.lpVtbl = &hv_vec_vtbl;
    impl->iterable_iface.lpVtbl = &hv_iterable_vtbl;
    impl->str_iface.lpVtbl = &hv_str_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    impl->class_name = class_name;
    impl->sep = sep ? sep : L", ";
    impl->col_iid = *col_iid;
    impl->vec_iid = *vec_iid;
    impl->view_iid = *view_iid;
    impl->iterable_iid = *iterable_iid;
    impl->iter_iid = *iter_iid;
    impl->is_cache_directive = is_cache;
    impl->parse_fn = parse_fn;

    if (is_cache) *out = &impl->cache_iface;
    else if (!IsEqualGUID( col_iid, &GUID_NULL )) *out = &impl->col_iface;
    else *out = &impl->vec_iface;
    return S_OK;
}

static HRESULT create_name_value_vec( IVector_HttpNameValueHeaderValue **out )
{
    return hdr_vec_create( L"Windows.Foundation.Collections.IVector`1<Windows.Web.Http.Headers.HttpNameValueHeaderValue>",
            L"; ", &GUID_NULL,
            &IID_IVector_HttpNameValueHeaderValue, &IID_IVectorView_HttpNameValueHeaderValue,
            &IID_IIterable_HttpNameValueHeaderValue, &IID_IIterator_HttpNameValueHeaderValue,
            FALSE, NULL, (void **)out );
}

/* ======================== HttpNameValueHeaderValue ======================== */

struct hdr_name_value
{
    IHttpNameValueHeaderValue IHttpNameValueHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING name;
    HSTRING value;
};

static inline struct hdr_name_value *impl_from_nv( IHttpNameValueHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_name_value, IHttpNameValueHeaderValue_iface );
}
static HRESULT WINAPI nv_QI( IHttpNameValueHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_name_value *impl = impl_from_nv( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpNameValueHeaderValue ))
    { *out = &impl->IHttpNameValueHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpNameValueHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI nv_AddRef( IHttpNameValueHeaderValue *iface ) { return InterlockedIncrement( &impl_from_nv( iface )->ref ); }
static ULONG WINAPI nv_Release( IHttpNameValueHeaderValue *iface )
{
    struct hdr_name_value *impl = impl_from_nv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        WindowsDeleteString( impl->value );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI nv_GetIids( IHttpNameValueHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpNameValueHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI nv_GetRuntimeClassName( IHttpNameValueHeaderValue *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpNameValueHeaderValue, name );
}
static HRESULT WINAPI nv_GetTrustLevel( IHttpNameValueHeaderValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI nv_get_Name( IHttpNameValueHeaderValue *iface, HSTRING *val )
{
    return WindowsDuplicateString( impl_from_nv( iface )->name, val );
}
static HRESULT WINAPI nv_get_Value( IHttpNameValueHeaderValue *iface, HSTRING *val )
{
    struct hdr_name_value *impl = impl_from_nv( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->value, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI nv_put_Value( IHttpNameValueHeaderValue *iface, HSTRING val )
{
    struct hdr_name_value *impl = impl_from_nv( iface );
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
static const IHttpNameValueHeaderValueVtbl nv_vtbl =
{
    nv_QI, nv_AddRef, nv_Release, nv_GetIids, nv_GetRuntimeClassName, nv_GetTrustLevel,
    nv_get_Name, nv_get_Value, nv_put_Value,
};

DEFINE_IINSPECTABLE( nv_str, IStringable, struct hdr_name_value, IHttpNameValueHeaderValue_iface )
static HRESULT WINAPI nv_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_name_value *impl = impl_from_IStringable( iface );
    const WCHAR *n, *v;
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    HRESULT hr;
    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    n = WindowsGetStringRawBuffer( impl->name, NULL );
    v = WindowsGetStringRawBuffer( impl->value, NULL );
    hr = wbuf_append( &buf, &len, &cap, n );
    if (SUCCEEDED(hr) && v && *v)
    {
        hr = wbuf_append( &buf, &len, &cap, L"=" );
        if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, v );
    }
    LeaveCriticalSection( &impl->cs );
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl nv_str_vtbl =
{
    nv_str_QueryInterface, nv_str_AddRef, nv_str_Release,
    nv_str_GetIids, nv_str_GetRuntimeClassName, nv_str_GetTrustLevel,
    nv_str_ToString,
};

static HRESULT hdr_name_value_create( const WCHAR *name, const WCHAR *val, IHttpNameValueHeaderValue **out )
{
    struct hdr_name_value *impl;
    if (!out) return E_POINTER;
    if (!is_valid_token( name )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpNameValueHeaderValue_iface.lpVtbl = &nv_vtbl;
    impl->IStringable_iface.lpVtbl = &nv_str_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    http_make_hstring( name, &impl->name );
    if (val && *val) http_make_hstring( val, &impl->value );
    *out = &impl->IHttpNameValueHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_name_value_parse_str( const WCHAR *raw, IInspectable **out )
{
    const WCHAR *eq;
    WCHAR *n, *v = NULL;
    IHttpNameValueHeaderValue *nv = NULL;
    HRESULT hr;

    if (!raw || !*raw) return E_INVALIDARG;
    eq = wcschr( raw, '=' );
    if (eq)
    {
        n = dup_trimmed( raw, (size_t)(eq - raw) );
        v = dup_trimmed( eq + 1, wcslen( eq + 1 ) );
    }
    else
        n = dup_trimmed( raw, wcslen( raw ) );

    hr = hdr_name_value_create( n, v, &nv );
    free( n ); free( v );
    if (SUCCEEDED(hr)) *out = (IInspectable *)nv;
    return hr;
}

/* ======================== HttpCredentialsHeaderValue ======================== */

struct hdr_credentials
{
    IHttpCredentialsHeaderValue IHttpCredentialsHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING scheme;
    HSTRING token;
    IVector_HttpNameValueHeaderValue *params;
};

static inline struct hdr_credentials *impl_from_cred( IHttpCredentialsHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_credentials, IHttpCredentialsHeaderValue_iface );
}
static HRESULT WINAPI cred_QI( IHttpCredentialsHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_credentials *impl = impl_from_cred( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpCredentialsHeaderValue ))
    { *out = &impl->IHttpCredentialsHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpCredentialsHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cred_AddRef( IHttpCredentialsHeaderValue *iface ) { return InterlockedIncrement( &impl_from_cred( iface )->ref ); }
static ULONG WINAPI cred_Release( IHttpCredentialsHeaderValue *iface )
{
    struct hdr_credentials *impl = impl_from_cred( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->scheme );
        WindowsDeleteString( impl->token );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cred_GetIids( IHttpCredentialsHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpCredentialsHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI cred_GetRuntimeClassName( IHttpCredentialsHeaderValue *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpCredentialsHeaderValue, name );
}
static HRESULT WINAPI cred_GetTrustLevel( IHttpCredentialsHeaderValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI cred_get_Parameters( IHttpCredentialsHeaderValue *iface, IVector_HttpNameValueHeaderValue **val )
{
    struct hdr_credentials *impl = impl_from_cred( iface );
    if (!val) return E_POINTER;
    *val = impl->params;
    IVector_HttpNameValueHeaderValue_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI cred_get_Scheme( IHttpCredentialsHeaderValue *iface, HSTRING *val )
{
    return WindowsDuplicateString( impl_from_cred( iface )->scheme, val );
}
static HRESULT WINAPI cred_get_Token( IHttpCredentialsHeaderValue *iface, HSTRING *val )
{
    return WindowsDuplicateString( impl_from_cred( iface )->token, val );
}
static const IHttpCredentialsHeaderValueVtbl cred_vtbl =
{
    cred_QI, cred_AddRef, cred_Release, cred_GetIids, cred_GetRuntimeClassName, cred_GetTrustLevel,
    cred_get_Parameters, cred_get_Scheme, cred_get_Token,
};

DEFINE_IINSPECTABLE_( cred_str, IStringable, struct hdr_credentials, impl_from_cred_str, IStringable_iface, &impl->IHttpCredentialsHeaderValue_iface )
static HRESULT WINAPI cred_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_credentials *impl = impl_from_cred_str( iface );
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    const WCHAR *s = WindowsGetStringRawBuffer( impl->scheme, NULL );
    const WCHAR *t = WindowsGetStringRawBuffer( impl->token, NULL );
    HRESULT hr = wbuf_append( &buf, &len, &cap, s );
    if (SUCCEEDED(hr) && t && *t)
    {
        hr = wbuf_append( &buf, &len, &cap, L" " );
        if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, t );
    }
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl cred_str_vtbl =
{
    cred_str_QueryInterface, cred_str_AddRef, cred_str_Release,
    cred_str_GetIids, cred_str_GetRuntimeClassName, cred_str_GetTrustLevel,
    cred_str_ToString,
};

static HRESULT hdr_credentials_create( const WCHAR *scheme, const WCHAR *token, IHttpCredentialsHeaderValue **out )
{
    struct hdr_credentials *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!is_valid_token( scheme )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpCredentialsHeaderValue_iface.lpVtbl = &cred_vtbl;
    impl->IStringable_iface.lpVtbl = &cred_str_vtbl;
    impl->ref = 1;
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { free( impl ); return hr; }
    http_make_hstring( scheme, &impl->scheme );
    if (token && *token) http_make_hstring( token, &impl->token );
    *out = &impl->IHttpCredentialsHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_credentials_parse_str( const WCHAR *raw, IHttpCredentialsHeaderValue **out )
{
    const WCHAR *sp;
    WCHAR *s, *t = NULL;
    HRESULT hr;
    if (!raw || !*raw) return E_INVALIDARG;
    while (*raw == ' ' || *raw == '\t') raw++;
    sp = wcschr( raw, ' ' );
    if (sp)
    {
        s = dup_trimmed( raw, (size_t)(sp - raw) );
        t = dup_trimmed( sp + 1, wcslen( sp + 1 ) );
    }
    else
        s = dup_trimmed( raw, wcslen( raw ) );
    hr = hdr_credentials_create( s, t, out );
    free( s ); free( t );
    return hr;
}

/* ======================== HttpMediaTypeHeaderValue & HttpMediaTypeWithQualityHeaderValue ======================== */

struct hdr_media_type
{
    IHttpMediaTypeHeaderValue IHttpMediaTypeHeaderValue_iface;
    IHttpMediaTypeWithQualityHeaderValue IHttpMediaTypeWithQualityHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL with_quality;
    HSTRING media_type;
    HSTRING charset;
    IReference_DOUBLE *quality;
    IVector_HttpNameValueHeaderValue *params;
};

static inline struct hdr_media_type *impl_from_mt( IHttpMediaTypeHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_media_type, IHttpMediaTypeHeaderValue_iface );
}
static HRESULT WINAPI mt_QI( IHttpMediaTypeHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = impl->with_quality ? (void *)&impl->IHttpMediaTypeWithQualityHeaderValue_iface : (void *)&impl->IHttpMediaTypeHeaderValue_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (!impl->with_quality && IsEqualGUID( iid, &IID_IHttpMediaTypeHeaderValue ))
    { *out = &impl->IHttpMediaTypeHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (impl->with_quality && IsEqualGUID( iid, &IID_IHttpMediaTypeWithQualityHeaderValue ))
    { *out = &impl->IHttpMediaTypeWithQualityHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpMediaTypeHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mt_AddRef( IHttpMediaTypeHeaderValue *iface ) { return InterlockedIncrement( &impl_from_mt( iface )->ref ); }
static ULONG WINAPI mt_Release( IHttpMediaTypeHeaderValue *iface )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->media_type );
        WindowsDeleteString( impl->charset );
        if (impl->quality) IReference_DOUBLE_Release( impl->quality );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI mt_GetIids( IHttpMediaTypeHeaderValue *iface, ULONG *count, IID **iids )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    const IID list[] = { impl->with_quality ? IID_IHttpMediaTypeWithQualityHeaderValue : IID_IHttpMediaTypeHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI mt_GetRuntimeClassName( IHttpMediaTypeHeaderValue *iface, HSTRING *name )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    return http_make_hstring( impl->with_quality ?
            RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeWithQualityHeaderValue :
            RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeHeaderValue, name );
}
static HRESULT WINAPI mt_GetTrustLevel( IHttpMediaTypeHeaderValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mt_get_CharSet( IHttpMediaTypeHeaderValue *iface, HSTRING *val )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->charset, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI mt_put_CharSet( IHttpMediaTypeHeaderValue *iface, HSTRING val )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    HSTRING dup = NULL, old;
    HRESULT hr;
    if (val && FAILED(hr = WindowsDuplicateString( val, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    old = impl->charset;
    impl->charset = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI mt_get_MediaType( IHttpMediaTypeHeaderValue *iface, HSTRING *val )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->media_type, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI mt_put_MediaType( IHttpMediaTypeHeaderValue *iface, HSTRING val )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    HSTRING dup = NULL, old;
    HRESULT hr;
    if (!val || !WindowsGetStringLen( val )) return E_INVALIDARG;
    if (FAILED(hr = WindowsDuplicateString( val, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    old = impl->media_type;
    impl->media_type = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI mt_get_Parameters( IHttpMediaTypeHeaderValue *iface, IVector_HttpNameValueHeaderValue **val )
{
    struct hdr_media_type *impl = impl_from_mt( iface );
    if (!val) return E_POINTER;
    *val = impl->params;
    IVector_HttpNameValueHeaderValue_AddRef( *val );
    return S_OK;
}
static const IHttpMediaTypeHeaderValueVtbl mt_vtbl =
{
    mt_QI, mt_AddRef, mt_Release, mt_GetIids, mt_GetRuntimeClassName, mt_GetTrustLevel,
    mt_get_CharSet, mt_put_CharSet, mt_get_MediaType, mt_put_MediaType, mt_get_Parameters,
};

DEFINE_IINSPECTABLE( mtq, IHttpMediaTypeWithQualityHeaderValue, struct hdr_media_type, IHttpMediaTypeHeaderValue_iface )
static HRESULT WINAPI mtq_get_CharSet( IHttpMediaTypeWithQualityHeaderValue *iface, HSTRING *val )
{ return mt_get_CharSet( &impl_from_IHttpMediaTypeWithQualityHeaderValue( iface )->IHttpMediaTypeHeaderValue_iface, val ); }
static HRESULT WINAPI mtq_put_CharSet( IHttpMediaTypeWithQualityHeaderValue *iface, HSTRING val )
{ return mt_put_CharSet( &impl_from_IHttpMediaTypeWithQualityHeaderValue( iface )->IHttpMediaTypeHeaderValue_iface, val ); }
static HRESULT WINAPI mtq_get_MediaType( IHttpMediaTypeWithQualityHeaderValue *iface, HSTRING *val )
{ return mt_get_MediaType( &impl_from_IHttpMediaTypeWithQualityHeaderValue( iface )->IHttpMediaTypeHeaderValue_iface, val ); }
static HRESULT WINAPI mtq_put_MediaType( IHttpMediaTypeWithQualityHeaderValue *iface, HSTRING val )
{ return mt_put_MediaType( &impl_from_IHttpMediaTypeWithQualityHeaderValue( iface )->IHttpMediaTypeHeaderValue_iface, val ); }
static HRESULT WINAPI mtq_get_Parameters( IHttpMediaTypeWithQualityHeaderValue *iface, IVector_HttpNameValueHeaderValue **val )
{ return mt_get_Parameters( &impl_from_IHttpMediaTypeWithQualityHeaderValue( iface )->IHttpMediaTypeHeaderValue_iface, val ); }
static HRESULT WINAPI mtq_get_Quality( IHttpMediaTypeWithQualityHeaderValue *iface, IReference_DOUBLE **val )
{
    struct hdr_media_type *impl = impl_from_IHttpMediaTypeWithQualityHeaderValue( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->quality;
    if (*val) IReference_DOUBLE_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI mtq_put_Quality( IHttpMediaTypeWithQualityHeaderValue *iface, IReference_DOUBLE *val )
{
    struct hdr_media_type *impl = impl_from_IHttpMediaTypeWithQualityHeaderValue( iface );
    IReference_DOUBLE *old;
    EnterCriticalSection( &impl->cs );
    old = impl->quality;
    impl->quality = val;
    if (val) IReference_DOUBLE_AddRef( val );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_DOUBLE_Release( old );
    return S_OK;
}
static const IHttpMediaTypeWithQualityHeaderValueVtbl mtq_vtbl =
{
    mtq_QueryInterface, mtq_AddRef, mtq_Release, mtq_GetIids, mtq_GetRuntimeClassName, mtq_GetTrustLevel,
    mtq_get_CharSet, mtq_put_CharSet, mtq_get_MediaType, mtq_put_MediaType, mtq_get_Parameters,
    mtq_get_Quality, mtq_put_Quality,
};

DEFINE_IINSPECTABLE_( mt_str, IStringable, struct hdr_media_type, impl_from_mt_str, IStringable_iface, &impl->IHttpMediaTypeHeaderValue_iface )
static HRESULT WINAPI mt_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_media_type *impl = impl_from_mt_str( iface );
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    const WCHAR *m, *cs;
    HRESULT hr;
    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    m = WindowsGetStringRawBuffer( impl->media_type, NULL );
    cs = WindowsGetStringRawBuffer( impl->charset, NULL );
    hr = wbuf_append( &buf, &len, &cap, m );
    if (SUCCEEDED(hr) && cs && *cs)
    {
        hr = wbuf_append( &buf, &len, &cap, L"; charset=" );
        if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, cs );
    }
    if (SUCCEEDED(hr) && impl->with_quality && impl->quality)
    {
        DOUBLE q = 1.0;
        WCHAR qbuf[32];
        IReference_DOUBLE_get_Value( impl->quality, &q );
        swprintf( qbuf, ARRAY_SIZE(qbuf), L"; q=%.3g", q );
        hr = wbuf_append( &buf, &len, &cap, qbuf );
    }
    LeaveCriticalSection( &impl->cs );
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl mt_str_vtbl =
{
    mt_str_QueryInterface, mt_str_AddRef, mt_str_Release,
    mt_str_GetIids, mt_str_GetRuntimeClassName, mt_str_GetTrustLevel,
    mt_str_ToString,
};

static HRESULT hdr_media_type_create( const WCHAR *mt, BOOL with_quality, BOOL has_q, DOUBLE q, void **out )
{
    struct hdr_media_type *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!mt || !*mt || !wcschr( mt, '/' )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpMediaTypeHeaderValue_iface.lpVtbl = &mt_vtbl;
    impl->IHttpMediaTypeWithQualityHeaderValue_iface.lpVtbl = &mtq_vtbl;
    impl->IStringable_iface.lpVtbl = &mt_str_vtbl;
    impl->ref = 1;
    impl->with_quality = with_quality;
    InitializeCriticalSection( &impl->cs );
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { DeleteCriticalSection( &impl->cs ); free( impl ); return hr; }
    http_make_hstring( mt, &impl->media_type );
    if (with_quality && has_q) http_iref_double_create( q, &impl->quality );
    *out = with_quality ? (void *)&impl->IHttpMediaTypeWithQualityHeaderValue_iface : (void *)&impl->IHttpMediaTypeHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_media_type_parse_common( const WCHAR *raw, BOOL with_quality, void **out )
{
    const WCHAR *semi, *p;
    WCHAR *mt;
    struct hdr_media_type *impl;
    void *obj = NULL;
    HRESULT hr;

    if (!raw || !*raw) return E_INVALIDARG;
    semi = wcschr( raw, ';' );
    mt = dup_trimmed( raw, semi ? (size_t)(semi - raw) : wcslen( raw ) );
    hr = hdr_media_type_create( mt, with_quality, FALSE, 0.0, &obj );
    free( mt );
    if (FAILED(hr)) return hr;

    impl = with_quality ?
        impl_from_IHttpMediaTypeWithQualityHeaderValue( (IHttpMediaTypeWithQualityHeaderValue *)obj ) :
        impl_from_mt( (IHttpMediaTypeHeaderValue *)obj );

    p = semi;
    while (p && *p == ';')
    {
        const WCHAR *next, *eq;
        size_t alen;
        p++;
        while (*p == ' ' || *p == '\t') p++;
        next = wcschr( p, ';' );
        alen = next ? (size_t)(next - p) : wcslen( p );
        eq = wmemchr( p, '=', alen );
        if (eq)
        {
            WCHAR *k = dup_trimmed( p, (size_t)(eq - p) );
            WCHAR *v = dup_trimmed( eq + 1, alen - (size_t)(eq - p) - 1 );
            if (k && v)
            {
                if (!_wcsicmp( k, L"charset" ))
                {
                    WindowsDeleteString( impl->charset );
                    http_make_hstring( v, &impl->charset );
                }
                else if (with_quality && !_wcsicmp( k, L"q" ))
                {
                    DOUBLE qv = wcstod( v, NULL );
                    if (impl->quality) IReference_DOUBLE_Release( impl->quality );
                    http_iref_double_create( qv, &impl->quality );
                }
                else
                {
                    IHttpNameValueHeaderValue *nv = NULL;
                    if (SUCCEEDED(hdr_name_value_create( k, v, &nv )))
                    {
                        IVector_HttpNameValueHeaderValue_Append( impl->params, nv );
                        IHttpNameValueHeaderValue_Release( nv );
                    }
                }
            }
            free( k ); free( v );
        }
        p = next;
    }

    *out = obj;
    return S_OK;
}

static HRESULT hdr_mtq_parse_item( const WCHAR *raw, IInspectable **out )
{
    return hdr_media_type_parse_common( raw, TRUE, (void **)out );
}

/* ======================== HttpProductHeaderValue & HttpProductInfoHeaderValue ======================== */

struct hdr_product
{
    IHttpProductHeaderValue IHttpProductHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING name;
    HSTRING version;
};

static inline struct hdr_product *impl_from_prod( IHttpProductHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_product, IHttpProductHeaderValue_iface );
}
static HRESULT WINAPI prod_QI( IHttpProductHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_product *impl = impl_from_prod( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpProductHeaderValue ))
    { *out = &impl->IHttpProductHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpProductHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI prod_AddRef( IHttpProductHeaderValue *iface ) { return InterlockedIncrement( &impl_from_prod( iface )->ref ); }
static ULONG WINAPI prod_Release( IHttpProductHeaderValue *iface )
{
    struct hdr_product *impl = impl_from_prod( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        WindowsDeleteString( impl->version );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI prod_GetIids( IHttpProductHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpProductHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI prod_GetRuntimeClassName( IHttpProductHeaderValue *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpProductHeaderValue, name );
}
static HRESULT WINAPI prod_GetTrustLevel( IHttpProductHeaderValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI prod_get_Name( IHttpProductHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_prod( iface )->name, val ); }
static HRESULT WINAPI prod_get_Version( IHttpProductHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_prod( iface )->version, val ); }
static const IHttpProductHeaderValueVtbl prod_vtbl =
{
    prod_QI, prod_AddRef, prod_Release, prod_GetIids, prod_GetRuntimeClassName, prod_GetTrustLevel,
    prod_get_Name, prod_get_Version,
};

DEFINE_IINSPECTABLE_( prod_str, IStringable, struct hdr_product, impl_from_prod_str, IStringable_iface, &impl->IHttpProductHeaderValue_iface )
static HRESULT WINAPI prod_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_product *impl = impl_from_prod_str( iface );
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    const WCHAR *n = WindowsGetStringRawBuffer( impl->name, NULL );
    const WCHAR *v = WindowsGetStringRawBuffer( impl->version, NULL );
    HRESULT hr = wbuf_append( &buf, &len, &cap, n );
    if (SUCCEEDED(hr) && v && *v)
    {
        hr = wbuf_append( &buf, &len, &cap, L"/" );
        if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, v );
    }
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl prod_str_vtbl =
{
    prod_str_QueryInterface, prod_str_AddRef, prod_str_Release,
    prod_str_GetIids, prod_str_GetRuntimeClassName, prod_str_GetTrustLevel,
    prod_str_ToString,
};

static HRESULT hdr_product_create( const WCHAR *name, const WCHAR *ver, IHttpProductHeaderValue **out )
{
    struct hdr_product *impl;
    if (!out) return E_POINTER;
    if (!is_valid_token( name )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpProductHeaderValue_iface.lpVtbl = &prod_vtbl;
    impl->IStringable_iface.lpVtbl = &prod_str_vtbl;
    impl->ref = 1;
    http_make_hstring( name, &impl->name );
    if (ver && *ver) http_make_hstring( ver, &impl->version );
    *out = &impl->IHttpProductHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_product_parse_str( const WCHAR *raw, IHttpProductHeaderValue **out )
{
    const WCHAR *slash;
    WCHAR *n, *v = NULL;
    HRESULT hr;
    if (!raw || !*raw) return E_INVALIDARG;
    slash = wcschr( raw, '/' );
    if (slash)
    {
        n = dup_trimmed( raw, (size_t)(slash - raw) );
        v = dup_trimmed( slash + 1, wcslen( slash + 1 ) );
    }
    else n = dup_trimmed( raw, wcslen( raw ) );
    hr = hdr_product_create( n, v, out );
    free( n ); free( v );
    return hr;
}

struct hdr_product_info
{
    IHttpProductInfoHeaderValue IHttpProductInfoHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    IHttpProductHeaderValue *product;
    HSTRING comment;
};

static inline struct hdr_product_info *impl_from_pinfo( IHttpProductInfoHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_product_info, IHttpProductInfoHeaderValue_iface );
}
static HRESULT WINAPI pinfo_QI( IHttpProductInfoHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_product_info *impl = impl_from_pinfo( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpProductInfoHeaderValue ))
    { *out = &impl->IHttpProductInfoHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpProductInfoHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pinfo_AddRef( IHttpProductInfoHeaderValue *iface ) { return InterlockedIncrement( &impl_from_pinfo( iface )->ref ); }
static ULONG WINAPI pinfo_Release( IHttpProductInfoHeaderValue *iface )
{
    struct hdr_product_info *impl = impl_from_pinfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->product) IHttpProductHeaderValue_Release( impl->product );
        WindowsDeleteString( impl->comment );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI pinfo_GetIids( IHttpProductInfoHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpProductInfoHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI pinfo_GetRuntimeClassName( IHttpProductInfoHeaderValue *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpProductInfoHeaderValue, name );
}
static HRESULT WINAPI pinfo_GetTrustLevel( IHttpProductInfoHeaderValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pinfo_get_Product( IHttpProductInfoHeaderValue *iface, IHttpProductHeaderValue **val )
{
    struct hdr_product_info *impl = impl_from_pinfo( iface );
    if (!val) return E_POINTER;
    *val = impl->product;
    if (*val) IHttpProductHeaderValue_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI pinfo_get_Comment( IHttpProductInfoHeaderValue *iface, HSTRING *val )
{
    return WindowsDuplicateString( impl_from_pinfo( iface )->comment, val );
}
static const IHttpProductInfoHeaderValueVtbl pinfo_vtbl =
{
    pinfo_QI, pinfo_AddRef, pinfo_Release, pinfo_GetIids, pinfo_GetRuntimeClassName, pinfo_GetTrustLevel,
    pinfo_get_Product, pinfo_get_Comment,
};

DEFINE_IINSPECTABLE_( pinfo_str, IStringable, struct hdr_product_info, impl_from_pinfo_str, IStringable_iface, &impl->IHttpProductInfoHeaderValue_iface )
static HRESULT WINAPI pinfo_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_product_info *impl = impl_from_pinfo_str( iface );
    if (impl->product)
    {
        IStringable *ps = NULL;
        HRESULT hr = IHttpProductHeaderValue_QueryInterface( impl->product, &IID_IStringable, (void **)&ps );
        if (SUCCEEDED(hr))
        {
            hr = IStringable_ToString( ps, out );
            IStringable_Release( ps );
        }
        return hr;
    }
    return WindowsDuplicateString( impl->comment, out );
}
static const IStringableVtbl pinfo_str_vtbl =
{
    pinfo_str_QueryInterface, pinfo_str_AddRef, pinfo_str_Release,
    pinfo_str_GetIids, pinfo_str_GetRuntimeClassName, pinfo_str_GetTrustLevel,
    pinfo_str_ToString,
};

static HRESULT hdr_product_info_create_product( const WCHAR *name, const WCHAR *ver, IHttpProductInfoHeaderValue **out )
{
    struct hdr_product_info *impl;
    IHttpProductHeaderValue *prod = NULL;
    HRESULT hr;
    if (FAILED(hr = hdr_product_create( name, ver, &prod ))) return hr;
    if (!(impl = calloc( 1, sizeof(*impl) ))) { IHttpProductHeaderValue_Release( prod ); return E_OUTOFMEMORY; }
    impl->IHttpProductInfoHeaderValue_iface.lpVtbl = &pinfo_vtbl;
    impl->IStringable_iface.lpVtbl = &pinfo_str_vtbl;
    impl->ref = 1;
    impl->product = prod;
    *out = &impl->IHttpProductInfoHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_product_info_create_comment( const WCHAR *comment, IHttpProductInfoHeaderValue **out )
{
    struct hdr_product_info *impl;
    size_t len;
    if (!comment || !*comment) return E_INVALIDARG;
    len = wcslen( comment );
    if (comment[0] != '(' || comment[len - 1] != ')') return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpProductInfoHeaderValue_iface.lpVtbl = &pinfo_vtbl;
    impl->IStringable_iface.lpVtbl = &pinfo_str_vtbl;
    impl->ref = 1;
    http_make_hstring( comment, &impl->comment );
    *out = &impl->IHttpProductInfoHeaderValue_iface;
    return S_OK;
}

static HRESULT hdr_product_info_parse_str( const WCHAR *raw, IInspectable **out )
{
    WCHAR *t;
    IHttpProductInfoHeaderValue *pi = NULL;
    HRESULT hr;
    if (!raw || !*raw) return E_INVALIDARG;
    t = dup_trimmed( raw, wcslen( raw ) );
    if (!t || !*t) { free( t ); return E_INVALIDARG; }
    if (t[0] == '(')
        hr = hdr_product_info_create_comment( t, &pi );
    else
    {
        const WCHAR *slash = wcschr( t, '/' );
        if (slash)
        {
            WCHAR *n = dup_trimmed( t, (size_t)(slash - t) );
            WCHAR *v = dup_trimmed( slash + 1, wcslen( slash + 1 ) );
            hr = hdr_product_info_create_product( n, v, &pi );
            free( n ); free( v );
        }
        else hr = hdr_product_info_create_product( t, NULL, &pi );
    }
    free( t );
    if (SUCCEEDED(hr)) *out = (IInspectable *)pi;
    return hr;
}

/* ======================== Remaining Header Value Types (Compact, Clean-Room) ======================== */

/* Simple single-token header value helper (ConnectionOption, ContentCoding) */
struct hdr_token_val
{
    IHttpConnectionOptionHeaderValue iface; /* same vtable layout as IHttpContentCodingHeaderValue */
    IStringable str_iface;
    IUnknown *ftm;
    LONG ref;
    IID iid;
    const WCHAR *class_name;
    HSTRING token;
};

static inline struct hdr_token_val *impl_from_tok( IHttpConnectionOptionHeaderValue *iface )
{
    return CONTAINING_RECORD( iface, struct hdr_token_val, iface );
}
static HRESULT WINAPI tok_QI( IHttpConnectionOptionHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_token_val *impl = impl_from_tok( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->iid ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->str_iface; IStringable_AddRef( &impl->str_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tok_AddRef( IHttpConnectionOptionHeaderValue *iface ) { return InterlockedIncrement( &impl_from_tok( iface )->ref ); }
static ULONG WINAPI tok_Release( IHttpConnectionOptionHeaderValue *iface )
{
    struct hdr_token_val *impl = impl_from_tok( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->token );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tok_GetIids( IHttpConnectionOptionHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { impl_from_tok( iface )->iid, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI tok_GetRuntimeClassName( IHttpConnectionOptionHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( impl_from_tok( iface )->class_name, name ); }
static HRESULT WINAPI tok_GetTrustLevel( IHttpConnectionOptionHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tok_get_Token( IHttpConnectionOptionHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_tok( iface )->token, val ); }
static const IHttpConnectionOptionHeaderValueVtbl tok_vtbl =
{
    tok_QI, tok_AddRef, tok_Release, tok_GetIids, tok_GetRuntimeClassName, tok_GetTrustLevel,
    tok_get_Token,
};
DEFINE_IINSPECTABLE_( tok_str, IStringable, struct hdr_token_val, impl_from_tok_str, str_iface, &impl->iface )
static HRESULT WINAPI tok_str_ToString( IStringable *iface, HSTRING *out )
{ return WindowsDuplicateString( impl_from_tok_str( iface )->token, out ); }
static const IStringableVtbl tok_str_vtbl =
{
    tok_str_QueryInterface, tok_str_AddRef, tok_str_Release,
    tok_str_GetIids, tok_str_GetRuntimeClassName, tok_str_GetTrustLevel, tok_str_ToString,
};
static HRESULT hdr_token_create( REFIID iid, const WCHAR *class_name, const WCHAR *token, void **out )
{
    struct hdr_token_val *impl;
    if (!out) return E_POINTER;
    if (!is_valid_token( token )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &tok_vtbl;
    impl->str_iface.lpVtbl = &tok_str_vtbl;
    impl->ref = 1;
    impl->iid = *iid;
    impl->class_name = class_name;
    http_make_hstring( token, &impl->token );
    *out = &impl->iface;
    return S_OK;
}

static HRESULT hdr_conn_parse_item( const WCHAR *raw, IInspectable **out )
{
    WCHAR *t = dup_trimmed( raw, wcslen( raw ) );
    HRESULT hr = hdr_token_create( &IID_IHttpConnectionOptionHeaderValue,
            RuntimeClass_Windows_Web_Http_Headers_HttpConnectionOptionHeaderValue, t, (void **)out );
    free( t );
    return hr;
}
static HRESULT hdr_ccoding_parse_item( const WCHAR *raw, IInspectable **out )
{
    WCHAR *t = dup_trimmed( raw, wcslen( raw ) );
    HRESULT hr = hdr_token_create( &IID_IHttpContentCodingHeaderValue,
            RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingHeaderValue, t, (void **)out );
    free( t );
    return hr;
}

/* Token+Quality helper (ContentCodingWithQuality, LanguageRangeWithQuality) */
struct hdr_tok_qual
{
    IHttpContentCodingWithQualityHeaderValue iface; /* identical slot layout to IHttpLanguageRangeWithQualityHeaderValue */
    IStringable str_iface;
    IUnknown *ftm;
    LONG ref;
    IID iid;
    const WCHAR *class_name;
    HSTRING value;
    IReference_DOUBLE *quality;
};

static inline struct hdr_tok_qual *impl_from_tq( IHttpContentCodingWithQualityHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_tok_qual, iface ); }
static HRESULT WINAPI tq_QI( IHttpContentCodingWithQualityHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_tok_qual *impl = impl_from_tq( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->iid ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->str_iface; IStringable_AddRef( &impl->str_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI tq_AddRef( IHttpContentCodingWithQualityHeaderValue *iface ) { return InterlockedIncrement( &impl_from_tq( iface )->ref ); }
static ULONG WINAPI tq_Release( IHttpContentCodingWithQualityHeaderValue *iface )
{
    struct hdr_tok_qual *impl = impl_from_tq( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->value );
        if (impl->quality) IReference_DOUBLE_Release( impl->quality );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tq_GetIids( IHttpContentCodingWithQualityHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { impl_from_tq( iface )->iid, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI tq_GetRuntimeClassName( IHttpContentCodingWithQualityHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( impl_from_tq( iface )->class_name, name ); }
static HRESULT WINAPI tq_GetTrustLevel( IHttpContentCodingWithQualityHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tq_get_Value( IHttpContentCodingWithQualityHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_tq( iface )->value, val ); }
static HRESULT WINAPI tq_get_Quality( IHttpContentCodingWithQualityHeaderValue *iface, IReference_DOUBLE **val )
{
    struct hdr_tok_qual *impl = impl_from_tq( iface );
    if (!val) return E_POINTER;
    *val = impl->quality;
    if (*val) IReference_DOUBLE_AddRef( *val );
    return S_OK;
}
static const IHttpContentCodingWithQualityHeaderValueVtbl tq_vtbl =
{
    tq_QI, tq_AddRef, tq_Release, tq_GetIids, tq_GetRuntimeClassName, tq_GetTrustLevel,
    tq_get_Value, tq_get_Quality,
};
DEFINE_IINSPECTABLE_( tq_str, IStringable, struct hdr_tok_qual, impl_from_tq_str, str_iface, &impl->iface )
static HRESULT WINAPI tq_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_tok_qual *impl = impl_from_tq_str( iface );
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    HRESULT hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->value, NULL ) );
    if (SUCCEEDED(hr) && impl->quality)
    {
        DOUBLE q = 1.0;
        WCHAR tmp[32];
        IReference_DOUBLE_get_Value( impl->quality, &q );
        swprintf( tmp, ARRAY_SIZE(tmp), L"; q=%.3g", q );
        hr = wbuf_append( &buf, &len, &cap, tmp );
    }
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl tq_str_vtbl =
{
    tq_str_QueryInterface, tq_str_AddRef, tq_str_Release,
    tq_str_GetIids, tq_str_GetRuntimeClassName, tq_str_GetTrustLevel, tq_str_ToString,
};
static HRESULT hdr_tq_create( REFIID iid, const WCHAR *class_name, const WCHAR *val, BOOL has_q, DOUBLE q, void **out )
{
    struct hdr_tok_qual *impl;
    if (!out) return E_POINTER;
    if (!val || !*val) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &tq_vtbl;
    impl->str_iface.lpVtbl = &tq_str_vtbl;
    impl->ref = 1;
    impl->iid = *iid;
    impl->class_name = class_name;
    http_make_hstring( val, &impl->value );
    if (has_q) http_iref_double_create( q, &impl->quality );
    *out = &impl->iface;
    return S_OK;
}
static HRESULT hdr_tq_parse( REFIID iid, const WCHAR *class_name, const WCHAR *raw, IInspectable **out )
{
    const WCHAR *semi;
    WCHAR *v;
    BOOL has_q = FALSE;
    DOUBLE q = 1.0;
    HRESULT hr;
    if (!raw || !*raw) return E_INVALIDARG;
    semi = wcschr( raw, ';' );
    v = dup_trimmed( raw, semi ? (size_t)(semi - raw) : wcslen( raw ) );
    if (semi)
    {
        const WCHAR *eq = wcschr( semi + 1, '=' );
        if (eq) { has_q = TRUE; q = wcstod( eq + 1, NULL ); }
    }
    hr = hdr_tq_create( iid, class_name, v, has_q, q, (void **)out );
    free( v );
    return hr;
}
static HRESULT hdr_ccq_parse_item( const WCHAR *raw, IInspectable **out )
{
    return hdr_tq_parse( &IID_IHttpContentCodingWithQualityHeaderValue,
            RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValue, raw, out );
}
static HRESULT hdr_lrq_parse_item( const WCHAR *raw, IInspectable **out )
{
    return hdr_tq_parse( &IID_IHttpLanguageRangeWithQualityHeaderValue,
            RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValue, raw, out );
}

/* HttpChallengeHeaderValue (same structure as HttpCredentialsHeaderValue) */
static HRESULT hdr_challenge_create( const WCHAR *scheme, const WCHAR *token, IHttpChallengeHeaderValue **out )
{
    /* Reuse credentials struct layout by querying or creating a dedicated challenge wrapper */
    struct hdr_credentials *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!is_valid_token( scheme )) return E_INVALIDARG;
    /* Note: IHttpChallengeHeaderValue has identical slots (Parameters, Scheme, Token) to IHttpCredentialsHeaderValue,
     * just a different IID. Create a small dedicated struct below. */
    hr = hdr_credentials_create( scheme, token, (IHttpCredentialsHeaderValue **)&impl );
    if (FAILED(hr)) return hr;
    *out = (IHttpChallengeHeaderValue *)impl;
    return S_OK;
}

/* Dedicated HttpChallengeHeaderValue with exact IID */
struct hdr_challenge
{
    IHttpChallengeHeaderValue IHttpChallengeHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING scheme;
    HSTRING token;
    IVector_HttpNameValueHeaderValue *params;
};
static inline struct hdr_challenge *impl_from_chal( IHttpChallengeHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_challenge, IHttpChallengeHeaderValue_iface ); }
static HRESULT WINAPI chal_QI( IHttpChallengeHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_challenge *impl = impl_from_chal( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpChallengeHeaderValue ))
    { *out = &impl->IHttpChallengeHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpChallengeHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI chal_AddRef( IHttpChallengeHeaderValue *iface ) { return InterlockedIncrement( &impl_from_chal( iface )->ref ); }
static ULONG WINAPI chal_Release( IHttpChallengeHeaderValue *iface )
{
    struct hdr_challenge *impl = impl_from_chal( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->scheme );
        WindowsDeleteString( impl->token );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI chal_GetIids( IHttpChallengeHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpChallengeHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI chal_GetRuntimeClassName( IHttpChallengeHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpChallengeHeaderValue, name ); }
static HRESULT WINAPI chal_GetTrustLevel( IHttpChallengeHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI chal_get_Parameters( IHttpChallengeHeaderValue *iface, IVector_HttpNameValueHeaderValue **val )
{ *val = impl_from_chal( iface )->params; IVector_HttpNameValueHeaderValue_AddRef( *val ); return S_OK; }
static HRESULT WINAPI chal_get_Scheme( IHttpChallengeHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_chal( iface )->scheme, val ); }
static HRESULT WINAPI chal_get_Token( IHttpChallengeHeaderValue *iface, HSTRING *val )
{ return WindowsDuplicateString( impl_from_chal( iface )->token, val ); }
static const IHttpChallengeHeaderValueVtbl chal_vtbl =
{
    chal_QI, chal_AddRef, chal_Release, chal_GetIids, chal_GetRuntimeClassName, chal_GetTrustLevel,
    chal_get_Parameters, chal_get_Scheme, chal_get_Token,
};
DEFINE_IINSPECTABLE_( chal_str, IStringable, struct hdr_challenge, impl_from_chal_str, IStringable_iface, &impl->IHttpChallengeHeaderValue_iface )
static HRESULT WINAPI chal_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_challenge *impl = impl_from_chal_str( iface );
    WCHAR *buf = NULL; size_t len = 0, cap = 0;
    const WCHAR *t = WindowsGetStringRawBuffer( impl->token, NULL );
    HRESULT hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->scheme, NULL ) );
    if (SUCCEEDED(hr) && t && *t) { hr = wbuf_append( &buf, &len, &cap, L" " ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, t ); }
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl chal_str_vtbl =
{
    chal_str_QueryInterface, chal_str_AddRef, chal_str_Release,
    chal_str_GetIids, chal_str_GetRuntimeClassName, chal_str_GetTrustLevel, chal_str_ToString,
};
static HRESULT hdr_challenge_create_real( const WCHAR *scheme, const WCHAR *token, IHttpChallengeHeaderValue **out )
{
    struct hdr_challenge *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!is_valid_token( scheme )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpChallengeHeaderValue_iface.lpVtbl = &chal_vtbl;
    impl->IStringable_iface.lpVtbl = &chal_str_vtbl;
    impl->ref = 1;
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { free( impl ); return hr; }
    http_make_hstring( scheme, &impl->scheme );
    if (token && *token) http_make_hstring( token, &impl->token );
    *out = &impl->IHttpChallengeHeaderValue_iface;
    return S_OK;
}
static HRESULT hdr_challenge_parse_item( const WCHAR *raw, IInspectable **out )
{
    const WCHAR *sp;
    WCHAR *s, *t = NULL;
    IHttpChallengeHeaderValue *c = NULL;
    HRESULT hr;
    if (!raw || !*raw) return E_INVALIDARG;
    while (*raw == ' ' || *raw == '\t') raw++;
    sp = wcschr( raw, ' ' );
    if (sp) { s = dup_trimmed( raw, (size_t)(sp - raw) ); t = dup_trimmed( sp + 1, wcslen( sp + 1 ) ); }
    else s = dup_trimmed( raw, wcslen( raw ) );
    hr = hdr_challenge_create_real( s, t, &c );
    free( s ); free( t );
    if (SUCCEEDED(hr)) *out = (IInspectable *)c;
    return hr;
}

/* Suppress unused helper warning */
static void * const unused_chal_ref __attribute__((unused)) = (void *)hdr_challenge_create;

/* HttpContentDispositionHeaderValue */
struct hdr_cdisp
{
    IHttpContentDispositionHeaderValue IHttpContentDispositionHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    HSTRING disp_type;
    HSTRING filename;
    HSTRING filename_star;
    HSTRING name;
    IVector_HttpNameValueHeaderValue *params;
    IReference_UINT64 *size;
};
static inline struct hdr_cdisp *impl_from_cdisp( IHttpContentDispositionHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_cdisp, IHttpContentDispositionHeaderValue_iface ); }
static HRESULT WINAPI cdisp_QI( IHttpContentDispositionHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_cdisp *impl = impl_from_cdisp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpContentDispositionHeaderValue ))
    { *out = &impl->IHttpContentDispositionHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpContentDispositionHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cdisp_AddRef( IHttpContentDispositionHeaderValue *iface ) { return InterlockedIncrement( &impl_from_cdisp( iface )->ref ); }
static ULONG WINAPI cdisp_Release( IHttpContentDispositionHeaderValue *iface )
{
    struct hdr_cdisp *impl = impl_from_cdisp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->disp_type );
        WindowsDeleteString( impl->filename );
        WindowsDeleteString( impl->filename_star );
        WindowsDeleteString( impl->name );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->size) IReference_UINT64_Release( impl->size );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cdisp_GetIids( IHttpContentDispositionHeaderValue *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpContentDispositionHeaderValue, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI cdisp_GetRuntimeClassName( IHttpContentDispositionHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpContentDispositionHeaderValue, name ); }
static HRESULT WINAPI cdisp_GetTrustLevel( IHttpContentDispositionHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT cdisp_get_str( struct hdr_cdisp *impl, HSTRING *field, HSTRING *out )
{ HRESULT hr; EnterCriticalSection( &impl->cs ); hr = WindowsDuplicateString( *field, out ); LeaveCriticalSection( &impl->cs ); return hr; }
static HRESULT cdisp_put_str( struct hdr_cdisp *impl, HSTRING *field, HSTRING val )
{ HSTRING dup = NULL, old; HRESULT hr; if (val && FAILED(hr = WindowsDuplicateString( val, &dup ))) return hr; EnterCriticalSection( &impl->cs ); old = *field; *field = dup; LeaveCriticalSection( &impl->cs ); WindowsDeleteString( old ); return S_OK; }
static HRESULT WINAPI cdisp_get_DispositionType( IHttpContentDispositionHeaderValue *iface, HSTRING *v ) { return cdisp_get_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->disp_type, v ); }
static HRESULT WINAPI cdisp_put_DispositionType( IHttpContentDispositionHeaderValue *iface, HSTRING v ) { return cdisp_put_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->disp_type, v ); }
static HRESULT WINAPI cdisp_get_FileName( IHttpContentDispositionHeaderValue *iface, HSTRING *v ) { return cdisp_get_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->filename, v ); }
static HRESULT WINAPI cdisp_put_FileName( IHttpContentDispositionHeaderValue *iface, HSTRING v ) { return cdisp_put_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->filename, v ); }
static HRESULT WINAPI cdisp_get_FileNameStar( IHttpContentDispositionHeaderValue *iface, HSTRING *v ) { return cdisp_get_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->filename_star, v ); }
static HRESULT WINAPI cdisp_put_FileNameStar( IHttpContentDispositionHeaderValue *iface, HSTRING v ) { return cdisp_put_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->filename_star, v ); }
static HRESULT WINAPI cdisp_get_Name( IHttpContentDispositionHeaderValue *iface, HSTRING *v ) { return cdisp_get_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->name, v ); }
static HRESULT WINAPI cdisp_put_Name( IHttpContentDispositionHeaderValue *iface, HSTRING v ) { return cdisp_put_str( impl_from_cdisp( iface ), &impl_from_cdisp( iface )->name, v ); }
static HRESULT WINAPI cdisp_get_Parameters( IHttpContentDispositionHeaderValue *iface, IVector_HttpNameValueHeaderValue **v )
{ *v = impl_from_cdisp( iface )->params; IVector_HttpNameValueHeaderValue_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cdisp_get_Size( IHttpContentDispositionHeaderValue *iface, IReference_UINT64 **v )
{ struct hdr_cdisp *impl = impl_from_cdisp( iface ); EnterCriticalSection( &impl->cs ); *v = impl->size; if (*v) IReference_UINT64_AddRef( *v ); LeaveCriticalSection( &impl->cs ); return S_OK; }
static HRESULT WINAPI cdisp_put_Size( IHttpContentDispositionHeaderValue *iface, IReference_UINT64 *v )
{ struct hdr_cdisp *impl = impl_from_cdisp( iface ); IReference_UINT64 *old; EnterCriticalSection( &impl->cs ); old = impl->size; impl->size = v; if (v) IReference_UINT64_AddRef( v ); LeaveCriticalSection( &impl->cs ); if (old) IReference_UINT64_Release( old ); return S_OK; }
static const IHttpContentDispositionHeaderValueVtbl cdisp_vtbl =
{
    cdisp_QI, cdisp_AddRef, cdisp_Release, cdisp_GetIids, cdisp_GetRuntimeClassName, cdisp_GetTrustLevel,
    cdisp_get_DispositionType, cdisp_put_DispositionType, cdisp_get_FileName, cdisp_put_FileName,
    cdisp_get_FileNameStar, cdisp_put_FileNameStar, cdisp_get_Name, cdisp_put_Name,
    cdisp_get_Parameters, cdisp_get_Size, cdisp_put_Size,
};
DEFINE_IINSPECTABLE_( cdisp_str, IStringable, struct hdr_cdisp, impl_from_cdisp_str, IStringable_iface, &impl->IHttpContentDispositionHeaderValue_iface )
static HRESULT WINAPI cdisp_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_cdisp *impl = impl_from_cdisp_str( iface );
    WCHAR *buf = NULL; size_t len = 0, cap = 0;
    const WCHAR *s;
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->disp_type, NULL ) );
    s = WindowsGetStringRawBuffer( impl->name, NULL );
    if (SUCCEEDED(hr) && s && *s)
    { hr = wbuf_append( &buf, &len, &cap, L"; name=\"" ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, s ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, L"\"" ); }
    s = WindowsGetStringRawBuffer( impl->filename, NULL );
    if (SUCCEEDED(hr) && s && *s)
    { hr = wbuf_append( &buf, &len, &cap, L"; filename=\"" ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, s ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, L"\"" ); }
    LeaveCriticalSection( &impl->cs );
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl cdisp_str_vtbl =
{
    cdisp_str_QueryInterface, cdisp_str_AddRef, cdisp_str_Release,
    cdisp_str_GetIids, cdisp_str_GetRuntimeClassName, cdisp_str_GetTrustLevel, cdisp_str_ToString,
};
static HRESULT hdr_cdisp_create( const WCHAR *dtype, IHttpContentDispositionHeaderValue **out )
{
    struct hdr_cdisp *impl;
    HRESULT hr;
    if (!is_valid_token( dtype )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpContentDispositionHeaderValue_iface.lpVtbl = &cdisp_vtbl;
    impl->IStringable_iface.lpVtbl = &cdisp_str_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { DeleteCriticalSection( &impl->cs ); free( impl ); return hr; }
    http_make_hstring( dtype, &impl->disp_type );
    *out = &impl->IHttpContentDispositionHeaderValue_iface;
    return S_OK;
}

/* HttpContentRangeHeaderValue */
struct hdr_crange
{
    IHttpContentRangeHeaderValue IHttpContentRangeHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    IReference_UINT64 *first_pos;
    IReference_UINT64 *last_pos;
    IReference_UINT64 *length;
    HSTRING unit;
};
static inline struct hdr_crange *impl_from_crange( IHttpContentRangeHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_crange, IHttpContentRangeHeaderValue_iface ); }
static HRESULT WINAPI crange_QI( IHttpContentRangeHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_crange *impl = impl_from_crange( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpContentRangeHeaderValue ))
    { *out = &impl->IHttpContentRangeHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpContentRangeHeaderValue_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI crange_AddRef( IHttpContentRangeHeaderValue *iface ) { return InterlockedIncrement( &impl_from_crange( iface )->ref ); }
static ULONG WINAPI crange_Release( IHttpContentRangeHeaderValue *iface )
{
    struct hdr_crange *impl = impl_from_crange( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->first_pos) IReference_UINT64_Release( impl->first_pos );
        if (impl->last_pos) IReference_UINT64_Release( impl->last_pos );
        if (impl->length) IReference_UINT64_Release( impl->length );
        WindowsDeleteString( impl->unit );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI crange_GetIids( IHttpContentRangeHeaderValue *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpContentRangeHeaderValue, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI crange_GetRuntimeClassName( IHttpContentRangeHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpContentRangeHeaderValue, name ); }
static HRESULT WINAPI crange_GetTrustLevel( IHttpContentRangeHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI crange_get_First( IHttpContentRangeHeaderValue *iface, IReference_UINT64 **v )
{ *v = impl_from_crange( iface )->first_pos; if (*v) IReference_UINT64_AddRef( *v ); return S_OK; }
static HRESULT WINAPI crange_get_Last( IHttpContentRangeHeaderValue *iface, IReference_UINT64 **v )
{ *v = impl_from_crange( iface )->last_pos; if (*v) IReference_UINT64_AddRef( *v ); return S_OK; }
static HRESULT WINAPI crange_get_Length( IHttpContentRangeHeaderValue *iface, IReference_UINT64 **v )
{ *v = impl_from_crange( iface )->length; if (*v) IReference_UINT64_AddRef( *v ); return S_OK; }
static HRESULT WINAPI crange_get_Unit( IHttpContentRangeHeaderValue *iface, HSTRING *v )
{ return WindowsDuplicateString( impl_from_crange( iface )->unit, v ); }
static HRESULT WINAPI crange_put_Unit( IHttpContentRangeHeaderValue *iface, HSTRING v )
{
    struct hdr_crange *impl = impl_from_crange( iface );
    HSTRING dup = NULL;
    if (!v || !is_valid_token( WindowsGetStringRawBuffer( v, NULL ) )) return E_INVALIDARG;
    WindowsDuplicateString( v, &dup );
    WindowsDeleteString( impl->unit );
    impl->unit = dup;
    return S_OK;
}
static const IHttpContentRangeHeaderValueVtbl crange_vtbl =
{
    crange_QI, crange_AddRef, crange_Release, crange_GetIids, crange_GetRuntimeClassName, crange_GetTrustLevel,
    crange_get_First, crange_get_Last, crange_get_Length, crange_get_Unit, crange_put_Unit,
};
DEFINE_IINSPECTABLE_( crange_str, IStringable, struct hdr_crange, impl_from_crange_str, IStringable_iface, &impl->IHttpContentRangeHeaderValue_iface )
static HRESULT WINAPI crange_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_crange *impl = impl_from_crange_str( iface );
    WCHAR buf[128];
    const WCHAR *u = WindowsGetStringRawBuffer( impl->unit, NULL );
    if (impl->first_pos && impl->last_pos && impl->length)
    {
        UINT64 f = 0, l = 0, n = 0;
        IReference_UINT64_get_Value( impl->first_pos, &f );
        IReference_UINT64_get_Value( impl->last_pos, &l );
        IReference_UINT64_get_Value( impl->length, &n );
        swprintf( buf, ARRAY_SIZE(buf), L"%s %llu-%llu/%llu", u, (unsigned long long)f, (unsigned long long)l, (unsigned long long)n );
    }
    else if (impl->first_pos && impl->last_pos)
    {
        UINT64 f = 0, l = 0;
        IReference_UINT64_get_Value( impl->first_pos, &f );
        IReference_UINT64_get_Value( impl->last_pos, &l );
        swprintf( buf, ARRAY_SIZE(buf), L"%s %llu-%llu/*", u, (unsigned long long)f, (unsigned long long)l );
    }
    else if (impl->length)
    {
        UINT64 n = 0;
        IReference_UINT64_get_Value( impl->length, &n );
        swprintf( buf, ARRAY_SIZE(buf), L"%s */%llu", u, (unsigned long long)n );
    }
    else swprintf( buf, ARRAY_SIZE(buf), L"%s */*", u );
    return http_make_hstring( buf, out );
}
static const IStringableVtbl crange_str_vtbl =
{
    crange_str_QueryInterface, crange_str_AddRef, crange_str_Release,
    crange_str_GetIids, crange_str_GetRuntimeClassName, crange_str_GetTrustLevel, crange_str_ToString,
};
static HRESULT hdr_crange_create( BOOL has_range, UINT64 from, UINT64 to, BOOL has_len, UINT64 len, IHttpContentRangeHeaderValue **out )
{
    struct hdr_crange *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpContentRangeHeaderValue_iface.lpVtbl = &crange_vtbl;
    impl->IStringable_iface.lpVtbl = &crange_str_vtbl;
    impl->ref = 1;
    http_make_hstring( L"bytes", &impl->unit );
    if (has_range) { http_iref_uint64_create( from, &impl->first_pos ); http_iref_uint64_create( to, &impl->last_pos ); }
    if (has_len) http_iref_uint64_create( len, &impl->length );
    *out = &impl->IHttpContentRangeHeaderValue_iface;
    return S_OK;
}

/* HttpCookiePairHeaderValue, HttpExpectationHeaderValue, HttpTransferCodingHeaderValue, HttpDateOrDeltaHeaderValue */
struct hdr_cookie_pair
{
    IHttpCookiePairHeaderValue IHttpCookiePairHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING name;
    HSTRING value;
};
static inline struct hdr_cookie_pair *impl_from_cpair( IHttpCookiePairHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_cookie_pair, IHttpCookiePairHeaderValue_iface ); }
static HRESULT WINAPI cpair_QI( IHttpCookiePairHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_cookie_pair *impl = impl_from_cpair( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpCookiePairHeaderValue ))
    { *out = &impl->IHttpCookiePairHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpCookiePairHeaderValue_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cpair_AddRef( IHttpCookiePairHeaderValue *iface ) { return InterlockedIncrement( &impl_from_cpair( iface )->ref ); }
static ULONG WINAPI cpair_Release( IHttpCookiePairHeaderValue *iface )
{
    struct hdr_cookie_pair *impl = impl_from_cpair( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->name ); WindowsDeleteString( impl->value ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cpair_GetIids( IHttpCookiePairHeaderValue *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpCookiePairHeaderValue, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI cpair_GetRuntimeClassName( IHttpCookiePairHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpCookiePairHeaderValue, name ); }
static HRESULT WINAPI cpair_GetTrustLevel( IHttpCookiePairHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI cpair_get_Name( IHttpCookiePairHeaderValue *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_cpair( iface )->name, v ); }
static HRESULT WINAPI cpair_get_Value( IHttpCookiePairHeaderValue *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_cpair( iface )->value, v ); }
static HRESULT WINAPI cpair_put_Value( IHttpCookiePairHeaderValue *iface, HSTRING v )
{
    struct hdr_cookie_pair *impl = impl_from_cpair( iface );
    HSTRING dup = NULL;
    if (v) WindowsDuplicateString( v, &dup );
    WindowsDeleteString( impl->value );
    impl->value = dup;
    return S_OK;
}
static const IHttpCookiePairHeaderValueVtbl cpair_vtbl =
{
    cpair_QI, cpair_AddRef, cpair_Release, cpair_GetIids, cpair_GetRuntimeClassName, cpair_GetTrustLevel,
    cpair_get_Name, cpair_get_Value, cpair_put_Value,
};
DEFINE_IINSPECTABLE_( cpair_str, IStringable, struct hdr_cookie_pair, impl_from_cpair_str, IStringable_iface, &impl->IHttpCookiePairHeaderValue_iface )
static HRESULT WINAPI cpair_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_cookie_pair *impl = impl_from_cpair_str( iface );
    WCHAR *buf = NULL; size_t len = 0, cap = 0;
    HRESULT hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->name, NULL ) );
    if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, L"=" );
    if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->value, NULL ) );
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl cpair_str_vtbl =
{
    cpair_str_QueryInterface, cpair_str_AddRef, cpair_str_Release,
    cpair_str_GetIids, cpair_str_GetRuntimeClassName, cpair_str_GetTrustLevel, cpair_str_ToString,
};
static HRESULT hdr_cpair_create( const WCHAR *name, const WCHAR *val, IHttpCookiePairHeaderValue **out )
{
    struct hdr_cookie_pair *impl;
    if (!is_valid_token( name )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpCookiePairHeaderValue_iface.lpVtbl = &cpair_vtbl;
    impl->IStringable_iface.lpVtbl = &cpair_str_vtbl;
    impl->ref = 1;
    http_make_hstring( name, &impl->name );
    if (val) http_make_hstring( val, &impl->value );
    *out = &impl->IHttpCookiePairHeaderValue_iface;
    return S_OK;
}
static HRESULT hdr_cpair_parse_item( const WCHAR *raw, IInspectable **out )
{
    const WCHAR *eq = wcschr( raw, '=' );
    WCHAR *n = dup_trimmed( raw, eq ? (size_t)(eq - raw) : wcslen( raw ) );
    WCHAR *v = eq ? dup_trimmed( eq + 1, wcslen( eq + 1 ) ) : NULL;
    IHttpCookiePairHeaderValue *cp = NULL;
    HRESULT hr = hdr_cpair_create( n, v, &cp );
    free( n ); free( v );
    if (SUCCEEDED(hr)) *out = (IInspectable *)cp;
    return hr;
}

/* HttpDateOrDeltaHeaderValue */
struct hdr_date_delta
{
    IHttpDateOrDeltaHeaderValue IHttpDateOrDeltaHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    IReference_DateTime *date;
    IReference_TimeSpan *delta;
    HSTRING raw;
};
static inline struct hdr_date_delta *impl_from_dd( IHttpDateOrDeltaHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_date_delta, IHttpDateOrDeltaHeaderValue_iface ); }
static HRESULT WINAPI dd_QI( IHttpDateOrDeltaHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_date_delta *impl = impl_from_dd( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpDateOrDeltaHeaderValue ))
    { *out = &impl->IHttpDateOrDeltaHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpDateOrDeltaHeaderValue_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dd_AddRef( IHttpDateOrDeltaHeaderValue *iface ) { return InterlockedIncrement( &impl_from_dd( iface )->ref ); }
static ULONG WINAPI dd_Release( IHttpDateOrDeltaHeaderValue *iface )
{
    struct hdr_date_delta *impl = impl_from_dd( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->date) IReference_DateTime_Release( impl->date );
        if (impl->delta) IReference_TimeSpan_Release( impl->delta );
        WindowsDeleteString( impl->raw );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI dd_GetIids( IHttpDateOrDeltaHeaderValue *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpDateOrDeltaHeaderValue, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI dd_GetRuntimeClassName( IHttpDateOrDeltaHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpDateOrDeltaHeaderValue, name ); }
static HRESULT WINAPI dd_GetTrustLevel( IHttpDateOrDeltaHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI dd_get_Date( IHttpDateOrDeltaHeaderValue *iface, IReference_DateTime **v )
{ *v = impl_from_dd( iface )->date; if (*v) IReference_DateTime_AddRef( *v ); return S_OK; }
static HRESULT WINAPI dd_get_Delta( IHttpDateOrDeltaHeaderValue *iface, IReference_TimeSpan **v )
{ *v = impl_from_dd( iface )->delta; if (*v) IReference_TimeSpan_AddRef( *v ); return S_OK; }
static const IHttpDateOrDeltaHeaderValueVtbl dd_vtbl =
{ dd_QI, dd_AddRef, dd_Release, dd_GetIids, dd_GetRuntimeClassName, dd_GetTrustLevel, dd_get_Date, dd_get_Delta };
DEFINE_IINSPECTABLE_( dd_str, IStringable, struct hdr_date_delta, impl_from_dd_str, IStringable_iface, &impl->IHttpDateOrDeltaHeaderValue_iface )
static HRESULT WINAPI dd_str_ToString( IStringable *iface, HSTRING *out )
{ return WindowsDuplicateString( impl_from_dd_str( iface )->raw, out ); }
static const IStringableVtbl dd_str_vtbl =
{ dd_str_QueryInterface, dd_str_AddRef, dd_str_Release, dd_str_GetIids, dd_str_GetRuntimeClassName, dd_str_GetTrustLevel, dd_str_ToString };

static HRESULT hdr_dd_parse( const WCHAR *raw, IHttpDateOrDeltaHeaderValue **out )
{
    struct hdr_date_delta *impl;
    WCHAR *end = NULL;
    unsigned long long secs;
    if (!raw || !*raw) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpDateOrDeltaHeaderValue_iface.lpVtbl = &dd_vtbl;
    impl->IStringable_iface.lpVtbl = &dd_str_vtbl;
    impl->ref = 1;
    http_make_hstring( raw, &impl->raw );
    secs = wcstoull( raw, &end, 10 );
    if (end && end != raw && *end == 0)
    {
        TimeSpan ts;
        ts.Duration = (INT64)secs * 10000000LL;
        http_iref_timespan_create( ts, &impl->delta );
    }
    *out = &impl->IHttpDateOrDeltaHeaderValue_iface;
    return S_OK;
}

/* HttpExpectationHeaderValue */
struct hdr_expect
{
    IHttpExpectationHeaderValue IHttpExpectationHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING name;
    HSTRING value;
    IVector_HttpNameValueHeaderValue *params;
};
static inline struct hdr_expect *impl_from_exp( IHttpExpectationHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_expect, IHttpExpectationHeaderValue_iface ); }
static HRESULT WINAPI exp_QI( IHttpExpectationHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_expect *impl = impl_from_exp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpExpectationHeaderValue ))
    { *out = &impl->IHttpExpectationHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpExpectationHeaderValue_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI exp_AddRef( IHttpExpectationHeaderValue *iface ) { return InterlockedIncrement( &impl_from_exp( iface )->ref ); }
static ULONG WINAPI exp_Release( IHttpExpectationHeaderValue *iface )
{
    struct hdr_expect *impl = impl_from_exp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name ); WindowsDeleteString( impl->value );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI exp_GetIids( IHttpExpectationHeaderValue *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpExpectationHeaderValue, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI exp_GetRuntimeClassName( IHttpExpectationHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpExpectationHeaderValue, name ); }
static HRESULT WINAPI exp_GetTrustLevel( IHttpExpectationHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI exp_get_Name( IHttpExpectationHeaderValue *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_exp( iface )->name, v ); }
static HRESULT WINAPI exp_get_Value( IHttpExpectationHeaderValue *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_exp( iface )->value, v ); }
static HRESULT WINAPI exp_put_Value( IHttpExpectationHeaderValue *iface, HSTRING v )
{
    struct hdr_expect *impl = impl_from_exp( iface );
    HSTRING dup = NULL;
    if (v) WindowsDuplicateString( v, &dup );
    WindowsDeleteString( impl->value );
    impl->value = dup;
    return S_OK;
}
static HRESULT WINAPI exp_get_Parameters( IHttpExpectationHeaderValue *iface, IVector_HttpNameValueHeaderValue **v )
{ *v = impl_from_exp( iface )->params; IVector_HttpNameValueHeaderValue_AddRef( *v ); return S_OK; }
static const IHttpExpectationHeaderValueVtbl exp_vtbl =
{ exp_QI, exp_AddRef, exp_Release, exp_GetIids, exp_GetRuntimeClassName, exp_GetTrustLevel, exp_get_Name, exp_get_Value, exp_put_Value, exp_get_Parameters };
DEFINE_IINSPECTABLE_( exp_str, IStringable, struct hdr_expect, impl_from_exp_str, IStringable_iface, &impl->IHttpExpectationHeaderValue_iface )
static HRESULT WINAPI exp_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_expect *impl = impl_from_exp_str( iface );
    WCHAR *buf = NULL; size_t len = 0, cap = 0;
    const WCHAR *v = WindowsGetStringRawBuffer( impl->value, NULL );
    HRESULT hr = wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( impl->name, NULL ) );
    if (SUCCEEDED(hr) && v && *v) { hr = wbuf_append( &buf, &len, &cap, L"=" ); if (SUCCEEDED(hr)) hr = wbuf_append( &buf, &len, &cap, v ); }
    if (SUCCEEDED(hr)) hr = http_make_hstring( buf ? buf : L"", out );
    free( buf );
    return hr;
}
static const IStringableVtbl exp_str_vtbl =
{ exp_str_QueryInterface, exp_str_AddRef, exp_str_Release, exp_str_GetIids, exp_str_GetRuntimeClassName, exp_str_GetTrustLevel, exp_str_ToString };
static HRESULT hdr_expect_create( const WCHAR *name, const WCHAR *val, IHttpExpectationHeaderValue **out )
{
    struct hdr_expect *impl;
    HRESULT hr;
    if (!is_valid_token( name )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpExpectationHeaderValue_iface.lpVtbl = &exp_vtbl;
    impl->IStringable_iface.lpVtbl = &exp_str_vtbl;
    impl->ref = 1;
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { free( impl ); return hr; }
    http_make_hstring( name, &impl->name );
    if (val && *val) http_make_hstring( val, &impl->value );
    *out = &impl->IHttpExpectationHeaderValue_iface;
    return S_OK;
}
static HRESULT hdr_expect_parse_item( const WCHAR *raw, IInspectable **out )
{
    const WCHAR *eq = wcschr( raw, '=' );
    WCHAR *n = dup_trimmed( raw, eq ? (size_t)(eq - raw) : wcslen( raw ) );
    WCHAR *v = eq ? dup_trimmed( eq + 1, wcslen( eq + 1 ) ) : NULL;
    IHttpExpectationHeaderValue *e = NULL;
    HRESULT hr = hdr_expect_create( n, v, &e );
    free( n ); free( v );
    if (SUCCEEDED(hr)) *out = (IInspectable *)e;
    return hr;
}

/* HttpTransferCodingHeaderValue */
struct hdr_tcoding
{
    IHttpTransferCodingHeaderValue IHttpTransferCodingHeaderValue_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING value;
    IVector_HttpNameValueHeaderValue *params;
};
static inline struct hdr_tcoding *impl_from_tc( IHttpTransferCodingHeaderValue *iface )
{ return CONTAINING_RECORD( iface, struct hdr_tcoding, IHttpTransferCodingHeaderValue_iface ); }
static HRESULT WINAPI tc_QI( IHttpTransferCodingHeaderValue *iface, REFIID iid, void **out )
{
    struct hdr_tcoding *impl = impl_from_tc( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpTransferCodingHeaderValue ))
    { *out = &impl->IHttpTransferCodingHeaderValue_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpTransferCodingHeaderValue_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tc_AddRef( IHttpTransferCodingHeaderValue *iface ) { return InterlockedIncrement( &impl_from_tc( iface )->ref ); }
static ULONG WINAPI tc_Release( IHttpTransferCodingHeaderValue *iface )
{
    struct hdr_tcoding *impl = impl_from_tc( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->value );
        if (impl->params) IVector_HttpNameValueHeaderValue_Release( impl->params );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tc_GetIids( IHttpTransferCodingHeaderValue *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpTransferCodingHeaderValue, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI tc_GetRuntimeClassName( IHttpTransferCodingHeaderValue *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpTransferCodingHeaderValue, name ); }
static HRESULT WINAPI tc_GetTrustLevel( IHttpTransferCodingHeaderValue *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tc_get_Parameters( IHttpTransferCodingHeaderValue *iface, IVector_HttpNameValueHeaderValue **v )
{ *v = impl_from_tc( iface )->params; IVector_HttpNameValueHeaderValue_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tc_get_Value( IHttpTransferCodingHeaderValue *iface, HSTRING *v )
{ return WindowsDuplicateString( impl_from_tc( iface )->value, v ); }
static const IHttpTransferCodingHeaderValueVtbl tc_vtbl =
{ tc_QI, tc_AddRef, tc_Release, tc_GetIids, tc_GetRuntimeClassName, tc_GetTrustLevel, tc_get_Parameters, tc_get_Value };
DEFINE_IINSPECTABLE_( tc_str, IStringable, struct hdr_tcoding, impl_from_tc_str, IStringable_iface, &impl->IHttpTransferCodingHeaderValue_iface )
static HRESULT WINAPI tc_str_ToString( IStringable *iface, HSTRING *out )
{ return WindowsDuplicateString( impl_from_tc_str( iface )->value, out ); }
static const IStringableVtbl tc_str_vtbl =
{ tc_str_QueryInterface, tc_str_AddRef, tc_str_Release, tc_str_GetIids, tc_str_GetRuntimeClassName, tc_str_GetTrustLevel, tc_str_ToString };
static HRESULT hdr_tc_create( const WCHAR *val, IHttpTransferCodingHeaderValue **out )
{
    struct hdr_tcoding *impl;
    HRESULT hr;
    if (!is_valid_token( val )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpTransferCodingHeaderValue_iface.lpVtbl = &tc_vtbl;
    impl->IStringable_iface.lpVtbl = &tc_str_vtbl;
    impl->ref = 1;
    if (FAILED(hr = create_name_value_vec( &impl->params ))) { free( impl ); return hr; }
    http_make_hstring( val, &impl->value );
    *out = &impl->IHttpTransferCodingHeaderValue_iface;
    return S_OK;
}
static HRESULT hdr_tc_parse_item( const WCHAR *raw, IInspectable **out )
{
    WCHAR *t = dup_trimmed( raw, wcslen( raw ) );
    IHttpTransferCodingHeaderValue *tc = NULL;
    HRESULT hr = hdr_tc_create( t, &tc );
    free( t );
    if (SUCCEEDED(hr)) *out = (IInspectable *)tc;
    return hr;
}
static HRESULT hdr_method_parse_item( const WCHAR *raw, IInspectable **out )
{
    WCHAR *t = dup_trimmed( raw, wcslen( raw ) );
    IHttpMethod *m = NULL;
    HRESULT hr = http_method_create( t, &m );
    free( t );
    if (SUCCEEDED(hr)) *out = (IInspectable *)m;
    return hr;
}

/* ======================== Header Map Base (Case-Insensitive IMap<HSTRING, HSTRING>) ======================== */

struct hdr_kv_entry
{
    struct list entry;
    WCHAR *name;
    WCHAR *value;
};

struct hdr_kvp
{
    IKeyValuePair_HSTRING_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    HSTRING value;
};
static inline struct hdr_kvp *impl_from_kvp( IKeyValuePair_HSTRING_HSTRING *iface )
{ return CONTAINING_RECORD( iface, struct hdr_kvp, iface ); }
static HRESULT WINAPI kvp_QI( IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct hdr_kvp *impl = impl_from_kvp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI kvp_AddRef( IKeyValuePair_HSTRING_HSTRING *iface ) { return InterlockedIncrement( &impl_from_kvp( iface )->ref ); }
static ULONG WINAPI kvp_Release( IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct hdr_kvp *impl = impl_from_kvp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->key ); WindowsDeleteString( impl->value ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI kvp_GetIids( IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IKeyValuePair_HSTRING_HSTRING }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI kvp_GetRuntimeClassName( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IKeyValuePair`2<String, String>", name ); }
static HRESULT WINAPI kvp_GetTrustLevel( IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI kvp_get_Key( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_kvp( iface )->key, v ); }
static HRESULT WINAPI kvp_get_Value( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_kvp( iface )->value, v ); }
static const IKeyValuePair_HSTRING_HSTRINGVtbl kvp_vtbl =
{ kvp_QI, kvp_AddRef, kvp_Release, kvp_GetIids, kvp_GetRuntimeClassName, kvp_GetTrustLevel, kvp_get_Key, kvp_get_Value };

static HRESULT kvp_create( const WCHAR *k, const WCHAR *v, IKeyValuePair_HSTRING_HSTRING **out )
{
    struct hdr_kvp *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &kvp_vtbl;
    impl->ref = 1;
    http_make_hstring( k, &impl->key );
    http_make_hstring( v, &impl->value );
    *out = &impl->iface;
    return S_OK;
}

struct hdr_map_iter
{
    IIterator_IKeyValuePair_HSTRING_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    IKeyValuePair_HSTRING_HSTRING **items;
    UINT32 count;
    UINT32 index;
};
static inline struct hdr_map_iter *impl_from_miter( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{ return CONTAINING_RECORD( iface, struct hdr_map_iter, iface ); }
static HRESULT WINAPI miter_QI( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct hdr_map_iter *impl = impl_from_miter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI miter_AddRef( IIterator_IKeyValuePair_HSTRING_HSTRING *iface ) { return InterlockedIncrement( &impl_from_miter( iface )->ref ); }
static ULONG WINAPI miter_Release( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct hdr_map_iter *impl = impl_from_miter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IKeyValuePair_HSTRING_HSTRING_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI miter_GetIids( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_HSTRING }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI miter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<IKeyValuePair`2<String, String>>", name ); }
static HRESULT WINAPI miter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI miter_get_Current( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **v )
{
    struct hdr_map_iter *impl = impl_from_miter( iface );
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[impl->index];
    IKeyValuePair_HSTRING_HSTRING_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI miter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *v )
{ *v = impl_from_miter( iface )->index < impl_from_miter( iface )->count; return S_OK; }
static HRESULT WINAPI miter_MoveNext( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *v )
{
    struct hdr_map_iter *impl = impl_from_miter( iface );
    if (impl->index < impl->count) impl->index++;
    *v = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI miter_GetMany( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 cap,
        IKeyValuePair_HSTRING_HSTRING **items, UINT32 *actual )
{
    struct hdr_map_iter *impl = impl_from_miter( iface );
    UINT32 n = 0;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IKeyValuePair_HSTRING_HSTRING_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl miter_vtbl =
{
    miter_QI, miter_AddRef, miter_Release, miter_GetIids, miter_GetRuntimeClassName, miter_GetTrustLevel,
    miter_get_Current, miter_get_HasCurrent, miter_MoveNext, miter_GetMany,
};

struct hdr_map_view
{
    IMapView_HSTRING_HSTRING IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR **keys;
    WCHAR **vals;
    UINT32 count;
};
static inline struct hdr_map_view *impl_from_mview( IMapView_HSTRING_HSTRING *iface )
{ return CONTAINING_RECORD( iface, struct hdr_map_view, IMapView_iface ); }
static HRESULT WINAPI mview_QI( IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct hdr_map_view *impl = impl_from_mview( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IMapView_HSTRING_HSTRING ))
    { *out = &impl->IMapView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->IIterable_iface; IIterable_IKeyValuePair_HSTRING_HSTRING_AddRef( &impl->IIterable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IMapView_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mview_AddRef( IMapView_HSTRING_HSTRING *iface ) { return InterlockedIncrement( &impl_from_mview( iface )->ref ); }
static ULONG WINAPI mview_Release( IMapView_HSTRING_HSTRING *iface )
{
    struct hdr_map_view *impl = impl_from_mview( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) { free( impl->keys[i] ); free( impl->vals[i] ); }
        free( impl->keys ); free( impl->vals );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI mview_GetIids( IMapView_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IMapView_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI mview_GetRuntimeClassName( IMapView_HSTRING_HSTRING *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IMapView`2<String, String>", name ); }
static HRESULT WINAPI mview_GetTrustLevel( IMapView_HSTRING_HSTRING *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI mview_Lookup( IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *val )
{
    struct hdr_map_view *impl = impl_from_mview( iface );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    UINT32 i;
    if (!val) return E_POINTER;
    *val = NULL;
    for (i = 0; i < impl->count; i++)
        if (!_wcsicmp( impl->keys[i], k )) return http_make_hstring( impl->vals[i], val );
    return E_BOUNDS;
}
static HRESULT WINAPI mview_get_Size( IMapView_HSTRING_HSTRING *iface, unsigned int *size )
{ *size = impl_from_mview( iface )->count; return S_OK; }
static HRESULT WINAPI mview_HasKey( IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct hdr_map_view *impl = impl_from_mview( iface );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    UINT32 i;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
        if (!_wcsicmp( impl->keys[i], k )) { *found = TRUE; break; }
    return S_OK;
}
static HRESULT WINAPI mview_Split( IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first, IMapView_HSTRING_HSTRING **second )
{ *first = NULL; *second = NULL; return S_OK; }
static const IMapView_HSTRING_HSTRINGVtbl mview_vtbl =
{ mview_QI, mview_AddRef, mview_Release, mview_GetIids, mview_GetRuntimeClassName, mview_GetTrustLevel, mview_Lookup, mview_get_Size, mview_HasKey, mview_Split };

DEFINE_IINSPECTABLE_( mview_iter, IIterable_IKeyValuePair_HSTRING_HSTRING, struct hdr_map_view,
        impl_from_mview_iter, IIterable_iface, &impl->IMapView_iface )
static HRESULT WINAPI mview_iter_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface, IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct hdr_map_view *impl = impl_from_mview_iter( iface );
    struct hdr_map_iter *it;
    UINT32 i;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &miter_vtbl;
    it->ref = 1;
    if (impl->count)
    {
        it->items = malloc( impl->count * sizeof(*it->items) );
        if (it->items)
        {
            for (i = 0; i < impl->count; i++)
                kvp_create( impl->keys[i], impl->vals[i], &it->items[it->count++] );
        }
    }
    *first = &it->iface;
    return S_OK;
}
static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl mview_iter_vtbl =
{ mview_iter_QueryInterface, mview_iter_AddRef, mview_iter_Release, mview_iter_GetIids, mview_iter_GetRuntimeClassName, mview_iter_GetTrustLevel, mview_iter_First };

/* ======================== Unified Header Collection (Request / Response / Content) ======================== */

enum hdr_col_kind
{
    HDR_COL_REQUEST,
    HDR_COL_RESPONSE,
    HDR_COL_CONTENT,
};

struct hdr_collection
{
    IHttpRequestHeaderCollection IHttpRequestHeaderCollection_iface;
    IHttpResponseHeaderCollection IHttpResponseHeaderCollection_iface;
    IHttpContentHeaderCollection IHttpContentHeaderCollection_iface;
    IMap_HSTRING_HSTRING IMap_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;

    enum hdr_col_kind kind;
    struct list entries;

    /* Typed request properties */
    IHttpMediaTypeWithQualityHeaderValueCollection *accept;
    IHttpContentCodingWithQualityHeaderValueCollection *accept_encoding;
    IHttpLanguageRangeWithQualityHeaderValueCollection *accept_language;
    IHttpCredentialsHeaderValue *authorization;
    IHttpCacheDirectiveHeaderValueCollection *cache_control;
    IHttpConnectionOptionHeaderValueCollection *connection;
    IHttpCookiePairHeaderValueCollection *cookie;
    IReference_DateTime *date;
    IHttpExpectationHeaderValueCollection *expect;
    HSTRING from;
    IHostName *host;
    IReference_DateTime *if_modified_since;
    IReference_DateTime *if_unmodified_since;
    IReference_UINT32 *max_forwards;
    IHttpCredentialsHeaderValue *proxy_authorization;
    IUriRuntimeClass *referer;
    IHttpTransferCodingHeaderValueCollection *transfer_encoding;
    IHttpProductInfoHeaderValueCollection *user_agent;

    /* Typed response properties */
    IReference_TimeSpan *age;
    IHttpMethodHeaderValueCollection *allow;
    IUriRuntimeClass *location;
    IHttpChallengeHeaderValueCollection *proxy_authenticate;
    IHttpDateOrDeltaHeaderValue *retry_after;
    IHttpChallengeHeaderValueCollection *www_authenticate;

    /* Typed content properties */
    IHttpContentDispositionHeaderValue *content_disposition;
    IHttpContentCodingHeaderValueCollection *content_encoding;
    IHttpLanguageHeaderValueCollection *content_language;
    IReference_UINT64 *content_length;
    IUriRuntimeClass *content_location;
    IBuffer *content_md5;
    IHttpContentRangeHeaderValue *content_range;
    IHttpMediaTypeHeaderValue *content_type;
    IReference_DateTime *expires;
    IReference_DateTime *last_modified;
};

static inline struct hdr_collection *impl_from_req_hdr( IHttpRequestHeaderCollection *iface )
{ return CONTAINING_RECORD( iface, struct hdr_collection, IHttpRequestHeaderCollection_iface ); }

static struct hdr_kv_entry *hdr_find_locked( struct hdr_collection *impl, const WCHAR *name )
{
    struct hdr_kv_entry *e;
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry )
        if (!_wcsicmp( e->name, name )) return e;
    return NULL;
}

static HRESULT hdr_set_locked( struct hdr_collection *impl, const WCHAR *name, const WCHAR *value, boolean *replaced )
{
    struct hdr_kv_entry *e;
    if (!name || !*name) return E_INVALIDARG;
    e = hdr_find_locked( impl, name );
    if (e)
    {
        WCHAR *nv = _wcsdup( value ? value : L"" );
        if (!nv) return E_OUTOFMEMORY;
        free( e->value );
        e->value = nv;
        if (replaced) *replaced = TRUE;
        return S_OK;
    }
    e = calloc( 1, sizeof(*e) );
    if (!e) return E_OUTOFMEMORY;
    e->name = _wcsdup( name );
    e->value = _wcsdup( value ? value : L"" );
    if (!e->name || !e->value) { free( e->name ); free( e->value ); free( e ); return E_OUTOFMEMORY; }
    list_add_tail( &impl->entries, &e->entry );
    if (replaced) *replaced = FALSE;
    return S_OK;
}

static void hdr_remove_locked( struct hdr_collection *impl, const WCHAR *name )
{
    struct hdr_kv_entry *e = hdr_find_locked( impl, name );
    if (e) { list_remove( &e->entry ); free( e->name ); free( e->value ); free( e ); }
}

static HRESULT hdr_append_locked( struct hdr_collection *impl, const WCHAR *name, const WCHAR *value )
{
    struct hdr_kv_entry *e;
    if (!is_valid_token( name )) return E_INVALIDARG;
    e = hdr_find_locked( impl, name );
    if (e && value && *value)
    {
        size_t nlen = wcslen( e->value ) + 2 + wcslen( value ) + 1;
        WCHAR *nb = malloc( nlen * sizeof(WCHAR) );
        if (!nb) return E_OUTOFMEMORY;
        swprintf( nb, nlen, L"%s, %s", e->value, value );
        free( e->value );
        e->value = nb;
        return S_OK;
    }
    return hdr_set_locked( impl, name, value, NULL );
}

/* Sync typed objects into the raw header map before reading map / serializing */
static void hdr_sync_str_prop( struct hdr_collection *impl, const WCHAR *hdr_name, IInspectable *obj )
{
    IStringable *s = NULL;
    HSTRING hs = NULL;
    if (!obj) return;
    if (SUCCEEDED(IInspectable_QueryInterface( obj, &IID_IStringable, (void **)&s )))
    {
        if (SUCCEEDED(IStringable_ToString( s, &hs )) && hs && WindowsGetStringLen( hs ))
            hdr_set_locked( impl, hdr_name, WindowsGetStringRawBuffer( hs, NULL ), NULL );
        WindowsDeleteString( hs );
        IStringable_Release( s );
    }
}

static void hdr_sync_typed_to_map_locked( struct hdr_collection *impl )
{
    if (impl->kind == HDR_COL_REQUEST)
    {
        hdr_sync_str_prop( impl, L"Accept", (IInspectable *)impl->accept );
        hdr_sync_str_prop( impl, L"Accept-Encoding", (IInspectable *)impl->accept_encoding );
        hdr_sync_str_prop( impl, L"Accept-Language", (IInspectable *)impl->accept_language );
        hdr_sync_str_prop( impl, L"Authorization", (IInspectable *)impl->authorization );
        hdr_sync_str_prop( impl, L"Cache-Control", (IInspectable *)impl->cache_control );
        hdr_sync_str_prop( impl, L"Connection", (IInspectable *)impl->connection );
        hdr_sync_str_prop( impl, L"Cookie", (IInspectable *)impl->cookie );
        hdr_sync_str_prop( impl, L"Expect", (IInspectable *)impl->expect );
        hdr_sync_str_prop( impl, L"Proxy-Authorization", (IInspectable *)impl->proxy_authorization );
        hdr_sync_str_prop( impl, L"Transfer-Encoding", (IInspectable *)impl->transfer_encoding );
        hdr_sync_str_prop( impl, L"User-Agent", (IInspectable *)impl->user_agent );
        if (impl->from && WindowsGetStringLen( impl->from ))
            hdr_set_locked( impl, L"From", WindowsGetStringRawBuffer( impl->from, NULL ), NULL );
        if (impl->host)
        {
            HSTRING hn = NULL;
            if (SUCCEEDED(IHostName_get_RawName( impl->host, &hn )) && hn)
            {
                hdr_set_locked( impl, L"Host", WindowsGetStringRawBuffer( hn, NULL ), NULL );
                WindowsDeleteString( hn );
            }
        }
        if (impl->referer)
        {
            HSTRING hu = NULL;
            if (SUCCEEDED(IUriRuntimeClass_get_AbsoluteUri( impl->referer, &hu )) && hu)
            {
                hdr_set_locked( impl, L"Referer", WindowsGetStringRawBuffer( hu, NULL ), NULL );
                WindowsDeleteString( hu );
            }
        }
        if (impl->max_forwards)
        {
            UINT32 mf = 0; WCHAR tmp[32];
            IReference_UINT32_get_Value( impl->max_forwards, &mf );
            swprintf( tmp, ARRAY_SIZE(tmp), L"%u", mf );
            hdr_set_locked( impl, L"Max-Forwards", tmp, NULL );
        }
    }
    else if (impl->kind == HDR_COL_RESPONSE)
    {
        hdr_sync_str_prop( impl, L"Allow", (IInspectable *)impl->allow );
        hdr_sync_str_prop( impl, L"Cache-Control", (IInspectable *)impl->cache_control );
        hdr_sync_str_prop( impl, L"Connection", (IInspectable *)impl->connection );
        hdr_sync_str_prop( impl, L"Proxy-Authenticate", (IInspectable *)impl->proxy_authenticate );
        hdr_sync_str_prop( impl, L"Retry-After", (IInspectable *)impl->retry_after );
        hdr_sync_str_prop( impl, L"Transfer-Encoding", (IInspectable *)impl->transfer_encoding );
        hdr_sync_str_prop( impl, L"WWW-Authenticate", (IInspectable *)impl->www_authenticate );
        if (impl->location)
        {
            HSTRING hu = NULL;
            if (SUCCEEDED(IUriRuntimeClass_get_RawUri( impl->location, &hu )) && hu)
            {
                hdr_set_locked( impl, L"Location", WindowsGetStringRawBuffer( hu, NULL ), NULL );
                WindowsDeleteString( hu );
            }
        }
    }
    else if (impl->kind == HDR_COL_CONTENT)
    {
        hdr_sync_str_prop( impl, L"Content-Disposition", (IInspectable *)impl->content_disposition );
        hdr_sync_str_prop( impl, L"Content-Encoding", (IInspectable *)impl->content_encoding );
        hdr_sync_str_prop( impl, L"Content-Language", (IInspectable *)impl->content_language );
        hdr_sync_str_prop( impl, L"Content-Range", (IInspectable *)impl->content_range );
        hdr_sync_str_prop( impl, L"Content-Type", (IInspectable *)impl->content_type );
        if (impl->content_length)
        {
            UINT64 cl = 0; WCHAR tmp[32];
            IReference_UINT64_get_Value( impl->content_length, &cl );
            swprintf( tmp, ARRAY_SIZE(tmp), L"%llu", (unsigned long long)cl );
            hdr_set_locked( impl, L"Content-Length", tmp, NULL );
        }
        if (impl->content_location)
        {
            HSTRING hu = NULL;
            if (SUCCEEDED(IUriRuntimeClass_get_RawUri( impl->content_location, &hu )) && hu)
            {
                hdr_set_locked( impl, L"Content-Location", WindowsGetStringRawBuffer( hu, NULL ), NULL );
                WindowsDeleteString( hu );
            }
        }
    }
}

static HRESULT WINAPI hdr_col_QI( IHttpRequestHeaderCollection *iface, REFIID iid, void **out )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        if (impl->kind == HDR_COL_REQUEST) *out = &impl->IHttpRequestHeaderCollection_iface;
        else if (impl->kind == HDR_COL_RESPONSE) *out = &impl->IHttpResponseHeaderCollection_iface;
        else *out = &impl->IHttpContentHeaderCollection_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (impl->kind == HDR_COL_REQUEST && IsEqualGUID( iid, &IID_IHttpRequestHeaderCollection ))
    { *out = &impl->IHttpRequestHeaderCollection_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (impl->kind == HDR_COL_RESPONSE && IsEqualGUID( iid, &IID_IHttpResponseHeaderCollection ))
    { *out = &impl->IHttpResponseHeaderCollection_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (impl->kind == HDR_COL_CONTENT && IsEqualGUID( iid, &IID_IHttpContentHeaderCollection ))
    { *out = &impl->IHttpContentHeaderCollection_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMap_HSTRING_HSTRING ))
    { *out = &impl->IMap_iface; IMap_HSTRING_HSTRING_AddRef( &impl->IMap_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->IIterable_iface; IIterable_IKeyValuePair_HSTRING_HSTRING_AddRef( &impl->IIterable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpRequestHeaderCollection_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hdr_col_AddRef( IHttpRequestHeaderCollection *iface )
{
    return InterlockedIncrement( &impl_from_req_hdr( iface )->ref );
}

static ULONG WINAPI hdr_col_Release( IHttpRequestHeaderCollection *iface )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct hdr_kv_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct hdr_kv_entry, entry )
        {
            list_remove( &e->entry );
            free( e->name ); free( e->value ); free( e );
        }
        if (impl->accept) IHttpMediaTypeWithQualityHeaderValueCollection_Release( impl->accept );
        if (impl->accept_encoding) IHttpContentCodingWithQualityHeaderValueCollection_Release( impl->accept_encoding );
        if (impl->accept_language) IHttpLanguageRangeWithQualityHeaderValueCollection_Release( impl->accept_language );
        if (impl->authorization) IHttpCredentialsHeaderValue_Release( impl->authorization );
        if (impl->cache_control) IHttpCacheDirectiveHeaderValueCollection_Release( impl->cache_control );
        if (impl->connection) IHttpConnectionOptionHeaderValueCollection_Release( impl->connection );
        if (impl->cookie) IHttpCookiePairHeaderValueCollection_Release( impl->cookie );
        if (impl->date) IReference_DateTime_Release( impl->date );
        if (impl->expect) IHttpExpectationHeaderValueCollection_Release( impl->expect );
        WindowsDeleteString( impl->from );
        if (impl->host) IHostName_Release( impl->host );
        if (impl->if_modified_since) IReference_DateTime_Release( impl->if_modified_since );
        if (impl->if_unmodified_since) IReference_DateTime_Release( impl->if_unmodified_since );
        if (impl->max_forwards) IReference_UINT32_Release( impl->max_forwards );
        if (impl->proxy_authorization) IHttpCredentialsHeaderValue_Release( impl->proxy_authorization );
        if (impl->referer) IUriRuntimeClass_Release( impl->referer );
        if (impl->transfer_encoding) IHttpTransferCodingHeaderValueCollection_Release( impl->transfer_encoding );
        if (impl->user_agent) IHttpProductInfoHeaderValueCollection_Release( impl->user_agent );
        if (impl->age) IReference_TimeSpan_Release( impl->age );
        if (impl->allow) IHttpMethodHeaderValueCollection_Release( impl->allow );
        if (impl->location) IUriRuntimeClass_Release( impl->location );
        if (impl->proxy_authenticate) IHttpChallengeHeaderValueCollection_Release( impl->proxy_authenticate );
        if (impl->retry_after) IHttpDateOrDeltaHeaderValue_Release( impl->retry_after );
        if (impl->www_authenticate) IHttpChallengeHeaderValueCollection_Release( impl->www_authenticate );
        if (impl->content_disposition) IHttpContentDispositionHeaderValue_Release( impl->content_disposition );
        if (impl->content_encoding) IHttpContentCodingHeaderValueCollection_Release( impl->content_encoding );
        if (impl->content_language) IHttpLanguageHeaderValueCollection_Release( impl->content_language );
        if (impl->content_length) IReference_UINT64_Release( impl->content_length );
        if (impl->content_location) IUriRuntimeClass_Release( impl->content_location );
        if (impl->content_md5) IBuffer_Release( impl->content_md5 );
        if (impl->content_range) IHttpContentRangeHeaderValue_Release( impl->content_range );
        if (impl->content_type) IHttpMediaTypeHeaderValue_Release( impl->content_type );
        if (impl->expires) IReference_DateTime_Release( impl->expires );
        if (impl->last_modified) IReference_DateTime_Release( impl->last_modified );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI hdr_col_GetIids( IHttpRequestHeaderCollection *iface, ULONG *count, IID **iids )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    const IID primary = impl->kind == HDR_COL_REQUEST ? IID_IHttpRequestHeaderCollection :
                        impl->kind == HDR_COL_RESPONSE ? IID_IHttpResponseHeaderCollection :
                        IID_IHttpContentHeaderCollection;
    const IID list[] = { primary, IID_IMap_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI hdr_col_GetRuntimeClassName( IHttpRequestHeaderCollection *iface, HSTRING *name )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    const WCHAR *cls = impl->kind == HDR_COL_REQUEST ? RuntimeClass_Windows_Web_Http_Headers_HttpRequestHeaderCollection :
                       impl->kind == HDR_COL_RESPONSE ? RuntimeClass_Windows_Web_Http_Headers_HttpResponseHeaderCollection :
                       RuntimeClass_Windows_Web_Http_Headers_HttpContentHeaderCollection;
    return http_make_hstring( cls, name );
}

static HRESULT WINAPI hdr_col_GetTrustLevel( IHttpRequestHeaderCollection *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

/* Lazy getters for sub-collections */
static HRESULT WINAPI req_hdr_get_Accept( IHttpRequestHeaderCollection *iface, IHttpMediaTypeWithQualityHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->accept)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeWithQualityHeaderValueCollection, L", ",
                &IID_IHttpMediaTypeWithQualityHeaderValueCollection, &IID_IVector_HttpMediaTypeWithQualityHeaderValue,
                &IID_IVectorView_HttpMediaTypeWithQualityHeaderValue, &IID_IIterable_HttpMediaTypeWithQualityHeaderValue,
                &IID_IIterator_HttpMediaTypeWithQualityHeaderValue, FALSE, hdr_mtq_parse_item, (void **)&impl->accept );
    *v = impl->accept;
    if (*v) IHttpMediaTypeWithQualityHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_AcceptEncoding( IHttpRequestHeaderCollection *iface, IHttpContentCodingWithQualityHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->accept_encoding)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValueCollection, L", ",
                &IID_IHttpContentCodingWithQualityHeaderValueCollection, &IID_IVector_HttpContentCodingWithQualityHeaderValue,
                &IID_IVectorView_HttpContentCodingWithQualityHeaderValue, &IID_IIterable_HttpContentCodingWithQualityHeaderValue,
                &IID_IIterator_HttpContentCodingWithQualityHeaderValue, FALSE, hdr_ccq_parse_item, (void **)&impl->accept_encoding );
    *v = impl->accept_encoding;
    if (*v) IHttpContentCodingWithQualityHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_AcceptLanguage( IHttpRequestHeaderCollection *iface, IHttpLanguageRangeWithQualityHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->accept_language)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValueCollection, L", ",
                &IID_IHttpLanguageRangeWithQualityHeaderValueCollection, &IID_IVector_HttpLanguageRangeWithQualityHeaderValue,
                &IID_IVectorView_HttpLanguageRangeWithQualityHeaderValue, &IID_IIterable_HttpLanguageRangeWithQualityHeaderValue,
                &IID_IIterator_HttpLanguageRangeWithQualityHeaderValue, FALSE, hdr_lrq_parse_item, (void **)&impl->accept_language );
    *v = impl->accept_language;
    if (*v) IHttpLanguageRangeWithQualityHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_Authorization( IHttpRequestHeaderCollection *iface, IHttpCredentialsHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->authorization)
    {
        struct hdr_kv_entry *e = hdr_find_locked( impl, L"Authorization" );
        if (e) hdr_credentials_parse_str( e->value, &impl->authorization );
    }
    *v = impl->authorization;
    if (*v) IHttpCredentialsHeaderValue_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_Authorization( IHttpRequestHeaderCollection *iface, IHttpCredentialsHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IHttpCredentialsHeaderValue *old;
    EnterCriticalSection( &impl->cs );
    old = impl->authorization;
    impl->authorization = v;
    if (v) { IHttpCredentialsHeaderValue_AddRef( v ); hdr_sync_str_prop( impl, L"Authorization", (IInspectable *)v ); }
    else hdr_remove_locked( impl, L"Authorization" );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpCredentialsHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_CacheControl( IHttpRequestHeaderCollection *iface, IHttpCacheDirectiveHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->cache_control)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpCacheDirectiveHeaderValueCollection, L", ",
                &IID_IHttpCacheDirectiveHeaderValueCollection, &IID_IVector_HttpNameValueHeaderValue,
                &IID_IVectorView_HttpNameValueHeaderValue, &IID_IIterable_HttpNameValueHeaderValue,
                &IID_IIterator_HttpNameValueHeaderValue, TRUE, hdr_name_value_parse_str, (void **)&impl->cache_control );
    *v = impl->cache_control;
    if (*v) IHttpCacheDirectiveHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_Connection( IHttpRequestHeaderCollection *iface, IHttpConnectionOptionHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->connection)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpConnectionOptionHeaderValueCollection, L", ",
                &IID_IHttpConnectionOptionHeaderValueCollection, &IID_IVector_HttpConnectionOptionHeaderValue,
                &IID_IVectorView_HttpConnectionOptionHeaderValue, &IID_IIterable_HttpConnectionOptionHeaderValue,
                &IID_IIterator_HttpConnectionOptionHeaderValue, FALSE, hdr_conn_parse_item, (void **)&impl->connection );
    *v = impl->connection;
    if (*v) IHttpConnectionOptionHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_Cookie( IHttpRequestHeaderCollection *iface, IHttpCookiePairHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->cookie)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpCookiePairHeaderValueCollection, L"; ",
                &IID_IHttpCookiePairHeaderValueCollection, &IID_IVector_HttpCookiePairHeaderValue,
                &IID_IVectorView_HttpCookiePairHeaderValue, &IID_IIterable_HttpCookiePairHeaderValue,
                &IID_IIterator_HttpCookiePairHeaderValue, FALSE, hdr_cpair_parse_item, (void **)&impl->cookie );
    *v = impl->cookie;
    if (*v) IHttpCookiePairHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_Date( IHttpRequestHeaderCollection *iface, IReference_DateTime **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->date; if (*v) IReference_DateTime_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_Date( IHttpRequestHeaderCollection *iface, IReference_DateTime *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs ); old = impl->date; impl->date = v; if (v) IReference_DateTime_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_Expect( IHttpRequestHeaderCollection *iface, IHttpExpectationHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->expect)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpExpectationHeaderValueCollection, L", ",
                &IID_IHttpExpectationHeaderValueCollection, &IID_IVector_HttpExpectationHeaderValue,
                &IID_IVectorView_HttpExpectationHeaderValue, &IID_IIterable_HttpExpectationHeaderValue,
                &IID_IIterator_HttpExpectationHeaderValue, FALSE, hdr_expect_parse_item, (void **)&impl->expect );
    *v = impl->expect;
    if (*v) IHttpExpectationHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_From( IHttpRequestHeaderCollection *iface, HSTRING *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs ); hr = WindowsDuplicateString( impl->from, v ); LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_put_From( IHttpRequestHeaderCollection *iface, HSTRING v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HSTRING dup = NULL, old;
    if (v) WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs );
    old = impl->from; impl->from = dup;
    if (dup && WindowsGetStringLen( dup )) hdr_set_locked( impl, L"From", WindowsGetStringRawBuffer( dup, NULL ), NULL );
    else hdr_remove_locked( impl, L"From" );
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_Host( IHttpRequestHeaderCollection *iface, IHostName **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->host; if (*v) IHostName_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_Host( IHttpRequestHeaderCollection *iface, IHostName *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IHostName *old;
    EnterCriticalSection( &impl->cs ); old = impl->host; impl->host = v; if (v) IHostName_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IHostName_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_IfModifiedSince( IHttpRequestHeaderCollection *iface, IReference_DateTime **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->if_modified_since; if (*v) IReference_DateTime_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_IfModifiedSince( IHttpRequestHeaderCollection *iface, IReference_DateTime *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs ); old = impl->if_modified_since; impl->if_modified_since = v; if (v) IReference_DateTime_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_IfUnmodifiedSince( IHttpRequestHeaderCollection *iface, IReference_DateTime **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->if_unmodified_since; if (*v) IReference_DateTime_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_IfUnmodifiedSince( IHttpRequestHeaderCollection *iface, IReference_DateTime *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs ); old = impl->if_unmodified_since; impl->if_unmodified_since = v; if (v) IReference_DateTime_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_MaxForwards( IHttpRequestHeaderCollection *iface, IReference_UINT32 **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->max_forwards; if (*v) IReference_UINT32_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_MaxForwards( IHttpRequestHeaderCollection *iface, IReference_UINT32 *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IReference_UINT32 *old;
    EnterCriticalSection( &impl->cs ); old = impl->max_forwards; impl->max_forwards = v; if (v) IReference_UINT32_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_UINT32_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_ProxyAuthorization( IHttpRequestHeaderCollection *iface, IHttpCredentialsHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->proxy_authorization; if (*v) IHttpCredentialsHeaderValue_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_ProxyAuthorization( IHttpRequestHeaderCollection *iface, IHttpCredentialsHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IHttpCredentialsHeaderValue *old;
    EnterCriticalSection( &impl->cs ); old = impl->proxy_authorization; impl->proxy_authorization = v; if (v) IHttpCredentialsHeaderValue_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IHttpCredentialsHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_Referer( IHttpRequestHeaderCollection *iface, IUriRuntimeClass **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->referer; if (*v) IUriRuntimeClass_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_hdr_put_Referer( IHttpRequestHeaderCollection *iface, IUriRuntimeClass *v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    IUriRuntimeClass *old;
    EnterCriticalSection( &impl->cs ); old = impl->referer; impl->referer = v; if (v) IUriRuntimeClass_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_hdr_get_TransferEncoding( IHttpRequestHeaderCollection *iface, IHttpTransferCodingHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->transfer_encoding)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpTransferCodingHeaderValueCollection, L", ",
                &IID_IHttpTransferCodingHeaderValueCollection, &IID_IVector_HttpTransferCodingHeaderValue,
                &IID_IVectorView_HttpTransferCodingHeaderValue, &IID_IIterable_HttpTransferCodingHeaderValue,
                &IID_IIterator_HttpTransferCodingHeaderValue, FALSE, hdr_tc_parse_item, (void **)&impl->transfer_encoding );
    *v = impl->transfer_encoding;
    if (*v) IHttpTransferCodingHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_get_UserAgent( IHttpRequestHeaderCollection *iface, IHttpProductInfoHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr = S_OK;
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (!impl->user_agent)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpProductInfoHeaderValueCollection, L" ",
                &IID_IHttpProductInfoHeaderValueCollection, &IID_IVector_HttpProductInfoHeaderValue,
                &IID_IVectorView_HttpProductInfoHeaderValue, &IID_IIterable_HttpProductInfoHeaderValue,
                &IID_IIterator_HttpProductInfoHeaderValue, FALSE, hdr_product_info_parse_str, (void **)&impl->user_agent );
    *v = impl->user_agent;
    if (*v) IHttpProductInfoHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_Append( IHttpRequestHeaderCollection *iface, HSTRING name, HSTRING val )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = hdr_append_locked( impl, WindowsGetStringRawBuffer( name, NULL ), WindowsGetStringRawBuffer( val, NULL ) );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req_hdr_TryAppendWithoutValidation( IHttpRequestHeaderCollection *iface, HSTRING name, HSTRING val, boolean *ok )
{
    struct hdr_collection *impl = impl_from_req_hdr( iface );
    HRESULT hr;
    if (!ok) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = hdr_append_locked( impl, WindowsGetStringRawBuffer( name, NULL ), WindowsGetStringRawBuffer( val, NULL ) );
    LeaveCriticalSection( &impl->cs );
    *ok = SUCCEEDED(hr);
    return S_OK;
}

static const IHttpRequestHeaderCollectionVtbl req_hdr_vtbl =
{
    hdr_col_QI, hdr_col_AddRef, hdr_col_Release, hdr_col_GetIids, hdr_col_GetRuntimeClassName, hdr_col_GetTrustLevel,
    req_hdr_get_Accept, req_hdr_get_AcceptEncoding, req_hdr_get_AcceptLanguage,
    req_hdr_get_Authorization, req_hdr_put_Authorization, req_hdr_get_CacheControl,
    req_hdr_get_Connection, req_hdr_get_Cookie, req_hdr_get_Date, req_hdr_put_Date,
    req_hdr_get_Expect, req_hdr_get_From, req_hdr_put_From, req_hdr_get_Host, req_hdr_put_Host,
    req_hdr_get_IfModifiedSince, req_hdr_put_IfModifiedSince, req_hdr_get_IfUnmodifiedSince, req_hdr_put_IfUnmodifiedSince,
    req_hdr_get_MaxForwards, req_hdr_put_MaxForwards, req_hdr_get_ProxyAuthorization, req_hdr_put_ProxyAuthorization,
    req_hdr_get_Referer, req_hdr_put_Referer, req_hdr_get_TransferEncoding, req_hdr_get_UserAgent,
    req_hdr_Append, req_hdr_TryAppendWithoutValidation,
};

/* Response header collection interface */
DEFINE_IINSPECTABLE( resp_hdr, IHttpResponseHeaderCollection, struct hdr_collection, IHttpRequestHeaderCollection_iface )
static HRESULT WINAPI resp_hdr_get_Age( IHttpResponseHeaderCollection *iface, IReference_TimeSpan **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->age; if (*v) IReference_TimeSpan_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_put_Age( IHttpResponseHeaderCollection *iface, IReference_TimeSpan *v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    IReference_TimeSpan *old;
    EnterCriticalSection( &impl->cs ); old = impl->age; impl->age = v; if (v) IReference_TimeSpan_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_TimeSpan_Release( old );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_get_Allow( IHttpResponseHeaderCollection *iface, IHttpMethodHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    HRESULT hr = S_OK;
    EnterCriticalSection( &impl->cs );
    if (!impl->allow)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpMethodHeaderValueCollection, L", ",
                &IID_IHttpMethodHeaderValueCollection, &IID_IVector_HttpMethod, &IID_IVectorView_HttpMethod,
                &IID_IIterable_HttpMethod, &IID_IIterator_HttpMethod, FALSE, hdr_method_parse_item, (void **)&impl->allow );
    *v = impl->allow;
    if (*v) IHttpMethodHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI resp_hdr_get_CacheControl( IHttpResponseHeaderCollection *iface, IHttpCacheDirectiveHeaderValueCollection **v )
{ return req_hdr_get_CacheControl( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, v ); }
static HRESULT WINAPI resp_hdr_get_Connection( IHttpResponseHeaderCollection *iface, IHttpConnectionOptionHeaderValueCollection **v )
{ return req_hdr_get_Connection( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, v ); }
static HRESULT WINAPI resp_hdr_get_Date( IHttpResponseHeaderCollection *iface, IReference_DateTime **v )
{ return req_hdr_get_Date( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, v ); }
static HRESULT WINAPI resp_hdr_put_Date( IHttpResponseHeaderCollection *iface, IReference_DateTime *v )
{ return req_hdr_put_Date( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, v ); }
static HRESULT WINAPI resp_hdr_get_Location( IHttpResponseHeaderCollection *iface, IUriRuntimeClass **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->location; if (*v) IUriRuntimeClass_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_put_Location( IHttpResponseHeaderCollection *iface, IUriRuntimeClass *v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    IUriRuntimeClass *old;
    EnterCriticalSection( &impl->cs ); old = impl->location; impl->location = v; if (v) IUriRuntimeClass_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_get_ProxyAuthenticate( IHttpResponseHeaderCollection *iface, IHttpChallengeHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    HRESULT hr = S_OK;
    EnterCriticalSection( &impl->cs );
    if (!impl->proxy_authenticate)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpChallengeHeaderValueCollection, L", ",
                &IID_IHttpChallengeHeaderValueCollection, &IID_IVector_HttpChallengeHeaderValue,
                &IID_IVectorView_HttpChallengeHeaderValue, &IID_IIterable_HttpChallengeHeaderValue,
                &IID_IIterator_HttpChallengeHeaderValue, FALSE, hdr_challenge_parse_item, (void **)&impl->proxy_authenticate );
    *v = impl->proxy_authenticate;
    if (*v) IHttpChallengeHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI resp_hdr_get_RetryAfter( IHttpResponseHeaderCollection *iface, IHttpDateOrDeltaHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->retry_after; if (*v) IHttpDateOrDeltaHeaderValue_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_put_RetryAfter( IHttpResponseHeaderCollection *iface, IHttpDateOrDeltaHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    IHttpDateOrDeltaHeaderValue *old;
    EnterCriticalSection( &impl->cs ); old = impl->retry_after; impl->retry_after = v; if (v) IHttpDateOrDeltaHeaderValue_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IHttpDateOrDeltaHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI resp_hdr_get_TransferEncoding( IHttpResponseHeaderCollection *iface, IHttpTransferCodingHeaderValueCollection **v )
{ return req_hdr_get_TransferEncoding( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, v ); }
static HRESULT WINAPI resp_hdr_get_WwwAuthenticate( IHttpResponseHeaderCollection *iface, IHttpChallengeHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_IHttpResponseHeaderCollection( iface );
    HRESULT hr = S_OK;
    EnterCriticalSection( &impl->cs );
    if (!impl->www_authenticate)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpChallengeHeaderValueCollection, L", ",
                &IID_IHttpChallengeHeaderValueCollection, &IID_IVector_HttpChallengeHeaderValue,
                &IID_IVectorView_HttpChallengeHeaderValue, &IID_IIterable_HttpChallengeHeaderValue,
                &IID_IIterator_HttpChallengeHeaderValue, FALSE, hdr_challenge_parse_item, (void **)&impl->www_authenticate );
    *v = impl->www_authenticate;
    if (*v) IHttpChallengeHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI resp_hdr_Append( IHttpResponseHeaderCollection *iface, HSTRING name, HSTRING val )
{ return req_hdr_Append( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, name, val ); }
static HRESULT WINAPI resp_hdr_TryAppendWithoutValidation( IHttpResponseHeaderCollection *iface, HSTRING name, HSTRING val, boolean *ok )
{ return req_hdr_TryAppendWithoutValidation( &impl_from_IHttpResponseHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, name, val, ok ); }

static const IHttpResponseHeaderCollectionVtbl resp_hdr_vtbl =
{
    resp_hdr_QueryInterface, resp_hdr_AddRef, resp_hdr_Release,
    resp_hdr_GetIids, resp_hdr_GetRuntimeClassName, resp_hdr_GetTrustLevel,
    resp_hdr_get_Age, resp_hdr_put_Age, resp_hdr_get_Allow, resp_hdr_get_CacheControl,
    resp_hdr_get_Connection, resp_hdr_get_Date, resp_hdr_put_Date, resp_hdr_get_Location,
    resp_hdr_put_Location, resp_hdr_get_ProxyAuthenticate, resp_hdr_get_RetryAfter,
    resp_hdr_put_RetryAfter, resp_hdr_get_TransferEncoding, resp_hdr_get_WwwAuthenticate,
    resp_hdr_Append, resp_hdr_TryAppendWithoutValidation,
};

/* Content header collection interface */
DEFINE_IINSPECTABLE( cont_hdr, IHttpContentHeaderCollection, struct hdr_collection, IHttpRequestHeaderCollection_iface )
static HRESULT WINAPI cont_hdr_get_ContentDisposition( IHttpContentHeaderCollection *iface, IHttpContentDispositionHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->content_disposition; if (*v) IHttpContentDispositionHeaderValue_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentDisposition( IHttpContentHeaderCollection *iface, IHttpContentDispositionHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IHttpContentDispositionHeaderValue *old;
    EnterCriticalSection( &impl->cs );
    old = impl->content_disposition; impl->content_disposition = v;
    if (v) { IHttpContentDispositionHeaderValue_AddRef( v ); hdr_sync_str_prop( impl, L"Content-Disposition", (IInspectable *)v ); }
    else hdr_remove_locked( impl, L"Content-Disposition" );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpContentDispositionHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_ContentEncoding( IHttpContentHeaderCollection *iface, IHttpContentCodingHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    HRESULT hr = S_OK;
    EnterCriticalSection( &impl->cs );
    if (!impl->content_encoding)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingHeaderValueCollection, L", ",
                &IID_IHttpContentCodingHeaderValueCollection, &IID_IVector_HttpContentCodingHeaderValue,
                &IID_IVectorView_HttpContentCodingHeaderValue, &IID_IIterable_HttpContentCodingHeaderValue,
                &IID_IIterator_HttpContentCodingHeaderValue, FALSE, hdr_ccoding_parse_item, (void **)&impl->content_encoding );
    *v = impl->content_encoding;
    if (*v) IHttpContentCodingHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI cont_hdr_get_ContentLanguage( IHttpContentHeaderCollection *iface, IHttpLanguageHeaderValueCollection **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    HRESULT hr = S_OK;
    EnterCriticalSection( &impl->cs );
    if (!impl->content_language)
        hr = hdr_vec_create( RuntimeClass_Windows_Web_Http_Headers_HttpLanguageHeaderValueCollection, L", ",
                &IID_IHttpLanguageHeaderValueCollection, &IID_IVector_Language, &IID_IVectorView_Language,
                &IID_IIterable_Language, &IID_IIterator_Language, FALSE, NULL, (void **)&impl->content_language );
    *v = impl->content_language;
    if (*v) IHttpLanguageHeaderValueCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI cont_hdr_get_ContentLength( IHttpContentHeaderCollection *iface, IReference_UINT64 **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs );
    if (!impl->content_length)
    {
        struct hdr_kv_entry *e = hdr_find_locked( impl, L"Content-Length" );
        if (e && e->value && *e->value)
            http_iref_uint64_create( wcstoull( e->value, NULL, 10 ), &impl->content_length );
    }
    *v = impl->content_length;
    if (*v) IReference_UINT64_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentLength( IHttpContentHeaderCollection *iface, IReference_UINT64 *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IReference_UINT64 *old;
    EnterCriticalSection( &impl->cs );
    old = impl->content_length; impl->content_length = v;
    if (v)
    {
        UINT64 n = 0; WCHAR tmp[32];
        IReference_UINT64_AddRef( v );
        IReference_UINT64_get_Value( v, &n );
        swprintf( tmp, ARRAY_SIZE(tmp), L"%llu", (unsigned long long)n );
        hdr_set_locked( impl, L"Content-Length", tmp, NULL );
    }
    else hdr_remove_locked( impl, L"Content-Length" );
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_UINT64_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_ContentLocation( IHttpContentHeaderCollection *iface, IUriRuntimeClass **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->content_location; if (*v) IUriRuntimeClass_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentLocation( IHttpContentHeaderCollection *iface, IUriRuntimeClass *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IUriRuntimeClass *old;
    EnterCriticalSection( &impl->cs ); old = impl->content_location; impl->content_location = v; if (v) IUriRuntimeClass_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_ContentMD5( IHttpContentHeaderCollection *iface, IBuffer **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->content_md5; if (*v) IBuffer_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentMD5( IHttpContentHeaderCollection *iface, IBuffer *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IBuffer *old;
    EnterCriticalSection( &impl->cs ); old = impl->content_md5; impl->content_md5 = v; if (v) IBuffer_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IBuffer_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_ContentRange( IHttpContentHeaderCollection *iface, IHttpContentRangeHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->content_range; if (*v) IHttpContentRangeHeaderValue_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentRange( IHttpContentHeaderCollection *iface, IHttpContentRangeHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IHttpContentRangeHeaderValue *old;
    EnterCriticalSection( &impl->cs ); old = impl->content_range; impl->content_range = v; if (v) IHttpContentRangeHeaderValue_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IHttpContentRangeHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_ContentType( IHttpContentHeaderCollection *iface, IHttpMediaTypeHeaderValue **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs );
    if (!impl->content_type)
    {
        struct hdr_kv_entry *e = hdr_find_locked( impl, L"Content-Type" );
        if (e && e->value && *e->value)
            hdr_media_type_parse_common( e->value, FALSE, (void **)&impl->content_type );
    }
    *v = impl->content_type;
    if (*v) IHttpMediaTypeHeaderValue_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_ContentType( IHttpContentHeaderCollection *iface, IHttpMediaTypeHeaderValue *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IHttpMediaTypeHeaderValue *old;
    EnterCriticalSection( &impl->cs );
    old = impl->content_type; impl->content_type = v;
    if (v) { IHttpMediaTypeHeaderValue_AddRef( v ); hdr_sync_str_prop( impl, L"Content-Type", (IInspectable *)v ); }
    else hdr_remove_locked( impl, L"Content-Type" );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpMediaTypeHeaderValue_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_Expires( IHttpContentHeaderCollection *iface, IReference_DateTime **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->expires; if (*v) IReference_DateTime_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_Expires( IHttpContentHeaderCollection *iface, IReference_DateTime *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs ); old = impl->expires; impl->expires = v; if (v) IReference_DateTime_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_get_LastModified( IHttpContentHeaderCollection *iface, IReference_DateTime **v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->last_modified; if (*v) IReference_DateTime_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_put_LastModified( IHttpContentHeaderCollection *iface, IReference_DateTime *v )
{
    struct hdr_collection *impl = impl_from_IHttpContentHeaderCollection( iface );
    IReference_DateTime *old;
    EnterCriticalSection( &impl->cs ); old = impl->last_modified; impl->last_modified = v; if (v) IReference_DateTime_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IReference_DateTime_Release( old );
    return S_OK;
}
static HRESULT WINAPI cont_hdr_Append( IHttpContentHeaderCollection *iface, HSTRING name, HSTRING val )
{ return req_hdr_Append( &impl_from_IHttpContentHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, name, val ); }
static HRESULT WINAPI cont_hdr_TryAppendWithoutValidation( IHttpContentHeaderCollection *iface, HSTRING name, HSTRING val, boolean *ok )
{ return req_hdr_TryAppendWithoutValidation( &impl_from_IHttpContentHeaderCollection( iface )->IHttpRequestHeaderCollection_iface, name, val, ok ); }

static const IHttpContentHeaderCollectionVtbl cont_hdr_vtbl =
{
    cont_hdr_QueryInterface, cont_hdr_AddRef, cont_hdr_Release,
    cont_hdr_GetIids, cont_hdr_GetRuntimeClassName, cont_hdr_GetTrustLevel,
    cont_hdr_get_ContentDisposition, cont_hdr_put_ContentDisposition,
    cont_hdr_get_ContentEncoding, cont_hdr_get_ContentLanguage,
    cont_hdr_get_ContentLength, cont_hdr_put_ContentLength,
    cont_hdr_get_ContentLocation, cont_hdr_put_ContentLocation,
    cont_hdr_get_ContentMD5, cont_hdr_put_ContentMD5,
    cont_hdr_get_ContentRange, cont_hdr_put_ContentRange,
    cont_hdr_get_ContentType, cont_hdr_put_ContentType,
    cont_hdr_get_Expires, cont_hdr_put_Expires,
    cont_hdr_get_LastModified, cont_hdr_put_LastModified,
    cont_hdr_Append, cont_hdr_TryAppendWithoutValidation,
};

/* IMap<HSTRING, HSTRING> on hdr_collection */
DEFINE_IINSPECTABLE_( hdr_map, IMap_HSTRING_HSTRING, struct hdr_collection,
        impl_from_hdr_map, IMap_iface, &impl->IHttpRequestHeaderCollection_iface )

static HRESULT WINAPI hdr_map_Lookup( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *val )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    struct hdr_kv_entry *e;
    HRESULT hr = E_BOUNDS;
    if (!val) return E_POINTER;
    *val = NULL;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    e = hdr_find_locked( impl, WindowsGetStringRawBuffer( key, NULL ) );
    if (e) hr = http_make_hstring( e->value, val );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI hdr_map_get_Size( IMap_HSTRING_HSTRING *iface, unsigned int *size )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    struct hdr_kv_entry *e;
    unsigned int n = 0;
    if (!size) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry ) n++;
    LeaveCriticalSection( &impl->cs );
    *size = n;
    return S_OK;
}
static HRESULT WINAPI hdr_map_HasKey( IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    if (!found) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    *found = hdr_find_locked( impl, WindowsGetStringRawBuffer( key, NULL ) ) != NULL;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hdr_map_GetView( IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **view )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    struct hdr_map_view *v;
    struct hdr_kv_entry *e;
    UINT32 count = 0;
    if (!view) return E_POINTER;
    if (!(v = calloc( 1, sizeof(*v) ))) return E_OUTOFMEMORY;
    v->IMapView_iface.lpVtbl = &mview_vtbl;
    v->IIterable_iface.lpVtbl = &mview_iter_vtbl;
    v->ref = 1;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry ) count++;
    if (count)
    {
        v->keys = malloc( count * sizeof(*v->keys) );
        v->vals = malloc( count * sizeof(*v->vals) );
        if (v->keys && v->vals)
        {
            LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry )
            {
                v->keys[v->count] = _wcsdup( e->name );
                v->vals[v->count] = _wcsdup( e->value );
                v->count++;
            }
        }
    }
    LeaveCriticalSection( &impl->cs );
    *view = &v->IMapView_iface;
    return S_OK;
}
static HRESULT WINAPI hdr_map_Insert( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING val, boolean *replaced )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    const WCHAR *v = WindowsGetStringRawBuffer( val, NULL );
    HRESULT hr;
    if (!is_valid_token( k )) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = hdr_set_locked( impl, k, v, replaced );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI hdr_map_Remove( IMap_HSTRING_HSTRING *iface, HSTRING key )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    struct hdr_kv_entry *e;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    e = hdr_find_locked( impl, k );
    if (!e) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    list_remove( &e->entry );
    free( e->name ); free( e->value ); free( e );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI hdr_map_Clear( IMap_HSTRING_HSTRING *iface )
{
    struct hdr_collection *impl = impl_from_hdr_map( iface );
    struct hdr_kv_entry *e, *next;
    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct hdr_kv_entry, entry )
    {
        list_remove( &e->entry );
        free( e->name ); free( e->value ); free( e );
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IMap_HSTRING_HSTRINGVtbl hdr_map_vtbl =
{
    hdr_map_QueryInterface, hdr_map_AddRef, hdr_map_Release,
    hdr_map_GetIids, hdr_map_GetRuntimeClassName, hdr_map_GetTrustLevel,
    hdr_map_Lookup, hdr_map_get_Size, hdr_map_HasKey, hdr_map_GetView,
    hdr_map_Insert, hdr_map_Remove, hdr_map_Clear,
};

DEFINE_IINSPECTABLE_( hdr_iter, IIterable_IKeyValuePair_HSTRING_HSTRING, struct hdr_collection,
        impl_from_hdr_iter, IIterable_iface, &impl->IHttpRequestHeaderCollection_iface )
static HRESULT WINAPI hdr_iter_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
        IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct hdr_collection *impl = impl_from_hdr_iter( iface );
    struct hdr_map_iter *it;
    struct hdr_kv_entry *e;
    UINT32 count = 0;
    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &miter_vtbl;
    it->ref = 1;
    EnterCriticalSection( &impl->cs );
    hdr_sync_typed_to_map_locked( impl );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry ) count++;
    if (count)
    {
        it->items = malloc( count * sizeof(*it->items) );
        if (it->items)
        {
            LIST_FOR_EACH_ENTRY( e, &impl->entries, struct hdr_kv_entry, entry )
                kvp_create( e->name, e->value, &it->items[it->count++] );
        }
    }
    LeaveCriticalSection( &impl->cs );
    *first = &it->iface;
    return S_OK;
}
static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl hdr_iter_vtbl =
{
    hdr_iter_QueryInterface, hdr_iter_AddRef, hdr_iter_Release,
    hdr_iter_GetIids, hdr_iter_GetRuntimeClassName, hdr_iter_GetTrustLevel, hdr_iter_First,
};

DEFINE_IINSPECTABLE_( hdr_str, IStringable, struct hdr_collection,
        impl_from_hdr_str, IStringable_iface, &impl->IHttpRequestHeaderCollection_iface )
static HRESULT WINAPI hdr_str_ToString( IStringable *iface, HSTRING *out )
{
    struct hdr_collection *impl = impl_from_hdr_str( iface );
    WCHAR *raw = NULL;
    HRESULT hr = http_headers_serialize_raw( (IInspectable *)&impl->IHttpRequestHeaderCollection_iface, &raw );
    if (SUCCEEDED(hr)) hr = http_make_hstring( raw ? raw : L"", out );
    free( raw );
    return hr;
}
static const IStringableVtbl hdr_str_vtbl =
{
    hdr_str_QueryInterface, hdr_str_AddRef, hdr_str_Release,
    hdr_str_GetIids, hdr_str_GetRuntimeClassName, hdr_str_GetTrustLevel, hdr_str_ToString,
};

static HRESULT hdr_collection_alloc( enum hdr_col_kind kind, struct hdr_collection **out )
{
    struct hdr_collection *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IHttpRequestHeaderCollection_iface.lpVtbl = &req_hdr_vtbl;
    impl->IHttpResponseHeaderCollection_iface.lpVtbl = &resp_hdr_vtbl;
    impl->IHttpContentHeaderCollection_iface.lpVtbl = &cont_hdr_vtbl;
    impl->IMap_iface.lpVtbl = &hdr_map_vtbl;
    impl->IIterable_iface.lpVtbl = &hdr_iter_vtbl;
    impl->IStringable_iface.lpVtbl = &hdr_str_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->entries );
    *out = impl;
    return S_OK;
}

HRESULT http_request_headers_create( IHttpRequestHeaderCollection **out )
{
    struct hdr_collection *impl;
    HRESULT hr = hdr_collection_alloc( HDR_COL_REQUEST, &impl );
    if (SUCCEEDED(hr)) *out = &impl->IHttpRequestHeaderCollection_iface;
    return hr;
}

HRESULT http_response_headers_create( IHttpResponseHeaderCollection **out )
{
    struct hdr_collection *impl;
    HRESULT hr = hdr_collection_alloc( HDR_COL_RESPONSE, &impl );
    if (SUCCEEDED(hr)) *out = &impl->IHttpResponseHeaderCollection_iface;
    return hr;
}

HRESULT http_content_headers_create( IHttpContentHeaderCollection **out )
{
    struct hdr_collection *impl;
    HRESULT hr = hdr_collection_alloc( HDR_COL_CONTENT, &impl );
    if (SUCCEEDED(hr)) *out = &impl->IHttpContentHeaderCollection_iface;
    return hr;
}

HRESULT http_headers_serialize_raw( IInspectable *headers, WCHAR **out )
{
    IMap_HSTRING_HSTRING *map = NULL;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iterable = NULL;
    IIterator_IKeyValuePair_HSTRING_HSTRING *it = NULL;
    WCHAR *buf = NULL;
    size_t len = 0, cap = 0;
    boolean has = FALSE;
    HRESULT hr;

    *out = NULL;
    if (!headers) return S_OK;
    if (FAILED(hr = IInspectable_QueryInterface( headers, &IID_IMap_HSTRING_HSTRING, (void **)&map ))) return hr;
    if (SUCCEEDED(hr = IMap_HSTRING_HSTRING_QueryInterface( map, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable )))
    {
        if (SUCCEEDED(hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First( iterable, &it )))
        {
            while (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent( it, &has )) && has)
            {
                IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
                if (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current( it, &kvp )) && kvp)
                {
                    HSTRING k = NULL, v = NULL;
                    IKeyValuePair_HSTRING_HSTRING_get_Key( kvp, &k );
                    IKeyValuePair_HSTRING_HSTRING_get_Value( kvp, &v );
                    if (k && WindowsGetStringLen( k ))
                    {
                        wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( k, NULL ) );
                        wbuf_append( &buf, &len, &cap, L": " );
                        wbuf_append( &buf, &len, &cap, WindowsGetStringRawBuffer( v, NULL ) );
                        wbuf_append( &buf, &len, &cap, L"\r\n" );
                    }
                    WindowsDeleteString( k ); WindowsDeleteString( v );
                    IKeyValuePair_HSTRING_HSTRING_Release( kvp );
                }
                IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext( it, &has );
            }
            IIterator_IKeyValuePair_HSTRING_HSTRING_Release( it );
        }
        IIterable_IKeyValuePair_HSTRING_HSTRING_Release( iterable );
    }
    IMap_HSTRING_HSTRING_Release( map );
    *out = buf;
    return hr;
}

HRESULT http_headers_merge_defaults( IHttpRequestHeaderCollection *dst, IHttpRequestHeaderCollection *defaults )
{
    IMap_HSTRING_HSTRING *dst_map = NULL;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iterable = NULL;
    IIterator_IKeyValuePair_HSTRING_HSTRING *it = NULL;
    boolean has = FALSE;

    if (!dst || !defaults) return S_OK;
    if (FAILED(IHttpRequestHeaderCollection_QueryInterface( dst, &IID_IMap_HSTRING_HSTRING, (void **)&dst_map ))) return S_OK;
    if (SUCCEEDED(IHttpRequestHeaderCollection_QueryInterface( defaults, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable )))
    {
        if (SUCCEEDED(IIterable_IKeyValuePair_HSTRING_HSTRING_First( iterable, &it )))
        {
            while (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent( it, &has )) && has)
            {
                IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
                if (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current( it, &kvp )) && kvp)
                {
                    HSTRING k = NULL, v = NULL;
                    boolean exists = FALSE, rep = FALSE;
                    IKeyValuePair_HSTRING_HSTRING_get_Key( kvp, &k );
                    IKeyValuePair_HSTRING_HSTRING_get_Value( kvp, &v );
                    if (k && SUCCEEDED(IMap_HSTRING_HSTRING_HasKey( dst_map, k, &exists )) && !exists)
                        IMap_HSTRING_HSTRING_Insert( dst_map, k, v, &rep );
                    WindowsDeleteString( k ); WindowsDeleteString( v );
                    IKeyValuePair_HSTRING_HSTRING_Release( kvp );
                }
                IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext( it, &has );
            }
            IIterator_IKeyValuePair_HSTRING_HSTRING_Release( it );
        }
        IIterable_IKeyValuePair_HSTRING_HSTRING_Release( iterable );
    }
    IMap_HSTRING_HSTRING_Release( dst_map );
    return S_OK;
}

/* ======================== Header Activation Factories & Statics ======================== */

/* HttpContentHeaderCollection default factory */
static HRESULT WINAPI chc_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI chc_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI chc_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI chc_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IActivationFactory }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI chc_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpContentHeaderCollection, name ); }
static HRESULT WINAPI chc_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI chc_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    IHttpContentHeaderCollection *c = NULL;
    HRESULT hr = http_content_headers_create( &c );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)c;
    return hr;
}
static const IActivationFactoryVtbl chc_af_vtbl =
{ chc_af_QI, chc_af_AddRef, chc_af_Release, chc_af_GetIids, chc_af_GetRuntimeClassName, chc_af_GetTrustLevel, chc_af_ActivateInstance };
static IActivationFactory chc_af_singleton = { &chc_af_vtbl };
IActivationFactory *http_content_header_collection_factory = &chc_af_singleton;

/* Helper macro for Factory+Statics activation factories */
#define DEFINE_HDR_AF( pfx, factory_type, factory_iid, statics_type, statics_iid, class_str ) \
struct pfx##_af \
{ \
    IActivationFactory IActivationFactory_iface; \
    factory_type fac_iface; \
    statics_type sta_iface; \
}; \
static inline struct pfx##_af *impl_from_##pfx##_af( IActivationFactory *iface ) \
{ return CONTAINING_RECORD( iface, struct pfx##_af, IActivationFactory_iface ); } \
static HRESULT WINAPI pfx##_af_QI( IActivationFactory *iface, REFIID iid, void **out ) \
{ \
    struct pfx##_af *impl = impl_from_##pfx##_af( iface ); \
    if (!out) return E_POINTER; \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) \
    { *out = &impl->IActivationFactory_iface; return S_OK; } \
    if (IsEqualGUID( iid, &factory_iid )) \
    { *out = &impl->fac_iface; return S_OK; } \
    if (IsEqualGUID( iid, &statics_iid )) \
    { *out = &impl->sta_iface; return S_OK; } \
    *out = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_af_AddRef( IActivationFactory *iface ) { return 2; } \
static ULONG WINAPI pfx##_af_Release( IActivationFactory *iface ) { return 1; } \
static HRESULT WINAPI pfx##_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) \
{ const IID list[] = { IID_IActivationFactory, factory_iid, statics_iid }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); } \
static HRESULT WINAPI pfx##_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) \
{ return http_make_hstring( class_str, name ); } \
static HRESULT WINAPI pfx##_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) \
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst ) \
{ if (inst) *inst = NULL; return E_NOTIMPL; } \
static const IActivationFactoryVtbl pfx##_af_vtbl = \
{ pfx##_af_QI, pfx##_af_AddRef, pfx##_af_Release, pfx##_af_GetIids, pfx##_af_GetRuntimeClassName, pfx##_af_GetTrustLevel, pfx##_af_ActivateInstance }; \
DEFINE_IINSPECTABLE_( pfx##_fac, factory_type, struct pfx##_af, impl_from_##pfx##_fac, fac_iface, &impl->IActivationFactory_iface ) \
DEFINE_IINSPECTABLE_( pfx##_sta, statics_type, struct pfx##_af, impl_from_##pfx##_sta, sta_iface, &impl->IActivationFactory_iface )

/* 1. HttpNameValueHeaderValue */
DEFINE_HDR_AF( nvh, IHttpNameValueHeaderValueFactory, IID_IHttpNameValueHeaderValueFactory,
        IHttpNameValueHeaderValueStatics, IID_IHttpNameValueHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpNameValueHeaderValue )
static HRESULT WINAPI nvh_fac_CreateFromName( IHttpNameValueHeaderValueFactory *iface, HSTRING name, IHttpNameValueHeaderValue **out )
{ return hdr_name_value_create( WindowsGetStringRawBuffer( name, NULL ), NULL, out ); }
static HRESULT WINAPI nvh_fac_CreateFromNameWithValue( IHttpNameValueHeaderValueFactory *iface, HSTRING name, HSTRING val, IHttpNameValueHeaderValue **out )
{ return hdr_name_value_create( WindowsGetStringRawBuffer( name, NULL ), WindowsGetStringRawBuffer( val, NULL ), out ); }
static const IHttpNameValueHeaderValueFactoryVtbl nvh_fac_vtbl =
{ nvh_fac_QueryInterface, nvh_fac_AddRef, nvh_fac_Release, nvh_fac_GetIids, nvh_fac_GetRuntimeClassName, nvh_fac_GetTrustLevel, nvh_fac_CreateFromName, nvh_fac_CreateFromNameWithValue };
static HRESULT WINAPI nvh_sta_Parse( IHttpNameValueHeaderValueStatics *iface, HSTRING in, IHttpNameValueHeaderValue **out )
{ return hdr_name_value_parse_str( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI nvh_sta_TryParse( IHttpNameValueHeaderValueStatics *iface, HSTRING in, IHttpNameValueHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(nvh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpNameValueHeaderValueStaticsVtbl nvh_sta_vtbl =
{ nvh_sta_QueryInterface, nvh_sta_AddRef, nvh_sta_Release, nvh_sta_GetIids, nvh_sta_GetRuntimeClassName, nvh_sta_GetTrustLevel, nvh_sta_Parse, nvh_sta_TryParse };
static struct nvh_af nvh_af_singleton = { { &nvh_af_vtbl }, { &nvh_fac_vtbl }, { &nvh_sta_vtbl } };
IActivationFactory *http_name_value_header_factory = &nvh_af_singleton.IActivationFactory_iface;

/* 2. HttpCredentialsHeaderValue */
DEFINE_HDR_AF( crh, IHttpCredentialsHeaderValueFactory, IID_IHttpCredentialsHeaderValueFactory,
        IHttpCredentialsHeaderValueStatics, IID_IHttpCredentialsHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpCredentialsHeaderValue )
static HRESULT WINAPI crh_fac_CreateFromScheme( IHttpCredentialsHeaderValueFactory *iface, HSTRING s, IHttpCredentialsHeaderValue **out )
{ return hdr_credentials_create( WindowsGetStringRawBuffer( s, NULL ), NULL, out ); }
static HRESULT WINAPI crh_fac_CreateFromSchemeWithToken( IHttpCredentialsHeaderValueFactory *iface, HSTRING s, HSTRING t, IHttpCredentialsHeaderValue **out )
{ return hdr_credentials_create( WindowsGetStringRawBuffer( s, NULL ), WindowsGetStringRawBuffer( t, NULL ), out ); }
static const IHttpCredentialsHeaderValueFactoryVtbl crh_fac_vtbl =
{ crh_fac_QueryInterface, crh_fac_AddRef, crh_fac_Release, crh_fac_GetIids, crh_fac_GetRuntimeClassName, crh_fac_GetTrustLevel, crh_fac_CreateFromScheme, crh_fac_CreateFromSchemeWithToken };
static HRESULT WINAPI crh_sta_Parse( IHttpCredentialsHeaderValueStatics *iface, HSTRING in, IHttpCredentialsHeaderValue **out )
{ return hdr_credentials_parse_str( WindowsGetStringRawBuffer( in, NULL ), out ); }
static HRESULT WINAPI crh_sta_TryParse( IHttpCredentialsHeaderValueStatics *iface, HSTRING in, IHttpCredentialsHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(crh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpCredentialsHeaderValueStaticsVtbl crh_sta_vtbl =
{ crh_sta_QueryInterface, crh_sta_AddRef, crh_sta_Release, crh_sta_GetIids, crh_sta_GetRuntimeClassName, crh_sta_GetTrustLevel, crh_sta_Parse, crh_sta_TryParse };
static struct crh_af crh_af_singleton = { { &crh_af_vtbl }, { &crh_fac_vtbl }, { &crh_sta_vtbl } };
IActivationFactory *http_credentials_header_factory = &crh_af_singleton.IActivationFactory_iface;

/* 3. HttpMediaTypeHeaderValue */
DEFINE_HDR_AF( mth, IHttpMediaTypeHeaderValueFactory, IID_IHttpMediaTypeHeaderValueFactory,
        IHttpMediaTypeHeaderValueStatics, IID_IHttpMediaTypeHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeHeaderValue )
static HRESULT WINAPI mth_fac_Create( IHttpMediaTypeHeaderValueFactory *iface, HSTRING mt, IHttpMediaTypeHeaderValue **out )
{ return hdr_media_type_create( WindowsGetStringRawBuffer( mt, NULL ), FALSE, FALSE, 0.0, (void **)out ); }
static const IHttpMediaTypeHeaderValueFactoryVtbl mth_fac_vtbl =
{ mth_fac_QueryInterface, mth_fac_AddRef, mth_fac_Release, mth_fac_GetIids, mth_fac_GetRuntimeClassName, mth_fac_GetTrustLevel, mth_fac_Create };
static HRESULT WINAPI mth_sta_Parse( IHttpMediaTypeHeaderValueStatics *iface, HSTRING in, IHttpMediaTypeHeaderValue **out )
{ return hdr_media_type_parse_common( WindowsGetStringRawBuffer( in, NULL ), FALSE, (void **)out ); }
static HRESULT WINAPI mth_sta_TryParse( IHttpMediaTypeHeaderValueStatics *iface, HSTRING in, IHttpMediaTypeHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(mth_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpMediaTypeHeaderValueStaticsVtbl mth_sta_vtbl =
{ mth_sta_QueryInterface, mth_sta_AddRef, mth_sta_Release, mth_sta_GetIids, mth_sta_GetRuntimeClassName, mth_sta_GetTrustLevel, mth_sta_Parse, mth_sta_TryParse };
static struct mth_af mth_af_singleton = { { &mth_af_vtbl }, { &mth_fac_vtbl }, { &mth_sta_vtbl } };
IActivationFactory *http_media_type_header_factory = &mth_af_singleton.IActivationFactory_iface;

/* 4. HttpMediaTypeWithQualityHeaderValue */
DEFINE_HDR_AF( mtqh, IHttpMediaTypeWithQualityHeaderValueFactory, IID_IHttpMediaTypeWithQualityHeaderValueFactory,
        IHttpMediaTypeWithQualityHeaderValueStatics, IID_IHttpMediaTypeWithQualityHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeWithQualityHeaderValue )
static HRESULT WINAPI mtqh_fac_CreateFromMediaType( IHttpMediaTypeWithQualityHeaderValueFactory *iface, HSTRING mt, IHttpMediaTypeWithQualityHeaderValue **out )
{ return hdr_media_type_create( WindowsGetStringRawBuffer( mt, NULL ), TRUE, FALSE, 0.0, (void **)out ); }
static HRESULT WINAPI mtqh_fac_CreateFromMediaTypeWithQuality( IHttpMediaTypeWithQualityHeaderValueFactory *iface, HSTRING mt, DOUBLE q, IHttpMediaTypeWithQualityHeaderValue **out )
{ return hdr_media_type_create( WindowsGetStringRawBuffer( mt, NULL ), TRUE, TRUE, q, (void **)out ); }
static const IHttpMediaTypeWithQualityHeaderValueFactoryVtbl mtqh_fac_vtbl =
{ mtqh_fac_QueryInterface, mtqh_fac_AddRef, mtqh_fac_Release, mtqh_fac_GetIids, mtqh_fac_GetRuntimeClassName, mtqh_fac_GetTrustLevel, mtqh_fac_CreateFromMediaType, mtqh_fac_CreateFromMediaTypeWithQuality };
static HRESULT WINAPI mtqh_sta_Parse( IHttpMediaTypeWithQualityHeaderValueStatics *iface, HSTRING in, IHttpMediaTypeWithQualityHeaderValue **out )
{ return hdr_media_type_parse_common( WindowsGetStringRawBuffer( in, NULL ), TRUE, (void **)out ); }
static HRESULT WINAPI mtqh_sta_TryParse( IHttpMediaTypeWithQualityHeaderValueStatics *iface, HSTRING in, IHttpMediaTypeWithQualityHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(mtqh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpMediaTypeWithQualityHeaderValueStaticsVtbl mtqh_sta_vtbl =
{ mtqh_sta_QueryInterface, mtqh_sta_AddRef, mtqh_sta_Release, mtqh_sta_GetIids, mtqh_sta_GetRuntimeClassName, mtqh_sta_GetTrustLevel, mtqh_sta_Parse, mtqh_sta_TryParse };
static struct mtqh_af mtqh_af_singleton = { { &mtqh_af_vtbl }, { &mtqh_fac_vtbl }, { &mtqh_sta_vtbl } };
IActivationFactory *http_media_type_with_quality_header_factory = &mtqh_af_singleton.IActivationFactory_iface;

/* 5. HttpProductHeaderValue */
DEFINE_HDR_AF( prh, IHttpProductHeaderValueFactory, IID_IHttpProductHeaderValueFactory,
        IHttpProductHeaderValueStatics, IID_IHttpProductHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpProductHeaderValue )
static HRESULT WINAPI prh_fac_CreateFromName( IHttpProductHeaderValueFactory *iface, HSTRING n, IHttpProductHeaderValue **out )
{ return hdr_product_create( WindowsGetStringRawBuffer( n, NULL ), NULL, out ); }
static HRESULT WINAPI prh_fac_CreateFromNameWithVersion( IHttpProductHeaderValueFactory *iface, HSTRING n, HSTRING v, IHttpProductHeaderValue **out )
{ return hdr_product_create( WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ), out ); }
static const IHttpProductHeaderValueFactoryVtbl prh_fac_vtbl =
{ prh_fac_QueryInterface, prh_fac_AddRef, prh_fac_Release, prh_fac_GetIids, prh_fac_GetRuntimeClassName, prh_fac_GetTrustLevel, prh_fac_CreateFromName, prh_fac_CreateFromNameWithVersion };
static HRESULT WINAPI prh_sta_Parse( IHttpProductHeaderValueStatics *iface, HSTRING in, IHttpProductHeaderValue **out )
{ return hdr_product_parse_str( WindowsGetStringRawBuffer( in, NULL ), out ); }
static HRESULT WINAPI prh_sta_TryParse( IHttpProductHeaderValueStatics *iface, HSTRING in, IHttpProductHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(prh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpProductHeaderValueStaticsVtbl prh_sta_vtbl =
{ prh_sta_QueryInterface, prh_sta_AddRef, prh_sta_Release, prh_sta_GetIids, prh_sta_GetRuntimeClassName, prh_sta_GetTrustLevel, prh_sta_Parse, prh_sta_TryParse };
static struct prh_af prh_af_singleton = { { &prh_af_vtbl }, { &prh_fac_vtbl }, { &prh_sta_vtbl } };
IActivationFactory *http_product_header_factory = &prh_af_singleton.IActivationFactory_iface;

/* 6. HttpProductInfoHeaderValue */
DEFINE_HDR_AF( pih, IHttpProductInfoHeaderValueFactory, IID_IHttpProductInfoHeaderValueFactory,
        IHttpProductInfoHeaderValueStatics, IID_IHttpProductInfoHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpProductInfoHeaderValue )
static HRESULT WINAPI pih_fac_CreateFromComment( IHttpProductInfoHeaderValueFactory *iface, HSTRING c, IHttpProductInfoHeaderValue **out )
{ return hdr_product_info_create_comment( WindowsGetStringRawBuffer( c, NULL ), out ); }
static HRESULT WINAPI pih_fac_CreateFromNameWithVersion( IHttpProductInfoHeaderValueFactory *iface, HSTRING n, HSTRING v, IHttpProductInfoHeaderValue **out )
{ return hdr_product_info_create_product( WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ), out ); }
static const IHttpProductInfoHeaderValueFactoryVtbl pih_fac_vtbl =
{ pih_fac_QueryInterface, pih_fac_AddRef, pih_fac_Release, pih_fac_GetIids, pih_fac_GetRuntimeClassName, pih_fac_GetTrustLevel, pih_fac_CreateFromComment, pih_fac_CreateFromNameWithVersion };
static HRESULT WINAPI pih_sta_Parse( IHttpProductInfoHeaderValueStatics *iface, HSTRING in, IHttpProductInfoHeaderValue **out )
{ return hdr_product_info_parse_str( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI pih_sta_TryParse( IHttpProductInfoHeaderValueStatics *iface, HSTRING in, IHttpProductInfoHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(pih_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpProductInfoHeaderValueStaticsVtbl pih_sta_vtbl =
{ pih_sta_QueryInterface, pih_sta_AddRef, pih_sta_Release, pih_sta_GetIids, pih_sta_GetRuntimeClassName, pih_sta_GetTrustLevel, pih_sta_Parse, pih_sta_TryParse };
static struct pih_af pih_af_singleton = { { &pih_af_vtbl }, { &pih_fac_vtbl }, { &pih_sta_vtbl } };
IActivationFactory *http_product_info_header_factory = &pih_af_singleton.IActivationFactory_iface;

/* 7. HttpChallengeHeaderValue */
DEFINE_HDR_AF( chh, IHttpChallengeHeaderValueFactory, IID_IHttpChallengeHeaderValueFactory,
        IHttpChallengeHeaderValueStatics, IID_IHttpChallengeHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpChallengeHeaderValue )
static HRESULT WINAPI chh_fac_CreateFromScheme( IHttpChallengeHeaderValueFactory *iface, HSTRING s, IHttpChallengeHeaderValue **out )
{ return hdr_challenge_create_real( WindowsGetStringRawBuffer( s, NULL ), NULL, out ); }
static HRESULT WINAPI chh_fac_CreateFromSchemeWithToken( IHttpChallengeHeaderValueFactory *iface, HSTRING s, HSTRING t, IHttpChallengeHeaderValue **out )
{ return hdr_challenge_create_real( WindowsGetStringRawBuffer( s, NULL ), WindowsGetStringRawBuffer( t, NULL ), out ); }
static const IHttpChallengeHeaderValueFactoryVtbl chh_fac_vtbl =
{ chh_fac_QueryInterface, chh_fac_AddRef, chh_fac_Release, chh_fac_GetIids, chh_fac_GetRuntimeClassName, chh_fac_GetTrustLevel, chh_fac_CreateFromScheme, chh_fac_CreateFromSchemeWithToken };
static HRESULT WINAPI chh_sta_Parse( IHttpChallengeHeaderValueStatics *iface, HSTRING in, IHttpChallengeHeaderValue **out )
{ return hdr_challenge_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI chh_sta_TryParse( IHttpChallengeHeaderValueStatics *iface, HSTRING in, IHttpChallengeHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(chh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpChallengeHeaderValueStaticsVtbl chh_sta_vtbl =
{ chh_sta_QueryInterface, chh_sta_AddRef, chh_sta_Release, chh_sta_GetIids, chh_sta_GetRuntimeClassName, chh_sta_GetTrustLevel, chh_sta_Parse, chh_sta_TryParse };
static struct chh_af chh_af_singleton = { { &chh_af_vtbl }, { &chh_fac_vtbl }, { &chh_sta_vtbl } };
IActivationFactory *http_challenge_header_factory = &chh_af_singleton.IActivationFactory_iface;

/* 8. HttpConnectionOptionHeaderValue */
DEFINE_HDR_AF( coh, IHttpConnectionOptionHeaderValueFactory, IID_IHttpConnectionOptionHeaderValueFactory,
        IHttpConnectionOptionHeaderValueStatics, IID_IHttpConnectionOptionHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpConnectionOptionHeaderValue )
static HRESULT WINAPI coh_fac_Create( IHttpConnectionOptionHeaderValueFactory *iface, HSTRING t, IHttpConnectionOptionHeaderValue **out )
{ return hdr_token_create( &IID_IHttpConnectionOptionHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpConnectionOptionHeaderValue, WindowsGetStringRawBuffer( t, NULL ), (void **)out ); }
static const IHttpConnectionOptionHeaderValueFactoryVtbl coh_fac_vtbl =
{ coh_fac_QueryInterface, coh_fac_AddRef, coh_fac_Release, coh_fac_GetIids, coh_fac_GetRuntimeClassName, coh_fac_GetTrustLevel, coh_fac_Create };
static HRESULT WINAPI coh_sta_Parse( IHttpConnectionOptionHeaderValueStatics *iface, HSTRING in, IHttpConnectionOptionHeaderValue **out )
{ return hdr_conn_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI coh_sta_TryParse( IHttpConnectionOptionHeaderValueStatics *iface, HSTRING in, IHttpConnectionOptionHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(coh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpConnectionOptionHeaderValueStaticsVtbl coh_sta_vtbl =
{ coh_sta_QueryInterface, coh_sta_AddRef, coh_sta_Release, coh_sta_GetIids, coh_sta_GetRuntimeClassName, coh_sta_GetTrustLevel, coh_sta_Parse, coh_sta_TryParse };
static struct coh_af coh_af_singleton = { { &coh_af_vtbl }, { &coh_fac_vtbl }, { &coh_sta_vtbl } };
IActivationFactory *http_connection_option_header_factory = &coh_af_singleton.IActivationFactory_iface;

/* 9. HttpContentCodingHeaderValue */
DEFINE_HDR_AF( cch, IHttpContentCodingHeaderValueFactory, IID_IHttpContentCodingHeaderValueFactory,
        IHttpContentCodingHeaderValueStatics, IID_IHttpContentCodingHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingHeaderValue )
static HRESULT WINAPI cch_fac_Create( IHttpContentCodingHeaderValueFactory *iface, HSTRING t, IHttpContentCodingHeaderValue **out )
{ return hdr_token_create( &IID_IHttpContentCodingHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingHeaderValue, WindowsGetStringRawBuffer( t, NULL ), (void **)out ); }
static const IHttpContentCodingHeaderValueFactoryVtbl cch_fac_vtbl =
{ cch_fac_QueryInterface, cch_fac_AddRef, cch_fac_Release, cch_fac_GetIids, cch_fac_GetRuntimeClassName, cch_fac_GetTrustLevel, cch_fac_Create };
static HRESULT WINAPI cch_sta_Parse( IHttpContentCodingHeaderValueStatics *iface, HSTRING in, IHttpContentCodingHeaderValue **out )
{ return hdr_ccoding_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI cch_sta_TryParse( IHttpContentCodingHeaderValueStatics *iface, HSTRING in, IHttpContentCodingHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(cch_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpContentCodingHeaderValueStaticsVtbl cch_sta_vtbl =
{ cch_sta_QueryInterface, cch_sta_AddRef, cch_sta_Release, cch_sta_GetIids, cch_sta_GetRuntimeClassName, cch_sta_GetTrustLevel, cch_sta_Parse, cch_sta_TryParse };
static struct cch_af cch_af_singleton = { { &cch_af_vtbl }, { &cch_fac_vtbl }, { &cch_sta_vtbl } };
IActivationFactory *http_content_coding_header_factory = &cch_af_singleton.IActivationFactory_iface;

/* 10. HttpContentCodingWithQualityHeaderValue */
DEFINE_HDR_AF( ccqh, IHttpContentCodingWithQualityHeaderValueFactory, IID_IHttpContentCodingWithQualityHeaderValueFactory,
        IHttpContentCodingWithQualityHeaderValueStatics, IID_IHttpContentCodingWithQualityHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValue )
static HRESULT WINAPI ccqh_fac_CreateFromValue( IHttpContentCodingWithQualityHeaderValueFactory *iface, HSTRING v, IHttpContentCodingWithQualityHeaderValue **out )
{ return hdr_tq_create( &IID_IHttpContentCodingWithQualityHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValue, WindowsGetStringRawBuffer( v, NULL ), FALSE, 0.0, (void **)out ); }
static HRESULT WINAPI ccqh_fac_CreateFromValueWithQuality( IHttpContentCodingWithQualityHeaderValueFactory *iface, HSTRING v, DOUBLE q, IHttpContentCodingWithQualityHeaderValue **out )
{ return hdr_tq_create( &IID_IHttpContentCodingWithQualityHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValue, WindowsGetStringRawBuffer( v, NULL ), TRUE, q, (void **)out ); }
static const IHttpContentCodingWithQualityHeaderValueFactoryVtbl ccqh_fac_vtbl =
{ ccqh_fac_QueryInterface, ccqh_fac_AddRef, ccqh_fac_Release, ccqh_fac_GetIids, ccqh_fac_GetRuntimeClassName, ccqh_fac_GetTrustLevel, ccqh_fac_CreateFromValue, ccqh_fac_CreateFromValueWithQuality };
static HRESULT WINAPI ccqh_sta_Parse( IHttpContentCodingWithQualityHeaderValueStatics *iface, HSTRING in, IHttpContentCodingWithQualityHeaderValue **out )
{ return hdr_ccq_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI ccqh_sta_TryParse( IHttpContentCodingWithQualityHeaderValueStatics *iface, HSTRING in, IHttpContentCodingWithQualityHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(ccqh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpContentCodingWithQualityHeaderValueStaticsVtbl ccqh_sta_vtbl =
{ ccqh_sta_QueryInterface, ccqh_sta_AddRef, ccqh_sta_Release, ccqh_sta_GetIids, ccqh_sta_GetRuntimeClassName, ccqh_sta_GetTrustLevel, ccqh_sta_Parse, ccqh_sta_TryParse };
static struct ccqh_af ccqh_af_singleton = { { &ccqh_af_vtbl }, { &ccqh_fac_vtbl }, { &ccqh_sta_vtbl } };
IActivationFactory *http_content_coding_with_quality_header_factory = &ccqh_af_singleton.IActivationFactory_iface;

/* 11. HttpContentDispositionHeaderValue */
DEFINE_HDR_AF( cdh, IHttpContentDispositionHeaderValueFactory, IID_IHttpContentDispositionHeaderValueFactory,
        IHttpContentDispositionHeaderValueStatics, IID_IHttpContentDispositionHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpContentDispositionHeaderValue )
static HRESULT WINAPI cdh_fac_Create( IHttpContentDispositionHeaderValueFactory *iface, HSTRING dt, IHttpContentDispositionHeaderValue **out )
{ return hdr_cdisp_create( WindowsGetStringRawBuffer( dt, NULL ), out ); }
static const IHttpContentDispositionHeaderValueFactoryVtbl cdh_fac_vtbl =
{ cdh_fac_QueryInterface, cdh_fac_AddRef, cdh_fac_Release, cdh_fac_GetIids, cdh_fac_GetRuntimeClassName, cdh_fac_GetTrustLevel, cdh_fac_Create };
static HRESULT WINAPI cdh_sta_Parse( IHttpContentDispositionHeaderValueStatics *iface, HSTRING in, IHttpContentDispositionHeaderValue **out )
{
    const WCHAR *raw = WindowsGetStringRawBuffer( in, NULL );
    const WCHAR *semi = raw ? wcschr( raw, ';' ) : NULL;
    WCHAR *dt = raw ? dup_trimmed( raw, semi ? (size_t)(semi - raw) : wcslen( raw ) ) : NULL;
    HRESULT hr = hdr_cdisp_create( dt, out );
    free( dt );
    return hr;
}
static HRESULT WINAPI cdh_sta_TryParse( IHttpContentDispositionHeaderValueStatics *iface, HSTRING in, IHttpContentDispositionHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(cdh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpContentDispositionHeaderValueStaticsVtbl cdh_sta_vtbl =
{ cdh_sta_QueryInterface, cdh_sta_AddRef, cdh_sta_Release, cdh_sta_GetIids, cdh_sta_GetRuntimeClassName, cdh_sta_GetTrustLevel, cdh_sta_Parse, cdh_sta_TryParse };
static struct cdh_af cdh_af_singleton = { { &cdh_af_vtbl }, { &cdh_fac_vtbl }, { &cdh_sta_vtbl } };
IActivationFactory *http_content_disposition_header_factory = &cdh_af_singleton.IActivationFactory_iface;

/* 12. HttpContentRangeHeaderValue */
DEFINE_HDR_AF( crgh, IHttpContentRangeHeaderValueFactory, IID_IHttpContentRangeHeaderValueFactory,
        IHttpContentRangeHeaderValueStatics, IID_IHttpContentRangeHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpContentRangeHeaderValue )
static HRESULT WINAPI crgh_fac_CreateFromLength( IHttpContentRangeHeaderValueFactory *iface, UINT64 len, IHttpContentRangeHeaderValue **out )
{ return hdr_crange_create( FALSE, 0, 0, TRUE, len, out ); }
static HRESULT WINAPI crgh_fac_CreateFromRange( IHttpContentRangeHeaderValueFactory *iface, UINT64 from, UINT64 to, IHttpContentRangeHeaderValue **out )
{ return hdr_crange_create( TRUE, from, to, FALSE, 0, out ); }
static HRESULT WINAPI crgh_fac_CreateFromRangeWithLength( IHttpContentRangeHeaderValueFactory *iface, UINT64 from, UINT64 to, UINT64 len, IHttpContentRangeHeaderValue **out )
{ return hdr_crange_create( TRUE, from, to, TRUE, len, out ); }
static const IHttpContentRangeHeaderValueFactoryVtbl crgh_fac_vtbl =
{ crgh_fac_QueryInterface, crgh_fac_AddRef, crgh_fac_Release, crgh_fac_GetIids, crgh_fac_GetRuntimeClassName, crgh_fac_GetTrustLevel, crgh_fac_CreateFromLength, crgh_fac_CreateFromRange, crgh_fac_CreateFromRangeWithLength };
static HRESULT WINAPI crgh_sta_Parse( IHttpContentRangeHeaderValueStatics *iface, HSTRING in, IHttpContentRangeHeaderValue **out )
{
    unsigned long long f = 0, t = 0, l = 0;
    const WCHAR *raw = WindowsGetStringRawBuffer( in, NULL );
    if (!raw || !*raw) return E_INVALIDARG;
    if (swscanf( raw, L"bytes %llu-%llu/%llu", &f, &t, &l ) == 3)
        return hdr_crange_create( TRUE, f, t, TRUE, l, out );
    if (swscanf( raw, L"bytes %llu-%llu/*", &f, &t ) == 2)
        return hdr_crange_create( TRUE, f, t, FALSE, 0, out );
    if (swscanf( raw, L"bytes */%llu", &l ) == 1)
        return hdr_crange_create( FALSE, 0, 0, TRUE, l, out );
    return E_INVALIDARG;
}
static HRESULT WINAPI crgh_sta_TryParse( IHttpContentRangeHeaderValueStatics *iface, HSTRING in, IHttpContentRangeHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(crgh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpContentRangeHeaderValueStaticsVtbl crgh_sta_vtbl =
{ crgh_sta_QueryInterface, crgh_sta_AddRef, crgh_sta_Release, crgh_sta_GetIids, crgh_sta_GetRuntimeClassName, crgh_sta_GetTrustLevel, crgh_sta_Parse, crgh_sta_TryParse };
static struct crgh_af crgh_af_singleton = { { &crgh_af_vtbl }, { &crgh_fac_vtbl }, { &crgh_sta_vtbl } };
IActivationFactory *http_content_range_header_factory = &crgh_af_singleton.IActivationFactory_iface;

/* 13. HttpCookiePairHeaderValue */
DEFINE_HDR_AF( cph, IHttpCookiePairHeaderValueFactory, IID_IHttpCookiePairHeaderValueFactory,
        IHttpCookiePairHeaderValueStatics, IID_IHttpCookiePairHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpCookiePairHeaderValue )
static HRESULT WINAPI cph_fac_CreateFromName( IHttpCookiePairHeaderValueFactory *iface, HSTRING n, IHttpCookiePairHeaderValue **out )
{ return hdr_cpair_create( WindowsGetStringRawBuffer( n, NULL ), NULL, out ); }
static HRESULT WINAPI cph_fac_CreateFromNameWithValue( IHttpCookiePairHeaderValueFactory *iface, HSTRING n, HSTRING v, IHttpCookiePairHeaderValue **out )
{ return hdr_cpair_create( WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ), out ); }
static const IHttpCookiePairHeaderValueFactoryVtbl cph_fac_vtbl =
{ cph_fac_QueryInterface, cph_fac_AddRef, cph_fac_Release, cph_fac_GetIids, cph_fac_GetRuntimeClassName, cph_fac_GetTrustLevel, cph_fac_CreateFromName, cph_fac_CreateFromNameWithValue };
static HRESULT WINAPI cph_sta_Parse( IHttpCookiePairHeaderValueStatics *iface, HSTRING in, IHttpCookiePairHeaderValue **out )
{ return hdr_cpair_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI cph_sta_TryParse( IHttpCookiePairHeaderValueStatics *iface, HSTRING in, IHttpCookiePairHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(cph_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpCookiePairHeaderValueStaticsVtbl cph_sta_vtbl =
{ cph_sta_QueryInterface, cph_sta_AddRef, cph_sta_Release, cph_sta_GetIids, cph_sta_GetRuntimeClassName, cph_sta_GetTrustLevel, cph_sta_Parse, cph_sta_TryParse };
static struct cph_af cph_af_singleton = { { &cph_af_vtbl }, { &cph_fac_vtbl }, { &cph_sta_vtbl } };
IActivationFactory *http_cookie_pair_header_factory = &cph_af_singleton.IActivationFactory_iface;

/* 14. HttpDateOrDeltaHeaderValue (statics only) */
struct ddh_af
{
    IActivationFactory IActivationFactory_iface;
    IHttpDateOrDeltaHeaderValueStatics IHttpDateOrDeltaHeaderValueStatics_iface;
};
static inline struct ddh_af *impl_from_ddh_af( IActivationFactory *iface )
{ return CONTAINING_RECORD( iface, struct ddh_af, IActivationFactory_iface ); }
static HRESULT WINAPI ddh_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ddh_af *impl = impl_from_ddh_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpDateOrDeltaHeaderValueStatics ))
    { *out = &impl->IHttpDateOrDeltaHeaderValueStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ddh_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI ddh_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI ddh_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IActivationFactory, IID_IHttpDateOrDeltaHeaderValueStatics }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI ddh_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_Headers_HttpDateOrDeltaHeaderValue, name ); }
static HRESULT WINAPI ddh_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI ddh_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{ if (inst) *inst = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl ddh_af_vtbl =
{ ddh_af_QI, ddh_af_AddRef, ddh_af_Release, ddh_af_GetIids, ddh_af_GetRuntimeClassName, ddh_af_GetTrustLevel, ddh_af_ActivateInstance };
DEFINE_IINSPECTABLE( ddh_sta, IHttpDateOrDeltaHeaderValueStatics, struct ddh_af, IActivationFactory_iface )
static HRESULT WINAPI ddh_sta_Parse( IHttpDateOrDeltaHeaderValueStatics *iface, HSTRING in, IHttpDateOrDeltaHeaderValue **out )
{ return hdr_dd_parse( WindowsGetStringRawBuffer( in, NULL ), out ); }
static HRESULT WINAPI ddh_sta_TryParse( IHttpDateOrDeltaHeaderValueStatics *iface, HSTRING in, IHttpDateOrDeltaHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(ddh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpDateOrDeltaHeaderValueStaticsVtbl ddh_sta_vtbl =
{ ddh_sta_QueryInterface, ddh_sta_AddRef, ddh_sta_Release, ddh_sta_GetIids, ddh_sta_GetRuntimeClassName, ddh_sta_GetTrustLevel, ddh_sta_Parse, ddh_sta_TryParse };
static struct ddh_af ddh_af_singleton = { { &ddh_af_vtbl }, { &ddh_sta_vtbl } };
IActivationFactory *http_date_or_delta_header_factory = &ddh_af_singleton.IActivationFactory_iface;

/* 15. HttpExpectationHeaderValue */
DEFINE_HDR_AF( exh, IHttpExpectationHeaderValueFactory, IID_IHttpExpectationHeaderValueFactory,
        IHttpExpectationHeaderValueStatics, IID_IHttpExpectationHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpExpectationHeaderValue )
static HRESULT WINAPI exh_fac_CreateFromName( IHttpExpectationHeaderValueFactory *iface, HSTRING n, IHttpExpectationHeaderValue **out )
{ return hdr_expect_create( WindowsGetStringRawBuffer( n, NULL ), NULL, out ); }
static HRESULT WINAPI exh_fac_CreateFromNameWithValue( IHttpExpectationHeaderValueFactory *iface, HSTRING n, HSTRING v, IHttpExpectationHeaderValue **out )
{ return hdr_expect_create( WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ), out ); }
static const IHttpExpectationHeaderValueFactoryVtbl exh_fac_vtbl =
{ exh_fac_QueryInterface, exh_fac_AddRef, exh_fac_Release, exh_fac_GetIids, exh_fac_GetRuntimeClassName, exh_fac_GetTrustLevel, exh_fac_CreateFromName, exh_fac_CreateFromNameWithValue };
static HRESULT WINAPI exh_sta_Parse( IHttpExpectationHeaderValueStatics *iface, HSTRING in, IHttpExpectationHeaderValue **out )
{ return hdr_expect_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI exh_sta_TryParse( IHttpExpectationHeaderValueStatics *iface, HSTRING in, IHttpExpectationHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(exh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpExpectationHeaderValueStaticsVtbl exh_sta_vtbl =
{ exh_sta_QueryInterface, exh_sta_AddRef, exh_sta_Release, exh_sta_GetIids, exh_sta_GetRuntimeClassName, exh_sta_GetTrustLevel, exh_sta_Parse, exh_sta_TryParse };
static struct exh_af exh_af_singleton = { { &exh_af_vtbl }, { &exh_fac_vtbl }, { &exh_sta_vtbl } };
IActivationFactory *http_expectation_header_factory = &exh_af_singleton.IActivationFactory_iface;

/* 16. HttpLanguageRangeWithQualityHeaderValue */
DEFINE_HDR_AF( lrqh, IHttpLanguageRangeWithQualityHeaderValueFactory, IID_IHttpLanguageRangeWithQualityHeaderValueFactory,
        IHttpLanguageRangeWithQualityHeaderValueStatics, IID_IHttpLanguageRangeWithQualityHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValue )
static HRESULT WINAPI lrqh_fac_CreateFromLanguageRange( IHttpLanguageRangeWithQualityHeaderValueFactory *iface, HSTRING lr, IHttpLanguageRangeWithQualityHeaderValue **out )
{ return hdr_tq_create( &IID_IHttpLanguageRangeWithQualityHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValue, WindowsGetStringRawBuffer( lr, NULL ), FALSE, 0.0, (void **)out ); }
static HRESULT WINAPI lrqh_fac_CreateFromLanguageRangeWithQuality( IHttpLanguageRangeWithQualityHeaderValueFactory *iface, HSTRING lr, DOUBLE q, IHttpLanguageRangeWithQualityHeaderValue **out )
{ return hdr_tq_create( &IID_IHttpLanguageRangeWithQualityHeaderValue, RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValue, WindowsGetStringRawBuffer( lr, NULL ), TRUE, q, (void **)out ); }
static const IHttpLanguageRangeWithQualityHeaderValueFactoryVtbl lrqh_fac_vtbl =
{ lrqh_fac_QueryInterface, lrqh_fac_AddRef, lrqh_fac_Release, lrqh_fac_GetIids, lrqh_fac_GetRuntimeClassName, lrqh_fac_GetTrustLevel, lrqh_fac_CreateFromLanguageRange, lrqh_fac_CreateFromLanguageRangeWithQuality };
static HRESULT WINAPI lrqh_sta_Parse( IHttpLanguageRangeWithQualityHeaderValueStatics *iface, HSTRING in, IHttpLanguageRangeWithQualityHeaderValue **out )
{ return hdr_lrq_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI lrqh_sta_TryParse( IHttpLanguageRangeWithQualityHeaderValueStatics *iface, HSTRING in, IHttpLanguageRangeWithQualityHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(lrqh_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpLanguageRangeWithQualityHeaderValueStaticsVtbl lrqh_sta_vtbl =
{ lrqh_sta_QueryInterface, lrqh_sta_AddRef, lrqh_sta_Release, lrqh_sta_GetIids, lrqh_sta_GetRuntimeClassName, lrqh_sta_GetTrustLevel, lrqh_sta_Parse, lrqh_sta_TryParse };
static struct lrqh_af lrqh_af_singleton = { { &lrqh_af_vtbl }, { &lrqh_fac_vtbl }, { &lrqh_sta_vtbl } };
IActivationFactory *http_language_range_with_quality_header_factory = &lrqh_af_singleton.IActivationFactory_iface;

/* 17. HttpTransferCodingHeaderValue */
DEFINE_HDR_AF( tch, IHttpTransferCodingHeaderValueFactory, IID_IHttpTransferCodingHeaderValueFactory,
        IHttpTransferCodingHeaderValueStatics, IID_IHttpTransferCodingHeaderValueStatics,
        RuntimeClass_Windows_Web_Http_Headers_HttpTransferCodingHeaderValue )
static HRESULT WINAPI tch_fac_Create( IHttpTransferCodingHeaderValueFactory *iface, HSTRING in, IHttpTransferCodingHeaderValue **out )
{ return hdr_tc_create( WindowsGetStringRawBuffer( in, NULL ), out ); }
static const IHttpTransferCodingHeaderValueFactoryVtbl tch_fac_vtbl =
{ tch_fac_QueryInterface, tch_fac_AddRef, tch_fac_Release, tch_fac_GetIids, tch_fac_GetRuntimeClassName, tch_fac_GetTrustLevel, tch_fac_Create };
static HRESULT WINAPI tch_sta_Parse( IHttpTransferCodingHeaderValueStatics *iface, HSTRING in, IHttpTransferCodingHeaderValue **out )
{ return hdr_tc_parse_item( WindowsGetStringRawBuffer( in, NULL ), (IInspectable **)out ); }
static HRESULT WINAPI tch_sta_TryParse( IHttpTransferCodingHeaderValueStatics *iface, HSTRING in, IHttpTransferCodingHeaderValue **out, boolean *ok )
{ *out = NULL; *ok = SUCCEEDED(tch_sta_Parse( iface, in, out )); return S_OK; }
static const IHttpTransferCodingHeaderValueStaticsVtbl tch_sta_vtbl =
{ tch_sta_QueryInterface, tch_sta_AddRef, tch_sta_Release, tch_sta_GetIids, tch_sta_GetRuntimeClassName, tch_sta_GetTrustLevel, tch_sta_Parse, tch_sta_TryParse };
static struct tch_af tch_af_singleton = { { &tch_af_vtbl }, { &tch_fac_vtbl }, { &tch_sta_vtbl } };
IActivationFactory *http_transfer_coding_header_factory = &tch_af_singleton.IActivationFactory_iface;
