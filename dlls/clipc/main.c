/*
 * Client Licensing Platform Client Library
 *
 * Copyright 2026 Wine contributors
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

WINE_DEFAULT_DEBUG_CHANNEL(clipc);

#define CLIP_HANDLE_MAGIC 0x434c4950u

struct clip_handle
{
    DWORD magic;
};

HRESULT WINAPI GetExchangeDeviceUniqueID(void *arg1, void *arg2)
{
    FIXME("(%p, %p) stub\n", arg1, arg2);
    return E_NOTIMPL;
}

HRESULT WINAPI GetOfflineDeviceUniqueID(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI ClipCallServer(HANDLE handle, DWORD op, void *in_buf, void *out_buf)
{
    FIXME("(%p, %lu, %p, %p) stub\n", handle, op, in_buf, out_buf);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipCleanUpState(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI ClipClose(HANDLE handle)
{
    struct clip_handle *ctx = handle;

    TRACE("(%p)\n", handle);
    if (!ctx || ctx->magic != CLIP_HANDLE_MAGIC) return E_HANDLE;
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return S_OK;
}

HRESULT WINAPI ClipGatherDiagnostics(HANDLE handle, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", handle, arg2, arg3);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGenerateClientChallengeData(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGenerateDeviceLicenseRequest(HANDLE handle, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", handle, arg2, arg3);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetAssociatedResults(HANDLE handle, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4, arg5);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetDeviceHardwareData(void *out_data)
{
    FIXME("(%p) stub\n", out_data);
    if (!out_data) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetFileIdFromAssociateId(HANDLE handle, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", handle, arg2, arg3);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetIsAppLicensed(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetLicenseAndPolicyForPfn(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetLicenseData(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetQueryResults(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipGetSubscriptionStatus(void *status)
{
    FIXME("(%p) stub\n", status);
    if (!status) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipInstallLicense(HANDLE handle, const BYTE *license, DWORD size, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %lu, %p, %p) stub\n", handle, license, size, arg4, arg5);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipOpen(HANDLE *handle)
{
    struct clip_handle *ctx;

    TRACE("(%p)\n", handle);
    if (!handle) return E_INVALIDARG;
    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx) return E_OUTOFMEMORY;
    ctx->magic = CLIP_HANDLE_MAGIC;
    *handle = ctx;
    return S_OK;
}

HRESULT WINAPI ClipQueryAssociateId(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipRecordSubscriptionState(HANDLE handle, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", handle, arg2, arg3, arg4);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipRefreshLicense(HANDLE handle, void *arg2)
{
    FIXME("(%p, %p) stub\n", handle, arg2);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI ClipUninstallLicense(HANDLE handle, void *arg2)
{
    FIXME("(%p, %p) stub\n", handle, arg2);
    if (!handle) return E_HANDLE;
    return E_NOTIMPL;
}

HRESULT WINAPI SLQueryLicenseValueFromApp2(void *query)
{
    FIXME("(%p) stub\n", query);
    if (!query) return E_INVALIDARG;
    return 0xc004f012; /* SL_E_VALUE_NOT_FOUND */
}

HRESULT WINAPI SLQueryLicenseValueFromApp(LPCWSTR name, DWORD *data_type, void *data,
        DWORD data_size, DWORD *out_size)
{
    FIXME("(%s, %p, %p, %lu, %p) stub\n", debugstr_w(name), data_type, data, data_size, out_size);
    if (!name) return E_INVALIDARG;
    if (out_size) *out_size = 0;
    return 0xc004f012; /* SL_E_VALUE_NOT_FOUND */
}
