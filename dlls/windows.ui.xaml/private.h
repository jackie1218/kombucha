/* WinRT Windows.UI.Xaml Core Runtime Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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

#ifndef __WINE_WINDOWS_UI_XAML_PRIVATE_H
#define __WINE_WINDOWS_UI_XAML_PRIVATE_H

#include <stdarg.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "weakreference.h"

#include "wine/debug.h"
#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_ApplicationModel_Resources_Core
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Text
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Windows_UI_Xaml
#define WIDL_using_Windows_UI_Xaml_Markup
#define WIDL_using_Windows_UI_Xaml_Data
#define WIDL_using_Windows_UI_Xaml_Media
#define WIDL_using_Windows_UI_Xaml_Media_Imaging
#define WIDL_using_Windows_UI_Xaml_Media_Animation
#define WIDL_using_Windows_UI_Xaml_Navigation
#define WIDL_using_Windows_UI_Xaml_Input
#define WIDL_using_Windows_UI_Xaml_Documents
#define WIDL_using_Windows_UI_Xaml_Shapes
#define WIDL_using_Windows_UI_Xaml_Automation
#define WIDL_using_Windows_UI_Xaml_Automation_Peers
#define WIDL_using_Windows_UI_Xaml_Controls_Primitives
#define WIDL_using_Windows_UI_Xaml_Controls
#define WIDL_using_Windows_UI_Xaml_Hosting

#include "windows.foundation.h"
static inline INT64 xaml_timespan_ticks( TimeSpan ts ) { return ts.Duration; }
static inline TimeSpan xaml_timespan_from_ticks( INT64 ticks ) { TimeSpan ts; ts.Duration = ticks; return ts; }
#include "windows.storage.streams.h"
#include "windows.applicationmodel.activation.h"
#include "windows.applicationmodel.core.h"
#include "windows.applicationmodel.resources.core.h"
#include "windows.ui.h"
#include "windows.ui.core.h"
#include "windows.ui.composition.h"
#include "windows.ui.text.h"
#include "windows.ui.xaml.interop.h"
#include "windows.ui.xaml.h"
#include "windows.ui.xaml.markup.h"
#include "windows.ui.xaml.data.h"
#include "windows.ui.xaml.media.h"
#include "windows.ui.xaml.media.imaging.h"
#include "windows.ui.xaml.media.animation.h"
#include "windows.ui.xaml.navigation.h"
#include "windows.ui.xaml.input.h"
#include "windows.ui.xaml.documents.h"
#include "windows.ui.xaml.shapes.h"
#include "windows.ui.xaml.automation.h"
#include "windows.ui.xaml.automation.peers.h"
#include "windows.ui.xaml.controls.primitives.h"
#include "windows.ui.xaml.controls.h"
#include "windows.ui.xaml.hosting.h"
#include "windows.ui.xaml.hosting.desktopwindowxamlsource.h"

typedef __x_ABI_CWindows_CUI_CComposition_CICompositor ICompositor;
typedef __x_ABI_CWindows_CUI_CComposition_CIVisual IVisual;
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionPropertySet ICompositionPropertySet;
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionAnimationBase ICompositionAnimationBase;

/* Preserved existing factory from color_helper.c */
extern IActivationFactory *color_helper_factory;

/* Private internal IID used to safely recover struct xaml_object * across
 * arbitrary WinRT composable aggregation boundaries (C#/C++ outer wrappers).
 * QueryInterface(obj, &IID_IXamlInternalObject, (void **)&xaml_obj) returns
 * the raw struct xaml_object * WITHOUT AddRef'ing the outer wrapper — caller
 * must NOT Release the returned pointer (it is borrowed for the lifetime of
 * the queried interface).
 */
extern const GUID IID_IXamlInternalObject;

/* IReferenceTracker {11d3b13a-180e-4789-a8be-7712882893e6} MUST ALWAYS
 * return E_NOINTERFACE so NativeAOT / C#/WinRT falls back to standard COM
 * refcounting rather than invoking reference tracker callbacks.
 */
extern const GUID IID_IReferenceTracker;

/* Standard WinRT IInspectable delegation helpers (kept compatible with color_helper.c) */
#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

/* Composable-object delegating IInspectable: forwards all 6 IInspectable methods
 * to the controlling outer IInspectable (which is &obj->inner_inspectable when
 * standalone, or the subclass outer IInspectable when aggregated).
 */
#define DEFINE_XAML_IINSPECTABLE( pfx, iface_type, impl_type, obj_expr )                           \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, (obj_expr)->outer )

/* ============================================================================
 * Runtime Class IDs (Core + Reserved Ranges for Wave 2B)
 * ============================================================================ */
enum xaml_class_id
{
    XAML_CLASS_UNKNOWN = 0,
    XAML_CLASS_DEPENDENCY_OBJECT,
    XAML_CLASS_DEPENDENCY_OBJECT_COLLECTION,
    XAML_CLASS_APPLICATION,
    XAML_CLASS_WINDOW,
    XAML_CLASS_RESOURCE_DICTIONARY,
    XAML_CLASS_STYLE,
    XAML_CLASS_SETTER_BASE,
    XAML_CLASS_SETTER,
    XAML_CLASS_FRAMEWORK_TEMPLATE,
    XAML_CLASS_DATA_TEMPLATE,
    XAML_CLASS_CONTROL_TEMPLATE,
    XAML_CLASS_VISUAL_STATE_MANAGER,
    XAML_CLASS_VISUAL_STATE_GROUP,
    XAML_CLASS_VISUAL_STATE,
    XAML_CLASS_VISUAL_TRANSITION,
    XAML_CLASS_STATE_TRIGGER_BASE,
    XAML_CLASS_STATE_TRIGGER,
    XAML_CLASS_ADAPTIVE_TRIGGER,
    XAML_CLASS_MARKUP_EXTENSION,
    XAML_CLASS_BINDING_BASE,
    XAML_CLASS_BINDING,
    XAML_CLASS_RELATIVE_SOURCE,
    XAML_CLASS_COLLECTION_VIEW_SOURCE,
    XAML_CLASS_UI_ELEMENT,
    XAML_CLASS_FRAMEWORK_ELEMENT,
    XAML_CLASS_DESKTOP_WINDOW_XAML_SOURCE,

    /* Reserved ranges for Wave 2B subsystems */
    XAML_CLASS_CONTROLS_BASE  = 0x0100,
    XAML_CLASS_MEDIA_BASE     = 0x0200,
    XAML_CLASS_SHAPES_BASE    = 0x0300,
    XAML_CLASS_ANIMATION_BASE = 0x0400,
    XAML_CLASS_DOCUMENTS_BASE = 0x0500,
    XAML_CLASS_AUTOMATION_BASE = 0x0600,
    XAML_CLASS_CUSTOM_BASE    = 0x1000,
};

/* ============================================================================
 * Built-in DependencyProperty IDs
 * ============================================================================ */
enum xaml_dp_id
{
    XAML_DP_NONE = 0,
    /* UIElement DPs */
    XAML_DP_UIE_OPACITY,
    XAML_DP_UIE_VISIBILITY,
    XAML_DP_UIE_IS_HIT_TEST_VISIBLE,
    XAML_DP_UIE_RENDER_TRANSFORM,
    XAML_DP_UIE_RENDER_TRANSFORM_ORIGIN,
    XAML_DP_UIE_CLIP,
    XAML_DP_UIE_USE_LAYOUT_ROUNDING,
    XAML_DP_UIE_ALLOW_DROP,
    XAML_DP_UIE_MANIPULATION_MODE,
    XAML_DP_UIE_COMPOSITE_MODE,
    XAML_DP_UIE_IS_TAP_ENABLED,
    XAML_DP_UIE_IS_DOUBLE_TAP_ENABLED,
    XAML_DP_UIE_IS_RIGHT_TAP_ENABLED,
    XAML_DP_UIE_IS_HOLDING_ENABLED,
    XAML_DP_UIE_CAN_DRAG,
    XAML_DP_UIE_IS_ACCESS_KEY_SCOPE,
    XAML_DP_UIE_ACCESS_KEY,
    XAML_DP_UIE_KEY_TIP_PLACEMENT_MODE,
    XAML_DP_UIE_HIGH_CONTRAST_ADJUSTMENT,
    XAML_DP_UIE_TAB_FOCUS_NAVIGATION,
    XAML_DP_UIE_XY_FOCUS_KB_NAV,
    XAML_DP_UIE_CAN_BE_SCROLL_ANCHOR,
    XAML_DP_UIE_TRANSLATION,
    XAML_DP_UIE_ROTATION,
    XAML_DP_UIE_SCALE,
    XAML_DP_UIE_CENTER_POINT,
    /* FrameworkElement DPs */
    XAML_DP_FE_ACTUAL_WIDTH,
    XAML_DP_FE_ACTUAL_HEIGHT,
    XAML_DP_FE_WIDTH,
    XAML_DP_FE_HEIGHT,
    XAML_DP_FE_MIN_WIDTH,
    XAML_DP_FE_MAX_WIDTH,
    XAML_DP_FE_MIN_HEIGHT,
    XAML_DP_FE_MAX_HEIGHT,
    XAML_DP_FE_MARGIN,
    XAML_DP_FE_HORIZONTAL_ALIGNMENT,
    XAML_DP_FE_VERTICAL_ALIGNMENT,
    XAML_DP_FE_NAME,
    XAML_DP_FE_TAG,
    XAML_DP_FE_STYLE,
    XAML_DP_FE_DATA_CONTEXT,
    XAML_DP_FE_FLOW_DIRECTION,
    XAML_DP_FE_REQUESTED_THEME,
    XAML_DP_FE_ACTUAL_THEME,
    XAML_DP_FE_LANGUAGE,
    XAML_DP_FE_ALLOW_FOCUS_ON_INTERACTION,
    XAML_DP_FE_ALLOW_FOCUS_WHEN_DISABLED,
    XAML_DP_FE_FOCUS_VISUAL_MARGIN,
    XAML_DP_FE_FOCUS_VISUAL_PRIMARY_THICKNESS,
    XAML_DP_FE_FOCUS_VISUAL_SECONDARY_THICKNESS,
    /* Setter / VisualState / Triggers / Binding DPs */
    XAML_DP_SETTER_PROPERTY,
    XAML_DP_SETTER_VALUE,
    XAML_DP_VSM_VISUAL_STATE_GROUPS,
    XAML_DP_VSM_CUSTOM_VSM,
    XAML_DP_STATE_TRIGGER_IS_ACTIVE,
    XAML_DP_ADAPTIVE_TRIGGER_MIN_WIDTH,
    XAML_DP_ADAPTIVE_TRIGGER_MIN_HEIGHT,
    /* Attached DPs frequently referenced by XBF / Controls */
    XAML_DP_GRID_ROW,
    XAML_DP_GRID_COLUMN,
    XAML_DP_GRID_ROW_SPAN,
    XAML_DP_GRID_COLUMN_SPAN,
    XAML_DP_CANVAS_LEFT,
    XAML_DP_CANVAS_TOP,
    XAML_DP_CANVAS_ZINDEX,
    XAML_DP_BUILTIN_MAX
};

struct xaml_object;
struct xaml_uielement;
struct xaml_frameworkelement;
struct xaml_window;
struct xaml_application;
struct xaml_dp;

/* ============================================================================
 * Virtual Extension Hooks (Core -> Wave 2B Controls / Media / Render)
 * ============================================================================ */
struct xaml_vtable_hooks
{
    const struct xaml_vtable_hooks *base;
    /* Called by xaml_object_inner_qi to resolve subclass-specific interfaces.
     * On S_OK, xaml_object_inner_qi automatically AddRefs obj->outer.
     */
    HRESULT (*query_interface)( struct xaml_object *obj, REFIID riid, void **out );
    /* Called when refcount hits 0 before freeing obj. Subclass cleans up its own
     * fields and returns; xaml_object_release chains base->destroy and frees obj.
     */
    void (*destroy)( struct xaml_object *obj );
    /* Layout hooks (invoked by UIElement::Measure / Arrange after checking IFrameworkElementOverrides) */
    HRESULT (*measure)( struct xaml_uielement *elem, Size available_size, Size *desired_size );
    HRESULT (*arrange)( struct xaml_uielement *elem, Rect final_rect, Size *render_size );
    /* Render hook invoked by Wave 2B D2D/Composition render traversal */
    HRESULT (*render)( struct xaml_uielement *elem, void *render_ctx );
    /* Hit-testing hook */
    BOOL (*hit_test)( struct xaml_uielement *elem, Point pt, struct xaml_uielement **hit );
    /* Visual tree enumeration hooks (used by FindName, VisualTreeHelper, layout, render) */
    UINT32 (*get_children_count)( struct xaml_uielement *elem );
    struct xaml_uielement *(*get_child)( struct xaml_uielement *elem, UINT32 index );
    /* Reflection/XBF property hooks for runtime classes without custom IXamlMetadataProvider */
    HRESULT (*set_property_by_name)( struct xaml_object *obj, const WCHAR *name, IInspectable *value );
    HRESULT (*get_property_by_name)( struct xaml_object *obj, const WCHAR *name, IInspectable **value );
    /* Content property / collection addition hook for XBF and XML XAML parser */
    HRESULT (*add_child_content)( struct xaml_object *obj, IInspectable *child );
    /* Notification fired when any DependencyProperty changes on this object */
    void (*on_dp_changed)( struct xaml_object *obj, struct xaml_dp *dp, IInspectable *old_val, IInspectable *new_val );
};

/* ============================================================================
 * DependencyProperty Registry & Per-Object Storage
 * ============================================================================ */
struct xaml_dp
{
    IDependencyProperty IDependencyProperty_iface;
    LONG ref;
    UINT32 id;
    WCHAR *name;
    WCHAR *owner_type_name;
    TypeName property_type;
    TypeName owner_type;
    IInspectable *default_value;
    ICreateDefaultValueCallback *create_default_cb;
    IPropertyChangedCallback *changed_cb;
    BOOL is_attached;
    BOOL is_builtin;
    struct list entry;
    struct xaml_dp *hash_next;
};

struct xaml_dp_value_entry
{
    struct list entry;
    struct xaml_dp *dp;
    IInspectable *value; /* local value */
    BYTE origin; /* 0 = local, 1 = explicit style, 2 = implicit/default style */
};

struct xaml_dp_callback_entry
{
    struct list entry;
    INT64 token;
    struct xaml_dp *dp;
    IDependencyPropertyChangedCallback *callback;
};

/* Generic WinRT event handler list */
struct xaml_event_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

struct xaml_event_list
{
    struct list handlers;
    INT64 next_token;
};

void xaml_event_list_init( struct xaml_event_list *ev );
void xaml_event_list_destroy( struct xaml_event_list *ev );
HRESULT xaml_event_list_add( struct xaml_event_list *ev, IUnknown *handler, EventRegistrationToken *token );
HRESULT xaml_event_list_remove( struct xaml_event_list *ev, EventRegistrationToken token );

/* ============================================================================
 * Core WinRT Composable Base Object (DependencyObject)
 * ============================================================================ */
struct xaml_weak_ref;
struct xaml_generic_weak_ref;

HRESULT xaml_generic_weak_ref_get( struct xaml_generic_weak_ref **slot, IUnknown *target, IWeakReference **out );
void xaml_generic_weak_ref_invalidate( struct xaml_generic_weak_ref **slot );

struct xaml_object
{
    IInspectable inner_inspectable;
    IDependencyObject IDependencyObject_iface;
    IDependencyObject2 IDependencyObject2_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    IInspectable *outer; /* Un-AddRef'd controlling outer! */
    LONG ref;
    struct xaml_weak_ref *weak_ref;
    enum xaml_class_id class_id;
    const WCHAR *runtime_class_name;
    WCHAR *xaml_type_name; /* Full managed/custom XAML type name when outer GetRuntimeClassName returns an interface */
    const struct xaml_vtable_hooks *hooks;
    struct list dp_values;
    struct list dp_callbacks;
    struct list bindings;
    IDataTemplateComponent *data_template_component;
    IDataTemplateExtension *data_template_extension;
    IInspectable *last_bound_dc;
    BOOL in_process_bindings;
    INT64 next_dp_cb_token;
    UINT32 dp_sync_depth;
    BYTE is_uielement;
    BYTE is_frameworkelement;
    BYTE is_control;
    void *ext_data; /* Reserved for Wave 2B extension data */
};

extern const struct xaml_vtable_hooks xaml_dependency_object_hooks;

void xaml_object_init( struct xaml_object *obj, enum xaml_class_id class_id,
                       const WCHAR *runtime_class_name,
                       const struct xaml_vtable_hooks *hooks,
                       IInspectable *outer );
void xaml_object_destroy( struct xaml_object *obj );
HRESULT xaml_object_qi_outer( struct xaml_object *obj, REFIID riid, void **out );
struct xaml_object *xaml_object_from_inspectable( IInspectable *iface );
HRESULT xaml_object_get_value( struct xaml_object *obj, IDependencyProperty *dp_iface, IInspectable **out );
HRESULT xaml_object_set_value( struct xaml_object *obj, IDependencyProperty *dp_iface, IInspectable *val );
HRESULT xaml_object_clear_value( struct xaml_object *obj, IDependencyProperty *dp_iface );
HRESULT xaml_object_add_binding( struct xaml_object *obj, IDependencyProperty *dp, const WCHAR *prop_name,
                                 IBindingBase *binding_base, IInspectable *templated_parent );
HRESULT xaml_object_add_template_binding( struct xaml_object *target_obj, IDependencyProperty *target_dp,
                                          const WCHAR *target_owner, const WCHAR *target_prop,
                                          IInspectable *templated_parent, const WCHAR *src_owner,
                                          const WCHAR *src_prop );
void xaml_object_evaluate_bindings( struct xaml_object *obj, IInspectable *dc_override );
void xaml_object_notify_property_changed( struct xaml_object *obj, const WCHAR *prop_name );

/* DependencyProperty API */
void xaml_dp_registry_init( void );
void xaml_dp_registry_shutdown( void );
struct xaml_dp *xaml_dp_get_builtin( enum xaml_dp_id id );
struct xaml_dp *xaml_dp_register_internal( enum xaml_dp_id builtin_id, const WCHAR *name,
                                           const WCHAR *owner_name, TypeName prop_type,
                                           TypeName owner_type, IInspectable *default_value,
                                           IPropertyChangedCallback *cb, BOOL is_attached );
struct xaml_dp *xaml_dp_find_by_name( const WCHAR *owner_name, const WCHAR *prop_name );
IInspectable *xaml_get_unset_value( void );

/* Boxing / IPropertyValue helpers */
HRESULT xaml_box_boolean( boolean val, IInspectable **out );
HRESULT xaml_box_int32( INT32 val, IInspectable **out );
HRESULT xaml_box_uint32( UINT32 val, IInspectable **out );
HRESULT xaml_box_double( DOUBLE val, IInspectable **out );
HRESULT xaml_box_float( FLOAT val, IInspectable **out );
HRESULT xaml_box_string( const WCHAR *str, IInspectable **out );
HRESULT xaml_box_hstring( HSTRING str, IInspectable **out );
HRESULT xaml_box_color( Color color, IInspectable **out );
HRESULT xaml_box_thickness( Thickness t, IInspectable **out );
HRESULT xaml_box_corner_radius( CornerRadius cr, IInspectable **out );
HRESULT xaml_box_grid_length( GridLength gl, IInspectable **out );
HRESULT xaml_box_point( Point pt, IInspectable **out );
HRESULT xaml_box_size( Size sz, IInspectable **out );
HRESULT xaml_box_rect( Rect rc, IInspectable **out );
HRESULT xaml_box_duration( Duration dur, IInspectable **out );
HRESULT xaml_box_timespan( TimeSpan ts, IInspectable **out );
HRESULT xaml_unbox_boolean( IInspectable *val, boolean *out );
HRESULT xaml_unbox_int32( IInspectable *val, INT32 *out );
HRESULT xaml_unbox_double( IInspectable *val, DOUBLE *out );
HRESULT xaml_unbox_string( IInspectable *val, HSTRING *out );
HRESULT xaml_unbox_color( IInspectable *val, Color *out );
HRESULT xaml_unbox_brush( IInspectable *val, IBrush **out );
HRESULT xaml_unbox_font_family( IInspectable *val, IFontFamily **out );
HRESULT xaml_unbox_font_weight( IInspectable *val, FontWeight *out );
HRESULT xaml_unbox_font_style( IInspectable *val, FontStyle *out );
HRESULT xaml_media_create_font_family( HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out );
HRESULT xaml_media_create_solid_color_brush( Color color, ISolidColorBrush **out );
HRESULT xaml_unbox_thickness( IInspectable *val, Thickness *out );
HRESULT xaml_unbox_corner_radius( IInspectable *val, CornerRadius *out );
HRESULT xaml_unbox_grid_length( IInspectable *val, GridLength *out );
HRESULT xaml_parse_color_string( const WCHAR *str, Color *out );
HRESULT xaml_parse_thickness_string( const WCHAR *str, Thickness *out );
HRESULT xaml_parse_corner_radius_string( const WCHAR *str, CornerRadius *out );
HRESULT xaml_parse_grid_length_string( const WCHAR *str, GridLength *out );

/* ============================================================================
 * UIElement & FrameworkElement Core Structs (Embeddable by Wave 2B Controls!)
 * ============================================================================ */
struct xaml_uielement
{
    struct xaml_object obj;
    IUIElement IUIElement_iface;
    IUIElement2 IUIElement2_iface;
    IUIElement3 IUIElement3_iface;
    IUIElement4 IUIElement4_iface;
    IUIElement5 IUIElement5_iface;
    IUIElement7 IUIElement7_iface;
    IUIElement8 IUIElement8_iface;
    IUIElement9 IUIElement9_iface;
    IUIElement10 IUIElement10_iface;
    IUIElementOverrides IUIElementOverrides_iface;
    IUIElementOverrides7 IUIElementOverrides7_iface;
    IUIElementOverrides8 IUIElementOverrides8_iface;
    IUIElementOverrides9 IUIElementOverrides9_iface;
    __x_ABI_CWindows_CUI_CComposition_CIAnimationObject IAnimationObject_iface;
    __x_ABI_CWindows_CUI_CComposition_CIVisualElement IVisualElement_iface;

    /* Layout & visual geometry */
    Size desired_size;
    Size render_size;
    Size available_size;
    Rect final_rect;
    DOUBLE opacity;
    Visibility visibility;
    boolean is_hit_test_visible;
    boolean use_layout_rounding;
    boolean allow_drop;
    boolean is_tap_enabled;
    boolean is_double_tap_enabled;
    boolean is_right_tap_enabled;
    boolean is_holding_enabled;
    boolean can_drag;
    boolean is_access_key_scope;
    boolean can_be_scroll_anchor;
    boolean is_translation_enabled;
    ManipulationModes manipulation_mode;
    ElementCompositeMode composite_mode;
    ElementHighContrastAdjustment high_contrast_adjustment;
    KeyboardNavigationMode tab_focus_navigation;
    XYFocusKeyboardNavigationMode xy_focus_kb_nav;
    Point render_transform_origin;
    HSTRING access_key;

    /* Visual/Composition links (Wave 2B render + media) */
    IInspectable *render_transform;
    IInspectable *clip;
    IInspectable *projection;
    IInspectable *transitions;
    IInspectable *keyboard_accelerators;
    IVisual *visual;
    IVisual *child_visual;
    BOOL has_opacity_animation;
    IXamlRoot *xaml_root;

    /* Visual tree parentage (parent is un-AddRef'd weak back-pointer) */
    struct xaml_uielement *parent;
    struct xaml_uielement **children;
    UINT32 children_count;
    UINT32 children_capacity;
    INT32 canvas_zindex;
    struct xaml_uielement **unloaded_children;
    UINT32 unloaded_count;
    UINT32 unloaded_capacity;
    struct xaml_deferred_xbf *deferred_xbf;
    UINT32 deferred_xbf_count;
    UINT32 deferred_xbf_capacity;

    /* Dirty flags */
    BOOL measure_dirty;
    BOOL arrange_dirty;
    BOOL render_dirty;
    BOOL has_arrange_cache;
    Rect last_arrange_rect;

    /* Event lists */
    struct xaml_event_list ev_key_up;
    struct xaml_event_list ev_key_down;
    struct xaml_event_list ev_got_focus;
    struct xaml_event_list ev_lost_focus;
    struct xaml_event_list ev_getting_focus;
    struct xaml_event_list ev_losing_focus;
    struct xaml_event_list ev_pointer_pressed;
    struct xaml_event_list ev_pointer_moved;
    struct xaml_event_list ev_pointer_released;
    struct xaml_event_list ev_pointer_entered;
    struct xaml_event_list ev_pointer_exited;
    struct xaml_event_list ev_pointer_wheel_changed;
    struct xaml_event_list ev_tapped;
    struct xaml_event_list ev_double_tapped;
    struct xaml_event_list ev_right_tapped;
    struct xaml_event_list ev_holding;
};

/* Property precedence bitmask for FrameworkElement / Control / UIElement / Text / Panel properties */
enum xaml_fe_prop_bit
{
    XAML_PROP_WIDTH              = (1ULL << 0),
    XAML_PROP_HEIGHT             = (1ULL << 1),
    XAML_PROP_MIN_WIDTH          = (1ULL << 2),
    XAML_PROP_MAX_WIDTH          = (1ULL << 3),
    XAML_PROP_MIN_HEIGHT         = (1ULL << 4),
    XAML_PROP_MAX_HEIGHT         = (1ULL << 5),
    XAML_PROP_MARGIN             = (1ULL << 6),
    XAML_PROP_PADDING            = (1ULL << 7),
    XAML_PROP_HALIGN             = (1ULL << 8),
    XAML_PROP_VALIGN             = (1ULL << 9),
    XAML_PROP_HCONTENT_ALIGN     = (1ULL << 10),
    XAML_PROP_VCONTENT_ALIGN     = (1ULL << 11),
    XAML_PROP_BACKGROUND         = (1ULL << 12),
    XAML_PROP_FOREGROUND         = (1ULL << 13),
    XAML_PROP_BORDER_BRUSH       = (1ULL << 14),
    XAML_PROP_BORDER_THICKNESS   = (1ULL << 15),
    XAML_PROP_CORNER_RADIUS      = (1ULL << 16),
    XAML_PROP_FONT_SIZE          = (1ULL << 17),
    XAML_PROP_FONT_FAMILY        = (1ULL << 18),
    XAML_PROP_FONT_WEIGHT        = (1ULL << 19),
    XAML_PROP_FONT_STYLE         = (1ULL << 20),
    XAML_PROP_FONT_STRETCH       = (1ULL << 21),
    XAML_PROP_CHARACTER_SPACING  = (1ULL << 22),
    XAML_PROP_OPACITY            = (1ULL << 23),
    XAML_PROP_VISIBILITY         = (1ULL << 24),
    XAML_PROP_IS_HIT_TEST_VIS    = (1ULL << 25),
    XAML_PROP_IS_TAB_STOP        = (1ULL << 26),
    XAML_PROP_IS_ENABLED         = (1ULL << 27),
    XAML_PROP_TEMPLATE           = (1ULL << 28),
    XAML_PROP_TEXT_ALIGNMENT     = (1ULL << 29),
    XAML_PROP_TEXT_WRAPPING      = (1ULL << 30),
    XAML_PROP_TEXT_TRIMMING      = (1ULL << 31),
    XAML_PROP_MAX_LINES          = (1ULL << 32),
    XAML_PROP_LINE_HEIGHT        = (1ULL << 33),
    XAML_PROP_H_SCROLL_MODE      = (1ULL << 34),
    XAML_PROP_V_SCROLL_MODE      = (1ULL << 35),
    XAML_PROP_H_SB_VIS           = (1ULL << 36),
    XAML_PROP_V_SB_VIS           = (1ULL << 37),
    XAML_PROP_ORIENTATION        = (1ULL << 38),
    XAML_PROP_SPACING            = (1ULL << 39),
    XAML_PROP_CONTENT_TEMPLATE   = (1ULL << 40),
    XAML_PROP_BACKGROUND_SIZING  = (1ULL << 41),
    XAML_PROP_USE_SYS_FOCUS_VIS  = (1ULL << 42),
    XAML_PROP_FOCUS_VIS_MARGIN   = (1ULL << 43),
};

struct xaml_frameworkelement
{
    struct xaml_uielement ui;
    IFrameworkElement IFrameworkElement_iface;
    IFrameworkElement2 IFrameworkElement2_iface;
    IFrameworkElement3 IFrameworkElement3_iface;
    IFrameworkElement4 IFrameworkElement4_iface;
    IFrameworkElement6 IFrameworkElement6_iface;
    IFrameworkElement7 IFrameworkElement7_iface;
    IFrameworkElementOverrides IFrameworkElementOverrides_iface;
    IFrameworkElementOverrides2 IFrameworkElementOverrides2_iface;
    IFrameworkElementProtected7 IFrameworkElementProtected7_iface;

    /* Box model */
    DOUBLE width;       /* NAN = Auto */
    DOUBLE height;      /* NAN = Auto */
    DOUBLE min_width;   /* 0.0 */
    DOUBLE max_width;   /* INFINITY */
    DOUBLE min_height;  /* 0.0 */
    DOUBLE max_height;  /* INFINITY */
    Thickness margin;
    HorizontalAlignment halign;
    VerticalAlignment valign;
    FlowDirection flow_direction;
    ElementTheme requested_theme;
    ElementTheme actual_theme;

    /* Identity & resources */
    HSTRING name;
    HSTRING language;
    IInspectable *tag;
    IStyle *style;
    IResourceDictionary *resources;
    IVector_VisualStateGroup *visual_state_groups;
    IInspectable *data_context;
    boolean is_loading_fired;
    boolean is_loaded;
    boolean allow_focus_on_interaction;
    boolean allow_focus_when_disabled;
    Thickness focus_visual_margin;
    Thickness focus_visual_primary_thickness;
    Thickness focus_visual_secondary_thickness;

    /* Events */
    struct xaml_event_list ev_loaded;
    struct xaml_event_list ev_unloaded;
    struct xaml_event_list ev_size_changed;
    struct xaml_event_list ev_layout_updated;
    struct xaml_event_list ev_data_context_changed;
    struct xaml_event_list ev_loading;
    struct xaml_event_list ev_actual_theme_changed;
    struct xaml_event_list ev_effective_viewport_changed;
    Rect last_effective_viewport;
    BOOL has_effective_viewport;

    /* Style vs local property precedence tracking */
    UINT64 local_prop_mask;
    UINT64 explicit_style_prop_mask;
    BOOL in_style_apply;
    BOOL in_implicit_style_apply;
};

extern const struct xaml_vtable_hooks xaml_uielement_hooks;
extern const struct xaml_vtable_hooks xaml_frameworkelement_hooks;

void xaml_uielement_init( struct xaml_uielement *elem, enum xaml_class_id class_id,
                          const WCHAR *runtime_class_name,
                          const struct xaml_vtable_hooks *hooks, IInspectable *outer );
void xaml_frameworkelement_init( struct xaml_frameworkelement *fe, enum xaml_class_id class_id,
                                 const WCHAR *runtime_class_name,
                                 const struct xaml_vtable_hooks *hooks, IInspectable *outer );
struct xaml_uielement *xaml_uielement_from_inspectable( IInspectable *iface );
struct xaml_frameworkelement *xaml_frameworkelement_from_inspectable( IInspectable *iface );
HRESULT xaml_uielement_add_child( struct xaml_uielement *parent, struct xaml_uielement *child );
HRESULT xaml_uielement_remove_child( struct xaml_uielement *parent, struct xaml_uielement *child );
void xaml_uielement_clear_children( struct xaml_uielement *parent );
void xaml_uielement_invalidate_measure( struct xaml_uielement *elem );
void xaml_uielement_invalidate_arrange( struct xaml_uielement *elem );
void xaml_uielement_invalidate_visual( struct xaml_uielement *elem );
HRESULT xaml_frameworkelement_find_name_walk( struct xaml_uielement *root, const WCHAR *name, IInspectable **out );
void xaml_frameworkelement_fire_loading_tree( struct xaml_uielement *root );
void xaml_frameworkelement_fire_loaded_tree( struct xaml_uielement *root );
void xaml_frameworkelement_sync_render_size( struct xaml_frameworkelement *fe, Size new_size );
void xaml_frameworkelement_fire_layout_updated_tree( struct xaml_uielement *root );
void xaml_frameworkelement_notify_effective_viewport_tree( struct xaml_uielement *root, FLOAT abs_x, FLOAT abs_y, Rect clip_vp );
void xaml_frameworkelement_apply_style( struct xaml_frameworkelement *fe, IStyle *style );
void xaml_frameworkelement_apply_style_ex( struct xaml_frameworkelement *fe, IStyle *style, BOOL is_implicit );
UINT64 xaml_prop_bit_from_name( const WCHAR *name );
void xaml_fe_mark_prop_set( struct xaml_frameworkelement *fe, UINT64 bit );
BOOL xaml_control_has_template_root( struct xaml_uielement *elem );
BOOL xaml_control_get_corner_radius( struct xaml_uielement *elem, CornerRadius *cr );
BOOL xaml_panel_get_box_chrome( struct xaml_uielement *elem, IBrush **border_brush,
                                Thickness *border_thickness, CornerRadius *corner_radius );
BOOL xaml_content_presenter_get_box_chrome( struct xaml_uielement *elem, IBrush **bg,
                                            IBrush **border_brush, Thickness *border_thickness,
                                            CornerRadius *corner_radius, Thickness *padding,
                                            HorizontalAlignment *halign, VerticalAlignment *valign );
void xaml_autosuggest_sync_template_parts( struct xaml_uielement *elem );
IUnknown *xaml_swapchain_bg_panel_get_swapchain( struct xaml_uielement *elem );
BOOL xaml_swapchain_bg_panel_has_active( void );
void xaml_render_update_frame_timer( void );

/* Routed events, pointer capture & focus hooks (implemented in layout_input.c / text.c) */
enum xaml_routed_event_id
{
    XAML_RE_KEY_DOWN = 1,
    XAML_RE_KEY_UP,
    XAML_RE_POINTER_ENTERED,
    XAML_RE_POINTER_PRESSED,
    XAML_RE_POINTER_MOVED,
    XAML_RE_POINTER_RELEASED,
    XAML_RE_POINTER_EXITED,
    XAML_RE_POINTER_CAPTURE_LOST,
    XAML_RE_POINTER_CANCELED,
    XAML_RE_POINTER_WHEEL_CHANGED,
    XAML_RE_TAPPED,
    XAML_RE_DOUBLE_TAPPED,
    XAML_RE_HOLDING,
    XAML_RE_RIGHT_TAPPED,
    XAML_RE_PREVIEW_KEY_DOWN,
    XAML_RE_PREVIEW_KEY_UP,
    XAML_RE_CHARACTER_RECEIVED,
    XAML_RE_COUNT
};
HRESULT xaml_input_get_routed_event( enum xaml_routed_event_id id, IRoutedEvent **out );
HRESULT xaml_input_add_handler( struct xaml_uielement *elem, IRoutedEvent *ev, IInspectable *handler, boolean handled_events_too );
HRESULT xaml_input_remove_handler( struct xaml_uielement *elem, IRoutedEvent *ev, IInspectable *handler );
void xaml_input_on_element_destroyed( struct xaml_uielement *elem );
BOOL xaml_input_capture_pointer( struct xaml_uielement *elem, IPointer *ptr );
void xaml_input_release_pointer_capture( struct xaml_uielement *elem, IPointer *ptr );
void xaml_input_release_pointer_captures( struct xaml_uielement *elem );
void xaml_input_set_focused_element( struct xaml_uielement *elem, FocusState state );
HRESULT xaml_focus_manager_set_focused( IInspectable *elem );
HRESULT xaml_focus_create_getting_focus_args( IInspectable *old_foc, IInspectable *new_foc, FocusState state, IGettingFocusEventArgs **out );
HRESULT xaml_focus_create_losing_focus_args( IInspectable *old_foc, IInspectable *new_foc, FocusState state, ILosingFocusEventArgs **out );
void xaml_autosuggestbox_on_text_changed( struct xaml_uielement *elem, BOOL user_input );
void xaml_autosuggestbox_set_user_text( struct xaml_uielement *elem, HSTRING text );
void xaml_autosuggestbox_submit_query( struct xaml_uielement *elem, IInspectable *chosen_suggestion );
void xaml_autosuggestbox_choose_suggestion( struct xaml_uielement *elem, IInspectable *item, BOOL submit );
void xaml_autosuggestbox_on_items_source_changed( struct xaml_uielement *elem );
void xaml_autosuggestbox_on_focus_changed( struct xaml_uielement *elem, BOOL gained );
void xaml_autosuggestbox_on_popup_closed( struct xaml_uielement *popup_elem );
BOOL xaml_autosuggestbox_handle_key( struct xaml_uielement *elem, WPARAM vk );
UINT32 xaml_items_source_count( IInspectable *src );
void xaml_setter_set_owner_hint( IInspectable *setter_obj, const WCHAR *owner );
HRESULT xaml_lookup_default_style_resource( const WCHAR *key_name, IInspectable **out );
void xaml_composition_brush_connect( IBrush *brush );
void xaml_composition_brush_disconnect( IBrush *brush );
ILoadedImageSurface *xaml_composition_brush_get_surface( IBrush *brush );
const WCHAR *xaml_xbf_get_current_base_dir( void );

/* ============================================================================
 * Application & Window
 * ============================================================================ */
struct xaml_window
{
    IWindow IWindow_iface;
    IWindow2 IWindow2_iface;
    IWindow3 IWindow3_iface;
    IWindow4 IWindow4_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct xaml_generic_weak_ref *weak_ref;
    LONG ref;

    HWND hwnd;
    ICoreWindow *core_window;
    ICoreDispatcher *dispatcher;
    ICompositor *compositor;
    IUIElement *content;
    IUIElement *title_bar;
    IXamlRoot *xaml_root;
    Rect bounds;
    boolean visible;
    boolean activated;
    BOOL layout_dirty;
    BOOL render_dirty;

    struct xaml_event_list ev_activated;
    struct xaml_event_list ev_closed;
    struct xaml_event_list ev_size_changed;
    struct xaml_event_list ev_visibility_changed;
};

struct xaml_application
{
    struct xaml_object obj;
    IApplication IApplication_iface;
    IApplication2 IApplication2_iface;
    IApplication3 IApplication3_iface;
    IApplicationOverrides IApplicationOverrides_iface;
    IApplicationOverrides2 IApplicationOverrides2_iface;

    IResourceDictionary *resources;
    IDebugSettings *debug_settings;
    IXamlMetadataProvider *metadata_provider;
    ApplicationTheme requested_theme;
    boolean requested_theme_set;
    ApplicationHighContrastAdjustment high_contrast_adjustment;
    ApplicationRequiresPointerMode requires_pointer_mode;
    FocusVisualKind focus_visual_kind;
    BOOL app_xaml_loaded;

    struct xaml_event_list ev_unhandled_exception;
    struct xaml_event_list ev_suspending;
    struct xaml_event_list ev_resuming;
    struct xaml_event_list ev_entered_background;
    struct xaml_event_list ev_leaving_background;
};

struct xaml_application *xaml_get_current_application( void );
ApplicationTheme xaml_get_system_application_theme( void );
ElementTheme xaml_frameworkelement_get_actual_theme( struct xaml_frameworkelement *fe );
struct xaml_window *xaml_get_current_window( void );
void xaml_window_request_layout_and_render( struct xaml_window *win );
void xaml_window_schedule_render( struct xaml_window *win, BOOL layout_dirty );
void xaml_transform_compute_matrix( struct xaml_uielement *elem, FLOAT m[6] );
BOOL xaml_is_popup_element( struct xaml_uielement *elem );
UINT32 xaml_popup_collect_open( struct xaml_uielement **children, DOUBLE *h_offsets, DOUBLE *v_offsets, UINT32 max_count );
void xaml_popup_layout_open( struct xaml_window *win );
HRESULT xaml_window_perform_layout( struct xaml_window *win );
HRESULT xaml_create_window( ICoreWindow *core_window, struct xaml_window **out );
HRESULT xaml_create_xaml_root( struct xaml_window *win, IXamlRoot **out );

/* ============================================================================
 * ResourceDictionary, Style, Setter, Templates
 * ============================================================================ */
HRESULT xaml_resource_dictionary_create( IInspectable *outer, IInspectable **inner, IResourceDictionary **out );
HRESULT xaml_resource_dictionary_lookup_recursive( IResourceDictionary *dict, IInspectable *key, IInspectable **out );
HRESULT xaml_resource_dictionary_lookup_by_name( IResourceDictionary *dict, const WCHAR *key_name, IInspectable **out );
HRESULT xaml_resource_dictionary_lookup_by_name_themed( IResourceDictionary *dict, const WCHAR *key_name,
                                                        const WCHAR *theme_name, BOOL skip_theme_dicts,
                                                        IInspectable **out );
BOOL xaml_resource_dictionary_is_theme_container( IResourceDictionary *dict );
HRESULT xaml_resource_dictionary_insert_by_name( IResourceDictionary *dict, const WCHAR *key_name, IInspectable *value );
HRESULT xaml_resource_dictionary_get_merged_count( IResourceDictionary *dict, UINT32 *count );
HRESULT xaml_resource_dictionary_add_merged( IResourceDictionary *dict, IResourceDictionary *merged );
HRESULT xaml_resource_dictionary_set_theme_dict( IResourceDictionary *dict, const WCHAR *theme_key, IResourceDictionary *theme_dict );
HRESULT xaml_lookup_resource_in_tree( struct xaml_uielement *elem, const WCHAR *key_name, IInspectable **out );
HRESULT xaml_lookup_resource_in_tree_themed( struct xaml_uielement *elem, const WCHAR *key_name,
                                             const WCHAR *theme_name, IInspectable **out );
HRESULT xaml_vsg_vector_create( IVector_VisualStateGroup **out );
HRESULT xaml_keyboard_accelerator_collection_create( IVector_KeyboardAccelerator **out );
HRESULT xaml_inline_collection_create( IVector_Inline **out );
HRESULT xaml_block_collection_create( IVector_Block **out );
HRESULT xaml_text_highlighter_vector_create( IVector_TextHighlighter **out );
void xaml_text_block_get_local_style( ITextBlock *tb, IBrush **fg, IFontFamily **ff );
void xaml_rich_text_block_get_local_style( IRichTextBlock *rtb, IBrush **fg, IFontFamily **ff );
void xaml_vsm_evaluate_adaptive_triggers( struct xaml_uielement *root, DOUBLE width, DOUBLE height );

/* ============================================================================
 * XBF v2.1 Binary Parser, XML XAML Parser & LoadComponent
 * ============================================================================ */
struct xbf_shared_blob;
struct xaml_deferred_xbf
{
    WCHAR *name;
    struct xbf_shared_blob *blob;
    UINT32 stream_idx;
    UINT32 insert_index;
    IComponentConnector *connector;
    IComponentConnector *binding_connector;
    IInspectable *templated_parent;
};
void xbf_shared_blob_addref( struct xbf_shared_blob *blob );
void xbf_shared_blob_release( struct xbf_shared_blob *blob );
HRESULT xbf_instantiate_deferred_stream( struct xbf_shared_blob *blob, UINT32 stream_idx,
                                         IInspectable *templated_parent, IComponentConnector *connector,
                                         IResourceDictionary *defining_rd, IInspectable **out_root );
HRESULT xbf_instantiate_deferred_element( struct xbf_shared_blob *blob, UINT32 stream_idx,
                                          IInspectable *templated_parent, IComponentConnector *connector,
                                          IComponentConnector *binding_connector, IInspectable *parent_obj,
                                          IInspectable **out_root );
HRESULT xaml_uielement_add_deferred_xbf( struct xaml_uielement *parent, const WCHAR *name,
                                         struct xbf_shared_blob *blob, UINT32 stream_idx,
                                         UINT32 insert_index,
                                         IComponentConnector *connector, IComponentConnector *binding_connector,
                                         IInspectable *templated_parent );
HRESULT xaml_xbf_try_metadata_set( const WCHAR *owner_type, const WCHAR *prop_name,
                                   IInspectable *target, IInspectable *value );
HRESULT xaml_xbf_try_metadata_get( const WCHAR *owner_type, const WCHAR *prop_name,
                                   IInspectable *target, IInspectable **out );
void xaml_storyboard_begin_in_scope( IStoryboard *sb, struct xaml_uielement *scope_root );
HRESULT xaml_template_set_xbf( IInspectable *tmpl, struct xbf_shared_blob *blob, UINT32 stream_idx,
                               IComponentConnector *connector, IResourceDictionary *defining_rd );
HRESULT xaml_template_load_content( IInspectable *tmpl, IInspectable *templated_parent, IInspectable **out_root );

HRESULT xaml_load_component( IInspectable *component, IUriRuntimeClass *resource_locator,
                             ComponentResourceLocation location );
HRESULT xaml_parse_xbf( const BYTE *data, UINT32 size, IInspectable *root_instance, IInspectable **out_root );
HRESULT xaml_parse_xml( const WCHAR *xml, UINT32 len, IInspectable *root_instance, IInspectable **out_root );
HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory );
HRESULT xaml_activate_type_by_name( const WCHAR *full_name, IInspectable **out );
HRESULT xaml_set_property_generic( IInspectable *target, const WCHAR *prop_name, IInspectable *value );
HRESULT xaml_get_property_generic( IInspectable *target, const WCHAR *prop_name, IInspectable **out );
HRESULT xaml_set_property_string( IInspectable *target, const WCHAR *prop_name, const WCHAR *str_val );
HRESULT xaml_add_child_generic( IInspectable *parent, IInspectable *child );

/* ============================================================================
 * Wave 2B Extension Hook APIs (Controls / Media / Render)
 * ============================================================================ */

/* Activation factory provider hook: Wave 2B modules (controls, media, shapes,
 * animation, input, documents, automation) register a callback checked by
 * DllGetActivationFactory if a class is not handled by xaml-core.
 */
typedef HRESULT (*xaml_factory_provider_fn)( const WCHAR *class_name, REFIID riid, void **out );
HRESULT xaml_register_factory_provider( xaml_factory_provider_fn provider );

/* Render backend hook: Wave 2B render.c registers its D2D / DComp backend here.
 * Core calls these hooks during Window::Activate, Window::put_Content,
 * Window::SizeChanged, and UIElement::InvalidateVisual / Measure / Arrange.
 */
struct xaml_render_backend
{
    HRESULT (*init_window)( struct xaml_window *win );
    void    (*destroy_window)( struct xaml_window *win );
    HRESULT (*resize_window)( struct xaml_window *win, UINT32 width, UINT32 height );
    HRESULT (*render_window)( struct xaml_window *win );
    void    (*invalidate_window)( struct xaml_window *win );
    HRESULT (*measure_text)( const WCHAR *text, UINT32 len, const WCHAR *font_family,
                             DOUBLE font_size, UINT16 font_weight, FontStyle font_style,
                             DOUBLE max_width, TextWrapping wrapping, Size *out_size );
};

void xaml_register_render_backend( const struct xaml_render_backend *backend );
const struct xaml_render_backend *xaml_get_render_backend( void );

/* Override metadata provider (exported native API + internal accessor) */
IXamlMetadataProvider *xaml_get_global_metadata_provider( void );
void xaml_set_global_metadata_provider( IXamlMetadataProvider *provider );

/* ============================================================================
 * Core Activation Factories (wired in main.c)
 * ============================================================================ */
/* object.c */
extern IActivationFactory *dependency_object_factory;
extern IActivationFactory *dependency_object_collection_factory;
extern IActivationFactory *dependency_property_factory;
extern IActivationFactory *property_metadata_factory;
extern IActivationFactory *property_path_factory;
extern IActivationFactory *target_property_path_factory;
extern IActivationFactory *binding_base_factory;
extern IActivationFactory *binding_factory;
extern IActivationFactory *binding_operations_factory;
extern IActivationFactory *relative_source_factory;
extern IActivationFactory *collection_view_source_factory;
extern IActivationFactory *property_changed_event_args_factory;
extern IActivationFactory *notify_collection_changed_event_args_factory;
extern IActivationFactory *colors_factory;
extern IActivationFactory *font_weights_factory;
extern IActivationFactory *corner_radius_helper_factory;
extern IActivationFactory *thickness_helper_factory;
extern IActivationFactory *grid_length_helper_factory;
extern IActivationFactory *duration_helper_factory;
extern IActivationFactory *rect_helper_factory;
extern IActivationFactory *point_helper_factory;
extern IActivationFactory *size_helper_factory;

/* application.c */
extern IActivationFactory *application_factory;
extern IActivationFactory *window_factory;
extern IActivationFactory *dispatcher_timer_factory;

/* resources.c */
extern IActivationFactory *resource_dictionary_factory;
extern IActivationFactory *style_factory;
extern IActivationFactory *setter_base_factory;
extern IActivationFactory *setter_factory;
extern IActivationFactory *setter_base_collection_factory;
extern IActivationFactory *framework_template_factory;
extern IActivationFactory *data_template_factory;
extern IActivationFactory *control_template_factory;
extern IActivationFactory *data_template_key_factory;
extern IActivationFactory *visual_state_manager_factory;
extern IActivationFactory *visual_state_group_factory;
extern IActivationFactory *visual_state_factory;
extern IActivationFactory *visual_transition_factory;
extern IActivationFactory *state_trigger_base_factory;
extern IActivationFactory *state_trigger_factory;
extern IActivationFactory *adaptive_trigger_factory;
extern IActivationFactory *markup_extension_factory;
extern IActivationFactory *color_palette_resources_factory;

/* brushes.c */
HRESULT xaml_media_create_matrix_transform( Matrix m, IMatrixTransform **out );

/* element.c */
extern IActivationFactory *uielement_factory;
extern IActivationFactory *framework_element_factory;
extern IActivationFactory *routed_event_args_factory;
extern IActivationFactory *xaml_root_factory;
extern IActivationFactory *element_composition_preview_factory;
extern IActivationFactory *desktop_window_xaml_source_factory;
extern IActivationFactory *windows_xaml_manager_factory;
extern IActivationFactory *xaml_source_focus_nav_request_factory;
extern IActivationFactory *xaml_source_focus_nav_result_factory;
extern IActivationFactory *xaml_binding_helper_factory;
extern IActivationFactory *xaml_markup_helper_factory;
extern IActivationFactory *xaml_reader_factory;

#endif /* __WINE_WINDOWS_UI_XAML_PRIVATE_H */
