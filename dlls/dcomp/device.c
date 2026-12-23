/*
 * DirectComposition COM API & WinRT Activation Entry Points (dcomp.dll)
 *
 * Copyright 2020 Nikolay Sivov for CodeWeavers
 * Copyright 2026 Wine Project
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

#include "initguid.h"
#include "private.h"
#include "dcomp.h"

WINE_DEFAULT_DEBUG_CHANNEL(dcomp);

LONG dcomp_module_ref;

#define DCOMP_FRAME_RATE_HZ 60
#define DCOMP_FRAME_PERIOD_MS 16

typedef ULONG64 COMPOSITION_FRAME_ID;

typedef enum COMPOSITION_FRAME_ID_TYPE
{
    COMPOSITION_FRAME_ID_CREATED = 0,
    COMPOSITION_FRAME_ID_CONFIRMED = 1,
    COMPOSITION_FRAME_ID_COMPLETED = 2,
} COMPOSITION_FRAME_ID_TYPE;

typedef struct COMPOSITION_FRAME_STATS
{
    UINT64 startTime;
    UINT64 targetTime;
    UINT64 framePeriod;
} COMPOSITION_FRAME_STATS;

typedef struct COMPOSITION_TARGET_ID
{
    LUID displayAdapterLuid;
    LUID renderAdapterLuid;
    UINT vidPnSourceId;
    UINT vidPnTargetId;
    UINT uniqueId;
} COMPOSITION_TARGET_ID;

typedef struct COMPOSITION_STATS
{
    UINT presentCount;
    UINT refreshCount;
    UINT virtualRefreshCount;
    UINT64 time;
} COMPOSITION_STATS;

typedef struct COMPOSITION_TARGET_STATS
{
    UINT outstandingPresents;
    UINT64 presentTime;
    UINT64 vblankDuration;
    COMPOSITION_STATS presentedStats;
    COMPOSITION_STATS completedStats;
} COMPOSITION_TARGET_STATS;

static LONG dcomp_internal_flags;

#define DCOMP_SHARED_HANDLE_MAGIC 0x44435348

struct dcomp_shared_handle_data
{
    DWORD magic;
    UINT64 hwnd_val;
};

static CRITICAL_SECTION dcomp_tree_cs;
static CRITICAL_SECTION_DEBUG dcomp_tree_cs_debug =
{
    0, 0, &dcomp_tree_cs,
    { &dcomp_tree_cs_debug.ProcessLocksList, &dcomp_tree_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": dcomp_tree_cs") }
};
static CRITICAL_SECTION dcomp_tree_cs = { &dcomp_tree_cs_debug, -1, 0, 0, 0, 0 };

static struct dcomp_shared_handle_data *dcomp_map_shared_handle(HANDLE h)
{
    struct dcomp_shared_handle_data *data;
    if (!h) return NULL;
    data = MapViewOfFile(h, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(*data));
    if (!data) return NULL;
    if (data->magic != DCOMP_SHARED_HANDLE_MAGIC)
    {
        UnmapViewOfFile(data);
        return NULL;
    }
    return data;
}

static UINT64 dcomp_get_qpc_now(UINT64 *freq_out)
{
    LARGE_INTEGER freq, now;

    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0)
        freq.QuadPart = 10000000;
    if (!QueryPerformanceCounter(&now))
        now.QuadPart = 0;

    if (freq_out)
        *freq_out = (UINT64)freq.QuadPart;
    return (UINT64)now.QuadPart;
}

/* =========================================================================
 * DirectComposition COM Objects: Visual, Target, Surface, Device
 * ========================================================================= */

struct dcomp_device;
struct dcomp_target;
struct dcomp_surface;

static const GUID IID_IDCompositionVisualPartner =
        {0x2c4eef28, 0x1bc0, 0x4736, {0xb7, 0xdd, 0xb6, 0x26, 0x92, 0xf9, 0xbd, 0x67}};

struct dcomp_visual
{
    IDCompositionVisual2 IDCompositionVisual2_iface;
    IUnknown IVisualPartner_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    struct list sibling_entry;
    struct dcomp_visual *parent;
    struct dcomp_target *owner_target;
    struct dcomp_shared_handle_data *shared_data;
    struct list children;
    FLOAT offset_x, offset_y;
    D2D_MATRIX_3X2_F matrix;
    IDCompositionTransform *transform;
    IDCompositionVisual *transform_parent;
    IDCompositionEffect *effect;
    IDCompositionClip *clip;
    D2D_RECT_F clip_rect;
    BOOL has_clip_rect;
    IUnknown *content;
    HANDLE input_sink;
    enum DCOMPOSITION_BITMAP_INTERPOLATION_MODE interp_mode;
    enum DCOMPOSITION_BORDER_MODE border_mode;
    enum DCOMPOSITION_COMPOSITE_MODE composite_mode;
    enum DCOMPOSITION_OPACITY_MODE opacity_mode;
    enum DCOMPOSITION_BACKFACE_VISIBILITY backface_visibility;
};

static inline struct dcomp_visual *dvis_from_i(IDCompositionVisual2 *i)
{
    return CONTAINING_RECORD(i, struct dcomp_visual, IDCompositionVisual2_iface);
}

static inline struct dcomp_visual *dvis_from_p(IUnknown *i)
{
    return CONTAINING_RECORD(i, struct dcomp_visual, IVisualPartner_iface);
}

static const IDCompositionVisual2Vtbl dcomp_visual_vtbl;
static const IDCompositionVirtualSurfaceVtbl dcomp_surface_vtbl;

static struct dcomp_surface *dcomp_surface_from_unk(IUnknown *unk);
static void dcomp_surface_attach_visual(IUnknown *unk, struct dcomp_visual *v);
static void dcomp_surface_detach_visual(IUnknown *unk, struct dcomp_visual *v);
static void dcomp_visual_sync_input_sinks(struct dcomp_visual *v, HWND resolved_hwnd, int depth);

static struct dcomp_visual *dvis_from_v1(IDCompositionVisual *i)
{
    if (!i || i->lpVtbl != (const IDCompositionVisualVtbl *)&dcomp_visual_vtbl)
        return NULL;
    return CONTAINING_RECORD((IDCompositionVisual2 *)i, struct dcomp_visual, IDCompositionVisual2_iface);
}

static HRESULT WINAPI dvis_QI(IDCompositionVisual2 *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IDCompositionVisual) ||
        IsEqualGUID(iid, &IID_IDCompositionVisual2))
    {
        *out = iface;
        IDCompositionVisual2_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDCompositionVisualPartner))
    {
        *out = &dvis_from_i(iface)->IVisualPartner_iface;
        IDCompositionVisual2_AddRef(iface);
        return S_OK;
    }
    FIXME("dvis_QI: %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI dvis_AddRef(IDCompositionVisual2 *iface)
{
    return InterlockedIncrement(&dvis_from_i(iface)->ref);
}

static HRESULT WINAPI dvis_RemoveAllVisuals(IDCompositionVisual2 *iface);

static ULONG WINAPI dvis_Release(IDCompositionVisual2 *iface)
{
    struct dcomp_visual *v = dvis_from_i(iface);
    ULONG ref = InterlockedDecrement(&v->ref);
    if (!ref)
    {
        dvis_RemoveAllVisuals(iface);
        if (v->transform) IDCompositionTransform_Release(v->transform);
        if (v->transform_parent) IDCompositionVisual_Release(v->transform_parent);
        if (v->effect) IDCompositionEffect_Release(v->effect);
        if (v->clip) IDCompositionClip_Release(v->clip);
        if (v->content)
        {
            EnterCriticalSection(&dcomp_tree_cs);
            dcomp_surface_detach_visual(v->content, v);
            LeaveCriticalSection(&dcomp_tree_cs);
            IUnknown_Release(v->content);
        }
        if (v->shared_data) UnmapViewOfFile(v->shared_data);
        DeleteCriticalSection(&v->cs);
        dcomp_module_unlock();
        free(v);
    }
    return ref;
}

static HRESULT WINAPI dvis_SetOffsetX_Anim(IDCompositionVisual2 *i, IDCompositionAnimation *a) { return S_OK; }
static HRESULT WINAPI dvis_SetOffsetX(IDCompositionVisual2 *i, float x) { dvis_from_i(i)->offset_x = x; return S_OK; }
static HRESULT WINAPI dvis_SetOffsetY_Anim(IDCompositionVisual2 *i, IDCompositionAnimation *a) { return S_OK; }
static HRESULT WINAPI dvis_SetOffsetY(IDCompositionVisual2 *i, float y) { dvis_from_i(i)->offset_y = y; return S_OK; }
static HRESULT WINAPI dvis_SetTransform_Obj(IDCompositionVisual2 *i, IDCompositionTransform *t)
{
    struct dcomp_visual *v = dvis_from_i(i);
    if (v->transform) IDCompositionTransform_Release(v->transform);
    v->transform = t;
    if (t) IDCompositionTransform_AddRef(t);
    return S_OK;
}
static HRESULT WINAPI dvis_SetTransform(IDCompositionVisual2 *i, const D2D_MATRIX_3X2_F *m)
{
    if (!m) return E_INVALIDARG;
    dvis_from_i(i)->matrix = *m;
    return S_OK;
}
static HRESULT WINAPI dvis_SetTransformParent(IDCompositionVisual2 *i, IDCompositionVisual *p)
{
    struct dcomp_visual *v = dvis_from_i(i);
    if (v->transform_parent) IDCompositionVisual_Release(v->transform_parent);
    v->transform_parent = p;
    if (p) IDCompositionVisual_AddRef(p);
    return S_OK;
}
static HRESULT WINAPI dvis_SetEffect(IDCompositionVisual2 *i, IDCompositionEffect *e)
{
    struct dcomp_visual *v = dvis_from_i(i);
    if (v->effect) IDCompositionEffect_Release(v->effect);
    v->effect = e;
    if (e) IDCompositionEffect_AddRef(e);
    return S_OK;
}
static HRESULT WINAPI dvis_SetBitmapInterp(IDCompositionVisual2 *i, enum DCOMPOSITION_BITMAP_INTERPOLATION_MODE m) { dvis_from_i(i)->interp_mode = m; return S_OK; }
static HRESULT WINAPI dvis_SetBorderMode(IDCompositionVisual2 *i, enum DCOMPOSITION_BORDER_MODE m) { dvis_from_i(i)->border_mode = m; return S_OK; }
static HRESULT WINAPI dvis_SetClip_Obj(IDCompositionVisual2 *i, IDCompositionClip *c)
{
    struct dcomp_visual *v = dvis_from_i(i);
    if (v->clip) IDCompositionClip_Release(v->clip);
    v->clip = c;
    if (c) IDCompositionClip_AddRef(c);
    v->has_clip_rect = FALSE;
    return S_OK;
}
static HRESULT WINAPI dvis_SetClip(IDCompositionVisual2 *i, const D2D_RECT_F *r)
{
    struct dcomp_visual *v = dvis_from_i(i);
    if (!r) return E_INVALIDARG;
    if (v->clip) { IDCompositionClip_Release(v->clip); v->clip = NULL; }
    v->clip_rect = *r;
    v->has_clip_rect = TRUE;
    return S_OK;
}
static HRESULT WINAPI dvis_SetContent(IDCompositionVisual2 *i, IUnknown *content)
{
    struct dcomp_visual *v = dvis_from_i(i);
    IUnknown *old;
    if (content)
    {
        IUnknown *probe = NULL;
        BOOL is_surf, is_sc;
        is_surf = SUCCEEDED(IUnknown_QueryInterface(content, &IID_IDCompositionSurface, (void **)&probe));
        if (probe) { IUnknown_Release(probe); probe = NULL; }
        is_sc = SUCCEEDED(IUnknown_QueryInterface(content, &IID_IDXGISwapChain, (void **)&probe));
        if (probe) { IUnknown_Release(probe); probe = NULL; }
        FIXME("visual %p, content %p (is_dcomp_surface=%d, is_swapchain=%d).\n", i, content, is_surf, is_sc);
    }
    else
        TRACE("visual %p, content NULL.\n", i);
    EnterCriticalSection(&dcomp_tree_cs);
    EnterCriticalSection(&v->cs);
    old = v->content;
    if (old)
        dcomp_surface_detach_visual(old, v);
    v->content = content;
    if (content)
    {
        IUnknown_AddRef(content);
        dcomp_surface_attach_visual(content, v);
    }
    LeaveCriticalSection(&v->cs);
    LeaveCriticalSection(&dcomp_tree_cs);
    if (old) IUnknown_Release(old);
    return S_OK;
}
static HRESULT WINAPI dvis_AddVisual(IDCompositionVisual2 *iface, IDCompositionVisual *child_i,
        BOOL insert_above, IDCompositionVisual *ref_i)
{
    struct dcomp_visual *parent = dvis_from_i(iface);
    struct dcomp_visual *child = dvis_from_v1(child_i);
    struct dcomp_visual *ref_vis = ref_i ? dvis_from_v1(ref_i) : NULL;

    if (!child || child == parent)
        return E_INVALIDARG;
    if (ref_i && !ref_vis)
        return E_INVALIDARG;

    FIXME("parent %p, child %p, above %d, ref %p.\n", iface, child_i, insert_above, ref_i);

    EnterCriticalSection(&parent->cs);
    if (child->parent || (ref_vis && ref_vis->parent != parent))
    {
        LeaveCriticalSection(&parent->cs);
        return E_INVALIDARG;
    }
    child->parent = parent;
    IDCompositionVisual2_AddRef(&child->IDCompositionVisual2_iface);
    if (!ref_vis)
    {
        if (insert_above) list_add_tail(&parent->children, &child->sibling_entry);
        else list_add_head(&parent->children, &child->sibling_entry);
    }
    else
    {
        if (insert_above) list_add_after(&ref_vis->sibling_entry, &child->sibling_entry);
        else list_add_before(&ref_vis->sibling_entry, &child->sibling_entry);
    }
    LeaveCriticalSection(&parent->cs);
    EnterCriticalSection(&dcomp_tree_cs);
    dcomp_visual_sync_input_sinks(child, NULL, 0);
    LeaveCriticalSection(&dcomp_tree_cs);
    return S_OK;
}

static HRESULT WINAPI dvis_RemoveVisual(IDCompositionVisual2 *iface, IDCompositionVisual *child_i)
{
    struct dcomp_visual *parent = dvis_from_i(iface);
    struct dcomp_visual *child = dvis_from_v1(child_i);

    if (!child) return E_INVALIDARG;
    EnterCriticalSection(&parent->cs);
    if (child->parent != parent)
    {
        LeaveCriticalSection(&parent->cs);
        return E_INVALIDARG;
    }
    list_remove(&child->sibling_entry);
    child->parent = NULL;
    LeaveCriticalSection(&parent->cs);
    IDCompositionVisual2_Release(&child->IDCompositionVisual2_iface);
    return S_OK;
}

static HRESULT WINAPI dvis_RemoveAllVisuals(IDCompositionVisual2 *iface)
{
    struct dcomp_visual *parent = dvis_from_i(iface);
    struct dcomp_visual *cur, *next;
    struct list detached = LIST_INIT(detached);

    EnterCriticalSection(&parent->cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &parent->children, struct dcomp_visual, sibling_entry)
    {
        list_remove(&cur->sibling_entry);
        cur->parent = NULL;
        list_add_tail(&detached, &cur->sibling_entry);
    }
    LeaveCriticalSection(&parent->cs);

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &detached, struct dcomp_visual, sibling_entry)
    {
        list_remove(&cur->sibling_entry);
        IDCompositionVisual2_Release(&cur->IDCompositionVisual2_iface);
    }
    return S_OK;
}

static HRESULT WINAPI dvis_SetCompositeMode(IDCompositionVisual2 *i, enum DCOMPOSITION_COMPOSITE_MODE m) { dvis_from_i(i)->composite_mode = m; return S_OK; }
static HRESULT WINAPI dvis_SetOpacityMode(IDCompositionVisual2 *i, enum DCOMPOSITION_OPACITY_MODE m) { dvis_from_i(i)->opacity_mode = m; return S_OK; }
static HRESULT WINAPI dvis_SetBackFaceVis(IDCompositionVisual2 *i, enum DCOMPOSITION_BACKFACE_VISIBILITY v) { dvis_from_i(i)->backface_visibility = v; return S_OK; }

static const IDCompositionVisual2Vtbl dcomp_visual_vtbl =
{
    dvis_QI, dvis_AddRef, dvis_Release,
    dvis_SetOffsetX_Anim, dvis_SetOffsetX,
    dvis_SetOffsetY_Anim, dvis_SetOffsetY,
    dvis_SetTransform_Obj, dvis_SetTransform,
    dvis_SetTransformParent, dvis_SetEffect,
    dvis_SetBitmapInterp, dvis_SetBorderMode,
    dvis_SetClip_Obj, dvis_SetClip,
    dvis_SetContent, dvis_AddVisual, dvis_RemoveVisual, dvis_RemoveAllVisuals,
    dvis_SetCompositeMode, dvis_SetOpacityMode, dvis_SetBackFaceVis,
};

static HRESULT WINAPI dvisp_QI(IUnknown *i, REFIID iid, void **o)
{
    return dvis_QI(&dvis_from_p(i)->IDCompositionVisual2_iface, iid, o);
}
static ULONG WINAPI dvisp_AddRef(IUnknown *i)
{
    return dvis_AddRef(&dvis_from_p(i)->IDCompositionVisual2_iface);
}
static ULONG WINAPI dvisp_Release(IUnknown *i)
{
    return dvis_Release(&dvis_from_p(i)->IDCompositionVisual2_iface);
}

#define DEFINE_DVISP_SLOT(n) \
static HRESULT WINAPI dvisp_slot##n(IUnknown *i, void *a1, void *a2, void *a3, void *a4) \
{ \
    FIXME("dvisp slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4); \
    return S_OK; \
}

DEFINE_DVISP_SLOT(3)  DEFINE_DVISP_SLOT(4)  DEFINE_DVISP_SLOT(5)  DEFINE_DVISP_SLOT(6)
DEFINE_DVISP_SLOT(7)  DEFINE_DVISP_SLOT(8)  DEFINE_DVISP_SLOT(9)  DEFINE_DVISP_SLOT(10)
DEFINE_DVISP_SLOT(11) DEFINE_DVISP_SLOT(12) DEFINE_DVISP_SLOT(13) DEFINE_DVISP_SLOT(14)
DEFINE_DVISP_SLOT(15) DEFINE_DVISP_SLOT(16) DEFINE_DVISP_SLOT(17) DEFINE_DVISP_SLOT(18)
DEFINE_DVISP_SLOT(19) DEFINE_DVISP_SLOT(20) DEFINE_DVISP_SLOT(21) DEFINE_DVISP_SLOT(22)
DEFINE_DVISP_SLOT(23) DEFINE_DVISP_SLOT(24) DEFINE_DVISP_SLOT(25) DEFINE_DVISP_SLOT(26)
DEFINE_DVISP_SLOT(27) DEFINE_DVISP_SLOT(28) DEFINE_DVISP_SLOT(29) DEFINE_DVISP_SLOT(30)
DEFINE_DVISP_SLOT(31) DEFINE_DVISP_SLOT(32) DEFINE_DVISP_SLOT(33) DEFINE_DVISP_SLOT(34)
static HRESULT WINAPI dvisp_slot35(IUnknown *i, void *a1, void *a2, void *a3, void *a4)
{
    struct dcomp_visual *v = dvis_from_p(i);
    TRACE("dvisp SetInputSink visual=%p handle=%p (%p, %p, %p).\n", v, a1, a2, a3, a4);
    EnterCriticalSection(&dcomp_tree_cs);
    v->input_sink = (HANDLE)a1;
    dcomp_visual_sync_input_sinks(v, NULL, 0);
    LeaveCriticalSection(&dcomp_tree_cs);
    return S_OK;
}
DEFINE_DVISP_SLOT(36) DEFINE_DVISP_SLOT(37) DEFINE_DVISP_SLOT(38)
DEFINE_DVISP_SLOT(39) DEFINE_DVISP_SLOT(40) DEFINE_DVISP_SLOT(41) DEFINE_DVISP_SLOT(42)
DEFINE_DVISP_SLOT(43) DEFINE_DVISP_SLOT(44) DEFINE_DVISP_SLOT(45) DEFINE_DVISP_SLOT(46)

static const struct
{
    HRESULT (WINAPI *QueryInterface)(IUnknown *i, REFIID iid, void **o);
    ULONG (WINAPI *AddRef)(IUnknown *i);
    ULONG (WINAPI *Release)(IUnknown *i);
    HRESULT (WINAPI *slots[44])(IUnknown *i, void *a1, void *a2, void *a3, void *a4);
} dcomp_visual_partner_vtbl =
{
    dvisp_QI, dvisp_AddRef, dvisp_Release,
    {
        dvisp_slot3,  dvisp_slot4,  dvisp_slot5,  dvisp_slot6,  dvisp_slot7,  dvisp_slot8,  dvisp_slot9,  dvisp_slot10,
        dvisp_slot11, dvisp_slot12, dvisp_slot13, dvisp_slot14, dvisp_slot15, dvisp_slot16, dvisp_slot17, dvisp_slot18,
        dvisp_slot19, dvisp_slot20, dvisp_slot21, dvisp_slot22, dvisp_slot23, dvisp_slot24, dvisp_slot25, dvisp_slot26,
        dvisp_slot27, dvisp_slot28, dvisp_slot29, dvisp_slot30, dvisp_slot31, dvisp_slot32, dvisp_slot33, dvisp_slot34,
        dvisp_slot35, dvisp_slot36, dvisp_slot37, dvisp_slot38, dvisp_slot39, dvisp_slot40, dvisp_slot41, dvisp_slot42,
        dvisp_slot43, dvisp_slot44, dvisp_slot45, dvisp_slot46,
    }
};

static HRESULT dcomp_visual_create(IDCompositionVisual2 **out)
{
    struct dcomp_visual *v;
    if (!out) return E_POINTER;
    v = calloc(1, sizeof(*v));
    if (!v) return E_OUTOFMEMORY;
    v->IDCompositionVisual2_iface.lpVtbl = &dcomp_visual_vtbl;
    v->IVisualPartner_iface.lpVtbl = (const IUnknownVtbl *)&dcomp_visual_partner_vtbl;
    v->ref = 1;
    v->matrix._11 = 1.0f;
    v->matrix._22 = 1.0f;
    v->interp_mode = DCOMPOSITION_BITMAP_INTERPOLATION_MODE_INHERIT;
    v->border_mode = DCOMPOSITION_BORDER_MODE_INHERIT;
    v->composite_mode = DCOMPOSITION_COMPOSITE_MODE_INHERIT;
    v->opacity_mode = DCOMPOSITION_OPACITY_MODE_INHERIT;
    v->backface_visibility = DCOMPOSITION_BACKFACE_VISIBILITY_INHERIT;
    InitializeCriticalSection(&v->cs);
    list_init(&v->children);
    dcomp_module_lock();
    *out = &v->IDCompositionVisual2_iface;
    return S_OK;
}

/* DirectComposition Target */
struct dcomp_target
{
    IDCompositionTarget IDCompositionTarget_iface;
    LONG ref;
    struct dcomp_device *device;
    struct list device_entry;
    HWND hwnd;
    struct dcomp_shared_handle_data *shared_data;
    BOOL topmost;
    IDCompositionVisual *root;
};

/* DirectComposition Surface / VirtualSurface */
struct dcomp_surface
{
    IDCompositionVirtualSurface IDCompositionVirtualSurface_iface;
    LONG ref;
    BOOL is_virtual;
    IUnknown *rendering_device;
    UINT width, height;
    DXGI_FORMAT format;
    DXGI_ALPHA_MODE alpha_mode;
    BOOL drawing;
    BOOL has_d2d_clip;
    ID3D11Texture2D *d3d_texture;
    ID3D11Texture2D *staging_tex;
    UINT staging_w, staging_h;
    DXGI_FORMAT staging_fmt;
    BYTE *dib_buf;
    size_t dib_buf_size;
    ID2D1DeviceContext *d2d_dc;
    struct dcomp_visual *visual;
};

static struct dcomp_surface *dcomp_surface_from_unk(IUnknown *unk)
{
    if (!unk || unk->lpVtbl != (const IUnknownVtbl *)&dcomp_surface_vtbl)
        return NULL;
    return CONTAINING_RECORD((IDCompositionVirtualSurface *)unk, struct dcomp_surface, IDCompositionVirtualSurface_iface);
}

static void dcomp_surface_attach_visual(IUnknown *unk, struct dcomp_visual *v)
{
    struct dcomp_surface *surf = dcomp_surface_from_unk(unk);
    if (surf)
        surf->visual = v;
}

static void dcomp_surface_detach_visual(IUnknown *unk, struct dcomp_visual *v)
{
    struct dcomp_surface *surf = dcomp_surface_from_unk(unk);
    if (surf && surf->visual == v)
        surf->visual = NULL;
}

static HWND dcomp_target_get_hwnd(struct dcomp_target *t)
{
    if (!t) return NULL;
    if (t->hwnd) return t->hwnd;
    if (t->shared_data && t->shared_data->hwnd_val)
        return (HWND)(ULONG_PTR)t->shared_data->hwnd_val;
    return NULL;
}

static HWND dcomp_visual_resolve_hwnd(struct dcomp_visual *v, int *out_x, int *out_y)
{
    int depth = 0;
    float ox = 0.0f, oy = 0.0f;
    struct dcomp_visual *cur = v;
    HWND found = NULL;

    while (cur && depth++ < 64)
    {
        ox += cur->offset_x + cur->matrix._31;
        oy += cur->offset_y + cur->matrix._32;
        if (!found)
        {
            if (cur->owner_target)
                found = dcomp_target_get_hwnd(cur->owner_target);
            if (!found && cur->shared_data && cur->shared_data->hwnd_val)
                found = (HWND)(ULONG_PTR)cur->shared_data->hwnd_val;
        }
        cur = cur->parent;
    }
    if (out_x) *out_x = (int)ox;
    if (out_y) *out_y = (int)oy;
    return found;
}

static void dcomp_visual_sync_input_sinks(struct dcomp_visual *v, HWND resolved_hwnd, int depth)
{
    struct dcomp_visual *child;
    HWND hwnd;

    if (!v || depth > 64) return;
    hwnd = resolved_hwnd ? resolved_hwnd : dcomp_visual_resolve_hwnd(v, NULL, NULL);
    if (!hwnd || !IsWindow(hwnd)) return;
    if (v->input_sink)
        SetPropW(hwnd, L"__wine_dcomp_input_sink", v->input_sink);
    LIST_FOR_EACH_ENTRY(child, &v->children, struct dcomp_visual, sibling_entry)
        dcomp_visual_sync_input_sinks(child, hwnd, depth + 1);
}

typedef int (WINAPI *pfn_StretchDIBits)(HDC, int, int, int, int, int, int, int, int,
        const void *, const BITMAPINFO *, UINT, DWORD);

static void dcomp_surface_present_to_hwnd(struct dcomp_surface *s, HWND hwnd, int vis_x, int vis_y)
{
    static pfn_StretchDIBits stretch_dibits;
    ID3D11Device *d3d_dev = NULL;
    ID3D11DeviceContext *d3d_ctx = NULL;
    D3D11_TEXTURE2D_DESC desc;
    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr;
    HDC hdc;
    BITMAPINFO bmi;
    RECT rc;
    UINT y, x, dst_stride, nonzero = 0;

    if (!s || !s->d3d_texture || !hwnd || !IsWindow(hwnd))
        return;

    if (!stretch_dibits)
    {
        HMODULE gdi = LoadLibraryW(L"gdi32.dll");
        if (gdi) stretch_dibits = (pfn_StretchDIBits)GetProcAddress(gdi, "StretchDIBits");
        if (!stretch_dibits) return;
    }

    ID3D11Texture2D_GetDesc(s->d3d_texture, &desc);
    if (!desc.Width || !desc.Height)
        return;

    ID3D11Texture2D_GetDevice(s->d3d_texture, &d3d_dev);
    if (!d3d_dev) return;
    ID3D11Device_GetImmediateContext(d3d_dev, &d3d_ctx);
    if (!d3d_ctx)
    {
        ID3D11Device_Release(d3d_dev);
        return;
    }

    if (!s->staging_tex || s->staging_w != desc.Width || s->staging_h != desc.Height || s->staging_fmt != desc.Format)
    {
        D3D11_TEXTURE2D_DESC sdesc = desc;
        if (s->staging_tex) { ID3D11Texture2D_Release(s->staging_tex); s->staging_tex = NULL; }
        sdesc.MipLevels = 1;
        sdesc.ArraySize = 1;
        sdesc.SampleDesc.Count = 1;
        sdesc.SampleDesc.Quality = 0;
        sdesc.Usage = D3D11_USAGE_STAGING;
        sdesc.BindFlags = 0;
        sdesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        sdesc.MiscFlags = 0;
        hr = ID3D11Device_CreateTexture2D(d3d_dev, &sdesc, NULL, &s->staging_tex);
        if (FAILED(hr))
        {
            WARN("CreateTexture2D staging failed hr=%#lx.\n", hr);
            ID3D11DeviceContext_Release(d3d_ctx);
            ID3D11Device_Release(d3d_dev);
            return;
        }
        s->staging_w = desc.Width;
        s->staging_h = desc.Height;
        s->staging_fmt = desc.Format;
    }

    ID3D11DeviceContext_CopyResource(d3d_ctx, (ID3D11Resource *)s->staging_tex, (ID3D11Resource *)s->d3d_texture);
    hr = ID3D11DeviceContext_Map(d3d_ctx, (ID3D11Resource *)s->staging_tex, 0, D3D11_MAP_READ, 0, &mapped);
    if (SUCCEEDED(hr))
    {
        dst_stride = desc.Width * 4;
        if (s->dib_buf_size < (size_t)dst_stride * desc.Height)
        {
            free(s->dib_buf);
            s->dib_buf_size = (size_t)dst_stride * desc.Height;
            s->dib_buf = malloc(s->dib_buf_size);
        }
        if (s->dib_buf)
        {
            BOOL swap_rb = (desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM ||
                            desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
                            desc.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS);
            BOOL composite_bg = (s->alpha_mode == DXGI_ALPHA_MODE_PREMULTIPLIED);
            const UINT bg_r = 243, bg_g = 243, bg_b = 243;
            for (y = 0; y < desc.Height; ++y)
            {
                const BYTE *src_row = (const BYTE *)mapped.pData + (size_t)y * mapped.RowPitch;
                BYTE *dst_row = s->dib_buf + (size_t)y * dst_stride;
                for (x = 0; x < desc.Width; ++x)
                {
                    BYTE r = swap_rb ? src_row[x * 4 + 0] : src_row[x * 4 + 2];
                    BYTE g = src_row[x * 4 + 1];
                    BYTE b = swap_rb ? src_row[x * 4 + 2] : src_row[x * 4 + 0];
                    BYTE a = src_row[x * 4 + 3];
                    if (r | g | b) nonzero++;
                    if (composite_bg && a < 255)
                    {
                        UINT inv_a = 255 - a;
                        UINT cr = r + (bg_r * inv_a + 127) / 255;
                        UINT cg = g + (bg_g * inv_a + 127) / 255;
                        UINT cb = b + (bg_b * inv_a + 127) / 255;
                        r = cr > 255 ? 255 : (BYTE)cr;
                        g = cg > 255 ? 255 : (BYTE)cg;
                        b = cb > 255 ? 255 : (BYTE)cb;
                    }
                    dst_row[x * 4 + 0] = b;
                    dst_row[x * 4 + 1] = g;
                    dst_row[x * 4 + 2] = r;
                    dst_row[x * 4 + 3] = 255;
                }
            }

            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
            bmi.bmiHeader.biWidth = (LONG)desc.Width;
            bmi.bmiHeader.biHeight = -(LONG)desc.Height;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;

            GetClientRect(hwnd, &rc);
            TRACE("presenting surface %p (%ux%u fmt=%u alpha=%u) -> hwnd %p at (%d,%d) (nz=%u).\n",
                    s, desc.Width, desc.Height, desc.Format, s->alpha_mode, hwnd, vis_x, vis_y, nonzero);
            {
                HWND root = GetAncestor(hwnd, GA_ROOT);
                int dst_w = (int)desc.Width;
                int dst_h = (int)desc.Height;
                if (root && root != hwnd)
                {
                    POINT pt = {vis_x, vis_y};
                    HDC rhdc;
                    MapWindowPoints(hwnd, root, &pt, 1);
                    rhdc = GetDCEx(root, NULL, DCX_CACHE);
                    if (rhdc)
                    {
                        stretch_dibits(rhdc, pt.x, pt.y, dst_w, dst_h, 0, 0, desc.Width, desc.Height,
                                s->dib_buf, &bmi, DIB_RGB_COLORS, SRCCOPY);
                        ReleaseDC(root, rhdc);
                    }
                }
                hdc = GetDC(hwnd);
                if (hdc)
                {
                    stretch_dibits(hdc, vis_x, vis_y, dst_w, dst_h, 0, 0, desc.Width, desc.Height,
                            s->dib_buf, &bmi, DIB_RGB_COLORS, SRCCOPY);
                    ReleaseDC(hwnd, hdc);
                }
            }
        }
        ID3D11DeviceContext_Unmap(d3d_ctx, (ID3D11Resource *)s->staging_tex, 0);
    }

    ID3D11DeviceContext_Release(d3d_ctx);
    ID3D11Device_Release(d3d_dev);
}

static inline struct dcomp_surface *dsurf_com_from_i(IDCompositionVirtualSurface *i)
{
    return CONTAINING_RECORD(i, struct dcomp_surface, IDCompositionVirtualSurface_iface);
}

static HRESULT WINAPI dcomsurf_QI(IDCompositionVirtualSurface *i, REFIID iid, void **o)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionSurface) ||
        (s->is_virtual && IsEqualGUID(iid, &IID_IDCompositionVirtualSurface)))
    { *o = i; InterlockedIncrement(&s->ref); return S_OK; }
    FIXME("dcomsurf_QI: %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG WINAPI dcomsurf_AddRef(IDCompositionVirtualSurface *i) { return InterlockedIncrement(&dsurf_com_from_i(i)->ref); }
static ULONG WINAPI dcomsurf_Release(IDCompositionVirtualSurface *i)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    ULONG ref = InterlockedDecrement(&s->ref);
    if (!ref)
    {
        EnterCriticalSection(&dcomp_tree_cs);
        s->visual = NULL;
        LeaveCriticalSection(&dcomp_tree_cs);
        if (s->d2d_dc) ID2D1DeviceContext_Release(s->d2d_dc);
        if (s->staging_tex) ID3D11Texture2D_Release(s->staging_tex);
        free(s->dib_buf);
        if (s->d3d_texture) ID3D11Texture2D_Release(s->d3d_texture);
        if (s->rendering_device) IUnknown_Release(s->rendering_device);
        dcomp_module_unlock();
        free(s);
    }
    return ref;
}

static HRESULT WINAPI dcomsurf_BeginDraw(IDCompositionVirtualSurface *i, const RECT *rect, REFIID iid,
        void **object, POINT *offset)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    ID2D1Device *d2d_dev = NULL;
    ID3D11Device *d3d_dev = NULL;
    IDXGIDevice *dxgi_dev = NULL;
    RECT update_rect;
    HRESULT hr = E_NOINTERFACE;

    if (!iid || !object || !offset) return E_INVALIDARG;
    *object = NULL;
    offset->x = 0; offset->y = 0;
    if (s->drawing) return DCOMPOSITION_ERROR_SURFACE_BEING_RENDERED;

    if (rect)
    {
        if (rect->left < 0 || rect->top < 0 || rect->right <= rect->left || rect->bottom <= rect->top ||
            (s->width && (UINT)rect->right > s->width) || (s->height && (UINT)rect->bottom > s->height))
        {
            WARN("BeginDraw invalid rect (%ld,%ld,%ld,%ld) for surf %p (%ux%u).\n",
                    rect->left, rect->top, rect->right, rect->bottom, i, s->width, s->height);
            return E_INVALIDARG;
        }
        update_rect = *rect;
    }
    else
    {
        update_rect.left = 0;
        update_rect.top = 0;
        update_rect.right = (LONG)(s->width ? s->width : 1);
        update_rect.bottom = (LONG)(s->height ? s->height : 1);
    }

    if (s->rendering_device)
    {
        if (SUCCEEDED(IUnknown_QueryInterface(s->rendering_device, &IID_ID2D1Device, (void **)&d2d_dev)))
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
        else if (FAILED(IUnknown_QueryInterface(s->rendering_device, &IID_ID3D11Device, (void **)&d3d_dev)))
        {
            if (SUCCEEDED(IUnknown_QueryInterface(s->rendering_device, &IID_IDXGIDevice, (void **)&dxgi_dev)))
            {
                IDXGIDevice_QueryInterface(dxgi_dev, &IID_ID3D11Device, (void **)&d3d_dev);
                IDXGIDevice_Release(dxgi_dev);
            }
        }
    }

    if (d3d_dev)
    {
        if (!s->d3d_texture)
        {
            D3D11_TEXTURE2D_DESC desc;
            memset(&desc, 0, sizeof(desc));
            desc.Width = s->width ? s->width : 1;
            desc.Height = s->height ? s->height : 1;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = s->format ? s->format : DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)
                desc.MiscFlags = D3D11_RESOURCE_MISC_GDI_COMPATIBLE;
            hr = ID3D11Device_CreateTexture2D(d3d_dev, &desc, NULL, &s->d3d_texture);
            if (FAILED(hr) && desc.MiscFlags)
            {
                desc.MiscFlags = 0;
                hr = ID3D11Device_CreateTexture2D(d3d_dev, &desc, NULL, &s->d3d_texture);
            }
        }
        else hr = S_OK;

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
                props.pixelFormat.format = s->format ? s->format : DXGI_FORMAT_B8G8R8A8_UNORM;
                props.pixelFormat.alphaMode = (s->alpha_mode == DXGI_ALPHA_MODE_IGNORE) ?
                        D2D1_ALPHA_MODE_IGNORE : D2D1_ALPHA_MODE_PREMULTIPLIED;
                props.dpiX = 96.0f; props.dpiY = 96.0f;
                props.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
                hr = ID2D1DeviceContext_CreateBitmapFromDxgiSurface(s->d2d_dc, dxgi_surf, &props, &bmp);
                IDXGISurface_Release(dxgi_surf);
            }
            if (SUCCEEDED(hr))
            {
                D2D1_MATRIX_3X2_F identity = { { { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f } } };
                ID2D1DeviceContext_SetTarget(s->d2d_dc, (ID2D1Image *)bmp);
                ID2D1Bitmap1_Release(bmp);
                ID2D1DeviceContext_BeginDraw(s->d2d_dc);
                ID2D1DeviceContext_SetTransform(s->d2d_dc, &identity);
                s->has_d2d_clip = FALSE;
                if (rect)
                {
                    D2D1_RECT_F clip = { (float)update_rect.left, (float)update_rect.top,
                                         (float)update_rect.right, (float)update_rect.bottom };
                    ID2D1DeviceContext_PushAxisAlignedClip(s->d2d_dc, &clip, D2D1_ANTIALIAS_MODE_ALIASED);
                    s->has_d2d_clip = TRUE;
                }
                offset->x = update_rect.left;
                offset->y = update_rect.top;
                *object = s->d2d_dc;
                ID2D1DeviceContext_AddRef(s->d2d_dc);
                s->drawing = TRUE;
            }
        }
        else if (SUCCEEDED(hr) && s->d3d_texture)
        {
            hr = ID3D11Texture2D_QueryInterface(s->d3d_texture, iid, object);
            if (SUCCEEDED(hr))
            {
                offset->x = update_rect.left;
                offset->y = update_rect.top;
                s->drawing = TRUE;
            }
        }
    }

    if (d3d_dev) ID3D11Device_Release(d3d_dev);
    if (d2d_dev) ID2D1Device_Release(d2d_dev);
    TRACE("BeginDraw surf=%p (%ux%u), rect=(%ld,%ld,%ld,%ld), iid=%s, hr=%#lx, obj=%p, offset=(%ld,%ld).\n",
            i, s->width, s->height, update_rect.left, update_rect.top, update_rect.right, update_rect.bottom,
            debugstr_guid(iid), hr, object ? *object : NULL,
            offset ? offset->x : 0, offset ? offset->y : 0);
    return hr;
}

static HRESULT WINAPI dcomsurf_EndDraw(IDCompositionVirtualSurface *i)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    HRESULT hr = S_OK;
    HWND hwnd = NULL;
    int vis_x = 0, vis_y = 0;
    TRACE("EndDraw surf=%p (%ux%u), drawing=%d, tex=%p.\n", i, s->width, s->height, s->drawing, s->d3d_texture);
    if (!s->drawing) return DCOMPOSITION_ERROR_SURFACE_NOT_BEING_RENDERED;
    if (s->d2d_dc)
    {
        if (s->has_d2d_clip)
        {
            ID2D1DeviceContext_PopAxisAlignedClip(s->d2d_dc);
            s->has_d2d_clip = FALSE;
        }
        hr = ID2D1DeviceContext_EndDraw(s->d2d_dc, NULL, NULL);
    }
    s->drawing = FALSE;
    EnterCriticalSection(&dcomp_tree_cs);
    if (s->visual)
        hwnd = dcomp_visual_resolve_hwnd(s->visual, &vis_x, &vis_y);
    LeaveCriticalSection(&dcomp_tree_cs);
    if (hwnd)
        dcomp_surface_present_to_hwnd(s, hwnd, vis_x, vis_y);
    else
        TRACE("EndDraw surf=%p has no resolved hwnd (visual=%p).\n", i, s->visual);
    return hr;
}
static HRESULT WINAPI dcomsurf_SuspendDraw(IDCompositionVirtualSurface *i) { return S_OK; }
static HRESULT WINAPI dcomsurf_ResumeDraw(IDCompositionVirtualSurface *i) { return S_OK; }
static HRESULT WINAPI dcomsurf_Scroll(IDCompositionVirtualSurface *i, const RECT *sr, const RECT *cr, int ox, int oy)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    RECT src_r, clip_r, dst_r;
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Device *d3d_dev = NULL;
    ID3D11DeviceContext *d3d_ctx = NULL;
    ID3D11Texture2D *tmp_tex = NULL;
    D3D11_BOX src_box;
    HRESULT hr;

    TRACE("Scroll surf=%p (%ux%u), sr=%p, cr=%p, offset=(%d,%d).\n", i, s->width, s->height, sr, cr, ox, oy);
    if (s->drawing) return DCOMPOSITION_ERROR_SURFACE_BEING_RENDERED;
    if (!s->d3d_texture || (!ox && !oy)) return S_OK;

    ID3D11Texture2D_GetDesc(s->d3d_texture, &desc);
    src_r.left = sr ? sr->left : 0;
    src_r.top = sr ? sr->top : 0;
    src_r.right = sr ? sr->right : (LONG)desc.Width;
    src_r.bottom = sr ? sr->bottom : (LONG)desc.Height;

    clip_r.left = cr ? cr->left : 0;
    clip_r.top = cr ? cr->top : 0;
    clip_r.right = cr ? cr->right : (LONG)desc.Width;
    clip_r.bottom = cr ? cr->bottom : (LONG)desc.Height;

    /* Clamp source to surface */
    if (src_r.left < 0) src_r.left = 0;
    if (src_r.top < 0) src_r.top = 0;
    if (src_r.right > (LONG)desc.Width) src_r.right = (LONG)desc.Width;
    if (src_r.bottom > (LONG)desc.Height) src_r.bottom = (LONG)desc.Height;

    /* Clamp clip to surface */
    if (clip_r.left < 0) clip_r.left = 0;
    if (clip_r.top < 0) clip_r.top = 0;
    if (clip_r.right > (LONG)desc.Width) clip_r.right = (LONG)desc.Width;
    if (clip_r.bottom > (LONG)desc.Height) clip_r.bottom = (LONG)desc.Height;

    /* Destination rect = shifted source intersected with clip */
    dst_r.left = max(src_r.left + ox, clip_r.left);
    dst_r.top = max(src_r.top + oy, clip_r.top);
    dst_r.right = min(src_r.right + ox, clip_r.right);
    dst_r.bottom = min(src_r.bottom + oy, clip_r.bottom);

    if (dst_r.right <= dst_r.left || dst_r.bottom <= dst_r.top)
        return S_OK;

    ID3D11Texture2D_GetDevice(s->d3d_texture, &d3d_dev);
    if (!d3d_dev) return S_OK;
    ID3D11Device_GetImmediateContext(d3d_dev, &d3d_ctx);
    if (!d3d_ctx)
    {
        ID3D11Device_Release(d3d_dev);
        return S_OK;
    }

    {
        D3D11_TEXTURE2D_DESC tdesc = desc;
        tdesc.Width = (UINT)(dst_r.right - dst_r.left);
        tdesc.Height = (UINT)(dst_r.bottom - dst_r.top);
        tdesc.MipLevels = 1;
        tdesc.ArraySize = 1;
        tdesc.SampleDesc.Count = 1;
        tdesc.SampleDesc.Quality = 0;
        tdesc.Usage = D3D11_USAGE_DEFAULT;
        tdesc.BindFlags = 0;
        tdesc.CPUAccessFlags = 0;
        tdesc.MiscFlags = 0;
        hr = ID3D11Device_CreateTexture2D(d3d_dev, &tdesc, NULL, &tmp_tex);
        if (SUCCEEDED(hr))
        {
            src_box.left = (UINT)(dst_r.left - ox);
            src_box.top = (UINT)(dst_r.top - oy);
            src_box.front = 0;
            src_box.right = (UINT)(dst_r.right - ox);
            src_box.bottom = (UINT)(dst_r.bottom - oy);
            src_box.back = 1;
            ID3D11DeviceContext_CopySubresourceRegion(d3d_ctx, (ID3D11Resource *)tmp_tex, 0, 0, 0, 0,
                    (ID3D11Resource *)s->d3d_texture, 0, &src_box);
            ID3D11DeviceContext_CopySubresourceRegion(d3d_ctx, (ID3D11Resource *)s->d3d_texture, 0,
                    (UINT)dst_r.left, (UINT)dst_r.top, 0, (ID3D11Resource *)tmp_tex, 0, NULL);
            ID3D11Texture2D_Release(tmp_tex);
        }
    }

    ID3D11DeviceContext_Release(d3d_ctx);
    ID3D11Device_Release(d3d_dev);
    return S_OK;
}
static HRESULT WINAPI dcomsurf_Resize(IDCompositionVirtualSurface *i, UINT w, UINT h)
{
    struct dcomp_surface *s = dsurf_com_from_i(i);
    if (s->drawing) return DCOMPOSITION_ERROR_SURFACE_BEING_RENDERED;
    if (s->d2d_dc) { ID2D1DeviceContext_Release(s->d2d_dc); s->d2d_dc = NULL; }
    if (s->staging_tex) { ID3D11Texture2D_Release(s->staging_tex); s->staging_tex = NULL; }
    if (s->d3d_texture) { ID3D11Texture2D_Release(s->d3d_texture); s->d3d_texture = NULL; }
    s->width = w; s->height = h;
    return S_OK;
}
static HRESULT WINAPI dcomsurf_Trim(IDCompositionVirtualSurface *i, const RECT *rects, UINT count) { return S_OK; }

static const IDCompositionVirtualSurfaceVtbl dcomp_surface_vtbl =
{
    dcomsurf_QI, dcomsurf_AddRef, dcomsurf_Release,
    dcomsurf_BeginDraw, dcomsurf_EndDraw, dcomsurf_SuspendDraw, dcomsurf_ResumeDraw, dcomsurf_Scroll,
    dcomsurf_Resize, dcomsurf_Trim,
};

static HRESULT dcomp_surface_create(IUnknown *rdev, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha,
        BOOL is_virtual, IDCompositionVirtualSurface **out)
{
    struct dcomp_surface *s;
    if (!out) return E_POINTER;
    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    s->IDCompositionVirtualSurface_iface.lpVtbl = &dcomp_surface_vtbl;
    s->ref = 1;
    s->is_virtual = is_virtual;
    s->width = w; s->height = h; s->format = fmt; s->alpha_mode = alpha;
    if (rdev) { s->rendering_device = rdev; IUnknown_AddRef(rdev); }
    dcomp_module_lock();
    *out = &s->IDCompositionVirtualSurface_iface;
    TRACE("created surface %p (rdev=%p, %ux%u, fmt=%u, virt=%d).\n", *out, rdev, w, h, fmt, is_virtual);
    return S_OK;
}

/* DirectComposition SurfaceFactory */
struct dcomp_surface_factory
{
    IDCompositionSurfaceFactory ISurfFac_iface;
    LONG ref;
    IUnknown *rendering_device;
};
static inline struct dcomp_surface_factory *dsf_from_i(IDCompositionSurfaceFactory *i) { return CONTAINING_RECORD(i, struct dcomp_surface_factory, ISurfFac_iface); }
static HRESULT WINAPI dsf_QI(IDCompositionSurfaceFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionSurfaceFactory))
    { *o = i; InterlockedIncrement(&dsf_from_i(i)->ref); return S_OK; }
    FIXME("dsf_QI: %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG WINAPI dsf_AddRef(IDCompositionSurfaceFactory *i) { return InterlockedIncrement(&dsf_from_i(i)->ref); }
static ULONG WINAPI dsf_Release(IDCompositionSurfaceFactory *i)
{
    struct dcomp_surface_factory *f = dsf_from_i(i);
    ULONG ref = InterlockedDecrement(&f->ref);
    if (!ref) { if (f->rendering_device) IUnknown_Release(f->rendering_device); dcomp_module_unlock(); free(f); }
    return ref;
}
static HRESULT WINAPI dsf_CreateSurface(IDCompositionSurfaceFactory *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionSurface **out)
{
    IDCompositionVirtualSurface *vs = NULL;
    HRESULT hr = dcomp_surface_create(dsf_from_i(i)->rendering_device, w, h, fmt, alpha, FALSE, &vs);
    if (SUCCEEDED(hr)) *out = (IDCompositionSurface *)vs;
    return hr;
}
static HRESULT WINAPI dsf_CreateVirtualSurface(IDCompositionSurfaceFactory *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionVirtualSurface **out)
{
    return dcomp_surface_create(dsf_from_i(i)->rendering_device, w, h, fmt, alpha, TRUE, out);
}
static const IDCompositionSurfaceFactoryVtbl dsf_vtbl = { dsf_QI, dsf_AddRef, dsf_Release, dsf_CreateSurface, dsf_CreateVirtualSurface };

/* DirectComposition Device (IDCompositionDevice + IDCompositionDevice2 + IDCompositionDevice3 + IDCompositionDesktopDevice + Partner) */
static const GUID IID_IDCompositionDevicePartner1 =
        {0xd14b6158, 0xc3fa, 0x4bce, {0x9c, 0x1f, 0xb6, 0x1d, 0x86, 0x65, 0xea, 0xb0}};
static const GUID IID_IDCompositionDevicePartner2 =
        {0x28d6ad3d, 0xee2a, 0x4bcd, {0x94, 0x19, 0x7d, 0x54, 0x80, 0x04, 0x35, 0xb1}};
static const GUID IID_IDCompositionDevicePartner3 =
        {0x6b556968, 0x2d25, 0x11e2, {0x99, 0xf6, 0x8b, 0xc3, 0x60, 0x88, 0x70, 0x9b}};

struct dcomp_device
{
    IDCompositionDevice IDevice_iface;
    IDCompositionDevice3 IDevice3_iface;
    IDCompositionDesktopDevice IDesktopDevice_iface;
    IUnknown IPartner1_iface;
    IUnknown IPartner2_iface;
    IUnknown IPartner3_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IUnknown *rendering_device;
    struct list targets;
};

static inline struct dcomp_device *ddev_from_1(IDCompositionDevice *i) { return CONTAINING_RECORD(i, struct dcomp_device, IDevice_iface); }
static inline struct dcomp_device *ddev_from_3(IDCompositionDevice3 *i) { return CONTAINING_RECORD(i, struct dcomp_device, IDevice3_iface); }
static inline struct dcomp_device *ddev_from_desk(IDCompositionDesktopDevice *i) { return CONTAINING_RECORD(i, struct dcomp_device, IDesktopDevice_iface); }
static inline struct dcomp_device *ddev_from_p1(IUnknown *i) { return CONTAINING_RECORD(i, struct dcomp_device, IPartner1_iface); }
static inline struct dcomp_device *ddev_from_p2(IUnknown *i) { return CONTAINING_RECORD(i, struct dcomp_device, IPartner2_iface); }
static inline struct dcomp_device *ddev_from_p3(IUnknown *i) { return CONTAINING_RECORD(i, struct dcomp_device, IPartner3_iface); }

static inline struct dcomp_target *dtgt_com_from_i(IDCompositionTarget *i) { return CONTAINING_RECORD(i, struct dcomp_target, IDCompositionTarget_iface); }

static HRESULT WINAPI dcomtgt_QI(IDCompositionTarget *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionTarget))
    { *o = i; InterlockedIncrement(&dtgt_com_from_i(i)->ref); return S_OK; }
    FIXME("dcomtgt_QI: %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}
static ULONG WINAPI dcomtgt_AddRef(IDCompositionTarget *i) { return InterlockedIncrement(&dtgt_com_from_i(i)->ref); }
static ULONG WINAPI dcomtgt_Release(IDCompositionTarget *i)
{
    struct dcomp_target *t = dtgt_com_from_i(i);
    ULONG ref = InterlockedDecrement(&t->ref);
    if (!ref)
    {
        if (t->device)
        {
            EnterCriticalSection(&t->device->cs);
            list_remove(&t->device_entry);
            LeaveCriticalSection(&t->device->cs);
            IDCompositionDevice_Release(&t->device->IDevice_iface);
        }
        if (t->root)
        {
            struct dcomp_visual *rv;
            EnterCriticalSection(&dcomp_tree_cs);
            rv = dvis_from_v1(t->root);
            if (rv && rv->owner_target == t)
                rv->owner_target = NULL;
            LeaveCriticalSection(&dcomp_tree_cs);
            IDCompositionVisual_Release(t->root);
        }
        if (t->shared_data) UnmapViewOfFile(t->shared_data);
        dcomp_module_unlock();
        free(t);
    }
    return ref;
}
static HRESULT WINAPI dcomtgt_SetRoot(IDCompositionTarget *i, IDCompositionVisual *v)
{
    struct dcomp_target *t = dtgt_com_from_i(i);
    struct dcomp_visual *old_v, *new_v;
    HWND hwnd;

    EnterCriticalSection(&dcomp_tree_cs);
    hwnd = dcomp_target_get_hwnd(t);
    if (t->root)
    {
        old_v = dvis_from_v1(t->root);
        if (old_v && old_v->owner_target == t)
            old_v->owner_target = NULL;
    }
    if (v)
    {
        new_v = dvis_from_v1(v);
        if (new_v)
        {
            new_v->owner_target = t;
            if (hwnd && new_v->shared_data)
                new_v->shared_data->hwnd_val = (UINT64)(ULONG_PTR)hwnd;
            dcomp_visual_sync_input_sinks(new_v, hwnd, 0);
        }
    }
    LeaveCriticalSection(&dcomp_tree_cs);

    FIXME("target %p (hwnd %p), root %p.\n", i, hwnd, v);
    if (t->root) IDCompositionVisual_Release(t->root);
    t->root = v;
    if (v) IDCompositionVisual_AddRef(v);
    return S_OK;
}
static const IDCompositionTargetVtbl dcomp_target_vtbl = { dcomtgt_QI, dcomtgt_AddRef, dcomtgt_Release, dcomtgt_SetRoot };

static HRESULT dcomp_device_create_target(struct dcomp_device *d, HWND hwnd, BOOL topmost, IDCompositionTarget **out)
{
    struct dcomp_target *t, *cur;

    TRACE("device %p, hwnd %p, topmost %d, out %p.\n", d, hwnd, topmost, out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!hwnd || !IsWindow(hwnd)) return E_INVALIDARG;

    EnterCriticalSection(&d->cs);
    LIST_FOR_EACH_ENTRY(cur, &d->targets, struct dcomp_target, device_entry)
    {
        if (cur->hwnd == hwnd && !!cur->topmost == !!topmost)
        {
            LeaveCriticalSection(&d->cs);
            return DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED;
        }
    }
    t = calloc(1, sizeof(*t));
    if (!t) { LeaveCriticalSection(&d->cs); return E_OUTOFMEMORY; }
    t->IDCompositionTarget_iface.lpVtbl = &dcomp_target_vtbl;
    t->ref = 1;
    t->device = d;
    IDCompositionDevice_AddRef(&d->IDevice_iface);
    t->hwnd = hwnd;
    t->topmost = topmost;
    list_add_tail(&d->targets, &t->device_entry);
    dcomp_module_lock();
    LeaveCriticalSection(&d->cs);

    *out = &t->IDCompositionTarget_iface;
    return S_OK;
}

static HRESULT dcomp_device_get_frame_stats(DCOMPOSITION_FRAME_STATISTICS *stats)
{
    UINT64 freq, now, period;
    if (!stats) return E_INVALIDARG;
    now = dcomp_get_qpc_now(&freq);
    period = freq / DCOMP_FRAME_RATE_HZ;
    if (!period) period = 1;
    stats->lastFrameTime.QuadPart = (LONGLONG)(now > period ? now - period : 0);
    stats->currentCompositionRate.Numerator = DCOMP_FRAME_RATE_HZ;
    stats->currentCompositionRate.Denominator = 1;
    stats->currentTime.QuadPart = (LONGLONG)now;
    stats->timeFrequency.QuadPart = (LONGLONG)freq;
    stats->nextEstimatedFrameTime.QuadPart = (LONGLONG)(now + period);
    return S_OK;
}

static HRESULT dcomp_device_qi_common(struct dcomp_device *d, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionDevice))
        *out = &d->IDevice_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDevice2) || IsEqualGUID(iid, &IID_IDCompositionDevice3))
        *out = &d->IDevice3_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDesktopDevice))
        *out = &d->IDesktopDevice_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDevicePartner1))
        *out = &d->IPartner1_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDevicePartner2))
        *out = &d->IPartner2_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDevicePartner3))
        *out = &d->IPartner3_iface;
    else
    {
        FIXME("dcomp_device_qi_common: %s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }
    InterlockedIncrement(&d->ref);
    return S_OK;
}

static ULONG dcomp_device_release_common(struct dcomp_device *d)
{
    ULONG ref = InterlockedDecrement(&d->ref);
    if (!ref)
    {
        if (d->rendering_device) IUnknown_Release(d->rendering_device);
        DeleteCriticalSection(&d->cs);
        dcomp_module_unlock();
        free(d);
    }
    return ref;
}

/* =========================================================================
 * DirectComposition Clips, Transforms, EffectGroups, and Animations
 * ========================================================================= */

struct dcomp_rect_clip
{
    IDCompositionRectangleClip iface;
    LONG ref;
    float left, top, right, bottom;
    float tl_rx, tl_ry, tr_rx, tr_ry, bl_rx, bl_ry, br_rx, br_ry;
};
static inline struct dcomp_rect_clip *drc_from_i(IDCompositionRectangleClip *i) { return CONTAINING_RECORD(i, struct dcomp_rect_clip, iface); }
static HRESULT WINAPI drc_QI(IDCompositionRectangleClip *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionClip) ||
        IsEqualGUID(iid, &IID_IDCompositionRectangleClip))
    { *o = i; InterlockedIncrement(&drc_from_i(i)->ref); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI drc_AddRef(IDCompositionRectangleClip *i) { return InterlockedIncrement(&drc_from_i(i)->ref); }
static ULONG WINAPI drc_Release(IDCompositionRectangleClip *i)
{
    struct dcomp_rect_clip *c = drc_from_i(i);
    ULONG r = InterlockedDecrement(&c->ref);
    if (!r) { dcomp_module_unlock(); free(c); }
    return r;
}
static HRESULT WINAPI drc_SetAnim(IDCompositionRectangleClip *i, IDCompositionAnimation *a) { return S_OK; }
static HRESULT WINAPI drc_SetLeft(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->left = v; return S_OK; }
static HRESULT WINAPI drc_SetTop(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->top = v; return S_OK; }
static HRESULT WINAPI drc_SetRight(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->right = v; return S_OK; }
static HRESULT WINAPI drc_SetBottom(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->bottom = v; return S_OK; }
static HRESULT WINAPI drc_SetTLRX(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->tl_rx = v; return S_OK; }
static HRESULT WINAPI drc_SetTLRY(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->tl_ry = v; return S_OK; }
static HRESULT WINAPI drc_SetTRRX(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->tr_rx = v; return S_OK; }
static HRESULT WINAPI drc_SetTRRY(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->tr_ry = v; return S_OK; }
static HRESULT WINAPI drc_SetBLRX(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->bl_rx = v; return S_OK; }
static HRESULT WINAPI drc_SetBLRY(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->bl_ry = v; return S_OK; }
static HRESULT WINAPI drc_SetBRRX(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->br_rx = v; return S_OK; }
static HRESULT WINAPI drc_SetBRRY(IDCompositionRectangleClip *i, float v) { drc_from_i(i)->br_ry = v; return S_OK; }

static const IDCompositionRectangleClipVtbl dcomp_rect_clip_vtbl =
{
    .QueryInterface = drc_QI, .AddRef = drc_AddRef, .Release = drc_Release,
    .SetLeft_1 = drc_SetAnim, .SetLeft = drc_SetLeft,
    .SetTop_1 = drc_SetAnim, .SetTop = drc_SetTop,
    .SetRight_1 = drc_SetAnim, .SetRight = drc_SetRight,
    .SetBottom_1 = drc_SetAnim, .SetBottom = drc_SetBottom,
    .SetTopLeftRadiusX_1 = drc_SetAnim, .SetTopLeftRadiusX = drc_SetTLRX,
    .SetTopLeftRadiusY_1 = drc_SetAnim, .SetTopLeftRadiusY = drc_SetTLRY,
    .SetTopRightRadiusX_1 = drc_SetAnim, .SetTopRightRadiusX = drc_SetTRRX,
    .SetTopRightRadiusY_1 = drc_SetAnim, .SetTopRightRadiusY = drc_SetTRRY,
    .SetBottomLeftRadiusX_1 = drc_SetAnim, .SetBottomLeftRadiusX = drc_SetBLRX,
    .SetBottomLeftRadiusY_1 = drc_SetAnim, .SetBottomLeftRadiusY = drc_SetBLRY,
    .SetBottomRightRadiusX_1 = drc_SetAnim, .SetBottomRightRadiusX = drc_SetBRRX,
    .SetBottomRightRadiusY_1 = drc_SetAnim, .SetBottomRightRadiusY = drc_SetBRRY,
};

static HRESULT dcomp_create_rect_clip(IDCompositionRectangleClip **out)
{
    struct dcomp_rect_clip *c;
    if (!out) return E_POINTER;
    if (!(c = calloc(1, sizeof(*c)))) return E_OUTOFMEMORY;
    c->iface.lpVtbl = &dcomp_rect_clip_vtbl;
    c->ref = 1;
    dcomp_module_lock();
    *out = &c->iface;
    return S_OK;
}

struct dcomp_effect_group
{
    IDCompositionEffectGroup iface;
    LONG ref;
    float opacity;
    IDCompositionTransform3D *transform3d;
};
static inline struct dcomp_effect_group *deg_from_i(IDCompositionEffectGroup *i) { return CONTAINING_RECORD(i, struct dcomp_effect_group, iface); }
static HRESULT WINAPI deg_QI(IDCompositionEffectGroup *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionEffect) ||
        IsEqualGUID(iid, &IID_IDCompositionEffectGroup))
    { *o = i; InterlockedIncrement(&deg_from_i(i)->ref); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI deg_AddRef(IDCompositionEffectGroup *i) { return InterlockedIncrement(&deg_from_i(i)->ref); }
static ULONG WINAPI deg_Release(IDCompositionEffectGroup *i)
{
    struct dcomp_effect_group *e = deg_from_i(i);
    ULONG r = InterlockedDecrement(&e->ref);
    if (!r)
    {
        if (e->transform3d) IDCompositionTransform3D_Release(e->transform3d);
        dcomp_module_unlock();
        free(e);
    }
    return r;
}
static HRESULT WINAPI deg_SetOpacity_Anim(IDCompositionEffectGroup *i, IDCompositionAnimation *a) { return S_OK; }
static HRESULT WINAPI deg_SetOpacity(IDCompositionEffectGroup *i, float v) { deg_from_i(i)->opacity = v; return S_OK; }
static HRESULT WINAPI deg_SetTransform3D(IDCompositionEffectGroup *i, IDCompositionTransform3D *t)
{
    struct dcomp_effect_group *e = deg_from_i(i);
    if (e->transform3d) IDCompositionTransform3D_Release(e->transform3d);
    e->transform3d = t;
    if (t) IDCompositionTransform3D_AddRef(t);
    return S_OK;
}
static const IDCompositionEffectGroupVtbl dcomp_effect_group_vtbl =
{
    .QueryInterface = deg_QI, .AddRef = deg_AddRef, .Release = deg_Release,
    .SetOpacity_1 = deg_SetOpacity_Anim, .SetOpacity = deg_SetOpacity,
    .SetTransform3D = deg_SetTransform3D,
};
static HRESULT dcomp_create_effect_group(IDCompositionEffectGroup **out)
{
    struct dcomp_effect_group *e;
    if (!out) return E_POINTER;
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->iface.lpVtbl = &dcomp_effect_group_vtbl;
    e->ref = 1;
    e->opacity = 1.0f;
    dcomp_module_lock();
    *out = &e->iface;
    return S_OK;
}

struct dcomp_animation_com
{
    IDCompositionAnimation iface;
    LONG ref;
};
static inline struct dcomp_animation_com *danim_from_i(IDCompositionAnimation *i) { return CONTAINING_RECORD(i, struct dcomp_animation_com, iface); }
static HRESULT WINAPI danim_QI(IDCompositionAnimation *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionAnimation))
    { *o = i; InterlockedIncrement(&danim_from_i(i)->ref); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI danim_AddRef(IDCompositionAnimation *i) { return InterlockedIncrement(&danim_from_i(i)->ref); }
static ULONG WINAPI danim_Release(IDCompositionAnimation *i)
{
    struct dcomp_animation_com *a = danim_from_i(i);
    ULONG r = InterlockedDecrement(&a->ref);
    if (!r) { dcomp_module_unlock(); free(a); }
    return r;
}
static HRESULT WINAPI danim_Reset(IDCompositionAnimation *i) { return S_OK; }
static HRESULT WINAPI danim_SetAbsoluteBeginTime(IDCompositionAnimation *i, LARGE_INTEGER t) { return S_OK; }
static HRESULT WINAPI danim_AddCubic(IDCompositionAnimation *i, double o, float c, float l, float q, float cu) { return S_OK; }
static HRESULT WINAPI danim_AddSinusoidal(IDCompositionAnimation *i, double o, float b, float a, float f, float p) { return S_OK; }
static HRESULT WINAPI danim_AddRepeat(IDCompositionAnimation *i, double o, double d) { return S_OK; }
static HRESULT WINAPI danim_End(IDCompositionAnimation *i, double o, float v) { return S_OK; }
static const IDCompositionAnimationVtbl dcomp_animation_com_vtbl =
{
    .QueryInterface = danim_QI, .AddRef = danim_AddRef, .Release = danim_Release,
    .Reset = danim_Reset, .SetAbsoluteBeginTime = danim_SetAbsoluteBeginTime,
    .AddCubic = danim_AddCubic, .AddSinusoidal = danim_AddSinusoidal,
    .AddRepeat = danim_AddRepeat, .End = danim_End,
};
static HRESULT dcomp_create_animation_com(IDCompositionAnimation **out)
{
    struct dcomp_animation_com *a;
    if (!out) return E_POINTER;
    if (!(a = calloc(1, sizeof(*a)))) return E_OUTOFMEMORY;
    a->iface.lpVtbl = &dcomp_animation_com_vtbl;
    a->ref = 1;
    dcomp_module_lock();
    *out = &a->iface;
    return S_OK;
}

struct dcomp_transform_obj
{
    const void *lpVtbl;
    LONG ref;
    IID primary_iid;
    BOOL is_2d;
    float f[16];
};
static HRESULT WINAPI dxform_QI(IUnknown *i, REFIID iid, void **o)
{
    struct dcomp_transform_obj *t = (struct dcomp_transform_obj *)i;
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDCompositionEffect) ||
        IsEqualGUID(iid, &IID_IDCompositionTransform3D) ||
        (t->is_2d && IsEqualGUID(iid, &IID_IDCompositionTransform)) ||
        IsEqualGUID(iid, &t->primary_iid))
    { *o = i; InterlockedIncrement(&t->ref); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI dxform_AddRef(IUnknown *i) { return InterlockedIncrement(&((struct dcomp_transform_obj *)i)->ref); }
static ULONG WINAPI dxform_Release(IUnknown *i)
{
    struct dcomp_transform_obj *t = (struct dcomp_transform_obj *)i;
    ULONG r = InterlockedDecrement(&t->ref);
    if (!r) { dcomp_module_unlock(); free(t); }
    return r;
}
static HRESULT WINAPI dxform_set_anim(void *i, IDCompositionAnimation *a) { return S_OK; }
static HRESULT WINAPI dxform_set_f(void *i, float v) { return S_OK; }
static HRESULT WINAPI dxform_set_mat2d(IDCompositionMatrixTransform *i, const D2D_MATRIX_3X2_F *m)
{
    if (!m) return E_INVALIDARG;
    memcpy(((struct dcomp_transform_obj *)i)->f, m, sizeof(*m));
    return S_OK;
}
static HRESULT WINAPI dxform_set_mat3d(IDCompositionMatrixTransform3D *i, const D3DMATRIX *m)
{
    if (!m) return E_INVALIDARG;
    memcpy(((struct dcomp_transform_obj *)i)->f, m, sizeof(*m));
    return S_OK;
}
static HRESULT WINAPI dxform_set_elem_f(void *i, int r, int c, float v) { return S_OK; }
static HRESULT WINAPI dxform_set_elem_a(void *i, int r, int c, IDCompositionAnimation *a) { return S_OK; }

static const IDCompositionTranslateTransformVtbl dcomp_tx2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetOffsetX_1 = (void *)dxform_set_anim, .SetOffsetX = (void *)dxform_set_f,
    .SetOffsetY_1 = (void *)dxform_set_anim, .SetOffsetY = (void *)dxform_set_f,
};
static const IDCompositionScaleTransformVtbl dcomp_sc2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetScaleX_1 = (void *)dxform_set_anim, .SetScaleX = (void *)dxform_set_f,
    .SetScaleY_1 = (void *)dxform_set_anim, .SetScaleY = (void *)dxform_set_f,
    .SetCenterX_1 = (void *)dxform_set_anim, .SetCenterX = (void *)dxform_set_f,
    .SetCenterY_1 = (void *)dxform_set_anim, .SetCenterY = (void *)dxform_set_f,
};
static const IDCompositionRotateTransformVtbl dcomp_rot2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetAngle_1 = (void *)dxform_set_anim, .SetAngle = (void *)dxform_set_f,
    .SetCenterX_1 = (void *)dxform_set_anim, .SetCenterX = (void *)dxform_set_f,
    .SetCenterY_1 = (void *)dxform_set_anim, .SetCenterY = (void *)dxform_set_f,
};
static const IDCompositionSkewTransformVtbl dcomp_skew2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetAngleX_1 = (void *)dxform_set_anim, .SetAngleX = (void *)dxform_set_f,
    .SetAngleY_1 = (void *)dxform_set_anim, .SetAngleY = (void *)dxform_set_f,
    .SetCenterX_1 = (void *)dxform_set_anim, .SetCenterX = (void *)dxform_set_f,
    .SetCenterY_1 = (void *)dxform_set_anim, .SetCenterY = (void *)dxform_set_f,
};
static const IDCompositionMatrixTransformVtbl dcomp_mat2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetMatrix = dxform_set_mat2d,
    .SetMatrixElement_1 = (void *)dxform_set_elem_a, .SetMatrixElement = (void *)dxform_set_elem_f,
};
static const IDCompositionTransformVtbl dcomp_grp2d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
};
static const IDCompositionTranslateTransform3DVtbl dcomp_tx3d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetOffsetX_1 = (void *)dxform_set_anim, .SetOffsetX = (void *)dxform_set_f,
    .SetOffsetY_1 = (void *)dxform_set_anim, .SetOffsetY = (void *)dxform_set_f,
    .SetOffsetZ_1 = (void *)dxform_set_anim, .SetOffsetZ = (void *)dxform_set_f,
};
static const IDCompositionScaleTransform3DVtbl dcomp_sc3d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetScaleX_1 = (void *)dxform_set_anim, .SetScaleX = (void *)dxform_set_f,
    .SetScaleY_1 = (void *)dxform_set_anim, .SetScaleY = (void *)dxform_set_f,
    .SetScaleZ_1 = (void *)dxform_set_anim, .SetScaleZ = (void *)dxform_set_f,
    .SetCenterX_1 = (void *)dxform_set_anim, .SetCenterX = (void *)dxform_set_f,
    .SetCenterY_1 = (void *)dxform_set_anim, .SetCenterY = (void *)dxform_set_f,
    .SetCenterZ_1 = (void *)dxform_set_anim, .SetCenterZ = (void *)dxform_set_f,
};
static const IDCompositionRotateTransform3DVtbl dcomp_rot3d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetAngle_1 = (void *)dxform_set_anim, .SetAngle = (void *)dxform_set_f,
    .SetAxisX_1 = (void *)dxform_set_anim, .SetAxisX = (void *)dxform_set_f,
    .SetAxisY_1 = (void *)dxform_set_anim, .SetAxisY = (void *)dxform_set_f,
    .SetAxisZ_1 = (void *)dxform_set_anim, .SetAxisZ = (void *)dxform_set_f,
    .SetCenterX_1 = (void *)dxform_set_anim, .SetCenterX = (void *)dxform_set_f,
    .SetCenterY_1 = (void *)dxform_set_anim, .SetCenterY = (void *)dxform_set_f,
    .SetCenterZ_1 = (void *)dxform_set_anim, .SetCenterZ = (void *)dxform_set_f,
};
static const IDCompositionMatrixTransform3DVtbl dcomp_mat3d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
    .SetMatrix = dxform_set_mat3d,
    .SetMatrixElement_1 = (void *)dxform_set_elem_a, .SetMatrixElement = (void *)dxform_set_elem_f,
};
static const IDCompositionTransform3DVtbl dcomp_grp3d_vtbl =
{
    .QueryInterface = (void *)dxform_QI, .AddRef = (void *)dxform_AddRef, .Release = (void *)dxform_Release,
};

static HRESULT dcomp_create_transform_obj(const void *vtbl, REFIID iid, BOOL is_2d, void **out)
{
    struct dcomp_transform_obj *t;
    if (!out) return E_POINTER;
    if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY;
    t->lpVtbl = vtbl;
    t->ref = 1;
    t->primary_iid = *iid;
    t->is_2d = is_2d;
    dcomp_module_lock();
    *out = t;
    return S_OK;
}

/* IDCompositionDevice vtable */
static HRESULT WINAPI dd1_QI(IDCompositionDevice *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_1(i), iid, o); }
static ULONG WINAPI dd1_AddRef(IDCompositionDevice *i) { return InterlockedIncrement(&ddev_from_1(i)->ref); }
static ULONG WINAPI dd1_Release(IDCompositionDevice *i) { return dcomp_device_release_common(ddev_from_1(i)); }
static HRESULT WINAPI dd1_Commit(IDCompositionDevice *i) { TRACE("dev1 %p.\n", i); return S_OK; }
static HRESULT WINAPI dd1_WaitForCommitCompletion(IDCompositionDevice *i) { return S_OK; }
static HRESULT WINAPI dd1_GetFrameStatistics(IDCompositionDevice *i, DCOMPOSITION_FRAME_STATISTICS *s) { return dcomp_device_get_frame_stats(s); }
static HRESULT WINAPI dd1_CreateTargetForHwnd(IDCompositionDevice *i, HWND hwnd, BOOL topmost, IDCompositionTarget **t) { return dcomp_device_create_target(ddev_from_1(i), hwnd, topmost, t); }
static HRESULT WINAPI dd1_CreateVisual(IDCompositionDevice *i, IDCompositionVisual **v)
{
    IDCompositionVisual2 *v2 = NULL;
    HRESULT hr = dcomp_visual_create(&v2);
    if (SUCCEEDED(hr)) *v = (IDCompositionVisual *)v2;
    return hr;
}
static HRESULT WINAPI dd1_CreateSurface(IDCompositionDevice *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionSurface **s)
{
    IDCompositionVirtualSurface *vs = NULL;
    HRESULT hr = dcomp_surface_create(ddev_from_1(i)->rendering_device, w, h, fmt, alpha, FALSE, &vs);
    if (SUCCEEDED(hr)) *s = (IDCompositionSurface *)vs;
    return hr;
}
static HRESULT WINAPI dd1_CreateVirtualSurface(IDCompositionDevice *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionVirtualSurface **s)
{
    return dcomp_surface_create(ddev_from_1(i)->rendering_device, w, h, fmt, alpha, TRUE, s);
}
static HRESULT WINAPI dd1_CreateSurfaceFromHandle(IDCompositionDevice *i, HANDLE h, IUnknown **s)
{
    IDCompositionVirtualSurface *vs = NULL;
    HRESULT hr;
    FIXME("dev %p, handle %p, out %p.\n", i, h, s);
    if (!h || !s) return E_INVALIDARG;
    hr = dcomp_surface_create(ddev_from_1(i)->rendering_device, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, FALSE, &vs);
    if (SUCCEEDED(hr)) *s = (IUnknown *)vs;
    return hr;
}
static HRESULT WINAPI dd1_CreateSurfaceFromHwnd(IDCompositionDevice *i, HWND hwnd, IUnknown **s)
{
    IDCompositionVirtualSurface *vs = NULL;
    HRESULT hr;
    if (!hwnd || !s) return E_INVALIDARG;
    hr = dcomp_surface_create(ddev_from_1(i)->rendering_device, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, FALSE, &vs);
    if (SUCCEEDED(hr)) *s = (IUnknown *)vs;
    return hr;
}
static HRESULT WINAPI dd1_CreateTranslateTransform(IDCompositionDevice *i, IDCompositionTranslateTransform **t) { return dcomp_create_transform_obj(&dcomp_tx2d_vtbl, &IID_IDCompositionTranslateTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd1_CreateScaleTransform(IDCompositionDevice *i, IDCompositionScaleTransform **t) { return dcomp_create_transform_obj(&dcomp_sc2d_vtbl, &IID_IDCompositionScaleTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd1_CreateRotateTransform(IDCompositionDevice *i, IDCompositionRotateTransform **t) { return dcomp_create_transform_obj(&dcomp_rot2d_vtbl, &IID_IDCompositionRotateTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd1_CreateSkewTransform(IDCompositionDevice *i, IDCompositionSkewTransform **t) { return dcomp_create_transform_obj(&dcomp_skew2d_vtbl, &IID_IDCompositionSkewTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd1_CreateMatrixTransform(IDCompositionDevice *i, IDCompositionMatrixTransform **t) { return dcomp_create_transform_obj(&dcomp_mat2d_vtbl, &IID_IDCompositionMatrixTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd1_CreateTransformGroup(IDCompositionDevice *i, IDCompositionTransform **ts, UINT n, IDCompositionTransform **g) { return dcomp_create_transform_obj(&dcomp_grp2d_vtbl, &IID_IDCompositionTransform, TRUE, (void **)g); }
static HRESULT WINAPI dd1_CreateTranslateTransform3D(IDCompositionDevice *i, IDCompositionTranslateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_tx3d_vtbl, &IID_IDCompositionTranslateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd1_CreateScaleTransform3D(IDCompositionDevice *i, IDCompositionScaleTransform3D **t) { return dcomp_create_transform_obj(&dcomp_sc3d_vtbl, &IID_IDCompositionScaleTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd1_CreateRotateTransform3D(IDCompositionDevice *i, IDCompositionRotateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_rot3d_vtbl, &IID_IDCompositionRotateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd1_CreateMatrixTransform3D(IDCompositionDevice *i, IDCompositionMatrixTransform3D **t) { return dcomp_create_transform_obj(&dcomp_mat3d_vtbl, &IID_IDCompositionMatrixTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd1_CreateTransform3DGroup(IDCompositionDevice *i, IDCompositionTransform3D **ts, UINT n, IDCompositionTransform3D **g) { return dcomp_create_transform_obj(&dcomp_grp3d_vtbl, &IID_IDCompositionTransform3D, FALSE, (void **)g); }
static HRESULT WINAPI dd1_CreateEffectGroup(IDCompositionDevice *i, IDCompositionEffectGroup **e) { return dcomp_create_effect_group(e); }
static HRESULT WINAPI dd1_CreateRectangleClip(IDCompositionDevice *i, IDCompositionRectangleClip **c) { return dcomp_create_rect_clip(c); }
static HRESULT WINAPI dd1_CreateAnimation(IDCompositionDevice *i, IDCompositionAnimation **a) { return dcomp_create_animation_com(a); }
static HRESULT WINAPI dd1_CheckDeviceState(IDCompositionDevice *i, BOOL *valid) { if (!valid) return E_INVALIDARG; *valid = TRUE; return S_OK; }

static const IDCompositionDeviceVtbl dcomp_dev1_vtbl =
{
    dd1_QI, dd1_AddRef, dd1_Release,
    dd1_Commit, dd1_WaitForCommitCompletion, dd1_GetFrameStatistics,
    dd1_CreateTargetForHwnd, dd1_CreateVisual, dd1_CreateSurface, dd1_CreateVirtualSurface,
    dd1_CreateSurfaceFromHandle, dd1_CreateSurfaceFromHwnd,
    dd1_CreateTranslateTransform, dd1_CreateScaleTransform, dd1_CreateRotateTransform,
    dd1_CreateSkewTransform, dd1_CreateMatrixTransform, dd1_CreateTransformGroup,
    dd1_CreateTranslateTransform3D, dd1_CreateScaleTransform3D, dd1_CreateRotateTransform3D,
    dd1_CreateMatrixTransform3D, dd1_CreateTransform3DGroup,
    dd1_CreateEffectGroup, dd1_CreateRectangleClip, dd1_CreateAnimation, dd1_CheckDeviceState,
};

/* IDCompositionDevice3 (extends IDCompositionDevice2) */
static HRESULT WINAPI dd3_QI(IDCompositionDevice3 *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_3(i), iid, o); }
static ULONG WINAPI dd3_AddRef(IDCompositionDevice3 *i) { return InterlockedIncrement(&ddev_from_3(i)->ref); }
static ULONG WINAPI dd3_Release(IDCompositionDevice3 *i) { return dcomp_device_release_common(ddev_from_3(i)); }
static HRESULT WINAPI dd3_Commit(IDCompositionDevice3 *i) { TRACE("dev3 %p.\n", i); return S_OK; }
static HRESULT WINAPI dd3_WaitForCommitCompletion(IDCompositionDevice3 *i) { return S_OK; }
static HRESULT WINAPI dd3_GetFrameStatistics(IDCompositionDevice3 *i, DCOMPOSITION_FRAME_STATISTICS *s) { return dcomp_device_get_frame_stats(s); }
static HRESULT WINAPI dd3_CreateVisual(IDCompositionDevice3 *i, IDCompositionVisual2 **v) { return dcomp_visual_create(v); }
static HRESULT WINAPI dd3_CreateSurfaceFactory(IDCompositionDevice3 *i, IUnknown *rdev, IDCompositionSurfaceFactory **out)
{
    struct dcomp_surface_factory *f;
    if (!out) return E_POINTER;
    f = calloc(1, sizeof(*f));
    if (!f) return E_OUTOFMEMORY;
    f->ISurfFac_iface.lpVtbl = &dsf_vtbl;
    f->ref = 1;
    if (rdev) { f->rendering_device = rdev; IUnknown_AddRef(rdev); }
    dcomp_module_lock();
    *out = &f->ISurfFac_iface;
    return S_OK;
}
static HRESULT WINAPI dd3_CreateSurface(IDCompositionDevice3 *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionSurface **s)
{
    IDCompositionVirtualSurface *vs = NULL;
    HRESULT hr = dcomp_surface_create(ddev_from_3(i)->rendering_device, w, h, fmt, alpha, FALSE, &vs);
    if (SUCCEEDED(hr)) *s = (IDCompositionSurface *)vs;
    return hr;
}
static HRESULT WINAPI dd3_CreateVirtualSurface(IDCompositionDevice3 *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE alpha, IDCompositionVirtualSurface **s)
{
    return dcomp_surface_create(ddev_from_3(i)->rendering_device, w, h, fmt, alpha, TRUE, s);
}
static HRESULT WINAPI dd3_CreateTranslateTransform(IDCompositionDevice3 *i, IDCompositionTranslateTransform **t) { return dcomp_create_transform_obj(&dcomp_tx2d_vtbl, &IID_IDCompositionTranslateTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd3_CreateScaleTransform(IDCompositionDevice3 *i, IDCompositionScaleTransform **t) { return dcomp_create_transform_obj(&dcomp_sc2d_vtbl, &IID_IDCompositionScaleTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd3_CreateRotateTransform(IDCompositionDevice3 *i, IDCompositionRotateTransform **t) { return dcomp_create_transform_obj(&dcomp_rot2d_vtbl, &IID_IDCompositionRotateTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd3_CreateSkewTransform(IDCompositionDevice3 *i, IDCompositionSkewTransform **t) { return dcomp_create_transform_obj(&dcomp_skew2d_vtbl, &IID_IDCompositionSkewTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd3_CreateMatrixTransform(IDCompositionDevice3 *i, IDCompositionMatrixTransform **t) { return dcomp_create_transform_obj(&dcomp_mat2d_vtbl, &IID_IDCompositionMatrixTransform, TRUE, (void **)t); }
static HRESULT WINAPI dd3_CreateTransformGroup(IDCompositionDevice3 *i, IDCompositionTransform **ts, UINT n, IDCompositionTransform **g) { return dcomp_create_transform_obj(&dcomp_grp2d_vtbl, &IID_IDCompositionTransform, TRUE, (void **)g); }
static HRESULT WINAPI dd3_CreateTranslateTransform3D(IDCompositionDevice3 *i, IDCompositionTranslateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_tx3d_vtbl, &IID_IDCompositionTranslateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd3_CreateScaleTransform3D(IDCompositionDevice3 *i, IDCompositionScaleTransform3D **t) { return dcomp_create_transform_obj(&dcomp_sc3d_vtbl, &IID_IDCompositionScaleTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd3_CreateRotateTransform3D(IDCompositionDevice3 *i, IDCompositionRotateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_rot3d_vtbl, &IID_IDCompositionRotateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd3_CreateMatrixTransform3D(IDCompositionDevice3 *i, IDCompositionMatrixTransform3D **t) { return dcomp_create_transform_obj(&dcomp_mat3d_vtbl, &IID_IDCompositionMatrixTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI dd3_CreateTransform3DGroup(IDCompositionDevice3 *i, IDCompositionTransform3D **ts, UINT n, IDCompositionTransform3D **g) { return dcomp_create_transform_obj(&dcomp_grp3d_vtbl, &IID_IDCompositionTransform3D, FALSE, (void **)g); }
static HRESULT WINAPI dd3_CreateEffectGroup(IDCompositionDevice3 *i, IDCompositionEffectGroup **e) { return dcomp_create_effect_group(e); }
static HRESULT WINAPI dd3_CreateRectangleClip(IDCompositionDevice3 *i, IDCompositionRectangleClip **c) { return dcomp_create_rect_clip(c); }
static HRESULT WINAPI dd3_CreateAnimation(IDCompositionDevice3 *i, IDCompositionAnimation **a) { return dcomp_create_animation_com(a); }
static HRESULT WINAPI dd3_CreateGaussianBlur(IDCompositionDevice3 *i, IDCompositionGaussianBlurEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateBrightness(IDCompositionDevice3 *i, IDCompositionBrightnessEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateColorMatrix(IDCompositionDevice3 *i, IDCompositionColorMatrixEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateShadow(IDCompositionDevice3 *i, IDCompositionShadowEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateHueRotation(IDCompositionDevice3 *i, IDCompositionHueRotationEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateSaturation(IDCompositionDevice3 *i, IDCompositionSaturationEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateTurbulence(IDCompositionDevice3 *i, IDCompositionTurbulenceEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateLinearTransfer(IDCompositionDevice3 *i, IDCompositionLinearTransferEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateTableTransfer(IDCompositionDevice3 *i, IDCompositionTableTransferEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateComposite(IDCompositionDevice3 *i, IDCompositionCompositeEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateBlend(IDCompositionDevice3 *i, IDCompositionBlendEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateArithmeticComposite(IDCompositionDevice3 *i, IDCompositionArithmeticCompositeEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dd3_CreateAffineTransform2D(IDCompositionDevice3 *i, IDCompositionAffineTransform2DEffect **e) { FIXME("stub\n"); if (!e) return E_POINTER; *e = NULL; return E_NOTIMPL; }

static const IDCompositionDevice3Vtbl dcomp_dev3_vtbl =
{
    dd3_QI, dd3_AddRef, dd3_Release,
    dd3_Commit, dd3_WaitForCommitCompletion, dd3_GetFrameStatistics,
    dd3_CreateVisual, dd3_CreateSurfaceFactory, dd3_CreateSurface, dd3_CreateVirtualSurface,
    dd3_CreateTranslateTransform, dd3_CreateScaleTransform, dd3_CreateRotateTransform,
    dd3_CreateSkewTransform, dd3_CreateMatrixTransform, dd3_CreateTransformGroup,
    dd3_CreateTranslateTransform3D, dd3_CreateScaleTransform3D, dd3_CreateRotateTransform3D,
    dd3_CreateMatrixTransform3D, dd3_CreateTransform3DGroup,
    dd3_CreateEffectGroup, dd3_CreateRectangleClip, dd3_CreateAnimation,
    dd3_CreateGaussianBlur, dd3_CreateBrightness, dd3_CreateColorMatrix, dd3_CreateShadow,
    dd3_CreateHueRotation, dd3_CreateSaturation, dd3_CreateTurbulence, dd3_CreateLinearTransfer,
    dd3_CreateTableTransfer, dd3_CreateComposite, dd3_CreateBlend, dd3_CreateArithmeticComposite,
    dd3_CreateAffineTransform2D,
};

/* IDCompositionDesktopDevice (extends IDCompositionDevice2) */
static HRESULT WINAPI ddesk_QI(IDCompositionDesktopDevice *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_desk(i), iid, o); }
static ULONG WINAPI ddesk_AddRef(IDCompositionDesktopDevice *i) { return InterlockedIncrement(&ddev_from_desk(i)->ref); }
static ULONG WINAPI ddesk_Release(IDCompositionDesktopDevice *i) { return dcomp_device_release_common(ddev_from_desk(i)); }
static HRESULT WINAPI ddesk_Commit(IDCompositionDesktopDevice *i) { return S_OK; }
static HRESULT WINAPI ddesk_WaitForCommitCompletion(IDCompositionDesktopDevice *i) { return S_OK; }
static HRESULT WINAPI ddesk_GetFrameStatistics(IDCompositionDesktopDevice *i, DCOMPOSITION_FRAME_STATISTICS *s) { return dcomp_device_get_frame_stats(s); }
static HRESULT WINAPI ddesk_CreateVisual(IDCompositionDesktopDevice *i, IDCompositionVisual2 **v) { return dcomp_visual_create(v); }
static HRESULT WINAPI ddesk_CreateSurfaceFactory(IDCompositionDesktopDevice *i, IUnknown *r, IDCompositionSurfaceFactory **o) { return dd3_CreateSurfaceFactory(&ddev_from_desk(i)->IDevice3_iface, r, o); }
static HRESULT WINAPI ddesk_CreateSurface(IDCompositionDesktopDevice *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE a, IDCompositionSurface **s) { return dd3_CreateSurface(&ddev_from_desk(i)->IDevice3_iface, w, h, fmt, a, s); }
static HRESULT WINAPI ddesk_CreateVirtualSurface(IDCompositionDesktopDevice *i, UINT w, UINT h, DXGI_FORMAT fmt, DXGI_ALPHA_MODE a, IDCompositionVirtualSurface **s) { return dd3_CreateVirtualSurface(&ddev_from_desk(i)->IDevice3_iface, w, h, fmt, a, s); }
static HRESULT WINAPI ddesk_CreateTranslateTransform(IDCompositionDesktopDevice *i, IDCompositionTranslateTransform **t) { return dcomp_create_transform_obj(&dcomp_tx2d_vtbl, &IID_IDCompositionTranslateTransform, TRUE, (void **)t); }
static HRESULT WINAPI ddesk_CreateScaleTransform(IDCompositionDesktopDevice *i, IDCompositionScaleTransform **t) { return dcomp_create_transform_obj(&dcomp_sc2d_vtbl, &IID_IDCompositionScaleTransform, TRUE, (void **)t); }
static HRESULT WINAPI ddesk_CreateRotateTransform(IDCompositionDesktopDevice *i, IDCompositionRotateTransform **t) { return dcomp_create_transform_obj(&dcomp_rot2d_vtbl, &IID_IDCompositionRotateTransform, TRUE, (void **)t); }
static HRESULT WINAPI ddesk_CreateSkewTransform(IDCompositionDesktopDevice *i, IDCompositionSkewTransform **t) { return dcomp_create_transform_obj(&dcomp_skew2d_vtbl, &IID_IDCompositionSkewTransform, TRUE, (void **)t); }
static HRESULT WINAPI ddesk_CreateMatrixTransform(IDCompositionDesktopDevice *i, IDCompositionMatrixTransform **t) { return dcomp_create_transform_obj(&dcomp_mat2d_vtbl, &IID_IDCompositionMatrixTransform, TRUE, (void **)t); }
static HRESULT WINAPI ddesk_CreateTransformGroup(IDCompositionDesktopDevice *i, IDCompositionTransform **ts, UINT n, IDCompositionTransform **g) { return dcomp_create_transform_obj(&dcomp_grp2d_vtbl, &IID_IDCompositionTransform, TRUE, (void **)g); }
static HRESULT WINAPI ddesk_CreateTranslateTransform3D(IDCompositionDesktopDevice *i, IDCompositionTranslateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_tx3d_vtbl, &IID_IDCompositionTranslateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI ddesk_CreateScaleTransform3D(IDCompositionDesktopDevice *i, IDCompositionScaleTransform3D **t) { return dcomp_create_transform_obj(&dcomp_sc3d_vtbl, &IID_IDCompositionScaleTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI ddesk_CreateRotateTransform3D(IDCompositionDesktopDevice *i, IDCompositionRotateTransform3D **t) { return dcomp_create_transform_obj(&dcomp_rot3d_vtbl, &IID_IDCompositionRotateTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI ddesk_CreateMatrixTransform3D(IDCompositionDesktopDevice *i, IDCompositionMatrixTransform3D **t) { return dcomp_create_transform_obj(&dcomp_mat3d_vtbl, &IID_IDCompositionMatrixTransform3D, FALSE, (void **)t); }
static HRESULT WINAPI ddesk_CreateTransform3DGroup(IDCompositionDesktopDevice *i, IDCompositionTransform3D **ts, UINT n, IDCompositionTransform3D **g) { return dcomp_create_transform_obj(&dcomp_grp3d_vtbl, &IID_IDCompositionTransform3D, FALSE, (void **)g); }
static HRESULT WINAPI ddesk_CreateEffectGroup(IDCompositionDesktopDevice *i, IDCompositionEffectGroup **e) { return dcomp_create_effect_group(e); }
static HRESULT WINAPI ddesk_CreateRectangleClip(IDCompositionDesktopDevice *i, IDCompositionRectangleClip **c) { return dcomp_create_rect_clip(c); }
static HRESULT WINAPI ddesk_CreateAnimation(IDCompositionDesktopDevice *i, IDCompositionAnimation **a) { return dcomp_create_animation_com(a); }
static HRESULT WINAPI ddesk_CreateTargetForHwnd(IDCompositionDesktopDevice *i, HWND hwnd, BOOL topmost, IDCompositionTarget **t) { return dcomp_device_create_target(ddev_from_desk(i), hwnd, topmost, t); }
static HRESULT WINAPI ddesk_CreateSurfaceFromHandle(IDCompositionDesktopDevice *i, HANDLE h, IUnknown **s) { return dd1_CreateSurfaceFromHandle(&ddev_from_desk(i)->IDevice_iface, h, s); }
static HRESULT WINAPI ddesk_CreateSurfaceFromHwnd(IDCompositionDesktopDevice *i, HWND h, IUnknown **s) { return dd1_CreateSurfaceFromHwnd(&ddev_from_desk(i)->IDevice_iface, h, s); }

static const IDCompositionDesktopDeviceVtbl dcomp_desk_vtbl =
{
    ddesk_QI, ddesk_AddRef, ddesk_Release,
    ddesk_Commit, ddesk_WaitForCommitCompletion, ddesk_GetFrameStatistics,
    ddesk_CreateVisual, ddesk_CreateSurfaceFactory, ddesk_CreateSurface, ddesk_CreateVirtualSurface,
    ddesk_CreateTranslateTransform, ddesk_CreateScaleTransform, ddesk_CreateRotateTransform,
    ddesk_CreateSkewTransform, ddesk_CreateMatrixTransform, ddesk_CreateTransformGroup,
    ddesk_CreateTranslateTransform3D, ddesk_CreateScaleTransform3D, ddesk_CreateRotateTransform3D,
    ddesk_CreateMatrixTransform3D, ddesk_CreateTransform3DGroup,
    ddesk_CreateEffectGroup, ddesk_CreateRectangleClip, ddesk_CreateAnimation,
    ddesk_CreateTargetForHwnd, ddesk_CreateSurfaceFromHandle, ddesk_CreateSurfaceFromHwnd,
};

static HRESULT WINAPI dp1_QI(IUnknown *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_p1(i), iid, o); }
static ULONG WINAPI dp1_AddRef(IUnknown *i) { return InterlockedIncrement(&ddev_from_p1(i)->ref); }
static ULONG WINAPI dp1_Release(IUnknown *i) { return dcomp_device_release_common(ddev_from_p1(i)); }

static HRESULT WINAPI dp2_QI(IUnknown *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_p2(i), iid, o); }
static ULONG WINAPI dp2_AddRef(IUnknown *i) { return InterlockedIncrement(&ddev_from_p2(i)->ref); }
static ULONG WINAPI dp2_Release(IUnknown *i) { return dcomp_device_release_common(ddev_from_p2(i)); }

static HRESULT WINAPI dp3_QI(IUnknown *i, REFIID iid, void **o) { return dcomp_device_qi_common(ddev_from_p3(i), iid, o); }
static ULONG WINAPI dp3_AddRef(IUnknown *i) { return InterlockedIncrement(&ddev_from_p3(i)->ref); }
static ULONG WINAPI dp3_Release(IUnknown *i) { return dcomp_device_release_common(ddev_from_p3(i)); }

/* IDCompositionDevicePartner1::OpenSharedResource(HANDLE, REFIID, void **) at slot 29 */
static HRESULT WINAPI dp1_OpenSharedResource(IUnknown *i, HANDLE handle, REFIID iid, void **out, void *a4)
{
    struct dcomp_device *d = ddev_from_p1(i);
    IDCompositionVisual2 *vis = NULL;
    HRESULT hr;

    FIXME("handle %p, iid %s, out %p.\n", handle, debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(iid, &IID_IDCompositionTarget))
    {
        struct dcomp_target *t = calloc(1, sizeof(*t));
        if (!t) return E_OUTOFMEMORY;
        t->IDCompositionTarget_iface.lpVtbl = &dcomp_target_vtbl;
        t->ref = 1;
        t->device = d;
        t->shared_data = dcomp_map_shared_handle(handle);
        if (t->shared_data && t->shared_data->hwnd_val)
            t->hwnd = (HWND)(ULONG_PTR)t->shared_data->hwnd_val;
        IDCompositionDevice_AddRef(&d->IDevice_iface);
        EnterCriticalSection(&d->cs);
        list_add_tail(&d->targets, &t->device_entry);
        LeaveCriticalSection(&d->cs);
        dcomp_module_lock();
        *out = &t->IDCompositionTarget_iface;
        return S_OK;
    }

    if (FAILED(hr = dcomp_visual_create(&vis))) return hr;
    dvis_from_i(vis)->shared_data = dcomp_map_shared_handle(handle);
    hr = IDCompositionVisual2_QueryInterface(vis, iid, out);
    IDCompositionVisual2_Release(vis);
    return hr;
}

#define DEFINE_DCOMP_PARTNER_SLOT(pfx, n) \
static HRESULT WINAPI __attribute__((unused)) pfx##_slot##n(IUnknown *i, void *a1, void *a2, void *a3, void *a4) \
{ \
    FIXME(#pfx " slot %u (%p, %p, %p, %p) stub!\n", n, a1, a2, a3, a4); \
    return S_OK; \
}

#define DEFINE_DCOMP_PARTNER_SLOTS(pfx) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 3)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 4)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 5)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 6) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 7)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 8)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 9)  DEFINE_DCOMP_PARTNER_SLOT(pfx, 10) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 11) DEFINE_DCOMP_PARTNER_SLOT(pfx, 12) DEFINE_DCOMP_PARTNER_SLOT(pfx, 13) DEFINE_DCOMP_PARTNER_SLOT(pfx, 14) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 15) DEFINE_DCOMP_PARTNER_SLOT(pfx, 16) DEFINE_DCOMP_PARTNER_SLOT(pfx, 17) DEFINE_DCOMP_PARTNER_SLOT(pfx, 18) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 19) DEFINE_DCOMP_PARTNER_SLOT(pfx, 20) DEFINE_DCOMP_PARTNER_SLOT(pfx, 21) DEFINE_DCOMP_PARTNER_SLOT(pfx, 22) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 23) DEFINE_DCOMP_PARTNER_SLOT(pfx, 24) DEFINE_DCOMP_PARTNER_SLOT(pfx, 25) DEFINE_DCOMP_PARTNER_SLOT(pfx, 26) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 27) DEFINE_DCOMP_PARTNER_SLOT(pfx, 28) DEFINE_DCOMP_PARTNER_SLOT(pfx, 29) DEFINE_DCOMP_PARTNER_SLOT(pfx, 30) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 31) DEFINE_DCOMP_PARTNER_SLOT(pfx, 32) DEFINE_DCOMP_PARTNER_SLOT(pfx, 33) DEFINE_DCOMP_PARTNER_SLOT(pfx, 34) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 35) DEFINE_DCOMP_PARTNER_SLOT(pfx, 36) DEFINE_DCOMP_PARTNER_SLOT(pfx, 37) DEFINE_DCOMP_PARTNER_SLOT(pfx, 38) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 39) DEFINE_DCOMP_PARTNER_SLOT(pfx, 40) DEFINE_DCOMP_PARTNER_SLOT(pfx, 41) DEFINE_DCOMP_PARTNER_SLOT(pfx, 42) \
    DEFINE_DCOMP_PARTNER_SLOT(pfx, 43) DEFINE_DCOMP_PARTNER_SLOT(pfx, 44) DEFINE_DCOMP_PARTNER_SLOT(pfx, 45) DEFINE_DCOMP_PARTNER_SLOT(pfx, 46)

DEFINE_DCOMP_PARTNER_SLOTS(dp1)
DEFINE_DCOMP_PARTNER_SLOTS(dp2)
DEFINE_DCOMP_PARTNER_SLOTS(dp3)

#define LIST_DCOMP_PARTNER_SLOTS(pfx) \
    pfx##_slot3,  pfx##_slot4,  pfx##_slot5,  pfx##_slot6,  pfx##_slot7,  pfx##_slot8,  pfx##_slot9,  pfx##_slot10, \
    pfx##_slot11, pfx##_slot12, pfx##_slot13, pfx##_slot14, pfx##_slot15, pfx##_slot16, pfx##_slot17, pfx##_slot18, \
    pfx##_slot19, pfx##_slot20, pfx##_slot21, pfx##_slot22, pfx##_slot23, pfx##_slot24, pfx##_slot25, pfx##_slot26, \
    pfx##_slot27, pfx##_slot28, pfx##_slot29, pfx##_slot30, pfx##_slot31, pfx##_slot32, pfx##_slot33, pfx##_slot34, \
    pfx##_slot35, pfx##_slot36, pfx##_slot37, pfx##_slot38, pfx##_slot39, pfx##_slot40, pfx##_slot41, pfx##_slot42, \
    pfx##_slot43, pfx##_slot44, pfx##_slot45, pfx##_slot46

struct dcomp_partner_vtbl
{
    HRESULT (WINAPI *QueryInterface)(IUnknown *i, REFIID iid, void **o);
    ULONG (WINAPI *AddRef)(IUnknown *i);
    ULONG (WINAPI *Release)(IUnknown *i);
    HRESULT (WINAPI *slots[44])(IUnknown *i, void *a1, void *a2, void *a3, void *a4);
};

static const struct dcomp_partner_vtbl dcomp_partner1_vtbl =
{
    dp1_QI, dp1_AddRef, dp1_Release,
    {
        dp1_slot3,  dp1_slot4,  dp1_slot5,  dp1_slot6,  dp1_slot7,  dp1_slot8,  dp1_slot9,  dp1_slot10,
        dp1_slot11, dp1_slot12, dp1_slot13, dp1_slot14, dp1_slot15, dp1_slot16, dp1_slot17, dp1_slot18,
        dp1_slot19, dp1_slot20, dp1_slot21, dp1_slot22, dp1_slot23, dp1_slot24, dp1_slot25, dp1_slot26,
        dp1_slot27, dp1_slot28, (void *)dp1_OpenSharedResource, dp1_slot30, dp1_slot31, dp1_slot32, dp1_slot33, dp1_slot34,
        dp1_slot35, dp1_slot36, dp1_slot37, dp1_slot38, dp1_slot39, dp1_slot40, dp1_slot41, dp1_slot42,
        dp1_slot43, dp1_slot44, dp1_slot45, dp1_slot46,
    }
};
static HRESULT WINAPI dp2_slot46_impl(IUnknown *i, void *a1, void *a2, void *a3, void *a4)
{
    TRACE("dp2 slot 46 (%p, %p, %p, %p).\n", a1, a2, a3, a4);
    if (a1 && a2 && (UINT_PTR)a2 <= 4096)
        memset(a1, 0, (SIZE_T)a2);
    else if (a1 && !a2)
        *(UINT64 *)a1 = 0;
    return S_OK;
}

static const struct dcomp_partner_vtbl dcomp_partner2_vtbl =
{
    dp2_QI, dp2_AddRef, dp2_Release,
    {
        dp2_slot3,  dp2_slot4,  dp2_slot5,  dp2_slot6,  dp2_slot7,  dp2_slot8,  dp2_slot9,  dp2_slot10,
        dp2_slot11, dp2_slot12, dp2_slot13, dp2_slot14, dp2_slot15, dp2_slot16, dp2_slot17, dp2_slot18,
        dp2_slot19, dp2_slot20, dp2_slot21, dp2_slot22, dp2_slot23, dp2_slot24, dp2_slot25, dp2_slot26,
        dp2_slot27, dp2_slot28, dp2_slot29, dp2_slot30, dp2_slot31, dp2_slot32, dp2_slot33, dp2_slot34,
        dp2_slot35, dp2_slot36, dp2_slot37, dp2_slot38, dp2_slot39, dp2_slot40, dp2_slot41, dp2_slot42,
        dp2_slot43, dp2_slot44, dp2_slot45, dp2_slot46_impl,
    }
};
static const struct dcomp_partner_vtbl dcomp_partner3_vtbl = { dp3_QI, dp3_AddRef, dp3_Release, { LIST_DCOMP_PARTNER_SLOTS(dp3) } };

static HRESULT dcomp_create_device_internal(IUnknown *rendering_device, REFIID iid, void **out)
{
    struct dcomp_device *d;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    d = calloc(1, sizeof(*d));
    if (!d) return E_OUTOFMEMORY;
    d->IDevice_iface.lpVtbl = &dcomp_dev1_vtbl;
    d->IDevice3_iface.lpVtbl = &dcomp_dev3_vtbl;
    d->IDesktopDevice_iface.lpVtbl = &dcomp_desk_vtbl;
    d->IPartner1_iface.lpVtbl = (const IUnknownVtbl *)&dcomp_partner1_vtbl;
    d->IPartner2_iface.lpVtbl = (const IUnknownVtbl *)&dcomp_partner2_vtbl;
    d->IPartner3_iface.lpVtbl = (const IUnknownVtbl *)&dcomp_partner3_vtbl;
    d->ref = 1;
    InitializeCriticalSection(&d->cs);
    list_init(&d->targets);
    if (rendering_device) { d->rendering_device = rendering_device; IUnknown_AddRef(rendering_device); }
    dcomp_module_lock();

    hr = dcomp_device_qi_common(d, iid, out);
    dcomp_device_release_common(d);
    return hr;
}

/* =========================================================================
 * Exported DirectComposition Functions
 * ========================================================================= */

HRESULT WINAPI DCompositionCreateDevice(IDXGIDevice *dxgi_device, REFIID iid, void **device)
{
    TRACE("%p, %s, %p.\n", dxgi_device, debugstr_guid(iid), device);
    return dcomp_create_device_internal((IUnknown *)dxgi_device, iid, device);
}

HRESULT WINAPI DCompositionCreateDevice2(IUnknown *rendering_device, REFIID iid, void **device)
{
    TRACE("%p, %s, %p.\n", rendering_device, debugstr_guid(iid), device);
    return dcomp_create_device_internal(rendering_device, iid, device);
}

HRESULT WINAPI DCompositionCreateDevice3(IUnknown *rendering_device, REFIID iid, void **device)
{
    TRACE("%p, %s, %p.\n", rendering_device, debugstr_guid(iid), device);
    return dcomp_create_device_internal(rendering_device, iid, device);
}

HRESULT WINAPI DCompositionAttachMouseDragToHwnd(void *visual, HWND hwnd, BOOL enable)
{
    TRACE("%p, %p, %d.\n", visual, hwnd, enable);
    if (!visual) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI DCompositionAttachMouseWheelToHwnd(void *visual, HWND hwnd, BOOL enable)
{
    TRACE("%p, %p, %d.\n", visual, hwnd, enable);
    if (!visual) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI DCompositionCreateSurfaceHandle(DWORD desired_access,
        SECURITY_ATTRIBUTES *security_attributes, HANDLE *surface_handle)
{
    HANDLE h;
    TRACE("%#lx, %p, %p.\n", desired_access, security_attributes, surface_handle);

    if (!surface_handle) return E_INVALIDARG;
    *surface_handle = NULL;

    h = CreateEventW(security_attributes, TRUE, FALSE, NULL);
    if (!h) return HRESULT_FROM_WIN32(GetLastError());
    *surface_handle = h;
    return S_OK;
}

HRESULT WINAPI DCompositionCreateSharedVisualHandle(void **visual_handle)
{
    HANDLE h;
    struct dcomp_shared_handle_data *data;
    TRACE("%p.\n", visual_handle);

    if (!visual_handle) return E_INVALIDARG;
    *visual_handle = NULL;

    h = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(*data), NULL);
    if (!h) return HRESULT_FROM_WIN32(GetLastError());
    data = MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(*data));
    if (data)
    {
        data->magic = DCOMP_SHARED_HANDLE_MAGIC;
        data->hwnd_val = 0;
        UnmapViewOfFile(data);
    }
    *visual_handle = h;
    return S_OK;
}

HRESULT WINAPI DCompositionGetFrameId(COMPOSITION_FRAME_ID_TYPE frame_id_type,
        COMPOSITION_FRAME_ID *frame_id)
{
    UINT64 freq, now, created_id;

    TRACE("%d, %p.\n", frame_id_type, frame_id);

    if (!frame_id)
        return E_INVALIDARG;

    if (frame_id_type != COMPOSITION_FRAME_ID_CREATED &&
        frame_id_type != COMPOSITION_FRAME_ID_CONFIRMED &&
        frame_id_type != COMPOSITION_FRAME_ID_COMPLETED)
    {
        return E_INVALIDARG;
    }

    now = dcomp_get_qpc_now(&freq);
    created_id = 3 + (now / (freq / DCOMP_FRAME_RATE_HZ));

    if (frame_id_type == COMPOSITION_FRAME_ID_CREATED)
        *frame_id = created_id;
    else if (frame_id_type == COMPOSITION_FRAME_ID_CONFIRMED)
        *frame_id = created_id - 1;
    else
        *frame_id = created_id - 2;

    return S_OK;
}

HRESULT WINAPI DCompositionGetStatistics(COMPOSITION_FRAME_ID frame_id,
        COMPOSITION_FRAME_STATS *frame_stats, UINT target_id_count,
        COMPOSITION_TARGET_ID *target_ids, UINT *actual_target_id_count)
{
    UINT64 freq, now, period;

    TRACE("%I64u, %p, %u, %p, %p.\n", frame_id, frame_stats, target_id_count,
          target_ids, actual_target_id_count);

    if (!frame_stats || !frame_id)
        return E_INVALIDARG;
    if (target_id_count && !target_ids)
        return E_INVALIDARG;

    now = dcomp_get_qpc_now(&freq);
    period = freq / DCOMP_FRAME_RATE_HZ;
    if (!period)
        period = 1;

    frame_stats->framePeriod = period;
    frame_stats->startTime = now;
    frame_stats->targetTime = now + period;

    if (actual_target_id_count)
        *actual_target_id_count = 0;

    return S_OK;
}

HRESULT WINAPI DCompositionGetTargetStatistics(COMPOSITION_FRAME_ID frame_id,
        const COMPOSITION_TARGET_ID *target_id, COMPOSITION_TARGET_STATS *target_stats)
{
    UINT64 freq, now, period;

    TRACE("%I64u, %p, %p.\n", frame_id, target_id, target_stats);

    if (!frame_id || !target_id || !target_stats)
        return E_INVALIDARG;

    now = dcomp_get_qpc_now(&freq);
    period = freq / DCOMP_FRAME_RATE_HZ;
    if (!period)
        period = 1;

    memset(target_stats, 0, sizeof(*target_stats));
    target_stats->presentTime = now;
    target_stats->vblankDuration = period;
    target_stats->presentedStats.presentCount = 1;
    target_stats->presentedStats.refreshCount = 1;
    target_stats->presentedStats.virtualRefreshCount = 1;
    target_stats->presentedStats.time = now;
    target_stats->completedStats = target_stats->presentedStats;

    return S_OK;
}

HRESULT WINAPI DCompositionBoostCompositorClock(BOOL enable)
{
    TRACE("%d.\n", enable);
    return S_OK;
}

DWORD WINAPI DCompositionWaitForCompositorClock(UINT count, const HANDLE *handles,
        DWORD timeout_ms)
{
    DWORD wait_ms, ret;

    TRACE("%u, %p, %lu.\n", count, handles, timeout_ms);

    if (count && !handles)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return WAIT_FAILED;
    }

    wait_ms = (timeout_ms < DCOMP_FRAME_PERIOD_MS) ? timeout_ms : DCOMP_FRAME_PERIOD_MS;

    if (count)
    {
        ret = WaitForMultipleObjects(count, handles, FALSE, wait_ms);
        if (ret != WAIT_TIMEOUT)
            return ret;
    }
    else if (wait_ms)
    {
        Sleep(wait_ms);
    }

    if (timeout_ms < DCOMP_FRAME_PERIOD_MS)
        return WAIT_TIMEOUT;

    return WAIT_OBJECT_0 + count;
}

HRESULT WINAPI CreatePresentationFactory(IUnknown *d3d_device, REFIID iid,
        void **presentation_factory)
{
    FIXME("%p, %s, %p.\n", d3d_device, debugstr_guid(iid), presentation_factory);

    if (!presentation_factory)
        return E_POINTER;
    *presentation_factory = NULL;

    if (!d3d_device || !iid)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI CompileEffectDescription(const void *desc, void **compiled)
{
    FIXME("%p, %p.\n", desc, compiled);
    if (!compiled) return E_POINTER;
    *compiled = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateEffectDescription(void *effect_source, void *anim_props, void **desc)
{
    FIXME("%p, %p, %p.\n", effect_source, anim_props, desc);
    if (!desc) return E_POINTER;
    *desc = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DeserializeEffectDescription(const void *data, ULONG size, void **desc)
{
    FIXME("%p, %lu, %p.\n", data, size, desc);
    if (!desc) return E_POINTER;
    *desc = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SerializeEffectDescription(const void *desc, void **serialized)
{
    FIXME("%p, %p.\n", desc, serialized);
    if (!serialized) return E_POINTER;
    *serialized = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return dcomp_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;

    TRACE("%s, %p.\n", debugstr_hstring(classid), factory);

    if (!factory)
        return E_POINTER;
    *factory = NULL;

    if (!classid)
        return E_INVALIDARG;

    name = WindowsGetStringRawBuffer(classid, NULL);
    if (!name)
        return E_INVALIDARG;

    if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Compositor))
        *factory = compositor_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_CompositionCapabilities))
        *factory = composition_capabilities_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_CompositionObject))
        *factory = composition_object_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_CompositionEasingFunction))
        *factory = composition_easing_function_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_CompositionEffectSourceParameter))
        *factory = composition_effect_source_parameter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_CompositionPath))
        *factory = composition_path_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_ExpressionAnimation))
        *factory = expression_animation_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_AnimationController))
        *factory = animation_controller_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Effects_SceneLightingEffect))
        *factory = scene_lighting_effect_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Interactions_InteractionTracker))
        *factory = interaction_tracker_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Interactions_VisualInteractionSource))
        *factory = visual_interaction_source_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Interactions_InteractionTrackerInertiaRestingValue))
        *factory = interaction_tracker_inertia_resting_value_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_Composition_Interactions_CompositionConditionalValue))
        *factory = composition_conditional_value_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_UIContext))
        *factory = ui_context_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_UI_UIContentRoot))
        *factory = ui_content_root_factory;

    if (*factory)
    {
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }

    FIXME("Unknown WinRT class %s.\n", debugstr_w(name));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("%s, %s, %p.\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DwmEnableMMCSS(BOOL enable)
{
    TRACE("%d.\n", enable);
    return S_OK;
}

HRESULT WINAPI DwmFlush(void)
{
    TRACE("().\n");
    return S_OK;
}

HRESULT WINAPI DwmpEnableDDASupport(void)
{
    TRACE("().\n");
    return S_OK;
}

HRESULT WINAPI dcomp_ordinal_1031(void *arg1, void *arg2, void *arg3)
{
    FIXME("%p, %p, %p.\n", arg1, arg2, arg3);
    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1038(HANDLE handle, void **out)
{
    FIXME("%p, %p.\n", handle, out);

    if (!handle || !out)
        return E_INVALIDARG;
    *out = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1039(void *arg1, void *arg2, void **out)
{
    FIXME("%p, %p, %p.\n", arg1, arg2, out);

    if (!arg2 || !out)
        return E_INVALIDARG;
    *out = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1041(void *arg1, void **out_obj, HANDLE *out_handle)
{
    FIXME("%p, %p, %p.\n", arg1, out_obj, out_handle);

    if (!out_obj || !out_handle)
        return E_INVALIDARG;
    *out_obj = NULL;
    *out_handle = INVALID_HANDLE_VALUE;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1042(DWORD flags)
{
    TRACE("%#lx.\n", flags);
    InterlockedExchange(&dcomp_internal_flags, (LONG)flags);
    return S_OK;
}
