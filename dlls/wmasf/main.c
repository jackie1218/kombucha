/*
 * Windows Media ASF Support Library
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
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wmasf);

HRESULT WINAPI ASFCreateLibrary(void **library)
{
    FIXME("(%p): stub\n", library);
    if (!library) return E_POINTER;
    *library = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGetHeaderObject(void *header, const GUID *guid, DWORD *index, void **obj)
{
    FIXME("(%p, %s, %p, %p): stub\n", header, debugstr_guid(guid), index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGetRootObject(void *root, const GUID *guid, DWORD *index, void **obj)
{
    FIXME("(%p, %s, %p, %p): stub\n", root, debugstr_guid(guid), index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGetStreamPropertiesObject(void *header, DWORD *index, void **obj)
{
    FIXME("(%p, %p, %p): stub\n", header, index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFFindHeaderObject(void *header, const GUID *guid, DWORD *index, void **obj)
{
    FIXME("(%p, %s, %p, %p): stub\n", header, debugstr_guid(guid), index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFFindRootObject(void *root, const GUID *guid, DWORD *index, void **obj)
{
    FIXME("(%p, %s, %p, %p): stub\n", root, debugstr_guid(guid), index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFFindStreamPropertiesObject(void *header, DWORD *index, void **obj)
{
    FIXME("(%p, %p, %p): stub\n", header, index, obj);
    if (obj) *obj = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateAsfCellPoolAllocator(void **allocator)
{
    FIXME("(%p): stub\n", allocator);
    if (!allocator) return E_POINTER;
    *allocator = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateIndexMaker(void *arg1, DWORD flags, void **maker)
{
    FIXME("(%p, %#lx, %p): stub\n", arg1, flags, maker);
    if (!maker) return E_POINTER;
    *maker = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateIndexMakerFileSink(LPCWSTR filename, void **sink)
{
    FIXME("(%s, %p): stub\n", debugstr_w(filename), sink);
    if (!sink) return E_POINTER;
    *sink = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFAddPresDelta(void *arg1, void *arg2, DWORD delta, void *out)
{
    FIXME("(%p, %p, %lu, %p): stub\n", arg1, arg2, delta, out);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFAddSendDelta(void *arg1, void *arg2, DWORD delta, void *out)
{
    FIXME("(%p, %p, %lu, %p): stub\n", arg1, arg2, delta, out);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGUIDFromCodecID(DWORD codec_id, GUID *guid)
{
    FIXME("(%#lx, %p): stub\n", codec_id, guid);
    if (!guid) return E_POINTER;
    memset(guid, 0, sizeof(*guid));
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGUIDToCodecID(const GUID *guid, DWORD *codec_id)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(guid), codec_id);
    if (!guid || !codec_id) return E_POINTER;
    *codec_id = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFReadHeaderFromFile(LPCWSTR filename, void **header)
{
    FIXME("(%s, %p): stub\n", debugstr_w(filename), header);
    if (!header) return E_POINTER;
    *header = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCalculatePresDelta(void *arg1, void *arg2, void *arg3, void *out)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, out);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateBitrateTracker(void **tracker)
{
    FIXME("(%p): stub\n", tracker);
    if (!tracker) return E_POINTER;
    *tracker = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFWriteHeaderToFile(LPCWSTR filename, void *header)
{
    FIXME("(%s, %p): stub\n", debugstr_w(filename), header);
    if (!filename || !header) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateIOMonitor(void *arg1, DWORD flags, void **monitor)
{
    FIXME("(%p, %#lx, %p): stub\n", arg1, flags, monitor);
    if (!monitor) return E_POINTER;
    *monitor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGetDataUnitInfo(void *arg1, DWORD arg2, void *arg3, void *arg4,
                                  void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p, %p): stub\n",
          arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateMediaObjectIndexMaker(void *arg1, DWORD flags, void **maker)
{
    FIXME("(%p, %#lx, %p): stub\n", arg1, flags, maker);
    if (!maker) return E_POINTER;
    *maker = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFCreateStreamSelector(void *config, void **selector)
{
    FIXME("(%p, %p): stub\n", config, selector);
    if (!selector) return E_POINTER;
    *selector = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFGetTimeBase(void *arg1, DWORD *num, DWORD *den)
{
    FIXME("(%p, %p, %p): stub\n", arg1, num, den);
    if (num) *num = 1;
    if (den) *den = 1000;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFPresDeltaTimeToTime(void *arg1, DWORD pres_delta, ULONGLONG *out_time)
{
    FIXME("(%p, %lu, %p): stub\n", arg1, pres_delta, out_time);
    if (!out_time) return E_POINTER;
    *out_time = (ULONGLONG)pres_delta * 10000;
    return S_OK;
}

HRESULT WINAPI ASFPresDeltaToFull(void *arg1, void *arg2, void *arg3, void *out)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, out);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFPresFullToDelta(void *arg1, void *arg2, void *arg3, void *out)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, out);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFPresTimeToSendTime(void *arg1, void *pres, void *send)
{
    FIXME("(%p, %p, %p): stub\n", arg1, pres, send);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFPresTimeToTime(void *arg1, DWORD pres_time, ULONGLONG *out_time)
{
    FIXME("(%p, %lu, %p): stub\n", arg1, pres_time, out_time);
    if (!out_time) return E_POINTER;
    *out_time = (ULONGLONG)pres_time * 10000;
    return S_OK;
}

HRESULT WINAPI ASFReadHeaderFromFileHandle(HANDLE file, void **header)
{
    FIXME("(%p, %p): stub\n", file, header);
    if (!header) return E_POINTER;
    *header = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ASFSendTimeToPresTime(void *arg1, void *send, void *pres)
{
    FIXME("(%p, %p, %p): stub\n", arg1, send, pres);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFSendTimeToTime(void *arg1, DWORD send_time, ULONGLONG *out_time)
{
    FIXME("(%p, %lu, %p): stub\n", arg1, send_time, out_time);
    if (!out_time) return E_POINTER;
    *out_time = (ULONGLONG)send_time * 10000;
    return S_OK;
}

HRESULT WINAPI ASFSetDataUnitInfo(void *arg1, DWORD arg2, void *arg3, void *arg4,
                                  void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p, %p): stub\n",
          arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    return E_NOTIMPL;
}

HRESULT WINAPI ASFTimeToPresDeltaTime(void *arg1, ULONGLONG time, DWORD *out_delta)
{
    FIXME("(%p, %I64u, %p): stub\n", arg1, time, out_delta);
    if (!out_delta) return E_POINTER;
    *out_delta = (DWORD)(time / 10000);
    return S_OK;
}

HRESULT WINAPI ASFTimeToPresTime(void *arg1, ULONGLONG time, DWORD *out_pres)
{
    FIXME("(%p, %I64u, %p): stub\n", arg1, time, out_pres);
    if (!out_pres) return E_POINTER;
    *out_pres = (DWORD)(time / 10000);
    return S_OK;
}

HRESULT WINAPI ASFTimeToSendTime(void *arg1, ULONGLONG time, DWORD *out_send)
{
    FIXME("(%p, %I64u, %p): stub\n", arg1, time, out_send);
    if (!out_send) return E_POINTER;
    *out_send = (DWORD)(time / 10000);
    return S_OK;
}
