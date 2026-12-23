/*
 * Internal definitions for dcomp.dll (DirectComposition & Windows.UI.Composition)
 *
 * Copyright (C) 2026 Wine Project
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

#ifndef __WINE_DCOMP_PRIVATE_H
#define __WINE_DCOMP_PRIVATE_H

#include <stdarg.h>
#include <math.h>

#define COBJMACROS
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Foundation_Numerics
#define WIDL_using_Windows_Graphics
#define WIDL_using_Windows_Graphics_DirectX
#define WIDL_using_Windows_Graphics_Effects
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_Composition
#define WIDL_using_Windows_UI_Composition_Desktop
#define WIDL_using_Windows_UI_Composition_Effects
#define WIDL_using_Windows_UI_Composition_Interactions

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "objbase.h"
#include "objidl.h"
#include "roapi.h"
#include "winstring.h"
#include "activation.h"
#include "weakreference.h"
#include "dxgi.h"
#include "d3d11.h"
#include "d2d1_3.h"
#include "corewindow.h"

#include "windows.foundation.h"
#include "windows.foundation.numerics.h"
#include "windows.graphics.h"
#include "windows.graphics.directx.h"
#include "windows.graphics.effects.h"
#include "windows.system.h"
#include "windows.ui.h"
#include "windows.ui.core.h"
#include "windows.ui.input.h"
#include "windows.ui.composition.h"
#include "windows.ui.composition.desktop.h"
#include "windows.ui.composition.effects.h"
#include "windows.ui.composition.interactions.h"
#include "windows.ui.composition.interop.h"

#include "wine/debug.h"
#include "wine/list.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern LONG dcomp_module_ref;

static inline void dcomp_module_lock(void)
{
    InterlockedIncrement(&dcomp_module_ref);
}

static inline void dcomp_module_unlock(void)
{
    InterlockedDecrement(&dcomp_module_ref);
}

/* NativeAOT / XAML IReferenceTracker IID - MUST always return E_NOINTERFACE */
extern const GUID IID_IReferenceTracker_dcomp;

struct comp_compositor;
struct comp_property_set;
struct comp_scoped_batch;
struct comp_visual;

struct comp_active_anim
{
    struct list entry;
    HSTRING property_name;
    ICompositionAnimation *animation;
    IAnimationController *controller;
};

struct comp_weak_ref;
HRESULT comp_weak_ref_get(struct comp_weak_ref **slot, IUnknown *target, IWeakReference **out);
void comp_weak_ref_invalidate(struct comp_weak_ref **slot);

struct comp_object
{
    ICompositionObject ICompositionObject_iface;
    ICompositionObject2 ICompositionObject2_iface;
    ICompositionObject3 ICompositionObject3_iface;
    ICompositionObject4 ICompositionObject4_iface;
    ICompositionObject5 ICompositionObject5_iface;
    IAnimationObject IAnimationObject_iface;
    IClosable IClosable_iface;
    IAgileObject IAgileObject_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct comp_weak_ref *weak_ref;
    LONG ref;
    BOOL closed;
    struct comp_compositor *compositor;
    struct comp_property_set *properties;
    HSTRING comment;
    IImplicitAnimationCollection *implicit_animations;
    struct list active_animations;
    CRITICAL_SECTION cs;
    const WCHAR *class_name;
    HRESULT (*qi)(struct comp_object *obj, REFIID iid, void **out);
    void (*close)(struct comp_object *obj);
    void (*destroy)(struct comp_object *obj);
};

struct comp_compositor
{
    ICompositor ICompositor_iface;
    ICompositor2 ICompositor2_iface;
    ICompositor3 ICompositor3_iface;
    ICompositor4 ICompositor4_iface;
    ICompositor5 ICompositor5_iface;
    ICompositor6 ICompositor6_iface;
    ICompositor7 ICompositor7_iface;
    ICompositor8 ICompositor8_iface;
    ICompositorWithRadialGradient ICompositorWithRadialGradient_iface;
    ICompositorWithVisualSurface ICompositorWithVisualSurface_iface;
    ICompositorWithBlurredWallpaperBackdropBrush ICompositorWithBlurredWallpaperBackdropBrush_iface;
    ICompositorInterop ICompositorInterop_iface;
    ICompositorInterop2 ICompositorInterop2_iface;
    ICompositorDesktopInterop ICompositorDesktopInterop_iface;
    IClosable IClosable_iface;
    IAgileObject IAgileObject_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct comp_weak_ref *weak_ref;
    LONG ref;
    BOOL closed;
    CRITICAL_SECTION cs;
    IDispatcherQueue *dispatcher_queue;
    HSTRING comment;
    FLOAT global_playback_rate;
    struct list targets;
    struct comp_scoped_batch *active_batch;
    IUnknown *dcomp_device;
};

/* Helpers in visual.c */
HRESULT comp_hstring_create(const WCHAR *str, HSTRING *out);
HRESULT comp_get_iids_helper(ULONG count, const IID *const *iids, ULONG *out_count, IID **out_iids);
void comp_object_init(struct comp_object *obj, struct comp_compositor *compositor,
        const WCHAR *class_name,
        HRESULT (*qi)(struct comp_object *, REFIID, void **),
        void (*close_fn)(struct comp_object *),
        void (*destroy)(struct comp_object *));
HRESULT comp_object_qi(struct comp_object *obj, REFIID iid, void **out);
ULONG comp_object_addref(struct comp_object *obj);
ULONG comp_object_release(struct comp_object *obj);
HRESULT comp_object_get_runtime_class_name(struct comp_object *obj, HSTRING *out);
HRESULT comp_object_get_trust_level(struct comp_object *obj, TrustLevel *out);

/* PropertySet */
HRESULT comp_property_set_create(struct comp_compositor *compositor,
        ICompositionPropertySet **out);
struct comp_property_set *comp_property_set_create_internal(struct comp_compositor *compositor);

/* Visuals, Clips, Geometries, Shapes, Shadows, Lights (visual.c) */
HRESULT comp_container_visual_create(struct comp_compositor *compositor, IContainerVisual **out);
HRESULT comp_sprite_visual_create(struct comp_compositor *compositor, ISpriteVisual **out);
HRESULT comp_layer_visual_create(struct comp_compositor *compositor, ILayerVisual **out);
HRESULT comp_shape_visual_create(struct comp_compositor *compositor, IShapeVisual **out);
HRESULT comp_redirect_visual_create(struct comp_compositor *compositor, IVisual *source, IRedirectVisual **out);
HRESULT comp_visual_unordered_collection_create(struct comp_compositor *compositor, IVisualUnorderedCollection **out);
HRESULT comp_inset_clip_create(struct comp_compositor *compositor,
        FLOAT left, FLOAT top, FLOAT right, FLOAT bottom, IInsetClip **out);
HRESULT comp_rectangle_clip_create(struct comp_compositor *compositor,
        FLOAT left, FLOAT top, FLOAT right, FLOAT bottom,
        Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, IRectangleClip **out);
HRESULT comp_geometric_clip_create(struct comp_compositor *compositor,
        ICompositionGeometry *geometry, ICompositionGeometricClip **out);
HRESULT comp_rectangle_geometry_create(struct comp_compositor *compositor, ICompositionRectangleGeometry **out);
HRESULT comp_rounded_rectangle_geometry_create(struct comp_compositor *compositor, ICompositionRoundedRectangleGeometry **out);
HRESULT comp_ellipse_geometry_create(struct comp_compositor *compositor, ICompositionEllipseGeometry **out);
HRESULT comp_line_geometry_create(struct comp_compositor *compositor, ICompositionLineGeometry **out);
HRESULT comp_path_geometry_create(struct comp_compositor *compositor, ICompositionPath *path, ICompositionPathGeometry **out);
HRESULT comp_path_create(IGeometrySource2D *source, ICompositionPath **out);
HRESULT comp_sprite_shape_create(struct comp_compositor *compositor, ICompositionGeometry *geometry, ICompositionSpriteShape **out);
HRESULT comp_container_shape_create(struct comp_compositor *compositor, ICompositionContainerShape **out);
HRESULT comp_viewbox_create(struct comp_compositor *compositor, ICompositionViewBox **out);
HRESULT comp_drop_shadow_create(struct comp_compositor *compositor, IDropShadow **out);
HRESULT comp_ambient_light_create(struct comp_compositor *compositor, IAmbientLight **out);
HRESULT comp_distant_light_create(struct comp_compositor *compositor, IDistantLight **out);
HRESULT comp_point_light_create(struct comp_compositor *compositor, IPointLight **out);
HRESULT comp_spot_light_create(struct comp_compositor *compositor, ISpotLight **out);

/* Brushes, Effects, GraphicsDevice, Surfaces (brush_surface.c) */
HRESULT comp_color_brush_create(struct comp_compositor *compositor, Color color, ICompositionColorBrush **out);
HRESULT comp_surface_brush_create(struct comp_compositor *compositor, ICompositionSurface *surface, ICompositionSurfaceBrush **out);
HRESULT comp_backdrop_brush_create(struct comp_compositor *compositor, UINT kind, ICompositionBackdropBrush **out);
HRESULT comp_mask_brush_create(struct comp_compositor *compositor, ICompositionMaskBrush **out);
HRESULT comp_nine_grid_brush_create(struct comp_compositor *compositor, ICompositionNineGridBrush **out);
HRESULT comp_linear_gradient_brush_create(struct comp_compositor *compositor, ICompositionLinearGradientBrush **out);
HRESULT comp_radial_gradient_brush_create(struct comp_compositor *compositor, ICompositionRadialGradientBrush **out);
HRESULT comp_color_gradient_stop_create(struct comp_compositor *compositor, FLOAT offset, Color color, ICompositionColorGradientStop **out);
HRESULT comp_effect_factory_create(struct comp_compositor *compositor, IGraphicsEffect *effect,
        IIterable_HSTRING *animatable, ICompositionEffectFactory **out);
HRESULT comp_effect_source_parameter_create(HSTRING name, ICompositionEffectSourceParameter **out);
HRESULT comp_scene_lighting_effect_create(ISceneLightingEffect **out);
HRESULT comp_graphics_device_create(struct comp_compositor *compositor, IUnknown *rendering_device,
        ICompositionGraphicsDevice **out);
HRESULT comp_surface_for_swapchain_create(struct comp_compositor *compositor, IUnknown *swapchain,
        ICompositionSurface **out);
HRESULT comp_surface_for_handle_create(struct comp_compositor *compositor, HANDLE handle,
        ICompositionSurface **out);
HRESULT comp_visual_surface_create(struct comp_compositor *compositor, ICompositionVisualSurface **out);
HRESULT comp_texture_create(struct comp_compositor *compositor, IUnknown *d3d_texture, ICompositionTexture **out);

/* Animations, Easing, Batches (animation.c) */
void comp_animation_apply_initial(struct comp_object *obj, const WCHAR *prop_name,
        ICompositionAnimation *animation);
void comp_scoped_batch_record_animation(struct comp_object *obj, HSTRING prop_name,
        ICompositionAnimation *animation);
BOOL comp_object_eval_active_scalar_animation(struct comp_object *obj, const WCHAR *prop_name,
        FLOAT *out_val);
HRESULT comp_scalar_kf_anim_create(struct comp_compositor *compositor, IScalarKeyFrameAnimation **out);
HRESULT comp_vector2_kf_anim_create(struct comp_compositor *compositor, IVector2KeyFrameAnimation **out);
HRESULT comp_vector3_kf_anim_create(struct comp_compositor *compositor, IVector3KeyFrameAnimation **out);
HRESULT comp_vector4_kf_anim_create(struct comp_compositor *compositor, IVector4KeyFrameAnimation **out);
HRESULT comp_color_kf_anim_create(struct comp_compositor *compositor, IColorKeyFrameAnimation **out);
HRESULT comp_boolean_kf_anim_create(struct comp_compositor *compositor, IBooleanKeyFrameAnimation **out);
HRESULT comp_quaternion_kf_anim_create(struct comp_compositor *compositor, IQuaternionKeyFrameAnimation **out);
HRESULT comp_path_kf_anim_create(struct comp_compositor *compositor, IPathKeyFrameAnimation **out);
HRESULT comp_expression_anim_create(struct comp_compositor *compositor, HSTRING expression, IExpressionAnimation **out);
HRESULT comp_animation_group_create(struct comp_compositor *compositor, ICompositionAnimationGroup **out);
HRESULT comp_implicit_anim_collection_create(struct comp_compositor *compositor, IImplicitAnimationCollection **out);
HRESULT comp_animation_controller_create(struct comp_compositor *compositor, IAnimationController **out);
HRESULT comp_animation_property_info_create(struct comp_compositor *compositor, IAnimationPropertyInfo **out);
HRESULT comp_spring_scalar_anim_create(struct comp_compositor *compositor, ISpringScalarNaturalMotionAnimation **out);
HRESULT comp_spring_vector2_anim_create(struct comp_compositor *compositor, ISpringVector2NaturalMotionAnimation **out);
HRESULT comp_spring_vector3_anim_create(struct comp_compositor *compositor, ISpringVector3NaturalMotionAnimation **out);
HRESULT comp_bounce_scalar_anim_create(struct comp_compositor *compositor, IBounceScalarNaturalMotionAnimation **out);
HRESULT comp_bounce_vector2_anim_create(struct comp_compositor *compositor, IBounceVector2NaturalMotionAnimation **out);
HRESULT comp_bounce_vector3_anim_create(struct comp_compositor *compositor, IBounceVector3NaturalMotionAnimation **out);
HRESULT comp_linear_easing_create(struct comp_compositor *compositor, ILinearEasingFunction **out);
HRESULT comp_cubic_bezier_easing_create(struct comp_compositor *compositor, Vector2 p1, Vector2 p2, ICubicBezierEasingFunction **out);
HRESULT comp_step_easing_create(struct comp_compositor *compositor, INT32 step_count, IStepEasingFunction **out);
HRESULT comp_back_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, FLOAT amp, IBackEasingFunction **out);
HRESULT comp_bounce_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, INT32 bounces, FLOAT bounciness, IBounceEasingFunction **out);
HRESULT comp_circle_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, ICircleEasingFunction **out);
HRESULT comp_elastic_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, INT32 osc, FLOAT spring, IElasticEasingFunction **out);
HRESULT comp_exponential_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, FLOAT exp, IExponentialEasingFunction **out);
HRESULT comp_power_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, FLOAT power, IPowerEasingFunction **out);
HRESULT comp_sine_easing_create(struct comp_compositor *compositor, CompositionEasingFunctionMode mode, ISineEasingFunction **out);
HRESULT comp_scoped_batch_create(struct comp_compositor *compositor, CompositionBatchTypes type, ICompositionScopedBatch **out);
HRESULT comp_commit_batch_create(struct comp_compositor *compositor, CompositionBatchTypes type, ICompositionCommitBatch **out);

/* Compositor, Targets, Capabilities, UIContext/UIContentRoot (compositor.c) */
struct comp_compositor *comp_compositor_from_iface(ICompositor *iface);
HRESULT comp_compositor_create(ICompositor **out);
HRESULT comp_async_action_create_completed(IDispatcherQueue *dq, IAsyncAction **out);
HRESULT comp_target_create(struct comp_compositor *compositor, HWND hwnd, BOOL is_topmost,
        BOOL is_desktop, ICompositionTarget **out);

/* Activation factories */
extern IActivationFactory *compositor_factory;
extern IActivationFactory *composition_capabilities_factory;
extern IActivationFactory *composition_object_factory;
extern IActivationFactory *composition_easing_function_factory;
extern IActivationFactory *composition_effect_source_parameter_factory;
extern IActivationFactory *composition_path_factory;
extern IActivationFactory *expression_animation_factory;
extern IActivationFactory *animation_controller_factory;
extern IActivationFactory *scene_lighting_effect_factory;
extern IActivationFactory *interaction_tracker_factory;
extern IActivationFactory *visual_interaction_source_factory;
extern IActivationFactory *interaction_tracker_inertia_resting_value_factory;
extern IActivationFactory *composition_conditional_value_factory;
extern IActivationFactory *ui_context_factory;
extern IActivationFactory *ui_content_root_factory;

#endif /* __WINE_DCOMP_PRIVATE_H */
