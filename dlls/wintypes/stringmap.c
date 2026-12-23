/*
 * Copyright 2026 Wine contributors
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
#include <stdlib.h>
#include <string.h>
#include <winstring.h>
#include <objbase.h>
#include <wine/debug.h>
#include <wine/list.h>
#include <activation.h>

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL( wintypes );

struct sm_entry
{
    HSTRING key;
    HSTRING value;
};

static HRESULT sm_entry_init( HSTRING key, HSTRING value, struct sm_entry *entry )
{
    HRESULT hr;
    entry->key = NULL;
    entry->value = NULL;
    if (FAILED(hr = WindowsDuplicateString( key, &entry->key ))) return hr;
    if (FAILED(hr = WindowsDuplicateString( value, &entry->value )))
    {
        WindowsDeleteString( entry->key );
        entry->key = NULL;
        return hr;
    }
    return S_OK;
}

static void sm_entry_clear( struct sm_entry *entry )
{
    WindowsDeleteString( entry->key );
    WindowsDeleteString( entry->value );
    entry->key = NULL;
    entry->value = NULL;
}

static struct sm_entry *sm_entries_lower_bound( struct sm_entry *entries, UINT32 size, HSTRING key, int *ret )
{
    struct sm_entry *begin = entries, *end = begin + size, *mid;
    int order = -1;

    while (begin < end)
    {
        mid = begin + (end - begin) / 2;
        WindowsCompareStringOrdinal( mid->key, key, &order );
        if (order < 0) begin = mid + 1;
        else if (order > 0) end = mid;
        else begin = end = mid;
    }

    *ret = order;
    return begin;
}

/***********************************************************************
 *      IKeyValuePair<HSTRING, HSTRING>
 */
struct sm_pair
{
    IKeyValuePair_HSTRING_HSTRING IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    struct sm_entry entry;
};

static inline struct sm_pair *impl_from_IKeyValuePair_HSTRING_HSTRING( IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct sm_pair, IKeyValuePair_HSTRING_HSTRING_iface );
}

static HRESULT WINAPI sm_pair_QueryInterface( IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = iface;
        IKeyValuePair_HSTRING_HSTRING_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sm_pair_AddRef( IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct sm_pair *impl = impl_from_IKeyValuePair_HSTRING_HSTRING( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sm_pair_Release( IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct sm_pair *impl = impl_from_IKeyValuePair_HSTRING_HSTRING( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        sm_entry_clear( &impl->entry );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sm_pair_GetIids( IKeyValuePair_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IKeyValuePair_HSTRING_HSTRING;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI sm_pair_GetRuntimeClassName( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI sm_pair_GetTrustLevel( IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sm_pair_get_Key( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *key )
{
    struct sm_pair *impl = impl_from_IKeyValuePair_HSTRING_HSTRING( iface );
    if (!key) return E_POINTER;
    return WindowsDuplicateString( impl->entry.key, key );
}

static HRESULT WINAPI sm_pair_get_Value( IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *value )
{
    struct sm_pair *impl = impl_from_IKeyValuePair_HSTRING_HSTRING( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->entry.value, value );
}

static const IKeyValuePair_HSTRING_HSTRINGVtbl sm_pair_vtbl =
{
    sm_pair_QueryInterface,
    sm_pair_AddRef,
    sm_pair_Release,
    sm_pair_GetIids,
    sm_pair_GetRuntimeClassName,
    sm_pair_GetTrustLevel,
    sm_pair_get_Key,
    sm_pair_get_Value,
};

static HRESULT sm_pair_create( const struct sm_entry *src, IKeyValuePair_HSTRING_HSTRING **out )
{
    struct sm_pair *impl;
    HRESULT hr;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &sm_pair_vtbl;
    impl->ref = 1;
    if (FAILED(hr = sm_entry_init( src->key, src->value, &impl->entry )))
    {
        free( impl );
        return hr;
    }
    *out = &impl->IKeyValuePair_HSTRING_HSTRING_iface;
    return S_OK;
}

/***********************************************************************
 *      StringMap view & iterator
 */
struct string_map;

struct sm_view
{
    IMapView_HSTRING_HSTRING IMapView_HSTRING_HSTRING_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    UINT32 size;
    struct sm_entry entries[1];
};

struct sm_iterator
{
    IIterator_IKeyValuePair_HSTRING_HSTRING IIterator_IKeyValuePair_HSTRING_HSTRING_iface;
    LONG ref;
    struct sm_view *view;
    UINT32 index;
};

static inline struct sm_iterator *impl_from_sm_iterator( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct sm_iterator, IIterator_IKeyValuePair_HSTRING_HSTRING_iface );
}

static HRESULT WINAPI sm_iterator_QueryInterface( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = iface;
        IIterator_IKeyValuePair_HSTRING_HSTRING_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sm_iterator_AddRef( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sm_iterator_Release( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IMapView_HSTRING_HSTRING_Release( &impl->view->IMapView_HSTRING_HSTRING_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sm_iterator_GetIids( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IIterator_IKeyValuePair_HSTRING_HSTRING;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI sm_iterator_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI sm_iterator_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sm_iterator_get_Current( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **value )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (impl->index >= impl->view->size) return E_BOUNDS;
    return sm_pair_create( &impl->view->entries[impl->index], value );
}

static HRESULT WINAPI sm_iterator_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *value )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    if (!value) return E_POINTER;
    *value = impl->index < impl->view->size;
    return S_OK;
}

static HRESULT WINAPI sm_iterator_MoveNext( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *value )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->view->size) impl->index++;
    *value = impl->index < impl->view->size;
    return S_OK;
}

static HRESULT WINAPI sm_iterator_GetMany( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 items_size,
                                           IKeyValuePair_HSTRING_HSTRING **items, UINT32 *count )
{
    struct sm_iterator *impl = impl_from_sm_iterator( iface );
    UINT32 i = 0;
    HRESULT hr = S_OK;

    if (!count) return E_POINTER;
    *count = 0;
    if (items_size && !items) return E_INVALIDARG;

    for (i = 0; i < items_size && impl->index < impl->view->size; i++, impl->index++)
    {
        if (FAILED(hr = sm_pair_create( &impl->view->entries[impl->index], &items[i] )))
        {
            while (i--) IKeyValuePair_HSTRING_HSTRING_Release( items[i] );
            return hr;
        }
    }
    *count = i;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl sm_iterator_vtbl =
{
    sm_iterator_QueryInterface,
    sm_iterator_AddRef,
    sm_iterator_Release,
    sm_iterator_GetIids,
    sm_iterator_GetRuntimeClassName,
    sm_iterator_GetTrustLevel,
    sm_iterator_get_Current,
    sm_iterator_get_HasCurrent,
    sm_iterator_MoveNext,
    sm_iterator_GetMany,
};

static HRESULT sm_view_create( const struct sm_entry *entries, UINT32 size, IMapView_HSTRING_HSTRING **out );

static inline struct sm_view *impl_from_sm_view( IMapView_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct sm_view, IMapView_HSTRING_HSTRING_iface );
}

static HRESULT WINAPI sm_view_QueryInterface( IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct sm_view *impl = impl_from_sm_view( iface );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMapView_HSTRING_HSTRING ))
    {
        *out = &impl->IMapView_HSTRING_HSTRING_iface;
        IMapView_HSTRING_HSTRING_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface;
        IIterable_IKeyValuePair_HSTRING_HSTRING_AddRef( &impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sm_view_AddRef( IMapView_HSTRING_HSTRING *iface )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sm_view_Release( IMapView_HSTRING_HSTRING *iface )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->size; i++)
            sm_entry_clear( &impl->entries[i] );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sm_view_GetIids( IMapView_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( 2 * sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMapView_HSTRING_HSTRING;
    out[1] = IID_IIterable_IKeyValuePair_HSTRING_HSTRING;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI sm_view_GetRuntimeClassName( IMapView_HSTRING_HSTRING *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    *class_name = NULL;
    return S_OK;
}

static HRESULT WINAPI sm_view_GetTrustLevel( IMapView_HSTRING_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sm_view_Lookup( IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    struct sm_entry *entry;
    int order;

    if (!value) return E_POINTER;
    *value = NULL;
    entry = sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    if (!entry || order) return E_BOUNDS;
    return WindowsDuplicateString( entry->value, value );
}

static HRESULT WINAPI sm_view_get_Size( IMapView_HSTRING_HSTRING *iface, UINT32 *size )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    if (!size) return E_POINTER;
    *size = impl->size;
    return S_OK;
}

static HRESULT WINAPI sm_view_HasKey( IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    int order;

    if (!found) return E_POINTER;
    sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    *found = !order;
    return S_OK;
}

static HRESULT WINAPI sm_view_Split( IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first, IMapView_HSTRING_HSTRING **second )
{
    struct sm_view *impl = impl_from_sm_view( iface );
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_POINTER;
    *first = NULL;
    *second = NULL;
    if (impl->size <= 1) return S_OK;

    mid = impl->size / 2;
    if (FAILED(hr = sm_view_create( impl->entries, mid, first ))) return hr;
    if (FAILED(hr = sm_view_create( impl->entries + mid, impl->size - mid, second )))
    {
        IMapView_HSTRING_HSTRING_Release( *first );
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const IMapView_HSTRING_HSTRINGVtbl sm_view_vtbl =
{
    sm_view_QueryInterface,
    sm_view_AddRef,
    sm_view_Release,
    sm_view_GetIids,
    sm_view_GetRuntimeClassName,
    sm_view_GetTrustLevel,
    sm_view_Lookup,
    sm_view_get_Size,
    sm_view_HasKey,
    sm_view_Split,
};

DEFINE_IINSPECTABLE_( sm_view_iterable, IIterable_IKeyValuePair_HSTRING_HSTRING, struct sm_view,
                      sm_view_from_iterable, IIterable_IKeyValuePair_HSTRING_HSTRING_iface, &impl->IMapView_HSTRING_HSTRING_iface );

static HRESULT WINAPI sm_view_iterable_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                              IIterator_IKeyValuePair_HSTRING_HSTRING **value )
{
    struct sm_view *impl = sm_view_from_iterable( iface );
    struct sm_iterator *iter;

    if (!value) return E_POINTER;
    *value = NULL;

    iter = calloc( 1, sizeof(*iter) );
    if (!iter) return E_OUTOFMEMORY;
    iter->IIterator_IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &sm_iterator_vtbl;
    iter->ref = 1;
    iter->view = impl;
    IMapView_HSTRING_HSTRING_AddRef( &impl->IMapView_HSTRING_HSTRING_iface );
    *value = &iter->IIterator_IKeyValuePair_HSTRING_HSTRING_iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl sm_view_iterable_vtbl =
{
    sm_view_iterable_QueryInterface,
    sm_view_iterable_AddRef,
    sm_view_iterable_Release,
    sm_view_iterable_GetIids,
    sm_view_iterable_GetRuntimeClassName,
    sm_view_iterable_GetTrustLevel,
    sm_view_iterable_First,
};

static HRESULT sm_view_create( const struct sm_entry *entries, UINT32 size, IMapView_HSTRING_HSTRING **out )
{
    struct sm_view *impl;
    UINT32 i;
    HRESULT hr;

    impl = calloc( 1, offsetof( struct sm_view, entries[size] ) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IMapView_HSTRING_HSTRING_iface.lpVtbl = &sm_view_vtbl;
    impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &sm_view_iterable_vtbl;
    impl->ref = 1;
    impl->size = size;

    for (i = 0; i < size; i++)
    {
        if (FAILED(hr = sm_entry_init( entries[i].key, entries[i].value, &impl->entries[i] )))
        {
            while (i--) sm_entry_clear( &impl->entries[i] );
            free( impl );
            return hr;
        }
    }

    *out = &impl->IMapView_HSTRING_HSTRING_iface;
    return S_OK;
}

/***********************************************************************
 *      Windows.Foundation.Collections.StringMap
 */
struct sm_event_handler
{
    struct list entry;
    INT64 token;
    IMapChangedEventHandler_HSTRING_HSTRING *handler;
};

struct string_map
{
    IMap_HSTRING_HSTRING IMap_HSTRING_HSTRING_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_IKeyValuePair_HSTRING_HSTRING_iface;
    IObservableMap_HSTRING_HSTRING IObservableMap_HSTRING_HSTRING_iface;
    LONG ref;
    IUnknown *ftm;

    SRWLOCK lock;
    UINT32 size;
    UINT32 capacity;
    struct sm_entry *entries;

    SRWLOCK event_lock;
    struct list event_handlers;
    INT64 next_token;
};

static inline struct string_map *impl_from_IMap_HSTRING_HSTRING( IMap_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, IMap_HSTRING_HSTRING_iface );
}

static void string_map_fire_map_changed( struct string_map *impl, CollectionChange change, HSTRING key )
{
    IMapChangedEventHandler_HSTRING_HSTRING **snap = NULL;
    IMapChangedEventArgs_HSTRING *args = NULL;
    struct sm_event_handler *entry;
    size_t count = 0, i = 0, j;

    AcquireSRWLockShared( &impl->event_lock );
    count = list_count( &impl->event_handlers );
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (snap)
        {
            LIST_FOR_EACH_ENTRY( entry, &impl->event_handlers, struct sm_event_handler, entry )
            {
                IMapChangedEventHandler_HSTRING_HSTRING_AddRef( entry->handler );
                snap[i++] = entry->handler;
            }
        }
    }
    ReleaseSRWLockShared( &impl->event_lock );

    if (!snap || !i)
    {
        free( snap );
        return;
    }

    if (SUCCEEDED(map_changed_event_args_create( change, key, &args )))
    {
        IMap_HSTRING_HSTRING_AddRef( &impl->IMap_HSTRING_HSTRING_iface );
        for (j = 0; j < i; j++)
            IMapChangedEventHandler_HSTRING_HSTRING_Invoke( snap[j], &impl->IObservableMap_HSTRING_HSTRING_iface, args );
        IMap_HSTRING_HSTRING_Release( &impl->IMap_HSTRING_HSTRING_iface );
        IMapChangedEventArgs_HSTRING_Release( args );
    }

    for (j = 0; j < i; j++)
        IMapChangedEventHandler_HSTRING_HSTRING_Release( snap[j] );
    free( snap );
}

static HRESULT WINAPI string_map_QueryInterface( IMap_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );

    TRACE( "(%p, %s, %p)\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMap_HSTRING_HSTRING ))
    {
        *out = &impl->IMap_HSTRING_HSTRING_iface;
        IMap_HSTRING_HSTRING_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    {
        *out = &impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface;
        IIterable_IKeyValuePair_HSTRING_HSTRING_AddRef( &impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IObservableMap_HSTRING_HSTRING ))
    {
        *out = &impl->IObservableMap_HSTRING_HSTRING_iface;
        IObservableMap_HSTRING_HSTRING_AddRef( &impl->IObservableMap_HSTRING_HSTRING_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
    {
        IUnknown *ftm = ReadPointerAcquire( (void *volatile *)&impl->ftm );
        if (!ftm)
        {
            HRESULT hr = CoCreateFreeThreadedMarshaler( (IUnknown *)iface, &ftm );
            if (FAILED(hr)) return hr;
            if (InterlockedCompareExchangePointer( (void *volatile *)&impl->ftm, ftm, NULL ))
            {
                IUnknown_Release( ftm );
                ftm = ReadPointerAcquire( (void *volatile *)&impl->ftm );
            }
        }
        return IUnknown_QueryInterface( ftm, iid, out );
    }

    WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI string_map_AddRef( IMap_HSTRING_HSTRING *iface )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI string_map_Release( IMap_HSTRING_HSTRING *iface )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        struct sm_event_handler *entry, *next;
        UINT32 i;

        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->event_handlers, struct sm_event_handler, entry )
        {
            list_remove( &entry->entry );
            IMapChangedEventHandler_HSTRING_HSTRING_Release( entry->handler );
            free( entry );
        }
        for (i = 0; i < impl->size; i++)
            sm_entry_clear( &impl->entries[i] );
        free( impl->entries );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI string_map_GetIids( IMap_HSTRING_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( 3 * sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMap_HSTRING_HSTRING;
    out[1] = IID_IIterable_IKeyValuePair_HSTRING_HSTRING;
    out[2] = IID_IObservableMap_HSTRING_HSTRING;
    *iid_count = 3;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI string_map_GetRuntimeClassName( IMap_HSTRING_HSTRING *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.StringMap";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI string_map_GetTrustLevel( IMap_HSTRING_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI string_map_Lookup( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    struct sm_entry *entry;
    HRESULT hr;
    int order;

    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    entry = sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    if (!entry || order)
        hr = E_BOUNDS;
    else
        hr = WindowsDuplicateString( entry->value, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI string_map_get_Size( IMap_HSTRING_HSTRING *iface, UINT32 *size )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    if (!size) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->size;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI string_map_HasKey( IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    int order;

    if (!found) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    *found = !order;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI string_map_GetView( IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **view )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    HRESULT hr;

    if (!view) return E_POINTER;
    *view = NULL;

    AcquireSRWLockShared( &impl->lock );
    hr = sm_view_create( impl->entries, impl->size, view );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI string_map_Insert( IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    struct sm_entry *entry, copy;
    boolean was_replaced = FALSE;
    HRESULT hr;
    int order;

    if (!replaced) return E_POINTER;
    *replaced = FALSE;

    if (FAILED(hr = sm_entry_init( key, value, &copy ))) return hr;

    AcquireSRWLockExclusive( &impl->lock );
    entry = sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    if (order == 0 && entry)
    {
        sm_entry_clear( entry );
        *entry = copy;
        was_replaced = TRUE;
    }
    else
    {
        if (impl->size == impl->capacity)
        {
            UINT32 new_cap = impl->capacity ? impl->capacity * 3 / 2 : 16;
            struct sm_entry *tmp = realloc( impl->entries, new_cap * sizeof(*tmp) );
            if (!tmp)
            {
                ReleaseSRWLockExclusive( &impl->lock );
                sm_entry_clear( &copy );
                return E_OUTOFMEMORY;
            }
            impl->entries = tmp;
            impl->capacity = new_cap;
            entry = sm_entries_lower_bound( impl->entries, impl->size, key, &order );
        }
        memmove( entry + 1, entry, (impl->entries + impl->size - entry) * sizeof(*entry) );
        *entry = copy;
        impl->size++;
        was_replaced = FALSE;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    *replaced = was_replaced;
    string_map_fire_map_changed( impl, was_replaced ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, key );
    return S_OK;
}

static HRESULT WINAPI string_map_Remove( IMap_HSTRING_HSTRING *iface, HSTRING key )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    struct sm_entry *entry;
    int order;

    AcquireSRWLockExclusive( &impl->lock );
    entry = sm_entries_lower_bound( impl->entries, impl->size, key, &order );
    if (!entry || order)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    sm_entry_clear( entry );
    impl->size--;
    memmove( entry, entry + 1, (impl->entries + impl->size - entry) * sizeof(*entry) );
    ReleaseSRWLockExclusive( &impl->lock );

    string_map_fire_map_changed( impl, CollectionChange_ItemRemoved, key );
    return S_OK;
}

static HRESULT WINAPI string_map_Clear( IMap_HSTRING_HSTRING *iface )
{
    struct string_map *impl = impl_from_IMap_HSTRING_HSTRING( iface );
    struct sm_entry *entries;
    UINT32 size;

    AcquireSRWLockExclusive( &impl->lock );
    entries = impl->entries;
    size = impl->size;
    impl->entries = NULL;
    impl->size = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    while (size) sm_entry_clear( &entries[--size] );
    free( entries );

    string_map_fire_map_changed( impl, CollectionChange_Reset, NULL );
    return S_OK;
}

static const IMap_HSTRING_HSTRINGVtbl string_map_vtbl =
{
    string_map_QueryInterface,
    string_map_AddRef,
    string_map_Release,
    string_map_GetIids,
    string_map_GetRuntimeClassName,
    string_map_GetTrustLevel,
    string_map_Lookup,
    string_map_get_Size,
    string_map_HasKey,
    string_map_GetView,
    string_map_Insert,
    string_map_Remove,
    string_map_Clear,
};

DEFINE_IINSPECTABLE_( string_map_iterable, IIterable_IKeyValuePair_HSTRING_HSTRING, struct string_map,
                      string_map_from_iterable, IIterable_IKeyValuePair_HSTRING_HSTRING_iface, &impl->IMap_HSTRING_HSTRING_iface );

static HRESULT WINAPI string_map_iterable_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                                 IIterator_IKeyValuePair_HSTRING_HSTRING **value )
{
    struct string_map *impl = string_map_from_iterable( iface );
    IMapView_HSTRING_HSTRING *view = NULL;
    IIterable_IKeyValuePair_HSTRING_HSTRING *view_iter = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;

    if (FAILED(hr = string_map_GetView( &impl->IMap_HSTRING_HSTRING_iface, &view ))) return hr;
    hr = IMapView_HSTRING_HSTRING_QueryInterface( view, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&view_iter );
    IMapView_HSTRING_HSTRING_Release( view );
    if (FAILED(hr)) return hr;

    hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First( view_iter, value );
    IIterable_IKeyValuePair_HSTRING_HSTRING_Release( view_iter );
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl string_map_iterable_vtbl =
{
    string_map_iterable_QueryInterface,
    string_map_iterable_AddRef,
    string_map_iterable_Release,
    string_map_iterable_GetIids,
    string_map_iterable_GetRuntimeClassName,
    string_map_iterable_GetTrustLevel,
    string_map_iterable_First,
};

DEFINE_IINSPECTABLE( string_map_observable, IObservableMap_HSTRING_HSTRING, struct string_map, IMap_HSTRING_HSTRING_iface );

static HRESULT WINAPI string_map_observable_add_MapChanged( IObservableMap_HSTRING_HSTRING *iface,
                                                            IMapChangedEventHandler_HSTRING_HSTRING *handler,
                                                            EventRegistrationToken *token )
{
    struct string_map *impl = impl_from_IObservableMap_HSTRING_HSTRING( iface );
    struct sm_event_handler *entry;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;
    IMapChangedEventHandler_HSTRING_HSTRING_AddRef( handler );
    entry->handler = handler;

    AcquireSRWLockExclusive( &impl->event_lock );
    entry->token = ++impl->next_token;
    list_add_tail( &impl->event_handlers, &entry->entry );
    ReleaseSRWLockExclusive( &impl->event_lock );

    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI string_map_observable_remove_MapChanged( IObservableMap_HSTRING_HSTRING *iface,
                                                               EventRegistrationToken token )
{
    struct string_map *impl = impl_from_IObservableMap_HSTRING_HSTRING( iface );
    struct sm_event_handler *entry, *found = NULL;

    AcquireSRWLockExclusive( &impl->event_lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->event_handlers, struct sm_event_handler, entry )
    {
        if (entry->token == token.value)
        {
            list_remove( &entry->entry );
            found = entry;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->event_lock );

    if (found)
    {
        IMapChangedEventHandler_HSTRING_HSTRING_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static const IObservableMap_HSTRING_HSTRINGVtbl string_map_observable_vtbl =
{
    string_map_observable_QueryInterface,
    string_map_observable_AddRef,
    string_map_observable_Release,
    string_map_observable_GetIids,
    string_map_observable_GetRuntimeClassName,
    string_map_observable_GetTrustLevel,
    string_map_observable_add_MapChanged,
    string_map_observable_remove_MapChanged,
};

static HRESULT string_map_create( IInspectable **out )
{
    struct string_map *impl;

    if (!out) return E_POINTER;
    *out = NULL;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->IMap_HSTRING_HSTRING_iface.lpVtbl = &string_map_vtbl;
    impl->IIterable_IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &string_map_iterable_vtbl;
    impl->IObservableMap_HSTRING_HSTRING_iface.lpVtbl = &string_map_observable_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    InitializeSRWLock( &impl->event_lock );
    list_init( &impl->event_handlers );

    *out = (IInspectable *)&impl->IMap_HSTRING_HSTRING_iface;
    return S_OK;
}

static HRESULT WINAPI sm_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI sm_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI sm_factory_Release( IActivationFactory *iface ) { return 1; }

static HRESULT WINAPI sm_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI sm_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.StringMap";
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI sm_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sm_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    TRACE( "(%p, %p)\n", iface, instance );
    return string_map_create( instance );
}

static const IActivationFactoryVtbl sm_factory_vtbl =
{
    sm_factory_QueryInterface,
    sm_factory_AddRef,
    sm_factory_Release,
    sm_factory_GetIids,
    sm_factory_GetRuntimeClassName,
    sm_factory_GetTrustLevel,
    sm_factory_ActivateInstance,
};

static IActivationFactory sm_factory = { &sm_factory_vtbl };
IActivationFactory *string_map_factory = &sm_factory;
