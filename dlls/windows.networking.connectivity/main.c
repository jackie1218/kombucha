/* WinRT Windows.Networking.Connectivity Implementation
 *
 * Copyright (C) 2024 Mohamad Al-Jaf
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

WINE_DEFAULT_DEBUG_CHANNEL(connectivity);

/* Windows.Networking.Proximity.ProximityDevice (IProximityDeviceStatics) */
static const IID IID_IProximityDeviceStatics_local =
    {0x914ba01d, 0xf6e1, 0x47c4, {0xa1, 0x4c, 0x14, 0x8a, 0x19, 0x03, 0xd0, 0xc6}};
static const IID IID_IReferenceTracker_local =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

typedef struct IProximityDeviceStatics_local IProximityDeviceStatics_local;
typedef struct IProximityDeviceStatics_localVtbl
{
    HRESULT (WINAPI *QueryInterface)(IProximityDeviceStatics_local *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(IProximityDeviceStatics_local *);
    ULONG   (WINAPI *Release)(IProximityDeviceStatics_local *);
    HRESULT (WINAPI *GetIids)(IProximityDeviceStatics_local *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(IProximityDeviceStatics_local *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(IProximityDeviceStatics_local *, TrustLevel *);
    HRESULT (WINAPI *GetDeviceSelector)(IProximityDeviceStatics_local *, HSTRING *);
    HRESULT (WINAPI *GetDefault)(IProximityDeviceStatics_local *, IInspectable **);
    HRESULT (WINAPI *FromId)(IProximityDeviceStatics_local *, HSTRING, IInspectable **);
} IProximityDeviceStatics_localVtbl;

struct IProximityDeviceStatics_local
{
    const IProximityDeviceStatics_localVtbl *lpVtbl;
};

struct proximity_device_statics
{
    IActivationFactory IActivationFactory_iface;
    IProximityDeviceStatics_local IProximityDeviceStatics_iface;
    LONG ref;
};

static inline struct proximity_device_statics *pds_from_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct proximity_device_statics, IActivationFactory_iface );
}

static inline struct proximity_device_statics *pds_from_statics( IProximityDeviceStatics_local *iface )
{
    return CONTAINING_RECORD( iface, struct proximity_device_statics, IProximityDeviceStatics_iface );
}

static HRESULT WINAPI pds_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct proximity_device_statics *impl = pds_from_af( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IReferenceTracker_local )) return E_NOINTERFACE;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IProximityDeviceStatics_local ))
    {
        *out = &impl->IProximityDeviceStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI pds_af_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &pds_from_af( iface )->ref ); }
static ULONG WINAPI pds_af_Release( IActivationFactory *iface ) { return InterlockedDecrement( &pds_from_af( iface )->ref ); }
static HRESULT WINAPI pds_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}
static HRESULT WINAPI pds_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR cls[] = L"Windows.Networking.Proximity.ProximityDevice";
    return WindowsCreateString( cls, ARRAY_SIZE( cls ) - 1, name );
}
static HRESULT WINAPI pds_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI pds_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl pds_af_vtbl =
{
    pds_af_QueryInterface, pds_af_AddRef, pds_af_Release,
    pds_af_GetIids, pds_af_GetRuntimeClassName, pds_af_GetTrustLevel,
    pds_af_ActivateInstance,
};

static HRESULT WINAPI pds_QueryInterface( IProximityDeviceStatics_local *iface, REFIID iid, void **out )
{ return pds_af_QueryInterface( &pds_from_statics( iface )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI pds_AddRef( IProximityDeviceStatics_local *iface )
{ return pds_af_AddRef( &pds_from_statics( iface )->IActivationFactory_iface ); }
static ULONG WINAPI pds_Release( IProximityDeviceStatics_local *iface )
{ return pds_af_Release( &pds_from_statics( iface )->IActivationFactory_iface ); }
static HRESULT WINAPI pds_GetIids( IProximityDeviceStatics_local *iface, ULONG *c, IID **id )
{ return pds_af_GetIids( &pds_from_statics( iface )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI pds_GetRuntimeClassName( IProximityDeviceStatics_local *iface, HSTRING *n )
{ return pds_af_GetRuntimeClassName( &pds_from_statics( iface )->IActivationFactory_iface, n ); }
static HRESULT WINAPI pds_GetTrustLevel( IProximityDeviceStatics_local *iface, TrustLevel *l )
{ return pds_af_GetTrustLevel( &pds_from_statics( iface )->IActivationFactory_iface, l ); }

static HRESULT WINAPI pds_GetDeviceSelector( IProximityDeviceStatics_local *iface, HSTRING *selector )
{
    static const WCHAR sel[] = L"System.Devices.InterfaceClassGuid:=\"{FB3842CD-9E2A-4F83-8FCC-4B0761139AE9}\" "
                               L"AND System.Devices.InterfaceEnabled:=System.StructuredQueryType.Boolean#True";
    TRACE( "iface %p, selector %p.\n", iface, selector );
    if (!selector) return E_POINTER;
    return WindowsCreateString( sel, ARRAY_SIZE( sel ) - 1, selector );
}

static HRESULT WINAPI pds_GetDefault( IProximityDeviceStatics_local *iface, IInspectable **device )
{
    TRACE( "iface %p, device %p (no NFC hardware, returning NULL).\n", iface, device );
    if (!device) return E_POINTER;
    *device = NULL;
    return S_OK;
}

static HRESULT WINAPI pds_FromId( IProximityDeviceStatics_local *iface, HSTRING device_id, IInspectable **device )
{
    TRACE( "iface %p, device_id %s, device %p.\n", iface, debugstr_hstring( device_id ), device );
    if (!device) return E_POINTER;
    *device = NULL;
    return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
}

static const IProximityDeviceStatics_localVtbl pds_vtbl =
{
    pds_QueryInterface, pds_AddRef, pds_Release,
    pds_GetIids, pds_GetRuntimeClassName, pds_GetTrustLevel,
    pds_GetDeviceSelector, pds_GetDefault, pds_FromId,
};

static struct proximity_device_statics proximity_device_statics_inst =
{
    { &pds_af_vtbl },
    { &pds_vtbl },
    1,
};

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_Networking_Connectivity_NetworkInformation ))
        IActivationFactory_QueryInterface( network_information_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.Networking.Proximity.ProximityDevice" ))
        IActivationFactory_QueryInterface( &proximity_device_statics_inst.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI SetHostNameMediaStreamingMode(LPCWSTR hostname, BOOL enabled)
{
    FIXME("(%s, %d): stub\n", debugstr_w(hostname), enabled);
    return E_NOTIMPL;
}

DWORD WINAPI FixDisabledComponentsForTeredo(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RefreshTeredoClientState(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

HRESULT WINAPI TeredoExtAcquireTeredoConsumerHandle(DWORD flags, HANDLE *handle)
{
    FIXME("(%#lx, %p): stub\n", flags, handle);
    if (!handle) return E_INVALIDARG;
    *handle = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI TeredoExtReleaseTeredoConsumerHandle(HANDLE handle)
{
    FIXME("(%p): stub\n", handle);
    return S_OK;
}
