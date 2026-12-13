/*
 * Copyright 2020 Nikolay Sivov for CodeWeavers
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
#include "objidl.h"
#include "dxgi.h"
#include "hstring.h"
#include "activation.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dcomp);

#define DCOMP_FRAME_RATE_HZ 60
#define DCOMP_FRAME_PERIOD_MS 16

typedef ULONG64 COMPOSITION_FRAME_ID;

typedef enum COMPOSITION_FRAME_ID_TYPE
{
    COMPOSITION_FRAME_ID_CREATED = 0,
    COMPOSITION_FRAME_ID_CONFIRMED = 1,
    COMPOSITION_FRAME_ID_COMPLETED = 2,
} COMPOSITION_FRAME_ID_TYPE;

typedef struct COMPOSITION_FRAME_STATS
{
    UINT64 startTime;
    UINT64 targetTime;
    UINT64 framePeriod;
} COMPOSITION_FRAME_STATS;

typedef struct COMPOSITION_TARGET_ID
{
    LUID displayAdapterLuid;
    LUID renderAdapterLuid;
    UINT vidPnSourceId;
    UINT vidPnTargetId;
    UINT uniqueId;
} COMPOSITION_TARGET_ID;

typedef struct COMPOSITION_STATS
{
    UINT presentCount;
    UINT refreshCount;
    UINT virtualRefreshCount;
    UINT64 time;
} COMPOSITION_STATS;

typedef struct COMPOSITION_TARGET_STATS
{
    UINT outstandingPresents;
    UINT64 presentTime;
    UINT64 vblankDuration;
    COMPOSITION_STATS presentedStats;
    COMPOSITION_STATS completedStats;
} COMPOSITION_TARGET_STATS;

static LONG dcomp_internal_flags;

static UINT64 dcomp_get_qpc_now(UINT64 *freq_out)
{
    LARGE_INTEGER freq, now;

    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0)
        freq.QuadPart = 10000000;
    if (!QueryPerformanceCounter(&now))
        now.QuadPart = 0;

    if (freq_out)
        *freq_out = (UINT64)freq.QuadPart;
    return (UINT64)now.QuadPart;
}

HRESULT WINAPI DCompositionCreateDevice(IDXGIDevice *dxgi_device, REFIID iid, void **device)
{
    FIXME("%p, %s, %p.\n", dxgi_device, debugstr_guid(iid), device);

    if (!device)
        return E_INVALIDARG;
    *device = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionCreateDevice2(IUnknown *rendering_device, REFIID iid, void **device)
{
    FIXME("%p, %s, %p.\n", rendering_device, debugstr_guid(iid), device);

    if (!device)
        return E_INVALIDARG;
    *device = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionCreateDevice3(IUnknown *rendering_device, REFIID iid, void **device)
{
    FIXME("%p, %s, %p.\n", rendering_device, debugstr_guid(iid), device);

    if (!device)
        return E_INVALIDARG;
    *device = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionAttachMouseDragToHwnd(void *visual, HWND hwnd, BOOL enable)
{
    FIXME("%p, %p, %d.\n", visual, hwnd, enable);

    if (!visual)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionAttachMouseWheelToHwnd(void *visual, HWND hwnd, BOOL enable)
{
    FIXME("%p, %p, %d.\n", visual, hwnd, enable);

    if (!visual)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionCreateSurfaceHandle(DWORD desired_access,
        SECURITY_ATTRIBUTES *security_attributes, HANDLE *surface_handle)
{
    FIXME("%#lx, %p, %p.\n", desired_access, security_attributes, surface_handle);

    if (!surface_handle)
        return E_INVALIDARG;
    *surface_handle = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionCreateSharedVisualHandle(void **visual_handle)
{
    FIXME("%p.\n", visual_handle);

    if (!visual_handle)
        return E_INVALIDARG;
    *visual_handle = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DCompositionGetFrameId(COMPOSITION_FRAME_ID_TYPE frame_id_type,
        COMPOSITION_FRAME_ID *frame_id)
{
    UINT64 freq, now, created_id;

    TRACE("%d, %p.\n", frame_id_type, frame_id);

    if (!frame_id)
        return E_INVALIDARG;

    if (frame_id_type != COMPOSITION_FRAME_ID_CREATED &&
        frame_id_type != COMPOSITION_FRAME_ID_CONFIRMED &&
        frame_id_type != COMPOSITION_FRAME_ID_COMPLETED)
    {
        return E_INVALIDARG;
    }

    now = dcomp_get_qpc_now(&freq);
    created_id = 3 + (now / (freq / DCOMP_FRAME_RATE_HZ));

    if (frame_id_type == COMPOSITION_FRAME_ID_CREATED)
        *frame_id = created_id;
    else if (frame_id_type == COMPOSITION_FRAME_ID_CONFIRMED)
        *frame_id = created_id - 1;
    else
        *frame_id = created_id - 2;

    return S_OK;
}

HRESULT WINAPI DCompositionGetStatistics(COMPOSITION_FRAME_ID frame_id,
        COMPOSITION_FRAME_STATS *frame_stats, UINT target_id_count,
        COMPOSITION_TARGET_ID *target_ids, UINT *actual_target_id_count)
{
    UINT64 freq, now, period;

    TRACE("%I64u, %p, %u, %p, %p.\n", frame_id, frame_stats, target_id_count,
          target_ids, actual_target_id_count);

    if (!frame_stats || !frame_id)
        return E_INVALIDARG;
    if (target_id_count && !target_ids)
        return E_INVALIDARG;

    now = dcomp_get_qpc_now(&freq);
    period = freq / DCOMP_FRAME_RATE_HZ;
    if (!period)
        period = 1;

    frame_stats->framePeriod = period;
    frame_stats->startTime = now;
    frame_stats->targetTime = now + period;

    if (actual_target_id_count)
        *actual_target_id_count = 0;

    return S_OK;
}

HRESULT WINAPI DCompositionGetTargetStatistics(COMPOSITION_FRAME_ID frame_id,
        const COMPOSITION_TARGET_ID *target_id, COMPOSITION_TARGET_STATS *target_stats)
{
    UINT64 freq, now, period;

    TRACE("%I64u, %p, %p.\n", frame_id, target_id, target_stats);

    if (!frame_id || !target_id || !target_stats)
        return E_INVALIDARG;

    now = dcomp_get_qpc_now(&freq);
    period = freq / DCOMP_FRAME_RATE_HZ;
    if (!period)
        period = 1;

    memset(target_stats, 0, sizeof(*target_stats));
    target_stats->presentTime = now;
    target_stats->vblankDuration = period;
    target_stats->presentedStats.presentCount = 1;
    target_stats->presentedStats.refreshCount = 1;
    target_stats->presentedStats.virtualRefreshCount = 1;
    target_stats->presentedStats.time = now;
    target_stats->completedStats = target_stats->presentedStats;

    return S_OK;
}

HRESULT WINAPI DCompositionBoostCompositorClock(BOOL enable)
{
    TRACE("%d.\n", enable);
    return S_OK;
}

DWORD WINAPI DCompositionWaitForCompositorClock(UINT count, const HANDLE *handles,
        DWORD timeout_ms)
{
    DWORD wait_ms, ret;

    TRACE("%u, %p, %lu.\n", count, handles, timeout_ms);

    if (count && !handles)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return WAIT_FAILED;
    }

    wait_ms = (timeout_ms < DCOMP_FRAME_PERIOD_MS) ? timeout_ms : DCOMP_FRAME_PERIOD_MS;

    if (count)
    {
        ret = WaitForMultipleObjects(count, handles, FALSE, wait_ms);
        if (ret != WAIT_TIMEOUT)
            return ret;
    }
    else if (wait_ms)
    {
        Sleep(wait_ms);
    }

    if (timeout_ms < DCOMP_FRAME_PERIOD_MS)
        return WAIT_TIMEOUT;

    return WAIT_OBJECT_0 + count;
}

HRESULT WINAPI CreatePresentationFactory(IUnknown *d3d_device, REFIID iid,
        void **presentation_factory)
{
    FIXME("%p, %s, %p.\n", d3d_device, debugstr_guid(iid), presentation_factory);

    if (!presentation_factory)
        return E_POINTER;
    *presentation_factory = NULL;

    if (!d3d_device || !iid)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI CompileEffectDescription(const void *desc, void **compiled)
{
    FIXME("%p, %p.\n", desc, compiled);

    if (!compiled)
        return E_POINTER;
    *compiled = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI CreateEffectDescription(void *effect_source, void *anim_props, void **desc)
{
    FIXME("%p, %p, %p.\n", effect_source, anim_props, desc);

    if (!desc)
        return E_POINTER;
    *desc = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DeserializeEffectDescription(const void *data, ULONG size, void **desc)
{
    FIXME("%p, %lu, %p.\n", data, size, desc);

    if (!desc)
        return E_POINTER;
    *desc = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI SerializeEffectDescription(const void *desc, void **serialized)
{
    FIXME("%p, %p.\n", desc, serialized);

    if (!serialized)
        return E_POINTER;
    *serialized = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    FIXME("%p, %p.\n", classid, factory);

    if (!factory)
        return E_POINTER;
    *factory = NULL;

    if (!classid)
        return E_INVALIDARG;

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("%s, %s, %p.\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DwmEnableMMCSS(BOOL enable)
{
    TRACE("%d.\n", enable);
    return S_OK;
}

HRESULT WINAPI DwmFlush(void)
{
    TRACE("().\n");
    return S_OK;
}

HRESULT WINAPI DwmpEnableDDASupport(void)
{
    TRACE("().\n");
    return S_OK;
}

HRESULT WINAPI dcomp_ordinal_1031(void *arg1, void *arg2, void *arg3)
{
    FIXME("%p, %p, %p.\n", arg1, arg2, arg3);
    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1038(HANDLE handle, void **out)
{
    FIXME("%p, %p.\n", handle, out);

    if (!handle || !out)
        return E_INVALIDARG;
    *out = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1039(void *arg1, void *arg2, void **out)
{
    FIXME("%p, %p, %p.\n", arg1, arg2, out);

    if (!arg2 || !out)
        return E_INVALIDARG;
    *out = NULL;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1041(void *arg1, void **out_obj, HANDLE *out_handle)
{
    FIXME("%p, %p, %p.\n", arg1, out_obj, out_handle);

    if (!out_obj || !out_handle)
        return E_INVALIDARG;
    *out_obj = NULL;
    *out_handle = INVALID_HANDLE_VALUE;

    return E_NOTIMPL;
}

HRESULT WINAPI dcomp_ordinal_1042(DWORD flags)
{
    TRACE("%#lx.\n", flags);
    InterlockedExchange(&dcomp_internal_flags, (LONG)flags);
    return S_OK;
}
