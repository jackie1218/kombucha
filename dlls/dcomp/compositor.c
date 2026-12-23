/*
 * Windows.UI.Composition Compositor, Targets, Capabilities, UIContext, and Factories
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
#include "dcomp.h"

WINE_DEFAULT_DEBUG_CHANNEL(dcomp);

typedef HRESULT (WINAPI *pfn_GetDispatcherQueueForCurrentThread)(IDispatcherQueue **);

static IDispatcherQueue *try_get_thread_dispatcher_queue(void)
{
    HMODULE hmod;
    pfn_GetDispatcherQueueForCurrentThread pfn;
    IDispatcherQueue *dq = NULL;

    hmod = GetModuleHandleW(L"coremessaging.dll");
    if (!hmod)
        return NULL;

    pfn = (pfn_GetDispatcherQueueForCurrentThread)GetProcAddress(hmod, "GetDispatcherQueueForCurrentThread");
    if (!pfn)
        return NULL;

    if (SUCCEEDED(pfn(&dq)))
        return dq;
    return NULL;
}

static HWND try_get_current_corewindow_hwnd(void)
{
    HSTRING cls = NULL;
    ICoreWindowStatic *cw_statics = NULL;
    ICoreWindow *cw = NULL;
    ICoreWindowInterop *interop = NULL;
    HWND hwnd = NULL;

    if (SUCCEEDED(comp_hstring_create(RuntimeClass_Windows_UI_Core_CoreWindow, &cls)))
    {
        if (SUCCEEDED(RoGetActivationFactory(cls, &IID_ICoreWindowStatic, (void **)&cw_statics)) && cw_statics)
        {
            if (SUCCEEDED(ICoreWindowStatic_GetForCurrentThread(cw_statics, &cw)) && cw)
            {
                if (SUCCEEDED(ICoreWindow_QueryInterface(cw, &IID_ICoreWindowInterop, (void **)&interop)) && interop)
                {
                    ICoreWindowInterop_get_WindowHandle(interop, &hwnd);
                    ICoreWindowInterop_Release(interop);
                }
                ICoreWindow_Release(cw);
            }
            ICoreWindowStatic_Release(cw_statics);
        }
        WindowsDeleteString(cls);
    }
    return hwnd;
}

/* =========================================================================
 * Completed IAsyncAction for RequestCommitAsync
 * ========================================================================= */

struct comp_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 id;
    IAsyncActionCompletedHandler *handler;
    BOOL closed;
};

static LONG next_async_id;

static inline struct comp_async_action *aa_from_a(IAsyncAction *i) { return CONTAINING_RECORD(i, struct comp_async_action, IAsyncAction_iface); }
static inline struct comp_async_action *aa_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct comp_async_action, IAsyncInfo_iface); }
static inline struct comp_async_action *aa_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_async_action, IAgileObject_iface); }

static HRESULT aa_qi_common(struct comp_async_action *a, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAsyncAction))
        *out = &a->IAsyncAction_iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo))
        *out = &a->IAsyncInfo_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &a->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&a->ref);
    return S_OK;
}
static ULONG aa_release_common(struct comp_async_action *a)
{
    ULONG ref = InterlockedDecrement(&a->ref);
    if (!ref)
    {
        if (a->handler) IAsyncActionCompletedHandler_Release(a->handler);
        dcomp_module_unlock();
        free(a);
    }
    return ref;
}

static HRESULT WINAPI aa_QI(IAsyncAction *i, REFIID iid, void **o) { return aa_qi_common(aa_from_a(i), iid, o); }
static ULONG WINAPI aa_AddRef(IAsyncAction *i) { return InterlockedIncrement(&aa_from_a(i)->ref); }
static ULONG WINAPI aa_Release(IAsyncAction *i) { return aa_release_common(aa_from_a(i)); }
static HRESULT WINAPI aa_GetIids(IAsyncAction *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IAsyncAction, &IID_IAsyncInfo }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI aa_GetRuntimeClassName(IAsyncAction *i, HSTRING *n) { return comp_hstring_create(L"Windows.Foundation.IAsyncAction", n); }
static HRESULT WINAPI aa_GetTrustLevel(IAsyncAction *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI aa_put_Completed(IAsyncAction *i, IAsyncActionCompletedHandler *handler)
{
    struct comp_async_action *a = aa_from_a(i);
    if (a->handler) IAsyncActionCompletedHandler_Release(a->handler);
    a->handler = handler;
    if (handler)
    {
        IAsyncActionCompletedHandler_AddRef(handler);
        IAsyncActionCompletedHandler_Invoke(handler, i, Completed);
    }
    return S_OK;
}
static HRESULT WINAPI aa_get_Completed(IAsyncAction *i, IAsyncActionCompletedHandler **handler)
{
    struct comp_async_action *a = aa_from_a(i);
    if (!handler) return E_POINTER;
    *handler = a->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef(*handler);
    return S_OK;
}
static HRESULT WINAPI aa_GetResults(IAsyncAction *i) { return S_OK; }
static const IAsyncActionVtbl aa_vtbl = { aa_QI, aa_AddRef, aa_Release, aa_GetIids, aa_GetRuntimeClassName, aa_GetTrustLevel, aa_put_Completed, aa_get_Completed, aa_GetResults };

static HRESULT WINAPI aai_QI(IAsyncInfo *i, REFIID iid, void **o) { return aa_qi_common(aa_from_info(i), iid, o); }
static ULONG WINAPI aai_AddRef(IAsyncInfo *i) { return InterlockedIncrement(&aa_from_info(i)->ref); }
static ULONG WINAPI aai_Release(IAsyncInfo *i) { return aa_release_common(aa_from_info(i)); }
static HRESULT WINAPI aai_GetIids(IAsyncInfo *i, ULONG *c, IID **ids) { return aa_GetIids(&aa_from_info(i)->IAsyncAction_iface, c, ids); }
static HRESULT WINAPI aai_GetRuntimeClassName(IAsyncInfo *i, HSTRING *n) { return aa_GetRuntimeClassName(&aa_from_info(i)->IAsyncAction_iface, n); }
static HRESULT WINAPI aai_GetTrustLevel(IAsyncInfo *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI aai_get_Id(IAsyncInfo *i, UINT32 *v) { *v = aa_from_info(i)->id; return S_OK; }
static HRESULT WINAPI aai_get_Status(IAsyncInfo *i, AsyncStatus *v) { *v = Completed; return S_OK; }
static HRESULT WINAPI aai_get_ErrorCode(IAsyncInfo *i, HRESULT *v) { *v = S_OK; return S_OK; }
static HRESULT WINAPI aai_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI aai_Close(IAsyncInfo *i) { aa_from_info(i)->closed = TRUE; return S_OK; }
static const IAsyncInfoVtbl aai_vtbl = { aai_QI, aai_AddRef, aai_Release, aai_GetIids, aai_GetRuntimeClassName, aai_GetTrustLevel, aai_get_Id, aai_get_Status, aai_get_ErrorCode, aai_Cancel, aai_Close };

static HRESULT WINAPI aaa_QI(IAgileObject *i, REFIID iid, void **o) { return aa_qi_common(aa_from_agile(i), iid, o); }
static ULONG WINAPI aaa_AddRef(IAgileObject *i) { return InterlockedIncrement(&aa_from_agile(i)->ref); }
static ULONG WINAPI aaa_Release(IAgileObject *i) { return aa_release_common(aa_from_agile(i)); }
static const IAgileObjectVtbl aaa_vtbl = { aaa_QI, aaa_AddRef, aaa_Release };

HRESULT comp_async_action_create_completed(IDispatcherQueue *dq, IAsyncAction **out)
{
    struct comp_async_action *a;
    if (!out) return E_POINTER;
    a = calloc(1, sizeof(*a));
    if (!a) return E_OUTOFMEMORY;
    a->IAsyncAction_iface.lpVtbl = &aa_vtbl;
    a->IAsyncInfo_iface.lpVtbl = &aai_vtbl;
    a->IAgileObject_iface.lpVtbl = &aaa_vtbl;
    a->ref = 1;
    a->id = (UINT32)InterlockedIncrement(&next_async_id);
    dcomp_module_lock();
    *out = &a->IAsyncAction_iface;
    return S_OK;
}

/* =========================================================================
 * CompositionTarget & DesktopWindowTarget
 * ========================================================================= */

struct comp_target
{
    struct comp_object base;
    ICompositionTarget ITarget_iface;
    IDesktopWindowTarget IDesktopTarget_iface;
    IDesktopWindowTargetInterop IInterop_iface;
    ICompositionSupportsSystemBackdrop ISysBackdrop_iface;

    struct list compositor_entry;
    BOOL linked_in_compositor;
    BOOL is_desktop;
    HWND hwnd;
    boolean is_topmost;
    IVisual *root;
    ICompositionBrush *system_backdrop;
};

static inline struct comp_target *tgt_from_t(ICompositionTarget *i) { return CONTAINING_RECORD(i, struct comp_target, ITarget_iface); }
static inline struct comp_target *tgt_from_dt(IDesktopWindowTarget *i) { return CONTAINING_RECORD(i, struct comp_target, IDesktopTarget_iface); }
static inline struct comp_target *tgt_from_interop(IDesktopWindowTargetInterop *i) { return CONTAINING_RECORD(i, struct comp_target, IInterop_iface); }
static inline struct comp_target *tgt_from_sb(ICompositionSupportsSystemBackdrop *i) { return CONTAINING_RECORD(i, struct comp_target, ISysBackdrop_iface); }

static void tgt_unlink_from_compositor(struct comp_target *t)
{
    if (t->base.compositor)
    {
        EnterCriticalSection(&t->base.compositor->cs);
        if (t->linked_in_compositor)
        {
            list_remove(&t->compositor_entry);
            t->linked_in_compositor = FALSE;
        }
        LeaveCriticalSection(&t->base.compositor->cs);
    }
}

static HRESULT WINAPI tgt_QI(ICompositionTarget *i, REFIID iid, void **o) { return comp_object_qi(&tgt_from_t(i)->base, iid, o); }
static ULONG WINAPI tgt_AddRef(ICompositionTarget *i) { return comp_object_addref(&tgt_from_t(i)->base); }
static ULONG WINAPI tgt_Release(ICompositionTarget *i) { return comp_object_release(&tgt_from_t(i)->base); }
static HRESULT WINAPI tgt_GetIids(ICompositionTarget *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionTarget, &IID_IDesktopWindowTarget }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI tgt_GetRuntimeClassName(ICompositionTarget *i, HSTRING *n) { return comp_object_get_runtime_class_name(&tgt_from_t(i)->base, n); }
static HRESULT WINAPI tgt_GetTrustLevel(ICompositionTarget *i, TrustLevel *t) { return comp_object_get_trust_level(&tgt_from_t(i)->base, t); }
static HRESULT WINAPI tgt_get_Root(ICompositionTarget *i, IVisual **v)
{
    struct comp_target *t = tgt_from_t(i);
    if (!v) return E_POINTER;
    EnterCriticalSection(&t->base.cs);
    *v = t->root;
    if (*v) IVisual_AddRef(*v);
    LeaveCriticalSection(&t->base.cs);
    return S_OK;
}
static HRESULT WINAPI tgt_put_Root(ICompositionTarget *i, IVisual *v)
{
    struct comp_target *t = tgt_from_t(i);
    IVisual *old;
    EnterCriticalSection(&t->base.cs);
    old = t->root;
    t->root = v;
    if (v) IVisual_AddRef(v);
    LeaveCriticalSection(&t->base.cs);
    if (old) IVisual_Release(old);
    return S_OK;
}
static const ICompositionTargetVtbl target_vtbl = { tgt_QI, tgt_AddRef, tgt_Release, tgt_GetIids, tgt_GetRuntimeClassName, tgt_GetTrustLevel, tgt_get_Root, tgt_put_Root };

static HRESULT WINAPI dtgt_QI(IDesktopWindowTarget *i, REFIID iid, void **o) { return comp_object_qi(&tgt_from_dt(i)->base, iid, o); }
static ULONG WINAPI dtgt_AddRef(IDesktopWindowTarget *i) { return comp_object_addref(&tgt_from_dt(i)->base); }
static ULONG WINAPI dtgt_Release(IDesktopWindowTarget *i) { return comp_object_release(&tgt_from_dt(i)->base); }
static HRESULT WINAPI dtgt_GetIids(IDesktopWindowTarget *i, ULONG *c, IID **ids) { return tgt_GetIids(&tgt_from_dt(i)->ITarget_iface, c, ids); }
static HRESULT WINAPI dtgt_GetRuntimeClassName(IDesktopWindowTarget *i, HSTRING *n) { return comp_object_get_runtime_class_name(&tgt_from_dt(i)->base, n); }
static HRESULT WINAPI dtgt_GetTrustLevel(IDesktopWindowTarget *i, TrustLevel *t) { return comp_object_get_trust_level(&tgt_from_dt(i)->base, t); }
static HRESULT WINAPI dtgt_get_IsTopmost(IDesktopWindowTarget *i, boolean *v) { if (!v) return E_POINTER; *v = tgt_from_dt(i)->is_topmost; return S_OK; }
static const IDesktopWindowTargetVtbl desktop_target_vtbl = { dtgt_QI, dtgt_AddRef, dtgt_Release, dtgt_GetIids, dtgt_GetRuntimeClassName, dtgt_GetTrustLevel, dtgt_get_IsTopmost };

static HRESULT WINAPI dtgt_interop_QI(IDesktopWindowTargetInterop *i, REFIID iid, void **o) { return comp_object_qi(&tgt_from_interop(i)->base, iid, o); }
static ULONG WINAPI dtgt_interop_AddRef(IDesktopWindowTargetInterop *i) { return comp_object_addref(&tgt_from_interop(i)->base); }
static ULONG WINAPI dtgt_interop_Release(IDesktopWindowTargetInterop *i) { return comp_object_release(&tgt_from_interop(i)->base); }
static HRESULT WINAPI dtgt_interop_get_Hwnd(IDesktopWindowTargetInterop *i, HWND *v) { if (!v) return E_POINTER; *v = tgt_from_interop(i)->hwnd; return S_OK; }
static const IDesktopWindowTargetInteropVtbl desktop_target_interop_vtbl = { dtgt_interop_QI, dtgt_interop_AddRef, dtgt_interop_Release, dtgt_interop_get_Hwnd };

static HRESULT WINAPI tgt_sb_QI(ICompositionSupportsSystemBackdrop *i, REFIID iid, void **o) { return comp_object_qi(&tgt_from_sb(i)->base, iid, o); }
static ULONG WINAPI tgt_sb_AddRef(ICompositionSupportsSystemBackdrop *i) { return comp_object_addref(&tgt_from_sb(i)->base); }
static ULONG WINAPI tgt_sb_Release(ICompositionSupportsSystemBackdrop *i) { return comp_object_release(&tgt_from_sb(i)->base); }
static HRESULT WINAPI tgt_sb_GetIids(ICompositionSupportsSystemBackdrop *i, ULONG *c, IID **ids) { return tgt_GetIids(&tgt_from_sb(i)->ITarget_iface, c, ids); }
static HRESULT WINAPI tgt_sb_GetRuntimeClassName(ICompositionSupportsSystemBackdrop *i, HSTRING *n) { return comp_object_get_runtime_class_name(&tgt_from_sb(i)->base, n); }
static HRESULT WINAPI tgt_sb_GetTrustLevel(ICompositionSupportsSystemBackdrop *i, TrustLevel *t) { return comp_object_get_trust_level(&tgt_from_sb(i)->base, t); }
static HRESULT WINAPI tgt_sb_get_SysBackdrop(ICompositionSupportsSystemBackdrop *i, ICompositionBrush **v)
{
    struct comp_target *t = tgt_from_sb(i);
    if (!v) return E_POINTER;
    *v = t->system_backdrop;
    if (*v) ICompositionBrush_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI tgt_sb_put_SysBackdrop(ICompositionSupportsSystemBackdrop *i, ICompositionBrush *v)
{
    struct comp_target *t = tgt_from_sb(i);
    if (t->system_backdrop) ICompositionBrush_Release(t->system_backdrop);
    t->system_backdrop = v;
    if (v) ICompositionBrush_AddRef(v);
    return S_OK;
}
static const ICompositionSupportsSystemBackdropVtbl target_sysbackdrop_vtbl = { tgt_sb_QI, tgt_sb_AddRef, tgt_sb_Release, tgt_sb_GetIids, tgt_sb_GetRuntimeClassName, tgt_sb_GetTrustLevel, tgt_sb_get_SysBackdrop, tgt_sb_put_SysBackdrop };

static HRESULT target_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_target *t = CONTAINING_RECORD(obj, struct comp_target, base);
    if (IsEqualGUID(iid, &IID_ICompositionTarget)) { *out = &t->ITarget_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionSupportsSystemBackdrop)) { *out = &t->ISysBackdrop_iface; return S_OK; }
    if (t->is_desktop)
    {
        if (IsEqualGUID(iid, &IID_IDesktopWindowTarget)) { *out = &t->IDesktopTarget_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_IDesktopWindowTargetInterop)) { *out = &t->IInterop_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}

static void target_close(struct comp_object *obj)
{
    struct comp_target *t = CONTAINING_RECORD(obj, struct comp_target, base);
    tgt_unlink_from_compositor(t);
}

static void target_destroy(struct comp_object *obj)
{
    struct comp_target *t = CONTAINING_RECORD(obj, struct comp_target, base);
    tgt_unlink_from_compositor(t);
    if (t->root) IVisual_Release(t->root);
    if (t->system_backdrop) ICompositionBrush_Release(t->system_backdrop);
}

HRESULT comp_target_create(struct comp_compositor *compositor, HWND hwnd, BOOL is_topmost,
        BOOL is_desktop, ICompositionTarget **out)
{
    struct comp_target *t, *cur;
    const WCHAR *cls = is_desktop ? RuntimeClass_Windows_UI_Composition_Desktop_DesktopWindowTarget
                                  : RuntimeClass_Windows_UI_Composition_CompositionTarget;

    if (!out) return E_POINTER;
    *out = NULL;
    if (is_desktop && (!hwnd || !IsWindow(hwnd)))
        return E_INVALIDARG;

    if (hwnd && compositor)
    {
        EnterCriticalSection(&compositor->cs);
        LIST_FOR_EACH_ENTRY(cur, &compositor->targets, struct comp_target, compositor_entry)
        {
            if (cur->hwnd == hwnd && !!cur->is_topmost == !!is_topmost)
            {
                LeaveCriticalSection(&compositor->cs);
                return DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED;
            }
        }
        LeaveCriticalSection(&compositor->cs);
    }

    t = calloc(1, sizeof(*t));
    if (!t) return E_OUTOFMEMORY;
    comp_object_init(&t->base, compositor, cls, target_qi, target_close, target_destroy);
    t->ITarget_iface.lpVtbl = &target_vtbl;
    t->IDesktopTarget_iface.lpVtbl = &desktop_target_vtbl;
    t->IInterop_iface.lpVtbl = &desktop_target_interop_vtbl;
    t->ISysBackdrop_iface.lpVtbl = &target_sysbackdrop_vtbl;
    t->is_desktop = is_desktop;
    t->hwnd = hwnd;
    t->is_topmost = is_topmost ? TRUE : FALSE;

    if (hwnd && compositor)
    {
        EnterCriticalSection(&compositor->cs);
        list_add_tail(&compositor->targets, &t->compositor_entry);
        t->linked_in_compositor = TRUE;
        LeaveCriticalSection(&compositor->cs);
    }

    *out = &t->ITarget_iface;
    return S_OK;
}

/* =========================================================================
 * Compositor
 * ========================================================================= */

static inline struct comp_compositor *comp_from_1(ICompositor *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor_iface); }
static inline struct comp_compositor *comp_from_2(ICompositor2 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor2_iface); }
static inline struct comp_compositor *comp_from_3(ICompositor3 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor3_iface); }
static inline struct comp_compositor *comp_from_4(ICompositor4 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor4_iface); }
static inline struct comp_compositor *comp_from_5(ICompositor5 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor5_iface); }
static inline struct comp_compositor *comp_from_6(ICompositor6 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor6_iface); }
static inline struct comp_compositor *comp_from_7(ICompositor7 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor7_iface); }
static inline struct comp_compositor *comp_from_8(ICompositor8 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositor8_iface); }
static inline struct comp_compositor *comp_from_rg(ICompositorWithRadialGradient *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorWithRadialGradient_iface); }
static inline struct comp_compositor *comp_from_vs(ICompositorWithVisualSurface *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorWithVisualSurface_iface); }
static inline struct comp_compositor *comp_from_bw(ICompositorWithBlurredWallpaperBackdropBrush *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorWithBlurredWallpaperBackdropBrush_iface); }
static inline struct comp_compositor *comp_from_interop(ICompositorInterop *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorInterop_iface); }
static inline struct comp_compositor *comp_from_interop2(ICompositorInterop2 *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorInterop2_iface); }
static inline struct comp_compositor *comp_from_dinterop(ICompositorDesktopInterop *i) { return CONTAINING_RECORD(i, struct comp_compositor, ICompositorDesktopInterop_iface); }
static inline struct comp_compositor *comp_from_closable(IClosable *i) { return CONTAINING_RECORD(i, struct comp_compositor, IClosable_iface); }
static inline struct comp_compositor *comp_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_compositor, IAgileObject_iface); }

static const ICompositorVtbl compositor_vtbl;

struct comp_compositor *comp_compositor_from_iface(ICompositor *iface)
{
    if (!iface || iface->lpVtbl != &compositor_vtbl)
        return NULL;
    return comp_from_1(iface);
}

static HRESULT compositor_qi_common(struct comp_compositor *c, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ICompositor))
        *out = &c->ICompositor_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor2)) *out = &c->ICompositor2_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor3)) *out = &c->ICompositor3_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor4)) *out = &c->ICompositor4_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor5)) *out = &c->ICompositor5_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor6)) *out = &c->ICompositor6_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor7)) *out = &c->ICompositor7_iface;
    else if (IsEqualGUID(iid, &IID_ICompositor8)) *out = &c->ICompositor8_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorWithRadialGradient)) *out = &c->ICompositorWithRadialGradient_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorWithVisualSurface)) *out = &c->ICompositorWithVisualSurface_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorWithBlurredWallpaperBackdropBrush)) *out = &c->ICompositorWithBlurredWallpaperBackdropBrush_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorInterop)) *out = &c->ICompositorInterop_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorInterop2)) *out = &c->ICompositorInterop2_iface;
    else if (IsEqualGUID(iid, &IID_ICompositorDesktopInterop)) *out = &c->ICompositorDesktopInterop_iface;
    else if (IsEqualGUID(iid, &IID_IClosable)) *out = &c->IClosable_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject)) *out = &c->IAgileObject_iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &c->IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IDCompositionDevice) ||
             IsEqualGUID(iid, &IID_IDCompositionDevice2) ||
             IsEqualGUID(iid, &IID_IDCompositionDevice3) ||
             IsEqualGUID(iid, &IID_IDCompositionDesktopDevice))
    {
        HRESULT hr;
        EnterCriticalSection(&c->cs);
        if (!c->dcomp_device)
        {
            IDCompositionDevice *dev = NULL;
            if (SUCCEEDED(DCompositionCreateDevice(NULL, &IID_IDCompositionDevice, (void **)&dev)) && dev)
                c->dcomp_device = (IUnknown *)dev;
        }
        if (c->dcomp_device)
            hr = IUnknown_QueryInterface(c->dcomp_device, iid, out);
        else
            hr = E_NOINTERFACE;
        LeaveCriticalSection(&c->cs);
        return hr;
    }
    else
    {
        TRACE("Unsupported interface %s on Compositor\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }

    InterlockedIncrement(&c->ref);
    return S_OK;
}

static ULONG compositor_release_common(struct comp_compositor *c)
{
    ULONG ref = InterlockedDecrement(&c->ref);
    if (!ref)
    {
        comp_weak_ref_invalidate(&c->weak_ref);
        WindowsDeleteString(c->comment);
        if (c->dispatcher_queue) IDispatcherQueue_Release(c->dispatcher_queue);
        if (c->dcomp_device) IUnknown_Release(c->dcomp_device);
        DeleteCriticalSection(&c->cs);
        dcomp_module_unlock();
        free(c);
    }
    return ref;
}

static HRESULT compositor_get_iids(ULONG *count, IID **iids)
{
    static const IID *const list[] = {
        &IID_ICompositor, &IID_ICompositor2, &IID_ICompositor3, &IID_ICompositor4,
        &IID_ICompositor5, &IID_ICompositor6, &IID_ICompositor7, &IID_ICompositor8,
        &IID_ICompositorWithRadialGradient, &IID_ICompositorWithVisualSurface,
        &IID_ICompositorWithBlurredWallpaperBackdropBrush, &IID_IClosable,
    };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}

#define CHECK_OPEN(c) do { if ((c)->closed) return RO_E_CLOSED; } while (0)

/* ICompositor */
static HRESULT WINAPI comp1_QI(ICompositor *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_1(i), iid, o); }
static ULONG WINAPI comp1_AddRef(ICompositor *i) { return InterlockedIncrement(&comp_from_1(i)->ref); }
static ULONG WINAPI comp1_Release(ICompositor *i) { return compositor_release_common(comp_from_1(i)); }
static HRESULT WINAPI comp1_GetIids(ICompositor *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp1_GetRuntimeClassName(ICompositor *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp1_GetTrustLevel(ICompositor *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI comp1_CreateColorKF(ICompositor *i, IColorKeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_color_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateColorBrush(ICompositor *i, ICompositionColorBrush **r) { Color z = {0,0,0,0}; CHECK_OPEN(comp_from_1(i)); return comp_color_brush_create(comp_from_1(i), z, r); }
static HRESULT WINAPI comp1_CreateColorBrushWithColor(ICompositor *i, Color col, ICompositionColorBrush **r) { CHECK_OPEN(comp_from_1(i)); return comp_color_brush_create(comp_from_1(i), col, r); }
static HRESULT WINAPI comp1_CreateContainerVisual(ICompositor *i, IContainerVisual **r) { CHECK_OPEN(comp_from_1(i)); return comp_container_visual_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateCubicBezier(ICompositor *i, Vector2 p1, Vector2 p2, ICubicBezierEasingFunction **r) { CHECK_OPEN(comp_from_1(i)); return comp_cubic_bezier_easing_create(comp_from_1(i), p1, p2, r); }
static HRESULT WINAPI comp1_CreateEffectFactory(ICompositor *i, IGraphicsEffect *e, ICompositionEffectFactory **r) { CHECK_OPEN(comp_from_1(i)); return comp_effect_factory_create(comp_from_1(i), e, NULL, r); }
static HRESULT WINAPI comp1_CreateEffectFactoryWithProps(ICompositor *i, IGraphicsEffect *e, IIterable_HSTRING *p, ICompositionEffectFactory **r) { CHECK_OPEN(comp_from_1(i)); return comp_effect_factory_create(comp_from_1(i), e, p, r); }
static HRESULT WINAPI comp1_CreateExprAnim(ICompositor *i, IExpressionAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_expression_anim_create(comp_from_1(i), NULL, r); }
static HRESULT WINAPI comp1_CreateExprAnimWithExpr(ICompositor *i, HSTRING e, IExpressionAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_expression_anim_create(comp_from_1(i), e, r); }
static HRESULT WINAPI comp1_CreateInsetClip(ICompositor *i, IInsetClip **r) { CHECK_OPEN(comp_from_1(i)); return comp_inset_clip_create(comp_from_1(i), 0, 0, 0, 0, r); }
static HRESULT WINAPI comp1_CreateInsetClipWithInsets(ICompositor *i, FLOAT l, FLOAT t, FLOAT rt, FLOAT b, IInsetClip **r) { CHECK_OPEN(comp_from_1(i)); return comp_inset_clip_create(comp_from_1(i), l, t, rt, b, r); }
static HRESULT WINAPI comp1_CreateLinearEasing(ICompositor *i, ILinearEasingFunction **r) { CHECK_OPEN(comp_from_1(i)); return comp_linear_easing_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreatePropertySet(ICompositor *i, ICompositionPropertySet **r) { CHECK_OPEN(comp_from_1(i)); return comp_property_set_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateQuatKF(ICompositor *i, IQuaternionKeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_quaternion_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateScalarKF(ICompositor *i, IScalarKeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_scalar_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateScopedBatch(ICompositor *i, CompositionBatchTypes t, ICompositionScopedBatch **r) { CHECK_OPEN(comp_from_1(i)); return comp_scoped_batch_create(comp_from_1(i), t, r); }
static HRESULT WINAPI comp1_CreateSpriteVisual(ICompositor *i, ISpriteVisual **r) { CHECK_OPEN(comp_from_1(i)); return comp_sprite_visual_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateSurfaceBrush(ICompositor *i, ICompositionSurfaceBrush **r) { CHECK_OPEN(comp_from_1(i)); return comp_surface_brush_create(comp_from_1(i), NULL, r); }
static HRESULT WINAPI comp1_CreateSurfaceBrushWithSurface(ICompositor *i, ICompositionSurface *s, ICompositionSurfaceBrush **r) { CHECK_OPEN(comp_from_1(i)); return comp_surface_brush_create(comp_from_1(i), s, r); }
static HRESULT WINAPI comp1_CreateTargetForCurrentView(ICompositor *i, ICompositionTarget **r)
{
    struct comp_compositor *c = comp_from_1(i);
    HWND hwnd;
    CHECK_OPEN(c);
    hwnd = try_get_current_corewindow_hwnd();
    return comp_target_create(c, hwnd, FALSE, FALSE, r);
}
static HRESULT WINAPI comp1_CreateVec2KF(ICompositor *i, IVector2KeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_vector2_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateVec3KF(ICompositor *i, IVector3KeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_vector3_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_CreateVec4KF(ICompositor *i, IVector4KeyFrameAnimation **r) { CHECK_OPEN(comp_from_1(i)); return comp_vector4_kf_anim_create(comp_from_1(i), r); }
static HRESULT WINAPI comp1_GetCommitBatch(ICompositor *i, CompositionBatchTypes t, ICompositionCommitBatch **r) { CHECK_OPEN(comp_from_1(i)); return comp_commit_batch_create(comp_from_1(i), t, r); }

static const ICompositorVtbl compositor_vtbl =
{
    comp1_QI, comp1_AddRef, comp1_Release, comp1_GetIids, comp1_GetRuntimeClassName, comp1_GetTrustLevel,
    comp1_CreateColorKF, comp1_CreateColorBrush, comp1_CreateColorBrushWithColor, comp1_CreateContainerVisual,
    comp1_CreateCubicBezier, comp1_CreateEffectFactory, comp1_CreateEffectFactoryWithProps,
    comp1_CreateExprAnim, comp1_CreateExprAnimWithExpr, comp1_CreateInsetClip, comp1_CreateInsetClipWithInsets,
    comp1_CreateLinearEasing, comp1_CreatePropertySet, comp1_CreateQuatKF, comp1_CreateScalarKF,
    comp1_CreateScopedBatch, comp1_CreateSpriteVisual, comp1_CreateSurfaceBrush, comp1_CreateSurfaceBrushWithSurface,
    comp1_CreateTargetForCurrentView, comp1_CreateVec2KF, comp1_CreateVec3KF, comp1_CreateVec4KF, comp1_GetCommitBatch,
};

/* ICompositor2 */
static HRESULT WINAPI comp2_QI(ICompositor2 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_2(i), iid, o); }
static ULONG WINAPI comp2_AddRef(ICompositor2 *i) { return InterlockedIncrement(&comp_from_2(i)->ref); }
static ULONG WINAPI comp2_Release(ICompositor2 *i) { return compositor_release_common(comp_from_2(i)); }
static HRESULT WINAPI comp2_GetIids(ICompositor2 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp2_GetRuntimeClassName(ICompositor2 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp2_GetTrustLevel(ICompositor2 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp2_CreateAmbientLight(ICompositor2 *i, IAmbientLight **r) { CHECK_OPEN(comp_from_2(i)); return comp_ambient_light_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateAnimGroup(ICompositor2 *i, ICompositionAnimationGroup **r) { CHECK_OPEN(comp_from_2(i)); return comp_animation_group_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateBackdropBrush(ICompositor2 *i, ICompositionBackdropBrush **r) { CHECK_OPEN(comp_from_2(i)); return comp_backdrop_brush_create(comp_from_2(i), 0, r); }
static HRESULT WINAPI comp2_CreateDistantLight(ICompositor2 *i, IDistantLight **r) { CHECK_OPEN(comp_from_2(i)); return comp_distant_light_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateDropShadow(ICompositor2 *i, IDropShadow **r) { CHECK_OPEN(comp_from_2(i)); return comp_drop_shadow_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateImplicitAnimCol(ICompositor2 *i, IImplicitAnimationCollection **r) { CHECK_OPEN(comp_from_2(i)); return comp_implicit_anim_collection_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateLayerVisual(ICompositor2 *i, ILayerVisual **r) { CHECK_OPEN(comp_from_2(i)); return comp_layer_visual_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateMaskBrush(ICompositor2 *i, ICompositionMaskBrush **r) { CHECK_OPEN(comp_from_2(i)); return comp_mask_brush_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateNineGridBrush(ICompositor2 *i, ICompositionNineGridBrush **r) { CHECK_OPEN(comp_from_2(i)); return comp_nine_grid_brush_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreatePointLight(ICompositor2 *i, IPointLight **r) { CHECK_OPEN(comp_from_2(i)); return comp_point_light_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateSpotLight(ICompositor2 *i, ISpotLight **r) { CHECK_OPEN(comp_from_2(i)); return comp_spot_light_create(comp_from_2(i), r); }
static HRESULT WINAPI comp2_CreateStepEasing(ICompositor2 *i, IStepEasingFunction **r) { CHECK_OPEN(comp_from_2(i)); return comp_step_easing_create(comp_from_2(i), 1, r); }
static HRESULT WINAPI comp2_CreateStepEasingWithCount(ICompositor2 *i, INT32 sc, IStepEasingFunction **r) { CHECK_OPEN(comp_from_2(i)); return comp_step_easing_create(comp_from_2(i), sc, r); }

static const ICompositor2Vtbl compositor2_vtbl =
{
    comp2_QI, comp2_AddRef, comp2_Release, comp2_GetIids, comp2_GetRuntimeClassName, comp2_GetTrustLevel,
    comp2_CreateAmbientLight, comp2_CreateAnimGroup, comp2_CreateBackdropBrush, comp2_CreateDistantLight,
    comp2_CreateDropShadow, comp2_CreateImplicitAnimCol, comp2_CreateLayerVisual, comp2_CreateMaskBrush,
    comp2_CreateNineGridBrush, comp2_CreatePointLight, comp2_CreateSpotLight,
    comp2_CreateStepEasing, comp2_CreateStepEasingWithCount,
};

/* ICompositor3 */
static HRESULT WINAPI comp3_QI(ICompositor3 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_3(i), iid, o); }
static ULONG WINAPI comp3_AddRef(ICompositor3 *i) { return InterlockedIncrement(&comp_from_3(i)->ref); }
static ULONG WINAPI comp3_Release(ICompositor3 *i) { return compositor_release_common(comp_from_3(i)); }
static HRESULT WINAPI comp3_GetIids(ICompositor3 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp3_GetRuntimeClassName(ICompositor3 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp3_GetTrustLevel(ICompositor3 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp3_CreateHostBackdropBrush(ICompositor3 *i, ICompositionBackdropBrush **r) { CHECK_OPEN(comp_from_3(i)); return comp_backdrop_brush_create(comp_from_3(i), 1, r); }
static const ICompositor3Vtbl compositor3_vtbl = { comp3_QI, comp3_AddRef, comp3_Release, comp3_GetIids, comp3_GetRuntimeClassName, comp3_GetTrustLevel, comp3_CreateHostBackdropBrush };

/* ICompositor4 */
static HRESULT WINAPI comp4_QI(ICompositor4 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_4(i), iid, o); }
static ULONG WINAPI comp4_AddRef(ICompositor4 *i) { return InterlockedIncrement(&comp_from_4(i)->ref); }
static ULONG WINAPI comp4_Release(ICompositor4 *i) { return compositor_release_common(comp_from_4(i)); }
static HRESULT WINAPI comp4_GetIids(ICompositor4 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp4_GetRuntimeClassName(ICompositor4 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp4_GetTrustLevel(ICompositor4 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp4_CreateStop(ICompositor4 *i, ICompositionColorGradientStop **r) { Color z = {0,0,0,0}; CHECK_OPEN(comp_from_4(i)); return comp_color_gradient_stop_create(comp_from_4(i), 0.0f, z, r); }
static HRESULT WINAPI comp4_CreateStopWithVal(ICompositor4 *i, FLOAT off, Color col, ICompositionColorGradientStop **r) { CHECK_OPEN(comp_from_4(i)); return comp_color_gradient_stop_create(comp_from_4(i), off, col, r); }
static HRESULT WINAPI comp4_CreateLinearGrad(ICompositor4 *i, ICompositionLinearGradientBrush **r) { CHECK_OPEN(comp_from_4(i)); return comp_linear_gradient_brush_create(comp_from_4(i), r); }
static HRESULT WINAPI comp4_CreateSpringScalar(ICompositor4 *i, ISpringScalarNaturalMotionAnimation **r) { CHECK_OPEN(comp_from_4(i)); return comp_spring_scalar_anim_create(comp_from_4(i), r); }
static HRESULT WINAPI comp4_CreateSpringVec2(ICompositor4 *i, ISpringVector2NaturalMotionAnimation **r) { CHECK_OPEN(comp_from_4(i)); return comp_spring_vector2_anim_create(comp_from_4(i), r); }
static HRESULT WINAPI comp4_CreateSpringVec3(ICompositor4 *i, ISpringVector3NaturalMotionAnimation **r) { CHECK_OPEN(comp_from_4(i)); return comp_spring_vector3_anim_create(comp_from_4(i), r); }
static const ICompositor4Vtbl compositor4_vtbl = { comp4_QI, comp4_AddRef, comp4_Release, comp4_GetIids, comp4_GetRuntimeClassName, comp4_GetTrustLevel, comp4_CreateStop, comp4_CreateStopWithVal, comp4_CreateLinearGrad, comp4_CreateSpringScalar, comp4_CreateSpringVec2, comp4_CreateSpringVec3 };

/* ICompositor5 */
static HRESULT WINAPI comp5_QI(ICompositor5 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_5(i), iid, o); }
static ULONG WINAPI comp5_AddRef(ICompositor5 *i) { return InterlockedIncrement(&comp_from_5(i)->ref); }
static ULONG WINAPI comp5_Release(ICompositor5 *i) { return compositor_release_common(comp_from_5(i)); }
static HRESULT WINAPI comp5_GetIids(ICompositor5 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp5_GetRuntimeClassName(ICompositor5 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp5_GetTrustLevel(ICompositor5 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp5_get_Comment(ICompositor5 *i, HSTRING *v) { CHECK_OPEN(comp_from_5(i)); return WindowsDuplicateString(comp_from_5(i)->comment, v); }
static HRESULT WINAPI comp5_put_Comment(ICompositor5 *i, HSTRING v) { struct comp_compositor *c = comp_from_5(i); CHECK_OPEN(c); WindowsDeleteString(c->comment); return WindowsDuplicateString(v, &c->comment); }
static HRESULT WINAPI comp5_get_GlobalRate(ICompositor5 *i, FLOAT *v) { CHECK_OPEN(comp_from_5(i)); *v = comp_from_5(i)->global_playback_rate; return S_OK; }
static HRESULT WINAPI comp5_put_GlobalRate(ICompositor5 *i, FLOAT v) { CHECK_OPEN(comp_from_5(i)); comp_from_5(i)->global_playback_rate = v; return S_OK; }
static HRESULT WINAPI comp5_CreateBounceScalar(ICompositor5 *i, IBounceScalarNaturalMotionAnimation **r) { CHECK_OPEN(comp_from_5(i)); return comp_bounce_scalar_anim_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateBounceVec2(ICompositor5 *i, IBounceVector2NaturalMotionAnimation **r) { CHECK_OPEN(comp_from_5(i)); return comp_bounce_vector2_anim_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateBounceVec3(ICompositor5 *i, IBounceVector3NaturalMotionAnimation **r) { CHECK_OPEN(comp_from_5(i)); return comp_bounce_vector3_anim_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateContainerShape(ICompositor5 *i, ICompositionContainerShape **r) { CHECK_OPEN(comp_from_5(i)); return comp_container_shape_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateEllipseGeom(ICompositor5 *i, ICompositionEllipseGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_ellipse_geometry_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateLineGeom(ICompositor5 *i, ICompositionLineGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_line_geometry_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreatePathGeom(ICompositor5 *i, ICompositionPathGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_path_geometry_create(comp_from_5(i), NULL, r); }
static HRESULT WINAPI comp5_CreatePathGeomWithPath(ICompositor5 *i, ICompositionPath *p, ICompositionPathGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_path_geometry_create(comp_from_5(i), p, r); }
static HRESULT WINAPI comp5_CreatePathKF(ICompositor5 *i, IPathKeyFrameAnimation **r) { CHECK_OPEN(comp_from_5(i)); return comp_path_kf_anim_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateRectGeom(ICompositor5 *i, ICompositionRectangleGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_rectangle_geometry_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateRRectGeom(ICompositor5 *i, ICompositionRoundedRectangleGeometry **r) { CHECK_OPEN(comp_from_5(i)); return comp_rounded_rectangle_geometry_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateShapeVisual(ICompositor5 *i, IShapeVisual **r) { CHECK_OPEN(comp_from_5(i)); return comp_shape_visual_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_CreateSpriteShape(ICompositor5 *i, ICompositionSpriteShape **r) { CHECK_OPEN(comp_from_5(i)); return comp_sprite_shape_create(comp_from_5(i), NULL, r); }
static HRESULT WINAPI comp5_CreateSpriteShapeWithGeom(ICompositor5 *i, ICompositionGeometry *g, ICompositionSpriteShape **r) { CHECK_OPEN(comp_from_5(i)); return comp_sprite_shape_create(comp_from_5(i), g, r); }
static HRESULT WINAPI comp5_CreateViewBox(ICompositor5 *i, ICompositionViewBox **r) { CHECK_OPEN(comp_from_5(i)); return comp_viewbox_create(comp_from_5(i), r); }
static HRESULT WINAPI comp5_RequestCommitAsync(ICompositor5 *i, IAsyncAction **r) { struct comp_compositor *c = comp_from_5(i); CHECK_OPEN(c); return comp_async_action_create_completed(c->dispatcher_queue, r); }

static const ICompositor5Vtbl compositor5_vtbl =
{
    comp5_QI, comp5_AddRef, comp5_Release, comp5_GetIids, comp5_GetRuntimeClassName, comp5_GetTrustLevel,
    comp5_get_Comment, comp5_put_Comment, comp5_get_GlobalRate, comp5_put_GlobalRate,
    comp5_CreateBounceScalar, comp5_CreateBounceVec2, comp5_CreateBounceVec3,
    comp5_CreateContainerShape, comp5_CreateEllipseGeom, comp5_CreateLineGeom,
    comp5_CreatePathGeom, comp5_CreatePathGeomWithPath, comp5_CreatePathKF,
    comp5_CreateRectGeom, comp5_CreateRRectGeom, comp5_CreateShapeVisual,
    comp5_CreateSpriteShape, comp5_CreateSpriteShapeWithGeom, comp5_CreateViewBox, comp5_RequestCommitAsync,
};

/* ICompositor6 */
static HRESULT WINAPI comp6_QI(ICompositor6 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_6(i), iid, o); }
static ULONG WINAPI comp6_AddRef(ICompositor6 *i) { return InterlockedIncrement(&comp_from_6(i)->ref); }
static ULONG WINAPI comp6_Release(ICompositor6 *i) { return compositor_release_common(comp_from_6(i)); }
static HRESULT WINAPI comp6_GetIids(ICompositor6 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp6_GetRuntimeClassName(ICompositor6 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp6_GetTrustLevel(ICompositor6 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp6_CreateGeomClip(ICompositor6 *i, ICompositionGeometricClip **r) { CHECK_OPEN(comp_from_6(i)); return comp_geometric_clip_create(comp_from_6(i), NULL, r); }
static HRESULT WINAPI comp6_CreateGeomClipWithGeom(ICompositor6 *i, ICompositionGeometry *g, ICompositionGeometricClip **r) { CHECK_OPEN(comp_from_6(i)); return comp_geometric_clip_create(comp_from_6(i), g, r); }
static HRESULT WINAPI comp6_CreateRedirectVisual(ICompositor6 *i, IRedirectVisual **r) { CHECK_OPEN(comp_from_6(i)); return comp_redirect_visual_create(comp_from_6(i), NULL, r); }
static HRESULT WINAPI comp6_CreateRedirectVisualWithSrc(ICompositor6 *i, IVisual *s, IRedirectVisual **r) { CHECK_OPEN(comp_from_6(i)); return comp_redirect_visual_create(comp_from_6(i), s, r); }
static HRESULT WINAPI comp6_CreateBoolKF(ICompositor6 *i, IBooleanKeyFrameAnimation **r) { CHECK_OPEN(comp_from_6(i)); return comp_boolean_kf_anim_create(comp_from_6(i), r); }
static const ICompositor6Vtbl compositor6_vtbl = { comp6_QI, comp6_AddRef, comp6_Release, comp6_GetIids, comp6_GetRuntimeClassName, comp6_GetTrustLevel, comp6_CreateGeomClip, comp6_CreateGeomClipWithGeom, comp6_CreateRedirectVisual, comp6_CreateRedirectVisualWithSrc, comp6_CreateBoolKF };

/* ICompositor7 */
static HRESULT WINAPI comp7_QI(ICompositor7 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_7(i), iid, o); }
static ULONG WINAPI comp7_AddRef(ICompositor7 *i) { return InterlockedIncrement(&comp_from_7(i)->ref); }
static ULONG WINAPI comp7_Release(ICompositor7 *i) { return compositor_release_common(comp_from_7(i)); }
static HRESULT WINAPI comp7_GetIids(ICompositor7 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp7_GetRuntimeClassName(ICompositor7 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp7_GetTrustLevel(ICompositor7 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp7_get_DispatcherQueue(ICompositor7 *i, IDispatcherQueue **v)
{
    struct comp_compositor *c = comp_from_7(i);
    if (!v) return E_POINTER;
    CHECK_OPEN(c);
    *v = c->dispatcher_queue;
    if (*v) IDispatcherQueue_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI comp7_CreateAnimPropInfo(ICompositor7 *i, IAnimationPropertyInfo **r) { CHECK_OPEN(comp_from_7(i)); return comp_animation_property_info_create(comp_from_7(i), r); }
static HRESULT WINAPI comp7_CreateRectClip(ICompositor7 *i, IRectangleClip **r) { Vector2 z = {0,0}; CHECK_OPEN(comp_from_7(i)); return comp_rectangle_clip_create(comp_from_7(i), 0, 0, 0, 0, z, z, z, z, r); }
static HRESULT WINAPI comp7_CreateRectClipSides(ICompositor7 *i, FLOAT l, FLOAT t, FLOAT rt, FLOAT b, IRectangleClip **r) { Vector2 z = {0,0}; CHECK_OPEN(comp_from_7(i)); return comp_rectangle_clip_create(comp_from_7(i), l, t, rt, b, z, z, z, z, r); }
static HRESULT WINAPI comp7_CreateRectClipSidesRad(ICompositor7 *i, FLOAT l, FLOAT t, FLOAT rt, FLOAT b, Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, IRectangleClip **r) { CHECK_OPEN(comp_from_7(i)); return comp_rectangle_clip_create(comp_from_7(i), l, t, rt, b, tl, tr, br, bl, r); }
static const ICompositor7Vtbl compositor7_vtbl = { comp7_QI, comp7_AddRef, comp7_Release, comp7_GetIids, comp7_GetRuntimeClassName, comp7_GetTrustLevel, comp7_get_DispatcherQueue, comp7_CreateAnimPropInfo, comp7_CreateRectClip, comp7_CreateRectClipSides, comp7_CreateRectClipSidesRad };

/* ICompositor8 */
static HRESULT WINAPI comp8_QI(ICompositor8 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_8(i), iid, o); }
static ULONG WINAPI comp8_AddRef(ICompositor8 *i) { return InterlockedIncrement(&comp_from_8(i)->ref); }
static ULONG WINAPI comp8_Release(ICompositor8 *i) { return compositor_release_common(comp_from_8(i)); }
static HRESULT WINAPI comp8_GetIids(ICompositor8 *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comp8_GetRuntimeClassName(ICompositor8 *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comp8_GetTrustLevel(ICompositor8 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comp8_CreateAnimController(ICompositor8 *i, IAnimationController **r) { CHECK_OPEN(comp_from_8(i)); return comp_animation_controller_create(comp_from_8(i), r); }
static const ICompositor8Vtbl compositor8_vtbl = { comp8_QI, comp8_AddRef, comp8_Release, comp8_GetIids, comp8_GetRuntimeClassName, comp8_GetTrustLevel, comp8_CreateAnimController };

/* WithRadialGradient / WithVisualSurface / WithBlurredWallpaperBackdropBrush */
static HRESULT WINAPI comprg_QI(ICompositorWithRadialGradient *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_rg(i), iid, o); }
static ULONG WINAPI comprg_AddRef(ICompositorWithRadialGradient *i) { return InterlockedIncrement(&comp_from_rg(i)->ref); }
static ULONG WINAPI comprg_Release(ICompositorWithRadialGradient *i) { return compositor_release_common(comp_from_rg(i)); }
static HRESULT WINAPI comprg_GetIids(ICompositorWithRadialGradient *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI comprg_GetRuntimeClassName(ICompositorWithRadialGradient *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI comprg_GetTrustLevel(ICompositorWithRadialGradient *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI comprg_Create(ICompositorWithRadialGradient *i, ICompositionRadialGradientBrush **r) { CHECK_OPEN(comp_from_rg(i)); return comp_radial_gradient_brush_create(comp_from_rg(i), r); }
static const ICompositorWithRadialGradientVtbl compositor_rg_vtbl = { comprg_QI, comprg_AddRef, comprg_Release, comprg_GetIids, comprg_GetRuntimeClassName, comprg_GetTrustLevel, comprg_Create };

static HRESULT WINAPI compvs_QI(ICompositorWithVisualSurface *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_vs(i), iid, o); }
static ULONG WINAPI compvs_AddRef(ICompositorWithVisualSurface *i) { return InterlockedIncrement(&comp_from_vs(i)->ref); }
static ULONG WINAPI compvs_Release(ICompositorWithVisualSurface *i) { return compositor_release_common(comp_from_vs(i)); }
static HRESULT WINAPI compvs_GetIids(ICompositorWithVisualSurface *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI compvs_GetRuntimeClassName(ICompositorWithVisualSurface *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI compvs_GetTrustLevel(ICompositorWithVisualSurface *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI compvs_Create(ICompositorWithVisualSurface *i, ICompositionVisualSurface **r) { CHECK_OPEN(comp_from_vs(i)); return comp_visual_surface_create(comp_from_vs(i), r); }
static const ICompositorWithVisualSurfaceVtbl compositor_vs_vtbl = { compvs_QI, compvs_AddRef, compvs_Release, compvs_GetIids, compvs_GetRuntimeClassName, compvs_GetTrustLevel, compvs_Create };

static HRESULT WINAPI compbw_QI(ICompositorWithBlurredWallpaperBackdropBrush *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_bw(i), iid, o); }
static ULONG WINAPI compbw_AddRef(ICompositorWithBlurredWallpaperBackdropBrush *i) { return InterlockedIncrement(&comp_from_bw(i)->ref); }
static ULONG WINAPI compbw_Release(ICompositorWithBlurredWallpaperBackdropBrush *i) { return compositor_release_common(comp_from_bw(i)); }
static HRESULT WINAPI compbw_GetIids(ICompositorWithBlurredWallpaperBackdropBrush *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI compbw_GetRuntimeClassName(ICompositorWithBlurredWallpaperBackdropBrush *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI compbw_GetTrustLevel(ICompositorWithBlurredWallpaperBackdropBrush *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI compbw_TryCreate(ICompositorWithBlurredWallpaperBackdropBrush *i, ICompositionBackdropBrush **r) { CHECK_OPEN(comp_from_bw(i)); return comp_backdrop_brush_create(comp_from_bw(i), 2, r); }
static const ICompositorWithBlurredWallpaperBackdropBrushVtbl compositor_bw_vtbl = { compbw_QI, compbw_AddRef, compbw_Release, compbw_GetIids, compbw_GetRuntimeClassName, compbw_GetTrustLevel, compbw_TryCreate };

/* ICompositorInterop & ICompositorInterop2 & ICompositorDesktopInterop */
static HRESULT WINAPI cinterop_QI(ICompositorInterop *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_interop(i), iid, o); }
static ULONG WINAPI cinterop_AddRef(ICompositorInterop *i) { return InterlockedIncrement(&comp_from_interop(i)->ref); }
static ULONG WINAPI cinterop_Release(ICompositorInterop *i) { return compositor_release_common(comp_from_interop(i)); }
static HRESULT WINAPI cinterop_CreateSurfForHandle(ICompositorInterop *i, HANDLE h, ICompositionSurface **r) { CHECK_OPEN(comp_from_interop(i)); return comp_surface_for_handle_create(comp_from_interop(i), h, r); }
static HRESULT WINAPI cinterop_CreateSurfForSwapChain(ICompositorInterop *i, IUnknown *sc, ICompositionSurface **r) { CHECK_OPEN(comp_from_interop(i)); return comp_surface_for_swapchain_create(comp_from_interop(i), sc, r); }
static HRESULT WINAPI cinterop_CreateGraphicsDevice(ICompositorInterop *i, IUnknown *dev, ICompositionGraphicsDevice **r) { CHECK_OPEN(comp_from_interop(i)); return comp_graphics_device_create(comp_from_interop(i), dev, r); }
static const ICompositorInteropVtbl compositor_interop_vtbl = { cinterop_QI, cinterop_AddRef, cinterop_Release, cinterop_CreateSurfForHandle, cinterop_CreateSurfForSwapChain, cinterop_CreateGraphicsDevice };

static HRESULT WINAPI cinterop2_QI(ICompositorInterop2 *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_interop2(i), iid, o); }
static ULONG WINAPI cinterop2_AddRef(ICompositorInterop2 *i) { return InterlockedIncrement(&comp_from_interop2(i)->ref); }
static ULONG WINAPI cinterop2_Release(ICompositorInterop2 *i) { return compositor_release_common(comp_from_interop2(i)); }
static HRESULT WINAPI cinterop2_CheckTexSupport(ICompositorInterop2 *i, IUnknown *dev, BOOL *sup) { if (!sup) return E_POINTER; *sup = TRUE; return S_OK; }
static HRESULT WINAPI cinterop2_CreateCompTex(ICompositorInterop2 *i, IUnknown *tex, ICompositionTexture **r) { CHECK_OPEN(comp_from_interop2(i)); return comp_texture_create(comp_from_interop2(i), tex, r); }
static const ICompositorInterop2Vtbl compositor_interop2_vtbl = { cinterop2_QI, cinterop2_AddRef, cinterop2_Release, cinterop2_CheckTexSupport, cinterop2_CreateCompTex };

static HRESULT WINAPI cdinterop_QI(ICompositorDesktopInterop *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_dinterop(i), iid, o); }
static ULONG WINAPI cdinterop_AddRef(ICompositorDesktopInterop *i) { return InterlockedIncrement(&comp_from_dinterop(i)->ref); }
static ULONG WINAPI cdinterop_Release(ICompositorDesktopInterop *i) { return compositor_release_common(comp_from_dinterop(i)); }
static HRESULT WINAPI cdinterop_CreateDesktopWindowTarget(ICompositorDesktopInterop *i, HWND hwnd, BOOL is_topmost, IDesktopWindowTarget **r)
{
    struct comp_compositor *c = comp_from_dinterop(i);
    ICompositionTarget *tgt = NULL;
    HRESULT hr;

    if (!r) return E_POINTER;
    *r = NULL;
    CHECK_OPEN(c);
    hr = comp_target_create(c, hwnd, is_topmost, TRUE, &tgt);
    if (FAILED(hr)) return hr;
    hr = ICompositionTarget_QueryInterface(tgt, &IID_IDesktopWindowTarget, (void **)r);
    ICompositionTarget_Release(tgt);
    return hr;
}
static HRESULT WINAPI cdinterop_EnsureOnThread(ICompositorDesktopInterop *i, DWORD tid) { return S_OK; }
static const ICompositorDesktopInteropVtbl compositor_desktop_interop_vtbl = { cdinterop_QI, cdinterop_AddRef, cdinterop_Release, cdinterop_CreateDesktopWindowTarget, cdinterop_EnsureOnThread };

/* IClosable & IAgileObject on Compositor */
static HRESULT WINAPI cclose_QI(IClosable *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_closable(i), iid, o); }
static ULONG WINAPI cclose_AddRef(IClosable *i) { return InterlockedIncrement(&comp_from_closable(i)->ref); }
static ULONG WINAPI cclose_Release(IClosable *i) { return compositor_release_common(comp_from_closable(i)); }
static HRESULT WINAPI cclose_GetIids(IClosable *i, ULONG *c, IID **ids) { return compositor_get_iids(c, ids); }
static HRESULT WINAPI cclose_GetRuntimeClassName(IClosable *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI cclose_GetTrustLevel(IClosable *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cclose_Close(IClosable *i)
{
    struct comp_compositor *c = comp_from_closable(i);
    struct comp_target *cur, *next;

    EnterCriticalSection(&c->cs);
    c->closed = TRUE;
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->targets, struct comp_target, compositor_entry)
    {
        list_remove(&cur->compositor_entry);
        cur->linked_in_compositor = FALSE;
    }
    LeaveCriticalSection(&c->cs);
    return S_OK;
}
static const IClosableVtbl compositor_closable_vtbl = { cclose_QI, cclose_AddRef, cclose_Release, cclose_GetIids, cclose_GetRuntimeClassName, cclose_GetTrustLevel, cclose_Close };

static HRESULT WINAPI cagile_QI(IAgileObject *i, REFIID iid, void **o) { return compositor_qi_common(comp_from_agile(i), iid, o); }
static ULONG WINAPI cagile_AddRef(IAgileObject *i) { return InterlockedIncrement(&comp_from_agile(i)->ref); }
static ULONG WINAPI cagile_Release(IAgileObject *i) { return compositor_release_common(comp_from_agile(i)); }
static const IAgileObjectVtbl compositor_agile_vtbl = { cagile_QI, cagile_AddRef, cagile_Release };

static HRESULT WINAPI comp_c_wrs_QI(IWeakReferenceSource *i, REFIID iid, void **o)
{ return compositor_qi_common(CONTAINING_RECORD(i, struct comp_compositor, IWeakReferenceSource_iface), iid, o); }
static ULONG WINAPI comp_c_wrs_AddRef(IWeakReferenceSource *i)
{ return InterlockedIncrement(&CONTAINING_RECORD(i, struct comp_compositor, IWeakReferenceSource_iface)->ref); }
static ULONG WINAPI comp_c_wrs_Release(IWeakReferenceSource *i)
{ return compositor_release_common(CONTAINING_RECORD(i, struct comp_compositor, IWeakReferenceSource_iface)); }
static HRESULT WINAPI comp_c_wrs_GetWeakReference(IWeakReferenceSource *i, IWeakReference **wr)
{
    struct comp_compositor *c = CONTAINING_RECORD(i, struct comp_compositor, IWeakReferenceSource_iface);
    return comp_weak_ref_get(&c->weak_ref, (IUnknown *)&c->ICompositor_iface, wr);
}
static const IWeakReferenceSourceVtbl compositor_wrs_vtbl =
{ comp_c_wrs_QI, comp_c_wrs_AddRef, comp_c_wrs_Release, comp_c_wrs_GetWeakReference };

HRESULT comp_compositor_create(ICompositor **out)
{
    struct comp_compositor *c;
    if (!out) return E_POINTER;
    c = calloc(1, sizeof(*c));
    if (!c) return E_OUTOFMEMORY;

    c->ICompositor_iface.lpVtbl = &compositor_vtbl;
    c->ICompositor2_iface.lpVtbl = &compositor2_vtbl;
    c->ICompositor3_iface.lpVtbl = &compositor3_vtbl;
    c->ICompositor4_iface.lpVtbl = &compositor4_vtbl;
    c->ICompositor5_iface.lpVtbl = &compositor5_vtbl;
    c->ICompositor6_iface.lpVtbl = &compositor6_vtbl;
    c->ICompositor7_iface.lpVtbl = &compositor7_vtbl;
    c->ICompositor8_iface.lpVtbl = &compositor8_vtbl;
    c->ICompositorWithRadialGradient_iface.lpVtbl = &compositor_rg_vtbl;
    c->ICompositorWithVisualSurface_iface.lpVtbl = &compositor_vs_vtbl;
    c->ICompositorWithBlurredWallpaperBackdropBrush_iface.lpVtbl = &compositor_bw_vtbl;
    c->ICompositorInterop_iface.lpVtbl = &compositor_interop_vtbl;
    c->ICompositorInterop2_iface.lpVtbl = &compositor_interop2_vtbl;
    c->ICompositorDesktopInterop_iface.lpVtbl = &compositor_desktop_interop_vtbl;
    c->IClosable_iface.lpVtbl = &compositor_closable_vtbl;
    c->IAgileObject_iface.lpVtbl = &compositor_agile_vtbl;
    c->IWeakReferenceSource_iface.lpVtbl = &compositor_wrs_vtbl;
    c->ref = 1;
    c->global_playback_rate = 1.0f;
    c->dispatcher_queue = try_get_thread_dispatcher_queue();
    InitializeCriticalSection(&c->cs);
    list_init(&c->targets);
    dcomp_module_lock();
    *out = &c->ICompositor_iface;
    return S_OK;
}

/* =========================================================================
 * CompositionCapabilities
 * ========================================================================= */

struct cap_handler_entry
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_CompositionCapabilities_IInspectable *handler;
};

struct comp_capabilities
{
    ICompositionCapabilities ICaps_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    struct list handlers;
    INT64 next_token;
};

static inline struct comp_capabilities *caps_from_i(ICompositionCapabilities *i) { return CONTAINING_RECORD(i, struct comp_capabilities, ICaps_iface); }
static inline struct comp_capabilities *caps_from_a(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_capabilities, IAgileObject_iface); }

static HRESULT caps_qi_common(struct comp_capabilities *c, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ICompositionCapabilities))
        *out = &c->ICaps_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &c->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&c->ref);
    return S_OK;
}
static ULONG caps_release_common(struct comp_capabilities *c)
{
    ULONG ref = InterlockedDecrement(&c->ref);
    if (!ref)
    {
        struct cap_handler_entry *cur, *next;
        LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->handlers, struct cap_handler_entry, entry)
        {
            list_remove(&cur->entry);
            ITypedEventHandler_CompositionCapabilities_IInspectable_Release(cur->handler);
            free(cur);
        }
        DeleteCriticalSection(&c->cs);
        dcomp_module_unlock();
        free(c);
    }
    return ref;
}

static HRESULT WINAPI caps_QI(ICompositionCapabilities *i, REFIID iid, void **o) { return caps_qi_common(caps_from_i(i), iid, o); }
static ULONG WINAPI caps_AddRef(ICompositionCapabilities *i) { return InterlockedIncrement(&caps_from_i(i)->ref); }
static ULONG WINAPI caps_Release(ICompositionCapabilities *i) { return caps_release_common(caps_from_i(i)); }
static HRESULT WINAPI caps_GetIids(ICompositionCapabilities *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionCapabilities }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI caps_GetRuntimeClassName(ICompositionCapabilities *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionCapabilities, n); }
static HRESULT WINAPI caps_GetTrustLevel(ICompositionCapabilities *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI caps_AreEffectsSupported(ICompositionCapabilities *i, boolean *v) { if (!v) return E_POINTER; *v = TRUE; return S_OK; }
static HRESULT WINAPI caps_AreEffectsFast(ICompositionCapabilities *i, boolean *v) { if (!v) return E_POINTER; *v = TRUE; return S_OK; }
static HRESULT WINAPI caps_add_Changed(ICompositionCapabilities *i, ITypedEventHandler_CompositionCapabilities_IInspectable *h, EventRegistrationToken *tok)
{
    struct comp_capabilities *c = caps_from_i(i);
    struct cap_handler_entry *e;
    if (!h || !tok) return E_INVALIDARG;
    e = calloc(1, sizeof(*e));
    if (!e) return E_OUTOFMEMORY;
    EnterCriticalSection(&c->cs);
    e->token = ++c->next_token;
    e->handler = h;
    ITypedEventHandler_CompositionCapabilities_IInspectable_AddRef(h);
    list_add_tail(&c->handlers, &e->entry);
    tok->value = e->token;
    LeaveCriticalSection(&c->cs);
    return S_OK;
}
static HRESULT WINAPI caps_remove_Changed(ICompositionCapabilities *i, EventRegistrationToken tok)
{
    struct comp_capabilities *c = caps_from_i(i);
    struct cap_handler_entry *cur, *next;
    EnterCriticalSection(&c->cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->handlers, struct cap_handler_entry, entry)
    {
        if (cur->token == tok.value)
        {
            list_remove(&cur->entry);
            LeaveCriticalSection(&c->cs);
            ITypedEventHandler_CompositionCapabilities_IInspectable_Release(cur->handler);
            free(cur);
            return S_OK;
        }
    }
    LeaveCriticalSection(&c->cs);
    return S_OK;
}
static const ICompositionCapabilitiesVtbl caps_vtbl = { caps_QI, caps_AddRef, caps_Release, caps_GetIids, caps_GetRuntimeClassName, caps_GetTrustLevel, caps_AreEffectsSupported, caps_AreEffectsFast, caps_add_Changed, caps_remove_Changed };

static HRESULT WINAPI caps_a_QI(IAgileObject *i, REFIID iid, void **o) { return caps_qi_common(caps_from_a(i), iid, o); }
static ULONG WINAPI caps_a_AddRef(IAgileObject *i) { return InterlockedIncrement(&caps_from_a(i)->ref); }
static ULONG WINAPI caps_a_Release(IAgileObject *i) { return caps_release_common(caps_from_a(i)); }
static const IAgileObjectVtbl caps_agile_vtbl = { caps_a_QI, caps_a_AddRef, caps_a_Release };

static HRESULT comp_capabilities_create(ICompositionCapabilities **out)
{
    struct comp_capabilities *c;
    if (!out) return E_POINTER;
    c = calloc(1, sizeof(*c));
    if (!c) return E_OUTOFMEMORY;
    c->ICaps_iface.lpVtbl = &caps_vtbl;
    c->IAgileObject_iface.lpVtbl = &caps_agile_vtbl;
    c->ref = 1;
    InitializeCriticalSection(&c->cs);
    list_init(&c->handlers);
    dcomp_module_lock();
    *out = &c->ICaps_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.UI.UIContext & Windows.UI.UIContentRoot
 * ========================================================================= */

struct comp_ui_context
{
    IUIContext IUIContext_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};
static inline struct comp_ui_context *uic_from_i(IUIContext *i) { return CONTAINING_RECORD(i, struct comp_ui_context, IUIContext_iface); }
static inline struct comp_ui_context *uic_from_a(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_ui_context, IAgileObject_iface); }

static HRESULT uic_qi_common(struct comp_ui_context *u, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IUIContext))
        *out = &u->IUIContext_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &u->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&u->ref);
    return S_OK;
}
static ULONG uic_release_common(struct comp_ui_context *u)
{
    ULONG ref = InterlockedDecrement(&u->ref);
    if (!ref) { dcomp_module_unlock(); free(u); }
    return ref;
}

static HRESULT WINAPI uic_QI(IUIContext *i, REFIID iid, void **o) { return uic_qi_common(uic_from_i(i), iid, o); }
static ULONG WINAPI uic_AddRef(IUIContext *i) { return InterlockedIncrement(&uic_from_i(i)->ref); }
static ULONG WINAPI uic_Release(IUIContext *i) { return uic_release_common(uic_from_i(i)); }
static HRESULT WINAPI uic_GetIids(IUIContext *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IUIContext }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI uic_GetRuntimeClassName(IUIContext *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_UIContext, n); }
static HRESULT WINAPI uic_GetTrustLevel(IUIContext *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static const IUIContextVtbl uic_vtbl = { uic_QI, uic_AddRef, uic_Release, uic_GetIids, uic_GetRuntimeClassName, uic_GetTrustLevel };

static HRESULT WINAPI uic_a_QI(IAgileObject *i, REFIID iid, void **o) { return uic_qi_common(uic_from_a(i), iid, o); }
static ULONG WINAPI uic_a_AddRef(IAgileObject *i) { return InterlockedIncrement(&uic_from_a(i)->ref); }
static ULONG WINAPI uic_a_Release(IAgileObject *i) { return uic_release_common(uic_from_a(i)); }
static const IAgileObjectVtbl uic_agile_vtbl = { uic_a_QI, uic_a_AddRef, uic_a_Release };

static HRESULT comp_ui_context_create(IUIContext **out)
{
    struct comp_ui_context *u = calloc(1, sizeof(*u));
    if (!u) return E_OUTOFMEMORY;
    u->IUIContext_iface.lpVtbl = &uic_vtbl;
    u->IAgileObject_iface.lpVtbl = &uic_agile_vtbl;
    u->ref = 1;
    dcomp_module_lock();
    *out = &u->IUIContext_iface;
    return S_OK;
}

struct comp_ui_content_root
{
    IUIContentRoot IRoot_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IUIContext *ctx;
};
static inline struct comp_ui_content_root *uicr_from_i(IUIContentRoot *i) { return CONTAINING_RECORD(i, struct comp_ui_content_root, IRoot_iface); }
static inline struct comp_ui_content_root *uicr_from_a(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_ui_content_root, IAgileObject_iface); }

static HRESULT uicr_qi_common(struct comp_ui_content_root *r, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IUIContentRoot))
        *out = &r->IRoot_iface;
    else if (IsEqualGUID(iid, &IID_IAgileObject))
        *out = &r->IAgileObject_iface;
    else
        return E_NOINTERFACE;
    InterlockedIncrement(&r->ref);
    return S_OK;
}
static ULONG uicr_release_common(struct comp_ui_content_root *r)
{
    ULONG ref = InterlockedDecrement(&r->ref);
    if (!ref) { if (r->ctx) IUIContext_Release(r->ctx); dcomp_module_unlock(); free(r); }
    return ref;
}

static HRESULT WINAPI uicr_QI(IUIContentRoot *i, REFIID iid, void **o) { return uicr_qi_common(uicr_from_i(i), iid, o); }
static ULONG WINAPI uicr_AddRef(IUIContentRoot *i) { return InterlockedIncrement(&uicr_from_i(i)->ref); }
static ULONG WINAPI uicr_Release(IUIContentRoot *i) { return uicr_release_common(uicr_from_i(i)); }
static HRESULT WINAPI uicr_GetIids(IUIContentRoot *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IUIContentRoot }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI uicr_GetRuntimeClassName(IUIContentRoot *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_UIContentRoot, n); }
static HRESULT WINAPI uicr_GetTrustLevel(IUIContentRoot *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI uicr_get_UIContext(IUIContentRoot *i, IUIContext **v)
{
    struct comp_ui_content_root *r = uicr_from_i(i);
    if (!v) return E_POINTER;
    if (!r->ctx) comp_ui_context_create(&r->ctx);
    *v = r->ctx;
    if (*v) IUIContext_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const IUIContentRootVtbl uicr_vtbl = { uicr_QI, uicr_AddRef, uicr_Release, uicr_GetIids, uicr_GetRuntimeClassName, uicr_GetTrustLevel, uicr_get_UIContext };

static HRESULT WINAPI uicr_a_QI(IAgileObject *i, REFIID iid, void **o) { return uicr_qi_common(uicr_from_a(i), iid, o); }
static ULONG WINAPI uicr_a_AddRef(IAgileObject *i) { return InterlockedIncrement(&uicr_from_a(i)->ref); }
static ULONG WINAPI uicr_a_Release(IAgileObject *i) { return uicr_release_common(uicr_from_a(i)); }
static const IAgileObjectVtbl uicr_agile_vtbl = { uicr_a_QI, uicr_a_AddRef, uicr_a_Release };

/* =========================================================================
 * Activation Factories
 * ========================================================================= */

/* 1. Compositor factory (IActivationFactory + ICompositorStatics) */
struct compositor_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositorStatics IStatics_iface;
};
static struct compositor_factory_impl compositor_factory_obj;

static HRESULT WINAPI cf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &compositor_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositorStatics))
    { *o = &compositor_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI cf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI cf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositorStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Compositor, n); }
static HRESULT WINAPI cf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cf_Activate(IActivationFactory *i, IInspectable **out)
{
    ICompositor *c = NULL;
    HRESULT hr = comp_compositor_create(&c);
    if (SUCCEEDED(hr)) *out = (IInspectable *)c;
    return hr;
}
static const IActivationFactoryVtbl cf_vtbl = { cf_QI, cf_AddRef, cf_Release, cf_GetIids, cf_GetRuntimeClassName, cf_GetTrustLevel, cf_Activate };

static HRESULT WINAPI cfs_QI(ICompositorStatics *i, REFIID iid, void **o) { return cf_QI(&compositor_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI cfs_AddRef(ICompositorStatics *i) { return 2; }
static ULONG WINAPI cfs_Release(ICompositorStatics *i) { return 1; }
static HRESULT WINAPI cfs_GetIids(ICompositorStatics *i, ULONG *c, IID **ids) { return cf_GetIids(&compositor_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI cfs_GetRuntimeClassName(ICompositorStatics *i, HSTRING *n) { return cf_GetRuntimeClassName(&compositor_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI cfs_GetTrustLevel(ICompositorStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cfs_get_MaxRate(ICompositorStatics *i, FLOAT *v) { if (!v) return E_POINTER; *v = 8.0f; return S_OK; }
static HRESULT WINAPI cfs_get_MinRate(ICompositorStatics *i, FLOAT *v) { if (!v) return E_POINTER; *v = 0.0f; return S_OK; }
static const ICompositorStaticsVtbl cfs_vtbl = { cfs_QI, cfs_AddRef, cfs_Release, cfs_GetIids, cfs_GetRuntimeClassName, cfs_GetTrustLevel, cfs_get_MaxRate, cfs_get_MinRate };

static struct compositor_factory_impl compositor_factory_obj = { { &cf_vtbl }, { &cfs_vtbl } };
IActivationFactory *compositor_factory = &compositor_factory_obj.IActivationFactory_iface;

/* 2. CompositionCapabilities factory (IActivationFactory + ICompositionCapabilitiesStatics + ICompositionCapabilitiesInteropFactory) */
struct caps_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositionCapabilitiesStatics IStatics_iface;
    ICompositionCapabilitiesInteropFactory IInterop_iface;
};
static struct caps_factory_impl caps_factory_obj;

static HRESULT WINAPI capf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &caps_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionCapabilitiesStatics))
    { *o = &caps_factory_obj.IStatics_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionCapabilitiesInteropFactory))
    { *o = &caps_factory_obj.IInterop_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI capf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI capf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI capf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositionCapabilitiesStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI capf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionCapabilities, n); }
static HRESULT WINAPI capf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI capf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl capf_vtbl = { capf_QI, capf_AddRef, capf_Release, capf_GetIids, capf_GetRuntimeClassName, capf_GetTrustLevel, capf_Activate };

static HRESULT WINAPI capfs_QI(ICompositionCapabilitiesStatics *i, REFIID iid, void **o) { return capf_QI(&caps_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI capfs_AddRef(ICompositionCapabilitiesStatics *i) { return 2; }
static ULONG WINAPI capfs_Release(ICompositionCapabilitiesStatics *i) { return 1; }
static HRESULT WINAPI capfs_GetIids(ICompositionCapabilitiesStatics *i, ULONG *c, IID **ids) { return capf_GetIids(&caps_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI capfs_GetRuntimeClassName(ICompositionCapabilitiesStatics *i, HSTRING *n) { return capf_GetRuntimeClassName(&caps_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI capfs_GetTrustLevel(ICompositionCapabilitiesStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI capfs_GetForCurrentView(ICompositionCapabilitiesStatics *i, ICompositionCapabilities **r) { return comp_capabilities_create(r); }
static const ICompositionCapabilitiesStaticsVtbl capfs_vtbl = { capfs_QI, capfs_AddRef, capfs_Release, capfs_GetIids, capfs_GetRuntimeClassName, capfs_GetTrustLevel, capfs_GetForCurrentView };

static HRESULT WINAPI capfi_QI(ICompositionCapabilitiesInteropFactory *i, REFIID iid, void **o) { return capf_QI(&caps_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI capfi_AddRef(ICompositionCapabilitiesInteropFactory *i) { return 2; }
static ULONG WINAPI capfi_Release(ICompositionCapabilitiesInteropFactory *i) { return 1; }
static HRESULT WINAPI capfi_GetIids(ICompositionCapabilitiesInteropFactory *i, ULONG *c, IID **ids) { return capf_GetIids(&caps_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI capfi_GetRuntimeClassName(ICompositionCapabilitiesInteropFactory *i, HSTRING *n) { return capf_GetRuntimeClassName(&caps_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI capfi_GetTrustLevel(ICompositionCapabilitiesInteropFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI capfi_GetForWindow(ICompositionCapabilitiesInteropFactory *i, HWND hwnd, ICompositionCapabilities **r) { return comp_capabilities_create(r); }
static const ICompositionCapabilitiesInteropFactoryVtbl capfi_vtbl = { capfi_QI, capfi_AddRef, capfi_Release, capfi_GetIids, capfi_GetRuntimeClassName, capfi_GetTrustLevel, capfi_GetForWindow };

static struct caps_factory_impl caps_factory_obj = { { &capf_vtbl }, { &capfs_vtbl }, { &capfi_vtbl } };
IActivationFactory *composition_capabilities_factory = &caps_factory_obj.IActivationFactory_iface;

/* 3. CompositionEasingFunction factory (IActivationFactory + ICompositionEasingFunctionStatics) */
struct easing_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositionEasingFunctionStatics IStatics_iface;
};
static struct easing_factory_impl easing_factory_obj;

static HRESULT WINAPI ef_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &easing_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionEasingFunctionStatics))
    { *o = &easing_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ef_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI ef_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI ef_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositionEasingFunctionStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI ef_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionEasingFunction, n); }
static HRESULT WINAPI ef_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ef_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl ef_vtbl = { ef_QI, ef_AddRef, ef_Release, ef_GetIids, ef_GetRuntimeClassName, ef_GetTrustLevel, ef_Activate };

static HRESULT WINAPI efs_QI(ICompositionEasingFunctionStatics *i, REFIID iid, void **o) { return ef_QI(&easing_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI efs_AddRef(ICompositionEasingFunctionStatics *i) { return 2; }
static ULONG WINAPI efs_Release(ICompositionEasingFunctionStatics *i) { return 1; }
static HRESULT WINAPI efs_GetIids(ICompositionEasingFunctionStatics *i, ULONG *c, IID **ids) { return ef_GetIids(&easing_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI efs_GetRuntimeClassName(ICompositionEasingFunctionStatics *i, HSTRING *n) { return ef_GetRuntimeClassName(&easing_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI efs_GetTrustLevel(ICompositionEasingFunctionStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI efs_CreateCB(ICompositionEasingFunctionStatics *i, ICompositor *c, Vector2 p1, Vector2 p2, ICubicBezierEasingFunction **r) { return comp_cubic_bezier_easing_create(comp_compositor_from_iface(c), p1, p2, r); }
static HRESULT WINAPI efs_CreateLin(ICompositionEasingFunctionStatics *i, ICompositor *c, ILinearEasingFunction **r) { return comp_linear_easing_create(comp_compositor_from_iface(c), r); }
static HRESULT WINAPI efs_CreateStep(ICompositionEasingFunctionStatics *i, ICompositor *c, IStepEasingFunction **r) { return comp_step_easing_create(comp_compositor_from_iface(c), 1, r); }
static HRESULT WINAPI efs_CreateStepC(ICompositionEasingFunctionStatics *i, ICompositor *c, INT32 sc, IStepEasingFunction **r) { return comp_step_easing_create(comp_compositor_from_iface(c), sc, r); }
static HRESULT WINAPI efs_CreateBack(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, FLOAT a, IBackEasingFunction **r) { return comp_back_easing_create(comp_compositor_from_iface(c), m, a, r); }
static HRESULT WINAPI efs_CreateBounce(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, INT32 b, FLOAT bn, IBounceEasingFunction **r) { return comp_bounce_easing_create(comp_compositor_from_iface(c), m, b, bn, r); }
static HRESULT WINAPI efs_CreateCircle(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, ICircleEasingFunction **r) { return comp_circle_easing_create(comp_compositor_from_iface(c), m, r); }
static HRESULT WINAPI efs_CreateElastic(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, INT32 o, FLOAT s, IElasticEasingFunction **r) { return comp_elastic_easing_create(comp_compositor_from_iface(c), m, o, s, r); }
static HRESULT WINAPI efs_CreateExp(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, FLOAT ex, IExponentialEasingFunction **r) { return comp_exponential_easing_create(comp_compositor_from_iface(c), m, ex, r); }
static HRESULT WINAPI efs_CreatePower(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, FLOAT pw, IPowerEasingFunction **r) { return comp_power_easing_create(comp_compositor_from_iface(c), m, pw, r); }
static HRESULT WINAPI efs_CreateSine(ICompositionEasingFunctionStatics *i, ICompositor *c, CompositionEasingFunctionMode m, ISineEasingFunction **r) { return comp_sine_easing_create(comp_compositor_from_iface(c), m, r); }
static const ICompositionEasingFunctionStaticsVtbl efs_vtbl =
{
    efs_QI, efs_AddRef, efs_Release, efs_GetIids, efs_GetRuntimeClassName, efs_GetTrustLevel,
    efs_CreateCB, efs_CreateLin, efs_CreateStep, efs_CreateStepC, efs_CreateBack,
    efs_CreateBounce, efs_CreateCircle, efs_CreateElastic, efs_CreateExp, efs_CreatePower, efs_CreateSine,
};

static struct easing_factory_impl easing_factory_obj = { { &ef_vtbl }, { &efs_vtbl } };
IActivationFactory *composition_easing_function_factory = &easing_factory_obj.IActivationFactory_iface;

/* 4. CompositionEffectSourceParameter factory */
struct esp_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositionEffectSourceParameterFactory IFactory_iface;
};
static struct esp_factory_impl esp_factory_obj;

static HRESULT WINAPI espf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &esp_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionEffectSourceParameterFactory))
    { *o = &esp_factory_obj.IFactory_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI espf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI espf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI espf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositionEffectSourceParameterFactory }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI espf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionEffectSourceParameter, n); }
static HRESULT WINAPI espf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI espf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl espf_vtbl = { espf_QI, espf_AddRef, espf_Release, espf_GetIids, espf_GetRuntimeClassName, espf_GetTrustLevel, espf_Activate };

static HRESULT WINAPI espff_QI(ICompositionEffectSourceParameterFactory *i, REFIID iid, void **o) { return espf_QI(&esp_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI espff_AddRef(ICompositionEffectSourceParameterFactory *i) { return 2; }
static ULONG WINAPI espff_Release(ICompositionEffectSourceParameterFactory *i) { return 1; }
static HRESULT WINAPI espff_GetIids(ICompositionEffectSourceParameterFactory *i, ULONG *c, IID **ids) { return espf_GetIids(&esp_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI espff_GetRuntimeClassName(ICompositionEffectSourceParameterFactory *i, HSTRING *n) { return espf_GetRuntimeClassName(&esp_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI espff_GetTrustLevel(ICompositionEffectSourceParameterFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI espff_Create(ICompositionEffectSourceParameterFactory *i, HSTRING name, ICompositionEffectSourceParameter **r) { return comp_effect_source_parameter_create(name, r); }
static const ICompositionEffectSourceParameterFactoryVtbl espff_vtbl = { espff_QI, espff_AddRef, espff_Release, espff_GetIids, espff_GetRuntimeClassName, espff_GetTrustLevel, espff_Create };

static struct esp_factory_impl esp_factory_obj = { { &espf_vtbl }, { &espff_vtbl } };
IActivationFactory *composition_effect_source_parameter_factory = &esp_factory_obj.IActivationFactory_iface;

/* 5. CompositionPath factory */
struct path_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositionPathFactory IFactory_iface;
};
static struct path_factory_impl path_factory_obj;

static HRESULT WINAPI pf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &path_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionPathFactory))
    { *o = &path_factory_obj.IFactory_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI pf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI pf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI pf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositionPathFactory }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI pf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionPath, n); }
static HRESULT WINAPI pf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl pf_vtbl = { pf_QI, pf_AddRef, pf_Release, pf_GetIids, pf_GetRuntimeClassName, pf_GetTrustLevel, pf_Activate };

static HRESULT WINAPI pff_QI(ICompositionPathFactory *i, REFIID iid, void **o) { return pf_QI(&path_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI pff_AddRef(ICompositionPathFactory *i) { return 2; }
static ULONG WINAPI pff_Release(ICompositionPathFactory *i) { return 1; }
static HRESULT WINAPI pff_GetIids(ICompositionPathFactory *i, ULONG *c, IID **ids) { return pf_GetIids(&path_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI pff_GetRuntimeClassName(ICompositionPathFactory *i, HSTRING *n) { return pf_GetRuntimeClassName(&path_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI pff_GetTrustLevel(ICompositionPathFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pff_Create(ICompositionPathFactory *i, IGeometrySource2D *src, ICompositionPath **r) { return comp_path_create(src, r); }
static const ICompositionPathFactoryVtbl pff_vtbl = { pff_QI, pff_AddRef, pff_Release, pff_GetIids, pff_GetRuntimeClassName, pff_GetTrustLevel, pff_Create };

static struct path_factory_impl path_factory_obj = { { &pf_vtbl }, { &pff_vtbl } };
IActivationFactory *composition_path_factory = &path_factory_obj.IActivationFactory_iface;

/* 6. AnimationController factory (IActivationFactory + IAnimationControllerStatics) */
struct ac_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IAnimationControllerStatics IStatics_iface;
};
static struct ac_factory_impl ac_factory_obj;

static HRESULT WINAPI acf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &ac_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IAnimationControllerStatics))
    { *o = &ac_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI acf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI acf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI acf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_IAnimationControllerStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI acf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_AnimationController, n); }
static HRESULT WINAPI acf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI acf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl acf_vtbl = { acf_QI, acf_AddRef, acf_Release, acf_GetIids, acf_GetRuntimeClassName, acf_GetTrustLevel, acf_Activate };

static HRESULT WINAPI acfs_QI(IAnimationControllerStatics *i, REFIID iid, void **o) { return acf_QI(&ac_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI acfs_AddRef(IAnimationControllerStatics *i) { return 2; }
static ULONG WINAPI acfs_Release(IAnimationControllerStatics *i) { return 1; }
static HRESULT WINAPI acfs_GetIids(IAnimationControllerStatics *i, ULONG *c, IID **ids) { return acf_GetIids(&ac_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI acfs_GetRuntimeClassName(IAnimationControllerStatics *i, HSTRING *n) { return acf_GetRuntimeClassName(&ac_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI acfs_GetTrustLevel(IAnimationControllerStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI acfs_get_MaxRate(IAnimationControllerStatics *i, FLOAT *v) { *v = 8.0f; return S_OK; }
static HRESULT WINAPI acfs_get_MinRate(IAnimationControllerStatics *i, FLOAT *v) { *v = -8.0f; return S_OK; }
static const IAnimationControllerStaticsVtbl acfs_vtbl = { acfs_QI, acfs_AddRef, acfs_Release, acfs_GetIids, acfs_GetRuntimeClassName, acfs_GetTrustLevel, acfs_get_MaxRate, acfs_get_MinRate };

static struct ac_factory_impl ac_factory_obj = { { &acf_vtbl }, { &acfs_vtbl } };
IActivationFactory *animation_controller_factory = &ac_factory_obj.IActivationFactory_iface;

/* 7. SceneLightingEffect factory (activatable default) */
static HRESULT WINAPI slef_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = i; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI slef_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI slef_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI slef_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI slef_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Effects_SceneLightingEffect, n); }
static HRESULT WINAPI slef_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI slef_Activate(IActivationFactory *i, IInspectable **out)
{
    ISceneLightingEffect *e = NULL;
    HRESULT hr = comp_scene_lighting_effect_create(&e);
    if (SUCCEEDED(hr)) *out = (IInspectable *)e;
    return hr;
}
static const IActivationFactoryVtbl slef_vtbl = { slef_QI, slef_AddRef, slef_Release, slef_GetIids, slef_GetRuntimeClassName, slef_GetTrustLevel, slef_Activate };
static IActivationFactory sle_factory_obj = { &slef_vtbl };
IActivationFactory *scene_lighting_effect_factory = &sle_factory_obj;

/* 8. Simple factories for CompositionObject, ExpressionAnimation, UIContext, UIContentRoot */
static HRESULT WINAPI co_fac_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionObject, n); }
static HRESULT WINAPI co_fac_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl co_fac_vtbl = { slef_QI, slef_AddRef, slef_Release, slef_GetIids, co_fac_GetRuntimeClassName, slef_GetTrustLevel, co_fac_Activate };
static IActivationFactory co_fac_obj = { &co_fac_vtbl };
IActivationFactory *composition_object_factory = &co_fac_obj;

static HRESULT WINAPI ea_fac_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_ExpressionAnimation, n); }
static HRESULT WINAPI ea_fac_Activate(IActivationFactory *i, IInspectable **o)
{
    IExpressionAnimation *a = NULL;
    HRESULT hr = comp_expression_anim_create(NULL, NULL, &a);
    if (SUCCEEDED(hr)) *o = (IInspectable *)a;
    return hr;
}
static const IActivationFactoryVtbl ea_fac_vtbl = { slef_QI, slef_AddRef, slef_Release, slef_GetIids, ea_fac_GetRuntimeClassName, slef_GetTrustLevel, ea_fac_Activate };
static IActivationFactory ea_fac_obj = { &ea_fac_vtbl };
IActivationFactory *expression_animation_factory = &ea_fac_obj;

static HRESULT WINAPI uic_fac_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_UIContext, n); }
static HRESULT WINAPI uic_fac_Activate(IActivationFactory *i, IInspectable **o)
{
    IUIContext *u = NULL;
    HRESULT hr = comp_ui_context_create(&u);
    if (SUCCEEDED(hr)) *o = (IInspectable *)u;
    return hr;
}
static const IActivationFactoryVtbl uic_fac_vtbl = { slef_QI, slef_AddRef, slef_Release, slef_GetIids, uic_fac_GetRuntimeClassName, slef_GetTrustLevel, uic_fac_Activate };
static IActivationFactory uic_fac_obj = { &uic_fac_vtbl };
IActivationFactory *ui_context_factory = &uic_fac_obj;

static HRESULT WINAPI uicr_fac_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_UIContentRoot, n); }
static HRESULT WINAPI uicr_fac_Activate(IActivationFactory *i, IInspectable **o)
{
    struct comp_ui_content_root *r = calloc(1, sizeof(*r));
    if (!r) return E_OUTOFMEMORY;
    r->IRoot_iface.lpVtbl = &uicr_vtbl;
    r->IAgileObject_iface.lpVtbl = &uicr_agile_vtbl;
    r->ref = 1;
    dcomp_module_lock();
    *o = (IInspectable *)&r->IRoot_iface;
    return S_OK;
}
static const IActivationFactoryVtbl uicr_fac_vtbl = { slef_QI, slef_AddRef, slef_Release, slef_GetIids, uicr_fac_GetRuntimeClassName, slef_GetTrustLevel, uicr_fac_Activate };
static IActivationFactory uicr_fac_obj = { &uicr_fac_vtbl };
IActivationFactory *ui_content_root_factory = &uicr_fac_obj;
