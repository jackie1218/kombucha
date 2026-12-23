/* WinRT Windows.UI.Xaml Application, Window & DispatcherTimer Implementation
 *
 * Copyright (C) 2026 Kombucha contributors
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
#include "winternl.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ICoreWindowInterop {45d64a29-a63e-4cb6-b498-5781d298cb4f} */
static const GUID IID_ICoreWindowInterop_local =
    { 0x45d64a29, 0xa63e, 0x4cb6, { 0xb4, 0x98, 0x57, 0x81, 0xd2, 0x98, 0xcb, 0x4f } };

typedef struct ICoreWindowInteropLocal ICoreWindowInteropLocal;
typedef struct ICoreWindowInteropLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ICoreWindowInteropLocal *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( ICoreWindowInteropLocal *This );
    ULONG   (STDMETHODCALLTYPE *Release)( ICoreWindowInteropLocal *This );
    HRESULT (STDMETHODCALLTYPE *get_WindowHandle)( ICoreWindowInteropLocal *This, HWND *hwnd );
    HRESULT (STDMETHODCALLTYPE *put_MessageHandled)( ICoreWindowInteropLocal *This, boolean value );
} ICoreWindowInteropLocalVtbl;
struct ICoreWindowInteropLocal { const ICoreWindowInteropLocalVtbl *lpVtbl; };

/* ILaunchActivatedEventArgs {fbc93e26-a14a-4b4f-82b0-33bed920af52} */
static const GUID IID_ILaunchActivatedEventArgs_local =
    { 0xfbc93e26, 0xa14a, 0x4b4f, { 0x82, 0xb0, 0x33, 0xbe, 0xd9, 0x20, 0xaf, 0x52 } };

typedef struct ILaunchActivatedEventArgsLocal ILaunchActivatedEventArgsLocal;
typedef struct ILaunchActivatedEventArgsLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ILaunchActivatedEventArgsLocal *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( ILaunchActivatedEventArgsLocal *This );
    ULONG   (STDMETHODCALLTYPE *Release)( ILaunchActivatedEventArgsLocal *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ILaunchActivatedEventArgsLocal *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ILaunchActivatedEventArgsLocal *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ILaunchActivatedEventArgsLocal *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *get_Arguments)( ILaunchActivatedEventArgsLocal *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *get_TileId)( ILaunchActivatedEventArgsLocal *This, HSTRING *value );
} ILaunchActivatedEventArgsLocalVtbl;
struct ILaunchActivatedEventArgsLocal { const ILaunchActivatedEventArgsLocalVtbl *lpVtbl; };

/* Global current Application & Window */
static struct xaml_application *g_current_app = NULL;
static struct xaml_window *g_current_window = NULL;

static void release_current_app( void )
{
    if (g_current_app)
    {
        struct xaml_application *old = g_current_app;
        g_current_app = NULL;
        IInspectable_Release( old->obj.outer ? old->obj.outer : (IInspectable *)&old->IApplication_iface );
    }
}

struct xaml_application *xaml_get_current_application( void )
{
    return g_current_app;
}

struct xaml_window *xaml_get_current_window( void )
{
    return g_current_window;
}

/* ============================================================================
 * Fallback LaunchActivatedEventArgs (when CoreApplicationView passes generic args)
 * ============================================================================ */
struct xaml_launch_args
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    ILaunchActivatedEventArgsLocal ILaunchActivatedEventArgs_iface;
    LONG ref;
    HSTRING args;
    HSTRING tile_id;
    ApplicationExecutionState prev_state;
};

static inline struct xaml_launch_args *largs_from_act( IActivatedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_launch_args, IActivatedEventArgs_iface ); }

static HRESULT WINAPI largs_QI( IActivatedEventArgs *iface, REFIID riid, void **out )
{
    struct xaml_launch_args *impl = largs_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivatedEventArgs ))
    { *out = &impl->IActivatedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_ILaunchActivatedEventArgs_local ))
    { *out = &impl->ILaunchActivatedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI largs_AddRef( IActivatedEventArgs *i ) { return InterlockedIncrement( &largs_from_act( i )->ref ); }
static ULONG WINAPI largs_Release( IActivatedEventArgs *i )
{
    struct xaml_launch_args *impl = largs_from_act( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->args) WindowsDeleteString( impl->args );
        if (impl->tile_id) WindowsDeleteString( impl->tile_id );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI largs_GetIids( IActivatedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI largs_GetRuntimeClassName( IActivatedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.ApplicationModel.Activation.LaunchActivatedEventArgs", 60, n ); }
static HRESULT WINAPI largs_GetTrustLevel( IActivatedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI largs_get_Kind( IActivatedEventArgs *i, ActivationKind *v ) { *v = ActivationKind_Launch; return S_OK; }
static HRESULT WINAPI largs_get_PreviousExecutionState( IActivatedEventArgs *i, ApplicationExecutionState *v )
{ *v = largs_from_act( i )->prev_state; return S_OK; }
static HRESULT WINAPI largs_get_SplashScreen( IActivatedEventArgs *i, ISplashScreen **v ) { *v = NULL; return S_OK; }

static const IActivatedEventArgsVtbl largs_act_vtbl =
{
    largs_QI, largs_AddRef, largs_Release, largs_GetIids, largs_GetRuntimeClassName, largs_GetTrustLevel,
    largs_get_Kind, largs_get_PreviousExecutionState, largs_get_SplashScreen,
};

static inline struct xaml_launch_args *largs_from_launch( ILaunchActivatedEventArgsLocal *i )
{ return CONTAINING_RECORD( i, struct xaml_launch_args, ILaunchActivatedEventArgs_iface ); }
static HRESULT WINAPI largs_l_QI( ILaunchActivatedEventArgsLocal *i, REFIID r, void **o ) { return largs_QI( &largs_from_launch( i )->IActivatedEventArgs_iface, r, o ); }
static ULONG WINAPI largs_l_AddRef( ILaunchActivatedEventArgsLocal *i ) { return largs_AddRef( &largs_from_launch( i )->IActivatedEventArgs_iface ); }
static ULONG WINAPI largs_l_Release( ILaunchActivatedEventArgsLocal *i ) { return largs_Release( &largs_from_launch( i )->IActivatedEventArgs_iface ); }
static HRESULT WINAPI largs_l_GetIids( ILaunchActivatedEventArgsLocal *i, ULONG *c, IID **id ) { return largs_GetIids( &largs_from_launch( i )->IActivatedEventArgs_iface, c, id ); }
static HRESULT WINAPI largs_l_GetRuntimeClassName( ILaunchActivatedEventArgsLocal *i, HSTRING *n ) { return largs_GetRuntimeClassName( &largs_from_launch( i )->IActivatedEventArgs_iface, n ); }
static HRESULT WINAPI largs_l_GetTrustLevel( ILaunchActivatedEventArgsLocal *i, TrustLevel *t ) { return largs_GetTrustLevel( &largs_from_launch( i )->IActivatedEventArgs_iface, t ); }
static HRESULT WINAPI largs_l_get_Arguments( ILaunchActivatedEventArgsLocal *i, HSTRING *v )
{ return WindowsDuplicateString( largs_from_launch( i )->args, v ); }
static HRESULT WINAPI largs_l_get_TileId( ILaunchActivatedEventArgsLocal *i, HSTRING *v )
{ return WindowsDuplicateString( largs_from_launch( i )->tile_id, v ); }

static const ILaunchActivatedEventArgsLocalVtbl largs_launch_vtbl =
{
    largs_l_QI, largs_l_AddRef, largs_l_Release, largs_l_GetIids, largs_l_GetRuntimeClassName, largs_l_GetTrustLevel,
    largs_l_get_Arguments, largs_l_get_TileId,
};

static IInspectable *create_launch_args( void )
{
    struct xaml_launch_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IActivatedEventArgs_iface.lpVtbl = &largs_act_vtbl;
    a->ILaunchActivatedEventArgs_iface.lpVtbl = &largs_launch_vtbl;
    a->ref = 1;
    a->prev_state = ApplicationExecutionState_NotRunning;
    WindowsCreateString( L"", 0, &a->args );
    WindowsCreateString( L"App", 3, &a->tile_id );
    return (IInspectable *)&a->ILaunchActivatedEventArgs_iface;
}

/* ============================================================================
 * DebugSettings
 * ============================================================================ */
struct xaml_debug_settings
{
    IDebugSettings IDebugSettings_iface;
    LONG ref;
    boolean enable_frame_rate_counter;
    boolean is_binding_tracing_enabled;
    boolean is_overdraw_heat_map_enabled;
};

static inline struct xaml_debug_settings *dbg_from_iface( IDebugSettings *i )
{ return CONTAINING_RECORD( i, struct xaml_debug_settings, IDebugSettings_iface ); }

static HRESULT WINAPI dbg_QI( IDebugSettings *iface, REFIID riid, void **out )
{
    struct xaml_debug_settings *impl = dbg_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IDebugSettings ))
    { *out = &impl->IDebugSettings_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dbg_AddRef( IDebugSettings *i ) { return InterlockedIncrement( &dbg_from_iface( i )->ref ); }
static ULONG WINAPI dbg_Release( IDebugSettings *i )
{
    struct xaml_debug_settings *impl = dbg_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI dbg_GetIids( IDebugSettings *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dbg_GetRuntimeClassName( IDebugSettings *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DebugSettings, wcslen( RuntimeClass_Windows_UI_Xaml_DebugSettings ), n ); }
static HRESULT WINAPI dbg_GetTrustLevel( IDebugSettings *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dbg_get_EnableFrameRateCounter( IDebugSettings *i, boolean *v ) { *v = dbg_from_iface( i )->enable_frame_rate_counter; return S_OK; }
static HRESULT WINAPI dbg_put_EnableFrameRateCounter( IDebugSettings *i, boolean v ) { dbg_from_iface( i )->enable_frame_rate_counter = v; return S_OK; }
static HRESULT WINAPI dbg_get_IsBindingTracingEnabled( IDebugSettings *i, boolean *v ) { *v = dbg_from_iface( i )->is_binding_tracing_enabled; return S_OK; }
static HRESULT WINAPI dbg_put_IsBindingTracingEnabled( IDebugSettings *i, boolean v ) { dbg_from_iface( i )->is_binding_tracing_enabled = v; return S_OK; }
static HRESULT WINAPI dbg_get_IsOverdrawHeatMapEnabled( IDebugSettings *i, boolean *v ) { *v = dbg_from_iface( i )->is_overdraw_heat_map_enabled; return S_OK; }
static HRESULT WINAPI dbg_put_IsOverdrawHeatMapEnabled( IDebugSettings *i, boolean v ) { dbg_from_iface( i )->is_overdraw_heat_map_enabled = v; return S_OK; }
static const IDebugSettingsVtbl dbg_vtbl =
{
    dbg_QI, dbg_AddRef, dbg_Release, dbg_GetIids, dbg_GetRuntimeClassName, dbg_GetTrustLevel,
    dbg_get_EnableFrameRateCounter, dbg_put_EnableFrameRateCounter,
    dbg_get_IsBindingTracingEnabled, dbg_put_IsBindingTracingEnabled,
    dbg_get_IsOverdrawHeatMapEnabled, dbg_put_IsOverdrawHeatMapEnabled,
};

static IDebugSettings *create_debug_settings( void )
{
    struct xaml_debug_settings *d = calloc( 1, sizeof(*d) );
    if (!d) return NULL;
    d->IDebugSettings_iface.lpVtbl = &dbg_vtbl;
    d->ref = 1;
    return &d->IDebugSettings_iface;
}

/* ============================================================================
 * WindowCreatedEventArgs & ApplicationInitializationCallbackParams
 * ============================================================================ */
struct xaml_window_created_args
{
    IWindowCreatedEventArgs IWindowCreatedEventArgs_iface;
    LONG ref;
    IWindow *window;
};
static inline struct xaml_window_created_args *wca_from_iface( IWindowCreatedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_window_created_args, IWindowCreatedEventArgs_iface ); }
static HRESULT WINAPI wca_QI( IWindowCreatedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IWindowCreatedEventArgs ))
    { *o = i; InterlockedIncrement( &wca_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI wca_AddRef( IWindowCreatedEventArgs *i ) { return InterlockedIncrement( &wca_from_iface( i )->ref ); }
static ULONG WINAPI wca_Release( IWindowCreatedEventArgs *i )
{
    struct xaml_window_created_args *impl = wca_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->window) IWindow_Release( impl->window ); free( impl ); }
    return ref;
}
static HRESULT WINAPI wca_GetIids( IWindowCreatedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI wca_GetRuntimeClassName( IWindowCreatedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_WindowCreatedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_WindowCreatedEventArgs ), n ); }
static HRESULT WINAPI wca_GetTrustLevel( IWindowCreatedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wca_get_Window( IWindowCreatedEventArgs *i, IWindow **v )
{
    struct xaml_window_created_args *impl = wca_from_iface( i );
    *v = impl->window;
    if (*v) IWindow_AddRef( *v );
    return S_OK;
}
static const IWindowCreatedEventArgsVtbl wca_vtbl = { wca_QI, wca_AddRef, wca_Release, wca_GetIids, wca_GetRuntimeClassName, wca_GetTrustLevel, wca_get_Window };

static IWindowCreatedEventArgs *create_window_created_args( IWindow *win )
{
    struct xaml_window_created_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IWindowCreatedEventArgs_iface.lpVtbl = &wca_vtbl;
    a->ref = 1;
    a->window = win;
    if (win) IWindow_AddRef( win );
    return &a->IWindowCreatedEventArgs_iface;
}

/* ApplicationInitializationCallbackParams */
static HRESULT WINAPI aicp_QI( IApplicationInitializationCallbackParams *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IApplicationInitializationCallbackParams ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI aicp_AddRef( IApplicationInitializationCallbackParams *i ) { return 2; }
static ULONG WINAPI aicp_Release( IApplicationInitializationCallbackParams *i ) { return 1; }
static HRESULT WINAPI aicp_GetIids( IApplicationInitializationCallbackParams *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI aicp_GetRuntimeClassName( IApplicationInitializationCallbackParams *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_ApplicationInitializationCallbackParams, wcslen( RuntimeClass_Windows_UI_Xaml_ApplicationInitializationCallbackParams ), n ); }
static HRESULT WINAPI aicp_GetTrustLevel( IApplicationInitializationCallbackParams *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IApplicationInitializationCallbackParamsVtbl aicp_vtbl = { aicp_QI, aicp_AddRef, aicp_Release, aicp_GetIids, aicp_GetRuntimeClassName, aicp_GetTrustLevel };
static IApplicationInitializationCallbackParams aicp_singleton = { &aicp_vtbl };

/* ============================================================================
 * Window (IWindow, IWindow2, IWindow3, IWindow4, IWindowStatics)
 * ============================================================================ */
static inline struct xaml_window *win_from_iface( IWindow *i )
{ return CONTAINING_RECORD( i, struct xaml_window, IWindow_iface ); }

static void update_window_bounds_from_hwnd( struct xaml_window *win )
{
    if (win->hwnd && IsWindow( win->hwnd ))
    {
        RECT rc;
        if (GetClientRect( win->hwnd, &rc ))
        {
            win->bounds.X = 0.0f;
            win->bounds.Y = 0.0f;
            win->bounds.Width = (FLOAT)(rc.right - rc.left);
            win->bounds.Height = (FLOAT)(rc.bottom - rc.top);
        }
    }
    else if (win->core_window)
    {
        ICoreWindow_get_Bounds( win->core_window, &win->bounds );
    }
    if (win->bounds.Width <= 0.0f) win->bounds.Width = 1024.0f;
    if (win->bounds.Height <= 0.0f) win->bounds.Height = 768.0f;
}

HRESULT xaml_window_perform_layout( struct xaml_window *win )
{
    static int s_layout_depth = 0;
    Size avail;
    Rect final_rc;
    int pass;

    if (!win || !win->content) return S_OK;
    if (s_layout_depth > 0) return S_OK;
    s_layout_depth++;

    update_window_bounds_from_hwnd( win );

    avail.Width = win->bounds.Width;
    avail.Height = win->bounds.Height;
    final_rc.X = 0.0f;
    final_rc.Y = 0.0f;
    final_rc.Width = win->bounds.Width;
    final_rc.Height = win->bounds.Height;

    for (pass = 0; pass < 3; pass++)
    {
        struct xaml_uielement *root_u = xaml_uielement_from_inspectable( (IInspectable *)win->content );
        if (root_u)
        {
            xaml_frameworkelement_fire_loading_tree( root_u );
            xaml_vsm_evaluate_adaptive_triggers( root_u, win->bounds.Width, win->bounds.Height );
        }

        IUIElement_Measure( win->content, avail );
        IUIElement_Arrange( win->content, final_rc );
        win->layout_dirty = FALSE;
        xaml_popup_layout_open( win );
        if (win->activated && root_u)
        {
            xaml_frameworkelement_fire_loaded_tree( root_u );
            xaml_frameworkelement_notify_effective_viewport_tree( root_u, 0.0f, 0.0f, final_rc );
            xaml_frameworkelement_fire_layout_updated_tree( root_u );
        }
        if (!win->layout_dirty) break;
    }

    s_layout_depth--;
    return S_OK;
}

void xaml_window_schedule_render( struct xaml_window *win, BOOL layout_dirty )
{
    const struct xaml_render_backend *rb;
    if (!win) return;
    if (layout_dirty) win->layout_dirty = TRUE;
    win->render_dirty = TRUE;
    if (!win->activated) return;

    if (win->hwnd && IsWindow( win->hwnd ))
    {
        rb = xaml_get_render_backend();
        if (rb && rb->invalidate_window) rb->invalidate_window( win );
        else InvalidateRect( win->hwnd, NULL, FALSE );
        return;
    }

    if (layout_dirty) xaml_window_perform_layout( win );
    rb = xaml_get_render_backend();
    if (rb && rb->invalidate_window) rb->invalidate_window( win );
}

void xaml_window_request_layout_and_render( struct xaml_window *win )
{
    const struct xaml_render_backend *rb;
    if (!win) return;
    win->layout_dirty = TRUE;
    win->render_dirty = TRUE;
    if (!win->activated) return;

    if (win->hwnd && IsWindow( win->hwnd ))
    {
        rb = xaml_get_render_backend();
        if (rb && rb->invalidate_window) rb->invalidate_window( win );
        else InvalidateRect( win->hwnd, NULL, FALSE );
        return;
    }

    xaml_window_perform_layout( win );
    rb = xaml_get_render_backend();
    if (rb)
    {
        if (rb->invalidate_window) rb->invalidate_window( win );
        if (rb->render_window) rb->render_window( win );
    }
}

static HRESULT WINAPI win_QI( IWindow *iface, REFIID riid, void **out )
{
    struct xaml_window *impl = win_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IWindow ))
    { *out = &impl->IWindow_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_IWindow2 )) { *out = &impl->IWindow2_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_IWindow3 )) { *out = &impl->IWindow3_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_IWindow4 )) { *out = &impl->IWindow4_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_IWeakReferenceSource )) { *out = &impl->IWeakReferenceSource_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}

static ULONG WINAPI win_AddRef( IWindow *iface ) { return InterlockedIncrement( &win_from_iface( iface )->ref ); }

static ULONG WINAPI win_Release( IWindow *iface )
{
    struct xaml_window *impl = win_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        const struct xaml_render_backend *rb = xaml_get_render_backend();
        xaml_generic_weak_ref_invalidate( &impl->weak_ref );
        if (rb && rb->destroy_window) rb->destroy_window( impl );
        if (g_current_window == impl) g_current_window = NULL;
        if (impl->content) IUIElement_Release( impl->content );
        if (impl->title_bar) IUIElement_Release( impl->title_bar );
        if (impl->xaml_root) IXamlRoot_Release( impl->xaml_root );
        if (impl->compositor) __x_ABI_CWindows_CUI_CComposition_CICompositor_Release( impl->compositor );
        if (impl->dispatcher) ICoreDispatcher_Release( impl->dispatcher );
        if (impl->core_window) ICoreWindow_Release( impl->core_window );
        xaml_event_list_destroy( &impl->ev_activated );
        xaml_event_list_destroy( &impl->ev_closed );
        xaml_event_list_destroy( &impl->ev_size_changed );
        xaml_event_list_destroy( &impl->ev_visibility_changed );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI win_GetIids( IWindow *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI win_GetRuntimeClassName( IWindow *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Window, wcslen( RuntimeClass_Windows_UI_Xaml_Window ), n ); }
static HRESULT WINAPI win_GetTrustLevel( IWindow *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI win_get_Bounds( IWindow *iface, Rect *value )
{
    struct xaml_window *impl = win_from_iface( iface );
    if (!value) return E_POINTER;
    update_window_bounds_from_hwnd( impl );
    *value = impl->bounds;
    return S_OK;
}

static HRESULT WINAPI win_get_Visible( IWindow *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = win_from_iface( iface )->visible;
    return S_OK;
}

static HRESULT WINAPI win_get_Content( IWindow *iface, IUIElement **value )
{
    struct xaml_window *impl = win_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->content;
    if (*value) IUIElement_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI win_put_Content( IWindow *iface, IUIElement *value )
{
    struct xaml_window *impl = win_from_iface( iface );
    struct xaml_uielement *ui;

    TRACE( "window %p content %p\n", impl, value );
    if (impl->content) IUIElement_Release( impl->content );
    impl->content = value;
    if (value)
    {
        IUIElement_AddRef( value );
        ui = xaml_uielement_from_inspectable( (IInspectable *)value );
        if (ui && impl->xaml_root)
        {
            if (ui->xaml_root) IXamlRoot_Release( ui->xaml_root );
            ui->xaml_root = impl->xaml_root;
            IXamlRoot_AddRef( impl->xaml_root );
        }
        if (impl->activated && ui)
            xaml_frameworkelement_fire_loaded_tree( ui );
    }
    xaml_window_request_layout_and_render( impl );
    return S_OK;
}

static HRESULT WINAPI win_get_CoreWindow( IWindow *iface, ICoreWindow **value )
{
    struct xaml_window *impl = win_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->core_window;
    if (*value) ICoreWindow_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI win_get_Dispatcher( IWindow *iface, ICoreDispatcher **value )
{
    struct xaml_window *impl = win_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->dispatcher;
    if (*value) ICoreDispatcher_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI win_add_Activated( IWindow *iface, IWindowActivatedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &win_from_iface( iface )->ev_activated, (IUnknown *)h, t ); }
static HRESULT WINAPI win_remove_Activated( IWindow *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &win_from_iface( iface )->ev_activated, t ); }
static HRESULT WINAPI win_add_Closed( IWindow *iface, IWindowClosedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &win_from_iface( iface )->ev_closed, (IUnknown *)h, t ); }
static HRESULT WINAPI win_remove_Closed( IWindow *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &win_from_iface( iface )->ev_closed, t ); }
static HRESULT WINAPI win_add_SizeChanged( IWindow *iface, IWindowSizeChangedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &win_from_iface( iface )->ev_size_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI win_remove_SizeChanged( IWindow *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &win_from_iface( iface )->ev_size_changed, t ); }
static HRESULT WINAPI win_add_VisibilityChanged( IWindow *iface, IWindowVisibilityChangedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &win_from_iface( iface )->ev_visibility_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI win_remove_VisibilityChanged( IWindow *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &win_from_iface( iface )->ev_visibility_changed, t ); }

static HRESULT WINAPI win_Activate( IWindow *iface )
{
    struct xaml_window *impl = win_from_iface( iface );
    const struct xaml_render_backend *rb;

    TRACE( "window %p Activate hwnd %p content %p\n", impl, impl->hwnd, impl->content );
    impl->activated = TRUE;
    impl->visible = TRUE;

    if (impl->core_window)
        ICoreWindow_Activate( impl->core_window );
    if (impl->hwnd && IsWindow( impl->hwnd ))
    {
        ShowWindow( impl->hwnd, SW_SHOW );
        UpdateWindow( impl->hwnd );
    }

    update_window_bounds_from_hwnd( impl );

    if (impl->content)
    {
        struct xaml_uielement *ui = xaml_uielement_from_inspectable( (IInspectable *)impl->content );
        if (ui) xaml_frameworkelement_fire_loaded_tree( ui );
    }

    xaml_window_perform_layout( impl );

    rb = xaml_get_render_backend();
    if (rb && rb->render_window)
        rb->render_window( impl );

    return S_OK;
}

static HRESULT WINAPI win_Close( IWindow *iface )
{
    struct xaml_window *impl = win_from_iface( iface );
    TRACE( "window %p Close\n", impl );
    impl->visible = FALSE;
    if (impl->core_window) ICoreWindow_Close( impl->core_window );
    else if (impl->hwnd && IsWindow( impl->hwnd )) PostMessageW( impl->hwnd, WM_CLOSE, 0, 0 );
    return S_OK;
}

static const IWindowVtbl win_vtbl =
{
    win_QI, win_AddRef, win_Release, win_GetIids, win_GetRuntimeClassName, win_GetTrustLevel,
    win_get_Bounds, win_get_Visible, win_get_Content, win_put_Content,
    win_get_CoreWindow, win_get_Dispatcher,
    win_add_Activated, win_remove_Activated,
    win_add_Closed, win_remove_Closed,
    win_add_SizeChanged, win_remove_SizeChanged,
    win_add_VisibilityChanged, win_remove_VisibilityChanged,
    win_Activate, win_Close,
};

DEFINE_IINSPECTABLE( win2, IWindow2, struct xaml_window, IWindow_iface )
static HRESULT WINAPI win2_SetTitleBar( IWindow2 *iface, IUIElement *value )
{
    struct xaml_window *impl = impl_from_IWindow2( iface );
    if (impl->title_bar) IUIElement_Release( impl->title_bar );
    impl->title_bar = value;
    if (value) IUIElement_AddRef( value );
    return S_OK;
}
static const IWindow2Vtbl win2_vtbl =
{ win2_QueryInterface, win2_AddRef, win2_Release, win2_GetIids, win2_GetRuntimeClassName, win2_GetTrustLevel, win2_SetTitleBar };

DEFINE_IINSPECTABLE( win3, IWindow3, struct xaml_window, IWindow_iface )
static HRESULT WINAPI win3_get_Compositor( IWindow3 *iface, ICompositor **value )
{
    struct xaml_window *impl = impl_from_IWindow3( iface );
    if (!value) return E_POINTER;
    if (!impl->compositor)
    {
        HSTRING cls;
        if (SUCCEEDED(WindowsCreateString( L"Windows.UI.Composition.Compositor", 33, &cls )))
        {
            IInspectable *insp = NULL;
            if (SUCCEEDED(RoActivateInstance( cls, &insp )) && insp)
            {
                IInspectable_QueryInterface( insp, &IID___x_ABI_CWindows_CUI_CComposition_CICompositor, (void **)&impl->compositor );
                IInspectable_Release( insp );
            }
            WindowsDeleteString( cls );
        }
    }
    *value = impl->compositor;
    if (*value) __x_ABI_CWindows_CUI_CComposition_CICompositor_AddRef( *value );
    return S_OK;
}
static const IWindow3Vtbl win3_vtbl =
{ win3_QueryInterface, win3_AddRef, win3_Release, win3_GetIids, win3_GetRuntimeClassName, win3_GetTrustLevel, win3_get_Compositor };

DEFINE_IINSPECTABLE( win4, IWindow4, struct xaml_window, IWindow_iface )
static HRESULT WINAPI win4_get_UIContext( IWindow4 *iface, IUIContext **value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const IWindow4Vtbl win4_vtbl =
{ win4_QueryInterface, win4_AddRef, win4_Release, win4_GetIids, win4_GetRuntimeClassName, win4_GetTrustLevel, win4_get_UIContext };

static HRESULT WINAPI win_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return win_QI( &CONTAINING_RECORD( i, struct xaml_window, IWeakReferenceSource_iface )->IWindow_iface, r, o ); }
static ULONG WINAPI win_wrs_AddRef( IWeakReferenceSource *i )
{ return win_AddRef( &CONTAINING_RECORD( i, struct xaml_window, IWeakReferenceSource_iface )->IWindow_iface ); }
static ULONG WINAPI win_wrs_Release( IWeakReferenceSource *i )
{ return win_Release( &CONTAINING_RECORD( i, struct xaml_window, IWeakReferenceSource_iface )->IWindow_iface ); }
static HRESULT WINAPI win_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct xaml_window *w = CONTAINING_RECORD( i, struct xaml_window, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &w->weak_ref, (IUnknown *)&w->IWindow_iface, wr );
}
static const IWeakReferenceSourceVtbl win_wrs_vtbl =
{ win_wrs_QI, win_wrs_AddRef, win_wrs_Release, win_wrs_GetWeakReference };

HRESULT xaml_create_window( ICoreWindow *core_window, struct xaml_window **out )
{
    struct xaml_window *win;
    const struct xaml_render_backend *rb;

    if (!out) return E_POINTER;
    win = calloc( 1, sizeof(*win) );
    if (!win) return E_OUTOFMEMORY;

    win->IWindow_iface.lpVtbl = &win_vtbl;
    win->IWindow2_iface.lpVtbl = &win2_vtbl;
    win->IWindow3_iface.lpVtbl = &win3_vtbl;
    win->IWindow4_iface.lpVtbl = &win4_vtbl;
    win->IWeakReferenceSource_iface.lpVtbl = &win_wrs_vtbl;
    win->ref = 1;
    win->bounds.Width = 1024.0f;
    win->bounds.Height = 768.0f;
    xaml_event_list_init( &win->ev_activated );
    xaml_event_list_init( &win->ev_closed );
    xaml_event_list_init( &win->ev_size_changed );
    xaml_event_list_init( &win->ev_visibility_changed );

    if (core_window)
    {
        ICoreWindowInteropLocal *interop = NULL;
        win->core_window = core_window;
        ICoreWindow_AddRef( core_window );
        ICoreWindow_get_Dispatcher( core_window, &win->dispatcher );
        if (SUCCEEDED(ICoreWindow_QueryInterface( core_window, &IID_ICoreWindowInterop_local, (void **)&interop )) && interop)
        {
            interop->lpVtbl->get_WindowHandle( interop, &win->hwnd );
            interop->lpVtbl->Release( interop );
        }
        update_window_bounds_from_hwnd( win );
    }

    xaml_create_xaml_root( win, &win->xaml_root );
    rb = xaml_get_render_backend();
    if (rb && rb->init_window) rb->init_window( win );

    *out = win;
    return S_OK;
}

/* Window Statics Factory */
struct win_factory
{
    IActivationFactory IActivationFactory_iface;
    IWindowStatics IWindowStatics_iface;
};
static inline struct win_factory *win_f_from_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct win_factory, IActivationFactory_iface ); }
static HRESULT WINAPI win_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct win_factory *impl = win_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IWindowStatics )) { *o = &impl->IWindowStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI win_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI win_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI win_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI win_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI win_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI win_f_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl win_f_vtbl = { win_f_QI, win_f_AddRef, win_f_Release, win_f_GetIids, win_f_GetRuntimeClassName, win_f_GetTrustLevel, win_f_ActivateInstance };

DEFINE_IINSPECTABLE( win_st, IWindowStatics, struct win_factory, IActivationFactory_iface )
static HRESULT WINAPI win_st_get_Current( IWindowStatics *iface, IWindow **value )
{
    if (!value) return E_POINTER;
    if (!g_current_window)
    {
        /* Lazily create a Window backed by CoreWindow::GetForCurrentThread if available */
        ICoreWindow *cw = NULL;
        HSTRING cls;
        if (SUCCEEDED(WindowsCreateString( L"Windows.UI.Core.CoreWindow", 26, &cls )))
        {
            ICoreWindowStatic *cw_st = NULL;
            if (SUCCEEDED(RoGetActivationFactory( cls, &IID_ICoreWindowStatic, (void **)&cw_st )) && cw_st)
            {
                ICoreWindowStatic_GetForCurrentThread( cw_st, &cw );
                ICoreWindowStatic_Release( cw_st );
            }
            WindowsDeleteString( cls );
        }
        xaml_create_window( cw, &g_current_window );
        if (cw) ICoreWindow_Release( cw );
    }
    *value = g_current_window ? &g_current_window->IWindow_iface : NULL;
    if (*value) IWindow_AddRef( *value );
    return S_OK;
}
static const IWindowStaticsVtbl win_st_vtbl =
{ win_st_QueryInterface, win_st_AddRef, win_st_Release, win_st_GetIids, win_st_GetRuntimeClassName, win_st_GetTrustLevel, win_st_get_Current };
static struct win_factory win_f_inst = { { &win_f_vtbl }, { &win_st_vtbl } };
IActivationFactory *window_factory = &win_f_inst.IActivationFactory_iface;

/* ============================================================================
 * Application (IApplication, 2, 3, Overrides, Overrides2, Factory, Statics)
 * ============================================================================ */
static HRESULT app_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_application *impl = CONTAINING_RECORD( obj, struct xaml_application, obj );
    if (IsEqualGUID( riid, &IID_IApplication ))           { *out = &impl->IApplication_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IApplication2 ))          { *out = &impl->IApplication2_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IApplication3 ))          { *out = &impl->IApplication3_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IApplicationOverrides ))  { *out = &impl->IApplicationOverrides_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IApplicationOverrides2 )) { *out = &impl->IApplicationOverrides2_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void app_destroy( struct xaml_object *obj )
{
    struct xaml_application *impl = CONTAINING_RECORD( obj, struct xaml_application, obj );
    if (g_current_app == impl) g_current_app = NULL;
    if (impl->resources) IResourceDictionary_Release( impl->resources );
    if (impl->debug_settings) IDebugSettings_Release( impl->debug_settings );
    xaml_event_list_destroy( &impl->ev_unhandled_exception );
    xaml_event_list_destroy( &impl->ev_suspending );
    xaml_event_list_destroy( &impl->ev_resuming );
    xaml_event_list_destroy( &impl->ev_entered_background );
    xaml_event_list_destroy( &impl->ev_leaving_background );
}

static HRESULT app_set_prop( struct xaml_object *obj, const WCHAR *name, IInspectable *val )
{
    struct xaml_application *impl = CONTAINING_RECORD( obj, struct xaml_application, obj );
    if (!wcscmp( name, L"Resources" ) && val)
    {
        IResourceDictionary *rd = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IResourceDictionary, (void **)&rd )))
        {
            if (impl->resources) IResourceDictionary_Release( impl->resources );
            impl->resources = rd;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"RequestedTheme" ) && val)
    {
        HSTRING s;
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
            if (buf && !_wcsicmp( buf, L"Dark" )) impl->requested_theme = ApplicationTheme_Dark;
            else impl->requested_theme = ApplicationTheme_Light;
            impl->requested_theme_set = TRUE;
            WindowsDeleteString( s );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
        {
            impl->requested_theme = (i32 == ApplicationTheme_Dark) ? ApplicationTheme_Dark : ApplicationTheme_Light;
            impl->requested_theme_set = TRUE;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static HRESULT app_get_prop( struct xaml_object *obj, const WCHAR *name, IInspectable **val )
{
    struct xaml_application *impl = CONTAINING_RECORD( obj, struct xaml_application, obj );
    if (!wcscmp( name, L"Resources" ))
    {
        *val = (IInspectable *)impl->resources;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"RequestedTheme" ))
        return xaml_box_int32( (INT32)impl->requested_theme, val );
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks app_hooks =
{
    &xaml_dependency_object_hooks,
    app_qi,
    app_destroy,
    NULL, NULL, NULL, NULL, NULL, NULL,
    app_set_prop,
    app_get_prop,
    NULL, NULL,
};

DEFINE_XAML_IINSPECTABLE( app, IApplication, struct xaml_application, &impl->obj )
static HRESULT WINAPI app_get_Resources( IApplication *iface, IResourceDictionary **value )
{
    struct xaml_application *impl = impl_from_IApplication( iface );
    if (!value) return E_POINTER;
    *value = impl->resources;
    if (*value) IResourceDictionary_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI app_put_Resources( IApplication *iface, IResourceDictionary *value )
{
    struct xaml_application *impl = impl_from_IApplication( iface );
    if (impl->resources) IResourceDictionary_Release( impl->resources );
    impl->resources = value;
    if (value) IResourceDictionary_AddRef( value );
    return S_OK;
}
static HRESULT WINAPI app_get_DebugSettings( IApplication *iface, IDebugSettings **value )
{
    struct xaml_application *impl = impl_from_IApplication( iface );
    if (!value) return E_POINTER;
    *value = impl->debug_settings;
    if (*value) IDebugSettings_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI app_get_RequestedTheme( IApplication *iface, ApplicationTheme *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IApplication( iface )->requested_theme;
    return S_OK;
}
static HRESULT WINAPI app_put_RequestedTheme( IApplication *iface, ApplicationTheme value )
{
    struct xaml_application *impl = impl_from_IApplication( iface );
    impl->requested_theme = value;
    impl->requested_theme_set = TRUE;
    return S_OK;
}
static HRESULT WINAPI app_add_UnhandledException( IApplication *iface, IUnhandledExceptionEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IApplication( iface )->ev_unhandled_exception, (IUnknown *)h, t ); }
static HRESULT WINAPI app_remove_UnhandledException( IApplication *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IApplication( iface )->ev_unhandled_exception, t ); }
static HRESULT WINAPI app_add_Suspending( IApplication *iface, ISuspendingEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IApplication( iface )->ev_suspending, (IUnknown *)h, t ); }
static HRESULT WINAPI app_remove_Suspending( IApplication *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IApplication( iface )->ev_suspending, t ); }
static HRESULT WINAPI app_add_Resuming( IApplication *iface, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IApplication( iface )->ev_resuming, (IUnknown *)h, t ); }
static HRESULT WINAPI app_remove_Resuming( IApplication *iface, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IApplication( iface )->ev_resuming, t ); }
static HRESULT WINAPI app_Exit( IApplication *iface )
{
    TRACE( "Application::Exit()\n" );
    release_current_app();
    PostQuitMessage( 0 );
    return S_OK;
}
static const IApplicationVtbl app_vtbl =
{
    app_QueryInterface, app_AddRef, app_Release, app_GetIids, app_GetRuntimeClassName, app_GetTrustLevel,
    app_get_Resources, app_put_Resources, app_get_DebugSettings,
    app_get_RequestedTheme, app_put_RequestedTheme,
    app_add_UnhandledException, app_remove_UnhandledException,
    app_add_Suspending, app_remove_Suspending,
    app_add_Resuming, app_remove_Resuming,
    app_Exit,
};

DEFINE_XAML_IINSPECTABLE( app2, IApplication2, struct xaml_application, &impl->obj )
static HRESULT WINAPI app2_get_FocusVisualKind( IApplication2 *i, FocusVisualKind *v ) { *v = impl_from_IApplication2( i )->focus_visual_kind; return S_OK; }
static HRESULT WINAPI app2_put_FocusVisualKind( IApplication2 *i, FocusVisualKind v ) { impl_from_IApplication2( i )->focus_visual_kind = v; return S_OK; }
static HRESULT WINAPI app2_get_RequiresPointerMode( IApplication2 *i, ApplicationRequiresPointerMode *v ) { *v = impl_from_IApplication2( i )->requires_pointer_mode; return S_OK; }
static HRESULT WINAPI app2_put_RequiresPointerMode( IApplication2 *i, ApplicationRequiresPointerMode v ) { impl_from_IApplication2( i )->requires_pointer_mode = v; return S_OK; }
static HRESULT WINAPI app2_add_LeavingBackground( IApplication2 *i, ILeavingBackgroundEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IApplication2( i )->ev_leaving_background, (IUnknown *)h, t ); }
static HRESULT WINAPI app2_remove_LeavingBackground( IApplication2 *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IApplication2( i )->ev_leaving_background, t ); }
static HRESULT WINAPI app2_add_EnteredBackground( IApplication2 *i, IEnteredBackgroundEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IApplication2( i )->ev_entered_background, (IUnknown *)h, t ); }
static HRESULT WINAPI app2_remove_EnteredBackground( IApplication2 *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IApplication2( i )->ev_entered_background, t ); }
static const IApplication2Vtbl app2_vtbl =
{
    app2_QueryInterface, app2_AddRef, app2_Release, app2_GetIids, app2_GetRuntimeClassName, app2_GetTrustLevel,
    app2_get_FocusVisualKind, app2_put_FocusVisualKind, app2_get_RequiresPointerMode, app2_put_RequiresPointerMode,
    app2_add_LeavingBackground, app2_remove_LeavingBackground, app2_add_EnteredBackground, app2_remove_EnteredBackground,
};

DEFINE_XAML_IINSPECTABLE( app3, IApplication3, struct xaml_application, &impl->obj )
static HRESULT WINAPI app3_get_HighContrastAdjustment( IApplication3 *i, ApplicationHighContrastAdjustment *v ) { *v = impl_from_IApplication3( i )->high_contrast_adjustment; return S_OK; }
static HRESULT WINAPI app3_put_HighContrastAdjustment( IApplication3 *i, ApplicationHighContrastAdjustment v ) { impl_from_IApplication3( i )->high_contrast_adjustment = v; return S_OK; }
static const IApplication3Vtbl app3_vtbl =
{ app3_QueryInterface, app3_AddRef, app3_Release, app3_GetIids, app3_GetRuntimeClassName, app3_GetTrustLevel, app3_get_HighContrastAdjustment, app3_put_HighContrastAdjustment };

DEFINE_XAML_IINSPECTABLE( app_ov, IApplicationOverrides, struct xaml_application, &impl->obj )
static HRESULT WINAPI app_ov_OnActivated( IApplicationOverrides *i, IActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnLaunched( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CILaunchActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnFileActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CIFileActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnSearchActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CISearchActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnShareTargetActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CIShareTargetActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnFileOpenPickerActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CIFileOpenPickerActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnFileSavePickerActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CIFileSavePickerActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnCachedFileUpdaterActivated( IApplicationOverrides *i, __x_ABI_CWindows_CApplicationModel_CActivation_CICachedFileUpdaterActivatedEventArgs *a ) { return S_OK; }
static HRESULT WINAPI app_ov_OnWindowCreated( IApplicationOverrides *i, IWindowCreatedEventArgs *a ) { return S_OK; }
static const IApplicationOverridesVtbl app_ov_vtbl =
{
    app_ov_QueryInterface, app_ov_AddRef, app_ov_Release, app_ov_GetIids, app_ov_GetRuntimeClassName, app_ov_GetTrustLevel,
    app_ov_OnActivated, app_ov_OnLaunched, app_ov_OnFileActivated, app_ov_OnSearchActivated,
    app_ov_OnShareTargetActivated, app_ov_OnFileOpenPickerActivated, app_ov_OnFileSavePickerActivated,
    app_ov_OnCachedFileUpdaterActivated, app_ov_OnWindowCreated,
};

DEFINE_XAML_IINSPECTABLE( app_ov2, IApplicationOverrides2, struct xaml_application, &impl->obj )
static HRESULT WINAPI app_ov2_OnBackgroundActivated( IApplicationOverrides2 *i, IBackgroundActivatedEventArgs *a ) { return S_OK; }
static const IApplicationOverrides2Vtbl app_ov2_vtbl =
{ app_ov2_QueryInterface, app_ov2_AddRef, app_ov2_Release, app_ov2_GetIids, app_ov2_GetRuntimeClassName, app_ov2_GetTrustLevel, app_ov2_OnBackgroundActivated };

/* ============================================================================
 * CoreApplication::Run Bridge (IFrameworkViewSource + IFrameworkView)
 * ============================================================================ */
struct xaml_framework_view
{
    IFrameworkViewSource IFrameworkViewSource_iface;
    IFrameworkView IFrameworkView_iface;
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs activated_handler;
    LONG ref;
    IApplicationInitializationCallback *init_cb;
    ICoreApplicationView *core_view;
    EventRegistrationToken activated_token;
    BOOL launched;
};

static void load_app_xaml_if_present( struct xaml_application *app )
{
    HSTRING ucls = NULL, raw = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    IUriRuntimeClass *uri = NULL;

    if (!app || app->app_xaml_loaded) return;
    app->app_xaml_loaded = TRUE;

    WindowsCreateString( L"Windows.Foundation.Uri", 22, &ucls );
    WindowsCreateString( L"ms-appx:///App.xaml", 19, &raw );
    if (ucls && raw && SUCCEEDED(RoGetActivationFactory( ucls, &IID_IUriRuntimeClassFactory, (void **)&uf )) && uf)
    {
        if (SUCCEEDED(IUriRuntimeClassFactory_CreateUri( uf, raw, &uri )) && uri)
        {
            TRACE( "Auto-loading ms-appx:///App.xaml onto Application %p (outer=%p)\n", app, app->obj.outer );
            xaml_load_component( app->obj.outer, uri, ComponentResourceLocation_Application );
            IUriRuntimeClass_Release( uri );
        }
        IUriRuntimeClassFactory_Release( uf );
    }
    if (ucls) WindowsDeleteString( ucls );
    if (raw) WindowsDeleteString( raw );
}

static void invoke_app_on_window_created( void )
{
    IApplicationOverrides *ov = NULL;
    IWindowCreatedEventArgs *wca;
    if (!g_current_app || !g_current_window) return;
    wca = create_window_created_args( &g_current_window->IWindow_iface );
    if (!wca) return;
    if (SUCCEEDED(xaml_object_qi_outer( &g_current_app->obj, &IID_IApplicationOverrides, (void **)&ov )) && ov)
    {
        IApplicationOverrides_OnWindowCreated( ov, wca );
        IApplicationOverrides_Release( ov );
    }
    IWindowCreatedEventArgs_Release( wca );
}

static void invoke_app_on_launched( IActivatedEventArgs *raw_args )
{
    IApplicationOverrides *ov = NULL;
    IInspectable *launch_args = NULL;

    if (!g_current_app) return;
    if (raw_args)
        IActivatedEventArgs_QueryInterface( raw_args, &IID_ILaunchActivatedEventArgs_local, (void **)&launch_args );
    if (!launch_args)
        launch_args = create_launch_args();

    if (SUCCEEDED(xaml_object_qi_outer( &g_current_app->obj, &IID_IApplicationOverrides, (void **)&ov )) && ov)
    {
        TRACE( "Invoking IApplicationOverrides::OnLaunched(%p) on app %p\n", launch_args, g_current_app );
        IApplicationOverrides_OnLaunched( ov, (__x_ABI_CWindows_CApplicationModel_CActivation_CILaunchActivatedEventArgs *)launch_args );
        IApplicationOverrides_Release( ov );
    }
    if (launch_args) IInspectable_Release( launch_args );
}

static inline struct xaml_framework_view *fv_from_src( IFrameworkViewSource *i )
{ return CONTAINING_RECORD( i, struct xaml_framework_view, IFrameworkViewSource_iface ); }
static inline struct xaml_framework_view *fv_from_view( IFrameworkView *i )
{ return CONTAINING_RECORD( i, struct xaml_framework_view, IFrameworkView_iface ); }
static inline struct xaml_framework_view *fv_from_act( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_framework_view, activated_handler ); }

static HRESULT WINAPI fv_src_QI( IFrameworkViewSource *i, REFIID r, void **o )
{
    struct xaml_framework_view *impl = fv_from_src( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IFrameworkViewSource ))
    { *o = &impl->IFrameworkViewSource_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkView ))
    { *o = &impl->IFrameworkView_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fv_src_AddRef( IFrameworkViewSource *i ) { return InterlockedIncrement( &fv_from_src( i )->ref ); }
static ULONG WINAPI fv_src_Release( IFrameworkViewSource *i )
{
    struct xaml_framework_view *impl = fv_from_src( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->init_cb) IApplicationInitializationCallback_Release( impl->init_cb );
        if (impl->core_view) ICoreApplicationView_Release( impl->core_view );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI fv_src_GetIids( IFrameworkViewSource *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fv_src_GetRuntimeClassName( IFrameworkViewSource *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.FrameworkViewSource", 35, n ); }
static HRESULT WINAPI fv_src_GetTrustLevel( IFrameworkViewSource *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fv_src_CreateView( IFrameworkViewSource *i, IFrameworkView **view )
{
    struct xaml_framework_view *impl = fv_from_src( i );
    *view = &impl->IFrameworkView_iface;
    InterlockedIncrement( &impl->ref );
    return S_OK;
}
static const IFrameworkViewSourceVtbl fv_src_vtbl =
{ fv_src_QI, fv_src_AddRef, fv_src_Release, fv_src_GetIids, fv_src_GetRuntimeClassName, fv_src_GetTrustLevel, fv_src_CreateView };

static HRESULT WINAPI fv_act_QI( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_ITypedEventHandler_CoreApplicationView_IActivatedEventArgs ))
    { *o = i; InterlockedIncrement( &fv_from_act( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fv_act_AddRef( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i ) { return InterlockedIncrement( &fv_from_act( i )->ref ); }
static ULONG WINAPI fv_act_Release( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i ) { return fv_src_Release( &fv_from_act( i )->IFrameworkViewSource_iface ); }
static void invoke_app_on_activated( IActivatedEventArgs *args )
{
    IApplicationOverrides *ov = NULL;
    ActivationKind kind = ActivationKind_Launch;

    if (!g_current_app) return;
    if (args) IActivatedEventArgs_get_Kind( args, &kind );

    if (kind == ActivationKind_Launch)
    {
        invoke_app_on_launched( args );
        return;
    }

    if (SUCCEEDED(xaml_object_qi_outer( &g_current_app->obj, &IID_IApplicationOverrides, (void **)&ov )) && ov)
    {
        TRACE( "Invoking IApplicationOverrides::OnActivated(kind=%d, args=%p) on app %p\n",
               kind, args, g_current_app );
        IApplicationOverrides_OnActivated( ov, args );
        IApplicationOverrides_Release( ov );
    }
}

static HRESULT WINAPI fv_act_Invoke( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *i, ICoreApplicationView *sender, IActivatedEventArgs *args )
{
    struct xaml_framework_view *impl = fv_from_act( i );
    TRACE( "CoreApplicationView Activated callback fired (launched=%d, args=%p)\n", impl->launched, args );
    impl->launched = TRUE;
    invoke_app_on_activated( args );
    return S_OK;
}
static const ITypedEventHandler_CoreApplicationView_IActivatedEventArgsVtbl fv_act_vtbl =
{ fv_act_QI, fv_act_AddRef, fv_act_Release, fv_act_Invoke };

DEFINE_IINSPECTABLE( fv_view, IFrameworkView, struct xaml_framework_view, IFrameworkViewSource_iface )
static HRESULT WINAPI fv_view_Initialize( IFrameworkView *iface, ICoreApplicationView *view )
{
    struct xaml_framework_view *impl = fv_from_view( iface );
    TRACE( "FrameworkView::Initialize(view=%p)\n", view );
    impl->core_view = view;
    if (view)
    {
        ICoreApplicationView_AddRef( view );
        ICoreApplicationView_add_Activated( view, &impl->activated_handler, &impl->activated_token );
    }
    return S_OK;
}
static HRESULT WINAPI fv_view_SetWindow( IFrameworkView *iface, ICoreWindow *cw )
{
    TRACE( "FrameworkView::SetWindow(core_window=%p)\n", cw );
    if (g_current_window)
    {
        IWindow_Release( &g_current_window->IWindow_iface );
        g_current_window = NULL;
    }
    xaml_create_window( cw, &g_current_window );
    return S_OK;
}
static HRESULT WINAPI fv_view_Load( IFrameworkView *iface, HSTRING entry_point )
{
    struct xaml_framework_view *impl = fv_from_view( iface );
    TRACE( "FrameworkView::Load(%s) invoking init callback %p\n", debugstr_hstring( entry_point ), impl->init_cb );
    if (impl->init_cb)
        IApplicationInitializationCallback_Invoke( impl->init_cb, &aicp_singleton );
    load_app_xaml_if_present( g_current_app );
    invoke_app_on_window_created();
    return S_OK;
}
static HRESULT WINAPI fv_view_Run( IFrameworkView *iface )
{
    struct xaml_framework_view *impl = fv_from_view( iface );
    TRACE( "FrameworkView::Run() launched=%d\n", impl->launched );
    if (!impl->launched)
    {
        impl->launched = TRUE;
        invoke_app_on_launched( NULL );
    }
    if (g_current_window && g_current_window->dispatcher)
    {
        ICoreDispatcher_ProcessEvents( g_current_window->dispatcher, CoreProcessEventsOption_ProcessUntilQuit );
    }
    return S_OK;
}
static HRESULT WINAPI fv_view_Uninitialize( IFrameworkView *iface )
{
    struct xaml_framework_view *impl = fv_from_view( iface );
    TRACE( "FrameworkView::Uninitialize()\n" );
    if (impl->core_view)
    {
        ICoreApplicationView_remove_Activated( impl->core_view, impl->activated_token );
        ICoreApplicationView_Release( impl->core_view );
        impl->core_view = NULL;
    }
    release_current_app();
    return S_OK;
}
static const IFrameworkViewVtbl fv_view_vtbl =
{
    fv_view_QueryInterface, fv_view_AddRef, fv_view_Release,
    fv_view_GetIids, fv_view_GetRuntimeClassName, fv_view_GetTrustLevel,
    fv_view_Initialize, fv_view_SetWindow, fv_view_Load, fv_view_Run, fv_view_Uninitialize,
};

/* ============================================================================
 * Application Factory & Statics
 * ============================================================================ */
struct app_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IApplicationFactory IApplicationFactory_iface;
    IApplicationStatics IApplicationStatics_iface;
};
static inline struct app_factory_impl *app_f_from_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct app_factory_impl, IActivationFactory_iface ); }

static HRESULT WINAPI app_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct app_factory_impl *impl = app_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IApplicationFactory )) { *o = &impl->IApplicationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IApplicationStatics )) { *o = &impl->IApplicationStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI app_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI app_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI app_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI app_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI app_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI app_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IApplication *app = NULL;
    HRESULT hr = IApplicationFactory_CreateInstance( &app_f_from_af( i )->IApplicationFactory_iface, NULL, NULL, &app );
    if (SUCCEEDED(hr)) *o = (IInspectable *)app;
    return hr;
}
static const IActivationFactoryVtbl app_f_vtbl =
{ app_f_QI, app_f_AddRef, app_f_Release, app_f_GetIids, app_f_GetRuntimeClassName, app_f_GetTrustLevel, app_f_ActivateInstance };

DEFINE_IINSPECTABLE( app_cf, IApplicationFactory, struct app_factory_impl, IActivationFactory_iface )
ApplicationTheme xaml_get_system_application_theme( void )
{
    static const WCHAR subkey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    static const WCHAR valname[] = L"AppsUseLightTheme";
    HANDLE hkcu = NULL, hkey = NULL;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING key_str, val_str;
    char buf[offsetof( KEY_VALUE_PARTIAL_INFORMATION, Data[sizeof(DWORD)] )];
    KEY_VALUE_PARTIAL_INFORMATION *info = (KEY_VALUE_PARTIAL_INFORMATION *)buf;
    ULONG size = 0;
    DWORD val = 1;

    if (!RtlOpenCurrentUser( KEY_QUERY_VALUE, &hkcu ))
    {
        RtlInitUnicodeString( &key_str, subkey );
        InitializeObjectAttributes( &attr, &key_str, OBJ_CASE_INSENSITIVE, hkcu, NULL );
        if (!NtOpenKey( &hkey, KEY_QUERY_VALUE, &attr ))
        {
            RtlInitUnicodeString( &val_str, valname );
            if (!NtQueryValueKey( hkey, &val_str, KeyValuePartialInformation, info, sizeof(buf), &size ) &&
                info->Type == REG_DWORD && info->DataLength == sizeof(DWORD))
            {
                memcpy( &val, info->Data, sizeof(DWORD) );
            }
            NtClose( hkey );
        }
        NtClose( hkcu );
    }
    return val ? ApplicationTheme_Light : ApplicationTheme_Dark;
}

static HRESULT WINAPI app_cf_CreateInstance( IApplicationFactory *iface, IInspectable *outer,
                                             IInspectable **inner, IApplication **out )
{
    struct xaml_application *app;

    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;

    app = calloc( 1, sizeof(*app) );
    if (!app) return E_OUTOFMEMORY;

    xaml_object_init( &app->obj, XAML_CLASS_APPLICATION, RuntimeClass_Windows_UI_Xaml_Application, &app_hooks, outer );
    app->IApplication_iface.lpVtbl = &app_vtbl;
    app->IApplication2_iface.lpVtbl = &app2_vtbl;
    app->IApplication3_iface.lpVtbl = &app3_vtbl;
    app->IApplicationOverrides_iface.lpVtbl = &app_ov_vtbl;
    app->IApplicationOverrides2_iface.lpVtbl = &app_ov2_vtbl;
    app->requested_theme = xaml_get_system_application_theme();
    app->high_contrast_adjustment = ApplicationHighContrastAdjustment_Auto;
    app->focus_visual_kind = FocusVisualKind_Reveal;
    xaml_event_list_init( &app->ev_unhandled_exception );
    xaml_event_list_init( &app->ev_suspending );
    xaml_event_list_init( &app->ev_resuming );
    xaml_event_list_init( &app->ev_entered_background );
    xaml_event_list_init( &app->ev_leaving_background );

    xaml_resource_dictionary_create( NULL, NULL, &app->resources );
    app->debug_settings = create_debug_settings();

    /* CRITICAL INVARIANT: Application::Current MUST be valid BEFORE returning to outer ctor!
     * Hold a singleton reference on the outer/app object so the application instance stays alive
     * after Application::Start's initialization callback drops its local reference. */
    release_current_app();
    g_current_app = app;
    IInspectable_AddRef( app->obj.outer );
    TRACE( "Application created %p outer %p (Application::Current set)\n", app, outer );

    if (inner)
    {
        *inner = &app->obj.inner_inspectable;
        *out = &app->IApplication_iface;
        IInspectable_AddRef( app->obj.outer );
    }
    else
    {
        *out = &app->IApplication_iface;
    }
    return S_OK;
}
static const IApplicationFactoryVtbl app_cf_vtbl =
{ app_cf_QueryInterface, app_cf_AddRef, app_cf_Release, app_cf_GetIids, app_cf_GetRuntimeClassName, app_cf_GetTrustLevel, app_cf_CreateInstance };

DEFINE_IINSPECTABLE( app_st, IApplicationStatics, struct app_factory_impl, IActivationFactory_iface )
static HRESULT WINAPI app_st_get_Current( IApplicationStatics *iface, IApplication **value )
{
    if (!value) return E_POINTER;
    *value = g_current_app ? &g_current_app->IApplication_iface : NULL;
    if (*value) IApplication_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI app_st_Start( IApplicationStatics *iface, IApplicationInitializationCallback *callback )
{
    ICoreApplication *core_app = NULL;
    HSTRING cls = NULL;
    HRESULT hr;

    TRACE( "Application::Start(callback=%p)\n", callback );
    if (!callback) return E_INVALIDARG;

    /* Prefer bridging through CoreApplication::Run so twinapi.appcore creates CoreWindow & pumps activation */
    if (SUCCEEDED(WindowsCreateString( L"Windows.ApplicationModel.Core.CoreApplication", 45, &cls )))
    {
        hr = RoGetActivationFactory( cls, &IID_ICoreApplication, (void **)&core_app );
        WindowsDeleteString( cls );
        if (SUCCEEDED(hr) && core_app)
        {
            struct xaml_framework_view *fv = calloc( 1, sizeof(*fv) );
            if (!fv)
            {
                ICoreApplication_Release( core_app );
                return E_OUTOFMEMORY;
            }
            fv->IFrameworkViewSource_iface.lpVtbl = &fv_src_vtbl;
            fv->IFrameworkView_iface.lpVtbl = &fv_view_vtbl;
            fv->activated_handler.lpVtbl = &fv_act_vtbl;
            fv->ref = 1;
            fv->init_cb = callback;
            IApplicationInitializationCallback_AddRef( callback );

            hr = ICoreApplication_Run( core_app, &fv->IFrameworkViewSource_iface );
            IFrameworkViewSource_Release( &fv->IFrameworkViewSource_iface );
            ICoreApplication_Release( core_app );
            return hr;
        }
    }

    /* Fallback path when CoreApplication is unavailable (e.g. standalone tests) */
    if (!g_current_window)
        xaml_create_window( NULL, &g_current_window );
    hr = IApplicationInitializationCallback_Invoke( callback, &aicp_singleton );
    if (FAILED(hr)) return hr;
    load_app_xaml_if_present( g_current_app );
    invoke_app_on_window_created();
    invoke_app_on_launched( NULL );
    return S_OK;
}

static HRESULT WINAPI app_st_LoadComponent( IApplicationStatics *iface, IInspectable *component, IUriRuntimeClass *resource_locator )
{
    return xaml_load_component( component, resource_locator, ComponentResourceLocation_Application );
}

static HRESULT WINAPI app_st_LoadComponentWithResourceLocation( IApplicationStatics *iface, IInspectable *component,
                                                                IUriRuntimeClass *resource_locator, ComponentResourceLocation loc )
{
    return xaml_load_component( component, resource_locator, loc );
}

static const IApplicationStaticsVtbl app_st_vtbl =
{
    app_st_QueryInterface, app_st_AddRef, app_st_Release, app_st_GetIids, app_st_GetRuntimeClassName, app_st_GetTrustLevel,
    app_st_get_Current, app_st_Start, app_st_LoadComponent, app_st_LoadComponentWithResourceLocation,
};

static struct app_factory_impl app_f_inst = { { &app_f_vtbl }, { &app_cf_vtbl }, { &app_st_vtbl } };
IActivationFactory *application_factory = &app_f_inst.IActivationFactory_iface;

/* ============================================================================
 * DispatcherTimer (backed by Win32 SetTimer)
 * ============================================================================ */
struct xaml_dispatcher_timer
{
    IInspectable inner;
    IDispatcherTimer IDispatcherTimer_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    IInspectable *outer;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;
    TimeSpan interval;
    boolean is_enabled;
    UINT_PTR timer_id;
    struct xaml_event_list ev_tick;
    struct list active_entry;
};

static struct list active_timers = LIST_INIT( active_timers );

static void CALLBACK dispatcher_timer_proc( HWND hwnd, UINT msg, UINT_PTR id, DWORD time )
{
    struct xaml_dispatcher_timer *t;
    LIST_FOR_EACH_ENTRY( t, &active_timers, struct xaml_dispatcher_timer, active_entry )
    {
        if (t->timer_id == id && t->is_enabled)
        {
            struct xaml_event_entry *e, *next;
            LIST_FOR_EACH_ENTRY_SAFE( e, next, &t->ev_tick.handlers, struct xaml_event_entry, entry )
            {
                IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)e->handler;
                if (h) IEventHandler_IInspectable_Invoke( h, t->outer, NULL );
            }
            break;
        }
    }
}

static inline struct xaml_dispatcher_timer *dt_from_inner( IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_dispatcher_timer, inner ); }

static HRESULT WINAPI dt_inner_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_dispatcher_timer *impl = dt_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &impl->inner; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDispatcherTimer ))
    { *o = &impl->IDispatcherTimer_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    if (IsEqualGUID( r, &IID_IWeakReferenceSource ))
    { *o = &impl->IWeakReferenceSource_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dt_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &dt_from_inner( i )->ref ); }
static ULONG WINAPI dt_inner_Release( IInspectable *i )
{
    struct xaml_dispatcher_timer *impl = dt_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        xaml_generic_weak_ref_invalidate( &impl->weak_ref );
        if (impl->is_enabled)
        {
            KillTimer( NULL, impl->timer_id );
            list_remove( &impl->active_entry );
        }
        xaml_event_list_destroy( &impl->ev_tick );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI dt_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dt_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DispatcherTimer, wcslen( RuntimeClass_Windows_UI_Xaml_DispatcherTimer ), n ); }
static HRESULT WINAPI dt_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl dt_inner_vtbl = { dt_inner_QI, dt_inner_AddRef, dt_inner_Release, dt_inner_GetIids, dt_inner_GetRuntimeClassName, dt_inner_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( dt, IDispatcherTimer, struct xaml_dispatcher_timer, impl )
static HRESULT WINAPI dt_get_Interval( IDispatcherTimer *i, TimeSpan *v ) { *v = impl_from_IDispatcherTimer( i )->interval; return S_OK; }
static HRESULT WINAPI dt_put_Interval( IDispatcherTimer *i, TimeSpan v ) { impl_from_IDispatcherTimer( i )->interval = v; return S_OK; }
static HRESULT WINAPI dt_get_IsEnabled( IDispatcherTimer *i, boolean *v ) { *v = impl_from_IDispatcherTimer( i )->is_enabled; return S_OK; }
static HRESULT WINAPI dt_add_Tick( IDispatcherTimer *i, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IDispatcherTimer( i )->ev_tick, (IUnknown *)h, t ); }
static HRESULT WINAPI dt_remove_Tick( IDispatcherTimer *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IDispatcherTimer( i )->ev_tick, t ); }
static HRESULT WINAPI dt_Start( IDispatcherTimer *i )
{
    struct xaml_dispatcher_timer *impl = impl_from_IDispatcherTimer( i );
    UINT ms = (UINT)(xaml_timespan_ticks( impl->interval ) / 10000);
    if (ms < 1) ms = 1;
    if (impl->is_enabled) return S_OK;
    impl->timer_id = SetTimer( NULL, 0, ms, dispatcher_timer_proc );
    if (impl->timer_id)
    {
        impl->is_enabled = TRUE;
        list_add_tail( &active_timers, &impl->active_entry );
    }
    return S_OK;
}
static HRESULT WINAPI dt_Stop( IDispatcherTimer *i )
{
    struct xaml_dispatcher_timer *impl = impl_from_IDispatcherTimer( i );
    if (!impl->is_enabled) return S_OK;
    KillTimer( NULL, impl->timer_id );
    list_remove( &impl->active_entry );
    impl->timer_id = 0;
    impl->is_enabled = FALSE;
    return S_OK;
}
static const IDispatcherTimerVtbl dt_vtbl =
{ dt_QueryInterface, dt_AddRef, dt_Release, dt_GetIids, dt_GetRuntimeClassName, dt_GetTrustLevel, dt_get_Interval, dt_put_Interval, dt_get_IsEnabled, dt_add_Tick, dt_remove_Tick, dt_Start, dt_Stop };

static HRESULT WINAPI dt_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( CONTAINING_RECORD( i, struct xaml_dispatcher_timer, IWeakReferenceSource_iface )->outer, r, o ); }
static ULONG WINAPI dt_wrs_AddRef( IWeakReferenceSource *i )
{ return IInspectable_AddRef( CONTAINING_RECORD( i, struct xaml_dispatcher_timer, IWeakReferenceSource_iface )->outer ); }
static ULONG WINAPI dt_wrs_Release( IWeakReferenceSource *i )
{ return IInspectable_Release( CONTAINING_RECORD( i, struct xaml_dispatcher_timer, IWeakReferenceSource_iface )->outer ); }
static HRESULT WINAPI dt_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct xaml_dispatcher_timer *t = CONTAINING_RECORD( i, struct xaml_dispatcher_timer, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &t->weak_ref, (IUnknown *)t->outer, wr );
}
static const IWeakReferenceSourceVtbl dt_wrs_vtbl =
{ dt_wrs_QI, dt_wrs_AddRef, dt_wrs_Release, dt_wrs_GetWeakReference };

struct dt_factory { IActivationFactory IActivationFactory_iface; IDispatcherTimerFactory IDispatcherTimerFactory_iface; };
static inline struct dt_factory *dt_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dt_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct dt_factory *impl = dt_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDispatcherTimerFactory )) { *o = &impl->IDispatcherTimerFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dt_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI dt_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI dt_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dt_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI dt_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dt_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IDispatcherTimer *t = NULL;
    HRESULT hr = IDispatcherTimerFactory_CreateInstance( &dt_f_from_af( i )->IDispatcherTimerFactory_iface, NULL, NULL, &t );
    if (SUCCEEDED(hr)) *o = (IInspectable *)t;
    return hr;
}
static const IActivationFactoryVtbl dt_f_vtbl = { dt_f_QI, dt_f_AddRef, dt_f_Release, dt_f_GetIids, dt_f_GetRuntimeClassName, dt_f_GetTrustLevel, dt_f_ActivateInstance };
DEFINE_IINSPECTABLE( dt_cf, IDispatcherTimerFactory, struct dt_factory, IActivationFactory_iface )
static HRESULT WINAPI dt_cf_CreateInstance( IDispatcherTimerFactory *i, IInspectable *outer, IInspectable **inner, IDispatcherTimer **out )
{
    struct xaml_dispatcher_timer *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    t->inner.lpVtbl = &dt_inner_vtbl;
    t->IDispatcherTimer_iface.lpVtbl = &dt_vtbl;
    t->IWeakReferenceSource_iface.lpVtbl = &dt_wrs_vtbl;
    t->outer = outer ? outer : &t->inner;
    t->ref = 1;
    xaml_event_list_init( &t->ev_tick );
    if (inner) { *inner = &t->inner; *out = &t->IDispatcherTimer_iface; IInspectable_AddRef( t->outer ); }
    else *out = &t->IDispatcherTimer_iface;
    return S_OK;
}
static const IDispatcherTimerFactoryVtbl dt_cf_vtbl = { dt_cf_QueryInterface, dt_cf_AddRef, dt_cf_Release, dt_cf_GetIids, dt_cf_GetRuntimeClassName, dt_cf_GetTrustLevel, dt_cf_CreateInstance };
static struct dt_factory dt_f_inst = { { &dt_f_vtbl }, { &dt_cf_vtbl } };
IActivationFactory *dispatcher_timer_factory = &dt_f_inst.IActivationFactory_iface;
