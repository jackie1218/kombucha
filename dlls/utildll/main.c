/*
 * Terminal Services Utility Library (utildll.dll)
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

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(utildll);

typedef struct _ELAPSEDTIME
{
    USHORT days;
    USHORT hours;
    USHORT minutes;
    USHORT seconds;
} ELAPSEDTIME;

DWORD WINAPI AsyncDeviceEnumerate(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI CachedGetUserFromSid(PSID sid, LPWSTR user_name, DWORD *name_len)
{
    FIXME("(%p, %p, %p) stub\n", sid, user_name, name_len);
    if (user_name && name_len && *name_len)
        user_name[0] = 0;
    if (name_len) *name_len = 0;
}

ULONG WINAPI CalculateDiffTime(LARGE_INTEGER first_time, LARGE_INTEGER second_time)
{
    LONGLONG diff = second_time.QuadPart - first_time.QuadPart;
    TRACE("(%I64d, %I64d)\n", first_time.QuadPart, second_time.QuadPart);
    return (ULONG)(diff / 10000000);
}

void WINAPI CalculateElapsedTime(const LARGE_INTEGER *start_time, ELAPSEDTIME *elapsed)
{
    FILETIME ft;
    LARGE_INTEGER now;
    ULONGLONG secs;

    TRACE("(%p, %p)\n", start_time, elapsed);

    if (!elapsed) return;
    memset(elapsed, 0, sizeof(*elapsed));
    if (!start_time || !start_time->QuadPart) return;

    GetSystemTimeAsFileTime(&ft);
    now.LowPart = ft.dwLowDateTime;
    now.HighPart = ft.dwHighDateTime;
    if (now.QuadPart <= start_time->QuadPart) return;

    secs = (ULONGLONG)(now.QuadPart - start_time->QuadPart) / 10000000ULL;
    elapsed->days = (USHORT)(secs / 86400);
    secs %= 86400;
    elapsed->hours = (USHORT)(secs / 3600);
    secs %= 3600;
    elapsed->minutes = (USHORT)(secs / 60);
    elapsed->seconds = (USHORT)(secs % 60);
}

INT WINAPI CompareElapsedTime(const ELAPSEDTIME *t1, const ELAPSEDTIME *t2, BOOL include_seconds)
{
    INT diff;

    TRACE("(%p, %p, %d)\n", t1, t2, include_seconds);

    if (!t1 || !t2) return 0;
    if ((diff = (INT)t1->days - (INT)t2->days)) return diff;
    if ((diff = (INT)t1->hours - (INT)t2->hours)) return diff;
    if ((diff = (INT)t1->minutes - (INT)t2->minutes)) return diff;
    if (include_seconds)
        return (INT)t1->seconds - (INT)t2->seconds;
    return 0;
}

DWORD WINAPI ConfigureModem(HWND hwnd, void *arg2)
{
    FIXME("(%p, %p) stub\n", hwnd, arg2);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI CurrentDateTimeString(LPWSTR buf)
{
    SYSTEMTIME st;

    TRACE("(%p)\n", buf);
    if (!buf) return;
    GetLocalTime(&st);
    swprintf(buf, 64, L"%04u-%02u-%02u %02u:%02u:%02u",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

DWORD WINAPI DateTimeString(const LARGE_INTEGER *time, LPWSTR buf, DWORD buf_len)
{
    FILETIME ft;
    SYSTEMTIME st;

    TRACE("(%p, %p, %lu)\n", time, buf, buf_len);
    if (!time || !buf || !buf_len) return 0;
    ft.dwLowDateTime = time->LowPart;
    ft.dwHighDateTime = time->HighPart;
    if (!FileTimeToSystemTime(&ft, &st))
    {
        buf[0] = 0;
        return 0;
    }
    return swprintf(buf, buf_len, L"%04u-%02u-%02u %02u:%02u:%02u",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

DWORD WINAPI ElapsedTimeString(const ELAPSEDTIME *elapsed, BOOL include_seconds, LPWSTR buf, DWORD buf_len)
{
    TRACE("(%p, %d, %p, %lu)\n", elapsed, include_seconds, buf, buf_len);
    if (!elapsed || !buf || !buf_len) return 0;
    if (include_seconds)
        return swprintf(buf, buf_len, L"%u+%02u:%02u:%02u",
                elapsed->days, elapsed->hours, elapsed->minutes, elapsed->seconds);
    return swprintf(buf, buf_len, L"%u+%02u:%02u",
            elapsed->days, elapsed->hours, elapsed->minutes);
}

DWORD WINAPI EnumerateMultiUserServers(void *arg1)
{
    FIXME("(%p) stub\n", arg1);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI FormDecoratedAsyncDeviceName(LPWSTR dst, LPCWSTR dev_name, LPCWSTR port_name)
{
    FIXME("(%p, %s, %s) stub\n", dst, debugstr_w(dev_name), debugstr_w(port_name));
    if (dst) dst[0] = 0;
}

BOOL WINAPI GetAssociatedPortName(LPCWSTR dev_name, LPWSTR port_name, DWORD port_len)
{
    FIXME("(%s, %p, %lu) stub\n", debugstr_w(dev_name), port_name, port_len);
    if (port_name && port_len) port_name[0] = 0;
    return FALSE;
}

LPSTR WINAPI GetSystemMessageA(DWORD err_code, LPSTR buf)
{
    TRACE("(%#lx, %p)\n", err_code, buf);
    if (!buf) return NULL;
    if (!FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, err_code, 0, buf, 256, NULL))
        buf[0] = 0;
    return buf;
}

LPWSTR WINAPI GetSystemMessageW(DWORD err_code, LPWSTR buf)
{
    TRACE("(%#lx, %p)\n", err_code, buf);
    if (!buf) return NULL;
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, err_code, 0, buf, 256, NULL))
        buf[0] = 0;
    return buf;
}

LPCWSTR WINAPI GetUnknownString(void)
{
    return L"Unknown";
}

void WINAPI GetUserFromSid(PSID sid, LPWSTR user_name, DWORD *name_len)
{
    FIXME("(%p, %p, %p) stub\n", sid, user_name, name_len);
    if (user_name && name_len && *name_len)
        user_name[0] = 0;
    if (name_len) *name_len = 0;
}

BOOL WINAPI HaveAnonymousUsersChanged(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI InitializeAnonymousUserCompareList(void *arg1)
{
    FIXME("(%p) stub\n", arg1);
    return TRUE;
}

DWORD WINAPI InstallModem(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI IsPartOfDomain(void)
{
    TRACE("()\n");
    return FALSE;
}

DWORD WINAPI NetBIOSDeviceEnumerate(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI NetworkDeviceEnumerate(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI ParseDecoratedAsyncDeviceName(LPCWSTR decorated, LPWSTR out_name)
{
    FIXME("(%s, %p) stub\n", debugstr_w(decorated), out_name);
    if (out_name) out_name[0] = 0;
}

BOOL WINAPI QueryCurrentWinStation(LPWSTR winstation_name, LPWSTR user_name,
        DWORD *session_id, DWORD *flags)
{
    FIXME("(%p, %p, %p, %p) stub\n", winstation_name, user_name, session_id, flags);
    if (winstation_name) winstation_name[0] = 0;
    if (user_name) user_name[0] = 0;
    if (session_id) *session_id = 0;
    if (flags) *flags = 0;
    return FALSE;
}

DWORD WINAPI RegGetNetworkDeviceName(void *arg1, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI RegGetNetworkServiceName(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPIV StandardErrorMessage(LPCWSTR title, HWND hwnd, HINSTANCE hinst,
        DWORD msg_id, DWORD err_code, LPCWSTR fmt, ...)
{
    FIXME("(%s, %p, %p, %lu, %#lx, %s) stub\n",
            debugstr_w(title), hwnd, hinst, msg_id, err_code, debugstr_w(fmt));
}

LPCWSTR WINAPI StrAsyncConnectState(DWORD state)
{
    switch (state)
    {
    case 0: return L"Active";
    case 1: return L"Connected";
    case 2: return L"ConnectQuery";
    case 3: return L"Shadow";
    case 4: return L"Disconnected";
    case 5: return L"Idle";
    case 6: return L"Listen";
    case 7: return L"Reset";
    case 8: return L"Down";
    case 9: return L"Init";
    default: return L"Unknown";
    }
}

LPCWSTR WINAPI StrConnectState(DWORD state, BOOL verbose)
{
    TRACE("(%lu, %d)\n", state, verbose);
    return StrAsyncConnectState(state);
}

LPCWSTR WINAPI StrProcessState(DWORD state)
{
    switch (state)
    {
    case 0: return L"Initialized";
    case 1: return L"Ready";
    case 2: return L"Running";
    case 3: return L"Standby";
    case 4: return L"Terminated";
    case 5: return L"Wait";
    case 6: return L"Transition";
    default: return L"Unknown";
    }
}

LPCWSTR WINAPI StrSdClass(DWORD sd_class)
{
    TRACE("(%lu)\n", sd_class);
    return L"Unknown";
}

LPCWSTR WINAPI StrSystemWaitReason(DWORD reason)
{
    TRACE("(%lu)\n", reason);
    return L"Unknown";
}

BOOL WINAPI TestUserForAdmin(BOOL quiet)
{
    FIXME("(%d) stub\n", quiet);
    return FALSE;
}

DWORD WINAPI WinEnumerateDevices(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4);
    return ERROR_CALL_NOT_IMPLEMENTED;
}
