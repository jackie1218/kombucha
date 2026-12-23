/* WinRT Windows.UI.Xaml.Media.Animation Implementation
 * (Timeline, Storyboard, DoubleAnimation, ColorAnimation, KeyFrame animations,
 *  EasingFunctionBase, Transition, NavigationTransitionInfo, ConnectedAnimation)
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

#include "media_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * Collections: Timeline, Transition, ObjectKeyFrame, DoubleKeyFrame, ColorKeyFrame
 * ============================================================================ */
DEFINE_XAML_COM_VECTOR( tlcol, ITimeline, IVector_Timeline, IVectorView_Timeline,
                        IIterable_Timeline, IIterator_Timeline,
                        RuntimeClass_Windows_UI_Xaml_Media_Animation_TimelineCollection )

DEFINE_XAML_COM_VECTOR( trcol, ITransition, IVector_Transition, IVectorView_Transition,
                        IIterable_Transition, IIterator_Transition,
                        RuntimeClass_Windows_UI_Xaml_Media_Animation_TransitionCollection )

DEFINE_XAML_COM_VECTOR( okfcol, IObjectKeyFrame, IVector_ObjectKeyFrame, IVectorView_ObjectKeyFrame,
                        IIterable_ObjectKeyFrame, IIterator_ObjectKeyFrame,
                        RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrameCollection )

DEFINE_XAML_COM_VECTOR( dkfcol, IDoubleKeyFrame, IVector_DoubleKeyFrame, IVectorView_DoubleKeyFrame,
                        IIterable_DoubleKeyFrame, IIterator_DoubleKeyFrame,
                        RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleKeyFrameCollection )

DEFINE_XAML_COM_VECTOR( ckfcol, IColorKeyFrame, IVector_ColorKeyFrame, IVectorView_ColorKeyFrame,
                        IIterable_ColorKeyFrame, IIterator_ColorKeyFrame,
                        RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorKeyFrameCollection )

static HRESULT WINAPI anim_af_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}

static HRESULT WINAPI tlcol_f_Activate( IActivationFactory *i, IInspectable **out )
{ IVector_Timeline *v = NULL; HRESULT hr = tlcol_create( &v ); *out = (IInspectable *)v; return hr; }
static const IActivationFactoryVtbl tlcol_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tlcol_f_Activate };
static IActivationFactory tlcol_factory = { &tlcol_f_vtbl };

static HRESULT WINAPI trcol_f_Activate( IActivationFactory *i, IInspectable **out )
{ IVector_Transition *v = NULL; HRESULT hr = trcol_create( &v ); *out = (IInspectable *)v; return hr; }
static const IActivationFactoryVtbl trcol_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, trcol_f_Activate };
static IActivationFactory trcol_factory = { &trcol_f_vtbl };

static HRESULT WINAPI okfcol_f_Activate( IActivationFactory *i, IInspectable **out )
{ IVector_ObjectKeyFrame *v = NULL; HRESULT hr = okfcol_create( &v ); *out = (IInspectable *)v; return hr; }
static const IActivationFactoryVtbl okfcol_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, okfcol_f_Activate };
static IActivationFactory okfcol_factory = { &okfcol_f_vtbl };

static HRESULT WINAPI dkfcol_f_Activate( IActivationFactory *i, IInspectable **out )
{ IVector_DoubleKeyFrame *v = NULL; HRESULT hr = dkfcol_create( &v ); *out = (IInspectable *)v; return hr; }
static const IActivationFactoryVtbl dkfcol_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dkfcol_f_Activate };
static IActivationFactory dkfcol_factory = { &dkfcol_f_vtbl };

static HRESULT WINAPI ckfcol_f_Activate( IActivationFactory *i, IInspectable **out )
{ IVector_ColorKeyFrame *v = NULL; HRESULT hr = ckfcol_create( &v ); *out = (IInspectable *)v; return hr; }
static const IActivationFactoryVtbl ckfcol_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ckfcol_f_Activate };
static IActivationFactory ckfcol_factory = { &ckfcol_f_vtbl };

/* ============================================================================
 * Dependency Properties for Animation
 * ============================================================================ */
static IDependencyProperty *dp_ease_mode;
static IDependencyProperty *dp_tl_auto_reverse;
static IDependencyProperty *dp_tl_begin_time;
static IDependencyProperty *dp_tl_duration;
static IDependencyProperty *dp_tl_speed_ratio;
static IDependencyProperty *dp_tl_fill_behavior;
static IDependencyProperty *dp_tl_repeat_behavior;
static IDependencyProperty *dp_sb_target_property;
static IDependencyProperty *dp_sb_target_name;
static IDependencyProperty *dp_da_from;
static IDependencyProperty *dp_da_to;
static IDependencyProperty *dp_da_by;
static IDependencyProperty *dp_da_easing;
static IDependencyProperty *dp_da_enable_dep;
static IDependencyProperty *dp_ca_from;
static IDependencyProperty *dp_ca_to;
static IDependencyProperty *dp_ca_by;
static IDependencyProperty *dp_ca_easing;
static IDependencyProperty *dp_ca_enable_dep;
static IDependencyProperty *dp_okf_value;
static IDependencyProperty *dp_okf_keytime;
static IDependencyProperty *dp_oaukf_enable_dep;
static IDependencyProperty *dp_daukf_enable_dep;
static IDependencyProperty *dp_caukf_enable_dep;
static IDependencyProperty *dp_enti_is_target;
static IDependencyProperty *dp_snti_effect;

static boolean g_allow_dependent_animations = TRUE;

/* ============================================================================
 * EasingFunctionBase & Concrete Easing Curves
 * ============================================================================ */
enum easing_curve_kind
{
    EASE_CUBIC = 0,
    EASE_QUADRATIC,
    EASE_CIRCLE,
    EASE_EXPONENTIAL,
    EASE_SINE,
};

struct xaml_easing
{
    struct xaml_object obj;
    IEasingFunctionBase IEasingFunctionBase_iface;
    EasingMode mode;
    enum easing_curve_kind kind;
};

static inline struct xaml_easing *ease_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_easing, obj ); }

static DOUBLE ease_in_core( enum easing_curve_kind kind, DOUBLE t )
{
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    switch (kind)
    {
    case EASE_QUADRATIC:   return t * t;
    case EASE_CIRCLE:      return 1.0 - sqrt( 1.0 - t * t );
    case EASE_EXPONENTIAL: return (exp( 2.0 * t ) - 1.0) / (exp( 2.0 ) - 1.0);
    case EASE_SINE:        return 1.0 - sin( M_PI * 0.5 * (1.0 - t) );
    case EASE_CUBIC:
    default:               return t * t * t;
    }
}

static const GUID IID_ISineEase =
    { 0xa9382962, 0x230b, 0x49da, { 0x9e, 0x0d, 0x66, 0x49, 0x87, 0x89, 0x23, 0x43 } };

static HRESULT ease_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IEasingFunctionBase )) { *out = &ease_from_obj( o )->IEasingFunctionBase_iface; return S_OK; }
    if (ease_from_obj( o )->kind == EASE_SINE && IsEqualGUID( r, &IID_ISineEase ))
    {
        *out = &ease_from_obj( o )->IEasingFunctionBase_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks ease_hooks =
{ &xaml_dependency_object_hooks, ease_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( ease, IEasingFunctionBase, struct xaml_easing, &impl->obj )
static HRESULT WINAPI ease_get_Mode( IEasingFunctionBase *i, EasingMode *v ) { *v = impl_from_IEasingFunctionBase( i )->mode; return S_OK; }
static HRESULT WINAPI ease_put_Mode( IEasingFunctionBase *i, EasingMode v ) { impl_from_IEasingFunctionBase( i )->mode = v; return S_OK; }
static HRESULT WINAPI ease_Ease( IEasingFunctionBase *i, DOUBLE t, DOUBLE *res )
{
    struct xaml_easing *e = impl_from_IEasingFunctionBase( i );
    if (!res) return E_POINTER;
    if (e->mode == EasingMode_EaseIn) *res = ease_in_core( e->kind, t );
    else if (e->mode == EasingMode_EaseOut) *res = 1.0 - ease_in_core( e->kind, 1.0 - t );
    else if (t < 0.5) *res = 0.5 * ease_in_core( e->kind, t * 2.0 );
    else *res = 0.5 * (1.0 - ease_in_core( e->kind, (1.0 - t) * 2.0 )) + 0.5;
    return S_OK;
}
static const IEasingFunctionBaseVtbl ease_vtbl =
{ ease_QueryInterface, ease_AddRef, ease_Release, ease_GetIids, ease_GetRuntimeClassName, ease_GetTrustLevel, ease_get_Mode, ease_put_Mode, ease_Ease };

static HRESULT create_easing( enum easing_curve_kind kind, const WCHAR *rclass, IInspectable **out )
{
    struct xaml_easing *e = calloc( 1, sizeof(*e) );
    if (!e) return E_OUTOFMEMORY;
    xaml_object_init( &e->obj, XAML_CLASS_EASING_FUNCTION_BASE, rclass, &ease_hooks, NULL );
    e->IEasingFunctionBase_iface.lpVtbl = &ease_vtbl;
    e->mode = EasingMode_EaseOut;
    e->kind = kind;
    *out = (IInspectable *)&e->IEasingFunctionBase_iface;
    return S_OK;
}

struct ease_factory { IActivationFactory IActivationFactory_iface; IEasingFunctionBaseFactory IEasingFunctionBaseFactory_iface; IEasingFunctionBaseStatics IEasingFunctionBaseStatics_iface; };
static inline struct ease_factory *easef_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ease_factory, IActivationFactory_iface ); }
static HRESULT WINAPI easef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ease_factory *f = easef_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IEasingFunctionBaseFactory )) { *o = &f->IEasingFunctionBaseFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IEasingFunctionBaseStatics )) { *o = &f->IEasingFunctionBaseStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl easef_vtbl =
{ easef_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( easef_cf, IEasingFunctionBaseFactory, struct ease_factory, IActivationFactory_iface )
static const IEasingFunctionBaseFactoryVtbl easef_cf_vtbl =
{ easef_cf_QueryInterface, easef_cf_AddRef, easef_cf_Release, easef_cf_GetIids, easef_cf_GetRuntimeClassName, easef_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( easef_st, IEasingFunctionBaseStatics, struct ease_factory, IActivationFactory_iface )
static HRESULT WINAPI easef_st_Mode( IEasingFunctionBaseStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ease_mode, v ); }
static const IEasingFunctionBaseStaticsVtbl easef_st_vtbl =
{ easef_st_QueryInterface, easef_st_AddRef, easef_st_Release, easef_st_GetIids, easef_st_GetRuntimeClassName, easef_st_GetTrustLevel, easef_st_Mode };
static struct ease_factory ease_factory_inst = { { &easef_vtbl }, { &easef_cf_vtbl }, { &easef_st_vtbl } };

/* Concrete fallback easing factories */
static HRESULT WINAPI cubic_f_Act( IActivationFactory *i, IInspectable **o ) { return create_easing( EASE_CUBIC, L"Windows.UI.Xaml.Media.Animation.CubicEase", o ); }
static HRESULT WINAPI quad_f_Act( IActivationFactory *i, IInspectable **o ) { return create_easing( EASE_QUADRATIC, L"Windows.UI.Xaml.Media.Animation.QuadraticEase", o ); }
static HRESULT WINAPI circ_f_Act( IActivationFactory *i, IInspectable **o ) { return create_easing( EASE_CIRCLE, L"Windows.UI.Xaml.Media.Animation.CircleEase", o ); }
static HRESULT WINAPI exp_f_Act( IActivationFactory *i, IInspectable **o ) { return create_easing( EASE_EXPONENTIAL, L"Windows.UI.Xaml.Media.Animation.ExponentialEase", o ); }
static HRESULT WINAPI sine_f_Act( IActivationFactory *i, IInspectable **o ) { return create_easing( EASE_SINE, L"Windows.UI.Xaml.Media.Animation.SineEase", o ); }
static const IActivationFactoryVtbl cubic_f_vtbl = { anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, cubic_f_Act };
static const IActivationFactoryVtbl quad_f_vtbl = { anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, quad_f_Act };
static const IActivationFactoryVtbl circ_f_vtbl = { anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, circ_f_Act };
static const IActivationFactoryVtbl exp_f_vtbl = { anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, exp_f_Act };
static const IActivationFactoryVtbl sine_f_vtbl = { anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sine_f_Act };
static IActivationFactory cubic_ease_factory = { &cubic_f_vtbl };
static IActivationFactory quad_ease_factory = { &quad_f_vtbl };
static IActivationFactory circ_ease_factory = { &circ_f_vtbl };
static IActivationFactory exp_ease_factory = { &exp_f_vtbl };
static IActivationFactory sine_ease_factory = { &sine_f_vtbl };

/* ============================================================================
 * Transition & Theme Transitions
 * ============================================================================ */
struct xaml_transition
{
    struct xaml_object obj;
    ITransition ITransition_iface;
};
static inline struct xaml_transition *tr_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_transition, obj ); }
static HRESULT tr_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_ITransition )) { *out = &tr_from_obj( o )->ITransition_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks tr_hooks =
{ &xaml_dependency_object_hooks, tr_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( tr, ITransition, struct xaml_transition, &impl->obj )
static const ITransitionVtbl tr_vtbl =
{ tr_QueryInterface, tr_AddRef, tr_Release, tr_GetIids, tr_GetRuntimeClassName, tr_GetTrustLevel };

static HRESULT WINAPI tr_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transition *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    xaml_object_init( &t->obj, XAML_CLASS_TRANSITION, RuntimeClass_Windows_UI_Xaml_Media_Animation_Transition, &tr_hooks, NULL );
    t->ITransition_iface.lpVtbl = &tr_vtbl;
    *out = (IInspectable *)&t->ITransition_iface;
    return S_OK;
}
static const IActivationFactoryVtbl tr_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tr_f_Activate };
static IActivationFactory transition_factory = { &tr_f_vtbl };

/* ============================================================================
 * KeyFrames: ObjectKeyFrame, DiscreteObjectKeyFrame, DoubleKeyFrame, ColorKeyFrame
 * ============================================================================ */
struct xaml_keyframe
{
    struct xaml_object obj;
    IObjectKeyFrame IObjectKeyFrame_iface;
    IDiscreteObjectKeyFrame IDiscreteObjectKeyFrame_iface;
    IDoubleKeyFrame IDoubleKeyFrame_iface;
    IColorKeyFrame IColorKeyFrame_iface;

    KeyTime key_time;
    IInspectable *obj_value;
    DOUBLE dbl_value;
    Color color_value;
};

static inline struct xaml_keyframe *kf_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_keyframe, obj ); }

static HRESULT kf_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_keyframe *k = kf_from_obj( o );
    if ((o->class_id == XAML_CLASS_OBJECT_KEY_FRAME || o->class_id == XAML_CLASS_DISCRETE_OBJECT_KEY_FRAME) &&
        IsEqualGUID( r, &IID_IObjectKeyFrame ))
    { *out = &k->IObjectKeyFrame_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DISCRETE_OBJECT_KEY_FRAME && IsEqualGUID( r, &IID_IDiscreteObjectKeyFrame ))
    { *out = &k->IDiscreteObjectKeyFrame_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DOUBLE_KEY_FRAME && IsEqualGUID( r, &IID_IDoubleKeyFrame ))
    { *out = &k->IDoubleKeyFrame_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_COLOR_KEY_FRAME && IsEqualGUID( r, &IID_IColorKeyFrame ))
    { *out = &k->IColorKeyFrame_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void kf_destroy_hook( struct xaml_object *o )
{
    struct xaml_keyframe *k = kf_from_obj( o );
    if (k->obj_value) IInspectable_Release( k->obj_value );
}

static HRESULT kf_set_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_keyframe *k = kf_from_obj( o );
    if (!wcscmp( name, L"Value" ))
    {
        if (o->class_id == XAML_CLASS_OBJECT_KEY_FRAME || o->class_id == XAML_CLASS_DISCRETE_OBJECT_KEY_FRAME)
        {
            if (k->obj_value) IInspectable_Release( k->obj_value );
            k->obj_value = val;
            if (val) IInspectable_AddRef( val );
            return S_OK;
        }
        if (o->class_id == XAML_CLASS_DOUBLE_KEY_FRAME)
        {
            DOUBLE d;
            if (SUCCEEDED(xaml_unbox_double( val, &d ))) { k->dbl_value = d; return S_OK; }
        }
        if (o->class_id == XAML_CLASS_COLOR_KEY_FRAME)
        {
            Color c;
            if (SUCCEEDED(xaml_unbox_color( val, &c ))) { k->color_value = c; return S_OK; }
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks kf_hooks =
{ &xaml_dependency_object_hooks, kf_qi_hook, kf_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, kf_set_prop_hook, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( okf, IObjectKeyFrame, struct xaml_keyframe, &impl->obj )
static HRESULT WINAPI okf_get_Value( IObjectKeyFrame *i, IInspectable **v )
{ struct xaml_keyframe *k = impl_from_IObjectKeyFrame( i ); *v = k->obj_value; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI okf_put_Value( IObjectKeyFrame *i, IInspectable *v )
{ struct xaml_keyframe *k = impl_from_IObjectKeyFrame( i ); if (k->obj_value) IInspectable_Release( k->obj_value ); k->obj_value = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI okf_get_KeyTime( IObjectKeyFrame *i, KeyTime *v ) { *v = impl_from_IObjectKeyFrame( i )->key_time; return S_OK; }
static HRESULT WINAPI okf_put_KeyTime( IObjectKeyFrame *i, KeyTime v ) { impl_from_IObjectKeyFrame( i )->key_time = v; return S_OK; }
static const IObjectKeyFrameVtbl okf_vtbl =
{ okf_QueryInterface, okf_AddRef, okf_Release, okf_GetIids, okf_GetRuntimeClassName, okf_GetTrustLevel, okf_get_Value, okf_put_Value, okf_get_KeyTime, okf_put_KeyTime };

DEFINE_XAML_IINSPECTABLE( dokf, IDiscreteObjectKeyFrame, struct xaml_keyframe, &impl->obj )
static const IDiscreteObjectKeyFrameVtbl dokf_vtbl =
{ dokf_QueryInterface, dokf_AddRef, dokf_Release, dokf_GetIids, dokf_GetRuntimeClassName, dokf_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( dkf, IDoubleKeyFrame, struct xaml_keyframe, &impl->obj )
static HRESULT WINAPI dkf_get_Value( IDoubleKeyFrame *i, DOUBLE *v ) { *v = impl_from_IDoubleKeyFrame( i )->dbl_value; return S_OK; }
static HRESULT WINAPI dkf_put_Value( IDoubleKeyFrame *i, DOUBLE v ) { impl_from_IDoubleKeyFrame( i )->dbl_value = v; return S_OK; }
static HRESULT WINAPI dkf_get_KeyTime( IDoubleKeyFrame *i, KeyTime *v ) { *v = impl_from_IDoubleKeyFrame( i )->key_time; return S_OK; }
static HRESULT WINAPI dkf_put_KeyTime( IDoubleKeyFrame *i, KeyTime v ) { impl_from_IDoubleKeyFrame( i )->key_time = v; return S_OK; }
static const IDoubleKeyFrameVtbl dkf_vtbl =
{ dkf_QueryInterface, dkf_AddRef, dkf_Release, dkf_GetIids, dkf_GetRuntimeClassName, dkf_GetTrustLevel, dkf_get_Value, dkf_put_Value, dkf_get_KeyTime, dkf_put_KeyTime };

DEFINE_XAML_IINSPECTABLE( ckf, IColorKeyFrame, struct xaml_keyframe, &impl->obj )
static HRESULT WINAPI ckf_get_Value( IColorKeyFrame *i, Color *v ) { *v = impl_from_IColorKeyFrame( i )->color_value; return S_OK; }
static HRESULT WINAPI ckf_put_Value( IColorKeyFrame *i, Color v ) { impl_from_IColorKeyFrame( i )->color_value = v; return S_OK; }
static HRESULT WINAPI ckf_get_KeyTime( IColorKeyFrame *i, KeyTime *v ) { *v = impl_from_IColorKeyFrame( i )->key_time; return S_OK; }
static HRESULT WINAPI ckf_put_KeyTime( IColorKeyFrame *i, KeyTime v ) { impl_from_IColorKeyFrame( i )->key_time = v; return S_OK; }
static const IColorKeyFrameVtbl ckf_vtbl =
{ ckf_QueryInterface, ckf_AddRef, ckf_Release, ckf_GetIids, ckf_GetRuntimeClassName, ckf_GetTrustLevel, ckf_get_Value, ckf_put_Value, ckf_get_KeyTime, ckf_put_KeyTime };

static struct xaml_keyframe *kf_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_keyframe *k = calloc( 1, sizeof(*k) );
    if (!k) return NULL;
    xaml_object_init( &k->obj, cid, rclass, &kf_hooks, outer );
    k->IObjectKeyFrame_iface.lpVtbl = &okf_vtbl;
    k->IDiscreteObjectKeyFrame_iface.lpVtbl = &dokf_vtbl;
    k->IDoubleKeyFrame_iface.lpVtbl = &dkf_vtbl;
    k->IColorKeyFrame_iface.lpVtbl = &ckf_vtbl;
    return k;
}

struct okf_factory { IActivationFactory IActivationFactory_iface; IObjectKeyFrameFactory IObjectKeyFrameFactory_iface; IObjectKeyFrameStatics IObjectKeyFrameStatics_iface; };
static inline struct okf_factory *okff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct okf_factory, IActivationFactory_iface ); }
static HRESULT WINAPI okff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct okf_factory *f = okff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IObjectKeyFrameFactory )) { *o = &f->IObjectKeyFrameFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IObjectKeyFrameStatics )) { *o = &f->IObjectKeyFrameStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl okff_vtbl =
{ okff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( okff_cf, IObjectKeyFrameFactory, struct okf_factory, IActivationFactory_iface )
static HRESULT WINAPI okff_cf_Create( IObjectKeyFrameFactory *i, IInspectable *outer, IInspectable **inner, IObjectKeyFrame **out )
{
    struct xaml_keyframe *k;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    k = kf_alloc( XAML_CLASS_OBJECT_KEY_FRAME, RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrame, outer );
    if (!k) return E_OUTOFMEMORY;
    if (inner) { *inner = &k->obj.inner_inspectable; *out = &k->IObjectKeyFrame_iface; IInspectable_AddRef( k->obj.outer ); }
    else *out = &k->IObjectKeyFrame_iface;
    return S_OK;
}
static const IObjectKeyFrameFactoryVtbl okff_cf_vtbl =
{ okff_cf_QueryInterface, okff_cf_AddRef, okff_cf_Release, okff_cf_GetIids, okff_cf_GetRuntimeClassName, okff_cf_GetTrustLevel, okff_cf_Create };
DEFINE_IINSPECTABLE( okff_st, IObjectKeyFrameStatics, struct okf_factory, IActivationFactory_iface )
static HRESULT WINAPI okff_st_Val( IObjectKeyFrameStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_okf_value, v ); }
static HRESULT WINAPI okff_st_KT( IObjectKeyFrameStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_okf_keytime, v ); }
static const IObjectKeyFrameStaticsVtbl okff_st_vtbl =
{ okff_st_QueryInterface, okff_st_AddRef, okff_st_Release, okff_st_GetIids, okff_st_GetRuntimeClassName, okff_st_GetTrustLevel, okff_st_Val, okff_st_KT };
static struct okf_factory okf_factory_inst = { { &okff_vtbl }, { &okff_cf_vtbl }, { &okff_st_vtbl } };

static HRESULT WINAPI dokf_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_keyframe *k = kf_alloc( XAML_CLASS_DISCRETE_OBJECT_KEY_FRAME, RuntimeClass_Windows_UI_Xaml_Media_Animation_DiscreteObjectKeyFrame, NULL );
    if (!k) return E_OUTOFMEMORY;
    *out = (IInspectable *)&k->IDiscreteObjectKeyFrame_iface;
    return S_OK;
}
static const IActivationFactoryVtbl dokf_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dokf_f_Activate };
static IActivationFactory dokf_factory = { &dokf_f_vtbl };

static HRESULT WINAPI dkf_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_keyframe *k = kf_alloc( XAML_CLASS_DOUBLE_KEY_FRAME, RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleKeyFrame, NULL );
    if (!k) return E_OUTOFMEMORY;
    *out = (IInspectable *)&k->IDoubleKeyFrame_iface;
    return S_OK;
}
static const IActivationFactoryVtbl dkf_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dkf_f_Activate };
static IActivationFactory dkf_factory = { &dkf_f_vtbl };

static HRESULT WINAPI ckf_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_keyframe *k = kf_alloc( XAML_CLASS_COLOR_KEY_FRAME, RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorKeyFrame, NULL );
    if (!k) return E_OUTOFMEMORY;
    *out = (IInspectable *)&k->IColorKeyFrame_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ckf_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ckf_f_Activate };
static IActivationFactory ckf_factory = { &ckf_f_vtbl };

/* ============================================================================
 * Timeline Hierarchy: Timeline, Storyboard, DoubleAnimation, ColorAnimation,
 *                     ObjectAnimationUsingKeyFrames, DoubleAnimationUsingKeyFrames,
 *                     ColorAnimationUsingKeyFrames
 * ============================================================================ */
struct xaml_timeline
{
    struct xaml_object obj;
    ITimeline ITimeline_iface;
    IStoryboard IStoryboard_iface;
    IDoubleAnimation IDoubleAnimation_iface;
    IColorAnimation IColorAnimation_iface;
    IObjectAnimationUsingKeyFrames IObjectAnimationUsingKeyFrames_iface;
    IDoubleAnimationUsingKeyFrames IDoubleAnimationUsingKeyFrames_iface;
    IColorAnimationUsingKeyFrames IColorAnimationUsingKeyFrames_iface;

    /* Timeline base */
    boolean auto_reverse;
    IReference_TimeSpan *begin_time;
    Duration duration;
    DOUBLE speed_ratio;
    FillBehavior fill_behavior;
    RepeatBehavior repeat_behavior;
    struct xaml_event_list ev_completed;

    /* Attached Storyboard targeting */
    HSTRING target_name;
    HSTRING target_property;
    IDependencyObject *target_obj;

    /* Storyboard state */
    IVector_Timeline *children;
    ClockState clock_state;
    TimeSpan current_time;

    /* DoubleAnimation / ColorAnimation */
    IReference_DOUBLE *dbl_from;
    IReference_DOUBLE *dbl_to;
    IReference_DOUBLE *dbl_by;
    IReference_Color *clr_from;
    IReference_Color *clr_to;
    IReference_Color *clr_by;
    IEasingFunctionBase *easing;
    boolean enable_dependent;

    /* KeyFrame collections */
    IVector_ObjectKeyFrame *obj_keyframes;
    IVector_DoubleKeyFrame *dbl_keyframes;
    IVector_ColorKeyFrame *clr_keyframes;
};

static inline struct xaml_timeline *tl_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_timeline, obj ); }

static void tl_fire_completed( struct xaml_timeline *tl )
{
    struct xaml_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &tl->ev_completed.handlers, struct xaml_event_entry, entry )
    {
        IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)e->handler;
        if (h) IEventHandler_IInspectable_Invoke( h, tl->obj.outer, NULL );
    }
}

static void tl_apply_final_value_in_scope( struct xaml_timeline *tl, struct xaml_uielement *scope_root )
{
    HSTRING prop_hs = NULL, name_hs = NULL;
    const WCHAR *raw_prop = NULL;
    WCHAR prop_buf[128];
    const WCHAR *prop = NULL;
    IInspectable *target = NULL;
    BOOL rel_target = FALSE;
    IInspectable *final_val = NULL;

    if (tl->target_property)
    {
        raw_prop = WindowsGetStringRawBuffer( tl->target_property, NULL );
    }
    else if (dp_sb_target_property)
    {
        IInspectable *pv = NULL;
        if (SUCCEEDED(xaml_object_get_value( &tl->obj, dp_sb_target_property, &pv )) && pv)
        {
            if (SUCCEEDED(xaml_unbox_string( pv, &prop_hs )) && prop_hs)
                raw_prop = WindowsGetStringRawBuffer( prop_hs, NULL );
            IInspectable_Release( pv );
        }
    }
    if (!raw_prop || !*raw_prop) goto cleanup;

    /* Normalize attached/qualified property syntax like "(UIElement.Visibility)" -> "Visibility" */
    if (raw_prop[0] == '(')
    {
        const WCHAR *close = wcschr( raw_prop + 1, ')' );
        if (close && close[1] == 0)
        {
            const WCHAR *dot = wcschr( raw_prop + 1, '.' );
            const WCHAR *start = (dot && dot < close) ? dot + 1 : raw_prop + 1;
            size_t len = (size_t)(close - start);
            if (len >= ARRAY_SIZE( prop_buf )) len = ARRAY_SIZE( prop_buf ) - 1;
            memcpy( prop_buf, start, len * sizeof(WCHAR) );
            prop_buf[len] = 0;
            prop = prop_buf;
        }
        else
        {
            /* Multi-step sub-property path like "(Control.Foreground).(SolidColorBrush.Color)" */
            goto cleanup;
        }
    }
    else
    {
        prop = raw_prop;
    }

    if (tl->target_obj)
    {
        target = (IInspectable *)tl->target_obj;
    }
    else
    {
        struct xaml_uielement *search_root = scope_root;
        const WCHAR *tname = NULL;
        if (!search_root)
        {
            struct xaml_window *win = xaml_get_current_window();
            if (win && win->content)
                search_root = xaml_uielement_from_inspectable( (IInspectable *)win->content );
        }
        if (search_root)
        {
            if (tl->target_name)
            {
                tname = WindowsGetStringRawBuffer( tl->target_name, NULL );
            }
            else if (dp_sb_target_name)
            {
                IInspectable *nv = NULL;
                if (SUCCEEDED(xaml_object_get_value( &tl->obj, dp_sb_target_name, &nv )) && nv)
                {
                    if (SUCCEEDED(xaml_unbox_string( nv, &name_hs )) && name_hs)
                        tname = WindowsGetStringRawBuffer( name_hs, NULL );
                    IInspectable_Release( nv );
                }
            }
            if (tname && *tname && SUCCEEDED(xaml_frameworkelement_find_name_walk( search_root, tname, &target )) && target)
                rel_target = TRUE;
        }
    }
    if (!target || !prop || !*prop) goto cleanup;

    if (tl->obj.class_id == XAML_CLASS_DOUBLE_ANIMATION && tl->dbl_to)
    {
        DOUBLE v = 0.0;
        if (SUCCEEDED(IReference_DOUBLE_get_Value( tl->dbl_to, &v )))
            xaml_box_double( v, &final_val );
    }
    else if (tl->obj.class_id == XAML_CLASS_COLOR_ANIMATION && tl->clr_to)
    {
        Color c = { 0, 0, 0, 0 };
        if (SUCCEEDED(IReference_Color_get_Value( tl->clr_to, &c )))
            xaml_box_color( c, &final_val );
    }
    else if (tl->obj.class_id == XAML_CLASS_OBJECT_ANIMATION_USING_KEY_FRAMES && tl->obj_keyframes)
    {
        UINT32 n = 0;
        if (SUCCEEDED(IVector_ObjectKeyFrame_get_Size( tl->obj_keyframes, &n )) && n > 0)
        {
            IObjectKeyFrame *last = NULL;
            if (SUCCEEDED(IVector_ObjectKeyFrame_GetAt( tl->obj_keyframes, n - 1, &last )) && last)
            {
                IObjectKeyFrame_get_Value( last, &final_val );
                IObjectKeyFrame_Release( last );
            }
        }
    }
    else if (tl->obj.class_id == XAML_CLASS_DOUBLE_ANIMATION_USING_KEY_FRAMES && tl->dbl_keyframes)
    {
        UINT32 n = 0;
        if (SUCCEEDED(IVector_DoubleKeyFrame_get_Size( tl->dbl_keyframes, &n )) && n > 0)
        {
            IDoubleKeyFrame *last = NULL;
            if (SUCCEEDED(IVector_DoubleKeyFrame_GetAt( tl->dbl_keyframes, n - 1, &last )) && last)
            {
                DOUBLE v = 0.0;
                if (SUCCEEDED(IDoubleKeyFrame_get_Value( last, &v )))
                    xaml_box_double( v, &final_val );
                IDoubleKeyFrame_Release( last );
            }
        }
    }
    else if (tl->obj.class_id == XAML_CLASS_COLOR_ANIMATION_USING_KEY_FRAMES && tl->clr_keyframes)
    {
        UINT32 n = 0;
        if (SUCCEEDED(IVector_ColorKeyFrame_get_Size( tl->clr_keyframes, &n )) && n > 0)
        {
            IColorKeyFrame *last = NULL;
            if (SUCCEEDED(IVector_ColorKeyFrame_GetAt( tl->clr_keyframes, n - 1, &last )) && last)
            {
                Color c = { 0, 0, 0, 0 };
                if (SUCCEEDED(IColorKeyFrame_get_Value( last, &c )))
                    xaml_box_color( c, &final_val );
                IColorKeyFrame_Release( last );
            }
        }
    }

    if (final_val)
    {
        TRACE( "Storyboard applying %s on %p\n", debugstr_w( prop ), target );
        if (FAILED(xaml_set_property_generic( target, prop, final_val )))
            xaml_xbf_try_metadata_set( NULL, prop, target, final_val );
        IInspectable_Release( final_val );
    }

cleanup:
    if (rel_target && target) IInspectable_Release( target );
    if (prop_hs) WindowsDeleteString( prop_hs );
    if (name_hs) WindowsDeleteString( name_hs );
}

static HRESULT tl_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_timeline *tl = tl_from_obj( o );
    if (IsEqualGUID( r, &IID_ITimeline )) { *out = &tl->ITimeline_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_STORYBOARD && IsEqualGUID( r, &IID_IStoryboard ))
    { *out = &tl->IStoryboard_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DOUBLE_ANIMATION && IsEqualGUID( r, &IID_IDoubleAnimation ))
    { *out = &tl->IDoubleAnimation_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_COLOR_ANIMATION && IsEqualGUID( r, &IID_IColorAnimation ))
    { *out = &tl->IColorAnimation_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_OBJECT_ANIMATION_USING_KEY_FRAMES && IsEqualGUID( r, &IID_IObjectAnimationUsingKeyFrames ))
    { *out = &tl->IObjectAnimationUsingKeyFrames_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DOUBLE_ANIMATION_USING_KEY_FRAMES && IsEqualGUID( r, &IID_IDoubleAnimationUsingKeyFrames ))
    { *out = &tl->IDoubleAnimationUsingKeyFrames_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_COLOR_ANIMATION_USING_KEY_FRAMES && IsEqualGUID( r, &IID_IColorAnimationUsingKeyFrames ))
    { *out = &tl->IColorAnimationUsingKeyFrames_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void tl_destroy_hook( struct xaml_object *o )
{
    struct xaml_timeline *tl = tl_from_obj( o );
    if (tl->begin_time) IReference_TimeSpan_Release( tl->begin_time );
    if (tl->target_name) WindowsDeleteString( tl->target_name );
    if (tl->target_property) WindowsDeleteString( tl->target_property );
    if (tl->target_obj) IDependencyObject_Release( tl->target_obj );
    if (tl->children) IVector_Timeline_Release( tl->children );
    if (tl->dbl_from) IReference_DOUBLE_Release( tl->dbl_from );
    if (tl->dbl_to) IReference_DOUBLE_Release( tl->dbl_to );
    if (tl->dbl_by) IReference_DOUBLE_Release( tl->dbl_by );
    if (tl->clr_from) IReference_Color_Release( tl->clr_from );
    if (tl->clr_to) IReference_Color_Release( tl->clr_to );
    if (tl->clr_by) IReference_Color_Release( tl->clr_by );
    if (tl->easing) IEasingFunctionBase_Release( tl->easing );
    if (tl->obj_keyframes) IVector_ObjectKeyFrame_Release( tl->obj_keyframes );
    if (tl->dbl_keyframes) IVector_DoubleKeyFrame_Release( tl->dbl_keyframes );
    if (tl->clr_keyframes) IVector_ColorKeyFrame_Release( tl->clr_keyframes );
    xaml_event_list_destroy( &tl->ev_completed );
}

static HRESULT tl_add_child_hook( struct xaml_object *o, IInspectable *child )
{
    struct xaml_timeline *tl = tl_from_obj( o );
    if (!child) return E_INVALIDARG;
    if (o->class_id == XAML_CLASS_STORYBOARD)
    {
        ITimeline *c = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_ITimeline, (void **)&c )))
        {
            HRESULT hr;
            if (!tl->children) tlcol_create( &tl->children );
            hr = tl->children ? IVector_Timeline_Append( tl->children, c ) : E_OUTOFMEMORY;
            ITimeline_Release( c );
            return hr;
        }
    }
    if (o->class_id == XAML_CLASS_OBJECT_ANIMATION_USING_KEY_FRAMES)
    {
        IObjectKeyFrame *k = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IObjectKeyFrame, (void **)&k )))
        {
            HRESULT hr;
            if (!tl->obj_keyframes) okfcol_create( &tl->obj_keyframes );
            hr = tl->obj_keyframes ? IVector_ObjectKeyFrame_Append( tl->obj_keyframes, k ) : E_OUTOFMEMORY;
            IObjectKeyFrame_Release( k );
            return hr;
        }
    }
    if (o->class_id == XAML_CLASS_DOUBLE_ANIMATION_USING_KEY_FRAMES)
    {
        IDoubleKeyFrame *k = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IDoubleKeyFrame, (void **)&k )))
        {
            HRESULT hr;
            if (!tl->dbl_keyframes) dkfcol_create( &tl->dbl_keyframes );
            hr = tl->dbl_keyframes ? IVector_DoubleKeyFrame_Append( tl->dbl_keyframes, k ) : E_OUTOFMEMORY;
            IDoubleKeyFrame_Release( k );
            return hr;
        }
    }
    if (o->class_id == XAML_CLASS_COLOR_ANIMATION_USING_KEY_FRAMES)
    {
        IColorKeyFrame *k = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IColorKeyFrame, (void **)&k )))
        {
            HRESULT hr;
            if (!tl->clr_keyframes) ckfcol_create( &tl->clr_keyframes );
            hr = tl->clr_keyframes ? IVector_ColorKeyFrame_Append( tl->clr_keyframes, k ) : E_OUTOFMEMORY;
            IColorKeyFrame_Release( k );
            return hr;
        }
    }
    return E_NOTIMPL;
}

static HRESULT tl_set_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_timeline *tl = tl_from_obj( o );
    if (!wcscmp( name, L"TargetName" ))
    {
        HSTRING s = NULL;
        if (val && SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            if (tl->target_name) WindowsDeleteString( tl->target_name );
            tl->target_name = s;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"TargetProperty" ))
    {
        HSTRING s = NULL;
        if (val && SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            if (tl->target_property) WindowsDeleteString( tl->target_property );
            tl->target_property = s;
            return S_OK;
        }
    }
    if (o->class_id == XAML_CLASS_DOUBLE_ANIMATION && (!wcscmp( name, L"To" ) || !wcscmp( name, L"From" ) || !wcscmp( name, L"By" )))
    {
        DOUBLE d = 0.0;
        IInspectable *boxed = NULL;
        IReference_DOUBLE *ref = NULL;
        if (val && SUCCEEDED(xaml_unbox_double( val, &d )) && SUCCEEDED(xaml_box_double( d, &boxed )) && boxed)
        {
            if (SUCCEEDED(IInspectable_QueryInterface( boxed, &IID_IReference_DOUBLE, (void **)&ref )) && ref)
            {
                if (!wcscmp( name, L"To" )) { if (tl->dbl_to) IReference_DOUBLE_Release( tl->dbl_to ); tl->dbl_to = ref; }
                else if (!wcscmp( name, L"From" )) { if (tl->dbl_from) IReference_DOUBLE_Release( tl->dbl_from ); tl->dbl_from = ref; }
                else { if (tl->dbl_by) IReference_DOUBLE_Release( tl->dbl_by ); tl->dbl_by = ref; }
                IInspectable_Release( boxed );
                return S_OK;
            }
            IInspectable_Release( boxed );
        }
    }
    if (o->class_id == XAML_CLASS_COLOR_ANIMATION && (!wcscmp( name, L"To" ) || !wcscmp( name, L"From" ) || !wcscmp( name, L"By" )))
    {
        Color c;
        IInspectable *boxed = NULL;
        IReference_Color *ref = NULL;
        if (val && SUCCEEDED(xaml_unbox_color( val, &c )) && SUCCEEDED(xaml_box_color( c, &boxed )) && boxed)
        {
            if (SUCCEEDED(IInspectable_QueryInterface( boxed, &IID_IReference_Color, (void **)&ref )) && ref)
            {
                if (!wcscmp( name, L"To" )) { if (tl->clr_to) IReference_Color_Release( tl->clr_to ); tl->clr_to = ref; }
                else if (!wcscmp( name, L"From" )) { if (tl->clr_from) IReference_Color_Release( tl->clr_from ); tl->clr_from = ref; }
                else { if (tl->clr_by) IReference_Color_Release( tl->clr_by ); tl->clr_by = ref; }
                IInspectable_Release( boxed );
                return S_OK;
            }
            IInspectable_Release( boxed );
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks tl_hooks =
{ &xaml_dependency_object_hooks, tl_qi_hook, tl_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, tl_set_prop_hook, NULL, tl_add_child_hook, NULL };

/* ITimeline */
DEFINE_XAML_IINSPECTABLE( tl, ITimeline, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI tl_get_AutoRev( ITimeline *i, boolean *v ) { *v = impl_from_ITimeline( i )->auto_reverse; return S_OK; }
static HRESULT WINAPI tl_put_AutoRev( ITimeline *i, boolean v ) { impl_from_ITimeline( i )->auto_reverse = v; return S_OK; }
static HRESULT WINAPI tl_get_BeginTime( ITimeline *i, IReference_TimeSpan **v )
{ struct xaml_timeline *t = impl_from_ITimeline( i ); *v = t->begin_time; if (*v) IReference_TimeSpan_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tl_put_BeginTime( ITimeline *i, IReference_TimeSpan *v )
{ struct xaml_timeline *t = impl_from_ITimeline( i ); if (t->begin_time) IReference_TimeSpan_Release( t->begin_time ); t->begin_time = v; if (v) IReference_TimeSpan_AddRef( v ); return S_OK; }
static HRESULT WINAPI tl_get_Duration( ITimeline *i, Duration *v ) { *v = impl_from_ITimeline( i )->duration; return S_OK; }
static HRESULT WINAPI tl_put_Duration( ITimeline *i, Duration v ) { impl_from_ITimeline( i )->duration = v; return S_OK; }
static HRESULT WINAPI tl_get_SpeedRatio( ITimeline *i, DOUBLE *v ) { *v = impl_from_ITimeline( i )->speed_ratio; return S_OK; }
static HRESULT WINAPI tl_put_SpeedRatio( ITimeline *i, DOUBLE v ) { impl_from_ITimeline( i )->speed_ratio = v; return S_OK; }
static HRESULT WINAPI tl_get_FillBehavior( ITimeline *i, FillBehavior *v ) { *v = impl_from_ITimeline( i )->fill_behavior; return S_OK; }
static HRESULT WINAPI tl_put_FillBehavior( ITimeline *i, FillBehavior v ) { impl_from_ITimeline( i )->fill_behavior = v; return S_OK; }
static HRESULT WINAPI tl_get_RepeatBehavior( ITimeline *i, RepeatBehavior *v ) { *v = impl_from_ITimeline( i )->repeat_behavior; return S_OK; }
static HRESULT WINAPI tl_put_RepeatBehavior( ITimeline *i, RepeatBehavior v ) { impl_from_ITimeline( i )->repeat_behavior = v; return S_OK; }
static HRESULT WINAPI tl_add_Completed( ITimeline *i, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_ITimeline( i )->ev_completed, (IUnknown *)h, t ); }
static HRESULT WINAPI tl_remove_Completed( ITimeline *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_ITimeline( i )->ev_completed, t ); }
static const ITimelineVtbl tl_vtbl =
{
    tl_QueryInterface, tl_AddRef, tl_Release, tl_GetIids, tl_GetRuntimeClassName, tl_GetTrustLevel,
    tl_get_AutoRev, tl_put_AutoRev, tl_get_BeginTime, tl_put_BeginTime,
    tl_get_Duration, tl_put_Duration, tl_get_SpeedRatio, tl_put_SpeedRatio,
    tl_get_FillBehavior, tl_put_FillBehavior, tl_get_RepeatBehavior, tl_put_RepeatBehavior,
    tl_add_Completed, tl_remove_Completed
};

/* IStoryboard */
DEFINE_XAML_IINSPECTABLE( sb, IStoryboard, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI sb_get_Children( IStoryboard *i, IVector_Timeline **v )
{
    struct xaml_timeline *t = impl_from_IStoryboard( i );
    if (!t->children) tlcol_create( &t->children );
    *v = t->children;
    if (*v) IVector_Timeline_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI sb_Seek( IStoryboard *i, TimeSpan offset ) { impl_from_IStoryboard( i )->current_time = offset; return S_OK; }
static HRESULT WINAPI sb_Stop( IStoryboard *i )
{
    struct xaml_timeline *t = impl_from_IStoryboard( i );
    t->clock_state = ClockState_Stopped;
    t->current_time = xaml_timespan_from_ticks( 0 );
    return S_OK;
}
void xaml_storyboard_begin_in_scope( IStoryboard *sb, struct xaml_uielement *scope_root )
{
    struct xaml_object *o;
    struct xaml_timeline *t;
    if (!sb) return;
    o = xaml_object_from_inspectable( (IInspectable *)sb );
    if (!o || o->class_id != XAML_CLASS_STORYBOARD)
    {
        IStoryboard_Begin( sb );
        return;
    }
    t = tl_from_obj( o );
    t->clock_state = ClockState_Active;
    if (t->children)
    {
        UINT32 count = 0, k;
        IVector_Timeline_get_Size( t->children, &count );
        for (k = 0; k < count; k++)
        {
            ITimeline *child = NULL;
            if (SUCCEEDED(IVector_Timeline_GetAt( t->children, k, &child )) && child)
            {
                struct xaml_object *co = xaml_object_from_inspectable( (IInspectable *)child );
                if (co)
                {
                    struct xaml_timeline *ct = tl_from_obj( co );
                    tl_apply_final_value_in_scope( ct, scope_root );
                    tl_fire_completed( ct );
                }
                ITimeline_Release( child );
            }
        }
    }
    t->clock_state = (t->fill_behavior == FillBehavior_HoldEnd) ? ClockState_Filling : ClockState_Stopped;
    tl_fire_completed( t );
}

static HRESULT WINAPI sb_Begin( IStoryboard *i )
{
    struct xaml_timeline *t = impl_from_IStoryboard( i );
    struct xaml_window *win = xaml_get_current_window();
    struct xaml_uielement *scope_root = (win && win->content)
        ? xaml_uielement_from_inspectable( (IInspectable *)win->content ) : NULL;
    UINT32 count = 0, k;
    t->clock_state = ClockState_Active;
    if (t->children) IVector_Timeline_get_Size( t->children, &count );
    TRACE( "sb_Begin sb=%p children=%u scope_root=%p\n", t, count, scope_root );
    if (t->children)
    {
        for (k = 0; k < count; k++)
        {
            ITimeline *child = NULL;
            if (SUCCEEDED(IVector_Timeline_GetAt( t->children, k, &child )) && child)
            {
                struct xaml_object *co = xaml_object_from_inspectable( (IInspectable *)child );
                if (co)
                {
                    struct xaml_timeline *ct = tl_from_obj( co );
                    tl_apply_final_value_in_scope( ct, scope_root );
                    tl_fire_completed( ct );
                }
                ITimeline_Release( child );
            }
        }
    }
    t->clock_state = (t->fill_behavior == FillBehavior_HoldEnd) ? ClockState_Filling : ClockState_Stopped;
    if (win)
        xaml_window_schedule_render( win, FALSE );
    tl_fire_completed( t );
    return S_OK;
}
static HRESULT WINAPI sb_Pause( IStoryboard *i ) { return S_OK; }
static HRESULT WINAPI sb_Resume( IStoryboard *i ) { return S_OK; }
static HRESULT WINAPI sb_GetCurrentState( IStoryboard *i, ClockState *res ) { *res = impl_from_IStoryboard( i )->clock_state; return S_OK; }
static HRESULT WINAPI sb_GetCurrentTime( IStoryboard *i, TimeSpan *res ) { *res = impl_from_IStoryboard( i )->current_time; return S_OK; }
static HRESULT WINAPI sb_SeekAligned( IStoryboard *i, TimeSpan offset ) { impl_from_IStoryboard( i )->current_time = offset; return S_OK; }
static HRESULT WINAPI sb_SkipToFill( IStoryboard *i )
{
    struct xaml_timeline *t = impl_from_IStoryboard( i );
    t->clock_state = ClockState_Filling;
    return S_OK;
}
static const IStoryboardVtbl sb_vtbl =
{
    sb_QueryInterface, sb_AddRef, sb_Release, sb_GetIids, sb_GetRuntimeClassName, sb_GetTrustLevel,
    sb_get_Children, sb_Seek, sb_Stop, sb_Begin, sb_Pause, sb_Resume,
    sb_GetCurrentState, sb_GetCurrentTime, sb_SeekAligned, sb_SkipToFill
};

/* IDoubleAnimation */
DEFINE_XAML_IINSPECTABLE( da, IDoubleAnimation, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI da_get_From( IDoubleAnimation *i, IReference_DOUBLE **v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); *v = t->dbl_from; if (*v) IReference_DOUBLE_AddRef( *v ); return S_OK; }
static HRESULT WINAPI da_put_From( IDoubleAnimation *i, IReference_DOUBLE *v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); if (t->dbl_from) IReference_DOUBLE_Release( t->dbl_from ); t->dbl_from = v; if (v) IReference_DOUBLE_AddRef( v ); return S_OK; }
static HRESULT WINAPI da_get_To( IDoubleAnimation *i, IReference_DOUBLE **v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); *v = t->dbl_to; if (*v) IReference_DOUBLE_AddRef( *v ); return S_OK; }
static HRESULT WINAPI da_put_To( IDoubleAnimation *i, IReference_DOUBLE *v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); if (t->dbl_to) IReference_DOUBLE_Release( t->dbl_to ); t->dbl_to = v; if (v) IReference_DOUBLE_AddRef( v ); return S_OK; }
static HRESULT WINAPI da_get_By( IDoubleAnimation *i, IReference_DOUBLE **v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); *v = t->dbl_by; if (*v) IReference_DOUBLE_AddRef( *v ); return S_OK; }
static HRESULT WINAPI da_put_By( IDoubleAnimation *i, IReference_DOUBLE *v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); if (t->dbl_by) IReference_DOUBLE_Release( t->dbl_by ); t->dbl_by = v; if (v) IReference_DOUBLE_AddRef( v ); return S_OK; }
static HRESULT WINAPI da_get_Ease( IDoubleAnimation *i, IEasingFunctionBase **v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); *v = t->easing; if (*v) IEasingFunctionBase_AddRef( *v ); return S_OK; }
static HRESULT WINAPI da_put_Ease( IDoubleAnimation *i, IEasingFunctionBase *v )
{ struct xaml_timeline *t = impl_from_IDoubleAnimation( i ); if (t->easing) IEasingFunctionBase_Release( t->easing ); t->easing = v; if (v) IEasingFunctionBase_AddRef( v ); return S_OK; }
static HRESULT WINAPI da_get_EnableDep( IDoubleAnimation *i, boolean *v ) { *v = impl_from_IDoubleAnimation( i )->enable_dependent; return S_OK; }
static HRESULT WINAPI da_put_EnableDep( IDoubleAnimation *i, boolean v ) { impl_from_IDoubleAnimation( i )->enable_dependent = v; return S_OK; }
static const IDoubleAnimationVtbl da_vtbl =
{
    da_QueryInterface, da_AddRef, da_Release, da_GetIids, da_GetRuntimeClassName, da_GetTrustLevel,
    da_get_From, da_put_From, da_get_To, da_put_To, da_get_By, da_put_By, da_get_Ease, da_put_Ease, da_get_EnableDep, da_put_EnableDep
};

/* IColorAnimation */
DEFINE_XAML_IINSPECTABLE( ca, IColorAnimation, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI ca_get_From( IColorAnimation *i, IReference_Color **v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); *v = t->clr_from; if (*v) IReference_Color_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ca_put_From( IColorAnimation *i, IReference_Color *v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); if (t->clr_from) IReference_Color_Release( t->clr_from ); t->clr_from = v; if (v) IReference_Color_AddRef( v ); return S_OK; }
static HRESULT WINAPI ca_get_To( IColorAnimation *i, IReference_Color **v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); *v = t->clr_to; if (*v) IReference_Color_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ca_put_To( IColorAnimation *i, IReference_Color *v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); if (t->clr_to) IReference_Color_Release( t->clr_to ); t->clr_to = v; if (v) IReference_Color_AddRef( v ); return S_OK; }
static HRESULT WINAPI ca_get_By( IColorAnimation *i, IReference_Color **v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); *v = t->clr_by; if (*v) IReference_Color_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ca_put_By( IColorAnimation *i, IReference_Color *v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); if (t->clr_by) IReference_Color_Release( t->clr_by ); t->clr_by = v; if (v) IReference_Color_AddRef( v ); return S_OK; }
static HRESULT WINAPI ca_get_Ease( IColorAnimation *i, IEasingFunctionBase **v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); *v = t->easing; if (*v) IEasingFunctionBase_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ca_put_Ease( IColorAnimation *i, IEasingFunctionBase *v )
{ struct xaml_timeline *t = impl_from_IColorAnimation( i ); if (t->easing) IEasingFunctionBase_Release( t->easing ); t->easing = v; if (v) IEasingFunctionBase_AddRef( v ); return S_OK; }
static HRESULT WINAPI ca_get_EnableDep( IColorAnimation *i, boolean *v ) { *v = impl_from_IColorAnimation( i )->enable_dependent; return S_OK; }
static HRESULT WINAPI ca_put_EnableDep( IColorAnimation *i, boolean v ) { impl_from_IColorAnimation( i )->enable_dependent = v; return S_OK; }
static const IColorAnimationVtbl ca_vtbl =
{
    ca_QueryInterface, ca_AddRef, ca_Release, ca_GetIids, ca_GetRuntimeClassName, ca_GetTrustLevel,
    ca_get_From, ca_put_From, ca_get_To, ca_put_To, ca_get_By, ca_put_By, ca_get_Ease, ca_put_Ease, ca_get_EnableDep, ca_put_EnableDep
};

/* KeyFrame Animations */
DEFINE_XAML_IINSPECTABLE( oaukf, IObjectAnimationUsingKeyFrames, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI oaukf_get_KeyFrames( IObjectAnimationUsingKeyFrames *i, IVector_ObjectKeyFrame **v )
{
    struct xaml_timeline *t = impl_from_IObjectAnimationUsingKeyFrames( i );
    if (!t->obj_keyframes) okfcol_create( &t->obj_keyframes );
    *v = t->obj_keyframes;
    if (*v) IVector_ObjectKeyFrame_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI oaukf_get_EnableDep( IObjectAnimationUsingKeyFrames *i, boolean *v ) { *v = impl_from_IObjectAnimationUsingKeyFrames( i )->enable_dependent; return S_OK; }
static HRESULT WINAPI oaukf_put_EnableDep( IObjectAnimationUsingKeyFrames *i, boolean v ) { impl_from_IObjectAnimationUsingKeyFrames( i )->enable_dependent = v; return S_OK; }
static const IObjectAnimationUsingKeyFramesVtbl oaukf_vtbl =
{ oaukf_QueryInterface, oaukf_AddRef, oaukf_Release, oaukf_GetIids, oaukf_GetRuntimeClassName, oaukf_GetTrustLevel, oaukf_get_KeyFrames, oaukf_get_EnableDep, oaukf_put_EnableDep };

DEFINE_XAML_IINSPECTABLE( daukf, IDoubleAnimationUsingKeyFrames, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI daukf_get_KeyFrames( IDoubleAnimationUsingKeyFrames *i, IVector_DoubleKeyFrame **v )
{
    struct xaml_timeline *t = impl_from_IDoubleAnimationUsingKeyFrames( i );
    if (!t->dbl_keyframes) dkfcol_create( &t->dbl_keyframes );
    *v = t->dbl_keyframes;
    if (*v) IVector_DoubleKeyFrame_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI daukf_get_EnableDep( IDoubleAnimationUsingKeyFrames *i, boolean *v ) { *v = impl_from_IDoubleAnimationUsingKeyFrames( i )->enable_dependent; return S_OK; }
static HRESULT WINAPI daukf_put_EnableDep( IDoubleAnimationUsingKeyFrames *i, boolean v ) { impl_from_IDoubleAnimationUsingKeyFrames( i )->enable_dependent = v; return S_OK; }
static const IDoubleAnimationUsingKeyFramesVtbl daukf_vtbl =
{ daukf_QueryInterface, daukf_AddRef, daukf_Release, daukf_GetIids, daukf_GetRuntimeClassName, daukf_GetTrustLevel, daukf_get_KeyFrames, daukf_get_EnableDep, daukf_put_EnableDep };

DEFINE_XAML_IINSPECTABLE( caukf, IColorAnimationUsingKeyFrames, struct xaml_timeline, &impl->obj )
static HRESULT WINAPI caukf_get_KeyFrames( IColorAnimationUsingKeyFrames *i, IVector_ColorKeyFrame **v )
{
    struct xaml_timeline *t = impl_from_IColorAnimationUsingKeyFrames( i );
    if (!t->clr_keyframes) ckfcol_create( &t->clr_keyframes );
    *v = t->clr_keyframes;
    if (*v) IVector_ColorKeyFrame_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI caukf_get_EnableDep( IColorAnimationUsingKeyFrames *i, boolean *v ) { *v = impl_from_IColorAnimationUsingKeyFrames( i )->enable_dependent; return S_OK; }
static HRESULT WINAPI caukf_put_EnableDep( IColorAnimationUsingKeyFrames *i, boolean v ) { impl_from_IColorAnimationUsingKeyFrames( i )->enable_dependent = v; return S_OK; }
static const IColorAnimationUsingKeyFramesVtbl caukf_vtbl =
{ caukf_QueryInterface, caukf_AddRef, caukf_Release, caukf_GetIids, caukf_GetRuntimeClassName, caukf_GetTrustLevel, caukf_get_KeyFrames, caukf_get_EnableDep, caukf_put_EnableDep };

static struct xaml_timeline *tl_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_timeline *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, cid, rclass, &tl_hooks, outer );
    t->ITimeline_iface.lpVtbl = &tl_vtbl;
    t->IStoryboard_iface.lpVtbl = &sb_vtbl;
    t->IDoubleAnimation_iface.lpVtbl = &da_vtbl;
    t->IColorAnimation_iface.lpVtbl = &ca_vtbl;
    t->IObjectAnimationUsingKeyFrames_iface.lpVtbl = &oaukf_vtbl;
    t->IDoubleAnimationUsingKeyFrames_iface.lpVtbl = &daukf_vtbl;
    t->IColorAnimationUsingKeyFrames_iface.lpVtbl = &caukf_vtbl;
    t->speed_ratio = 1.0;
    t->duration.Type = DurationType_Automatic;
    t->repeat_behavior.Count = 1.0;
    t->repeat_behavior.Type = RepeatBehaviorType_Count;
    t->clock_state = ClockState_Stopped;
    xaml_event_list_init( &t->ev_completed );
    return t;
}

/* Timeline / Storyboard / Animation Factories & Statics */
struct tl_factory { IActivationFactory IActivationFactory_iface; ITimelineFactory ITimelineFactory_iface; ITimelineStatics ITimelineStatics_iface; };
static inline struct tl_factory *tlf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tlf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tl_factory *f = tlf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITimelineFactory )) { *o = &f->ITimelineFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITimelineStatics )) { *o = &f->ITimelineStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl tlf_vtbl =
{ tlf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( tlf_cf, ITimelineFactory, struct tl_factory, IActivationFactory_iface )
static HRESULT WINAPI tlf_cf_Create( ITimelineFactory *i, IInspectable *outer, IInspectable **inner, ITimeline **out )
{
    struct xaml_timeline *t;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    t = tl_alloc( XAML_CLASS_TIMELINE, RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->ITimeline_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->ITimeline_iface;
    return S_OK;
}
static const ITimelineFactoryVtbl tlf_cf_vtbl =
{ tlf_cf_QueryInterface, tlf_cf_AddRef, tlf_cf_Release, tlf_cf_GetIids, tlf_cf_GetRuntimeClassName, tlf_cf_GetTrustLevel, tlf_cf_Create };
DEFINE_IINSPECTABLE( tlf_st, ITimelineStatics, struct tl_factory, IActivationFactory_iface )
static HRESULT WINAPI tlf_st_get_AllowDep( ITimelineStatics *i, boolean *v ) { *v = g_allow_dependent_animations; return S_OK; }
static HRESULT WINAPI tlf_st_put_AllowDep( ITimelineStatics *i, boolean v ) { g_allow_dependent_animations = v; return S_OK; }
static HRESULT WINAPI tlf_st_AR( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_auto_reverse, v ); }
static HRESULT WINAPI tlf_st_BT( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_begin_time, v ); }
static HRESULT WINAPI tlf_st_Dur( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_duration, v ); }
static HRESULT WINAPI tlf_st_SR( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_speed_ratio, v ); }
static HRESULT WINAPI tlf_st_FB( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_fill_behavior, v ); }
static HRESULT WINAPI tlf_st_RB( ITimelineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tl_repeat_behavior, v ); }
static const ITimelineStaticsVtbl tlf_st_vtbl =
{
    tlf_st_QueryInterface, tlf_st_AddRef, tlf_st_Release, tlf_st_GetIids, tlf_st_GetRuntimeClassName, tlf_st_GetTrustLevel,
    tlf_st_get_AllowDep, tlf_st_put_AllowDep, tlf_st_AR, tlf_st_BT, tlf_st_Dur, tlf_st_SR, tlf_st_FB, tlf_st_RB
};
static struct tl_factory tl_factory_inst = { { &tlf_vtbl }, { &tlf_cf_vtbl }, { &tlf_st_vtbl } };

/* Storyboard Factory & Statics */
struct sb_factory { IActivationFactory IActivationFactory_iface; IStoryboardStatics IStoryboardStatics_iface; };
static inline struct sb_factory *sbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sb_factory *f = sbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStoryboardStatics )) { *o = &f->IStoryboardStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI sbf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_STORYBOARD, RuntimeClass_Windows_UI_Xaml_Media_Animation_Storyboard, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IStoryboard_iface;
    return S_OK;
}
static const IActivationFactoryVtbl sbf_vtbl =
{ sbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sbf_Activate };
DEFINE_IINSPECTABLE( sbf_st, IStoryboardStatics, struct sb_factory, IActivationFactory_iface )
static HRESULT WINAPI sbf_st_TPProp( IStoryboardStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_sb_target_property, v ); }
static HRESULT WINAPI sbf_st_GetTP( IStoryboardStatics *i, ITimeline *el, HSTRING *res )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    if (!res) return E_POINTER;
    *res = NULL;
    if (o && tl_from_obj( o )->target_property)
        return WindowsDuplicateString( tl_from_obj( o )->target_property, res );
    return S_OK;
}
static HRESULT WINAPI sbf_st_SetTP( IStoryboardStatics *i, ITimeline *el, HSTRING path )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    if (!o) return E_INVALIDARG;
    if (tl_from_obj( o )->target_property) WindowsDeleteString( tl_from_obj( o )->target_property );
    tl_from_obj( o )->target_property = NULL;
    if (path) WindowsDuplicateString( path, &tl_from_obj( o )->target_property );
    return S_OK;
}
static HRESULT WINAPI sbf_st_TNProp( IStoryboardStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_sb_target_name, v ); }
static HRESULT WINAPI sbf_st_GetTN( IStoryboardStatics *i, ITimeline *el, HSTRING *res )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    if (!res) return E_POINTER;
    *res = NULL;
    if (o && tl_from_obj( o )->target_name)
        return WindowsDuplicateString( tl_from_obj( o )->target_name, res );
    return S_OK;
}
static HRESULT WINAPI sbf_st_SetTN( IStoryboardStatics *i, ITimeline *el, HSTRING name )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    if (!o) return E_INVALIDARG;
    if (tl_from_obj( o )->target_name) WindowsDeleteString( tl_from_obj( o )->target_name );
    tl_from_obj( o )->target_name = NULL;
    if (name) WindowsDuplicateString( name, &tl_from_obj( o )->target_name );
    return S_OK;
}
static HRESULT WINAPI sbf_st_SetTarget( IStoryboardStatics *i, ITimeline *el, IDependencyObject *target )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    struct xaml_timeline *tl;
    if (!o) return E_INVALIDARG;
    tl = tl_from_obj( o );
    if (tl->target_obj) IDependencyObject_Release( tl->target_obj );
    tl->target_obj = target;
    if (target) IDependencyObject_AddRef( target );
    return S_OK;
}
static const IStoryboardStaticsVtbl sbf_st_vtbl =
{
    sbf_st_QueryInterface, sbf_st_AddRef, sbf_st_Release, sbf_st_GetIids, sbf_st_GetRuntimeClassName, sbf_st_GetTrustLevel,
    sbf_st_TPProp, sbf_st_GetTP, sbf_st_SetTP, sbf_st_TNProp, sbf_st_GetTN, sbf_st_SetTN, sbf_st_SetTarget
};
static struct sb_factory sb_factory_inst = { { &sbf_vtbl }, { &sbf_st_vtbl } };

/* DoubleAnimation Factory */
struct da_factory { IActivationFactory IActivationFactory_iface; IDoubleAnimationStatics IDoubleAnimationStatics_iface; };
static inline struct da_factory *daf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct da_factory, IActivationFactory_iface ); }
static HRESULT WINAPI daf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct da_factory *f = daf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDoubleAnimationStatics )) { *o = &f->IDoubleAnimationStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI daf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_DOUBLE_ANIMATION, RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IDoubleAnimation_iface;
    return S_OK;
}
static const IActivationFactoryVtbl daf_vtbl =
{ daf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, daf_Activate };
DEFINE_IINSPECTABLE( daf_st, IDoubleAnimationStatics, struct da_factory, IActivationFactory_iface )
static HRESULT WINAPI daf_st_F( IDoubleAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_da_from, v ); }
static HRESULT WINAPI daf_st_T( IDoubleAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_da_to, v ); }
static HRESULT WINAPI daf_st_B( IDoubleAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_da_by, v ); }
static HRESULT WINAPI daf_st_E( IDoubleAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_da_easing, v ); }
static HRESULT WINAPI daf_st_D( IDoubleAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_da_enable_dep, v ); }
static const IDoubleAnimationStaticsVtbl daf_st_vtbl =
{ daf_st_QueryInterface, daf_st_AddRef, daf_st_Release, daf_st_GetIids, daf_st_GetRuntimeClassName, daf_st_GetTrustLevel, daf_st_F, daf_st_T, daf_st_B, daf_st_E, daf_st_D };
static struct da_factory da_factory_inst = { { &daf_vtbl }, { &daf_st_vtbl } };

/* ColorAnimation Factory */
struct ca_factory { IActivationFactory IActivationFactory_iface; IColorAnimationStatics IColorAnimationStatics_iface; };
static inline struct ca_factory *caf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ca_factory, IActivationFactory_iface ); }
static HRESULT WINAPI caf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ca_factory *f = caf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IColorAnimationStatics )) { *o = &f->IColorAnimationStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI caf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_COLOR_ANIMATION, RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IColorAnimation_iface;
    return S_OK;
}
static const IActivationFactoryVtbl caf_vtbl =
{ caf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, caf_Activate };
DEFINE_IINSPECTABLE( caf_st, IColorAnimationStatics, struct ca_factory, IActivationFactory_iface )
static HRESULT WINAPI caf_st_F( IColorAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ca_from, v ); }
static HRESULT WINAPI caf_st_T( IColorAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ca_to, v ); }
static HRESULT WINAPI caf_st_B( IColorAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ca_by, v ); }
static HRESULT WINAPI caf_st_E( IColorAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ca_easing, v ); }
static HRESULT WINAPI caf_st_D( IColorAnimationStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ca_enable_dep, v ); }
static const IColorAnimationStaticsVtbl caf_st_vtbl =
{ caf_st_QueryInterface, caf_st_AddRef, caf_st_Release, caf_st_GetIids, caf_st_GetRuntimeClassName, caf_st_GetTrustLevel, caf_st_F, caf_st_T, caf_st_B, caf_st_E, caf_st_D };
static struct ca_factory ca_factory_inst = { { &caf_vtbl }, { &caf_st_vtbl } };

/* KeyFrame Animation Factories */
struct oaukf_factory { IActivationFactory IActivationFactory_iface; IObjectAnimationUsingKeyFramesStatics IStatics_iface; };
static inline struct oaukf_factory *oaukff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct oaukf_factory, IActivationFactory_iface ); }
static HRESULT WINAPI oaukff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct oaukf_factory *f = oaukff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IObjectAnimationUsingKeyFramesStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI oaukff_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_OBJECT_ANIMATION_USING_KEY_FRAMES, RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectAnimationUsingKeyFrames, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IObjectAnimationUsingKeyFrames_iface;
    return S_OK;
}
static const IActivationFactoryVtbl oaukff_vtbl =
{ oaukff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, oaukff_Act };
DEFINE_IINSPECTABLE_( oaukff_st, IObjectAnimationUsingKeyFramesStatics, struct oaukf_factory, oaukff_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI oaukff_st_D( IObjectAnimationUsingKeyFramesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_oaukf_enable_dep, v ); }
static const IObjectAnimationUsingKeyFramesStaticsVtbl oaukff_st_vtbl =
{ oaukff_st_QueryInterface, oaukff_st_AddRef, oaukff_st_Release, oaukff_st_GetIids, oaukff_st_GetRuntimeClassName, oaukff_st_GetTrustLevel, oaukff_st_D };
static struct oaukf_factory oaukf_factory_inst = { { &oaukff_vtbl }, { &oaukff_st_vtbl } };

struct daukf_factory { IActivationFactory IActivationFactory_iface; IDoubleAnimationUsingKeyFramesStatics IStatics_iface; };
static inline struct daukf_factory *daukff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct daukf_factory, IActivationFactory_iface ); }
static HRESULT WINAPI daukff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct daukf_factory *f = daukff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDoubleAnimationUsingKeyFramesStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI daukff_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_DOUBLE_ANIMATION_USING_KEY_FRAMES, RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimationUsingKeyFrames, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IDoubleAnimationUsingKeyFrames_iface;
    return S_OK;
}
static const IActivationFactoryVtbl daukff_vtbl =
{ daukff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, daukff_Act };
DEFINE_IINSPECTABLE_( daukff_st, IDoubleAnimationUsingKeyFramesStatics, struct daukf_factory, daukff_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI daukff_st_D( IDoubleAnimationUsingKeyFramesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_daukf_enable_dep, v ); }
static const IDoubleAnimationUsingKeyFramesStaticsVtbl daukff_st_vtbl =
{ daukff_st_QueryInterface, daukff_st_AddRef, daukff_st_Release, daukff_st_GetIids, daukff_st_GetRuntimeClassName, daukff_st_GetTrustLevel, daukff_st_D };
static struct daukf_factory daukf_factory_inst = { { &daukff_vtbl }, { &daukff_st_vtbl } };

struct caukf_factory { IActivationFactory IActivationFactory_iface; IColorAnimationUsingKeyFramesStatics IStatics_iface; };
static inline struct caukf_factory *caukff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct caukf_factory, IActivationFactory_iface ); }
static HRESULT WINAPI caukff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct caukf_factory *f = caukff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IColorAnimationUsingKeyFramesStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI caukff_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_timeline *t = tl_alloc( XAML_CLASS_COLOR_ANIMATION_USING_KEY_FRAMES, RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimationUsingKeyFrames, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IColorAnimationUsingKeyFrames_iface;
    return S_OK;
}
static const IActivationFactoryVtbl caukff_vtbl =
{ caukff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, caukff_Act };
DEFINE_IINSPECTABLE_( caukff_st, IColorAnimationUsingKeyFramesStatics, struct caukf_factory, caukff_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI caukff_st_D( IColorAnimationUsingKeyFramesStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_caukf_enable_dep, v ); }
static const IColorAnimationUsingKeyFramesStaticsVtbl caukff_st_vtbl =
{ caukff_st_QueryInterface, caukff_st_AddRef, caukff_st_Release, caukff_st_GetIids, caukff_st_GetRuntimeClassName, caukff_st_GetTrustLevel, caukff_st_D };
static struct caukf_factory caukf_factory_inst = { { &caukff_vtbl }, { &caukff_st_vtbl } };

/* ============================================================================
 * NavigationTransitionInfo & Subclasses (DrillIn, Entrance, Slide, Suppress)
 * ============================================================================ */
struct xaml_nav_trans
{
    struct xaml_object obj;
    INavigationTransitionInfo INavigationTransitionInfo_iface;
    INavigationTransitionInfoOverrides INavigationTransitionInfoOverrides_iface;
    IDrillInNavigationTransitionInfo IDrillInNavigationTransitionInfo_iface;
    IEntranceNavigationTransitionInfo IEntranceNavigationTransitionInfo_iface;
    ISlideNavigationTransitionInfo ISlideNavigationTransitionInfo_iface;
    ISlideNavigationTransitionInfo2 ISlideNavigationTransitionInfo2_iface;
    ISuppressNavigationTransitionInfo ISuppressNavigationTransitionInfo_iface;
    HSTRING nav_state;
    SlideNavigationTransitionEffect slide_effect;
};

static inline struct xaml_nav_trans *nti_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_nav_trans, obj ); }

static HRESULT nti_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_nav_trans *n = nti_from_obj( o );
    if (IsEqualGUID( r, &IID_INavigationTransitionInfo )) { *out = &n->INavigationTransitionInfo_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_INavigationTransitionInfoOverrides )) { *out = &n->INavigationTransitionInfoOverrides_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DRILL_IN_NAVIGATION_TRANSITION_INFO && IsEqualGUID( r, &IID_IDrillInNavigationTransitionInfo ))
    { *out = &n->IDrillInNavigationTransitionInfo_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ENTRANCE_NAVIGATION_TRANSITION_INFO && IsEqualGUID( r, &IID_IEntranceNavigationTransitionInfo ))
    { *out = &n->IEntranceNavigationTransitionInfo_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_SLIDE_NAVIGATION_TRANSITION_INFO)
    {
        if (IsEqualGUID( r, &IID_ISlideNavigationTransitionInfo )) { *out = &n->ISlideNavigationTransitionInfo_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_ISlideNavigationTransitionInfo2 )) { *out = &n->ISlideNavigationTransitionInfo2_iface; return S_OK; }
    }
    if (o->class_id == XAML_CLASS_SUPPRESS_NAVIGATION_TRANSITION_INFO && IsEqualGUID( r, &IID_ISuppressNavigationTransitionInfo ))
    { *out = &n->ISuppressNavigationTransitionInfo_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void nti_destroy_hook( struct xaml_object *o )
{
    struct xaml_nav_trans *n = nti_from_obj( o );
    if (n->nav_state) WindowsDeleteString( n->nav_state );
}

static const struct xaml_vtable_hooks nti_hooks =
{ &xaml_dependency_object_hooks, nti_qi_hook, nti_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( nti, INavigationTransitionInfo, struct xaml_nav_trans, &impl->obj )
static const INavigationTransitionInfoVtbl nti_vtbl = { nti_QueryInterface, nti_AddRef, nti_Release, nti_GetIids, nti_GetRuntimeClassName, nti_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( nti_ov, INavigationTransitionInfoOverrides, struct xaml_nav_trans, &impl->obj )
static HRESULT WINAPI nti_ov_GetState( INavigationTransitionInfoOverrides *i, HSTRING *r )
{ struct xaml_nav_trans *n = impl_from_INavigationTransitionInfoOverrides( i ); *r = NULL; return n->nav_state ? WindowsDuplicateString( n->nav_state, r ) : S_OK; }
static HRESULT WINAPI nti_ov_SetState( INavigationTransitionInfoOverrides *i, HSTRING s )
{ struct xaml_nav_trans *n = impl_from_INavigationTransitionInfoOverrides( i ); if (n->nav_state) WindowsDeleteString( n->nav_state ); n->nav_state = NULL; return s ? WindowsDuplicateString( s, &n->nav_state ) : S_OK; }
static const INavigationTransitionInfoOverridesVtbl nti_ov_vtbl =
{ nti_ov_QueryInterface, nti_ov_AddRef, nti_ov_Release, nti_ov_GetIids, nti_ov_GetRuntimeClassName, nti_ov_GetTrustLevel, nti_ov_GetState, nti_ov_SetState };

DEFINE_XAML_IINSPECTABLE( dnti, IDrillInNavigationTransitionInfo, struct xaml_nav_trans, &impl->obj )
static const IDrillInNavigationTransitionInfoVtbl dnti_vtbl = { dnti_QueryInterface, dnti_AddRef, dnti_Release, dnti_GetIids, dnti_GetRuntimeClassName, dnti_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( enti, IEntranceNavigationTransitionInfo, struct xaml_nav_trans, &impl->obj )
static const IEntranceNavigationTransitionInfoVtbl enti_vtbl = { enti_QueryInterface, enti_AddRef, enti_Release, enti_GetIids, enti_GetRuntimeClassName, enti_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( snti, ISlideNavigationTransitionInfo, struct xaml_nav_trans, &impl->obj )
static const ISlideNavigationTransitionInfoVtbl snti_vtbl = { snti_QueryInterface, snti_AddRef, snti_Release, snti_GetIids, snti_GetRuntimeClassName, snti_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( snti2, ISlideNavigationTransitionInfo2, struct xaml_nav_trans, &impl->obj )
static HRESULT WINAPI snti2_get_Effect( ISlideNavigationTransitionInfo2 *i, SlideNavigationTransitionEffect *v ) { *v = impl_from_ISlideNavigationTransitionInfo2( i )->slide_effect; return S_OK; }
static HRESULT WINAPI snti2_put_Effect( ISlideNavigationTransitionInfo2 *i, SlideNavigationTransitionEffect v ) { impl_from_ISlideNavigationTransitionInfo2( i )->slide_effect = v; return S_OK; }
static const ISlideNavigationTransitionInfo2Vtbl snti2_vtbl =
{ snti2_QueryInterface, snti2_AddRef, snti2_Release, snti2_GetIids, snti2_GetRuntimeClassName, snti2_GetTrustLevel, snti2_get_Effect, snti2_put_Effect };
DEFINE_XAML_IINSPECTABLE( supnti, ISuppressNavigationTransitionInfo, struct xaml_nav_trans, &impl->obj )
static const ISuppressNavigationTransitionInfoVtbl supnti_vtbl = { supnti_QueryInterface, supnti_AddRef, supnti_Release, supnti_GetIids, supnti_GetRuntimeClassName, supnti_GetTrustLevel };

static struct xaml_nav_trans *nti_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_nav_trans *n = calloc( 1, sizeof(*n) );
    if (!n) return NULL;
    xaml_object_init( &n->obj, cid, rclass, &nti_hooks, outer );
    n->INavigationTransitionInfo_iface.lpVtbl = &nti_vtbl;
    n->INavigationTransitionInfoOverrides_iface.lpVtbl = &nti_ov_vtbl;
    n->IDrillInNavigationTransitionInfo_iface.lpVtbl = &dnti_vtbl;
    n->IEntranceNavigationTransitionInfo_iface.lpVtbl = &enti_vtbl;
    n->ISlideNavigationTransitionInfo_iface.lpVtbl = &snti_vtbl;
    n->ISlideNavigationTransitionInfo2_iface.lpVtbl = &snti2_vtbl;
    n->ISuppressNavigationTransitionInfo_iface.lpVtbl = &supnti_vtbl;
    return n;
}

struct nti_factory { IActivationFactory IActivationFactory_iface; INavigationTransitionInfoFactory INavigationTransitionInfoFactory_iface; };
static inline struct nti_factory *ntif_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct nti_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ntif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct nti_factory *f = ntif_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_INavigationTransitionInfoFactory )) { *o = &f->INavigationTransitionInfoFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl ntif_vtbl =
{ ntif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( ntif_cf, INavigationTransitionInfoFactory, struct nti_factory, IActivationFactory_iface )
static HRESULT WINAPI ntif_cf_Create( INavigationTransitionInfoFactory *i, IInspectable *outer, IInspectable **inner, INavigationTransitionInfo **out )
{
    struct xaml_nav_trans *n;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    n = nti_alloc( XAML_CLASS_NAVIGATION_TRANSITION_INFO, RuntimeClass_Windows_UI_Xaml_Media_Animation_NavigationTransitionInfo, outer );
    if (!n) return E_OUTOFMEMORY;
    if (inner) { *inner = &n->obj.inner_inspectable; *out = &n->INavigationTransitionInfo_iface; IInspectable_AddRef( n->obj.outer ); }
    else *out = &n->INavigationTransitionInfo_iface;
    return S_OK;
}
static const INavigationTransitionInfoFactoryVtbl ntif_cf_vtbl =
{ ntif_cf_QueryInterface, ntif_cf_AddRef, ntif_cf_Release, ntif_cf_GetIids, ntif_cf_GetRuntimeClassName, ntif_cf_GetTrustLevel, ntif_cf_Create };
static struct nti_factory nti_factory_inst = { { &ntif_vtbl }, { &ntif_cf_vtbl } };

static HRESULT WINAPI dnti_f_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_nav_trans *n = nti_alloc( XAML_CLASS_DRILL_IN_NAVIGATION_TRANSITION_INFO, RuntimeClass_Windows_UI_Xaml_Media_Animation_DrillInNavigationTransitionInfo, NULL );
    if (!n) return E_OUTOFMEMORY;
    *out = (IInspectable *)&n->IDrillInNavigationTransitionInfo_iface;
    return S_OK;
}
static const IActivationFactoryVtbl dnti_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dnti_f_Act };
static IActivationFactory dnti_factory = { &dnti_f_vtbl };

struct enti_factory { IActivationFactory IActivationFactory_iface; IEntranceNavigationTransitionInfoStatics IStatics_iface; };
static inline struct enti_factory *entif_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct enti_factory, IActivationFactory_iface ); }
static HRESULT WINAPI entif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct enti_factory *f = entif_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IEntranceNavigationTransitionInfoStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI entif_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_nav_trans *n = nti_alloc( XAML_CLASS_ENTRANCE_NAVIGATION_TRANSITION_INFO, RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo, NULL );
    if (!n) return E_OUTOFMEMORY;
    *out = (IInspectable *)&n->IEntranceNavigationTransitionInfo_iface;
    return S_OK;
}
static const IActivationFactoryVtbl entif_vtbl =
{ entif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, entif_Act };
DEFINE_IINSPECTABLE_( entif_st, IEntranceNavigationTransitionInfoStatics, struct enti_factory, entif_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI entif_st_Prop( IEntranceNavigationTransitionInfoStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_enti_is_target, v ); }
static HRESULT WINAPI entif_st_Get( IEntranceNavigationTransitionInfoStatics *i, IUIElement *el, boolean *res )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    IInspectable *v = NULL;
    *res = FALSE;
    if (o && dp_enti_is_target && SUCCEEDED(xaml_object_get_value( o, dp_enti_is_target, &v )) && v)
    {
        xaml_unbox_boolean( v, res );
        IInspectable_Release( v );
    }
    return S_OK;
}
static HRESULT WINAPI entif_st_Set( IEntranceNavigationTransitionInfoStatics *i, IUIElement *el, boolean val )
{
    struct xaml_object *o = el ? xaml_object_from_inspectable( (IInspectable *)el ) : NULL;
    IInspectable *v = NULL;
    if (o && dp_enti_is_target && SUCCEEDED(xaml_box_boolean( val, &v )))
    {
        xaml_object_set_value( o, dp_enti_is_target, v );
        IInspectable_Release( v );
    }
    return S_OK;
}
static const IEntranceNavigationTransitionInfoStaticsVtbl entif_st_vtbl =
{ entif_st_QueryInterface, entif_st_AddRef, entif_st_Release, entif_st_GetIids, entif_st_GetRuntimeClassName, entif_st_GetTrustLevel, entif_st_Prop, entif_st_Get, entif_st_Set };
static struct enti_factory enti_factory_inst = { { &entif_vtbl }, { &entif_st_vtbl } };

struct snti_factory { IActivationFactory IActivationFactory_iface; ISlideNavigationTransitionInfoStatics2 IStatics2_iface; };
static inline struct snti_factory *sntif_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct snti_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sntif_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct snti_factory *f = sntif_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISlideNavigationTransitionInfoStatics2 )) { *o = &f->IStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI sntif_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_nav_trans *n = nti_alloc( XAML_CLASS_SLIDE_NAVIGATION_TRANSITION_INFO, RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo, NULL );
    if (!n) return E_OUTOFMEMORY;
    *out = (IInspectable *)&n->ISlideNavigationTransitionInfo_iface;
    return S_OK;
}
static const IActivationFactoryVtbl sntif_vtbl =
{ sntif_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sntif_Act };
DEFINE_IINSPECTABLE_( sntif_st2, ISlideNavigationTransitionInfoStatics2, struct snti_factory, sntif_from_st2, IStatics2_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI sntif_st2_Effect( ISlideNavigationTransitionInfoStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_snti_effect, v ); }
static const ISlideNavigationTransitionInfoStatics2Vtbl sntif_st2_vtbl =
{ sntif_st2_QueryInterface, sntif_st2_AddRef, sntif_st2_Release, sntif_st2_GetIids, sntif_st2_GetRuntimeClassName, sntif_st2_GetTrustLevel, sntif_st2_Effect };
static struct snti_factory snti_factory_inst = { { &sntif_vtbl }, { &sntif_st2_vtbl } };

static HRESULT WINAPI supnti_f_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_nav_trans *n = nti_alloc( XAML_CLASS_SUPPRESS_NAVIGATION_TRANSITION_INFO, RuntimeClass_Windows_UI_Xaml_Media_Animation_SuppressNavigationTransitionInfo, NULL );
    if (!n) return E_OUTOFMEMORY;
    *out = (IInspectable *)&n->ISuppressNavigationTransitionInfo_iface;
    return S_OK;
}
static const IActivationFactoryVtbl supnti_f_vtbl =
{ anim_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, supnti_f_Act };
static IActivationFactory supnti_factory = { &supnti_f_vtbl };

/* ============================================================================
 * ConnectedAnimation & ConnectedAnimationService
 * ============================================================================ */
struct xaml_conn_cfg
{
    IInspectable inner;
    IConnectedAnimationConfiguration IConnectedAnimationConfiguration_iface;
    IDirectConnectedAnimationConfiguration IDirectConnectedAnimationConfiguration_iface;
    IGravityConnectedAnimationConfiguration IGravityConnectedAnimationConfiguration_iface;
    IInspectable *outer;
    LONG ref;
    enum xaml_class_id cid;
    const WCHAR *rclass;
};
static inline struct xaml_conn_cfg *ccfg_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_conn_cfg, inner ); }
static HRESULT WINAPI ccfg_inner_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_conn_cfg *c = ccfg_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &c->inner; InterlockedIncrement( &c->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IConnectedAnimationConfiguration ))
    { *o = &c->IConnectedAnimationConfiguration_iface; IInspectable_AddRef( c->outer ); return S_OK; }
    if (c->cid == XAML_CLASS_DIRECT_CONNECTED_ANIMATION_CONFIG && IsEqualGUID( r, &IID_IDirectConnectedAnimationConfiguration ))
    { *o = &c->IDirectConnectedAnimationConfiguration_iface; IInspectable_AddRef( c->outer ); return S_OK; }
    if (c->cid == XAML_CLASS_GRAVITY_CONNECTED_ANIMATION_CONFIG && IsEqualGUID( r, &IID_IGravityConnectedAnimationConfiguration ))
    { *o = &c->IGravityConnectedAnimationConfiguration_iface; IInspectable_AddRef( c->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ccfg_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &ccfg_from_inner( i )->ref ); }
static ULONG WINAPI ccfg_inner_Release( IInspectable *i )
{
    struct xaml_conn_cfg *c = ccfg_from_inner( i );
    ULONG ref = InterlockedDecrement( &c->ref );
    if (!ref) free( c );
    return ref;
}
static HRESULT WINAPI ccfg_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ccfg_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ const WCHAR *s = ccfg_from_inner( i )->rclass; return WindowsCreateString( s, wcslen( s ), n ); }
static HRESULT WINAPI ccfg_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl ccfg_inner_vtbl = { ccfg_inner_QI, ccfg_inner_AddRef, ccfg_inner_Release, ccfg_inner_GetIids, ccfg_inner_GetRuntimeClassName, ccfg_inner_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( ccfg, IConnectedAnimationConfiguration, struct xaml_conn_cfg, impl )
static const IConnectedAnimationConfigurationVtbl ccfg_vtbl = { ccfg_QueryInterface, ccfg_AddRef, ccfg_Release, ccfg_GetIids, ccfg_GetRuntimeClassName, ccfg_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( dccfg, IDirectConnectedAnimationConfiguration, struct xaml_conn_cfg, impl )
static const IDirectConnectedAnimationConfigurationVtbl dccfg_vtbl = { dccfg_QueryInterface, dccfg_AddRef, dccfg_Release, dccfg_GetIids, dccfg_GetRuntimeClassName, dccfg_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( gccfg, IGravityConnectedAnimationConfiguration, struct xaml_conn_cfg, impl )
static const IGravityConnectedAnimationConfigurationVtbl gccfg_vtbl = { gccfg_QueryInterface, gccfg_AddRef, gccfg_Release, gccfg_GetIids, gccfg_GetRuntimeClassName, gccfg_GetTrustLevel };

static struct xaml_conn_cfg *ccfg_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_conn_cfg *c = calloc( 1, sizeof(*c) );
    if (!c) return NULL;
    c->inner.lpVtbl = &ccfg_inner_vtbl;
    c->IConnectedAnimationConfiguration_iface.lpVtbl = &ccfg_vtbl;
    c->IDirectConnectedAnimationConfiguration_iface.lpVtbl = &dccfg_vtbl;
    c->IGravityConnectedAnimationConfiguration_iface.lpVtbl = &gccfg_vtbl;
    c->outer = outer ? outer : &c->inner;
    c->ref = 1;
    c->cid = cid;
    c->rclass = rclass;
    return c;
}

struct dccfg_factory { IActivationFactory IActivationFactory_iface; IDirectConnectedAnimationConfigurationFactory IFactory_iface; };
static inline struct dccfg_factory *dccfgf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dccfg_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dccfgf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct dccfg_factory *f = dccfgf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDirectConnectedAnimationConfigurationFactory )) { *o = &f->IFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI dccfgf_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_conn_cfg *c = ccfg_alloc( XAML_CLASS_DIRECT_CONNECTED_ANIMATION_CONFIG, RuntimeClass_Windows_UI_Xaml_Media_Animation_DirectConnectedAnimationConfiguration, NULL );
    if (!c) return E_OUTOFMEMORY;
    *out = (IInspectable *)&c->IDirectConnectedAnimationConfiguration_iface;
    return S_OK;
}
static const IActivationFactoryVtbl dccfgf_vtbl =
{ dccfgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dccfgf_Act };
DEFINE_IINSPECTABLE_( dccfgf_cf, IDirectConnectedAnimationConfigurationFactory, struct dccfg_factory, dccfgf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI dccfgf_cf_Create( IDirectConnectedAnimationConfigurationFactory *i, IInspectable *outer, IInspectable **inner, IDirectConnectedAnimationConfiguration **out )
{
    struct xaml_conn_cfg *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = ccfg_alloc( XAML_CLASS_DIRECT_CONNECTED_ANIMATION_CONFIG, RuntimeClass_Windows_UI_Xaml_Media_Animation_DirectConnectedAnimationConfiguration, outer );
    if (!c) return E_OUTOFMEMORY;
    if (inner) { *inner = &c->inner; *out = &c->IDirectConnectedAnimationConfiguration_iface; IInspectable_AddRef( c->outer ); }
    else *out = &c->IDirectConnectedAnimationConfiguration_iface;
    return S_OK;
}
static const IDirectConnectedAnimationConfigurationFactoryVtbl dccfgf_cf_vtbl =
{ dccfgf_cf_QueryInterface, dccfgf_cf_AddRef, dccfgf_cf_Release, dccfgf_cf_GetIids, dccfgf_cf_GetRuntimeClassName, dccfgf_cf_GetTrustLevel, dccfgf_cf_Create };
static struct dccfg_factory dccfg_factory_inst = { { &dccfgf_vtbl }, { &dccfgf_cf_vtbl } };

struct gccfg_factory { IActivationFactory IActivationFactory_iface; IGravityConnectedAnimationConfigurationFactory IFactory_iface; };
static inline struct gccfg_factory *gccfgf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct gccfg_factory, IActivationFactory_iface ); }
static HRESULT WINAPI gccfgf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct gccfg_factory *f = gccfgf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGravityConnectedAnimationConfigurationFactory )) { *o = &f->IFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI gccfgf_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_conn_cfg *c = ccfg_alloc( XAML_CLASS_GRAVITY_CONNECTED_ANIMATION_CONFIG, RuntimeClass_Windows_UI_Xaml_Media_Animation_GravityConnectedAnimationConfiguration, NULL );
    if (!c) return E_OUTOFMEMORY;
    *out = (IInspectable *)&c->IGravityConnectedAnimationConfiguration_iface;
    return S_OK;
}
static const IActivationFactoryVtbl gccfgf_vtbl =
{ gccfgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, gccfgf_Act };
DEFINE_IINSPECTABLE_( gccfgf_cf, IGravityConnectedAnimationConfigurationFactory, struct gccfg_factory, gccfgf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI gccfgf_cf_Create( IGravityConnectedAnimationConfigurationFactory *i, IInspectable *outer, IInspectable **inner, IGravityConnectedAnimationConfiguration **out )
{
    struct xaml_conn_cfg *c;
    TRACE( "outer=%p inner=%p out=%p\n", outer, inner, out );
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = ccfg_alloc( XAML_CLASS_GRAVITY_CONNECTED_ANIMATION_CONFIG, RuntimeClass_Windows_UI_Xaml_Media_Animation_GravityConnectedAnimationConfiguration, outer );
    if (!c) return E_OUTOFMEMORY;
    if (inner) { *inner = &c->inner; *out = &c->IGravityConnectedAnimationConfiguration_iface; IInspectable_AddRef( c->outer ); }
    else *out = &c->IGravityConnectedAnimationConfiguration_iface;
    return S_OK;
}
static const IGravityConnectedAnimationConfigurationFactoryVtbl gccfgf_cf_vtbl =
{ gccfgf_cf_QueryInterface, gccfgf_cf_AddRef, gccfgf_cf_Release, gccfgf_cf_GetIids, gccfgf_cf_GetRuntimeClassName, gccfgf_cf_GetTrustLevel, gccfgf_cf_Create };
static struct gccfg_factory gccfg_factory_inst = { { &gccfgf_vtbl }, { &gccfgf_cf_vtbl } };

/* ConnectedAnimation */
struct xaml_conn_anim
{
    IConnectedAnimation IConnectedAnimation_iface;
    IConnectedAnimation2 IConnectedAnimation2_iface;
    IConnectedAnimation3 IConnectedAnimation3_iface;
    LONG ref;
    WCHAR *key;
    boolean is_scale_enabled;
    IConnectedAnimationConfiguration *config;
    struct xaml_event_list ev_completed;
    struct list entry;
};
static inline struct xaml_conn_anim *canim_from_ca( IConnectedAnimation *i )
{ return CONTAINING_RECORD( i, struct xaml_conn_anim, IConnectedAnimation_iface ); }
static HRESULT WINAPI canim_QI( IConnectedAnimation *i, REFIID r, void **o )
{
    struct xaml_conn_anim *a = canim_from_ca( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IConnectedAnimation ))
    { *o = &a->IConnectedAnimation_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IConnectedAnimation2 )) { *o = &a->IConnectedAnimation2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IConnectedAnimation3 )) { *o = &a->IConnectedAnimation3_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI canim_AddRef( IConnectedAnimation *i ) { return InterlockedIncrement( &canim_from_ca( i )->ref ); }
static ULONG WINAPI canim_Release( IConnectedAnimation *i )
{
    struct xaml_conn_anim *a = canim_from_ca( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->config) IConnectedAnimationConfiguration_Release( a->config );
        xaml_event_list_destroy( &a->ev_completed );
        free( a->key );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI canim_GetIids( IConnectedAnimation *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI canim_GetRuntimeClassName( IConnectedAnimation *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_ConnectedAnimation, wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_ConnectedAnimation ), n ); }
static HRESULT WINAPI canim_GetTrustLevel( IConnectedAnimation *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI canim_add_Completed( IConnectedAnimation *i, ITypedEventHandler_ConnectedAnimation_IInspectable *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &canim_from_ca( i )->ev_completed, (IUnknown *)h, t ); }
static HRESULT WINAPI canim_remove_Completed( IConnectedAnimation *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &canim_from_ca( i )->ev_completed, t ); }
static HRESULT WINAPI canim_TryStart( IConnectedAnimation *i, IUIElement *dest, boolean *res )
{
    struct xaml_conn_anim *a = canim_from_ca( i );
    struct xaml_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &a->ev_completed.handlers, struct xaml_event_entry, entry )
    {
        ITypedEventHandler_ConnectedAnimation_IInspectable *h = (ITypedEventHandler_ConnectedAnimation_IInspectable *)e->handler;
        if (h) ITypedEventHandler_ConnectedAnimation_IInspectable_Invoke( h, i, NULL );
    }
    if (res) *res = TRUE;
    return S_OK;
}
static HRESULT WINAPI canim_Cancel( IConnectedAnimation *i ) { return S_OK; }
static const IConnectedAnimationVtbl canim_vtbl =
{ canim_QI, canim_AddRef, canim_Release, canim_GetIids, canim_GetRuntimeClassName, canim_GetTrustLevel, canim_add_Completed, canim_remove_Completed, canim_TryStart, canim_Cancel };

DEFINE_IINSPECTABLE( canim2, IConnectedAnimation2, struct xaml_conn_anim, IConnectedAnimation_iface )
static HRESULT WINAPI canim2_get_IsScale( IConnectedAnimation2 *i, boolean *v ) { *v = impl_from_IConnectedAnimation2( i )->is_scale_enabled; return S_OK; }
static HRESULT WINAPI canim2_put_IsScale( IConnectedAnimation2 *i, boolean v ) { impl_from_IConnectedAnimation2( i )->is_scale_enabled = v; return S_OK; }
static HRESULT WINAPI canim2_TryStartCoord( IConnectedAnimation2 *i, IUIElement *dest, IIterable_UIElement *coord, boolean *res )
{ return canim_TryStart( &impl_from_IConnectedAnimation2( i )->IConnectedAnimation_iface, dest, res ); }
static HRESULT WINAPI canim2_SetComp( IConnectedAnimation2 *i, ConnectedAnimationComponent comp, ICompositionAnimationBase *anim ) { return S_OK; }
static const IConnectedAnimation2Vtbl canim2_vtbl =
{ canim2_QueryInterface, canim2_AddRef, canim2_Release, canim2_GetIids, canim2_GetRuntimeClassName, canim2_GetTrustLevel, canim2_get_IsScale, canim2_put_IsScale, canim2_TryStartCoord, canim2_SetComp };

DEFINE_IINSPECTABLE( canim3, IConnectedAnimation3, struct xaml_conn_anim, IConnectedAnimation_iface )
static HRESULT WINAPI canim3_get_Cfg( IConnectedAnimation3 *i, IConnectedAnimationConfiguration **v )
{ struct xaml_conn_anim *a = impl_from_IConnectedAnimation3( i ); *v = a->config; if (*v) IConnectedAnimationConfiguration_AddRef( *v ); return S_OK; }
static HRESULT WINAPI canim3_put_Cfg( IConnectedAnimation3 *i, IConnectedAnimationConfiguration *v )
{ struct xaml_conn_anim *a = impl_from_IConnectedAnimation3( i ); if (a->config) IConnectedAnimationConfiguration_Release( a->config ); a->config = v; if (v) IConnectedAnimationConfiguration_AddRef( v ); return S_OK; }
static const IConnectedAnimation3Vtbl canim3_vtbl =
{ canim3_QueryInterface, canim3_AddRef, canim3_Release, canim3_GetIids, canim3_GetRuntimeClassName, canim3_GetTrustLevel, canim3_get_Cfg, canim3_put_Cfg };

/* ConnectedAnimationService Singleton */
struct xaml_conn_svc
{
    IConnectedAnimationService IConnectedAnimationService_iface;
    TimeSpan default_duration;
    ICompositionEasingFunction *default_easing;
    struct list anims;
};
static struct xaml_conn_svc g_conn_svc;
static BOOL g_conn_svc_init = FALSE;

static HRESULT WINAPI csvc_QI( IConnectedAnimationService *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IConnectedAnimationService ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI csvc_AddRef( IConnectedAnimationService *i ) { return 2; }
static ULONG WINAPI csvc_Release( IConnectedAnimationService *i ) { return 1; }
static HRESULT WINAPI csvc_GetIids( IConnectedAnimationService *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI csvc_GetRuntimeClassName( IConnectedAnimationService *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_Animation_ConnectedAnimationService, wcslen( RuntimeClass_Windows_UI_Xaml_Media_Animation_ConnectedAnimationService ), n ); }
static HRESULT WINAPI csvc_GetTrustLevel( IConnectedAnimationService *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI csvc_get_Dur( IConnectedAnimationService *i, TimeSpan *v ) { *v = g_conn_svc.default_duration; return S_OK; }
static HRESULT WINAPI csvc_put_Dur( IConnectedAnimationService *i, TimeSpan v ) { g_conn_svc.default_duration = v; return S_OK; }
static HRESULT WINAPI csvc_get_Ease( IConnectedAnimationService *i, ICompositionEasingFunction **v )
{ *v = g_conn_svc.default_easing; if (*v) ICompositionEasingFunction_AddRef( *v ); return S_OK; }
static HRESULT WINAPI csvc_put_Ease( IConnectedAnimationService *i, ICompositionEasingFunction *v )
{ if (g_conn_svc.default_easing) ICompositionEasingFunction_Release( g_conn_svc.default_easing ); g_conn_svc.default_easing = v; if (v) ICompositionEasingFunction_AddRef( v ); return S_OK; }
static HRESULT WINAPI csvc_Prepare( IConnectedAnimationService *i, HSTRING key, IUIElement *src, IConnectedAnimation **res )
{
    const WCHAR *kbuf = WindowsGetStringRawBuffer( key, NULL );
    struct xaml_conn_anim *a, *next;
    TRACE( "key=%s src=%p\n", debugstr_w( kbuf ), src );
    if (!res) return E_POINTER;
    if (kbuf)
    {
        LIST_FOR_EACH_ENTRY_SAFE( a, next, &g_conn_svc.anims, struct xaml_conn_anim, entry )
        {
            if (a->key && !wcscmp( a->key, kbuf ))
            {
                list_remove( &a->entry );
                IConnectedAnimation_Release( &a->IConnectedAnimation_iface );
            }
        }
    }
    a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    a->IConnectedAnimation_iface.lpVtbl = &canim_vtbl;
    a->IConnectedAnimation2_iface.lpVtbl = &canim2_vtbl;
    a->IConnectedAnimation3_iface.lpVtbl = &canim3_vtbl;
    a->ref = 2; /* 1 for list + 1 for caller */
    a->key = kbuf ? wcsdup( kbuf ) : NULL;
    a->is_scale_enabled = TRUE;
    xaml_event_list_init( &a->ev_completed );
    list_add_tail( &g_conn_svc.anims, &a->entry );
    *res = &a->IConnectedAnimation_iface;
    return S_OK;
}
static HRESULT WINAPI csvc_GetAnim( IConnectedAnimationService *i, HSTRING key, IConnectedAnimation **res )
{
    const WCHAR *kbuf = WindowsGetStringRawBuffer( key, NULL );
    struct xaml_conn_anim *a;
    TRACE( "key=%s\n", debugstr_w( kbuf ) );
    if (!res) return E_POINTER;
    *res = NULL;
    if (!kbuf) return S_OK;
    LIST_FOR_EACH_ENTRY( a, &g_conn_svc.anims, struct xaml_conn_anim, entry )
    {
        if (a->key && !wcscmp( a->key, kbuf ))
        {
            *res = &a->IConnectedAnimation_iface;
            IConnectedAnimation_AddRef( *res );
            return S_OK;
        }
    }
    return S_OK;
}
static const IConnectedAnimationServiceVtbl csvc_vtbl =
{ csvc_QI, csvc_AddRef, csvc_Release, csvc_GetIids, csvc_GetRuntimeClassName, csvc_GetTrustLevel, csvc_get_Dur, csvc_put_Dur, csvc_get_Ease, csvc_put_Ease, csvc_Prepare, csvc_GetAnim };

struct csvc_factory { IActivationFactory IActivationFactory_iface; IConnectedAnimationServiceStatics IStatics_iface; };
static inline struct csvc_factory *csvcf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct csvc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI csvcf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct csvc_factory *f = csvcf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IConnectedAnimationServiceStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl csvcf_vtbl =
{ csvcf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE_( csvcf_st, IConnectedAnimationServiceStatics, struct csvc_factory, csvcf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI csvcf_st_GetForCurrentView( IConnectedAnimationServiceStatics *i, IConnectedAnimationService **res )
{
    if (!g_conn_svc_init)
    {
        g_conn_svc.IConnectedAnimationService_iface.lpVtbl = &csvc_vtbl;
        g_conn_svc.default_duration = xaml_timespan_from_ticks( 3000000 ); /* 300ms */
        list_init( &g_conn_svc.anims );
        g_conn_svc_init = TRUE;
    }
    *res = &g_conn_svc.IConnectedAnimationService_iface;
    return S_OK;
}
static const IConnectedAnimationServiceStaticsVtbl csvcf_st_vtbl =
{ csvcf_st_QueryInterface, csvcf_st_AddRef, csvcf_st_Release, csvcf_st_GetIids, csvcf_st_GetRuntimeClassName, csvcf_st_GetTrustLevel, csvcf_st_GetForCurrentView };
static struct csvc_factory csvc_factory_inst = { { &csvcf_vtbl }, { &csvcf_st_vtbl } };

/* ============================================================================
 * Initialization & Factory Dispatch
 * ============================================================================ */
static BOOL g_animation_initialized = FALSE;

void xaml_animation_init( void )
{
    IInspectable *v = NULL;
    Duration auto_dur = { { 0 }, DurationType_Automatic };

    if (g_animation_initialized) return;
    g_animation_initialized = TRUE;
    TRACE( "Initializing XAML Animation & Transitions.\n" );

    xaml_box_int32( EasingMode_EaseOut, &v ); dp_ease_mode = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_EasingFunctionBase, L"EasingMode", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_tl_auto_reverse = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"AutoReverse", v, FALSE );
    dp_tl_begin_time = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"BeginTime", NULL, FALSE );
    xaml_box_duration( auto_dur, &v ); dp_tl_duration = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"Duration", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_tl_speed_ratio = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"SpeedRatio", v, FALSE );
    xaml_box_int32( FillBehavior_HoldEnd, &v ); dp_tl_fill_behavior = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"FillBehavior", v, FALSE );
    dp_tl_repeat_behavior = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline, L"RepeatBehavior", NULL, FALSE );

    dp_sb_target_property = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Storyboard, L"TargetProperty", NULL, TRUE );
    dp_sb_target_name = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_Storyboard, L"TargetName", NULL, TRUE );

    dp_da_from = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, L"From", NULL, FALSE );
    dp_da_to = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, L"To", NULL, FALSE );
    dp_da_by = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, L"By", NULL, FALSE );
    dp_da_easing = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, L"EasingFunction", NULL, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_da_enable_dep = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation, L"EnableDependentAnimation", v, FALSE );

    dp_ca_from = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, L"From", NULL, FALSE );
    dp_ca_to = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, L"To", NULL, FALSE );
    dp_ca_by = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, L"By", NULL, FALSE );
    dp_ca_easing = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, L"EasingFunction", NULL, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_ca_enable_dep = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation, L"EnableDependentAnimation", v, FALSE );

    dp_okf_value = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrame, L"Value", NULL, FALSE );
    dp_okf_keytime = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrame, L"KeyTime", NULL, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_oaukf_enable_dep = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectAnimationUsingKeyFrames, L"EnableDependentAnimation", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_daukf_enable_dep = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimationUsingKeyFrames, L"EnableDependentAnimation", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_caukf_enable_dep = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimationUsingKeyFrames, L"EnableDependentAnimation", v, FALSE );

    xaml_box_boolean( FALSE, &v ); dp_enti_is_target = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo, L"IsTargetElement", v, TRUE );
    xaml_box_int32( SlideNavigationTransitionEffect_FromBottom, &v ); dp_snti_effect = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo, L"Effect", v, FALSE );
}

HRESULT xaml_animation_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    static const struct { const WCHAR *name; IActivationFactory *factory; } table[] =
    {
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_Timeline,                               &tl_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_TimelineCollection,                     &tlcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_Storyboard,                             &sb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimation,                        &da_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimation,                         &ca_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrame,                         &okf_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DiscreteObjectKeyFrame,                 &dokf_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectKeyFrameCollection,               &okfcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ObjectAnimationUsingKeyFrames,          &oaukf_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleKeyFrame,                         &dkf_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleKeyFrameCollection,               &dkfcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DoubleAnimationUsingKeyFrames,          &daukf_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorKeyFrame,                          &ckf_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorKeyFrameCollection,                &ckfcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ColorAnimationUsingKeyFrames,           &caukf_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_Transition,                             &transition_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_TransitionCollection,                   &trcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_EasingFunctionBase,                     &ease_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_NavigationTransitionInfo,               &nti_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DrillInNavigationTransitionInfo,        &dnti_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_EntranceNavigationTransitionInfo,       &enti_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_SlideNavigationTransitionInfo,          &snti_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_SuppressNavigationTransitionInfo,       &supnti_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_DirectConnectedAnimationConfiguration,  &dccfg_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_GravityConnectedAnimationConfiguration, &gccfg_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Animation_ConnectedAnimationService,              &csvc_factory_inst.IActivationFactory_iface },
        /* Fallback XAML/XBF classes */
        { L"Windows.UI.Xaml.Media.Animation.DiscreteDoubleKeyFrame",  &dkf_factory },
        { L"Windows.UI.Xaml.Media.Animation.LinearDoubleKeyFrame",    &dkf_factory },
        { L"Windows.UI.Xaml.Media.Animation.SplineDoubleKeyFrame",    &dkf_factory },
        { L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame",    &dkf_factory },
        { L"Windows.UI.Xaml.Media.Animation.DiscreteColorKeyFrame",   &ckf_factory },
        { L"Windows.UI.Xaml.Media.Animation.LinearColorKeyFrame",     &ckf_factory },
        { L"Windows.UI.Xaml.Media.Animation.SplineColorKeyFrame",     &ckf_factory },
        { L"Windows.UI.Xaml.Media.Animation.EasingColorKeyFrame",     &ckf_factory },
        { L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition", &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.RepositionThemeTransition", &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.ReorderThemeTransition",  &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.AddDeleteThemeTransition", &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.ContentThemeTransition",  &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.PopupThemeTransition",    &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.NavigationThemeTransition", &transition_factory },
        { L"Windows.UI.Xaml.Media.Animation.CubicEase",               &cubic_ease_factory },
        { L"Windows.UI.Xaml.Media.Animation.QuadraticEase",           &quad_ease_factory },
        { L"Windows.UI.Xaml.Media.Animation.CircleEase",              &circ_ease_factory },
        { L"Windows.UI.Xaml.Media.Animation.ExponentialEase",         &exp_ease_factory },
        { L"Windows.UI.Xaml.Media.Animation.SineEase",                &sine_ease_factory },
        { L"Windows.UI.Xaml.Media.Animation.RepositionThemeAnimation", &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.FadeInThemeAnimation",    &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.FadeOutThemeAnimation",   &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.PointerDownThemeAnimation", &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.PointerUpThemeAnimation", &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.PopInThemeAnimation",     &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.PopOutThemeAnimation",    &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.SplitOpenThemeAnimation", &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.SplitCloseThemeAnimation", &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.DrillInThemeAnimation",   &tl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Animation.DrillOutThemeAnimation",  &tl_factory_inst.IActivationFactory_iface },
    };
    size_t i;

    if (!g_animation_initialized) xaml_animation_init();
    for (i = 0; i < ARRAY_SIZE( table ); i++)
    {
        if (!wcscmp( class_name, table[i].name ))
            return IActivationFactory_QueryInterface( table[i].factory, riid, out );
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}
