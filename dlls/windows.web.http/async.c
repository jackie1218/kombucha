/* WinRT Windows.Web.Http AsyncOperationWithProgress Implementation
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

static LONG next_async_id = 0;

typedef struct IGenericCompletedHandler IGenericCompletedHandler;
typedef struct IGenericCompletedHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericCompletedHandler *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericCompletedHandler *iface );
    ULONG (WINAPI *Release)( IGenericCompletedHandler *iface );
    HRESULT (WINAPI *Invoke)( IGenericCompletedHandler *iface, IInspectable *async_info, AsyncStatus status );
} IGenericCompletedHandlerVtbl;
struct IGenericCompletedHandler { const IGenericCompletedHandlerVtbl *lpVtbl; };

typedef struct IGenericHttpProgressHandler IGenericHttpProgressHandler;
typedef struct IGenericHttpProgressHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericHttpProgressHandler *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericHttpProgressHandler *iface );
    ULONG (WINAPI *Release)( IGenericHttpProgressHandler *iface );
    HRESULT (WINAPI *Invoke)( IGenericHttpProgressHandler *iface, IInspectable *async_info, HttpProgress progress );
} IGenericHttpProgressHandlerVtbl;
struct IGenericHttpProgressHandler { const IGenericHttpProgressHandlerVtbl *lpVtbl; };

typedef struct IGenericUint64ProgressHandler IGenericUint64ProgressHandler;
typedef struct IGenericUint64ProgressHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericUint64ProgressHandler *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericUint64ProgressHandler *iface );
    ULONG (WINAPI *Release)( IGenericUint64ProgressHandler *iface );
    HRESULT (WINAPI *Invoke)( IGenericUint64ProgressHandler *iface, IInspectable *async_info, UINT64 progress );
} IGenericUint64ProgressHandlerVtbl;
struct IGenericUint64ProgressHandler { const IGenericUint64ProgressHandlerVtbl *lpVtbl; };

typedef struct IGenericAsyncProgOp IGenericAsyncProgOp;
typedef struct IGenericAsyncProgOpVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncProgOp *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericAsyncProgOp *iface );
    ULONG (WINAPI *Release)( IGenericAsyncProgOp *iface );
    HRESULT (WINAPI *GetIids)( IGenericAsyncProgOp *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericAsyncProgOp *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericAsyncProgOp *iface, TrustLevel *level );
    HRESULT (WINAPI *put_Progress)( IGenericAsyncProgOp *iface, IUnknown *handler );
    HRESULT (WINAPI *get_Progress)( IGenericAsyncProgOp *iface, IUnknown **handler );
    HRESULT (WINAPI *put_Completed)( IGenericAsyncProgOp *iface, IGenericCompletedHandler *handler );
    HRESULT (WINAPI *get_Completed)( IGenericAsyncProgOp *iface, IGenericCompletedHandler **handler );
    void *GetResults;
} IGenericAsyncProgOpVtbl;
struct IGenericAsyncProgOp { const IGenericAsyncProgOpVtbl *lpVtbl; };

struct http_async
{
    IGenericAsyncProgOp main_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;

    IID op_iid;
    const WCHAR *class_name;
    UINT32 id;
    enum http_async_result_kind res_kind;
    enum http_async_progress_kind prog_kind;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL closed;
    BOOL cancel_requested;
    BOOL handler_set;
    BOOL handler_invoked;
    HRESULT hr;

    IGenericCompletedHandler *completed_handler;
    IUnknown *progress_handler;

    IUnknown *res_iface;
    HSTRING res_hstring;
    UINT64 res_uint64;

    http_async_work_fn work_fn;
    http_async_cancel_fn cancel_fn;
    http_async_free_ctx_fn free_ctx_fn;
    void *ctx;
};

static inline struct http_async *impl_from_main( IGenericAsyncProgOp *iface )
{
    return CONTAINING_RECORD( iface, struct http_async, main_iface );
}

static HRESULT WINAPI http_async_QueryInterface( IGenericAsyncProgOp *iface, REFIID iid, void **out )
{
    struct http_async *impl = impl_from_main( iface );

    if (!out) return E_POINTER;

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
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );

    if (!IsEqualGUID( iid, &IID_IReferenceTracker_http ))
        TRACE( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_async_AddRef( IGenericAsyncProgOp *iface )
{
    struct http_async *impl = impl_from_main( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI http_async_Release( IGenericAsyncProgOp *iface )
{
    struct http_async *impl = impl_from_main( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->res_iface) IUnknown_Release( impl->res_iface );
        if (impl->res_hstring) WindowsDeleteString( impl->res_hstring );
        if (impl->completed_handler) impl->completed_handler->lpVtbl->Release( impl->completed_handler );
        if (impl->progress_handler) IUnknown_Release( impl->progress_handler );
        if (impl->free_ctx_fn && impl->ctx) impl->free_ctx_fn( impl->ctx );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_async_GetIids( IGenericAsyncProgOp *iface, ULONG *count, IID **iids )
{
    struct http_async *impl = impl_from_main( iface );
    const IID list[] = { impl->op_iid, IID_IAsyncInfo };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_async_GetRuntimeClassName( IGenericAsyncProgOp *iface, HSTRING *name )
{
    struct http_async *impl = impl_from_main( iface );
    return http_make_hstring( impl->class_name, name );
}

static HRESULT WINAPI http_async_GetTrustLevel( IGenericAsyncProgOp *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_async_put_Progress( IGenericAsyncProgOp *iface, IUnknown *handler )
{
    struct http_async *impl = impl_from_main( iface );
    IUnknown *old = NULL;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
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

static HRESULT WINAPI http_async_get_Progress( IGenericAsyncProgOp *iface, IUnknown **handler )
{
    struct http_async *impl = impl_from_main( iface );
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

static HRESULT WINAPI http_async_put_Completed( IGenericAsyncProgOp *iface, IGenericCompletedHandler *handler )
{
    struct http_async *impl = impl_from_main( iface );
    AsyncStatus status = Started;
    BOOL invoke_now = FALSE;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->handler_set)
        hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->handler_set = TRUE;
        if (impl->status != Started)
        {
            status = impl->status;
            impl->handler_invoked = TRUE;
            if (handler)
            {
                handler->lpVtbl->AddRef( handler );
                invoke_now = TRUE;
            }
        }
        else if (handler)
        {
            impl->completed_handler = handler;
            handler->lpVtbl->AddRef( handler );
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        http_async_AddRef( iface );
        handler->lpVtbl->Invoke( handler, (IInspectable *)iface, status );
        handler->lpVtbl->Release( handler );
        http_async_Release( iface );
    }
    return hr;
}

static HRESULT WINAPI http_async_get_Completed( IGenericAsyncProgOp *iface, IGenericCompletedHandler **handler )
{
    struct http_async *impl = impl_from_main( iface );
    HRESULT hr = S_OK;

    if (!handler) return E_POINTER;
    *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->completed_handler)
    {
        *handler = impl->completed_handler;
        (*handler)->lpVtbl->AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI http_async_get_results_iface( IGenericAsyncProgOp *iface, IUnknown **res )
{
    struct http_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!res) return E_POINTER;
    *res = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed || impl->status == Started)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Canceled)
        hr = E_ABORT;
    else if (impl->status == Error)
        hr = FAILED(impl->hr) ? impl->hr : E_FAIL;
    else
    {
        hr = S_OK;
        *res = impl->res_iface;
        if (*res) IUnknown_AddRef( *res );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI http_async_get_results_hstring( IGenericAsyncProgOp *iface, HSTRING *res )
{
    struct http_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!res) return E_POINTER;
    *res = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed || impl->status == Started)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Canceled)
        hr = E_ABORT;
    else if (impl->status == Error)
        hr = FAILED(impl->hr) ? impl->hr : E_FAIL;
    else
        hr = WindowsDuplicateString( impl->res_hstring, res );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI http_async_get_results_uint64( IGenericAsyncProgOp *iface, UINT64 *res )
{
    struct http_async *impl = impl_from_main( iface );
    HRESULT hr;

    if (!res) return E_POINTER;
    *res = 0;

    EnterCriticalSection( &impl->cs );
    if (impl->closed || impl->status == Started)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Canceled)
        hr = E_ABORT;
    else if (impl->status == Error)
        hr = FAILED(impl->hr) ? impl->hr : E_FAIL;
    else
    {
        hr = S_OK;
        *res = impl->res_uint64;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IGenericAsyncProgOpVtbl http_async_iface_vtbl =
{
    http_async_QueryInterface,
    http_async_AddRef,
    http_async_Release,
    http_async_GetIids,
    http_async_GetRuntimeClassName,
    http_async_GetTrustLevel,
    http_async_put_Progress,
    http_async_get_Progress,
    http_async_put_Completed,
    http_async_get_Completed,
    (void *)http_async_get_results_iface,
};

static const IGenericAsyncProgOpVtbl http_async_hstring_vtbl =
{
    http_async_QueryInterface,
    http_async_AddRef,
    http_async_Release,
    http_async_GetIids,
    http_async_GetRuntimeClassName,
    http_async_GetTrustLevel,
    http_async_put_Progress,
    http_async_get_Progress,
    http_async_put_Completed,
    http_async_get_Completed,
    (void *)http_async_get_results_hstring,
};

static const IGenericAsyncProgOpVtbl http_async_uint64_vtbl =
{
    http_async_QueryInterface,
    http_async_AddRef,
    http_async_Release,
    http_async_GetIids,
    http_async_GetRuntimeClassName,
    http_async_GetTrustLevel,
    http_async_put_Progress,
    http_async_get_Progress,
    http_async_put_Completed,
    http_async_get_Completed,
    (void *)http_async_get_results_uint64,
};

DEFINE_IINSPECTABLE( async_info, IAsyncInfo, struct http_async, main_iface )

static HRESULT WINAPI async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct http_async *impl = impl_from_IAsyncInfo( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct http_async *impl = impl_from_IAsyncInfo( iface );
    if (!status) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct http_async *impl = impl_from_IAsyncInfo( iface );
    if (!error_code) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *error_code = impl->hr;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI async_info_Cancel( IAsyncInfo *iface )
{
    struct http_async *impl = impl_from_IAsyncInfo( iface );
    http_async_cancel_fn cancel_fn = NULL;
    void *ctx = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started && !impl->cancel_requested)
    {
        impl->cancel_requested = TRUE;
        cancel_fn = impl->cancel_fn;
        ctx = impl->ctx;
    }
    LeaveCriticalSection( &impl->cs );

    if (cancel_fn) cancel_fn( ctx );
    return S_OK;
}

static HRESULT WINAPI async_info_Close( IAsyncInfo *iface )
{
    struct http_async *impl = impl_from_IAsyncInfo( iface );
    IUnknown *rel_iface = NULL, *rel_prog = NULL;
    IGenericCompletedHandler *rel_comp = NULL;
    HSTRING rel_hstr = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_STATE_CHANGE;
    }
    impl->closed = TRUE;
    rel_iface = impl->res_iface;
    impl->res_iface = NULL;
    rel_hstr = impl->res_hstring;
    impl->res_hstring = NULL;
    rel_prog = impl->progress_handler;
    impl->progress_handler = NULL;
    rel_comp = impl->completed_handler;
    impl->completed_handler = NULL;
    LeaveCriticalSection( &impl->cs );

    if (rel_iface) IUnknown_Release( rel_iface );
    if (rel_hstr) WindowsDeleteString( rel_hstr );
    if (rel_prog) IUnknown_Release( rel_prog );
    if (rel_comp) rel_comp->lpVtbl->Release( rel_comp );
    return S_OK;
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

static struct http_async *http_async_alloc( REFIID op_iid, const WCHAR *class_name,
        enum http_async_result_kind res_kind, enum http_async_progress_kind prog_kind )
{
    struct http_async *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return NULL;

    if (res_kind == HTTP_ASYNC_RES_IFACE)
        impl->main_iface.lpVtbl = &http_async_iface_vtbl;
    else if (res_kind == HTTP_ASYNC_RES_HSTRING)
        impl->main_iface.lpVtbl = &http_async_hstring_vtbl;
    else
        impl->main_iface.lpVtbl = &http_async_uint64_vtbl;

    impl->IAsyncInfo_iface.lpVtbl = &async_info_vtbl;
    impl->ref = 1;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->res_kind = res_kind;
    impl->prog_kind = prog_kind;
    impl->status = Started;
    InitializeCriticalSection( &impl->cs );
    return impl;
}

static void http_async_finish( struct http_async *impl, HRESULT hr, IUnknown *res_iface,
        HSTRING res_hstr, UINT64 res_uint64 )
{
    IGenericCompletedHandler *handler = NULL;
    AsyncStatus status;

    EnterCriticalSection( &impl->cs );
    if (impl->status != Started)
    {
        LeaveCriticalSection( &impl->cs );
        if (res_iface) IUnknown_Release( res_iface );
        if (res_hstr) WindowsDeleteString( res_hstr );
        return;
    }

    if (impl->cancel_requested)
    {
        impl->status = Canceled;
        impl->hr = E_ABORT;
        if (res_iface) IUnknown_Release( res_iface );
        if (res_hstr) WindowsDeleteString( res_hstr );
    }
    else if (FAILED(hr))
    {
        impl->status = Error;
        impl->hr = hr;
        if (res_iface) IUnknown_Release( res_iface );
        if (res_hstr) WindowsDeleteString( res_hstr );
    }
    else
    {
        impl->status = Completed;
        impl->hr = S_OK;
        impl->res_iface = res_iface;
        impl->res_hstring = res_hstr;
        impl->res_uint64 = res_uint64;
    }

    status = impl->status;
    if (impl->completed_handler && !impl->handler_invoked)
    {
        impl->handler_invoked = TRUE;
        handler = impl->completed_handler;
        impl->completed_handler = NULL;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        handler->lpVtbl->Invoke( handler, (IInspectable *)&impl->main_iface, status );
        handler->lpVtbl->Release( handler );
    }
}

void http_async_complete_iface( struct http_async *op, HRESULT hr, IUnknown *res )
{
    if (res) IUnknown_AddRef( res );
    http_async_finish( op, hr, res, NULL, 0 );
}

void http_async_complete_hstring( struct http_async *op, HRESULT hr, HSTRING res )
{
    HSTRING dup = NULL;
    if (SUCCEEDED(hr) && res) WindowsDuplicateString( res, &dup );
    http_async_finish( op, hr, NULL, dup, 0 );
}

void http_async_complete_uint64( struct http_async *op, HRESULT hr, UINT64 res )
{
    http_async_finish( op, hr, NULL, NULL, res );
}

BOOL http_async_is_canceled( struct http_async *op )
{
    BOOL canceled;
    EnterCriticalSection( &op->cs );
    canceled = op->cancel_requested;
    LeaveCriticalSection( &op->cs );
    return canceled;
}

void http_async_report_http_progress( struct http_async *op, const HttpProgress *progress )
{
    IGenericHttpProgressHandler *handler = NULL;

    EnterCriticalSection( &op->cs );
    if (op->status == Started && op->progress_handler)
    {
        handler = (IGenericHttpProgressHandler *)op->progress_handler;
        handler->lpVtbl->AddRef( handler );
    }
    LeaveCriticalSection( &op->cs );

    if (handler)
    {
        handler->lpVtbl->Invoke( handler, (IInspectable *)&op->main_iface, *progress );
        handler->lpVtbl->Release( handler );
    }
}

void http_async_report_uint64_progress( struct http_async *op, UINT64 progress )
{
    IGenericUint64ProgressHandler *handler = NULL;

    EnterCriticalSection( &op->cs );
    if (op->status == Started && op->progress_handler)
    {
        handler = (IGenericUint64ProgressHandler *)op->progress_handler;
        handler->lpVtbl->AddRef( handler );
    }
    LeaveCriticalSection( &op->cs );

    if (handler)
    {
        handler->lpVtbl->Invoke( handler, (IInspectable *)&op->main_iface, progress );
        handler->lpVtbl->Release( handler );
    }
}

static DWORD WINAPI http_async_worker( void *param )
{
    struct http_async *impl = param;
    HRESULT co_hr = CoInitializeEx( NULL, COINIT_MULTITHREADED );

    impl->work_fn( impl, impl->ctx );

    /* Safety net if work_fn forgot to complete */
    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
    {
        LeaveCriticalSection( &impl->cs );
        http_async_finish( impl, E_FAIL, NULL, NULL, 0 );
    }
    else
        LeaveCriticalSection( &impl->cs );

    if (SUCCEEDED(co_hr)) CoUninitialize();
    http_async_Release( &impl->main_iface );
    return 0;
}

HRESULT http_async_start( REFIID op_iid, const WCHAR *class_name,
        enum http_async_result_kind res_kind, enum http_async_progress_kind prog_kind,
        http_async_work_fn work_fn, http_async_cancel_fn cancel_fn,
        http_async_free_ctx_fn free_ctx_fn, void *ctx, void **out )
{
    struct http_async *impl;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = http_async_alloc( op_iid, class_name, res_kind, prog_kind )))
    {
        if (free_ctx_fn && ctx) free_ctx_fn( ctx );
        return E_OUTOFMEMORY;
    }

    impl->work_fn = work_fn;
    impl->cancel_fn = cancel_fn;
    impl->free_ctx_fn = free_ctx_fn;
    impl->ctx = ctx;

    /* Worker holds a reference until work_fn finishes */
    http_async_AddRef( &impl->main_iface );
    if (!QueueUserWorkItem( http_async_worker, impl, WT_EXECUTELONGFUNCTION ))
    {
        http_async_Release( &impl->main_iface );
        http_async_Release( &impl->main_iface );
        return HRESULT_FROM_WIN32( GetLastError() );
    }

    *out = &impl->main_iface;
    return S_OK;
}

HRESULT http_async_create_completed_iface( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, IUnknown *res, void **out )
{
    struct http_async *impl;
    if (!out) return E_POINTER;
    if (!(impl = http_async_alloc( op_iid, class_name, HTTP_ASYNC_RES_IFACE, prog_kind )))
        return E_OUTOFMEMORY;
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;
    if (SUCCEEDED(hr) && res)
    {
        impl->res_iface = res;
        IUnknown_AddRef( res );
    }
    *out = &impl->main_iface;
    return S_OK;
}

HRESULT http_async_create_completed_hstring( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, HSTRING res, void **out )
{
    struct http_async *impl;
    if (!out) return E_POINTER;
    if (!(impl = http_async_alloc( op_iid, class_name, HTTP_ASYNC_RES_HSTRING, prog_kind )))
        return E_OUTOFMEMORY;
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;
    if (SUCCEEDED(hr) && res)
        WindowsDuplicateString( res, &impl->res_hstring );
    *out = &impl->main_iface;
    return S_OK;
}

HRESULT http_async_create_completed_uint64( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, UINT64 res, void **out )
{
    struct http_async *impl;
    if (!out) return E_POINTER;
    if (!(impl = http_async_alloc( op_iid, class_name, HTTP_ASYNC_RES_UINT64, prog_kind )))
        return E_OUTOFMEMORY;
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;
    impl->res_uint64 = res;
    *out = &impl->main_iface;
    return S_OK;
}
