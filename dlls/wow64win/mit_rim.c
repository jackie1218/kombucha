/*
 * WoW64 thunks for mit_rim win32u syscalls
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

NTSTATUS WINAPI wow64_NtConfigureInputSpace( UINT *args )
{
    ULONG space_id = get_ulong( &args );
    const void * config = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtConfigureInputSpace( space_id, config, size );
}

NTSTATUS WINAPI wow64_NtHWCursorUpdatePointer( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    return NtHWCursorUpdatePointer( arg1, arg2 );
}

NTSTATUS WINAPI wow64_NtInputSpaceRegionFromPoint( UINT *args )
{
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    void * region = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtInputSpaceRegionFromPoint( x, y, flags, region, size );
}

NTSTATUS WINAPI wow64_NtKSTInitialize( UINT *args )
{
    void * arg1 = get_ptr( &args );
    ULONG arg2 = get_ulong( &args );
    return NtKSTInitialize( arg1, arg2 );
}

NTSTATUS WINAPI wow64_NtKSTWait( UINT *args )
{
    return NtKSTWait();
}

NTSTATUS WINAPI wow64_NtMITAccessibilityTimerNotification( UINT *args )
{
    ULONG timer_id = get_ulong( &args );
    return NtMITAccessibilityTimerNotification( timer_id );
}

NTSTATUS WINAPI wow64_NtMITActivateInputProcessing( UINT *args )
{
    HANDLE event = get_handle( &args );
    void * info = get_ptr( &args );
    return NtMITActivateInputProcessing( event, info );
}

NTSTATUS WINAPI wow64_NtMITConfigureVirtualTouchpad( UINT *args )
{
    const void * config = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtMITConfigureVirtualTouchpad( config, size );
}

NTSTATUS WINAPI wow64_NtMITCoreMsgKOpenConnectionTo( UINT *args )
{
    ULONG endpoint = get_ulong( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtMITCoreMsgKOpenConnectionTo( endpoint, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtMITDeactivateInputProcessing( UINT *args )
{
    return NtMITDeactivateInputProcessing();
}

NTSTATUS WINAPI wow64_NtMITDisableMouseIntercept( UINT *args )
{
    return NtMITDisableMouseIntercept();
}

NTSTATUS WINAPI wow64_NtMITDispatchCompletion( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG status = get_ulong( &args );
    return NtMITDispatchCompletion( handle, status );
}

NTSTATUS WINAPI wow64_NtMITEnableMouseIntercept( UINT *args )
{
    void * info = get_ptr( &args );
    return NtMITEnableMouseIntercept( info );
}

NTSTATUS WINAPI wow64_NtMITGetCursorUpdateHandle( UINT *args )
{
    return HandleToUlong( NtMITGetCursorUpdateHandle() );
}

NTSTATUS WINAPI wow64_NtMITInitMinuserThread( UINT *args )
{
    void * info = get_ptr( &args );
    return NtMITInitMinuserThread( info );
}

NTSTATUS WINAPI wow64_NtMITMinuserSetInputTransformOffset( UINT *args )
{
    ULONG id = get_ulong( &args );
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    return NtMITMinuserSetInputTransformOffset( id, x, y );
}

NTSTATUS WINAPI wow64_NtMITMinuserWindowCreated( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtMITMinuserWindowCreated( hwnd );
}

NTSTATUS WINAPI wow64_NtMITMinuserWindowDestroyed( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtMITMinuserWindowDestroyed( hwnd );
}

NTSTATUS WINAPI wow64_NtMITPostMouseInputMessage( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG msg = get_ulong( &args );
    ULONG_PTR wparam = get_ulong( &args );
    LONG_PTR lparam = get_ulong( &args );
    return NtMITPostMouseInputMessage( hwnd, msg, wparam, lparam );
}

NTSTATUS WINAPI wow64_NtMITPostThreadEventMessage( UINT *args )
{
    DWORD tid = get_ulong( &args );
    ULONG msg = get_ulong( &args );
    ULONG_PTR wparam = get_ulong( &args );
    LONG_PTR lparam = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtMITPostThreadEventMessage( tid, msg, wparam, lparam, flags );
}

NTSTATUS WINAPI wow64_NtMITPostWindowEventMessage( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG msg = get_ulong( &args );
    ULONG_PTR wparam = get_ulong( &args );
    LONG_PTR lparam = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtMITPostWindowEventMessage( hwnd, msg, wparam, lparam, flags );
}

NTSTATUS WINAPI wow64_NtMITPrepareReceiveInputMessage( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void * arg2 = get_ptr( &args );
    void * arg3 = get_ptr( &args );
    void * arg4 = get_ptr( &args );
    void * arg5 = get_ptr( &args );
    ULONG arg6 = get_ulong( &args );
    return NtMITPrepareReceiveInputMessage( handle, arg2, arg3, arg4, arg5, arg6 );
}

NTSTATUS WINAPI wow64_NtMITPrepareSendInputMessage( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void * arg2 = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    return NtMITPrepareSendInputMessage( handle, arg2, arg3 );
}

NTSTATUS WINAPI wow64_NtMITProcessDelegateCapturedPointers( UINT *args )
{
    void * info = get_ptr( &args );
    return NtMITProcessDelegateCapturedPointers( info );
}

NTSTATUS WINAPI wow64_NtMITSetForegroundRoutingInfo( UINT *args )
{
    const void * info = get_ptr( &args );
    return NtMITSetForegroundRoutingInfo( info );
}

NTSTATUS WINAPI wow64_NtMITSetInputCallbacks( UINT *args )
{
    const void * callbacks = get_ptr( &args );
    return NtMITSetInputCallbacks( callbacks );
}

NTSTATUS WINAPI wow64_NtMITSetInputDelegationMode( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    return NtMITSetInputDelegationMode( arg1, arg2, arg3, arg4 );
}

NTSTATUS WINAPI wow64_NtMITSetInputObservationState( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtMITSetInputObservationState( arg1, arg2, enable );
}

NTSTATUS WINAPI wow64_NtMITSetKeyboardInputRoutingPolicy( UINT *args )
{
    ULONG policy = get_ulong( &args );
    return NtMITSetKeyboardInputRoutingPolicy( policy );
}

NTSTATUS WINAPI wow64_NtMITSetKeyboardOverriderState( UINT *args )
{
    BOOL state = get_ulong( &args );
    return NtMITSetKeyboardOverriderState( state );
}

NTSTATUS WINAPI wow64_NtMITSetLastInputRecipient( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtMITSetLastInputRecipient( hwnd );
}

NTSTATUS WINAPI wow64_NtMITSynthesizeKeyboardInput( UINT *args )
{
    const void * input = get_ptr( &args );
    ULONG count = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtMITSynthesizeKeyboardInput( input, count, flags );
}

NTSTATUS WINAPI wow64_NtMITSynthesizeMouseInput( UINT *args )
{
    const void * input = get_ptr( &args );
    ULONG count = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtMITSynthesizeMouseInput( input, count, flags );
}

NTSTATUS WINAPI wow64_NtMITSynthesizeTouchInput( UINT *args )
{
    const void * input = get_ptr( &args );
    return NtMITSynthesizeTouchInput( input );
}

NTSTATUS WINAPI wow64_NtMITUninitMinuserThread( UINT *args )
{
    return NtMITUninitMinuserThread();
}

NTSTATUS WINAPI wow64_NtMITUpdateInputGlobals( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    const void * arg3 = get_ptr( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return NtMITUpdateInputGlobals( arg1, arg2, arg3, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtMinGetInputTransform( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    void * transform = get_ptr( &args );
    return NtMinGetInputTransform( hwnd, flags, transform );
}

NTSTATUS WINAPI wow64_NtMinInteropCoreMessagingWithInput( UINT *args )
{
    void * params = get_ptr( &args );
    return NtMinInteropCoreMessagingWithInput( params );
}

NTSTATUS WINAPI wow64_NtMinQPeekForInput( UINT *args )
{
    void * arg1 = get_ptr( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    ULONG arg8 = get_ulong( &args );
    void * arg9 = get_ptr( &args );
    return NtMinQPeekForInput( arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9 );
}

NTSTATUS WINAPI wow64_NtMinQSuspendInputProcessing( UINT *args )
{
    BOOL suspend = get_ulong( &args );
    return NtMinQSuspendInputProcessing( suspend );
}

NTSTATUS WINAPI wow64_NtMinQUpdateWakeMask( UINT *args )
{
    ULONG mask = get_ulong( &args );
    return NtMinQUpdateWakeMask( mask );
}

NTSTATUS WINAPI wow64_NtModerncoreBeginLayoutUpdate( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreBeginLayoutUpdate( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtModerncoreCreateGDIHwndTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_target32 = get_ptr( &args );
    HANDLE out_target = out_target32 ? LongToHandle( *out_target32 ) : NULL;
    NTSTATUS ret = NtModerncoreCreateGDIHwndTarget( hwnd, flags, out_target32 ? &out_target : NULL );
    if (out_target32) *out_target32 = HandleToULong( out_target );
    return ret;
}

NTSTATUS WINAPI wow64_NtModerncoreDestroyGDIHwndTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreDestroyGDIHwndTarget( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtModerncoreEnableResizeLayoutSynchronization( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtModerncoreEnableResizeLayoutSynchronization( hwnd, flags, enable );
}

NTSTATUS WINAPI wow64_NtModerncoreIdleTimerThread( UINT *args )
{
    return NtModerncoreIdleTimerThread();
}

NTSTATUS WINAPI wow64_NtModerncoreIsResizeLayoutSynchronizationEnabled( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreIsResizeLayoutSynchronizationEnabled( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtModerncoreProcessConnect( UINT *args )
{
    HANDLE port = get_handle( &args );
    void * info = get_ptr( &args );
    return NtModerncoreProcessConnect( port, info );
}

NTSTATUS WINAPI wow64_NtModerncoreRegisterEnhancedNavigationWindowHandle( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreRegisterEnhancedNavigationWindowHandle( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtModerncoreRegisterNavigationWindowHandle( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreRegisterNavigationWindowHandle( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtModerncoreSetNavigationServiceSid( UINT *args )
{
    const void * sid = get_ptr( &args );
    return NtModerncoreSetNavigationServiceSid( sid );
}

NTSTATUS WINAPI wow64_NtModerncoreUnregisterNavigationWindowHandle( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtModerncoreUnregisterNavigationWindowHandle( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtRIMAddInputObserver( UINT *args )
{
    void * arg1 = get_ptr( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    ULONG *out_observer32 = get_ptr( &args );
    HANDLE out_observer = out_observer32 ? LongToHandle( *out_observer32 ) : NULL;
    NTSTATUS ret = NtRIMAddInputObserver( arg1, arg2, arg3, arg4, arg5, arg6, arg7, out_observer32 ? &out_observer : NULL );
    if (out_observer32) *out_observer32 = HandleToULong( out_observer );
    return ret;
}

NTSTATUS WINAPI wow64_NtRIMAreSiblingDevices( UINT *args )
{
    HANDLE dev1 = get_handle( &args );
    HANDLE dev2 = get_handle( &args );
    BOOL * are_siblings = get_ptr( &args );
    return NtRIMAreSiblingDevices( dev1, dev2, are_siblings );
}

NTSTATUS WINAPI wow64_NtRIMDeviceIoControl( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    ULONG ioctl = get_ulong( &args );
    void * in_buf = get_ptr( &args );
    ULONG in_size = get_ulong( &args );
    void * out_buf = get_ptr( &args );
    ULONG out_size = get_ulong( &args );
    ULONG * ret_size = get_ptr( &args );
    BOOL async = get_ulong( &args );
    return NtRIMDeviceIoControl( rim, device, ioctl, in_buf, in_size, out_buf, out_size, ret_size, async );
}

NTSTATUS WINAPI wow64_NtRIMEnableMonitorMappingForDevice( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    HMONITOR monitor = get_handle( &args );
    return NtRIMEnableMonitorMappingForDevice( rim, device, monitor );
}

NTSTATUS WINAPI wow64_NtRIMFreeInputBuffer( UINT *args )
{
    HANDLE rim = get_handle( &args );
    void * buf = get_ptr( &args );
    return NtRIMFreeInputBuffer( rim, buf );
}

NTSTATUS WINAPI wow64_NtRIMGetDevicePreparsedData( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtRIMGetDevicePreparsedData( rim, device, buf, size );
}

NTSTATUS WINAPI wow64_NtRIMGetDevicePreparsedDataLockfree( UINT *args )
{
    HANDLE device = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtRIMGetDevicePreparsedDataLockfree( device, buf, size );
}

NTSTATUS WINAPI wow64_NtRIMGetDeviceProperties( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    void * props = get_ptr( &args );
    return NtRIMGetDeviceProperties( rim, device, props );
}

NTSTATUS WINAPI wow64_NtRIMGetDevicePropertiesLockfree( UINT *args )
{
    HANDLE device = get_handle( &args );
    void * props = get_ptr( &args );
    return NtRIMGetDevicePropertiesLockfree( device, props );
}

NTSTATUS WINAPI wow64_NtRIMGetPhysicalDeviceRect( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    RECT * rect = get_ptr( &args );
    return NtRIMGetPhysicalDeviceRect( rim, device, rect );
}

NTSTATUS WINAPI wow64_NtRIMGetSourceProcessId( UINT *args )
{
    HANDLE rim = get_handle( &args );
    HANDLE device = get_handle( &args );
    DWORD * pid = get_ptr( &args );
    return NtRIMGetSourceProcessId( rim, device, pid );
}

NTSTATUS WINAPI wow64_NtRIMObserveNextInput( UINT *args )
{
    HANDLE observer = get_handle( &args );
    return NtRIMObserveNextInput( observer );
}

NTSTATUS WINAPI wow64_NtRIMOnAsyncPnpWorkNotification( UINT *args )
{
    HANDLE rim = get_handle( &args );
    return NtRIMOnAsyncPnpWorkNotification( rim );
}

NTSTATUS WINAPI wow64_NtRIMOnPnpNotification( UINT *args )
{
    HANDLE rim = get_handle( &args );
    return NtRIMOnPnpNotification( rim );
}

NTSTATUS WINAPI wow64_NtRIMOnTimerNotification( UINT *args )
{
    HANDLE rim = get_handle( &args );
    return NtRIMOnTimerNotification( rim );
}

NTSTATUS WINAPI wow64_NtRIMQueryDevicePath( UINT *args )
{
    HANDLE device = get_handle( &args );
    UNICODE_STRING32 *path32 = get_ptr( &args );
    UNICODE_STRING path;
    NTSTATUS ret = NtRIMQueryDevicePath( device, unicode_str_32to64( &path, path32 ) );
    if (path32) path32->Length = path.Length;
    return ret;
}

NTSTATUS WINAPI wow64_NtRIMReadInput( UINT *args )
{
    HANDLE rim = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    HANDLE event = get_handle( &args );
    void * io_status = get_ptr( &args );
    void * apc = get_ptr( &args );
    void * context = get_ptr( &args );
    return NtRIMReadInput( rim, buf, size, event, io_status, apc, context );
}

NTSTATUS WINAPI wow64_NtRIMRegisterForInput( UINT *args )
{
    ULONG type = get_ulong( &args );
    const UNICODE_STRING32 *name32 = get_ptr( &args );
    UNICODE_STRING name;
    ULONG flags = get_ulong( &args );
    void * pnp_cb = get_ptr( &args );
    void * arg5 = get_ptr( &args );
    HANDLE event = get_handle( &args );
    void * arg7 = get_ptr( &args );
    void * arg8 = get_ptr( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtRIMRegisterForInput( type, unicode_str_32to64( &name, name32 ), flags, pnp_cb, arg5, event, arg7, arg8, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtRIMRegisterForInputEx( UINT *args )
{
    ULONG type = get_ulong( &args );
    const UNICODE_STRING32 *name32 = get_ptr( &args );
    UNICODE_STRING name;
    ULONG flags = get_ulong( &args );
    void * pnp_cb = get_ptr( &args );
    void * arg5 = get_ptr( &args );
    HANDLE event = get_handle( &args );
    void * arg7 = get_ptr( &args );
    void * arg8 = get_ptr( &args );
    ULONG arg9 = get_ulong( &args );
    ULONG *out_handle32 = get_ptr( &args );
    HANDLE out_handle = out_handle32 ? LongToHandle( *out_handle32 ) : NULL;
    NTSTATUS ret = NtRIMRegisterForInputEx( type, unicode_str_32to64( &name, name32 ), flags, pnp_cb, arg5, event, arg7, arg8, arg9, out_handle32 ? &out_handle : NULL );
    if (out_handle32) *out_handle32 = HandleToULong( out_handle );
    return ret;
}

NTSTATUS WINAPI wow64_NtRIMRemoveInputObserver( UINT *args )
{
    HANDLE observer = get_handle( &args );
    return NtRIMRemoveInputObserver( observer );
}

NTSTATUS WINAPI wow64_NtRIMSetDeadzoneRotation( UINT *args )
{
    ULONG rotation = get_ulong( &args );
    return NtRIMSetDeadzoneRotation( rotation );
}

NTSTATUS WINAPI wow64_NtRIMSetExtendedDeviceProperty( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG prop = get_ulong( &args );
    const void * value = get_ptr( &args );
    return NtRIMSetExtendedDeviceProperty( device, prop, value );
}

NTSTATUS WINAPI wow64_NtRIMSetTestModeStatus( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtRIMSetTestModeStatus( enable );
}

NTSTATUS WINAPI wow64_NtRIMUnregisterForInput( UINT *args )
{
    HANDLE rim = get_handle( &args );
    return NtRIMUnregisterForInput( rim );
}

NTSTATUS WINAPI wow64_NtRIMUpdateInputObserverRegistration( UINT *args )
{
    HANDLE observer = get_handle( &args );
    ULONG flags = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    ULONG arg4 = get_ulong( &args );
    return NtRIMUpdateInputObserverRegistration( observer, flags, arg3, arg4 );
}

NTSTATUS WINAPI wow64_NtSetCursorInputSpace( UINT *args )
{
    ULONG space_id = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtSetCursorInputSpace( space_id, flags );
}

NTSTATUS WINAPI wow64_NtSetPointerDeviceInputSpace( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG space_id = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtSetPointerDeviceInputSpace( device, space_id, flags );
}

NTSTATUS WINAPI wow64_NtSetShellCursorState( UINT *args )
{
    ULONG state = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    return NtSetShellCursorState( state, arg2, arg3 );
}
