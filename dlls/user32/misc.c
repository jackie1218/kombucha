/*
 * Misc USER functions
 *
 * Copyright 1995 Thomas Sandford
 * Copyright 1997 Marcus Meissner
 * Copyright 1998 Turchanov Sergey
 * Copyright 2019 Micah N Gorrell for CodeWeavers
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
#include "wine/windef16.h"
#include "winbase.h"
#include "wingdi.h"
#include "controls.h"
#include "imm.h"
#include "user_private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(win);

BOOL WINAPI ImmSetActiveContext(HWND, HIMC, BOOL);

#define IMM_INIT_MAGIC 0x19650412
static LRESULT (WINAPI *imm_ime_wnd_proc)( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, BOOL ansi);

/* USER signal proc flags and codes */
/* See UserSignalProc for comments */
#define USIG_FLAGS_WIN32          0x0001
#define USIG_FLAGS_GUI            0x0002
#define USIG_FLAGS_FEEDBACK       0x0004
#define USIG_FLAGS_FAULT          0x0008

#define USIG_DLL_UNLOAD_WIN16     0x0001
#define USIG_DLL_UNLOAD_WIN32     0x0002
#define USIG_FAULT_DIALOG_PUSH    0x0003
#define USIG_FAULT_DIALOG_POP     0x0004
#define USIG_DLL_UNLOAD_ORPHANS   0x0005
#define USIG_THREAD_INIT          0x0010
#define USIG_THREAD_EXIT          0x0020
#define USIG_PROCESS_CREATE       0x0100
#define USIG_PROCESS_INIT         0x0200
#define USIG_PROCESS_EXIT         0x0300
#define USIG_PROCESS_DESTROY      0x0400
#define USIG_PROCESS_RUNNING      0x0500
#define USIG_PROCESS_LOADED       0x0600

/***********************************************************************
 *		SignalProc32 (USER.391)
 *		UserSignalProc (USER32.@)
 *
 * The exact meaning of the USER signals is undocumented, but this
 * should cover the basic idea:
 *
 * USIG_DLL_UNLOAD_WIN16
 *     This is sent when a 16-bit module is unloaded.
 *
 * USIG_DLL_UNLOAD_WIN32
 *     This is sent when a 32-bit module is unloaded.
 *
 * USIG_DLL_UNLOAD_ORPHANS
 *     This is sent after the last Win3.1 module is unloaded,
 *     to allow removal of orphaned menus.
 *
 * USIG_FAULT_DIALOG_PUSH
 * USIG_FAULT_DIALOG_POP
 *     These are called to allow USER to prepare for displaying a
 *     fault dialog, even though the fault might have happened while
 *     inside a USER critical section.
 *
 * USIG_THREAD_INIT
 *     This is called from the context of a new thread, as soon as it
 *     has started to run.
 *
 * USIG_THREAD_EXIT
 *     This is called, still in its context, just before a thread is
 *     about to terminate.
 *
 * USIG_PROCESS_CREATE
 *     This is called, in the parent process context, after a new process
 *     has been created.
 *
 * USIG_PROCESS_INIT
 *     This is called in the new process context, just after the main thread
 *     has started execution (after the main thread's USIG_THREAD_INIT has
 *     been sent).
 *
 * USIG_PROCESS_LOADED
 *     This is called after the executable file has been loaded into the
 *     new process context.
 *
 * USIG_PROCESS_RUNNING
 *     This is called immediately before the main entry point is called.
 *
 * USIG_PROCESS_EXIT
 *     This is called in the context of a process that is about to
 *     terminate (but before the last thread's USIG_THREAD_EXIT has
 *     been sent).
 *
 * USIG_PROCESS_DESTROY
 *     This is called after a process has terminated.
 *
 *
 * The meaning of the dwFlags bits is as follows:
 *
 * USIG_FLAGS_WIN32
 *     Current process is 32-bit.
 *
 * USIG_FLAGS_GUI
 *     Current process is a (Win32) GUI process.
 *
 * USIG_FLAGS_FEEDBACK
 *     Current process needs 'feedback' (determined from the STARTUPINFO
 *     flags STARTF_FORCEONFEEDBACK / STARTF_FORCEOFFFEEDBACK).
 *
 * USIG_FLAGS_FAULT
 *     The signal is being sent due to a fault.
 */
WORD WINAPI UserSignalProc( UINT uCode, DWORD dwThreadOrProcessID,
                            DWORD dwFlags, HMODULE16 hModule )
{
    FIXME("(%04x, %08lx, %04lx, %04x)\n",
          uCode, dwThreadOrProcessID, dwFlags, hModule );
    /* FIXME: Should chain to GdiSignalProc now. */
    return 0;
}


/**********************************************************************
 * SetLastErrorEx [USER32.@]
 *
 * Sets the last-error code.
 *
 * RETURNS
 *    None.
 */
void WINAPI SetLastErrorEx(
    DWORD error, /* [in] Per-thread error code */
    DWORD type)  /* [in] Error type */
{
    TRACE("(0x%08lx, 0x%08lx)\n", error,type);
    switch(type) {
        case 0:
            break;
        case SLE_ERROR:
        case SLE_MINORERROR:
        case SLE_WARNING:
            /* Fall through for now */
        default:
            FIXME("(error=%08lx, type=%08lx): Unhandled type\n", error,type);
            break;
    }
    SetLastError( error );
}

/******************************************************************************
 * GetAltTabInfoA [USER32.@]
 */
BOOL WINAPI GetAltTabInfoA(HWND hwnd, int iItem, PALTTABINFO pati, LPSTR pszItemText, UINT cchItemText)
{
    FIXME("(%p, 0x%08x, %p, %p, 0x%08x)\n", hwnd, iItem, pati, pszItemText, cchItemText);
    return FALSE;
}

/******************************************************************************
 * GetAltTabInfoW [USER32.@]
 */
BOOL WINAPI GetAltTabInfoW(HWND hwnd, int iItem, PALTTABINFO pati, LPWSTR pszItemText, UINT cchItemText)
{
    FIXME("(%p, 0x%08x, %p, %p, 0x%08x)\n", hwnd, iItem, pati, pszItemText, cchItemText);
    return FALSE;
}

/******************************************************************************
 * SetDebugErrorLevel [USER32.@]
 * Sets the minimum error level for generating debugging events
 *
 * PARAMS
 *    dwLevel [I] Debugging error level
 *
 * RETURNS
 *    Nothing.
 */
VOID WINAPI SetDebugErrorLevel( DWORD dwLevel )
{
    FIXME("(%ld): stub\n", dwLevel);
}


/***********************************************************************
 *		SetWindowStationUser (USER32.@)
 */
DWORD WINAPI SetWindowStationUser( HWINSTA hwinsta, PLUID luid, PSID sid, DWORD sid_len )
{
    FIXME("(%p,%p,%p,%lu),stub!\n", hwinsta, luid, sid, sid_len);
    return 1;
}

/***********************************************************************
 *		RegisterLogonProcess (USER32.@)
 */
DWORD WINAPI RegisterLogonProcess(HANDLE hprocess,BOOL x)
{
    FIXME("(%p,%d),stub!\n",hprocess,x);
    return 1;
}

/***********************************************************************
 *		SetLogonNotifyWindow (USER32.@)
 */
DWORD WINAPI SetLogonNotifyWindow(HWINSTA hwinsta,HWND hwnd)
{
    FIXME("(%p,%p),stub!\n",hwinsta,hwnd);
    return 1;
}

/***********************************************************************
 *		RegisterSystemThread (USER32.@)
 */
void WINAPI RegisterSystemThread(DWORD flags, DWORD reserved)
{
    FIXME("(%08lx, %08lx)\n", flags, reserved);
}

/***********************************************************************
 *           RegisterShellHookWindow			[USER32.@]
 */
BOOL WINAPI RegisterShellHookWindow(HWND hWnd)
{
    FIXME("(%p): stub\n", hWnd);
    return FALSE;
}


/***********************************************************************
 *           DeregisterShellHookWindow			[USER32.@]
 */
BOOL WINAPI DeregisterShellHookWindow(HWND hWnd)
{
    FIXME("(%p): stub\n", hWnd);
    return FALSE;
}


/***********************************************************************
 *           RegisterTasklist   			[USER32.@]
 */
DWORD WINAPI RegisterTasklist (DWORD x)
{
    FIXME("0x%08lx\n",x);
    return TRUE;
}

/***********************************************************************
 *           GetAppCompatFlags   (USER32.@)
 */
DWORD WINAPI GetAppCompatFlags( HTASK hTask, DWORD flags )
{
    FIXME("(%p, %#lx) stub\n", hTask, flags);
    return 0;
}

/***********************************************************************
 *           GetAppCompatFlags2   (USER32.@)
 */
DWORD WINAPI GetAppCompatFlags2( HTASK hTask )
{
    FIXME("(%p) stub\n", hTask);
    return 0;
}


/***********************************************************************
 *           AlignRects   (USER32.@)
 */
BOOL WINAPI AlignRects(LPRECT rect, DWORD b, DWORD c, DWORD d)
{
    FIXME("(%p, %ld, %ld, %ld): stub\n", rect, b, c, d);
    if (rect)
        FIXME("rect: %s\n", wine_dbgstr_rect(rect));
    /* Calls OffsetRect */
    return FALSE;
}


/***********************************************************************
 *		LoadLocalFonts (USER32.@)
 */
VOID WINAPI LoadLocalFonts(VOID)
{
    /* are loaded. */
    return;
}


/***********************************************************************
 *		User32InitializeImmEntryTable
 */
BOOL WINAPI User32InitializeImmEntryTable(DWORD magic)
{
    HMODULE imm32 = GetModuleHandleW(L"imm32.dll");

    TRACE("(%lx)\n", magic);

    if (!imm32 || magic != IMM_INIT_MAGIC)
        return FALSE;

    if (imm_ime_wnd_proc)
        return TRUE;

    /* this part is not compatible with native imm32.dll */
    imm_ime_wnd_proc = (void*)GetProcAddress(imm32, "__wine_ime_wnd_proc");
    if (!imm_ime_wnd_proc)
        FIXME("native imm32.dll not supported\n");
    return TRUE;
}

/**********************************************************************
 * WINNLSGetIMEHotkey [USER32.@]
 *
 */
UINT WINAPI WINNLSGetIMEHotkey(HWND hwnd)
{
    FIXME("hwnd %p: stub!\n", hwnd);
    return 0; /* unknown */
}

/**********************************************************************
 * WINNLSEnableIME [USER32.@]
 *
 */
BOOL WINAPI WINNLSEnableIME(HWND hwnd, BOOL enable)
{
    FIXME("hwnd %p enable %d: stub!\n", hwnd, enable);
    return TRUE; /* success (?) */
}

/**********************************************************************
 * WINNLSGetEnableStatus [USER32.@]
 *
 */
BOOL WINAPI WINNLSGetEnableStatus(HWND hwnd)
{
    FIXME("hwnd %p: stub!\n", hwnd);
    return TRUE; /* success (?) */
}

/**********************************************************************
 * SendIMEMessageExA [USER32.@]
 *
 */
LRESULT WINAPI SendIMEMessageExA(HWND hwnd, LPARAM lparam)
{
  FIXME("(%p,%Ix): stub\n", hwnd, lparam);
  SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
  return 0;
}

/**********************************************************************
 * SendIMEMessageExW [USER32.@]
 *
 */
LRESULT WINAPI SendIMEMessageExW(HWND hwnd, LPARAM lparam)
{
  FIXME("(%p,%Ix): stub\n", hwnd, lparam);
  SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
  return 0;
}

/**********************************************************************
 * DisableProcessWindowsGhosting [USER32.@]
 *
 */
VOID WINAPI DisableProcessWindowsGhosting(VOID)
{
  FIXME(": stub\n");
  SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
  return;
}

/**********************************************************************
 * UserHandleGrantAccess [USER32.@]
 *
 */
BOOL WINAPI UserHandleGrantAccess(HANDLE handle, HANDLE job, BOOL grant)
{
    FIXME("(%p,%p,%d): stub\n", handle, job, grant);
    return TRUE;
}

/**********************************************************************
 * RegisterPowerSettingNotification [USER32.@]
 */
HPOWERNOTIFY WINAPI RegisterPowerSettingNotification(HANDLE recipient, const GUID *guid, DWORD flags)
{
    FIXME("(%p,%s,%lx): stub\n", recipient, debugstr_guid(guid), flags);
    return (HPOWERNOTIFY)0xdeadbeef;
}

/**********************************************************************
 * UnregisterPowerSettingNotification [USER32.@]
 */
BOOL WINAPI UnregisterPowerSettingNotification(HPOWERNOTIFY handle)
{
    FIXME("(%p): stub\n", handle);
    return TRUE;
}

/**********************************************************************
 * RegisterSuspendResumeNotification (USER32.@)
 */
HPOWERNOTIFY WINAPI RegisterSuspendResumeNotification(HANDLE recipient, DWORD flags)
{
    FIXME("%p, %#lx: stub.\n", recipient, flags);
    return (HPOWERNOTIFY)0xdeadbeef;
}

/**********************************************************************
 * UnregisterSuspendResumeNotification (USER32.@)
 */
BOOL WINAPI UnregisterSuspendResumeNotification(HPOWERNOTIFY handle)
{
    FIXME("%p: stub.\n", handle);
    return TRUE;
}

/**********************************************************************
 * IsImmersiveProcess [USER32.@]
 */
BOOL WINAPI IsImmersiveProcess( HANDLE process )
{
    FIXME("(%p): stub\n", process);
    return FALSE;
}

/**********************************************************************
 * IsWindowRedirectedForPrint [USER32.@]
 */
BOOL WINAPI IsWindowRedirectedForPrint( HWND hwnd )
{
    FIXME("(%p): stub\n", hwnd);
    return FALSE;
}

/**********************************************************************
 * RegisterPointerDeviceNotifications [USER32.@]
 */
BOOL WINAPI RegisterPointerDeviceNotifications(HWND hwnd, BOOL notifyrange)
{
    FIXME("(%p %d): stub\n", hwnd, notifyrange);
    return TRUE;
}

/**********************************************************************
 * GetPointerDevices [USER32.@]
 */
BOOL WINAPI GetPointerDevices(UINT32 *device_count, POINTER_DEVICE_INFO *devices)
{
    FIXME("(%p %p): partial stub\n", device_count, devices);

    if (!device_count)
        return FALSE;

    if (devices)
        return FALSE;

    *device_count = 0;
    return TRUE;
}

/**********************************************************************
 * RegisterTouchHitTestingWindow [USER32.@]
 */
BOOL WINAPI RegisterTouchHitTestingWindow(HWND hwnd, ULONG value)
{
    FIXME("(%p %ld): stub\n", hwnd, value);
    return TRUE;
}

/**********************************************************************
 * EvaluateProximityToRect [USER32.@]
 */
BOOL WINAPI EvaluateProximityToRect(const RECT *box,
                                    const TOUCH_HIT_TESTING_INPUT *input,
                                    TOUCH_HIT_TESTING_PROXIMITY_EVALUATION *proximity)
{
    FIXME("(%p,%p,%p): stub\n", box, input, proximity);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/**********************************************************************
 * PackTouchHitTestingProximityEvaluation [USER32.@]
 */
LRESULT WINAPI PackTouchHitTestingProximityEvaluation(const TOUCH_HIT_TESTING_INPUT *input,
                                                      const TOUCH_HIT_TESTING_PROXIMITY_EVALUATION *proximity)
{
    FIXME("(%p,%p): stub\n", input, proximity);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI GetPointerInfo(UINT32 id, POINTER_INFO *info)
{
    UINT32 count = 1;

    TRACE( "id %d, info %p\n", id, info );

    return NtUserGetPointerInfoList( id, PT_POINTER, 0, 0, sizeof(*info), &count, &count, info );
}

BOOL WINAPI GetPointerInfoHistory( UINT32 id, UINT32 *count, POINTER_INFO *info )
{
    UINT32 pointers = 1;

    TRACE( "id %u, count %p, info %p\n", id, count, info );

    return NtUserGetPointerInfoList( id, PT_POINTER, 0, 0, sizeof(*info), count, &pointers, info );
}

BOOL WINAPI GetPointerFrameInfo( UINT32 id, UINT32 *count, POINTER_INFO *info )
{
    UINT32 entries = 1;

    TRACE( "id %u, count %p, info %p\n", id, count, info );

    return NtUserGetPointerInfoList( id, PT_POINTER, 0, 0, sizeof(*info), &entries, count, info );
}

BOOL WINAPI GetPointerFrameInfoHistory( UINT32 id, UINT32 *entries, UINT32 *pointers, POINTER_INFO *info )
{
    TRACE( "id %u, entries %p, pointers %p, info %p\n", id, entries, pointers, info );

    return NtUserGetPointerInfoList( id, PT_POINTER, 0, 0, sizeof(*info), entries, pointers, info );
}

LRESULT WINAPI ImeWndProcA( HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam )
{
    if (!imm_ime_wnd_proc) return DefWindowProcA(hwnd, msg, wParam, lParam);
    return imm_ime_wnd_proc( hwnd, msg, wParam, lParam, TRUE );
}

LRESULT WINAPI ImeWndProcW( HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam )
{
    if (!imm_ime_wnd_proc) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return imm_ime_wnd_proc( hwnd, msg, wParam, lParam, FALSE );
}

/***********************************************************************
 *           DeferWindowPosAndBand   (USER32.@)
 */
HDWP WINAPI DeferWindowPosAndBand( HDWP hdwp, HWND hwnd, HWND after, INT x, INT y,
                                   INT cx, INT cy, UINT flags, UINT band )
{
    return NtUserDeferWindowPosAndBand( hdwp, hwnd, after, x, y, cx, cy, flags, band, 1 );
}

/***********************************************************************
 *           CreateWindowInBand   (USER32.@)
 */
HWND WINAPI CreateWindowInBand( DWORD ex_style, LPCWSTR class_name, LPCWSTR window_name,
                                DWORD style, INT x, INT y, INT width, INT height,
                                HWND parent, HMENU menu, HINSTANCE instance, LPVOID param,
                                DWORD band )
{
    TRACE( "band %lu\n", band );
    return CreateWindowExW( ex_style, class_name, window_name, style, x, y, width, height,
                            parent, menu, instance, param );
}

/***********************************************************************
 *           CreateWindowInBandEx   (USER32.@)
 */
HWND WINAPI CreateWindowInBandEx( DWORD ex_style, LPCWSTR class_name, LPCWSTR window_name,
                                  DWORD style, INT x, INT y, INT width, INT height,
                                  HWND parent, HMENU menu, HINSTANCE instance, LPVOID param,
                                  DWORD band, DWORD flags )
{
    TRACE( "band %lu, flags %#lx\n", band, flags );
    return CreateWindowExW( ex_style, class_name, window_name, style, x, y, width, height,
                            parent, menu, instance, param );
}

/***********************************************************************
 *           GetWindowCompositionAttribute   (USER32.@)
 */
BOOL WINAPI GetWindowCompositionAttribute( HWND hwnd, struct ntuser_window_composition_attrib_data *data )
{
    return NtUserGetWindowCompositionAttribute( hwnd, data );
}

/***********************************************************************
 *           SetWindowCompositionAttribute   (USER32.@)
 */
BOOL WINAPI SetWindowCompositionAttribute( HWND hwnd, const struct ntuser_window_composition_attrib_data *data )
{
    return NtUserSetWindowCompositionAttribute( hwnd, data );
}

/***********************************************************************
 *           GetWindowProcessHandle   (USER32.@)
 */
HANDLE WINAPI GetWindowProcessHandle( HWND hwnd, ACCESS_MASK access )
{
    return NtUserGetWindowProcessHandle( hwnd, access );
}

/***********************************************************************
 *           GetWindowBand   (USER32.@)
 */
BOOL WINAPI GetWindowBand( HWND hwnd, DWORD *band )
{
    return NtUserGetWindowBand( hwnd, band );
}

static const WCHAR dlg_dpi_propW[] = L"__wine_dialog_dpi_behavior";
static const WCHAR dlg_ctrl_dpi_propW[] = L"__wine_dialog_ctrl_dpi_behavior";

/***********************************************************************
 *           GetDialogControlDpiChangeBehavior   (USER32.@)
 */
DWORD WINAPI GetDialogControlDpiChangeBehavior( HWND hwnd )
{
    if (!IsWindow( hwnd ))
    {
        SetLastError( ERROR_INVALID_WINDOW_HANDLE );
        return 0;
    }
    return (DWORD)(ULONG_PTR)GetPropW( hwnd, dlg_ctrl_dpi_propW );
}

/***********************************************************************
 *           SetDialogControlDpiChangeBehavior   (USER32.@)
 */
BOOL WINAPI SetDialogControlDpiChangeBehavior( HWND hwnd, DWORD mask, DWORD values )
{
    DWORD cur;

    if (!IsWindow( hwnd ))
    {
        SetLastError( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    cur = (DWORD)(ULONG_PTR)GetPropW( hwnd, dlg_ctrl_dpi_propW );
    cur = (cur & ~mask) | (values & mask);
    return SetPropW( hwnd, dlg_ctrl_dpi_propW, ULongToHandle( cur ));
}

/***********************************************************************
 *           GetDialogDpiChangeBehavior   (USER32.@)
 */
DWORD WINAPI GetDialogDpiChangeBehavior( HWND hdlg )
{
    if (!IsWindow( hdlg ))
    {
        SetLastError( ERROR_INVALID_WINDOW_HANDLE );
        return 0;
    }
    return (DWORD)(ULONG_PTR)GetPropW( hdlg, dlg_dpi_propW );
}

/***********************************************************************
 *           SetDialogDpiChangeBehavior   (USER32.@)
 */
BOOL WINAPI SetDialogDpiChangeBehavior( HWND hdlg, DWORD mask, DWORD values )
{
    DWORD cur;

    if (!IsWindow( hdlg ))
    {
        SetLastError( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    cur = (DWORD)(ULONG_PTR)GetPropW( hdlg, dlg_dpi_propW );
    cur = (cur & ~mask) | (values & mask);
    return SetPropW( hdlg, dlg_dpi_propW, ULongToHandle( cur ));
}

/***********************************************************************
 *           MB_GetString   (USER32.@)
 */
LPCWSTR WINAPI MB_GetString( UINT id )
{
    static const WCHAR * const labels[] =
    {
        L"OK", L"Cancel", L"&Abort", L"&Retry", L"&Ignore",
        L"&Yes", L"&No", L"&Close", L"Help", L"&Try Again", L"&Continue"
    };
    if (id < ARRAY_SIZE( labels )) return labels[id];
    return NULL;
}

/***********************************************************************
 *           IsWindowInDestroy   (USER32.@)
 */
BOOL WINAPI IsWindowInDestroy( HWND hwnd )
{
    return FALSE;
}

/***********************************************************************
 *           IsWow64Message   (USER32.@)
 */
BOOL WINAPI IsWow64Message(void)
{
    return FALSE;
}

/***********************************************************************
 *           IsThreadDesktopComposited   (USER32.@)
 */
BOOL WINAPI IsThreadDesktopComposited(void)
{
    return TRUE;
}

/***********************************************************************
 *           IsInDesktopWindowBand   (USER32.@)
 */
BOOL WINAPI IsInDesktopWindowBand(void)
{
    return TRUE;
}

/***********************************************************************
 *           IsThreadMessageQueueAttached   (USER32.@)
 */
BOOL WINAPI IsThreadMessageQueueAttached( DWORD tid )
{
    return FALSE;
}

/***********************************************************************
 *           IsThreadTSFEventAware   (USER32.@)
 */
BOOL WINAPI IsThreadTSFEventAware( DWORD tid )
{
    return FALSE;
}

/***********************************************************************
 *           MakeThreadTSFEventAware   (USER32.@)
 */
BOOL WINAPI MakeThreadTSFEventAware( DWORD tid )
{
    return TRUE;
}

/***********************************************************************
 *           RemoveThreadTSFEventAwareness   (USER32.@)
 */
BOOL WINAPI RemoveThreadTSFEventAwareness( DWORD tid )
{
    return TRUE;
}

/***********************************************************************
 *           AllowForegroundActivation   (USER32.@)
 */
BOOL WINAPI AllowForegroundActivation(void)
{
    return TRUE;
}

/***********************************************************************
 *           CancelShutdown   (USER32.@)
 */
BOOL WINAPI CancelShutdown(void)
{
    SetLastError( ERROR_ACCESS_DENIED );
    return FALSE;
}

/***********************************************************************
 *           CheckBannedOneCoreTransformApi   (USER32.@)
 */
BOOL WINAPI CheckBannedOneCoreTransformApi( DWORD arg )
{
    return FALSE;
}

/***********************************************************************
 *           GetCurrentMonitorTopologyId   (USER32.@)
 */
DWORD WINAPI GetCurrentMonitorTopologyId(void)
{
    return 1;
}

/***********************************************************************
 *           SkipPointerFrameMessages   (USER32.@)
 */
BOOL WINAPI SkipPointerFrameMessages( UINT32 pointer_id )
{
    return TRUE;
}

/***********************************************************************
 *           TranslateMessageEx   (USER32.@)
 */
BOOL WINAPI TranslateMessageEx( const MSG *msg, UINT flags )
{
    return NtUserTranslateMessage( msg, flags );
}

/***********************************************************************
 *           EndTask   (USER32.@)
 */
BOOL WINAPI EndTask( HWND hwnd, BOOL shutdown, BOOL force )
{
    if (!IsWindow( hwnd ))
    {
        SetLastError( ERROR_INVALID_WINDOW_HANDLE );
        return FALSE;
    }
    PostMessageW( hwnd, WM_CLOSE, 0, 0 );
    return TRUE;
}

/***********************************************************************
 *           DrawFrame   (USER32.@)
 */
BOOL WINAPI DrawFrame( HDC hdc, RECT *rect, INT width, DWORD type )
{
    if (!hdc || !rect) return FALSE;
    return FrameRect( hdc, rect, GetStockObject( BLACK_BRUSH ));
}

/***********************************************************************
 *           ClientThreadSetup   (USER32.@)
 */
BOOL WINAPI ClientThreadSetup(void)
{
    return TRUE;
}

/***********************************************************************
 *           LoadRemoteFonts   (USER32.@)
 */
BOOL WINAPI LoadRemoteFonts(void)
{
    return TRUE;
}

/***********************************************************************
 *           UpdatePerUserSystemParameters   (USER32.@)
 */
BOOL WINAPI UpdatePerUserSystemParameters( DWORD flags )
{
    return TRUE;
}

/***********************************************************************
 *           CliImmSetHotKey   (USER32.@)
 */
BOOL WINAPI CliImmSetHotKey( DWORD id, UINT mod, UINT vk, HKL hkl )
{
    return TRUE;
}

/***********************************************************************
 *           DdeGetQualityOfService   (USER32.@)
 */
BOOL WINAPI DdeGetQualityOfService( HWND hwnd, HWND client, SECURITY_QUALITY_OF_SERVICE *qos )
{
    if (!qos)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    qos->Length = sizeof(*qos);
    qos->ImpersonationLevel = SecurityImpersonation;
    qos->ContextTrackingMode = SECURITY_DYNAMIC_TRACKING;
    qos->EffectiveOnly = TRUE;
    return TRUE;
}

/***********************************************************************
 *           QuerySendMessage   (USER32.@)
 */
BOOL WINAPI QuerySendMessage( DWORD arg1, DWORD arg2, DWORD arg3, DWORD arg4 )
{
    return FALSE;
}

/***********************************************************************
 *           SetCursorContents   (USER32.@)
 */
BOOL WINAPI SetCursorContents( HCURSOR cursor, HCURSOR new_cursor )
{
    if (!cursor || !new_cursor)
    {
        SetLastError( ERROR_INVALID_CURSOR_HANDLE );
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           MBToWCSEx   (USER32.@)
 */
INT WINAPI MBToWCSEx( WORD codepage, LPCSTR src, INT srclen, LPWSTR *dst, INT dstlen, BOOL alloc )
{
    UINT cp = codepage ? codepage : CP_ACP;
    INT len;

    if (!src || !dst) return 0;
    if (srclen == -1) srclen = strlen( src ) + 1;
    if (alloc)
    {
        len = MultiByteToWideChar( cp, 0, src, srclen, NULL, 0 );
        if (!len) return 0;
        if (!(*dst = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) ))) return 0;
        return MultiByteToWideChar( cp, 0, src, srclen, *dst, len );
    }
    return MultiByteToWideChar( cp, 0, src, srclen, *dst, dstlen );
}

/***********************************************************************
 *           WCSToMBEx   (USER32.@)
 */
INT WINAPI WCSToMBEx( WORD codepage, LPCWSTR src, INT srclen, LPSTR *dst, INT dstlen, BOOL alloc )
{
    UINT cp = codepage ? codepage : CP_ACP;
    INT len;

    if (!src || !dst) return 0;
    if (srclen == -1) srclen = lstrlenW( src ) + 1;
    if (alloc)
    {
        len = WideCharToMultiByte( cp, 0, src, srclen, NULL, 0, NULL, NULL );
        if (!len) return 0;
        if (!(*dst = HeapAlloc( GetProcessHeap(), 0, len ))) return 0;
        return WideCharToMultiByte( cp, 0, src, srclen, *dst, len, NULL, NULL );
    }
    return WideCharToMultiByte( cp, 0, src, srclen, *dst, dstlen, NULL, NULL );
}

/***********************************************************************
 *           MenuWindowProcA   (USER32.@)
 */
LRESULT WINAPI MenuWindowProcA( HWND hwnd, HWND owner, UINT msg, WPARAM wparam, LPARAM lparam )
{
    return DefWindowProcA( hwnd, msg, wparam, lparam );
}

/***********************************************************************
 *           MenuWindowProcW   (USER32.@)
 */
LRESULT WINAPI MenuWindowProcW( HWND hwnd, HWND owner, UINT msg, WPARAM wparam, LPARAM lparam )
{
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

/***********************************************************************
 *           IMPGetIMEA / IMPGetIMEW / IMPQueryIMEA / IMPQueryIMEW / IMPSetIMEA / IMPSetIMEW
 */
BOOL WINAPI IMPGetIMEA( HWND hwnd, void *ime )
{
    return FALSE;
}

BOOL WINAPI IMPGetIMEW( HWND hwnd, void *ime )
{
    return FALSE;
}

BOOL WINAPI IMPQueryIMEA( void *ime )
{
    return FALSE;
}

BOOL WINAPI IMPQueryIMEW( void *ime )
{
    return FALSE;
}

BOOL WINAPI IMPSetIMEA( HWND hwnd, void *ime )
{
    return FALSE;
}

BOOL WINAPI IMPSetIMEW( HWND hwnd, void *ime )
{
    return FALSE;
}

/***********************************************************************
 *           Magnification desktop helpers   (USER32.@)
 */
static CRITICAL_SECTION mag_cs;
static CRITICAL_SECTION_DEBUG mag_cs_debug =
{
    0, 0, &mag_cs,
    { &mag_cs_debug.ProcessLocksList, &mag_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": mag_cs") }
};
static CRITICAL_SECTION mag_cs = { &mag_cs_debug, -1, 0, 0, 0, 0 };

static double mag_scale = 1.0;
static int mag_x_offset = 0;
static int mag_y_offset = 0;
static DWORD mag_sampling_mode = 0;
static float mag_color_effect[25] =
{
    1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
};

BOOL WINAPI GetMagnificationDesktopColorEffect( void *effect )
{
    if (!effect)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    memcpy( effect, mag_color_effect, sizeof(mag_color_effect) );
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI SetMagnificationDesktopColorEffect( const void *effect )
{
    if (!effect)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    memcpy( mag_color_effect, effect, sizeof(mag_color_effect) );
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI GetMagnificationDesktopMagnification( double *scale, int *x_offset, int *y_offset )
{
    if (!scale || !x_offset || !y_offset)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    *scale = mag_scale;
    *x_offset = mag_x_offset;
    *y_offset = mag_y_offset;
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI SetMagnificationDesktopMagnification( double scale, int x_offset, int y_offset )
{
    if (scale < 1.0 || scale > 4096.0)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    mag_scale = scale;
    mag_x_offset = x_offset;
    mag_y_offset = y_offset;
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI GetMagnificationDesktopMonitorMagnification( HMONITOR monitor, double *scale,
                                                         int *x_offset, int *y_offset )
{
    if (!scale || !x_offset || !y_offset)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    *scale = mag_scale;
    *x_offset = mag_x_offset;
    *y_offset = mag_y_offset;
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI GetMagnificationDesktopSamplingMode( DWORD *mode )
{
    if (!mode)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    *mode = mag_sampling_mode;
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI SetMagnificationDesktopSamplingMode( DWORD mode )
{
    if (mode > 2)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    EnterCriticalSection( &mag_cs );
    mag_sampling_mode = mode;
    LeaveCriticalSection( &mag_cs );
    return TRUE;
}

BOOL WINAPI GetMagnificationInputTransformForMonitor( HMONITOR monitor, BOOL *enabled,
                                                      RECT *src, RECT *dest )
{
    if (!enabled)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *enabled = FALSE;
    if (src) SetRectEmpty( src );
    if (dest) SetRectEmpty( dest );
    return TRUE;
}

BOOL WINAPI SetMagnificationDesktopMonitorTransformList( UINT count, const void *list )
{
    if (count && !list)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetMagnificationInputTransformList( UINT count, const void *list )
{
    if (count && !list)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           CreateWindowIndirect   (USER32.@)
 */
struct create_window_indirect_params
{
    DWORD cbSize;
    DWORD dwExStyle;
    LPCWSTR lpClassName;
    LPCWSTR lpWindowName;
    DWORD dwStyle;
    INT x;
    INT y;
    INT nWidth;
    INT nHeight;
    HWND hwndParent;
    HMENU hMenu;
    HINSTANCE hInstance;
    LPVOID lpParam;
    WORD reserved;
    WORD flags;
    DWORD band;
};

HWND WINAPI CreateWindowIndirect( const struct create_window_indirect_params *params )
{
    if (!params || params->cbSize < 0x3c)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }
    return CreateWindowExW( params->dwExStyle, params->lpClassName, params->lpWindowName,
                            params->dwStyle, params->x, params->y, params->nWidth, params->nHeight,
                            params->hwndParent, params->hMenu, params->hInstance, params->lpParam );
}

/***********************************************************************
 *           SetThreadCursorCreationScaling   (USER32.@)
 */
static DWORD cursor_scaling_tls = TLS_OUT_OF_INDEXES;

UINT WINAPI SetThreadCursorCreationScaling( UINT scaling )
{
    UINT prev;
    DWORD idx;

    if (scaling != 1 && scaling != 2 && (scaling < 96 || scaling > 960))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }

    idx = cursor_scaling_tls;
    if (idx == TLS_OUT_OF_INDEXES)
    {
        DWORD alloc_idx = TlsAlloc();
        if (alloc_idx != TLS_OUT_OF_INDEXES)
        {
            if (InterlockedCompareExchange( (LONG *)&cursor_scaling_tls, alloc_idx,
                                            TLS_OUT_OF_INDEXES ) != TLS_OUT_OF_INDEXES)
                TlsFree( alloc_idx );
        }
        idx = cursor_scaling_tls;
    }

    if (idx == TLS_OUT_OF_INDEXES) return 2;

    prev = (UINT)(ULONG_PTR)TlsGetValue( idx );
    if (!prev) prev = 2; /* CURSOR_CREATION_SCALING_DEFAULT */
    TlsSetValue( idx, ULongToPtr( scaling ));
    return prev;
}

/***********************************************************************
 *           SetWindowRgnEx   (USER32.@)
 */
int WINAPI SetWindowRgnEx( HWND hwnd, HRGN hrgn, DWORD flags )
{
    return NtUserSetWindowRgn( hwnd, hrgn, (flags & 1) != 0 );
}

/***********************************************************************
 *           SetWindowsHookExAW   (USER32.@)
 */
HHOOK WINAPI SetWindowsHookExAW( int id, HOOKPROC proc, HINSTANCE hinst, DWORD tid, DWORD flags )
{
    if (flags & 2)
        return SetWindowsHookExA( id, proc, hinst, tid );
    return SetWindowsHookExW( id, proc, hinst, tid );
}

/***********************************************************************
 *           PaintMenuBar   (USER32.@)
 */
BOOL WINAPI PaintMenuBar( HWND hwnd, HDC hdc, ULONG left, ULONG right, ULONG top, BOOL is_active )
{
    TRACE( "hwnd %p, hdc %p, left %lu, right %lu, top %lu, active %d\n",
           hwnd, hdc, left, right, top, is_active );
    if (!IsWindow( hwnd )) return FALSE;
    return NtUserDrawMenuBar( hwnd );
}

/***********************************************************************
 *           SoftModalMessageBox   (USER32.@)
 */
int WINAPI SoftModalMessageBox( MSGBOXPARAMSW *params )
{
    if (!params)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }
    return MessageBoxIndirectW( params );
}

/***********************************************************************
 *           UserLpkPSMTextOut   (USER32.@)
 */
void WINAPI UserLpkPSMTextOut( HDC hdc, int x, int y, LPCWSTR str, int count, DWORD flags )
{
    if (!hdc || !str) return;
    if (count < 0) count = lstrlenW( str );
    ExtTextOutW( hdc, x, y, 0, NULL, str, count, NULL );
}

/***********************************************************************
 *           UserLpkTabbedTextOut   (USER32.@)
 */
LONG WINAPI UserLpkTabbedTextOut( HDC hdc, int x, int y, LPCWSTR str, int count, int tab_count,
                                  const INT *tabs, int tab_origin, BOOL draw, int cx_char,
                                  int cy_char, int charset )
{
    if (!hdc || !str) return 0;
    if (draw)
        return TabbedTextOutW( hdc, x, y, str, count, tab_count, tabs, tab_origin );
    return GetTabbedTextExtentW( hdc, str, count, tab_count, tabs );
}

/***********************************************************************
 *           MBToWCSExt   (USER32.@)
 */
INT WINAPI MBToWCSExt( LPCSTR src, INT srclen, LPWSTR *dst, INT dstlen, BOOL alloc )
{
    return MBToWCSEx( 0, src, srclen, dst, dstlen, alloc );
}

/***********************************************************************
 *           CheckDBCSEnabledExt   (USER32.@)
 */
BOOL WINAPI CheckDBCSEnabledExt(void)
{
    return GetSystemMetrics( SM_DBCSENABLED ) != 0;
}

/***********************************************************************
 *           InitializeLpkHooks   (USER32.@)
 */
void WINAPI InitializeLpkHooks( const void *hooks )
{
    FIXME( "hooks %p stub!\n", hooks );
}

static LONG msg_pump_hook_count = 0;

/***********************************************************************
 *           RegisterMessagePumpHook   (USER32.@)
 */
BOOL WINAPI RegisterMessagePumpHook( const void *hook )
{
    if (!hook)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    InterlockedIncrement( &msg_pump_hook_count );
    return TRUE;
}

/***********************************************************************
 *           UnregisterMessagePumpHook   (USER32.@)
 */
BOOL WINAPI UnregisterMessagePumpHook(void)
{
    LONG prev = msg_pump_hook_count;
    while (prev > 0)
    {
        LONG cur = InterlockedCompareExchange( &msg_pump_hook_count, prev - 1, prev );
        if (cur == prev) return TRUE;
        prev = cur;
    }
    return FALSE;
}

/***********************************************************************
 *           InitDManipHook   (USER32.@)
 */
BOOL WINAPI InitDManipHook(void)
{
    return TRUE;
}

/***********************************************************************
 *           GetShellChangeNotifyWindow   (USER32.@)
 */
HWND WINAPI GetShellChangeNotifyWindow(void)
{
    return NULL;
}

/***********************************************************************
 *           IsServerSideWindow   (USER32.@)
 */
BOOL WINAPI IsServerSideWindow( HWND hwnd )
{
    return FALSE;
}

/***********************************************************************
 *           DwmGetDxRgn   (USER32.@)
 */
BOOL WINAPI DwmGetDxRgn( HWND hwnd, HRGN hrgn, DWORD flags )
{
    return FALSE;
}

/***********************************************************************
 *           DwmGetDxSharedSurface   (USER32.@)
 */
BOOL WINAPI DwmGetDxSharedSurface( HWND hwnd, HANDLE *surface, LUID *adapter_luid,
                                   ULONG *fmt, ULONG *flags, ULONGLONG *update_id )
{
    FIXME( "hwnd %p stub!\n", hwnd );
    return FALSE;
}

/***********************************************************************
 *           Shutdown reason & session helpers   (USER32.@)
 */
BOOL WINAPI ReasonCodeNeedsBugID( DWORD code )
{
    return (code & 0x02000000) != 0;
}

BOOL WINAPI ReasonCodeNeedsComment( DWORD code )
{
    return (code & 0x01000000) != 0;
}

BOOL WINAPI BuildReasonArray( void *reasons, BOOL clean, BOOL planned )
{
    FIXME( "reasons %p, clean %d, planned %d stub!\n", reasons, clean, planned );
    return FALSE;
}

void WINAPI DestroyReasons( void *reasons )
{
    TRACE( "reasons %p\n", reasons );
}

BOOL WINAPI GetReasonTitleFromReasonCode( DWORD code, WCHAR *title, DWORD cch )
{
    FIXME( "code %#lx, title %p, cch %lu stub!\n", code, title, cch );
    if (title && cch) title[0] = 0;
    return FALSE;
}

BOOL WINAPI RecordShutdownReason( const void *data )
{
    FIXME( "data %p stub!\n", data );
    return FALSE;
}

BOOL WINAPI IsSETEnabled(void)
{
    return FALSE;
}

BOOL WINAPI DisplayExitWindowsWarnings( DWORD flags )
{
    FIXME( "flags %#lx stub!\n", flags );
    return TRUE;
}

BOOL WINAPI EnterReaderModeHelper( HWND hwnd )
{
    FIXME( "hwnd %p stub!\n", hwnd );
    return FALSE;
}

NTSTATUS WINAPI ConsoleControl( DWORD command, void *info, DWORD len )
{
    FIXME( "command %lu, info %p, len %lu stub!\n", command, info, len );
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI CsrBroadcastSystemMessageExW( DWORD flags, DWORD *recipients, UINT msg,
                                          WPARAM wparam, LPARAM lparam, BSMINFO *info )
{
    return BroadcastSystemMessageExW( flags, recipients, msg, wparam, lparam, info );
}

BOOL WINAPI CtxInitUser32(void)
{
    return TRUE;
}

DWORD WINAPI CreateSystemThreads( DWORD arg )
{
    FIXME( "arg %#lx stub!\n", arg );
    return 0;
}

static void *registered_ics_proc = NULL;

BOOL WINAPI PrivateRegisterICSProc( void *proc )
{
    if (!proc) return FALSE;
    return InterlockedCompareExchangePointer( &registered_ics_proc, proc, NULL ) == NULL;
}

NTSTATUS WINAPI _UserTestTokenForInteractive( HANDLE token, LUID *luid )
{
    if (!token) return STATUS_INVALID_HANDLE;
    if (luid)
    {
        luid->LowPart = 0;
        luid->HighPart = 0;
    }
    return STATUS_SUCCESS;
}

DWORD WINAPI VRipOutput(void)
{
    return 0;
}

DWORD WINAPI VTagOutput(void)
{
    return 0;
}

BOOL WINAPI user32_ord2557( void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "(%p, %p, %p, %p) stub!\n", a1, a2, a3, a4 );
    return TRUE;
}

BOOL WINAPI user32_ord2574( void *a1, void *a2, void *a3, void *a4 )
{
    FIXME( "(%p, %p, %p, %p) stub!\n", a1, a2, a3, a4 );
    return TRUE;
}

/* Shared info / message dispatch table data exports */
ULONG_PTR gSharedInfo[32] = { 0 };
void *gapfnScSendMessage[32] = { 0 };
