/*
 * Microsoft Store Windows Update Authentication Plugin (storewuauth.dll)
 *
 * Copyright (C) 2026 Kombucha Contributors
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

#define COBJMACROS
#include <stdarg.h>
#include <stdlib.h>

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "rpcproxy.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(storewuauth);

DEFINE_GUID( CLSID_StoreWUAuthPlugin,  0x2465e8f5, 0xe0ea, 0x4bfd, 0xb8, 0xb8, 0xa3, 0xa6, 0xbc, 0xb4, 0x85, 0xeb );
DEFINE_GUID( CLSID_StoreWUAuthPlugin2, 0x7d5f3cba, 0x03db, 0x4be5, 0xb4, 0xb3, 0x6d, 0xbe, 0xd1, 0x9a, 0x68, 0x33 );

static LONG module_ref = 0;

struct store_wu_auth
{
    IUnknown IUnknown_iface;
    IUnknown *ftm;
    LONG ref;
    CLSID clsid;
};

static inline struct store_wu_auth *auth_from_unk( IUnknown *iface )
{
    return CONTAINING_RECORD( iface, struct store_wu_auth, IUnknown_iface );
}

static HRESULT WINAPI auth_QueryInterface( IUnknown *iface, REFIID iid, void **out )
{
    struct store_wu_auth *impl = auth_from_unk( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ))
    {
        *out = &impl->IUnknown_iface;
        IUnknown_AddRef( &impl->IUnknown_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    FIXME( "clsid %s: interface %s not implemented, returning E_NOINTERFACE.\n",
           debugstr_guid( &impl->clsid ), debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI auth_AddRef( IUnknown *iface )
{
    return InterlockedIncrement( &auth_from_unk( iface )->ref );
}

static ULONG WINAPI auth_Release( IUnknown *iface )
{
    struct store_wu_auth *impl = auth_from_unk( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &module_ref );
    }
    return ref;
}

static const IUnknownVtbl auth_vtbl =
{
    auth_QueryInterface,
    auth_AddRef,
    auth_Release,
};

struct store_wu_factory
{
    IClassFactory IClassFactory_iface;
    CLSID clsid;
};

static inline struct store_wu_factory *factory_from_cf( IClassFactory *iface )
{
    return CONTAINING_RECORD( iface, struct store_wu_factory, IClassFactory_iface );
}

static HRESULT WINAPI cf_QueryInterface( IClassFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IClassFactory ))
    {
        *out = iface;
        IClassFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cf_AddRef( IClassFactory *iface )
{
    return InterlockedIncrement( &module_ref );
}

static ULONG WINAPI cf_Release( IClassFactory *iface )
{
    return InterlockedDecrement( &module_ref );
}

static HRESULT WINAPI cf_CreateInstance( IClassFactory *iface, IUnknown *outer, REFIID iid, void **out )
{
    struct store_wu_factory *cf = factory_from_cf( iface );
    struct store_wu_auth *impl;
    HRESULT hr;

    TRACE( "iface %p, outer %p, iid %s, out %p.\n", iface, outer, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IUnknown_iface.lpVtbl = &auth_vtbl;
    impl->ref = 1;
    impl->clsid = cf->clsid;
    CoCreateFreeThreadedMarshaler( &impl->IUnknown_iface, &impl->ftm );
    InterlockedIncrement( &module_ref );

    hr = IUnknown_QueryInterface( &impl->IUnknown_iface, iid, out );
    IUnknown_Release( &impl->IUnknown_iface );
    return hr;
}

static HRESULT WINAPI cf_LockServer( IClassFactory *iface, BOOL lock )
{
    if (lock) InterlockedIncrement( &module_ref );
    else InterlockedDecrement( &module_ref );
    return S_OK;
}

static const IClassFactoryVtbl cf_vtbl =
{
    cf_QueryInterface,
    cf_AddRef,
    cf_Release,
    cf_CreateInstance,
    cf_LockServer,
};

static struct store_wu_factory plugin1_factory =
{
    { &cf_vtbl },
    { 0x2465e8f5, 0xe0ea, 0x4bfd, { 0xb8, 0xb8, 0xa3, 0xa6, 0xbc, 0xb4, 0x85, 0xeb } },
};

static struct store_wu_factory plugin2_factory =
{
    { &cf_vtbl },
    { 0x7d5f3cba, 0x03db, 0x4be5, { 0xb4, 0xb3, 0x6d, 0xbe, 0xd1, 0x9a, 0x68, 0x33 } },
};

HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "()\n" );
    return module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv )
{
    TRACE( "rclsid %s, riid %s, ppv %p.\n", debugstr_guid( rclsid ), debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;

    if (IsEqualGUID( rclsid, &CLSID_StoreWUAuthPlugin ))
        return IClassFactory_QueryInterface( &plugin1_factory.IClassFactory_iface, riid, ppv );
    if (IsEqualGUID( rclsid, &CLSID_StoreWUAuthPlugin2 ))
        return IClassFactory_QueryInterface( &plugin2_factory.IClassFactory_iface, riid, ppv );

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer( void )
{
    TRACE( "()\n" );
    return __wine_register_resources();
}

HRESULT WINAPI DllUnregisterServer( void )
{
    TRACE( "()\n" );
    return __wine_unregister_resources();
}
