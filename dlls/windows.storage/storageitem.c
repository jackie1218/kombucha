/* WinRT Windows.Storage StorageFolder, StorageFile, BasicProperties & StorageStreamTransaction
 *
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

#include <wctype.h>
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

/* ---- Generic Typed IVectorView<T*> & IIterator<T*> for StorageFile / StorageFolder / IStorageItem ---- */

typedef struct IGenericObjIterator IGenericObjIterator;
typedef struct IGenericObjIteratorVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjIterator *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IGenericObjIterator *iface );
    ULONG (WINAPI *Release)( IGenericObjIterator *iface );
    HRESULT (WINAPI *GetIids)( IGenericObjIterator *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjIterator *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjIterator *iface, TrustLevel *level );
    HRESULT (WINAPI *get_Current)( IGenericObjIterator *iface, IUnknown **current );
    HRESULT (WINAPI *get_HasCurrent)( IGenericObjIterator *iface, boolean *has_current );
    HRESULT (WINAPI *MoveNext)( IGenericObjIterator *iface, boolean *has_current );
    HRESULT (WINAPI *GetMany)( IGenericObjIterator *iface, UINT32 cap, IUnknown **items, UINT32 *actual );
} IGenericObjIteratorVtbl;

struct IGenericObjIterator
{
    const IGenericObjIteratorVtbl *lpVtbl;
};

struct obj_iterator
{
    IGenericObjIterator main_iface;
    IUnknown *ftm;
    LONG ref;
    IID iter_iid;
    const WCHAR *class_name;
    IUnknown **items;
    UINT32 count;
    UINT32 index;
};

static inline struct obj_iterator *obj_iter_from_iface( IGenericObjIterator *iface )
{
    return CONTAINING_RECORD( iface, struct obj_iterator, main_iface );
}

static HRESULT WINAPI obj_iter_QueryInterface( IGenericObjIterator *iface, REFIID iid, void **out )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->iter_iid ))
    {
        *out = &impl->main_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI obj_iter_AddRef( IGenericObjIterator *iface ) { return InterlockedIncrement( &obj_iter_from_iface( iface )->ref ); }
static ULONG WINAPI obj_iter_Release( IGenericObjIterator *iface )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IUnknown_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI obj_iter_GetIids( IGenericObjIterator *iface, ULONG *c, IID **iids )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    return storage_copy_iids( &impl->iter_iid, 1, c, iids );
}
static HRESULT WINAPI obj_iter_GetRuntimeClassName( IGenericObjIterator *iface, HSTRING *n )
{
    return storage_make_hstring( obj_iter_from_iface( iface )->class_name, n );
}
static HRESULT WINAPI obj_iter_GetTrustLevel( IGenericObjIterator *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI obj_iter_get_Current( IGenericObjIterator *iface, IUnknown **cur )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    if (!cur) return E_INVALIDARG;
    *cur = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    *cur = impl->items[impl->index];
    IUnknown_AddRef( *cur );
    return S_OK;
}
static HRESULT WINAPI obj_iter_get_HasCurrent( IGenericObjIterator *iface, boolean *has )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    if (!has) return E_INVALIDARG;
    *has = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI obj_iter_MoveNext( IGenericObjIterator *iface, boolean *has )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    if (!has) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *has = (impl->index < impl->count);
    return S_OK;
}
static HRESULT WINAPI obj_iter_GetMany( IGenericObjIterator *iface, UINT32 cap, IUnknown **items, UINT32 *actual )
{
    struct obj_iterator *impl = obj_iter_from_iface( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IUnknown_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IGenericObjIteratorVtbl obj_iter_vtbl =
{
    obj_iter_QueryInterface, obj_iter_AddRef, obj_iter_Release,
    obj_iter_GetIids, obj_iter_GetRuntimeClassName, obj_iter_GetTrustLevel,
    obj_iter_get_Current, obj_iter_get_HasCurrent, obj_iter_MoveNext, obj_iter_GetMany,
};

typedef struct IGenericObjVectorView IGenericObjVectorView;
typedef struct IGenericObjVectorViewVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjVectorView *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IGenericObjVectorView *iface );
    ULONG (WINAPI *Release)( IGenericObjVectorView *iface );
    HRESULT (WINAPI *GetIids)( IGenericObjVectorView *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjVectorView *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjVectorView *iface, TrustLevel *level );
    HRESULT (WINAPI *GetAt)( IGenericObjVectorView *iface, UINT32 index, IUnknown **value );
    HRESULT (WINAPI *get_Size)( IGenericObjVectorView *iface, UINT32 *value );
    HRESULT (WINAPI *IndexOf)( IGenericObjVectorView *iface, IUnknown *element, UINT32 *index, boolean *found );
    HRESULT (WINAPI *GetMany)( IGenericObjVectorView *iface, UINT32 start, UINT32 cap, IUnknown **items, UINT32 *actual );
} IGenericObjVectorViewVtbl;

struct IGenericObjVectorView
{
    const IGenericObjVectorViewVtbl *lpVtbl;
};

typedef struct IGenericObjIterable IGenericObjIterable;
typedef struct IGenericObjIterableVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericObjIterable *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IGenericObjIterable *iface );
    ULONG (WINAPI *Release)( IGenericObjIterable *iface );
    HRESULT (WINAPI *GetIids)( IGenericObjIterable *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericObjIterable *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericObjIterable *iface, TrustLevel *level );
    HRESULT (WINAPI *First)( IGenericObjIterable *iface, IGenericObjIterator **first );
} IGenericObjIterableVtbl;

struct IGenericObjIterable
{
    const IGenericObjIterableVtbl *lpVtbl;
};

struct obj_vector_view
{
    IGenericObjVectorView main_iface;
    IGenericObjIterable iterable_iface;
    IUnknown *ftm;
    LONG ref;
    IID view_iid;
    IID iterable_iid;
    IID iter_iid;
    const WCHAR *view_class;
    const WCHAR *iter_class;
    IUnknown **items;
    UINT32 count;
};

static inline struct obj_vector_view *obj_view_from_iface( IGenericObjVectorView *iface )
{
    return CONTAINING_RECORD( iface, struct obj_vector_view, main_iface );
}

static HRESULT WINAPI obj_view_QueryInterface( IGenericObjVectorView *iface, REFIID iid, void **out )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->view_iid ))
        *out = &impl->main_iface;
    else if (IsEqualGUID( iid, &impl->iterable_iid ))
        *out = &impl->iterable_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    InterlockedIncrement( &impl->ref );
    return S_OK;
}
static ULONG WINAPI obj_view_AddRef( IGenericObjVectorView *iface ) { return InterlockedIncrement( &obj_view_from_iface( iface )->ref ); }
static ULONG WINAPI obj_view_Release( IGenericObjVectorView *iface )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IUnknown_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI obj_view_GetIids( IGenericObjVectorView *iface, ULONG *c, IID **iids )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    const IID list[] = { impl->view_iid, impl->iterable_iid };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI obj_view_GetRuntimeClassName( IGenericObjVectorView *iface, HSTRING *n )
{
    return storage_make_hstring( obj_view_from_iface( iface )->view_class, n );
}
static HRESULT WINAPI obj_view_GetTrustLevel( IGenericObjVectorView *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI obj_view_GetAt( IGenericObjVectorView *iface, UINT32 index, IUnknown **value )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    IUnknown_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI obj_view_get_Size( IGenericObjVectorView *iface, UINT32 *value )
{
    if (!value) return E_INVALIDARG;
    *value = obj_view_from_iface( iface )->count;
    return S_OK;
}
static HRESULT WINAPI obj_view_IndexOf( IGenericObjVectorView *iface, IUnknown *element, UINT32 *index, boolean *found )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    if (!element) return S_OK;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}
static HRESULT WINAPI obj_view_GetMany( IGenericObjVectorView *iface, UINT32 start, UINT32 cap, IUnknown **items, UINT32 *actual )
{
    struct obj_vector_view *impl = obj_view_from_iface( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (cap && !items) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IUnknown_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IGenericObjVectorViewVtbl obj_view_vtbl =
{
    obj_view_QueryInterface, obj_view_AddRef, obj_view_Release,
    obj_view_GetIids, obj_view_GetRuntimeClassName, obj_view_GetTrustLevel,
    obj_view_GetAt, obj_view_get_Size, obj_view_IndexOf, obj_view_GetMany,
};

static inline struct obj_vector_view *obj_view_from_iterable( IGenericObjIterable *iface )
{
    return CONTAINING_RECORD( iface, struct obj_vector_view, iterable_iface );
}
static HRESULT WINAPI obj_iterable_QueryInterface( IGenericObjIterable *iface, REFIID iid, void **out )
{
    return obj_view_QueryInterface( &obj_view_from_iterable( iface )->main_iface, iid, out );
}
static ULONG WINAPI obj_iterable_AddRef( IGenericObjIterable *iface )
{
    return obj_view_AddRef( &obj_view_from_iterable( iface )->main_iface );
}
static ULONG WINAPI obj_iterable_Release( IGenericObjIterable *iface )
{
    return obj_view_Release( &obj_view_from_iterable( iface )->main_iface );
}
static HRESULT WINAPI obj_iterable_GetIids( IGenericObjIterable *iface, ULONG *c, IID **iids )
{
    return obj_view_GetIids( &obj_view_from_iterable( iface )->main_iface, c, iids );
}
static HRESULT WINAPI obj_iterable_GetRuntimeClassName( IGenericObjIterable *iface, HSTRING *n )
{
    return obj_view_GetRuntimeClassName( &obj_view_from_iterable( iface )->main_iface, n );
}
static HRESULT WINAPI obj_iterable_GetTrustLevel( IGenericObjIterable *iface, TrustLevel *l )
{
    return obj_view_GetTrustLevel( &obj_view_from_iterable( iface )->main_iface, l );
}
static HRESULT WINAPI obj_iterable_First( IGenericObjIterable *iface, IGenericObjIterator **first )
{
    struct obj_vector_view *view = obj_view_from_iterable( iface );
    struct obj_iterator *iter;
    UINT32 i;

    if (!first) return E_INVALIDARG;
    *first = NULL;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;
    iter->main_iface.lpVtbl = &obj_iter_vtbl;
    iter->ref = 1;
    iter->iter_iid = view->iter_iid;
    iter->class_name = view->iter_class;
    if (view->count)
    {
        if (!(iter->items = calloc( view->count, sizeof(IUnknown *) )))
        {
            free( iter );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < view->count; i++)
        {
            iter->items[i] = view->items[i];
            IUnknown_AddRef( iter->items[i] );
        }
        iter->count = view->count;
    }
    *first = &iter->main_iface;
    return S_OK;
}

static const IGenericObjIterableVtbl obj_iterable_vtbl =
{
    obj_iterable_QueryInterface, obj_iterable_AddRef, obj_iterable_Release,
    obj_iterable_GetIids, obj_iterable_GetRuntimeClassName, obj_iterable_GetTrustLevel,
    obj_iterable_First,
};

/* Takes ownership of items array and each element's reference */
static HRESULT obj_vector_view_create_take( const IID *view_iid, const IID *iterable_iid, const IID *iter_iid,
        const WCHAR *view_class, const WCHAR *iter_class, IUnknown **items_take, UINT32 count, void **out )
{
    struct obj_vector_view *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        UINT32 i;
        for (i = 0; i < count; i++) IUnknown_Release( items_take[i] );
        free( items_take );
        return E_OUTOFMEMORY;
    }
    impl->main_iface.lpVtbl = &obj_view_vtbl;
    impl->iterable_iface.lpVtbl = &obj_iterable_vtbl;
    impl->ref = 1;
    impl->view_iid = *view_iid;
    impl->iterable_iid = *iterable_iid;
    impl->iter_iid = *iter_iid;
    impl->view_class = view_class;
    impl->iter_class = iter_class;
    impl->items = items_take;
    impl->count = count;
    *out = &impl->main_iface;
    return S_OK;
}

/* ---- BasicProperties & StorageItemContentProperties ---- */

struct basic_properties
{
    IBasicProperties IBasicProperties_iface;
    IStorageItemExtraProperties IStorageItemExtraProperties_iface;
    IUnknown *ftm;
    LONG ref;
    UINT64 size;
    DateTime date_modified;
    DateTime item_date;
};

static inline struct basic_properties *bp_from_iface( IBasicProperties *iface )
{
    return CONTAINING_RECORD( iface, struct basic_properties, IBasicProperties_iface );
}

static HRESULT WINAPI bp_QueryInterface( IBasicProperties *iface, REFIID iid, void **out )
{
    struct basic_properties *impl = bp_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBasicProperties ))
        *out = &impl->IBasicProperties_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemExtraProperties ))
        *out = &impl->IStorageItemExtraProperties_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IBasicProperties_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IBasicProperties_AddRef( &impl->IBasicProperties_iface );
    return S_OK;
}
static ULONG WINAPI bp_AddRef( IBasicProperties *iface ) { return InterlockedIncrement( &bp_from_iface( iface )->ref ); }
static ULONG WINAPI bp_Release( IBasicProperties *iface )
{
    struct basic_properties *impl = bp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bp_GetIids( IBasicProperties *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IBasicProperties, IID_IStorageItemExtraProperties };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI bp_GetRuntimeClassName( IBasicProperties *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_FileProperties_BasicProperties, n );
}
static HRESULT WINAPI bp_GetTrustLevel( IBasicProperties *iface, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI bp_get_Size( IBasicProperties *iface, UINT64 *value )
{
    if (!value) return E_INVALIDARG;
    *value = bp_from_iface( iface )->size;
    return S_OK;
}
static HRESULT WINAPI bp_get_DateModified( IBasicProperties *iface, DateTime *value )
{
    if (!value) return E_INVALIDARG;
    *value = bp_from_iface( iface )->date_modified;
    return S_OK;
}
static HRESULT WINAPI bp_get_ItemDate( IBasicProperties *iface, DateTime *value )
{
    if (!value) return E_INVALIDARG;
    *value = bp_from_iface( iface )->item_date;
    return S_OK;
}

static const struct IBasicPropertiesVtbl bp_vtbl =
{
    bp_QueryInterface, bp_AddRef, bp_Release, bp_GetIids, bp_GetRuntimeClassName, bp_GetTrustLevel,
    bp_get_Size, bp_get_DateModified, bp_get_ItemDate,
};

DEFINE_IINSPECTABLE( bp_extra, IStorageItemExtraProperties, struct basic_properties, IBasicProperties_iface )
static HRESULT WINAPI bp_extra_RetrievePropertiesAsync( IStorageItemExtraProperties *iface,
        IIterable_HSTRING *props, IAsyncOperation_IMap_HSTRING_IInspectable **op )
{
    if (!op) return E_POINTER;
    return storage_async_op_iface_create( &IID_IAsyncOperation_IMap_HSTRING_IInspectable,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IMap`2<String,Object>>",
            E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI bp_extra_SavePropertiesAsync( IStorageItemExtraProperties *iface,
        IIterable_IKeyValuePair_HSTRING_IInspectable *props, IAsyncAction **op )
{
    return storage_async_action_create( S_OK, op );
}
static HRESULT WINAPI bp_extra_SavePropertiesAsyncOverloadDefault( IStorageItemExtraProperties *iface, IAsyncAction **op )
{
    return storage_async_action_create( S_OK, op );
}
static const struct IStorageItemExtraPropertiesVtbl bp_extra_vtbl =
{
    bp_extra_QueryInterface, bp_extra_AddRef, bp_extra_Release, bp_extra_GetIids, bp_extra_GetRuntimeClassName, bp_extra_GetTrustLevel,
    bp_extra_RetrievePropertiesAsync, bp_extra_SavePropertiesAsync, bp_extra_SavePropertiesAsyncOverloadDefault,
};

static INT64 filetime_to_universal_time( const FILETIME *ft )
{
    return (INT64)(((UINT64)ft->dwHighDateTime << 32) | ft->dwLowDateTime);
}

static HRESULT basic_properties_create_for_path( const WCHAR *path, IBasicProperties **out )
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    struct basic_properties *impl;

    *out = NULL;
    if (!path || !path[0])
    {
        memset( &fad, 0, sizeof(fad) );
    }
    else if (!GetFileAttributesExW( path, GetFileExInfoStandard, &fad ))
    {
        return HRESULT_FROM_WIN32( GetLastError() );
    }

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBasicProperties_iface.lpVtbl = &bp_vtbl;
    impl->IStorageItemExtraProperties_iface.lpVtbl = &bp_extra_vtbl;
    impl->ref = 1;
    impl->size = (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        ? 0
        : (((UINT64)fad.nFileSizeHigh << 32) | fad.nFileSizeLow);
    impl->date_modified.UniversalTime = filetime_to_universal_time( &fad.ftLastWriteTime );
    impl->item_date.UniversalTime = impl->date_modified.UniversalTime
        ? impl->date_modified.UniversalTime
        : filetime_to_universal_time( &fad.ftCreationTime );

    *out = &impl->IBasicProperties_iface;
    return S_OK;
}

struct content_properties
{
    IStorageItemContentProperties IStorageItemContentProperties_iface;
    IStorageItemExtraProperties IStorageItemExtraProperties_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct content_properties *cp_from_iface( IStorageItemContentProperties *iface )
{
    return CONTAINING_RECORD( iface, struct content_properties, IStorageItemContentProperties_iface );
}
static HRESULT WINAPI cp_QueryInterface( IStorageItemContentProperties *iface, REFIID iid, void **out )
{
    struct content_properties *impl = cp_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStorageItemContentProperties ))
        *out = &impl->IStorageItemContentProperties_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemExtraProperties ))
        *out = &impl->IStorageItemExtraProperties_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IStorageItemContentProperties_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IStorageItemContentProperties_AddRef( &impl->IStorageItemContentProperties_iface );
    return S_OK;
}
static ULONG WINAPI cp_AddRef( IStorageItemContentProperties *iface ) { return InterlockedIncrement( &cp_from_iface( iface )->ref ); }
static ULONG WINAPI cp_Release( IStorageItemContentProperties *iface )
{
    struct content_properties *impl = cp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cp_GetIids( IStorageItemContentProperties *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IStorageItemContentProperties, IID_IStorageItemExtraProperties };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI cp_GetRuntimeClassName( IStorageItemContentProperties *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_FileProperties_StorageItemContentProperties, n );
}
static HRESULT WINAPI cp_GetTrustLevel( IStorageItemContentProperties *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cp_GetMusicPropertiesAsync( IStorageItemContentProperties *i, IAsyncOperation_MusicProperties **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_MusicProperties, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.MusicProperties>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI cp_GetVideoPropertiesAsync( IStorageItemContentProperties *i, IAsyncOperation_VideoProperties **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_VideoProperties, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.VideoProperties>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI cp_GetImagePropertiesAsync( IStorageItemContentProperties *i, IAsyncOperation_ImageProperties **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_ImageProperties, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.ImageProperties>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI cp_GetDocumentPropertiesAsync( IStorageItemContentProperties *i, IAsyncOperation_DocumentProperties **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_DocumentProperties, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.DocumentProperties>", E_NOTIMPL, NULL, (void **)op );
}
static const struct IStorageItemContentPropertiesVtbl cp_vtbl =
{
    cp_QueryInterface, cp_AddRef, cp_Release, cp_GetIids, cp_GetRuntimeClassName, cp_GetTrustLevel,
    cp_GetMusicPropertiesAsync, cp_GetVideoPropertiesAsync, cp_GetImagePropertiesAsync, cp_GetDocumentPropertiesAsync,
};
DEFINE_IINSPECTABLE( cp_extra, IStorageItemExtraProperties, struct content_properties, IStorageItemContentProperties_iface )
static HRESULT WINAPI cp_extra_RetrievePropertiesAsync( IStorageItemExtraProperties *i, IIterable_HSTRING *p, IAsyncOperation_IMap_HSTRING_IInspectable **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_IMap_HSTRING_IInspectable, L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IMap`2<String,Object>>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI cp_extra_SavePropertiesAsync( IStorageItemExtraProperties *i, IIterable_IKeyValuePair_HSTRING_IInspectable *p, IAsyncAction **op )
{
    return storage_async_action_create( S_OK, op );
}
static HRESULT WINAPI cp_extra_SavePropertiesAsyncOverloadDefault( IStorageItemExtraProperties *i, IAsyncAction **op )
{
    return storage_async_action_create( S_OK, op );
}
static const struct IStorageItemExtraPropertiesVtbl cp_extra_vtbl =
{
    cp_extra_QueryInterface, cp_extra_AddRef, cp_extra_Release, cp_extra_GetIids, cp_extra_GetRuntimeClassName, cp_extra_GetTrustLevel,
    cp_extra_RetrievePropertiesAsync, cp_extra_SavePropertiesAsync, cp_extra_SavePropertiesAsyncOverloadDefault,
};
static HRESULT content_properties_create( IStorageItemContentProperties **out )
{
    struct content_properties *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStorageItemContentProperties_iface.lpVtbl = &cp_vtbl;
    impl->IStorageItemExtraProperties_iface.lpVtbl = &cp_extra_vtbl;
    impl->ref = 1;
    *out = &impl->IStorageItemContentProperties_iface;
    return S_OK;
}

/* ---- StorageStreamTransaction ---- */

static LONG tx_staging_seq = 0;

struct storage_stream_transaction
{
    IStorageStreamTransaction IStorageStreamTransaction_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    CRITICAL_SECTION cs;
    WCHAR *target_path;
    WCHAR *staging_path;
    IRandomAccessStream *stream;
    FileOpenDisposition disposition;
    BOOL committed;
    BOOL closed;
};

static inline struct storage_stream_transaction *tx_from_iface( IStorageStreamTransaction *iface )
{
    return CONTAINING_RECORD( iface, struct storage_stream_transaction, IStorageStreamTransaction_iface );
}

static HRESULT WINAPI tx_QueryInterface( IStorageStreamTransaction *iface, REFIID iid, void **out )
{
    struct storage_stream_transaction *impl = tx_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStorageStreamTransaction ))
        *out = &impl->IStorageStreamTransaction_iface;
    else if (IsEqualGUID( iid, &IID_IClosable ))
        *out = &impl->IClosable_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IStorageStreamTransaction_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IStorageStreamTransaction_AddRef( &impl->IStorageStreamTransaction_iface );
    return S_OK;
}
static ULONG WINAPI tx_AddRef( IStorageStreamTransaction *iface ) { return InterlockedIncrement( &tx_from_iface( iface )->ref ); }
static void tx_cleanup( struct storage_stream_transaction *impl )
{
    if (impl->stream)
    {
        IClosable *cl = NULL;
        if (SUCCEEDED(IRandomAccessStream_QueryInterface( impl->stream, &IID_IClosable, (void **)&cl )))
        {
            IClosable_Close( cl );
            IClosable_Release( cl );
        }
        IRandomAccessStream_Release( impl->stream );
        impl->stream = NULL;
    }
    if (!impl->committed && impl->staging_path)
        DeleteFileW( impl->staging_path );
}
static ULONG WINAPI tx_Release( IStorageStreamTransaction *iface )
{
    struct storage_stream_transaction *impl = tx_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        tx_cleanup( impl );
        free( impl->target_path );
        free( impl->staging_path );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tx_GetIids( IStorageStreamTransaction *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IStorageStreamTransaction, IID_IClosable };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI tx_GetRuntimeClassName( IStorageStreamTransaction *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_StorageStreamTransaction, n );
}
static HRESULT WINAPI tx_GetTrustLevel( IStorageStreamTransaction *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI tx_get_Stream( IStorageStreamTransaction *iface, IRandomAccessStream **value )
{
    struct storage_stream_transaction *impl = tx_from_iface( iface );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed || !impl->stream)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    *value = impl->stream;
    IRandomAccessStream_AddRef( *value );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI tx_CommitAsync( IStorageStreamTransaction *iface, IAsyncAction **operation )
{
    struct storage_stream_transaction *impl = tx_from_iface( iface );
    HRESULT hr = S_OK;

    if (!operation) return E_POINTER;
    *operation = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (impl->committed)
    {
        LeaveCriticalSection( &impl->cs );
        return storage_async_action_create( E_ILLEGAL_METHOD_CALL, operation );
    }

    if (impl->stream)
    {
        IOutputStream *outs = NULL;
        IClosable *cl = NULL;
        if (SUCCEEDED(IRandomAccessStream_QueryInterface( impl->stream, &IID_IOutputStream, (void **)&outs )))
        {
            IAsyncOperation_boolean *fop = NULL;
            hr = IOutputStream_FlushAsync( outs, &fop );
            if (SUCCEEDED(hr) && fop)
            {
                boolean flushed = FALSE;
                hr = IAsyncOperation_boolean_GetResults( fop, &flushed );
                if (SUCCEEDED(hr) && !flushed) hr = E_FAIL;
                IAsyncOperation_boolean_Release( fop );
            }
            IOutputStream_Release( outs );
        }
        if (SUCCEEDED(IRandomAccessStream_QueryInterface( impl->stream, &IID_IClosable, (void **)&cl )))
        {
            IClosable_Close( cl );
            IClosable_Release( cl );
        }
        IRandomAccessStream_Release( impl->stream );
        impl->stream = NULL;
    }

    if (SUCCEEDED(hr))
    {
        DWORD move_flags = (impl->disposition == FileOpenDisposition_CreateNew) ? 0 : MOVEFILE_REPLACE_EXISTING;
        if (!MoveFileExW( impl->staging_path, impl->target_path, move_flags ))
            hr = storage_map_collision_hr( GetLastError() );
        else
            impl->committed = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    return storage_async_action_create( hr, operation );
}

static const struct IStorageStreamTransactionVtbl tx_vtbl =
{
    tx_QueryInterface, tx_AddRef, tx_Release, tx_GetIids, tx_GetRuntimeClassName, tx_GetTrustLevel,
    tx_get_Stream, tx_CommitAsync,
};

DEFINE_IINSPECTABLE( tx_closable, IClosable, struct storage_stream_transaction, IStorageStreamTransaction_iface )
static HRESULT WINAPI tx_closable_Close( IClosable *iface )
{
    struct storage_stream_transaction *impl = tx_closable_impl_from( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    tx_cleanup( impl );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const struct IClosableVtbl tx_closable_vtbl =
{
    tx_closable_QueryInterface, tx_closable_AddRef, tx_closable_Release,
    tx_closable_GetIids, tx_closable_GetRuntimeClassName, tx_closable_GetTrustLevel,
    tx_closable_Close,
};

static HRESULT copy_file_bytes_to_handle( const WCHAR *src_path, HANDLE dst_handle )
{
    HANDLE hsrc;
    BYTE stack_buf[4096];
    BYTE *heap_buf, *buf;
    DWORD buf_size;
    HRESULT hr = S_OK;

    hsrc = CreateFileW( src_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hsrc == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if ((heap_buf = malloc( 256 * 1024 )))
    {
        buf = heap_buf;
        buf_size = 256 * 1024;
    }
    else
    {
        buf = stack_buf;
        buf_size = sizeof(stack_buf);
    }

    for (;;)
    {
        DWORD got = 0, off = 0;
        if (!ReadFile( hsrc, buf, buf_size, &got, NULL ))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            break;
        }
        if (!got) break;
        while (off < got)
        {
            DWORD done = 0;
            if (!WriteFile( dst_handle, buf + off, got - off, &done, NULL ))
            {
                hr = HRESULT_FROM_WIN32( GetLastError() );
                break;
            }
            if (!done)
            {
                hr = E_FAIL;
                break;
            }
            off += done;
        }
        if (FAILED(hr)) break;
    }
    free( heap_buf );
    CloseHandle( hsrc );
    return hr;
}

HRESULT storage_stream_transaction_create( const WCHAR *target_path, StorageOpenOptions share_options,
        FileOpenDisposition disposition, IStorageStreamTransaction **out )
{
    struct storage_stream_transaction *impl;
    DWORD attrs;
    size_t stg_len;
    WCHAR *staging;
    HANDLE hstg = INVALID_HANDLE_VALUE;
    IRandomAccessStream *stream = NULL;
    HRESULT hr = S_OK;
    int attempt;

    *out = NULL;
    attrs = GetFileAttributesW( target_path );
    if (disposition == FileOpenDisposition_OpenExisting || disposition == FileOpenDisposition_TruncateExisting)
    {
        if (attrs == INVALID_FILE_ATTRIBUTES)
            return HRESULT_FROM_WIN32( GetLastError() );
        if (attrs & FILE_ATTRIBUTE_DIRECTORY)
            return E_ACCESSDENIED;
    }
    else if (disposition == FileOpenDisposition_CreateNew)
    {
        if (attrs != INVALID_FILE_ATTRIBUTES)
            return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
    }
    else if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
    {
        return E_ACCESSDENIED;
    }

    stg_len = wcslen( target_path ) + 48;
    if (!(staging = malloc( stg_len * sizeof(WCHAR) ))) return E_OUTOFMEMORY;

    for (attempt = 0; attempt < 16; attempt++)
    {
        swprintf( staging, stg_len, L"%s.~tx_%lu_%ld.tmp", target_path, GetCurrentProcessId(),
                InterlockedIncrement( &tx_staging_seq ) );
        hstg = CreateFileW( staging, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL );
        if (hstg != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS)
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            free( staging );
            return hr;
        }
    }
    if (hstg == INVALID_HANDLE_VALUE)
    {
        free( staging );
        return HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
    }

    if (attrs != INVALID_FILE_ATTRIBUTES &&
        disposition != FileOpenDisposition_CreateAlways &&
        disposition != FileOpenDisposition_TruncateExisting)
    {
        hr = copy_file_bytes_to_handle( target_path, hstg );
    }
    CloseHandle( hstg );

    if (FAILED(hr))
    {
        DeleteFileW( staging );
        free( staging );
        return hr;
    }

    hr = file_stream_open( staging, FileAccessMode_ReadWrite, share_options, FileOpenDisposition_OpenExisting,
            FALSE, NULL, &stream );
    if (FAILED(hr))
    {
        DeleteFileW( staging );
        free( staging );
        return hr;
    }

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        IRandomAccessStream_Release( stream );
        DeleteFileW( staging );
        free( staging );
        return E_OUTOFMEMORY;
    }
    impl->target_path = storage_strdup( target_path );
    if (!impl->target_path)
    {
        IRandomAccessStream_Release( stream );
        DeleteFileW( staging );
        free( staging );
        free( impl );
        return E_OUTOFMEMORY;
    }
    impl->IStorageStreamTransaction_iface.lpVtbl = &tx_vtbl;
    impl->IClosable_iface.lpVtbl = &tx_closable_vtbl;
    impl->ref = 1;
    impl->staging_path = staging;
    impl->stream = stream;
    impl->disposition = disposition;
    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": storage_stream_transaction.cs" );

    *out = &impl->IStorageStreamTransaction_iface;
    return S_OK;
}

/* ---- Shared IStorageItem Helpers ---- */

static FileAttributes map_win32_to_winrt_attrs( DWORD attrs )
{
    FileAttributes out = FileAttributes_Normal;
    if (attrs == INVALID_FILE_ATTRIBUTES) return FileAttributes_Normal;
    if (attrs & FILE_ATTRIBUTE_READONLY)  out |= FileAttributes_ReadOnly;
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) out |= FileAttributes_Directory;
    if (attrs & FILE_ATTRIBUTE_ARCHIVE)   out |= FileAttributes_Archive;
    if (attrs & FILE_ATTRIBUTE_TEMPORARY) out |= FileAttributes_Temporary;
    if (attrs & 0x200)                    out |= FileAttributes_LocallyIncomplete;
    return out;
}

static HRESULT compute_parent_dir( const WCHAR *path, WCHAR **out_parent )
{
    const WCHAR *slash;
    size_t len;

    *out_parent = NULL;
    if (!path || !path[0]) return S_OK;
    /* Drive root "C:\" has no parent -> NULL */
    if (iswalpha( path[0] ) && path[1] == ':' && path[2] == '\\' && !path[3])
        return S_OK;

    slash = wcsrchr( path, '\\' );
    if (!slash) return S_OK;

    if (slash == path + 2 && iswalpha( path[0] ) && path[1] == ':')
        len = 3; /* Keep "C:\" */
    else
        len = (size_t)(slash - path);

    if (!len) return S_OK;
    if (!(*out_parent = malloc( (len + 1) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    memcpy( *out_parent, path, len * sizeof(WCHAR) );
    (*out_parent)[len] = 0;
    return S_OK;
}

static HRESULT common_item_is_equal( const WCHAR *my_path, IStorageItem *other, boolean *value )
{
    HSTRING hother = NULL;
    const WCHAR *other_path;
    UINT32 olen = 0;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = FALSE;
    if (!other) return S_OK;

    if (FAILED(hr = IStorageItem_get_Path( other, &hother )))
        return hr;
    other_path = WindowsGetStringRawBuffer( hother, &olen );
    if (my_path && my_path[0] && other_path && olen > 0)
        *value = (CompareStringOrdinal( my_path, -1, other_path, (int)olen, TRUE ) == CSTR_EQUAL);
    WindowsDeleteString( hother );
    return S_OK;
}

static HRESULT common_item_display_type( const WCHAR *path, BOOL is_folder, HSTRING *value )
{
    if (!value) return E_INVALIDARG;
    if (is_folder) return storage_make_hstring( L"File folder", value );

    {
        SHFILEINFOW sfi;
        memset( &sfi, 0, sizeof(sfi) );
        if (path && path[0] && SHGetFileInfoW( path, FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
                SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES ) && sfi.szTypeName[0])
            return storage_make_hstring( sfi.szTypeName, value );
    }

    {
        WCHAR *ft = storage_get_file_type_alloc( storage_path_leaf( path ) );
        WCHAR buf[64];
        HRESULT hr;
        if (ft && ft[0] == '.' && ft[1])
        {
            size_t i, n = wcslen( ft + 1 );
            if (n > 20) n = 20;
            for (i = 0; i < n; i++) buf[i] = towupper( ft[1 + i] );
            buf[n] = 0;
            wcscat( buf, L" File" );
            hr = storage_make_hstring( buf, value );
        }
        else
            hr = storage_make_hstring( L"File", value );
        free( ft );
        return hr;
    }
}

static HRESULT common_rename_on_disk( const WCHAR *old_path, const WCHAR *desired_name, BOOL is_folder,
        NameCollisionOption option, WCHAR **out_new_path )
{
    WCHAR *parent = NULL, *dest = NULL;
    size_t plen, dlen;
    BOOL need_sep;
    BOOL same_ignore_case;

    *out_new_path = NULL;
    if (FAILED(compute_parent_dir( old_path, &parent )) || !parent)
        return E_ACCESSDENIED;

    plen = wcslen( parent );
    dlen = wcslen( desired_name );
    need_sep = (plen > 0 && parent[plen - 1] != '\\');

    if (!(dest = malloc( (plen + (need_sep ? 1 : 0) + dlen + 1) * sizeof(WCHAR) )))
    {
        free( parent );
        return E_OUTOFMEMORY;
    }
    swprintf( dest, plen + (need_sep ? 1 : 0) + dlen + 1, L"%s%s%s", parent, need_sep ? L"\\" : L"", desired_name );

    same_ignore_case = (CompareStringOrdinal( old_path, -1, dest, -1, TRUE ) == CSTR_EQUAL);

    if (!same_ignore_case && GetFileAttributesW( dest ) != INVALID_FILE_ATTRIBUTES)
    {
        if (option == NameCollisionOption_FailIfExists)
        {
            free( dest );
            free( parent );
            return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
        }
        else if (option == NameCollisionOption_GenerateUniqueName)
        {
            WCHAR *uniq = NULL;
            HRESULT hr = storage_generate_unique_path( parent, desired_name, is_folder, &uniq );
            free( dest );
            if (FAILED(hr))
            {
                free( parent );
                return hr;
            }
            dest = uniq;
        }
        else if (option == NameCollisionOption_ReplaceExisting)
        {
            DWORD dattrs = GetFileAttributesW( dest );
            if (!is_folder && (dattrs & FILE_ATTRIBUTE_DIRECTORY))
            {
                free( dest );
                free( parent );
                return E_ACCESSDENIED;
            }
            if (is_folder && (dattrs & FILE_ATTRIBUTE_DIRECTORY))
            {
                HRESULT hr = storage_delete_dir_recursive( dest, TRUE );
                if (FAILED(hr))
                {
                    free( dest );
                    free( parent );
                    return hr;
                }
            }
            else if (is_folder && !(dattrs & FILE_ATTRIBUTE_DIRECTORY))
            {
                DeleteFileW( dest );
            }
        }
        else
        {
            free( dest );
            free( parent );
            return E_INVALIDARG;
        }
    }
    free( parent );

    if (!MoveFileExW( old_path, dest,
            (option == NameCollisionOption_ReplaceExisting || same_ignore_case) ? MOVEFILE_REPLACE_EXISTING : 0 ))
    {
        HRESULT hr = storage_map_collision_hr( GetLastError() );
        free( dest );
        return hr;
    }

    *out_new_path = dest;
    return S_OK;
}

/* ---- StorageFile Implementation ---- */

struct storage_file
{
    IStorageFile IStorageFile_iface;
    IStorageFile2 IStorageFile2_iface;
    IStorageItem IStorageItem_iface;
    IStorageItem2 IStorageItem2_iface;
    IStorageItemProperties IStorageItemProperties_iface;
    IStorageItemProperties2 IStorageItemProperties2_iface;
    IRandomAccessStreamReference IRandomAccessStreamReference_iface;
    IInputStreamReference IInputStreamReference_iface;
    IUnknown *ftm;
    LONG ref;

    CRITICAL_SECTION cs;
    WCHAR *path;
    BOOL is_readonly_appx;
};

static const struct IStorageFileVtbl sfile_vtbl;

static inline struct storage_file *sfile_from_iface( IStorageFile *iface )
{
    return CONTAINING_RECORD( iface, struct storage_file, IStorageFile_iface );
}

BOOL storage_file_is_readonly_appx( IStorageFile *file )
{
    if (!file || file->lpVtbl != &sfile_vtbl) return FALSE;
    return sfile_from_iface( file )->is_readonly_appx;
}

static WCHAR *sfile_dup_path( struct storage_file *impl )
{
    WCHAR *copy;
    EnterCriticalSection( &impl->cs );
    copy = storage_strdup( impl->path );
    LeaveCriticalSection( &impl->cs );
    return copy;
}

static HRESULT WINAPI sfile_QueryInterface( IStorageFile *iface, REFIID iid, void **out )
{
    struct storage_file *impl = sfile_from_iface( iface );
    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStorageFile ))
        *out = &impl->IStorageFile_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFile2 ))
        *out = &impl->IStorageFile2_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItem ))
        *out = &impl->IStorageItem_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItem2 ))
        *out = &impl->IStorageItem2_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemProperties ))
        *out = &impl->IStorageItemProperties_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemProperties2 ))
        *out = &impl->IStorageItemProperties2_iface;
    else if (IsEqualGUID( iid, &IID_IRandomAccessStreamReference ))
        *out = &impl->IRandomAccessStreamReference_iface;
    else if (IsEqualGUID( iid, &IID_IInputStreamReference ))
        *out = &impl->IInputStreamReference_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IStorageFile_iface, iid, out );
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    IStorageFile_AddRef( &impl->IStorageFile_iface );
    return S_OK;
}
static ULONG WINAPI sfile_AddRef( IStorageFile *iface ) { return InterlockedIncrement( &sfile_from_iface( iface )->ref ); }
static ULONG WINAPI sfile_Release( IStorageFile *iface )
{
    struct storage_file *impl = sfile_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->path );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI sfile_GetIids( IStorageFile *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IStorageFile, IID_IInputStreamReference, IID_IRandomAccessStreamReference,
                         IID_IStorageItem, IID_IStorageItemProperties, IID_IStorageItemProperties2,
                         IID_IStorageItem2, IID_IStorageFile2 };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sfile_GetRuntimeClassName( IStorageFile *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_StorageFile, n );
}
static HRESULT WINAPI sfile_GetTrustLevel( IStorageFile *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sfile_get_FileType( IStorageFile *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *path, *ft;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    ft = storage_get_file_type_alloc( storage_path_leaf( path ) );
    free( path );
    hr = storage_make_hstring( ft, value );
    free( ft );
    return hr;
}

static HRESULT WINAPI sfile_get_ContentType( IStorageFile *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *path, *ft, *ct;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    ft = storage_get_file_type_alloc( storage_path_leaf( path ) );
    free( path );
    ct = storage_get_content_type_alloc( ft );
    free( ft );
    hr = storage_make_hstring( ct, value );
    free( ct );
    return hr;
}

static HRESULT sfile_open_common( struct storage_file *impl, FileAccessMode mode, StorageOpenOptions opts,
        IAsyncOperation_IRandomAccessStream **operation )
{
    WCHAR *path;
    IRandomAccessStream *stream = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (mode != FileAccessMode_Read && mode != FileAccessMode_ReadWrite) return E_INVALIDARG;
    if (opts & ~(StorageOpenOptions_AllowOnlyReaders | StorageOpenOptions_AllowReadersAndWriters)) return E_INVALIDARG;

    if (mode == FileAccessMode_ReadWrite && impl->is_readonly_appx)
    {
        return storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStream,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStream>",
                E_ACCESSDENIED, NULL, (void **)operation );
    }

    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = file_stream_open( path, mode, opts, FileOpenDisposition_OpenExisting, FALSE, NULL, &stream );
    free( path );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStream,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStream>",
            hr, (IUnknown *)stream, (void **)operation );
    if (stream) IRandomAccessStream_Release( stream );
    return hr;
}

static HRESULT WINAPI sfile_OpenAsync( IStorageFile *iface, FileAccessMode mode, IAsyncOperation_IRandomAccessStream **op )
{
    return sfile_open_common( sfile_from_iface( iface ), mode, StorageOpenOptions_None, op );
}

static HRESULT sfile_open_tx_common( struct storage_file *impl, StorageOpenOptions opts,
        IAsyncOperation_StorageStreamTransaction **op )
{
    WCHAR *path;
    IStorageStreamTransaction *tx = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (opts & ~(StorageOpenOptions_AllowOnlyReaders | StorageOpenOptions_AllowReadersAndWriters)) return E_INVALIDARG;

    if (impl->is_readonly_appx)
        return storage_async_op_iface_create( &IID_IAsyncOperation_StorageStreamTransaction,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageStreamTransaction>",
                E_ACCESSDENIED, NULL, (void **)op );

    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_stream_transaction_create( path, opts, FileOpenDisposition_OpenExisting, &tx );
    free( path );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageStreamTransaction,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageStreamTransaction>",
            hr, (IUnknown *)tx, (void **)op );
    if (tx) IStorageStreamTransaction_Release( tx );
    return hr;
}

static HRESULT WINAPI sfile_OpenTransactedWriteAsync( IStorageFile *iface, IAsyncOperation_StorageStreamTransaction **op )
{
    return sfile_open_tx_common( sfile_from_iface( iface ), StorageOpenOptions_None, op );
}

static HRESULT extract_folder_path( IStorageFolder *folder, WCHAR **out_path )
{
    IStorageItem *item = NULL;
    HSTRING hpath = NULL;
    const WCHAR *raw;
    UINT32 len = 0;
    HRESULT hr;

    *out_path = NULL;
    if (FAILED(hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item )))
        return hr;
    hr = IStorageItem_get_Path( item, &hpath );
    IStorageItem_Release( item );
    if (FAILED(hr)) return hr;
    raw = WindowsGetStringRawBuffer( hpath, &len );
    if (!raw || !len)
    {
        WindowsDeleteString( hpath );
        return E_INVALIDARG;
    }
    *out_path = storage_strdup( raw );
    WindowsDeleteString( hpath );
    return *out_path ? S_OK : E_OUTOFMEMORY;
}

static HRESULT resolve_dest_file_path( const WCHAR *dest_dir, const WCHAR *desired_name, NameCollisionOption option,
        WCHAR **out_dest )
{
    size_t dlen = wcslen( dest_dir ), nlen = wcslen( desired_name );
    BOOL need_sep = (dlen > 0 && dest_dir[dlen - 1] != '\\');
    WCHAR *dest;

    *out_dest = NULL;
    if (!(dest = malloc( (dlen + (need_sep ? 1 : 0) + nlen + 1) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    swprintf( dest, dlen + (need_sep ? 1 : 0) + nlen + 1, L"%s%s%s", dest_dir, need_sep ? L"\\" : L"", desired_name );

    if (GetFileAttributesW( dest ) != INVALID_FILE_ATTRIBUTES)
    {
        if (option == NameCollisionOption_FailIfExists)
        {
            free( dest );
            return HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
        }
        else if (option == NameCollisionOption_GenerateUniqueName)
        {
            WCHAR *uniq = NULL;
            HRESULT hr = storage_generate_unique_path( dest_dir, desired_name, FALSE, &uniq );
            free( dest );
            if (FAILED(hr)) return hr;
            dest = uniq;
        }
        else if (option == NameCollisionOption_ReplaceExisting)
        {
            if (GetFileAttributesW( dest ) & FILE_ATTRIBUTE_DIRECTORY)
            {
                free( dest );
                return E_ACCESSDENIED;
            }
        }
        else
        {
            free( dest );
            return E_INVALIDARG;
        }
    }

    *out_dest = dest;
    return S_OK;
}

static HRESULT WINAPI sfile_CopyOverload( IStorageFile *iface, IStorageFolder *folder, HSTRING name,
        NameCollisionOption option, IAsyncOperation_StorageFile **operation )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *src = NULL, *dest_dir = NULL, *leaf = NULL, *dest = NULL;
    IStorageFile *new_file = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!folder) return E_INVALIDARG;
    if ((UINT32)option > NameCollisionOption_FailIfExists) return E_INVALIDARG;

    if (!(src = sfile_dup_path( impl ))) return E_OUTOFMEMORY;

    if (name)
    {
        if (FAILED(hr = storage_validate_leaf_name( name, &leaf )))
        {
            free( src );
            return hr;
        }
    }
    else
    {
        if (!(leaf = storage_strdup( storage_path_leaf( src ) )))
        {
            free( src );
            return E_OUTOFMEMORY;
        }
    }

    hr = extract_folder_path( folder, &dest_dir );
    if (SUCCEEDED(hr))
    {
        if (option == NameCollisionOption_GenerateUniqueName)
        {
            int attempt;
            for (attempt = 0; attempt < 64; attempt++)
            {
                free( dest );
                dest = NULL;
                if (FAILED(hr = resolve_dest_file_path( dest_dir, leaf, option, &dest ))) break;
                if (CopyFileW( src, dest, TRUE ))
                {
                    hr = storage_file_create( dest, FALSE, &new_file );
                    break;
                }
                {
                    DWORD err = GetLastError();
                    if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS)
                    {
                        hr = storage_map_collision_hr( err );
                        break;
                    }
                    hr = storage_map_collision_hr( err );
                }
            }
        }
        else
        {
            hr = resolve_dest_file_path( dest_dir, leaf, option, &dest );
            if (SUCCEEDED(hr))
            {
                if (!CopyFileW( src, dest, option == NameCollisionOption_FailIfExists ))
                    hr = storage_map_collision_hr( GetLastError() );
                else
                    hr = storage_file_create( dest, FALSE, &new_file );
            }
        }
    }

    free( dest );
    free( dest_dir );
    free( leaf );
    free( src );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
            hr, (IUnknown *)new_file, (void **)operation );
    if (new_file) IStorageFile_Release( new_file );
    return hr;
}

static HRESULT WINAPI sfile_CopyOverloadDefaultNameAndOptions( IStorageFile *iface, IStorageFolder *folder,
        IAsyncOperation_StorageFile **op )
{
    return sfile_CopyOverload( iface, folder, NULL, NameCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfile_CopyOverloadDefaultOptions( IStorageFile *iface, IStorageFolder *folder, HSTRING name,
        IAsyncOperation_StorageFile **op )
{
    if (!name) return E_INVALIDARG;
    return sfile_CopyOverload( iface, folder, name, NameCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfile_CopyAndReplaceAsync( IStorageFile *iface, IStorageFile *file_to_replace, IAsyncAction **op )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *src = NULL, *dst = NULL;
    IStorageItem *dst_item = NULL;
    HSTRING hdst = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file_to_replace) return E_INVALIDARG;

    if (storage_file_is_readonly_appx( file_to_replace ))
        return storage_async_action_create( E_ACCESSDENIED, op );

    if (!(src = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    if (SUCCEEDED(hr = IStorageFile_QueryInterface( file_to_replace, &IID_IStorageItem, (void **)&dst_item )))
    {
        hr = IStorageItem_get_Path( dst_item, &hdst );
        IStorageItem_Release( dst_item );
    }
    if (SUCCEEDED(hr))
    {
        const WCHAR *raw = WindowsGetStringRawBuffer( hdst, NULL );
        dst = (raw && raw[0]) ? storage_strdup( raw ) : NULL;
        WindowsDeleteString( hdst );
        if (!dst) hr = E_INVALIDARG;
    }
    if (SUCCEEDED(hr))
    {
        if (!CopyFileW( src, dst, FALSE ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
    }
    free( dst );
    free( src );
    return storage_async_action_create( hr, op );
}

static HRESULT WINAPI sfile_MoveOverload( IStorageFile *iface, IStorageFolder *folder, HSTRING name,
        NameCollisionOption option, IAsyncAction **operation )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *src = NULL, *dest_dir = NULL, *leaf = NULL, *dest = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!folder) return E_INVALIDARG;
    if ((UINT32)option > NameCollisionOption_FailIfExists) return E_INVALIDARG;

    if (impl->is_readonly_appx)
        return storage_async_action_create( E_ACCESSDENIED, operation );

    if (!(src = sfile_dup_path( impl ))) return E_OUTOFMEMORY;

    if (name)
    {
        if (FAILED(hr = storage_validate_leaf_name( name, &leaf )))
        {
            free( src );
            return hr;
        }
    }
    else
    {
        if (!(leaf = storage_strdup( storage_path_leaf( src ) )))
        {
            free( src );
            return E_OUTOFMEMORY;
        }
    }

    hr = extract_folder_path( folder, &dest_dir );
    if (SUCCEEDED(hr))
    {
        if (option == NameCollisionOption_GenerateUniqueName)
        {
            int attempt;
            for (attempt = 0; attempt < 64; attempt++)
            {
                free( dest );
                dest = NULL;
                if (FAILED(hr = resolve_dest_file_path( dest_dir, leaf, option, &dest ))) break;
                if (MoveFileExW( src, dest, MOVEFILE_COPY_ALLOWED ))
                {
                    EnterCriticalSection( &impl->cs );
                    free( impl->path );
                    impl->path = dest;
                    dest = NULL;
                    LeaveCriticalSection( &impl->cs );
                    hr = S_OK;
                    break;
                }
                {
                    DWORD err = GetLastError();
                    if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS)
                    {
                        hr = storage_map_collision_hr( err );
                        break;
                    }
                    hr = storage_map_collision_hr( err );
                }
            }
        }
        else
        {
            hr = resolve_dest_file_path( dest_dir, leaf, option, &dest );
            if (SUCCEEDED(hr))
            {
                DWORD flags = MOVEFILE_COPY_ALLOWED | (option == NameCollisionOption_ReplaceExisting ? MOVEFILE_REPLACE_EXISTING : 0);
                if (!MoveFileExW( src, dest, flags ))
                    hr = storage_map_collision_hr( GetLastError() );
                else
                {
                    EnterCriticalSection( &impl->cs );
                    free( impl->path );
                    impl->path = dest;
                    dest = NULL;
                    LeaveCriticalSection( &impl->cs );
                }
            }
        }
    }

    free( dest );
    free( dest_dir );
    free( leaf );
    free( src );
    return storage_async_action_create( hr, operation );
}

static HRESULT WINAPI sfile_MoveOverloadDefaultNameAndOptions( IStorageFile *iface, IStorageFolder *folder, IAsyncAction **op )
{
    return sfile_MoveOverload( iface, folder, NULL, NameCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfile_MoveOverloadDefaultOptions( IStorageFile *iface, IStorageFolder *folder, HSTRING name, IAsyncAction **op )
{
    if (!name) return E_INVALIDARG;
    return sfile_MoveOverload( iface, folder, name, NameCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfile_MoveAndReplaceAsync( IStorageFile *iface, IStorageFile *file_to_replace, IAsyncAction **op )
{
    struct storage_file *impl = sfile_from_iface( iface );
    WCHAR *src = NULL, *dst = NULL;
    IStorageItem *dst_item = NULL;
    HSTRING hdst = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!file_to_replace) return E_INVALIDARG;

    if (impl->is_readonly_appx || storage_file_is_readonly_appx( file_to_replace ))
        return storage_async_action_create( E_ACCESSDENIED, op );

    if (!(src = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    if (SUCCEEDED(hr = IStorageFile_QueryInterface( file_to_replace, &IID_IStorageItem, (void **)&dst_item )))
    {
        hr = IStorageItem_get_Path( dst_item, &hdst );
        IStorageItem_Release( dst_item );
    }
    if (SUCCEEDED(hr))
    {
        const WCHAR *raw = WindowsGetStringRawBuffer( hdst, NULL );
        dst = (raw && raw[0]) ? storage_strdup( raw ) : NULL;
        WindowsDeleteString( hdst );
        if (!dst) hr = E_INVALIDARG;
    }
    if (SUCCEEDED(hr))
    {
        if (!MoveFileExW( src, dst, MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
        else
        {
            EnterCriticalSection( &impl->cs );
            free( impl->path );
            impl->path = dst;
            dst = NULL;
            LeaveCriticalSection( &impl->cs );
        }
    }
    free( dst );
    free( src );
    return storage_async_action_create( hr, op );
}

static const struct IStorageFileVtbl sfile_vtbl =
{
    sfile_QueryInterface, sfile_AddRef, sfile_Release, sfile_GetIids, sfile_GetRuntimeClassName, sfile_GetTrustLevel,
    sfile_get_FileType, sfile_get_ContentType, sfile_OpenAsync, sfile_OpenTransactedWriteAsync,
    sfile_CopyOverloadDefaultNameAndOptions, sfile_CopyOverloadDefaultOptions, sfile_CopyOverload,
    sfile_CopyAndReplaceAsync,
    sfile_MoveOverloadDefaultNameAndOptions, sfile_MoveOverloadDefaultOptions, sfile_MoveOverload,
    sfile_MoveAndReplaceAsync,
};

DEFINE_IINSPECTABLE( sfile2, IStorageFile2, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile2_OpenWithOptionsAsync( IStorageFile2 *iface, FileAccessMode mode, StorageOpenOptions opts,
        IAsyncOperation_IRandomAccessStream **op )
{
    return sfile_open_common( sfile2_impl_from( iface ), mode, opts, op );
}
static HRESULT WINAPI sfile2_OpenTransactedWriteWithOptionsAsync( IStorageFile2 *iface, StorageOpenOptions opts,
        IAsyncOperation_StorageStreamTransaction **op )
{
    return sfile_open_tx_common( sfile2_impl_from( iface ), opts, op );
}
static const struct IStorageFile2Vtbl sfile2_vtbl =
{
    sfile2_QueryInterface, sfile2_AddRef, sfile2_Release, sfile2_GetIids, sfile2_GetRuntimeClassName, sfile2_GetTrustLevel,
    sfile2_OpenWithOptionsAsync, sfile2_OpenTransactedWriteWithOptionsAsync,
};

DEFINE_IINSPECTABLE( sfile_item, IStorageItem, struct storage_file, IStorageFile_iface )

static HRESULT WINAPI sfile_item_RenameAsync( IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **op )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *leaf = NULL, *old_path = NULL, *new_path = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if ((UINT32)option > NameCollisionOption_FailIfExists) return E_INVALIDARG;
    if (FAILED(hr = storage_validate_leaf_name( name, &leaf ))) return hr;

    if (impl->is_readonly_appx)
    {
        free( leaf );
        return storage_async_action_create( E_ACCESSDENIED, op );
    }

    if (!(old_path = sfile_dup_path( impl ))) { free( leaf ); return E_OUTOFMEMORY; }
    hr = common_rename_on_disk( old_path, leaf, FALSE, option, &new_path );
    free( old_path );
    free( leaf );

    if (SUCCEEDED(hr))
    {
        EnterCriticalSection( &impl->cs );
        free( impl->path );
        impl->path = new_path;
        LeaveCriticalSection( &impl->cs );
    }
    return storage_async_action_create( hr, op );
}
static HRESULT WINAPI sfile_item_RenameAsyncOverloadDefaultOptions( IStorageItem *iface, HSTRING name, IAsyncAction **op )
{
    return sfile_item_RenameAsync( iface, name, NameCollisionOption_FailIfExists, op );
}
static HRESULT WINAPI sfile_item_DeleteAsync( IStorageItem *iface, StorageDeleteOption option, IAsyncAction **op )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr = S_OK;

    if (!op) return E_POINTER;
    *op = NULL;
    if (option != StorageDeleteOption_Default && option != StorageDeleteOption_PermanentDelete)
        return E_INVALIDARG;

    if (impl->is_readonly_appx)
        return storage_async_action_create( E_ACCESSDENIED, op );

    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    if (!DeleteFileW( path ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    free( path );
    return storage_async_action_create( hr, op );
}
static HRESULT WINAPI sfile_item_DeleteAsyncOverloadDefaultOptions( IStorageItem *iface, IAsyncAction **op )
{
    return sfile_item_DeleteAsync( iface, StorageDeleteOption_Default, op );
}
static HRESULT WINAPI sfile_item_GetBasicPropertiesAsync( IStorageItem *iface, IAsyncOperation_BasicProperties **op )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *path;
    IBasicProperties *bp = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = basic_properties_create_for_path( path, &bp );
    free( path );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_BasicProperties,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.BasicProperties>",
            hr, (IUnknown *)bp, (void **)op );
    if (bp) IBasicProperties_Release( bp );
    return hr;
}
static HRESULT WINAPI sfile_item_get_Name( IStorageItem *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_make_hstring( storage_path_leaf( path ), value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfile_item_get_Path( IStorageItem *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_make_hstring( path, value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfile_item_get_Attributes( IStorageItem *iface, FileAttributes *value )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WCHAR *path;
    DWORD attrs;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    attrs = GetFileAttributesW( path );
    free( path );
    *value = map_win32_to_winrt_attrs( attrs );
    if (impl->is_readonly_appx) *value |= FileAttributes_ReadOnly;
    return S_OK;
}
static HRESULT WINAPI sfile_item_get_DateCreated( IStorageItem *iface, DateTime *value )
{
    struct storage_file *impl = sfile_item_impl_from( iface );
    WIN32_FILE_ATTRIBUTE_DATA fad;
    WCHAR *path;

    if (!value) return E_INVALIDARG;
    value->UniversalTime = 0;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    if (GetFileAttributesExW( path, GetFileExInfoStandard, &fad ))
        value->UniversalTime = filetime_to_universal_time( &fad.ftCreationTime );
    free( path );
    return S_OK;
}
static HRESULT WINAPI sfile_item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = ((type & StorageItemTypes_File) != 0);
    return S_OK;
}

static const struct IStorageItemVtbl sfile_item_vtbl =
{
    sfile_item_QueryInterface, sfile_item_AddRef, sfile_item_Release, sfile_item_GetIids, sfile_item_GetRuntimeClassName, sfile_item_GetTrustLevel,
    sfile_item_RenameAsyncOverloadDefaultOptions, sfile_item_RenameAsync,
    sfile_item_DeleteAsyncOverloadDefaultOptions, sfile_item_DeleteAsync,
    sfile_item_GetBasicPropertiesAsync, sfile_item_get_Name, sfile_item_get_Path,
    sfile_item_get_Attributes, sfile_item_get_DateCreated, sfile_item_IsOfType,
};

DEFINE_IINSPECTABLE( sfile_item2, IStorageItem2, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile_item2_GetParentAsync( IStorageItem2 *iface, IAsyncOperation_StorageFolder **op )
{
    struct storage_file *impl = sfile_item2_impl_from( iface );
    WCHAR *path, *parent = NULL;
    IStorageFolder *folder = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = compute_parent_dir( path, &parent );
    free( path );
    if (SUCCEEDED(hr) && parent)
        hr = storage_folder_create( parent, STORAGE_VIRTUAL_NONE, NULL, &folder );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)op );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}
static HRESULT WINAPI sfile_item2_IsEqual( IStorageItem2 *iface, IStorageItem *other, boolean *value )
{
    struct storage_file *impl = sfile_item2_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = common_item_is_equal( path, other, value );
    free( path );
    return hr;
}
static const struct IStorageItem2Vtbl sfile_item2_vtbl =
{
    sfile_item2_QueryInterface, sfile_item2_AddRef, sfile_item2_Release, sfile_item2_GetIids, sfile_item2_GetRuntimeClassName, sfile_item2_GetTrustLevel,
    sfile_item2_GetParentAsync, sfile_item2_IsEqual,
};

DEFINE_IINSPECTABLE( sfile_props, IStorageItemProperties, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile_props_GetThumb1( IStorageItemProperties *i, ThumbnailMode m, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfile_props_GetThumb2( IStorageItemProperties *i, ThumbnailMode m, UINT32 s, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfile_props_GetThumb3( IStorageItemProperties *i, ThumbnailMode m, UINT32 s, ThumbnailOptions o, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfile_props_get_DisplayName( IStorageItemProperties *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_props_impl_from( iface );
    WCHAR *path, *dn;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    dn = storage_get_display_name_alloc( storage_path_leaf( path ), FALSE );
    free( path );
    hr = storage_make_hstring( dn, value );
    free( dn );
    return hr;
}
static HRESULT WINAPI sfile_props_get_DisplayType( IStorageItemProperties *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_props_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = common_item_display_type( path, FALSE, value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfile_props_get_FolderRelativeId( IStorageItemProperties *iface, HSTRING *value )
{
    struct storage_file *impl = sfile_props_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_make_hstring( storage_path_leaf( path ), value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfile_props_get_Properties( IStorageItemProperties *iface, IStorageItemContentProperties **value )
{
    return content_properties_create( value );
}
static const struct IStorageItemPropertiesVtbl sfile_props_vtbl =
{
    sfile_props_QueryInterface, sfile_props_AddRef, sfile_props_Release, sfile_props_GetIids, sfile_props_GetRuntimeClassName, sfile_props_GetTrustLevel,
    sfile_props_GetThumb1, sfile_props_GetThumb2, sfile_props_GetThumb3,
    sfile_props_get_DisplayName, sfile_props_get_DisplayType, sfile_props_get_FolderRelativeId, sfile_props_get_Properties,
};

DEFINE_IINSPECTABLE( sfile_props2, IStorageItemProperties2, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile_props2_GetScaled1( IStorageItemProperties2 *i, ThumbnailMode m, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfile_props2_GetScaled2( IStorageItemProperties2 *i, ThumbnailMode m, UINT32 s, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfile_props2_GetScaled3( IStorageItemProperties2 *i, ThumbnailMode m, UINT32 s, ThumbnailOptions o, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static const struct IStorageItemProperties2Vtbl sfile_props2_vtbl =
{
    sfile_props2_QueryInterface, sfile_props2_AddRef, sfile_props2_Release, sfile_props2_GetIids, sfile_props2_GetRuntimeClassName, sfile_props2_GetTrustLevel,
    sfile_props2_GetScaled1, sfile_props2_GetScaled2, sfile_props2_GetScaled3,
};

DEFINE_IINSPECTABLE( sfile_rasref, IRandomAccessStreamReference, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile_rasref_OpenReadAsync( IRandomAccessStreamReference *iface,
        IAsyncOperation_IRandomAccessStreamWithContentType **op )
{
    struct storage_file *impl = sfile_rasref_impl_from( iface );
    WCHAR *path, *ft, *ct;
    IRandomAccessStream *fstr = NULL;
    IRandomAccessStreamWithContentType *out_s = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    ft = storage_get_file_type_alloc( storage_path_leaf( path ) );
    ct = storage_get_content_type_alloc( ft );
    hr = file_stream_open( path, FileAccessMode_Read, StorageOpenOptions_AllowOnlyReaders,
            FileOpenDisposition_OpenExisting, TRUE, ct, &fstr );
    free( ct );
    free( ft );
    free( path );

    if (SUCCEEDED(hr))
    {
        hr = IRandomAccessStream_QueryInterface( fstr, &IID_IRandomAccessStreamWithContentType, (void **)&out_s );
        IRandomAccessStream_Release( fstr );
    }
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStreamWithContentType,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
            hr, (IUnknown *)out_s, (void **)op );
    if (out_s) IRandomAccessStreamWithContentType_Release( out_s );
    return hr;
}
static const struct IRandomAccessStreamReferenceVtbl sfile_rasref_vtbl =
{
    sfile_rasref_QueryInterface, sfile_rasref_AddRef, sfile_rasref_Release,
    sfile_rasref_GetIids, sfile_rasref_GetRuntimeClassName, sfile_rasref_GetTrustLevel,
    sfile_rasref_OpenReadAsync,
};

DEFINE_IINSPECTABLE( sfile_inref, IInputStreamReference, struct storage_file, IStorageFile_iface )
static HRESULT WINAPI sfile_inref_OpenSequentialReadAsync( IInputStreamReference *iface,
        IAsyncOperation_IInputStream **op )
{
    struct storage_file *impl = sfile_inref_impl_from( iface );
    WCHAR *path;
    IRandomAccessStream *fstr = NULL;
    IInputStream *ins = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfile_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = file_stream_open( path, FileAccessMode_Read, StorageOpenOptions_AllowOnlyReaders,
            FileOpenDisposition_OpenExisting, FALSE, NULL, &fstr );
    free( path );

    if (SUCCEEDED(hr))
    {
        hr = IRandomAccessStream_QueryInterface( fstr, &IID_IInputStream, (void **)&ins );
        IRandomAccessStream_Release( fstr );
    }
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IInputStream,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IInputStream>",
            hr, (IUnknown *)ins, (void **)op );
    if (ins) IInputStream_Release( ins );
    return hr;
}
static const struct IInputStreamReferenceVtbl sfile_inref_vtbl =
{
    sfile_inref_QueryInterface, sfile_inref_AddRef, sfile_inref_Release,
    sfile_inref_GetIids, sfile_inref_GetRuntimeClassName, sfile_inref_GetTrustLevel,
    sfile_inref_OpenSequentialReadAsync,
};

HRESULT storage_file_create( const WCHAR *path, BOOL is_readonly_appx, IStorageFile **out )
{
    struct storage_file *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStorageFile_iface.lpVtbl = &sfile_vtbl;
    impl->IStorageFile2_iface.lpVtbl = &sfile2_vtbl;
    impl->IStorageItem_iface.lpVtbl = &sfile_item_vtbl;
    impl->IStorageItem2_iface.lpVtbl = &sfile_item2_vtbl;
    impl->IStorageItemProperties_iface.lpVtbl = &sfile_props_vtbl;
    impl->IStorageItemProperties2_iface.lpVtbl = &sfile_props2_vtbl;
    impl->IRandomAccessStreamReference_iface.lpVtbl = &sfile_rasref_vtbl;
    impl->IInputStreamReference_iface.lpVtbl = &sfile_inref_vtbl;
    impl->ref = 1;
    impl->is_readonly_appx = is_readonly_appx;
    if (!(impl->path = storage_strdup( path )))
    {
        free( impl );
        return E_OUTOFMEMORY;
    }
    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": storage_file.cs" );

    *out = &impl->IStorageFile_iface;
    return S_OK;
}

/* ---- StorageFile Statics ---- */

struct sfile_statics
{
    IActivationFactory IActivationFactory_iface;
    IStorageFileStatics IStorageFileStatics_iface;
    IStorageFileStatics2 IStorageFileStatics2_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct sfile_statics *sfile_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sfile_statics, IActivationFactory_iface );
}

static HRESULT WINAPI sfile_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sfile_statics *impl = sfile_statics_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFileStatics ))
        *out = &impl->IStorageFileStatics_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFileStatics2 ))
        *out = &impl->IStorageFileStatics2_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI sfile_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &sfile_statics_from_factory( iface )->ref ); }
static ULONG WINAPI sfile_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &sfile_statics_from_factory( iface )->ref ); }
static HRESULT WINAPI sfile_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IStorageFileStatics, IID_IStorageFileStatics2 };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sfile_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI sfile_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sfile_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl sfile_factory_vtbl =
{
    sfile_factory_QueryInterface, sfile_factory_AddRef, sfile_factory_Release,
    sfile_factory_GetIids, sfile_factory_GetRuntimeClassName, sfile_factory_GetTrustLevel, sfile_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( sfile_st1, IStorageFileStatics, struct sfile_statics, IActivationFactory_iface )

static HRESULT WINAPI sfile_st1_GetFileFromPathAsync( IStorageFileStatics *iface, HSTRING path,
        IAsyncOperation_StorageFile **operation )
{
    WCHAR *canon = NULL;
    DWORD attrs;
    IStorageFile *file = NULL;
    HRESULT hr;

    TRACE( "iface %p, path %s, op %p.\n", iface, debugstr_hstring( path ), operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (FAILED(hr = storage_validate_absolute_path( path, &canon )))
        return hr;

    attrs = GetFileAttributesW( canon );
    if (attrs == INVALID_FILE_ATTRIBUTES)
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else
        hr = storage_file_create( canon, FALSE, &file );
    free( canon );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
            hr, (IUnknown *)file, (void **)operation );
    if (file) IStorageFile_Release( file );
    return hr;
}

static HRESULT WINAPI sfile_st1_GetFileFromApplicationUriAsync( IStorageFileStatics *iface,
        IUriRuntimeClass *uri, IAsyncOperation_StorageFile **operation )
{
    WCHAR *resolved = NULL;
    BOOL readonly = FALSE;
    DWORD attrs;
    IStorageFile *file = NULL;
    HRESULT hr;

    TRACE( "iface %p, uri %p, op %p.\n", iface, uri, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!uri) return E_POINTER;

    if (FAILED(hr = storage_resolve_application_uri( uri, &resolved, &readonly )))
        return hr;

    attrs = GetFileAttributesW( resolved );
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY))
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else
        hr = storage_file_create( resolved, readonly, &file );
    free( resolved );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
            hr, (IUnknown *)file, (void **)operation );
    if (file) IStorageFile_Release( file );
    return hr;
}

static HRESULT WINAPI sfile_st1_CreateStreamedFileAsync( IStorageFileStatics *i, HSTRING name,
        IStreamedFileDataRequestedHandler *cb, IRandomAccessStreamReference *thumb, IAsyncOperation_StorageFile **op )
{
    if (!op) return E_POINTER;
    *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI sfile_st1_ReplaceWithStreamedFileAsync( IStorageFileStatics *i, IStorageFile *f,
        IStreamedFileDataRequestedHandler *cb, IRandomAccessStreamReference *thumb, IAsyncOperation_StorageFile **op )
{
    if (!op) return E_POINTER;
    *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI sfile_st1_CreateStreamedFileFromUriAsync( IStorageFileStatics *i, HSTRING name,
        IUriRuntimeClass *uri, IRandomAccessStreamReference *thumb, IAsyncOperation_StorageFile **op )
{
    if (!op) return E_POINTER;
    *op = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI sfile_st1_ReplaceWithStreamedFileFromUriAsync( IStorageFileStatics *i, IStorageFile *f,
        IUriRuntimeClass *uri, IRandomAccessStreamReference *thumb, IAsyncOperation_StorageFile **op )
{
    if (!op) return E_POINTER;
    *op = NULL;
    return E_NOTIMPL;
}

static const struct IStorageFileStaticsVtbl sfile_st1_vtbl =
{
    sfile_st1_QueryInterface, sfile_st1_AddRef, sfile_st1_Release, sfile_st1_GetIids, sfile_st1_GetRuntimeClassName, sfile_st1_GetTrustLevel,
    sfile_st1_GetFileFromPathAsync, sfile_st1_GetFileFromApplicationUriAsync,
    sfile_st1_CreateStreamedFileAsync, sfile_st1_ReplaceWithStreamedFileAsync,
    sfile_st1_CreateStreamedFileFromUriAsync, sfile_st1_ReplaceWithStreamedFileFromUriAsync,
};

DEFINE_IINSPECTABLE( sfile_st2, IStorageFileStatics2, struct sfile_statics, IActivationFactory_iface )
static HRESULT WINAPI sfile_st2_GetFileFromPathForUserAsync( IStorageFileStatics2 *iface, IUser *user,
        HSTRING path, IAsyncOperation_StorageFile **op )
{
    return sfile_st1_GetFileFromPathAsync( &sfile_st2_impl_from( iface )->IStorageFileStatics_iface, path, op );
}
static const struct IStorageFileStatics2Vtbl sfile_st2_vtbl =
{
    sfile_st2_QueryInterface, sfile_st2_AddRef, sfile_st2_Release, sfile_st2_GetIids, sfile_st2_GetRuntimeClassName, sfile_st2_GetTrustLevel,
    sfile_st2_GetFileFromPathForUserAsync,
};

static struct sfile_statics sfile_statics_inst =
{
    { &sfile_factory_vtbl }, { &sfile_st1_vtbl }, { &sfile_st2_vtbl }, NULL, 1,
};
IActivationFactory *storage_file_factory = &sfile_statics_inst.IActivationFactory_iface;

/* ---- StorageFolder Implementation ---- */

struct storage_folder
{
    IStorageFolder IStorageFolder_iface;
    IStorageFolder2 IStorageFolder2_iface;
    IStorageItem IStorageItem_iface;
    IStorageItem2 IStorageItem2_iface;
    IStorageItemProperties IStorageItemProperties_iface;
    IStorageItemProperties2 IStorageItemProperties2_iface;
    IUnknown *ftm;
    LONG ref;

    CRITICAL_SECTION cs;
    WCHAR *path;
    enum storage_virtual_folder_kind virtual_kind;
    WCHAR *virtual_name;
};

static inline struct storage_folder *sfolder_from_iface( IStorageFolder *iface )
{
    return CONTAINING_RECORD( iface, struct storage_folder, IStorageFolder_iface );
}

static WCHAR *sfolder_dup_path( struct storage_folder *impl )
{
    WCHAR *copy;
    EnterCriticalSection( &impl->cs );
    copy = storage_strdup( impl->path );
    LeaveCriticalSection( &impl->cs );
    return copy;
}

static HRESULT WINAPI sfolder_QueryInterface( IStorageFolder *iface, REFIID iid, void **out )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStorageFolder ))
        *out = &impl->IStorageFolder_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFolder2 ))
        *out = &impl->IStorageFolder2_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItem ))
        *out = &impl->IStorageItem_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItem2 ))
        *out = &impl->IStorageItem2_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemProperties ))
        *out = &impl->IStorageItemProperties_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItemProperties2 ))
        *out = &impl->IStorageItemProperties2_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IStorageFolder_iface, iid, out );
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    IStorageFolder_AddRef( &impl->IStorageFolder_iface );
    return S_OK;
}
static ULONG WINAPI sfolder_AddRef( IStorageFolder *iface ) { return InterlockedIncrement( &sfolder_from_iface( iface )->ref ); }
static ULONG WINAPI sfolder_Release( IStorageFolder *iface )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->path );
        free( impl->virtual_name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI sfolder_GetIids( IStorageFolder *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IStorageFolder, IID_IStorageItem, IID_IStorageItemProperties,
                         IID_IStorageItemProperties2, IID_IStorageItem2, IID_IStorageFolder2 };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sfolder_GetRuntimeClassName( IStorageFolder *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_StorageFolder, n );
}
static HRESULT WINAPI sfolder_GetTrustLevel( IStorageFolder *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sfolder_CreateFileAsync( IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
        IAsyncOperation_StorageFile **operation )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    WCHAR *parent = NULL, *target = NULL, *target_dir = NULL;
    IStorageFile *file = NULL;
    HANDLE h = INVALID_HANDLE_VALUE;
    HRESULT hr;

    TRACE( "iface %p, name %s, options %u, op %p.\n", iface, debugstr_hstring( name ), options, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if ((UINT32)options > CreationCollisionOption_OpenIfExists) return E_INVALIDARG;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>", E_ACCESSDENIED, NULL, (void **)operation );

    if (!(parent = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_validate_child_path( parent, name, &target )))
    {
        free( parent );
        return hr;
    }

    if (SUCCEEDED(hr = storage_ensure_parent_dirs( target )))
    {
        if (options == CreationCollisionOption_GenerateUniqueName)
        {
            WCHAR *orig_leaf = storage_strdup( storage_path_leaf( target ) );
            hr = orig_leaf ? compute_parent_dir( target, &target_dir ) : E_OUTOFMEMORY;
            if (SUCCEEDED(hr) && !target_dir) hr = E_INVALIDARG;
            if (SUCCEEDED(hr))
            {
                int attempt;
                for (attempt = 0; attempt < 64; attempt++)
                {
                    WCHAR *uniq = NULL;
                    if (FAILED(hr = storage_generate_unique_path( target_dir, orig_leaf, FALSE, &uniq ))) break;
                    free( target );
                    target = uniq;
                    h = CreateFileW( target, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
                    if (h != INVALID_HANDLE_VALUE)
                    {
                        hr = S_OK;
                        break;
                    }
                    {
                        DWORD err = GetLastError();
                        hr = storage_map_collision_hr( err );
                        if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS) break;
                    }
                }
            }
            free( orig_leaf );
            free( target_dir );
        }
        else if (options == CreationCollisionOption_ReplaceExisting)
        {
            DWORD attrs = GetFileAttributesW( target );
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
                hr = E_ACCESSDENIED;
            else
            {
                h = CreateFileW( target, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
                if (h == INVALID_HANDLE_VALUE) hr = HRESULT_FROM_WIN32( GetLastError() );
            }
        }
        else if (options == CreationCollisionOption_FailIfExists)
        {
            if (GetFileAttributesW( target ) != INVALID_FILE_ATTRIBUTES)
                hr = HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
            else
            {
                h = CreateFileW( target, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
                if (h == INVALID_HANDLE_VALUE) hr = storage_map_collision_hr( GetLastError() );
            }
        }
        else /* CreationCollisionOption_OpenIfExists */
        {
            DWORD attrs = GetFileAttributesW( target );
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
                hr = HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
            else
            {
                h = CreateFileW( target, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
                if (h == INVALID_HANDLE_VALUE) hr = HRESULT_FROM_WIN32( GetLastError() );
            }
        }

        if (h != INVALID_HANDLE_VALUE)
        {
            CloseHandle( h );
            hr = storage_file_create( target, FALSE, &file );
        }
    }

    free( target );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
            hr, (IUnknown *)file, (void **)operation );
    if (file) IStorageFile_Release( file );
    return hr;
}

static HRESULT WINAPI sfolder_CreateFileAsyncOverloadDefaultOptions( IStorageFolder *iface, HSTRING name,
        IAsyncOperation_StorageFile **op )
{
    return sfolder_CreateFileAsync( iface, name, CreationCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfolder_CreateFolderAsync( IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
        IAsyncOperation_StorageFolder **operation )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    WCHAR *parent = NULL, *target = NULL, *target_dir = NULL;
    IStorageFolder *folder = NULL;
    HRESULT hr;

    TRACE( "iface %p, name %s, options %u, op %p.\n", iface, debugstr_hstring( name ), options, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if ((UINT32)options > CreationCollisionOption_OpenIfExists) return E_INVALIDARG;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>", E_ACCESSDENIED, NULL, (void **)operation );

    if (!(parent = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_validate_child_path( parent, name, &target )))
    {
        free( parent );
        return hr;
    }

    if (SUCCEEDED(hr = storage_ensure_parent_dirs( target )))
    {
        DWORD attrs = GetFileAttributesW( target );

        if (options == CreationCollisionOption_GenerateUniqueName)
        {
            WCHAR *orig_leaf = storage_strdup( storage_path_leaf( target ) );
            hr = orig_leaf ? compute_parent_dir( target, &target_dir ) : E_OUTOFMEMORY;
            if (SUCCEEDED(hr) && !target_dir) hr = E_INVALIDARG;
            if (SUCCEEDED(hr))
            {
                int attempt;
                for (attempt = 0; attempt < 64; attempt++)
                {
                    WCHAR *uniq = NULL;
                    if (FAILED(hr = storage_generate_unique_path( target_dir, orig_leaf, TRUE, &uniq ))) break;
                    free( target );
                    target = uniq;
                    if (CreateDirectoryW( target, NULL ))
                    {
                        hr = S_OK;
                        break;
                    }
                    {
                        DWORD err = GetLastError();
                        hr = storage_map_collision_hr( err );
                        if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS) break;
                    }
                }
            }
            free( orig_leaf );
            free( target_dir );
        }
        else if (options == CreationCollisionOption_ReplaceExisting)
        {
            if (attrs != INVALID_FILE_ATTRIBUTES)
            {
                if (attrs & FILE_ATTRIBUTE_DIRECTORY)
                {
                    if (attrs & FILE_ATTRIBUTE_REPARSE_POINT)
                    {
                        if (!RemoveDirectoryW( target ) || !CreateDirectoryW( target, NULL ))
                            hr = HRESULT_FROM_WIN32( GetLastError() );
                    }
                    else
                    {
                        hr = storage_delete_dir_recursive( target, FALSE );
                    }
                }
                else
                {
                    if (!DeleteFileW( target ) || !CreateDirectoryW( target, NULL ))
                        hr = HRESULT_FROM_WIN32( GetLastError() );
                }
            }
            else if (!CreateDirectoryW( target, NULL ))
                hr = HRESULT_FROM_WIN32( GetLastError() );
        }
        else if (options == CreationCollisionOption_FailIfExists)
        {
            if (attrs != INVALID_FILE_ATTRIBUTES)
                hr = HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
            else if (!CreateDirectoryW( target, NULL ))
                hr = storage_map_collision_hr( GetLastError() );
        }
        else /* CreationCollisionOption_OpenIfExists */
        {
            if (attrs != INVALID_FILE_ATTRIBUTES)
            {
                if (!(attrs & FILE_ATTRIBUTE_DIRECTORY))
                    hr = HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );
            }
            else if (!CreateDirectoryW( target, NULL ))
                hr = HRESULT_FROM_WIN32( GetLastError() );
        }

        if (SUCCEEDED(hr))
            hr = storage_folder_create( target, STORAGE_VIRTUAL_NONE, NULL, &folder );
    }

    free( target );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)operation );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}

static HRESULT WINAPI sfolder_CreateFolderAsyncOverloadDefaultOptions( IStorageFolder *iface, HSTRING name,
        IAsyncOperation_StorageFolder **op )
{
    return sfolder_CreateFolderAsync( iface, name, CreationCollisionOption_FailIfExists, op );
}

static HRESULT WINAPI sfolder_GetFileAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFile **op )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    WCHAR *parent = NULL, *target = NULL;
    DWORD attrs;
    IStorageFile *file = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
                HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), NULL, (void **)op );

    if (!(parent = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_validate_child_path( parent, name, &target )))
    {
        free( parent );
        return hr;
    }

    attrs = GetFileAttributesW( target );
    if (attrs == INVALID_FILE_ATTRIBUTES)
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        hr = E_INVALIDARG;
    else
        hr = storage_file_create( target, FALSE, &file );

    free( target );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>",
            hr, (IUnknown *)file, (void **)op );
    if (file) IStorageFile_Release( file );
    return hr;
}

static HRESULT WINAPI sfolder_GetFolderAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFolder **op )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    WCHAR *parent = NULL, *target = NULL;
    DWORD attrs;
    IStorageFolder *folder = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
                HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), NULL, (void **)op );

    if (!(parent = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_validate_child_path( parent, name, &target )))
    {
        free( parent );
        return hr;
    }

    attrs = GetFileAttributesW( target );
    if (attrs == INVALID_FILE_ATTRIBUTES)
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY))
        hr = E_INVALIDARG;
    else
        hr = storage_folder_create( target, STORAGE_VIRTUAL_NONE, NULL, &folder );

    free( target );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)op );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}

static HRESULT sfolder_get_item_common( struct storage_folder *impl, HSTRING name, BOOL allow_missing,
        IAsyncOperation_IStorageItem **op )
{
    WCHAR *parent = NULL, *target = NULL;
    DWORD attrs;
    IStorageItem *item = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_op_iface_create( &IID_IAsyncOperation_IStorageItem,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.IStorageItem>",
                allow_missing ? S_OK : HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), NULL, (void **)op );

    if (!(parent = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_validate_child_path( parent, name, &target )))
    {
        free( parent );
        return hr;
    }

    attrs = GetFileAttributesW( target );
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        hr = allow_missing ? S_OK : HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    }
    else if (attrs & FILE_ATTRIBUTE_DIRECTORY)
    {
        IStorageFolder *f = NULL;
        if (SUCCEEDED(hr = storage_folder_create( target, STORAGE_VIRTUAL_NONE, NULL, &f )))
        {
            hr = IStorageFolder_QueryInterface( f, &IID_IStorageItem, (void **)&item );
            IStorageFolder_Release( f );
        }
    }
    else
    {
        IStorageFile *f = NULL;
        if (SUCCEEDED(hr = storage_file_create( target, FALSE, &f )))
        {
            hr = IStorageFile_QueryInterface( f, &IID_IStorageItem, (void **)&item );
            IStorageFile_Release( f );
        }
    }

    free( target );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IStorageItem,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.IStorageItem>",
            hr, (IUnknown *)item, (void **)op );
    if (item) IStorageItem_Release( item );
    return hr;
}

static HRESULT WINAPI sfolder_GetItemAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_IStorageItem **op )
{
    return sfolder_get_item_common( sfolder_from_iface( iface ), name, FALSE, op );
}

struct enum_entry
{
    WCHAR *name;
    WCHAR *full_path;
    BOOL is_folder;
};

static int __cdecl compare_enum_entries( const void *a, const void *b )
{
    const struct enum_entry *ea = a, *eb = b;
    if (ea->is_folder != eb->is_folder)
        return ea->is_folder ? -1 : 1;
    return CompareStringOrdinal( ea->name, -1, eb->name, -1, TRUE ) - CSTR_EQUAL;
}

enum enum_mode { ENUM_FILES, ENUM_FOLDERS, ENUM_ITEMS };

static HRESULT sfolder_enumerate( struct storage_folder *impl, enum enum_mode mode,
        IUnknown ***out_items, UINT32 *out_count )
{
    struct enum_entry *entries = NULL;
    UINT32 count = 0, cap = 0, i;
    IUnknown **objs = NULL;
    HRESULT hr = S_OK;

    *out_items = NULL;
    *out_count = 0;

    if (impl->virtual_kind == STORAGE_VIRTUAL_EMPTY)
        return S_OK;

    if (impl->virtual_kind == STORAGE_VIRTUAL_REMOVABLE)
    {
        if (mode != ENUM_FILES)
        {
            DWORD len = GetLogicalDriveStringsW( 0, NULL );
            if (len > 0)
            {
                WCHAR *buf = malloc( (len + 2) * sizeof(WCHAR) );
                if (!buf) return E_OUTOFMEMORY;
                if (GetLogicalDriveStringsW( len + 1, buf ))
                {
                    const WCHAR *p;
                    for (p = buf; *p; p += wcslen( p ) + 1)
                    {
                        if (GetDriveTypeW( p ) == DRIVE_REMOVABLE)
                        {
                            if (count == cap)
                            {
                                size_t max_entries = (~(size_t)0) / sizeof(*entries);
                                UINT32 ncap;
                                struct enum_entry *grown;
                                if ((size_t)cap >= max_entries || cap > (~(UINT32)0) / 2 || (size_t)cap > max_entries / 2)
                                {
                                    hr = E_OUTOFMEMORY;
                                    break;
                                }
                                ncap = cap ? cap * 2 : 8;
                                grown = realloc( entries, (size_t)ncap * sizeof(*entries) );
                                if (!grown) { hr = E_OUTOFMEMORY; break; }
                                entries = grown;
                                cap = ncap;
                            }
                            entries[count].name = storage_strdup( p );
                            entries[count].full_path = storage_strdup( p );
                            if (!entries[count].name || !entries[count].full_path)
                            {
                                free( entries[count].name );
                                free( entries[count].full_path );
                                hr = E_OUTOFMEMORY;
                                break;
                            }
                            entries[count].is_folder = TRUE;
                            count++;
                        }
                    }
                }
                free( buf );
            }
        }
    }
    else
    {
        WCHAR *parent = sfolder_dup_path( impl );
        size_t plen;
        BOOL need_sep;
        WCHAR *pattern;
        WIN32_FIND_DATAW fd;
        HANDLE hfind;

        if (!parent) return E_OUTOFMEMORY;
        plen = wcslen( parent );
        need_sep = (plen > 0 && parent[plen - 1] != '\\');
        if (!(pattern = malloc( (plen + 3) * sizeof(WCHAR) ))) { free( parent ); return E_OUTOFMEMORY; }
        swprintf( pattern, plen + 3, L"%s%s*", parent, need_sep ? L"\\" : L"" );

        hfind = FindFirstFileW( pattern, &fd );
        free( pattern );
        if (hfind == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
                hr = HRESULT_FROM_WIN32( err );
        }
        else
        {
            do
            {
                BOOL is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                size_t clen;
                WCHAR *full;

                if (!wcscmp( fd.cFileName, L"." ) || !wcscmp( fd.cFileName, L".." ))
                    continue;
                if (mode == ENUM_FILES && is_dir) continue;
                if (mode == ENUM_FOLDERS && !is_dir) continue;

                if (count == cap)
                {
                    size_t max_entries = (~(size_t)0) / sizeof(*entries);
                    UINT32 ncap;
                    struct enum_entry *grown;
                    if ((size_t)cap >= max_entries || cap > (~(UINT32)0) / 2 || (size_t)cap > max_entries / 2)
                    {
                        hr = E_OUTOFMEMORY;
                        break;
                    }
                    ncap = cap ? cap * 2 : 16;
                    grown = realloc( entries, (size_t)ncap * sizeof(*entries) );
                    if (!grown) { hr = E_OUTOFMEMORY; break; }
                    entries = grown;
                    cap = ncap;
                }

                clen = plen + (need_sep ? 1 : 0) + wcslen( fd.cFileName ) + 1;
                if (!(full = malloc( clen * sizeof(WCHAR) ))) { hr = E_OUTOFMEMORY; break; }
                swprintf( full, clen, L"%s%s%s", parent, need_sep ? L"\\" : L"", fd.cFileName );

                entries[count].name = storage_strdup( fd.cFileName );
                if (!entries[count].name)
                {
                    free( full );
                    hr = E_OUTOFMEMORY;
                    break;
                }
                entries[count].full_path = full;
                entries[count].is_folder = is_dir;
                count++;
            } while (FindNextFileW( hfind, &fd ));
            FindClose( hfind );
        }
        free( parent );
    }

    if (SUCCEEDED(hr) && count > 1)
        qsort( entries, count, sizeof(*entries), compare_enum_entries );

    if (SUCCEEDED(hr) && count > 0)
    {
        if (!(objs = calloc( count, sizeof(IUnknown *) )))
            hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < count; i++)
            {
                if (entries[i].is_folder)
                {
                    IStorageFolder *f = NULL;
                    hr = storage_folder_create( entries[i].full_path, STORAGE_VIRTUAL_NONE, NULL, &f );
                    if (SUCCEEDED(hr))
                    {
                        if (mode == ENUM_ITEMS)
                        {
                            hr = IStorageFolder_QueryInterface( f, &IID_IStorageItem, (void **)&objs[i] );
                            IStorageFolder_Release( f );
                        }
                        else objs[i] = (IUnknown *)f;
                    }
                }
                else
                {
                    IStorageFile *f = NULL;
                    hr = storage_file_create( entries[i].full_path, FALSE, &f );
                    if (SUCCEEDED(hr))
                    {
                        if (mode == ENUM_ITEMS)
                        {
                            hr = IStorageFile_QueryInterface( f, &IID_IStorageItem, (void **)&objs[i] );
                            IStorageFile_Release( f );
                        }
                        else objs[i] = (IUnknown *)f;
                    }
                }
                if (FAILED(hr))
                {
                    while (i > 0) { --i; IUnknown_Release( objs[i] ); }
                    free( objs );
                    objs = NULL;
                    break;
                }
            }
        }
    }

    for (i = 0; i < count; i++)
    {
        free( entries[i].name );
        free( entries[i].full_path );
    }
    free( entries );

    if (SUCCEEDED(hr))
    {
        *out_items = objs;
        *out_count = count;
    }
    return hr;
}

static HRESULT WINAPI sfolder_GetFilesAsyncOverloadDefaultOptionsStartAndCount( IStorageFolder *iface,
        IAsyncOperation_IVectorView_StorageFile **op )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    IUnknown **items = NULL;
    UINT32 count = 0;
    IVectorView_StorageFile *view = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    hr = sfolder_enumerate( impl, ENUM_FILES, &items, &count );
    if (SUCCEEDED(hr))
        hr = obj_vector_view_create_take( &IID_IVectorView_StorageFile, &IID_IIterable_StorageFile,
                &IID_IIterator_StorageFile,
                L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFile>",
                L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.StorageFile>",
                items, count, (void **)&view );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IVectorView_StorageFile,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFile>>",
            hr, (IUnknown *)view, (void **)op );
    if (view) IVectorView_StorageFile_Release( view );
    return hr;
}

static HRESULT WINAPI sfolder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount( IStorageFolder *iface,
        IAsyncOperation_IVectorView_StorageFolder **op )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    IUnknown **items = NULL;
    UINT32 count = 0;
    IVectorView_StorageFolder *view = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    hr = sfolder_enumerate( impl, ENUM_FOLDERS, &items, &count );
    if (SUCCEEDED(hr))
        hr = obj_vector_view_create_take( &IID_IVectorView_StorageFolder, &IID_IIterable_StorageFolder,
                &IID_IIterator_StorageFolder,
                L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFolder>",
                L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.StorageFolder>",
                items, count, (void **)&view );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IVectorView_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.StorageFolder>>",
            hr, (IUnknown *)view, (void **)op );
    if (view) IVectorView_StorageFolder_Release( view );
    return hr;
}

static HRESULT WINAPI sfolder_GetItemsAsyncOverloadDefaultStartAndCount( IStorageFolder *iface,
        IAsyncOperation_IVectorView_IStorageItem **op )
{
    struct storage_folder *impl = sfolder_from_iface( iface );
    IUnknown **items = NULL;
    UINT32 count = 0;
    IVectorView_IStorageItem *view = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    hr = sfolder_enumerate( impl, ENUM_ITEMS, &items, &count );
    if (SUCCEEDED(hr))
        hr = obj_vector_view_create_take( &IID_IVectorView_IStorageItem, &IID_IIterable_IStorageItem,
                &IID_IIterator_IStorageItem,
                L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>",
                L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.IStorageItem>",
                items, count, (void **)&view );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IVectorView_IStorageItem,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>>",
            hr, (IUnknown *)view, (void **)op );
    if (view) IVectorView_IStorageItem_Release( view );
    return hr;
}

static const struct IStorageFolderVtbl sfolder_vtbl =
{
    sfolder_QueryInterface, sfolder_AddRef, sfolder_Release, sfolder_GetIids, sfolder_GetRuntimeClassName, sfolder_GetTrustLevel,
    sfolder_CreateFileAsyncOverloadDefaultOptions, sfolder_CreateFileAsync,
    sfolder_CreateFolderAsyncOverloadDefaultOptions, sfolder_CreateFolderAsync,
    sfolder_GetFileAsync, sfolder_GetFolderAsync, sfolder_GetItemAsync,
    sfolder_GetFilesAsyncOverloadDefaultOptionsStartAndCount,
    sfolder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount,
    sfolder_GetItemsAsyncOverloadDefaultStartAndCount,
};

DEFINE_IINSPECTABLE( sfolder2, IStorageFolder2, struct storage_folder, IStorageFolder_iface )
static HRESULT WINAPI sfolder2_TryGetItemAsync( IStorageFolder2 *iface, HSTRING name, IAsyncOperation_IStorageItem **op )
{
    return sfolder_get_item_common( sfolder2_impl_from( iface ), name, TRUE, op );
}
static const struct IStorageFolder2Vtbl sfolder2_vtbl =
{
    sfolder2_QueryInterface, sfolder2_AddRef, sfolder2_Release, sfolder2_GetIids, sfolder2_GetRuntimeClassName, sfolder2_GetTrustLevel,
    sfolder2_TryGetItemAsync,
};

DEFINE_IINSPECTABLE( sfolder_item, IStorageItem, struct storage_folder, IStorageFolder_iface )

static HRESULT WINAPI sfolder_item_RenameAsync( IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **op )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *leaf = NULL, *old_path = NULL, *new_path = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if ((UINT32)option > NameCollisionOption_FailIfExists) return E_INVALIDARG;
    if (FAILED(hr = storage_validate_leaf_name( name, &leaf ))) return hr;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
    {
        free( leaf );
        return storage_async_action_create( E_ACCESSDENIED, op );
    }

    if (!(old_path = sfolder_dup_path( impl ))) { free( leaf ); return E_OUTOFMEMORY; }
    hr = common_rename_on_disk( old_path, leaf, TRUE, option, &new_path );
    free( old_path );
    free( leaf );

    if (SUCCEEDED(hr))
    {
        EnterCriticalSection( &impl->cs );
        free( impl->path );
        impl->path = new_path;
        LeaveCriticalSection( &impl->cs );
    }
    return storage_async_action_create( hr, op );
}
static HRESULT WINAPI sfolder_item_RenameAsyncOverloadDefaultOptions( IStorageItem *iface, HSTRING name, IAsyncAction **op )
{
    return sfolder_item_RenameAsync( iface, name, NameCollisionOption_FailIfExists, op );
}
static HRESULT WINAPI sfolder_item_DeleteAsync( IStorageItem *iface, StorageDeleteOption option, IAsyncAction **op )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (option != StorageDeleteOption_Default && option != StorageDeleteOption_PermanentDelete)
        return E_INVALIDARG;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_async_action_create( E_ACCESSDENIED, op );

    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (GetFileAttributesW( path ) == INVALID_FILE_ATTRIBUTES)
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else
        hr = storage_delete_dir_recursive( path, TRUE );
    free( path );
    return storage_async_action_create( hr, op );
}
static HRESULT WINAPI sfolder_item_DeleteAsyncOverloadDefaultOptions( IStorageItem *iface, IAsyncAction **op )
{
    return sfolder_item_DeleteAsync( iface, StorageDeleteOption_Default, op );
}
static HRESULT WINAPI sfolder_item_GetBasicPropertiesAsync( IStorageItem *iface, IAsyncOperation_BasicProperties **op )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *path;
    IBasicProperties *bp = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = basic_properties_create_for_path( path, &bp );
    free( path );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_BasicProperties,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.BasicProperties>",
            hr, (IUnknown *)bp, (void **)op );
    if (bp) IBasicProperties_Release( bp );
    return hr;
}
static HRESULT WINAPI sfolder_item_get_Name( IStorageItem *iface, HSTRING *value )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
        return storage_make_hstring( impl->virtual_name, value );
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_make_hstring( storage_path_leaf( path ), value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfolder_item_get_Path( IStorageItem *iface, HSTRING *value )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = storage_make_hstring( path, value );
    free( path );
    return hr;
}
static HRESULT WINAPI sfolder_item_get_Attributes( IStorageItem *iface, FileAttributes *value )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WCHAR *path;
    DWORD attrs;

    if (!value) return E_INVALIDARG;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE)
    {
        *value = FileAttributes_Directory;
        return S_OK;
    }
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    attrs = GetFileAttributesW( path );
    free( path );
    *value = map_win32_to_winrt_attrs( attrs );
    return S_OK;
}
static HRESULT WINAPI sfolder_item_get_DateCreated( IStorageItem *iface, DateTime *value )
{
    struct storage_folder *impl = sfolder_item_impl_from( iface );
    WIN32_FILE_ATTRIBUTE_DATA fad;
    WCHAR *path;

    if (!value) return E_INVALIDARG;
    value->UniversalTime = 0;
    if (impl->virtual_kind != STORAGE_VIRTUAL_NONE) return S_OK;
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    if (GetFileAttributesExW( path, GetFileExInfoStandard, &fad ))
        value->UniversalTime = filetime_to_universal_time( &fad.ftCreationTime );
    free( path );
    return S_OK;
}
static HRESULT WINAPI sfolder_item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = ((type & StorageItemTypes_Folder) != 0);
    return S_OK;
}

static const struct IStorageItemVtbl sfolder_item_vtbl =
{
    sfolder_item_QueryInterface, sfolder_item_AddRef, sfolder_item_Release, sfolder_item_GetIids, sfolder_item_GetRuntimeClassName, sfolder_item_GetTrustLevel,
    sfolder_item_RenameAsyncOverloadDefaultOptions, sfolder_item_RenameAsync,
    sfolder_item_DeleteAsyncOverloadDefaultOptions, sfolder_item_DeleteAsync,
    sfolder_item_GetBasicPropertiesAsync, sfolder_item_get_Name, sfolder_item_get_Path,
    sfolder_item_get_Attributes, sfolder_item_get_DateCreated, sfolder_item_IsOfType,
};

DEFINE_IINSPECTABLE( sfolder_item2, IStorageItem2, struct storage_folder, IStorageFolder_iface )
static HRESULT WINAPI sfolder_item2_GetParentAsync( IStorageItem2 *iface, IAsyncOperation_StorageFolder **op )
{
    struct storage_folder *impl = sfolder_item2_impl_from( iface );
    WCHAR *path, *parent = NULL;
    IStorageFolder *folder = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;
    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = compute_parent_dir( path, &parent );
    free( path );
    if (SUCCEEDED(hr) && parent)
        hr = storage_folder_create( parent, STORAGE_VIRTUAL_NONE, NULL, &folder );
    free( parent );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)op );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}
static HRESULT WINAPI sfolder_item2_IsEqual( IStorageItem2 *iface, IStorageItem *other, boolean *value )
{
    struct storage_folder *impl = sfolder_item2_impl_from( iface );
    WCHAR *path;
    HRESULT hr;

    if (!(path = sfolder_dup_path( impl ))) return E_OUTOFMEMORY;
    hr = common_item_is_equal( path, other, value );
    free( path );
    return hr;
}
static const struct IStorageItem2Vtbl sfolder_item2_vtbl =
{
    sfolder_item2_QueryInterface, sfolder_item2_AddRef, sfolder_item2_Release, sfolder_item2_GetIids, sfolder_item2_GetRuntimeClassName, sfolder_item2_GetTrustLevel,
    sfolder_item2_GetParentAsync, sfolder_item2_IsEqual,
};

DEFINE_IINSPECTABLE( sfolder_props, IStorageItemProperties, struct storage_folder, IStorageFolder_iface )
static HRESULT WINAPI sfolder_props_GetThumb1( IStorageItemProperties *i, ThumbnailMode m, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfolder_props_GetThumb2( IStorageItemProperties *i, ThumbnailMode m, UINT32 s, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfolder_props_GetThumb3( IStorageItemProperties *i, ThumbnailMode m, UINT32 s, ThumbnailOptions o, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfolder_props_get_DisplayName( IStorageItemProperties *iface, HSTRING *value )
{
    return sfolder_item_get_Name( &sfolder_props_impl_from( iface )->IStorageItem_iface, value );
}
static HRESULT WINAPI sfolder_props_get_DisplayType( IStorageItemProperties *iface, HSTRING *value )
{
    return common_item_display_type( NULL, TRUE, value );
}
static HRESULT WINAPI sfolder_props_get_FolderRelativeId( IStorageItemProperties *iface, HSTRING *value )
{
    return sfolder_item_get_Name( &sfolder_props_impl_from( iface )->IStorageItem_iface, value );
}
static HRESULT WINAPI sfolder_props_get_Properties( IStorageItemProperties *iface, IStorageItemContentProperties **value )
{
    return content_properties_create( value );
}
static const struct IStorageItemPropertiesVtbl sfolder_props_vtbl =
{
    sfolder_props_QueryInterface, sfolder_props_AddRef, sfolder_props_Release, sfolder_props_GetIids, sfolder_props_GetRuntimeClassName, sfolder_props_GetTrustLevel,
    sfolder_props_GetThumb1, sfolder_props_GetThumb2, sfolder_props_GetThumb3,
    sfolder_props_get_DisplayName, sfolder_props_get_DisplayType, sfolder_props_get_FolderRelativeId, sfolder_props_get_Properties,
};

DEFINE_IINSPECTABLE( sfolder_props2, IStorageItemProperties2, struct storage_folder, IStorageFolder_iface )
static HRESULT WINAPI sfolder_props2_GetScaled1( IStorageItemProperties2 *i, ThumbnailMode m, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfolder_props2_GetScaled2( IStorageItemProperties2 *i, ThumbnailMode m, UINT32 s, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static HRESULT WINAPI sfolder_props2_GetScaled3( IStorageItemProperties2 *i, ThumbnailMode m, UINT32 s, ThumbnailOptions o, IAsyncOperation_StorageItemThumbnail **op )
{
    return storage_async_op_iface_create( &IID_IAsyncOperation_StorageItemThumbnail, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.FileProperties.StorageItemThumbnail>", E_NOTIMPL, NULL, (void **)op );
}
static const struct IStorageItemProperties2Vtbl sfolder_props2_vtbl =
{
    sfolder_props2_QueryInterface, sfolder_props2_AddRef, sfolder_props2_Release, sfolder_props2_GetIids, sfolder_props2_GetRuntimeClassName, sfolder_props2_GetTrustLevel,
    sfolder_props2_GetScaled1, sfolder_props2_GetScaled2, sfolder_props2_GetScaled3,
};

HRESULT storage_folder_create( const WCHAR *path, enum storage_virtual_folder_kind virtual_kind,
        const WCHAR *virtual_name, IStorageFolder **out )
{
    struct storage_folder *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStorageFolder_iface.lpVtbl = &sfolder_vtbl;
    impl->IStorageFolder2_iface.lpVtbl = &sfolder2_vtbl;
    impl->IStorageItem_iface.lpVtbl = &sfolder_item_vtbl;
    impl->IStorageItem2_iface.lpVtbl = &sfolder_item2_vtbl;
    impl->IStorageItemProperties_iface.lpVtbl = &sfolder_props_vtbl;
    impl->IStorageItemProperties2_iface.lpVtbl = &sfolder_props2_vtbl;
    impl->ref = 1;
    impl->virtual_kind = virtual_kind;
    impl->path = storage_strdup( path ? path : L"" );
    impl->virtual_name = virtual_name ? storage_strdup( virtual_name ) : NULL;
    if (!impl->path || (virtual_name && !impl->virtual_name))
    {
        free( impl->path );
        free( impl->virtual_name );
        free( impl );
        return E_OUTOFMEMORY;
    }
    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": storage_folder.cs" );

    *out = &impl->IStorageFolder_iface;
    return S_OK;
}

/* ---- StorageFolder Statics ---- */

struct sfolder_statics
{
    IActivationFactory IActivationFactory_iface;
    IStorageFolderStatics IStorageFolderStatics_iface;
    IStorageFolderStatics2 IStorageFolderStatics2_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct sfolder_statics *sfolder_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sfolder_statics, IActivationFactory_iface );
}

static HRESULT WINAPI sfolder_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sfolder_statics *impl = sfolder_statics_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFolderStatics ))
        *out = &impl->IStorageFolderStatics_iface;
    else if (IsEqualGUID( iid, &IID_IStorageFolderStatics2 ))
        *out = &impl->IStorageFolderStatics2_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI sfolder_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &sfolder_statics_from_factory( iface )->ref ); }
static ULONG WINAPI sfolder_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &sfolder_statics_from_factory( iface )->ref ); }
static HRESULT WINAPI sfolder_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IStorageFolderStatics, IID_IStorageFolderStatics2 };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sfolder_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI sfolder_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sfolder_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl sfolder_factory_vtbl =
{
    sfolder_factory_QueryInterface, sfolder_factory_AddRef, sfolder_factory_Release,
    sfolder_factory_GetIids, sfolder_factory_GetRuntimeClassName, sfolder_factory_GetTrustLevel, sfolder_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( sfolder_st1, IStorageFolderStatics, struct sfolder_statics, IActivationFactory_iface )

static HRESULT WINAPI sfolder_st1_GetFolderFromPathAsync( IStorageFolderStatics *iface, HSTRING path,
        IAsyncOperation_StorageFolder **operation )
{
    WCHAR *canon = NULL;
    DWORD attrs;
    IStorageFolder *folder = NULL;
    HRESULT hr;

    TRACE( "iface %p, path %s, op %p.\n", iface, debugstr_hstring( path ), operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (FAILED(hr = storage_validate_absolute_path( path, &canon )))
        return hr;

    attrs = GetFileAttributesW( canon );
    if (attrs == INVALID_FILE_ATTRIBUTES)
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY))
        hr = HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    else
        hr = storage_folder_create( canon, STORAGE_VIRTUAL_NONE, NULL, &folder );
    free( canon );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)operation );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}

static const struct IStorageFolderStaticsVtbl sfolder_st1_vtbl =
{
    sfolder_st1_QueryInterface, sfolder_st1_AddRef, sfolder_st1_Release, sfolder_st1_GetIids, sfolder_st1_GetRuntimeClassName, sfolder_st1_GetTrustLevel,
    sfolder_st1_GetFolderFromPathAsync,
};

DEFINE_IINSPECTABLE( sfolder_st2, IStorageFolderStatics2, struct sfolder_statics, IActivationFactory_iface )
static HRESULT WINAPI sfolder_st2_GetFolderFromPathForUserAsync( IStorageFolderStatics2 *iface, IUser *user,
        HSTRING path, IAsyncOperation_StorageFolder **op )
{
    return sfolder_st1_GetFolderFromPathAsync( &sfolder_st2_impl_from( iface )->IStorageFolderStatics_iface, path, op );
}
static const struct IStorageFolderStatics2Vtbl sfolder_st2_vtbl =
{
    sfolder_st2_QueryInterface, sfolder_st2_AddRef, sfolder_st2_Release, sfolder_st2_GetIids, sfolder_st2_GetRuntimeClassName, sfolder_st2_GetTrustLevel,
    sfolder_st2_GetFolderFromPathForUserAsync,
};

static struct sfolder_statics sfolder_statics_inst =
{
    { &sfolder_factory_vtbl }, { &sfolder_st1_vtbl }, { &sfolder_st2_vtbl }, NULL, 1,
};
IActivationFactory *storage_folder_factory = &sfolder_statics_inst.IActivationFactory_iface;
