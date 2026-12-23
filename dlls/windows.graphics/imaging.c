/*
 * WinRT Windows.Graphics.Imaging Implementation (WIC-backed)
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

WINE_DEFAULT_DEBUG_CHANNEL(imaging);

static LONG imaging_next_async_id;

/* ============================================================================
 * Generic Completed IAsyncAction & IAsyncOperation<T> Helpers
 * ============================================================================ */

struct completed_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    BOOL closed;
    BOOL handler_set;
    IAsyncActionCompletedHandler *handler;
};

static inline struct completed_async_action *impl_from_IAsyncAction( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_action, IAsyncAction_iface );
}

static inline struct completed_async_action *action_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async_action, IAgileObject_iface );
}

static HRESULT WINAPI async_action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct completed_async_action *impl = impl_from_IAsyncAction( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        IAsyncAction_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI async_action_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &impl_from_IAsyncAction( iface )->ref );
}

static ULONG WINAPI async_action_Release( IAsyncAction *iface )
{
    struct completed_async_action *impl = impl_from_IAsyncAction( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI async_action_GetIids( IAsyncAction *iface, ULONG *count, IID **iids )
{
    const IID supported[] = { IID_IAsyncAction, IID_IAsyncInfo };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI async_action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.IAsyncAction";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI async_action_GetTrustLevel( IAsyncAction *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_action_put_Completed( IAsyncAction *iface,
        IAsyncActionCompletedHandler *handler )
{
    struct completed_async_action *impl = impl_from_IAsyncAction( iface );
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    if (handler)
    {
        IAsyncActionCompletedHandler_AddRef( handler );
        impl->handler = handler;
    }
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncAction_AddRef( iface );
        IAsyncActionCompletedHandler_AddRef( handler );
        IAsyncActionCompletedHandler_Invoke( handler, iface, status );
        IAsyncActionCompletedHandler_Release( handler );
        IAsyncAction_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI async_action_get_Completed( IAsyncAction *iface,
        IAsyncActionCompletedHandler **handler )
{
    struct completed_async_action *impl = impl_from_IAsyncAction( iface );
    if (!handler) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *handler = impl->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_action_GetResults( IAsyncAction *iface )
{
    struct completed_async_action *impl = impl_from_IAsyncAction( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    else hr = impl->error_code;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const struct IAsyncActionVtbl async_action_vtbl =
{
    async_action_QueryInterface,
    async_action_AddRef,
    async_action_Release,
    async_action_GetIids,
    async_action_GetRuntimeClassName,
    async_action_GetTrustLevel,
    async_action_put_Completed,
    async_action_get_Completed,
    async_action_GetResults,
};

DEFINE_IINSPECTABLE_( async_action_info, IAsyncInfo, struct completed_async_action,
                      action_from_IAsyncInfo, IAsyncInfo_iface, &impl->IAsyncAction_iface )

static HRESULT WINAPI async_action_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = action_from_IAsyncInfo( iface )->id;
    return S_OK;
}

static HRESULT WINAPI async_action_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct completed_async_action *impl = action_from_IAsyncInfo( iface );
    if (!status) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_action_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct completed_async_action *impl = action_from_IAsyncInfo( iface );
    if (!error_code) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *error_code = impl->error_code;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_action_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI async_action_info_Close( IAsyncInfo *iface )
{
    struct completed_async_action *impl = action_from_IAsyncInfo( iface );
    IAsyncActionCompletedHandler *old_handler = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old_handler = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old_handler) IAsyncActionCompletedHandler_Release( old_handler );
    return S_OK;
}

static const struct IAsyncInfoVtbl async_action_info_vtbl =
{
    async_action_info_QueryInterface,
    async_action_info_AddRef,
    async_action_info_Release,
    async_action_info_GetIids,
    async_action_info_GetRuntimeClassName,
    async_action_info_GetTrustLevel,
    async_action_info_get_Id,
    async_action_info_get_Status,
    async_action_info_get_ErrorCode,
    async_action_info_Cancel,
    async_action_info_Close,
};

static HRESULT WINAPI async_action_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    return IAsyncAction_QueryInterface( &action_from_IAgileObject( iface )->IAsyncAction_iface, iid, out );
}

static ULONG WINAPI async_action_agile_AddRef( IAgileObject *iface )
{
    return IAsyncAction_AddRef( &action_from_IAgileObject( iface )->IAsyncAction_iface );
}

static ULONG WINAPI async_action_agile_Release( IAgileObject *iface )
{
    return IAsyncAction_Release( &action_from_IAgileObject( iface )->IAsyncAction_iface );
}

static const struct IAgileObjectVtbl async_action_agile_vtbl =
{
    async_action_agile_QueryInterface,
    async_action_agile_AddRef,
    async_action_agile_Release,
};

static HRESULT create_completed_async_action( HRESULT hr_result, IAsyncAction **out )
{
    struct completed_async_action *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &async_action_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_action_info_vtbl;
    impl->IAgileObject_iface.lpVtbl = &async_action_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &imaging_next_async_id );
    impl->status = SUCCEEDED( hr_result ) ? Completed : Error;
    impl->error_code = SUCCEEDED( hr_result ) ? S_OK : hr_result;
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* Macro for completed IAsyncOperation<Iface *> */
#define DEFINE_COMPLETED_ASYNC_OP( pfx, op_iface, handler_iface, op_iid, result_iface, rcn_str )  \
struct pfx##_async                                                                                 \
{                                                                                                  \
    op_iface op_iface##_iface;                                                                     \
    IAsyncInfo IAsyncInfo_iface;                                                                   \
    IAgileObject IAgileObject_iface;                                                               \
    LONG ref;                                                                                      \
    SRWLOCK lock;                                                                                  \
    UINT32 id;                                                                                     \
    AsyncStatus status;                                                                            \
    HRESULT error_code;                                                                            \
    BOOL closed;                                                                                   \
    BOOL handler_set;                                                                              \
    handler_iface *handler;                                                                        \
    result_iface *result;                                                                          \
};                                                                                                 \
static inline struct pfx##_async *pfx##_from_op( op_iface *iface )                                 \
{                                                                                                  \
    return CONTAINING_RECORD( iface, struct pfx##_async, op_iface##_iface );                       \
}                                                                                                  \
static inline struct pfx##_async *pfx##_from_agile( IAgileObject *iface )                          \
{                                                                                                  \
    return CONTAINING_RECORD( iface, struct pfx##_async, IAgileObject_iface );                     \
}                                                                                                  \
static HRESULT WINAPI pfx##_QueryInterface( op_iface *iface, REFIID iid, void **out )              \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_op( iface );                                             \
    if (!out) return E_POINTER;                                                                    \
    *out = NULL;                                                                                   \
    if (!iid) return E_INVALIDARG;                                                                 \
    if (IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;                          \
    if (IsEqualGUID( iid, &IID_IUnknown ) ||                                                       \
        IsEqualGUID( iid, &IID_IInspectable ) ||                                                   \
        IsEqualGUID( iid, &op_iid ))                                                               \
    {                                                                                              \
        *out = &impl->op_iface##_iface;                                                            \
        ((IUnknown *)*out)->lpVtbl->AddRef( *out );                                                \
        return S_OK;                                                                               \
    }                                                                                              \
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))                                                       \
    {                                                                                              \
        *out = &impl->IAsyncInfo_iface;                                                            \
        IAsyncInfo_AddRef( *out );                                                                 \
        return S_OK;                                                                               \
    }                                                                                              \
    if (IsEqualGUID( iid, &IID_IAgileObject ))                                                     \
    {                                                                                              \
        *out = &impl->IAgileObject_iface;                                                          \
        IAgileObject_AddRef( *out );                                                               \
        return S_OK;                                                                               \
    }                                                                                              \
    return E_NOINTERFACE;                                                                          \
}                                                                                                  \
static ULONG WINAPI pfx##_AddRef( op_iface *iface )                                                \
{                                                                                                  \
    return InterlockedIncrement( &pfx##_from_op( iface )->ref );                                   \
}                                                                                                  \
static ULONG WINAPI pfx##_Release( op_iface *iface )                                               \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_op( iface );                                             \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                \
    if (!ref)                                                                                      \
    {                                                                                              \
        if (impl->handler) impl->handler->lpVtbl->Release( impl->handler );                        \
        if (impl->result) impl->result->lpVtbl->Release( impl->result );                           \
        free( impl );                                                                              \
    }                                                                                              \
    return ref;                                                                                    \
}                                                                                                  \
static HRESULT WINAPI pfx##_GetIids( op_iface *iface, ULONG *count, IID **iids )                   \
{                                                                                                  \
    const IID supported[] = { op_iid, IID_IAsyncInfo };                                            \
    if (!count || !iids) return E_INVALIDARG;                                                      \
    *count = ARRAY_SIZE(supported);                                                                \
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;                      \
    memcpy( *iids, supported, sizeof(supported) );                                                 \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_GetRuntimeClassName( op_iface *iface, HSTRING *name )                  \
{                                                                                                  \
    static const WCHAR str[] = rcn_str;                                                            \
    if (!name) return E_INVALIDARG;                                                                \
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );                                  \
}                                                                                                  \
static HRESULT WINAPI pfx##_GetTrustLevel( op_iface *iface, TrustLevel *level )                    \
{                                                                                                  \
    if (!level) return E_INVALIDARG;                                                               \
    *level = BaseTrust;                                                                            \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_put_Completed( op_iface *iface, handler_iface *handler )               \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_op( iface );                                             \
    AsyncStatus status;                                                                            \
    AcquireSRWLockExclusive( &impl->lock );                                                        \
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }    \
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; } \
    impl->handler_set = TRUE;                                                                      \
    if (handler) { handler->lpVtbl->AddRef( handler ); impl->handler = handler; }                  \
    status = impl->status;                                                                         \
    ReleaseSRWLockExclusive( &impl->lock );                                                        \
    if (handler)                                                                                   \
    {                                                                                              \
        iface->lpVtbl->AddRef( iface );                                                            \
        handler->lpVtbl->AddRef( handler );                                                        \
        handler->lpVtbl->Invoke( handler, iface, status );                                         \
        handler->lpVtbl->Release( handler );                                                       \
        iface->lpVtbl->Release( iface );                                                           \
    }                                                                                              \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_get_Completed( op_iface *iface, handler_iface **handler )              \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_op( iface );                                             \
    if (!handler) return E_POINTER;                                                                \
    AcquireSRWLockShared( &impl->lock );                                                           \
    *handler = impl->handler;                                                                      \
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );                                          \
    ReleaseSRWLockShared( &impl->lock );                                                           \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_GetResults( op_iface *iface, result_iface **results )                  \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_op( iface );                                             \
    HRESULT hr;                                                                                    \
    if (!results) return E_POINTER;                                                                \
    *results = NULL;                                                                               \
    AcquireSRWLockShared( &impl->lock );                                                           \
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;                                                  \
    else if (impl->status == Error) hr = impl->error_code;                                         \
    else                                                                                           \
    {                                                                                              \
        *results = impl->result;                                                                   \
        if (*results) (*results)->lpVtbl->AddRef( *results );                                      \
        hr = S_OK;                                                                                 \
    }                                                                                              \
    ReleaseSRWLockShared( &impl->lock );                                                           \
    return hr;                                                                                     \
}                                                                                                  \
static const op_iface##Vtbl pfx##_vtbl =                                                           \
{                                                                                                  \
    pfx##_QueryInterface, pfx##_AddRef, pfx##_Release,                                             \
    pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel,                                 \
    pfx##_put_Completed, pfx##_get_Completed, pfx##_GetResults,                                    \
};                                                                                                 \
DEFINE_IINSPECTABLE_( pfx##_info, IAsyncInfo, struct pfx##_async,                                  \
                      pfx##_from_info, IAsyncInfo_iface, &impl->op_iface##_iface )                 \
static HRESULT WINAPI pfx##_info_get_Id( IAsyncInfo *iface, UINT32 *id )                           \
{                                                                                                  \
    if (!id) return E_POINTER;                                                                     \
    *id = pfx##_from_info( iface )->id;                                                            \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )              \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_info( iface );                                           \
    if (!status) return E_POINTER;                                                                 \
    AcquireSRWLockShared( &impl->lock ); *status = impl->status; ReleaseSRWLockShared( &impl->lock ); \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )                 \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_info( iface );                                           \
    if (!code) return E_POINTER;                                                                   \
    AcquireSRWLockShared( &impl->lock ); *code = impl->error_code; ReleaseSRWLockShared( &impl->lock ); \
    return S_OK;                                                                                   \
}                                                                                                  \
static HRESULT WINAPI pfx##_info_Cancel( IAsyncInfo *iface ) { return S_OK; }                      \
static HRESULT WINAPI pfx##_info_Close( IAsyncInfo *iface )                                        \
{                                                                                                  \
    struct pfx##_async *impl = pfx##_from_info( iface );                                           \
    handler_iface *old_h = NULL;                                                                   \
    result_iface *old_r = NULL;                                                                    \
    AcquireSRWLockExclusive( &impl->lock );                                                        \
    impl->closed = TRUE;                                                                           \
    old_h = impl->handler; impl->handler = NULL;                                                   \
    old_r = impl->result; impl->result = NULL;                                                     \
    ReleaseSRWLockExclusive( &impl->lock );                                                        \
    if (old_h) old_h->lpVtbl->Release( old_h );                                                    \
    if (old_r) old_r->lpVtbl->Release( old_r );                                                    \
    return S_OK;                                                                                   \
}                                                                                                  \
static const struct IAsyncInfoVtbl pfx##_info_vtbl =                                               \
{                                                                                                  \
    pfx##_info_QueryInterface, pfx##_info_AddRef, pfx##_info_Release,                              \
    pfx##_info_GetIids, pfx##_info_GetRuntimeClassName, pfx##_info_GetTrustLevel,                  \
    pfx##_info_get_Id, pfx##_info_get_Status, pfx##_info_get_ErrorCode,                            \
    pfx##_info_Cancel, pfx##_info_Close,                                                           \
};                                                                                                 \
static HRESULT WINAPI pfx##_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )    \
{                                                                                                  \
    return pfx##_QueryInterface( &pfx##_from_agile( iface )->op_iface##_iface, iid, out );         \
}                                                                                                  \
static ULONG WINAPI pfx##_agile_AddRef( IAgileObject *iface )                                      \
{                                                                                                  \
    return pfx##_AddRef( &pfx##_from_agile( iface )->op_iface##_iface );                           \
}                                                                                                  \
static ULONG WINAPI pfx##_agile_Release( IAgileObject *iface )                                     \
{                                                                                                  \
    return pfx##_Release( &pfx##_from_agile( iface )->op_iface##_iface );                          \
}                                                                                                  \
static const struct IAgileObjectVtbl pfx##_agile_vtbl =                                            \
{                                                                                                  \
    pfx##_agile_QueryInterface, pfx##_agile_AddRef, pfx##_agile_Release,                           \
};                                                                                                 \
static HRESULT create_##pfx##_async( HRESULT hr_res, result_iface *res, op_iface **out )           \
{                                                                                                  \
    struct pfx##_async *impl;                                                                      \
    if (!out) return E_POINTER;                                                                    \
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;                                \
    impl->op_iface##_iface.lpVtbl = &pfx##_vtbl;                                                   \
    impl->IAsyncInfo_iface.lpVtbl = &pfx##_info_vtbl;                                              \
    impl->IAgileObject_iface.lpVtbl = &pfx##_agile_vtbl;                                           \
    impl->ref = 1;                                                                                 \
    InitializeSRWLock( &impl->lock );                                                              \
    impl->id = (UINT32)InterlockedIncrement( &imaging_next_async_id );                             \
    impl->status = SUCCEEDED( hr_res ) ? Completed : Error;                                        \
    impl->error_code = SUCCEEDED( hr_res ) ? S_OK : hr_res;                                        \
    if (SUCCEEDED( hr_res ) && res)                                                                \
    {                                                                                              \
        res->lpVtbl->AddRef( res );                                                                \
        impl->result = res;                                                                        \
    }                                                                                              \
    *out = &impl->op_iface##_iface;                                                                \
    return S_OK;                                                                                   \
}

DEFINE_COMPLETED_ASYNC_OP( decoder_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapDecoder,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CBitmapDecoder,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapDecoder,
        IBitmapDecoder,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.BitmapDecoder>" )

DEFINE_COMPLETED_ASYNC_OP( frame_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapFrame,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CBitmapFrame,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapFrame,
        IBitmapFrame,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.BitmapFrame>" )

DEFINE_COMPLETED_ASYNC_OP( pixel_data_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CPixelDataProvider,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider,
        IPixelDataProvider,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.PixelDataProvider>" )

DEFINE_COMPLETED_ASYNC_OP( software_bitmap_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CSoftwareBitmap,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap,
        ISoftwareBitmap,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.SoftwareBitmap>" )

DEFINE_COMPLETED_ASYNC_OP( encoder_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CBitmapEncoder,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder,
        IBitmapEncoder,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.BitmapEncoder>" )

DEFINE_COMPLETED_ASYNC_OP( image_stream_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CImageStream,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CImageStream,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CImageStream,
        IRandomAccessStreamWithContentType,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.ImageStream>" )

DEFINE_COMPLETED_ASYNC_OP( prop_set_op,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapPropertySet,
        __FIAsyncOperationCompletedHandler_1_Windows__CGraphics__CImaging__CBitmapPropertySet,
        IID___FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapPropertySet,
        __FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Graphics.Imaging.BitmapPropertySet>" )

/* ============================================================================
 * Local IBuffer + IBufferByteAccess Helper
 * ============================================================================ */

struct local_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
    BOOL owns_data;
};

static inline struct local_buffer *lbuf_from_IBuffer( IBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct local_buffer, IBuffer_iface );
}

static inline struct local_buffer *lbuf_from_access( IBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct local_buffer, IBufferByteAccess_iface );
}

static inline struct local_buffer *lbuf_from_agile( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct local_buffer, IAgileObject_iface );
}

static HRESULT WINAPI lbuf_QueryInterface( IBuffer *iface, REFIID iid, void **out )
{
    struct local_buffer *impl = lbuf_from_IBuffer( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBuffer ))
    {
        *out = &impl->IBuffer_iface;
        IBuffer_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBufferByteAccess ))
    {
        *out = &impl->IBufferByteAccess_iface;
        IBufferByteAccess_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI lbuf_AddRef( IBuffer *iface )
{
    return InterlockedIncrement( &lbuf_from_IBuffer( iface )->ref );
}

static ULONG WINAPI lbuf_Release( IBuffer *iface )
{
    struct local_buffer *impl = lbuf_from_IBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->owns_data) free( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lbuf_GetIids( IBuffer *iface, ULONG *count, IID **iids )
{
    const IID supported[] = { IID_IBuffer };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI lbuf_GetRuntimeClassName( IBuffer *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Storage.Streams.Buffer";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI lbuf_GetTrustLevel( IBuffer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lbuf_get_Capacity( IBuffer *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = lbuf_from_IBuffer( iface )->capacity;
    return S_OK;
}

static HRESULT WINAPI lbuf_get_Length( IBuffer *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = lbuf_from_IBuffer( iface )->length;
    return S_OK;
}

static HRESULT WINAPI lbuf_put_Length( IBuffer *iface, UINT32 value )
{
    struct local_buffer *impl = lbuf_from_IBuffer( iface );
    if (value > impl->capacity) return E_INVALIDARG;
    impl->length = value;
    return S_OK;
}

static const struct IBufferVtbl lbuf_vtbl =
{
    lbuf_QueryInterface, lbuf_AddRef, lbuf_Release,
    lbuf_GetIids, lbuf_GetRuntimeClassName, lbuf_GetTrustLevel,
    lbuf_get_Capacity, lbuf_get_Length, lbuf_put_Length,
};

static HRESULT WINAPI lbuf_access_QueryInterface( IBufferByteAccess *iface, REFIID iid, void **out )
{
    return IBuffer_QueryInterface( &lbuf_from_access( iface )->IBuffer_iface, iid, out );
}

static ULONG WINAPI lbuf_access_AddRef( IBufferByteAccess *iface )
{
    return IBuffer_AddRef( &lbuf_from_access( iface )->IBuffer_iface );
}

static ULONG WINAPI lbuf_access_Release( IBufferByteAccess *iface )
{
    return IBuffer_Release( &lbuf_from_access( iface )->IBuffer_iface );
}

static HRESULT WINAPI lbuf_access_Buffer( IBufferByteAccess *iface, BYTE **value )
{
    if (!value) return E_POINTER;
    *value = lbuf_from_access( iface )->data;
    return S_OK;
}

static const struct IBufferByteAccessVtbl lbuf_access_vtbl =
{
    lbuf_access_QueryInterface, lbuf_access_AddRef, lbuf_access_Release, lbuf_access_Buffer,
};

static HRESULT WINAPI lbuf_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    return IBuffer_QueryInterface( &lbuf_from_agile( iface )->IBuffer_iface, iid, out );
}

static ULONG WINAPI lbuf_agile_AddRef( IAgileObject *iface )
{
    return IBuffer_AddRef( &lbuf_from_agile( iface )->IBuffer_iface );
}

static ULONG WINAPI lbuf_agile_Release( IAgileObject *iface )
{
    return IBuffer_Release( &lbuf_from_agile( iface )->IBuffer_iface );
}

static const struct IAgileObjectVtbl lbuf_agile_vtbl =
{
    lbuf_agile_QueryInterface, lbuf_agile_AddRef, lbuf_agile_Release,
};

static IBuffer *create_local_buffer( UINT32 capacity, const BYTE *initial_data, UINT32 initial_len )
{
    struct local_buffer *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return NULL;
    impl->data = malloc( capacity ? capacity : 1 );
    if (!impl->data) { free( impl ); return NULL; }
    impl->IBuffer_iface.lpVtbl = &lbuf_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &lbuf_access_vtbl;
    impl->IAgileObject_iface.lpVtbl = &lbuf_agile_vtbl;
    impl->ref = 1;
    impl->capacity = capacity;
    impl->length = initial_len <= capacity ? initial_len : capacity;
    impl->owns_data = TRUE;
    if (initial_data && impl->length)
        memcpy( impl->data, initial_data, impl->length );
    return &impl->IBuffer_iface;
}

/* ============================================================================
 * Synchronous Wait Helpers for IRandomAccessStream Async Calls
 * ============================================================================ */

struct read_wait_handler
{
    __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 iface;
    LONG ref;
    HANDLE event;
};

static HRESULT WINAPI read_wait_QI(
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 ))
    {
        *out = iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI read_wait_AddRef(
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface )
{
    struct read_wait_handler *impl = CONTAINING_RECORD( iface, struct read_wait_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI read_wait_Release(
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface )
{
    struct read_wait_handler *impl = CONTAINING_RECORD( iface, struct read_wait_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->event) CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI read_wait_Invoke(
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *op,
        AsyncStatus status )
{
    struct read_wait_handler *impl = CONTAINING_RECORD( iface, struct read_wait_handler, iface );
    SetEvent( impl->event );
    return S_OK;
}

static const __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32Vtbl
read_wait_vtbl =
{
    read_wait_QI, read_wait_AddRef, read_wait_Release, read_wait_Invoke,
};

struct write_wait_handler
{
    __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 iface;
    LONG ref;
    HANDLE event;
};

static HRESULT WINAPI write_wait_QI(
        __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 *iface,
        REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 ))
    {
        *out = iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI write_wait_AddRef(
        __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 *iface )
{
    struct write_wait_handler *impl = CONTAINING_RECORD( iface, struct write_wait_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI write_wait_Release(
        __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 *iface )
{
    struct write_wait_handler *impl = CONTAINING_RECORD( iface, struct write_wait_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->event) CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI write_wait_Invoke(
        __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 *iface,
        __FIAsyncOperationWithProgress_2_UINT32_UINT32 *op,
        AsyncStatus status )
{
    struct write_wait_handler *impl = CONTAINING_RECORD( iface, struct write_wait_handler, iface );
    SetEvent( impl->event );
    return S_OK;
}

static const __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32Vtbl write_wait_vtbl =
{
    write_wait_QI, write_wait_AddRef, write_wait_Release, write_wait_Invoke,
};

struct bool_wait_handler
{
    __FIAsyncOperationCompletedHandler_1_boolean iface;
    LONG ref;
    HANDLE event;
};

static HRESULT WINAPI bool_wait_QI(
        __FIAsyncOperationCompletedHandler_1_boolean *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationCompletedHandler_1_boolean ))
    {
        *out = iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bool_wait_AddRef( __FIAsyncOperationCompletedHandler_1_boolean *iface )
{
    struct bool_wait_handler *impl = CONTAINING_RECORD( iface, struct bool_wait_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI bool_wait_Release( __FIAsyncOperationCompletedHandler_1_boolean *iface )
{
    struct bool_wait_handler *impl = CONTAINING_RECORD( iface, struct bool_wait_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->event) CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bool_wait_Invoke(
        __FIAsyncOperationCompletedHandler_1_boolean *iface,
        __FIAsyncOperation_1_boolean *op, AsyncStatus status )
{
    struct bool_wait_handler *impl = CONTAINING_RECORD( iface, struct bool_wait_handler, iface );
    SetEvent( impl->event );
    return S_OK;
}

static const __FIAsyncOperationCompletedHandler_1_booleanVtbl bool_wait_vtbl =
{
    bool_wait_QI, bool_wait_AddRef, bool_wait_Release, bool_wait_Invoke,
};

static HRESULT wait_read_op(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *op,
        IBuffer **result )
{
    IAsyncInfo *info = NULL;
    AsyncStatus status = Started;
    HRESULT hr;

    if (SUCCEEDED( op->lpVtbl->QueryInterface( op, &IID_IAsyncInfo, (void **)&info ) ))
    {
        IAsyncInfo_get_Status( info, &status );
        IAsyncInfo_Release( info );
    }
    if (status == Started)
    {
        struct read_wait_handler *h = calloc( 1, sizeof(*h) );
        if (!h) return E_OUTOFMEMORY;
        h->iface.lpVtbl = &read_wait_vtbl;
        h->ref = 1;
        h->event = CreateEventW( NULL, TRUE, FALSE, NULL );
        hr = op->lpVtbl->put_Completed( op, &h->iface );
        if (SUCCEEDED( hr ))
            WaitForSingleObject( h->event, 30000 );
        read_wait_Release( &h->iface );
    }
    return op->lpVtbl->GetResults( op, result );
}

static HRESULT wait_write_op( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *op, UINT32 *written )
{
    IAsyncInfo *info = NULL;
    AsyncStatus status = Started;
    HRESULT hr;

    if (SUCCEEDED( op->lpVtbl->QueryInterface( op, &IID_IAsyncInfo, (void **)&info ) ))
    {
        IAsyncInfo_get_Status( info, &status );
        IAsyncInfo_Release( info );
    }
    if (status == Started)
    {
        struct write_wait_handler *h = calloc( 1, sizeof(*h) );
        if (!h) return E_OUTOFMEMORY;
        h->iface.lpVtbl = &write_wait_vtbl;
        h->ref = 1;
        h->event = CreateEventW( NULL, TRUE, FALSE, NULL );
        hr = op->lpVtbl->put_Completed( op, &h->iface );
        if (SUCCEEDED( hr ))
            WaitForSingleObject( h->event, 30000 );
        write_wait_Release( &h->iface );
    }
    return op->lpVtbl->GetResults( op, written );
}

static HRESULT wait_bool_op( __FIAsyncOperation_1_boolean *op, boolean *result )
{
    IAsyncInfo *info = NULL;
    AsyncStatus status = Started;
    HRESULT hr;

    if (SUCCEEDED( op->lpVtbl->QueryInterface( op, &IID_IAsyncInfo, (void **)&info ) ))
    {
        IAsyncInfo_get_Status( info, &status );
        IAsyncInfo_Release( info );
    }
    if (status == Started)
    {
        struct bool_wait_handler *h = calloc( 1, sizeof(*h) );
        if (!h) return E_OUTOFMEMORY;
        h->iface.lpVtbl = &bool_wait_vtbl;
        h->ref = 1;
        h->event = CreateEventW( NULL, TRUE, FALSE, NULL );
        hr = op->lpVtbl->put_Completed( op, &h->iface );
        if (SUCCEEDED( hr ))
            WaitForSingleObject( h->event, 30000 );
        bool_wait_Release( &h->iface );
    }
    return op->lpVtbl->GetResults( op, result );
}

/* ============================================================================
 * IRandomAccessStream <-> COM IStream Adapter
 * ============================================================================ */

struct ras_istream
{
    IStream IStream_iface;
    LONG ref;
    IRandomAccessStream *ras;
    IInputStream *input;
    IOutputStream *output;
};

static inline struct ras_istream *ras_from_IStream( IStream *iface )
{
    return CONTAINING_RECORD( iface, struct ras_istream, IStream_iface );
}

static HRESULT create_ras_istream( IRandomAccessStream *ras, IStream **out );

static HRESULT WINAPI ras_istream_QueryInterface( IStream *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_ISequentialStream ) ||
        IsEqualGUID( iid, &IID_IStream ))
    {
        *out = iface;
        IStream_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI ras_istream_AddRef( IStream *iface )
{
    return InterlockedIncrement( &ras_from_IStream( iface )->ref );
}

static ULONG WINAPI ras_istream_Release( IStream *iface )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->input) IInputStream_Release( impl->input );
        if (impl->output) IOutputStream_Release( impl->output );
        if (impl->ras) IRandomAccessStream_Release( impl->ras );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ras_istream_Read( IStream *iface, void *pv, ULONG cb, ULONG *pcbRead )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    IBuffer *buf = NULL, *res_buf = NULL;
    IBufferByteAccess *access = NULL;
    __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *op = NULL;
    BYTE *src = NULL;
    UINT32 len = 0;
    HRESULT hr;

    if (pcbRead) *pcbRead = 0;
    if (!pv && cb) return STG_E_INVALIDPOINTER;
    if (!cb) return S_OK;
    if (!impl->input) return STG_E_ACCESSDENIED;

    buf = create_local_buffer( cb, NULL, 0 );
    if (!buf) return E_OUTOFMEMORY;

    hr = IInputStream_ReadAsync( impl->input, buf, cb, InputStreamOptions_None, &op );
    if (SUCCEEDED( hr ) && op)
    {
        hr = wait_read_op( op, &res_buf );
        op->lpVtbl->Release( op );
    }
    if (SUCCEEDED( hr ))
    {
        IBuffer *use_buf = res_buf ? res_buf : buf;
        hr = IBuffer_get_Length( use_buf, &len );
        if (SUCCEEDED( hr ) && len > 0)
        {
            hr = IBuffer_QueryInterface( use_buf, &IID_IBufferByteAccess, (void **)&access );
            if (SUCCEEDED( hr ))
            {
                hr = IBufferByteAccess_Buffer( access, &src );
                if (SUCCEEDED( hr ) && src)
                {
                    if (len > cb) len = cb;
                    memcpy( pv, src, len );
                    if (pcbRead) *pcbRead = len;
                }
                IBufferByteAccess_Release( access );
            }
        }
    }
    if (res_buf) IBuffer_Release( res_buf );
    IBuffer_Release( buf );

    if (FAILED( hr )) return hr;
    return (len < cb) ? S_FALSE : S_OK;
}

static HRESULT WINAPI ras_istream_Write( IStream *iface, const void *pv, ULONG cb, ULONG *pcbWritten )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    IBuffer *buf = NULL;
    __FIAsyncOperationWithProgress_2_UINT32_UINT32 *op = NULL;
    UINT32 written = 0;
    HRESULT hr;

    if (pcbWritten) *pcbWritten = 0;
    if (!pv && cb) return STG_E_INVALIDPOINTER;
    if (!cb) return S_OK;
    if (!impl->output) return STG_E_ACCESSDENIED;

    buf = create_local_buffer( cb, (const BYTE *)pv, cb );
    if (!buf) return E_OUTOFMEMORY;

    hr = IOutputStream_WriteAsync( impl->output, buf, &op );
    if (SUCCEEDED( hr ) && op)
    {
        hr = wait_write_op( op, &written );
        op->lpVtbl->Release( op );
    }
    IBuffer_Release( buf );

    if (SUCCEEDED( hr ) && pcbWritten) *pcbWritten = written;
    return hr;
}

static HRESULT WINAPI ras_istream_Seek( IStream *iface, LARGE_INTEGER dlibMove, DWORD dwOrigin,
        ULARGE_INTEGER *plibNewPosition )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    UINT64 base = 0;
    INT64 target;
    HRESULT hr;

    switch (dwOrigin)
    {
    case STREAM_SEEK_SET:
        base = 0;
        break;
    case STREAM_SEEK_CUR:
        hr = IRandomAccessStream_get_Position( impl->ras, &base );
        if (FAILED( hr )) return hr;
        break;
    case STREAM_SEEK_END:
        hr = IRandomAccessStream_get_Size( impl->ras, &base );
        if (FAILED( hr )) return hr;
        break;
    default:
        return STG_E_INVALIDFUNCTION;
    }

    target = (INT64)base + dlibMove.QuadPart;
    if (target < 0) return STG_E_INVALIDFUNCTION;

    hr = IRandomAccessStream_Seek( impl->ras, (UINT64)target );
    if (SUCCEEDED( hr ) && plibNewPosition)
        plibNewPosition->QuadPart = (UINT64)target;
    return hr;
}

static HRESULT WINAPI ras_istream_SetSize( IStream *iface, ULARGE_INTEGER libNewSize )
{
    return IRandomAccessStream_put_Size( ras_from_IStream( iface )->ras, libNewSize.QuadPart );
}

static HRESULT WINAPI ras_istream_CopyTo( IStream *iface, IStream *pstm, ULARGE_INTEGER cb,
        ULARGE_INTEGER *pcbRead, ULARGE_INTEGER *pcbWritten )
{
    BYTE chunk[4096];
    UINT64 remaining = cb.QuadPart;
    UINT64 total_read = 0, total_written = 0;
    HRESULT hr = S_OK;

    if (!pstm) return STG_E_INVALIDPOINTER;
    while (remaining > 0)
    {
        ULONG to_read = remaining > sizeof(chunk) ? sizeof(chunk) : (ULONG)remaining;
        ULONG got = 0, put = 0;
        hr = IStream_Read( iface, chunk, to_read, &got );
        if (FAILED( hr ) || !got) break;
        total_read += got;
        remaining -= got;
        hr = IStream_Write( pstm, chunk, got, &put );
        total_written += put;
        if (FAILED( hr )) break;
    }
    if (pcbRead) pcbRead->QuadPart = total_read;
    if (pcbWritten) pcbWritten->QuadPart = total_written;
    return SUCCEEDED( hr ) ? S_OK : hr;
}

static HRESULT WINAPI ras_istream_Commit( IStream *iface, DWORD grfCommitFlags )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    __FIAsyncOperation_1_boolean *op = NULL;
    boolean ok = FALSE;
    HRESULT hr;

    if (!impl->output) return S_OK;
    hr = IOutputStream_FlushAsync( impl->output, &op );
    if (SUCCEEDED( hr ) && op)
    {
        hr = wait_bool_op( op, &ok );
        op->lpVtbl->Release( op );
    }
    return hr;
}

static HRESULT WINAPI ras_istream_Revert( IStream *iface )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI ras_istream_LockRegion( IStream *iface, ULARGE_INTEGER libOffset,
        ULARGE_INTEGER cb, DWORD dwLockType )
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI ras_istream_UnlockRegion( IStream *iface, ULARGE_INTEGER libOffset,
        ULARGE_INTEGER cb, DWORD dwLockType )
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI ras_istream_Stat( IStream *iface, STATSTG *pstatstg, DWORD grfStatFlag )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    UINT64 size = 0;
    HRESULT hr;

    if (!pstatstg) return STG_E_INVALIDPOINTER;
    memset( pstatstg, 0, sizeof(*pstatstg) );
    hr = IRandomAccessStream_get_Size( impl->ras, &size );
    if (FAILED( hr )) return hr;

    pstatstg->type = STGTY_STREAM;
    pstatstg->cbSize.QuadPart = size;
    return S_OK;
}

static HRESULT WINAPI ras_istream_Clone( IStream *iface, IStream **ppstm )
{
    struct ras_istream *impl = ras_from_IStream( iface );
    IRandomAccessStream *cloned = NULL;
    HRESULT hr;

    if (!ppstm) return STG_E_INVALIDPOINTER;
    *ppstm = NULL;

    hr = IRandomAccessStream_CloneStream( impl->ras, &cloned );
    if (FAILED( hr )) return hr;
    hr = create_ras_istream( cloned, ppstm );
    IRandomAccessStream_Release( cloned );
    return hr;
}

static const struct IStreamVtbl ras_istream_vtbl =
{
    ras_istream_QueryInterface,
    ras_istream_AddRef,
    ras_istream_Release,
    ras_istream_Read,
    ras_istream_Write,
    ras_istream_Seek,
    ras_istream_SetSize,
    ras_istream_CopyTo,
    ras_istream_Commit,
    ras_istream_Revert,
    ras_istream_LockRegion,
    ras_istream_UnlockRegion,
    ras_istream_Stat,
    ras_istream_Clone,
};

static HRESULT create_ras_istream( IRandomAccessStream *ras, IStream **out )
{
    struct ras_istream *impl;
    if (!ras || !out) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStream_iface.lpVtbl = &ras_istream_vtbl;
    impl->ref = 1;
    impl->ras = ras;
    IRandomAccessStream_AddRef( ras );
    IRandomAccessStream_QueryInterface( ras, &IID_IInputStream, (void **)&impl->input );
    IRandomAccessStream_QueryInterface( ras, &IID_IOutputStream, (void **)&impl->output );
    *out = &impl->IStream_iface;
    return S_OK;
}

/* ============================================================================
 * Completed Async Helpers for ImageStream (ReadAsync / WriteAsync / FlushAsync)
 * ============================================================================ */

struct img_read_op
{
    __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 iface;
    IAsyncInfo IAsyncInfo_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 id;
    IBuffer *result;
    __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *completed;
    __FIAsyncOperationProgressHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *progress;
};

static inline struct img_read_op *img_read_from_iface(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface )
{
    return CONTAINING_RECORD( iface, struct img_read_op, iface );
}

static HRESULT WINAPI img_read_QI(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        REFIID iid, void **out )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 ))
    {
        *out = &impl->iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI img_read_AddRef(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface )
{
    return InterlockedIncrement( &img_read_from_iface( iface )->ref );
}

static ULONG WINAPI img_read_Release(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IBuffer_Release( impl->result );
        if (impl->completed) impl->completed->lpVtbl->Release( impl->completed );
        if (impl->progress) impl->progress->lpVtbl->Release( impl->progress );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI img_read_GetIids(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI img_read_GetRuntimeClassName(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, UInt32>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI img_read_GetTrustLevel(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI img_read_put_Progress(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        __FIAsyncOperationProgressHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *handler )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    if (impl->progress) impl->progress->lpVtbl->Release( impl->progress );
    impl->progress = handler;
    if (handler) handler->lpVtbl->AddRef( handler );
    return S_OK;
}

static HRESULT WINAPI img_read_get_Progress(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        __FIAsyncOperationProgressHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **handler )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    *handler = impl->progress;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI img_read_put_Completed(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *handler )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    if (impl->completed) return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    impl->completed = handler;
    if (handler)
    {
        handler->lpVtbl->AddRef( handler );
        iface->lpVtbl->AddRef( iface );
        handler->lpVtbl->Invoke( handler, iface, Completed );
        iface->lpVtbl->Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI img_read_get_Completed(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **handler )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    *handler = impl->completed;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI img_read_GetResults(
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *iface,
        IBuffer **results )
{
    struct img_read_op *impl = img_read_from_iface( iface );
    if (!results) return E_POINTER;
    *results = impl->result;
    if (*results) IBuffer_AddRef( *results );
    return S_OK;
}

static const __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32Vtbl img_read_vtbl =
{
    img_read_QI, img_read_AddRef, img_read_Release,
    img_read_GetIids, img_read_GetRuntimeClassName, img_read_GetTrustLevel,
    img_read_put_Progress, img_read_get_Progress,
    img_read_put_Completed, img_read_get_Completed, img_read_GetResults,
};

DEFINE_IINSPECTABLE_( img_read_info, IAsyncInfo, struct img_read_op, img_read_from_info,
                      IAsyncInfo_iface, &impl->iface )

static HRESULT WINAPI img_read_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    *id = img_read_from_info( iface )->id; return S_OK;
}
static HRESULT WINAPI img_read_info_get_Status( IAsyncInfo *iface, AsyncStatus *s )
{
    *s = Completed; return S_OK;
}
static HRESULT WINAPI img_read_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *hr )
{
    *hr = S_OK; return S_OK;
}
static HRESULT WINAPI img_read_info_Cancel( IAsyncInfo *iface ) { return S_OK; }
static HRESULT WINAPI img_read_info_Close( IAsyncInfo *iface ) { return S_OK; }

static const struct IAsyncInfoVtbl img_read_info_vtbl =
{
    img_read_info_QueryInterface, img_read_info_AddRef, img_read_info_Release,
    img_read_info_GetIids, img_read_info_GetRuntimeClassName, img_read_info_GetTrustLevel,
    img_read_info_get_Id, img_read_info_get_Status, img_read_info_get_ErrorCode,
    img_read_info_Cancel, img_read_info_Close,
};

static HRESULT WINAPI img_read_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct img_read_op *impl = CONTAINING_RECORD( iface, struct img_read_op, IAgileObject_iface );
    return img_read_QI( &impl->iface, iid, out );
}
static ULONG WINAPI img_read_agile_AddRef( IAgileObject *iface )
{
    struct img_read_op *impl = CONTAINING_RECORD( iface, struct img_read_op, IAgileObject_iface );
    return img_read_AddRef( &impl->iface );
}
static ULONG WINAPI img_read_agile_Release( IAgileObject *iface )
{
    struct img_read_op *impl = CONTAINING_RECORD( iface, struct img_read_op, IAgileObject_iface );
    return img_read_Release( &impl->iface );
}
static const struct IAgileObjectVtbl img_read_agile_vtbl =
{
    img_read_agile_QI, img_read_agile_AddRef, img_read_agile_Release,
};

/* ============================================================================
 * Windows.Graphics.Imaging.ImageStream (read-only memory-backed stream)
 * ============================================================================ */

struct image_stream
{
    IRandomAccessStreamWithContentType IRandomAccessStreamWithContentType_iface;
    IContentTypeProvider IContentTypeProvider_iface;
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    BOOL closed;
    HSTRING content_type;
    BYTE *data;
    UINT64 size;
    UINT64 pos;
};

static inline struct image_stream *impl_from_ImageStream( IRandomAccessStreamWithContentType *iface )
{
    return CONTAINING_RECORD( iface, struct image_stream, IRandomAccessStreamWithContentType_iface );
}

static HRESULT create_image_stream( const BYTE *bytes, UINT64 size, const WCHAR *content_type,
        IRandomAccessStreamWithContentType **out );

static HRESULT WINAPI image_stream_QueryInterface( IRandomAccessStreamWithContentType *iface,
        REFIID iid, void **out )
{
    struct image_stream *impl = impl_from_ImageStream( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IRandomAccessStreamWithContentType ))
    {
        *out = &impl->IRandomAccessStreamWithContentType_iface;
        IRandomAccessStreamWithContentType_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IContentTypeProvider ))
    {
        *out = &impl->IContentTypeProvider_iface;
        IContentTypeProvider_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IRandomAccessStream ))
    {
        *out = &impl->IRandomAccessStream_iface;
        IRandomAccessStream_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        IInputStream_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
        IOutputStream_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI image_stream_AddRef( IRandomAccessStreamWithContentType *iface )
{
    return InterlockedIncrement( &impl_from_ImageStream( iface )->ref );
}

static ULONG WINAPI image_stream_Release( IRandomAccessStreamWithContentType *iface )
{
    struct image_stream *impl = impl_from_ImageStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->content_type );
        free( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI image_stream_GetIids( IRandomAccessStreamWithContentType *iface,
        ULONG *count, IID **iids )
{
    const IID supported[] =
    {
        IID_IRandomAccessStreamWithContentType,
        IID_IContentTypeProvider,
        IID_IRandomAccessStream,
        IID_IInputStream,
        IID_IOutputStream,
        IID_IClosable,
    };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI image_stream_GetRuntimeClassName( IRandomAccessStreamWithContentType *iface,
        HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_ImageStream,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_ImageStream ), name );
}

static HRESULT WINAPI image_stream_GetTrustLevel( IRandomAccessStreamWithContentType *iface,
        TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const struct IRandomAccessStreamWithContentTypeVtbl image_stream_vtbl =
{
    image_stream_QueryInterface, image_stream_AddRef, image_stream_Release,
    image_stream_GetIids, image_stream_GetRuntimeClassName, image_stream_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( img_stream_ctype, IContentTypeProvider, struct image_stream,
                      img_from_ctype, IContentTypeProvider_iface, &impl->IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI img_stream_ctype_get_ContentType( IContentTypeProvider *iface, HSTRING *value )
{
    struct image_stream *impl = img_from_ctype( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->content_type, value );
}

static const struct IContentTypeProviderVtbl img_stream_ctype_vtbl =
{
    img_stream_ctype_QueryInterface, img_stream_ctype_AddRef, img_stream_ctype_Release,
    img_stream_ctype_GetIids, img_stream_ctype_GetRuntimeClassName, img_stream_ctype_GetTrustLevel,
    img_stream_ctype_get_ContentType,
};

DEFINE_IINSPECTABLE_( img_stream_ras, IRandomAccessStream, struct image_stream,
                      img_from_ras, IRandomAccessStream_iface, &impl->IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI img_stream_ras_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct image_stream *impl = img_from_ras( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *value = impl->size;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI img_stream_ras_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    return E_ACCESSDENIED;
}

static HRESULT WINAPI img_stream_ras_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position,
        IInputStream **stream )
{
    struct image_stream *impl = img_from_ras( iface );
    IRandomAccessStreamWithContentType *clone = NULL;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    hr = create_image_stream( impl->data, impl->size,
                              WindowsGetStringRawBuffer( impl->content_type, NULL ), &clone );
    ReleaseSRWLockShared( &impl->lock );
    if (FAILED( hr )) return hr;
    impl_from_ImageStream( clone )->pos = position;
    hr = IRandomAccessStreamWithContentType_QueryInterface( clone, &IID_IInputStream, (void **)stream );
    IRandomAccessStreamWithContentType_Release( clone );
    return hr;
}

static HRESULT WINAPI img_stream_ras_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position,
        IOutputStream **stream )
{
    if (!stream) return E_POINTER;
    *stream = NULL;
    return E_ACCESSDENIED;
}

static HRESULT WINAPI img_stream_ras_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct image_stream *impl = img_from_ras( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *value = impl->pos;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI img_stream_ras_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct image_stream *impl = img_from_ras( iface );
    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return RO_E_CLOSED; }
    impl->pos = position;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI img_stream_ras_CloneStream( IRandomAccessStream *iface,
        IRandomAccessStream **stream )
{
    struct image_stream *impl = img_from_ras( iface );
    IRandomAccessStreamWithContentType *clone = NULL;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    hr = create_image_stream( impl->data, impl->size,
                              WindowsGetStringRawBuffer( impl->content_type, NULL ), &clone );
    ReleaseSRWLockShared( &impl->lock );
    if (FAILED( hr )) return hr;
    hr = IRandomAccessStreamWithContentType_QueryInterface( clone, &IID_IRandomAccessStream, (void **)stream );
    IRandomAccessStreamWithContentType_Release( clone );
    return hr;
}

static HRESULT WINAPI img_stream_ras_get_CanRead( IRandomAccessStream *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI img_stream_ras_get_CanWrite( IRandomAccessStream *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const struct IRandomAccessStreamVtbl img_stream_ras_vtbl =
{
    img_stream_ras_QueryInterface, img_stream_ras_AddRef, img_stream_ras_Release,
    img_stream_ras_GetIids, img_stream_ras_GetRuntimeClassName, img_stream_ras_GetTrustLevel,
    img_stream_ras_get_Size, img_stream_ras_put_Size,
    img_stream_ras_GetInputStreamAt, img_stream_ras_GetOutputStreamAt,
    img_stream_ras_get_Position, img_stream_ras_Seek, img_stream_ras_CloneStream,
    img_stream_ras_get_CanRead, img_stream_ras_get_CanWrite,
};

DEFINE_IINSPECTABLE_( img_stream_in, IInputStream, struct image_stream,
                      img_from_in, IInputStream_iface, &impl->IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI img_stream_in_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options,
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **operation )
{
    struct image_stream *impl = img_from_in( iface );
    struct img_read_op *op;
    IBufferByteAccess *access = NULL;
    BYTE *dst = NULL;
    UINT32 cap = 0, to_copy = 0;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_INVALIDARG;

    hr = IBuffer_get_Capacity( buffer, &cap );
    if (FAILED( hr )) return hr;
    if (count > cap) count = cap;

    hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access );
    if (FAILED( hr )) return hr;
    hr = IBufferByteAccess_Buffer( access, &dst );
    IBufferByteAccess_Release( access );
    if (FAILED( hr )) return hr;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return RO_E_CLOSED;
    }
    if (impl->pos < impl->size)
    {
        UINT64 avail = impl->size - impl->pos;
        to_copy = avail < count ? (UINT32)avail : count;
        if (to_copy && dst)
            memcpy( dst, impl->data + impl->pos, to_copy );
        impl->pos += to_copy;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    IBuffer_put_Length( buffer, to_copy );

    if (!(op = calloc( 1, sizeof(*op) ))) return E_OUTOFMEMORY;
    op->iface.lpVtbl = &img_read_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &img_read_info_vtbl;
    op->IAgileObject_iface.lpVtbl = &img_read_agile_vtbl;
    op->ref = 1;
    op->id = (UINT32)InterlockedIncrement( &imaging_next_async_id );
    op->result = buffer;
    IBuffer_AddRef( buffer );
    *operation = &op->iface;
    return S_OK;
}

static const struct IInputStreamVtbl img_stream_in_vtbl =
{
    img_stream_in_QueryInterface, img_stream_in_AddRef, img_stream_in_Release,
    img_stream_in_GetIids, img_stream_in_GetRuntimeClassName, img_stream_in_GetTrustLevel,
    img_stream_in_ReadAsync,
};

DEFINE_IINSPECTABLE_( img_stream_out, IOutputStream, struct image_stream,
                      img_from_out, IOutputStream_iface, &impl->IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI img_stream_out_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        __FIAsyncOperationWithProgress_2_UINT32_UINT32 **operation )
{
    if (operation) *operation = NULL;
    return E_ACCESSDENIED;
}

static HRESULT WINAPI img_stream_out_FlushAsync( IOutputStream *iface,
        __FIAsyncOperation_1_boolean **operation )
{
    if (operation) *operation = NULL;
    return E_ACCESSDENIED;
}

static const struct IOutputStreamVtbl img_stream_out_vtbl =
{
    img_stream_out_QueryInterface, img_stream_out_AddRef, img_stream_out_Release,
    img_stream_out_GetIids, img_stream_out_GetRuntimeClassName, img_stream_out_GetTrustLevel,
    img_stream_out_WriteAsync, img_stream_out_FlushAsync,
};

DEFINE_IINSPECTABLE_( img_stream_closable, IClosable, struct image_stream,
                      img_from_closable, IClosable_iface, &impl->IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI img_stream_closable_Close( IClosable *iface )
{
    struct image_stream *impl = img_from_closable( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IClosableVtbl img_stream_closable_vtbl =
{
    img_stream_closable_QueryInterface, img_stream_closable_AddRef, img_stream_closable_Release,
    img_stream_closable_GetIids, img_stream_closable_GetRuntimeClassName, img_stream_closable_GetTrustLevel,
    img_stream_closable_Close,
};

static HRESULT WINAPI img_stream_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct image_stream *impl = CONTAINING_RECORD( iface, struct image_stream, IAgileObject_iface );
    return image_stream_QueryInterface( &impl->IRandomAccessStreamWithContentType_iface, iid, out );
}
static ULONG WINAPI img_stream_agile_AddRef( IAgileObject *iface )
{
    struct image_stream *impl = CONTAINING_RECORD( iface, struct image_stream, IAgileObject_iface );
    return image_stream_AddRef( &impl->IRandomAccessStreamWithContentType_iface );
}
static ULONG WINAPI img_stream_agile_Release( IAgileObject *iface )
{
    struct image_stream *impl = CONTAINING_RECORD( iface, struct image_stream, IAgileObject_iface );
    return image_stream_Release( &impl->IRandomAccessStreamWithContentType_iface );
}
static const struct IAgileObjectVtbl img_stream_agile_vtbl =
{
    img_stream_agile_QI, img_stream_agile_AddRef, img_stream_agile_Release,
};

static HRESULT create_image_stream( const BYTE *bytes, UINT64 size, const WCHAR *content_type,
        IRandomAccessStreamWithContentType **out )
{
    struct image_stream *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    if (size)
    {
        if (!(impl->data = malloc( (size_t)size ))) { free( impl ); return E_OUTOFMEMORY; }
        memcpy( impl->data, bytes, (size_t)size );
    }
    if (content_type && *content_type)
        WindowsCreateString( content_type, wcslen( content_type ), &impl->content_type );
    impl->IRandomAccessStreamWithContentType_iface.lpVtbl = &image_stream_vtbl;
    impl->IContentTypeProvider_iface.lpVtbl = &img_stream_ctype_vtbl;
    impl->IRandomAccessStream_iface.lpVtbl = &img_stream_ras_vtbl;
    impl->IInputStream_iface.lpVtbl = &img_stream_in_vtbl;
    impl->IOutputStream_iface.lpVtbl = &img_stream_out_vtbl;
    impl->IClosable_iface.lpVtbl = &img_stream_closable_vtbl;
    impl->IAgileObject_iface.lpVtbl = &img_stream_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->size = size;
    *out = &impl->IRandomAccessStreamWithContentType_iface;
    return S_OK;
}

/* ============================================================================
 * IVectorView<HSTRING> Helper (for BitmapCodecInformation)
 * ============================================================================ */

struct hstring_vector_view
{
    __FIVectorView_1_HSTRING IVectorView_iface;
    __FIIterable_1_HSTRING IIterable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 count;
    HSTRING *items;
};

struct hstring_iterator
{
    __FIIterator_1_HSTRING IIterator_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    struct hstring_vector_view *view;
    UINT32 index;
};

static inline struct hstring_vector_view *hsvv_from_iface( __FIVectorView_1_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct hstring_vector_view, IVectorView_iface );
}

static HRESULT WINAPI hs_iter_QI( __FIIterator_1_HSTRING *iface, REFIID iid, void **out )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIIterator_1_HSTRING ))
    {
        *out = &impl->IIterator_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI hs_iter_AddRef( __FIIterator_1_HSTRING *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface )->ref );
}

static ULONG WINAPI hs_iter_Release( __FIIterator_1_HSTRING *iface )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        impl->view->IVectorView_iface.lpVtbl->Release( &impl->view->IVectorView_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI hs_iter_GetIids( __FIIterator_1_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID___FIIterator_1_HSTRING };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI hs_iter_GetRuntimeClassName( __FIIterator_1_HSTRING *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<String>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI hs_iter_GetTrustLevel( __FIIterator_1_HSTRING *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI hs_iter_get_Current( __FIIterator_1_HSTRING *iface, HSTRING *value )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    if (impl->index >= impl->view->count) return E_BOUNDS;
    return WindowsDuplicateString( impl->view->items[impl->index], value );
}

static HRESULT WINAPI hs_iter_get_HasCurrent( __FIIterator_1_HSTRING *iface, boolean *value )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    *value = impl->index < impl->view->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI hs_iter_MoveNext( __FIIterator_1_HSTRING *iface, boolean *value )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->view->count) impl->index++;
    *value = impl->index < impl->view->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI hs_iter_GetMany( __FIIterator_1_HSTRING *iface, UINT32 size, HSTRING *items, UINT32 *actual )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IIterator_iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < size && impl->index < impl->view->count)
    {
        WindowsDuplicateString( impl->view->items[impl->index++], &items[n++] );
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1_HSTRINGVtbl hs_iter_vtbl =
{
    hs_iter_QI, hs_iter_AddRef, hs_iter_Release,
    hs_iter_GetIids, hs_iter_GetRuntimeClassName, hs_iter_GetTrustLevel,
    hs_iter_get_Current, hs_iter_get_HasCurrent, hs_iter_MoveNext, hs_iter_GetMany,
};

static HRESULT WINAPI hs_iter_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IAgileObject_iface );
    return hs_iter_QI( &impl->IIterator_iface, iid, out );
}
static ULONG WINAPI hs_iter_agile_AddRef( IAgileObject *iface )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IAgileObject_iface );
    return hs_iter_AddRef( &impl->IIterator_iface );
}
static ULONG WINAPI hs_iter_agile_Release( IAgileObject *iface )
{
    struct hstring_iterator *impl = CONTAINING_RECORD( iface, struct hstring_iterator, IAgileObject_iface );
    return hs_iter_Release( &impl->IIterator_iface );
}
static const struct IAgileObjectVtbl hs_iter_agile_vtbl =
{
    hs_iter_agile_QI, hs_iter_agile_AddRef, hs_iter_agile_Release,
};

static HRESULT WINAPI hsvv_QI( __FIVectorView_1_HSTRING *iface, REFIID iid, void **out )
{
    struct hstring_vector_view *impl = hsvv_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIVectorView_1_HSTRING ))
    {
        *out = &impl->IVectorView_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_HSTRING ))
    {
        *out = &impl->IIterable_iface;
        impl->IIterable_iface.lpVtbl->AddRef( &impl->IIterable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI hsvv_AddRef( __FIVectorView_1_HSTRING *iface )
{
    return InterlockedIncrement( &hsvv_from_iface( iface )->ref );
}

static ULONG WINAPI hsvv_Release( __FIVectorView_1_HSTRING *iface )
{
    struct hstring_vector_view *impl = hsvv_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) WindowsDeleteString( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI hsvv_GetIids( __FIVectorView_1_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID___FIVectorView_1_HSTRING, IID___FIIterable_1_HSTRING };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI hsvv_GetRuntimeClassName( __FIVectorView_1_HSTRING *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVectorView`1<String>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI hsvv_GetTrustLevel( __FIVectorView_1_HSTRING *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI hsvv_GetAt( __FIVectorView_1_HSTRING *iface, UINT32 index, HSTRING *value )
{
    struct hstring_vector_view *impl = hsvv_from_iface( iface );
    if (!value) return E_POINTER;
    if (index >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString( impl->items[index], value );
}

static HRESULT WINAPI hsvv_get_Size( __FIVectorView_1_HSTRING *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = hsvv_from_iface( iface )->count;
    return S_OK;
}

static HRESULT WINAPI hsvv_IndexOf( __FIVectorView_1_HSTRING *iface, HSTRING element, UINT32 *index, BOOLEAN *found )
{
    struct hstring_vector_view *impl = hsvv_from_iface( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0; *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        INT32 cmp = 0;
        if (SUCCEEDED( WindowsCompareStringOrdinal( impl->items[i], element, &cmp ) ) && cmp == 0)
        {
            *index = i; *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI hsvv_GetMany( __FIVectorView_1_HSTRING *iface, UINT32 start, UINT32 size,
        HSTRING *items, UINT32 *actual )
{
    struct hstring_vector_view *impl = hsvv_from_iface( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < size && start + n < impl->count)
    {
        WindowsDuplicateString( impl->items[start + n], &items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIVectorView_1_HSTRINGVtbl hsvv_vtbl =
{
    hsvv_QI, hsvv_AddRef, hsvv_Release,
    hsvv_GetIids, hsvv_GetRuntimeClassName, hsvv_GetTrustLevel,
    hsvv_GetAt, hsvv_get_Size, hsvv_IndexOf, hsvv_GetMany,
};

DEFINE_IINSPECTABLE_( hsvv_iter, __FIIterable_1_HSTRING, struct hstring_vector_view,
                      hsvv_from_iter, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI hsvv_iter_First( __FIIterable_1_HSTRING *iface, __FIIterator_1_HSTRING **first )
{
    struct hstring_vector_view *view = hsvv_from_iter( iface );
    struct hstring_iterator *it;
    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &hs_iter_vtbl;
    it->IAgileObject_iface.lpVtbl = &hs_iter_agile_vtbl;
    it->ref = 1;
    it->view = view;
    view->IVectorView_iface.lpVtbl->AddRef( &view->IVectorView_iface );
    *first = &it->IIterator_iface;
    return S_OK;
}

static const __FIIterable_1_HSTRINGVtbl hsvv_iter_vtbl =
{
    hsvv_iter_QueryInterface, hsvv_iter_AddRef, hsvv_iter_Release,
    hsvv_iter_GetIids, hsvv_iter_GetRuntimeClassName, hsvv_iter_GetTrustLevel,
    hsvv_iter_First,
};

static HRESULT WINAPI hsvv_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct hstring_vector_view *impl = CONTAINING_RECORD( iface, struct hstring_vector_view, IAgileObject_iface );
    return hsvv_QI( &impl->IVectorView_iface, iid, out );
}
static ULONG WINAPI hsvv_agile_AddRef( IAgileObject *iface )
{
    struct hstring_vector_view *impl = CONTAINING_RECORD( iface, struct hstring_vector_view, IAgileObject_iface );
    return hsvv_AddRef( &impl->IVectorView_iface );
}
static ULONG WINAPI hsvv_agile_Release( IAgileObject *iface )
{
    struct hstring_vector_view *impl = CONTAINING_RECORD( iface, struct hstring_vector_view, IAgileObject_iface );
    return hsvv_Release( &impl->IVectorView_iface );
}
static const struct IAgileObjectVtbl hsvv_agile_vtbl =
{
    hsvv_agile_QI, hsvv_agile_AddRef, hsvv_agile_Release,
};

static HRESULT create_hstring_vector_from_csv( const WCHAR *csv, __FIVectorView_1_HSTRING **out )
{
    struct hstring_vector_view *impl;
    UINT32 cap = 8;
    const WCHAR *p = csv;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IVectorView_iface.lpVtbl = &hsvv_vtbl;
    impl->IIterable_iface.lpVtbl = &hsvv_iter_vtbl;
    impl->IAgileObject_iface.lpVtbl = &hsvv_agile_vtbl;
    impl->ref = 1;
    impl->items = calloc( cap, sizeof(HSTRING) );
    if (!impl->items) { free( impl ); return E_OUTOFMEMORY; }

    while (p && *p)
    {
        const WCHAR *comma = wcschr( p, ',' );
        size_t len = comma ? (size_t)(comma - p) : wcslen( p );
        while (len && (*p == ' ' || *p == '\t')) { p++; len--; }
        while (len && (p[len - 1] == ' ' || p[len - 1] == '\t')) len--;
        if (len)
        {
            HSTRING hs = NULL;
            if (impl->count == cap)
            {
                HSTRING *ni = realloc( impl->items, cap * 2 * sizeof(HSTRING) );
                if (!ni) break;
                impl->items = ni;
                cap *= 2;
            }
            if (SUCCEEDED( WindowsCreateString( p, (UINT32)len, &hs ) ))
                impl->items[impl->count++] = hs;
        }
        p = comma ? comma + 1 : NULL;
    }

    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapTypedValue
 * ============================================================================ */

struct bitmap_typed_value
{
    IBitmapTypedValue IBitmapTypedValue_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IInspectable *value;
    PropertyType type;
};

static inline struct bitmap_typed_value *impl_from_IBitmapTypedValue( IBitmapTypedValue *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_typed_value, IBitmapTypedValue_iface );
}

static HRESULT WINAPI btv_QueryInterface( IBitmapTypedValue *iface, REFIID iid, void **out )
{
    struct bitmap_typed_value *impl = impl_from_IBitmapTypedValue( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapTypedValue ))
    {
        *out = &impl->IBitmapTypedValue_iface;
        IBitmapTypedValue_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI btv_AddRef( IBitmapTypedValue *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapTypedValue( iface )->ref );
}

static ULONG WINAPI btv_Release( IBitmapTypedValue *iface )
{
    struct bitmap_typed_value *impl = impl_from_IBitmapTypedValue( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->value) IInspectable_Release( impl->value );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI btv_GetIids( IBitmapTypedValue *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapTypedValue };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI btv_GetRuntimeClassName( IBitmapTypedValue *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapTypedValue,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapTypedValue ), name );
}

static HRESULT WINAPI btv_GetTrustLevel( IBitmapTypedValue *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI btv_get_Value( IBitmapTypedValue *iface, IInspectable **value )
{
    struct bitmap_typed_value *impl = impl_from_IBitmapTypedValue( iface );
    if (!value) return E_POINTER;
    *value = impl->value;
    if (*value) IInspectable_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI btv_get_Type( IBitmapTypedValue *iface, PropertyType *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapTypedValue( iface )->type;
    return S_OK;
}

static const struct IBitmapTypedValueVtbl btv_vtbl =
{
    btv_QueryInterface, btv_AddRef, btv_Release,
    btv_GetIids, btv_GetRuntimeClassName, btv_GetTrustLevel,
    btv_get_Value, btv_get_Type,
};

static HRESULT WINAPI btv_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_typed_value *impl = CONTAINING_RECORD( iface, struct bitmap_typed_value, IAgileObject_iface );
    return btv_QueryInterface( &impl->IBitmapTypedValue_iface, iid, out );
}
static ULONG WINAPI btv_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_typed_value *impl = CONTAINING_RECORD( iface, struct bitmap_typed_value, IAgileObject_iface );
    return btv_AddRef( &impl->IBitmapTypedValue_iface );
}
static ULONG WINAPI btv_agile_Release( IAgileObject *iface )
{
    struct bitmap_typed_value *impl = CONTAINING_RECORD( iface, struct bitmap_typed_value, IAgileObject_iface );
    return btv_Release( &impl->IBitmapTypedValue_iface );
}
static const struct IAgileObjectVtbl btv_agile_vtbl =
{
    btv_agile_QI, btv_agile_AddRef, btv_agile_Release,
};

static HRESULT create_bitmap_typed_value( IInspectable *value, PropertyType type,
        IBitmapTypedValue **out )
{
    struct bitmap_typed_value *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!value) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapTypedValue_iface.lpVtbl = &btv_vtbl;
    impl->IAgileObject_iface.lpVtbl = &btv_agile_vtbl;
    impl->ref = 1;
    impl->value = value;
    IInspectable_AddRef( value );
    impl->type = type;
    *out = &impl->IBitmapTypedValue_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapPropertySet (IMap<HSTRING, BitmapTypedValue*>)
 * ============================================================================ */

typedef __FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue prop_map_iface;
typedef __FIMapView_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue prop_map_view_iface;
typedef __FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue prop_iterable_iface;
typedef __FIIterator_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue prop_iterator_iface;
typedef __FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue prop_kvp_iface;

struct prop_kvp
{
    prop_kvp_iface iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    HSTRING key;
    IBitmapTypedValue *value;
};

static HRESULT WINAPI prop_kvp_QI( prop_kvp_iface *iface, REFIID iid, void **out )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI prop_kvp_AddRef( prop_kvp_iface *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct prop_kvp, iface )->ref );
}

static ULONG WINAPI prop_kvp_Release( prop_kvp_iface *iface )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->key );
        if (impl->value) IBitmapTypedValue_Release( impl->value );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI prop_kvp_GetIids( prop_kvp_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI prop_kvp_GetRuntimeClassName( prop_kvp_iface *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Graphics.Imaging.BitmapTypedValue>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI prop_kvp_GetTrustLevel( prop_kvp_iface *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI prop_kvp_get_Key( prop_kvp_iface *iface, HSTRING *key )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, iface );
    if (!key) return E_POINTER;
    return WindowsDuplicateString( impl->key, key );
}

static HRESULT WINAPI prop_kvp_get_Value( prop_kvp_iface *iface, IBitmapTypedValue **value )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, iface );
    if (!value) return E_POINTER;
    *value = impl->value;
    if (*value) IBitmapTypedValue_AddRef( *value );
    return S_OK;
}

static const __FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl prop_kvp_vtbl =
{
    prop_kvp_QI, prop_kvp_AddRef, prop_kvp_Release,
    prop_kvp_GetIids, prop_kvp_GetRuntimeClassName, prop_kvp_GetTrustLevel,
    prop_kvp_get_Key, prop_kvp_get_Value,
};

static HRESULT WINAPI prop_kvp_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, IAgileObject_iface );
    return prop_kvp_QI( &impl->iface, iid, out );
}
static ULONG WINAPI prop_kvp_agile_AddRef( IAgileObject *iface )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, IAgileObject_iface );
    return prop_kvp_AddRef( &impl->iface );
}
static ULONG WINAPI prop_kvp_agile_Release( IAgileObject *iface )
{
    struct prop_kvp *impl = CONTAINING_RECORD( iface, struct prop_kvp, IAgileObject_iface );
    return prop_kvp_Release( &impl->iface );
}
static const struct IAgileObjectVtbl prop_kvp_agile_vtbl =
{
    prop_kvp_agile_QI, prop_kvp_agile_AddRef, prop_kvp_agile_Release,
};

static HRESULT create_prop_kvp( HSTRING key, IBitmapTypedValue *value, prop_kvp_iface **out )
{
    struct prop_kvp *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &prop_kvp_vtbl;
    impl->IAgileObject_iface.lpVtbl = &prop_kvp_agile_vtbl;
    impl->ref = 1;
    WindowsDuplicateString( key, &impl->key );
    impl->value = value;
    if (value) IBitmapTypedValue_AddRef( value );
    *out = &impl->iface;
    return S_OK;
}

struct prop_entry
{
    struct list entry;
    HSTRING key;
    IBitmapTypedValue *value;
};

struct bitmap_property_set
{
    prop_map_iface IMap_iface;
    prop_iterable_iface IIterable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    struct list entries;
    UINT32 count;
};

struct prop_iterator
{
    prop_iterator_iface iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 count;
    UINT32 index;
    prop_kvp_iface **items;
};

static HRESULT WINAPI prop_iter_QI( prop_iterator_iface *iface, REFIID iid, void **out )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIIterator_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI prop_iter_AddRef( prop_iterator_iface *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct prop_iterator, iface )->ref );
}

static ULONG WINAPI prop_iter_Release( prop_iterator_iface *iface )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) impl->items[i]->lpVtbl->Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI prop_iter_GetIids( prop_iterator_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID___FIIterator_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI prop_iter_GetRuntimeClassName( prop_iterator_iface *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Graphics.Imaging.BitmapTypedValue>>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI prop_iter_GetTrustLevel( prop_iterator_iface *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI prop_iter_get_Current( prop_iterator_iface *iface, prop_kvp_iface **value )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    if (!value) return E_POINTER;
    if (impl->index >= impl->count) return E_BOUNDS;
    *value = impl->items[impl->index];
    (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI prop_iter_get_HasCurrent( prop_iterator_iface *iface, boolean *value )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    if (!value) return E_POINTER;
    *value = impl->index < impl->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI prop_iter_MoveNext( prop_iterator_iface *iface, boolean *value )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI prop_iter_GetMany( prop_iterator_iface *iface, UINT32 size,
        prop_kvp_iface **items, UINT32 *actual )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < size && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        items[n]->lpVtbl->AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl
prop_iter_vtbl =
{
    prop_iter_QI, prop_iter_AddRef, prop_iter_Release,
    prop_iter_GetIids, prop_iter_GetRuntimeClassName, prop_iter_GetTrustLevel,
    prop_iter_get_Current, prop_iter_get_HasCurrent, prop_iter_MoveNext, prop_iter_GetMany,
};

static HRESULT WINAPI prop_iter_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, IAgileObject_iface );
    return prop_iter_QI( &impl->iface, iid, out );
}
static ULONG WINAPI prop_iter_agile_AddRef( IAgileObject *iface )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, IAgileObject_iface );
    return prop_iter_AddRef( &impl->iface );
}
static ULONG WINAPI prop_iter_agile_Release( IAgileObject *iface )
{
    struct prop_iterator *impl = CONTAINING_RECORD( iface, struct prop_iterator, IAgileObject_iface );
    return prop_iter_Release( &impl->iface );
}
static const struct IAgileObjectVtbl prop_iter_agile_vtbl =
{
    prop_iter_agile_QI, prop_iter_agile_AddRef, prop_iter_agile_Release,
};

struct prop_map_view
{
    prop_map_view_iface IMapView_iface;
    prop_iterable_iface IIterable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    struct bitmap_property_set *set;
};

static HRESULT prop_set_create_iterator( struct bitmap_property_set *set, prop_iterator_iface **first )
{
    struct prop_iterator *it;
    struct prop_entry *e;
    UINT32 i = 0;

    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &prop_iter_vtbl;
    it->IAgileObject_iface.lpVtbl = &prop_iter_agile_vtbl;
    it->ref = 1;

    AcquireSRWLockShared( &set->lock );
    if (set->count)
    {
        it->items = calloc( set->count, sizeof(*it->items) );
        if (it->items)
        {
            LIST_FOR_EACH_ENTRY( e, &set->entries, struct prop_entry, entry )
            {
                if (SUCCEEDED( create_prop_kvp( e->key, e->value, &it->items[i] ) ))
                    i++;
            }
            it->count = i;
        }
    }
    ReleaseSRWLockShared( &set->lock );

    *first = &it->iface;
    return S_OK;
}

static HRESULT WINAPI prop_view_QI( prop_map_view_iface *iface, REFIID iid, void **out )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIMapView_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->IMapView_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->IIterable_iface;
        impl->IIterable_iface.lpVtbl->AddRef( &impl->IIterable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI prop_view_AddRef( prop_map_view_iface *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface )->ref );
}

static ULONG WINAPI prop_view_Release( prop_map_view_iface *iface )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        impl->set->IMap_iface.lpVtbl->Release( &impl->set->IMap_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI prop_view_GetIids( prop_map_view_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] =
    {
        IID___FIMapView_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
        IID___FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
    };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI prop_view_GetRuntimeClassName( prop_map_view_iface *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IMapView`2<String, Windows.Graphics.Imaging.BitmapTypedValue>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI prop_view_GetTrustLevel( prop_map_view_iface *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI prop_view_Lookup( prop_map_view_iface *iface, HSTRING key, IBitmapTypedValue **value )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
    return impl->set->IMap_iface.lpVtbl->Lookup( &impl->set->IMap_iface, key, value );
}

static HRESULT WINAPI prop_view_get_Size( prop_map_view_iface *iface, unsigned int *size )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
    return impl->set->IMap_iface.lpVtbl->get_Size( &impl->set->IMap_iface, size );
}

static HRESULT WINAPI prop_view_HasKey( prop_map_view_iface *iface, HSTRING key, boolean *found )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
    return impl->set->IMap_iface.lpVtbl->HasKey( &impl->set->IMap_iface, key, found );
}

static HRESULT WINAPI prop_view_Split( prop_map_view_iface *iface,
        prop_map_view_iface **first, prop_map_view_iface **second )
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const __FIMapView_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl prop_view_vtbl =
{
    prop_view_QI, prop_view_AddRef, prop_view_Release,
    prop_view_GetIids, prop_view_GetRuntimeClassName, prop_view_GetTrustLevel,
    prop_view_Lookup, prop_view_get_Size, prop_view_HasKey, prop_view_Split,
};

DEFINE_IINSPECTABLE_( prop_view_iter, prop_iterable_iface, struct prop_map_view,
                      pv_from_iter, IIterable_iface, &impl->IMapView_iface )

static HRESULT WINAPI prop_view_iter_First( prop_iterable_iface *iface, prop_iterator_iface **first )
{
    return prop_set_create_iterator( pv_from_iter( iface )->set, first );
}

static const __FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl
prop_view_iter_vtbl =
{
    prop_view_iter_QueryInterface, prop_view_iter_AddRef, prop_view_iter_Release,
    prop_view_iter_GetIids, prop_view_iter_GetRuntimeClassName, prop_view_iter_GetTrustLevel,
    prop_view_iter_First,
};

static HRESULT WINAPI prop_view_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IAgileObject_iface );
    return prop_view_QI( &impl->IMapView_iface, iid, out );
}
static ULONG WINAPI prop_view_agile_AddRef( IAgileObject *iface )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IAgileObject_iface );
    return prop_view_AddRef( &impl->IMapView_iface );
}
static ULONG WINAPI prop_view_agile_Release( IAgileObject *iface )
{
    struct prop_map_view *impl = CONTAINING_RECORD( iface, struct prop_map_view, IAgileObject_iface );
    return prop_view_Release( &impl->IMapView_iface );
}
static const struct IAgileObjectVtbl prop_view_agile_vtbl =
{
    prop_view_agile_QI, prop_view_agile_AddRef, prop_view_agile_Release,
};

static inline struct bitmap_property_set *propset_from_iface( prop_map_iface *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_property_set, IMap_iface );
}

static HRESULT WINAPI propset_QI( prop_map_iface *iface, REFIID iid, void **out )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->IMap_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue ))
    {
        *out = &impl->IIterable_iface;
        impl->IIterable_iface.lpVtbl->AddRef( &impl->IIterable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI propset_AddRef( prop_map_iface *iface )
{
    return InterlockedIncrement( &propset_from_iface( iface )->ref );
}

static ULONG WINAPI propset_Release( prop_map_iface *iface )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct prop_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct prop_entry, entry )
        {
            list_remove( &e->entry );
            WindowsDeleteString( e->key );
            if (e->value) IBitmapTypedValue_Release( e->value );
            free( e );
        }
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI propset_GetIids( prop_map_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] =
    {
        IID___FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
        IID___FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
    };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI propset_GetRuntimeClassName( prop_map_iface *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapPropertySet,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapPropertySet ), name );
}

static HRESULT WINAPI propset_GetTrustLevel( prop_map_iface *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI propset_Lookup( prop_map_iface *iface, HSTRING key, IBitmapTypedValue **value )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct prop_entry *e;
    HRESULT hr = E_BOUNDS;

    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct prop_entry, entry )
    {
        INT32 cmp = 0;
        if (SUCCEEDED( WindowsCompareStringOrdinal( e->key, key, &cmp ) ) && cmp == 0)
        {
            *value = e->value;
            if (*value) IBitmapTypedValue_AddRef( *value );
            hr = S_OK;
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI propset_get_Size( prop_map_iface *iface, unsigned int *size )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    if (!size) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI propset_HasKey( prop_map_iface *iface, HSTRING key, boolean *found )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct prop_entry *e;

    if (!found) return E_POINTER;
    *found = FALSE;

    AcquireSRWLockShared( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct prop_entry, entry )
    {
        INT32 cmp = 0;
        if (SUCCEEDED( WindowsCompareStringOrdinal( e->key, key, &cmp ) ) && cmp == 0)
        {
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI propset_GetView( prop_map_iface *iface, prop_map_view_iface **view )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct prop_map_view *v;
    if (!view) return E_POINTER;
    if (!(v = calloc( 1, sizeof(*v) ))) return E_OUTOFMEMORY;
    v->IMapView_iface.lpVtbl = &prop_view_vtbl;
    v->IIterable_iface.lpVtbl = &prop_view_iter_vtbl;
    v->IAgileObject_iface.lpVtbl = &prop_view_agile_vtbl;
    v->ref = 1;
    v->set = impl;
    iface->lpVtbl->AddRef( iface );
    *view = &v->IMapView_iface;
    return S_OK;
}

static HRESULT WINAPI propset_Insert( prop_map_iface *iface, HSTRING key, IBitmapTypedValue *value,
        boolean *replaced )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct prop_entry *e;
    IBitmapTypedValue *old_val = NULL;

    if (!replaced) return E_POINTER;
    *replaced = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct prop_entry, entry )
    {
        INT32 cmp = 0;
        if (SUCCEEDED( WindowsCompareStringOrdinal( e->key, key, &cmp ) ) && cmp == 0)
        {
            old_val = e->value;
            e->value = value;
            if (value) IBitmapTypedValue_AddRef( value );
            *replaced = TRUE;
            ReleaseSRWLockExclusive( &impl->lock );
            if (old_val) IBitmapTypedValue_Release( old_val );
            return S_OK;
        }
    }

    if (!(e = calloc( 1, sizeof(*e) )))
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_OUTOFMEMORY;
    }
    WindowsDuplicateString( key, &e->key );
    e->value = value;
    if (value) IBitmapTypedValue_AddRef( value );
    list_add_tail( &impl->entries, &e->entry );
    impl->count++;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI propset_Remove( prop_map_iface *iface, HSTRING key )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct prop_entry *e, *next;
    HRESULT hr = E_BOUNDS;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct prop_entry, entry )
    {
        INT32 cmp = 0;
        if (SUCCEEDED( WindowsCompareStringOrdinal( e->key, key, &cmp ) ) && cmp == 0)
        {
            list_remove( &e->entry );
            impl->count--;
            ReleaseSRWLockExclusive( &impl->lock );
            WindowsDeleteString( e->key );
            if (e->value) IBitmapTypedValue_Release( e->value );
            free( e );
            return S_OK;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI propset_Clear( prop_map_iface *iface )
{
    struct bitmap_property_set *impl = propset_from_iface( iface );
    struct list local = LIST_INIT( local );
    struct prop_entry *e, *next;

    AcquireSRWLockExclusive( &impl->lock );
    list_move_tail( &local, &impl->entries );
    impl->count = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    LIST_FOR_EACH_ENTRY_SAFE( e, next, &local, struct prop_entry, entry )
    {
        list_remove( &e->entry );
        WindowsDeleteString( e->key );
        if (e->value) IBitmapTypedValue_Release( e->value );
        free( e );
    }
    return S_OK;
}

static const __FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl propset_vtbl =
{
    propset_QI, propset_AddRef, propset_Release,
    propset_GetIids, propset_GetRuntimeClassName, propset_GetTrustLevel,
    propset_Lookup, propset_get_Size, propset_HasKey, propset_GetView,
    propset_Insert, propset_Remove, propset_Clear,
};

DEFINE_IINSPECTABLE_( propset_iter, prop_iterable_iface, struct bitmap_property_set,
                      ps_from_iter, IIterable_iface, &impl->IMap_iface )

static HRESULT WINAPI propset_iter_First( prop_iterable_iface *iface, prop_iterator_iface **first )
{
    return prop_set_create_iterator( ps_from_iter( iface ), first );
}

static const __FIIterable_1___FIKeyValuePair_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValueVtbl
propset_iter_vtbl =
{
    propset_iter_QueryInterface, propset_iter_AddRef, propset_iter_Release,
    propset_iter_GetIids, propset_iter_GetRuntimeClassName, propset_iter_GetTrustLevel,
    propset_iter_First,
};

static HRESULT WINAPI propset_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_property_set *impl = CONTAINING_RECORD( iface, struct bitmap_property_set, IAgileObject_iface );
    return propset_QI( &impl->IMap_iface, iid, out );
}
static ULONG WINAPI propset_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_property_set *impl = CONTAINING_RECORD( iface, struct bitmap_property_set, IAgileObject_iface );
    return propset_AddRef( &impl->IMap_iface );
}
static ULONG WINAPI propset_agile_Release( IAgileObject *iface )
{
    struct bitmap_property_set *impl = CONTAINING_RECORD( iface, struct bitmap_property_set, IAgileObject_iface );
    return propset_Release( &impl->IMap_iface );
}
static const struct IAgileObjectVtbl propset_agile_vtbl =
{
    propset_agile_QI, propset_agile_AddRef, propset_agile_Release,
};

static HRESULT create_bitmap_property_set( prop_map_iface **out )
{
    struct bitmap_property_set *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMap_iface.lpVtbl = &propset_vtbl;
    impl->IIterable_iface.lpVtbl = &propset_iter_vtbl;
    impl->IAgileObject_iface.lpVtbl = &propset_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    list_init( &impl->entries );
    *out = &impl->IMap_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapPropertiesView & BitmapProperties
 * ============================================================================ */

struct bitmap_properties
{
    IBitmapProperties IBitmapProperties_iface;
    IBitmapPropertiesView IBitmapPropertiesView_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    BOOL writable;
    IWICMetadataQueryReader *reader;
    prop_map_iface *store;
};

static inline struct bitmap_properties *bp_from_view( IBitmapPropertiesView *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_properties, IBitmapPropertiesView_iface );
}

static HRESULT WINAPI bp_view_QI( IBitmapPropertiesView *iface, REFIID iid, void **out )
{
    struct bitmap_properties *impl = bp_from_view( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapPropertiesView ))
    {
        *out = &impl->IBitmapPropertiesView_iface;
        IBitmapPropertiesView_AddRef( *out );
        return S_OK;
    }
    if (impl->writable && IsEqualGUID( iid, &IID_IBitmapProperties ))
    {
        *out = &impl->IBitmapProperties_iface;
        IBitmapProperties_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI bp_view_AddRef( IBitmapPropertiesView *iface )
{
    return InterlockedIncrement( &bp_from_view( iface )->ref );
}

static ULONG WINAPI bp_view_Release( IBitmapPropertiesView *iface )
{
    struct bitmap_properties *impl = bp_from_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->reader) IWICMetadataQueryReader_Release( impl->reader );
        if (impl->store) impl->store->lpVtbl->Release( impl->store );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bp_view_GetIids( IBitmapPropertiesView *iface, ULONG *count, IID **iids )
{
    struct bitmap_properties *impl = bp_from_view( iface );
    if (!count || !iids) return E_INVALIDARG;
    *count = impl->writable ? 2 : 1;
    if (!(*iids = CoTaskMemAlloc( (*count) * sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IBitmapPropertiesView;
    if (impl->writable) (*iids)[1] = IID_IBitmapProperties;
    return S_OK;
}

static HRESULT WINAPI bp_view_GetRuntimeClassName( IBitmapPropertiesView *iface, HSTRING *name )
{
    struct bitmap_properties *impl = bp_from_view( iface );
    const WCHAR *rcn = impl->writable ? RuntimeClass_Windows_Graphics_Imaging_BitmapProperties
                                      : RuntimeClass_Windows_Graphics_Imaging_BitmapPropertiesView;
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), name );
}

static HRESULT WINAPI bp_view_GetTrustLevel( IBitmapPropertiesView *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bp_view_GetPropertiesAsync( IBitmapPropertiesView *iface,
        __FIIterable_1_HSTRING *properties_to_retrieve,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapPropertySet **async_info )
{
    struct bitmap_properties *impl = bp_from_view( iface );
    prop_map_iface *result_map = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    hr = create_bitmap_property_set( &result_map );
    if (FAILED( hr )) return hr;

    if (properties_to_retrieve && impl->store)
    {
        __FIIterator_1_HSTRING *it = NULL;
        if (SUCCEEDED( properties_to_retrieve->lpVtbl->First( properties_to_retrieve, &it ) ) && it)
        {
            boolean has = FALSE;
            while (SUCCEEDED( it->lpVtbl->get_HasCurrent( it, &has ) ) && has)
            {
                HSTRING key = NULL;
                if (SUCCEEDED( it->lpVtbl->get_Current( it, &key ) ) && key)
                {
                    IBitmapTypedValue *val = NULL;
                    if (SUCCEEDED( impl->store->lpVtbl->Lookup( impl->store, key, &val ) ) && val)
                    {
                        boolean replaced = FALSE;
                        result_map->lpVtbl->Insert( result_map, key, val, &replaced );
                        IBitmapTypedValue_Release( val );
                    }
                    WindowsDeleteString( key );
                }
                if (FAILED( it->lpVtbl->MoveNext( it, &has ) ) || !has) break;
            }
            it->lpVtbl->Release( it );
        }
    }

    hr = create_prop_set_op_async( S_OK, result_map, async_info );
    result_map->lpVtbl->Release( result_map );
    return hr;
}

static const struct IBitmapPropertiesViewVtbl bp_view_vtbl =
{
    bp_view_QI, bp_view_AddRef, bp_view_Release,
    bp_view_GetIids, bp_view_GetRuntimeClassName, bp_view_GetTrustLevel,
    bp_view_GetPropertiesAsync,
};

DEFINE_IINSPECTABLE_( bp_props, IBitmapProperties, struct bitmap_properties,
                      bp_from_props, IBitmapProperties_iface, &impl->IBitmapPropertiesView_iface )

static HRESULT WINAPI bp_props_SetPropertiesAsync( IBitmapProperties *iface,
        prop_iterable_iface *properties_to_set, IAsyncAction **async_info )
{
    struct bitmap_properties *impl = bp_from_props( iface );

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    if (properties_to_set && impl->store)
    {
        prop_iterator_iface *it = NULL;
        if (SUCCEEDED( properties_to_set->lpVtbl->First( properties_to_set, &it ) ) && it)
        {
            boolean has = FALSE;
            while (SUCCEEDED( it->lpVtbl->get_HasCurrent( it, &has ) ) && has)
            {
                prop_kvp_iface *kvp = NULL;
                if (SUCCEEDED( it->lpVtbl->get_Current( it, &kvp ) ) && kvp)
                {
                    HSTRING key = NULL;
                    IBitmapTypedValue *val = NULL;
                    if (SUCCEEDED( kvp->lpVtbl->get_Key( kvp, &key ) ) &&
                        SUCCEEDED( kvp->lpVtbl->get_Value( kvp, &val ) ))
                    {
                        boolean replaced = FALSE;
                        impl->store->lpVtbl->Insert( impl->store, key, val, &replaced );
                    }
                    WindowsDeleteString( key );
                    if (val) IBitmapTypedValue_Release( val );
                    kvp->lpVtbl->Release( kvp );
                }
                if (FAILED( it->lpVtbl->MoveNext( it, &has ) ) || !has) break;
            }
            it->lpVtbl->Release( it );
        }
    }

    return create_completed_async_action( S_OK, async_info );
}

static const struct IBitmapPropertiesVtbl bp_props_vtbl =
{
    bp_props_QueryInterface, bp_props_AddRef, bp_props_Release,
    bp_props_GetIids, bp_props_GetRuntimeClassName, bp_props_GetTrustLevel,
    bp_props_SetPropertiesAsync,
};

static HRESULT WINAPI bp_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_properties *impl = CONTAINING_RECORD( iface, struct bitmap_properties, IAgileObject_iface );
    return bp_view_QI( &impl->IBitmapPropertiesView_iface, iid, out );
}
static ULONG WINAPI bp_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_properties *impl = CONTAINING_RECORD( iface, struct bitmap_properties, IAgileObject_iface );
    return bp_view_AddRef( &impl->IBitmapPropertiesView_iface );
}
static ULONG WINAPI bp_agile_Release( IAgileObject *iface )
{
    struct bitmap_properties *impl = CONTAINING_RECORD( iface, struct bitmap_properties, IAgileObject_iface );
    return bp_view_Release( &impl->IBitmapPropertiesView_iface );
}
static const struct IAgileObjectVtbl bp_agile_vtbl =
{
    bp_agile_QI, bp_agile_AddRef, bp_agile_Release,
};

static HRESULT create_bitmap_properties_view( IWICMetadataQueryReader *reader, IBitmapPropertiesView **out )
{
    struct bitmap_properties *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapProperties_iface.lpVtbl = &bp_props_vtbl;
    impl->IBitmapPropertiesView_iface.lpVtbl = &bp_view_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bp_agile_vtbl;
    impl->ref = 1;
    impl->writable = FALSE;
    impl->reader = reader;
    if (reader) IWICMetadataQueryReader_AddRef( reader );
    create_bitmap_property_set( &impl->store );
    *out = &impl->IBitmapPropertiesView_iface;
    return S_OK;
}

static HRESULT create_bitmap_properties( IBitmapProperties **out )
{
    struct bitmap_properties *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapProperties_iface.lpVtbl = &bp_props_vtbl;
    impl->IBitmapPropertiesView_iface.lpVtbl = &bp_view_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bp_agile_vtbl;
    impl->ref = 1;
    impl->writable = TRUE;
    create_bitmap_property_set( &impl->store );
    *out = &impl->IBitmapProperties_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapCodecInformation & IVectorView
 * ============================================================================ */

struct bitmap_codec_info
{
    IBitmapCodecInformation IBitmapCodecInformation_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    GUID codec_id;
    HSTRING friendly_name;
    __FIVectorView_1_HSTRING *file_extensions;
    __FIVectorView_1_HSTRING *mime_types;
};

static inline struct bitmap_codec_info *impl_from_IBitmapCodecInformation( IBitmapCodecInformation *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_codec_info, IBitmapCodecInformation_iface );
}

static HRESULT WINAPI codec_info_QI( IBitmapCodecInformation *iface, REFIID iid, void **out )
{
    struct bitmap_codec_info *impl = impl_from_IBitmapCodecInformation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapCodecInformation ))
    {
        *out = &impl->IBitmapCodecInformation_iface;
        IBitmapCodecInformation_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI codec_info_AddRef( IBitmapCodecInformation *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapCodecInformation( iface )->ref );
}

static ULONG WINAPI codec_info_Release( IBitmapCodecInformation *iface )
{
    struct bitmap_codec_info *impl = impl_from_IBitmapCodecInformation( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->friendly_name );
        if (impl->file_extensions) impl->file_extensions->lpVtbl->Release( impl->file_extensions );
        if (impl->mime_types) impl->mime_types->lpVtbl->Release( impl->mime_types );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI codec_info_GetIids( IBitmapCodecInformation *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapCodecInformation };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI codec_info_GetRuntimeClassName( IBitmapCodecInformation *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapCodecInformation,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapCodecInformation ), name );
}

static HRESULT WINAPI codec_info_GetTrustLevel( IBitmapCodecInformation *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI codec_info_get_CodecId( IBitmapCodecInformation *iface, GUID *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapCodecInformation( iface )->codec_id;
    return S_OK;
}

static HRESULT WINAPI codec_info_get_FileExtensions( IBitmapCodecInformation *iface,
        __FIVectorView_1_HSTRING **value )
{
    struct bitmap_codec_info *impl = impl_from_IBitmapCodecInformation( iface );
    if (!value) return E_POINTER;
    *value = impl->file_extensions;
    if (*value) (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI codec_info_get_FriendlyName( IBitmapCodecInformation *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl_from_IBitmapCodecInformation( iface )->friendly_name, value );
}

static HRESULT WINAPI codec_info_get_MimeTypes( IBitmapCodecInformation *iface,
        __FIVectorView_1_HSTRING **value )
{
    struct bitmap_codec_info *impl = impl_from_IBitmapCodecInformation( iface );
    if (!value) return E_POINTER;
    *value = impl->mime_types;
    if (*value) (*value)->lpVtbl->AddRef( *value );
    return S_OK;
}

static const struct IBitmapCodecInformationVtbl codec_info_vtbl =
{
    codec_info_QI, codec_info_AddRef, codec_info_Release,
    codec_info_GetIids, codec_info_GetRuntimeClassName, codec_info_GetTrustLevel,
    codec_info_get_CodecId, codec_info_get_FileExtensions,
    codec_info_get_FriendlyName, codec_info_get_MimeTypes,
};

static HRESULT WINAPI codec_info_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_codec_info *impl = CONTAINING_RECORD( iface, struct bitmap_codec_info, IAgileObject_iface );
    return codec_info_QI( &impl->IBitmapCodecInformation_iface, iid, out );
}
static ULONG WINAPI codec_info_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_codec_info *impl = CONTAINING_RECORD( iface, struct bitmap_codec_info, IAgileObject_iface );
    return codec_info_AddRef( &impl->IBitmapCodecInformation_iface );
}
static ULONG WINAPI codec_info_agile_Release( IAgileObject *iface )
{
    struct bitmap_codec_info *impl = CONTAINING_RECORD( iface, struct bitmap_codec_info, IAgileObject_iface );
    return codec_info_Release( &impl->IBitmapCodecInformation_iface );
}
static const struct IAgileObjectVtbl codec_info_agile_vtbl =
{
    codec_info_agile_QI, codec_info_agile_AddRef, codec_info_agile_Release,
};

static HRESULT create_codec_info_from_wic( IWICBitmapCodecInfo *wic_info, IBitmapCodecInformation **out )
{
    struct bitmap_codec_info *impl;
    WCHAR buf[512];
    UINT actual = 0;

    if (!wic_info || !out) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapCodecInformation_iface.lpVtbl = &codec_info_vtbl;
    impl->IAgileObject_iface.lpVtbl = &codec_info_agile_vtbl;
    impl->ref = 1;

    IWICBitmapCodecInfo_GetCLSID( wic_info, &impl->codec_id );

    buf[0] = 0;
    if (SUCCEEDED( IWICBitmapCodecInfo_GetFriendlyName( wic_info, ARRAY_SIZE(buf), buf, &actual ) ))
        WindowsCreateString( buf, wcslen( buf ), &impl->friendly_name );

    buf[0] = 0;
    IWICBitmapCodecInfo_GetFileExtensions( wic_info, ARRAY_SIZE(buf), buf, &actual );
    create_hstring_vector_from_csv( buf, &impl->file_extensions );

    buf[0] = 0;
    IWICBitmapCodecInfo_GetMimeTypes( wic_info, ARRAY_SIZE(buf), buf, &actual );
    create_hstring_vector_from_csv( buf, &impl->mime_types );

    *out = &impl->IBitmapCodecInformation_iface;
    return S_OK;
}

/* IVectorView<BitmapCodecInformation *> */
typedef __FIVectorView_1_Windows__CGraphics__CImaging__CBitmapCodecInformation codec_vv_iface;
typedef __FIIterable_1_Windows__CGraphics__CImaging__CBitmapCodecInformation codec_iterable_iface;
typedef __FIIterator_1_Windows__CGraphics__CImaging__CBitmapCodecInformation codec_iterator_iface;

struct codec_vector_view
{
    codec_vv_iface IVectorView_iface;
    codec_iterable_iface IIterable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 count;
    IBitmapCodecInformation **items;
};

struct codec_iterator
{
    codec_iterator_iface IIterator_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    struct codec_vector_view *view;
    UINT32 index;
};

static HRESULT WINAPI codec_iter_QI( codec_iterator_iface *iface, REFIID iid, void **out )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIIterator_1_Windows__CGraphics__CImaging__CBitmapCodecInformation ))
    {
        *out = &impl->IIterator_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI codec_iter_AddRef( codec_iterator_iface *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface )->ref );
}

static ULONG WINAPI codec_iter_Release( codec_iterator_iface *iface )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        impl->view->IVectorView_iface.lpVtbl->Release( &impl->view->IVectorView_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI codec_iter_GetIids( codec_iterator_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID___FIIterator_1_Windows__CGraphics__CImaging__CBitmapCodecInformation };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI codec_iter_GetRuntimeClassName( codec_iterator_iface *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<Windows.Graphics.Imaging.BitmapCodecInformation>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI codec_iter_GetTrustLevel( codec_iterator_iface *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI codec_iter_get_Current( codec_iterator_iface *iface, IBitmapCodecInformation **value )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    if (impl->index >= impl->view->count) return E_BOUNDS;
    *value = impl->view->items[impl->index];
    IBitmapCodecInformation_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI codec_iter_get_HasCurrent( codec_iterator_iface *iface, boolean *value )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    *value = impl->index < impl->view->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI codec_iter_MoveNext( codec_iterator_iface *iface, boolean *value )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->view->count) impl->index++;
    *value = impl->index < impl->view->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI codec_iter_GetMany( codec_iterator_iface *iface, UINT32 size,
        IBitmapCodecInformation **items, UINT32 *actual )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IIterator_iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < size && impl->index < impl->view->count)
    {
        items[n] = impl->view->items[impl->index++];
        IBitmapCodecInformation_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1_Windows__CGraphics__CImaging__CBitmapCodecInformationVtbl codec_iter_vtbl =
{
    codec_iter_QI, codec_iter_AddRef, codec_iter_Release,
    codec_iter_GetIids, codec_iter_GetRuntimeClassName, codec_iter_GetTrustLevel,
    codec_iter_get_Current, codec_iter_get_HasCurrent, codec_iter_MoveNext, codec_iter_GetMany,
};

static HRESULT WINAPI codec_iter_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IAgileObject_iface );
    return codec_iter_QI( &impl->IIterator_iface, iid, out );
}
static ULONG WINAPI codec_iter_agile_AddRef( IAgileObject *iface )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IAgileObject_iface );
    return codec_iter_AddRef( &impl->IIterator_iface );
}
static ULONG WINAPI codec_iter_agile_Release( IAgileObject *iface )
{
    struct codec_iterator *impl = CONTAINING_RECORD( iface, struct codec_iterator, IAgileObject_iface );
    return codec_iter_Release( &impl->IIterator_iface );
}
static const struct IAgileObjectVtbl codec_iter_agile_vtbl =
{
    codec_iter_agile_QI, codec_iter_agile_AddRef, codec_iter_agile_Release,
};

static HRESULT WINAPI codec_vv_QI( codec_vv_iface *iface, REFIID iid, void **out )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIVectorView_1_Windows__CGraphics__CImaging__CBitmapCodecInformation ))
    {
        *out = &impl->IVectorView_iface;
        iface->lpVtbl->AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CGraphics__CImaging__CBitmapCodecInformation ))
    {
        *out = &impl->IIterable_iface;
        impl->IIterable_iface.lpVtbl->AddRef( &impl->IIterable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI codec_vv_AddRef( codec_vv_iface *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface )->ref );
}

static ULONG WINAPI codec_vv_Release( codec_vv_iface *iface )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IBitmapCodecInformation_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI codec_vv_GetIids( codec_vv_iface *iface, ULONG *count, IID **iids )
{
    const IID s[] =
    {
        IID___FIVectorView_1_Windows__CGraphics__CImaging__CBitmapCodecInformation,
        IID___FIIterable_1_Windows__CGraphics__CImaging__CBitmapCodecInformation,
    };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI codec_vv_GetRuntimeClassName( codec_vv_iface *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.Graphics.Imaging.BitmapCodecInformation>";
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI codec_vv_GetTrustLevel( codec_vv_iface *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI codec_vv_GetAt( codec_vv_iface *iface, UINT32 index, IBitmapCodecInformation **value )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface );
    if (!value) return E_POINTER;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    IBitmapCodecInformation_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI codec_vv_get_Size( codec_vv_iface *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface )->count;
    return S_OK;
}

static HRESULT WINAPI codec_vv_IndexOf( codec_vv_iface *iface, IBitmapCodecInformation *element,
        UINT32 *index, BOOLEAN *found )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0; *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i; *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI codec_vv_GetMany( codec_vv_iface *iface, UINT32 start, UINT32 size,
        IBitmapCodecInformation **items, UINT32 *actual )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IVectorView_iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < size && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IBitmapCodecInformation_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIVectorView_1_Windows__CGraphics__CImaging__CBitmapCodecInformationVtbl codec_vv_vtbl =
{
    codec_vv_QI, codec_vv_AddRef, codec_vv_Release,
    codec_vv_GetIids, codec_vv_GetRuntimeClassName, codec_vv_GetTrustLevel,
    codec_vv_GetAt, codec_vv_get_Size, codec_vv_IndexOf, codec_vv_GetMany,
};

DEFINE_IINSPECTABLE_( codec_vv_iter, codec_iterable_iface, struct codec_vector_view,
                      cvv_from_iter, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI codec_vv_iter_First( codec_iterable_iface *iface, codec_iterator_iface **first )
{
    struct codec_vector_view *view = cvv_from_iter( iface );
    struct codec_iterator *it;
    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &codec_iter_vtbl;
    it->IAgileObject_iface.lpVtbl = &codec_iter_agile_vtbl;
    it->ref = 1;
    it->view = view;
    view->IVectorView_iface.lpVtbl->AddRef( &view->IVectorView_iface );
    *first = &it->IIterator_iface;
    return S_OK;
}

static const __FIIterable_1_Windows__CGraphics__CImaging__CBitmapCodecInformationVtbl codec_vv_iter_vtbl =
{
    codec_vv_iter_QueryInterface, codec_vv_iter_AddRef, codec_vv_iter_Release,
    codec_vv_iter_GetIids, codec_vv_iter_GetRuntimeClassName, codec_vv_iter_GetTrustLevel,
    codec_vv_iter_First,
};

static HRESULT WINAPI codec_vv_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IAgileObject_iface );
    return codec_vv_QI( &impl->IVectorView_iface, iid, out );
}
static ULONG WINAPI codec_vv_agile_AddRef( IAgileObject *iface )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IAgileObject_iface );
    return codec_vv_AddRef( &impl->IVectorView_iface );
}
static ULONG WINAPI codec_vv_agile_Release( IAgileObject *iface )
{
    struct codec_vector_view *impl = CONTAINING_RECORD( iface, struct codec_vector_view, IAgileObject_iface );
    return codec_vv_Release( &impl->IVectorView_iface );
}
static const struct IAgileObjectVtbl codec_vv_agile_vtbl =
{
    codec_vv_agile_QI, codec_vv_agile_AddRef, codec_vv_agile_Release,
};

static HRESULT enumerate_wic_codecs( DWORD component_type, codec_vv_iface **out )
{
    IWICImagingFactory *wic = NULL;
    IEnumUnknown *enumerator = NULL;
    struct codec_vector_view *impl;
    UINT32 cap = 16;
    IUnknown *unk = NULL;
    ULONG fetched = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    hr = WICCreateImagingFactory_Proxy( WINCODEC_SDK_VERSION, &wic );
    if (FAILED( hr )) return hr;

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        IWICImagingFactory_Release( wic );
        return E_OUTOFMEMORY;
    }
    impl->IVectorView_iface.lpVtbl = &codec_vv_vtbl;
    impl->IIterable_iface.lpVtbl = &codec_vv_iter_vtbl;
    impl->IAgileObject_iface.lpVtbl = &codec_vv_agile_vtbl;
    impl->ref = 1;
    impl->items = calloc( cap, sizeof(*impl->items) );
    if (!impl->items)
    {
        free( impl );
        IWICImagingFactory_Release( wic );
        return E_OUTOFMEMORY;
    }

    if (SUCCEEDED( IWICImagingFactory_CreateComponentEnumerator( wic, component_type,
                                                                 WICComponentEnumerateDefault,
                                                                 &enumerator ) ))
    {
        while (IEnumUnknown_Next( enumerator, 1, &unk, &fetched ) == S_OK && fetched == 1)
        {
            IWICBitmapCodecInfo *wic_info = NULL;
            if (SUCCEEDED( IUnknown_QueryInterface( unk, &IID_IWICBitmapCodecInfo, (void **)&wic_info ) ))
            {
                IBitmapCodecInformation *ci = NULL;
                if (SUCCEEDED( create_codec_info_from_wic( wic_info, &ci ) ))
                {
                    if (impl->count == cap)
                    {
                        IBitmapCodecInformation **ni = realloc( impl->items, cap * 2 * sizeof(*ni) );
                        if (ni) { impl->items = ni; cap *= 2; }
                    }
                    if (impl->count < cap)
                        impl->items[impl->count++] = ci;
                    else
                        IBitmapCodecInformation_Release( ci );
                }
                IWICBitmapCodecInfo_Release( wic_info );
            }
            IUnknown_Release( unk );
        }
        IEnumUnknown_Release( enumerator );
    }

    IWICImagingFactory_Release( wic );
    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapTransform
 * ============================================================================ */

struct bitmap_transform
{
    IBitmapTransform IBitmapTransform_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    UINT32 scaled_width;
    UINT32 scaled_height;
    BitmapInterpolationMode interpolation_mode;
    BitmapFlip flip;
    BitmapRotation rotation;
    BitmapBounds bounds;
};

static inline struct bitmap_transform *impl_from_IBitmapTransform( IBitmapTransform *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_transform, IBitmapTransform_iface );
}

static HRESULT WINAPI bt_QueryInterface( IBitmapTransform *iface, REFIID iid, void **out )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapTransform ))
    {
        *out = &impl->IBitmapTransform_iface;
        IBitmapTransform_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI bt_AddRef( IBitmapTransform *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapTransform( iface )->ref );
}

static ULONG WINAPI bt_Release( IBitmapTransform *iface )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI bt_GetIids( IBitmapTransform *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapTransform };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI bt_GetRuntimeClassName( IBitmapTransform *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapTransform,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapTransform ), name );
}

static HRESULT WINAPI bt_GetTrustLevel( IBitmapTransform *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bt_get_ScaledWidth( IBitmapTransform *iface, UINT32 *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->scaled_width;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_ScaledWidth( IBitmapTransform *iface, UINT32 value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->scaled_width = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_get_ScaledHeight( IBitmapTransform *iface, UINT32 *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->scaled_height;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_ScaledHeight( IBitmapTransform *iface, UINT32 value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->scaled_height = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_get_InterpolationMode( IBitmapTransform *iface, BitmapInterpolationMode *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->interpolation_mode;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_InterpolationMode( IBitmapTransform *iface, BitmapInterpolationMode value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (value < BitmapInterpolationMode_NearestNeighbor || value > BitmapInterpolationMode_Fant)
        return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    impl->interpolation_mode = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_get_Flip( IBitmapTransform *iface, BitmapFlip *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->flip;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_Flip( IBitmapTransform *iface, BitmapFlip value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (value < BitmapFlip_None || value > BitmapFlip_Vertical)
        return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    impl->flip = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_get_Rotation( IBitmapTransform *iface, BitmapRotation *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->rotation;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_Rotation( IBitmapTransform *iface, BitmapRotation value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (value < BitmapRotation_None || value > BitmapRotation_Clockwise270Degrees)
        return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    impl->rotation = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_get_Bounds( IBitmapTransform *iface, BitmapBounds *value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->bounds;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI bt_put_Bounds( IBitmapTransform *iface, BitmapBounds value )
{
    struct bitmap_transform *impl = impl_from_IBitmapTransform( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->bounds = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IBitmapTransformVtbl bt_vtbl =
{
    bt_QueryInterface, bt_AddRef, bt_Release,
    bt_GetIids, bt_GetRuntimeClassName, bt_GetTrustLevel,
    bt_get_ScaledWidth, bt_put_ScaledWidth,
    bt_get_ScaledHeight, bt_put_ScaledHeight,
    bt_get_InterpolationMode, bt_put_InterpolationMode,
    bt_get_Flip, bt_put_Flip,
    bt_get_Rotation, bt_put_Rotation,
    bt_get_Bounds, bt_put_Bounds,
};

static HRESULT WINAPI bt_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_transform *impl = CONTAINING_RECORD( iface, struct bitmap_transform, IAgileObject_iface );
    return bt_QueryInterface( &impl->IBitmapTransform_iface, iid, out );
}
static ULONG WINAPI bt_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_transform *impl = CONTAINING_RECORD( iface, struct bitmap_transform, IAgileObject_iface );
    return bt_AddRef( &impl->IBitmapTransform_iface );
}
static ULONG WINAPI bt_agile_Release( IAgileObject *iface )
{
    struct bitmap_transform *impl = CONTAINING_RECORD( iface, struct bitmap_transform, IAgileObject_iface );
    return bt_Release( &impl->IBitmapTransform_iface );
}
static const struct IAgileObjectVtbl bt_agile_vtbl =
{
    bt_agile_QI, bt_agile_AddRef, bt_agile_Release,
};

static HRESULT create_bitmap_transform( IBitmapTransform **out )
{
    struct bitmap_transform *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapTransform_iface.lpVtbl = &bt_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bt_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->interpolation_mode = BitmapInterpolationMode_Fant;
    impl->flip = BitmapFlip_None;
    impl->rotation = BitmapRotation_None;
    *out = &impl->IBitmapTransform_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.PixelDataProvider
 * ============================================================================ */

struct pixel_data_provider
{
    IPixelDataProvider IPixelDataProvider_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    BYTE *data; /* CoTaskMemAlloc'd */
    UINT32 size;
    BOOL detached;
};

static inline struct pixel_data_provider *impl_from_IPixelDataProvider( IPixelDataProvider *iface )
{
    return CONTAINING_RECORD( iface, struct pixel_data_provider, IPixelDataProvider_iface );
}

static HRESULT WINAPI pdp_QueryInterface( IPixelDataProvider *iface, REFIID iid, void **out )
{
    struct pixel_data_provider *impl = impl_from_IPixelDataProvider( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPixelDataProvider ))
    {
        *out = &impl->IPixelDataProvider_iface;
        IPixelDataProvider_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI pdp_AddRef( IPixelDataProvider *iface )
{
    return InterlockedIncrement( &impl_from_IPixelDataProvider( iface )->ref );
}

static ULONG WINAPI pdp_Release( IPixelDataProvider *iface )
{
    struct pixel_data_provider *impl = impl_from_IPixelDataProvider( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->data) CoTaskMemFree( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pdp_GetIids( IPixelDataProvider *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IPixelDataProvider };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI pdp_GetRuntimeClassName( IPixelDataProvider *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_PixelDataProvider,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_PixelDataProvider ), name );
}

static HRESULT WINAPI pdp_GetTrustLevel( IPixelDataProvider *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pdp_DetachPixelData( IPixelDataProvider *iface, UINT32 *pixel_data_size,
        BYTE **pixel_data )
{
    struct pixel_data_provider *impl = impl_from_IPixelDataProvider( iface );

    if (!pixel_data_size || !pixel_data) return E_POINTER;
    *pixel_data_size = 0;
    *pixel_data = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->detached)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return RO_E_CLOSED;
    }
    impl->detached = TRUE;
    *pixel_data = impl->data;
    *pixel_data_size = impl->size;
    impl->data = NULL;
    impl->size = 0;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const struct IPixelDataProviderVtbl pdp_vtbl =
{
    pdp_QueryInterface, pdp_AddRef, pdp_Release,
    pdp_GetIids, pdp_GetRuntimeClassName, pdp_GetTrustLevel,
    pdp_DetachPixelData,
};

static HRESULT WINAPI pdp_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct pixel_data_provider *impl = CONTAINING_RECORD( iface, struct pixel_data_provider, IAgileObject_iface );
    return pdp_QueryInterface( &impl->IPixelDataProvider_iface, iid, out );
}
static ULONG WINAPI pdp_agile_AddRef( IAgileObject *iface )
{
    struct pixel_data_provider *impl = CONTAINING_RECORD( iface, struct pixel_data_provider, IAgileObject_iface );
    return pdp_AddRef( &impl->IPixelDataProvider_iface );
}
static ULONG WINAPI pdp_agile_Release( IAgileObject *iface )
{
    struct pixel_data_provider *impl = CONTAINING_RECORD( iface, struct pixel_data_provider, IAgileObject_iface );
    return pdp_Release( &impl->IPixelDataProvider_iface );
}
static const struct IAgileObjectVtbl pdp_agile_vtbl =
{
    pdp_agile_QI, pdp_agile_AddRef, pdp_agile_Release,
};

/* Takes ownership of CoTaskMemAlloc'd `data` on success */
static HRESULT create_pixel_data_provider( BYTE *data, UINT32 size, IPixelDataProvider **out )
{
    struct pixel_data_provider *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPixelDataProvider_iface.lpVtbl = &pdp_vtbl;
    impl->IAgileObject_iface.lpVtbl = &pdp_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->data = data;
    impl->size = size;
    *out = &impl->IPixelDataProvider_iface;
    return S_OK;
}

/* ============================================================================
 * WIC Pixel Format & Transform Pipeline Helpers
 * ============================================================================ */

static void wic_format_to_winrt( const WICPixelFormatGUID *wic_fmt,
        BitmapPixelFormat *fmt, BitmapAlphaMode *alpha )
{
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppPBGRA ))
    {
        *fmt = BitmapPixelFormat_Bgra8; *alpha = BitmapAlphaMode_Premultiplied;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppBGRA ))
    {
        *fmt = BitmapPixelFormat_Bgra8; *alpha = BitmapAlphaMode_Straight;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppBGR ))
    {
        *fmt = BitmapPixelFormat_Bgra8; *alpha = BitmapAlphaMode_Ignore;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppPRGBA ))
    {
        *fmt = BitmapPixelFormat_Rgba8; *alpha = BitmapAlphaMode_Premultiplied;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppRGBA ))
    {
        *fmt = BitmapPixelFormat_Rgba8; *alpha = BitmapAlphaMode_Straight;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppRGB ))
    {
        *fmt = BitmapPixelFormat_Rgba8; *alpha = BitmapAlphaMode_Ignore;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppPRGBA ))
    {
        *fmt = BitmapPixelFormat_Rgba16; *alpha = BitmapAlphaMode_Premultiplied;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppRGBA ))
    {
        *fmt = BitmapPixelFormat_Rgba16; *alpha = BitmapAlphaMode_Straight;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppRGB ))
    {
        *fmt = BitmapPixelFormat_Rgba16; *alpha = BitmapAlphaMode_Ignore;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat8bppGray ))
    {
        *fmt = BitmapPixelFormat_Gray8; *alpha = BitmapAlphaMode_Ignore;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat16bppGray ))
    {
        *fmt = BitmapPixelFormat_Gray16; *alpha = BitmapAlphaMode_Ignore;
    }
    else if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat24bppBGR ) ||
             IsEqualGUID( wic_fmt, &GUID_WICPixelFormat24bppRGB ))
    {
        *fmt = BitmapPixelFormat_Bgra8; *alpha = BitmapAlphaMode_Ignore;
    }
    else
    {
        *fmt = BitmapPixelFormat_Bgra8; *alpha = BitmapAlphaMode_Premultiplied;
    }
}

static BOOL winrt_format_to_wic( BitmapPixelFormat fmt, BitmapAlphaMode alpha,
        WICPixelFormatGUID *wic_fmt, UINT32 *bpp_out )
{
    switch (fmt)
    {
    case BitmapPixelFormat_Bgra8:
        if (alpha == BitmapAlphaMode_Premultiplied) *wic_fmt = GUID_WICPixelFormat32bppPBGRA;
        else *wic_fmt = GUID_WICPixelFormat32bppBGRA;
        *bpp_out = 4;
        return TRUE;
    case BitmapPixelFormat_Rgba8:
        if (alpha == BitmapAlphaMode_Premultiplied) *wic_fmt = GUID_WICPixelFormat32bppPRGBA;
        else *wic_fmt = GUID_WICPixelFormat32bppRGBA;
        *bpp_out = 4;
        return TRUE;
    case BitmapPixelFormat_Rgba16:
        if (alpha == BitmapAlphaMode_Premultiplied) *wic_fmt = GUID_WICPixelFormat64bppPRGBA;
        else *wic_fmt = GUID_WICPixelFormat64bppRGBA;
        *bpp_out = 8;
        return TRUE;
    case BitmapPixelFormat_Gray8:
        if (alpha != BitmapAlphaMode_Ignore) return FALSE;
        *wic_fmt = GUID_WICPixelFormat8bppGray;
        *bpp_out = 1;
        return TRUE;
    case BitmapPixelFormat_Gray16:
        if (alpha != BitmapAlphaMode_Ignore) return FALSE;
        *wic_fmt = GUID_WICPixelFormat16bppGray;
        *bpp_out = 2;
        return TRUE;
    default:
        return FALSE;
    }
}

static WICBitmapInterpolationMode map_interp_mode( BitmapInterpolationMode mode )
{
    switch (mode)
    {
    case BitmapInterpolationMode_NearestNeighbor: return WICBitmapInterpolationModeNearestNeighbor;
    case BitmapInterpolationMode_Linear: return WICBitmapInterpolationModeLinear;
    case BitmapInterpolationMode_Cubic: return WICBitmapInterpolationModeCubic;
    default: return WICBitmapInterpolationModeFant;
    }
}

static HRESULT apply_bitmap_transform( IWICImagingFactory *wic, IWICBitmapSource *in_source,
        IBitmapTransform *transform, IWICBitmapSource **out_source )
{
    IWICBitmapSource *cur = in_source;
    UINT32 sw = 0, sh = 0;
    BitmapInterpolationMode interp = BitmapInterpolationMode_Fant;
    BitmapFlip flip = BitmapFlip_None;
    BitmapRotation rot = BitmapRotation_None;
    BitmapBounds bounds = { 0, 0, 0, 0 };
    UINT cur_w = 0, cur_h = 0;
    HRESULT hr;

    IWICBitmapSource_AddRef( cur );
    if (!transform)
    {
        *out_source = cur;
        return S_OK;
    }

    IBitmapTransform_get_ScaledWidth( transform, &sw );
    IBitmapTransform_get_ScaledHeight( transform, &sh );
    IBitmapTransform_get_InterpolationMode( transform, &interp );
    IBitmapTransform_get_Flip( transform, &flip );
    IBitmapTransform_get_Rotation( transform, &rot );
    IBitmapTransform_get_Bounds( transform, &bounds );

    /* 1. Scale */
    if (sw > 0 || sh > 0)
    {
        hr = IWICBitmapSource_GetSize( cur, &cur_w, &cur_h );
        if (FAILED( hr )) { IWICBitmapSource_Release( cur ); return hr; }
        if (!sw) sw = cur_w;
        if (!sh) sh = cur_h;
        if (sw != cur_w || sh != cur_h)
        {
            IWICBitmapScaler *scaler = NULL;
            hr = IWICImagingFactory_CreateBitmapScaler( wic, &scaler );
            if (FAILED( hr )) { IWICBitmapSource_Release( cur ); return hr; }
            hr = IWICBitmapScaler_Initialize( scaler, cur, sw, sh, map_interp_mode( interp ) );
            IWICBitmapSource_Release( cur );
            if (FAILED( hr )) { IWICBitmapScaler_Release( scaler ); return hr; }
            cur = (IWICBitmapSource *)scaler;
        }
    }

    /* 2. Flip / Rotate */
    if (flip != BitmapFlip_None || rot != BitmapRotation_None)
    {
        WICBitmapTransformOptions opts = WICBitmapTransformRotate0;
        IWICBitmapFlipRotator *fr = NULL;

        if (rot == BitmapRotation_Clockwise90Degrees) opts |= WICBitmapTransformRotate90;
        else if (rot == BitmapRotation_Clockwise180Degrees) opts |= WICBitmapTransformRotate180;
        else if (rot == BitmapRotation_Clockwise270Degrees) opts |= WICBitmapTransformRotate270;

        if (flip == BitmapFlip_Horizontal) opts |= WICBitmapTransformFlipHorizontal;
        else if (flip == BitmapFlip_Vertical) opts |= WICBitmapTransformFlipVertical;

        hr = IWICImagingFactory_CreateBitmapFlipRotator( wic, &fr );
        if (FAILED( hr )) { IWICBitmapSource_Release( cur ); return hr; }
        hr = IWICBitmapFlipRotator_Initialize( fr, cur, opts );
        IWICBitmapSource_Release( cur );
        if (FAILED( hr )) { IWICBitmapFlipRotator_Release( fr ); return hr; }
        cur = (IWICBitmapSource *)fr;
    }

    /* 3. Crop / Bounds */
    if (bounds.Width > 0 && bounds.Height > 0)
    {
        WICRect rect;
        IWICBitmapClipper *clipper = NULL;

        rect.X = (INT)bounds.X;
        rect.Y = (INT)bounds.Y;
        rect.Width = (INT)bounds.Width;
        rect.Height = (INT)bounds.Height;

        hr = IWICImagingFactory_CreateBitmapClipper( wic, &clipper );
        if (FAILED( hr )) { IWICBitmapSource_Release( cur ); return hr; }
        hr = IWICBitmapClipper_Initialize( clipper, cur, &rect );
        IWICBitmapSource_Release( cur );
        if (FAILED( hr )) { IWICBitmapClipper_Release( clipper ); return hr; }
        cur = (IWICBitmapSource *)clipper;
    }

    *out_source = cur;
    return S_OK;
}

static HRESULT wic_extract_pixels( IWICImagingFactory *wic, IWICBitmapSource *frame_src,
        BitmapPixelFormat target_fmt, BitmapAlphaMode target_alpha, IBitmapTransform *transform,
        BYTE **pixels_out, UINT32 *size_out, UINT32 *width_out, UINT32 *height_out )
{
    WICPixelFormatGUID dst_wic_fmt, cur_wic_fmt;
    UINT32 bpp = 4;
    IWICBitmapSource *transformed = NULL, *converted = NULL;
    UINT out_w = 0, out_h = 0;
    UINT64 stride, total;
    BYTE *buf = NULL;
    HRESULT hr;

    if (!winrt_format_to_wic( target_fmt, target_alpha, &dst_wic_fmt, &bpp ))
        return E_INVALIDARG;

    hr = apply_bitmap_transform( wic, frame_src, transform, &transformed );
    if (FAILED( hr )) return hr;

    hr = IWICBitmapSource_GetPixelFormat( transformed, &cur_wic_fmt );
    if (FAILED( hr )) { IWICBitmapSource_Release( transformed ); return hr; }

    if (IsEqualGUID( &cur_wic_fmt, &dst_wic_fmt ))
    {
        converted = transformed;
        IWICBitmapSource_AddRef( converted );
    }
    else
    {
        IWICFormatConverter *fc = NULL;
        hr = IWICImagingFactory_CreateFormatConverter( wic, &fc );
        if (FAILED( hr )) { IWICBitmapSource_Release( transformed ); return hr; }
        hr = IWICFormatConverter_Initialize( fc, transformed, &dst_wic_fmt,
                                             WICBitmapDitherTypeNone, NULL, 0.0,
                                             WICBitmapPaletteTypeCustom );
        if (FAILED( hr ))
        {
            IWICFormatConverter_Release( fc );
            IWICBitmapSource_Release( transformed );
            return hr;
        }
        converted = (IWICBitmapSource *)fc;
    }
    IWICBitmapSource_Release( transformed );

    hr = IWICBitmapSource_GetSize( converted, &out_w, &out_h );
    if (FAILED( hr )) { IWICBitmapSource_Release( converted ); return hr; }

    stride = (UINT64)out_w * bpp;
    total = stride * (UINT64)out_h;
    if (!total || total > INT32_MAX)
    {
        IWICBitmapSource_Release( converted );
        return E_INVALIDARG;
    }

    if (!(buf = CoTaskMemAlloc( (SIZE_T)total )))
    {
        IWICBitmapSource_Release( converted );
        return E_OUTOFMEMORY;
    }

    hr = IWICBitmapSource_CopyPixels( converted, NULL, (UINT)stride, (UINT)total, buf );
    IWICBitmapSource_Release( converted );
    if (FAILED( hr ))
    {
        CoTaskMemFree( buf );
        return hr;
    }

    if (target_alpha == BitmapAlphaMode_Ignore)
    {
        UINT64 count = (UINT64)out_w * (UINT64)out_h, i;
        if (target_fmt == BitmapPixelFormat_Bgra8 || target_fmt == BitmapPixelFormat_Rgba8)
        {
            for (i = 0; i < count; i++) buf[i * 4 + 3] = 0xFF;
        }
        else if (target_fmt == BitmapPixelFormat_Rgba16)
        {
            UINT16 *p16 = (UINT16 *)buf;
            for (i = 0; i < count; i++) p16[i * 4 + 3] = 0xFFFF;
        }
    }

    *pixels_out = buf;
    *size_out = (UINT32)total;
    if (width_out) *width_out = out_w;
    if (height_out) *height_out = out_h;
    return S_OK;
}

static HRESULT create_software_bitmap_from_pixels( BitmapPixelFormat fmt, BitmapAlphaMode alpha,
        UINT32 width, UINT32 height, DOUBLE dpi_x, DOUBLE dpi_y,
        const BYTE *pixels, UINT32 size, ISoftwareBitmap **out )
{
    HSTRING classid = NULL;
    ISoftwareBitmapFactory *sb_factory = NULL;
    ISoftwareBitmap *sb = NULL;
    IBuffer *buf = NULL;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap,
                              wcslen( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap ), &classid );
    if (FAILED( hr )) return hr;

    hr = RoGetActivationFactory( classid, &IID_ISoftwareBitmapFactory, (void **)&sb_factory );
    WindowsDeleteString( classid );
    if (FAILED( hr )) return hr;

    hr = ISoftwareBitmapFactory_CreateWithAlpha( sb_factory, fmt, (INT32)width, (INT32)height, alpha, &sb );
    ISoftwareBitmapFactory_Release( sb_factory );
    if (FAILED( hr )) return hr;

    if (dpi_x > 0.0) ISoftwareBitmap_put_DpiX( sb, dpi_x );
    if (dpi_y > 0.0) ISoftwareBitmap_put_DpiY( sb, dpi_y );

    buf = create_local_buffer( size, pixels, size );
    if (!buf)
    {
        ISoftwareBitmap_Release( sb );
        return E_OUTOFMEMORY;
    }

    hr = ISoftwareBitmap_CopyFromBuffer( sb, buf );
    IBuffer_Release( buf );
    if (FAILED( hr ))
    {
        ISoftwareBitmap_Release( sb );
        return hr;
    }

    *out = sb;
    return S_OK;
}

static HRESULT encode_wic_source_to_image_stream( IWICImagingFactory *wic, IWICBitmapSource *src,
        IRandomAccessStreamWithContentType **out )
{
    IStream *mem_stream = NULL;
    IWICBitmapEncoder *enc = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    UINT w = 0, h = 0;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
    STATSTG st;
    LARGE_INTEGER zero = {{ 0 }};
    BYTE *bytes = NULL;
    ULONG read = 0;
    HRESULT hr;

    hr = CreateStreamOnHGlobal( NULL, TRUE, &mem_stream );
    if (FAILED( hr )) return hr;

    hr = IWICImagingFactory_CreateEncoder( wic, &GUID_ContainerFormatPng, NULL, &enc );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapEncoder_Initialize( enc, mem_stream, WICBitmapEncoderNoCache );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapEncoder_CreateNewFrame( enc, &frame, NULL );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_Initialize( frame, NULL );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapSource_GetSize( src, &w, &h );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_SetSize( frame, w, h );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_SetPixelFormat( frame, &fmt );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_WriteSource( frame, src, NULL );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_Commit( frame );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapEncoder_Commit( enc );

    if (frame) IWICBitmapFrameEncode_Release( frame );
    if (enc) IWICBitmapEncoder_Release( enc );

    if (SUCCEEDED( hr ))
        hr = IStream_Stat( mem_stream, &st, STATFLAG_NONAME );
    if (SUCCEEDED( hr ))
    {
        bytes = malloc( (size_t)(st.cbSize.QuadPart ? st.cbSize.QuadPart : 1) );
        if (!bytes) hr = E_OUTOFMEMORY;
    }
    if (SUCCEEDED( hr ))
    {
        IStream_Seek( mem_stream, zero, STREAM_SEEK_SET, NULL );
        hr = IStream_Read( mem_stream, bytes, (ULONG)st.cbSize.QuadPart, &read );
        if (SUCCEEDED( hr ))
            hr = create_image_stream( bytes, read, L"image/png", out );
    }

    free( bytes );
    IStream_Release( mem_stream );
    return hr;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapFrame
 * ============================================================================ */

struct bitmap_frame
{
    IBitmapFrame IBitmapFrame_iface;
    IBitmapFrameWithSoftwareBitmap IBitmapFrameWithSoftwareBitmap_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IWICImagingFactory *wic;
    IWICBitmapFrameDecode *wic_frame;
    BitmapPixelFormat pixel_format;
    BitmapAlphaMode alpha_mode;
    DOUBLE dpi_x;
    DOUBLE dpi_y;
    UINT32 width;
    UINT32 height;
};

static inline struct bitmap_frame *impl_from_IBitmapFrame( IBitmapFrame *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_frame, IBitmapFrame_iface );
}

static HRESULT WINAPI bf_QueryInterface( IBitmapFrame *iface, REFIID iid, void **out )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapFrame ))
    {
        *out = &impl->IBitmapFrame_iface;
        IBitmapFrame_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapFrameWithSoftwareBitmap ))
    {
        *out = &impl->IBitmapFrameWithSoftwareBitmap_iface;
        IBitmapFrameWithSoftwareBitmap_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI bf_AddRef( IBitmapFrame *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapFrame( iface )->ref );
}

static ULONG WINAPI bf_Release( IBitmapFrame *iface )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->wic_frame) IWICBitmapFrameDecode_Release( impl->wic_frame );
        if (impl->wic) IWICImagingFactory_Release( impl->wic );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bf_GetIids( IBitmapFrame *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapFrame, IID_IBitmapFrameWithSoftwareBitmap };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI bf_GetRuntimeClassName( IBitmapFrame *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapFrame,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapFrame ), name );
}

static HRESULT WINAPI bf_GetTrustLevel( IBitmapFrame *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bf_GetThumbnailAsync( IBitmapFrame *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CImageStream **async_info )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    IWICBitmapSource *thumb = NULL;
    IRandomAccessStreamWithContentType *stream = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    hr = IWICBitmapFrameDecode_GetThumbnail( impl->wic_frame, &thumb );
    if (SUCCEEDED( hr ) && thumb)
    {
        hr = encode_wic_source_to_image_stream( impl->wic, thumb, &stream );
        IWICBitmapSource_Release( thumb );
    }
    hr = create_image_stream_op_async( hr, stream, async_info );
    if (stream) IRandomAccessStreamWithContentType_Release( stream );
    return hr;
}

static HRESULT WINAPI bf_get_BitmapProperties( IBitmapFrame *iface, IBitmapPropertiesView **value )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    IWICMetadataQueryReader *reader = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    IWICBitmapFrameDecode_GetMetadataQueryReader( impl->wic_frame, &reader );
    hr = create_bitmap_properties_view( reader, value );
    if (reader) IWICMetadataQueryReader_Release( reader );
    return hr;
}

static HRESULT WINAPI bf_get_BitmapPixelFormat( IBitmapFrame *iface, BitmapPixelFormat *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->pixel_format;
    return S_OK;
}

static HRESULT WINAPI bf_get_BitmapAlphaMode( IBitmapFrame *iface, BitmapAlphaMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->alpha_mode;
    return S_OK;
}

static HRESULT WINAPI bf_get_DpiX( IBitmapFrame *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->dpi_x;
    return S_OK;
}

static HRESULT WINAPI bf_get_DpiY( IBitmapFrame *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->dpi_y;
    return S_OK;
}

static HRESULT WINAPI bf_get_PixelWidth( IBitmapFrame *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->width;
    return S_OK;
}

static HRESULT WINAPI bf_get_PixelHeight( IBitmapFrame *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->height;
    return S_OK;
}

static HRESULT WINAPI bf_get_OrientedPixelWidth( IBitmapFrame *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->width;
    return S_OK;
}

static HRESULT WINAPI bf_get_OrientedPixelHeight( IBitmapFrame *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapFrame( iface )->height;
    return S_OK;
}

static HRESULT WINAPI bf_GetPixelDataTransformedAsync( IBitmapFrame *iface,
        BitmapPixelFormat pixel_format, BitmapAlphaMode alpha_mode,
        IBitmapTransform *transform, ExifOrientationMode exif_orientation_mode,
        ColorManagementMode color_management_mode,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider **async_info )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    BYTE *pixels = NULL;
    UINT32 size = 0;
    IPixelDataProvider *provider = NULL;
    HRESULT hr;

    TRACE( "iface %p, fmt %d, alpha %d, transform %p.\n", iface, pixel_format, alpha_mode, transform );

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    hr = wic_extract_pixels( impl->wic, (IWICBitmapSource *)impl->wic_frame,
                             pixel_format, alpha_mode, transform, &pixels, &size, NULL, NULL );
    if (SUCCEEDED( hr ))
    {
        hr = create_pixel_data_provider( pixels, size, &provider );
        if (FAILED( hr )) CoTaskMemFree( pixels );
    }

    hr = create_pixel_data_op_async( hr, provider, async_info );
    if (provider) IPixelDataProvider_Release( provider );
    return hr;
}

static HRESULT WINAPI bf_GetPixelDataAsync( IBitmapFrame *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider **async_info )
{
    struct bitmap_frame *impl = impl_from_IBitmapFrame( iface );
    return bf_GetPixelDataTransformedAsync( iface, impl->pixel_format, impl->alpha_mode, NULL,
                                            ExifOrientationMode_RespectExifOrientation,
                                            ColorManagementMode_ColorManageToSRgb, async_info );
}

static const struct IBitmapFrameVtbl bf_vtbl =
{
    bf_QueryInterface, bf_AddRef, bf_Release,
    bf_GetIids, bf_GetRuntimeClassName, bf_GetTrustLevel,
    bf_GetThumbnailAsync, bf_get_BitmapProperties,
    bf_get_BitmapPixelFormat, bf_get_BitmapAlphaMode,
    bf_get_DpiX, bf_get_DpiY,
    bf_get_PixelWidth, bf_get_PixelHeight,
    bf_get_OrientedPixelWidth, bf_get_OrientedPixelHeight,
    bf_GetPixelDataAsync, bf_GetPixelDataTransformedAsync,
};

DEFINE_IINSPECTABLE_( bf_sb, IBitmapFrameWithSoftwareBitmap, struct bitmap_frame,
                      bf_from_sb, IBitmapFrameWithSoftwareBitmap_iface, &impl->IBitmapFrame_iface )

static HRESULT WINAPI bf_sb_GetSoftwareBitmapTransformedAsync( IBitmapFrameWithSoftwareBitmap *iface,
        BitmapPixelFormat pixel_format, BitmapAlphaMode alpha_mode,
        IBitmapTransform *transform, ExifOrientationMode exif_orientation_mode,
        ColorManagementMode color_management_mode,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    struct bitmap_frame *impl = bf_from_sb( iface );
    BYTE *pixels = NULL;
    UINT32 size = 0, out_w = 0, out_h = 0;
    ISoftwareBitmap *sb = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;

    hr = wic_extract_pixels( impl->wic, (IWICBitmapSource *)impl->wic_frame,
                             pixel_format, alpha_mode, transform,
                             &pixels, &size, &out_w, &out_h );
    if (SUCCEEDED( hr ))
    {
        hr = create_software_bitmap_from_pixels( pixel_format, alpha_mode, out_w, out_h,
                                                 impl->dpi_x, impl->dpi_y, pixels, size, &sb );
        CoTaskMemFree( pixels );
    }

    hr = create_software_bitmap_op_async( hr, sb, value );
    if (sb) ISoftwareBitmap_Release( sb );
    return hr;
}

static HRESULT WINAPI bf_sb_GetSoftwareBitmapConvertedAsync( IBitmapFrameWithSoftwareBitmap *iface,
        BitmapPixelFormat pixel_format, BitmapAlphaMode alpha_mode,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    return bf_sb_GetSoftwareBitmapTransformedAsync( iface, pixel_format, alpha_mode, NULL,
                                                    ExifOrientationMode_RespectExifOrientation,
                                                    ColorManagementMode_ColorManageToSRgb, value );
}

static HRESULT WINAPI bf_sb_GetSoftwareBitmapAsync( IBitmapFrameWithSoftwareBitmap *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    struct bitmap_frame *impl = bf_from_sb( iface );
    return bf_sb_GetSoftwareBitmapConvertedAsync( iface, impl->pixel_format, impl->alpha_mode, value );
}

static const struct IBitmapFrameWithSoftwareBitmapVtbl bf_sb_vtbl =
{
    bf_sb_QueryInterface, bf_sb_AddRef, bf_sb_Release,
    bf_sb_GetIids, bf_sb_GetRuntimeClassName, bf_sb_GetTrustLevel,
    bf_sb_GetSoftwareBitmapAsync,
    bf_sb_GetSoftwareBitmapConvertedAsync,
    bf_sb_GetSoftwareBitmapTransformedAsync,
};

static HRESULT WINAPI bf_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_frame *impl = CONTAINING_RECORD( iface, struct bitmap_frame, IAgileObject_iface );
    return bf_QueryInterface( &impl->IBitmapFrame_iface, iid, out );
}
static ULONG WINAPI bf_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_frame *impl = CONTAINING_RECORD( iface, struct bitmap_frame, IAgileObject_iface );
    return bf_AddRef( &impl->IBitmapFrame_iface );
}
static ULONG WINAPI bf_agile_Release( IAgileObject *iface )
{
    struct bitmap_frame *impl = CONTAINING_RECORD( iface, struct bitmap_frame, IAgileObject_iface );
    return bf_Release( &impl->IBitmapFrame_iface );
}
static const struct IAgileObjectVtbl bf_agile_vtbl =
{
    bf_agile_QI, bf_agile_AddRef, bf_agile_Release,
};

static HRESULT create_bitmap_frame( IWICImagingFactory *wic, IWICBitmapFrameDecode *wic_frame,
        IBitmapFrame **out )
{
    struct bitmap_frame *impl;
    WICPixelFormatGUID wic_fmt;
    UINT w = 0, h = 0;
    DOUBLE dx = 96.0, dy = 96.0;
    HRESULT hr;

    if (!wic || !wic_frame || !out) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    hr = IWICBitmapFrameDecode_GetSize( wic_frame, &w, &h );
    if (FAILED( hr )) { free( impl ); return hr; }
    if (FAILED( IWICBitmapFrameDecode_GetResolution( wic_frame, &dx, &dy ) ) || dx <= 0.0 || dy <= 0.0)
    {
        dx = 96.0; dy = 96.0;
    }
    hr = IWICBitmapFrameDecode_GetPixelFormat( wic_frame, &wic_fmt );
    if (FAILED( hr )) { free( impl ); return hr; }

    impl->IBitmapFrame_iface.lpVtbl = &bf_vtbl;
    impl->IBitmapFrameWithSoftwareBitmap_iface.lpVtbl = &bf_sb_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bf_agile_vtbl;
    impl->ref = 1;
    impl->wic = wic;
    IWICImagingFactory_AddRef( wic );
    impl->wic_frame = wic_frame;
    IWICBitmapFrameDecode_AddRef( wic_frame );
    wic_format_to_winrt( &wic_fmt, &impl->pixel_format, &impl->alpha_mode );
    impl->dpi_x = dx;
    impl->dpi_y = dy;
    impl->width = w;
    impl->height = h;

    *out = &impl->IBitmapFrame_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapDecoder
 * ============================================================================ */

struct bitmap_decoder
{
    IBitmapDecoder IBitmapDecoder_iface;
    IBitmapFrame IBitmapFrame_iface;
    IBitmapFrameWithSoftwareBitmap IBitmapFrameWithSoftwareBitmap_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IWICImagingFactory *wic;
    IWICBitmapDecoder *wic_decoder;
    IStream *stream;
    UINT32 frame_count;
    IBitmapFrame *frame0;
    IBitmapFrameWithSoftwareBitmap *frame0_sb;
};

static inline struct bitmap_decoder *impl_from_IBitmapDecoder( IBitmapDecoder *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_decoder, IBitmapDecoder_iface );
}

static HRESULT WINAPI bd_QueryInterface( IBitmapDecoder *iface, REFIID iid, void **out )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapDecoder ))
    {
        *out = &impl->IBitmapDecoder_iface;
        IBitmapDecoder_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapFrame ))
    {
        *out = &impl->IBitmapFrame_iface;
        IBitmapFrame_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapFrameWithSoftwareBitmap ))
    {
        *out = &impl->IBitmapFrameWithSoftwareBitmap_iface;
        IBitmapFrameWithSoftwareBitmap_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI bd_AddRef( IBitmapDecoder *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapDecoder( iface )->ref );
}

static ULONG WINAPI bd_Release( IBitmapDecoder *iface )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->frame0_sb) IBitmapFrameWithSoftwareBitmap_Release( impl->frame0_sb );
        if (impl->frame0) IBitmapFrame_Release( impl->frame0 );
        if (impl->wic_decoder) IWICBitmapDecoder_Release( impl->wic_decoder );
        if (impl->stream) IStream_Release( impl->stream );
        if (impl->wic) IWICImagingFactory_Release( impl->wic );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bd_GetIids( IBitmapDecoder *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapDecoder, IID_IBitmapFrame, IID_IBitmapFrameWithSoftwareBitmap };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI bd_GetRuntimeClassName( IBitmapDecoder *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapDecoder,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapDecoder ), name );
}

static HRESULT WINAPI bd_GetTrustLevel( IBitmapDecoder *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bd_get_BitmapContainerProperties( IBitmapDecoder *iface,
        IBitmapPropertiesView **value )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    IWICMetadataQueryReader *reader = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    IWICBitmapDecoder_GetMetadataQueryReader( impl->wic_decoder, &reader );
    hr = create_bitmap_properties_view( reader, value );
    if (reader) IWICMetadataQueryReader_Release( reader );
    return hr;
}

static HRESULT WINAPI bd_get_DecoderInformation( IBitmapDecoder *iface,
        IBitmapCodecInformation **value )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    IWICBitmapDecoderInfo *dec_info = NULL;
    IWICBitmapCodecInfo *codec_info = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IWICBitmapDecoder_GetDecoderInfo( impl->wic_decoder, &dec_info );
    if (FAILED( hr )) return hr;
    hr = IWICBitmapDecoderInfo_QueryInterface( dec_info, &IID_IWICBitmapCodecInfo, (void **)&codec_info );
    IWICBitmapDecoderInfo_Release( dec_info );
    if (FAILED( hr )) return hr;
    hr = create_codec_info_from_wic( codec_info, value );
    IWICBitmapCodecInfo_Release( codec_info );
    return hr;
}

static HRESULT WINAPI bd_get_FrameCount( IBitmapDecoder *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapDecoder( iface )->frame_count;
    return S_OK;
}

static HRESULT WINAPI bd_GetPreviewAsync( IBitmapDecoder *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CImageStream **async_info )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    IWICBitmapSource *preview = NULL;
    IRandomAccessStreamWithContentType *stream = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    hr = IWICBitmapDecoder_GetPreview( impl->wic_decoder, &preview );
    if (SUCCEEDED( hr ) && preview)
    {
        hr = encode_wic_source_to_image_stream( impl->wic, preview, &stream );
        IWICBitmapSource_Release( preview );
    }
    hr = create_image_stream_op_async( hr, stream, async_info );
    if (stream) IRandomAccessStreamWithContentType_Release( stream );
    return hr;
}

static HRESULT WINAPI bd_GetFrameAsync( IBitmapDecoder *iface, UINT32 frame_index,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapFrame **async_info )
{
    struct bitmap_decoder *impl = impl_from_IBitmapDecoder( iface );
    IWICBitmapFrameDecode *wic_frame = NULL;
    IBitmapFrame *frame = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    if (frame_index == 0 && impl->frame0)
        return create_frame_op_async( S_OK, impl->frame0, async_info );

    hr = IWICBitmapDecoder_GetFrame( impl->wic_decoder, frame_index, &wic_frame );
    if (SUCCEEDED( hr ))
    {
        hr = create_bitmap_frame( impl->wic, wic_frame, &frame );
        IWICBitmapFrameDecode_Release( wic_frame );
    }
    hr = create_frame_op_async( hr, frame, async_info );
    if (frame) IBitmapFrame_Release( frame );
    return hr;
}

static const struct IBitmapDecoderVtbl bd_vtbl =
{
    bd_QueryInterface, bd_AddRef, bd_Release,
    bd_GetIids, bd_GetRuntimeClassName, bd_GetTrustLevel,
    bd_get_BitmapContainerProperties,
    bd_get_DecoderInformation,
    bd_get_FrameCount,
    bd_GetPreviewAsync,
    bd_GetFrameAsync,
};

/* BitmapDecoder IBitmapFrame delegation to frame 0 */
DEFINE_IINSPECTABLE_( bd_frame, IBitmapFrame, struct bitmap_decoder,
                      bd_from_frame, IBitmapFrame_iface, &impl->IBitmapDecoder_iface )

static HRESULT WINAPI bd_frame_GetThumbnailAsync( IBitmapFrame *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CImageStream **async_info )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return create_image_stream_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, async_info );
    return IBitmapFrame_GetThumbnailAsync( impl->frame0, async_info );
}
static HRESULT WINAPI bd_frame_get_BitmapProperties( IBitmapFrame *iface, IBitmapPropertiesView **v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_BitmapProperties( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_BitmapPixelFormat( IBitmapFrame *iface, BitmapPixelFormat *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_BitmapPixelFormat( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_BitmapAlphaMode( IBitmapFrame *iface, BitmapAlphaMode *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_BitmapAlphaMode( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_DpiX( IBitmapFrame *iface, DOUBLE *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_DpiX( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_DpiY( IBitmapFrame *iface, DOUBLE *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_DpiY( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_PixelWidth( IBitmapFrame *iface, UINT32 *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_PixelWidth( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_PixelHeight( IBitmapFrame *iface, UINT32 *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_PixelHeight( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_OrientedPixelWidth( IBitmapFrame *iface, UINT32 *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_OrientedPixelWidth( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_get_OrientedPixelHeight( IBitmapFrame *iface, UINT32 *v )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return WINCODEC_ERR_FRAMEMISSING;
    return IBitmapFrame_get_OrientedPixelHeight( impl->frame0, v );
}
static HRESULT WINAPI bd_frame_GetPixelDataAsync( IBitmapFrame *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider **async_info )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return create_pixel_data_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, async_info );
    return IBitmapFrame_GetPixelDataAsync( impl->frame0, async_info );
}
static HRESULT WINAPI bd_frame_GetPixelDataTransformedAsync( IBitmapFrame *iface,
        BitmapPixelFormat fmt, BitmapAlphaMode alpha, IBitmapTransform *transform,
        ExifOrientationMode exif, ColorManagementMode cm,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider **async_info )
{
    struct bitmap_decoder *impl = bd_from_frame( iface );
    if (!impl->frame0) return create_pixel_data_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, async_info );
    return IBitmapFrame_GetPixelDataTransformedAsync( impl->frame0, fmt, alpha, transform, exif, cm, async_info );
}

static const struct IBitmapFrameVtbl bd_frame_vtbl =
{
    bd_frame_QueryInterface, bd_frame_AddRef, bd_frame_Release,
    bd_frame_GetIids, bd_frame_GetRuntimeClassName, bd_frame_GetTrustLevel,
    bd_frame_GetThumbnailAsync, bd_frame_get_BitmapProperties,
    bd_frame_get_BitmapPixelFormat, bd_frame_get_BitmapAlphaMode,
    bd_frame_get_DpiX, bd_frame_get_DpiY,
    bd_frame_get_PixelWidth, bd_frame_get_PixelHeight,
    bd_frame_get_OrientedPixelWidth, bd_frame_get_OrientedPixelHeight,
    bd_frame_GetPixelDataAsync, bd_frame_GetPixelDataTransformedAsync,
};

/* BitmapDecoder IBitmapFrameWithSoftwareBitmap delegation to frame 0 */
DEFINE_IINSPECTABLE_( bd_frame_sb, IBitmapFrameWithSoftwareBitmap, struct bitmap_decoder,
                      bd_from_frame_sb, IBitmapFrameWithSoftwareBitmap_iface, &impl->IBitmapDecoder_iface )

static HRESULT WINAPI bd_frame_sb_GetSoftwareBitmapAsync( IBitmapFrameWithSoftwareBitmap *iface,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    struct bitmap_decoder *impl = bd_from_frame_sb( iface );
    if (!impl->frame0_sb) return create_software_bitmap_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, value );
    return IBitmapFrameWithSoftwareBitmap_GetSoftwareBitmapAsync( impl->frame0_sb, value );
}
static HRESULT WINAPI bd_frame_sb_GetSoftwareBitmapConvertedAsync( IBitmapFrameWithSoftwareBitmap *iface,
        BitmapPixelFormat fmt, BitmapAlphaMode alpha,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    struct bitmap_decoder *impl = bd_from_frame_sb( iface );
    if (!impl->frame0_sb) return create_software_bitmap_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, value );
    return IBitmapFrameWithSoftwareBitmap_GetSoftwareBitmapConvertedAsync( impl->frame0_sb, fmt, alpha, value );
}
static HRESULT WINAPI bd_frame_sb_GetSoftwareBitmapTransformedAsync( IBitmapFrameWithSoftwareBitmap *iface,
        BitmapPixelFormat fmt, BitmapAlphaMode alpha, IBitmapTransform *transform,
        ExifOrientationMode exif, ColorManagementMode cm,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    struct bitmap_decoder *impl = bd_from_frame_sb( iface );
    if (!impl->frame0_sb) return create_software_bitmap_op_async( WINCODEC_ERR_FRAMEMISSING, NULL, value );
    return IBitmapFrameWithSoftwareBitmap_GetSoftwareBitmapTransformedAsync( impl->frame0_sb, fmt, alpha, transform, exif, cm, value );
}

static const struct IBitmapFrameWithSoftwareBitmapVtbl bd_frame_sb_vtbl =
{
    bd_frame_sb_QueryInterface, bd_frame_sb_AddRef, bd_frame_sb_Release,
    bd_frame_sb_GetIids, bd_frame_sb_GetRuntimeClassName, bd_frame_sb_GetTrustLevel,
    bd_frame_sb_GetSoftwareBitmapAsync,
    bd_frame_sb_GetSoftwareBitmapConvertedAsync,
    bd_frame_sb_GetSoftwareBitmapTransformedAsync,
};

static HRESULT WINAPI bd_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_decoder *impl = CONTAINING_RECORD( iface, struct bitmap_decoder, IAgileObject_iface );
    return bd_QueryInterface( &impl->IBitmapDecoder_iface, iid, out );
}
static ULONG WINAPI bd_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_decoder *impl = CONTAINING_RECORD( iface, struct bitmap_decoder, IAgileObject_iface );
    return bd_AddRef( &impl->IBitmapDecoder_iface );
}
static ULONG WINAPI bd_agile_Release( IAgileObject *iface )
{
    struct bitmap_decoder *impl = CONTAINING_RECORD( iface, struct bitmap_decoder, IAgileObject_iface );
    return bd_Release( &impl->IBitmapDecoder_iface );
}
static const struct IAgileObjectVtbl bd_agile_vtbl =
{
    bd_agile_QI, bd_agile_AddRef, bd_agile_Release,
};

static HRESULT create_bitmap_decoder_internal( const GUID *decoder_id, IRandomAccessStream *ras,
        IBitmapDecoder **out )
{
    IWICImagingFactory *wic = NULL;
    IWICBitmapDecoder *wic_dec = NULL;
    IWICBitmapFrameDecode *wic_frame0 = NULL;
    IStream *stream = NULL;
    struct bitmap_decoder *impl = NULL;
    UINT frame_count = 0;
    LARGE_INTEGER zero = {{ 0 }};
    HRESULT hr;

    if (!ras || !out) return E_INVALIDARG;
    *out = NULL;

    hr = WICCreateImagingFactory_Proxy( WINCODEC_SDK_VERSION, &wic );
    if (FAILED( hr )) return hr;

    hr = create_ras_istream( ras, &stream );
    if (FAILED( hr )) { IWICImagingFactory_Release( wic ); return hr; }

    IStream_Seek( stream, zero, STREAM_SEEK_SET, NULL );

    if (decoder_id)
    {
        hr = CoCreateInstance( decoder_id, NULL, CLSCTX_INPROC_SERVER, &IID_IWICBitmapDecoder, (void **)&wic_dec );
        if (SUCCEEDED( hr ))
            hr = IWICBitmapDecoder_Initialize( wic_dec, stream, WICDecodeMetadataCacheOnDemand );
        if (FAILED( hr ))
        {
            if (wic_dec) { IWICBitmapDecoder_Release( wic_dec ); wic_dec = NULL; }
            IStream_Seek( stream, zero, STREAM_SEEK_SET, NULL );
            hr = IWICImagingFactory_CreateDecoderFromStream( wic, stream, NULL,
                                                             WICDecodeMetadataCacheOnDemand, &wic_dec );
        }
    }
    else
    {
        hr = IWICImagingFactory_CreateDecoderFromStream( wic, stream, NULL,
                                                         WICDecodeMetadataCacheOnDemand, &wic_dec );
    }
    if (FAILED( hr )) goto fail;

    hr = IWICBitmapDecoder_GetFrameCount( wic_dec, &frame_count );
    if (FAILED( hr )) goto fail;

    if (!(impl = calloc( 1, sizeof(*impl) ))) { hr = E_OUTOFMEMORY; goto fail; }
    impl->IBitmapDecoder_iface.lpVtbl = &bd_vtbl;
    impl->IBitmapFrame_iface.lpVtbl = &bd_frame_vtbl;
    impl->IBitmapFrameWithSoftwareBitmap_iface.lpVtbl = &bd_frame_sb_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bd_agile_vtbl;
    impl->ref = 1;
    impl->wic = wic;
    impl->wic_decoder = wic_dec;
    impl->stream = stream;
    impl->frame_count = frame_count;

    if (frame_count > 0 && SUCCEEDED( IWICBitmapDecoder_GetFrame( wic_dec, 0, &wic_frame0 ) ))
    {
        if (SUCCEEDED( create_bitmap_frame( wic, wic_frame0, &impl->frame0 ) ))
            IBitmapFrame_QueryInterface( impl->frame0, &IID_IBitmapFrameWithSoftwareBitmap,
                                         (void **)&impl->frame0_sb );
        IWICBitmapFrameDecode_Release( wic_frame0 );
    }

    *out = &impl->IBitmapDecoder_iface;
    return S_OK;

fail:
    if (wic_dec) IWICBitmapDecoder_Release( wic_dec );
    if (stream) IStream_Release( stream );
    if (wic) IWICImagingFactory_Release( wic );
    return hr;
}

/* ============================================================================
 * Windows.Graphics.Imaging.BitmapEncoder
 * ============================================================================ */

struct bitmap_encoder
{
    IBitmapEncoder IBitmapEncoder_iface;
    IBitmapEncoderWithSoftwareBitmap IBitmapEncoderWithSoftwareBitmap_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    SRWLOCK lock;
    IWICImagingFactory *wic;
    IWICBitmapEncoder *wic_encoder;
    IWICBitmapFrameEncode *wic_frame;
    IStream *stream;
    IBitmapTransform *transform;
    IBitmapProperties *frame_props;
    IBitmapProperties *container_props;
    BOOL is_thumbnail_generated;
    UINT32 generated_thumb_w;
    UINT32 generated_thumb_h;
    BOOL has_pixels;
    BOOL flushed;
    BitmapPixelFormat pixel_format;
    BitmapAlphaMode alpha_mode;
    UINT32 pixel_width;
    UINT32 pixel_height;
    DOUBLE dpi_x;
    DOUBLE dpi_y;
    BYTE *pixels;
    UINT32 pixels_size;
};

static inline struct bitmap_encoder *impl_from_IBitmapEncoder( IBitmapEncoder *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_encoder, IBitmapEncoder_iface );
}

static HRESULT encoder_commit_current_frame( struct bitmap_encoder *impl )
{
    WICPixelFormatGUID src_wic_fmt, enc_wic_fmt;
    UINT32 bpp = 4;
    UINT out_w = 0, out_h = 0;
    IWICBitmap *wic_bmp = NULL;
    IWICBitmapSource *transformed = NULL, *final_src = NULL;
    HRESULT hr;

    if (!impl->wic_frame || !impl->has_pixels) return S_OK;

    if (!winrt_format_to_wic( impl->pixel_format, impl->alpha_mode, &src_wic_fmt, &bpp ))
        return E_INVALIDARG;

    hr = IWICImagingFactory_CreateBitmapFromMemory( impl->wic, impl->pixel_width, impl->pixel_height,
                                                    &src_wic_fmt, impl->pixel_width * bpp,
                                                    impl->pixels_size, impl->pixels, &wic_bmp );
    if (FAILED( hr )) return hr;

    hr = apply_bitmap_transform( impl->wic, (IWICBitmapSource *)wic_bmp, impl->transform, &transformed );
    IWICBitmap_Release( wic_bmp );
    if (FAILED( hr )) return hr;

    hr = IWICBitmapSource_GetSize( transformed, &out_w, &out_h );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_SetSize( impl->wic_frame, out_w, out_h );
    if (SUCCEEDED( hr ) && impl->dpi_x > 0.0 && impl->dpi_y > 0.0)
        IWICBitmapFrameEncode_SetResolution( impl->wic_frame, impl->dpi_x, impl->dpi_y );

    enc_wic_fmt = src_wic_fmt;
    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_SetPixelFormat( impl->wic_frame, &enc_wic_fmt );

    if (SUCCEEDED( hr ))
    {
        WICPixelFormatGUID cur_fmt;
        IWICBitmapSource_GetPixelFormat( transformed, &cur_fmt );
        if (IsEqualGUID( &cur_fmt, &enc_wic_fmt ))
        {
            final_src = transformed;
            IWICBitmapSource_AddRef( final_src );
        }
        else
        {
            IWICFormatConverter *fc = NULL;
            hr = IWICImagingFactory_CreateFormatConverter( impl->wic, &fc );
            if (SUCCEEDED( hr ))
            {
                hr = IWICFormatConverter_Initialize( fc, transformed, &enc_wic_fmt,
                                                     WICBitmapDitherTypeNone, NULL, 0.0,
                                                     WICBitmapPaletteTypeCustom );
                if (SUCCEEDED( hr ))
                    final_src = (IWICBitmapSource *)fc;
                else
                    IWICFormatConverter_Release( fc );
            }
        }
    }
    IWICBitmapSource_Release( transformed );

    if (SUCCEEDED( hr ) && final_src)
        hr = IWICBitmapFrameEncode_WriteSource( impl->wic_frame, final_src, NULL );
    if (final_src) IWICBitmapSource_Release( final_src );

    if (SUCCEEDED( hr ))
        hr = IWICBitmapFrameEncode_Commit( impl->wic_frame );

    if (SUCCEEDED( hr ))
    {
        IWICBitmapFrameEncode_Release( impl->wic_frame );
        impl->wic_frame = NULL;
        impl->has_pixels = FALSE;
        free( impl->pixels );
        impl->pixels = NULL;
        impl->pixels_size = 0;
    }
    return hr;
}

static HRESULT WINAPI be_QueryInterface( IBitmapEncoder *iface, REFIID iid, void **out )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapEncoder ))
    {
        *out = &impl->IBitmapEncoder_iface;
        IBitmapEncoder_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapEncoderWithSoftwareBitmap ))
    {
        *out = &impl->IBitmapEncoderWithSoftwareBitmap_iface;
        IBitmapEncoderWithSoftwareBitmap_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI be_AddRef( IBitmapEncoder *iface )
{
    return InterlockedIncrement( &impl_from_IBitmapEncoder( iface )->ref );
}

static ULONG WINAPI be_Release( IBitmapEncoder *iface )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->wic_frame) IWICBitmapFrameEncode_Release( impl->wic_frame );
        if (impl->wic_encoder) IWICBitmapEncoder_Release( impl->wic_encoder );
        if (impl->stream) IStream_Release( impl->stream );
        if (impl->wic) IWICImagingFactory_Release( impl->wic );
        if (impl->transform) IBitmapTransform_Release( impl->transform );
        if (impl->frame_props) IBitmapProperties_Release( impl->frame_props );
        if (impl->container_props) IBitmapProperties_Release( impl->container_props );
        free( impl->pixels );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI be_GetIids( IBitmapEncoder *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IBitmapEncoder, IID_IBitmapEncoderWithSoftwareBitmap };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}

static HRESULT WINAPI be_GetRuntimeClassName( IBitmapEncoder *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapEncoder,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapEncoder ), name );
}

static HRESULT WINAPI be_GetTrustLevel( IBitmapEncoder *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI be_get_EncoderInformation( IBitmapEncoder *iface, IBitmapCodecInformation **value )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    IWICBitmapEncoderInfo *enc_info = NULL;
    IWICBitmapCodecInfo *codec_info = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IWICBitmapEncoder_GetEncoderInfo( impl->wic_encoder, &enc_info );
    if (FAILED( hr )) return hr;
    hr = IWICBitmapEncoderInfo_QueryInterface( enc_info, &IID_IWICBitmapCodecInfo, (void **)&codec_info );
    IWICBitmapEncoderInfo_Release( enc_info );
    if (FAILED( hr )) return hr;
    hr = create_codec_info_from_wic( codec_info, value );
    IWICBitmapCodecInfo_Release( codec_info );
    return hr;
}

static HRESULT WINAPI be_get_BitmapProperties( IBitmapEncoder *iface, IBitmapProperties **value )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    if (!value) return E_POINTER;
    *value = impl->frame_props;
    if (*value) IBitmapProperties_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI be_get_BitmapContainerProperties( IBitmapEncoder *iface, IBitmapProperties **value )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    if (!value) return E_POINTER;
    *value = impl->container_props;
    if (*value) IBitmapProperties_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI be_get_IsThumbnailGenerated( IBitmapEncoder *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapEncoder( iface )->is_thumbnail_generated ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI be_put_IsThumbnailGenerated( IBitmapEncoder *iface, boolean value )
{
    impl_from_IBitmapEncoder( iface )->is_thumbnail_generated = value ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI be_get_GeneratedThumbnailWidth( IBitmapEncoder *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapEncoder( iface )->generated_thumb_w;
    return S_OK;
}

static HRESULT WINAPI be_put_GeneratedThumbnailWidth( IBitmapEncoder *iface, UINT32 value )
{
    impl_from_IBitmapEncoder( iface )->generated_thumb_w = value;
    return S_OK;
}

static HRESULT WINAPI be_get_GeneratedThumbnailHeight( IBitmapEncoder *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IBitmapEncoder( iface )->generated_thumb_h;
    return S_OK;
}

static HRESULT WINAPI be_put_GeneratedThumbnailHeight( IBitmapEncoder *iface, UINT32 value )
{
    impl_from_IBitmapEncoder( iface )->generated_thumb_h = value;
    return S_OK;
}

static HRESULT WINAPI be_get_BitmapTransform( IBitmapEncoder *iface, IBitmapTransform **value )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    if (!value) return E_POINTER;
    *value = impl->transform;
    if (*value) IBitmapTransform_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI be_SetPixelData( IBitmapEncoder *iface, BitmapPixelFormat pixel_format,
        BitmapAlphaMode alpha_mode, UINT32 width, UINT32 height, DOUBLE dpi_x, DOUBLE dpi_y,
        UINT32 pixels_size, BYTE *pixels )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    WICPixelFormatGUID wic_fmt;
    UINT32 bpp = 0;
    UINT64 needed;
    BYTE *copy;

    TRACE( "iface %p, fmt %d, alpha %d, %ux%u, size %u.\n",
           iface, pixel_format, alpha_mode, width, height, pixels_size );

    if (!pixels || !width || !height) return E_INVALIDARG;
    if (!winrt_format_to_wic( pixel_format, alpha_mode, &wic_fmt, &bpp )) return E_INVALIDARG;
    needed = (UINT64)width * (UINT64)height * bpp;
    if (needed > pixels_size || needed > INT32_MAX) return E_INVALIDARG;

    if (!(copy = malloc( (size_t)needed ))) return E_OUTOFMEMORY;
    memcpy( copy, pixels, (size_t)needed );

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->flushed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        free( copy );
        return WINCODEC_ERR_WRONGSTATE;
    }
    free( impl->pixels );
    impl->pixels = copy;
    impl->pixels_size = (UINT32)needed;
    impl->pixel_format = pixel_format;
    impl->alpha_mode = alpha_mode;
    impl->pixel_width = width;
    impl->pixel_height = height;
    impl->dpi_x = dpi_x;
    impl->dpi_y = dpi_y;
    impl->has_pixels = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI be_GoToNextFrameWithEncodingOptionsAsync( IBitmapEncoder *iface,
        prop_iterable_iface *encoding_options, IAsyncAction **async_info )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->flushed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return create_completed_async_action( WINCODEC_ERR_WRONGSTATE, async_info );
    }
    hr = encoder_commit_current_frame( impl );
    if (SUCCEEDED( hr ))
    {
        hr = IWICBitmapEncoder_CreateNewFrame( impl->wic_encoder, &impl->wic_frame, NULL );
        if (SUCCEEDED( hr ))
            hr = IWICBitmapFrameEncode_Initialize( impl->wic_frame, NULL );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    return create_completed_async_action( hr, async_info );
}

static HRESULT WINAPI be_GoToNextFrameAsync( IBitmapEncoder *iface, IAsyncAction **async_info )
{
    return be_GoToNextFrameWithEncodingOptionsAsync( iface, NULL, async_info );
}

static HRESULT WINAPI be_FlushAsync( IBitmapEncoder *iface, IAsyncAction **async_info )
{
    struct bitmap_encoder *impl = impl_from_IBitmapEncoder( iface );
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->flushed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return create_completed_async_action( WINCODEC_ERR_WRONGSTATE, async_info );
    }
    hr = encoder_commit_current_frame( impl );
    if (SUCCEEDED( hr ))
        hr = IWICBitmapEncoder_Commit( impl->wic_encoder );
    if (SUCCEEDED( hr ))
        IStream_Commit( impl->stream, STGC_DEFAULT );
    impl->flushed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );

    return create_completed_async_action( hr, async_info );
}

static const struct IBitmapEncoderVtbl be_vtbl =
{
    be_QueryInterface, be_AddRef, be_Release,
    be_GetIids, be_GetRuntimeClassName, be_GetTrustLevel,
    be_get_EncoderInformation,
    be_get_BitmapProperties,
    be_get_BitmapContainerProperties,
    be_get_IsThumbnailGenerated, be_put_IsThumbnailGenerated,
    be_get_GeneratedThumbnailWidth, be_put_GeneratedThumbnailWidth,
    be_get_GeneratedThumbnailHeight, be_put_GeneratedThumbnailHeight,
    be_get_BitmapTransform,
    be_SetPixelData,
    be_GoToNextFrameAsync,
    be_GoToNextFrameWithEncodingOptionsAsync,
    be_FlushAsync,
};

DEFINE_IINSPECTABLE_( be_sb, IBitmapEncoderWithSoftwareBitmap, struct bitmap_encoder,
                      be_from_sb, IBitmapEncoderWithSoftwareBitmap_iface, &impl->IBitmapEncoder_iface )

static HRESULT WINAPI be_sb_SetSoftwareBitmap( IBitmapEncoderWithSoftwareBitmap *iface,
        ISoftwareBitmap *bitmap )
{
    struct bitmap_encoder *impl = be_from_sb( iface );
    BitmapPixelFormat fmt;
    BitmapAlphaMode alpha;
    INT32 w = 0, h = 0;
    DOUBLE dx = 96.0, dy = 96.0;
    IBitmapBuffer *buf = NULL;
    IMemoryBuffer *membuf = NULL;
    IMemoryBufferReference *memref = NULL;
    IMemoryBufferByteAccess *access = NULL;
    BYTE *ptr = NULL;
    UINT32 cap = 0;
    HRESULT hr;

    if (!bitmap) return E_INVALIDARG;

    hr = ISoftwareBitmap_get_BitmapPixelFormat( bitmap, &fmt );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_BitmapAlphaMode( bitmap, &alpha );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_PixelWidth( bitmap, &w );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_PixelHeight( bitmap, &h );
    if (FAILED( hr )) return hr;
    ISoftwareBitmap_get_DpiX( bitmap, &dx );
    ISoftwareBitmap_get_DpiY( bitmap, &dy );

    hr = ISoftwareBitmap_LockBuffer( bitmap, BitmapBufferAccessMode_Read, &buf );
    if (FAILED( hr )) return hr;
    hr = IBitmapBuffer_QueryInterface( buf, &IID_IMemoryBuffer, (void **)&membuf );
    if (SUCCEEDED( hr ))
        hr = IMemoryBuffer_CreateReference( membuf, &memref );
    if (SUCCEEDED( hr ))
        hr = IMemoryBufferReference_QueryInterface( memref, &IID_IMemoryBufferByteAccess, (void **)&access );
    if (SUCCEEDED( hr ))
        hr = IMemoryBufferByteAccess_GetBuffer( access, &ptr, &cap );
    if (SUCCEEDED( hr ))
        hr = be_SetPixelData( &impl->IBitmapEncoder_iface, fmt, alpha, (UINT32)w, (UINT32)h,
                              dx, dy, cap, ptr );

    if (access) IMemoryBufferByteAccess_Release( access );
    if (memref)
    {
        IClosable *c;
        if (SUCCEEDED( IMemoryBufferReference_QueryInterface( memref, &IID_IClosable, (void **)&c ) ))
        {
            IClosable_Close( c ); IClosable_Release( c );
        }
        IMemoryBufferReference_Release( memref );
    }
    if (membuf) IMemoryBuffer_Release( membuf );
    if (buf)
    {
        IClosable *c;
        if (SUCCEEDED( IBitmapBuffer_QueryInterface( buf, &IID_IClosable, (void **)&c ) ))
        {
            IClosable_Close( c ); IClosable_Release( c );
        }
        IBitmapBuffer_Release( buf );
    }
    return hr;
}

static const struct IBitmapEncoderWithSoftwareBitmapVtbl be_sb_vtbl =
{
    be_sb_QueryInterface, be_sb_AddRef, be_sb_Release,
    be_sb_GetIids, be_sb_GetRuntimeClassName, be_sb_GetTrustLevel,
    be_sb_SetSoftwareBitmap,
};

static HRESULT WINAPI be_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_encoder *impl = CONTAINING_RECORD( iface, struct bitmap_encoder, IAgileObject_iface );
    return be_QueryInterface( &impl->IBitmapEncoder_iface, iid, out );
}
static ULONG WINAPI be_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_encoder *impl = CONTAINING_RECORD( iface, struct bitmap_encoder, IAgileObject_iface );
    return be_AddRef( &impl->IBitmapEncoder_iface );
}
static ULONG WINAPI be_agile_Release( IAgileObject *iface )
{
    struct bitmap_encoder *impl = CONTAINING_RECORD( iface, struct bitmap_encoder, IAgileObject_iface );
    return be_Release( &impl->IBitmapEncoder_iface );
}
static const struct IAgileObjectVtbl be_agile_vtbl =
{
    be_agile_QI, be_agile_AddRef, be_agile_Release,
};

static BOOL encoder_id_to_container_format( const GUID *encoder_id, GUID *container_fmt )
{
    if (IsEqualGUID( encoder_id, &CLSID_WICBmpEncoder )) { *container_fmt = GUID_ContainerFormatBmp; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICJpegEncoder )) { *container_fmt = GUID_ContainerFormatJpeg; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICPngEncoder )) { *container_fmt = GUID_ContainerFormatPng; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICTiffEncoder )) { *container_fmt = GUID_ContainerFormatTiff; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICGifEncoder )) { *container_fmt = GUID_ContainerFormatGif; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICWmpEncoder )) { *container_fmt = GUID_ContainerFormatWmp; return TRUE; }
    if (IsEqualGUID( encoder_id, &CLSID_WICHeifEncoder )) { *container_fmt = GUID_ContainerFormatHeif; return TRUE; }
    return FALSE;
}

static HRESULT create_bitmap_encoder_internal( const GUID *encoder_id, IRandomAccessStream *ras,
        IBitmapEncoder **out )
{
    IWICImagingFactory *wic = NULL;
    IWICBitmapEncoder *wic_enc = NULL;
    IWICBitmapFrameEncode *wic_frame = NULL;
    IStream *stream = NULL;
    struct bitmap_encoder *impl = NULL;
    GUID container_fmt;
    HRESULT hr;

    if (!encoder_id || !ras || !out) return E_INVALIDARG;
    *out = NULL;

    hr = WICCreateImagingFactory_Proxy( WINCODEC_SDK_VERSION, &wic );
    if (FAILED( hr )) return hr;

    hr = create_ras_istream( ras, &stream );
    if (FAILED( hr )) { IWICImagingFactory_Release( wic ); return hr; }

    if (encoder_id_to_container_format( encoder_id, &container_fmt ))
        hr = IWICImagingFactory_CreateEncoder( wic, &container_fmt, NULL, &wic_enc );
    else
        hr = CoCreateInstance( encoder_id, NULL, CLSCTX_INPROC_SERVER, &IID_IWICBitmapEncoder, (void **)&wic_enc );
    if (FAILED( hr )) goto fail;

    hr = IWICBitmapEncoder_Initialize( wic_enc, stream, WICBitmapEncoderNoCache );
    if (FAILED( hr )) goto fail;

    hr = IWICBitmapEncoder_CreateNewFrame( wic_enc, &wic_frame, NULL );
    if (FAILED( hr )) goto fail;

    hr = IWICBitmapFrameEncode_Initialize( wic_frame, NULL );
    if (FAILED( hr )) goto fail;

    if (!(impl = calloc( 1, sizeof(*impl) ))) { hr = E_OUTOFMEMORY; goto fail; }
    impl->IBitmapEncoder_iface.lpVtbl = &be_vtbl;
    impl->IBitmapEncoderWithSoftwareBitmap_iface.lpVtbl = &be_sb_vtbl;
    impl->IAgileObject_iface.lpVtbl = &be_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->wic = wic;
    impl->wic_encoder = wic_enc;
    impl->wic_frame = wic_frame;
    impl->stream = stream;
    create_bitmap_transform( &impl->transform );
    create_bitmap_properties( &impl->frame_props );
    create_bitmap_properties( &impl->container_props );

    *out = &impl->IBitmapEncoder_iface;
    return S_OK;

fail:
    if (wic_frame) IWICBitmapFrameEncode_Release( wic_frame );
    if (wic_enc) IWICBitmapEncoder_Release( wic_enc );
    if (stream) IStream_Release( stream );
    if (wic) IWICImagingFactory_Release( wic );
    return hr;
}

/* ============================================================================
 * Activation Factories
 * ============================================================================ */

/* ---- BitmapDecoder Factory ---- */
struct bitmap_decoder_statics
{
    IActivationFactory IActivationFactory_iface;
    IBitmapDecoderStatics IBitmapDecoderStatics_iface;
    IBitmapDecoderStatics2 IBitmapDecoderStatics2_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static HRESULT WINAPI bd_factory_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bitmap_decoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IActivationFactory_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapDecoderStatics ))
    {
        *out = &impl->IBitmapDecoderStatics_iface;
        IBitmapDecoderStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapDecoderStatics2 ))
    {
        *out = &impl->IBitmapDecoderStatics2_iface;
        IBitmapDecoderStatics2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI bd_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IActivationFactory_iface )->ref );
}
static ULONG WINAPI bd_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IActivationFactory_iface )->ref );
}
static HRESULT WINAPI bd_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IActivationFactory, IID_IBitmapDecoderStatics, IID_IBitmapDecoderStatics2 };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}
static HRESULT WINAPI bd_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}
static HRESULT WINAPI bd_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI bd_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (!inst) return E_POINTER;
    *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl bd_factory_vtbl =
{
    bd_factory_QI, bd_factory_AddRef, bd_factory_Release,
    bd_factory_GetIids, bd_factory_GetRuntimeClassName, bd_factory_GetTrustLevel,
    bd_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_( bd_statics, IBitmapDecoderStatics, struct bitmap_decoder_statics,
                      bd_from_statics, IBitmapDecoderStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI bd_statics_get_BmpDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICBmpDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_JpegDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICJpegDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_PngDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICPngDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_TiffDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICTiffDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_GifDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICGifDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_JpegXRDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICWmpDecoder; return S_OK; }
static HRESULT WINAPI bd_statics_get_IcoDecoderId( IBitmapDecoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICIcoDecoder; return S_OK; }

static HRESULT WINAPI bd_statics_GetDecoderInformationEnumerator( IBitmapDecoderStatics *iface,
        codec_vv_iface **enumerator )
{
    return enumerate_wic_codecs( WICDecoder, enumerator );
}

static HRESULT WINAPI bd_statics_CreateAsync( IBitmapDecoderStatics *iface,
        IRandomAccessStream *stream,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapDecoder **async_info )
{
    IBitmapDecoder *dec = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!stream) return E_INVALIDARG;

    hr = create_bitmap_decoder_internal( NULL, stream, &dec );
    hr = create_decoder_op_async( hr, dec, async_info );
    if (dec) IBitmapDecoder_Release( dec );
    return hr;
}

static HRESULT WINAPI bd_statics_CreateWithIdAsync( IBitmapDecoderStatics *iface,
        GUID decoder_id, IRandomAccessStream *stream,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapDecoder **async_info )
{
    IBitmapDecoder *dec = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!stream) return E_INVALIDARG;

    hr = create_bitmap_decoder_internal( &decoder_id, stream, &dec );
    hr = create_decoder_op_async( hr, dec, async_info );
    if (dec) IBitmapDecoder_Release( dec );
    return hr;
}

static const struct IBitmapDecoderStaticsVtbl bd_statics_vtbl =
{
    bd_statics_QueryInterface, bd_statics_AddRef, bd_statics_Release,
    bd_statics_GetIids, bd_statics_GetRuntimeClassName, bd_statics_GetTrustLevel,
    bd_statics_get_BmpDecoderId, bd_statics_get_JpegDecoderId, bd_statics_get_PngDecoderId,
    bd_statics_get_TiffDecoderId, bd_statics_get_GifDecoderId, bd_statics_get_JpegXRDecoderId,
    bd_statics_get_IcoDecoderId,
    bd_statics_GetDecoderInformationEnumerator,
    bd_statics_CreateAsync, bd_statics_CreateWithIdAsync,
};

DEFINE_IINSPECTABLE_( bd_statics2, IBitmapDecoderStatics2, struct bitmap_decoder_statics,
                      bd_from_statics2, IBitmapDecoderStatics2_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI bd_statics2_get_HeifDecoderId( IBitmapDecoderStatics2 *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICHeifDecoder; return S_OK; }
static HRESULT WINAPI bd_statics2_get_WebpDecoderId( IBitmapDecoderStatics2 *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICWebpDecoder; return S_OK; }

static const struct IBitmapDecoderStatics2Vtbl bd_statics2_vtbl =
{
    bd_statics2_QueryInterface, bd_statics2_AddRef, bd_statics2_Release,
    bd_statics2_GetIids, bd_statics2_GetRuntimeClassName, bd_statics2_GetTrustLevel,
    bd_statics2_get_HeifDecoderId, bd_statics2_get_WebpDecoderId,
};

static HRESULT WINAPI bd_factory_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_decoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IAgileObject_iface );
    return bd_factory_QI( &impl->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI bd_factory_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_decoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IAgileObject_iface );
    return bd_factory_AddRef( &impl->IActivationFactory_iface );
}
static ULONG WINAPI bd_factory_agile_Release( IAgileObject *iface )
{
    struct bitmap_decoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_decoder_statics, IAgileObject_iface );
    return bd_factory_Release( &impl->IActivationFactory_iface );
}
static const struct IAgileObjectVtbl bd_factory_agile_vtbl =
{
    bd_factory_agile_QI, bd_factory_agile_AddRef, bd_factory_agile_Release,
};

static struct bitmap_decoder_statics bitmap_decoder_statics_obj =
{
    { &bd_factory_vtbl }, { &bd_statics_vtbl }, { &bd_statics2_vtbl }, { &bd_factory_agile_vtbl }, 1,
};

/* ---- BitmapEncoder Factory ---- */
struct bitmap_encoder_statics
{
    IActivationFactory IActivationFactory_iface;
    IBitmapEncoderStatics IBitmapEncoderStatics_iface;
    IBitmapEncoderStatics2 IBitmapEncoderStatics2_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static HRESULT WINAPI be_factory_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bitmap_encoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IActivationFactory_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapEncoderStatics ))
    {
        *out = &impl->IBitmapEncoderStatics_iface;
        IBitmapEncoderStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapEncoderStatics2 ))
    {
        *out = &impl->IBitmapEncoderStatics2_iface;
        IBitmapEncoderStatics2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI be_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IActivationFactory_iface )->ref );
}
static ULONG WINAPI be_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IActivationFactory_iface )->ref );
}
static HRESULT WINAPI be_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IActivationFactory, IID_IBitmapEncoderStatics, IID_IBitmapEncoderStatics2 };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}
static HRESULT WINAPI be_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}
static HRESULT WINAPI be_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI be_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (!inst) return E_POINTER;
    *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl be_factory_vtbl =
{
    be_factory_QI, be_factory_AddRef, be_factory_Release,
    be_factory_GetIids, be_factory_GetRuntimeClassName, be_factory_GetTrustLevel,
    be_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_( be_statics, IBitmapEncoderStatics, struct bitmap_encoder_statics,
                      be_from_statics, IBitmapEncoderStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI be_statics_get_BmpEncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICBmpEncoder; return S_OK; }
static HRESULT WINAPI be_statics_get_JpegEncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICJpegEncoder; return S_OK; }
static HRESULT WINAPI be_statics_get_PngEncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICPngEncoder; return S_OK; }
static HRESULT WINAPI be_statics_get_TiffEncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICTiffEncoder; return S_OK; }
static HRESULT WINAPI be_statics_get_GifEncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICGifEncoder; return S_OK; }
static HRESULT WINAPI be_statics_get_JpegXREncoderId( IBitmapEncoderStatics *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICWmpEncoder; return S_OK; }

static HRESULT WINAPI be_statics_GetEncoderInformationEnumerator( IBitmapEncoderStatics *iface,
        codec_vv_iface **enumerator )
{
    return enumerate_wic_codecs( WICEncoder, enumerator );
}

static HRESULT WINAPI be_statics_CreateAsync( IBitmapEncoderStatics *iface,
        GUID encoder_id, IRandomAccessStream *stream,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder **async_info )
{
    IBitmapEncoder *enc = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!stream) return E_INVALIDARG;

    hr = create_bitmap_encoder_internal( &encoder_id, stream, &enc );
    hr = create_encoder_op_async( hr, enc, async_info );
    if (enc) IBitmapEncoder_Release( enc );
    return hr;
}

static HRESULT WINAPI be_statics_CreateWithEncodingOptionsAsync( IBitmapEncoderStatics *iface,
        GUID encoder_id, IRandomAccessStream *stream, prop_iterable_iface *encoding_options,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder **async_info )
{
    return be_statics_CreateAsync( iface, encoder_id, stream, async_info );
}

static HRESULT WINAPI be_statics_CreateForTranscodingAsync( IBitmapEncoderStatics *iface,
        IRandomAccessStream *stream, IBitmapDecoder *decoder,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder **async_info )
{
    IBitmapCodecInformation *info = NULL;
    GUID dec_id, enc_id = CLSID_WICPngEncoder;
    IBitmapEncoder *enc = NULL;
    IBitmapFrame *frame = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!stream || !decoder) return E_INVALIDARG;

    if (SUCCEEDED( IBitmapDecoder_get_DecoderInformation( decoder, &info ) ) && info)
    {
        if (SUCCEEDED( IBitmapCodecInformation_get_CodecId( info, &dec_id ) ))
        {
            if (IsEqualGUID( &dec_id, &CLSID_WICBmpDecoder )) enc_id = CLSID_WICBmpEncoder;
            else if (IsEqualGUID( &dec_id, &CLSID_WICJpegDecoder )) enc_id = CLSID_WICJpegEncoder;
            else if (IsEqualGUID( &dec_id, &CLSID_WICPngDecoder )) enc_id = CLSID_WICPngEncoder;
            else if (IsEqualGUID( &dec_id, &CLSID_WICTiffDecoder )) enc_id = CLSID_WICTiffEncoder;
            else if (IsEqualGUID( &dec_id, &CLSID_WICGifDecoder )) enc_id = CLSID_WICGifEncoder;
            else if (IsEqualGUID( &dec_id, &CLSID_WICWmpDecoder )) enc_id = CLSID_WICWmpEncoder;
        }
        IBitmapCodecInformation_Release( info );
    }

    hr = create_bitmap_encoder_internal( &enc_id, stream, &enc );
    if (SUCCEEDED( hr ) && SUCCEEDED( IBitmapDecoder_QueryInterface( decoder, &IID_IBitmapFrame, (void **)&frame ) ))
    {
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider *pdp_op = NULL;
        IPixelDataProvider *pdp = NULL;
        BitmapPixelFormat fmt = BitmapPixelFormat_Bgra8;
        BitmapAlphaMode alpha = BitmapAlphaMode_Premultiplied;
        UINT32 w = 0, h = 0, psize = 0;
        DOUBLE dx = 96.0, dy = 96.0;
        BYTE *pdata = NULL;

        IBitmapFrame_get_BitmapPixelFormat( frame, &fmt );
        IBitmapFrame_get_BitmapAlphaMode( frame, &alpha );
        IBitmapFrame_get_PixelWidth( frame, &w );
        IBitmapFrame_get_PixelHeight( frame, &h );
        IBitmapFrame_get_DpiX( frame, &dx );
        IBitmapFrame_get_DpiY( frame, &dy );

        if (SUCCEEDED( IBitmapFrame_GetPixelDataAsync( frame, &pdp_op ) ) && pdp_op)
        {
            if (SUCCEEDED( pdp_op->lpVtbl->GetResults( pdp_op, &pdp ) ) && pdp)
            {
                if (SUCCEEDED( IPixelDataProvider_DetachPixelData( pdp, &psize, &pdata ) ) && pdata)
                {
                    IBitmapEncoder_SetPixelData( enc, fmt, alpha, w, h, dx, dy, psize, pdata );
                    CoTaskMemFree( pdata );
                }
                IPixelDataProvider_Release( pdp );
            }
            pdp_op->lpVtbl->Release( pdp_op );
        }
        IBitmapFrame_Release( frame );
    }

    hr = create_encoder_op_async( hr, enc, async_info );
    if (enc) IBitmapEncoder_Release( enc );
    return hr;
}

static HRESULT WINAPI be_statics_CreateForInPlacePropertyEncodingAsync( IBitmapEncoderStatics *iface,
        IBitmapDecoder *decoder,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder **async_info )
{
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!decoder) return E_INVALIDARG;
    return create_encoder_op_async( WINCODEC_ERR_UNSUPPORTEDOPERATION, NULL, async_info );
}

static const struct IBitmapEncoderStaticsVtbl be_statics_vtbl =
{
    be_statics_QueryInterface, be_statics_AddRef, be_statics_Release,
    be_statics_GetIids, be_statics_GetRuntimeClassName, be_statics_GetTrustLevel,
    be_statics_get_BmpEncoderId, be_statics_get_JpegEncoderId, be_statics_get_PngEncoderId,
    be_statics_get_TiffEncoderId, be_statics_get_GifEncoderId, be_statics_get_JpegXREncoderId,
    be_statics_GetEncoderInformationEnumerator,
    be_statics_CreateAsync, be_statics_CreateWithEncodingOptionsAsync,
    be_statics_CreateForTranscodingAsync, be_statics_CreateForInPlacePropertyEncodingAsync,
};

DEFINE_IINSPECTABLE_( be_statics2, IBitmapEncoderStatics2, struct bitmap_encoder_statics,
                      be_from_statics2, IBitmapEncoderStatics2_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI be_statics2_get_HeifEncoderId( IBitmapEncoderStatics2 *iface, GUID *v )
{ if (!v) return E_POINTER; *v = CLSID_WICHeifEncoder; return S_OK; }

static const struct IBitmapEncoderStatics2Vtbl be_statics2_vtbl =
{
    be_statics2_QueryInterface, be_statics2_AddRef, be_statics2_Release,
    be_statics2_GetIids, be_statics2_GetRuntimeClassName, be_statics2_GetTrustLevel,
    be_statics2_get_HeifEncoderId,
};

static HRESULT WINAPI be_factory_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_encoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IAgileObject_iface );
    return be_factory_QI( &impl->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI be_factory_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_encoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IAgileObject_iface );
    return be_factory_AddRef( &impl->IActivationFactory_iface );
}
static ULONG WINAPI be_factory_agile_Release( IAgileObject *iface )
{
    struct bitmap_encoder_statics *impl = CONTAINING_RECORD( iface, struct bitmap_encoder_statics, IAgileObject_iface );
    return be_factory_Release( &impl->IActivationFactory_iface );
}
static const struct IAgileObjectVtbl be_factory_agile_vtbl =
{
    be_factory_agile_QI, be_factory_agile_AddRef, be_factory_agile_Release,
};

static struct bitmap_encoder_statics bitmap_encoder_statics_obj =
{
    { &be_factory_vtbl }, { &be_statics_vtbl }, { &be_statics2_vtbl }, { &be_factory_agile_vtbl }, 1,
};

/* ---- BitmapTransform Factory ---- */
struct simple_factory
{
    IActivationFactory IActivationFactory_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    HRESULT (*activate)( IInspectable **out );
};

static HRESULT WINAPI simple_factory_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct simple_factory *impl = CONTAINING_RECORD( iface, struct simple_factory, IActivationFactory_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI simple_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct simple_factory, IActivationFactory_iface )->ref );
}
static ULONG WINAPI simple_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct simple_factory, IActivationFactory_iface )->ref );
}
static HRESULT WINAPI simple_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IActivationFactory };
    if (!count || !iids) return E_INVALIDARG;
    *count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}
static HRESULT WINAPI simple_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}
static HRESULT WINAPI simple_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI simple_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    struct simple_factory *impl = CONTAINING_RECORD( iface, struct simple_factory, IActivationFactory_iface );
    if (!inst) return E_POINTER;
    *inst = NULL;
    return impl->activate( inst );
}
static const struct IActivationFactoryVtbl simple_factory_vtbl =
{
    simple_factory_QI, simple_factory_AddRef, simple_factory_Release,
    simple_factory_GetIids, simple_factory_GetRuntimeClassName, simple_factory_GetTrustLevel,
    simple_factory_ActivateInstance,
};
static HRESULT WINAPI simple_factory_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct simple_factory *impl = CONTAINING_RECORD( iface, struct simple_factory, IAgileObject_iface );
    return simple_factory_QI( &impl->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI simple_factory_agile_AddRef( IAgileObject *iface )
{
    struct simple_factory *impl = CONTAINING_RECORD( iface, struct simple_factory, IAgileObject_iface );
    return simple_factory_AddRef( &impl->IActivationFactory_iface );
}
static ULONG WINAPI simple_factory_agile_Release( IAgileObject *iface )
{
    struct simple_factory *impl = CONTAINING_RECORD( iface, struct simple_factory, IAgileObject_iface );
    return simple_factory_Release( &impl->IActivationFactory_iface );
}
static const struct IAgileObjectVtbl simple_factory_agile_vtbl =
{
    simple_factory_agile_QI, simple_factory_agile_AddRef, simple_factory_agile_Release,
};

static HRESULT activate_bitmap_transform( IInspectable **out )
{
    IBitmapTransform *bt = NULL;
    HRESULT hr = create_bitmap_transform( &bt );
    if (SUCCEEDED( hr )) *out = (IInspectable *)bt;
    return hr;
}

static HRESULT activate_bitmap_property_set( IInspectable **out )
{
    prop_map_iface *ps = NULL;
    HRESULT hr = create_bitmap_property_set( &ps );
    if (SUCCEEDED( hr )) *out = (IInspectable *)ps;
    return hr;
}

static struct simple_factory bitmap_transform_factory_obj =
{
    { &simple_factory_vtbl }, { &simple_factory_agile_vtbl }, 1, activate_bitmap_transform,
};

static struct simple_factory bitmap_property_set_factory_obj =
{
    { &simple_factory_vtbl }, { &simple_factory_agile_vtbl }, 1, activate_bitmap_property_set,
};

/* ---- BitmapTypedValue Factory ---- */
struct btv_factory
{
    IActivationFactory IActivationFactory_iface;
    IBitmapTypedValueFactory IBitmapTypedValueFactory_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static HRESULT WINAPI btv_factory_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct btv_factory *impl = CONTAINING_RECORD( iface, struct btv_factory, IActivationFactory_iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid || IsEqualGUID( iid, &IID_IReferenceTracker )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBitmapTypedValueFactory ))
    {
        *out = &impl->IBitmapTypedValueFactory_iface;
        IBitmapTypedValueFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI btv_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct btv_factory, IActivationFactory_iface )->ref );
}
static ULONG WINAPI btv_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct btv_factory, IActivationFactory_iface )->ref );
}
static HRESULT WINAPI btv_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID s[] = { IID_IActivationFactory, IID_IBitmapTypedValueFactory };
    if (!count || !iids) return E_INVALIDARG;
    *count = ARRAY_SIZE(s);
    if (!(*iids = CoTaskMemAlloc( sizeof(s) ))) return E_OUTOFMEMORY;
    memcpy( *iids, s, sizeof(s) );
    return S_OK;
}
static HRESULT WINAPI btv_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}
static HRESULT WINAPI btv_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI btv_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (!inst) return E_POINTER;
    *inst = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl btv_factory_vtbl =
{
    btv_factory_QI, btv_factory_AddRef, btv_factory_Release,
    btv_factory_GetIids, btv_factory_GetRuntimeClassName, btv_factory_GetTrustLevel,
    btv_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_( btv_cf, IBitmapTypedValueFactory, struct btv_factory,
                      btv_from_cf, IBitmapTypedValueFactory_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI btv_cf_Create( IBitmapTypedValueFactory *iface, IInspectable *value,
        PropertyType type, IBitmapTypedValue **out )
{
    return create_bitmap_typed_value( value, type, out );
}

static const struct IBitmapTypedValueFactoryVtbl btv_cf_vtbl =
{
    btv_cf_QueryInterface, btv_cf_AddRef, btv_cf_Release,
    btv_cf_GetIids, btv_cf_GetRuntimeClassName, btv_cf_GetTrustLevel,
    btv_cf_Create,
};

static HRESULT WINAPI btv_factory_agile_QI( IAgileObject *iface, REFIID iid, void **out )
{
    struct btv_factory *impl = CONTAINING_RECORD( iface, struct btv_factory, IAgileObject_iface );
    return btv_factory_QI( &impl->IActivationFactory_iface, iid, out );
}
static ULONG WINAPI btv_factory_agile_AddRef( IAgileObject *iface )
{
    struct btv_factory *impl = CONTAINING_RECORD( iface, struct btv_factory, IAgileObject_iface );
    return btv_factory_AddRef( &impl->IActivationFactory_iface );
}
static ULONG WINAPI btv_factory_agile_Release( IAgileObject *iface )
{
    struct btv_factory *impl = CONTAINING_RECORD( iface, struct btv_factory, IAgileObject_iface );
    return btv_factory_Release( &impl->IActivationFactory_iface );
}
static const struct IAgileObjectVtbl btv_factory_agile_vtbl =
{
    btv_factory_agile_QI, btv_factory_agile_AddRef, btv_factory_agile_Release,
};

static struct btv_factory btv_factory_obj =
{
    { &btv_factory_vtbl }, { &btv_cf_vtbl }, { &btv_factory_agile_vtbl }, 1,
};

IActivationFactory *bitmap_decoder_factory = &bitmap_decoder_statics_obj.IActivationFactory_iface;
IActivationFactory *bitmap_encoder_factory = &bitmap_encoder_statics_obj.IActivationFactory_iface;
IActivationFactory *bitmap_transform_factory = &bitmap_transform_factory_obj.IActivationFactory_iface;
IActivationFactory *bitmap_property_set_factory = &bitmap_property_set_factory_obj.IActivationFactory_iface;
IActivationFactory *bitmap_typed_value_factory = &btv_factory_obj.IActivationFactory_iface;
