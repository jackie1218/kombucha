/*
 * Codec / Component Package Support (comppkgsup.dll)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(comppkgsup);

static LONG g_network_request_count;

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

BOOL WINAPI AreDvdCodecsEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI GetDefaultContentDecryptionModuleFactory(LPCWSTR key_system, void **factory)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_system), factory);
    if (!key_system || !factory)
        return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI GetMediaComponentPackageInfo(LPCWSTR package_name, void *flags, void **info)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(package_name), flags, info);
    if (!info)
        return E_POINTER;
    *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetMediaComponentPackageInfoInternal(LPCWSTR package_name, DWORD flags, void *p3, void **info)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(package_name), flags, p3, info);
    if (!info)
        return E_POINTER;
    *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetMediaExtensionCommunicationFactory(void **factory)
{
    FIXME("(%p) stub\n", factory);
    if (!factory)
        return E_POINTER;
    *factory = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI GetNetworkRequestCount(void)
{
    LONG count = InterlockedCompareExchange(&g_network_request_count, 0, 0);
    TRACE("() -> %ld\n", count);
    return count > 0 ? (DWORD)count : 0;
}

HRESULT WINAPI GetServerForPMP(LPCWSTR server_id, void **server)
{
    FIXME("(%s, %p) stub\n", debugstr_w(server_id), server);
    if (!server)
        return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetSystemNativeProcessorSignature(DWORD *signature)
{
    SYSTEM_INFO si;

    TRACE("(%p)\n", signature);
    if (!signature)
        return E_POINTER;
    GetNativeSystemInfo(&si);
    *signature = MAKELONG(si.wProcessorArchitecture, si.wProcessorLevel);
    return S_OK;
}

HRESULT WINAPI InstantiateComponentFromPackage(LPCWSTR package_name, LPCWSTR class_id, void **instance)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(package_name), debugstr_w(class_id), instance);
    if (!instance)
        return E_POINTER;
    *instance = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI IsMediaBehaviorEnabled(GUID media_behavior)
{
    TRACE("(%s)\n", debugstr_guid(&media_behavior));
    return FALSE;
}

HRESULT WINAPI RegisterMediaExtensionPackage(void *package_info)
{
    FIXME("(%p) stub\n", package_info);
    if (!package_info)
        return E_INVALIDARG;
    return E_ACCESSDENIED;
}

HRESULT WINAPI RegisterServerForPMP(LPCWSTR server_id, void *factory, DWORD *cookie)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(server_id), factory, cookie);
    if (!server_id || !factory || !cookie)
        return E_INVALIDARG;
    *cookie = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI RequireNetworkDuringMediaTaskCompletion(BOOL require, DWORD *new_count)
{
    LONG count;

    TRACE("(%d, %p)\n", require, new_count);
    if (require)
        count = InterlockedIncrement(&g_network_request_count);
    else
    {
        count = InterlockedDecrement(&g_network_request_count);
        if (count < 0)
        {
            InterlockedIncrement(&g_network_request_count);
            count = 0;
        }
    }
    if (new_count)
        *new_count = (DWORD)count;
    return S_OK;
}

HRESULT WINAPI UnregisterServerForPMP(DWORD cookie)
{
    FIXME("(%#lx) stub\n", cookie);
    return S_OK;
}
