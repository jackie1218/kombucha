/*
 * Media Foundation Net Core (mfnetcore.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(mfnetcore);

extern HRESULT WINAPI MFCreateByteCacheFile(LPCWSTR url, void **cache);
extern HRESULT WINAPI MFCreateCredentialCache(void **cache);
extern HRESULT WINAPI MFCreateFileBlockMap(DWORD flags, LPCWSTR path, DWORD access, DWORD share, void *p5, void *p6, void *p7, void **out);
extern HRESULT WINAPI MFCreateProxyLocator(LPCWSTR protocol, void *config, void **locator);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

BOOL WINAPI IsLicensedComponentAC3_ENC(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLicensedComponentDOLBY(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLicensedComponentMPEG2(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLicensedComponentMPEG2_ENC(void)
{
    TRACE("()\n");
    return FALSE;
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

HRESULT WINAPI mfnetcore_MFCreateByteCacheFile(LPCWSTR url, void **cache)
{
    return MFCreateByteCacheFile(url, cache);
}

HRESULT WINAPI mfnetcore_MFCreateCredentialCache(void **cache)
{
    return MFCreateCredentialCache(cache);
}

HRESULT WINAPI mfnetcore_MFCreateFileBlockMap(DWORD flags, LPCWSTR path, DWORD access, DWORD share,
                                              void *p5, void *p6, void *p7, void **out)
{
    return MFCreateFileBlockMap(flags, path, access, share, p5, p6, p7, out);
}

HRESULT WINAPI MFCreatePartialSeekableByteStream(void *source_stream, void **out_stream)
{
    FIXME("(%p, %p) stub\n", source_stream, out_stream);
    if (!source_stream || !out_stream)
        return E_POINTER;
    *out_stream = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mfnetcore_MFCreateProxyLocator(LPCWSTR protocol, void *config, void **locator)
{
    return MFCreateProxyLocator(protocol, config, locator);
}

HRESULT WINAPI MFGetSupportedDLNAProfileInfo(void *profile_id, void **info)
{
    FIXME("(%p, %p) stub\n", profile_id, info);
    if (!info)
        return E_POINTER;
    *info = NULL;
    return E_NOTIMPL;
}
