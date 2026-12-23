/* WinRT Windows.UI.Xaml Controls & Panels Internal Header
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

#ifndef __WINE_WINDOWS_UI_XAML_CONTROLS_PRIVATE_H
#define __WINE_WINDOWS_UI_XAML_CONTROLS_PRIVATE_H

#include "private.h"

/* ============================================================================
 * Controls Subsystem Class IDs (starting at XAML_CLASS_CONTROLS_BASE = 0x0100)
 * ============================================================================ */
#define XAML_CTRL_CID(n) ((enum xaml_class_id)(XAML_CLASS_CONTROLS_BASE + (n)))

#define XAML_CLASS_PANEL                     XAML_CTRL_CID(0)
#define XAML_CLASS_GRID                      XAML_CTRL_CID(1)
#define XAML_CLASS_ROW_DEFINITION            XAML_CTRL_CID(2)
#define XAML_CLASS_COLUMN_DEFINITION         XAML_CTRL_CID(3)
#define XAML_CLASS_STACK_PANEL               XAML_CTRL_CID(4)
#define XAML_CLASS_CANVAS                    XAML_CTRL_CID(5)
#define XAML_CLASS_RELATIVE_PANEL            XAML_CTRL_CID(6)
#define XAML_CLASS_BORDER                    XAML_CTRL_CID(7)
#define XAML_CLASS_VIEWBOX                   XAML_CTRL_CID(8)
#define XAML_CLASS_CONTENT_PRESENTER         XAML_CTRL_CID(9)
#define XAML_CLASS_ITEMS_PRESENTER           XAML_CTRL_CID(10)
#define XAML_CLASS_SCROLL_VIEWER             XAML_CTRL_CID(11)
#define XAML_CLASS_SCROLL_CONTENT_PRESENTER  XAML_CTRL_CID(12)
#define XAML_CLASS_ITEMS_STACK_PANEL         XAML_CTRL_CID(13)
#define XAML_CLASS_ITEMS_WRAP_GRID           XAML_CTRL_CID(14)
#define XAML_CLASS_VIRTUALIZING_STACK_PANEL  XAML_CTRL_CID(15)
#define XAML_CLASS_SWAP_CHAIN_BACKGROUND_PANEL XAML_CTRL_CID(16)

#define XAML_CLASS_CONTROL                   XAML_CTRL_CID(20)
#define XAML_CLASS_CONTENT_CONTROL           XAML_CTRL_CID(21)
#define XAML_CLASS_USER_CONTROL              XAML_CTRL_CID(22)
#define XAML_CLASS_PAGE                      XAML_CTRL_CID(23)
#define XAML_CLASS_FRAME                     XAML_CTRL_CID(24)
#define XAML_CLASS_PAGE_STACK_ENTRY          XAML_CTRL_CID(25)
#define XAML_CLASS_SPLIT_VIEW                XAML_CTRL_CID(26)
#define XAML_CLASS_APP_BAR                   XAML_CTRL_CID(27)
#define XAML_CLASS_COMMAND_BAR               XAML_CTRL_CID(28)
#define XAML_CLASS_IMAGE                     XAML_CTRL_CID(29)
#define XAML_CLASS_ICON_ELEMENT              XAML_CTRL_CID(30)
#define XAML_CLASS_FONT_ICON                 XAML_CTRL_CID(31)
#define XAML_CLASS_SYMBOL_ICON               XAML_CTRL_CID(32)
#define XAML_CLASS_PATH_ICON                 XAML_CTRL_CID(33)
#define XAML_CLASS_BITMAP_ICON               XAML_CTRL_CID(34)
#define XAML_CLASS_ICON_SOURCE               XAML_CTRL_CID(35)
#define XAML_CLASS_FONT_ICON_SOURCE          XAML_CTRL_CID(36)
#define XAML_CLASS_SYMBOL_ICON_SOURCE        XAML_CTRL_CID(37)
#define XAML_CLASS_PATH_ICON_SOURCE          XAML_CTRL_CID(38)
#define XAML_CLASS_BITMAP_ICON_SOURCE        XAML_CTRL_CID(39)
#define XAML_CLASS_WEB_VIEW                  XAML_CTRL_CID(40)
#define XAML_CLASS_ITEMS_PANEL_TEMPLATE      XAML_CTRL_CID(41)

#define XAML_CLASS_ITEMS_CONTROL             XAML_CTRL_CID(50)
#define XAML_CLASS_SELECTOR                  XAML_CTRL_CID(51)
#define XAML_CLASS_SELECTOR_ITEM             XAML_CTRL_CID(52)
#define XAML_CLASS_LIST_VIEW_BASE            XAML_CTRL_CID(53)
#define XAML_CLASS_LIST_VIEW                 XAML_CTRL_CID(54)
#define XAML_CLASS_GRID_VIEW                 XAML_CTRL_CID(55)
#define XAML_CLASS_LIST_VIEW_ITEM            XAML_CTRL_CID(56)
#define XAML_CLASS_GRID_VIEW_ITEM            XAML_CTRL_CID(57)
#define XAML_CLASS_LIST_VIEW_ITEM_PRESENTER  XAML_CTRL_CID(58)
#define XAML_CLASS_COMBO_BOX                 XAML_CTRL_CID(59)
#define XAML_CLASS_COMBO_BOX_ITEM            XAML_CTRL_CID(60)
#define XAML_CLASS_LIST_BOX                  XAML_CTRL_CID(61)
#define XAML_CLASS_LIST_BOX_ITEM             XAML_CTRL_CID(62)
#define XAML_CLASS_CONTENT_DIALOG            XAML_CTRL_CID(63)
#define XAML_CLASS_GROUP_STYLE               XAML_CTRL_CID(64)

#define XAML_CLASS_TEXT_BLOCK                XAML_CTRL_CID(70)
#define XAML_CLASS_RICH_TEXT_BLOCK           XAML_CTRL_CID(71)
#define XAML_CLASS_RICH_TEXT_BLOCK_OVERFLOW  XAML_CTRL_CID(72)
#define XAML_CLASS_TEXT_BOX                  XAML_CTRL_CID(73)
#define XAML_CLASS_PASSWORD_BOX              XAML_CTRL_CID(74)
#define XAML_CLASS_AUTO_SUGGEST_BOX          XAML_CTRL_CID(75)
#define XAML_CLASS_RICH_EDIT_BOX             XAML_CTRL_CID(76)

#define XAML_CLASS_BUTTON_BASE               XAML_CTRL_CID(80)
#define XAML_CLASS_BUTTON                    XAML_CTRL_CID(81)
#define XAML_CLASS_TOGGLE_BUTTON             XAML_CTRL_CID(82)
#define XAML_CLASS_CHECK_BOX                 XAML_CTRL_CID(83)
#define XAML_CLASS_RADIO_BUTTON              XAML_CTRL_CID(84)
#define XAML_CLASS_HYPERLINK_BUTTON          XAML_CTRL_CID(85)
#define XAML_CLASS_REPEAT_BUTTON             XAML_CTRL_CID(86)
#define XAML_CLASS_APP_BAR_BUTTON            XAML_CTRL_CID(87)
#define XAML_CLASS_APP_BAR_TOGGLE_BUTTON     XAML_CTRL_CID(88)
#define XAML_CLASS_APP_BAR_SEPARATOR         XAML_CTRL_CID(89)
#define XAML_CLASS_RANGE_BASE                XAML_CTRL_CID(90)
#define XAML_CLASS_SLIDER                    XAML_CTRL_CID(91)
#define XAML_CLASS_PROGRESS_BAR              XAML_CTRL_CID(92)
#define XAML_CLASS_PROGRESS_RING             XAML_CTRL_CID(93)
#define XAML_CLASS_TOGGLE_SWITCH             XAML_CTRL_CID(94)
#define XAML_CLASS_SCROLL_BAR                XAML_CTRL_CID(95)
#define XAML_CLASS_THUMB                     XAML_CTRL_CID(96)
#define XAML_CLASS_TICK_BAR                  XAML_CTRL_CID(97)

#define XAML_CLASS_POPUP                     XAML_CTRL_CID(100)
#define XAML_CLASS_FLYOUT_BASE               XAML_CTRL_CID(101)
#define XAML_CLASS_FLYOUT                    XAML_CTRL_CID(102)
#define XAML_CLASS_FLYOUT_PRESENTER          XAML_CTRL_CID(103)
#define XAML_CLASS_MENU_FLYOUT               XAML_CTRL_CID(104)
#define XAML_CLASS_MENU_FLYOUT_ITEM_BASE     XAML_CTRL_CID(105)
#define XAML_CLASS_MENU_FLYOUT_ITEM          XAML_CTRL_CID(106)
#define XAML_CLASS_MENU_FLYOUT_SUB_ITEM      XAML_CTRL_CID(107)
#define XAML_CLASS_MENU_FLYOUT_SEPARATOR     XAML_CTRL_CID(108)
#define XAML_CLASS_TOGGLE_MENU_FLYOUT_ITEM   XAML_CTRL_CID(109)
#define XAML_CLASS_TOOL_TIP                  XAML_CTRL_CID(110)
#define XAML_CLASS_TOOL_TIP_AUTOMATION_PEER  XAML_CTRL_CID(111)

/* ============================================================================
 * Public Controls Subsystem Initialization & Factory Entry Points
 * ============================================================================ */
void xaml_controls_init( void );
HRESULT xaml_controls_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

/* Per-file activation factory dispatchers */
HRESULT xaml_inline_collection_create_owned( struct xaml_uielement *owner, IVector_Inline **out );
void xaml_inline_collection_set_owner( IVector_Inline *col, struct xaml_uielement *owner );
HRESULT xaml_block_collection_create_owned( struct xaml_uielement *owner, IVector_Block **out );
void xaml_block_collection_set_owner( IVector_Block *col, struct xaml_uielement *owner );
HRESULT xaml_panels_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_core_controls_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_items_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_text_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_buttons_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_flyout_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

/* ============================================================================
 * Shared Helpers (DP registry, attached properties, boxing, strings, events)
 * ============================================================================ */
struct xaml_dp *xaml_ctrl_find_or_register_dp( const WCHAR *owner, const WCHAR *name,
                                               IInspectable *default_val, BOOL is_attached );
HRESULT xaml_ctrl_return_dp( const WCHAR *owner, const WCHAR *name, BOOL is_attached,
                             IDependencyProperty **out );
HRESULT xaml_ctrl_get_attached_int32( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                      INT32 def_val, INT32 *out );
HRESULT xaml_ctrl_set_attached_int32( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                      INT32 val );
HRESULT xaml_ctrl_get_attached_double( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                       DOUBLE def_val, DOUBLE *out );
HRESULT xaml_ctrl_set_attached_double( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                       DOUBLE val );
HRESULT xaml_ctrl_get_attached_bool( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                     boolean def_val, boolean *out );
HRESULT xaml_ctrl_set_attached_bool( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                     boolean val );
HRESULT xaml_ctrl_get_attached_obj( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                    IInspectable **out );
HRESULT xaml_ctrl_set_attached_obj( IInspectable *target, const WCHAR *owner, const WCHAR *name,
                                    IInspectable *val );

HRESULT xaml_ctrl_create_ref_boolean( boolean val, IReference_boolean **out );
HRESULT xaml_ctrl_create_routed_event_args( IInspectable *source, IRoutedEventArgs **out );
HRESULT xaml_ctrl_create_exception_routed_event_args( IInspectable *source, const WCHAR *error_msg,
                                                      IExceptionRoutedEventArgs **out );
void xaml_ctrl_fire_routed_event( struct xaml_event_list *ev, IInspectable *sender );
void xaml_ctrl_fire_exception_routed_event( struct xaml_event_list *ev, IInspectable *sender, const WCHAR *error_msg );
void xaml_ctrl_fire_event_handler( struct xaml_event_list *ev, IInspectable *sender, IInspectable *args );

/* Shared unboxing / type-conversion helpers (controls.c) */
HRESULT xaml_unbox_uri( IInspectable *val, IUriRuntimeClass **out );
HRESULT xaml_unbox_image_source( IInspectable *val, IImageSource **out );
HRESULT xaml_unbox_font_family( IInspectable *val, IFontFamily **out );
HRESULT xaml_unbox_font_weight( IInspectable *val, FontWeight *out );
HRESULT xaml_unbox_font_style( IInspectable *val, FontStyle *out );
HRESULT xaml_unbox_stretch( IInspectable *val, Stretch *out );

/* ImageSource helpers implemented in brushes.c */
typedef void (*xaml_image_notify_fn)( void *ctx, BOOL succeeded );
HRESULT xaml_image_source_subscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx );
void xaml_image_source_unsubscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx );
BOOL xaml_image_source_get_dimensions( IImageSource *src, UINT32 *out_w, UINT32 *out_h );
void xaml_image_source_ensure_loaded( IImageSource *src );
HRESULT xaml_media_create_font_family( HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out );

static inline void xaml_replace_hstring( HSTRING *dst, HSTRING src )
{
    if (*dst) WindowsDeleteString( *dst );
    *dst = NULL;
    if (src) WindowsDuplicateString( src, dst );
}

static inline void xaml_replace_iface( void **dst, void *src )
{
    if (*dst) IUnknown_Release( (IUnknown *)*dst );
    *dst = src;
    if (src) IUnknown_AddRef( (IUnknown *)src );
}

static inline HRESULT xaml_return_hstring( HSTRING src, HSTRING *out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (src) return WindowsDuplicateString( src, out );
    return S_OK;
}

static inline HRESULT xaml_return_iface( void *src, void **out )
{
    if (!out) return E_POINTER;
    *out = src;
    if (src) IUnknown_AddRef( (IUnknown *)src );
    return S_OK;
}

/* Static singleton factory IInspectable boilerplate */
static inline ULONG WINAPI xaml_static_factory_AddRef( IActivationFactory *iface ) { return 2; }
static inline ULONG WINAPI xaml_static_factory_Release( IActivationFactory *iface ) { return 1; }
static inline HRESULT WINAPI xaml_static_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return S_OK;
}
static inline HRESULT WINAPI xaml_static_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return E_NOTIMPL;
}
static inline HRESULT WINAPI xaml_static_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static inline HRESULT WINAPI xaml_static_factory_ActivateInstance_notimpl( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

#define XAML_WIDEN3(x) L##x
#define XAML_WIDEN2(x) XAML_WIDEN3(x)
#define XAML_WIDEN_IDENT(x) XAML_WIDEN2(#x)

/* Helper macro for static DependencyProperty getter methods */
#define XAML_DEFINE_DP_GETTER( pfx, iface_t, owner_w, prop, is_att ) \
    static HRESULT WINAPI pfx##_get_##prop##Property( iface_t *iface, IDependencyProperty **retval ) \
    { return xaml_ctrl_return_dp( owner_w, XAML_WIDEN_IDENT(prop), is_att, retval ); }

/* Helper macros for value/interface/HSTRING property getters and setters */
#define XAML_DEFINE_VAL_PROP( pfx, iface_t, impl_t, prop, field, val_t ) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *iface, val_t *retval ) \
    { if (!retval) return E_POINTER; *retval = impl_from_##iface_t( iface )->field; return S_OK; } \
    static HRESULT WINAPI pfx##_put_##prop( iface_t *iface, val_t value ) \
    { impl_from_##iface_t( iface )->field = value; return S_OK; }

#define XAML_DEFINE_IFACE_PROP( pfx, iface_t, impl_t, prop, field, val_t ) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *iface, val_t **retval ) \
    { return xaml_return_iface( impl_from_##iface_t( iface )->field, (void **)retval ); } \
    static HRESULT WINAPI pfx##_put_##prop( iface_t *iface, val_t *value ) \
    { xaml_replace_iface( (void **)&impl_from_##iface_t( iface )->field, value ); return S_OK; }

#define XAML_DEFINE_HSTR_PROP( pfx, iface_t, impl_t, prop, field ) \
    static HRESULT WINAPI pfx##_get_##prop( iface_t *iface, HSTRING *retval ) \
    { return xaml_return_hstring( impl_from_##iface_t( iface )->field, retval ); } \
    static HRESULT WINAPI pfx##_put_##prop( iface_t *iface, HSTRING value ) \
    { xaml_replace_hstring( &impl_from_##iface_t( iface )->field, value ); return S_OK; }

#define XAML_DEFINE_EVENT_PROP( pfx, iface_t, impl_t, ev_name, field, handler_t ) \
    static HRESULT WINAPI pfx##_add_##ev_name( iface_t *iface, handler_t *handler, EventRegistrationToken *retval ) \
    { return xaml_event_list_add( &impl_from_##iface_t( iface )->field, (IUnknown *)handler, retval ); } \
    static HRESULT WINAPI pfx##_remove_##ev_name( iface_t *iface, EventRegistrationToken token ) \
    { return xaml_event_list_remove( &impl_from_##iface_t( iface )->field, token ); }

#define XAML_DEFINE_NOOP_EVENT( pfx, iface_t, ev_name, handler_t ) \
    static HRESULT WINAPI pfx##_add_##ev_name( iface_t *iface, handler_t *handler, EventRegistrationToken *retval ) \
    { if (!retval) return E_POINTER; retval->value = 1; return S_OK; } \
    static HRESULT WINAPI pfx##_remove_##ev_name( iface_t *iface, EventRegistrationToken token ) \
    { return S_OK; }

/* ============================================================================
 * Shared Base Control Structs (Embeddable Across Controls Source Files)
 * ============================================================================ */

/* Forward declarations for collections */
struct xaml_uielement_collection;
struct xaml_item_collection;
struct xaml_row_def_collection;
struct xaml_col_def_collection;

HRESULT xaml_uielement_collection_create( struct xaml_uielement *owner, IVector_UIElement **out );
HRESULT xaml_item_collection_create( IObservableVector_IInspectable **out );
HRESULT xaml_row_def_collection_create( struct xaml_uielement *owner, IVector_RowDefinition **out );
HRESULT xaml_col_def_collection_create( struct xaml_uielement *owner, IVector_ColumnDefinition **out );

/* --- Panel (panels.c) --- */
struct xaml_panel
{
    struct xaml_frameworkelement fe;
    IPanel IPanel_iface;
    IPanel2 IPanel2_iface;
    IVector_UIElement *children;
    IBrush *background;
    boolean is_items_host;
    IVector_Transition *children_transitions;
    IBrushTransition *background_transition;
};
extern const struct xaml_vtable_hooks xaml_panel_hooks;
void xaml_panel_init( struct xaml_panel *p, enum xaml_class_id class_id,
                      const WCHAR *runtime_class_name,
                      const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- ContentPresenter (panels.c) --- */
struct xaml_content_presenter
{
    struct xaml_frameworkelement fe;
    IContentPresenter IContentPresenter_iface;
    IContentPresenter2 IContentPresenter2_iface;
    IContentPresenter3 IContentPresenter3_iface;
    IContentPresenter4 IContentPresenter4_iface;
    IContentPresenter5 IContentPresenter5_iface;
    IContentPresenterOverrides IContentPresenterOverrides_iface;

    IInspectable *content;
    IDataTemplate *content_template;
    IDataTemplateSelector *content_template_selector;
    IVector_Transition *content_transitions;
    IFontFamily *font_family;
    DOUBLE font_size;
    FontWeight font_weight;
    FontStyle font_style;
    FontStretch font_stretch;
    INT32 character_spacing;
    IBrush *foreground;
    IBrush *background;
    IBrush *border_brush;
    Thickness border_thickness;
    CornerRadius corner_radius;
    Thickness padding;
    TextWrapping text_wrapping;
    TextLineBounds text_line_bounds;
    OpticalMarginAlignment optical_margin_alignment;
    LineStackingStrategy line_stacking_strategy;
    DOUBLE line_height;
    INT32 max_lines;
    boolean is_text_scale_factor_enabled;
    HorizontalAlignment horizontal_content_alignment;
    VerticalAlignment vertical_content_alignment;
    BackgroundSizing background_sizing;
    IBrushTransition *background_transition;
    struct xaml_uielement *content_ui; /* weak ref if content is UIElement */
};
extern const struct xaml_vtable_hooks xaml_content_presenter_hooks;
void xaml_content_presenter_init( struct xaml_content_presenter *cp, enum xaml_class_id class_id,
                                  const WCHAR *runtime_class_name,
                                  const struct xaml_vtable_hooks *hooks, IInspectable *outer );
void xaml_content_presenter_set_content_internal( struct xaml_content_presenter *cp, IInspectable *val );

/* --- Control (controls.c) --- */
struct xaml_control
{
    struct xaml_frameworkelement fe;
    IControl IControl_iface;
    IControl2 IControl2_iface;
    IControl3 IControl3_iface;
    IControl4 IControl4_iface;
    IControl5 IControl5_iface;
    IControl7 IControl7_iface;
    IControlOverrides IControlOverrides_iface;
    IControlOverrides6 IControlOverrides6_iface;
    IControlProtected IControlProtected_iface;

    IFontFamily *font_family;
    DOUBLE font_size;
    FontStretch font_stretch;
    FontStyle font_style;
    FontWeight font_weight;
    INT32 character_spacing;
    IBrush *background;
    IBrush *foreground;
    IBrush *border_brush;
    Thickness border_thickness;
    Thickness padding;
    CornerRadius corner_radius;
    HorizontalAlignment horizontal_content_alignment;
    VerticalAlignment vertical_content_alignment;
    boolean is_enabled;
    boolean is_tab_stop;
    INT32 tab_index;
    KeyboardNavigationMode tab_navigation;
    FocusState focus_state;
    IControlTemplate *template_obj;
    struct xaml_uielement *template_root; /* weak: held in visual children */
    IInspectable *default_style_key;
    boolean is_text_scale_factor_enabled;
    boolean use_system_focus_visuals;
    boolean is_focus_engagement_enabled;
    boolean is_focus_engaged;
    boolean is_template_focus_target;
    ElementSoundMode element_sound_mode;
    IUriRuntimeClass *default_style_resource_uri;
    RequiresPointer requires_pointer;
    XYFocusNavigationStrategy xy_focus_up_nav;
    XYFocusNavigationStrategy xy_focus_down_nav;
    XYFocusNavigationStrategy xy_focus_left_nav;
    XYFocusNavigationStrategy xy_focus_right_nav;
    IDependencyObject *xy_focus_left;
    IDependencyObject *xy_focus_right;
    IDependencyObject *xy_focus_up;
    IDependencyObject *xy_focus_down;
    BackgroundSizing background_sizing;
    boolean template_applied;

    struct xaml_event_list ev_is_enabled_changed;
    struct xaml_event_list ev_focus_engaged;
    struct xaml_event_list ev_focus_disengaged;
    struct xaml_event_list ev_character_received;
};
extern const struct xaml_vtable_hooks xaml_control_hooks;
void xaml_control_init( struct xaml_control *ctrl, enum xaml_class_id class_id,
                        const WCHAR *runtime_class_name,
                        const struct xaml_vtable_hooks *hooks, IInspectable *outer );
HRESULT xaml_control_apply_template( struct xaml_control *ctrl, boolean *applied );

/* --- ContentControl (controls.c) --- */
struct xaml_content_control
{
    struct xaml_control ctrl;
    IContentControl IContentControl_iface;
    IContentControl2 IContentControl2_iface;
    IContentControlOverrides IContentControlOverrides_iface;

    IInspectable *content;
    IDataTemplate *content_template;
    IDataTemplateSelector *content_template_selector;
    IVector_Transition *content_transitions;
    IUIElement *content_template_root;
    struct xaml_uielement *content_ui; /* weak */
};
extern const struct xaml_vtable_hooks xaml_content_control_hooks;
void xaml_content_control_init( struct xaml_content_control *cc, enum xaml_class_id class_id,
                                const WCHAR *runtime_class_name,
                                const struct xaml_vtable_hooks *hooks, IInspectable *outer );
void xaml_content_control_set_content( struct xaml_content_control *cc, IInspectable *val );

/* --- UserControl (controls.c) --- */
struct xaml_user_control
{
    struct xaml_control ctrl;
    IUserControl IUserControl_iface;
    IUIElement *content;
};
extern const struct xaml_vtable_hooks xaml_user_control_hooks;
void xaml_user_control_init( struct xaml_user_control *uc, enum xaml_class_id class_id,
                             const WCHAR *runtime_class_name,
                             const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- AppBar (controls.c) --- */
struct xaml_app_bar
{
    struct xaml_content_control cc;
    IAppBar IAppBar_iface;
    boolean is_open;
    boolean is_sticky;
    struct xaml_event_list ev_opened;
    struct xaml_event_list ev_closed;
    struct xaml_event_list ev_opening;
    struct xaml_event_list ev_closing;
};
extern const struct xaml_vtable_hooks xaml_app_bar_hooks;
void xaml_app_bar_init( struct xaml_app_bar *ab, enum xaml_class_id class_id,
                        const WCHAR *runtime_class_name,
                        const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- IconElement & IconSource (controls.c) --- */
struct xaml_icon_element
{
    struct xaml_frameworkelement fe;
    IIconElement IIconElement_iface;
    IBrush *foreground;
};
extern const struct xaml_vtable_hooks xaml_icon_element_hooks;
void xaml_icon_element_init( struct xaml_icon_element *ie, enum xaml_class_id class_id,
                             const WCHAR *runtime_class_name,
                             const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_icon_source
{
    struct xaml_object obj;
    IIconSource IIconSource_iface;
    IBrush *foreground;
};
extern const struct xaml_vtable_hooks xaml_icon_source_hooks;
void xaml_icon_source_init( struct xaml_icon_source *isrc, enum xaml_class_id class_id,
                            const WCHAR *runtime_class_name,
                            const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- ItemsControl, Selector, SelectorItem, ListViewBase (items.c) --- */
struct xaml_items_control
{
    struct xaml_control ctrl;
    IItemsControl IItemsControl_iface;
    IItemsControl2 IItemsControl2_iface;
    IItemsControl3 IItemsControl3_iface;
    IItemsControlOverrides IItemsControlOverrides_iface;

    IObservableVector_IInspectable *items;
    IInspectable *items_source;
    IDataTemplate *item_template;
    IDataTemplateSelector *item_template_selector;
    IItemsPanelTemplate *items_panel;
    IStyle *item_container_style;
    IStyleSelector *item_container_style_selector;
    IVector_Transition *item_container_transitions;
    HSTRING display_member_path;
    boolean is_grouping;
    IPanel *items_panel_root;
    BOOL items_dirty;
    struct xaml_items_obs_listener *obs_listener;
};
extern const struct xaml_vtable_hooks xaml_items_control_hooks;
void xaml_items_control_init( struct xaml_items_control *ic, enum xaml_class_id class_id,
                              const WCHAR *runtime_class_name,
                              const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_selector
{
    struct xaml_items_control ic;
    ISelector ISelector_iface;
    INT32 selected_index;
    IInspectable *selected_item;
    IInspectable *selected_value;
    HSTRING selected_value_path;
    IReference_boolean *is_synchronized_with_current_item;
    struct xaml_event_list ev_selection_changed;
};
extern const struct xaml_vtable_hooks xaml_selector_hooks;
void xaml_selector_init( struct xaml_selector *sel, enum xaml_class_id class_id,
                         const WCHAR *runtime_class_name,
                         const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_selector_item
{
    struct xaml_content_control cc;
    ISelectorItem ISelectorItem_iface;
    boolean is_selected;
};
extern const struct xaml_vtable_hooks xaml_selector_item_hooks;
void xaml_selector_item_init( struct xaml_selector_item *si, enum xaml_class_id class_id,
                              const WCHAR *runtime_class_name,
                              const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_list_view_base
{
    struct xaml_selector sel;
    IListViewBase IListViewBase_iface;
    IListViewBase2 IListViewBase2_iface;
    IListViewBase3 IListViewBase3_iface;
    IListViewBase4 IListViewBase4_iface;
    IListViewBase5 IListViewBase5_iface;
    IListViewBase6 IListViewBase6_iface;

    ListViewSelectionMode selection_mode;
    boolean is_swipe_enabled;
    boolean can_drag_items;
    boolean can_reorder_items;
    boolean is_item_click_enabled;
    DOUBLE data_fetch_size;
    DOUBLE incremental_loading_threshold;
    IncrementalLoadingTrigger incremental_loading_trigger;
    IInspectable *header;
    IDataTemplate *header_template;
    IVector_Transition *header_transitions;
    IInspectable *footer;
    IDataTemplate *footer_template;
    IVector_Transition *footer_transitions;
    boolean shows_scrolling_placeholders;
    ListViewReorderMode reorder_mode;
    boolean is_multi_select_check_box_enabled;
    boolean single_selection_follows_focus;
    IVector_IInspectable *selected_items;
    struct xaml_event_list ev_item_click;
    struct xaml_event_list ev_drag_items_starting;
    struct xaml_event_list ev_container_content_changing;
    struct xaml_event_list ev_choosing_item_container;
    struct xaml_event_list ev_choosing_group_header_container;
    struct xaml_event_list ev_drag_items_completed;
};
extern const struct xaml_vtable_hooks xaml_list_view_base_hooks;
void xaml_list_view_base_init( struct xaml_list_view_base *lvb, enum xaml_class_id class_id,
                               const WCHAR *runtime_class_name,
                               const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- ButtonBase, Button, ToggleButton, RangeBase (buttons.c) --- */
struct xaml_button_base
{
    struct xaml_content_control cc;
    IButtonBase IButtonBase_iface;
    ClickMode click_mode;
    boolean is_pointer_over;
    boolean is_pressed;
    ICommand *command;
    IInspectable *command_parameter;
    struct xaml_event_list ev_click;
};
extern const struct xaml_vtable_hooks xaml_button_base_hooks;
void xaml_button_base_init( struct xaml_button_base *bb, enum xaml_class_id class_id,
                            const WCHAR *runtime_class_name,
                            const struct xaml_vtable_hooks *hooks, IInspectable *outer );
void xaml_button_base_raise_click( struct xaml_button_base *bb );

struct xaml_button
{
    struct xaml_button_base bb;
    IButton IButton_iface;
    IButtonWithFlyout IButtonWithFlyout_iface;
    IFlyoutBase *flyout;
};
extern const struct xaml_vtable_hooks xaml_button_hooks;
void xaml_button_init( struct xaml_button *btn, enum xaml_class_id class_id,
                       const WCHAR *runtime_class_name,
                       const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_toggle_button
{
    struct xaml_button_base bb;
    IToggleButton IToggleButton_iface;
    IToggleButtonOverrides IToggleButtonOverrides_iface;
    IReference_boolean *is_checked;
    boolean is_three_state;
    struct xaml_event_list ev_checked;
    struct xaml_event_list ev_unchecked;
    struct xaml_event_list ev_indeterminate;
};
extern const struct xaml_vtable_hooks xaml_toggle_button_hooks;
void xaml_toggle_button_init( struct xaml_toggle_button *tb, enum xaml_class_id class_id,
                              const WCHAR *runtime_class_name,
                              const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_range_base
{
    struct xaml_control ctrl;
    IRangeBase IRangeBase_iface;
    IRangeBaseOverrides IRangeBaseOverrides_iface;
    DOUBLE minimum;
    DOUBLE maximum;
    DOUBLE small_change;
    DOUBLE large_change;
    DOUBLE value;
    struct xaml_event_list ev_value_changed;
};
extern const struct xaml_vtable_hooks xaml_range_base_hooks;
void xaml_range_base_init( struct xaml_range_base *rb, enum xaml_class_id class_id,
                           const WCHAR *runtime_class_name,
                           const struct xaml_vtable_hooks *hooks, IInspectable *outer );

/* --- FlyoutBase, MenuFlyoutItemBase, MenuFlyoutItem (flyout.c) --- */
struct xaml_flyout_base
{
    struct xaml_object obj;
    IFlyoutBase IFlyoutBase_iface;
    IFlyoutBase2 IFlyoutBase2_iface;
    IFlyoutBase3 IFlyoutBase3_iface;
    IFlyoutBase4 IFlyoutBase4_iface;
    IFlyoutBase5 IFlyoutBase5_iface;
    IFlyoutBase6 IFlyoutBase6_iface;
    IFlyoutBaseOverrides IFlyoutBaseOverrides_iface;
    IFlyoutBaseOverrides4 IFlyoutBaseOverrides4_iface;

    FlyoutPlacementMode placement;
    IFrameworkElement *target;
    boolean allow_focus_on_interaction;
    LightDismissOverlayMode light_dismiss_overlay_mode;
    boolean allow_focus_when_disabled;
    ElementSoundMode element_sound_mode;
    boolean are_open_close_animations_enabled;
    boolean should_constrain_to_root_bounds;
    boolean is_open;
    FlyoutShowMode show_mode;
    IDependencyObject *overlay_input_pass_through;
    IStyle *flyout_presenter_style;
    struct xaml_event_list ev_opened;
    struct xaml_event_list ev_closed;
    struct xaml_event_list ev_opening;
    struct xaml_event_list ev_closing;
};
extern const struct xaml_vtable_hooks xaml_flyout_base_hooks;
void xaml_flyout_base_init( struct xaml_flyout_base *fb, enum xaml_class_id class_id,
                            const WCHAR *runtime_class_name,
                            const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_menu_flyout_item_base
{
    struct xaml_control ctrl;
    IMenuFlyoutItemBase IMenuFlyoutItemBase_iface;
};
extern const struct xaml_vtable_hooks xaml_menu_flyout_item_base_hooks;
void xaml_menu_flyout_item_base_init( struct xaml_menu_flyout_item_base *mib, enum xaml_class_id class_id,
                                      const WCHAR *runtime_class_name,
                                      const struct xaml_vtable_hooks *hooks, IInspectable *outer );

struct xaml_menu_flyout_item
{
    struct xaml_menu_flyout_item_base base;
    IMenuFlyoutItem IMenuFlyoutItem_iface;
    IMenuFlyoutItem2 IMenuFlyoutItem2_iface;
    IMenuFlyoutItem3 IMenuFlyoutItem3_iface;
    HSTRING text;
    HSTRING kb_accel_text;
    IIconElement *icon;
    ICommand *command;
    IInspectable *command_parameter;
    struct xaml_event_list ev_click;
};
extern const struct xaml_vtable_hooks xaml_menu_flyout_item_hooks;
void xaml_menu_flyout_item_init( struct xaml_menu_flyout_item *mi, enum xaml_class_id class_id,
                                 const WCHAR *runtime_class_name,
                                 const struct xaml_vtable_hooks *hooks, IInspectable *outer );

#endif /* __WINE_WINDOWS_UI_XAML_CONTROLS_PRIVATE_H */
