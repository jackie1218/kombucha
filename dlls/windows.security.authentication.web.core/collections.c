/*
 * WinRT Windows.Security.Authentication.Web.Core - Collections & Async Helpers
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

static LONG webcore_async_id = 0;

HRESULT webcore_alloc_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids )
{
    IID *buf;
    if (!out_count || !out_iids) return E_INVALIDARG;
    *out_count = 0;
    *out_iids = NULL;
    if (!(buf = CoTaskMemAlloc( count * sizeof(IID) ))) return E_OUTOFMEMORY;
    memcpy( buf, list, count * sizeof(IID) );
    *out_count = count;
    *out_iids = buf;
    return S_OK;
}

HRESULT webcore_dup_hstring_or_empty( HSTRING src, HSTRING *dst )
{
    if (!src) return WindowsCreateString( L"", 0, dst );
    return WindowsDuplicateString( src, dst );
}

/* =====================================================================
 * IKeyValuePair<HSTRING, HSTRING>
 * ===================================================================== */
struct kvp_entry
{
    HSTRING key;
    HSTRING value;
};

struct string_kvp
{
    IKeyValuePair_HSTRING_HSTRING IKeyValuePair_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    HSTRING value;
};

static inline struct string_kvp *kvp_from_iface( IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_kvp, IKeyValuePair_iface );
}

static HRESULT WINAPI kvp_QueryInterface( IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IKeyValuePair_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI kvp_AddRef( IKeyValuePair_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &kvp_from_iface( iface )->ref );
}

static ULONG WINAPI kvp_Release( IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->key );
        WindowsDeleteString( impl->value );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI kvp_GetIids( IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IKeyValuePair_HSTRING_HSTRING };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI kvp_GetRuntimeClassName( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IKeyValuePair`2", 46, name );
}

static HRESULT WINAPI kvp_GetTrustLevel( IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kvp_get_Key( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *key )
{
    if (!key) return E_POINTER;
    return webcore_dup_hstring_or_empty( kvp_from_iface( iface )->key, key );
}

static HRESULT WINAPI kvp_get_Value( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return webcore_dup_hstring_or_empty( kvp_from_iface( iface )->value, value );
}

static const IKeyValuePair_HSTRING_HSTRINGVtbl kvp_vtbl =
{
    kvp_QueryInterface,
    kvp_AddRef,
    kvp_Release,
    kvp_GetIids,
    kvp_GetRuntimeClassName,
    kvp_GetTrustLevel,
    kvp_get_Key,
    kvp_get_Value,
};

static HRESULT string_kvp_create( HSTRING key, HSTRING value, IKeyValuePair_HSTRING_HSTRING **out )
{
    struct string_kvp *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IKeyValuePair_iface.lpVtbl = &kvp_vtbl;
    impl->ref = 1;
    InterlockedIncrement( &webcore_module_ref );

    if (FAILED(hr = webcore_dup_hstring_or_empty( key, &impl->key )) ||
        FAILED(hr = webcore_dup_hstring_or_empty( value, &impl->value )))
    {
        IKeyValuePair_HSTRING_HSTRING_Release( &impl->IKeyValuePair_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IKeyValuePair_iface, &impl->ftm );
    *out = &impl->IKeyValuePair_iface;
    return S_OK;
}

/* =====================================================================
 * Snapshot IIterator<IKeyValuePair<HSTRING, HSTRING>*>
 * ===================================================================== */
struct string_map_iter
{
    IIterator_IKeyValuePair_HSTRING_HSTRING IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    struct kvp_entry *entries;
    UINT32 count;
    UINT32 idx;
};

static inline struct string_map_iter *smit_from_iface( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map_iter, IIterator_iface );
}

static HRESULT WINAPI smit_QueryInterface( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI smit_AddRef( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &smit_from_iface( iface )->ref );
}

static ULONG WINAPI smit_Release( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            WindowsDeleteString( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI smit_GetIids( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_HSTRING };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI smit_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IIterator`1", 42, name );
}

static HRESULT WINAPI smit_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI smit_get_Current( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **current )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    if (!current) return E_POINTER;
    *current = NULL;
    if (impl->idx >= impl->count) return E_BOUNDS;
    return string_kvp_create( impl->entries[impl->idx].key, impl->entries[impl->idx].value, current );
}

static HRESULT WINAPI smit_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *has_current )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    if (!has_current) return E_POINTER;
    *has_current = impl->idx < impl->count;
    return S_OK;
}

static HRESULT WINAPI smit_MoveNext( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *has_current )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    if (!has_current) return E_POINTER;
    if (impl->idx < impl->count) impl->idx++;
    *has_current = impl->idx < impl->count;
    return S_OK;
}

static HRESULT WINAPI smit_GetMany( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 capacity,
                                    IKeyValuePair_HSTRING_HSTRING **items, UINT32 *actual )
{
    struct string_map_iter *impl = smit_from_iface( iface );
    UINT32 n = 0;
    if (!actual || (capacity && !items)) return E_INVALIDARG;
    while (n < capacity && impl->idx < impl->count)
    {
        HRESULT hr = string_kvp_create( impl->entries[impl->idx].key, impl->entries[impl->idx].value, &items[n] );
        if (FAILED(hr))
        {
            while (n--) IKeyValuePair_HSTRING_HSTRING_Release( items[n] );
            *actual = 0;
            return hr;
        }
        impl->idx++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl smit_vtbl =
{
    smit_QueryInterface,
    smit_AddRef,
    smit_Release,
    smit_GetIids,
    smit_GetRuntimeClassName,
    smit_GetTrustLevel,
    smit_get_Current,
    smit_get_HasCurrent,
    smit_MoveNext,
    smit_GetMany,
};

static HRESULT string_map_iter_create( const struct kvp_entry *src, UINT32 count,
                                       IIterator_IKeyValuePair_HSTRING_HSTRING **out )
{
    struct string_map_iter *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IIterator_iface.lpVtbl = &smit_vtbl;
    impl->ref = 1;
    InterlockedIncrement( &webcore_module_ref );

    if (count)
    {
        if (!(impl->entries = calloc( count, sizeof(*impl->entries) )))
        {
            IIterator_IKeyValuePair_HSTRING_HSTRING_Release( &impl->IIterator_iface );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            HRESULT hr;
            if (FAILED(hr = webcore_dup_hstring_or_empty( src[i].key, &impl->entries[i].key )) ||
                FAILED(hr = webcore_dup_hstring_or_empty( src[i].value, &impl->entries[i].value )))
            {
                impl->count = i + 1;
                IIterator_IKeyValuePair_HSTRING_HSTRING_Release( &impl->IIterator_iface );
                return hr;
            }
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IIterator_iface, &impl->ftm );
    *out = &impl->IIterator_iface;
    return S_OK;
}

/* =====================================================================
 * Snapshot IMapView<HSTRING, HSTRING>
 * ===================================================================== */
struct string_map_view
{
    IMapView_HSTRING_HSTRING IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct kvp_entry *entries;
    UINT32 count;
};

static inline struct string_map_view *smv_from_iface( IMapView_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map_view, IMapView_iface );
}

static inline struct string_map_view *smv_from_iterable( IIterable_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map_view, IIterable_iface );
}

static BOOL hstring_equals( HSTRING a, HSTRING b )
{
    INT32 cmp = 0;
    WindowsCompareStringOrdinal( a, b, &cmp );
    return cmp == 0;
}

static HRESULT WINAPI smv_QueryInterface( IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map_view *impl = smv_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMapView_HSTRING_HSTRING ))
    {
        *out = &impl->IMapView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI smv_AddRef( IMapView_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &smv_from_iface( iface )->ref );
}

static ULONG WINAPI smv_Release( IMapView_HSTRING_HSTRING *iface )
{
    struct string_map_view *impl = smv_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            WindowsDeleteString( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI smv_GetIids( IMapView_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMapView_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI smv_GetRuntimeClassName( IMapView_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IMapView`2", 41, name );
}

static HRESULT WINAPI smv_GetTrustLevel( IMapView_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI smv_Lookup( IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    struct string_map_view *impl = smv_from_iface( iface );
    UINT32 i;
    if (!value) return E_POINTER;
    *value = NULL;
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
            return webcore_dup_hstring_or_empty( impl->entries[i].value, value );
    }
    return E_BOUNDS;
}

static HRESULT WINAPI smv_get_Size( IMapView_HSTRING_HSTRING *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = smv_from_iface( iface )->count;
    return S_OK;
}

static HRESULT WINAPI smv_HasKey( IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct string_map_view *impl = smv_from_iface( iface );
    UINT32 i;
    if (!found) return E_POINTER;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT string_map_view_create( const struct kvp_entry *src, UINT32 count, IMapView_HSTRING_HSTRING **out );

static HRESULT WINAPI smv_Split( IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first,
                                 IMapView_HSTRING_HSTRING **second )
{
    struct string_map_view *impl = smv_from_iface( iface );
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_POINTER;
    *first = NULL;
    *second = NULL;
    if (impl->count <= 1) return S_OK;
    mid = impl->count / 2;
    if (FAILED(hr = string_map_view_create( impl->entries, mid, first ))) return hr;
    if (FAILED(hr = string_map_view_create( impl->entries + mid, impl->count - mid, second )))
    {
        IMapView_HSTRING_HSTRING_Release( *first );
        *first = NULL;
    }
    return hr;
}

static const IMapView_HSTRING_HSTRINGVtbl smv_vtbl =
{
    smv_QueryInterface,
    smv_AddRef,
    smv_Release,
    smv_GetIids,
    smv_GetRuntimeClassName,
    smv_GetTrustLevel,
    smv_Lookup,
    smv_get_Size,
    smv_HasKey,
    smv_Split,
};

static HRESULT WINAPI smvi_QueryInterface( IIterable_IKeyValuePair_HSTRING_HSTRING *i, REFIID iid, void **o ) { return smv_QueryInterface( &smv_from_iterable( i )->IMapView_iface, iid, o ); }
static ULONG WINAPI smvi_AddRef( IIterable_IKeyValuePair_HSTRING_HSTRING *i ) { return smv_AddRef( &smv_from_iterable( i )->IMapView_iface ); }
static ULONG WINAPI smvi_Release( IIterable_IKeyValuePair_HSTRING_HSTRING *i ) { return smv_Release( &smv_from_iterable( i )->IMapView_iface ); }
static HRESULT WINAPI smvi_GetIids( IIterable_IKeyValuePair_HSTRING_HSTRING *i, ULONG *c, IID **id ) { return smv_GetIids( &smv_from_iterable( i )->IMapView_iface, c, id ); }
static HRESULT WINAPI smvi_GetRuntimeClassName( IIterable_IKeyValuePair_HSTRING_HSTRING *i, HSTRING *n ) { return smv_GetRuntimeClassName( &smv_from_iterable( i )->IMapView_iface, n ); }
static HRESULT WINAPI smvi_GetTrustLevel( IIterable_IKeyValuePair_HSTRING_HSTRING *i, TrustLevel *l ) { return smv_GetTrustLevel( &smv_from_iterable( i )->IMapView_iface, l ); }

static HRESULT WINAPI smvi_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                  IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct string_map_view *impl = smv_from_iterable( iface );
    return string_map_iter_create( impl->entries, impl->count, first );
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl smvi_vtbl =
{
    smvi_QueryInterface,
    smvi_AddRef,
    smvi_Release,
    smvi_GetIids,
    smvi_GetRuntimeClassName,
    smvi_GetTrustLevel,
    smvi_First,
};

static HRESULT string_map_view_create( const struct kvp_entry *src, UINT32 count, IMapView_HSTRING_HSTRING **out )
{
    struct string_map_view *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMapView_iface.lpVtbl = &smv_vtbl;
    impl->IIterable_iface.lpVtbl = &smvi_vtbl;
    impl->ref = 1;
    InterlockedIncrement( &webcore_module_ref );

    if (count)
    {
        if (!(impl->entries = calloc( count, sizeof(*impl->entries) )))
        {
            IMapView_HSTRING_HSTRING_Release( &impl->IMapView_iface );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            HRESULT hr;
            if (FAILED(hr = webcore_dup_hstring_or_empty( src[i].key, &impl->entries[i].key )) ||
                FAILED(hr = webcore_dup_hstring_or_empty( src[i].value, &impl->entries[i].value )))
            {
                impl->count = i + 1;
                IMapView_HSTRING_HSTRING_Release( &impl->IMapView_iface );
                return hr;
            }
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IMapView_iface, &impl->ftm );
    *out = &impl->IMapView_iface;
    return S_OK;
}

/* =====================================================================
 * Mutable IMap<HSTRING, HSTRING>
 * ===================================================================== */
struct string_map
{
    IMap_HSTRING_HSTRING IMap_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    struct kvp_entry *entries;
    UINT32 count;
    UINT32 capacity;
};

static inline struct string_map *sm_from_iface( IMap_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, IMap_iface );
}

static inline struct string_map *sm_from_iterable( IIterable_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, IIterable_iface );
}

static HRESULT WINAPI sm_QueryInterface( IMap_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map *impl = sm_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMap_HSTRING_HSTRING ))
    {
        *out = &impl->IMap_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sm_AddRef( IMap_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &sm_from_iface( iface )->ref );
}

static ULONG WINAPI sm_Release( IMap_HSTRING_HSTRING *iface )
{
    struct string_map *impl = sm_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString( impl->entries[i].key );
            WindowsDeleteString( impl->entries[i].value );
        }
        free( impl->entries );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI sm_GetIids( IMap_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMap_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI sm_GetRuntimeClassName( IMap_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IMap`2", 37, name );
}

static HRESULT WINAPI sm_GetTrustLevel( IMap_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sm_Lookup( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    struct string_map *impl = sm_from_iface( iface );
    HRESULT hr = E_BOUNDS;
    UINT32 i;

    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            hr = webcore_dup_hstring_or_empty( impl->entries[i].value, value );
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI sm_get_Size( IMap_HSTRING_HSTRING *iface, UINT32 *size )
{
    struct string_map *impl = sm_from_iface( iface );
    if (!size) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI sm_HasKey( IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct string_map *impl = sm_from_iface( iface );
    UINT32 i;
    if (!found) return E_POINTER;
    *found = FALSE;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI sm_GetView( IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **view )
{
    struct string_map *impl = sm_from_iface( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = string_map_view_create( impl->entries, impl->count, view );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI sm_Insert( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced )
{
    struct string_map *impl = sm_from_iface( iface );
    HSTRING kdup = NULL, vdup = NULL;
    HRESULT hr;
    UINT32 i;

    if (!replaced) return E_POINTER;
    *replaced = FALSE;

    if (FAILED(hr = webcore_dup_hstring_or_empty( key, &kdup ))) return hr;
    if (FAILED(hr = webcore_dup_hstring_or_empty( value, &vdup )))
    {
        WindowsDeleteString( kdup );
        return hr;
    }

    AcquireSRWLockExclusive( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, kdup ))
        {
            WindowsDeleteString( impl->entries[i].value );
            impl->entries[i].value = vdup;
            WindowsDeleteString( kdup );
            *replaced = TRUE;
            ReleaseSRWLockExclusive( &impl->lock );
            return S_OK;
        }
    }

    if (impl->count == impl->capacity)
    {
        UINT32 new_cap = impl->capacity ? impl->capacity * 2 : 8;
        struct kvp_entry *new_arr = realloc( impl->entries, new_cap * sizeof(*new_arr) );
        if (!new_arr)
        {
            ReleaseSRWLockExclusive( &impl->lock );
            WindowsDeleteString( kdup );
            WindowsDeleteString( vdup );
            return E_OUTOFMEMORY;
        }
        impl->entries = new_arr;
        impl->capacity = new_cap;
    }

    impl->entries[impl->count].key = kdup;
    impl->entries[impl->count].value = vdup;
    impl->count++;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI sm_Remove( IMap_HSTRING_HSTRING *iface, HSTRING key )
{
    struct string_map *impl = sm_from_iface( iface );
    UINT32 i;

    AcquireSRWLockExclusive( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (hstring_equals( impl->entries[i].key, key ))
        {
            WindowsDeleteString( impl->entries[i].key );
            WindowsDeleteString( impl->entries[i].value );
            if (i + 1 < impl->count)
                memmove( &impl->entries[i], &impl->entries[i + 1], (impl->count - i - 1) * sizeof(*impl->entries) );
            impl->count--;
            ReleaseSRWLockExclusive( &impl->lock );
            return S_OK;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return E_BOUNDS;
}

static HRESULT WINAPI sm_Clear( IMap_HSTRING_HSTRING *iface )
{
    struct string_map *impl = sm_from_iface( iface );
    UINT32 i;

    AcquireSRWLockExclusive( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        WindowsDeleteString( impl->entries[i].key );
        WindowsDeleteString( impl->entries[i].value );
    }
    impl->count = 0;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IMap_HSTRING_HSTRINGVtbl sm_vtbl =
{
    sm_QueryInterface,
    sm_AddRef,
    sm_Release,
    sm_GetIids,
    sm_GetRuntimeClassName,
    sm_GetTrustLevel,
    sm_Lookup,
    sm_get_Size,
    sm_HasKey,
    sm_GetView,
    sm_Insert,
    sm_Remove,
    sm_Clear,
};

static HRESULT WINAPI smi_QueryInterface( IIterable_IKeyValuePair_HSTRING_HSTRING *i, REFIID iid, void **o ) { return sm_QueryInterface( &sm_from_iterable( i )->IMap_iface, iid, o ); }
static ULONG WINAPI smi_AddRef( IIterable_IKeyValuePair_HSTRING_HSTRING *i ) { return sm_AddRef( &sm_from_iterable( i )->IMap_iface ); }
static ULONG WINAPI smi_Release( IIterable_IKeyValuePair_HSTRING_HSTRING *i ) { return sm_Release( &sm_from_iterable( i )->IMap_iface ); }
static HRESULT WINAPI smi_GetIids( IIterable_IKeyValuePair_HSTRING_HSTRING *i, ULONG *c, IID **id ) { return sm_GetIids( &sm_from_iterable( i )->IMap_iface, c, id ); }
static HRESULT WINAPI smi_GetRuntimeClassName( IIterable_IKeyValuePair_HSTRING_HSTRING *i, HSTRING *n ) { return sm_GetRuntimeClassName( &sm_from_iterable( i )->IMap_iface, n ); }
static HRESULT WINAPI smi_GetTrustLevel( IIterable_IKeyValuePair_HSTRING_HSTRING *i, TrustLevel *l ) { return sm_GetTrustLevel( &sm_from_iterable( i )->IMap_iface, l ); }

static HRESULT WINAPI smi_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                 IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct string_map *impl = sm_from_iterable( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = string_map_iter_create( impl->entries, impl->count, first );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl smi_vtbl =
{
    smi_QueryInterface,
    smi_AddRef,
    smi_Release,
    smi_GetIids,
    smi_GetRuntimeClassName,
    smi_GetTrustLevel,
    smi_First,
};

HRESULT webcore_string_map_create( IMap_HSTRING_HSTRING **out )
{
    struct string_map *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMap_iface.lpVtbl = &sm_vtbl;
    impl->IIterable_iface.lpVtbl = &smi_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IMap_iface, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = &impl->IMap_iface;
    return S_OK;
}

/* =====================================================================
 * Generic IVectorView<T*> + IIterable<T*> + IIterator<T*>
 * ===================================================================== */
struct wc_vec_vtbl
{
    HRESULT (WINAPI *QueryInterface)( void *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( void * );
    ULONG   (WINAPI *Release)( void * );
    HRESULT (WINAPI *GetIids)( void *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( void *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( void *, TrustLevel * );
    HRESULT (WINAPI *GetAt)( void *, UINT32, IUnknown ** );
    HRESULT (WINAPI *get_Size)( void *, UINT32 * );
    HRESULT (WINAPI *IndexOf)( void *, IUnknown *, UINT32 *, boolean * );
    HRESULT (WINAPI *GetMany)( void *, UINT32, UINT32, IUnknown **, UINT32 * );
};

struct wc_iterable_vtbl
{
    HRESULT (WINAPI *QueryInterface)( void *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( void * );
    ULONG   (WINAPI *Release)( void * );
    HRESULT (WINAPI *GetIids)( void *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( void *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( void *, TrustLevel * );
    HRESULT (WINAPI *First)( void *, void ** );
};

struct wc_iterator_vtbl
{
    HRESULT (WINAPI *QueryInterface)( void *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( void * );
    ULONG   (WINAPI *Release)( void * );
    HRESULT (WINAPI *GetIids)( void *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( void *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( void *, TrustLevel * );
    HRESULT (WINAPI *get_Current)( void *, IUnknown ** );
    HRESULT (WINAPI *get_HasCurrent)( void *, boolean * );
    HRESULT (WINAPI *MoveNext)( void *, boolean * );
    HRESULT (WINAPI *GetMany)( void *, UINT32, IUnknown **, UINT32 * );
};

struct wc_vec
{
    const struct wc_vec_vtbl *vec_vtbl;
    const struct wc_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_vec;
    IID iid_iterable;
    IID iid_iterator;
    IUnknown **items;
    UINT32 count;
};

struct wc_vec_iter
{
    const struct wc_iterator_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    struct wc_vec *vec;
    UINT32 idx;
};

static ULONG WINAPI wv_AddRef( void *i ) { return InterlockedIncrement( &((struct wc_vec *)i)->ref ); }
static ULONG WINAPI wv_Release( void *i )
{
    struct wc_vec *impl = i;
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release( impl->items[k] );
        free( impl->items );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wvi_QI( void *iface, REFIID iid, void **out )
{
    struct wc_vec_iter *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->vec->iid_iterator ))
    {
        *out = impl;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wvi_AddRef( void *i ) { return InterlockedIncrement( &((struct wc_vec_iter *)i)->ref ); }
static ULONG WINAPI wvi_Release( void *i )
{
    struct wc_vec_iter *impl = i;
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        wv_Release( impl->vec );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}
static HRESULT WINAPI wvi_GetIids( void *i, ULONG *c, IID **id )
{
    struct wc_vec_iter *impl = i;
    IID list[1] = { impl->vec->iid_iterator };
    return webcore_alloc_iids( list, 1, c, id );
}
static HRESULT WINAPI wvi_GetRCN( void *i, HSTRING *n ) { if (!n) return E_INVALIDARG; return WindowsCreateString( L"Windows.Foundation.Collections.IIterator`1", 42, n ); }
static HRESULT WINAPI wvi_GetTL( void *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI wvi_Current( void *i, IUnknown **v )
{
    struct wc_vec_iter *impl = i;
    if (!v) return E_POINTER;
    *v = NULL;
    if (impl->idx >= impl->vec->count) return E_BOUNDS;
    *v = impl->vec->items[impl->idx];
    if (*v) IUnknown_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI wvi_HasCurrent( void *i, boolean *v ) { struct wc_vec_iter *impl = i; if (!v) return E_POINTER; *v = impl->idx < impl->vec->count; return S_OK; }
static HRESULT WINAPI wvi_MoveNext( void *i, boolean *v )
{
    struct wc_vec_iter *impl = i;
    if (!v) return E_POINTER;
    if (impl->idx < impl->vec->count) impl->idx++;
    *v = impl->idx < impl->vec->count;
    return S_OK;
}
static HRESULT WINAPI wvi_GetMany( void *i, UINT32 cap, IUnknown **arr, UINT32 *act )
{
    struct wc_vec_iter *impl = i;
    UINT32 n = 0;
    if (!act || (cap && !arr)) return E_INVALIDARG;
    while (n < cap && impl->idx < impl->vec->count)
    {
        arr[n] = impl->vec->items[impl->idx++];
        if (arr[n]) IUnknown_AddRef( arr[n] );
        n++;
    }
    *act = n;
    return S_OK;
}

static const struct wc_iterator_vtbl wvi_vtbl =
{
    wvi_QI, wvi_AddRef, wvi_Release, wvi_GetIids, wvi_GetRCN, wvi_GetTL,
    wvi_Current, wvi_HasCurrent, wvi_MoveNext, wvi_GetMany,
};

static HRESULT WINAPI wv_QI( void *iface, REFIID iid, void **out )
{
    struct wc_vec *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->iid_vec ))
    {
        *out = &impl->vec_vtbl;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &impl->iid_iterable ))
    {
        *out = &impl->iter_vtbl;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static HRESULT WINAPI wv_GetIids( void *i, ULONG *c, IID **id )
{
    struct wc_vec *impl = i;
    IID list[2] = { impl->iid_vec, impl->iid_iterable };
    return webcore_alloc_iids( list, 2, c, id );
}
static HRESULT WINAPI wv_GetRCN( void *i, HSTRING *n ) { if (!n) return E_INVALIDARG; return WindowsCreateString( L"Windows.Foundation.Collections.IVectorView`1", 44, n ); }
static HRESULT WINAPI wv_GetTL( void *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI wv_GetAt( void *i, UINT32 idx, IUnknown **v )
{
    struct wc_vec *impl = i;
    if (!v) return E_POINTER;
    *v = NULL;
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx];
    if (*v) IUnknown_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI wv_Size( void *i, UINT32 *v ) { if (!v) return E_POINTER; *v = ((struct wc_vec *)i)->count; return S_OK; }
static HRESULT WINAPI wv_IndexOf( void *i, IUnknown *el, UINT32 *idx, boolean *found )
{
    struct wc_vec *impl = i;
    UINT32 k;
    if (!idx || !found) return E_POINTER;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == el) { *idx = k; *found = TRUE; return S_OK; }
    }
    *idx = 0;
    *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI wv_GetMany( void *i, UINT32 start, UINT32 cap, IUnknown **arr, UINT32 *act )
{
    struct wc_vec *impl = i;
    UINT32 n = 0;
    if (!act || (cap && !arr)) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        arr[n] = impl->items[start + n];
        if (arr[n]) IUnknown_AddRef( arr[n] );
        n++;
    }
    *act = n;
    return S_OK;
}

static const struct wc_vec_vtbl wv_vtbl =
{
    wv_QI, wv_AddRef, wv_Release, wv_GetIids, wv_GetRCN, wv_GetTL,
    wv_GetAt, wv_Size, wv_IndexOf, wv_GetMany,
};

static inline struct wc_vec *wv_from_iter( void *i ) { return CONTAINING_RECORD( i, struct wc_vec, iter_vtbl ); }
static HRESULT WINAPI wva_QI( void *i, REFIID iid, void **o ) { return wv_QI( wv_from_iter( i ), iid, o ); }
static ULONG WINAPI wva_AddRef( void *i ) { return wv_AddRef( wv_from_iter( i ) ); }
static ULONG WINAPI wva_Release( void *i ) { return wv_Release( wv_from_iter( i ) ); }
static HRESULT WINAPI wva_GetIids( void *i, ULONG *c, IID **id ) { return wv_GetIids( wv_from_iter( i ), c, id ); }
static HRESULT WINAPI wva_GetRCN( void *i, HSTRING *n ) { return wv_GetRCN( wv_from_iter( i ), n ); }
static HRESULT WINAPI wva_GetTL( void *i, TrustLevel *l ) { return wv_GetTL( wv_from_iter( i ), l ); }
static HRESULT WINAPI wva_First( void *i, void **out )
{
    struct wc_vec *vec = wv_from_iter( i );
    struct wc_vec_iter *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->vtbl = &wvi_vtbl;
    it->ref = 1;
    it->vec = vec;
    wv_AddRef( vec );
    CoCreateFreeThreadedMarshaler( (IUnknown *)it, &it->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = it;
    return S_OK;
}

static const struct wc_iterable_vtbl wva_vtbl =
{
    wva_QI, wva_AddRef, wva_Release, wva_GetIids, wva_GetRCN, wva_GetTL, wva_First,
};

HRESULT webcore_vector_view_create( REFIID iid_vec, REFIID iid_iterable, REFIID iid_iterator,
                                    IUnknown **items, UINT32 count, void **out )
{
    struct wc_vec *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->vec_vtbl = &wv_vtbl;
    impl->iter_vtbl = &wva_vtbl;
    impl->ref = 1;
    impl->iid_vec = *iid_vec;
    impl->iid_iterable = *iid_iterable;
    impl->iid_iterator = *iid_iterator;
    impl->count = count;
    if (count)
    {
        if (!(impl->items = malloc( count * sizeof(IUnknown *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (impl->items[i]) IUnknown_AddRef( impl->items[i] );
        }
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)impl, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Generic completed IAsyncOperation<T*>
 * ===================================================================== */
typedef HRESULT (WINAPI *wc_async_invoke_fn)( IUnknown *, void *, AsyncStatus );

struct wc_async_op_vtbl
{
    HRESULT (WINAPI *QueryInterface)( void *, REFIID, void ** );
    ULONG   (WINAPI *AddRef)( void * );
    ULONG   (WINAPI *Release)( void * );
    HRESULT (WINAPI *GetIids)( void *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( void *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( void *, TrustLevel * );
    HRESULT (WINAPI *put_Completed)( void *, IUnknown * );
    HRESULT (WINAPI *get_Completed)( void *, IUnknown ** );
    HRESULT (WINAPI *GetResults)( void *, IUnknown ** );
};

struct wc_async_op
{
    const struct wc_async_op_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    AsyncStatus status;
    HRESULT error_code;
    IUnknown *result;
    BOOL closed;
    BOOL handler_set;
    BOOL handler_invoked;
    IUnknown *handler;
};

static HRESULT WINAPI wa_QI( void *iface, REFIID iid, void **out )
{
    struct wc_async_op *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->iid_op ))
    {
        *out = impl;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wa_AddRef( void *iface ) { return InterlockedIncrement( &((struct wc_async_op *)iface)->ref ); }
static ULONG WINAPI wa_Release( void *iface )
{
    struct wc_async_op *impl = iface;
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->handler) IUnknown_Release( impl->handler );
        if (impl->result) IUnknown_Release( impl->result );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wa_GetIids( void *iface, ULONG *c, IID **iids )
{
    struct wc_async_op *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return webcore_alloc_iids( list, 2, c, iids );
}

static HRESULT WINAPI wa_GetRCN( void *iface, HSTRING *n )
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.IAsyncOperation`1", 36, n );
}

static HRESULT WINAPI wa_GetTL( void *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wa_put_Completed( void *iface, IUnknown *handler )
{
    struct wc_async_op *impl = iface;
    AsyncStatus st;
    BOOL invoke_now = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef( handler );
    st = impl->status;
    if (handler && st != Started && !impl->handler_invoked)
    {
        impl->handler_invoked = TRUE;
        invoke_now = TRUE;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (invoke_now)
    {
        void **vtbl = *(void ***)handler;
        IUnknown_AddRef( (IUnknown *)iface );
        IUnknown_AddRef( handler );
        ((wc_async_invoke_fn)vtbl[3])( handler, iface, st );
        IUnknown_Release( handler );
        IUnknown_Release( (IUnknown *)iface );
    }
    return S_OK;
}

static HRESULT WINAPI wa_get_Completed( void *iface, IUnknown **handler )
{
    struct wc_async_op *impl = iface;
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI wa_GetResults( void *iface, IUnknown **results )
{
    struct wc_async_op *impl = iface;
    HRESULT hr;
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    if (impl->status == Started) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    if (FAILED(impl->error_code)) { hr = impl->error_code; ReleaseSRWLockShared( &impl->lock ); return hr; }
    *results = impl->result;
    if (*results) IUnknown_AddRef( *results );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const struct wc_async_op_vtbl wa_vtbl =
{
    wa_QI, wa_AddRef, wa_Release, wa_GetIids, wa_GetRCN, wa_GetTL,
    wa_put_Completed, wa_get_Completed, wa_GetResults,
};

static inline struct wc_async_op *wa_from_info( IAsyncInfo *i ) { return CONTAINING_RECORD( i, struct wc_async_op, IAsyncInfo_iface ); }
static HRESULT WINAPI wai_QI( IAsyncInfo *i, REFIID iid, void **out ) { return wa_QI( wa_from_info( i ), iid, out ); }
static ULONG WINAPI wai_AddRef( IAsyncInfo *i ) { return wa_AddRef( wa_from_info( i ) ); }
static ULONG WINAPI wai_Release( IAsyncInfo *i ) { return wa_Release( wa_from_info( i ) ); }
static HRESULT WINAPI wai_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return wa_GetIids( wa_from_info( i ), c, id ); }
static HRESULT WINAPI wai_GetRCN( IAsyncInfo *i, HSTRING *n ) { return wa_GetRCN( wa_from_info( i ), n ); }
static HRESULT WINAPI wai_GetTL( IAsyncInfo *i, TrustLevel *l ) { return wa_GetTL( wa_from_info( i ), l ); }
static HRESULT WINAPI wai_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = wa_from_info( i )->id; return S_OK; }
static HRESULT WINAPI wai_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = wa_from_info( i )->status; return S_OK; }
static HRESULT WINAPI wai_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = wa_from_info( i )->error_code; return S_OK; }
static HRESULT WINAPI wai_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI wai_Close( IAsyncInfo *i )
{
    struct wc_async_op *impl = wa_from_info( i );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    if (impl->result) { IUnknown_Release( impl->result ); impl->result = NULL; }
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl wai_vtbl =
{
    wai_QI, wai_AddRef, wai_Release, wai_GetIids, wai_GetRCN, wai_GetTL,
    wai_get_Id, wai_get_Status, wai_get_ErrorCode, wai_Cancel, wai_Close,
};

/* Takes ownership of result reference (caller does not Release on success or failure). */
HRESULT webcore_async_op_create( REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out )
{
    struct wc_async_op *impl;
    if (!out) { if (result) IUnknown_Release( result ); return E_POINTER; }
    if (!(impl = calloc( 1, sizeof(*impl) ))) { if (result) IUnknown_Release( result ); return E_OUTOFMEMORY; }
    impl->vtbl = &wa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &wai_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &webcore_async_id );
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release( result );
    CoCreateFreeThreadedMarshaler( (IUnknown *)impl, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = impl;
    return S_OK;
}

HRESULT webcore_async_op_create_pending( REFIID iid_op, void **out )
{
    struct wc_async_op *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->vtbl = &wa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &wai_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &webcore_async_id );
    impl->iid_op = *iid_op;
    impl->error_code = S_OK;
    impl->status = Started;
    CoCreateFreeThreadedMarshaler( (IUnknown *)impl, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = impl;
    return S_OK;
}

/* Takes ownership of result reference. */
void webcore_async_op_complete( void *op, HRESULT hr_res, IUnknown *result )
{
    struct wc_async_op *impl = op;
    IUnknown *handler = NULL;
    AsyncStatus st;

    if (!impl)
    {
        if (result) IUnknown_Release( result );
        return;
    }

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->status == Started)
    {
        impl->error_code = hr_res;
        impl->status = SUCCEEDED(hr_res) ? Completed : Error;
        if (SUCCEEDED(hr_res)) impl->result = result;
        else if (result) IUnknown_Release( result );
        if (impl->handler && !impl->handler_invoked)
        {
            impl->handler_invoked = TRUE;
            handler = impl->handler;
            IUnknown_AddRef( handler );
        }
        st = impl->status;
    }
    else
    {
        if (result) IUnknown_Release( result );
        st = impl->status;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        void **vtbl = *(void ***)handler;
        IUnknown_AddRef( (IUnknown *)impl );
        ((wc_async_invoke_fn)vtbl[3])( handler, impl, st );
        IUnknown_Release( handler );
        IUnknown_Release( (IUnknown *)impl );
    }
}

/* =====================================================================
 * Completed IAsyncAction
 * ===================================================================== */
struct wc_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    BOOL closed;
    BOOL handler_set;
    IAsyncActionCompletedHandler *handler;
};

static inline struct wc_async_action *wact_from_iface( IAsyncAction *i ) { return CONTAINING_RECORD( i, struct wc_async_action, IAsyncAction_iface ); }
static inline struct wc_async_action *wact_from_info( IAsyncInfo *i ) { return CONTAINING_RECORD( i, struct wc_async_action, IAsyncInfo_iface ); }

static HRESULT WINAPI wact_QI( IAsyncAction *iface, REFIID iid, void **out )
{
    struct wc_async_action *impl = wact_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wact_AddRef( IAsyncAction *i ) { return InterlockedIncrement( &wact_from_iface( i )->ref ); }
static ULONG WINAPI wact_Release( IAsyncAction *i )
{
    struct wc_async_action *impl = wact_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
        free( impl );
        InterlockedDecrement( &webcore_module_ref );
    }
    return ref;
}

static HRESULT WINAPI wact_GetIids( IAsyncAction *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return webcore_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI wact_GetRCN( IAsyncAction *i, HSTRING *n ) { if (!n) return E_INVALIDARG; return WindowsCreateString( L"Windows.Foundation.IAsyncAction", 31, n ); }
static HRESULT WINAPI wact_GetTL( IAsyncAction *i, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI wact_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct wc_async_action *impl = wact_from_iface( iface );
    AsyncStatus st;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncActionCompletedHandler_AddRef( handler );
    st = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncAction_AddRef( iface );
        IAsyncActionCompletedHandler_AddRef( handler );
        IAsyncActionCompletedHandler_Invoke( handler, iface, st );
        IAsyncActionCompletedHandler_Release( handler );
        IAsyncAction_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI wact_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct wc_async_action *impl = wact_from_iface( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI wact_GetResults( IAsyncAction *iface )
{
    struct wc_async_action *impl = wact_from_iface( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = impl->closed ? RO_E_CLOSED : impl->error_code;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncActionVtbl wact_vtbl =
{
    wact_QI, wact_AddRef, wact_Release, wact_GetIids, wact_GetRCN, wact_GetTL,
    wact_put_Completed, wact_get_Completed, wact_GetResults,
};

static HRESULT WINAPI wacti_QI( IAsyncInfo *i, REFIID iid, void **o ) { return wact_QI( &wact_from_info( i )->IAsyncAction_iface, iid, o ); }
static ULONG WINAPI wacti_AddRef( IAsyncInfo *i ) { return wact_AddRef( &wact_from_info( i )->IAsyncAction_iface ); }
static ULONG WINAPI wacti_Release( IAsyncInfo *i ) { return wact_Release( &wact_from_info( i )->IAsyncAction_iface ); }
static HRESULT WINAPI wacti_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return wact_GetIids( &wact_from_info( i )->IAsyncAction_iface, c, id ); }
static HRESULT WINAPI wacti_GetRCN( IAsyncInfo *i, HSTRING *n ) { return wact_GetRCN( &wact_from_info( i )->IAsyncAction_iface, n ); }
static HRESULT WINAPI wacti_GetTL( IAsyncInfo *i, TrustLevel *l ) { return wact_GetTL( &wact_from_info( i )->IAsyncAction_iface, l ); }
static HRESULT WINAPI wacti_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = wact_from_info( i )->id; return S_OK; }
static HRESULT WINAPI wacti_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = wact_from_info( i )->status; return S_OK; }
static HRESULT WINAPI wacti_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = wact_from_info( i )->error_code; return S_OK; }
static HRESULT WINAPI wacti_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI wacti_Close( IAsyncInfo *i )
{
    struct wc_async_action *impl = wact_from_info( i );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl wacti_vtbl =
{
    wacti_QI, wacti_AddRef, wacti_Release, wacti_GetIids, wacti_GetRCN, wacti_GetTL,
    wacti_get_Id, wacti_get_Status, wacti_get_ErrorCode, wacti_Cancel, wacti_Close,
};

HRESULT webcore_async_action_create( HRESULT hr_res, IAsyncAction **out )
{
    struct wc_async_action *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &wact_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &wacti_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &webcore_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncAction_iface, &impl->ftm );
    InterlockedIncrement( &webcore_module_ref );
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}
