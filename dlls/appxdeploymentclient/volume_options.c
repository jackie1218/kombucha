/* WinRT Windows.Management.Deployment PackageVolume & Options Implementation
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appx);

static LONG next_vol_async_id = 1000;

static HRESULT dup_wstr_hstr( const WCHAR *s, HSTRING *out )
{
    if (!out) return E_POINTER;
    if (!s || !*s) { *out = NULL; return S_OK; }
    return WindowsCreateString( s, (UINT32)wcslen( s ), out );
}

/* =========================================================================
 * Completed IAsyncOperation<UINT64>
 * ========================================================================= */

struct async_op_u64
{
    IAsyncOperation_UINT64 IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    UINT64 value;
    IAsyncOperationCompletedHandler_UINT64 *handler;
};

static inline struct async_op_u64 *impl_from_IAsyncOp_u64( IAsyncOperation_UINT64 *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_u64, IAsyncOperation_iface );
}

static inline struct async_op_u64 *impl_from_IAsyncInfo_u64( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_u64, IAsyncInfo_iface );
}

static HRESULT WINAPI u64_op_QueryInterface( IAsyncOperation_UINT64 *iface, REFIID iid, void **out )
{
    struct async_op_u64 *impl = impl_from_IAsyncOp_u64( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_UINT64 ))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI u64_op_AddRef( IAsyncOperation_UINT64 *iface )
{
    return InterlockedIncrement( &impl_from_IAsyncOp_u64( iface )->ref );
}

static ULONG WINAPI u64_op_Release( IAsyncOperation_UINT64 *iface )
{
    struct async_op_u64 *impl = impl_from_IAsyncOp_u64( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_UINT64_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI u64_op_GetIids( IAsyncOperation_UINT64 *iface, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI u64_op_GetRuntimeClassName( IAsyncOperation_UINT64 *iface, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.IAsyncOperation`1<UInt64>", n ); }
static HRESULT WINAPI u64_op_GetTrustLevel( IAsyncOperation_UINT64 *iface, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI u64_op_put_Completed( IAsyncOperation_UINT64 *iface, IAsyncOperationCompletedHandler_UINT64 *handler )
{
    struct async_op_u64 *impl = impl_from_IAsyncOp_u64( iface );
    if (impl->handler) IAsyncOperationCompletedHandler_UINT64_Release( impl->handler );
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_UINT64_AddRef( handler );
        IAsyncOperationCompletedHandler_UINT64_Invoke( handler, iface, Completed );
    }
    return S_OK;
}

static HRESULT WINAPI u64_op_get_Completed( IAsyncOperation_UINT64 *iface, IAsyncOperationCompletedHandler_UINT64 **handler )
{
    struct async_op_u64 *impl = impl_from_IAsyncOp_u64( iface );
    if (!handler) return E_POINTER;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_UINT64_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI u64_op_GetResults( IAsyncOperation_UINT64 *iface, UINT64 *results )
{
    if (!results) return E_POINTER;
    *results = impl_from_IAsyncOp_u64( iface )->value;
    return S_OK;
}

static const IAsyncOperation_UINT64Vtbl u64_op_vtbl =
{
    u64_op_QueryInterface, u64_op_AddRef, u64_op_Release,
    u64_op_GetIids, u64_op_GetRuntimeClassName, u64_op_GetTrustLevel,
    u64_op_put_Completed, u64_op_get_Completed, u64_op_GetResults,
};

static HRESULT WINAPI u64_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **o ) { return u64_op_QueryInterface( &impl_from_IAsyncInfo_u64( i )->IAsyncOperation_iface, iid, o ); }
static ULONG WINAPI u64_info_AddRef( IAsyncInfo *i ) { return u64_op_AddRef( &impl_from_IAsyncInfo_u64( i )->IAsyncOperation_iface ); }
static ULONG WINAPI u64_info_Release( IAsyncInfo *i ) { return u64_op_Release( &impl_from_IAsyncInfo_u64( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI u64_info_GetIids( IAsyncInfo *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI u64_info_GetRuntimeClassName( IAsyncInfo *i, HSTRING *n ) { return u64_op_GetRuntimeClassName( &impl_from_IAsyncInfo_u64( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI u64_info_GetTrustLevel( IAsyncInfo *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI u64_info_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = impl_from_IAsyncInfo_u64( i )->id; return S_OK; }
static HRESULT WINAPI u64_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = Completed; return S_OK; }
static HRESULT WINAPI u64_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = S_OK; return S_OK; }
static HRESULT WINAPI u64_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI u64_info_Close( IAsyncInfo *i ) { return S_OK; }

static const IAsyncInfoVtbl u64_info_vtbl =
{
    u64_info_QueryInterface, u64_info_AddRef, u64_info_Release,
    u64_info_GetIids, u64_info_GetRuntimeClassName, u64_info_GetTrustLevel,
    u64_info_get_Id, u64_info_get_Status, u64_info_get_ErrorCode, u64_info_Cancel, u64_info_Close,
};

HRESULT create_completed_uint64_async( UINT64 value, IAsyncOperation_UINT64 **out )
{
    struct async_op_u64 *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &u64_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &u64_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_vol_async_id );
    impl->value = value;
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =========================================================================
 * Completed IAsyncOperation<PackageVolume*>
 * ========================================================================= */

struct async_op_vol
{
    IAsyncOperation_PackageVolume IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IPackageVolume *vol;
    IAsyncOperationCompletedHandler_PackageVolume *handler;
};

static inline struct async_op_vol *impl_from_IAsyncOp_vol( IAsyncOperation_PackageVolume *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_vol, IAsyncOperation_iface );
}

static inline struct async_op_vol *impl_from_IAsyncInfo_vol( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_vol, IAsyncInfo_iface );
}

static HRESULT WINAPI vol_op_QueryInterface( IAsyncOperation_PackageVolume *iface, REFIID iid, void **out )
{
    struct async_op_vol *impl = impl_from_IAsyncOp_vol( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_PackageVolume ))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI vol_op_AddRef( IAsyncOperation_PackageVolume *iface )
{
    return InterlockedIncrement( &impl_from_IAsyncOp_vol( iface )->ref );
}

static ULONG WINAPI vol_op_Release( IAsyncOperation_PackageVolume *iface )
{
    struct async_op_vol *impl = impl_from_IAsyncOp_vol( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->vol) IPackageVolume_Release( impl->vol );
        if (impl->handler) IAsyncOperationCompletedHandler_PackageVolume_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI vol_op_GetIids( IAsyncOperation_PackageVolume *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vol_op_GetRuntimeClassName( IAsyncOperation_PackageVolume *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.IAsyncOperation`1<Windows.Management.Deployment.PackageVolume>", n ); }
static HRESULT WINAPI vol_op_GetTrustLevel( IAsyncOperation_PackageVolume *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI vol_op_put_Completed( IAsyncOperation_PackageVolume *iface, IAsyncOperationCompletedHandler_PackageVolume *handler )
{
    struct async_op_vol *impl = impl_from_IAsyncOp_vol( iface );
    if (impl->handler) IAsyncOperationCompletedHandler_PackageVolume_Release( impl->handler );
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_PackageVolume_AddRef( handler );
        IAsyncOperationCompletedHandler_PackageVolume_Invoke( handler, iface, Completed );
    }
    return S_OK;
}

static HRESULT WINAPI vol_op_get_Completed( IAsyncOperation_PackageVolume *iface, IAsyncOperationCompletedHandler_PackageVolume **handler )
{
    struct async_op_vol *impl = impl_from_IAsyncOp_vol( iface );
    if (!handler) return E_POINTER;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_PackageVolume_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI vol_op_GetResults( IAsyncOperation_PackageVolume *iface, IPackageVolume **results )
{
    struct async_op_vol *impl = impl_from_IAsyncOp_vol( iface );
    if (!results) return E_POINTER;
    *results = impl->vol;
    if (*results) IPackageVolume_AddRef( *results );
    return S_OK;
}

static const IAsyncOperation_PackageVolumeVtbl vol_op_vtbl =
{
    vol_op_QueryInterface, vol_op_AddRef, vol_op_Release,
    vol_op_GetIids, vol_op_GetRuntimeClassName, vol_op_GetTrustLevel,
    vol_op_put_Completed, vol_op_get_Completed, vol_op_GetResults,
};

static HRESULT WINAPI vol_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **o ) { return vol_op_QueryInterface( &impl_from_IAsyncInfo_vol( i )->IAsyncOperation_iface, iid, o ); }
static ULONG WINAPI vol_info_AddRef( IAsyncInfo *i ) { return vol_op_AddRef( &impl_from_IAsyncInfo_vol( i )->IAsyncOperation_iface ); }
static ULONG WINAPI vol_info_Release( IAsyncInfo *i ) { return vol_op_Release( &impl_from_IAsyncInfo_vol( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI vol_info_GetIids( IAsyncInfo *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vol_info_GetRuntimeClassName( IAsyncInfo *i, HSTRING *n ) { return vol_op_GetRuntimeClassName( &impl_from_IAsyncInfo_vol( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI vol_info_GetTrustLevel( IAsyncInfo *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI vol_info_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = impl_from_IAsyncInfo_vol( i )->id; return S_OK; }
static HRESULT WINAPI vol_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = Completed; return S_OK; }
static HRESULT WINAPI vol_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = S_OK; return S_OK; }
static HRESULT WINAPI vol_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI vol_info_Close( IAsyncInfo *i ) { return S_OK; }

static const IAsyncInfoVtbl vol_info_vtbl =
{
    vol_info_QueryInterface, vol_info_AddRef, vol_info_Release,
    vol_info_GetIids, vol_info_GetRuntimeClassName, vol_info_GetTrustLevel,
    vol_info_get_Id, vol_info_get_Status, vol_info_get_ErrorCode, vol_info_Cancel, vol_info_Close,
};

HRESULT create_completed_volume_async( IPackageVolume *vol, IAsyncOperation_PackageVolume **out )
{
    struct async_op_vol *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &vol_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &vol_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_vol_async_id );
    impl->vol = vol;
    if (vol) IPackageVolume_AddRef( vol );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =========================================================================
 * Completed IAsyncOperation<IVectorView<PackageVolume*>*>
 * ========================================================================= */

struct async_op_vols
{
    IAsyncOperation_IVectorView_PackageVolume IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IVectorView_PackageVolume *view;
    IAsyncOperationCompletedHandler_IVectorView_PackageVolume *handler;
};

static inline struct async_op_vols *impl_from_IAsyncOp_vols( IAsyncOperation_IVectorView_PackageVolume *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_vols, IAsyncOperation_iface );
}

static inline struct async_op_vols *impl_from_IAsyncInfo_vols( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_vols, IAsyncInfo_iface );
}

static HRESULT WINAPI vols_op_QueryInterface( IAsyncOperation_IVectorView_PackageVolume *iface, REFIID iid, void **out )
{
    struct async_op_vols *impl = impl_from_IAsyncOp_vols( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_IVectorView_PackageVolume ))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI vols_op_AddRef( IAsyncOperation_IVectorView_PackageVolume *iface )
{
    return InterlockedIncrement( &impl_from_IAsyncOp_vols( iface )->ref );
}

static ULONG WINAPI vols_op_Release( IAsyncOperation_IVectorView_PackageVolume *iface )
{
    struct async_op_vols *impl = impl_from_IAsyncOp_vols( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->view) IVectorView_PackageVolume_Release( impl->view );
        if (impl->handler) IAsyncOperationCompletedHandler_IVectorView_PackageVolume_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI vols_op_GetIids( IAsyncOperation_IVectorView_PackageVolume *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vols_op_GetRuntimeClassName( IAsyncOperation_IVectorView_PackageVolume *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Management.Deployment.PackageVolume>>", n ); }
static HRESULT WINAPI vols_op_GetTrustLevel( IAsyncOperation_IVectorView_PackageVolume *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI vols_op_put_Completed( IAsyncOperation_IVectorView_PackageVolume *iface, IAsyncOperationCompletedHandler_IVectorView_PackageVolume *handler )
{
    struct async_op_vols *impl = impl_from_IAsyncOp_vols( iface );
    if (impl->handler) IAsyncOperationCompletedHandler_IVectorView_PackageVolume_Release( impl->handler );
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_IVectorView_PackageVolume_AddRef( handler );
        IAsyncOperationCompletedHandler_IVectorView_PackageVolume_Invoke( handler, iface, Completed );
    }
    return S_OK;
}

static HRESULT WINAPI vols_op_get_Completed( IAsyncOperation_IVectorView_PackageVolume *iface, IAsyncOperationCompletedHandler_IVectorView_PackageVolume **handler )
{
    struct async_op_vols *impl = impl_from_IAsyncOp_vols( iface );
    if (!handler) return E_POINTER;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_IVectorView_PackageVolume_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI vols_op_GetResults( IAsyncOperation_IVectorView_PackageVolume *iface, IVectorView_PackageVolume **results )
{
    struct async_op_vols *impl = impl_from_IAsyncOp_vols( iface );
    if (!results) return E_POINTER;
    *results = impl->view;
    if (*results) IVectorView_PackageVolume_AddRef( *results );
    return S_OK;
}

static const IAsyncOperation_IVectorView_PackageVolumeVtbl vols_op_vtbl =
{
    vols_op_QueryInterface, vols_op_AddRef, vols_op_Release,
    vols_op_GetIids, vols_op_GetRuntimeClassName, vols_op_GetTrustLevel,
    vols_op_put_Completed, vols_op_get_Completed, vols_op_GetResults,
};

static HRESULT WINAPI vols_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **o ) { return vols_op_QueryInterface( &impl_from_IAsyncInfo_vols( i )->IAsyncOperation_iface, iid, o ); }
static ULONG WINAPI vols_info_AddRef( IAsyncInfo *i ) { return vols_op_AddRef( &impl_from_IAsyncInfo_vols( i )->IAsyncOperation_iface ); }
static ULONG WINAPI vols_info_Release( IAsyncInfo *i ) { return vols_op_Release( &impl_from_IAsyncInfo_vols( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI vols_info_GetIids( IAsyncInfo *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vols_info_GetRuntimeClassName( IAsyncInfo *i, HSTRING *n ) { return vols_op_GetRuntimeClassName( &impl_from_IAsyncInfo_vols( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI vols_info_GetTrustLevel( IAsyncInfo *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI vols_info_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = impl_from_IAsyncInfo_vols( i )->id; return S_OK; }
static HRESULT WINAPI vols_info_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = Completed; return S_OK; }
static HRESULT WINAPI vols_info_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = S_OK; return S_OK; }
static HRESULT WINAPI vols_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI vols_info_Close( IAsyncInfo *i ) { return S_OK; }

static const IAsyncInfoVtbl vols_info_vtbl =
{
    vols_info_QueryInterface, vols_info_AddRef, vols_info_Release,
    vols_info_GetIids, vols_info_GetRuntimeClassName, vols_info_GetTrustLevel,
    vols_info_get_Id, vols_info_get_Status, vols_info_get_ErrorCode, vols_info_Cancel, vols_info_Close,
};

HRESULT create_completed_volumes_async( IVectorView_PackageVolume *view,
                                        IAsyncOperation_IVectorView_PackageVolume **out )
{
    struct async_op_vols *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &vols_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &vols_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_vol_async_id );
    impl->view = view;
    if (view) IVectorView_PackageVolume_AddRef( view );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.Management.Deployment.PackageVolume
 * ========================================================================= */

struct package_volume
{
    IPackageVolume IPackageVolume_iface;
    IPackageVolume2 IPackageVolume2_iface;
    LONG ref;
    WCHAR mount_point[MAX_PATH];
    WCHAR name[MAX_PATH];
    WCHAR store_path[MAX_PATH];
    BOOL is_system;
    BOOL is_offline;
};

static inline struct package_volume *impl_from_IPackageVolume( IPackageVolume *iface )
{
    return CONTAINING_RECORD( iface, struct package_volume, IPackageVolume_iface );
}

static HRESULT WINAPI pkg_vol_QueryInterface( IPackageVolume *iface, REFIID iid, void **out )
{
    struct package_volume *impl = impl_from_IPackageVolume( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackageVolume ))
    {
        *out = &impl->IPackageVolume_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPackageVolume2 ))
    {
        *out = &impl->IPackageVolume2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_vol_AddRef( IPackageVolume *iface )
{
    return InterlockedIncrement( &impl_from_IPackageVolume( iface )->ref );
}

static ULONG WINAPI pkg_vol_Release( IPackageVolume *iface )
{
    struct package_volume *impl = impl_from_IPackageVolume( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pkg_vol_GetIids( IPackageVolume *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_POINTER;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IPackageVolume;
    arr[1] = IID_IPackageVolume2;
    *iids = arr;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI pkg_vol_GetRuntimeClassName( IPackageVolume *iface, HSTRING *name )
{
    return dup_wstr_hstr( RuntimeClass_Windows_Management_Deployment_PackageVolume, name );
}

static HRESULT WINAPI pkg_vol_GetTrustLevel( IPackageVolume *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pkg_vol_get_IsOffline( IPackageVolume *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackageVolume( iface )->is_offline;
    return S_OK;
}

static HRESULT WINAPI pkg_vol_get_IsSystemVolume( IPackageVolume *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackageVolume( iface )->is_system;
    return S_OK;
}

static HRESULT WINAPI pkg_vol_get_MountPoint( IPackageVolume *iface, HSTRING *v )
{
    return dup_wstr_hstr( impl_from_IPackageVolume( iface )->mount_point, v );
}

static HRESULT WINAPI pkg_vol_get_Name( IPackageVolume *iface, HSTRING *v )
{
    return dup_wstr_hstr( impl_from_IPackageVolume( iface )->name, v );
}

static HRESULT WINAPI pkg_vol_get_PackageStorePath( IPackageVolume *iface, HSTRING *v )
{
    return dup_wstr_hstr( impl_from_IPackageVolume( iface )->store_path, v );
}

static HRESULT WINAPI pkg_vol_get_SupportsHardLinks( IPackageVolume *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = TRUE;
    return S_OK;
}

static HRESULT WINAPI pkg_vol_FindPackages( IPackageVolume *iface, IVector_Package **val )
{
    return find_installed_packages( NULL, NULL, NULL, NULL, NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByNamePublisher( IPackageVolume *iface, HSTRING name, HSTRING pub, IVector_Package **val )
{
    return find_installed_packages( NULL, WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( pub, NULL ), NULL, NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByFamily( IPackageVolume *iface, HSTRING family, IVector_Package **val )
{
    return find_installed_packages( NULL, NULL, NULL, WindowsGetStringRawBuffer( family, NULL ), NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesWithTypes( IPackageVolume *iface, PackageTypes types, IVector_Package **val )
{
    return find_installed_packages( NULL, NULL, NULL, NULL, NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByNamePubWithTypes( IPackageVolume *iface, PackageTypes types, HSTRING name, HSTRING pub, IVector_Package **val )
{
    return find_installed_packages( NULL, WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( pub, NULL ), NULL, NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByFamilyWithTypes( IPackageVolume *iface, PackageTypes types, HSTRING family, IVector_Package **val )
{
    return find_installed_packages( NULL, NULL, NULL, WindowsGetStringRawBuffer( family, NULL ), NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackageByFullName( IPackageVolume *iface, HSTRING full_name, IVector_Package **val )
{
    return find_installed_packages( NULL, NULL, NULL, NULL, WindowsGetStringRawBuffer( full_name, NULL ), PackageTypes_All, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUser( IPackageVolume *iface, HSTRING sid, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL, NULL, NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUserNamePub( IPackageVolume *iface, HSTRING sid, HSTRING name, HSTRING pub, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ),
                                    WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( pub, NULL ), NULL, NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUserFamily( IPackageVolume *iface, HSTRING sid, HSTRING family, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL,
                                    WindowsGetStringRawBuffer( family, NULL ), NULL, PackageTypes_Main, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUserWithTypes( IPackageVolume *iface, HSTRING sid, PackageTypes types, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL, NULL, NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUserNamePubWithTypes( IPackageVolume *iface, HSTRING sid, PackageTypes types, HSTRING name, HSTRING pub, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ),
                                    WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( pub, NULL ), NULL, NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackagesByUserFamilyWithTypes( IPackageVolume *iface, HSTRING sid, PackageTypes types, HSTRING family, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL,
                                    WindowsGetStringRawBuffer( family, NULL ), NULL, types, val, NULL );
}

static HRESULT WINAPI pkg_vol_FindPackageByUserFullName( IPackageVolume *iface, HSTRING sid, HSTRING full_name, IVector_Package **val )
{
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL, NULL,
                                    WindowsGetStringRawBuffer( full_name, NULL ), PackageTypes_All, val, NULL );
}

static const IPackageVolumeVtbl pkg_vol_vtbl =
{
    pkg_vol_QueryInterface,
    pkg_vol_AddRef,
    pkg_vol_Release,
    pkg_vol_GetIids,
    pkg_vol_GetRuntimeClassName,
    pkg_vol_GetTrustLevel,
    pkg_vol_get_IsOffline,
    pkg_vol_get_IsSystemVolume,
    pkg_vol_get_MountPoint,
    pkg_vol_get_Name,
    pkg_vol_get_PackageStorePath,
    pkg_vol_get_SupportsHardLinks,
    pkg_vol_FindPackages,
    pkg_vol_FindPackagesByNamePublisher,
    pkg_vol_FindPackagesByFamily,
    pkg_vol_FindPackagesWithTypes,
    pkg_vol_FindPackagesByNamePubWithTypes,
    pkg_vol_FindPackagesByFamilyWithTypes,
    pkg_vol_FindPackageByFullName,
    pkg_vol_FindPackagesByUser,
    pkg_vol_FindPackagesByUserNamePub,
    pkg_vol_FindPackagesByUserFamily,
    pkg_vol_FindPackagesByUserWithTypes,
    pkg_vol_FindPackagesByUserNamePubWithTypes,
    pkg_vol_FindPackagesByUserFamilyWithTypes,
    pkg_vol_FindPackageByUserFullName,
};

DEFINE_IINSPECTABLE( pkg_vol2, IPackageVolume2, struct package_volume, IPackageVolume_iface );

static HRESULT WINAPI pkg_vol2_get_IsFullTrustPackageSupported( IPackageVolume2 *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = TRUE; return S_OK;
}

static HRESULT WINAPI pkg_vol2_get_IsAppxInstallSupported( IPackageVolume2 *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = TRUE; return S_OK;
}

static HRESULT WINAPI pkg_vol2_GetAvailableSpaceAsync( IPackageVolume2 *iface, IAsyncOperation_UINT64 **op )
{
    struct package_volume *impl = impl_from_IPackageVolume2( iface );
    ULARGE_INTEGER avail = { .QuadPart = 0 };

    if (!op) return E_POINTER;
    if (!GetDiskFreeSpaceExW( impl->mount_point, &avail, NULL, NULL ))
        avail.QuadPart = 0;
    return create_completed_uint64_async( avail.QuadPart, op );
}

static const IPackageVolume2Vtbl pkg_vol2_vtbl =
{
    pkg_vol2_QueryInterface,
    pkg_vol2_AddRef,
    pkg_vol2_Release,
    pkg_vol2_GetIids,
    pkg_vol2_GetRuntimeClassName,
    pkg_vol2_GetTrustLevel,
    pkg_vol2_get_IsFullTrustPackageSupported,
    pkg_vol2_get_IsAppxInstallSupported,
    pkg_vol2_GetAvailableSpaceAsync,
};

HRESULT create_package_volume_for_path( const WCHAR *store_path, IPackageVolume **out )
{
    struct package_volume *vol;

    if (!out) return E_POINTER;
    if (!(vol = calloc( 1, sizeof(*vol) ))) return E_OUTOFMEMORY;
    vol->IPackageVolume_iface.lpVtbl = &pkg_vol_vtbl;
    vol->IPackageVolume2_iface.lpVtbl = &pkg_vol2_vtbl;
    vol->ref = 1;

    if (store_path && store_path[0] && store_path[1] == ':')
    {
        swprintf( vol->mount_point, ARRAY_SIZE(vol->mount_point), L"%c:\\", store_path[0] );
        lstrcpynW( vol->store_path, store_path, ARRAY_SIZE(vol->store_path) );
        vol->is_system = (towupper( store_path[0] ) == L'C');
    }
    else
    {
        wcscpy( vol->mount_point, L"C:\\" );
        wcscpy( vol->store_path, L"C:\\Program Files\\WindowsApps" );
        vol->is_system = TRUE;
    }

    if (!GetVolumeNameForVolumeMountPointW( vol->mount_point, vol->name, ARRAY_SIZE(vol->name) ))
        wcscpy( vol->name, L"\\\\?\\Volume{00000000-0000-0000-0000-000000000001}\\" );

    *out = &vol->IPackageVolume_iface;
    return S_OK;
}

HRESULT create_default_package_volume( IPackageVolume **out )
{
    return create_package_volume_for_path( L"C:\\Program Files\\WindowsApps", out );
}

/* =========================================================================
 * PackageVolume collection (IVectorView<PackageVolume*> + IIterable<PackageVolume*>)
 * ========================================================================= */

struct vol_col_obj
{
    IVectorView_PackageVolume IVectorView_iface;
    IIterable_PackageVolume IIterable_iface;
    LONG ref;
    IPackageVolume *vol;
};

struct vol_iter_obj
{
    IIterator_PackageVolume IIterator_iface;
    LONG ref;
    IPackageVolume *vol;
    UINT32 pos;
};

static inline struct vol_col_obj *impl_from_IVectorView_Vol( IVectorView_PackageVolume *iface )
{
    return CONTAINING_RECORD( iface, struct vol_col_obj, IVectorView_iface );
}

static inline struct vol_iter_obj *impl_from_IIterator_Vol( IIterator_PackageVolume *iface )
{
    return CONTAINING_RECORD( iface, struct vol_iter_obj, IIterator_iface );
}

static HRESULT WINAPI vol_iter_QueryInterface( IIterator_PackageVolume *iface, REFIID iid, void **out )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_PackageVolume ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI vol_iter_AddRef( IIterator_PackageVolume *i ) { return InterlockedIncrement( &impl_from_IIterator_Vol( i )->ref ); }
static ULONG WINAPI vol_iter_Release( IIterator_PackageVolume *i )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->vol) IPackageVolume_Release( impl->vol ); free( impl ); }
    return ref;
}
static HRESULT WINAPI vol_iter_GetIids( IIterator_PackageVolume *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vol_iter_GetRuntimeClassName( IIterator_PackageVolume *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IIterator`1<Windows.Management.Deployment.PackageVolume>", n ); }
static HRESULT WINAPI vol_iter_GetTrustLevel( IIterator_PackageVolume *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI vol_iter_get_Current( IIterator_PackageVolume *i, IPackageVolume **val )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( i );
    if (!val) return E_POINTER;
    if (!impl->vol || impl->pos > 0) { *val = NULL; return E_BOUNDS; }
    *val = impl->vol;
    IPackageVolume_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI vol_iter_get_HasCurrent( IIterator_PackageVolume *i, boolean *val )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( i );
    if (!val) return E_POINTER;
    *val = (impl->vol != NULL && impl->pos == 0);
    return S_OK;
}

static HRESULT WINAPI vol_iter_MoveNext( IIterator_PackageVolume *i, boolean *val )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( i );
    if (!val) return E_POINTER;
    if (impl->vol && impl->pos == 0) impl->pos = 1;
    *val = FALSE;
    return S_OK;
}

static HRESULT WINAPI vol_iter_GetMany( IIterator_PackageVolume *i, UINT32 cap, IPackageVolume **items, UINT32 *actual )
{
    struct vol_iter_obj *impl = impl_from_IIterator_Vol( i );
    if (!actual) return E_POINTER;
    if (cap > 0 && impl->vol && impl->pos == 0)
    {
        items[0] = impl->vol;
        IPackageVolume_AddRef( items[0] );
        impl->pos = 1;
        *actual = 1;
        return S_OK;
    }
    *actual = 0;
    return S_OK;
}

static const IIterator_PackageVolumeVtbl vol_iter_vtbl =
{
    vol_iter_QueryInterface, vol_iter_AddRef, vol_iter_Release,
    vol_iter_GetIids, vol_iter_GetRuntimeClassName, vol_iter_GetTrustLevel,
    vol_iter_get_Current, vol_iter_get_HasCurrent, vol_iter_MoveNext, vol_iter_GetMany,
};

static HRESULT WINAPI vol_col_QueryInterface( IVectorView_PackageVolume *iface, REFIID iid, void **out )
{
    struct vol_col_obj *impl = impl_from_IVectorView_Vol( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_PackageVolume ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_PackageVolume ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI vol_col_AddRef( IVectorView_PackageVolume *i ) { return InterlockedIncrement( &impl_from_IVectorView_Vol( i )->ref ); }
static ULONG WINAPI vol_col_Release( IVectorView_PackageVolume *i )
{
    struct vol_col_obj *impl = impl_from_IVectorView_Vol( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->vol) IPackageVolume_Release( impl->vol ); free( impl ); }
    return ref;
}
static HRESULT WINAPI vol_col_GetIids( IVectorView_PackageVolume *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI vol_col_GetRuntimeClassName( IVectorView_PackageVolume *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IVectorView`1<Windows.Management.Deployment.PackageVolume>", n ); }
static HRESULT WINAPI vol_col_GetTrustLevel( IVectorView_PackageVolume *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI vol_col_GetAt( IVectorView_PackageVolume *i, UINT32 idx, IPackageVolume **val )
{
    struct vol_col_obj *impl = impl_from_IVectorView_Vol( i );
    if (!val) return E_POINTER;
    if (idx != 0 || !impl->vol) { *val = NULL; return E_BOUNDS; }
    *val = impl->vol;
    IPackageVolume_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI vol_col_get_Size( IVectorView_PackageVolume *i, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = impl_from_IVectorView_Vol( i )->vol ? 1 : 0;
    return S_OK;
}

static HRESULT WINAPI vol_col_IndexOf( IVectorView_PackageVolume *i, IPackageVolume *val, UINT32 *idx, boolean *found )
{
    struct vol_col_obj *impl = impl_from_IVectorView_Vol( i );
    if (!idx || !found) return E_POINTER;
    *idx = 0;
    *found = (val != NULL && val == impl->vol);
    return S_OK;
}

static HRESULT WINAPI vol_col_GetMany( IVectorView_PackageVolume *i, UINT32 start, UINT32 cap, IPackageVolume **items, UINT32 *actual )
{
    struct vol_col_obj *impl = impl_from_IVectorView_Vol( i );
    if (!actual) return E_POINTER;
    if (start == 0 && cap > 0 && impl->vol)
    {
        items[0] = impl->vol;
        IPackageVolume_AddRef( items[0] );
        *actual = 1;
        return S_OK;
    }
    *actual = 0;
    return S_OK;
}

static const IVectorView_PackageVolumeVtbl vol_col_view_vtbl =
{
    vol_col_QueryInterface, vol_col_AddRef, vol_col_Release,
    vol_col_GetIids, vol_col_GetRuntimeClassName, vol_col_GetTrustLevel,
    vol_col_GetAt, vol_col_get_Size, vol_col_IndexOf, vol_col_GetMany,
};

DEFINE_IINSPECTABLE_( vol_col_iter, IIterable_PackageVolume, struct vol_col_obj,
                      impl_from_IIterable_Vol, IIterable_iface, &impl->IVectorView_iface );

static HRESULT WINAPI vol_col_iter_First( IIterable_PackageVolume *iface, IIterator_PackageVolume **out )
{
    struct vol_col_obj *impl = impl_from_IIterable_Vol( iface );
    struct vol_iter_obj *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &vol_iter_vtbl;
    it->ref = 1;
    it->vol = impl->vol;
    if (it->vol) IPackageVolume_AddRef( it->vol );
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_PackageVolumeVtbl vol_col_iter_vtbl =
{
    vol_col_iter_QueryInterface, vol_col_iter_AddRef, vol_col_iter_Release,
    vol_col_iter_GetIids, vol_col_iter_GetRuntimeClassName, vol_col_iter_GetTrustLevel,
    vol_col_iter_First,
};

HRESULT create_package_volumes_collection( IIterable_PackageVolume **iter_out,
                                           IVectorView_PackageVolume **view_out )
{
    struct vol_col_obj *col;
    HRESULT hr;

    if (iter_out) *iter_out = NULL;
    if (view_out) *view_out = NULL;
    if (!(col = calloc( 1, sizeof(*col) ))) return E_OUTOFMEMORY;
    col->IVectorView_iface.lpVtbl = &vol_col_view_vtbl;
    col->IIterable_iface.lpVtbl = &vol_col_iter_vtbl;
    col->ref = 1;
    if (FAILED( hr = create_default_package_volume( &col->vol ) ))
    {
        free( col );
        return hr;
    }

    if (iter_out) { *iter_out = &col->IIterable_iface; IIterable_PackageVolume_AddRef( *iter_out ); }
    if (view_out) { *view_out = &col->IVectorView_iface; IVectorView_PackageVolume_AddRef( *view_out ); }
    IVectorView_PackageVolume_Release( &col->IVectorView_iface );
    return S_OK;
}

/* =========================================================================
 * IVector<Uri*> / IVectorView<Uri*> / IIterable<Uri*> / IIterator<Uri*>
 * ========================================================================= */

struct uri_vec
{
    IVector_Uri IVector_iface;
    IVectorView_Uri IVectorView_iface;
    IIterable_Uri IIterable_iface;
    LONG ref;
    IUriRuntimeClass **items;
    UINT32 count, cap;
};

struct uri_iter
{
    IIterator_Uri IIterator_iface;
    LONG ref;
    struct uri_vec *vec;
    UINT32 pos;
};

static inline struct uri_vec *impl_from_IVector_Uri( IVector_Uri *i ) { return CONTAINING_RECORD( i, struct uri_vec, IVector_iface ); }
static inline struct uri_iter *impl_from_IIterator_Uri( IIterator_Uri *i ) { return CONTAINING_RECORD( i, struct uri_iter, IIterator_iface ); }

static HRESULT WINAPI uri_iter_QI( IIterator_Uri *i, REFIID iid, void **out )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_Uri ))
    { *out = &impl->IIterator_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI uri_iter_AddRef( IIterator_Uri *i ) { return InterlockedIncrement( &impl_from_IIterator_Uri( i )->ref ); }
static ULONG WINAPI uri_iter_Release( IIterator_Uri *i )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { IVector_Uri_Release( &impl->vec->IVector_iface ); free( impl ); }
    return ref;
}
static HRESULT WINAPI uri_iter_GetIids( IIterator_Uri *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI uri_iter_GetRuntimeClassName( IIterator_Uri *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Uri>", n ); }
static HRESULT WINAPI uri_iter_GetTrustLevel( IIterator_Uri *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI uri_iter_get_Current( IIterator_Uri *i, IUriRuntimeClass **v )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    if (!v) return E_POINTER;
    if (impl->pos >= impl->vec->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->vec->items[impl->pos];
    IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI uri_iter_get_HasCurrent( IIterator_Uri *i, boolean *v )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    if (!v) return E_POINTER;
    *v = (impl->pos < impl->vec->count);
    return S_OK;
}
static HRESULT WINAPI uri_iter_MoveNext( IIterator_Uri *i, boolean *v )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    if (!v) return E_POINTER;
    if (impl->pos < impl->vec->count) impl->pos++;
    *v = (impl->pos < impl->vec->count);
    return S_OK;
}
static HRESULT WINAPI uri_iter_GetMany( IIterator_Uri *i, UINT32 cap, IUriRuntimeClass **items, UINT32 *actual )
{
    struct uri_iter *impl = impl_from_IIterator_Uri( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->pos < impl->vec->count)
    {
        items[n] = impl->vec->items[impl->pos++];
        IUriRuntimeClass_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_UriVtbl uri_iter_vtbl =
{
    uri_iter_QI, uri_iter_AddRef, uri_iter_Release,
    uri_iter_GetIids, uri_iter_GetRuntimeClassName, uri_iter_GetTrustLevel,
    uri_iter_get_Current, uri_iter_get_HasCurrent, uri_iter_MoveNext, uri_iter_GetMany,
};

static HRESULT WINAPI uri_vec_QI( IVector_Uri *i, REFIID iid, void **out )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVector_Uri ))
    { *out = &impl->IVector_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IVectorView_Uri )) { *out = &impl->IVectorView_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_Uri )) { *out = &impl->IIterable_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI uri_vec_AddRef( IVector_Uri *i ) { return InterlockedIncrement( &impl_from_IVector_Uri( i )->ref ); }
static ULONG WINAPI uri_vec_Release( IVector_Uri *i )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUriRuntimeClass_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI uri_vec_GetIids( IVector_Uri *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI uri_vec_GetRuntimeClassName( IVector_Uri *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IVector`1<Windows.Foundation.Uri>", n ); }
static HRESULT WINAPI uri_vec_GetTrustLevel( IVector_Uri *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI uri_vec_GetAt( IVector_Uri *i, UINT32 idx, IUriRuntimeClass **v )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[idx];
    if (*v) IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI uri_vec_get_Size( IVector_Uri *i, UINT32 *s ) { if (!s) return E_POINTER; *s = impl_from_IVector_Uri( i )->count; return S_OK; }
static HRESULT WINAPI uri_vec_GetView( IVector_Uri *i, IVectorView_Uri **v )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (!v) return E_POINTER;
    *v = &impl->IVectorView_iface;
    IVectorView_Uri_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI uri_vec_IndexOf( IVector_Uri *i, IUriRuntimeClass *val, UINT32 *idx, boolean *found )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    UINT32 k;
    if (!idx || !found) return E_POINTER;
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }
    *idx = 0; *found = FALSE; return S_OK;
}
static HRESULT WINAPI uri_vec_SetAt( IVector_Uri *i, UINT32 idx, IUriRuntimeClass *val )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (val) IUriRuntimeClass_AddRef( val );
    if (impl->items[idx]) IUriRuntimeClass_Release( impl->items[idx] );
    impl->items[idx] = val;
    return S_OK;
}
static HRESULT WINAPI uri_vec_InsertAt( IVector_Uri *i, UINT32 idx, IUriRuntimeClass *val )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        IUriRuntimeClass **na = realloc( impl->items, ncap * sizeof(*na) );
        if (!na) return E_OUTOFMEMORY;
        impl->items = na; impl->cap = ncap;
    }
    if (idx < impl->count) memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    if (val) IUriRuntimeClass_AddRef( val );
    impl->count++;
    return S_OK;
}
static HRESULT WINAPI uri_vec_RemoveAt( IVector_Uri *i, UINT32 idx )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IUriRuntimeClass_Release( impl->items[idx] );
    if (idx + 1 < impl->count) memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    return S_OK;
}
static HRESULT WINAPI uri_vec_Append( IVector_Uri *i, IUriRuntimeClass *val ) { return uri_vec_InsertAt( i, impl_from_IVector_Uri( i )->count, val ); }
static HRESULT WINAPI uri_vec_RemoveAtEnd( IVector_Uri *i ) { struct uri_vec *impl = impl_from_IVector_Uri( i ); return impl->count ? uri_vec_RemoveAt( i, impl->count - 1 ) : E_BOUNDS; }
static HRESULT WINAPI uri_vec_Clear( IVector_Uri *i )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IUriRuntimeClass_Release( impl->items[k] );
    impl->count = 0;
    return S_OK;
}
static HRESULT WINAPI uri_vec_GetMany( IVector_Uri *i, UINT32 start, UINT32 cap, IUriRuntimeClass **items, UINT32 *actual )
{
    struct uri_vec *impl = impl_from_IVector_Uri( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IUriRuntimeClass_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI uri_vec_ReplaceAll( IVector_Uri *i, UINT32 count, IUriRuntimeClass **items )
{
    UINT32 k; HRESULT hr;
    uri_vec_Clear( i );
    for (k = 0; k < count; k++) if (FAILED( hr = uri_vec_Append( i, items[k] ) )) return hr;
    return S_OK;
}
static const IVector_UriVtbl uri_vec_vtbl =
{
    uri_vec_QI, uri_vec_AddRef, uri_vec_Release,
    uri_vec_GetIids, uri_vec_GetRuntimeClassName, uri_vec_GetTrustLevel,
    uri_vec_GetAt, uri_vec_get_Size, uri_vec_GetView, uri_vec_IndexOf,
    uri_vec_SetAt, uri_vec_InsertAt, uri_vec_RemoveAt, uri_vec_Append,
    uri_vec_RemoveAtEnd, uri_vec_Clear, uri_vec_GetMany, uri_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_( uri_view, IVectorView_Uri, struct uri_vec, impl_from_IVectorView_Uri, IVectorView_iface, &impl->IVector_iface );
static HRESULT WINAPI uri_view_GetAt( IVectorView_Uri *i, UINT32 idx, IUriRuntimeClass **v ) { return uri_vec_GetAt( &impl_from_IVectorView_Uri( i )->IVector_iface, idx, v ); }
static HRESULT WINAPI uri_view_get_Size( IVectorView_Uri *i, UINT32 *s ) { return uri_vec_get_Size( &impl_from_IVectorView_Uri( i )->IVector_iface, s ); }
static HRESULT WINAPI uri_view_IndexOf( IVectorView_Uri *i, IUriRuntimeClass *v, UINT32 *idx, boolean *f ) { return uri_vec_IndexOf( &impl_from_IVectorView_Uri( i )->IVector_iface, v, idx, f ); }
static HRESULT WINAPI uri_view_GetMany( IVectorView_Uri *i, UINT32 st, UINT32 c, IUriRuntimeClass **it, UINT32 *a ) { return uri_vec_GetMany( &impl_from_IVectorView_Uri( i )->IVector_iface, st, c, it, a ); }
static const IVectorView_UriVtbl uri_view_vtbl =
{
    uri_view_QueryInterface, uri_view_AddRef, uri_view_Release,
    uri_view_GetIids, uri_view_GetRuntimeClassName, uri_view_GetTrustLevel,
    uri_view_GetAt, uri_view_get_Size, uri_view_IndexOf, uri_view_GetMany,
};

DEFINE_IINSPECTABLE_( uri_iterable, IIterable_Uri, struct uri_vec, impl_from_IIterable_Uri, IIterable_iface, &impl->IVector_iface );
static HRESULT WINAPI uri_iterable_First( IIterable_Uri *i, IIterator_Uri **out )
{
    struct uri_vec *vec = impl_from_IIterable_Uri( i );
    struct uri_iter *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &uri_iter_vtbl;
    it->ref = 1;
    it->vec = vec;
    IVector_Uri_AddRef( &vec->IVector_iface );
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_UriVtbl uri_iterable_vtbl =
{
    uri_iterable_QueryInterface, uri_iterable_AddRef, uri_iterable_Release,
    uri_iterable_GetIids, uri_iterable_GetRuntimeClassName, uri_iterable_GetTrustLevel,
    uri_iterable_First,
};

static HRESULT create_uri_vector( IVector_Uri **out )
{
    struct uri_vec *vec = calloc( 1, sizeof(*vec) );
    if (!vec) return E_OUTOFMEMORY;
    vec->IVector_iface.lpVtbl = &uri_vec_vtbl;
    vec->IVectorView_iface.lpVtbl = &uri_view_vtbl;
    vec->IIterable_iface.lpVtbl = &uri_iterable_vtbl;
    vec->ref = 1;
    *out = &vec->IVector_iface;
    return S_OK;
}

/* =========================================================================
 * IVector<HSTRING> / IVectorView<HSTRING> / IIterable<HSTRING>
 * ========================================================================= */

struct hstr_vec
{
    IVector_HSTRING IVector_iface;
    IVectorView_HSTRING IVectorView_iface;
    IIterable_HSTRING IIterable_iface;
    LONG ref;
    HSTRING *items;
    UINT32 count, cap;
};

struct hstr_iter
{
    IIterator_HSTRING IIterator_iface;
    LONG ref;
    struct hstr_vec *vec;
    UINT32 pos;
};

static inline struct hstr_vec *impl_from_IVector_HSTR( IVector_HSTRING *i ) { return CONTAINING_RECORD( i, struct hstr_vec, IVector_iface ); }
static inline struct hstr_iter *impl_from_IIterator_HSTR( IIterator_HSTRING *i ) { return CONTAINING_RECORD( i, struct hstr_iter, IIterator_iface ); }

static HRESULT WINAPI hstr_iter_QI( IIterator_HSTRING *i, REFIID iid, void **out )
{
    struct hstr_iter *impl = impl_from_IIterator_HSTR( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_HSTRING ))
    { *out = &impl->IIterator_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI hstr_iter_AddRef( IIterator_HSTRING *i ) { return InterlockedIncrement( &impl_from_IIterator_HSTR( i )->ref ); }
static ULONG WINAPI hstr_iter_Release( IIterator_HSTRING *i )
{
    struct hstr_iter *impl = impl_from_IIterator_HSTR( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { IVector_HSTRING_Release( &impl->vec->IVector_iface ); free( impl ); }
    return ref;
}
static HRESULT WINAPI hstr_iter_GetIids( IIterator_HSTRING *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI hstr_iter_GetRuntimeClassName( IIterator_HSTRING *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IIterator`1<String>", n ); }
static HRESULT WINAPI hstr_iter_GetTrustLevel( IIterator_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI hstr_iter_get_Current( IIterator_HSTRING *i, HSTRING *v )
{
    struct hstr_iter *impl = impl_from_IIterator_HSTR( i );
    if (!v) return E_POINTER;
    if (impl->pos >= impl->vec->count) { *v = NULL; return E_BOUNDS; }
    return WindowsDuplicateString( impl->vec->items[impl->pos], v );
}
static HRESULT WINAPI hstr_iter_get_HasCurrent( IIterator_HSTRING *i, boolean *v )
{
    if (!v) return E_POINTER; *v = (impl_from_IIterator_HSTR( i )->pos < impl_from_IIterator_HSTR( i )->vec->count); return S_OK;
}
static HRESULT WINAPI hstr_iter_MoveNext( IIterator_HSTRING *i, boolean *v )
{
    struct hstr_iter *impl = impl_from_IIterator_HSTR( i );
    if (!v) return E_POINTER;
    if (impl->pos < impl->vec->count) impl->pos++;
    *v = (impl->pos < impl->vec->count);
    return S_OK;
}
static HRESULT WINAPI hstr_iter_GetMany( IIterator_HSTRING *i, UINT32 cap, HSTRING *items, UINT32 *actual )
{
    struct hstr_iter *impl = impl_from_IIterator_HSTR( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->pos < impl->vec->count)
    {
        WindowsDuplicateString( impl->vec->items[impl->pos++], &items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_HSTRINGVtbl hstr_iter_vtbl =
{
    hstr_iter_QI, hstr_iter_AddRef, hstr_iter_Release,
    hstr_iter_GetIids, hstr_iter_GetRuntimeClassName, hstr_iter_GetTrustLevel,
    hstr_iter_get_Current, hstr_iter_get_HasCurrent, hstr_iter_MoveNext, hstr_iter_GetMany,
};

static HRESULT WINAPI hstr_vec_QI( IVector_HSTRING *i, REFIID iid, void **out )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVector_HSTRING ))
    { *out = &impl->IVector_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IVectorView_HSTRING )) { *out = &impl->IVectorView_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_HSTRING )) { *out = &impl->IIterable_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI hstr_vec_AddRef( IVector_HSTRING *i ) { return InterlockedIncrement( &impl_from_IVector_HSTR( i )->ref ); }
static ULONG WINAPI hstr_vec_Release( IVector_HSTRING *i )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) WindowsDeleteString( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI hstr_vec_GetIids( IVector_HSTRING *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI hstr_vec_GetRuntimeClassName( IVector_HSTRING *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IVector`1<String>", n ); }
static HRESULT WINAPI hstr_vec_GetTrustLevel( IVector_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI hstr_vec_GetAt( IVector_HSTRING *i, UINT32 idx, HSTRING *v )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) { *v = NULL; return E_BOUNDS; }
    return WindowsDuplicateString( impl->items[idx], v );
}
static HRESULT WINAPI hstr_vec_get_Size( IVector_HSTRING *i, UINT32 *s ) { if (!s) return E_POINTER; *s = impl_from_IVector_HSTR( i )->count; return S_OK; }
static HRESULT WINAPI hstr_vec_GetView( IVector_HSTRING *i, IVectorView_HSTRING **v )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    if (!v) return E_POINTER;
    *v = &impl->IVectorView_iface;
    IVectorView_HSTRING_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI hstr_vec_IndexOf( IVector_HSTRING *i, HSTRING val, UINT32 *idx, boolean *found )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    UINT32 k;
    INT32 cmp;
    if (!idx || !found) return E_POINTER;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED( WindowsCompareStringOrdinal( impl->items[k], val, &cmp ) ) && cmp == 0)
        { *idx = k; *found = TRUE; return S_OK; }
    }
    *idx = 0; *found = FALSE; return S_OK;
}
static HRESULT WINAPI hstr_vec_SetAt( IVector_HSTRING *i, UINT32 idx, HSTRING val )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    HSTRING dup = NULL;
    if (idx >= impl->count) return E_BOUNDS;
    WindowsDuplicateString( val, &dup );
    WindowsDeleteString( impl->items[idx] );
    impl->items[idx] = dup;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_InsertAt( IVector_HSTRING *i, UINT32 idx, HSTRING val )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    HSTRING dup = NULL;
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        HSTRING *na = realloc( impl->items, ncap * sizeof(*na) );
        if (!na) return E_OUTOFMEMORY;
        impl->items = na; impl->cap = ncap;
    }
    WindowsDuplicateString( val, &dup );
    if (idx < impl->count) memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = dup;
    impl->count++;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_RemoveAt( IVector_HSTRING *i, UINT32 idx )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    if (idx >= impl->count) return E_BOUNDS;
    WindowsDeleteString( impl->items[idx] );
    if (idx + 1 < impl->count) memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_Append( IVector_HSTRING *i, HSTRING val ) { return hstr_vec_InsertAt( i, impl_from_IVector_HSTR( i )->count, val ); }
static HRESULT WINAPI hstr_vec_RemoveAtEnd( IVector_HSTRING *i ) { struct hstr_vec *impl = impl_from_IVector_HSTR( i ); return impl->count ? hstr_vec_RemoveAt( i, impl->count - 1 ) : E_BOUNDS; }
static HRESULT WINAPI hstr_vec_Clear( IVector_HSTRING *i )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++) WindowsDeleteString( impl->items[k] );
    impl->count = 0;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_GetMany( IVector_HSTRING *i, UINT32 start, UINT32 cap, HSTRING *items, UINT32 *actual )
{
    struct hstr_vec *impl = impl_from_IVector_HSTR( i );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        WindowsDuplicateString( impl->items[start + n], &items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI hstr_vec_ReplaceAll( IVector_HSTRING *i, UINT32 count, HSTRING *items )
{
    UINT32 k; HRESULT hr;
    hstr_vec_Clear( i );
    for (k = 0; k < count; k++) if (FAILED( hr = hstr_vec_Append( i, items[k] ) )) return hr;
    return S_OK;
}
static const IVector_HSTRINGVtbl hstr_vec_vtbl =
{
    hstr_vec_QI, hstr_vec_AddRef, hstr_vec_Release,
    hstr_vec_GetIids, hstr_vec_GetRuntimeClassName, hstr_vec_GetTrustLevel,
    hstr_vec_GetAt, hstr_vec_get_Size, hstr_vec_GetView, hstr_vec_IndexOf,
    hstr_vec_SetAt, hstr_vec_InsertAt, hstr_vec_RemoveAt, hstr_vec_Append,
    hstr_vec_RemoveAtEnd, hstr_vec_Clear, hstr_vec_GetMany, hstr_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_( hstr_view, IVectorView_HSTRING, struct hstr_vec, impl_from_IVectorView_HSTR, IVectorView_iface, &impl->IVector_iface );
static HRESULT WINAPI hstr_view_GetAt( IVectorView_HSTRING *i, UINT32 idx, HSTRING *v ) { return hstr_vec_GetAt( &impl_from_IVectorView_HSTR( i )->IVector_iface, idx, v ); }
static HRESULT WINAPI hstr_view_get_Size( IVectorView_HSTRING *i, UINT32 *s ) { return hstr_vec_get_Size( &impl_from_IVectorView_HSTR( i )->IVector_iface, s ); }
static HRESULT WINAPI hstr_view_IndexOf( IVectorView_HSTRING *i, HSTRING v, UINT32 *idx, boolean *f ) { return hstr_vec_IndexOf( &impl_from_IVectorView_HSTR( i )->IVector_iface, v, idx, f ); }
static HRESULT WINAPI hstr_view_GetMany( IVectorView_HSTRING *i, UINT32 st, UINT32 c, HSTRING *it, UINT32 *a ) { return hstr_vec_GetMany( &impl_from_IVectorView_HSTR( i )->IVector_iface, st, c, it, a ); }
static const IVectorView_HSTRINGVtbl hstr_view_vtbl =
{
    hstr_view_QueryInterface, hstr_view_AddRef, hstr_view_Release,
    hstr_view_GetIids, hstr_view_GetRuntimeClassName, hstr_view_GetTrustLevel,
    hstr_view_GetAt, hstr_view_get_Size, hstr_view_IndexOf, hstr_view_GetMany,
};

DEFINE_IINSPECTABLE_( hstr_iterable, IIterable_HSTRING, struct hstr_vec, impl_from_IIterable_HSTR, IIterable_iface, &impl->IVector_iface );
static HRESULT WINAPI hstr_iterable_First( IIterable_HSTRING *i, IIterator_HSTRING **out )
{
    struct hstr_vec *vec = impl_from_IIterable_HSTR( i );
    struct hstr_iter *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &hstr_iter_vtbl;
    it->ref = 1;
    it->vec = vec;
    IVector_HSTRING_AddRef( &vec->IVector_iface );
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_HSTRINGVtbl hstr_iterable_vtbl =
{
    hstr_iterable_QueryInterface, hstr_iterable_AddRef, hstr_iterable_Release,
    hstr_iterable_GetIids, hstr_iterable_GetRuntimeClassName, hstr_iterable_GetTrustLevel,
    hstr_iterable_First,
};

static HRESULT create_hstr_vector( IVector_HSTRING **out )
{
    struct hstr_vec *vec = calloc( 1, sizeof(*vec) );
    if (!vec) return E_OUTOFMEMORY;
    vec->IVector_iface.lpVtbl = &hstr_vec_vtbl;
    vec->IVectorView_iface.lpVtbl = &hstr_view_vtbl;
    vec->IIterable_iface.lpVtbl = &hstr_iterable_vtbl;
    vec->ref = 1;
    *out = &vec->IVector_iface;
    return S_OK;
}

/* =========================================================================
 * IMap<Uri*, HSTRING> (for IAddPackageOptions2::ExpectedDigests)
 * ========================================================================= */

struct uri_hstr_entry
{
    IUriRuntimeClass *key;
    HSTRING val;
};

struct uri_hstr_map
{
    IMap_Uri_HSTRING IMap_iface;
    IMapView_Uri_HSTRING IMapView_iface;
    LONG ref;
    struct uri_hstr_entry *entries;
    UINT32 count, cap;
};

static inline struct uri_hstr_map *impl_from_IMap_UH( IMap_Uri_HSTRING *i ) { return CONTAINING_RECORD( i, struct uri_hstr_map, IMap_iface ); }

static BOOL uri_keys_equal( IUriRuntimeClass *a, IUriRuntimeClass *b )
{
    HSTRING sa = NULL, sb = NULL;
    INT32 cmp = -1;
    if (a == b) return TRUE;
    if (!a || !b) return FALSE;
    if (SUCCEEDED( IUriRuntimeClass_get_AbsoluteUri( a, &sa ) ) &&
        SUCCEEDED( IUriRuntimeClass_get_AbsoluteUri( b, &sb ) ))
        WindowsCompareStringOrdinal( sa, sb, &cmp );
    if (sa) WindowsDeleteString( sa );
    if (sb) WindowsDeleteString( sb );
    return cmp == 0;
}

static HRESULT WINAPI uh_map_QI( IMap_Uri_HSTRING *i, REFIID iid, void **out )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IMap_Uri_HSTRING ))
    { *out = &impl->IMap_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMapView_Uri_HSTRING ))
    { *out = &impl->IMapView_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI uh_map_AddRef( IMap_Uri_HSTRING *i ) { return InterlockedIncrement( &impl_from_IMap_UH( i )->ref ); }
static ULONG WINAPI uh_map_Release( IMap_Uri_HSTRING *i )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++)
        {
            if (impl->entries[k].key) IUriRuntimeClass_Release( impl->entries[k].key );
            WindowsDeleteString( impl->entries[k].val );
        }
        free( impl->entries );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI uh_map_GetIids( IMap_Uri_HSTRING *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI uh_map_GetRuntimeClassName( IMap_Uri_HSTRING *i, HSTRING *n ) { return dup_wstr_hstr( L"Windows.Foundation.Collections.IMap`2<Windows.Foundation.Uri, String>", n ); }
static HRESULT WINAPI uh_map_GetTrustLevel( IMap_Uri_HSTRING *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI uh_map_Lookup( IMap_Uri_HSTRING *i, IUriRuntimeClass *key, HSTRING *val )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    UINT32 k;
    if (!val) return E_POINTER;
    *val = NULL;
    for (k = 0; k < impl->count; k++)
        if (uri_keys_equal( impl->entries[k].key, key ))
            return WindowsDuplicateString( impl->entries[k].val, val );
    return E_BOUNDS;
}
static HRESULT WINAPI uh_map_get_Size( IMap_Uri_HSTRING *i, UINT32 *s ) { if (!s) return E_POINTER; *s = impl_from_IMap_UH( i )->count; return S_OK; }
static HRESULT WINAPI uh_map_HasKey( IMap_Uri_HSTRING *i, IUriRuntimeClass *key, boolean *found )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    UINT32 k;
    if (!found) return E_POINTER;
    for (k = 0; k < impl->count; k++)
        if (uri_keys_equal( impl->entries[k].key, key )) { *found = TRUE; return S_OK; }
    *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI uh_map_GetView( IMap_Uri_HSTRING *i, IMapView_Uri_HSTRING **view )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    if (!view) return E_POINTER;
    *view = &impl->IMapView_iface;
    IMapView_Uri_HSTRING_AddRef( *view );
    return S_OK;
}
static HRESULT WINAPI uh_map_Insert( IMap_Uri_HSTRING *i, IUriRuntimeClass *key, HSTRING val, boolean *replaced )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    UINT32 k;
    HSTRING dup = NULL;
    WindowsDuplicateString( val, &dup );
    for (k = 0; k < impl->count; k++)
    {
        if (uri_keys_equal( impl->entries[k].key, key ))
        {
            WindowsDeleteString( impl->entries[k].val );
            impl->entries[k].val = dup;
            if (replaced) *replaced = TRUE;
            return S_OK;
        }
    }
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 8;
        struct uri_hstr_entry *na = realloc( impl->entries, ncap * sizeof(*na) );
        if (!na) { WindowsDeleteString( dup ); return E_OUTOFMEMORY; }
        impl->entries = na; impl->cap = ncap;
    }
    impl->entries[impl->count].key = key;
    if (key) IUriRuntimeClass_AddRef( key );
    impl->entries[impl->count].val = dup;
    impl->count++;
    if (replaced) *replaced = FALSE;
    return S_OK;
}
static HRESULT WINAPI uh_map_Remove( IMap_Uri_HSTRING *i, IUriRuntimeClass *key )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++)
    {
        if (uri_keys_equal( impl->entries[k].key, key ))
        {
            if (impl->entries[k].key) IUriRuntimeClass_Release( impl->entries[k].key );
            WindowsDeleteString( impl->entries[k].val );
            if (k + 1 < impl->count)
                memmove( &impl->entries[k], &impl->entries[k + 1], (impl->count - k - 1) * sizeof(*impl->entries) );
            impl->count--;
            return S_OK;
        }
    }
    return E_BOUNDS;
}
static HRESULT WINAPI uh_map_Clear( IMap_Uri_HSTRING *i )
{
    struct uri_hstr_map *impl = impl_from_IMap_UH( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->entries[k].key) IUriRuntimeClass_Release( impl->entries[k].key );
        WindowsDeleteString( impl->entries[k].val );
    }
    impl->count = 0;
    return S_OK;
}
static const IMap_Uri_HSTRINGVtbl uh_map_vtbl =
{
    uh_map_QI, uh_map_AddRef, uh_map_Release,
    uh_map_GetIids, uh_map_GetRuntimeClassName, uh_map_GetTrustLevel,
    uh_map_Lookup, uh_map_get_Size, uh_map_HasKey, uh_map_GetView,
    uh_map_Insert, uh_map_Remove, uh_map_Clear,
};

DEFINE_IINSPECTABLE_( uh_mapview, IMapView_Uri_HSTRING, struct uri_hstr_map, impl_from_IMapView_UH, IMapView_iface, &impl->IMap_iface );
static HRESULT WINAPI uh_mapview_Lookup( IMapView_Uri_HSTRING *i, IUriRuntimeClass *k, HSTRING *v ) { return uh_map_Lookup( &impl_from_IMapView_UH( i )->IMap_iface, k, v ); }
static HRESULT WINAPI uh_mapview_get_Size( IMapView_Uri_HSTRING *i, UINT32 *s ) { return uh_map_get_Size( &impl_from_IMapView_UH( i )->IMap_iface, s ); }
static HRESULT WINAPI uh_mapview_HasKey( IMapView_Uri_HSTRING *i, IUriRuntimeClass *k, boolean *f ) { return uh_map_HasKey( &impl_from_IMapView_UH( i )->IMap_iface, k, f ); }
static HRESULT WINAPI uh_mapview_Split( IMapView_Uri_HSTRING *i, IMapView_Uri_HSTRING **f, IMapView_Uri_HSTRING **s ) { if (f) *f = NULL; if (s) *s = NULL; return S_OK; }
static const IMapView_Uri_HSTRINGVtbl uh_mapview_vtbl =
{
    uh_mapview_QueryInterface, uh_mapview_AddRef, uh_mapview_Release,
    uh_mapview_GetIids, uh_mapview_GetRuntimeClassName, uh_mapview_GetTrustLevel,
    uh_mapview_Lookup, uh_mapview_get_Size, uh_mapview_HasKey, uh_mapview_Split,
};

static HRESULT create_uri_hstr_map( IMap_Uri_HSTRING **out )
{
    struct uri_hstr_map *m = calloc( 1, sizeof(*m) );
    if (!m) return E_OUTOFMEMORY;
    m->IMap_iface.lpVtbl = &uh_map_vtbl;
    m->IMapView_iface.lpVtbl = &uh_mapview_vtbl;
    m->ref = 1;
    *out = &m->IMap_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.Management.Deployment.AddPackageOptions
 * ========================================================================= */

struct add_pkg_opts
{
    IAddPackageOptions IAddPackageOptions_iface;
    IAddPackageOptions2 IAddPackageOptions2_iface;
    IAddPackageOptions3 IAddPackageOptions3_iface;
    LONG ref;
    IVector_Uri *dep_uris;
    IPackageVolume *target_vol;
    IVector_HSTRING *opt_families;
    IVector_Uri *opt_uris;
    IVector_Uri *rel_uris;
    IUriRuntimeClass *ext_loc_uri;
    IMap_Uri_HSTRING *expected_digests;
    StubPackageOption stub_opt;
    PackageOperationPriority priority;
    boolean dev_mode, force_app_shutdown, force_target_shutdown, force_update;
    boolean install_all_res, req_content_only, retain_files, stage_in_place;
    boolean allow_unsigned, defer_reg, limit_existing;
};

static inline struct add_pkg_opts *impl_from_IAddPackageOptions( IAddPackageOptions *i )
{
    return CONTAINING_RECORD( i, struct add_pkg_opts, IAddPackageOptions_iface );
}

static HRESULT WINAPI add_opts_QI( IAddPackageOptions *i, REFIID iid, void **out )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAddPackageOptions ))
    { *out = &impl->IAddPackageOptions_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAddPackageOptions2 )) { *out = &impl->IAddPackageOptions2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAddPackageOptions3 )) { *out = &impl->IAddPackageOptions3_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}

static ULONG WINAPI add_opts_AddRef( IAddPackageOptions *i ) { return InterlockedIncrement( &impl_from_IAddPackageOptions( i )->ref ); }
static ULONG WINAPI add_opts_Release( IAddPackageOptions *i )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dep_uris) IVector_Uri_Release( impl->dep_uris );
        if (impl->target_vol) IPackageVolume_Release( impl->target_vol );
        if (impl->opt_families) IVector_HSTRING_Release( impl->opt_families );
        if (impl->opt_uris) IVector_Uri_Release( impl->opt_uris );
        if (impl->rel_uris) IVector_Uri_Release( impl->rel_uris );
        if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri );
        if (impl->expected_digests) IMap_Uri_HSTRING_Release( impl->expected_digests );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI add_opts_GetIids( IAddPackageOptions *i, ULONG *c, IID **iids )
{
    IID *arr;
    if (!c || !iids) return E_POINTER;
    if (!(arr = CoTaskMemAlloc( 3 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAddPackageOptions;
    arr[1] = IID_IAddPackageOptions2;
    arr[2] = IID_IAddPackageOptions3;
    *iids = arr;
    *c = 3;
    return S_OK;
}
static HRESULT WINAPI add_opts_GetRuntimeClassName( IAddPackageOptions *i, HSTRING *n ) { return dup_wstr_hstr( RuntimeClass_Windows_Management_Deployment_AddPackageOptions, n ); }
static HRESULT WINAPI add_opts_GetTrustLevel( IAddPackageOptions *i, TrustLevel *l ) { if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI add_opts_get_DependencyPackageUris( IAddPackageOptions *i, IVector_Uri **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->dep_uris;
    IVector_Uri_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_get_TargetVolume( IAddPackageOptions *i, IPackageVolume **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->target_vol;
    if (*v) IPackageVolume_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_put_TargetVolume( IAddPackageOptions *i, IPackageVolume *v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (v) IPackageVolume_AddRef( v );
    if (impl->target_vol) IPackageVolume_Release( impl->target_vol );
    impl->target_vol = v;
    return S_OK;
}
static HRESULT WINAPI add_opts_get_OptionalPackageFamilyNames( IAddPackageOptions *i, IVector_HSTRING **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->opt_families;
    IVector_HSTRING_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_get_OptionalPackageUris( IAddPackageOptions *i, IVector_Uri **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->opt_uris;
    IVector_Uri_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_get_RelatedPackageUris( IAddPackageOptions *i, IVector_Uri **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->rel_uris;
    IVector_Uri_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_get_ExternalLocationUri( IAddPackageOptions *i, IUriRuntimeClass **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (!v) return E_POINTER;
    *v = impl->ext_loc_uri;
    if (*v) IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts_put_ExternalLocationUri( IAddPackageOptions *i, IUriRuntimeClass *v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions( i );
    if (v) IUriRuntimeClass_AddRef( v );
    if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri );
    impl->ext_loc_uri = v;
    return S_OK;
}
static HRESULT WINAPI add_opts_get_StubPackageOption( IAddPackageOptions *i, StubPackageOption *v ) { if (!v) return E_POINTER; *v = impl_from_IAddPackageOptions( i )->stub_opt; return S_OK; }
static HRESULT WINAPI add_opts_put_StubPackageOption( IAddPackageOptions *i, StubPackageOption v ) { impl_from_IAddPackageOptions( i )->stub_opt = v; return S_OK; }

#define DEFINE_ADD_BOOL_PROP(name, field) \
    static HRESULT WINAPI add_opts_get_##name( IAddPackageOptions *i, boolean *v ) { if (!v) return E_POINTER; *v = impl_from_IAddPackageOptions( i )->field; return S_OK; } \
    static HRESULT WINAPI add_opts_put_##name( IAddPackageOptions *i, boolean v ) { impl_from_IAddPackageOptions( i )->field = !!v; return S_OK; }

DEFINE_ADD_BOOL_PROP( DeveloperMode, dev_mode )
DEFINE_ADD_BOOL_PROP( ForceAppShutdown, force_app_shutdown )
DEFINE_ADD_BOOL_PROP( ForceTargetAppShutdown, force_target_shutdown )
DEFINE_ADD_BOOL_PROP( ForceUpdateFromAnyVersion, force_update )
DEFINE_ADD_BOOL_PROP( InstallAllResources, install_all_res )
DEFINE_ADD_BOOL_PROP( RequiredContentGroupOnly, req_content_only )
DEFINE_ADD_BOOL_PROP( RetainFilesOnFailure, retain_files )
DEFINE_ADD_BOOL_PROP( StageInPlace, stage_in_place )
DEFINE_ADD_BOOL_PROP( AllowUnsigned, allow_unsigned )
DEFINE_ADD_BOOL_PROP( DeferRegistrationWhenPackagesAreInUse, defer_reg )

static const IAddPackageOptionsVtbl add_opts_vtbl =
{
    add_opts_QI, add_opts_AddRef, add_opts_Release,
    add_opts_GetIids, add_opts_GetRuntimeClassName, add_opts_GetTrustLevel,
    add_opts_get_DependencyPackageUris,
    add_opts_get_TargetVolume, add_opts_put_TargetVolume,
    add_opts_get_OptionalPackageFamilyNames,
    add_opts_get_OptionalPackageUris,
    add_opts_get_RelatedPackageUris,
    add_opts_get_ExternalLocationUri, add_opts_put_ExternalLocationUri,
    add_opts_get_StubPackageOption, add_opts_put_StubPackageOption,
    add_opts_get_DeveloperMode, add_opts_put_DeveloperMode,
    add_opts_get_ForceAppShutdown, add_opts_put_ForceAppShutdown,
    add_opts_get_ForceTargetAppShutdown, add_opts_put_ForceTargetAppShutdown,
    add_opts_get_ForceUpdateFromAnyVersion, add_opts_put_ForceUpdateFromAnyVersion,
    add_opts_get_InstallAllResources, add_opts_put_InstallAllResources,
    add_opts_get_RequiredContentGroupOnly, add_opts_put_RequiredContentGroupOnly,
    add_opts_get_RetainFilesOnFailure, add_opts_put_RetainFilesOnFailure,
    add_opts_get_StageInPlace, add_opts_put_StageInPlace,
    add_opts_get_AllowUnsigned, add_opts_put_AllowUnsigned,
    add_opts_get_DeferRegistrationWhenPackagesAreInUse, add_opts_put_DeferRegistrationWhenPackagesAreInUse,
};

DEFINE_IINSPECTABLE( add_opts2, IAddPackageOptions2, struct add_pkg_opts, IAddPackageOptions_iface );

static HRESULT WINAPI add_opts2_get_ExpectedDigests( IAddPackageOptions2 *i, IMap_Uri_HSTRING **v )
{
    struct add_pkg_opts *impl = impl_from_IAddPackageOptions2( i );
    if (!v) return E_POINTER;
    *v = impl->expected_digests;
    IMap_Uri_HSTRING_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI add_opts2_get_LimitToExistingPackages( IAddPackageOptions2 *i, boolean *v )
{
    if (!v) return E_POINTER; *v = impl_from_IAddPackageOptions2( i )->limit_existing; return S_OK;
}
static HRESULT WINAPI add_opts2_put_LimitToExistingPackages( IAddPackageOptions2 *i, boolean v )
{
    impl_from_IAddPackageOptions2( i )->limit_existing = !!v; return S_OK;
}

static const IAddPackageOptions2Vtbl add_opts2_vtbl =
{
    add_opts2_QueryInterface, add_opts2_AddRef, add_opts2_Release,
    add_opts2_GetIids, add_opts2_GetRuntimeClassName, add_opts2_GetTrustLevel,
    add_opts2_get_ExpectedDigests,
    add_opts2_get_LimitToExistingPackages, add_opts2_put_LimitToExistingPackages,
};

DEFINE_IINSPECTABLE( add_opts3, IAddPackageOptions3, struct add_pkg_opts, IAddPackageOptions_iface );

static HRESULT WINAPI add_opts3_get_PackageOperationPriority( IAddPackageOptions3 *i, PackageOperationPriority *v )
{
    if (!v) return E_POINTER; *v = impl_from_IAddPackageOptions3( i )->priority; return S_OK;
}
static HRESULT WINAPI add_opts3_put_PackageOperationPriority( IAddPackageOptions3 *i, PackageOperationPriority v )
{
    impl_from_IAddPackageOptions3( i )->priority = v; return S_OK;
}

static const IAddPackageOptions3Vtbl add_opts3_vtbl =
{
    add_opts3_QueryInterface, add_opts3_AddRef, add_opts3_Release,
    add_opts3_GetIids, add_opts3_GetRuntimeClassName, add_opts3_GetTrustLevel,
    add_opts3_get_PackageOperationPriority, add_opts3_put_PackageOperationPriority,
};

/* =========================================================================
 * StagePackageOptions, RegisterPackageOptions, RemovePackageOptions
 * ========================================================================= */

struct stage_pkg_opts
{
    IStagePackageOptions IStagePackageOptions_iface;
    LONG ref;
    IVector_Uri *dep_uris, *opt_uris, *rel_uris;
    IVector_HSTRING *opt_families;
    IPackageVolume *target_vol;
    IUriRuntimeClass *ext_loc_uri;
    StubPackageOption stub_opt;
    boolean dev_mode, force_update, install_all_res, req_content_only, stage_in_place, allow_unsigned;
};

static inline struct stage_pkg_opts *impl_from_IStagePackageOptions( IStagePackageOptions *i )
{
    return CONTAINING_RECORD( i, struct stage_pkg_opts, IStagePackageOptions_iface );
}
static HRESULT WINAPI stage_opts_QI( IStagePackageOptions *i, REFIID iid, void **out )
{
    struct stage_pkg_opts *impl = impl_from_IStagePackageOptions( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStagePackageOptions ))
    { *out = &impl->IStagePackageOptions_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI stage_opts_AddRef( IStagePackageOptions *i ) { return InterlockedIncrement( &impl_from_IStagePackageOptions( i )->ref ); }
static ULONG WINAPI stage_opts_Release( IStagePackageOptions *i )
{
    struct stage_pkg_opts *impl = impl_from_IStagePackageOptions( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dep_uris) IVector_Uri_Release( impl->dep_uris );
        if (impl->target_vol) IPackageVolume_Release( impl->target_vol );
        if (impl->opt_families) IVector_HSTRING_Release( impl->opt_families );
        if (impl->opt_uris) IVector_Uri_Release( impl->opt_uris );
        if (impl->rel_uris) IVector_Uri_Release( impl->rel_uris );
        if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI stage_opts_GetIids( IStagePackageOptions *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI stage_opts_GetRuntimeClassName( IStagePackageOptions *i, HSTRING *n ) { return dup_wstr_hstr( RuntimeClass_Windows_Management_Deployment_StagePackageOptions, n ); }
static HRESULT WINAPI stage_opts_GetTrustLevel( IStagePackageOptions *i, TrustLevel *l ) { if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI stage_opts_get_DepUris( IStagePackageOptions *i, IVector_Uri **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->dep_uris; IVector_Uri_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_get_TargetVol( IStagePackageOptions *i, IPackageVolume **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->target_vol; if (*v) IPackageVolume_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_put_TargetVol( IStagePackageOptions *i, IPackageVolume *v ) { struct stage_pkg_opts *impl = impl_from_IStagePackageOptions( i ); if (v) IPackageVolume_AddRef( v ); if (impl->target_vol) IPackageVolume_Release( impl->target_vol ); impl->target_vol = v; return S_OK; }
static HRESULT WINAPI stage_opts_get_OptFams( IStagePackageOptions *i, IVector_HSTRING **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->opt_families; IVector_HSTRING_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_get_OptUris( IStagePackageOptions *i, IVector_Uri **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->opt_uris; IVector_Uri_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_get_RelUris( IStagePackageOptions *i, IVector_Uri **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->rel_uris; IVector_Uri_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_get_ExtUri( IStagePackageOptions *i, IUriRuntimeClass **v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->ext_loc_uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK; }
static HRESULT WINAPI stage_opts_put_ExtUri( IStagePackageOptions *i, IUriRuntimeClass *v ) { struct stage_pkg_opts *impl = impl_from_IStagePackageOptions( i ); if (v) IUriRuntimeClass_AddRef( v ); if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri ); impl->ext_loc_uri = v; return S_OK; }
static HRESULT WINAPI stage_opts_get_StubOpt( IStagePackageOptions *i, StubPackageOption *v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->stub_opt; return S_OK; }
static HRESULT WINAPI stage_opts_put_StubOpt( IStagePackageOptions *i, StubPackageOption v ) { impl_from_IStagePackageOptions( i )->stub_opt = v; return S_OK; }
#define DEFINE_STAGE_BOOL(n, f) \
    static HRESULT WINAPI stage_opts_get_##n( IStagePackageOptions *i, boolean *v ) { if (!v) return E_POINTER; *v = impl_from_IStagePackageOptions( i )->f; return S_OK; } \
    static HRESULT WINAPI stage_opts_put_##n( IStagePackageOptions *i, boolean v ) { impl_from_IStagePackageOptions( i )->f = !!v; return S_OK; }
DEFINE_STAGE_BOOL( DevMode, dev_mode )
DEFINE_STAGE_BOOL( ForceUpdate, force_update )
DEFINE_STAGE_BOOL( InstallAllRes, install_all_res )
DEFINE_STAGE_BOOL( ReqContent, req_content_only )
DEFINE_STAGE_BOOL( StageInPlace, stage_in_place )
DEFINE_STAGE_BOOL( AllowUnsigned, allow_unsigned )
static const IStagePackageOptionsVtbl stage_opts_vtbl =
{
    stage_opts_QI, stage_opts_AddRef, stage_opts_Release,
    stage_opts_GetIids, stage_opts_GetRuntimeClassName, stage_opts_GetTrustLevel,
    stage_opts_get_DepUris, stage_opts_get_TargetVol, stage_opts_put_TargetVol,
    stage_opts_get_OptFams, stage_opts_get_OptUris, stage_opts_get_RelUris,
    stage_opts_get_ExtUri, stage_opts_put_ExtUri, stage_opts_get_StubOpt, stage_opts_put_StubOpt,
    stage_opts_get_DevMode, stage_opts_put_DevMode, stage_opts_get_ForceUpdate, stage_opts_put_ForceUpdate,
    stage_opts_get_InstallAllRes, stage_opts_put_InstallAllRes, stage_opts_get_ReqContent, stage_opts_put_ReqContent,
    stage_opts_get_StageInPlace, stage_opts_put_StageInPlace, stage_opts_get_AllowUnsigned, stage_opts_put_AllowUnsigned,
};

struct reg_pkg_opts
{
    IRegisterPackageOptions IRegisterPackageOptions_iface;
    LONG ref;
    IVector_Uri *dep_uris;
    IPackageVolume *app_data_vol;
    IVector_HSTRING *opt_families;
    IUriRuntimeClass *ext_loc_uri;
    boolean dev_mode, force_app, force_target, force_update, install_all_res, defer_reg, allow_unsigned;
};

static inline struct reg_pkg_opts *impl_from_IRegisterPackageOptions( IRegisterPackageOptions *i )
{
    return CONTAINING_RECORD( i, struct reg_pkg_opts, IRegisterPackageOptions_iface );
}
static HRESULT WINAPI reg_opts_QI( IRegisterPackageOptions *i, REFIID iid, void **out )
{
    struct reg_pkg_opts *impl = impl_from_IRegisterPackageOptions( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IRegisterPackageOptions ))
    { *out = &impl->IRegisterPackageOptions_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI reg_opts_AddRef( IRegisterPackageOptions *i ) { return InterlockedIncrement( &impl_from_IRegisterPackageOptions( i )->ref ); }
static ULONG WINAPI reg_opts_Release( IRegisterPackageOptions *i )
{
    struct reg_pkg_opts *impl = impl_from_IRegisterPackageOptions( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dep_uris) IVector_Uri_Release( impl->dep_uris );
        if (impl->app_data_vol) IPackageVolume_Release( impl->app_data_vol );
        if (impl->opt_families) IVector_HSTRING_Release( impl->opt_families );
        if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI reg_opts_GetIids( IRegisterPackageOptions *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI reg_opts_GetRuntimeClassName( IRegisterPackageOptions *i, HSTRING *n ) { return dup_wstr_hstr( RuntimeClass_Windows_Management_Deployment_RegisterPackageOptions, n ); }
static HRESULT WINAPI reg_opts_GetTrustLevel( IRegisterPackageOptions *i, TrustLevel *l ) { if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI reg_opts_get_DepUris( IRegisterPackageOptions *i, IVector_Uri **v ) { if (!v) return E_POINTER; *v = impl_from_IRegisterPackageOptions( i )->dep_uris; IVector_Uri_AddRef( *v ); return S_OK; }
static HRESULT WINAPI reg_opts_get_AppDataVol( IRegisterPackageOptions *i, IPackageVolume **v ) { if (!v) return E_POINTER; *v = impl_from_IRegisterPackageOptions( i )->app_data_vol; if (*v) IPackageVolume_AddRef( *v ); return S_OK; }
static HRESULT WINAPI reg_opts_put_AppDataVol( IRegisterPackageOptions *i, IPackageVolume *v ) { struct reg_pkg_opts *impl = impl_from_IRegisterPackageOptions( i ); if (v) IPackageVolume_AddRef( v ); if (impl->app_data_vol) IPackageVolume_Release( impl->app_data_vol ); impl->app_data_vol = v; return S_OK; }
static HRESULT WINAPI reg_opts_get_OptFams( IRegisterPackageOptions *i, IVector_HSTRING **v ) { if (!v) return E_POINTER; *v = impl_from_IRegisterPackageOptions( i )->opt_families; IVector_HSTRING_AddRef( *v ); return S_OK; }
static HRESULT WINAPI reg_opts_get_ExtUri( IRegisterPackageOptions *i, IUriRuntimeClass **v ) { if (!v) return E_POINTER; *v = impl_from_IRegisterPackageOptions( i )->ext_loc_uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK; }
static HRESULT WINAPI reg_opts_put_ExtUri( IRegisterPackageOptions *i, IUriRuntimeClass *v ) { struct reg_pkg_opts *impl = impl_from_IRegisterPackageOptions( i ); if (v) IUriRuntimeClass_AddRef( v ); if (impl->ext_loc_uri) IUriRuntimeClass_Release( impl->ext_loc_uri ); impl->ext_loc_uri = v; return S_OK; }
#define DEFINE_REG_BOOL(n, f) \
    static HRESULT WINAPI reg_opts_get_##n( IRegisterPackageOptions *i, boolean *v ) { if (!v) return E_POINTER; *v = impl_from_IRegisterPackageOptions( i )->f; return S_OK; } \
    static HRESULT WINAPI reg_opts_put_##n( IRegisterPackageOptions *i, boolean v ) { impl_from_IRegisterPackageOptions( i )->f = !!v; return S_OK; }
DEFINE_REG_BOOL( DevMode, dev_mode )
DEFINE_REG_BOOL( ForceApp, force_app )
DEFINE_REG_BOOL( ForceTarget, force_target )
DEFINE_REG_BOOL( ForceUpdate, force_update )
DEFINE_REG_BOOL( InstallAllRes, install_all_res )
DEFINE_REG_BOOL( DeferReg, defer_reg )
DEFINE_REG_BOOL( AllowUnsigned, allow_unsigned )
static const IRegisterPackageOptionsVtbl reg_opts_vtbl =
{
    reg_opts_QI, reg_opts_AddRef, reg_opts_Release,
    reg_opts_GetIids, reg_opts_GetRuntimeClassName, reg_opts_GetTrustLevel,
    reg_opts_get_DepUris, reg_opts_get_AppDataVol, reg_opts_put_AppDataVol,
    reg_opts_get_OptFams, reg_opts_get_ExtUri, reg_opts_put_ExtUri,
    reg_opts_get_DevMode, reg_opts_put_DevMode, reg_opts_get_ForceApp, reg_opts_put_ForceApp,
    reg_opts_get_ForceTarget, reg_opts_put_ForceTarget, reg_opts_get_ForceUpdate, reg_opts_put_ForceUpdate,
    reg_opts_get_InstallAllRes, reg_opts_put_InstallAllRes, reg_opts_get_DeferReg, reg_opts_put_DeferReg,
    reg_opts_get_AllowUnsigned, reg_opts_put_AllowUnsigned,
};

struct rem_pkg_opts
{
    IRemovePackageOptions IRemovePackageOptions_iface;
    LONG ref;
    boolean preserve_data, preserve_roam, remove_all_users, defer_removal;
};

static inline struct rem_pkg_opts *impl_from_IRemovePackageOptions( IRemovePackageOptions *i )
{
    return CONTAINING_RECORD( i, struct rem_pkg_opts, IRemovePackageOptions_iface );
}
static HRESULT WINAPI rem_opts_QI( IRemovePackageOptions *i, REFIID iid, void **out )
{
    struct rem_pkg_opts *impl = impl_from_IRemovePackageOptions( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IRemovePackageOptions ))
    { *out = &impl->IRemovePackageOptions_iface; IInspectable_AddRef( *out ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rem_opts_AddRef( IRemovePackageOptions *i ) { return InterlockedIncrement( &impl_from_IRemovePackageOptions( i )->ref ); }
static ULONG WINAPI rem_opts_Release( IRemovePackageOptions *i )
{
    struct rem_pkg_opts *impl = impl_from_IRemovePackageOptions( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI rem_opts_GetIids( IRemovePackageOptions *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI rem_opts_GetRuntimeClassName( IRemovePackageOptions *i, HSTRING *n ) { return dup_wstr_hstr( RuntimeClass_Windows_Management_Deployment_RemovePackageOptions, n ); }
static HRESULT WINAPI rem_opts_GetTrustLevel( IRemovePackageOptions *i, TrustLevel *l ) { if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
#define DEFINE_REM_BOOL(n, f) \
    static HRESULT WINAPI rem_opts_get_##n( IRemovePackageOptions *i, boolean *v ) { if (!v) return E_POINTER; *v = impl_from_IRemovePackageOptions( i )->f; return S_OK; } \
    static HRESULT WINAPI rem_opts_put_##n( IRemovePackageOptions *i, boolean v ) { impl_from_IRemovePackageOptions( i )->f = !!v; return S_OK; }
DEFINE_REM_BOOL( PreserveData, preserve_data )
DEFINE_REM_BOOL( PreserveRoam, preserve_roam )
DEFINE_REM_BOOL( RemoveAll, remove_all_users )
DEFINE_REM_BOOL( DeferRem, defer_removal )
static const IRemovePackageOptionsVtbl rem_opts_vtbl =
{
    rem_opts_QI, rem_opts_AddRef, rem_opts_Release,
    rem_opts_GetIids, rem_opts_GetRuntimeClassName, rem_opts_GetTrustLevel,
    rem_opts_get_PreserveData, rem_opts_put_PreserveData,
    rem_opts_get_PreserveRoam, rem_opts_put_PreserveRoam,
    rem_opts_get_RemoveAll, rem_opts_put_RemoveAll,
    rem_opts_get_DeferRem, rem_opts_put_DeferRem,
};

/* =========================================================================
 * Activation Factories for Options Classes
 * ========================================================================= */

struct simple_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
    HRESULT (*create_fn)( IInspectable **out );
};

static inline struct simple_factory *impl_from_simple_factory( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct simple_factory, IActivationFactory_iface );
}

static HRESULT WINAPI simple_factory_QI( IActivationFactory *i, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = i; IActivationFactory_AddRef( i ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI simple_factory_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI simple_factory_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI simple_factory_GetIids( IActivationFactory *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI simple_factory_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{
    return dup_wstr_hstr( impl_from_simple_factory( i )->class_name, n );
}
static HRESULT WINAPI simple_factory_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI simple_factory_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return impl_from_simple_factory( i )->create_fn( out );
}

static const IActivationFactoryVtbl simple_factory_vtbl =
{
    simple_factory_QI, simple_factory_AddRef, simple_factory_Release,
    simple_factory_GetIids, simple_factory_GetRuntimeClassName, simple_factory_GetTrustLevel,
    simple_factory_ActivateInstance,
};

static HRESULT create_add_pkg_opts( IInspectable **out )
{
    struct add_pkg_opts *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IAddPackageOptions_iface.lpVtbl = &add_opts_vtbl;
    impl->IAddPackageOptions2_iface.lpVtbl = &add_opts2_vtbl;
    impl->IAddPackageOptions3_iface.lpVtbl = &add_opts3_vtbl;
    impl->ref = 1;
    impl->priority = PackageOperationPriority_Normal;
    if (FAILED( create_uri_vector( &impl->dep_uris ) ) ||
        FAILED( create_hstr_vector( &impl->opt_families ) ) ||
        FAILED( create_uri_vector( &impl->opt_uris ) ) ||
        FAILED( create_uri_vector( &impl->rel_uris ) ) ||
        FAILED( create_uri_hstr_map( &impl->expected_digests ) ))
    {
        add_opts_Release( &impl->IAddPackageOptions_iface );
        return E_OUTOFMEMORY;
    }
    *out = (IInspectable *)&impl->IAddPackageOptions_iface;
    return S_OK;
}

static HRESULT create_stage_pkg_opts( IInspectable **out )
{
    struct stage_pkg_opts *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IStagePackageOptions_iface.lpVtbl = &stage_opts_vtbl;
    impl->ref = 1;
    if (FAILED( create_uri_vector( &impl->dep_uris ) ) ||
        FAILED( create_hstr_vector( &impl->opt_families ) ) ||
        FAILED( create_uri_vector( &impl->opt_uris ) ) ||
        FAILED( create_uri_vector( &impl->rel_uris ) ))
    {
        stage_opts_Release( &impl->IStagePackageOptions_iface );
        return E_OUTOFMEMORY;
    }
    *out = (IInspectable *)&impl->IStagePackageOptions_iface;
    return S_OK;
}

static HRESULT create_reg_pkg_opts( IInspectable **out )
{
    struct reg_pkg_opts *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IRegisterPackageOptions_iface.lpVtbl = &reg_opts_vtbl;
    impl->ref = 1;
    if (FAILED( create_uri_vector( &impl->dep_uris ) ) ||
        FAILED( create_hstr_vector( &impl->opt_families ) ))
    {
        reg_opts_Release( &impl->IRegisterPackageOptions_iface );
        return E_OUTOFMEMORY;
    }
    *out = (IInspectable *)&impl->IRegisterPackageOptions_iface;
    return S_OK;
}

static HRESULT create_rem_pkg_opts( IInspectable **out )
{
    struct rem_pkg_opts *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IRemovePackageOptions_iface.lpVtbl = &rem_opts_vtbl;
    impl->ref = 1;
    *out = (IInspectable *)&impl->IRemovePackageOptions_iface;
    return S_OK;
}

static struct simple_factory add_opts_factory_obj = { { &simple_factory_vtbl }, RuntimeClass_Windows_Management_Deployment_AddPackageOptions, create_add_pkg_opts };
static struct simple_factory stage_opts_factory_obj = { { &simple_factory_vtbl }, RuntimeClass_Windows_Management_Deployment_StagePackageOptions, create_stage_pkg_opts };
static struct simple_factory reg_opts_factory_obj = { { &simple_factory_vtbl }, RuntimeClass_Windows_Management_Deployment_RegisterPackageOptions, create_reg_pkg_opts };
static struct simple_factory rem_opts_factory_obj = { { &simple_factory_vtbl }, RuntimeClass_Windows_Management_Deployment_RemovePackageOptions, create_rem_pkg_opts };

IActivationFactory *add_package_options_factory = &add_opts_factory_obj.IActivationFactory_iface;
IActivationFactory *stage_package_options_factory = &stage_opts_factory_obj.IActivationFactory_iface;
IActivationFactory *register_package_options_factory = &reg_opts_factory_obj.IActivationFactory_iface;
IActivationFactory *remove_package_options_factory = &rem_opts_factory_obj.IActivationFactory_iface;
