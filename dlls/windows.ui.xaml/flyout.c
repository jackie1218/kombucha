/* WinRT Windows.UI.Xaml Popup, Flyout, MenuFlyout, ToolTip & ToolTipService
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

#include "controls_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Popup
 * ============================================================================ */
struct xaml_popup
{
    struct xaml_frameworkelement fe;
    IPopup IPopup_iface;
    IPopup2 IPopup2_iface;
    IPopup3 IPopup3_iface;
    IPopup4 IPopup4_iface;
    IUIElement *child;
    boolean is_open;
    DOUBLE h_offset;
    DOUBLE v_offset;
    IVector_Transition *child_transitions;
    boolean light_dismiss;
    LightDismissOverlayMode light_dismiss_mode;
    boolean should_constrain;
    IFrameworkElement *placement_target;
    PopupPlacementMode desired_placement;
    struct xaml_event_list ev_opened;
    struct xaml_event_list ev_closed;
    struct xaml_event_list ev_actual_placement_changed;
    struct list open_entry;
    BOOL in_open_list;
};

static struct list g_open_popups = LIST_INIT( g_open_popups );

static void pop_sync_open_list( struct xaml_popup *p )
{
    if (p->is_open && !p->in_open_list)
    {
        list_add_tail( &g_open_popups, &p->open_entry );
        p->in_open_list = TRUE;
    }
    else if (!p->is_open && p->in_open_list)
    {
        list_remove( &p->open_entry );
        p->in_open_list = FALSE;
    }
}

static BOOL elem_in_subtree( struct xaml_uielement *root, struct xaml_uielement *node )
{
    UINT32 depth = 0;
    while (node && depth < 64)
    {
        if (node == root) return TRUE;
        node = node->parent;
        depth++;
    }
    return FALSE;
}

static HRESULT WINAPI pop_put_IsOpen( IPopup *i, boolean v );

BOOL xaml_popup_dismiss_light_dismiss( struct xaml_uielement *hit )
{
    struct xaml_popup *to_close[32];
    struct xaml_popup *p;
    UINT32 n = 0, i;

    LIST_FOR_EACH_ENTRY( p, &g_open_popups, struct xaml_popup, open_entry )
    {
        if (n >= ARRAY_SIZE( to_close )) break;
        if (p->is_open && p->light_dismiss)
        {
            struct xaml_uielement *ch = p->child ? xaml_uielement_from_inspectable( (IInspectable *)p->child ) : NULL;
            if (!hit || !ch || !elem_in_subtree( ch, hit ))
            {
                to_close[n++] = p;
                IInspectable_AddRef( p->fe.ui.obj.outer );
            }
        }
    }

    for (i = 0; i < n; i++)
    {
        pop_put_IsOpen( &to_close[i]->IPopup_iface, FALSE );
        IInspectable_Release( to_close[i]->fe.ui.obj.outer );
    }
    return n > 0;
}

BOOL xaml_is_popup_element( struct xaml_uielement *elem )
{
    return elem && elem->obj.class_id == XAML_CLASS_POPUP;
}

BOOL xaml_popup_has_open( void )
{
    return !list_empty( &g_open_popups );
}
UINT32 xaml_popup_collect_open( struct xaml_uielement **children, DOUBLE *h_offsets, DOUBLE *v_offsets, UINT32 max_count )
{
    struct xaml_popup *p;
    UINT32 n = 0;

    if (!children || !max_count) return 0;
    LIST_FOR_EACH_ENTRY( p, &g_open_popups, struct xaml_popup, open_entry )
    {
        if (n >= max_count) break;
        if (p->is_open && p->child)
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)p->child );
            if (u)
            {
                children[n] = u;
                if (h_offsets) h_offsets[n] = p->h_offset;
                if (v_offsets) v_offsets[n] = p->v_offset;
                n++;
            }
        }
    }
    return n;
}

void xaml_popup_layout_open( struct xaml_window *win )
{
    struct xaml_popup *open_pops[32];
    struct xaml_popup *p;
    UINT32 n = 0, i;
    FLOAT pw = (win && win->bounds.Width > 0.0f) ? win->bounds.Width : 1024.0f;
    FLOAT ph = (win && win->bounds.Height > 0.0f) ? win->bounds.Height : 768.0f;

    LIST_FOR_EACH_ENTRY( p, &g_open_popups, struct xaml_popup, open_entry )
    {
        if (n >= ARRAY_SIZE( open_pops )) break;
        if (p->is_open && p->child)
        {
            open_pops[n++] = p;
            IInspectable_AddRef( p->fe.ui.obj.outer );
        }
    }
    for (i = 0; i < n; i++)
    {
        p = open_pops[i];
        if (p->is_open && p->child)
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)p->child );
            if (u && (u->measure_dirty || u->arrange_dirty || (u->render_size.Width <= 0.0f && u->render_size.Height <= 0.0f)))
            {
                Size avail = { pw, ph };
                Size desired = { 0.0f, 0.0f };
                Rect arrange_rc;
                xaml_frameworkelement_fire_loading_tree( u );
                IUIElement_Measure( &u->IUIElement_iface, avail );
                IUIElement_get_DesiredSize( &u->IUIElement_iface, &desired );
                if (desired.Width > 0.0f || desired.Height > 0.0f)
                {
                    arrange_rc.X = 0.0f;
                    arrange_rc.Y = 0.0f;
                    arrange_rc.Width = desired.Width > 0.0f ? desired.Width : pw;
                    arrange_rc.Height = desired.Height > 0.0f ? desired.Height : ph;
                    IUIElement_Arrange( &u->IUIElement_iface, arrange_rc );
                    xaml_frameworkelement_sync_render_size( &p->fe, u->render_size );
                    xaml_frameworkelement_fire_loaded_tree( u );
                }
            }
            else if (u && (p->fe.ui.render_size.Width != u->render_size.Width ||
                           p->fe.ui.render_size.Height != u->render_size.Height))
            {
                xaml_frameworkelement_sync_render_size( &p->fe, u->render_size );
            }
        }
        IInspectable_Release( p->fe.ui.obj.outer );
    }
}

DEFINE_XAML_IINSPECTABLE( pop, IPopup, struct xaml_popup, &impl->fe.ui.obj )
static HRESULT WINAPI pop_get_Child( IPopup *i, IUIElement **v ) { return xaml_return_iface( impl_from_IPopup( i )->child, (void **)v ); }
static HRESULT WINAPI pop_put_Child( IPopup *i, IUIElement *v )
{
    struct xaml_popup *p = impl_from_IPopup( i );
    xaml_uielement_clear_children( &p->fe.ui );
    xaml_replace_iface( (void **)&p->child, v );
    if (v) { struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)v ); if (u) xaml_uielement_add_child( &p->fe.ui, u ); }
    if (p->is_open)
    {
        struct xaml_window *win = xaml_get_current_window();
        if (win)
        {
            win->render_dirty = TRUE;
            xaml_window_request_layout_and_render( win );
        }
    }
    return S_OK;
}
static HRESULT WINAPI pop_get_IsOpen( IPopup *i, boolean *v ) { *v = impl_from_IPopup( i )->is_open; return S_OK; }
static HRESULT WINAPI pop_put_IsOpen( IPopup *i, boolean v )
{
    struct xaml_popup *p = impl_from_IPopup( i );
    struct xaml_window *win = xaml_get_current_window();
    if (p->is_open != v)
    {
        p->is_open = v;
        pop_sync_open_list( p );
        if (v && p->child)
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)p->child );
            if (u)
            {
                FLOAT pw = (win && win->bounds.Width > 0.0f) ? win->bounds.Width : 1024.0f;
                FLOAT ph = (win && win->bounds.Height > 0.0f) ? win->bounds.Height : 768.0f;
                Size avail = { pw, ph };
                Size desired = { 0.0f, 0.0f };
                Rect arrange_rc;
                xaml_frameworkelement_fire_loading_tree( u );
                IUIElement_Measure( &u->IUIElement_iface, avail );
                IUIElement_get_DesiredSize( &u->IUIElement_iface, &desired );
                if (desired.Width > 0.0f || desired.Height > 0.0f)
                {
                    arrange_rc.X = 0.0f;
                    arrange_rc.Y = 0.0f;
                    arrange_rc.Width = desired.Width > 0.0f ? desired.Width : pw;
                    arrange_rc.Height = desired.Height > 0.0f ? desired.Height : ph;
                    IUIElement_Arrange( &u->IUIElement_iface, arrange_rc );
                    xaml_frameworkelement_sync_render_size( &p->fe, u->render_size );
                    xaml_frameworkelement_fire_loaded_tree( u );
                }
            }
        }
        xaml_ctrl_fire_event_handler( v ? &p->ev_opened : &p->ev_closed, p->fe.ui.obj.outer, NULL );
        if (!v)
            xaml_autosuggestbox_on_popup_closed( &p->fe.ui );
        if (win)
        {
            win->render_dirty = TRUE;
            xaml_window_request_layout_and_render( win );
        }
    }
    return S_OK;
}
static HRESULT WINAPI pop_get_HorizontalOffset( IPopup *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_IPopup( i )->h_offset; return S_OK; }
static HRESULT WINAPI pop_put_HorizontalOffset( IPopup *i, DOUBLE v )
{
    struct xaml_popup *p = impl_from_IPopup( i );
    if (p->h_offset != v)
    {
        struct xaml_window *win = xaml_get_current_window();
        p->h_offset = v;
        if (p->is_open && win)
        {
            win->render_dirty = TRUE;
            xaml_window_schedule_render( win, FALSE );
        }
    }
    return S_OK;
}
static HRESULT WINAPI pop_get_VerticalOffset( IPopup *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_IPopup( i )->v_offset; return S_OK; }
static HRESULT WINAPI pop_put_VerticalOffset( IPopup *i, DOUBLE v )
{
    struct xaml_popup *p = impl_from_IPopup( i );
    if (p->v_offset != v)
    {
        struct xaml_window *win = xaml_get_current_window();
        p->v_offset = v;
        if (p->is_open && win)
        {
            win->render_dirty = TRUE;
            xaml_window_schedule_render( win, FALSE );
        }
    }
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( pop, IPopup, struct xaml_popup, ChildTransitions, child_transitions, IVector_Transition )
XAML_DEFINE_VAL_PROP( pop, IPopup, struct xaml_popup, IsLightDismissEnabled, light_dismiss, boolean )
XAML_DEFINE_EVENT_PROP( pop, IPopup, struct xaml_popup, Opened, ev_opened, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( pop, IPopup, struct xaml_popup, Closed, ev_closed, __FIEventHandler_1_IInspectable )
static const IPopupVtbl pop_vtbl =
{
    pop_QueryInterface, pop_AddRef, pop_Release, pop_GetIids, pop_GetRuntimeClassName, pop_GetTrustLevel,
    pop_get_Child, pop_put_Child, pop_get_IsOpen, pop_put_IsOpen, pop_get_HorizontalOffset, pop_put_HorizontalOffset,
    pop_get_VerticalOffset, pop_put_VerticalOffset, pop_get_ChildTransitions, pop_put_ChildTransitions,
    pop_get_IsLightDismissEnabled, pop_put_IsLightDismissEnabled, pop_add_Opened, pop_remove_Opened, pop_add_Closed, pop_remove_Closed,
};
DEFINE_XAML_IINSPECTABLE( pop2, IPopup2, struct xaml_popup, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( pop2, IPopup2, struct xaml_popup, LightDismissOverlayMode, light_dismiss_mode, LightDismissOverlayMode )
static const IPopup2Vtbl pop2_vtbl = { pop2_QueryInterface, pop2_AddRef, pop2_Release, pop2_GetIids, pop2_GetRuntimeClassName, pop2_GetTrustLevel, pop2_get_LightDismissOverlayMode, pop2_put_LightDismissOverlayMode };
DEFINE_XAML_IINSPECTABLE( pop3, IPopup3, struct xaml_popup, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( pop3, IPopup3, struct xaml_popup, ShouldConstrainToRootBounds, should_constrain, boolean )
static HRESULT WINAPI pop3_get_IsConstrainedToRootBounds( IPopup3 *i, boolean *v ) { *v = impl_from_IPopup3( i )->should_constrain; return S_OK; }
static const IPopup3Vtbl pop3_vtbl = { pop3_QueryInterface, pop3_AddRef, pop3_Release, pop3_GetIids, pop3_GetRuntimeClassName, pop3_GetTrustLevel, pop3_get_ShouldConstrainToRootBounds, pop3_put_ShouldConstrainToRootBounds, pop3_get_IsConstrainedToRootBounds };
DEFINE_XAML_IINSPECTABLE( pop4, IPopup4, struct xaml_popup, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( pop4, IPopup4, struct xaml_popup, PlacementTarget, placement_target, IFrameworkElement )
XAML_DEFINE_VAL_PROP( pop4, IPopup4, struct xaml_popup, DesiredPlacement, desired_placement, PopupPlacementMode )
static HRESULT WINAPI pop4_get_ActualPlacement( IPopup4 *i, PopupPlacementMode *v ) { *v = impl_from_IPopup4( i )->desired_placement; return S_OK; }
XAML_DEFINE_EVENT_PROP( pop4, IPopup4, struct xaml_popup, ActualPlacementChanged, ev_actual_placement_changed, __FIEventHandler_1_IInspectable )
static const IPopup4Vtbl pop4_vtbl = { pop4_QueryInterface, pop4_AddRef, pop4_Release, pop4_GetIids, pop4_GetRuntimeClassName, pop4_GetTrustLevel, pop4_get_PlacementTarget, pop4_put_PlacementTarget, pop4_get_DesiredPlacement, pop4_put_DesiredPlacement, pop4_get_ActualPlacement, pop4_add_ActualPlacementChanged, pop4_remove_ActualPlacementChanged };

static HRESULT pop_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_popup *p = CONTAINING_RECORD( o, struct xaml_popup, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IPopup ))  { *out = &p->IPopup_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopup2 )) { *out = &p->IPopup2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopup3 )) { *out = &p->IPopup3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopup4 )) { *out = &p->IPopup4_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void pop_destroy( struct xaml_object *o )
{
    struct xaml_popup *p = CONTAINING_RECORD( o, struct xaml_popup, fe.ui.obj );
    if (p->in_open_list)
    {
        list_remove( &p->open_entry );
        p->in_open_list = FALSE;
    }
    if (p->child) IUIElement_Release( p->child );
    if (p->child_transitions) IVector_Transition_Release( p->child_transitions );
    if (p->placement_target) IFrameworkElement_Release( p->placement_target );
    xaml_event_list_destroy( &p->ev_opened ); xaml_event_list_destroy( &p->ev_closed );
    xaml_event_list_destroy( &p->ev_actual_placement_changed );
}
static HRESULT pop_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    desired->Width = 0.0f;
    desired->Height = 0.0f;
    return S_OK;
}
static HRESULT pop_arrange( struct xaml_uielement *elem, Rect final_rect, Size *render_size )
{
    render_size->Width = 0.0f;
    render_size->Height = 0.0f;
    return S_OK;
}
static HRESULT pop_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_popup *p = CONTAINING_RECORD( o, struct xaml_popup, fe.ui.obj );
    boolean b;
    DOUBLE d;
    if (!wcscmp( name, L"Child" ))
    {
        IUIElement *u = NULL;
        if (!val) return pop_put_Child( &p->IPopup_iface, NULL );
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&u )) && u)
        {
            HRESULT hr = pop_put_Child( &p->IPopup_iface, u );
            IUIElement_Release( u );
            return hr;
        }
        return E_INVALIDARG;
    }
    if (!wcscmp( name, L"IsOpen" ) && SUCCEEDED(xaml_unbox_boolean( val, &b )))
        return pop_put_IsOpen( &p->IPopup_iface, b );
    if (!wcscmp( name, L"HorizontalOffset" ) && SUCCEEDED(xaml_unbox_double( val, &d )))
        return pop_put_HorizontalOffset( &p->IPopup_iface, d );
    if (!wcscmp( name, L"VerticalOffset" ) && SUCCEEDED(xaml_unbox_double( val, &d )))
        return pop_put_VerticalOffset( &p->IPopup_iface, d );
    if (!wcscmp( name, L"IsLightDismissEnabled" ) && SUCCEEDED(xaml_unbox_boolean( val, &b )))
    { p->light_dismiss = b; return S_OK; }
    if (!wcscmp( name, L"ShouldConstrainToRootBounds" ) && SUCCEEDED(xaml_unbox_boolean( val, &b )))
    { p->should_constrain = b; return S_OK; }
    return E_NOTIMPL;
}
static HRESULT pop_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_popup *p = CONTAINING_RECORD( o, struct xaml_popup, fe.ui.obj );
    if (!wcscmp( name, L"Child" )) return xaml_return_iface( p->child, (void **)val );
    if (!wcscmp( name, L"IsOpen" )) return xaml_box_boolean( p->is_open, val );
    if (!wcscmp( name, L"HorizontalOffset" )) return xaml_box_double( p->h_offset, val );
    if (!wcscmp( name, L"VerticalOffset" )) return xaml_box_double( p->v_offset, val );
    if (!wcscmp( name, L"IsLightDismissEnabled" )) return xaml_box_boolean( p->light_dismiss, val );
    if (!wcscmp( name, L"ShouldConstrainToRootBounds" )) return xaml_box_boolean( p->should_constrain, val );
    return E_NOTIMPL;
}
static HRESULT pop_add_child( struct xaml_object *o, IInspectable *child )
{
    return pop_set_prop( o, L"Child", child );
}
static const struct xaml_vtable_hooks pop_hooks =
{ &xaml_frameworkelement_hooks, pop_qi, pop_destroy, pop_measure, pop_arrange, NULL, NULL, NULL, NULL, pop_set_prop, pop_get_prop, pop_add_child, NULL };
struct pop_factory { IActivationFactory IActivationFactory_iface; IPopupStatics IPopupStatics_iface; IPopupStatics2 IPopupStatics2_iface; IPopupStatics3 IPopupStatics3_iface; IPopupStatics4 IPopupStatics4_iface; };
static inline struct pop_factory *popf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pop_factory, IActivationFactory_iface ); }
static HRESULT WINAPI popf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pop_factory *f = popf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopupStatics ))  { *o = &f->IPopupStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopupStatics2 )) { *o = &f->IPopupStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopupStatics3 )) { *o = &f->IPopupStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPopupStatics4 )) { *o = &f->IPopupStatics4_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI popf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_popup *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &p->fe, XAML_CLASS_POPUP, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, &pop_hooks, NULL );
    p->IPopup_iface.lpVtbl = &pop_vtbl; p->IPopup2_iface.lpVtbl = &pop2_vtbl;
    p->IPopup3_iface.lpVtbl = &pop3_vtbl; p->IPopup4_iface.lpVtbl = &pop4_vtbl;
    p->should_constrain = TRUE;
    xaml_event_list_init( &p->ev_opened ); xaml_event_list_init( &p->ev_closed ); xaml_event_list_init( &p->ev_actual_placement_changed );
    *o = (IInspectable *)&p->IPopup_iface;
    return S_OK;
}
static const IActivationFactoryVtbl popf_vtbl = { popf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, popf_ActivateInstance };
DEFINE_IINSPECTABLE( popf_st, IPopupStatics, struct pop_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, Child, FALSE )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, IsOpen, FALSE )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, HorizontalOffset, FALSE )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, VerticalOffset, FALSE )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, ChildTransitions, FALSE )
XAML_DEFINE_DP_GETTER( popf_st, IPopupStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, IsLightDismissEnabled, FALSE )
static const IPopupStaticsVtbl popf_st_vtbl = { popf_st_QueryInterface, popf_st_AddRef, popf_st_Release, popf_st_GetIids, popf_st_GetRuntimeClassName, popf_st_GetTrustLevel, popf_st_get_ChildProperty, popf_st_get_IsOpenProperty, popf_st_get_HorizontalOffsetProperty, popf_st_get_VerticalOffsetProperty, popf_st_get_ChildTransitionsProperty, popf_st_get_IsLightDismissEnabledProperty };
DEFINE_IINSPECTABLE( popf_st2, IPopupStatics2, struct pop_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( popf_st2, IPopupStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, LightDismissOverlayMode, FALSE )
static const IPopupStatics2Vtbl popf_st2_vtbl = { popf_st2_QueryInterface, popf_st2_AddRef, popf_st2_Release, popf_st2_GetIids, popf_st2_GetRuntimeClassName, popf_st2_GetTrustLevel, popf_st2_get_LightDismissOverlayModeProperty };
DEFINE_IINSPECTABLE( popf_st3, IPopupStatics3, struct pop_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( popf_st3, IPopupStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, ShouldConstrainToRootBounds, FALSE )
static const IPopupStatics3Vtbl popf_st3_vtbl = { popf_st3_QueryInterface, popf_st3_AddRef, popf_st3_Release, popf_st3_GetIids, popf_st3_GetRuntimeClassName, popf_st3_GetTrustLevel, popf_st3_get_ShouldConstrainToRootBoundsProperty };
DEFINE_IINSPECTABLE( popf_st4, IPopupStatics4, struct pop_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( popf_st4, IPopupStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, PlacementTarget, FALSE )
XAML_DEFINE_DP_GETTER( popf_st4, IPopupStatics4, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup, DesiredPlacement, FALSE )
static const IPopupStatics4Vtbl popf_st4_vtbl = { popf_st4_QueryInterface, popf_st4_AddRef, popf_st4_Release, popf_st4_GetIids, popf_st4_GetRuntimeClassName, popf_st4_GetTrustLevel, popf_st4_get_PlacementTargetProperty, popf_st4_get_DesiredPlacementProperty };
static struct pop_factory popf_inst = { { &popf_vtbl }, { &popf_st_vtbl }, { &popf_st2_vtbl }, { &popf_st3_vtbl }, { &popf_st4_vtbl } };

/* ============================================================================
 * FlyoutShowOptions, FlyoutBaseClosingEventArgs, FlyoutBase, Flyout, FlyoutPresenter
 * ============================================================================ */
struct xaml_fso
{
    IInspectable inner;
    IFlyoutShowOptions IFlyoutShowOptions_iface;
    IInspectable *outer;
    LONG ref;
    __FIReference_1_Point *position;
    __FIReference_1_Rect *exclusion_rect;
    FlyoutShowMode show_mode;
    FlyoutPlacementMode placement;
};
static inline struct xaml_fso *fso_from_in( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_fso, inner ); }
static HRESULT WINAPI fso_in_QI( IInspectable *i, REFIID r, void **o )
{ struct xaml_fso *f = fso_from_in( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject )) { *o = &f->inner; InterlockedIncrement( &f->ref ); return S_OK; } if (IsEqualGUID( r, &IID_IFlyoutShowOptions )) { *o = &f->IFlyoutShowOptions_iface; IInspectable_AddRef( f->outer ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI fso_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &fso_from_in( i )->ref ); }
static ULONG WINAPI fso_in_Release( IInspectable *i )
{ struct xaml_fso *f = fso_from_in( i ); ULONG ref = InterlockedDecrement( &f->ref ); if (!ref) { if (f->position) IUnknown_Release( (IUnknown *)f->position ); if (f->exclusion_rect) IUnknown_Release( (IUnknown *)f->exclusion_rect ); free( f ); } return ref; }
static HRESULT WINAPI fso_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fso_in_GetRuntimeClassName( IInspectable *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutShowOptions, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutShowOptions ), n ); }
static HRESULT WINAPI fso_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl fso_in_vtbl = { fso_in_QI, fso_in_AddRef, fso_in_Release, fso_in_GetIids, fso_in_GetRuntimeClassName, fso_in_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( fso, IFlyoutShowOptions, struct xaml_fso, impl )
XAML_DEFINE_IFACE_PROP( fso, IFlyoutShowOptions, struct xaml_fso, Position, position, __FIReference_1_Point )
XAML_DEFINE_IFACE_PROP( fso, IFlyoutShowOptions, struct xaml_fso, ExclusionRect, exclusion_rect, __FIReference_1_Rect )
XAML_DEFINE_VAL_PROP( fso, IFlyoutShowOptions, struct xaml_fso, ShowMode, show_mode, FlyoutShowMode )
XAML_DEFINE_VAL_PROP( fso, IFlyoutShowOptions, struct xaml_fso, Placement, placement, FlyoutPlacementMode )
static const IFlyoutShowOptionsVtbl fso_vtbl = { fso_QueryInterface, fso_AddRef, fso_Release, fso_GetIids, fso_GetRuntimeClassName, fso_GetTrustLevel, fso_get_Position, fso_put_Position, fso_get_ExclusionRect, fso_put_ExclusionRect, fso_get_ShowMode, fso_put_ShowMode, fso_get_Placement, fso_put_Placement };
struct fso_factory { IActivationFactory IActivationFactory_iface; IFlyoutShowOptionsFactory IFlyoutShowOptionsFactory_iface; };
static inline struct fso_factory *fsof_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fso_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fsof_QI( IActivationFactory *i, REFIID r, void **o ) { struct fso_factory *f = fsof_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IFlyoutShowOptionsFactory )) { *o = &f->IFlyoutShowOptionsFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT fso_create( IInspectable *outer, IInspectable **inner, IFlyoutShowOptions **out )
{ struct xaml_fso *f = calloc( 1, sizeof(*f) ); if (!f) return E_OUTOFMEMORY; f->inner.lpVtbl = &fso_in_vtbl; f->IFlyoutShowOptions_iface.lpVtbl = &fso_vtbl; f->outer = outer ? outer : &f->inner; f->ref = 1; if (inner) { *inner = &f->inner; *out = &f->IFlyoutShowOptions_iface; IInspectable_AddRef( f->outer ); } else *out = &f->IFlyoutShowOptions_iface; return S_OK; }
static HRESULT WINAPI fsof_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fso_create( NULL, NULL, (IFlyoutShowOptions **)o ); }
static const IActivationFactoryVtbl fsof_vtbl = { fsof_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fsof_ActivateInstance };
DEFINE_IINSPECTABLE( fsof_cf, IFlyoutShowOptionsFactory, struct fso_factory, IActivationFactory_iface )
static HRESULT WINAPI fsof_CreateInstance( IFlyoutShowOptionsFactory *i, IInspectable *outer, IInspectable **inner, IFlyoutShowOptions **out ) { return fso_create( outer, inner, out ); }
static const IFlyoutShowOptionsFactoryVtbl fsof_cf_vtbl = { fsof_cf_QueryInterface, fsof_cf_AddRef, fsof_cf_Release, fsof_cf_GetIids, fsof_cf_GetRuntimeClassName, fsof_cf_GetTrustLevel, fsof_CreateInstance };
static struct fso_factory fsof_inst = { { &fsof_vtbl }, { &fsof_cf_vtbl } };

/* FlyoutBaseClosingEventArgs */
struct xaml_fb_closing_args { IFlyoutBaseClosingEventArgs IFlyoutBaseClosingEventArgs_iface; LONG ref; boolean cancel; };
static inline struct xaml_fb_closing_args *fbca_from( IFlyoutBaseClosingEventArgs *i ) { return CONTAINING_RECORD( i, struct xaml_fb_closing_args, IFlyoutBaseClosingEventArgs_iface ); }
static HRESULT WINAPI fbca_QI( IFlyoutBaseClosingEventArgs *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IFlyoutBaseClosingEventArgs )) { *o = i; InterlockedIncrement( &fbca_from( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI fbca_AddRef( IFlyoutBaseClosingEventArgs *i ) { return InterlockedIncrement( &fbca_from( i )->ref ); }
static ULONG WINAPI fbca_Release( IFlyoutBaseClosingEventArgs *i ) { struct xaml_fb_closing_args *a = fbca_from( i ); ULONG ref = InterlockedDecrement( &a->ref ); if (!ref) free( a ); return ref; }
static HRESULT WINAPI fbca_GetIids( IFlyoutBaseClosingEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fbca_GetRuntimeClassName( IFlyoutBaseClosingEventArgs *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBaseClosingEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBaseClosingEventArgs ), n ); }
static HRESULT WINAPI fbca_GetTrustLevel( IFlyoutBaseClosingEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fbca_get_Cancel( IFlyoutBaseClosingEventArgs *i, boolean *v ) { *v = fbca_from( i )->cancel; return S_OK; }
static HRESULT WINAPI fbca_put_Cancel( IFlyoutBaseClosingEventArgs *i, boolean v ) { fbca_from( i )->cancel = v; return S_OK; }
static const IFlyoutBaseClosingEventArgsVtbl fbca_vtbl = { fbca_QI, fbca_AddRef, fbca_Release, fbca_GetIids, fbca_GetRuntimeClassName, fbca_GetTrustLevel, fbca_get_Cancel, fbca_put_Cancel };

static void fb_open_host_popup( struct xaml_flyout_base *fb, IFrameworkElement *target );
static void fb_close_host_popup( struct xaml_flyout_base *fb );

/* FlyoutBase */
static void fb_do_show( struct xaml_flyout_base *fb, IFrameworkElement *target )
{
    xaml_replace_iface( (void **)&fb->target, target );
    xaml_ctrl_fire_event_handler( &fb->ev_opening, fb->obj.outer, NULL );
    fb->is_open = TRUE;
    fb_open_host_popup( fb, target );
    xaml_ctrl_fire_event_handler( &fb->ev_opened, fb->obj.outer, NULL );
}

static void fb_do_hide( struct xaml_flyout_base *fb )
{
    if (!fb->is_open) return;
    if (!list_empty( &fb->ev_closing.handlers ))
    {
        struct xaml_fb_closing_args *a = calloc( 1, sizeof(*a) );
        if (a)
        {
            boolean cancel = FALSE;
            a->IFlyoutBaseClosingEventArgs_iface.lpVtbl = &fbca_vtbl; a->ref = 1;
            xaml_ctrl_fire_event_handler( &fb->ev_closing, fb->obj.outer, (IInspectable *)&a->IFlyoutBaseClosingEventArgs_iface );
            cancel = a->cancel;
            IFlyoutBaseClosingEventArgs_Release( &a->IFlyoutBaseClosingEventArgs_iface );
            if (cancel) return;
        }
    }
    fb->is_open = FALSE;
    fb_close_host_popup( fb );
    xaml_ctrl_fire_event_handler( &fb->ev_closed, fb->obj.outer, NULL );
}

DEFINE_XAML_IINSPECTABLE( fb, IFlyoutBase, struct xaml_flyout_base, &impl->obj )
XAML_DEFINE_VAL_PROP( fb, IFlyoutBase, struct xaml_flyout_base, Placement, placement, FlyoutPlacementMode )
XAML_DEFINE_EVENT_PROP( fb, IFlyoutBase, struct xaml_flyout_base, Opened, ev_opened, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( fb, IFlyoutBase, struct xaml_flyout_base, Closed, ev_closed, __FIEventHandler_1_IInspectable )
XAML_DEFINE_EVENT_PROP( fb, IFlyoutBase, struct xaml_flyout_base, Opening, ev_opening, __FIEventHandler_1_IInspectable )
static HRESULT WINAPI fb_ShowAt( IFlyoutBase *i, IFrameworkElement *target ) { fb_do_show( impl_from_IFlyoutBase( i ), target ); return S_OK; }
static HRESULT WINAPI fb_Hide( IFlyoutBase *i ) { fb_do_hide( impl_from_IFlyoutBase( i ) ); return S_OK; }
static const IFlyoutBaseVtbl fb_vtbl = { fb_QueryInterface, fb_AddRef, fb_Release, fb_GetIids, fb_GetRuntimeClassName, fb_GetTrustLevel, fb_get_Placement, fb_put_Placement, fb_add_Opened, fb_remove_Opened, fb_add_Closed, fb_remove_Closed, fb_add_Opening, fb_remove_Opening, fb_ShowAt, fb_Hide };

DEFINE_XAML_IINSPECTABLE( fb2, IFlyoutBase2, struct xaml_flyout_base, &impl->obj )
static HRESULT WINAPI fb2_get_Target( IFlyoutBase2 *i, IFrameworkElement **v ) { return xaml_return_iface( impl_from_IFlyoutBase2( i )->target, (void **)v ); }
XAML_DEFINE_VAL_PROP( fb2, IFlyoutBase2, struct xaml_flyout_base, AllowFocusOnInteraction, allow_focus_on_interaction, boolean )
XAML_DEFINE_VAL_PROP( fb2, IFlyoutBase2, struct xaml_flyout_base, LightDismissOverlayMode, light_dismiss_overlay_mode, LightDismissOverlayMode )
XAML_DEFINE_VAL_PROP( fb2, IFlyoutBase2, struct xaml_flyout_base, AllowFocusWhenDisabled, allow_focus_when_disabled, boolean )
XAML_DEFINE_VAL_PROP( fb2, IFlyoutBase2, struct xaml_flyout_base, ElementSoundMode, element_sound_mode, ElementSoundMode )
XAML_DEFINE_EVENT_PROP( fb2, IFlyoutBase2, struct xaml_flyout_base, Closing, ev_closing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CPrimitives__CFlyoutBase_Windows__CUI__CXaml__CControls__CPrimitives__CFlyoutBaseClosingEventArgs )
static const IFlyoutBase2Vtbl fb2_vtbl = { fb2_QueryInterface, fb2_AddRef, fb2_Release, fb2_GetIids, fb2_GetRuntimeClassName, fb2_GetTrustLevel, fb2_get_Target, fb2_get_AllowFocusOnInteraction, fb2_put_AllowFocusOnInteraction, fb2_get_LightDismissOverlayMode, fb2_put_LightDismissOverlayMode, fb2_get_AllowFocusWhenDisabled, fb2_put_AllowFocusWhenDisabled, fb2_get_ElementSoundMode, fb2_put_ElementSoundMode, fb2_add_Closing, fb2_remove_Closing };

DEFINE_XAML_IINSPECTABLE( fb3, IFlyoutBase3, struct xaml_flyout_base, &impl->obj )
XAML_DEFINE_IFACE_PROP( fb3, IFlyoutBase3, struct xaml_flyout_base, OverlayInputPassThroughElement, overlay_input_pass_through, IDependencyObject )
static const IFlyoutBase3Vtbl fb3_vtbl = { fb3_QueryInterface, fb3_AddRef, fb3_Release, fb3_GetIids, fb3_GetRuntimeClassName, fb3_GetTrustLevel, fb3_get_OverlayInputPassThroughElement, fb3_put_OverlayInputPassThroughElement };

DEFINE_XAML_IINSPECTABLE( fb4, IFlyoutBase4, struct xaml_flyout_base, &impl->obj )
static HRESULT WINAPI fb4_TryInvokeKeyboardAccelerator( IFlyoutBase4 *i, IProcessKeyboardAcceleratorEventArgs *args ) { return S_OK; }
static const IFlyoutBase4Vtbl fb4_vtbl = { fb4_QueryInterface, fb4_AddRef, fb4_Release, fb4_GetIids, fb4_GetRuntimeClassName, fb4_GetTrustLevel, fb4_TryInvokeKeyboardAccelerator };

DEFINE_XAML_IINSPECTABLE( fb5, IFlyoutBase5, struct xaml_flyout_base, &impl->obj )
XAML_DEFINE_VAL_PROP( fb5, IFlyoutBase5, struct xaml_flyout_base, ShowMode, show_mode, FlyoutShowMode )
static HRESULT WINAPI fb5_get_InputDevicePrefersPrimaryCommands( IFlyoutBase5 *i, boolean *v ) { *v = FALSE; return S_OK; }
XAML_DEFINE_VAL_PROP( fb5, IFlyoutBase5, struct xaml_flyout_base, AreOpenCloseAnimationsEnabled, are_open_close_animations_enabled, boolean )
static HRESULT WINAPI fb5_get_IsOpen( IFlyoutBase5 *i, boolean *v ) { *v = impl_from_IFlyoutBase5( i )->is_open; return S_OK; }
static HRESULT WINAPI fb5_ShowAtWithOptions( IFlyoutBase5 *i, IDependencyObject *target, IFlyoutShowOptions *opts )
{
    IFrameworkElement *fe = NULL;
    if (target) IDependencyObject_QueryInterface( target, &IID_IFrameworkElement, (void **)&fe );
    fb_do_show( impl_from_IFlyoutBase5( i ), fe );
    if (fe) IFrameworkElement_Release( fe );
    return S_OK;
}
static const IFlyoutBase5Vtbl fb5_vtbl = { fb5_QueryInterface, fb5_AddRef, fb5_Release, fb5_GetIids, fb5_GetRuntimeClassName, fb5_GetTrustLevel, fb5_get_ShowMode, fb5_put_ShowMode, fb5_get_InputDevicePrefersPrimaryCommands, fb5_get_AreOpenCloseAnimationsEnabled, fb5_put_AreOpenCloseAnimationsEnabled, fb5_get_IsOpen, fb5_ShowAtWithOptions };

DEFINE_XAML_IINSPECTABLE( fb6, IFlyoutBase6, struct xaml_flyout_base, &impl->obj )
XAML_DEFINE_VAL_PROP( fb6, IFlyoutBase6, struct xaml_flyout_base, ShouldConstrainToRootBounds, should_constrain_to_root_bounds, boolean )
static HRESULT WINAPI fb6_get_IsConstrainedToRootBounds( IFlyoutBase6 *i, boolean *v ) { *v = impl_from_IFlyoutBase6( i )->should_constrain_to_root_bounds; return S_OK; }
static HRESULT WINAPI fb6_get_XamlRoot( IFlyoutBase6 *i, IXamlRoot **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI fb6_put_XamlRoot( IFlyoutBase6 *i, IXamlRoot *v ) { return S_OK; }
static const IFlyoutBase6Vtbl fb6_vtbl = { fb6_QueryInterface, fb6_AddRef, fb6_Release, fb6_GetIids, fb6_GetRuntimeClassName, fb6_GetTrustLevel, fb6_get_ShouldConstrainToRootBounds, fb6_put_ShouldConstrainToRootBounds, fb6_get_IsConstrainedToRootBounds, fb6_get_XamlRoot, fb6_put_XamlRoot };

DEFINE_XAML_IINSPECTABLE( fb_ov, IFlyoutBaseOverrides, struct xaml_flyout_base, &impl->obj )
static HRESULT WINAPI fb_ov_CreatePresenter( IFlyoutBaseOverrides *i, IControl **res ) { *res = NULL; return S_OK; }
static const IFlyoutBaseOverridesVtbl fb_ov_vtbl = { fb_ov_QueryInterface, fb_ov_AddRef, fb_ov_Release, fb_ov_GetIids, fb_ov_GetRuntimeClassName, fb_ov_GetTrustLevel, fb_ov_CreatePresenter };
DEFINE_XAML_IINSPECTABLE( fb_ov4, IFlyoutBaseOverrides4, struct xaml_flyout_base, &impl->obj )
static HRESULT WINAPI fb_ov4_OnProcessKeyboardAccelerators( IFlyoutBaseOverrides4 *i, IProcessKeyboardAcceleratorEventArgs *args ) { return S_OK; }
static const IFlyoutBaseOverrides4Vtbl fb_ov4_vtbl = { fb_ov4_QueryInterface, fb_ov4_AddRef, fb_ov4_Release, fb_ov4_GetIids, fb_ov4_GetRuntimeClassName, fb_ov4_GetTrustLevel, fb_ov4_OnProcessKeyboardAccelerators };

static HRESULT fb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_flyout_base *f = CONTAINING_RECORD( o, struct xaml_flyout_base, obj );
    if (IsEqualGUID( r, &IID_IFlyoutBase ))           { *out = &f->IFlyoutBase_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBase2 ))          { *out = &f->IFlyoutBase2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBase3 ))          { *out = &f->IFlyoutBase3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBase4 ))          { *out = &f->IFlyoutBase4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBase5 ))          { *out = &f->IFlyoutBase5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBase6 ))          { *out = &f->IFlyoutBase6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseOverrides ))  { *out = &f->IFlyoutBaseOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseOverrides4 )) { *out = &f->IFlyoutBaseOverrides4_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void fb_destroy( struct xaml_object *o )
{
    struct xaml_flyout_base *f = CONTAINING_RECORD( o, struct xaml_flyout_base, obj );
    fb_close_host_popup( f );
    if (f->target) IFrameworkElement_Release( f->target );
    if (f->overlay_input_pass_through) IDependencyObject_Release( f->overlay_input_pass_through );
    if (f->flyout_presenter_style) IStyle_Release( f->flyout_presenter_style );
    xaml_event_list_destroy( &f->ev_opened ); xaml_event_list_destroy( &f->ev_closed );
    xaml_event_list_destroy( &f->ev_opening ); xaml_event_list_destroy( &f->ev_closing );
}
static HRESULT fb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_flyout_base *f = CONTAINING_RECORD( o, struct xaml_flyout_base, obj );
    if (!wcscmp( name, L"Placement" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { f->placement = (FlyoutPlacementMode)i32; return S_OK; }
    }
    else if (!wcscmp( name, L"LightDismissOverlayMode" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { f->light_dismiss_overlay_mode = (LightDismissOverlayMode)i32; return S_OK; }
    }
    else if (!wcscmp( name, L"AllowFocusOnInteraction" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { f->allow_focus_on_interaction = b; return S_OK; }
    }
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_flyout_base_hooks = { &xaml_dependency_object_hooks, fb_qi, fb_destroy, NULL, NULL, NULL, NULL, NULL, NULL, fb_set_prop };
void xaml_flyout_base_init( struct xaml_flyout_base *f, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_object_init( &f->obj, cid, cls, h ? h : &xaml_flyout_base_hooks, outer );
    f->IFlyoutBase_iface.lpVtbl = &fb_vtbl; f->IFlyoutBase2_iface.lpVtbl = &fb2_vtbl;
    f->IFlyoutBase3_iface.lpVtbl = &fb3_vtbl; f->IFlyoutBase4_iface.lpVtbl = &fb4_vtbl;
    f->IFlyoutBase5_iface.lpVtbl = &fb5_vtbl; f->IFlyoutBase6_iface.lpVtbl = &fb6_vtbl;
    f->IFlyoutBaseOverrides_iface.lpVtbl = &fb_ov_vtbl; f->IFlyoutBaseOverrides4_iface.lpVtbl = &fb_ov4_vtbl;
    f->allow_focus_on_interaction = TRUE; f->are_open_close_animations_enabled = TRUE; f->should_constrain_to_root_bounds = TRUE;
    xaml_event_list_init( &f->ev_opened ); xaml_event_list_init( &f->ev_closed );
    xaml_event_list_init( &f->ev_opening ); xaml_event_list_init( &f->ev_closing );
}

struct fb_factory
{
    IActivationFactory IActivationFactory_iface;
    IFlyoutBaseFactory IFlyoutBaseFactory_iface;
    IFlyoutBaseStatics IFlyoutBaseStatics_iface;
    IFlyoutBaseStatics2 IFlyoutBaseStatics2_iface;
    IFlyoutBaseStatics3 IFlyoutBaseStatics3_iface;
    IFlyoutBaseStatics5 IFlyoutBaseStatics5_iface;
    IFlyoutBaseStatics6 IFlyoutBaseStatics6_iface;
};
static inline struct fb_factory *fbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fb_factory *f = fbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseFactory ))  { *o = &f->IFlyoutBaseFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseStatics ))  { *o = &f->IFlyoutBaseStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseStatics2 )) { *o = &f->IFlyoutBaseStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseStatics3 )) { *o = &f->IFlyoutBaseStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseStatics5 )) { *o = &f->IFlyoutBaseStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFlyoutBaseStatics6 )) { *o = &f->IFlyoutBaseStatics6_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fbf_vtbl = { fbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( fbf_cf, IFlyoutBaseFactory, struct fb_factory, IActivationFactory_iface )
static HRESULT WINAPI fbf_CreateInstance( IFlyoutBaseFactory *i, IInspectable *outer, IInspectable **inner, IFlyoutBase **out )
{ struct xaml_flyout_base *f = calloc( 1, sizeof(*f) ); if (!f) return E_OUTOFMEMORY; xaml_flyout_base_init( f, XAML_CLASS_FLYOUT_BASE, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, &xaml_flyout_base_hooks, outer ); if (inner) { *inner = &f->obj.inner_inspectable; *out = &f->IFlyoutBase_iface; IInspectable_AddRef( f->obj.outer ); } else *out = &f->IFlyoutBase_iface; return S_OK; }
static const IFlyoutBaseFactoryVtbl fbf_cf_vtbl = { fbf_cf_QueryInterface, fbf_cf_AddRef, fbf_cf_Release, fbf_cf_GetIids, fbf_cf_GetRuntimeClassName, fbf_cf_GetTrustLevel, fbf_CreateInstance };

DEFINE_IINSPECTABLE( fbf_st, IFlyoutBaseStatics, struct fb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fbf_st, IFlyoutBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, Placement, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st, IFlyoutBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, AttachedFlyout, TRUE )
static HRESULT WINAPI fbf_st_GetAttachedFlyout( IFlyoutBaseStatics *i, IFrameworkElement *el, IFlyoutBase **res )
{ IInspectable *v = NULL; HRESULT hr = xaml_ctrl_get_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, L"AttachedFlyout", &v ); *res = NULL; if (SUCCEEDED(hr) && v) { IInspectable_QueryInterface( v, &IID_IFlyoutBase, (void **)res ); IInspectable_Release( v ); } return S_OK; }
static HRESULT WINAPI fbf_st_SetAttachedFlyout( IFlyoutBaseStatics *i, IFrameworkElement *el, IFlyoutBase *v )
{ return xaml_ctrl_set_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, L"AttachedFlyout", (IInspectable *)v ); }
static HRESULT WINAPI fbf_st_ShowAttachedFlyout( IFlyoutBaseStatics *i, IFrameworkElement *owner )
{ IFlyoutBase *fly = NULL; fbf_st_GetAttachedFlyout( i, owner, &fly ); if (fly) { IFlyoutBase_ShowAt( fly, owner ); IFlyoutBase_Release( fly ); } return S_OK; }
static const IFlyoutBaseStaticsVtbl fbf_st_vtbl = { fbf_st_QueryInterface, fbf_st_AddRef, fbf_st_Release, fbf_st_GetIids, fbf_st_GetRuntimeClassName, fbf_st_GetTrustLevel, fbf_st_get_PlacementProperty, fbf_st_get_AttachedFlyoutProperty, fbf_st_GetAttachedFlyout, fbf_st_SetAttachedFlyout, fbf_st_ShowAttachedFlyout };

DEFINE_IINSPECTABLE( fbf_st2, IFlyoutBaseStatics2, struct fb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fbf_st2, IFlyoutBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, AllowFocusOnInteraction, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st2, IFlyoutBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, LightDismissOverlayMode, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st2, IFlyoutBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, AllowFocusWhenDisabled, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st2, IFlyoutBaseStatics2, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, ElementSoundMode, FALSE )
static const IFlyoutBaseStatics2Vtbl fbf_st2_vtbl = { fbf_st2_QueryInterface, fbf_st2_AddRef, fbf_st2_Release, fbf_st2_GetIids, fbf_st2_GetRuntimeClassName, fbf_st2_GetTrustLevel, fbf_st2_get_AllowFocusOnInteractionProperty, fbf_st2_get_LightDismissOverlayModeProperty, fbf_st2_get_AllowFocusWhenDisabledProperty, fbf_st2_get_ElementSoundModeProperty };
DEFINE_IINSPECTABLE( fbf_st3, IFlyoutBaseStatics3, struct fb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fbf_st3, IFlyoutBaseStatics3, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, OverlayInputPassThroughElement, FALSE )
static const IFlyoutBaseStatics3Vtbl fbf_st3_vtbl = { fbf_st3_QueryInterface, fbf_st3_AddRef, fbf_st3_Release, fbf_st3_GetIids, fbf_st3_GetRuntimeClassName, fbf_st3_GetTrustLevel, fbf_st3_get_OverlayInputPassThroughElementProperty };
DEFINE_IINSPECTABLE( fbf_st5, IFlyoutBaseStatics5, struct fb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fbf_st5, IFlyoutBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, Target, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st5, IFlyoutBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, ShowMode, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st5, IFlyoutBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, InputDevicePrefersPrimaryCommands, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st5, IFlyoutBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, AreOpenCloseAnimationsEnabled, FALSE )
XAML_DEFINE_DP_GETTER( fbf_st5, IFlyoutBaseStatics5, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, IsOpen, FALSE )
static const IFlyoutBaseStatics5Vtbl fbf_st5_vtbl = { fbf_st5_QueryInterface, fbf_st5_AddRef, fbf_st5_Release, fbf_st5_GetIids, fbf_st5_GetRuntimeClassName, fbf_st5_GetTrustLevel, fbf_st5_get_TargetProperty, fbf_st5_get_ShowModeProperty, fbf_st5_get_InputDevicePrefersPrimaryCommandsProperty, fbf_st5_get_AreOpenCloseAnimationsEnabledProperty, fbf_st5_get_IsOpenProperty };
DEFINE_IINSPECTABLE( fbf_st6, IFlyoutBaseStatics6, struct fb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( fbf_st6, IFlyoutBaseStatics6, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase, ShouldConstrainToRootBounds, FALSE )
static const IFlyoutBaseStatics6Vtbl fbf_st6_vtbl = { fbf_st6_QueryInterface, fbf_st6_AddRef, fbf_st6_Release, fbf_st6_GetIids, fbf_st6_GetRuntimeClassName, fbf_st6_GetTrustLevel, fbf_st6_get_ShouldConstrainToRootBoundsProperty };
static struct fb_factory fbf_inst = { { &fbf_vtbl }, { &fbf_cf_vtbl }, { &fbf_st_vtbl }, { &fbf_st2_vtbl }, { &fbf_st3_vtbl }, { &fbf_st5_vtbl }, { &fbf_st6_vtbl } };

/* Flyout & FlyoutPresenter */
struct xaml_flyout { struct xaml_flyout_base base; IFlyout IFlyout_iface; IUIElement *content; };
DEFINE_XAML_IINSPECTABLE( fly, IFlyout, struct xaml_flyout, &impl->base.obj )
XAML_DEFINE_IFACE_PROP( fly, IFlyout, struct xaml_flyout, Content, content, IUIElement )
XAML_DEFINE_IFACE_PROP( fly, IFlyout, struct xaml_flyout, FlyoutPresenterStyle, base.flyout_presenter_style, IStyle )
static const IFlyoutVtbl fly_vtbl = { fly_QueryInterface, fly_AddRef, fly_Release, fly_GetIids, fly_GetRuntimeClassName, fly_GetTrustLevel, fly_get_Content, fly_put_Content, fly_get_FlyoutPresenterStyle, fly_put_FlyoutPresenterStyle };
static HRESULT fly_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_flyout *f = CONTAINING_RECORD( o, struct xaml_flyout, base.obj ); if (IsEqualGUID( r, &IID_IFlyout )) { *out = &f->IFlyout_iface; return S_OK; } return E_NOINTERFACE; }
static void fly_destroy( struct xaml_object *o ) { struct xaml_flyout *f = CONTAINING_RECORD( o, struct xaml_flyout, base.obj ); if (f->content) IUIElement_Release( f->content ); }
static HRESULT fly_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_flyout *f = CONTAINING_RECORD( o, struct xaml_flyout, base.obj );
    if (!wcscmp( name, L"Content" ))
    {
        IUIElement *u = NULL;
        if (!val) { xaml_replace_iface( (void **)&f->content, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&u )) && u)
        {
            xaml_replace_iface( (void **)&f->content, u );
            IUIElement_Release( u );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FlyoutPresenterStyle" ))
    {
        IStyle *st = NULL;
        if (!val) { xaml_replace_iface( (void **)&f->base.flyout_presenter_style, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&st )) && st)
        {
            xaml_replace_iface( (void **)&f->base.flyout_presenter_style, st );
            IStyle_Release( st );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT fly_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_flyout *f = CONTAINING_RECORD( o, struct xaml_flyout, base.obj );
    if (!wcscmp( name, L"Content" )) return xaml_return_iface( f->content, (void **)val );
    if (!wcscmp( name, L"FlyoutPresenterStyle" )) return xaml_return_iface( f->base.flyout_presenter_style, (void **)val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks fly_hooks = { &xaml_flyout_base_hooks, fly_qi, fly_destroy, NULL, NULL, NULL, NULL, NULL, NULL, fly_set_prop, fly_get_prop };
struct fly_factory { IActivationFactory IActivationFactory_iface; IFlyoutFactory IFlyoutFactory_iface; IFlyoutStatics IFlyoutStatics_iface; };
static inline struct fly_factory *flyf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fly_factory, IActivationFactory_iface ); }
static HRESULT WINAPI flyf_QI( IActivationFactory *i, REFIID r, void **o ) { struct fly_factory *f = flyf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IFlyoutFactory )) { *o = &f->IFlyoutFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IFlyoutStatics )) { *o = &f->IFlyoutStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT fly_create( IInspectable *outer, IInspectable **inner, IFlyout **out )
{ struct xaml_flyout *f = calloc( 1, sizeof(*f) ); if (!f) return E_OUTOFMEMORY; xaml_flyout_base_init( &f->base, XAML_CLASS_FLYOUT, RuntimeClass_Windows_UI_Xaml_Controls_Flyout, &fly_hooks, outer ); f->IFlyout_iface.lpVtbl = &fly_vtbl; if (inner) { *inner = &f->base.obj.inner_inspectable; *out = &f->IFlyout_iface; IInspectable_AddRef( f->base.obj.outer ); } else *out = &f->IFlyout_iface; return S_OK; }
static HRESULT WINAPI flyf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fly_create( NULL, NULL, (IFlyout **)o ); }
static const IActivationFactoryVtbl flyf_vtbl = { flyf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, flyf_ActivateInstance };
DEFINE_IINSPECTABLE( flyf_cf, IFlyoutFactory, struct fly_factory, IActivationFactory_iface )
static HRESULT WINAPI flyf_CreateInstance( IFlyoutFactory *i, IInspectable *outer, IInspectable **inner, IFlyout **out ) { return fly_create( outer, inner, out ); }
static const IFlyoutFactoryVtbl flyf_cf_vtbl = { flyf_cf_QueryInterface, flyf_cf_AddRef, flyf_cf_Release, flyf_cf_GetIids, flyf_cf_GetRuntimeClassName, flyf_cf_GetTrustLevel, flyf_CreateInstance };
DEFINE_IINSPECTABLE( flyf_st, IFlyoutStatics, struct fly_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( flyf_st, IFlyoutStatics, RuntimeClass_Windows_UI_Xaml_Controls_Flyout, Content, FALSE )
XAML_DEFINE_DP_GETTER( flyf_st, IFlyoutStatics, RuntimeClass_Windows_UI_Xaml_Controls_Flyout, FlyoutPresenterStyle, FALSE )
static const IFlyoutStaticsVtbl flyf_st_vtbl = { flyf_st_QueryInterface, flyf_st_AddRef, flyf_st_Release, flyf_st_GetIids, flyf_st_GetRuntimeClassName, flyf_st_GetTrustLevel, flyf_st_get_ContentProperty, flyf_st_get_FlyoutPresenterStyleProperty };
static struct fly_factory flyf_inst = { { &flyf_vtbl }, { &flyf_cf_vtbl }, { &flyf_st_vtbl } };

struct xaml_fpres { struct xaml_content_control cc; IFlyoutPresenter IFlyoutPresenter_iface; };
DEFINE_XAML_IINSPECTABLE( fpres, IFlyoutPresenter, struct xaml_fpres, &impl->cc.ctrl.fe.ui.obj )
static const IFlyoutPresenterVtbl fpres_vtbl = { fpres_QueryInterface, fpres_AddRef, fpres_Release, fpres_GetIids, fpres_GetRuntimeClassName, fpres_GetTrustLevel };
static HRESULT fpres_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_fpres *f = CONTAINING_RECORD( o, struct xaml_fpres, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IFlyoutPresenter )) { *out = &f->IFlyoutPresenter_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks fpres_hooks = { &xaml_content_control_hooks, fpres_qi, NULL };
struct fpres_factory { IActivationFactory IActivationFactory_iface; IFlyoutPresenterFactory IFlyoutPresenterFactory_iface; };
static inline struct fpres_factory *fpresf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fpres_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fpresf_QI( IActivationFactory *i, REFIID r, void **o ) { struct fpres_factory *f = fpresf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IFlyoutPresenterFactory )) { *o = &f->IFlyoutPresenterFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT fpres_create( IInspectable *outer, IInspectable **inner, IFlyoutPresenter **out )
{ struct xaml_fpres *f = calloc( 1, sizeof(*f) ); if (!f) return E_OUTOFMEMORY; xaml_content_control_init( &f->cc, XAML_CLASS_FLYOUT_PRESENTER, RuntimeClass_Windows_UI_Xaml_Controls_FlyoutPresenter, &fpres_hooks, outer ); f->IFlyoutPresenter_iface.lpVtbl = &fpres_vtbl; if (inner) { *inner = &f->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &f->IFlyoutPresenter_iface; IInspectable_AddRef( f->cc.ctrl.fe.ui.obj.outer ); } else *out = &f->IFlyoutPresenter_iface; return S_OK; }
static HRESULT WINAPI fpresf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return fpres_create( NULL, NULL, (IFlyoutPresenter **)o ); }
static const IActivationFactoryVtbl fpresf_vtbl = { fpresf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fpresf_ActivateInstance };
DEFINE_IINSPECTABLE( fpresf_cf, IFlyoutPresenterFactory, struct fpres_factory, IActivationFactory_iface )
static HRESULT WINAPI fpresf_CreateInstance( IFlyoutPresenterFactory *i, IInspectable *outer, IInspectable **inner, IFlyoutPresenter **out ) { return fpres_create( outer, inner, out ); }
static const IFlyoutPresenterFactoryVtbl fpresf_cf_vtbl = { fpresf_cf_QueryInterface, fpresf_cf_AddRef, fpresf_cf_Release, fpresf_cf_GetIids, fpresf_cf_GetRuntimeClassName, fpresf_cf_GetTrustLevel, fpresf_CreateInstance };
static struct fpres_factory fpresf_inst = { { &fpresf_vtbl }, { &fpresf_cf_vtbl } };

/* ============================================================================
 * MenuFlyout & MenuFlyoutItemBase / Item / SubItem / Separator / ToggleMenuFlyoutItem
 * ============================================================================ */
struct mfi_iter
{
    IIterator_MenuFlyoutItemBase iter_iface;
    LONG ref;
    IMenuFlyoutItemBase **items;
    UINT32 count;
    UINT32 idx;
};
static inline struct mfi_iter *mfii_from( IIterator_MenuFlyoutItemBase *i ) { return CONTAINING_RECORD( i, struct mfi_iter, iter_iface ); }
static HRESULT WINAPI mfii_QI( IIterator_MenuFlyoutItemBase *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_MenuFlyoutItemBase )) { *o = i; InterlockedIncrement( &mfii_from( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI mfii_AddRef( IIterator_MenuFlyoutItemBase *i ) { return InterlockedIncrement( &mfii_from( i )->ref ); }
static ULONG WINAPI mfii_Release( IIterator_MenuFlyoutItemBase *i ) { struct mfi_iter *it = mfii_from( i ); ULONG ref = InterlockedDecrement( &it->ref ); if (!ref) { UINT32 k; for (k = 0; k < it->count; k++) if (it->items[k]) IMenuFlyoutItemBase_Release( it->items[k] ); free( it->items ); free( it ); } return ref; }
static HRESULT WINAPI mfii_GetIids( IIterator_MenuFlyoutItemBase *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mfii_GetRuntimeClassName( IIterator_MenuFlyoutItemBase *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI mfii_GetTrustLevel( IIterator_MenuFlyoutItemBase *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mfii_get_Current( IIterator_MenuFlyoutItemBase *i, IMenuFlyoutItemBase **v ) { struct mfi_iter *it = mfii_from( i ); if (it->idx >= it->count) { *v = NULL; return E_BOUNDS; } return xaml_return_iface( it->items[it->idx], (void **)v ); }
static HRESULT WINAPI mfii_get_HasCurrent( IIterator_MenuFlyoutItemBase *i, boolean *v ) { *v = (mfii_from( i )->idx < mfii_from( i )->count); return S_OK; }
static HRESULT WINAPI mfii_MoveNext( IIterator_MenuFlyoutItemBase *i, boolean *v ) { struct mfi_iter *it = mfii_from( i ); if (it->idx < it->count) it->idx++; *v = (it->idx < it->count); return S_OK; }
static HRESULT WINAPI mfii_GetMany( IIterator_MenuFlyoutItemBase *i, UINT32 cap, IMenuFlyoutItemBase **items, UINT32 *a ) { struct mfi_iter *it = mfii_from( i ); UINT32 n = 0; while (n < cap && it->idx < it->count) { items[n] = it->items[it->idx++]; if (items[n]) IMenuFlyoutItemBase_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static const IIterator_MenuFlyoutItemBaseVtbl mfii_vtbl = { mfii_QI, mfii_AddRef, mfii_Release, mfii_GetIids, mfii_GetRuntimeClassName, mfii_GetTrustLevel, mfii_get_Current, mfii_get_HasCurrent, mfii_MoveNext, mfii_GetMany };

struct mfi_vec
{
    IVector_MenuFlyoutItemBase vec_iface;
    IVectorView_MenuFlyoutItemBase view_iface;
    IIterable_MenuFlyoutItemBase iter_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;
    IMenuFlyoutItemBase **items;
    UINT32 count;
    UINT32 cap;
};
static inline struct mfi_vec *mfiv_from( IVector_MenuFlyoutItemBase *i ) { return CONTAINING_RECORD( i, struct mfi_vec, vec_iface ); }
static HRESULT WINAPI mfiv_QI( IVector_MenuFlyoutItemBase *i, REFIID r, void **o )
{
    struct mfi_vec *v = mfiv_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVector_MenuFlyoutItemBase )) { *o = &v->vec_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVectorView_MenuFlyoutItemBase )) { *o = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_MenuFlyoutItemBase )) { *o = &v->iter_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IWeakReferenceSource )) { *o = &v->IWeakReferenceSource_iface; InterlockedIncrement( &v->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mfiv_AddRef( IVector_MenuFlyoutItemBase *i ) { return InterlockedIncrement( &mfiv_from( i )->ref ); }
static ULONG WINAPI mfiv_Release( IVector_MenuFlyoutItemBase *i ) { struct mfi_vec *v = mfiv_from( i ); ULONG ref = InterlockedDecrement( &v->ref ); if (!ref) { UINT32 k; xaml_generic_weak_ref_invalidate( &v->weak_ref ); for (k = 0; k < v->count; k++) if (v->items[k]) IMenuFlyoutItemBase_Release( v->items[k] ); free( v->items ); free( v ); } return ref; }
static HRESULT WINAPI mfiv_GetIids( IVector_MenuFlyoutItemBase *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mfiv_GetRuntimeClassName( IVector_MenuFlyoutItemBase *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI mfiv_GetTrustLevel( IVector_MenuFlyoutItemBase *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mfiv_GetAt( IVector_MenuFlyoutItemBase *i, UINT32 idx, IMenuFlyoutItemBase **val ) { struct mfi_vec *v = mfiv_from( i ); if (idx >= v->count) { *val = NULL; return E_BOUNDS; } return xaml_return_iface( v->items[idx], (void **)val ); }
static HRESULT WINAPI mfiv_get_Size( IVector_MenuFlyoutItemBase *i, UINT32 *val ) { *val = mfiv_from( i )->count; return S_OK; }
static HRESULT WINAPI mfiv_GetView( IVector_MenuFlyoutItemBase *i, IVectorView_MenuFlyoutItemBase **val ) { struct mfi_vec *v = mfiv_from( i ); *val = &v->view_iface; InterlockedIncrement( &v->ref ); return S_OK; }
static HRESULT WINAPI mfiv_IndexOf( IVector_MenuFlyoutItemBase *i, IMenuFlyoutItemBase *el, UINT32 *idx, BOOLEAN *f ) { struct mfi_vec *v = mfiv_from( i ); UINT32 k; *idx = 0; *f = FALSE; for (k = 0; k < v->count; k++) if (v->items[k] == el) { *idx = k; *f = TRUE; return S_OK; } return S_OK; }
static HRESULT WINAPI mfiv_SetAt( IVector_MenuFlyoutItemBase *i, UINT32 idx, IMenuFlyoutItemBase *el ) { struct mfi_vec *v = mfiv_from( i ); if (idx >= v->count) return E_BOUNDS; xaml_replace_iface( (void **)&v->items[idx], el ); return S_OK; }
static HRESULT WINAPI mfiv_InsertAt( IVector_MenuFlyoutItemBase *i, UINT32 idx, IMenuFlyoutItemBase *el )
{ struct mfi_vec *v = mfiv_from( i ); if (idx > v->count) return E_BOUNDS; if (v->count >= v->cap) { UINT32 nc = v->cap ? v->cap * 2 : 4; IMenuFlyoutItemBase **a = realloc( v->items, nc * sizeof(*a) ); if (!a) return E_OUTOFMEMORY; v->items = a; v->cap = nc; } if (idx < v->count) memmove( &v->items[idx + 1], &v->items[idx], (v->count - idx) * sizeof(*v->items) ); v->items[idx] = el; if (el) IMenuFlyoutItemBase_AddRef( el ); v->count++; return S_OK; }
static HRESULT WINAPI mfiv_RemoveAt( IVector_MenuFlyoutItemBase *i, UINT32 idx ) { struct mfi_vec *v = mfiv_from( i ); if (idx >= v->count) return E_BOUNDS; if (v->items[idx]) IMenuFlyoutItemBase_Release( v->items[idx] ); if (idx + 1 < v->count) memmove( &v->items[idx], &v->items[idx + 1], (v->count - idx - 1) * sizeof(*v->items) ); v->count--; return S_OK; }
static HRESULT WINAPI mfiv_Append( IVector_MenuFlyoutItemBase *i, IMenuFlyoutItemBase *el ) { return mfiv_InsertAt( i, mfiv_from( i )->count, el ); }
static HRESULT WINAPI mfiv_RemoveAtEnd( IVector_MenuFlyoutItemBase *i ) { struct mfi_vec *v = mfiv_from( i ); if (!v->count) return E_BOUNDS; return mfiv_RemoveAt( i, v->count - 1 ); }
static HRESULT WINAPI mfiv_Clear( IVector_MenuFlyoutItemBase *i ) { struct mfi_vec *v = mfiv_from( i ); UINT32 k; for (k = 0; k < v->count; k++) if (v->items[k]) IMenuFlyoutItemBase_Release( v->items[k] ); v->count = 0; return S_OK; }
static HRESULT WINAPI mfiv_GetMany( IVector_MenuFlyoutItemBase *i, UINT32 s, UINT32 c, IMenuFlyoutItemBase **items, UINT32 *a ) { struct mfi_vec *v = mfiv_from( i ); UINT32 n = 0; while (n < c && s + n < v->count) { items[n] = v->items[s + n]; if (items[n]) IMenuFlyoutItemBase_AddRef( items[n] ); n++; } *a = n; return S_OK; }
static HRESULT WINAPI mfiv_ReplaceAll( IVector_MenuFlyoutItemBase *i, UINT32 c, IMenuFlyoutItemBase **items ) { UINT32 k; mfiv_Clear( i ); for (k = 0; k < c; k++) mfiv_Append( i, items[k] ); return S_OK; }
static const IVector_MenuFlyoutItemBaseVtbl mfiv_vtbl = { mfiv_QI, mfiv_AddRef, mfiv_Release, mfiv_GetIids, mfiv_GetRuntimeClassName, mfiv_GetTrustLevel, mfiv_GetAt, mfiv_get_Size, mfiv_GetView, mfiv_IndexOf, mfiv_SetAt, mfiv_InsertAt, mfiv_RemoveAt, mfiv_Append, mfiv_RemoveAtEnd, mfiv_Clear, mfiv_GetMany, mfiv_ReplaceAll };
DEFINE_IINSPECTABLE_( mfiv_vv, IVectorView_MenuFlyoutItemBase, struct mfi_vec, mfiv_from_vv, view_iface, &impl->vec_iface )
static HRESULT WINAPI mfiv_vv_GetAt( IVectorView_MenuFlyoutItemBase *i, UINT32 idx, IMenuFlyoutItemBase **v ) { return mfiv_GetAt( &mfiv_from_vv( i )->vec_iface, idx, v ); }
static HRESULT WINAPI mfiv_vv_get_Size( IVectorView_MenuFlyoutItemBase *i, UINT32 *v ) { return mfiv_get_Size( &mfiv_from_vv( i )->vec_iface, v ); }
static HRESULT WINAPI mfiv_vv_IndexOf( IVectorView_MenuFlyoutItemBase *i, IMenuFlyoutItemBase *el, UINT32 *idx, BOOLEAN *f ) { return mfiv_IndexOf( &mfiv_from_vv( i )->vec_iface, el, idx, f ); }
static HRESULT WINAPI mfiv_vv_GetMany( IVectorView_MenuFlyoutItemBase *i, UINT32 s, UINT32 c, IMenuFlyoutItemBase **items, UINT32 *a ) { return mfiv_GetMany( &mfiv_from_vv( i )->vec_iface, s, c, items, a ); }
static const IVectorView_MenuFlyoutItemBaseVtbl mfiv_vv_vtbl = { mfiv_vv_QueryInterface, mfiv_vv_AddRef, mfiv_vv_Release, mfiv_vv_GetIids, mfiv_vv_GetRuntimeClassName, mfiv_vv_GetTrustLevel, mfiv_vv_GetAt, mfiv_vv_get_Size, mfiv_vv_IndexOf, mfiv_vv_GetMany };
DEFINE_IINSPECTABLE_( mfiv_ib, IIterable_MenuFlyoutItemBase, struct mfi_vec, mfiv_from_ib, iter_iface, &impl->vec_iface )
static HRESULT WINAPI mfiv_ib_First( IIterable_MenuFlyoutItemBase *i, IIterator_MenuFlyoutItemBase **v )
{ struct mfi_vec *vec = mfiv_from_ib( i ); struct mfi_iter *it = calloc( 1, sizeof(*it) ); UINT32 k; if (!it) return E_OUTOFMEMORY; it->iter_iface.lpVtbl = &mfii_vtbl; it->ref = 1; it->count = vec->count; if (vec->count) { it->items = calloc( vec->count, sizeof(*it->items) ); for (k = 0; k < vec->count; k++) { it->items[k] = vec->items[k]; if (it->items[k]) IMenuFlyoutItemBase_AddRef( it->items[k] ); } } *v = &it->iter_iface; return S_OK; }
static const IIterable_MenuFlyoutItemBaseVtbl mfiv_ib_vtbl = { mfiv_ib_QueryInterface, mfiv_ib_AddRef, mfiv_ib_Release, mfiv_ib_GetIids, mfiv_ib_GetRuntimeClassName, mfiv_ib_GetTrustLevel, mfiv_ib_First };
static HRESULT WINAPI mfiv_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )
{ return mfiv_QI( &CONTAINING_RECORD( i, struct mfi_vec, IWeakReferenceSource_iface )->vec_iface, r, o ); }
static ULONG WINAPI mfiv_wrs_AddRef( IWeakReferenceSource *i )
{ return mfiv_AddRef( &CONTAINING_RECORD( i, struct mfi_vec, IWeakReferenceSource_iface )->vec_iface ); }
static ULONG WINAPI mfiv_wrs_Release( IWeakReferenceSource *i )
{ return mfiv_Release( &CONTAINING_RECORD( i, struct mfi_vec, IWeakReferenceSource_iface )->vec_iface ); }
static HRESULT WINAPI mfiv_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )
{
    struct mfi_vec *v = CONTAINING_RECORD( i, struct mfi_vec, IWeakReferenceSource_iface );
    return xaml_generic_weak_ref_get( &v->weak_ref, (IUnknown *)&v->vec_iface, wr );
}
static const IWeakReferenceSourceVtbl mfiv_wrs_vtbl =
{ mfiv_wrs_QI, mfiv_wrs_AddRef, mfiv_wrs_Release, mfiv_wrs_GetWeakReference };
static IVector_MenuFlyoutItemBase *mfi_vec_create( void )
{ struct mfi_vec *v = calloc( 1, sizeof(*v) ); if (!v) return NULL; v->vec_iface.lpVtbl = &mfiv_vtbl; v->view_iface.lpVtbl = &mfiv_vv_vtbl; v->iter_iface.lpVtbl = &mfiv_ib_vtbl; v->IWeakReferenceSource_iface.lpVtbl = &mfiv_wrs_vtbl; v->ref = 1; return &v->vec_iface; }

struct xaml_menu_flyout { struct xaml_flyout_base base; IMenuFlyout IMenuFlyout_iface; IMenuFlyout2 IMenuFlyout2_iface; IVector_MenuFlyoutItemBase *items; };
DEFINE_XAML_IINSPECTABLE( mfly, IMenuFlyout, struct xaml_menu_flyout, &impl->base.obj )
static HRESULT WINAPI mfly_get_Items( IMenuFlyout *i, IVector_MenuFlyoutItemBase **v )
{ struct xaml_menu_flyout *m = impl_from_IMenuFlyout( i ); if (!m->items) m->items = mfi_vec_create(); return xaml_return_iface( m->items, (void **)v ); }
XAML_DEFINE_IFACE_PROP( mfly, IMenuFlyout, struct xaml_menu_flyout, MenuFlyoutPresenterStyle, base.flyout_presenter_style, IStyle )
static const IMenuFlyoutVtbl mfly_vtbl = { mfly_QueryInterface, mfly_AddRef, mfly_Release, mfly_GetIids, mfly_GetRuntimeClassName, mfly_GetTrustLevel, mfly_get_Items, mfly_get_MenuFlyoutPresenterStyle, mfly_put_MenuFlyoutPresenterStyle };
DEFINE_XAML_IINSPECTABLE( mfly2, IMenuFlyout2, struct xaml_menu_flyout, &impl->base.obj )
static HRESULT WINAPI mfly2_ShowAt( IMenuFlyout2 *i, IUIElement *target, Point pt )
{ IFrameworkElement *fe = NULL; if (target) IUIElement_QueryInterface( target, &IID_IFrameworkElement, (void **)&fe ); fb_do_show( &impl_from_IMenuFlyout2( i )->base, fe ); if (fe) IFrameworkElement_Release( fe ); return S_OK; }
static const IMenuFlyout2Vtbl mfly2_vtbl = { mfly2_QueryInterface, mfly2_AddRef, mfly2_Release, mfly2_GetIids, mfly2_GetRuntimeClassName, mfly2_GetTrustLevel, mfly2_ShowAt };
static HRESULT mfly_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_menu_flyout *m = CONTAINING_RECORD( o, struct xaml_menu_flyout, base.obj ); if (IsEqualGUID( r, &IID_IMenuFlyout )) { *out = &m->IMenuFlyout_iface; return S_OK; } if (IsEqualGUID( r, &IID_IMenuFlyout2 )) { *out = &m->IMenuFlyout2_iface; return S_OK; } return E_NOINTERFACE; }
static void mfly_destroy( struct xaml_object *o ) { struct xaml_menu_flyout *m = CONTAINING_RECORD( o, struct xaml_menu_flyout, base.obj ); if (m->items) IVector_MenuFlyoutItemBase_Release( m->items ); }
static HRESULT mfly_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_menu_flyout *m = CONTAINING_RECORD( o, struct xaml_menu_flyout, base.obj );
    if (!wcscmp( name, L"Placement" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { m->base.placement = (FlyoutPlacementMode)i32; return S_OK; }
    }
    else if (!wcscmp( name, L"MenuFlyoutPresenterStyle" ))
    {
        IStyle *st = NULL;
        if (!val) { xaml_replace_iface( (void **)&m->base.flyout_presenter_style, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&st )))
        {
            xaml_replace_iface( (void **)&m->base.flyout_presenter_style, st );
            IStyle_Release( st );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT mfly_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_menu_flyout *m = CONTAINING_RECORD( o, struct xaml_menu_flyout, base.obj );
    if (!wcscmp( name, L"Items" ))
    {
        IVector_MenuFlyoutItemBase *items = NULL;
        mfly_get_Items( &m->IMenuFlyout_iface, &items );
        *val = (IInspectable *)items;
        return S_OK;
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks mfly_hooks = { &xaml_flyout_base_hooks, mfly_qi, mfly_destroy, NULL, NULL, NULL, NULL, NULL, NULL, mfly_set_prop, mfly_get_prop };
struct mfly_factory { IActivationFactory IActivationFactory_iface; IMenuFlyoutFactory IMenuFlyoutFactory_iface; IMenuFlyoutStatics IMenuFlyoutStatics_iface; };
static inline struct mfly_factory *mflyf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mfly_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mflyf_QI( IActivationFactory *i, REFIID r, void **o ) { struct mfly_factory *f = mflyf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IMenuFlyoutFactory )) { *o = &f->IMenuFlyoutFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IMenuFlyoutStatics )) { *o = &f->IMenuFlyoutStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT mfly_create( IInspectable *outer, IInspectable **inner, IMenuFlyout **out )
{ struct xaml_menu_flyout *m = calloc( 1, sizeof(*m) ); if (!m) return E_OUTOFMEMORY; xaml_flyout_base_init( &m->base, XAML_CLASS_MENU_FLYOUT, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyout, &mfly_hooks, outer ); m->IMenuFlyout_iface.lpVtbl = &mfly_vtbl; m->IMenuFlyout2_iface.lpVtbl = &mfly2_vtbl; if (inner) { *inner = &m->base.obj.inner_inspectable; *out = &m->IMenuFlyout_iface; IInspectable_AddRef( m->base.obj.outer ); } else *out = &m->IMenuFlyout_iface; return S_OK; }
static HRESULT WINAPI mflyf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return mfly_create( NULL, NULL, (IMenuFlyout **)o ); }
static const IActivationFactoryVtbl mflyf_vtbl = { mflyf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, mflyf_ActivateInstance };
DEFINE_IINSPECTABLE( mflyf_cf, IMenuFlyoutFactory, struct mfly_factory, IActivationFactory_iface )
static HRESULT WINAPI mflyf_CreateInstance( IMenuFlyoutFactory *i, IInspectable *outer, IInspectable **inner, IMenuFlyout **out ) { return mfly_create( outer, inner, out ); }
static const IMenuFlyoutFactoryVtbl mflyf_cf_vtbl = { mflyf_cf_QueryInterface, mflyf_cf_AddRef, mflyf_cf_Release, mflyf_cf_GetIids, mflyf_cf_GetRuntimeClassName, mflyf_cf_GetTrustLevel, mflyf_CreateInstance };
DEFINE_IINSPECTABLE( mflyf_st, IMenuFlyoutStatics, struct mfly_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( mflyf_st, IMenuFlyoutStatics, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyout, MenuFlyoutPresenterStyle, FALSE )
static const IMenuFlyoutStaticsVtbl mflyf_st_vtbl = { mflyf_st_QueryInterface, mflyf_st_AddRef, mflyf_st_Release, mflyf_st_GetIids, mflyf_st_GetRuntimeClassName, mflyf_st_GetTrustLevel, mflyf_st_get_MenuFlyoutPresenterStyleProperty };
static struct mfly_factory mflyf_inst = { { &mflyf_vtbl }, { &mflyf_cf_vtbl }, { &mflyf_st_vtbl } };

/* MenuFlyoutItemBase, MenuFlyoutItem, MenuFlyoutSubItem, MenuFlyoutSeparator, ToggleMenuFlyoutItem */
DEFINE_XAML_IINSPECTABLE( mfib, IMenuFlyoutItemBase, struct xaml_menu_flyout_item_base, &impl->ctrl.fe.ui.obj )
static const IMenuFlyoutItemBaseVtbl mfib_vtbl = { mfib_QueryInterface, mfib_AddRef, mfib_Release, mfib_GetIids, mfib_GetRuntimeClassName, mfib_GetTrustLevel };
static HRESULT mfib_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_menu_flyout_item_base *m = CONTAINING_RECORD( o, struct xaml_menu_flyout_item_base, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IMenuFlyoutItemBase )) { *out = &m->IMenuFlyoutItemBase_iface; return S_OK; } return E_NOINTERFACE; }
const struct xaml_vtable_hooks xaml_menu_flyout_item_base_hooks = { &xaml_control_hooks, mfib_qi, NULL };
void xaml_menu_flyout_item_base_init( struct xaml_menu_flyout_item_base *m, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{ xaml_control_init( &m->ctrl, cid, cls, h ? h : &xaml_menu_flyout_item_base_hooks, outer ); m->IMenuFlyoutItemBase_iface.lpVtbl = &mfib_vtbl; }
struct mfib_factory { IActivationFactory IActivationFactory_iface; IMenuFlyoutItemBaseFactory IMenuFlyoutItemBaseFactory_iface; };
static inline struct mfib_factory *mfibf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mfib_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mfibf_QI( IActivationFactory *i, REFIID r, void **o ) { struct mfib_factory *f = mfibf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IMenuFlyoutItemBaseFactory )) { *o = &f->IMenuFlyoutItemBaseFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl mfibf_vtbl = { mfibf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( mfibf_cf, IMenuFlyoutItemBaseFactory, struct mfib_factory, IActivationFactory_iface )
static const IMenuFlyoutItemBaseFactoryVtbl mfibf_cf_vtbl = { mfibf_cf_QueryInterface, mfibf_cf_AddRef, mfibf_cf_Release, mfibf_cf_GetIids, mfibf_cf_GetRuntimeClassName, mfibf_cf_GetTrustLevel };
static struct mfib_factory mfibf_inst = { { &mfibf_vtbl }, { &mfibf_cf_vtbl } };

DEFINE_XAML_IINSPECTABLE( mfi, IMenuFlyoutItem, struct xaml_menu_flyout_item, &impl->base.ctrl.fe.ui.obj )
static HRESULT WINAPI mfi_get_Text( IMenuFlyoutItem *i, HSTRING *v )
{
    struct xaml_menu_flyout_item *m = impl_from_IMenuFlyoutItem( i );
    *v = NULL;
    return m->text ? WindowsDuplicateString( m->text, v ) : S_OK;
}
static void mfi_sync_template_parts( struct xaml_menu_flyout_item *m );

static HRESULT WINAPI mfi_put_Text( IMenuFlyoutItem *i, HSTRING v )
{
    struct xaml_menu_flyout_item *m = impl_from_IMenuFlyoutItem( i );
    xaml_replace_hstring( &m->text, v );
    mfi_sync_template_parts( m );
    xaml_object_notify_property_changed( &m->base.ctrl.fe.ui.obj, L"Text" );
    xaml_uielement_invalidate_measure( &m->base.ctrl.fe.ui );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( mfi, IMenuFlyoutItem, struct xaml_menu_flyout_item, Command, command, ICommand )
XAML_DEFINE_IFACE_PROP( mfi, IMenuFlyoutItem, struct xaml_menu_flyout_item, CommandParameter, command_parameter, IInspectable )
XAML_DEFINE_EVENT_PROP( mfi, IMenuFlyoutItem, struct xaml_menu_flyout_item, Click, ev_click, IRoutedEventHandler )
static const IMenuFlyoutItemVtbl mfi_vtbl = { mfi_QueryInterface, mfi_AddRef, mfi_Release, mfi_GetIids, mfi_GetRuntimeClassName, mfi_GetTrustLevel, mfi_get_Text, mfi_put_Text, mfi_get_Command, mfi_put_Command, mfi_get_CommandParameter, mfi_put_CommandParameter, mfi_add_Click, mfi_remove_Click };

DEFINE_XAML_IINSPECTABLE( mfi2, IMenuFlyoutItem2, struct xaml_menu_flyout_item, &impl->base.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( mfi2, IMenuFlyoutItem2, struct xaml_menu_flyout_item, Icon, icon, IIconElement )
static const IMenuFlyoutItem2Vtbl mfi2_vtbl = { mfi2_QueryInterface, mfi2_AddRef, mfi2_Release, mfi2_GetIids, mfi2_GetRuntimeClassName, mfi2_GetTrustLevel, mfi2_get_Icon, mfi2_put_Icon };

DEFINE_XAML_IINSPECTABLE( mfi3, IMenuFlyoutItem3, struct xaml_menu_flyout_item, &impl->base.ctrl.fe.ui.obj )
XAML_DEFINE_HSTR_PROP( mfi3, IMenuFlyoutItem3, struct xaml_menu_flyout_item, KeyboardAcceleratorTextOverride, kb_accel_text )
static HRESULT WINAPI mfi3_get_TemplateSettings( IMenuFlyoutItem3 *i, IInspectable **v ) { if (v) *v = NULL; return S_OK; }
static const IMenuFlyoutItem3Vtbl mfi3_vtbl = { mfi3_QueryInterface, mfi3_AddRef, mfi3_Release, mfi3_GetIids, mfi3_GetRuntimeClassName, mfi3_GetTrustLevel, mfi3_get_KeyboardAcceleratorTextOverride, mfi3_put_KeyboardAcceleratorTextOverride, mfi3_get_TemplateSettings };

static HRESULT mfi_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_menu_flyout_item *m = CONTAINING_RECORD( o, struct xaml_menu_flyout_item, base.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IMenuFlyoutItem ))  { *out = &m->IMenuFlyoutItem_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItem2 )) { *out = &m->IMenuFlyoutItem2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItem3 )) { *out = &m->IMenuFlyoutItem3_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void mfi_destroy( struct xaml_object *o )
{
    struct xaml_menu_flyout_item *m = CONTAINING_RECORD( o, struct xaml_menu_flyout_item, base.ctrl.fe.ui.obj );
    if (m->text) WindowsDeleteString( m->text );
    if (m->kb_accel_text) WindowsDeleteString( m->kb_accel_text );
    if (m->icon) IIconElement_Release( m->icon );
    if (m->command) ICommand_Release( m->command );
    if (m->command_parameter) IInspectable_Release( m->command_parameter );
    xaml_event_list_destroy( &m->ev_click );
}
static HRESULT mfi_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_menu_flyout_item *m = CONTAINING_RECORD( elem, struct xaml_menu_flyout_item, base.ctrl.fe.ui );
    if (m->base.ctrl.template_root)
    {
        IUIElement_Measure( &m->base.ctrl.template_root->IUIElement_iface, avail );
        *desired = m->base.ctrl.template_root->desired_size;
        if (desired->Height < 32.0f) desired->Height = 32.0f;
        if (desired->Width < 160.0f) desired->Width = 160.0f;
        return S_OK;
    }
    desired->Width = isfinite( avail.Width ) && avail.Width < 200.0f ? avail.Width : 200.0f;
    desired->Height = 32.0f;
    return S_OK;
}
static HRESULT mfi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_menu_flyout_item *m = CONTAINING_RECORD( o, struct xaml_menu_flyout_item, base.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" ))
    { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &m->text, s ); WindowsDeleteString( s ); mfi_sync_template_parts( m ); xaml_object_notify_property_changed( o, L"Text" ); return S_OK; } }
    else if (!wcscmp( name, L"Icon" ) && val)
    { IIconElement *ic = NULL; if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IIconElement, (void **)&ic ))) { xaml_replace_iface( (void **)&m->icon, ic ); IIconElement_Release( ic ); xaml_object_notify_property_changed( o, L"Icon" ); return S_OK; } return S_OK; }
    else if (!wcscmp( name, L"Command" ) && val)
    { ICommand *cmd = NULL; if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_ICommand, (void **)&cmd ))) { xaml_replace_iface( (void **)&m->command, cmd ); ICommand_Release( cmd ); return S_OK; } }
    else if (!wcscmp( name, L"CommandParameter" ))
    { xaml_replace_iface( (void **)&m->command_parameter, val ); return S_OK; }
    else if (!wcscmp( name, L"KeyboardAcceleratorTextOverride" ))
    { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &m->kb_accel_text, s ); WindowsDeleteString( s ); xaml_object_notify_property_changed( o, L"KeyboardAcceleratorTextOverride" ); return S_OK; } }
    return E_NOTIMPL;
}
static HRESULT mfi_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_menu_flyout_item *m = CONTAINING_RECORD( o, struct xaml_menu_flyout_item, base.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" )) return xaml_box_hstring( m->text, val );
    if (!wcscmp( name, L"Icon" )) return xaml_return_iface( m->icon, (void **)val );
    if (!wcscmp( name, L"Command" )) return xaml_return_iface( m->command, (void **)val );
    if (!wcscmp( name, L"CommandParameter" )) return xaml_return_iface( m->command_parameter, (void **)val );
    if (!wcscmp( name, L"KeyboardAcceleratorTextOverride" )) return xaml_box_hstring( m->kb_accel_text, val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_menu_flyout_item_hooks = { &xaml_menu_flyout_item_base_hooks, mfi_qi, mfi_destroy, mfi_measure, NULL, NULL, NULL, NULL, NULL, mfi_set_prop, mfi_get_prop };
void xaml_menu_flyout_item_init( struct xaml_menu_flyout_item *m, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_menu_flyout_item_base_init( &m->base, cid, cls, h ? h : &xaml_menu_flyout_item_hooks, outer );
    m->IMenuFlyoutItem_iface.lpVtbl = &mfi_vtbl;
    m->IMenuFlyoutItem2_iface.lpVtbl = &mfi2_vtbl;
    m->IMenuFlyoutItem3_iface.lpVtbl = &mfi3_vtbl;
    xaml_event_list_init( &m->ev_click );
}
struct mfi_factory
{
    IActivationFactory IActivationFactory_iface;
    IMenuFlyoutItemFactory IMenuFlyoutItemFactory_iface;
    IMenuFlyoutItemStatics IMenuFlyoutItemStatics_iface;
    IMenuFlyoutItemStatics2 IMenuFlyoutItemStatics2_iface;
    IMenuFlyoutItemStatics3 IMenuFlyoutItemStatics3_iface;
};
static inline struct mfi_factory *mfif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mfi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mfif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct mfi_factory *f = mfif_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItemFactory )) { *o = &f->IMenuFlyoutItemFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItemStatics )) { *o = &f->IMenuFlyoutItemStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItemStatics2 )) { *o = &f->IMenuFlyoutItemStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMenuFlyoutItemStatics3 )) { *o = &f->IMenuFlyoutItemStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT mfi_create( IInspectable *outer, IInspectable **inner, IMenuFlyoutItem **out )
{ struct xaml_menu_flyout_item *m = calloc( 1, sizeof(*m) ); if (!m) return E_OUTOFMEMORY; xaml_menu_flyout_item_init( m, XAML_CLASS_MENU_FLYOUT_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, &xaml_menu_flyout_item_hooks, outer ); if (inner) { *inner = &m->base.ctrl.fe.ui.obj.inner_inspectable; *out = &m->IMenuFlyoutItem_iface; IInspectable_AddRef( m->base.ctrl.fe.ui.obj.outer ); } else *out = &m->IMenuFlyoutItem_iface; return S_OK; }
static HRESULT WINAPI mfif_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return mfi_create( NULL, NULL, (IMenuFlyoutItem **)o ); }
static const IActivationFactoryVtbl mfif_vtbl = { mfif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, mfif_ActivateInstance };
DEFINE_IINSPECTABLE( mfif_cf, IMenuFlyoutItemFactory, struct mfi_factory, IActivationFactory_iface )
static HRESULT WINAPI mfif_CreateInstance( IMenuFlyoutItemFactory *i, IInspectable *outer, IInspectable **inner, IMenuFlyoutItem **out ) { return mfi_create( outer, inner, out ); }
static const IMenuFlyoutItemFactoryVtbl mfif_cf_vtbl = { mfif_cf_QueryInterface, mfif_cf_AddRef, mfif_cf_Release, mfif_cf_GetIids, mfif_cf_GetRuntimeClassName, mfif_cf_GetTrustLevel, mfif_CreateInstance };
DEFINE_IINSPECTABLE( mfif_st, IMenuFlyoutItemStatics, struct mfi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( mfif_st, IMenuFlyoutItemStatics, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, Text, FALSE )
XAML_DEFINE_DP_GETTER( mfif_st, IMenuFlyoutItemStatics, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, Command, FALSE )
XAML_DEFINE_DP_GETTER( mfif_st, IMenuFlyoutItemStatics, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, CommandParameter, FALSE )
static const IMenuFlyoutItemStaticsVtbl mfif_st_vtbl = { mfif_st_QueryInterface, mfif_st_AddRef, mfif_st_Release, mfif_st_GetIids, mfif_st_GetRuntimeClassName, mfif_st_GetTrustLevel, mfif_st_get_TextProperty, mfif_st_get_CommandProperty, mfif_st_get_CommandParameterProperty };
DEFINE_IINSPECTABLE( mfif_st2, IMenuFlyoutItemStatics2, struct mfi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( mfif_st2, IMenuFlyoutItemStatics2, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, Icon, FALSE )
static const IMenuFlyoutItemStatics2Vtbl mfif_st2_vtbl = { mfif_st2_QueryInterface, mfif_st2_AddRef, mfif_st2_Release, mfif_st2_GetIids, mfif_st2_GetRuntimeClassName, mfif_st2_GetTrustLevel, mfif_st2_get_IconProperty };
DEFINE_IINSPECTABLE( mfif_st3, IMenuFlyoutItemStatics3, struct mfi_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( mfif_st3, IMenuFlyoutItemStatics3, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem, KeyboardAcceleratorTextOverride, FALSE )
static const IMenuFlyoutItemStatics3Vtbl mfif_st3_vtbl = { mfif_st3_QueryInterface, mfif_st3_AddRef, mfif_st3_Release, mfif_st3_GetIids, mfif_st3_GetRuntimeClassName, mfif_st3_GetTrustLevel, mfif_st3_get_KeyboardAcceleratorTextOverrideProperty };
static struct mfi_factory mfif_inst = { { &mfif_vtbl }, { &mfif_cf_vtbl }, { &mfif_st_vtbl }, { &mfif_st2_vtbl }, { &mfif_st3_vtbl } };

/* MenuFlyoutSubItem */
struct xaml_mfsi { struct xaml_menu_flyout_item_base base; IMenuFlyoutSubItem IMenuFlyoutSubItem_iface; IVector_MenuFlyoutItemBase *items; HSTRING text; IIconElement *icon; };
DEFINE_XAML_IINSPECTABLE( mfsi, IMenuFlyoutSubItem, struct xaml_mfsi, &impl->base.ctrl.fe.ui.obj )
static HRESULT WINAPI mfsi_get_Items( IMenuFlyoutSubItem *i, IVector_MenuFlyoutItemBase **v )
{ struct xaml_mfsi *m = impl_from_IMenuFlyoutSubItem( i ); if (!m->items) m->items = mfi_vec_create(); return xaml_return_iface( m->items, (void **)v ); }
XAML_DEFINE_HSTR_PROP( mfsi, IMenuFlyoutSubItem, struct xaml_mfsi, Text, text )
static const IMenuFlyoutSubItemVtbl mfsi_vtbl = { mfsi_QueryInterface, mfsi_AddRef, mfsi_Release, mfsi_GetIids, mfsi_GetRuntimeClassName, mfsi_GetTrustLevel, mfsi_get_Items, mfsi_get_Text, mfsi_put_Text };
static HRESULT mfsi_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_mfsi *m = CONTAINING_RECORD( o, struct xaml_mfsi, base.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IMenuFlyoutSubItem )) { *out = &m->IMenuFlyoutSubItem_iface; return S_OK; } return E_NOINTERFACE; }
static void mfsi_destroy( struct xaml_object *o ) { struct xaml_mfsi *m = CONTAINING_RECORD( o, struct xaml_mfsi, base.ctrl.fe.ui.obj ); if (m->items) IVector_MenuFlyoutItemBase_Release( m->items ); if (m->text) WindowsDeleteString( m->text ); if (m->icon) IIconElement_Release( m->icon ); }
static HRESULT mfsi_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_mfsi *m = CONTAINING_RECORD( o, struct xaml_mfsi, base.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" ))
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            xaml_replace_hstring( &m->text, s );
            WindowsDeleteString( s );
            xaml_object_notify_property_changed( o, L"Text" );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"Icon" ))
    {
        IIconElement *ic = NULL;
        if (!val) { xaml_replace_iface( (void **)&m->icon, NULL ); xaml_object_notify_property_changed( o, L"Icon" ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IIconElement, (void **)&ic )))
        {
            xaml_replace_iface( (void **)&m->icon, ic );
            IIconElement_Release( ic );
            xaml_object_notify_property_changed( o, L"Icon" );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT mfsi_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_mfsi *m = CONTAINING_RECORD( o, struct xaml_mfsi, base.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Items" ))
    {
        IVector_MenuFlyoutItemBase *items = NULL;
        mfsi_get_Items( &m->IMenuFlyoutSubItem_iface, &items );
        *val = (IInspectable *)items;
        return S_OK;
    }
    if (!wcscmp( name, L"Text" )) return xaml_box_hstring( m->text, val );
    if (!wcscmp( name, L"Icon" )) return xaml_return_iface( m->icon, (void **)val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks mfsi_hooks = { &xaml_menu_flyout_item_base_hooks, mfsi_qi, mfsi_destroy, NULL, NULL, NULL, NULL, NULL, NULL, mfsi_set_prop, mfsi_get_prop };
static HRESULT WINAPI fly_simple_QI( IActivationFactory *i, REFIID r, void **o ) { if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI mfsif_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_mfsi *m = calloc( 1, sizeof(*m) ); if (!m) return E_OUTOFMEMORY; xaml_menu_flyout_item_base_init( &m->base, XAML_CLASS_MENU_FLYOUT_SUB_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutSubItem, &mfsi_hooks, NULL ); m->IMenuFlyoutSubItem_iface.lpVtbl = &mfsi_vtbl; *o = (IInspectable *)&m->IMenuFlyoutSubItem_iface; return S_OK; }
static const IActivationFactoryVtbl mfsif_vtbl = { fly_simple_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, mfsif_ActivateInstance };
static IActivationFactory mfsif_inst = { &mfsif_vtbl };

/* MenuFlyoutSeparator */
struct xaml_mfsep { struct xaml_menu_flyout_item_base base; IMenuFlyoutSeparator IMenuFlyoutSeparator_iface; };
DEFINE_XAML_IINSPECTABLE( mfsep, IMenuFlyoutSeparator, struct xaml_mfsep, &impl->base.ctrl.fe.ui.obj )
static const IMenuFlyoutSeparatorVtbl mfsep_vtbl = { mfsep_QueryInterface, mfsep_AddRef, mfsep_Release, mfsep_GetIids, mfsep_GetRuntimeClassName, mfsep_GetTrustLevel };
static HRESULT mfsep_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_mfsep *m = CONTAINING_RECORD( o, struct xaml_mfsep, base.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IMenuFlyoutSeparator )) { *out = &m->IMenuFlyoutSeparator_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks mfsep_hooks = { &xaml_menu_flyout_item_base_hooks, mfsep_qi, NULL };
struct mfsep_factory { IActivationFactory IActivationFactory_iface; IMenuFlyoutSeparatorFactory IMenuFlyoutSeparatorFactory_iface; };
static inline struct mfsep_factory *mfsepf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mfsep_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mfsepf_QI( IActivationFactory *i, REFIID r, void **o ) { struct mfsep_factory *f = mfsepf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IMenuFlyoutSeparatorFactory )) { *o = &f->IMenuFlyoutSeparatorFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT mfsep_create( IInspectable *outer, IInspectable **inner, IMenuFlyoutSeparator **out )
{ struct xaml_mfsep *m = calloc( 1, sizeof(*m) ); if (!m) return E_OUTOFMEMORY; xaml_menu_flyout_item_base_init( &m->base, XAML_CLASS_MENU_FLYOUT_SEPARATOR, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutSeparator, &mfsep_hooks, outer ); m->IMenuFlyoutSeparator_iface.lpVtbl = &mfsep_vtbl; if (inner) { *inner = &m->base.ctrl.fe.ui.obj.inner_inspectable; *out = &m->IMenuFlyoutSeparator_iface; IInspectable_AddRef( m->base.ctrl.fe.ui.obj.outer ); } else *out = &m->IMenuFlyoutSeparator_iface; return S_OK; }
static HRESULT WINAPI mfsepf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return mfsep_create( NULL, NULL, (IMenuFlyoutSeparator **)o ); }
static const IActivationFactoryVtbl mfsepf_vtbl = { mfsepf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, mfsepf_ActivateInstance };
DEFINE_IINSPECTABLE( mfsepf_cf, IMenuFlyoutSeparatorFactory, struct mfsep_factory, IActivationFactory_iface )
static HRESULT WINAPI mfsepf_CreateInstance( IMenuFlyoutSeparatorFactory *i, IInspectable *outer, IInspectable **inner, IMenuFlyoutSeparator **out ) { return mfsep_create( outer, inner, out ); }
static const IMenuFlyoutSeparatorFactoryVtbl mfsepf_cf_vtbl = { mfsepf_cf_QueryInterface, mfsepf_cf_AddRef, mfsepf_cf_Release, mfsepf_cf_GetIids, mfsepf_cf_GetRuntimeClassName, mfsepf_cf_GetTrustLevel, mfsepf_CreateInstance };
static struct mfsep_factory mfsepf_inst = { { &mfsepf_vtbl }, { &mfsepf_cf_vtbl } };

/* ToggleMenuFlyoutItem */
struct xaml_tmfi { struct xaml_menu_flyout_item item; IToggleMenuFlyoutItem IToggleMenuFlyoutItem_iface; boolean is_checked; };
DEFINE_XAML_IINSPECTABLE( tmfi, IToggleMenuFlyoutItem, struct xaml_tmfi, &impl->item.base.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( tmfi, IToggleMenuFlyoutItem, struct xaml_tmfi, IsChecked, is_checked, boolean )
static const IToggleMenuFlyoutItemVtbl tmfi_vtbl = { tmfi_QueryInterface, tmfi_AddRef, tmfi_Release, tmfi_GetIids, tmfi_GetRuntimeClassName, tmfi_GetTrustLevel, tmfi_get_IsChecked, tmfi_put_IsChecked };
static HRESULT tmfi_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_tmfi *m = CONTAINING_RECORD( o, struct xaml_tmfi, item.base.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IToggleMenuFlyoutItem )) { *out = &m->IToggleMenuFlyoutItem_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks tmfi_hooks = { &xaml_menu_flyout_item_hooks, tmfi_qi, NULL };
struct tmfi_factory { IActivationFactory IActivationFactory_iface; IToggleMenuFlyoutItemFactory IToggleMenuFlyoutItemFactory_iface; };
static inline struct tmfi_factory *tmfif_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tmfi_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tmfif_QI( IActivationFactory *i, REFIID r, void **o ) { struct tmfi_factory *f = tmfif_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToggleMenuFlyoutItemFactory )) { *o = &f->IToggleMenuFlyoutItemFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT tmfi_create( IInspectable *outer, IInspectable **inner, IToggleMenuFlyoutItem **out )
{ struct xaml_tmfi *m = calloc( 1, sizeof(*m) ); if (!m) return E_OUTOFMEMORY; xaml_menu_flyout_item_init( &m->item, XAML_CLASS_TOGGLE_MENU_FLYOUT_ITEM, RuntimeClass_Windows_UI_Xaml_Controls_ToggleMenuFlyoutItem, &tmfi_hooks, outer ); m->IToggleMenuFlyoutItem_iface.lpVtbl = &tmfi_vtbl; if (inner) { *inner = &m->item.base.ctrl.fe.ui.obj.inner_inspectable; *out = &m->IToggleMenuFlyoutItem_iface; IInspectable_AddRef( m->item.base.ctrl.fe.ui.obj.outer ); } else *out = &m->IToggleMenuFlyoutItem_iface; return S_OK; }
static HRESULT WINAPI tmfif_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return tmfi_create( NULL, NULL, (IToggleMenuFlyoutItem **)o ); }
static const IActivationFactoryVtbl tmfif_vtbl = { tmfif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tmfif_ActivateInstance };
DEFINE_IINSPECTABLE( tmfif_cf, IToggleMenuFlyoutItemFactory, struct tmfi_factory, IActivationFactory_iface )
static HRESULT WINAPI tmfif_CreateInstance( IToggleMenuFlyoutItemFactory *i, IInspectable *outer, IInspectable **inner, IToggleMenuFlyoutItem **out ) { return tmfi_create( outer, inner, out ); }
static const IToggleMenuFlyoutItemFactoryVtbl tmfif_cf_vtbl = { tmfif_cf_QueryInterface, tmfif_cf_AddRef, tmfif_cf_Release, tmfif_cf_GetIids, tmfif_cf_GetRuntimeClassName, tmfif_cf_GetTrustLevel, tmfif_CreateInstance };
static struct tmfi_factory tmfif_inst = { { &tmfif_vtbl }, { &tmfif_cf_vtbl } };

/* ============================================================================
 * ToolTip, ToolTipService & ToolTipAutomationPeer
 * ============================================================================ */
struct xaml_tooltip
{
    struct xaml_content_control cc;
    IToolTip IToolTip_iface;
    IToolTip2 IToolTip2_iface;
    DOUBLE h_offset;
    DOUBLE v_offset;
    boolean is_open;
    PlacementMode placement;
    IUIElement *placement_target;
    __FIReference_1_Rect *placement_rect;
    struct xaml_event_list ev_closed;
    struct xaml_event_list ev_opened;
};
DEFINE_XAML_IINSPECTABLE( tt, IToolTip, struct xaml_tooltip, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( tt, IToolTip, struct xaml_tooltip, HorizontalOffset, h_offset, DOUBLE )
static HRESULT WINAPI tt_get_IsOpen( IToolTip *i, boolean *v ) { *v = impl_from_IToolTip( i )->is_open; return S_OK; }
static HRESULT WINAPI tt_put_IsOpen( IToolTip *i, boolean v ) { struct xaml_tooltip *t = impl_from_IToolTip( i ); if (t->is_open != v) { t->is_open = v; xaml_ctrl_fire_routed_event( v ? &t->ev_opened : &t->ev_closed, t->cc.ctrl.fe.ui.obj.outer ); } return S_OK; }
XAML_DEFINE_VAL_PROP( tt, IToolTip, struct xaml_tooltip, Placement, placement, PlacementMode )
XAML_DEFINE_IFACE_PROP( tt, IToolTip, struct xaml_tooltip, PlacementTarget, placement_target, IUIElement )
XAML_DEFINE_VAL_PROP( tt, IToolTip, struct xaml_tooltip, VerticalOffset, v_offset, DOUBLE )
static HRESULT WINAPI tt_get_TemplateSettings( IToolTip *i, IToolTipTemplateSettings **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_EVENT_PROP( tt, IToolTip, struct xaml_tooltip, Closed, ev_closed, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( tt, IToolTip, struct xaml_tooltip, Opened, ev_opened, IRoutedEventHandler )
static const IToolTipVtbl tt_vtbl = { tt_QueryInterface, tt_AddRef, tt_Release, tt_GetIids, tt_GetRuntimeClassName, tt_GetTrustLevel, tt_get_HorizontalOffset, tt_put_HorizontalOffset, tt_get_IsOpen, tt_put_IsOpen, tt_get_Placement, tt_put_Placement, tt_get_PlacementTarget, tt_put_PlacementTarget, tt_get_VerticalOffset, tt_put_VerticalOffset, tt_get_TemplateSettings, tt_add_Closed, tt_remove_Closed, tt_add_Opened, tt_remove_Opened };
DEFINE_XAML_IINSPECTABLE( tt2, IToolTip2, struct xaml_tooltip, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tt2, IToolTip2, struct xaml_tooltip, PlacementRect, placement_rect, __FIReference_1_Rect )
static const IToolTip2Vtbl tt2_vtbl = { tt2_QueryInterface, tt2_AddRef, tt2_Release, tt2_GetIids, tt2_GetRuntimeClassName, tt2_GetTrustLevel, tt2_get_PlacementRect, tt2_put_PlacementRect };
static HRESULT tt_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_tooltip *t = CONTAINING_RECORD( o, struct xaml_tooltip, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IToolTip )) { *out = &t->IToolTip_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToolTip2 )) { *out = &t->IToolTip2_iface; return S_OK; } return E_NOINTERFACE; }
static void tt_destroy( struct xaml_object *o ) { struct xaml_tooltip *t = CONTAINING_RECORD( o, struct xaml_tooltip, cc.ctrl.fe.ui.obj ); if (t->placement_target) IUIElement_Release( t->placement_target ); if (t->placement_rect) IUnknown_Release( (IUnknown *)t->placement_rect ); xaml_event_list_destroy( &t->ev_closed ); xaml_event_list_destroy( &t->ev_opened ); }
static const struct xaml_vtable_hooks tt_hooks = { &xaml_content_control_hooks, tt_qi, tt_destroy };
struct tt_factory { IActivationFactory IActivationFactory_iface; IToolTipFactory IToolTipFactory_iface; IToolTipStatics IToolTipStatics_iface; IToolTipStatics2 IToolTipStatics2_iface; };
static inline struct tt_factory *ttf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ttf_QI( IActivationFactory *i, REFIID r, void **o ) { struct tt_factory *f = ttf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToolTipFactory )) { *o = &f->IToolTipFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToolTipStatics )) { *o = &f->IToolTipStatics_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToolTipStatics2 )) { *o = &f->IToolTipStatics2_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT tt_create( IInspectable *outer, IInspectable **inner, IToolTip **out )
{ struct xaml_tooltip *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY; xaml_content_control_init( &t->cc, XAML_CLASS_TOOL_TIP, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, &tt_hooks, outer ); t->IToolTip_iface.lpVtbl = &tt_vtbl; t->IToolTip2_iface.lpVtbl = &tt2_vtbl; t->placement = PlacementMode_Top; xaml_event_list_init( &t->ev_closed ); xaml_event_list_init( &t->ev_opened ); if (inner) { *inner = &t->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &t->IToolTip_iface; IInspectable_AddRef( t->cc.ctrl.fe.ui.obj.outer ); } else *out = &t->IToolTip_iface; return S_OK; }
static HRESULT WINAPI ttf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return tt_create( NULL, NULL, (IToolTip **)o ); }
static const IActivationFactoryVtbl ttf_vtbl = { ttf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ttf_ActivateInstance };
DEFINE_IINSPECTABLE( ttf_cf, IToolTipFactory, struct tt_factory, IActivationFactory_iface )
static HRESULT WINAPI ttf_CreateInstance( IToolTipFactory *i, IInspectable *outer, IInspectable **inner, IToolTip **out ) { return tt_create( outer, inner, out ); }
static const IToolTipFactoryVtbl ttf_cf_vtbl = { ttf_cf_QueryInterface, ttf_cf_AddRef, ttf_cf_Release, ttf_cf_GetIids, ttf_cf_GetRuntimeClassName, ttf_cf_GetTrustLevel, ttf_CreateInstance };
DEFINE_IINSPECTABLE( ttf_st, IToolTipStatics, struct tt_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ttf_st, IToolTipStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, HorizontalOffset, FALSE )
XAML_DEFINE_DP_GETTER( ttf_st, IToolTipStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, IsOpen, FALSE )
XAML_DEFINE_DP_GETTER( ttf_st, IToolTipStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, Placement, FALSE )
XAML_DEFINE_DP_GETTER( ttf_st, IToolTipStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, PlacementTarget, FALSE )
XAML_DEFINE_DP_GETTER( ttf_st, IToolTipStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, VerticalOffset, FALSE )
static const IToolTipStaticsVtbl ttf_st_vtbl = { ttf_st_QueryInterface, ttf_st_AddRef, ttf_st_Release, ttf_st_GetIids, ttf_st_GetRuntimeClassName, ttf_st_GetTrustLevel, ttf_st_get_HorizontalOffsetProperty, ttf_st_get_IsOpenProperty, ttf_st_get_PlacementProperty, ttf_st_get_PlacementTargetProperty, ttf_st_get_VerticalOffsetProperty };
DEFINE_IINSPECTABLE( ttf_st2, IToolTipStatics2, struct tt_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ttf_st2, IToolTipStatics2, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip, PlacementRect, FALSE )
static const IToolTipStatics2Vtbl ttf_st2_vtbl = { ttf_st2_QueryInterface, ttf_st2_AddRef, ttf_st2_Release, ttf_st2_GetIids, ttf_st2_GetRuntimeClassName, ttf_st2_GetTrustLevel, ttf_st2_get_PlacementRectProperty };
static struct tt_factory ttf_inst = { { &ttf_vtbl }, { &ttf_cf_vtbl }, { &ttf_st_vtbl }, { &ttf_st2_vtbl } };

/* ToolTipService */
struct tts_factory { IActivationFactory IActivationFactory_iface; IToolTipServiceStatics IToolTipServiceStatics_iface; };
static inline struct tts_factory *ttsf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tts_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ttsf_QI( IActivationFactory *i, REFIID r, void **o ) { struct tts_factory *f = ttsf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToolTipServiceStatics )) { *o = &f->IToolTipServiceStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl ttsf_vtbl = { ttsf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( ttsf_st, IToolTipServiceStatics, struct tts_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( ttsf_st, IToolTipServiceStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, Placement, TRUE )
static HRESULT WINAPI ttsf_st_GetPlacement( IToolTipServiceStatics *i, IDependencyObject *el, PlacementMode *v )
{ INT32 x = PlacementMode_Top; HRESULT hr = xaml_ctrl_get_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"Placement", PlacementMode_Top, &x ); if (v) *v = (PlacementMode)x; return hr; }
static HRESULT WINAPI ttsf_st_SetPlacement( IToolTipServiceStatics *i, IDependencyObject *el, PlacementMode v )
{ return xaml_ctrl_set_attached_int32( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"Placement", (INT32)v ); }
XAML_DEFINE_DP_GETTER( ttsf_st, IToolTipServiceStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, PlacementTarget, TRUE )
static HRESULT WINAPI ttsf_st_GetPlacementTarget( IToolTipServiceStatics *i, IDependencyObject *el, IUIElement **v )
{ IInspectable *o = NULL; *v = NULL; if (SUCCEEDED(xaml_ctrl_get_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"PlacementTarget", &o )) && o) { IInspectable_QueryInterface( o, &IID_IUIElement, (void **)v ); IInspectable_Release( o ); } return S_OK; }
static HRESULT WINAPI ttsf_st_SetPlacementTarget( IToolTipServiceStatics *i, IDependencyObject *el, IUIElement *v )
{ return xaml_ctrl_set_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"PlacementTarget", (IInspectable *)v ); }
XAML_DEFINE_DP_GETTER( ttsf_st, IToolTipServiceStatics, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, ToolTip, TRUE )
static HRESULT WINAPI ttsf_st_GetToolTip( IToolTipServiceStatics *i, IDependencyObject *el, IInspectable **v )
{ return xaml_ctrl_get_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"ToolTip", v ); }
static HRESULT WINAPI ttsf_st_SetToolTip( IToolTipServiceStatics *i, IDependencyObject *el, IInspectable *v )
{ return xaml_ctrl_set_attached_obj( (IInspectable *)el, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService, L"ToolTip", v ); }
static const IToolTipServiceStaticsVtbl ttsf_st_vtbl = { ttsf_st_QueryInterface, ttsf_st_AddRef, ttsf_st_Release, ttsf_st_GetIids, ttsf_st_GetRuntimeClassName, ttsf_st_GetTrustLevel, ttsf_st_get_PlacementProperty, ttsf_st_GetPlacement, ttsf_st_SetPlacement, ttsf_st_get_PlacementTargetProperty, ttsf_st_GetPlacementTarget, ttsf_st_SetPlacementTarget, ttsf_st_get_ToolTipProperty, ttsf_st_GetToolTip, ttsf_st_SetToolTip };
static struct tts_factory ttsf_inst = { { &ttsf_vtbl }, { &ttsf_st_vtbl } };

/* ToolTipAutomationPeer (lightweight DependencyObject-backed automation peer) */
static HRESULT WINAPI ttapf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_object *obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    xaml_object_init( obj, XAML_CLASS_TOOL_TIP_AUTOMATION_PEER, L"Windows.UI.Xaml.Automation.Peers.ToolTipAutomationPeer", &xaml_dependency_object_hooks, NULL );
    *o = (IInspectable *)&obj->IDependencyObject_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ttapf_vtbl = { fly_simple_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ttapf_ActivateInstance };
static IActivationFactory ttapf_inst = { &ttapf_vtbl };

/* ============================================================================
 * Flyout Host Popup & MenuFlyoutItem Click Handling
 * ============================================================================ */
static void fb_compute_target_pos( IFrameworkElement *target, DOUBLE *out_x, DOUBLE *out_y )
{
    struct xaml_uielement *u = target ? xaml_uielement_from_inspectable( (IInspectable *)target ) : NULL;
    struct xaml_uielement *cur;
    DOUBLE x = 40.0, y = 40.0;
    UINT32 depth = 0;

    if (u)
    {
        FLOAT h = u->final_rect.Height > 0.0f ? u->final_rect.Height : u->render_size.Height;
        x = 0.0;
        y = h;
        for (cur = u; cur && depth < 64; cur = cur->parent, depth++)
        {
            x += cur->final_rect.X;
            y += cur->final_rect.Y;
        }
    }
    if (x < 8.0) x = 8.0;
    if (y < 8.0) y = 8.0;
    *out_x = x;
    *out_y = y;
}

static void fb_close_host_popup( struct xaml_flyout_base *fb )
{
    IPopup *pop;
    if (!fb || !fb->obj.ext_data) return;
    pop = (IPopup *)fb->obj.ext_data;
    fb->obj.ext_data = NULL;
    IPopup_put_IsOpen( pop, FALSE );
    IPopup_put_Child( pop, NULL );
    IPopup_Release( pop );
}

static BOOL flyout_has_hooks( struct xaml_uielement *elem, const struct xaml_vtable_hooks *target );

static void mfi_sync_template_parts( struct xaml_menu_flyout_item *m )
{
    IInspectable *part = NULL;
    if (!m || !m->base.ctrl.template_root) return;
    if (m->text && SUCCEEDED(xaml_frameworkelement_find_name_walk( m->base.ctrl.template_root, L"TextBlock", &part )) && part)
    {
        ITextBlock *tb = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_ITextBlock, (void **)&tb )) && tb)
        {
            ITextBlock_put_Text( tb, m->text );
            ITextBlock_Release( tb );
        }
        IInspectable_Release( part );
    }
    part = NULL;
    if (m->icon && SUCCEEDED(xaml_frameworkelement_find_name_walk( m->base.ctrl.template_root, L"IconContent", &part )) && part)
    {
        IContentPresenter *cp = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IContentPresenter, (void **)&cp )) && cp)
        {
            IContentPresenter_put_Content( cp, (IInspectable *)m->icon );
            IContentPresenter_Release( cp );
        }
        IInspectable_Release( part );
    }
}

static void mfi_ensure_fallback_visual( struct xaml_uielement *item_u )
{
    struct xaml_menu_flyout_item *m;
    IInspectable *tb_insp = NULL;
    ITextBlock *tb = NULL;
    struct xaml_uielement *tb_u;

    if (!item_u) return;
    if (!flyout_has_hooks( item_u, &xaml_menu_flyout_item_hooks )) return;
    m = (struct xaml_menu_flyout_item *)item_u;
    if (m->base.ctrl.template_root)
    {
        mfi_sync_template_parts( m );
        return;
    }
    if (!m->text) return;

    if (SUCCEEDED(xaml_activate_type_by_name( RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, &tb_insp )) && tb_insp)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( tb_insp, &IID_ITextBlock, (void **)&tb )) && tb)
        {
            ISolidColorBrush *fg = NULL;
            Color fg_col = { 255, 26, 26, 26 };
            IFrameworkElement *tb_fe = NULL;
            Thickness margin = { 12, 6, 12, 6 };

            ITextBlock_put_Text( tb, m->text );
            ITextBlock_put_FontSize( tb, 14.0 );
            if (SUCCEEDED(xaml_media_create_solid_color_brush( fg_col, &fg )) && fg)
            {
                IBrush *br = NULL;
                if (SUCCEEDED(ISolidColorBrush_QueryInterface( fg, &IID_IBrush, (void **)&br )) && br)
                {
                    ITextBlock_put_Foreground( tb, br );
                    IBrush_Release( br );
                }
                ISolidColorBrush_Release( fg );
            }
            if (SUCCEEDED(IInspectable_QueryInterface( tb_insp, &IID_IFrameworkElement, (void **)&tb_fe )) && tb_fe)
            {
                IFrameworkElement_put_Margin( tb_fe, margin );
                IFrameworkElement_put_VerticalAlignment( tb_fe, VerticalAlignment_Center );
                IFrameworkElement_Release( tb_fe );
            }
            tb_u = xaml_uielement_from_inspectable( tb_insp );
            if (tb_u)
            {
                m->base.ctrl.template_root = tb_u;
                xaml_uielement_add_child( item_u, tb_u );
            }
            ITextBlock_Release( tb );
        }
        IInspectable_Release( tb_insp );
    }
}

static void fb_open_host_popup( struct xaml_flyout_base *fb, IFrameworkElement *target )
{
    IUIElement *popup_child = NULL;
    IPopup *pop = NULL;
    DOUBLE px = 40.0, py = 40.0;
    struct xaml_window *win = xaml_get_current_window();

    if (!fb) return;
    fb_close_host_popup( fb );

    if (fb->obj.class_id == XAML_CLASS_FLYOUT)
    {
        struct xaml_flyout *f = (struct xaml_flyout *)fb;
        if (f->content)
        {
            popup_child = f->content;
            IUIElement_AddRef( popup_child );
        }
    }
    else if (fb->obj.class_id == XAML_CLASS_MENU_FLYOUT)
    {
        struct xaml_menu_flyout *m = (struct xaml_menu_flyout *)fb;
        if (m->items)
        {
            IInspectable *b_insp = NULL, *sp_insp = NULL;
            if (SUCCEEDED(xaml_activate_type_by_name( RuntimeClass_Windows_UI_Xaml_Controls_Border, &b_insp )) && b_insp &&
                SUCCEEDED(xaml_activate_type_by_name( RuntimeClass_Windows_UI_Xaml_Controls_StackPanel, &sp_insp )) && sp_insp)
            {
                IBorder *border = NULL;
                IPanel *panel = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( b_insp, &IID_IBorder, (void **)&border )) && border &&
                    SUCCEEDED(IInspectable_QueryInterface( sp_insp, &IID_IPanel, (void **)&panel )) && panel)
                {
                    ISolidColorBrush *bg_brush = NULL;
                    Color bg_col = { 255, 249, 249, 249 };
                    Color bd_col = { 255, 200, 200, 200 };
                    Thickness bd_t = { 1, 1, 1, 1 };
                    Thickness pad = { 4, 4, 4, 4 };
                    CornerRadius cr = { 6, 6, 6, 6 };
                    IVector_UIElement *children = NULL;
                    UINT32 sz = 0, k;

                    if (SUCCEEDED(xaml_media_create_solid_color_brush( bg_col, &bg_brush )) && bg_brush)
                    {
                        IBrush *br = NULL;
                        if (SUCCEEDED(ISolidColorBrush_QueryInterface( bg_brush, &IID_IBrush, (void **)&br )) && br)
                        {
                            IBorder_put_Background( border, br );
                            IBrush_Release( br );
                        }
                        ISolidColorBrush_Release( bg_brush );
                    }
                    bg_brush = NULL;
                    if (SUCCEEDED(xaml_media_create_solid_color_brush( bd_col, &bg_brush )) && bg_brush)
                    {
                        IBrush *br = NULL;
                        if (SUCCEEDED(ISolidColorBrush_QueryInterface( bg_brush, &IID_IBrush, (void **)&br )) && br)
                        {
                            IBorder_put_BorderBrush( border, br );
                            IBrush_Release( br );
                        }
                        ISolidColorBrush_Release( bg_brush );
                    }
                    IBorder_put_BorderThickness( border, bd_t );
                    IBorder_put_Padding( border, pad );
                    IBorder_put_CornerRadius( border, cr );
                    {
                        IFrameworkElement *bfe = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( b_insp, &IID_IFrameworkElement, (void **)&bfe )) && bfe)
                        {
                            IFrameworkElement_put_MinWidth( bfe, 200.0 );
                            IFrameworkElement_Release( bfe );
                        }
                    }

                    if (SUCCEEDED(IPanel_get_Children( panel, &children )) && children)
                    {
                        IVector_MenuFlyoutItemBase_get_Size( m->items, &sz );
                        for (k = 0; k < sz; k++)
                        {
                            IMenuFlyoutItemBase *item = NULL;
                            if (SUCCEEDED(IVector_MenuFlyoutItemBase_GetAt( m->items, k, &item )) && item)
                            {
                                IUIElement *item_u = NULL;
                                if (SUCCEEDED(IMenuFlyoutItemBase_QueryInterface( item, &IID_IUIElement, (void **)&item_u )) && item_u)
                                {
                                    struct xaml_uielement *iu = xaml_uielement_from_inspectable( (IInspectable *)item_u );
                                    if (iu)
                                    {
                                        IControl *ic = NULL;
                                        if (SUCCEEDED(IMenuFlyoutItemBase_QueryInterface( item, &IID_IControl, (void **)&ic )) && ic)
                                        {
                                            boolean applied = FALSE;
                                            IControl_ApplyTemplate( ic, &applied );
                                            IControl_Release( ic );
                                        }
                                        mfi_ensure_fallback_visual( iu );
                                    }
                                    IVector_UIElement_Append( children, item_u );
                                    IUIElement_Release( item_u );
                                }
                                IMenuFlyoutItemBase_Release( item );
                            }
                        }
                        IVector_UIElement_Release( children );
                    }

                    {
                        IUIElement *sp_u = NULL;
                        if (SUCCEEDED(IInspectable_QueryInterface( sp_insp, &IID_IUIElement, (void **)&sp_u )) && sp_u)
                        {
                            IBorder_put_Child( border, sp_u );
                            IUIElement_Release( sp_u );
                        }
                    }
                    IInspectable_QueryInterface( b_insp, &IID_IUIElement, (void **)&popup_child );
                }
                if (border) IBorder_Release( border );
                if (panel) IPanel_Release( panel );
            }
            if (b_insp) IInspectable_Release( b_insp );
            if (sp_insp) IInspectable_Release( sp_insp );
        }
    }

    if (!popup_child) return;

    {
        IInspectable *pop_insp = NULL;
        if (SUCCEEDED(popf_ActivateInstance( &popf_inst.IActivationFactory_iface, &pop_insp )) && pop_insp)
        {
            IInspectable_QueryInterface( pop_insp, &IID_IPopup, (void **)&pop );
            IInspectable_Release( pop_insp );
        }
    }
    if (!pop)
    {
        IUIElement_Release( popup_child );
        return;
    }

    fb_compute_target_pos( target, &px, &py );
    if (win)
    {
        if (px + 220.0 > win->bounds.Width) px = fmax( 8.0, win->bounds.Width - 228.0 );
        if (py + 200.0 > win->bounds.Height) py = fmax( 8.0, win->bounds.Height - 208.0 );
    }
    IPopup_put_HorizontalOffset( pop, px );
    IPopup_put_VerticalOffset( pop, py );
    IPopup_put_IsLightDismissEnabled( pop, TRUE );
    IPopup_put_Child( pop, popup_child );
    IUIElement_Release( popup_child );

    fb->obj.ext_data = pop;
    IPopup_put_IsOpen( pop, TRUE );
}

static BOOL flyout_has_hooks( struct xaml_uielement *elem, const struct xaml_vtable_hooks *target )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return FALSE;
    for (h = elem->obj.hooks; h; h = h->base)
        if (h == target) return TRUE;
    return FALSE;
}

BOOL xaml_flyout_handle_menu_item_click( struct xaml_uielement *hit )
{
    struct xaml_uielement *cur = hit;
    UINT32 depth = 0;

    while (cur && depth < 64)
    {
        if (flyout_has_hooks( cur, &xaml_menu_flyout_item_hooks ))
        {
            struct xaml_menu_flyout_item *m = (struct xaml_menu_flyout_item *)cur;
            IInspectable *outer = cur->obj.outer;
            if (!m->base.ctrl.is_enabled || !outer) return TRUE;
            IInspectable_AddRef( outer );

            if (cur->obj.class_id == XAML_CLASS_TOGGLE_MENU_FLYOUT_ITEM)
            {
                struct xaml_tmfi *tm = (struct xaml_tmfi *)cur;
                tm->is_checked = !tm->is_checked;
            }

            xaml_ctrl_fire_routed_event( &m->ev_click, outer );

            if (m->command)
            {
                ICommand *cmd = m->command;
                IInspectable *param = m->command_parameter;
                boolean can_exec = TRUE;
                HRESULT hr;
                ICommand_AddRef( cmd );
                if (param) IInspectable_AddRef( param );
                hr = ICommand_CanExecute( cmd, param, &can_exec );
                if ((SUCCEEDED(hr) && can_exec) || hr == E_NOTIMPL)
                    ICommand_Execute( cmd, param );
                if (param) IInspectable_Release( param );
                ICommand_Release( cmd );
            }

            xaml_popup_dismiss_light_dismiss( NULL );
            IInspectable_Release( outer );
            return TRUE;
        }
        cur = cur->parent;
        depth++;
    }
    return FALSE;
}

/* ============================================================================
 * Flyout & ToolTip Activation Factory Dispatcher
 * ============================================================================ */
HRESULT xaml_flyout_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    TRACE( "class %s\n", debugstr_w( class_name ) );

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup ))              af = &popf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutBase ))    af = &fbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_FlyoutShowOptions )) af = &fsof_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Flyout ))                   af = &flyf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_FlyoutPresenter ))          af = &fpresf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyout ))               af = &mflyf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItemBase ))       af = &mfibf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutItem ))           af = &mfif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutSubItem ))        af = &mfsif_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_MenuFlyoutSeparator ))      af = &mfsepf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ToggleMenuFlyoutItem ))     af = &tmfif_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ToolTip ))                  af = &ttf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService ))           af = &ttsf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Automation.Peers.ToolTipAutomationPeer" ))      af = &ttapf_inst;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}
