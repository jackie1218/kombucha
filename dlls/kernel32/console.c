/*
 * Win32 console functions
 *
 * Copyright 1995 Martin von Loewis and Cameron Heide
 * Copyright 1997 Karl Garrison
 * Copyright 1998 John Richardson
 * Copyright 1998 Marcus Meissner
 * Copyright 2001,2002,2004,2005,2010 Eric Pouech
 * Copyright 2001 Alexandre Julliard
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
#include <stdio.h>
#include <string.h>
#include <limits.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winnls.h"
#include "winerror.h"
#include "wincon.h"
#include "wine/condrv.h"
#include "wine/debug.h"
#include "kernel_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(console);

/******************************************************************
 *		OpenConsoleW            (KERNEL32.@)
 *
 * Undocumented
 *      Open a handle to the current process console.
 *      Returns INVALID_HANDLE_VALUE on failure.
 */
HANDLE WINAPI OpenConsoleW(LPCWSTR name, DWORD access, BOOL inherit, DWORD creation)
{
    SECURITY_ATTRIBUTES sa;

    TRACE("(%s, 0x%08lx, %d, %lu)\n", debugstr_w(name), access, inherit, creation);

    if (!name || (wcsicmp( L"CONIN$", name ) && wcsicmp( L"CONOUT$", name )) || creation != OPEN_EXISTING)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return INVALID_HANDLE_VALUE;
    }

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = inherit;

    return CreateFileW( name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, creation, 0, NULL );
}

/******************************************************************
 *		VerifyConsoleIoHandle            (KERNEL32.@)
 *
 * Undocumented
 */
BOOL WINAPI VerifyConsoleIoHandle(HANDLE handle)
{
    IO_STATUS_BLOCK io;
    DWORD mode;
    return !NtDeviceIoControlFile( handle, NULL, NULL, NULL, &io, IOCTL_CONDRV_GET_MODE,
                                   NULL, 0, &mode, sizeof(mode) );
}

/******************************************************************
 *		DuplicateConsoleHandle            (KERNEL32.@)
 *
 * Undocumented
 */
HANDLE WINAPI DuplicateConsoleHandle(HANDLE handle, DWORD access, BOOL inherit,
                                     DWORD options)
{
    HANDLE ret;
    return DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &ret,
                           access, inherit, options) ? ret : INVALID_HANDLE_VALUE;
}

/******************************************************************
 *		CloseConsoleHandle            (KERNEL32.@)
 *
 * Undocumented
 */
BOOL WINAPI CloseConsoleHandle(HANDLE handle)
{
    return CloseHandle(handle);
}

/******************************************************************
 *		GetConsoleInputWaitHandle            (KERNEL32.@)
 *
 * Undocumented
 */
HANDLE WINAPI GetConsoleInputWaitHandle(void)
{
    return GetStdHandle( STD_INPUT_HANDLE );
}


/***********************************************************************
 *            GetConsoleKeyboardLayoutNameA   (KERNEL32.@)
 */
BOOL WINAPI GetConsoleKeyboardLayoutNameA(LPSTR layoutName)
{
    FIXME( "stub %p\n", layoutName);
    return TRUE;
}

/***********************************************************************
 *            GetConsoleKeyboardLayoutNameW   (KERNEL32.@)
 */
BOOL WINAPI GetConsoleKeyboardLayoutNameW(LPWSTR layoutName)
{
    static int once;
    if (!once++)
        FIXME( "stub %p\n", layoutName);
    return TRUE;
}

BOOL WINAPI SetConsoleIcon(HICON icon)
{
    FIXME(": (%p) stub!\n", icon);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI GetNumberOfConsoleFonts(void)
{
    return 1;
}

BOOL WINAPI SetConsoleFont(HANDLE hConsole, DWORD index)
{
    FIXME("(%p, %lu): stub!\n", hConsole, index);
    SetLastError(LOWORD(E_NOTIMPL) /* win10 1709+ */);
    return FALSE;
}

BOOL WINAPI SetConsoleKeyShortcuts(BOOL set, BYTE keys, VOID *a, DWORD b)
{
    FIXME(": (%u %u %p %lu) stub!\n", set, keys, a, b);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}


BOOL WINAPI GetConsoleFontInfo(HANDLE hConsole, BOOL maximize, DWORD numfonts, CONSOLE_FONT_INFO *info)
{
    FIXME("(%p %d %lu %p): stub!\n", hConsole, maximize, numfonts, info);
    SetLastError(LOWORD(E_NOTIMPL) /* win10 1709+ */);
    return FALSE;
}

HMENU WINAPI ConsoleMenuControl(HANDLE console, DWORD cmd_low, DWORD cmd_high)
{
    TRACE("(%p, %lu, %lu)\n", console, cmd_low, cmd_high);
    return NULL;
}

BOOL WINAPI GetConsoleCharType(HANDLE console, COORD coord, LPDWORD type)
{
    TRACE("(%p, (%d,%d), %p)\n", console, coord.X, coord.Y, type);
    if (!VerifyConsoleIoHandle(console))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (type) *type = 0;
    return TRUE;
}

BOOL WINAPI GetConsoleCursorMode(HANDLE console, PBOOL blink, PBOOL db_enable)
{
    TRACE("(%p, %p, %p)\n", console, blink, db_enable);
    if (blink) *blink = TRUE;
    if (db_enable) *db_enable = FALSE;
    return TRUE;
}

BOOL WINAPI SetConsoleCursorMode(HANDLE console, BOOL blink, BOOL db_enable)
{
    TRACE("(%p, %d, %d)\n", console, blink, db_enable);
    return TRUE;
}

BOOL WINAPI GetConsoleHardwareState(HANDLE console, LPDWORD flags, LPDWORD state)
{
    TRACE("(%p, %p, %p)\n", console, flags, state);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetConsoleHardwareState(HANDLE console, DWORD flags, DWORD state)
{
    TRACE("(%p, %lu, %lu)\n", console, flags, state);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetConsoleNlsMode(HANDLE console, LPDWORD mode)
{
    TRACE("(%p, %p)\n", console, mode);
    if (mode) *mode = 0;
    return TRUE;
}

BOOL WINAPI SetConsoleNlsMode(HANDLE console, DWORD mode)
{
    TRACE("(%p, 0x%08lx)\n", console, mode);
    return TRUE;
}

BOOL WINAPI InvalidateConsoleDIBits(HANDLE console, SMALL_RECT *rect)
{
    TRACE("(%p, %p)\n", console, rect);
    return TRUE;
}

BOOL WINAPI RegisterConsoleIME(HWND hwnd, LPDWORD thread_id)
{
    TRACE("(%p, %p)\n", hwnd, thread_id);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI RegisterConsoleOS2(BOOL in_os2)
{
    TRACE("(%d)\n", in_os2);
    return TRUE;
}

BOOL WINAPI RegisterConsoleVDM(DWORD flags, HANDLE start, HANDLE end, HANDLE err, DWORD reserved,
                               LPDWORD state_len, PVOID *state_buf, PVOID vdmbuf, DWORD vdmbuf_len)
{
    TRACE("(0x%08lx, %p, %p, %p, %lu, %p, %p, %p, %lu)\n",
          flags, start, end, err, reserved, state_len, state_buf, vdmbuf, vdmbuf_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetConsoleCursor(HANDLE console, HCURSOR cursor)
{
    TRACE("(%p, %p)\n", console, cursor);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetConsoleLocalEUDC(HANDLE console, WORD codepoint, COORD font_size, PCHAR font_bits)
{
    TRACE("(%p, 0x%04x, (%d,%d), %p)\n", console, codepoint, font_size.X, font_size.Y, font_bits);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetConsoleMaximumWindowSize(HANDLE console, COORD max_size)
{
    TRACE("(%p, (%d,%d))\n", console, max_size.X, max_size.Y);
    return TRUE;
}

BOOL WINAPI SetConsoleMenuClose(BOOL enable)
{
    TRACE("(%d)\n", enable);
    return TRUE;
}

BOOL WINAPI SetConsoleOS2OemFormat(BOOL in_os2)
{
    TRACE("(%d)\n", in_os2);
    return TRUE;
}

BOOL WINAPI SetConsolePalette(HANDLE console, HPALETTE palette, UINT usage)
{
    TRACE("(%p, %p, %u)\n", console, palette, usage);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

INT WINAPI ShowConsoleCursor(HANDLE console, BOOL show)
{
    TRACE("(%p, %d)\n", console, show);
    return 0;
}

BOOL WINAPI VDMConsoleOperation(DWORD func, LPVOID data)
{
    TRACE("(%lu, %p)\n", func, data);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WriteConsoleInputVDMA(HANDLE console, const INPUT_RECORD *buf, DWORD len, LPDWORD written)
{
    return WriteConsoleInputA(console, buf, len, written);
}

BOOL WINAPI WriteConsoleInputVDMW(HANDLE console, const INPUT_RECORD *buf, DWORD len, LPDWORD written)
{
    return WriteConsoleInputW(console, buf, len, written);
}


BOOL WINAPI UnregisterConsoleIME(void)
{
    TRACE("()\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
