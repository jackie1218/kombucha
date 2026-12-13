/*
 * Modern Input Thread (MIT), Raw Input Manager (RIM), and Moderncore syscalls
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

WINE_DEFAULT_DEBUG_CHANNEL(win32u);

static pthread_mutex_t mit_rim_lock = PTHREAD_MUTEX_INITIALIZER;
static BOOL mit_input_active = FALSE;
static BOOL mit_mouse_intercept = FALSE;
static BOOL rim_test_mode = FALSE;
static ULONG mit_kbd_routing_policy = 0;
static BOOL mit_kbd_overrider = FALSE;
static LONG next_rim_handle = 0x5000;

struct rim_registration
{
    HANDLE handle;
    BOOL   in_use;
};

#define MAX_RIM_OBJECTS 128
static struct rim_registration rim_regs[MAX_RIM_OBJECTS];
static struct rim_registration rim_observers[MAX_RIM_OBJECTS];

struct moderncore_sync_entry
{
    HWND hwnd;
    BOOL enabled;
    BOOL in_use;
};

static struct moderncore_sync_entry mc_sync_entries[MAX_RIM_OBJECTS];

static HANDLE alloc_rim_handle( void )
{
    LONG id = InterlockedIncrement( &next_rim_handle );
    return ULongToHandle( (ULONG)id );
}

/*****************************************************************
 *           NtConfigureInputSpace (win32u.@)
 */
NTSTATUS WINAPI NtConfigureInputSpace( ULONG space_id, const void *config, ULONG size )
{
    FIXME( "(%u, %p, %u) stub\n", space_id, config, size );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtHWCursorUpdatePointer (win32u.@)
 */
NTSTATUS WINAPI NtHWCursorUpdatePointer( ULONG arg1, ULONG arg2 )
{
    TRACE( "(%#x, %#x)\n", arg1, arg2 );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtInputSpaceRegionFromPoint (win32u.@)
 */
NTSTATUS WINAPI NtInputSpaceRegionFromPoint( LONG x, LONG y, ULONG flags, void *region, ULONG size )
{
    FIXME( "(%d, %d, %#x, %p, %u) stub\n", x, y, flags, region, size );
    if (!region) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtKSTInitialize (win32u.@)
 */
NTSTATUS WINAPI NtKSTInitialize( void *arg1, ULONG arg2 )
{
    FIXME( "(%p, %#x) stub\n", arg1, arg2 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtKSTWait (win32u.@)
 */
NTSTATUS WINAPI NtKSTWait( void )
{
    FIXME( "() stub\n" );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITAccessibilityTimerNotification (win32u.@)
 */
NTSTATUS WINAPI NtMITAccessibilityTimerNotification( ULONG timer_id )
{
    TRACE( "(%u)\n", timer_id );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITActivateInputProcessing (win32u.@)
 */
NTSTATUS WINAPI NtMITActivateInputProcessing( HANDLE event, void *info )
{
    TRACE( "(%p, %p)\n", event, info );
    mit_input_active = TRUE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITConfigureVirtualTouchpad (win32u.@)
 */
NTSTATUS WINAPI NtMITConfigureVirtualTouchpad( const void *config, ULONG size )
{
    FIXME( "(%p, %u) stub\n", config, size );
    if (!config || !size) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITCoreMsgKOpenConnectionTo (win32u.@)
 */
NTSTATUS WINAPI NtMITCoreMsgKOpenConnectionTo( ULONG endpoint, HANDLE *out_handle )
{
    FIXME( "(%u, %p) stub\n", endpoint, out_handle );
    if (!out_handle) return STATUS_INVALID_PARAMETER;
    *out_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITDeactivateInputProcessing (win32u.@)
 */
NTSTATUS WINAPI NtMITDeactivateInputProcessing( void )
{
    TRACE( "()\n" );
    mit_input_active = FALSE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITDisableMouseIntercept (win32u.@)
 */
NTSTATUS WINAPI NtMITDisableMouseIntercept( void )
{
    TRACE( "()\n" );
    mit_mouse_intercept = FALSE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITDispatchCompletion (win32u.@)
 */
NTSTATUS WINAPI NtMITDispatchCompletion( HANDLE handle, ULONG status )
{
    TRACE( "(%p, %#x)\n", handle, status );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITEnableMouseIntercept (win32u.@)
 */
NTSTATUS WINAPI NtMITEnableMouseIntercept( void *info )
{
    TRACE( "(%p)\n", info );
    mit_mouse_intercept = TRUE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITGetCursorUpdateHandle (win32u.@)
 */
HANDLE WINAPI NtMITGetCursorUpdateHandle( void )
{
    FIXME( "() stub\n" );
    return NULL;
}

/*****************************************************************
 *           NtMITInitMinuserThread (win32u.@)
 */
NTSTATUS WINAPI NtMITInitMinuserThread( void *info )
{
    TRACE( "(%p)\n", info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITMinuserSetInputTransformOffset (win32u.@)
 */
NTSTATUS WINAPI NtMITMinuserSetInputTransformOffset( ULONG id, LONG x, LONG y )
{
    TRACE( "(%u, %d, %d)\n", id, x, y );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITMinuserWindowCreated (win32u.@)
 */
NTSTATUS WINAPI NtMITMinuserWindowCreated( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITMinuserWindowDestroyed (win32u.@)
 */
NTSTATUS WINAPI NtMITMinuserWindowDestroyed( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITPostMouseInputMessage (win32u.@)
 */
NTSTATUS WINAPI NtMITPostMouseInputMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam )
{
    FIXME( "(%p, %#x, %#lx, %#lx) stub\n", hwnd, msg, (unsigned long)wparam, (unsigned long)lparam );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITPostThreadEventMessage (win32u.@)
 */
NTSTATUS WINAPI NtMITPostThreadEventMessage( DWORD tid, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam, ULONG flags )
{
    FIXME( "(%#x, %#x, %#lx, %#lx, %#x) stub\n", tid, msg, (unsigned long)wparam, (unsigned long)lparam, flags );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITPostWindowEventMessage (win32u.@)
 */
NTSTATUS WINAPI NtMITPostWindowEventMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam, LONG_PTR lparam, ULONG flags )
{
    FIXME( "(%p, %#x, %#lx, %#lx, %#x) stub\n", hwnd, msg, (unsigned long)wparam, (unsigned long)lparam, flags );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITPrepareReceiveInputMessage (win32u.@)
 */
NTSTATUS WINAPI NtMITPrepareReceiveInputMessage( HANDLE handle, void *arg2, void *arg3,
                                                 void *arg4, void *arg5, ULONG arg6 )
{
    FIXME( "(%p, %p, %p, %p, %p, %#x) stub\n", handle, arg2, arg3, arg4, arg5, arg6 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITPrepareSendInputMessage (win32u.@)
 */
NTSTATUS WINAPI NtMITPrepareSendInputMessage( HANDLE handle, void *arg2, ULONG arg3 )
{
    FIXME( "(%p, %p, %#x) stub\n", handle, arg2, arg3 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITProcessDelegateCapturedPointers (win32u.@)
 */
NTSTATUS WINAPI NtMITProcessDelegateCapturedPointers( void *info )
{
    FIXME( "(%p) stub\n", info );
    if (!info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITSetForegroundRoutingInfo (win32u.@)
 */
NTSTATUS WINAPI NtMITSetForegroundRoutingInfo( const void *info )
{
    TRACE( "(%p)\n", info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetInputCallbacks (win32u.@)
 */
NTSTATUS WINAPI NtMITSetInputCallbacks( const void *callbacks )
{
    TRACE( "(%p)\n", callbacks );
    if (!callbacks) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetInputDelegationMode (win32u.@)
 */
NTSTATUS WINAPI NtMITSetInputDelegationMode( ULONG arg1, ULONG arg2, ULONG arg3, ULONG arg4 )
{
    TRACE( "(%#x, %#x, %#x, %#x)\n", arg1, arg2, arg3, arg4 );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetInputObservationState (win32u.@)
 */
NTSTATUS WINAPI NtMITSetInputObservationState( ULONG arg1, ULONG arg2, BOOL enable )
{
    TRACE( "(%#x, %#x, %d)\n", arg1, arg2, enable );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetKeyboardInputRoutingPolicy (win32u.@)
 */
NTSTATUS WINAPI NtMITSetKeyboardInputRoutingPolicy( ULONG policy )
{
    TRACE( "(%#x)\n", policy );
    mit_kbd_routing_policy = policy;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetKeyboardOverriderState (win32u.@)
 */
NTSTATUS WINAPI NtMITSetKeyboardOverriderState( BOOL state )
{
    TRACE( "(%d)\n", state );
    mit_kbd_overrider = !!state;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSetLastInputRecipient (win32u.@)
 */
NTSTATUS WINAPI NtMITSetLastInputRecipient( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITSynthesizeKeyboardInput (win32u.@)
 */
NTSTATUS WINAPI NtMITSynthesizeKeyboardInput( const void *input, ULONG count, ULONG flags )
{
    FIXME( "(%p, %u, %#x) stub\n", input, count, flags );
    if (count && !input) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITSynthesizeMouseInput (win32u.@)
 */
NTSTATUS WINAPI NtMITSynthesizeMouseInput( const void *input, ULONG count, ULONG flags )
{
    FIXME( "(%p, %u, %#x) stub\n", input, count, flags );
    if (count && !input) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITSynthesizeTouchInput (win32u.@)
 */
NTSTATUS WINAPI NtMITSynthesizeTouchInput( const void *input )
{
    FIXME( "(%p) stub\n", input );
    if (!input) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMITUninitMinuserThread (win32u.@)
 */
NTSTATUS WINAPI NtMITUninitMinuserThread( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMITUpdateInputGlobals (win32u.@)
 */
NTSTATUS WINAPI NtMITUpdateInputGlobals( ULONG arg1, ULONG arg2, const void *arg3, ULONG arg4, ULONG arg5 )
{
    TRACE( "(%#x, %#x, %p, %#x, %#x)\n", arg1, arg2, arg3, arg4, arg5 );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMinGetInputTransform (win32u.@)
 */
NTSTATUS WINAPI NtMinGetInputTransform( HWND hwnd, ULONG flags, void *transform )
{
    FIXME( "(%p, %#x, %p) stub\n", hwnd, flags, transform );
    if (!transform) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMinInteropCoreMessagingWithInput (win32u.@)
 */
NTSTATUS WINAPI NtMinInteropCoreMessagingWithInput( void *params )
{
    FIXME( "(%p) stub\n", params );
    if (!params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMinQPeekForInput (win32u.@)
 */
NTSTATUS WINAPI NtMinQPeekForInput( void *arg1, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5,
                                    ULONG arg6, ULONG arg7, ULONG arg8, void *arg9 )
{
    FIXME( "(%p, %#x, %#x, %#x, %#x, %#x, %#x, %#x, %p) stub\n",
           arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9 );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtMinQSuspendInputProcessing (win32u.@)
 */
NTSTATUS WINAPI NtMinQSuspendInputProcessing( BOOL suspend )
{
    TRACE( "(%d)\n", suspend );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtMinQUpdateWakeMask (win32u.@)
 */
NTSTATUS WINAPI NtMinQUpdateWakeMask( ULONG mask )
{
    TRACE( "(%#x)\n", mask );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreBeginLayoutUpdate (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreBeginLayoutUpdate( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreCreateGDIHwndTarget (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreCreateGDIHwndTarget( HWND hwnd, ULONG flags, HANDLE *out_target )
{
    FIXME( "(%p, %#x, %p) stub\n", hwnd, flags, out_target );
    if (!out_target) return STATUS_INVALID_PARAMETER;
    *out_target = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtModerncoreDestroyGDIHwndTarget (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreDestroyGDIHwndTarget( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreEnableResizeLayoutSynchronization (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreEnableResizeLayoutSynchronization( HWND hwnd, ULONG flags, BOOL enable )
{
    unsigned int i;
    int free_idx = -1;

    TRACE( "(%p, %#x, %d)\n", hwnd, flags, enable );
    if (!hwnd) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (mc_sync_entries[i].in_use && mc_sync_entries[i].hwnd == hwnd)
        {
            mc_sync_entries[i].enabled = !!enable;
            pthread_mutex_unlock( &mit_rim_lock );
            return STATUS_SUCCESS;
        }
        if (!mc_sync_entries[i].in_use && free_idx < 0)
            free_idx = i;
    }
    if (free_idx >= 0)
    {
        mc_sync_entries[free_idx].in_use = TRUE;
        mc_sync_entries[free_idx].hwnd = hwnd;
        mc_sync_entries[free_idx].enabled = !!enable;
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreIdleTimerThread (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreIdleTimerThread( void )
{
    FIXME( "() stub\n" );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtModerncoreIsResizeLayoutSynchronizationEnabled (win32u.@)
 */
BOOL WINAPI NtModerncoreIsResizeLayoutSynchronizationEnabled( HWND hwnd, ULONG flags )
{
    unsigned int i;
    BOOL enabled = FALSE;

    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!hwnd) return FALSE;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (mc_sync_entries[i].in_use && mc_sync_entries[i].hwnd == hwnd)
        {
            enabled = mc_sync_entries[i].enabled;
            break;
        }
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return enabled;
}

/*****************************************************************
 *           NtModerncoreProcessConnect (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreProcessConnect( HANDLE port, void *info )
{
    FIXME( "(%p, %p) stub\n", port, info );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreRegisterEnhancedNavigationWindowHandle (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreRegisterEnhancedNavigationWindowHandle( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!hwnd) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreRegisterNavigationWindowHandle (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreRegisterNavigationWindowHandle( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!hwnd) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreSetNavigationServiceSid (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreSetNavigationServiceSid( const void *sid )
{
    TRACE( "(%p)\n", sid );
    if (!sid) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtModerncoreUnregisterNavigationWindowHandle (win32u.@)
 */
NTSTATUS WINAPI NtModerncoreUnregisterNavigationWindowHandle( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!hwnd) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMAddInputObserver (win32u.@)
 */
NTSTATUS WINAPI NtRIMAddInputObserver( void *arg1, ULONG arg2, ULONG arg3, ULONG arg4,
                                       ULONG arg5, ULONG arg6, ULONG arg7, HANDLE *out_observer )
{
    unsigned int i;

    TRACE( "(%p, %#x, %#x, %#x, %#x, %#x, %#x, %p)\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7, out_observer );
    if (!out_observer) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (!rim_observers[i].in_use)
        {
            rim_observers[i].in_use = TRUE;
            rim_observers[i].handle = alloc_rim_handle();
            *out_observer = rim_observers[i].handle;
            pthread_mutex_unlock( &mit_rim_lock );
            return STATUS_SUCCESS;
        }
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}

/*****************************************************************
 *           NtRIMAreSiblingDevices (win32u.@)
 */
NTSTATUS WINAPI NtRIMAreSiblingDevices( HANDLE dev1, HANDLE dev2, BOOL *are_siblings )
{
    TRACE( "(%p, %p, %p)\n", dev1, dev2, are_siblings );
    if (!are_siblings) return STATUS_INVALID_PARAMETER;
    *are_siblings = (dev1 && dev1 == dev2);
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMDeviceIoControl (win32u.@)
 */
NTSTATUS WINAPI NtRIMDeviceIoControl( HANDLE rim, HANDLE device, ULONG ioctl, void *in_buf, ULONG in_size,
                                      void *out_buf, ULONG out_size, ULONG *ret_size, BOOL async )
{
    FIXME( "(%p, %p, %#x, %p, %u, %p, %u, %p, %d) stub\n",
           rim, device, ioctl, in_buf, in_size, out_buf, out_size, ret_size, async );
    if (ret_size) *ret_size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMEnableMonitorMappingForDevice (win32u.@)
 */
NTSTATUS WINAPI NtRIMEnableMonitorMappingForDevice( HANDLE rim, HANDLE device, HMONITOR monitor )
{
    TRACE( "(%p, %p, %p)\n", rim, device, monitor );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMFreeInputBuffer (win32u.@)
 */
NTSTATUS WINAPI NtRIMFreeInputBuffer( HANDLE rim, void *buf )
{
    TRACE( "(%p, %p)\n", rim, buf );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMGetDevicePreparsedData (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetDevicePreparsedData( HANDLE rim, HANDLE device, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p, %p) stub\n", rim, device, buf, size );
    if (!size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMGetDevicePreparsedDataLockfree (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetDevicePreparsedDataLockfree( HANDLE device, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p) stub\n", device, buf, size );
    if (!size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMGetDeviceProperties (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetDeviceProperties( HANDLE rim, HANDLE device, void *props )
{
    FIXME( "(%p, %p, %p) stub\n", rim, device, props );
    if (!props) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMGetDevicePropertiesLockfree (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetDevicePropertiesLockfree( HANDLE device, void *props )
{
    FIXME( "(%p, %p) stub\n", device, props );
    if (!props) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMGetPhysicalDeviceRect (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetPhysicalDeviceRect( HANDLE rim, HANDLE device, RECT *rect )
{
    FIXME( "(%p, %p, %p) stub\n", rim, device, rect );
    if (!rect) return STATUS_INVALID_PARAMETER;
    memset( rect, 0, sizeof(*rect) );
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMGetSourceProcessId (win32u.@)
 */
NTSTATUS WINAPI NtRIMGetSourceProcessId( HANDLE rim, HANDLE device, DWORD *pid )
{
    TRACE( "(%p, %p, %p)\n", rim, device, pid );
    if (!pid) return STATUS_INVALID_PARAMETER;
    *pid = 0;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMObserveNextInput (win32u.@)
 */
NTSTATUS WINAPI NtRIMObserveNextInput( HANDLE observer )
{
    TRACE( "(%p)\n", observer );
    if (!observer) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMOnAsyncPnpWorkNotification (win32u.@)
 */
NTSTATUS WINAPI NtRIMOnAsyncPnpWorkNotification( HANDLE rim )
{
    TRACE( "(%p)\n", rim );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMOnPnpNotification (win32u.@)
 */
NTSTATUS WINAPI NtRIMOnPnpNotification( HANDLE rim )
{
    TRACE( "(%p)\n", rim );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMOnTimerNotification (win32u.@)
 */
NTSTATUS WINAPI NtRIMOnTimerNotification( HANDLE rim )
{
    TRACE( "(%p)\n", rim );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMQueryDevicePath (win32u.@)
 */
NTSTATUS WINAPI NtRIMQueryDevicePath( HANDLE device, UNICODE_STRING *path )
{
    FIXME( "(%p, %p) stub\n", device, path );
    if (!path) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/*****************************************************************
 *           NtRIMReadInput (win32u.@)
 */
NTSTATUS WINAPI NtRIMReadInput( HANDLE rim, void *buf, ULONG size, HANDLE event,
                                void *io_status, void *apc, void *context )
{
    FIXME( "(%p, %p, %u, %p, %p, %p, %p) stub\n", rim, buf, size, event, io_status, apc, context );
    if (!rim) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

static NTSTATUS alloc_rim_registration( HANDLE *out_handle )
{
    unsigned int i;

    if (!out_handle) return STATUS_INVALID_PARAMETER;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (!rim_regs[i].in_use)
        {
            rim_regs[i].in_use = TRUE;
            rim_regs[i].handle = alloc_rim_handle();
            *out_handle = rim_regs[i].handle;
            pthread_mutex_unlock( &mit_rim_lock );
            return STATUS_SUCCESS;
        }
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}

/*****************************************************************
 *           NtRIMRegisterForInput (win32u.@)
 */
NTSTATUS WINAPI NtRIMRegisterForInput( ULONG type, const UNICODE_STRING *name, ULONG flags,
                                       void *pnp_cb, void *arg5, HANDLE event, void *arg7,
                                       void *arg8, HANDLE *out_handle )
{
    TRACE( "(%#x, %p, %#x, %p, %p, %p, %p, %p, %p)\n",
           type, name, flags, pnp_cb, arg5, event, arg7, arg8, out_handle );
    return alloc_rim_registration( out_handle );
}

/*****************************************************************
 *           NtRIMRegisterForInputEx (win32u.@)
 */
NTSTATUS WINAPI NtRIMRegisterForInputEx( ULONG type, const UNICODE_STRING *name, ULONG flags,
                                         void *pnp_cb, void *arg5, HANDLE event, void *arg7,
                                         void *arg8, ULONG arg9, HANDLE *out_handle )
{
    TRACE( "(%#x, %p, %#x, %p, %p, %p, %p, %p, %#x, %p)\n",
           type, name, flags, pnp_cb, arg5, event, arg7, arg8, arg9, out_handle );
    return alloc_rim_registration( out_handle );
}

/*****************************************************************
 *           NtRIMRemoveInputObserver (win32u.@)
 */
NTSTATUS WINAPI NtRIMRemoveInputObserver( HANDLE observer )
{
    unsigned int i;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p)\n", observer );
    if (!observer) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (rim_observers[i].in_use && rim_observers[i].handle == observer)
        {
            rim_observers[i].in_use = FALSE;
            status = STATUS_SUCCESS;
            break;
        }
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return status;
}

/*****************************************************************
 *           NtRIMSetDeadzoneRotation (win32u.@)
 */
NTSTATUS WINAPI NtRIMSetDeadzoneRotation( ULONG rotation )
{
    TRACE( "(%u)\n", rotation );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMSetExtendedDeviceProperty (win32u.@)
 */
NTSTATUS WINAPI NtRIMSetExtendedDeviceProperty( HANDLE device, ULONG prop, const void *value )
{
    TRACE( "(%p, %u, %p)\n", device, prop, value );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMSetTestModeStatus (win32u.@)
 */
NTSTATUS WINAPI NtRIMSetTestModeStatus( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    rim_test_mode = !!enable;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtRIMUnregisterForInput (win32u.@)
 */
NTSTATUS WINAPI NtRIMUnregisterForInput( HANDLE rim )
{
    unsigned int i;
    NTSTATUS status = STATUS_INVALID_HANDLE;

    TRACE( "(%p)\n", rim );
    if (!rim) return STATUS_INVALID_HANDLE;

    pthread_mutex_lock( &mit_rim_lock );
    for (i = 0; i < MAX_RIM_OBJECTS; i++)
    {
        if (rim_regs[i].in_use && rim_regs[i].handle == rim)
        {
            rim_regs[i].in_use = FALSE;
            status = STATUS_SUCCESS;
            break;
        }
    }
    pthread_mutex_unlock( &mit_rim_lock );
    return status;
}

/*****************************************************************
 *           NtRIMUpdateInputObserverRegistration (win32u.@)
 */
NTSTATUS WINAPI NtRIMUpdateInputObserverRegistration( HANDLE observer, ULONG flags, void *arg3, ULONG arg4 )
{
    TRACE( "(%p, %#x, %p, %#x)\n", observer, flags, arg3, arg4 );
    if (!observer) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetCursorInputSpace (win32u.@)
 */
NTSTATUS WINAPI NtSetCursorInputSpace( ULONG space_id, ULONG flags )
{
    TRACE( "(%u, %#x)\n", space_id, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetPointerDeviceInputSpace (win32u.@)
 */
NTSTATUS WINAPI NtSetPointerDeviceInputSpace( HANDLE device, ULONG space_id, ULONG flags )
{
    TRACE( "(%p, %u, %#x)\n", device, space_id, flags );
    return STATUS_SUCCESS;
}

/*****************************************************************
 *           NtSetShellCursorState (win32u.@)
 */
NTSTATUS WINAPI NtSetShellCursorState( ULONG state, ULONG arg2, ULONG arg3 )
{
    TRACE( "(%#x, %#x, %#x)\n", state, arg2, arg3 );
    return STATUS_SUCCESS;
}
