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
    ICoreWindow *core_window;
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
        if (impl->core_window) ICoreWindow_Release( impl->core_window );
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
    struct splash_screen *impl = impl_from_ISplashScreen( iface );
    Rect bounds = { 0.0f, 0.0f, 1024.0f, 768.0f };
    FLOAT sw = 620.0f, sh = 300.0f;

    if (!value) return E_POINTER;
    if (impl->core_window)
        ICoreWindow_get_Bounds( impl->core_window, &bounds );
    if (bounds.Width <= 0.0f) bounds.Width = 1024.0f;
    if (bounds.Height <= 0.0f) bounds.Height = 768.0f;
    if (sw > bounds.Width) sw = bounds.Width;
    if (sh > bounds.Height) sh = bounds.Height;
    value->X = (bounds.Width - sw) * 0.5f;
    value->Y = (bounds.Height - sh) * 0.5f;
    value->Width = sw;
    value->Height = sh;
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

static const GUID IID_IPrelaunchActivatedEventArgs_local =
    { 0x0c44717b, 0x19f7, 0x48d6, { 0xb0, 0x46, 0xcf, 0x22, 0x82, 0x6e, 0xaa, 0x74 } };
static const GUID IID_ILaunchActivatedEventArgs2_local =
    { 0x0fd37ebc, 0x9dc9, 0x46b5, { 0x9a, 0xce, 0xbd, 0x95, 0xd4, 0x56, 0x53, 0x45 } };
static const GUID IID_IActivatedEventArgsWithUser_local =
    { 0x1cf09b9e, 0x9962, 0x4936, { 0x80, 0xff, 0xaf, 0xc8, 0xe8, 0xae, 0x5c, 0x8c } };
static const GUID IID_IApplicationViewActivatedEventArgs_local =
    { 0x930cef4b, 0xb829, 0x40fc, { 0x88, 0xf4, 0x85, 0x13, 0xe8, 0xa6, 0x47, 0x38 } };
static const GUID IID_IViewSwitcherProvider_local =
    { 0x33f288a6, 0x5c2c, 0x4d27, { 0xba, 0xc7, 0x75, 0x36, 0x08, 0x8f, 0x12, 0x19 } };

typedef struct IPrelaunchActivatedEventArgs_local IPrelaunchActivatedEventArgs_local;
typedef struct IPrelaunchActivatedEventArgs_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IPrelaunchActivatedEventArgs_local *This, REFIID iid, void **out );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IPrelaunchActivatedEventArgs_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IPrelaunchActivatedEventArgs_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IPrelaunchActivatedEventArgs_local *This, ULONG *c, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IPrelaunchActivatedEventArgs_local *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IPrelaunchActivatedEventArgs_local *This, TrustLevel *tl );
    HRESULT (STDMETHODCALLTYPE *get_PrelaunchActivated)( IPrelaunchActivatedEventArgs_local *This, boolean *value );
} IPrelaunchActivatedEventArgs_localVtbl;
struct IPrelaunchActivatedEventArgs_local { const IPrelaunchActivatedEventArgs_localVtbl *lpVtbl; };

typedef struct ILaunchActivatedEventArgs2_local ILaunchActivatedEventArgs2_local;
typedef struct ILaunchActivatedEventArgs2_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ILaunchActivatedEventArgs2_local *This, REFIID iid, void **out );
    ULONG   (STDMETHODCALLTYPE *AddRef)( ILaunchActivatedEventArgs2_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( ILaunchActivatedEventArgs2_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ILaunchActivatedEventArgs2_local *This, ULONG *c, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ILaunchActivatedEventArgs2_local *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ILaunchActivatedEventArgs2_local *This, TrustLevel *tl );
    HRESULT (STDMETHODCALLTYPE *get_TileActivatedInfo)( ILaunchActivatedEventArgs2_local *This, IInspectable **value );
} ILaunchActivatedEventArgs2_localVtbl;
struct ILaunchActivatedEventArgs2_local { const ILaunchActivatedEventArgs2_localVtbl *lpVtbl; };

typedef struct IActivatedEventArgsWithUser_local IActivatedEventArgsWithUser_local;
typedef struct IActivatedEventArgsWithUser_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IActivatedEventArgsWithUser_local *This, REFIID iid, void **out );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IActivatedEventArgsWithUser_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IActivatedEventArgsWithUser_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IActivatedEventArgsWithUser_local *This, ULONG *c, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IActivatedEventArgsWithUser_local *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IActivatedEventArgsWithUser_local *This, TrustLevel *tl );
    HRESULT (STDMETHODCALLTYPE *get_User)( IActivatedEventArgsWithUser_local *This, IInspectable **value );
} IActivatedEventArgsWithUser_localVtbl;
struct IActivatedEventArgsWithUser_local { const IActivatedEventArgsWithUser_localVtbl *lpVtbl; };

typedef struct IApplicationViewActivatedEventArgs_local IApplicationViewActivatedEventArgs_local;
typedef struct IApplicationViewActivatedEventArgs_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IApplicationViewActivatedEventArgs_local *This, REFIID iid, void **out );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IApplicationViewActivatedEventArgs_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IApplicationViewActivatedEventArgs_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IApplicationViewActivatedEventArgs_local *This, ULONG *c, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IApplicationViewActivatedEventArgs_local *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IApplicationViewActivatedEventArgs_local *This, TrustLevel *tl );
    HRESULT (STDMETHODCALLTYPE *get_CurrentlyShownApplicationViewId)( IApplicationViewActivatedEventArgs_local *This, INT32 *value );
} IApplicationViewActivatedEventArgs_localVtbl;
struct IApplicationViewActivatedEventArgs_local { const IApplicationViewActivatedEventArgs_localVtbl *lpVtbl; };

typedef struct IViewSwitcherProvider_local IViewSwitcherProvider_local;
typedef struct IViewSwitcherProvider_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IViewSwitcherProvider_local *This, REFIID iid, void **out );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IViewSwitcherProvider_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IViewSwitcherProvider_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IViewSwitcherProvider_local *This, ULONG *c, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IViewSwitcherProvider_local *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IViewSwitcherProvider_local *This, TrustLevel *tl );
    HRESULT (STDMETHODCALLTYPE *get_ViewSwitcher)( IViewSwitcherProvider_local *This, IInspectable **value );
} IViewSwitcherProvider_localVtbl;
struct IViewSwitcherProvider_local { const IViewSwitcherProvider_localVtbl *lpVtbl; };

struct launch_args
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    ILaunchActivatedEventArgs_local ILaunchActivatedEventArgs_iface;
    IPrelaunchActivatedEventArgs_local IPrelaunchActivatedEventArgs_iface;
    ILaunchActivatedEventArgs2_local ILaunchActivatedEventArgs2_iface;
    IActivatedEventArgsWithUser_local IActivatedEventArgsWithUser_iface;
    IApplicationViewActivatedEventArgs_local IApplicationViewActivatedEventArgs_iface;
    IViewSwitcherProvider_local IViewSwitcherProvider_iface;
    LONG ref;
    ISplashScreen *splash;
    HSTRING arguments;
    HSTRING tile_id;
    ApplicationExecutionState prev_state;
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
    if (IsEqualGUID( iid, &IID_IPrelaunchActivatedEventArgs_local ))
    {
        *out = &impl->IPrelaunchActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILaunchActivatedEventArgs2_local ))
    {
        *out = &impl->ILaunchActivatedEventArgs2_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IActivatedEventArgsWithUser_local ))
    {
        *out = &impl->IActivatedEventArgsWithUser_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewActivatedEventArgs_local ))
    {
        *out = &impl->IApplicationViewActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IViewSwitcherProvider_local ))
    {
        *out = &impl->IViewSwitcherProvider_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    FIXME( "launch_args: unsupported iid %s\n", debugstr_guid( iid ) );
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
    *value = impl_from_IActivatedEventArgs( iface )->prev_state;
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

#define LAUNCH_SUB_IINSPECTABLE(prefix, iface_type, member) \
static inline struct launch_args *impl_from_##iface_type( iface_type *i ) \
{ return CONTAINING_RECORD( i, struct launch_args, member ); } \
static HRESULT WINAPI prefix##_QI( iface_type *i, REFIID r, void **o ) \
{ return launch_args_QueryInterface( &impl_from_##iface_type( i )->IActivatedEventArgs_iface, r, o ); } \
static ULONG WINAPI prefix##_AddRef( iface_type *i ) \
{ return launch_args_AddRef( &impl_from_##iface_type( i )->IActivatedEventArgs_iface ); } \
static ULONG WINAPI prefix##_Release( iface_type *i ) \
{ return launch_args_Release( &impl_from_##iface_type( i )->IActivatedEventArgs_iface ); } \
static HRESULT WINAPI prefix##_GetIids( iface_type *i, ULONG *c, IID **id ) \
{ return launch_args_GetIids( &impl_from_##iface_type( i )->IActivatedEventArgs_iface, c, id ); } \
static HRESULT WINAPI prefix##_GetRuntimeClassName( iface_type *i, HSTRING *n ) \
{ return launch_args_GetRuntimeClassName( &impl_from_##iface_type( i )->IActivatedEventArgs_iface, n ); } \
static HRESULT WINAPI prefix##_GetTrustLevel( iface_type *i, TrustLevel *tl ) \
{ return launch_args_GetTrustLevel( &impl_from_##iface_type( i )->IActivatedEventArgs_iface, tl ); }

LAUNCH_SUB_IINSPECTABLE( prelaunch_sub, IPrelaunchActivatedEventArgs_local, IPrelaunchActivatedEventArgs_iface )
static HRESULT WINAPI prelaunch_sub_get_PrelaunchActivated( IPrelaunchActivatedEventArgs_local *i, boolean *v )
{ if (!v) return E_POINTER; *v = FALSE; return S_OK; }
static const IPrelaunchActivatedEventArgs_localVtbl prelaunch_sub_vtbl =
{ prelaunch_sub_QI, prelaunch_sub_AddRef, prelaunch_sub_Release, prelaunch_sub_GetIids, prelaunch_sub_GetRuntimeClassName, prelaunch_sub_GetTrustLevel, prelaunch_sub_get_PrelaunchActivated };

LAUNCH_SUB_IINSPECTABLE( launch2_sub, ILaunchActivatedEventArgs2_local, ILaunchActivatedEventArgs2_iface )
static HRESULT WINAPI launch2_sub_get_TileActivatedInfo( ILaunchActivatedEventArgs2_local *i, IInspectable **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const ILaunchActivatedEventArgs2_localVtbl launch2_sub_vtbl =
{ launch2_sub_QI, launch2_sub_AddRef, launch2_sub_Release, launch2_sub_GetIids, launch2_sub_GetRuntimeClassName, launch2_sub_GetTrustLevel, launch2_sub_get_TileActivatedInfo };

LAUNCH_SUB_IINSPECTABLE( withuser_sub, IActivatedEventArgsWithUser_local, IActivatedEventArgsWithUser_iface )
static HRESULT WINAPI withuser_sub_get_User( IActivatedEventArgsWithUser_local *i, IInspectable **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IActivatedEventArgsWithUser_localVtbl withuser_sub_vtbl =
{ withuser_sub_QI, withuser_sub_AddRef, withuser_sub_Release, withuser_sub_GetIids, withuser_sub_GetRuntimeClassName, withuser_sub_GetTrustLevel, withuser_sub_get_User };

LAUNCH_SUB_IINSPECTABLE( appview_sub, IApplicationViewActivatedEventArgs_local, IApplicationViewActivatedEventArgs_iface )
static HRESULT WINAPI appview_sub_get_CurrentlyShownApplicationViewId( IApplicationViewActivatedEventArgs_local *i, INT32 *v )
{ if (!v) return E_POINTER; *v = 1; return S_OK; }
static const IApplicationViewActivatedEventArgs_localVtbl appview_sub_vtbl =
{ appview_sub_QI, appview_sub_AddRef, appview_sub_Release, appview_sub_GetIids, appview_sub_GetRuntimeClassName, appview_sub_GetTrustLevel, appview_sub_get_CurrentlyShownApplicationViewId };

LAUNCH_SUB_IINSPECTABLE( switcher_sub, IViewSwitcherProvider_local, IViewSwitcherProvider_iface )
static HRESULT WINAPI switcher_sub_get_ViewSwitcher( IViewSwitcherProvider_local *i, IInspectable **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IViewSwitcherProvider_localVtbl switcher_sub_vtbl =
{ switcher_sub_QI, switcher_sub_AddRef, switcher_sub_Release, switcher_sub_GetIids, switcher_sub_GetRuntimeClassName, switcher_sub_GetTrustLevel, switcher_sub_get_ViewSwitcher };

static HRESULT create_splash_screen( ICoreWindow *cw, ISplashScreen **out )
{
    struct splash_screen *sp;
    if (!(sp = calloc( 1, sizeof(*sp) ))) return E_OUTOFMEMORY;
    sp->ISplashScreen_iface.lpVtbl = &splash_vtbl;
    sp->ref = 1;
    InitializeCriticalSection( &sp->cs );
    list_init( &sp->dismissed_handlers );
    if (cw)
    {
        sp->core_window = cw;
        ICoreWindow_AddRef( cw );
    }
    *out = &sp->ISplashScreen_iface;
    return S_OK;
}

static HRESULT create_launch_args( HSTRING tile_id, const WCHAR *arguments,
                                   ApplicationExecutionState prev_state, ICoreWindow *cw,
                                   IActivatedEventArgs **out )
{
    ISplashScreen *sp = NULL;
    struct launch_args *impl;
    HRESULT hr;

    if (FAILED(hr = create_splash_screen( cw, &sp ))) return hr;

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        ISplashScreen_Release( sp );
        return E_OUTOFMEMORY;
    }
    impl->IActivatedEventArgs_iface.lpVtbl = &launch_args_vtbl;
    impl->ILaunchActivatedEventArgs_iface.lpVtbl = &launch_sub_vtbl;
    impl->IPrelaunchActivatedEventArgs_iface.lpVtbl = &prelaunch_sub_vtbl;
    impl->ILaunchActivatedEventArgs2_iface.lpVtbl = &launch2_sub_vtbl;
    impl->IActivatedEventArgsWithUser_iface.lpVtbl = &withuser_sub_vtbl;
    impl->IApplicationViewActivatedEventArgs_iface.lpVtbl = &appview_sub_vtbl;
    impl->IViewSwitcherProvider_iface.lpVtbl = &switcher_sub_vtbl;
    impl->ref = 1;
    impl->splash = sp;
    impl->prev_state = prev_state;
    if (arguments && arguments[0])
        WindowsCreateString( arguments, wcslen( arguments ), &impl->arguments );
    else
        WindowsCreateString( L"", 0, &impl->arguments );
    if (tile_id) WindowsDuplicateString( tile_id, &impl->tile_id );

    *out = &impl->IActivatedEventArgs_iface;
    return S_OK;
}

/* =========================================================================
 * ProtocolActivatedEventArgs (IProtocolActivatedEventArgs + IActivatedEventArgs)
 * ========================================================================= */

struct protocol_args
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    IProtocolActivatedEventArgs IProtocolActivatedEventArgs_iface;
    IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData IProtocolWithData_iface;
    IActivatedEventArgsWithUser_local IActivatedEventArgsWithUser_iface;
    IApplicationViewActivatedEventArgs_local IApplicationViewActivatedEventArgs_iface;
    IViewSwitcherProvider_local IViewSwitcherProvider_iface;
    LONG ref;
    ISplashScreen *splash;
    IUriRuntimeClass *uri;
    HSTRING caller_pfn;
    ApplicationExecutionState prev_state;
};

static inline struct protocol_args *proto_from_act( IActivatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct protocol_args, IActivatedEventArgs_iface );
}

static HRESULT WINAPI proto_args_QueryInterface( IActivatedEventArgs *iface, REFIID iid, void **out )
{
    struct protocol_args *impl = proto_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivatedEventArgs ))
    {
        *out = &impl->IActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IProtocolActivatedEventArgs ))
    {
        *out = &impl->IProtocolActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData ))
    {
        *out = &impl->IProtocolWithData_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IActivatedEventArgsWithUser_local ))
    {
        *out = &impl->IActivatedEventArgsWithUser_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewActivatedEventArgs_local ))
    {
        *out = &impl->IApplicationViewActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IViewSwitcherProvider_local ))
    {
        *out = &impl->IViewSwitcherProvider_iface;
        IActivatedEventArgs_AddRef( &impl->IActivatedEventArgs_iface );
        return S_OK;
    }
    TRACE( "protocol_args: unsupported iid %s\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI proto_args_AddRef( IActivatedEventArgs *iface )
{
    return InterlockedIncrement( &proto_from_act( iface )->ref );
}

static ULONG WINAPI proto_args_Release( IActivatedEventArgs *iface )
{
    struct protocol_args *impl = proto_from_act( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->splash) ISplashScreen_Release( impl->splash );
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        WindowsDeleteString( impl->caller_pfn );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI proto_args_GetIids( IActivatedEventArgs *iface, ULONG *c, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivatedEventArgs,
        IID_IProtocolActivatedEventArgs,
        IID_IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData,
    };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI proto_args_GetRuntimeClassName( IActivatedEventArgs *iface, HSTRING *name )
{
    return create_class_name( L"Windows.ApplicationModel.Activation.ProtocolActivatedEventArgs", name );
}

static HRESULT WINAPI proto_args_GetTrustLevel( IActivatedEventArgs *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI proto_args_get_Kind( IActivatedEventArgs *iface, ActivationKind *value )
{
    if (!value) return E_POINTER;
    *value = ActivationKind_Protocol;
    return S_OK;
}

static HRESULT WINAPI proto_args_get_PreviousExecutionState( IActivatedEventArgs *iface,
                                                             ApplicationExecutionState *value )
{
    if (!value) return E_POINTER;
    *value = proto_from_act( iface )->prev_state;
    return S_OK;
}

static HRESULT WINAPI proto_args_get_SplashScreen( IActivatedEventArgs *iface, ISplashScreen **value )
{
    struct protocol_args *impl = proto_from_act( iface );
    if (!value) return E_POINTER;
    *value = impl->splash;
    if (*value) ISplashScreen_AddRef( *value );
    return S_OK;
}

static const struct IActivatedEventArgsVtbl proto_args_vtbl =
{
    proto_args_QueryInterface, proto_args_AddRef, proto_args_Release,
    proto_args_GetIids, proto_args_GetRuntimeClassName, proto_args_GetTrustLevel,
    proto_args_get_Kind, proto_args_get_PreviousExecutionState, proto_args_get_SplashScreen,
};

#define PROTO_SUB_IINSPECTABLE(prefix, iface_type, member) \
static inline struct protocol_args *proto_from_##prefix( iface_type *i ) \
{ return CONTAINING_RECORD( i, struct protocol_args, member ); } \
static HRESULT WINAPI prefix##_QI( iface_type *i, REFIID r, void **o ) \
{ return proto_args_QueryInterface( &proto_from_##prefix( i )->IActivatedEventArgs_iface, r, o ); } \
static ULONG WINAPI prefix##_AddRef( iface_type *i ) \
{ return proto_args_AddRef( &proto_from_##prefix( i )->IActivatedEventArgs_iface ); } \
static ULONG WINAPI prefix##_Release( iface_type *i ) \
{ return proto_args_Release( &proto_from_##prefix( i )->IActivatedEventArgs_iface ); } \
static HRESULT WINAPI prefix##_GetIids( iface_type *i, ULONG *c, IID **id ) \
{ return proto_args_GetIids( &proto_from_##prefix( i )->IActivatedEventArgs_iface, c, id ); } \
static HRESULT WINAPI prefix##_GetRuntimeClassName( iface_type *i, HSTRING *n ) \
{ return proto_args_GetRuntimeClassName( &proto_from_##prefix( i )->IActivatedEventArgs_iface, n ); } \
static HRESULT WINAPI prefix##_GetTrustLevel( iface_type *i, TrustLevel *tl ) \
{ return proto_args_GetTrustLevel( &proto_from_##prefix( i )->IActivatedEventArgs_iface, tl ); }

PROTO_SUB_IINSPECTABLE( proto_uri, IProtocolActivatedEventArgs, IProtocolActivatedEventArgs_iface )
static HRESULT WINAPI proto_uri_get_Uri( IProtocolActivatedEventArgs *i, IUriRuntimeClass **v )
{
    struct protocol_args *impl = proto_from_proto_uri( i );
    if (!v) return E_POINTER;
    *v = impl->uri;
    if (*v) IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static const IProtocolActivatedEventArgsVtbl proto_uri_vtbl =
{
    proto_uri_QI, proto_uri_AddRef, proto_uri_Release,
    proto_uri_GetIids, proto_uri_GetRuntimeClassName, proto_uri_GetTrustLevel,
    proto_uri_get_Uri,
};

PROTO_SUB_IINSPECTABLE( proto_data, IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData, IProtocolWithData_iface )
static HRESULT WINAPI proto_data_get_CallerPackageFamilyName( IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData *i, HSTRING *v )
{
    if (!v) return E_POINTER;
    return WindowsDuplicateString( proto_from_proto_data( i )->caller_pfn, v );
}
static HRESULT WINAPI proto_data_get_Data( IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndData *i, IPropertySet **v )
{
    if (!v) return E_POINTER;
    *v = NULL;
    return S_OK;
}
static const IProtocolActivatedEventArgsWithCallerPackageFamilyNameAndDataVtbl proto_data_vtbl =
{
    proto_data_QI, proto_data_AddRef, proto_data_Release,
    proto_data_GetIids, proto_data_GetRuntimeClassName, proto_data_GetTrustLevel,
    proto_data_get_CallerPackageFamilyName, proto_data_get_Data,
};

PROTO_SUB_IINSPECTABLE( proto_user, IActivatedEventArgsWithUser_local, IActivatedEventArgsWithUser_iface )
static HRESULT WINAPI proto_user_get_User( IActivatedEventArgsWithUser_local *i, IInspectable **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IActivatedEventArgsWithUser_localVtbl proto_user_vtbl =
{ proto_user_QI, proto_user_AddRef, proto_user_Release, proto_user_GetIids, proto_user_GetRuntimeClassName, proto_user_GetTrustLevel, proto_user_get_User };

PROTO_SUB_IINSPECTABLE( proto_appview, IApplicationViewActivatedEventArgs_local, IApplicationViewActivatedEventArgs_iface )
static HRESULT WINAPI proto_appview_get_CurrentlyShownApplicationViewId( IApplicationViewActivatedEventArgs_local *i, INT32 *v )
{ if (!v) return E_POINTER; *v = 1; return S_OK; }
static const IApplicationViewActivatedEventArgs_localVtbl proto_appview_vtbl =
{ proto_appview_QI, proto_appview_AddRef, proto_appview_Release, proto_appview_GetIids, proto_appview_GetRuntimeClassName, proto_appview_GetTrustLevel, proto_appview_get_CurrentlyShownApplicationViewId };

PROTO_SUB_IINSPECTABLE( proto_switcher, IViewSwitcherProvider_local, IViewSwitcherProvider_iface )
static HRESULT WINAPI proto_switcher_get_ViewSwitcher( IViewSwitcherProvider_local *i, IInspectable **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IViewSwitcherProvider_localVtbl proto_switcher_vtbl =
{ proto_switcher_QI, proto_switcher_AddRef, proto_switcher_Release, proto_switcher_GetIids, proto_switcher_GetRuntimeClassName, proto_switcher_GetTrustLevel, proto_switcher_get_ViewSwitcher };

static HRESULT create_protocol_args( const WCHAR *uri_str, ApplicationExecutionState prev_state,
                                     ICoreWindow *cw, IActivatedEventArgs **out )
{
    HSTRING ucls = NULL, raw_uri = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    IUriRuntimeClass *uri = NULL;
    ISplashScreen *sp = NULL;
    struct protocol_args *impl;
    HRESULT hr;

    if (!uri_str || !uri_str[0] || !out) return E_INVALIDARG;
    *out = NULL;

    hr = WindowsCreateString( RuntimeClass_Windows_Foundation_Uri,
                              wcslen( RuntimeClass_Windows_Foundation_Uri ), &ucls );
    if (SUCCEEDED(hr))
        hr = WindowsCreateString( uri_str, wcslen( uri_str ), &raw_uri );
    if (SUCCEEDED(hr))
        hr = RoGetActivationFactory( ucls, &IID_IUriRuntimeClassFactory, (void **)&uf );
    if (SUCCEEDED(hr) && uf)
        hr = IUriRuntimeClassFactory_CreateUri( uf, raw_uri, &uri );
    if (uf) IUriRuntimeClassFactory_Release( uf );
    WindowsDeleteString( raw_uri );
    WindowsDeleteString( ucls );
    if (FAILED(hr) || !uri) return FAILED(hr) ? hr : E_FAIL;

    if (FAILED(hr = create_splash_screen( cw, &sp )))
    {
        IUriRuntimeClass_Release( uri );
        return hr;
    }

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        ISplashScreen_Release( sp );
        IUriRuntimeClass_Release( uri );
        return E_OUTOFMEMORY;
    }
    impl->IActivatedEventArgs_iface.lpVtbl = &proto_args_vtbl;
    impl->IProtocolActivatedEventArgs_iface.lpVtbl = &proto_uri_vtbl;
    impl->IProtocolWithData_iface.lpVtbl = &proto_data_vtbl;
    impl->IActivatedEventArgsWithUser_iface.lpVtbl = &proto_user_vtbl;
    impl->IApplicationViewActivatedEventArgs_iface.lpVtbl = &proto_appview_vtbl;
    impl->IViewSwitcherProvider_iface.lpVtbl = &proto_switcher_vtbl;
    impl->ref = 1;
    impl->splash = sp;
    impl->uri = uri;
    impl->prev_state = prev_state;
    WindowsCreateString( L"", 0, &impl->caller_pfn );

    *out = &impl->IActivatedEventArgs_iface;
    return S_OK;
}

/* =========================================================================
 * CoreApplicationViewTitleBar
 * ========================================================================= */

struct twinapi_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *target;
};

static inline struct twinapi_weak_ref *twr_from( IWeakReference *i )
{ return CONTAINING_RECORD( i, struct twinapi_weak_ref, IWeakReference_iface ); }
static HRESULT WINAPI twr_QI( IWeakReference *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IWeakReference ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = i; IWeakReference_AddRef( i ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI twr_AddRef( IWeakReference *i ) { return InterlockedIncrement( &twr_from( i )->ref ); }
static ULONG WINAPI twr_Release( IWeakReference *i )
{ struct twinapi_weak_ref *w = twr_from( i ); ULONG ref = InterlockedDecrement( &w->ref ); if (!ref) free( w ); return ref; }
static HRESULT WINAPI twr_Resolve( IWeakReference *i, REFIID r, IInspectable **o )
{
    struct twinapi_weak_ref *w = twr_from( i );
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
static const IWeakReferenceVtbl twr_vtbl = { twr_QI, twr_AddRef, twr_Release, twr_Resolve };

HRESULT twinapi_weak_ref_get( struct twinapi_weak_ref **slot, IUnknown *target, IWeakReference **out )
{
    struct twinapi_weak_ref *w;
    if (!slot || !out) return E_POINTER;
    *out = NULL;
    w = *slot;
    if (!w)
    {
        struct twinapi_weak_ref *nw = calloc( 1, sizeof(*nw) );
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &twr_vtbl;
        nw->ref = 1;
        InitializeSRWLock( &nw->lock );
        nw->target = target;
        w = InterlockedCompareExchangePointer( (void **)slot, nw, NULL );
        if (w) free( nw );
        else w = nw;
    }
    *out = &w->IWeakReference_iface;
    IWeakReference_AddRef( *out );
    return S_OK;
}

void twinapi_weak_ref_invalidate( struct twinapi_weak_ref **slot )
{
    struct twinapi_weak_ref *w;
    if (!slot || !*slot) return;
    w = *slot;
    *slot = NULL;
    AcquireSRWLockExclusive( &w->lock );
    w->target = NULL;
    ReleaseSRWLockExclusive( &w->lock );
    IWeakReference_Release( &w->IWeakReference_iface );
}

struct core_app_view_title_bar
{
    ICoreApplicationViewTitleBar ICoreApplicationViewTitleBar_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct twinapi_weak_ref *weak_ref;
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
    struct core_app_view_title_bar *impl = impl_from_ICoreApplicationViewTitleBar( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ICoreApplicationViewTitleBar ))
    {
        *out = &impl->ICoreApplicationViewTitleBar_iface;
        ICoreApplicationViewTitleBar_AddRef( &impl->ICoreApplicationViewTitleBar_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        ICoreApplicationViewTitleBar_AddRef( &impl->ICoreApplicationViewTitleBar_iface );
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
        twinapi_weak_ref_invalidate( &impl->weak_ref );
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

static HRESULT WINAPI cavtb_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return cavtb_QueryInterface( &CONTAINING_RECORD( i, struct core_app_view_title_bar, IWeakReferenceSource_iface )->ICoreApplicationViewTitleBar_iface, r, o ); }
static ULONG WINAPI cavtb_wrs_AddRef( IWeakReferenceSource *i )
{ return cavtb_AddRef( &CONTAINING_RECORD( i, struct core_app_view_title_bar, IWeakReferenceSource_iface )->ICoreApplicationViewTitleBar_iface ); }
static ULONG WINAPI cavtb_wrs_Release( IWeakReferenceSource *i )
{ return cavtb_Release( &CONTAINING_RECORD( i, struct core_app_view_title_bar, IWeakReferenceSource_iface )->ICoreApplicationViewTitleBar_iface ); }
static HRESULT WINAPI cavtb_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct core_app_view_title_bar *tb = CONTAINING_RECORD( i, struct core_app_view_title_bar, IWeakReferenceSource_iface );
    return twinapi_weak_ref_get( &tb->weak_ref, (IUnknown *)&tb->ICoreApplicationViewTitleBar_iface, wr );
}
static const IWeakReferenceSourceVtbl cavtb_wrs_vtbl =
{ cavtb_wrs_QI, cavtb_wrs_AddRef, cavtb_wrs_Release, cavtb_wrs_GetWeakReference };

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
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct twinapi_weak_ref *weak_ref;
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
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        ICoreApplicationView_AddRef( &impl->ICoreApplicationView_iface );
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
        twinapi_weak_ref_invalidate( &impl->weak_ref );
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

static HRESULT WINAPI cav_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return cav_QueryInterface( &CONTAINING_RECORD( i, struct core_app_view, IWeakReferenceSource_iface )->ICoreApplicationView_iface, r, o ); }
static ULONG WINAPI cav_wrs_AddRef( IWeakReferenceSource *i )
{ return cav_AddRef( &CONTAINING_RECORD( i, struct core_app_view, IWeakReferenceSource_iface )->ICoreApplicationView_iface ); }
static ULONG WINAPI cav_wrs_Release( IWeakReferenceSource *i )
{ return cav_Release( &CONTAINING_RECORD( i, struct core_app_view, IWeakReferenceSource_iface )->ICoreApplicationView_iface ); }
static HRESULT WINAPI cav_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct core_app_view *v = CONTAINING_RECORD( i, struct core_app_view, IWeakReferenceSource_iface );
    return twinapi_weak_ref_get( &v->weak_ref, (IUnknown *)&v->ICoreApplicationView_iface, wr );
}
static const IWeakReferenceSourceVtbl cav_wrs_vtbl =
{ cav_wrs_QI, cav_wrs_AddRef, cav_wrs_Release, cav_wrs_GetWeakReference };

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
            tb->IWeakReferenceSource_iface.lpVtbl = &cavtb_wrs_vtbl;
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

static BOOL query_app_aumid( WCHAR *buf, UINT32 cap )
{
    HMODULE kb = GetModuleHandleW( L"kernelbase.dll" );
    pGetCurrentApplicationUserModelId fn;
    UINT32 len = cap;

    if (!buf || !cap) return FALSE;
    buf[0] = 0;
    if (kb && (fn = (pGetCurrentApplicationUserModelId)GetProcAddress( kb, "GetCurrentApplicationUserModelId" )))
    {
        if (fn( &len, buf ) == ERROR_SUCCESS && buf[0])
            return TRUE;
    }
    return FALSE;
}

static char *load_manifest_utf8( void )
{
    HMODULE kb = GetModuleHandleW( L"kernelbase.dll" );
    pGetCurrentPackagePath fn;
    WCHAR path[MAX_PATH + 32];
    UINT32 len = MAX_PATH;
    HANDLE file;
    DWORD size, read = 0;
    char *buf;

    if (!kb || !(fn = (pGetCurrentPackagePath)GetProcAddress( kb, "GetCurrentPackagePath" )))
        return NULL;
    if (fn( &len, path ) != ERROR_SUCCESS || len == 0 || len >= MAX_PATH)
        return NULL;

    wcscat( path, L"\\AppxManifest.xml" );
    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (file == INVALID_HANDLE_VALUE)
        return NULL;

    size = GetFileSize( file, NULL );
    if (size == INVALID_FILE_SIZE || size > 1024 * 1024 || !(buf = malloc( size + 1 )))
    {
        CloseHandle( file );
        return NULL;
    }
    if (!ReadFile( file, buf, size, &read, NULL ))
    {
        free( buf );
        CloseHandle( file );
        return NULL;
    }
    buf[read] = 0;
    CloseHandle( file );
    return buf;
}

static BOOL manifest_supports_multiple_instances( void )
{
    char *buf = load_manifest_utf8();
    BOOL multi = FALSE;
    if (buf)
    {
        if (strstr( buf, "SupportsMultipleInstances=\"true\"" ) ||
            strstr( buf, "SupportsMultipleInstances=\"TRUE\"" ))
            multi = TRUE;
        free( buf );
    }
    return multi;
}

static BOOL manifest_declares_protocol( const WCHAR *scheme, size_t scheme_len )
{
    char *buf = load_manifest_utf8();
    char needle[128];
    BOOL found = FALSE;
    size_t i;

    if (!buf || scheme_len == 0 || scheme_len > 64)
    {
        free( buf );
        return FALSE;
    }
    memcpy( needle, "Name=\"", 6 );
    for (i = 0; i < scheme_len; i++)
    {
        WCHAR c = scheme[i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        needle[6 + i] = (char)c;
    }
    needle[6 + scheme_len] = '"';
    needle[7 + scheme_len] = 0;

    /* Case-insensitive substring scan for Protocol Name="<scheme>" */
    {
        const char *p = buf;
        size_t nlen = 7 + scheme_len;
        while (*p)
        {
            const char *q = strstr( p, "Protocol" );
            if (!q) break;
            p = q + 8;
            while (*p && *p != '>' && *p != '<')
            {
                if (!_strnicmp( p, needle, nlen ))
                {
                    found = TRUE;
                    break;
                }
                p++;
            }
            if (found) break;
        }
    }
    free( buf );
    return found;
}

static BOOL is_protocol_uri_string( const WCHAR *s )
{
    const WCHAR *p;
    size_t slen;

    if (!s || !s[0]) return FALSE;
    if (!((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= 'a' && s[0] <= 'z')))
        return FALSE;
    p = s + 1;
    while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
           (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.')
        p++;
    if (*p != ':') return FALSE;
    slen = (size_t)(p - s);
    if (slen < 2) return FALSE;
    if (slen == 4 && !_wcsnicmp( s, L"file", 4 )) return FALSE;
    if (p[1] == '/' && p[2] == '/') return TRUE;
    if (p[1] && p[1] != '\\' && manifest_declares_protocol( s, slen )) return TRUE;
    return FALSE;
}

static void extract_cmdline_launch_arg( WCHAR *out, size_t out_cap, BOOL *is_protocol_uri )
{
    const WCHAR *p = GetCommandLineW();
    WCHAR first_tok[2048];
    size_t i = 0;

    if (out && out_cap) out[0] = 0;
    if (is_protocol_uri) *is_protocol_uri = FALSE;
    if (!p || !out || !out_cap) return;

    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"')
    {
        p++;
        while (*p && *p != '"') p++;
        if (*p == '"') p++;
    }
    else
    {
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return;

    /* Extract first argument token (unquoted) */
    {
        const WCHAR *q = p;
        if (*q == '"')
        {
            q++;
            while (*q && *q != '"' && i + 1 < ARRAY_SIZE(first_tok))
                first_tok[i++] = *q++;
        }
        else
        {
            while (*q && *q != ' ' && *q != '\t' && i + 1 < ARRAY_SIZE(first_tok))
                first_tok[i++] = *q++;
        }
        first_tok[i] = 0;
    }

    if (is_protocol_uri_string( first_tok ))
    {
        lstrcpynW( out, first_tok, (int)out_cap );
        if (is_protocol_uri) *is_protocol_uri = TRUE;
    }
    else
    {
        lstrcpynW( out, p, (int)out_cap );
    }
}

#define WINE_COPYDATA_PROTOCOL 0x57495052u /* 'WIPR' */
#define WINE_COPYDATA_LAUNCH   0x57494C41u /* 'WILA' */
#define WM_WINE_DEFERRED_ACTIVATION (WM_APP + 0x41)

struct deferred_activation_payload
{
    BOOL is_protocol;
    WCHAR arg[1];
};

static void coreapp_dispatch_activated( struct core_app_view *view, IActivatedEventArgs *args )
{
    IUnknown **handlers;
    size_t count = 0, i;

    if (!view || !args) return;
    handlers = ca_snapshot_events( &view->cs, &view->activated_handlers, &count );
    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *h =
            (ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *)handlers[i];
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Invoke(
            h, &view->ICoreApplicationView_iface, args );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );
}

static HRESULT query_app_praid( HSTRING *out );

static LRESULT CALLBACK activation_listener_wndproc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_COPYDATA)
    {
        const COPYDATASTRUCT *cds = (const COPYDATASTRUCT *)lp;
        if (cds && (cds->dwData == WINE_COPYDATA_PROTOCOL || cds->dwData == WINE_COPYDATA_LAUNCH) &&
            cds->lpData && cds->cbData >= sizeof(WCHAR) && cds->cbData <= 65536)
        {
            size_t chars = cds->cbData / sizeof(WCHAR);
            struct deferred_activation_payload *da = malloc( sizeof(*da) + chars * sizeof(WCHAR) );
            if (da)
            {
                da->is_protocol = (cds->dwData == WINE_COPYDATA_PROTOCOL);
                memcpy( da->arg, cds->lpData, chars * sizeof(WCHAR) );
                da->arg[chars - 1] = 0;
                PostMessageW( hwnd, WM_WINE_DEFERRED_ACTIVATION, 0, (LPARAM)da );
                return TRUE;
            }
        }
        return FALSE;
    }
    if (msg == WM_WINE_DEFERRED_ACTIVATION)
    {
        struct deferred_activation_payload *da = (struct deferred_activation_payload *)lp;
        struct core_app_view *view = (struct core_app_view *)GetWindowLongPtrW( hwnd, GWLP_USERDATA );
        if (da && view)
        {
            IActivatedEventArgs *act_args = NULL;
            HRESULT hr;

            TRACE( "Single-instance warm re-activation: is_protocol=%d arg=%s\n",
                   da->is_protocol, debugstr_w( da->arg ) );

            if (view->core_window)
            {
                ICoreWindowInterop *interop = NULL;
                if (SUCCEEDED(ICoreWindow_QueryInterface( view->core_window, &IID_ICoreWindowInterop, (void **)&interop )) && interop)
                {
                    HWND cw_hwnd = NULL;
                    if (SUCCEEDED(ICoreWindowInterop_get_WindowHandle( interop, &cw_hwnd )) && cw_hwnd)
                    {
                        if (IsIconic( cw_hwnd )) ShowWindow( cw_hwnd, SW_RESTORE );
                        else ShowWindow( cw_hwnd, SW_SHOW );
                        SetForegroundWindow( cw_hwnd );
                    }
                    ICoreWindowInterop_Release( interop );
                }
                ICoreWindow_Activate( view->core_window );
            }

            if (da->is_protocol)
                hr = create_protocol_args( da->arg, ApplicationExecutionState_Running, view->core_window, &act_args );
            else
            {
                HSTRING praid = NULL;
                query_app_praid( &praid );
                hr = create_launch_args( praid, da->arg, ApplicationExecutionState_Running, view->core_window, &act_args );
                WindowsDeleteString( praid );
            }

            if (SUCCEEDED(hr) && act_args)
            {
                coreapp_dispatch_activated( view, act_args );
                IActivatedEventArgs_Release( act_args );
            }
        }
        free( da );
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static HWND create_activation_listener_window( const WCHAR *title, struct core_app_view *view )
{
    static const WCHAR cls_name[] = L"WineCoreAppActivationClass";
    WNDCLASSW wc;
    HWND hwnd;

    memset( &wc, 0, sizeof(wc) );
    wc.lpfnWndProc = activation_listener_wndproc;
    wc.hInstance = GetModuleHandleW( NULL );
    wc.lpszClassName = cls_name;
    RegisterClassW( &wc );

    hwnd = CreateWindowExW( 0, cls_name, title, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL );
    if (hwnd)
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)view );
    return hwnd;
}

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

/* Private interface {17b0e613-942a-422d-904c-f90dc71a7dae} (ICoreApplicationPrivate) */
static const GUID IID_ICoreApplicationPrivate =
    { 0x17b0e613, 0x942a, 0x422d, { 0x90, 0x4c, 0xf9, 0x0d, 0xc7, 0x1a, 0x7d, 0xae } };

typedef struct ICoreApplicationPrivate ICoreApplicationPrivate;
typedef struct ICoreApplicationPrivateVtbl
{
    HRESULT (WINAPI *QueryInterface)( ICoreApplicationPrivate *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( ICoreApplicationPrivate *iface );
    ULONG (WINAPI *Release)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *GetIids)( ICoreApplicationPrivate *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( ICoreApplicationPrivate *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( ICoreApplicationPrivate *iface, TrustLevel *level );
    HRESULT (WINAPI *Slot6)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot7)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot8)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot9)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot10)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot11)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot12)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
    HRESULT (WINAPI *Slot13)( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 );
} ICoreApplicationPrivateVtbl;
struct ICoreApplicationPrivate { const ICoreApplicationPrivateVtbl *lpVtbl; };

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
    ICoreApplicationPrivate ICoreApplicationPrivate_iface;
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
    if (IsEqualGUID( iid, &IID_ICoreApplicationPrivate ))
    {
        impl->ICoreApplicationPrivate_iface.lpVtbl->AddRef( &impl->ICoreApplicationPrivate_iface );
        *out = &impl->ICoreApplicationPrivate_iface;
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
    WCHAR cmd_arg[2048];
    BOOL is_protocol = FALSE;
    WCHAR aumid[256], listener_title[320];
    BOOL single_instance_pkg = FALSE;
    HWND listener_hwnd = NULL;
    HRESULT hr, ro_hr;

    TRACE( "iface %p, view_source %p.\n", iface, view_source );

    if (!view_source) return E_INVALIDARG;
    if (InterlockedCompareExchange( &coreapp_running, 1, 0 ) != 0) return E_ILLEGAL_METHOD_CALL;

    extract_cmdline_launch_arg( cmd_arg, ARRAY_SIZE(cmd_arg), &is_protocol );
    TRACE( "Launch arg=%s is_protocol=%d.\n", debugstr_w( cmd_arg ), is_protocol );

    if (query_app_aumid( aumid, ARRAY_SIZE(aumid) ) && !manifest_supports_multiple_instances())
    {
        HWND existing;
        single_instance_pkg = TRUE;
        swprintf( listener_title, ARRAY_SIZE(listener_title), L"WineCoreAppActivation:%s", aumid );
        existing = FindWindowExW( HWND_MESSAGE, NULL, L"WineCoreAppActivationClass", listener_title );
        if (existing && IsWindow( existing ))
        {
            DWORD target_pid = 0;
            COPYDATASTRUCT cds;
            DWORD_PTR res = 0;

            GetWindowThreadProcessId( existing, &target_pid );
            if (target_pid) AllowSetForegroundWindow( target_pid );
            cds.dwData = is_protocol ? WINE_COPYDATA_PROTOCOL : WINE_COPYDATA_LAUNCH;
            cds.cbData = (DWORD)((wcslen( cmd_arg ) + 1) * sizeof(WCHAR));
            cds.lpData = cmd_arg;
            TRACE( "Forwarding activation (is_protocol=%d, arg=%s) to existing instance hwnd %p (pid %lu).\n",
                   is_protocol, debugstr_w( cmd_arg ), existing, target_pid );
            if (SendMessageTimeoutW( existing, WM_COPYDATA, 0, (LPARAM)&cds, SMTO_NORMAL, 5000, &res ) && res)
            {
                InterlockedExchange( &coreapp_running, 0 );
                return S_OK;
            }
        }
    }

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
    view->IWeakReferenceSource_iface.lpVtbl = &cav_wrs_vtbl;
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

    /* Step 8: Fire mainView->Activated(mainView, activatedEventArgs) */
    if (single_instance_pkg)
        listener_hwnd = create_activation_listener_window( listener_title, view );

    query_app_praid( &praid );
    {
        IActivatedEventArgs *act_args = NULL;
        HRESULT args_hr;

        if (is_protocol)
            args_hr = create_protocol_args( cmd_arg, ApplicationExecutionState_NotRunning, cw, &act_args );
        else
            args_hr = create_launch_args( praid, cmd_arg, ApplicationExecutionState_NotRunning, cw, &act_args );

        if (SUCCEEDED(args_hr) && act_args)
        {
            coreapp_dispatch_activated( view, act_args );
            IActivatedEventArgs_Release( act_args );
        }
    }

    /* Step 9: Run() */
    hr = IFrameworkView_Run( framework_view );

teardown_view:
    /* Step 10: Exiting -> Uninitialize -> teardown */
    if (listener_hwnd)
    {
        DestroyWindow( listener_hwnd );
        listener_hwnd = NULL;
    }
    coreapp_fire_exiting_once();
    IFrameworkView_Uninitialize( framework_view );
    IFrameworkView_Release( framework_view );
    framework_view = NULL;

cleanup:
    if (listener_hwnd) DestroyWindow( listener_hwnd );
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

/* Completed IAsyncOperation<AppRestartFailureReason> for ICoreApplication3 */
struct completed_restart_async
{
    IAsyncOperation_AppRestartFailureReason IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    AsyncStatus status;
    AppRestartFailureReason result;
    IAsyncOperationCompletedHandler_AppRestartFailureReason *handler;
    CRITICAL_SECTION cs;
};

static inline struct completed_restart_async *impl_from_restart_op( IAsyncOperation_AppRestartFailureReason *iface )
{
    return CONTAINING_RECORD( iface, struct completed_restart_async, IAsyncOperation_iface );
}

static inline struct completed_restart_async *impl_from_restart_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct completed_restart_async, IAsyncInfo_iface );
}

static HRESULT WINAPI restart_op_QueryInterface( IAsyncOperation_AppRestartFailureReason *iface, REFIID iid, void **out )
{
    struct completed_restart_async *impl = impl_from_restart_op( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_AppRestartFailureReason ))
    {
        *out = &impl->IAsyncOperation_iface;
        IAsyncOperation_AppRestartFailureReason_AddRef( &impl->IAsyncOperation_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( &impl->IAsyncInfo_iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI restart_op_AddRef( IAsyncOperation_AppRestartFailureReason *iface )
{
    return InterlockedIncrement( &impl_from_restart_op( iface )->ref );
}

static ULONG WINAPI restart_op_Release( IAsyncOperation_AppRestartFailureReason *iface )
{
    struct completed_restart_async *impl = impl_from_restart_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_AppRestartFailureReason_Release( impl->handler );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI restart_op_GetIids( IAsyncOperation_AppRestartFailureReason *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IAsyncOperation_AppRestartFailureReason, IID_IAsyncInfo };
    return copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI restart_op_GetRuntimeClassName( IAsyncOperation_AppRestartFailureReason *iface, HSTRING *name )
{
    return create_class_name( L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.Core.AppRestartFailureReason>", name );
}

static HRESULT WINAPI restart_op_GetTrustLevel( IAsyncOperation_AppRestartFailureReason *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI restart_op_put_Completed( IAsyncOperation_AppRestartFailureReason *iface,
                                                IAsyncOperationCompletedHandler_AppRestartFailureReason *handler )
{
    struct completed_restart_async *impl = impl_from_restart_op( iface );
    AsyncStatus st;

    EnterCriticalSection( &impl->cs );
    if (impl->handler) IAsyncOperationCompletedHandler_AppRestartFailureReason_Release( impl->handler );
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_AppRestartFailureReason_AddRef( handler );
    st = impl->status;
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        IAsyncOperation_AppRestartFailureReason_AddRef( iface );
        IAsyncOperationCompletedHandler_AppRestartFailureReason_AddRef( handler );
        IAsyncOperationCompletedHandler_AppRestartFailureReason_Invoke( handler, iface, st );
        IAsyncOperationCompletedHandler_AppRestartFailureReason_Release( handler );
        IAsyncOperation_AppRestartFailureReason_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI restart_op_get_Completed( IAsyncOperation_AppRestartFailureReason *iface,
                                                IAsyncOperationCompletedHandler_AppRestartFailureReason **handler )
{
    struct completed_restart_async *impl = impl_from_restart_op( iface );
    if (!handler) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_AppRestartFailureReason_AddRef( *handler );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI restart_op_GetResults( IAsyncOperation_AppRestartFailureReason *iface,
                                             AppRestartFailureReason *results )
{
    if (!results) return E_POINTER;
    *results = impl_from_restart_op( iface )->result;
    return S_OK;
}

static const struct IAsyncOperation_AppRestartFailureReasonVtbl restart_op_vtbl =
{
    restart_op_QueryInterface, restart_op_AddRef, restart_op_Release,
    restart_op_GetIids, restart_op_GetRuntimeClassName, restart_op_GetTrustLevel,
    restart_op_put_Completed, restart_op_get_Completed, restart_op_GetResults,
};

static HRESULT WINAPI restart_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return restart_op_QueryInterface( &impl_from_restart_info( iface )->IAsyncOperation_iface, iid, out );
}
static ULONG WINAPI restart_info_AddRef( IAsyncInfo *iface )
{
    return restart_op_AddRef( &impl_from_restart_info( iface )->IAsyncOperation_iface );
}
static ULONG WINAPI restart_info_Release( IAsyncInfo *iface )
{
    return restart_op_Release( &impl_from_restart_info( iface )->IAsyncOperation_iface );
}
static HRESULT WINAPI restart_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **iids )
{
    return restart_op_GetIids( &impl_from_restart_info( iface )->IAsyncOperation_iface, c, iids );
}
static HRESULT WINAPI restart_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return restart_op_GetRuntimeClassName( &impl_from_restart_info( iface )->IAsyncOperation_iface, name );
}
static HRESULT WINAPI restart_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *tl )
{
    return restart_op_GetTrustLevel( &impl_from_restart_info( iface )->IAsyncOperation_iface, tl );
}
static HRESULT WINAPI restart_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = impl_from_restart_info( iface )->id;
    return S_OK;
}
static HRESULT WINAPI restart_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    if (!status) return E_POINTER;
    *status = impl_from_restart_info( iface )->status;
    return S_OK;
}
static HRESULT WINAPI restart_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *err )
{
    if (!err) return E_POINTER;
    *err = S_OK;
    return S_OK;
}
static HRESULT WINAPI restart_info_Cancel( IAsyncInfo *iface ) { return S_OK; }
static HRESULT WINAPI restart_info_Close( IAsyncInfo *iface ) { return S_OK; }

static const struct IAsyncInfoVtbl restart_info_vtbl =
{
    restart_info_QueryInterface, restart_info_AddRef, restart_info_Release,
    restart_info_GetIids, restart_info_GetRuntimeClassName, restart_info_GetTrustLevel,
    restart_info_get_Id, restart_info_get_Status, restart_info_get_ErrorCode,
    restart_info_Cancel, restart_info_Close,
};

static HRESULT create_completed_restart_async( AppRestartFailureReason reason,
                                               IAsyncOperation_AppRestartFailureReason **out )
{
    struct completed_restart_async *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &restart_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &restart_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_twinapi_async_id );
    impl->status = Completed;
    impl->result = reason;
    InitializeCriticalSection( &impl->cs );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* ICoreApplication3 */
DEFINE_IINSPECTABLE( core_app3, ICoreApplication3, struct factory, IActivationFactory_iface )

static HRESULT WINAPI core_app3_RequestRestartAsync( ICoreApplication3 *iface, HSTRING launch_arguments,
                                                     IAsyncOperation_AppRestartFailureReason **operation )
{
    TRACE( "(%p, %s, %p)\n", iface, debugstr_hstring( launch_arguments ), operation );
    return create_completed_restart_async( AppRestartFailureReason_Other, operation );
}
static HRESULT WINAPI core_app3_RequestRestartForUserAsync( ICoreApplication3 *iface, IUser *user,
                                                            HSTRING launch_arguments,
                                                            IAsyncOperation_AppRestartFailureReason **operation )
{
    TRACE( "(%p, %p, %s, %p)\n", iface, user, debugstr_hstring( launch_arguments ), operation );
    return create_completed_restart_async( user ? AppRestartFailureReason_Other : AppRestartFailureReason_InvalidUser,
                                           operation );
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

struct secondary_view_ctx
{
    HANDLE ready_event;
    IFrameworkViewSource *view_source;
    ICoreApplicationView *out_view;
    HRESULT hr;
};

static DWORD WINAPI secondary_view_thread( void *param )
{
    struct secondary_view_ctx *ctx = param;
    IFrameworkViewSource *view_source = ctx->view_source;
    IFrameworkView *framework_view = NULL;
    IDispatcherQueue *dq = NULL;
    IWineCoreWindowFactory *cw_factory = NULL;
    ICoreWindow *cw = NULL;
    ICoreDispatcher *disp = NULL;
    struct core_app_view *view = NULL;
    HSTRING cw_class = NULL;
    BOOL ro_init = FALSE;
    HRESULT hr;

    if (SUCCEEDED(RoInitialize( RO_INIT_SINGLETHREADED )))
        ro_init = TRUE;

    CreateDispatcherQueueForCurrentThread( &dq );

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &cw_class );
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory( cw_class, &IID_IWineCoreWindowFactory, (void **)&cw_factory );
        WindowsDeleteString( cw_class );
    }
    if (SUCCEEDED(hr) && cw_factory)
    {
        hr = cw_factory->lpVtbl->CreateForCurrentThread( cw_factory, 800, 600, &cw );
        cw_factory->lpVtbl->Release( cw_factory );
        cw_factory = NULL;
    }

    if (SUCCEEDED(hr) && cw)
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

        if (!(view = calloc( 1, sizeof(*view) )))
            hr = E_OUTOFMEMORY;
        else
        {
            view->ICoreApplicationView_iface.lpVtbl = &cav_vtbl;
            view->ICoreApplicationView2_iface.lpVtbl = &cav2_vtbl;
            view->ICoreApplicationView3_iface.lpVtbl = &cav3_vtbl;
            view->ICoreApplicationView5_iface.lpVtbl = &cav5_vtbl;
            view->ICoreApplicationView6_iface.lpVtbl = &cav6_vtbl;
            view->IWeakReferenceSource_iface.lpVtbl = &cav_wrs_vtbl;
            view->ref = 2; /* 1 for this thread, 1 for caller */
            view->is_main = FALSE;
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
            list_add_tail( &coreapp_views, &view->global_entry );
            LeaveCriticalSection( &coreapp_cs );
            ctx->out_view = &view->ICoreApplicationView_iface;
        }
    }

    ctx->hr = hr;
    SetEvent( ctx->ready_event );

    if (SUCCEEDED(hr) && view)
    {
        if (view_source && SUCCEEDED(IFrameworkViewSource_CreateView( view_source, &framework_view )) && framework_view)
        {
            if (SUCCEEDED(IFrameworkView_Initialize( framework_view, &view->ICoreApplicationView_iface )) &&
                SUCCEEDED(IFrameworkView_SetWindow( framework_view, cw )))
            {
                IFrameworkView_Load( framework_view, NULL );
                IFrameworkView_Run( framework_view );
            }
            IFrameworkView_Uninitialize( framework_view );
            IFrameworkView_Release( framework_view );
        }
        else if (SUCCEEDED(ICoreWindow_get_Dispatcher( cw, &disp )) && disp)
        {
            ICoreDispatcher_ProcessEvents( disp, CoreProcessEventsOption_ProcessUntilQuit );
            ICoreDispatcher_Release( disp );
        }

        EnterCriticalSection( &coreapp_cs );
        list_remove( &view->global_entry );
        LeaveCriticalSection( &coreapp_cs );
        TlsSetValue( core_view_tls_index, NULL );
        ICoreApplicationView_Release( &view->ICoreApplicationView_iface );
    }

    if (view_source) IFrameworkViewSource_Release( view_source );
    if (cw) ICoreWindow_Release( cw );
    if (dq) IDispatcherQueue_Release( dq );
    if (ro_init) RoUninitialize();
    return 0;
}

static HRESULT coreapp_create_secondary_view( IFrameworkViewSource *view_source, ICoreApplicationView **out_view )
{
    struct secondary_view_ctx ctx;
    HANDLE thread;

    if (!out_view) return E_POINTER;
    *out_view = NULL;

    memset( &ctx, 0, sizeof(ctx) );
    ctx.hr = E_FAIL;
    ctx.view_source = view_source;
    if (view_source) IFrameworkViewSource_AddRef( view_source );

    if (!(ctx.ready_event = CreateEventW( NULL, TRUE, FALSE, NULL )))
    {
        if (view_source) IFrameworkViewSource_Release( view_source );
        return HRESULT_FROM_WIN32( GetLastError() );
    }

    if (!(thread = CreateThread( NULL, 0, secondary_view_thread, &ctx, 0, NULL )))
    {
        DWORD err = GetLastError();
        CloseHandle( ctx.ready_event );
        if (view_source) IFrameworkViewSource_Release( view_source );
        return HRESULT_FROM_WIN32( err );
    }

    WaitForSingleObject( ctx.ready_event, INFINITE );
    CloseHandle( ctx.ready_event );
    CloseHandle( thread );

    if (SUCCEEDED(ctx.hr))
        *out_view = ctx.out_view;
    return ctx.hr;
}

static HRESULT WINAPI core_imm_CreateNewView( ICoreImmersiveApplication *iface, HSTRING runtime_type,
                                              HSTRING entry_point, ICoreApplicationView **view )
{
    TRACE( "(%p, %s, %s, %p)\n", iface, debugstr_hstring( runtime_type ), debugstr_hstring( entry_point ), view );
    return coreapp_create_secondary_view( NULL, view );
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
    TRACE( "(%p, %p)\n", iface, view );
    return coreapp_create_secondary_view( NULL, view );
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
    TRACE( "(%p, %p, %p)\n", iface, view_source, view );
    return coreapp_create_secondary_view( view_source, view );
}

static const struct ICoreImmersiveApplication3Vtbl core_imm3_vtbl =
{
    core_imm3_QueryInterface, core_imm3_AddRef, core_imm3_Release,
    core_imm3_GetIids, core_imm3_GetRuntimeClassName, core_imm3_GetTrustLevel,
    core_imm3_CreateNewViewWithViewSource,
};

/* ICoreApplicationPrivate */
DEFINE_IINSPECTABLE( core_app_priv, ICoreApplicationPrivate, struct factory, IActivationFactory_iface )

#define DEFINE_CORE_APP_PRIV_SLOT(n) \
static HRESULT WINAPI core_app_priv_Slot##n( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 ) \
{ \
    FIXME( "ICoreApplicationPrivate::Slot%d(%p, %p, %p, %p) stub\n", n, iface, a1, a2, a3 ); \
    return E_NOTIMPL; \
}
DEFINE_CORE_APP_PRIV_SLOT(6)
static HRESULT WINAPI core_app_priv_Slot7( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 )
{
    struct factory *impl = impl_from_ICoreApplicationPrivate( iface );
    TRACE( "ICoreApplicationPrivate::get_Properties(%p, %p)\n", iface, a1 );
    return core_app_get_Properties( &impl->ICoreApplication_iface, (IPropertySet **)a1 );
}
DEFINE_CORE_APP_PRIV_SLOT(8)
DEFINE_CORE_APP_PRIV_SLOT(9)
DEFINE_CORE_APP_PRIV_SLOT(10)
static HRESULT WINAPI core_app_priv_Slot11( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 )
{
    FIXME( "ICoreApplicationPrivate::Slot11(%p, %p, %p [val=%I64x], %p) stub\n",
           iface, a1, a2, a2 ? *(UINT64 *)a2 : 0, a3 );
    if (a2) *(INT64 *)a2 = 1;
    return S_OK;
}
static HRESULT WINAPI core_app_priv_Slot12( ICoreApplicationPrivate *iface, void *a1, void *a2, void *a3 )
{
    FIXME( "ICoreApplicationPrivate::Slot12(%p, %p, %p, %p) stub\n", iface, a1, a2, a3 );
    return S_OK;
}
DEFINE_CORE_APP_PRIV_SLOT(13)
#undef DEFINE_CORE_APP_PRIV_SLOT

static const struct ICoreApplicationPrivateVtbl core_app_priv_vtbl =
{
    core_app_priv_QueryInterface, core_app_priv_AddRef, core_app_priv_Release,
    core_app_priv_GetIids, core_app_priv_GetRuntimeClassName, core_app_priv_GetTrustLevel,
    core_app_priv_Slot6, core_app_priv_Slot7, core_app_priv_Slot8, core_app_priv_Slot9,
    core_app_priv_Slot10, core_app_priv_Slot11, core_app_priv_Slot12, core_app_priv_Slot13,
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
    {&core_app_priv_vtbl},
    1,
};

IActivationFactory *core_application_factory = &factory.IActivationFactory_iface;
