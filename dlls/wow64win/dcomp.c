/*
 * WoW64 thunks for dcomp win32u syscalls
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

NTSTATUS WINAPI wow64_NtBindCompositionSurface( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    HANDLE buffer = get_handle( &args );
    ULONG usage = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    void * out_info = get_ptr( &args );
    return NtBindCompositionSurface( surface, luid, buffer, usage, flags, out_info );
}

NTSTATUS WINAPI wow64_NtCloseCompositionInputSink( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtCloseCompositionInputSink( handle );
}

NTSTATUS WINAPI wow64_NtCompositionInputThread( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    void * arg2 = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    return NtCompositionInputThread( arg1, arg2, arg3 );
}

NTSTATUS WINAPI wow64_NtCompositionSetDropTarget( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void * target = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtCompositionSetDropTarget( handle, target, flags );
}

NTSTATUS WINAPI wow64_NtCompositorNotifyExitWindows( UINT *args )
{
    return NtCompositorNotifyExitWindows();
}

NTSTATUS WINAPI wow64_NtCompositorNotifyForegroundChanged( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtCompositorNotifyForegroundChanged( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtCompositorUpdateLastInputTime( UINT *args )
{
    ULONG time = get_ulong( &args );
    return NtCompositorUpdateLastInputTime( time );
}

NTSTATUS WINAPI wow64_NtConfirmCompositionSurfaceIndependentFlipEntry( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    void * arg5 = get_ptr( &args );
    return NtConfirmCompositionSurfaceIndependentFlipEntry( surface, luid, arg3, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtCreateCompositionInputSink( UINT *args )
{
    const void * params = get_ptr( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtCreateCompositionInputSink( params, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtCreateCompositionSurfaceHandle( UINT *args )
{
    void * sec_attr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtCreateCompositionSurfaceHandle( sec_attr, access, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtCreateImplicitCompositionInputSink( UINT *args )
{
    const void * params = get_ptr( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtCreateImplicitCompositionInputSink( params, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionAddCrossDeviceVisualChild( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    ULONG child = get_ulong( &args );
    BOOL insert_above = get_ulong( &args );
    ULONG ref_visual = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    return NtDCompositionAddCrossDeviceVisualChild( channel, visual, child, insert_above, ref_visual, arg6, arg7 );
}

NTSTATUS WINAPI wow64_NtDCompositionBeginFrame( UINT *args )
{
    HANDLE conn = get_handle( &args );
    const void * params = get_ptr( &args );
    void * out_frame_id = get_ptr( &args );
    return NtDCompositionBeginFrame( conn, params, out_frame_id );
}

NTSTATUS WINAPI wow64_NtDCompositionConnectPipe( UINT *args )
{
    const void * name = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_pipe32 = get_ptr( &args );
    HANDLE out_pipe = out_pipe32 ? LongToHandle( *out_pipe32 ) : NULL;
    NTSTATUS ret = NtDCompositionConnectPipe( name, flags, out_pipe32 ? &out_pipe : NULL );
    if (out_pipe32) *out_pipe32 = HandleToULong( out_pipe );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionCreateAndBindSharedSection( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG resource = get_ulong( &args );
    SIZE_T size = get_ulong( &args );
    ULONG *out_section32 = get_ptr( &args );
    HANDLE out_section = out_section32 ? LongToHandle( *out_section32 ) : NULL;
    NTSTATUS ret = NtDCompositionCreateAndBindSharedSection( channel, resource, size, out_section32 ? &out_section : NULL );
    if (out_section32) *out_section32 = HandleToULong( out_section );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionCreateBufferCollection( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG *out_collection32 = get_ptr( &args );
    HANDLE out_collection = out_collection32 ? LongToHandle( *out_collection32 ) : NULL;
    NTSTATUS ret = NtDCompositionCreateBufferCollection( channel, arg2, arg3, arg4, out_collection32 ? &out_collection : NULL );
    if (out_collection32) *out_collection32 = HandleToULong( out_collection );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionCreateDwmChannel( UINT *args )
{
    ULONG *out_channel32 = get_ptr( &args );
    HANDLE out_channel = out_channel32 ? LongToHandle( *out_channel32 ) : NULL;
    NTSTATUS ret = NtDCompositionCreateDwmChannel( out_channel32 ? &out_channel : NULL );
    if (out_channel32) *out_channel32 = HandleToULong( out_channel );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionDiscardFrame( UINT *args )
{
    HANDLE conn = get_handle( &args );
    const void * frame_id = get_ptr( &args );
    return NtDCompositionDiscardFrame( conn, frame_id );
}

NTSTATUS WINAPI wow64_NtDCompositionDuplicateHandleToProcess( UINT *args )
{
    HANDLE handle = get_handle( &args );
    HANDLE process = get_handle( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtDCompositionDuplicateHandleToProcess( handle, process, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionDuplicateSwapchainHandleToDwm( UINT *args )
{
    HANDLE swapchain = get_handle( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtDCompositionDuplicateSwapchainHandleToDwm( swapchain, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionGetBatchId( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG type = get_ulong( &args );
    ULONG * out_batch_id = get_ptr( &args );
    return NtDCompositionGetBatchId( channel, type, out_batch_id );
}

NTSTATUS WINAPI wow64_NtDCompositionGetChannels( UINT *args )
{
    ULONG * count = get_ptr( &args );
    ULONG max_count = get_ulong( &args );
    ULONG *handles32 = get_ptr( &args );
    HANDLE handles = handles32 ? LongToHandle( *handles32 ) : NULL;
    ULONG * out_len = get_ptr( &args );
    NTSTATUS ret = NtDCompositionGetChannels( count, max_count, handles32 ? &handles : NULL, out_len );
    if (handles32) *handles32 = HandleToULong( handles );
    return ret;
}

NTSTATUS WINAPI wow64_NtDCompositionGetConnectionBatch( UINT *args )
{
    HANDLE conn = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtDCompositionGetConnectionBatch( conn, buf, size );
}

NTSTATUS WINAPI wow64_NtDCompositionGetDeletedResources( UINT *args )
{
    HANDLE channel = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG max_count = get_ulong( &args );
    ULONG * out_count = get_ptr( &args );
    return NtDCompositionGetDeletedResources( channel, buf, max_count, out_count );
}

NTSTATUS WINAPI wow64_NtDCompositionGetFrameLegacyTokens( UINT *args )
{
    HANDLE conn = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtDCompositionGetFrameLegacyTokens( conn, buf, size );
}

NTSTATUS WINAPI wow64_NtDCompositionGetFrameSurfaceUpdates( UINT *args )
{
    HANDLE conn = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtDCompositionGetFrameSurfaceUpdates( conn, buf, size );
}

NTSTATUS WINAPI wow64_NtDCompositionGetMaterialProperty( UINT *args )
{
    ULONG prop = get_ulong( &args );
    void * out_val = get_ptr( &args );
    return NtDCompositionGetMaterialProperty( prop, out_val );
}

NTSTATUS WINAPI wow64_NtDCompositionNotifySuperWetInkWork( UINT *args )
{
    ULONG flags = get_ulong( &args );
    return NtDCompositionNotifySuperWetInkWork( flags );
}

NTSTATUS WINAPI wow64_NtDCompositionReferenceSharedResourceOnDwmChannel( UINT *args )
{
    HANDLE channel = get_handle( &args );
    HANDLE resource = get_handle( &args );
    ULONG type = get_ulong( &args );
    void * arg4 = get_ptr( &args );
    void * arg5 = get_ptr( &args );
    return NtDCompositionReferenceSharedResourceOnDwmChannel( channel, resource, type, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtDCompositionRegisterThumbnailVisual( UINT *args )
{
    HWND hwnd_dest = get_handle( &args );
    HWND hwnd_src = get_handle( &args );
    ULONG arg3 = get_ulong( &args );
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    ULONG arg8 = get_ulong( &args );
    ULONG arg9 = get_ulong( &args );
    return NtDCompositionRegisterThumbnailVisual( hwnd_dest, hwnd_src, arg3, channel, visual, arg6, arg7, arg8, arg9 );
}

NTSTATUS WINAPI wow64_NtDCompositionRegisterVirtualDesktopVisual( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    void * info = get_ptr( &args );
    return NtDCompositionRegisterVirtualDesktopVisual( channel, visual, info );
}

NTSTATUS WINAPI wow64_NtDCompositionRemoveCrossDeviceVisualChild( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    ULONG child = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    return NtDCompositionRemoveCrossDeviceVisualChild( channel, visual, child, arg4 );
}

NTSTATUS WINAPI wow64_NtDCompositionRetireFrame( UINT *args )
{
    HANDLE conn = get_handle( &args );
    const void * frame_id = get_ptr( &args );
    void * info = get_ptr( &args );
    return NtDCompositionRetireFrame( conn, frame_id, info );
}

NTSTATUS WINAPI wow64_NtDCompositionSendDwmLpcMessage( UINT *args )
{
    void * msg = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtDCompositionSendDwmLpcMessage( msg, size );
}

NTSTATUS WINAPI wow64_NtDCompositionSetBlurredWallpaperSurface( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const RECT * rect = get_ptr( &args );
    return NtDCompositionSetBlurredWallpaperSurface( surface, rect );
}

NTSTATUS WINAPI wow64_NtDCompositionSetChannelConnectionId( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    return NtDCompositionSetChannelConnectionId( channel, arg2, arg3, arg4 );
}

NTSTATUS WINAPI wow64_NtDCompositionSetChildRootVisual( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    return NtDCompositionSetChildRootVisual( channel, visual );
}

NTSTATUS WINAPI wow64_NtDCompositionSetDebugCounter( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtDCompositionSetDebugCounter( channel, flags );
}

NTSTATUS WINAPI wow64_NtDCompositionSetMaterialProperty( UINT *args )
{
    ULONG prop = get_ulong( &args );
    const void * val = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtDCompositionSetMaterialProperty( prop, val, size );
}

NTSTATUS WINAPI wow64_NtDCompositionSubmitDWMBatch( UINT *args )
{
    HANDLE channel = get_handle( &args );
    void * batch = get_ptr( &args );
    return NtDCompositionSubmitDWMBatch( channel, batch );
}

NTSTATUS WINAPI wow64_NtDCompositionSuspendAnimations( UINT *args )
{
    HANDLE handle = get_handle( &args );
    BOOL suspend = get_ulong( &args );
    return NtDCompositionSuspendAnimations( handle, suspend );
}

NTSTATUS WINAPI wow64_NtDCompositionSyncWait( UINT *args )
{
    HANDLE sync_obj = get_handle( &args );
    return NtDCompositionSyncWait( sync_obj );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryAnimationScenarioBegin( UINT *args )
{
    const void * id = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtDCompositionTelemetryAnimationScenarioBegin( id, flags, info );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryAnimationScenarioReference( UINT *args )
{
    const void * id = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtDCompositionTelemetryAnimationScenarioReference( id, flags, info );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryAnimationScenarioUnreference( UINT *args )
{
    const void * id = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtDCompositionTelemetryAnimationScenarioUnreference( id, flags, info );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryTouchInteractionBegin( UINT *args )
{
    const void * id = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtDCompositionTelemetryTouchInteractionBegin( id, flags, info );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryTouchInteractionEnd( UINT *args )
{
    const void * id = get_ptr( &args );
    return NtDCompositionTelemetryTouchInteractionEnd( id );
}

NTSTATUS WINAPI wow64_NtDCompositionTelemetryTouchInteractionUpdate( UINT *args )
{
    const void * id = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtDCompositionTelemetryTouchInteractionUpdate( id, flags, info );
}

NTSTATUS WINAPI wow64_NtDCompositionUpdatePointerCapture( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtDCompositionUpdatePointerCapture( channel, flags );
}

NTSTATUS WINAPI wow64_NtDCompositionWaitForChannel( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtDCompositionWaitForChannel( channel, flags );
}

NTSTATUS WINAPI wow64_NtDesktopCaptureBits( UINT *args )
{
    const void * luid = get_ptr( &args );
    INT x = get_ulong( &args );
    INT y = get_ulong( &args );
    INT width = get_ulong( &args );
    INT height = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG format = get_ulong( &args );
    void * bits = get_ptr( &args );
    return NtDesktopCaptureBits( luid, x, y, width, height, flags, format, bits );
}

NTSTATUS WINAPI wow64_NtDuplicateCompositionInputSink( UINT *args )
{
    HANDLE src = get_handle( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtDuplicateCompositionInputSink( src, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtEnableOneCoreTransformMode( UINT *args )
{
    return NtEnableOneCoreTransformMode();
}

NTSTATUS WINAPI wow64_NtFlipObjectAddContent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG type = get_ulong( &args );
    const void * content = get_ptr( &args );
    void * out_id = get_ptr( &args );
    return NtFlipObjectAddContent( obj, type, content, out_id );
}

NTSTATUS WINAPI wow64_NtFlipObjectAddPoolBuffer( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * luid = get_ptr( &args );
    HANDLE buffer = get_handle( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    void * out_id = get_ptr( &args );
    return NtFlipObjectAddPoolBuffer( obj, luid, buffer, arg4, arg5, out_id );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerAcquirePresent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    void * arg4 = get_ptr( &args );
    void * arg5 = get_ptr( &args );
    return NtFlipObjectConsumerAcquirePresent( obj, arg2, arg3, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerAdjustUsageReference( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    LONG delta = get_ulong( &args );
    return NtFlipObjectConsumerAdjustUsageReference( obj, id, delta );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerBeginProcessPresent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    void * arg2 = get_ptr( &args );
    void * arg3 = get_ptr( &args );
    return NtFlipObjectConsumerBeginProcessPresent( obj, arg2, arg3 );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerEndProcessPresent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    return NtFlipObjectConsumerEndProcessPresent( obj );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerPostMessage( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * msg = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtFlipObjectConsumerPostMessage( obj, msg, size );
}

NTSTATUS WINAPI wow64_NtFlipObjectConsumerQueryBufferInfo( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtFlipObjectConsumerQueryBufferInfo( obj, id, info, size );
}

NTSTATUS WINAPI wow64_NtFlipObjectCreate( UINT *args )
{
    ACCESS_MASK access = get_ulong( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtFlipObjectCreate( access, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtFlipObjectDisconnectEndpoint( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG endpoint = get_ulong( &args );
    return NtFlipObjectDisconnectEndpoint( obj, endpoint );
}

NTSTATUS WINAPI wow64_NtFlipObjectEnablePresentStatisticsType( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG type = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtFlipObjectEnablePresentStatisticsType( obj, type, enable );
}

NTSTATUS WINAPI wow64_NtFlipObjectOpen( UINT *args )
{
    HANDLE src = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtFlipObjectOpen( src, access, flags, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtFlipObjectPresentCancel( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    return NtFlipObjectPresentCancel( obj, id );
}

NTSTATUS WINAPI wow64_NtFlipObjectQueryBufferAvailableEvent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    ULONG *out_event32 = get_ptr( &args );
    HANDLE out_event = out_event32 ? LongToHandle( *out_event32 ) : NULL;
    NTSTATUS ret = NtFlipObjectQueryBufferAvailableEvent( obj, id, out_event32 ? &out_event : NULL );
    if (out_event32) *out_event32 = HandleToULong( out_event );
    return ret;
}

NTSTATUS WINAPI wow64_NtFlipObjectQueryEndpointConnected( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG endpoint = get_ulong( &args );
    BOOL * connected = get_ptr( &args );
    return NtFlipObjectQueryEndpointConnected( obj, endpoint, connected );
}

NTSTATUS WINAPI wow64_NtFlipObjectQueryLostEvent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG *out_event32 = get_ptr( &args );
    HANDLE out_event = out_event32 ? LongToHandle( *out_event32 ) : NULL;
    NTSTATUS ret = NtFlipObjectQueryLostEvent( obj, out_event32 ? &out_event : NULL );
    if (out_event32) *out_event32 = HandleToULong( out_event );
    return ret;
}

NTSTATUS WINAPI wow64_NtFlipObjectQueryNextMessageToProducer( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG * out_size = get_ptr( &args );
    return NtFlipObjectQueryNextMessageToProducer( obj, out_size );
}

NTSTATUS WINAPI wow64_NtFlipObjectReadNextMessageToProducer( UINT *args )
{
    HANDLE obj = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtFlipObjectReadNextMessageToProducer( obj, buf, size );
}

NTSTATUS WINAPI wow64_NtFlipObjectRemoveContent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    return NtFlipObjectRemoveContent( obj, id );
}

NTSTATUS WINAPI wow64_NtFlipObjectRemovePoolBuffer( UINT *args )
{
    HANDLE obj = get_handle( &args );
    const void * id = get_ptr( &args );
    return NtFlipObjectRemovePoolBuffer( obj, id );
}

NTSTATUS WINAPI wow64_NtFlipObjectSetContent( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG type = get_ulong( &args );
    const void * id = get_ptr( &args );
    const void * content = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtFlipObjectSetContent( obj, type, id, content, flags );
}

NTSTATUS WINAPI wow64_NtFlipObjectSetMaximumBackchannelQueueDepth( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG depth = get_ulong( &args );
    return NtFlipObjectSetMaximumBackchannelQueueDepth( obj, depth );
}

NTSTATUS WINAPI wow64_NtIsOneCoreTransformMode( UINT *args )
{
    return NtIsOneCoreTransformMode();
}

NTSTATUS WINAPI wow64_NtMapVisualRelativePoints( UINT *args )
{
    HWND hwnd_from = get_handle( &args );
    HWND hwnd_to = get_handle( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG count = get_ulong( &args );
    const POINT * in_pts = get_ptr( &args );
    POINT * out_pts = get_ptr( &args );
    return NtMapVisualRelativePoints( hwnd_from, hwnd_to, arg3, arg4, count, in_pts, out_pts );
}

NTSTATUS WINAPI wow64_NtModerncoreCreateDCompositionHwndTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL topmost = get_ulong( &args );
    ULONG *out_target32 = get_ptr( &args );
    HANDLE out_target = out_target32 ? LongToHandle( *out_target32 ) : NULL;
    NTSTATUS ret = NtModerncoreCreateDCompositionHwndTarget( hwnd, flags, topmost, out_target32 ? &out_target : NULL );
    if (out_target32) *out_target32 = HandleToULong( out_target );
    return ret;
}

NTSTATUS WINAPI wow64_NtModerncoreDestroyDCompositionHwndTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL topmost = get_ulong( &args );
    return NtModerncoreDestroyDCompositionHwndTarget( hwnd, flags, topmost );
}

NTSTATUS WINAPI wow64_NtModerncoreGetNavigationWindowVisual( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_visual32 = get_ptr( &args );
    HANDLE out_visual = out_visual32 ? LongToHandle( *out_visual32 ) : NULL;
    NTSTATUS ret = NtModerncoreGetNavigationWindowVisual( hwnd, flags, out_visual32 ? &out_visual : NULL );
    if (out_visual32) *out_visual32 = HandleToULong( out_visual );
    return ret;
}

NTSTATUS WINAPI wow64_NtModerncoreGetResizeDCompositionSynchronizationObject( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_sync32 = get_ptr( &args );
    HANDLE out_sync = out_sync32 ? LongToHandle( *out_sync32 ) : NULL;
    NTSTATUS ret = NtModerncoreGetResizeDCompositionSynchronizationObject( hwnd, flags, out_sync32 ? &out_sync : NULL );
    if (out_sync32) *out_sync32 = HandleToULong( out_sync );
    return ret;
}

NTSTATUS WINAPI wow64_NtModerncoreGetWindowContentVisual( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    ULONG *out_visual32 = get_ptr( &args );
    HANDLE out_visual = out_visual32 ? LongToHandle( *out_visual32 ) : NULL;
    NTSTATUS ret = NtModerncoreGetWindowContentVisual( hwnd, flags, arg3, out_visual32 ? &out_visual : NULL );
    if (out_visual32) *out_visual32 = HandleToULong( out_visual );
    return ret;
}

NTSTATUS WINAPI wow64_NtNotifyPresentToCompositionSurface( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * info = get_ptr( &args );
    return NtNotifyPresentToCompositionSurface( surface, info );
}

NTSTATUS WINAPI wow64_NtOpenCompositionSurfaceDirtyRegion( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    void * hrgn = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtOpenCompositionSurfaceDirtyRegion( surface, luid, hrgn, flags );
}

NTSTATUS WINAPI wow64_NtOpenCompositionSurfaceRealizationInfo( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtOpenCompositionSurfaceRealizationInfo( surface, luid, info, size );
}

NTSTATUS WINAPI wow64_NtOpenCompositionSurfaceSectionInfo( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG *out_sec32 = get_ptr( &args );
    HANDLE out_sec = out_sec32 ? LongToHandle( *out_sec32 ) : NULL;
    void * info = get_ptr( &args );
    NTSTATUS ret = NtOpenCompositionSurfaceSectionInfo( surface, luid, out_sec32 ? &out_sec : NULL, info );
    if (out_sec32) *out_sec32 = HandleToULong( out_sec );
    return ret;
}

NTSTATUS WINAPI wow64_NtOpenCompositionSurfaceSwapChainHandleInfo( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    void * info = get_ptr( &args );
    return NtOpenCompositionSurfaceSwapChainHandleInfo( surface, luid, info );
}

NTSTATUS WINAPI wow64_NtQueryCompositionInputIsImplicit( UINT *args )
{
    HANDLE handle = get_handle( &args );
    BOOL * is_implicit = get_ptr( &args );
    return NtQueryCompositionInputIsImplicit( handle, is_implicit );
}

NTSTATUS WINAPI wow64_NtQueryCompositionInputQueueAndTransform( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void * queue_info = get_ptr( &args );
    void * xform = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtQueryCompositionInputQueueAndTransform( handle, queue_info, xform, flags );
}

NTSTATUS WINAPI wow64_NtQueryCompositionInputSink( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void * info = get_ptr( &args );
    return NtQueryCompositionInputSink( handle, info );
}

NTSTATUS WINAPI wow64_NtQueryCompositionInputSinkLuid( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LUID * luid = get_ptr( &args );
    return NtQueryCompositionInputSinkLuid( handle, luid );
}

NTSTATUS WINAPI wow64_NtQueryCompositionInputSinkViewId( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG * view_id = get_ptr( &args );
    return NtQueryCompositionInputSinkViewId( handle, view_id );
}

NTSTATUS WINAPI wow64_NtQueryCompositionSurfaceBinding( UINT *args )
{
    HANDLE surface = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtQueryCompositionSurfaceBinding( surface, buf, size );
}

NTSTATUS WINAPI wow64_NtQueryCompositionSurfaceFrameRate( UINT *args )
{
    HANDLE surface = get_handle( &args );
    void * frame_rate = get_ptr( &args );
    return NtQueryCompositionSurfaceFrameRate( surface, frame_rate );
}

NTSTATUS WINAPI wow64_NtQueryCompositionSurfaceHDRMetaData( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG * type = get_ptr( &args );
    void * metadata = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtQueryCompositionSurfaceHDRMetaData( surface, luid, type, metadata, size );
}

NTSTATUS WINAPI wow64_NtQueryCompositionSurfaceRenderingRealization( UINT *args )
{
    HANDLE surface = get_handle( &args );
    void * info = get_ptr( &args );
    return NtQueryCompositionSurfaceRenderingRealization( surface, info );
}

NTSTATUS WINAPI wow64_NtQueryCompositionSurfaceStatistics( UINT *args )
{
    HANDLE surface = get_handle( &args );
    void * stats = get_ptr( &args );
    return NtQueryCompositionSurfaceStatistics( surface, stats );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceAnalogExclusive( UINT *args )
{
    HANDLE surface = get_handle( &args );
    BOOL exclusive = get_ulong( &args );
    return NtSetCompositionSurfaceAnalogExclusive( surface, exclusive );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceBufferUsage( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG usage = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return NtSetCompositionSurfaceBufferUsage( surface, luid, usage, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceDirectFlipState( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    BOOL direct = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtSetCompositionSurfaceDirectFlipState( surface, luid, direct, flags );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceFlipAwayFence( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    HANDLE fence = get_handle( &args );
    ULONG val_lo = get_ulong( &args );
    ULONG val_hi = get_ulong( &args );
    return NtSetCompositionSurfaceFlipAwayFence( surface, luid, fence, val_lo, val_hi );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceIndependentFlipInfo( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    void * arg8 = get_ptr( &args );
    return NtSetCompositionSurfaceIndependentFlipInfo( surface, luid, arg3, arg4, arg5, arg6, arg7, arg8 );
}

NTSTATUS WINAPI wow64_NtSetCompositionSurfaceStatistics( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    const void * stats = get_ptr( &args );
    return NtSetCompositionSurfaceStatistics( surface, luid, stats );
}

NTSTATUS WINAPI wow64_NtTokenManagerConfirmOutstandingAnalogToken( UINT *args )
{
    return NtTokenManagerConfirmOutstandingAnalogToken();
}

NTSTATUS WINAPI wow64_NtTokenManagerCreateCompositionTokenHandle( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG *out_token32 = get_ptr( &args );
    HANDLE out_token = out_token32 ? LongToHandle( *out_token32 ) : NULL;
    NTSTATUS ret = NtTokenManagerCreateCompositionTokenHandle( surface, luid, arg3, arg4, arg5, out_token32 ? &out_token : NULL );
    if (out_token32) *out_token32 = HandleToULong( out_token );
    return ret;
}

NTSTATUS WINAPI wow64_NtTokenManagerCreateFlipObjectReturnTokenHandle( UINT *args )
{
    HANDLE flip_obj = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_token32 = get_ptr( &args );
    HANDLE out_token = out_token32 ? LongToHandle( *out_token32 ) : NULL;
    NTSTATUS ret = NtTokenManagerCreateFlipObjectReturnTokenHandle( flip_obj, flags, out_token32 ? &out_token : NULL );
    if (out_token32) *out_token32 = HandleToULong( out_token );
    return ret;
}

NTSTATUS WINAPI wow64_NtTokenManagerCreateFlipObjectTokenHandle( UINT *args )
{
    HANDLE flip_obj = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    ULONG arg8 = get_ulong( &args );
    ULONG *out_token32 = get_ptr( &args );
    HANDLE out_token = out_token32 ? LongToHandle( *out_token32 ) : NULL;
    NTSTATUS ret = NtTokenManagerCreateFlipObjectTokenHandle( flip_obj, arg2, arg3, arg4, arg5, arg6, arg7, arg8, out_token32 ? &out_token : NULL );
    if (out_token32) *out_token32 = HandleToULong( out_token );
    return ret;
}

NTSTATUS WINAPI wow64_NtTokenManagerGetAnalogExclusiveSurfaceUpdates( UINT *args )
{
    void * arg1 = get_ptr( &args );
    ULONG arg2 = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG * out_count = get_ptr( &args );
    return NtTokenManagerGetAnalogExclusiveSurfaceUpdates( arg1, arg2, arg3, arg4, out_count );
}

NTSTATUS WINAPI wow64_NtTokenManagerGetAnalogExclusiveTokenEvent( UINT *args )
{
    ULONG *out_event32 = get_ptr( &args );
    HANDLE out_event = out_event32 ? LongToHandle( *out_event32 ) : NULL;
    NTSTATUS ret = NtTokenManagerGetAnalogExclusiveTokenEvent( out_event32 ? &out_event : NULL );
    if (out_event32) *out_event32 = HandleToULong( out_event );
    return ret;
}

NTSTATUS WINAPI wow64_NtTokenManagerOpenSectionAndEvents( UINT *args )
{
    ULONG *out_section32 = get_ptr( &args );
    void *out_section = out_section32 ? ULongToPtr( *out_section32 ) : NULL;
    ULONG *out_size32 = get_ptr( &args );
    SIZE_T out_size = out_size32 ? *out_size32 : 0;
    ULONG *out_event132 = get_ptr( &args );
    HANDLE out_event1 = out_event132 ? LongToHandle( *out_event132 ) : NULL;
    ULONG *out_event232 = get_ptr( &args );
    HANDLE out_event2 = out_event232 ? LongToHandle( *out_event232 ) : NULL;
    NTSTATUS ret = NtTokenManagerOpenSectionAndEvents( out_section32 ? &out_section : NULL, out_size32 ? &out_size : NULL, out_event132 ? &out_event1 : NULL, out_event232 ? &out_event2 : NULL );
    if (out_section32) *out_section32 = PtrToUlong( out_section );
    put_size( out_size32, out_size );
    if (out_event132) *out_event132 = HandleToULong( out_event1 );
    if (out_event232) *out_event232 = HandleToULong( out_event2 );
    return ret;
}

NTSTATUS WINAPI wow64_NtTokenManagerThread( UINT *args )
{
    HANDLE event = get_handle( &args );
    return NtTokenManagerThread( event );
}

NTSTATUS WINAPI wow64_NtUnBindCompositionSurface( UINT *args )
{
    HANDLE surface = get_handle( &args );
    const void * luid = get_ptr( &args );
    return NtUnBindCompositionSurface( surface, luid );
}

NTSTATUS WINAPI wow64_NtUpdateInputSinkTransforms( UINT *args )
{
    const void * entries = get_ptr( &args );
    ULONG count = get_ulong( &args );
    return NtUpdateInputSinkTransforms( entries, count );
}

NTSTATUS WINAPI wow64_NtUserAddVisualIdentifier( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG * out_id = get_ptr( &args );
    return NtUserAddVisualIdentifier( hwnd, out_id );
}

NTSTATUS WINAPI wow64_NtUserCompositionInputSinkLuidFromPoint( UINT *args )
{
    HWND hwnd = get_handle( &args );
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    LUID * luid = get_ptr( &args );
    ULONG * flags = get_ptr( &args );
    return NtUserCompositionInputSinkLuidFromPoint( hwnd, x, y, luid, flags );
}

NTSTATUS WINAPI wow64_NtUserCompositionInputSinkViewInstanceIdFromPoint( UINT *args )
{
    const POINT * pt = get_ptr( &args );
    ULONG * view_id = get_ptr( &args );
    return NtUserCompositionInputSinkViewInstanceIdFromPoint( pt, view_id );
}

NTSTATUS WINAPI wow64_NtUserGetClipboardAccessToken( UINT *args )
{
    ULONG *out_token32 = get_ptr( &args );
    HANDLE out_token = out_token32 ? LongToHandle( *out_token32 ) : NULL;
    ACCESS_MASK access = get_ulong( &args );
    BOOL ret = NtUserGetClipboardAccessToken( out_token32 ? &out_token : NULL, access );
    if (out_token32) *out_token32 = HandleToULong( out_token );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserGetDCompositionHwndBitmap( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG *out_bitmap32 = get_ptr( &args );
    HBITMAP out_bitmap = out_bitmap32 ? LongToHandle( *out_bitmap32 ) : NULL;
    BOOL ret = NtUserGetDCompositionHwndBitmap( hwnd, out_bitmap32 ? &out_bitmap : NULL );
    if (out_bitmap32) *out_bitmap32 = HandleToULong( out_bitmap );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserGetDesktopVisualTransform( UINT *args )
{
    void * transform = get_ptr( &args );
    return NtUserGetDesktopVisualTransform( transform );
}

NTSTATUS WINAPI wow64_NtUserGetResizeDCompositionSynchronizationObject( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG *out_sync32 = get_ptr( &args );
    HANDLE out_sync = out_sync32 ? LongToHandle( *out_sync32 ) : NULL;
    BOOL ret = NtUserGetResizeDCompositionSynchronizationObject( hwnd, out_sync32 ? &out_sync : NULL );
    if (out_sync32) *out_sync32 = HandleToULong( out_sync );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserGetWindowCompositionInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    void * info = get_ptr( &args );
    return NtUserGetWindowCompositionInfo( hwnd, info );
}

NTSTATUS WINAPI wow64_NtUserHidePointerContactVisualization( UINT *args )
{
    BOOL hide = get_ulong( &args );
    return NtUserHidePointerContactVisualization( hide );
}

NTSTATUS WINAPI wow64_NtUserMapPointsByVisualIdentifier( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG visual_id = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG count = get_ulong( &args );
    POINT * pts = get_ptr( &args );
    return NtUserMapPointsByVisualIdentifier( hwnd, visual_id, flags, count, pts );
}

NTSTATUS WINAPI wow64_NtUserRegisterManipulationThread( UINT *args )
{
    HANDLE thread = get_handle( &args );
    return NtUserRegisterManipulationThread( thread );
}

NTSTATUS WINAPI wow64_NtUserRemoveVisualIdentifier( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRemoveVisualIdentifier( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetDesktopVisualInputSink( UINT *args )
{
    HANDLE sink = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetDesktopVisualInputSink( sink, flags );
}

NTSTATUS WINAPI wow64_NtUserSetWindowCompositionTransition( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    void * arg7 = get_ptr( &args );
    return NtUserSetWindowCompositionTransition( hwnd, arg2, arg3, arg4, arg5, arg6, arg7 );
}

NTSTATUS WINAPI wow64_NtValidateCompositionSurfaceHandle( UINT *args )
{
    HANDLE surface = get_handle( &args );
    LUID * out_luid = get_ptr( &args );
    return NtValidateCompositionSurfaceHandle( surface, out_luid );
}

NTSTATUS WINAPI wow64_NtVisualCaptureBits( UINT *args )
{
    HANDLE channel = get_handle( &args );
    ULONG visual = get_ulong( &args );
    INT x = get_ulong( &args );
    INT y = get_ulong( &args );
    INT width = get_ulong( &args );
    INT height = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG format = get_ulong( &args );
    void * bits = get_ptr( &args );
    return NtVisualCaptureBits( channel, visual, x, y, width, height, flags, format, bits );
}
