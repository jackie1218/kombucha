/* WinRT AppWindow, Presenter, TitleBar, Frame, Placement & Preview
 *
 * Copyright (C) 2026 Wine contributors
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winmgmt);

static LONG g_wm_async_id;

/* ============================================================================
 * Empty IVectorView<AppWindowTitleBarOcclusion*> & IVector<IVisualElement*>
 * ============================================================================ */

struct occ_vv
{
    IVectorView_AppWindowTitleBarOcclusion IVectorView_iface;
    LONG ref;
};

static inline struct occ_vv *impl_from_occ_vv( IVectorView_AppWindowTitleBarOcclusion *i ) { return CONTAINING_RECORD( i, struct occ_vv, IVectorView_iface ); }
static HRESULT WINAPI occvv_QI( IVectorView_AppWindowTitleBarOcclusion *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_AppWindowTitleBarOcclusion ))
    {
        *out = i; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI occvv_AddRef( IVectorView_AppWindowTitleBarOcclusion *i ) { return InterlockedIncrement( &impl_from_occ_vv( i )->ref ); }
static ULONG WINAPI occvv_Release( IVectorView_AppWindowTitleBarOcclusion *i )
{
    struct occ_vv *impl = impl_from_occ_vv( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI occvv_GetIids( IVectorView_AppWindowTitleBarOcclusion *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI occvv_GetName( IVectorView_AppWindowTitleBarOcclusion *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI occvv_GetTrust( IVectorView_AppWindowTitleBarOcclusion *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI occvv_GetAt( IVectorView_AppWindowTitleBarOcclusion *i, UINT32 idx, IAppWindowTitleBarOcclusion **v ) { if (v) *v = NULL; return E_BOUNDS; }
static HRESULT WINAPI occvv_Size( IVectorView_AppWindowTitleBarOcclusion *i, UINT32 *v ) { if (!v) return E_INVALIDARG; *v = 0; return S_OK; }
static HRESULT WINAPI occvv_IndexOf( IVectorView_AppWindowTitleBarOcclusion *i, IAppWindowTitleBarOcclusion *e, UINT32 *idx, boolean *f ) { if (idx) *idx = 0; if (f) *f = FALSE; return S_OK; }
static HRESULT WINAPI occvv_GetMany( IVectorView_AppWindowTitleBarOcclusion *i, UINT32 s, UINT32 c, IAppWindowTitleBarOcclusion **it, UINT32 *a ) { if (!a) return E_INVALIDARG; *a = 0; return S_OK; }
static const struct IVectorView_AppWindowTitleBarOcclusionVtbl occ_vv_vtbl =
{
    occvv_QI, occvv_AddRef, occvv_Release, occvv_GetIids, occvv_GetName, occvv_GetTrust,
    occvv_GetAt, occvv_Size, occvv_IndexOf, occvv_GetMany,
};

/* ============================================================================
 * AppWindowTitleBar
 * ============================================================================ */

struct app_titlebar
{
    IAppWindowTitleBar ITitleBar_iface;
    IAppWindowTitleBarVisibility IVisibility_iface;
    LONG ref;
    IReference_Color *colors[12];
    boolean extends_content;
    AppWindowTitleBarVisibility pref_visibility;
};

static inline struct app_titlebar *impl_from_titlebar( IAppWindowTitleBar *i ) { return CONTAINING_RECORD( i, struct app_titlebar, ITitleBar_iface ); }

static HRESULT WINAPI tb_QI( IAppWindowTitleBar *i, REFIID iid, void **out )
{
    struct app_titlebar *impl = impl_from_titlebar( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppWindowTitleBar ))
    {
        *out = &impl->ITitleBar_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAppWindowTitleBarVisibility ))
    {
        *out = &impl->IVisibility_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI tb_AddRef( IAppWindowTitleBar *i ) { return InterlockedIncrement( &impl_from_titlebar( i )->ref ); }
static ULONG WINAPI tb_Release( IAppWindowTitleBar *i )
{
    struct app_titlebar *impl = impl_from_titlebar( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        int k;
        for (k = 0; k < 12; k++)
            if (impl->colors[k]) IReference_Color_Release( impl->colors[k] );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tb_GetIids( IAppWindowTitleBar *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindowTitleBar;
    arr[1] = IID_IAppWindowTitleBarVisibility;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI tb_GetName( IAppWindowTitleBar *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindowTitleBar,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindowTitleBar ), n );
}
static HRESULT WINAPI tb_GetTrust( IAppWindowTitleBar *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT tb_get_color( struct app_titlebar *impl, int slot, IReference_Color **val )
{
    if (!val) return E_INVALIDARG;
    *val = impl->colors[slot];
    if (*val) IReference_Color_AddRef( *val );
    return S_OK;
}

static HRESULT tb_put_color( struct app_titlebar *impl, int slot, IReference_Color *val )
{
    if (val) IReference_Color_AddRef( val );
    if (impl->colors[slot]) IReference_Color_Release( impl->colors[slot] );
    impl->colors[slot] = val;
    return S_OK;
}

#define TB_COLOR_PROP( name, idx ) \
static HRESULT WINAPI tb_get_##name( IAppWindowTitleBar *i, IReference_Color **v ) { return tb_get_color( impl_from_titlebar( i ), idx, v ); } \
static HRESULT WINAPI tb_put_##name( IAppWindowTitleBar *i, IReference_Color *v ) { return tb_put_color( impl_from_titlebar( i ), idx, v ); }

TB_COLOR_PROP( BackgroundColor, 0 )
TB_COLOR_PROP( ButtonBackgroundColor, 1 )
TB_COLOR_PROP( ButtonForegroundColor, 2 )
TB_COLOR_PROP( ButtonHoverBackgroundColor, 3 )
TB_COLOR_PROP( ButtonHoverForegroundColor, 4 )
TB_COLOR_PROP( ButtonInactiveBackgroundColor, 5 )
TB_COLOR_PROP( ButtonInactiveForegroundColor, 6 )
TB_COLOR_PROP( ButtonPressedBackgroundColor, 7 )
TB_COLOR_PROP( ButtonPressedForegroundColor, 8 )
TB_COLOR_PROP( ForegroundColor, 9 )
TB_COLOR_PROP( InactiveBackgroundColor, 10 )
TB_COLOR_PROP( InactiveForegroundColor, 11 )

static HRESULT WINAPI tb_get_ExtendsContentIntoTitleBar( IAppWindowTitleBar *i, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_titlebar( i )->extends_content;
    return S_OK;
}

static HRESULT WINAPI tb_put_ExtendsContentIntoTitleBar( IAppWindowTitleBar *i, boolean val )
{
    impl_from_titlebar( i )->extends_content = val ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI tb_get_IsVisible( IAppWindowTitleBar *i, boolean *val )
{
    struct app_titlebar *impl = impl_from_titlebar( i );
    if (!val) return E_INVALIDARG;
    *val = (impl->pref_visibility != AppWindowTitleBarVisibility_AlwaysHidden) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI tb_GetTitleBarOcclusions( IAppWindowTitleBar *i, IVectorView_AppWindowTitleBarOcclusion **res )
{
    struct occ_vv *vv;
    if (!res) return E_INVALIDARG;
    if (!(vv = calloc( 1, sizeof(*vv) ))) return E_OUTOFMEMORY;
    vv->IVectorView_iface.lpVtbl = &occ_vv_vtbl;
    vv->ref = 1;
    *res = &vv->IVectorView_iface;
    return S_OK;
}

static const struct IAppWindowTitleBarVtbl titlebar_vtbl =
{
    tb_QI, tb_AddRef, tb_Release, tb_GetIids, tb_GetName, tb_GetTrust,
    tb_get_BackgroundColor, tb_put_BackgroundColor,
    tb_get_ButtonBackgroundColor, tb_put_ButtonBackgroundColor,
    tb_get_ButtonForegroundColor, tb_put_ButtonForegroundColor,
    tb_get_ButtonHoverBackgroundColor, tb_put_ButtonHoverBackgroundColor,
    tb_get_ButtonHoverForegroundColor, tb_put_ButtonHoverForegroundColor,
    tb_get_ButtonInactiveBackgroundColor, tb_put_ButtonInactiveBackgroundColor,
    tb_get_ButtonInactiveForegroundColor, tb_put_ButtonInactiveForegroundColor,
    tb_get_ButtonPressedBackgroundColor, tb_put_ButtonPressedBackgroundColor,
    tb_get_ButtonPressedForegroundColor, tb_put_ButtonPressedForegroundColor,
    tb_get_ExtendsContentIntoTitleBar, tb_put_ExtendsContentIntoTitleBar,
    tb_get_ForegroundColor, tb_put_ForegroundColor,
    tb_get_InactiveBackgroundColor, tb_put_InactiveBackgroundColor,
    tb_get_InactiveForegroundColor, tb_put_InactiveForegroundColor,
    tb_get_IsVisible, tb_GetTitleBarOcclusions,
};

DEFINE_IINSPECTABLE_( tb_vis, IAppWindowTitleBarVisibility, struct app_titlebar,
                      impl_from_tb_vis, IVisibility_iface, &impl->ITitleBar_iface )

static HRESULT WINAPI tb_vis_GetPreferredVisibility( IAppWindowTitleBarVisibility *i, AppWindowTitleBarVisibility *res )
{
    if (!res) return E_INVALIDARG;
    *res = impl_from_tb_vis( i )->pref_visibility;
    return S_OK;
}

static HRESULT WINAPI tb_vis_SetPreferredVisibility( IAppWindowTitleBarVisibility *i, AppWindowTitleBarVisibility mode )
{
    impl_from_tb_vis( i )->pref_visibility = mode;
    return S_OK;
}

static const struct IAppWindowTitleBarVisibilityVtbl titlebar_vis_vtbl =
{
    tb_vis_QueryInterface, tb_vis_AddRef, tb_vis_Release,
    tb_vis_GetIids, tb_vis_GetRuntimeClassName, tb_vis_GetTrustLevel,
    tb_vis_GetPreferredVisibility, tb_vis_SetPreferredVisibility,
};

/* ============================================================================
 * AppWindowFrame
 * ============================================================================ */

struct app_frame
{
    IAppWindowFrame IFrame_iface;
    IAppWindowFrameStyle IFrameStyle_iface;
    LONG ref;
    AppWindowFrameStyle style;
};

static inline struct app_frame *impl_from_frame( IAppWindowFrame *i ) { return CONTAINING_RECORD( i, struct app_frame, IFrame_iface ); }
static HRESULT WINAPI frm_QI( IAppWindowFrame *i, REFIID iid, void **out )
{
    struct app_frame *impl = impl_from_frame( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppWindowFrame ))
    {
        *out = &impl->IFrame_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAppWindowFrameStyle ))
    {
        *out = &impl->IFrameStyle_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI frm_AddRef( IAppWindowFrame *i ) { return InterlockedIncrement( &impl_from_frame( i )->ref ); }
static ULONG WINAPI frm_Release( IAppWindowFrame *i )
{
    struct app_frame *impl = impl_from_frame( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI frm_GetIids( IAppWindowFrame *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindowFrame;
    arr[1] = IID_IAppWindowFrameStyle;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI frm_GetName( IAppWindowFrame *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindowFrame,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindowFrame ), n );
}
static HRESULT WINAPI frm_GetTrust( IAppWindowFrame *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI frm_get_DragRegionVisuals( IAppWindowFrame *i, IVector_IVisualElement **val )
{
    if (!val) return E_INVALIDARG;
    *val = NULL;
    return S_OK;
}
static const struct IAppWindowFrameVtbl frame_vtbl =
{
    frm_QI, frm_AddRef, frm_Release, frm_GetIids, frm_GetName, frm_GetTrust,
    frm_get_DragRegionVisuals,
};

DEFINE_IINSPECTABLE_( frm_style, IAppWindowFrameStyle, struct app_frame,
                      impl_from_frm_style, IFrameStyle_iface, &impl->IFrame_iface )

static HRESULT WINAPI frm_style_GetFrameStyle( IAppWindowFrameStyle *i, AppWindowFrameStyle *res )
{
    if (!res) return E_INVALIDARG;
    *res = impl_from_frm_style( i )->style;
    return S_OK;
}
static HRESULT WINAPI frm_style_SetFrameStyle( IAppWindowFrameStyle *i, AppWindowFrameStyle style )
{
    impl_from_frm_style( i )->style = style;
    return S_OK;
}
static const struct IAppWindowFrameStyleVtbl frame_style_vtbl =
{
    frm_style_QueryInterface, frm_style_AddRef, frm_style_Release,
    frm_style_GetIids, frm_style_GetRuntimeClassName, frm_style_GetTrustLevel,
    frm_style_GetFrameStyle, frm_style_SetFrameStyle,
};

/* ============================================================================
 * AppWindowPresenter
 * ============================================================================ */

struct app_presenter
{
    IAppWindowPresenter IPresenter_iface;
    LONG ref;
    IAppWindowPresentationConfiguration *config;
};

static inline struct app_presenter *impl_from_presenter( IAppWindowPresenter *i ) { return CONTAINING_RECORD( i, struct app_presenter, IPresenter_iface ); }
static HRESULT WINAPI pr_QI( IAppWindowPresenter *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppWindowPresenter ))
    {
        *out = i; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI pr_AddRef( IAppWindowPresenter *i ) { return InterlockedIncrement( &impl_from_presenter( i )->ref ); }
static ULONG WINAPI pr_Release( IAppWindowPresenter *i )
{
    struct app_presenter *impl = impl_from_presenter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->config) IAppWindowPresentationConfiguration_Release( impl->config );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI pr_GetIids( IAppWindowPresenter *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindowPresenter;
    *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI pr_GetName( IAppWindowPresenter *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindowPresenter,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindowPresenter ), n );
}
static HRESULT WINAPI pr_GetTrust( IAppWindowPresenter *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI pr_GetConfiguration( IAppWindowPresenter *i, IAppWindowPresentationConfiguration **res )
{
    struct app_presenter *impl = impl_from_presenter( i );
    if (!res) return E_INVALIDARG;
    *res = impl->config;
    if (*res) IAppWindowPresentationConfiguration_AddRef( *res );
    return S_OK;
}

static HRESULT WINAPI pr_IsPresentationSupported( IAppWindowPresenter *i, AppWindowPresentationKind kind, boolean *res )
{
    if (!res) return E_INVALIDARG;
    *res = (kind == AppWindowPresentationKind_Default ||
            kind == AppWindowPresentationKind_CompactOverlay ||
            kind == AppWindowPresentationKind_FullScreen) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI pr_RequestPresentation( IAppWindowPresenter *i, IAppWindowPresentationConfiguration *cfg, boolean *res )
{
    struct app_presenter *impl = impl_from_presenter( i );
    if (!cfg || !res) return E_INVALIDARG;
    IAppWindowPresentationConfiguration_AddRef( cfg );
    if (impl->config) IAppWindowPresentationConfiguration_Release( impl->config );
    impl->config = cfg;
    *res = TRUE;
    return S_OK;
}

static HRESULT WINAPI pr_RequestPresentationByKind( IAppWindowPresenter *i, AppWindowPresentationKind kind, boolean *res )
{
    struct app_presenter *impl = impl_from_presenter( i );
    IAppWindowPresentationConfiguration *cfg = NULL;
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    hr = presentation_config_create( kind, &cfg );
    if (FAILED(hr)) return hr;
    if (impl->config) IAppWindowPresentationConfiguration_Release( impl->config );
    impl->config = cfg;
    *res = TRUE;
    return S_OK;
}

static const struct IAppWindowPresenterVtbl presenter_vtbl =
{
    pr_QI, pr_AddRef, pr_Release, pr_GetIids, pr_GetName, pr_GetTrust,
    pr_GetConfiguration, pr_IsPresentationSupported,
    pr_RequestPresentation, pr_RequestPresentationByKind,
};

/* ============================================================================
 * AppWindowPlacement
 * ============================================================================ */

struct app_placement
{
    IAppWindowPlacement IPlacement_iface;
    LONG ref;
    IDisplayRegion *region;
    Point offset;
    Size size;
};

static inline struct app_placement *impl_from_placement( IAppWindowPlacement *i ) { return CONTAINING_RECORD( i, struct app_placement, IPlacement_iface ); }
static HRESULT WINAPI pl_QI( IAppWindowPlacement *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppWindowPlacement ))
    {
        *out = i; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI pl_AddRef( IAppWindowPlacement *i ) { return InterlockedIncrement( &impl_from_placement( i )->ref ); }
static ULONG WINAPI pl_Release( IAppWindowPlacement *i )
{
    struct app_placement *impl = impl_from_placement( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->region) IDisplayRegion_Release( impl->region );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI pl_GetIids( IAppWindowPlacement *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindowPlacement;
    *c = 1; *id = arr; return S_OK;
}
static HRESULT WINAPI pl_GetName( IAppWindowPlacement *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindowPlacement,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindowPlacement ), n );
}
static HRESULT WINAPI pl_GetTrust( IAppWindowPlacement *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pl_get_DisplayRegion( IAppWindowPlacement *i, IDisplayRegion **val )
{
    struct app_placement *impl = impl_from_placement( i );
    if (!val) return E_INVALIDARG;
    *val = impl->region;
    if (*val) IDisplayRegion_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI pl_get_Offset( IAppWindowPlacement *i, Point *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_placement( i )->offset;
    return S_OK;
}
static HRESULT WINAPI pl_get_Size( IAppWindowPlacement *i, Size *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_placement( i )->size;
    return S_OK;
}
static const struct IAppWindowPlacementVtbl placement_vtbl =
{
    pl_QI, pl_AddRef, pl_Release, pl_GetIids, pl_GetName, pl_GetTrust,
    pl_get_DisplayRegion, pl_get_Offset, pl_get_Size,
};

/* ============================================================================
 * Completed Async Helpers (IAsyncAction, IAsyncOperation<boolean>, IAsyncOperation<AppWindow*>)
 * ============================================================================ */

struct completed_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IAsyncActionCompletedHandler *handler;
};

static inline struct completed_action *impl_from_ca( IAsyncAction *i ) { return CONTAINING_RECORD( i, struct completed_action, IAsyncAction_iface ); }
static HRESULT WINAPI ca_QI( IAsyncAction *i, REFIID iid, void **out )
{
    struct completed_action *impl = impl_from_ca( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI ca_AddRef( IAsyncAction *i ) { return InterlockedIncrement( &impl_from_ca( i )->ref ); }
static ULONG WINAPI ca_Release( IAsyncAction *i )
{
    struct completed_action *impl = impl_from_ca( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler ); free( impl ); }
    return ref;
}
static HRESULT WINAPI ca_GetIids( IAsyncAction *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ca_GetName( IAsyncAction *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI ca_GetTrust( IAsyncAction *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ca_put_Completed( IAsyncAction *i, IAsyncActionCompletedHandler *h )
{
    struct completed_action *impl = impl_from_ca( i );
    if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
    impl->handler = h;
    if (h)
    {
        IAsyncActionCompletedHandler_AddRef( h );
        IAsyncActionCompletedHandler_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI ca_get_Completed( IAsyncAction *i, IAsyncActionCompletedHandler **h )
{
    struct completed_action *impl = impl_from_ca( i );
    if (!h) return E_INVALIDARG;
    *h = impl->handler;
    if (*h) IAsyncActionCompletedHandler_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI ca_GetResults( IAsyncAction *i ) { return S_OK; }
static const struct IAsyncActionVtbl ca_vtbl = { ca_QI, ca_AddRef, ca_Release, ca_GetIids, ca_GetName, ca_GetTrust, ca_put_Completed, ca_get_Completed, ca_GetResults };

DEFINE_IINSPECTABLE_( ca_info, IAsyncInfo, struct completed_action, impl_from_ca_info, IAsyncInfo_iface, &impl->IAsyncAction_iface )
static HRESULT WINAPI ca_info_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_ca_info( i )->id; return S_OK; }
static HRESULT WINAPI ca_info_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI ca_info_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI ca_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI ca_info_Close( IAsyncInfo *i ) { return S_OK; }
static const struct IAsyncInfoVtbl ca_info_vtbl =
{
    ca_info_QueryInterface, ca_info_AddRef, ca_info_Release, ca_info_GetIids, ca_info_GetRuntimeClassName, ca_info_GetTrustLevel,
    ca_info_Id, ca_info_Status, ca_info_ErrorCode, ca_info_Cancel, ca_info_Close,
};

struct completed_bool_op
{
    IAsyncOperation_boolean IOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    boolean result;
    IAsyncOperationCompletedHandler_boolean *handler;
};

static inline struct completed_bool_op *impl_from_cbo( IAsyncOperation_boolean *i ) { return CONTAINING_RECORD( i, struct completed_bool_op, IOp_iface ); }
static HRESULT WINAPI cbo_QI( IAsyncOperation_boolean *i, REFIID iid, void **out )
{
    struct completed_bool_op *impl = impl_from_cbo( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_boolean ))
    {
        *out = &impl->IOp_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI cbo_AddRef( IAsyncOperation_boolean *i ) { return InterlockedIncrement( &impl_from_cbo( i )->ref ); }
static ULONG WINAPI cbo_Release( IAsyncOperation_boolean *i )
{
    struct completed_bool_op *impl = impl_from_cbo( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release( impl->handler ); free( impl ); }
    return ref;
}
static HRESULT WINAPI cbo_GetIids( IAsyncOperation_boolean *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cbo_GetName( IAsyncOperation_boolean *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI cbo_GetTrust( IAsyncOperation_boolean *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cbo_put_Completed( IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean *h )
{
    struct completed_bool_op *impl = impl_from_cbo( i );
    if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release( impl->handler );
    impl->handler = h;
    if (h)
    {
        IAsyncOperationCompletedHandler_boolean_AddRef( h );
        IAsyncOperationCompletedHandler_boolean_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI cbo_get_Completed( IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean **h )
{
    struct completed_bool_op *impl = impl_from_cbo( i );
    if (!h) return E_INVALIDARG;
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_boolean_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI cbo_GetResults( IAsyncOperation_boolean *i, boolean *res )
{
    if (!res) return E_INVALIDARG;
    *res = impl_from_cbo( i )->result;
    return S_OK;
}
static const struct IAsyncOperation_booleanVtbl cbo_vtbl = { cbo_QI, cbo_AddRef, cbo_Release, cbo_GetIids, cbo_GetName, cbo_GetTrust, cbo_put_Completed, cbo_get_Completed, cbo_GetResults };

DEFINE_IINSPECTABLE_( cbo_info, IAsyncInfo, struct completed_bool_op, impl_from_cbo_info, IAsyncInfo_iface, &impl->IOp_iface )
static HRESULT WINAPI cbo_info_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_cbo_info( i )->id; return S_OK; }
static HRESULT WINAPI cbo_info_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI cbo_info_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI cbo_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI cbo_info_Close( IAsyncInfo *i ) { return S_OK; }
static const struct IAsyncInfoVtbl cbo_info_vtbl =
{
    cbo_info_QueryInterface, cbo_info_AddRef, cbo_info_Release, cbo_info_GetIids, cbo_info_GetRuntimeClassName, cbo_info_GetTrustLevel,
    cbo_info_Id, cbo_info_Status, cbo_info_ErrorCode, cbo_info_Cancel, cbo_info_Close,
};

struct completed_appwin_op
{
    IAsyncOperation_AppWindow IOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IAppWindow *result;
    IAsyncOperationCompletedHandler_AppWindow *handler;
};

static inline struct completed_appwin_op *impl_from_cao( IAsyncOperation_AppWindow *i ) { return CONTAINING_RECORD( i, struct completed_appwin_op, IOp_iface ); }
static HRESULT WINAPI cao_QI( IAsyncOperation_AppWindow *i, REFIID iid, void **out )
{
    struct completed_appwin_op *impl = impl_from_cao( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_AppWindow ))
    {
        *out = &impl->IOp_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI cao_AddRef( IAsyncOperation_AppWindow *i ) { return InterlockedIncrement( &impl_from_cao( i )->ref ); }
static ULONG WINAPI cao_Release( IAsyncOperation_AppWindow *i )
{
    struct completed_appwin_op *impl = impl_from_cao( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IAppWindow_Release( impl->result );
        if (impl->handler) IAsyncOperationCompletedHandler_AppWindow_Release( impl->handler );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI cao_GetIids( IAsyncOperation_AppWindow *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cao_GetName( IAsyncOperation_AppWindow *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI cao_GetTrust( IAsyncOperation_AppWindow *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cao_put_Completed( IAsyncOperation_AppWindow *i, IAsyncOperationCompletedHandler_AppWindow *h )
{
    struct completed_appwin_op *impl = impl_from_cao( i );
    if (impl->handler) IAsyncOperationCompletedHandler_AppWindow_Release( impl->handler );
    impl->handler = h;
    if (h)
    {
        IAsyncOperationCompletedHandler_AppWindow_AddRef( h );
        IAsyncOperationCompletedHandler_AppWindow_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI cao_get_Completed( IAsyncOperation_AppWindow *i, IAsyncOperationCompletedHandler_AppWindow **h )
{
    struct completed_appwin_op *impl = impl_from_cao( i );
    if (!h) return E_INVALIDARG;
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_AppWindow_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI cao_GetResults( IAsyncOperation_AppWindow *i, IAppWindow **res )
{
    struct completed_appwin_op *impl = impl_from_cao( i );
    if (!res) return E_INVALIDARG;
    *res = impl->result;
    if (*res) IAppWindow_AddRef( *res );
    return S_OK;
}
static const struct IAsyncOperation_AppWindowVtbl cao_vtbl = { cao_QI, cao_AddRef, cao_Release, cao_GetIids, cao_GetName, cao_GetTrust, cao_put_Completed, cao_get_Completed, cao_GetResults };

DEFINE_IINSPECTABLE_( cao_info, IAsyncInfo, struct completed_appwin_op, impl_from_cao_info, IAsyncInfo_iface, &impl->IOp_iface )
static HRESULT WINAPI cao_info_Id( IAsyncInfo *i, UINT32 *id ) { *id = impl_from_cao_info( i )->id; return S_OK; }
static HRESULT WINAPI cao_info_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI cao_info_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI cao_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI cao_info_Close( IAsyncInfo *i ) { return S_OK; }
static const struct IAsyncInfoVtbl cao_info_vtbl =
{
    cao_info_QueryInterface, cao_info_AddRef, cao_info_Release, cao_info_GetIids, cao_info_GetRuntimeClassName, cao_info_GetTrustLevel,
    cao_info_Id, cao_info_Status, cao_info_ErrorCode, cao_info_Cancel, cao_info_Close,
};

/* ============================================================================
 * AppWindow
 * ============================================================================ */

struct app_window
{
    IAppWindow IAppWindow_iface;
    LONG ref;
    boolean is_visible;
    HSTRING persisted_state_id;
    HSTRING title;
    Point offset;
    Size size;
    IAppWindowPresenter *presenter;
    IAppWindowTitleBar *titlebar;
    IAppWindowFrame *frame;
    IWindowingEnvironment *env;
    INT64 next_token;
};

static inline struct app_window *impl_from_IAppWindow( IAppWindow *i ) { return CONTAINING_RECORD( i, struct app_window, IAppWindow_iface ); }

static HRESULT WINAPI aw_QI( IAppWindow *i, REFIID iid, void **out )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppWindow ))
    {
        *out = &impl->IAppWindow_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI aw_AddRef( IAppWindow *i ) { return InterlockedIncrement( &impl_from_IAppWindow( i )->ref ); }

static ULONG WINAPI aw_Release( IAppWindow *i )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->persisted_state_id );
        WindowsDeleteString( impl->title );
        if (impl->presenter) IAppWindowPresenter_Release( impl->presenter );
        if (impl->titlebar) IAppWindowTitleBar_Release( impl->titlebar );
        if (impl->frame) IAppWindowFrame_Release( impl->frame );
        if (impl->env) IWindowingEnvironment_Release( impl->env );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI aw_GetIids( IAppWindow *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindow;
    *c = 1; *id = arr; return S_OK;
}

static HRESULT WINAPI aw_GetName( IAppWindow *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindow,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindow ), n );
}

static HRESULT WINAPI aw_GetTrust( IAppWindow *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI aw_get_Content( IAppWindow *i, IUIContentRoot **val ) { if (!val) return E_INVALIDARG; *val = NULL; return S_OK; }
static HRESULT WINAPI aw_get_DispatcherQueue( IAppWindow *i, IDispatcherQueue **val ) { if (!val) return E_INVALIDARG; *val = NULL; return S_OK; }

static HRESULT WINAPI aw_get_Frame( IAppWindow *i, IAppWindowFrame **val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    if (!val) return E_INVALIDARG;
    *val = impl->frame;
    if (*val) IAppWindowFrame_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI aw_get_IsVisible( IAppWindow *i, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_IAppWindow( i )->is_visible;
    return S_OK;
}

static HRESULT WINAPI aw_get_PersistedStateId( IAppWindow *i, HSTRING *val )
{
    if (!val) return E_INVALIDARG;
    return WindowsDuplicateString( impl_from_IAppWindow( i )->persisted_state_id, val );
}

static HRESULT WINAPI aw_put_PersistedStateId( IAppWindow *i, HSTRING val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( val, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( impl->persisted_state_id );
    impl->persisted_state_id = dup;
    return S_OK;
}

static HRESULT WINAPI aw_get_Presenter( IAppWindow *i, IAppWindowPresenter **val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    if (!val) return E_INVALIDARG;
    *val = impl->presenter;
    if (*val) IAppWindowPresenter_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI aw_get_Title( IAppWindow *i, HSTRING *val )
{
    if (!val) return E_INVALIDARG;
    return WindowsDuplicateString( impl_from_IAppWindow( i )->title, val );
}

static HRESULT WINAPI aw_put_Title( IAppWindow *i, HSTRING val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    HSTRING dup = NULL;
    HRESULT hr = WindowsDuplicateString( val, &dup );
    if (FAILED(hr)) return hr;
    WindowsDeleteString( impl->title );
    impl->title = dup;
    return S_OK;
}

static HRESULT WINAPI aw_get_TitleBar( IAppWindow *i, IAppWindowTitleBar **val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    if (!val) return E_INVALIDARG;
    *val = impl->titlebar;
    if (*val) IAppWindowTitleBar_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI aw_get_UIContext( IAppWindow *i, IUIContext **val ) { if (!val) return E_INVALIDARG; *val = NULL; return S_OK; }

static HRESULT WINAPI aw_get_WindowingEnvironment( IAppWindow *i, IWindowingEnvironment **val )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    if (!val) return E_INVALIDARG;
    *val = impl->env;
    if (*val) IWindowingEnvironment_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI aw_CloseAsync( IAppWindow *i, IAsyncAction **op )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    struct completed_action *act;
    if (!op) return E_INVALIDARG;
    impl->is_visible = FALSE;
    if (!(act = calloc( 1, sizeof(*act) ))) return E_OUTOFMEMORY;
    act->IAsyncAction_iface.lpVtbl = &ca_vtbl;
    act->IAsyncInfo_iface.lpVtbl = &ca_info_vtbl;
    act->ref = 1;
    act->id = (UINT32)InterlockedIncrement( &g_wm_async_id );
    *op = &act->IAsyncAction_iface;
    return S_OK;
}

static HRESULT WINAPI aw_GetPlacement( IAppWindow *i, IAppWindowPlacement **res )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    struct app_placement *pl;
    if (!res) return E_INVALIDARG;
    if (!(pl = calloc( 1, sizeof(*pl) ))) return E_OUTOFMEMORY;
    pl->IPlacement_iface.lpVtbl = &placement_vtbl;
    pl->ref = 1;
    display_region_create_primary( impl->env, &pl->region );
    pl->offset = impl->offset;
    pl->size = impl->size;
    *res = &pl->IPlacement_iface;
    return S_OK;
}

static HRESULT WINAPI aw_GetDisplayRegions( IAppWindow *i, IVectorView_DisplayRegion **res )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    return windowing_env_get_display_regions( impl->env, res );
}

static HRESULT WINAPI aw_RequestMoveToDisplayRegion( IAppWindow *i, IDisplayRegion *dr ) { return S_OK; }
static HRESULT WINAPI aw_RequestMoveAdjacentToCurrentView( IAppWindow *i ) { return S_OK; }
static HRESULT WINAPI aw_RequestMoveAdjacentToWindow( IAppWindow *i, IAppWindow *anchor ) { return S_OK; }
static HRESULT WINAPI aw_RequestMoveRelativeToWindowContent( IAppWindow *i, IAppWindow *anchor, Point pt ) { impl_from_IAppWindow( i )->offset = pt; return S_OK; }
static HRESULT WINAPI aw_RequestMoveRelativeToCurrentViewContent( IAppWindow *i, Point pt ) { impl_from_IAppWindow( i )->offset = pt; return S_OK; }
static HRESULT WINAPI aw_RequestMoveRelativeToDisplayRegion( IAppWindow *i, IDisplayRegion *dr, Point pt ) { impl_from_IAppWindow( i )->offset = pt; return S_OK; }
static HRESULT WINAPI aw_RequestSize( IAppWindow *i, Size sz ) { impl_from_IAppWindow( i )->size = sz; return S_OK; }

static HRESULT WINAPI aw_TryShowAsync( IAppWindow *i, IAsyncOperation_boolean **op )
{
    struct app_window *impl = impl_from_IAppWindow( i );
    struct completed_bool_op *bop;
    if (!op) return E_INVALIDARG;
    impl->is_visible = TRUE;
    if (!(bop = calloc( 1, sizeof(*bop) ))) return E_OUTOFMEMORY;
    bop->IOp_iface.lpVtbl = &cbo_vtbl;
    bop->IAsyncInfo_iface.lpVtbl = &cbo_info_vtbl;
    bop->ref = 1;
    bop->id = (UINT32)InterlockedIncrement( &g_wm_async_id );
    bop->result = TRUE;
    *op = &bop->IOp_iface;
    return S_OK;
}

static HRESULT WINAPI aw_add_Changed( IAppWindow *i, ITypedEventHandler_AppWindow_AppWindowChangedEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_IAppWindow( i )->next_token );
    return S_OK;
}
static HRESULT WINAPI aw_remove_Changed( IAppWindow *i, EventRegistrationToken tok ) { return S_OK; }

static HRESULT WINAPI aw_add_Closed( IAppWindow *i, ITypedEventHandler_AppWindow_AppWindowClosedEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_IAppWindow( i )->next_token );
    return S_OK;
}
static HRESULT WINAPI aw_remove_Closed( IAppWindow *i, EventRegistrationToken tok ) { return S_OK; }

static HRESULT WINAPI aw_add_CloseRequested( IAppWindow *i, ITypedEventHandler_AppWindow_AppWindowCloseRequestedEventArgs *h, EventRegistrationToken *tok )
{
    if (!h || !tok) return E_INVALIDARG;
    tok->value = InterlockedIncrement64( &impl_from_IAppWindow( i )->next_token );
    return S_OK;
}
static HRESULT WINAPI aw_remove_CloseRequested( IAppWindow *i, EventRegistrationToken tok ) { return S_OK; }

static const struct IAppWindowVtbl app_window_vtbl =
{
    aw_QI, aw_AddRef, aw_Release, aw_GetIids, aw_GetName, aw_GetTrust,
    aw_get_Content, aw_get_DispatcherQueue, aw_get_Frame, aw_get_IsVisible,
    aw_get_PersistedStateId, aw_put_PersistedStateId,
    aw_get_Presenter, aw_get_Title, aw_put_Title,
    aw_get_TitleBar, aw_get_UIContext, aw_get_WindowingEnvironment,
    aw_CloseAsync, aw_GetPlacement, aw_GetDisplayRegions,
    aw_RequestMoveToDisplayRegion, aw_RequestMoveAdjacentToCurrentView,
    aw_RequestMoveAdjacentToWindow, aw_RequestMoveRelativeToWindowContent,
    aw_RequestMoveRelativeToCurrentViewContent, aw_RequestMoveRelativeToDisplayRegion,
    aw_RequestSize, aw_TryShowAsync,
    aw_add_Changed, aw_remove_Changed,
    aw_add_Closed, aw_remove_Closed,
    aw_add_CloseRequested, aw_remove_CloseRequested,
};

static HRESULT app_window_create( IAppWindow **out )
{
    struct app_window *impl;
    struct app_presenter *pr;
    struct app_titlebar *tb;
    struct app_frame *frm;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAppWindow_iface.lpVtbl = &app_window_vtbl;
    impl->ref = 1;
    impl->size.Width = 800.0f;
    impl->size.Height = 600.0f;

    if (!(pr = calloc( 1, sizeof(*pr) ))) goto oom;
    pr->IPresenter_iface.lpVtbl = &presenter_vtbl;
    pr->ref = 1;
    if (FAILED(hr = presentation_config_create( AppWindowPresentationKind_Default, &pr->config )))
    {
        free( pr );
        goto fail;
    }
    impl->presenter = &pr->IPresenter_iface;

    if (!(tb = calloc( 1, sizeof(*tb) ))) goto oom;
    tb->ITitleBar_iface.lpVtbl = &titlebar_vtbl;
    tb->IVisibility_iface.lpVtbl = &titlebar_vis_vtbl;
    tb->ref = 1;
    impl->titlebar = &tb->ITitleBar_iface;

    if (!(frm = calloc( 1, sizeof(*frm) ))) goto oom;
    frm->IFrame_iface.lpVtbl = &frame_vtbl;
    frm->IFrameStyle_iface.lpVtbl = &frame_style_vtbl;
    frm->ref = 1;
    impl->frame = &frm->IFrame_iface;

    if (FAILED(hr = windowing_env_create_default( &impl->env ))) goto fail;

    *out = &impl->IAppWindow_iface;
    return S_OK;

oom:
    hr = E_OUTOFMEMORY;
fail:
    IAppWindow_Release( &impl->IAppWindow_iface );
    return hr;
}

/* AppWindow Statics Factory */
struct aw_statics
{
    IActivationFactory IActivationFactory_iface;
    IAppWindowStatics IStatics_iface;
    LONG ref;
};

static inline struct aw_statics *impl_from_aw_factory( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct aw_statics, IActivationFactory_iface ); }
static HRESULT WINAPI awf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct aw_statics *impl = impl_from_aw_factory( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAppWindowStatics ))
    {
        *out = &impl->IStatics_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI awf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_aw_factory( i )->ref ); }
static ULONG WINAPI awf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_aw_factory( i )->ref ); }
static HRESULT WINAPI awf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IAppWindowStatics;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI awf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_AppWindow,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_AppWindow ), n );
}
static HRESULT WINAPI awf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI awf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl aw_factory_vtbl = { awf_QI, awf_AddRef, awf_Release, awf_GetIids, awf_GetName, awf_GetTrust, awf_Activate };

DEFINE_IINSPECTABLE_( aws, IAppWindowStatics, struct aw_statics, impl_from_aws, IStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI aws_TryCreateAsync( IAppWindowStatics *i, IAsyncOperation_AppWindow **op )
{
    struct completed_appwin_op *cao;
    IAppWindow *aw = NULL;
    HRESULT hr;

    if (!op) return E_INVALIDARG;
    *op = NULL;

    if (FAILED(hr = app_window_create( &aw ))) return hr;
    if (!(cao = calloc( 1, sizeof(*cao) ))) { IAppWindow_Release( aw ); return E_OUTOFMEMORY; }
    cao->IOp_iface.lpVtbl = &cao_vtbl;
    cao->IAsyncInfo_iface.lpVtbl = &cao_info_vtbl;
    cao->ref = 1;
    cao->id = (UINT32)InterlockedIncrement( &g_wm_async_id );
    cao->result = aw;
    *op = &cao->IOp_iface;
    return S_OK;
}

static HRESULT WINAPI aws_ClearAllPersistedState( IAppWindowStatics *i ) { return S_OK; }
static HRESULT WINAPI aws_ClearPersistedState( IAppWindowStatics *i, HSTRING key ) { return S_OK; }

static const struct IAppWindowStaticsVtbl aw_statics_vtbl =
{
    aws_QueryInterface, aws_AddRef, aws_Release, aws_GetIids, aws_GetRuntimeClassName, aws_GetTrustLevel,
    aws_TryCreateAsync, aws_ClearAllPersistedState, aws_ClearPersistedState,
};

static struct aw_statics aw_statics_impl = { {&aw_factory_vtbl}, {&aw_statics_vtbl}, 1 };

/* ============================================================================
 * Preview.WindowManagementPreview
 * ============================================================================ */

struct wmp_statics
{
    IActivationFactory IActivationFactory_iface;
    IWindowManagementPreviewStatics IStatics_iface;
    LONG ref;
};

static inline struct wmp_statics *impl_from_wmp_factory( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct wmp_statics, IActivationFactory_iface ); }
static HRESULT WINAPI wmpf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct wmp_statics *impl = impl_from_wmp_factory( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWindowManagementPreviewStatics ))
    {
        *out = &impl->IStatics_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI wmpf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_wmp_factory( i )->ref ); }
static ULONG WINAPI wmpf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_wmp_factory( i )->ref ); }
static HRESULT WINAPI wmpf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IWindowManagementPreviewStatics;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI wmpf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_Preview_WindowManagementPreview,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_Preview_WindowManagementPreview ), n );
}
static HRESULT WINAPI wmpf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wmpf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl wmp_factory_vtbl = { wmpf_QI, wmpf_AddRef, wmpf_Release, wmpf_GetIids, wmpf_GetName, wmpf_GetTrust, wmpf_Activate };

DEFINE_IINSPECTABLE_( wmps, IWindowManagementPreviewStatics, struct wmp_statics, impl_from_wmps, IStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI wmps_SetPreferredMinSize( IWindowManagementPreviewStatics *i, IAppWindow *window, Size min_size )
{
    TRACE( "window %p, min_size (%f, %f).\n", window, min_size.Width, min_size.Height );
    return S_OK;
}

static const struct IWindowManagementPreviewStaticsVtbl wmp_statics_vtbl =
{
    wmps_QueryInterface, wmps_AddRef, wmps_Release, wmps_GetIids, wmps_GetRuntimeClassName, wmps_GetTrustLevel,
    wmps_SetPreferredMinSize,
};

static struct wmp_statics wmp_statics_impl = { {&wmp_factory_vtbl}, {&wmp_statics_vtbl}, 1 };

IActivationFactory *app_window_factory = &aw_statics_impl.IActivationFactory_iface;
IActivationFactory *wm_preview_factory = &wmp_statics_impl.IActivationFactory_iface;
