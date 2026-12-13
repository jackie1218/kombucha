/* WinRT Windows.Networking.Hostname Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hostname);

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_Networking_HostName ))
        IActivationFactory_QueryInterface( hostname_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI CreateEndpointPairFromSockAddrs(const void *local_addr, int local_len,
        const void *remote_addr, int remote_len, void **endpoint_pair)
{
    FIXME("(%p, %d, %p, %d, %p) stub\n", local_addr, local_len, remote_addr, remote_len, endpoint_pair);
    if (!endpoint_pair) return E_POINTER;
    *endpoint_pair = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateHostNameFromSockAddr(const void *addr, int addr_len, void **hostname)
{
    FIXME("(%p, %d, %p) stub\n", addr, addr_len, hostname);
    if (!hostname) return E_POINTER;
    *hostname = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateHostNameFromString(const WCHAR *name, void **hostname)
{
    FIXME("(%s, %p) stub\n", debugstr_w(name), hostname);
    if (!hostname) return E_POINTER;
    *hostname = NULL;
    if (!name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateNetworkAdapterFromGuid(const GUID *guid, void **adapter)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(guid), adapter);
    if (!adapter) return E_POINTER;
    *adapter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetAllHostNames(void **hostnames)
{
    FIXME("(%p) stub\n", hostnames);
    if (!hostnames) return E_POINTER;
    *hostnames = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetSortedEndpointPairs(void *endpoint_pairs, DWORD options, void **sorted_pairs)
{
    FIXME("(%p, %#lx, %p) stub\n", endpoint_pairs, options, sorted_pairs);
    if (!sorted_pairs) return E_POINTER;
    *sorted_pairs = NULL;
    return E_NOTIMPL;
}
