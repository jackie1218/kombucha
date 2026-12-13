/*
 * Tracing API functions
 *
 * Copyright 2009 Alexander Scott-Johns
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
#include "winnt.h"
#include "winuser.h"
#include "winnls.h"

#include "wine/debug.h"

#include "rtutils.h"

WINE_DEFAULT_DEBUG_CHANNEL(rtutils);

/******************************************************************************
 * TraceRegisterExW (RTUTILS.@)
 */
DWORD WINAPI TraceRegisterExW(LPCWSTR name, DWORD flags)
{
    FIXME("(%s, %lx): stub\n", debugstr_w(name), flags);
    return INVALID_TRACEID;
}

/******************************************************************************
 * TraceRegisterExA (RTUTILS.@)
 *
 * See TraceRegisterExW.
 */
DWORD WINAPI TraceRegisterExA(LPCSTR name, DWORD flags)
{
    DWORD id;
    int lenW = MultiByteToWideChar(CP_ACP, 0, name, -1, NULL, 0);
    WCHAR* nameW = HeapAlloc(GetProcessHeap(), 0, lenW * sizeof(WCHAR));
    if (!nameW)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return INVALID_TRACEID;
    }
    MultiByteToWideChar(CP_ACP, 0, name, -1, nameW, lenW);
    id = TraceRegisterExW(nameW, flags);
    HeapFree(GetProcessHeap(), 0, nameW);
    return id;
}

void WINAPI LogErrorA(DWORD msg_id, DWORD num_substrings, LPSTR *substrings, DWORD err_code)
{
    FIXME("(%lu, %lu, %p, %lu) stub\n", msg_id, num_substrings, substrings, err_code);
}

void WINAPI LogErrorW(DWORD msg_id, DWORD num_substrings, LPWSTR *substrings, DWORD err_code)
{
    FIXME("(%lu, %lu, %p, %lu) stub\n", msg_id, num_substrings, substrings, err_code);
}

void WINAPI LogEventA(DWORD msg_id, DWORD num_substrings, LPSTR *substrings, DWORD err_code)
{
    FIXME("(%lu, %lu, %p, %lu) stub\n", msg_id, num_substrings, substrings, err_code);
}

void WINAPI LogEventW(DWORD msg_id, DWORD num_substrings, LPWSTR *substrings, DWORD err_code)
{
    FIXME("(%lu, %lu, %p, %lu) stub\n", msg_id, num_substrings, substrings, err_code);
}

DWORD WINAPI MprSetupProtocolEnum(DWORD transport_id, LPBYTE *buffer, LPDWORD entries_read)
{
    FIXME("(%lu, %p, %p) stub\n", transport_id, buffer, entries_read);
    if (buffer) *buffer = NULL;
    if (entries_read) *entries_read = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI MprSetupProtocolFree(LPVOID buffer)
{
    TRACE("(%p)\n", buffer);
    HeapFree(GetProcessHeap(), 0, buffer);
    return ERROR_SUCCESS;
}

void WINAPI RouterAssert(PSTR failed_assertion, PSTR file_name, DWORD line_number, PSTR message)
{
    ERR("Assertion failed: %s at %s:%lu (%s)\n",
            debugstr_a(failed_assertion), debugstr_a(file_name), line_number, debugstr_a(message));
}

DWORD WINAPI RouterGetErrorStringA(DWORD error, LPSTR *error_string)
{
    FIXME("(%lu, %p) stub\n", error, error_string);
    if (error_string) *error_string = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI RouterGetErrorStringW(DWORD error, LPWSTR *error_string)
{
    FIXME("(%lu, %p) stub\n", error, error_string);
    if (error_string) *error_string = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI RouterLogDeregisterA(HANDLE log_handle)
{
    TRACE("(%p)\n", log_handle);
}

void WINAPI RouterLogDeregisterW(HANDLE log_handle)
{
    TRACE("(%p)\n", log_handle);
}

void WINAPI RouterLogEventA(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPSTR *substrings, DWORD error_code)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, error_code);
}

void WINAPI RouterLogEventW(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPWSTR *substrings, DWORD error_code)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, error_code);
}

void WINAPI RouterLogEventDataA(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPSTR *substrings, DWORD data_bytes, LPBYTE data)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu, %p) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, data_bytes, data);
}

void WINAPI RouterLogEventDataW(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPWSTR *substrings, DWORD data_bytes, LPBYTE data)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu, %p) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, data_bytes, data);
}

void WINAPIV RouterLogEventExA(HANDLE log_handle, DWORD event_type, DWORD error_code,
        DWORD message_id, LPCSTR format, ...)
{
    FIXME("(%p, %lu, %lu, %lu, %s) stub\n",
            log_handle, event_type, error_code, message_id, debugstr_a(format));
}

void WINAPIV RouterLogEventExW(HANDLE log_handle, DWORD event_type, DWORD error_code,
        DWORD message_id, LPCWSTR format, ...)
{
    FIXME("(%p, %lu, %lu, %lu, %s) stub\n",
            log_handle, event_type, error_code, message_id, debugstr_w(format));
}

void WINAPI RouterLogEventStringA(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPSTR *substrings, DWORD error_code, DWORD error_index)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu, %lu) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, error_code, error_index);
}

void WINAPI RouterLogEventStringW(HANDLE log_handle, DWORD event_type, DWORD message_id,
        DWORD substring_count, LPWSTR *substrings, DWORD error_code, DWORD error_index)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %lu, %lu) stub\n",
            log_handle, event_type, message_id, substring_count, substrings, error_code, error_index);
}

void WINAPI RouterLogEventValistExA(HANDLE log_handle, DWORD event_type, DWORD error_code,
        DWORD message_id, LPCSTR format, va_list arglist)
{
    FIXME("(%p, %lu, %lu, %lu, %s, %p) stub\n",
            log_handle, event_type, error_code, message_id, debugstr_a(format), arglist);
}

void WINAPI RouterLogEventValistExW(HANDLE log_handle, DWORD event_type, DWORD error_code,
        DWORD message_id, LPCWSTR format, va_list arglist)
{
    FIXME("(%p, %lu, %lu, %lu, %s, %p) stub\n",
            log_handle, event_type, error_code, message_id, debugstr_w(format), arglist);
}

HANDLE WINAPI RouterLogRegisterA(LPCSTR source)
{
    FIXME("(%s) stub\n", debugstr_a(source));
    return NULL;
}

HANDLE WINAPI RouterLogRegisterW(LPCWSTR source)
{
    FIXME("(%s) stub\n", debugstr_w(source));
    return NULL;
}

DWORD WINAPI TraceDeregisterA(DWORD trace_id)
{
    TRACE("(%lu)\n", trace_id);
    return 0;
}

DWORD WINAPI TraceDeregisterW(DWORD trace_id)
{
    TRACE("(%lu)\n", trace_id);
    return 0;
}

DWORD WINAPI TraceDeregisterExA(DWORD trace_id, DWORD flags)
{
    TRACE("(%lu, %#lx)\n", trace_id, flags);
    return 0;
}

DWORD WINAPI TraceDeregisterExW(DWORD trace_id, DWORD flags)
{
    TRACE("(%lu, %#lx)\n", trace_id, flags);
    return 0;
}

DWORD WINAPI TraceDumpExA(DWORD trace_id, DWORD flags, LPBYTE bytes, DWORD byte_count,
        DWORD group_size, BOOL address_prefix, LPCSTR prefix)
{
    TRACE("(%lu, %#lx, %p, %lu, %lu, %d, %s)\n",
            trace_id, flags, bytes, byte_count, group_size, address_prefix, debugstr_a(prefix));
    return 0;
}

DWORD WINAPI TraceDumpExW(DWORD trace_id, DWORD flags, LPBYTE bytes, DWORD byte_count,
        DWORD group_size, BOOL address_prefix, LPCWSTR prefix)
{
    TRACE("(%lu, %#lx, %p, %lu, %lu, %d, %s)\n",
            trace_id, flags, bytes, byte_count, group_size, address_prefix, debugstr_w(prefix));
    return 0;
}

DWORD WINAPI TraceGetConsoleA(DWORD trace_id, LPHANDLE console)
{
    TRACE("(%lu, %p)\n", trace_id, console);
    if (console) *console = NULL;
    return ERROR_INVALID_PARAMETER;
}

DWORD WINAPI TraceGetConsoleW(DWORD trace_id, LPHANDLE console)
{
    TRACE("(%lu, %p)\n", trace_id, console);
    if (console) *console = NULL;
    return ERROR_INVALID_PARAMETER;
}

DWORD WINAPIV TracePrintfA(DWORD trace_id, LPCSTR format, ...)
{
    TRACE("(%lu, %s)\n", trace_id, debugstr_a(format));
    return 0;
}

DWORD WINAPIV TracePrintfW(DWORD trace_id, LPCWSTR format, ...)
{
    TRACE("(%lu, %s)\n", trace_id, debugstr_w(format));
    return 0;
}

DWORD WINAPIV TracePrintfExA(DWORD trace_id, DWORD flags, LPCSTR format, ...)
{
    TRACE("(%lu, %#lx, %s)\n", trace_id, flags, debugstr_a(format));
    return 0;
}

DWORD WINAPIV TracePrintfExW(DWORD trace_id, DWORD flags, LPCWSTR format, ...)
{
    TRACE("(%lu, %#lx, %s)\n", trace_id, flags, debugstr_w(format));
    return 0;
}

DWORD WINAPI TracePutsExA(DWORD trace_id, DWORD flags, LPCSTR string)
{
    TRACE("(%lu, %#lx, %s)\n", trace_id, flags, debugstr_a(string));
    return 0;
}

DWORD WINAPI TracePutsExW(DWORD trace_id, DWORD flags, LPCWSTR string)
{
    TRACE("(%lu, %#lx, %s)\n", trace_id, flags, debugstr_w(string));
    return 0;
}

DWORD WINAPI TraceVprintfExA(DWORD trace_id, DWORD flags, LPCSTR format, va_list arglist)
{
    TRACE("(%lu, %#lx, %s, %p)\n", trace_id, flags, debugstr_a(format), arglist);
    return 0;
}

DWORD WINAPI TraceVprintfExW(DWORD trace_id, DWORD flags, LPCWSTR format, va_list arglist)
{
    TRACE("(%lu, %#lx, %s, %p)\n", trace_id, flags, debugstr_w(format), arglist);
    return 0;
}
