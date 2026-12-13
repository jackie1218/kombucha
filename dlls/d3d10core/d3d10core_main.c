/*
 * Copyright 2008 Henri Verbeet for CodeWeavers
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
 *
 */

#include "wine/debug.h"

#include "initguid.h"

#define COBJMACROS
#include "d3d10.h"
#include "winternl.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3d10core);

HRESULT WINAPI __wine_dxgi_d3d10_create_device(HMODULE d3d11, IDXGIFactory *factory, IDXGIAdapter *adapter,
        unsigned int flags, const D3D_FEATURE_LEVEL *feature_levels, unsigned int level_count, void **device);

HRESULT WINAPI D3D10CoreRegisterLayers(void)
{
    TRACE("\n");

    return E_NOTIMPL;
}

HRESULT WINAPI D3D10CoreCreateDevice(IDXGIFactory *factory, IDXGIAdapter *adapter,
        unsigned int flags, D3D_FEATURE_LEVEL feature_level, ID3D10Device **device)
{
    IUnknown *dxgi_device;
    HMODULE d3d11;
    HRESULT hr;

    TRACE("factory %p, adapter %p, flags %#x, feature_level %#x, device %p.\n",
            factory, adapter, flags, feature_level, device);

    d3d11 = LoadLibraryA("d3d11.dll");
    hr = __wine_dxgi_d3d10_create_device(d3d11, factory, adapter, flags, &feature_level, 1, (void **)&dxgi_device);
    FreeLibrary(d3d11);
    if (FAILED(hr))
    {
        WARN("Failed to create device, hr %#lx.\n", hr);
        return hr;
    }

    hr = IUnknown_QueryInterface(dxgi_device, &IID_ID3D10Device, (void **)device);
    IUnknown_Release(dxgi_device);
    if (FAILED(hr))
    {
        ERR("Failed to query ID3D10Device interface, returning E_FAIL.\n");
        return E_FAIL;
    }

    return S_OK;
}

UINT64 WINAPI D3D10CoreGetVersion(void)
{
    TRACE("\n");
    return 0x000a000100041770ULL;
}

HRESULT WINAPI D3D10CoreGetSupportedVersions(UINT num_versions, UINT64 *versions, UINT *out_count)
{
    TRACE("num_versions %u, versions %p, out_count %p.\n", num_versions, versions, out_count);
    return E_NOTIMPL;
}

HRESULT WINAPI OpenAdapter10(void *open_data)
{
    FIXME("open_data %p stub.\n", open_data);
    return open_data ? E_FAIL : E_INVALIDARG;
}

HRESULT WINAPI OpenAdapter10_2(void *open_data)
{
    FIXME("open_data %p stub.\n", open_data);
    return open_data ? E_FAIL : E_INVALIDARG;
}

#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#endif
#ifndef STATUS_UNSUCCESSFUL
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001L)
#endif
#ifndef STATUS_NOT_IMPLEMENTED
#define STATUS_NOT_IMPLEMENTED ((NTSTATUS)0xC0000002L)
#endif
#ifndef STATUS_INVALID_PARAMETER
#define STATUS_INVALID_PARAMETER ((NTSTATUS)0xC000000DL)
#endif

NTSTATUS WINAPI D3DKMTCloseAdapter(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTCreateAllocation(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTCreateContext(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTCreateDevice(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTCreateSynchronizationObject(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTDestroyAllocation(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTDestroyContext(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTDestroyDevice(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTDestroySynchronizationObject(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTEscape(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTGetContextSchedulingPriority(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTGetDeviceState(void *param)
{
    DWORD *data = param;

    TRACE("param %p.\n", param);
    if (!data)
        return STATUS_INVALID_PARAMETER;
    if (data[1] == 1 || data[1] == 2)
    {
        memset(&data[2], 0, 32);
        return STATUS_SUCCESS;
    }
    return STATUS_UNSUCCESSFUL;
}

NTSTATUS WINAPI D3DKMTGetDisplayModeList(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTGetMultisampleMethodList(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTGetRuntimeData(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTGetSharedPrimaryHandle(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTLock(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTOpenAdapterFromHdc(void *param)
{
    DWORD *data = param;

    TRACE("param %p.\n", param);
    if (!data)
        return STATUS_INVALID_PARAMETER;
    data[1] = 0x0f0f;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTOpenResource(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI D3DKMTPresent(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTQueryAdapterInfo(void *param)
{
    TRACE("param %p.\n", param);
    if (!param)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTQueryAllocationResidency(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTQueryResourceInfo(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI D3DKMTRender(void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetAllocationPriority(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetContextSchedulingPriority(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetDisplayMode(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetDisplayPrivateDriverFormat(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetGammaRamp(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSetVidPnSourceOwner(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTSignalSynchronizationObject(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTUnlock(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTWaitForSynchronizationObject(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI D3DKMTWaitForVerticalBlankEvent(const void *param)
{
    TRACE("param %p.\n", param);
    return STATUS_SUCCESS;
}
