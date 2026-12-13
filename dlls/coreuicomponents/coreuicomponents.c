/*
 * CoreUI Components Client/Host (coreuicomponents.dll)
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
#include "winstring.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(coreui);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI CoreUIClientCreate(void **client)
{
    FIXME("(%p) stub\n", client);
    if (!client)
        return E_POINTER;
    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIClientTestCreate(void **client)
{
    FIXME("(%p) stub\n", client);
    if (!client)
        return E_POINTER;
    *client = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIConfigureTestHost(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI CoreUICreateDuplicateWindowFactory(void *p1, void *p2, void *p3, void *p4, void *p5, void **factory)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUICreateICoreWindowFactory(void *p1, void *p2, void *p3, void *p4, void *p5, void **factory)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUICreateICoreWindowFactoryEx(void *p1, GUID desc, ULONGLONG p3, void *p4, void *p5,
                                                ULONGLONG p6, ULONGLONG p7, DWORD p8, void **factory)
{
    FIXME("(%p, %s, %I64x, %p, %p, %I64x, %I64x, %#lx, %p) stub\n",
          p1, debugstr_guid(&desc), p3, p4, p5, p6, p7, p8, factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIFactoryCreate(void **factory)
{
    FIXME("(%p) stub\n", factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIServerCreate(void **server)
{
    FIXME("(%p) stub\n", server);
    if (!server)
        return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CoreUIServerTestCreate(void **server)
{
    FIXME("(%p) stub\n", server);
    if (!server)
        return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateNavigationClientWindowAdapter(void *p1, void *p2, void **adapter)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, adapter);
    if (!adapter)
        return E_INVALIDARG;
    *adapter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING class_id, void **factory)
{
    FIXME("(%p, %p) stub\n", class_id, factory);
    if (!factory)
        return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI MinUserGetInputHost(void **host)
{
    FIXME("(%p) stub\n", host);
    if (!host)
        return E_POINTER;
    *host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserGetInputRoutingInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    if (!info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserInputInitialize(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI MinUserNotifyOneCoreTransformMode(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserRegisterPointerInputTarget(void *p1, void *p2, void *p3, void *p4, void *p5,
                                                 void *p6, void *p7, void *p8, void *p9, void *p10,
                                                 void *p11, void *p12, void *p13)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13);
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserRequestViewHitTest(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return E_NOTIMPL;
}

HRESULT WINAPI MinUserReregisterPointerInputTargets(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI MinUserUnregisterPointerInputTarget(void *p1, void *p2, void *p3, void *p4, void *p5,
                                                   void *p6, void *p7, void *p8, void *p9, void *p10,
                                                   void *p11, void *p12)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12);
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterNavigationClientWindowAdapter(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    if (!p2)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
}
