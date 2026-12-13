/*
 * Copyright (C) 2007 Jeff Latimer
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "rpcproxy.h"
#include "netfw.h"
#include "natupnp.h"

#include "wine/debug.h"
#include "hnetcfg_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(hnetcfg);

typedef HRESULT (*fnCreateInstance)( IUnknown *pUnkOuter, LPVOID *ppObj );

typedef struct
{
    IClassFactory IClassFactory_iface;
    fnCreateInstance pfnCreateInstance;
} hnetcfg_cf;

static inline hnetcfg_cf *impl_from_IClassFactory( IClassFactory *iface )
{
    return CONTAINING_RECORD(iface, hnetcfg_cf, IClassFactory_iface);
}

static HRESULT WINAPI hnetcfg_cf_QueryInterface( IClassFactory *iface, REFIID riid, LPVOID *ppobj )
{
    if (IsEqualGUID(riid, &IID_IUnknown) ||
        IsEqualGUID(riid, &IID_IClassFactory))
    {
        IClassFactory_AddRef( iface );
        *ppobj = iface;
        return S_OK;
    }
    FIXME("interface %s not implemented\n", debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI hnetcfg_cf_AddRef( IClassFactory *iface )
{
    return 2;
}

static ULONG WINAPI hnetcfg_cf_Release( IClassFactory *iface )
{
    return 1;
}

static HRESULT WINAPI hnetcfg_cf_CreateInstance( IClassFactory *iface, LPUNKNOWN pOuter,
                                                  REFIID riid, LPVOID *ppobj )
{
    hnetcfg_cf *This = impl_from_IClassFactory( iface );
    HRESULT r;
    IUnknown *punk;

    TRACE("%p %s %p\n", pOuter, debugstr_guid(riid), ppobj);

    *ppobj = NULL;

    if (pOuter)
        return CLASS_E_NOAGGREGATION;

    r = This->pfnCreateInstance( pOuter, (LPVOID *)&punk );
    if (FAILED(r))
        return r;

    r = IUnknown_QueryInterface( punk, riid, ppobj );
    if (FAILED(r))
        return r;

    IUnknown_Release( punk );
    return r;
}

static HRESULT WINAPI hnetcfg_cf_LockServer( IClassFactory *iface, BOOL dolock )
{
    FIXME("(%p)->(%d)\n", iface, dolock);
    return S_OK;
}

static const struct IClassFactoryVtbl hnetcfg_cf_vtbl =
{
    hnetcfg_cf_QueryInterface,
    hnetcfg_cf_AddRef,
    hnetcfg_cf_Release,
    hnetcfg_cf_CreateInstance,
    hnetcfg_cf_LockServer
};

static hnetcfg_cf fw_manager_cf = { { &hnetcfg_cf_vtbl }, NetFwMgr_create };
static hnetcfg_cf fw_app_cf = { { &hnetcfg_cf_vtbl }, NetFwAuthorizedApplication_create };
static hnetcfg_cf fw_openport_cf = { { &hnetcfg_cf_vtbl }, NetFwOpenPort_create };
static hnetcfg_cf fw_policy2_cf = { { &hnetcfg_cf_vtbl }, NetFwPolicy2_create };
static hnetcfg_cf fw_rule_cf = { { &hnetcfg_cf_vtbl }, NetFwRule_create };
static hnetcfg_cf upnpnat_cf = { { &hnetcfg_cf_vtbl }, IUPnPNAT_create };

BOOL WINAPI DllMain(HINSTANCE hInstDLL, DWORD fdwReason, LPVOID reserved)
{
    TRACE("(0x%p, %ld, %p)\n", hInstDLL, fdwReason, reserved);

    switch(fdwReason) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(hInstDLL);
            break;
        case DLL_PROCESS_DETACH:
            if (reserved) break;
            release_typelib();
            break;
    }
    return TRUE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID rclsid, REFIID iid, LPVOID *ppv )
{
    IClassFactory *cf = NULL;

    TRACE("%s %s %p\n", debugstr_guid(rclsid), debugstr_guid(iid), ppv);

    if (IsEqualGUID( rclsid, &CLSID_NetFwMgr ))
    {
       cf = &fw_manager_cf.IClassFactory_iface;
    }
    else if (IsEqualGUID( rclsid, &CLSID_NetFwAuthorizedApplication ))
    {
       cf = &fw_app_cf.IClassFactory_iface;
    }
    else if (IsEqualGUID( rclsid, &CLSID_NetFwOpenPort ))
    {
       cf = &fw_openport_cf.IClassFactory_iface;
    }
    else if (IsEqualGUID( rclsid, &CLSID_NetFwPolicy2 ))
    {
       cf = &fw_policy2_cf.IClassFactory_iface;
    }
    else if (IsEqualGUID( rclsid, &CLSID_NetFwRule ))
    {
       cf = &fw_rule_cf.IClassFactory_iface;
    }
    else if (IsEqualGUID( rclsid, &CLSID_UPnPNAT ))
    {
        cf = &upnpnat_cf.IClassFactory_iface;
    }

    if (!cf) return CLASS_E_CLASSNOTAVAILABLE;
    return IClassFactory_QueryInterface( cf, iid, ppv );
}

static DWORD registered_cookies[6];

HRESULT WINAPI RegisterClassObjects( DWORD clsctx, DWORD flags )
{
    static const struct
    {
        const CLSID *clsid;
        hnetcfg_cf *cf;
    } classes[6] =
    {
        { &CLSID_NetFwMgr, &fw_manager_cf },
        { &CLSID_NetFwAuthorizedApplication, &fw_app_cf },
        { &CLSID_NetFwOpenPort, &fw_openport_cf },
        { &CLSID_NetFwPolicy2, &fw_policy2_cf },
        { &CLSID_NetFwRule, &fw_rule_cf },
        { &CLSID_UPnPNAT, &upnpnat_cf },
    };
    unsigned int i;
    HRESULT hr = S_OK;

    TRACE("(%#lx, %#lx)\n", clsctx, flags);

    for (i = 0; i < ARRAY_SIZE(classes); i++)
    {
        if (registered_cookies[i]) continue;
        hr = CoRegisterClassObject( classes[i].clsid, (IUnknown *)&classes[i].cf->IClassFactory_iface,
                                    clsctx, flags, &registered_cookies[i] );
        if (FAILED(hr)) break;
    }
    return hr;
}

HRESULT WINAPI RevokeClassObjects( void *arg1, void *arg2 )
{
    unsigned int i;
    HRESULT hr = S_OK;

    TRACE("(%p, %p)\n", arg1, arg2);

    for (i = 0; i < ARRAY_SIZE(registered_cookies); i++)
    {
        if (registered_cookies[i])
        {
            HRESULT r = CoRevokeClassObject( registered_cookies[i] );
            registered_cookies[i] = 0;
            if (SUCCEEDED(hr) && FAILED(r)) hr = r;
        }
    }
    return hr;
}

HRESULT WINAPI ReleaseSingletons( void *arg1, void *arg2 )
{
    TRACE("(%p, %p)\n", arg1, arg2);
    release_typelib();
    return S_OK;
}

void WINAPI HNetDeleteRasConnection( const GUID *guid )
{
    FIXME("(%s): stub\n", debugstr_guid(guid));
}

HRESULT WINAPI HNetFreeSharingServicesPage( void *page )
{
    FIXME("(%p): stub\n", page);
    if (!page) return E_POINTER;
    return S_OK;
}

HRESULT WINAPI HNetGetFirewallSettingsPage( IUnknown *unk, void **page )
{
    FIXME("(%p, %p): stub\n", unk, page);
    if (!page) return E_POINTER;
    *page = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HNetGetSharingServicesPage( IUnknown *unk, void **page )
{
    FIXME("(%p, %p): stub\n", unk, page);
    if (!page) return E_POINTER;
    *page = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HNetSharedAccessSettingsDlg( HWND parent, const WCHAR *connection )
{
    FIXME("(%p, %s): stub\n", parent, debugstr_w(connection));
    return E_NOTIMPL;
}

HRESULT WINAPI HNetSharingAndFirewallSettingsDlg( HWND parent, const WCHAR *connection, DWORD flags, DWORD page )
{
    FIXME("(%p, %s, %#lx, %lu): stub\n", parent, debugstr_w(connection), flags, page);
    return E_NOTIMPL;
}

HRESULT WINAPI WinBomConfigureWindowsFirewall( const WCHAR *file, const WCHAR *section )
{
    FIXME("(%s, %s): stub\n", debugstr_w(file), debugstr_w(section));
    if (!file || !section) return E_INVALIDARG;
    return S_OK;
}
