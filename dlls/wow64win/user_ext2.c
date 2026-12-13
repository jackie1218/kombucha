/*
 * WoW64 thunks for user_ext2 win32u syscalls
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

NTSTATUS WINAPI wow64_NtUserPhysicalToLogicalDpiPointForWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    POINT * pt = get_ptr( &args );
    return NtUserPhysicalToLogicalDpiPointForWindow( hwnd, pt );
}

NTSTATUS WINAPI wow64_NtUserPhysicalToLogicalPoint( UINT *args )
{
    HWND hwnd = get_handle( &args );
    POINT * pt = get_ptr( &args );
    return NtUserPhysicalToLogicalPoint( hwnd, pt );
}

NTSTATUS WINAPI wow64_NtUserPlayEventSound( UINT *args )
{
    const UNICODE_STRING32 *sound32 = get_ptr( &args );
    UNICODE_STRING sound;
    return NtUserPlayEventSound( unicode_str_32to64( &sound, sound32 ) );
}

NTSTATUS WINAPI wow64_NtUserPostKeyboardInputMessage( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG msg = get_ulong( &args );
    ULONG_PTR wparam = get_ulong( &args );
    return NtUserPostKeyboardInputMessage( hwnd, msg, wparam );
}

NTSTATUS WINAPI wow64_NtUserPrepareForLogoff( UINT *args )
{
    return NtUserPrepareForLogoff();
}

NTSTATUS WINAPI wow64_NtUserProcessConnect( UINT *args )
{
    HANDLE process = get_handle( &args );
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserProcessConnect( process, info, size );
}

NTSTATUS WINAPI wow64_NtUserProcessInkFeedbackCommand( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG cmd = get_ulong( &args );
    const void * data = get_ptr( &args );
    return NtUserProcessInkFeedbackCommand( hwnd, cmd, data );
}

NTSTATUS WINAPI wow64_NtUserPromoteMouseInPointer( UINT *args )
{
    BOOL promote = get_ulong( &args );
    return NtUserPromoteMouseInPointer( promote );
}

NTSTATUS WINAPI wow64_NtUserPromotePointer( UINT *args )
{
    UINT pointer_id = get_ulong( &args );
    DWORD msg = get_ulong( &args );
    return NtUserPromotePointer( pointer_id, msg );
}

NTSTATUS WINAPI wow64_NtUserQueryActivationObject( UINT *args )
{
    HANDLE obj = get_handle( &args );
    void * info = get_ptr( &args );
    return NtUserQueryActivationObject( obj, info );
}

NTSTATUS WINAPI wow64_NtUserQueryBSDRWindow( UINT *args )
{
    return HandleToUlong( NtUserQueryBSDRWindow() );
}

NTSTATUS WINAPI wow64_NtUserQueryInformationThread( UINT *args )
{
    HANDLE thread = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserQueryInformationThread( thread, info_class, buf, size );
}

NTSTATUS WINAPI wow64_NtUserQuerySendMessage( UINT *args )
{
    MSG * msg = get_ptr( &args );
    return NtUserQuerySendMessage( msg );
}

NTSTATUS WINAPI wow64_NtUserRaiseLowerShellWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL raise = get_ulong( &args );
    return NtUserRaiseLowerShellWindow( hwnd, raise );
}

NTSTATUS WINAPI wow64_NtUserRealInternalGetMessage( UINT *args )
{
    MSG * msg = get_ptr( &args );
    HWND hwnd = get_handle( &args );
    UINT first = get_ulong( &args );
    UINT last = get_ulong( &args );
    UINT flags = get_ulong( &args );
    BOOL ansi = get_ulong( &args );
    return NtUserRealInternalGetMessage( msg, hwnd, first, last, flags, ansi );
}

NTSTATUS WINAPI wow64_NtUserRealWaitMessageEx( UINT *args )
{
    DWORD flags = get_ulong( &args );
    UINT timeout = get_ulong( &args );
    return NtUserRealWaitMessageEx( flags, timeout );
}

NTSTATUS WINAPI wow64_NtUserReassociateQueueEventCompletionPacket( UINT *args )
{
    return NtUserReassociateQueueEventCompletionPacket();
}

NTSTATUS WINAPI wow64_NtUserRedrawFrame( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRedrawFrame( hwnd );
}

NTSTATUS WINAPI wow64_NtUserRedrawFrameAndHook( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRedrawFrameAndHook( hwnd );
}

NTSTATUS WINAPI wow64_NtUserRedrawTitle( UINT *args )
{
    HWND hwnd = get_handle( &args );
    UINT flags = get_ulong( &args );
    return NtUserRedrawTitle( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterBSDRWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserRegisterBSDRWindow( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterCloakedNotification( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL register_notif = get_ulong( &args );
    return NtUserRegisterCloakedNotification( hwnd, register_notif );
}

NTSTATUS WINAPI wow64_NtUserRegisterCoreMessagingEndPoint( UINT *args )
{
    HANDLE endpoint = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserRegisterCoreMessagingEndPoint( endpoint, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterDManipHook( UINT *args )
{
    return NtUserRegisterDManipHook();
}

NTSTATUS WINAPI wow64_NtUserRegisterEdgy( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserRegisterEdgy( hwnd, flags, enable );
}

NTSTATUS WINAPI wow64_NtUserRegisterErrorReportingDialog( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserRegisterErrorReportingDialog( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterForCustomDockTargets( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRegisterForCustomDockTargets( hwnd );
}

NTSTATUS WINAPI wow64_NtUserRegisterForTooltipDismissNotification( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserRegisterForTooltipDismissNotification( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterGhostWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND ghost = get_handle( &args );
    return NtUserRegisterGhostWindow( hwnd, ghost );
}

NTSTATUS WINAPI wow64_NtUserRegisterLPK( UINT *args )
{
    ULONG flags = get_ulong( &args );
    return NtUserRegisterLPK( flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterLogonProcess( UINT *args )
{
    DWORD pid = get_ulong( &args );
    BOOL register_proc = get_ulong( &args );
    return NtUserRegisterLogonProcess( pid, register_proc );
}

NTSTATUS WINAPI wow64_NtUserRegisterPointerDeviceNotifications( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL notify_range = get_ulong( &args );
    return NtUserRegisterPointerDeviceNotifications( hwnd, notify_range );
}

NTSTATUS WINAPI wow64_NtUserRegisterPointerInputTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD pointer_type = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    BOOL register_target = get_ulong( &args );
    return NtUserRegisterPointerInputTarget( hwnd, pointer_type, flags, register_target );
}

NTSTATUS WINAPI wow64_NtUserRegisterPrecisionTouchpadWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserRegisterPrecisionTouchpadWindow( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterServicesProcess( UINT *args )
{
    DWORD pid = get_ulong( &args );
    return NtUserRegisterServicesProcess( pid );
}

NTSTATUS WINAPI wow64_NtUserRegisterSessionPort( UINT *args )
{
    HANDLE port = get_handle( &args );
    return NtUserRegisterSessionPort( port );
}

NTSTATUS WINAPI wow64_NtUserRegisterShellHookWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRegisterShellHookWindow( hwnd );
}

NTSTATUS WINAPI wow64_NtUserRegisterShellPTPListener( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserRegisterShellPTPListener( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserRegisterSiblingFrostWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND sibling = get_handle( &args );
    return NtUserRegisterSiblingFrostWindow( hwnd, sibling );
}

NTSTATUS WINAPI wow64_NtUserRegisterSystemThread( UINT *args )
{
    DWORD flags = get_ulong( &args );
    return NtUserRegisterSystemThread( flags );
}

NTSTATUS WINAPI wow64_NtUserRegisterTasklist( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRegisterTasklist( hwnd );
}

NTSTATUS WINAPI wow64_NtUserRegisterTouchHitTestingWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG value = get_ulong( &args );
    return NtUserRegisterTouchHitTestingWindow( hwnd, value );
}

NTSTATUS WINAPI wow64_NtUserRegisterTouchpadCapableWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL capable = get_ulong( &args );
    return NtUserRegisterTouchpadCapableWindow( hwnd, capable );
}

NTSTATUS WINAPI wow64_NtUserRegisterUserApiHook( UINT *args )
{
    const UNICODE_STRING32 *dll_name32 = get_ptr( &args );
    UNICODE_STRING dll_name;
    const UNICODE_STRING32 *func_name32 = get_ptr( &args );
    UNICODE_STRING func_name;
    ULONG flags = get_ulong( &args );
    void * arg4 = get_ptr( &args );
    return NtUserRegisterUserApiHook( unicode_str_32to64( &dll_name, dll_name32 ), unicode_str_32to64( &func_name, func_name32 ), flags, arg4 );
}

NTSTATUS WINAPI wow64_NtUserRegisterUserHungAppHandlers( UINT *args )
{
    void * handler = get_ptr( &args );
    HANDLE event = get_handle( &args );
    return NtUserRegisterUserHungAppHandlers( handler, event );
}

NTSTATUS WINAPI wow64_NtUserRegisterWindowArrangementCallout( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL register_callout = get_ulong( &args );
    return NtUserRegisterWindowArrangementCallout( hwnd, register_callout );
}

NTSTATUS WINAPI wow64_NtUserReleaseDwmHitTestWaiters( UINT *args )
{
    return NtUserReleaseDwmHitTestWaiters();
}

NTSTATUS WINAPI wow64_NtUserRemoteConnect( UINT *args )
{
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    void * out_info = get_ptr( &args );
    return NtUserRemoteConnect( info, size, out_info );
}

NTSTATUS WINAPI wow64_NtUserRemoteConnectState( UINT *args )
{
    return NtUserRemoteConnectState();
}

NTSTATUS WINAPI wow64_NtUserRemoteConsoleShadowStop( UINT *args )
{
    return NtUserRemoteConsoleShadowStop();
}

NTSTATUS WINAPI wow64_NtUserRemoteDisconnect( UINT *args )
{
    return NtUserRemoteDisconnect();
}

NTSTATUS WINAPI wow64_NtUserRemoteNotify( UINT *args )
{
    void * info = get_ptr( &args );
    return NtUserRemoteNotify( info );
}

NTSTATUS WINAPI wow64_NtUserRemotePassthruDisable( UINT *args )
{
    return NtUserRemotePassthruDisable();
}

NTSTATUS WINAPI wow64_NtUserRemotePassthruEnable( UINT *args )
{
    return NtUserRemotePassthruEnable();
}

NTSTATUS WINAPI wow64_NtUserRemoteReconnect( UINT *args )
{
    void * info = get_ptr( &args );
    return NtUserRemoteReconnect( info );
}

NTSTATUS WINAPI wow64_NtUserRemoteRedrawRectangle( UINT *args )
{
    INT left = get_ulong( &args );
    INT top = get_ulong( &args );
    INT right = get_ulong( &args );
    INT bottom = get_ulong( &args );
    return NtUserRemoteRedrawRectangle( left, top, right, bottom );
}

NTSTATUS WINAPI wow64_NtUserRemoteRedrawScreen( UINT *args )
{
    return NtUserRemoteRedrawScreen();
}

NTSTATUS WINAPI wow64_NtUserRemoteShadowCleanup( UINT *args )
{
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserRemoteShadowCleanup( info, size );
}

NTSTATUS WINAPI wow64_NtUserRemoteShadowSetup( UINT *args )
{
    return NtUserRemoteShadowSetup();
}

NTSTATUS WINAPI wow64_NtUserRemoteShadowStart( UINT *args )
{
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserRemoteShadowStart( info, size );
}

NTSTATUS WINAPI wow64_NtUserRemoteShadowStop( UINT *args )
{
    return NtUserRemoteShadowStop();
}

NTSTATUS WINAPI wow64_NtUserRemoteStopScreenUpdates( UINT *args )
{
    return NtUserRemoteStopScreenUpdates();
}

NTSTATUS WINAPI wow64_NtUserRemoteThinwireStats( UINT *args )
{
    void * stats = get_ptr( &args );
    return NtUserRemoteThinwireStats( stats );
}

NTSTATUS WINAPI wow64_NtUserRemoveInjectionDevice( UINT *args )
{
    HANDLE device = get_handle( &args );
    return NtUserRemoveInjectionDevice( device );
}

NTSTATUS WINAPI wow64_NtUserRemoveQueueCompletion( UINT *args )
{
    return NtUserRemoveQueueCompletion();
}

NTSTATUS WINAPI wow64_NtUserReportInertia( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    void * arg6 = get_ptr( &args );
    return NtUserReportInertia( arg1, arg2, arg3, arg4, arg5, arg6 );
}

NTSTATUS WINAPI wow64_NtUserRequestLowLatencyProfile( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserRequestLowLatencyProfile( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserRequestMoveSizeOperation( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG op = get_ulong( &args );
    return NtUserRequestMoveSizeOperation( hwnd, op );
}

NTSTATUS WINAPI wow64_NtUserResetDblClk( UINT *args )
{
    return NtUserResetDblClk();
}

NTSTATUS WINAPI wow64_NtUserResolveDesktopForWOW( UINT *args )
{
    UNICODE_STRING32 *desktop_name32 = get_ptr( &args );
    UNICODE_STRING desktop_name;
    HDESK ret = NtUserResolveDesktopForWOW( unicode_str_32to64( &desktop_name, desktop_name32 ) );
    if (desktop_name32) desktop_name32->Length = desktop_name.Length;
    return HandleToUlong( ret );
}

NTSTATUS WINAPI wow64_NtUserRestoreWindowDpiChanges( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserRestoreWindowDpiChanges( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSBGetParms( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT bar = get_ulong( &args );
    void * sb_info = get_ptr( &args );
    SCROLLINFO * info = get_ptr( &args );
    return NtUserSBGetParms( hwnd, bar, sb_info, info );
}

NTSTATUS WINAPI wow64_NtUserScaleSystemMetricForDPIWithoutCache( UINT *args )
{
    INT index = get_ulong( &args );
    UINT dpi = get_ulong( &args );
    return NtUserScaleSystemMetricForDPIWithoutCache( index, dpi );
}

NTSTATUS WINAPI wow64_NtUserSendEventMessage( UINT *args )
{
    HWND hwnd = get_handle( &args );
    UINT msg = get_ulong( &args );
    WPARAM wparam = get_ulong( &args );
    LPARAM lparam = get_ulong( &args );
    return NtUserSendEventMessage( hwnd, msg, wparam, lparam );
}

NTSTATUS WINAPI wow64_NtUserSendInteractiveControlHapticsReport( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG size = get_ulong( &args );
    const void * report = get_ptr( &args );
    return NtUserSendInteractiveControlHapticsReport( dev_id, size, report );
}

NTSTATUS WINAPI wow64_NtUserSetActivationFilter( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetActivationFilter( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserSetActiveProcessForMonitor( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HMONITOR monitor = get_handle( &args );
    return NtUserSetActiveProcessForMonitor( hwnd, monitor );
}

NTSTATUS WINAPI wow64_NtUserSetAdditionalPowerThrottlingProcess( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG mask = get_ulong( &args );
    ULONG state = get_ulong( &args );
    return NtUserSetAdditionalPowerThrottlingProcess( process, mask, state );
}

NTSTATUS WINAPI wow64_NtUserSetAppImeLevel( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD level = get_ulong( &args );
    return NtUserSetAppImeLevel( hwnd, level );
}

NTSTATUS WINAPI wow64_NtUserSetAutoRotation( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserSetAutoRotation( enable );
}

NTSTATUS WINAPI wow64_NtUserSetBridgeWindowChild( UINT *args )
{
    HWND bridge = get_handle( &args );
    HWND child = get_handle( &args );
    return NtUserSetBridgeWindowChild( bridge, child );
}

NTSTATUS WINAPI wow64_NtUserSetBrokeredForeground( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetBrokeredForeground( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetCalibrationData( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG count = get_ulong( &args );
    const void * data = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetCalibrationData( device, count, data, flags );
}

NTSTATUS WINAPI wow64_NtUserSetCancelRotationDelayHintWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetCancelRotationDelayHintWindow( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetChildWindowNoActivate( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetChildWindowNoActivate( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetCoreWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL is_core = get_ulong( &args );
    return NtUserSetCoreWindow( hwnd, is_core );
}

NTSTATUS WINAPI wow64_NtUserSetCoreWindowPartner( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND partner = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetCoreWindowPartner( hwnd, partner, flags );
}

NTSTATUS WINAPI wow64_NtUserSetCoveredWindowStates( UINT *args )
{
    const void * states = get_ptr( &args );
    ULONG count = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetCoveredWindowStates( states, count, flags );
}

NTSTATUS WINAPI wow64_NtUserSetCursorContents( UINT *args )
{
    HCURSOR cursor = get_handle( &args );
    const ICONINFO * info = get_ptr( &args );
    return NtUserSetCursorContents( cursor, info );
}

NTSTATUS WINAPI wow64_NtUserSetCursorIconDataEx( UINT *args )
{
    HCURSOR cursor = get_handle( &args );
    UNICODE_STRING32 *module32 = get_ptr( &args );
    UNICODE_STRING module;
    UNICODE_STRING32 *res_name32 = get_ptr( &args );
    UNICODE_STRING res_name;
    struct cursoricon_desc * desc = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    BOOL ret = NtUserSetCursorIconDataEx( cursor, unicode_str_32to64( &module, module32 ), unicode_str_32to64( &res_name, res_name32 ), desc, flags );
    if (module32) module32->Length = module.Length;
    if (res_name32) res_name32->Length = res_name.Length;
    return ret;
}

NTSTATUS WINAPI wow64_NtUserSetDesktopColorTransform( UINT *args )
{
    const void * transform = get_ptr( &args );
    return NtUserSetDesktopColorTransform( transform );
}

NTSTATUS WINAPI wow64_NtUserSetDialogControlDpiChangeBehavior( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG mask = get_ulong( &args );
    ULONG values = get_ulong( &args );
    return NtUserSetDialogControlDpiChangeBehavior( hwnd, mask, values );
}

NTSTATUS WINAPI wow64_NtUserSetDialogPointer( UINT *args )
{
    HWND hwnd = get_handle( &args );
    void * ptr = get_ptr( &args );
    return NtUserSetDialogPointer( hwnd, ptr );
}

NTSTATUS WINAPI wow64_NtUserSetDialogSystemMenu( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetDialogSystemMenu( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetDisplayAutoRotationPreferences( UINT *args )
{
    DWORD prefs = get_ulong( &args );
    return NtUserSetDisplayAutoRotationPreferences( prefs );
}

NTSTATUS WINAPI wow64_NtUserSetDisplayMapping( UINT *args )
{
    HANDLE device = get_handle( &args );
    HMONITOR monitor = get_handle( &args );
    return NtUserSetDisplayMapping( device, monitor );
}

NTSTATUS WINAPI wow64_NtUserSetDoubleClickTime( UINT *args )
{
    UINT interval = get_ulong( &args );
    return NtUserSetDoubleClickTime( interval );
}

NTSTATUS WINAPI wow64_NtUserSetDpiForWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    UINT dpi = get_ulong( &args );
    return NtUserSetDpiForWindow( hwnd, dpi );
}

NTSTATUS WINAPI wow64_NtUserSetFallbackForeground( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserSetFallbackForeground( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserSetFeatureReportResponse( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG report_id = get_ulong( &args );
    ULONG response = get_ulong( &args );
    return NtUserSetFeatureReportResponse( device, report_id, response );
}

NTSTATUS WINAPI wow64_NtUserSetForegroundRedirectionForActivationObject( UINT *args )
{
    HANDLE obj = get_handle( &args );
    DWORD pid = get_ulong( &args );
    return NtUserSetForegroundRedirectionForActivationObject( obj, pid );
}

NTSTATUS WINAPI wow64_NtUserSetForegroundWindowForApplication( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetForegroundWindowForApplication( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetFullscreenMagnifierOffsetsDWMUpdated( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    return NtUserSetFullscreenMagnifierOffsetsDWMUpdated( arg1, arg2, arg3 );
}

NTSTATUS WINAPI wow64_NtUserSetGUISystemInformation( UINT *args )
{
    ULONG info_class = get_ulong( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserSetGUISystemInformation( info_class, buf, size );
}

NTSTATUS WINAPI wow64_NtUserSetGestureConfig( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD reserved = get_ulong( &args );
    UINT count = get_ulong( &args );
    const void * config = get_ptr( &args );
    UINT size = get_ulong( &args );
    return NtUserSetGestureConfig( hwnd, reserved, count, config, size );
}

NTSTATUS WINAPI wow64_NtUserSetImeHotKey( UINT *args )
{
    DWORD id = get_ulong( &args );
    UINT modifiers = get_ulong( &args );
    UINT vkey = get_ulong( &args );
    HKL hkl = get_handle( &args );
    DWORD action = get_ulong( &args );
    return NtUserSetImeHotKey( id, modifiers, vkey, hkl, action );
}

NTSTATUS WINAPI wow64_NtUserSetImeInfoEx( UINT *args )
{
    const void * info = get_ptr( &args );
    return NtUserSetImeInfoEx( info );
}

NTSTATUS WINAPI wow64_NtUserSetImeOwnerWindow( UINT *args )
{
    HWND ime_hwnd = get_handle( &args );
    HWND owner_hwnd = get_handle( &args );
    return NtUserSetImeOwnerWindow( ime_hwnd, owner_hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetInformationThread( UINT *args )
{
    HANDLE thread = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserSetInformationThread( thread, info_class, buf, size );
}

NTSTATUS WINAPI wow64_NtUserSetInputServiceState( UINT *args )
{
    ULONG service = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserSetInputServiceState( service, enable );
}

NTSTATUS WINAPI wow64_NtUserSetInteractiveControlFocus( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    HWND hwnd = get_handle( &args );
    return NtUserSetInteractiveControlFocus( dev_id, arg2, hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetInteractiveCtrlRotationAngle( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return NtUserSetInteractiveCtrlRotationAngle( dev_id, arg2, arg3, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtUserSetJobUILimits( UINT *args )
{
    HANDLE job = get_handle( &args );
    ULONG limits = get_ulong( &args );
    return NtUserSetJobUILimits( job, limits );
}

NTSTATUS WINAPI wow64_NtUserSetMagnificationDesktopMagnifierOffsetsDWMUpdated( UINT *args )
{
    const void * offsets = get_ptr( &args );
    return NtUserSetMagnificationDesktopMagnifierOffsetsDWMUpdated( offsets );
}

NTSTATUS WINAPI wow64_NtUserSetManipulationInputTarget( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    return NtUserSetManipulationInputTarget( hwnd, arg2, arg3, arg4, arg5, arg6 );
}

NTSTATUS WINAPI wow64_NtUserSetMaxTouchpadSensitivity( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserSetMaxTouchpadSensitivity( enable );
}

NTSTATUS WINAPI wow64_NtUserSetMenuFlagRtoL( UINT *args )
{
    HMENU menu = get_handle( &args );
    return NtUserSetMenuFlagRtoL( menu );
}

NTSTATUS WINAPI wow64_NtUserSetModernAppWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND modern_hwnd = get_handle( &args );
    return NtUserSetModernAppWindow( hwnd, modern_hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetMonitorWorkArea( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    const RECT * rect = get_ptr( &args );
    return NtUserSetMonitorWorkArea( monitor, rect );
}

NTSTATUS WINAPI wow64_NtUserSetMouseInputRateLimitingTimer( UINT *args )
{
    ULONG interval = get_ulong( &args );
    return NtUserSetMouseInputRateLimitingTimer( interval );
}

NTSTATUS WINAPI wow64_NtUserSetMsgBox( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetMsgBox( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetPrecisionTouchPadConfiguration( UINT *args )
{
    const void * config = get_ptr( &args );
    return NtUserSetPrecisionTouchPadConfiguration( config );
}

NTSTATUS WINAPI wow64_NtUserSetProcessInteractionFlags( UINT *args )
{
    DWORD pid = get_ulong( &args );
    ULONG mask = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetProcessInteractionFlags( pid, mask, flags );
}

NTSTATUS WINAPI wow64_NtUserSetProcessLaunchForegroundPolicy( UINT *args )
{
    DWORD pid = get_ulong( &args );
    ULONG policy = get_ulong( &args );
    return NtUserSetProcessLaunchForegroundPolicy( pid, policy );
}

NTSTATUS WINAPI wow64_NtUserSetProcessMousewheelRoutingMode( UINT *args )
{
    DWORD mode = get_ulong( &args );
    return NtUserSetProcessMousewheelRoutingMode( mode );
}

NTSTATUS WINAPI wow64_NtUserSetProcessRestrictionExemption( UINT *args )
{
    BOOL exempt = get_ulong( &args );
    return NtUserSetProcessRestrictionExemption( exempt );
}

NTSTATUS WINAPI wow64_NtUserSetProcessUIAccessZorder( UINT *args )
{
    return NtUserSetProcessUIAccessZorder();
}

NTSTATUS WINAPI wow64_NtUserSetProp2( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ATOM atom = get_ulong( &args );
    HANDLE data = get_handle( &args );
    return NtUserSetProp2( hwnd, atom, data );
}

NTSTATUS WINAPI wow64_NtUserSetSensorPresence( UINT *args )
{
    BOOL present = get_ulong( &args );
    return NtUserSetSensorPresence( present );
}

NTSTATUS WINAPI wow64_NtUserSetSharedWindowData( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG index = get_ulong( &args );
    const void * data = get_ptr( &args );
    return NtUserSetSharedWindowData( hwnd, index, data );
}

NTSTATUS WINAPI wow64_NtUserSetShellChangeNotifyHWND( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetShellChangeNotifyHWND( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetShellSpecialWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG type = get_ulong( &args );
    return NtUserSetShellSpecialWindow( hwnd, type );
}

NTSTATUS WINAPI wow64_NtUserSetSysMenu( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserSetSysMenu( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSetSystemContentRects( UINT *args )
{
    ULONG count = get_ulong( &args );
    const RECT * rects = get_ptr( &args );
    return NtUserSetSystemContentRects( count, rects );
}

NTSTATUS WINAPI wow64_NtUserSetSystemCursor( UINT *args )
{
    HCURSOR cursor = get_handle( &args );
    DWORD id = get_ulong( &args );
    return NtUserSetSystemCursor( cursor, id );
}

NTSTATUS WINAPI wow64_NtUserSetTSFEventState( UINT *args )
{
    ULONG state = get_ulong( &args );
    return NtUserSetTSFEventState( state );
}

NTSTATUS WINAPI wow64_NtUserSetTargetForResourceBrokering( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD pid = get_ulong( &args );
    return NtUserSetTargetForResourceBrokering( hwnd, pid );
}

NTSTATUS WINAPI wow64_NtUserSetThreadLayoutHandles( UINT *args )
{
    HKL hkl = get_handle( &args );
    HANDLE layout = get_handle( &args );
    return NtUserSetThreadLayoutHandles( hkl, layout );
}

NTSTATUS WINAPI wow64_NtUserSetThreadQueueMergeSetting( UINT *args )
{
    DWORD tid = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtUserSetThreadQueueMergeSetting( tid, flags );
}

NTSTATUS WINAPI wow64_NtUserSetThreadState( UINT *args )
{
    DWORD state = get_ulong( &args );
    DWORD mask = get_ulong( &args );
    return NtUserSetThreadState( state, mask );
}

NTSTATUS WINAPI wow64_NtUserSetUserObjectCapability( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG cap = get_ulong( &args );
    const void * data = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserSetUserObjectCapability( obj, cap, data, size );
}

NTSTATUS WINAPI wow64_NtUserSetVisible( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL visible = get_ulong( &args );
    return NtUserSetVisible( hwnd, visible );
}

NTSTATUS WINAPI wow64_NtUserSetWaitForQueueAttach( UINT *args )
{
    BOOL wait = get_ulong( &args );
    return NtUserSetWaitForQueueAttach( wait );
}

NTSTATUS WINAPI wow64_NtUserSetWatermarkStrings( UINT *args )
{
    const void * strings = get_ptr( &args );
    return NtUserSetWatermarkStrings( strings );
}

NTSTATUS WINAPI wow64_NtUserSetWindowArrangement( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    const RECT * rect = get_ptr( &args );
    ULONG arg4 = get_ulong( &args );
    return NtUserSetWindowArrangement( hwnd, flags, rect, arg4 );
}

NTSTATUS WINAPI wow64_NtUserSetWindowDisplayAffinity( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD affinity = get_ulong( &args );
    return NtUserSetWindowDisplayAffinity( hwnd, affinity );
}

NTSTATUS WINAPI wow64_NtUserSetWindowGroup( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG group_id = get_ulong( &args );
    return NtUserSetWindowGroup( hwnd, group_id );
}

NTSTATUS WINAPI wow64_NtUserSetWindowMessageCapability( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG cap = get_ulong( &args );
    const void * data = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserSetWindowMessageCapability( hwnd, cap, data, size );
}

NTSTATUS WINAPI wow64_NtUserSetWindowShowState( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG state = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    return NtUserSetWindowShowState( hwnd, state, flags, arg4 );
}

NTSTATUS WINAPI wow64_NtUserSetWindowState( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG state = get_ulong( &args );
    return NtUserSetWindowState( hwnd, state );
}

NTSTATUS WINAPI wow64_NtUserSetWindowStationUser( UINT *args )
{
    HWINSTA winsta = get_handle( &args );
    const LUID * luid = get_ptr( &args );
    const void * sid = get_ptr( &args );
    ULONG sid_len = get_ulong( &args );
    return NtUserSetWindowStationUser( winsta, luid, sid, sid_len );
}

NTSTATUS WINAPI wow64_NtUserSetWindowsHookAW( UINT *args )
{
    INT id = get_ulong( &args );
    HOOKPROC proc = get_ptr( &args );
    BOOL ansi = get_ulong( &args );
    return HandleToUlong( NtUserSetWindowsHookAW( id, proc, ansi ) );
}

NTSTATUS WINAPI wow64_NtUserShellForegroundBoostProcess( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserShellForegroundBoostProcess( process, flags );
}

NTSTATUS WINAPI wow64_NtUserShellHandwritingDelegateInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    void * arg3 = get_ptr( &args );
    return NtUserShellHandwritingDelegateInput( hwnd, arg2, arg3 );
}

NTSTATUS WINAPI wow64_NtUserShellHandwritingHandleDelegatedInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    void * arg2 = get_ptr( &args );
    return NtUserShellHandwritingHandleDelegatedInput( hwnd, arg2 );
}

NTSTATUS WINAPI wow64_NtUserShellHandwritingUndelegateInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    return NtUserShellHandwritingUndelegateInput( hwnd, arg2 );
}

NTSTATUS WINAPI wow64_NtUserShellMigrateWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HMONITOR monitor = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserShellMigrateWindow( hwnd, monitor, flags );
}

NTSTATUS WINAPI wow64_NtUserShellRegisterHotKey( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT id = get_ulong( &args );
    UINT modifiers = get_ulong( &args );
    UINT vkey = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtUserShellRegisterHotKey( hwnd, id, modifiers, vkey, flags );
}

NTSTATUS WINAPI wow64_NtUserShellSetWindowPos( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND after = get_handle( &args );
    INT x = get_ulong( &args );
    INT y = get_ulong( &args );
    INT cx = get_ulong( &args );
    INT cy = get_ulong( &args );
    return NtUserShellSetWindowPos( hwnd, after, x, y, cx, cy );
}

NTSTATUS WINAPI wow64_NtUserShowStartGlass( UINT *args )
{
    ULONG flags = get_ulong( &args );
    return NtUserShowStartGlass( flags );
}

NTSTATUS WINAPI wow64_NtUserShutdownBlockReasonCreate( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const WCHAR * reason = get_ptr( &args );
    DWORD len = get_ulong( &args );
    return NtUserShutdownBlockReasonCreate( hwnd, reason, len );
}

NTSTATUS WINAPI wow64_NtUserShutdownReasonDestroy( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserShutdownReasonDestroy( hwnd );
}

NTSTATUS WINAPI wow64_NtUserSignalRedirectionStartComplete( UINT *args )
{
    return NtUserSignalRedirectionStartComplete();
}

NTSTATUS WINAPI wow64_NtUserSlicerControl( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG cmd = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserSlicerControl( hwnd, cmd, buf, size );
}

NTSTATUS WINAPI wow64_NtUserStopAndEndInertia( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserStopAndEndInertia( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserSuppressWindowActions( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG actions = get_ulong( &args );
    return NtUserSuppressWindowActions( hwnd, actions );
}

NTSTATUS WINAPI wow64_NtUserSwapMouseButton( UINT *args )
{
    BOOL swap = get_ulong( &args );
    return NtUserSwapMouseButton( swap );
}

NTSTATUS WINAPI wow64_NtUserSwitchToThisWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL alt_tab = get_ulong( &args );
    return NtUserSwitchToThisWindow( hwnd, alt_tab );
}

NTSTATUS WINAPI wow64_NtUserTestForInteractiveUser( UINT *args )
{
    const LUID * luid = get_ptr( &args );
    return NtUserTestForInteractiveUser( luid );
}

NTSTATUS WINAPI wow64_NtUserThreadMessageQueueAttached( UINT *args )
{
    DWORD tid = get_ulong( &args );
    return NtUserThreadMessageQueueAttached( tid );
}

NTSTATUS WINAPI wow64_NtUserTraceLoggingSendMixedModeTelemetry( UINT *args )
{
    return NtUserTraceLoggingSendMixedModeTelemetry();
}

NTSTATUS WINAPI wow64_NtUserTransformPoint( UINT *args )
{
    POINT * pt = get_ptr( &args );
    const void * src_ctx = get_ptr( &args );
    const void * dst_ctx = get_ptr( &args );
    const void * extra = get_ptr( &args );
    return NtUserTransformPoint( pt, src_ctx, dst_ctx, extra );
}

NTSTATUS WINAPI wow64_NtUserTransformRect( UINT *args )
{
    RECT * rect = get_ptr( &args );
    const void * src_ctx = get_ptr( &args );
    const void * dst_ctx = get_ptr( &args );
    const void * extra = get_ptr( &args );
    return NtUserTransformRect( rect, src_ctx, dst_ctx, extra );
}

NTSTATUS WINAPI wow64_NtUserUndelegateInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserUndelegateInput( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserUnloadKeyboardLayout( UINT *args )
{
    HKL hkl = get_handle( &args );
    return NtUserUnloadKeyboardLayout( hkl );
}

NTSTATUS WINAPI wow64_NtUserUnregisterSessionPort( UINT *args )
{
    return NtUserUnregisterSessionPort();
}

NTSTATUS WINAPI wow64_NtUserUnregisterUserApiHook( UINT *args )
{
    return NtUserUnregisterUserApiHook();
}

NTSTATUS WINAPI wow64_NtUserUpdateClientRect( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserUpdateClientRect( hwnd );
}

NTSTATUS WINAPI wow64_NtUserUpdateDefaultDesktopThumbnail( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const RECT * dst = get_ptr( &args );
    const RECT * src = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return NtUserUpdateDefaultDesktopThumbnail( hwnd, dst, src, flags, arg5 );
}

NTSTATUS WINAPI wow64_NtUserUpdateInstance( UINT *args )
{
    HANDLE inst = get_handle( &args );
    ULONG * mon_flags = get_ptr( &args );
    DWORD cmd = get_ulong( &args );
    return NtUserUpdateInstance( inst, mon_flags, cmd );
}

NTSTATUS WINAPI wow64_NtUserUpdatePerUserImmEnabling( UINT *args )
{
    return NtUserUpdatePerUserImmEnabling();
}

NTSTATUS WINAPI wow64_NtUserUpdatePerUserSystemParameters( UINT *args )
{
    DWORD flags = get_ulong( &args );
    return NtUserUpdatePerUserSystemParameters( flags );
}

NTSTATUS WINAPI wow64_NtUserUpdateWindowInputSinkHints( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG hints = get_ulong( &args );
    return NtUserUpdateWindowInputSinkHints( hwnd, hints );
}

NTSTATUS WINAPI wow64_NtUserUpdateWindowTrackingInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const void * info = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    return NtUserUpdateWindowTrackingInfo( hwnd, info, flags );
}

NTSTATUS WINAPI wow64_NtUserUpdateWindows( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserUpdateWindows( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserUserHandleGrantAccess( UINT *args )
{
    HANDLE handle = get_handle( &args );
    HANDLE job = get_handle( &args );
    BOOL grant = get_ulong( &args );
    return NtUserUserHandleGrantAccess( handle, job, grant );
}

NTSTATUS WINAPI wow64_NtUserUserPowerCalloutWorker( UINT *args )
{
    return NtUserUserPowerCalloutWorker();
}

NTSTATUS WINAPI wow64_NtUserValidateHandleSecure( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtUserValidateHandleSecure( handle );
}

NTSTATUS WINAPI wow64_NtUserValidateTimerCallback( UINT *args )
{
    LPARAM lparam = get_ulong( &args );
    return NtUserValidateTimerCallback( lparam );
}

NTSTATUS WINAPI wow64_NtUserWOWCleanup( UINT *args )
{
    HANDLE arg1 = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    return NtUserWOWCleanup( arg1, arg2 );
}

NTSTATUS WINAPI wow64_NtUserWOWModuleUnload( UINT *args )
{
    HANDLE module = get_handle( &args );
    return NtUserWOWModuleUnload( module );
}

NTSTATUS WINAPI wow64_NtUserWaitAvailableMessageEx( UINT *args )
{
    DWORD flags = get_ulong( &args );
    UINT timeout = get_ulong( &args );
    return NtUserWaitAvailableMessageEx( flags, timeout );
}

NTSTATUS WINAPI wow64_NtUserWaitForMsgAndEvent( UINT *args )
{
    HANDLE event = get_handle( &args );
    return NtUserWaitForMsgAndEvent( event );
}

NTSTATUS WINAPI wow64_NtUserWaitForRedirectionStartComplete( UINT *args )
{
    return NtUserWaitForRedirectionStartComplete();
}

NTSTATUS WINAPI wow64_NtUserWakeRITForShutdown( UINT *args )
{
    return NtUserWakeRITForShutdown();
}

NTSTATUS WINAPI wow64_NtUserWindowFromPhysicalPoint( UINT *args )
{
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    return HandleToUlong( NtUserWindowFromPhysicalPoint( x, y ) );
}

NTSTATUS WINAPI wow64_NtUserYieldTask( UINT *args )
{
    return NtUserYieldTask();
}

NTSTATUS WINAPI wow64_NtUserZapActiveAndFocus( UINT *args )
{
    return NtUserZapActiveAndFocus();
}
