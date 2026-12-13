/*
 * WoW64 thunks for dxgk win32u syscalls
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

#include <stdarg.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wow64win_private.h"

NTSTATUS WINAPI wow64_NtDxgkAcquireExclusiveEngineAccess( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkAcquireExclusiveEngineAccess( params );
}

NTSTATUS WINAPI wow64_NtDxgkCancelPresents( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCancelPresents( params );
}

NTSTATUS WINAPI wow64_NtDxgkCheckEngineAccess( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCheckEngineAccess( params );
}

NTSTATUS WINAPI wow64_NtDxgkCheckSinglePlaneForMultiPlaneOverlaySupport( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCheckSinglePlaneForMultiPlaneOverlaySupport( params );
}

NTSTATUS WINAPI wow64_NtDxgkConnectDoorbell( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkConnectDoorbell( params );
}

NTSTATUS WINAPI wow64_NtDxgkCreateDoorbell( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCreateDoorbell( params );
}

NTSTATUS WINAPI wow64_NtDxgkCreateNativeFence( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCreateNativeFence( params );
}

NTSTATUS WINAPI wow64_NtDxgkCreateTrackedWorkload( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkCreateTrackedWorkload( params );
}

NTSTATUS WINAPI wow64_NtDxgkDDisplayEnum2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDDisplayEnum2( params );
}

NTSTATUS WINAPI wow64_NtDxgkDestroyDoorbell( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDestroyDoorbell( params );
}

NTSTATUS WINAPI wow64_NtDxgkDestroyTrackedWorkload( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDestroyTrackedWorkload( params );
}

NTSTATUS WINAPI wow64_NtDxgkDisableProcessDebugBlobCollection( UINT *args )
{
    return NtDxgkDisableProcessDebugBlobCollection();
}

NTSTATUS WINAPI wow64_NtDxgkDispMgrOperation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDispMgrOperation( params );
}

NTSTATUS WINAPI wow64_NtDxgkDisplayMuxSwitchExecute( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDisplayMuxSwitchExecute( params );
}

NTSTATUS WINAPI wow64_NtDxgkDisplayMuxSwitchFinish( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDisplayMuxSwitchFinish( params );
}

NTSTATUS WINAPI wow64_NtDxgkDisplayMuxSwitchPrepare( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDisplayMuxSwitchPrepare( params );
}

NTSTATUS WINAPI wow64_NtDxgkDisplayPortOperation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDisplayPortOperation( params );
}

NTSTATUS WINAPI wow64_NtDxgkDuplicateHandle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkDuplicateHandle( params );
}

NTSTATUS WINAPI wow64_NtDxgkEnableProcessDebugBlobCollection( UINT *args )
{
    return NtDxgkEnableProcessDebugBlobCollection();
}

NTSTATUS WINAPI wow64_NtDxgkEnumAdapters3( UINT *args )
{
    struct
    {
        ULONG64 Filter;
        ULONG NumAdapters;
        ULONG pAdapters;
    } *desc32 = get_ptr( &args );
    struct
    {
        ULONG64 Filter;
        ULONG NumAdapters;
        void *pAdapters;
    } desc;
    NTSTATUS status;

    if (!desc32) return STATUS_INVALID_PARAMETER;
    desc.Filter = desc32->Filter;
    desc.NumAdapters = desc32->NumAdapters;
    desc.pAdapters = ULongToPtr( desc32->pAdapters );
    status = NtDxgkEnumAdapters3( &desc );
    desc32->NumAdapters = desc.NumAdapters;
    return status;
}

NTSTATUS WINAPI wow64_NtDxgkEnumProcesses( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkEnumProcesses( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetAvailableTrackedWorkloadIndex( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetAvailableTrackedWorkloadIndex( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetContextQos( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetContextQos( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetNativeFenceLogDetail( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetNativeFenceLogDetail( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetProcessList( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetProcessList( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetProperties( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetProperties( params );
}

NTSTATUS WINAPI wow64_NtDxgkGetTrackedWorkloadStatistics( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkGetTrackedWorkloadStatistics( params );
}

NTSTATUS WINAPI wow64_NtDxgkIsFeatureEnabled( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkIsFeatureEnabled( params );
}

NTSTATUS WINAPI wow64_NtDxgkMapProcessDebugBlob( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkMapProcessDebugBlob( params );
}

NTSTATUS WINAPI wow64_NtDxgkNotifyWorkSubmission( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkNotifyWorkSubmission( params );
}

NTSTATUS WINAPI wow64_NtDxgkOpenNativeFenceFromNtHandle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkOpenNativeFenceFromNtHandle( params );
}

NTSTATUS WINAPI wow64_NtDxgkOutputDuplPresentToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkOutputDuplPresentToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtDxgkPinResources( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkPinResources( params );
}

NTSTATUS WINAPI wow64_NtDxgkRegisterVailProcess( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkRegisterVailProcess( params );
}

NTSTATUS WINAPI wow64_NtDxgkResetTrackedWorkloadStatistics( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkResetTrackedWorkloadStatistics( params );
}

NTSTATUS WINAPI wow64_NtDxgkSetContextQosOverride( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkSetContextQosOverride( params );
}

NTSTATUS WINAPI wow64_NtDxgkSetProperties( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkSetProperties( params );
}

NTSTATUS WINAPI wow64_NtDxgkSubmitPresentBltToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkSubmitPresentBltToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtDxgkSubmitPresentToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkSubmitPresentToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtDxgkUnmapProcessDebugBlob( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkUnmapProcessDebugBlob( params );
}

NTSTATUS WINAPI wow64_NtDxgkUnpinResources( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkUnpinResources( params );
}

NTSTATUS WINAPI wow64_NtDxgkUpdateTrackedWorkload( UINT *args )
{
    void * params = get_ptr( &args );
    return NtDxgkUpdateTrackedWorkload( params );
}

NTSTATUS WINAPI wow64_NtDxgkVailConnect( UINT *args )
{
    return NtDxgkVailConnect();
}

NTSTATUS WINAPI wow64_NtDxgkVailDisconnect( UINT *args )
{
    return NtDxgkVailDisconnect();
}

NTSTATUS WINAPI wow64_NtDxgkVailPromoteCompositionSurface( UINT *args )
{
    HANDLE surface = get_handle( &args );
    void * info = get_ptr( &args );
    return NtDxgkVailPromoteCompositionSurface( surface, info );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIAbandonSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIAbandonSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIAcquireSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIAcquireSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIAddSurfaceToSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIAddSurfaceToSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIAdjustFullscreenGamma( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIAdjustFullscreenGamma( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICacheHybridQueryValue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICacheHybridQueryValue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIChangeVideoMemoryReservation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIChangeVideoMemoryReservation( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckExclusiveOwnership( UINT *args )
{
    return NtGdiDdDDICheckExclusiveOwnership();
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckMonitorPowerState( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICheckMonitorPowerState( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckMultiPlaneOverlaySupport( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICheckMultiPlaneOverlaySupport( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckMultiPlaneOverlaySupport2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICheckMultiPlaneOverlaySupport2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckMultiPlaneOverlaySupport3( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICheckMultiPlaneOverlaySupport3( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICheckSharedResourceAccess( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICheckSharedResourceAccess( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIConfigureSharedResource( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIConfigureSharedResource( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateBundleObject( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateBundleObject( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateContext( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateContext( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateContextVirtual( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateContextVirtual( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateHwContext( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateHwContext( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateHwQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateOutputDupl( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateOutputDupl( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateOverlay( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateOverlay( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreatePagingQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreatePagingQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateProtectedSession( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateProtectedSession( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDICreateSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDICreateSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDDisplayEnum( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDDisplayEnum( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyContext( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyContext( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyHwContext( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyHwContext( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyHwQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyOutputDupl( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyOutputDupl( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyOverlay( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyOverlay( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyPagingQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyPagingQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDestroyProtectedSession( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDestroyProtectedSession( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDispMgrCreate( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDispMgrCreate( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDispMgrSourceOperation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDispMgrSourceOperation( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIDispMgrTargetOperation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIDispMgrTargetOperation( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIEvict( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIEvict( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIExtractBundleObject( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIExtractBundleObject( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIFlipOverlay( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIFlipOverlay( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIFlushHeapTransitions( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIFlushHeapTransitions( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIFreeGpuVirtualAddress( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIFreeGpuVirtualAddress( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetAllocationPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetAllocationPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetCachedHybridQueryValue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetCachedHybridQueryValue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetContextInProcessSchedulingPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetContextInProcessSchedulingPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetContextSchedulingPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetContextSchedulingPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetDWMVerticalBlankEvent( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetDWMVerticalBlankEvent( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetDeviceState( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetDeviceState( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetDisplayModeList( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetDisplayModeList( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetMemoryBudgetTarget( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetMemoryBudgetTarget( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetMultiPlaneOverlayCaps( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetMultiPlaneOverlayCaps( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetMultisampleMethodList( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetMultisampleMethodList( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetOverlayState( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetOverlayState( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetPostCompositionCaps( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetPostCompositionCaps( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetPresentHistory( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetPresentHistory( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetPresentQueueEvent( UINT *args )
{
    D3DKMT_HANDLE adapter = get_ulong( &args );
    ULONG *out_event32 = get_ptr( &args );
    HANDLE out_event = out_event32 ? LongToHandle( *out_event32 ) : NULL;
    NTSTATUS ret = NtGdiDdDDIGetPresentQueueEvent( adapter, out_event32 ? &out_event : NULL );
    if (out_event32) *out_event32 = HandleToULong( out_event );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetProcessDeviceRemovalSupport( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetProcessDeviceRemovalSupport( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetProcessSchedulingPriorityBand( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetProcessSchedulingPriorityBand( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetProcessSchedulingPriorityClass( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG * priority_class = get_ptr( &args );
    return NtGdiDdDDIGetProcessSchedulingPriorityClass( process, priority_class );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetResourcePresentPrivateDriverData( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetResourcePresentPrivateDriverData( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetRuntimeData( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetRuntimeData( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetScanLine( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetScanLine( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetSetSwapChainMetadata( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetSetSwapChainMetadata( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetSharedPrimaryHandle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetSharedPrimaryHandle( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetSharedResourceAdapterLuid( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetSharedResourceAdapterLuid( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetSharedResourceAdapterLuidFlipManager( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetSharedResourceAdapterLuidFlipManager( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetSwapChainSurfacePhysicalAddress( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetSwapChainSurfacePhysicalAddress( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIGetYieldPercentage( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIGetYieldPercentage( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIInvalidateActiveVidPn( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIInvalidateActiveVidPn( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIInvalidateCache( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIInvalidateCache( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDILock( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDILock( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDILock2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDILock2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIMakeResident( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIMakeResident( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIMapGpuVirtualAddress( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIMapGpuVirtualAddress( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIMarkDeviceAsError( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIMarkDeviceAsError( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDINetDispGetNextChunkInfo( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    void * arg4 = get_ptr( &args );
    ULONG arg5 = get_ulong( &args );
    void * arg6 = get_ptr( &args );
    ULONG * arg7 = get_ptr( &args );
    return NtGdiDdDDINetDispGetNextChunkInfo( device, arg2, arg3, arg4, arg5, arg6, arg7 );
}

NTSTATUS WINAPI wow64_NtGdiDdDDINetDispQueryMiracastDisplayDeviceStatus( UINT *args )
{
    const LUID * luid = get_ptr( &args );
    void * status_info = get_ptr( &args );
    return NtGdiDdDDINetDispQueryMiracastDisplayDeviceStatus( luid, status_info );
}

NTSTATUS WINAPI wow64_NtGdiDdDDINetDispQueryMiracastDisplayDeviceSupport( UINT *args )
{
    BOOLEAN * supported = get_ptr( &args );
    return NtGdiDdDDINetDispQueryMiracastDisplayDeviceSupport( supported );
}

NTSTATUS WINAPI wow64_NtGdiDdDDINetDispStartMiracastDisplayDevice( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDINetDispStartMiracastDisplayDevice( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDINetDispStopMiracastDisplayDevice( UINT *args )
{
    const LUID * luid = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtGdiDdDDINetDispStopMiracastDisplayDevice( luid, flags );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOfferAllocations( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOfferAllocations( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOpenBundleObjectNtHandleFromName( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOpenBundleObjectNtHandleFromName( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOpenProtectedSessionFromNtHandle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOpenProtectedSessionFromNtHandle( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOpenSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOpenSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOutputDuplGetFrameInfo( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOutputDuplGetFrameInfo( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOutputDuplGetMetaData( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOutputDuplGetMetaData( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOutputDuplGetPointerShapeData( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOutputDuplGetPointerShapeData( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOutputDuplPresent( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOutputDuplPresent( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIOutputDuplReleaseFrame( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIOutputDuplReleaseFrame( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPollDisplayChildren( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPollDisplayChildren( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPresent( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPresent( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPresentMultiPlaneOverlay( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPresentMultiPlaneOverlay( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPresentMultiPlaneOverlay2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPresentMultiPlaneOverlay2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPresentMultiPlaneOverlay3( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPresentMultiPlaneOverlay3( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIPresentRedirected( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIPresentRedirected( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryAllocationResidency( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryAllocationResidency( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryClockCalibration( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryClockCalibration( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryFSEBlock( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryFSEBlock( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryProcessOfferInfo( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryProcessOfferInfo( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryProtectedSessionInfoFromNtHandle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryProtectedSessionInfoFromNtHandle( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryProtectedSessionStatus( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryProtectedSessionStatus( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryRemoteVidPnSourceFromGdiDisplayName( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryRemoteVidPnSourceFromGdiDisplayName( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIQueryVidPnExclusiveOwnership( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIQueryVidPnExclusiveOwnership( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIReclaimAllocations( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIReclaimAllocations( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIReclaimAllocations2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIReclaimAllocations2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIReleaseProcessVidPnSourceOwners( UINT *args )
{
    HANDLE process = get_handle( &args );
    return NtGdiDdDDIReleaseProcessVidPnSourceOwners( process );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIReleaseSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIReleaseSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIRemoveSurfaceFromSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIRemoveSurfaceFromSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIRender( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIRender( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIReserveGpuVirtualAddress( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIReserveGpuVirtualAddress( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetAllocationPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetAllocationPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetContextInProcessSchedulingPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetContextInProcessSchedulingPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetContextSchedulingPriority( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetContextSchedulingPriority( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetDisplayMode( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetDisplayMode( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetDodIndirectSwapchain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetDodIndirectSwapchain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetFSEBlock( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetFSEBlock( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetGammaRamp( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetGammaRamp( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetHwProtectionTeardownRecovery( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetHwProtectionTeardownRecovery( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetMemoryBudgetTarget( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetMemoryBudgetTarget( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetMonitorColorSpaceTransform( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetMonitorColorSpaceTransform( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetProcessDeviceRemovalSupport( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetProcessDeviceRemovalSupport( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetProcessSchedulingPriorityBand( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetProcessSchedulingPriorityBand( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetProcessSchedulingPriorityClass( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG priority_class = get_ulong( &args );
    return NtGdiDdDDISetProcessSchedulingPriorityClass( process, priority_class );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetStablePowerState( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetStablePowerState( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetStereoEnabled( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtGdiDdDDISetStereoEnabled( enable );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetSyncRefreshCountWaitTarget( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetSyncRefreshCountWaitTarget( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetVidPnSourceHwProtection( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetVidPnSourceHwProtection( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISetYieldPercentage( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISetYieldPercentage( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISharedPrimaryLockNotification( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISharedPrimaryLockNotification( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISharedPrimaryUnLockNotification( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISharedPrimaryUnLockNotification( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISignalSynchronizationObject( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISignalSynchronizationObject( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISignalSynchronizationObjectFromGpu( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISignalSynchronizationObjectFromGpu( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISignalSynchronizationObjectFromGpu2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISignalSynchronizationObjectFromGpu2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISubmitCommand( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISubmitCommand( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISubmitCommandToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISubmitCommandToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISubmitSignalSyncObjectsToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISubmitSignalSyncObjectsToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDISubmitWaitForSyncObjectsToHwQueue( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDISubmitWaitForSyncObjectsToHwQueue( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDITrimProcessCommitment( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDITrimProcessCommitment( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUnOrderedPresentSwapChain( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUnOrderedPresentSwapChain( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUnlock( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUnlock( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUnlock2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUnlock2( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUpdateAllocationProperty( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUpdateAllocationProperty( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUpdateGpuVirtualAddress( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUpdateGpuVirtualAddress( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIUpdateOverlay( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIUpdateOverlay( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIWaitForIdle( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIWaitForIdle( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIWaitForSynchronizationObject( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIWaitForSynchronizationObject( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIWaitForSynchronizationObjectFromGpu( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIWaitForSynchronizationObjectFromGpu( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIWaitForVerticalBlankEvent( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIWaitForVerticalBlankEvent( params );
}

NTSTATUS WINAPI wow64_NtGdiDdDDIWaitForVerticalBlankEvent2( UINT *args )
{
    void * params = get_ptr( &args );
    return NtGdiDdDDIWaitForVerticalBlankEvent2( params );
}
