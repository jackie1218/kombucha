/* WinRT CoreMessaging Implementation
 *
 * Copyright (C) 2024 Mohamad Al-Jaf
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

#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(messaging);

#define WM_DQ_WAKEUP      (WM_APP + 1)
#define WM_DQ_TIMER_OP    (WM_APP + 2)
#define WM_DQ_TIMER_FIRE  (WM_APP + 3)

#define TIMER_OP_START    1
#define TIMER_OP_STOP     2

#define ASYNC_STATUS_CLOSED ((AsyncStatus)4)

enum dq_state
{
    DQ_STATE_RUNNING = 0,
    DQ_STATE_SHUTDOWN_REQUESTED = 1,
    DQ_STATE_SHUTDOWN_STARTING = 2,
    DQ_STATE_SHUTTING_DOWN = 3,
    DQ_STATE_SHUTDOWN_COMPLETED = 4,
};

struct dq_work_item
{
    struct list entry;
    IDispatcherQueueHandler *callback;
};

struct dq_event_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

struct shutdown_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    HRESULT error_code;
    UINT32 id;
    IAsyncActionCompletedHandler *handler;
    BOOL handler_set;
    BOOL handler_invoked;
};

struct dq_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IInspectable *target;
    LONG *target_ref;
};

struct dispatcher_queue
{
    IDispatcherQueue IDispatcherQueue_iface;
    IDispatcherQueue2 IDispatcherQueue2_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct dq_weak_ref *weak_ref;

    CRITICAL_SECTION cs;
    DWORD owner_tid;
    HWND hwnd;
    HWND reg_hwnd;
    BOOL reg_shutdown;
    BOOL in_registry;
    struct list registry_entry;
    DISPATCHERQUEUE_THREAD_TYPE thread_type;
    DISPATCHERQUEUE_THREAD_APARTMENTTYPE apartment_type;
    BOOL tls_owned;

    enum dq_state state;
    LONG wakeup_posted;

    struct list work_high;
    struct list work_normal;
    struct list work_low;

    struct list shutdown_starting_handlers;
    struct list shutdown_completed_handlers;
    struct list timers;
    INT64 next_token;
    UINT_PTR next_timer_id;

    LONG shutdown_deferral_count;
    struct shutdown_async_action *shutdown_op;
    CONDITION_VARIABLE shutdown_handlers_cv;
    BOOL shutdown_handlers_invoking;
};

struct dispatcher_queue_timer
{
    IDispatcherQueueTimer IDispatcherQueueTimer_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct dq_weak_ref *weak_ref;

    struct dispatcher_queue *queue;
    struct list queue_entry;
    UINT_PTR timer_id;
    TimeSpan interval;
    boolean is_repeating;
    boolean is_running;
    struct list tick_handlers;
    INT64 next_token;
};

struct dispatcher_queue_controller
{
    IDispatcherQueueController IDispatcherQueueController_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct dq_weak_ref *weak_ref;

    CRITICAL_SECTION cs;
    struct dispatcher_queue *queue;
    struct shutdown_async_action *shutdown_op;
    BOOL shutdown_initiated;
};

struct dq_deferral
{
    IDeferral IDeferral_iface;
    IClosable IClosable_iface;
    LONG ref;

    struct dispatcher_queue *queue;
    LONG completed;
};

struct shutdown_starting_args
{
    IDispatcherQueueShutdownStartingEventArgs IDispatcherQueueShutdownStartingEventArgs_iface;
    LONG ref;

    struct dispatcher_queue *queue;
};

static HINSTANCE coremessaging_hinst;
static DWORD dq_tls_index = TLS_OUT_OF_INDEXES;
static INIT_ONCE wndclass_init_once = INIT_ONCE_STATIC_INIT;
static LONG next_async_id = 0;

static CRITICAL_SECTION dq_registry_cs;
static CRITICAL_SECTION_DEBUG dq_registry_cs_debug =
{
    0, 0, &dq_registry_cs,
    { &dq_registry_cs_debug.ProcessLocksList, &dq_registry_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": dq_registry_cs") }
};
static CRITICAL_SECTION dq_registry_cs = { &dq_registry_cs_debug, -1, 0, 0, 0, 0 };
static struct list dq_active_list = LIST_INIT( dq_active_list );

static const WCHAR dq_wnd_class[] = L"WineDispatcherQueueMsgWnd";

static BOOL try_addref( LONG *ref )
{
    LONG cur = *ref;
    while (cur > 0)
    {
        LONG prev = InterlockedCompareExchange( ref, cur + 1, cur );
        if (prev == cur) return TRUE;
        cur = prev;
    }
    return FALSE;
}

static inline struct dq_weak_ref *impl_from_IWeakReference( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct dq_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI dq_weak_ref_QueryInterface( IWeakReference *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IWeakReference ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dq_weak_ref_AddRef( IWeakReference *iface )
{
    struct dq_weak_ref *impl = impl_from_IWeakReference( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI dq_weak_ref_Release( IWeakReference *iface )
{
    struct dq_weak_ref *impl = impl_from_IWeakReference( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI dq_weak_ref_Resolve( IWeakReference *iface, REFIID riid, IInspectable **out )
{
    struct dq_weak_ref *impl = impl_from_IWeakReference( iface );
    IInspectable *target = NULL;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->target && impl->target_ref && try_addref( impl->target_ref ))
        target = impl->target;
    ReleaseSRWLockShared( &impl->lock );

    if (!target) return S_OK;

    hr = IInspectable_QueryInterface( target, riid, (void **)out );
    IInspectable_Release( target );
    return hr;
}

static const struct IWeakReferenceVtbl dq_weak_ref_vtbl =
{
    dq_weak_ref_QueryInterface,
    dq_weak_ref_AddRef,
    dq_weak_ref_Release,
    dq_weak_ref_Resolve,
};

static HRESULT dq_weak_ref_get( struct dq_weak_ref **slot, IInspectable *target, LONG *target_ref,
                                IWeakReference **out )
{
    struct dq_weak_ref *wr;

    if (!out) return E_POINTER;
    *out = NULL;

    wr = *slot;
    if (!wr)
    {
        struct dq_weak_ref *created = calloc( 1, sizeof(*created) );
        if (!created) return E_OUTOFMEMORY;
        created->IWeakReference_iface.lpVtbl = &dq_weak_ref_vtbl;
        created->ref = 1; /* owned by target */
        InitializeSRWLock( &created->lock );
        created->target = target;
        created->target_ref = target_ref;
        wr = InterlockedCompareExchangePointer( (void *volatile *)slot, created, NULL );
        if (wr)
            free( created );
        else
            wr = created;
    }

    IWeakReference_AddRef( &wr->IWeakReference_iface );
    *out = &wr->IWeakReference_iface;
    return S_OK;
}

static void dq_weak_ref_invalidate( struct dq_weak_ref **slot )
{
    struct dq_weak_ref *wr = InterlockedExchangePointer( (void *volatile *)slot, NULL );
    if (!wr) return;
    AcquireSRWLockExclusive( &wr->lock );
    wr->target = NULL;
    wr->target_ref = NULL;
    ReleaseSRWLockExclusive( &wr->lock );
    IWeakReference_Release( &wr->IWeakReference_iface );
}

static void dq_registry_add( struct dispatcher_queue *queue )
{
    EnterCriticalSection( &dq_registry_cs );
    queue->reg_hwnd = queue->hwnd;
    queue->reg_shutdown = FALSE;
    queue->in_registry = TRUE;
    list_add_tail( &dq_active_list, &queue->registry_entry );
    LeaveCriticalSection( &dq_registry_cs );
}

static void dq_registry_mark_shutdown( struct dispatcher_queue *queue, BOOL clear_hwnd )
{
    EnterCriticalSection( &dq_registry_cs );
    queue->reg_shutdown = TRUE;
    if (clear_hwnd) queue->reg_hwnd = NULL;
    LeaveCriticalSection( &dq_registry_cs );
}

static void dq_registry_remove( struct dispatcher_queue *queue )
{
    EnterCriticalSection( &dq_registry_cs );
    if (queue->in_registry)
    {
        list_remove( &queue->registry_entry );
        queue->in_registry = FALSE;
    }
    queue->reg_hwnd = NULL;
    queue->reg_shutdown = TRUE;
    LeaveCriticalSection( &dq_registry_cs );
}

static struct dispatcher_queue *dq_lookup_by_tid( DWORD tid )
{
    struct dispatcher_queue *q;

    EnterCriticalSection( &dq_registry_cs );
    LIST_FOR_EACH_ENTRY( q, &dq_active_list, struct dispatcher_queue, registry_entry )
    {
        if (q->owner_tid == tid && !q->reg_shutdown && try_addref( &q->ref ))
        {
            LeaveCriticalSection( &dq_registry_cs );
            return q;
        }
    }
    LeaveCriticalSection( &dq_registry_cs );
    return NULL;
}

static struct dispatcher_queue *dq_lookup_by_hwnd( HWND hwnd )
{
    struct dispatcher_queue *q;

    if (!hwnd) return NULL;
    EnterCriticalSection( &dq_registry_cs );
    LIST_FOR_EACH_ENTRY( q, &dq_active_list, struct dispatcher_queue, registry_entry )
    {
        if (q->reg_hwnd == hwnd && try_addref( &q->ref ))
        {
            LeaveCriticalSection( &dq_registry_cs );
            return q;
        }
    }
    LeaveCriticalSection( &dq_registry_cs );
    return NULL;
}

static void dq_drain_timer_ops( HWND hwnd )
{
    MSG msg;

    if (!hwnd) return;
    while (PeekMessageW( &msg, hwnd, WM_DQ_TIMER_OP, WM_DQ_TIMER_OP, PM_REMOVE ))
    {
        struct dispatcher_queue_timer *timer = (struct dispatcher_queue_timer *)msg.lParam;
        if (timer) IDispatcherQueueTimer_Release( &timer->IDispatcherQueueTimer_iface );
    }
}

static void dq_post_wakeup( struct dispatcher_queue *queue )
{
    HWND hwnd = queue->hwnd;

    if (!hwnd) return;
    if (InterlockedCompareExchange( &queue->wakeup_posted, 1, 0 ) == 0)
    {
        if (!PostMessageW( hwnd, WM_DQ_WAKEUP, 0, 0 ))
            InterlockedExchange( &queue->wakeup_posted, 0 );
    }
}

static HRESULT copy_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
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

static HRESULT create_class_name( const WCHAR *name, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( name, wcslen( name ), out );
}

/* =========================================================================
 * Manual-completion IAsyncAction / IAsyncInfo for ShutdownQueueAsync
 * ========================================================================= */

static inline struct shutdown_async_action *impl_from_IAsyncAction( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct shutdown_async_action, IAsyncAction_iface );
}

static HRESULT WINAPI shutdown_action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        IAsyncAction_AddRef( &impl->IAsyncAction_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( &impl->IAsyncInfo_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI shutdown_action_AddRef( IAsyncAction *iface )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI shutdown_action_Release( IAsyncAction *iface )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI shutdown_action_GetIids( IAsyncAction *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI shutdown_action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *class_name )
{
    return create_class_name( L"Windows.Foundation.IAsyncAction", class_name );
}

static HRESULT WINAPI shutdown_action_GetTrustLevel( IAsyncAction *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI shutdown_action_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );
    AsyncStatus status = Started;
    BOOL invoke_now = FALSE;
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
        if (handler)
        {
            if (impl->status != Started)
            {
                status = impl->status;
                impl->handler_invoked = TRUE;
                IAsyncActionCompletedHandler_AddRef( handler );
                IAsyncAction_AddRef( &impl->IAsyncAction_iface );
                invoke_now = TRUE;
            }
            else
            {
                impl->handler = handler;
                IAsyncActionCompletedHandler_AddRef( handler );
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        IAsyncActionCompletedHandler_Invoke( handler, &impl->IAsyncAction_iface, status );
        IAsyncActionCompletedHandler_Release( handler );
        IAsyncAction_Release( &impl->IAsyncAction_iface );
    }

    return hr;
}

static HRESULT WINAPI shutdown_action_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );
    HRESULT hr = S_OK;

    TRACE( "iface %p, handler %p.\n", iface, handler );

    if (!handler) return E_POINTER;
    *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->handler)
    {
        *handler = impl->handler;
        IAsyncActionCompletedHandler_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI shutdown_action_GetResults( IAsyncAction *iface )
{
    struct shutdown_async_action *impl = impl_from_IAsyncAction( iface );
    HRESULT hr;

    TRACE( "iface %p.\n", iface );

    EnterCriticalSection( &impl->cs );
    if (impl->status == Completed)
        hr = S_OK;
    else if (impl->status == Error)
        hr = impl->error_code;
    else
        hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static const struct IAsyncActionVtbl shutdown_action_vtbl =
{
    shutdown_action_QueryInterface,
    shutdown_action_AddRef,
    shutdown_action_Release,
    shutdown_action_GetIids,
    shutdown_action_GetRuntimeClassName,
    shutdown_action_GetTrustLevel,
    shutdown_action_put_Completed,
    shutdown_action_get_Completed,
    shutdown_action_GetResults,
};

DEFINE_IINSPECTABLE( shutdown_info, IAsyncInfo, struct shutdown_async_action, IAsyncAction_iface )

static HRESULT WINAPI shutdown_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct shutdown_async_action *impl = impl_from_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!id) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI shutdown_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct shutdown_async_action *impl = impl_from_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!status) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    *status = impl->status;
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI shutdown_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct shutdown_async_action *impl = impl_from_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED)
        *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else
        *error_code = impl->error_code;
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI shutdown_info_Cancel( IAsyncInfo *iface )
{
    struct shutdown_async_action *impl = impl_from_IAsyncInfo( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == ASYNC_STATUS_CLOSED) hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI shutdown_info_Close( IAsyncInfo *iface )
{
    struct shutdown_async_action *impl = impl_from_IAsyncInfo( iface );
    IAsyncActionCompletedHandler *handler = NULL;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
        hr = E_ILLEGAL_STATE_CHANGE;
    else if (impl->status != ASYNC_STATUS_CLOSED)
    {
        impl->status = ASYNC_STATUS_CLOSED;
        handler = impl->handler;
        impl->handler = NULL;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler) IAsyncActionCompletedHandler_Release( handler );
    return hr;
}

static const struct IAsyncInfoVtbl shutdown_info_vtbl =
{
    shutdown_info_QueryInterface,
    shutdown_info_AddRef,
    shutdown_info_Release,
    shutdown_info_GetIids,
    shutdown_info_GetRuntimeClassName,
    shutdown_info_GetTrustLevel,
    shutdown_info_get_Id,
    shutdown_info_get_Status,
    shutdown_info_get_ErrorCode,
    shutdown_info_Cancel,
    shutdown_info_Close,
};

static HRESULT shutdown_action_create( struct shutdown_async_action **out )
{
    struct shutdown_async_action *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &shutdown_action_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &shutdown_info_vtbl;
    impl->ref = 1;
    impl->status = Started;
    impl->error_code = S_OK;
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    InitializeCriticalSection( &impl->cs );

    *out = impl;
    return S_OK;
}

/* Marks the action Completed and extracts any registered handler without invoking yet. */
static IAsyncActionCompletedHandler *shutdown_action_complete_state( struct shutdown_async_action *impl, HRESULT hr )
{
    IAsyncActionCompletedHandler *handler = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->status == Started)
    {
        impl->error_code = hr;
        impl->status = FAILED(hr) ? Error : Completed;
    }
    if (impl->handler && !impl->handler_invoked)
    {
        handler = impl->handler;
        impl->handler = NULL;
        impl->handler_invoked = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    return handler;
}

/* =========================================================================
 * Deferral + DispatcherQueueShutdownStartingEventArgs
 * ========================================================================= */

static inline struct dq_deferral *impl_from_IDeferral( IDeferral *iface )
{
    return CONTAINING_RECORD( iface, struct dq_deferral, IDeferral_iface );
}

static HRESULT WINAPI dq_deferral_QueryInterface( IDeferral *iface, REFIID iid, void **out )
{
    struct dq_deferral *impl = impl_from_IDeferral( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDeferral ))
    {
        *out = &impl->IDeferral_iface;
        IDeferral_AddRef( &impl->IDeferral_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( &impl->IClosable_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dq_deferral_AddRef( IDeferral *iface )
{
    struct dq_deferral *impl = impl_from_IDeferral( iface );
    return InterlockedIncrement( &impl->ref );
}

static HRESULT WINAPI dq_deferral_Complete( IDeferral *iface );

static ULONG WINAPI dq_deferral_Release( IDeferral *iface )
{
    struct dq_deferral *impl = impl_from_IDeferral( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        /* Auto-complete abandoned deferrals so ShutdownQueueAsync can never deadlock. */
        dq_deferral_Complete( iface );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI dq_deferral_GetIids( IDeferral *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IDeferral, IID_IClosable };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI dq_deferral_GetRuntimeClassName( IDeferral *iface, HSTRING *class_name )
{
    return create_class_name( L"Windows.Foundation.Deferral", class_name );
}

static HRESULT WINAPI dq_deferral_GetTrustLevel( IDeferral *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dq_deferral_Complete( IDeferral *iface )
{
    struct dq_deferral *impl = impl_from_IDeferral( iface );
    struct dispatcher_queue *queue;
    LONG remaining;

    if (InterlockedExchange( &impl->completed, 1 ) != 0)
        return S_OK;

    queue = impl->queue;
    impl->queue = NULL;
    if (!queue) return S_OK;

    EnterCriticalSection( &queue->cs );
    remaining = --queue->shutdown_deferral_count;
    if (remaining == 0 && queue->state == DQ_STATE_SHUTDOWN_STARTING)
        dq_post_wakeup( queue );
    LeaveCriticalSection( &queue->cs );

    IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
    return S_OK;
}

static const struct IDeferralVtbl dq_deferral_vtbl =
{
    dq_deferral_QueryInterface,
    dq_deferral_AddRef,
    dq_deferral_Release,
    dq_deferral_GetIids,
    dq_deferral_GetRuntimeClassName,
    dq_deferral_GetTrustLevel,
    dq_deferral_Complete,
};

DEFINE_IINSPECTABLE( dq_deferral_closable, IClosable, struct dq_deferral, IDeferral_iface )

static HRESULT WINAPI dq_deferral_closable_Close( IClosable *iface )
{
    struct dq_deferral *impl = impl_from_IClosable( iface );
    return dq_deferral_Complete( &impl->IDeferral_iface );
}

static const struct IClosableVtbl dq_deferral_closable_vtbl =
{
    dq_deferral_closable_QueryInterface,
    dq_deferral_closable_AddRef,
    dq_deferral_closable_Release,
    dq_deferral_closable_GetIids,
    dq_deferral_closable_GetRuntimeClassName,
    dq_deferral_closable_GetTrustLevel,
    dq_deferral_closable_Close,
};

static HRESULT dq_deferral_create( struct dispatcher_queue *queue, IDeferral **out )
{
    struct dq_deferral *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDeferral_iface.lpVtbl = &dq_deferral_vtbl;
    impl->IClosable_iface.lpVtbl = &dq_deferral_closable_vtbl;
    impl->ref = 1;
    impl->queue = queue;
    IDispatcherQueue_AddRef( &queue->IDispatcherQueue_iface );

    *out = &impl->IDeferral_iface;
    return S_OK;
}

static inline struct shutdown_starting_args *impl_from_IDispatcherQueueShutdownStartingEventArgs(
    IDispatcherQueueShutdownStartingEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct shutdown_starting_args, IDispatcherQueueShutdownStartingEventArgs_iface );
}

static HRESULT WINAPI shutdown_starting_args_QueryInterface( IDispatcherQueueShutdownStartingEventArgs *iface,
                                                             REFIID iid, void **out )
{
    struct shutdown_starting_args *impl = impl_from_IDispatcherQueueShutdownStartingEventArgs( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDispatcherQueueShutdownStartingEventArgs ))
    {
        *out = &impl->IDispatcherQueueShutdownStartingEventArgs_iface;
        IDispatcherQueueShutdownStartingEventArgs_AddRef( &impl->IDispatcherQueueShutdownStartingEventArgs_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI shutdown_starting_args_AddRef( IDispatcherQueueShutdownStartingEventArgs *iface )
{
    struct shutdown_starting_args *impl = impl_from_IDispatcherQueueShutdownStartingEventArgs( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI shutdown_starting_args_Release( IDispatcherQueueShutdownStartingEventArgs *iface )
{
    struct shutdown_starting_args *impl = impl_from_IDispatcherQueueShutdownStartingEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        IDispatcherQueue_Release( &impl->queue->IDispatcherQueue_iface );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI shutdown_starting_args_GetIids( IDispatcherQueueShutdownStartingEventArgs *iface,
                                                      ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IDispatcherQueueShutdownStartingEventArgs };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI shutdown_starting_args_GetRuntimeClassName( IDispatcherQueueShutdownStartingEventArgs *iface,
                                                                  HSTRING *class_name )
{
    return create_class_name( L"Windows.System.DispatcherQueueShutdownStartingEventArgs", class_name );
}

static HRESULT WINAPI shutdown_starting_args_GetTrustLevel( IDispatcherQueueShutdownStartingEventArgs *iface,
                                                            TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI shutdown_starting_args_GetDeferral( IDispatcherQueueShutdownStartingEventArgs *iface,
                                                          IDeferral **result )
{
    struct shutdown_starting_args *impl = impl_from_IDispatcherQueueShutdownStartingEventArgs( iface );
    struct dispatcher_queue *queue = impl->queue;
    HRESULT hr;

    if (!result) return E_POINTER;
    *result = NULL;

    EnterCriticalSection( &queue->cs );
    if (queue->state != DQ_STATE_SHUTDOWN_STARTING)
    {
        LeaveCriticalSection( &queue->cs );
        return E_ILLEGAL_METHOD_CALL;
    }
    queue->shutdown_deferral_count++;
    LeaveCriticalSection( &queue->cs );

    hr = dq_deferral_create( queue, result );
    if (FAILED(hr))
    {
        EnterCriticalSection( &queue->cs );
        if (--queue->shutdown_deferral_count == 0 && queue->state == DQ_STATE_SHUTDOWN_STARTING)
            dq_post_wakeup( queue );
        LeaveCriticalSection( &queue->cs );
    }

    return hr;
}

static const struct IDispatcherQueueShutdownStartingEventArgsVtbl shutdown_starting_args_vtbl =
{
    shutdown_starting_args_QueryInterface,
    shutdown_starting_args_AddRef,
    shutdown_starting_args_Release,
    shutdown_starting_args_GetIids,
    shutdown_starting_args_GetRuntimeClassName,
    shutdown_starting_args_GetTrustLevel,
    shutdown_starting_args_GetDeferral,
};

static HRESULT shutdown_starting_args_create( struct dispatcher_queue *queue,
                                              IDispatcherQueueShutdownStartingEventArgs **out )
{
    struct shutdown_starting_args *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDispatcherQueueShutdownStartingEventArgs_iface.lpVtbl = &shutdown_starting_args_vtbl;
    impl->ref = 1;
    impl->queue = queue;
    IDispatcherQueue_AddRef( &queue->IDispatcherQueue_iface );

    *out = &impl->IDispatcherQueueShutdownStartingEventArgs_iface;
    return S_OK;
}

/* =========================================================================
 * DispatcherQueueTimer
 * ========================================================================= */

static inline struct dispatcher_queue_timer *impl_from_IDispatcherQueueTimer( IDispatcherQueueTimer *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_timer, IDispatcherQueueTimer_iface );
}

static void timer_schedule_on_owner_thread( struct dispatcher_queue_timer *timer )
{
    struct dispatcher_queue *queue = timer->queue;
    HWND hwnd;
    INT64 duration;
    UINT_PTR timer_id;
    BOOL should_run;

    EnterCriticalSection( &queue->cs );
    should_run = timer->is_running && queue->state < DQ_STATE_SHUTTING_DOWN && queue->hwnd != NULL;
    hwnd = queue->hwnd;
    duration = timer->interval.Duration;
    timer_id = timer->timer_id;
    LeaveCriticalSection( &queue->cs );

    if (!should_run)
    {
        if (hwnd) KillTimer( hwnd, timer_id );
        return;
    }

    if (duration <= 0)
    {
        KillTimer( hwnd, timer_id );
        PostMessageW( hwnd, WM_DQ_TIMER_FIRE, timer_id, 0 );
    }
    else
    {
        ULONGLONG ms = (ULONGLONG)duration / 10000;
        UINT elapse;

        if (ms == 0) elapse = 1;
        else if (ms > 0x7fffffff) elapse = 0x7fffffff;
        else elapse = (UINT)ms;

        SetTimer( hwnd, timer_id, elapse, NULL );
    }
}

static void timer_request_op( struct dispatcher_queue_timer *timer, WPARAM op )
{
    struct dispatcher_queue *queue = timer->queue;
    HWND hwnd;

    EnterCriticalSection( &queue->cs );
    hwnd = (queue->state < DQ_STATE_SHUTTING_DOWN) ? queue->hwnd : NULL;
    LeaveCriticalSection( &queue->cs );

    if (!hwnd) return;

    if (GetCurrentThreadId() == queue->owner_tid)
    {
        if (op == TIMER_OP_START)
            timer_schedule_on_owner_thread( timer );
        else
            KillTimer( hwnd, timer->timer_id );
    }
    else
    {
        IDispatcherQueueTimer_AddRef( &timer->IDispatcherQueueTimer_iface );
        if (!PostMessageW( hwnd, WM_DQ_TIMER_OP, op, (LPARAM)timer ))
            IDispatcherQueueTimer_Release( &timer->IDispatcherQueueTimer_iface );
    }
}

static HRESULT WINAPI timer_QueryInterface( IDispatcherQueueTimer *iface, REFIID iid, void **out )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDispatcherQueueTimer ))
    {
        *out = &impl->IDispatcherQueueTimer_iface;
        IDispatcherQueueTimer_AddRef( &impl->IDispatcherQueueTimer_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef( &impl->IWeakReferenceSource_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI timer_AddRef( IDispatcherQueueTimer *iface )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI timer_Release( IDispatcherQueueTimer *iface )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        struct dispatcher_queue *queue = impl->queue;
        struct dq_event_entry *entry, *next;
        HWND kill_hwnd = NULL;
        UINT_PTR kill_id = impl->timer_id;

        dq_weak_ref_invalidate( &impl->weak_ref );

        EnterCriticalSection( &queue->cs );
        list_remove( &impl->queue_entry );
        if (impl->is_running && queue->hwnd && GetCurrentThreadId() == queue->owner_tid)
            kill_hwnd = queue->hwnd;
        impl->is_running = FALSE;
        LeaveCriticalSection( &queue->cs );

        if (kill_hwnd) KillTimer( kill_hwnd, kill_id );

        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->tick_handlers, struct dq_event_entry, entry )
        {
            list_remove( &entry->entry );
            IUnknown_Release( entry->handler );
            free( entry );
        }

        IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI timer_GetIids( IDispatcherQueueTimer *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IDispatcherQueueTimer };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI timer_GetRuntimeClassName( IDispatcherQueueTimer *iface, HSTRING *class_name )
{
    return create_class_name( L"Windows.System.DispatcherQueueTimer", class_name );
}

static HRESULT WINAPI timer_GetTrustLevel( IDispatcherQueueTimer *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI timer_get_Interval( IDispatcherQueueTimer *iface, TimeSpan *value )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );

    if (!value) return E_POINTER;

    EnterCriticalSection( &impl->queue->cs );
    *value = impl->interval;
    LeaveCriticalSection( &impl->queue->cs );
    return S_OK;
}

static HRESULT WINAPI timer_put_Interval( IDispatcherQueueTimer *iface, TimeSpan value )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    BOOL reschedule;

    if (value.Duration < 0) return E_INVALIDARG;

    EnterCriticalSection( &impl->queue->cs );
    impl->interval = value;
    reschedule = impl->is_running && impl->queue->state < DQ_STATE_SHUTTING_DOWN;
    LeaveCriticalSection( &impl->queue->cs );

    if (reschedule) timer_request_op( impl, TIMER_OP_START );
    return S_OK;
}

static HRESULT WINAPI timer_get_IsRunning( IDispatcherQueueTimer *iface, boolean *value )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );

    if (!value) return E_POINTER;

    EnterCriticalSection( &impl->queue->cs );
    *value = impl->is_running;
    LeaveCriticalSection( &impl->queue->cs );
    return S_OK;
}

static HRESULT WINAPI timer_get_IsRepeating( IDispatcherQueueTimer *iface, boolean *value )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );

    if (!value) return E_POINTER;

    EnterCriticalSection( &impl->queue->cs );
    *value = impl->is_repeating;
    LeaveCriticalSection( &impl->queue->cs );
    return S_OK;
}

static HRESULT WINAPI timer_put_IsRepeating( IDispatcherQueueTimer *iface, boolean value )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );

    EnterCriticalSection( &impl->queue->cs );
    impl->is_repeating = value ? TRUE : FALSE;
    LeaveCriticalSection( &impl->queue->cs );
    return S_OK;
}

static HRESULT WINAPI timer_Start( IDispatcherQueueTimer *iface )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    BOOL can_start;

    EnterCriticalSection( &impl->queue->cs );
    can_start = impl->queue->state < DQ_STATE_SHUTTING_DOWN && impl->queue->hwnd != NULL;
    if (can_start) impl->is_running = TRUE;
    LeaveCriticalSection( &impl->queue->cs );

    if (can_start) timer_request_op( impl, TIMER_OP_START );
    return S_OK;
}

static HRESULT WINAPI timer_Stop( IDispatcherQueueTimer *iface )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    BOOL was_running;

    EnterCriticalSection( &impl->queue->cs );
    was_running = impl->is_running;
    impl->is_running = FALSE;
    LeaveCriticalSection( &impl->queue->cs );

    if (was_running) timer_request_op( impl, TIMER_OP_STOP );
    return S_OK;
}

static HRESULT WINAPI timer_add_Tick( IDispatcherQueueTimer *iface,
                                      ITypedEventHandler_DispatcherQueueTimer_IInspectable *handler,
                                      EventRegistrationToken *token )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    struct dq_event_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = (IUnknown *)handler;
    IUnknown_AddRef( entry->handler );

    EnterCriticalSection( &impl->queue->cs );
    entry->token.value = ++impl->next_token;
    list_add_tail( &impl->tick_handlers, &entry->entry );
    *token = entry->token;
    LeaveCriticalSection( &impl->queue->cs );

    return S_OK;
}

static HRESULT WINAPI timer_remove_Tick( IDispatcherQueueTimer *iface, EventRegistrationToken token )
{
    struct dispatcher_queue_timer *impl = impl_from_IDispatcherQueueTimer( iface );
    struct dq_event_entry *entry;
    IUnknown *removed = NULL;

    EnterCriticalSection( &impl->queue->cs );
    LIST_FOR_EACH_ENTRY( entry, &impl->tick_handlers, struct dq_event_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( &impl->queue->cs );

    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static const struct IDispatcherQueueTimerVtbl dispatcher_queue_timer_vtbl =
{
    timer_QueryInterface,
    timer_AddRef,
    timer_Release,
    timer_GetIids,
    timer_GetRuntimeClassName,
    timer_GetTrustLevel,
    timer_get_Interval,
    timer_put_Interval,
    timer_get_IsRunning,
    timer_get_IsRepeating,
    timer_put_IsRepeating,
    timer_Start,
    timer_Stop,
    timer_add_Tick,
    timer_remove_Tick,
};

static inline struct dispatcher_queue_timer *timer_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_timer, IWeakReferenceSource_iface );
}

static HRESULT WINAPI timer_weak_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    struct dispatcher_queue_timer *impl = timer_from_IWeakReferenceSource( iface );
    return IDispatcherQueueTimer_QueryInterface( &impl->IDispatcherQueueTimer_iface, iid, out );
}

static ULONG WINAPI timer_weak_AddRef( IWeakReferenceSource *iface )
{
    struct dispatcher_queue_timer *impl = timer_from_IWeakReferenceSource( iface );
    return IDispatcherQueueTimer_AddRef( &impl->IDispatcherQueueTimer_iface );
}

static ULONG WINAPI timer_weak_Release( IWeakReferenceSource *iface )
{
    struct dispatcher_queue_timer *impl = timer_from_IWeakReferenceSource( iface );
    return IDispatcherQueueTimer_Release( &impl->IDispatcherQueueTimer_iface );
}

static HRESULT WINAPI timer_weak_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **weak_ref )
{
    struct dispatcher_queue_timer *impl = timer_from_IWeakReferenceSource( iface );
    return dq_weak_ref_get( &impl->weak_ref, (IInspectable *)&impl->IDispatcherQueueTimer_iface,
                            &impl->ref, weak_ref );
}

static const struct IWeakReferenceSourceVtbl timer_weak_vtbl =
{
    timer_weak_QueryInterface,
    timer_weak_AddRef,
    timer_weak_Release,
    timer_weak_GetWeakReference,
};

static HRESULT dispatcher_queue_timer_create( struct dispatcher_queue *queue, IDispatcherQueueTimer **out )
{
    struct dispatcher_queue_timer *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDispatcherQueueTimer_iface.lpVtbl = &dispatcher_queue_timer_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &timer_weak_vtbl;
    impl->ref = 1;
    impl->queue = queue;
    impl->is_repeating = TRUE;
    impl->is_running = FALSE;
    list_init( &impl->tick_handlers );

    IDispatcherQueue_AddRef( &queue->IDispatcherQueue_iface );

    EnterCriticalSection( &queue->cs );
    impl->timer_id = ++queue->next_timer_id;
    list_add_tail( &queue->timers, &impl->queue_entry );
    LeaveCriticalSection( &queue->cs );

    *out = &impl->IDispatcherQueueTimer_iface;
    return S_OK;
}

/* =========================================================================
 * DispatcherQueue Message Window & Work/Shutdown Pump
 * ========================================================================= */

static IUnknown **snapshot_handlers_locked( struct list *head, size_t *out_count )
{
    struct dq_event_entry *entry;
    IUnknown **arr = NULL;
    size_t count = 0, i = 0;

    LIST_FOR_EACH_ENTRY( entry, head, struct dq_event_entry, entry )
        count++;

    *out_count = count;
    if (!count) return NULL;

    if (!(arr = malloc( count * sizeof(*arr) )))
    {
        *out_count = 0;
        return NULL;
    }

    LIST_FOR_EACH_ENTRY( entry, head, struct dq_event_entry, entry )
    {
        IUnknown_AddRef( entry->handler );
        arr[i++] = entry->handler;
    }

    return arr;
}

static void dq_handle_timer_fire( struct dispatcher_queue *queue, HWND hwnd, UINT_PTR timer_id )
{
    struct dispatcher_queue_timer *timer = NULL, *cur;
    IUnknown **handlers = NULL;
    size_t count = 0, i;
    BOOL zero_interval = FALSE;

    EnterCriticalSection( &queue->cs );
    LIST_FOR_EACH_ENTRY( cur, &queue->timers, struct dispatcher_queue_timer, queue_entry )
    {
        if (cur->timer_id == timer_id)
        {
            timer = cur;
            break;
        }
    }

    if (!timer || !timer->is_running || queue->state >= DQ_STATE_SHUTTING_DOWN || !try_addref( &timer->ref ))
    {
        LeaveCriticalSection( &queue->cs );
        KillTimer( hwnd, timer_id );
        return;
    }

    zero_interval = (timer->interval.Duration <= 0);
    if (!timer->is_repeating)
    {
        timer->is_running = FALSE;
        KillTimer( hwnd, timer_id );
    }
    handlers = snapshot_handlers_locked( &timer->tick_handlers, &count );
    LeaveCriticalSection( &queue->cs );

    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_DispatcherQueueTimer_IInspectable *h =
            (ITypedEventHandler_DispatcherQueueTimer_IInspectable *)handlers[i];
        ITypedEventHandler_DispatcherQueueTimer_IInspectable_Invoke( h, &timer->IDispatcherQueueTimer_iface, NULL );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );

    if (zero_interval)
    {
        BOOL repost;
        EnterCriticalSection( &queue->cs );
        repost = timer->is_running && timer->is_repeating && queue->state < DQ_STATE_SHUTTING_DOWN && queue->hwnd != NULL;
        LeaveCriticalSection( &queue->cs );
        if (repost) PostMessageW( hwnd, WM_DQ_TIMER_FIRE, timer_id, 0 );
    }

    IDispatcherQueueTimer_Release( &timer->IDispatcherQueueTimer_iface );
}

static struct dq_work_item *dq_pop_work_locked( struct dispatcher_queue *queue )
{
    struct list *elem;

    if ((elem = list_head( &queue->work_high )) ||
        (elem = list_head( &queue->work_normal )) ||
        (elem = list_head( &queue->work_low )))
    {
        list_remove( elem );
        return LIST_ENTRY( elem, struct dq_work_item, entry );
    }
    return NULL;
}

static void dq_process_wakeup( struct dispatcher_queue *queue )
{
    IDispatcherQueue_AddRef( &queue->IDispatcherQueue_iface );
    InterlockedExchange( &queue->wakeup_posted, 0 );

    for (;;)
    {
        struct dq_work_item *item;

        EnterCriticalSection( &queue->cs );
        item = dq_pop_work_locked( queue );
        if (item)
        {
            LeaveCriticalSection( &queue->cs );
            IDispatcherQueueHandler_Invoke( item->callback );
            IDispatcherQueueHandler_Release( item->callback );
            free( item );
            continue;
        }

        /* All work queues are empty; advance shutdown state machine if requested. */
        if (queue->state == DQ_STATE_RUNNING || queue->state == DQ_STATE_SHUTDOWN_COMPLETED)
        {
            LeaveCriticalSection( &queue->cs );
            break;
        }

        if (queue->state == DQ_STATE_SHUTDOWN_REQUESTED)
        {
            IDispatcherQueueShutdownStartingEventArgs *args = NULL;
            IUnknown **handlers;
            size_t count = 0, i;

            queue->state = DQ_STATE_SHUTDOWN_STARTING;
            queue->shutdown_deferral_count = 1;
            handlers = snapshot_handlers_locked( &queue->shutdown_starting_handlers, &count );
            LeaveCriticalSection( &queue->cs );

            if (count && SUCCEEDED(shutdown_starting_args_create( queue, &args )))
            {
                for (i = 0; i < count; i++)
                {
                    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *h =
                        (ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *)handlers[i];
                    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs_Invoke(
                        h, &queue->IDispatcherQueue_iface, args );
                    IUnknown_Release( handlers[i] );
                }
                IDispatcherQueueShutdownStartingEventArgs_Release( args );
            }
            else
            {
                for (i = 0; i < count; i++) IUnknown_Release( handlers[i] );
            }
            free( handlers );

            EnterCriticalSection( &queue->cs );
            if (--queue->shutdown_deferral_count == 0 && queue->state == DQ_STATE_SHUTDOWN_STARTING)
                queue->state = DQ_STATE_SHUTTING_DOWN;
            LeaveCriticalSection( &queue->cs );
            continue;
        }

        if (queue->state == DQ_STATE_SHUTDOWN_STARTING)
        {
            if (queue->shutdown_deferral_count > 0)
            {
                LeaveCriticalSection( &queue->cs );
                break;
            }
            queue->state = DQ_STATE_SHUTTING_DOWN;
            LeaveCriticalSection( &queue->cs );
            continue;
        }

        if (queue->state == DQ_STATE_SHUTTING_DOWN)
        {
            struct dispatcher_queue_timer *timer;
            struct shutdown_async_action *act;
            IAsyncActionCompletedHandler *comp_handler = NULL;
            IUnknown **handlers;
            UINT_PTR *kill_ids = NULL;
            size_t kill_count = 0, count = 0, i;
            HWND hwnd = queue->hwnd;
            BOOL is_dedicated = (queue->thread_type == DQTYPE_THREAD_DEDICATED);

            LIST_FOR_EACH_ENTRY( timer, &queue->timers, struct dispatcher_queue_timer, queue_entry )
            {
                if (timer->is_running) kill_count++;
            }
            if (kill_count && (kill_ids = malloc( kill_count * sizeof(*kill_ids) )))
            {
                i = 0;
                LIST_FOR_EACH_ENTRY( timer, &queue->timers, struct dispatcher_queue_timer, queue_entry )
                {
                    if (timer->is_running)
                    {
                        timer->is_running = FALSE;
                        kill_ids[i++] = timer->timer_id;
                    }
                }
            }
            else
            {
                kill_count = 0;
                LIST_FOR_EACH_ENTRY( timer, &queue->timers, struct dispatcher_queue_timer, queue_entry )
                    timer->is_running = FALSE;
            }

            if (TlsGetValue( dq_tls_index ) == queue)
                TlsSetValue( dq_tls_index, NULL );

            queue->state = DQ_STATE_SHUTDOWN_COMPLETED;
            queue->shutdown_handlers_invoking = TRUE;
            handlers = snapshot_handlers_locked( &queue->shutdown_completed_handlers, &count );
            act = queue->shutdown_op;
            queue->shutdown_op = NULL;
            if (!is_dedicated) queue->hwnd = NULL;
            LeaveCriticalSection( &queue->cs );

            dq_registry_mark_shutdown( queue, !is_dedicated );

            if (hwnd)
            {
                for (i = 0; i < kill_count; i++) KillTimer( hwnd, kill_ids[i] );
            }
            free( kill_ids );

            /*
             * Transition IAsyncAction status to Completed before invoking ShutdownCompleted
             * handlers so callers waiting on ShutdownCompleted observe status == Completed
             * and deterministic refcounts with no race.
             */
            if (act)
            {
                comp_handler = shutdown_action_complete_state( act, S_OK );
                if (!comp_handler)
                {
                    IAsyncAction_Release( &act->IAsyncAction_iface );
                    act = NULL;
                }
            }

            for (i = 0; i < count; i++)
            {
                ITypedEventHandler_DispatcherQueue_IInspectable *h =
                    (ITypedEventHandler_DispatcherQueue_IInspectable *)handlers[i];
                ITypedEventHandler_DispatcherQueue_IInspectable_Invoke( h, &queue->IDispatcherQueue_iface, NULL );
                IUnknown_Release( handlers[i] );
            }
            free( handlers );

            EnterCriticalSection( &queue->cs );
            queue->shutdown_handlers_invoking = FALSE;
            WakeAllConditionVariable( &queue->shutdown_handlers_cv );
            LeaveCriticalSection( &queue->cs );

            if (act)
            {
                IAsyncActionCompletedHandler_Invoke( comp_handler, &act->IAsyncAction_iface, Completed );
                IAsyncActionCompletedHandler_Release( comp_handler );
                IAsyncAction_Release( &act->IAsyncAction_iface );
            }

            if (is_dedicated)
                PostQuitMessage( 0 );
            else if (hwnd)
            {
                SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
                dq_drain_timer_ops( hwnd );
                DestroyWindow( hwnd );
            }

            break;
        }
    }

    IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
}

static LRESULT CALLBACK dq_wnd_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams );
        return 0;
    }
    case WM_DQ_WAKEUP:
    {
        struct dispatcher_queue *queue = dq_lookup_by_hwnd( hwnd );
        if (queue)
        {
            dq_process_wakeup( queue );
            IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
        }
        return 0;
    }
    case WM_DQ_TIMER_OP:
    {
        struct dispatcher_queue_timer *timer = (struct dispatcher_queue_timer *)lparam;
        if (timer)
        {
            struct dispatcher_queue *queue = dq_lookup_by_hwnd( hwnd );
            if (queue && wparam == TIMER_OP_START)
                timer_schedule_on_owner_thread( timer );
            else
                KillTimer( hwnd, timer->timer_id );
            if (queue) IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
            IDispatcherQueueTimer_Release( &timer->IDispatcherQueueTimer_iface );
        }
        return 0;
    }
    case WM_TIMER:
    case WM_DQ_TIMER_FIRE:
    {
        struct dispatcher_queue *queue = dq_lookup_by_hwnd( hwnd );
        if (queue)
        {
            dq_handle_timer_fire( queue, hwnd, (UINT_PTR)wparam );
            IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
        }
        else
        {
            KillTimer( hwnd, (UINT_PTR)wparam );
        }
        return 0;
    }
    case WM_CLOSE:
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
        dq_drain_timer_ops( hwnd );
        DestroyWindow( hwnd );
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
        return 0;
    default:
        return DefWindowProcW( hwnd, msg, wparam, lparam );
    }
}

static BOOL CALLBACK register_dq_wnd_class( INIT_ONCE *once, void *param, void **ctx )
{
    WNDCLASSEXW wc = { sizeof(wc) };

    wc.lpfnWndProc = dq_wnd_proc;
    wc.hInstance = coremessaging_hinst;
    wc.lpszClassName = dq_wnd_class;

    if (!RegisterClassExW( &wc ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return FALSE;
    return TRUE;
}

/* =========================================================================
 * DispatcherQueue (IDispatcherQueue + IDispatcherQueue2)
 * ========================================================================= */

static inline struct dispatcher_queue *impl_from_IDispatcherQueue( IDispatcherQueue *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue, IDispatcherQueue_iface );
}

static HRESULT WINAPI dispatcher_queue_QueryInterface( IDispatcherQueue *iface, REFIID iid, void **out )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDispatcherQueue ))
    {
        *out = &impl->IDispatcherQueue_iface;
        IDispatcherQueue_AddRef( &impl->IDispatcherQueue_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDispatcherQueue2 ))
    {
        *out = &impl->IDispatcherQueue2_iface;
        IDispatcherQueue2_AddRef( &impl->IDispatcherQueue2_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef( &impl->IWeakReferenceSource_iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dispatcher_queue_AddRef( IDispatcherQueue *iface )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static void free_work_list( struct list *head )
{
    struct dq_work_item *item, *next;

    LIST_FOR_EACH_ENTRY_SAFE( item, next, head, struct dq_work_item, entry )
    {
        list_remove( &item->entry );
        IDispatcherQueueHandler_Release( item->callback );
        free( item );
    }
}

static void free_event_list( struct list *head )
{
    struct dq_event_entry *entry, *next;

    LIST_FOR_EACH_ENTRY_SAFE( entry, next, head, struct dq_event_entry, entry )
    {
        list_remove( &entry->entry );
        IUnknown_Release( entry->handler );
        free( entry );
    }
}

static ULONG WINAPI dispatcher_queue_Release( IDispatcherQueue *iface )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        HWND hwnd;

        dq_weak_ref_invalidate( &impl->weak_ref );
        dq_registry_remove( impl );

        if (TlsGetValue( dq_tls_index ) == impl)
            TlsSetValue( dq_tls_index, NULL );

        EnterCriticalSection( &impl->cs );
        hwnd = impl->hwnd;
        impl->hwnd = NULL;
        LeaveCriticalSection( &impl->cs );

        if (hwnd)
        {
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            if (GetCurrentThreadId() == impl->owner_tid)
            {
                dq_drain_timer_ops( hwnd );
                DestroyWindow( hwnd );
            }
            else
            {
                PostMessageW( hwnd, WM_CLOSE, 0, 0 );
            }
        }

        if (impl->shutdown_op)
        {
            IAsyncAction_Release( &impl->shutdown_op->IAsyncAction_iface );
            impl->shutdown_op = NULL;
        }

        free_work_list( &impl->work_high );
        free_work_list( &impl->work_normal );
        free_work_list( &impl->work_low );
        free_event_list( &impl->shutdown_starting_handlers );
        free_event_list( &impl->shutdown_completed_handlers );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI dispatcher_queue_GetIids( IDispatcherQueue *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IDispatcherQueue, IID_IDispatcherQueue2 };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI dispatcher_queue_GetRuntimeClassName( IDispatcherQueue *iface, HSTRING *class_name )
{
    return create_class_name( RuntimeClass_Windows_System_DispatcherQueue, class_name );
}

static HRESULT WINAPI dispatcher_queue_GetTrustLevel( IDispatcherQueue *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dispatcher_queue_CreateTimer( IDispatcherQueue *iface, IDispatcherQueueTimer **result )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );

    TRACE( "iface %p, result %p.\n", iface, result );

    if (!result) return E_POINTER;
    *result = NULL;

    return dispatcher_queue_timer_create( impl, result );
}

static HRESULT WINAPI dispatcher_queue_TryEnqueueWithPriority( IDispatcherQueue *iface,
                                                               DispatcherQueuePriority priority,
                                                               IDispatcherQueueHandler *callback,
                                                               boolean *result )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    struct dq_work_item *item;
    struct list *bucket;

    TRACE( "iface %p, priority %d, callback %p, result %p.\n", iface, priority, callback, result );

    if (!result) return E_POINTER;
    *result = FALSE;
    if (!callback) return E_INVALIDARG;

    switch (priority)
    {
    case DispatcherQueuePriority_High:   bucket = &impl->work_high; break;
    case DispatcherQueuePriority_Normal: bucket = &impl->work_normal; break;
    case DispatcherQueuePriority_Low:    bucket = &impl->work_low; break;
    default: return E_INVALIDARG;
    }

    EnterCriticalSection( &impl->cs );
    if (impl->state >= DQ_STATE_SHUTTING_DOWN || !impl->hwnd)
    {
        LeaveCriticalSection( &impl->cs );
        *result = FALSE;
        return S_OK;
    }

    if (!(item = malloc( sizeof(*item) )))
    {
        LeaveCriticalSection( &impl->cs );
        return E_OUTOFMEMORY;
    }

    item->callback = callback;
    IDispatcherQueueHandler_AddRef( callback );
    list_add_tail( bucket, &item->entry );
    dq_post_wakeup( impl );
    LeaveCriticalSection( &impl->cs );

    *result = TRUE;
    return S_OK;
}

static HRESULT WINAPI dispatcher_queue_TryEnqueue( IDispatcherQueue *iface, IDispatcherQueueHandler *callback,
                                                   boolean *result )
{
    return dispatcher_queue_TryEnqueueWithPriority( iface, DispatcherQueuePriority_Normal, callback, result );
}

static HRESULT dq_add_event( struct dispatcher_queue *impl, struct list *head, IUnknown *handler,
                             EventRegistrationToken *token )
{
    struct dq_event_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    IUnknown_AddRef( handler );

    EnterCriticalSection( &impl->cs );
    entry->token.value = ++impl->next_token;
    list_add_tail( head, &entry->entry );
    *token = entry->token;
    LeaveCriticalSection( &impl->cs );

    return S_OK;
}

static HRESULT dq_remove_event( struct dispatcher_queue *impl, struct list *head, EventRegistrationToken token )
{
    struct dq_event_entry *entry;
    IUnknown *removed = NULL;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( entry, head, struct dq_event_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static HRESULT WINAPI dispatcher_queue_add_ShutdownStarting(
    IDispatcherQueue *iface,
    ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *handler,
    EventRegistrationToken *token )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    return dq_add_event( impl, &impl->shutdown_starting_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI dispatcher_queue_remove_ShutdownStarting( IDispatcherQueue *iface,
                                                                EventRegistrationToken token )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    return dq_remove_event( impl, &impl->shutdown_starting_handlers, token );
}

static HRESULT WINAPI dispatcher_queue_add_ShutdownCompleted(
    IDispatcherQueue *iface,
    ITypedEventHandler_DispatcherQueue_IInspectable *handler,
    EventRegistrationToken *token )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    return dq_add_event( impl, &impl->shutdown_completed_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI dispatcher_queue_remove_ShutdownCompleted( IDispatcherQueue *iface,
                                                                 EventRegistrationToken token )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue( iface );
    struct dq_event_entry *entry;
    IUnknown *removed = NULL;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( entry, &impl->shutdown_completed_handlers, struct dq_event_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    if (GetCurrentThreadId() != impl->owner_tid)
    {
        while (impl->shutdown_handlers_invoking)
            SleepConditionVariableCS( &impl->shutdown_handlers_cv, &impl->cs, INFINITE );
    }
    LeaveCriticalSection( &impl->cs );

    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static const struct IDispatcherQueueVtbl dispatcher_queue_vtbl =
{
    dispatcher_queue_QueryInterface,
    dispatcher_queue_AddRef,
    dispatcher_queue_Release,
    dispatcher_queue_GetIids,
    dispatcher_queue_GetRuntimeClassName,
    dispatcher_queue_GetTrustLevel,
    dispatcher_queue_CreateTimer,
    dispatcher_queue_TryEnqueue,
    dispatcher_queue_TryEnqueueWithPriority,
    dispatcher_queue_add_ShutdownStarting,
    dispatcher_queue_remove_ShutdownStarting,
    dispatcher_queue_add_ShutdownCompleted,
    dispatcher_queue_remove_ShutdownCompleted,
};

DEFINE_IINSPECTABLE( dispatcher_queue2, IDispatcherQueue2, struct dispatcher_queue, IDispatcherQueue_iface )

static HRESULT WINAPI dispatcher_queue2_get_HasThreadAccess( IDispatcherQueue2 *iface, boolean *value )
{
    struct dispatcher_queue *impl = impl_from_IDispatcherQueue2( iface );

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;
    *value = (GetCurrentThreadId() == impl->owner_tid) ? TRUE : FALSE;
    return S_OK;
}

static const struct IDispatcherQueue2Vtbl dispatcher_queue2_vtbl =
{
    dispatcher_queue2_QueryInterface,
    dispatcher_queue2_AddRef,
    dispatcher_queue2_Release,
    dispatcher_queue2_GetIids,
    dispatcher_queue2_GetRuntimeClassName,
    dispatcher_queue2_GetTrustLevel,
    dispatcher_queue2_get_HasThreadAccess,
};

static inline struct dispatcher_queue *dq_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue, IWeakReferenceSource_iface );
}

static HRESULT WINAPI dq_weak_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    struct dispatcher_queue *impl = dq_from_IWeakReferenceSource( iface );
    return IDispatcherQueue_QueryInterface( &impl->IDispatcherQueue_iface, iid, out );
}

static ULONG WINAPI dq_weak_AddRef( IWeakReferenceSource *iface )
{
    struct dispatcher_queue *impl = dq_from_IWeakReferenceSource( iface );
    return IDispatcherQueue_AddRef( &impl->IDispatcherQueue_iface );
}

static ULONG WINAPI dq_weak_Release( IWeakReferenceSource *iface )
{
    struct dispatcher_queue *impl = dq_from_IWeakReferenceSource( iface );
    return IDispatcherQueue_Release( &impl->IDispatcherQueue_iface );
}

static HRESULT WINAPI dq_weak_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **weak_ref )
{
    struct dispatcher_queue *impl = dq_from_IWeakReferenceSource( iface );
    return dq_weak_ref_get( &impl->weak_ref, (IInspectable *)&impl->IDispatcherQueue_iface,
                            &impl->ref, weak_ref );
}

static const struct IWeakReferenceSourceVtbl dq_weak_vtbl =
{
    dq_weak_QueryInterface,
    dq_weak_AddRef,
    dq_weak_Release,
    dq_weak_GetWeakReference,
};

static HRESULT dispatcher_queue_create_on_current_thread( DISPATCHERQUEUE_THREAD_TYPE thread_type,
                                                          DISPATCHERQUEUE_THREAD_APARTMENTTYPE apartment_type,
                                                          LONG initial_ref, BOOL tls_owned,
                                                          struct dispatcher_queue **out )
{
    struct dispatcher_queue *impl;
    HWND hwnd;

    if (!InitOnceExecuteOnce( &wndclass_init_once, register_dq_wnd_class, NULL, NULL ))
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDispatcherQueue_iface.lpVtbl = &dispatcher_queue_vtbl;
    impl->IDispatcherQueue2_iface.lpVtbl = &dispatcher_queue2_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &dq_weak_vtbl;
    impl->ref = initial_ref;
    impl->owner_tid = GetCurrentThreadId();
    impl->thread_type = thread_type;
    impl->apartment_type = apartment_type;
    impl->tls_owned = tls_owned;
    impl->state = DQ_STATE_RUNNING;

    InitializeCriticalSection( &impl->cs );
    InitializeConditionVariable( &impl->shutdown_handlers_cv );
    list_init( &impl->work_high );
    list_init( &impl->work_normal );
    list_init( &impl->work_low );
    list_init( &impl->shutdown_starting_handlers );
    list_init( &impl->shutdown_completed_handlers );
    list_init( &impl->timers );

    hwnd = CreateWindowExW( 0, dq_wnd_class, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, coremessaging_hinst, impl );
    if (!hwnd)
    {
        HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        return hr;
    }

    impl->hwnd = hwnd;
    dq_registry_add( impl );
    TlsSetValue( dq_tls_index, impl );

    *out = impl;
    return S_OK;
}

static void dq_initiate_shutdown( struct dispatcher_queue *queue, struct shutdown_async_action *act )
{
    BOOL complete_now = FALSE;

    EnterCriticalSection( &queue->cs );
    if (queue->state == DQ_STATE_RUNNING)
    {
        queue->state = DQ_STATE_SHUTDOWN_REQUESTED;
        if (act)
        {
            IAsyncAction_AddRef( &act->IAsyncAction_iface );
            queue->shutdown_op = act;
        }
        dq_post_wakeup( queue );
    }
    else if (queue->state == DQ_STATE_SHUTDOWN_COMPLETED && act)
    {
        complete_now = TRUE;
    }
    LeaveCriticalSection( &queue->cs );

    if (complete_now)
    {
        IAsyncActionCompletedHandler *comp_handler = shutdown_action_complete_state( act, S_OK );
        if (comp_handler)
        {
            IAsyncActionCompletedHandler_Invoke( comp_handler, &act->IAsyncAction_iface, Completed );
            IAsyncActionCompletedHandler_Release( comp_handler );
        }
    }
}

/* =========================================================================
 * DispatcherQueueController
 * ========================================================================= */

static inline struct dispatcher_queue_controller *impl_from_IDispatcherQueueController(
    IDispatcherQueueController *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_controller, IDispatcherQueueController_iface );
}

static HRESULT WINAPI dispatcher_queue_controller_QueryInterface( IDispatcherQueueController *iface,
                                                                  REFIID iid, void **out )
{
    struct dispatcher_queue_controller *impl = impl_from_IDispatcherQueueController( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDispatcherQueueController ))
    {
        *out = &impl->IDispatcherQueueController_iface;
        IDispatcherQueueController_AddRef( &impl->IDispatcherQueueController_iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef( &impl->IWeakReferenceSource_iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dispatcher_queue_controller_AddRef( IDispatcherQueueController *iface )
{
    struct dispatcher_queue_controller *impl = impl_from_IDispatcherQueueController( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing ref to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI dispatcher_queue_controller_Release( IDispatcherQueueController *iface )
{
    struct dispatcher_queue_controller *impl = impl_from_IDispatcherQueueController( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing ref to %lu.\n", iface, ref );

    if (!ref)
    {
        dq_weak_ref_invalidate( &impl->weak_ref );
        if (impl->queue)
        {
            if (!impl->shutdown_initiated && impl->queue->thread_type == DQTYPE_THREAD_DEDICATED)
                dq_initiate_shutdown( impl->queue, NULL );
            IDispatcherQueue_Release( &impl->queue->IDispatcherQueue_iface );
            impl->queue = NULL;
        }
        if (impl->shutdown_op)
        {
            IAsyncAction_Release( &impl->shutdown_op->IAsyncAction_iface );
            impl->shutdown_op = NULL;
        }
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dispatcher_queue_controller_GetIids( IDispatcherQueueController *iface,
                                                           ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IDispatcherQueueController };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI dispatcher_queue_controller_GetRuntimeClassName( IDispatcherQueueController *iface,
                                                                       HSTRING *class_name )
{
    return create_class_name( RuntimeClass_Windows_System_DispatcherQueueController, class_name );
}

static HRESULT WINAPI dispatcher_queue_controller_GetTrustLevel( IDispatcherQueueController *iface,
                                                                 TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dispatcher_queue_controller_get_DispatcherQueue( IDispatcherQueueController *iface,
                                                                       IDispatcherQueue **value )
{
    struct dispatcher_queue_controller *impl = impl_from_IDispatcherQueueController( iface );

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;
    *value = &impl->queue->IDispatcherQueue_iface;
    IDispatcherQueue_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI dispatcher_queue_controller_ShutdownQueueAsync( IDispatcherQueueController *iface,
                                                                      IAsyncAction **operation )
{
    struct dispatcher_queue_controller *impl = impl_from_IDispatcherQueueController( iface );
    struct shutdown_async_action *act;
    HRESULT hr;

    TRACE( "iface %p, operation %p.\n", iface, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->shutdown_initiated)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_METHOD_CALL;
    }

    if (FAILED(hr = shutdown_action_create( &act )))
    {
        LeaveCriticalSection( &impl->cs );
        return hr;
    }

    impl->shutdown_initiated = TRUE;
    impl->shutdown_op = act;
    /* Return an AddRef'd pointer to caller while controller retains its own ref. */
    IAsyncAction_AddRef( &act->IAsyncAction_iface );
    *operation = &act->IAsyncAction_iface;
    LeaveCriticalSection( &impl->cs );

    dq_initiate_shutdown( impl->queue, act );
    return S_OK;
}

static const struct IDispatcherQueueControllerVtbl dispatcher_queue_controller_vtbl =
{
    dispatcher_queue_controller_QueryInterface,
    dispatcher_queue_controller_AddRef,
    dispatcher_queue_controller_Release,
    dispatcher_queue_controller_GetIids,
    dispatcher_queue_controller_GetRuntimeClassName,
    dispatcher_queue_controller_GetTrustLevel,
    dispatcher_queue_controller_get_DispatcherQueue,
    dispatcher_queue_controller_ShutdownQueueAsync,
};

static inline struct dispatcher_queue_controller *controller_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_controller, IWeakReferenceSource_iface );
}

static HRESULT WINAPI controller_weak_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    struct dispatcher_queue_controller *impl = controller_from_IWeakReferenceSource( iface );
    return IDispatcherQueueController_QueryInterface( &impl->IDispatcherQueueController_iface, iid, out );
}

static ULONG WINAPI controller_weak_AddRef( IWeakReferenceSource *iface )
{
    struct dispatcher_queue_controller *impl = controller_from_IWeakReferenceSource( iface );
    return IDispatcherQueueController_AddRef( &impl->IDispatcherQueueController_iface );
}

static ULONG WINAPI controller_weak_Release( IWeakReferenceSource *iface )
{
    struct dispatcher_queue_controller *impl = controller_from_IWeakReferenceSource( iface );
    return IDispatcherQueueController_Release( &impl->IDispatcherQueueController_iface );
}

static HRESULT WINAPI controller_weak_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **weak_ref )
{
    struct dispatcher_queue_controller *impl = controller_from_IWeakReferenceSource( iface );
    return dq_weak_ref_get( &impl->weak_ref, (IInspectable *)&impl->IDispatcherQueueController_iface,
                            &impl->ref, weak_ref );
}

static const struct IWeakReferenceSourceVtbl controller_weak_vtbl =
{
    controller_weak_QueryInterface,
    controller_weak_AddRef,
    controller_weak_Release,
    controller_weak_GetWeakReference,
};

static HRESULT dispatcher_queue_controller_create( struct dispatcher_queue *queue,
                                                   IDispatcherQueueController **out )
{
    struct dispatcher_queue_controller *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDispatcherQueueController_iface.lpVtbl = &dispatcher_queue_controller_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &controller_weak_vtbl;
    impl->ref = 1;
    impl->queue = queue;
    InitializeCriticalSection( &impl->cs );

    *out = &impl->IDispatcherQueueController_iface;
    return S_OK;
}

/* =========================================================================
 * Dedicated Thread Pump
 * ========================================================================= */

struct dq_thread_start
{
    HANDLE ready_event;
    DISPATCHERQUEUE_THREAD_APARTMENTTYPE apartment_type;
    struct dispatcher_queue *queue;
    HRESULT hr;
};

static DWORD WINAPI dq_dedicated_thread_proc( void *param )
{
    struct dq_thread_start *start = param;
    DISPATCHERQUEUE_THREAD_APARTMENTTYPE apt = start->apartment_type;
    struct dispatcher_queue *queue = NULL;
    BOOL com_init = FALSE;
    HRESULT hr;
    MSG msg;

    if (apt == DQTAT_COM_ASTA)
        hr = RoInitialize( RO_INIT_SINGLETHREADED );
    else
        hr = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );

    if (SUCCEEDED(hr))
    {
        com_init = TRUE;
        /* Initial ref = 2: 1 for dedicated thread loop, 1 transferred to controller. */
        hr = dispatcher_queue_create_on_current_thread( DQTYPE_THREAD_DEDICATED, apt, 2, FALSE, &queue );
    }

    start->queue = queue;
    start->hr = hr;
    SetEvent( start->ready_event );

    if (FAILED(hr))
    {
        if (com_init)
        {
            if (apt == DQTAT_COM_ASTA) RoUninitialize();
            else CoUninitialize();
        }
        return 1;
    }

    while (GetMessageW( &msg, NULL, 0, 0 ) > 0)
    {
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
    }

    if (TlsGetValue( dq_tls_index ) == queue)
        TlsSetValue( dq_tls_index, NULL );

    {
        HWND hwnd;
        struct shutdown_async_action *pending_act;

        EnterCriticalSection( &queue->cs );
        queue->state = DQ_STATE_SHUTDOWN_COMPLETED;
        hwnd = queue->hwnd;
        queue->hwnd = NULL;
        pending_act = queue->shutdown_op;
        queue->shutdown_op = NULL;
        LeaveCriticalSection( &queue->cs );

        dq_registry_mark_shutdown( queue, TRUE );

        if (pending_act)
        {
            IAsyncActionCompletedHandler *comp_handler = shutdown_action_complete_state( pending_act, S_OK );
            if (comp_handler)
            {
                IAsyncActionCompletedHandler_Invoke( comp_handler, &pending_act->IAsyncAction_iface, Completed );
                IAsyncActionCompletedHandler_Release( comp_handler );
            }
            IAsyncAction_Release( &pending_act->IAsyncAction_iface );
        }

        if (hwnd)
        {
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            dq_drain_timer_ops( hwnd );
            DestroyWindow( hwnd );
        }
    }

    IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );

    if (apt == DQTAT_COM_ASTA) RoUninitialize();
    else CoUninitialize();
    return 0;
}

/* =========================================================================
 * Activation Factories (DispatcherQueue & DispatcherQueueController)
 * ========================================================================= */

struct dispatcher_queue_statics
{
    IActivationFactory IActivationFactory_iface;
    IDispatcherQueueStatics IDispatcherQueueStatics_iface;
    LONG ref;
};

static inline struct dispatcher_queue_statics *impl_from_dq_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_statics, IActivationFactory_iface );
}

static HRESULT WINAPI dq_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct dispatcher_queue_statics *impl = impl_from_dq_factory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDispatcherQueueStatics ))
    {
        *out = &impl->IDispatcherQueueStatics_iface;
        IDispatcherQueueStatics_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dq_factory_AddRef( IActivationFactory *iface )
{
    struct dispatcher_queue_statics *impl = impl_from_dq_factory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI dq_factory_Release( IActivationFactory *iface )
{
    struct dispatcher_queue_statics *impl = impl_from_dq_factory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI dq_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IActivationFactory, IID_IDispatcherQueueStatics };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI dq_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return create_class_name( RuntimeClass_Windows_System_DispatcherQueue, class_name );
}

static HRESULT WINAPI dq_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dq_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl dq_factory_vtbl =
{
    dq_factory_QueryInterface,
    dq_factory_AddRef,
    dq_factory_Release,
    dq_factory_GetIids,
    dq_factory_GetRuntimeClassName,
    dq_factory_GetTrustLevel,
    dq_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( dq_statics, IDispatcherQueueStatics, struct dispatcher_queue_statics, IActivationFactory_iface )

static HRESULT WINAPI dq_statics_GetForCurrentThread( IDispatcherQueueStatics *iface, IDispatcherQueue **result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    return GetDispatcherQueueForCurrentThread( result );
}

static const struct IDispatcherQueueStaticsVtbl dq_statics_vtbl =
{
    dq_statics_QueryInterface,
    dq_statics_AddRef,
    dq_statics_Release,
    dq_statics_GetIids,
    dq_statics_GetRuntimeClassName,
    dq_statics_GetTrustLevel,
    dq_statics_GetForCurrentThread,
};

static struct dispatcher_queue_statics dispatcher_queue_statics =
{
    {&dq_factory_vtbl},
    {&dq_statics_vtbl},
    1,
};

struct dispatcher_queue_controller_statics
{
    IActivationFactory IActivationFactory_iface;
    IDispatcherQueueControllerStatics IDispatcherQueueControllerStatics_iface;
    LONG ref;
};

static inline struct dispatcher_queue_controller_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct dispatcher_queue_controller_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct dispatcher_queue_controller_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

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

    if (IsEqualGUID( iid, &IID_IDispatcherQueueControllerStatics ))
    {
        *out = &impl->IDispatcherQueueControllerStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct dispatcher_queue_controller_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing ref to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct dispatcher_queue_controller_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing ref to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] = { IID_IActivationFactory, IID_IDispatcherQueueControllerStatics };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return create_class_name( RuntimeClass_Windows_System_DispatcherQueueController, class_name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( dispatcher_queue_controller_statics, IDispatcherQueueControllerStatics,
                     struct dispatcher_queue_controller_statics, IActivationFactory_iface )

static HRESULT WINAPI dispatcher_queue_controller_statics_CreateOnDedicatedThread(
    IDispatcherQueueControllerStatics *iface, IDispatcherQueueController **result )
{
    DispatcherQueueOptions options;

    TRACE( "iface %p, result %p.\n", iface, result );

    if (!result) return E_POINTER;

    options.dwSize = sizeof(options);
    options.threadType = DQTYPE_THREAD_DEDICATED;
    options.apartmentType = DQTAT_COM_ASTA;
    return CreateDispatcherQueueController( options, result );
}

static const struct IDispatcherQueueControllerStaticsVtbl dispatcher_queue_controller_statics_vtbl =
{
    dispatcher_queue_controller_statics_QueryInterface,
    dispatcher_queue_controller_statics_AddRef,
    dispatcher_queue_controller_statics_Release,
    dispatcher_queue_controller_statics_GetIids,
    dispatcher_queue_controller_statics_GetRuntimeClassName,
    dispatcher_queue_controller_statics_GetTrustLevel,
    dispatcher_queue_controller_statics_CreateOnDedicatedThread,
};

static struct dispatcher_queue_controller_statics dispatcher_queue_controller_statics =
{
    {&factory_vtbl},
    {&dispatcher_queue_controller_statics_vtbl},
    1,
};

/* =========================================================================
 * Public Exports & DllMain
 * ========================================================================= */

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp( name, RuntimeClass_Windows_System_DispatcherQueue ))
        IActivationFactory_QueryInterface( &dispatcher_queue_statics.IActivationFactory_iface,
                                           &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_System_DispatcherQueueController ))
        IActivationFactory_QueryInterface( &dispatcher_queue_controller_statics.IActivationFactory_iface,
                                           &IID_IActivationFactory, (void **)factory );

    return *factory ? S_OK : CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI CreateDispatcherQueueController( DispatcherQueueOptions options,
                                                PDISPATCHERQUEUECONTROLLER *queue_controller )
{
    struct dispatcher_queue *queue = NULL;
    HRESULT hr;

    TRACE( "dwSize %lu, threadType %d, apartmentType %d, queue_controller %p.\n",
           options.dwSize, options.threadType, options.apartmentType, queue_controller );

    if (!queue_controller) return E_POINTER;
    if (options.dwSize != sizeof(DispatcherQueueOptions)) return E_INVALIDARG;

    switch (options.threadType)
    {
    case DQTYPE_THREAD_DEDICATED:
    {
        struct dq_thread_start start = { 0 };
        HANDLE handles[2];
        HANDLE thread;
        DWORD wait_res;

        if (options.apartmentType != DQTAT_COM_ASTA && options.apartmentType != DQTAT_COM_STA)
            return E_INVALIDARG;

        *queue_controller = NULL;

        if (!(start.ready_event = CreateEventW( NULL, TRUE, FALSE, NULL )))
            return HRESULT_FROM_WIN32( GetLastError() );
        start.apartment_type = options.apartmentType;
        start.hr = E_UNEXPECTED;

        if (!(thread = CreateThread( NULL, 0, dq_dedicated_thread_proc, &start, 0, NULL )))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            CloseHandle( start.ready_event );
            return hr;
        }

        handles[0] = start.ready_event;
        handles[1] = thread;
        wait_res = WaitForMultipleObjects( 2, handles, FALSE, INFINITE );
        CloseHandle( start.ready_event );
        CloseHandle( thread );

        if (wait_res != WAIT_OBJECT_0) return E_UNEXPECTED;
        if (FAILED(start.hr)) return start.hr;

        hr = dispatcher_queue_controller_create( start.queue, queue_controller );
        if (FAILED(hr))
        {
            dq_initiate_shutdown( start.queue, NULL );
            IDispatcherQueue_Release( &start.queue->IDispatcherQueue_iface );
        }
        return hr;
    }

    case DQTYPE_THREAD_CURRENT:
    {
        struct dispatcher_queue *existing;

        *queue_controller = NULL;
        if ((existing = dq_lookup_by_tid( GetCurrentThreadId() )))
        {
            IDispatcherQueue_Release( &existing->IDispatcherQueue_iface );
            return RPC_E_WRONG_THREAD;
        }

        if (FAILED(hr = dispatcher_queue_create_on_current_thread( DQTYPE_THREAD_CURRENT,
                                                                   options.apartmentType, 1, FALSE, &queue )))
            return hr;

        hr = dispatcher_queue_controller_create( queue, queue_controller );
        if (FAILED(hr))
            IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
        return hr;
    }

    default:
        return E_INVALIDARG;
    }
}

HRESULT WINAPI CreateDispatcherQueueForCurrentThread( PDISPATCHERQUEUE *dispatcher_queue )
{
    struct dispatcher_queue *queue;
    HRESULT hr;

    TRACE( "dispatcher_queue %p.\n", dispatcher_queue );

    if (!dispatcher_queue)
    {
        RoFailFastWithErrorContext( E_POINTER );
        return E_POINTER;
    }

    *dispatcher_queue = NULL;
    if ((queue = dq_lookup_by_tid( GetCurrentThreadId() )))
    {
        *dispatcher_queue = &queue->IDispatcherQueue_iface;
        return S_OK;
    }

    /* Initial ref = 2: 1 owned by thread TLS slot until thread detach, 1 returned to caller. */
    hr = dispatcher_queue_create_on_current_thread( DQTYPE_THREAD_CURRENT, DQTAT_COM_NONE, 2, TRUE, &queue );
    if (FAILED(hr)) return hr;

    *dispatcher_queue = &queue->IDispatcherQueue_iface;
    return S_OK;
}

HRESULT WINAPI GetDispatcherQueueForCurrentThread( PDISPATCHERQUEUE *dispatcher_queue )
{
    struct dispatcher_queue *queue;

    TRACE( "dispatcher_queue %p.\n", dispatcher_queue );

    if (!dispatcher_queue) return E_POINTER;
    *dispatcher_queue = NULL;

    if ((queue = dq_lookup_by_tid( GetCurrentThreadId() )))
        *dispatcher_queue = &queue->IDispatcherQueue_iface;
    return S_OK;
}

#define MSG_TAG_MASK           0xe0000000u
#define MSG_LEN_MASK           0x1fffffffu
#define MSG_TAG_SHARED_STRING  0x40000000u
#define MSG_TAG_SHARED_BLOB    0x60000000u
#define MSG_TAG_STACK_STRING   0x80000000u
#define MSG_TAG_STACK_BLOB     0xa0000000u

struct msg_shared_buffer
{
    UINT32 header;
    LONG refcount;
    union
    {
        BYTE bytes[1];
        WCHAR chars[1];
    } data;
};

struct msg_stack_buffer
{
    UINT32 header;
    const void *data;
};

HRESULT WINAPI MsgBlobCreateShared( const void *data, INT32 size, void **out )
{
    struct msg_shared_buffer *buf;
    SIZE_T alloc_size;

    TRACE( "data %p, size %d, out %p.\n", data, size, out );

    if (!out || size > (INT32)MSG_LEN_MASK) return E_INVALIDARG;
    if (size < 0)
    {
        if (data) return E_INVALIDARG;
        *out = NULL;
        return S_OK;
    }

    alloc_size = (size > 0) ? (SIZE_T)size + 11 : 12;
    if (!(buf = HeapAlloc( GetProcessHeap(), 0, alloc_size ))) return E_OUTOFMEMORY;

    buf->header = (UINT32)size | MSG_TAG_SHARED_BLOB;
    buf->refcount = 1;
    if (data && size > 0)
        memcpy( buf->data.bytes, data, (SIZE_T)size );
    else
        buf->data.bytes[0] = 0;

    *out = buf;
    return S_OK;
}

HRESULT WINAPI MsgBlobCreateStack( const void *data, INT32 size, void *storage, void **out )
{
    struct msg_stack_buffer *buf = storage;

    TRACE( "data %p, size %d, storage %p, out %p.\n", data, size, storage, out );

    if (!storage || !out || size > (INT32)MSG_LEN_MASK) return E_INVALIDARG;
    if (!data)
    {
        if (size > 0) return E_INVALIDARG;
        buf->header = 0;
        *out = NULL;
        return S_OK;
    }
    if (size < 0) return E_INVALIDARG;

    buf->header = (UINT32)size | MSG_TAG_STACK_BLOB;
    buf->data = data;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI MsgStringCreateShared( const WCHAR *str, INT32 len, void **out )
{
    struct msg_shared_buffer *buf;
    SIZE_T actual_len;

    TRACE( "str %s, len %d, out %p.\n", debugstr_w(str), len, out );

    if (!out || len > (INT32)MSG_LEN_MASK) return E_INVALIDARG;
    if (!str)
    {
        if (len < 0)
        {
            *out = NULL;
            return S_OK;
        }
        actual_len = (SIZE_T)len;
    }
    else if (len < 0)
    {
        actual_len = wcslen( str );
        if (actual_len > MSG_LEN_MASK) return E_INVALIDARG;
    }
    else
    {
        if (str[len] != 0) return E_INVALIDARG;
        actual_len = (SIZE_T)len;
    }

    if (!(buf = HeapAlloc( GetProcessHeap(), 0, actual_len * sizeof(WCHAR) + 12 )))
        return E_OUTOFMEMORY;

    buf->header = (UINT32)actual_len | MSG_TAG_SHARED_STRING;
    buf->refcount = 1;
    if (str && actual_len > 0)
        memcpy( buf->data.chars, str, actual_len * sizeof(WCHAR) );
    else
        buf->data.chars[0] = 0;
    buf->data.chars[actual_len] = 0;

    *out = buf;
    return S_OK;
}

HRESULT WINAPI MsgStringCreateStack( const WCHAR *str, INT32 len, void *storage, void **out )
{
    struct msg_stack_buffer *buf = storage;
    SIZE_T actual_len;

    TRACE( "str %s, len %d, storage %p, out %p.\n", debugstr_w(str), len, storage, out );

    if (!storage || !out || len > (INT32)MSG_LEN_MASK) return E_INVALIDARG;
    if (!str)
    {
        if (len > 0) return E_INVALIDARG;
        buf->header = 0;
        *out = NULL;
        return S_OK;
    }
    if (len < 0)
    {
        actual_len = wcslen( str );
        if (actual_len > MSG_LEN_MASK) return E_INVALIDARG;
    }
    else
    {
        if (str[len] != 0) return E_INVALIDARG;
        actual_len = (SIZE_T)len;
    }

    buf->header = (UINT32)actual_len | MSG_TAG_STACK_STRING;
    buf->data = str;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI MsgBufferShare( void *msg, void **out )
{
    UINT32 header, tag, len;

    TRACE( "msg %p, out %p.\n", msg, out );

    if (!out) return E_INVALIDARG;
    if (!msg)
    {
        *out = NULL;
        return S_OK;
    }

    header = *(const UINT32 *)msg;
    tag = header & MSG_TAG_MASK;
    len = header & MSG_LEN_MASK;

    if (tag == MSG_TAG_SHARED_STRING || tag == MSG_TAG_SHARED_BLOB)
    {
        struct msg_shared_buffer *shared = msg;
        InterlockedIncrement( &shared->refcount );
        *out = msg;
        return S_OK;
    }
    if (tag == MSG_TAG_STACK_STRING)
    {
        const struct msg_stack_buffer *stack = msg;
        return MsgStringCreateShared( stack->data, (INT32)len, out );
    }
    if (tag == MSG_TAG_STACK_BLOB)
    {
        const struct msg_stack_buffer *stack = msg;
        return MsgBlobCreateShared( stack->data, (INT32)len, out );
    }

    return E_INVALIDARG;
}

void WINAPI MsgRelease( void *msg )
{
    UINT32 tag;

    TRACE( "msg %p.\n", msg );

    if (!msg) return;

    tag = (*(const UINT32 *)msg) & MSG_TAG_MASK;
    if (tag == MSG_TAG_STACK_STRING || tag == MSG_TAG_STACK_BLOB)
    {
        *(UINT32 *)msg = 0;
    }
    else if (tag == MSG_TAG_SHARED_STRING || tag == MSG_TAG_SHARED_BLOB)
    {
        struct msg_shared_buffer *shared = msg;
        if (!InterlockedDecrement( &shared->refcount ))
        {
            shared->header = 0;
            HeapFree( GetProcessHeap(), 0, shared );
        }
    }
}

HRESULT CDECL CoreUICallComputeMaximumMessageSize( void *host, const void * const *descs,
        UINT32 count, void *arg4, void *arg5, void *arg6, UINT32 *out_size )
{
    FIXME( "host %p, descs %p, count %u, out_size %p stub.\n", host, descs, count, out_size );

    if (!host || !descs || !out_size) return E_INVALIDARG;
    *out_size = 0;
    if (!count) return S_OK;

    return E_NOTIMPL;
}

HRESULT CDECL CoreUICallCreateConversationHost( void *endpoint, void *conversation,
        void **out_host, void **out_unk )
{
    FIXME( "endpoint %p, conversation %p, out_host %p, out_unk %p stub.\n",
           endpoint, conversation, out_host, out_unk );

    if (!endpoint || !conversation || (!out_host && !out_unk)) return E_POINTER;
    if (out_host) *out_host = NULL;
    if (out_unk) *out_unk = NULL;

    return E_NOTIMPL;
}

HRESULT CDECL CoreUICallCreateEndpointHostWithSendPriority( void *endpoint, UINT32 priority,
        void **out_host, void **out_unk )
{
    FIXME( "endpoint %p, priority %u, out_host %p, out_unk %p stub.\n",
           endpoint, priority, out_host, out_unk );

    if (!endpoint || (!out_host && !out_unk)) return E_POINTER;
    if (out_host) *out_host = NULL;
    if (out_unk) *out_unk = NULL;

    return E_NOTIMPL;
}

HRESULT CDECL CoreUICallCreateEndpointHost( void *endpoint, void **out_host, void **out_unk )
{
    return CoreUICallCreateEndpointHostWithSendPriority( endpoint, 3, out_host, out_unk );
}

HRESULT CDECL CoreUICallGetAddressOfParameterInBuffer( const void *buffer, UINT32 buffer_size,
        UINT32 param_index, const void **out_addr )
{
    const BYTE *base = buffer;
    UINT32 offset = 8, i;

    TRACE( "buffer %p, buffer_size %u, param_index %u, out_addr %p.\n",
           buffer, buffer_size, param_index, out_addr );

    if (!buffer || !out_addr || buffer_size < 8) return E_INVALIDARG;

    for (i = 0; i <= param_index; i++)
    {
        UINT32 param_len, aligned;

        if (offset > buffer_size || buffer_size - offset < 4) return E_INVALIDARG;
        param_len = *(const UINT32 *)(base + offset);
        if (param_len > 0xfffffffcu) return E_INVALIDARG;
        aligned = (param_len + 3u) & ~3u;

        if (i == param_index)
        {
            if (aligned > buffer_size - offset - 4) return E_INVALIDARG;
            *out_addr = base + offset + 4;
            return S_OK;
        }

        if (aligned + 4u > buffer_size - offset) return E_INVALIDARG;
        offset += 4u + aligned;
    }

    return E_INVALIDARG;
}

HRESULT CDECL CoreUICallReceive( void *host, const void *desc, UINT32 arg3, UINT32 arg4,
        void *context, void *arg6, void *arg7 )
{
    FIXME( "host %p, desc %p, arg3 %u, arg4 %u, context %p stub.\n",
           host, desc, arg3, arg4, context );

    if (!host || !desc) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT CDECL CoreUICallSendVaList( void *host, void *arg2, UINT32 arg3, UINT32 arg4,
        UINT32 arg5, const void *desc, va_list args )
{
    FIXME( "host %p, arg2 %p, arg3 %u, arg4 %u, arg5 %u, desc %p stub.\n",
           host, arg2, arg3, arg4, arg5, desc );

    if (!host || !desc) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPIV CoreUICallSend( void *host, void *arg2, UINT32 arg3, UINT32 arg4,
        UINT32 arg5, const void *desc, ... )
{
    va_list args;
    HRESULT hr;

    va_start( args, desc );
    hr = CoreUICallSendVaList( host, arg2, arg3, arg4, arg5, desc, args );
    va_end( args );
    return hr;
}

HRESULT WINAPI CoreUIConfigureTestHost( void )
{
    TRACE( "().\n" );
    return S_OK;
}

HRESULT WINAPI CoreUIConfigureUserIntegration( BOOL enable )
{
    TRACE( "enable %d.\n", enable );
    return S_OK;
}

struct coreui_session;
typedef struct coreui_session_vtbl
{
    HRESULT (WINAPI *QueryInterface)( struct coreui_session *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( struct coreui_session *iface );
    ULONG (WINAPI *Release)( struct coreui_session *iface );
    HRESULT (WINAPI *Slot3)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot4)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot5)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot6)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot7)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot8)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot9)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot10)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot11)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot12)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot13)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot14)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot15)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot16)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot17)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot18)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot19)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
    HRESULT (WINAPI *Slot20)( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 );
} coreui_session_vtbl;

struct coreui_session
{
    const coreui_session_vtbl *lpVtbl;
    LONG ref;
    UINT32 flags;
};

static const GUID IID_ICoreUISession =
    { 0x4b2edab9, 0x129b, 0x4733, { 0xbe, 0x15, 0x35, 0x68, 0x53, 0xd5, 0x5a, 0xce } };
static const GUID IID_ICoreUIEndpoint =
    { 0xfcd9d50d, 0x0902, 0x4a2d, { 0xac, 0x94, 0xb9, 0x5c, 0x33, 0x16, 0xf6, 0xa0 } };
static const GUID IID_ICoreUIDispatcher =
    { 0x37a94c05, 0x1aa6, 0x4cea, { 0x90, 0x49, 0x08, 0x3b, 0xba, 0x05, 0x5c, 0xec } };

static HRESULT WINAPI coreui_session_QueryInterface( struct coreui_session *iface, REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ICoreUISession ) ||
        IsEqualGUID( iid, &IID_ICoreUIEndpoint ) ||
        IsEqualGUID( iid, &IID_ICoreUIDispatcher ))
    {
        *out = iface;
        InterlockedIncrement( &iface->ref );
        return S_OK;
    }
    FIXME( "CoreUI session QueryInterface(%s) not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI coreui_session_AddRef( struct coreui_session *iface )
{
    return InterlockedIncrement( &iface->ref );
}

static ULONG WINAPI coreui_session_Release( struct coreui_session *iface )
{
    ULONG ref = InterlockedDecrement( &iface->ref );
    if (!ref) free( iface );
    return ref;
}

#define DEFINE_COREUI_SLOT(n) \
static HRESULT WINAPI coreui_session_Slot##n( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 ) \
{ \
    FIXME( "CoreUI session Slot%d(%p, %p, %p, %p, %p) stub.\n", n, iface, a1, a2, a3, a4 ); \
    return E_NOTIMPL; \
}
static struct coreui_session *coreui_session_create( UINT32 flags );

static HRESULT WINAPI coreui_session_Slot3( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "CoreUI session Slot3(%p, %p, %p, %p, %p) stub.\n", iface, a1, a2, a3, a4 );
    if (a1)
    {
        struct coreui_session *sub = coreui_session_create( iface->flags );
        if (!sub) return E_OUTOFMEMORY;
        *(void **)a1 = sub;
    }
    return S_OK;
}
DEFINE_COREUI_SLOT(4)
static HRESULT WINAPI coreui_session_Slot5( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "CoreUI session Slot5(%p, %p [val=%I64x], %p, %p, %p) stub.\n",
           iface, a1, a1 ? *(UINT64 *)a1 : 0, a2, a3, a4 );
    return S_OK;
}
DEFINE_COREUI_SLOT(6)
DEFINE_COREUI_SLOT(7)
static HRESULT WINAPI coreui_session_Slot8( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "CoreUI session Slot8(%p, %p, %p, %p, %p) stub.\n", iface, a1, a2, a3, a4 );
    if (a2)
    {
        struct coreui_session *sub = coreui_session_create( iface->flags );
        if (!sub) return E_OUTOFMEMORY;
        *(void **)a2 = sub;
    }
    return S_OK;
}
DEFINE_COREUI_SLOT(9)
DEFINE_COREUI_SLOT(10)
DEFINE_COREUI_SLOT(11)
DEFINE_COREUI_SLOT(12)
static HRESULT WINAPI coreui_session_Slot13( struct coreui_session *iface, void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "CoreUI session Slot13(%p, %p, %p, %p, %p) stub.\n", iface, a1, a2, a3, a4 );
    if (a4)
    {
        struct coreui_session *sub = coreui_session_create( iface->flags );
        if (!sub) return E_OUTOFMEMORY;
        *(void **)a4 = sub;
    }
    return S_OK;
}
DEFINE_COREUI_SLOT(14)
DEFINE_COREUI_SLOT(15)
DEFINE_COREUI_SLOT(16)
DEFINE_COREUI_SLOT(17)
DEFINE_COREUI_SLOT(18)
DEFINE_COREUI_SLOT(19)
DEFINE_COREUI_SLOT(20)
#undef DEFINE_COREUI_SLOT

static const coreui_session_vtbl coreui_session_vtable =
{
    coreui_session_QueryInterface,
    coreui_session_AddRef,
    coreui_session_Release,
    coreui_session_Slot3,  coreui_session_Slot4,  coreui_session_Slot5,  coreui_session_Slot6,
    coreui_session_Slot7,  coreui_session_Slot8,  coreui_session_Slot9,  coreui_session_Slot10,
    coreui_session_Slot11, coreui_session_Slot12, coreui_session_Slot13, coreui_session_Slot14,
    coreui_session_Slot15, coreui_session_Slot16, coreui_session_Slot17, coreui_session_Slot18,
    coreui_session_Slot19, coreui_session_Slot20,
};

static struct coreui_session *coreui_session_create( UINT32 flags )
{
    struct coreui_session *session;
    if (!(session = calloc( 1, sizeof(*session) ))) return NULL;
    session->lpVtbl = &coreui_session_vtable;
    session->ref = 1;
    session->flags = flags;
    return session;
}

HRESULT WINAPI CoreUICreateEx( UINT32 flags, void **out )
{
    struct coreui_session *session;

    TRACE( "flags %#x, out %p.\n", flags, out );

    if (!out) return E_POINTER;
    *out = NULL;

    if ((flags & ~7u) || ((flags & 6u) == 6u)) return E_INVALIDARG;

    if (!(session = coreui_session_create( flags ))) return E_OUTOFMEMORY;
    *out = session;
    return S_OK;
}

HRESULT WINAPI CoreUICreate( void **out )
{
    return CoreUICreateEx( 0, out );
}

HRESULT WINAPI CoreUICreateAnonymousStream( void **stream )
{
    FIXME( "stream %p stub.\n", stream );

    if (!stream) return E_POINTER;
    *stream = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIInitializeTestService( UINT32 mode, void *arg2, void *arg3 )
{
    FIXME( "mode %u, arg2 %p, arg3 %p stub.\n", mode, arg2, arg3 );

    if (mode != 1 && mode != 2 && mode != 3) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI CoreUIOpenExisting( void **out )
{
    TRACE( "out %p.\n", out );

    if (!out) return E_POINTER;
    *out = NULL;
    return S_OK;
}

HRESULT WINAPI CoreUIRouteToTestRegistrar( void *arg1, const GUID *guid )
{
    FIXME( "arg1 %p, guid %s stub.\n", arg1, debugstr_guid(guid) );
    return S_OK;
}

HRESULT WINAPI CoreUIUninitializeTestService( void )
{
    TRACE( "().\n" );
    return S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    FIXME( "rclsid %s, riid %s, ppv %p.\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

void WINAPI ServiceMain( DWORD argc, WCHAR **argv )
{
    FIXME( "argc %lu, argv %p stub.\n", argc, argv );
}

void WINAPI SvchostPushServiceGlobals( void *globals )
{
    TRACE( "globals %p.\n", globals );
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        coremessaging_hinst = hinst;
        dq_tls_index = TlsAlloc();
        if (dq_tls_index == TLS_OUT_OF_INDEXES) return FALSE;
        break;
    case DLL_THREAD_DETACH:
        if (dq_tls_index != TLS_OUT_OF_INDEXES)
        {
            struct dispatcher_queue *queue;
            DWORD tid = GetCurrentThreadId();

            TlsSetValue( dq_tls_index, NULL );
            while ((queue = dq_lookup_by_tid( tid )))
            {
                BOOL was_tls_owned = FALSE;

                EnterCriticalSection( &queue->cs );
                was_tls_owned = queue->tls_owned;
                queue->tls_owned = FALSE;
                queue->hwnd = NULL;
                queue->state = DQ_STATE_SHUTDOWN_COMPLETED;
                LeaveCriticalSection( &queue->cs );

                dq_registry_mark_shutdown( queue, TRUE );

                if (was_tls_owned)
                    IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
                IDispatcherQueue_Release( &queue->IDispatcherQueue_iface );
            }
        }
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && dq_tls_index != TLS_OUT_OF_INDEXES)
        {
            TlsFree( dq_tls_index );
            dq_tls_index = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}
