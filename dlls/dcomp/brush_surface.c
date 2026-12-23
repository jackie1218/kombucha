/*
 * Windows.UI.Composition Brushes, Effects, GraphicsDevice, and Surfaces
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
 * CompositionColorGradientStop & Collection
 * ========================================================================= */

struct comp_gradient_stop
{
    struct comp_object base;
    ICompositionColorGradientStop ICompositionColorGradientStop_iface;
    Color color;
    FLOAT offset;
};

static inline struct comp_gradient_stop *gstop_from_iface(ICompositionColorGradientStop *i)
{
    return CONTAINING_RECORD(i, struct comp_gradient_stop, ICompositionColorGradientStop_iface);
}

static HRESULT WINAPI gstop_QI(ICompositionColorGradientStop *i, REFIID iid, void **o) { return comp_object_qi(&gstop_from_iface(i)->base, iid, o); }
static ULONG WINAPI gstop_AddRef(ICompositionColorGradientStop *i) { return comp_object_addref(&gstop_from_iface(i)->base); }
static ULONG WINAPI gstop_Release(ICompositionColorGradientStop *i) { return comp_object_release(&gstop_from_iface(i)->base); }
static HRESULT WINAPI gstop_GetIids(ICompositionColorGradientStop *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionColorGradientStop }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI gstop_GetRuntimeClassName(ICompositionColorGradientStop *i, HSTRING *n) { return comp_object_get_runtime_class_name(&gstop_from_iface(i)->base, n); }
static HRESULT WINAPI gstop_GetTrustLevel(ICompositionColorGradientStop *i, TrustLevel *t) { return comp_object_get_trust_level(&gstop_from_iface(i)->base, t); }
static HRESULT WINAPI gstop_get_Color(ICompositionColorGradientStop *i, Color *v) { if (!v) return E_POINTER; *v = gstop_from_iface(i)->color; return S_OK; }
static HRESULT WINAPI gstop_put_Color(ICompositionColorGradientStop *i, Color v) { gstop_from_iface(i)->color = v; return S_OK; }
static HRESULT WINAPI gstop_get_Offset(ICompositionColorGradientStop *i, FLOAT *v) { if (!v) return E_POINTER; *v = gstop_from_iface(i)->offset; return S_OK; }
static HRESULT WINAPI gstop_put_Offset(ICompositionColorGradientStop *i, FLOAT v) { gstop_from_iface(i)->offset = v; return S_OK; }

static const ICompositionColorGradientStopVtbl gstop_vtbl =
{
    gstop_QI, gstop_AddRef, gstop_Release, gstop_GetIids, gstop_GetRuntimeClassName, gstop_GetTrustLevel,
    gstop_get_Color, gstop_put_Color, gstop_get_Offset, gstop_put_Offset,
};

static HRESULT gstop_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_gradient_stop *s = CONTAINING_RECORD(obj, struct comp_gradient_stop, base);
    if (IsEqualGUID(iid, &IID_ICompositionColorGradientStop)) { *out = &s->ICompositionColorGradientStop_iface; return S_OK; }
    return E_NOINTERFACE;
}

HRESULT comp_color_gradient_stop_create(struct comp_compositor *compositor, FLOAT offset, Color color,
        ICompositionColorGradientStop **out)
{
    struct comp_gradient_stop *s;
    if (!out) return E_POINTER;
    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionColorGradientStop,
            gstop_qi, NULL, NULL);
    s->ICompositionColorGradientStop_iface.lpVtbl = &gstop_vtbl;
    s->offset = offset;
    s->color = color;
    *out = &s->ICompositionColorGradientStop_iface;
    return S_OK;
}

struct comp_gradient_stop_collection
{
    ICompositionColorGradientStopCollection ICollection_iface;
    IVector_CompositionColorGradientStop IVector_iface;
    IIterable_CompositionColorGradientStop IIterable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    ICompositionColorGradientStop **items;
    UINT32 count, capacity;
};

static inline struct comp_gradient_stop_collection *gscol_from_col(ICompositionColorGradientStopCollection *i) { return CONTAINING_RECORD(i, struct comp_gradient_stop_collection, ICollection_iface); }
static inline struct comp_gradient_stop_collection *gscol_from_vec(IVector_CompositionColorGradientStop *i) { return CONTAINING_RECORD(i, struct comp_gradient_stop_collection, IVector_iface); }
static inline struct comp_gradient_stop_collection *gscol_from_iter(IIterable_CompositionColorGradientStop *i) { return CONTAINING_RECORD(i, struct comp_gradient_stop_collection, IIterable_iface); }
static inline struct comp_gradient_stop_collection *gscol_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_gradient_stop_collection, IAgileObject_iface); }

static HRESULT gscol_qi_common(struct comp_gradient_stop_collection *col, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ICompositionColorGradientStopCollection))
        *out = &col->ICollection_iface;
    else if (IsEqualGUID(iid, &IID_IVector_CompositionColorGradientStop))
        *out = &col->IVector_iface;
    else if (IsEqualGUID(iid, &IID_IIterable_CompositionColorGradientStop))
        *out = &col->IIterable_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &col->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&col->ref);
    return S_OK;
}

static ULONG gscol_release_common(struct comp_gradient_stop_collection *col)
{
    ULONG ref = InterlockedDecrement(&col->ref);
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < col->count; i++) ICompositionColorGradientStop_Release(col->items[i]);
        free(col->items);
        DeleteCriticalSection(&col->cs);
        dcomp_module_unlock();
        free(col);
    }
    return ref;
}

static HRESULT WINAPI gscol_QI(ICompositionColorGradientStopCollection *i, REFIID iid, void **o) { return gscol_qi_common(gscol_from_col(i), iid, o); }
static ULONG WINAPI gscol_AddRef(ICompositionColorGradientStopCollection *i) { return InterlockedIncrement(&gscol_from_col(i)->ref); }
static ULONG WINAPI gscol_Release(ICompositionColorGradientStopCollection *i) { return gscol_release_common(gscol_from_col(i)); }
static HRESULT WINAPI gscol_GetIids(ICompositionColorGradientStopCollection *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionColorGradientStopCollection, &IID_IVector_CompositionColorGradientStop, &IID_IIterable_CompositionColorGradientStop }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI gscol_GetRuntimeClassName(ICompositionColorGradientStopCollection *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionColorGradientStopCollection, n); }
static HRESULT WINAPI gscol_GetTrustLevel(ICompositionColorGradientStopCollection *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static const ICompositionColorGradientStopCollectionVtbl gscol_vtbl = { gscol_QI, gscol_AddRef, gscol_Release, gscol_GetIids, gscol_GetRuntimeClassName, gscol_GetTrustLevel };

static HRESULT WINAPI gsvec_QI(IVector_CompositionColorGradientStop *i, REFIID iid, void **o) { return gscol_qi_common(gscol_from_vec(i), iid, o); }
static ULONG WINAPI gsvec_AddRef(IVector_CompositionColorGradientStop *i) { return InterlockedIncrement(&gscol_from_vec(i)->ref); }
static ULONG WINAPI gsvec_Release(IVector_CompositionColorGradientStop *i) { return gscol_release_common(gscol_from_vec(i)); }
static HRESULT WINAPI gsvec_GetIids(IVector_CompositionColorGradientStop *i, ULONG *c, IID **ids) { return gscol_GetIids(&gscol_from_vec(i)->ICollection_iface, c, ids); }
static HRESULT WINAPI gsvec_GetRuntimeClassName(IVector_CompositionColorGradientStop *i, HSTRING *n) { return gscol_GetRuntimeClassName(&gscol_from_vec(i)->ICollection_iface, n); }
static HRESULT WINAPI gsvec_GetTrustLevel(IVector_CompositionColorGradientStop *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI gsvec_GetAt(IVector_CompositionColorGradientStop *i, UINT32 idx, ICompositionColorGradientStop **out)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    if (!out) return E_POINTER;
    EnterCriticalSection(&col->cs);
    if (idx >= col->count) { LeaveCriticalSection(&col->cs); return E_BOUNDS; }
    *out = col->items[idx];
    ICompositionColorGradientStop_AddRef(*out);
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_get_Size(IVector_CompositionColorGradientStop *i, UINT32 *s) { if (!s) return E_POINTER; *s = gscol_from_vec(i)->count; return S_OK; }
static HRESULT WINAPI gsvec_GetView(IVector_CompositionColorGradientStop *i, IVectorView_CompositionColorGradientStop **v) { if (!v) return E_POINTER; *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI gsvec_IndexOf(IVector_CompositionColorGradientStop *i, ICompositionColorGradientStop *val, UINT32 *idx, boolean *found)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    UINT32 k;
    *found = FALSE; *idx = 0;
    EnterCriticalSection(&col->cs);
    for (k = 0; k < col->count; k++) if (col->items[k] == val) { *idx = k; *found = TRUE; break; }
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_SetAt(IVector_CompositionColorGradientStop *i, UINT32 idx, ICompositionColorGradientStop *val)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    if (!val) return E_INVALIDARG;
    EnterCriticalSection(&col->cs);
    if (idx >= col->count) { LeaveCriticalSection(&col->cs); return E_BOUNDS; }
    ICompositionColorGradientStop_Release(col->items[idx]);
    col->items[idx] = val;
    ICompositionColorGradientStop_AddRef(val);
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_InsertAt(IVector_CompositionColorGradientStop *i, UINT32 idx, ICompositionColorGradientStop *val)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    if (!val) return E_INVALIDARG;
    EnterCriticalSection(&col->cs);
    if (idx > col->count) { LeaveCriticalSection(&col->cs); return E_BOUNDS; }
    if (col->count == col->capacity)
    {
        UINT32 nc = col->capacity ? col->capacity * 2 : 8;
        ICompositionColorGradientStop **n = realloc(col->items, nc * sizeof(*n));
        if (!n) { LeaveCriticalSection(&col->cs); return E_OUTOFMEMORY; }
        col->items = n; col->capacity = nc;
    }
    if (idx < col->count) memmove(&col->items[idx + 1], &col->items[idx], (col->count - idx) * sizeof(*col->items));
    col->items[idx] = val;
    ICompositionColorGradientStop_AddRef(val);
    col->count++;
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_RemoveAt(IVector_CompositionColorGradientStop *i, UINT32 idx)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    EnterCriticalSection(&col->cs);
    if (idx >= col->count) { LeaveCriticalSection(&col->cs); return E_BOUNDS; }
    ICompositionColorGradientStop_Release(col->items[idx]);
    if (idx + 1 < col->count) memmove(&col->items[idx], &col->items[idx + 1], (col->count - idx - 1) * sizeof(*col->items));
    col->count--;
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_Append(IVector_CompositionColorGradientStop *i, ICompositionColorGradientStop *val) { return gsvec_InsertAt(i, gscol_from_vec(i)->count, val); }
static HRESULT WINAPI gsvec_RemoveAtEnd(IVector_CompositionColorGradientStop *i) { struct comp_gradient_stop_collection *c = gscol_from_vec(i); return c->count ? gsvec_RemoveAt(i, c->count - 1) : E_BOUNDS; }
static HRESULT WINAPI gsvec_Clear(IVector_CompositionColorGradientStop *i)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    UINT32 k;
    EnterCriticalSection(&col->cs);
    for (k = 0; k < col->count; k++) ICompositionColorGradientStop_Release(col->items[k]);
    col->count = 0;
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_GetMany(IVector_CompositionColorGradientStop *i, UINT32 start, UINT32 cap, ICompositionColorGradientStop **items, UINT32 *actual)
{
    struct comp_gradient_stop_collection *col = gscol_from_vec(i);
    UINT32 n = 0;
    EnterCriticalSection(&col->cs);
    while (n < cap && start + n < col->count) { items[n] = col->items[start + n]; ICompositionColorGradientStop_AddRef(items[n]); n++; }
    *actual = n;
    LeaveCriticalSection(&col->cs);
    return S_OK;
}
static HRESULT WINAPI gsvec_ReplaceAll(IVector_CompositionColorGradientStop *i, UINT32 count, ICompositionColorGradientStop **items)
{
    UINT32 k;
    gsvec_Clear(i);
    for (k = 0; k < count; k++) gsvec_Append(i, items[k]);
    return S_OK;
}
static const IVector_CompositionColorGradientStopVtbl gsvec_vtbl = { gsvec_QI, gsvec_AddRef, gsvec_Release, gsvec_GetIids, gsvec_GetRuntimeClassName, gsvec_GetTrustLevel, gsvec_GetAt, gsvec_get_Size, gsvec_GetView, gsvec_IndexOf, gsvec_SetAt, gsvec_InsertAt, gsvec_RemoveAt, gsvec_Append, gsvec_RemoveAtEnd, gsvec_Clear, gsvec_GetMany, gsvec_ReplaceAll };

static HRESULT WINAPI gsiter_QI(IIterable_CompositionColorGradientStop *i, REFIID iid, void **o) { return gscol_qi_common(gscol_from_iter(i), iid, o); }
static ULONG WINAPI gsiter_AddRef(IIterable_CompositionColorGradientStop *i) { return InterlockedIncrement(&gscol_from_iter(i)->ref); }
static ULONG WINAPI gsiter_Release(IIterable_CompositionColorGradientStop *i) { return gscol_release_common(gscol_from_iter(i)); }
static HRESULT WINAPI gsiter_GetIids(IIterable_CompositionColorGradientStop *i, ULONG *c, IID **ids) { return gscol_GetIids(&gscol_from_iter(i)->ICollection_iface, c, ids); }
static HRESULT WINAPI gsiter_GetRuntimeClassName(IIterable_CompositionColorGradientStop *i, HSTRING *n) { return gscol_GetRuntimeClassName(&gscol_from_iter(i)->ICollection_iface, n); }
static HRESULT WINAPI gsiter_GetTrustLevel(IIterable_CompositionColorGradientStop *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI gsiter_First(IIterable_CompositionColorGradientStop *i, IIterator_CompositionColorGradientStop **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IIterable_CompositionColorGradientStopVtbl gsiter_vtbl = { gsiter_QI, gsiter_AddRef, gsiter_Release, gsiter_GetIids, gsiter_GetRuntimeClassName, gsiter_GetTrustLevel, gsiter_First };

static HRESULT WINAPI gsagile_QI(IAgileObject *i, REFIID iid, void **o) { return gscol_qi_common(gscol_from_agile(i), iid, o); }
static ULONG WINAPI gsagile_AddRef(IAgileObject *i) { return InterlockedIncrement(&gscol_from_agile(i)->ref); }
static ULONG WINAPI gsagile_Release(IAgileObject *i) { return gscol_release_common(gscol_from_agile(i)); }
static const IAgileObjectVtbl gsagile_vtbl = { gsagile_QI, gsagile_AddRef, gsagile_Release };

static HRESULT comp_gradient_stop_collection_create(ICompositionColorGradientStopCollection **out)
{
    struct comp_gradient_stop_collection *col = calloc(1, sizeof(*col));
    if (!col) return E_OUTOFMEMORY;
    col->ICollection_iface.lpVtbl = &gscol_vtbl;
    col->IVector_iface.lpVtbl = &gsvec_vtbl;
    col->IIterable_iface.lpVtbl = &gsiter_vtbl;
    col->IAgileObject_iface.lpVtbl = &gsagile_vtbl;
    col->ref = 1;
    InitializeCriticalSection(&col->cs);
    dcomp_module_lock();
    *out = &col->ICollection_iface;
    return S_OK;
}

/* =========================================================================
 * Brushes
 * ========================================================================= */

enum brush_kind
{
    BRUSH_COLOR = 1,
    BRUSH_SURFACE,
    BRUSH_BACKDROP,
    BRUSH_MASK,
    BRUSH_NINEGRID,
    BRUSH_LINEAR_GRADIENT,
    BRUSH_RADIAL_GRADIENT,
    BRUSH_EFFECT,
};

struct effect_source_entry
{
    struct list entry;
    HSTRING name;
    ICompositionBrush *brush;
};

struct comp_brush
{
    struct comp_object base;
    ICompositionBrush ICompositionBrush_iface;
    ICompositionColorBrush ICompositionColorBrush_iface;
    ICompositionSurfaceBrush ICompositionSurfaceBrush_iface;
    ICompositionSurfaceBrush2 ICompositionSurfaceBrush2_iface;
    ICompositionBackdropBrush ICompositionBackdropBrush_iface;
    ICompositionMaskBrush ICompositionMaskBrush_iface;
    ICompositionNineGridBrush ICompositionNineGridBrush_iface;
    ICompositionGradientBrush ICompositionGradientBrush_iface;
    ICompositionGradientBrush2 ICompositionGradientBrush2_iface;
    ICompositionLinearGradientBrush ICompositionLinearGradientBrush_iface;
    ICompositionRadialGradientBrush ICompositionRadialGradientBrush_iface;
    ICompositionEffectBrush ICompositionEffectBrush_iface;

    enum brush_kind kind;

    /* ColorBrush */
    Color color;

    /* SurfaceBrush */
    CompositionBitmapInterpolationMode interp_mode;
    FLOAT halign, valign;
    CompositionStretch stretch;
    ICompositionSurface *surface;

    /* Shared 2D transform (SurfaceBrush2 & GradientBrush) */
    Vector2 anchor_point, center_point, offset, scale;
    FLOAT rotation_angle;
    Matrix3x2 transform_matrix;

    /* BackdropBrush */
    UINT backdrop_kind; /* 0 = normal, 1 = host, 2 = blurred wallpaper */

    /* MaskBrush / NineGridBrush */
    ICompositionBrush *source;
    ICompositionBrush *mask;

    /* NineGridBrush */
    FLOAT left_inset, top_inset, right_inset, bottom_inset;
    FLOAT left_scale, top_scale, right_scale, bottom_scale;
    boolean is_center_hollow;

    /* GradientBrush */
    ICompositionColorGradientStopCollection *color_stops;
    CompositionGradientExtendMode extend_mode;
    CompositionColorSpace interp_space;
    CompositionMappingMode mapping_mode;
    Vector2 start_point, end_point;
    Vector2 ellipse_center, ellipse_radius, origin_offset;

    /* EffectBrush */
    struct list effect_sources;
};

static inline struct comp_brush *br_from_base(ICompositionBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionBrush_iface); }
static inline struct comp_brush *br_from_color(ICompositionColorBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionColorBrush_iface); }
static inline struct comp_brush *br_from_surf(ICompositionSurfaceBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionSurfaceBrush_iface); }
static inline struct comp_brush *br_from_surf2(ICompositionSurfaceBrush2 *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionSurfaceBrush2_iface); }
static inline struct comp_brush *br_from_bd(ICompositionBackdropBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionBackdropBrush_iface); }
static inline struct comp_brush *br_from_mask(ICompositionMaskBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionMaskBrush_iface); }
static inline struct comp_brush *br_from_9g(ICompositionNineGridBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionNineGridBrush_iface); }
static inline struct comp_brush *br_from_grad(ICompositionGradientBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionGradientBrush_iface); }
static inline struct comp_brush *br_from_grad2(ICompositionGradientBrush2 *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionGradientBrush2_iface); }
static inline struct comp_brush *br_from_lgrad(ICompositionLinearGradientBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionLinearGradientBrush_iface); }
static inline struct comp_brush *br_from_rgrad(ICompositionRadialGradientBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionRadialGradientBrush_iface); }
static inline struct comp_brush *br_from_eff(ICompositionEffectBrush *i) { return CONTAINING_RECORD(i, struct comp_brush, ICompositionEffectBrush_iface); }

static HRESULT WINAPI br_QI(ICompositionBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_base(i)->base, iid, o); }
static ULONG WINAPI br_AddRef(ICompositionBrush *i) { return comp_object_addref(&br_from_base(i)->base); }
static ULONG WINAPI br_Release(ICompositionBrush *i) { return comp_object_release(&br_from_base(i)->base); }
static HRESULT WINAPI br_GetIids(ICompositionBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI br_GetRuntimeClassName(ICompositionBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_base(i)->base, n); }
static HRESULT WINAPI br_GetTrustLevel(ICompositionBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_base(i)->base, t); }
static const ICompositionBrushVtbl comp_brush_vtbl = { br_QI, br_AddRef, br_Release, br_GetIids, br_GetRuntimeClassName, br_GetTrustLevel };

/* ColorBrush */
static HRESULT WINAPI cbr_QI(ICompositionColorBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_color(i)->base, iid, o); }
static ULONG WINAPI cbr_AddRef(ICompositionColorBrush *i) { return comp_object_addref(&br_from_color(i)->base); }
static ULONG WINAPI cbr_Release(ICompositionColorBrush *i) { return comp_object_release(&br_from_color(i)->base); }
static HRESULT WINAPI cbr_GetIids(ICompositionColorBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionColorBrush, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cbr_GetRuntimeClassName(ICompositionColorBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_color(i)->base, n); }
static HRESULT WINAPI cbr_GetTrustLevel(ICompositionColorBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_color(i)->base, t); }
static HRESULT WINAPI cbr_get_Color(ICompositionColorBrush *i, Color *v) { if (!v) return E_POINTER; *v = br_from_color(i)->color; return S_OK; }
static HRESULT WINAPI cbr_put_Color(ICompositionColorBrush *i, Color v) { br_from_color(i)->color = v; return S_OK; }
static const ICompositionColorBrushVtbl color_brush_vtbl = { cbr_QI, cbr_AddRef, cbr_Release, cbr_GetIids, cbr_GetRuntimeClassName, cbr_GetTrustLevel, cbr_get_Color, cbr_put_Color };

/* SurfaceBrush & SurfaceBrush2 */
static HRESULT WINAPI sbr_QI(ICompositionSurfaceBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_surf(i)->base, iid, o); }
static ULONG WINAPI sbr_AddRef(ICompositionSurfaceBrush *i) { return comp_object_addref(&br_from_surf(i)->base); }
static ULONG WINAPI sbr_Release(ICompositionSurfaceBrush *i) { return comp_object_release(&br_from_surf(i)->base); }
static HRESULT WINAPI sbr_GetIids(ICompositionSurfaceBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionSurfaceBrush, &IID_ICompositionSurfaceBrush2, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI sbr_GetRuntimeClassName(ICompositionSurfaceBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_surf(i)->base, n); }
static HRESULT WINAPI sbr_GetTrustLevel(ICompositionSurfaceBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_surf(i)->base, t); }
static HRESULT WINAPI sbr_get_InterpMode(ICompositionSurfaceBrush *i, CompositionBitmapInterpolationMode *v) { *v = br_from_surf(i)->interp_mode; return S_OK; }
static HRESULT WINAPI sbr_put_InterpMode(ICompositionSurfaceBrush *i, CompositionBitmapInterpolationMode v) { br_from_surf(i)->interp_mode = v; return S_OK; }
static HRESULT WINAPI sbr_get_HAlign(ICompositionSurfaceBrush *i, FLOAT *v) { *v = br_from_surf(i)->halign; return S_OK; }
static HRESULT WINAPI sbr_put_HAlign(ICompositionSurfaceBrush *i, FLOAT v) { br_from_surf(i)->halign = v; return S_OK; }
static HRESULT WINAPI sbr_get_Stretch(ICompositionSurfaceBrush *i, CompositionStretch *v) { *v = br_from_surf(i)->stretch; return S_OK; }
static HRESULT WINAPI sbr_put_Stretch(ICompositionSurfaceBrush *i, CompositionStretch v) { br_from_surf(i)->stretch = v; return S_OK; }
static HRESULT WINAPI sbr_get_Surface(ICompositionSurfaceBrush *i, ICompositionSurface **v) { struct comp_brush *b = br_from_surf(i); *v = b->surface; if (*v) ICompositionSurface_AddRef(*v); return S_OK; }
static HRESULT WINAPI sbr_put_Surface(ICompositionSurfaceBrush *i, ICompositionSurface *v) { struct comp_brush *b = br_from_surf(i); if (b->surface) ICompositionSurface_Release(b->surface); b->surface = v; if (v) ICompositionSurface_AddRef(v); return S_OK; }
static HRESULT WINAPI sbr_get_VAlign(ICompositionSurfaceBrush *i, FLOAT *v) { *v = br_from_surf(i)->valign; return S_OK; }
static HRESULT WINAPI sbr_put_VAlign(ICompositionSurfaceBrush *i, FLOAT v) { br_from_surf(i)->valign = v; return S_OK; }
static const ICompositionSurfaceBrushVtbl surface_brush_vtbl = { sbr_QI, sbr_AddRef, sbr_Release, sbr_GetIids, sbr_GetRuntimeClassName, sbr_GetTrustLevel, sbr_get_InterpMode, sbr_put_InterpMode, sbr_get_HAlign, sbr_put_HAlign, sbr_get_Stretch, sbr_put_Stretch, sbr_get_Surface, sbr_put_Surface, sbr_get_VAlign, sbr_put_VAlign };

static HRESULT WINAPI sbr2_QI(ICompositionSurfaceBrush2 *i, REFIID iid, void **o) { return comp_object_qi(&br_from_surf2(i)->base, iid, o); }
static ULONG WINAPI sbr2_AddRef(ICompositionSurfaceBrush2 *i) { return comp_object_addref(&br_from_surf2(i)->base); }
static ULONG WINAPI sbr2_Release(ICompositionSurfaceBrush2 *i) { return comp_object_release(&br_from_surf2(i)->base); }
static HRESULT WINAPI sbr2_GetIids(ICompositionSurfaceBrush2 *i, ULONG *c, IID **ids) { return sbr_GetIids(&br_from_surf2(i)->ICompositionSurfaceBrush_iface, c, ids); }
static HRESULT WINAPI sbr2_GetRuntimeClassName(ICompositionSurfaceBrush2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_surf2(i)->base, n); }
static HRESULT WINAPI sbr2_GetTrustLevel(ICompositionSurfaceBrush2 *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_surf2(i)->base, t); }
static HRESULT WINAPI sbr2_get_AnchorPoint(ICompositionSurfaceBrush2 *i, Vector2 *v) { *v = br_from_surf2(i)->anchor_point; return S_OK; }
static HRESULT WINAPI sbr2_put_AnchorPoint(ICompositionSurfaceBrush2 *i, Vector2 v) { br_from_surf2(i)->anchor_point = v; return S_OK; }
static HRESULT WINAPI sbr2_get_CenterPoint(ICompositionSurfaceBrush2 *i, Vector2 *v) { *v = br_from_surf2(i)->center_point; return S_OK; }
static HRESULT WINAPI sbr2_put_CenterPoint(ICompositionSurfaceBrush2 *i, Vector2 v) { br_from_surf2(i)->center_point = v; return S_OK; }
static HRESULT WINAPI sbr2_get_Offset(ICompositionSurfaceBrush2 *i, Vector2 *v) { *v = br_from_surf2(i)->offset; return S_OK; }
static HRESULT WINAPI sbr2_put_Offset(ICompositionSurfaceBrush2 *i, Vector2 v) { br_from_surf2(i)->offset = v; return S_OK; }
static HRESULT WINAPI sbr2_get_RotationAngle(ICompositionSurfaceBrush2 *i, FLOAT *v) { *v = br_from_surf2(i)->rotation_angle; return S_OK; }
static HRESULT WINAPI sbr2_put_RotationAngle(ICompositionSurfaceBrush2 *i, FLOAT v) { br_from_surf2(i)->rotation_angle = v; return S_OK; }
static HRESULT WINAPI sbr2_get_RotationAngleInDegrees(ICompositionSurfaceBrush2 *i, FLOAT *v) { *v = br_from_surf2(i)->rotation_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI sbr2_put_RotationAngleInDegrees(ICompositionSurfaceBrush2 *i, FLOAT v) { br_from_surf2(i)->rotation_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI sbr2_get_Scale(ICompositionSurfaceBrush2 *i, Vector2 *v) { *v = br_from_surf2(i)->scale; return S_OK; }
static HRESULT WINAPI sbr2_put_Scale(ICompositionSurfaceBrush2 *i, Vector2 v) { br_from_surf2(i)->scale = v; return S_OK; }
static HRESULT WINAPI sbr2_get_TransformMatrix(ICompositionSurfaceBrush2 *i, Matrix3x2 *v) { *v = br_from_surf2(i)->transform_matrix; return S_OK; }
static HRESULT WINAPI sbr2_put_TransformMatrix(ICompositionSurfaceBrush2 *i, Matrix3x2 v) { br_from_surf2(i)->transform_matrix = v; return S_OK; }
static const ICompositionSurfaceBrush2Vtbl surface_brush2_vtbl = { sbr2_QI, sbr2_AddRef, sbr2_Release, sbr2_GetIids, sbr2_GetRuntimeClassName, sbr2_GetTrustLevel, sbr2_get_AnchorPoint, sbr2_put_AnchorPoint, sbr2_get_CenterPoint, sbr2_put_CenterPoint, sbr2_get_Offset, sbr2_put_Offset, sbr2_get_RotationAngle, sbr2_put_RotationAngle, sbr2_get_RotationAngleInDegrees, sbr2_put_RotationAngleInDegrees, sbr2_get_Scale, sbr2_put_Scale, sbr2_get_TransformMatrix, sbr2_put_TransformMatrix };

/* BackdropBrush */
static HRESULT WINAPI bdbr_QI(ICompositionBackdropBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_bd(i)->base, iid, o); }
static ULONG WINAPI bdbr_AddRef(ICompositionBackdropBrush *i) { return comp_object_addref(&br_from_bd(i)->base); }
static ULONG WINAPI bdbr_Release(ICompositionBackdropBrush *i) { return comp_object_release(&br_from_bd(i)->base); }
static HRESULT WINAPI bdbr_GetIids(ICompositionBackdropBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionBackdropBrush, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI bdbr_GetRuntimeClassName(ICompositionBackdropBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_bd(i)->base, n); }
static HRESULT WINAPI bdbr_GetTrustLevel(ICompositionBackdropBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_bd(i)->base, t); }
static const ICompositionBackdropBrushVtbl backdrop_brush_vtbl = { bdbr_QI, bdbr_AddRef, bdbr_Release, bdbr_GetIids, bdbr_GetRuntimeClassName, bdbr_GetTrustLevel };

/* MaskBrush */
static HRESULT WINAPI mbr_QI(ICompositionMaskBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_mask(i)->base, iid, o); }
static ULONG WINAPI mbr_AddRef(ICompositionMaskBrush *i) { return comp_object_addref(&br_from_mask(i)->base); }
static ULONG WINAPI mbr_Release(ICompositionMaskBrush *i) { return comp_object_release(&br_from_mask(i)->base); }
static HRESULT WINAPI mbr_GetIids(ICompositionMaskBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionMaskBrush, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI mbr_GetRuntimeClassName(ICompositionMaskBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_mask(i)->base, n); }
static HRESULT WINAPI mbr_GetTrustLevel(ICompositionMaskBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_mask(i)->base, t); }
static HRESULT WINAPI mbr_get_Mask(ICompositionMaskBrush *i, ICompositionBrush **v) { struct comp_brush *b = br_from_mask(i); *v = b->mask; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI mbr_put_Mask(ICompositionMaskBrush *i, ICompositionBrush *v) { struct comp_brush *b = br_from_mask(i); if (b->mask) ICompositionBrush_Release(b->mask); b->mask = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static HRESULT WINAPI mbr_get_Source(ICompositionMaskBrush *i, ICompositionBrush **v) { struct comp_brush *b = br_from_mask(i); *v = b->source; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI mbr_put_Source(ICompositionMaskBrush *i, ICompositionBrush *v) { struct comp_brush *b = br_from_mask(i); if (b->source) ICompositionBrush_Release(b->source); b->source = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static const ICompositionMaskBrushVtbl mask_brush_vtbl = { mbr_QI, mbr_AddRef, mbr_Release, mbr_GetIids, mbr_GetRuntimeClassName, mbr_GetTrustLevel, mbr_get_Mask, mbr_put_Mask, mbr_get_Source, mbr_put_Source };

/* NineGridBrush */
static HRESULT WINAPI ngbr_QI(ICompositionNineGridBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_9g(i)->base, iid, o); }
static ULONG WINAPI ngbr_AddRef(ICompositionNineGridBrush *i) { return comp_object_addref(&br_from_9g(i)->base); }
static ULONG WINAPI ngbr_Release(ICompositionNineGridBrush *i) { return comp_object_release(&br_from_9g(i)->base); }
static HRESULT WINAPI ngbr_GetIids(ICompositionNineGridBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionNineGridBrush, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI ngbr_GetRuntimeClassName(ICompositionNineGridBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_9g(i)->base, n); }
static HRESULT WINAPI ngbr_GetTrustLevel(ICompositionNineGridBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_9g(i)->base, t); }
static HRESULT WINAPI ngbr_get_BottomInset(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->bottom_inset; return S_OK; }
static HRESULT WINAPI ngbr_put_BottomInset(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->bottom_inset = v; return S_OK; }
static HRESULT WINAPI ngbr_get_BottomInsetScale(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->bottom_scale; return S_OK; }
static HRESULT WINAPI ngbr_put_BottomInsetScale(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->bottom_scale = v; return S_OK; }
static HRESULT WINAPI ngbr_get_IsCenterHollow(ICompositionNineGridBrush *i, boolean *v) { *v = br_from_9g(i)->is_center_hollow; return S_OK; }
static HRESULT WINAPI ngbr_put_IsCenterHollow(ICompositionNineGridBrush *i, boolean v) { br_from_9g(i)->is_center_hollow = v; return S_OK; }
static HRESULT WINAPI ngbr_get_LeftInset(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->left_inset; return S_OK; }
static HRESULT WINAPI ngbr_put_LeftInset(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->left_inset = v; return S_OK; }
static HRESULT WINAPI ngbr_get_LeftInsetScale(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->left_scale; return S_OK; }
static HRESULT WINAPI ngbr_put_LeftInsetScale(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->left_scale = v; return S_OK; }
static HRESULT WINAPI ngbr_get_RightInset(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->right_inset; return S_OK; }
static HRESULT WINAPI ngbr_put_RightInset(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->right_inset = v; return S_OK; }
static HRESULT WINAPI ngbr_get_RightInsetScale(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->right_scale; return S_OK; }
static HRESULT WINAPI ngbr_put_RightInsetScale(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->right_scale = v; return S_OK; }
static HRESULT WINAPI ngbr_get_Source(ICompositionNineGridBrush *i, ICompositionBrush **v) { struct comp_brush *b = br_from_9g(i); *v = b->source; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI ngbr_put_Source(ICompositionNineGridBrush *i, ICompositionBrush *v) { struct comp_brush *b = br_from_9g(i); if (b->source) ICompositionBrush_Release(b->source); b->source = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static HRESULT WINAPI ngbr_get_TopInset(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->top_inset; return S_OK; }
static HRESULT WINAPI ngbr_put_TopInset(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->top_inset = v; return S_OK; }
static HRESULT WINAPI ngbr_get_TopInsetScale(ICompositionNineGridBrush *i, FLOAT *v) { *v = br_from_9g(i)->top_scale; return S_OK; }
static HRESULT WINAPI ngbr_put_TopInsetScale(ICompositionNineGridBrush *i, FLOAT v) { br_from_9g(i)->top_scale = v; return S_OK; }
static HRESULT WINAPI ngbr_SetInsets(ICompositionNineGridBrush *i, FLOAT v) { struct comp_brush *b = br_from_9g(i); b->left_inset = b->top_inset = b->right_inset = b->bottom_inset = v; return S_OK; }
static HRESULT WINAPI ngbr_SetInsetsWithValues(ICompositionNineGridBrush *i, FLOAT l, FLOAT t, FLOAT r, FLOAT bm) { struct comp_brush *b = br_from_9g(i); b->left_inset = l; b->top_inset = t; b->right_inset = r; b->bottom_inset = bm; return S_OK; }
static HRESULT WINAPI ngbr_SetInsetScales(ICompositionNineGridBrush *i, FLOAT v) { struct comp_brush *b = br_from_9g(i); b->left_scale = b->top_scale = b->right_scale = b->bottom_scale = v; return S_OK; }
static HRESULT WINAPI ngbr_SetInsetScalesWithValues(ICompositionNineGridBrush *i, FLOAT l, FLOAT t, FLOAT r, FLOAT bm) { struct comp_brush *b = br_from_9g(i); b->left_scale = l; b->top_scale = t; b->right_scale = r; b->bottom_scale = bm; return S_OK; }

static const ICompositionNineGridBrushVtbl ninegrid_brush_vtbl =
{
    ngbr_QI, ngbr_AddRef, ngbr_Release, ngbr_GetIids, ngbr_GetRuntimeClassName, ngbr_GetTrustLevel,
    ngbr_get_BottomInset, ngbr_put_BottomInset, ngbr_get_BottomInsetScale, ngbr_put_BottomInsetScale,
    ngbr_get_IsCenterHollow, ngbr_put_IsCenterHollow, ngbr_get_LeftInset, ngbr_put_LeftInset,
    ngbr_get_LeftInsetScale, ngbr_put_LeftInsetScale, ngbr_get_RightInset, ngbr_put_RightInset,
    ngbr_get_RightInsetScale, ngbr_put_RightInsetScale, ngbr_get_Source, ngbr_put_Source,
    ngbr_get_TopInset, ngbr_put_TopInset, ngbr_get_TopInsetScale, ngbr_put_TopInsetScale,
    ngbr_SetInsets, ngbr_SetInsetsWithValues, ngbr_SetInsetScales, ngbr_SetInsetScalesWithValues,
};

/* GradientBrush & GradientBrush2 & LinearGradientBrush & RadialGradientBrush */
static HRESULT WINAPI gbr_QI(ICompositionGradientBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_grad(i)->base, iid, o); }
static ULONG WINAPI gbr_AddRef(ICompositionGradientBrush *i) { return comp_object_addref(&br_from_grad(i)->base); }
static ULONG WINAPI gbr_Release(ICompositionGradientBrush *i) { return comp_object_release(&br_from_grad(i)->base); }
static HRESULT WINAPI gbr_GetIids(ICompositionGradientBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionGradientBrush, &IID_ICompositionGradientBrush2, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI gbr_GetRuntimeClassName(ICompositionGradientBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_grad(i)->base, n); }
static HRESULT WINAPI gbr_GetTrustLevel(ICompositionGradientBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_grad(i)->base, t); }
static HRESULT WINAPI gbr_get_AnchorPoint(ICompositionGradientBrush *i, Vector2 *v) { *v = br_from_grad(i)->anchor_point; return S_OK; }
static HRESULT WINAPI gbr_put_AnchorPoint(ICompositionGradientBrush *i, Vector2 v) { br_from_grad(i)->anchor_point = v; return S_OK; }
static HRESULT WINAPI gbr_get_CenterPoint(ICompositionGradientBrush *i, Vector2 *v) { *v = br_from_grad(i)->center_point; return S_OK; }
static HRESULT WINAPI gbr_put_CenterPoint(ICompositionGradientBrush *i, Vector2 v) { br_from_grad(i)->center_point = v; return S_OK; }
static HRESULT WINAPI gbr_get_ColorStops(ICompositionGradientBrush *i, ICompositionColorGradientStopCollection **v)
{
    struct comp_brush *b = br_from_grad(i);
    if (!b->color_stops) comp_gradient_stop_collection_create(&b->color_stops);
    *v = b->color_stops;
    if (*v) ICompositionColorGradientStopCollection_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI gbr_get_ExtendMode(ICompositionGradientBrush *i, CompositionGradientExtendMode *v) { *v = br_from_grad(i)->extend_mode; return S_OK; }
static HRESULT WINAPI gbr_put_ExtendMode(ICompositionGradientBrush *i, CompositionGradientExtendMode v) { br_from_grad(i)->extend_mode = v; return S_OK; }
static HRESULT WINAPI gbr_get_InterpolationSpace(ICompositionGradientBrush *i, CompositionColorSpace *v) { *v = br_from_grad(i)->interp_space; return S_OK; }
static HRESULT WINAPI gbr_put_InterpolationSpace(ICompositionGradientBrush *i, CompositionColorSpace v) { br_from_grad(i)->interp_space = v; return S_OK; }
static HRESULT WINAPI gbr_get_Offset(ICompositionGradientBrush *i, Vector2 *v) { *v = br_from_grad(i)->offset; return S_OK; }
static HRESULT WINAPI gbr_put_Offset(ICompositionGradientBrush *i, Vector2 v) { br_from_grad(i)->offset = v; return S_OK; }
static HRESULT WINAPI gbr_get_RotationAngle(ICompositionGradientBrush *i, FLOAT *v) { *v = br_from_grad(i)->rotation_angle; return S_OK; }
static HRESULT WINAPI gbr_put_RotationAngle(ICompositionGradientBrush *i, FLOAT v) { br_from_grad(i)->rotation_angle = v; return S_OK; }
static HRESULT WINAPI gbr_get_RotationAngleInDegrees(ICompositionGradientBrush *i, FLOAT *v) { *v = br_from_grad(i)->rotation_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI gbr_put_RotationAngleInDegrees(ICompositionGradientBrush *i, FLOAT v) { br_from_grad(i)->rotation_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI gbr_get_Scale(ICompositionGradientBrush *i, Vector2 *v) { *v = br_from_grad(i)->scale; return S_OK; }
static HRESULT WINAPI gbr_put_Scale(ICompositionGradientBrush *i, Vector2 v) { br_from_grad(i)->scale = v; return S_OK; }
static HRESULT WINAPI gbr_get_TransformMatrix(ICompositionGradientBrush *i, Matrix3x2 *v) { *v = br_from_grad(i)->transform_matrix; return S_OK; }
static HRESULT WINAPI gbr_put_TransformMatrix(ICompositionGradientBrush *i, Matrix3x2 v) { br_from_grad(i)->transform_matrix = v; return S_OK; }

static const ICompositionGradientBrushVtbl gradient_brush_vtbl =
{
    gbr_QI, gbr_AddRef, gbr_Release, gbr_GetIids, gbr_GetRuntimeClassName, gbr_GetTrustLevel,
    gbr_get_AnchorPoint, gbr_put_AnchorPoint, gbr_get_CenterPoint, gbr_put_CenterPoint,
    gbr_get_ColorStops, gbr_get_ExtendMode, gbr_put_ExtendMode, gbr_get_InterpolationSpace, gbr_put_InterpolationSpace,
    gbr_get_Offset, gbr_put_Offset, gbr_get_RotationAngle, gbr_put_RotationAngle,
    gbr_get_RotationAngleInDegrees, gbr_put_RotationAngleInDegrees,
    gbr_get_Scale, gbr_put_Scale, gbr_get_TransformMatrix, gbr_put_TransformMatrix,
};

static HRESULT WINAPI gbr2_QI(ICompositionGradientBrush2 *i, REFIID iid, void **o) { return comp_object_qi(&br_from_grad2(i)->base, iid, o); }
static ULONG WINAPI gbr2_AddRef(ICompositionGradientBrush2 *i) { return comp_object_addref(&br_from_grad2(i)->base); }
static ULONG WINAPI gbr2_Release(ICompositionGradientBrush2 *i) { return comp_object_release(&br_from_grad2(i)->base); }
static HRESULT WINAPI gbr2_GetIids(ICompositionGradientBrush2 *i, ULONG *c, IID **ids) { return gbr_GetIids(&br_from_grad2(i)->ICompositionGradientBrush_iface, c, ids); }
static HRESULT WINAPI gbr2_GetRuntimeClassName(ICompositionGradientBrush2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_grad2(i)->base, n); }
static HRESULT WINAPI gbr2_GetTrustLevel(ICompositionGradientBrush2 *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_grad2(i)->base, t); }
static HRESULT WINAPI gbr2_get_MappingMode(ICompositionGradientBrush2 *i, CompositionMappingMode *v) { *v = br_from_grad2(i)->mapping_mode; return S_OK; }
static HRESULT WINAPI gbr2_put_MappingMode(ICompositionGradientBrush2 *i, CompositionMappingMode v) { br_from_grad2(i)->mapping_mode = v; return S_OK; }
static const ICompositionGradientBrush2Vtbl gradient_brush2_vtbl = { gbr2_QI, gbr2_AddRef, gbr2_Release, gbr2_GetIids, gbr2_GetRuntimeClassName, gbr2_GetTrustLevel, gbr2_get_MappingMode, gbr2_put_MappingMode };

static HRESULT WINAPI lgbr_QI(ICompositionLinearGradientBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_lgrad(i)->base, iid, o); }
static ULONG WINAPI lgbr_AddRef(ICompositionLinearGradientBrush *i) { return comp_object_addref(&br_from_lgrad(i)->base); }
static ULONG WINAPI lgbr_Release(ICompositionLinearGradientBrush *i) { return comp_object_release(&br_from_lgrad(i)->base); }
static HRESULT WINAPI lgbr_GetIids(ICompositionLinearGradientBrush *i, ULONG *c, IID **ids) { return gbr_GetIids(&br_from_lgrad(i)->ICompositionGradientBrush_iface, c, ids); }
static HRESULT WINAPI lgbr_GetRuntimeClassName(ICompositionLinearGradientBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_lgrad(i)->base, n); }
static HRESULT WINAPI lgbr_GetTrustLevel(ICompositionLinearGradientBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_lgrad(i)->base, t); }
static HRESULT WINAPI lgbr_get_EndPoint(ICompositionLinearGradientBrush *i, Vector2 *v) { *v = br_from_lgrad(i)->end_point; return S_OK; }
static HRESULT WINAPI lgbr_put_EndPoint(ICompositionLinearGradientBrush *i, Vector2 v) { br_from_lgrad(i)->end_point = v; return S_OK; }
static HRESULT WINAPI lgbr_get_StartPoint(ICompositionLinearGradientBrush *i, Vector2 *v) { *v = br_from_lgrad(i)->start_point; return S_OK; }
static HRESULT WINAPI lgbr_put_StartPoint(ICompositionLinearGradientBrush *i, Vector2 v) { br_from_lgrad(i)->start_point = v; return S_OK; }
static const ICompositionLinearGradientBrushVtbl linear_gradient_brush_vtbl = { lgbr_QI, lgbr_AddRef, lgbr_Release, lgbr_GetIids, lgbr_GetRuntimeClassName, lgbr_GetTrustLevel, lgbr_get_EndPoint, lgbr_put_EndPoint, lgbr_get_StartPoint, lgbr_put_StartPoint };

static HRESULT WINAPI rgbr_QI(ICompositionRadialGradientBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_rgrad(i)->base, iid, o); }
static ULONG WINAPI rgbr_AddRef(ICompositionRadialGradientBrush *i) { return comp_object_addref(&br_from_rgrad(i)->base); }
static ULONG WINAPI rgbr_Release(ICompositionRadialGradientBrush *i) { return comp_object_release(&br_from_rgrad(i)->base); }
static HRESULT WINAPI rgbr_GetIids(ICompositionRadialGradientBrush *i, ULONG *c, IID **ids) { return gbr_GetIids(&br_from_rgrad(i)->ICompositionGradientBrush_iface, c, ids); }
static HRESULT WINAPI rgbr_GetRuntimeClassName(ICompositionRadialGradientBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_rgrad(i)->base, n); }
static HRESULT WINAPI rgbr_GetTrustLevel(ICompositionRadialGradientBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_rgrad(i)->base, t); }
static HRESULT WINAPI rgbr_get_EllipseCenter(ICompositionRadialGradientBrush *i, Vector2 *v) { *v = br_from_rgrad(i)->ellipse_center; return S_OK; }
static HRESULT WINAPI rgbr_put_EllipseCenter(ICompositionRadialGradientBrush *i, Vector2 v) { br_from_rgrad(i)->ellipse_center = v; return S_OK; }
static HRESULT WINAPI rgbr_get_EllipseRadius(ICompositionRadialGradientBrush *i, Vector2 *v) { *v = br_from_rgrad(i)->ellipse_radius; return S_OK; }
static HRESULT WINAPI rgbr_put_EllipseRadius(ICompositionRadialGradientBrush *i, Vector2 v) { br_from_rgrad(i)->ellipse_radius = v; return S_OK; }
static HRESULT WINAPI rgbr_get_OriginOffset(ICompositionRadialGradientBrush *i, Vector2 *v) { *v = br_from_rgrad(i)->origin_offset; return S_OK; }
static HRESULT WINAPI rgbr_put_OriginOffset(ICompositionRadialGradientBrush *i, Vector2 v) { br_from_rgrad(i)->origin_offset = v; return S_OK; }
static const ICompositionRadialGradientBrushVtbl radial_gradient_brush_vtbl = { rgbr_QI, rgbr_AddRef, rgbr_Release, rgbr_GetIids, rgbr_GetRuntimeClassName, rgbr_GetTrustLevel, rgbr_get_EllipseCenter, rgbr_put_EllipseCenter, rgbr_get_EllipseRadius, rgbr_put_EllipseRadius, rgbr_get_OriginOffset, rgbr_put_OriginOffset };

/* EffectBrush */
static HRESULT WINAPI ebr_QI(ICompositionEffectBrush *i, REFIID iid, void **o) { return comp_object_qi(&br_from_eff(i)->base, iid, o); }
static ULONG WINAPI ebr_AddRef(ICompositionEffectBrush *i) { return comp_object_addref(&br_from_eff(i)->base); }
static ULONG WINAPI ebr_Release(ICompositionEffectBrush *i) { return comp_object_release(&br_from_eff(i)->base); }
static HRESULT WINAPI ebr_GetIids(ICompositionEffectBrush *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionEffectBrush, &IID_ICompositionBrush }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI ebr_GetRuntimeClassName(ICompositionEffectBrush *i, HSTRING *n) { return comp_object_get_runtime_class_name(&br_from_eff(i)->base, n); }
static HRESULT WINAPI ebr_GetTrustLevel(ICompositionEffectBrush *i, TrustLevel *t) { return comp_object_get_trust_level(&br_from_eff(i)->base, t); }

static HRESULT WINAPI ebr_GetSourceParameter(ICompositionEffectBrush *iface, HSTRING name, ICompositionBrush **result)
{
    struct comp_brush *b = br_from_eff(iface);
    const WCHAR *name_str;
    struct effect_source_entry *cur;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!name) return E_INVALIDARG;

    name_str = WindowsGetStringRawBuffer(name, NULL);
    EnterCriticalSection(&b->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &b->effect_sources, struct effect_source_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->name, NULL), name_str))
        {
            *result = cur->brush;
            if (*result) ICompositionBrush_AddRef(*result);
            break;
        }
    }
    LeaveCriticalSection(&b->base.cs);
    return S_OK;
}

static HRESULT WINAPI ebr_SetSourceParameter(ICompositionEffectBrush *iface, HSTRING name, ICompositionBrush *source)
{
    struct comp_brush *b = br_from_eff(iface);
    const WCHAR *name_str;
    struct effect_source_entry *cur, *e;

    if (!name) return E_INVALIDARG;
    name_str = WindowsGetStringRawBuffer(name, NULL);

    EnterCriticalSection(&b->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &b->effect_sources, struct effect_source_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->name, NULL), name_str))
        {
            if (cur->brush) ICompositionBrush_Release(cur->brush);
            cur->brush = source;
            if (source) ICompositionBrush_AddRef(source);
            LeaveCriticalSection(&b->base.cs);
            return S_OK;
        }
    }
    e = calloc(1, sizeof(*e));
    if (!e) { LeaveCriticalSection(&b->base.cs); return E_OUTOFMEMORY; }
    WindowsDuplicateString(name, &e->name);
    e->brush = source;
    if (source) ICompositionBrush_AddRef(source);
    list_add_tail(&b->effect_sources, &e->entry);
    LeaveCriticalSection(&b->base.cs);
    return S_OK;
}
static const ICompositionEffectBrushVtbl effect_brush_vtbl = { ebr_QI, ebr_AddRef, ebr_Release, ebr_GetIids, ebr_GetRuntimeClassName, ebr_GetTrustLevel, ebr_GetSourceParameter, ebr_SetSourceParameter };

static HRESULT brush_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_brush *b = CONTAINING_RECORD(obj, struct comp_brush, base);
    if (IsEqualGUID(iid, &IID_ICompositionBrush)) { *out = &b->ICompositionBrush_iface; return S_OK; }
    switch (b->kind)
    {
    case BRUSH_COLOR:
        if (IsEqualGUID(iid, &IID_ICompositionColorBrush)) { *out = &b->ICompositionColorBrush_iface; return S_OK; }
        break;
    case BRUSH_SURFACE:
        if (IsEqualGUID(iid, &IID_ICompositionSurfaceBrush)) { *out = &b->ICompositionSurfaceBrush_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ICompositionSurfaceBrush2)) { *out = &b->ICompositionSurfaceBrush2_iface; return S_OK; }
        break;
    case BRUSH_BACKDROP:
        if (IsEqualGUID(iid, &IID_ICompositionBackdropBrush)) { *out = &b->ICompositionBackdropBrush_iface; return S_OK; }
        break;
    case BRUSH_MASK:
        if (IsEqualGUID(iid, &IID_ICompositionMaskBrush)) { *out = &b->ICompositionMaskBrush_iface; return S_OK; }
        break;
    case BRUSH_NINEGRID:
        if (IsEqualGUID(iid, &IID_ICompositionNineGridBrush)) { *out = &b->ICompositionNineGridBrush_iface; return S_OK; }
        break;
    case BRUSH_LINEAR_GRADIENT:
        if (IsEqualGUID(iid, &IID_ICompositionGradientBrush)) { *out = &b->ICompositionGradientBrush_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ICompositionGradientBrush2)) { *out = &b->ICompositionGradientBrush2_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ICompositionLinearGradientBrush)) { *out = &b->ICompositionLinearGradientBrush_iface; return S_OK; }
        break;
    case BRUSH_RADIAL_GRADIENT:
        if (IsEqualGUID(iid, &IID_ICompositionGradientBrush)) { *out = &b->ICompositionGradientBrush_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ICompositionGradientBrush2)) { *out = &b->ICompositionGradientBrush2_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ICompositionRadialGradientBrush)) { *out = &b->ICompositionRadialGradientBrush_iface; return S_OK; }
        break;
    case BRUSH_EFFECT:
        if (IsEqualGUID(iid, &IID_ICompositionEffectBrush)) { *out = &b->ICompositionEffectBrush_iface; return S_OK; }
        break;
    }
    return E_NOINTERFACE;
}

static void brush_destroy(struct comp_object *obj)
{
    struct comp_brush *b = CONTAINING_RECORD(obj, struct comp_brush, base);
    struct effect_source_entry *cur, *next;

    if (b->surface) ICompositionSurface_Release(b->surface);
    if (b->source) ICompositionBrush_Release(b->source);
    if (b->mask) ICompositionBrush_Release(b->mask);
    if (b->color_stops) ICompositionColorGradientStopCollection_Release(b->color_stops);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &b->effect_sources, struct effect_source_entry, entry)
    {
        list_remove(&cur->entry);
        WindowsDeleteString(cur->name);
        if (cur->brush) ICompositionBrush_Release(cur->brush);
        free(cur);
    }
}

static struct comp_brush *comp_brush_alloc(struct comp_compositor *compositor, enum brush_kind kind, const WCHAR *cls)
{
    struct comp_brush *b = calloc(1, sizeof(*b));
    if (!b) return NULL;
    comp_object_init(&b->base, compositor, cls, brush_qi, NULL, brush_destroy);
    b->ICompositionBrush_iface.lpVtbl = &comp_brush_vtbl;
    b->ICompositionColorBrush_iface.lpVtbl = &color_brush_vtbl;
    b->ICompositionSurfaceBrush_iface.lpVtbl = &surface_brush_vtbl;
    b->ICompositionSurfaceBrush2_iface.lpVtbl = &surface_brush2_vtbl;
    b->ICompositionBackdropBrush_iface.lpVtbl = &backdrop_brush_vtbl;
    b->ICompositionMaskBrush_iface.lpVtbl = &mask_brush_vtbl;
    b->ICompositionNineGridBrush_iface.lpVtbl = &ninegrid_brush_vtbl;
    b->ICompositionGradientBrush_iface.lpVtbl = &gradient_brush_vtbl;
    b->ICompositionGradientBrush2_iface.lpVtbl = &gradient_brush2_vtbl;
    b->ICompositionLinearGradientBrush_iface.lpVtbl = &linear_gradient_brush_vtbl;
    b->ICompositionRadialGradientBrush_iface.lpVtbl = &radial_gradient_brush_vtbl;
    b->ICompositionEffectBrush_iface.lpVtbl = &effect_brush_vtbl;
    b->kind = kind;
    b->interp_mode = CompositionBitmapInterpolationMode_Linear;
    b->halign = 0.5f; b->valign = 0.5f;
    b->stretch = CompositionStretch_Uniform;
    b->scale.X = 1.0f; b->scale.Y = 1.0f;
    b->transform_matrix.M11 = 1.0f; b->transform_matrix.M22 = 1.0f;
    b->left_scale = b->top_scale = b->right_scale = b->bottom_scale = 1.0f;
    b->mapping_mode = CompositionMappingMode_Relative;
    b->end_point.X = 1.0f; b->end_point.Y = 1.0f;
    b->ellipse_center.X = 0.5f; b->ellipse_center.Y = 0.5f;
    b->ellipse_radius.X = 0.5f; b->ellipse_radius.Y = 0.5f;
    list_init(&b->effect_sources);
    return b;
}

HRESULT comp_color_brush_create(struct comp_compositor *c, Color color, ICompositionColorBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_COLOR, RuntimeClass_Windows_UI_Composition_CompositionColorBrush);
    if (!b) return E_OUTOFMEMORY;
    b->color = color;
    *out = &b->ICompositionColorBrush_iface;
    return S_OK;
}

HRESULT comp_surface_brush_create(struct comp_compositor *c, ICompositionSurface *surface, ICompositionSurfaceBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_SURFACE, RuntimeClass_Windows_UI_Composition_CompositionSurfaceBrush);
    if (!b) return E_OUTOFMEMORY;
    if (surface) { b->surface = surface; ICompositionSurface_AddRef(surface); }
    *out = &b->ICompositionSurfaceBrush_iface;
    return S_OK;
}

HRESULT comp_backdrop_brush_create(struct comp_compositor *c, UINT kind, ICompositionBackdropBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_BACKDROP, RuntimeClass_Windows_UI_Composition_CompositionBackdropBrush);
    if (!b) return E_OUTOFMEMORY;
    b->backdrop_kind = kind;
    *out = &b->ICompositionBackdropBrush_iface;
    return S_OK;
}

HRESULT comp_mask_brush_create(struct comp_compositor *c, ICompositionMaskBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_MASK, RuntimeClass_Windows_UI_Composition_CompositionMaskBrush);
    if (!b) return E_OUTOFMEMORY;
    *out = &b->ICompositionMaskBrush_iface;
    return S_OK;
}

HRESULT comp_nine_grid_brush_create(struct comp_compositor *c, ICompositionNineGridBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_NINEGRID, RuntimeClass_Windows_UI_Composition_CompositionNineGridBrush);
    if (!b) return E_OUTOFMEMORY;
    *out = &b->ICompositionNineGridBrush_iface;
    return S_OK;
}

HRESULT comp_linear_gradient_brush_create(struct comp_compositor *c, ICompositionLinearGradientBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_LINEAR_GRADIENT, RuntimeClass_Windows_UI_Composition_CompositionLinearGradientBrush);
    if (!b) return E_OUTOFMEMORY;
    *out = &b->ICompositionLinearGradientBrush_iface;
    return S_OK;
}

HRESULT comp_radial_gradient_brush_create(struct comp_compositor *c, ICompositionRadialGradientBrush **out)
{
    struct comp_brush *b = comp_brush_alloc(c, BRUSH_RADIAL_GRADIENT, RuntimeClass_Windows_UI_Composition_CompositionRadialGradientBrush);
    if (!b) return E_OUTOFMEMORY;
    *out = &b->ICompositionRadialGradientBrush_iface;
    return S_OK;
}

/* =========================================================================
 * CompositionEffectFactory, CompositionEffectSourceParameter, SceneLightingEffect
 * ========================================================================= */

struct comp_effect_factory
{
    struct comp_object base;
    ICompositionEffectFactory ICompositionEffectFactory_iface;
    IGraphicsEffect *effect;
    HSTRING *anim_props;
    UINT32 anim_prop_count;
};

static inline struct comp_effect_factory *eff_fac_from_iface(ICompositionEffectFactory *i)
{
    return CONTAINING_RECORD(i, struct comp_effect_factory, ICompositionEffectFactory_iface);
}

static HRESULT WINAPI eff_fac_QI(ICompositionEffectFactory *i, REFIID iid, void **o) { return comp_object_qi(&eff_fac_from_iface(i)->base, iid, o); }
static ULONG WINAPI eff_fac_AddRef(ICompositionEffectFactory *i) { return comp_object_addref(&eff_fac_from_iface(i)->base); }
static ULONG WINAPI eff_fac_Release(ICompositionEffectFactory *i) { return comp_object_release(&eff_fac_from_iface(i)->base); }
static HRESULT WINAPI eff_fac_GetIids(ICompositionEffectFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionEffectFactory }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI eff_fac_GetRuntimeClassName(ICompositionEffectFactory *i, HSTRING *n) { return comp_object_get_runtime_class_name(&eff_fac_from_iface(i)->base, n); }
static HRESULT WINAPI eff_fac_GetTrustLevel(ICompositionEffectFactory *i, TrustLevel *t) { return comp_object_get_trust_level(&eff_fac_from_iface(i)->base, t); }

static HRESULT WINAPI eff_fac_CreateBrush(ICompositionEffectFactory *iface, ICompositionEffectBrush **result)
{
    struct comp_effect_factory *f = eff_fac_from_iface(iface);
    struct comp_brush *b;
    ICompositionPropertySet *props = NULL;
    UINT32 i;

    if (!result) return E_POINTER;
    b = comp_brush_alloc(f->base.compositor, BRUSH_EFFECT, RuntimeClass_Windows_UI_Composition_CompositionEffectBrush);
    if (!b) return E_OUTOFMEMORY;

    if (f->anim_prop_count && SUCCEEDED(ICompositionObject_get_Properties(&b->base.ICompositionObject_iface, &props)) && props)
    {
        for (i = 0; i < f->anim_prop_count; i++)
            ICompositionPropertySet_InsertScalar(props, f->anim_props[i], 0.0f);
        ICompositionPropertySet_Release(props);
    }

    *result = &b->ICompositionEffectBrush_iface;
    return S_OK;
}

static HRESULT WINAPI eff_fac_get_ExtendedError(ICompositionEffectFactory *i, HRESULT *v) { if (!v) return E_POINTER; *v = S_OK; return S_OK; }
static HRESULT WINAPI eff_fac_get_LoadStatus(ICompositionEffectFactory *i, CompositionEffectFactoryLoadStatus *v) { if (!v) return E_POINTER; *v = CompositionEffectFactoryLoadStatus_Success; return S_OK; }
static const ICompositionEffectFactoryVtbl eff_fac_vtbl = { eff_fac_QI, eff_fac_AddRef, eff_fac_Release, eff_fac_GetIids, eff_fac_GetRuntimeClassName, eff_fac_GetTrustLevel, eff_fac_CreateBrush, eff_fac_get_ExtendedError, eff_fac_get_LoadStatus };

static HRESULT eff_fac_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_effect_factory *f = CONTAINING_RECORD(obj, struct comp_effect_factory, base);
    if (IsEqualGUID(iid, &IID_ICompositionEffectFactory)) { *out = &f->ICompositionEffectFactory_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void eff_fac_destroy(struct comp_object *obj)
{
    struct comp_effect_factory *f = CONTAINING_RECORD(obj, struct comp_effect_factory, base);
    UINT32 i;
    if (f->effect) IGraphicsEffect_Release(f->effect);
    for (i = 0; i < f->anim_prop_count; i++) WindowsDeleteString(f->anim_props[i]);
    free(f->anim_props);
}

HRESULT comp_effect_factory_create(struct comp_compositor *compositor, IGraphicsEffect *effect,
        IIterable_HSTRING *animatable, ICompositionEffectFactory **out)
{
    struct comp_effect_factory *f;
    if (!out) return E_POINTER;
    if (!effect) return E_INVALIDARG;

    f = calloc(1, sizeof(*f));
    if (!f) return E_OUTOFMEMORY;
    comp_object_init(&f->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionEffectFactory,
            eff_fac_qi, NULL, eff_fac_destroy);
    f->ICompositionEffectFactory_iface.lpVtbl = &eff_fac_vtbl;
    f->effect = effect;
    IGraphicsEffect_AddRef(effect);

    if (animatable)
    {
        IIterator_HSTRING *it = NULL;
        if (SUCCEEDED(IIterable_HSTRING_First(animatable, &it)) && it)
        {
            boolean has = FALSE;
            UINT32 cap = 0;
            while (SUCCEEDED(IIterator_HSTRING_get_HasCurrent(it, &has)) && has)
            {
                HSTRING cur = NULL;
                if (SUCCEEDED(IIterator_HSTRING_get_Current(it, &cur)))
                {
                    if (f->anim_prop_count == cap)
                    {
                        UINT32 nc = cap ? cap * 2 : 8;
                        HSTRING *n = realloc(f->anim_props, nc * sizeof(*n));
                        if (n) { f->anim_props = n; cap = nc; }
                    }
                    if (f->anim_prop_count < cap)
                        f->anim_props[f->anim_prop_count++] = cur;
                    else
                        WindowsDeleteString(cur);
                }
                if (FAILED(IIterator_HSTRING_MoveNext(it, &has)) || !has)
                    break;
            }
            IIterator_HSTRING_Release(it);
        }
    }

    *out = &f->ICompositionEffectFactory_iface;
    return S_OK;
}

/* CompositionEffectSourceParameter */
struct comp_effect_source_param
{
    ICompositionEffectSourceParameter IParam_iface;
    IGraphicsEffectSource ISource_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    HSTRING name;
};

static inline struct comp_effect_source_param *esp_from_param(ICompositionEffectSourceParameter *i) { return CONTAINING_RECORD(i, struct comp_effect_source_param, IParam_iface); }
static inline struct comp_effect_source_param *esp_from_src(IGraphicsEffectSource *i) { return CONTAINING_RECORD(i, struct comp_effect_source_param, ISource_iface); }
static inline struct comp_effect_source_param *esp_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_effect_source_param, IAgileObject_iface); }

static HRESULT esp_qi_common(struct comp_effect_source_param *p, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ICompositionEffectSourceParameter))
        *out = &p->IParam_iface;
    else if (IsEqualGUID(iid, &IID_IGraphicsEffectSource))
        *out = &p->ISource_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &p->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&p->ref);
    return S_OK;
}
static ULONG esp_release_common(struct comp_effect_source_param *p)
{
    ULONG ref = InterlockedDecrement(&p->ref);
    if (!ref) { WindowsDeleteString(p->name); dcomp_module_unlock(); free(p); }
    return ref;
}

static HRESULT WINAPI esp_QI(ICompositionEffectSourceParameter *i, REFIID iid, void **o) { return esp_qi_common(esp_from_param(i), iid, o); }
static ULONG WINAPI esp_AddRef(ICompositionEffectSourceParameter *i) { return InterlockedIncrement(&esp_from_param(i)->ref); }
static ULONG WINAPI esp_Release(ICompositionEffectSourceParameter *i) { return esp_release_common(esp_from_param(i)); }
static HRESULT WINAPI esp_GetIids(ICompositionEffectSourceParameter *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionEffectSourceParameter, &IID_IGraphicsEffectSource }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI esp_GetRuntimeClassName(ICompositionEffectSourceParameter *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionEffectSourceParameter, n); }
static HRESULT WINAPI esp_GetTrustLevel(ICompositionEffectSourceParameter *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI esp_get_Name(ICompositionEffectSourceParameter *i, HSTRING *v) { return WindowsDuplicateString(esp_from_param(i)->name, v); }
static const ICompositionEffectSourceParameterVtbl esp_vtbl = { esp_QI, esp_AddRef, esp_Release, esp_GetIids, esp_GetRuntimeClassName, esp_GetTrustLevel, esp_get_Name };

static HRESULT WINAPI esp_src_QI(IGraphicsEffectSource *i, REFIID iid, void **o) { return esp_qi_common(esp_from_src(i), iid, o); }
static ULONG WINAPI esp_src_AddRef(IGraphicsEffectSource *i) { return InterlockedIncrement(&esp_from_src(i)->ref); }
static ULONG WINAPI esp_src_Release(IGraphicsEffectSource *i) { return esp_release_common(esp_from_src(i)); }
static HRESULT WINAPI esp_src_GetIids(IGraphicsEffectSource *i, ULONG *c, IID **ids) { return esp_GetIids(&esp_from_src(i)->IParam_iface, c, ids); }
static HRESULT WINAPI esp_src_GetRuntimeClassName(IGraphicsEffectSource *i, HSTRING *n) { return esp_GetRuntimeClassName(&esp_from_src(i)->IParam_iface, n); }
static HRESULT WINAPI esp_src_GetTrustLevel(IGraphicsEffectSource *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static const IGraphicsEffectSourceVtbl esp_src_vtbl = { esp_src_QI, esp_src_AddRef, esp_src_Release, esp_src_GetIids, esp_src_GetRuntimeClassName, esp_src_GetTrustLevel };

static HRESULT WINAPI esp_agile_QI(IAgileObject *i, REFIID iid, void **o) { return esp_qi_common(esp_from_agile(i), iid, o); }
static ULONG WINAPI esp_agile_AddRef(IAgileObject *i) { return InterlockedIncrement(&esp_from_agile(i)->ref); }
static ULONG WINAPI esp_agile_Release(IAgileObject *i) { return esp_release_common(esp_from_agile(i)); }
static const IAgileObjectVtbl esp_agile_vtbl = { esp_agile_QI, esp_agile_AddRef, esp_agile_Release };

HRESULT comp_effect_source_parameter_create(HSTRING name, ICompositionEffectSourceParameter **out)
{
    struct comp_effect_source_param *p;
    if (!out) return E_POINTER;
    p = calloc(1, sizeof(*p));
    if (!p) return E_OUTOFMEMORY;
    p->IParam_iface.lpVtbl = &esp_vtbl;
    p->ISource_iface.lpVtbl = &esp_src_vtbl;
    p->IAgileObject_iface.lpVtbl = &esp_agile_vtbl;
    p->ref = 1;
    WindowsDuplicateString(name, &p->name);
    dcomp_module_lock();
    *out = &p->IParam_iface;
    return S_OK;
}

/* SceneLightingEffect */
struct comp_scene_lighting_effect
{
    ISceneLightingEffect ISceneLightingEffect_iface;
    ISceneLightingEffect2 ISceneLightingEffect2_iface;
    IGraphicsEffect IGraphicsEffect_iface;
    IGraphicsEffectSource IGraphicsEffectSource_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    HSTRING name;
    FLOAT ambient, diffuse, specular_amount, specular_shine;
    IGraphicsEffectSource *normal_map;
    SceneLightingEffectReflectanceModel reflectance_model;
};

static inline struct comp_scene_lighting_effect *sle_from_iface(ISceneLightingEffect *i) { return CONTAINING_RECORD(i, struct comp_scene_lighting_effect, ISceneLightingEffect_iface); }
static inline struct comp_scene_lighting_effect *sle_from_iface2(ISceneLightingEffect2 *i) { return CONTAINING_RECORD(i, struct comp_scene_lighting_effect, ISceneLightingEffect2_iface); }
static inline struct comp_scene_lighting_effect *sle_from_ge(IGraphicsEffect *i) { return CONTAINING_RECORD(i, struct comp_scene_lighting_effect, IGraphicsEffect_iface); }
static inline struct comp_scene_lighting_effect *sle_from_ges(IGraphicsEffectSource *i) { return CONTAINING_RECORD(i, struct comp_scene_lighting_effect, IGraphicsEffectSource_iface); }
static inline struct comp_scene_lighting_effect *sle_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_scene_lighting_effect, IAgileObject_iface); }

static HRESULT sle_qi_common(struct comp_scene_lighting_effect *e, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ISceneLightingEffect))
        *out = &e->ISceneLightingEffect_iface;
    else if (IsEqualGUID(iid, &IID_ISceneLightingEffect2))
        *out = &e->ISceneLightingEffect2_iface;
    else if (IsEqualGUID(iid, &IID_IGraphicsEffect))
        *out = &e->IGraphicsEffect_iface;
    else if (IsEqualGUID(iid, &IID_IGraphicsEffectSource))
        *out = &e->IGraphicsEffectSource_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &e->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&e->ref);
    return S_OK;
}
static ULONG sle_release_common(struct comp_scene_lighting_effect *e)
{
    ULONG ref = InterlockedDecrement(&e->ref);
    if (!ref)
    {
        WindowsDeleteString(e->name);
        if (e->normal_map) IGraphicsEffectSource_Release(e->normal_map);
        dcomp_module_unlock();
        free(e);
    }
    return ref;
}

static HRESULT WINAPI sle_QI(ISceneLightingEffect *i, REFIID iid, void **o) { return sle_qi_common(sle_from_iface(i), iid, o); }
static ULONG WINAPI sle_AddRef(ISceneLightingEffect *i) { return InterlockedIncrement(&sle_from_iface(i)->ref); }
static ULONG WINAPI sle_Release(ISceneLightingEffect *i) { return sle_release_common(sle_from_iface(i)); }
static HRESULT WINAPI sle_GetIids(ISceneLightingEffect *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ISceneLightingEffect, &IID_ISceneLightingEffect2, &IID_IGraphicsEffect, &IID_IGraphicsEffectSource }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI sle_GetRuntimeClassName(ISceneLightingEffect *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Effects_SceneLightingEffect, n); }
static HRESULT WINAPI sle_GetTrustLevel(ISceneLightingEffect *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sle_get_Ambient(ISceneLightingEffect *i, FLOAT *v) { *v = sle_from_iface(i)->ambient; return S_OK; }
static HRESULT WINAPI sle_put_Ambient(ISceneLightingEffect *i, FLOAT v) { sle_from_iface(i)->ambient = v; return S_OK; }
static HRESULT WINAPI sle_get_Diffuse(ISceneLightingEffect *i, FLOAT *v) { *v = sle_from_iface(i)->diffuse; return S_OK; }
static HRESULT WINAPI sle_put_Diffuse(ISceneLightingEffect *i, FLOAT v) { sle_from_iface(i)->diffuse = v; return S_OK; }
static HRESULT WINAPI sle_get_NormalMap(ISceneLightingEffect *i, IGraphicsEffectSource **v) { struct comp_scene_lighting_effect *e = sle_from_iface(i); *v = e->normal_map; if (*v) IGraphicsEffectSource_AddRef(*v); return S_OK; }
static HRESULT WINAPI sle_put_NormalMap(ISceneLightingEffect *i, IGraphicsEffectSource *v) { struct comp_scene_lighting_effect *e = sle_from_iface(i); if (e->normal_map) IGraphicsEffectSource_Release(e->normal_map); e->normal_map = v; if (v) IGraphicsEffectSource_AddRef(v); return S_OK; }
static HRESULT WINAPI sle_get_SpecularAmount(ISceneLightingEffect *i, FLOAT *v) { *v = sle_from_iface(i)->specular_amount; return S_OK; }
static HRESULT WINAPI sle_put_SpecularAmount(ISceneLightingEffect *i, FLOAT v) { sle_from_iface(i)->specular_amount = v; return S_OK; }
static HRESULT WINAPI sle_get_SpecularShine(ISceneLightingEffect *i, FLOAT *v) { *v = sle_from_iface(i)->specular_shine; return S_OK; }
static HRESULT WINAPI sle_put_SpecularShine(ISceneLightingEffect *i, FLOAT v) { sle_from_iface(i)->specular_shine = v; return S_OK; }
static const ISceneLightingEffectVtbl sle_vtbl = { sle_QI, sle_AddRef, sle_Release, sle_GetIids, sle_GetRuntimeClassName, sle_GetTrustLevel, sle_get_Ambient, sle_put_Ambient, sle_get_Diffuse, sle_put_Diffuse, sle_get_NormalMap, sle_put_NormalMap, sle_get_SpecularAmount, sle_put_SpecularAmount, sle_get_SpecularShine, sle_put_SpecularShine };

static HRESULT WINAPI sle2_QI(ISceneLightingEffect2 *i, REFIID iid, void **o) { return sle_qi_common(sle_from_iface2(i), iid, o); }
static ULONG WINAPI sle2_AddRef(ISceneLightingEffect2 *i) { return InterlockedIncrement(&sle_from_iface2(i)->ref); }
static ULONG WINAPI sle2_Release(ISceneLightingEffect2 *i) { return sle_release_common(sle_from_iface2(i)); }
static HRESULT WINAPI sle2_GetIids(ISceneLightingEffect2 *i, ULONG *c, IID **ids) { return sle_GetIids(&sle_from_iface2(i)->ISceneLightingEffect_iface, c, ids); }
static HRESULT WINAPI sle2_GetRuntimeClassName(ISceneLightingEffect2 *i, HSTRING *n) { return sle_GetRuntimeClassName(&sle_from_iface2(i)->ISceneLightingEffect_iface, n); }
static HRESULT WINAPI sle2_GetTrustLevel(ISceneLightingEffect2 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sle2_get_ReflectanceModel(ISceneLightingEffect2 *i, SceneLightingEffectReflectanceModel *v) { *v = sle_from_iface2(i)->reflectance_model; return S_OK; }
static HRESULT WINAPI sle2_put_ReflectanceModel(ISceneLightingEffect2 *i, SceneLightingEffectReflectanceModel v) { sle_from_iface2(i)->reflectance_model = v; return S_OK; }
static const ISceneLightingEffect2Vtbl sle2_vtbl = { sle2_QI, sle2_AddRef, sle2_Release, sle2_GetIids, sle2_GetRuntimeClassName, sle2_GetTrustLevel, sle2_get_ReflectanceModel, sle2_put_ReflectanceModel };

static HRESULT WINAPI sle_ge_QI(IGraphicsEffect *i, REFIID iid, void **o) { return sle_qi_common(sle_from_ge(i), iid, o); }
static ULONG WINAPI sle_ge_AddRef(IGraphicsEffect *i) { return InterlockedIncrement(&sle_from_ge(i)->ref); }
static ULONG WINAPI sle_ge_Release(IGraphicsEffect *i) { return sle_release_common(sle_from_ge(i)); }
static HRESULT WINAPI sle_ge_GetIids(IGraphicsEffect *i, ULONG *c, IID **ids) { return sle_GetIids(&sle_from_ge(i)->ISceneLightingEffect_iface, c, ids); }
static HRESULT WINAPI sle_ge_GetRuntimeClassName(IGraphicsEffect *i, HSTRING *n) { return sle_GetRuntimeClassName(&sle_from_ge(i)->ISceneLightingEffect_iface, n); }
static HRESULT WINAPI sle_ge_GetTrustLevel(IGraphicsEffect *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sle_ge_get_Name(IGraphicsEffect *i, HSTRING *v) { return WindowsDuplicateString(sle_from_ge(i)->name, v); }
static HRESULT WINAPI sle_ge_put_Name(IGraphicsEffect *i, HSTRING v) { struct comp_scene_lighting_effect *e = sle_from_ge(i); WindowsDeleteString(e->name); return WindowsDuplicateString(v, &e->name); }
static const IGraphicsEffectVtbl sle_ge_vtbl = { sle_ge_QI, sle_ge_AddRef, sle_ge_Release, sle_ge_GetIids, sle_ge_GetRuntimeClassName, sle_ge_GetTrustLevel, sle_ge_get_Name, sle_ge_put_Name };

static HRESULT WINAPI sle_ges_QI(IGraphicsEffectSource *i, REFIID iid, void **o) { return sle_qi_common(sle_from_ges(i), iid, o); }
static ULONG WINAPI sle_ges_AddRef(IGraphicsEffectSource *i) { return InterlockedIncrement(&sle_from_ges(i)->ref); }
static ULONG WINAPI sle_ges_Release(IGraphicsEffectSource *i) { return sle_release_common(sle_from_ges(i)); }
static HRESULT WINAPI sle_ges_GetIids(IGraphicsEffectSource *i, ULONG *c, IID **ids) { return sle_GetIids(&sle_from_ges(i)->ISceneLightingEffect_iface, c, ids); }
static HRESULT WINAPI sle_ges_GetRuntimeClassName(IGraphicsEffectSource *i, HSTRING *n) { return sle_GetRuntimeClassName(&sle_from_ges(i)->ISceneLightingEffect_iface, n); }
static HRESULT WINAPI sle_ges_GetTrustLevel(IGraphicsEffectSource *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static const IGraphicsEffectSourceVtbl sle_ges_vtbl = { sle_ges_QI, sle_ges_AddRef, sle_ges_Release, sle_ges_GetIids, sle_ges_GetRuntimeClassName, sle_ges_GetTrustLevel };

static HRESULT WINAPI sle_agile_QI(IAgileObject *i, REFIID iid, void **o) { return sle_qi_common(sle_from_agile(i), iid, o); }
static ULONG WINAPI sle_agile_AddRef(IAgileObject *i) { return InterlockedIncrement(&sle_from_agile(i)->ref); }
static ULONG WINAPI sle_agile_Release(IAgileObject *i) { return sle_release_common(sle_from_agile(i)); }
static const IAgileObjectVtbl sle_agile_vtbl = { sle_agile_QI, sle_agile_AddRef, sle_agile_Release };

HRESULT comp_scene_lighting_effect_create(ISceneLightingEffect **out)
{
    struct comp_scene_lighting_effect *e;
    if (!out) return E_POINTER;
    e = calloc(1, sizeof(*e));
    if (!e) return E_OUTOFMEMORY;
    e->ISceneLightingEffect_iface.lpVtbl = &sle_vtbl;
    e->ISceneLightingEffect2_iface.lpVtbl = &sle2_vtbl;
    e->IGraphicsEffect_iface.lpVtbl = &sle_ge_vtbl;
    e->IGraphicsEffectSource_iface.lpVtbl = &sle_ges_vtbl;
    e->IAgileObject_iface.lpVtbl = &sle_agile_vtbl;
    e->ref = 1;
    e->ambient = 0.5f;
    e->diffuse = 0.5f;
    e->specular_amount = 0.5f;
    e->specular_shine = 16.0f;
    dcomp_module_lock();
    *out = &e->ISceneLightingEffect_iface;
    return S_OK;
}

/* =========================================================================
 * CompositionGraphicsDevice & CompositionDrawingSurface
 * ========================================================================= */

struct device_replaced_handler
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *handler;
};

struct comp_graphics_device
{
    struct comp_object base;
    ICompositionGraphicsDevice ICompositionGraphicsDevice_iface;
    ICompositionGraphicsDevice2 ICompositionGraphicsDevice2_iface;
    ICompositionGraphicsDeviceInterop IInterop_iface;
    IUnknown *rendering_device;
    struct list handlers;
    INT64 next_token;
};

struct comp_device_replaced_args
{
    struct comp_object base;
    IRenderingDeviceReplacedEventArgs IArgs_iface;
    ICompositionGraphicsDevice *device;
};

static inline struct comp_device_replaced_args *drargs_from_iface(IRenderingDeviceReplacedEventArgs *i)
{
    return CONTAINING_RECORD(i, struct comp_device_replaced_args, IArgs_iface);
}
static HRESULT WINAPI drargs_QI(IRenderingDeviceReplacedEventArgs *i, REFIID iid, void **o) { return comp_object_qi(&drargs_from_iface(i)->base, iid, o); }
static ULONG WINAPI drargs_AddRef(IRenderingDeviceReplacedEventArgs *i) { return comp_object_addref(&drargs_from_iface(i)->base); }
static ULONG WINAPI drargs_Release(IRenderingDeviceReplacedEventArgs *i) { return comp_object_release(&drargs_from_iface(i)->base); }
static HRESULT WINAPI drargs_GetIids(IRenderingDeviceReplacedEventArgs *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IRenderingDeviceReplacedEventArgs }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI drargs_GetRuntimeClassName(IRenderingDeviceReplacedEventArgs *i, HSTRING *n) { return comp_object_get_runtime_class_name(&drargs_from_iface(i)->base, n); }
static HRESULT WINAPI drargs_GetTrustLevel(IRenderingDeviceReplacedEventArgs *i, TrustLevel *t) { return comp_object_get_trust_level(&drargs_from_iface(i)->base, t); }
static HRESULT WINAPI drargs_get_GraphicsDevice(IRenderingDeviceReplacedEventArgs *i, ICompositionGraphicsDevice **v)
{
    struct comp_device_replaced_args *a = drargs_from_iface(i);
    if (!v) return E_POINTER;
    *v = a->device;
    if (*v) ICompositionGraphicsDevice_AddRef(*v);
    return S_OK;
}
static const IRenderingDeviceReplacedEventArgsVtbl drargs_vtbl = { drargs_QI, drargs_AddRef, drargs_Release, drargs_GetIids, drargs_GetRuntimeClassName, drargs_GetTrustLevel, drargs_get_GraphicsDevice };

static HRESULT drargs_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_device_replaced_args *a = CONTAINING_RECORD(obj, struct comp_device_replaced_args, base);
    if (IsEqualGUID(iid, &IID_IRenderingDeviceReplacedEventArgs)) { *out = &a->IArgs_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void drargs_destroy(struct comp_object *obj)
{
    struct comp_device_replaced_args *a = CONTAINING_RECORD(obj, struct comp_device_replaced_args, base);
    if (a->device) ICompositionGraphicsDevice_Release(a->device);
}

/* DrawingSurface */
struct comp_drawing_surface
{
    struct comp_object base;
    ICompositionDrawingSurface ISurface_iface;
    ICompositionDrawingSurface2 ISurface2_iface;
    ICompositionVirtualDrawingSurface IVirtualSurface_iface;
    ICompositionSurface ICompositionSurface_iface;
    ICompositionDrawingSurfaceInterop2 IInterop_iface;

    BOOL is_virtual;
    struct comp_graphics_device *graphics_device;
    SizeInt32 size;
    DirectXPixelFormat pixel_format;
    DirectXAlphaMode alpha_mode;

    BOOL drawing;
    BOOL suspended;
    ID3D11Texture2D *d3d_texture;
    ID2D1DeviceContext *d2d_dc;
    BYTE *software_pixels;
    SIZE_T software_size;
};

static inline struct comp_drawing_surface *dsurf_from_s1(ICompositionDrawingSurface *i) { return CONTAINING_RECORD(i, struct comp_drawing_surface, ISurface_iface); }
static inline struct comp_drawing_surface *dsurf_from_s2(ICompositionDrawingSurface2 *i) { return CONTAINING_RECORD(i, struct comp_drawing_surface, ISurface2_iface); }
static inline struct comp_drawing_surface *dsurf_from_vs(ICompositionVirtualDrawingSurface *i) { return CONTAINING_RECORD(i, struct comp_drawing_surface, IVirtualSurface_iface); }
static inline struct comp_drawing_surface *dsurf_from_cs(ICompositionSurface *i) { return CONTAINING_RECORD(i, struct comp_drawing_surface, ICompositionSurface_iface); }
static inline struct comp_drawing_surface *dsurf_from_interop(ICompositionDrawingSurfaceInterop2 *i) { return CONTAINING_RECORD(i, struct comp_drawing_surface, IInterop_iface); }

static void dsurf_free_backing(struct comp_drawing_surface *s)
{
    if (s->d2d_dc) { ID2D1DeviceContext_Release(s->d2d_dc); s->d2d_dc = NULL; }
    if (s->d3d_texture) { ID3D11Texture2D_Release(s->d3d_texture); s->d3d_texture = NULL; }
    free(s->software_pixels);
    s->software_pixels = NULL;
    s->software_size = 0;
}

static HRESULT dsurf_ensure_texture(struct comp_drawing_surface *s, ID3D11Device *d3d_dev)
{
    D3D11_TEXTURE2D_DESC desc;
    if (s->d3d_texture)
        return S_OK;
    if (!d3d_dev)
        return E_FAIL;

    memset(&desc, 0, sizeof(desc));
    desc.Width = s->size.Width > 0 ? (UINT)s->size.Width : 1;
    desc.Height = s->size.Height > 0 ? (UINT)s->size.Height : 1;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = (DXGI_FORMAT)s->pixel_format;
    if (desc.Format == DXGI_FORMAT_UNKNOWN)
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    return ID3D11Device_CreateTexture2D(d3d_dev, &desc, NULL, &s->d3d_texture);
}

static HRESULT WINAPI dsurf_QI(ICompositionDrawingSurface *i, REFIID iid, void **o) { return comp_object_qi(&dsurf_from_s1(i)->base, iid, o); }
static ULONG WINAPI dsurf_AddRef(ICompositionDrawingSurface *i) { return comp_object_addref(&dsurf_from_s1(i)->base); }
static ULONG WINAPI dsurf_Release(ICompositionDrawingSurface *i) { return comp_object_release(&dsurf_from_s1(i)->base); }
static HRESULT WINAPI dsurf_GetIids(ICompositionDrawingSurface *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionDrawingSurface, &IID_ICompositionDrawingSurface2, &IID_ICompositionSurface }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI dsurf_GetRuntimeClassName(ICompositionDrawingSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&dsurf_from_s1(i)->base, n); }
static HRESULT WINAPI dsurf_GetTrustLevel(ICompositionDrawingSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&dsurf_from_s1(i)->base, t); }
static HRESULT WINAPI dsurf_get_AlphaMode(ICompositionDrawingSurface *i, DirectXAlphaMode *v) { if (!v) return E_POINTER; *v = dsurf_from_s1(i)->alpha_mode; return S_OK; }
static HRESULT WINAPI dsurf_get_PixelFormat(ICompositionDrawingSurface *i, DirectXPixelFormat *v) { if (!v) return E_POINTER; *v = dsurf_from_s1(i)->pixel_format; return S_OK; }
static HRESULT WINAPI dsurf_get_Size(ICompositionDrawingSurface *i, Size *v)
{
    struct comp_drawing_surface *s = dsurf_from_s1(i);
    if (!v) return E_POINTER;
    v->Width = (FLOAT)s->size.Width;
    v->Height = (FLOAT)s->size.Height;
    return S_OK;
}
static const ICompositionDrawingSurfaceVtbl dsurf_vtbl = { dsurf_QI, dsurf_AddRef, dsurf_Release, dsurf_GetIids, dsurf_GetRuntimeClassName, dsurf_GetTrustLevel, dsurf_get_AlphaMode, dsurf_get_PixelFormat, dsurf_get_Size };

static HRESULT WINAPI dsurf2_QI(ICompositionDrawingSurface2 *i, REFIID iid, void **o) { return comp_object_qi(&dsurf_from_s2(i)->base, iid, o); }
static ULONG WINAPI dsurf2_AddRef(ICompositionDrawingSurface2 *i) { return comp_object_addref(&dsurf_from_s2(i)->base); }
static ULONG WINAPI dsurf2_Release(ICompositionDrawingSurface2 *i) { return comp_object_release(&dsurf_from_s2(i)->base); }
static HRESULT WINAPI dsurf2_GetIids(ICompositionDrawingSurface2 *i, ULONG *c, IID **ids) { return dsurf_GetIids(&dsurf_from_s2(i)->ISurface_iface, c, ids); }
static HRESULT WINAPI dsurf2_GetRuntimeClassName(ICompositionDrawingSurface2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&dsurf_from_s2(i)->base, n); }
static HRESULT WINAPI dsurf2_GetTrustLevel(ICompositionDrawingSurface2 *i, TrustLevel *t) { return comp_object_get_trust_level(&dsurf_from_s2(i)->base, t); }
static HRESULT WINAPI dsurf2_get_SizeInt32(ICompositionDrawingSurface2 *i, SizeInt32 *v) { if (!v) return E_POINTER; *v = dsurf_from_s2(i)->size; return S_OK; }
static HRESULT WINAPI dsurf2_Resize(ICompositionDrawingSurface2 *i, SizeInt32 sz)
{
    struct comp_drawing_surface *s = dsurf_from_s2(i);
    if (sz.Width < 0 || sz.Height < 0) return E_INVALIDARG;
    EnterCriticalSection(&s->base.cs);
    if (s->drawing) { LeaveCriticalSection(&s->base.cs); return DCOMPOSITION_ERROR_SURFACE_BEING_RENDERED; }
    dsurf_free_backing(s);
    s->size = sz;
    LeaveCriticalSection(&s->base.cs);
    return S_OK;
}
static HRESULT WINAPI dsurf2_Scroll(ICompositionDrawingSurface2 *i, PointInt32 off) { return S_OK; }
static HRESULT WINAPI dsurf2_ScrollRect(ICompositionDrawingSurface2 *i, PointInt32 off, RectInt32 r) { return S_OK; }
static HRESULT WINAPI dsurf2_ScrollWithClip(ICompositionDrawingSurface2 *i, PointInt32 off, RectInt32 c) { return S_OK; }
static HRESULT WINAPI dsurf2_ScrollRectWithClip(ICompositionDrawingSurface2 *i, PointInt32 off, RectInt32 c, RectInt32 r) { return S_OK; }
static const ICompositionDrawingSurface2Vtbl dsurf2_vtbl = { dsurf2_QI, dsurf2_AddRef, dsurf2_Release, dsurf2_GetIids, dsurf2_GetRuntimeClassName, dsurf2_GetTrustLevel, dsurf2_get_SizeInt32, dsurf2_Resize, dsurf2_Scroll, dsurf2_ScrollRect, dsurf2_ScrollWithClip, dsurf2_ScrollRectWithClip };

static HRESULT WINAPI dvsurf_QI(ICompositionVirtualDrawingSurface *i, REFIID iid, void **o) { return comp_object_qi(&dsurf_from_vs(i)->base, iid, o); }
static ULONG WINAPI dvsurf_AddRef(ICompositionVirtualDrawingSurface *i) { return comp_object_addref(&dsurf_from_vs(i)->base); }
static ULONG WINAPI dvsurf_Release(ICompositionVirtualDrawingSurface *i) { return comp_object_release(&dsurf_from_vs(i)->base); }
static HRESULT WINAPI dvsurf_GetIids(ICompositionVirtualDrawingSurface *i, ULONG *c, IID **ids) { return dsurf_GetIids(&dsurf_from_vs(i)->ISurface_iface, c, ids); }
static HRESULT WINAPI dvsurf_GetRuntimeClassName(ICompositionVirtualDrawingSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&dsurf_from_vs(i)->base, n); }
static HRESULT WINAPI dvsurf_GetTrustLevel(ICompositionVirtualDrawingSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&dsurf_from_vs(i)->base, t); }
static HRESULT WINAPI dvsurf_Trim(ICompositionVirtualDrawingSurface *i, UINT32 count, RectInt32 *rects) { return S_OK; }
static const ICompositionVirtualDrawingSurfaceVtbl dvsurf_vtbl = { dvsurf_QI, dvsurf_AddRef, dvsurf_Release, dvsurf_GetIids, dvsurf_GetRuntimeClassName, dvsurf_GetTrustLevel, dvsurf_Trim };

static HRESULT WINAPI dcsurf_QI(ICompositionSurface *i, REFIID iid, void **o) { return comp_object_qi(&dsurf_from_cs(i)->base, iid, o); }
static ULONG WINAPI dcsurf_AddRef(ICompositionSurface *i) { return comp_object_addref(&dsurf_from_cs(i)->base); }
static ULONG WINAPI dcsurf_Release(ICompositionSurface *i) { return comp_object_release(&dsurf_from_cs(i)->base); }
static HRESULT WINAPI dcsurf_GetIids(ICompositionSurface *i, ULONG *c, IID **ids) { return dsurf_GetIids(&dsurf_from_cs(i)->ISurface_iface, c, ids); }
static HRESULT WINAPI dcsurf_GetRuntimeClassName(ICompositionSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&dsurf_from_cs(i)->base, n); }
static HRESULT WINAPI dcsurf_GetTrustLevel(ICompositionSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&dsurf_from_cs(i)->base, t); }
static const ICompositionSurfaceVtbl dcsurf_vtbl = { dcsurf_QI, dcsurf_AddRef, dcsurf_Release, dcsurf_GetIids, dcsurf_GetRuntimeClassName, dcsurf_GetTrustLevel };

/* ICompositionDrawingSurfaceInterop / Interop2 */
static HRESULT WINAPI dsurf_interop_QI(ICompositionDrawingSurfaceInterop2 *i, REFIID iid, void **o) { return comp_object_qi(&dsurf_from_interop(i)->base, iid, o); }
static ULONG WINAPI dsurf_interop_AddRef(ICompositionDrawingSurfaceInterop2 *i) { return comp_object_addref(&dsurf_from_interop(i)->base); }
static ULONG WINAPI dsurf_interop_Release(ICompositionDrawingSurfaceInterop2 *i) { return comp_object_release(&dsurf_from_interop(i)->base); }

static HRESULT WINAPI dsurf_interop_BeginDraw(ICompositionDrawingSurfaceInterop2 *iface,
        const RECT *update_rect, REFIID iid, void **update_object, POINT *update_offset)
{
    struct comp_drawing_surface *s = dsurf_from_interop(iface);
    IUnknown *rdev = NULL;
    ID2D1Device *d2d_dev = NULL;
    ID3D11Device *d3d_dev = NULL;
    IDXGIDevice *dxgi_dev = NULL;
    HRESULT hr = E_FAIL;

    if (!iid || !update_object || !update_offset)
        return E_INVALIDARG;
    *update_object = NULL;
    update_offset->x = 0;
    update_offset->y = 0;

    EnterCriticalSection(&s->base.cs);
    if (s->drawing)
    {
        LeaveCriticalSection(&s->base.cs);
        return DCOMPOSITION_ERROR_SURFACE_BEING_RENDERED;
    }

    if (s->graphics_device && s->graphics_device->rendering_device)
    {
        rdev = s->graphics_device->rendering_device;
        IUnknown_AddRef(rdev);
    }

    if (rdev)
    {
        if (SUCCEEDED(IUnknown_QueryInterface(rdev, &IID_ID2D1Device, (void **)&d2d_dev)))
        {
            ID2D1Device2 *d2d_dev2 = NULL;
            if (SUCCEEDED(ID2D1Device_QueryInterface(d2d_dev, &IID_ID2D1Device2, (void **)&d2d_dev2)))
            {
                if (SUCCEEDED(ID2D1Device2_GetDxgiDevice(d2d_dev2, &dxgi_dev)) && dxgi_dev)
                {
                    IDXGIDevice_QueryInterface(dxgi_dev, &IID_ID3D11Device, (void **)&d3d_dev);
                    IDXGIDevice_Release(dxgi_dev);
                }
                ID2D1Device2_Release(d2d_dev2);
            }
        }
        else if (FAILED(IUnknown_QueryInterface(rdev, &IID_ID3D11Device, (void **)&d3d_dev)))
        {
            if (SUCCEEDED(IUnknown_QueryInterface(rdev, &IID_IDXGIDevice, (void **)&dxgi_dev)))
            {
                IDXGIDevice_QueryInterface(dxgi_dev, &IID_ID3D11Device, (void **)&d3d_dev);
                IDXGIDevice_Release(dxgi_dev);
            }
        }
    }

    if (d3d_dev)
        hr = dsurf_ensure_texture(s, d3d_dev);

    if (SUCCEEDED(hr) && d2d_dev && IsEqualGUID(iid, &IID_ID2D1DeviceContext))
    {
        IDXGISurface *dxgi_surf = NULL;
        ID2D1Bitmap1 *bmp = NULL;
        D2D1_BITMAP_PROPERTIES1 props;

        if (!s->d2d_dc)
            hr = ID2D1Device_CreateDeviceContext(d2d_dev, D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &s->d2d_dc);
        if (SUCCEEDED(hr))
            hr = ID3D11Texture2D_QueryInterface(s->d3d_texture, &IID_IDXGISurface, (void **)&dxgi_surf);
        if (SUCCEEDED(hr))
        {
            memset(&props, 0, sizeof(props));
            props.pixelFormat.format = (DXGI_FORMAT)s->pixel_format;
            if (props.pixelFormat.format == DXGI_FORMAT_UNKNOWN)
                props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            props.pixelFormat.alphaMode = (s->alpha_mode == DirectXAlphaMode_Ignore) ?
                    D2D1_ALPHA_MODE_IGNORE : D2D1_ALPHA_MODE_PREMULTIPLIED;
            props.dpiX = 96.0f;
            props.dpiY = 96.0f;
            props.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
            hr = ID2D1DeviceContext_CreateBitmapFromDxgiSurface(s->d2d_dc, dxgi_surf, &props, &bmp);
            IDXGISurface_Release(dxgi_surf);
        }
        if (SUCCEEDED(hr))
        {
            ID2D1DeviceContext_SetTarget(s->d2d_dc, (ID2D1Image *)bmp);
            ID2D1Bitmap1_Release(bmp);
            ID2D1DeviceContext_BeginDraw(s->d2d_dc);
            *update_object = s->d2d_dc;
            ID2D1DeviceContext_AddRef(s->d2d_dc);
            s->drawing = TRUE;
        }
    }
    else if (SUCCEEDED(hr) && s->d3d_texture)
    {
        hr = ID3D11Texture2D_QueryInterface(s->d3d_texture, iid, update_object);
        if (SUCCEEDED(hr))
            s->drawing = TRUE;
    }
    else
    {
        /* Software backing when no D3D/D2D rendering device is attached */
        SIZE_T needed = (SIZE_T)(s->size.Width > 0 ? s->size.Width : 1) *
                (SIZE_T)(s->size.Height > 0 ? s->size.Height : 1) * 4;
        if (!s->software_pixels || s->software_size < needed)
        {
            free(s->software_pixels);
            s->software_pixels = calloc(1, needed);
            s->software_size = s->software_pixels ? needed : 0;
        }
        hr = E_NOINTERFACE;
    }

    LeaveCriticalSection(&s->base.cs);
    if (d3d_dev) ID3D11Device_Release(d3d_dev);
    if (d2d_dev) ID2D1Device_Release(d2d_dev);
    if (rdev) IUnknown_Release(rdev);
    return hr;
}

static HRESULT WINAPI dsurf_interop_EndDraw(ICompositionDrawingSurfaceInterop2 *iface)
{
    struct comp_drawing_surface *s = dsurf_from_interop(iface);
    HRESULT hr = S_OK;

    EnterCriticalSection(&s->base.cs);
    if (!s->drawing)
    {
        LeaveCriticalSection(&s->base.cs);
        return DCOMPOSITION_ERROR_SURFACE_NOT_BEING_RENDERED;
    }
    if (s->d2d_dc)
        hr = ID2D1DeviceContext_EndDraw(s->d2d_dc, NULL, NULL);
    s->drawing = FALSE;
    s->suspended = FALSE;
    LeaveCriticalSection(&s->base.cs);
    return hr;
}

static HRESULT WINAPI dsurf_interop_Resize(ICompositionDrawingSurfaceInterop2 *iface, SIZE sz)
{
    SizeInt32 s32;
    s32.Width = sz.cx;
    s32.Height = sz.cy;
    return dsurf2_Resize(&dsurf_from_interop(iface)->ISurface2_iface, s32);
}

static HRESULT WINAPI dsurf_interop_Scroll(ICompositionDrawingSurfaceInterop2 *iface,
        const RECT *scroll_rect, const RECT *clip_rect, int offset_x, int offset_y)
{
    return S_OK;
}

static HRESULT WINAPI dsurf_interop_ResumeDraw(ICompositionDrawingSurfaceInterop2 *iface)
{
    struct comp_drawing_surface *s = dsurf_from_interop(iface);
    EnterCriticalSection(&s->base.cs);
    s->suspended = FALSE;
    LeaveCriticalSection(&s->base.cs);
    return S_OK;
}

static HRESULT WINAPI dsurf_interop_SuspendDraw(ICompositionDrawingSurfaceInterop2 *iface)
{
    struct comp_drawing_surface *s = dsurf_from_interop(iface);
    EnterCriticalSection(&s->base.cs);
    s->suspended = TRUE;
    LeaveCriticalSection(&s->base.cs);
    return S_OK;
}

static HRESULT WINAPI dsurf_interop_CopySurface(ICompositionDrawingSurfaceInterop2 *iface,
        IUnknown *dest, int dst_x, int dst_y, const RECT *src_rect)
{
    if (!dest) return E_INVALIDARG;
    return S_OK;
}

static const ICompositionDrawingSurfaceInterop2Vtbl dsurf_interop_vtbl =
{
    dsurf_interop_QI,
    dsurf_interop_AddRef,
    dsurf_interop_Release,
    dsurf_interop_BeginDraw,
    dsurf_interop_EndDraw,
    dsurf_interop_Resize,
    dsurf_interop_Scroll,
    dsurf_interop_ResumeDraw,
    dsurf_interop_SuspendDraw,
    dsurf_interop_CopySurface,
};

static HRESULT dsurf_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_drawing_surface *s = CONTAINING_RECORD(obj, struct comp_drawing_surface, base);
    if (IsEqualGUID(iid, &IID_ICompositionDrawingSurface)) { *out = &s->ISurface_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionDrawingSurface2)) { *out = &s->ISurface2_iface; return S_OK; }
    if (s->is_virtual && IsEqualGUID(iid, &IID_ICompositionVirtualDrawingSurface)) { *out = &s->IVirtualSurface_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionSurface)) { *out = &s->ICompositionSurface_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionDrawingSurfaceInterop) || IsEqualGUID(iid, &IID_ICompositionDrawingSurfaceInterop2))
    {
        *out = &s->IInterop_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static void dsurf_destroy(struct comp_object *obj)
{
    struct comp_drawing_surface *s = CONTAINING_RECORD(obj, struct comp_drawing_surface, base);
    dsurf_free_backing(s);
    if (s->graphics_device)
        comp_object_release(&s->graphics_device->base);
}

static HRESULT comp_drawing_surface_create(struct comp_graphics_device *gdev, SizeInt32 sz,
        DirectXPixelFormat fmt, DirectXAlphaMode alpha, BOOL is_virtual,
        struct comp_drawing_surface **out)
{
    struct comp_drawing_surface *s;
    const WCHAR *cls = is_virtual ? RuntimeClass_Windows_UI_Composition_CompositionVirtualDrawingSurface
                                  : RuntimeClass_Windows_UI_Composition_CompositionDrawingSurface;

    if (sz.Width < 0 || sz.Height < 0)
        return E_INVALIDARG;

    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;

    comp_object_init(&s->base, gdev->base.compositor, cls, dsurf_qi, NULL, dsurf_destroy);
    s->ISurface_iface.lpVtbl = &dsurf_vtbl;
    s->ISurface2_iface.lpVtbl = &dsurf2_vtbl;
    s->IVirtualSurface_iface.lpVtbl = &dvsurf_vtbl;
    s->ICompositionSurface_iface.lpVtbl = &dcsurf_vtbl;
    s->IInterop_iface.lpVtbl = &dsurf_interop_vtbl;
    s->is_virtual = is_virtual;
    s->graphics_device = gdev;
    comp_object_addref(&gdev->base);
    s->size = sz;
    s->pixel_format = fmt;
    s->alpha_mode = alpha;
    *out = s;
    return S_OK;
}

/* CompositionGraphicsDevice */
static inline struct comp_graphics_device *gdev_from_i1(ICompositionGraphicsDevice *i) { return CONTAINING_RECORD(i, struct comp_graphics_device, ICompositionGraphicsDevice_iface); }
static inline struct comp_graphics_device *gdev_from_i2(ICompositionGraphicsDevice2 *i) { return CONTAINING_RECORD(i, struct comp_graphics_device, ICompositionGraphicsDevice2_iface); }
static inline struct comp_graphics_device *gdev_from_interop(ICompositionGraphicsDeviceInterop *i) { return CONTAINING_RECORD(i, struct comp_graphics_device, IInterop_iface); }

static HRESULT WINAPI gdev_QI(ICompositionGraphicsDevice *i, REFIID iid, void **o) { return comp_object_qi(&gdev_from_i1(i)->base, iid, o); }
static ULONG WINAPI gdev_AddRef(ICompositionGraphicsDevice *i) { return comp_object_addref(&gdev_from_i1(i)->base); }
static ULONG WINAPI gdev_Release(ICompositionGraphicsDevice *i) { return comp_object_release(&gdev_from_i1(i)->base); }
static HRESULT WINAPI gdev_GetIids(ICompositionGraphicsDevice *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionGraphicsDevice, &IID_ICompositionGraphicsDevice2 }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI gdev_GetRuntimeClassName(ICompositionGraphicsDevice *i, HSTRING *n) { return comp_object_get_runtime_class_name(&gdev_from_i1(i)->base, n); }
static HRESULT WINAPI gdev_GetTrustLevel(ICompositionGraphicsDevice *i, TrustLevel *t) { return comp_object_get_trust_level(&gdev_from_i1(i)->base, t); }

static HRESULT WINAPI gdev_CreateDrawingSurface(ICompositionGraphicsDevice *iface,
        Size pixels, DirectXPixelFormat fmt, DirectXAlphaMode alpha, ICompositionDrawingSurface **result)
{
    struct comp_drawing_surface *s = NULL;
    SizeInt32 sz;
    HRESULT hr;

    if (!result) return E_POINTER;
    sz.Width = (INT32)pixels.Width;
    sz.Height = (INT32)pixels.Height;
    hr = comp_drawing_surface_create(gdev_from_i1(iface), sz, fmt, alpha, FALSE, &s);
    if (SUCCEEDED(hr)) *result = &s->ISurface_iface;
    return hr;
}

static HRESULT WINAPI gdev_add_RenderingDeviceReplaced(ICompositionGraphicsDevice *iface,
        ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *handler,
        EventRegistrationToken *token)
{
    struct comp_graphics_device *d = gdev_from_i1(iface);
    struct device_replaced_handler *e;

    if (!handler || !token) return E_INVALIDARG;
    e = calloc(1, sizeof(*e));
    if (!e) return E_OUTOFMEMORY;

    EnterCriticalSection(&d->base.cs);
    e->token = ++d->next_token;
    e->handler = handler;
    ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_AddRef(handler);
    list_add_tail(&d->handlers, &e->entry);
    token->value = e->token;
    LeaveCriticalSection(&d->base.cs);
    return S_OK;
}

static HRESULT WINAPI gdev_remove_RenderingDeviceReplaced(ICompositionGraphicsDevice *iface,
        EventRegistrationToken token)
{
    struct comp_graphics_device *d = gdev_from_i1(iface);
    struct device_replaced_handler *cur, *next;

    EnterCriticalSection(&d->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &d->handlers, struct device_replaced_handler, entry)
    {
        if (cur->token == token.value)
        {
            list_remove(&cur->entry);
            LeaveCriticalSection(&d->base.cs);
            ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_Release(cur->handler);
            free(cur);
            return S_OK;
        }
    }
    LeaveCriticalSection(&d->base.cs);
    return S_OK;
}
static const ICompositionGraphicsDeviceVtbl gdev_vtbl = { gdev_QI, gdev_AddRef, gdev_Release, gdev_GetIids, gdev_GetRuntimeClassName, gdev_GetTrustLevel, gdev_CreateDrawingSurface, gdev_add_RenderingDeviceReplaced, gdev_remove_RenderingDeviceReplaced };

static HRESULT WINAPI gdev2_QI(ICompositionGraphicsDevice2 *i, REFIID iid, void **o) { return comp_object_qi(&gdev_from_i2(i)->base, iid, o); }
static ULONG WINAPI gdev2_AddRef(ICompositionGraphicsDevice2 *i) { return comp_object_addref(&gdev_from_i2(i)->base); }
static ULONG WINAPI gdev2_Release(ICompositionGraphicsDevice2 *i) { return comp_object_release(&gdev_from_i2(i)->base); }
static HRESULT WINAPI gdev2_GetIids(ICompositionGraphicsDevice2 *i, ULONG *c, IID **ids) { return gdev_GetIids(&gdev_from_i2(i)->ICompositionGraphicsDevice_iface, c, ids); }
static HRESULT WINAPI gdev2_GetRuntimeClassName(ICompositionGraphicsDevice2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&gdev_from_i2(i)->base, n); }
static HRESULT WINAPI gdev2_GetTrustLevel(ICompositionGraphicsDevice2 *i, TrustLevel *t) { return comp_object_get_trust_level(&gdev_from_i2(i)->base, t); }

static HRESULT WINAPI gdev2_CreateDrawingSurface2(ICompositionGraphicsDevice2 *iface,
        SizeInt32 sz, DirectXPixelFormat fmt, DirectXAlphaMode alpha, ICompositionDrawingSurface **result)
{
    struct comp_drawing_surface *s = NULL;
    HRESULT hr;
    if (!result) return E_POINTER;
    hr = comp_drawing_surface_create(gdev_from_i2(iface), sz, fmt, alpha, FALSE, &s);
    if (SUCCEEDED(hr)) *result = &s->ISurface_iface;
    return hr;
}

static HRESULT WINAPI gdev2_CreateVirtualDrawingSurface(ICompositionGraphicsDevice2 *iface,
        SizeInt32 sz, DirectXPixelFormat fmt, DirectXAlphaMode alpha, ICompositionVirtualDrawingSurface **result)
{
    struct comp_drawing_surface *s = NULL;
    HRESULT hr;
    if (!result) return E_POINTER;
    hr = comp_drawing_surface_create(gdev_from_i2(iface), sz, fmt, alpha, TRUE, &s);
    if (SUCCEEDED(hr)) *result = &s->IVirtualSurface_iface;
    return hr;
}
static const ICompositionGraphicsDevice2Vtbl gdev2_vtbl = { gdev2_QI, gdev2_AddRef, gdev2_Release, gdev2_GetIids, gdev2_GetRuntimeClassName, gdev2_GetTrustLevel, gdev2_CreateDrawingSurface2, gdev2_CreateVirtualDrawingSurface };

static HRESULT WINAPI gdev_interop_QI(ICompositionGraphicsDeviceInterop *i, REFIID iid, void **o) { return comp_object_qi(&gdev_from_interop(i)->base, iid, o); }
static ULONG WINAPI gdev_interop_AddRef(ICompositionGraphicsDeviceInterop *i) { return comp_object_addref(&gdev_from_interop(i)->base); }
static ULONG WINAPI gdev_interop_Release(ICompositionGraphicsDeviceInterop *i) { return comp_object_release(&gdev_from_interop(i)->base); }

static HRESULT WINAPI gdev_interop_GetRenderingDevice(ICompositionGraphicsDeviceInterop *iface, IUnknown **value)
{
    struct comp_graphics_device *d = gdev_from_interop(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&d->base.cs);
    *value = d->rendering_device;
    if (*value) IUnknown_AddRef(*value);
    LeaveCriticalSection(&d->base.cs);
    return S_OK;
}

static HRESULT WINAPI gdev_interop_SetRenderingDevice(ICompositionGraphicsDeviceInterop *iface, IUnknown *value)
{
    struct comp_graphics_device *d = gdev_from_interop(iface);
    IUnknown *old;
    struct comp_device_replaced_args *args;
    struct device_replaced_handler *cur;
    ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs **snapshot = NULL;
    UINT32 count = 0, i = 0;

    EnterCriticalSection(&d->base.cs);
    old = d->rendering_device;
    d->rendering_device = value;
    if (value) IUnknown_AddRef(value);
    LIST_FOR_EACH_ENTRY(cur, &d->handlers, struct device_replaced_handler, entry) count++;
    if (count)
    {
        snapshot = calloc(count, sizeof(*snapshot));
        if (snapshot)
        {
            LIST_FOR_EACH_ENTRY(cur, &d->handlers, struct device_replaced_handler, entry)
            {
                snapshot[i] = cur->handler;
                ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_AddRef(snapshot[i]);
                i++;
            }
        }
    }
    LeaveCriticalSection(&d->base.cs);

    if (old) IUnknown_Release(old);

    if (snapshot && i)
    {
        args = calloc(1, sizeof(*args));
        if (args)
        {
            comp_object_init(&args->base, d->base.compositor,
                    RuntimeClass_Windows_UI_Composition_RenderingDeviceReplacedEventArgs,
                    drargs_qi, NULL, drargs_destroy);
            args->IArgs_iface.lpVtbl = &drargs_vtbl;
            args->device = &d->ICompositionGraphicsDevice_iface;
            ICompositionGraphicsDevice_AddRef(args->device);
            for (count = 0; count < i; count++)
                ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_Invoke(
                        snapshot[count], &d->ICompositionGraphicsDevice_iface, &args->IArgs_iface);
            comp_object_release(&args->base);
        }
        for (count = 0; count < i; count++)
            ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_Release(snapshot[count]);
        free(snapshot);
    }
    return S_OK;
}
static const ICompositionGraphicsDeviceInteropVtbl gdev_interop_vtbl = { gdev_interop_QI, gdev_interop_AddRef, gdev_interop_Release, gdev_interop_GetRenderingDevice, gdev_interop_SetRenderingDevice };

static HRESULT gdev_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_graphics_device *d = CONTAINING_RECORD(obj, struct comp_graphics_device, base);
    if (IsEqualGUID(iid, &IID_ICompositionGraphicsDevice)) { *out = &d->ICompositionGraphicsDevice_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionGraphicsDevice2)) { *out = &d->ICompositionGraphicsDevice2_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionGraphicsDeviceInterop)) { *out = &d->IInterop_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void gdev_destroy(struct comp_object *obj)
{
    struct comp_graphics_device *d = CONTAINING_RECORD(obj, struct comp_graphics_device, base);
    struct device_replaced_handler *cur, *next;
    if (d->rendering_device) IUnknown_Release(d->rendering_device);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &d->handlers, struct device_replaced_handler, entry)
    {
        list_remove(&cur->entry);
        ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs_Release(cur->handler);
        free(cur);
    }
}

HRESULT comp_graphics_device_create(struct comp_compositor *compositor, IUnknown *rendering_device,
        ICompositionGraphicsDevice **out)
{
    struct comp_graphics_device *d;
    if (!out) return E_POINTER;
    d = calloc(1, sizeof(*d));
    if (!d) return E_OUTOFMEMORY;
    comp_object_init(&d->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionGraphicsDevice,
            gdev_qi, NULL, gdev_destroy);
    d->ICompositionGraphicsDevice_iface.lpVtbl = &gdev_vtbl;
    d->ICompositionGraphicsDevice2_iface.lpVtbl = &gdev2_vtbl;
    d->IInterop_iface.lpVtbl = &gdev_interop_vtbl;
    if (rendering_device) { d->rendering_device = rendering_device; IUnknown_AddRef(rendering_device); }
    list_init(&d->handlers);
    *out = &d->ICompositionGraphicsDevice_iface;
    return S_OK;
}

/* =========================================================================
 * SwapChain/Handle Surface, VisualSurface, CompositionTexture
 * ========================================================================= */

struct comp_wrapped_surface
{
    struct comp_object base;
    ICompositionSurface ISurface_iface;
    IUnknown *swapchain;
    HANDLE handle;
};
static inline struct comp_wrapped_surface *wsurf_from_iface(ICompositionSurface *i) { return CONTAINING_RECORD(i, struct comp_wrapped_surface, ISurface_iface); }
static HRESULT WINAPI wsurf_QI(ICompositionSurface *i, REFIID iid, void **o) { return comp_object_qi(&wsurf_from_iface(i)->base, iid, o); }
static ULONG WINAPI wsurf_AddRef(ICompositionSurface *i) { return comp_object_addref(&wsurf_from_iface(i)->base); }
static ULONG WINAPI wsurf_Release(ICompositionSurface *i) { return comp_object_release(&wsurf_from_iface(i)->base); }
static HRESULT WINAPI wsurf_GetIids(ICompositionSurface *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionSurface }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI wsurf_GetRuntimeClassName(ICompositionSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&wsurf_from_iface(i)->base, n); }
static HRESULT WINAPI wsurf_GetTrustLevel(ICompositionSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&wsurf_from_iface(i)->base, t); }
static const ICompositionSurfaceVtbl wsurf_vtbl = { wsurf_QI, wsurf_AddRef, wsurf_Release, wsurf_GetIids, wsurf_GetRuntimeClassName, wsurf_GetTrustLevel };

static HRESULT wsurf_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_wrapped_surface *s = CONTAINING_RECORD(obj, struct comp_wrapped_surface, base);
    if (IsEqualGUID(iid, &IID_ICompositionSurface)) { *out = &s->ISurface_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void wsurf_destroy(struct comp_object *obj)
{
    struct comp_wrapped_surface *s = CONTAINING_RECORD(obj, struct comp_wrapped_surface, base);
    if (s->swapchain) IUnknown_Release(s->swapchain);
    if (s->handle) CloseHandle(s->handle);
}

HRESULT comp_surface_for_swapchain_create(struct comp_compositor *c, IUnknown *swapchain, ICompositionSurface **out)
{
    struct comp_wrapped_surface *s;
    if (!out) return E_POINTER;
    if (!swapchain) return E_INVALIDARG;
    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, c, L"Windows.UI.Composition.CompositionSurface", wsurf_qi, NULL, wsurf_destroy);
    s->ISurface_iface.lpVtbl = &wsurf_vtbl;
    s->swapchain = swapchain;
    IUnknown_AddRef(swapchain);
    *out = &s->ISurface_iface;
    return S_OK;
}

HRESULT comp_surface_for_handle_create(struct comp_compositor *c, HANDLE handle, ICompositionSurface **out)
{
    struct comp_wrapped_surface *s;
    if (!out) return E_POINTER;
    if (!handle) return E_INVALIDARG;
    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, c, L"Windows.UI.Composition.CompositionSurface", wsurf_qi, NULL, wsurf_destroy);
    s->ISurface_iface.lpVtbl = &wsurf_vtbl;
    DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &s->handle, 0, FALSE, DUPLICATE_SAME_ACCESS);
    *out = &s->ISurface_iface;
    return S_OK;
}

/* CompositionVisualSurface */
struct comp_visual_surface
{
    struct comp_object base;
    ICompositionVisualSurface IVSurface_iface;
    ICompositionSurface ISurface_iface;
    IVisual *source_visual;
    Vector2 source_offset, source_size;
};
static inline struct comp_visual_surface *vsurf_from_i(ICompositionVisualSurface *i) { return CONTAINING_RECORD(i, struct comp_visual_surface, IVSurface_iface); }
static inline struct comp_visual_surface *vsurf_from_s(ICompositionSurface *i) { return CONTAINING_RECORD(i, struct comp_visual_surface, ISurface_iface); }

static HRESULT WINAPI vsurf_QI(ICompositionVisualSurface *i, REFIID iid, void **o) { return comp_object_qi(&vsurf_from_i(i)->base, iid, o); }
static ULONG WINAPI vsurf_AddRef(ICompositionVisualSurface *i) { return comp_object_addref(&vsurf_from_i(i)->base); }
static ULONG WINAPI vsurf_Release(ICompositionVisualSurface *i) { return comp_object_release(&vsurf_from_i(i)->base); }
static HRESULT WINAPI vsurf_GetIids(ICompositionVisualSurface *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionVisualSurface, &IID_ICompositionSurface }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI vsurf_GetRuntimeClassName(ICompositionVisualSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&vsurf_from_i(i)->base, n); }
static HRESULT WINAPI vsurf_GetTrustLevel(ICompositionVisualSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&vsurf_from_i(i)->base, t); }
static HRESULT WINAPI vsurf_get_SourceVisual(ICompositionVisualSurface *i, IVisual **v) { struct comp_visual_surface *s = vsurf_from_i(i); *v = s->source_visual; if (*v) IVisual_AddRef(*v); return S_OK; }
static HRESULT WINAPI vsurf_put_SourceVisual(ICompositionVisualSurface *i, IVisual *v) { struct comp_visual_surface *s = vsurf_from_i(i); if (s->source_visual) IVisual_Release(s->source_visual); s->source_visual = v; if (v) IVisual_AddRef(v); return S_OK; }
static HRESULT WINAPI vsurf_get_SourceOffset(ICompositionVisualSurface *i, Vector2 *v) { *v = vsurf_from_i(i)->source_offset; return S_OK; }
static HRESULT WINAPI vsurf_put_SourceOffset(ICompositionVisualSurface *i, Vector2 v) { vsurf_from_i(i)->source_offset = v; return S_OK; }
static HRESULT WINAPI vsurf_get_SourceSize(ICompositionVisualSurface *i, Vector2 *v) { *v = vsurf_from_i(i)->source_size; return S_OK; }
static HRESULT WINAPI vsurf_put_SourceSize(ICompositionVisualSurface *i, Vector2 v) { vsurf_from_i(i)->source_size = v; return S_OK; }
static const ICompositionVisualSurfaceVtbl vsurf_vtbl = { vsurf_QI, vsurf_AddRef, vsurf_Release, vsurf_GetIids, vsurf_GetRuntimeClassName, vsurf_GetTrustLevel, vsurf_get_SourceVisual, vsurf_put_SourceVisual, vsurf_get_SourceOffset, vsurf_put_SourceOffset, vsurf_get_SourceSize, vsurf_put_SourceSize };

static HRESULT WINAPI vsurf_s_QI(ICompositionSurface *i, REFIID iid, void **o) { return comp_object_qi(&vsurf_from_s(i)->base, iid, o); }
static ULONG WINAPI vsurf_s_AddRef(ICompositionSurface *i) { return comp_object_addref(&vsurf_from_s(i)->base); }
static ULONG WINAPI vsurf_s_Release(ICompositionSurface *i) { return comp_object_release(&vsurf_from_s(i)->base); }
static HRESULT WINAPI vsurf_s_GetIids(ICompositionSurface *i, ULONG *c, IID **ids) { return vsurf_GetIids(&vsurf_from_s(i)->IVSurface_iface, c, ids); }
static HRESULT WINAPI vsurf_s_GetRuntimeClassName(ICompositionSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&vsurf_from_s(i)->base, n); }
static HRESULT WINAPI vsurf_s_GetTrustLevel(ICompositionSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&vsurf_from_s(i)->base, t); }
static const ICompositionSurfaceVtbl vsurf_s_vtbl = { vsurf_s_QI, vsurf_s_AddRef, vsurf_s_Release, vsurf_s_GetIids, vsurf_s_GetRuntimeClassName, vsurf_s_GetTrustLevel };

static HRESULT vsurf_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_visual_surface *s = CONTAINING_RECORD(obj, struct comp_visual_surface, base);
    if (IsEqualGUID(iid, &IID_ICompositionVisualSurface)) { *out = &s->IVSurface_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionSurface)) { *out = &s->ISurface_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void vsurf_destroy(struct comp_object *obj)
{
    struct comp_visual_surface *s = CONTAINING_RECORD(obj, struct comp_visual_surface, base);
    if (s->source_visual) IVisual_Release(s->source_visual);
}

HRESULT comp_visual_surface_create(struct comp_compositor *c, ICompositionVisualSurface **out)
{
    struct comp_visual_surface *s;
    if (!out) return E_POINTER;
    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, c, RuntimeClass_Windows_UI_Composition_CompositionVisualSurface, vsurf_qi, NULL, vsurf_destroy);
    s->IVSurface_iface.lpVtbl = &vsurf_vtbl;
    s->ISurface_iface.lpVtbl = &vsurf_s_vtbl;
    *out = &s->IVSurface_iface;
    return S_OK;
}

/* CompositionTexture */
struct comp_texture
{
    struct comp_object base;
    ICompositionTexture ITexture_iface;
    ICompositionSurface ISurface_iface;
    IUnknown *d3d_texture;
    DirectXAlphaMode alpha_mode;
    RectInt32 source_rect;
};
static inline struct comp_texture *tex_from_i(ICompositionTexture *i) { return CONTAINING_RECORD(i, struct comp_texture, ITexture_iface); }
static inline struct comp_texture *tex_from_s(ICompositionSurface *i) { return CONTAINING_RECORD(i, struct comp_texture, ISurface_iface); }

static HRESULT WINAPI tex_QI(ICompositionTexture *i, REFIID iid, void **o) { return comp_object_qi(&tex_from_i(i)->base, iid, o); }
static ULONG WINAPI tex_AddRef(ICompositionTexture *i) { return comp_object_addref(&tex_from_i(i)->base); }
static ULONG WINAPI tex_Release(ICompositionTexture *i) { return comp_object_release(&tex_from_i(i)->base); }
static HRESULT WINAPI tex_GetIids(ICompositionTexture *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionTexture, &IID_ICompositionSurface }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI tex_GetRuntimeClassName(ICompositionTexture *i, HSTRING *n) { return comp_object_get_runtime_class_name(&tex_from_i(i)->base, n); }
static HRESULT WINAPI tex_GetTrustLevel(ICompositionTexture *i, TrustLevel *t) { return comp_object_get_trust_level(&tex_from_i(i)->base, t); }
static HRESULT WINAPI tex_get_AlphaMode(ICompositionTexture *i, DirectXAlphaMode *v) { *v = tex_from_i(i)->alpha_mode; return S_OK; }
static HRESULT WINAPI tex_put_AlphaMode(ICompositionTexture *i, DirectXAlphaMode v) { tex_from_i(i)->alpha_mode = v; return S_OK; }
static HRESULT WINAPI tex_get_SourceRect(ICompositionTexture *i, RectInt32 *v) { *v = tex_from_i(i)->source_rect; return S_OK; }
static HRESULT WINAPI tex_put_SourceRect(ICompositionTexture *i, RectInt32 v) { tex_from_i(i)->source_rect = v; return S_OK; }
static const ICompositionTextureVtbl tex_vtbl = { tex_QI, tex_AddRef, tex_Release, tex_GetIids, tex_GetRuntimeClassName, tex_GetTrustLevel, tex_get_AlphaMode, tex_put_AlphaMode, tex_get_SourceRect, tex_put_SourceRect };

static HRESULT WINAPI tex_s_QI(ICompositionSurface *i, REFIID iid, void **o) { return comp_object_qi(&tex_from_s(i)->base, iid, o); }
static ULONG WINAPI tex_s_AddRef(ICompositionSurface *i) { return comp_object_addref(&tex_from_s(i)->base); }
static ULONG WINAPI tex_s_Release(ICompositionSurface *i) { return comp_object_release(&tex_from_s(i)->base); }
static HRESULT WINAPI tex_s_GetIids(ICompositionSurface *i, ULONG *c, IID **ids) { return tex_GetIids(&tex_from_s(i)->ITexture_iface, c, ids); }
static HRESULT WINAPI tex_s_GetRuntimeClassName(ICompositionSurface *i, HSTRING *n) { return comp_object_get_runtime_class_name(&tex_from_s(i)->base, n); }
static HRESULT WINAPI tex_s_GetTrustLevel(ICompositionSurface *i, TrustLevel *t) { return comp_object_get_trust_level(&tex_from_s(i)->base, t); }
static const ICompositionSurfaceVtbl tex_s_vtbl = { tex_s_QI, tex_s_AddRef, tex_s_Release, tex_s_GetIids, tex_s_GetRuntimeClassName, tex_s_GetTrustLevel };

static HRESULT tex_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_texture *t = CONTAINING_RECORD(obj, struct comp_texture, base);
    if (IsEqualGUID(iid, &IID_ICompositionTexture)) { *out = &t->ITexture_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionSurface)) { *out = &t->ISurface_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void tex_destroy(struct comp_object *obj)
{
    struct comp_texture *t = CONTAINING_RECORD(obj, struct comp_texture, base);
    if (t->d3d_texture) IUnknown_Release(t->d3d_texture);
}

HRESULT comp_texture_create(struct comp_compositor *c, IUnknown *d3d_texture, ICompositionTexture **out)
{
    struct comp_texture *t;
    if (!out) return E_POINTER;
    if (!d3d_texture) return E_INVALIDARG;
    t = calloc(1, sizeof(*t));
    if (!t) return E_OUTOFMEMORY;
    comp_object_init(&t->base, c, RuntimeClass_Windows_UI_Composition_CompositionTexture, tex_qi, NULL, tex_destroy);
    t->ITexture_iface.lpVtbl = &tex_vtbl;
    t->ISurface_iface.lpVtbl = &tex_s_vtbl;
    t->d3d_texture = d3d_texture;
    IUnknown_AddRef(d3d_texture);
    *out = &t->ITexture_iface;
    return S_OK;
}
