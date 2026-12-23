/*
 * Windows.UI.Composition Animations, Easing Functions, and Scoped/Commit Batches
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

#include "private.h"

/* =========================================================================
 * InitialValueExpressionCollection (IMap<HSTRING, HSTRING>)
 * ========================================================================= */

struct str_map_entry
{
    struct list entry;
    HSTRING key;
    HSTRING val;
};

struct comp_init_expr_col
{
    struct comp_object base;
    IInitialValueExpressionCollection ICol_iface;
    IMap_HSTRING_HSTRING IMap_iface;
    struct list entries;
    UINT32 count;
};

static inline struct comp_init_expr_col *iec_from_col(IInitialValueExpressionCollection *i) { return CONTAINING_RECORD(i, struct comp_init_expr_col, ICol_iface); }
static inline struct comp_init_expr_col *iec_from_map(IMap_HSTRING_HSTRING *i) { return CONTAINING_RECORD(i, struct comp_init_expr_col, IMap_iface); }

static HRESULT WINAPI iec_QI(IInitialValueExpressionCollection *i, REFIID iid, void **o) { return comp_object_qi(&iec_from_col(i)->base, iid, o); }
static ULONG WINAPI iec_AddRef(IInitialValueExpressionCollection *i) { return comp_object_addref(&iec_from_col(i)->base); }
static ULONG WINAPI iec_Release(IInitialValueExpressionCollection *i) { return comp_object_release(&iec_from_col(i)->base); }
static HRESULT WINAPI iec_GetIids(IInitialValueExpressionCollection *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInitialValueExpressionCollection, &IID_IMap_HSTRING_HSTRING }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI iec_GetRuntimeClassName(IInitialValueExpressionCollection *i, HSTRING *n) { return comp_object_get_runtime_class_name(&iec_from_col(i)->base, n); }
static HRESULT WINAPI iec_GetTrustLevel(IInitialValueExpressionCollection *i, TrustLevel *t) { return comp_object_get_trust_level(&iec_from_col(i)->base, t); }
static const IInitialValueExpressionCollectionVtbl iec_vtbl = { iec_QI, iec_AddRef, iec_Release, iec_GetIids, iec_GetRuntimeClassName, iec_GetTrustLevel };

static HRESULT WINAPI iec_map_QI(IMap_HSTRING_HSTRING *i, REFIID iid, void **o) { return comp_object_qi(&iec_from_map(i)->base, iid, o); }
static ULONG WINAPI iec_map_AddRef(IMap_HSTRING_HSTRING *i) { return comp_object_addref(&iec_from_map(i)->base); }
static ULONG WINAPI iec_map_Release(IMap_HSTRING_HSTRING *i) { return comp_object_release(&iec_from_map(i)->base); }
static HRESULT WINAPI iec_map_GetIids(IMap_HSTRING_HSTRING *i, ULONG *c, IID **ids) { return iec_GetIids(&iec_from_map(i)->ICol_iface, c, ids); }
static HRESULT WINAPI iec_map_GetRuntimeClassName(IMap_HSTRING_HSTRING *i, HSTRING *n) { return comp_object_get_runtime_class_name(&iec_from_map(i)->base, n); }
static HRESULT WINAPI iec_map_GetTrustLevel(IMap_HSTRING_HSTRING *i, TrustLevel *t) { return comp_object_get_trust_level(&iec_from_map(i)->base, t); }

static HRESULT WINAPI iec_map_Lookup(IMap_HSTRING_HSTRING *i, HSTRING key, HSTRING *val)
{
    struct comp_init_expr_col *c = iec_from_map(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct str_map_entry *cur;
    if (!val) return E_POINTER;
    *val = NULL;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct str_map_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            HRESULT hr = WindowsDuplicateString(cur->val, val);
            LeaveCriticalSection(&c->base.cs);
            return hr;
        }
    }
    LeaveCriticalSection(&c->base.cs);
    return E_BOUNDS;
}
static HRESULT WINAPI iec_map_get_Size(IMap_HSTRING_HSTRING *i, UINT32 *s) { *s = iec_from_map(i)->count; return S_OK; }
static HRESULT WINAPI iec_map_HasKey(IMap_HSTRING_HSTRING *i, HSTRING key, boolean *found)
{
    struct comp_init_expr_col *c = iec_from_map(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct str_map_entry *cur;
    *found = FALSE;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct str_map_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks)) { *found = TRUE; break; }
    }
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI iec_map_GetView(IMap_HSTRING_HSTRING *i, IMapView_HSTRING_HSTRING **v) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iec_map_Insert(IMap_HSTRING_HSTRING *i, HSTRING key, HSTRING val, boolean *replaced)
{
    struct comp_init_expr_col *c = iec_from_map(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct str_map_entry *cur, *e;
    if (replaced) *replaced = FALSE;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct str_map_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            WindowsDeleteString(cur->val);
            WindowsDuplicateString(val, &cur->val);
            if (replaced) *replaced = TRUE;
            LeaveCriticalSection(&c->base.cs);
            return S_OK;
        }
    }
    e = calloc(1, sizeof(*e));
    if (!e) { LeaveCriticalSection(&c->base.cs); return E_OUTOFMEMORY; }
    WindowsDuplicateString(key, &e->key);
    WindowsDuplicateString(val, &e->val);
    list_add_tail(&c->entries, &e->entry);
    c->count++;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI iec_map_Remove(IMap_HSTRING_HSTRING *i, HSTRING key)
{
    struct comp_init_expr_col *c = iec_from_map(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct str_map_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->entries, struct str_map_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            list_remove(&cur->entry);
            WindowsDeleteString(cur->key);
            WindowsDeleteString(cur->val);
            free(cur);
            c->count--;
            LeaveCriticalSection(&c->base.cs);
            return S_OK;
        }
    }
    LeaveCriticalSection(&c->base.cs);
    return E_BOUNDS;
}
static HRESULT WINAPI iec_map_Clear(IMap_HSTRING_HSTRING *i)
{
    struct comp_init_expr_col *c = iec_from_map(i);
    struct str_map_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->entries, struct str_map_entry, entry)
    {
        list_remove(&cur->entry);
        WindowsDeleteString(cur->key);
        WindowsDeleteString(cur->val);
        free(cur);
    }
    c->count = 0;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static const IMap_HSTRING_HSTRINGVtbl iec_map_vtbl = { iec_map_QI, iec_map_AddRef, iec_map_Release, iec_map_GetIids, iec_map_GetRuntimeClassName, iec_map_GetTrustLevel, iec_map_Lookup, iec_map_get_Size, iec_map_HasKey, iec_map_GetView, iec_map_Insert, iec_map_Remove, iec_map_Clear };

static HRESULT iec_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_init_expr_col *c = CONTAINING_RECORD(obj, struct comp_init_expr_col, base);
    if (IsEqualGUID(iid, &IID_IInitialValueExpressionCollection)) { *out = &c->ICol_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IMap_HSTRING_HSTRING)) { *out = &c->IMap_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void iec_destroy(struct comp_object *obj)
{
    struct comp_init_expr_col *c = CONTAINING_RECORD(obj, struct comp_init_expr_col, base);
    iec_map_Clear(&c->IMap_iface);
}

static HRESULT comp_init_expr_col_create(struct comp_compositor *compositor, IInitialValueExpressionCollection **out)
{
    struct comp_init_expr_col *c = calloc(1, sizeof(*c));
    if (!c) return E_OUTOFMEMORY;
    comp_object_init(&c->base, compositor, RuntimeClass_Windows_UI_Composition_InitialValueExpressionCollection,
            iec_qi, NULL, iec_destroy);
    c->ICol_iface.lpVtbl = &iec_vtbl;
    c->IMap_iface.lpVtbl = &iec_map_vtbl;
    list_init(&c->entries);
    *out = &c->ICol_iface;
    return S_OK;
}

/* =========================================================================
 * Animations: KeyFrameAnimation (all 8 typed), ExpressionAnimation, NaturalMotion
 * ========================================================================= */

enum anim_kind
{
    ANIM_SCALAR_KF = 1,
    ANIM_VECTOR2_KF,
    ANIM_VECTOR3_KF,
    ANIM_VECTOR4_KF,
    ANIM_COLOR_KF,
    ANIM_BOOLEAN_KF,
    ANIM_QUATERNION_KF,
    ANIM_PATH_KF,
    ANIM_EXPRESSION,
    ANIM_SPRING_SCALAR,
    ANIM_SPRING_VECTOR2,
    ANIM_SPRING_VECTOR3,
    ANIM_BOUNCE_SCALAR,
    ANIM_BOUNCE_VECTOR2,
    ANIM_BOUNCE_VECTOR3,
};

struct anim_param_entry
{
    struct list entry;
    HSTRING key;
    IUnknown *ref_obj;
};

struct anim_keyframe_entry
{
    struct list entry;
    FLOAT progress;
    HSTRING expr;
    ICompositionEasingFunction *easing;
    ICompositionPath *path;
    union
    {
        FLOAT scalar;
        Vector2 vec2;
        Vector3 vec3;
        Vector4 vec4;
        Color color;
        boolean bool_val;
        Quaternion quat;
    } u;
};

struct comp_animation
{
    struct comp_object base;
    ICompositionAnimation IAnim_iface;
    ICompositionAnimation2 IAnim2_iface;
    ICompositionAnimation3 IAnim3_iface;
    ICompositionAnimation4 IAnim4_iface;
    ICompositionAnimationBase IAnimBase_iface;
    IKeyFrameAnimation IKF_iface;
    IKeyFrameAnimation2 IKF2_iface;
    IKeyFrameAnimation3 IKF3_iface;
    IScalarKeyFrameAnimation IScalarKF_iface;
    IVector2KeyFrameAnimation IVec2KF_iface;
    IVector3KeyFrameAnimation IVec3KF_iface;
    IVector4KeyFrameAnimation IVec4KF_iface;
    IColorKeyFrameAnimation IColorKF_iface;
    IBooleanKeyFrameAnimation IBoolKF_iface;
    IQuaternionKeyFrameAnimation IQuatKF_iface;
    IPathKeyFrameAnimation IPathKF_iface;
    IExpressionAnimation IExpr_iface;
    INaturalMotionAnimation INatural_iface;
    IScalarNaturalMotionAnimation IScalarNM_iface;
    IVector2NaturalMotionAnimation IVec2NM_iface;
    IVector3NaturalMotionAnimation IVec3NM_iface;
    ISpringScalarNaturalMotionAnimation ISpringScalar_iface;
    ISpringVector2NaturalMotionAnimation ISpringVec2_iface;
    ISpringVector3NaturalMotionAnimation ISpringVec3_iface;
    IBounceScalarNaturalMotionAnimation IBounceScalar_iface;
    IBounceVector2NaturalMotionAnimation IBounceVec2_iface;
    IBounceVector3NaturalMotionAnimation IBounceVec3_iface;

    enum anim_kind kind;
    struct list params;
    HSTRING target;
    IInitialValueExpressionCollection *init_exprs;

    /* KeyFrameAnimation */
    TimeSpan delay_time, duration;
    AnimationIterationBehavior iter_behavior;
    INT32 iter_count;
    INT32 kf_count;
    AnimationStopBehavior stop_behavior;
    AnimationDirection direction;
    AnimationDelayBehavior delay_behavior;
    CompositionColorSpace color_space;
    struct list keyframes;

    /* ExpressionAnimation */
    HSTRING expression;

    /* NaturalMotion */
    IReference_FLOAT *scalar_initial, *scalar_final;
    FLOAT scalar_init_vel;
    IReference_Vector2 *vec2_initial, *vec2_final;
    Vector2 vec2_init_vel;
    IReference_Vector3 *vec3_initial, *vec3_final;
    Vector3 vec3_init_vel;
    FLOAT damping_ratio;
    TimeSpan period;
    FLOAT acceleration, restitution;
};

static inline struct comp_animation *an_from_1(ICompositionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IAnim_iface); }
static inline struct comp_animation *an_from_2(ICompositionAnimation2 *i) { return CONTAINING_RECORD(i, struct comp_animation, IAnim2_iface); }
static inline struct comp_animation *an_from_3(ICompositionAnimation3 *i) { return CONTAINING_RECORD(i, struct comp_animation, IAnim3_iface); }
static inline struct comp_animation *an_from_4(ICompositionAnimation4 *i) { return CONTAINING_RECORD(i, struct comp_animation, IAnim4_iface); }
static inline struct comp_animation *an_from_base(ICompositionAnimationBase *i) { return CONTAINING_RECORD(i, struct comp_animation, IAnimBase_iface); }
static inline struct comp_animation *an_from_kf(IKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IKF_iface); }
static inline struct comp_animation *an_from_kf2(IKeyFrameAnimation2 *i) { return CONTAINING_RECORD(i, struct comp_animation, IKF2_iface); }
static inline struct comp_animation *an_from_kf3(IKeyFrameAnimation3 *i) { return CONTAINING_RECORD(i, struct comp_animation, IKF3_iface); }
static inline struct comp_animation *an_from_skf(IScalarKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IScalarKF_iface); }
static inline struct comp_animation *an_from_v2kf(IVector2KeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IVec2KF_iface); }
static inline struct comp_animation *an_from_v3kf(IVector3KeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IVec3KF_iface); }
static inline struct comp_animation *an_from_v4kf(IVector4KeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IVec4KF_iface); }
static inline struct comp_animation *an_from_ckf(IColorKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IColorKF_iface); }
static inline struct comp_animation *an_from_bkf(IBooleanKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IBoolKF_iface); }
static inline struct comp_animation *an_from_qkf(IQuaternionKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IQuatKF_iface); }
static inline struct comp_animation *an_from_pkf(IPathKeyFrameAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IPathKF_iface); }
static inline struct comp_animation *an_from_expr(IExpressionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IExpr_iface); }
static inline struct comp_animation *an_from_nm(INaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, INatural_iface); }
static inline struct comp_animation *an_from_snm(IScalarNaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IScalarNM_iface); }
static inline struct comp_animation *an_from_v2nm(IVector2NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IVec2NM_iface); }
static inline struct comp_animation *an_from_v3nm(IVector3NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IVec3NM_iface); }
static inline struct comp_animation *an_from_sps(ISpringScalarNaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, ISpringScalar_iface); }
static inline struct comp_animation *an_from_sp2(ISpringVector2NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, ISpringVec2_iface); }
static inline struct comp_animation *an_from_sp3(ISpringVector3NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, ISpringVec3_iface); }
static inline struct comp_animation *an_from_bs(IBounceScalarNaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IBounceScalar_iface); }
static inline struct comp_animation *an_from_b2(IBounceVector2NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IBounceVec2_iface); }
static inline struct comp_animation *an_from_b3(IBounceVector3NaturalMotionAnimation *i) { return CONTAINING_RECORD(i, struct comp_animation, IBounceVec3_iface); }

static HRESULT an_set_ref_param(struct comp_animation *a, HSTRING key, IUnknown *ref_obj)
{
    const WCHAR *ks;
    struct anim_param_entry *cur, *e;
    if (!key) return E_INVALIDARG;
    ks = WindowsGetStringRawBuffer(key, NULL);
    EnterCriticalSection(&a->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &a->params, struct anim_param_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            if (cur->ref_obj) IUnknown_Release(cur->ref_obj);
            cur->ref_obj = ref_obj;
            if (ref_obj) IUnknown_AddRef(ref_obj);
            LeaveCriticalSection(&a->base.cs);
            return S_OK;
        }
    }
    e = calloc(1, sizeof(*e));
    if (!e) { LeaveCriticalSection(&a->base.cs); return E_OUTOFMEMORY; }
    WindowsDuplicateString(key, &e->key);
    e->ref_obj = ref_obj;
    if (ref_obj) IUnknown_AddRef(ref_obj);
    list_add_tail(&a->params, &e->entry);
    LeaveCriticalSection(&a->base.cs);
    return S_OK;
}

static HRESULT WINAPI an_QI(ICompositionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_1(i)->base, iid, o); }
static ULONG WINAPI an_AddRef(ICompositionAnimation *i) { return comp_object_addref(&an_from_1(i)->base); }
static ULONG WINAPI an_Release(ICompositionAnimation *i) { return comp_object_release(&an_from_1(i)->base); }
static HRESULT WINAPI an_GetIids(ICompositionAnimation *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionAnimation, &IID_ICompositionAnimation2, &IID_ICompositionAnimation3, &IID_ICompositionAnimation4, &IID_ICompositionAnimationBase }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI an_GetRuntimeClassName(ICompositionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_1(i)->base, n); }
static HRESULT WINAPI an_GetTrustLevel(ICompositionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_1(i)->base, t); }

static HRESULT WINAPI an_ClearAllParameters(ICompositionAnimation *i)
{
    struct comp_animation *a = an_from_1(i);
    struct anim_param_entry *cur, *next;
    EnterCriticalSection(&a->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &a->params, struct anim_param_entry, entry)
    {
        list_remove(&cur->entry);
        WindowsDeleteString(cur->key);
        if (cur->ref_obj) IUnknown_Release(cur->ref_obj);
        free(cur);
    }
    LeaveCriticalSection(&a->base.cs);
    return S_OK;
}
static HRESULT WINAPI an_ClearParameter(ICompositionAnimation *i, HSTRING key)
{
    struct comp_animation *a = an_from_1(i);
    const WCHAR *ks;
    struct anim_param_entry *cur, *next;
    if (!key) return E_INVALIDARG;
    ks = WindowsGetStringRawBuffer(key, NULL);
    EnterCriticalSection(&a->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &a->params, struct anim_param_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            list_remove(&cur->entry);
            WindowsDeleteString(cur->key);
            if (cur->ref_obj) IUnknown_Release(cur->ref_obj);
            free(cur);
            break;
        }
    }
    LeaveCriticalSection(&a->base.cs);
    return S_OK;
}
static HRESULT WINAPI an_SetColorParameter(ICompositionAnimation *i, HSTRING k, Color v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertColor(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetMatrix3x2Parameter(ICompositionAnimation *i, HSTRING k, Matrix3x2 v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertMatrix3x2(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetMatrix4x4Parameter(ICompositionAnimation *i, HSTRING k, Matrix4x4 v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertMatrix4x4(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetQuaternionParameter(ICompositionAnimation *i, HSTRING k, Quaternion v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertQuaternion(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetReferenceParameter(ICompositionAnimation *i, HSTRING k, ICompositionObject *obj)
{
    return an_set_ref_param(an_from_1(i), k, (IUnknown *)obj);
}
static HRESULT WINAPI an_SetScalarParameter(ICompositionAnimation *i, HSTRING k, FLOAT v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertScalar(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetVector2Parameter(ICompositionAnimation *i, HSTRING k, Vector2 v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertVector2(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetVector3Parameter(ICompositionAnimation *i, HSTRING k, Vector3 v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertVector3(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}
static HRESULT WINAPI an_SetVector4Parameter(ICompositionAnimation *i, HSTRING k, Vector4 v)
{
    ICompositionPropertySet *ps = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_1(i)->base.ICompositionObject_iface, &ps)) && ps)
    { ICompositionPropertySet_InsertVector4(ps, k, v); ICompositionPropertySet_Release(ps); }
    return S_OK;
}

static const ICompositionAnimationVtbl anim_vtbl =
{
    an_QI, an_AddRef, an_Release, an_GetIids, an_GetRuntimeClassName, an_GetTrustLevel,
    an_ClearAllParameters, an_ClearParameter, an_SetColorParameter, an_SetMatrix3x2Parameter,
    an_SetMatrix4x4Parameter, an_SetQuaternionParameter, an_SetReferenceParameter,
    an_SetScalarParameter, an_SetVector2Parameter, an_SetVector3Parameter, an_SetVector4Parameter,
};

static HRESULT WINAPI an2_QI(ICompositionAnimation2 *i, REFIID iid, void **o) { return comp_object_qi(&an_from_2(i)->base, iid, o); }
static ULONG WINAPI an2_AddRef(ICompositionAnimation2 *i) { return comp_object_addref(&an_from_2(i)->base); }
static ULONG WINAPI an2_Release(ICompositionAnimation2 *i) { return comp_object_release(&an_from_2(i)->base); }
static HRESULT WINAPI an2_GetIids(ICompositionAnimation2 *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_2(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI an2_GetRuntimeClassName(ICompositionAnimation2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_2(i)->base, n); }
static HRESULT WINAPI an2_GetTrustLevel(ICompositionAnimation2 *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_2(i)->base, t); }
static HRESULT WINAPI an2_SetBooleanParameter(ICompositionAnimation2 *i, HSTRING k, boolean v)
{
    ICompositionPropertySet *ps = NULL;
    ICompositionPropertySet2 *ps2 = NULL;
    if (SUCCEEDED(ICompositionObject_get_Properties(&an_from_2(i)->base.ICompositionObject_iface, &ps)) && ps)
    {
        if (SUCCEEDED(ICompositionPropertySet_QueryInterface(ps, &IID_ICompositionPropertySet2, (void **)&ps2)))
        { ICompositionPropertySet2_InsertBoolean(ps2, k, v); ICompositionPropertySet2_Release(ps2); }
        ICompositionPropertySet_Release(ps);
    }
    return S_OK;
}
static HRESULT WINAPI an2_get_Target(ICompositionAnimation2 *i, HSTRING *v) { return WindowsDuplicateString(an_from_2(i)->target, v); }
static HRESULT WINAPI an2_put_Target(ICompositionAnimation2 *i, HSTRING v) { struct comp_animation *a = an_from_2(i); WindowsDeleteString(a->target); return WindowsDuplicateString(v, &a->target); }
static const ICompositionAnimation2Vtbl anim2_vtbl = { an2_QI, an2_AddRef, an2_Release, an2_GetIids, an2_GetRuntimeClassName, an2_GetTrustLevel, an2_SetBooleanParameter, an2_get_Target, an2_put_Target };

static HRESULT WINAPI an3_QI(ICompositionAnimation3 *i, REFIID iid, void **o) { return comp_object_qi(&an_from_3(i)->base, iid, o); }
static ULONG WINAPI an3_AddRef(ICompositionAnimation3 *i) { return comp_object_addref(&an_from_3(i)->base); }
static ULONG WINAPI an3_Release(ICompositionAnimation3 *i) { return comp_object_release(&an_from_3(i)->base); }
static HRESULT WINAPI an3_GetIids(ICompositionAnimation3 *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_3(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI an3_GetRuntimeClassName(ICompositionAnimation3 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_3(i)->base, n); }
static HRESULT WINAPI an3_GetTrustLevel(ICompositionAnimation3 *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_3(i)->base, t); }
static HRESULT WINAPI an3_get_InitialValueExpressions(ICompositionAnimation3 *i, IInitialValueExpressionCollection **v)
{
    struct comp_animation *a = an_from_3(i);
    if (!a->init_exprs) comp_init_expr_col_create(a->base.compositor, &a->init_exprs);
    *v = a->init_exprs;
    if (*v) IInitialValueExpressionCollection_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const ICompositionAnimation3Vtbl anim3_vtbl = { an3_QI, an3_AddRef, an3_Release, an3_GetIids, an3_GetRuntimeClassName, an3_GetTrustLevel, an3_get_InitialValueExpressions };

static HRESULT WINAPI an4_QI(ICompositionAnimation4 *i, REFIID iid, void **o) { return comp_object_qi(&an_from_4(i)->base, iid, o); }
static ULONG WINAPI an4_AddRef(ICompositionAnimation4 *i) { return comp_object_addref(&an_from_4(i)->base); }
static ULONG WINAPI an4_Release(ICompositionAnimation4 *i) { return comp_object_release(&an_from_4(i)->base); }
static HRESULT WINAPI an4_GetIids(ICompositionAnimation4 *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_4(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI an4_GetRuntimeClassName(ICompositionAnimation4 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_4(i)->base, n); }
static HRESULT WINAPI an4_GetTrustLevel(ICompositionAnimation4 *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_4(i)->base, t); }
static HRESULT WINAPI an4_SetExprRefParam(ICompositionAnimation4 *i, HSTRING k, IAnimationObject *src) { return an_set_ref_param(an_from_4(i), k, (IUnknown *)src); }
static const ICompositionAnimation4Vtbl anim4_vtbl = { an4_QI, an4_AddRef, an4_Release, an4_GetIids, an4_GetRuntimeClassName, an4_GetTrustLevel, an4_SetExprRefParam };

static HRESULT WINAPI anbase_QI(ICompositionAnimationBase *i, REFIID iid, void **o) { return comp_object_qi(&an_from_base(i)->base, iid, o); }
static ULONG WINAPI anbase_AddRef(ICompositionAnimationBase *i) { return comp_object_addref(&an_from_base(i)->base); }
static ULONG WINAPI anbase_Release(ICompositionAnimationBase *i) { return comp_object_release(&an_from_base(i)->base); }
static HRESULT WINAPI anbase_GetIids(ICompositionAnimationBase *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_base(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI anbase_GetRuntimeClassName(ICompositionAnimationBase *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_base(i)->base, n); }
static HRESULT WINAPI anbase_GetTrustLevel(ICompositionAnimationBase *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_base(i)->base, t); }
static const ICompositionAnimationBaseVtbl anim_base_vtbl = { anbase_QI, anbase_AddRef, anbase_Release, anbase_GetIids, anbase_GetRuntimeClassName, anbase_GetTrustLevel };

/* KeyFrameAnimation */
static struct anim_keyframe_entry *an_add_kf(struct comp_animation *a, FLOAT progress, ICompositionEasingFunction *fn)
{
    struct anim_keyframe_entry *kf = calloc(1, sizeof(*kf));
    if (!kf) return NULL;
    kf->progress = progress;
    if (fn) { kf->easing = fn; ICompositionEasingFunction_AddRef(fn); }
    list_add_tail(&a->keyframes, &kf->entry);
    a->kf_count++;
    return kf;
}

static HRESULT WINAPI kf_QI(IKeyFrameAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_kf(i)->base, iid, o); }
static ULONG WINAPI kf_AddRef(IKeyFrameAnimation *i) { return comp_object_addref(&an_from_kf(i)->base); }
static ULONG WINAPI kf_Release(IKeyFrameAnimation *i) { return comp_object_release(&an_from_kf(i)->base); }
static HRESULT WINAPI kf_GetIids(IKeyFrameAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_kf(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI kf_GetRuntimeClassName(IKeyFrameAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_kf(i)->base, n); }
static HRESULT WINAPI kf_GetTrustLevel(IKeyFrameAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_kf(i)->base, t); }
static HRESULT WINAPI kf_get_DelayTime(IKeyFrameAnimation *i, TimeSpan *v) { *v = an_from_kf(i)->delay_time; return S_OK; }
static HRESULT WINAPI kf_put_DelayTime(IKeyFrameAnimation *i, TimeSpan v) { an_from_kf(i)->delay_time = v; return S_OK; }
static HRESULT WINAPI kf_get_Duration(IKeyFrameAnimation *i, TimeSpan *v) { *v = an_from_kf(i)->duration; return S_OK; }
static HRESULT WINAPI kf_put_Duration(IKeyFrameAnimation *i, TimeSpan v) { an_from_kf(i)->duration = v; return S_OK; }
static HRESULT WINAPI kf_get_IterBehavior(IKeyFrameAnimation *i, AnimationIterationBehavior *v) { *v = an_from_kf(i)->iter_behavior; return S_OK; }
static HRESULT WINAPI kf_put_IterBehavior(IKeyFrameAnimation *i, AnimationIterationBehavior v) { an_from_kf(i)->iter_behavior = v; return S_OK; }
static HRESULT WINAPI kf_get_IterCount(IKeyFrameAnimation *i, INT32 *v) { *v = an_from_kf(i)->iter_count; return S_OK; }
static HRESULT WINAPI kf_put_IterCount(IKeyFrameAnimation *i, INT32 v) { an_from_kf(i)->iter_count = v; return S_OK; }
static HRESULT WINAPI kf_get_KeyFrameCount(IKeyFrameAnimation *i, INT32 *v) { *v = an_from_kf(i)->kf_count; return S_OK; }
static HRESULT WINAPI kf_get_StopBehavior(IKeyFrameAnimation *i, AnimationStopBehavior *v) { *v = an_from_kf(i)->stop_behavior; return S_OK; }
static HRESULT WINAPI kf_put_StopBehavior(IKeyFrameAnimation *i, AnimationStopBehavior v) { an_from_kf(i)->stop_behavior = v; return S_OK; }
static HRESULT WINAPI kf_InsertExprKFWithEasing(IKeyFrameAnimation *i, FLOAT key, HSTRING val, ICompositionEasingFunction *fn)
{
    struct comp_animation *a = an_from_kf(i);
    struct anim_keyframe_entry *kf;
    if (key < 0.0f || key > 1.0f) return E_INVALIDARG;
    EnterCriticalSection(&a->base.cs);
    kf = an_add_kf(a, key, fn);
    if (kf) WindowsDuplicateString(val, &kf->expr);
    LeaveCriticalSection(&a->base.cs);
    return kf ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI kf_InsertExprKF(IKeyFrameAnimation *i, FLOAT key, HSTRING val) { return kf_InsertExprKFWithEasing(i, key, val, NULL); }
static const IKeyFrameAnimationVtbl kf_vtbl = { kf_QI, kf_AddRef, kf_Release, kf_GetIids, kf_GetRuntimeClassName, kf_GetTrustLevel, kf_get_DelayTime, kf_put_DelayTime, kf_get_Duration, kf_put_Duration, kf_get_IterBehavior, kf_put_IterBehavior, kf_get_IterCount, kf_put_IterCount, kf_get_KeyFrameCount, kf_get_StopBehavior, kf_put_StopBehavior, kf_InsertExprKF, kf_InsertExprKFWithEasing };

static HRESULT WINAPI kf2_QI(IKeyFrameAnimation2 *i, REFIID iid, void **o) { return comp_object_qi(&an_from_kf2(i)->base, iid, o); }
static ULONG WINAPI kf2_AddRef(IKeyFrameAnimation2 *i) { return comp_object_addref(&an_from_kf2(i)->base); }
static ULONG WINAPI kf2_Release(IKeyFrameAnimation2 *i) { return comp_object_release(&an_from_kf2(i)->base); }
static HRESULT WINAPI kf2_GetIids(IKeyFrameAnimation2 *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_kf2(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI kf2_GetRuntimeClassName(IKeyFrameAnimation2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_kf2(i)->base, n); }
static HRESULT WINAPI kf2_GetTrustLevel(IKeyFrameAnimation2 *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_kf2(i)->base, t); }
static HRESULT WINAPI kf2_get_Direction(IKeyFrameAnimation2 *i, AnimationDirection *v) { *v = an_from_kf2(i)->direction; return S_OK; }
static HRESULT WINAPI kf2_put_Direction(IKeyFrameAnimation2 *i, AnimationDirection v) { an_from_kf2(i)->direction = v; return S_OK; }
static const IKeyFrameAnimation2Vtbl kf2_vtbl = { kf2_QI, kf2_AddRef, kf2_Release, kf2_GetIids, kf2_GetRuntimeClassName, kf2_GetTrustLevel, kf2_get_Direction, kf2_put_Direction };

static HRESULT WINAPI kf3_QI(IKeyFrameAnimation3 *i, REFIID iid, void **o) { return comp_object_qi(&an_from_kf3(i)->base, iid, o); }
static ULONG WINAPI kf3_AddRef(IKeyFrameAnimation3 *i) { return comp_object_addref(&an_from_kf3(i)->base); }
static ULONG WINAPI kf3_Release(IKeyFrameAnimation3 *i) { return comp_object_release(&an_from_kf3(i)->base); }
static HRESULT WINAPI kf3_GetIids(IKeyFrameAnimation3 *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_kf3(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI kf3_GetRuntimeClassName(IKeyFrameAnimation3 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_kf3(i)->base, n); }
static HRESULT WINAPI kf3_GetTrustLevel(IKeyFrameAnimation3 *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_kf3(i)->base, t); }
static HRESULT WINAPI kf3_get_DelayBehavior(IKeyFrameAnimation3 *i, AnimationDelayBehavior *v) { *v = an_from_kf3(i)->delay_behavior; return S_OK; }
static HRESULT WINAPI kf3_put_DelayBehavior(IKeyFrameAnimation3 *i, AnimationDelayBehavior v) { an_from_kf3(i)->delay_behavior = v; return S_OK; }
static const IKeyFrameAnimation3Vtbl kf3_vtbl = { kf3_QI, kf3_AddRef, kf3_Release, kf3_GetIids, kf3_GetRuntimeClassName, kf3_GetTrustLevel, kf3_get_DelayBehavior, kf3_put_DelayBehavior };

#define TYPED_KF_IMPL(pfx, iface_t, from_fn, val_t, field) \
static HRESULT WINAPI pfx##_QI(iface_t *i, REFIID iid, void **o) { return comp_object_qi(&from_fn(i)->base, iid, o); } \
static ULONG WINAPI pfx##_AddRef(iface_t *i) { return comp_object_addref(&from_fn(i)->base); } \
static ULONG WINAPI pfx##_Release(iface_t *i) { return comp_object_release(&from_fn(i)->base); } \
static HRESULT WINAPI pfx##_GetIids(iface_t *i, ULONG *c, IID **ids) { return an_GetIids(&from_fn(i)->IAnim_iface, c, ids); } \
static HRESULT WINAPI pfx##_GetRuntimeClassName(iface_t *i, HSTRING *n) { return comp_object_get_runtime_class_name(&from_fn(i)->base, n); } \
static HRESULT WINAPI pfx##_GetTrustLevel(iface_t *i, TrustLevel *t) { return comp_object_get_trust_level(&from_fn(i)->base, t); } \
static HRESULT WINAPI pfx##_InsertKFWithEasing(iface_t *i, FLOAT key, val_t v, ICompositionEasingFunction *fn) \
{ \
    struct comp_animation *a = from_fn(i); \
    struct anim_keyframe_entry *kf; \
    if (key < 0.0f || key > 1.0f) return E_INVALIDARG; \
    EnterCriticalSection(&a->base.cs); \
    kf = an_add_kf(a, key, fn); \
    if (kf) kf->u.field = v; \
    LeaveCriticalSection(&a->base.cs); \
    return kf ? S_OK : E_OUTOFMEMORY; \
} \
static HRESULT WINAPI pfx##_InsertKF(iface_t *i, FLOAT key, val_t v) { return pfx##_InsertKFWithEasing(i, key, v, NULL); }

TYPED_KF_IMPL(skf, IScalarKeyFrameAnimation, an_from_skf, FLOAT, scalar)
static const IScalarKeyFrameAnimationVtbl skf_vtbl = { skf_QI, skf_AddRef, skf_Release, skf_GetIids, skf_GetRuntimeClassName, skf_GetTrustLevel, skf_InsertKF, skf_InsertKFWithEasing };

TYPED_KF_IMPL(v2kf, IVector2KeyFrameAnimation, an_from_v2kf, Vector2, vec2)
static const IVector2KeyFrameAnimationVtbl v2kf_vtbl = { v2kf_QI, v2kf_AddRef, v2kf_Release, v2kf_GetIids, v2kf_GetRuntimeClassName, v2kf_GetTrustLevel, v2kf_InsertKF, v2kf_InsertKFWithEasing };

TYPED_KF_IMPL(v3kf, IVector3KeyFrameAnimation, an_from_v3kf, Vector3, vec3)
static const IVector3KeyFrameAnimationVtbl v3kf_vtbl = { v3kf_QI, v3kf_AddRef, v3kf_Release, v3kf_GetIids, v3kf_GetRuntimeClassName, v3kf_GetTrustLevel, v3kf_InsertKF, v3kf_InsertKFWithEasing };

TYPED_KF_IMPL(v4kf, IVector4KeyFrameAnimation, an_from_v4kf, Vector4, vec4)
static const IVector4KeyFrameAnimationVtbl v4kf_vtbl = { v4kf_QI, v4kf_AddRef, v4kf_Release, v4kf_GetIids, v4kf_GetRuntimeClassName, v4kf_GetTrustLevel, v4kf_InsertKF, v4kf_InsertKFWithEasing };

TYPED_KF_IMPL(ckf, IColorKeyFrameAnimation, an_from_ckf, Color, color)
static HRESULT WINAPI ckf_get_ColorSpace(IColorKeyFrameAnimation *i, CompositionColorSpace *v) { *v = an_from_ckf(i)->color_space; return S_OK; }
static HRESULT WINAPI ckf_put_ColorSpace(IColorKeyFrameAnimation *i, CompositionColorSpace v) { an_from_ckf(i)->color_space = v; return S_OK; }
static const IColorKeyFrameAnimationVtbl ckf_vtbl = { ckf_QI, ckf_AddRef, ckf_Release, ckf_GetIids, ckf_GetRuntimeClassName, ckf_GetTrustLevel, ckf_get_ColorSpace, ckf_put_ColorSpace, ckf_InsertKF, ckf_InsertKFWithEasing };

TYPED_KF_IMPL(qkf, IQuaternionKeyFrameAnimation, an_from_qkf, Quaternion, quat)
static const IQuaternionKeyFrameAnimationVtbl qkf_vtbl = { qkf_QI, qkf_AddRef, qkf_Release, qkf_GetIids, qkf_GetRuntimeClassName, qkf_GetTrustLevel, qkf_InsertKF, qkf_InsertKFWithEasing };

static HRESULT WINAPI bkf_QI(IBooleanKeyFrameAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_bkf(i)->base, iid, o); }
static ULONG WINAPI bkf_AddRef(IBooleanKeyFrameAnimation *i) { return comp_object_addref(&an_from_bkf(i)->base); }
static ULONG WINAPI bkf_Release(IBooleanKeyFrameAnimation *i) { return comp_object_release(&an_from_bkf(i)->base); }
static HRESULT WINAPI bkf_GetIids(IBooleanKeyFrameAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_bkf(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI bkf_GetRuntimeClassName(IBooleanKeyFrameAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_bkf(i)->base, n); }
static HRESULT WINAPI bkf_GetTrustLevel(IBooleanKeyFrameAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_bkf(i)->base, t); }
static HRESULT WINAPI bkf_InsertKF(IBooleanKeyFrameAnimation *i, FLOAT key, boolean v)
{
    struct comp_animation *a = an_from_bkf(i);
    struct anim_keyframe_entry *kf;
    if (key < 0.0f || key > 1.0f) return E_INVALIDARG;
    EnterCriticalSection(&a->base.cs);
    kf = an_add_kf(a, key, NULL);
    if (kf) kf->u.bool_val = v;
    LeaveCriticalSection(&a->base.cs);
    return kf ? S_OK : E_OUTOFMEMORY;
}
static const IBooleanKeyFrameAnimationVtbl bkf_vtbl = { bkf_QI, bkf_AddRef, bkf_Release, bkf_GetIids, bkf_GetRuntimeClassName, bkf_GetTrustLevel, bkf_InsertKF };

static HRESULT WINAPI pkf_QI(IPathKeyFrameAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_pkf(i)->base, iid, o); }
static ULONG WINAPI pkf_AddRef(IPathKeyFrameAnimation *i) { return comp_object_addref(&an_from_pkf(i)->base); }
static ULONG WINAPI pkf_Release(IPathKeyFrameAnimation *i) { return comp_object_release(&an_from_pkf(i)->base); }
static HRESULT WINAPI pkf_GetIids(IPathKeyFrameAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_pkf(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI pkf_GetRuntimeClassName(IPathKeyFrameAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_pkf(i)->base, n); }
static HRESULT WINAPI pkf_GetTrustLevel(IPathKeyFrameAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_pkf(i)->base, t); }
static HRESULT WINAPI pkf_InsertKFWithEasing(IPathKeyFrameAnimation *i, FLOAT key, ICompositionPath *path, ICompositionEasingFunction *fn)
{
    struct comp_animation *a = an_from_pkf(i);
    struct anim_keyframe_entry *kf;
    if (key < 0.0f || key > 1.0f) return E_INVALIDARG;
    EnterCriticalSection(&a->base.cs);
    kf = an_add_kf(a, key, fn);
    if (kf && path) { kf->path = path; ICompositionPath_AddRef(path); }
    LeaveCriticalSection(&a->base.cs);
    return kf ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI pkf_InsertKF(IPathKeyFrameAnimation *i, FLOAT key, ICompositionPath *path) { return pkf_InsertKFWithEasing(i, key, path, NULL); }
static const IPathKeyFrameAnimationVtbl pkf_vtbl = { pkf_QI, pkf_AddRef, pkf_Release, pkf_GetIids, pkf_GetRuntimeClassName, pkf_GetTrustLevel, pkf_InsertKF, pkf_InsertKFWithEasing };

/* ExpressionAnimation */
static HRESULT WINAPI expr_QI(IExpressionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_expr(i)->base, iid, o); }
static ULONG WINAPI expr_AddRef(IExpressionAnimation *i) { return comp_object_addref(&an_from_expr(i)->base); }
static ULONG WINAPI expr_Release(IExpressionAnimation *i) { return comp_object_release(&an_from_expr(i)->base); }
static HRESULT WINAPI expr_GetIids(IExpressionAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_expr(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI expr_GetRuntimeClassName(IExpressionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_expr(i)->base, n); }
static HRESULT WINAPI expr_GetTrustLevel(IExpressionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_expr(i)->base, t); }
static HRESULT WINAPI expr_get_Expression(IExpressionAnimation *i, HSTRING *v) { return WindowsDuplicateString(an_from_expr(i)->expression, v); }
static HRESULT WINAPI expr_put_Expression(IExpressionAnimation *i, HSTRING v) { struct comp_animation *a = an_from_expr(i); WindowsDeleteString(a->expression); return WindowsDuplicateString(v, &a->expression); }
static const IExpressionAnimationVtbl expr_vtbl = { expr_QI, expr_AddRef, expr_Release, expr_GetIids, expr_GetRuntimeClassName, expr_GetTrustLevel, expr_get_Expression, expr_put_Expression };

/* NaturalMotionAnimation */
static HRESULT WINAPI nm_QI(INaturalMotionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_nm(i)->base, iid, o); }
static ULONG WINAPI nm_AddRef(INaturalMotionAnimation *i) { return comp_object_addref(&an_from_nm(i)->base); }
static ULONG WINAPI nm_Release(INaturalMotionAnimation *i) { return comp_object_release(&an_from_nm(i)->base); }
static HRESULT WINAPI nm_GetIids(INaturalMotionAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_nm(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI nm_GetRuntimeClassName(INaturalMotionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_nm(i)->base, n); }
static HRESULT WINAPI nm_GetTrustLevel(INaturalMotionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_nm(i)->base, t); }
static HRESULT WINAPI nm_get_DelayBehavior(INaturalMotionAnimation *i, AnimationDelayBehavior *v) { *v = an_from_nm(i)->delay_behavior; return S_OK; }
static HRESULT WINAPI nm_put_DelayBehavior(INaturalMotionAnimation *i, AnimationDelayBehavior v) { an_from_nm(i)->delay_behavior = v; return S_OK; }
static HRESULT WINAPI nm_get_DelayTime(INaturalMotionAnimation *i, TimeSpan *v) { *v = an_from_nm(i)->delay_time; return S_OK; }
static HRESULT WINAPI nm_put_DelayTime(INaturalMotionAnimation *i, TimeSpan v) { an_from_nm(i)->delay_time = v; return S_OK; }
static HRESULT WINAPI nm_get_StopBehavior(INaturalMotionAnimation *i, AnimationStopBehavior *v) { *v = an_from_nm(i)->stop_behavior; return S_OK; }
static HRESULT WINAPI nm_put_StopBehavior(INaturalMotionAnimation *i, AnimationStopBehavior v) { an_from_nm(i)->stop_behavior = v; return S_OK; }
static const INaturalMotionAnimationVtbl nm_vtbl = { nm_QI, nm_AddRef, nm_Release, nm_GetIids, nm_GetRuntimeClassName, nm_GetTrustLevel, nm_get_DelayBehavior, nm_put_DelayBehavior, nm_get_DelayTime, nm_put_DelayTime, nm_get_StopBehavior, nm_put_StopBehavior };

static HRESULT WINAPI snm_QI(IScalarNaturalMotionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_snm(i)->base, iid, o); }
static ULONG WINAPI snm_AddRef(IScalarNaturalMotionAnimation *i) { return comp_object_addref(&an_from_snm(i)->base); }
static ULONG WINAPI snm_Release(IScalarNaturalMotionAnimation *i) { return comp_object_release(&an_from_snm(i)->base); }
static HRESULT WINAPI snm_GetIids(IScalarNaturalMotionAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_snm(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI snm_GetRuntimeClassName(IScalarNaturalMotionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_snm(i)->base, n); }
static HRESULT WINAPI snm_GetTrustLevel(IScalarNaturalMotionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_snm(i)->base, t); }
static HRESULT WINAPI snm_get_Final(IScalarNaturalMotionAnimation *i, IReference_FLOAT **v) { struct comp_animation *a = an_from_snm(i); *v = a->scalar_final; if (*v) IReference_FLOAT_AddRef(*v); return S_OK; }
static HRESULT WINAPI snm_put_Final(IScalarNaturalMotionAnimation *i, IReference_FLOAT *v) { struct comp_animation *a = an_from_snm(i); if (a->scalar_final) IReference_FLOAT_Release(a->scalar_final); a->scalar_final = v; if (v) IReference_FLOAT_AddRef(v); return S_OK; }
static HRESULT WINAPI snm_get_Initial(IScalarNaturalMotionAnimation *i, IReference_FLOAT **v) { struct comp_animation *a = an_from_snm(i); *v = a->scalar_initial; if (*v) IReference_FLOAT_AddRef(*v); return S_OK; }
static HRESULT WINAPI snm_put_Initial(IScalarNaturalMotionAnimation *i, IReference_FLOAT *v) { struct comp_animation *a = an_from_snm(i); if (a->scalar_initial) IReference_FLOAT_Release(a->scalar_initial); a->scalar_initial = v; if (v) IReference_FLOAT_AddRef(v); return S_OK; }
static HRESULT WINAPI snm_get_Vel(IScalarNaturalMotionAnimation *i, FLOAT *v) { *v = an_from_snm(i)->scalar_init_vel; return S_OK; }
static HRESULT WINAPI snm_put_Vel(IScalarNaturalMotionAnimation *i, FLOAT v) { an_from_snm(i)->scalar_init_vel = v; return S_OK; }
static const IScalarNaturalMotionAnimationVtbl snm_vtbl = { snm_QI, snm_AddRef, snm_Release, snm_GetIids, snm_GetRuntimeClassName, snm_GetTrustLevel, snm_get_Final, snm_put_Final, snm_get_Initial, snm_put_Initial, snm_get_Vel, snm_put_Vel };

static HRESULT WINAPI v2nm_QI(IVector2NaturalMotionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_v2nm(i)->base, iid, o); }
static ULONG WINAPI v2nm_AddRef(IVector2NaturalMotionAnimation *i) { return comp_object_addref(&an_from_v2nm(i)->base); }
static ULONG WINAPI v2nm_Release(IVector2NaturalMotionAnimation *i) { return comp_object_release(&an_from_v2nm(i)->base); }
static HRESULT WINAPI v2nm_GetIids(IVector2NaturalMotionAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_v2nm(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI v2nm_GetRuntimeClassName(IVector2NaturalMotionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_v2nm(i)->base, n); }
static HRESULT WINAPI v2nm_GetTrustLevel(IVector2NaturalMotionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_v2nm(i)->base, t); }
static HRESULT WINAPI v2nm_get_Final(IVector2NaturalMotionAnimation *i, IReference_Vector2 **v) { struct comp_animation *a = an_from_v2nm(i); *v = a->vec2_final; if (*v) IReference_Vector2_AddRef(*v); return S_OK; }
static HRESULT WINAPI v2nm_put_Final(IVector2NaturalMotionAnimation *i, IReference_Vector2 *v) { struct comp_animation *a = an_from_v2nm(i); if (a->vec2_final) IReference_Vector2_Release(a->vec2_final); a->vec2_final = v; if (v) IReference_Vector2_AddRef(v); return S_OK; }
static HRESULT WINAPI v2nm_get_Initial(IVector2NaturalMotionAnimation *i, IReference_Vector2 **v) { struct comp_animation *a = an_from_v2nm(i); *v = a->vec2_initial; if (*v) IReference_Vector2_AddRef(*v); return S_OK; }
static HRESULT WINAPI v2nm_put_Initial(IVector2NaturalMotionAnimation *i, IReference_Vector2 *v) { struct comp_animation *a = an_from_v2nm(i); if (a->vec2_initial) IReference_Vector2_Release(a->vec2_initial); a->vec2_initial = v; if (v) IReference_Vector2_AddRef(v); return S_OK; }
static HRESULT WINAPI v2nm_get_Vel(IVector2NaturalMotionAnimation *i, Vector2 *v) { *v = an_from_v2nm(i)->vec2_init_vel; return S_OK; }
static HRESULT WINAPI v2nm_put_Vel(IVector2NaturalMotionAnimation *i, Vector2 v) { an_from_v2nm(i)->vec2_init_vel = v; return S_OK; }
static const IVector2NaturalMotionAnimationVtbl v2nm_vtbl = { v2nm_QI, v2nm_AddRef, v2nm_Release, v2nm_GetIids, v2nm_GetRuntimeClassName, v2nm_GetTrustLevel, v2nm_get_Final, v2nm_put_Final, v2nm_get_Initial, v2nm_put_Initial, v2nm_get_Vel, v2nm_put_Vel };

static HRESULT WINAPI v3nm_QI(IVector3NaturalMotionAnimation *i, REFIID iid, void **o) { return comp_object_qi(&an_from_v3nm(i)->base, iid, o); }
static ULONG WINAPI v3nm_AddRef(IVector3NaturalMotionAnimation *i) { return comp_object_addref(&an_from_v3nm(i)->base); }
static ULONG WINAPI v3nm_Release(IVector3NaturalMotionAnimation *i) { return comp_object_release(&an_from_v3nm(i)->base); }
static HRESULT WINAPI v3nm_GetIids(IVector3NaturalMotionAnimation *i, ULONG *c, IID **ids) { return an_GetIids(&an_from_v3nm(i)->IAnim_iface, c, ids); }
static HRESULT WINAPI v3nm_GetRuntimeClassName(IVector3NaturalMotionAnimation *i, HSTRING *n) { return comp_object_get_runtime_class_name(&an_from_v3nm(i)->base, n); }
static HRESULT WINAPI v3nm_GetTrustLevel(IVector3NaturalMotionAnimation *i, TrustLevel *t) { return comp_object_get_trust_level(&an_from_v3nm(i)->base, t); }
static HRESULT WINAPI v3nm_get_Final(IVector3NaturalMotionAnimation *i, IReference_Vector3 **v) { struct comp_animation *a = an_from_v3nm(i); *v = a->vec3_final; if (*v) IReference_Vector3_AddRef(*v); return S_OK; }
static HRESULT WINAPI v3nm_put_Final(IVector3NaturalMotionAnimation *i, IReference_Vector3 *v) { struct comp_animation *a = an_from_v3nm(i); if (a->vec3_final) IReference_Vector3_Release(a->vec3_final); a->vec3_final = v; if (v) IReference_Vector3_AddRef(v); return S_OK; }
static HRESULT WINAPI v3nm_get_Initial(IVector3NaturalMotionAnimation *i, IReference_Vector3 **v) { struct comp_animation *a = an_from_v3nm(i); *v = a->vec3_initial; if (*v) IReference_Vector3_AddRef(*v); return S_OK; }
static HRESULT WINAPI v3nm_put_Initial(IVector3NaturalMotionAnimation *i, IReference_Vector3 *v) { struct comp_animation *a = an_from_v3nm(i); if (a->vec3_initial) IReference_Vector3_Release(a->vec3_initial); a->vec3_initial = v; if (v) IReference_Vector3_AddRef(v); return S_OK; }
static HRESULT WINAPI v3nm_get_Vel(IVector3NaturalMotionAnimation *i, Vector3 *v) { *v = an_from_v3nm(i)->vec3_init_vel; return S_OK; }
static HRESULT WINAPI v3nm_put_Vel(IVector3NaturalMotionAnimation *i, Vector3 v) { an_from_v3nm(i)->vec3_init_vel = v; return S_OK; }
static const IVector3NaturalMotionAnimationVtbl v3nm_vtbl = { v3nm_QI, v3nm_AddRef, v3nm_Release, v3nm_GetIids, v3nm_GetRuntimeClassName, v3nm_GetTrustLevel, v3nm_get_Final, v3nm_put_Final, v3nm_get_Initial, v3nm_put_Initial, v3nm_get_Vel, v3nm_put_Vel };

#define SPRING_IMPL(pfx, iface_t, from_fn) \
static HRESULT WINAPI pfx##_QI(iface_t *i, REFIID iid, void **o) { return comp_object_qi(&from_fn(i)->base, iid, o); } \
static ULONG WINAPI pfx##_AddRef(iface_t *i) { return comp_object_addref(&from_fn(i)->base); } \
static ULONG WINAPI pfx##_Release(iface_t *i) { return comp_object_release(&from_fn(i)->base); } \
static HRESULT WINAPI pfx##_GetIids(iface_t *i, ULONG *c, IID **ids) { return an_GetIids(&from_fn(i)->IAnim_iface, c, ids); } \
static HRESULT WINAPI pfx##_GetRuntimeClassName(iface_t *i, HSTRING *n) { return comp_object_get_runtime_class_name(&from_fn(i)->base, n); } \
static HRESULT WINAPI pfx##_GetTrustLevel(iface_t *i, TrustLevel *t) { return comp_object_get_trust_level(&from_fn(i)->base, t); } \
static HRESULT WINAPI pfx##_get_Damping(iface_t *i, FLOAT *v) { *v = from_fn(i)->damping_ratio; return S_OK; } \
static HRESULT WINAPI pfx##_put_Damping(iface_t *i, FLOAT v) { from_fn(i)->damping_ratio = v; return S_OK; } \
static HRESULT WINAPI pfx##_get_Period(iface_t *i, TimeSpan *v) { *v = from_fn(i)->period; return S_OK; } \
static HRESULT WINAPI pfx##_put_Period(iface_t *i, TimeSpan v) { from_fn(i)->period = v; return S_OK; } \
static const iface_t##Vtbl pfx##_vtbl = { pfx##_QI, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel, pfx##_get_Damping, pfx##_put_Damping, pfx##_get_Period, pfx##_put_Period };

SPRING_IMPL(sps, ISpringScalarNaturalMotionAnimation, an_from_sps)
SPRING_IMPL(sp2, ISpringVector2NaturalMotionAnimation, an_from_sp2)
SPRING_IMPL(sp3, ISpringVector3NaturalMotionAnimation, an_from_sp3)

#define BOUNCE_IMPL(pfx, iface_t, from_fn) \
static HRESULT WINAPI pfx##_QI(iface_t *i, REFIID iid, void **o) { return comp_object_qi(&from_fn(i)->base, iid, o); } \
static ULONG WINAPI pfx##_AddRef(iface_t *i) { return comp_object_addref(&from_fn(i)->base); } \
static ULONG WINAPI pfx##_Release(iface_t *i) { return comp_object_release(&from_fn(i)->base); } \
static HRESULT WINAPI pfx##_GetIids(iface_t *i, ULONG *c, IID **ids) { return an_GetIids(&from_fn(i)->IAnim_iface, c, ids); } \
static HRESULT WINAPI pfx##_GetRuntimeClassName(iface_t *i, HSTRING *n) { return comp_object_get_runtime_class_name(&from_fn(i)->base, n); } \
static HRESULT WINAPI pfx##_GetTrustLevel(iface_t *i, TrustLevel *t) { return comp_object_get_trust_level(&from_fn(i)->base, t); } \
static HRESULT WINAPI pfx##_get_Accel(iface_t *i, FLOAT *v) { *v = from_fn(i)->acceleration; return S_OK; } \
static HRESULT WINAPI pfx##_put_Accel(iface_t *i, FLOAT v) { from_fn(i)->acceleration = v; return S_OK; } \
static HRESULT WINAPI pfx##_get_Rest(iface_t *i, FLOAT *v) { *v = from_fn(i)->restitution; return S_OK; } \
static HRESULT WINAPI pfx##_put_Rest(iface_t *i, FLOAT v) { from_fn(i)->restitution = v; return S_OK; } \
static const iface_t##Vtbl pfx##_vtbl = { pfx##_QI, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel, pfx##_get_Accel, pfx##_put_Accel, pfx##_get_Rest, pfx##_put_Rest };

BOUNCE_IMPL(bcs, IBounceScalarNaturalMotionAnimation, an_from_bs)
BOUNCE_IMPL(bc2, IBounceVector2NaturalMotionAnimation, an_from_b2)
BOUNCE_IMPL(bc3, IBounceVector3NaturalMotionAnimation, an_from_b3)

static struct comp_animation *comp_anim_from_iface(ICompositionAnimation *iface)
{
    if (!iface || iface->lpVtbl != &anim_vtbl)
        return NULL;
    return an_from_1(iface);
}

static void comp_animation_apply_keyframe(struct comp_object *obj, const WCHAR *prop_name,
        ICompositionAnimation *animation, BOOL use_final)
{
    struct comp_animation *a;
    struct anim_keyframe_entry *cur, *best = NULL;
    IVisual *vis = NULL;
    ICompositionPropertySet *ps = NULL;

    if (!obj || !prop_name || !animation)
        return;
    a = comp_anim_from_iface(animation);
    if (!a)
        return;
    if (a->kind < ANIM_SCALAR_KF || a->kind > ANIM_QUATERNION_KF)
        return;

    EnterCriticalSection(&a->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &a->keyframes, struct anim_keyframe_entry, entry)
    {
        if (cur->expr)
            continue;
        if (!best || (use_final ? (cur->progress >= best->progress) : (cur->progress < best->progress)))
            best = cur;
    }
    if (!best)
    {
        LeaveCriticalSection(&a->base.cs);
        return;
    }

    if (SUCCEEDED(comp_object_qi(obj, &IID_IVisual, (void **)&vis)) && vis)
    {
        if (a->kind == ANIM_SCALAR_KF)
        {
            FLOAT val = best->u.scalar;
            if (!_wcsicmp(prop_name, L"Opacity"))
                IVisual_put_Opacity(vis, val);
            else if (!_wcsicmp(prop_name, L"RotationAngle"))
                IVisual_put_RotationAngle(vis, val);
            else if (!_wcsicmp(prop_name, L"RotationAngleInDegrees"))
                IVisual_put_RotationAngleInDegrees(vis, val);
            else if (!_wcsicmp(prop_name, L"Offset.X") || !_wcsicmp(prop_name, L"Offset.Y") || !_wcsicmp(prop_name, L"Offset.Z"))
            {
                Vector3 v = { 0 };
                IVisual_get_Offset(vis, &v);
                if (prop_name[7] == 'X' || prop_name[7] == 'x') v.X = val;
                else if (prop_name[7] == 'Y' || prop_name[7] == 'y') v.Y = val;
                else v.Z = val;
                IVisual_put_Offset(vis, v);
            }
            else if (!_wcsicmp(prop_name, L"Scale.X") || !_wcsicmp(prop_name, L"Scale.Y") || !_wcsicmp(prop_name, L"Scale.Z"))
            {
                Vector3 v = { 1.0f, 1.0f, 1.0f };
                IVisual_get_Scale(vis, &v);
                if (prop_name[6] == 'X' || prop_name[6] == 'x') v.X = val;
                else if (prop_name[6] == 'Y' || prop_name[6] == 'y') v.Y = val;
                else v.Z = val;
                IVisual_put_Scale(vis, v);
            }
        }
        else if (a->kind == ANIM_VECTOR2_KF)
        {
            Vector2 val = best->u.vec2;
            if (!_wcsicmp(prop_name, L"Size"))
                IVisual_put_Size(vis, val);
            else if (!_wcsicmp(prop_name, L"AnchorPoint"))
                IVisual_put_AnchorPoint(vis, val);
            else if (!_wcsicmp(prop_name, L"Scale.XY"))
            {
                Vector3 v = { 1.0f, 1.0f, 1.0f };
                IVisual_get_Scale(vis, &v);
                v.X = val.X; v.Y = val.Y;
                IVisual_put_Scale(vis, v);
            }
            else if (!_wcsicmp(prop_name, L"Offset.XY"))
            {
                Vector3 v = { 0 };
                IVisual_get_Offset(vis, &v);
                v.X = val.X; v.Y = val.Y;
                IVisual_put_Offset(vis, v);
            }
        }
        else if (a->kind == ANIM_VECTOR3_KF)
        {
            Vector3 val = best->u.vec3;
            if (!_wcsicmp(prop_name, L"Offset"))
                IVisual_put_Offset(vis, val);
            else if (!_wcsicmp(prop_name, L"Scale"))
                IVisual_put_Scale(vis, val);
            else if (!_wcsicmp(prop_name, L"CenterPoint"))
                IVisual_put_CenterPoint(vis, val);
        }
        else if (a->kind == ANIM_QUATERNION_KF)
        {
            if (!_wcsicmp(prop_name, L"Orientation"))
                IVisual_put_Orientation(vis, best->u.quat);
        }
        IVisual_Release(vis);
    }
    else if (SUCCEEDED(comp_object_qi(obj, &IID_ICompositionPropertySet, (void **)&ps)) && ps)
    {
        HSTRING hprop = NULL;
        if (SUCCEEDED(comp_hstring_create(prop_name, &hprop)) && hprop)
        {
            if (a->kind == ANIM_SCALAR_KF)
                ICompositionPropertySet_InsertScalar(ps, hprop, best->u.scalar);
            else if (a->kind == ANIM_VECTOR2_KF)
                ICompositionPropertySet_InsertVector2(ps, hprop, best->u.vec2);
            else if (a->kind == ANIM_VECTOR3_KF)
                ICompositionPropertySet_InsertVector3(ps, hprop, best->u.vec3);
            else if (a->kind == ANIM_VECTOR4_KF)
                ICompositionPropertySet_InsertVector4(ps, hprop, best->u.vec4);
            else if (a->kind == ANIM_COLOR_KF)
                ICompositionPropertySet_InsertColor(ps, hprop, best->u.color);
            else if (a->kind == ANIM_QUATERNION_KF)
                ICompositionPropertySet_InsertQuaternion(ps, hprop, best->u.quat);
            WindowsDeleteString(hprop);
        }
        ICompositionPropertySet_Release(ps);
    }
    LeaveCriticalSection(&a->base.cs);
}

void comp_animation_apply_initial(struct comp_object *obj, const WCHAR *prop_name,
        ICompositionAnimation *animation)
{
    comp_animation_apply_keyframe(obj, prop_name, animation, FALSE);
}

/* Lightweight recursive-descent scalar evaluator for ExpressionAnimation */
struct expr_eval_ctx
{
    struct comp_animation *anim;
    const WCHAR *p;
    BOOL ok;
    int depth;
};

static void expr_skip_ws(struct expr_eval_ctx *ctx)
{
    while (*ctx->p == ' ' || *ctx->p == '\t' || *ctx->p == '\r' || *ctx->p == '\n')
        ctx->p++;
}

static BOOL expr_is_ident_start(WCHAR c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static BOOL expr_is_ident_char(WCHAR c)
{
    return expr_is_ident_start(c) || (c >= '0' && c <= '9');
}

static FLOAT expr_parse_ternary(struct expr_eval_ctx *ctx);

static BOOL expr_lookup_param_scalar(struct comp_animation *a, const WCHAR *ref_name,
        const WCHAR *prop_name, FLOAT *out_val)
{
    if (!a || !ref_name || !out_val) return FALSE;
    if (prop_name && *prop_name)
    {
        IUnknown *ref_obj = NULL;
        struct anim_param_entry *cur;

        EnterCriticalSection(&a->base.cs);
        LIST_FOR_EACH_ENTRY(cur, &a->params, struct anim_param_entry, entry)
        {
            if (cur->key && !_wcsicmp(WindowsGetStringRawBuffer(cur->key, NULL), ref_name))
            {
                ref_obj = cur->ref_obj;
                if (ref_obj) IUnknown_AddRef(ref_obj);
                break;
            }
        }
        LeaveCriticalSection(&a->base.cs);

        if (ref_obj)
        {
            ICompositionPropertySet *ps = NULL;
            IVisual *vis = NULL;
            ICompositionObject *co = NULL;
            BOOL ok = FALSE;

            if (SUCCEEDED(IUnknown_QueryInterface(ref_obj, &IID_ICompositionPropertySet, (void **)&ps)) && ps)
            {
                HSTRING hp = NULL;
                if (SUCCEEDED(comp_hstring_create(prop_name, &hp)) && hp)
                {
                    CompositionGetValueStatus st = CompositionGetValueStatus_NotFound;
                    FLOAT v = 0.0f;
                    if (SUCCEEDED(ICompositionPropertySet_TryGetScalar(ps, hp, &v, &st)) &&
                        st == CompositionGetValueStatus_Succeeded)
                    {
                        *out_val = v;
                        ok = TRUE;
                    }
                    WindowsDeleteString(hp);
                }
                ICompositionPropertySet_Release(ps);
            }
            if (!ok && !_wcsicmp(prop_name, L"Opacity") &&
                SUCCEEDED(IUnknown_QueryInterface(ref_obj, &IID_IVisual, (void **)&vis)) && vis)
            {
                FLOAT v = 1.0f;
                if (SUCCEEDED(IVisual_get_Opacity(vis, &v)))
                {
                    *out_val = v;
                    ok = TRUE;
                }
                IVisual_Release(vis);
            }
            if (!ok && SUCCEEDED(IUnknown_QueryInterface(ref_obj, &IID_ICompositionObject, (void **)&co)) && co)
            {
                if (SUCCEEDED(ICompositionObject_get_Properties(co, &ps)) && ps)
                {
                    HSTRING hp = NULL;
                    if (SUCCEEDED(comp_hstring_create(prop_name, &hp)) && hp)
                    {
                        CompositionGetValueStatus st = CompositionGetValueStatus_NotFound;
                        FLOAT v = 0.0f;
                        if (SUCCEEDED(ICompositionPropertySet_TryGetScalar(ps, hp, &v, &st)) &&
                            st == CompositionGetValueStatus_Succeeded)
                        {
                            *out_val = v;
                            ok = TRUE;
                        }
                        WindowsDeleteString(hp);
                    }
                    ICompositionPropertySet_Release(ps);
                }
                ICompositionObject_Release(co);
            }
            IUnknown_Release(ref_obj);
            return ok;
        }
        return FALSE;
    }
    else
    {
        ICompositionPropertySet *ps = NULL;
        BOOL ok = FALSE;
        if (SUCCEEDED(ICompositionObject_get_Properties(&a->base.ICompositionObject_iface, &ps)) && ps)
        {
            HSTRING hk = NULL;
            if (SUCCEEDED(comp_hstring_create(ref_name, &hk)) && hk)
            {
                CompositionGetValueStatus st = CompositionGetValueStatus_NotFound;
                FLOAT v = 0.0f;
                if (SUCCEEDED(ICompositionPropertySet_TryGetScalar(ps, hk, &v, &st)) &&
                    st == CompositionGetValueStatus_Succeeded)
                {
                    *out_val = v;
                    ok = TRUE;
                }
                WindowsDeleteString(hk);
            }
            ICompositionPropertySet_Release(ps);
        }
        return ok;
    }
}

static FLOAT expr_parse_primary(struct expr_eval_ctx *ctx)
{
    expr_skip_ws(ctx);
    if (!ctx->ok || ctx->depth > 32) { ctx->ok = FALSE; return 0.0f; }

    if (*ctx->p == '(')
    {
        FLOAT v;
        ctx->p++;
        ctx->depth++;
        v = expr_parse_ternary(ctx);
        ctx->depth--;
        expr_skip_ws(ctx);
        if (*ctx->p == ')') ctx->p++;
        else ctx->ok = FALSE;
        return v;
    }

    if ((*ctx->p >= '0' && *ctx->p <= '9') || (*ctx->p == '.' && ctx->p[1] >= '0' && ctx->p[1] <= '9'))
    {
        WCHAR *end = NULL;
        FLOAT v = (FLOAT)wcstod(ctx->p, &end);
        if (end == ctx->p) { ctx->ok = FALSE; return 0.0f; }
        ctx->p = end;
        if (*ctx->p == 'f' || *ctx->p == 'F') ctx->p++;
        return v;
    }

    if (expr_is_ident_start(*ctx->p))
    {
        WCHAR id1[128], id2[128];
        size_t n1 = 0, n2 = 0;
        BOOL has_dot = FALSE;

        while (expr_is_ident_char(*ctx->p) && n1 + 1 < ARRAY_SIZE(id1))
            id1[n1++] = *ctx->p++;
        id1[n1] = 0;

        expr_skip_ws(ctx);
        if (*ctx->p == '.')
        {
            has_dot = TRUE;
            ctx->p++;
            expr_skip_ws(ctx);
            while (expr_is_ident_char(*ctx->p) && n2 + 1 < ARRAY_SIZE(id2))
                id2[n2++] = *ctx->p++;
            id2[n2] = 0;
            expr_skip_ws(ctx);
        }

        if (*ctx->p == '(')
        {
            const WCHAR *fn = (has_dot && !_wcsicmp(id1, L"Math")) ? id2 : id1;
            FLOAT args[4] = { 0 };
            int argc = 0;
            ctx->p++;
            expr_skip_ws(ctx);
            if (*ctx->p != ')')
            {
                while (argc < 4)
                {
                    ctx->depth++;
                    args[argc++] = expr_parse_ternary(ctx);
                    ctx->depth--;
                    expr_skip_ws(ctx);
                    if (*ctx->p == ',') { ctx->p++; continue; }
                    break;
                }
            }
            if (*ctx->p == ')') ctx->p++;
            else { ctx->ok = FALSE; return 0.0f; }

            if (!_wcsicmp(fn, L"clamp") && argc == 3)
            {
                FLOAT x = args[0];
                if (x < args[1]) x = args[1];
                if (x > args[2]) x = args[2];
                return x;
            }
            if (!_wcsicmp(fn, L"min") && argc == 2) return args[0] < args[1] ? args[0] : args[1];
            if (!_wcsicmp(fn, L"max") && argc == 2) return args[0] > args[1] ? args[0] : args[1];
            if (!_wcsicmp(fn, L"abs") && argc == 1) return fabsf(args[0]);
            if (!_wcsicmp(fn, L"lerp") && argc == 3) return args[0] + (args[1] - args[0]) * args[2];
            if (!_wcsicmp(fn, L"floor") && argc == 1) return floorf(args[0]);
            if (!_wcsicmp(fn, L"ceil") && argc == 1) return ceilf(args[0]);
            if (!_wcsicmp(fn, L"round") && argc == 1) return floorf(args[0] + 0.5f);
            if (!_wcsicmp(fn, L"sqrt") && argc == 1) return args[0] >= 0.0f ? sqrtf(args[0]) : 0.0f;
            if (!_wcsicmp(fn, L"pow") && argc == 2) return powf(args[0], args[1]);
            ctx->ok = FALSE;
            return 0.0f;
        }

        {
            FLOAT val = 0.0f;
            if (expr_lookup_param_scalar(ctx->anim, id1, has_dot ? id2 : NULL, &val))
                return val;
        }
        ctx->ok = FALSE;
        return 0.0f;
    }

    ctx->ok = FALSE;
    return 0.0f;
}

static FLOAT expr_parse_unary(struct expr_eval_ctx *ctx)
{
    expr_skip_ws(ctx);
    if (*ctx->p == '+') { ctx->p++; return expr_parse_unary(ctx); }
    if (*ctx->p == '-') { ctx->p++; return -expr_parse_unary(ctx); }
    return expr_parse_primary(ctx);
}

static FLOAT expr_parse_mul(struct expr_eval_ctx *ctx)
{
    FLOAT v = expr_parse_unary(ctx);
    for (;;)
    {
        expr_skip_ws(ctx);
        if (*ctx->p == '*') { ctx->p++; v *= expr_parse_unary(ctx); }
        else if (*ctx->p == '/')
        {
            FLOAT rhs;
            ctx->p++;
            rhs = expr_parse_unary(ctx);
            if (fabsf(rhs) < 1e-12f) { ctx->ok = FALSE; return 0.0f; }
            v /= rhs;
        }
        else break;
    }
    return v;
}

static FLOAT expr_parse_add(struct expr_eval_ctx *ctx)
{
    FLOAT v = expr_parse_mul(ctx);
    for (;;)
    {
        expr_skip_ws(ctx);
        if (*ctx->p == '+') { ctx->p++; v += expr_parse_mul(ctx); }
        else if (*ctx->p == '-') { ctx->p++; v -= expr_parse_mul(ctx); }
        else break;
    }
    return v;
}

static FLOAT expr_parse_cmp(struct expr_eval_ctx *ctx)
{
    FLOAT v = expr_parse_add(ctx);
    expr_skip_ws(ctx);
    if (ctx->p[0] == '<' && ctx->p[1] == '=') { ctx->p += 2; return v <= expr_parse_add(ctx) ? 1.0f : 0.0f; }
    if (ctx->p[0] == '>' && ctx->p[1] == '=') { ctx->p += 2; return v >= expr_parse_add(ctx) ? 1.0f : 0.0f; }
    if (ctx->p[0] == '=' && ctx->p[1] == '=') { ctx->p += 2; return fabsf(v - expr_parse_add(ctx)) < 1e-6f ? 1.0f : 0.0f; }
    if (ctx->p[0] == '!' && ctx->p[1] == '=') { ctx->p += 2; return fabsf(v - expr_parse_add(ctx)) >= 1e-6f ? 1.0f : 0.0f; }
    if (*ctx->p == '<') { ctx->p++; return v < expr_parse_add(ctx) ? 1.0f : 0.0f; }
    if (*ctx->p == '>') { ctx->p++; return v > expr_parse_add(ctx) ? 1.0f : 0.0f; }
    return v;
}

static FLOAT expr_parse_ternary(struct expr_eval_ctx *ctx)
{
    FLOAT cond = expr_parse_cmp(ctx);
    expr_skip_ws(ctx);
    if (*ctx->p == '?')
    {
        FLOAT tval, fval;
        ctx->p++;
        tval = expr_parse_ternary(ctx);
        expr_skip_ws(ctx);
        if (*ctx->p != ':') { ctx->ok = FALSE; return 0.0f; }
        ctx->p++;
        fval = expr_parse_ternary(ctx);
        return (cond != 0.0f) ? tval : fval;
    }
    return cond;
}

static __thread int g_expr_eval_depth = 0;

BOOL comp_object_eval_active_scalar_animation(struct comp_object *obj, const WCHAR *prop_name,
        FLOAT *out_val)
{
    struct comp_active_anim *cur;
    ICompositionAnimation *found = NULL;
    struct comp_animation *a;
    HSTRING expr_hs = NULL;
    BOOL ok = FALSE;

    if (!obj || !prop_name || !out_val) return FALSE;
    if (g_expr_eval_depth >= 12) return FALSE;

    EnterCriticalSection(&obj->cs);
    LIST_FOR_EACH_ENTRY(cur, &obj->active_animations, struct comp_active_anim, entry)
    {
        if (cur->property_name && !_wcsicmp(WindowsGetStringRawBuffer(cur->property_name, NULL), prop_name))
        {
            found = cur->animation;
            if (found) ICompositionAnimation_AddRef(found);
            break;
        }
    }
    LeaveCriticalSection(&obj->cs);

    if (!found) return FALSE;
    a = comp_anim_from_iface(found);
    if (a && a->kind == ANIM_EXPRESSION)
    {
        EnterCriticalSection(&a->base.cs);
        if (a->expression)
            WindowsDuplicateString(a->expression, &expr_hs);
        LeaveCriticalSection(&a->base.cs);

        if (expr_hs)
        {
            struct expr_eval_ctx ctx;
            FLOAT res;
            ctx.anim = a;
            ctx.p = WindowsGetStringRawBuffer(expr_hs, NULL);
            ctx.ok = (ctx.p && *ctx.p);
            ctx.depth = 0;
            g_expr_eval_depth++;
            res = expr_parse_ternary(&ctx);
            g_expr_eval_depth--;
            expr_skip_ws(&ctx);
            if (ctx.ok && *ctx.p == 0 && isfinite(res))
            {
                *out_val = res;
                ok = TRUE;
            }
            WindowsDeleteString(expr_hs);
        }
    }
    ICompositionAnimation_Release(found);
    return ok;
}

static HRESULT anim_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_animation *a = CONTAINING_RECORD(obj, struct comp_animation, base);
    if (IsEqualGUID(iid, &IID_ICompositionAnimation)) { *out = &a->IAnim_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionAnimation2)) { *out = &a->IAnim2_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionAnimation3)) { *out = &a->IAnim3_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionAnimation4)) { *out = &a->IAnim4_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionAnimationBase)) { *out = &a->IAnimBase_iface; return S_OK; }

    if (a->kind >= ANIM_SCALAR_KF && a->kind <= ANIM_PATH_KF)
    {
        if (IsEqualGUID(iid, &IID_IKeyFrameAnimation)) { *out = &a->IKF_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_IKeyFrameAnimation2)) { *out = &a->IKF2_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_IKeyFrameAnimation3)) { *out = &a->IKF3_iface; return S_OK; }
        if (a->kind == ANIM_SCALAR_KF && IsEqualGUID(iid, &IID_IScalarKeyFrameAnimation)) { *out = &a->IScalarKF_iface; return S_OK; }
        if (a->kind == ANIM_VECTOR2_KF && IsEqualGUID(iid, &IID_IVector2KeyFrameAnimation)) { *out = &a->IVec2KF_iface; return S_OK; }
        if (a->kind == ANIM_VECTOR3_KF && IsEqualGUID(iid, &IID_IVector3KeyFrameAnimation)) { *out = &a->IVec3KF_iface; return S_OK; }
        if (a->kind == ANIM_VECTOR4_KF && IsEqualGUID(iid, &IID_IVector4KeyFrameAnimation)) { *out = &a->IVec4KF_iface; return S_OK; }
        if (a->kind == ANIM_COLOR_KF && IsEqualGUID(iid, &IID_IColorKeyFrameAnimation)) { *out = &a->IColorKF_iface; return S_OK; }
        if (a->kind == ANIM_BOOLEAN_KF && IsEqualGUID(iid, &IID_IBooleanKeyFrameAnimation)) { *out = &a->IBoolKF_iface; return S_OK; }
        if (a->kind == ANIM_QUATERNION_KF && IsEqualGUID(iid, &IID_IQuaternionKeyFrameAnimation)) { *out = &a->IQuatKF_iface; return S_OK; }
        if (a->kind == ANIM_PATH_KF && IsEqualGUID(iid, &IID_IPathKeyFrameAnimation)) { *out = &a->IPathKF_iface; return S_OK; }
    }
    else if (a->kind == ANIM_EXPRESSION)
    {
        if (IsEqualGUID(iid, &IID_IExpressionAnimation)) { *out = &a->IExpr_iface; return S_OK; }
    }
    else
    {
        if (IsEqualGUID(iid, &IID_INaturalMotionAnimation)) { *out = &a->INatural_iface; return S_OK; }
        if ((a->kind == ANIM_SPRING_SCALAR || a->kind == ANIM_BOUNCE_SCALAR) && IsEqualGUID(iid, &IID_IScalarNaturalMotionAnimation)) { *out = &a->IScalarNM_iface; return S_OK; }
        if ((a->kind == ANIM_SPRING_VECTOR2 || a->kind == ANIM_BOUNCE_VECTOR2) && IsEqualGUID(iid, &IID_IVector2NaturalMotionAnimation)) { *out = &a->IVec2NM_iface; return S_OK; }
        if ((a->kind == ANIM_SPRING_VECTOR3 || a->kind == ANIM_BOUNCE_VECTOR3) && IsEqualGUID(iid, &IID_IVector3NaturalMotionAnimation)) { *out = &a->IVec3NM_iface; return S_OK; }
        if (a->kind == ANIM_SPRING_SCALAR && IsEqualGUID(iid, &IID_ISpringScalarNaturalMotionAnimation)) { *out = &a->ISpringScalar_iface; return S_OK; }
        if (a->kind == ANIM_SPRING_VECTOR2 && IsEqualGUID(iid, &IID_ISpringVector2NaturalMotionAnimation)) { *out = &a->ISpringVec2_iface; return S_OK; }
        if (a->kind == ANIM_SPRING_VECTOR3 && IsEqualGUID(iid, &IID_ISpringVector3NaturalMotionAnimation)) { *out = &a->ISpringVec3_iface; return S_OK; }
        if (a->kind == ANIM_BOUNCE_SCALAR && IsEqualGUID(iid, &IID_IBounceScalarNaturalMotionAnimation)) { *out = &a->IBounceScalar_iface; return S_OK; }
        if (a->kind == ANIM_BOUNCE_VECTOR2 && IsEqualGUID(iid, &IID_IBounceVector2NaturalMotionAnimation)) { *out = &a->IBounceVec2_iface; return S_OK; }
        if (a->kind == ANIM_BOUNCE_VECTOR3 && IsEqualGUID(iid, &IID_IBounceVector3NaturalMotionAnimation)) { *out = &a->IBounceVec3_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}

static void anim_destroy(struct comp_object *obj)
{
    struct comp_animation *a = CONTAINING_RECORD(obj, struct comp_animation, base);
    struct anim_keyframe_entry *kf, *next;

    an_ClearAllParameters(&a->IAnim_iface);
    WindowsDeleteString(a->target);
    WindowsDeleteString(a->expression);
    if (a->init_exprs) IInitialValueExpressionCollection_Release(a->init_exprs);
    if (a->scalar_initial) IReference_FLOAT_Release(a->scalar_initial);
    if (a->scalar_final) IReference_FLOAT_Release(a->scalar_final);
    if (a->vec2_initial) IReference_Vector2_Release(a->vec2_initial);
    if (a->vec2_final) IReference_Vector2_Release(a->vec2_final);
    if (a->vec3_initial) IReference_Vector3_Release(a->vec3_initial);
    if (a->vec3_final) IReference_Vector3_Release(a->vec3_final);
    LIST_FOR_EACH_ENTRY_SAFE(kf, next, &a->keyframes, struct anim_keyframe_entry, entry)
    {
        list_remove(&kf->entry);
        WindowsDeleteString(kf->expr);
        if (kf->easing) ICompositionEasingFunction_Release(kf->easing);
        if (kf->path) ICompositionPath_Release(kf->path);
        free(kf);
    }
}

static struct comp_animation *comp_anim_alloc(struct comp_compositor *c, enum anim_kind kind, const WCHAR *cls)
{
    struct comp_animation *a = calloc(1, sizeof(*a));
    if (!a) return NULL;
    comp_object_init(&a->base, c, cls, anim_qi, NULL, anim_destroy);
    a->IAnim_iface.lpVtbl = &anim_vtbl;
    a->IAnim2_iface.lpVtbl = &anim2_vtbl;
    a->IAnim3_iface.lpVtbl = &anim3_vtbl;
    a->IAnim4_iface.lpVtbl = &anim4_vtbl;
    a->IAnimBase_iface.lpVtbl = &anim_base_vtbl;
    a->IKF_iface.lpVtbl = &kf_vtbl;
    a->IKF2_iface.lpVtbl = &kf2_vtbl;
    a->IKF3_iface.lpVtbl = &kf3_vtbl;
    a->IScalarKF_iface.lpVtbl = &skf_vtbl;
    a->IVec2KF_iface.lpVtbl = &v2kf_vtbl;
    a->IVec3KF_iface.lpVtbl = &v3kf_vtbl;
    a->IVec4KF_iface.lpVtbl = &v4kf_vtbl;
    a->IColorKF_iface.lpVtbl = &ckf_vtbl;
    a->IBoolKF_iface.lpVtbl = &bkf_vtbl;
    a->IQuatKF_iface.lpVtbl = &qkf_vtbl;
    a->IPathKF_iface.lpVtbl = &pkf_vtbl;
    a->IExpr_iface.lpVtbl = &expr_vtbl;
    a->INatural_iface.lpVtbl = &nm_vtbl;
    a->IScalarNM_iface.lpVtbl = &snm_vtbl;
    a->IVec2NM_iface.lpVtbl = &v2nm_vtbl;
    a->IVec3NM_iface.lpVtbl = &v3nm_vtbl;
    a->ISpringScalar_iface.lpVtbl = &sps_vtbl;
    a->ISpringVec2_iface.lpVtbl = &sp2_vtbl;
    a->ISpringVec3_iface.lpVtbl = &sp3_vtbl;
    a->IBounceScalar_iface.lpVtbl = &bcs_vtbl;
    a->IBounceVec2_iface.lpVtbl = &bc2_vtbl;
    a->IBounceVec3_iface.lpVtbl = &bc3_vtbl;
    a->kind = kind;
    a->iter_count = 1;
    a->duration.Duration = 1000000; /* 100ms default */
    a->damping_ratio = 0.5f;
    a->period.Duration = 500000; /* 50ms default */
    a->restitution = 0.5f;
    list_init(&a->params);
    list_init(&a->keyframes);
    return a;
}

HRESULT comp_scalar_kf_anim_create(struct comp_compositor *c, IScalarKeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_SCALAR_KF, RuntimeClass_Windows_UI_Composition_ScalarKeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IScalarKF_iface; return S_OK; }
HRESULT comp_vector2_kf_anim_create(struct comp_compositor *c, IVector2KeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_VECTOR2_KF, RuntimeClass_Windows_UI_Composition_Vector2KeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IVec2KF_iface; return S_OK; }
HRESULT comp_vector3_kf_anim_create(struct comp_compositor *c, IVector3KeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_VECTOR3_KF, RuntimeClass_Windows_UI_Composition_Vector3KeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IVec3KF_iface; return S_OK; }
HRESULT comp_vector4_kf_anim_create(struct comp_compositor *c, IVector4KeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_VECTOR4_KF, RuntimeClass_Windows_UI_Composition_Vector4KeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IVec4KF_iface; return S_OK; }
HRESULT comp_color_kf_anim_create(struct comp_compositor *c, IColorKeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_COLOR_KF, RuntimeClass_Windows_UI_Composition_ColorKeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IColorKF_iface; return S_OK; }
HRESULT comp_boolean_kf_anim_create(struct comp_compositor *c, IBooleanKeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_BOOLEAN_KF, RuntimeClass_Windows_UI_Composition_BooleanKeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IBoolKF_iface; return S_OK; }
HRESULT comp_quaternion_kf_anim_create(struct comp_compositor *c, IQuaternionKeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_QUATERNION_KF, RuntimeClass_Windows_UI_Composition_QuaternionKeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IQuatKF_iface; return S_OK; }
HRESULT comp_path_kf_anim_create(struct comp_compositor *c, IPathKeyFrameAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_PATH_KF, RuntimeClass_Windows_UI_Composition_PathKeyFrameAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IPathKF_iface; return S_OK; }

HRESULT comp_expression_anim_create(struct comp_compositor *c, HSTRING expression, IExpressionAnimation **out)
{
    struct comp_animation *a = comp_anim_alloc(c, ANIM_EXPRESSION, RuntimeClass_Windows_UI_Composition_ExpressionAnimation);
    if (!a) return E_OUTOFMEMORY;
    if (expression) WindowsDuplicateString(expression, &a->expression);
    *out = &a->IExpr_iface;
    return S_OK;
}

HRESULT comp_spring_scalar_anim_create(struct comp_compositor *c, ISpringScalarNaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_SPRING_SCALAR, RuntimeClass_Windows_UI_Composition_SpringScalarNaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->ISpringScalar_iface; return S_OK; }
HRESULT comp_spring_vector2_anim_create(struct comp_compositor *c, ISpringVector2NaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_SPRING_VECTOR2, RuntimeClass_Windows_UI_Composition_SpringVector2NaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->ISpringVec2_iface; return S_OK; }
HRESULT comp_spring_vector3_anim_create(struct comp_compositor *c, ISpringVector3NaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_SPRING_VECTOR3, RuntimeClass_Windows_UI_Composition_SpringVector3NaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->ISpringVec3_iface; return S_OK; }
HRESULT comp_bounce_scalar_anim_create(struct comp_compositor *c, IBounceScalarNaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_BOUNCE_SCALAR, RuntimeClass_Windows_UI_Composition_BounceScalarNaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IBounceScalar_iface; return S_OK; }
HRESULT comp_bounce_vector2_anim_create(struct comp_compositor *c, IBounceVector2NaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_BOUNCE_VECTOR2, RuntimeClass_Windows_UI_Composition_BounceVector2NaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IBounceVec2_iface; return S_OK; }
HRESULT comp_bounce_vector3_anim_create(struct comp_compositor *c, IBounceVector3NaturalMotionAnimation **out) { struct comp_animation *a = comp_anim_alloc(c, ANIM_BOUNCE_VECTOR3, RuntimeClass_Windows_UI_Composition_BounceVector3NaturalMotionAnimation); if (!a) return E_OUTOFMEMORY; *out = &a->IBounceVec3_iface; return S_OK; }

/* =========================================================================
 * CompositionAnimationGroup, ImplicitAnimationCollection, AnimationController, PropertyInfo
 * ========================================================================= */

struct anim_group_entry { struct list entry; ICompositionAnimation *anim; };

struct comp_anim_group
{
    struct comp_object base;
    ICompositionAnimationGroup IGroup_iface;
    ICompositionAnimationBase IBase_iface;
    struct list items;
    INT32 count;
};
static inline struct comp_anim_group *ag_from_g(ICompositionAnimationGroup *i) { return CONTAINING_RECORD(i, struct comp_anim_group, IGroup_iface); }
static inline struct comp_anim_group *ag_from_b(ICompositionAnimationBase *i) { return CONTAINING_RECORD(i, struct comp_anim_group, IBase_iface); }

static HRESULT WINAPI ag_QI(ICompositionAnimationGroup *i, REFIID iid, void **o) { return comp_object_qi(&ag_from_g(i)->base, iid, o); }
static ULONG WINAPI ag_AddRef(ICompositionAnimationGroup *i) { return comp_object_addref(&ag_from_g(i)->base); }
static ULONG WINAPI ag_Release(ICompositionAnimationGroup *i) { return comp_object_release(&ag_from_g(i)->base); }
static HRESULT WINAPI ag_GetIids(ICompositionAnimationGroup *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionAnimationGroup, &IID_ICompositionAnimationBase }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI ag_GetRuntimeClassName(ICompositionAnimationGroup *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ag_from_g(i)->base, n); }
static HRESULT WINAPI ag_GetTrustLevel(ICompositionAnimationGroup *i, TrustLevel *t) { return comp_object_get_trust_level(&ag_from_g(i)->base, t); }
static HRESULT WINAPI ag_get_Count(ICompositionAnimationGroup *i, INT32 *v) { *v = ag_from_g(i)->count; return S_OK; }
static HRESULT WINAPI ag_Add(ICompositionAnimationGroup *i, ICompositionAnimation *v)
{
    struct comp_anim_group *g = ag_from_g(i);
    struct anim_group_entry *e;
    if (!v) return E_INVALIDARG;
    e = calloc(1, sizeof(*e));
    if (!e) return E_OUTOFMEMORY;
    e->anim = v; ICompositionAnimation_AddRef(v);
    EnterCriticalSection(&g->base.cs);
    list_add_tail(&g->items, &e->entry);
    g->count++;
    LeaveCriticalSection(&g->base.cs);
    return S_OK;
}
static HRESULT WINAPI ag_Remove(ICompositionAnimationGroup *i, ICompositionAnimation *v)
{
    struct comp_anim_group *g = ag_from_g(i);
    struct anim_group_entry *cur, *next;
    EnterCriticalSection(&g->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &g->items, struct anim_group_entry, entry)
    {
        if (cur->anim == v) { list_remove(&cur->entry); g->count--; LeaveCriticalSection(&g->base.cs); ICompositionAnimation_Release(cur->anim); free(cur); return S_OK; }
    }
    LeaveCriticalSection(&g->base.cs);
    return S_OK;
}
static HRESULT WINAPI ag_RemoveAll(ICompositionAnimationGroup *i)
{
    struct comp_anim_group *g = ag_from_g(i);
    struct anim_group_entry *cur, *next;
    EnterCriticalSection(&g->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &g->items, struct anim_group_entry, entry)
    { list_remove(&cur->entry); ICompositionAnimation_Release(cur->anim); free(cur); }
    g->count = 0;
    LeaveCriticalSection(&g->base.cs);
    return S_OK;
}
static const ICompositionAnimationGroupVtbl ag_vtbl = { ag_QI, ag_AddRef, ag_Release, ag_GetIids, ag_GetRuntimeClassName, ag_GetTrustLevel, ag_get_Count, ag_Add, ag_Remove, ag_RemoveAll };

static HRESULT WINAPI agb_QI(ICompositionAnimationBase *i, REFIID iid, void **o) { return comp_object_qi(&ag_from_b(i)->base, iid, o); }
static ULONG WINAPI agb_AddRef(ICompositionAnimationBase *i) { return comp_object_addref(&ag_from_b(i)->base); }
static ULONG WINAPI agb_Release(ICompositionAnimationBase *i) { return comp_object_release(&ag_from_b(i)->base); }
static HRESULT WINAPI agb_GetIids(ICompositionAnimationBase *i, ULONG *c, IID **ids) { return ag_GetIids(&ag_from_b(i)->IGroup_iface, c, ids); }
static HRESULT WINAPI agb_GetRuntimeClassName(ICompositionAnimationBase *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ag_from_b(i)->base, n); }
static HRESULT WINAPI agb_GetTrustLevel(ICompositionAnimationBase *i, TrustLevel *t) { return comp_object_get_trust_level(&ag_from_b(i)->base, t); }
static const ICompositionAnimationBaseVtbl agb_vtbl = { agb_QI, agb_AddRef, agb_Release, agb_GetIids, agb_GetRuntimeClassName, agb_GetTrustLevel };

static HRESULT ag_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_anim_group *g = CONTAINING_RECORD(obj, struct comp_anim_group, base);
    if (IsEqualGUID(iid, &IID_ICompositionAnimationGroup)) { *out = &g->IGroup_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionAnimationBase)) { *out = &g->IBase_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void ag_destroy(struct comp_object *obj) { ag_RemoveAll(&CONTAINING_RECORD(obj, struct comp_anim_group, base)->IGroup_iface); }

HRESULT comp_animation_group_create(struct comp_compositor *c, ICompositionAnimationGroup **out)
{
    struct comp_anim_group *g = calloc(1, sizeof(*g));
    if (!g) return E_OUTOFMEMORY;
    comp_object_init(&g->base, c, RuntimeClass_Windows_UI_Composition_CompositionAnimationGroup, ag_qi, NULL, ag_destroy);
    g->IGroup_iface.lpVtbl = &ag_vtbl;
    g->IBase_iface.lpVtbl = &agb_vtbl;
    list_init(&g->items);
    *out = &g->IGroup_iface;
    return S_OK;
}

/* ImplicitAnimationCollection */
struct impl_anim_entry { struct list entry; HSTRING key; ICompositionAnimationBase *anim; };

struct comp_implicit_anim_col
{
    struct comp_object base;
    IImplicitAnimationCollection ICol_iface;
    IMap_HSTRING_ICompositionAnimationBase IMap_iface;
    struct list entries;
    UINT32 count;
};
static inline struct comp_implicit_anim_col *iac_from_c(IImplicitAnimationCollection *i) { return CONTAINING_RECORD(i, struct comp_implicit_anim_col, ICol_iface); }
static inline struct comp_implicit_anim_col *iac_from_m(IMap_HSTRING_ICompositionAnimationBase *i) { return CONTAINING_RECORD(i, struct comp_implicit_anim_col, IMap_iface); }

static HRESULT WINAPI iac_QI(IImplicitAnimationCollection *i, REFIID iid, void **o) { return comp_object_qi(&iac_from_c(i)->base, iid, o); }
static ULONG WINAPI iac_AddRef(IImplicitAnimationCollection *i) { return comp_object_addref(&iac_from_c(i)->base); }
static ULONG WINAPI iac_Release(IImplicitAnimationCollection *i) { return comp_object_release(&iac_from_c(i)->base); }
static HRESULT WINAPI iac_GetIids(IImplicitAnimationCollection *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IImplicitAnimationCollection, &IID_IMap_HSTRING_ICompositionAnimationBase }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI iac_GetRuntimeClassName(IImplicitAnimationCollection *i, HSTRING *n) { return comp_object_get_runtime_class_name(&iac_from_c(i)->base, n); }
static HRESULT WINAPI iac_GetTrustLevel(IImplicitAnimationCollection *i, TrustLevel *t) { return comp_object_get_trust_level(&iac_from_c(i)->base, t); }
static const IImplicitAnimationCollectionVtbl iac_vtbl = { iac_QI, iac_AddRef, iac_Release, iac_GetIids, iac_GetRuntimeClassName, iac_GetTrustLevel };

static HRESULT WINAPI iacm_QI(IMap_HSTRING_ICompositionAnimationBase *i, REFIID iid, void **o) { return comp_object_qi(&iac_from_m(i)->base, iid, o); }
static ULONG WINAPI iacm_AddRef(IMap_HSTRING_ICompositionAnimationBase *i) { return comp_object_addref(&iac_from_m(i)->base); }
static ULONG WINAPI iacm_Release(IMap_HSTRING_ICompositionAnimationBase *i) { return comp_object_release(&iac_from_m(i)->base); }
static HRESULT WINAPI iacm_GetIids(IMap_HSTRING_ICompositionAnimationBase *i, ULONG *c, IID **ids) { return iac_GetIids(&iac_from_m(i)->ICol_iface, c, ids); }
static HRESULT WINAPI iacm_GetRuntimeClassName(IMap_HSTRING_ICompositionAnimationBase *i, HSTRING *n) { return comp_object_get_runtime_class_name(&iac_from_m(i)->base, n); }
static HRESULT WINAPI iacm_GetTrustLevel(IMap_HSTRING_ICompositionAnimationBase *i, TrustLevel *t) { return comp_object_get_trust_level(&iac_from_m(i)->base, t); }
static HRESULT WINAPI iacm_Lookup(IMap_HSTRING_ICompositionAnimationBase *i, HSTRING key, ICompositionAnimationBase **val)
{
    struct comp_implicit_anim_col *c = iac_from_m(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct impl_anim_entry *cur;
    *val = NULL;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct impl_anim_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        { *val = cur->anim; if (*val) ICompositionAnimationBase_AddRef(*val); LeaveCriticalSection(&c->base.cs); return S_OK; }
    }
    LeaveCriticalSection(&c->base.cs);
    return E_BOUNDS;
}
static HRESULT WINAPI iacm_get_Size(IMap_HSTRING_ICompositionAnimationBase *i, UINT32 *s) { *s = iac_from_m(i)->count; return S_OK; }
static HRESULT WINAPI iacm_HasKey(IMap_HSTRING_ICompositionAnimationBase *i, HSTRING key, boolean *found)
{
    struct comp_implicit_anim_col *c = iac_from_m(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct impl_anim_entry *cur;
    *found = FALSE;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct impl_anim_entry, entry)
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks)) { *found = TRUE; break; }
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI iacm_GetView(IMap_HSTRING_ICompositionAnimationBase *i, IMapView_HSTRING_ICompositionAnimationBase **v) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iacm_Insert(IMap_HSTRING_ICompositionAnimationBase *i, HSTRING key, ICompositionAnimationBase *val, boolean *replaced)
{
    struct comp_implicit_anim_col *c = iac_from_m(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct impl_anim_entry *cur, *e;
    if (replaced) *replaced = FALSE;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->entries, struct impl_anim_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            if (cur->anim) ICompositionAnimationBase_Release(cur->anim);
            cur->anim = val; if (val) ICompositionAnimationBase_AddRef(val);
            if (replaced) *replaced = TRUE;
            LeaveCriticalSection(&c->base.cs);
            return S_OK;
        }
    }
    e = calloc(1, sizeof(*e));
    if (!e) { LeaveCriticalSection(&c->base.cs); return E_OUTOFMEMORY; }
    WindowsDuplicateString(key, &e->key);
    e->anim = val; if (val) ICompositionAnimationBase_AddRef(val);
    list_add_tail(&c->entries, &e->entry);
    c->count++;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI iacm_Remove(IMap_HSTRING_ICompositionAnimationBase *i, HSTRING key)
{
    struct comp_implicit_anim_col *c = iac_from_m(i);
    const WCHAR *ks = WindowsGetStringRawBuffer(key, NULL);
    struct impl_anim_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->entries, struct impl_anim_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), ks))
        {
            list_remove(&cur->entry); WindowsDeleteString(cur->key);
            if (cur->anim) ICompositionAnimationBase_Release(cur->anim);
            free(cur); c->count--; LeaveCriticalSection(&c->base.cs); return S_OK;
        }
    }
    LeaveCriticalSection(&c->base.cs);
    return E_BOUNDS;
}
static HRESULT WINAPI iacm_Clear(IMap_HSTRING_ICompositionAnimationBase *i)
{
    struct comp_implicit_anim_col *c = iac_from_m(i);
    struct impl_anim_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->entries, struct impl_anim_entry, entry)
    { list_remove(&cur->entry); WindowsDeleteString(cur->key); if (cur->anim) ICompositionAnimationBase_Release(cur->anim); free(cur); }
    c->count = 0;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static const IMap_HSTRING_ICompositionAnimationBaseVtbl iacm_vtbl = { iacm_QI, iacm_AddRef, iacm_Release, iacm_GetIids, iacm_GetRuntimeClassName, iacm_GetTrustLevel, iacm_Lookup, iacm_get_Size, iacm_HasKey, iacm_GetView, iacm_Insert, iacm_Remove, iacm_Clear };

static HRESULT iac_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_implicit_anim_col *c = CONTAINING_RECORD(obj, struct comp_implicit_anim_col, base);
    if (IsEqualGUID(iid, &IID_IImplicitAnimationCollection)) { *out = &c->ICol_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IMap_HSTRING_ICompositionAnimationBase)) { *out = &c->IMap_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void iac_destroy(struct comp_object *obj) { iacm_Clear(&CONTAINING_RECORD(obj, struct comp_implicit_anim_col, base)->IMap_iface); }

HRESULT comp_implicit_anim_collection_create(struct comp_compositor *c, IImplicitAnimationCollection **out)
{
    struct comp_implicit_anim_col *col = calloc(1, sizeof(*col));
    if (!col) return E_OUTOFMEMORY;
    comp_object_init(&col->base, c, RuntimeClass_Windows_UI_Composition_ImplicitAnimationCollection, iac_qi, NULL, iac_destroy);
    col->ICol_iface.lpVtbl = &iac_vtbl;
    col->IMap_iface.lpVtbl = &iacm_vtbl;
    list_init(&col->entries);
    *out = &col->ICol_iface;
    return S_OK;
}

/* AnimationController & AnimationPropertyInfo */
struct comp_anim_controller
{
    struct comp_object base;
    IAnimationController IController_iface;
    FLOAT playback_rate, progress;
    AnimationControllerProgressBehavior progress_behavior;
    BOOL paused;
};
static inline struct comp_anim_controller *ac_from_i(IAnimationController *i) { return CONTAINING_RECORD(i, struct comp_anim_controller, IController_iface); }
static HRESULT WINAPI ac_QI(IAnimationController *i, REFIID iid, void **o) { return comp_object_qi(&ac_from_i(i)->base, iid, o); }
static ULONG WINAPI ac_AddRef(IAnimationController *i) { return comp_object_addref(&ac_from_i(i)->base); }
static ULONG WINAPI ac_Release(IAnimationController *i) { return comp_object_release(&ac_from_i(i)->base); }
static HRESULT WINAPI ac_GetIids(IAnimationController *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IAnimationController }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI ac_GetRuntimeClassName(IAnimationController *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ac_from_i(i)->base, n); }
static HRESULT WINAPI ac_GetTrustLevel(IAnimationController *i, TrustLevel *t) { return comp_object_get_trust_level(&ac_from_i(i)->base, t); }
static HRESULT WINAPI ac_get_PlaybackRate(IAnimationController *i, FLOAT *v) { *v = ac_from_i(i)->playback_rate; return S_OK; }
static HRESULT WINAPI ac_put_PlaybackRate(IAnimationController *i, FLOAT v) { ac_from_i(i)->playback_rate = v; return S_OK; }
static HRESULT WINAPI ac_get_Progress(IAnimationController *i, FLOAT *v) { *v = ac_from_i(i)->progress; return S_OK; }
static HRESULT WINAPI ac_put_Progress(IAnimationController *i, FLOAT v) { ac_from_i(i)->progress = v; return S_OK; }
static HRESULT WINAPI ac_get_ProgressBehavior(IAnimationController *i, AnimationControllerProgressBehavior *v) { *v = ac_from_i(i)->progress_behavior; return S_OK; }
static HRESULT WINAPI ac_put_ProgressBehavior(IAnimationController *i, AnimationControllerProgressBehavior v) { ac_from_i(i)->progress_behavior = v; return S_OK; }
static HRESULT WINAPI ac_Pause(IAnimationController *i) { ac_from_i(i)->paused = TRUE; return S_OK; }
static HRESULT WINAPI ac_Resume(IAnimationController *i) { ac_from_i(i)->paused = FALSE; return S_OK; }
static const IAnimationControllerVtbl ac_vtbl = { ac_QI, ac_AddRef, ac_Release, ac_GetIids, ac_GetRuntimeClassName, ac_GetTrustLevel, ac_get_PlaybackRate, ac_put_PlaybackRate, ac_get_Progress, ac_put_Progress, ac_get_ProgressBehavior, ac_put_ProgressBehavior, ac_Pause, ac_Resume };

static HRESULT ac_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_anim_controller *c = CONTAINING_RECORD(obj, struct comp_anim_controller, base);
    if (IsEqualGUID(iid, &IID_IAnimationController)) { *out = &c->IController_iface; return S_OK; }
    return E_NOINTERFACE;
}

HRESULT comp_animation_controller_create(struct comp_compositor *c, IAnimationController **out)
{
    struct comp_anim_controller *a = calloc(1, sizeof(*a));
    if (!a) return E_OUTOFMEMORY;
    comp_object_init(&a->base, c, RuntimeClass_Windows_UI_Composition_AnimationController, ac_qi, NULL, NULL);
    a->IController_iface.lpVtbl = &ac_vtbl;
    a->playback_rate = 1.0f;
    *out = &a->IController_iface;
    return S_OK;
}

struct comp_anim_prop_info
{
    struct comp_object base;
    IAnimationPropertyInfo IInfo_iface;
    AnimationPropertyAccessMode access_mode;
};
static inline struct comp_anim_prop_info *api_from_i(IAnimationPropertyInfo *i) { return CONTAINING_RECORD(i, struct comp_anim_prop_info, IInfo_iface); }
static HRESULT WINAPI api_QI(IAnimationPropertyInfo *i, REFIID iid, void **o) { return comp_object_qi(&api_from_i(i)->base, iid, o); }
static ULONG WINAPI api_AddRef(IAnimationPropertyInfo *i) { return comp_object_addref(&api_from_i(i)->base); }
static ULONG WINAPI api_Release(IAnimationPropertyInfo *i) { return comp_object_release(&api_from_i(i)->base); }
static HRESULT WINAPI api_GetIids(IAnimationPropertyInfo *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IAnimationPropertyInfo }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI api_GetRuntimeClassName(IAnimationPropertyInfo *i, HSTRING *n) { return comp_object_get_runtime_class_name(&api_from_i(i)->base, n); }
static HRESULT WINAPI api_GetTrustLevel(IAnimationPropertyInfo *i, TrustLevel *t) { return comp_object_get_trust_level(&api_from_i(i)->base, t); }
static HRESULT WINAPI api_get_AccessMode(IAnimationPropertyInfo *i, AnimationPropertyAccessMode *v) { *v = api_from_i(i)->access_mode; return S_OK; }
static HRESULT WINAPI api_put_AccessMode(IAnimationPropertyInfo *i, AnimationPropertyAccessMode v) { api_from_i(i)->access_mode = v; return S_OK; }
static const IAnimationPropertyInfoVtbl api_vtbl = { api_QI, api_AddRef, api_Release, api_GetIids, api_GetRuntimeClassName, api_GetTrustLevel, api_get_AccessMode, api_put_AccessMode };

static HRESULT api_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_anim_prop_info *p = CONTAINING_RECORD(obj, struct comp_anim_prop_info, base);
    if (IsEqualGUID(iid, &IID_IAnimationPropertyInfo)) { *out = &p->IInfo_iface; return S_OK; }
    return E_NOINTERFACE;
}

HRESULT comp_animation_property_info_create(struct comp_compositor *c, IAnimationPropertyInfo **out)
{
    struct comp_anim_prop_info *p = calloc(1, sizeof(*p));
    if (!p) return E_OUTOFMEMORY;
    comp_object_init(&p->base, c, RuntimeClass_Windows_UI_Composition_AnimationPropertyInfo, api_qi, NULL, NULL);
    p->IInfo_iface.lpVtbl = &api_vtbl;
    *out = &p->IInfo_iface;
    return S_OK;
}

/* =========================================================================
 * Easing Functions (All 10)
 * ========================================================================= */

enum easing_kind
{
    EASING_LINEAR = 1, EASING_CUBIC_BEZIER, EASING_STEP, EASING_BACK,
    EASING_BOUNCE, EASING_CIRCLE, EASING_ELASTIC, EASING_EXPONENTIAL,
    EASING_POWER, EASING_SINE,
};

struct comp_easing
{
    struct comp_object base;
    ICompositionEasingFunction IEasing_iface;
    ILinearEasingFunction ILinear_iface;
    ICubicBezierEasingFunction ICubic_iface;
    IStepEasingFunction IStep_iface;
    IBackEasingFunction IBack_iface;
    IBounceEasingFunction IBounce_iface;
    ICircleEasingFunction ICircle_iface;
    IElasticEasingFunction IElastic_iface;
    IExponentialEasingFunction IExp_iface;
    IPowerEasingFunction IPower_iface;
    ISineEasingFunction ISine_iface;

    enum easing_kind kind;
    Vector2 p1, p2;
    INT32 step_count, initial_step, final_step;
    boolean is_initial_single, is_final_single;
    CompositionEasingFunctionMode mode;
    FLOAT fval;
    INT32 ival;
};

static inline struct comp_easing *ea_from_base(ICompositionEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IEasing_iface); }
static inline struct comp_easing *ea_from_lin(ILinearEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, ILinear_iface); }
static inline struct comp_easing *ea_from_cb(ICubicBezierEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, ICubic_iface); }
static inline struct comp_easing *ea_from_st(IStepEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IStep_iface); }
static inline struct comp_easing *ea_from_bk(IBackEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IBack_iface); }
static inline struct comp_easing *ea_from_bn(IBounceEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IBounce_iface); }
static inline struct comp_easing *ea_from_ci(ICircleEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, ICircle_iface); }
static inline struct comp_easing *ea_from_el(IElasticEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IElastic_iface); }
static inline struct comp_easing *ea_from_ex(IExponentialEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IExp_iface); }
static inline struct comp_easing *ea_from_pw(IPowerEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, IPower_iface); }
static inline struct comp_easing *ea_from_sn(ISineEasingFunction *i) { return CONTAINING_RECORD(i, struct comp_easing, ISine_iface); }

#define EASING_HDR(pfx, iface_t, from_fn) \
static HRESULT WINAPI pfx##_QI(iface_t *i, REFIID iid, void **o) { return comp_object_qi(&from_fn(i)->base, iid, o); } \
static ULONG WINAPI pfx##_AddRef(iface_t *i) { return comp_object_addref(&from_fn(i)->base); } \
static ULONG WINAPI pfx##_Release(iface_t *i) { return comp_object_release(&from_fn(i)->base); } \
static HRESULT WINAPI pfx##_GetIids(iface_t *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionEasingFunction }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); } \
static HRESULT WINAPI pfx##_GetRuntimeClassName(iface_t *i, HSTRING *n) { return comp_object_get_runtime_class_name(&from_fn(i)->base, n); } \
static HRESULT WINAPI pfx##_GetTrustLevel(iface_t *i, TrustLevel *t) { return comp_object_get_trust_level(&from_fn(i)->base, t); }

EASING_HDR(ea_b, ICompositionEasingFunction, ea_from_base)
static const ICompositionEasingFunctionVtbl ea_base_vtbl = { ea_b_QI, ea_b_AddRef, ea_b_Release, ea_b_GetIids, ea_b_GetRuntimeClassName, ea_b_GetTrustLevel };

EASING_HDR(ea_lin, ILinearEasingFunction, ea_from_lin)
static const ILinearEasingFunctionVtbl ea_lin_vtbl = { ea_lin_QI, ea_lin_AddRef, ea_lin_Release, ea_lin_GetIids, ea_lin_GetRuntimeClassName, ea_lin_GetTrustLevel };

EASING_HDR(ea_cb, ICubicBezierEasingFunction, ea_from_cb)
static HRESULT WINAPI ea_cb_p1(ICubicBezierEasingFunction *i, Vector2 *v) { *v = ea_from_cb(i)->p1; return S_OK; }
static HRESULT WINAPI ea_cb_p2(ICubicBezierEasingFunction *i, Vector2 *v) { *v = ea_from_cb(i)->p2; return S_OK; }
static const ICubicBezierEasingFunctionVtbl ea_cb_vtbl = { ea_cb_QI, ea_cb_AddRef, ea_cb_Release, ea_cb_GetIids, ea_cb_GetRuntimeClassName, ea_cb_GetTrustLevel, ea_cb_p1, ea_cb_p2 };

EASING_HDR(ea_st, IStepEasingFunction, ea_from_st)
static HRESULT WINAPI ea_st_get_FS(IStepEasingFunction *i, INT32 *v) { *v = ea_from_st(i)->final_step; return S_OK; }
static HRESULT WINAPI ea_st_put_FS(IStepEasingFunction *i, INT32 v) { ea_from_st(i)->final_step = v; return S_OK; }
static HRESULT WINAPI ea_st_get_IS(IStepEasingFunction *i, INT32 *v) { *v = ea_from_st(i)->initial_step; return S_OK; }
static HRESULT WINAPI ea_st_put_IS(IStepEasingFunction *i, INT32 v) { ea_from_st(i)->initial_step = v; return S_OK; }
static HRESULT WINAPI ea_st_get_FSF(IStepEasingFunction *i, boolean *v) { *v = ea_from_st(i)->is_final_single; return S_OK; }
static HRESULT WINAPI ea_st_put_FSF(IStepEasingFunction *i, boolean v) { ea_from_st(i)->is_final_single = v; return S_OK; }
static HRESULT WINAPI ea_st_get_ISF(IStepEasingFunction *i, boolean *v) { *v = ea_from_st(i)->is_initial_single; return S_OK; }
static HRESULT WINAPI ea_st_put_ISF(IStepEasingFunction *i, boolean v) { ea_from_st(i)->is_initial_single = v; return S_OK; }
static HRESULT WINAPI ea_st_get_SC(IStepEasingFunction *i, INT32 *v) { *v = ea_from_st(i)->step_count; return S_OK; }
static HRESULT WINAPI ea_st_put_SC(IStepEasingFunction *i, INT32 v) { ea_from_st(i)->step_count = v; return S_OK; }
static const IStepEasingFunctionVtbl ea_st_vtbl = { ea_st_QI, ea_st_AddRef, ea_st_Release, ea_st_GetIids, ea_st_GetRuntimeClassName, ea_st_GetTrustLevel, ea_st_get_FS, ea_st_put_FS, ea_st_get_IS, ea_st_put_IS, ea_st_get_FSF, ea_st_put_FSF, ea_st_get_ISF, ea_st_put_ISF, ea_st_get_SC, ea_st_put_SC };

EASING_HDR(ea_bk, IBackEasingFunction, ea_from_bk)
static HRESULT WINAPI ea_bk_m(IBackEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_bk(i)->mode; return S_OK; }
static HRESULT WINAPI ea_bk_a(IBackEasingFunction *i, FLOAT *v) { *v = ea_from_bk(i)->fval; return S_OK; }
static const IBackEasingFunctionVtbl ea_bk_vtbl = { ea_bk_QI, ea_bk_AddRef, ea_bk_Release, ea_bk_GetIids, ea_bk_GetRuntimeClassName, ea_bk_GetTrustLevel, ea_bk_m, ea_bk_a };

EASING_HDR(ea_bn, IBounceEasingFunction, ea_from_bn)
static HRESULT WINAPI ea_bn_m(IBounceEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_bn(i)->mode; return S_OK; }
static HRESULT WINAPI ea_bn_b(IBounceEasingFunction *i, INT32 *v) { *v = ea_from_bn(i)->ival; return S_OK; }
static HRESULT WINAPI ea_bn_f(IBounceEasingFunction *i, FLOAT *v) { *v = ea_from_bn(i)->fval; return S_OK; }
static const IBounceEasingFunctionVtbl ea_bn_vtbl = { ea_bn_QI, ea_bn_AddRef, ea_bn_Release, ea_bn_GetIids, ea_bn_GetRuntimeClassName, ea_bn_GetTrustLevel, ea_bn_m, ea_bn_b, ea_bn_f };

EASING_HDR(ea_ci, ICircleEasingFunction, ea_from_ci)
static HRESULT WINAPI ea_ci_m(ICircleEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_ci(i)->mode; return S_OK; }
static const ICircleEasingFunctionVtbl ea_ci_vtbl = { ea_ci_QI, ea_ci_AddRef, ea_ci_Release, ea_ci_GetIids, ea_ci_GetRuntimeClassName, ea_ci_GetTrustLevel, ea_ci_m };

EASING_HDR(ea_el, IElasticEasingFunction, ea_from_el)
static HRESULT WINAPI ea_el_m(IElasticEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_el(i)->mode; return S_OK; }
static HRESULT WINAPI ea_el_o(IElasticEasingFunction *i, INT32 *v) { *v = ea_from_el(i)->ival; return S_OK; }
static HRESULT WINAPI ea_el_s(IElasticEasingFunction *i, FLOAT *v) { *v = ea_from_el(i)->fval; return S_OK; }
static const IElasticEasingFunctionVtbl ea_el_vtbl = { ea_el_QI, ea_el_AddRef, ea_el_Release, ea_el_GetIids, ea_el_GetRuntimeClassName, ea_el_GetTrustLevel, ea_el_m, ea_el_o, ea_el_s };

EASING_HDR(ea_ex, IExponentialEasingFunction, ea_from_ex)
static HRESULT WINAPI ea_ex_m(IExponentialEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_ex(i)->mode; return S_OK; }
static HRESULT WINAPI ea_ex_e(IExponentialEasingFunction *i, FLOAT *v) { *v = ea_from_ex(i)->fval; return S_OK; }
static const IExponentialEasingFunctionVtbl ea_ex_vtbl = { ea_ex_QI, ea_ex_AddRef, ea_ex_Release, ea_ex_GetIids, ea_ex_GetRuntimeClassName, ea_ex_GetTrustLevel, ea_ex_m, ea_ex_e };

EASING_HDR(ea_pw, IPowerEasingFunction, ea_from_pw)
static HRESULT WINAPI ea_pw_m(IPowerEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_pw(i)->mode; return S_OK; }
static HRESULT WINAPI ea_pw_p(IPowerEasingFunction *i, FLOAT *v) { *v = ea_from_pw(i)->fval; return S_OK; }
static const IPowerEasingFunctionVtbl ea_pw_vtbl = { ea_pw_QI, ea_pw_AddRef, ea_pw_Release, ea_pw_GetIids, ea_pw_GetRuntimeClassName, ea_pw_GetTrustLevel, ea_pw_m, ea_pw_p };

EASING_HDR(ea_sn, ISineEasingFunction, ea_from_sn)
static HRESULT WINAPI ea_sn_m(ISineEasingFunction *i, CompositionEasingFunctionMode *v) { *v = ea_from_sn(i)->mode; return S_OK; }
static const ISineEasingFunctionVtbl ea_sn_vtbl = { ea_sn_QI, ea_sn_AddRef, ea_sn_Release, ea_sn_GetIids, ea_sn_GetRuntimeClassName, ea_sn_GetTrustLevel, ea_sn_m };

static HRESULT easing_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_easing *e = CONTAINING_RECORD(obj, struct comp_easing, base);
    if (IsEqualGUID(iid, &IID_ICompositionEasingFunction)) { *out = &e->IEasing_iface; return S_OK; }
    switch (e->kind)
    {
    case EASING_LINEAR: if (IsEqualGUID(iid, &IID_ILinearEasingFunction)) { *out = &e->ILinear_iface; return S_OK; } break;
    case EASING_CUBIC_BEZIER: if (IsEqualGUID(iid, &IID_ICubicBezierEasingFunction)) { *out = &e->ICubic_iface; return S_OK; } break;
    case EASING_STEP: if (IsEqualGUID(iid, &IID_IStepEasingFunction)) { *out = &e->IStep_iface; return S_OK; } break;
    case EASING_BACK: if (IsEqualGUID(iid, &IID_IBackEasingFunction)) { *out = &e->IBack_iface; return S_OK; } break;
    case EASING_BOUNCE: if (IsEqualGUID(iid, &IID_IBounceEasingFunction)) { *out = &e->IBounce_iface; return S_OK; } break;
    case EASING_CIRCLE: if (IsEqualGUID(iid, &IID_ICircleEasingFunction)) { *out = &e->ICircle_iface; return S_OK; } break;
    case EASING_ELASTIC: if (IsEqualGUID(iid, &IID_IElasticEasingFunction)) { *out = &e->IElastic_iface; return S_OK; } break;
    case EASING_EXPONENTIAL: if (IsEqualGUID(iid, &IID_IExponentialEasingFunction)) { *out = &e->IExp_iface; return S_OK; } break;
    case EASING_POWER: if (IsEqualGUID(iid, &IID_IPowerEasingFunction)) { *out = &e->IPower_iface; return S_OK; } break;
    case EASING_SINE: if (IsEqualGUID(iid, &IID_ISineEasingFunction)) { *out = &e->ISine_iface; return S_OK; } break;
    }
    return E_NOINTERFACE;
}

static struct comp_easing *comp_easing_alloc(struct comp_compositor *c, enum easing_kind kind, const WCHAR *cls)
{
    struct comp_easing *e = calloc(1, sizeof(*e));
    if (!e) return NULL;
    comp_object_init(&e->base, c, cls, easing_qi, NULL, NULL);
    e->IEasing_iface.lpVtbl = &ea_base_vtbl;
    e->ILinear_iface.lpVtbl = &ea_lin_vtbl;
    e->ICubic_iface.lpVtbl = &ea_cb_vtbl;
    e->IStep_iface.lpVtbl = &ea_st_vtbl;
    e->IBack_iface.lpVtbl = &ea_bk_vtbl;
    e->IBounce_iface.lpVtbl = &ea_bn_vtbl;
    e->ICircle_iface.lpVtbl = &ea_ci_vtbl;
    e->IElastic_iface.lpVtbl = &ea_el_vtbl;
    e->IExp_iface.lpVtbl = &ea_ex_vtbl;
    e->IPower_iface.lpVtbl = &ea_pw_vtbl;
    e->ISine_iface.lpVtbl = &ea_sn_vtbl;
    e->kind = kind;
    return e;
}

HRESULT comp_linear_easing_create(struct comp_compositor *c, ILinearEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_LINEAR, RuntimeClass_Windows_UI_Composition_LinearEasingFunction); if (!e) return E_OUTOFMEMORY; *out = &e->ILinear_iface; return S_OK; }
HRESULT comp_cubic_bezier_easing_create(struct comp_compositor *c, Vector2 p1, Vector2 p2, ICubicBezierEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_CUBIC_BEZIER, RuntimeClass_Windows_UI_Composition_CubicBezierEasingFunction); if (!e) return E_OUTOFMEMORY; e->p1 = p1; e->p2 = p2; *out = &e->ICubic_iface; return S_OK; }
HRESULT comp_step_easing_create(struct comp_compositor *c, INT32 sc, IStepEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_STEP, RuntimeClass_Windows_UI_Composition_StepEasingFunction); if (!e) return E_OUTOFMEMORY; e->step_count = sc; e->final_step = sc; *out = &e->IStep_iface; return S_OK; }
HRESULT comp_back_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, FLOAT amp, IBackEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_BACK, RuntimeClass_Windows_UI_Composition_BackEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; e->fval = amp; *out = &e->IBack_iface; return S_OK; }
HRESULT comp_bounce_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, INT32 b, FLOAT bn, IBounceEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_BOUNCE, RuntimeClass_Windows_UI_Composition_BounceEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; e->ival = b; e->fval = bn; *out = &e->IBounce_iface; return S_OK; }
HRESULT comp_circle_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, ICircleEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_CIRCLE, RuntimeClass_Windows_UI_Composition_CircleEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; *out = &e->ICircle_iface; return S_OK; }
HRESULT comp_elastic_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, INT32 osc, FLOAT sp, IElasticEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_ELASTIC, RuntimeClass_Windows_UI_Composition_ElasticEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; e->ival = osc; e->fval = sp; *out = &e->IElastic_iface; return S_OK; }
HRESULT comp_exponential_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, FLOAT ex, IExponentialEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_EXPONENTIAL, RuntimeClass_Windows_UI_Composition_ExponentialEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; e->fval = ex; *out = &e->IExp_iface; return S_OK; }
HRESULT comp_power_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, FLOAT pw, IPowerEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_POWER, RuntimeClass_Windows_UI_Composition_PowerEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; e->fval = pw; *out = &e->IPower_iface; return S_OK; }
HRESULT comp_sine_easing_create(struct comp_compositor *c, CompositionEasingFunctionMode m, ISineEasingFunction **out) { struct comp_easing *e = comp_easing_alloc(c, EASING_SINE, RuntimeClass_Windows_UI_Composition_SineEasingFunction); if (!e) return E_OUTOFMEMORY; e->mode = m; *out = &e->ISine_iface; return S_OK; }

/* =========================================================================
 * CompositionScopedBatch, CompositionCommitBatch, BatchCompletedEventArgs
 * ========================================================================= */

struct batch_completed_args
{
    struct comp_object base;
    ICompositionBatchCompletedEventArgs IArgs_iface;
};
static inline struct batch_completed_args *bca_from_i(ICompositionBatchCompletedEventArgs *i) { return CONTAINING_RECORD(i, struct batch_completed_args, IArgs_iface); }
static HRESULT WINAPI bca_QI(ICompositionBatchCompletedEventArgs *i, REFIID iid, void **o) { return comp_object_qi(&bca_from_i(i)->base, iid, o); }
static ULONG WINAPI bca_AddRef(ICompositionBatchCompletedEventArgs *i) { return comp_object_addref(&bca_from_i(i)->base); }
static ULONG WINAPI bca_Release(ICompositionBatchCompletedEventArgs *i) { return comp_object_release(&bca_from_i(i)->base); }
static HRESULT WINAPI bca_GetIids(ICompositionBatchCompletedEventArgs *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionBatchCompletedEventArgs }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI bca_GetRuntimeClassName(ICompositionBatchCompletedEventArgs *i, HSTRING *n) { return comp_object_get_runtime_class_name(&bca_from_i(i)->base, n); }
static HRESULT WINAPI bca_GetTrustLevel(ICompositionBatchCompletedEventArgs *i, TrustLevel *t) { return comp_object_get_trust_level(&bca_from_i(i)->base, t); }
static const ICompositionBatchCompletedEventArgsVtbl bca_vtbl = { bca_QI, bca_AddRef, bca_Release, bca_GetIids, bca_GetRuntimeClassName, bca_GetTrustLevel };

static HRESULT bca_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct batch_completed_args *a = CONTAINING_RECORD(obj, struct batch_completed_args, base);
    if (IsEqualGUID(iid, &IID_ICompositionBatchCompletedEventArgs)) { *out = &a->IArgs_iface; return S_OK; }
    return E_NOINTERFACE;
}

static HRESULT batch_completed_args_create(struct comp_compositor *c, ICompositionBatchCompletedEventArgs **out)
{
    struct batch_completed_args *a = calloc(1, sizeof(*a));
    if (!a) return E_OUTOFMEMORY;
    comp_object_init(&a->base, c, RuntimeClass_Windows_UI_Composition_CompositionBatchCompletedEventArgs, bca_qi, NULL, NULL);
    a->IArgs_iface.lpVtbl = &bca_vtbl;
    *out = &a->IArgs_iface;
    return S_OK;
}

struct batch_handler_entry
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *handler;
};

struct batch_anim_entry
{
    struct list entry;
    struct comp_object *obj;
    HSTRING prop_name;
    ICompositionAnimation *anim;
};

struct comp_scoped_batch
{
    struct comp_object base;
    ICompositionScopedBatch IScoped_iface;
    ICompositionCommitBatch ICommit_iface;
    BOOL is_commit;
    CompositionBatchTypes type;
    boolean is_active;
    boolean is_ended;
    struct list handlers;
    struct list anim_entries;
    struct comp_scoped_batch *prev_batch;
    INT64 next_token;
};

void comp_scoped_batch_record_animation(struct comp_object *obj, HSTRING prop_name,
        ICompositionAnimation *animation)
{
    struct comp_compositor *c;
    struct comp_scoped_batch *b;
    struct batch_anim_entry *e;

    if (!obj || !prop_name || !animation || !obj->compositor) return;
    c = obj->compositor;

    EnterCriticalSection(&c->cs);
    b = c->active_batch;
    if (!b || !b->is_active || b->is_ended)
    {
        LeaveCriticalSection(&c->cs);
        return;
    }
    comp_object_addref(&b->base);
    LeaveCriticalSection(&c->cs);

    e = calloc(1, sizeof(*e));
    if (e)
    {
        e->obj = obj;
        comp_object_addref(obj);
        WindowsDuplicateString(prop_name, &e->prop_name);
        e->anim = animation;
        ICompositionAnimation_AddRef(animation);

        EnterCriticalSection(&b->base.cs);
        if (b->is_active && !b->is_ended)
        {
            list_add_tail(&b->anim_entries, &e->entry);
            e = NULL;
        }
        LeaveCriticalSection(&b->base.cs);

        if (e)
        {
            comp_object_release(e->obj);
            WindowsDeleteString(e->prop_name);
            ICompositionAnimation_Release(e->anim);
            free(e);
        }
    }
    comp_object_release(&b->base);
}

static inline struct comp_scoped_batch *sb_from_s(ICompositionScopedBatch *i) { return CONTAINING_RECORD(i, struct comp_scoped_batch, IScoped_iface); }
static inline struct comp_scoped_batch *sb_from_c(ICompositionCommitBatch *i) { return CONTAINING_RECORD(i, struct comp_scoped_batch, ICommit_iface); }

/* DispatcherQueue callback to fire batch Completed on the compositor thread */
struct batch_dq_callback
{
    IDispatcherQueueHandler IHandler_iface;
    LONG ref;
    struct comp_scoped_batch *batch;
};

static void batch_fire_completed_now(struct comp_scoped_batch *b)
{
    struct batch_handler_entry *cur;
    ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs **snap = NULL;
    UINT32 count = 0, i = 0;
    ICompositionBatchCompletedEventArgs *args = NULL;

    EnterCriticalSection(&b->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &b->handlers, struct batch_handler_entry, entry) count++;
    if (count)
    {
        snap = calloc(count, sizeof(*snap));
        if (snap)
        {
            LIST_FOR_EACH_ENTRY(cur, &b->handlers, struct batch_handler_entry, entry)
            {
                snap[i] = cur->handler;
                ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_AddRef(snap[i]);
                i++;
            }
        }
    }
    LeaveCriticalSection(&b->base.cs);

    if (snap && i)
    {
        if (SUCCEEDED(batch_completed_args_create(b->base.compositor, &args)))
        {
            IInspectable *sender = (IInspectable *)&b->base.ICompositionObject_iface;
            for (count = 0; count < i; count++)
                ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_Invoke(snap[count], sender, args);
            ICompositionBatchCompletedEventArgs_Release(args);
        }
        for (count = 0; count < i; count++)
            ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_Release(snap[count]);
        free(snap);
    }
}

static inline struct batch_dq_callback *bdqc_from_i(IDispatcherQueueHandler *i)
{
    return CONTAINING_RECORD(i, struct batch_dq_callback, IHandler_iface);
}
static HRESULT WINAPI bdqc_QI(IDispatcherQueueHandler *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDispatcherQueueHandler))
    { *o = i; InterlockedIncrement(&bdqc_from_i(i)->ref); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI bdqc_AddRef(IDispatcherQueueHandler *i) { return InterlockedIncrement(&bdqc_from_i(i)->ref); }
static ULONG WINAPI bdqc_Release(IDispatcherQueueHandler *i)
{
    struct batch_dq_callback *c = bdqc_from_i(i);
    ULONG ref = InterlockedDecrement(&c->ref);
    if (!ref) { comp_object_release(&c->batch->base); free(c); }
    return ref;
}
static HRESULT WINAPI bdqc_Invoke(IDispatcherQueueHandler *i)
{
    batch_fire_completed_now(bdqc_from_i(i)->batch);
    return S_OK;
}
static const IDispatcherQueueHandlerVtbl bdqc_vtbl = { bdqc_QI, bdqc_AddRef, bdqc_Release, bdqc_Invoke };

static void batch_schedule_completed(struct comp_scoped_batch *b)
{
    if (b->base.compositor && b->base.compositor->dispatcher_queue)
    {
        struct batch_dq_callback *cb = calloc(1, sizeof(*cb));
        if (cb)
        {
            boolean enqueued = FALSE;
            cb->IHandler_iface.lpVtbl = &bdqc_vtbl;
            cb->ref = 1;
            cb->batch = b;
            comp_object_addref(&b->base);
            if (SUCCEEDED(IDispatcherQueue_TryEnqueue(b->base.compositor->dispatcher_queue, &cb->IHandler_iface, &enqueued)) && enqueued)
            {
                IDispatcherQueueHandler_Release(&cb->IHandler_iface);
                return;
            }
            IDispatcherQueueHandler_Release(&cb->IHandler_iface);
        }
    }
    /* No DispatcherQueue pump on this thread: deliver completion immediately */
    batch_fire_completed_now(b);
}

static HRESULT WINAPI sb_QI(ICompositionScopedBatch *i, REFIID iid, void **o) { return comp_object_qi(&sb_from_s(i)->base, iid, o); }
static ULONG WINAPI sb_AddRef(ICompositionScopedBatch *i) { return comp_object_addref(&sb_from_s(i)->base); }
static ULONG WINAPI sb_Release(ICompositionScopedBatch *i) { return comp_object_release(&sb_from_s(i)->base); }
static HRESULT WINAPI sb_GetIids(ICompositionScopedBatch *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionScopedBatch }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI sb_GetRuntimeClassName(ICompositionScopedBatch *i, HSTRING *n) { return comp_object_get_runtime_class_name(&sb_from_s(i)->base, n); }
static HRESULT WINAPI sb_GetTrustLevel(ICompositionScopedBatch *i, TrustLevel *t) { return comp_object_get_trust_level(&sb_from_s(i)->base, t); }
static HRESULT WINAPI sb_get_IsActive(ICompositionScopedBatch *i, boolean *v) { *v = sb_from_s(i)->is_active; return S_OK; }
static HRESULT WINAPI sb_get_IsEnded(ICompositionScopedBatch *i, boolean *v) { *v = sb_from_s(i)->is_ended; return S_OK; }

static HRESULT WINAPI sb_End(ICompositionScopedBatch *i)
{
    struct comp_scoped_batch *b = sb_from_s(i);
    struct comp_compositor *c = b->base.compositor;
    struct list finished = LIST_INIT(finished);
    struct batch_anim_entry *cur, *next;
    BOOL should_fire = FALSE;

    if (c)
    {
        EnterCriticalSection(&c->cs);
        if (c->active_batch == b)
            c->active_batch = b->prev_batch;
        b->prev_batch = NULL;
        LeaveCriticalSection(&c->cs);
    }

    EnterCriticalSection(&b->base.cs);
    if (!b->is_ended)
    {
        b->is_active = FALSE;
        b->is_ended = TRUE;
        list_move_tail(&finished, &b->anim_entries);
        should_fire = TRUE;
    }
    LeaveCriticalSection(&b->base.cs);

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &finished, struct batch_anim_entry, entry)
    {
        list_remove(&cur->entry);
        if (cur->prop_name)
            comp_animation_apply_keyframe(cur->obj, WindowsGetStringRawBuffer(cur->prop_name, NULL), cur->anim, TRUE);
        comp_object_release(cur->obj);
        WindowsDeleteString(cur->prop_name);
        ICompositionAnimation_Release(cur->anim);
        free(cur);
    }

    if (should_fire)
        batch_schedule_completed(b);
    return S_OK;
}
static HRESULT WINAPI sb_Resume(ICompositionScopedBatch *i)
{
    struct comp_scoped_batch *b = sb_from_s(i);
    if (b->is_ended) return E_FAIL;
    b->is_active = TRUE;
    return S_OK;
}
static HRESULT WINAPI sb_Suspend(ICompositionScopedBatch *i)
{
    struct comp_scoped_batch *b = sb_from_s(i);
    if (b->is_ended) return E_FAIL;
    b->is_active = FALSE;
    return S_OK;
}
static HRESULT WINAPI sb_add_Completed(ICompositionScopedBatch *i,
        ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *handler,
        EventRegistrationToken *token)
{
    struct comp_scoped_batch *b = sb_from_s(i);
    struct batch_handler_entry *e;
    BOOL already_ended;

    if (!handler || !token) return E_INVALIDARG;
    e = calloc(1, sizeof(*e));
    if (!e) return E_OUTOFMEMORY;

    EnterCriticalSection(&b->base.cs);
    e->token = ++b->next_token;
    e->handler = handler;
    ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_AddRef(handler);
    list_add_tail(&b->handlers, &e->entry);
    token->value = e->token;
    already_ended = b->is_ended;
    LeaveCriticalSection(&b->base.cs);

    if (already_ended)
        batch_schedule_completed(b);
    return S_OK;
}
static HRESULT WINAPI sb_remove_Completed(ICompositionScopedBatch *i, EventRegistrationToken token)
{
    struct comp_scoped_batch *b = sb_from_s(i);
    struct batch_handler_entry *cur, *next;
    EnterCriticalSection(&b->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &b->handlers, struct batch_handler_entry, entry)
    {
        if (cur->token == token.value)
        {
            list_remove(&cur->entry);
            LeaveCriticalSection(&b->base.cs);
            ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_Release(cur->handler);
            free(cur);
            return S_OK;
        }
    }
    LeaveCriticalSection(&b->base.cs);
    return S_OK;
}
static const ICompositionScopedBatchVtbl scoped_batch_vtbl = { sb_QI, sb_AddRef, sb_Release, sb_GetIids, sb_GetRuntimeClassName, sb_GetTrustLevel, sb_get_IsActive, sb_get_IsEnded, sb_End, sb_Resume, sb_Suspend, sb_add_Completed, sb_remove_Completed };

static HRESULT WINAPI cb_QI(ICompositionCommitBatch *i, REFIID iid, void **o) { return comp_object_qi(&sb_from_c(i)->base, iid, o); }
static ULONG WINAPI cb_AddRef(ICompositionCommitBatch *i) { return comp_object_addref(&sb_from_c(i)->base); }
static ULONG WINAPI cb_Release(ICompositionCommitBatch *i) { return comp_object_release(&sb_from_c(i)->base); }
static HRESULT WINAPI cb_GetIids(ICompositionCommitBatch *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionCommitBatch }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cb_GetRuntimeClassName(ICompositionCommitBatch *i, HSTRING *n) { return comp_object_get_runtime_class_name(&sb_from_c(i)->base, n); }
static HRESULT WINAPI cb_GetTrustLevel(ICompositionCommitBatch *i, TrustLevel *t) { return comp_object_get_trust_level(&sb_from_c(i)->base, t); }
static HRESULT WINAPI cb_get_IsActive(ICompositionCommitBatch *i, boolean *v) { *v = sb_from_c(i)->is_active; return S_OK; }
static HRESULT WINAPI cb_get_IsEnded(ICompositionCommitBatch *i, boolean *v) { *v = sb_from_c(i)->is_ended; return S_OK; }
static HRESULT WINAPI cb_add_Completed(ICompositionCommitBatch *i, ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *h, EventRegistrationToken *t) { return sb_add_Completed(&sb_from_c(i)->IScoped_iface, h, t); }
static HRESULT WINAPI cb_remove_Completed(ICompositionCommitBatch *i, EventRegistrationToken t) { return sb_remove_Completed(&sb_from_c(i)->IScoped_iface, t); }
static const ICompositionCommitBatchVtbl commit_batch_vtbl = { cb_QI, cb_AddRef, cb_Release, cb_GetIids, cb_GetRuntimeClassName, cb_GetTrustLevel, cb_get_IsActive, cb_get_IsEnded, cb_add_Completed, cb_remove_Completed };

static HRESULT sb_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_scoped_batch *b = CONTAINING_RECORD(obj, struct comp_scoped_batch, base);
    if (!b->is_commit && IsEqualGUID(iid, &IID_ICompositionScopedBatch)) { *out = &b->IScoped_iface; return S_OK; }
    if (b->is_commit && IsEqualGUID(iid, &IID_ICompositionCommitBatch)) { *out = &b->ICommit_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void sb_destroy(struct comp_object *obj)
{
    struct comp_scoped_batch *b = CONTAINING_RECORD(obj, struct comp_scoped_batch, base);
    struct batch_handler_entry *cur, *next;
    struct batch_anim_entry *ac, *an;

    if (b->base.compositor)
    {
        EnterCriticalSection(&b->base.compositor->cs);
        if (b->base.compositor->active_batch == b)
            b->base.compositor->active_batch = b->prev_batch;
        b->prev_batch = NULL;
        LeaveCriticalSection(&b->base.compositor->cs);
    }

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &b->handlers, struct batch_handler_entry, entry)
    {
        list_remove(&cur->entry);
        ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs_Release(cur->handler);
        free(cur);
    }
    LIST_FOR_EACH_ENTRY_SAFE(ac, an, &b->anim_entries, struct batch_anim_entry, entry)
    {
        list_remove(&ac->entry);
        comp_object_release(ac->obj);
        WindowsDeleteString(ac->prop_name);
        ICompositionAnimation_Release(ac->anim);
        free(ac);
    }
}

HRESULT comp_scoped_batch_create(struct comp_compositor *c, CompositionBatchTypes type, ICompositionScopedBatch **out)
{
    struct comp_scoped_batch *b;
    if (!out) return E_POINTER;
    b = calloc(1, sizeof(*b));
    if (!b) return E_OUTOFMEMORY;
    comp_object_init(&b->base, c, RuntimeClass_Windows_UI_Composition_CompositionScopedBatch, sb_qi, NULL, sb_destroy);
    b->IScoped_iface.lpVtbl = &scoped_batch_vtbl;
    b->ICommit_iface.lpVtbl = &commit_batch_vtbl;
    b->type = type;
    b->is_active = TRUE;
    b->is_ended = FALSE;
    list_init(&b->handlers);
    list_init(&b->anim_entries);
    if (c)
    {
        EnterCriticalSection(&c->cs);
        b->prev_batch = c->active_batch;
        c->active_batch = b;
        LeaveCriticalSection(&c->cs);
    }
    *out = &b->IScoped_iface;
    return S_OK;
}

HRESULT comp_commit_batch_create(struct comp_compositor *c, CompositionBatchTypes type, ICompositionCommitBatch **out)
{
    struct comp_scoped_batch *b;
    if (!out) return E_POINTER;
    b = calloc(1, sizeof(*b));
    if (!b) return E_OUTOFMEMORY;
    comp_object_init(&b->base, c, RuntimeClass_Windows_UI_Composition_CompositionCommitBatch, sb_qi, NULL, sb_destroy);
    b->IScoped_iface.lpVtbl = &scoped_batch_vtbl;
    b->ICommit_iface.lpVtbl = &commit_batch_vtbl;
    b->is_commit = TRUE;
    b->type = type;
    b->is_active = FALSE;
    b->is_ended = TRUE;
    list_init(&b->handlers);
    list_init(&b->anim_entries);
    *out = &b->ICommit_iface;
    return S_OK;
}
