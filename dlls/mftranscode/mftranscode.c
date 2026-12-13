/*
 * Media Foundation Transcode (mftranscode.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(mftranscode);

extern HRESULT WINAPI MFCreateTranscodeProfile(void **profile);
extern HRESULT WINAPI MFCreateTranscodeSinkActivate(void **activate);
extern HRESULT WINAPI MFCreateTranscodeTopology(void *src, LPCWSTR output_url, void *profile, void **topology);
extern HRESULT WINAPI MFCreateTranscodeTopologyFromByteStream(void *src, void *stream, void *profile, void **topology);
extern HRESULT WINAPI MFTranscodeGetAudioOutputAvailableTypes(const GUID *subtype, DWORD flags, void *config, void **types);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI GetTranscodeComponentCreator(void **creator)
{
    FIXME("(%p) stub\n", creator);
    if (!creator)
        return E_POINTER;
    *creator = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSmartRemuxEngine(void *attrs, void *callback, void **engine)
{
    FIXME("(%p, %p, %p) stub\n", attrs, callback, engine);
    if (!engine)
        return E_POINTER;
    *engine = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranscodeEngine(void *attrs, void *callback, void **engine)
{
    FIXME("(%p, %p, %p) stub\n", attrs, callback, engine);
    if (!engine)
        return E_POINTER;
    *engine = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mftranscode_MFCreateTranscodeProfile(void **profile)
{
    return MFCreateTranscodeProfile(profile);
}

HRESULT WINAPI mftranscode_MFCreateTranscodeSinkActivate(void **activate)
{
    return MFCreateTranscodeSinkActivate(activate);
}

HRESULT WINAPI mftranscode_MFCreateTranscodeTopology(void *src, LPCWSTR output_url, void *profile, void **topology)
{
    return MFCreateTranscodeTopology(src, output_url, profile, topology);
}

HRESULT WINAPI mftranscode_MFCreateTranscodeTopologyFromByteStream(void *src, void *stream, void *profile, void **topology)
{
    return MFCreateTranscodeTopologyFromByteStream(src, stream, profile, topology);
}

HRESULT WINAPI mftranscode_MFTranscodeGetAudioOutputAvailableTypes(const GUID *subtype, DWORD flags, void *config, void **types)
{
    return MFTranscodeGetAudioOutputAvailableTypes(subtype, flags, config, types);
}
