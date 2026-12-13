/*
 * Extended NtUser syscalls (Part 2: P - Z)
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

WINE_DEFAULT_DEBUG_CHANNEL(user);

static pthread_mutex_t user_ext2_lock = PTHREAD_MUTEX_INITIALIZER;
static BOOL auto_rotation_enabled = TRUE;
static DWORD auto_rotation_prefs = 0;
static DWORD mousewheel_routing_mode = 0;
static BOOL mouse_in_pointer_enabled = FALSE;
static HWND shell_change_notify_hwnd = NULL;
static HWND bsdr_window = NULL;

static BOOL scale_point_for_window_p2l( HWND hwnd, POINT *pt )
{
    UINT win_dpi, sys_dpi;

    if (!is_window( hwnd ) || !pt)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    win_dpi = NtUserGetDpiForWindow( hwnd );
    sys_dpi = NtUserGetSystemDpiForProcess( NULL );
    if (win_dpi && sys_dpi && win_dpi != sys_dpi)
    {
        pt->x = MulDiv( pt->x, win_dpi, sys_dpi );
        pt->y = MulDiv( pt->y, win_dpi, sys_dpi );
    }
    return TRUE;
}

BOOL WINAPI NtUserPhysicalToLogicalDpiPointForWindow( HWND hwnd, POINT *pt )
{
    TRACE( "(%p, %p)\n", hwnd, pt );
    return scale_point_for_window_p2l( hwnd, pt );
}

BOOL WINAPI NtUserPhysicalToLogicalPoint( HWND hwnd, POINT *pt )
{
    TRACE( "(%p, %p)\n", hwnd, pt );
    return scale_point_for_window_p2l( hwnd, pt );
}

BOOL WINAPI NtUserPlayEventSound( const UNICODE_STRING *sound )
{
    TRACE( "(%p)\n", sound );
    return TRUE;
}

BOOL WINAPI NtUserPostKeyboardInputMessage( HWND hwnd, ULONG msg, ULONG_PTR wparam )
{
    TRACE( "(%p, %#x, %#lx)\n", hwnd, msg, (unsigned long)wparam );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserPostMessage( hwnd, msg, wparam, 0 );
}

NTSTATUS WINAPI NtUserPrepareForLogoff( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserProcessConnect( HANDLE process, void *info, ULONG size )
{
    TRACE( "(%p, %p, %u)\n", process, info, size );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserProcessInkFeedbackCommand( HWND hwnd, ULONG cmd, const void *data )
{
    FIXME( "(%p, %u, %p) stub\n", hwnd, cmd, data );
    return TRUE;
}

BOOL WINAPI NtUserPromoteMouseInPointer( BOOL promote )
{
    TRACE( "(%d)\n", promote );
    mouse_in_pointer_enabled = !!promote;
    return TRUE;
}

BOOL WINAPI NtUserPromotePointer( UINT pointer_id, DWORD msg )
{
    TRACE( "(%u, %#x)\n", pointer_id, msg );
    return TRUE;
}

NTSTATUS WINAPI NtUserQueryActivationObject( HANDLE obj, void *info )
{
    FIXME( "(%p, %p) stub\n", obj, info );
    if (!obj || !info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

HWND WINAPI NtUserQueryBSDRWindow( void )
{
    TRACE( "()\n" );
    return bsdr_window;
}

NTSTATUS WINAPI NtUserQueryInformationThread( HANDLE thread, ULONG info_class, void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", thread, info_class, buf, size );
    if (!buf && size) return STATUS_INVALID_PARAMETER;
    if (buf && size) memset( buf, 0, size );
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI NtUserQuerySendMessage( MSG *msg )
{
    TRACE( "(%p)\n", msg );
    return FALSE;
}

BOOL WINAPI NtUserRaiseLowerShellWindow( HWND hwnd, BOOL raise )
{
    TRACE( "(%p, %d)\n", hwnd, raise );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserSetWindowPos( hwnd, raise ? HWND_TOP : HWND_BOTTOM, 0, 0, 0, 0,
                               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
}

BOOL WINAPI NtUserRealInternalGetMessage( MSG *msg, HWND hwnd, UINT first, UINT last, UINT flags, BOOL ansi )
{
    TRACE( "(%p, %p, %#x, %#x, %#x, %d)\n", msg, hwnd, first, last, flags, ansi );
    return NtUserGetMessage( msg, hwnd, first, last );
}

DWORD WINAPI NtUserRealWaitMessageEx( DWORD flags, UINT timeout )
{
    TRACE( "(%#x, %u)\n", flags, timeout );
    return NtUserMsgWaitForMultipleObjectsEx( 0, NULL, timeout, flags, 0 );
}

BOOL WINAPI NtUserReassociateQueueEventCompletionPacket( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserRedrawFrame( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return NtUserRedrawWindow( hwnd, NULL, 0, RDW_FRAME | RDW_INVALIDATE );
}

BOOL WINAPI NtUserRedrawFrameAndHook( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return NtUserRedrawWindow( hwnd, NULL, 0, RDW_FRAME | RDW_INVALIDATE );
}

BOOL WINAPI NtUserRedrawTitle( HWND hwnd, UINT flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return NtUserRedrawWindow( hwnd, NULL, 0, RDW_FRAME | RDW_INVALIDATE );
}

BOOL WINAPI NtUserRegisterBSDRWindow( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    bsdr_window = hwnd;
    return TRUE;
}

BOOL WINAPI NtUserRegisterCloakedNotification( HWND hwnd, BOOL register_notif )
{
    TRACE( "(%p, %d)\n", hwnd, register_notif );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

NTSTATUS WINAPI NtUserRegisterCoreMessagingEndPoint( HANDLE endpoint, ULONG flags )
{
    TRACE( "(%p, %#x)\n", endpoint, flags );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserRegisterDManipHook( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserRegisterEdgy( HWND hwnd, ULONG flags, BOOL enable )
{
    TRACE( "(%p, %#x, %d)\n", hwnd, flags, enable );
    return TRUE;
}

BOOL WINAPI NtUserRegisterErrorReportingDialog( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return TRUE;
}

BOOL WINAPI NtUserRegisterForCustomDockTargets( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return TRUE;
}

BOOL WINAPI NtUserRegisterForTooltipDismissNotification( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterGhostWindow( HWND hwnd, HWND ghost )
{
    TRACE( "(%p, %p)\n", hwnd, ghost );
    return TRUE;
}

BOOL WINAPI NtUserRegisterLPK( ULONG flags )
{
    TRACE( "(%#x)\n", flags );
    return TRUE;
}

BOOL WINAPI NtUserRegisterLogonProcess( DWORD pid, BOOL register_proc )
{
    TRACE( "(%#x, %d)\n", pid, register_proc );
    return TRUE;
}

BOOL WINAPI NtUserRegisterPointerDeviceNotifications( HWND hwnd, BOOL notify_range )
{
    TRACE( "(%p, %d)\n", hwnd, notify_range );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterPointerInputTarget( HWND hwnd, DWORD pointer_type, ULONG flags, BOOL register_target )
{
    TRACE( "(%p, %u, %#x, %d)\n", hwnd, pointer_type, flags, register_target );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterPrecisionTouchpadWindow( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterServicesProcess( DWORD pid )
{
    TRACE( "(%#x)\n", pid );
    return TRUE;
}

NTSTATUS WINAPI NtUserRegisterSessionPort( HANDLE port )
{
    TRACE( "(%p)\n", port );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserRegisterShellHookWindow( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterShellPTPListener( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    return TRUE;
}

BOOL WINAPI NtUserRegisterSiblingFrostWindow( HWND hwnd, HWND sibling )
{
    TRACE( "(%p, %p)\n", hwnd, sibling );
    return TRUE;
}

BOOL WINAPI NtUserRegisterSystemThread( DWORD flags )
{
    TRACE( "(%#x)\n", flags );
    return TRUE;
}

BOOL WINAPI NtUserRegisterTasklist( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return TRUE;
}

BOOL WINAPI NtUserRegisterTouchHitTestingWindow( HWND hwnd, ULONG value )
{
    TRACE( "(%p, %u)\n", hwnd, value );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterTouchpadCapableWindow( HWND hwnd, BOOL capable )
{
    TRACE( "(%p, %d)\n", hwnd, capable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserRegisterUserApiHook( const UNICODE_STRING *dll_name, const UNICODE_STRING *func_name,
                                       ULONG flags, void *arg4 )
{
    FIXME( "(%p, %p, %#x, %p) stub\n", dll_name, func_name, flags, arg4 );
    return FALSE;
}

BOOL WINAPI NtUserRegisterUserHungAppHandlers( void *handler, HANDLE event )
{
    TRACE( "(%p, %p)\n", handler, event );
    return TRUE;
}

BOOL WINAPI NtUserRegisterWindowArrangementCallout( HWND hwnd, BOOL register_callout )
{
    TRACE( "(%p, %d)\n", hwnd, register_callout );
    return TRUE;
}

BOOL WINAPI NtUserReleaseDwmHitTestWaiters( void )
{
    TRACE( "()\n" );
    return TRUE;
}

NTSTATUS WINAPI NtUserRemoteConnect( void *info, ULONG size, void *out_info )
{
    FIXME( "(%p, %u, %p) stub\n", info, size, out_info );
    return STATUS_NOT_IMPLEMENTED;
}

ULONG WINAPI NtUserRemoteConnectState( void )
{
    TRACE( "()\n" );
    return 0; /* Local console session */
}

NTSTATUS WINAPI NtUserRemoteConsoleShadowStop( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteDisconnect( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteNotify( void *info )
{
    TRACE( "(%p)\n", info );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemotePassthruDisable( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemotePassthruEnable( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteReconnect( void *info )
{
    FIXME( "(%p) stub\n", info );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtUserRemoteRedrawRectangle( INT left, INT top, INT right, INT bottom )
{
    TRACE( "(%d, %d, %d, %d)\n", left, top, right, bottom );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteRedrawScreen( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteShadowCleanup( void *info, ULONG size )
{
    TRACE( "(%p, %u)\n", info, size );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteShadowSetup( void )
{
    FIXME( "() stub\n" );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtUserRemoteShadowStart( void *info, ULONG size )
{
    FIXME( "(%p, %u) stub\n", info, size );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtUserRemoteShadowStop( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteStopScreenUpdates( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserRemoteThinwireStats( void *stats )
{
    TRACE( "(%p)\n", stats );
    if (!stats) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI NtUserRemoveInjectionDevice( HANDLE device )
{
    TRACE( "(%p)\n", device );
    return !!device;
}

BOOL WINAPI NtUserRemoveQueueCompletion( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserReportInertia( ULONG arg1, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, void *arg6 )
{
    TRACE( "(%#x, %#x, %#x, %#x, %#x, %p)\n", arg1, arg2, arg3, arg4, arg5, arg6 );
    return TRUE;
}

BOOL WINAPI NtUserRequestLowLatencyProfile( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    return TRUE;
}

BOOL WINAPI NtUserRequestMoveSizeOperation( HWND hwnd, ULONG op )
{
    TRACE( "(%p, %u)\n", hwnd, op );
    return is_window( hwnd );
}

BOOL WINAPI NtUserResetDblClk( void )
{
    TRACE( "()\n" );
    return TRUE;
}

HDESK WINAPI NtUserResolveDesktopForWOW( UNICODE_STRING *desktop_name )
{
    FIXME( "(%p) stub\n", desktop_name );
    return NULL;
}

BOOL WINAPI NtUserRestoreWindowDpiChanges( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSBGetParms( HWND hwnd, INT bar, void *sb_info, SCROLLINFO *info )
{
    TRACE( "(%p, %d, %p, %p)\n", hwnd, bar, sb_info, info );
    if (!is_window( hwnd ) || !info)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return NtUserGetScrollInfo( hwnd, bar, info );
}

INT WINAPI NtUserScaleSystemMetricForDPIWithoutCache( INT index, UINT dpi )
{
    TRACE( "(%d, %u)\n", index, dpi );
    return NtUserGetSystemMetricsForDpi( index, dpi ? dpi : 96 );
}

BOOL WINAPI NtUserSendEventMessage( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    TRACE( "(%p, %#x, %#lx, %#lx)\n", hwnd, msg, (unsigned long)wparam, (unsigned long)lparam );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserPostMessage( hwnd, msg, wparam, lparam );
}

BOOL WINAPI NtUserSendInteractiveControlHapticsReport( ULONG dev_id, ULONG size, const void *report )
{
    FIXME( "(%u, %u, %p) stub\n", dev_id, size, report );
    return FALSE;
}

BOOL WINAPI NtUserSetActivationFilter( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return TRUE;
}

BOOL WINAPI NtUserSetActiveProcessForMonitor( HWND hwnd, HMONITOR monitor )
{
    TRACE( "(%p, %p)\n", hwnd, monitor );
    return TRUE;
}

BOOL WINAPI NtUserSetAdditionalPowerThrottlingProcess( HANDLE process, ULONG mask, ULONG state )
{
    TRACE( "(%p, %#x, %#x)\n", process, mask, state );
    return TRUE;
}

BOOL WINAPI NtUserSetAppImeLevel( HWND hwnd, DWORD level )
{
    TRACE( "(%p, %u)\n", hwnd, level );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetAutoRotation( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    auto_rotation_enabled = !!enable;
    return TRUE;
}

BOOL WINAPI NtUserSetBridgeWindowChild( HWND bridge, HWND child )
{
    TRACE( "(%p, %p)\n", bridge, child );
    return TRUE;
}

BOOL WINAPI NtUserSetBrokeredForeground( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserSetForegroundWindow( hwnd );
}

BOOL WINAPI NtUserSetCalibrationData( HANDLE device, ULONG count, const void *data, ULONG flags )
{
    FIXME( "(%p, %u, %p, %#x) stub\n", device, count, data, flags );
    return FALSE;
}

BOOL WINAPI NtUserSetCancelRotationDelayHintWindow( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return TRUE;
}

BOOL WINAPI NtUserSetChildWindowNoActivate( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetCoreWindow( HWND hwnd, BOOL is_core )
{
    TRACE( "(%p, %d)\n", hwnd, is_core );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetCoreWindowPartner( HWND hwnd, HWND partner, ULONG flags )
{
    TRACE( "(%p, %p, %#x)\n", hwnd, partner, flags );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetCoveredWindowStates( const void *states, ULONG count, ULONG flags )
{
    TRACE( "(%p, %u, %#x)\n", states, count, flags );
    return TRUE;
}

BOOL WINAPI NtUserSetCursorContents( HCURSOR cursor, const ICONINFO *info )
{
    FIXME( "(%p, %p) stub\n", cursor, info );
    return !!cursor;
}

BOOL WINAPI NtUserSetCursorIconDataEx( HCURSOR cursor, UNICODE_STRING *module,
                                       UNICODE_STRING *res_name, struct cursoricon_desc *desc,
                                       ULONG flags )
{
    TRACE( "(%p, %p, %p, %p, %#x)\n", cursor, module, res_name, desc, flags );
    return NtUserSetCursorIconData( cursor, module, res_name, desc );
}

BOOL WINAPI NtUserSetDesktopColorTransform( const void *transform )
{
    FIXME( "(%p) stub\n", transform );
    return TRUE;
}

BOOL WINAPI NtUserSetDialogControlDpiChangeBehavior( HWND hwnd, ULONG mask, ULONG values )
{
    TRACE( "(%p, %#x, %#x)\n", hwnd, mask, values );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetDialogPointer( HWND hwnd, void *ptr )
{
    TRACE( "(%p, %p)\n", hwnd, ptr );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    NtUserSetDialogInfo( hwnd, ptr );
    return TRUE;
}

BOOL WINAPI NtUserSetDialogSystemMenu( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetDisplayAutoRotationPreferences( DWORD prefs )
{
    TRACE( "(%#x)\n", prefs );
    pthread_mutex_lock( &user_ext2_lock );
    auto_rotation_prefs = prefs;
    pthread_mutex_unlock( &user_ext2_lock );
    return TRUE;
}

BOOL WINAPI NtUserSetDisplayMapping( HANDLE device, HMONITOR monitor )
{
    TRACE( "(%p, %p)\n", device, monitor );
    return TRUE;
}

BOOL WINAPI NtUserSetDoubleClickTime( UINT interval )
{
    TRACE( "(%u)\n", interval );
    return NtUserSystemParametersInfo( SPI_SETDOUBLECLICKTIME, interval, NULL, 0 );
}

BOOL WINAPI NtUserSetDpiForWindow( HWND hwnd, UINT dpi )
{
    TRACE( "(%p, %u)\n", hwnd, dpi );
    if (!is_window( hwnd ) || !dpi)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetFallbackForeground( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    return TRUE;
}

BOOL WINAPI NtUserSetFeatureReportResponse( HANDLE device, ULONG report_id, ULONG response )
{
    TRACE( "(%p, %u, %u)\n", device, report_id, response );
    return TRUE;
}

NTSTATUS WINAPI NtUserSetForegroundRedirectionForActivationObject( HANDLE obj, DWORD pid )
{
    TRACE( "(%p, %#x)\n", obj, pid );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserSetForegroundWindowForApplication( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return NtUserSetForegroundWindow( hwnd );
}

BOOL WINAPI NtUserSetFullscreenMagnifierOffsetsDWMUpdated( ULONG arg1, ULONG arg2, ULONG arg3 )
{
    TRACE( "(%#x, %#x, %#x)\n", arg1, arg2, arg3 );
    return TRUE;
}

BOOL WINAPI NtUserSetGUISystemInformation( ULONG info_class, const void *buf, ULONG size )
{
    FIXME( "(%u, %p, %u) stub\n", info_class, buf, size );
    return FALSE;
}

BOOL WINAPI NtUserSetGestureConfig( HWND hwnd, DWORD reserved, UINT count, const void *config, UINT size )
{
    TRACE( "(%p, %#x, %u, %p, %u)\n", hwnd, reserved, count, config, size );
    if (!is_window( hwnd ) || (count && !config))
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetImeHotKey( DWORD id, UINT modifiers, UINT vkey, HKL hkl, DWORD action )
{
    TRACE( "(%#x, %#x, %#x, %p, %#x)\n", id, modifiers, vkey, hkl, action );
    return TRUE;
}

BOOL WINAPI NtUserSetImeInfoEx( const void *info )
{
    TRACE( "(%p)\n", info );
    return !!info;
}

BOOL WINAPI NtUserSetImeOwnerWindow( HWND ime_hwnd, HWND owner_hwnd )
{
    TRACE( "(%p, %p)\n", ime_hwnd, owner_hwnd );
    return is_window( ime_hwnd );
}

NTSTATUS WINAPI NtUserSetInformationThread( HANDLE thread, ULONG info_class, const void *buf, ULONG size )
{
    TRACE( "(%p, %u, %p, %u)\n", thread, info_class, buf, size );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserSetInputServiceState( ULONG service, BOOL enable )
{
    TRACE( "(%u, %d)\n", service, enable );
    return TRUE;
}

BOOL WINAPI NtUserSetInteractiveControlFocus( ULONG dev_id, ULONG arg2, HWND hwnd )
{
    TRACE( "(%u, %#x, %p)\n", dev_id, arg2, hwnd );
    return TRUE;
}

BOOL WINAPI NtUserSetInteractiveCtrlRotationAngle( ULONG dev_id, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5 )
{
    TRACE( "(%u, %#x, %#x, %#x, %#x)\n", dev_id, arg2, arg3, arg4, arg5 );
    return TRUE;
}

NTSTATUS WINAPI NtUserSetJobUILimits( HANDLE job, ULONG limits )
{
    TRACE( "(%p, %#x)\n", job, limits );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserSetMagnificationDesktopMagnifierOffsetsDWMUpdated( const void *offsets )
{
    TRACE( "(%p)\n", offsets );
    return TRUE;
}

BOOL WINAPI NtUserSetManipulationInputTarget( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6 )
{
    TRACE( "(%p, %#x, %#x, %#x, %#x, %#x)\n", hwnd, arg2, arg3, arg4, arg5, arg6 );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetMaxTouchpadSensitivity( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return TRUE;
}

BOOL WINAPI NtUserSetMenuFlagRtoL( HMENU menu )
{
    TRACE( "(%p)\n", menu );
    return !!menu;
}

BOOL WINAPI NtUserSetModernAppWindow( HWND hwnd, HWND modern_hwnd )
{
    TRACE( "(%p, %p)\n", hwnd, modern_hwnd );
    return TRUE;
}

BOOL WINAPI NtUserSetMonitorWorkArea( HMONITOR monitor, const RECT *rect )
{
    TRACE( "(%p, %p)\n", monitor, rect );
    if (!monitor || !rect)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSetMouseInputRateLimitingTimer( ULONG interval )
{
    TRACE( "(%u)\n", interval );
    return TRUE;
}

BOOL WINAPI NtUserSetMsgBox( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return TRUE;
}

BOOL WINAPI NtUserSetPrecisionTouchPadConfiguration( const void *config )
{
    TRACE( "(%p)\n", config );
    return !!config;
}

BOOL WINAPI NtUserSetProcessInteractionFlags( DWORD pid, ULONG mask, ULONG flags )
{
    TRACE( "(%#x, %#x, %#x)\n", pid, mask, flags );
    return TRUE;
}

BOOL WINAPI NtUserSetProcessLaunchForegroundPolicy( DWORD pid, ULONG policy )
{
    TRACE( "(%#x, %#x)\n", pid, policy );
    return TRUE;
}

BOOL WINAPI NtUserSetProcessMousewheelRoutingMode( DWORD mode )
{
    TRACE( "(%u)\n", mode );
    mousewheel_routing_mode = mode;
    return TRUE;
}

BOOL WINAPI NtUserSetProcessRestrictionExemption( BOOL exempt )
{
    TRACE( "(%d)\n", exempt );
    return TRUE;
}

BOOL WINAPI NtUserSetProcessUIAccessZorder( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserSetProp2( HWND hwnd, ATOM atom, HANDLE data )
{
    TRACE( "(%p, %#x, %p)\n", hwnd, atom, data );
    return NtUserSetProp( hwnd, ULongToPtr( atom ), data );
}

BOOL WINAPI NtUserSetSensorPresence( BOOL present )
{
    TRACE( "(%d)\n", present );
    return TRUE;
}

BOOL WINAPI NtUserSetSharedWindowData( HWND hwnd, ULONG index, const void *data )
{
    TRACE( "(%p, %u, %p)\n", hwnd, index, data );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetShellChangeNotifyHWND( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    shell_change_notify_hwnd = hwnd;
    return TRUE;
}

BOOL WINAPI NtUserSetShellSpecialWindow( HWND hwnd, ULONG type )
{
    TRACE( "(%p, %u)\n", hwnd, type );
    return TRUE;
}

BOOL WINAPI NtUserSetSysMenu( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetSystemContentRects( ULONG count, const RECT *rects )
{
    TRACE( "(%u, %p)\n", count, rects );
    return TRUE;
}

BOOL WINAPI NtUserSetSystemCursor( HCURSOR cursor, DWORD id )
{
    FIXME( "(%p, %u) stub\n", cursor, id );
    return !!cursor;
}

BOOL WINAPI NtUserSetTSFEventState( ULONG state )
{
    TRACE( "(%#x)\n", state );
    return TRUE;
}

BOOL WINAPI NtUserSetTargetForResourceBrokering( HWND hwnd, DWORD pid )
{
    TRACE( "(%p, %#x)\n", hwnd, pid );
    return TRUE;
}

BOOL WINAPI NtUserSetThreadLayoutHandles( HKL hkl, HANDLE layout )
{
    TRACE( "(%p, %p)\n", hkl, layout );
    return TRUE;
}

BOOL WINAPI NtUserSetThreadQueueMergeSetting( DWORD tid, ULONG flags )
{
    TRACE( "(%#x, %#x)\n", tid, flags );
    return TRUE;
}

DWORD WINAPI NtUserSetThreadState( DWORD state, DWORD mask )
{
    TRACE( "(%#x, %#x)\n", state, mask );
    return 0;
}

NTSTATUS WINAPI NtUserSetUserObjectCapability( HANDLE obj, ULONG cap, const void *data, ULONG size )
{
    TRACE( "(%p, %u, %p, %u)\n", obj, cap, data, size );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserSetVisible( HWND hwnd, BOOL visible )
{
    TRACE( "(%p, %d)\n", hwnd, visible );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserShowWindow( hwnd, visible ? SW_SHOW : SW_HIDE );
}

BOOL WINAPI NtUserSetWaitForQueueAttach( BOOL wait )
{
    TRACE( "(%d)\n", wait );
    return TRUE;
}

BOOL WINAPI NtUserSetWatermarkStrings( const void *strings )
{
    TRACE( "(%p)\n", strings );
    return TRUE;
}

BOOL WINAPI NtUserSetWindowArrangement( HWND hwnd, ULONG flags, const RECT *rect, ULONG arg4 )
{
    TRACE( "(%p, %#x, %p, %#x)\n", hwnd, flags, rect, arg4 );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetWindowDisplayAffinity( HWND hwnd, DWORD affinity )
{
    static const WCHAR propW[] = { '_','_','w','i','n','e','_','d','i','s','p','l','a','y','_','a','f','f','i','n','i','t','y',0 };

    TRACE( "(%p, %#x)\n", hwnd, affinity );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserSetProp( hwnd, propW, ULongToHandle( affinity ) );
}

BOOL WINAPI NtUserSetWindowGroup( HWND hwnd, ULONG group_id )
{
    TRACE( "(%p, %u)\n", hwnd, group_id );
    return is_window( hwnd );
}

NTSTATUS WINAPI NtUserSetWindowMessageCapability( HWND hwnd, ULONG cap, const void *data, ULONG size )
{
    TRACE( "(%p, %u, %p, %u)\n", hwnd, cap, data, size );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserSetWindowShowState( HWND hwnd, ULONG state, ULONG flags, ULONG arg4 )
{
    TRACE( "(%p, %u, %#x, %#x)\n", hwnd, state, flags, arg4 );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetWindowState( HWND hwnd, ULONG state )
{
    TRACE( "(%p, %#x)\n", hwnd, state );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSetWindowStationUser( HWINSTA winsta, const LUID *luid, const void *sid, ULONG sid_len )
{
    TRACE( "(%p, %p, %p, %u)\n", winsta, luid, sid, sid_len );
    return TRUE;
}

HHOOK WINAPI NtUserSetWindowsHookAW( INT id, HOOKPROC proc, BOOL ansi )
{
    TRACE( "(%d, %p, %d)\n", id, proc, ansi );
    return NtUserSetWindowsHookEx( NULL, NULL, GetCurrentThreadId(), id, proc, ansi );
}

BOOL WINAPI NtUserShellForegroundBoostProcess( HANDLE process, ULONG flags )
{
    TRACE( "(%p, %#x)\n", process, flags );
    return TRUE;
}

BOOL WINAPI NtUserShellHandwritingDelegateInput( HWND hwnd, ULONG arg2, void *arg3 )
{
    FIXME( "(%p, %#x, %p) stub\n", hwnd, arg2, arg3 );
    return FALSE;
}

BOOL WINAPI NtUserShellHandwritingHandleDelegatedInput( HWND hwnd, void *arg2 )
{
    FIXME( "(%p, %p) stub\n", hwnd, arg2 );
    return FALSE;
}

BOOL WINAPI NtUserShellHandwritingUndelegateInput( HWND hwnd, ULONG arg2 )
{
    TRACE( "(%p, %#x)\n", hwnd, arg2 );
    return TRUE;
}

BOOL WINAPI NtUserShellMigrateWindow( HWND hwnd, HMONITOR monitor, ULONG flags )
{
    TRACE( "(%p, %p, %#x)\n", hwnd, monitor, flags );
    return is_window( hwnd );
}

BOOL WINAPI NtUserShellRegisterHotKey( HWND hwnd, INT id, UINT modifiers, UINT vkey, ULONG flags )
{
    TRACE( "(%p, %d, %#x, %#x, %#x)\n", hwnd, id, modifiers, vkey, flags );
    return NtUserRegisterHotKey( hwnd, id, modifiers, vkey );
}

BOOL WINAPI NtUserShellSetWindowPos( HWND hwnd, HWND after, INT x, INT y, INT cx, INT cy )
{
    TRACE( "(%p, %p, %d, %d, %d, %d)\n", hwnd, after, x, y, cx, cy );
    return NtUserSetWindowPos( hwnd, after, x, y, cx, cy, 0 );
}

BOOL WINAPI NtUserShowStartGlass( ULONG flags )
{
    TRACE( "(%#x)\n", flags );
    return TRUE;
}

BOOL WINAPI NtUserShutdownBlockReasonCreate( HWND hwnd, const WCHAR *reason, DWORD len )
{
    TRACE( "(%p, %p, %u)\n", hwnd, reason, len );
    if (!is_window( hwnd ) || !reason)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserShutdownReasonDestroy( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserSignalRedirectionStartComplete( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserSlicerControl( HWND hwnd, ULONG cmd, void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, cmd, buf, size );
    return FALSE;
}

BOOL WINAPI NtUserStopAndEndInertia( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return TRUE;
}

BOOL WINAPI NtUserSuppressWindowActions( HWND hwnd, ULONG actions )
{
    TRACE( "(%p, %#x)\n", hwnd, actions );
    return is_window( hwnd );
}

BOOL WINAPI NtUserSwapMouseButton( BOOL swap )
{
    BOOL prev = !!NtUserGetSystemMetricsForDpi( SM_SWAPBUTTON, 96 );

    TRACE( "(%d)\n", swap );
    NtUserSystemParametersInfo( SPI_SETMOUSEBUTTONSWAP, !!swap, NULL, 0 );
    return prev;
}

BOOL WINAPI NtUserSwitchToThisWindow( HWND hwnd, BOOL alt_tab )
{
    TRACE( "(%p, %d)\n", hwnd, alt_tab );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    if (NtUserGetWindowLongW( hwnd, GWL_STYLE ) & WS_MINIMIZE)
        NtUserShowWindow( hwnd, SW_RESTORE );
    return NtUserSetForegroundWindow( hwnd );
}

NTSTATUS WINAPI NtUserTestForInteractiveUser( const LUID *luid )
{
    TRACE( "(%p)\n", luid );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserThreadMessageQueueAttached( DWORD tid )
{
    TRACE( "(%#x)\n", tid );
    return FALSE;
}

BOOL WINAPI NtUserTraceLoggingSendMixedModeTelemetry( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserTransformPoint( POINT *pt, const void *src_ctx, const void *dst_ctx, const void *extra )
{
    TRACE( "(%p, %p, %p, %p)\n", pt, src_ctx, dst_ctx, extra );
    if (!pt)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserTransformRect( RECT *rect, const void *src_ctx, const void *dst_ctx, const void *extra )
{
    TRACE( "(%p, %p, %p, %p)\n", rect, src_ctx, dst_ctx, extra );
    if (!rect)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserUndelegateInput( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return is_window( hwnd );
}

BOOL WINAPI NtUserUnloadKeyboardLayout( HKL hkl )
{
    TRACE( "(%p)\n", hkl );
    return !!hkl;
}

NTSTATUS WINAPI NtUserUnregisterSessionPort( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserUnregisterUserApiHook( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserUpdateClientRect( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserRedrawWindow( hwnd, NULL, 0, RDW_INVALIDATE );
}

BOOL WINAPI NtUserUpdateDefaultDesktopThumbnail( HWND hwnd, const RECT *dst, const RECT *src, ULONG flags, ULONG arg5 )
{
    TRACE( "(%p, %p, %p, %#x, %#x)\n", hwnd, dst, src, flags, arg5 );
    return TRUE;
}

BOOL WINAPI NtUserUpdateInstance( HANDLE inst, ULONG *mon_flags, DWORD cmd )
{
    TRACE( "(%p, %p, %#x)\n", inst, mon_flags, cmd );
    return TRUE;
}

BOOL WINAPI NtUserUpdatePerUserImmEnabling( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserUpdatePerUserSystemParameters( DWORD flags )
{
    TRACE( "(%#x)\n", flags );
    return TRUE;
}

BOOL WINAPI NtUserUpdateWindowInputSinkHints( HWND hwnd, ULONG hints )
{
    TRACE( "(%p, %#x)\n", hwnd, hints );
    return is_window( hwnd );
}

BOOL WINAPI NtUserUpdateWindowTrackingInfo( HWND hwnd, const void *info, ULONG flags )
{
    TRACE( "(%p, %p, %#x)\n", hwnd, info, flags );
    return is_window( hwnd );
}

BOOL WINAPI NtUserUpdateWindows( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return NtUserRedrawWindow( hwnd, NULL, 0, RDW_UPDATENOW | RDW_ALLCHILDREN );
}

BOOL WINAPI NtUserUserHandleGrantAccess( HANDLE handle, HANDLE job, BOOL grant )
{
    TRACE( "(%p, %p, %d)\n", handle, job, grant );
    if (!handle)
    {
        RtlSetLastWin32Error( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    return TRUE;
}

NTSTATUS WINAPI NtUserUserPowerCalloutWorker( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserValidateHandleSecure( HANDLE handle )
{
    TRACE( "(%p)\n", handle );
    return !!handle;
}

BOOL WINAPI NtUserValidateTimerCallback( LPARAM lparam )
{
    TRACE( "(%#lx)\n", (unsigned long)lparam );
    return !!lparam;
}

BOOL WINAPI NtUserWOWCleanup( HANDLE arg1, ULONG arg2 )
{
    TRACE( "(%p, %#x)\n", arg1, arg2 );
    return TRUE;
}

BOOL WINAPI NtUserWOWModuleUnload( HANDLE module )
{
    TRACE( "(%p)\n", module );
    return TRUE;
}

DWORD WINAPI NtUserWaitAvailableMessageEx( DWORD flags, UINT timeout )
{
    TRACE( "(%#x, %u)\n", flags, timeout );
    return NtUserMsgWaitForMultipleObjectsEx( 0, NULL, timeout, flags, 0 );
}

DWORD WINAPI NtUserWaitForMsgAndEvent( HANDLE event )
{
    TRACE( "(%p)\n", event );
    return NtUserMsgWaitForMultipleObjectsEx( event ? 1 : 0, event ? &event : NULL, INFINITE, QS_ALLINPUT, 0 );
}

BOOL WINAPI NtUserWaitForRedirectionStartComplete( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserWakeRITForShutdown( void )
{
    TRACE( "()\n" );
    return TRUE;
}

HWND WINAPI NtUserWindowFromPhysicalPoint( LONG x, LONG y )
{
    TRACE( "(%d, %d)\n", x, y );
    return NtUserWindowFromPoint( x, y );
}

BOOL WINAPI NtUserYieldTask( void )
{
    TRACE( "()\n" );
    NtYieldExecution();
    return TRUE;
}

BOOL WINAPI NtUserZapActiveAndFocus( void )
{
    TRACE( "()\n" );
    return TRUE;
}
