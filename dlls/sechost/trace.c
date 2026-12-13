/*
 * Event tracing API
 *
 * Copyright 1995 Sven Verdoolaege
 * Copyright 1998 Juergen Schmied
 * Copyright 2003 Mike Hearn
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
#include "windef.h"
#include "winbase.h"
#include "wmistr.h"
#define _WMI_SOURCE_
#include "evntrace.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(eventlog);

/******************************************************************************
 *     ControlTraceA   (sechost.@)
 */
ULONG WINAPI ControlTraceA( TRACEHANDLE handle, const char *session,
                            EVENT_TRACE_PROPERTIES *properties, ULONG control )
{
    FIXME("(%s, %s, %p, %ld) stub\n", wine_dbgstr_longlong(handle), debugstr_a(session), properties, control);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     ControlTraceW   (sechost.@)
 */
ULONG WINAPI ControlTraceW( TRACEHANDLE handle, const WCHAR *session,
                            EVENT_TRACE_PROPERTIES *properties, ULONG control )
{
    FIXME("(%s, %s, %p, %ld) stub\n", wine_dbgstr_longlong(handle), debugstr_w(session), properties, control);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     EnableTraceEx2   (sechost.@)
 */
ULONG WINAPI EnableTraceEx2( TRACEHANDLE handle, const GUID *provider, ULONG control, UCHAR level,
                             ULONGLONG match_any, ULONGLONG match_all, ULONG timeout,
                             ENABLE_TRACE_PARAMETERS *params )
{
    FIXME("(%s, %s, %lu, %u, %s, %s, %lu, %p): stub\n", wine_dbgstr_longlong(handle),
          debugstr_guid(provider), control, level, wine_dbgstr_longlong(match_any),
          wine_dbgstr_longlong(match_all), timeout, params);

    return ERROR_SUCCESS;
}

/******************************************************************************
 *     QueryAllTracesA   (sechost.@)
 */
ULONG WINAPI QueryAllTracesA( EVENT_TRACE_PROPERTIES **properties, ULONG count, ULONG *ret_count )
{
    FIXME("(%p, %ld, %p) stub\n", properties, count, ret_count);

    if (ret_count) *ret_count = 0;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     QueryAllTracesW   (sechost.@)
 */
ULONG WINAPI QueryAllTracesW( EVENT_TRACE_PROPERTIES **properties, ULONG count, ULONG *ret_count )
{
    FIXME("(%p, %ld, %p) stub\n", properties, count, ret_count);

    if (ret_count) *ret_count = 0;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     StartTraceA   (sechost.@)
 */
ULONG WINAPI StartTraceA( TRACEHANDLE *handle, const char *session, EVENT_TRACE_PROPERTIES *properties )
{
    FIXME("(%p, %s, %p) stub\n", handle, debugstr_a(session), properties);
    if (handle) *handle = 0xcafe4242;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     StartTraceW   (sechost.@)
 */
ULONG WINAPI StartTraceW( TRACEHANDLE *handle, const WCHAR *session, EVENT_TRACE_PROPERTIES *properties )
{
    FIXME("(%p, %s, %p) stub\n", handle, debugstr_w(session), properties);
    if (handle) *handle = 0xcafe4242;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     StopTraceW   (sechost.@)
 */
ULONG WINAPI StopTraceW( TRACEHANDLE handle, const WCHAR *session, EVENT_TRACE_PROPERTIES *properties )
{
    FIXME("(%s, %s, %p) stub\n", wine_dbgstr_longlong(handle), debugstr_w(session), properties);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *     OpenTraceW   (sechost.@)
 */
TRACEHANDLE WINAPI OpenTraceW( EVENT_TRACE_LOGFILEW *logfile )
{
    static int once;

    if (!once++) FIXME("%p: stub\n", logfile);
    SetLastError(ERROR_ACCESS_DENIED);
    return INVALID_PROCESSTRACE_HANDLE;
}

/******************************************************************************
 *     ProcessTrace   (sechost.@)
 */
ULONG WINAPI ProcessTrace( TRACEHANDLE *handles, ULONG count, FILETIME *start_time, FILETIME *end_time )
{
    FIXME("%p %lu %p %p: stub\n", handles, count, start_time, end_time);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 *     CloseTrace   (sechost.@)
 */
ULONG WINAPI CloseTrace( TRACEHANDLE handle )
{
    FIXME("%s: stub\n", wine_dbgstr_longlong(handle));
    return ERROR_INVALID_HANDLE;
}

/******************************************************************************
 *     TraceSetInformation   (sechost.@)
 */
ULONG WINAPI TraceSetInformation( TRACEHANDLE handle, TRACE_INFO_CLASS class, void *info, ULONG len )
{
    FIXME("%s %d %p %ld: stub\n", wine_dbgstr_longlong(handle), class, info, len);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

ULONG WINAPI TraceQueryInformation( TRACEHANDLE handle, TRACE_INFO_CLASS class, void *info,
                                    ULONG len, ULONG *ret_len )
{
    FIXME("%s %d %p %lu %p: stub\n", wine_dbgstr_longlong(handle), class, info, len, ret_len);
    if (ret_len) *ret_len = 0;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI TraceConfigureLastBranchRecord( TRACEHANDLE handle, ULONG flags, void *filters, ULONG count )
{
    FIXME("%s %#lx %p %lu: stub\n", wine_dbgstr_longlong(handle), flags, filters, count);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI QueryTraceProcessingHandle( TRACEHANDLE handle, ULONG info_class, void *in_buf, ULONG in_len,
                                         void *out_buf, ULONG out_len, ULONG *ret_len )
{
    FIXME("%s %lu %p %lu %p %lu %p: stub\n", wine_dbgstr_longlong(handle), info_class,
          in_buf, in_len, out_buf, out_len, ret_len);
    if (ret_len) *ret_len = 0;
    return ERROR_INVALID_HANDLE;
}

ULONG WINAPI SetTraceCallback( const GUID *guid, PEVENT_CALLBACK callback )
{
    FIXME("%s %p: stub\n", debugstr_guid(guid), callback);
    if (!guid || !callback) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI RemoveTraceCallback( const GUID *guid )
{
    FIXME("%s: stub\n", debugstr_guid(guid));
    if (!guid) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI EventAccessControl( GUID *guid, ULONG operation, PSID sid, ULONG rights, BOOLEAN allow_or_deny )
{
    FIXME("%s %lu %p %#lx %u: stub\n", debugstr_guid(guid), operation, sid, rights, allow_or_deny);
    if (!guid) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI EventAccessQuery( GUID *guid, PSECURITY_DESCRIPTOR sd, ULONG *buf_size )
{
    FIXME("%s %p %p: stub\n", debugstr_guid(guid), sd, buf_size);
    if (!guid || !buf_size) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

ULONG WINAPI EventAccessRemove( GUID *guid )
{
    FIXME("%s: stub\n", debugstr_guid(guid));
    if (!guid) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

TRACEHANDLE WINAPI OpenTraceFromFile( const WCHAR *logfile, const void *options, void *header )
{
    FIXME("%s %p %p: stub\n", debugstr_w(logfile), options, header);
    SetLastError( logfile ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_PARAMETER );
    return INVALID_PROCESSTRACE_HANDLE;
}

TRACEHANDLE WINAPI OpenTraceFromBufferStream( const void *options, void *complete_cb, void *context )
{
    FIXME("%p %p %p: stub\n", options, complete_cb, context);
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return INVALID_PROCESSTRACE_HANDLE;
}

TRACEHANDLE WINAPI OpenTraceFromRealTimeLogger( const WCHAR *logger_name, const void *options, void *header )
{
    FIXME("%s %p %p: stub\n", debugstr_w(logger_name), options, header);
    SetLastError( logger_name ? ERROR_WMI_INSTANCE_NOT_FOUND : ERROR_INVALID_PARAMETER );
    return INVALID_PROCESSTRACE_HANDLE;
}

TRACEHANDLE WINAPI OpenTraceFromRealTimeLoggerWithAllocationOptions(
    const WCHAR *logger_name, const void *options, ULONG_PTR alloc_size, HANDLE mem_partition, void *header )
{
    FIXME("%s %p %#Ix %p %p: stub\n", debugstr_w(logger_name), options, alloc_size, mem_partition, header);
    SetLastError( logger_name ? ERROR_WMI_INSTANCE_NOT_FOUND : ERROR_INVALID_PARAMETER );
    return INVALID_PROCESSTRACE_HANDLE;
}

ULONG WINAPI ProcessTraceAddBufferToBufferStream( TRACEHANDLE handle, const void *buffer, ULONG buffer_size )
{
    FIXME("%s %p %lu: stub\n", wine_dbgstr_longlong(handle), buffer, buffer_size);
    return ERROR_INVALID_HANDLE;
}

ULONG WINAPI ProcessTraceBufferIncrementReference( TRACEHANDLE handle, const void *buffer )
{
    FIXME("%s %p: stub\n", wine_dbgstr_longlong(handle), buffer);
    return ERROR_INVALID_HANDLE;
}

ULONG WINAPI ProcessTraceBufferDecrementReference( const void *buffer )
{
    FIXME("%p: stub\n", buffer);
    return ERROR_INVALID_PARAMETER;
}

ULONG WINAPI EtwQueryRealtimeConsumer( void *a1, void *a2, void *a3, void *a4 )
{
    FIXME("%p %p %p %p: stub\n", a1, a2, a3, a4);
    return ERROR_CALL_NOT_IMPLEMENTED;
}
