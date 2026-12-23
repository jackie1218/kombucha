/* WinRT Windows.UI.ViewManagement.ApplicationView & ApplicationViewSwitcher implementation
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

static const WCHAR av_prop_name[] = L"WineApplicationView";
static const WCHAR av_orig_proc_prop_name[] = L"WineApplicationViewOrigProc";

static CRITICAL_SECTION av_global_cs;
static CRITICAL_SECTION_DEBUG av_global_cs_debug =
{
    0, 0, &av_global_cs,
    { &av_global_cs_debug.ProcessLocksList, &av_global_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": av_global_cs") }
};
static CRITICAL_SECTION av_global_cs = { &av_global_cs_debug, -1, 0, 0, 0, 0 };

static LONG next_view_id = 0;
static boolean g_terminate_on_final_close = TRUE;
static ApplicationViewWindowingMode g_launch_windowing_mode = ApplicationViewWindowingMode_Auto;
static Size g_launch_view_size = { 0.0f, 0.0f };

void application_view_get_launch_prefs( ApplicationViewWindowingMode *mode, Size *size )
{
    EnterCriticalSection( &av_global_cs );
    if (mode) *mode = g_launch_windowing_mode;
    if (size) *size = g_launch_view_size;
    LeaveCriticalSection( &av_global_cs );
}

static HRESULT av_copy_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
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

static HRESULT av_create_class_name( const WCHAR *name, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString( name, wcslen( name ), out );
}

static UINT av_get_dpi( HWND hwnd )
{
    UINT dpi = (hwnd && IsWindow( hwnd )) ? GetDpiForWindow( hwnd ) : 0;
    return dpi ? dpi : 96;
}

/* =========================================================================
 * ApplicationViewConsolidatedEventArgs
 * ========================================================================= */

struct av_consolidated_args
{
    IApplicationViewConsolidatedEventArgs IApplicationViewConsolidatedEventArgs_iface;
    IApplicationViewConsolidatedEventArgs2 IApplicationViewConsolidatedEventArgs2_iface;
    LONG ref;
    boolean is_user_initiated;
    boolean is_app_initiated;
};

static inline struct av_consolidated_args *impl_from_IApplicationViewConsolidatedEventArgs(
    IApplicationViewConsolidatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct av_consolidated_args, IApplicationViewConsolidatedEventArgs_iface );
}

static HRESULT WINAPI cons_args_QueryInterface( IApplicationViewConsolidatedEventArgs *iface, REFIID iid, void **out )
{
    struct av_consolidated_args *impl = impl_from_IApplicationViewConsolidatedEventArgs( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IApplicationViewConsolidatedEventArgs ))
    {
        *out = &impl->IApplicationViewConsolidatedEventArgs_iface;
        IApplicationViewConsolidatedEventArgs_AddRef( &impl->IApplicationViewConsolidatedEventArgs_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewConsolidatedEventArgs2 ))
    {
        *out = &impl->IApplicationViewConsolidatedEventArgs2_iface;
        IApplicationViewConsolidatedEventArgs2_AddRef( &impl->IApplicationViewConsolidatedEventArgs2_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cons_args_AddRef( IApplicationViewConsolidatedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_IApplicationViewConsolidatedEventArgs( iface )->ref );
}

static ULONG WINAPI cons_args_Release( IApplicationViewConsolidatedEventArgs *iface )
{
    struct av_consolidated_args *impl = impl_from_IApplicationViewConsolidatedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI cons_args_GetIids( IApplicationViewConsolidatedEventArgs *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IApplicationViewConsolidatedEventArgs, IID_IApplicationViewConsolidatedEventArgs2 };
    return av_copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI cons_args_GetRuntimeClassName( IApplicationViewConsolidatedEventArgs *iface, HSTRING *name )
{
    return av_create_class_name( L"Windows.UI.ViewManagement.ApplicationViewConsolidatedEventArgs", name );
}

static HRESULT WINAPI cons_args_GetTrustLevel( IApplicationViewConsolidatedEventArgs *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cons_args_get_IsUserInitiated( IApplicationViewConsolidatedEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationViewConsolidatedEventArgs( iface )->is_user_initiated;
    return S_OK;
}

static const struct IApplicationViewConsolidatedEventArgsVtbl cons_args_vtbl =
{
    cons_args_QueryInterface, cons_args_AddRef, cons_args_Release,
    cons_args_GetIids, cons_args_GetRuntimeClassName, cons_args_GetTrustLevel,
    cons_args_get_IsUserInitiated,
};

DEFINE_IINSPECTABLE( cons_args2, IApplicationViewConsolidatedEventArgs2, struct av_consolidated_args,
                     IApplicationViewConsolidatedEventArgs_iface )
static HRESULT WINAPI cons_args2_get_IsAppInitiated( IApplicationViewConsolidatedEventArgs2 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationViewConsolidatedEventArgs2( iface )->is_app_initiated;
    return S_OK;
}
static const struct IApplicationViewConsolidatedEventArgs2Vtbl cons_args2_vtbl =
{
    cons_args2_QueryInterface, cons_args2_AddRef, cons_args2_Release,
    cons_args2_GetIids, cons_args2_GetRuntimeClassName, cons_args2_GetTrustLevel,
    cons_args2_get_IsAppInitiated,
};

/* =========================================================================
 * ApplicationViewTitleBar
 * ========================================================================= */

enum avtb_color_slot
{
    AVTB_FG = 0,
    AVTB_BG,
    AVTB_BTN_FG,
    AVTB_BTN_BG,
    AVTB_BTN_HOVER_FG,
    AVTB_BTN_HOVER_BG,
    AVTB_BTN_PRESSED_FG,
    AVTB_BTN_PRESSED_BG,
    AVTB_INACTIVE_FG,
    AVTB_INACTIVE_BG,
    AVTB_BTN_INACTIVE_FG,
    AVTB_BTN_INACTIVE_BG,
    AVTB_COLOR_COUNT
};

struct av_title_bar
{
    IApplicationViewTitleBar IApplicationViewTitleBar_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IReference_Color *colors[AVTB_COLOR_COUNT];
};

static inline struct av_title_bar *impl_from_IApplicationViewTitleBar( IApplicationViewTitleBar *iface )
{
    return CONTAINING_RECORD( iface, struct av_title_bar, IApplicationViewTitleBar_iface );
}

static HRESULT WINAPI avtb_QueryInterface( IApplicationViewTitleBar *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IApplicationViewTitleBar ))
    {
        *out = iface;
        IApplicationViewTitleBar_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI avtb_AddRef( IApplicationViewTitleBar *iface )
{
    return InterlockedIncrement( &impl_from_IApplicationViewTitleBar( iface )->ref );
}

static ULONG WINAPI avtb_Release( IApplicationViewTitleBar *iface )
{
    struct av_title_bar *impl = impl_from_IApplicationViewTitleBar( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        int i;
        for (i = 0; i < AVTB_COLOR_COUNT; i++)
            if (impl->colors[i]) IReference_Color_Release( impl->colors[i] );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI avtb_GetIids( IApplicationViewTitleBar *iface, ULONG *c, IID **iids )
{
    const IID supported[] = { IID_IApplicationViewTitleBar };
    return av_copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI avtb_GetRuntimeClassName( IApplicationViewTitleBar *iface, HSTRING *name )
{
    return av_create_class_name( L"Windows.UI.ViewManagement.ApplicationViewTitleBar", name );
}

static HRESULT WINAPI avtb_GetTrustLevel( IApplicationViewTitleBar *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT avtb_put_color( struct av_title_bar *impl, enum avtb_color_slot slot, IReference_Color *val )
{
    IReference_Color *old;
    if (val) IReference_Color_AddRef( val );
    EnterCriticalSection( &impl->cs );
    old = impl->colors[slot];
    impl->colors[slot] = val;
    LeaveCriticalSection( &impl->cs );
    if (old) IReference_Color_Release( old );
    return S_OK;
}

static HRESULT avtb_get_color( struct av_title_bar *impl, enum avtb_color_slot slot, IReference_Color **val )
{
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *val = impl->colors[slot];
    if (*val) IReference_Color_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

#define DEFINE_AVTB_COLOR( name, slot ) \
static HRESULT WINAPI avtb_put_##name( IApplicationViewTitleBar *iface, IReference_Color *v ) \
{ return avtb_put_color( impl_from_IApplicationViewTitleBar( iface ), slot, v ); } \
static HRESULT WINAPI avtb_get_##name( IApplicationViewTitleBar *iface, IReference_Color **v ) \
{ return avtb_get_color( impl_from_IApplicationViewTitleBar( iface ), slot, v ); }

DEFINE_AVTB_COLOR( ForegroundColor, AVTB_FG )
DEFINE_AVTB_COLOR( BackgroundColor, AVTB_BG )
DEFINE_AVTB_COLOR( ButtonForegroundColor, AVTB_BTN_FG )
DEFINE_AVTB_COLOR( ButtonBackgroundColor, AVTB_BTN_BG )
DEFINE_AVTB_COLOR( ButtonHoverForegroundColor, AVTB_BTN_HOVER_FG )
DEFINE_AVTB_COLOR( ButtonHoverBackgroundColor, AVTB_BTN_HOVER_BG )
DEFINE_AVTB_COLOR( ButtonPressedForegroundColor, AVTB_BTN_PRESSED_FG )
DEFINE_AVTB_COLOR( ButtonPressedBackgroundColor, AVTB_BTN_PRESSED_BG )
DEFINE_AVTB_COLOR( InactiveForegroundColor, AVTB_INACTIVE_FG )
DEFINE_AVTB_COLOR( InactiveBackgroundColor, AVTB_INACTIVE_BG )
DEFINE_AVTB_COLOR( ButtonInactiveForegroundColor, AVTB_BTN_INACTIVE_FG )
DEFINE_AVTB_COLOR( ButtonInactiveBackgroundColor, AVTB_BTN_INACTIVE_BG )

static const struct IApplicationViewTitleBarVtbl avtb_vtbl =
{
    avtb_QueryInterface, avtb_AddRef, avtb_Release,
    avtb_GetIids, avtb_GetRuntimeClassName, avtb_GetTrustLevel,
    avtb_put_ForegroundColor, avtb_get_ForegroundColor,
    avtb_put_BackgroundColor, avtb_get_BackgroundColor,
    avtb_put_ButtonForegroundColor, avtb_get_ButtonForegroundColor,
    avtb_put_ButtonBackgroundColor, avtb_get_ButtonBackgroundColor,
    avtb_put_ButtonHoverForegroundColor, avtb_get_ButtonHoverForegroundColor,
    avtb_put_ButtonHoverBackgroundColor, avtb_get_ButtonHoverBackgroundColor,
    avtb_put_ButtonPressedForegroundColor, avtb_get_ButtonPressedForegroundColor,
    avtb_put_ButtonPressedBackgroundColor, avtb_get_ButtonPressedBackgroundColor,
    avtb_put_InactiveForegroundColor, avtb_get_InactiveForegroundColor,
    avtb_put_InactiveBackgroundColor, avtb_get_InactiveBackgroundColor,
    avtb_put_ButtonInactiveForegroundColor, avtb_get_ButtonInactiveForegroundColor,
    avtb_put_ButtonInactiveBackgroundColor, avtb_get_ButtonInactiveBackgroundColor,
};

/* =========================================================================
 * ApplicationView Instance & HWND Subclassing
 * ========================================================================= */

struct av_event_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

struct application_view
{
    IApplicationView IApplicationView_iface;
    IApplicationView2 IApplicationView2_iface;
    IApplicationView3 IApplicationView3_iface;
    IApplicationView4 IApplicationView4_iface;
    IApplicationView7 IApplicationView7_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct twinapi_weak_ref *weak_ref;
    LONG ref;

    CRITICAL_SECTION cs;
    HWND hwnd;
    WNDPROC orig_wndproc;
    INT32 id;
    boolean is_fullscreen;
    boolean is_screen_capture_enabled;
    boolean suppress_overlays;
    ApplicationViewBoundsMode bounds_mode;
    FullScreenSystemOverlayMode overlay_mode;
    ApplicationViewMode view_mode;
    Size preferred_min_size;
    HSTRING persisted_state_id;
    IApplicationViewTitleBar *title_bar;

    LONG_PTR saved_style;
    LONG_PTR saved_exstyle;
    RECT saved_rect;

    struct list consolidated_handlers;
    struct list visible_bounds_handlers;
    INT64 next_token;
};

static HRESULT av_add_event( struct application_view *av, struct list *head, IUnknown *handler,
                             EventRegistrationToken *token )
{
    struct av_event_entry *entry;
    if (!handler) return E_INVALIDARG;
    if (!token) return E_POINTER;
    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    IUnknown_AddRef( handler );
    EnterCriticalSection( &av->cs );
    entry->token.value = ++av->next_token;
    list_add_tail( head, &entry->entry );
    *token = entry->token;
    LeaveCriticalSection( &av->cs );
    return S_OK;
}

static HRESULT av_remove_event( struct application_view *av, struct list *head, EventRegistrationToken token )
{
    struct av_event_entry *entry;
    IUnknown *removed = NULL;
    EnterCriticalSection( &av->cs );
    LIST_FOR_EACH_ENTRY( entry, head, struct av_event_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    LeaveCriticalSection( &av->cs );
    if (removed) IUnknown_Release( removed );
    return S_OK;
}

static IUnknown **av_snapshot_events( struct application_view *av, struct list *head, size_t *out_count )
{
    struct av_event_entry *entry;
    IUnknown **arr = NULL;
    size_t count = 0, i = 0;

    EnterCriticalSection( &av->cs );
    LIST_FOR_EACH_ENTRY( entry, head, struct av_event_entry, entry ) count++;
    if (count && (arr = malloc( count * sizeof(*arr) )))
    {
        LIST_FOR_EACH_ENTRY( entry, head, struct av_event_entry, entry )
        {
            IUnknown_AddRef( entry->handler );
            arr[i++] = entry->handler;
        }
    }
    else
    {
        count = 0;
    }
    LeaveCriticalSection( &av->cs );
    *out_count = count;
    return arr;
}

static void av_fire_consolidated( struct application_view *av, boolean user_init, boolean app_init )
{
    struct av_consolidated_args *args;
    IUnknown **handlers;
    size_t count = 0, i;

    handlers = av_snapshot_events( av, &av->consolidated_handlers, &count );
    if (!count) return;

    if ((args = calloc( 1, sizeof(*args) )))
    {
        args->IApplicationViewConsolidatedEventArgs_iface.lpVtbl = &cons_args_vtbl;
        args->IApplicationViewConsolidatedEventArgs2_iface.lpVtbl = &cons_args2_vtbl;
        args->ref = 1;
        args->is_user_initiated = user_init;
        args->is_app_initiated = app_init;

        for (i = 0; i < count; i++)
        {
            ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *h =
                (ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *)handlers[i];
            ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs_Invoke(
                h, &av->IApplicationView_iface, &args->IApplicationViewConsolidatedEventArgs_iface );
            IUnknown_Release( handlers[i] );
        }
        IApplicationViewConsolidatedEventArgs_Release( &args->IApplicationViewConsolidatedEventArgs_iface );
    }
    else
    {
        for (i = 0; i < count; i++) IUnknown_Release( handlers[i] );
    }
    free( handlers );
}

static void av_fire_visible_bounds_changed( struct application_view *av )
{
    IUnknown **handlers;
    size_t count = 0, i;

    handlers = av_snapshot_events( av, &av->visible_bounds_handlers, &count );
    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_ApplicationView_IInspectable *h =
            (ITypedEventHandler_ApplicationView_IInspectable *)handlers[i];
        ITypedEventHandler_ApplicationView_IInspectable_Invoke( h, &av->IApplicationView_iface, NULL );
        IUnknown_Release( handlers[i] );
    }
    free( handlers );
}

static HWND av_get_hwnd( struct application_view *av )
{
    HWND hwnd;
    EnterCriticalSection( &av->cs );
    hwnd = av->hwnd;
    LeaveCriticalSection( &av->cs );
    return hwnd;
}

static LRESULT CALLBACK av_subclass_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct application_view *av = NULL;
    WNDPROC orig = NULL;
    LRESULT ret;

    EnterCriticalSection( &av_global_cs );
    av = (struct application_view *)GetPropW( hwnd, av_prop_name );
    orig = (WNDPROC)GetPropW( hwnd, av_orig_proc_prop_name );
    if (msg == WM_NCDESTROY)
    {
        RemovePropW( hwnd, av_prop_name );
        RemovePropW( hwnd, av_orig_proc_prop_name );
    }
    else if (av)
    {
        IApplicationView_AddRef( &av->IApplicationView_iface );
    }
    LeaveCriticalSection( &av_global_cs );

    if (!av)
        return orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                    : DefWindowProcW( hwnd, msg, wparam, lparam );

    if (msg == WM_CLOSE)
    {
        av_fire_consolidated( av, TRUE, FALSE );
        ret = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                   : DefWindowProcW( hwnd, msg, wparam, lparam );
    }
    else if (msg == WM_GETMINMAXINFO)
    {
        MINMAXINFO *mmi = (MINMAXINFO *)lparam;
        Size min_sz;

        ret = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                   : DefWindowProcW( hwnd, msg, wparam, lparam );
        EnterCriticalSection( &av->cs );
        min_sz = av->preferred_min_size;
        LeaveCriticalSection( &av->cs );

        if (min_sz.Width > 0.0f && min_sz.Height > 0.0f)
        {
            UINT dpi = av_get_dpi( hwnd );
            RECT rc = { 0, 0, (LONG)(min_sz.Width * (FLOAT)dpi / 96.0f + 0.5f),
                        (LONG)(min_sz.Height * (FLOAT)dpi / 96.0f + 0.5f) };
            AdjustWindowRectExForDpi( &rc, (DWORD)GetWindowLongPtrW( hwnd, GWL_STYLE ),
                                      FALSE, (DWORD)GetWindowLongPtrW( hwnd, GWL_EXSTYLE ), dpi );
            mmi->ptMinTrackSize.x = rc.right - rc.left;
            mmi->ptMinTrackSize.y = rc.bottom - rc.top;
        }
    }
    else if (msg == WM_SIZE || msg == WM_MOVE || msg == WM_DPICHANGED)
    {
        ret = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                   : DefWindowProcW( hwnd, msg, wparam, lparam );
        av_fire_visible_bounds_changed( av );
    }
    else if (msg == WM_NCDESTROY)
    {
        EnterCriticalSection( &av->cs );
        av->hwnd = NULL;
        av->orig_wndproc = NULL;
        LeaveCriticalSection( &av->cs );
        ret = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                   : DefWindowProcW( hwnd, msg, wparam, lparam );
    }
    else
    {
        ret = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
                   : DefWindowProcW( hwnd, msg, wparam, lparam );
    }

    IApplicationView_Release( &av->IApplicationView_iface );
    return ret;
}

static inline struct application_view *impl_from_IApplicationView( IApplicationView *iface )
{
    return CONTAINING_RECORD( iface, struct application_view, IApplicationView_iface );
}

static HRESULT WINAPI av_QueryInterface( IApplicationView *iface, REFIID iid, void **out )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IApplicationView ))
    {
        *out = &impl->IApplicationView_iface;
        IApplicationView_AddRef( &impl->IApplicationView_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationView2 ))
    {
        *out = &impl->IApplicationView2_iface;
        IApplicationView2_AddRef( &impl->IApplicationView2_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationView3 ))
    {
        *out = &impl->IApplicationView3_iface;
        IApplicationView3_AddRef( &impl->IApplicationView3_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationView4 ))
    {
        *out = &impl->IApplicationView4_iface;
        IApplicationView4_AddRef( &impl->IApplicationView4_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationView7 ))
    {
        *out = &impl->IApplicationView7_iface;
        IApplicationView7_AddRef( &impl->IApplicationView7_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IApplicationView_AddRef( &impl->IApplicationView_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI av_AddRef( IApplicationView *iface )
{
    return InterlockedIncrement( &impl_from_IApplicationView( iface )->ref );
}

static ULONG WINAPI av_Release( IApplicationView *iface )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct av_event_entry *entry, *next;

        twinapi_weak_ref_invalidate( &impl->weak_ref );

        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->consolidated_handlers, struct av_event_entry, entry )
        {
            list_remove( &entry->entry );
            IUnknown_Release( entry->handler );
            free( entry );
        }
        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->visible_bounds_handlers, struct av_event_entry, entry )
        {
            list_remove( &entry->entry );
            IUnknown_Release( entry->handler );
            free( entry );
        }
        if (impl->title_bar) IApplicationViewTitleBar_Release( impl->title_bar );
        WindowsDeleteString( impl->persisted_state_id );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI av_GetIids( IApplicationView *iface, ULONG *c, IID **iids )
{
    const IID supported[] =
    {
        IID_IApplicationView, IID_IApplicationView2, IID_IApplicationView3,
        IID_IApplicationView4, IID_IApplicationView7
    };
    return av_copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI av_GetRuntimeClassName( IApplicationView *iface, HSTRING *name )
{
    return av_create_class_name( RuntimeClass_Windows_UI_ViewManagement_ApplicationView, name );
}

static HRESULT WINAPI av_GetTrustLevel( IApplicationView *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI av_get_Orientation( IApplicationView *iface, ApplicationViewOrientation *value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    HWND hwnd;
    RECT rc = { 0 };

    if (!value) return E_POINTER;
    hwnd = av_get_hwnd( impl );
    if (hwnd && IsWindow( hwnd )) GetClientRect( hwnd, &rc );
    *value = ((rc.right - rc.left) >= (rc.bottom - rc.top)) ? ApplicationViewOrientation_Landscape
                                                            : ApplicationViewOrientation_Portrait;
    return S_OK;
}

static HRESULT WINAPI av_get_AdjacentToLeftDisplayEdge( IApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI av_get_AdjacentToRightDisplayEdge( IApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI av_get_IsFullScreen( IApplicationView *iface, boolean *value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->is_fullscreen;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI av_get_IsOnLockScreen( IApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI av_get_IsScreenCaptureEnabled( IApplicationView *iface, boolean *value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->is_screen_capture_enabled;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI av_put_IsScreenCaptureEnabled( IApplicationView *iface, boolean value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    boolean enabled = value ? TRUE : FALSE;
    HWND hwnd;

    EnterCriticalSection( &impl->cs );
    impl->is_screen_capture_enabled = enabled;
    hwnd = impl->hwnd;
    LeaveCriticalSection( &impl->cs );

    if (hwnd && IsWindow( hwnd ))
        SetWindowDisplayAffinity( hwnd, enabled ? WDA_NONE : WDA_MONITOR );
    return S_OK;
}

static HRESULT WINAPI av_put_Title( IApplicationView *iface, HSTRING value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    const WCHAR *buf = value ? WindowsGetStringRawBuffer( value, NULL ) : L"";
    HWND hwnd = av_get_hwnd( impl );
    if (hwnd && IsWindow( hwnd ))
        SetWindowTextW( hwnd, buf ? buf : L"" );
    return S_OK;
}

static HRESULT WINAPI av_get_Title( IApplicationView *iface, HSTRING *value )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    HWND hwnd;
    int len;
    WCHAR *buf;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hwnd = av_get_hwnd( impl );
    if (!hwnd || !IsWindow( hwnd ))
        return WindowsCreateString( L"", 0, value );

    len = GetWindowTextLengthW( hwnd );
    if (len <= 0) return WindowsCreateString( L"", 0, value );

    if (!(buf = malloc( (len + 1) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    len = GetWindowTextW( hwnd, buf, len + 1 );
    hr = WindowsCreateString( buf, len, value );
    free( buf );
    return hr;
}

static HRESULT WINAPI av_get_Id( IApplicationView *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationView( iface )->id;
    return S_OK;
}

static HRESULT WINAPI av_add_Consolidated(
    IApplicationView *iface,
    ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    return av_add_event( impl, &impl->consolidated_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI av_remove_Consolidated( IApplicationView *iface, EventRegistrationToken token )
{
    struct application_view *impl = impl_from_IApplicationView( iface );
    return av_remove_event( impl, &impl->consolidated_handlers, token );
}

static const struct IApplicationViewVtbl av_vtbl =
{
    av_QueryInterface, av_AddRef, av_Release,
    av_GetIids, av_GetRuntimeClassName, av_GetTrustLevel,
    av_get_Orientation, av_get_AdjacentToLeftDisplayEdge, av_get_AdjacentToRightDisplayEdge,
    av_get_IsFullScreen, av_get_IsOnLockScreen, av_get_IsScreenCaptureEnabled,
    av_put_IsScreenCaptureEnabled, av_put_Title, av_get_Title, av_get_Id,
    av_add_Consolidated, av_remove_Consolidated,
};

/* IApplicationView2 */
DEFINE_IINSPECTABLE( av2, IApplicationView2, struct application_view, IApplicationView_iface )

static HRESULT WINAPI av2_get_SuppressSystemOverlays( IApplicationView2 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationView2( iface )->suppress_overlays;
    return S_OK;
}

static HRESULT WINAPI av2_put_SuppressSystemOverlays( IApplicationView2 *iface, boolean value )
{
    impl_from_IApplicationView2( iface )->suppress_overlays = value ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI av2_get_VisibleBounds( IApplicationView2 *iface, Rect *value )
{
    struct application_view *impl = impl_from_IApplicationView2( iface );
    HWND hwnd;
    RECT rc = { 0 };
    UINT dpi;

    if (!value) return E_POINTER;
    hwnd = av_get_hwnd( impl );
    if (!hwnd || !IsWindow( hwnd ))
    {
        memset( value, 0, sizeof(*value) );
        return S_OK;
    }

    GetClientRect( hwnd, &rc );
    MapWindowPoints( hwnd, NULL, (POINT *)&rc, 2 );
    dpi = av_get_dpi( hwnd );
    value->X = (FLOAT)rc.left * 96.0f / (FLOAT)dpi;
    value->Y = (FLOAT)rc.top * 96.0f / (FLOAT)dpi;
    value->Width = (FLOAT)(rc.right - rc.left) * 96.0f / (FLOAT)dpi;
    value->Height = (FLOAT)(rc.bottom - rc.top) * 96.0f / (FLOAT)dpi;
    return S_OK;
}

static HRESULT WINAPI av2_add_VisibleBoundsChanged( IApplicationView2 *iface,
                                                    ITypedEventHandler_ApplicationView_IInspectable *handler,
                                                    EventRegistrationToken *token )
{
    struct application_view *impl = impl_from_IApplicationView2( iface );
    return av_add_event( impl, &impl->visible_bounds_handlers, (IUnknown *)handler, token );
}

static HRESULT WINAPI av2_remove_VisibleBoundsChanged( IApplicationView2 *iface, EventRegistrationToken token )
{
    struct application_view *impl = impl_from_IApplicationView2( iface );
    return av_remove_event( impl, &impl->visible_bounds_handlers, token );
}

static HRESULT WINAPI av2_SetDesiredBoundsMode( IApplicationView2 *iface, ApplicationViewBoundsMode mode,
                                                boolean *success )
{
    if (!success) return E_POINTER;
    impl_from_IApplicationView2( iface )->bounds_mode = mode;
    *success = TRUE;
    return S_OK;
}

static HRESULT WINAPI av2_get_DesiredBoundsMode( IApplicationView2 *iface, ApplicationViewBoundsMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationView2( iface )->bounds_mode;
    return S_OK;
}

static const struct IApplicationView2Vtbl av2_vtbl =
{
    av2_QueryInterface, av2_AddRef, av2_Release,
    av2_GetIids, av2_GetRuntimeClassName, av2_GetTrustLevel,
    av2_get_SuppressSystemOverlays, av2_put_SuppressSystemOverlays,
    av2_get_VisibleBounds, av2_add_VisibleBoundsChanged, av2_remove_VisibleBoundsChanged,
    av2_SetDesiredBoundsMode, av2_get_DesiredBoundsMode,
};

/* IApplicationView3 */
DEFINE_IINSPECTABLE( av3, IApplicationView3, struct application_view, IApplicationView_iface )

static HRESULT WINAPI av3_get_TitleBar( IApplicationView3 *iface, IApplicationViewTitleBar **value )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    if (!value) return E_POINTER;
    *value = NULL;

    EnterCriticalSection( &impl->cs );
    if (!impl->title_bar)
    {
        struct av_title_bar *tb = calloc( 1, sizeof(*tb) );
        if (tb)
        {
            tb->IApplicationViewTitleBar_iface.lpVtbl = &avtb_vtbl;
            tb->ref = 1;
            InitializeCriticalSection( &tb->cs );
            impl->title_bar = &tb->IApplicationViewTitleBar_iface;
        }
    }
    if (impl->title_bar)
    {
        *value = impl->title_bar;
        IApplicationViewTitleBar_AddRef( *value );
    }
    LeaveCriticalSection( &impl->cs );
    return *value ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI av3_get_FullScreenSystemOverlayMode( IApplicationView3 *iface, FullScreenSystemOverlayMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationView3( iface )->overlay_mode;
    return S_OK;
}

static HRESULT WINAPI av3_put_FullScreenSystemOverlayMode( IApplicationView3 *iface, FullScreenSystemOverlayMode value )
{
    impl_from_IApplicationView3( iface )->overlay_mode = value;
    return S_OK;
}

static HRESULT WINAPI av3_get_IsFullScreenMode( IApplicationView3 *iface, boolean *value )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *value = impl->is_fullscreen;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI av3_TryEnterFullScreenMode( IApplicationView3 *iface, boolean *success )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    MONITORINFO mi = { sizeof(mi) };
    HMONITOR hmon;
    HWND hwnd;
    LONG_PTR saved_style, saved_exstyle, style;
    RECT saved_rect;
    boolean already_fs;

    if (!success) return E_POINTER;
    *success = FALSE;

    EnterCriticalSection( &impl->cs );
    hwnd = impl->hwnd;
    already_fs = impl->is_fullscreen;
    LeaveCriticalSection( &impl->cs );

    if (!hwnd || !IsWindow( hwnd )) return S_OK;
    if (already_fs)
    {
        *success = TRUE;
        return S_OK;
    }

    saved_style = GetWindowLongPtrW( hwnd, GWL_STYLE );
    saved_exstyle = GetWindowLongPtrW( hwnd, GWL_EXSTYLE );
    GetWindowRect( hwnd, &saved_rect );

    hmon = MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST );
    if (!GetMonitorInfoW( hmon, &mi ))
    {
        mi.rcMonitor.left = 0;
        mi.rcMonitor.top = 0;
        mi.rcMonitor.right = GetSystemMetrics( SM_CXSCREEN );
        mi.rcMonitor.bottom = GetSystemMetrics( SM_CYSCREEN );
    }

    EnterCriticalSection( &impl->cs );
    if (impl->is_fullscreen)
    {
        LeaveCriticalSection( &impl->cs );
        *success = TRUE;
        return S_OK;
    }
    impl->saved_style = saved_style;
    impl->saved_exstyle = saved_exstyle;
    impl->saved_rect = saved_rect;
    impl->is_fullscreen = TRUE;
    LeaveCriticalSection( &impl->cs );

    style = (saved_style & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU))
            | WS_POPUP | WS_VISIBLE;
    SetWindowLongPtrW( hwnd, GWL_STYLE, style );
    SetWindowPos( hwnd, HWND_TOP,
                  mi.rcMonitor.left, mi.rcMonitor.top,
                  mi.rcMonitor.right - mi.rcMonitor.left,
                  mi.rcMonitor.bottom - mi.rcMonitor.top,
                  SWP_FRAMECHANGED | SWP_NOOWNERZORDER );

    *success = TRUE;
    return S_OK;
}

static HRESULT WINAPI av3_ExitFullScreenMode( IApplicationView3 *iface )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    HWND hwnd;
    LONG_PTR saved_style, saved_exstyle;
    RECT saved_rect;
    boolean was_fs;

    EnterCriticalSection( &impl->cs );
    was_fs = impl->is_fullscreen;
    hwnd = impl->hwnd;
    saved_style = impl->saved_style;
    saved_exstyle = impl->saved_exstyle;
    saved_rect = impl->saved_rect;
    if (was_fs) impl->is_fullscreen = FALSE;
    LeaveCriticalSection( &impl->cs );

    if (was_fs && hwnd && IsWindow( hwnd ))
    {
        SetWindowLongPtrW( hwnd, GWL_STYLE, saved_style );
        SetWindowLongPtrW( hwnd, GWL_EXSTYLE, saved_exstyle );
        SetWindowPos( hwnd, NULL,
                      saved_rect.left, saved_rect.top,
                      saved_rect.right - saved_rect.left,
                      saved_rect.bottom - saved_rect.top,
                      SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED );
    }
    return S_OK;
}

static HRESULT WINAPI av3_ShowStandardSystemOverlays( IApplicationView3 *iface )
{
    return S_OK;
}

static HRESULT WINAPI av3_TryResizeView( IApplicationView3 *iface, Size value, boolean *success )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    MONITORINFO mi = { sizeof(mi) };
    HMONITOR hmon;
    HWND hwnd;
    UINT dpi;
    FLOAT w, h;
    RECT rc;

    if (!success) return E_POINTER;
    *success = FALSE;
    if (value.Width <= 0.0f || value.Height <= 0.0f) return S_OK;

    w = value.Width;
    h = value.Height;
    EnterCriticalSection( &impl->cs );
    hwnd = impl->hwnd;
    if (impl->preferred_min_size.Width > 0.0f && w < impl->preferred_min_size.Width)
        w = impl->preferred_min_size.Width;
    if (impl->preferred_min_size.Height > 0.0f && h < impl->preferred_min_size.Height)
        h = impl->preferred_min_size.Height;
    LeaveCriticalSection( &impl->cs );

    if (!hwnd || !IsWindow( hwnd )) return S_OK;

    dpi = av_get_dpi( hwnd );
    hmon = MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST );
    if (GetMonitorInfoW( hmon, &mi ))
    {
        FLOAT max_w = (FLOAT)(mi.rcWork.right - mi.rcWork.left) * 96.0f / (FLOAT)dpi;
        FLOAT max_h = (FLOAT)(mi.rcWork.bottom - mi.rcWork.top) * 96.0f / (FLOAT)dpi;
        if (max_w > 0.0f && w > max_w) w = max_w;
        if (max_h > 0.0f && h > max_h) h = max_h;
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = (LONG)(w * (FLOAT)dpi / 96.0f + 0.5f);
    rc.bottom = (LONG)(h * (FLOAT)dpi / 96.0f + 0.5f);
    AdjustWindowRectExForDpi( &rc, (DWORD)GetWindowLongPtrW( hwnd, GWL_STYLE ),
                              FALSE, (DWORD)GetWindowLongPtrW( hwnd, GWL_EXSTYLE ), dpi );

    SetWindowPos( hwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                  SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
    *success = TRUE;
    return S_OK;
}

static HRESULT WINAPI av3_SetPreferredMinSize( IApplicationView3 *iface, Size size )
{
    struct application_view *impl = impl_from_IApplicationView3( iface );
    Size clamped = { 0.0f, 0.0f };

    if (size.Width > 0.0f || size.Height > 0.0f)
    {
        clamped.Width = size.Width < 192.0f ? 192.0f : (size.Width > 500.0f ? 500.0f : size.Width);
        clamped.Height = size.Height < 48.0f ? 48.0f : (size.Height > 500.0f ? 500.0f : size.Height);
    }

    EnterCriticalSection( &impl->cs );
    impl->preferred_min_size = clamped;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct IApplicationView3Vtbl av3_vtbl =
{
    av3_QueryInterface, av3_AddRef, av3_Release,
    av3_GetIids, av3_GetRuntimeClassName, av3_GetTrustLevel,
    av3_get_TitleBar, av3_get_FullScreenSystemOverlayMode, av3_put_FullScreenSystemOverlayMode,
    av3_get_IsFullScreenMode, av3_TryEnterFullScreenMode, av3_ExitFullScreenMode,
    av3_ShowStandardSystemOverlays, av3_TryResizeView, av3_SetPreferredMinSize,
};

/* IApplicationView4 */
DEFINE_IINSPECTABLE( av4, IApplicationView4, struct application_view, IApplicationView_iface )

static HRESULT WINAPI av4_get_ViewMode( IApplicationView4 *iface, ApplicationViewMode *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplicationView4( iface )->view_mode;
    return S_OK;
}

static HRESULT WINAPI av4_IsViewModeSupported( IApplicationView4 *iface, ApplicationViewMode mode, boolean *supported )
{
    if (!supported) return E_POINTER;
    *supported = (mode == ApplicationViewMode_Default || mode == ApplicationViewMode_CompactOverlay) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI av4_TryEnterViewModeAsync( IApplicationView4 *iface, ApplicationViewMode mode,
                                                 IAsyncOperation_boolean **operation )
{
    struct application_view *impl = impl_from_IApplicationView4( iface );
    boolean ok = (mode == ApplicationViewMode_Default || mode == ApplicationViewMode_CompactOverlay);
    if (ok) impl->view_mode = mode;
    return twinapi_create_completed_async_bool( ok, operation );
}

static HRESULT WINAPI av4_TryEnterViewModeWithPreferencesAsync( IApplicationView4 *iface, ApplicationViewMode mode,
                                                                IViewModePreferences *preferences,
                                                                IAsyncOperation_boolean **operation )
{
    return av4_TryEnterViewModeAsync( iface, mode, operation );
}

static HRESULT WINAPI av4_TryConsolidateAsync( IApplicationView4 *iface, IAsyncOperation_boolean **operation )
{
    struct application_view *impl = impl_from_IApplicationView4( iface );
    av_fire_consolidated( impl, FALSE, TRUE );
    return twinapi_create_completed_async_bool( TRUE, operation );
}

static const struct IApplicationView4Vtbl av4_vtbl =
{
    av4_QueryInterface, av4_AddRef, av4_Release,
    av4_GetIids, av4_GetRuntimeClassName, av4_GetTrustLevel,
    av4_get_ViewMode, av4_IsViewModeSupported, av4_TryEnterViewModeAsync,
    av4_TryEnterViewModeWithPreferencesAsync, av4_TryConsolidateAsync,
};

/* IApplicationView7 */
DEFINE_IINSPECTABLE( av7, IApplicationView7, struct application_view, IApplicationView_iface )

static HRESULT WINAPI av7_get_PersistedStateId( IApplicationView7 *iface, HSTRING *value )
{
    struct application_view *impl = impl_from_IApplicationView7( iface );
    HRESULT hr;
    if (!value) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->persisted_state_id, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI av7_put_PersistedStateId( IApplicationView7 *iface, HSTRING value )
{
    struct application_view *impl = impl_from_IApplicationView7( iface );
    HSTRING dup = NULL;
    HRESULT hr;

    if (value && FAILED(hr = WindowsDuplicateString( value, &dup ))) return hr;
    EnterCriticalSection( &impl->cs );
    WindowsDeleteString( impl->persisted_state_id );
    impl->persisted_state_id = dup;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const struct IApplicationView7Vtbl av7_vtbl =
{
    av7_QueryInterface, av7_AddRef, av7_Release,
    av7_GetIids, av7_GetRuntimeClassName, av7_GetTrustLevel,
    av7_get_PersistedStateId, av7_put_PersistedStateId,
};

static HRESULT WINAPI av_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return av_QueryInterface( &CONTAINING_RECORD( i, struct application_view, IWeakReferenceSource_iface )->IApplicationView_iface, r, o ); }
static ULONG WINAPI av_wrs_AddRef( IWeakReferenceSource *i )
{ return av_AddRef( &CONTAINING_RECORD( i, struct application_view, IWeakReferenceSource_iface )->IApplicationView_iface ); }
static ULONG WINAPI av_wrs_Release( IWeakReferenceSource *i )
{ return av_Release( &CONTAINING_RECORD( i, struct application_view, IWeakReferenceSource_iface )->IApplicationView_iface ); }
static HRESULT WINAPI av_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct application_view *av = CONTAINING_RECORD( i, struct application_view, IWeakReferenceSource_iface );
    return twinapi_weak_ref_get( &av->weak_ref, (IUnknown *)&av->IApplicationView_iface, wr );
}
static const IWeakReferenceSourceVtbl av_wrs_vtbl =
{ av_wrs_QI, av_wrs_AddRef, av_wrs_Release, av_wrs_GetWeakReference };

static HRESULT get_or_create_app_view_for_hwnd( HWND hwnd, struct application_view **out )
{
    struct application_view *av;

    if (!hwnd || !IsWindow( hwnd )) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    EnterCriticalSection( &av_global_cs );
    av = (struct application_view *)GetPropW( hwnd, av_prop_name );
    if (av)
    {
        IApplicationView_AddRef( &av->IApplicationView_iface );
        LeaveCriticalSection( &av_global_cs );
        *out = av;
        return S_OK;
    }

    if (!(av = calloc( 1, sizeof(*av) )))
    {
        LeaveCriticalSection( &av_global_cs );
        return E_OUTOFMEMORY;
    }
    av->IApplicationView_iface.lpVtbl = &av_vtbl;
    av->IApplicationView2_iface.lpVtbl = &av2_vtbl;
    av->IApplicationView3_iface.lpVtbl = &av3_vtbl;
    av->IApplicationView4_iface.lpVtbl = &av4_vtbl;
    av->IApplicationView7_iface.lpVtbl = &av7_vtbl;
    av->IWeakReferenceSource_iface.lpVtbl = &av_wrs_vtbl;
    /* Ref = 2: 1 owned by the HWND property until WM_NCDESTROY, 1 returned to caller. */
    av->ref = 2;
    av->hwnd = hwnd;
    av->id = (INT32)InterlockedIncrement( &next_view_id );
    av->is_screen_capture_enabled = TRUE;
    av->overlay_mode = FullScreenSystemOverlayMode_Standard;
    av->bounds_mode = ApplicationViewBoundsMode_UseVisible;
    av->view_mode = ApplicationViewMode_Default;
    InitializeCriticalSection( &av->cs );
    list_init( &av->consolidated_handlers );
    list_init( &av->visible_bounds_handlers );

    SetPropW( hwnd, av_prop_name, (HANDLE)av );
    if (!GetPropW( hwnd, av_orig_proc_prop_name ))
    {
        WNDPROC orig = (WNDPROC)SetWindowLongPtrW( hwnd, GWLP_WNDPROC, (LONG_PTR)av_subclass_proc );
        if (!orig)
        {
            RemovePropW( hwnd, av_prop_name );
            LeaveCriticalSection( &av_global_cs );
            IApplicationView_Release( &av->IApplicationView_iface );
            IApplicationView_Release( &av->IApplicationView_iface );
            return E_FAIL;
        }
        av->orig_wndproc = orig;
        SetPropW( hwnd, av_orig_proc_prop_name, (HANDLE)orig );
    }
    LeaveCriticalSection( &av_global_cs );

    *out = av;
    return S_OK;
}

static HRESULT get_current_corewindow_hwnd( HWND *out_hwnd )
{
    ICoreWindowStatic *cw_static = NULL;
    ICoreWindow *cw = NULL;
    ICoreWindowInterop *interop = NULL;
    HSTRING name = NULL;
    HRESULT hr;

    *out_hwnd = NULL;
    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &name );
    if (FAILED(hr)) return hr;

    hr = RoGetActivationFactory( name, &IID_ICoreWindowStatic, (void **)&cw_static );
    WindowsDeleteString( name );
    if (FAILED(hr)) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindowStatic_GetForCurrentThread( cw_static, &cw );
    ICoreWindowStatic_Release( cw_static );
    if (FAILED(hr) || !cw) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindow_QueryInterface( cw, &IID_ICoreWindowInterop, (void **)&interop );
    ICoreWindow_Release( cw );
    if (FAILED(hr)) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindowInterop_get_WindowHandle( interop, out_hwnd );
    ICoreWindowInterop_Release( interop );
    if (FAILED(hr) || !*out_hwnd) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    return S_OK;
}

/* =========================================================================
 * ApplicationView Activation Factory & Statics
 * ========================================================================= */

struct factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewStatics IApplicationViewStatics_iface;
    IApplicationViewStatics2 IApplicationViewStatics2_iface;
    IApplicationViewStatics3 IApplicationViewStatics3_iface;
    IApplicationViewStatics4 IApplicationViewStatics4_iface;
    IApplicationViewInteropStatics IApplicationViewInteropStatics_iface;
    IApplicationViewFullscreenStatics IApplicationViewFullscreenStatics_iface;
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

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewStatics ))
    {
        IApplicationViewStatics_AddRef( &impl->IApplicationViewStatics_iface );
        *out = &impl->IApplicationViewStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewStatics2 ))
    {
        IApplicationViewStatics2_AddRef( &impl->IApplicationViewStatics2_iface );
        *out = &impl->IApplicationViewStatics2_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewStatics3 ))
    {
        IApplicationViewStatics3_AddRef( &impl->IApplicationViewStatics3_iface );
        *out = &impl->IApplicationViewStatics3_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewStatics4 ))
    {
        IApplicationViewStatics4_AddRef( &impl->IApplicationViewStatics4_iface );
        *out = &impl->IApplicationViewStatics4_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewInteropStatics ))
    {
        IApplicationViewInteropStatics_AddRef( &impl->IApplicationViewInteropStatics_iface );
        *out = &impl->IApplicationViewInteropStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewFullscreenStatics ))
    {
        IApplicationViewFullscreenStatics_AddRef( &impl->IApplicationViewFullscreenStatics_iface );
        *out = &impl->IApplicationViewFullscreenStatics_iface;
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI activation_factory_Release( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI activation_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivationFactory, IID_IApplicationViewStatics, IID_IApplicationViewStatics2,
        IID_IApplicationViewStatics3, IID_IApplicationViewStatics4,
        IID_IApplicationViewInteropStatics, IID_IApplicationViewFullscreenStatics
    };
    return av_copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return av_create_class_name( RuntimeClass_Windows_UI_ViewManagement_ApplicationView, class_name );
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
    activation_factory_QueryInterface, activation_factory_AddRef, activation_factory_Release,
    activation_factory_GetIids, activation_factory_GetRuntimeClassName, activation_factory_GetTrustLevel,
    activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( statics, IApplicationViewStatics, struct factory, IActivationFactory_iface )

static HRESULT WINAPI statics_Value( IApplicationViewStatics *iface, ApplicationViewState *value )
{
    if (!value) return E_POINTER;
    *value = ApplicationViewState_FullScreenLandscape;
    return S_OK;
}

static HRESULT WINAPI statics_TryUnsnap( IApplicationViewStatics *iface, boolean *success )
{
    if (!success) return E_POINTER;
    *success = TRUE;
    return S_OK;
}

static const struct IApplicationViewStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_Value, statics_TryUnsnap,
};

DEFINE_IINSPECTABLE( statics2, IApplicationViewStatics2, struct factory, IActivationFactory_iface )

static HRESULT WINAPI statics2_GetForCurrentView( IApplicationViewStatics2 *iface, IApplicationView **current )
{
    struct application_view *av = NULL;
    HWND hwnd = NULL;
    HRESULT hr;

    TRACE( "iface %p, current %p.\n", iface, current );

    if (!current) return E_POINTER;
    *current = NULL;

    if (FAILED(hr = get_current_corewindow_hwnd( &hwnd ))) return hr;
    if (FAILED(hr = get_or_create_app_view_for_hwnd( hwnd, &av ))) return hr;

    *current = &av->IApplicationView_iface;
    return S_OK;
}

static HRESULT WINAPI statics2_get_TerminateAppOnFinalViewClose( IApplicationViewStatics2 *iface, boolean *value )
{
    if (!value) return E_POINTER;
    EnterCriticalSection( &av_global_cs );
    *value = g_terminate_on_final_close;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static HRESULT WINAPI statics2_put_TerminateAppOnFinalViewClose( IApplicationViewStatics2 *iface, boolean value )
{
    EnterCriticalSection( &av_global_cs );
    g_terminate_on_final_close = value ? TRUE : FALSE;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static const struct IApplicationViewStatics2Vtbl statics2_vtbl =
{
    statics2_QueryInterface, statics2_AddRef, statics2_Release,
    statics2_GetIids, statics2_GetRuntimeClassName, statics2_GetTrustLevel,
    statics2_GetForCurrentView, statics2_get_TerminateAppOnFinalViewClose, statics2_put_TerminateAppOnFinalViewClose,
};

DEFINE_IINSPECTABLE( statics3, IApplicationViewStatics3, struct factory, IActivationFactory_iface )

static HRESULT WINAPI statics3_get_PreferredLaunchWindowingMode( IApplicationViewStatics3 *iface,
                                                                 ApplicationViewWindowingMode *value )
{
    if (!value) return E_POINTER;
    EnterCriticalSection( &av_global_cs );
    *value = g_launch_windowing_mode;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static HRESULT WINAPI statics3_put_PreferredLaunchWindowingMode( IApplicationViewStatics3 *iface,
                                                                 ApplicationViewWindowingMode value )
{
    EnterCriticalSection( &av_global_cs );
    g_launch_windowing_mode = value;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static HRESULT WINAPI statics3_get_PreferredLaunchViewSize( IApplicationViewStatics3 *iface, Size *value )
{
    if (!value) return E_POINTER;
    EnterCriticalSection( &av_global_cs );
    *value = g_launch_view_size;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static HRESULT WINAPI statics3_put_PreferredLaunchViewSize( IApplicationViewStatics3 *iface, Size value )
{
    EnterCriticalSection( &av_global_cs );
    g_launch_view_size = value;
    LeaveCriticalSection( &av_global_cs );
    return S_OK;
}

static const struct IApplicationViewStatics3Vtbl statics3_vtbl =
{
    statics3_QueryInterface, statics3_AddRef, statics3_Release,
    statics3_GetIids, statics3_GetRuntimeClassName, statics3_GetTrustLevel,
    statics3_get_PreferredLaunchWindowingMode, statics3_put_PreferredLaunchWindowingMode,
    statics3_get_PreferredLaunchViewSize, statics3_put_PreferredLaunchViewSize,
};

DEFINE_IINSPECTABLE( statics4, IApplicationViewStatics4, struct factory, IActivationFactory_iface )

static HRESULT WINAPI statics4_ClearAllPersistedState( IApplicationViewStatics4 *iface )
{
    return S_OK;
}
static HRESULT WINAPI statics4_ClearPersistedState( IApplicationViewStatics4 *iface, HSTRING key )
{
    return S_OK;
}
static const struct IApplicationViewStatics4Vtbl statics4_vtbl =
{
    statics4_QueryInterface, statics4_AddRef, statics4_Release,
    statics4_GetIids, statics4_GetRuntimeClassName, statics4_GetTrustLevel,
    statics4_ClearAllPersistedState, statics4_ClearPersistedState,
};

DEFINE_IINSPECTABLE( interop_statics, IApplicationViewInteropStatics, struct factory, IActivationFactory_iface )

static HRESULT WINAPI interop_statics_GetApplicationViewIdForWindow( IApplicationViewInteropStatics *iface,
                                                                     ICoreWindow *window, INT32 *id )
{
    ICoreWindowInterop *interop = NULL;
    struct application_view *av = NULL;
    HWND hwnd = NULL;
    HRESULT hr;

    if (!window || !id) return E_INVALIDARG;
    *id = 0;

    hr = ICoreWindow_QueryInterface( window, &IID_ICoreWindowInterop, (void **)&interop );
    if (FAILED(hr)) return E_INVALIDARG;

    hr = ICoreWindowInterop_get_WindowHandle( interop, &hwnd );
    ICoreWindowInterop_Release( interop );
    if (FAILED(hr) || !hwnd) return E_INVALIDARG;

    if (FAILED(hr = get_or_create_app_view_for_hwnd( hwnd, &av ))) return hr;
    *id = av->id;
    IApplicationView_Release( &av->IApplicationView_iface );
    return S_OK;
}

static const struct IApplicationViewInteropStaticsVtbl interop_statics_vtbl =
{
    interop_statics_QueryInterface, interop_statics_AddRef, interop_statics_Release,
    interop_statics_GetIids, interop_statics_GetRuntimeClassName, interop_statics_GetTrustLevel,
    interop_statics_GetApplicationViewIdForWindow,
};

DEFINE_IINSPECTABLE( fs_statics, IApplicationViewFullscreenStatics, struct factory, IActivationFactory_iface )

static HRESULT WINAPI fs_statics_TryUnsnapToFullscreen( IApplicationViewFullscreenStatics *iface, boolean *success )
{
    if (!success) return E_POINTER;
    *success = TRUE;
    return S_OK;
}

static const struct IApplicationViewFullscreenStaticsVtbl fs_statics_vtbl =
{
    fs_statics_QueryInterface, fs_statics_AddRef, fs_statics_Release,
    fs_statics_GetIids, fs_statics_GetRuntimeClassName, fs_statics_GetTrustLevel,
    fs_statics_TryUnsnapToFullscreen,
};

static struct factory factory =
{
    {&activation_factory_vtbl},
    {&statics_vtbl},
    {&statics2_vtbl},
    {&statics3_vtbl},
    {&statics4_vtbl},
    {&interop_statics_vtbl},
    {&fs_statics_vtbl},
    1,
};

IActivationFactory *application_view_factory = &factory.IActivationFactory_iface;

/* =========================================================================
 * ApplicationViewSwitcher Activation Factory
 * ========================================================================= */

struct switcher_factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewSwitcherStatics IApplicationViewSwitcherStatics_iface;
    IApplicationViewSwitcherStatics2 IApplicationViewSwitcherStatics2_iface;
    IApplicationViewSwitcherStatics3 IApplicationViewSwitcherStatics3_iface;
    LONG ref;
};

static inline struct switcher_factory *impl_from_sw_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct switcher_factory, IActivationFactory_iface );
}

static HRESULT WINAPI sw_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct switcher_factory *impl = impl_from_sw_factory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewSwitcherStatics ))
    {
        *out = &impl->IApplicationViewSwitcherStatics_iface;
        IApplicationViewSwitcherStatics_AddRef( &impl->IApplicationViewSwitcherStatics_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewSwitcherStatics2 ))
    {
        *out = &impl->IApplicationViewSwitcherStatics2_iface;
        IApplicationViewSwitcherStatics2_AddRef( &impl->IApplicationViewSwitcherStatics2_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IApplicationViewSwitcherStatics3 ))
    {
        *out = &impl->IApplicationViewSwitcherStatics3_iface;
        IApplicationViewSwitcherStatics3_AddRef( &impl->IApplicationViewSwitcherStatics3_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sw_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_sw_factory( iface )->ref );
}
static ULONG WINAPI sw_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_sw_factory( iface )->ref );
}
static HRESULT WINAPI sw_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivationFactory, IID_IApplicationViewSwitcherStatics,
        IID_IApplicationViewSwitcherStatics2, IID_IApplicationViewSwitcherStatics3
    };
    return av_copy_iids( supported, ARRAY_SIZE(supported), c, iids );
}
static HRESULT WINAPI sw_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return av_create_class_name( RuntimeClass_Windows_UI_ViewManagement_ApplicationViewSwitcher, name );
}
static HRESULT WINAPI sw_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *tl )
{
    if (!tl) return E_INVALIDARG;
    *tl = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI sw_factory_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}
static const struct IActivationFactoryVtbl sw_factory_vtbl =
{
    sw_factory_QueryInterface, sw_factory_AddRef, sw_factory_Release,
    sw_factory_GetIids, sw_factory_GetRuntimeClassName, sw_factory_GetTrustLevel,
    sw_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( sw1, IApplicationViewSwitcherStatics, struct switcher_factory, IActivationFactory_iface )
static HRESULT WINAPI sw1_DisableShowingMainViewOnActivation( IApplicationViewSwitcherStatics *iface )
{ return S_OK; }
static HRESULT WINAPI sw1_TryShowAsStandaloneAsync( IApplicationViewSwitcherStatics *iface, INT32 view_id,
                                                    IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }
static HRESULT WINAPI sw1_TryShowAsStandaloneWithSizePreferenceAsync( IApplicationViewSwitcherStatics *iface,
                                                                      INT32 view_id, ViewSizePreference pref,
                                                                      IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }
static HRESULT WINAPI sw1_TryShowAsStandaloneWithAnchorViewAndSizePreferenceAsync(
    IApplicationViewSwitcherStatics *iface, INT32 view_id, ViewSizePreference pref,
    INT32 anchor_id, ViewSizePreference anchor_pref, IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }
static HRESULT WINAPI sw1_SwitchAsync( IApplicationViewSwitcherStatics *iface, INT32 view_id, IAsyncAction **op )
{ return twinapi_create_completed_async_action( S_OK, op ); }
static HRESULT WINAPI sw1_SwitchFromViewAsync( IApplicationViewSwitcherStatics *iface, INT32 to_id, INT32 from_id,
                                               IAsyncAction **op )
{ return twinapi_create_completed_async_action( S_OK, op ); }
static HRESULT WINAPI sw1_SwitchFromViewWithOptionsAsync( IApplicationViewSwitcherStatics *iface, INT32 to_id,
                                                          INT32 from_id, ApplicationViewSwitchingOptions opts,
                                                          IAsyncAction **op )
{ return twinapi_create_completed_async_action( S_OK, op ); }
static HRESULT WINAPI sw1_PrepareForCustomAnimatedSwitchAsync( IApplicationViewSwitcherStatics *iface, INT32 to_id,
                                                               INT32 from_id, ApplicationViewSwitchingOptions opts,
                                                               IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }

static const struct IApplicationViewSwitcherStaticsVtbl sw1_vtbl =
{
    sw1_QueryInterface, sw1_AddRef, sw1_Release,
    sw1_GetIids, sw1_GetRuntimeClassName, sw1_GetTrustLevel,
    sw1_DisableShowingMainViewOnActivation, sw1_TryShowAsStandaloneAsync,
    sw1_TryShowAsStandaloneWithSizePreferenceAsync,
    sw1_TryShowAsStandaloneWithAnchorViewAndSizePreferenceAsync,
    sw1_SwitchAsync, sw1_SwitchFromViewAsync, sw1_SwitchFromViewWithOptionsAsync,
    sw1_PrepareForCustomAnimatedSwitchAsync,
};

DEFINE_IINSPECTABLE( sw2, IApplicationViewSwitcherStatics2, struct switcher_factory, IActivationFactory_iface )
static HRESULT WINAPI sw2_DisableSystemViewActivationPolicy( IApplicationViewSwitcherStatics2 *iface )
{ return S_OK; }
static const struct IApplicationViewSwitcherStatics2Vtbl sw2_vtbl =
{
    sw2_QueryInterface, sw2_AddRef, sw2_Release,
    sw2_GetIids, sw2_GetRuntimeClassName, sw2_GetTrustLevel,
    sw2_DisableSystemViewActivationPolicy,
};

DEFINE_IINSPECTABLE( sw3, IApplicationViewSwitcherStatics3, struct switcher_factory, IActivationFactory_iface )
static HRESULT WINAPI sw3_TryShowAsViewModeAsync( IApplicationViewSwitcherStatics3 *iface, INT32 view_id,
                                                  ApplicationViewMode mode, IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }
static HRESULT WINAPI sw3_TryShowAsViewModeWithPreferencesAsync( IApplicationViewSwitcherStatics3 *iface, INT32 view_id,
                                                                 ApplicationViewMode mode,
                                                                 IViewModePreferences *prefs,
                                                                 IAsyncOperation_boolean **op )
{ return twinapi_create_completed_async_bool( TRUE, op ); }
static const struct IApplicationViewSwitcherStatics3Vtbl sw3_vtbl =
{
    sw3_QueryInterface, sw3_AddRef, sw3_Release,
    sw3_GetIids, sw3_GetRuntimeClassName, sw3_GetTrustLevel,
    sw3_TryShowAsViewModeAsync, sw3_TryShowAsViewModeWithPreferencesAsync,
};

static struct switcher_factory switcher_factory =
{
    {&sw_factory_vtbl},
    {&sw1_vtbl},
    {&sw2_vtbl},
    {&sw3_vtbl},
    1,
};

IActivationFactory *application_view_switcher_factory = &switcher_factory.IActivationFactory_iface;
