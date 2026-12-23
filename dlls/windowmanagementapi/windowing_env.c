/* WinRT WindowingEnvironment, DisplayRegion & WindowServices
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

/* ============================================================================
 * DisplayRegion
 * ============================================================================ */

struct display_region
{
    IDisplayRegion IDisplayRegion_iface;
    LONG ref;
    HSTRING device_id;
    Point work_offset;
    Size work_size;
    IWindowingEnvironment *env;
    INT64 next_token;
};

static inline struct display_region *impl_from_IDisplayRegion( IDisplayRegion *iface )
{
    return CONTAINING_RECORD( iface, struct display_region, IDisplayRegion_iface );
}

static HRESULT WINAPI dr_QueryInterface( IDisplayRegion *iface, REFIID iid, void **out )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IDisplayRegion ))
    {
        *out = &impl->IDisplayRegion_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI dr_AddRef( IDisplayRegion *iface ) { return InterlockedIncrement( &impl_from_IDisplayRegion( iface )->ref ); }

static ULONG WINAPI dr_Release( IDisplayRegion *iface )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->device_id );
        if (impl->env) IWindowingEnvironment_Release( impl->env );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dr_GetIids( IDisplayRegion *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IDisplayRegion;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI dr_GetRuntimeClassName( IDisplayRegion *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_DisplayRegion,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_DisplayRegion ), name );
}

static HRESULT WINAPI dr_GetTrustLevel( IDisplayRegion *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dr_get_DisplayMonitorDeviceId( IDisplayRegion *iface, HSTRING *value )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString( impl->device_id, value );
}

static HRESULT WINAPI dr_get_IsVisible( IDisplayRegion *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI dr_get_WorkAreaOffset( IDisplayRegion *iface, Point *value )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->work_offset;
    return S_OK;
}

static HRESULT WINAPI dr_get_WorkAreaSize( IDisplayRegion *iface, Size *value )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->work_size;
    return S_OK;
}

static HRESULT WINAPI dr_get_WindowingEnvironment( IDisplayRegion *iface, IWindowingEnvironment **value )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->env;
    if (*value) IWindowingEnvironment_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI dr_add_Changed( IDisplayRegion *iface,
    ITypedEventHandler_DisplayRegion_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_region *impl = impl_from_IDisplayRegion( iface );
    if (!handler || !token) return E_INVALIDARG;
    token->value = InterlockedIncrement64( &impl->next_token );
    return S_OK;
}

static HRESULT WINAPI dr_remove_Changed( IDisplayRegion *iface, EventRegistrationToken token )
{
    return S_OK;
}

static const struct IDisplayRegionVtbl display_region_vtbl =
{
    dr_QueryInterface, dr_AddRef, dr_Release,
    dr_GetIids, dr_GetRuntimeClassName, dr_GetTrustLevel,
    dr_get_DisplayMonitorDeviceId, dr_get_IsVisible,
    dr_get_WorkAreaOffset, dr_get_WorkAreaSize,
    dr_get_WindowingEnvironment, dr_add_Changed, dr_remove_Changed,
};

static HRESULT display_region_create( const WCHAR *dev_id, const RECT *work,
                                      IWindowingEnvironment *env, IDisplayRegion **out )
{
    struct display_region *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDisplayRegion_iface.lpVtbl = &display_region_vtbl;
    impl->ref = 1;
    WindowsCreateString( dev_id ? dev_id : L"\\\\.\\DISPLAY1",
                         dev_id ? wcslen( dev_id ) : 12, &impl->device_id );
    impl->work_offset.X = (FLOAT)work->left;
    impl->work_offset.Y = (FLOAT)work->top;
    impl->work_size.Width = (FLOAT)(work->right - work->left);
    impl->work_size.Height = (FLOAT)(work->bottom - work->top);
    if (impl->work_size.Width <= 0) impl->work_size.Width = 1920.0f;
    if (impl->work_size.Height <= 0) impl->work_size.Height = 1080.0f;
    impl->env = env;
    if (env) IWindowingEnvironment_AddRef( env );
    *out = &impl->IDisplayRegion_iface;
    return S_OK;
}

/* ============================================================================
 * IVectorView<DisplayRegion*>
 * ============================================================================ */

struct dr_iter
{
    IIterator_DisplayRegion IIterator_iface;
    LONG ref;
    IDisplayRegion **items;
    UINT32 count;
    UINT32 index;
};

static inline struct dr_iter *impl_from_dr_iter( IIterator_DisplayRegion *iface )
{
    return CONTAINING_RECORD( iface, struct dr_iter, IIterator_iface );
}

static HRESULT WINAPI dri_QI( IIterator_DisplayRegion *iface, REFIID iid, void **out )
{
    struct dr_iter *impl = impl_from_dr_iter( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_DisplayRegion ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI dri_AddRef( IIterator_DisplayRegion *i ) { return InterlockedIncrement( &impl_from_dr_iter( i )->ref ); }

static ULONG WINAPI dri_Release( IIterator_DisplayRegion *i )
{
    struct dr_iter *impl = impl_from_dr_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++)
            if (impl->items[k]) IDisplayRegion_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dri_GetIids( IIterator_DisplayRegion *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dri_GetName( IIterator_DisplayRegion *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI dri_GetTrust( IIterator_DisplayRegion *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI dri_Current( IIterator_DisplayRegion *i, IDisplayRegion **val )
{
    struct dr_iter *impl = impl_from_dr_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[impl->index];
    IDisplayRegion_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI dri_HasCurrent( IIterator_DisplayRegion *i, boolean *val )
{
    struct dr_iter *impl = impl_from_dr_iter( i );
    if (!val) return E_INVALIDARG;
    *val = (impl->index < impl->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI dri_MoveNext( IIterator_DisplayRegion *i, boolean *val )
{
    struct dr_iter *impl = impl_from_dr_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *val = (impl->index < impl->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI dri_GetMany( IIterator_DisplayRegion *i, UINT32 cap, IDisplayRegion **items, UINT32 *actual )
{
    struct dr_iter *impl = impl_from_dr_iter( i );
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IDisplayRegion_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IIterator_DisplayRegionVtbl dr_iter_vtbl =
{
    dri_QI, dri_AddRef, dri_Release, dri_GetIids, dri_GetName, dri_GetTrust,
    dri_Current, dri_HasCurrent, dri_MoveNext, dri_GetMany,
};

struct dr_vv
{
    IVectorView_DisplayRegion IVectorView_iface;
    IIterable_DisplayRegion IIterable_iface;
    LONG ref;
    IDisplayRegion **items;
    UINT32 count;
};

static inline struct dr_vv *impl_from_dr_vv( IVectorView_DisplayRegion *iface )
{
    return CONTAINING_RECORD( iface, struct dr_vv, IVectorView_iface );
}

static HRESULT WINAPI drvv_QI( IVectorView_DisplayRegion *iface, REFIID iid, void **out )
{
    struct dr_vv *impl = impl_from_dr_vv( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_DisplayRegion ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_DisplayRegion ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI drvv_AddRef( IVectorView_DisplayRegion *i ) { return InterlockedIncrement( &impl_from_dr_vv( i )->ref ); }

static ULONG WINAPI drvv_Release( IVectorView_DisplayRegion *i )
{
    struct dr_vv *impl = impl_from_dr_vv( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++)
            if (impl->items[k]) IDisplayRegion_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI drvv_GetIids( IVectorView_DisplayRegion *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_DisplayRegion;
    arr[1] = IID_IIterable_DisplayRegion;
    *c = 2;
    *id = arr;
    return S_OK;
}

static HRESULT WINAPI drvv_GetName( IVectorView_DisplayRegion *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI drvv_GetTrust( IVectorView_DisplayRegion *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static HRESULT WINAPI drvv_GetAt( IVectorView_DisplayRegion *i, UINT32 idx, IDisplayRegion **val )
{
    struct dr_vv *impl = impl_from_dr_vv( i );
    if (!val) return E_INVALIDARG;
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    IDisplayRegion_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI drvv_Size( IVectorView_DisplayRegion *i, UINT32 *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_dr_vv( i )->count;
    return S_OK;
}

static HRESULT WINAPI drvv_IndexOf( IVectorView_DisplayRegion *i, IDisplayRegion *elem, UINT32 *idx, boolean *found )
{
    struct dr_vv *impl = impl_from_dr_vv( i );
    UINT32 k;
    if (idx) *idx = 0;
    if (found) *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == elem) { if (idx) *idx = k; if (found) *found = TRUE; break; }
    }
    return S_OK;
}

static HRESULT WINAPI drvv_GetMany( IVectorView_DisplayRegion *i, UINT32 start, UINT32 cap, IDisplayRegion **items, UINT32 *actual )
{
    struct dr_vv *impl = impl_from_dr_vv( i );
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IDisplayRegion_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct IVectorView_DisplayRegionVtbl dr_vv_vtbl =
{
    drvv_QI, drvv_AddRef, drvv_Release, drvv_GetIids, drvv_GetName, drvv_GetTrust,
    drvv_GetAt, drvv_Size, drvv_IndexOf, drvv_GetMany,
};

DEFINE_IINSPECTABLE_( dr_iterable, IIterable_DisplayRegion, struct dr_vv,
                      impl_from_dr_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI dr_iterable_First( IIterable_DisplayRegion *iface, IIterator_DisplayRegion **first )
{
    struct dr_vv *impl = impl_from_dr_iterable( iface );
    struct dr_iter *it;
    UINT32 k;
    if (!first) return E_INVALIDARG;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &dr_iter_vtbl;
    it->ref = 1;
    if (impl->count)
    {
        if (!(it->items = calloc( impl->count, sizeof(*it->items) ))) { free( it ); return E_OUTOFMEMORY; }
        for (k = 0; k < impl->count; k++)
        {
            it->items[k] = impl->items[k];
            IDisplayRegion_AddRef( it->items[k] );
        }
        it->count = impl->count;
    }
    *first = &it->IIterator_iface;
    return S_OK;
}

static const struct IIterable_DisplayRegionVtbl dr_iterable_vtbl =
{
    dr_iterable_QueryInterface, dr_iterable_AddRef, dr_iterable_Release,
    dr_iterable_GetIids, dr_iterable_GetRuntimeClassName, dr_iterable_GetTrustLevel,
    dr_iterable_First,
};

struct monitor_enum_ctx
{
    IWindowingEnvironment *env;
    IDisplayRegion **items;
    UINT32 count;
    UINT32 cap;
};

static BOOL CALLBACK enum_monitors_cb( HMONITOR hmon, HDC hdc, LPRECT rect, LPARAM lparam )
{
    struct monitor_enum_ctx *ctx = (struct monitor_enum_ctx *)lparam;
    MONITORINFOEXW mi;
    IDisplayRegion *dr = NULL;
    RECT work;

    memset( &mi, 0, sizeof(mi) );
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW( hmon, (MONITORINFO *)&mi ))
        work = mi.rcWork;
    else if (rect)
        work = *rect;
    else
        SetRect( &work, 0, 0, 1920, 1080 );

    if (SUCCEEDED(display_region_create( mi.szDevice[0] ? mi.szDevice : L"\\\\.\\DISPLAY1", &work, ctx->env, &dr )))
    {
        if (ctx->count == ctx->cap)
        {
            UINT32 ncap = ctx->cap ? ctx->cap * 2 : 4;
            IDisplayRegion **narr = realloc( ctx->items, ncap * sizeof(*narr) );
            if (!narr) { IDisplayRegion_Release( dr ); return FALSE; }
            ctx->items = narr;
            ctx->cap = ncap;
        }
        ctx->items[ctx->count++] = dr;
    }
    return TRUE;
}

HRESULT windowing_env_get_display_regions( IWindowingEnvironment *env, IVectorView_DisplayRegion **out )
{
    struct monitor_enum_ctx ctx = { env, NULL, 0, 0 };
    struct dr_vv *vv;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    EnumDisplayMonitors( NULL, NULL, enum_monitors_cb, (LPARAM)&ctx );
    if (ctx.count == 0)
    {
        RECT work;
        IDisplayRegion *dr = NULL;
        SetRect( &work, 0, 0, GetSystemMetrics( SM_CXSCREEN ), GetSystemMetrics( SM_CYSCREEN ) );
        if (SUCCEEDED(display_region_create( L"\\\\.\\DISPLAY1", &work, env, &dr )))
        {
            ctx.items = calloc( 1, sizeof(*ctx.items) );
            if (ctx.items) { ctx.items[0] = dr; ctx.count = 1; }
            else IDisplayRegion_Release( dr );
        }
    }

    if (!(vv = calloc( 1, sizeof(*vv) )))
    {
        UINT32 i;
        for (i = 0; i < ctx.count; i++) IDisplayRegion_Release( ctx.items[i] );
        free( ctx.items );
        return E_OUTOFMEMORY;
    }
    vv->IVectorView_iface.lpVtbl = &dr_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &dr_iterable_vtbl;
    vv->ref = 1;
    vv->items = ctx.items;
    vv->count = ctx.count;
    *out = &vv->IVectorView_iface;
    return S_OK;
}

HRESULT display_region_create_primary( IWindowingEnvironment *env, IDisplayRegion **out )
{
    RECT work;
    if (!SystemParametersInfoW( SPI_GETWORKAREA, 0, &work, 0 ))
        SetRect( &work, 0, 0, GetSystemMetrics( SM_CXSCREEN ), GetSystemMetrics( SM_CYSCREEN ) );
    return display_region_create( L"\\\\.\\DISPLAY1", &work, env, out );
}

/* ============================================================================
 * WindowingEnvironment & IVectorView<WindowingEnvironment*>
 * ============================================================================ */

struct win_env
{
    IWindowingEnvironment IWindowingEnvironment_iface;
    LONG ref;
    INT64 next_token;
};

static inline struct win_env *impl_from_IWindowingEnvironment( IWindowingEnvironment *iface )
{
    return CONTAINING_RECORD( iface, struct win_env, IWindowingEnvironment_iface );
}

static HRESULT WINAPI we_QueryInterface( IWindowingEnvironment *iface, REFIID iid, void **out )
{
    struct win_env *impl = impl_from_IWindowingEnvironment( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IWindowingEnvironment ))
    {
        *out = &impl->IWindowingEnvironment_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI we_AddRef( IWindowingEnvironment *i ) { return InterlockedIncrement( &impl_from_IWindowingEnvironment( i )->ref ); }
static ULONG WINAPI we_Release( IWindowingEnvironment *i )
{
    struct win_env *impl = impl_from_IWindowingEnvironment( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI we_GetIids( IWindowingEnvironment *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IWindowingEnvironment;
    *c = 1;
    *id = arr;
    return S_OK;
}

static HRESULT WINAPI we_GetRuntimeClassName( IWindowingEnvironment *i, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment ), name );
}

static HRESULT WINAPI we_GetTrustLevel( IWindowingEnvironment *i, TrustLevel *t )
{
    if (!t) return E_INVALIDARG;
    *t = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI we_get_IsEnabled( IWindowingEnvironment *i, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = TRUE;
    return S_OK;
}

static HRESULT WINAPI we_get_Kind( IWindowingEnvironment *i, WindowingEnvironmentKind *val )
{
    if (!val) return E_INVALIDARG;
    *val = WindowingEnvironmentKind_Overlapped;
    return S_OK;
}

static HRESULT WINAPI we_GetDisplayRegions( IWindowingEnvironment *i, IVectorView_DisplayRegion **res )
{
    return windowing_env_get_display_regions( i, res );
}

static HRESULT WINAPI we_add_Changed( IWindowingEnvironment *i,
    ITypedEventHandler_WindowingEnvironment_WindowingEnvironmentChangedEventArgs *handler,
    EventRegistrationToken *token )
{
    struct win_env *impl = impl_from_IWindowingEnvironment( i );
    if (!handler || !token) return E_INVALIDARG;
    token->value = InterlockedIncrement64( &impl->next_token );
    return S_OK;
}

static HRESULT WINAPI we_remove_Changed( IWindowingEnvironment *i, EventRegistrationToken token )
{
    return S_OK;
}

static const struct IWindowingEnvironmentVtbl win_env_vtbl =
{
    we_QueryInterface, we_AddRef, we_Release,
    we_GetIids, we_GetRuntimeClassName, we_GetTrustLevel,
    we_get_IsEnabled, we_get_Kind, we_GetDisplayRegions,
    we_add_Changed, we_remove_Changed,
};

HRESULT windowing_env_create_default( IWindowingEnvironment **out )
{
    struct win_env *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IWindowingEnvironment_iface.lpVtbl = &win_env_vtbl;
    impl->ref = 1;
    *out = &impl->IWindowingEnvironment_iface;
    return S_OK;
}

/* IVectorView<WindowingEnvironment*> */
struct we_iter
{
    IIterator_WindowingEnvironment IIterator_iface;
    LONG ref;
    IWindowingEnvironment *item;
    UINT32 index;
};

static inline struct we_iter *impl_from_we_iter( IIterator_WindowingEnvironment *i )
{
    return CONTAINING_RECORD( i, struct we_iter, IIterator_iface );
}

static HRESULT WINAPI wei_QI( IIterator_WindowingEnvironment *i, REFIID iid, void **out )
{
    struct we_iter *impl = impl_from_we_iter( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_WindowingEnvironment ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI wei_AddRef( IIterator_WindowingEnvironment *i ) { return InterlockedIncrement( &impl_from_we_iter( i )->ref ); }
static ULONG WINAPI wei_Release( IIterator_WindowingEnvironment *i )
{
    struct we_iter *impl = impl_from_we_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->item) IWindowingEnvironment_Release( impl->item ); free( impl ); }
    return ref;
}
static HRESULT WINAPI wei_GetIids( IIterator_WindowingEnvironment *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI wei_GetName( IIterator_WindowingEnvironment *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI wei_GetTrust( IIterator_WindowingEnvironment *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wei_Current( IIterator_WindowingEnvironment *i, IWindowingEnvironment **val )
{
    struct we_iter *impl = impl_from_we_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index != 0 || !impl->item) { *val = NULL; return E_BOUNDS; }
    *val = impl->item;
    IWindowingEnvironment_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI wei_HasCurrent( IIterator_WindowingEnvironment *i, boolean *val )
{
    struct we_iter *impl = impl_from_we_iter( i );
    if (!val) return E_INVALIDARG;
    *val = (impl->index == 0 && impl->item) ? TRUE : FALSE;
    return S_OK;
}
static HRESULT WINAPI wei_MoveNext( IIterator_WindowingEnvironment *i, boolean *val )
{
    struct we_iter *impl = impl_from_we_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index == 0) impl->index = 1;
    *val = FALSE;
    return S_OK;
}
static HRESULT WINAPI wei_GetMany( IIterator_WindowingEnvironment *i, UINT32 cap, IWindowingEnvironment **items, UINT32 *actual )
{
    struct we_iter *impl = impl_from_we_iter( i );
    if (!actual) return E_INVALIDARG;
    if (impl->index == 0 && cap > 0 && items && impl->item)
    {
        items[0] = impl->item;
        IWindowingEnvironment_AddRef( items[0] );
        impl->index = 1;
        *actual = 1;
    }
    else *actual = 0;
    return S_OK;
}

static const struct IIterator_WindowingEnvironmentVtbl we_iter_vtbl =
{
    wei_QI, wei_AddRef, wei_Release, wei_GetIids, wei_GetName, wei_GetTrust,
    wei_Current, wei_HasCurrent, wei_MoveNext, wei_GetMany,
};

struct we_vv
{
    IVectorView_WindowingEnvironment IVectorView_iface;
    IIterable_WindowingEnvironment IIterable_iface;
    LONG ref;
    IWindowingEnvironment *item;
};

static inline struct we_vv *impl_from_we_vv( IVectorView_WindowingEnvironment *i )
{
    return CONTAINING_RECORD( i, struct we_vv, IVectorView_iface );
}

static HRESULT WINAPI wevv_QI( IVectorView_WindowingEnvironment *i, REFIID iid, void **out )
{
    struct we_vv *impl = impl_from_we_vv( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_WindowingEnvironment ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_WindowingEnvironment ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI wevv_AddRef( IVectorView_WindowingEnvironment *i ) { return InterlockedIncrement( &impl_from_we_vv( i )->ref ); }
static ULONG WINAPI wevv_Release( IVectorView_WindowingEnvironment *i )
{
    struct we_vv *impl = impl_from_we_vv( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->item) IWindowingEnvironment_Release( impl->item ); free( impl ); }
    return ref;
}
static HRESULT WINAPI wevv_GetIids( IVectorView_WindowingEnvironment *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_WindowingEnvironment;
    arr[1] = IID_IIterable_WindowingEnvironment;
    *c = 2;
    *id = arr;
    return S_OK;
}
static HRESULT WINAPI wevv_GetName( IVectorView_WindowingEnvironment *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI wevv_GetTrust( IVectorView_WindowingEnvironment *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wevv_GetAt( IVectorView_WindowingEnvironment *i, UINT32 idx, IWindowingEnvironment **val )
{
    struct we_vv *impl = impl_from_we_vv( i );
    if (!val) return E_INVALIDARG;
    if (idx != 0 || !impl->item) { *val = NULL; return E_BOUNDS; }
    *val = impl->item;
    IWindowingEnvironment_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI wevv_Size( IVectorView_WindowingEnvironment *i, UINT32 *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_we_vv( i )->item ? 1 : 0;
    return S_OK;
}
static HRESULT WINAPI wevv_IndexOf( IVectorView_WindowingEnvironment *i, IWindowingEnvironment *elem, UINT32 *idx, boolean *found )
{
    struct we_vv *impl = impl_from_we_vv( i );
    if (idx) *idx = 0;
    if (found) *found = (elem && elem == impl->item) ? TRUE : FALSE;
    return S_OK;
}
static HRESULT WINAPI wevv_GetMany( IVectorView_WindowingEnvironment *i, UINT32 start, UINT32 cap, IWindowingEnvironment **items, UINT32 *actual )
{
    struct we_vv *impl = impl_from_we_vv( i );
    if (!actual) return E_INVALIDARG;
    if (start == 0 && cap > 0 && items && impl->item)
    {
        items[0] = impl->item;
        IWindowingEnvironment_AddRef( items[0] );
        *actual = 1;
    }
    else *actual = 0;
    return S_OK;
}

static const struct IVectorView_WindowingEnvironmentVtbl we_vv_vtbl =
{
    wevv_QI, wevv_AddRef, wevv_Release, wevv_GetIids, wevv_GetName, wevv_GetTrust,
    wevv_GetAt, wevv_Size, wevv_IndexOf, wevv_GetMany,
};

DEFINE_IINSPECTABLE_( we_iterable, IIterable_WindowingEnvironment, struct we_vv,
                      impl_from_we_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI we_iterable_First( IIterable_WindowingEnvironment *iface, IIterator_WindowingEnvironment **first )
{
    struct we_vv *impl = impl_from_we_iterable( iface );
    struct we_iter *it;
    if (!first) return E_INVALIDARG;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &we_iter_vtbl;
    it->ref = 1;
    it->item = impl->item;
    if (it->item) IWindowingEnvironment_AddRef( it->item );
    *first = &it->IIterator_iface;
    return S_OK;
}

static const struct IIterable_WindowingEnvironmentVtbl we_iterable_vtbl =
{
    we_iterable_QueryInterface, we_iterable_AddRef, we_iterable_Release,
    we_iterable_GetIids, we_iterable_GetRuntimeClassName, we_iterable_GetTrustLevel,
    we_iterable_First,
};

/* WindowingEnvironment Statics Factory */
struct we_statics
{
    IActivationFactory IActivationFactory_iface;
    IWindowingEnvironmentStatics IStatics_iface;
    LONG ref;
};

static inline struct we_statics *impl_from_we_factory( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct we_statics, IActivationFactory_iface );
}

static HRESULT WINAPI wef_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct we_statics *impl = impl_from_we_factory( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWindowingEnvironmentStatics ))
    {
        *out = &impl->IStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI wef_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_we_factory( i )->ref ); }
static ULONG WINAPI wef_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_we_factory( i )->ref ); }
static HRESULT WINAPI wef_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IWindowingEnvironmentStatics;
    *c = 2;
    *id = arr;
    return S_OK;
}
static HRESULT WINAPI wef_GetName( IActivationFactory *i, HSTRING *n )
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_WindowingEnvironment ), n );
}
static HRESULT WINAPI wef_GetTrust( IActivationFactory *i, TrustLevel *t ) { if (!t) return E_INVALIDARG; *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wef_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl we_factory_vtbl =
{
    wef_QI, wef_AddRef, wef_Release, wef_GetIids, wef_GetName, wef_GetTrust, wef_Activate,
};

DEFINE_IINSPECTABLE_( wes, IWindowingEnvironmentStatics, struct we_statics,
                      impl_from_wes, IStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI wes_FindAllWithKind( IWindowingEnvironmentStatics *iface,
    WindowingEnvironmentKind kind, IVectorView_WindowingEnvironment **result )
{
    struct we_vv *vv;
    IWindowingEnvironment *env = NULL;
    HRESULT hr;

    TRACE( "iface %p, kind %d, result %p.\n", iface, kind, result );
    if (!result) return E_INVALIDARG;
    *result = NULL;

    if (kind == WindowingEnvironmentKind_Overlapped || kind == WindowingEnvironmentKind_Unknown)
    {
        if (FAILED(hr = windowing_env_create_default( &env ))) return hr;
    }

    if (!(vv = calloc( 1, sizeof(*vv) )))
    {
        if (env) IWindowingEnvironment_Release( env );
        return E_OUTOFMEMORY;
    }
    vv->IVectorView_iface.lpVtbl = &we_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &we_iterable_vtbl;
    vv->ref = 1;
    vv->item = env;
    *result = &vv->IVectorView_iface;
    return S_OK;
}

static HRESULT WINAPI wes_FindAll( IWindowingEnvironmentStatics *iface, IVectorView_WindowingEnvironment **result )
{
    return wes_FindAllWithKind( iface, WindowingEnvironmentKind_Overlapped, result );
}

static const struct IWindowingEnvironmentStaticsVtbl we_statics_vtbl =
{
    wes_QueryInterface, wes_AddRef, wes_Release,
    wes_GetIids, wes_GetRuntimeClassName, wes_GetTrustLevel,
    wes_FindAll, wes_FindAllWithKind,
};

static struct we_statics we_statics_impl = { {&we_factory_vtbl}, {&we_statics_vtbl}, 1 };

/* DisplayRegion factory (non-activatable directly, returns E_NOTIMPL on ActivateInstance) */
struct dr_factory { IActivationFactory IActivationFactory_iface; LONG ref; };
static inline struct dr_factory *impl_from_drf( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dr_factory, IActivationFactory_iface ); }
static HRESULT WINAPI drf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = i;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI drf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_drf( i )->ref ); }
static ULONG WINAPI drf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_drf( i )->ref ); }
static HRESULT WINAPI drf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI drf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_DisplayRegion,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_DisplayRegion ), n );
}
static HRESULT WINAPI drf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI drf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl drf_vtbl = { drf_QI, drf_AddRef, drf_Release, drf_GetIids, drf_GetName, drf_GetTrust, drf_Activate };
static struct dr_factory dr_factory_impl = { {&drf_vtbl}, 1 };

/* ============================================================================
 * WindowServices (FindAllTopLevelWindowIds) & IVectorView<WindowId>
 * ============================================================================ */

struct wid_iter
{
    IIterator_WindowId IIterator_iface;
    LONG ref;
    WindowId *items;
    UINT32 count;
    UINT32 index;
};

static inline struct wid_iter *impl_from_wid_iter( IIterator_WindowId *i ) { return CONTAINING_RECORD( i, struct wid_iter, IIterator_iface ); }
static HRESULT WINAPI widi_QI( IIterator_WindowId *i, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_WindowId ))
    {
        *out = i; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI widi_AddRef( IIterator_WindowId *i ) { return InterlockedIncrement( &impl_from_wid_iter( i )->ref ); }
static ULONG WINAPI widi_Release( IIterator_WindowId *i )
{
    struct wid_iter *impl = impl_from_wid_iter( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { free( impl->items ); free( impl ); }
    return ref;
}
static HRESULT WINAPI widi_GetIids( IIterator_WindowId *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI widi_GetName( IIterator_WindowId *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI widi_GetTrust( IIterator_WindowId *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI widi_Current( IIterator_WindowId *i, WindowId *val )
{
    struct wid_iter *impl = impl_from_wid_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index >= impl->count) return E_BOUNDS;
    *val = impl->items[impl->index];
    return S_OK;
}
static HRESULT WINAPI widi_HasCurrent( IIterator_WindowId *i, boolean *val )
{
    struct wid_iter *impl = impl_from_wid_iter( i );
    if (!val) return E_INVALIDARG;
    *val = (impl->index < impl->count) ? TRUE : FALSE;
    return S_OK;
}
static HRESULT WINAPI widi_MoveNext( IIterator_WindowId *i, boolean *val )
{
    struct wid_iter *impl = impl_from_wid_iter( i );
    if (!val) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *val = (impl->index < impl->count) ? TRUE : FALSE;
    return S_OK;
}
static HRESULT WINAPI widi_GetMany( IIterator_WindowId *i, UINT32 cap, WindowId *items, UINT32 *actual )
{
    struct wid_iter *impl = impl_from_wid_iter( i );
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && impl->index < impl->count) items[n++] = impl->items[impl->index++];
    *actual = n;
    return S_OK;
}
static const struct IIterator_WindowIdVtbl wid_iter_vtbl =
{
    widi_QI, widi_AddRef, widi_Release, widi_GetIids, widi_GetName, widi_GetTrust,
    widi_Current, widi_HasCurrent, widi_MoveNext, widi_GetMany,
};

struct wid_vv
{
    IVectorView_WindowId IVectorView_iface;
    IIterable_WindowId IIterable_iface;
    LONG ref;
    WindowId *items;
    UINT32 count;
};

static inline struct wid_vv *impl_from_wid_vv( IVectorView_WindowId *i ) { return CONTAINING_RECORD( i, struct wid_vv, IVectorView_iface ); }
static HRESULT WINAPI widvv_QI( IVectorView_WindowId *i, REFIID iid, void **out )
{
    struct wid_vv *impl = impl_from_wid_vv( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_WindowId ))
    {
        *out = &impl->IVectorView_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_WindowId ))
    {
        *out = &impl->IIterable_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI widvv_AddRef( IVectorView_WindowId *i ) { return InterlockedIncrement( &impl_from_wid_vv( i )->ref ); }
static ULONG WINAPI widvv_Release( IVectorView_WindowId *i )
{
    struct wid_vv *impl = impl_from_wid_vv( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { free( impl->items ); free( impl ); }
    return ref;
}
static HRESULT WINAPI widvv_GetIids( IVectorView_WindowId *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IVectorView_WindowId;
    arr[1] = IID_IIterable_WindowId;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI widvv_GetName( IVectorView_WindowId *i, HSTRING *n ) { *n = NULL; return S_OK; }
static HRESULT WINAPI widvv_GetTrust( IVectorView_WindowId *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI widvv_GetAt( IVectorView_WindowId *i, UINT32 idx, WindowId *val )
{
    struct wid_vv *impl = impl_from_wid_vv( i );
    if (!val) return E_INVALIDARG;
    if (idx >= impl->count) return E_BOUNDS;
    *val = impl->items[idx];
    return S_OK;
}
static HRESULT WINAPI widvv_Size( IVectorView_WindowId *i, UINT32 *val )
{
    if (!val) return E_INVALIDARG;
    *val = impl_from_wid_vv( i )->count;
    return S_OK;
}
static HRESULT WINAPI widvv_IndexOf( IVectorView_WindowId *i, WindowId elem, UINT32 *idx, boolean *found )
{
    struct wid_vv *impl = impl_from_wid_vv( i );
    UINT32 k;
    if (idx) *idx = 0;
    if (found) *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k].Value == elem.Value) { if (idx) *idx = k; if (found) *found = TRUE; break; }
    }
    return S_OK;
}
static HRESULT WINAPI widvv_GetMany( IVectorView_WindowId *i, UINT32 start, UINT32 cap, WindowId *items, UINT32 *actual )
{
    struct wid_vv *impl = impl_from_wid_vv( i );
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && start + n < impl->count) { items[n] = impl->items[start + n]; n++; }
    *actual = n;
    return S_OK;
}
static const struct IVectorView_WindowIdVtbl wid_vv_vtbl =
{
    widvv_QI, widvv_AddRef, widvv_Release, widvv_GetIids, widvv_GetName, widvv_GetTrust,
    widvv_GetAt, widvv_Size, widvv_IndexOf, widvv_GetMany,
};

DEFINE_IINSPECTABLE_( wid_iterable, IIterable_WindowId, struct wid_vv,
                      impl_from_wid_iterable, IIterable_iface, &impl->IVectorView_iface )

static HRESULT WINAPI wid_iterable_First( IIterable_WindowId *iface, IIterator_WindowId **first )
{
    struct wid_vv *impl = impl_from_wid_iterable( iface );
    struct wid_iter *it;
    if (!first) return E_INVALIDARG;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &wid_iter_vtbl;
    it->ref = 1;
    if (impl->count)
    {
        if (!(it->items = malloc( impl->count * sizeof(*it->items) ))) { free( it ); return E_OUTOFMEMORY; }
        memcpy( it->items, impl->items, impl->count * sizeof(*it->items) );
        it->count = impl->count;
    }
    *first = &it->IIterator_iface;
    return S_OK;
}
static const struct IIterable_WindowIdVtbl wid_iterable_vtbl =
{
    wid_iterable_QueryInterface, wid_iterable_AddRef, wid_iterable_Release,
    wid_iterable_GetIids, wid_iterable_GetRuntimeClassName, wid_iterable_GetTrustLevel,
    wid_iterable_First,
};

struct enum_win_ctx
{
    DWORD pid;
    WindowId *items;
    UINT32 count;
    UINT32 cap;
};

static BOOL CALLBACK enum_windows_cb( HWND hwnd, LPARAM lparam )
{
    struct enum_win_ctx *ctx = (struct enum_win_ctx *)lparam;
    DWORD pid = 0;
    GetWindowThreadProcessId( hwnd, &pid );
    if (pid == ctx->pid && IsWindowVisible( hwnd ))
    {
        if (ctx->count == ctx->cap)
        {
            UINT32 ncap = ctx->cap ? ctx->cap * 2 : 8;
            WindowId *narr = realloc( ctx->items, ncap * sizeof(*narr) );
            if (!narr) return FALSE;
            ctx->items = narr;
            ctx->cap = ncap;
        }
        ctx->items[ctx->count++].Value = (UINT64)(INT64)(INT32)(INT_PTR)hwnd;
    }
    return TRUE;
}

struct ws_statics
{
    IActivationFactory IActivationFactory_iface;
    IWindowServicesStatics IStatics_iface;
    LONG ref;
};

static inline struct ws_statics *impl_from_ws_factory( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ws_statics, IActivationFactory_iface ); }
static HRESULT WINAPI wsf_QI( IActivationFactory *i, REFIID iid, void **out )
{
    struct ws_statics *impl = impl_from_ws_factory( i );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWindowServicesStatics ))
    {
        *out = &impl->IStatics_iface; IInspectable_AddRef( *out ); return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI wsf_AddRef( IActivationFactory *i ) { return InterlockedIncrement( &impl_from_ws_factory( i )->ref ); }
static ULONG WINAPI wsf_Release( IActivationFactory *i ) { return InterlockedDecrement( &impl_from_ws_factory( i )->ref ); }
static HRESULT WINAPI wsf_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    IID *arr;
    if (!c || !id) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    arr[1] = IID_IWindowServicesStatics;
    *c = 2; *id = arr; return S_OK;
}
static HRESULT WINAPI wsf_GetName( IActivationFactory *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_WindowManagement_WindowServices,
                                wcslen( RuntimeClass_Windows_UI_WindowManagement_WindowServices ), n );
}
static HRESULT WINAPI wsf_GetTrust( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI wsf_Activate( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const struct IActivationFactoryVtbl ws_factory_vtbl = { wsf_QI, wsf_AddRef, wsf_Release, wsf_GetIids, wsf_GetName, wsf_GetTrust, wsf_Activate };

DEFINE_IINSPECTABLE_( wss, IWindowServicesStatics, struct ws_statics,
                      impl_from_wss, IStatics_iface, &impl->IActivationFactory_iface )

static HRESULT WINAPI wss_FindAllTopLevelWindowIds( IWindowServicesStatics *iface, IVectorView_WindowId **result )
{
    struct enum_win_ctx ctx = { GetCurrentProcessId(), NULL, 0, 0 };
    struct wid_vv *vv;
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_INVALIDARG;
    *result = NULL;
    EnumWindows( enum_windows_cb, (LPARAM)&ctx );
    if (!(vv = calloc( 1, sizeof(*vv) ))) { free( ctx.items ); return E_OUTOFMEMORY; }
    vv->IVectorView_iface.lpVtbl = &wid_vv_vtbl;
    vv->IIterable_iface.lpVtbl = &wid_iterable_vtbl;
    vv->ref = 1;
    vv->items = ctx.items;
    vv->count = ctx.count;
    *result = &vv->IVectorView_iface;
    return S_OK;
}

static const struct IWindowServicesStaticsVtbl ws_statics_vtbl =
{
    wss_QueryInterface, wss_AddRef, wss_Release, wss_GetIids, wss_GetRuntimeClassName, wss_GetTrustLevel,
    wss_FindAllTopLevelWindowIds,
};

static struct ws_statics ws_statics_impl = { {&ws_factory_vtbl}, {&ws_statics_vtbl}, 1 };

IActivationFactory *windowing_env_factory = &we_statics_impl.IActivationFactory_iface;
IActivationFactory *display_region_factory = &dr_factory_impl.IActivationFactory_iface;
IActivationFactory *window_services_factory = &ws_statics_impl.IActivationFactory_iface;
