/* WinRT Windows.Storage Async Implementation
 *
 * Copyright 2022 Bernhard Kölbl for CodeWeavers
 * Copyright 2022 Rémi Bernon for CodeWeavers
 * Copyright 2026 Conor McCarthy for CodeWeavers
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

WINE_DEFAULT_DEBUG_CHANNEL(storage);

#define ASYNC_STATUS_CLOSED ((AsyncStatus)4)

static LONG next_async_id = 0;

/* Generic completed handler ABI layout shared by IAsyncActionCompletedHandler
 * and all IAsyncOperationCompletedHandler<T> / IAsyncOperationWithProgressCompletedHandler<T,P>. */
typedef struct IGenericAsyncCompletedHandler IGenericAsyncCompletedHandler;
typedef struct IGenericAsyncCompletedHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncCompletedHandler *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericAsyncCompletedHandler *iface );
    ULONG (WINAPI *Release)( IGenericAsyncCompletedHandler *iface );
    HRESULT (WINAPI *Invoke)( IGenericAsyncCompletedHandler *iface, IInspectable *async_info, AsyncStatus status );
} IGenericAsyncCompletedHandlerVtbl;

struct IGenericAsyncCompletedHandler
{
    const IGenericAsyncCompletedHandlerVtbl *lpVtbl;
};

/* Generic IAsyncOperation<T> / IAsyncAction / IAsyncOperationWithProgress<T,P> vtable wrapper */
typedef struct IGenericAsyncOp IGenericAsyncOp;
typedef struct IGenericAsyncOpVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncOp *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericAsyncOp *iface );
    ULONG (WINAPI *Release)( IGenericAsyncOp *iface );
    HRESULT (WINAPI *GetIids)( IGenericAsyncOp *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericAsyncOp *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericAsyncOp *iface, TrustLevel *level );
    void *m6;
    void *m7;
    void *m8;
    void *m9;
    void *m10;
} IGenericAsyncOpVtbl;

struct IGenericAsyncOp
{
    const IGenericAsyncOpVtbl *lpVtbl;
};

enum storage_async_kind
{
    ASYNC_KIND_ACTION,
    ASYNC_KIND_OP_IFACE,
    ASYNC_KIND_OP_HSTRING,
    ASYNC_KIND_OP_UINT32,
    ASYNC_KIND_OP_BOOL,
    ASYNC_KIND_PROG_IFACE,
    ASYNC_KIND_PROG_UINT32,
};

struct storage_async
{
    IGenericAsyncOp main_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;

    enum storage_async_kind kind;
    IID op_iid;
    const WCHAR *class_name;
    UINT32 id;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    HRESULT hr;
    BOOL handler_set;
    IUnknown *progress_handler;

    IUnknown *res_iface;
    HSTRING res_hstring;
    UINT32 res_uint32;
    boolean res_bool;
};

static inline struct storage_async *impl_from_main( IGenericAsyncOp *iface )
{
    return CONTAINING_RECORD( iface, struct storage_async, main_iface );
}

static HRESULT WINAPI storage_async_QueryInterface( IGenericAsyncOp *iface, REFIID iid, void **out )
{
    struct storage_async *impl = impl_from_main( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->op_iid ))
    {
        *out = &impl->main_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( &impl->IAsyncInfo_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );

    WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI storage_async_AddRef( IGenericAsyncOp *iface )
{
    struct storage_async *impl = impl_from_main( iface );
    return InterlockedIncrement( &impl->ref );
}

static void storage_async_clear_locked( struct storage_async *impl, IUnknown **rel_iface,
        HSTRING *rel_hstr, IUnknown **rel_prog )
{
    *rel_iface = impl->res_iface;
    impl->res_iface = NULL;
    *rel_hstr = impl->res_hstring;
    impl->res_hstring = NULL;
    *rel_prog = impl->progress_handler;
    impl->progress_handler = NULL;
}

static ULONG WINAPI storage_async_Release( IGenericAsyncOp *iface )
{
    struct storage_async *impl = impl_from_main( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->res_iface) IUnknown_Release( impl->res_iface );
        if (impl->res_hstring) WindowsDeleteString( impl->res_hstring );
        if (impl->progress_handler) IUnknown_Release( impl->progress_handler );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI storage_async_GetIids( IGenericAsyncOp *iface, ULONG *iid_count, IID **iids )
{
    struct storage_async *impl = impl_from_main( iface );
    const IID list[] = { impl->op_iid, IID_IAsyncInfo };
    return storage_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI storage_async_GetRuntimeClassName( IGenericAsyncOp *iface, HSTRING *class_name )
{
    struct storage_async *impl = impl_from_main( iface );
    return storage_make_hstring( impl->class_name, class_name );
}

static HRESULT WINAPI storage_async_GetTrustLevel( IGenericAsyncOp *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI storage_async_put_Completed( IGenericAsyncOp *iface, IGenericAsyncCompletedHandler *handler )
{
    struct storage_async *impl = impl_from_main( iface );
    AsyncStatus status;
    HRESULT hr = S_OK;

    TRACE( "iface %p, handler %p.\n", iface, handler );

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->handler_set)
        hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->handler_set = TRUE;
        status = impl->status;
        if (handler)
        {
            handler->lpVtbl->AddRef( handler );
            storage_async_AddRef( iface );
            LeaveCriticalSection( &impl->cs );

            handler->lpVtbl->Invoke( handler, (IInspectable *)iface, status );
            handler->lpVtbl->Release( handler );
            storage_async_Release( iface );
            return S_OK;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_get_Completed( IGenericAsyncOp *iface, IGenericAsyncCompletedHandler **handler )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr = S_OK;

    if (!handler) return E_INVALIDARG;
    *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_put_Progress( IGenericAsyncOp *iface, IUnknown *handler )
{
    struct storage_async *impl = impl_from_main( iface );
    IUnknown *old = NULL;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        old = impl->progress_handler;
        impl->progress_handler = handler;
        if (handler) IUnknown_AddRef( handler );
    }
    LeaveCriticalSection( &impl->cs );

    if (old) IUnknown_Release( old );
    return hr;
}

static HRESULT WINAPI storage_async_get_Progress( IGenericAsyncOp *iface, IUnknown **handler )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr = S_OK;

    if (!handler) return E_INVALIDARG;
    *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->progress_handler)
    {
        *handler = impl->progress_handler;
        IUnknown_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_action_GetResults( IGenericAsyncOp *iface )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
        hr = impl->hr;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_iface_GetResults( IGenericAsyncOp *iface, IUnknown **result )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        hr = impl->hr;
        if (SUCCEEDED(hr) && impl->res_iface)
        {
            *result = impl->res_iface;
            IUnknown_AddRef( *result );
        }
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_hstring_GetResults( IGenericAsyncOp *iface, HSTRING *result )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        hr = impl->hr;
        if (SUCCEEDED(hr) && impl->res_hstring)
            hr = WindowsDuplicateString( impl->res_hstring, result );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_uint32_GetResults( IGenericAsyncOp *iface, UINT32 *result )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = 0;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        hr = impl->hr;
        if (SUCCEEDED(hr))
            *result = impl->res_uint32;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_bool_GetResults( IGenericAsyncOp *iface, boolean *result )
{
    struct storage_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = FALSE;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        hr = impl->hr;
        if (SUCCEEDED(hr))
            *result = impl->res_bool;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IGenericAsyncOpVtbl async_action_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_action_GetResults,
    NULL,
    NULL,
};

static const IGenericAsyncOpVtbl async_op_iface_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_iface_GetResults,
    NULL,
    NULL,
};

static const IGenericAsyncOpVtbl async_op_hstring_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_hstring_GetResults,
    NULL,
    NULL,
};

static const IGenericAsyncOpVtbl async_op_uint32_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_uint32_GetResults,
    NULL,
    NULL,
};

static const IGenericAsyncOpVtbl async_op_bool_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_bool_GetResults,
    NULL,
    NULL,
};

static const IGenericAsyncOpVtbl async_prog_iface_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Progress,
    storage_async_get_Progress,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_iface_GetResults,
};

static const IGenericAsyncOpVtbl async_prog_uint32_vtbl =
{
    storage_async_QueryInterface,
    storage_async_AddRef,
    storage_async_Release,
    storage_async_GetIids,
    storage_async_GetRuntimeClassName,
    storage_async_GetTrustLevel,
    storage_async_put_Progress,
    storage_async_get_Progress,
    storage_async_put_Completed,
    storage_async_get_Completed,
    storage_async_uint32_GetResults,
};

DEFINE_IINSPECTABLE( storage_async_info, IAsyncInfo, struct storage_async, main_iface )

static HRESULT WINAPI storage_async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct storage_async *impl = storage_async_info_impl_from( iface );
    HRESULT hr = S_OK;

    if (!id) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    *id = impl->id;
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct storage_async *impl = storage_async_info_impl_from( iface );
    HRESULT hr = S_OK;

    if (!status) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    *status = impl->status;
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct storage_async *impl = storage_async_info_impl_from( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else
        *error_code = impl->hr;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_info_Cancel( IAsyncInfo *iface )
{
    struct storage_async *impl = storage_async_info_impl_from( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI storage_async_info_Close( IAsyncInfo *iface )
{
    struct storage_async *impl = storage_async_info_impl_from( iface );
    IUnknown *rel_iface = NULL, *rel_prog = NULL;
    HSTRING rel_hstr = NULL;

    EnterCriticalSection( &impl->cs );
    impl->status = ASYNC_STATUS_CLOSED;
    storage_async_clear_locked( impl, &rel_iface, &rel_hstr, &rel_prog );
    LeaveCriticalSection( &impl->cs );

    if (rel_iface) IUnknown_Release( rel_iface );
    if (rel_hstr) WindowsDeleteString( rel_hstr );
    if (rel_prog) IUnknown_Release( rel_prog );
    return S_OK;
}

static const struct IAsyncInfoVtbl storage_async_info_vtbl =
{
    storage_async_info_QueryInterface,
    storage_async_info_AddRef,
    storage_async_info_Release,
    storage_async_info_GetIids,
    storage_async_info_GetRuntimeClassName,
    storage_async_info_GetTrustLevel,
    storage_async_info_get_Id,
    storage_async_info_get_Status,
    storage_async_info_get_ErrorCode,
    storage_async_info_Cancel,
    storage_async_info_Close,
};

static struct storage_async *storage_async_alloc( enum storage_async_kind kind, const IGenericAsyncOpVtbl *vtbl,
        const IID *op_iid, const WCHAR *class_name, HRESULT hr )
{
    struct storage_async *impl;
    UINT32 id;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->main_iface.lpVtbl = vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &storage_async_info_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    id = (UINT32)InterlockedIncrement( &next_async_id );
    if (!id) id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->id = id;
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;

    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": storage_async.cs" );
    return impl;
}

HRESULT storage_async_action_create( HRESULT hr, IAsyncAction **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_ACTION, &async_action_vtbl, &IID_IAsyncAction,
            L"Windows.Foundation.IAsyncAction", hr )))
        return E_OUTOFMEMORY;

    *out = (IAsyncAction *)&impl->main_iface;
    return S_OK;
}

HRESULT storage_async_op_iface_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        IUnknown *result, void **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_OP_IFACE, &async_op_iface_vtbl, op_iid, class_name, hr )))
        return E_OUTOFMEMORY;

    if (SUCCEEDED(hr) && result)
    {
        impl->res_iface = result;
        IUnknown_AddRef( result );
    }

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT storage_async_op_hstring_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        HSTRING result_take, void **out )
{
    struct storage_async *impl;

    if (!out)
    {
        if (result_take) WindowsDeleteString( result_take );
        return E_POINTER;
    }
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_OP_HSTRING, &async_op_hstring_vtbl, op_iid, class_name, hr )))
    {
        if (result_take) WindowsDeleteString( result_take );
        return E_OUTOFMEMORY;
    }

    if (SUCCEEDED(hr))
        impl->res_hstring = result_take;
    else if (result_take)
        WindowsDeleteString( result_take );

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT storage_async_op_uint32_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        UINT32 result, void **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_OP_UINT32, &async_op_uint32_vtbl, op_iid, class_name, hr )))
        return E_OUTOFMEMORY;

    if (SUCCEEDED(hr))
        impl->res_uint32 = result;

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT storage_async_op_bool_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        boolean result, void **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_OP_BOOL, &async_op_bool_vtbl, op_iid, class_name, hr )))
        return E_OUTOFMEMORY;

    if (SUCCEEDED(hr))
        impl->res_bool = result;

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT storage_async_progress_iface_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        IUnknown *result, void **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_PROG_IFACE, &async_prog_iface_vtbl, op_iid, class_name, hr )))
        return E_OUTOFMEMORY;

    if (SUCCEEDED(hr) && result)
    {
        impl->res_iface = result;
        IUnknown_AddRef( result );
    }

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT storage_async_progress_uint32_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr,
        UINT32 result, void **out )
{
    struct storage_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = storage_async_alloc( ASYNC_KIND_PROG_UINT32, &async_prog_uint32_vtbl, op_iid, class_name, hr )))
        return E_OUTOFMEMORY;

    if (SUCCEEDED(hr))
        impl->res_uint32 = result;

    *out = &impl->main_iface;
    return S_OK;
}
