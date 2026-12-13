/*
 *
 * Copyright 2015 Austin English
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

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(connect);

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI AddConnectionOptionListEntries(void *arg1, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", arg1, arg2, arg3);
    return E_NOTIMPL;
}

HRESULT WINAPI CreateVPNConnection(HWND hwnd, DWORD arg2, DWORD arg3, DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6);
    return E_NOTIMPL;
}

HRESULT WINAPI GetInternetConnected(HWND hwnd, DWORD arg2, DWORD arg3, DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6);
    return S_OK;
}

HRESULT WINAPI GetNetworkConnected(HWND hwnd, DWORD arg2, DWORD arg3, DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6);
    return S_OK;
}

HRESULT WINAPI GetVPNConnected(HWND hwnd, DWORD arg2, DWORD arg3, DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6);
    return E_NOTIMPL;
}

HRESULT WINAPI HrIsInternetConnected(void)
{
    FIXME("() stub, returning S_OK\n");
    return S_OK;
}

HRESULT WINAPI HrIsInternetConnectedGUID(const GUID *guid, BOOL *connected)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(guid), connected);
    if (connected) *connected = TRUE;
    return S_OK;
}

HRESULT WINAPI IsInternetConnected(void)
{
    FIXME("stub, faking success!\n");
    return S_OK;
}

BOOL WINAPI IsInternetConnectedGUID(const GUID *guid, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_guid(guid), flags);
    return TRUE;
}

BOOL WINAPI IsUniqueConnectionName(LPCWSTR name)
{
    FIXME("(%s) stub\n", debugstr_w(name));
    return TRUE;
}

HRESULT WINAPI RegisterPageWithPage(const GUID *page_guid, const GUID *parent_guid,
        LPCWSTR name, LPCWSTR desc, DWORD flags, DWORD arg6, void *arg7)
{
    FIXME("(%s, %s, %s, %s, %#lx, %#lx, %p) stub\n",
            debugstr_guid(page_guid), debugstr_guid(parent_guid),
            debugstr_w(name), debugstr_w(desc), flags, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI UnregisterPage(const GUID *page_guid, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_guid(page_guid), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI UnregisterPagesLink(const GUID *page_guid, const GUID *parent_guid)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(page_guid), debugstr_guid(parent_guid));
    return E_NOTIMPL;
}
