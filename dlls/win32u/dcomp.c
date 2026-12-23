/*
 * DirectComposition, composition surface, flip object, and token manager syscalls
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

WINE_DEFAULT_DEBUG_CHANNEL(dcomp);

static pthread_mutex_t dcomp_lock = PTHREAD_MUTEX_INITIALIZER;
static BOOL onecore_transform_mode = FALSE;
static BOOL hide_pointer_contact_vis = FALSE;
static LONG next_dcomp_handle = 0x4000;
static ULONG next_visual_id = 1;

struct comp_input_sink
{
    HANDLE handle;
    HWND   sink_hwnd;
    BOOL   is_implicit;
    LUID   luid;
    ULONG  view_id;
    LONG   refcount;
    BOOL   in_use;
};

struct comp_surface
{
    HANDLE handle;
    BOOL   bound;
    LUID   luid;
    BOOL   in_use;
};

struct flip_object
{
    HANDLE handle;
    ULONG  max_backchannel_depth;
    BOOL   in_use;
};

#define MAX_DCOMP_OBJECTS 256
static struct comp_input_sink input_sinks[MAX_DCOMP_OBJECTS];
static struct comp_surface comp_surfaces[MAX_DCOMP_OBJECTS];
static struct flip_object flip_objects[MAX_DCOMP_OBJECTS];

static HANDLE alloc_dcomp_handle( void )
{
    LONG id = InterlockedIncrement( &next_dcomp_handle );
    return ULongToHandle( (ULONG)id );
}

static struct comp_input_sink *find_input_sink_locked( HANDLE handle )
{
    unsigned int i;
    if (!handle) return NULL;
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (input_sinks[i].in_use && input_sinks[i].handle == handle)
            return &input_sinks[i];
    }
    return NULL;
}

static struct comp_surface *find_comp_surface_locked( HANDLE handle )
{
    unsigned int i;
    if (!handle) return NULL;
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (comp_surfaces[i].in_use && comp_surfaces[i].handle == handle)
            return &comp_surfaces[i];
    }
    return NULL;
}

static struct flip_object *find_flip_object_locked( HANDLE handle )
{
    unsigned int i;
    if (!handle) return NULL;
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (flip_objects[i].in_use && flip_objects[i].handle == handle)
            return &flip_objects[i];
    }
    return NULL;
}

/*****************************************************************
 *           NtBindCompositionSurface (win32u.@)
 */
NTSTATUS WINAPI NtBindCompositionSurface( HANDLE surface, const void *luid, HANDLE buffer,
                                          ULONG usage, ULONG flags, void *out_info )
{
    struct comp_surface *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p, %p, %#x, %#x, %p)\n", surface, luid, buffer, usage, flags, out_info );
    if (!surface) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_comp_surface_locked( surface )))
    {
        entry->bound = TRUE;
        if (luid) entry->luid = *(const LUID *)luid;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtCloseCompositionInputSink (win32u.@)
 */
NTSTATUS WINAPI NtCloseCompositionInputSink( HANDLE handle )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p)\n", handle );
    if (!handle) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( handle )))
    {
        if (--entry->refcount <= 0)
            entry->in_use = FALSE;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtCompositionInputThread (win32u.@)
 */
NTSTATUS WINAPI NtCompositionInputThread( ULONG arg1, void *arg2, ULONG arg3 )
{
    FIXME( "(%#x, %p, %#x) stub\n", arg1, arg2, arg3 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtCompositionSetDropTarget (win32u.@)
 */
NTSTATUS WINAPI NtCompositionSetDropTarget( HANDLE handle, void *target, ULONG flags )
{
    FIXME( "(%p, %p, %#x) stub\n", handle, target, flags );
    if (!handle) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtCompositorNotifyExitWindows (win32u.@)
 */
NTSTATUS WINAPI NtCompositorNotifyExitWindows( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtCompositorNotifyForegroundChanged (win32u.@)
 */
NTSTATUS WINAPI NtCompositorNotifyForegroundChanged( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtCompositorUpdateLastInputTime (win32u.@)
 */
NTSTATUS WINAPI NtCompositorUpdateLastInputTime( ULONG time )
{
    TRACE( "(%u)\n", time );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtConfirmCompositionSurfaceIndependentFlipEntry (win32u.@)
 */
NTSTATUS WINAPI NtConfirmCompositionSurfaceIndependentFlipEntry( HANDLE surface, const void *luid,
                                                                 ULONG arg3, ULONG arg4, void *arg5 )
{
    FIXME( "(%p, %p, %#x, %#x, %p) stub\n", surface, luid, arg3, arg4, arg5 );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

static NTSTATUS create_input_sink( const void *params, HANDLE *out_handle, BOOL is_implicit )
{
    unsigned int i;

    if (!out_handle) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (!input_sinks[i].in_use)
        {
            memset( &input_sinks[i], 0, sizeof(input_sinks[i]) );
            input_sinks[i].in_use = TRUE;
            input_sinks[i].handle = alloc_dcomp_handle();
            if (params)
            {
                const UINT64 *q = params;
                if (q[0] >= 0x18 && q[2] && is_window( (HWND)(ULONG_PTR)q[2] ))
                    input_sinks[i].sink_hwnd = (HWND)(ULONG_PTR)q[2];
            }
            input_sinks[i].is_implicit = is_implicit;
            input_sinks[i].luid.LowPart = i + 1;
            input_sinks[i].view_id = i + 1;
            input_sinks[i].refcount = 1;
            *out_handle = input_sinks[i].handle;
            pthread_mutex_unlock( &dcomp_lock );
            return STATUS_SUCCESS;
        }
    }
    pthread_mutex_unlock( &dcomp_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}

/*****************************************************************
 *           NtCreateCompositionInputSink (win32u.@)
 */
NTSTATUS WINAPI NtCreateCompositionInputSink( const void *params, HANDLE *out_handle )
{
    NTSTATUS status = create_input_sink( params, out_handle, FALSE );
    TRACE( "(%p, %p -> %p) status=%#x\n", params, out_handle, out_handle ? *out_handle : NULL, status );
    return status;
}

HWND get_composition_input_sink_hwnd_for_window( HWND hwnd )
{
    static const WCHAR prop_nameW[] = {
        '_','_','w','i','n','e','_','d','c','o','m','p','_','i','n','p','u','t','_','s','i','n','k',0
    };
    HANDLE sink_handle;
    HWND ret = NULL;
    int i;

    if (!hwnd) return NULL;
    sink_handle = NtUserGetProp( hwnd, prop_nameW );
    if (!sink_handle) return NULL;

    pthread_mutex_lock( &dcomp_lock );
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (input_sinks[i].in_use && input_sinks[i].handle == sink_handle &&
            input_sinks[i].sink_hwnd && is_window( input_sinks[i].sink_hwnd ))
        {
            ret = input_sinks[i].sink_hwnd;
            break;
        }
    }
    pthread_mutex_unlock( &dcomp_lock );
    return ret;
}

/*****************************************************************
 *           NtCreateCompositionSurfaceHandle (win32u.@)
 */
NTSTATUS WINAPI NtCreateCompositionSurfaceHandle( void *sec_attr, ACCESS_MASK access, HANDLE *out_handle )
{
    unsigned int i;

    TRACE( "(%p, %#x, %p)\n", sec_attr, access, out_handle );
    if (!out_handle) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (!comp_surfaces[i].in_use)
        {
            memset( &comp_surfaces[i], 0, sizeof(comp_surfaces[i]) );
            comp_surfaces[i].in_use = TRUE;
            comp_surfaces[i].handle = alloc_dcomp_handle();
            comp_surfaces[i].luid.LowPart = i + 1;
            *out_handle = comp_surfaces[i].handle;
            pthread_mutex_unlock( &dcomp_lock );
            return STATUS_SUCCESS;
        }
    }
    pthread_mutex_unlock( &dcomp_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}

/*****************************************************************
 *           NtCreateImplicitCompositionInputSink (win32u.@)
 */
NTSTATUS WINAPI NtCreateImplicitCompositionInputSink( const void *params, HANDLE *out_handle )
{
    TRACE( "(%p, %p)\n", params, out_handle );
    return create_input_sink( params, out_handle, TRUE );
}

/*****************************************************************
 *           NtDCompositionAddCrossDeviceVisualChild (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionAddCrossDeviceVisualChild( HANDLE channel, ULONG visual, ULONG child,
                                                         BOOL insert_above, ULONG ref_visual,
                                                         ULONG arg6, ULONG arg7 )
{
    FIXME( "(%p, %u, %u, %d, %u, %#x, %#x) stub\n", channel, visual, child, insert_above, ref_visual, arg6, arg7 );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionBeginFrame (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionBeginFrame( HANDLE conn, const void *params, void *out_frame_id )
{
    FIXME( "(%p, %p, %p) stub\n", conn, params, out_frame_id );
    if (!conn) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionConnectPipe (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionConnectPipe( const void *name, ULONG flags, HANDLE *out_pipe )
{
    FIXME( "(%p, %#x, %p) stub\n", name, flags, out_pipe );
    if (!out_pipe) return STATUS_INVALID_PARAMETER;
    *out_pipe = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionCreateAndBindSharedSection (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionCreateAndBindSharedSection( HANDLE channel, ULONG resource,
                                                          SIZE_T size, HANDLE *out_section )
{
    FIXME( "(%p, %u, %zu, %p) stub\n", channel, resource, size, out_section );
    if (!channel || !out_section) return STATUS_INVALID_PARAMETER;
    *out_section = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionCreateBufferCollection (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionCreateBufferCollection( HANDLE channel, ULONG arg2, void *arg3,
                                                      ULONG arg4, HANDLE *out_collection )
{
    FIXME( "(%p, %#x, %p, %#x, %p) stub\n", channel, arg2, arg3, arg4, out_collection );
    if (!out_collection) return STATUS_INVALID_PARAMETER;
    *out_collection = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionCreateDwmChannel (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionCreateDwmChannel( HANDLE *out_channel )
{
    FIXME( "(%p) stub\n", out_channel );
    if (!out_channel) return STATUS_INVALID_PARAMETER;
    *out_channel = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionDiscardFrame (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionDiscardFrame( HANDLE conn, const void *frame_id )
{
    FIXME( "(%p, %p) stub\n", conn, frame_id );
    if (!conn) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionDuplicateHandleToProcess (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionDuplicateHandleToProcess( HANDLE handle, HANDLE process, HANDLE *out_handle )
{
    FIXME( "(%p, %p, %p) stub\n", handle, process, out_handle );
    if (!handle || !out_handle) return STATUS_INVALID_PARAMETER;
    *out_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionDuplicateSwapchainHandleToDwm (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionDuplicateSwapchainHandleToDwm( HANDLE swapchain, HANDLE *out_handle )
{
    FIXME( "(%p, %p) stub\n", swapchain, out_handle );
    if (!swapchain || !out_handle) return STATUS_INVALID_PARAMETER;
    *out_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionGetBatchId (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetBatchId( HANDLE channel, ULONG type, ULONG *out_batch_id )
{
    TRACE( "(%p, %u, %p)\n", channel, type, out_batch_id );
    if (!out_batch_id) return STATUS_INVALID_PARAMETER;
    *out_batch_id = 0;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionGetChannels (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetChannels( ULONG *count, ULONG max_count, HANDLE *handles, ULONG *out_len )
{
    TRACE( "(%p, %u, %p, %p)\n", count, max_count, handles, out_len );
    if (count) *count = 0;
    if (out_len) *out_len = 0;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionGetConnectionBatch (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetConnectionBatch( HANDLE conn, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p) stub\n", conn, buf, size );
    if (!conn || !size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionGetDeletedResources (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetDeletedResources( HANDLE channel, void *buf, ULONG max_count, ULONG *out_count )
{
    TRACE( "(%p, %p, %u, %p)\n", channel, buf, max_count, out_count );
    if (out_count) *out_count = 0;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionGetFrameLegacyTokens (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetFrameLegacyTokens( HANDLE conn, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p) stub\n", conn, buf, size );
    if (!conn || !size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionGetFrameSurfaceUpdates (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetFrameSurfaceUpdates( HANDLE conn, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p) stub\n", conn, buf, size );
    if (!conn || !size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionGetMaterialProperty (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionGetMaterialProperty( ULONG prop, void *out_val )
{
    FIXME( "(%u, %p) stub\n", prop, out_val );
    if (!out_val) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionNotifySuperWetInkWork (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionNotifySuperWetInkWork( ULONG flags )
{
    TRACE( "(%#x)\n", flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionReferenceSharedResourceOnDwmChannel (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionReferenceSharedResourceOnDwmChannel( HANDLE channel, HANDLE resource,
                                                                   ULONG type, void *arg4, void *arg5 )
{
    FIXME( "(%p, %p, %u, %p, %p) stub\n", channel, resource, type, arg4, arg5 );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionRegisterThumbnailVisual (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionRegisterThumbnailVisual( HWND hwnd_dest, HWND hwnd_src, ULONG arg3,
                                                       HANDLE channel, ULONG visual, ULONG arg6,
                                                       ULONG arg7, ULONG arg8, ULONG arg9 )
{
    FIXME( "(%p, %p, %#x, %p, %u, %#x, %#x, %#x, %#x) stub\n",
           hwnd_dest, hwnd_src, arg3, channel, visual, arg6, arg7, arg8, arg9 );
    if (!hwnd_dest || !hwnd_src) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionRegisterVirtualDesktopVisual (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionRegisterVirtualDesktopVisual( HANDLE channel, ULONG visual, void *info )
{
    FIXME( "(%p, %u, %p) stub\n", channel, visual, info );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionRemoveCrossDeviceVisualChild (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionRemoveCrossDeviceVisualChild( HANDLE channel, ULONG visual, ULONG child, ULONG arg4 )
{
    FIXME( "(%p, %u, %u, %#x) stub\n", channel, visual, child, arg4 );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionRetireFrame (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionRetireFrame( HANDLE conn, const void *frame_id, void *info )
{
    FIXME( "(%p, %p, %p) stub\n", conn, frame_id, info );
    if (!conn) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSendDwmLpcMessage (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSendDwmLpcMessage( void *msg, ULONG size )
{
    FIXME( "(%p, %u) stub\n", msg, size );
    if (!msg || !size) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionSetBlurredWallpaperSurface (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSetBlurredWallpaperSurface( HANDLE surface, const RECT *rect )
{
    FIXME( "(%p, %p) stub\n", surface, rect );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSetChannelConnectionId (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSetChannelConnectionId( HANDLE channel, ULONG arg2, ULONG arg3, ULONG arg4 )
{
    FIXME( "(%p, %#x, %#x, %#x) stub\n", channel, arg2, arg3, arg4 );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSetChildRootVisual (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSetChildRootVisual( HANDLE channel, ULONG visual )
{
    FIXME( "(%p, %u) stub\n", channel, visual );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSetDebugCounter (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSetDebugCounter( HANDLE channel, ULONG flags )
{
    TRACE( "(%p, %#x)\n", channel, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSetMaterialProperty (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSetMaterialProperty( ULONG prop, const void *val, ULONG size )
{
    FIXME( "(%u, %p, %u) stub\n", prop, val, size );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionSubmitDWMBatch (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSubmitDWMBatch( HANDLE channel, void *batch )
{
    FIXME( "(%p, %p) stub\n", channel, batch );
    if (!channel) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDCompositionSuspendAnimations (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSuspendAnimations( HANDLE handle, BOOL suspend )
{
    TRACE( "(%p, %d)\n", handle, suspend );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionSyncWait (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionSyncWait( HANDLE sync_obj )
{
    TRACE( "(%p)\n", sync_obj );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryAnimationScenarioBegin (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryAnimationScenarioBegin( const void *id, ULONG flags, const void *info )
{
    TRACE( "(%p, %#x, %p)\n", id, flags, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryAnimationScenarioReference (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryAnimationScenarioReference( const void *id, ULONG flags, const void *info )
{
    TRACE( "(%p, %#x, %p)\n", id, flags, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryAnimationScenarioUnreference (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryAnimationScenarioUnreference( const void *id, ULONG flags, const void *info )
{
    TRACE( "(%p, %#x, %p)\n", id, flags, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryTouchInteractionBegin (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryTouchInteractionBegin( const void *id, ULONG flags, const void *info )
{
    TRACE( "(%p, %#x, %p)\n", id, flags, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryTouchInteractionEnd (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryTouchInteractionEnd( const void *id )
{
    TRACE( "(%p)\n", id );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionTelemetryTouchInteractionUpdate (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionTelemetryTouchInteractionUpdate( const void *id, ULONG flags, const void *info )
{
    TRACE( "(%p, %#x, %p)\n", id, flags, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionUpdatePointerCapture (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionUpdatePointerCapture( HANDLE channel, ULONG flags )
{
    TRACE( "(%p, %#x)\n", channel, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDCompositionWaitForChannel (win32u.@)
 */
NTSTATUS WINAPI NtDCompositionWaitForChannel( HANDLE channel, ULONG flags )
{
    TRACE( "(%p, %#x)\n", channel, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtDesktopCaptureBits (win32u.@)
 */
NTSTATUS WINAPI NtDesktopCaptureBits( const void *luid, INT x, INT y, INT width, INT height,
                                      ULONG flags, ULONG format, void *bits )
{
    FIXME( "(%p, %d, %d, %d, %d, %#x, %#x, %p) stub\n", luid, x, y, width, height, flags, format, bits );
    if (!bits || width <= 0 || height <= 0) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtDuplicateCompositionInputSink (win32u.@)
 */
NTSTATUS WINAPI NtDuplicateCompositionInputSink( HANDLE src, HANDLE *out_handle )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", src, out_handle );
    if (!out_handle) return STATUS_INVALID_PARAMETER;
    if (!src) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( src )))
    {
        entry->refcount++;
        *out_handle = entry->handle;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtEnableOneCoreTransformMode (win32u.@)
 */
NTSTATUS WINAPI NtEnableOneCoreTransformMode( void )
{
    TRACE( "()\n" );
    onecore_transform_mode = TRUE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectAddContent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectAddContent( HANDLE obj, ULONG type, const void *content, void *out_id )
{
    FIXME( "(%p, %u, %p, %p) stub\n", obj, type, content, out_id );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectAddPoolBuffer (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectAddPoolBuffer( HANDLE obj, const void *luid, HANDLE buffer,
                                           ULONG arg4, ULONG arg5, void *out_id )
{
    FIXME( "(%p, %p, %p, %#x, %#x, %p) stub\n", obj, luid, buffer, arg4, arg5, out_id );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectConsumerAcquirePresent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerAcquirePresent( HANDLE obj, ULONG arg2, void *arg3, void *arg4, void *arg5 )
{
    FIXME( "(%p, %#x, %p, %p, %p) stub\n", obj, arg2, arg3, arg4, arg5 );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectConsumerAdjustUsageReference (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerAdjustUsageReference( HANDLE obj, const void *id, LONG delta )
{
    FIXME( "(%p, %p, %d) stub\n", obj, id, delta );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectConsumerBeginProcessPresent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerBeginProcessPresent( HANDLE obj, void *arg2, void *arg3 )
{
    FIXME( "(%p, %p, %p) stub\n", obj, arg2, arg3 );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectConsumerEndProcessPresent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerEndProcessPresent( HANDLE obj )
{
    FIXME( "(%p) stub\n", obj );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectConsumerPostMessage (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerPostMessage( HANDLE obj, const void *msg, ULONG size )
{
    FIXME( "(%p, %p, %u) stub\n", obj, msg, size );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectConsumerQueryBufferInfo (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectConsumerQueryBufferInfo( HANDLE obj, const void *id, void *info, ULONG size )
{
    FIXME( "(%p, %p, %p, %u) stub\n", obj, id, info, size );
    if (!obj || !info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectCreate (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectCreate( ACCESS_MASK access, HANDLE *out_handle )
{
    unsigned int i;

    TRACE( "(%#x, %p)\n", access, out_handle );
    if (!out_handle) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    for (i = 0; i < MAX_DCOMP_OBJECTS; i++)
    {
        if (!flip_objects[i].in_use)
        {
            memset( &flip_objects[i], 0, sizeof(flip_objects[i]) );
            flip_objects[i].in_use = TRUE;
            flip_objects[i].handle = alloc_dcomp_handle();
            flip_objects[i].max_backchannel_depth = 16;
            *out_handle = flip_objects[i].handle;
            pthread_mutex_unlock( &dcomp_lock );
            return STATUS_SUCCESS;
        }
    }
    pthread_mutex_unlock( &dcomp_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}

/*****************************************************************
 *           NtFlipObjectDisconnectEndpoint (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectDisconnectEndpoint( HANDLE obj, ULONG endpoint )
{
    TRACE( "(%p, %u)\n", obj, endpoint );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectEnablePresentStatisticsType (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectEnablePresentStatisticsType( HANDLE obj, ULONG type, BOOL enable )
{
    TRACE( "(%p, %u, %d)\n", obj, type, enable );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectOpen (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectOpen( HANDLE src, ACCESS_MASK access, ULONG flags, HANDLE *out_handle )
{
    struct flip_object *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %#x, %#x, %p)\n", src, access, flags, out_handle );
    if (!out_handle) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_flip_object_locked( src )))
    {
        *out_handle = entry->handle;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtFlipObjectPresentCancel (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectPresentCancel( HANDLE obj, const void *id )
{
    TRACE( "(%p, %p)\n", obj, id );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectQueryBufferAvailableEvent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectQueryBufferAvailableEvent( HANDLE obj, const void *id, HANDLE *out_event )
{
    FIXME( "(%p, %p, %p) stub\n", obj, id, out_event );
    if (!obj || !out_event) return STATUS_INVALID_PARAMETER;
    *out_event = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectQueryEndpointConnected (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectQueryEndpointConnected( HANDLE obj, ULONG endpoint, BOOL *connected )
{
    TRACE( "(%p, %u, %p)\n", obj, endpoint, connected );
    if (!obj || !connected) return STATUS_INVALID_PARAMETER;
    *connected = FALSE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectQueryLostEvent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectQueryLostEvent( HANDLE obj, HANDLE *out_event )
{
    FIXME( "(%p, %p) stub\n", obj, out_event );
    if (!obj || !out_event) return STATUS_INVALID_PARAMETER;
    *out_event = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectQueryNextMessageToProducer (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectQueryNextMessageToProducer( HANDLE obj, ULONG *out_size )
{
    TRACE( "(%p, %p)\n", obj, out_size );
    if (!obj || !out_size) return STATUS_INVALID_PARAMETER;
    *out_size = 0;
    return STATUS_NO_MORE_ENTRIES;
}

/*****************************************************************
 *           NtFlipObjectReadNextMessageToProducer (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectReadNextMessageToProducer( HANDLE obj, void *buf, ULONG size )
{
    TRACE( "(%p, %p, %u)\n", obj, buf, size );
    if (!obj || !buf) return STATUS_INVALID_PARAMETER;
    return STATUS_NO_MORE_ENTRIES;
}

/*****************************************************************
 *           NtFlipObjectRemoveContent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectRemoveContent( HANDLE obj, const void *id )
{
    TRACE( "(%p, %p)\n", obj, id );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectRemovePoolBuffer (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectRemovePoolBuffer( HANDLE obj, const void *id )
{
    TRACE( "(%p, %p)\n", obj, id );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtFlipObjectSetContent (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectSetContent( HANDLE obj, ULONG type, const void *id, const void *content, ULONG flags )
{
    FIXME( "(%p, %u, %p, %p, %#x) stub\n", obj, type, id, content, flags );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtFlipObjectSetMaximumBackchannelQueueDepth (win32u.@)
 */
NTSTATUS WINAPI NtFlipObjectSetMaximumBackchannelQueueDepth( HANDLE obj, ULONG depth )
{
    struct flip_object *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %u)\n", obj, depth );
    if (!obj) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_flip_object_locked( obj )))
    {
        entry->max_backchannel_depth = depth;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtIsOneCoreTransformMode (win32u.@)
 */
BOOL WINAPI NtIsOneCoreTransformMode( void )
{
    TRACE( "() -> %d\n", onecore_transform_mode );
    return onecore_transform_mode;
}

/*****************************************************************
 *           NtMapVisualRelativePoints (win32u.@)
 */
NTSTATUS WINAPI NtMapVisualRelativePoints( HWND hwnd_from, HWND hwnd_to, ULONG arg3, ULONG arg4,
                                           ULONG count, const POINT *in_pts, POINT *out_pts )
{
    TRACE( "(%p, %p, %#x, %#x, %u, %p, %p)\n", hwnd_from, hwnd_to, arg3, arg4, count, in_pts, out_pts );
    if (count && (!in_pts || !out_pts)) return STATUS_INVALID_PARAMETER;
    if (count) memcpy( out_pts, in_pts, count * sizeof(POINT) );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreCreateDCompositionHwndTarget (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreCreateDCompositionHwndTarget( HWND hwnd, ULONG flags, BOOL topmost, HANDLE *out_target )
{
    FIXME( "(%p, %#x, %d, %p) stub\n", hwnd, flags, topmost, out_target );
    if (!out_target) return STATUS_INVALID_PARAMETER;
    *out_target = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtModerncoreDestroyDCompositionHwndTarget (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreDestroyDCompositionHwndTarget( HWND hwnd, ULONG flags, BOOL topmost )
{
    FIXME( "(%p, %#x, %d) stub\n", hwnd, flags, topmost );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreGetNavigationWindowVisual (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreGetNavigationWindowVisual( HWND hwnd, ULONG flags, HANDLE *out_visual )
{
    FIXME( "(%p, %#x, %p) stub\n", hwnd, flags, out_visual );
    if (!out_visual) return STATUS_INVALID_PARAMETER;
    *out_visual = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtModerncoreGetResizeDCompositionSynchronizationObject (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreGetResizeDCompositionSynchronizationObject( HWND hwnd, ULONG flags, HANDLE *out_sync )
{
    FIXME( "(%p, %#x, %p) stub\n", hwnd, flags, out_sync );
    if (!out_sync) return STATUS_INVALID_PARAMETER;
    *out_sync = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtModerncoreGetWindowContentVisual (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreGetWindowContentVisual( HWND hwnd, ULONG flags, void *arg3, HANDLE *out_visual )
{
    FIXME( "(%p, %#x, %p, %p) stub\n", hwnd, flags, arg3, out_visual );
    if (!out_visual) return STATUS_INVALID_PARAMETER;
    *out_visual = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtNotifyPresentToCompositionSurface (win32u.@)
 */
NTSTATUS WINAPI NtNotifyPresentToCompositionSurface( HANDLE surface, const void *info )
{
    TRACE( "(%p, %p)\n", surface, info );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtOpenCompositionSurfaceDirtyRegion (win32u.@)
 */
NTSTATUS WINAPI NtOpenCompositionSurfaceDirtyRegion( HANDLE surface, const void *luid, void *hrgn, ULONG flags )
{
    FIXME( "(%p, %p, %p, %#x) stub\n", surface, luid, hrgn, flags );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtOpenCompositionSurfaceRealizationInfo (win32u.@)
 */
NTSTATUS WINAPI NtOpenCompositionSurfaceRealizationInfo( HANDLE surface, const void *luid, void *info, ULONG size )
{
    FIXME( "(%p, %p, %p, %u) stub\n", surface, luid, info, size );
    if (!surface || !info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtOpenCompositionSurfaceSectionInfo (win32u.@)
 */
NTSTATUS WINAPI NtOpenCompositionSurfaceSectionInfo( HANDLE surface, const void *luid, HANDLE *out_sec, void *info )
{
    FIXME( "(%p, %p, %p, %p) stub\n", surface, luid, out_sec, info );
    if (!surface || !out_sec) return STATUS_INVALID_PARAMETER;
    *out_sec = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtOpenCompositionSurfaceSwapChainHandleInfo (win32u.@)
 */
NTSTATUS WINAPI NtOpenCompositionSurfaceSwapChainHandleInfo( HANDLE surface, const void *luid, void *info )
{
    FIXME( "(%p, %p, %p) stub\n", surface, luid, info );
    if (!surface || !info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionInputIsImplicit (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionInputIsImplicit( HANDLE handle, BOOL *is_implicit )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", handle, is_implicit );
    if (!is_implicit) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( handle )))
    {
        *is_implicit = entry->is_implicit;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtQueryCompositionInputQueueAndTransform (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionInputQueueAndTransform( HANDLE handle, void *queue_info, void *xform, ULONG flags )
{
    FIXME( "(%p, %p, %p, %#x) stub\n", handle, queue_info, xform, flags );
    if (!handle) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionInputSink (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionInputSink( HANDLE handle, void *info )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", handle, info );
    if (!info) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( handle )))
        status = STATUS_SUCCESS;
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtQueryCompositionInputSinkLuid (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionInputSinkLuid( HANDLE handle, LUID *luid )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", handle, luid );
    if (!luid) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( handle )))
    {
        *luid = entry->luid;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtQueryCompositionInputSinkViewId (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionInputSinkViewId( HANDLE handle, ULONG *view_id )
{
    struct comp_input_sink *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", handle, view_id );
    if (!view_id) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_input_sink_locked( handle )))
    {
        *view_id = entry->view_id;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtQueryCompositionSurfaceBinding (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionSurfaceBinding( HANDLE surface, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p) stub\n", surface, buf, size );
    if (!surface || !size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionSurfaceFrameRate (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionSurfaceFrameRate( HANDLE surface, void *frame_rate )
{
    FIXME( "(%p, %p) stub\n", surface, frame_rate );
    if (!surface || !frame_rate) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionSurfaceHDRMetaData (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionSurfaceHDRMetaData( HANDLE surface, const void *luid,
                                                      ULONG *type, void *metadata, ULONG *size )
{
    FIXME( "(%p, %p, %p, %p, %p) stub\n", surface, luid, type, metadata, size );
    if (!surface) return STATUS_INVALID_HANDLE;
    if (type) *type = 0;
    if (size) *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionSurfaceRenderingRealization (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionSurfaceRenderingRealization( HANDLE surface, void *info )
{
    FIXME( "(%p, %p) stub\n", surface, info );
    if (!surface || !info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtQueryCompositionSurfaceStatistics (win32u.@)
 */
NTSTATUS WINAPI NtQueryCompositionSurfaceStatistics( HANDLE surface, void *stats )
{
    FIXME( "(%p, %p) stub\n", surface, stats );
    if (!surface || !stats) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtSetCompositionSurfaceAnalogExclusive (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceAnalogExclusive( HANDLE surface, BOOL exclusive )
{
    TRACE( "(%p, %d)\n", surface, exclusive );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetCompositionSurfaceBufferUsage (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceBufferUsage( HANDLE surface, const void *luid,
                                                    ULONG usage, ULONG arg4, ULONG arg5 )
{
    TRACE( "(%p, %p, %#x, %#x, %#x)\n", surface, luid, usage, arg4, arg5 );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetCompositionSurfaceDirectFlipState (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceDirectFlipState( HANDLE surface, const void *luid, BOOL direct, ULONG flags )
{
    TRACE( "(%p, %p, %d, %#x)\n", surface, luid, direct, flags );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetCompositionSurfaceFlipAwayFence (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceFlipAwayFence( HANDLE surface, const void *luid,
                                                      HANDLE fence, ULONG val_lo, ULONG val_hi )
{
    FIXME( "(%p, %p, %p, %#x, %#x) stub\n", surface, luid, fence, val_lo, val_hi );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtSetCompositionSurfaceIndependentFlipInfo (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceIndependentFlipInfo( HANDLE surface, const void *luid, ULONG arg3,
                                                            ULONG arg4, ULONG arg5, ULONG arg6,
                                                            ULONG arg7, void *arg8 )
{
    FIXME( "(%p, %p, %#x, %#x, %#x, %#x, %#x, %p) stub\n", surface, luid, arg3, arg4, arg5, arg6, arg7, arg8 );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtSetCompositionSurfaceStatistics (win32u.@)
 */
NTSTATUS WINAPI NtSetCompositionSurfaceStatistics( HANDLE surface, const void *luid, const void *stats )
{
    TRACE( "(%p, %p, %p)\n", surface, luid, stats );
    if (!surface) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtTokenManagerConfirmOutstandingAnalogToken (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerConfirmOutstandingAnalogToken( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtTokenManagerCreateCompositionTokenHandle (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerCreateCompositionTokenHandle( HANDLE surface, const void *luid,
                                                            ULONG arg3, ULONG arg4, ULONG arg5,
                                                            HANDLE *out_token )
{
    FIXME( "(%p, %p, %#x, %#x, %#x, %p) stub\n", surface, luid, arg3, arg4, arg5, out_token );
    if (!out_token) return STATUS_INVALID_PARAMETER;
    *out_token = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerCreateFlipObjectReturnTokenHandle (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerCreateFlipObjectReturnTokenHandle( HANDLE flip_obj, ULONG flags, HANDLE *out_token )
{
    FIXME( "(%p, %#x, %p) stub\n", flip_obj, flags, out_token );
    if (!out_token) return STATUS_INVALID_PARAMETER;
    *out_token = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerCreateFlipObjectTokenHandle (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerCreateFlipObjectTokenHandle( HANDLE flip_obj, ULONG arg2, ULONG arg3,
                                                           ULONG arg4, ULONG arg5, ULONG arg6,
                                                           ULONG arg7, ULONG arg8, HANDLE *out_token )
{
    FIXME( "(%p, %#x, %#x, %#x, %#x, %#x, %#x, %#x, %p) stub\n",
           flip_obj, arg2, arg3, arg4, arg5, arg6, arg7, arg8, out_token );
    if (!out_token) return STATUS_INVALID_PARAMETER;
    *out_token = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerGetAnalogExclusiveSurfaceUpdates (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerGetAnalogExclusiveSurfaceUpdates( void *arg1, ULONG arg2, void *arg3,
                                                                ULONG arg4, ULONG *out_count )
{
    FIXME( "(%p, %#x, %p, %#x, %p) stub\n", arg1, arg2, arg3, arg4, out_count );
    if (out_count) *out_count = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerGetAnalogExclusiveTokenEvent (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerGetAnalogExclusiveTokenEvent( HANDLE *out_event )
{
    FIXME( "(%p) stub\n", out_event );
    if (!out_event) return STATUS_INVALID_PARAMETER;
    *out_event = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerOpenSectionAndEvents (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerOpenSectionAndEvents( void **out_section, SIZE_T *out_size,
                                                    HANDLE *out_event1, HANDLE *out_event2 )
{
    FIXME( "(%p, %p, %p, %p) stub\n", out_section, out_size, out_event1, out_event2 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtTokenManagerThread (win32u.@)
 */
NTSTATUS WINAPI NtTokenManagerThread( HANDLE event )
{
    FIXME( "(%p) stub\n", event );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtUnBindCompositionSurface (win32u.@)
 */
NTSTATUS WINAPI NtUnBindCompositionSurface( HANDLE surface, const void *luid )
{
    struct comp_surface *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", surface, luid );
    if (!surface) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_comp_surface_locked( surface )))
    {
        entry->bound = FALSE;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtUpdateInputSinkTransforms (win32u.@)
 */
NTSTATUS WINAPI NtUpdateInputSinkTransforms( const void *entries, ULONG count )
{
    TRACE( "(%p, %u)\n", entries, count );
    if (count && !entries) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtUserAddVisualIdentifier (win32u.@)
 */
BOOL WINAPI NtUserAddVisualIdentifier( HWND hwnd, ULONG *out_id )
{
    TRACE( "(%p, %p)\n", hwnd, out_id );
    if (!is_window( hwnd ) || !out_id)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *out_id = (ULONG)InterlockedIncrement( (LONG *)&next_visual_id );
    return TRUE;
}

/*****************************************************************
 *           NtUserCompositionInputSinkLuidFromPoint (win32u.@)
 */
BOOL WINAPI NtUserCompositionInputSinkLuidFromPoint( HWND hwnd, LONG x, LONG y, LUID *luid, ULONG *flags )
{
    FIXME( "(%p, %d, %d, %p, %p) stub\n", hwnd, x, y, luid, flags );
    if (!luid)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    luid->LowPart = 0;
    luid->HighPart = 0;
    if (flags) *flags = 0;
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserCompositionInputSinkViewInstanceIdFromPoint (win32u.@)
 */
BOOL WINAPI NtUserCompositionInputSinkViewInstanceIdFromPoint( const POINT *pt, ULONG *view_id )
{
    FIXME( "(%p, %p) stub\n", pt, view_id );
    if (!pt || !view_id)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *view_id = 0;
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserGetClipboardAccessToken (win32u.@)
 */
BOOL WINAPI NtUserGetClipboardAccessToken( HANDLE *out_token, ACCESS_MASK access )
{
    FIXME( "(%p, %#x) stub\n", out_token, access );
    if (!out_token)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *out_token = NULL;
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserGetDCompositionHwndBitmap (win32u.@)
 */
BOOL WINAPI NtUserGetDCompositionHwndBitmap( HWND hwnd, HBITMAP *out_bitmap )
{
    FIXME( "(%p, %p) stub\n", hwnd, out_bitmap );
    if (!is_window( hwnd ) || !out_bitmap)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *out_bitmap = NULL;
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserGetDesktopVisualTransform (win32u.@)
 */
BOOL WINAPI NtUserGetDesktopVisualTransform( void *transform )
{
    FIXME( "(%p) stub\n", transform );
    if (!transform)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserGetResizeDCompositionSynchronizationObject (win32u.@)
 */
BOOL WINAPI NtUserGetResizeDCompositionSynchronizationObject( HWND hwnd, HANDLE *out_sync )
{
    FIXME( "(%p, %p) stub\n", hwnd, out_sync );
    if (!is_window( hwnd ) || !out_sync)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *out_sync = NULL;
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserGetWindowCompositionInfo (win32u.@)
 */
BOOL WINAPI NtUserGetWindowCompositionInfo( HWND hwnd, void *info )
{
    FIXME( "(%p, %p) stub\n", hwnd, info );
    if (!is_window( hwnd ) || !info)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/*****************************************************************
 *           NtUserHidePointerContactVisualization (win32u.@)
 */
BOOL WINAPI NtUserHidePointerContactVisualization( BOOL hide )
{
    TRACE( "(%d)\n", hide );
    hide_pointer_contact_vis = !!hide;
    return TRUE;
}

/*****************************************************************
 *           NtUserMapPointsByVisualIdentifier (win32u.@)
 */
BOOL WINAPI NtUserMapPointsByVisualIdentifier( HWND hwnd, ULONG visual_id, ULONG flags,
                                               ULONG count, POINT *pts )
{
    TRACE( "(%p, %u, %#x, %u, %p)\n", hwnd, visual_id, flags, count, pts );
    if (!is_window( hwnd ) || (count && !pts))
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

/*****************************************************************
 *           NtUserRegisterManipulationThread (win32u.@)
 */
BOOL WINAPI NtUserRegisterManipulationThread( HANDLE thread )
{
    TRACE( "(%p)\n", thread );
    return TRUE;
}

/*****************************************************************
 *           NtUserRemoveVisualIdentifier (win32u.@)
 */
BOOL WINAPI NtUserRemoveVisualIdentifier( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

/*****************************************************************
 *           NtUserSetDesktopVisualInputSink (win32u.@)
 */
BOOL WINAPI NtUserSetDesktopVisualInputSink( HANDLE sink, ULONG flags )
{
    FIXME( "(%p, %#x) stub\n", sink, flags );
    return TRUE;
}

/*****************************************************************
 *           NtUserSetWindowCompositionTransition (win32u.@)
 */
BOOL WINAPI NtUserSetWindowCompositionTransition( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4,
                                                  ULONG arg5, ULONG arg6, void *arg7 )
{
    FIXME( "(%p, %#x, %#x, %#x, %#x, %#x, %p) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6, arg7 );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

/*****************************************************************
 *           NtValidateCompositionSurfaceHandle (win32u.@)
 */
NTSTATUS WINAPI NtValidateCompositionSurfaceHandle( HANDLE surface, LUID *out_luid )
{
    struct comp_surface *entry;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p, %p)\n", surface, out_luid );
    if (!surface) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &dcomp_lock );
    if ((entry = find_comp_surface_locked( surface )))
    {
        if (out_luid) *out_luid = entry->luid;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock( &dcomp_lock );
    return status;
}

/*****************************************************************
 *           NtVisualCaptureBits (win32u.@)
 */
NTSTATUS WINAPI NtVisualCaptureBits( HANDLE channel, ULONG visual, INT x, INT y, INT width, INT height,
                                     ULONG flags, ULONG format, void *bits )
{
    FIXME( "(%p, %u, %d, %d, %d, %d, %#x, %#x, %p) stub\n",
           channel, visual, x, y, width, height, flags, format, bits );
    if (!channel || !bits || width <= 0 || height <= 0) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}
