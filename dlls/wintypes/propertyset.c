/*
 * Copyright 2024 Vibhav Pant
 * Copyright 2026 Wine Contributors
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
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL( wintypes );

/***********************************************************************
 *      IMapChangedEventArgs<HSTRING>
 */
struct map_changed_event_args
{
    IMapChangedEventArgs_HSTRING IMapChangedEventArgs_HSTRING_iface;
    LONG ref;
    CollectionChange change;
    HSTRING key;
};

static inline struct map_changed_event_args *impl_from_IMapChangedEventArgs_HSTRING( IMapChangedEventArgs_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct map_changed_event_args, IMapChangedEventArgs_HSTRING_iface );
}

static HRESULT STDMETHODCALLTYPE map_changed_args_QueryInterface( IMapChangedEventArgs_HSTRING *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IMapChangedEventArgs_HSTRING ))
    {
        *out = iface;
        IMapChangedEventArgs_HSTRING_AddRef( iface );
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE map_changed_args_AddRef( IMapChangedEventArgs_HSTRING *iface )
{
    struct map_changed_event_args *impl = impl_from_IMapChangedEventArgs_HSTRING( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG STDMETHODCALLTYPE map_changed_args_Release( IMapChangedEventArgs_HSTRING *iface )
{
    struct map_changed_event_args *impl = impl_from_IMapChangedEventArgs_HSTRING( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->key );
        free( impl );
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE map_changed_args_GetIids( IMapChangedEventArgs_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMapChangedEventArgs_HSTRING;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE map_changed_args_GetRuntimeClassName( IMapChangedEventArgs_HSTRING *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    *class_name = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE map_changed_args_GetTrustLevel( IMapChangedEventArgs_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE map_changed_args_get_CollectionChanged( IMapChangedEventArgs_HSTRING *iface, CollectionChange *value )
{
    struct map_changed_event_args *impl = impl_from_IMapChangedEventArgs_HSTRING( iface );
    if (!value) return E_POINTER;
    *value = impl->change;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE map_changed_args_get_Key( IMapChangedEventArgs_HSTRING *iface, HSTRING *key )
{
    struct map_changed_event_args *impl = impl_from_IMapChangedEventArgs_HSTRING( iface );
    if (!key) return E_POINTER;
    return WindowsDuplicateString( impl->key, key );
}

static const IMapChangedEventArgs_HSTRINGVtbl map_changed_args_vtbl =
{
    map_changed_args_QueryInterface,
    map_changed_args_AddRef,
    map_changed_args_Release,
    map_changed_args_GetIids,
    map_changed_args_GetRuntimeClassName,
    map_changed_args_GetTrustLevel,
    map_changed_args_get_CollectionChanged,
    map_changed_args_get_Key,
};

HRESULT map_changed_event_args_create( CollectionChange change, HSTRING key, IMapChangedEventArgs_HSTRING **out )
{
    struct map_changed_event_args *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->IMapChangedEventArgs_HSTRING_iface.lpVtbl = &map_changed_args_vtbl;
    impl->ref = 1;
    impl->change = change;
    if (key && FAILED(hr = WindowsDuplicateString( key, &impl->key )))
    {
        free( impl );
        return hr;
    }

    *out = &impl->IMapChangedEventArgs_HSTRING_iface;
    return S_OK;
}

/***********************************************************************
 *      PropertySet & ValueSet
 */
struct ps_event_handler
{
    struct list entry;
    INT64 token;
    IMapChangedEventHandler_HSTRING_IInspectable *handler;
};

struct propertyset
{
    IPropertySet IPropertySet_iface;
    IObservableMap_HSTRING_IInspectable IObservableMap_HSTRING_IInspectable_iface;
    IMap_HSTRING_IInspectable IMap_HSTRING_IInspectable_iface;
    LONG ref;
    BOOL agile;
    BOOL is_valueset;

    IInspectable *map_inner;
    IMap_HSTRING_IInspectable *inner_map;
    IUnknown *ftm;

    SRWLOCK event_lock;
    struct list event_handlers;
    INT64 next_token;
};

static inline struct propertyset *impl_from_IPropertySet( IPropertySet *iface )
{
    return CONTAINING_RECORD( iface, struct propertyset, IPropertySet_iface );
}

static HRESULT STDMETHODCALLTYPE propertyset_QueryInterface( IPropertySet *iface, REFIID iid, void **out )
{
    struct propertyset *impl = impl_from_IPropertySet( iface );

    TRACE( "(%p, %s, %p)\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (!impl->agile && IsEqualGUID( iid, &IID_IAgileObject ))
        return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPropertySet ) ||
        (impl->agile && IsEqualGUID( iid, &IID_IAgileObject )))
    {
        *out = iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }
    else if (IsEqualGUID( iid, &IID_IObservableMap_HSTRING_IInspectable ))
    {
        *out = &impl->IObservableMap_HSTRING_IInspectable_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }
    else if (IsEqualGUID( iid, &IID_IMap_HSTRING_IInspectable ))
    {
        *out = &impl->IMap_HSTRING_IInspectable_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }
    else if (impl->agile && IsEqualGUID( iid, &IID_IMarshal ))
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

    if (SUCCEEDED(IInspectable_QueryInterface( impl->map_inner, iid, out ))) return S_OK;

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE propertyset_AddRef( IPropertySet *iface )
{
    struct propertyset *impl = impl_from_IPropertySet( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG STDMETHODCALLTYPE propertyset_Release( IPropertySet *iface )
{
    struct propertyset *impl = impl_from_IPropertySet( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        struct ps_event_handler *entry, *next;

        /* guard against re-entry if inner releases an outer iface */
        InterlockedIncrement( &impl->ref );
        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->event_handlers, struct ps_event_handler, entry )
        {
            list_remove( &entry->entry );
            IMapChangedEventHandler_HSTRING_IInspectable_Release( entry->handler );
            free( entry );
        }
        if (impl->ftm) IUnknown_Release( impl->ftm );
        IInspectable_Release( impl->map_inner );
        free( impl );
    }

    return ref;
}

static HRESULT STDMETHODCALLTYPE propertyset_GetIids( IPropertySet *iface, ULONG *iid_count, IID **iids )
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( 4 * sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IPropertySet;
    out[1] = IID_IObservableMap_HSTRING_IInspectable;
    out[2] = IID_IMap_HSTRING_IInspectable;
    out[3] = IID_IIterable_IKeyValuePair_HSTRING_IInspectable;
    *iid_count = 4;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propertyset_GetRuntimeClassName( IPropertySet *iface, HSTRING *class_name )
{
    struct propertyset *impl = impl_from_IPropertySet( iface );
    static const WCHAR ps_name[] = L"Windows.Foundation.Collections.PropertySet";
    static const WCHAR vs_name[] = L"Windows.Foundation.Collections.ValueSet";
    if (!class_name) return E_POINTER;
    if (impl->is_valueset)
        return WindowsCreateString( vs_name, ARRAY_SIZE(vs_name) - 1, class_name );
    return WindowsCreateString( ps_name, ARRAY_SIZE(ps_name) - 1, class_name );
}

static HRESULT STDMETHODCALLTYPE propertyset_GetTrustLevel( IPropertySet *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static const IPropertySetVtbl propertyset_vtbl =
{
    /* IUnknown */
    propertyset_QueryInterface,
    propertyset_AddRef,
    propertyset_Release,
    /* IInspectable */
    propertyset_GetIids,
    propertyset_GetRuntimeClassName,
    propertyset_GetTrustLevel,
};

static void propertyset_fire_map_changed( struct propertyset *impl, CollectionChange change, HSTRING key )
{
    IMapChangedEventHandler_HSTRING_IInspectable **snap = NULL;
    IMapChangedEventArgs_HSTRING *args = NULL;
    struct ps_event_handler *entry;
    size_t count = 0, i = 0;

    AcquireSRWLockShared( &impl->event_lock );
    count = list_count( &impl->event_handlers );
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (snap)
        {
            LIST_FOR_EACH_ENTRY( entry, &impl->event_handlers, struct ps_event_handler, entry )
            {
                IMapChangedEventHandler_HSTRING_IInspectable_AddRef( entry->handler );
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
        IPropertySet_AddRef( &impl->IPropertySet_iface );
        for (size_t j = 0; j < i; j++)
            IMapChangedEventHandler_HSTRING_IInspectable_Invoke( snap[j], &impl->IObservableMap_HSTRING_IInspectable_iface, args );
        IPropertySet_Release( &impl->IPropertySet_iface );
        IMapChangedEventArgs_HSTRING_Release( args );
    }

    for (size_t j = 0; j < i; j++)
        IMapChangedEventHandler_HSTRING_IInspectable_Release( snap[j] );
    free( snap );
}

DEFINE_IINSPECTABLE( propertyset_IObservableMap, IObservableMap_HSTRING_IInspectable, struct propertyset, IPropertySet_iface );

static HRESULT STDMETHODCALLTYPE propertyset_IObservableMap_add_MapChanged( IObservableMap_HSTRING_IInspectable *iface,
                                                                            IMapChangedEventHandler_HSTRING_IInspectable *handler,
                                                                            EventRegistrationToken *token )
{
    struct propertyset *impl = impl_from_IObservableMap_HSTRING_IInspectable( iface );
    struct ps_event_handler *entry;

    TRACE( "(%p, %p, %p)\n", iface, handler, token );

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;

    IMapChangedEventHandler_HSTRING_IInspectable_AddRef( handler );
    entry->handler = handler;

    AcquireSRWLockExclusive( &impl->event_lock );
    entry->token = ++impl->next_token;
    list_add_tail( &impl->event_handlers, &entry->entry );
    ReleaseSRWLockExclusive( &impl->event_lock );

    token->value = entry->token;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE propertyset_IObservableMap_remove_MapChanged( IObservableMap_HSTRING_IInspectable *iface, EventRegistrationToken token )
{
    struct propertyset *impl = impl_from_IObservableMap_HSTRING_IInspectable( iface );
    struct ps_event_handler *entry, *found = NULL;

    TRACE( "(%p, %I64d)\n", iface, token.value );

    AcquireSRWLockExclusive( &impl->event_lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->event_handlers, struct ps_event_handler, entry )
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
        IMapChangedEventHandler_HSTRING_IInspectable_Release( found->handler );
        free( found );
    }
    return S_OK;
}

const static IObservableMap_HSTRING_IInspectableVtbl propertyset_IObservableMap_vtbl =
{
    /* IUnknown */
    propertyset_IObservableMap_QueryInterface,
    propertyset_IObservableMap_AddRef,
    propertyset_IObservableMap_Release,
    /* IInspectable */
    propertyset_IObservableMap_GetIids,
    propertyset_IObservableMap_GetRuntimeClassName,
    propertyset_IObservableMap_GetTrustLevel,
    /* IObservableMap<HSTRING, IInspectable*> */
    propertyset_IObservableMap_add_MapChanged,
    propertyset_IObservableMap_remove_MapChanged,
};

static BOOL valueset_is_serializable_property_type( PropertyType type )
{
    switch (type)
    {
    case PropertyType_Empty:
    case PropertyType_UInt8:
    case PropertyType_Int16:
    case PropertyType_UInt16:
    case PropertyType_Int32:
    case PropertyType_UInt32:
    case PropertyType_Int64:
    case PropertyType_UInt64:
    case PropertyType_Single:
    case PropertyType_Double:
    case PropertyType_Char16:
    case PropertyType_Boolean:
    case PropertyType_String:
    case PropertyType_DateTime:
    case PropertyType_TimeSpan:
    case PropertyType_Point:
    case PropertyType_Size:
    case PropertyType_Rect:
    case PropertyType_Guid:
    case PropertyType_UInt8Array:
    case PropertyType_Int16Array:
    case PropertyType_UInt16Array:
    case PropertyType_Int32Array:
    case PropertyType_UInt32Array:
    case PropertyType_Int64Array:
    case PropertyType_UInt64Array:
    case PropertyType_SingleArray:
    case PropertyType_DoubleArray:
    case PropertyType_Char16Array:
    case PropertyType_BooleanArray:
    case PropertyType_StringArray:
    case PropertyType_DateTimeArray:
    case PropertyType_TimeSpanArray:
    case PropertyType_PointArray:
    case PropertyType_SizeArray:
    case PropertyType_RectArray:
    case PropertyType_GuidArray:
        return TRUE;
    default:
        return FALSE;
    }
}

static HRESULT valueset_validate_value( IInspectable *value, IUnknown *root_unk, UINT32 depth )
{
    IPropertyValue *pv = NULL;
    IPropertySet *nested_ps = NULL;
    HRESULT hr;

    if (!value)
        return S_OK;

    if (depth >= 32)
        return TYPE_E_TYPEMISMATCH;

    if (SUCCEEDED(IInspectable_QueryInterface( value, &IID_IPropertyValue, (void **)&pv )))
    {
        PropertyType type = PropertyType_OtherType;
        hr = IPropertyValue_get_Type( pv, &type );
        IPropertyValue_Release( pv );
        if (FAILED(hr)) return hr;
        return valueset_is_serializable_property_type( type ) ? S_OK : TYPE_E_TYPEMISMATCH;
    }

    if (SUCCEEDED(IInspectable_QueryInterface( value, &IID_IPropertySet, (void **)&nested_ps )))
    {
        IUnknown *val_unk = NULL;
        IIterable_IKeyValuePair_HSTRING_IInspectable *iterable = NULL;
        IIterator_IKeyValuePair_HSTRING_IInspectable *iter = NULL;
        boolean has_cur = FALSE;

        if (SUCCEEDED(IPropertySet_QueryInterface( nested_ps, &IID_IUnknown, (void **)&val_unk )))
        {
            BOOL is_cycle = (val_unk == root_unk);
            IUnknown_Release( val_unk );
            if (is_cycle)
            {
                IPropertySet_Release( nested_ps );
                return TYPE_E_TYPEMISMATCH;
            }
        }

        hr = IPropertySet_QueryInterface( nested_ps, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable, (void **)&iterable );
        if (SUCCEEDED(hr))
            hr = IIterable_IKeyValuePair_HSTRING_IInspectable_First( iterable, &iter );
        if (SUCCEEDED(hr))
            hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_HasCurrent( iter, &has_cur );

        while (SUCCEEDED(hr) && has_cur)
        {
            IKeyValuePair_HSTRING_IInspectable *pair = NULL;
            IInspectable *child_val = NULL;

            if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_Current( iter, &pair )))
                break;
            hr = IKeyValuePair_HSTRING_IInspectable_get_Value( pair, &child_val );
            IKeyValuePair_HSTRING_IInspectable_Release( pair );

            if (SUCCEEDED(hr))
                hr = valueset_validate_value( child_val, root_unk, depth + 1 );
            if (child_val) IInspectable_Release( child_val );
            if (FAILED(hr)) break;

            hr = IIterator_IKeyValuePair_HSTRING_IInspectable_MoveNext( iter, &has_cur );
        }

        if (iter) IIterator_IKeyValuePair_HSTRING_IInspectable_Release( iter );
        if (iterable) IIterable_IKeyValuePair_HSTRING_IInspectable_Release( iterable );
        IPropertySet_Release( nested_ps );
        return hr;
    }

    return TYPE_E_TYPEMISMATCH;
}

DEFINE_IINSPECTABLE( propertyset_IMap, IMap_HSTRING_IInspectable, struct propertyset, IPropertySet_iface );

static HRESULT STDMETHODCALLTYPE propertyset_IMap_Lookup( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    return IMap_HSTRING_IInspectable_Lookup( impl->inner_map, key, value );
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_get_Size( IMap_HSTRING_IInspectable *iface, UINT32 *size )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    return IMap_HSTRING_IInspectable_get_Size( impl->inner_map, size );
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_HasKey( IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    return IMap_HSTRING_IInspectable_HasKey( impl->inner_map, key, found );
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_GetView( IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    return IMap_HSTRING_IInspectable_GetView( impl->inner_map, view );
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_Insert( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *value, boolean *replaced )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    boolean was_replaced = FALSE;
    HRESULT hr;

    if (!replaced) return E_POINTER;

    if (impl->is_valueset)
    {
        hr = valueset_validate_value( value, (IUnknown *)&impl->IPropertySet_iface, 0 );
        if (FAILED(hr)) return hr;
    }

    hr = IMap_HSTRING_IInspectable_Insert( impl->inner_map, key, value, &was_replaced );
    if (SUCCEEDED(hr))
    {
        *replaced = was_replaced;
        propertyset_fire_map_changed( impl, was_replaced ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, key );
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_Remove( IMap_HSTRING_IInspectable *iface, HSTRING key )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    HRESULT hr;

    hr = IMap_HSTRING_IInspectable_Remove( impl->inner_map, key );
    if (SUCCEEDED(hr))
        propertyset_fire_map_changed( impl, CollectionChange_ItemRemoved, key );
    return hr;
}

static HRESULT STDMETHODCALLTYPE propertyset_IMap_Clear( IMap_HSTRING_IInspectable *iface )
{
    struct propertyset *impl = impl_from_IMap_HSTRING_IInspectable( iface );
    HRESULT hr;

    hr = IMap_HSTRING_IInspectable_Clear( impl->inner_map );
    if (SUCCEEDED(hr))
        propertyset_fire_map_changed( impl, CollectionChange_Reset, NULL );
    return hr;
}

static const IMap_HSTRING_IInspectableVtbl propertyset_IMap_vtbl =
{
    propertyset_IMap_QueryInterface,
    propertyset_IMap_AddRef,
    propertyset_IMap_Release,
    propertyset_IMap_GetIids,
    propertyset_IMap_GetRuntimeClassName,
    propertyset_IMap_GetTrustLevel,
    propertyset_IMap_Lookup,
    propertyset_IMap_get_Size,
    propertyset_IMap_HasKey,
    propertyset_IMap_GetView,
    propertyset_IMap_Insert,
    propertyset_IMap_Remove,
    propertyset_IMap_Clear,
};

static HRESULT property_set_create_ex( BOOL agile, BOOL is_valueset, IPropertySet **out )
{
    static const struct map_iids iids =
    {
        .map = &IID_IMap_HSTRING_IInspectable,
        .view = &IID_IMapView_HSTRING_IInspectable,
        .iterable = &IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
        .iterator = &IID_IIterator_IKeyValuePair_HSTRING_IInspectable,
        .pair = &IID_IKeyValuePair_HSTRING_IInspectable,
    };
    struct propertyset *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl)
        return E_OUTOFMEMORY;

    impl->IPropertySet_iface.lpVtbl = &propertyset_vtbl;
    impl->IObservableMap_HSTRING_IInspectable_iface.lpVtbl = &propertyset_IObservableMap_vtbl;
    impl->IMap_HSTRING_IInspectable_iface.lpVtbl = &propertyset_IMap_vtbl;
    impl->ref = 1;
    impl->agile = agile;
    impl->is_valueset = is_valueset;
    InitializeSRWLock( &impl->event_lock );
    list_init( &impl->event_handlers );

    if (agile)
        hr = multi_threaded_map_create( &iids, (IInspectable *)&impl->IPropertySet_iface, &impl->map_inner );
    else
        hr = single_threaded_map_create( &iids, (IInspectable *)&impl->IPropertySet_iface, &impl->map_inner );

    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    hr = IInspectable_QueryInterface( impl->map_inner, &IID_IMap_HSTRING_IInspectable, (void **)&impl->inner_map );
    if (FAILED(hr))
    {
        IInspectable_Release( impl->map_inner );
        free( impl );
        return hr;
    }
    /* Release the outer reference taken by inner map's QI so there is no reference cycle */
    IMap_HSTRING_IInspectable_Release( impl->inner_map );

    *out = &impl->IPropertySet_iface;
    return S_OK;
}

HRESULT property_set_create_internal( BOOL agile, IPropertySet **out )
{
    return property_set_create_ex( agile, FALSE, out );
}

HRESULT WINAPI RoCreateNonAgilePropertySet( IPropertySet **property_set )
{
    TRACE( "(%p)\n", property_set );
    if (!property_set) return E_POINTER;
    return property_set_create_internal( FALSE, property_set );
}

struct propertyset_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    BOOL is_valueset;
};

static inline struct propertyset_factory *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct propertyset_factory, IActivationFactory_iface );
}

static HRESULT STDMETHODCALLTYPE factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    TRACE( "(%p, %s, %p)\n", iface, debugstr_guid( iid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( &IID_IUnknown, iid ) ||
        IsEqualGUID( &IID_IInspectable, iid ) ||
        IsEqualGUID( &IID_IAgileObject, iid ) ||
        IsEqualGUID( &IID_IActivationFactory, iid ))
    {
        *out = iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    FIXME( "%s not implemented, return E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE factory_AddRef( IActivationFactory *iface )
{
    struct propertyset_factory *impl = impl_from_IActivationFactory( iface );
    TRACE( "(%p)\n", iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG STDMETHODCALLTYPE factory_Release( IActivationFactory *iface )
{
    struct propertyset_factory *impl = impl_from_IActivationFactory( iface );
    TRACE( "(%p)\n", iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT STDMETHODCALLTYPE factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    struct propertyset_factory *impl = impl_from_IActivationFactory( iface );
    static const WCHAR ps_name[] = L"Windows.Foundation.Collections.PropertySet";
    static const WCHAR vs_name[] = L"Windows.Foundation.Collections.ValueSet";
    if (!class_name) return E_POINTER;
    if (impl->is_valueset)
        return WindowsCreateString( vs_name, ARRAY_SIZE(vs_name) - 1, class_name );
    return WindowsCreateString( ps_name, ARRAY_SIZE(ps_name) - 1, class_name );
}

static HRESULT STDMETHODCALLTYPE factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct propertyset_factory *impl = impl_from_IActivationFactory( iface );
    IPropertySet *ps = NULL;
    HRESULT hr;

    TRACE( "(%p, %p)\n", iface, instance );
    if (!instance) return E_POINTER;
    *instance = NULL;

    hr = property_set_create_ex( TRUE, impl->is_valueset, &ps );
    if (SUCCEEDED(hr))
        *instance = (IInspectable *)ps;
    return hr;
}

static const IActivationFactoryVtbl propertyset_factory_vtbl =
{
    /* IUnknown */
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory */
    factory_ActivateInstance,
};

static struct propertyset_factory propertyset_factory =
{
    {&propertyset_factory_vtbl},
    1,
    FALSE
};

static struct propertyset_factory valueset_factory =
{
    {&propertyset_factory_vtbl},
    1,
    TRUE
};

IActivationFactory *property_set_factory = &propertyset_factory.IActivationFactory_iface;
IActivationFactory *value_set_factory = &valueset_factory.IActivationFactory_iface;

/***********************************************************************
 *      IPropertySetSerializer & RoCreatePropertySetSerializer
 */
#define PSS_MAGIC   0x31535057u  /* 'WPS1' */
#define PSS_VERSION 1u
#define PSS_MAX_DEPTH 32u

enum pss_entry_kind
{
    PSS_KIND_EMPTY       = 0,
    PSS_KIND_PROPVAL     = 1,
    PSS_KIND_PROPERTYSET = 2,
};

struct byte_vec
{
    BYTE *data;
    size_t len;
    size_t cap;
};

static BOOL bv_write( struct byte_vec *bv, const void *src, size_t n )
{
    if (bv->len + n < bv->len) return FALSE;
    if (bv->len + n > bv->cap)
    {
        size_t new_cap;
        BYTE *tmp;

        if (bv->cap > ((size_t)-1) / 2) return FALSE;
        new_cap = bv->cap ? bv->cap * 2 : 256;
        while (new_cap < bv->len + n)
        {
            if (new_cap > ((size_t)-1) / 2) return FALSE;
            new_cap *= 2;
        }
        tmp = realloc( bv->data, new_cap );
        if (!tmp) return FALSE;
        bv->data = tmp;
        bv->cap = new_cap;
    }
    if (n) memcpy( bv->data + bv->len, src, n );
    bv->len += n;
    return TRUE;
}

static BOOL bv_write_u8( struct byte_vec *bv, BYTE v ) { return bv_write( bv, &v, 1 ); }
static BOOL bv_write_u32( struct byte_vec *bv, UINT32 v ) { return bv_write( bv, &v, sizeof(v) ); }

static BOOL bv_write_hstring( struct byte_vec *bv, HSTRING hstr )
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer( hstr, &len );
    if (!bv_write_u32( bv, len )) return FALSE;
    if (len && !bv_write( bv, buf, (size_t)len * sizeof(WCHAR) )) return FALSE;
    return TRUE;
}

static HRESULT serialize_property_value( struct byte_vec *bv, IPropertyValue *pv )
{
    PropertyType type;
    HRESULT hr;

    if (FAILED(hr = IPropertyValue_get_Type( pv, &type )))
        return hr;
    if (!bv_write_u32( bv, (UINT32)type ))
        return E_OUTOFMEMORY;

    switch (type)
    {
    case PropertyType_Empty:
        return S_OK;
    case PropertyType_UInt8:
    {
        BYTE v;
        if (FAILED(hr = IPropertyValue_GetUInt8( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Int16:
    {
        INT16 v;
        if (FAILED(hr = IPropertyValue_GetInt16( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_UInt16:
    {
        UINT16 v;
        if (FAILED(hr = IPropertyValue_GetUInt16( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Int32:
    {
        INT32 v;
        if (FAILED(hr = IPropertyValue_GetInt32( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_UInt32:
    {
        UINT32 v;
        if (FAILED(hr = IPropertyValue_GetUInt32( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Int64:
    {
        INT64 v;
        if (FAILED(hr = IPropertyValue_GetInt64( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_UInt64:
    {
        UINT64 v;
        if (FAILED(hr = IPropertyValue_GetUInt64( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Single:
    {
        FLOAT v;
        if (FAILED(hr = IPropertyValue_GetSingle( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Double:
    {
        DOUBLE v;
        if (FAILED(hr = IPropertyValue_GetDouble( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Char16:
    {
        WCHAR v;
        if (FAILED(hr = IPropertyValue_GetChar16( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Boolean:
    {
        boolean v;
        if (FAILED(hr = IPropertyValue_GetBoolean( pv, &v ))) return hr;
        return bv_write_u8( bv, v ? 1 : 0 ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_String:
    {
        HSTRING s = NULL;
        BOOL ok;
        if (FAILED(hr = IPropertyValue_GetString( pv, &s ))) return hr;
        ok = bv_write_hstring( bv, s );
        WindowsDeleteString( s );
        return ok ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Guid:
    {
        GUID v;
        if (FAILED(hr = IPropertyValue_GetGuid( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_DateTime:
    {
        DateTime v;
        if (FAILED(hr = IPropertyValue_GetDateTime( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_TimeSpan:
    {
        TimeSpan v;
        if (FAILED(hr = IPropertyValue_GetTimeSpan( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Point:
    {
        Point v;
        if (FAILED(hr = IPropertyValue_GetPoint( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Size:
    {
        Size v;
        if (FAILED(hr = IPropertyValue_GetSize( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
    case PropertyType_Rect:
    {
        Rect v;
        if (FAILED(hr = IPropertyValue_GetRect( pv, &v ))) return hr;
        return bv_write( bv, &v, sizeof(v) ) ? S_OK : E_OUTOFMEMORY;
    }
#define SERIALIZE_ARRAY_CASE(pt, elem_type, getter) \
    case pt: \
    { \
        UINT32 count = 0; \
        elem_type *arr = NULL; \
        BOOL ok; \
        if (FAILED(hr = IPropertyValue_##getter( pv, &count, &arr ))) return hr; \
        ok = bv_write_u32( bv, count ) && (!count || bv_write( bv, arr, (size_t)count * sizeof(elem_type) )); \
        CoTaskMemFree( arr ); \
        return ok ? S_OK : E_OUTOFMEMORY; \
    }
    SERIALIZE_ARRAY_CASE( PropertyType_UInt8Array, BYTE, GetUInt8Array )
    SERIALIZE_ARRAY_CASE( PropertyType_Int16Array, INT16, GetInt16Array )
    SERIALIZE_ARRAY_CASE( PropertyType_UInt16Array, UINT16, GetUInt16Array )
    SERIALIZE_ARRAY_CASE( PropertyType_Int32Array, INT32, GetInt32Array )
    SERIALIZE_ARRAY_CASE( PropertyType_UInt32Array, UINT32, GetUInt32Array )
    SERIALIZE_ARRAY_CASE( PropertyType_Int64Array, INT64, GetInt64Array )
    SERIALIZE_ARRAY_CASE( PropertyType_UInt64Array, UINT64, GetUInt64Array )
    SERIALIZE_ARRAY_CASE( PropertyType_SingleArray, FLOAT, GetSingleArray )
    SERIALIZE_ARRAY_CASE( PropertyType_DoubleArray, DOUBLE, GetDoubleArray )
    SERIALIZE_ARRAY_CASE( PropertyType_Char16Array, WCHAR, GetChar16Array )
    SERIALIZE_ARRAY_CASE( PropertyType_BooleanArray, boolean, GetBooleanArray )
    SERIALIZE_ARRAY_CASE( PropertyType_GuidArray, GUID, GetGuidArray )
    SERIALIZE_ARRAY_CASE( PropertyType_DateTimeArray, DateTime, GetDateTimeArray )
    SERIALIZE_ARRAY_CASE( PropertyType_TimeSpanArray, TimeSpan, GetTimeSpanArray )
    SERIALIZE_ARRAY_CASE( PropertyType_PointArray, Point, GetPointArray )
    SERIALIZE_ARRAY_CASE( PropertyType_SizeArray, Size, GetSizeArray )
    SERIALIZE_ARRAY_CASE( PropertyType_RectArray, Rect, GetRectArray )
#undef SERIALIZE_ARRAY_CASE
    case PropertyType_StringArray:
    {
        UINT32 count = 0, i;
        HSTRING *arr = NULL;
        BOOL ok;
        if (FAILED(hr = IPropertyValue_GetStringArray( pv, &count, &arr ))) return hr;
        ok = bv_write_u32( bv, count );
        for (i = 0; i < count; i++)
        {
            if (ok) ok = bv_write_hstring( bv, arr[i] );
            WindowsDeleteString( arr[i] );
        }
        CoTaskMemFree( arr );
        return ok ? S_OK : E_OUTOFMEMORY;
    }
    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

static HRESULT serialize_property_set( struct byte_vec *bv, IPropertySet *ps, unsigned int depth )
{
    IIterable_IKeyValuePair_HSTRING_IInspectable *iterable = NULL;
    IIterator_IKeyValuePair_HSTRING_IInspectable *iter = NULL;
    size_t count_off;
    UINT32 actual_count = 0;
    boolean has_cur = FALSE;
    HRESULT hr;

    if (depth > PSS_MAX_DEPTH)
        return E_FAIL;

    count_off = bv->len;
    if (!bv_write_u32( bv, 0 ))
        return E_OUTOFMEMORY;

    if (FAILED(hr = IPropertySet_QueryInterface( ps, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable, (void **)&iterable )))
        return hr;
    hr = IIterable_IKeyValuePair_HSTRING_IInspectable_First( iterable, &iter );
    IIterable_IKeyValuePair_HSTRING_IInspectable_Release( iterable );
    if (FAILED(hr)) return hr;

    hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_HasCurrent( iter, &has_cur );
    while (SUCCEEDED(hr) && has_cur)
    {
        IKeyValuePair_HSTRING_IInspectable *pair = NULL;
        HSTRING key = NULL;
        IInspectable *val = NULL;

        if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_Current( iter, &pair )))
            break;

        hr = IKeyValuePair_HSTRING_IInspectable_get_Key( pair, &key );
        if (SUCCEEDED(hr))
            hr = IKeyValuePair_HSTRING_IInspectable_get_Value( pair, &val );
        IKeyValuePair_HSTRING_IInspectable_Release( pair );

        if (SUCCEEDED(hr) && !bv_write_hstring( bv, key ))
            hr = E_OUTOFMEMORY;
        WindowsDeleteString( key );

        if (SUCCEEDED(hr))
        {
            if (!val)
            {
                if (!bv_write_u8( bv, PSS_KIND_EMPTY )) hr = E_OUTOFMEMORY;
            }
            else
            {
                IPropertyValue *pv = NULL;
                IPropertySet *nested = NULL;

                if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertySet, (void **)&nested )))
                {
                    if (!bv_write_u8( bv, PSS_KIND_PROPERTYSET ))
                        hr = E_OUTOFMEMORY;
                    else
                        hr = serialize_property_set( bv, nested, depth + 1 );
                    IPropertySet_Release( nested );
                }
                else if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )))
                {
                    if (!bv_write_u8( bv, PSS_KIND_PROPVAL ))
                        hr = E_OUTOFMEMORY;
                    else
                        hr = serialize_property_value( bv, pv );
                    IPropertyValue_Release( pv );
                }
                else
                {
                    hr = TYPE_E_TYPEMISMATCH;
                }
            }
        }
        if (val) IInspectable_Release( val );
        if (FAILED(hr)) break;

        actual_count++;
        hr = IIterator_IKeyValuePair_HSTRING_IInspectable_MoveNext( iter, &has_cur );
    }

    IIterator_IKeyValuePair_HSTRING_IInspectable_Release( iter );
    if (SUCCEEDED(hr))
        memcpy( bv->data + count_off, &actual_count, sizeof(actual_count) );
    return hr;
}

struct byte_reader
{
    const BYTE *data;
    size_t len;
    size_t pos;
};

static BOOL br_read( struct byte_reader *br, void *dst, size_t n )
{
    if (n > br->len - br->pos) return FALSE;
    if (n) memcpy( dst, br->data + br->pos, n );
    br->pos += n;
    return TRUE;
}

static BOOL br_read_u8( struct byte_reader *br, BYTE *v ) { return br_read( br, v, 1 ); }
static BOOL br_read_u32( struct byte_reader *br, UINT32 *v ) { return br_read( br, v, sizeof(*v) ); }

static HRESULT br_read_hstring( struct byte_reader *br, HSTRING *out )
{
    UINT32 len = 0;
    size_t bytes;

    *out = NULL;
    if (!br_read_u32( br, &len )) return E_FAIL;
    if (!len) return S_OK;
    if (len > (br->len - br->pos) / sizeof(WCHAR)) return E_FAIL;
    bytes = (size_t)len * sizeof(WCHAR);
    {
        HRESULT hr = WindowsCreateString( (const WCHAR *)(br->data + br->pos), len, out );
        if (SUCCEEDED(hr)) br->pos += bytes;
        return hr;
    }
}

static HRESULT deserialize_property_value( struct byte_reader *br, IInspectable **out )
{
    UINT32 raw_type = 0;
    HRESULT hr;

    *out = NULL;
    if (!br_read_u32( br, &raw_type )) return E_FAIL;

    switch ((PropertyType)raw_type)
    {
    case PropertyType_Empty:
        return S_OK;
    case PropertyType_UInt8:
    {
        BYTE v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateUInt8( property_value_statics_iface, v, out );
    }
    case PropertyType_Int16:
    {
        INT16 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateInt16( property_value_statics_iface, v, out );
    }
    case PropertyType_UInt16:
    {
        UINT16 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateUInt16( property_value_statics_iface, v, out );
    }
    case PropertyType_Int32:
    {
        INT32 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateInt32( property_value_statics_iface, v, out );
    }
    case PropertyType_UInt32:
    {
        UINT32 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateUInt32( property_value_statics_iface, v, out );
    }
    case PropertyType_Int64:
    {
        INT64 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateInt64( property_value_statics_iface, v, out );
    }
    case PropertyType_UInt64:
    {
        UINT64 v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateUInt64( property_value_statics_iface, v, out );
    }
    case PropertyType_Single:
    {
        FLOAT v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateSingle( property_value_statics_iface, v, out );
    }
    case PropertyType_Double:
    {
        DOUBLE v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateDouble( property_value_statics_iface, v, out );
    }
    case PropertyType_Char16:
    {
        WCHAR v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateChar16( property_value_statics_iface, v, out );
    }
    case PropertyType_Boolean:
    {
        BYTE v;
        if (!br_read_u8( br, &v )) return E_FAIL;
        return IPropertyValueStatics_CreateBoolean( property_value_statics_iface, v ? TRUE : FALSE, out );
    }
    case PropertyType_String:
    {
        HSTRING s = NULL;
        if (FAILED(hr = br_read_hstring( br, &s ))) return hr;
        hr = IPropertyValueStatics_CreateString( property_value_statics_iface, s, out );
        WindowsDeleteString( s );
        return hr;
    }
    case PropertyType_Guid:
    {
        GUID v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateGuid( property_value_statics_iface, v, out );
    }
    case PropertyType_DateTime:
    {
        DateTime v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateDateTime( property_value_statics_iface, v, out );
    }
    case PropertyType_TimeSpan:
    {
        TimeSpan v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateTimeSpan( property_value_statics_iface, v, out );
    }
    case PropertyType_Point:
    {
        Point v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreatePoint( property_value_statics_iface, v, out );
    }
    case PropertyType_Size:
    {
        Size v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateSize( property_value_statics_iface, v, out );
    }
    case PropertyType_Rect:
    {
        Rect v;
        if (!br_read( br, &v, sizeof(v) )) return E_FAIL;
        return IPropertyValueStatics_CreateRect( property_value_statics_iface, v, out );
    }
#define DESERIALIZE_ARRAY_CASE(pt, elem_type, creator) \
    case pt: \
    { \
        UINT32 count = 0; \
        elem_type *arr = NULL; \
        if (!br_read_u32( br, &count )) return E_FAIL; \
        if (count > (br->len - br->pos) / sizeof(elem_type)) return E_FAIL; \
        if (count) \
        { \
            arr = malloc( (size_t)count * sizeof(elem_type) ); \
            if (!arr) return E_OUTOFMEMORY; \
            br_read( br, arr, (size_t)count * sizeof(elem_type) ); \
        } \
        hr = IPropertyValueStatics_##creator( property_value_statics_iface, count, arr, out ); \
        free( arr ); \
        return hr; \
    }
    DESERIALIZE_ARRAY_CASE( PropertyType_UInt8Array, BYTE, CreateUInt8Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_Int16Array, INT16, CreateInt16Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_UInt16Array, UINT16, CreateUInt16Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_Int32Array, INT32, CreateInt32Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_UInt32Array, UINT32, CreateUInt32Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_Int64Array, INT64, CreateInt64Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_UInt64Array, UINT64, CreateUInt64Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_SingleArray, FLOAT, CreateSingleArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_DoubleArray, DOUBLE, CreateDoubleArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_Char16Array, WCHAR, CreateChar16Array )
    DESERIALIZE_ARRAY_CASE( PropertyType_BooleanArray, boolean, CreateBooleanArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_GuidArray, GUID, CreateGuidArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_DateTimeArray, DateTime, CreateDateTimeArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_TimeSpanArray, TimeSpan, CreateTimeSpanArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_PointArray, Point, CreatePointArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_SizeArray, Size, CreateSizeArray )
    DESERIALIZE_ARRAY_CASE( PropertyType_RectArray, Rect, CreateRectArray )
#undef DESERIALIZE_ARRAY_CASE
    case PropertyType_StringArray:
    {
        UINT32 count = 0, i;
        HSTRING *arr = NULL;
        if (!br_read_u32( br, &count )) return E_FAIL;
        if (count > (br->len - br->pos) / sizeof(UINT32)) return E_FAIL;
        if (count && !(arr = calloc( count, sizeof(HSTRING) ))) return E_OUTOFMEMORY;
        hr = S_OK;
        for (i = 0; i < count && SUCCEEDED(hr); i++)
            hr = br_read_hstring( br, &arr[i] );
        if (SUCCEEDED(hr))
            hr = IPropertyValueStatics_CreateStringArray( property_value_statics_iface, count, arr, out );
        for (i = 0; i < count; i++)
            WindowsDeleteString( arr[i] );
        free( arr );
        return hr;
    }
    default:
        return E_FAIL;
    }
}

static HRESULT deserialize_property_set( struct byte_reader *br, IPropertySet *ps, unsigned int depth )
{
    IMap_HSTRING_IInspectable *map = NULL;
    UINT32 count = 0, i;
    HRESULT hr;

    if (depth > PSS_MAX_DEPTH) return E_FAIL;
    if (!br_read_u32( br, &count )) return E_FAIL;
    if (count > br->len - br->pos) return E_FAIL;

    if (FAILED(hr = IPropertySet_QueryInterface( ps, &IID_IMap_HSTRING_IInspectable, (void **)&map )))
        return hr;

    for (i = 0; i < count; i++)
    {
        HSTRING key = NULL;
        BYTE kind = 0;
        IInspectable *val = NULL;
        boolean replaced = FALSE;

        if (FAILED(hr = br_read_hstring( br, &key ))) break;
        if (!br_read_u8( br, &kind ))
        {
            WindowsDeleteString( key );
            hr = E_FAIL;
            break;
        }

        if (kind == PSS_KIND_EMPTY)
        {
            val = NULL;
        }
        else if (kind == PSS_KIND_PROPVAL)
        {
            hr = deserialize_property_value( br, &val );
        }
        else if (kind == PSS_KIND_PROPERTYSET)
        {
            IPropertySet *nested = NULL;
            hr = property_set_create_internal( TRUE, &nested );
            if (SUCCEEDED(hr))
            {
                hr = deserialize_property_set( br, nested, depth + 1 );
                if (SUCCEEDED(hr))
                    val = (IInspectable *)nested;
                else
                    IPropertySet_Release( nested );
            }
        }
        else
        {
            hr = E_FAIL;
        }

        if (SUCCEEDED(hr))
            hr = IMap_HSTRING_IInspectable_Insert( map, key, val, &replaced );

        if (val) IInspectable_Release( val );
        WindowsDeleteString( key );
        if (FAILED(hr)) break;
    }

    IMap_HSTRING_IInspectable_Release( map );
    return hr;
}

static HRESULT WINAPI pss_QueryInterface( IPropertySetSerializer *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID( riid, &IID_IUnknown ) ||
        IsEqualIID( riid, &IID_IInspectable ) ||
        IsEqualIID( riid, &IID_IAgileObject ) ||
        IsEqualIID( riid, &IID_IPropertySetSerializer ))
    {
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI pss_AddRef( IPropertySetSerializer *iface ) { return 2; }
static ULONG WINAPI pss_Release( IPropertySetSerializer *iface ) { return 1; }

static HRESULT WINAPI pss_GetIids( IPropertySetSerializer *iface, ULONG *iid_count, IID **iids )
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc( sizeof(IID) );
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IPropertySetSerializer;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI pss_GetRuntimeClassName( IPropertySetSerializer *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Storage.Streams.PropertySetSerializer";
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI pss_GetTrustLevel( IPropertySetSerializer *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pss_Serialize( IPropertySetSerializer *iface, IPropertySet *property_set, IBuffer **result )
{
    struct byte_vec bv = {0};
    IBuffer *buf = NULL;
    IBufferByteAccess *access = NULL;
    BYTE *dst = NULL;
    HRESULT hr;

    TRACE( "(%p, %p, %p)\n", iface, property_set, result );

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!property_set) return E_INVALIDARG;

    if (!bv_write_u32( &bv, PSS_MAGIC ) || !bv_write_u32( &bv, PSS_VERSION ))
    {
        free( bv.data );
        return E_OUTOFMEMORY;
    }

    hr = serialize_property_set( &bv, property_set, 0 );
    if (SUCCEEDED(hr))
    {
        if (bv.len > 0x7fffffffu)
            hr = E_OUTOFMEMORY;
        else
            hr = buffer_create_with_capacity( (UINT32)bv.len, &buf );
    }
    if (SUCCEEDED(hr) && bv.len > 0)
    {
        hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&access );
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer( access, &dst );
            IBufferByteAccess_Release( access );
        }
        if (SUCCEEDED(hr))
        {
            memcpy( dst, bv.data, bv.len );
            hr = IBuffer_put_Length( buf, (UINT32)bv.len );
        }
    }

    free( bv.data );
    if (FAILED(hr))
    {
        if (buf) IBuffer_Release( buf );
        return hr;
    }

    *result = buf;
    return S_OK;
}

static HRESULT WINAPI pss_Deserialize( IPropertySetSerializer *iface, IPropertySet *property_set, IBuffer *buffer )
{
    IBufferByteAccess *access = NULL;
    IPropertySet *staging = NULL;
    IMap_HSTRING_IInspectable *dst_map = NULL;
    IIterable_IKeyValuePair_HSTRING_IInspectable *iterable = NULL;
    IIterator_IKeyValuePair_HSTRING_IInspectable *iter = NULL;
    struct byte_reader br;
    UINT32 len = 0, magic = 0, version = 0;
    BYTE *src = NULL;
    boolean has_cur = FALSE;
    HRESULT hr;

    TRACE( "(%p, %p, %p)\n", iface, property_set, buffer );

    if (!property_set || !buffer)
        return E_INVALIDARG;

    if (FAILED(hr = IBuffer_get_Length( buffer, &len )))
        return hr;
    if (FAILED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access )))
        return hr;
    hr = IBufferByteAccess_Buffer( access, &src );
    IBufferByteAccess_Release( access );
    if (FAILED(hr)) return hr;
    if (len && !src) return E_FAIL;

    br.data = src;
    br.len = len;
    br.pos = 0;

    if (!br_read_u32( &br, &magic ) || !br_read_u32( &br, &version ) ||
        magic != PSS_MAGIC || version != PSS_VERSION)
        return E_FAIL;

    /* Stage into a temporary PropertySet so corrupt/trailing-byte input never partially mutates caller's map. */
    if (FAILED(hr = property_set_create_internal( TRUE, &staging )))
        return hr;

    hr = deserialize_property_set( &br, staging, 0 );
    if (SUCCEEDED(hr) && br.pos != br.len)
        hr = E_FAIL;

    if (SUCCEEDED(hr))
        hr = IPropertySet_QueryInterface( property_set, &IID_IMap_HSTRING_IInspectable, (void **)&dst_map );
    if (SUCCEEDED(hr))
        hr = IPropertySet_QueryInterface( staging, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable, (void **)&iterable );
    if (SUCCEEDED(hr))
        hr = IIterable_IKeyValuePair_HSTRING_IInspectable_First( iterable, &iter );
    if (SUCCEEDED(hr))
        hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_HasCurrent( iter, &has_cur );

    while (SUCCEEDED(hr) && has_cur)
    {
        IKeyValuePair_HSTRING_IInspectable *pair = NULL;
        HSTRING key = NULL;
        IInspectable *val = NULL;
        boolean replaced = FALSE;

        if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_IInspectable_get_Current( iter, &pair )))
            break;
        hr = IKeyValuePair_HSTRING_IInspectable_get_Key( pair, &key );
        if (SUCCEEDED(hr))
            hr = IKeyValuePair_HSTRING_IInspectable_get_Value( pair, &val );
        IKeyValuePair_HSTRING_IInspectable_Release( pair );

        if (SUCCEEDED(hr))
            hr = IMap_HSTRING_IInspectable_Insert( dst_map, key, val, &replaced );
        if (val) IInspectable_Release( val );
        WindowsDeleteString( key );
        if (FAILED(hr)) break;
        hr = IIterator_IKeyValuePair_HSTRING_IInspectable_MoveNext( iter, &has_cur );
    }

    if (iter) IIterator_IKeyValuePair_HSTRING_IInspectable_Release( iter );
    if (iterable) IIterable_IKeyValuePair_HSTRING_IInspectable_Release( iterable );
    if (dst_map) IMap_HSTRING_IInspectable_Release( dst_map );
    IPropertySet_Release( staging );
    return hr;
}

static const IPropertySetSerializerVtbl pss_vtbl =
{
    pss_QueryInterface,
    pss_AddRef,
    pss_Release,
    pss_GetIids,
    pss_GetRuntimeClassName,
    pss_GetTrustLevel,
    pss_Serialize,
    pss_Deserialize,
};

static IPropertySetSerializer pss_instance = { &pss_vtbl };

HRESULT WINAPI RoCreatePropertySetSerializer( IPropertySetSerializer **property_set_serializer )
{
    TRACE( "(%p)\n", property_set_serializer );

    if (!property_set_serializer) return E_POINTER;
    *property_set_serializer = &pss_instance;
    IPropertySetSerializer_AddRef( *property_set_serializer );
    return S_OK;
}
