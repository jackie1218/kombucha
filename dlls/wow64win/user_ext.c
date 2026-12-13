/*
 * WoW64 thunks for user_ext win32u syscalls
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

NTSTATUS WINAPI wow64_NtUserAcquireIAMKey( UINT *args )
{
    ULONG64 * key = get_ptr( &args );
    return NtUserAcquireIAMKey( key );
}

NTSTATUS WINAPI wow64_NtUserAcquireInteractiveControlBackgroundAccess( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    BOOL acquire = get_ulong( &args );
    return NtUserAcquireInteractiveControlBackgroundAccess( dev_id, arg2, acquire );
}

NTSTATUS WINAPI wow64_NtUserAllowForegroundActivation( UINT *args )
{
    return NtUserAllowForegroundActivation();
}

NTSTATUS WINAPI wow64_NtUserApplyWindowAction( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const void * action = get_ptr( &args );
    return NtUserApplyWindowAction( hwnd, action );
}

NTSTATUS WINAPI wow64_NtUserAutoRotateScreen( UINT *args )
{
    ULONG orientation = get_ulong( &args );
    return NtUserAutoRotateScreen( orientation );
}

NTSTATUS WINAPI wow64_NtUserBeginLayoutUpdate( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserBeginLayoutUpdate( hwnd );
}

NTSTATUS WINAPI wow64_NtUserBitBltSysBmp( UINT *args )
{
    HDC hdc = get_handle( &args );
    INT x = get_ulong( &args );
    INT y = get_ulong( &args );
    UINT id = get_ulong( &args );
    DWORD rop = get_ulong( &args );
    return NtUserBitBltSysBmp( hdc, x, y, id, rop );
}

NTSTATUS WINAPI wow64_NtUserBroadcastImeShowStatusChange( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL show = get_ulong( &args );
    return NtUserBroadcastImeShowStatusChange( hwnd, show );
}

NTSTATUS WINAPI wow64_NtUserBroadcastThemeChangeEvent( UINT *args )
{
    ULONG_PTR wparam = get_ulong( &args );
    LONG_PTR lparam = get_ulong( &args );
    return NtUserBroadcastThemeChangeEvent( wparam, lparam );
}

NTSTATUS WINAPI wow64_NtUserCalcMenuBar( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT left = get_ulong( &args );
    INT width = get_ulong( &args );
    INT top = get_ulong( &args );
    RECT * rect = get_ptr( &args );
    return NtUserCalcMenuBar( hwnd, left, width, top, rect );
}

NTSTATUS WINAPI wow64_NtUserCallHwndLock( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndLock( hwnd, code );
}

NTSTATUS WINAPI wow64_NtUserCallHwndLockSafe( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndLockSafe( hwnd, code );
}

NTSTATUS WINAPI wow64_NtUserCallHwndOpt( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndOpt( hwnd, code );
}

NTSTATUS WINAPI wow64_NtUserCallHwndParamLock( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD_PTR param = get_ulong( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndParamLock( hwnd, param, code );
}

NTSTATUS WINAPI wow64_NtUserCallHwndParamLockSafe( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD_PTR param = get_ulong( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndParamLockSafe( hwnd, param, code );
}

NTSTATUS WINAPI wow64_NtUserCallHwndSafe( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD code = get_ulong( &args );
    return (NTSTATUS)NtUserCallHwndSafe( hwnd, code );
}

NTSTATUS WINAPI wow64_NtUserCanBrokerForceForeground( UINT *args )
{
    DWORD pid = get_ulong( &args );
    return NtUserCanBrokerForceForeground( pid );
}

NTSTATUS WINAPI wow64_NtUserCancelQueueEventCompletionPacket( UINT *args )
{
    return NtUserCancelQueueEventCompletionPacket();
}

NTSTATUS WINAPI wow64_NtUserCheckAccessForIntegrityLevel( UINT *args )
{
    DWORD pid = get_ulong( &args );
    ULONG level = get_ulong( &args );
    ULONG * result = get_ptr( &args );
    return NtUserCheckAccessForIntegrityLevel( pid, level, result );
}

NTSTATUS WINAPI wow64_NtUserCheckImeShowStatusInThread( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserCheckImeShowStatusInThread( hwnd );
}

NTSTATUS WINAPI wow64_NtUserCitSetInfo( UINT *args )
{
    const void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserCitSetInfo( info, size );
}

NTSTATUS WINAPI wow64_NtUserClearWakeMask( UINT *args )
{
    return NtUserClearWakeMask();
}

NTSTATUS WINAPI wow64_NtUserClearWindowState( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG state = get_ulong( &args );
    return NtUserClearWindowState( hwnd, state );
}

NTSTATUS WINAPI wow64_NtUserConfigureActivationObject( UINT *args )
{
    HANDLE obj = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    void * arg4 = get_ptr( &args );
    ULONG arg5 = get_ulong( &args );
    return NtUserConfigureActivationObject( obj, arg2, arg3, arg4, arg5 );
}

NTSTATUS WINAPI wow64_NtUserConfirmResizeCommit( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserConfirmResizeCommit( hwnd );
}

NTSTATUS WINAPI wow64_NtUserConsoleControl( UINT *args )
{
    ULONG control = get_ulong( &args );
    void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserConsoleControl( control, info, size );
}

NTSTATUS WINAPI wow64_NtUserConvertMemHandle( UINT *args )
{
    const void * data = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return HandleToUlong( NtUserConvertMemHandle( data, size ) );
}

NTSTATUS WINAPI wow64_NtUserConvertPrimaryPointerToMouseDrag( UINT *args )
{
    return NtUserConvertPrimaryPointerToMouseDrag();
}

NTSTATUS WINAPI wow64_NtUserConvertToInterceptWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserConvertToInterceptWindow( hwnd );
}

NTSTATUS WINAPI wow64_NtUserCreateActivationGroup( UINT *args )
{
    ULONG flags = get_ulong( &args );
    return NtUserCreateActivationGroup( flags );
}

NTSTATUS WINAPI wow64_NtUserCreateActivationObject( UINT *args )
{
    ULONG flags = get_ulong( &args );
    const void * info = get_ptr( &args );
    ULONG *out_obj32 = get_ptr( &args );
    HANDLE out_obj = out_obj32 ? LongToHandle( *out_obj32 ) : NULL;
    NTSTATUS ret = NtUserCreateActivationObject( flags, info, out_obj32 ? &out_obj : NULL );
    if (out_obj32) *out_obj32 = HandleToULong( out_obj );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserCreateBaseWindow( UINT *args )
{
    void * params = get_ptr( &args );
    ULONG flags = get_ulong( &args );
    ULONG *out_hwnd32 = get_ptr( &args );
    HWND out_hwnd = out_hwnd32 ? LongToHandle( *out_hwnd32 ) : NULL;
    NTSTATUS ret = NtUserCreateBaseWindow( params, flags, out_hwnd32 ? &out_hwnd : NULL );
    if (out_hwnd32) *out_hwnd32 = HandleToULong( out_hwnd );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserCreateLayoutSyncForHwnd( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG *out_sync32 = get_ptr( &args );
    HANDLE out_sync = out_sync32 ? LongToHandle( *out_sync32 ) : NULL;
    NTSTATUS ret = NtUserCreateLayoutSyncForHwnd( hwnd, out_sync32 ? &out_sync : NULL );
    if (out_sync32) *out_sync32 = HandleToULong( out_sync );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserCreateLocalMemHandle( UINT *args )
{
    HANDLE hmem = get_handle( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    ULONG * needed = get_ptr( &args );
    return NtUserCreateLocalMemHandle( hmem, buf, size, needed );
}

NTSTATUS WINAPI wow64_NtUserCreatePalmRejectionDelayZone( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const RECT * rect = get_ptr( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return HandleToUlong( NtUserCreatePalmRejectionDelayZone( hwnd, rect, arg3, arg4, arg5 ) );
}

NTSTATUS WINAPI wow64_NtUserCreateSyntheticPointerDevice2( UINT *args )
{
    ULONG pointer_type = get_ulong( &args );
    ULONG max_count = get_ulong( &args );
    return HandleToUlong( NtUserCreateSyntheticPointerDevice2( pointer_type, max_count ) );
}

NTSTATUS WINAPI wow64_NtUserCreateSystemThreads( UINT *args )
{
    return NtUserCreateSystemThreads();
}

NTSTATUS WINAPI wow64_NtUserCreateWindowGroup( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserCreateWindowGroup( hwnd );
}

NTSTATUS WINAPI wow64_NtUserCsDdeUninitialize( UINT *args )
{
    HANDLE inst = get_handle( &args );
    return NtUserCsDdeUninitialize( inst );
}

NTSTATUS WINAPI wow64_NtUserCtxDisplayIOCtl( UINT *args )
{
    ULONG ioctl = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserCtxDisplayIOCtl( ioctl, buf, size );
}

NTSTATUS WINAPI wow64_NtUserDWP_GetEnabledPopupOffset( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserDWP_GetEnabledPopupOffset( hwnd );
}

NTSTATUS WINAPI wow64_NtUserDdeInitialize( UINT *args )
{
    ULONG *inst32 = get_ptr( &args );
    HANDLE inst = inst32 ? LongToHandle( *inst32 ) : NULL;
    ULONG *hwnd32 = get_ptr( &args );
    HWND hwnd = hwnd32 ? LongToHandle( *hwnd32 ) : NULL;
    ULONG * mon_flags = get_ptr( &args );
    DWORD cmd = get_ulong( &args );
    void * user_ctx = get_ptr( &args );
    UINT ret = NtUserDdeInitialize( inst32 ? &inst : NULL, hwnd32 ? &hwnd : NULL, mon_flags, cmd, user_ctx );
    if (inst32) *inst32 = HandleToULong( inst );
    if (hwnd32) *hwnd32 = HandleToULong( hwnd );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserDefSetText( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const UNICODE_STRING32 *str32 = get_ptr( &args );
    UNICODE_STRING str;
    return NtUserDefSetText( hwnd, unicode_str_32to64( &str, str32 ) );
}

NTSTATUS WINAPI wow64_NtUserDeferredDesktopRotation( UINT *args )
{
    return NtUserDeferredDesktopRotation();
}

NTSTATUS WINAPI wow64_NtUserDelegateCapturePointers( UINT *args )
{
    HWND hwnd = get_handle( &args );
    const UINT * pointers = get_ptr( &args );
    UINT count = get_ulong( &args );
    return NtUserDelegateCapturePointers( hwnd, pointers, count );
}

NTSTATUS WINAPI wow64_NtUserDelegateInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG arg2 = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    return NtUserDelegateInput( hwnd, arg2, arg3, arg4, arg5, arg6 );
}

NTSTATUS WINAPI wow64_NtUserDeleteWindowGroup( UINT *args )
{
    ULONG group_id = get_ulong( &args );
    return NtUserDeleteWindowGroup( group_id );
}

NTSTATUS WINAPI wow64_NtUserDestroyActivationGroup( UINT *args )
{
    ULONG group_id = get_ulong( &args );
    return NtUserDestroyActivationGroup( group_id );
}

NTSTATUS WINAPI wow64_NtUserDestroyActivationObject( UINT *args )
{
    HANDLE obj = get_handle( &args );
    return NtUserDestroyActivationObject( obj );
}

NTSTATUS WINAPI wow64_NtUserDestroyPalmRejectionDelayZone( UINT *args )
{
    HANDLE zone = get_handle( &args );
    return NtUserDestroyPalmRejectionDelayZone( zone );
}

NTSTATUS WINAPI wow64_NtUserDirectedYield( UINT *args )
{
    DWORD tid = get_ulong( &args );
    return NtUserDirectedYield( tid );
}

NTSTATUS WINAPI wow64_NtUserDisableImmersiveOwner( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserDisableImmersiveOwner( hwnd );
}

NTSTATUS WINAPI wow64_NtUserDoInitMessagePumpHook( UINT *args )
{
    return NtUserDoInitMessagePumpHook();
}

NTSTATUS WINAPI wow64_NtUserDoMenuOperation( UINT *args )
{
    void * params = get_ptr( &args );
    return NtUserDoMenuOperation( params );
}

NTSTATUS WINAPI wow64_NtUserDoSoundConnect( UINT *args )
{
    return NtUserDoSoundConnect();
}

NTSTATUS WINAPI wow64_NtUserDoSoundDisconnect( UINT *args )
{
    return NtUserDoSoundDisconnect();
}

NTSTATUS WINAPI wow64_NtUserDoUninitMessagePumpHook( UINT *args )
{
    return NtUserDoUninitMessagePumpHook();
}

NTSTATUS WINAPI wow64_NtUserDownlevelTouchpad( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    void * arg2 = get_ptr( &args );
    return NtUserDownlevelTouchpad( arg1, arg2 );
}

NTSTATUS WINAPI wow64_NtUserDrainThreadCoreMessagingCompletions( UINT *args )
{
    return NtUserDrainThreadCoreMessagingCompletions();
}

NTSTATUS WINAPI wow64_NtUserDrainThreadCoreMessagingCompletions2( UINT *args )
{
    ULONG flags = get_ulong( &args );
    return NtUserDrainThreadCoreMessagingCompletions2( flags );
}

NTSTATUS WINAPI wow64_NtUserDrawAnimatedRects( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT id_ani = get_ulong( &args );
    const RECT * from = get_ptr( &args );
    const RECT * to = get_ptr( &args );
    return NtUserDrawAnimatedRects( hwnd, id_ani, from, to );
}

NTSTATUS WINAPI wow64_NtUserDrawCaption( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HDC hdc = get_handle( &args );
    const RECT * rect = get_ptr( &args );
    UINT flags = get_ulong( &args );
    return NtUserDrawCaption( hwnd, hdc, rect, flags );
}

NTSTATUS WINAPI wow64_NtUserDwmGetRemoteSessionOcclusionEvent( UINT *args )
{
    return HandleToUlong( NtUserDwmGetRemoteSessionOcclusionEvent() );
}

NTSTATUS WINAPI wow64_NtUserDwmGetRemoteSessionOcclusionState( UINT *args )
{
    return NtUserDwmGetRemoteSessionOcclusionState();
}

NTSTATUS WINAPI wow64_NtUserDwmGetThreadDesktopID( UINT *args )
{
    DWORD tid = get_ulong( &args );
    return NtUserDwmGetThreadDesktopID( tid );
}

NTSTATUS WINAPI wow64_NtUserDwmKernelShutdown( UINT *args )
{
    return NtUserDwmKernelShutdown();
}

NTSTATUS WINAPI wow64_NtUserDwmKernelStartup( UINT *args )
{
    return NtUserDwmKernelStartup();
}

NTSTATUS WINAPI wow64_NtUserDwmLockScreenUpdates( UINT *args )
{
    BOOL lock = get_ulong( &args );
    return NtUserDwmLockScreenUpdates( lock );
}

NTSTATUS WINAPI wow64_NtUserDwmValidateWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HANDLE surface = get_handle( &args );
    return NtUserDwmValidateWindow( hwnd, surface );
}

NTSTATUS WINAPI wow64_NtUserEnableIAMAccess( UINT *args )
{
    ULONG_PTR key = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableIAMAccess( key, enable );
}

NTSTATUS WINAPI wow64_NtUserEnableModernAppWindowKeyboardIntercept( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableModernAppWindowKeyboardIntercept( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserEnablePerMonitorMenuScaling( UINT *args )
{
    return NtUserEnablePerMonitorMenuScaling();
}

NTSTATUS WINAPI wow64_NtUserEnableResizeLayoutSynchronization( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableResizeLayoutSynchronization( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserEnableShellWindowManagementBehavior( UINT *args )
{
    ULONG behavior = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableShellWindowManagementBehavior( behavior, enable );
}

NTSTATUS WINAPI wow64_NtUserEnableSoftwareCursorForScreenCapture( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserEnableSoftwareCursorForScreenCapture( enable );
}

NTSTATUS WINAPI wow64_NtUserEnableSynchronizedLayout( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserEnableSynchronizedLayout( enable );
}

NTSTATUS WINAPI wow64_NtUserEnableTouchPad( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserEnableTouchPad( enable );
}

NTSTATUS WINAPI wow64_NtUserEnableWindowGroupPolicy( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserEnableWindowGroupPolicy( enable );
}

NTSTATUS WINAPI wow64_NtUserEnableWindowResizeOptimization( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableWindowResizeOptimization( hwnd, flags, enable );
}

NTSTATUS WINAPI wow64_NtUserEnableWindowShellWindowManagementBehavior( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG behavior = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserEnableWindowShellWindowManagementBehavior( hwnd, behavior, enable );
}

NTSTATUS WINAPI wow64_NtUserEnterMoveSizeLoop( UINT *args )
{
    HWND hwnd = get_handle( &args );
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    UINT hit_test = get_ulong( &args );
    return NtUserEnterMoveSizeLoop( hwnd, x, y, hit_test );
}

NTSTATUS WINAPI wow64_NtUserEvent( UINT *args )
{
    void * event_info = get_ptr( &args );
    return NtUserEvent( event_info );
}

NTSTATUS WINAPI wow64_NtUserFillWindow( UINT *args )
{
    HWND parent = get_handle( &args );
    HWND hwnd = get_handle( &args );
    HDC hdc = get_handle( &args );
    HBRUSH brush = get_handle( &args );
    return NtUserFillWindow( parent, hwnd, hdc, brush );
}

NTSTATUS WINAPI wow64_NtUserForceEnableNumpadTranslation( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtUserForceEnableNumpadTranslation( enable );
}

NTSTATUS WINAPI wow64_NtUserForceWindowToDpiForTest( UINT *args )
{
    HWND hwnd = get_handle( &args );
    UINT dpi = get_ulong( &args );
    return NtUserForceWindowToDpiForTest( hwnd, dpi );
}

NTSTATUS WINAPI wow64_NtUserFrostCrashedWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HWND ghost = get_handle( &args );
    return NtUserFrostCrashedWindow( hwnd, ghost );
}

NTSTATUS WINAPI wow64_NtUserFunctionalizeDisplayConfig( UINT *args )
{
    UINT num_paths = get_ulong( &args );
    void * paths = get_ptr( &args );
    UINT num_modes = get_ulong( &args );
    void * modes = get_ptr( &args );
    UINT flags = get_ulong( &args );
    void * topology = get_ptr( &args );
    return NtUserFunctionalizeDisplayConfig( num_paths, paths, num_modes, modes, flags, topology );
}

NTSTATUS WINAPI wow64_NtUserGetAltTabInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT item = get_ulong( &args );
    void * info = get_ptr( &args );
    WCHAR * item_text = get_ptr( &args );
    UINT cch_text = get_ulong( &args );
    BOOL ansi = get_ulong( &args );
    return NtUserGetAltTabInfo( hwnd, item, info, item_text, cch_text, ansi );
}

NTSTATUS WINAPI wow64_NtUserGetAppImeLevel( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetAppImeLevel( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetCPD( UINT *args )
{
    HWND hwnd = get_handle( &args );
    DWORD options = get_ulong( &args );
    ULONG_PTR data = get_ulong( &args );
    return (NTSTATUS)NtUserGetCPD( hwnd, options, data );
}

NTSTATUS WINAPI wow64_NtUserGetClassIcoCur( UINT *args )
{
    HWND hwnd = get_handle( &args );
    INT index = get_ulong( &args );
    return HandleToUlong( NtUserGetClassIcoCur( hwnd, index ) );
}

NTSTATUS WINAPI wow64_NtUserGetComboBoxInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    COMBOBOXINFO * info = get_ptr( &args );
    return NtUserGetComboBoxInfo( hwnd, info );
}

NTSTATUS WINAPI wow64_NtUserGetControlBrush( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HDC hdc = get_handle( &args );
    UINT type = get_ulong( &args );
    return HandleToUlong( NtUserGetControlBrush( hwnd, hdc, type ) );
}

NTSTATUS WINAPI wow64_NtUserGetControlColor( UINT *args )
{
    HWND parent = get_handle( &args );
    HWND hwnd = get_handle( &args );
    HDC hdc = get_handle( &args );
    UINT type = get_ulong( &args );
    return HandleToUlong( NtUserGetControlColor( parent, hwnd, hdc, type ) );
}

NTSTATUS WINAPI wow64_NtUserGetDManipHookInitFunction( UINT *args )
{
    WCHAR * module_name = get_ptr( &args );
    WCHAR * func_name = get_ptr( &args );
    return NtUserGetDManipHookInitFunction( module_name, func_name );
}

NTSTATUS WINAPI wow64_NtUserGetDeviceChangeInfo( UINT *args )
{
    return NtUserGetDeviceChangeInfo();
}

NTSTATUS WINAPI wow64_NtUserGetDwmCursorShape( UINT *args )
{
    HANDLE cursor = get_handle( &args );
    void * info = get_ptr( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtUserGetDwmCursorShape( cursor, info, buf, size );
}

NTSTATUS WINAPI wow64_NtUserGetExtendedPointerDeviceProperty( UINT *args )
{
    HANDLE device = get_handle( &args );
    void * prop = get_ptr( &args );
    return NtUserGetExtendedPointerDeviceProperty( device, prop );
}

NTSTATUS WINAPI wow64_NtUserGetGestureExtArgs( UINT *args )
{
    HANDLE gesture_info = get_handle( &args );
    ULONG size = get_ulong( &args );
    void * extra = get_ptr( &args );
    return NtUserGetGestureExtArgs( gesture_info, size, extra );
}

NTSTATUS WINAPI wow64_NtUserGetGuiResources( UINT *args )
{
    HANDLE process = get_handle( &args );
    DWORD flags = get_ulong( &args );
    return NtUserGetGuiResources( process, flags );
}

NTSTATUS WINAPI wow64_NtUserGetHDevName( UINT *args )
{
    HANDLE hdev = get_handle( &args );
    WCHAR * name = get_ptr( &args );
    return NtUserGetHDevName( hdev, name );
}

NTSTATUS WINAPI wow64_NtUserGetHimetricScaleFactorFromPixelLocation( UINT *args )
{
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    LONG * scale_x = get_ptr( &args );
    LONG * scale_y = get_ptr( &args );
    ULONG *mon32 = get_ptr( &args );
    HMONITOR mon = mon32 ? LongToHandle( *mon32 ) : NULL;
    BOOL ret = NtUserGetHimetricScaleFactorFromPixelLocation( x, y, scale_x, scale_y, mon32 ? &mon : NULL );
    if (mon32) *mon32 = HandleToULong( mon );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserGetIMEShowStatus( UINT *args )
{
    return NtUserGetIMEShowStatus();
}

NTSTATUS WINAPI wow64_NtUserGetImeHotKey( UINT *args )
{
    DWORD id = get_ulong( &args );
    UINT * modifiers = get_ptr( &args );
    UINT * vkey = get_ptr( &args );
    ULONG *hkl32 = get_ptr( &args );
    HKL hkl = hkl32 ? LongToHandle( *hkl32 ) : NULL;
    BOOL ret = NtUserGetImeHotKey( id, modifiers, vkey, hkl32 ? &hkl : NULL );
    if (hkl32) *hkl32 = HandleToULong( hkl );
    return ret;
}

NTSTATUS WINAPI wow64_NtUserGetImeInfoEx( UINT *args )
{
    void * info = get_ptr( &args );
    ULONG type = get_ulong( &args );
    return NtUserGetImeInfoEx( info, type );
}

NTSTATUS WINAPI wow64_NtUserGetInputContainerId( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    void * id = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserGetInputContainerId( hwnd, flags, id, size );
}

NTSTATUS WINAPI wow64_NtUserGetInputEvent( UINT *args )
{
    DWORD flags = get_ulong( &args );
    return HandleToUlong( NtUserGetInputEvent( flags ) );
}

NTSTATUS WINAPI wow64_NtUserGetInputLocaleInfo( UINT *args )
{
    HKL hkl = get_handle( &args );
    void * info = get_ptr( &args );
    return NtUserGetInputLocaleInfo( hkl, info );
}

NTSTATUS WINAPI wow64_NtUserGetInteractiveControlDeviceInfo( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    void * info = get_ptr( &args );
    return NtUserGetInteractiveControlDeviceInfo( dev_id, info );
}

NTSTATUS WINAPI wow64_NtUserGetInteractiveControlInfo( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    void * info = get_ptr( &args );
    return NtUserGetInteractiveControlInfo( dev_id, info );
}

NTSTATUS WINAPI wow64_NtUserGetInteractiveCtrlSupportedWaveforms( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG * count = get_ptr( &args );
    void * waveforms = get_ptr( &args );
    return NtUserGetInteractiveCtrlSupportedWaveforms( dev_id, count, waveforms );
}

NTSTATUS WINAPI wow64_NtUserGetKeyboardType( UINT *args )
{
    INT type = get_ulong( &args );
    return NtUserGetKeyboardType( type );
}

NTSTATUS WINAPI wow64_NtUserGetLatestInputMessageData( UINT *args )
{
    void * data = get_ptr( &args );
    return NtUserGetLatestInputMessageData( data );
}

NTSTATUS WINAPI wow64_NtUserGetListBoxInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetListBoxInfo( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetMinuserIdForBaseWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetMinuserIdForBaseWindow( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetModernAppWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return HandleToUlong( NtUserGetModernAppWindow( hwnd ) );
}

NTSTATUS WINAPI wow64_NtUserGetOemBitmapSize( UINT *args )
{
    UINT id = get_ulong( &args );
    SIZE * size = get_ptr( &args );
    return NtUserGetOemBitmapSize( id, size );
}

NTSTATUS WINAPI wow64_NtUserGetOwnerTransformedMonitorRect( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HMONITOR monitor = get_handle( &args );
    ULONG flags = get_ulong( &args );
    RECT * rect = get_ptr( &args );
    return NtUserGetOwnerTransformedMonitorRect( hwnd, monitor, flags, rect );
}

NTSTATUS WINAPI wow64_NtUserGetPhysicalDeviceRect( UINT *args )
{
    HANDLE device = get_handle( &args );
    RECT * rect = get_ptr( &args );
    return NtUserGetPhysicalDeviceRect( device, rect );
}

NTSTATUS WINAPI wow64_NtUserGetPointerDeviceInputSpace( UINT *args )
{
    HANDLE device = get_handle( &args );
    ULONG * space_id = get_ptr( &args );
    return NtUserGetPointerDeviceInputSpace( device, space_id );
}

NTSTATUS WINAPI wow64_NtUserGetPointerFrameTimes( UINT *args )
{
    UINT pointer_id = get_ulong( &args );
    UINT count = get_ulong( &args );
    ULONG64 * times = get_ptr( &args );
    return NtUserGetPointerFrameTimes( pointer_id, count, times );
}

NTSTATUS WINAPI wow64_NtUserGetPointerIdForPromotion( UINT *args )
{
    return NtUserGetPointerIdForPromotion();
}

NTSTATUS WINAPI wow64_NtUserGetPointerProprietaryId( UINT *args )
{
    HANDLE device = get_handle( &args );
    GUID * id = get_ptr( &args );
    return NtUserGetPointerProprietaryId( device, id );
}

NTSTATUS WINAPI wow64_NtUserGetPrecisionTouchPadConfiguration( UINT *args )
{
    void * config = get_ptr( &args );
    return NtUserGetPrecisionTouchPadConfiguration( config );
}

NTSTATUS WINAPI wow64_NtUserGetProp2( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ATOM atom = get_ulong( &args );
    return HandleToUlong( NtUserGetProp2( hwnd, atom ) );
}

NTSTATUS WINAPI wow64_NtUserGetQueueIocp( UINT *args )
{
    return HandleToUlong( NtUserGetQueueIocp() );
}

NTSTATUS WINAPI wow64_NtUserGetQueueStatusReadonly( UINT *args )
{
    UINT flags = get_ulong( &args );
    return NtUserGetQueueStatusReadonly( flags );
}

NTSTATUS WINAPI wow64_NtUserGetRawPointerDeviceData( UINT *args )
{
    UINT pointer_id = get_ulong( &args );
    UINT history_count = get_ulong( &args );
    UINT prop_count = get_ulong( &args );
    const void * props = get_ptr( &args );
    LONG * values = get_ptr( &args );
    return NtUserGetRawPointerDeviceData( pointer_id, history_count, prop_count, props, values );
}

NTSTATUS WINAPI wow64_NtUserGetSharedWindowData( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG index = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserGetSharedWindowData( hwnd, index, buf, size );
}

NTSTATUS WINAPI wow64_NtUserGetSuppressedWindowActions( UINT *args )
{
    void * actions = get_ptr( &args );
    return NtUserGetSuppressedWindowActions( actions );
}

NTSTATUS WINAPI wow64_NtUserGetSysMenuOffset( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetSysMenuOffset( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetSystemContentRects( UINT *args )
{
    ULONG * count = get_ptr( &args );
    RECT * rects = get_ptr( &args );
    return NtUserGetSystemContentRects( count, rects );
}

NTSTATUS WINAPI wow64_NtUserGetTouchValidationStatus( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetTouchValidationStatus( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetUniformSpaceMapping( UINT *args )
{
    ULONG space_id = get_ulong( &args );
    void * mapping = get_ptr( &args );
    return NtUserGetUniformSpaceMapping( space_id, mapping );
}

NTSTATUS WINAPI wow64_NtUserGetWOWClass( UINT *args )
{
    HINSTANCE inst = get_handle( &args );
    const UNICODE_STRING32 *name32 = get_ptr( &args );
    UNICODE_STRING name;
    return PtrToUlong( NtUserGetWOWClass( inst, unicode_str_32to64( &name, name32 ) ) );
}

NTSTATUS WINAPI wow64_NtUserGetWinStationInfo( UINT *args )
{
    void * info = get_ptr( &args );
    return NtUserGetWinStationInfo( info );
}

NTSTATUS WINAPI wow64_NtUserGetWindowGroupId( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserGetWindowGroupId( hwnd );
}

NTSTATUS WINAPI wow64_NtUserGetWindowTrackInfoAsync( UINT *args )
{
    void * info = get_ptr( &args );
    return NtUserGetWindowTrackInfoAsync( info );
}

NTSTATUS WINAPI wow64_NtUserHandleDelegatedInput( UINT *args )
{
    HWND hwnd = get_handle( &args );
    void * input = get_ptr( &args );
    return NtUserHandleDelegatedInput( hwnd, input );
}

NTSTATUS WINAPI wow64_NtUserHandleSystemThreadCreationFailure( UINT *args )
{
    return NtUserHandleSystemThreadCreationFailure();
}

NTSTATUS WINAPI wow64_NtUserHardErrorControl( UINT *args )
{
    ULONG cmd = get_ulong( &args );
    HANDLE thread = get_handle( &args );
    void * result = get_ptr( &args );
    return NtUserHardErrorControl( cmd, thread, result );
}

NTSTATUS WINAPI wow64_NtUserHideCursorNoCapture( UINT *args )
{
    return NtUserHideCursorNoCapture();
}

NTSTATUS WINAPI wow64_NtUserHwndQueryRedirectionInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG type = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserHwndQueryRedirectionInfo( hwnd, type, buf, size );
}

NTSTATUS WINAPI wow64_NtUserHwndSetRedirectionInfo( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG type = get_ulong( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserHwndSetRedirectionInfo( hwnd, type, buf, size );
}

NTSTATUS WINAPI wow64_NtUserImpersonateDdeClientWindow( UINT *args )
{
    HWND client = get_handle( &args );
    HWND server = get_handle( &args );
    return NtUserImpersonateDdeClientWindow( client, server );
}

NTSTATUS WINAPI wow64_NtUserInitAnsiOem( UINT *args )
{
    char * oem_to_ansi = get_ptr( &args );
    char * ansi_to_oem = get_ptr( &args );
    return NtUserInitAnsiOem( oem_to_ansi, ansi_to_oem );
}

NTSTATUS WINAPI wow64_NtUserInitTask( UINT *args )
{
    DWORD arg1 = get_ulong( &args );
    DWORD arg2 = get_ulong( &args );
    const UNICODE_STRING32 *arg332 = get_ptr( &args );
    UNICODE_STRING arg3;
    const UNICODE_STRING32 *arg432 = get_ptr( &args );
    UNICODE_STRING arg4;
    DWORD arg5 = get_ulong( &args );
    DWORD arg6 = get_ulong( &args );
    DWORD arg7 = get_ulong( &args );
    DWORD arg8 = get_ulong( &args );
    DWORD arg9 = get_ulong( &args );
    DWORD arg10 = get_ulong( &args );
    DWORD arg11 = get_ulong( &args );
    DWORD arg12 = get_ulong( &args );
    return NtUserInitTask( arg1, arg2, unicode_str_32to64( &arg3, arg332 ), unicode_str_32to64( &arg4, arg432 ), arg5, arg6, arg7, arg8, arg9, arg10, arg11, arg12 );
}

NTSTATUS WINAPI wow64_NtUserInitThreadCoreMessagingIocp( UINT *args )
{
    HANDLE iocp = get_handle( &args );
    return NtUserInitThreadCoreMessagingIocp( iocp );
}

NTSTATUS WINAPI wow64_NtUserInitThreadCoreMessagingIocp2( UINT *args )
{
    HANDLE iocp = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserInitThreadCoreMessagingIocp2( iocp, flags );
}

NTSTATUS WINAPI wow64_NtUserInitialize( UINT *args )
{
    DWORD version = get_ulong( &args );
    HANDLE power_event = get_handle( &args );
    return NtUserInitialize( version, power_event );
}

NTSTATUS WINAPI wow64_NtUserInitializeGenericHidInjection( UINT *args )
{
    const void * info = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return HandleToUlong( NtUserInitializeGenericHidInjection( info, size ) );
}

NTSTATUS WINAPI wow64_NtUserInitializeInputDeviceInjection( UINT *args )
{
    ULONG max_count = get_ulong( &args );
    ULONG mode = get_ulong( &args );
    ULONG arg3 = get_ulong( &args );
    ULONG arg4 = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    ULONG arg7 = get_ulong( &args );
    return HandleToUlong( NtUserInitializeInputDeviceInjection( max_count, mode, arg3, arg4, arg5, arg6, arg7 ) );
}

NTSTATUS WINAPI wow64_NtUserInitializePointerDeviceInjection( UINT *args )
{
    ULONG type = get_ulong( &args );
    ULONG max_count = get_ulong( &args );
    HANDLE monitor = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    return HandleToUlong( NtUserInitializePointerDeviceInjection( type, max_count, monitor, flags, arg5 ) );
}

NTSTATUS WINAPI wow64_NtUserInitializePointerDeviceInjectionEx( UINT *args )
{
    ULONG type = get_ulong( &args );
    ULONG max_count = get_ulong( &args );
    HANDLE monitor = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG arg5 = get_ulong( &args );
    ULONG arg6 = get_ulong( &args );
    return HandleToUlong( NtUserInitializePointerDeviceInjectionEx( type, max_count, monitor, flags, arg5, arg6 ) );
}

NTSTATUS WINAPI wow64_NtUserInitializeUserModeMenus( UINT *args )
{
    return NtUserInitializeUserModeMenus();
}

NTSTATUS WINAPI wow64_NtUserInjectDeviceInput( UINT *args )
{
    HANDLE device = get_handle( &args );
    const void * info = get_ptr( &args );
    ULONG count = get_ulong( &args );
    return NtUserInjectDeviceInput( device, info, count );
}

NTSTATUS WINAPI wow64_NtUserInjectGenericHidInput( UINT *args )
{
    HANDLE device = get_handle( &args );
    const void * report = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserInjectGenericHidInput( device, report, size );
}

NTSTATUS WINAPI wow64_NtUserInjectGesture( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG id = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG count = get_ulong( &args );
    const void * info = get_ptr( &args );
    return NtUserInjectGesture( hwnd, id, flags, count, info );
}

NTSTATUS WINAPI wow64_NtUserInjectKeyboardInput( UINT *args )
{
    const void * inputs = get_ptr( &args );
    UINT count = get_ulong( &args );
    return NtUserInjectKeyboardInput( inputs, count );
}

NTSTATUS WINAPI wow64_NtUserInjectMouseInput( UINT *args )
{
    const void * inputs = get_ptr( &args );
    UINT count = get_ulong( &args );
    return NtUserInjectMouseInput( inputs, count );
}

NTSTATUS WINAPI wow64_NtUserInjectPointerInput( UINT *args )
{
    HANDLE device = get_handle( &args );
    const void * info = get_ptr( &args );
    UINT count = get_ulong( &args );
    return NtUserInjectPointerInput( device, info, count );
}

NTSTATUS WINAPI wow64_NtUserInjectTouchInput( UINT *args )
{
    UINT count = get_ulong( &args );
    const void * contacts = get_ptr( &args );
    return NtUserInjectTouchInput( count, contacts );
}

NTSTATUS WINAPI wow64_NtUserInjectTouchpadAction( UINT *args )
{
    const void * action = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserInjectTouchpadAction( action, size );
}

NTSTATUS WINAPI wow64_NtUserInteractiveControlQueryUsage( UINT *args )
{
    ULONG dev_id = get_ulong( &args );
    ULONG page = get_ulong( &args );
    ULONG usage = get_ulong( &args );
    void * val = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserInteractiveControlQueryUsage( dev_id, page, usage, val, size );
}

NTSTATUS WINAPI wow64_NtUserInternalStartMoveSize( UINT *args )
{
    HWND hwnd = get_handle( &args );
    LONG x = get_ulong( &args );
    LONG y = get_ulong( &args );
    UINT flags = get_ulong( &args );
    return NtUserInternalStartMoveSize( hwnd, x, y, flags );
}

NTSTATUS WINAPI wow64_NtUserInternalToUnicode( UINT *args )
{
    UINT vkey = get_ulong( &args );
    UINT scancode = get_ulong( &args );
    const BYTE * state = get_ptr( &args );
    WCHAR * buf = get_ptr( &args );
    INT buf_len = get_ulong( &args );
    UINT flags = get_ulong( &args );
    return NtUserInternalToUnicode( vkey, scancode, state, buf, buf_len, flags );
}

NTSTATUS WINAPI wow64_NtUserIsInterceptWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL * is_intercept = get_ptr( &args );
    return NtUserIsInterceptWindow( hwnd, is_intercept );
}

NTSTATUS WINAPI wow64_NtUserIsQueueAttached( UINT *args )
{
    return NtUserIsQueueAttached();
}

NTSTATUS WINAPI wow64_NtUserIsResizeLayoutSynchronizationEnabled( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserIsResizeLayoutSynchronizationEnabled( hwnd );
}

NTSTATUS WINAPI wow64_NtUserIsWindowBroadcastingDpiToChildren( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserIsWindowBroadcastingDpiToChildren( hwnd );
}

NTSTATUS WINAPI wow64_NtUserIsWindowGDIScaledDpiMessageEnabled( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserIsWindowGDIScaledDpiMessageEnabled( hwnd );
}

NTSTATUS WINAPI wow64_NtUserLW_LoadFonts( UINT *args )
{
    BOOL remote = get_ulong( &args );
    return NtUserLW_LoadFonts( remote );
}

NTSTATUS WINAPI wow64_NtUserLayoutCompleted( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserLayoutCompleted( hwnd );
}

NTSTATUS WINAPI wow64_NtUserLinkDpiCursor( UINT *args )
{
    HCURSOR cursor = get_handle( &args );
    HCURSOR dpi_cursor = get_handle( &args );
    UINT dpi = get_ulong( &args );
    return NtUserLinkDpiCursor( cursor, dpi_cursor, dpi );
}

NTSTATUS WINAPI wow64_NtUserLoadCursorsAndIcons( UINT *args )
{
    return NtUserLoadCursorsAndIcons();
}

NTSTATUS WINAPI wow64_NtUserLoadKeyboardLayoutEx( UINT *args )
{
    HANDLE file = get_handle( &args );
    ULONG off_table = get_ulong( &args );
    void * tables = get_ptr( &args );
    HKL hkl = get_handle( &args );
    const UNICODE_STRING32 *pwsz_klid32 = get_ptr( &args );
    UNICODE_STRING pwsz_klid;
    ULONG klid = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG arg8 = get_ulong( &args );
    return HandleToUlong( NtUserLoadKeyboardLayoutEx( file, off_table, tables, hkl, unicode_str_32to64( &pwsz_klid, pwsz_klid32 ), klid, flags, arg8 ) );
}

NTSTATUS WINAPI wow64_NtUserLoadUserApiHook( UINT *args )
{
    return NtUserLoadUserApiHook();
}

NTSTATUS WINAPI wow64_NtUserLockCursor( UINT *args )
{
    BOOL lock = get_ulong( &args );
    return NtUserLockCursor( lock );
}

NTSTATUS WINAPI wow64_NtUserLockSetForegroundWindow( UINT *args )
{
    UINT lock_code = get_ulong( &args );
    return NtUserLockSetForegroundWindow( lock_code );
}

NTSTATUS WINAPI wow64_NtUserLockWorkStation( UINT *args )
{
    return NtUserLockWorkStation();
}

NTSTATUS WINAPI wow64_NtUserLogicalToPhysicalDpiPointForWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    POINT * pt = get_ptr( &args );
    return NtUserLogicalToPhysicalDpiPointForWindow( hwnd, pt );
}

NTSTATUS WINAPI wow64_NtUserLogicalToPhysicalPoint( UINT *args )
{
    HWND hwnd = get_handle( &args );
    POINT * pt = get_ptr( &args );
    return NtUserLogicalToPhysicalPoint( hwnd, pt );
}

NTSTATUS WINAPI wow64_NtUserMNDragLeave( UINT *args )
{
    return NtUserMNDragLeave();
}

NTSTATUS WINAPI wow64_NtUserMNDragOver( UINT *args )
{
    const POINT * pt = get_ptr( &args );
    void * drag_info = get_ptr( &args );
    return NtUserMNDragOver( pt, drag_info );
}

NTSTATUS WINAPI wow64_NtUserMagControl( UINT *args )
{
    ULONG cmd = get_ulong( &args );
    void * data = get_ptr( &args );
    return NtUserMagControl( cmd, data );
}

NTSTATUS WINAPI wow64_NtUserMagGetContextInformation( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG type = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserMagGetContextInformation( hwnd, type, buf, size );
}

NTSTATUS WINAPI wow64_NtUserMagSetContextInformation( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG type = get_ulong( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtUserMagSetContextInformation( hwnd, type, buf, size );
}

NTSTATUS WINAPI wow64_NtUserMapDesktopObject( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return PtrToUlong( NtUserMapDesktopObject( handle ) );
}

NTSTATUS WINAPI wow64_NtUserMarkWindowForRawMouse( UINT *args )
{
    HWND hwnd = get_handle( &args );
    return NtUserMarkWindowForRawMouse( hwnd );
}

NTSTATUS WINAPI wow64_NtUserMinInitialize( UINT *args )
{
    void * params = get_ptr( &args );
    return NtUserMinInitialize( params );
}

NTSTATUS WINAPI wow64_NtUserMinMaximize( UINT *args )
{
    HWND hwnd = get_handle( &args );
    UINT cmd = get_ulong( &args );
    BOOL keep_hidden = get_ulong( &args );
    return NtUserMinMaximize( hwnd, cmd, keep_hidden );
}

NTSTATUS WINAPI wow64_NtUserModifyWindowTouchCapability( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    BOOL enable = get_ulong( &args );
    return NtUserModifyWindowTouchCapability( hwnd, flags, enable );
}

NTSTATUS WINAPI wow64_NtUserNavigateFocus( UINT *args )
{
    HWND hwnd = get_handle( &args );
    ULONG flags = get_ulong( &args );
    return NtUserNavigateFocus( hwnd, flags );
}

NTSTATUS WINAPI wow64_NtUserNlsKbdSendIMENotification( UINT *args )
{
    ULONG arg1 = get_ulong( &args );
    ULONG arg2 = get_ulong( &args );
    return NtUserNlsKbdSendIMENotification( arg1, arg2 );
}

NTSTATUS WINAPI wow64_NtUserNotifyOverlayWindow( UINT *args )
{
    HWND hwnd = get_handle( &args );
    BOOL enable = get_ulong( &args );
    return NtUserNotifyOverlayWindow( hwnd, enable );
}

NTSTATUS WINAPI wow64_NtUserNotifyProcessCreate( UINT *args )
{
    DWORD pid = get_ulong( &args );
    DWORD parent_tid = get_ulong( &args );
    ULONG_PTR data = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtUserNotifyProcessCreate( pid, parent_tid, data, flags );
}

NTSTATUS WINAPI wow64_NtUserPaintDesktop( UINT *args )
{
    HDC hdc = get_handle( &args );
    return NtUserPaintDesktop( hdc );
}

NTSTATUS WINAPI wow64_NtUserPaintMenuBar( UINT *args )
{
    HWND hwnd = get_handle( &args );
    HDC hdc = get_handle( &args );
    INT left = get_ulong( &args );
    INT width = get_ulong( &args );
    INT top = get_ulong( &args );
    BOOL active = get_ulong( &args );
    return NtUserPaintMenuBar( hwnd, hdc, left, width, top, active );
}

NTSTATUS WINAPI wow64_NtUserPaintMonitor( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    HDC hdc = get_handle( &args );
    const RECT * clip = get_ptr( &args );
    return NtUserPaintMonitor( monitor, hdc, clip );
}
