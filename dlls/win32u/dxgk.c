/*
 * DirectX Graphics Kernel (NtDxgk*) and D3DKMT (NtGdiDdDDI*) syscalls
 *
 * Copyright 2026 Kombucha Project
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

#if 0
#pragma makedep unix
#endif

#include <stdarg.h>
#include <pthread.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "ntgdi_private.h"
#include "ntuser_private.h"
#include "win32u_syscalls.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3dkmt);

static pthread_mutex_t dxgk_lock = PTHREAD_MUTEX_INITIALIZER;
static ULONG process_sched_priority_class = 2; /* D3DKMT_SCHEDULINGPRIORITYCLASS_NORMAL */
static ULONG process_sched_priority_band = 0;
static BOOL process_device_removal_support = FALSE;
static BOOL debug_blob_collection_enabled = FALSE;
static ULONG yield_percentage = 0;
static ULONG64 memory_budget_target = 0;

struct d3dkmt_enumadapters3
{
    ULONG64 Filter;
    ULONG NumAdapters;
    D3DKMT_ADAPTERINFO *pAdapters;
};

struct d3dkmt_getscanline
{
    D3DKMT_HANDLE hAdapter;
    UINT VidPnSourceId;
    BOOLEAN InVerticalBlank;
    UINT ScanLine;
};

struct d3dkmt_getdevicestate
{
    D3DKMT_HANDLE hDevice;
    ULONG StateType;
    union
    {
        ULONG ExecutionState;
        ULONG PresentState;
        ULONG ResetState;
    } u;
};

struct d3dkmt_context_sched_priority
{
    D3DKMT_HANDLE hContext;
    INT Priority;
};

struct d3dkmt_is_feature_enabled
{
    D3DKMT_HANDLE hAdapter;
    USHORT FeatureId;
    USHORT MinSupportedVersion;
    USHORT MaxSupportedVersion;
    USHORT Version;
    BOOLEAN Enabled;
};

/* ---- NtDxgk* syscalls (45) ---- */

NTSTATUS WINAPI NtDxgkAcquireExclusiveEngineAccess( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkCancelPresents( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkCheckEngineAccess( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkCheckSinglePlaneForMultiPlaneOverlaySupport( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkConnectDoorbell( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkCreateDoorbell( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkCreateNativeFence( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkCreateTrackedWorkload( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDDisplayEnum2( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDestroyDoorbell( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkDestroyTrackedWorkload( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkDisableProcessDebugBlobCollection( void )
{
    TRACE( "()\n" );
    debug_blob_collection_enabled = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkDispMgrOperation( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDisplayMuxSwitchExecute( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDisplayMuxSwitchFinish( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDisplayMuxSwitchPrepare( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDisplayPortOperation( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkDuplicateHandle( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkEnableProcessDebugBlobCollection( void )
{
    TRACE( "()\n" );
    debug_blob_collection_enabled = TRUE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkEnumAdapters3( void *desc )
{
    struct d3dkmt_enumadapters3 *d3 = desc;
    D3DKMT_ENUMADAPTERS2 d2;
    NTSTATUS status;

    TRACE( "(%p)\n", desc );
    if (!d3) return STATUS_INVALID_PARAMETER;

    d2.NumAdapters = d3->NumAdapters;
    d2.pAdapters = d3->pAdapters;
    status = NtGdiDdDDIEnumAdapters2( &d2 );
    d3->NumAdapters = d2.NumAdapters;
    return status;
}

NTSTATUS WINAPI NtDxgkEnumProcesses( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetAvailableTrackedWorkloadIndex( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetContextQos( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetNativeFenceLogDetail( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetProcessList( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetProperties( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkGetTrackedWorkloadStatistics( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkIsFeatureEnabled( void *params )
{
    struct d3dkmt_is_feature_enabled *feat = params;

    TRACE( "(%p)\n", params );
    if (!feat) return STATUS_INVALID_PARAMETER;
    feat->Enabled = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkMapProcessDebugBlob( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkNotifyWorkSubmission( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkOpenNativeFenceFromNtHandle( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkOutputDuplPresentToHwQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkPinResources( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkRegisterVailProcess( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkResetTrackedWorkloadStatistics( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkSetContextQosOverride( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkSetProperties( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkSubmitPresentBltToHwQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkSubmitPresentToHwQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkUnmapProcessDebugBlob( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkUnpinResources( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkUpdateTrackedWorkload( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkVailConnect( void )
{
    FIXME( "() stub\n" );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtDxgkVailDisconnect( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtDxgkVailPromoteCompositionSurface( HANDLE surface, void *info )
{
    FIXME( "(%p, %p) stub\n", surface, info );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/* ---- NtGdiDdDDI* syscalls (146) ---- */

NTSTATUS WINAPI NtGdiDdDDIAbandonSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIAcquireSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIAddSurfaceToSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIAdjustFullscreenGamma( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDICacheHybridQueryValue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIChangeVideoMemoryReservation( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtGdiDdDDICheckExclusiveOwnership( void )
{
    TRACE( "()\n" );
    return FALSE;
}

NTSTATUS WINAPI NtGdiDdDDICheckMonitorPowerState( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDICheckMultiPlaneOverlaySupport( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICheckMultiPlaneOverlaySupport2( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICheckMultiPlaneOverlaySupport3( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICheckSharedResourceAccess( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIConfigureSharedResource( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDICreateBundleObject( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateContext( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateContextVirtual( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateHwContext( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateHwQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateOutputDupl( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateOverlay( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreatePagingQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateProtectedSession( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDICreateSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIDDisplayEnum( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyContext( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyHwContext( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyHwQueue( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyOutputDupl( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyOverlay( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyPagingQueue( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDestroyProtectedSession( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIDispMgrCreate( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIDispMgrSourceOperation( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIDispMgrTargetOperation( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIEvict( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIExtractBundleObject( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIFlipOverlay( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIFlushHeapTransitions( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIFreeGpuVirtualAddress( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetAllocationPriority( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetCachedHybridQueryValue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetContextInProcessSchedulingPriority( void *params )
{
    struct d3dkmt_context_sched_priority *p = params;

    TRACE( "(%p)\n", params );
    if (!p) return STATUS_INVALID_PARAMETER;
    p->Priority = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetContextSchedulingPriority( void *params )
{
    struct d3dkmt_context_sched_priority *p = params;

    TRACE( "(%p)\n", params );
    if (!p) return STATUS_INVALID_PARAMETER;
    p->Priority = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetDWMVerticalBlankEvent( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetDeviceState( void *params )
{
    struct d3dkmt_getdevicestate *state = params;

    TRACE( "(%p)\n", params );
    if (!state) return STATUS_INVALID_PARAMETER;
    if (state->StateType == 1) /* D3DKMT_DEVICESTATE_EXECUTION */
        state->u.ExecutionState = 1; /* D3DKMT_DEVICEEXECUTION_ACTIVE */
    else
        state->u.ExecutionState = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetDisplayModeList( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetMemoryBudgetTarget( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    *(ULONG64 *)params = memory_budget_target;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetMultiPlaneOverlayCaps( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetMultisampleMethodList( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetOverlayState( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetPostCompositionCaps( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetPresentHistory( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetPresentQueueEvent( D3DKMT_HANDLE adapter, HANDLE *out_event )
{
    FIXME( "(%#x, %p) stub\n", adapter, out_event );
    if (!out_event) return STATUS_INVALID_PARAMETER;
    *out_event = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetProcessDeviceRemovalSupport( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    *(BOOLEAN *)((char *)params + sizeof(HANDLE)) = process_device_removal_support;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetProcessSchedulingPriorityBand( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    *(ULONG *)params = process_sched_priority_band;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetProcessSchedulingPriorityClass( HANDLE process, ULONG *priority_class )
{
    TRACE( "(%p, %p)\n", process, priority_class );
    if (!priority_class) return STATUS_INVALID_PARAMETER;
    pthread_mutex_lock( &dxgk_lock );
    *priority_class = process_sched_priority_class;
    pthread_mutex_unlock( &dxgk_lock );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetResourcePresentPrivateDriverData( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetRuntimeData( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetScanLine( void *params )
{
    struct d3dkmt_getscanline *sl = params;

    TRACE( "(%p)\n", params );
    if (!sl) return STATUS_INVALID_PARAMETER;
    sl->InVerticalBlank = FALSE;
    sl->ScanLine = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIGetSetSwapChainMetadata( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetSharedPrimaryHandle( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetSharedResourceAdapterLuid( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetSharedResourceAdapterLuidFlipManager( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetSwapChainSurfacePhysicalAddress( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIGetYieldPercentage( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    *(ULONG *)params = yield_percentage;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIInvalidateActiveVidPn( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIInvalidateCache( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDILock( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDILock2( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIMakeResident( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIMapGpuVirtualAddress( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIMarkDeviceAsError( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDINetDispGetNextChunkInfo( HANDLE device, ULONG arg2, ULONG arg3,
                                                   void *arg4, ULONG arg5, void *arg6, ULONG *arg7 )
{
    FIXME( "(%p, %#x, %#x, %p, %#x, %p, %p) stub\n", device, arg2, arg3, arg4, arg5, arg6, arg7 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDINetDispQueryMiracastDisplayDeviceStatus( const LUID *luid, void *status_info )
{
    FIXME( "(%p, %p) stub\n", luid, status_info );
    if (!status_info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDINetDispQueryMiracastDisplayDeviceSupport( BOOLEAN *supported )
{
    TRACE( "(%p)\n", supported );
    if (!supported) return STATUS_INVALID_PARAMETER;
    *supported = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDINetDispStartMiracastDisplayDevice( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDINetDispStopMiracastDisplayDevice( const LUID *luid, ULONG flags )
{
    FIXME( "(%p, %#x) stub\n", luid, flags );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOfferAllocations( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIOpenBundleObjectNtHandleFromName( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOpenProtectedSessionFromNtHandle( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOpenSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOutputDuplGetFrameInfo( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOutputDuplGetMetaData( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOutputDuplGetPointerShapeData( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOutputDuplPresent( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIOutputDuplReleaseFrame( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIPollDisplayChildren( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIPresent( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIPresentMultiPlaneOverlay( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIPresentMultiPlaneOverlay2( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIPresentMultiPlaneOverlay3( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIPresentRedirected( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryAllocationResidency( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryClockCalibration( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryFSEBlock( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryProcessOfferInfo( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryProtectedSessionInfoFromNtHandle( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryProtectedSessionStatus( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryRemoteVidPnSourceFromGdiDisplayName( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIQueryVidPnExclusiveOwnership( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIReclaimAllocations( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIReclaimAllocations2( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIReleaseProcessVidPnSourceOwners( HANDLE process )
{
    TRACE( "(%p)\n", process );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIReleaseSwapChain( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIRemoveSurfaceFromSwapChain( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIRender( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIReserveGpuVirtualAddress( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetAllocationPriority( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetContextInProcessSchedulingPriority( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetContextSchedulingPriority( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetDisplayMode( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetDodIndirectSwapchain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetFSEBlock( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetGammaRamp( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetHwProtectionTeardownRecovery( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetMemoryBudgetTarget( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    memory_budget_target = *(const ULONG64 *)params;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetMonitorColorSpaceTransform( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetProcessDeviceRemovalSupport( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    process_device_removal_support = TRUE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetProcessSchedulingPriorityBand( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    process_sched_priority_band = *(const ULONG *)params;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetProcessSchedulingPriorityClass( HANDLE process, ULONG priority_class )
{
    TRACE( "(%p, %u)\n", process, priority_class );
    if (priority_class > 5) return STATUS_INVALID_PARAMETER;
    pthread_mutex_lock( &dxgk_lock );
    process_sched_priority_class = priority_class;
    pthread_mutex_unlock( &dxgk_lock );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetStablePowerState( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetStereoEnabled( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISetSyncRefreshCountWaitTarget( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetVidPnSourceHwProtection( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISetYieldPercentage( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    yield_percentage = *(const ULONG *)params;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISharedPrimaryLockNotification( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISharedPrimaryUnLockNotification( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISignalSynchronizationObject( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISignalSynchronizationObjectFromGpu( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISignalSynchronizationObjectFromGpu2( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISubmitCommand( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISubmitCommandToHwQueue( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDISubmitSignalSyncObjectsToHwQueue( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDISubmitWaitForSyncObjectsToHwQueue( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDITrimProcessCommitment( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIUnOrderedPresentSwapChain( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIUnlock( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIUnlock2( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIUpdateAllocationProperty( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIUpdateGpuVirtualAddress( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIUpdateOverlay( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDdDDIWaitForIdle( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIWaitForSynchronizationObject( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIWaitForSynchronizationObjectFromGpu( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIWaitForVerticalBlankEvent( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDdDDIWaitForVerticalBlankEvent2( void *params )
{
    TRACE( "(%p)\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}
