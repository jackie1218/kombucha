/*
 * XPS Services (xpsservices.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include "winerror.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(xpsservices);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI XpsServicesOrd3(void *p1, void *p2, void *p3, void *p4)
{
    FIXME("(%p, %p, %p, %p) stub\n", p1, p2, p3, p4);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd4(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd5(void *p1, void *p2, void *p3, void *p4)
{
    FIXME("(%p, %p, %p, %p) stub\n", p1, p2, p3, p4);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd6(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd7(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd8(void *p1, void *p2)
{
    FIXME("(%p, %p) stub\n", p1, p2);
    return E_NOTIMPL;
}

HRESULT WINAPI XpsServicesOrd9(void *p1, void *p2)
{
    FIXME("(%p, %p) stub\n", p1, p2);
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
