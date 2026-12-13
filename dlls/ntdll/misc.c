/*
 * Helper functions for ntdll
 *
 * Copyright 2000 Juergen Schmied
 * Copyright 2010 Marcus Meissner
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

#include <time.h>

#include "ntstatus.h"
#include "wine/debug.h"
#include "ntdll_misc.h"
#include "wmistr.h"
#include "evntrace.h"
#include "evntprov.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

LPCSTR debugstr_us( const UNICODE_STRING *us )
{
    if (!us) return "<null>";
    return debugstr_wn(us->Buffer, us->Length / sizeof(WCHAR));
}

static int __cdecl compare_wrapper(void *ctx, const void *e1, const void *e2)
{
    int (__cdecl *compare)( const void *, const void * ) = ctx;
    return compare( e1, e2 );
}

static inline void swap(char *l, char *r, size_t size)
{
    char tmp;

    while(size--) {
        tmp = *l;
        *l++ = *r;
        *r++ = tmp;
    }
}

static void small_sort(void *base, size_t nmemb, size_t size,
        int (CDECL *compar)(void *, const void *, const void *), void *context)
{
    size_t e, i;
    char *max, *p;

    for(e=nmemb; e>1; e--) {
        max = base;
        for(i=1; i<e; i++) {
            p = (char*)base + i*size;
            if(compar(context, p, max) > 0)
                max = p;
        }

        if(p != max)
            swap(p, max, size);
    }
}

static void quick_sort(void *base, size_t nmemb, size_t size,
        int (CDECL *compar)(void *, const void *, const void *), void *context)
{
    size_t stack_lo[8*sizeof(size_t)], stack_hi[8*sizeof(size_t)];
    size_t beg, end, lo, hi, med;
    int stack_pos;

    stack_pos = 0;
    stack_lo[stack_pos] = 0;
    stack_hi[stack_pos] = nmemb-1;

#define X(i) ((char*)base+size*(i))
    while(stack_pos >= 0) {
        beg = stack_lo[stack_pos];
        end = stack_hi[stack_pos--];

        if(end-beg < 8) {
            small_sort(X(beg), end-beg+1, size, compar, context);
            continue;
        }

        lo = beg;
        hi = end;
        med = lo + (hi-lo+1)/2;
        if(compar(context, X(lo), X(med)) > 0)
            swap(X(lo), X(med), size);
        if(compar(context, X(lo), X(hi)) > 0)
            swap(X(lo), X(hi), size);
        if(compar(context, X(med), X(hi)) > 0)
            swap(X(med), X(hi), size);

        lo++;
        hi--;
        while(1) {
            while(lo <= hi) {
                if(lo!=med && compar(context, X(lo), X(med))>0)
                    break;
                lo++;
            }

            while(med != hi) {
                if(compar(context, X(hi), X(med)) <= 0)
                    break;
                hi--;
            }

            if(hi < lo)
                break;

            swap(X(lo), X(hi), size);
            if(hi == med)
                med = lo;
            lo++;
            hi--;
        }

        while(hi > beg) {
            if(hi!=med && compar(context, X(hi), X(med))!=0)
                break;
            hi--;
        }

        if(hi-beg >= end-lo) {
            stack_lo[++stack_pos] = beg;
            stack_hi[stack_pos] = hi;
            stack_lo[++stack_pos] = lo;
            stack_hi[stack_pos] = end;
        }else {
            stack_lo[++stack_pos] = lo;
            stack_hi[stack_pos] = end;
            stack_lo[++stack_pos] = beg;
            stack_hi[stack_pos] = hi;
        }
    }
#undef X
}


/*********************************************************************
 *                  qsort_s   (NTDLL.@)
 */
void __cdecl qsort_s( void *base, size_t nmemb, size_t size,
                      int (__cdecl *compar)(void *, const void *, const void *), void *context )
{
    const size_t total_size = nmemb * size;

    if (!base && nmemb) return;
    if (!size) return;
    if (!compar) return;
    if (total_size / size != nmemb) return;
    if (nmemb < 2) return;
    quick_sort( base, nmemb, size, compar, context );
}


/*********************************************************************
 *                  qsort   (NTDLL.@)
 */
void __cdecl qsort( void *base, size_t nmemb, size_t size,
                    int (__cdecl *compar)(const void *, const void *) )
{
    qsort_s( base, nmemb, size, compare_wrapper, compar );
}


/*********************************************************************
 *                  bsearch_s   (NTDLL.@)
 */
void * __cdecl bsearch_s( const void *key, const void *base, size_t nmemb, size_t size,
                          int (__cdecl *compare)(void *, const void *, const void *), void *ctx )
{
    SSIZE_T min = 0;
    SSIZE_T max = nmemb - 1;

    if (!size) return NULL;
    if (!compare) return NULL;

    while (min <= max)
    {
        SSIZE_T cursor = min + (max - min) / 2;
        int ret = compare(ctx, key,(const char *)base+(cursor*size));
        if (!ret)
            return (char*)base+(cursor*size);
        if (ret < 0)
            max = cursor - 1;
        else
            min = cursor + 1;
    }
    return NULL;
}


/*********************************************************************
 *                  bsearch   (NTDLL.@)
 */
void * __cdecl bsearch( const void *key, const void *base, size_t nmemb,
                        size_t size, int (__cdecl *compar)(const void *, const void *) )
{
    return bsearch_s( key, base, nmemb, size, compare_wrapper, compar );
}



/*********************************************************************
 *                  _lfind   (NTDLL.@)
 */
void * __cdecl _lfind( const void *key, const void *base, unsigned int *nmemb,
                       size_t size, int(__cdecl *compar)(const void *, const void *) )
{
    size_t i, n = *nmemb;

    for (i=0;i<n;i++)
        if (!compar(key,(char*)base+(size*i)))
            return (char*)base+(size*i);
    return NULL;
}

/******************************************************************************
 *                  WinSqmEndSession   (NTDLL.@)
 */
NTSTATUS WINAPI WinSqmEndSession(HANDLE session)
{
    FIXME("(%p): stub\n", session);
    return STATUS_NOT_IMPLEMENTED;
}

/*********************************************************************
 *          WinSqmIncrementDWORD (NTDLL.@)
 */
void WINAPI WinSqmIncrementDWORD(DWORD unk1, DWORD unk2, DWORD unk3)
{
    FIXME("(%ld, %ld, %ld): stub\n", unk1, unk2, unk3);
}

/*********************************************************************
 *                  WinSqmIsOptedIn   (NTDLL.@)
 */
BOOL WINAPI WinSqmIsOptedIn(void)
{
    FIXME("(): stub\n");
    return FALSE;
}

/******************************************************************************
 *                  WinSqmStartSession   (NTDLL.@)
 */
HANDLE WINAPI WinSqmStartSession(GUID *sessionguid, DWORD sessionid, DWORD unknown1)
{
    FIXME("(%p, 0x%lx, 0x%lx): stub\n", sessionguid, sessionid, unknown1);
    return INVALID_HANDLE_VALUE;
}

/***********************************************************************
 *          WinSqmSetDWORD (NTDLL.@)
 */
void WINAPI WinSqmSetDWORD(HANDLE session, DWORD datapoint_id, DWORD datapoint_value)
{
    FIXME("(%p, %ld, %ld): stub\n", session, datapoint_id, datapoint_value);
}

/******************************************************************************
 *          WinSqmSetIfMaxDWORD (NTDLL.@)
 */
void WINAPI WinSqmSetIfMaxDWORD(DWORD unk1, DWORD unk2, DWORD unk3)
{
    FIXME("(0x%lx, 0x%lx, 0x%lx): stub\n", unk1, unk2, unk3);
}

/******************************************************************************
 *                  EtwEventActivityIdControl (NTDLL.@)
 */
ULONG WINAPI EtwEventActivityIdControl(ULONG code, GUID *guid)
{
    static int once;

    if (!once++) FIXME("0x%lx, %p: stub\n", code, guid);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventProviderEnabled (NTDLL.@)
 */
BOOLEAN WINAPI EtwEventProviderEnabled( REGHANDLE handle, UCHAR level, ULONGLONG keyword )
{
    WARN("%s, %u, %s: stub\n", wine_dbgstr_longlong(handle), level, wine_dbgstr_longlong(keyword));
    return FALSE;
}

/******************************************************************************
 *                  EtwEventRegister (NTDLL.@)
 */
ULONG WINAPI EtwEventRegister( LPCGUID provider, PENABLECALLBACK callback, PVOID context,
                PREGHANDLE handle )
{
    WARN("(%s, %p, %p, %p) stub.\n", debugstr_guid(provider), callback, context, handle);

    if (!handle) return ERROR_INVALID_PARAMETER;

    *handle = 0xdeadbeef;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventUnregister (NTDLL.@)
 */
ULONG WINAPI EtwEventUnregister( REGHANDLE handle )
{
    WARN("(%s) stub.\n", wine_dbgstr_longlong(handle));
    return ERROR_SUCCESS;
}

/*********************************************************************
 *                  EtwEventSetInformation   (NTDLL.@)
 */
ULONG WINAPI EtwEventSetInformation( REGHANDLE handle, EVENT_INFO_CLASS class, void *info,
                                     ULONG length )
{
    FIXME("(%s, %u, %p, %lu) stub\n", wine_dbgstr_longlong(handle), class, info, length);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventWriteString   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteString( REGHANDLE handle, UCHAR level, ULONGLONG keyword, PCWSTR string )
{
    FIXME("%s, %u, %s, %s: stub\n", wine_dbgstr_longlong(handle), level,
          wine_dbgstr_longlong(keyword), debugstr_w(string));
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventWriteTransfer   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteTransfer( REGHANDLE handle, PCEVENT_DESCRIPTOR descriptor, LPCGUID activity,
                                    LPCGUID related, ULONG count, PEVENT_DATA_DESCRIPTOR data )
{
    FIXME("%s, %p, %s, %s, %lu, %p: stub\n", wine_dbgstr_longlong(handle), descriptor,
          debugstr_guid(activity), debugstr_guid(related), count, data);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwRegisterTraceGuidsW (NTDLL.@)
 *
 * Register an event trace provider and the event trace classes that it uses
 * to generate events.
 *
 * PARAMS
 *  RequestAddress     [I]   ControlCallback function
 *  RequestContext     [I]   Optional provider-defined context
 *  ControlGuid        [I]   GUID of the registering provider
 *  GuidCount          [I]   Number of elements in the TraceGuidReg array
 *  TraceGuidReg       [I/O] Array of TRACE_GUID_REGISTRATION structures
 *  MofImagePath       [I]   not supported, set to NULL
 *  MofResourceName    [I]   not supported, set to NULL
 *  RegistrationHandle [O]   Provider's registration handle
 *
 * RETURNS
 *  Success: ERROR_SUCCESS
 *  Failure: System error code
 */
ULONG WINAPI EtwRegisterTraceGuidsW( WMIDPREQUEST RequestAddress,
                void *RequestContext, const GUID *ControlGuid, ULONG GuidCount,
                TRACE_GUID_REGISTRATION *TraceGuidReg, const WCHAR *MofImagePath,
                const WCHAR *MofResourceName, TRACEHANDLE *RegistrationHandle )
{
    WARN("(%p, %p, %s, %lu, %p, %s, %s, %p): stub\n", RequestAddress, RequestContext,
          debugstr_guid(ControlGuid), GuidCount, TraceGuidReg, debugstr_w(MofImagePath),
          debugstr_w(MofResourceName), RegistrationHandle);

    if (TraceGuidReg)
    {
        ULONG i;
        for (i = 0; i < GuidCount; i++)
        {
            FIXME("  register trace class %s\n", debugstr_guid(TraceGuidReg[i].Guid));
            TraceGuidReg[i].RegHandle = (HANDLE)0xdeadbeef;
        }
    }
    *RegistrationHandle = (TRACEHANDLE)0xdeadbeef;
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwRegisterTraceGuidsA (NTDLL.@)
 */
ULONG WINAPI EtwRegisterTraceGuidsA( WMIDPREQUEST RequestAddress,
                void *RequestContext, const GUID *ControlGuid, ULONG GuidCount,
                TRACE_GUID_REGISTRATION *TraceGuidReg, const char *MofImagePath,
                const char *MofResourceName, TRACEHANDLE *RegistrationHandle )
{
    WARN("(%p, %p, %s, %lu, %p, %s, %s, %p): stub\n", RequestAddress, RequestContext,
          debugstr_guid(ControlGuid), GuidCount, TraceGuidReg, debugstr_a(MofImagePath),
          debugstr_a(MofResourceName), RegistrationHandle);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwUnregisterTraceGuids (NTDLL.@)
 */
ULONG WINAPI EtwUnregisterTraceGuids( TRACEHANDLE RegistrationHandle )
{
    if (!RegistrationHandle)
         return ERROR_INVALID_PARAMETER;

    WARN("%s: stub\n", wine_dbgstr_longlong(RegistrationHandle));
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventEnabled (NTDLL.@)
 */
BOOLEAN WINAPI EtwEventEnabled( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor )
{
    WARN("(%s, %p): stub\n", wine_dbgstr_longlong(handle), descriptor);
    return FALSE;
}

/******************************************************************************
 *                  EtwEventWrite (NTDLL.@)
 */
ULONG WINAPI EtwEventWrite( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor, ULONG count,
    EVENT_DATA_DESCRIPTOR *data )
{
    FIXME("(%s, %p, %lu, %p): stub\n", wine_dbgstr_longlong(handle), descriptor, count, data);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwEventWriteEx (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteEx( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor, ULONG64 filter,
                            ULONG flags, const GUID *activity_id, const GUID *related_activity_id,
                            ULONG data_count, EVENT_DATA_DESCRIPTOR *data )
{
    FIXME( "(%s, %p, %#I64x, %lu, %p, %p, %lu, %p): stub\n", wine_dbgstr_longlong(handle), descriptor, filter,
           flags, activity_id, related_activity_id, data_count, data );
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwGetTraceEnableFlags (NTDLL.@)
 */
ULONG WINAPI EtwGetTraceEnableFlags( TRACEHANDLE handle )
{
    FIXME("(%s) stub\n", wine_dbgstr_longlong(handle));
    return 0;
}

/******************************************************************************
 *                  EtwGetTraceEnableLevel (NTDLL.@)
 */
UCHAR WINAPI EtwGetTraceEnableLevel( TRACEHANDLE handle )
{
    FIXME("(%s) stub\n", wine_dbgstr_longlong(handle));
    return TRACE_LEVEL_VERBOSE;
}

/******************************************************************************
 *                  EtwGetTraceLoggerHandle (NTDLL.@)
 */
TRACEHANDLE WINAPI EtwGetTraceLoggerHandle( PVOID buf )
{
    FIXME("(%p) stub\n", buf);
    return INVALID_PROCESSTRACE_HANDLE;
}

/******************************************************************************
 *                  EtwLogTraceEvent (NTDLL.@)
 */
ULONG WINAPI EtwLogTraceEvent( TRACEHANDLE SessionHandle, PEVENT_TRACE_HEADER EventTrace )
{
    FIXME("%s %p\n", wine_dbgstr_longlong(SessionHandle), EventTrace);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 *                  EtwTraceMessageVa (NTDLL.@)
 */
ULONG WINAPI EtwTraceMessageVa( TRACEHANDLE handle, ULONG flags, LPGUID guid, USHORT number,
                                va_list args )
{
    FIXME("(%s %lx %s %d) : stub\n", wine_dbgstr_longlong(handle), flags, debugstr_guid(guid), number);
    return ERROR_SUCCESS;
}

/******************************************************************************
 *                  EtwTraceMessage (NTDLL.@)
 */
ULONG WINAPIV EtwTraceMessage( TRACEHANDLE handle, ULONG flags, LPGUID guid, /*USHORT*/ ULONG number, ... )
{
    va_list valist;
    ULONG ret;

    va_start( valist, number );
    ret = EtwTraceMessageVa( handle, flags, guid, number, valist );
    va_end( valist );
    return ret;
}


/*********************************************************************
 *                  DbgQueryDebugFilterState   (NTDLL.@)
 */
NTSTATUS WINAPI DbgQueryDebugFilterState( ULONG component_id, ULONG level )
{
    return NtQueryDebugFilterState( component_id, level );
}


/*********************************************************************
 *                  DbgSetDebugFilterState   (NTDLL.@)
 */
NTSTATUS WINAPI DbgSetDebugFilterState( ULONG component_id, ULONG level, BOOLEAN state )
{
    return NtSetDebugFilterState( component_id, level, state );
}


/*********************************************************************
 *                  EtwEventWriteFull   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteFull( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor, USHORT event_property,
                                const GUID *activity, const GUID *related_activity, ULONG count,
                                EVENT_DATA_DESCRIPTOR *data )
{
    return EtwEventWriteTransfer( handle, descriptor, activity, related_activity, count, data );
}


/*********************************************************************
 *                  EtwEventWriteNoRegistration   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteNoRegistration( const GUID *provider_id, const EVENT_DESCRIPTOR *descriptor,
                                          ULONG count, EVENT_DATA_DESCRIPTOR *data )
{
    TRACE( "(%s, %p, %lu, %p)\n", debugstr_guid(provider_id), descriptor, count, data );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwEventWriteStartScenario   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteStartScenario( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor,
                                         ULONG count, EVENT_DATA_DESCRIPTOR *data )
{
    return EtwEventWrite( handle, descriptor, count, data );
}


/*********************************************************************
 *                  EtwEventWriteEndScenario   (NTDLL.@)
 */
ULONG WINAPI EtwEventWriteEndScenario( REGHANDLE handle, const EVENT_DESCRIPTOR *descriptor,
                                       ULONG count, EVENT_DATA_DESCRIPTOR *data )
{
    return EtwEventWrite( handle, descriptor, count, data );
}


/*********************************************************************
 *                  EtwRegisterSecurityProvider   (NTDLL.@)
 */
ULONG WINAPI EtwRegisterSecurityProvider( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwCheckCoverage   (NTDLL.@)
 */
ULONG WINAPI EtwCheckCoverage( const GUID *provider_id )
{
    TRACE( "(%s)\n", debugstr_guid(provider_id) );
    return 0;
}


/*********************************************************************
 *                  DbgPrintReturnControlC   (NTDLL.@)
 */
ULONG WINAPIV DbgPrintReturnControlC( const char *fmt, ... )
{
    va_list args;
    ULONG ret;

    va_start( args, fmt );
    ret = vDbgPrintExWithPrefix( "", ~0u, 0, fmt, args );
    va_end( args );
    return ret;
}


/*********************************************************************
 *                  DbgUiConvertStateChangeStructureEx   (NTDLL.@)
 */
NTSTATUS WINAPI DbgUiConvertStateChangeStructureEx( DBGUI_WAIT_STATE_CHANGE *state,
                                                    DEBUG_EVENT *event )
{
    return DbgUiConvertStateChangeStructure( state, event );
}


/*********************************************************************
 *                  EtwCreateTraceInstanceId   (NTDLL.@)
 */
ULONG WINAPI EtwCreateTraceInstanceId( HANDLE reg_handle, void *inst_info )
{
    TRACE( "(%p, %p)\n", reg_handle, inst_info );
    if (!reg_handle || !inst_info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwDeliverDataBlock   (NTDLL.@)
 */
ULONG WINAPI EtwDeliverDataBlock( void *data_block )
{
    TRACE( "(%p)\n", data_block );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwEnumerateProcessRegGuids   (NTDLL.@)
 */
NTSTATUS WINAPI EtwEnumerateProcessRegGuids( void *buffer, ULONG length, ULONG *return_length )
{
    TRACE( "(%p, %lu, %p)\n", buffer, length, return_length );
    if (return_length) *return_length = 0;
    return STATUS_SUCCESS;
}


/*********************************************************************
 *                  EtwNotificationRegister   (NTDLL.@)
 */
ULONG WINAPI EtwNotificationRegister( const GUID *guid, ULONG type, void *callback,
                                      void *context, REGHANDLE *reg_handle )
{
    TRACE( "(%s, %lu, %p, %p, %p)\n", debugstr_guid(guid), type, callback, context, reg_handle );
    if (!reg_handle) return ERROR_INVALID_PARAMETER;
    *reg_handle = 0xdeadbeef;
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwNotificationUnregister   (NTDLL.@)
 */
ULONG WINAPI EtwNotificationUnregister( REGHANDLE reg_handle, void **context )
{
    TRACE( "(%I64x, %p)\n", reg_handle, context );
    if (context) *context = NULL;
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwProcessPrivateLoggerRequest   (NTDLL.@)
 */
ULONG WINAPI EtwProcessPrivateLoggerRequest( void *request )
{
    TRACE( "(%p)\n", request );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwReplyNotification   (NTDLL.@)
 */
ULONG WINAPI EtwReplyNotification( void *notification )
{
    TRACE( "(%p)\n", notification );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwSendNotification   (NTDLL.@)
 */
ULONG WINAPI EtwSendNotification( void *data_block, ULONG receive_type, void *reply_buf,
                                  ULONG reply_len, ULONG *returned_len )
{
    TRACE( "(%p, %lu, %p, %lu, %p)\n", data_block, receive_type, reply_buf, reply_len, returned_len );
    if (returned_len) *returned_len = 0;
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwSetMark   (NTDLL.@)
 */
ULONG WINAPI EtwSetMark( TRACEHANDLE handle, void *mark_info, ULONG size )
{
    TRACE( "(%I64x, %p, %lu)\n", handle, mark_info, size );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwTraceEventInstance   (NTDLL.@)
 */
ULONG WINAPI EtwTraceEventInstance( TRACEHANDLE handle, void *event_trace,
                                    void *inst_info, void *parent_inst_info )
{
    TRACE( "(%I64x, %p, %p, %p)\n", handle, event_trace, inst_info, parent_inst_info );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwWriteUMSecurityEvent   (NTDLL.@)
 */
ULONG WINAPI EtwWriteUMSecurityEvent( const EVENT_DESCRIPTOR *descriptor, USHORT event_id,
                                      ULONG count, EVENT_DATA_DESCRIPTOR *data )
{
    TRACE( "(%p, %u, %lu, %p)\n", descriptor, event_id, count, data );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EtwpCreateEtwThread   (NTDLL.@)
 */
HANDLE WINAPI EtwpCreateEtwThread( void *start_address, void *param )
{
    HANDLE thread = NULL;
    CLIENT_ID cid;

    TRACE( "(%p, %p)\n", start_address, param );
    if (RtlCreateUserThread( GetCurrentProcess(), NULL, FALSE, 0, 0, 0,
                             start_address, param, &thread, &cid ))
        return NULL;
    return thread;
}


/*********************************************************************
 *                  EtwpGetCpuSpeed   (NTDLL.@)
 */
NTSTATUS WINAPI EtwpGetCpuSpeed( ULONG *cpu_speed )
{
    TRACE( "(%p)\n", cpu_speed );
    if (!cpu_speed) return STATUS_INVALID_PARAMETER;
    *cpu_speed = 2400;
    return STATUS_SUCCESS;
}


/*********************************************************************
 *                  EvtIntReportEventAndSourceAsync   (NTDLL.@)
 */
ULONG WINAPI EvtIntReportEventAndSourceAsync( HANDLE reg_handle, const WCHAR *source, USHORT type,
                                              USHORT category, ULONG event_id, PSID user_sid,
                                              USHORT num_strings, ULONG data_size,
                                              const WCHAR **strings, void *raw_data, void *reserved )
{
    TRACE( "(%p, %s, %u, %u, %lu, %p, %u, %lu, %p, %p, %p)\n", reg_handle, debugstr_w(source),
           type, category, event_id, user_sid, num_strings, data_size, strings, raw_data, reserved );
    return ERROR_SUCCESS;
}


/*********************************************************************
 *                  EvtIntReportAuthzEventAndSourceAsync   (NTDLL.@)
 */
ULONG WINAPI EvtIntReportAuthzEventAndSourceAsync( HANDLE reg_handle, const WCHAR *source, USHORT type,
                                                   USHORT category, ULONG event_id, PSID user_sid,
                                                   USHORT num_strings, ULONG data_size,
                                                   const WCHAR **strings, void *raw_data, void *reserved )
{
    return EvtIntReportEventAndSourceAsync( reg_handle, source, type, category, event_id,
                                            user_sid, num_strings, data_size, strings, raw_data, reserved );
}
