/* WinRT Windows.Networking.BackgroundTransfer Async & Collection Helpers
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

static LONG bg_next_async_id = 0;

typedef struct IGenericCompletedHandler IGenericCompletedHandler;
typedef struct IGenericCompletedHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericCompletedHandler *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericCompletedHandler * );
    ULONG (WINAPI *Release)( IGenericCompletedHandler * );
    HRESULT (WINAPI *Invoke)( IGenericCompletedHandler *, IInspectable *, AsyncStatus );
} IGenericCompletedHandlerVtbl;
struct IGenericCompletedHandler { const IGenericCompletedHandlerVtbl *lpVtbl; };

typedef struct IGenericIfaceProgHandler IGenericIfaceProgHandler;
typedef struct IGenericIfaceProgHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericIfaceProgHandler *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericIfaceProgHandler * );
    ULONG (WINAPI *Release)( IGenericIfaceProgHandler * );
    HRESULT (WINAPI *Invoke)( IGenericIfaceProgHandler *, IInspectable *, IInspectable * );
} IGenericIfaceProgHandlerVtbl;
struct IGenericIfaceProgHandler { const IGenericIfaceProgHandlerVtbl *lpVtbl; };

/* ======================== IAsyncOperation<T> (completed) ======================== */

typedef struct IGenericAsyncOp IGenericAsyncOp;
typedef struct IGenericAsyncOpVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncOp *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericAsyncOp * );
    ULONG (WINAPI *Release)( IGenericAsyncOp * );
    HRESULT (WINAPI *GetIids)( IGenericAsyncOp *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericAsyncOp *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericAsyncOp *, TrustLevel * );
    HRESULT (WINAPI *put_Completed)( IGenericAsyncOp *, IGenericCompletedHandler * );
    HRESULT (WINAPI *get_Completed)( IGenericAsyncOp *, IGenericCompletedHandler ** );
    HRESULT (WINAPI *GetResults)( IGenericAsyncOp *, IUnknown ** );
} IGenericAsyncOpVtbl;
struct IGenericAsyncOp { const IGenericAsyncOpVtbl *lpVtbl; };

struct bg_async_op
{
    IGenericAsyncOp main_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    IID op_iid;
    const WCHAR *class_name;
    UINT32 id;
    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    HRESULT hr;
    IUnknown *res;
};

static inline struct bg_async_op *impl_from_bg_op( IGenericAsyncOp *i )
{ return CONTAINING_RECORD( i, struct bg_async_op, main_iface ); }

static HRESULT WINAPI bg_op_QI( IGenericAsyncOp *iface, REFIID iid, void **out )
{
    struct bg_async_op *impl = impl_from_bg_op( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->op_iid ))
    { *out = &impl->main_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    { *out = &impl->IAsyncInfo_iface; IAsyncInfo_AddRef( &impl->IAsyncInfo_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bg_op_AddRef( IGenericAsyncOp *i ) { return InterlockedIncrement( &impl_from_bg_op( i )->ref ); }
static ULONG WINAPI bg_op_Release( IGenericAsyncOp *i )
{
    struct bg_async_op *impl = impl_from_bg_op( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->res) IUnknown_Release( impl->res );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bg_op_GetIids( IGenericAsyncOp *i, ULONG *c, IID **id )
{ const IID list[] = { impl_from_bg_op( i )->op_iid, IID_IAsyncInfo }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bg_op_GetRuntimeClassName( IGenericAsyncOp *i, HSTRING *n )
{ return bg_make_hstring( impl_from_bg_op( i )->class_name, n ); }
static HRESULT WINAPI bg_op_GetTrustLevel( IGenericAsyncOp *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bg_op_put_Completed( IGenericAsyncOp *iface, IGenericCompletedHandler *handler )
{
    struct bg_async_op *impl = impl_from_bg_op( iface );
    AsyncStatus st;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    st = impl->status;
    LeaveCriticalSection( &impl->cs );
    if (handler)
    {
        handler->lpVtbl->AddRef( handler );
        bg_op_AddRef( iface );
        handler->lpVtbl->Invoke( handler, (IInspectable *)iface, st );
        handler->lpVtbl->Release( handler );
        bg_op_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI bg_op_get_Completed( IGenericAsyncOp *iface, IGenericCompletedHandler **handler )
{
    if (!handler) return E_POINTER;
    *handler = NULL;
    return S_OK;
}
static HRESULT WINAPI bg_op_GetResults( IGenericAsyncOp *iface, IUnknown **res )
{
    struct bg_async_op *impl = impl_from_bg_op( iface );
    HRESULT hr;
    if (!res) return E_POINTER;
    *res = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (FAILED(impl->hr)) hr = impl->hr;
    else { hr = S_OK; *res = impl->res; if (*res) IUnknown_AddRef( *res ); }
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static const IGenericAsyncOpVtbl bg_op_vtbl =
{ bg_op_QI, bg_op_AddRef, bg_op_Release, bg_op_GetIids, bg_op_GetRuntimeClassName, bg_op_GetTrustLevel, bg_op_put_Completed, bg_op_get_Completed, bg_op_GetResults };

DEFINE_IINSPECTABLE_( bg_op_info, IAsyncInfo, struct bg_async_op, impl_from_bg_op_info, IAsyncInfo_iface, &impl->main_iface )
static HRESULT WINAPI bg_op_info_get_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_bg_op_info( i )->id; return S_OK; }
static HRESULT WINAPI bg_op_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = impl_from_bg_op_info( i )->status; return S_OK; }
static HRESULT WINAPI bg_op_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { *e = impl_from_bg_op_info( i )->hr; return S_OK; }
static HRESULT WINAPI bg_op_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI bg_op_info_Close( IAsyncInfo *i )
{
    struct bg_async_op *impl = impl_from_bg_op_info( i );
    IUnknown *rel = NULL;
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE; rel = impl->res; impl->res = NULL;
    LeaveCriticalSection( &impl->cs );
    if (rel) IUnknown_Release( rel );
    return S_OK;
}
static const IAsyncInfoVtbl bg_op_info_vtbl =
{ bg_op_info_QueryInterface, bg_op_info_AddRef, bg_op_info_Release, bg_op_info_GetIids, bg_op_info_GetRuntimeClassName, bg_op_info_GetTrustLevel, bg_op_info_get_Id, bg_op_info_get_Status, bg_op_info_get_ErrorCode, bg_op_info_Cancel, bg_op_info_Close };

HRESULT bg_async_op_completed_iface( REFIID op_iid, const WCHAR *class_name,
        HRESULT hr, IUnknown *res, void **out )
{
    struct bg_async_op *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->main_iface.lpVtbl = &bg_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &bg_op_info_vtbl;
    impl->ref = 1;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    impl->id = (UINT32)InterlockedIncrement( &bg_next_async_id );
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;
    if (SUCCEEDED(hr) && res) { impl->res = res; IUnknown_AddRef( res ); }
    InitializeCriticalSection( &impl->cs );
    *out = &impl->main_iface;
    return S_OK;
}

/* ======================== IAsyncOperationWithProgress<T, T> (worker thread) ======================== */

typedef struct IGenericAsyncProg IGenericAsyncProg;
typedef struct IGenericAsyncProgVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncProg *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( IGenericAsyncProg * );
    ULONG (WINAPI *Release)( IGenericAsyncProg * );
    HRESULT (WINAPI *GetIids)( IGenericAsyncProg *, ULONG *, IID ** );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericAsyncProg *, HSTRING * );
    HRESULT (WINAPI *GetTrustLevel)( IGenericAsyncProg *, TrustLevel * );
    HRESULT (WINAPI *put_Progress)( IGenericAsyncProg *, IGenericIfaceProgHandler * );
    HRESULT (WINAPI *get_Progress)( IGenericAsyncProg *, IGenericIfaceProgHandler ** );
    HRESULT (WINAPI *put_Completed)( IGenericAsyncProg *, IGenericCompletedHandler * );
    HRESULT (WINAPI *get_Completed)( IGenericAsyncProg *, IGenericCompletedHandler ** );
    HRESULT (WINAPI *GetResults)( IGenericAsyncProg *, IUnknown ** );
} IGenericAsyncProgVtbl;
struct IGenericAsyncProg { const IGenericAsyncProgVtbl *lpVtbl; };

struct bg_async_prog
{
    IGenericAsyncProg main_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    IID op_iid;
    const WCHAR *class_name;
    UINT32 id;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL closed;
    BOOL cancel_requested;
    BOOL handler_set;
    BOOL handler_invoked;
    HRESULT hr;
    IUnknown *res;
    IGenericCompletedHandler *completed_handler;
    IGenericIfaceProgHandler *progress_handler;

    bg_async_work_fn work_fn;
    bg_async_cancel_fn cancel_fn;
    bg_async_free_ctx_fn free_ctx_fn;
    void *ctx;
};

static inline struct bg_async_prog *impl_from_bg_prog( IGenericAsyncProg *i )
{ return CONTAINING_RECORD( i, struct bg_async_prog, main_iface ); }

static HRESULT WINAPI bg_prog_QI( IGenericAsyncProg *iface, REFIID iid, void **out )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &impl->op_iid ))
    { *out = &impl->main_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    { *out = &impl->IAsyncInfo_iface; IAsyncInfo_AddRef( &impl->IAsyncInfo_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->main_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bg_prog_AddRef( IGenericAsyncProg *i ) { return InterlockedIncrement( &impl_from_bg_prog( i )->ref ); }
static ULONG WINAPI bg_prog_Release( IGenericAsyncProg *i )
{
    struct bg_async_prog *impl = impl_from_bg_prog( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->res) IUnknown_Release( impl->res );
        if (impl->completed_handler) impl->completed_handler->lpVtbl->Release( impl->completed_handler );
        if (impl->progress_handler) impl->progress_handler->lpVtbl->Release( impl->progress_handler );
        if (impl->free_ctx_fn && impl->ctx) impl->free_ctx_fn( impl->ctx );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bg_prog_GetIids( IGenericAsyncProg *i, ULONG *c, IID **id )
{ const IID list[] = { impl_from_bg_prog( i )->op_iid, IID_IAsyncInfo }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bg_prog_GetRuntimeClassName( IGenericAsyncProg *i, HSTRING *n )
{ return bg_make_hstring( impl_from_bg_prog( i )->class_name, n ); }
static HRESULT WINAPI bg_prog_GetTrustLevel( IGenericAsyncProg *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bg_prog_put_Progress( IGenericAsyncProg *iface, IGenericIfaceProgHandler *handler )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    IGenericIfaceProgHandler *old = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_METHOD_CALL; }
    old = impl->progress_handler;
    impl->progress_handler = handler;
    if (handler) handler->lpVtbl->AddRef( handler );
    LeaveCriticalSection( &impl->cs );
    if (old) old->lpVtbl->Release( old );
    return S_OK;
}
static HRESULT WINAPI bg_prog_get_Progress( IGenericAsyncProg *iface, IGenericIfaceProgHandler **handler )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_METHOD_CALL; }
    *handler = impl->progress_handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bg_prog_put_Completed( IGenericAsyncProg *iface, IGenericCompletedHandler *handler )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    AsyncStatus st = Started;
    BOOL invoke_now = FALSE;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    if (impl->status != Started)
    {
        st = impl->status;
        impl->handler_invoked = TRUE;
        if (handler) { handler->lpVtbl->AddRef( handler ); invoke_now = TRUE; }
    }
    else if (handler)
    {
        impl->completed_handler = handler;
        handler->lpVtbl->AddRef( handler );
    }
    LeaveCriticalSection( &impl->cs );
    if (invoke_now)
    {
        bg_prog_AddRef( iface );
        handler->lpVtbl->Invoke( handler, (IInspectable *)iface, st );
        handler->lpVtbl->Release( handler );
        bg_prog_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI bg_prog_get_Completed( IGenericAsyncProg *iface, IGenericCompletedHandler **handler )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_METHOD_CALL; }
    *handler = impl->completed_handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bg_prog_GetResults( IGenericAsyncProg *iface, IUnknown **res )
{
    struct bg_async_prog *impl = impl_from_bg_prog( iface );
    HRESULT hr;
    if (!res) return E_POINTER;
    *res = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed || impl->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Canceled) hr = E_ABORT;
    else if (impl->status == Error) hr = FAILED(impl->hr) ? impl->hr : E_FAIL;
    else { hr = S_OK; *res = impl->res; if (*res) IUnknown_AddRef( *res ); }
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static const IGenericAsyncProgVtbl bg_prog_vtbl =
{
    bg_prog_QI, bg_prog_AddRef, bg_prog_Release, bg_prog_GetIids, bg_prog_GetRuntimeClassName, bg_prog_GetTrustLevel,
    bg_prog_put_Progress, bg_prog_get_Progress, bg_prog_put_Completed, bg_prog_get_Completed, bg_prog_GetResults,
};

DEFINE_IINSPECTABLE_( bg_prog_info, IAsyncInfo, struct bg_async_prog, impl_from_bg_prog_info, IAsyncInfo_iface, &impl->main_iface )
static HRESULT WINAPI bg_prog_info_get_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_bg_prog_info( i )->id; return S_OK; }
static HRESULT WINAPI bg_prog_info_get_Status( IAsyncInfo *i, AsyncStatus *s )
{
    struct bg_async_prog *impl = impl_from_bg_prog_info( i );
    EnterCriticalSection( &impl->cs ); *s = impl->status; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bg_prog_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e )
{
    struct bg_async_prog *impl = impl_from_bg_prog_info( i );
    EnterCriticalSection( &impl->cs ); *e = impl->hr; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bg_prog_info_Cancel( IAsyncInfo *i )
{
    struct bg_async_prog *impl = impl_from_bg_prog_info( i );
    bg_async_cancel_fn fn = NULL;
    void *ctx = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->status == Started && !impl->cancel_requested)
    {
        impl->cancel_requested = TRUE;
        fn = impl->cancel_fn;
        ctx = impl->ctx;
    }
    LeaveCriticalSection( &impl->cs );
    if (fn) fn( ctx );
    return S_OK;
}
static HRESULT WINAPI bg_prog_info_Close( IAsyncInfo *i )
{
    struct bg_async_prog *impl = impl_from_bg_prog_info( i );
    IUnknown *rel = NULL;
    IGenericCompletedHandler *rc = NULL;
    IGenericIfaceProgHandler *rp = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->status == Started) { LeaveCriticalSection( &impl->cs ); return E_ILLEGAL_STATE_CHANGE; }
    impl->closed = TRUE;
    rel = impl->res; impl->res = NULL;
    rc = impl->completed_handler; impl->completed_handler = NULL;
    rp = impl->progress_handler; impl->progress_handler = NULL;
    LeaveCriticalSection( &impl->cs );
    if (rel) IUnknown_Release( rel );
    if (rc) rc->lpVtbl->Release( rc );
    if (rp) rp->lpVtbl->Release( rp );
    return S_OK;
}
static const IAsyncInfoVtbl bg_prog_info_vtbl =
{ bg_prog_info_QueryInterface, bg_prog_info_AddRef, bg_prog_info_Release, bg_prog_info_GetIids, bg_prog_info_GetRuntimeClassName, bg_prog_info_GetTrustLevel, bg_prog_info_get_Id, bg_prog_info_get_Status, bg_prog_info_get_ErrorCode, bg_prog_info_Cancel, bg_prog_info_Close };

BOOL bg_async_prog_is_canceled( struct bg_async_prog *op )
{
    BOOL c;
    EnterCriticalSection( &op->cs ); c = op->cancel_requested; LeaveCriticalSection( &op->cs );
    return c;
}

void bg_async_prog_report_iface( struct bg_async_prog *op, IInspectable *progress_obj )
{
    IGenericIfaceProgHandler *h = NULL;
    EnterCriticalSection( &op->cs );
    if (op->status == Started && op->progress_handler)
    {
        h = op->progress_handler;
        h->lpVtbl->AddRef( h );
    }
    LeaveCriticalSection( &op->cs );
    if (h)
    {
        h->lpVtbl->Invoke( h, (IInspectable *)&op->main_iface, progress_obj );
        h->lpVtbl->Release( h );
    }
}

void bg_async_prog_complete_iface( struct bg_async_prog *op, HRESULT hr, IUnknown *res )
{
    IGenericCompletedHandler *h = NULL;
    AsyncStatus st;

    EnterCriticalSection( &op->cs );
    if (op->status != Started) { LeaveCriticalSection( &op->cs ); return; }
    if (op->cancel_requested) { op->status = Canceled; op->hr = E_ABORT; }
    else if (FAILED(hr)) { op->status = Error; op->hr = hr; }
    else
    {
        op->status = Completed;
        op->hr = S_OK;
        op->res = res;
        if (res) IUnknown_AddRef( res );
    }
    st = op->status;
    if (op->completed_handler && !op->handler_invoked)
    {
        op->handler_invoked = TRUE;
        h = op->completed_handler;
        op->completed_handler = NULL;
    }
    LeaveCriticalSection( &op->cs );

    if (h)
    {
        h->lpVtbl->Invoke( h, (IInspectable *)&op->main_iface, st );
        h->lpVtbl->Release( h );
    }
}

static DWORD WINAPI bg_prog_worker( void *param )
{
    struct bg_async_prog *impl = param;
    HRESULT co_hr = CoInitializeEx( NULL, COINIT_MULTITHREADED );
    impl->work_fn( impl, impl->ctx );
    bg_async_prog_complete_iface( impl, E_FAIL, NULL );
    if (SUCCEEDED(co_hr)) CoUninitialize();
    bg_prog_Release( &impl->main_iface );
    return 0;
}

HRESULT bg_async_prog_start( REFIID op_iid, const WCHAR *class_name,
        bg_async_work_fn work_fn, bg_async_cancel_fn cancel_fn,
        bg_async_free_ctx_fn free_ctx_fn, void *ctx, void **out )
{
    struct bg_async_prog *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        if (free_ctx_fn && ctx) free_ctx_fn( ctx );
        return E_OUTOFMEMORY;
    }
    impl->main_iface.lpVtbl = &bg_prog_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &bg_prog_info_vtbl;
    impl->ref = 1;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    impl->id = (UINT32)InterlockedIncrement( &bg_next_async_id );
    impl->status = Started;
    impl->work_fn = work_fn;
    impl->cancel_fn = cancel_fn;
    impl->free_ctx_fn = free_ctx_fn;
    impl->ctx = ctx;
    InitializeCriticalSection( &impl->cs );

    bg_prog_AddRef( &impl->main_iface );
    if (!QueueUserWorkItem( bg_prog_worker, impl, WT_EXECUTELONGFUNCTION ))
    {
        bg_prog_Release( &impl->main_iface );
        bg_prog_Release( &impl->main_iface );
        return HRESULT_FROM_WIN32( GetLastError() );
    }
    *out = &impl->main_iface;
    return S_OK;
}

HRESULT bg_async_prog_completed_iface( REFIID op_iid, const WCHAR *class_name,
        HRESULT hr, IUnknown *res, void **out )
{
    struct bg_async_prog *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->main_iface.lpVtbl = &bg_prog_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &bg_prog_info_vtbl;
    impl->ref = 1;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    impl->id = (UINT32)InterlockedIncrement( &bg_next_async_id );
    impl->hr = hr;
    impl->status = SUCCEEDED(hr) ? Completed : Error;
    if (SUCCEEDED(hr) && res) { impl->res = res; IUnknown_AddRef( res ); }
    InitializeCriticalSection( &impl->cs );
    *out = &impl->main_iface;
    return S_OK;
}

/* ======================== IVectorView<DownloadOperation*> & IVectorView<UploadOperation*> ======================== */

#define DEFINE_OP_VEC_VIEW( pfx, elem_type, view_type, iter_type, iterable_type, view_iid, iter_iid, iterable_iid, cls_name ) \
struct pfx##_iter \
{ \
    iter_type iface; \
    IUnknown *ftm; \
    LONG ref; \
    elem_type **items; \
    UINT32 count; \
    UINT32 index; \
}; \
static inline struct pfx##_iter *impl_from_##pfx##_it( iter_type *i ) { return CONTAINING_RECORD( i, struct pfx##_iter, iface ); } \
static HRESULT WINAPI pfx##_it_QI( iter_type *iface, REFIID iid, void **out ) \
{ \
    struct pfx##_iter *impl = impl_from_##pfx##_it( iface ); \
    if (!out) return E_POINTER; \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &iter_iid )) \
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; } \
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out ); \
    *out = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_it_AddRef( iter_type *i ) { return InterlockedIncrement( &impl_from_##pfx##_it( i )->ref ); } \
static ULONG WINAPI pfx##_it_Release( iter_type *i ) \
{ \
    struct pfx##_iter *impl = impl_from_##pfx##_it( i ); \
    ULONG ref = InterlockedDecrement( &impl->ref ); \
    if (!ref) \
    { \
        UINT32 k; \
        for (k = 0; k < impl->count; k++) IUnknown_Release( (IUnknown *)impl->items[k] ); \
        free( impl->items ); \
        if (impl->ftm) IUnknown_Release( impl->ftm ); \
        free( impl ); \
    } \
    return ref; \
} \
static HRESULT WINAPI pfx##_it_GetIids( iter_type *i, ULONG *c, IID **id ) \
{ const IID list[] = { iter_iid }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); } \
static HRESULT WINAPI pfx##_it_GetRuntimeClassName( iter_type *i, HSTRING *n ) { return bg_make_hstring( cls_name, n ); } \
static HRESULT WINAPI pfx##_it_GetTrustLevel( iter_type *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_it_get_Current( iter_type *i, elem_type **v ) \
{ \
    struct pfx##_iter *impl = impl_from_##pfx##_it( i ); \
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; } \
    *v = impl->items[impl->index]; IUnknown_AddRef( (IUnknown *)*v ); return S_OK; \
} \
static HRESULT WINAPI pfx##_it_get_HasCurrent( iter_type *i, boolean *v ) { *v = impl_from_##pfx##_it( i )->index < impl_from_##pfx##_it( i )->count; return S_OK; } \
static HRESULT WINAPI pfx##_it_MoveNext( iter_type *i, boolean *v ) \
{ struct pfx##_iter *impl = impl_from_##pfx##_it( i ); if (impl->index < impl->count) impl->index++; *v = impl->index < impl->count; return S_OK; } \
static HRESULT WINAPI pfx##_it_GetMany( iter_type *i, UINT32 cap, elem_type **items, UINT32 *actual ) \
{ \
    struct pfx##_iter *impl = impl_from_##pfx##_it( i ); UINT32 n = 0; \
    while (n < cap && impl->index < impl->count) { items[n] = impl->items[impl->index++]; IUnknown_AddRef( (IUnknown *)items[n] ); n++; } \
    *actual = n; return S_OK; \
} \
static const iter_type##Vtbl pfx##_it_vtbl = \
{ pfx##_it_QI, pfx##_it_AddRef, pfx##_it_Release, pfx##_it_GetIids, pfx##_it_GetRuntimeClassName, pfx##_it_GetTrustLevel, pfx##_it_get_Current, pfx##_it_get_HasCurrent, pfx##_it_MoveNext, pfx##_it_GetMany }; \
struct pfx##_view \
{ \
    view_type view_iface; \
    iterable_type iter_iface; \
    IUnknown *ftm; \
    LONG ref; \
    elem_type **items; \
    UINT32 count; \
}; \
static inline struct pfx##_view *impl_from_##pfx##_vw( view_type *i ) { return CONTAINING_RECORD( i, struct pfx##_view, view_iface ); } \
static HRESULT WINAPI pfx##_vw_QI( view_type *iface, REFIID iid, void **out ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_vw( iface ); \
    if (!out) return E_POINTER; \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &view_iid )) \
    { *out = &impl->view_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; } \
    if (IsEqualGUID( iid, &iterable_iid )) \
    { *out = &impl->iter_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; } \
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->view_iface, iid, out ); \
    *out = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_vw_AddRef( view_type *i ) { return InterlockedIncrement( &impl_from_##pfx##_vw( i )->ref ); } \
static ULONG WINAPI pfx##_vw_Release( view_type *i ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_vw( i ); \
    ULONG ref = InterlockedDecrement( &impl->ref ); \
    if (!ref) \
    { \
        UINT32 k; \
        for (k = 0; k < impl->count; k++) IUnknown_Release( (IUnknown *)impl->items[k] ); \
        free( impl->items ); \
        if (impl->ftm) IUnknown_Release( impl->ftm ); \
        free( impl ); \
    } \
    return ref; \
} \
static HRESULT WINAPI pfx##_vw_GetIids( view_type *i, ULONG *c, IID **id ) \
{ const IID list[] = { view_iid, iterable_iid }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); } \
static HRESULT WINAPI pfx##_vw_GetRuntimeClassName( view_type *i, HSTRING *n ) { return bg_make_hstring( cls_name, n ); } \
static HRESULT WINAPI pfx##_vw_GetTrustLevel( view_type *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_vw_GetAt( view_type *i, UINT32 idx, elem_type **v ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_vw( i ); \
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; } \
    *v = impl->items[idx]; IUnknown_AddRef( (IUnknown *)*v ); return S_OK; \
} \
static HRESULT WINAPI pfx##_vw_get_Size( view_type *i, UINT32 *s ) { *s = impl_from_##pfx##_vw( i )->count; return S_OK; } \
static HRESULT WINAPI pfx##_vw_IndexOf( view_type *i, elem_type *v, UINT32 *idx, boolean *found ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_vw( i ); UINT32 k; \
    *idx = 0; *found = FALSE; \
    for (k = 0; k < impl->count; k++) if (impl->items[k] == v) { *idx = k; *found = TRUE; break; } \
    return S_OK; \
} \
static HRESULT WINAPI pfx##_vw_GetMany( view_type *i, UINT32 start, UINT32 cap, elem_type **items, UINT32 *actual ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_vw( i ); UINT32 n = 0; \
    while (n < cap && start + n < impl->count) { items[n] = impl->items[start + n]; IUnknown_AddRef( (IUnknown *)items[n] ); n++; } \
    *actual = n; return S_OK; \
} \
static const view_type##Vtbl pfx##_vw_vtbl = \
{ pfx##_vw_QI, pfx##_vw_AddRef, pfx##_vw_Release, pfx##_vw_GetIids, pfx##_vw_GetRuntimeClassName, pfx##_vw_GetTrustLevel, pfx##_vw_GetAt, pfx##_vw_get_Size, pfx##_vw_IndexOf, pfx##_vw_GetMany }; \
DEFINE_IINSPECTABLE_( pfx##_able, iterable_type, struct pfx##_view, impl_from_##pfx##_able, iter_iface, &impl->view_iface ) \
static HRESULT WINAPI pfx##_able_First( iterable_type *i, iter_type **first ) \
{ \
    struct pfx##_view *impl = impl_from_##pfx##_able( i ); \
    struct pfx##_iter *it = calloc( 1, sizeof(*it) ); \
    UINT32 k; \
    if (!it) return E_OUTOFMEMORY; \
    it->iface.lpVtbl = &pfx##_it_vtbl; it->ref = 1; \
    if (impl->count) \
    { \
        it->items = malloc( impl->count * sizeof(*it->items) ); \
        if (it->items) { for (k = 0; k < impl->count; k++) { it->items[k] = impl->items[k]; IUnknown_AddRef( (IUnknown *)it->items[k] ); } it->count = impl->count; } \
    } \
    *first = &it->iface; return S_OK; \
} \
static const iterable_type##Vtbl pfx##_able_vtbl = \
{ pfx##_able_QueryInterface, pfx##_able_AddRef, pfx##_able_Release, pfx##_able_GetIids, pfx##_able_GetRuntimeClassName, pfx##_able_GetTrustLevel, pfx##_able_First }; \
HRESULT bg_##pfx##_vec_view_create( elem_type * const *items, UINT32 count, view_type **out ) \
{ \
    struct pfx##_view *impl = calloc( 1, sizeof(*impl) ); \
    UINT32 k; \
    if (!impl) return E_OUTOFMEMORY; \
    impl->view_iface.lpVtbl = &pfx##_vw_vtbl; \
    impl->iter_iface.lpVtbl = &pfx##_able_vtbl; \
    impl->ref = 1; \
    if (count) \
    { \
        impl->items = malloc( count * sizeof(*impl->items) ); \
        if (!impl->items) { free( impl ); return E_OUTOFMEMORY; } \
        for (k = 0; k < count; k++) { impl->items[k] = items[k]; IUnknown_AddRef( (IUnknown *)items[k] ); } \
        impl->count = count; \
    } \
    *out = &impl->view_iface; return S_OK; \
}

DEFINE_OP_VEC_VIEW( download, IDownloadOperation, IVectorView_DownloadOperation, IIterator_DownloadOperation, IIterable_DownloadOperation,
        IID_IVectorView_DownloadOperation, IID_IIterator_DownloadOperation, IID_IIterable_DownloadOperation,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.Networking.BackgroundTransfer.DownloadOperation>" )

DEFINE_OP_VEC_VIEW( upload, IUploadOperation, IVectorView_UploadOperation, IIterator_UploadOperation, IIterable_UploadOperation,
        IID_IVectorView_UploadOperation, IID_IIterator_UploadOperation, IID_IIterable_UploadOperation,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.Networking.BackgroundTransfer.UploadOperation>" )

/* ======================== IMapView<HSTRING, HSTRING> (ResponseInformation::Headers) ======================== */

struct bg_kvp
{
    IKeyValuePair_HSTRING_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING k;
    HSTRING v;
};
static inline struct bg_kvp *impl_from_bg_kvp( IKeyValuePair_HSTRING_HSTRING *i ) { return CONTAINING_RECORD( i, struct bg_kvp, iface ); }
static HRESULT WINAPI bg_kvp_QI( IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct bg_kvp *impl = impl_from_bg_kvp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bg_kvp_AddRef( IKeyValuePair_HSTRING_HSTRING *i ) { return InterlockedIncrement( &impl_from_bg_kvp( i )->ref ); }
static ULONG WINAPI bg_kvp_Release( IKeyValuePair_HSTRING_HSTRING *i )
{
    struct bg_kvp *impl = impl_from_bg_kvp( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->k ); WindowsDeleteString( impl->v ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI bg_kvp_GetIids( IKeyValuePair_HSTRING_HSTRING *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IKeyValuePair_HSTRING_HSTRING }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bg_kvp_GetRuntimeClassName( IKeyValuePair_HSTRING_HSTRING *i, HSTRING *n )
{ return bg_make_hstring( L"Windows.Foundation.Collections.IKeyValuePair`2<String, String>", n ); }
static HRESULT WINAPI bg_kvp_GetTrustLevel( IKeyValuePair_HSTRING_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bg_kvp_get_Key( IKeyValuePair_HSTRING_HSTRING *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_bg_kvp( i )->k, v ); }
static HRESULT WINAPI bg_kvp_get_Value( IKeyValuePair_HSTRING_HSTRING *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_bg_kvp( i )->v, v ); }
static const IKeyValuePair_HSTRING_HSTRINGVtbl bg_kvp_vtbl =
{ bg_kvp_QI, bg_kvp_AddRef, bg_kvp_Release, bg_kvp_GetIids, bg_kvp_GetRuntimeClassName, bg_kvp_GetTrustLevel, bg_kvp_get_Key, bg_kvp_get_Value };

struct bg_map_iter
{
    IIterator_IKeyValuePair_HSTRING_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    IKeyValuePair_HSTRING_HSTRING **items;
    UINT32 count;
    UINT32 index;
};
static inline struct bg_map_iter *impl_from_bg_miter( IIterator_IKeyValuePair_HSTRING_HSTRING *i ) { return CONTAINING_RECORD( i, struct bg_map_iter, iface ); }
static HRESULT WINAPI bg_miter_QI( IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct bg_map_iter *impl = impl_from_bg_miter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bg_miter_AddRef( IIterator_IKeyValuePair_HSTRING_HSTRING *i ) { return InterlockedIncrement( &impl_from_bg_miter( i )->ref ); }
static ULONG WINAPI bg_miter_Release( IIterator_IKeyValuePair_HSTRING_HSTRING *i )
{
    struct bg_map_iter *impl = impl_from_bg_miter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { UINT32 k; for (k = 0; k < impl->count; k++) IKeyValuePair_HSTRING_HSTRING_Release( impl->items[k] ); free( impl->items ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI bg_miter_GetIids( IIterator_IKeyValuePair_HSTRING_HSTRING *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_HSTRING }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bg_miter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_HSTRING *i, HSTRING *n )
{ return bg_make_hstring( L"Windows.Foundation.Collections.IIterator`1<IKeyValuePair`2<String, String>>", n ); }
static HRESULT WINAPI bg_miter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bg_miter_get_Current( IIterator_IKeyValuePair_HSTRING_HSTRING *i, IKeyValuePair_HSTRING_HSTRING **v )
{
    struct bg_map_iter *impl = impl_from_bg_miter( i );
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[impl->index]; IKeyValuePair_HSTRING_HSTRING_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI bg_miter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_HSTRING *i, boolean *v )
{ *v = impl_from_bg_miter( i )->index < impl_from_bg_miter( i )->count; return S_OK; }
static HRESULT WINAPI bg_miter_MoveNext( IIterator_IKeyValuePair_HSTRING_HSTRING *i, boolean *v )
{ struct bg_map_iter *impl = impl_from_bg_miter( i ); if (impl->index < impl->count) impl->index++; *v = impl->index < impl->count; return S_OK; }
static HRESULT WINAPI bg_miter_GetMany( IIterator_IKeyValuePair_HSTRING_HSTRING *i, UINT32 cap, IKeyValuePair_HSTRING_HSTRING **items, UINT32 *a )
{
    struct bg_map_iter *impl = impl_from_bg_miter( i ); UINT32 n = 0;
    while (n < cap && impl->index < impl->count) { items[n] = impl->items[impl->index++]; IKeyValuePair_HSTRING_HSTRING_AddRef( items[n] ); n++; }
    *a = n; return S_OK;
}
static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl bg_miter_vtbl =
{ bg_miter_QI, bg_miter_AddRef, bg_miter_Release, bg_miter_GetIids, bg_miter_GetRuntimeClassName, bg_miter_GetTrustLevel, bg_miter_get_Current, bg_miter_get_HasCurrent, bg_miter_MoveNext, bg_miter_GetMany };

struct bg_header_map_view
{
    IMapView_HSTRING_HSTRING IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR **keys;
    WCHAR **vals;
    UINT32 count;
};
static inline struct bg_header_map_view *impl_from_bg_mview( IMapView_HSTRING_HSTRING *i ) { return CONTAINING_RECORD( i, struct bg_header_map_view, IMapView_iface ); }
static HRESULT WINAPI bg_mview_QI( IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct bg_header_map_view *impl = impl_from_bg_mview( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IMapView_HSTRING_HSTRING ))
    { *out = &impl->IMapView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING ))
    { *out = &impl->IIterable_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->IMapView_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bg_mview_AddRef( IMapView_HSTRING_HSTRING *i ) { return InterlockedIncrement( &impl_from_bg_mview( i )->ref ); }
static ULONG WINAPI bg_mview_Release( IMapView_HSTRING_HSTRING *i )
{
    struct bg_header_map_view *impl = impl_from_bg_mview( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) { free( impl->keys[k] ); free( impl->vals[k] ); }
        free( impl->keys ); free( impl->vals );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bg_mview_GetIids( IMapView_HSTRING_HSTRING *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IMapView_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI bg_mview_GetRuntimeClassName( IMapView_HSTRING_HSTRING *i, HSTRING *n )
{ return bg_make_hstring( L"Windows.Foundation.Collections.IMapView`2<String, String>", n ); }
static HRESULT WINAPI bg_mview_GetTrustLevel( IMapView_HSTRING_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bg_mview_Lookup( IMapView_HSTRING_HSTRING *i, HSTRING key, HSTRING *val )
{
    struct bg_header_map_view *impl = impl_from_bg_mview( i );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    UINT32 j;
    *val = NULL;
    for (j = 0; j < impl->count; j++)
        if (!_wcsicmp( impl->keys[j], k )) return bg_make_hstring( impl->vals[j], val );
    return E_BOUNDS;
}
static HRESULT WINAPI bg_mview_get_Size( IMapView_HSTRING_HSTRING *i, unsigned int *s ) { *s = impl_from_bg_mview( i )->count; return S_OK; }
static HRESULT WINAPI bg_mview_HasKey( IMapView_HSTRING_HSTRING *i, HSTRING key, boolean *found )
{
    struct bg_header_map_view *impl = impl_from_bg_mview( i );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    UINT32 j;
    *found = FALSE;
    for (j = 0; j < impl->count; j++) if (!_wcsicmp( impl->keys[j], k )) { *found = TRUE; break; }
    return S_OK;
}
static HRESULT WINAPI bg_mview_Split( IMapView_HSTRING_HSTRING *i, IMapView_HSTRING_HSTRING **a, IMapView_HSTRING_HSTRING **b )
{ *a = NULL; *b = NULL; return S_OK; }
static const IMapView_HSTRING_HSTRINGVtbl bg_mview_vtbl =
{ bg_mview_QI, bg_mview_AddRef, bg_mview_Release, bg_mview_GetIids, bg_mview_GetRuntimeClassName, bg_mview_GetTrustLevel, bg_mview_Lookup, bg_mview_get_Size, bg_mview_HasKey, bg_mview_Split };

DEFINE_IINSPECTABLE_( bg_mview_able, IIterable_IKeyValuePair_HSTRING_HSTRING, struct bg_header_map_view, impl_from_bg_mv_able, IIterable_iface, &impl->IMapView_iface )
static HRESULT WINAPI bg_mview_able_First( IIterable_IKeyValuePair_HSTRING_HSTRING *i, IIterator_IKeyValuePair_HSTRING_HSTRING **first )
{
    struct bg_header_map_view *impl = impl_from_bg_mv_able( i );
    struct bg_map_iter *it = calloc( 1, sizeof(*it) );
    UINT32 j;
    if (!it) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &bg_miter_vtbl; it->ref = 1;
    if (impl->count)
    {
        it->items = malloc( impl->count * sizeof(*it->items) );
        if (it->items)
        {
            for (j = 0; j < impl->count; j++)
            {
                struct bg_kvp *kv = calloc( 1, sizeof(*kv) );
                if (kv)
                {
                    kv->iface.lpVtbl = &bg_kvp_vtbl; kv->ref = 1;
                    bg_make_hstring( impl->keys[j], &kv->k );
                    bg_make_hstring( impl->vals[j], &kv->v );
                    it->items[it->count++] = &kv->iface;
                }
            }
        }
    }
    *first = &it->iface; return S_OK;
}
static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl bg_mview_able_vtbl =
{ bg_mview_able_QueryInterface, bg_mview_able_AddRef, bg_mview_able_Release, bg_mview_able_GetIids, bg_mview_able_GetRuntimeClassName, bg_mview_able_GetTrustLevel, bg_mview_able_First };

HRESULT bg_header_map_view_create( WCHAR **keys, WCHAR **vals, UINT32 count, IMapView_HSTRING_HSTRING **out )
{
    struct bg_header_map_view *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IMapView_iface.lpVtbl = &bg_mview_vtbl;
    impl->IIterable_iface.lpVtbl = &bg_mview_able_vtbl;
    impl->ref = 1;
    impl->keys = keys;
    impl->vals = vals;
    impl->count = count;
    *out = &impl->IMapView_iface;
    return S_OK;
}

/* ======================== UnconstrainedTransferRequestResult ======================== */

struct unconstrained_result
{
    IUnconstrainedTransferRequestResult iface;
    IUnknown *ftm;
    LONG ref;
    boolean is_unconstrained;
};
static inline struct unconstrained_result *impl_from_unc( IUnconstrainedTransferRequestResult *i )
{ return CONTAINING_RECORD( i, struct unconstrained_result, iface ); }
static HRESULT WINAPI unc_QI( IUnconstrainedTransferRequestResult *iface, REFIID iid, void **out )
{
    struct unconstrained_result *impl = impl_from_unc( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IUnconstrainedTransferRequestResult ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI unc_AddRef( IUnconstrainedTransferRequestResult *i ) { return InterlockedIncrement( &impl_from_unc( i )->ref ); }
static ULONG WINAPI unc_Release( IUnconstrainedTransferRequestResult *i )
{
    struct unconstrained_result *impl = impl_from_unc( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI unc_GetIids( IUnconstrainedTransferRequestResult *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IUnconstrainedTransferRequestResult }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI unc_GetRuntimeClassName( IUnconstrainedTransferRequestResult *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_UnconstrainedTransferRequestResult, n ); }
static HRESULT WINAPI unc_GetTrustLevel( IUnconstrainedTransferRequestResult *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI unc_get_IsUnconstrained( IUnconstrainedTransferRequestResult *i, boolean *v )
{ *v = impl_from_unc( i )->is_unconstrained; return S_OK; }
static const IUnconstrainedTransferRequestResultVtbl unc_vtbl =
{ unc_QI, unc_AddRef, unc_Release, unc_GetIids, unc_GetRuntimeClassName, unc_GetTrustLevel, unc_get_IsUnconstrained };

HRESULT bg_unconstrained_result_create( boolean is_unconstrained, IUnconstrainedTransferRequestResult **out )
{
    struct unconstrained_result *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &unc_vtbl;
    impl->ref = 1;
    impl->is_unconstrained = is_unconstrained;
    *out = &impl->iface;
    return S_OK;
}
