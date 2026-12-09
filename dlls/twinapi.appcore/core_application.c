/* WinRT Windows.ApplicationModel.Core.CoreApplication implementation
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

#define TWINAPI_ASYNC_CLOSED ((AsyncStatus)4)

static DWORD core_view_tls_index = TLS_OUT_OF_INDEXES;
static LONG next_twinapi_async_id = 0;

BOOL core_application_tls_init( void )
{
    core_view_tls_index = TlsAlloc();
    return core_view_tls_index != TLS_OUT_OF_INDEXES;
}

void core_application_tls_free( void )
{
    if (core_view_tls_index != TLS_OUT_OF_INDEXES)
    {
        TlsFree( core_view_tls_index );
        core_view_tls_index = TLS_OUT_OF_INDEXES;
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
 * Completed IAsyncOperation<boolean> / IAsyncAction helpers
 * ========================================================================= */

struct completed_async
{
    IAsyncOperation_boolean IAsyncOperation_boolean_iface;
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    BOOL is_bool;
    boolean bool_val;
    HRESULT hr_val;
    AsyncStatus status;
    UINT32 id;
    LONG handler_set;
};

static inline struct completed_async *impl_from_ca_bool( IAsyncOperation_boolean *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async, IAsyncOperation_boolean_iface );
}

static inline struct completed_async *impl_from_ca_act( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async, IAsyncAction_iface );
}

static inline struct completed_async *impl_from_ca_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct completed_async, IAsyncInfo_iface );
}

static HRESULT ca_qi( struct completed_async *impl, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = impl->is_bool ? (void *)&impl->IAsyncOperation_boolean_iface : (void *)&impl->IAsyncAction_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (impl->is_bool && IsEqualGUID( iid, &IID_IAsyncOperation_boolean ))
    {
        *out = &impl->IAsyncOperation_boolean_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (!impl->is_bool && IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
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

static ULONG ca_release( struct completed_async *impl )
{
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI ca_bool_QueryInterface( IAsyncOperation_boolean *iface, REFIID iid, void **out )
{
    return ca_qi( impl_from_ca_bool( iface ), iid, out );
}
static ULONG WINAPI ca_bool_AddRef( IAsyncOperation_boolean *iface )
{
    return InterlockedIncrement( &impl_from_ca_bool( iface )->ref );
}
static ULONG WINAPI ca_bool_Release( IAsyncOperation_boolean *iface )
{
    return ca_release( impl_from_ca_bool( iface ) );
}
static HRESULT WINAPI ca_bool_GetIids( IAsyncOperation_boolean *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}
static HRESULT WINAPI ca_bool_GetRuntimeClassName( IAsyncOperation_boolean *iface, HSTRING *name )
{
    return create_class_name( L"Windows.Foundation.IAsyncOperation`1<Boolean>", name );
}
static HRESULT WINAPI ca_bool_GetTrustLevel( IAsyncOperation_boolean *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ca_bool_put_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean *handler )
{
    struct completed_async *impl = impl_from_ca_bool( iface );
    if (impl->status == TWINAPI_ASYNC_CLOSED) return E_ILLEGAL_METHOD_CALL;
    if (InterlockedCompareExchange( &impl->handler_set, 1, 0 ) != 0)
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    if (handler)
    {
        IAsyncOperation_boolean_AddRef( iface );
        IAsyncOperationCompletedHandler_boolean_AddRef( handler );
        IAsyncOperationCompletedHandler_boolean_Invoke( handler, iface, impl->status );
        IAsyncOperationCompletedHandler_boolean_Release( handler );
        IAsyncOperation_boolean_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI ca_bool_get_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean **handler )
{
    if (!handler) return E_POINTER;
    *handler = NULL;
    return impl_from_ca_bool( iface )->status == TWINAPI_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ca_bool_GetResults( IAsyncOperation_boolean *iface, boolean *results )
{
    struct completed_async *impl = impl_from_ca_bool( iface );
    if (!results) return E_POINTER;
    if (impl->status == TWINAPI_ASYNC_CLOSED) return E_ILLEGAL_METHOD_CALL;
    *results = impl->bool_val;
    return impl->hr_val;
}

static const struct IAsyncOperation_booleanVtbl ca_bool_vtbl =
{
    ca_bool_QueryInterface, ca_bool_AddRef, ca_bool_Release,
    ca_bool_GetIids, ca_bool_GetRuntimeClassName, ca_bool_GetTrustLevel,
    ca_bool_put_Completed, ca_bool_get_Completed, ca_bool_GetResults,
};

static HRESULT WINAPI ca_act_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    return ca_qi( impl_from_ca_act( iface ), iid, out );
}
static ULONG WINAPI ca_act_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &impl_from_ca_act( iface )->ref );
}
static ULONG WINAPI ca_act_Release( IAsyncAction *iface )
{
    return ca_release( impl_from_ca_act( iface ) );
}
static HRESULT WINAPI ca_act_GetIids( IAsyncAction *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}
static HRESULT WINAPI ca_act_GetRuntimeClassName( IAsyncAction *iface, HSTRING *name )
{
    return create_class_name( L"Windows.Foundation.IAsyncAction", name );
}
static HRESULT WINAPI ca_act_GetTrustLevel( IAsyncAction *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ca_act_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct completed_async *impl = impl_from_ca_act( iface );
    if (impl->status == TWINAPI_ASYNC_CLOSED) return E_ILLEGAL_METHOD_CALL;
    if (InterlockedCompareExchange( &impl->handler_set, 1, 0 ) != 0)
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    if (handler)
    {
        IAsyncAction_AddRef( iface );
        IAsyncActionCompletedHandler_AddRef( handler );
        IAsyncActionCompletedHandler_Invoke( handler, iface, impl->status );
        IAsyncActionCompletedHandler_Release( handler );
        IAsyncAction_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI ca_act_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    if (!handler) return E_POINTER;
    *handler = NULL;
    return impl_from_ca_act( iface )->status == TWINAPI_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ca_act_GetResults( IAsyncAction *iface )
{
    struct completed_async *impl = impl_from_ca_act( iface );
    if (impl->status == TWINAPI_ASYNC_CLOSED) return E_ILLEGAL_METHOD_CALL;
    return impl->hr_val;
}

static const struct IAsyncActionVtbl ca_act_vtbl =
{
    ca_act_QueryInterface, ca_act_AddRef, ca_act_Release,
    ca_act_GetIids, ca_act_GetRuntimeClassName, ca_act_GetTrustLevel,
    ca_act_put_Completed, ca_act_get_Completed, ca_act_GetResults,
};

static HRESULT WINAPI ca_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return ca_qi( impl_from_ca_info( iface ), iid, out );
}
static ULONG WINAPI ca_info_AddRef( IAsyncInfo *iface )
{
    return InterlockedIncrement( &impl_from_ca_info( iface )->ref );
}
static ULONG WINAPI ca_info_Release( IAsyncInfo *iface )
{
    return ca_release( impl_from_ca_info( iface ) );
}
static HRESULT WINAPI ca_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **iids )
{
    struct completed_async *impl = impl_from_ca_info( iface );
    return impl->is_bool ? ca_bool_GetIids( &impl->IAsyncOperation_boolean_iface, c, iids )
                         : ca_act_GetIids( &impl->IAsyncAction_iface, c, iids );
}
static HRESULT WINAPI ca_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    struct completed_async *impl = impl_from_ca_info( iface );
    return impl->is_bool ? ca_bool_GetRuntimeClassName( &impl->IAsyncOperation_boolean_iface, name )
                         : ca_act_GetRuntimeClassName( &impl->IAsyncAction_iface, name );
}
static HRESULT WINAPI ca_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ca_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct completed_async *impl = impl_from_ca_info( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return impl->status == TWINAPI_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ca_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct completed_async *impl = impl_from_ca_info( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return impl->status == TWINAPI_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ca_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct completed_async *impl = impl_from_ca_info( iface );
    if (!code) return E_POINTER;
    if (impl->status == TWINAPI_ASYNC_CLOSED) { *code = E_ILLEGAL_METHOD_CALL; return E_ILLEGAL_METHOD_CALL; }
    *code = impl->hr_val;
    return S_OK;
}
static HRESULT WINAPI ca_info_Cancel( IAsyncInfo *iface )
{
    return impl_from_ca_info( iface )->status == TWINAPI_ASYNC_CLOSED ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI ca_info_Close( IAsyncInfo *iface )
{
    impl_from_ca_info( iface )->status = TWINAPI_ASYNC_CLOSED;
    return S_OK;
}

static const struct IAsyncInfoVtbl ca_info_vtbl =
{
    ca_info_QueryInterface, ca_info_AddRef, ca_info_Release,
    ca_info_GetIids, ca_info_GetRuntimeClassName, ca_info_GetTrustLevel,
    ca_info_get_Id, ca_info_get_Status, ca_info_get_ErrorCode, ca_info_Cancel, ca_info_Close,
};

HRESULT twinapi_create_completed_async_bool( boolean value, IAsyncOperation_boolean **out )
{
    struct completed_async *impl;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_boolean_iface.lpVtbl = &ca_bool_vtbl;
    impl->IAsyncAction_iface.lpVtbl = &ca_act_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ca_info_vtbl;
    impl->ref = 1;
    impl->is_bool = TRUE;
    impl->bool_val = value;
    impl->hr_val = S_OK;
    impl->status = Completed;
    impl->id = (UINT32)InterlockedIncrement( &next_twinapi_async_id );
    *out = &impl->IAsyncOperation_boolean_iface;
    return S_OK;
}

HRESULT twinapi_create_completed_async_action( HRESULT hr_result, IAsyncAction **out )
{
    struct completed_async *impl;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_boolean_iface.lpVtbl = &ca_bool_vtbl;
    impl->IAsyncAction_iface.lpVtbl = &ca_act_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ca_info_vtbl;
    impl->ref = 1;
    impl->is_bool = FALSE;
    impl->hr_val = hr_result;
    impl->status = FAILED(hr_result) ? Error : Completed;
    impl->id = (UINT32)InterlockedIncrement( &next_twinapi_async_id );
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* =========================================================================
 * Event list helper
 * ========================================================================= */

struct ca_event_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

static HRESULT ca_add_event( CRITICAL_SECTION *cs, struct list *head, INT64 *next_tok,
                             IUnknown *handler, EventRegistrationToken *token )
{
    struct ca_event_entry *entry;

    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;
    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    IUnknown_AddRef( handler );

    EnterCriticalSection( cs );
    entry->token.value = ++(*next_tok);
    list_add_tail( head, &entry->entry );
    *token = entry->token;
    LeaveCriticalSection( cs );
    return S_OK;
}

static HRESULT ca_remove_event( CRITICAL_SECTION *cs, struct list *head, EventRegistrationToken token )
{
    struct ca_event_entry *entry;
    IUnknown *removed = NULL;

    EnterCriticalSection( cs );
    LIST_FOR_EACH_ENTRY( entry, head, struct ca_event_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( cs );

    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static IUnknown **ca_snapshot_events( CRITICAL_SECTION *cs, struct list *head, size_t *out_count )
{
    struct ca_event_entry *entry;
    IUnknown **arr = NULL;
    size_t count = 0, i = 0;

    EnterCriticalSection( cs );
    LIST_FOR_EACH_ENTRY( entry, head, struct ca_event_entry, entry )
        count++;
    if (count && (arr = malloc( count * sizeof(*arr) )))
    {
        LIST_FOR_EACH_ENTRY( entry, head, struct ca_event_entry, entry )
        {
            IUnknown_AddRef( entry->handler );
            arr[i++] = entry->handler;
        }
    }
    else
    {
        count = 0;
    }
    LeaveCriticalSection( cs );
    *out_count = count;
    return arr;
}

static void ca_free_event_list( struct list *head )
{
    struct ca_event_entry *entry, *next;
    LIST_FOR_EACH_ENTRY_SAFE( entry, next, head, struct ca_event_entry, entry )
    {
        list_remove( &entry->entry );
        IUnknown_Release( entry->handler );
        free( entry );
    }
}

/* =========================================================================
 * SplashScreen & LaunchActivatedEventArgs
 * ========================================================================= */

struct splash_screen
{
    ISplashScreen ISplashScreen_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    struct list dismissed_handlers;
    INT64 next_token;
};

static inline struct splash_screen *impl_from_ISplashScreen( ISplashScreen *iface )
{
    return CONTAINING_RECORD( iface, struct splash_screen, ISplashScreen_iface );
}

static HRESULT WINAPI splash_QueryInterface( ISplashScreen *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ISplashScreen ))
    {
        *out = iface;
        ISplashScreen_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI splash_AddRef( ISplashScreen *iface )
{
    return InterlockedIncrement( &impl_from_ISplashScreen( iface )->ref );
}

static ULONG WINAPI splash_Release( ISplashScreen *iface )
{
    struct splash_screen *impl = impl_from_ISplashScreen( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        ca_free_event_list( &impl->dismissed_handlers );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI splash_GetIids( ISplashScreen *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_ISplashScreen };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI splash_GetRuntimeClassName( ISplashScreen *iface, HSTRING *name )
{
    return create_class_name( L"Windows.ApplicationModel.Activation.SplashScreen", name );
}

static HRESULT WINAPI splash_GetTrustLevel( ISplashScreen *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI splash_get_ImageLocation( ISplashScreen *iface, Rect *value )
{
    if (!value) return E_POINTER;
    memset( value, 0, sizeof(*value) );
    return S_OK;
}

static HRESULT WINAPI splash_add_Dismissed( ISplashScreen *iface,
                                            ITypedEventHandler_SplashScreen_IInspectable *handler,
                                            EventRegistrationToken *cookie )
{
    struct splash_screen *impl = impl_from_ISplashScreen( iface );
    return ca_add_event( &impl->cs, &impl->dismissed_handlers, &impl->next_token, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI splash_remove_Dismissed( ISplashScreen *iface, EventRegistrationToken cookie )
{
    struct splash_screen *impl = impl_from_ISplashScreen( iface );
    return ca_remove_event( &impl->cs, &impl->dismissed_handlers, cookie );
}

static const struct ISplashScreenVtbl splash_vtbl =
{
    splash_QueryInterface, splash_AddRef, splash_Release,
    splash_GetIids, splash_GetRuntimeClassName, splash_GetTrustLevel,
    splash_get_ImageLocation, splash_add_Dismissed, splash_remove_Dismissed,
};

struct launch_args
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    ILaunchActivatedEventArgs_local ILaunchActivatedEventArgs_iface;
    LONG ref;
    ISplashScreen *splash;
    HSTRING arguments;
    HSTRING tile_id;
};

static inline struct launch_args *impl_from_IActivatedEventArgs( IActivatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct launch_args, IActivatedEventArgs_iface );
}

static HRESULT WINAPI launch_args_QueryInterface( IActivatedEventArgs *iface, REFIID iid, void **out )
{
    struct launch_args *impl = impl_from_IActivatedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivatedEventArgs ))
    {
        *out = &impl->IActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILaunchActivatedEventArgs_local ))
    {
        *out = &impl->ILaunchActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI launch_args_AddRef( IActivatedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IActivatedEventArgs( iface )->ref );
}

static ULONG WINAPI launch_args_Release( IActivatedEventArgs *iface )
{
    struct launch_args *impl = impl_from_IActivatedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->splash) ISplashScreen_Release( impl->splash );
        WindowsDeleteString( impl->arguments );
        WindowsDeleteString( impl->tile_id );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI launch_args_GetIids( IActivatedEventArgs *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IActivatedEventArgs, IID_ILaunchActivatedEventArgs_local };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI launch_args_GetRuntimeClassName( IActivatedEventArgs *iface, HSTRING *name )
{
    return create_class_name( L"Windows.ApplicationModel.Activation.LaunchActivatedEventArgs", name );
}

static HRESULT WINAPI launch_args_GetTrustLevel( IActivatedEventArgs *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI launch_args_get_Kind( IActivatedEventArgs *iface, ActivationKind *value )
{
    if (!value) return E_POINTER;
    *value = ActivationKind_Launch;
    return S_OK;
}

static HRESULT WINAPI launch_args_get_PreviousExecutionState( IActivatedEventArgs *iface,
                                                              ApplicationExecutionState *value )
{
    if (!value) return E_POINTER;
    *value = ApplicationExecutionState_NotRunning;
    return S_OK;
}

static HRESULT WINAPI launch_args_get_SplashScreen( IActivatedEventArgs *iface, ISplashScreen **value )
{
    struct launch_args *impl = impl_from_IActivatedEventArgs( iface );
    if (!value) return E_POINTER;
    *value = impl->splash;
    if (*value) ISplashScreen_AddRef( *value );
    return S_OK;
}

static const struct IActivatedEventArgsVtbl launch_args_vtbl =
{
    launch_args_QueryInterface, launch_args_AddRef, launch_args_Release,
    launch_args_GetIids, launch_args_GetRuntimeClassName, launch_args_GetTrustLevel,
    launch_args_get_Kind, launch_args_get_PreviousExecutionState, launch_args_get_SplashScreen,
};

static inline struct launch_args *impl_from_ILaunchActivatedEventArgs( ILaunchActivatedEventArgs_local *iface )
{
    return CONTAINING_RECORD( iface, struct launch_args, ILaunchActivatedEventArgs_iface );
}
static HRESULT WINAPI launch_sub_QueryInterface( ILaunchActivatedEventArgs_local *iface, REFIID iid, void **out )
{
    return launch_args_QueryInterface( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface, iid, out );
}
static ULONG WINAPI launch_sub_AddRef( ILaunchActivatedEventArgs_local *iface )
{
    return launch_args_AddRef( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface );
}
static ULONG WINAPI launch_sub_Release( ILaunchActivatedEventArgs_local *iface )
{
    return launch_args_Release( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface );
}
static HRESULT WINAPI launch_sub_GetIids( ILaunchActivatedEventArgs_local *iface, ULONG *c, IID **iids )
{
    return launch_args_GetIids( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface, c, iids );
}
static HRESULT WINAPI launch_sub_GetRuntimeClassName( ILaunchActivatedEventArgs_local *iface, HSTRING *name )
{
    return launch_args_GetRuntimeClassName( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface, name );
}
static HRESULT WINAPI launch_sub_GetTrustLevel( ILaunchActivatedEventArgs_local *iface, TrustLevel *tl )
{
    return launch_args_GetTrustLevel( &impl_from_ILaunchActivatedEventArgs( iface )->IActivatedEventArgs_iface, tl );
}
static HRESULT WINAPI launch_sub_get_Arguments( ILaunchActivatedEventArgs_local *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl_from_ILaunchActivatedEventArgs( iface )->arguments, value );
}
static HRESULT WINAPI launch_sub_get_TileId( ILaunchActivatedEventArgs_local *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl_from_ILaunchActivatedEventArgs( iface )->tile_id, value );
}

static const ILaunchActivatedEventArgs_localVtbl launch_sub_vtbl =
{
    launch_sub_QueryInterface, launch_sub_AddRef, launch_sub_Release,
    launch_sub_GetIids, launch_sub_GetRuntimeClassName, launch_sub_GetTrustLevel,
    launch_sub_get_Arguments, launch_sub_get_TileId,
};

static HRESULT create_launch_args( HSTRING tile_id, IActivatedEventArgs **out )
{
    struct splash_screen *sp;
    struct launch_args *impl;
    const WCHAR *cmdline;

    if (!(sp = calloc( 1, sizeof(*sp) ))) return E_OUTOFMEMORY;
    sp->ISplashScreen_iface.lpVtbl = &splash_vtbl;
    sp->ref = 1;
    InitializeCriticalSection( &sp->cs );
    list_init( &sp->dismissed_handlers );

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        ISplashScreen_Release( &sp->ISplashScreen_iface );
        return E_OUTOFMEMORY;
    }
    impl->IActivatedEventArgs_iface.lpVtbl = &launch_args_vtbl;
    impl->ILaunchActivatedEventArgs_iface.lpVtbl = &launch_sub_vtbl;
    impl->ref = 1;
    impl->splash = &sp->ISplashScreen_iface;
    cmdline = GetCommandLineW();
    if (cmdline) WindowsCreateString( cmdline, wcslen( cmdline ), &impl->arguments );
    if (tile_id) WindowsDuplicateString( tile_id, &impl->tile_id );

    *out = &impl->IActivatedEventArgs_iface;
    return S_OK;
}

/* =========================================================================
 * CoreApplicationViewTitleBar
 * ========================================================================= */

struct core_app_view_title_bar
{
    ICoreApplicationViewTitleBar ICoreApplicationViewTitleBar_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    boolean extend_view;
    boolean is_visible;
    DOUBLE height;
    DOUBLE left_inset;
    DOUBLE right_inset;
    struct list layout_handlers;
    struct list visible_handlers;
    INT64 next_token;
};

static inline struct core_app_view_title_bar *impl_from_ICoreApplicationViewTitleBar( ICoreApplicationViewTitleBar *iface )
{
    return CONTAINING_RECORD( iface, struct core_app_view_title_bar, ICoreApplicationViewTitleBar_iface );
}

static HRESULT WINAPI cavtb_QueryInterface( ICoreApplicationViewTitleBar *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreApplicationViewTitleBar ))
    {
        *out = iface;
        ICoreApplicationViewTitleBar_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cavtb_AddRef( ICoreApplicationViewTitleBar *iface )
{
    return InterlockedIncrement( &impl_from_ICoreApplicationViewTitleBar( iface )->ref );
}

static ULONG WINAPI cavtb_Release( ICoreApplicationViewTitleBar *iface )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        ca_free_event_list( &impl->layout_handlers );
        ca_free_event_list( &impl->visible_handlers );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI cavtb_GetIids( ICoreApplicationViewTitleBar *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_ICoreApplicationViewTitleBar };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI cavtb_GetRuntimeClassName( ICoreApplicationViewTitleBar *iface, HSTRING *name )
{
    return create_class_name( L"Windows.ApplicationModel.Core.CoreApplicationViewTitleBar", name );
}

static HRESULT WINAPI cavtb_GetTrustLevel( ICoreApplicationViewTitleBar *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cavtb_put_ExtendViewIntoTitleBar( ICoreApplicationViewTitleBar *iface, boolean value )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    IUnknown **handlers;
    size_t count = 0, i;

    EnterCriticalSection( &impl->cs );
    impl->extend_view = value ? TRUE : FALSE;
    LeaveCriticalSection( &impl->cs );

    handlers = ca_snapshot_events( &impl->cs, &impl->layout_handlers, &count );
    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *h =
            (ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *)handlers[i];
        ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable_Invoke( h, iface, NULL );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );
    return S_OK;
}

static HRESULT WINAPI cavtb_get_ExtendViewIntoTitleBar( ICoreApplicationViewTitleBar *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationViewTitleBar( iface )->extend_view;
    return S_OK;
}

static HRESULT WINAPI cavtb_get_SystemOverlayLeftInset( ICoreApplicationViewTitleBar *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationViewTitleBar( iface )->left_inset;
    return S_OK;
}

static HRESULT WINAPI cavtb_get_SystemOverlayRightInset( ICoreApplicationViewTitleBar *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationViewTitleBar( iface )->right_inset;
    return S_OK;
}

static HRESULT WINAPI cavtb_get_Height( ICoreApplicationViewTitleBar *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationViewTitleBar( iface )->height;
    return S_OK;
}

static HRESULT WINAPI cavtb_add_LayoutMetricsChanged( ICoreApplicationViewTitleBar *iface,
                                                      ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler,
                                                      EventRegistrationToken *token )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    return ca_add_event( &impl->cs, &impl->layout_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI cavtb_remove_LayoutMetricsChanged( ICoreApplicationViewTitleBar *iface,
                                                         EventRegistrationToken token )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    return ca_remove_event( &impl->cs, &impl->layout_handlers, token );
}

static HRESULT WINAPI cavtb_get_IsVisible( ICoreApplicationViewTitleBar *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationViewTitleBar( iface )->is_visible;
    return S_OK;
}

static HRESULT WINAPI cavtb_add_IsVisibleChanged( ICoreApplicationViewTitleBar *iface,
                                                  ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler,
                                                  EventRegistrationToken *token )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    return ca_add_event( &impl->cs, &impl->visible_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI cavtb_remove_IsVisibleChanged( ICoreApplicationViewTitleBar *iface,
                                                     EventRegistrationToken token )
{
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    return ca_remove_event( &impl->cs, &impl->visible_handlers, token );
}

static const struct ICoreApplicationViewTitleBarVtbl cavtb_vtbl =
{
    cavtb_QueryInterface, cavtb_AddRef, cavtb_Release,
    cavtb_GetIids, cavtb_GetRuntimeClassName, cavtb_GetTrustLevel,
    cavtb_put_ExtendViewIntoTitleBar, cavtb_get_ExtendViewIntoTitleBar,
    cavtb_get_SystemOverlayLeftInset, cavtb_get_SystemOverlayRightInset,
    cavtb_get_Height, cavtb_add_LayoutMetricsChanged, cavtb_remove_LayoutMetricsChanged,
    cavtb_get_IsVisible, cavtb_add_IsVisibleChanged, cavtb_remove_IsVisibleChanged,
};

/* =========================================================================
 * CoreApplicationView
 * ========================================================================= */

struct core_app_view
{
    ICoreApplicationView ICoreApplicationView_iface;
    ICoreApplicationView2 ICoreApplicationView2_iface;
    ICoreApplicationView3 ICoreApplicationView3_iface;
    ICoreApplicationView5 ICoreApplicationView5_iface;
    ICoreApplicationView6 ICoreApplicationView6_iface;
    LONG ref;

    struct list global_entry;
    CRITICAL_SECTION cs;
    ICoreWindow *core_window;
    IDispatcherQueue *dispatcher_queue;
    ICoreApplicationViewTitleBar *title_bar;
    IPropertySet *properties;
    boolean is_main;
    struct list activated_handlers;
    struct list hosted_closing_handlers;
    INT64 next_token;
};

static inline struct core_app_view *impl_from_ICoreApplicationView( ICoreApplicationView *iface )
{
    return CONTAINING_RECORD( iface, struct core_app_view, ICoreApplicationView_iface );
}

static HRESULT WINAPI cav_QueryInterface( ICoreApplicationView *iface, REFIID iid, void **out )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICoreApplicationView ))
    {
        *out = &impl->ICoreApplicationView_iface;
        ICoreApplicationView_AddRef( &impl->ICoreApplicationView_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationView2 ))
    {
        *out = &impl->ICoreApplicationView2_iface;
        ICoreApplicationView2_AddRef( &impl->ICoreApplicationView2_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationView3 ))
    {
        *out = &impl->ICoreApplicationView3_iface;
        ICoreApplicationView3_AddRef( &impl->ICoreApplicationView3_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationView5 ))
    {
        *out = &impl->ICoreApplicationView5_iface;
        ICoreApplicationView5_AddRef( &impl->ICoreApplicationView5_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationView6 ))
    {
        *out = &impl->ICoreApplicationView6_iface;
        ICoreApplicationView6_AddRef( &impl->ICoreApplicationView6_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cav_AddRef( ICoreApplicationView *iface )
{
    return InterlockedIncrement( &impl_from_ICoreApplicationView( iface )->ref );
}

static ULONG WINAPI cav_Release( ICoreApplicationView *iface )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->core_window) ICoreWindow_Release( impl->core_window );
        if (impl->dispatcher_queue) IDispatcherQueue_Release( impl->dispatcher_queue );
        if (impl->title_bar) ICoreApplicationViewTitleBar_Release( impl->title_bar );
        if (impl->properties) IPropertySet_Release( impl->properties );
        ca_free_event_list( &impl->activated_handlers );
        ca_free_event_list( &impl->hosted_closing_handlers );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI cav_GetIids( ICoreApplicationView *iface, ULONG *c, IID **iids )
{
    const IID supported[] =
    {
        IID_ICoreApplicationView, IID_ICoreApplicationView2, IID_ICoreApplicationView3,
        IID_ICoreApplicationView5, IID_ICoreApplicationView6
    };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI cav_GetRuntimeClassName( ICoreApplicationView *iface, HSTRING *name )
{
    return create_class_name( L"Windows.ApplicationModel.Core.CoreApplicationView", name );
}

static HRESULT WINAPI cav_GetTrustLevel( ICoreApplicationView *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cav_get_CoreWindow( ICoreApplicationView *iface, ICoreWindow **value )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView( iface );
    if (!value) return E_POINTER;
    *value = impl->core_window;
    if (*value) ICoreWindow_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI cav_add_Activated( ICoreApplicationView *iface,
                                         ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *handler,
                                         EventRegistrationToken *token )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView( iface );
    return ca_add_event( &impl->cs, &impl->activated_handlers, &impl->next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI cav_remove_Activated( ICoreApplicationView *iface, EventRegistrationToken token )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView( iface );
    return ca_remove_event( &impl->cs, &impl->activated_handlers, token );
}

static HRESULT WINAPI cav_get_IsMain( ICoreApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_ICoreApplicationView( iface )->is_main;
    return S_OK;
}

static HRESULT WINAPI cav_get_IsHosted( ICoreApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const struct ICoreApplicationViewVtbl cav_vtbl =
{
    cav_QueryInterface, cav_AddRef, cav_Release,
    cav_GetIids, cav_GetRuntimeClassName, cav_GetTrustLevel,
    cav_get_CoreWindow, cav_add_Activated, cav_remove_Activated, cav_get_IsMain, cav_get_IsHosted,
};

DEFINE_IINSPECTABLE( cav2, ICoreApplicationView2, struct core_app_view, ICoreApplicationView_iface )
static HRESULT WINAPI cav2_get_Dispatcher( ICoreApplicationView2 *iface, ICoreDispatcher **value )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView2( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (!impl->core_window) return S_OK;
    return ICoreWindow_get_Dispatcher( impl->core_window, value );
}
static const struct ICoreApplicationView2Vtbl cav2_vtbl =
{
    cav2_QueryInterface, cav2_AddRef, cav2_Release,
    cav2_GetIids, cav2_GetRuntimeClassName, cav2_GetTrustLevel,
    cav2_get_Dispatcher,
};

DEFINE_IINSPECTABLE( cav3, ICoreApplicationView3, struct core_app_view, ICoreApplicationView_iface )
static HRESULT WINAPI cav3_get_IsComponent( ICoreApplicationView3 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI cav3_get_TitleBar( ICoreApplicationView3 *iface, ICoreApplicationViewTitleBar **value )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView3( iface );
    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &impl->cs );
    if (!impl->title_bar)
    {
        struct core_app_view_title_bar *tb = calloc( 1, sizeof(*tb) );
        if (tb)
        {
            tb->ICoreApplicationViewTitleBar_iface.lpVtbl = &cavtb_vtbl;
            tb->ref = 1;
            tb->is_visible = TRUE;
            tb->height = 32.0;
            tb->left_inset = 0.0;
            tb->right_inset = 138.0;
            InitializeCriticalSection( &tb->cs );
            list_init( &tb->layout_handlers );
            list_init( &tb->visible_handlers );
            impl->title_bar = &tb->ICoreApplicationViewTitleBar_iface;
        }
    }
    if (impl->title_bar)
    {
        *value = impl->title_bar;
        ICoreApplicationViewTitleBar_AddRef( *value );
    }
    LeaveCriticalSection( &impl->cs );
    return *value ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI cav3_add_HostedViewClosing(
    ICoreApplicationView3 *iface,
    ITypedEventHandler_CoreApplicationView_HostedViewClosingEventArgs *handler,
    EventRegistrationToken *token )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView3( iface );
    return ca_add_event( &impl->cs, &impl->hosted_closing_handlers, &impl->next_token, (IUnknown *)handler, token );
}
static HRESULT WINAPI cav3_remove_HostedViewClosing( ICoreApplicationView3 *iface, EventRegistrationToken token )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView3( iface );
    return ca_remove_event( &impl->cs, &impl->hosted_closing_handlers, token );
}
static const struct ICoreApplicationView3Vtbl cav3_vtbl =
{
    cav3_QueryInterface, cav3_AddRef, cav3_Release,
    cav3_GetIids, cav3_GetRuntimeClassName, cav3_GetTrustLevel,
    cav3_get_IsComponent, cav3_get_TitleBar, cav3_add_HostedViewClosing, cav3_remove_HostedViewClosing,
};

DEFINE_IINSPECTABLE( cav5, ICoreApplicationView5, struct core_app_view, ICoreApplicationView_iface )
static HRESULT WINAPI cav5_get_Properties( ICoreApplicationView5 *iface, IPropertySet **value )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView5( iface );
    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &impl->cs );
    if (!impl->properties)
    {
        IInspectable *insp = NULL;
        HSTRING name;
        HRESULT hr;

        LeaveCriticalSection( &impl->cs );
        hr = WindowsCreateString( RuntimeClass_Windows_Foundation_Collections_PropertySet,
                                  wcslen( RuntimeClass_Windows_Foundation_Collections_PropertySet ), &name );
        if (SUCCEEDED(hr))
        {
            hr = RoActivateInstance( name, &insp );
            WindowsDeleteString( name );
        }
        if (FAILED(hr)) return hr;

        EnterCriticalSection( &impl->cs );
        if (!impl->properties)
            IInspectable_QueryInterface( insp, &IID_IPropertySet, (void **)&impl->properties );
        IInspectable_Release( insp );
    }
    if (impl->properties)
    {
        *value = impl->properties;
        IPropertySet_AddRef( *value );
    }
    LeaveCriticalSection( &impl->cs );
    return *value ? S_OK : E_FAIL;
}
static const struct ICoreApplicationView5Vtbl cav5_vtbl =
{
    cav5_QueryInterface, cav5_AddRef, cav5_Release,
    cav5_GetIids, cav5_GetRuntimeClassName, cav5_GetTrustLevel,
    cav5_get_Properties,
};

DEFINE_IINSPECTABLE( cav6, ICoreApplicationView6, struct core_app_view, ICoreApplicationView_iface )
static HRESULT WINAPI cav6_get_DispatcherQueue( ICoreApplicationView6 *iface, IDispatcherQueue **value )
{
    struct core_app_view *impl = impl_from_ICoreApplicationView6( iface );
    if (!value) return E_POINTER;
    *value = impl->dispatcher_queue;
    if (*value) IDispatcherQueue_AddRef( *value );
    return S_OK;
}
static const struct ICoreApplicationView6Vtbl cav6_vtbl =
{
    cav6_QueryInterface, cav6_AddRef, cav6_Release,
    cav6_GetIids, cav6_GetRuntimeClassName, cav6_GetTrustLevel,
    cav6_get_DispatcherQueue,
};

/* =========================================================================
 * IVectorView<CoreApplicationView *>
 * ========================================================================= */

struct views_vector
{
    IVectorView_CoreApplicationView IVectorView_iface;
    LONG ref;
    UINT32 count;
    ICoreApplicationView **items;
};

static inline struct views_vector *impl_from_views_vec( IVectorView_CoreApplicationView *iface )
{
    return CONTAINING_RECORD( iface, struct views_vector, IVectorView_iface );
}

static HRESULT WINAPI views_vec_QueryInterface( IVectorView_CoreApplicationView *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_CoreApplicationView ))
    {
        *out = iface;
        IVectorView_CoreApplicationView_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI views_vec_AddRef( IVectorView_CoreApplicationView *iface )
{
    return InterlockedIncrement( &impl_from_views_vec( iface )->ref );
}

static ULONG WINAPI views_vec_Release( IVectorView_CoreApplicationView *iface )
{
    struct views_vector *impl = impl_from_views_vec( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) ICoreApplicationView_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI views_vec_GetIids( IVectorView_CoreApplicationView *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IVectorView_CoreApplicationView };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI views_vec_GetRuntimeClassName( IVectorView_CoreApplicationView *iface, HSTRING *name )
{
    return create_class_name( L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Core.CoreApplicationView>", name );
}

static HRESULT WINAPI views_vec_GetTrustLevel( IVectorView_CoreApplicationView *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI views_vec_GetAt( IVectorView_CoreApplicationView *iface, UINT32 index, ICoreApplicationView **out )
{
    struct views_vector *impl = impl_from_views_vec( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *out = impl->items[index];
    ICoreApplicationView_AddRef( *out );
    return S_OK;
}

static HRESULT WINAPI views_vec_get_Size( IVectorView_CoreApplicationView *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = impl_from_views_vec( iface )->count;
    return S_OK;
}

static HRESULT WINAPI views_vec_IndexOf( IVectorView_CoreApplicationView *iface, ICoreApplicationView *val,
                                         UINT32 *index, boolean *found )
{
    struct views_vector *impl = impl_from_views_vec( iface );
    UINT32 i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == val)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI views_vec_GetMany( IVectorView_CoreApplicationView *iface, UINT32 start,
                                         UINT32 items_size, ICoreApplicationView **items, UINT32 *actual )
{
    struct views_vector *impl = impl_from_views_vec( iface );
    UINT32 n = 0;

    if (!actual || (items_size && !items)) return E_POINTER;
    *actual = 0;
    if (start >= impl->count) return S_OK;
    while (n < items_size && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        ICoreApplicationView_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IVectorView_CoreApplicationViewVtbl views_vec_vtbl =
{
    views_vec_QueryInterface, views_vec_AddRef, views_vec_Release,
    views_vec_GetIids, views_vec_GetRuntimeClassName, views_vec_GetTrustLevel,
    views_vec_GetAt, views_vec_get_Size, views_vec_IndexOf, views_vec_GetMany,
};

/* =========================================================================
 * CoreApplication Singleton State & Package Metadata Helpers
 * ========================================================================= */

static CRITICAL_SECTION coreapp_cs;
static CRITICAL_SECTION_DEBUG coreapp_cs_debug =
{
    0, 0, &coreapp_cs,
    { &coreapp_cs_debug.ProcessLocksList, &coreapp_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": coreapp_cs") }
};
static CRITICAL_SECTION coreapp_cs = { &coreapp_cs_debug, -1, 0, 0, 0, 0 };

static struct list coreapp_views = LIST_INIT( coreapp_views );
static struct core_app_view *coreapp_main_view = NULL;
static IPropertySet *coreapp_properties = NULL;
static LONG coreapp_running = 0;
static LONG coreapp_use_count = 0;
static BOOL coreapp_exiting_fired = FALSE;

static struct list evt_suspending = LIST_INIT( evt_suspending );
static struct list evt_resuming = LIST_INIT( evt_resuming );
static struct list evt_exiting = LIST_INIT( evt_exiting );
static struct list evt_unhandled = LIST_INIT( evt_unhandled );
static struct list evt_bg_activated = LIST_INIT( evt_bg_activated );
static struct list evt_leaving_bg = LIST_INIT( evt_leaving_bg );
static struct list evt_entered_bg = LIST_INIT( evt_entered_bg );
static INT64 coreapp_next_token = 0;

typedef LONG (WINAPI *pGetCurrentApplicationUserModelId)( UINT32 *length, PWSTR aumid );
typedef LONG (WINAPI *pGetCurrentPackagePath)( UINT32 *length, PWSTR path );

static HRESULT query_app_praid( HSTRING *out )
{
    HMODULE kb = GetModuleHandleW( L"kernelbase.dll" );
    pGetCurrentApplicationUserModelId fn;
    WCHAR aumid[256];
    UINT32 len = ARRAY_SIZE(aumid);

    *out = NULL;
    if (kb && (fn = (pGetCurrentApplicationUserModelId)GetProcAddress( kb, "GetCurrentApplicationUserModelId" )))
    {
        if (fn( &len, aumid ) == ERROR_SUCCESS)
        {
            const WCHAR *bang = wcschr( aumid, '!' );
            if (bang && bang[1])
                return WindowsCreateString( bang + 1, wcslen( bang + 1 ), out );
        }
    }
    return WindowsCreateString( L"", 0, out );
}

static HRESULT query_manifest_entry_point( HSTRING *out )
{
    HMODULE kb = GetModuleHandleW( L"kernelbase.dll" );
    pGetCurrentPackagePath fn;
    WCHAR path[MAX_PATH + 32];
    UINT32 len = MAX_PATH;
    HANDLE file;
    DWORD size, read = 0;
    char *buf;
    const char *p, *q;

    *out = NULL;
    if (!kb || !(fn = (pGetCurrentPackagePath)GetProcAddress( kb, "GetCurrentPackagePath" )))
        return WindowsCreateString( L"", 0, out );

    if (fn( &len, path ) != ERROR_SUCCESS || len == 0 || len >= MAX_PATH)
        return WindowsCreateString( L"", 0, out );

    wcscat( path, L"\\AppxManifest.xml" );
    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (file == INVALID_HANDLE_VALUE)
        return WindowsCreateString( L"", 0, out );

    size = GetFileSize( file, NULL );
    if (size == INVALID_FILE_SIZE || size > 1024 * 1024 || !(buf = malloc( size + 1 )))
    {
        CloseHandle( file );
        return WindowsCreateString( L"", 0, out );
    }

    if (ReadFile( file, buf, size, &read, NULL ))
    {
        buf[read] = 0;
        if ((p = strstr( buf, "EntryPoint=\"" )))
        {
            p += strlen( "EntryPoint=\"" );
            if ((q = strchr( p, '"' )) && q > p)
            {
                int wlen = MultiByteToWideChar( CP_UTF8, 0, p, (int)(q - p), NULL, 0 );
                WCHAR *wbuf = wlen > 0 ? malloc( (wlen + 1) * sizeof(WCHAR) ) : NULL;
                if (wbuf)
                {
                    MultiByteToWideChar( CP_UTF8, 0, p, (int)(q - p), wbuf, wlen );
                    wbuf[wlen] = 0;
                    WindowsCreateString( wbuf, wlen, out );
                    free( wbuf );
                }
            }
        }
    }
    free( buf );
    CloseHandle( file );
    if (!*out) return WindowsCreateString( L"", 0, out );
    return S_OK;
}

static void coreapp_fire_exiting_once( void )
{
    IUnknown **handlers;
    size_t count = 0, i;

    EnterCriticalSection( &coreapp_cs );
    if (coreapp_exiting_fired)
    {
        LeaveCriticalSection( &coreapp_cs );
        return;
    }
    coreapp_exiting_fired = TRUE;
    LeaveCriticalSection( &coreapp_cs );

    handlers = ca_snapshot_events( &coreapp_cs, &evt_exiting, &count );
    for (i = 0; i < count; i++)
    {
        IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)handlers[i];
        IEventHandler_IInspectable_Invoke( h, NULL, NULL );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );
}

/* =========================================================================
 * CoreApplication Factory & Static Interfaces
 * ========================================================================= */

struct factory
{
    IActivationFactory IActivationFactory_iface;
    ICoreApplication ICoreApplication_iface;
    ICoreApplication2 ICoreApplication2_iface;
    ICoreApplication3 ICoreApplication3_iface;
    ICoreApplicationExit ICoreApplicationExit_iface;
    ICoreApplicationUnhandledError ICoreApplicationUnhandledError_iface;
    ICoreApplicationUseCount ICoreApplicationUseCount_iface;
    ICoreImmersiveApplication ICoreImmersiveApplication_iface;
    ICoreImmersiveApplication2 ICoreImmersiveApplication2_iface;
    ICoreImmersiveApplication3 ICoreImmersiveApplication3_iface;
    LONG ref;
};

static inline struct factory *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct factory, IActivationFactory_iface );
}

static HRESULT WINAPI activation_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct factory *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplication ))
    {
        ICoreApplication_AddRef( &impl->ICoreApplication_iface );
        *out = &impl->ICoreApplication_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplication2 ))
    {
        ICoreApplication2_AddRef( &impl->ICoreApplication2_iface );
        *out = &impl->ICoreApplication2_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplication3 ))
    {
        ICoreApplication3_AddRef( &impl->ICoreApplication3_iface );
        *out = &impl->ICoreApplication3_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationExit ))
    {
        ICoreApplicationExit_AddRef( &impl->ICoreApplicationExit_iface );
        *out = &impl->ICoreApplicationExit_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationUnhandledError ))
    {
        ICoreApplicationUnhandledError_AddRef( &impl->ICoreApplicationUnhandledError_iface );
        *out = &impl->ICoreApplicationUnhandledError_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreApplicationUseCount ))
    {
        ICoreApplicationUseCount_AddRef( &impl->ICoreApplicationUseCount_iface );
        *out = &impl->ICoreApplicationUseCount_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreImmersiveApplication ))
    {
        ICoreImmersiveApplication_AddRef( &impl->ICoreImmersiveApplication_iface );
        *out = &impl->ICoreImmersiveApplication_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreImmersiveApplication2 ))
    {
        ICoreImmersiveApplication2_AddRef( &impl->ICoreImmersiveApplication2_iface );
        *out = &impl->ICoreImmersiveApplication2_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreImmersiveApplication3 ))
    {
        ICoreImmersiveApplication3_AddRef( &impl->ICoreImmersiveApplication3_iface );
        *out = &impl->ICoreImmersiveApplication3_iface;
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI activation_factory_Release( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI activation_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivationFactory, IID_ICoreApplication, IID_ICoreApplication2, IID_ICoreApplication3,
        IID_ICoreApplicationExit, IID_ICoreApplicationUnhandledError, IID_ICoreApplicationUseCount,
        IID_ICoreImmersiveApplication, IID_ICoreImmersiveApplication2, IID_ICoreImmersiveApplication3,
    };
    return copy_iids( supported, ARRAY_SIZE(supported), iid_count, iids );
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return create_class_name( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication, class_name );
}

static HRESULT WINAPI activation_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI activation_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    activation_factory_QueryInterface,
    activation_factory_AddRef,
    activation_factory_Release,
    activation_factory_GetIids,
    activation_factory_GetRuntimeClassName,
    activation_factory_GetTrustLevel,
    activation_factory_ActivateInstance,
};

/* ICoreApplication */
DEFINE_IINSPECTABLE( core_app, ICoreApplication, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app_get_Id( ICoreApplication *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return query_app_praid( value );
}

static HRESULT WINAPI core_app_add_Suspending( ICoreApplication *iface,
                                               IEventHandler_SuspendingEventArgs *handler,
                                               EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_suspending, &coreapp_next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI core_app_remove_Suspending( ICoreApplication *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_suspending, token );
}

static HRESULT WINAPI core_app_add_Resuming( ICoreApplication *iface,
                                             IEventHandler_IInspectable *handler,
                                             EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_resuming, &coreapp_next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI core_app_remove_Resuming( ICoreApplication *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_resuming, token );
}

static HRESULT WINAPI core_app_get_Properties( ICoreApplication *iface, IPropertySet **value )
{
    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &coreapp_cs );
    if (!coreapp_properties)
    {
        IInspectable *insp = NULL;
        HSTRING name;
        HRESULT hr;

        LeaveCriticalSection( &coreapp_cs );
        hr = WindowsCreateString( RuntimeClass_Windows_Foundation_Collections_PropertySet,
                                  wcslen( RuntimeClass_Windows_Foundation_Collections_PropertySet ), &name );
        if (SUCCEEDED(hr))
        {
            hr = RoActivateInstance( name, &insp );
            WindowsDeleteString( name );
        }
        if (FAILED(hr)) return hr;

        EnterCriticalSection( &coreapp_cs );
        if (!coreapp_properties)
            IInspectable_QueryInterface( insp, &IID_IPropertySet, (void **)&coreapp_properties );
        IInspectable_Release( insp );
    }
    if (coreapp_properties)
    {
        *value = coreapp_properties;
        IPropertySet_AddRef( *value );
    }
    LeaveCriticalSection( &coreapp_cs );
    return *value ? S_OK : E_FAIL;
}

static HRESULT WINAPI core_app_GetCurrentView( ICoreApplication *iface, ICoreApplicationView **value )
{
    struct core_app_view *view;

    if (!value) return E_POINTER;
    *value = NULL;

    view = TlsGetValue( core_view_tls_index );
    if (!view) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    *value = &view->ICoreApplicationView_iface;
    ICoreApplicationView_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI core_app_Run( ICoreApplication *iface, IFrameworkViewSource *view_source )
{
    IWineCoreWindowFactory *cw_factory = NULL;
    IFrameworkView *framework_view = NULL;
    ICoreWindow *cw = NULL;
    IDispatcherQueue *dq = NULL;
    struct core_app_view *view = NULL;
    ApplicationViewWindowingMode launch_mode = ApplicationViewWindowingMode_Auto;
    Size launch_size = { 0.0f, 0.0f };
    INT32 init_w = 1024, init_h = 768;
    BOOL ro_initialized_here = FALSE;
    HSTRING cw_class = NULL, entry_point = NULL, praid = NULL;
    HRESULT hr, ro_hr;

    TRACE( "iface %p, view_source %p.\n", iface, view_source );

    if (!view_source) return E_INVALIDARG;
    if (InterlockedCompareExchange( &coreapp_running, 1, 0 ) != 0) return E_ILLEGAL_METHOD_CALL;

    EnterCriticalSection( &coreapp_cs );
    coreapp_exiting_fired = FALSE;
    LeaveCriticalSection( &coreapp_cs );

    ro_hr = RoInitialize( RO_INIT_SINGLETHREADED );
    if (SUCCEEDED(ro_hr)) ro_initialized_here = TRUE;

    CreateDispatcherQueueForCurrentThread( &dq );

    application_view_get_launch_prefs( &launch_mode, &launch_size );
    if (launch_mode == ApplicationViewWindowingMode_PreferredLaunchViewSize &&
        launch_size.Width > 0.0f && launch_size.Height > 0.0f)
    {
        init_w = (INT32)(launch_size.Width + 0.5f);
        init_h = (INT32)(launch_size.Height + 0.5f);
    }

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &cw_class );
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory( cw_class, &IID_IWineCoreWindowFactory, (void **)&cw_factory );
        WindowsDeleteString( cw_class );
    }
    if (FAILED(hr)) goto cleanup;

    hr = cw_factory->lpVtbl->CreateForCurrentThread( cw_factory, init_w, init_h, &cw );
    cw_factory->lpVtbl->Release( cw_factory );
    cw_factory = NULL;
    if (FAILED(hr)) goto cleanup;

    /* Ensure ApplicationView is attached to the CoreWindow HWND so WM_CLOSE fires Consolidated. */
    {
        IApplicationViewStatics2 *av_s2 = NULL;
        IApplicationView *av = NULL;
        if (SUCCEEDED(IActivationFactory_QueryInterface( application_view_factory,
                                                         &IID_IApplicationViewStatics2, (void **)&av_s2 )))
        {
            if (SUCCEEDED(IApplicationViewStatics2_GetForCurrentView( av_s2, &av )) && av)
                IApplicationView_Release( av );
            IApplicationViewStatics2_Release( av_s2 );
        }
    }

    if (!(view = calloc( 1, sizeof(*view) )))
    {
        hr = E_OUTOFMEMORY;
        goto cleanup;
    }
    view->ICoreApplicationView_iface.lpVtbl = &cav_vtbl;
    view->ICoreApplicationView2_iface.lpVtbl = &cav2_vtbl;
    view->ICoreApplicationView3_iface.lpVtbl = &cav3_vtbl;
    view->ICoreApplicationView5_iface.lpVtbl = &cav5_vtbl;
    view->ICoreApplicationView6_iface.lpVtbl = &cav6_vtbl;
    view->ref = 1;
    view->is_main = TRUE;
    view->core_window = cw;
    ICoreWindow_AddRef( cw );
    if (dq)
    {
        view->dispatcher_queue = dq;
        IDispatcherQueue_AddRef( dq );
    }
    InitializeCriticalSection( &view->cs );
    list_init( &view->activated_handlers );
    list_init( &view->hosted_closing_handlers );

    TlsSetValue( core_view_tls_index, view );
    EnterCriticalSection( &coreapp_cs );
    coreapp_main_view = view;
    list_add_tail( &coreapp_views, &view->global_entry );
    LeaveCriticalSection( &coreapp_cs );

    /* Step 4: CreateView */
    hr = IFrameworkViewSource_CreateView( view_source, &framework_view );
    if (FAILED(hr) || !framework_view)
    {
        if (SUCCEEDED(hr)) hr = E_FAIL;
        goto cleanup;
    }

    /* Step 5: Initialize(mainView) */
    if (FAILED(hr = IFrameworkView_Initialize( framework_view, &view->ICoreApplicationView_iface )))
        goto teardown_view;

    /* Step 6: SetWindow(coreWindow) */
    if (FAILED(hr = IFrameworkView_SetWindow( framework_view, cw )))
        goto teardown_view;

    /* Step 7: Load(entryPoint) */
    query_manifest_entry_point( &entry_point );
    if (FAILED(hr = IFrameworkView_Load( framework_view, entry_point )))
        goto teardown_view;

    /* Step 8: Fire mainView->Activated(mainView, launchActivatedEventArgs) */
    query_app_praid( &praid );
    {
        IActivatedEventArgs *launch_args = NULL;
        IUnknown **handlers;
        size_t count = 0, i;

        handlers = ca_snapshot_events( &view->cs, &view->activated_handlers, &count );
        if (count && SUCCEEDED(create_launch_args( praid, &launch_args )))
        {
            for (i = 0; i < count; i++)
            {
                ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *h =
                    (ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *)handlers[i];
                ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Invoke(
                    h, &view->ICoreApplicationView_iface, launch_args );
                IUnknown_Release( handlers[i] );
            }
            IActivatedEventArgs_Release( launch_args );
        }
        else
        {
            for (i = 0; i < count; i++) IUnknown_Release( handlers[i] );
        }
        free( handlers );
    }

    /* Step 9: Run() */
    hr = IFrameworkView_Run( framework_view );

teardown_view:
    /* Step 10: Exiting -> Uninitialize -> teardown */
    coreapp_fire_exiting_once();
    IFrameworkView_Uninitialize( framework_view );
    IFrameworkView_Release( framework_view );
    framework_view = NULL;

cleanup:
    WindowsDeleteString( entry_point );
    WindowsDeleteString( praid );

    if (cw)
    {
        MSG qmsg;
        ICoreWindow_Close( cw );
        ICoreWindow_Release( cw );
        while (PeekMessageW( &qmsg, NULL, WM_QUIT, WM_QUIT, PM_REMOVE )) {}
    }
    if (view)
    {
        if (TlsGetValue( core_view_tls_index ) == view)
            TlsSetValue( core_view_tls_index, NULL );
        EnterCriticalSection( &coreapp_cs );
        if (coreapp_main_view == view) coreapp_main_view = NULL;
        list_remove( &view->global_entry );
        LeaveCriticalSection( &coreapp_cs );
        ICoreApplicationView_Release( &view->ICoreApplicationView_iface );
    }
    if (dq) IDispatcherQueue_Release( dq );
    if (ro_initialized_here) RoUninitialize();

    InterlockedExchange( &coreapp_running, 0 );
    return hr;
}

static HRESULT WINAPI core_app_RunWithActivationFactories( ICoreApplication *iface, IGetActivationFactory *cb )
{
    HSTRING entry_point = NULL;
    IInspectable *factory_insp = NULL, *inst = NULL;
    IActivationFactory *af = NULL;
    IFrameworkViewSource *view_source = NULL;
    HRESULT hr;

    if (!cb) return E_INVALIDARG;

    query_manifest_entry_point( &entry_point );
    hr = IGetActivationFactory_GetActivationFactory( cb, entry_point, &factory_insp );
    WindowsDeleteString( entry_point );
    if (FAILED(hr) || !factory_insp) return FAILED(hr) ? hr : E_FAIL;

    hr = IInspectable_QueryInterface( factory_insp, &IID_IActivationFactory, (void **)&af );
    IInspectable_Release( factory_insp );
    if (FAILED(hr)) return hr;

    hr = IActivationFactory_ActivateInstance( af, &inst );
    IActivationFactory_Release( af );
    if (FAILED(hr) || !inst) return FAILED(hr) ? hr : E_FAIL;

    hr = IInspectable_QueryInterface( inst, &IID_IFrameworkViewSource, (void **)&view_source );
    IInspectable_Release( inst );
    if (FAILED(hr)) return hr;

    hr = core_app_Run( iface, view_source );
    IFrameworkViewSource_Release( view_source );
    return hr;
}

static const struct ICoreApplicationVtbl core_app_vtbl =
{
    core_app_QueryInterface, core_app_AddRef, core_app_Release,
    core_app_GetIids, core_app_GetRuntimeClassName, core_app_GetTrustLevel,
    core_app_get_Id, core_app_add_Suspending, core_app_remove_Suspending,
    core_app_add_Resuming, core_app_remove_Resuming, core_app_get_Properties,
    core_app_GetCurrentView, core_app_Run, core_app_RunWithActivationFactories,
};

/* ICoreApplication2 */
DEFINE_IINSPECTABLE( core_app2, ICoreApplication2, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app2_add_BackgroundActivated( ICoreApplication2 *iface,
                                                         IEventHandler_BackgroundActivatedEventArgs *handler,
                                                         EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_bg_activated, &coreapp_next_token, (IUnknown *)handler, token );
}
static HRESULT WINAPI core_app2_remove_BackgroundActivated( ICoreApplication2 *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_bg_activated, token );
}
static HRESULT WINAPI core_app2_add_LeavingBackground( ICoreApplication2 *iface,
                                                       IEventHandler_LeavingBackgroundEventArgs *handler,
                                                       EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_leaving_bg, &coreapp_next_token, (IUnknown *)handler, token );
}
static HRESULT WINAPI core_app2_remove_LeavingBackground( ICoreApplication2 *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_leaving_bg, token );
}
static HRESULT WINAPI core_app2_add_EnteredBackground( ICoreApplication2 *iface,
                                                       IEventHandler_EnteredBackgroundEventArgs *handler,
                                                       EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_entered_bg, &coreapp_next_token, (IUnknown *)handler, token );
}
static HRESULT WINAPI core_app2_remove_EnteredBackground( ICoreApplication2 *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_entered_bg, token );
}
static HRESULT WINAPI core_app2_EnablePrelaunch( ICoreApplication2 *iface, boolean value )
{
    return S_OK;
}

static const struct ICoreApplication2Vtbl core_app2_vtbl =
{
    core_app2_QueryInterface, core_app2_AddRef, core_app2_Release,
    core_app2_GetIids, core_app2_GetRuntimeClassName, core_app2_GetTrustLevel,
    core_app2_add_BackgroundActivated, core_app2_remove_BackgroundActivated,
    core_app2_add_LeavingBackground, core_app2_remove_LeavingBackground,
    core_app2_add_EnteredBackground, core_app2_remove_EnteredBackground,
    core_app2_EnablePrelaunch,
};

/* ICoreApplication3 */
DEFINE_IINSPECTABLE( core_app3, ICoreApplication3, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app3_RequestRestartAsync( ICoreApplication3 *iface, HSTRING launch_arguments,
                                                     IAsyncOperation_AppRestartFailureReason **operation )
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI core_app3_RequestRestartForUserAsync( ICoreApplication3 *iface, IUser *user,
                                                            HSTRING launch_arguments,
                                                            IAsyncOperation_AppRestartFailureReason **operation )
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    return E_NOTIMPL;
}

static const struct ICoreApplication3Vtbl core_app3_vtbl =
{
    core_app3_QueryInterface, core_app3_AddRef, core_app3_Release,
    core_app3_GetIids, core_app3_GetRuntimeClassName, core_app3_GetTrustLevel,
    core_app3_RequestRestartAsync, core_app3_RequestRestartForUserAsync,
};

/* ICoreApplicationExit */
DEFINE_IINSPECTABLE( core_app_exit, ICoreApplicationExit, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app_exit_Exit( ICoreApplicationExit *iface )
{
    struct core_app_view *v;
    ICoreWindow **windows = NULL;
    size_t count = 0, i = 0;

    coreapp_fire_exiting_once();

    EnterCriticalSection( &coreapp_cs );
    LIST_FOR_EACH_ENTRY( v, &coreapp_views, struct core_app_view, global_entry )
        if (v->core_window) count++;
    if (count && (windows = malloc( count * sizeof(*windows) )))
    {
        LIST_FOR_EACH_ENTRY( v, &coreapp_views, struct core_app_view, global_entry )
        {
            if (v->core_window)
            {
                ICoreWindow_AddRef( v->core_window );
                windows[i++] = v->core_window;
            }
        }
    }
    else
    {
        count = 0;
    }
    LeaveCriticalSection( &coreapp_cs );

    for (i = 0; i < count; i++)
    {
        ICoreWindow_Close( windows[i] );
        ICoreWindow_Release( windows[i] );
    }
    free( windows );
    return S_OK;
}

static HRESULT WINAPI core_app_exit_add_Exiting( ICoreApplicationExit *iface,
                                                 IEventHandler_IInspectable *handler,
                                                 EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_exiting, &coreapp_next_token, (IUnknown *)handler, token );
}

static HRESULT WINAPI core_app_exit_remove_Exiting( ICoreApplicationExit *iface, EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_exiting, token );
}

static const struct ICoreApplicationExitVtbl core_app_exit_vtbl =
{
    core_app_exit_QueryInterface, core_app_exit_AddRef, core_app_exit_Release,
    core_app_exit_GetIids, core_app_exit_GetRuntimeClassName, core_app_exit_GetTrustLevel,
    core_app_exit_Exit, core_app_exit_add_Exiting, core_app_exit_remove_Exiting,
};

/* ICoreApplicationUnhandledError */
DEFINE_IINSPECTABLE( core_app_err, ICoreApplicationUnhandledError, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app_err_add_UnhandledErrorDetected(
    ICoreApplicationUnhandledError *iface,
    IEventHandler_UnhandledErrorDetectedEventArgs *handler,
    EventRegistrationToken *token )
{
    return ca_add_event( &coreapp_cs, &evt_unhandled, &coreapp_next_token, (IUnknown *)handler, token );
}
static HRESULT WINAPI core_app_err_remove_UnhandledErrorDetected( ICoreApplicationUnhandledError *iface,
                                                                  EventRegistrationToken token )
{
    return ca_remove_event( &coreapp_cs, &evt_unhandled, token );
}

static const struct ICoreApplicationUnhandledErrorVtbl core_app_err_vtbl =
{
    core_app_err_QueryInterface, core_app_err_AddRef, core_app_err_Release,
    core_app_err_GetIids, core_app_err_GetRuntimeClassName, core_app_err_GetTrustLevel,
    core_app_err_add_UnhandledErrorDetected, core_app_err_remove_UnhandledErrorDetected,
};

/* ICoreApplicationUseCount */
DEFINE_IINSPECTABLE( core_app_uc, ICoreApplicationUseCount, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app_uc_IncrementApplicationUseCount( ICoreApplicationUseCount *iface )
{
    InterlockedIncrement( &coreapp_use_count );
    return S_OK;
}
static HRESULT WINAPI core_app_uc_DecrementApplicationUseCount( ICoreApplicationUseCount *iface )
{
    InterlockedDecrement( &coreapp_use_count );
    return S_OK;
}

static const struct ICoreApplicationUseCountVtbl core_app_uc_vtbl =
{
    core_app_uc_QueryInterface, core_app_uc_AddRef, core_app_uc_Release,
    core_app_uc_GetIids, core_app_uc_GetRuntimeClassName, core_app_uc_GetTrustLevel,
    core_app_uc_IncrementApplicationUseCount, core_app_uc_DecrementApplicationUseCount,
};

/* ICoreImmersiveApplication */
DEFINE_IINSPECTABLE( core_imm, ICoreImmersiveApplication, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_imm_get_Views( ICoreImmersiveApplication *iface,
                                          IVectorView_CoreApplicationView **value )
{
    struct views_vector *vec;
    struct core_app_view *v;
    UINT32 count = 0, i = 0;

    if (!value) return E_POINTER;
    *value = NULL;

    if (!(vec = calloc( 1, sizeof(*vec) ))) return E_OUTOFMEMORY;
    vec->IVectorView_iface.lpVtbl = &views_vec_vtbl;
    vec->ref = 1;

    EnterCriticalSection( &coreapp_cs );
    LIST_FOR_EACH_ENTRY( v, &coreapp_views, struct core_app_view, global_entry )
        count++;
    if (count)
    {
        if (!(vec->items = malloc( count * sizeof(*vec->items) )))
        {
            LeaveCriticalSection( &coreapp_cs );
            free( vec );
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY( v, &coreapp_views, struct core_app_view, global_entry )
        {
            vec->items[i] = &v->ICoreApplicationView_iface;
            ICoreApplicationView_AddRef( vec->items[i] );
            i++;
        }
        vec->count = count;
    }
    LeaveCriticalSection( &coreapp_cs );

    *value = &vec->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI core_imm_CreateNewView( ICoreImmersiveApplication *iface, HSTRING runtime_type,
                                              HSTRING entry_point, ICoreApplicationView **view )
{
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI core_imm_get_MainView( ICoreImmersiveApplication *iface, ICoreApplicationView **value )
{
    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &coreapp_cs );
    if (coreapp_main_view)
    {
        *value = &coreapp_main_view->ICoreApplicationView_iface;
        ICoreApplicationView_AddRef( *value );
    }
    LeaveCriticalSection( &coreapp_cs );
    return *value ? S_OK : E_FAIL;
}

static const struct ICoreImmersiveApplicationVtbl core_imm_vtbl =
{
    core_imm_QueryInterface, core_imm_AddRef, core_imm_Release,
    core_imm_GetIids, core_imm_GetRuntimeClassName, core_imm_GetTrustLevel,
    core_imm_get_Views, core_imm_CreateNewView, core_imm_get_MainView,
};

/* ICoreImmersiveApplication2 */
DEFINE_IINSPECTABLE( core_imm2, ICoreImmersiveApplication2, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_imm2_CreateNewViewFromMainView( ICoreImmersiveApplication2 *iface,
                                                           ICoreApplicationView **view )
{
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static const struct ICoreImmersiveApplication2Vtbl core_imm2_vtbl =
{
    core_imm2_QueryInterface, core_imm2_AddRef, core_imm2_Release,
    core_imm2_GetIids, core_imm2_GetRuntimeClassName, core_imm2_GetTrustLevel,
    core_imm2_CreateNewViewFromMainView,
};

/* ICoreImmersiveApplication3 */
DEFINE_IINSPECTABLE( core_imm3, ICoreImmersiveApplication3, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_imm3_CreateNewViewWithViewSource( ICoreImmersiveApplication3 *iface,
                                                             IFrameworkViewSource *view_source,
                                                             ICoreApplicationView **view )
{
    if (view) *view = NULL;
    return E_NOTIMPL;
}

static const struct ICoreImmersiveApplication3Vtbl core_imm3_vtbl =
{
    core_imm3_QueryInterface, core_imm3_AddRef, core_imm3_Release,
    core_imm3_GetIids, core_imm3_GetRuntimeClassName, core_imm3_GetTrustLevel,
    core_imm3_CreateNewViewWithViewSource,
};

static struct factory factory =
{
    {&activation_factory_vtbl},
    {&core_app_vtbl},
    {&core_app2_vtbl},
    {&core_app3_vtbl},
    {&core_app_exit_vtbl},
    {&core_app_err_vtbl},
    {&core_app_uc_vtbl},
    {&core_imm_vtbl},
    {&core_imm2_vtbl},
    {&core_imm3_vtbl},
    1,
};

IActivationFactory *core_application_factory = &factory.IActivationFactory_iface;
