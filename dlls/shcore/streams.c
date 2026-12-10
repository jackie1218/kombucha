/*
 * WinRT RandomAccessStream & COM IStream Interop Implementation (shcore.dll)
 *
 * Copyright 2026 Wine Project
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "shcore.h"
#include "winstring.h"

#include "initguid.h"
#include "activation.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#include "robuffer.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(shcore);

/* Private internal interface to unwrap RandomAccessStreamOverStream -> IStream */
DEFINE_GUID( IID_IRandomAccessStreamOverStreamUnwrap, 0x9b5a34e1, 0x714d, 0x4b12, 0x9c, 0x33, 0x62, 0xe8, 0x51, 0x8f, 0x20, 0x71 );

typedef struct IRandomAccessStreamOverStreamUnwrap IRandomAccessStreamOverStreamUnwrap;
typedef struct IRandomAccessStreamOverStreamUnwrapVtbl
{
    HRESULT (WINAPI *QueryInterface)( IRandomAccessStreamOverStreamUnwrap *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IRandomAccessStreamOverStreamUnwrap *iface );
    ULONG (WINAPI *Release)( IRandomAccessStreamOverStreamUnwrap *iface );
    HRESULT (WINAPI *GetUnderlyingStream)( IRandomAccessStreamOverStreamUnwrap *iface, IStream **stream );
} IRandomAccessStreamOverStreamUnwrapVtbl;

struct IRandomAccessStreamOverStreamUnwrap
{
    const IRandomAccessStreamOverStreamUnwrapVtbl *lpVtbl;
};

static LONG shcore_stream_objects = 0;
static LONG next_async_id = 0;

static inline void module_lock( void )
{
    InterlockedIncrement( &shcore_stream_objects );
}

static inline void module_unlock( void )
{
    InterlockedDecrement( &shcore_stream_objects );
}

static HRESULT query_ftm( IUnknown *outer, IUnknown **ftm_slot, REFIID iid, void **out )
{
    IUnknown *ftm = InterlockedCompareExchangePointer( (void * volatile *)ftm_slot, NULL, NULL );

    if (!ftm)
    {
        IUnknown *created = NULL;
        HRESULT hr = CoCreateFreeThreadedMarshaler( outer, &created );
        if (FAILED(hr))
        {
            *out = NULL;
            return hr;
        }
        if ((ftm = InterlockedCompareExchangePointer( (void * volatile *)ftm_slot, created, NULL )))
            IUnknown_Release( created );
        else
            ftm = created;
    }
    return IUnknown_QueryInterface( ftm, iid, out );
}

static HRESULT copy_iids( const IID *src, ULONG count, ULONG *out_count, IID **out_iids )
{
    IID *buf;

    if (!out_count || !out_iids) return E_INVALIDARG;
    *out_count = 0;
    *out_iids = NULL;
    if (!count) return S_OK;
    if (!(buf = CoTaskMemAlloc( count * sizeof(IID) ))) return E_OUTOFMEMORY;
    memcpy( buf, src, count * sizeof(IID) );
    *out_count = count;
    *out_iids = buf;
    return S_OK;
}

static HRESULT make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( str, wcslen( str ), out );
}

static HRESULT get_buffer_bytes( IBuffer *buffer, BYTE **data, UINT32 *capacity, UINT32 *length )
{
    IBufferByteAccess *access;
    UINT32 cap = 0, len = 0;
    BYTE *ptr = NULL;
    HRESULT hr;

    *data = NULL;
    if (capacity) *capacity = 0;
    if (length) *length = 0;
    if (FAILED(hr = IBuffer_get_Capacity( buffer, &cap ))) return hr;
    if (length)
    {
        if (FAILED(hr = IBuffer_get_Length( buffer, &len ))) return hr;
        if (len > cap) return E_INVALIDARG;
    }
    if (FAILED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access ))) return hr;
    hr = IBufferByteAccess_Buffer( access, &ptr );
    IBufferByteAccess_Release( access );
    if (FAILED(hr)) return hr;
    if (length && len && !ptr) return E_POINTER;
    *data = ptr;
    if (capacity) *capacity = cap;
    if (length) *length = len;
    return S_OK;
}

/* =========================================================================
 * Internal lightweight IBuffer implementation (used by Copy*Async & IStream bridge)
 * ========================================================================= */

struct internal_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
    BOOL owns_data;
};

static inline struct internal_buffer *impl_from_internal_IBuffer( IBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct internal_buffer, IBuffer_iface );
}

static inline struct internal_buffer *impl_from_internal_IBufferByteAccess( IBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct internal_buffer, IBufferByteAccess_iface );
}

static HRESULT WINAPI internal_buffer_QueryInterface( IBuffer *iface, REFIID iid, void **out )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IBuffer ))
    {
        *out = &impl->IBuffer_iface;
        IBuffer_AddRef( iface );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IBufferByteAccess ))
    {
        *out = &impl->IBufferByteAccess_iface;
        IBuffer_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI internal_buffer_AddRef( IBuffer *iface )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI internal_buffer_Release( IBuffer *iface )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->owns_data) free( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI internal_buffer_GetIids( IBuffer *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IBuffer };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI internal_buffer_GetRuntimeClassName( IBuffer *iface, HSTRING *name )
{
    return make_hstring( L"Windows.Storage.Streams.Buffer", name );
}

static HRESULT WINAPI internal_buffer_GetTrustLevel( IBuffer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI internal_buffer_get_Capacity( IBuffer *iface, UINT32 *value )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->capacity;
    return S_OK;
}

static HRESULT WINAPI internal_buffer_get_Length( IBuffer *iface, UINT32 *value )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->length;
    return S_OK;
}

static HRESULT WINAPI internal_buffer_put_Length( IBuffer *iface, UINT32 value )
{
    struct internal_buffer *impl = impl_from_internal_IBuffer( iface );
    if (value > impl->capacity) return E_INVALIDARG;
    impl->length = value;
    return S_OK;
}

static const IBufferVtbl internal_buffer_vtbl =
{
    internal_buffer_QueryInterface,
    internal_buffer_AddRef,
    internal_buffer_Release,
    internal_buffer_GetIids,
    internal_buffer_GetRuntimeClassName,
    internal_buffer_GetTrustLevel,
    internal_buffer_get_Capacity,
    internal_buffer_get_Length,
    internal_buffer_put_Length,
};

static HRESULT WINAPI internal_buffer_access_QueryInterface( IBufferByteAccess *iface, REFIID iid, void **out )
{
    struct internal_buffer *impl = impl_from_internal_IBufferByteAccess( iface );
    return IBuffer_QueryInterface( &impl->IBuffer_iface, iid, out );
}

static ULONG WINAPI internal_buffer_access_AddRef( IBufferByteAccess *iface )
{
    struct internal_buffer *impl = impl_from_internal_IBufferByteAccess( iface );
    return IBuffer_AddRef( &impl->IBuffer_iface );
}

static ULONG WINAPI internal_buffer_access_Release( IBufferByteAccess *iface )
{
    struct internal_buffer *impl = impl_from_internal_IBufferByteAccess( iface );
    return IBuffer_Release( &impl->IBuffer_iface );
}

static HRESULT WINAPI internal_buffer_access_Buffer( IBufferByteAccess *iface, BYTE **value )
{
    struct internal_buffer *impl = impl_from_internal_IBufferByteAccess( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->data;
    return S_OK;
}

static const IBufferByteAccessVtbl internal_buffer_access_vtbl =
{
    internal_buffer_access_QueryInterface,
    internal_buffer_access_AddRef,
    internal_buffer_access_Release,
    internal_buffer_access_Buffer,
};

static HRESULT internal_buffer_create( UINT32 capacity, BYTE *external_data, UINT32 initial_len, IBuffer **out )
{
    struct internal_buffer *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBuffer_iface.lpVtbl = &internal_buffer_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &internal_buffer_access_vtbl;
    impl->ref = 1;
    impl->capacity = capacity;
    impl->length = initial_len;
    if (external_data)
    {
        impl->data = external_data;
        impl->owns_data = FALSE;
    }
    else
    {
        impl->data = calloc( 1, capacity ? capacity : 1 );
        if (!impl->data)
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        impl->owns_data = TRUE;
    }
    *out = &impl->IBuffer_iface;
    return S_OK;
}

/* =========================================================================
 * Generic WinRT Async Operation Implementation
 * ========================================================================= */

#define HANDLER_UNSET ((void *)~(ULONG_PTR)0)

enum async_kind
{
    ASYNC_KIND_BOOL,
    ASYNC_KIND_BUFFER_U32,
    ASYNC_KIND_U32_U32,
    ASYNC_KIND_U64_U64,
};

struct async_op;
typedef HRESULT (*async_work_fn)( struct async_op *op );

struct async_op
{
    union
    {
        IAsyncOperation_boolean op_bool;
        IAsyncOperationWithProgress_IBuffer_UINT32 op_buf_u32;
        IAsyncOperationWithProgress_UINT32_UINT32 op_u32_u32;
        IAsyncOperationWithProgress_UINT64_UINT64 op_u64_u64;
        IInspectable inspectable;
    } main_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 id;
    enum async_kind kind;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL finished;
    BOOL cancel_requested;
    BOOL closed;
    HRESULT error_code;
    IUnknown *completed_handler;
    IUnknown *progress_handler;

    /* Typed result */
    union
    {
        boolean b;
        IBuffer *buf;
        UINT32 u32;
        UINT64 u64;
    } result;

    /* Optional background threadpool work (for Copy*Async) */
    TP_WORK *tp_work;
    async_work_fn work_fn;
    IInputStream *copy_src;
    IOutputStream *copy_dst;
    UINT64 copy_limit;
    BOOL copy_has_limit;
    BOOL copy_and_close;
};

static inline struct async_op *impl_from_async_IAsyncInfo( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op, IAsyncInfo_iface );
}

static inline struct async_op *impl_from_async_main( void *iface )
{
    return CONTAINING_RECORD( iface, struct async_op, main_iface );
}

static const IID *async_op_main_iid( enum async_kind kind )
{
    switch (kind)
    {
    case ASYNC_KIND_BOOL:       return &IID_IAsyncOperation_boolean;
    case ASYNC_KIND_BUFFER_U32: return &IID_IAsyncOperationWithProgress_IBuffer_UINT32;
    case ASYNC_KIND_U32_U32:    return &IID_IAsyncOperationWithProgress_UINT32_UINT32;
    case ASYNC_KIND_U64_U64:    return &IID_IAsyncOperationWithProgress_UINT64_UINT64;
    }
    return &IID_IInspectable;
}

static const WCHAR *async_op_class_name( enum async_kind kind )
{
    switch (kind)
    {
    case ASYNC_KIND_BOOL:       return L"Windows.Foundation.IAsyncOperation`1<Boolean>";
    case ASYNC_KIND_BUFFER_U32: return L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, UInt32>";
    case ASYNC_KIND_U32_U32:    return L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt32, UInt32>";
    case ASYNC_KIND_U64_U64:    return L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt64, UInt64>";
    }
    return L"";
}

static void async_op_invoke_completed( struct async_op *impl, IUnknown *handler, AsyncStatus status )
{
    if (!handler || handler == HANDLER_UNSET) return;
    switch (impl->kind)
    {
    case ASYNC_KIND_BOOL:
        IAsyncOperationCompletedHandler_boolean_Invoke(
            (IAsyncOperationCompletedHandler_boolean *)handler, &impl->main_iface.op_bool, status );
        break;
    case ASYNC_KIND_BUFFER_U32:
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32_Invoke(
            (IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *)handler, &impl->main_iface.op_buf_u32, status );
        break;
    case ASYNC_KIND_U32_U32:
        IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32_Invoke(
            (IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 *)handler, &impl->main_iface.op_u32_u32, status );
        break;
    case ASYNC_KIND_U64_U64:
        IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64_Invoke(
            (IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64 *)handler, &impl->main_iface.op_u64_u64, status );
        break;
    }
}

static void async_op_report_progress_u64( struct async_op *impl, UINT64 progress )
{
    IUnknown *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->progress_handler && !impl->finished && !impl->closed)
    {
        handler = impl->progress_handler;
        IUnknown_AddRef( handler );
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        IAsyncOperationProgressHandler_UINT64_UINT64_Invoke(
            (IAsyncOperationProgressHandler_UINT64_UINT64 *)handler, &impl->main_iface.op_u64_u64, progress );
        IUnknown_Release( handler );
    }
}

static void async_op_finish( struct async_op *impl, HRESULT hr )
{
    IUnknown *handler = NULL;
    AsyncStatus final_status;

    EnterCriticalSection( &impl->cs );
    if (!impl->finished)
    {
        if (impl->cancel_requested)
        {
            impl->status = Canceled;
            impl->error_code = E_ABORT;
        }
        else
        {
            impl->error_code = hr;
            impl->status = FAILED(hr) ? Error : Completed;
        }
        impl->finished = TRUE;
    }
    final_status = impl->status;
    if (impl->completed_handler && impl->completed_handler != HANDLER_UNSET)
    {
        handler = impl->completed_handler;
        impl->completed_handler = NULL;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        async_op_invoke_completed( impl, handler, final_status );
        IUnknown_Release( handler );
    }
}

static HRESULT WINAPI async_op_QueryInterface( void *iface, REFIID iid, void **out )
{
    struct async_op *impl = impl_from_async_main( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, async_op_main_iid( impl->kind ) ))
    {
        *out = &impl->main_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->main_iface.inspectable, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_op_AddRef( void *iface )
{
    struct async_op *impl = impl_from_async_main( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI async_op_Release( void *iface )
{
    struct async_op *impl = impl_from_async_main( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->tp_work) CloseThreadpoolWork( impl->tp_work );
        if (impl->completed_handler && impl->completed_handler != HANDLER_UNSET)
            IUnknown_Release( impl->completed_handler );
        if (impl->progress_handler)
            IUnknown_Release( impl->progress_handler );
        if (impl->kind == ASYNC_KIND_BUFFER_U32 && impl->result.buf)
            IBuffer_Release( impl->result.buf );
        if (impl->copy_src) IInputStream_Release( impl->copy_src );
        if (impl->copy_dst) IOutputStream_Release( impl->copy_dst );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI async_op_GetIids( void *iface, ULONG *count, IID **iids )
{
    struct async_op *impl = impl_from_async_main( iface );
    IID list[2];
    list[0] = *async_op_main_iid( impl->kind );
    list[1] = IID_IAsyncInfo;
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI async_op_GetRuntimeClassName( void *iface, HSTRING *name )
{
    struct async_op *impl = impl_from_async_main( iface );
    return make_hstring( async_op_class_name( impl->kind ), name );
}

static HRESULT WINAPI async_op_GetTrustLevel( void *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT async_op_put_completed_common( struct async_op *impl, IUnknown *handler )
{
    HRESULT hr = S_OK;
    AsyncStatus invoke_status = Started;
    BOOL invoke_now = FALSE;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->completed_handler != HANDLER_UNSET)
        hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->completed_handler = handler;
        if (handler)
        {
            IUnknown_AddRef( handler );
            if (impl->finished)
            {
                invoke_now = TRUE;
                invoke_status = impl->status;
                impl->completed_handler = NULL;
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        async_op_invoke_completed( impl, handler, invoke_status );
        IUnknown_Release( handler );
    }
    return hr;
}

static HRESULT async_op_get_completed_common( struct async_op *impl, IUnknown **handler )
{
    HRESULT hr = S_OK;

    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->completed_handler && impl->completed_handler != HANDLER_UNSET)
    {
        *handler = impl->completed_handler;
        IUnknown_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT async_op_put_progress_common( struct async_op *impl, IUnknown *handler )
{
    IUnknown *old_handler = NULL;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        old_handler = impl->progress_handler;
        impl->progress_handler = handler;
        if (handler) IUnknown_AddRef( handler );
    }
    LeaveCriticalSection( &impl->cs );

    if (old_handler) IUnknown_Release( old_handler );
    return hr;
}

static HRESULT async_op_get_progress_common( struct async_op *impl, IUnknown **handler )
{
    HRESULT hr = S_OK;

    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->progress_handler)
    {
        *handler = impl->progress_handler;
        IUnknown_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

/* IAsyncInfo */
static HRESULT WINAPI async_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_QueryInterface( &impl->main_iface, iid, out );
}

static ULONG WINAPI async_info_AddRef( IAsyncInfo *iface )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_AddRef( &impl->main_iface );
}

static ULONG WINAPI async_info_Release( IAsyncInfo *iface )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_Release( &impl->main_iface );
}

static HRESULT WINAPI async_info_GetIids( IAsyncInfo *iface, ULONG *count, IID **iids )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_GetIids( &impl->main_iface, count, iids );
}

static HRESULT WINAPI async_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_GetRuntimeClassName( &impl->main_iface, name );
}

static HRESULT WINAPI async_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *level )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    return async_op_GetTrustLevel( &impl->main_iface, level );
}

static HRESULT WINAPI async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!id) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!status) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        *status = Started;
        hr = E_ILLEGAL_METHOD_CALL;
    }
    else
        *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else
        *error_code = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI async_info_Cancel( IAsyncInfo *iface )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (!impl->finished) impl->cancel_requested = TRUE;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI async_info_Close( IAsyncInfo *iface )
{
    struct async_op *impl = impl_from_async_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (!impl->finished)
        hr = E_ILLEGAL_STATE_CHANGE;
    else
        impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncInfoVtbl async_info_vtbl =
{
    async_info_QueryInterface,
    async_info_AddRef,
    async_info_Release,
    async_info_GetIids,
    async_info_GetRuntimeClassName,
    async_info_GetTrustLevel,
    async_info_get_Id,
    async_info_get_Status,
    async_info_get_ErrorCode,
    async_info_Cancel,
    async_info_Close,
};

/* Typed vtables */
static HRESULT WINAPI async_bool_put_Completed( IAsyncOperation_boolean *iface, IAsyncOperationCompletedHandler_boolean *handler )
{
    return async_op_put_completed_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_bool_get_Completed( IAsyncOperation_boolean *iface, IAsyncOperationCompletedHandler_boolean **handler )
{
    return async_op_get_completed_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_bool_GetResults( IAsyncOperation_boolean *iface, boolean *results )
{
    struct async_op *impl = impl_from_async_main( iface );
    HRESULT hr = E_ILLEGAL_METHOD_CALL;

    if (!results) return E_POINTER;
    *results = FALSE;
    EnterCriticalSection( &impl->cs );
    if (!impl->closed && (impl->status == Completed || impl->status == Error))
    {
        *results = impl->result.b;
        hr = impl->error_code;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncOperation_booleanVtbl async_bool_vtbl =
{
    (void *)async_op_QueryInterface,
    (void *)async_op_AddRef,
    (void *)async_op_Release,
    (void *)async_op_GetIids,
    (void *)async_op_GetRuntimeClassName,
    (void *)async_op_GetTrustLevel,
    async_bool_put_Completed,
    async_bool_get_Completed,
    async_bool_GetResults,
};

static HRESULT WINAPI async_buf_u32_put_Progress( IAsyncOperationWithProgress_IBuffer_UINT32 *iface,
        IAsyncOperationProgressHandler_IBuffer_UINT32 *handler )
{
    return async_op_put_progress_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_buf_u32_get_Progress( IAsyncOperationWithProgress_IBuffer_UINT32 *iface,
        IAsyncOperationProgressHandler_IBuffer_UINT32 **handler )
{
    return async_op_get_progress_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_buf_u32_put_Completed( IAsyncOperationWithProgress_IBuffer_UINT32 *iface,
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *handler )
{
    return async_op_put_completed_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_buf_u32_get_Completed( IAsyncOperationWithProgress_IBuffer_UINT32 *iface,
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 **handler )
{
    return async_op_get_completed_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_buf_u32_GetResults( IAsyncOperationWithProgress_IBuffer_UINT32 *iface, IBuffer **results )
{
    struct async_op *impl = impl_from_async_main( iface );
    HRESULT hr = E_ILLEGAL_METHOD_CALL;

    if (!results) return E_POINTER;
    *results = NULL;
    EnterCriticalSection( &impl->cs );
    if (!impl->closed && (impl->status == Completed || impl->status == Error))
    {
        hr = impl->error_code;
        if (SUCCEEDED(hr) && impl->result.buf)
        {
            *results = impl->result.buf;
            IBuffer_AddRef( *results );
        }
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncOperationWithProgress_IBuffer_UINT32Vtbl async_buf_u32_vtbl =
{
    (void *)async_op_QueryInterface,
    (void *)async_op_AddRef,
    (void *)async_op_Release,
    (void *)async_op_GetIids,
    (void *)async_op_GetRuntimeClassName,
    (void *)async_op_GetTrustLevel,
    async_buf_u32_put_Progress,
    async_buf_u32_get_Progress,
    async_buf_u32_put_Completed,
    async_buf_u32_get_Completed,
    async_buf_u32_GetResults,
};

static HRESULT WINAPI async_u32_u32_put_Progress( IAsyncOperationWithProgress_UINT32_UINT32 *iface,
        IAsyncOperationProgressHandler_UINT32_UINT32 *handler )
{
    return async_op_put_progress_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_u32_u32_get_Progress( IAsyncOperationWithProgress_UINT32_UINT32 *iface,
        IAsyncOperationProgressHandler_UINT32_UINT32 **handler )
{
    return async_op_get_progress_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_u32_u32_put_Completed( IAsyncOperationWithProgress_UINT32_UINT32 *iface,
        IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 *handler )
{
    return async_op_put_completed_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_u32_u32_get_Completed( IAsyncOperationWithProgress_UINT32_UINT32 *iface,
        IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 **handler )
{
    return async_op_get_completed_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_u32_u32_GetResults( IAsyncOperationWithProgress_UINT32_UINT32 *iface, UINT32 *results )
{
    struct async_op *impl = impl_from_async_main( iface );
    HRESULT hr = E_ILLEGAL_METHOD_CALL;

    if (!results) return E_POINTER;
    *results = 0;
    EnterCriticalSection( &impl->cs );
    if (!impl->closed && (impl->status == Completed || impl->status == Error))
    {
        *results = impl->result.u32;
        hr = impl->error_code;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncOperationWithProgress_UINT32_UINT32Vtbl async_u32_u32_vtbl =
{
    (void *)async_op_QueryInterface,
    (void *)async_op_AddRef,
    (void *)async_op_Release,
    (void *)async_op_GetIids,
    (void *)async_op_GetRuntimeClassName,
    (void *)async_op_GetTrustLevel,
    async_u32_u32_put_Progress,
    async_u32_u32_get_Progress,
    async_u32_u32_put_Completed,
    async_u32_u32_get_Completed,
    async_u32_u32_GetResults,
};

static HRESULT WINAPI async_u64_u64_put_Progress( IAsyncOperationWithProgress_UINT64_UINT64 *iface,
        IAsyncOperationProgressHandler_UINT64_UINT64 *handler )
{
    return async_op_put_progress_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_u64_u64_get_Progress( IAsyncOperationWithProgress_UINT64_UINT64 *iface,
        IAsyncOperationProgressHandler_UINT64_UINT64 **handler )
{
    return async_op_get_progress_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_u64_u64_put_Completed( IAsyncOperationWithProgress_UINT64_UINT64 *iface,
        IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64 *handler )
{
    return async_op_put_completed_common( impl_from_async_main( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI async_u64_u64_get_Completed( IAsyncOperationWithProgress_UINT64_UINT64 *iface,
        IAsyncOperationWithProgressCompletedHandler_UINT64_UINT64 **handler )
{
    return async_op_get_completed_common( impl_from_async_main( iface ), (IUnknown **)handler );
}

static HRESULT WINAPI async_u64_u64_GetResults( IAsyncOperationWithProgress_UINT64_UINT64 *iface, UINT64 *results )
{
    struct async_op *impl = impl_from_async_main( iface );
    HRESULT hr = E_ILLEGAL_METHOD_CALL;

    if (!results) return E_POINTER;
    *results = 0;
    EnterCriticalSection( &impl->cs );
    if (!impl->closed && (impl->status == Completed || impl->status == Error))
    {
        *results = impl->result.u64;
        hr = impl->error_code;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncOperationWithProgress_UINT64_UINT64Vtbl async_u64_u64_vtbl =
{
    (void *)async_op_QueryInterface,
    (void *)async_op_AddRef,
    (void *)async_op_Release,
    (void *)async_op_GetIids,
    (void *)async_op_GetRuntimeClassName,
    (void *)async_op_GetTrustLevel,
    async_u64_u64_put_Progress,
    async_u64_u64_get_Progress,
    async_u64_u64_put_Completed,
    async_u64_u64_get_Completed,
    async_u64_u64_GetResults,
};

static struct async_op *async_op_alloc( enum async_kind kind )
{
    struct async_op *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->kind = kind;
    switch (kind)
    {
    case ASYNC_KIND_BOOL:       impl->main_iface.op_bool.lpVtbl = &async_bool_vtbl; break;
    case ASYNC_KIND_BUFFER_U32: impl->main_iface.op_buf_u32.lpVtbl = &async_buf_u32_vtbl; break;
    case ASYNC_KIND_U32_U32:    impl->main_iface.op_u32_u32.lpVtbl = &async_u32_u32_vtbl; break;
    case ASYNC_KIND_U64_U64:    impl->main_iface.op_u64_u64.lpVtbl = &async_u64_u64_vtbl; break;
    }
    impl->IAsyncInfo_iface.lpVtbl = &async_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    if (!impl->id) impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->status = Started;
    impl->completed_handler = HANDLER_UNSET;
    InitializeCriticalSection( &impl->cs );
    module_lock();
    return impl;
}

static HRESULT async_bool_completed_create( HRESULT result_hr, boolean value, IAsyncOperation_boolean **out )
{
    struct async_op *impl;

    *out = NULL;
    if (!(impl = async_op_alloc( ASYNC_KIND_BOOL ))) return E_OUTOFMEMORY;
    impl->result.b = value;
    impl->error_code = result_hr;
    impl->status = FAILED(result_hr) ? Error : Completed;
    impl->finished = TRUE;
    *out = &impl->main_iface.op_bool;
    return S_OK;
}

static HRESULT async_buf_u32_completed_create( HRESULT result_hr, IBuffer *buf, IAsyncOperationWithProgress_IBuffer_UINT32 **out )
{
    struct async_op *impl;

    *out = NULL;
    if (!(impl = async_op_alloc( ASYNC_KIND_BUFFER_U32 ))) return E_OUTOFMEMORY;
    if (SUCCEEDED(result_hr) && buf)
    {
        impl->result.buf = buf;
        IBuffer_AddRef( buf );
    }
    impl->error_code = result_hr;
    impl->status = FAILED(result_hr) ? Error : Completed;
    impl->finished = TRUE;
    *out = &impl->main_iface.op_buf_u32;
    return S_OK;
}

static HRESULT async_u32_u32_completed_create( HRESULT result_hr, UINT32 value, IAsyncOperationWithProgress_UINT32_UINT32 **out )
{
    struct async_op *impl;

    *out = NULL;
    if (!(impl = async_op_alloc( ASYNC_KIND_U32_U32 ))) return E_OUTOFMEMORY;
    impl->result.u32 = value;
    impl->error_code = result_hr;
    impl->status = FAILED(result_hr) ? Error : Completed;
    impl->finished = TRUE;
    *out = &impl->main_iface.op_u32_u32;
    return S_OK;
}

static void CALLBACK async_tp_callback( TP_CALLBACK_INSTANCE *instance, void *ctx, TP_WORK *work )
{
    struct async_op *impl = ctx;
    HRESULT hr;

    hr = impl->work_fn( impl );
    async_op_finish( impl, hr );
    async_op_Release( &impl->main_iface );
}

/* Synchronous wait helpers for calling arbitrary WinRT IInputStream/IOutputStream */
struct sync_wait_handler
{
    IUnknown IUnknown_iface; /* QI/AddRef/Release/Invoke match all WinRT completed handlers */
    IUnknown *ftm;
    LONG ref;
    HANDLE event;
    AsyncStatus status;
    IID iid;
};

static HRESULT WINAPI sync_wait_QueryInterface( IUnknown *iface, REFIID iid, void **out )
{
    struct sync_wait_handler *impl = CONTAINING_RECORD( iface, struct sync_wait_handler, IUnknown_iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &impl->iid ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( &impl->IUnknown_iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sync_wait_AddRef( IUnknown *iface )
{
    struct sync_wait_handler *impl = CONTAINING_RECORD( iface, struct sync_wait_handler, IUnknown_iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sync_wait_Release( IUnknown *iface )
{
    struct sync_wait_handler *impl = CONTAINING_RECORD( iface, struct sync_wait_handler, IUnknown_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->event) CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sync_wait_Invoke( IUnknown *iface, IInspectable *op, AsyncStatus status )
{
    struct sync_wait_handler *impl = CONTAINING_RECORD( iface, struct sync_wait_handler, IUnknown_iface );
    impl->status = status;
    SetEvent( impl->event );
    return S_OK;
}

struct sync_wait_vtbl
{
    HRESULT (WINAPI *QueryInterface)( IUnknown *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IUnknown * );
    ULONG (WINAPI *Release)( IUnknown * );
    HRESULT (WINAPI *Invoke)( IUnknown *, IInspectable *, AsyncStatus );
};

static const struct sync_wait_vtbl sync_wait_handler_vtbl =
{
    sync_wait_QueryInterface,
    sync_wait_AddRef,
    sync_wait_Release,
    sync_wait_Invoke,
};

static struct sync_wait_handler *sync_wait_handler_create( REFIID iid )
{
    struct sync_wait_handler *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IUnknown_iface.lpVtbl = (const IUnknownVtbl *)&sync_wait_handler_vtbl;
    impl->ref = 1;
    impl->iid = *iid;
    if (!(impl->event = CreateEventW( NULL, TRUE, FALSE, NULL )))
    {
        free( impl );
        return NULL;
    }
    return impl;
}

static HRESULT sync_read_stream( IInputStream *src, IBuffer *buf, UINT32 count, InputStreamOptions opts, IBuffer **out_buf )
{
    IAsyncOperationWithProgress_IBuffer_UINT32 *op = NULL;
    struct sync_wait_handler *handler;
    HRESULT hr;

    *out_buf = NULL;
    if (FAILED(hr = IInputStream_ReadAsync( src, buf, count, opts, &op ))) return hr;
    if (!op) return E_POINTER;
    if (!(handler = sync_wait_handler_create( &IID_IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 )))
    {
        IAsyncOperationWithProgress_IBuffer_UINT32_Release( op );
        return E_OUTOFMEMORY;
    }
    hr = IAsyncOperationWithProgress_IBuffer_UINT32_put_Completed(
        op, (IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *)&handler->IUnknown_iface );
    if (SUCCEEDED(hr))
    {
        WaitForSingleObject( handler->event, INFINITE );
        hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( op, out_buf );
    }
    IUnknown_Release( &handler->IUnknown_iface );
    IAsyncOperationWithProgress_IBuffer_UINT32_Release( op );
    return hr;
}

static HRESULT sync_write_stream( IOutputStream *dst, IBuffer *buf, UINT32 *out_written )
{
    IAsyncOperationWithProgress_UINT32_UINT32 *op = NULL;
    struct sync_wait_handler *handler;
    HRESULT hr;

    *out_written = 0;
    if (FAILED(hr = IOutputStream_WriteAsync( dst, buf, &op ))) return hr;
    if (!op) return E_POINTER;
    if (!(handler = sync_wait_handler_create( &IID_IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 )))
    {
        IAsyncOperationWithProgress_UINT32_UINT32_Release( op );
        return E_OUTOFMEMORY;
    }
    hr = IAsyncOperationWithProgress_UINT32_UINT32_put_Completed(
        op, (IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32 *)&handler->IUnknown_iface );
    if (SUCCEEDED(hr))
    {
        WaitForSingleObject( handler->event, INFINITE );
        hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults( op, out_written );
    }
    IUnknown_Release( &handler->IUnknown_iface );
    IAsyncOperationWithProgress_UINT32_UINT32_Release( op );
    return hr;
}

static HRESULT sync_flush_stream( IOutputStream *dst, boolean *out_flushed )
{
    IAsyncOperation_boolean *op = NULL;
    struct sync_wait_handler *handler;
    HRESULT hr;

    if (out_flushed) *out_flushed = FALSE;
    if (FAILED(hr = IOutputStream_FlushAsync( dst, &op ))) return hr;
    if (!op) return E_POINTER;
    if (!(handler = sync_wait_handler_create( &IID_IAsyncOperationCompletedHandler_boolean )))
    {
        IAsyncOperation_boolean_Release( op );
        return E_OUTOFMEMORY;
    }
    hr = IAsyncOperation_boolean_put_Completed(
        op, (IAsyncOperationCompletedHandler_boolean *)&handler->IUnknown_iface );
    if (SUCCEEDED(hr))
    {
        boolean flushed = FALSE;
        WaitForSingleObject( handler->event, INFINITE );
        hr = IAsyncOperation_boolean_GetResults( op, &flushed );
        if (out_flushed) *out_flushed = flushed;
    }
    IUnknown_Release( &handler->IUnknown_iface );
    IAsyncOperation_boolean_Release( op );
    return hr;
}

/* =========================================================================
 * InMemoryRandomAccessStream (shared refcounted backing + substreams/clones)
 * ========================================================================= */

struct mem_backing
{
    LONG ref;
    SRWLOCK lock;
    BYTE *data;
    size_t capacity;
    size_t size;
};

static struct mem_backing *mem_backing_create( void )
{
    struct mem_backing *b;

    if (!(b = calloc( 1, sizeof(*b) ))) return NULL;
    b->ref = 1;
    InitializeSRWLock( &b->lock );
    return b;
}

static void mem_backing_addref( struct mem_backing *b )
{
    InterlockedIncrement( &b->ref );
}

static void mem_backing_release( struct mem_backing *b )
{
    if (!InterlockedDecrement( &b->ref ))
    {
        free( b->data );
        free( b );
    }
}

static HRESULT mem_backing_ensure_capacity( struct mem_backing *b, size_t needed )
{
    size_t cap;
    BYTE *buf;

    if (needed <= b->capacity) return S_OK;
    cap = b->capacity + b->capacity / 2u;
    if (cap < needed) cap = needed;
    if (cap < 0x1000) cap = 0x1000;
    if (!(buf = realloc( b->data, cap ))) return E_OUTOFMEMORY;
    memset( buf + b->capacity, 0, cap - b->capacity );
    b->data = buf;
    b->capacity = cap;
    return S_OK;
}

static HRESULT mem_backing_read_raw( struct mem_backing *b, UINT64 *pos, BYTE *dst, UINT32 count, UINT32 *out_read )
{
    UINT32 to_read;

    *out_read = 0;
    AcquireSRWLockShared( &b->lock );
    if (*pos < b->size)
    {
        size_t avail = b->size - (size_t)*pos;
        to_read = (count < avail) ? count : (UINT32)avail;
        if (to_read) memcpy( dst, b->data + (size_t)*pos, to_read );
        *pos += to_read;
    }
    else
    {
        to_read = 0;
    }
    ReleaseSRWLockShared( &b->lock );

    *out_read = to_read;
    return S_OK;
}

static HRESULT mem_backing_write_raw( struct mem_backing *b, UINT64 *pos, const BYTE *src, UINT32 len, UINT32 *written )
{
    UINT64 end_pos;
    HRESULT hr;

    *written = 0;
    if (!len) return S_OK;

    end_pos = *pos + len;
    if (end_pos < *pos || end_pos > 0xFFFFFFFFULL) return E_OUTOFMEMORY;

    AcquireSRWLockExclusive( &b->lock );
    hr = mem_backing_ensure_capacity( b, (size_t)end_pos );
    if (SUCCEEDED(hr))
    {
        if (*pos > b->size)
            memset( b->data + b->size, 0, (size_t)*pos - b->size );
        memcpy( b->data + (size_t)*pos, src, len );
        *pos = end_pos;
        if (end_pos > b->size) b->size = (size_t)end_pos;
        *written = len;
    }
    ReleaseSRWLockExclusive( &b->lock );
    return hr;
}

/* Substream for GetInputStreamAt / GetOutputStreamAt on InMemoryRandomAccessStream */
struct mem_substream
{
    union
    {
        IInputStream input;
        IOutputStream output;
        IInspectable inspectable;
    } iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    BOOL is_output;
    struct mem_backing *backing;
    SRWLOCK pos_lock;
    UINT64 pos;
    BOOL closed;
};

static inline struct mem_substream *impl_from_mem_sub( void *iface )
{
    return CONTAINING_RECORD( iface, struct mem_substream, iface );
}

static inline struct mem_substream *impl_from_mem_sub_closable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct mem_substream, IClosable_iface );
}

static HRESULT WINAPI mem_sub_QueryInterface( void *iface, REFIID iid, void **out )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        (!impl->is_output && IsEqualIID( iid, &IID_IInputStream )) ||
        (impl->is_output && IsEqualIID( iid, &IID_IOutputStream )))
    {
        *out = &impl->iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->iface.inspectable, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mem_sub_AddRef( void *iface )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI mem_sub_Release( void *iface )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        mem_backing_release( impl->backing );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI mem_sub_GetIids( void *iface, ULONG *count, IID **iids )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    IID list[2];
    list[0] = impl->is_output ? IID_IOutputStream : IID_IInputStream;
    list[1] = IID_IClosable;
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI mem_sub_GetRuntimeClassName( void *iface, HSTRING *name )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    return make_hstring( impl->is_output ? L"Windows.Storage.Streams.IOutputStream" : L"Windows.Storage.Streams.IInputStream", name );
}

static HRESULT WINAPI mem_sub_GetTrustLevel( void *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mem_sub_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    UINT32 cap = 0, bytes_read = 0;
    BYTE *dst = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    hr = get_buffer_bytes( buffer, &dst, &cap, NULL );
    if (SUCCEEDED(hr) && count > cap) hr = E_INVALIDARG;
    else if (SUCCEEDED(hr) && count && !dst) hr = E_POINTER;
    if (FAILED(hr))
        return async_buf_u32_completed_create( hr, NULL, operation );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = mem_backing_read_raw( impl->backing, &impl->pos, dst, count, &bytes_read );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, bytes_read );
    return async_buf_u32_completed_create( hr, SUCCEEDED(hr) ? buffer : NULL, operation );
}

static HRESULT WINAPI mem_sub_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    UINT32 len = 0, written = 0;
    BYTE *src = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    if (FAILED(hr = get_buffer_bytes( buffer, &src, NULL, &len )))
        return async_u32_u32_completed_create( hr, 0, operation );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = mem_backing_write_raw( impl->backing, &impl->pos, src, len, &written );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    return async_u32_u32_completed_create( hr, written, operation );
}

static HRESULT WINAPI mem_sub_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct mem_substream *impl = impl_from_mem_sub( iface );
    BOOL closed;

    if (!operation) return E_POINTER;
    *operation = NULL;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return async_bool_completed_create( S_OK, TRUE, operation );
}

static const IInputStreamVtbl mem_sub_input_vtbl =
{
    (void *)mem_sub_QueryInterface,
    (void *)mem_sub_AddRef,
    (void *)mem_sub_Release,
    (void *)mem_sub_GetIids,
    (void *)mem_sub_GetRuntimeClassName,
    (void *)mem_sub_GetTrustLevel,
    mem_sub_ReadAsync,
};

static const IOutputStreamVtbl mem_sub_output_vtbl =
{
    (void *)mem_sub_QueryInterface,
    (void *)mem_sub_AddRef,
    (void *)mem_sub_Release,
    (void *)mem_sub_GetIids,
    (void *)mem_sub_GetRuntimeClassName,
    (void *)mem_sub_GetTrustLevel,
    mem_sub_WriteAsync,
    mem_sub_FlushAsync,
};

static HRESULT WINAPI mem_sub_closable_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_QueryInterface( &impl->iface, iid, out );
}

static ULONG WINAPI mem_sub_closable_AddRef( IClosable *iface )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_AddRef( &impl->iface );
}

static ULONG WINAPI mem_sub_closable_Release( IClosable *iface )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_Release( &impl->iface );
}

static HRESULT WINAPI mem_sub_closable_GetIids( IClosable *iface, ULONG *count, IID **iids )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_GetIids( &impl->iface, count, iids );
}

static HRESULT WINAPI mem_sub_closable_GetRuntimeClassName( IClosable *iface, HSTRING *name )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_GetRuntimeClassName( &impl->iface, name );
}

static HRESULT WINAPI mem_sub_closable_GetTrustLevel( IClosable *iface, TrustLevel *level )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    return mem_sub_GetTrustLevel( &impl->iface, level );
}

static HRESULT WINAPI mem_sub_closable_Close( IClosable *iface )
{
    struct mem_substream *impl = impl_from_mem_sub_closable( iface );
    AcquireSRWLockExclusive( &impl->pos_lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->pos_lock );
    return S_OK;
}

static const IClosableVtbl mem_sub_closable_vtbl =
{
    mem_sub_closable_QueryInterface,
    mem_sub_closable_AddRef,
    mem_sub_closable_Release,
    mem_sub_closable_GetIids,
    mem_sub_closable_GetRuntimeClassName,
    mem_sub_closable_GetTrustLevel,
    mem_sub_closable_Close,
};

static HRESULT mem_substream_create( struct mem_backing *backing, UINT64 pos, BOOL is_output, void **out )
{
    struct mem_substream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->is_output = is_output;
    if (is_output) impl->iface.output.lpVtbl = &mem_sub_output_vtbl;
    else impl->iface.input.lpVtbl = &mem_sub_input_vtbl;
    impl->IClosable_iface.lpVtbl = &mem_sub_closable_vtbl;
    impl->ref = 1;
    impl->backing = backing;
    mem_backing_addref( backing );
    InitializeSRWLock( &impl->pos_lock );
    impl->pos = pos;
    module_lock();
    *out = &impl->iface;
    return S_OK;
}

/* Main InMemoryRandomAccessStream */
struct memory_stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    struct mem_backing *backing;
    SRWLOCK pos_lock;
    UINT64 pos;
    BOOL closed;
};

static inline struct memory_stream *impl_from_mem_IRandomAccessStream( IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IRandomAccessStream_iface );
}

static inline struct memory_stream *impl_from_mem_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IInputStream_iface );
}

static inline struct memory_stream *impl_from_mem_IOutputStream( IOutputStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IOutputStream_iface );
}

static inline struct memory_stream *impl_from_mem_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IClosable_iface );
}

static HRESULT memory_stream_create_with_backing( struct mem_backing *backing, IRandomAccessStream **out );

static HRESULT WINAPI memory_stream_QueryInterface( IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IRandomAccessStream ))
    {
        *out = &impl->IRandomAccessStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->IRandomAccessStream_iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI memory_stream_AddRef( IRandomAccessStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI memory_stream_Release( IRandomAccessStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        mem_backing_release( impl->backing );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI memory_stream_GetIids( IRandomAccessStream *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI memory_stream_GetRuntimeClassName( IRandomAccessStream *iface, HSTRING *name )
{
    return make_hstring( RuntimeClass_Windows_Storage_Streams_InMemoryRandomAccessStream, name );
}

static HRESULT WINAPI memory_stream_GetTrustLevel( IRandomAccessStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI memory_stream_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed)
    {
        *value = 0;
        return RO_E_CLOSED;
    }

    AcquireSRWLockShared( &impl->backing->lock );
    *value = impl->backing->size;
    ReleaseSRWLockShared( &impl->backing->lock );
    return S_OK;
}

static HRESULT WINAPI memory_stream_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;
    HRESULT hr = S_OK;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    if (value > 0xFFFFFFFFULL) return E_OUTOFMEMORY;

    AcquireSRWLockExclusive( &impl->backing->lock );
    if (value > impl->backing->size)
    {
        hr = mem_backing_ensure_capacity( impl->backing, (size_t)value );
        if (SUCCEEDED(hr))
        {
            memset( impl->backing->data + impl->backing->size, 0, (size_t)value - impl->backing->size );
            impl->backing->size = (size_t)value;
        }
    }
    else
    {
        impl->backing->size = (size_t)value;
    }
    ReleaseSRWLockExclusive( &impl->backing->lock );
    return hr;
}

static HRESULT WINAPI memory_stream_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position, IInputStream **stream )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return mem_substream_create( impl->backing, position, FALSE, (void **)stream );
}

static HRESULT WINAPI memory_stream_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position, IOutputStream **stream )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return mem_substream_create( impl->backing, position, TRUE, (void **)stream );
}

static HRESULT WINAPI memory_stream_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->pos_lock );
    *value = impl->pos;
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    return closed ? RO_E_CLOSED : S_OK;
}

static HRESULT WINAPI memory_stream_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    impl->pos = position;
    ReleaseSRWLockExclusive( &impl->pos_lock );
    return S_OK;
}

static HRESULT WINAPI memory_stream_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **stream )
{
    struct memory_stream *impl = impl_from_mem_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return memory_stream_create_with_backing( impl->backing, stream );
}

static HRESULT WINAPI memory_stream_get_CanRead( IRandomAccessStream *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI memory_stream_get_CanWrite( IRandomAccessStream *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static const IRandomAccessStreamVtbl memory_stream_vtbl =
{
    memory_stream_QueryInterface,
    memory_stream_AddRef,
    memory_stream_Release,
    memory_stream_GetIids,
    memory_stream_GetRuntimeClassName,
    memory_stream_GetTrustLevel,
    memory_stream_get_Size,
    memory_stream_put_Size,
    memory_stream_GetInputStreamAt,
    memory_stream_GetOutputStreamAt,
    memory_stream_get_Position,
    memory_stream_Seek,
    memory_stream_CloneStream,
    memory_stream_get_CanRead,
    memory_stream_get_CanWrite,
};

static HRESULT WINAPI memory_stream_input_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI memory_stream_input_AddRef( IInputStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI memory_stream_input_Release( IInputStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_input_GetIids( IInputStream *iface, ULONG *count, IID **iids )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI memory_stream_input_GetRuntimeClassName( IInputStream *iface, HSTRING *name )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI memory_stream_input_GetTrustLevel( IInputStream *iface, TrustLevel *level )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI memory_stream_input_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct memory_stream *impl = impl_from_mem_IInputStream( iface );
    UINT32 cap = 0, bytes_read = 0;
    BYTE *dst = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    hr = get_buffer_bytes( buffer, &dst, &cap, NULL );
    if (SUCCEEDED(hr) && count > cap) hr = E_INVALIDARG;
    else if (SUCCEEDED(hr) && count && !dst) hr = E_POINTER;
    if (FAILED(hr))
        return async_buf_u32_completed_create( hr, NULL, operation );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = mem_backing_read_raw( impl->backing, &impl->pos, dst, count, &bytes_read );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, bytes_read );
    return async_buf_u32_completed_create( hr, SUCCEEDED(hr) ? buffer : NULL, operation );
}

static const IInputStreamVtbl memory_stream_input_vtbl =
{
    memory_stream_input_QueryInterface,
    memory_stream_input_AddRef,
    memory_stream_input_Release,
    memory_stream_input_GetIids,
    memory_stream_input_GetRuntimeClassName,
    memory_stream_input_GetTrustLevel,
    memory_stream_input_ReadAsync,
};

static HRESULT WINAPI memory_stream_output_QueryInterface( IOutputStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI memory_stream_output_AddRef( IOutputStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI memory_stream_output_Release( IOutputStream *iface )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_output_GetIids( IOutputStream *iface, ULONG *count, IID **iids )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI memory_stream_output_GetRuntimeClassName( IOutputStream *iface, HSTRING *name )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI memory_stream_output_GetTrustLevel( IOutputStream *iface, TrustLevel *level )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI memory_stream_output_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    UINT32 len = 0, written = 0;
    BYTE *src = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    if (FAILED(hr = get_buffer_bytes( buffer, &src, NULL, &len )))
        return async_u32_u32_completed_create( hr, 0, operation );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = mem_backing_write_raw( impl->backing, &impl->pos, src, len, &written );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    return async_u32_u32_completed_create( hr, written, operation );
}

static HRESULT WINAPI memory_stream_output_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct memory_stream *impl = impl_from_mem_IOutputStream( iface );
    BOOL closed;

    if (!operation) return E_POINTER;
    *operation = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return async_bool_completed_create( S_OK, TRUE, operation );
}

static const IOutputStreamVtbl memory_stream_output_vtbl =
{
    memory_stream_output_QueryInterface,
    memory_stream_output_AddRef,
    memory_stream_output_Release,
    memory_stream_output_GetIids,
    memory_stream_output_GetRuntimeClassName,
    memory_stream_output_GetTrustLevel,
    memory_stream_output_WriteAsync,
    memory_stream_output_FlushAsync,
};

static HRESULT WINAPI memory_stream_closable_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI memory_stream_closable_AddRef( IClosable *iface )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI memory_stream_closable_Release( IClosable *iface )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_closable_GetIids( IClosable *iface, ULONG *count, IID **iids )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI memory_stream_closable_GetRuntimeClassName( IClosable *iface, HSTRING *name )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI memory_stream_closable_GetTrustLevel( IClosable *iface, TrustLevel *level )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI memory_stream_closable_Close( IClosable *iface )
{
    struct memory_stream *impl = impl_from_mem_IClosable( iface );
    AcquireSRWLockExclusive( &impl->pos_lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->pos_lock );
    return S_OK;
}

static const IClosableVtbl memory_stream_closable_vtbl =
{
    memory_stream_closable_QueryInterface,
    memory_stream_closable_AddRef,
    memory_stream_closable_Release,
    memory_stream_closable_GetIids,
    memory_stream_closable_GetRuntimeClassName,
    memory_stream_closable_GetTrustLevel,
    memory_stream_closable_Close,
};

static HRESULT memory_stream_create_with_backing( struct mem_backing *backing, IRandomAccessStream **out )
{
    struct memory_stream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStream_iface.lpVtbl = &memory_stream_vtbl;
    impl->IInputStream_iface.lpVtbl = &memory_stream_input_vtbl;
    impl->IOutputStream_iface.lpVtbl = &memory_stream_output_vtbl;
    impl->IClosable_iface.lpVtbl = &memory_stream_closable_vtbl;
    impl->ref = 1;
    impl->backing = backing;
    mem_backing_addref( backing );
    InitializeSRWLock( &impl->pos_lock );
    module_lock();
    *out = &impl->IRandomAccessStream_iface;
    return S_OK;
}

static HRESULT memory_stream_create( IRandomAccessStream **out )
{
    struct mem_backing *backing;
    HRESULT hr;

    *out = NULL;
    if (!(backing = mem_backing_create())) return E_OUTOFMEMORY;
    hr = memory_stream_create_with_backing( backing, out );
    mem_backing_release( backing );
    return hr;
}

/* =========================================================================
 * File-backed IRandomAccessStream (CreateRandomAccessStreamOnFile)
 * ========================================================================= */

struct file_backing
{
    LONG ref;
    LONG open_count;
    SRWLOCK lock;
    HANDLE handle;
    BOOL can_write;
};

static struct file_backing *file_backing_create( HANDLE handle, BOOL can_write )
{
    struct file_backing *b;

    if (!(b = calloc( 1, sizeof(*b) ))) return NULL;
    b->ref = 1;
    b->open_count = 1;
    b->handle = handle;
    b->can_write = can_write;
    InitializeSRWLock( &b->lock );
    return b;
}

static void file_backing_addref_open( struct file_backing *b )
{
    InterlockedIncrement( &b->ref );
    InterlockedIncrement( &b->open_count );
}

static void file_backing_close_one( struct file_backing *b )
{
    if (!InterlockedDecrement( &b->open_count ))
    {
        AcquireSRWLockExclusive( &b->lock );
        if (b->handle != INVALID_HANDLE_VALUE)
        {
            CloseHandle( b->handle );
            b->handle = INVALID_HANDLE_VALUE;
        }
        ReleaseSRWLockExclusive( &b->lock );
    }
}

static void file_backing_release( struct file_backing *b, BOOL was_open )
{
    if (was_open) file_backing_close_one( b );
    if (!InterlockedDecrement( &b->ref ))
    {
        if (b->handle != INVALID_HANDLE_VALUE) CloseHandle( b->handle );
        free( b );
    }
}

static HRESULT file_backing_read_raw( struct file_backing *b, UINT64 *pos, BYTE *dst, UINT32 count, UINT32 *out_read )
{
    LARGE_INTEGER li;
    DWORD bytes_read = 0;
    HRESULT hr;

    *out_read = 0;
    if (*pos > (UINT64)MAXLONGLONG) return E_INVALIDARG;

    AcquireSRWLockExclusive( &b->lock );
    if (b->handle == INVALID_HANDLE_VALUE)
    {
        ReleaseSRWLockExclusive( &b->lock );
        return RO_E_CLOSED;
    }
    li.QuadPart = (LONGLONG)*pos;
    if (!SetFilePointerEx( b->handle, li, NULL, FILE_BEGIN ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockExclusive( &b->lock );
        return hr;
    }
    if (count && !ReadFile( b->handle, dst, count, &bytes_read, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockExclusive( &b->lock );
        return hr;
    }
    *pos += bytes_read;
    ReleaseSRWLockExclusive( &b->lock );

    *out_read = bytes_read;
    return S_OK;
}

static HRESULT file_backing_write_raw( struct file_backing *b, UINT64 *pos, const BYTE *src, UINT32 len, UINT32 *written )
{
    LARGE_INTEGER li;
    DWORD bytes_written = 0;
    HRESULT hr;

    *written = 0;
    if (!b->can_write) return E_ACCESSDENIED;
    if (*pos > (UINT64)MAXLONGLONG) return E_INVALIDARG;
    if (!len) return S_OK;

    AcquireSRWLockExclusive( &b->lock );
    if (b->handle == INVALID_HANDLE_VALUE)
    {
        ReleaseSRWLockExclusive( &b->lock );
        return RO_E_CLOSED;
    }
    li.QuadPart = (LONGLONG)*pos;
    if (!SetFilePointerEx( b->handle, li, NULL, FILE_BEGIN ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockExclusive( &b->lock );
        return hr;
    }
    if (!WriteFile( b->handle, src, len, &bytes_written, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockExclusive( &b->lock );
        return hr;
    }
    *pos += bytes_written;
    *written = bytes_written;
    ReleaseSRWLockExclusive( &b->lock );
    return S_OK;
}

static HRESULT file_backing_flush( struct file_backing *b )
{
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive( &b->lock );
    if (b->handle == INVALID_HANDLE_VALUE)
        hr = RO_E_CLOSED;
    else if (b->can_write && !FlushFileBuffers( b->handle ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    ReleaseSRWLockExclusive( &b->lock );
    return hr;
}

struct file_substream
{
    union
    {
        IInputStream input;
        IOutputStream output;
        IInspectable inspectable;
    } iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    BOOL is_output;
    struct file_backing *backing;
    SRWLOCK pos_lock;
    UINT64 pos;
    BOOL closed;
};

static inline struct file_substream *impl_from_file_sub( void *iface )
{
    return CONTAINING_RECORD( iface, struct file_substream, iface );
}

static inline struct file_substream *impl_from_file_sub_closable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct file_substream, IClosable_iface );
}

static HRESULT WINAPI file_sub_QueryInterface( void *iface, REFIID iid, void **out )
{
    struct file_substream *impl = impl_from_file_sub( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        (!impl->is_output && IsEqualIID( iid, &IID_IInputStream )) ||
        (impl->is_output && IsEqualIID( iid, &IID_IOutputStream )))
    {
        *out = &impl->iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->iface.inspectable, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI file_sub_AddRef( void *iface )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI file_sub_Release( void *iface )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        file_backing_release( impl->backing, !impl->closed );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI file_sub_GetIids( void *iface, ULONG *count, IID **iids )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    IID list[2];
    list[0] = impl->is_output ? IID_IOutputStream : IID_IInputStream;
    list[1] = IID_IClosable;
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI file_sub_GetRuntimeClassName( void *iface, HSTRING *name )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    return make_hstring( impl->is_output ? L"Windows.Storage.Streams.FileOutputStream" : L"Windows.Storage.Streams.FileInputStream", name );
}

static HRESULT WINAPI file_sub_GetTrustLevel( void *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_sub_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    UINT32 cap = 0, bytes_read = 0;
    BYTE *dst = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    if (FAILED(hr = get_buffer_bytes( buffer, &dst, &cap, NULL ))) return hr;
    if (count > cap) return E_INVALIDARG;
    if (count && !dst) return E_POINTER;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = file_backing_read_raw( impl->backing, &impl->pos, dst, count, &bytes_read );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, bytes_read );
    return async_buf_u32_completed_create( hr, SUCCEEDED(hr) ? buffer : NULL, operation );
}

static HRESULT WINAPI file_sub_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    UINT32 len = 0, written = 0;
    BYTE *src = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;
    if (!impl->backing->can_write) return E_ACCESSDENIED;

    if (FAILED(hr = get_buffer_bytes( buffer, &src, NULL, &len ))) return hr;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = file_backing_write_raw( impl->backing, &impl->pos, src, len, &written );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    return async_u32_u32_completed_create( hr, written, operation );
}

static HRESULT WINAPI file_sub_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct file_substream *impl = impl_from_file_sub( iface );
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    hr = file_backing_flush( impl->backing );
    return async_bool_completed_create( hr, SUCCEEDED(hr), operation );
}

static const IInputStreamVtbl file_sub_input_vtbl =
{
    (void *)file_sub_QueryInterface,
    (void *)file_sub_AddRef,
    (void *)file_sub_Release,
    (void *)file_sub_GetIids,
    (void *)file_sub_GetRuntimeClassName,
    (void *)file_sub_GetTrustLevel,
    file_sub_ReadAsync,
};

static const IOutputStreamVtbl file_sub_output_vtbl =
{
    (void *)file_sub_QueryInterface,
    (void *)file_sub_AddRef,
    (void *)file_sub_Release,
    (void *)file_sub_GetIids,
    (void *)file_sub_GetRuntimeClassName,
    (void *)file_sub_GetTrustLevel,
    file_sub_WriteAsync,
    file_sub_FlushAsync,
};

static HRESULT WINAPI file_sub_closable_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_QueryInterface( &impl->iface, iid, out );
}

static ULONG WINAPI file_sub_closable_AddRef( IClosable *iface )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_AddRef( &impl->iface );
}

static ULONG WINAPI file_sub_closable_Release( IClosable *iface )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_Release( &impl->iface );
}

static HRESULT WINAPI file_sub_closable_GetIids( IClosable *iface, ULONG *count, IID **iids )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_GetIids( &impl->iface, count, iids );
}

static HRESULT WINAPI file_sub_closable_GetRuntimeClassName( IClosable *iface, HSTRING *name )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_GetRuntimeClassName( &impl->iface, name );
}

static HRESULT WINAPI file_sub_closable_GetTrustLevel( IClosable *iface, TrustLevel *level )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    return file_sub_GetTrustLevel( &impl->iface, level );
}

static HRESULT WINAPI file_sub_closable_Close( IClosable *iface )
{
    struct file_substream *impl = impl_from_file_sub_closable( iface );
    BOOL close_now = FALSE;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        close_now = TRUE;
    }
    ReleaseSRWLockExclusive( &impl->pos_lock );
    if (close_now) file_backing_close_one( impl->backing );
    return S_OK;
}

static const IClosableVtbl file_sub_closable_vtbl =
{
    file_sub_closable_QueryInterface,
    file_sub_closable_AddRef,
    file_sub_closable_Release,
    file_sub_closable_GetIids,
    file_sub_closable_GetRuntimeClassName,
    file_sub_closable_GetTrustLevel,
    file_sub_closable_Close,
};

static HRESULT file_substream_create( struct file_backing *backing, UINT64 pos, BOOL is_output, void **out )
{
    struct file_substream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->is_output = is_output;
    if (is_output) impl->iface.output.lpVtbl = &file_sub_output_vtbl;
    else impl->iface.input.lpVtbl = &file_sub_input_vtbl;
    impl->IClosable_iface.lpVtbl = &file_sub_closable_vtbl;
    impl->ref = 1;
    impl->backing = backing;
    file_backing_addref_open( backing );
    InitializeSRWLock( &impl->pos_lock );
    impl->pos = pos;
    module_lock();
    *out = &impl->iface;
    return S_OK;
}

struct file_stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    struct file_backing *backing;
    SRWLOCK pos_lock;
    UINT64 pos;
    BOOL closed;
};

static inline struct file_stream *impl_from_file_IRandomAccessStream( IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct file_stream, IRandomAccessStream_iface );
}

static inline struct file_stream *impl_from_file_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct file_stream, IInputStream_iface );
}

static inline struct file_stream *impl_from_file_IOutputStream( IOutputStream *iface )
{
    return CONTAINING_RECORD( iface, struct file_stream, IOutputStream_iface );
}

static inline struct file_stream *impl_from_file_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct file_stream, IClosable_iface );
}

static HRESULT file_stream_create_from_backing( struct file_backing *backing, BOOL addref_open, IRandomAccessStream **out );

static HRESULT WINAPI file_stream_QueryInterface( IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IRandomAccessStream ))
    {
        *out = &impl->IRandomAccessStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->IRandomAccessStream_iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI file_stream_AddRef( IRandomAccessStream *iface )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI file_stream_Release( IRandomAccessStream *iface )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        file_backing_release( impl->backing, !impl->closed );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI file_stream_GetIids( IRandomAccessStream *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI file_stream_GetRuntimeClassName( IRandomAccessStream *iface, HSTRING *name )
{
    return make_hstring( L"Windows.Storage.Streams.FileRandomAccessStream", name );
}

static HRESULT WINAPI file_stream_GetTrustLevel( IRandomAccessStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_stream_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    LARGE_INTEGER sz;
    BOOL closed;

    if (!value) return E_POINTER;
    *value = 0;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    AcquireSRWLockShared( &impl->backing->lock );
    if (impl->backing->handle == INVALID_HANDLE_VALUE)
    {
        ReleaseSRWLockShared( &impl->backing->lock );
        return RO_E_CLOSED;
    }
    if (!GetFileSizeEx( impl->backing->handle, &sz ))
    {
        HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockShared( &impl->backing->lock );
        return hr;
    }
    ReleaseSRWLockShared( &impl->backing->lock );
    *value = (UINT64)sz.QuadPart;
    return S_OK;
}

static HRESULT WINAPI file_stream_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    LARGE_INTEGER li;
    BOOL closed;
    HRESULT hr = S_OK;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;
    if (!impl->backing->can_write) return E_ACCESSDENIED;
    if (value > (UINT64)MAXLONGLONG) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->backing->lock );
    if (impl->backing->handle == INVALID_HANDLE_VALUE)
    {
        ReleaseSRWLockExclusive( &impl->backing->lock );
        return RO_E_CLOSED;
    }
    li.QuadPart = (LONGLONG)value;
    if (!SetFilePointerEx( impl->backing->handle, li, NULL, FILE_BEGIN ) ||
        !SetEndOfFile( impl->backing->handle ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    ReleaseSRWLockExclusive( &impl->backing->lock );
    return hr;
}

static HRESULT WINAPI file_stream_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position, IInputStream **stream )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return file_substream_create( impl->backing, position, FALSE, (void **)stream );
}

static HRESULT WINAPI file_stream_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position, IOutputStream **stream )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;
    if (!impl->backing->can_write) return E_ACCESSDENIED;

    return file_substream_create( impl->backing, position, TRUE, (void **)stream );
}

static HRESULT WINAPI file_stream_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->pos_lock );
    *value = impl->pos;
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    return closed ? RO_E_CLOSED : S_OK;
}

static HRESULT WINAPI file_stream_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    impl->pos = position;
    ReleaseSRWLockExclusive( &impl->pos_lock );
    return S_OK;
}

static HRESULT WINAPI file_stream_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **stream )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    return file_stream_create_from_backing( impl->backing, TRUE, stream );
}

static HRESULT WINAPI file_stream_get_CanRead( IRandomAccessStream *iface, boolean *value )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    *value = !closed;
    return closed ? RO_E_CLOSED : S_OK;
}

static HRESULT WINAPI file_stream_get_CanWrite( IRandomAccessStream *iface, boolean *value )
{
    struct file_stream *impl = impl_from_file_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    *value = closed ? FALSE : impl->backing->can_write;
    return closed ? RO_E_CLOSED : S_OK;
}

static const IRandomAccessStreamVtbl file_stream_vtbl =
{
    file_stream_QueryInterface,
    file_stream_AddRef,
    file_stream_Release,
    file_stream_GetIids,
    file_stream_GetRuntimeClassName,
    file_stream_GetTrustLevel,
    file_stream_get_Size,
    file_stream_put_Size,
    file_stream_GetInputStreamAt,
    file_stream_GetOutputStreamAt,
    file_stream_get_Position,
    file_stream_Seek,
    file_stream_CloneStream,
    file_stream_get_CanRead,
    file_stream_get_CanWrite,
};

static HRESULT WINAPI file_stream_input_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI file_stream_input_AddRef( IInputStream *iface )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI file_stream_input_Release( IInputStream *iface )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI file_stream_input_GetIids( IInputStream *iface, ULONG *count, IID **iids )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI file_stream_input_GetRuntimeClassName( IInputStream *iface, HSTRING *name )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI file_stream_input_GetTrustLevel( IInputStream *iface, TrustLevel *level )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI file_stream_input_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct file_stream *impl = impl_from_file_IInputStream( iface );
    UINT32 cap = 0, bytes_read = 0;
    BYTE *dst = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    if (FAILED(hr = get_buffer_bytes( buffer, &dst, &cap, NULL ))) return hr;
    if (count > cap) return E_INVALIDARG;
    if (count && !dst) return E_POINTER;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = file_backing_read_raw( impl->backing, &impl->pos, dst, count, &bytes_read );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, bytes_read );
    return async_buf_u32_completed_create( hr, SUCCEEDED(hr) ? buffer : NULL, operation );
}

static const IInputStreamVtbl file_stream_input_vtbl =
{
    file_stream_input_QueryInterface,
    file_stream_input_AddRef,
    file_stream_input_Release,
    file_stream_input_GetIids,
    file_stream_input_GetRuntimeClassName,
    file_stream_input_GetTrustLevel,
    file_stream_input_ReadAsync,
};

static HRESULT WINAPI file_stream_output_QueryInterface( IOutputStream *iface, REFIID iid, void **out )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI file_stream_output_AddRef( IOutputStream *iface )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI file_stream_output_Release( IOutputStream *iface )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI file_stream_output_GetIids( IOutputStream *iface, ULONG *count, IID **iids )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI file_stream_output_GetRuntimeClassName( IOutputStream *iface, HSTRING *name )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI file_stream_output_GetTrustLevel( IOutputStream *iface, TrustLevel *level )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI file_stream_output_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    UINT32 len = 0, written = 0;
    BYTE *src = NULL;
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;
    if (!impl->backing->can_write) return E_ACCESSDENIED;

    if (FAILED(hr = get_buffer_bytes( buffer, &src, NULL, &len ))) return hr;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->pos_lock );
        return RO_E_CLOSED;
    }
    hr = file_backing_write_raw( impl->backing, &impl->pos, src, len, &written );
    ReleaseSRWLockExclusive( &impl->pos_lock );

    return async_u32_u32_completed_create( hr, written, operation );
}

static HRESULT WINAPI file_stream_output_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct file_stream *impl = impl_from_file_IOutputStream( iface );
    BOOL closed;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    AcquireSRWLockShared( &impl->pos_lock );
    closed = impl->closed;
    ReleaseSRWLockShared( &impl->pos_lock );
    if (closed) return RO_E_CLOSED;

    hr = file_backing_flush( impl->backing );
    return async_bool_completed_create( hr, SUCCEEDED(hr), operation );
}

static const IOutputStreamVtbl file_stream_output_vtbl =
{
    file_stream_output_QueryInterface,
    file_stream_output_AddRef,
    file_stream_output_Release,
    file_stream_output_GetIids,
    file_stream_output_GetRuntimeClassName,
    file_stream_output_GetTrustLevel,
    file_stream_output_WriteAsync,
    file_stream_output_FlushAsync,
};

static HRESULT WINAPI file_stream_closable_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI file_stream_closable_AddRef( IClosable *iface )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI file_stream_closable_Release( IClosable *iface )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI file_stream_closable_GetIids( IClosable *iface, ULONG *count, IID **iids )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI file_stream_closable_GetRuntimeClassName( IClosable *iface, HSTRING *name )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI file_stream_closable_GetTrustLevel( IClosable *iface, TrustLevel *level )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI file_stream_closable_Close( IClosable *iface )
{
    struct file_stream *impl = impl_from_file_IClosable( iface );
    BOOL close_now = FALSE;

    AcquireSRWLockExclusive( &impl->pos_lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        close_now = TRUE;
    }
    ReleaseSRWLockExclusive( &impl->pos_lock );
    if (close_now) file_backing_close_one( impl->backing );
    return S_OK;
}

static const IClosableVtbl file_stream_closable_vtbl =
{
    file_stream_closable_QueryInterface,
    file_stream_closable_AddRef,
    file_stream_closable_Release,
    file_stream_closable_GetIids,
    file_stream_closable_GetRuntimeClassName,
    file_stream_closable_GetTrustLevel,
    file_stream_closable_Close,
};

static HRESULT file_stream_create_from_backing( struct file_backing *backing, BOOL addref_open, IRandomAccessStream **out )
{
    struct file_stream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStream_iface.lpVtbl = &file_stream_vtbl;
    impl->IInputStream_iface.lpVtbl = &file_stream_input_vtbl;
    impl->IOutputStream_iface.lpVtbl = &file_stream_output_vtbl;
    impl->IClosable_iface.lpVtbl = &file_stream_closable_vtbl;
    impl->ref = 1;
    impl->backing = backing;
    if (addref_open) file_backing_addref_open( backing );
    InitializeSRWLock( &impl->pos_lock );
    module_lock();
    *out = &impl->IRandomAccessStream_iface;
    return S_OK;
}

/*************************************************************************
 * CreateRandomAccessStreamOnFile        [SHCORE.@]
 */
HRESULT WINAPI CreateRandomAccessStreamOnFile( PCWSTR filePath, DWORD accessMode, REFIID riid, void **ppv )
{
    BY_HANDLE_FILE_INFORMATION info;
    struct file_backing *backing;
    IRandomAccessStream *ras;
    DWORD access, share;
    HANDLE handle;
    HRESULT hr;

    TRACE( "(%s, %lu, %s, %p)\n", debugstr_w( filePath ), accessMode, debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!filePath || !filePath[0] || accessMode > 1 || !riid) return E_INVALIDARG;

    if (accessMode == 0)
    {
        access = GENERIC_READ;
        share = FILE_SHARE_READ | FILE_SHARE_DELETE;
    }
    else
    {
        access = GENERIC_READ | GENERIC_WRITE;
        share = FILE_SHARE_READ;
    }

    handle = CreateFileW( filePath, access, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (handle == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if (GetFileInformationByHandle( handle, &info ) && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        CloseHandle( handle );
        return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    }

    if (!(backing = file_backing_create( handle, accessMode == 1 )))
    {
        CloseHandle( handle );
        return E_OUTOFMEMORY;
    }

    hr = file_stream_create_from_backing( backing, FALSE, &ras );
    if (FAILED(hr))
    {
        file_backing_release( backing, TRUE );
        return hr;
    }

    hr = IRandomAccessStream_QueryInterface( ras, riid, ppv );
    IRandomAccessStream_Release( ras );
    return hr;
}

/* =========================================================================
 * RandomAccessStreamOverStream (CreateRandomAccessStreamOverStream)
 * ========================================================================= */

struct com_stream_backing
{
    LONG ref;
    CRITICAL_SECTION cs;
    IStream *stream;
    BOOL can_read;
    BOOL can_write;
};

static struct com_stream_backing *com_stream_backing_create( IStream *stream )
{
    struct com_stream_backing *b;
    STATSTG stg = {0};

    if (!(b = calloc( 1, sizeof(*b) ))) return NULL;
    b->ref = 1;
    InitializeCriticalSection( &b->cs );
    b->stream = stream;
    IStream_AddRef( stream );
    b->can_read = TRUE;
    b->can_write = TRUE;
    if (SUCCEEDED(IStream_Stat( stream, &stg, STATFLAG_NONAME )))
    {
        DWORD access = stg.grfMode & 3;
        if (stg.grfMode != 0)
        {
            b->can_read = (access == STGM_READ || access == STGM_READWRITE);
            b->can_write = (access == STGM_WRITE || access == STGM_READWRITE);
        }
    }
    return b;
}

static void com_stream_backing_addref( struct com_stream_backing *b )
{
    InterlockedIncrement( &b->ref );
}

static void com_stream_backing_release( struct com_stream_backing *b )
{
    if (!InterlockedDecrement( &b->ref ))
    {
        if (b->stream) IStream_Release( b->stream );
        DeleteCriticalSection( &b->cs );
        free( b );
    }
}

struct ras_over_stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IRandomAccessStreamOverStreamUnwrap IUnwrap_iface;
    IUnknown *ftm;
    LONG ref;

    SRWLOCK lock;
    struct com_stream_backing *backing;
    BSOS_OPTIONS options;
    BOOL can_read;
    BOOL can_write;
    BOOL use_virtual_pos;
    UINT64 virtual_pos;
    BOOL closed;
};

static HRESULT ros_acquire_backing( struct ras_over_stream *impl, struct com_stream_backing **out )
{
    *out = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->backing)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    com_stream_backing_addref( impl->backing );
    *out = impl->backing;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static inline struct ras_over_stream *impl_from_ros_IRandomAccessStream( IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct ras_over_stream, IRandomAccessStream_iface );
}

static inline struct ras_over_stream *impl_from_ros_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct ras_over_stream, IInputStream_iface );
}

static inline struct ras_over_stream *impl_from_ros_IOutputStream( IOutputStream *iface )
{
    return CONTAINING_RECORD( iface, struct ras_over_stream, IOutputStream_iface );
}

static inline struct ras_over_stream *impl_from_ros_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct ras_over_stream, IClosable_iface );
}

static inline struct ras_over_stream *impl_from_ros_IUnwrap( IRandomAccessStreamOverStreamUnwrap *iface )
{
    return CONTAINING_RECORD( iface, struct ras_over_stream, IUnwrap_iface );
}

static HRESULT ras_over_stream_create_from_backing( struct com_stream_backing *backing, BSOS_OPTIONS options,
        BOOL use_virtual_pos, UINT64 virtual_pos, IRandomAccessStream **out );

static HRESULT WINAPI ros_QueryInterface( IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IRandomAccessStream ))
    {
        *out = &impl->IRandomAccessStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IRandomAccessStreamOverStreamUnwrap ))
    {
        *out = &impl->IUnwrap_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->IRandomAccessStream_iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ros_AddRef( IRandomAccessStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ros_Release( IRandomAccessStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->backing) com_stream_backing_release( impl->backing );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI ros_GetIids( IRandomAccessStream *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ros_GetRuntimeClassName( IRandomAccessStream *iface, HSTRING *name )
{
    return make_hstring( L"Windows.Storage.Streams.RandomAccessStreamOverStream", name );
}

static HRESULT WINAPI ros_GetTrustLevel( IRandomAccessStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ros_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    struct com_stream_backing *backing = NULL;
    STATSTG stg = {0};
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
        hr = IStream_Stat( backing->stream, &stg, STATFLAG_NONAME );
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    if (SUCCEEDED(hr)) *value = stg.cbSize.QuadPart;
    return hr;
}

static HRESULT WINAPI ros_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    struct com_stream_backing *backing = NULL;
    ULARGE_INTEGER uli;
    HRESULT hr;

    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;
    if (!backing->can_write)
    {
        com_stream_backing_release( backing );
        return E_ACCESSDENIED;
    }

    uli.QuadPart = value;
    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
        hr = IStream_SetSize( backing->stream, uli );
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    return hr;
}

static HRESULT ros_clone_at( struct ras_over_stream *impl, UINT64 position, IRandomAccessStream **out )
{
    struct com_stream_backing *backing = NULL;
    IStream *cloned = NULL;
    LARGE_INTEGER li;
    HRESULT hr;

    *out = NULL;
    if (position > (UINT64)MAXLONGLONG) return E_INVALIDARG;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
    {
        LeaveCriticalSection( &backing->cs );
        com_stream_backing_release( backing );
        return RO_E_CLOSED;
    }
    hr = IStream_Clone( backing->stream, &cloned );
    if (SUCCEEDED(hr))
    {
        li.QuadPart = (LONGLONG)position;
        hr = IStream_Seek( cloned, li, STREAM_SEEK_SET, NULL );
        LeaveCriticalSection( &backing->cs );
        com_stream_backing_release( backing );
        if (SUCCEEDED(hr))
        {
            struct com_stream_backing *new_backing = com_stream_backing_create( cloned );
            if (!new_backing)
                hr = E_OUTOFMEMORY;
            else
            {
                hr = ras_over_stream_create_from_backing( new_backing, impl->options, FALSE, 0, out );
                com_stream_backing_release( new_backing );
            }
        }
        IStream_Release( cloned );
        return hr;
    }

    if (hr == E_NOTIMPL)
    {
        /* Fallback for IStream implementations without Clone (e.g., SHCreateMemStream):
         * share backing stream under lock with independent virtual cursors. */
        if (!impl->use_virtual_pos)
        {
            LARGE_INTEGER zero = {{0}};
            ULARGE_INTEGER cur = {{0}};
            if (SUCCEEDED(IStream_Seek( backing->stream, zero, STREAM_SEEK_CUR, &cur )))
                impl->virtual_pos = cur.QuadPart;
            impl->use_virtual_pos = TRUE;
        }
        LeaveCriticalSection( &backing->cs );
        hr = ras_over_stream_create_from_backing( backing, impl->options, TRUE, position, out );
        com_stream_backing_release( backing );
        return hr;
    }

    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    return hr;
}

static HRESULT WINAPI ros_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position, IInputStream **stream )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    IRandomAccessStream *cloned = NULL;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (FAILED(hr = ros_clone_at( impl, position, &cloned ))) return hr;
    hr = IRandomAccessStream_QueryInterface( cloned, &IID_IInputStream, (void **)stream );
    IRandomAccessStream_Release( cloned );
    return hr;
}

static HRESULT WINAPI ros_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position, IOutputStream **stream )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    struct com_stream_backing *backing = NULL;
    IRandomAccessStream *cloned = NULL;
    BOOL can_write;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;
    can_write = backing->can_write;
    com_stream_backing_release( backing );
    if (!can_write) return E_ACCESSDENIED;
    if (FAILED(hr = ros_clone_at( impl, position, &cloned ))) return hr;
    hr = IRandomAccessStream_QueryInterface( cloned, &IID_IOutputStream, (void **)stream );
    IRandomAccessStream_Release( cloned );
    return hr;
}

static HRESULT WINAPI ros_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    struct com_stream_backing *backing = NULL;
    LARGE_INTEGER zero = {{0}};
    ULARGE_INTEGER pos = {{0}};
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else if (impl->use_virtual_pos)
    {
        *value = impl->virtual_pos;
        hr = S_OK;
    }
    else
    {
        hr = IStream_Seek( backing->stream, zero, STREAM_SEEK_CUR, &pos );
        if (SUCCEEDED(hr)) *value = pos.QuadPart;
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    return hr;
}

static HRESULT WINAPI ros_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    struct com_stream_backing *backing = NULL;
    LARGE_INTEGER li;
    HRESULT hr;

    if (position > (UINT64)MAXLONGLONG) return E_INVALIDARG;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else if (impl->use_virtual_pos)
    {
        impl->virtual_pos = position;
        hr = S_OK;
    }
    else
    {
        li.QuadPart = (LONGLONG)position;
        hr = IStream_Seek( backing->stream, li, STREAM_SEEK_SET, NULL );
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    return hr;
}

static HRESULT WINAPI ros_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **stream )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );

    if (!stream) return E_POINTER;
    return ros_clone_at( impl, 0, stream );
}

static HRESULT WINAPI ros_get_CanRead( IRandomAccessStream *iface, boolean *value )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    closed = impl->closed;
    *value = closed ? FALSE : impl->can_read;
    ReleaseSRWLockShared( &impl->lock );
    return closed ? RO_E_CLOSED : S_OK;
}

static HRESULT WINAPI ros_get_CanWrite( IRandomAccessStream *iface, boolean *value )
{
    struct ras_over_stream *impl = impl_from_ros_IRandomAccessStream( iface );
    BOOL closed;

    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    closed = impl->closed;
    *value = closed ? FALSE : impl->can_write;
    ReleaseSRWLockShared( &impl->lock );
    return closed ? RO_E_CLOSED : S_OK;
}

static const IRandomAccessStreamVtbl ros_vtbl =
{
    ros_QueryInterface,
    ros_AddRef,
    ros_Release,
    ros_GetIids,
    ros_GetRuntimeClassName,
    ros_GetTrustLevel,
    ros_get_Size,
    ros_put_Size,
    ros_GetInputStreamAt,
    ros_GetOutputStreamAt,
    ros_get_Position,
    ros_Seek,
    ros_CloneStream,
    ros_get_CanRead,
    ros_get_CanWrite,
};

static HRESULT WINAPI ros_input_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI ros_input_AddRef( IInputStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI ros_input_Release( IInputStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI ros_input_GetIids( IInputStream *iface, ULONG *count, IID **iids )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI ros_input_GetRuntimeClassName( IInputStream *iface, HSTRING *name )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI ros_input_GetTrustLevel( IInputStream *iface, TrustLevel *level )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI ros_input_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct ras_over_stream *impl = impl_from_ros_IInputStream( iface );
    struct com_stream_backing *backing = NULL;
    UINT32 cap = 0;
    ULONG read_bytes = 0;
    BYTE *dst = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    if (FAILED(hr = get_buffer_bytes( buffer, &dst, &cap, NULL )))
    {
        com_stream_backing_release( backing );
        return hr;
    }
    if (count > cap)
    {
        com_stream_backing_release( backing );
        return E_INVALIDARG;
    }
    if (count && !dst)
    {
        com_stream_backing_release( backing );
        return E_POINTER;
    }

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
    {
        hr = S_OK;
        if (impl->use_virtual_pos)
        {
            if (impl->virtual_pos > (UINT64)MAXLONGLONG)
                hr = E_INVALIDARG;
            else
            {
                LARGE_INTEGER li;
                li.QuadPart = (LONGLONG)impl->virtual_pos;
                hr = IStream_Seek( backing->stream, li, STREAM_SEEK_SET, NULL );
            }
        }
        if (SUCCEEDED(hr) && count)
        {
            hr = IStream_Read( backing->stream, dst, count, &read_bytes );
            if (hr == S_FALSE) hr = S_OK;
            if (SUCCEEDED(hr) && impl->use_virtual_pos)
                impl->virtual_pos += read_bytes;
        }
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );

    if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, read_bytes );
    return async_buf_u32_completed_create( hr, SUCCEEDED(hr) ? buffer : NULL, operation );
}

static const IInputStreamVtbl ros_input_vtbl =
{
    ros_input_QueryInterface,
    ros_input_AddRef,
    ros_input_Release,
    ros_input_GetIids,
    ros_input_GetRuntimeClassName,
    ros_input_GetTrustLevel,
    ros_input_ReadAsync,
};

static HRESULT WINAPI ros_output_QueryInterface( IOutputStream *iface, REFIID iid, void **out )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI ros_output_AddRef( IOutputStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI ros_output_Release( IOutputStream *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI ros_output_GetIids( IOutputStream *iface, ULONG *count, IID **iids )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI ros_output_GetRuntimeClassName( IOutputStream *iface, HSTRING *name )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI ros_output_GetTrustLevel( IOutputStream *iface, TrustLevel *level )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI ros_output_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    struct com_stream_backing *backing = NULL;
    UINT32 len = 0;
    ULONG written = 0;
    BYTE *src = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;
    if (!backing->can_write)
    {
        com_stream_backing_release( backing );
        return E_ACCESSDENIED;
    }

    if (FAILED(hr = get_buffer_bytes( buffer, &src, NULL, &len )))
    {
        com_stream_backing_release( backing );
        return hr;
    }

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
    {
        hr = S_OK;
        if (impl->use_virtual_pos)
        {
            if (impl->virtual_pos > (UINT64)MAXLONGLONG)
                hr = E_INVALIDARG;
            else
            {
                LARGE_INTEGER li;
                li.QuadPart = (LONGLONG)impl->virtual_pos;
                hr = IStream_Seek( backing->stream, li, STREAM_SEEK_SET, NULL );
            }
        }
        if (SUCCEEDED(hr) && len)
        {
            hr = IStream_Write( backing->stream, src, len, &written );
            if (SUCCEEDED(hr) && impl->use_virtual_pos)
                impl->virtual_pos += written;
        }
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );

    return async_u32_u32_completed_create( hr, written, operation );
}

static HRESULT WINAPI ros_output_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct ras_over_stream *impl = impl_from_ros_IOutputStream( iface );
    struct com_stream_backing *backing = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;

    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
    {
        hr = IStream_Commit( backing->stream, STGC_DEFAULT );
        if (hr == E_NOTIMPL) hr = S_OK;
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );

    return async_bool_completed_create( hr, SUCCEEDED(hr), operation );
}

static const IOutputStreamVtbl ros_output_vtbl =
{
    ros_output_QueryInterface,
    ros_output_AddRef,
    ros_output_Release,
    ros_output_GetIids,
    ros_output_GetRuntimeClassName,
    ros_output_GetTrustLevel,
    ros_output_WriteAsync,
    ros_output_FlushAsync,
};

static HRESULT WINAPI ros_closable_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI ros_closable_AddRef( IClosable *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI ros_closable_Release( IClosable *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI ros_closable_GetIids( IClosable *iface, ULONG *count, IID **iids )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_GetIids( &impl->IRandomAccessStream_iface, count, iids );
}

static HRESULT WINAPI ros_closable_GetRuntimeClassName( IClosable *iface, HSTRING *name )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_GetRuntimeClassName( &impl->IRandomAccessStream_iface, name );
}

static HRESULT WINAPI ros_closable_GetTrustLevel( IClosable *iface, TrustLevel *level )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    return IRandomAccessStream_GetTrustLevel( &impl->IRandomAccessStream_iface, level );
}

static HRESULT WINAPI ros_closable_Close( IClosable *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IClosable( iface );
    struct com_stream_backing *backing = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        backing = impl->backing;
        impl->backing = NULL;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    if (backing) com_stream_backing_release( backing );
    return S_OK;
}

static const IClosableVtbl ros_closable_vtbl =
{
    ros_closable_QueryInterface,
    ros_closable_AddRef,
    ros_closable_Release,
    ros_closable_GetIids,
    ros_closable_GetRuntimeClassName,
    ros_closable_GetTrustLevel,
    ros_closable_Close,
};

static HRESULT WINAPI ros_unwrap_QueryInterface( IRandomAccessStreamOverStreamUnwrap *iface, REFIID iid, void **out )
{
    struct ras_over_stream *impl = impl_from_ros_IUnwrap( iface );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI ros_unwrap_AddRef( IRandomAccessStreamOverStreamUnwrap *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IUnwrap( iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI ros_unwrap_Release( IRandomAccessStreamOverStreamUnwrap *iface )
{
    struct ras_over_stream *impl = impl_from_ros_IUnwrap( iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI ros_unwrap_GetUnderlyingStream( IRandomAccessStreamOverStreamUnwrap *iface, IStream **stream )
{
    struct ras_over_stream *impl = impl_from_ros_IUnwrap( iface );
    struct com_stream_backing *backing = NULL;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (FAILED(hr = ros_acquire_backing( impl, &backing ))) return hr;
    EnterCriticalSection( &backing->cs );
    if (!backing->stream)
        hr = RO_E_CLOSED;
    else
    {
        *stream = backing->stream;
        IStream_AddRef( *stream );
        hr = S_OK;
    }
    LeaveCriticalSection( &backing->cs );
    com_stream_backing_release( backing );
    return hr;
}

static const IRandomAccessStreamOverStreamUnwrapVtbl ros_unwrap_vtbl =
{
    ros_unwrap_QueryInterface,
    ros_unwrap_AddRef,
    ros_unwrap_Release,
    ros_unwrap_GetUnderlyingStream,
};

static HRESULT ras_over_stream_create_from_backing( struct com_stream_backing *backing, BSOS_OPTIONS options,
        BOOL use_virtual_pos, UINT64 virtual_pos, IRandomAccessStream **out )
{
    struct ras_over_stream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStream_iface.lpVtbl = &ros_vtbl;
    impl->IInputStream_iface.lpVtbl = &ros_input_vtbl;
    impl->IOutputStream_iface.lpVtbl = &ros_output_vtbl;
    impl->IClosable_iface.lpVtbl = &ros_closable_vtbl;
    impl->IUnwrap_iface.lpVtbl = &ros_unwrap_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->backing = backing;
    com_stream_backing_addref( backing );
    impl->options = options;
    impl->can_read = backing->can_read;
    impl->can_write = backing->can_write;
    impl->use_virtual_pos = use_virtual_pos;
    impl->virtual_pos = virtual_pos;
    module_lock();
    *out = &impl->IRandomAccessStream_iface;
    return S_OK;
}

/*************************************************************************
 * CreateRandomAccessStreamOverStream        [SHCORE.@]
 */
HRESULT WINAPI CreateRandomAccessStreamOverStream( IStream *stream, BSOS_OPTIONS options, REFIID riid, void **ppv )
{
    struct com_stream_backing *backing;
    IRandomAccessStream *ras;
    HRESULT hr;

    TRACE( "(%p, %d, %s, %p)\n", stream, options, debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!stream || !riid) return E_INVALIDARG;
    if (options != BSOS_DEFAULT && options != BSOS_PREFERDESTINATIONSTREAM) return E_INVALIDARG;

    if (!(backing = com_stream_backing_create( stream ))) return E_OUTOFMEMORY;
    hr = ras_over_stream_create_from_backing( backing, options, FALSE, 0, &ras );
    com_stream_backing_release( backing );
    if (FAILED(hr)) return hr;

    hr = IRandomAccessStream_QueryInterface( ras, riid, ppv );
    IRandomAccessStream_Release( ras );
    return hr;
}

/* =========================================================================
 * COM IStream over WinRT IRandomAccessStream (CreateStreamOverRandomAccessStream)
 * ========================================================================= */

struct stream_over_ras
{
    IStream IStream_iface;
    IUnknown *ftm;
    LONG ref;
    IRandomAccessStream *ras;
    IInputStream *input;
    IOutputStream *output;
};

static inline struct stream_over_ras *impl_from_sor_IStream( IStream *iface )
{
    return CONTAINING_RECORD( iface, struct stream_over_ras, IStream_iface );
}

static HRESULT stream_over_ras_create( IRandomAccessStream *ras, IStream **out );

static HRESULT WINAPI sor_QueryInterface( IStream *iface, REFIID iid, void **out )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_ISequentialStream ) ||
        IsEqualIID( iid, &IID_IStream ) ||
        IsEqualIID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IStream_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)&impl->IStream_iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sor_AddRef( IStream *iface )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sor_Release( IStream *iface )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->input) IInputStream_Release( impl->input );
        if (impl->output) IOutputStream_Release( impl->output );
        if (impl->ras) IRandomAccessStream_Release( impl->ras );
        free( impl );
        module_unlock();
    }
    return ref;
}

static HRESULT WINAPI sor_Read( IStream *iface, void *pv, ULONG cb, ULONG *pcbRead )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    IBuffer *buf = NULL, *res_buf = NULL;
    UINT32 read_len = 0;
    HRESULT hr;

    if (pcbRead) *pcbRead = 0;
    if (!pv) return STG_E_INVALIDPOINTER;
    if (!cb) return S_OK;
    if (!impl->input) return E_ACCESSDENIED;

    if (FAILED(hr = internal_buffer_create( cb, pv, 0, &buf ))) return hr;
    hr = sync_read_stream( impl->input, buf, cb, InputStreamOptions_None, &res_buf );
    if (SUCCEEDED(hr) && res_buf)
    {
        hr = IBuffer_get_Length( res_buf, &read_len );
        if (SUCCEEDED(hr) && read_len > cb)
            hr = E_UNEXPECTED;
        else if (SUCCEEDED(hr) && res_buf != buf && read_len)
        {
            BYTE *src = NULL;
            UINT32 src_cap = 0, src_len = 0;
            hr = get_buffer_bytes( res_buf, &src, &src_cap, &src_len );
            if (SUCCEEDED(hr))
            {
                if (read_len > src_cap || !src)
                    hr = E_UNEXPECTED;
                else
                    memcpy( pv, src, read_len );
            }
        }
        if (FAILED(hr)) read_len = 0;
        IBuffer_Release( res_buf );
    }
    IBuffer_Release( buf );
    if (pcbRead) *pcbRead = read_len;
    if (FAILED(hr)) return hr;
    return (read_len < cb) ? S_FALSE : S_OK;
}

static HRESULT WINAPI sor_Write( IStream *iface, const void *pv, ULONG cb, ULONG *pcbWritten )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    IBuffer *buf = NULL;
    UINT32 written = 0;
    HRESULT hr;

    if (pcbWritten) *pcbWritten = 0;
    if (!pv) return STG_E_INVALIDPOINTER;
    if (!cb) return S_OK;
    if (!impl->output) return E_ACCESSDENIED;

    if (FAILED(hr = internal_buffer_create( cb, (BYTE *)pv, cb, &buf ))) return hr;
    hr = sync_write_stream( impl->output, buf, &written );
    IBuffer_Release( buf );
    if (pcbWritten) *pcbWritten = written;
    return hr;
}

static HRESULT WINAPI sor_Seek( IStream *iface, LARGE_INTEGER dlibMove, DWORD dwOrigin, ULARGE_INTEGER *plibNewPosition )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    UINT64 base = 0, target;
    HRESULT hr;

    switch (dwOrigin)
    {
    case STREAM_SEEK_SET:
        base = 0;
        break;
    case STREAM_SEEK_CUR:
        if (FAILED(hr = IRandomAccessStream_get_Position( impl->ras, &base ))) return hr;
        break;
    case STREAM_SEEK_END:
        if (FAILED(hr = IRandomAccessStream_get_Size( impl->ras, &base ))) return hr;
        break;
    default:
        return STG_E_INVALIDFUNCTION;
    }

    if (dlibMove.QuadPart < 0)
    {
        UINT64 mag = (UINT64)(-(dlibMove.QuadPart + 1)) + 1;
        if (mag > base) return HRESULT_FROM_WIN32( ERROR_NEGATIVE_SEEK );
        target = base - mag;
    }
    else
    {
        UINT64 add = (UINT64)dlibMove.QuadPart;
        if (add > ~(UINT64)0 - base) return STG_E_SEEKERROR;
        target = base + add;
    }
    if (FAILED(hr = IRandomAccessStream_Seek( impl->ras, target ))) return hr;
    if (plibNewPosition) plibNewPosition->QuadPart = target;
    return S_OK;
}

static HRESULT WINAPI sor_SetSize( IStream *iface, ULARGE_INTEGER libNewSize )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    return IRandomAccessStream_put_Size( impl->ras, libNewSize.QuadPart );
}

static HRESULT WINAPI sor_CopyTo( IStream *iface, IStream *pstm, ULARGE_INTEGER cb,
        ULARGE_INTEGER *pcbRead, ULARGE_INTEGER *pcbWritten )
{
    BYTE chunk[16384];
    UINT64 remaining = cb.QuadPart, total_read = 0, total_written = 0;
    HRESULT hr = S_OK;

    if (!pstm) return STG_E_INVALIDPOINTER;
    while (remaining > 0)
    {
        ULONG to_read = (remaining < sizeof(chunk)) ? (ULONG)remaining : (ULONG)sizeof(chunk);
        ULONG got = 0, put = 0;
        hr = IStream_Read( iface, chunk, to_read, &got );
        if (FAILED(hr)) break;
        total_read += got;
        if (!got)
        {
            hr = S_OK;
            break;
        }
        hr = IStream_Write( pstm, chunk, got, &put );
        total_written += put;
        if (FAILED(hr)) break;
        remaining -= got;
        if (got < to_read)
        {
            hr = S_OK;
            break;
        }
    }
    if (pcbRead) pcbRead->QuadPart = total_read;
    if (pcbWritten) pcbWritten->QuadPart = total_written;
    return hr;
}

static HRESULT WINAPI sor_Commit( IStream *iface, DWORD grfCommitFlags )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    if (!impl->output) return S_OK;
    return sync_flush_stream( impl->output, NULL );
}

static HRESULT WINAPI sor_Revert( IStream *iface )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI sor_LockRegion( IStream *iface, ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType )
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI sor_UnlockRegion( IStream *iface, ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType )
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI sor_Stat( IStream *iface, STATSTG *pstatstg, DWORD grfStatFlag )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    UINT64 size = 0;
    boolean can_read = FALSE, can_write = FALSE;
    HRESULT hr;

    if (!pstatstg) return STG_E_INVALIDPOINTER;
    memset( pstatstg, 0, sizeof(*pstatstg) );
    if (FAILED(hr = IRandomAccessStream_get_Size( impl->ras, &size ))) return hr;
    IRandomAccessStream_get_CanRead( impl->ras, &can_read );
    IRandomAccessStream_get_CanWrite( impl->ras, &can_write );

    pstatstg->type = STGTY_STREAM;
    pstatstg->cbSize.QuadPart = size;
    if (can_read && can_write) pstatstg->grfMode = STGM_READWRITE;
    else if (can_write) pstatstg->grfMode = STGM_WRITE;
    else pstatstg->grfMode = STGM_READ;
    return S_OK;
}

static HRESULT WINAPI sor_Clone( IStream *iface, IStream **ppstm )
{
    struct stream_over_ras *impl = impl_from_sor_IStream( iface );
    IRandomAccessStream *cloned = NULL;
    UINT64 pos = 0;
    HRESULT hr;

    if (!ppstm) return STG_E_INVALIDPOINTER;
    *ppstm = NULL;
    if (FAILED(hr = IRandomAccessStream_get_Position( impl->ras, &pos ))) return hr;
    if (FAILED(hr = IRandomAccessStream_CloneStream( impl->ras, &cloned ))) return hr;
    hr = IRandomAccessStream_Seek( cloned, pos );
    if (SUCCEEDED(hr)) hr = stream_over_ras_create( cloned, ppstm );
    IRandomAccessStream_Release( cloned );
    return hr;
}

static const IStreamVtbl stream_over_ras_vtbl =
{
    sor_QueryInterface,
    sor_AddRef,
    sor_Release,
    sor_Read,
    sor_Write,
    sor_Seek,
    sor_SetSize,
    sor_CopyTo,
    sor_Commit,
    sor_Revert,
    sor_LockRegion,
    sor_UnlockRegion,
    sor_Stat,
    sor_Clone,
};

static HRESULT stream_over_ras_create( IRandomAccessStream *ras, IStream **out )
{
    struct stream_over_ras *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStream_iface.lpVtbl = &stream_over_ras_vtbl;
    impl->ref = 1;
    impl->ras = ras;
    IRandomAccessStream_AddRef( ras );
    IRandomAccessStream_QueryInterface( ras, &IID_IInputStream, (void **)&impl->input );
    IRandomAccessStream_QueryInterface( ras, &IID_IOutputStream, (void **)&impl->output );
    module_lock();
    *out = &impl->IStream_iface;
    return S_OK;
}

/*************************************************************************
 * CreateStreamOverRandomAccessStream        [SHCORE.@]
 */
HRESULT WINAPI CreateStreamOverRandomAccessStream( IUnknown *randomAccessStream, REFIID riid, void **ppv )
{
    IRandomAccessStreamOverStreamUnwrap *unwrap = NULL;
    IRandomAccessStream *ras = NULL;
    IStream *stream = NULL;
    HRESULT hr;

    TRACE( "(%p, %s, %p)\n", randomAccessStream, debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!randomAccessStream || !riid) return E_INVALIDARG;

    /* Fast path: unwrap RandomAccessStreamOverStream if underlying IStream supports Clone */
    if (SUCCEEDED(IUnknown_QueryInterface( randomAccessStream, &IID_IRandomAccessStreamOverStreamUnwrap, (void **)&unwrap )))
    {
        IStream *underlying = NULL;
        hr = unwrap->lpVtbl->GetUnderlyingStream( unwrap, &underlying );
        unwrap->lpVtbl->Release( unwrap );
        if (SUCCEEDED(hr) && underlying)
        {
            IStream *cloned = NULL;
            hr = IStream_Clone( underlying, &cloned );
            IStream_Release( underlying );
            if (SUCCEEDED(hr) && cloned)
            {
                LARGE_INTEGER zero = {{0}};
                IStream_Seek( cloned, zero, STREAM_SEEK_SET, NULL );
                hr = IStream_QueryInterface( cloned, riid, ppv );
                IStream_Release( cloned );
                return hr;
            }
        }
    }

    if (FAILED(hr = IUnknown_QueryInterface( randomAccessStream, &IID_IRandomAccessStream, (void **)&ras )))
        return hr;

    hr = stream_over_ras_create( ras, &stream );
    IRandomAccessStream_Release( ras );
    if (FAILED(hr)) return hr;

    hr = IStream_QueryInterface( stream, riid, ppv );
    IStream_Release( stream );
    return hr;
}

/* =========================================================================
 * Windows.Storage.Streams.RandomAccessStream (IRandomAccessStreamStatics)
 * ========================================================================= */

static HRESULT ras_copy_work( struct async_op *op )
{
    const UINT32 chunk_size = 65536;
    IBuffer *buf = NULL;
    UINT64 total = 0;
    HRESULT hr;

    if (FAILED(hr = internal_buffer_create( chunk_size, NULL, 0, &buf )))
        return hr;

    for (;;)
    {
        IBuffer *res_buf = NULL;
        UINT32 to_read = chunk_size;
        UINT32 got = 0, to_write = 0, written_total = 0;
        BOOL canceled;

        EnterCriticalSection( &op->cs );
        canceled = op->cancel_requested;
        LeaveCriticalSection( &op->cs );
        if (canceled)
        {
            hr = E_ABORT;
            break;
        }

        if (op->copy_has_limit)
        {
            UINT64 rem;
            if (total >= op->copy_limit)
            {
                hr = S_OK;
                break;
            }
            rem = op->copy_limit - total;
            if (rem < to_read) to_read = (UINT32)rem;
        }

        IBuffer_put_Length( buf, 0 );
        hr = sync_read_stream( op->copy_src, buf, to_read, InputStreamOptions_Partial, &res_buf );
        if (FAILED(hr)) break;
        if (!res_buf) break;

        if (FAILED(hr = IBuffer_get_Length( res_buf, &got )))
        {
            IBuffer_Release( res_buf );
            break;
        }
        if (!got)
        {
            IBuffer_Release( res_buf );
            break;
        }

        to_write = got;
        if (op->copy_has_limit && to_write > to_read)
            to_write = to_read;

        if (to_write == got)
        {
            UINT32 written = 0;
            hr = sync_write_stream( op->copy_dst, res_buf, &written );
            if (SUCCEEDED(hr))
            {
                if (!written)
                    hr = E_FAIL;
                else
                {
                    if (written > to_write) written = to_write;
                    written_total = written;
                    total += written;
                    async_op_report_progress_u64( op, total );
                }
            }
        }

        if (SUCCEEDED(hr) && written_total < to_write)
        {
            BYTE *src_ptr = NULL;
            UINT32 src_cap = 0, src_len = 0;

            hr = get_buffer_bytes( res_buf, &src_ptr, &src_cap, &src_len );
            if (SUCCEEDED(hr) && (to_write > src_cap || !src_ptr))
                hr = E_UNEXPECTED;
            while (SUCCEEDED(hr) && written_total < to_write)
            {
                UINT32 rem_chunk = to_write - written_total;
                IBuffer *slice = NULL;
                UINT32 written = 0;

                EnterCriticalSection( &op->cs );
                canceled = op->cancel_requested;
                LeaveCriticalSection( &op->cs );
                if (canceled)
                {
                    hr = E_ABORT;
                    break;
                }

                if (FAILED(hr = internal_buffer_create( rem_chunk, src_ptr + written_total, rem_chunk, &slice )))
                    break;
                hr = sync_write_stream( op->copy_dst, slice, &written );
                IBuffer_Release( slice );
                if (FAILED(hr)) break;
                if (!written)
                {
                    hr = E_FAIL;
                    break;
                }
                if (written > rem_chunk) written = rem_chunk;
                written_total += written;
                total += written;
                async_op_report_progress_u64( op, total );
            }
        }

        IBuffer_Release( res_buf );
        if (FAILED(hr)) break;
    }

    IBuffer_Release( buf );

    if (SUCCEEDED(hr) && op->copy_and_close)
    {
        IClosable *closable;

        hr = sync_flush_stream( op->copy_dst, NULL );
        if (SUCCEEDED(IInputStream_QueryInterface( op->copy_src, &IID_IClosable, (void **)&closable )))
        {
            IClosable_Close( closable );
            IClosable_Release( closable );
        }
        if (SUCCEEDED(IOutputStream_QueryInterface( op->copy_dst, &IID_IClosable, (void **)&closable )))
        {
            IClosable_Close( closable );
            IClosable_Release( closable );
        }
    }

    op->result.u64 = total;
    return hr;
}

static HRESULT ras_copy_start( IInputStream *source, IOutputStream *dest, BOOL has_limit, UINT64 limit,
        BOOL and_close, IAsyncOperationWithProgress_UINT64_UINT64 **operation )
{
    struct async_op *op;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!source || !dest) return E_INVALIDARG;

    if (!(op = async_op_alloc( ASYNC_KIND_U64_U64 ))) return E_OUTOFMEMORY;
    op->work_fn = ras_copy_work;
    op->copy_src = source;
    IInputStream_AddRef( source );
    op->copy_dst = dest;
    IOutputStream_AddRef( dest );
    op->copy_has_limit = has_limit;
    op->copy_limit = limit;
    op->copy_and_close = and_close;

    if (!(op->tp_work = CreateThreadpoolWork( async_tp_callback, op, NULL )))
    {
        HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
        async_op_Release( &op->main_iface );
        return hr;
    }

    async_op_AddRef( &op->main_iface );
    SubmitThreadpoolWork( op->tp_work );
    *operation = &op->main_iface.op_u64_u64;
    return S_OK;
}

/* Activation factories */
struct memory_stream_factory
{
    IActivationFactory IActivationFactory_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct memory_stream_factory *impl_from_mem_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream_factory, IActivationFactory_iface );
}

static HRESULT WINAPI memory_stream_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct memory_stream_factory *impl = impl_from_mem_factory( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI memory_stream_factory_AddRef( IActivationFactory *iface )
{
    struct memory_stream_factory *impl = impl_from_mem_factory( iface );
    module_lock();
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI memory_stream_factory_Release( IActivationFactory *iface )
{
    struct memory_stream_factory *impl = impl_from_mem_factory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    module_unlock();
    return ref;
}

static HRESULT WINAPI memory_stream_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IActivationFactory };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI memory_stream_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI memory_stream_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI memory_stream_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IRandomAccessStream *stream;
    HRESULT hr;

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (FAILED(hr = memory_stream_create( &stream ))) return hr;
    *instance = (IInspectable *)stream;
    return S_OK;
}

static const IActivationFactoryVtbl memory_stream_factory_vtbl =
{
    memory_stream_factory_QueryInterface,
    memory_stream_factory_AddRef,
    memory_stream_factory_Release,
    memory_stream_factory_GetIids,
    memory_stream_factory_GetRuntimeClassName,
    memory_stream_factory_GetTrustLevel,
    memory_stream_factory_ActivateInstance,
};

static struct memory_stream_factory memory_stream_factory =
{
    { &memory_stream_factory_vtbl },
    NULL,
    1,
};

struct ras_statics_factory
{
    IActivationFactory IActivationFactory_iface;
    IRandomAccessStreamStatics IRandomAccessStreamStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct ras_statics_factory *impl_from_ras_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct ras_statics_factory, IActivationFactory_iface );
}

static inline struct ras_statics_factory *impl_from_ras_statics( IRandomAccessStreamStatics *iface )
{
    return CONTAINING_RECORD( iface, struct ras_statics_factory, IRandomAccessStreamStatics_iface );
}

static HRESULT WINAPI ras_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ras_statics_factory *impl = impl_from_ras_factory( iface );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IRandomAccessStreamStatics ))
    {
        *out = &impl->IRandomAccessStreamStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ras_factory_AddRef( IActivationFactory *iface )
{
    struct ras_statics_factory *impl = impl_from_ras_factory( iface );
    module_lock();
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ras_factory_Release( IActivationFactory *iface )
{
    struct ras_statics_factory *impl = impl_from_ras_factory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    module_unlock();
    return ref;
}

static HRESULT WINAPI ras_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    static const IID list[] = { IID_IActivationFactory, IID_IRandomAccessStreamStatics };
    return copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ras_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI ras_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ras_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl ras_factory_vtbl =
{
    ras_factory_QueryInterface,
    ras_factory_AddRef,
    ras_factory_Release,
    ras_factory_GetIids,
    ras_factory_GetRuntimeClassName,
    ras_factory_GetTrustLevel,
    ras_factory_ActivateInstance,
};

static HRESULT WINAPI ras_statics_QueryInterface( IRandomAccessStreamStatics *iface, REFIID iid, void **out )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI ras_statics_AddRef( IRandomAccessStreamStatics *iface )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI ras_statics_Release( IRandomAccessStreamStatics *iface )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_Release( &impl->IActivationFactory_iface );
}

static HRESULT WINAPI ras_statics_GetIids( IRandomAccessStreamStatics *iface, ULONG *count, IID **iids )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_GetIids( &impl->IActivationFactory_iface, count, iids );
}

static HRESULT WINAPI ras_statics_GetRuntimeClassName( IRandomAccessStreamStatics *iface, HSTRING *name )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_GetRuntimeClassName( &impl->IActivationFactory_iface, name );
}

static HRESULT WINAPI ras_statics_GetTrustLevel( IRandomAccessStreamStatics *iface, TrustLevel *level )
{
    struct ras_statics_factory *impl = impl_from_ras_statics( iface );
    return IActivationFactory_GetTrustLevel( &impl->IActivationFactory_iface, level );
}

static HRESULT WINAPI ras_statics_CopyAsync( IRandomAccessStreamStatics *iface, IInputStream *source,
        IOutputStream *dest, IAsyncOperationWithProgress_UINT64_UINT64 **operation )
{
    TRACE( "(%p, %p, %p, %p)\n", iface, source, dest, operation );
    return ras_copy_start( source, dest, FALSE, 0, FALSE, operation );
}

static HRESULT WINAPI ras_statics_CopySizeAsync( IRandomAccessStreamStatics *iface, IInputStream *source,
        IOutputStream *dest, UINT64 bytesToCopy, IAsyncOperationWithProgress_UINT64_UINT64 **operation )
{
    TRACE( "(%p, %p, %p, %I64u, %p)\n", iface, source, dest, bytesToCopy, operation );
    return ras_copy_start( source, dest, TRUE, bytesToCopy, FALSE, operation );
}

static HRESULT WINAPI ras_statics_CopyAndCloseAsync( IRandomAccessStreamStatics *iface, IInputStream *source,
        IOutputStream *dest, IAsyncOperationWithProgress_UINT64_UINT64 **operation )
{
    TRACE( "(%p, %p, %p, %p)\n", iface, source, dest, operation );
    return ras_copy_start( source, dest, FALSE, 0, TRUE, operation );
}

static const IRandomAccessStreamStaticsVtbl ras_statics_vtbl =
{
    ras_statics_QueryInterface,
    ras_statics_AddRef,
    ras_statics_Release,
    ras_statics_GetIids,
    ras_statics_GetRuntimeClassName,
    ras_statics_GetTrustLevel,
    ras_statics_CopyAsync,
    ras_statics_CopySizeAsync,
    ras_statics_CopyAndCloseAsync,
};

static struct ras_statics_factory ras_statics_factory =
{
    { &ras_factory_vtbl },
    { &ras_statics_vtbl },
    NULL,
    1,
};

/*************************************************************************
 * DllGetActivationFactory        [SHCORE.@]
 */
HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;
    UINT32 len = 0;
    BOOL has_null = FALSE;

    TRACE( "(%s, %p)\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;
    if (SUCCEEDED(WindowsStringHasEmbeddedNull( classid, &has_null )) && has_null) return E_INVALIDARG;
    name = WindowsGetStringRawBuffer( classid, &len );
    if (!name || !len) return E_INVALIDARG;

    if (!wcscmp( name, RuntimeClass_Windows_Storage_Streams_InMemoryRandomAccessStream ))
        return IActivationFactory_QueryInterface( &memory_stream_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( name, RuntimeClass_Windows_Storage_Streams_RandomAccessStream ))
        return IActivationFactory_QueryInterface( &ras_statics_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}

/*************************************************************************
 * DllGetClassObject        [SHCORE.@]
 */
HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/*************************************************************************
 * DllCanUnloadNow        [SHCORE.@]
 */
HRESULT WINAPI DllCanUnloadNow( void )
{
    return shcore_stream_objects == 0 ? S_OK : S_FALSE;
}
