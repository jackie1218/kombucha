/*
 * Extended NtUser syscalls (Part 1: A - P)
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

static pthread_mutex_t user_ext_lock = PTHREAD_MUTEX_INITIALIZER;
static BOOL lock_set_foreground = FALSE;
static BOOL ime_show_status = FALSE;
static BOOL touchpad_enabled = TRUE;
static BOOL software_cursor_for_capture = FALSE;
static BOOL per_monitor_menu_scaling = FALSE;
static LONG next_user_ext_handle = 0x8000;
static LONG next_group_id = 1;

static HANDLE alloc_user_ext_handle( void )
{
    return ULongToHandle( (ULONG)InterlockedIncrement( &next_user_ext_handle ) );
}

BOOL WINAPI NtUserAcquireIAMKey( ULONG64 *key )
{
    FIXME( "(%p) stub\n", key );
    if (!key)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *key = 0;
    RtlSetLastWin32Error( ERROR_ACCESS_DENIED );
    return FALSE;
}

BOOL WINAPI NtUserAcquireInteractiveControlBackgroundAccess( ULONG dev_id, ULONG arg2, BOOL acquire )
{
    FIXME( "(%u, %#x, %d) stub\n", dev_id, arg2, acquire );
    return TRUE;
}

BOOL WINAPI NtUserAllowForegroundActivation( void )
{
    TRACE( "()\n" );
    return TRUE;
}

NTSTATUS WINAPI NtUserApplyWindowAction( HWND hwnd, const void *action )
{
    FIXME( "(%p, %p) stub\n", hwnd, action );
    if (!is_window( hwnd ) || !action) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI NtUserAutoRotateScreen( ULONG orientation )
{
    FIXME( "(%u) stub\n", orientation );
    return TRUE;
}

BOOL WINAPI NtUserBeginLayoutUpdate( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserBitBltSysBmp( HDC hdc, INT x, INT y, UINT id, DWORD rop )
{
    FIXME( "(%p, %d, %d, %u, %#x) stub\n", hdc, x, y, id, rop );
    if (!hdc) return FALSE;
    return TRUE;
}

BOOL WINAPI NtUserBroadcastImeShowStatusChange( HWND hwnd, BOOL show )
{
    TRACE( "(%p, %d)\n", hwnd, show );
    ime_show_status = !!show;
    return TRUE;
}

BOOL WINAPI NtUserBroadcastThemeChangeEvent( ULONG_PTR wparam, LONG_PTR lparam )
{
    TRACE( "(%#lx, %#lx)\n", (unsigned long)wparam, (unsigned long)lparam );
    return TRUE;
}

BOOL WINAPI NtUserCalcMenuBar( HWND hwnd, INT left, INT width, INT top, RECT *rect )
{
    FIXME( "(%p, %d, %d, %d, %p) stub\n", hwnd, left, width, top, rect );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    if (rect)
    {
        rect->left = left;
        rect->top = top;
        rect->right = left + width;
        rect->bottom = top + NtUserGetSystemMetricsForDpi( SM_CYMENU, NtUserGetDpiForWindow( hwnd ) );
    }
    return TRUE;
}

ULONG_PTR WINAPI NtUserCallHwndLock( HWND hwnd, DWORD code )
{
    TRACE( "(%p, %u)\n", hwnd, code );
    return NtUserCallHwnd( hwnd, code );
}

ULONG_PTR WINAPI NtUserCallHwndLockSafe( HWND hwnd, DWORD code )
{
    TRACE( "(%p, %u)\n", hwnd, code );
    return NtUserCallHwnd( hwnd, code );
}

ULONG_PTR WINAPI NtUserCallHwndOpt( HWND hwnd, DWORD code )
{
    TRACE( "(%p, %u)\n", hwnd, code );
    return NtUserCallHwnd( hwnd, code );
}

ULONG_PTR WINAPI NtUserCallHwndParamLock( HWND hwnd, DWORD_PTR param, DWORD code )
{
    TRACE( "(%p, %#lx, %u)\n", hwnd, (unsigned long)param, code );
    return NtUserCallHwndParam( hwnd, param, code );
}

ULONG_PTR WINAPI NtUserCallHwndParamLockSafe( HWND hwnd, DWORD_PTR param, DWORD code )
{
    TRACE( "(%p, %#lx, %u)\n", hwnd, (unsigned long)param, code );
    return NtUserCallHwndParam( hwnd, param, code );
}

ULONG_PTR WINAPI NtUserCallHwndSafe( HWND hwnd, DWORD code )
{
    TRACE( "(%p, %u)\n", hwnd, code );
    return NtUserCallHwnd( hwnd, code );
}

BOOL WINAPI NtUserCanBrokerForceForeground( DWORD pid )
{
    TRACE( "(%#x)\n", pid );
    return FALSE;
}

BOOL WINAPI NtUserCancelQueueEventCompletionPacket( void )
{
    TRACE( "()\n" );
    return TRUE;
}

NTSTATUS WINAPI NtUserCheckAccessForIntegrityLevel( DWORD pid, ULONG level, ULONG *result )
{
    TRACE( "(%#x, %#x, %p)\n", pid, level, result );
    if (result) *result = 1;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserCheckImeShowStatusInThread( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return ime_show_status;
}

NTSTATUS WINAPI NtUserCitSetInfo( const void *info, ULONG size )
{
    TRACE( "(%p, %u)\n", info, size );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserClearWakeMask( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserClearWindowState( HWND hwnd, ULONG state )
{
    TRACE( "(%p, %#x)\n", hwnd, state );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

NTSTATUS WINAPI NtUserConfigureActivationObject( HANDLE obj, ULONG arg2, ULONG arg3, void *arg4, ULONG arg5 )
{
    FIXME( "(%p, %#x, %#x, %p, %#x) stub\n", obj, arg2, arg3, arg4, arg5 );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserConfirmResizeCommit( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

NTSTATUS WINAPI NtUserConsoleControl( ULONG control, void *info, ULONG size )
{
    FIXME( "(%u, %p, %u) stub\n", control, info, size );
    return STATUS_SUCCESS;
}

HANDLE WINAPI NtUserConvertMemHandle( const void *data, ULONG size )
{
    FIXME( "(%p, %u) stub\n", data, size );
    return NULL;
}

BOOL WINAPI NtUserConvertPrimaryPointerToMouseDrag( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI NtUserConvertToInterceptWindow( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

ULONG WINAPI NtUserCreateActivationGroup( ULONG flags )
{
    TRACE( "(%#x)\n", flags );
    return (ULONG)InterlockedIncrement( &next_group_id );
}

NTSTATUS WINAPI NtUserCreateActivationObject( ULONG flags, const void *info, HANDLE *out_obj )
{
    TRACE( "(%#x, %p, %p)\n", flags, info, out_obj );
    if (!out_obj) return STATUS_INVALID_PARAMETER;
    *out_obj = alloc_user_ext_handle();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserCreateBaseWindow( void *params, ULONG flags, HWND *out_hwnd )
{
    FIXME( "(%p, %#x, %p) stub\n", params, flags, out_hwnd );
    if (!out_hwnd) return STATUS_INVALID_PARAMETER;
    *out_hwnd = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtUserCreateLayoutSyncForHwnd( HWND hwnd, HANDLE *out_sync )
{
    FIXME( "(%p, %p) stub\n", hwnd, out_sync );
    if (!out_sync) return STATUS_INVALID_PARAMETER;
    *out_sync = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

ULONG WINAPI NtUserCreateLocalMemHandle( HANDLE hmem, void *buf, ULONG size, ULONG *needed )
{
    FIXME( "(%p, %p, %u, %p) stub\n", hmem, buf, size, needed );
    if (needed) *needed = 0;
    return 0;
}

HANDLE WINAPI NtUserCreatePalmRejectionDelayZone( HWND hwnd, const RECT *rect, ULONG arg3, ULONG arg4, ULONG arg5 )
{
    TRACE( "(%p, %p, %#x, %#x, %#x)\n", hwnd, rect, arg3, arg4, arg5 );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return NULL;
    }
    return alloc_user_ext_handle();
}

HANDLE WINAPI NtUserCreateSyntheticPointerDevice2( ULONG pointer_type, ULONG max_count )
{
    TRACE( "(%u, %u)\n", pointer_type, max_count );
    if (!max_count)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return NULL;
    }
    return alloc_user_ext_handle();
}

NTSTATUS WINAPI NtUserCreateSystemThreads( void )
{
    FIXME( "() stub\n" );
    return STATUS_SUCCESS;
}

ULONG WINAPI NtUserCreateWindowGroup( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return (ULONG)InterlockedIncrement( &next_group_id );
}

BOOL WINAPI NtUserCsDdeUninitialize( HANDLE inst )
{
    TRACE( "(%p)\n", inst );
    return TRUE;
}

NTSTATUS WINAPI NtUserCtxDisplayIOCtl( ULONG ioctl, void *buf, ULONG size )
{
    FIXME( "(%#x, %p, %u) stub\n", ioctl, buf, size );
    return STATUS_NOT_IMPLEMENTED;
}

ULONG WINAPI NtUserDWP_GetEnabledPopupOffset( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return 0;
}

UINT WINAPI NtUserDdeInitialize( HANDLE *inst, HWND *hwnd, ULONG *mon_flags, DWORD cmd, void *user_ctx )
{
    FIXME( "(%p, %p, %p, %#x, %p) stub\n", inst, hwnd, mon_flags, cmd, user_ctx );
    if (inst) *inst = alloc_user_ext_handle();
    if (hwnd) *hwnd = NULL;
    return 0;
}

BOOL WINAPI NtUserDefSetText( HWND hwnd, const UNICODE_STRING *str )
{
    static const WCHAR emptyW[] = { 0 };

    TRACE( "(%p, %p)\n", hwnd, str );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return !!send_message( hwnd, WM_SETTEXT, 0, (LPARAM)(str && str->Buffer ? str->Buffer : emptyW) );
}

BOOL WINAPI NtUserDeferredDesktopRotation( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserDelegateCapturePointers( HWND hwnd, const UINT *pointers, UINT count )
{
    FIXME( "(%p, %p, %u) stub\n", hwnd, pointers, count );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserDelegateInput( HWND hwnd, ULONG arg2, ULONG arg3, ULONG arg4, ULONG arg5, ULONG arg6 )
{
    FIXME( "(%p, %#x, %#x, %#x, %#x, %#x) stub\n", hwnd, arg2, arg3, arg4, arg5, arg6 );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserDeleteWindowGroup( ULONG group_id )
{
    TRACE( "(%u)\n", group_id );
    return TRUE;
}

BOOL WINAPI NtUserDestroyActivationGroup( ULONG group_id )
{
    TRACE( "(%u)\n", group_id );
    return TRUE;
}

NTSTATUS WINAPI NtUserDestroyActivationObject( HANDLE obj )
{
    TRACE( "(%p)\n", obj );
    if (!obj) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserDestroyPalmRejectionDelayZone( HANDLE zone )
{
    TRACE( "(%p)\n", zone );
    if (!zone)
    {
        RtlSetLastWin32Error( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserDirectedYield( DWORD tid )
{
    TRACE( "(%#x)\n", tid );
    NtYieldExecution();
    return TRUE;
}

BOOL WINAPI NtUserDisableImmersiveOwner( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserDoInitMessagePumpHook( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserDoMenuOperation( void *params )
{
    FIXME( "(%p) stub\n", params );
    return FALSE;
}

BOOL WINAPI NtUserDoSoundConnect( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserDoSoundDisconnect( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserDoUninitMessagePumpHook( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserDownlevelTouchpad( ULONG arg1, void *arg2 )
{
    FIXME( "(%#x, %p) stub\n", arg1, arg2 );
    return FALSE;
}

NTSTATUS WINAPI NtUserDrainThreadCoreMessagingCompletions( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserDrainThreadCoreMessagingCompletions2( ULONG flags )
{
    TRACE( "(%#x)\n", flags );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserDrawAnimatedRects( HWND hwnd, INT id_ani, const RECT *from, const RECT *to )
{
    TRACE( "(%p, %d, %p, %p)\n", hwnd, id_ani, from, to );
    if (!from || !to)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserDrawCaption( HWND hwnd, HDC hdc, const RECT *rect, UINT flags )
{
    TRACE( "(%p, %p, %p, %#x)\n", hwnd, hdc, rect, flags );
    if (!hdc || !rect)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

HANDLE WINAPI NtUserDwmGetRemoteSessionOcclusionEvent( void )
{
    TRACE( "()\n" );
    return NULL;
}

BOOL WINAPI NtUserDwmGetRemoteSessionOcclusionState( void )
{
    TRACE( "()\n" );
    return FALSE;
}

ULONG WINAPI NtUserDwmGetThreadDesktopID( DWORD tid )
{
    TRACE( "(%#x)\n", tid );
    return 1;
}

NTSTATUS WINAPI NtUserDwmKernelShutdown( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserDwmKernelStartup( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserDwmLockScreenUpdates( BOOL lock )
{
    TRACE( "(%d)\n", lock );
    return TRUE;
}

BOOL WINAPI NtUserDwmValidateWindow( HWND hwnd, HANDLE surface )
{
    TRACE( "(%p, %p)\n", hwnd, surface );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserEnableIAMAccess( ULONG_PTR key, BOOL enable )
{
    TRACE( "(%#lx, %d)\n", (unsigned long)key, enable );
    return TRUE;
}

BOOL WINAPI NtUserEnableModernAppWindowKeyboardIntercept( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserEnablePerMonitorMenuScaling( void )
{
    TRACE( "()\n" );
    per_monitor_menu_scaling = TRUE;
    return TRUE;
}

BOOL WINAPI NtUserEnableResizeLayoutSynchronization( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtModerncoreEnableResizeLayoutSynchronization( hwnd, 0, enable ) == STATUS_SUCCESS;
}

BOOL WINAPI NtUserEnableShellWindowManagementBehavior( ULONG behavior, BOOL enable )
{
    TRACE( "(%#x, %d)\n", behavior, enable );
    return TRUE;
}

BOOL WINAPI NtUserEnableSoftwareCursorForScreenCapture( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    software_cursor_for_capture = !!enable;
    return TRUE;
}

BOOL WINAPI NtUserEnableSynchronizedLayout( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return TRUE;
}

BOOL WINAPI NtUserEnableTouchPad( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    touchpad_enabled = !!enable;
    return TRUE;
}

BOOL WINAPI NtUserEnableWindowGroupPolicy( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return TRUE;
}

BOOL WINAPI NtUserEnableWindowResizeOptimization( HWND hwnd, ULONG flags, BOOL enable )
{
    TRACE( "(%p, %#x, %d)\n", hwnd, flags, enable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserEnableWindowShellWindowManagementBehavior( HWND hwnd, ULONG behavior, BOOL enable )
{
    TRACE( "(%p, %#x, %d)\n", hwnd, behavior, enable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserEnterMoveSizeLoop( HWND hwnd, LONG x, LONG y, UINT hit_test )
{
    FIXME( "(%p, %d, %d, %u) stub\n", hwnd, x, y, hit_test );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return FALSE;
}

BOOL WINAPI NtUserEvent( void *event_info )
{
    FIXME( "(%p) stub\n", event_info );
    return FALSE;
}

BOOL WINAPI NtUserFillWindow( HWND parent, HWND hwnd, HDC hdc, HBRUSH brush )
{
    RECT rect;
    HBRUSH old_brush;

    TRACE( "(%p, %p, %p, %p)\n", parent, hwnd, hdc, brush );
    if (!is_window( hwnd ) || !hdc) return FALSE;
    if (!NtUserGetClientRect( hwnd, &rect, NtUserGetDpiForWindow( hwnd ) )) return FALSE;
    old_brush = brush ? NtGdiSelectBrush( hdc, brush ) : NULL;
    NtGdiPatBlt( hdc, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, PATCOPY );
    if (old_brush) NtGdiSelectBrush( hdc, old_brush );
    return TRUE;
}

BOOL WINAPI NtUserForceEnableNumpadTranslation( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return TRUE;
}

BOOL WINAPI NtUserForceWindowToDpiForTest( HWND hwnd, UINT dpi )
{
    TRACE( "(%p, %u)\n", hwnd, dpi );
    if (!is_window( hwnd ) || !dpi)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserFrostCrashedWindow( HWND hwnd, HWND ghost )
{
    FIXME( "(%p, %p) stub\n", hwnd, ghost );
    return FALSE;
}

LONG WINAPI NtUserFunctionalizeDisplayConfig( UINT num_paths, void *paths, UINT num_modes, void *modes,
                                              UINT flags, void *topology )
{
    FIXME( "(%u, %p, %u, %p, %#x, %p) stub\n", num_paths, paths, num_modes, modes, flags, topology );
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI NtUserGetAltTabInfo( HWND hwnd, INT item, void *info, WCHAR *item_text, UINT cch_text, BOOL ansi )
{
    FIXME( "(%p, %d, %p, %p, %u, %d) stub\n", hwnd, item, info, item_text, cch_text, ansi );
    RtlSetLastWin32Error( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

DWORD WINAPI NtUserGetAppImeLevel( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return 0;
    }
    return 0;
}

ULONG_PTR WINAPI NtUserGetCPD( HWND hwnd, DWORD options, ULONG_PTR data )
{
    FIXME( "(%p, %#x, %#lx) stub\n", hwnd, options, (unsigned long)data );
    return 0;
}

HANDLE WINAPI NtUserGetClassIcoCur( HWND hwnd, INT index )
{
    TRACE( "(%p, %d)\n", hwnd, index );
    if (!is_window( hwnd )) return NULL;
    return (HANDLE)NtUserCallHwndParam( hwnd, index, NtUserCallHwndParam_GetClassLongPtrW );
}

BOOL WINAPI NtUserGetComboBoxInfo( HWND hwnd, COMBOBOXINFO *info )
{
    TRACE( "(%p, %p)\n", hwnd, info );
    if (!is_window( hwnd ) || !info || info->cbSize != sizeof(*info))
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return !!send_message( hwnd, CB_GETCOMBOBOXINFO, 0, (LPARAM)info );
}

HBRUSH WINAPI NtUserGetControlBrush( HWND hwnd, HDC hdc, UINT type )
{
    HWND parent;

    TRACE( "(%p, %p, %u)\n", hwnd, hdc, type );
    if (!is_window( hwnd ) || !hdc) return NULL;
    parent = UlongToHandle( NtUserCallHwnd( hwnd, NtUserCallHwnd_GetParent ) );
    if (!parent) parent = hwnd;
    return (HBRUSH)send_message( parent, type, (WPARAM)hdc, (LPARAM)hwnd );
}

HBRUSH WINAPI NtUserGetControlColor( HWND parent, HWND hwnd, HDC hdc, UINT type )
{
    TRACE( "(%p, %p, %p, %u)\n", parent, hwnd, hdc, type );
    if (!parent) parent = hwnd;
    if (!is_window( parent ) || !hdc) return NULL;
    return (HBRUSH)send_message( parent, type, (WPARAM)hdc, (LPARAM)hwnd );
}

BOOL WINAPI NtUserGetDManipHookInitFunction( WCHAR *module_name, WCHAR *func_name )
{
    FIXME( "(%p, %p) stub\n", module_name, func_name );
    return FALSE;
}

ULONG WINAPI NtUserGetDeviceChangeInfo( void )
{
    TRACE( "()\n" );
    return 0;
}

BOOL WINAPI NtUserGetDwmCursorShape( HANDLE cursor, void *info, void *buf, ULONG *size )
{
    FIXME( "(%p, %p, %p, %p) stub\n", cursor, info, buf, size );
    if (size) *size = 0;
    return FALSE;
}

BOOL WINAPI NtUserGetExtendedPointerDeviceProperty( HANDLE device, void *prop )
{
    FIXME( "(%p, %p) stub\n", device, prop );
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI NtUserGetGestureExtArgs( HANDLE gesture_info, ULONG size, void *extra )
{
    FIXME( "(%p, %u, %p) stub\n", gesture_info, size, extra );
    RtlSetLastWin32Error( ERROR_INVALID_HANDLE );
    return FALSE;
}

DWORD WINAPI NtUserGetGuiResources( HANDLE process, DWORD flags )
{
    TRACE( "(%p, %#x)\n", process, flags );
    switch (flags)
    {
    case 0: /* GR_GDIOBJECTS */
    case 1: /* GR_USEROBJECTS */
    case 2: /* GR_GDIOBJECTS_PEAK */
    case 4: /* GR_USEROBJECTS_PEAK */
        return 1;
    default:
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return 0;
    }
}

BOOL WINAPI NtUserGetHDevName( HANDLE hdev, WCHAR *name )
{
    static const WCHAR display1[] = { '\\','\\','.','\\','D','I','S','P','L','A','Y','1',0 };

    TRACE( "(%p, %p)\n", hdev, name );
    if (!name)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    memcpy( name, display1, sizeof(display1) );
    return TRUE;
}

BOOL WINAPI NtUserGetHimetricScaleFactorFromPixelLocation( LONG x, LONG y, LONG *scale_x, LONG *scale_y, HMONITOR *mon )
{
    TRACE( "(%d, %d, %p, %p, %p)\n", x, y, scale_x, scale_y, mon );
    if (!scale_x || !scale_y)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *scale_x = 1;
    *scale_y = 1;
    return TRUE;
}

BOOL WINAPI NtUserGetIMEShowStatus( void )
{
    TRACE( "()\n" );
    return ime_show_status;
}

BOOL WINAPI NtUserGetImeHotKey( DWORD id, UINT *modifiers, UINT *vkey, HKL *hkl )
{
    FIXME( "(%#x, %p, %p, %p) stub\n", id, modifiers, vkey, hkl );
    return FALSE;
}

BOOL WINAPI NtUserGetImeInfoEx( void *info, ULONG type )
{
    FIXME( "(%p, %u) stub\n", info, type );
    return FALSE;
}

NTSTATUS WINAPI NtUserGetInputContainerId( HWND hwnd, ULONG flags, void *id, ULONG size )
{
    FIXME( "(%p, %#x, %p, %u) stub\n", hwnd, flags, id, size );
    if (!id) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

HANDLE WINAPI NtUserGetInputEvent( DWORD flags )
{
    FIXME( "(%#x) stub\n", flags );
    return NULL;
}

BOOL WINAPI NtUserGetInputLocaleInfo( HKL hkl, void *info )
{
    FIXME( "(%p, %p) stub\n", hkl, info );
    return FALSE;
}

BOOL WINAPI NtUserGetInteractiveControlDeviceInfo( ULONG dev_id, void *info )
{
    FIXME( "(%u, %p) stub\n", dev_id, info );
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI NtUserGetInteractiveControlInfo( ULONG dev_id, void *info )
{
    FIXME( "(%u, %p) stub\n", dev_id, info );
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI NtUserGetInteractiveCtrlSupportedWaveforms( ULONG dev_id, ULONG *count, void *waveforms )
{
    TRACE( "(%u, %p, %p)\n", dev_id, count, waveforms );
    if (count) *count = 0;
    return TRUE;
}

INT WINAPI NtUserGetKeyboardType( INT type )
{
    TRACE( "(%d)\n", type );
    switch (type)
    {
    case 0: return 4;   /* Enhanced 101/102-key keyboard */
    case 1: return 0;   /* OEM subtype */
    case 2: return 12;  /* 12 function keys */
    default: return 0;
    }
}

BOOL WINAPI NtUserGetLatestInputMessageData( void *data )
{
    FIXME( "(%p) stub\n", data );
    return FALSE;
}

DWORD WINAPI NtUserGetListBoxInfo( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return 0;
    }
    return (DWORD)send_message( hwnd, LB_GETLISTBOXINFO, 0, 0 );
}

ULONG WINAPI NtUserGetMinuserIdForBaseWindow( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return 0;
}

HWND WINAPI NtUserGetModernAppWindow( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return NULL;
}

BOOL WINAPI NtUserGetOemBitmapSize( UINT id, SIZE *size )
{
    TRACE( "(%u, %p)\n", id, size );
    if (!size)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    size->cx = 16;
    size->cy = 16;
    return TRUE;
}

BOOL WINAPI NtUserGetOwnerTransformedMonitorRect( HWND hwnd, HMONITOR monitor, ULONG flags, RECT *rect )
{
    MONITORINFO mi;

    TRACE( "(%p, %p, %#x, %p)\n", hwnd, monitor, flags, rect );
    if (!rect)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    mi.cbSize = sizeof(mi);
    if (!NtUserGetMonitorInfo( monitor, &mi )) return FALSE;
    *rect = mi.rcMonitor;
    return TRUE;
}

BOOL WINAPI NtUserGetPhysicalDeviceRect( HANDLE device, RECT *rect )
{
    TRACE( "(%p, %p)\n", device, rect );
    if (!rect)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    rect->left = 0;
    rect->top = 0;
    rect->right = NtUserGetSystemMetricsForDpi( SM_CXSCREEN, 96 );
    rect->bottom = NtUserGetSystemMetricsForDpi( SM_CYSCREEN, 96 );
    return TRUE;
}

BOOL WINAPI NtUserGetPointerDeviceInputSpace( HANDLE device, ULONG *space_id )
{
    TRACE( "(%p, %p)\n", device, space_id );
    if (!space_id)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *space_id = 0;
    return TRUE;
}

BOOL WINAPI NtUserGetPointerFrameTimes( UINT pointer_id, UINT count, ULONG64 *times )
{
    FIXME( "(%u, %u, %p) stub\n", pointer_id, count, times );
    if (count && !times)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (count) memset( times, 0, count * sizeof(*times) );
    return TRUE;
}

UINT WINAPI NtUserGetPointerIdForPromotion( void )
{
    TRACE( "()\n" );
    return 0;
}

BOOL WINAPI NtUserGetPointerProprietaryId( HANDLE device, GUID *id )
{
    TRACE( "(%p, %p)\n", device, id );
    if (!id)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    memset( id, 0, sizeof(*id) );
    return TRUE;
}

BOOL WINAPI NtUserGetPrecisionTouchPadConfiguration( void *config )
{
    FIXME( "(%p) stub\n", config );
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

HANDLE WINAPI NtUserGetProp2( HWND hwnd, ATOM atom )
{
    TRACE( "(%p, %#x)\n", hwnd, atom );
    return NtUserGetProp( hwnd, ULongToPtr( atom ) );
}

HANDLE WINAPI NtUserGetQueueIocp( void )
{
    TRACE( "()\n" );
    return NULL;
}

DWORD WINAPI NtUserGetQueueStatusReadonly( UINT flags )
{
    TRACE( "(%#x)\n", flags );
    return NtUserGetQueueStatus( flags );
}

BOOL WINAPI NtUserGetRawPointerDeviceData( UINT pointer_id, UINT history_count, UINT prop_count,
                                           const void *props, LONG *values )
{
    FIXME( "(%u, %u, %u, %p, %p) stub\n", pointer_id, history_count, prop_count, props, values );
    RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
    return FALSE;
}

ULONG WINAPI NtUserGetSharedWindowData( HWND hwnd, ULONG index, void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, index, buf, size );
    return 0;
}

BOOL WINAPI NtUserGetSuppressedWindowActions( void *actions )
{
    FIXME( "(%p) stub\n", actions );
    return FALSE;
}

ULONG WINAPI NtUserGetSysMenuOffset( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return 0;
}

BOOL WINAPI NtUserGetSystemContentRects( ULONG *count, RECT *rects )
{
    TRACE( "(%p, %p)\n", count, rects );
    if (!count)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *count = 0;
    return TRUE;
}

BOOL WINAPI NtUserGetTouchValidationStatus( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return is_window( hwnd );
}

BOOL WINAPI NtUserGetUniformSpaceMapping( ULONG space_id, void *mapping )
{
    FIXME( "(%u, %p) stub\n", space_id, mapping );
    return FALSE;
}

void * WINAPI NtUserGetWOWClass( HINSTANCE inst, const UNICODE_STRING *name )
{
    FIXME( "(%p, %p) stub\n", inst, name );
    return NULL;
}

BOOL WINAPI NtUserGetWinStationInfo( void *info )
{
    FIXME( "(%p) stub\n", info );
    return FALSE;
}

ULONG WINAPI NtUserGetWindowGroupId( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return 0;
}

NTSTATUS WINAPI NtUserGetWindowTrackInfoAsync( void *info )
{
    FIXME( "(%p) stub\n", info );
    if (!info) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI NtUserHandleDelegatedInput( HWND hwnd, void *input )
{
    FIXME( "(%p, %p) stub\n", hwnd, input );
    return FALSE;
}

BOOL WINAPI NtUserHandleSystemThreadCreationFailure( void )
{
    TRACE( "()\n" );
    return TRUE;
}

NTSTATUS WINAPI NtUserHardErrorControl( ULONG cmd, HANDLE thread, void *result )
{
    FIXME( "(%u, %p, %p) stub\n", cmd, thread, result );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserHideCursorNoCapture( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserHwndQueryRedirectionInfo( HWND hwnd, ULONG type, void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, type, buf, size );
    return FALSE;
}

BOOL WINAPI NtUserHwndSetRedirectionInfo( HWND hwnd, ULONG type, const void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, type, buf, size );
    return FALSE;
}

BOOL WINAPI NtUserImpersonateDdeClientWindow( HWND client, HWND server )
{
    TRACE( "(%p, %p)\n", client, server );
    if (!is_window( client ) || !is_window( server ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserInitAnsiOem( char *oem_to_ansi, char *ansi_to_oem )
{
    TRACE( "(%p, %p)\n", oem_to_ansi, ansi_to_oem );
    return TRUE;
}

DWORD WINAPI NtUserInitTask( DWORD arg1, DWORD arg2, const UNICODE_STRING *arg3, const UNICODE_STRING *arg4,
                             DWORD arg5, DWORD arg6, DWORD arg7, DWORD arg8, DWORD arg9,
                             DWORD arg10, DWORD arg11, DWORD arg12 )
{
    FIXME( "(%#x, %#x, %p, %p, %#x, %#x, %#x, %#x, %#x, %#x, %#x, %#x) stub\n",
           arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11, arg12 );
    return 0;
}

NTSTATUS WINAPI NtUserInitThreadCoreMessagingIocp( HANDLE iocp )
{
    TRACE( "(%p)\n", iocp );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserInitThreadCoreMessagingIocp2( HANDLE iocp, ULONG flags )
{
    TRACE( "(%p, %#x)\n", iocp, flags );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtUserInitialize( DWORD version, HANDLE power_event )
{
    TRACE( "(%#x, %p)\n", version, power_event );
    return STATUS_SUCCESS;
}

HANDLE WINAPI NtUserInitializeGenericHidInjection( const void *info, ULONG size )
{
    FIXME( "(%p, %u) stub\n", info, size );
    RtlSetLastWin32Error( ERROR_ACCESS_DENIED );
    return NULL;
}

HANDLE WINAPI NtUserInitializeInputDeviceInjection( ULONG max_count, ULONG mode, ULONG arg3,
                                                    ULONG arg4, ULONG arg5, ULONG arg6, ULONG arg7 )
{
    FIXME( "(%u, %u, %#x, %#x, %#x, %#x, %#x) stub\n", max_count, mode, arg3, arg4, arg5, arg6, arg7 );
    RtlSetLastWin32Error( ERROR_ACCESS_DENIED );
    return NULL;
}

HANDLE WINAPI NtUserInitializePointerDeviceInjection( ULONG type, ULONG max_count, HANDLE monitor,
                                                      ULONG flags, ULONG arg5 )
{
    FIXME( "(%u, %u, %p, %#x, %#x) stub\n", type, max_count, monitor, flags, arg5 );
    RtlSetLastWin32Error( ERROR_ACCESS_DENIED );
    return NULL;
}

HANDLE WINAPI NtUserInitializePointerDeviceInjectionEx( ULONG type, ULONG max_count, HANDLE monitor,
                                                        ULONG flags, ULONG arg5, ULONG arg6 )
{
    FIXME( "(%u, %u, %p, %#x, %#x, %#x) stub\n", type, max_count, monitor, flags, arg5, arg6 );
    RtlSetLastWin32Error( ERROR_ACCESS_DENIED );
    return NULL;
}

BOOL WINAPI NtUserInitializeUserModeMenus( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserInjectDeviceInput( HANDLE device, const void *info, ULONG count )
{
    FIXME( "(%p, %p, %u) stub\n", device, info, count );
    RtlSetLastWin32Error( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI NtUserInjectGenericHidInput( HANDLE device, const void *report, ULONG size )
{
    FIXME( "(%p, %p, %u) stub\n", device, report, size );
    RtlSetLastWin32Error( ERROR_INVALID_HANDLE );
    return FALSE;
}

BOOL WINAPI NtUserInjectGesture( HWND hwnd, ULONG id, ULONG flags, ULONG count, const void *info )
{
    FIXME( "(%p, %u, %#x, %u, %p) stub\n", hwnd, id, flags, count, info );
    RtlSetLastWin32Error( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI NtUserInjectKeyboardInput( const void *inputs, UINT count )
{
    FIXME( "(%p, %u) stub\n", inputs, count );
    if (count && !inputs)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserInjectMouseInput( const void *inputs, UINT count )
{
    FIXME( "(%p, %u) stub\n", inputs, count );
    if (count && !inputs)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserInjectPointerInput( HANDLE device, const void *info, UINT count )
{
    FIXME( "(%p, %p, %u) stub\n", device, info, count );
    if (!device || (count && !info))
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserInjectTouchInput( UINT count, const void *contacts )
{
    FIXME( "(%u, %p) stub\n", count, contacts );
    if (count && !contacts)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserInjectTouchpadAction( const void *action, ULONG size )
{
    FIXME( "(%p, %u) stub\n", action, size );
    return FALSE;
}

BOOL WINAPI NtUserInteractiveControlQueryUsage( ULONG dev_id, ULONG page, ULONG usage, void *val, ULONG size )
{
    FIXME( "(%u, %#x, %#x, %p, %u) stub\n", dev_id, page, usage, val, size );
    return FALSE;
}

BOOL WINAPI NtUserInternalStartMoveSize( HWND hwnd, LONG x, LONG y, UINT flags )
{
    FIXME( "(%p, %d, %d, %#x) stub\n", hwnd, x, y, flags );
    return FALSE;
}

INT WINAPI NtUserInternalToUnicode( UINT vkey, UINT scancode, const BYTE *state,
                                    WCHAR *buf, INT buf_len, UINT flags )
{
    TRACE( "(%#x, %#x, %p, %p, %d, %#x)\n", vkey, scancode, state, buf, buf_len, flags );
    return NtUserToUnicodeEx( vkey, scancode, state, buf, buf_len, flags, NtUserGetKeyboardLayout( 0 ) );
}

BOOL WINAPI NtUserIsInterceptWindow( HWND hwnd, BOOL *is_intercept )
{
    TRACE( "(%p, %p)\n", hwnd, is_intercept );
    if (!is_window( hwnd ) || !is_intercept)
    {
        RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *is_intercept = FALSE;
    return TRUE;
}

BOOL WINAPI NtUserIsQueueAttached( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI NtUserIsResizeLayoutSynchronizationEnabled( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd )) return FALSE;
    return NtModerncoreIsResizeLayoutSynchronizationEnabled( hwnd, 0 );
}

BOOL WINAPI NtUserIsWindowBroadcastingDpiToChildren( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return FALSE;
}

BOOL WINAPI NtUserIsWindowGDIScaledDpiMessageEnabled( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    return FALSE;
}

BOOL WINAPI NtUserLW_LoadFonts( BOOL remote )
{
    TRACE( "(%d)\n", remote );
    return TRUE;
}

BOOL WINAPI NtUserLayoutCompleted( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserLinkDpiCursor( HCURSOR cursor, HCURSOR dpi_cursor, UINT dpi )
{
    TRACE( "(%p, %p, %u)\n", cursor, dpi_cursor, dpi );
    return !!cursor;
}

BOOL WINAPI NtUserLoadCursorsAndIcons( void )
{
    TRACE( "()\n" );
    return TRUE;
}

HKL WINAPI NtUserLoadKeyboardLayoutEx( HANDLE file, ULONG off_table, void *tables, HKL hkl,
                                       const UNICODE_STRING *pwsz_klid, ULONG klid, ULONG flags, ULONG arg8 )
{
    FIXME( "(%p, %#x, %p, %p, %p, %#x, %#x, %#x) stub\n",
           file, off_table, tables, hkl, pwsz_klid, klid, flags, arg8 );
    return NtUserGetKeyboardLayout( 0 );
}

BOOL WINAPI NtUserLoadUserApiHook( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI NtUserLockCursor( BOOL lock )
{
    TRACE( "(%d)\n", lock );
    return TRUE;
}

BOOL WINAPI NtUserLockSetForegroundWindow( UINT lock_code )
{
    TRACE( "(%u)\n", lock_code );
    if (lock_code == LSFW_LOCK)
    {
        pthread_mutex_lock( &user_ext_lock );
        lock_set_foreground = TRUE;
        pthread_mutex_unlock( &user_ext_lock );
        return TRUE;
    }
    if (lock_code == LSFW_UNLOCK)
    {
        pthread_mutex_lock( &user_ext_lock );
        lock_set_foreground = FALSE;
        pthread_mutex_unlock( &user_ext_lock );
        return TRUE;
    }
    RtlSetLastWin32Error( ERROR_INVALID_PARAMETER );
    return FALSE;
}

BOOL WINAPI NtUserLockWorkStation( void )
{
    FIXME( "() stub\n" );
    return TRUE;
}

static BOOL scale_point_for_window( HWND hwnd, POINT *pt, BOOL logical_to_physical )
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
        if (logical_to_physical)
        {
            pt->x = muldiv( pt->x, sys_dpi, win_dpi );
            pt->y = muldiv( pt->y, sys_dpi, win_dpi );
        }
        else
        {
            pt->x = muldiv( pt->x, win_dpi, sys_dpi );
            pt->y = muldiv( pt->y, win_dpi, sys_dpi );
        }
    }
    return TRUE;
}

BOOL WINAPI NtUserLogicalToPhysicalDpiPointForWindow( HWND hwnd, POINT *pt )
{
    TRACE( "(%p, %p)\n", hwnd, pt );
    return scale_point_for_window( hwnd, pt, TRUE );
}

BOOL WINAPI NtUserLogicalToPhysicalPoint( HWND hwnd, POINT *pt )
{
    TRACE( "(%p, %p)\n", hwnd, pt );
    return scale_point_for_window( hwnd, pt, TRUE );
}

BOOL WINAPI NtUserMNDragLeave( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtUserMNDragOver( const POINT *pt, void *drag_info )
{
    FIXME( "(%p, %p) stub\n", pt, drag_info );
    return FALSE;
}

BOOL WINAPI NtUserMagControl( ULONG cmd, void *data )
{
    FIXME( "(%u, %p) stub\n", cmd, data );
    return FALSE;
}

BOOL WINAPI NtUserMagGetContextInformation( HWND hwnd, ULONG type, void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, type, buf, size );
    return FALSE;
}

BOOL WINAPI NtUserMagSetContextInformation( HWND hwnd, ULONG type, const void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", hwnd, type, buf, size );
    return FALSE;
}

void * WINAPI NtUserMapDesktopObject( HANDLE handle )
{
    FIXME( "(%p) stub\n", handle );
    return NULL;
}

BOOL WINAPI NtUserMarkWindowForRawMouse( HWND hwnd )
{
    TRACE( "(%p)\n", hwnd );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

NTSTATUS WINAPI NtUserMinInitialize( void *params )
{
    TRACE( "(%p)\n", params );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserMinMaximize( HWND hwnd, UINT cmd, BOOL keep_hidden )
{
    TRACE( "(%p, %u, %d)\n", hwnd, cmd, keep_hidden );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return NtUserShowWindow( hwnd, cmd );
}

BOOL WINAPI NtUserModifyWindowTouchCapability( HWND hwnd, ULONG flags, BOOL enable )
{
    TRACE( "(%p, %#x, %d)\n", hwnd, flags, enable );
    if (!is_window( hwnd ))
    {
        RtlSetLastWin32Error( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtUserNavigateFocus( HWND hwnd, ULONG flags )
{
    TRACE( "(%p, %#x)\n", hwnd, flags );
    return TRUE;
}

BOOL WINAPI NtUserNlsKbdSendIMENotification( ULONG arg1, ULONG arg2 )
{
    TRACE( "(%#x, %#x)\n", arg1, arg2 );
    return TRUE;
}

BOOL WINAPI NtUserNotifyOverlayWindow( HWND hwnd, BOOL enable )
{
    TRACE( "(%p, %d)\n", hwnd, enable );
    return TRUE;
}

NTSTATUS WINAPI NtUserNotifyProcessCreate( DWORD pid, DWORD parent_tid, ULONG_PTR data, ULONG flags )
{
    TRACE( "(%#x, %#x, %#lx, %#x)\n", pid, parent_tid, (unsigned long)data, flags );
    return STATUS_SUCCESS;
}

BOOL WINAPI NtUserPaintDesktop( HDC hdc )
{
    RECT rect;
    HBRUSH brush, old_brush;

    TRACE( "(%p)\n", hdc );
    if (!hdc) return FALSE;
    rect.left = 0;
    rect.top = 0;
    rect.right = NtUserGetSystemMetricsForDpi( SM_CXSCREEN, 96 );
    rect.bottom = NtUserGetSystemMetricsForDpi( SM_CYSCREEN, 96 );
    brush = NtUserGetSysColorBrush( COLOR_DESKTOP );
    old_brush = brush ? NtGdiSelectBrush( hdc, brush ) : NULL;
    NtGdiPatBlt( hdc, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, PATCOPY );
    if (old_brush) NtGdiSelectBrush( hdc, old_brush );
    return TRUE;
}

BOOL WINAPI NtUserPaintMenuBar( HWND hwnd, HDC hdc, INT left, INT width, INT top, BOOL active )
{
    FIXME( "(%p, %p, %d, %d, %d, %d) stub\n", hwnd, hdc, left, width, top, active );
    if (!is_window( hwnd ) || !hdc) return FALSE;
    return TRUE;
}

BOOL WINAPI NtUserPaintMonitor( HMONITOR monitor, HDC hdc, const RECT *clip )
{
    TRACE( "(%p, %p, %p)\n", monitor, hdc, clip );
    if (!hdc) return FALSE;
    return NtUserPaintDesktop( hdc );
}
