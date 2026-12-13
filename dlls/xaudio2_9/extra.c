/*
 * XAudio2 2.9 extra entry points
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

WINE_DEFAULT_DEBUG_CHANNEL(xaudio2);

extern HRESULT WINAPI CreateAudioReverb(IUnknown **out);
extern HRESULT WINAPI XAudio2Create(void **ppxa2, UINT32 flags, UINT32 proc);

HRESULT WINAPI CreateAudioReverbV2_8(IUnknown **out)
{
    TRACE("(%p)\n", out);
    return CreateAudioReverb(out);
}

HRESULT WINAPI XAudio2CreateV2_9(void **ppxa2, UINT32 flags, UINT32 proc)
{
    TRACE("(%p, %#x, %#x)\n", ppxa2, flags, proc);
    return XAudio2Create(ppxa2, flags, proc);
}

HRESULT WINAPI XAudio2CreateWithSharedContexts(void **ppxa2, UINT32 flags, UINT32 proc, UINT32 shared_contexts)
{
    TRACE("(%p, %#x, %#x, %#x)\n", ppxa2, flags, proc, shared_contexts);
    return XAudio2Create(ppxa2, flags, proc);
}
