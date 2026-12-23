/*
 * WinRT Windows.Security.Credentials.WebAccount & WebAccountProvider (vaultcli.dll)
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
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roerrorapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"

#include "vaultcli_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vaultcli);

static LONG vault_async_id = 0;

static HRESULT alloc_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids )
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

static HRESULT dup_hstring_or_empty( HSTRING src, HSTRING *dst )
{
    if (!src) return WindowsCreateString( L"", 0, dst );
    return WindowsDuplicateString( src, dst );
}

/* =====================================================================
 * Empty IMapView<HSTRING, HSTRING> + IIterable/IIterator for WebAccount.Properties
 * ===================================================================== */
struct empty_kvp_iterator
{
    IIterator_IKeyValuePair_HSTRING_HSTRING IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_kvp_iterator *iter_from_iface( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct empty_kvp_iterator, IIterator_iface );
}

static HRESULT WINAPI empty_iter_QueryInterface( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct empty_kvp_iterator *impl = iter_from_iface( iface );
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

static ULONG WINAPI empty_iter_AddRef( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &iter_from_iface( iface )->ref );
}

static ULONG WINAPI empty_iter_Release( IIterator_IKeyValuePair_HSTRING_HSTRING *iface )
{
    struct empty_kvp_iterator *impl = iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI empty_iter_GetIids( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_HSTRING };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI empty_iter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IIterator`1", 42, name );
}

static HRESULT WINAPI empty_iter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI empty_iter_get_Current( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **current )
{
    if (!current) return E_POINTER;
    *current = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI empty_iter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *has_current )
{
    if (!has_current) return E_POINTER;
    *has_current = FALSE;
    return S_OK;
}

static HRESULT WINAPI empty_iter_MoveNext( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *has_current )
{
    if (!has_current) return E_POINTER;
    *has_current = FALSE;
    return S_OK;
}

static HRESULT WINAPI empty_iter_GetMany( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 capacity,
                                          IKeyValuePair_HSTRING_HSTRING **items, UINT32 *actual )
{
    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl empty_iter_vtbl =
{
    empty_iter_QueryInterface,
    empty_iter_AddRef,
    empty_iter_Release,
    empty_iter_GetIids,
    empty_iter_GetRuntimeClassName,
    empty_iter_GetTrustLevel,
    empty_iter_get_Current,
    empty_iter_get_HasCurrent,
    empty_iter_MoveNext,
    empty_iter_GetMany,
};

struct empty_map_view
{
    IMapView_HSTRING_HSTRING IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_map_view *mapview_from_iface( IMapView_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct empty_map_view, IMapView_iface );
}

static inline struct empty_map_view *mapview_from_iterable( IIterable_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct empty_map_view, IIterable_iface );
}

static HRESULT WINAPI empty_mapview_QueryInterface( IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct empty_map_view *impl = mapview_from_iface( iface );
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

static ULONG WINAPI empty_mapview_AddRef( IMapView_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &mapview_from_iface( iface )->ref );
}

static ULONG WINAPI empty_mapview_Release( IMapView_HSTRING_HSTRING *iface )
{
    struct empty_map_view *impl = mapview_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI empty_mapview_GetIids( IMapView_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMapView_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI empty_mapview_GetRuntimeClassName( IMapView_HSTRING_HSTRING *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.Collections.IMapView`2", 41, name );
}

static HRESULT WINAPI empty_mapview_GetTrustLevel( IMapView_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI empty_mapview_Lookup( IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI empty_mapview_get_Size( IMapView_HSTRING_HSTRING *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = 0;
    return S_OK;
}

static HRESULT WINAPI empty_mapview_HasKey( IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    if (!found) return E_POINTER;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI empty_mapview_Split( IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first,
                                           IMapView_HSTRING_HSTRING **second )
{
    if (!first || !second) return E_POINTER;
    *first = NULL;
    *second = NULL;
    return S_OK;
}

static const IMapView_HSTRING_HSTRINGVtbl empty_mapview_vtbl =
{
    empty_mapview_QueryInterface,
    empty_mapview_AddRef,
    empty_mapview_Release,
    empty_mapview_GetIids,
    empty_mapview_GetRuntimeClassName,
    empty_mapview_GetTrustLevel,
    empty_mapview_Lookup,
    empty_mapview_get_Size,
    empty_mapview_HasKey,
    empty_mapview_Split,
};

static HRESULT WINAPI empty_iterable_QueryInterface( IIterable_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    return empty_mapview_QueryInterface( &mapview_from_iterable( iface )->IMapView_iface, iid, out );
}

static ULONG WINAPI empty_iterable_AddRef( IIterable_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return empty_mapview_AddRef( &mapview_from_iterable( iface )->IMapView_iface );
}

static ULONG WINAPI empty_iterable_Release( IIterable_IKeyValuePair_HSTRING_HSTRING *iface )
{
    return empty_mapview_Release( &mapview_from_iterable( iface )->IMapView_iface );
}

static HRESULT WINAPI empty_iterable_GetIids( IIterable_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    return empty_mapview_GetIids( &mapview_from_iterable( iface )->IMapView_iface, count, iids );
}

static HRESULT WINAPI empty_iterable_GetRuntimeClassName( IIterable_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *name )
{
    return empty_mapview_GetRuntimeClassName( &mapview_from_iterable( iface )->IMapView_iface, name );
}

static HRESULT WINAPI empty_iterable_GetTrustLevel( IIterable_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *level )
{
    return empty_mapview_GetTrustLevel( &mapview_from_iterable( iface )->IMapView_iface, level );
}

static HRESULT WINAPI empty_iterable_First( IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                            IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct empty_kvp_iterator *it;
    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &empty_iter_vtbl;
    it->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&it->IIterator_iface, &it->ftm );
    *first = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl empty_iterable_vtbl =
{
    empty_iterable_QueryInterface,
    empty_iterable_AddRef,
    empty_iterable_Release,
    empty_iterable_GetIids,
    empty_iterable_GetRuntimeClassName,
    empty_iterable_GetTrustLevel,
    empty_iterable_First,
};

static HRESULT create_empty_mapview( IMapView_HSTRING_HSTRING **out )
{
    struct empty_map_view *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMapView_iface.lpVtbl = &empty_mapview_vtbl;
    impl->IIterable_iface.lpVtbl = &empty_iterable_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IMapView_iface, &impl->ftm );
    *out = &impl->IMapView_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncAction helper
 * ===================================================================== */
struct completed_async_action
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

static inline struct completed_async_action *action_from_iface( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_action, IAsyncAction_iface );
}

static inline struct completed_async_action *action_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_action, IAsyncInfo_iface );
}

static HRESULT WINAPI action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct completed_async_action *impl = action_from_iface( iface );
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

static ULONG WINAPI action_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &action_from_iface( iface )->ref );
}

static ULONG WINAPI action_Release( IAsyncAction *iface )
{
    struct completed_async_action *impl = action_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI action_GetIids( IAsyncAction *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.IAsyncAction", 31, name );
}

static HRESULT WINAPI action_GetTrustLevel( IAsyncAction *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI action_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct completed_async_action *impl = action_from_iface( iface );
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

static HRESULT WINAPI action_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct completed_async_action *impl = action_from_iface( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI action_GetResults( IAsyncAction *iface )
{
    struct completed_async_action *impl = action_from_iface( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = impl->closed ? RO_E_CLOSED : impl->error_code;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncActionVtbl action_vtbl =
{
    action_QueryInterface,
    action_AddRef,
    action_Release,
    action_GetIids,
    action_GetRuntimeClassName,
    action_GetTrustLevel,
    action_put_Completed,
    action_get_Completed,
    action_GetResults,
};

static HRESULT WINAPI action_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **out ) { return action_QueryInterface( &action_from_info( i )->IAsyncAction_iface, iid, out ); }
static ULONG WINAPI action_info_AddRef( IAsyncInfo *i ) { return action_AddRef( &action_from_info( i )->IAsyncAction_iface ); }
static ULONG WINAPI action_info_Release( IAsyncInfo *i ) { return action_Release( &action_from_info( i )->IAsyncAction_iface ); }
static HRESULT WINAPI action_info_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return action_GetIids( &action_from_info( i )->IAsyncAction_iface, c, id ); }
static HRESULT WINAPI action_info_GetRuntimeClassName( IAsyncInfo *i, HSTRING *n ) { return action_GetRuntimeClassName( &action_from_info( i )->IAsyncAction_iface, n ); }
static HRESULT WINAPI action_info_GetTrustLevel( IAsyncInfo *i, TrustLevel *l ) { return action_GetTrustLevel( &action_from_info( i )->IAsyncAction_iface, l ); }
static HRESULT WINAPI action_info_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = action_from_info( i )->id; return S_OK; }
static HRESULT WINAPI action_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = action_from_info( i )->status; return S_OK; }
static HRESULT WINAPI action_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = action_from_info( i )->error_code; return S_OK; }
static HRESULT WINAPI action_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI action_info_Close( IAsyncInfo *i )
{
    struct completed_async_action *impl = action_from_info( i );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl action_info_vtbl =
{
    action_info_QueryInterface,
    action_info_AddRef,
    action_info_Release,
    action_info_GetIids,
    action_info_GetRuntimeClassName,
    action_info_GetTrustLevel,
    action_info_get_Id,
    action_info_get_Status,
    action_info_get_ErrorCode,
    action_info_Cancel,
    action_info_Close,
};

static HRESULT create_completed_async_action( HRESULT hr_res, IAsyncAction **out )
{
    struct completed_async_action *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &action_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &action_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &vault_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncAction_iface, &impl->ftm );
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<IRandomAccessStream*> helper
 * ===================================================================== */
struct completed_async_stream
{
    IAsyncOperation_IRandomAccessStream IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IRandomAccessStream *result;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_IRandomAccessStream *handler;
};

static inline struct completed_async_stream *stream_op_from_iface( IAsyncOperation_IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_stream, IAsyncOperation_iface );
}

static inline struct completed_async_stream *stream_op_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_stream, IAsyncInfo_iface );
}

static HRESULT WINAPI stream_op_QueryInterface( IAsyncOperation_IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct completed_async_stream *impl = stream_op_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_IRandomAccessStream ))
    {
        *out = &impl->IAsyncOperation_iface;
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

static ULONG WINAPI stream_op_AddRef( IAsyncOperation_IRandomAccessStream *iface )
{
    return InterlockedIncrement( &stream_op_from_iface( iface )->ref );
}

static ULONG WINAPI stream_op_Release( IAsyncOperation_IRandomAccessStream *iface )
{
    struct completed_async_stream *impl = stream_op_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->handler) IAsyncOperationCompletedHandler_IRandomAccessStream_Release( impl->handler );
        if (impl->result) IRandomAccessStream_Release( impl->result );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI stream_op_GetIids( IAsyncOperation_IRandomAccessStream *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IAsyncOperation_IRandomAccessStream, IID_IAsyncInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI stream_op_GetRuntimeClassName( IAsyncOperation_IRandomAccessStream *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.IAsyncOperation`1", 36, name );
}

static HRESULT WINAPI stream_op_GetTrustLevel( IAsyncOperation_IRandomAccessStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI stream_op_put_Completed( IAsyncOperation_IRandomAccessStream *iface,
                                               IAsyncOperationCompletedHandler_IRandomAccessStream *handler )
{
    struct completed_async_stream *impl = stream_op_from_iface( iface );
    AsyncStatus st;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( handler );
    st = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncOperation_IRandomAccessStream_AddRef( iface );
        IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( handler );
        IAsyncOperationCompletedHandler_IRandomAccessStream_Invoke( handler, iface, st );
        IAsyncOperationCompletedHandler_IRandomAccessStream_Release( handler );
        IAsyncOperation_IRandomAccessStream_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI stream_op_get_Completed( IAsyncOperation_IRandomAccessStream *iface,
                                               IAsyncOperationCompletedHandler_IRandomAccessStream **handler )
{
    struct completed_async_stream *impl = stream_op_from_iface( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI stream_op_GetResults( IAsyncOperation_IRandomAccessStream *iface, IRandomAccessStream **results )
{
    struct completed_async_stream *impl = stream_op_from_iface( iface );
    HRESULT hr;
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *results = impl->result;
        IRandomAccessStream_AddRef( *results );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncOperation_IRandomAccessStreamVtbl stream_op_vtbl =
{
    stream_op_QueryInterface,
    stream_op_AddRef,
    stream_op_Release,
    stream_op_GetIids,
    stream_op_GetRuntimeClassName,
    stream_op_GetTrustLevel,
    stream_op_put_Completed,
    stream_op_get_Completed,
    stream_op_GetResults,
};

static HRESULT WINAPI stream_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **out ) { return stream_op_QueryInterface( &stream_op_from_info( i )->IAsyncOperation_iface, iid, out ); }
static ULONG WINAPI stream_info_AddRef( IAsyncInfo *i ) { return stream_op_AddRef( &stream_op_from_info( i )->IAsyncOperation_iface ); }
static ULONG WINAPI stream_info_Release( IAsyncInfo *i ) { return stream_op_Release( &stream_op_from_info( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI stream_info_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return stream_op_GetIids( &stream_op_from_info( i )->IAsyncOperation_iface, c, id ); }
static HRESULT WINAPI stream_info_GetRuntimeClassName( IAsyncInfo *i, HSTRING *n ) { return stream_op_GetRuntimeClassName( &stream_op_from_info( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI stream_info_GetTrustLevel( IAsyncInfo *i, TrustLevel *l ) { return stream_op_GetTrustLevel( &stream_op_from_info( i )->IAsyncOperation_iface, l ); }
static HRESULT WINAPI stream_info_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = stream_op_from_info( i )->id; return S_OK; }
static HRESULT WINAPI stream_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = stream_op_from_info( i )->status; return S_OK; }
static HRESULT WINAPI stream_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = stream_op_from_info( i )->error_code; return S_OK; }
static HRESULT WINAPI stream_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI stream_info_Close( IAsyncInfo *i )
{
    struct completed_async_stream *impl = stream_op_from_info( i );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    if (impl->result) { IRandomAccessStream_Release( impl->result ); impl->result = NULL; }
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl stream_info_vtbl =
{
    stream_info_QueryInterface,
    stream_info_AddRef,
    stream_info_Release,
    stream_info_GetIids,
    stream_info_GetRuntimeClassName,
    stream_info_GetTrustLevel,
    stream_info_get_Id,
    stream_info_get_Status,
    stream_info_get_ErrorCode,
    stream_info_Cancel,
    stream_info_Close,
};

static HRESULT create_completed_async_stream( HRESULT hr_res, IRandomAccessStream *result, IAsyncOperation_IRandomAccessStream **out )
{
    struct completed_async_stream *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &stream_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &stream_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &vault_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (impl->result) IRandomAccessStream_AddRef( impl->result );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.Security.Credentials.WebAccountProvider
 * ===================================================================== */
struct web_account_provider
{
    IWebAccountProvider IWebAccountProvider_iface;
    IWebAccountProvider2 IWebAccountProvider2_iface;
    IWebAccountProvider3 IWebAccountProvider3_iface;
    IWebAccountProvider4 IWebAccountProvider4_iface;
    IUnknown *ftm;
    LONG ref;

    HSTRING id;
    HSTRING display_name;
    IUriRuntimeClass *icon_uri;
    HSTRING display_purpose;
    HSTRING authority;
    IUser *user;
    boolean is_system_provider;
};

static inline struct web_account_provider *provider_from_IWebAccountProvider( IWebAccountProvider *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_provider, IWebAccountProvider_iface );
}

static inline struct web_account_provider *provider_from_IWebAccountProvider2( IWebAccountProvider2 *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_provider, IWebAccountProvider2_iface );
}

static inline struct web_account_provider *provider_from_IWebAccountProvider3( IWebAccountProvider3 *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_provider, IWebAccountProvider3_iface );
}

static inline struct web_account_provider *provider_from_IWebAccountProvider4( IWebAccountProvider4 *iface )
{
    return CONTAINING_RECORD( iface, struct web_account_provider, IWebAccountProvider4_iface );
}

static HRESULT WINAPI provider_QueryInterface( IWebAccountProvider *iface, REFIID iid, void **out )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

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

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI provider_AddRef( IWebAccountProvider *iface )
{
    return InterlockedIncrement( &provider_from_IWebAccountProvider( iface )->ref );
}

static ULONG WINAPI provider_Release( IWebAccountProvider *iface )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->id );
        WindowsDeleteString( impl->display_name );
        if (impl->icon_uri) IUriRuntimeClass_Release( impl->icon_uri );
        WindowsDeleteString( impl->display_purpose );
        WindowsDeleteString( impl->authority );
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI provider_GetIids( IWebAccountProvider *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IWebAccountProvider,
        IID_IWebAccountProvider2,
        IID_IWebAccountProvider3,
        IID_IWebAccountProvider4,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI provider_GetRuntimeClassName( IWebAccountProvider *iface, HSTRING *name )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Credentials_WebAccountProvider;
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), name );
}

static HRESULT WINAPI provider_GetTrustLevel( IWebAccountProvider *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI provider_get_Id( IWebAccountProvider *iface, HSTRING *value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->id, value );
}

static HRESULT WINAPI provider_get_DisplayName( IWebAccountProvider *iface, HSTRING *value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->display_name, value );
}

static HRESULT WINAPI provider_get_IconUri( IWebAccountProvider *iface, IUriRuntimeClass **value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider( iface );
    if (!value) return E_POINTER;
    *value = impl->icon_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    return S_OK;
}

static const IWebAccountProviderVtbl provider_vtbl =
{
    provider_QueryInterface,
    provider_AddRef,
    provider_Release,
    provider_GetIids,
    provider_GetRuntimeClassName,
    provider_GetTrustLevel,
    provider_get_Id,
    provider_get_DisplayName,
    provider_get_IconUri,
};

static HRESULT WINAPI provider2_QueryInterface( IWebAccountProvider2 *i, REFIID iid, void **out ) { return provider_QueryInterface( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface, iid, out ); }
static ULONG WINAPI provider2_AddRef( IWebAccountProvider2 *i ) { return provider_AddRef( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI provider2_Release( IWebAccountProvider2 *i ) { return provider_Release( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI provider2_GetIids( IWebAccountProvider2 *i, ULONG *c, IID **id ) { return provider_GetIids( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI provider2_GetRuntimeClassName( IWebAccountProvider2 *i, HSTRING *n ) { return provider_GetRuntimeClassName( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI provider2_GetTrustLevel( IWebAccountProvider2 *i, TrustLevel *l ) { return provider_GetTrustLevel( &provider_from_IWebAccountProvider2( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI provider2_get_DisplayPurpose( IWebAccountProvider2 *iface, HSTRING *value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider2( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->display_purpose, value );
}

static HRESULT WINAPI provider2_get_Authority( IWebAccountProvider2 *iface, HSTRING *value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider2( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->authority, value );
}

static const IWebAccountProvider2Vtbl provider2_vtbl =
{
    provider2_QueryInterface,
    provider2_AddRef,
    provider2_Release,
    provider2_GetIids,
    provider2_GetRuntimeClassName,
    provider2_GetTrustLevel,
    provider2_get_DisplayPurpose,
    provider2_get_Authority,
};

static HRESULT WINAPI provider3_QueryInterface( IWebAccountProvider3 *i, REFIID iid, void **out ) { return provider_QueryInterface( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface, iid, out ); }
static ULONG WINAPI provider3_AddRef( IWebAccountProvider3 *i ) { return provider_AddRef( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI provider3_Release( IWebAccountProvider3 *i ) { return provider_Release( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI provider3_GetIids( IWebAccountProvider3 *i, ULONG *c, IID **id ) { return provider_GetIids( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI provider3_GetRuntimeClassName( IWebAccountProvider3 *i, HSTRING *n ) { return provider_GetRuntimeClassName( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI provider3_GetTrustLevel( IWebAccountProvider3 *i, TrustLevel *l ) { return provider_GetTrustLevel( &provider_from_IWebAccountProvider3( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI provider3_get_User( IWebAccountProvider3 *iface, IUser **user )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider3( iface );
    if (!user) return E_POINTER;
    *user = impl->user;
    if (*user) IUser_AddRef( *user );
    return S_OK;
}

static const IWebAccountProvider3Vtbl provider3_vtbl =
{
    provider3_QueryInterface,
    provider3_AddRef,
    provider3_Release,
    provider3_GetIids,
    provider3_GetRuntimeClassName,
    provider3_GetTrustLevel,
    provider3_get_User,
};

static HRESULT WINAPI provider4_QueryInterface( IWebAccountProvider4 *i, REFIID iid, void **out ) { return provider_QueryInterface( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface, iid, out ); }
static ULONG WINAPI provider4_AddRef( IWebAccountProvider4 *i ) { return provider_AddRef( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface ); }
static ULONG WINAPI provider4_Release( IWebAccountProvider4 *i ) { return provider_Release( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface ); }
static HRESULT WINAPI provider4_GetIids( IWebAccountProvider4 *i, ULONG *c, IID **id ) { return provider_GetIids( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface, c, id ); }
static HRESULT WINAPI provider4_GetRuntimeClassName( IWebAccountProvider4 *i, HSTRING *n ) { return provider_GetRuntimeClassName( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface, n ); }
static HRESULT WINAPI provider4_GetTrustLevel( IWebAccountProvider4 *i, TrustLevel *l ) { return provider_GetTrustLevel( &provider_from_IWebAccountProvider4( i )->IWebAccountProvider_iface, l ); }

static HRESULT WINAPI provider4_get_IsSystemProvider( IWebAccountProvider4 *iface, boolean *value )
{
    struct web_account_provider *impl = provider_from_IWebAccountProvider4( iface );
    if (!value) return E_POINTER;
    *value = impl->is_system_provider;
    return S_OK;
}

static const IWebAccountProvider4Vtbl provider4_vtbl =
{
    provider4_QueryInterface,
    provider4_AddRef,
    provider4_Release,
    provider4_GetIids,
    provider4_GetRuntimeClassName,
    provider4_GetTrustLevel,
    provider4_get_IsSystemProvider,
};

/* WebAccountProvider Activation Factory */
struct provider_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAccountProviderFactory IWebAccountProviderFactory_iface;
    LONG ref;
};

static inline struct provider_factory *pf_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct provider_factory, IActivationFactory_iface );
}

static inline struct provider_factory *pf_from_IWebAccountProviderFactory( IWebAccountProviderFactory *iface )
{
    return CONTAINING_RECORD( iface, struct provider_factory, IWebAccountProviderFactory_iface );
}

static HRESULT WINAPI pf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct provider_factory *impl = pf_from_IActivationFactory( iface );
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
    if (IsEqualGUID( iid, &IID_IWebAccountProviderFactory ))
    {
        *out = &impl->IWebAccountProviderFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &pf_from_IActivationFactory( iface )->ref ); }
static ULONG WINAPI pf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &pf_from_IActivationFactory( iface )->ref ); }

static HRESULT WINAPI pf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IWebAccountProviderFactory };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI pf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI pf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl pf_vtbl =
{
    pf_QueryInterface,
    pf_AddRef,
    pf_Release,
    pf_GetIids,
    pf_GetRuntimeClassName,
    pf_GetTrustLevel,
    pf_ActivateInstance,
};

static HRESULT WINAPI pff_QueryInterface( IWebAccountProviderFactory *i, REFIID iid, void **out ) { return pf_QueryInterface( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI pff_AddRef( IWebAccountProviderFactory *i ) { return pf_AddRef( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface ); }
static ULONG WINAPI pff_Release( IWebAccountProviderFactory *i ) { return pf_Release( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface ); }
static HRESULT WINAPI pff_GetIids( IWebAccountProviderFactory *i, ULONG *c, IID **id ) { return pf_GetIids( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI pff_GetRuntimeClassName( IWebAccountProviderFactory *i, HSTRING *n ) { return pf_GetRuntimeClassName( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI pff_GetTrustLevel( IWebAccountProviderFactory *i, TrustLevel *l ) { return pf_GetTrustLevel( &pf_from_IWebAccountProviderFactory( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI pff_CreateWebAccountProvider( IWebAccountProviderFactory *iface, HSTRING id, HSTRING display_name,
                                                    IUriRuntimeClass *icon_uri, IWebAccountProvider **instance )
{
    struct web_account_provider *impl;
    HRESULT hr;

    TRACE( "iface %p, id %s, display_name %s, icon_uri %p, instance %p.\n",
           iface, debugstr_hstring( id ), debugstr_hstring( display_name ), icon_uri, instance );

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (WindowsIsStringEmpty( id ) || WindowsIsStringEmpty( display_name )) return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccountProvider_iface.lpVtbl = &provider_vtbl;
    impl->IWebAccountProvider2_iface.lpVtbl = &provider2_vtbl;
    impl->IWebAccountProvider3_iface.lpVtbl = &provider3_vtbl;
    impl->IWebAccountProvider4_iface.lpVtbl = &provider4_vtbl;
    impl->ref = 1;

    if (FAILED(hr = WindowsDuplicateString( id, &impl->id )) ||
        FAILED(hr = WindowsDuplicateString( display_name, &impl->display_name )))
    {
        IWebAccountProvider_Release( &impl->IWebAccountProvider_iface );
        return hr;
    }
    if (icon_uri)
    {
        impl->icon_uri = icon_uri;
        IUriRuntimeClass_AddRef( icon_uri );
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebAccountProvider_iface, &impl->ftm );

    *instance = &impl->IWebAccountProvider_iface;
    return S_OK;
}

static const IWebAccountProviderFactoryVtbl pff_vtbl =
{
    pff_QueryInterface,
    pff_AddRef,
    pff_Release,
    pff_GetIids,
    pff_GetRuntimeClassName,
    pff_GetTrustLevel,
    pff_CreateWebAccountProvider,
};

static struct provider_factory web_account_provider_factory =
{
    { &pf_vtbl },
    { &pff_vtbl },
    1,
};

/* =====================================================================
 * Windows.Security.Credentials.WebAccount
 * ===================================================================== */
struct web_account
{
    IWebAccount IWebAccount_iface;
    IWebAccount2 IWebAccount2_iface;
    IUnknown *ftm;
    LONG ref;

    IWebAccountProvider *provider;
    HSTRING user_name;
    HSTRING id;
    WebAccountState state;
};

static inline struct web_account *account_from_IWebAccount( IWebAccount *iface )
{
    return CONTAINING_RECORD( iface, struct web_account, IWebAccount_iface );
}

static inline struct web_account *account_from_IWebAccount2( IWebAccount2 *iface )
{
    return CONTAINING_RECORD( iface, struct web_account, IWebAccount2_iface );
}

static HRESULT WINAPI account_QueryInterface( IWebAccount *iface, REFIID iid, void **out )
{
    struct web_account *impl = account_from_IWebAccount( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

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

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI account_AddRef( IWebAccount *iface )
{
    return InterlockedIncrement( &account_from_IWebAccount( iface )->ref );
}

static ULONG WINAPI account_Release( IWebAccount *iface )
{
    struct web_account *impl = account_from_IWebAccount( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->provider) IWebAccountProvider_Release( impl->provider );
        WindowsDeleteString( impl->user_name );
        WindowsDeleteString( impl->id );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI account_GetIids( IWebAccount *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IWebAccount, IID_IWebAccount2 };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI account_GetRuntimeClassName( IWebAccount *iface, HSTRING *name )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Credentials_WebAccount;
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), name );
}

static HRESULT WINAPI account_GetTrustLevel( IWebAccount *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI account_get_WebAccountProvider( IWebAccount *iface, IWebAccountProvider **value )
{
    struct web_account *impl = account_from_IWebAccount( iface );
    if (!value) return E_POINTER;
    *value = impl->provider;
    if (*value) IWebAccountProvider_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI account_get_UserName( IWebAccount *iface, HSTRING *value )
{
    struct web_account *impl = account_from_IWebAccount( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->user_name, value );
}

static HRESULT WINAPI account_get_State( IWebAccount *iface, WebAccountState *value )
{
    struct web_account *impl = account_from_IWebAccount( iface );
    if (!value) return E_POINTER;
    *value = impl->state;
    return S_OK;
}

static const IWebAccountVtbl account_vtbl =
{
    account_QueryInterface,
    account_AddRef,
    account_Release,
    account_GetIids,
    account_GetRuntimeClassName,
    account_GetTrustLevel,
    account_get_WebAccountProvider,
    account_get_UserName,
    account_get_State,
};

static HRESULT WINAPI account2_QueryInterface( IWebAccount2 *i, REFIID iid, void **out ) { return account_QueryInterface( &account_from_IWebAccount2( i )->IWebAccount_iface, iid, out ); }
static ULONG WINAPI account2_AddRef( IWebAccount2 *i ) { return account_AddRef( &account_from_IWebAccount2( i )->IWebAccount_iface ); }
static ULONG WINAPI account2_Release( IWebAccount2 *i ) { return account_Release( &account_from_IWebAccount2( i )->IWebAccount_iface ); }
static HRESULT WINAPI account2_GetIids( IWebAccount2 *i, ULONG *c, IID **id ) { return account_GetIids( &account_from_IWebAccount2( i )->IWebAccount_iface, c, id ); }
static HRESULT WINAPI account2_GetRuntimeClassName( IWebAccount2 *i, HSTRING *n ) { return account_GetRuntimeClassName( &account_from_IWebAccount2( i )->IWebAccount_iface, n ); }
static HRESULT WINAPI account2_GetTrustLevel( IWebAccount2 *i, TrustLevel *l ) { return account_GetTrustLevel( &account_from_IWebAccount2( i )->IWebAccount_iface, l ); }

static HRESULT WINAPI account2_get_Id( IWebAccount2 *iface, HSTRING *value )
{
    struct web_account *impl = account_from_IWebAccount2( iface );
    if (!value) return E_POINTER;
    return dup_hstring_or_empty( impl->id, value );
}

static HRESULT WINAPI account2_get_Properties( IWebAccount2 *iface, IMapView_HSTRING_HSTRING **value )
{
    return create_empty_mapview( value );
}

static HRESULT WINAPI account2_GetPictureAsync( IWebAccount2 *iface, WebAccountPictureSize desired_size,
                                                IAsyncOperation_IRandomAccessStream **async_info )
{
    TRACE( "iface %p, desired_size %d, async_info %p.\n", iface, desired_size, async_info );
    return create_completed_async_stream( HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), NULL, async_info );
}

static HRESULT WINAPI account2_SignOutAsync( IWebAccount2 *iface, IAsyncAction **async_info )
{
    struct web_account *impl = account_from_IWebAccount2( iface );
    TRACE( "iface %p, async_info %p.\n", iface, async_info );
    impl->state = WebAccountState_None;
    return create_completed_async_action( S_OK, async_info );
}

static HRESULT WINAPI account2_SignOutWithClientIdAsync( IWebAccount2 *iface, HSTRING client_id, IAsyncAction **async_info )
{
    struct web_account *impl = account_from_IWebAccount2( iface );
    TRACE( "iface %p, client_id %s, async_info %p.\n", iface, debugstr_hstring( client_id ), async_info );
    impl->state = WebAccountState_None;
    return create_completed_async_action( S_OK, async_info );
}

static const IWebAccount2Vtbl account2_vtbl =
{
    account2_QueryInterface,
    account2_AddRef,
    account2_Release,
    account2_GetIids,
    account2_GetRuntimeClassName,
    account2_GetTrustLevel,
    account2_get_Id,
    account2_get_Properties,
    account2_GetPictureAsync,
    account2_SignOutAsync,
    account2_SignOutWithClientIdAsync,
};

/* WebAccount Activation Factory */
struct account_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAccountFactory IWebAccountFactory_iface;
    LONG ref;
};

static inline struct account_factory *af_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct account_factory, IActivationFactory_iface );
}

static inline struct account_factory *af_from_IWebAccountFactory( IWebAccountFactory *iface )
{
    return CONTAINING_RECORD( iface, struct account_factory, IWebAccountFactory_iface );
}

static HRESULT WINAPI af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct account_factory *impl = af_from_IActivationFactory( iface );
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
    if (IsEqualGUID( iid, &IID_IWebAccountFactory ))
    {
        *out = &impl->IWebAccountFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI af_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &af_from_IActivationFactory( iface )->ref ); }
static ULONG WINAPI af_Release( IActivationFactory *iface ) { return InterlockedDecrement( &af_from_IActivationFactory( iface )->ref ); }

static HRESULT WINAPI af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IWebAccountFactory };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI af_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl af_vtbl =
{
    af_QueryInterface,
    af_AddRef,
    af_Release,
    af_GetIids,
    af_GetRuntimeClassName,
    af_GetTrustLevel,
    af_ActivateInstance,
};

static HRESULT WINAPI aff_QueryInterface( IWebAccountFactory *i, REFIID iid, void **out ) { return af_QueryInterface( &af_from_IWebAccountFactory( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI aff_AddRef( IWebAccountFactory *i ) { return af_AddRef( &af_from_IWebAccountFactory( i )->IActivationFactory_iface ); }
static ULONG WINAPI aff_Release( IWebAccountFactory *i ) { return af_Release( &af_from_IWebAccountFactory( i )->IActivationFactory_iface ); }
static HRESULT WINAPI aff_GetIids( IWebAccountFactory *i, ULONG *c, IID **id ) { return af_GetIids( &af_from_IWebAccountFactory( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI aff_GetRuntimeClassName( IWebAccountFactory *i, HSTRING *n ) { return af_GetRuntimeClassName( &af_from_IWebAccountFactory( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI aff_GetTrustLevel( IWebAccountFactory *i, TrustLevel *l ) { return af_GetTrustLevel( &af_from_IWebAccountFactory( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI aff_CreateWebAccount( IWebAccountFactory *iface, IWebAccountProvider *provider,
                                            HSTRING user_name, WebAccountState state, IWebAccount **instance )
{
    struct web_account *impl;
    HRESULT hr;

    TRACE( "iface %p, provider %p, user_name %s, state %d, instance %p.\n",
           iface, provider, debugstr_hstring( user_name ), state, instance );

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!provider) return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWebAccount_iface.lpVtbl = &account_vtbl;
    impl->IWebAccount2_iface.lpVtbl = &account2_vtbl;
    impl->ref = 1;
    impl->provider = provider;
    IWebAccountProvider_AddRef( provider );
    impl->state = state;

    if (user_name && FAILED(hr = WindowsDuplicateString( user_name, &impl->user_name )))
    {
        IWebAccount_Release( &impl->IWebAccount_iface );
        return hr;
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IWebAccount_iface, &impl->ftm );

    *instance = &impl->IWebAccount_iface;
    return S_OK;
}

static const IWebAccountFactoryVtbl aff_vtbl =
{
    aff_QueryInterface,
    aff_AddRef,
    aff_Release,
    aff_GetIids,
    aff_GetRuntimeClassName,
    aff_GetTrustLevel,
    aff_CreateWebAccount,
};

static struct account_factory web_account_factory =
{
    { &af_vtbl },
    { &aff_vtbl },
    1,
};

HRESULT vaultcli_get_activation_factory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( name, RuntimeClass_Windows_Security_Credentials_WebAccount ))
        return IActivationFactory_QueryInterface( &web_account_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( name, RuntimeClass_Windows_Security_Credentials_WebAccountProvider ))
        return IActivationFactory_QueryInterface( &web_account_provider_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
