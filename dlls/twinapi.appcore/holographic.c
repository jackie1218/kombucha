/* WinRT Windows.ApplicationModel.Preview.Holographic implementation
 *
 * Copyright 2026 Wine contributors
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

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

struct holographic_preview_factory
{
    IActivationFactory IActivationFactory_iface;
    IHolographicApplicationPreviewStatics IHolographicApplicationPreviewStatics_iface;
    LONG ref;
};

static inline struct holographic_preview_factory *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct holographic_preview_factory, IActivationFactory_iface );
}

static HRESULT WINAPI holographic_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct holographic_preview_factory *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IHolographicApplicationPreviewStatics ))
    {
        *out = &impl->IHolographicApplicationPreviewStatics_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }

    TRACE( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI holographic_factory_AddRef( IActivationFactory *iface )
{
    struct holographic_preview_factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI holographic_factory_Release( IActivationFactory *iface )
{
    struct holographic_preview_factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI holographic_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] =
    {
        { 0x00000035, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } }, /* IActivationFactory */
        { 0xfe038691, 0x2a3a, 0x45a9, { 0xa2, 0x08, 0x7b, 0xed, 0x69, 0x19, 0x19, 0xf3 } }, /* IHolographicApplicationPreviewStatics */
    };
    IID *ret;

    if (!iid_count || !iids) return E_POINTER;
    if (!(ret = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( ret, supported, sizeof(supported) );
    *iid_count = ARRAY_SIZE(supported);
    *iids = ret;
    return S_OK;
}

static HRESULT WINAPI holographic_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(
        RuntimeClass_Windows_ApplicationModel_Preview_Holographic_HolographicApplicationPreview,
        wcslen( RuntimeClass_Windows_ApplicationModel_Preview_Holographic_HolographicApplicationPreview ),
        class_name );
}

static HRESULT WINAPI holographic_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI holographic_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    TRACE( "iface %p, instance %p.\n", iface, instance );
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl holographic_factory_vtbl =
{
    holographic_factory_QueryInterface,
    holographic_factory_AddRef,
    holographic_factory_Release,
    /* IInspectable methods */
    holographic_factory_GetIids,
    holographic_factory_GetRuntimeClassName,
    holographic_factory_GetTrustLevel,
    /* IActivationFactory methods */
    holographic_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( holographic_statics, IHolographicApplicationPreviewStatics,
                     struct holographic_preview_factory, IActivationFactory_iface )

static HRESULT WINAPI holographic_statics_IsCurrentViewPresentedOnHolographicDisplay(
    IHolographicApplicationPreviewStatics *iface, boolean *result )
{
    TRACE( "iface %p, result %p.\n", iface, result );
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}

static HRESULT WINAPI holographic_statics_IsHolographicActivation(
    IHolographicApplicationPreviewStatics *iface, IActivatedEventArgs *activated_event_args, boolean *result )
{
    TRACE( "iface %p, activated_event_args %p, result %p.\n", iface, activated_event_args, result );
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}

static const struct IHolographicApplicationPreviewStaticsVtbl holographic_statics_vtbl =
{
    holographic_statics_QueryInterface,
    holographic_statics_AddRef,
    holographic_statics_Release,
    /* IInspectable methods */
    holographic_statics_GetIids,
    holographic_statics_GetRuntimeClassName,
    holographic_statics_GetTrustLevel,
    /* IHolographicApplicationPreviewStatics methods */
    holographic_statics_IsCurrentViewPresentedOnHolographicDisplay,
    holographic_statics_IsHolographicActivation,
};

static struct holographic_preview_factory holographic_preview_factory_obj =
{
    { &holographic_factory_vtbl },
    { &holographic_statics_vtbl },
    1,
};

IActivationFactory *holographic_application_preview_factory = &holographic_preview_factory_obj.IActivationFactory_iface;
