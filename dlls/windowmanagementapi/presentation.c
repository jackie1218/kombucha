/* WinRT AppWindowPresentationConfiguration Hierarchy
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

struct pres_config
{
    IAppWindowPresentationConfiguration IBase_iface;
    IDefaultPresentationConfiguration IDefault_iface;
    ICompactOverlayPresentationConfiguration ICompact_iface;
    IFullScreenPresentationConfiguration IFullScreen_iface;
    LONG ref;
    AppWindowPresentationKind kind;
    boolean is_exclusive;
};

static inline struct pres_config *impl_from_base( IAppWindowPresentationConfiguration *iface )
{
    return CONTAINING_RECORD( iface, struct pres_config, IBase_iface );
}

static HRESULT WINAPI pres_QueryInterface( IAppWindowPresentationConfiguration *iface, REFIID iid, void **out )
{
    struct pres_config *impl = impl_from_base( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IReferenceTracker_wm )) return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAppWindowPresentationConfiguration ))
    {
        *out = &impl->IBase_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (impl->kind == AppWindowPresentationKind_Default &&
        IsEqualGUID( iid, &IID_IDefaultPresentationConfiguration ))
    {
        *out = &impl->IDefault_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (impl->kind == AppWindowPresentationKind_CompactOverlay &&
        IsEqualGUID( iid, &IID_ICompactOverlayPresentationConfiguration ))
    {
        *out = &impl->ICompact_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (impl->kind == AppWindowPresentationKind_FullScreen &&
        IsEqualGUID( iid, &IID_IFullScreenPresentationConfiguration ))
    {
        *out = &impl->IFullScreen_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI pres_AddRef( IAppWindowPresentationConfiguration *iface )
{
    return InterlockedIncrement( &impl_from_base( iface )->ref );
}

static ULONG WINAPI pres_Release( IAppWindowPresentationConfiguration *iface )
{
    struct pres_config *impl = impl_from_base( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pres_GetIids( IAppWindowPresentationConfiguration *iface, ULONG *count, IID **iids )
{
    struct pres_config *impl = impl_from_base( iface );
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 2 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IAppWindowPresentationConfiguration;
    switch (impl->kind)
    {
    case AppWindowPresentationKind_CompactOverlay:
        arr[1] = IID_ICompactOverlayPresentationConfiguration;
        break;
    case AppWindowPresentationKind_FullScreen:
        arr[1] = IID_IFullScreenPresentationConfiguration;
        break;
    default:
        arr[1] = IID_IDefaultPresentationConfiguration;
        break;
    }
    *count = 2;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pres_GetRuntimeClassName( IAppWindowPresentationConfiguration *iface, HSTRING *name )
{
    struct pres_config *impl = impl_from_base( iface );
    const WCHAR *cls;
    if (!name) return E_INVALIDARG;
    switch (impl->kind)
    {
    case AppWindowPresentationKind_CompactOverlay:
        cls = RuntimeClass_Windows_UI_WindowManagement_CompactOverlayPresentationConfiguration;
        break;
    case AppWindowPresentationKind_FullScreen:
        cls = RuntimeClass_Windows_UI_WindowManagement_FullScreenPresentationConfiguration;
        break;
    default:
        cls = RuntimeClass_Windows_UI_WindowManagement_DefaultPresentationConfiguration;
        break;
    }
    return WindowsCreateString( cls, wcslen( cls ), name );
}

static HRESULT WINAPI pres_GetTrustLevel( IAppWindowPresentationConfiguration *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pres_get_Kind( IAppWindowPresentationConfiguration *iface, AppWindowPresentationKind *value )
{
    struct pres_config *impl = impl_from_base( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->kind;
    return S_OK;
}

static const struct IAppWindowPresentationConfigurationVtbl pres_base_vtbl =
{
    pres_QueryInterface, pres_AddRef, pres_Release,
    pres_GetIids, pres_GetRuntimeClassName, pres_GetTrustLevel,
    pres_get_Kind,
};

DEFINE_IINSPECTABLE_( pres_def, IDefaultPresentationConfiguration, struct pres_config,
                      impl_from_pres_def, IDefault_iface, &impl->IBase_iface )

static const struct IDefaultPresentationConfigurationVtbl pres_def_vtbl =
{
    pres_def_QueryInterface, pres_def_AddRef, pres_def_Release,
    pres_def_GetIids, pres_def_GetRuntimeClassName, pres_def_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( pres_compact, ICompactOverlayPresentationConfiguration, struct pres_config,
                      impl_from_pres_compact, ICompact_iface, &impl->IBase_iface )

static const struct ICompactOverlayPresentationConfigurationVtbl pres_compact_vtbl =
{
    pres_compact_QueryInterface, pres_compact_AddRef, pres_compact_Release,
    pres_compact_GetIids, pres_compact_GetRuntimeClassName, pres_compact_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( pres_fs, IFullScreenPresentationConfiguration, struct pres_config,
                      impl_from_pres_fs, IFullScreen_iface, &impl->IBase_iface )

static HRESULT WINAPI pres_fs_get_IsExclusive( IFullScreenPresentationConfiguration *iface, boolean *value )
{
    struct pres_config *impl = impl_from_pres_fs( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->is_exclusive;
    return S_OK;
}

static HRESULT WINAPI pres_fs_put_IsExclusive( IFullScreenPresentationConfiguration *iface, boolean value )
{
    struct pres_config *impl = impl_from_pres_fs( iface );
    impl->is_exclusive = value ? TRUE : FALSE;
    return S_OK;
}

static const struct IFullScreenPresentationConfigurationVtbl pres_fs_vtbl =
{
    pres_fs_QueryInterface, pres_fs_AddRef, pres_fs_Release,
    pres_fs_GetIids, pres_fs_GetRuntimeClassName, pres_fs_GetTrustLevel,
    pres_fs_get_IsExclusive, pres_fs_put_IsExclusive,
};

HRESULT presentation_config_create( AppWindowPresentationKind kind, IAppWindowPresentationConfiguration **out )
{
    struct pres_config *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBase_iface.lpVtbl = &pres_base_vtbl;
    impl->IDefault_iface.lpVtbl = &pres_def_vtbl;
    impl->ICompact_iface.lpVtbl = &pres_compact_vtbl;
    impl->IFullScreen_iface.lpVtbl = &pres_fs_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    *out = &impl->IBase_iface;
    return S_OK;
}

/* Activation factories */

struct pres_factory
{
    IActivationFactory IActivationFactory_iface;
    AppWindowPresentationKind kind;
    const WCHAR *class_name;
    LONG ref;
};

static inline struct pres_factory *impl_from_pf( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct pres_factory, IActivationFactory_iface );
}

static HRESULT WINAPI pf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct pres_factory *impl = impl_from_pf( iface );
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
    return E_NOINTERFACE;
}

static ULONG WINAPI pf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_pf( iface )->ref ); }
static ULONG WINAPI pf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_pf( iface )->ref ); }

static HRESULT WINAPI pf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *arr;
    if (!count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    *count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI pf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    struct pres_factory *impl = impl_from_pf( iface );
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( impl->class_name, wcslen( impl->class_name ), name );
}

static HRESULT WINAPI pf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct pres_factory *impl = impl_from_pf( iface );
    IAppWindowPresentationConfiguration *cfg = NULL;
    HRESULT hr;
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    hr = presentation_config_create( impl->kind, &cfg );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)cfg;
    return hr;
}

static const struct IActivationFactoryVtbl pres_factory_vtbl =
{
    pf_QueryInterface, pf_AddRef, pf_Release,
    pf_GetIids, pf_GetRuntimeClassName, pf_GetTrustLevel,
    pf_ActivateInstance,
};

static struct pres_factory default_pres_factory_impl =
{
    {&pres_factory_vtbl},
    AppWindowPresentationKind_Default,
    RuntimeClass_Windows_UI_WindowManagement_DefaultPresentationConfiguration,
    1,
};

static struct pres_factory compact_pres_factory_impl =
{
    {&pres_factory_vtbl},
    AppWindowPresentationKind_CompactOverlay,
    RuntimeClass_Windows_UI_WindowManagement_CompactOverlayPresentationConfiguration,
    1,
};

static struct pres_factory fullscreen_pres_factory_impl =
{
    {&pres_factory_vtbl},
    AppWindowPresentationKind_FullScreen,
    RuntimeClass_Windows_UI_WindowManagement_FullScreenPresentationConfiguration,
    1,
};

IActivationFactory *default_pres_factory = &default_pres_factory_impl.IActivationFactory_iface;
IActivationFactory *compact_overlay_pres_factory = &compact_pres_factory_impl.IActivationFactory_iface;
IActivationFactory *fullscreen_pres_factory = &fullscreen_pres_factory_impl.IActivationFactory_iface;
