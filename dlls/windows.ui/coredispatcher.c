/* WinRT Windows.UI.Core.CoreDispatcher Implementation
 *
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

#define CD_ASYNC_STATUS_CLOSED ((AsyncStatus)4)

static LONG next_cd_async_id = 0;

static HRESULT cd_copy_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    IID *buf;

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 0;
    *iids = NULL;
    if (!(buf = CoTaskMemAlloc( count * sizeof(*buf) ))) return E_OUTOFMEMORY;
    memcpy( buf, src, count * sizeof(*buf) );
    *iid_count = count;
    *iids = buf;
    return S_OK;
}

static HRESULT cd_create_class_name( const WCHAR *name, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( name, wcslen( name ), out );
}

/* =========================================================================
 * Manual-completion IAsyncAction / IAsyncOperation<boolean>
 * ========================================================================= */

struct cd_async_op
{
    IAsyncAction IAsyncAction_iface;
    IAsyncOperation_boolean IAsyncOperation_boolean_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    BOOL is_bool_op;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    HRESULT error_code;
    boolean bool_result;
    UINT32 id;
    IUnknown *handler;
    BOOL handler_set;
    BOOL handler_invoked;
};

static inline struct cd_async_op *impl_from_cd_action( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct cd_async_op, IAsyncAction_iface );
}

static inline struct cd_async_op *impl_from_cd_bool( IAsyncOperation_boolean *iface )
{
    return CONTAINING_RECORD( iface, struct cd_async_op, IAsyncOperation_boolean_iface );
}

static HRESULT WINAPI cd_async_QueryInterface_common( struct cd_async_op *impl, REFIID iid, void **out )
{
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = impl->is_bool_op ? (void *)&impl->IAsyncOperation_boolean_iface : (void *)&impl->IAsyncAction_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }

    if (!impl->is_bool_op && IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }

    if (impl->is_bool_op && IsEqualGUID( iid, &IID_IAsyncOperation_boolean ))
    {
        *out = &impl->IAsyncOperation_boolean_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG cd_async_release_common( struct cd_async_op *impl )
{
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IUnknown_Release( impl->handler );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT cd_async_put_completed_common( struct cd_async_op *impl, IUnknown *handler )
{
    AsyncStatus status = Started;
    BOOL invoke_now = FALSE;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->handler_set)
        hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->handler_set = TRUE;
        if (handler)
        {
            if (impl->status != Started)
            {
                status = impl->status;
                impl->handler_invoked = TRUE;
                IUnknown_AddRef( handler );
                InterlockedIncrement( &impl->ref );
                invoke_now = TRUE;
            }
            else
            {
                impl->handler = handler;
                IUnknown_AddRef( handler );
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        if (impl->is_bool_op)
            IAsyncOperationCompletedHandler_boolean_Invoke(
                (IAsyncOperationCompletedHandler_boolean *)handler, &impl->IAsyncOperation_boolean_iface, status );
        else
            IAsyncActionCompletedHandler_Invoke(
                (IAsyncActionCompletedHandler *)handler, &impl->IAsyncAction_iface, status );
        IUnknown_Release( handler );
        cd_async_release_common( impl );
    }

    return hr;
}

static HRESULT cd_async_get_completed_common( struct cd_async_op *impl, void **out )
{
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->handler)
    {
        *out = impl->handler;
        IUnknown_AddRef( impl->handler );
    }
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static void cd_async_complete( struct cd_async_op *impl, HRESULT hr, boolean bool_result )
{
    IUnknown *handler = NULL;
    AsyncStatus status = Completed;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
    {
        impl->error_code = hr;
        impl->bool_result = bool_result;
        impl->status = FAILED(hr) ? Error : Completed;
    }
    status = impl->status;
    if (impl->handler && !impl->handler_invoked)
    {
        handler = impl->handler;
        impl->handler = NULL;
        impl->handler_invoked = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        if (impl->is_bool_op)
            IAsyncOperationCompletedHandler_boolean_Invoke(
                (IAsyncOperationCompletedHandler_boolean *)handler, &impl->IAsyncOperation_boolean_iface, status );
        else
            IAsyncActionCompletedHandler_Invoke(
                (IAsyncActionCompletedHandler *)handler, &impl->IAsyncAction_iface, status );
        IUnknown_Release( handler );
    }
}

/* IAsyncAction vtable */
static HRESULT WINAPI cd_action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    return cd_async_QueryInterface_common( impl_from_cd_action( iface ), iid, out );
}

static ULONG WINAPI cd_action_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &impl_from_cd_action( iface )->ref );
}

static ULONG WINAPI cd_action_Release( IAsyncAction *iface )
{
    return cd_async_release_common( impl_from_cd_action( iface ) );
}

static HRESULT WINAPI cd_action_GetIids( IAsyncAction *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return cd_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cd_action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *class_name )
{
    return cd_create_class_name( L"Windows.Foundation.IAsyncAction", class_name );
}

static HRESULT WINAPI cd_action_GetTrustLevel( IAsyncAction *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cd_action_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    return cd_async_put_completed_common( impl_from_cd_action( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI cd_action_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    return cd_async_get_completed_common( impl_from_cd_action( iface ), (void **)handler );
}

static HRESULT WINAPI cd_action_GetResults( IAsyncAction *iface )
{
    struct cd_async_op *impl = impl_from_cd_action( iface );
    HRESULT hr;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Completed) hr = S_OK;
    else if (impl->status == Error) hr = impl->error_code;
    else hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const struct IAsyncActionVtbl cd_action_vtbl =
{
    cd_action_QueryInterface,
    cd_action_AddRef,
    cd_action_Release,
    cd_action_GetIids,
    cd_action_GetRuntimeClassName,
    cd_action_GetTrustLevel,
    cd_action_put_Completed,
    cd_action_get_Completed,
    cd_action_GetResults,
};

/* IAsyncOperation<boolean> vtable */
static HRESULT WINAPI cd_bool_QueryInterface( IAsyncOperation_boolean *iface, REFIID iid, void **out )
{
    return cd_async_QueryInterface_common( impl_from_cd_bool( iface ), iid, out );
}

static ULONG WINAPI cd_bool_AddRef( IAsyncOperation_boolean *iface )
{
    return InterlockedIncrement( &impl_from_cd_bool( iface )->ref );
}

static ULONG WINAPI cd_bool_Release( IAsyncOperation_boolean *iface )
{
    return cd_async_release_common( impl_from_cd_bool( iface ) );
}

static HRESULT WINAPI cd_bool_GetIids( IAsyncOperation_boolean *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return cd_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cd_bool_GetRuntimeClassName( IAsyncOperation_boolean *iface, HSTRING *class_name )
{
    return cd_create_class_name( L"Windows.Foundation.IAsyncOperation`1<Boolean>", class_name );
}

static HRESULT WINAPI cd_bool_GetTrustLevel( IAsyncOperation_boolean *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cd_bool_put_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean *handler )
{
    return cd_async_put_completed_common( impl_from_cd_bool( iface ), (IUnknown *)handler );
}

static HRESULT WINAPI cd_bool_get_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean **handler )
{
    return cd_async_get_completed_common( impl_from_cd_bool( iface ), (void **)handler );
}

static HRESULT WINAPI cd_bool_GetResults( IAsyncOperation_boolean *iface, boolean *results )
{
    struct cd_async_op *impl = impl_from_cd_bool( iface );
    HRESULT hr;

    if (!results) return E_POINTER;
    *results = FALSE;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Completed)
    {
        *results = impl->bool_result;
        hr = S_OK;
    }
    else if (impl->status == Error)
    {
        hr = impl->error_code;
    }
    else
    {
        hr = E_ILLEGAL_METHOD_CALL;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const struct IAsyncOperation_booleanVtbl cd_bool_vtbl =
{
    cd_bool_QueryInterface,
    cd_bool_AddRef,
    cd_bool_Release,
    cd_bool_GetIids,
    cd_bool_GetRuntimeClassName,
    cd_bool_GetTrustLevel,
    cd_bool_put_Completed,
    cd_bool_get_Completed,
    cd_bool_GetResults,
};

/* IAsyncInfo vtable */
static inline struct cd_async_op *impl_from_cd_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct cd_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI cd_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return cd_async_QueryInterface_common( impl_from_cd_info( iface ), iid, out );
}

static ULONG WINAPI cd_info_AddRef( IAsyncInfo *iface )
{
    return InterlockedIncrement( &impl_from_cd_info( iface )->ref );
}

static ULONG WINAPI cd_info_Release( IAsyncInfo *iface )
{
    return cd_async_release_common( impl_from_cd_info( iface ) );
}

static HRESULT WINAPI cd_info_GetIids( IAsyncInfo *iface, ULONG *iid_count, IID **iids )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    if (impl->is_bool_op) return cd_bool_GetIids( &impl->IAsyncOperation_boolean_iface, iid_count, iids );
    return cd_action_GetIids( &impl->IAsyncAction_iface, iid_count, iids );
}

static HRESULT WINAPI cd_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *class_name )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    if (impl->is_bool_op) return cd_bool_GetRuntimeClassName( &impl->IAsyncOperation_boolean_iface, class_name );
    return cd_action_GetRuntimeClassName( &impl->IAsyncAction_iface, class_name );
}

static HRESULT WINAPI cd_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cd_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    HRESULT hr = S_OK;

    if (!id) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI cd_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    HRESULT hr = S_OK;

    if (!status) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI cd_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED) *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else *error_code = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI cd_info_Cancel( IAsyncInfo *iface )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == CD_ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Started) impl->status = Canceled;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI cd_info_Close( IAsyncInfo *iface )
{
    struct cd_async_op *impl = impl_from_cd_info( iface );
    IUnknown *handler = NULL;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
        hr = E_ILLEGAL_STATE_CHANGE;
    else if (impl->status != CD_ASYNC_STATUS_CLOSED)
    {
        impl->status = CD_ASYNC_STATUS_CLOSED;
        handler = impl->handler;
        impl->handler = NULL;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler) IUnknown_Release( handler );
    return hr;
}

static const struct IAsyncInfoVtbl cd_info_vtbl =
{
    cd_info_QueryInterface,
    cd_info_AddRef,
    cd_info_Release,
    cd_info_GetIids,
    cd_info_GetRuntimeClassName,
    cd_info_GetTrustLevel,
    cd_info_get_Id,
    cd_info_get_Status,
    cd_info_get_ErrorCode,
    cd_info_Cancel,
    cd_info_Close,
};

static HRESULT cd_async_op_create( BOOL is_bool_op, struct cd_async_op **out )
{
    struct cd_async_op *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &cd_action_vtbl;
    impl->IAsyncOperation_boolean_iface.lpVtbl = &cd_bool_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &cd_info_vtbl;
    impl->ref = 1;
    impl->is_bool_op = is_bool_op;
    impl->status = Started;
    impl->error_code = S_OK;
    impl->id = (UINT32)InterlockedIncrement( &next_cd_async_id );
    InitializeCriticalSection( &impl->cs );

    *out = impl;
    return S_OK;
}

/* =========================================================================
 * AcceleratorKeyEventArgs & IdleDispatchedHandlerArgs
 * ========================================================================= */

struct accelerator_key_args
{
    IAcceleratorKeyEventArgs IAcceleratorKeyEventArgs_iface;
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    LONG ref;

    CoreAcceleratorKeyEventType event_type;
    VirtualKey virtual_key;
    CorePhysicalKeyStatus key_status;
    boolean handled;
};

static inline struct accelerator_key_args *impl_from_IAcceleratorKeyEventArgs( IAcceleratorKeyEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct accelerator_key_args, IAcceleratorKeyEventArgs_iface );
}

static HRESULT WINAPI accel_args_QueryInterface( IAcceleratorKeyEventArgs *iface, REFIID iid, void **out )
{
    struct accelerator_key_args *impl = impl_from_IAcceleratorKeyEventArgs( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAcceleratorKeyEventArgs ))
    {
        *out = &impl->IAcceleratorKeyEventArgs_iface;
        IAcceleratorKeyEventArgs_AddRef( &impl->IAcceleratorKeyEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindowEventArgs ))
    {
        *out = &impl->ICoreWindowEventArgs_iface;
        ICoreWindowEventArgs_AddRef( &impl->ICoreWindowEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI accel_args_AddRef( IAcceleratorKeyEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IAcceleratorKeyEventArgs( iface )->ref );
}

static ULONG WINAPI accel_args_Release( IAcceleratorKeyEventArgs *iface )
{
    struct accelerator_key_args *impl = impl_from_IAcceleratorKeyEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI accel_args_GetIids( IAcceleratorKeyEventArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IAcceleratorKeyEventArgs, IID_ICoreWindowEventArgs };
    return cd_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI accel_args_GetRuntimeClassName( IAcceleratorKeyEventArgs *iface, HSTRING *class_name )
{
    return cd_create_class_name( L"Windows.UI.Core.AcceleratorKeyEventArgs", class_name );
}

static HRESULT WINAPI accel_args_GetTrustLevel( IAcceleratorKeyEventArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI accel_args_get_EventType( IAcceleratorKeyEventArgs *iface, CoreAcceleratorKeyEventType *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IAcceleratorKeyEventArgs( iface )->event_type;
    return S_OK;
}

static HRESULT WINAPI accel_args_get_VirtualKey( IAcceleratorKeyEventArgs *iface, VirtualKey *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IAcceleratorKeyEventArgs( iface )->virtual_key;
    return S_OK;
}

static HRESULT WINAPI accel_args_get_KeyStatus( IAcceleratorKeyEventArgs *iface, CorePhysicalKeyStatus *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IAcceleratorKeyEventArgs( iface )->key_status;
    return S_OK;
}

static const struct IAcceleratorKeyEventArgsVtbl accel_args_vtbl =
{
    accel_args_QueryInterface,
    accel_args_AddRef,
    accel_args_Release,
    accel_args_GetIids,
    accel_args_GetRuntimeClassName,
    accel_args_GetTrustLevel,
    accel_args_get_EventType,
    accel_args_get_VirtualKey,
    accel_args_get_KeyStatus,
};

DEFINE_IINSPECTABLE( accel_cw_args, ICoreWindowEventArgs, struct accelerator_key_args, IAcceleratorKeyEventArgs_iface )

static HRESULT WINAPI accel_cw_args_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreWindowEventArgs( iface )->handled;
    return S_OK;
}

static HRESULT WINAPI accel_cw_args_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_ICoreWindowEventArgs( iface )->handled = value ? TRUE : FALSE;
    return S_OK;
}

static const struct ICoreWindowEventArgsVtbl accel_cw_args_vtbl =
{
    accel_cw_args_QueryInterface,
    accel_cw_args_AddRef,
    accel_cw_args_Release,
    accel_cw_args_GetIids,
    accel_cw_args_GetRuntimeClassName,
    accel_cw_args_GetTrustLevel,
    accel_cw_args_get_Handled,
    accel_cw_args_put_Handled,
};

/* =========================================================================
 * CoreDispatcher
 * ========================================================================= */

struct cd_work_item
{
    struct list entry;
    CoreDispatcherPriority priority;
    BOOL is_idle;
    IDispatchedHandler *callback;
    IIdleDispatchedHandler *idle_callback;
    struct cd_async_op *async_op;
};

struct cd_accel_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *handler;
};

struct cd_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *target;
};

static inline struct cd_weak_ref *cdwr_from( IWeakReference *i )
{ return CONTAINING_RECORD( i, struct cd_weak_ref, IWeakReference_iface ); }
static HRESULT WINAPI cdwr_QI( IWeakReference *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IWeakReference ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = i; IWeakReference_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cdwr_AddRef( IWeakReference *i ) { return InterlockedIncrement( &cdwr_from( i )->ref ); }
static ULONG WINAPI cdwr_Release( IWeakReference *i )
{ struct cd_weak_ref *w = cdwr_from( i ); ULONG ref = InterlockedDecrement( &w->ref ); if (!ref) free( w ); return ref; }
static HRESULT WINAPI cdwr_Resolve( IWeakReference *i, REFIID r, IInspectable **o )
{
    struct cd_weak_ref *w = cdwr_from( i );
    HRESULT hr = S_OK;
    if (!o) return E_POINTER;
    *o = NULL;
    AcquireSRWLockShared( &w->lock );
    if (w->target)
    {
        hr = IUnknown_QueryInterface( w->target, r, (void **)o );
        if (hr == E_NOINTERFACE) hr = S_OK;
    }
    ReleaseSRWLockShared( &w->lock );
    return hr;
}
static const IWeakReferenceVtbl cdwr_vtbl = { cdwr_QI, cdwr_AddRef, cdwr_Release, cdwr_Resolve };

struct core_dispatcher
{
    ICoreDispatcher ICoreDispatcher_iface;
    ICoreDispatcher2 ICoreDispatcher2_iface;
    ICoreDispatcherWithTaskPriority ICoreDispatcherWithTaskPriority_iface;
    ICoreAcceleratorKeys ICoreAcceleratorKeys_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct cd_weak_ref *weak_ref;
    LONG ref;

    CRITICAL_SECTION cs;
    DWORD owner_tid;
    HWND hwnd;
    LONG wakeup_posted;
    BOOL quit_requested;
    BOOL closed;
    CoreDispatcherPriority current_priority;

    struct list work_high;
    struct list work_normal;
    struct list work_low;
    struct list work_idle;

    struct list accel_handlers;
    INT64 next_token;
};

struct idle_args
{
    IIdleDispatchedHandlerArgs IIdleDispatchedHandlerArgs_iface;
    LONG ref;
    struct core_dispatcher *dispatcher;
};

static inline struct idle_args *impl_from_IIdleDispatchedHandlerArgs( IIdleDispatchedHandlerArgs *iface )
{
    return CONTAINING_RECORD( iface, struct idle_args, IIdleDispatchedHandlerArgs_iface );
}

static HRESULT WINAPI idle_args_QueryInterface( IIdleDispatchedHandlerArgs *iface, REFIID iid, void **out )
{
    struct idle_args *impl = impl_from_IIdleDispatchedHandlerArgs( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IIdleDispatchedHandlerArgs ))
    {
        *out = &impl->IIdleDispatchedHandlerArgs_iface;
        IIdleDispatchedHandlerArgs_AddRef( &impl->IIdleDispatchedHandlerArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI idle_args_AddRef( IIdleDispatchedHandlerArgs *iface )
{
    return InterlockedIncrement( &impl_from_IIdleDispatchedHandlerArgs( iface )->ref );
}

static ULONG WINAPI idle_args_Release( IIdleDispatchedHandlerArgs *iface )
{
    struct idle_args *impl = impl_from_IIdleDispatchedHandlerArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        ICoreDispatcher_Release( &impl->dispatcher->ICoreDispatcher_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI idle_args_GetIids( IIdleDispatchedHandlerArgs *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IIdleDispatchedHandlerArgs };
    return cd_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI idle_args_GetRuntimeClassName( IIdleDispatchedHandlerArgs *iface, HSTRING *class_name )
{
    return cd_create_class_name( L"Windows.UI.Core.IdleDispatchedHandlerArgs", class_name );
}

static HRESULT WINAPI idle_args_GetTrustLevel( IIdleDispatchedHandlerArgs *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI idle_args_get_IsDispatcherIdle( IIdleDispatchedHandlerArgs *iface, boolean *value )
{
    struct idle_args *impl = impl_from_IIdleDispatchedHandlerArgs( iface );
    struct core_dispatcher *cd = impl->dispatcher;
    BOOL idle;
    MSG msg;

    if (!value) return E_POINTER;

    EnterCriticalSection( &cd->cs );
    idle = list_empty( &cd->work_high ) && list_empty( &cd->work_normal ) && list_empty( &cd->work_low );
    LeaveCriticalSection( &cd->cs );

    if (idle && GetCurrentThreadId() == cd->owner_tid)
        idle = !PeekMessageW( &msg, NULL, 0, 0, PM_NOREMOVE );

    *value = idle ? TRUE : FALSE;
    return S_OK;
}

static const struct IIdleDispatchedHandlerArgsVtbl idle_args_vtbl =
{
    idle_args_QueryInterface,
    idle_args_AddRef,
    idle_args_Release,
    idle_args_GetIids,
    idle_args_GetRuntimeClassName,
    idle_args_GetTrustLevel,
    idle_args_get_IsDispatcherIdle,
};

static HRESULT idle_args_create( struct core_dispatcher *cd, IIdleDispatchedHandlerArgs **out )
{
    struct idle_args *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IIdleDispatchedHandlerArgs_iface.lpVtbl = &idle_args_vtbl;
    impl->ref = 1;
    impl->dispatcher = cd;
    ICoreDispatcher_AddRef( &cd->ICoreDispatcher_iface );
    *out = &impl->IIdleDispatchedHandlerArgs_iface;
    return S_OK;
}

static void cd_post_wakeup( struct core_dispatcher *cd )
{
    HWND hwnd = cd->hwnd;

    if (InterlockedCompareExchange( &cd->wakeup_posted, 1, 0 ) == 0)
    {
        BOOL posted = FALSE;
        if (hwnd) posted = PostMessageW( hwnd, WM_CW_DISPATCH_WORK, 0, 0 );
        else posted = PostThreadMessageW( cd->owner_tid, WM_CW_DISPATCH_WORK, 0, 0 );
        if (!posted) InterlockedExchange( &cd->wakeup_posted, 0 );
    }
}

static BOOL cd_has_non_idle_work_locked( struct core_dispatcher *cd )
{
    return !list_empty( &cd->work_high ) || !list_empty( &cd->work_normal ) || !list_empty( &cd->work_low );
}

static BOOL cd_has_any_work_locked( struct core_dispatcher *cd )
{
    return cd_has_non_idle_work_locked( cd ) || !list_empty( &cd->work_idle );
}

static struct cd_work_item *cd_pop_work_locked( struct core_dispatcher *cd, BOOL allow_idle )
{
    struct list *elem;

    if ((elem = list_head( &cd->work_high )) ||
        (elem = list_head( &cd->work_normal )) ||
        (elem = list_head( &cd->work_low )) ||
        (allow_idle && (elem = list_head( &cd->work_idle ))))
    {
        list_remove( elem );
        return LIST_ENTRY( elem, struct cd_work_item, entry );
    }
    return NULL;
}

static BOOL cd_dispatch_one( struct core_dispatcher *cd, BOOL allow_idle )
{
    struct cd_work_item *item;
    CoreDispatcherPriority prev_prio;
    HRESULT hr = S_OK;

    EnterCriticalSection( &cd->cs );
    item = cd_pop_work_locked( cd, allow_idle );
    if (!item)
    {
        LeaveCriticalSection( &cd->cs );
        return FALSE;
    }
    prev_prio = cd->current_priority;
    cd->current_priority = item->priority;
    LeaveCriticalSection( &cd->cs );

    if (item->is_idle)
    {
        IIdleDispatchedHandlerArgs *args = NULL;
        if (SUCCEEDED(hr = idle_args_create( cd, &args )))
        {
            hr = IIdleDispatchedHandler_Invoke( item->idle_callback, args );
            IIdleDispatchedHandlerArgs_Release( args );
        }
        IIdleDispatchedHandler_Release( item->idle_callback );
    }
    else
    {
        hr = IDispatchedHandler_Invoke( item->callback );
        IDispatchedHandler_Release( item->callback );
    }

    EnterCriticalSection( &cd->cs );
    cd->current_priority = prev_prio;
    LeaveCriticalSection( &cd->cs );

    if (item->async_op)
    {
        cd_async_complete( item->async_op, hr, TRUE );
        cd_async_release_common( item->async_op );
    }
    free( item );
    return TRUE;
}

static void cd_drain_all_pending( struct core_dispatcher *cd )
{
    MSG msg;

    InterlockedExchange( &cd->wakeup_posted, 0 );

    for (;;)
    {
        BOOL did_work = FALSE;

        /* 1. Drain High/Normal/Low priority work first */
        while (cd_dispatch_one( cd, FALSE ))
            did_work = TRUE;

        /* 2. Drain pending Win32 messages */
        while (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
        {
            did_work = TRUE;
            if (msg.message == WM_QUIT)
            {
                EnterCriticalSection( &cd->cs );
                cd->quit_requested = TRUE;
                LeaveCriticalSection( &cd->cs );
                return;
            }
            if (msg.message == WM_CW_DISPATCH_WORK)
            {
                InterlockedExchange( &cd->wakeup_posted, 0 );
                continue;
            }
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }

        /* 3. If higher-priority work arrived during Win32 dispatch, drain it first */
        if (cd_dispatch_one( cd, FALSE ))
        {
            did_work = TRUE;
            continue;
        }

        /* 4. Dispatch one idle item if no higher-priority work or Win32 messages remain */
        if (cd_dispatch_one( cd, TRUE ))
        {
            did_work = TRUE;
            continue;
        }

        if (!did_work) break;
    }
}

void core_dispatcher_process_pending( struct core_dispatcher *cd )
{
    if (!cd) return;
    ICoreDispatcher_AddRef( &cd->ICoreDispatcher_iface );
    InterlockedExchange( &cd->wakeup_posted, 0 );
    while (cd_dispatch_one( cd, FALSE ))
        ;
    while (cd_dispatch_one( cd, TRUE ))
        ;
    ICoreDispatcher_Release( &cd->ICoreDispatcher_iface );
}

void core_dispatcher_set_hwnd( struct core_dispatcher *cd, HWND hwnd )
{
    if (!cd) return;
    EnterCriticalSection( &cd->cs );
    cd->hwnd = hwnd;
    LeaveCriticalSection( &cd->cs );
}

void core_dispatcher_stop( struct core_dispatcher *cd )
{
    BOOL already_quit;

    if (!cd) return;
    EnterCriticalSection( &cd->cs );
    already_quit = cd->quit_requested;
    cd->quit_requested = TRUE;
    LeaveCriticalSection( &cd->cs );

    if (!already_quit)
    {
        if (GetCurrentThreadId() == cd->owner_tid)
            PostQuitMessage( 0 );
        else
            PostThreadMessageW( cd->owner_tid, WM_QUIT, 0, 0 );
    }
}

static void cd_fail_list_locked( struct list *head, struct list *out_list )
{
    struct cd_work_item *item, *next;

    LIST_FOR_EACH_ENTRY_SAFE( item, next, head, struct cd_work_item, entry )
    {
        list_remove( &item->entry );
        list_add_tail( out_list, &item->entry );
    }
}

void core_dispatcher_close( struct core_dispatcher *cd )
{
    struct list abandoned;
    struct cd_work_item *item, *next;

    if (!cd) return;
    list_init( &abandoned );

    EnterCriticalSection( &cd->cs );
    cd->closed = TRUE;
    cd->quit_requested = TRUE;
    cd->hwnd = NULL;
    cd_fail_list_locked( &cd->work_high, &abandoned );
    cd_fail_list_locked( &cd->work_normal, &abandoned );
    cd_fail_list_locked( &cd->work_low, &abandoned );
    cd_fail_list_locked( &cd->work_idle, &abandoned );
    LeaveCriticalSection( &cd->cs );

    LIST_FOR_EACH_ENTRY_SAFE( item, next, &abandoned, struct cd_work_item, entry )
    {
        list_remove( &item->entry );
        if (item->callback) IDispatchedHandler_Release( item->callback );
        if (item->idle_callback) IIdleDispatchedHandler_Release( item->idle_callback );
        if (item->async_op)
        {
            if (item->async_op->is_bool_op)
                cd_async_complete( item->async_op, S_OK, FALSE );
            else
                cd_async_complete( item->async_op, RO_E_CLOSED, FALSE );
            cd_async_release_common( item->async_op );
        }
        free( item );
    }
}

void core_dispatcher_fire_accelerator_key( struct core_dispatcher *cd,
                                           CoreAcceleratorKeyEventType type,
                                           VirtualKey key,
                                           const CorePhysicalKeyStatus *status )
{
    struct cd_accel_entry *entry;
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs **handlers = NULL;
    struct accelerator_key_args *args;
    size_t count = 0, i = 0;

    if (!cd) return;
    ICoreDispatcher_AddRef( &cd->ICoreDispatcher_iface );

    EnterCriticalSection( &cd->cs );
    LIST_FOR_EACH_ENTRY( entry, &cd->accel_handlers, struct cd_accel_entry, entry )
        count++;
    if (count && (handlers = malloc( count * sizeof(*handlers) )))
    {
        LIST_FOR_EACH_ENTRY( entry, &cd->accel_handlers, struct cd_accel_entry, entry )
        {
            ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_AddRef( entry->handler );
            handlers[i++] = entry->handler;
        }
    }
    else
    {
        count = 0;
    }
    LeaveCriticalSection( &cd->cs );

    if (!count)
    {
        ICoreDispatcher_Release( &cd->ICoreDispatcher_iface );
        return;
    }

    if ((args = calloc( 1, sizeof(*args) )))
    {
        args->IAcceleratorKeyEventArgs_iface.lpVtbl = &accel_args_vtbl;
        args->ICoreWindowEventArgs_iface.lpVtbl = &accel_cw_args_vtbl;
        args->ref = 1;
        args->event_type = type;
        args->virtual_key = key;
        if (status) args->key_status = *status;

        for (i = 0; i < count; i++)
        {
            ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Invoke(
                handlers[i], &cd->ICoreDispatcher_iface, &args->IAcceleratorKeyEventArgs_iface );
            ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Release( handlers[i] );
        }
        IAcceleratorKeyEventArgs_Release( &args->IAcceleratorKeyEventArgs_iface );
    }
    else
    {
        for (i = 0; i < count; i++)
            ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Release( handlers[i] );
    }
    free( handlers );
    ICoreDispatcher_Release( &cd->ICoreDispatcher_iface );
}

static inline struct core_dispatcher *impl_from_ICoreDispatcher( ICoreDispatcher *iface )
{
    return CONTAINING_RECORD( iface, struct core_dispatcher, ICoreDispatcher_iface );
}

static HRESULT WINAPI cd_QueryInterface( ICoreDispatcher *iface, REFIID iid, void **out )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ICoreDispatcher ))
    {
        *out = &impl->ICoreDispatcher_iface;
        ICoreDispatcher_AddRef( &impl->ICoreDispatcher_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_ICoreDispatcher2 ))
    {
        *out = &impl->ICoreDispatcher2_iface;
        ICoreDispatcher2_AddRef( &impl->ICoreDispatcher2_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_ICoreDispatcherWithTaskPriority ))
    {
        *out = &impl->ICoreDispatcherWithTaskPriority_iface;
        ICoreDispatcherWithTaskPriority_AddRef( &impl->ICoreDispatcherWithTaskPriority_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_ICoreAcceleratorKeys ))
    {
        *out = &impl->ICoreAcceleratorKeys_iface;
        ICoreAcceleratorKeys_AddRef( &impl->ICoreAcceleratorKeys_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        ICoreDispatcher_AddRef( &impl->ICoreDispatcher_iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cd_AddRef( ICoreDispatcher *iface )
{
    return InterlockedIncrement( &impl_from_ICoreDispatcher( iface )->ref );
}

static ULONG WINAPI cd_Release( ICoreDispatcher *iface )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        struct cd_accel_entry *entry, *next;

        if (impl->weak_ref)
        {
            struct cd_weak_ref *w = impl->weak_ref;
            impl->weak_ref = NULL;
            AcquireSRWLockExclusive( &w->lock );
            w->target = NULL;
            ReleaseSRWLockExclusive( &w->lock );
            IWeakReference_Release( &w->IWeakReference_iface );
        }

        core_dispatcher_close( impl );
        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->accel_handlers, struct cd_accel_entry, entry )
        {
            list_remove( &entry->entry );
            ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Release( entry->handler );
            free( entry );
        }
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI cd_GetIids( ICoreDispatcher *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_ICoreDispatcher,
        IID_ICoreDispatcher2,
        IID_ICoreDispatcherWithTaskPriority,
        IID_ICoreAcceleratorKeys,
    };
    return cd_copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI cd_GetRuntimeClassName( ICoreDispatcher *iface, HSTRING *class_name )
{
    return cd_create_class_name( L"Windows.UI.Core.CoreDispatcher", class_name );
}

static HRESULT WINAPI cd_GetTrustLevel( ICoreDispatcher *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cd_get_HasThreadAccess( ICoreDispatcher *iface, boolean *value )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );

    if (!value) return E_POINTER;
    *value = (GetCurrentThreadId() == impl->owner_tid) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI cd_ProcessEvents( ICoreDispatcher *iface, CoreProcessEventsOption options )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );
    HRESULT hr = S_OK;
    MSG msg;

    TRACE( "iface %p, options %d.\n", iface, options );

    if (GetCurrentThreadId() != impl->owner_tid) return RPC_E_WRONG_THREAD;

    ICoreDispatcher_AddRef( iface );

    switch (options)
    {
    case CoreProcessEventsOption_ProcessOneIfPresent:
        if (cd_dispatch_one( impl, FALSE )) break;
        if (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
        {
            if (msg.message == WM_QUIT)
            {
                EnterCriticalSection( &impl->cs );
                impl->quit_requested = TRUE;
                LeaveCriticalSection( &impl->cs );
                break;
            }
            if (msg.message == WM_CW_DISPATCH_WORK)
            {
                InterlockedExchange( &impl->wakeup_posted, 0 );
                cd_dispatch_one( impl, TRUE );
                break;
            }
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
            break;
        }
        cd_dispatch_one( impl, TRUE );
        break;

    case CoreProcessEventsOption_ProcessAllIfPresent:
        cd_drain_all_pending( impl );
        break;

    case CoreProcessEventsOption_ProcessOneAndAllPending:
    {
        BOOL has_work;

        InterlockedExchange( &impl->wakeup_posted, 0 );
        EnterCriticalSection( &impl->cs );
        has_work = cd_has_any_work_locked( impl );
        LeaveCriticalSection( &impl->cs );

        if (!has_work && !PeekMessageW( &msg, NULL, 0, 0, PM_NOREMOVE ))
        {
            if (GetMessageW( &msg, NULL, 0, 0 ) <= 0)
            {
                EnterCriticalSection( &impl->cs );
                impl->quit_requested = TRUE;
                LeaveCriticalSection( &impl->cs );
                break;
            }
            if (msg.message == WM_CW_DISPATCH_WORK)
            {
                InterlockedExchange( &impl->wakeup_posted, 0 );
            }
            else
            {
                TranslateMessage( &msg );
                DispatchMessageW( &msg );
            }
        }
        cd_drain_all_pending( impl );
        break;
    }

    case CoreProcessEventsOption_ProcessUntilQuit:
    {
        for (;;)
        {
            BOOL quit, has_work;

            EnterCriticalSection( &impl->cs );
            quit = impl->quit_requested;
            LeaveCriticalSection( &impl->cs );
            if (quit) break;

            if (cd_dispatch_one( impl, FALSE )) continue;

            if (PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE ))
            {
                if (msg.message == WM_QUIT)
                {
                    EnterCriticalSection( &impl->cs );
                    impl->quit_requested = TRUE;
                    LeaveCriticalSection( &impl->cs );
                    break;
                }
                if (msg.message == WM_CW_DISPATCH_WORK)
                {
                    InterlockedExchange( &impl->wakeup_posted, 0 );
                    continue;
                }
                TranslateMessage( &msg );
                DispatchMessageW( &msg );
                continue;
            }

            if (cd_dispatch_one( impl, TRUE )) continue;

            /* Clear wakeup flag BEFORE re-checking queue emptiness so no wakeup is lost. */
            InterlockedExchange( &impl->wakeup_posted, 0 );
            EnterCriticalSection( &impl->cs );
            quit = impl->quit_requested;
            has_work = cd_has_any_work_locked( impl );
            LeaveCriticalSection( &impl->cs );

            if (quit) break;
            if (has_work) continue;

            if (GetMessageW( &msg, NULL, 0, 0 ) <= 0)
            {
                EnterCriticalSection( &impl->cs );
                impl->quit_requested = TRUE;
                LeaveCriticalSection( &impl->cs );
                break;
            }
            if (msg.message == WM_CW_DISPATCH_WORK)
            {
                InterlockedExchange( &impl->wakeup_posted, 0 );
                continue;
            }
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }
        break;
    }

    default:
        hr = E_INVALIDARG;
        break;
    }

    ICoreDispatcher_Release( iface );
    return hr;
}

static HRESULT cd_enqueue_common( struct core_dispatcher *impl, CoreDispatcherPriority priority,
                                  BOOL is_idle, IDispatchedHandler *callback,
                                  IIdleDispatchedHandler *idle_callback,
                                  BOOL is_bool_op, void **out_async )
{
    struct cd_async_op *op;
    struct cd_work_item *item;
    struct list *bucket;
    HRESULT hr;

    if (!out_async) return E_POINTER;
    *out_async = NULL;
    if (is_idle ? !idle_callback : !callback) return E_INVALIDARG;

    switch (priority)
    {
    case CoreDispatcherPriority_High:   bucket = &impl->work_high; break;
    case CoreDispatcherPriority_Normal: bucket = &impl->work_normal; break;
    case CoreDispatcherPriority_Low:    bucket = &impl->work_low; break;
    case CoreDispatcherPriority_Idle:   bucket = &impl->work_idle; break;
    default: return E_INVALIDARG;
    }

    if (FAILED(hr = cd_async_op_create( is_bool_op, &op ))) return hr;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        if (is_bool_op)
        {
            cd_async_complete( op, S_OK, FALSE );
            *out_async = &op->IAsyncOperation_boolean_iface;
        }
        else
        {
            cd_async_complete( op, RO_E_CLOSED, FALSE );
            *out_async = &op->IAsyncAction_iface;
        }
        return S_OK;
    }

    if (!(item = calloc( 1, sizeof(*item) )))
    {
        LeaveCriticalSection( &impl->cs );
        cd_async_release_common( op );
        return E_OUTOFMEMORY;
    }

    item->priority = priority;
    item->is_idle = is_idle;
    if (is_idle)
    {
        item->idle_callback = idle_callback;
        IIdleDispatchedHandler_AddRef( idle_callback );
    }
    else
    {
        item->callback = callback;
        IDispatchedHandler_AddRef( callback );
    }

    /* Queue holds 1 ref on op, caller gets 1 ref. */
    InterlockedIncrement( &op->ref );
    item->async_op = op;
    list_add_tail( bucket, &item->entry );
    cd_post_wakeup( impl );
    LeaveCriticalSection( &impl->cs );

    *out_async = is_bool_op ? (void *)&op->IAsyncOperation_boolean_iface : (void *)&op->IAsyncAction_iface;
    return S_OK;
}

static HRESULT WINAPI cd_RunAsync( ICoreDispatcher *iface, CoreDispatcherPriority priority,
                                   IDispatchedHandler *callback, IAsyncAction **action )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );
    TRACE( "iface %p, priority %d, callback %p, action %p.\n", iface, priority, callback, action );
    return cd_enqueue_common( impl, priority, FALSE, callback, NULL, FALSE, (void **)action );
}

static HRESULT WINAPI cd_RunIdleAsync( ICoreDispatcher *iface, IIdleDispatchedHandler *callback,
                                       IAsyncAction **action )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher( iface );
    TRACE( "iface %p, callback %p, action %p.\n", iface, callback, action );
    return cd_enqueue_common( impl, CoreDispatcherPriority_Idle, TRUE, NULL, callback, FALSE, (void **)action );
}

static const struct ICoreDispatcherVtbl core_dispatcher_vtbl =
{
    cd_QueryInterface,
    cd_AddRef,
    cd_Release,
    cd_GetIids,
    cd_GetRuntimeClassName,
    cd_GetTrustLevel,
    cd_get_HasThreadAccess,
    cd_ProcessEvents,
    cd_RunAsync,
    cd_RunIdleAsync,
};

DEFINE_IINSPECTABLE( cd2, ICoreDispatcher2, struct core_dispatcher, ICoreDispatcher_iface )

static HRESULT WINAPI cd2_TryRunAsync( ICoreDispatcher2 *iface, CoreDispatcherPriority priority,
                                       IDispatchedHandler *callback,
                                       IAsyncOperation_boolean **async_operation )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher2( iface );
    TRACE( "iface %p, priority %d, callback %p, op %p.\n", iface, priority, callback, async_operation );
    return cd_enqueue_common( impl, priority, FALSE, callback, NULL, TRUE, (void **)async_operation );
}

static HRESULT WINAPI cd2_TryRunIdleAsync( ICoreDispatcher2 *iface, IIdleDispatchedHandler *callback,
                                           IAsyncOperation_boolean **async_operation )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcher2( iface );
    TRACE( "iface %p, callback %p, op %p.\n", iface, callback, async_operation );
    return cd_enqueue_common( impl, CoreDispatcherPriority_Idle, TRUE, NULL, callback, TRUE, (void **)async_operation );
}

static const struct ICoreDispatcher2Vtbl core_dispatcher2_vtbl =
{
    cd2_QueryInterface,
    cd2_AddRef,
    cd2_Release,
    cd2_GetIids,
    cd2_GetRuntimeClassName,
    cd2_GetTrustLevel,
    cd2_TryRunAsync,
    cd2_TryRunIdleAsync,
};

DEFINE_IINSPECTABLE( cd_prio, ICoreDispatcherWithTaskPriority, struct core_dispatcher, ICoreDispatcher_iface )

static HRESULT WINAPI cd_prio_get_CurrentPriority( ICoreDispatcherWithTaskPriority *iface,
                                                   CoreDispatcherPriority *value )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcherWithTaskPriority( iface );

    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->current_priority;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI cd_prio_put_CurrentPriority( ICoreDispatcherWithTaskPriority *iface,
                                                   CoreDispatcherPriority value )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcherWithTaskPriority( iface );

    if (value < CoreDispatcherPriority_Idle || value > CoreDispatcherPriority_High)
        return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    impl->current_priority = value;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static BOOL cd_has_priority_at_least_locked( struct core_dispatcher *impl, CoreDispatcherPriority min_prio )
{
    if (min_prio <= CoreDispatcherPriority_High && !list_empty( &impl->work_high )) return TRUE;
    if (min_prio <= CoreDispatcherPriority_Normal && !list_empty( &impl->work_normal )) return TRUE;
    if (min_prio <= CoreDispatcherPriority_Low && !list_empty( &impl->work_low )) return TRUE;
    if (min_prio <= CoreDispatcherPriority_Idle && !list_empty( &impl->work_idle )) return TRUE;
    return FALSE;
}

static HRESULT WINAPI cd_prio_ShouldYield( ICoreDispatcherWithTaskPriority *iface, boolean *value )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcherWithTaskPriority( iface );
    BOOL yield = FALSE;
    MSG msg;

    if (!value) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->current_priority < CoreDispatcherPriority_High)
        yield = cd_has_priority_at_least_locked( impl, impl->current_priority + 1 );
    LeaveCriticalSection( &impl->cs );

    if (!yield && GetCurrentThreadId() == impl->owner_tid)
        yield = PeekMessageW( &msg, NULL, 0, 0, PM_NOREMOVE | PM_QS_INPUT ) != 0;

    *value = yield ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI cd_prio_ShouldYieldToPriority( ICoreDispatcherWithTaskPriority *iface,
                                                     CoreDispatcherPriority priority, boolean *value )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcherWithTaskPriority( iface );
    BOOL yield;

    if (!value) return E_POINTER;
    if (priority < CoreDispatcherPriority_Idle || priority > CoreDispatcherPriority_High)
        return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    yield = cd_has_priority_at_least_locked( impl, priority );
    LeaveCriticalSection( &impl->cs );

    *value = yield ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI cd_prio_StopProcessEvents( ICoreDispatcherWithTaskPriority *iface )
{
    struct core_dispatcher *impl = impl_from_ICoreDispatcherWithTaskPriority( iface );
    core_dispatcher_stop( impl );
    return S_OK;
}

static const struct ICoreDispatcherWithTaskPriorityVtbl core_dispatcher_prio_vtbl =
{
    cd_prio_QueryInterface,
    cd_prio_AddRef,
    cd_prio_Release,
    cd_prio_GetIids,
    cd_prio_GetRuntimeClassName,
    cd_prio_GetTrustLevel,
    cd_prio_get_CurrentPriority,
    cd_prio_put_CurrentPriority,
    cd_prio_ShouldYield,
    cd_prio_ShouldYieldToPriority,
    cd_prio_StopProcessEvents,
};

DEFINE_IINSPECTABLE( cd_accel, ICoreAcceleratorKeys, struct core_dispatcher, ICoreDispatcher_iface )

static HRESULT WINAPI cd_accel_add_AcceleratorKeyActivated(
    ICoreAcceleratorKeys *iface,
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *handler,
    EventRegistrationToken *cookie )
{
    struct core_dispatcher *impl = impl_from_ICoreAcceleratorKeys( iface );
    struct cd_accel_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!cookie) return E_POINTER;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_AddRef( handler );

    EnterCriticalSection( &impl->cs );
    entry->token.value = ++impl->next_token;
    list_add_tail( &impl->accel_handlers, &entry->entry );
    *cookie = entry->token;
    LeaveCriticalSection( &impl->cs );

    return S_OK;
}

static HRESULT WINAPI cd_accel_remove_AcceleratorKeyActivated( ICoreAcceleratorKeys *iface,
                                                               EventRegistrationToken cookie )
{
    struct core_dispatcher *impl = impl_from_ICoreAcceleratorKeys( iface );
    struct cd_accel_entry *entry;
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *removed = NULL;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( entry, &impl->accel_handlers, struct cd_accel_entry, entry )
    {
        if (entry->token.value == cookie.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (removed) ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Release( removed );
    return S_OK;
}

static const struct ICoreAcceleratorKeysVtbl core_accelerator_keys_vtbl =
{
    cd_accel_QueryInterface,
    cd_accel_AddRef,
    cd_accel_Release,
    cd_accel_GetIids,
    cd_accel_GetRuntimeClassName,
    cd_accel_GetTrustLevel,
    cd_accel_add_AcceleratorKeyActivated,
    cd_accel_remove_AcceleratorKeyActivated,
};

static HRESULT WINAPI cd_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return cd_QueryInterface( &CONTAINING_RECORD( i, struct core_dispatcher, IWeakReferenceSource_iface )->ICoreDispatcher_iface, r, o ); }
static ULONG WINAPI cd_wrs_AddRef( IWeakReferenceSource *i )
{ return cd_AddRef( &CONTAINING_RECORD( i, struct core_dispatcher, IWeakReferenceSource_iface )->ICoreDispatcher_iface ); }
static ULONG WINAPI cd_wrs_Release( IWeakReferenceSource *i )
{ return cd_Release( &CONTAINING_RECORD( i, struct core_dispatcher, IWeakReferenceSource_iface )->ICoreDispatcher_iface ); }
static HRESULT WINAPI cd_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **out )
{
    struct core_dispatcher *impl = CONTAINING_RECORD( i, struct core_dispatcher, IWeakReferenceSource_iface );
    struct cd_weak_ref *w;
    if (!out) return E_POINTER;
    *out = NULL;
    w = impl->weak_ref;
    if (!w)
    {
        struct cd_weak_ref *nw = calloc( 1, sizeof(*nw) );
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &cdwr_vtbl;
        nw->ref = 1;
        InitializeSRWLock( &nw->lock );
        nw->target = (IUnknown *)&impl->ICoreDispatcher_iface;
        w = InterlockedCompareExchangePointer( (void **)&impl->weak_ref, nw, NULL );
        if (w) free( nw );
        else w = nw;
    }
    *out = &w->IWeakReference_iface;
    IWeakReference_AddRef( *out );
    return S_OK;
}
static const IWeakReferenceSourceVtbl core_dispatcher_wrs_vtbl =
{ cd_wrs_QI, cd_wrs_AddRef, cd_wrs_Release, cd_wrs_GetWeakReference };

HRESULT core_dispatcher_create( DWORD owner_tid, HWND hwnd, struct core_dispatcher **out )
{
    struct core_dispatcher *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ICoreDispatcher_iface.lpVtbl = &core_dispatcher_vtbl;
    impl->ICoreDispatcher2_iface.lpVtbl = &core_dispatcher2_vtbl;
    impl->ICoreDispatcherWithTaskPriority_iface.lpVtbl = &core_dispatcher_prio_vtbl;
    impl->ICoreAcceleratorKeys_iface.lpVtbl = &core_accelerator_keys_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &core_dispatcher_wrs_vtbl;
    impl->ref = 1;
    impl->owner_tid = owner_tid;
    impl->hwnd = hwnd;
    impl->current_priority = CoreDispatcherPriority_Normal;

    InitializeCriticalSection( &impl->cs );
    list_init( &impl->work_high );
    list_init( &impl->work_normal );
    list_init( &impl->work_low );
    list_init( &impl->work_idle );
    list_init( &impl->accel_handlers );

    *out = impl;
    return S_OK;
}

ICoreDispatcher *core_dispatcher_iface( struct core_dispatcher *dispatcher )
{
    return &dispatcher->ICoreDispatcher_iface;
}
