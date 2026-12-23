/* WinRT Windows.UI.Xaml Button, Toggle, RangeBase, Slider, Progress & ToggleSwitch Controls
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
 * ButtonBase (Composable, Click Routed Event + ICommand)
 * ============================================================================ */
static BOOL object_has_hooks( struct xaml_uielement *elem, const struct xaml_vtable_hooks *target )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return FALSE;
    for (h = elem->obj.hooks; h; h = h->base)
        if (h == target) return TRUE;
    return FALSE;
}

static void radio_button_uncheck_siblings( struct xaml_toggle_button *tb );

void xaml_button_base_raise_click( struct xaml_button_base *bb )
{
    IInspectable *outer;
    ICommand *cmd = NULL;
    IInspectable *param = NULL;
    IToggleButtonOverrides *tb_ov = NULL;

    if (!bb || !bb->cc.ctrl.is_enabled) return;
    outer = bb->cc.ctrl.fe.ui.obj.outer;
    if (!outer) return;
    IInspectable_AddRef( outer );

    /* 1. ToggleButton / CheckBox / RadioButton: call OnToggle before Click */
    if (object_has_hooks( &bb->cc.ctrl.fe.ui, &xaml_toggle_button_hooks ))
    {
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IToggleButtonOverrides, (void **)&tb_ov )) && tb_ov)
        {
            IToggleButtonOverrides_OnToggle( tb_ov );
            IToggleButtonOverrides_Release( tb_ov );
        }
        if (bb->cc.ctrl.fe.ui.obj.class_id == XAML_CLASS_RADIO_BUTTON)
            radio_button_uncheck_siblings( (struct xaml_toggle_button *)bb );
    }

    /* 2. Raise ButtonBase::Click routed event */
    xaml_ctrl_fire_routed_event( &bb->ev_click, outer );

    /* 3. Execute ICommand if bound */
    if (bb->command)
    {
        cmd = bb->command;
        ICommand_AddRef( cmd );
        param = bb->command_parameter;
        if (param) IInspectable_AddRef( param );
    }
    else
    {
        IButtonBase *bb_iface = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IButtonBase, (void **)&bb_iface )) && bb_iface)
        {
            IButtonBase_get_Command( bb_iface, &cmd );
            if (cmd) IButtonBase_get_CommandParameter( bb_iface, &param );
            IButtonBase_Release( bb_iface );
        }
    }
    if (cmd)
    {
        boolean can_exec = TRUE;
        HRESULT hr = ICommand_CanExecute( cmd, param, &can_exec );
        if ((SUCCEEDED(hr) && can_exec) || hr == E_NOTIMPL)
            ICommand_Execute( cmd, param );
        if (param) IInspectable_Release( param );
        ICommand_Release( cmd );
    }

    /* 4. ButtonWithFlyout: show attached Flyout if present */
    if (object_has_hooks( &bb->cc.ctrl.fe.ui, &xaml_button_hooks ))
    {
        struct xaml_button *btn = (struct xaml_button *)bb;
        if (btn->flyout)
        {
            IFlyoutBase *fly = btn->flyout;
            IFlyoutBase_AddRef( fly );
            IFlyoutBase_ShowAt( fly, &bb->cc.ctrl.fe.IFrameworkElement_iface );
            IFlyoutBase_Release( fly );
        }
    }

    IInspectable_Release( outer );
}

BOOL xaml_buttons_is_button_base( struct xaml_uielement *elem )
{
    return object_has_hooks( elem, &xaml_button_base_hooks );
}

ClickMode xaml_buttons_get_click_mode( struct xaml_uielement *elem )
{
    if (!object_has_hooks( elem, &xaml_button_base_hooks )) return ClickMode_Release;
    return ((struct xaml_button_base *)elem)->click_mode;
}

void xaml_buttons_set_pointer_over( struct xaml_uielement *elem, BOOL over )
{
    struct xaml_button_base *bb;
    boolean b = over ? TRUE : FALSE;
    if (!object_has_hooks( elem, &xaml_button_base_hooks )) return;
    bb = (struct xaml_button_base *)elem;
    if (bb->is_pointer_over != b)
    {
        bb->is_pointer_over = b;
        xaml_object_notify_property_changed( &elem->obj, L"IsPointerOver" );
        xaml_uielement_invalidate_visual( elem );
    }
}

void xaml_buttons_set_pressed( struct xaml_uielement *elem, BOOL pressed )
{
    struct xaml_button_base *bb;
    boolean b = pressed ? TRUE : FALSE;
    if (!object_has_hooks( elem, &xaml_button_base_hooks )) return;
    bb = (struct xaml_button_base *)elem;
    if (bb->is_pressed != b)
    {
        bb->is_pressed = b;
        xaml_object_notify_property_changed( &elem->obj, L"IsPressed" );
        xaml_uielement_invalidate_visual( elem );
    }
}

void xaml_buttons_invoke_click( struct xaml_uielement *elem )
{
    if (!object_has_hooks( elem, &xaml_button_base_hooks )) return;
    xaml_button_base_raise_click( (struct xaml_button_base *)elem );
}

BOOL xaml_buttons_handle_toggle_switch_click( struct xaml_uielement *elem )
{
    struct xaml_uielement *cur = elem;
    UINT32 depth = 0;
    while (cur && depth < 64)
    {
        if (cur->obj.class_id == XAML_CLASS_TOGGLE_SWITCH && cur->obj.outer)
        {
            IToggleSwitch *ts = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IToggleSwitch, (void **)&ts )) && ts)
            {
                boolean is_on = FALSE;
                IToggleSwitch_get_IsOn( ts, &is_on );
                IToggleSwitch_put_IsOn( ts, !is_on );
                IToggleSwitch_Release( ts );
                xaml_uielement_invalidate_visual( cur );
                return TRUE;
            }
        }
        cur = cur->parent;
        depth++;
    }
    return FALSE;
}

BOOL xaml_buttons_handle_slider_pointer( struct xaml_uielement *elem, Point local_pt )
{
    struct xaml_uielement *cur = elem;
    UINT32 depth = 0;
    while (cur && depth < 64)
    {
        if (cur->obj.class_id == XAML_CLASS_SLIDER && cur->obj.outer)
        {
            ISlider *sld = NULL;
            IRangeBase *rb = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_ISlider, (void **)&sld )) && sld)
            {
                Orientation orient = Orientation_Horizontal;
                ISlider_get_Orientation( sld, &orient );
                ISlider_Release( sld );
                if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IRangeBase, (void **)&rb )) && rb)
                {
                    DOUBLE mn = 0.0, mx = 100.0, frac = 0.0;
                    FLOAT w = cur->final_rect.Width > 0.0f ? cur->final_rect.Width : cur->render_size.Width;
                    FLOAT h = cur->final_rect.Height > 0.0f ? cur->final_rect.Height : cur->render_size.Height;
                    IRangeBase_get_Minimum( rb, &mn );
                    IRangeBase_get_Maximum( rb, &mx );
                    if (orient == Orientation_Vertical && h > 0.0f)
                        frac = 1.0 - (DOUBLE)local_pt.Y / (DOUBLE)h;
                    else if (w > 0.0f)
                        frac = (DOUBLE)local_pt.X / (DOUBLE)w;
                    if (frac < 0.0) frac = 0.0;
                    if (frac > 1.0) frac = 1.0;
                    IRangeBase_put_Value( rb, mn + frac * (mx - mn) );
                    IRangeBase_Release( rb );
                    xaml_uielement_invalidate_visual( cur );
                    return TRUE;
                }
            }
        }
        cur = cur->parent;
        depth++;
    }
    return FALSE;
}

DEFINE_XAML_IINSPECTABLE( bb, IButtonBase, struct xaml_button_base, &impl->cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( bb, IButtonBase, struct xaml_button_base, ClickMode, click_mode, ClickMode )
static HRESULT WINAPI bb_get_IsPointerOver( IButtonBase *i, boolean *v ) { *v = impl_from_IButtonBase( i )->is_pointer_over; return S_OK; }
static HRESULT WINAPI bb_get_IsPressed( IButtonBase *i, boolean *v ) { *v = impl_from_IButtonBase( i )->is_pressed; return S_OK; }
XAML_DEFINE_IFACE_PROP( bb, IButtonBase, struct xaml_button_base, Command, command, ICommand )
XAML_DEFINE_IFACE_PROP( bb, IButtonBase, struct xaml_button_base, CommandParameter, command_parameter, IInspectable )
XAML_DEFINE_EVENT_PROP( bb, IButtonBase, struct xaml_button_base, Click, ev_click, IRoutedEventHandler )
static const IButtonBaseVtbl bb_vtbl =
{
    bb_QueryInterface, bb_AddRef, bb_Release, bb_GetIids, bb_GetRuntimeClassName, bb_GetTrustLevel,
    bb_get_ClickMode, bb_put_ClickMode, bb_get_IsPointerOver, bb_get_IsPressed,
    bb_get_Command, bb_put_Command, bb_get_CommandParameter, bb_put_CommandParameter,
    bb_add_Click, bb_remove_Click,
};
static HRESULT bb_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_button_base *b = CONTAINING_RECORD( o, struct xaml_button_base, cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IButtonBase )) { *out = &b->IButtonBase_iface; return S_OK; } return E_NOINTERFACE; }
static void bb_destroy( struct xaml_object *o )
{
    struct xaml_button_base *b = CONTAINING_RECORD( o, struct xaml_button_base, cc.ctrl.fe.ui.obj );
    if (b->command) ICommand_Release( b->command );
    if (b->command_parameter) IInspectable_Release( b->command_parameter );
    xaml_event_list_destroy( &b->ev_click );
}
static HRESULT bb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_button_base *b = CONTAINING_RECORD( o, struct xaml_button_base, cc.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"CommandParameter" ))
    {
        xaml_replace_iface( (void **)&b->command_parameter, val );
        return S_OK;
    }
    if (!wcscmp( name, L"Command" ))
    {
        ICommand *cmd = NULL;
        if (!val) { xaml_replace_iface( (void **)&b->command, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_ICommand, (void **)&cmd )) && cmd)
        {
            xaml_replace_iface( (void **)&b->command, cmd );
            ICommand_Release( cmd );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"ClickMode" ))
    {
        INT32 i32;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { b->click_mode = (ClickMode)i32; return S_OK; }
    }
    return E_NOTIMPL;
}
static HRESULT bb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_button_base *b = CONTAINING_RECORD( o, struct xaml_button_base, cc.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"CommandParameter" )) return xaml_return_iface( b->command_parameter, (void **)val );
    if (!wcscmp( name, L"Command" )) return xaml_return_iface( b->command, (void **)val );
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_button_base_hooks = { &xaml_content_control_hooks, bb_qi, bb_destroy, NULL, NULL, NULL, NULL, NULL, NULL, bb_set_prop, bb_get_prop };
void xaml_button_base_init( struct xaml_button_base *b, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_content_control_init( &b->cc, cid, cls, h ? h : &xaml_button_base_hooks, outer );
    b->IButtonBase_iface.lpVtbl = &bb_vtbl;
    xaml_event_list_init( &b->ev_click );
}

struct bb_factory { IActivationFactory IActivationFactory_iface; IButtonBaseFactory IButtonBaseFactory_iface; IButtonBaseStatics IButtonBaseStatics_iface; };
static inline struct bb_factory *bbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct bb_factory *f = bbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IButtonBaseFactory )) { *o = &f->IButtonBaseFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IButtonBaseStatics )) { *o = &f->IButtonBaseStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl bbf_vtbl = { bbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( bbf_cf, IButtonBaseFactory, struct bb_factory, IActivationFactory_iface )
static HRESULT WINAPI bbf_CreateInstance( IButtonBaseFactory *i, IInspectable *outer, IInspectable **inner, IButtonBase **out )
{
    struct xaml_button_base *b; if (!out) return E_POINTER; if (inner) *inner = NULL; *out = NULL; if (outer && !inner) return E_INVALIDARG;
    b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY;
    xaml_button_base_init( b, XAML_CLASS_BUTTON_BASE, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, &xaml_button_base_hooks, outer );
    if (inner) { *inner = &b->cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IButtonBase_iface; IInspectable_AddRef( b->cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IButtonBase_iface;
    return S_OK;
}
static const IButtonBaseFactoryVtbl bbf_cf_vtbl = { bbf_cf_QueryInterface, bbf_cf_AddRef, bbf_cf_Release, bbf_cf_GetIids, bbf_cf_GetRuntimeClassName, bbf_cf_GetTrustLevel, bbf_CreateInstance };
DEFINE_IINSPECTABLE( bbf_st, IButtonBaseStatics, struct bb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( bbf_st, IButtonBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, ClickMode, FALSE )
XAML_DEFINE_DP_GETTER( bbf_st, IButtonBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, IsPointerOver, FALSE )
XAML_DEFINE_DP_GETTER( bbf_st, IButtonBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, IsPressed, FALSE )
XAML_DEFINE_DP_GETTER( bbf_st, IButtonBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, Command, FALSE )
XAML_DEFINE_DP_GETTER( bbf_st, IButtonBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase, CommandParameter, FALSE )
static const IButtonBaseStaticsVtbl bbf_st_vtbl =
{ bbf_st_QueryInterface, bbf_st_AddRef, bbf_st_Release, bbf_st_GetIids, bbf_st_GetRuntimeClassName, bbf_st_GetTrustLevel, bbf_st_get_ClickModeProperty, bbf_st_get_IsPointerOverProperty, bbf_st_get_IsPressedProperty, bbf_st_get_CommandProperty, bbf_st_get_CommandParameterProperty };
static struct bb_factory bbf_inst = { { &bbf_vtbl }, { &bbf_cf_vtbl }, { &bbf_st_vtbl } };

/* ============================================================================
 * Button (Composable)
 * ============================================================================ */
DEFINE_XAML_IINSPECTABLE( btn, IButton, struct xaml_button, &impl->bb.cc.ctrl.fe.ui.obj )
static const IButtonVtbl btn_vtbl = { btn_QueryInterface, btn_AddRef, btn_Release, btn_GetIids, btn_GetRuntimeClassName, btn_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( btn_f, IButtonWithFlyout, struct xaml_button, &impl->bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( btn_f, IButtonWithFlyout, struct xaml_button, Flyout, flyout, IFlyoutBase )
static const IButtonWithFlyoutVtbl btn_f_vtbl = { btn_f_QueryInterface, btn_f_AddRef, btn_f_Release, btn_f_GetIids, btn_f_GetRuntimeClassName, btn_f_GetTrustLevel, btn_f_get_Flyout, btn_f_put_Flyout };
static HRESULT btn_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_button *b = CONTAINING_RECORD( o, struct xaml_button, bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IButton )) { *out = &b->IButton_iface; return S_OK; } if (IsEqualGUID( r, &IID_IButtonWithFlyout )) { *out = &b->IButtonWithFlyout_iface; return S_OK; } return E_NOINTERFACE; }
static void btn_destroy( struct xaml_object *o ) { struct xaml_button *b = CONTAINING_RECORD( o, struct xaml_button, bb.cc.ctrl.fe.ui.obj ); if (b->flyout) IFlyoutBase_Release( b->flyout ); }
static HRESULT btn_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_button *b = CONTAINING_RECORD( o, struct xaml_button, bb.cc.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Flyout" ))
    {
        IFlyoutBase *fb = NULL;
        if (!val) { xaml_replace_iface( (void **)&b->flyout, NULL ); return S_OK; }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IFlyoutBase, (void **)&fb )))
        {
            xaml_replace_iface( (void **)&b->flyout, fb );
            IFlyoutBase_Release( fb );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
const struct xaml_vtable_hooks xaml_button_hooks = { &xaml_button_base_hooks, btn_qi, btn_destroy, NULL, NULL, NULL, NULL, NULL, NULL, btn_set_prop };
void xaml_button_init( struct xaml_button *b, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{ xaml_button_base_init( &b->bb, cid, cls, h ? h : &xaml_button_hooks, outer ); b->IButton_iface.lpVtbl = &btn_vtbl; b->IButtonWithFlyout_iface.lpVtbl = &btn_f_vtbl; }

struct btn_factory { IActivationFactory IActivationFactory_iface; IButtonFactory IButtonFactory_iface; IButtonStaticsWithFlyout IButtonStaticsWithFlyout_iface; };
static inline struct btn_factory *btnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct btn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI btnf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct btn_factory *f = btnf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IButtonFactory )) { *o = &f->IButtonFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IButtonStaticsWithFlyout )) { *o = &f->IButtonStaticsWithFlyout_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT btn_create( IInspectable *outer, IInspectable **inner, IButton **out )
{ struct xaml_button *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_button_init( b, XAML_CLASS_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_Button, &xaml_button_hooks, outer ); if (inner) { *inner = &b->bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IButton_iface; IInspectable_AddRef( b->bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IButton_iface; return S_OK; }
static HRESULT WINAPI btnf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return btn_create( NULL, NULL, (IButton **)o ); }
static const IActivationFactoryVtbl btnf_vtbl = { btnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, btnf_ActivateInstance };
DEFINE_IINSPECTABLE( btnf_cf, IButtonFactory, struct btn_factory, IActivationFactory_iface )
static HRESULT WINAPI btnf_CreateInstance( IButtonFactory *i, IInspectable *outer, IInspectable **inner, IButton **out ) { return btn_create( outer, inner, out ); }
static const IButtonFactoryVtbl btnf_cf_vtbl = { btnf_cf_QueryInterface, btnf_cf_AddRef, btnf_cf_Release, btnf_cf_GetIids, btnf_cf_GetRuntimeClassName, btnf_cf_GetTrustLevel, btnf_CreateInstance };
DEFINE_IINSPECTABLE( btnf_st, IButtonStaticsWithFlyout, struct btn_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( btnf_st, IButtonStaticsWithFlyout, RuntimeClass_Windows_UI_Xaml_Controls_Button, Flyout, FALSE )
static const IButtonStaticsWithFlyoutVtbl btnf_st_vtbl = { btnf_st_QueryInterface, btnf_st_AddRef, btnf_st_Release, btnf_st_GetIids, btnf_st_GetRuntimeClassName, btnf_st_GetTrustLevel, btnf_st_get_FlyoutProperty };
static struct btn_factory btnf_inst = { { &btnf_vtbl }, { &btnf_cf_vtbl }, { &btnf_st_vtbl } };

/* ============================================================================
 * ToggleButton, CheckBox, RadioButton, HyperlinkButton, RepeatButton
 * ============================================================================ */
static void toggle_set_checked( struct xaml_toggle_button *tb, IReference_boolean *val )
{
    xaml_replace_iface( (void **)&tb->is_checked, val );
    if (!val)
        xaml_ctrl_fire_routed_event( &tb->ev_indeterminate, tb->bb.cc.ctrl.fe.ui.obj.outer );
    else
    {
        boolean b = FALSE;
        IReference_boolean_get_Value( val, &b );
        xaml_ctrl_fire_routed_event( b ? &tb->ev_checked : &tb->ev_unchecked, tb->bb.cc.ctrl.fe.ui.obj.outer );
    }
}

DEFINE_XAML_IINSPECTABLE( tbtn, IToggleButton, struct xaml_toggle_button, &impl->bb.cc.ctrl.fe.ui.obj )
static HRESULT WINAPI tbtn_get_IsChecked( IToggleButton *i, IReference_boolean **v ) { return xaml_return_iface( impl_from_IToggleButton( i )->is_checked, (void **)v ); }
static HRESULT WINAPI tbtn_put_IsChecked( IToggleButton *i, IReference_boolean *v ) { toggle_set_checked( impl_from_IToggleButton( i ), v ); return S_OK; }
XAML_DEFINE_VAL_PROP( tbtn, IToggleButton, struct xaml_toggle_button, IsThreeState, is_three_state, boolean )
XAML_DEFINE_EVENT_PROP( tbtn, IToggleButton, struct xaml_toggle_button, Checked, ev_checked, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( tbtn, IToggleButton, struct xaml_toggle_button, Unchecked, ev_unchecked, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( tbtn, IToggleButton, struct xaml_toggle_button, Indeterminate, ev_indeterminate, IRoutedEventHandler )
static const IToggleButtonVtbl tbtn_vtbl =
{ tbtn_QueryInterface, tbtn_AddRef, tbtn_Release, tbtn_GetIids, tbtn_GetRuntimeClassName, tbtn_GetTrustLevel, tbtn_get_IsChecked, tbtn_put_IsChecked, tbtn_get_IsThreeState, tbtn_put_IsThreeState, tbtn_add_Checked, tbtn_remove_Checked, tbtn_add_Unchecked, tbtn_remove_Unchecked, tbtn_add_Indeterminate, tbtn_remove_Indeterminate };

DEFINE_XAML_IINSPECTABLE( tbtn_ov, IToggleButtonOverrides, struct xaml_toggle_button, &impl->bb.cc.ctrl.fe.ui.obj )
static HRESULT WINAPI tbtn_ov_OnToggle( IToggleButtonOverrides *i )
{
    struct xaml_toggle_button *t = impl_from_IToggleButtonOverrides( i );
    IReference_boolean *next = NULL;
    if (!t->is_checked) xaml_ctrl_create_ref_boolean( FALSE, &next );
    else
    {
        boolean cur = FALSE;
        IReference_boolean_get_Value( t->is_checked, &cur );
        if (!cur) xaml_ctrl_create_ref_boolean( TRUE, &next );
        else if (t->is_three_state) next = NULL;
        else xaml_ctrl_create_ref_boolean( FALSE, &next );
    }
    toggle_set_checked( t, next );
    if (next) IReference_boolean_Release( next );
    return S_OK;
}
static const IToggleButtonOverridesVtbl tbtn_ov_vtbl = { tbtn_ov_QueryInterface, tbtn_ov_AddRef, tbtn_ov_Release, tbtn_ov_GetIids, tbtn_ov_GetRuntimeClassName, tbtn_ov_GetTrustLevel, tbtn_ov_OnToggle };

static HRESULT tbtn_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_toggle_button *t = CONTAINING_RECORD( o, struct xaml_toggle_button, bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IToggleButton )) { *out = &t->IToggleButton_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToggleButtonOverrides )) { *out = &t->IToggleButtonOverrides_iface; return S_OK; } return E_NOINTERFACE; }
static void tbtn_destroy( struct xaml_object *o )
{ struct xaml_toggle_button *t = CONTAINING_RECORD( o, struct xaml_toggle_button, bb.cc.ctrl.fe.ui.obj ); if (t->is_checked) IReference_boolean_Release( t->is_checked ); xaml_event_list_destroy( &t->ev_checked ); xaml_event_list_destroy( &t->ev_unchecked ); xaml_event_list_destroy( &t->ev_indeterminate ); }
const struct xaml_vtable_hooks xaml_toggle_button_hooks = { &xaml_button_base_hooks, tbtn_qi, tbtn_destroy };
void xaml_toggle_button_init( struct xaml_toggle_button *t, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_button_base_init( &t->bb, cid, cls, h ? h : &xaml_toggle_button_hooks, outer );
    t->IToggleButton_iface.lpVtbl = &tbtn_vtbl;
    t->IToggleButtonOverrides_iface.lpVtbl = &tbtn_ov_vtbl;
    xaml_ctrl_create_ref_boolean( FALSE, &t->is_checked );
    xaml_event_list_init( &t->ev_checked ); xaml_event_list_init( &t->ev_unchecked ); xaml_event_list_init( &t->ev_indeterminate );
}

struct tbtn_factory { IActivationFactory IActivationFactory_iface; IToggleButtonFactory IToggleButtonFactory_iface; IToggleButtonStatics IToggleButtonStatics_iface; };
static inline struct tbtn_factory *tbtnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tbtn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tbtnf_QI( IActivationFactory *i, REFIID r, void **o )
{ struct tbtn_factory *f = tbtnf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToggleButtonFactory )) { *o = &f->IToggleButtonFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IToggleButtonStatics )) { *o = &f->IToggleButtonStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT tbtn_create( IInspectable *outer, IInspectable **inner, IToggleButton **out )
{ struct xaml_toggle_button *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY; xaml_toggle_button_init( t, XAML_CLASS_TOGGLE_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ToggleButton, &xaml_toggle_button_hooks, outer ); if (inner) { *inner = &t->bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &t->IToggleButton_iface; IInspectable_AddRef( t->bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &t->IToggleButton_iface; return S_OK; }
static HRESULT WINAPI tbtnf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return tbtn_create( NULL, NULL, (IToggleButton **)o ); }
static const IActivationFactoryVtbl tbtnf_vtbl = { tbtnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tbtnf_ActivateInstance };
DEFINE_IINSPECTABLE( tbtnf_cf, IToggleButtonFactory, struct tbtn_factory, IActivationFactory_iface )
static HRESULT WINAPI tbtnf_CreateInstance( IToggleButtonFactory *i, IInspectable *outer, IInspectable **inner, IToggleButton **out ) { return tbtn_create( outer, inner, out ); }
static const IToggleButtonFactoryVtbl tbtnf_cf_vtbl = { tbtnf_cf_QueryInterface, tbtnf_cf_AddRef, tbtnf_cf_Release, tbtnf_cf_GetIids, tbtnf_cf_GetRuntimeClassName, tbtnf_cf_GetTrustLevel, tbtnf_CreateInstance };
DEFINE_IINSPECTABLE( tbtnf_st, IToggleButtonStatics, struct tbtn_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbtnf_st, IToggleButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ToggleButton, IsChecked, FALSE )
XAML_DEFINE_DP_GETTER( tbtnf_st, IToggleButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ToggleButton, IsThreeState, FALSE )
static const IToggleButtonStaticsVtbl tbtnf_st_vtbl = { tbtnf_st_QueryInterface, tbtnf_st_AddRef, tbtnf_st_Release, tbtnf_st_GetIids, tbtnf_st_GetRuntimeClassName, tbtnf_st_GetTrustLevel, tbtnf_st_get_IsCheckedProperty, tbtnf_st_get_IsThreeStateProperty };
static struct tbtn_factory tbtnf_inst = { { &tbtnf_vtbl }, { &tbtnf_cf_vtbl }, { &tbtnf_st_vtbl } };

/* CheckBox */
struct xaml_check_box { struct xaml_toggle_button tb; ICheckBox ICheckBox_iface; };
DEFINE_XAML_IINSPECTABLE( chk, ICheckBox, struct xaml_check_box, &impl->tb.bb.cc.ctrl.fe.ui.obj )
static const ICheckBoxVtbl chk_vtbl = { chk_QueryInterface, chk_AddRef, chk_Release, chk_GetIids, chk_GetRuntimeClassName, chk_GetTrustLevel };
static HRESULT chk_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_check_box *c = CONTAINING_RECORD( o, struct xaml_check_box, tb.bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_ICheckBox )) { *out = &c->ICheckBox_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks chk_hooks = { &xaml_toggle_button_hooks, chk_qi, NULL };
struct chk_factory { IActivationFactory IActivationFactory_iface; ICheckBoxFactory ICheckBoxFactory_iface; };
static inline struct chk_factory *chkf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct chk_factory, IActivationFactory_iface ); }
static HRESULT WINAPI chkf_QI( IActivationFactory *i, REFIID r, void **o ) { struct chk_factory *f = chkf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ICheckBoxFactory )) { *o = &f->ICheckBoxFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT chk_create( IInspectable *outer, IInspectable **inner, ICheckBox **out )
{ struct xaml_check_box *c = calloc( 1, sizeof(*c) ); if (!c) return E_OUTOFMEMORY; xaml_toggle_button_init( &c->tb, XAML_CLASS_CHECK_BOX, RuntimeClass_Windows_UI_Xaml_Controls_CheckBox, &chk_hooks, outer ); c->ICheckBox_iface.lpVtbl = &chk_vtbl; if (inner) { *inner = &c->tb.bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &c->ICheckBox_iface; IInspectable_AddRef( c->tb.bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &c->ICheckBox_iface; return S_OK; }
static HRESULT WINAPI chkf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return chk_create( NULL, NULL, (ICheckBox **)o ); }
static const IActivationFactoryVtbl chkf_vtbl = { chkf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, chkf_ActivateInstance };
DEFINE_IINSPECTABLE( chkf_cf, ICheckBoxFactory, struct chk_factory, IActivationFactory_iface )
static HRESULT WINAPI chkf_CreateInstance( ICheckBoxFactory *i, IInspectable *outer, IInspectable **inner, ICheckBox **out ) { return chk_create( outer, inner, out ); }
static const ICheckBoxFactoryVtbl chkf_cf_vtbl = { chkf_cf_QueryInterface, chkf_cf_AddRef, chkf_cf_Release, chkf_cf_GetIids, chkf_cf_GetRuntimeClassName, chkf_cf_GetTrustLevel, chkf_CreateInstance };
static struct chk_factory chkf_inst = { { &chkf_vtbl }, { &chkf_cf_vtbl } };

/* RadioButton */
struct xaml_radio_button { struct xaml_toggle_button tb; IRadioButton IRadioButton_iface; HSTRING group_name; };
static void radio_button_uncheck_siblings( struct xaml_toggle_button *tb )
{
    struct xaml_radio_button *rb = (struct xaml_radio_button *)tb;
    struct xaml_uielement *parent = tb->bb.cc.ctrl.fe.ui.parent;
    const WCHAR *grp = rb->group_name ? WindowsGetStringRawBuffer( rb->group_name, NULL ) : NULL;
    UINT32 i;
    boolean is_chk = FALSE;

    if (!tb->is_checked) return;
    IReference_boolean_get_Value( tb->is_checked, &is_chk );
    if (!is_chk || !parent) return;

    for (i = 0; i < parent->children_count; i++)
    {
        struct xaml_uielement *sib = parent->children[i];
        if (!sib || sib == &tb->bb.cc.ctrl.fe.ui || sib->obj.class_id != XAML_CLASS_RADIO_BUTTON) continue;
        {
            struct xaml_radio_button *srb = (struct xaml_radio_button *)sib;
            const WCHAR *sgrp = srb->group_name ? WindowsGetStringRawBuffer( srb->group_name, NULL ) : NULL;
            BOOL same_group = (!grp && !sgrp) || (grp && sgrp && !wcscmp( grp, sgrp ));
            if (same_group)
            {
                IReference_boolean *fref = NULL;
                if (SUCCEEDED(xaml_ctrl_create_ref_boolean( FALSE, &fref )) && fref)
                {
                    toggle_set_checked( &srb->tb, fref );
                    IReference_boolean_Release( fref );
                }
            }
        }
    }
}
DEFINE_XAML_IINSPECTABLE( rbtn, IRadioButton, struct xaml_radio_button, &impl->tb.bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_HSTR_PROP( rbtn, IRadioButton, struct xaml_radio_button, GroupName, group_name )
static const IRadioButtonVtbl rbtn_vtbl = { rbtn_QueryInterface, rbtn_AddRef, rbtn_Release, rbtn_GetIids, rbtn_GetRuntimeClassName, rbtn_GetTrustLevel, rbtn_get_GroupName, rbtn_put_GroupName };
static HRESULT rbtn_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_radio_button *b = CONTAINING_RECORD( o, struct xaml_radio_button, tb.bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IRadioButton )) { *out = &b->IRadioButton_iface; return S_OK; } return E_NOINTERFACE; }
static void rbtn_destroy( struct xaml_object *o ) { struct xaml_radio_button *b = CONTAINING_RECORD( o, struct xaml_radio_button, tb.bb.cc.ctrl.fe.ui.obj ); if (b->group_name) WindowsDeleteString( b->group_name ); }
static const struct xaml_vtable_hooks rbtn_hooks = { &xaml_toggle_button_hooks, rbtn_qi, rbtn_destroy };
struct rbtn_factory { IActivationFactory IActivationFactory_iface; IRadioButtonFactory IRadioButtonFactory_iface; IRadioButtonStatics IRadioButtonStatics_iface; };
static inline struct rbtn_factory *rbtnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rbtn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rbtnf_QI( IActivationFactory *i, REFIID r, void **o ) { struct rbtn_factory *f = rbtnf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRadioButtonFactory )) { *o = &f->IRadioButtonFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRadioButtonStatics )) { *o = &f->IRadioButtonStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT rbtn_create( IInspectable *outer, IInspectable **inner, IRadioButton **out )
{ struct xaml_radio_button *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_toggle_button_init( &b->tb, XAML_CLASS_RADIO_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_RadioButton, &rbtn_hooks, outer ); b->IRadioButton_iface.lpVtbl = &rbtn_vtbl; if (inner) { *inner = &b->tb.bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IRadioButton_iface; IInspectable_AddRef( b->tb.bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IRadioButton_iface; return S_OK; }
static HRESULT WINAPI rbtnf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return rbtn_create( NULL, NULL, (IRadioButton **)o ); }
static const IActivationFactoryVtbl rbtnf_vtbl = { rbtnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rbtnf_ActivateInstance };
DEFINE_IINSPECTABLE( rbtnf_cf, IRadioButtonFactory, struct rbtn_factory, IActivationFactory_iface )
static HRESULT WINAPI rbtnf_CreateInstance( IRadioButtonFactory *i, IInspectable *outer, IInspectable **inner, IRadioButton **out ) { return rbtn_create( outer, inner, out ); }
static const IRadioButtonFactoryVtbl rbtnf_cf_vtbl = { rbtnf_cf_QueryInterface, rbtnf_cf_AddRef, rbtnf_cf_Release, rbtnf_cf_GetIids, rbtnf_cf_GetRuntimeClassName, rbtnf_cf_GetTrustLevel, rbtnf_CreateInstance };
DEFINE_IINSPECTABLE( rbtnf_st, IRadioButtonStatics, struct rbtn_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rbtnf_st, IRadioButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_RadioButton, GroupName, FALSE )
static const IRadioButtonStaticsVtbl rbtnf_st_vtbl = { rbtnf_st_QueryInterface, rbtnf_st_AddRef, rbtnf_st_Release, rbtnf_st_GetIids, rbtnf_st_GetRuntimeClassName, rbtnf_st_GetTrustLevel, rbtnf_st_get_GroupNameProperty };
static struct rbtn_factory rbtnf_inst = { { &rbtnf_vtbl }, { &rbtnf_cf_vtbl }, { &rbtnf_st_vtbl } };

/* HyperlinkButton & RepeatButton */
struct xaml_hlbtn { struct xaml_button_base bb; IHyperlinkButton IHyperlinkButton_iface; IUriRuntimeClass *uri; };
DEFINE_XAML_IINSPECTABLE( hlbtn, IHyperlinkButton, struct xaml_hlbtn, &impl->bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( hlbtn, IHyperlinkButton, struct xaml_hlbtn, NavigateUri, uri, IUriRuntimeClass )
static const IHyperlinkButtonVtbl hlbtn_vtbl = { hlbtn_QueryInterface, hlbtn_AddRef, hlbtn_Release, hlbtn_GetIids, hlbtn_GetRuntimeClassName, hlbtn_GetTrustLevel, hlbtn_get_NavigateUri, hlbtn_put_NavigateUri };
static HRESULT hlbtn_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_hlbtn *b = CONTAINING_RECORD( o, struct xaml_hlbtn, bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IHyperlinkButton )) { *out = &b->IHyperlinkButton_iface; return S_OK; } return E_NOINTERFACE; }
static void hlbtn_destroy( struct xaml_object *o ) { struct xaml_hlbtn *b = CONTAINING_RECORD( o, struct xaml_hlbtn, bb.cc.ctrl.fe.ui.obj ); if (b->uri) IUriRuntimeClass_Release( b->uri ); }
static const struct xaml_vtable_hooks hlbtn_hooks = { &xaml_button_base_hooks, hlbtn_qi, hlbtn_destroy };
struct hlbtn_factory { IActivationFactory IActivationFactory_iface; IHyperlinkButtonFactory IHyperlinkButtonFactory_iface; IHyperlinkButtonStatics IHyperlinkButtonStatics_iface; };
static inline struct hlbtn_factory *hlbtnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct hlbtn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI hlbtnf_QI( IActivationFactory *i, REFIID r, void **o ) { struct hlbtn_factory *f = hlbtnf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IHyperlinkButtonFactory )) { *o = &f->IHyperlinkButtonFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IHyperlinkButtonStatics )) { *o = &f->IHyperlinkButtonStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT hlbtn_create( IInspectable *outer, IInspectable **inner, IHyperlinkButton **out )
{ struct xaml_hlbtn *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_button_base_init( &b->bb, XAML_CLASS_HYPERLINK_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_HyperlinkButton, &hlbtn_hooks, outer ); b->IHyperlinkButton_iface.lpVtbl = &hlbtn_vtbl; if (inner) { *inner = &b->bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IHyperlinkButton_iface; IInspectable_AddRef( b->bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IHyperlinkButton_iface; return S_OK; }
static HRESULT WINAPI hlbtnf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return hlbtn_create( NULL, NULL, (IHyperlinkButton **)o ); }
static const IActivationFactoryVtbl hlbtnf_vtbl = { hlbtnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, hlbtnf_ActivateInstance };
DEFINE_IINSPECTABLE( hlbtnf_cf, IHyperlinkButtonFactory, struct hlbtn_factory, IActivationFactory_iface )
static HRESULT WINAPI hlbtnf_CreateInstance( IHyperlinkButtonFactory *i, IInspectable *outer, IInspectable **inner, IHyperlinkButton **out ) { return hlbtn_create( outer, inner, out ); }
static const IHyperlinkButtonFactoryVtbl hlbtnf_cf_vtbl = { hlbtnf_cf_QueryInterface, hlbtnf_cf_AddRef, hlbtnf_cf_Release, hlbtnf_cf_GetIids, hlbtnf_cf_GetRuntimeClassName, hlbtnf_cf_GetTrustLevel, hlbtnf_CreateInstance };
DEFINE_IINSPECTABLE( hlbtnf_st, IHyperlinkButtonStatics, struct hlbtn_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( hlbtnf_st, IHyperlinkButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_HyperlinkButton, NavigateUri, FALSE )
static const IHyperlinkButtonStaticsVtbl hlbtnf_st_vtbl = { hlbtnf_st_QueryInterface, hlbtnf_st_AddRef, hlbtnf_st_Release, hlbtnf_st_GetIids, hlbtnf_st_GetRuntimeClassName, hlbtnf_st_GetTrustLevel, hlbtnf_st_get_NavigateUriProperty };
static struct hlbtn_factory hlbtnf_inst = { { &hlbtnf_vtbl }, { &hlbtnf_cf_vtbl }, { &hlbtnf_st_vtbl } };

struct xaml_repbtn { struct xaml_button_base bb; IRepeatButton IRepeatButton_iface; INT32 delay; INT32 interval; };
DEFINE_XAML_IINSPECTABLE( repbtn, IRepeatButton, struct xaml_repbtn, &impl->bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( repbtn, IRepeatButton, struct xaml_repbtn, Delay, delay, INT32 )
XAML_DEFINE_VAL_PROP( repbtn, IRepeatButton, struct xaml_repbtn, Interval, interval, INT32 )
static const IRepeatButtonVtbl repbtn_vtbl = { repbtn_QueryInterface, repbtn_AddRef, repbtn_Release, repbtn_GetIids, repbtn_GetRuntimeClassName, repbtn_GetTrustLevel, repbtn_get_Delay, repbtn_put_Delay, repbtn_get_Interval, repbtn_put_Interval };
static HRESULT repbtn_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_repbtn *b = CONTAINING_RECORD( o, struct xaml_repbtn, bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IRepeatButton )) { *out = &b->IRepeatButton_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks repbtn_hooks = { &xaml_button_base_hooks, repbtn_qi, NULL };
struct repbtn_factory { IActivationFactory IActivationFactory_iface; IRepeatButtonStatics IRepeatButtonStatics_iface; };
static inline struct repbtn_factory *repbtnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct repbtn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI repbtnf_QI( IActivationFactory *i, REFIID r, void **o ) { struct repbtn_factory *f = repbtnf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRepeatButtonStatics )) { *o = &f->IRepeatButtonStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI repbtnf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_repbtn *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_button_base_init( &b->bb, XAML_CLASS_REPEAT_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RepeatButton, &repbtn_hooks, NULL ); b->IRepeatButton_iface.lpVtbl = &repbtn_vtbl; b->delay = 250; b->interval = 250; *o = (IInspectable *)&b->IRepeatButton_iface; return S_OK; }
static const IActivationFactoryVtbl repbtnf_vtbl = { repbtnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, repbtnf_ActivateInstance };
DEFINE_IINSPECTABLE( repbtnf_st, IRepeatButtonStatics, struct repbtn_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( repbtnf_st, IRepeatButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RepeatButton, Delay, FALSE )
XAML_DEFINE_DP_GETTER( repbtnf_st, IRepeatButtonStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RepeatButton, Interval, FALSE )
static const IRepeatButtonStaticsVtbl repbtnf_st_vtbl = { repbtnf_st_QueryInterface, repbtnf_st_AddRef, repbtnf_st_Release, repbtnf_st_GetIids, repbtnf_st_GetRuntimeClassName, repbtnf_st_GetTrustLevel, repbtnf_st_get_DelayProperty, repbtnf_st_get_IntervalProperty };
static struct repbtn_factory repbtnf_inst = { { &repbtnf_vtbl }, { &repbtnf_st_vtbl } };

/* ============================================================================
 * AppBarButton, AppBarToggleButton, AppBarSeparator
 * ============================================================================ */
struct xaml_appbar_btn { struct xaml_button btn; IAppBarButton IAppBarButton_iface; ICommandBarElement ICommandBarElement_iface; HSTRING label; IIconElement *icon; boolean is_compact; };
DEFINE_XAML_IINSPECTABLE( abb, IAppBarButton, struct xaml_appbar_btn, &impl->btn.bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_HSTR_PROP( abb, IAppBarButton, struct xaml_appbar_btn, Label, label )
XAML_DEFINE_IFACE_PROP( abb, IAppBarButton, struct xaml_appbar_btn, Icon, icon, IIconElement )
static const IAppBarButtonVtbl abb_vtbl = { abb_QueryInterface, abb_AddRef, abb_Release, abb_GetIids, abb_GetRuntimeClassName, abb_GetTrustLevel, abb_get_Label, abb_put_Label, abb_get_Icon, abb_put_Icon };
DEFINE_XAML_IINSPECTABLE( abb_cbe, ICommandBarElement, struct xaml_appbar_btn, &impl->btn.bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( abb_cbe, ICommandBarElement, struct xaml_appbar_btn, IsCompact, is_compact, boolean )
static const ICommandBarElementVtbl abb_cbe_vtbl = { abb_cbe_QueryInterface, abb_cbe_AddRef, abb_cbe_Release, abb_cbe_GetIids, abb_cbe_GetRuntimeClassName, abb_cbe_GetTrustLevel, abb_cbe_get_IsCompact, abb_cbe_put_IsCompact };
static HRESULT abb_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_appbar_btn *b = CONTAINING_RECORD( o, struct xaml_appbar_btn, btn.bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IAppBarButton )) { *out = &b->IAppBarButton_iface; return S_OK; } if (IsEqualGUID( r, &IID_ICommandBarElement )) { *out = &b->ICommandBarElement_iface; return S_OK; } return E_NOINTERFACE; }
static void abb_destroy( struct xaml_object *o ) { struct xaml_appbar_btn *b = CONTAINING_RECORD( o, struct xaml_appbar_btn, btn.bb.cc.ctrl.fe.ui.obj ); if (b->label) WindowsDeleteString( b->label ); if (b->icon) IIconElement_Release( b->icon ); }
static const struct xaml_vtable_hooks abb_hooks = { &xaml_button_hooks, abb_qi, abb_destroy };
struct abb_factory { IActivationFactory IActivationFactory_iface; IAppBarButtonFactory IAppBarButtonFactory_iface; };
static inline struct abb_factory *abbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct abb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI abbf_QI( IActivationFactory *i, REFIID r, void **o ) { struct abb_factory *f = abbf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IAppBarButtonFactory )) { *o = &f->IAppBarButtonFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT abb_create( IInspectable *outer, IInspectable **inner, IAppBarButton **out )
{ struct xaml_appbar_btn *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_button_init( &b->btn, XAML_CLASS_APP_BAR_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_AppBarButton, &abb_hooks, outer ); b->IAppBarButton_iface.lpVtbl = &abb_vtbl; b->ICommandBarElement_iface.lpVtbl = &abb_cbe_vtbl; if (inner) { *inner = &b->btn.bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IAppBarButton_iface; IInspectable_AddRef( b->btn.bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IAppBarButton_iface; return S_OK; }
static HRESULT WINAPI abbf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return abb_create( NULL, NULL, (IAppBarButton **)o ); }
static const IActivationFactoryVtbl abbf_vtbl = { abbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, abbf_ActivateInstance };
DEFINE_IINSPECTABLE( abbf_cf, IAppBarButtonFactory, struct abb_factory, IActivationFactory_iface )
static HRESULT WINAPI abbf_CreateInstance( IAppBarButtonFactory *i, IInspectable *outer, IInspectable **inner, IAppBarButton **out ) { return abb_create( outer, inner, out ); }
static const IAppBarButtonFactoryVtbl abbf_cf_vtbl = { abbf_cf_QueryInterface, abbf_cf_AddRef, abbf_cf_Release, abbf_cf_GetIids, abbf_cf_GetRuntimeClassName, abbf_cf_GetTrustLevel, abbf_CreateInstance };
static struct abb_factory abbf_inst = { { &abbf_vtbl }, { &abbf_cf_vtbl } };

struct xaml_appbar_tbtn { struct xaml_toggle_button tb; IAppBarToggleButton IAppBarToggleButton_iface; ICommandBarElement ICommandBarElement_iface; HSTRING label; IIconElement *icon; boolean is_compact; };
DEFINE_XAML_IINSPECTABLE( abtb, IAppBarToggleButton, struct xaml_appbar_tbtn, &impl->tb.bb.cc.ctrl.fe.ui.obj )
XAML_DEFINE_HSTR_PROP( abtb, IAppBarToggleButton, struct xaml_appbar_tbtn, Label, label )
XAML_DEFINE_IFACE_PROP( abtb, IAppBarToggleButton, struct xaml_appbar_tbtn, Icon, icon, IIconElement )
static const IAppBarToggleButtonVtbl abtb_vtbl = { abtb_QueryInterface, abtb_AddRef, abtb_Release, abtb_GetIids, abtb_GetRuntimeClassName, abtb_GetTrustLevel, abtb_get_Label, abtb_put_Label, abtb_get_Icon, abtb_put_Icon };
DEFINE_IINSPECTABLE_( abtb_cbe, ICommandBarElement, struct xaml_appbar_tbtn, abtb_from_cbe, ICommandBarElement_iface, impl->tb.bb.cc.ctrl.fe.ui.obj.outer )
static HRESULT WINAPI abtb_cbe_get_IsCompact( ICommandBarElement *i, boolean *v ) { *v = abtb_from_cbe( i )->is_compact; return S_OK; }
static HRESULT WINAPI abtb_cbe_put_IsCompact( ICommandBarElement *i, boolean v ) { abtb_from_cbe( i )->is_compact = v; return S_OK; }
static const ICommandBarElementVtbl abtb_cbe_vtbl = { abtb_cbe_QueryInterface, abtb_cbe_AddRef, abtb_cbe_Release, abtb_cbe_GetIids, abtb_cbe_GetRuntimeClassName, abtb_cbe_GetTrustLevel, abtb_cbe_get_IsCompact, abtb_cbe_put_IsCompact };
static HRESULT abtb_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_appbar_tbtn *b = CONTAINING_RECORD( o, struct xaml_appbar_tbtn, tb.bb.cc.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IAppBarToggleButton )) { *out = &b->IAppBarToggleButton_iface; return S_OK; } if (IsEqualGUID( r, &IID_ICommandBarElement )) { *out = &b->ICommandBarElement_iface; return S_OK; } return E_NOINTERFACE; }
static void abtb_destroy( struct xaml_object *o ) { struct xaml_appbar_tbtn *b = CONTAINING_RECORD( o, struct xaml_appbar_tbtn, tb.bb.cc.ctrl.fe.ui.obj ); if (b->label) WindowsDeleteString( b->label ); if (b->icon) IIconElement_Release( b->icon ); }
static const struct xaml_vtable_hooks abtb_hooks = { &xaml_toggle_button_hooks, abtb_qi, abtb_destroy };
struct abtb_factory { IActivationFactory IActivationFactory_iface; IAppBarToggleButtonFactory IAppBarToggleButtonFactory_iface; };
static inline struct abtb_factory *abtbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct abtb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI abtbf_QI( IActivationFactory *i, REFIID r, void **o ) { struct abtb_factory *f = abtbf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IAppBarToggleButtonFactory )) { *o = &f->IAppBarToggleButtonFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT abtb_create( IInspectable *outer, IInspectable **inner, IAppBarToggleButton **out )
{ struct xaml_appbar_tbtn *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_toggle_button_init( &b->tb, XAML_CLASS_APP_BAR_TOGGLE_BUTTON, RuntimeClass_Windows_UI_Xaml_Controls_AppBarToggleButton, &abtb_hooks, outer ); b->IAppBarToggleButton_iface.lpVtbl = &abtb_vtbl; b->ICommandBarElement_iface.lpVtbl = &abtb_cbe_vtbl; if (inner) { *inner = &b->tb.bb.cc.ctrl.fe.ui.obj.inner_inspectable; *out = &b->IAppBarToggleButton_iface; IInspectable_AddRef( b->tb.bb.cc.ctrl.fe.ui.obj.outer ); } else *out = &b->IAppBarToggleButton_iface; return S_OK; }
static HRESULT WINAPI abtbf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return abtb_create( NULL, NULL, (IAppBarToggleButton **)o ); }
static const IActivationFactoryVtbl abtbf_vtbl = { abtbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, abtbf_ActivateInstance };
DEFINE_IINSPECTABLE( abtbf_cf, IAppBarToggleButtonFactory, struct abtb_factory, IActivationFactory_iface )
static HRESULT WINAPI abtbf_CreateInstance( IAppBarToggleButtonFactory *i, IInspectable *outer, IInspectable **inner, IAppBarToggleButton **out ) { return abtb_create( outer, inner, out ); }
static const IAppBarToggleButtonFactoryVtbl abtbf_cf_vtbl = { abtbf_cf_QueryInterface, abtbf_cf_AddRef, abtbf_cf_Release, abtbf_cf_GetIids, abtbf_cf_GetRuntimeClassName, abtbf_cf_GetTrustLevel, abtbf_CreateInstance };
static struct abtb_factory abtbf_inst = { { &abtbf_vtbl }, { &abtbf_cf_vtbl } };

struct xaml_appbar_sep { struct xaml_control ctrl; IAppBarSeparator IAppBarSeparator_iface; ICommandBarElement ICommandBarElement_iface; boolean is_compact; };
DEFINE_XAML_IINSPECTABLE( absep, IAppBarSeparator, struct xaml_appbar_sep, &impl->ctrl.fe.ui.obj )
static const IAppBarSeparatorVtbl absep_vtbl = { absep_QueryInterface, absep_AddRef, absep_Release, absep_GetIids, absep_GetRuntimeClassName, absep_GetTrustLevel };
DEFINE_IINSPECTABLE_( absep_cbe, ICommandBarElement, struct xaml_appbar_sep, absep_from_cbe, ICommandBarElement_iface, impl->ctrl.fe.ui.obj.outer )
static HRESULT WINAPI absep_cbe_get_IsCompact( ICommandBarElement *i, boolean *v ) { *v = absep_from_cbe( i )->is_compact; return S_OK; }
static HRESULT WINAPI absep_cbe_put_IsCompact( ICommandBarElement *i, boolean v ) { absep_from_cbe( i )->is_compact = v; return S_OK; }
static const ICommandBarElementVtbl absep_cbe_vtbl = { absep_cbe_QueryInterface, absep_cbe_AddRef, absep_cbe_Release, absep_cbe_GetIids, absep_cbe_GetRuntimeClassName, absep_cbe_GetTrustLevel, absep_cbe_get_IsCompact, absep_cbe_put_IsCompact };
static HRESULT absep_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_appbar_sep *b = CONTAINING_RECORD( o, struct xaml_appbar_sep, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IAppBarSeparator )) { *out = &b->IAppBarSeparator_iface; return S_OK; } if (IsEqualGUID( r, &IID_ICommandBarElement )) { *out = &b->ICommandBarElement_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks absep_hooks = { &xaml_control_hooks, absep_qi, NULL };
struct absep_factory { IActivationFactory IActivationFactory_iface; IAppBarSeparatorFactory IAppBarSeparatorFactory_iface; };
static inline struct absep_factory *absepf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct absep_factory, IActivationFactory_iface ); }
static HRESULT WINAPI absepf_QI( IActivationFactory *i, REFIID r, void **o ) { struct absep_factory *f = absepf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IAppBarSeparatorFactory )) { *o = &f->IAppBarSeparatorFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT absep_create( IInspectable *outer, IInspectable **inner, IAppBarSeparator **out )
{ struct xaml_appbar_sep *b = calloc( 1, sizeof(*b) ); if (!b) return E_OUTOFMEMORY; xaml_control_init( &b->ctrl, XAML_CLASS_APP_BAR_SEPARATOR, RuntimeClass_Windows_UI_Xaml_Controls_AppBarSeparator, &absep_hooks, outer ); b->IAppBarSeparator_iface.lpVtbl = &absep_vtbl; b->ICommandBarElement_iface.lpVtbl = &absep_cbe_vtbl; if (inner) { *inner = &b->ctrl.fe.ui.obj.inner_inspectable; *out = &b->IAppBarSeparator_iface; IInspectable_AddRef( b->ctrl.fe.ui.obj.outer ); } else *out = &b->IAppBarSeparator_iface; return S_OK; }
static HRESULT WINAPI absepf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return absep_create( NULL, NULL, (IAppBarSeparator **)o ); }
static const IActivationFactoryVtbl absepf_vtbl = { absepf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, absepf_ActivateInstance };
DEFINE_IINSPECTABLE( absepf_cf, IAppBarSeparatorFactory, struct absep_factory, IActivationFactory_iface )
static HRESULT WINAPI absepf_CreateInstance( IAppBarSeparatorFactory *i, IInspectable *outer, IInspectable **inner, IAppBarSeparator **out ) { return absep_create( outer, inner, out ); }
static const IAppBarSeparatorFactoryVtbl absepf_cf_vtbl = { absepf_cf_QueryInterface, absepf_cf_AddRef, absepf_cf_Release, absepf_cf_GetIids, absepf_cf_GetRuntimeClassName, absepf_cf_GetTrustLevel, absepf_CreateInstance };
static struct absep_factory absepf_inst = { { &absepf_vtbl }, { &absepf_cf_vtbl } };

/* ============================================================================
 * RangeBase, Slider, ProgressBar, ProgressRing, ToggleSwitch, ScrollBar, Thumb, TickBar
 * ============================================================================ */
struct rb_val_changed_args
{
    IRangeBaseValueChangedEventArgs IRangeBaseValueChangedEventArgs_iface;
    LONG ref;
    DOUBLE old_val;
    DOUBLE new_val;
};
static inline struct rb_val_changed_args *rbvca_from( IRangeBaseValueChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct rb_val_changed_args, IRangeBaseValueChangedEventArgs_iface ); }
static HRESULT WINAPI rbvca_QI( IRangeBaseValueChangedEventArgs *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRangeBaseValueChangedEventArgs )) { *o = i; InterlockedIncrement( &rbvca_from( i )->ref ); return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI rbvca_AddRef( IRangeBaseValueChangedEventArgs *i ) { return InterlockedIncrement( &rbvca_from( i )->ref ); }
static ULONG WINAPI rbvca_Release( IRangeBaseValueChangedEventArgs *i ) { struct rb_val_changed_args *a = rbvca_from( i ); ULONG ref = InterlockedDecrement( &a->ref ); if (!ref) free( a ); return ref; }
static HRESULT WINAPI rbvca_GetIids( IRangeBaseValueChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rbvca_GetRuntimeClassName( IRangeBaseValueChangedEventArgs *i, HSTRING *n ) { return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBaseValueChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBaseValueChangedEventArgs ), n ); }
static HRESULT WINAPI rbvca_GetTrustLevel( IRangeBaseValueChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rbvca_get_OldValue( IRangeBaseValueChangedEventArgs *i, DOUBLE *v ) { *v = rbvca_from( i )->old_val; return S_OK; }
static HRESULT WINAPI rbvca_get_NewValue( IRangeBaseValueChangedEventArgs *i, DOUBLE *v ) { *v = rbvca_from( i )->new_val; return S_OK; }
static const IRangeBaseValueChangedEventArgsVtbl rbvca_vtbl = { rbvca_QI, rbvca_AddRef, rbvca_Release, rbvca_GetIids, rbvca_GetRuntimeClassName, rbvca_GetTrustLevel, rbvca_get_OldValue, rbvca_get_NewValue };

DEFINE_XAML_IINSPECTABLE( rb, IRangeBase, struct xaml_range_base, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI rb_get_Minimum( IRangeBase *i, DOUBLE *v ) { *v = impl_from_IRangeBase( i )->minimum; return S_OK; }
static HRESULT WINAPI rb_put_Minimum( IRangeBase *i, DOUBLE v )
{
    struct xaml_range_base *r = impl_from_IRangeBase( i );
    DOUBLE old = r->minimum;
    IRangeBaseOverrides *ov = NULL;
    r->minimum = v;
    if (r->value < v) r->value = v;
    if (SUCCEEDED(xaml_object_qi_outer( &r->ctrl.fe.ui.obj, &IID_IRangeBaseOverrides, (void **)&ov ))) { IRangeBaseOverrides_OnMinimumChanged( ov, old, v ); IRangeBaseOverrides_Release( ov ); }
    return S_OK;
}
static HRESULT WINAPI rb_get_Maximum( IRangeBase *i, DOUBLE *v ) { *v = impl_from_IRangeBase( i )->maximum; return S_OK; }
static HRESULT WINAPI rb_put_Maximum( IRangeBase *i, DOUBLE v )
{
    struct xaml_range_base *r = impl_from_IRangeBase( i );
    DOUBLE old = r->maximum;
    IRangeBaseOverrides *ov = NULL;
    r->maximum = v;
    if (r->value > v) r->value = v;
    if (SUCCEEDED(xaml_object_qi_outer( &r->ctrl.fe.ui.obj, &IID_IRangeBaseOverrides, (void **)&ov ))) { IRangeBaseOverrides_OnMaximumChanged( ov, old, v ); IRangeBaseOverrides_Release( ov ); }
    return S_OK;
}
XAML_DEFINE_VAL_PROP( rb, IRangeBase, struct xaml_range_base, SmallChange, small_change, DOUBLE )
XAML_DEFINE_VAL_PROP( rb, IRangeBase, struct xaml_range_base, LargeChange, large_change, DOUBLE )
static HRESULT WINAPI rb_get_Value( IRangeBase *i, DOUBLE *v ) { *v = impl_from_IRangeBase( i )->value; return S_OK; }
static HRESULT WINAPI rb_put_Value( IRangeBase *i, DOUBLE v )
{
    struct xaml_range_base *r = impl_from_IRangeBase( i );
    DOUBLE old = r->value;
    IRangeBaseOverrides *ov = NULL;
    if (v < r->minimum) v = r->minimum;
    if (v > r->maximum) v = r->maximum;
    if (old == v) return S_OK;
    r->value = v;
    if (SUCCEEDED(xaml_object_qi_outer( &r->ctrl.fe.ui.obj, &IID_IRangeBaseOverrides, (void **)&ov ))) { IRangeBaseOverrides_OnValueChanged( ov, old, v ); IRangeBaseOverrides_Release( ov ); }
    if (!list_empty( &r->ev_value_changed.handlers ))
    {
        struct rb_val_changed_args *a = calloc( 1, sizeof(*a) );
        if (a)
        {
            a->IRangeBaseValueChangedEventArgs_iface.lpVtbl = &rbvca_vtbl; a->ref = 1; a->old_val = old; a->new_val = v;
            xaml_ctrl_fire_event_handler( &r->ev_value_changed, r->ctrl.fe.ui.obj.outer, (IInspectable *)&a->IRangeBaseValueChangedEventArgs_iface );
            IRangeBaseValueChangedEventArgs_Release( &a->IRangeBaseValueChangedEventArgs_iface );
        }
    }
    return S_OK;
}
XAML_DEFINE_EVENT_PROP( rb, IRangeBase, struct xaml_range_base, ValueChanged, ev_value_changed, IRangeBaseValueChangedEventHandler )
static const IRangeBaseVtbl rb_vtbl =
{
    rb_QueryInterface, rb_AddRef, rb_Release, rb_GetIids, rb_GetRuntimeClassName, rb_GetTrustLevel,
    rb_get_Minimum, rb_put_Minimum, rb_get_Maximum, rb_put_Maximum,
    rb_get_SmallChange, rb_put_SmallChange, rb_get_LargeChange, rb_put_LargeChange,
    rb_get_Value, rb_put_Value, rb_add_ValueChanged, rb_remove_ValueChanged,
};
DEFINE_XAML_IINSPECTABLE( rb_ov, IRangeBaseOverrides, struct xaml_range_base, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI rb_ov_OnMinimumChanged( IRangeBaseOverrides *i, DOUBLE o, DOUBLE n ) { return S_OK; }
static HRESULT WINAPI rb_ov_OnMaximumChanged( IRangeBaseOverrides *i, DOUBLE o, DOUBLE n ) { return S_OK; }
static HRESULT WINAPI rb_ov_OnValueChanged( IRangeBaseOverrides *i, DOUBLE o, DOUBLE n ) { return S_OK; }
static const IRangeBaseOverridesVtbl rb_ov_vtbl =
{ rb_ov_QueryInterface, rb_ov_AddRef, rb_ov_Release, rb_ov_GetIids, rb_ov_GetRuntimeClassName, rb_ov_GetTrustLevel, rb_ov_OnMinimumChanged, rb_ov_OnMaximumChanged, rb_ov_OnValueChanged };

static HRESULT rb_qi( struct xaml_object *o, REFIID r, void **out )
{ struct xaml_range_base *b = CONTAINING_RECORD( o, struct xaml_range_base, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IRangeBase )) { *out = &b->IRangeBase_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRangeBaseOverrides )) { *out = &b->IRangeBaseOverrides_iface; return S_OK; } return E_NOINTERFACE; }
static void rb_destroy( struct xaml_object *o ) { xaml_event_list_destroy( &CONTAINING_RECORD( o, struct xaml_range_base, ctrl.fe.ui.obj )->ev_value_changed ); }
const struct xaml_vtable_hooks xaml_range_base_hooks = { &xaml_control_hooks, rb_qi, rb_destroy };
void xaml_range_base_init( struct xaml_range_base *r, enum xaml_class_id cid, const WCHAR *cls, const struct xaml_vtable_hooks *h, IInspectable *outer )
{
    xaml_control_init( &r->ctrl, cid, cls, h ? h : &xaml_range_base_hooks, outer );
    r->IRangeBase_iface.lpVtbl = &rb_vtbl; r->IRangeBaseOverrides_iface.lpVtbl = &rb_ov_vtbl;
    r->minimum = 0.0; r->maximum = 100.0; r->small_change = 0.1; r->large_change = 1.0; r->value = 0.0;
    xaml_event_list_init( &r->ev_value_changed );
}
struct rb_factory { IActivationFactory IActivationFactory_iface; IRangeBaseFactory IRangeBaseFactory_iface; IRangeBaseStatics IRangeBaseStatics_iface; };
static inline struct rb_factory *rbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rbf_QI( IActivationFactory *i, REFIID r, void **o ) { struct rb_factory *f = rbf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRangeBaseFactory )) { *o = &f->IRangeBaseFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IRangeBaseStatics )) { *o = &f->IRangeBaseStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static const IActivationFactoryVtbl rbf_vtbl = { rbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( rbf_cf, IRangeBaseFactory, struct rb_factory, IActivationFactory_iface )
static HRESULT WINAPI rbf_CreateInstance( IRangeBaseFactory *i, IInspectable *outer, IInspectable **inner, IRangeBase **out )
{ struct xaml_range_base *r = calloc( 1, sizeof(*r) ); if (!r) return E_OUTOFMEMORY; xaml_range_base_init( r, XAML_CLASS_RANGE_BASE, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, &xaml_range_base_hooks, outer ); if (inner) { *inner = &r->ctrl.fe.ui.obj.inner_inspectable; *out = &r->IRangeBase_iface; IInspectable_AddRef( r->ctrl.fe.ui.obj.outer ); } else *out = &r->IRangeBase_iface; return S_OK; }
static const IRangeBaseFactoryVtbl rbf_cf_vtbl = { rbf_cf_QueryInterface, rbf_cf_AddRef, rbf_cf_Release, rbf_cf_GetIids, rbf_cf_GetRuntimeClassName, rbf_cf_GetTrustLevel, rbf_CreateInstance };
DEFINE_IINSPECTABLE( rbf_st, IRangeBaseStatics, struct rb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rbf_st, IRangeBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, Minimum, FALSE )
XAML_DEFINE_DP_GETTER( rbf_st, IRangeBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, Maximum, FALSE )
XAML_DEFINE_DP_GETTER( rbf_st, IRangeBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, SmallChange, FALSE )
XAML_DEFINE_DP_GETTER( rbf_st, IRangeBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, LargeChange, FALSE )
XAML_DEFINE_DP_GETTER( rbf_st, IRangeBaseStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase, Value, FALSE )
static const IRangeBaseStaticsVtbl rbf_st_vtbl = { rbf_st_QueryInterface, rbf_st_AddRef, rbf_st_Release, rbf_st_GetIids, rbf_st_GetRuntimeClassName, rbf_st_GetTrustLevel, rbf_st_get_MinimumProperty, rbf_st_get_MaximumProperty, rbf_st_get_SmallChangeProperty, rbf_st_get_LargeChangeProperty, rbf_st_get_ValueProperty };
static struct rb_factory rbf_inst = { { &rbf_vtbl }, { &rbf_cf_vtbl }, { &rbf_st_vtbl } };

/* Slider */
struct xaml_slider { struct xaml_range_base rb; ISlider ISlider_iface; DOUBLE inter_val; DOUBLE step_freq; SliderSnapsTo snaps_to; DOUBLE tick_freq; TickPlacement tick_place; Orientation orientation; boolean reversed; boolean tooltip; };
DEFINE_XAML_IINSPECTABLE( sld, ISlider, struct xaml_slider, &impl->rb.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, IntermediateValue, inter_val, DOUBLE )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, StepFrequency, step_freq, DOUBLE )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, SnapsTo, snaps_to, SliderSnapsTo )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, TickFrequency, tick_freq, DOUBLE )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, TickPlacement, tick_place, TickPlacement )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, Orientation, orientation, Orientation )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, IsDirectionReversed, reversed, boolean )
XAML_DEFINE_VAL_PROP( sld, ISlider, struct xaml_slider, IsThumbToolTipEnabled, tooltip, boolean )
static const ISliderVtbl sld_vtbl = { sld_QueryInterface, sld_AddRef, sld_Release, sld_GetIids, sld_GetRuntimeClassName, sld_GetTrustLevel, sld_get_IntermediateValue, sld_put_IntermediateValue, sld_get_StepFrequency, sld_put_StepFrequency, sld_get_SnapsTo, sld_put_SnapsTo, sld_get_TickFrequency, sld_put_TickFrequency, sld_get_TickPlacement, sld_put_TickPlacement, sld_get_Orientation, sld_put_Orientation, sld_get_IsDirectionReversed, sld_put_IsDirectionReversed, sld_get_IsThumbToolTipEnabled, sld_put_IsThumbToolTipEnabled };
static HRESULT sld_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_slider *s = CONTAINING_RECORD( o, struct xaml_slider, rb.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_ISlider )) { *out = &s->ISlider_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks sld_hooks = { &xaml_range_base_hooks, sld_qi, NULL };
struct sld_factory { IActivationFactory IActivationFactory_iface; ISliderFactory ISliderFactory_iface; };
static inline struct sld_factory *sldf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sld_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sldf_QI( IActivationFactory *i, REFIID r, void **o ) { struct sld_factory *f = sldf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ISliderFactory )) { *o = &f->ISliderFactory_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT sld_create( IInspectable *outer, IInspectable **inner, ISlider **out )
{ struct xaml_slider *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_range_base_init( &s->rb, XAML_CLASS_SLIDER, RuntimeClass_Windows_UI_Xaml_Controls_Slider, &sld_hooks, outer ); s->ISlider_iface.lpVtbl = &sld_vtbl; s->step_freq = 1.0; s->orientation = Orientation_Horizontal; s->tooltip = TRUE; if (inner) { *inner = &s->rb.ctrl.fe.ui.obj.inner_inspectable; *out = &s->ISlider_iface; IInspectable_AddRef( s->rb.ctrl.fe.ui.obj.outer ); } else *out = &s->ISlider_iface; return S_OK; }
static HRESULT WINAPI sldf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return sld_create( NULL, NULL, (ISlider **)o ); }
static const IActivationFactoryVtbl sldf_vtbl = { sldf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sldf_ActivateInstance };
DEFINE_IINSPECTABLE( sldf_cf, ISliderFactory, struct sld_factory, IActivationFactory_iface )
static HRESULT WINAPI sldf_CreateInstance( ISliderFactory *i, IInspectable *outer, IInspectable **inner, ISlider **out ) { return sld_create( outer, inner, out ); }
static const ISliderFactoryVtbl sldf_cf_vtbl = { sldf_cf_QueryInterface, sldf_cf_AddRef, sldf_cf_Release, sldf_cf_GetIids, sldf_cf_GetRuntimeClassName, sldf_cf_GetTrustLevel, sldf_CreateInstance };
static struct sld_factory sldf_inst = { { &sldf_vtbl }, { &sldf_cf_vtbl } };

/* ProgressBar */
struct xaml_pbar { struct xaml_range_base rb; IProgressBar IProgressBar_iface; boolean indeterminate; boolean show_error; boolean show_paused; };
DEFINE_XAML_IINSPECTABLE( pbar, IProgressBar, struct xaml_pbar, &impl->rb.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( pbar, IProgressBar, struct xaml_pbar, IsIndeterminate, indeterminate, boolean )
XAML_DEFINE_VAL_PROP( pbar, IProgressBar, struct xaml_pbar, ShowError, show_error, boolean )
XAML_DEFINE_VAL_PROP( pbar, IProgressBar, struct xaml_pbar, ShowPaused, show_paused, boolean )
static HRESULT WINAPI pbar_get_TemplateSettings( IProgressBar *i, IProgressBarTemplateSettings **v ) { *v = NULL; return S_OK; }
static const IProgressBarVtbl pbar_vtbl = { pbar_QueryInterface, pbar_AddRef, pbar_Release, pbar_GetIids, pbar_GetRuntimeClassName, pbar_GetTrustLevel, pbar_get_IsIndeterminate, pbar_put_IsIndeterminate, pbar_get_ShowError, pbar_put_ShowError, pbar_get_ShowPaused, pbar_put_ShowPaused, pbar_get_TemplateSettings };
static HRESULT pbar_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_pbar *p = CONTAINING_RECORD( o, struct xaml_pbar, rb.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IProgressBar )) { *out = &p->IProgressBar_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks pbar_hooks = { &xaml_range_base_hooks, pbar_qi, NULL };
struct pbar_factory { IActivationFactory IActivationFactory_iface; IProgressBarFactory IProgressBarFactory_iface; IProgressBarStatics IProgressBarStatics_iface; };
static inline struct pbar_factory *pbarf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pbar_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pbarf_QI( IActivationFactory *i, REFIID r, void **o ) { struct pbar_factory *f = pbarf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IProgressBarFactory )) { *o = &f->IProgressBarFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IProgressBarStatics )) { *o = &f->IProgressBarStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT pbar_create( IInspectable *outer, IInspectable **inner, IProgressBar **out )
{ struct xaml_pbar *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_range_base_init( &p->rb, XAML_CLASS_PROGRESS_BAR, RuntimeClass_Windows_UI_Xaml_Controls_ProgressBar, &pbar_hooks, outer ); p->IProgressBar_iface.lpVtbl = &pbar_vtbl; if (inner) { *inner = &p->rb.ctrl.fe.ui.obj.inner_inspectable; *out = &p->IProgressBar_iface; IInspectable_AddRef( p->rb.ctrl.fe.ui.obj.outer ); } else *out = &p->IProgressBar_iface; return S_OK; }
static HRESULT WINAPI pbarf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return pbar_create( NULL, NULL, (IProgressBar **)o ); }
static const IActivationFactoryVtbl pbarf_vtbl = { pbarf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pbarf_ActivateInstance };
DEFINE_IINSPECTABLE( pbarf_cf, IProgressBarFactory, struct pbar_factory, IActivationFactory_iface )
static HRESULT WINAPI pbarf_CreateInstance( IProgressBarFactory *i, IInspectable *outer, IInspectable **inner, IProgressBar **out ) { return pbar_create( outer, inner, out ); }
static const IProgressBarFactoryVtbl pbarf_cf_vtbl = { pbarf_cf_QueryInterface, pbarf_cf_AddRef, pbarf_cf_Release, pbarf_cf_GetIids, pbarf_cf_GetRuntimeClassName, pbarf_cf_GetTrustLevel, pbarf_CreateInstance };
DEFINE_IINSPECTABLE( pbarf_st, IProgressBarStatics, struct pbar_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pbarf_st, IProgressBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_ProgressBar, IsIndeterminate, FALSE )
XAML_DEFINE_DP_GETTER( pbarf_st, IProgressBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_ProgressBar, ShowError, FALSE )
XAML_DEFINE_DP_GETTER( pbarf_st, IProgressBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_ProgressBar, ShowPaused, FALSE )
static const IProgressBarStaticsVtbl pbarf_st_vtbl = { pbarf_st_QueryInterface, pbarf_st_AddRef, pbarf_st_Release, pbarf_st_GetIids, pbarf_st_GetRuntimeClassName, pbarf_st_GetTrustLevel, pbarf_st_get_IsIndeterminateProperty, pbarf_st_get_ShowErrorProperty, pbarf_st_get_ShowPausedProperty };
static struct pbar_factory pbarf_inst = { { &pbarf_vtbl }, { &pbarf_cf_vtbl }, { &pbarf_st_vtbl } };

/* ProgressRing */
struct xaml_pring { struct xaml_control ctrl; IProgressRing IProgressRing_iface; boolean is_active; };
DEFINE_XAML_IINSPECTABLE( pring, IProgressRing, struct xaml_pring, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( pring, IProgressRing, struct xaml_pring, IsActive, is_active, boolean )
static HRESULT WINAPI pring_get_TemplateSettings( IProgressRing *i, IProgressRingTemplateSettings **v ) { *v = NULL; return S_OK; }
static const IProgressRingVtbl pring_vtbl = { pring_QueryInterface, pring_AddRef, pring_Release, pring_GetIids, pring_GetRuntimeClassName, pring_GetTrustLevel, pring_get_IsActive, pring_put_IsActive, pring_get_TemplateSettings };
static HRESULT pring_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_pring *p = CONTAINING_RECORD( o, struct xaml_pring, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IProgressRing )) { *out = &p->IProgressRing_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks pring_hooks = { &xaml_control_hooks, pring_qi, NULL };
struct pring_factory { IActivationFactory IActivationFactory_iface; IProgressRingStatics IProgressRingStatics_iface; };
static inline struct pring_factory *pringf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pring_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pringf_QI( IActivationFactory *i, REFIID r, void **o ) { struct pring_factory *f = pringf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IProgressRingStatics )) { *o = &f->IProgressRingStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI pringf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_pring *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY; xaml_control_init( &p->ctrl, XAML_CLASS_PROGRESS_RING, RuntimeClass_Windows_UI_Xaml_Controls_ProgressRing, &pring_hooks, NULL ); p->IProgressRing_iface.lpVtbl = &pring_vtbl; *o = (IInspectable *)&p->IProgressRing_iface; return S_OK; }
static const IActivationFactoryVtbl pringf_vtbl = { pringf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pringf_ActivateInstance };
DEFINE_IINSPECTABLE( pringf_st, IProgressRingStatics, struct pring_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pringf_st, IProgressRingStatics, RuntimeClass_Windows_UI_Xaml_Controls_ProgressRing, IsActive, FALSE )
static const IProgressRingStaticsVtbl pringf_st_vtbl = { pringf_st_QueryInterface, pringf_st_AddRef, pringf_st_Release, pringf_st_GetIids, pringf_st_GetRuntimeClassName, pringf_st_GetTrustLevel, pringf_st_get_IsActiveProperty };
static struct pring_factory pringf_inst = { { &pringf_vtbl }, { &pringf_st_vtbl } };

/* ToggleSwitch */
struct xaml_tswitch { struct xaml_control ctrl; IToggleSwitch IToggleSwitch_iface; boolean is_on; IInspectable *header; IInspectable *on_content; IInspectable *off_content; struct xaml_event_list ev_toggled; };
DEFINE_XAML_IINSPECTABLE( tsw, IToggleSwitch, struct xaml_tswitch, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI tsw_get_IsOn( IToggleSwitch *i, boolean *v ) { *v = impl_from_IToggleSwitch( i )->is_on; return S_OK; }
static HRESULT WINAPI tsw_put_IsOn( IToggleSwitch *i, boolean v ) { struct xaml_tswitch *t = impl_from_IToggleSwitch( i ); if (t->is_on != v) { t->is_on = v; xaml_ctrl_fire_routed_event( &t->ev_toggled, t->ctrl.fe.ui.obj.outer ); } return S_OK; }
XAML_DEFINE_IFACE_PROP( tsw, IToggleSwitch, struct xaml_tswitch, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( tsw, IToggleSwitch, struct xaml_tswitch, OnContent, on_content, IInspectable )
XAML_DEFINE_IFACE_PROP( tsw, IToggleSwitch, struct xaml_tswitch, OffContent, off_content, IInspectable )
XAML_DEFINE_EVENT_PROP( tsw, IToggleSwitch, struct xaml_tswitch, Toggled, ev_toggled, IRoutedEventHandler )
static const IToggleSwitchVtbl tsw_vtbl = { tsw_QueryInterface, tsw_AddRef, tsw_Release, tsw_GetIids, tsw_GetRuntimeClassName, tsw_GetTrustLevel, tsw_get_IsOn, tsw_put_IsOn, tsw_get_Header, tsw_put_Header, tsw_get_OnContent, tsw_put_OnContent, tsw_get_OffContent, tsw_put_OffContent, tsw_add_Toggled, tsw_remove_Toggled };
static HRESULT tsw_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_tswitch *t = CONTAINING_RECORD( o, struct xaml_tswitch, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IToggleSwitch )) { *out = &t->IToggleSwitch_iface; return S_OK; } return E_NOINTERFACE; }
static void tsw_destroy( struct xaml_object *o ) { struct xaml_tswitch *t = CONTAINING_RECORD( o, struct xaml_tswitch, ctrl.fe.ui.obj ); if (t->header) IInspectable_Release( t->header ); if (t->on_content) IInspectable_Release( t->on_content ); if (t->off_content) IInspectable_Release( t->off_content ); xaml_event_list_destroy( &t->ev_toggled ); }
static const struct xaml_vtable_hooks tsw_hooks = { &xaml_control_hooks, tsw_qi, tsw_destroy };
static HRESULT WINAPI btn_simple_QI( IActivationFactory *i, REFIID r, void **o ) { if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI tswf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_tswitch *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY; xaml_control_init( &t->ctrl, XAML_CLASS_TOGGLE_SWITCH, RuntimeClass_Windows_UI_Xaml_Controls_ToggleSwitch, &tsw_hooks, NULL ); t->IToggleSwitch_iface.lpVtbl = &tsw_vtbl; xaml_event_list_init( &t->ev_toggled ); *o = (IInspectable *)&t->IToggleSwitch_iface; return S_OK; }
static const IActivationFactoryVtbl tswf_vtbl = { btn_simple_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tswf_ActivateInstance };
static IActivationFactory tswf_inst = { &tswf_vtbl };

/* ScrollBar, Thumb, TickBar */
struct xaml_sbar { struct xaml_range_base rb; IScrollBar IScrollBar_iface; Orientation orientation; DOUBLE viewport; ScrollingIndicatorMode ind_mode; struct xaml_event_list ev_scroll; };
DEFINE_XAML_IINSPECTABLE( sbar, IScrollBar, struct xaml_sbar, &impl->rb.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( sbar, IScrollBar, struct xaml_sbar, Orientation, orientation, Orientation )
XAML_DEFINE_VAL_PROP( sbar, IScrollBar, struct xaml_sbar, ViewportSize, viewport, DOUBLE )
XAML_DEFINE_VAL_PROP( sbar, IScrollBar, struct xaml_sbar, IndicatorMode, ind_mode, ScrollingIndicatorMode )
XAML_DEFINE_EVENT_PROP( sbar, IScrollBar, struct xaml_sbar, Scroll, ev_scroll, IScrollEventHandler )
static const IScrollBarVtbl sbar_vtbl = { sbar_QueryInterface, sbar_AddRef, sbar_Release, sbar_GetIids, sbar_GetRuntimeClassName, sbar_GetTrustLevel, sbar_get_Orientation, sbar_put_Orientation, sbar_get_ViewportSize, sbar_put_ViewportSize, sbar_get_IndicatorMode, sbar_put_IndicatorMode, sbar_add_Scroll, sbar_remove_Scroll };
static HRESULT sbar_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_sbar *s = CONTAINING_RECORD( o, struct xaml_sbar, rb.ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IScrollBar )) { *out = &s->IScrollBar_iface; return S_OK; } return E_NOINTERFACE; }
static void sbar_destroy( struct xaml_object *o ) { xaml_event_list_destroy( &CONTAINING_RECORD( o, struct xaml_sbar, rb.ctrl.fe.ui.obj )->ev_scroll ); }
static const struct xaml_vtable_hooks sbar_hooks = { &xaml_range_base_hooks, sbar_qi, sbar_destroy };
struct sbar_factory { IActivationFactory IActivationFactory_iface; IScrollBarStatics IScrollBarStatics_iface; };
static inline struct sbar_factory *sbarf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sbar_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sbarf_QI( IActivationFactory *i, REFIID r, void **o ) { struct sbar_factory *f = sbarf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IScrollBarStatics )) { *o = &f->IScrollBarStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI sbarf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_sbar *s = calloc( 1, sizeof(*s) ); if (!s) return E_OUTOFMEMORY; xaml_range_base_init( &s->rb, XAML_CLASS_SCROLL_BAR, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ScrollBar, &sbar_hooks, NULL ); s->IScrollBar_iface.lpVtbl = &sbar_vtbl; xaml_event_list_init( &s->ev_scroll ); *o = (IInspectable *)&s->IScrollBar_iface; return S_OK; }
static const IActivationFactoryVtbl sbarf_vtbl = { sbarf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sbarf_ActivateInstance };
DEFINE_IINSPECTABLE( sbarf_st, IScrollBarStatics, struct sbar_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( sbarf_st, IScrollBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ScrollBar, Orientation, FALSE )
XAML_DEFINE_DP_GETTER( sbarf_st, IScrollBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ScrollBar, ViewportSize, FALSE )
XAML_DEFINE_DP_GETTER( sbarf_st, IScrollBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ScrollBar, IndicatorMode, FALSE )
static const IScrollBarStaticsVtbl sbarf_st_vtbl = { sbarf_st_QueryInterface, sbarf_st_AddRef, sbarf_st_Release, sbarf_st_GetIids, sbarf_st_GetRuntimeClassName, sbarf_st_GetTrustLevel, sbarf_st_get_OrientationProperty, sbarf_st_get_ViewportSizeProperty, sbarf_st_get_IndicatorModeProperty };
static struct sbar_factory sbarf_inst = { { &sbarf_vtbl }, { &sbarf_st_vtbl } };

struct xaml_thumb { struct xaml_control ctrl; IThumb IThumb_iface; boolean is_dragging; struct xaml_event_list ev_ds, ev_dd, ev_dc; };
DEFINE_XAML_IINSPECTABLE( thumb, IThumb, struct xaml_thumb, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI thumb_get_IsDragging( IThumb *i, boolean *v ) { *v = impl_from_IThumb( i )->is_dragging; return S_OK; }
XAML_DEFINE_EVENT_PROP( thumb, IThumb, struct xaml_thumb, DragStarted, ev_ds, IDragStartedEventHandler )
XAML_DEFINE_EVENT_PROP( thumb, IThumb, struct xaml_thumb, DragDelta, ev_dd, IDragDeltaEventHandler )
XAML_DEFINE_EVENT_PROP( thumb, IThumb, struct xaml_thumb, DragCompleted, ev_dc, IDragCompletedEventHandler )
static HRESULT WINAPI thumb_CancelDrag( IThumb *i ) { impl_from_IThumb( i )->is_dragging = FALSE; return S_OK; }
static const IThumbVtbl thumb_vtbl = { thumb_QueryInterface, thumb_AddRef, thumb_Release, thumb_GetIids, thumb_GetRuntimeClassName, thumb_GetTrustLevel, thumb_get_IsDragging, thumb_add_DragStarted, thumb_remove_DragStarted, thumb_add_DragDelta, thumb_remove_DragDelta, thumb_add_DragCompleted, thumb_remove_DragCompleted, thumb_CancelDrag };
static HRESULT thumb_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_thumb *t = CONTAINING_RECORD( o, struct xaml_thumb, ctrl.fe.ui.obj ); if (IsEqualGUID( r, &IID_IThumb )) { *out = &t->IThumb_iface; return S_OK; } return E_NOINTERFACE; }
static void thumb_destroy( struct xaml_object *o ) { struct xaml_thumb *t = CONTAINING_RECORD( o, struct xaml_thumb, ctrl.fe.ui.obj ); xaml_event_list_destroy( &t->ev_ds ); xaml_event_list_destroy( &t->ev_dd ); xaml_event_list_destroy( &t->ev_dc ); }
static const struct xaml_vtable_hooks thumb_hooks = { &xaml_control_hooks, thumb_qi, thumb_destroy };
struct thumb_factory { IActivationFactory IActivationFactory_iface; IThumbStatics IThumbStatics_iface; };
static inline struct thumb_factory *thumbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct thumb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI thumbf_QI( IActivationFactory *i, REFIID r, void **o ) { struct thumb_factory *f = thumbf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_IThumbStatics )) { *o = &f->IThumbStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI thumbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_thumb *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY; xaml_control_init( &t->ctrl, XAML_CLASS_THUMB, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Thumb, &thumb_hooks, NULL ); t->IThumb_iface.lpVtbl = &thumb_vtbl; xaml_event_list_init( &t->ev_ds ); xaml_event_list_init( &t->ev_dd ); xaml_event_list_init( &t->ev_dc ); *o = (IInspectable *)&t->IThumb_iface; return S_OK; }
static const IActivationFactoryVtbl thumbf_vtbl = { thumbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, thumbf_ActivateInstance };
DEFINE_IINSPECTABLE( thumbf_st, IThumbStatics, struct thumb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( thumbf_st, IThumbStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Thumb, IsDragging, FALSE )
static const IThumbStaticsVtbl thumbf_st_vtbl = { thumbf_st_QueryInterface, thumbf_st_AddRef, thumbf_st_Release, thumbf_st_GetIids, thumbf_st_GetRuntimeClassName, thumbf_st_GetTrustLevel, thumbf_st_get_IsDraggingProperty };
static struct thumb_factory thumbf_inst = { { &thumbf_vtbl }, { &thumbf_st_vtbl } };

struct xaml_tickbar { struct xaml_frameworkelement fe; ITickBar ITickBar_iface; IBrush *fill; };
DEFINE_XAML_IINSPECTABLE( tickb, ITickBar, struct xaml_tickbar, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tickb, ITickBar, struct xaml_tickbar, Fill, fill, IBrush )
static const ITickBarVtbl tickb_vtbl = { tickb_QueryInterface, tickb_AddRef, tickb_Release, tickb_GetIids, tickb_GetRuntimeClassName, tickb_GetTrustLevel, tickb_get_Fill, tickb_put_Fill };
static HRESULT tickb_qi( struct xaml_object *o, REFIID r, void **out ) { struct xaml_tickbar *t = CONTAINING_RECORD( o, struct xaml_tickbar, fe.ui.obj ); if (IsEqualGUID( r, &IID_ITickBar )) { *out = &t->ITickBar_iface; return S_OK; } return E_NOINTERFACE; }
static void tickb_destroy( struct xaml_object *o ) { struct xaml_tickbar *t = CONTAINING_RECORD( o, struct xaml_tickbar, fe.ui.obj ); if (t->fill) IBrush_Release( t->fill ); }
static const struct xaml_vtable_hooks tickb_hooks = { &xaml_frameworkelement_hooks, tickb_qi, tickb_destroy };
struct tickb_factory { IActivationFactory IActivationFactory_iface; ITickBarStatics ITickBarStatics_iface; };
static inline struct tickb_factory *tickbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tickb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tickbf_QI( IActivationFactory *i, REFIID r, void **o ) { struct tickb_factory *f = tickbf_from( i ); if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; } if (IsEqualGUID( r, &IID_ITickBarStatics )) { *o = &f->ITickBarStatics_iface; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI tickbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_tickbar *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY; xaml_frameworkelement_init( &t->fe, XAML_CLASS_TICK_BAR, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_TickBar, &tickb_hooks, NULL ); t->ITickBar_iface.lpVtbl = &tickb_vtbl; *o = (IInspectable *)&t->ITickBar_iface; return S_OK; }
static const IActivationFactoryVtbl tickbf_vtbl = { tickbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tickbf_ActivateInstance };
DEFINE_IINSPECTABLE( tickbf_st, ITickBarStatics, struct tickb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tickbf_st, ITickBarStatics, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_TickBar, Fill, FALSE )
static const ITickBarStaticsVtbl tickbf_st_vtbl = { tickbf_st_QueryInterface, tickbf_st_AddRef, tickbf_st_Release, tickbf_st_GetIids, tickbf_st_GetRuntimeClassName, tickbf_st_GetTrustLevel, tickbf_st_get_FillProperty };
static struct tickb_factory tickbf_inst = { { &tickbf_vtbl }, { &tickbf_st_vtbl } };

/* ============================================================================
 * Buttons & Range Controls Activation Factory Dispatcher
 * ============================================================================ */
HRESULT xaml_buttons_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    TRACE( "class %s\n", debugstr_w( class_name ) );

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ButtonBase ))        af = &bbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Button ))                  af = &btnf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ToggleButton )) af = &tbtnf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_CheckBox ))                af = &chkf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_RadioButton ))             af = &rbtnf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_HyperlinkButton ))         af = &hlbtnf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RepeatButton )) af = &repbtnf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_AppBarButton ))            af = &abbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_AppBarToggleButton ))      af = &abtbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_AppBarSeparator ))         af = &absepf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_RangeBase ))    af = &rbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Slider ))                  af = &sldf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ProgressBar ))             af = &pbarf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ProgressRing ))            af = &pringf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_ToggleSwitch ))            af = &tswf_inst;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_ScrollBar ))    af = &sbarf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Thumb ))        af = &thumbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_TickBar ))      af = &tickbf_inst.IActivationFactory_iface;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}
