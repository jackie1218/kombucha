/*
 * Unit tests for dcomp.dll (DirectComposition and Windows.UI.Composition)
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
#define WIDL_using_Windows_UI_Composition
#define WIDL_using_Windows_UI_Composition_Desktop
#define WIDL_using_Windows_UI_Composition_Effects
#define WIDL_using_Windows_UI_Composition_Interactions

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "objbase.h"
#include "roapi.h"
#include "winstring.h"
#include "activation.h"
#include "dcomp.h"

#include "windows.foundation.h"
#include "windows.foundation.numerics.h"
#include "windows.graphics.h"
#include "windows.graphics.directx.h"
#include "windows.graphics.effects.h"
#include "windows.system.h"
#include "windows.ui.h"
#include "windows.ui.core.h"
#include "windows.ui.composition.h"
#include "windows.ui.composition.desktop.h"
#include "windows.ui.composition.effects.h"
#include "windows.ui.composition.interactions.h"
#include "windows.ui.composition.interop.h"

#include "wine/test.h"

/* NativeAOT IReferenceTracker IID - must return E_NOINTERFACE */
static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

typedef HRESULT (WINAPI *pfn_DllGetActivationFactory)(HSTRING, IActivationFactory **);
typedef HRESULT (WINAPI *pfn_DCompositionCreateDevice3)(IUnknown *, REFIID, void **);
typedef HRESULT (WINAPI *pfn_DCompositionCreateSurfaceHandle)(DWORD, SECURITY_ATTRIBUTES *, HANDLE *);

static pfn_DllGetActivationFactory pDllGetActivationFactory;
static pfn_DCompositionCreateDevice3 pDCompositionCreateDevice3;
static pfn_DCompositionCreateSurfaceHandle pDCompositionCreateSurfaceHandle;

static HSTRING make_hstring(const WCHAR *s)
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString(s, wcslen(s), &h);
    ok(hr == S_OK, "WindowsCreateString failed: %#lx\n", hr);
    return h;
}

static HRESULT get_dcomp_factory(const WCHAR *cls, REFIID iid, void **out)
{
    HSTRING hcls = make_hstring(cls);
    IActivationFactory *fac = NULL;
    HRESULT hr;

    *out = NULL;
    hr = pDllGetActivationFactory(hcls, &fac);
    WindowsDeleteString(hcls);
    if (FAILED(hr))
        return hr;

    hr = IActivationFactory_QueryInterface(fac, iid, out);
    IActivationFactory_Release(fac);
    return hr;
}

static void check_no_reference_tracker(IUnknown *unk, const char *label)
{
    void *rt = (void *)0xdeadbeef;
    HRESULT hr = IUnknown_QueryInterface(unk, &IID_IReferenceTracker_test, &rt);
    ok(hr == E_NOINTERFACE && rt == NULL,
            "%s: IReferenceTracker QI returned hr=%#lx, ptr=%p\n", label, hr, rt);
}

static HWND create_test_window(void)
{
    return CreateWindowExW(0, L"STATIC", L"dcomp_test", WS_POPUP,
            0, 0, 200, 150, NULL, NULL, GetModuleHandleW(NULL), NULL);
}

/* =========================================================================
 * Test 1: DirectComposition Native COM API
 * ========================================================================= */

static void test_dcomp_native_device(void)
{
    IDCompositionDevice *dev1 = NULL;
    IDCompositionDevice2 *dev2 = NULL;
    IDCompositionDevice3 *dev3 = NULL;
    IDCompositionDesktopDevice *desk = NULL;
    IDCompositionVisual *vis1 = NULL, *vis2 = NULL;
    IDCompositionVisual2 *vis2_a = NULL;
    IDCompositionTarget *tgt1 = NULL, *tgt2 = NULL;
    IDCompositionSurface *surf = NULL;
    IDCompositionVirtualSurface *vsurf = NULL;
    IDCompositionSurfaceFactory *sfac = NULL;
    DCOMPOSITION_FRAME_STATISTICS stats;
    BOOL valid = FALSE;
    HANDLE shandle = NULL;
    HWND hwnd;
    HRESULT hr;

    hr = DCompositionCreateDevice(NULL, &IID_IDCompositionDevice, (void **)&dev1);
    ok(hr == S_OK && dev1 != NULL, "DCompositionCreateDevice failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    check_no_reference_tracker((IUnknown *)dev1, "IDCompositionDevice");

    hr = IDCompositionDevice_CheckDeviceState(dev1, &valid);
    ok(hr == S_OK && valid == TRUE, "CheckDeviceState failed: %#lx valid=%d\n", hr, valid);

    memset(&stats, 0, sizeof(stats));
    hr = IDCompositionDevice_GetFrameStatistics(dev1, &stats);
    ok(hr == S_OK && stats.currentCompositionRate.Numerator == 60,
            "GetFrameStatistics failed: %#lx rate=%u\n", hr, stats.currentCompositionRate.Numerator);

    hr = IDCompositionDevice_CreateVisual(dev1, &vis1);
    ok(hr == S_OK && vis1 != NULL, "CreateVisual 1 failed: %#lx\n", hr);
    hr = IDCompositionDevice_CreateVisual(dev1, &vis2);
    ok(hr == S_OK && vis2 != NULL, "CreateVisual 2 failed: %#lx\n", hr);

    hr = IDCompositionVisual_SetOffsetX(vis1, 10.0f);
    ok(hr == S_OK, "SetOffsetX failed: %#lx\n", hr);
    hr = IDCompositionVisual_SetOffsetY(vis1, 20.0f);
    ok(hr == S_OK, "SetOffsetY failed: %#lx\n", hr);

    hr = IDCompositionVisual_AddVisual(vis1, vis2, TRUE, NULL);
    ok(hr == S_OK, "AddVisual failed: %#lx\n", hr);
    hr = IDCompositionVisual_AddVisual(vis1, vis2, TRUE, NULL);
    ok(hr == E_INVALIDARG, "Duplicate AddVisual should fail with E_INVALIDARG, got %#lx\n", hr);
    hr = IDCompositionVisual_RemoveVisual(vis1, vis2);
    ok(hr == S_OK, "RemoveVisual failed: %#lx\n", hr);

    hwnd = create_test_window();
    ok(hwnd != NULL, "CreateWindowExW failed\n");

    hr = IDCompositionDevice_CreateTargetForHwnd(dev1, hwnd, FALSE, &tgt1);
    ok(hr == S_OK && tgt1 != NULL, "CreateTargetForHwnd failed: %#lx\n", hr);
    hr = IDCompositionDevice_CreateTargetForHwnd(dev1, hwnd, FALSE, &tgt2);
    ok(hr == DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED,
            "Duplicate CreateTargetForHwnd expected WINDOW_ALREADY_COMPOSED, got %#lx\n", hr);
    hr = IDCompositionTarget_SetRoot(tgt1, vis1);
    ok(hr == S_OK, "SetRoot failed: %#lx\n", hr);
    hr = IDCompositionDevice_Commit(dev1);
    ok(hr == S_OK, "Commit failed: %#lx\n", hr);
    hr = IDCompositionDevice_WaitForCommitCompletion(dev1);
    ok(hr == S_OK, "WaitForCommitCompletion failed: %#lx\n", hr);

    IDCompositionTarget_Release(tgt1);
    IDCompositionVisual_Release(vis2);
    IDCompositionVisual_Release(vis1);
    IDCompositionDevice_Release(dev1);

    hr = DCompositionCreateDevice2(NULL, &IID_IDCompositionDesktopDevice, (void **)&desk);
    ok(hr == S_OK && desk != NULL, "DCompositionCreateDevice2 desktop failed: %#lx\n", hr);
    if (desk)
    {
        hr = IDCompositionDesktopDevice_QueryInterface(desk, &IID_IDCompositionDevice2, (void **)&dev2);
        ok(hr == S_OK && dev2 != NULL, "QI IDCompositionDevice2 failed: %#lx\n", hr);
        hr = IDCompositionDesktopDevice_CreateVisual(desk, &vis2_a);
        ok(hr == S_OK && vis2_a != NULL, "Desktop CreateVisual failed: %#lx\n", hr);
        hr = IDCompositionDesktopDevice_CreateSurfaceFactory(desk, NULL, &sfac);
        ok(hr == S_OK && sfac != NULL, "CreateSurfaceFactory failed: %#lx\n", hr);
        if (sfac)
        {
            hr = IDCompositionSurfaceFactory_CreateSurface(sfac, 64, 64, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, &surf);
            ok(hr == S_OK && surf != NULL, "CreateSurface failed: %#lx\n", hr);
            hr = IDCompositionSurfaceFactory_CreateVirtualSurface(sfac, 128, 128, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, &vsurf);
            ok(hr == S_OK && vsurf != NULL, "CreateVirtualSurface failed: %#lx\n", hr);
            if (vsurf)
            {
                hr = IDCompositionVirtualSurface_Resize(vsurf, 256, 256);
                ok(hr == S_OK, "VirtualSurface Resize failed: %#lx\n", hr);
                IDCompositionVirtualSurface_Release(vsurf);
            }
            if (surf) IDCompositionSurface_Release(surf);
            IDCompositionSurfaceFactory_Release(sfac);
        }
        if (vis2_a) IDCompositionVisual2_Release(vis2_a);
        if (dev2) IDCompositionDevice2_Release(dev2);
        IDCompositionDesktopDevice_Release(desk);
    }

    if (pDCompositionCreateDevice3)
    {
        hr = pDCompositionCreateDevice3(NULL, &IID_IDCompositionDevice3, (void **)&dev3);
        ok(hr == S_OK && dev3 != NULL, "DCompositionCreateDevice3 failed: %#lx\n", hr);
        if (dev3) IDCompositionDevice3_Release(dev3);
    }

    if (pDCompositionCreateSurfaceHandle)
    {
        hr = pDCompositionCreateSurfaceHandle(COMPOSITIONOBJECT_ALL_ACCESS, NULL, &shandle);
        ok(hr == S_OK && shandle != NULL, "DCompositionCreateSurfaceHandle failed: %#lx\n", hr);
        if (shandle) CloseHandle(shandle);
    }

    DestroyWindow(hwnd);
}

/* =========================================================================
 * Callback helpers for ScopedBatch, GraphicsDevice, InteractionTracker
 * ========================================================================= */

struct batch_handler_test
{
    ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs iface;
    LONG ref;
    LONG called;
};

static HRESULT WINAPI bh_QI(ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *i, REFIID iid, void **o)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs))
    { *o = i; InterlockedIncrement(&CONTAINING_RECORD(i, struct batch_handler_test, iface)->ref); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI bh_AddRef(ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *i)
{
    return InterlockedIncrement(&CONTAINING_RECORD(i, struct batch_handler_test, iface)->ref);
}
static ULONG WINAPI bh_Release(ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *i)
{
    return InterlockedDecrement(&CONTAINING_RECORD(i, struct batch_handler_test, iface)->ref);
}
static HRESULT WINAPI bh_Invoke(ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *i,
        IInspectable *sender, ICompositionBatchCompletedEventArgs *args)
{
    struct batch_handler_test *h = CONTAINING_RECORD(i, struct batch_handler_test, iface);
    ok(sender != NULL && args != NULL, "BatchCompleted sender=%p args=%p\n", sender, args);
    InterlockedIncrement(&h->called);
    return S_OK;
}
static const ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgsVtbl bh_vtbl =
{ bh_QI, bh_AddRef, bh_Release, bh_Invoke };

struct dev_replaced_test
{
    ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs iface;
    LONG ref;
    LONG called;
};
static HRESULT WINAPI dr_QI(ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *i, REFIID iid, void **o)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs))
    { *o = i; InterlockedIncrement(&CONTAINING_RECORD(i, struct dev_replaced_test, iface)->ref); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dr_AddRef(ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *i)
{ return InterlockedIncrement(&CONTAINING_RECORD(i, struct dev_replaced_test, iface)->ref); }
static ULONG WINAPI dr_Release(ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *i)
{ return InterlockedDecrement(&CONTAINING_RECORD(i, struct dev_replaced_test, iface)->ref); }
static HRESULT WINAPI dr_Invoke(ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgs *i,
        ICompositionGraphicsDevice *sender, IRenderingDeviceReplacedEventArgs *args)
{
    struct dev_replaced_test *h = CONTAINING_RECORD(i, struct dev_replaced_test, iface);
    ICompositionGraphicsDevice *gd = NULL;
    ok(sender != NULL && args != NULL, "DeviceReplaced sender=%p args=%p\n", sender, args);
    if (args && SUCCEEDED(IRenderingDeviceReplacedEventArgs_get_GraphicsDevice(args, &gd)))
    {
        ok(gd == sender, "GraphicsDevice mismatch\n");
        if (gd) ICompositionGraphicsDevice_Release(gd);
    }
    InterlockedIncrement(&h->called);
    return S_OK;
}
static const ITypedEventHandler_CompositionGraphicsDevice_RenderingDeviceReplacedEventArgsVtbl dr_vtbl =
{ dr_QI, dr_AddRef, dr_Release, dr_Invoke };

struct tracker_owner_test
{
    IInteractionTrackerOwner iface;
    LONG ref;
    LONG values_changed_count;
    Vector3 last_pos;
    INT32 last_req_id;
};
static HRESULT WINAPI to_QI(IInteractionTrackerOwner *i, REFIID iid, void **o)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IInteractionTrackerOwner))
    { *o = i; InterlockedIncrement(&CONTAINING_RECORD(i, struct tracker_owner_test, iface)->ref); return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI to_AddRef(IInteractionTrackerOwner *i) { return InterlockedIncrement(&CONTAINING_RECORD(i, struct tracker_owner_test, iface)->ref); }
static ULONG WINAPI to_Release(IInteractionTrackerOwner *i) { return InterlockedDecrement(&CONTAINING_RECORD(i, struct tracker_owner_test, iface)->ref); }
static HRESULT WINAPI to_GetIids(IInteractionTrackerOwner *i, ULONG *c, IID **ids) { *c = 0; *ids = NULL; return S_OK; }
static HRESULT WINAPI to_GetRuntimeClassName(IInteractionTrackerOwner *i, HSTRING *n) { *n = NULL; return S_OK; }
static HRESULT WINAPI to_GetTrustLevel(IInteractionTrackerOwner *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI to_Custom(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerCustomAnimationStateEnteredArgs *a) { return S_OK; }
static HRESULT WINAPI to_Idle(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerIdleStateEnteredArgs *a) { return S_OK; }
static HRESULT WINAPI to_Inertia(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerInertiaStateEnteredArgs *a) { return S_OK; }
static HRESULT WINAPI to_Interacting(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerInteractingStateEnteredArgs *a) { return S_OK; }
static HRESULT WINAPI to_Ignored(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerRequestIgnoredArgs *a) { return S_OK; }
static HRESULT WINAPI to_ValuesChanged(IInteractionTrackerOwner *i, IInteractionTracker *s, IInteractionTrackerValuesChangedArgs *a)
{
    struct tracker_owner_test *o = CONTAINING_RECORD(i, struct tracker_owner_test, iface);
    IInteractionTrackerValuesChangedArgs_get_Position(a, &o->last_pos);
    IInteractionTrackerValuesChangedArgs_get_RequestId(a, &o->last_req_id);
    InterlockedIncrement(&o->values_changed_count);
    return S_OK;
}
static const IInteractionTrackerOwnerVtbl to_vtbl =
{ to_QI, to_AddRef, to_Release, to_GetIids, to_GetRuntimeClassName, to_GetTrustLevel, to_Custom, to_Idle, to_Inertia, to_Interacting, to_Ignored, to_ValuesChanged };

/* =========================================================================
 * Test 2: WinRT Compositor, Visual Tree, Brushes, Animations, PropertySet,
 *         ScopedBatch, Interop, GraphicsDevice, Effects, Interactions
 * ========================================================================= */

static void test_winrt_composition(void)
{
    IActivationFactory *fac = NULL;
    ICompositorStatics *cstat = NULL;
    ICompositor *comp = NULL;
    ICompositor2 *comp2 = NULL;
    ICompositor3 *comp3 = NULL;
    ICompositor4 *comp4 = NULL;
    ICompositor5 *comp5 = NULL;
    ICompositor6 *comp6 = NULL;
    ICompositor7 *comp7 = NULL;
    ICompositor8 *comp8 = NULL;
    ICompositorWithRadialGradient *comp_rg = NULL;
    ICompositorWithVisualSurface *comp_vs = NULL;
    ICompositorWithBlurredWallpaperBackdropBrush *comp_bw = NULL;
    ICompositorInterop *cinterop = NULL;
    ICompositorDesktopInterop *cdinterop = NULL;
    IInspectable *insp = NULL;
    IContainerVisual *root = NULL;
    ISpriteVisual *sprite = NULL;
    ILayerVisual *layer = NULL;
    IShapeVisual *shape_vis = NULL;
    IRedirectVisual *redir = NULL;
    IVisual *v_root = NULL, *v_sprite = NULL, *v_layer = NULL;
    IVisual2 *v2_sprite = NULL;
    IVisualCollection *children = NULL;
    IContainerVisual *parent_out = NULL;
    ICompositionColorBrush *color_brush = NULL;
    ICompositionBackdropBrush *bd_brush = NULL;
    ICompositionLinearGradientBrush *lgrad = NULL;
    ICompositionRadialGradientBrush *rgrad = NULL;
    ICompositionPropertySet *props = NULL;
    ICompositionPropertySet2 *props2 = NULL;
    IScalarKeyFrameAnimation *skf = NULL;
    IKeyFrameAnimation *kf = NULL;
    IExpressionAnimation *expr = NULL;
    ICompositionScopedBatch *batch = NULL;
    IDesktopWindowTarget *dtgt = NULL, *dtgt2 = NULL;
    IDesktopWindowTargetInterop *dtgt_interop = NULL;
    ICompositionTarget *ctgt = NULL;
    ICompositionGraphicsDevice *gdev = NULL;
    ICompositionGraphicsDeviceInterop *gdev_interop = NULL;
    ICompositionDrawingSurface *dsurf = NULL;
    ICompositionDrawingSurface2 *dsurf2 = NULL;
    ISceneLightingEffect *sle = NULL;
    IGraphicsEffect *ge = NULL;
    ICompositionEffectFactory *efac = NULL;
    ICompositionEffectBrush *ebrush = NULL;
    ICompositionCapabilitiesStatics *cap_stat = NULL;
    ICompositionCapabilities *caps = NULL;
    IInteractionTrackerStatics *it_stat = NULL;
    IInteractionTracker *tracker = NULL;
    IVisualInteractionSourceStatics *vis_stat = NULL;
    IVisualInteractionSource *vis_src = NULL;
    ICompositionInteractionSourceCollection *isrc_col = NULL;
    ICompositionInteractionSource *isrc = NULL;
    IClosable *closable = NULL;
    struct batch_handler_test bh = { { &bh_vtbl }, 1, 0 };
    struct dev_replaced_test dr = { { &dr_vtbl }, 1, 0 };
    struct tracker_owner_test owner = { { &to_vtbl }, 1, 0, {0,0,0}, 0 };
    EventRegistrationToken tok;
    FLOAT fval = 0.0f;
    INT32 count = 0, req_id = 0;
    boolean bval = FALSE;
    Color col = { 255, 10, 20, 30 }, col_out;
    Vector3 v3 = { 10.0f, 20.0f, 30.0f }, v3_out;
    Vector2 v2 = { 100.0f, 50.0f }, v2_out;
    Size sz = { 64.0f, 64.0f }, sz_out;
    SizeInt32 sz32 = { 128, 96 }, sz32_out;
    CompositionGetValueStatus status;
    CompositionEffectFactoryLoadStatus load_status;
    HSTRING hkey, hexpr, hname;
    HWND hwnd, hwnd_out = NULL;
    HRESULT hr;

    /* Activate Compositor */
    hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_Compositor, &IID_IActivationFactory, (void **)&fac);
    ok(hr == S_OK && fac != NULL, "Get Compositor factory failed: %#lx\n", hr);
    if (FAILED(hr)) return;

    hr = IActivationFactory_QueryInterface(fac, &IID_ICompositorStatics, (void **)&cstat);
    ok(hr == S_OK && cstat != NULL, "QI ICompositorStatics failed: %#lx\n", hr);
    if (cstat)
    {
        hr = ICompositorStatics_get_MaxGlobalPlaybackRate(cstat, &fval);
        ok(hr == S_OK && fval > 1.0f, "MaxGlobalPlaybackRate failed: %#lx val=%f\n", hr, fval);
        ICompositorStatics_Release(cstat);
    }

    hr = IActivationFactory_ActivateInstance(fac, &insp);
    ok(hr == S_OK && insp != NULL, "ActivateInstance Compositor failed: %#lx\n", hr);
    IActivationFactory_Release(fac);
    if (FAILED(hr)) return;

    check_no_reference_tracker((IUnknown *)insp, "Compositor");

    hr = IInspectable_QueryInterface(insp, &IID_ICompositor, (void **)&comp);
    ok(hr == S_OK, "QI ICompositor failed: %#lx\n", hr);
    IInspectable_Release(insp);

    /* Query all Compositor versions and interop interfaces */
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor2, (void **)&comp2) == S_OK, "QI ICompositor2\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor3, (void **)&comp3) == S_OK, "QI ICompositor3\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor4, (void **)&comp4) == S_OK, "QI ICompositor4\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor5, (void **)&comp5) == S_OK, "QI ICompositor5\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor6, (void **)&comp6) == S_OK, "QI ICompositor6\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor7, (void **)&comp7) == S_OK, "QI ICompositor7\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositor8, (void **)&comp8) == S_OK, "QI ICompositor8\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositorWithRadialGradient, (void **)&comp_rg) == S_OK, "QI WithRadialGradient\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositorWithVisualSurface, (void **)&comp_vs) == S_OK, "QI WithVisualSurface\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositorWithBlurredWallpaperBackdropBrush, (void **)&comp_bw) == S_OK, "QI WithBlurredWallpaper\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositorInterop, (void **)&cinterop) == S_OK, "QI ICompositorInterop\n");
    ok(ICompositor_QueryInterface(comp, &IID_ICompositorDesktopInterop, (void **)&cdinterop) == S_OK, "QI ICompositorDesktopInterop\n");

    /* Visual tree & properties */
    ok(ICompositor_CreateContainerVisual(comp, &root) == S_OK, "CreateContainerVisual\n");
    ok(ICompositor_CreateSpriteVisual(comp, &sprite) == S_OK, "CreateSpriteVisual\n");
    ok(ICompositor2_CreateLayerVisual(comp2, &layer) == S_OK, "CreateLayerVisual\n");
    ok(ICompositor5_CreateShapeVisual(comp5, &shape_vis) == S_OK, "CreateShapeVisual\n");
    ok(ICompositor6_CreateRedirectVisual(comp6, &redir) == S_OK, "CreateRedirectVisual\n");

    check_no_reference_tracker((IUnknown *)sprite, "SpriteVisual");

    ok(IContainerVisual_QueryInterface(root, &IID_IVisual, (void **)&v_root) == S_OK, "QI IVisual root\n");
    ok(ISpriteVisual_QueryInterface(sprite, &IID_IVisual, (void **)&v_sprite) == S_OK, "QI IVisual sprite\n");
    ok(ISpriteVisual_QueryInterface(sprite, &IID_IVisual2, (void **)&v2_sprite) == S_OK, "QI IVisual2 sprite\n");
    ok(ILayerVisual_QueryInterface(layer, &IID_IVisual, (void **)&v_layer) == S_OK, "QI IVisual layer\n");

    /* Verify defaults */
    ok(IVisual_get_Opacity(v_sprite, &fval) == S_OK && fval == 1.0f, "Default Opacity=%f\n", fval);
    ok(IVisual_get_IsVisible(v_sprite, &bval) == S_OK && bval == TRUE, "Default IsVisible=%d\n", bval);
    ok(IVisual_get_Scale(v_sprite, &v3_out) == S_OK && v3_out.X == 1.0f && v3_out.Y == 1.0f && v3_out.Z == 1.0f, "Default Scale\n");

    /* Round-trip properties */
    ok(IVisual_put_Offset(v_sprite, v3) == S_OK, "put_Offset\n");
    ok(IVisual_get_Offset(v_sprite, &v3_out) == S_OK && v3_out.X == 10.0f && v3_out.Y == 20.0f && v3_out.Z == 30.0f, "get_Offset\n");
    ok(IVisual_put_Size(v_sprite, v2) == S_OK, "put_Size\n");
    ok(IVisual_get_Size(v_sprite, &v2_out) == S_OK && v2_out.X == 100.0f && v2_out.Y == 50.0f, "get_Size\n");
    ok(IVisual_put_Opacity(v_sprite, 0.5f) == S_OK, "put_Opacity\n");
    ok(IVisual_get_Opacity(v_sprite, &fval) == S_OK && fval == 0.5f, "get_Opacity\n");
    ok(IVisual2_put_RelativeSizeAdjustment(v2_sprite, v2) == S_OK, "put_RelativeSizeAdjustment\n");

    /* VisualCollection */
    ok(IContainerVisual_get_Children(root, &children) == S_OK && children != NULL, "get_Children\n");
    ok(IVisualCollection_InsertAtTop(children, v_sprite) == S_OK, "InsertAtTop sprite\n");
    ok(IVisualCollection_InsertAtBottom(children, v_layer) == S_OK, "InsertAtBottom layer\n");
    ok(IVisualCollection_get_Count(children, &count) == S_OK && count == 2, "Count=%d\n", count);
    ok(IVisual_get_Parent(v_sprite, &parent_out) == S_OK && parent_out == root, "Parent check\n");
    if (parent_out) IContainerVisual_Release(parent_out);
    ok(IVisualCollection_InsertAtTop(children, v_sprite) == E_INVALIDARG, "Double insert should fail\n");
    ok(IVisualCollection_Remove(children, v_layer) == S_OK, "Remove layer\n");
    ok(IVisualCollection_get_Count(children, &count) == S_OK && count == 1, "Count after remove=%d\n", count);

    /* Brushes */
    ok(ICompositor_CreateColorBrushWithColor(comp, col, &color_brush) == S_OK, "CreateColorBrushWithColor\n");
    ok(ICompositionColorBrush_get_Color(color_brush, &col_out) == S_OK && col_out.R == 10 && col_out.G == 20 && col_out.B == 30, "get_Color\n");
    ok(ICompositor3_CreateHostBackdropBrush(comp3, &bd_brush) == S_OK && bd_brush != NULL, "CreateHostBackdropBrush\n");
    ICompositionBackdropBrush_Release(bd_brush);
    ok(ICompositorWithBlurredWallpaperBackdropBrush_TryCreateBlurredWallpaperBackdropBrush(comp_bw, &bd_brush) == S_OK && bd_brush != NULL, "TryCreateBlurredWallpaper\n");
    ICompositionBackdropBrush_Release(bd_brush);
    ok(ICompositor4_CreateLinearGradientBrush(comp4, &lgrad) == S_OK && lgrad != NULL, "CreateLinearGradientBrush\n");
    ICompositionLinearGradientBrush_Release(lgrad);
    ok(ICompositorWithRadialGradient_CreateRadialGradientBrush(comp_rg, &rgrad) == S_OK && rgrad != NULL, "CreateRadialGradientBrush\n");
    ICompositionRadialGradientBrush_Release(rgrad);

    /* PropertySet */
    ok(ICompositor_CreatePropertySet(comp, &props) == S_OK, "CreatePropertySet\n");
    ok(ICompositionPropertySet_QueryInterface(props, &IID_ICompositionPropertySet2, (void **)&props2) == S_OK, "QI PropertySet2\n");
    hkey = make_hstring(L"Alpha");
    ok(ICompositionPropertySet_InsertScalar(props, hkey, 0.75f) == S_OK, "InsertScalar\n");
    ok(ICompositionPropertySet_TryGetScalar(props, hkey, &fval, &status) == S_OK && status == CompositionGetValueStatus_Succeeded && fval == 0.75f, "TryGetScalar\n");
    ok(ICompositionPropertySet_TryGetColor(props, hkey, &col_out, &status) == S_OK && status == CompositionGetValueStatus_TypeMismatch, "TypeMismatch check\n");
    ok(ICompositionPropertySet2_InsertBoolean(props2, hkey, TRUE) == S_OK, "InsertBoolean\n");
    ok(ICompositionPropertySet2_TryGetBoolean(props2, hkey, &bval, &status) == S_OK && status == CompositionGetValueStatus_Succeeded && bval == TRUE, "TryGetBoolean\n");
    WindowsDeleteString(hkey);
    hkey = make_hstring(L"Missing");
    ok(ICompositionPropertySet_TryGetScalar(props, hkey, &fval, &status) == S_OK && status == CompositionGetValueStatus_NotFound, "NotFound check\n");
    WindowsDeleteString(hkey);

    /* Animations & ScopedBatch */
    ok(ICompositor_CreateScalarKeyFrameAnimation(comp, &skf) == S_OK, "CreateScalarKF\n");
    ok(IScalarKeyFrameAnimation_InsertKeyFrame(skf, 0.0f, 0.0f) == S_OK, "InsertKF 0\n");
    ok(IScalarKeyFrameAnimation_InsertKeyFrame(skf, 1.0f, 1.0f) == S_OK, "InsertKF 1\n");
    ok(IScalarKeyFrameAnimation_QueryInterface(skf, &IID_IKeyFrameAnimation, (void **)&kf) == S_OK, "QI IKeyFrameAnimation\n");
    ok(IKeyFrameAnimation_get_KeyFrameCount(kf, &count) == S_OK && count == 2, "KeyFrameCount=%d\n", count);
    IKeyFrameAnimation_Release(kf);
    IScalarKeyFrameAnimation_Release(skf);

    hexpr = make_hstring(L"visual.Offset.X + 10");
    ok(ICompositor_CreateExpressionAnimationWithExpression(comp, hexpr, &expr) == S_OK, "CreateExprAnim\n");
    WindowsDeleteString(hexpr);
    IExpressionAnimation_Release(expr);

    ok(ICompositor_CreateScopedBatch(comp, CompositionBatchTypes_Animation, &batch) == S_OK, "CreateScopedBatch\n");
    ok(ICompositionScopedBatch_get_IsActive(batch, &bval) == S_OK && bval == TRUE, "ScopedBatch IsActive\n");
    ok(ICompositionScopedBatch_add_Completed(batch, &bh.iface, &tok) == S_OK, "add_Completed\n");
    ok(ICompositionScopedBatch_End(batch) == S_OK, "ScopedBatch End\n");
    ok(ICompositionScopedBatch_get_IsEnded(batch, &bval) == S_OK && bval == TRUE, "ScopedBatch IsEnded\n");
    ok(bh.called == 1, "Expected ScopedBatch Completed called once, got %ld\n", bh.called);
    ICompositionScopedBatch_Release(batch);

    /* DesktopWindowTarget Interop */
    hwnd = create_test_window();
    ok(ICompositorDesktopInterop_CreateDesktopWindowTarget(cdinterop, hwnd, TRUE, &dtgt) == S_OK && dtgt != NULL, "CreateDesktopWindowTarget\n");
    ok(ICompositorDesktopInterop_CreateDesktopWindowTarget(cdinterop, hwnd, TRUE, &dtgt2) == DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED, "Duplicate DesktopWindowTarget\n");
    ok(IDesktopWindowTarget_get_IsTopmost(dtgt, &bval) == S_OK && bval == TRUE, "IsTopmost\n");
    ok(IDesktopWindowTarget_QueryInterface(dtgt, &IID_IDesktopWindowTargetInterop, (void **)&dtgt_interop) == S_OK, "QI IDesktopWindowTargetInterop\n");
    ok(IDesktopWindowTargetInterop_get_Hwnd(dtgt_interop, &hwnd_out) == S_OK && hwnd_out == hwnd, "get_Hwnd\n");
    IDesktopWindowTargetInterop_Release(dtgt_interop);
    ok(IDesktopWindowTarget_QueryInterface(dtgt, &IID_ICompositionTarget, (void **)&ctgt) == S_OK, "QI ICompositionTarget\n");
    ok(ICompositionTarget_put_Root(ctgt, v_root) == S_OK, "Target put_Root\n");
    ICompositionTarget_Release(ctgt);
    IDesktopWindowTarget_Release(dtgt);
    DestroyWindow(hwnd);

    /* CompositionGraphicsDevice & DrawingSurface */
    ok(ICompositorInterop_CreateGraphicsDevice(cinterop, NULL, &gdev) == S_OK && gdev != NULL, "CreateGraphicsDevice\n");
    ok(ICompositionGraphicsDevice_add_RenderingDeviceReplaced(gdev, &dr.iface, &tok) == S_OK, "add_RenderingDeviceReplaced\n");
    ok(ICompositionGraphicsDevice_QueryInterface(gdev, &IID_ICompositionGraphicsDeviceInterop, (void **)&gdev_interop) == S_OK, "QI GraphicsDeviceInterop\n");
    ok(ICompositionGraphicsDeviceInterop_SetRenderingDevice(gdev_interop, NULL) == S_OK, "SetRenderingDevice\n");
    ok(dr.called == 1, "Expected RenderingDeviceReplaced called once, got %ld\n", dr.called);
    ok(ICompositionGraphicsDevice_CreateDrawingSurface(gdev, sz, DirectXPixelFormat_B8G8R8A8UIntNormalized, DirectXAlphaMode_Premultiplied, &dsurf) == S_OK, "CreateDrawingSurface\n");
    ok(ICompositionDrawingSurface_get_Size(dsurf, &sz_out) == S_OK && sz_out.Width == 64.0f && sz_out.Height == 64.0f, "DrawingSurface Size\n");
    ok(ICompositionDrawingSurface_QueryInterface(dsurf, &IID_ICompositionDrawingSurface2, (void **)&dsurf2) == S_OK, "QI DrawingSurface2\n");
    ok(ICompositionDrawingSurface2_Resize(dsurf2, sz32) == S_OK, "DrawingSurface2 Resize\n");
    ok(ICompositionDrawingSurface2_get_SizeInt32(dsurf2, &sz32_out) == S_OK && sz32_out.Width == 128 && sz32_out.Height == 96, "DrawingSurface2 SizeInt32\n");
    ICompositionDrawingSurface2_Release(dsurf2);
    ICompositionDrawingSurface_Release(dsurf);
    ICompositionGraphicsDeviceInterop_Release(gdev_interop);
    ICompositionGraphicsDevice_Release(gdev);

    /* SceneLightingEffect & EffectFactory */
    hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_Effects_SceneLightingEffect, &IID_IActivationFactory, (void **)&fac);
    ok(hr == S_OK, "SceneLightingEffect factory hr=%#lx\n", hr);
    if (fac)
    {
        ok(IActivationFactory_ActivateInstance(fac, &insp) == S_OK, "Activate SceneLightingEffect\n");
        check_no_reference_tracker((IUnknown *)insp, "SceneLightingEffect");
        ok(IInspectable_QueryInterface(insp, &IID_ISceneLightingEffect, (void **)&sle) == S_OK, "QI ISceneLightingEffect\n");
        ok(ISceneLightingEffect_put_DiffuseAmount(sle, 0.8f) == S_OK, "put_DiffuseAmount\n");
        ok(ISceneLightingEffect_get_DiffuseAmount(sle, &fval) == S_OK && fval == 0.8f, "get_DiffuseAmount\n");
        ok(ISceneLightingEffect_QueryInterface(sle, &IID_IGraphicsEffect, (void **)&ge) == S_OK, "QI IGraphicsEffect\n");
        ok(ICompositor_CreateEffectFactory(comp, ge, &efac) == S_OK, "CreateEffectFactory\n");
        ok(ICompositionEffectFactory_get_LoadStatus(efac, &load_status) == S_OK && load_status == CompositionEffectFactoryLoadStatus_Success, "LoadStatus\n");
        ok(ICompositionEffectFactory_CreateBrush(efac, &ebrush) == S_OK && ebrush != NULL, "CreateEffectBrush\n");
        hname = make_hstring(L"Backdrop");
        ok(ICompositionEffectBrush_SetSourceParameter(ebrush, hname, (ICompositionBrush *)color_brush) == S_OK, "SetSourceParameter\n");
        WindowsDeleteString(hname);
        ICompositionEffectBrush_Release(ebrush);
        ICompositionEffectFactory_Release(efac);
        IGraphicsEffect_Release(ge);
        ISceneLightingEffect_Release(sle);
        IInspectable_Release(insp);
        IActivationFactory_Release(fac);
    }

    /* CompositionCapabilities & ICompositionCapabilitiesInteropFactory */
    hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_CompositionCapabilities, &IID_ICompositionCapabilitiesStatics, (void **)&cap_stat);
    ok(hr == S_OK && cap_stat != NULL, "CompositionCapabilitiesStatics hr=%#lx\n", hr);
    if (cap_stat)
    {
        ICompositionCapabilitiesInteropFactory *cap_interop = NULL;
        ICompositionCapabilities *caps_hwnd = NULL;

        ok(ICompositionCapabilitiesStatics_GetForCurrentView(cap_stat, &caps) == S_OK && caps != NULL, "GetForCurrentView\n");
        ok(ICompositionCapabilities_AreEffectsSupported(caps, &bval) == S_OK && bval == TRUE, "AreEffectsSupported\n");
        ICompositionCapabilities_Release(caps);

        ok(ICompositionCapabilitiesStatics_QueryInterface(cap_stat, &IID_ICompositionCapabilitiesInteropFactory, (void **)&cap_interop) == S_OK, "QI ICompositionCapabilitiesInteropFactory\n");
        if (cap_interop)
        {
            HWND cap_hwnd = create_test_window();
            ok(ICompositionCapabilitiesInteropFactory_GetForWindow(cap_interop, cap_hwnd, &caps_hwnd) == S_OK && caps_hwnd != NULL, "GetForWindow\n");
            if (caps_hwnd) ICompositionCapabilities_Release(caps_hwnd);
            DestroyWindow(cap_hwnd);
            ICompositionCapabilitiesInteropFactory_Release(cap_interop);
        }
        ICompositionCapabilitiesStatics_Release(cap_stat);
    }

    /* CompositionEffectSourceParameter, UIContext, UIContentRoot */
    {
        ICompositionEffectSourceParameterFactory *esp_fac = NULL;
        ICompositionEffectSourceParameter *esp = NULL;
        IActivationFactory *ui_fac = NULL;
        IInspectable *ui_obj = NULL;

        hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_CompositionEffectSourceParameter, &IID_ICompositionEffectSourceParameterFactory, (void **)&esp_fac);
        ok(hr == S_OK && esp_fac != NULL, "CompositionEffectSourceParameterFactory hr=%#lx\n", hr);
        if (esp_fac)
        {
            HSTRING out_name = NULL;
            hname = make_hstring(L"Backdrop");
            ok(ICompositionEffectSourceParameterFactory_Create(esp_fac, hname, &esp) == S_OK && esp != NULL, "Create CompositionEffectSourceParameter\n");
            if (esp)
            {
                ok(ICompositionEffectSourceParameter_get_Name(esp, &out_name) == S_OK && out_name != NULL, "get_Name\n");
                ok(!wcscmp(WindowsGetStringRawBuffer(out_name, NULL), L"Backdrop"), "Name mismatch\n");
                WindowsDeleteString(out_name);
                ICompositionEffectSourceParameter_Release(esp);
            }
            WindowsDeleteString(hname);
            ICompositionEffectSourceParameterFactory_Release(esp_fac);
        }

        hr = get_dcomp_factory(RuntimeClass_Windows_UI_UIContext, &IID_IActivationFactory, (void **)&ui_fac);
        ok(hr == S_OK && ui_fac != NULL, "UIContext factory hr=%#lx\n", hr);
        if (ui_fac)
        {
            ok(IActivationFactory_ActivateInstance(ui_fac, &ui_obj) == S_OK && ui_obj != NULL, "Activate UIContext\n");
            if (ui_obj)
            {
                check_no_reference_tracker((IUnknown *)ui_obj, "UIContext");
                IInspectable_Release(ui_obj);
            }
            IActivationFactory_Release(ui_fac);
            ui_fac = NULL;
            ui_obj = NULL;
        }

        hr = get_dcomp_factory(RuntimeClass_Windows_UI_UIContentRoot, &IID_IActivationFactory, (void **)&ui_fac);
        ok(hr == S_OK && ui_fac != NULL, "UIContentRoot factory hr=%#lx\n", hr);
        if (ui_fac)
        {
            ok(IActivationFactory_ActivateInstance(ui_fac, &ui_obj) == S_OK && ui_obj != NULL, "Activate UIContentRoot\n");
            if (ui_obj)
            {
                check_no_reference_tracker((IUnknown *)ui_obj, "UIContentRoot");
                IInspectable_Release(ui_obj);
            }
            IActivationFactory_Release(ui_fac);
        }
    }

    /* InteractionTracker & VisualInteractionSource */
    hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_Interactions_InteractionTracker, &IID_IInteractionTrackerStatics, (void **)&it_stat);
    ok(hr == S_OK && it_stat != NULL, "InteractionTrackerStatics hr=%#lx\n", hr);
    if (it_stat)
    {
        Vector3 minp = { 0.0f, 0.0f, 0.0f }, maxp = { 100.0f, 200.0f, 0.0f }, reqp = { 150.0f, 50.0f, 0.0f };
        ok(IInteractionTrackerStatics_CreateWithOwner(it_stat, comp, &owner.iface, &tracker) == S_OK, "CreateWithOwner\n");
        check_no_reference_tracker((IUnknown *)tracker, "InteractionTracker");
        ok(IInteractionTracker_put_MinPosition(tracker, minp) == S_OK, "put_MinPosition\n");
        ok(IInteractionTracker_put_MaxPosition(tracker, maxp) == S_OK, "put_MaxPosition\n");
        ok(IInteractionTracker_TryUpdatePosition(tracker, reqp, &req_id) == S_OK && req_id == 1, "TryUpdatePosition\n");
        ok(IInteractionTracker_get_Position(tracker, &v3_out) == S_OK && v3_out.X == 100.0f && v3_out.Y == 50.0f, "Clamped Position\n");
        ok(owner.values_changed_count == 1 && owner.last_req_id == 1, "Owner ValuesChanged called=%ld req=%d\n", owner.values_changed_count, owner.last_req_id);

        hr = get_dcomp_factory(RuntimeClass_Windows_UI_Composition_Interactions_VisualInteractionSource, &IID_IVisualInteractionSourceStatics, (void **)&vis_stat);
        ok(hr == S_OK && vis_stat != NULL, "VisualInteractionSourceStatics hr=%#lx\n", hr);
        if (vis_stat)
        {
            ok(IVisualInteractionSourceStatics_Create(vis_stat, v_sprite, &vis_src) == S_OK, "VisualInteractionSource Create\n");
            ok(IVisualInteractionSource_QueryInterface(vis_src, &IID_ICompositionInteractionSource, (void **)&isrc) == S_OK, "QI ICompositionInteractionSource\n");
            ok(IInteractionTracker_get_InteractionSources(tracker, &isrc_col) == S_OK, "get_InteractionSources\n");
            ok(ICompositionInteractionSourceCollection_Add(isrc_col, isrc) == S_OK, "Add InteractionSource\n");
            ok(ICompositionInteractionSourceCollection_get_Count(isrc_col, &count) == S_OK && count == 1, "InteractionSources Count=%d\n", count);
            ICompositionInteractionSourceCollection_Release(isrc_col);
            ICompositionInteractionSource_Release(isrc);
            IVisualInteractionSource_Release(vis_src);
            IVisualInteractionSourceStatics_Release(vis_stat);
        }

        IInteractionTracker_Release(tracker);
        IInteractionTrackerStatics_Release(it_stat);
    }

    /* Close compositor and verify RO_E_CLOSED */
    ok(ICompositor_QueryInterface(comp, &IID_IClosable, (void **)&closable) == S_OK, "QI IClosable\n");
    ok(IClosable_Close(closable) == S_OK, "Compositor Close\n");
    {
        IContainerVisual *closed_vis = NULL;
        ok(ICompositor_CreateContainerVisual(comp, &closed_vis) == RO_E_CLOSED, "Create after Close should return RO_E_CLOSED\n");
    }
    IClosable_Release(closable);

    /* StartAnimation initial keyframe application on a fresh Compositor */
    {
        IActivationFactory *comp_factory = NULL;
        IInspectable *c2_insp = NULL;
        ICompositor *c2 = NULL;
        ISpriteVisual *sv2 = NULL;
        IVisual *v2 = NULL;
        ICompositionObject *co2 = NULL;
        IScalarKeyFrameAnimation *skf = NULL;
        IVector3KeyFrameAnimation *v3kf = NULL;
        ICompositionAnimation *ca = NULL;
        HSTRING prop_op = NULL, prop_off = NULL, prop_sc = NULL;
        FLOAT op_val = -1.0f;
        Vector3 v3_val = { 0 };

        if (SUCCEEDED(get_dcomp_factory(RuntimeClass_Windows_UI_Composition_Compositor,
                                        &IID_IActivationFactory, (void **)&comp_factory)) && comp_factory &&
            SUCCEEDED(IActivationFactory_ActivateInstance(comp_factory, &c2_insp)) && c2_insp)
        {
            if (SUCCEEDED(IInspectable_QueryInterface(c2_insp, &IID_ICompositor, (void **)&c2)) && c2)
            {
                hr = ICompositor_CreateSpriteVisual(c2, &sv2);
                ok(hr == S_OK && sv2 != NULL, "CreateSpriteVisual for anim test hr %#lx\n", hr);
                if (sv2)
                {
                    ISpriteVisual_QueryInterface(sv2, &IID_IVisual, (void **)&v2);
                    ISpriteVisual_QueryInterface(sv2, &IID_ICompositionObject, (void **)&co2);

                    hr = ICompositor_CreateScalarKeyFrameAnimation(c2, &skf);
                    ok(hr == S_OK && skf != NULL, "CreateScalarKeyFrameAnimation hr %#lx\n", hr);
                    if (skf && co2 && v2)
                    {
                        IScalarKeyFrameAnimation_InsertKeyFrame(skf, 0.08f, 0.0f);
                        IScalarKeyFrameAnimation_InsertKeyFrame(skf, 0.50f, 0.75f);
                        IScalarKeyFrameAnimation_QueryInterface(skf, &IID_ICompositionAnimation, (void **)&ca);
                        WindowsCreateString(L"Opacity", 7, &prop_op);
                        hr = ICompositionObject_StartAnimation(co2, prop_op, ca);
                        ok(hr == S_OK, "StartAnimation(Opacity) hr %#lx\n", hr);
                        ok(IVisual_get_Opacity(v2, &op_val) == S_OK && op_val == 0.0f,
                           "Expected initial Opacity 0.0, got %f\n", op_val);
                        WindowsDeleteString(prop_op);
                        ICompositionAnimation_Release(ca);
                        IScalarKeyFrameAnimation_Release(skf);
                    }

                    hr = ICompositor_CreateVector3KeyFrameAnimation(c2, &v3kf);
                    ok(hr == S_OK && v3kf != NULL, "CreateVector3KeyFrameAnimation hr %#lx\n", hr);
                    if (v3kf && co2 && v2)
                    {
                        Vector3 off0 = { 245.5f, 172.0f, 0.0f };
                        Vector3 off1 = { 230.0f, 193.0f, 0.0f };
                        IVector3KeyFrameAnimation_InsertKeyFrame(v3kf, 0.05f, off0);
                        IVector3KeyFrameAnimation_InsertKeyFrame(v3kf, 0.95f, off1);
                        IVector3KeyFrameAnimation_QueryInterface(v3kf, &IID_ICompositionAnimation, (void **)&ca);
                        WindowsCreateString(L"Offset", 6, &prop_off);
                        hr = ICompositionObject_StartAnimation(co2, prop_off, ca);
                        ok(hr == S_OK, "StartAnimation(Offset) hr %#lx\n", hr);
                        ok(IVisual_get_Offset(v2, &v3_val) == S_OK && v3_val.X == 245.5f && v3_val.Y == 172.0f,
                           "Expected initial Offset (245.5, 172.0), got (%f, %f)\n", v3_val.X, v3_val.Y);
                        WindowsDeleteString(prop_off);
                        ICompositionAnimation_Release(ca);
                        IVector3KeyFrameAnimation_Release(v3kf);
                    }

                    hr = ICompositor_CreateVector3KeyFrameAnimation(c2, &v3kf);
                    if (SUCCEEDED(hr) && v3kf && co2 && v2)
                    {
                        Vector3 sc0 = { 0.52f, 0.52f, 1.0f };
                        IVector3KeyFrameAnimation_InsertKeyFrame(v3kf, 0.0f, sc0);
                        IVector3KeyFrameAnimation_QueryInterface(v3kf, &IID_ICompositionAnimation, (void **)&ca);
                        WindowsCreateString(L"Scale", 5, &prop_sc);
                        hr = ICompositionObject_StartAnimation(co2, prop_sc, ca);
                        ok(hr == S_OK, "StartAnimation(Scale) hr %#lx\n", hr);
                        ok(IVisual_get_Scale(v2, &v3_val) == S_OK && v3_val.X == 0.52f && v3_val.Y == 0.52f,
                           "Expected initial Scale (0.52, 0.52), got (%f, %f)\n", v3_val.X, v3_val.Y);
                        WindowsDeleteString(prop_sc);
                        ICompositionAnimation_Release(ca);
                        IVector3KeyFrameAnimation_Release(v3kf);
                    }

                    /* CompositionScopedBatch final keyframe on PropertySet + live ExpressionAnimation */
                    {
                        ICompositionPropertySet *ps_anim = NULL;
                        ICompositionObject *ps_co = NULL;
                        ICompositionScopedBatch *batch = NULL;
                        IScalarKeyFrameAnimation *ps_skf = NULL;
                        IExpressionAnimation *expr_op = NULL;
                        ICompositionAnimation *ps_ca = NULL, *expr_ca = NULL;
                        HSTRING hk_v = NULL, hk_o = NULL, h_expr = NULL, h_p = NULL;
                        CompositionGetValueStatus gv_st = CompositionGetValueStatus_NotFound;
                        FLOAT sval = -1.0f;

                        hr = ICompositor_CreatePropertySet(c2, &ps_anim);
                        ok(hr == S_OK && ps_anim != NULL, "CreatePropertySet hr %#lx\n", hr);
                        if (ps_anim)
                        {
                            WindowsCreateString(L"v", 1, &hk_v);
                            WindowsCreateString(L"o", 1, &hk_o);
                            WindowsCreateString(L"p", 1, &h_p);
                            WindowsCreateString(L"p.v + p.o", 9, &h_expr);

                            ICompositionPropertySet_InsertScalar(ps_anim, hk_v, 0.0f);
                            ICompositionPropertySet_InsertScalar(ps_anim, hk_o, 0.0f);
                            ICompositionPropertySet_QueryInterface(ps_anim, &IID_ICompositionObject, (void **)&ps_co);

                            hr = ICompositor_CreateExpressionAnimationWithExpression(c2, h_expr, &expr_op);
                            ok(hr == S_OK && expr_op != NULL, "CreateExpressionAnimation hr %#lx\n", hr);
                            if (expr_op && ps_co && co2 && v2)
                            {
                                IExpressionAnimation_QueryInterface(expr_op, &IID_ICompositionAnimation, (void **)&expr_ca);
                                ICompositionAnimation_SetReferenceParameter(expr_ca, h_p, ps_co);
                                WindowsCreateString(L"Opacity", 7, &prop_op);
                                hr = ICompositionObject_StartAnimation(co2, prop_op, expr_ca);
                                ok(hr == S_OK, "StartAnimation(Opacity expr) hr %#lx\n", hr);
                                ok(IVisual_get_Opacity(v2, &op_val) == S_OK && fabsf(op_val - 0.0f) < 1e-4f,
                                   "Expected initial expr Opacity 0.0, got %f\n", op_val);

                                hr = ICompositor_CreateScopedBatch(c2, CompositionBatchTypes_Animation, &batch);
                                ok(hr == S_OK && batch != NULL, "CreateScopedBatch hr %#lx\n", hr);
                                hr = ICompositor_CreateScalarKeyFrameAnimation(c2, &ps_skf);
                                ok(hr == S_OK && ps_skf != NULL, "CreateScalarKeyFrameAnimation hr %#lx\n", hr);
                                if (batch && ps_skf)
                                {
                                    IScalarKeyFrameAnimation_InsertKeyFrame(ps_skf, 0.0f, 0.0f);
                                    IScalarKeyFrameAnimation_InsertKeyFrame(ps_skf, 1.0f, 1.0f);
                                    IScalarKeyFrameAnimation_QueryInterface(ps_skf, &IID_ICompositionAnimation, (void **)&ps_ca);
                                    hr = ICompositionObject_StartAnimation(ps_co, hk_v, ps_ca);
                                    ok(hr == S_OK, "PropertySet StartAnimation hr %#lx\n", hr);
                                    hr = ICompositionScopedBatch_End(batch);
                                    ok(hr == S_OK, "ScopedBatch End hr %#lx\n", hr);

                                    hr = ICompositionPropertySet_TryGetScalar(ps_anim, hk_v, &sval, &gv_st);
                                    ok(hr == S_OK && gv_st == CompositionGetValueStatus_Succeeded && fabsf(sval - 1.0f) < 1e-4f,
                                       "Expected PropertySet final scalar 1.0 after batch End, got %f (st=%d)\n", sval, gv_st);
                                    ok(IVisual_get_Opacity(v2, &op_val) == S_OK && fabsf(op_val - 1.0f) < 1e-4f,
                                       "Expected live expr Opacity 1.0 after batch End, got %f\n", op_val);

                                    ICompositionPropertySet_InsertScalar(ps_anim, hk_o, -0.25f);
                                    ok(IVisual_get_Opacity(v2, &op_val) == S_OK && fabsf(op_val - 0.75f) < 1e-4f,
                                       "Expected live expr Opacity 0.75 after offset update, got %f\n", op_val);

                                    ICompositionAnimation_Release(ps_ca);
                                }
                                if (ps_skf) IScalarKeyFrameAnimation_Release(ps_skf);
                                if (batch) ICompositionScopedBatch_Release(batch);
                                WindowsDeleteString(prop_op);
                                ICompositionAnimation_Release(expr_ca);
                                IExpressionAnimation_Release(expr_op);
                            }
                            if (ps_co) ICompositionObject_Release(ps_co);
                            WindowsDeleteString(hk_v);
                            WindowsDeleteString(hk_o);
                            WindowsDeleteString(h_p);
                            WindowsDeleteString(h_expr);
                            ICompositionPropertySet_Release(ps_anim);
                        }
                    }

                    if (co2) ICompositionObject_Release(co2);
                    if (v2) IVisual_Release(v2);
                    ISpriteVisual_Release(sv2);
                }
                ICompositor_Release(c2);
            }
            IInspectable_Release(c2_insp);
        }
        if (comp_factory) IActivationFactory_Release(comp_factory);
    }

    /* Cleanup */
    ICompositionPropertySet2_Release(props2);
    ICompositionPropertySet_Release(props);
    ICompositionColorBrush_Release(color_brush);
    IVisualCollection_Release(children);
    IVisual_Release(v_layer);
    IVisual2_Release(v2_sprite);
    IVisual_Release(v_sprite);
    IVisual_Release(v_root);
    IRedirectVisual_Release(redir);
    IShapeVisual_Release(shape_vis);
    ILayerVisual_Release(layer);
    ISpriteVisual_Release(sprite);
    IContainerVisual_Release(root);
    ICompositorDesktopInterop_Release(cdinterop);
    ICompositorInterop_Release(cinterop);
    ICompositorWithBlurredWallpaperBackdropBrush_Release(comp_bw);
    ICompositorWithVisualSurface_Release(comp_vs);
    ICompositorWithRadialGradient_Release(comp_rg);
    ICompositor8_Release(comp8);
    ICompositor7_Release(comp7);
    ICompositor6_Release(comp6);
    ICompositor5_Release(comp5);
    ICompositor4_Release(comp4);
    ICompositor3_Release(comp3);
    ICompositor2_Release(comp2);
    ICompositor_Release(comp);
}

START_TEST(dcomp)
{
    HMODULE hmod;

    RoInitialize(RO_INIT_MULTITHREADED);

    hmod = LoadLibraryW(L"dcomp.dll");
    ok(hmod != NULL, "Failed to load dcomp.dll\n");
    if (!hmod)
    {
        RoUninitialize();
        return;
    }

    pDllGetActivationFactory = (pfn_DllGetActivationFactory)GetProcAddress(hmod, "DllGetActivationFactory");
    pDCompositionCreateDevice3 = (pfn_DCompositionCreateDevice3)GetProcAddress(hmod, "DCompositionCreateDevice3");
    pDCompositionCreateSurfaceHandle = (pfn_DCompositionCreateSurfaceHandle)GetProcAddress(hmod, "DCompositionCreateSurfaceHandle");

    test_dcomp_native_device();
    if (pDllGetActivationFactory)
        test_winrt_composition();
    else
        win_skip("DllGetActivationFactory not exported\n");

    FreeLibrary(hmod);
    RoUninitialize();
}
