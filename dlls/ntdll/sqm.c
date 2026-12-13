/*
 * NtDll WinSqm, Telemetry, ShipAssert, Wer, SwitchBranch (Sb), and ApiSet functions
 *
 * Copyright 2026 Wine contributors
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
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/* =====================================================================
 * WinSqm functions (no-op telemetry stubs matching Windows 11 26100)
 * ===================================================================== */

void WINAPI WinSqmAddToAverageDWORD( void *session, ULONG id, ULONG value ) {}
void WINAPI WinSqmAddToStream( void *session, ULONG id, ULONG count, const void *entries ) {}
void WINAPI WinSqmAddToStreamEx( void *session, ULONG id, ULONG count, const void *entries, ULONG flags ) {}
ULONG WINAPI WinSqmCheckEscalationAddToStreamEx( void *session, ULONG id, ULONG count, const void *entries, ULONG flags ) { return 0; }
ULONG WINAPI WinSqmCheckEscalationSetDWORD( void *session, ULONG id, ULONG value, void *escalation ) { return 0; }
ULONG WINAPI WinSqmCheckEscalationSetDWORD64( void *session, ULONG id, ULONGLONG value, void *escalation ) { return 0; }
ULONG WINAPI WinSqmCheckEscalationSetString( void *session, ULONG id, const WCHAR *str, void *escalation ) { return 0; }
BOOL WINAPI WinSqmCommonDatapointDelete( ULONG id ) { return TRUE; }
BOOL WINAPI WinSqmCommonDatapointSetDWORD( void *session, ULONG id, ULONG value ) { return TRUE; }
BOOL WINAPI WinSqmCommonDatapointSetDWORD64( void *session, ULONG id, ULONGLONG value ) { return TRUE; }
BOOL WINAPI WinSqmCommonDatapointSetStreamEx( void *session, ULONG id, ULONG count, const void *entries, ULONG flags ) { return TRUE; }
BOOL WINAPI WinSqmCommonDatapointSetString( void *session, ULONG id, const WCHAR *str ) { return TRUE; }
BOOL WINAPI WinSqmEventEnabled( const void *descriptor, const GUID *session_guid ) { return FALSE; }
ULONG WINAPI WinSqmEventWrite( const void *descriptor, ULONG count, const void *data ) { return 0; }
BOOL WINAPI WinSqmGetEscalationRuleStatus( const GUID *rule_id, ULONG *status ) { return FALSE; }

NTSTATUS WINAPI WinSqmGetInstrumentationProperty( ULONG prop, ULONG flags, WCHAR *buf, ULONG *len )
{
    if (buf) *buf = 0;
    if (len) *len = 0;
    return STATUS_SUCCESS;
}

BOOL WINAPI WinSqmIsOptedInEx( ULONG flags ) { return FALSE; }
BOOL WINAPI WinSqmIsSessionDisabled( const GUID *session_guid ) { return TRUE; }
void WINAPI WinSqmSetDWORD64( void *session, ULONG id, ULONGLONG value ) {}
BOOL WINAPI WinSqmSetEscalationInfo( void *session, ULONG id, ULONG flags, void *info ) { return TRUE; }
void WINAPI WinSqmSetIfMinDWORD( void *session, ULONG id, ULONG value ) {}
void WINAPI WinSqmSetString( void *session, ULONG id, const WCHAR *str ) {}
HANDLE WINAPI WinSqmStartSessionForPartner( const GUID *session_guid, ULONG id, ULONG flags, ULONG partner ) { return INVALID_HANDLE_VALUE; }
NTSTATUS WINAPI WinSqmStartSqmOptinListener( void ) { return STATUS_SUCCESS; }

NTSTATUS WINAPI RtlReportSqmEscalation( void *a1, ULONG a2, void *a3, ULONG a4, void *a5, ULONG a6 )
{
    return STATUS_SUCCESS;
}

/* =====================================================================
 * ShipAssert, Wer, and Telemetry Assert functions
 * ===================================================================== */

void WINAPI ShipAssert( ULONG id, ULONG info )
{
    TRACE( "(%#lx, %#lx)\n", id, info );
}

NTSTATUS WINAPI ShipAssertGetBufferInfo( void **buffer, ULONG *size )
{
    TRACE( "(%p, %p)\n", buffer, size );
    if (buffer) *buffer = NULL;
    if (size) *size = 0;
    return STATUS_SUCCESS;
}

void WINAPI ShipAssertMsgA( ULONG id, ULONG info, const char *msg )
{
    TRACE( "(%#lx, %#lx, %s)\n", id, info, debugstr_a(msg) );
}

void WINAPI ShipAssertMsgW( ULONG id, ULONG info, const WCHAR *msg )
{
    TRACE( "(%#lx, %#lx, %s)\n", id, info, debugstr_w(msg) );
}

void WINAPI MicrosoftTelemetryAssertTriggeredUM( void *args )
{
    TRACE( "(%p)\n", args );
}

NTSTATUS WINAPI WerReportExceptionWorker( void *context )
{
    TRACE( "(%p)\n", context );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI WerReportSQMEvent( ULONG a1, ULONG a2, ULONG a3, ULONG a4 )
{
    TRACE( "(%#lx, %#lx, %#lx, %#lx)\n", a1, a2, a3, a4 );
    return STATUS_SUCCESS;
}

/* =====================================================================
 * SwitchBranch (Sb) and ApiSet functions
 * ===================================================================== */

void * WINAPI SbSelectProcedure( ULONG scenario, ULONG version, void *context, ULONG flags )
{
    TRACE( "(%#lx, %lu, %p, %#lx)\n", scenario, version, context, flags );
    return NULL;
}

NTSTATUS WINAPI SbExecuteProcedure( ULONG scenario, ULONG version, void *context, ULONG flags, void *arg )
{
    TRACE( "(%#lx, %lu, %p, %#lx, %p)\n", scenario, version, context, flags, arg );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI ApiSetQuerySchema( const void **schema, ULONG *version )
{
    TRACE( "(%p, %p)\n", schema, version );
    if (schema) *schema = NtCurrentTeb()->Peb->ApiSetMap;
    if (version) *version = 6;
    return NtCurrentTeb()->Peb->ApiSetMap ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}

NTSTATUS WINAPI ApiSetGetImplementationHost( const UNICODE_STRING *api_set, const UNICODE_STRING *parent,
                                             UNICODE_STRING *host )
{
    TRACE( "(%s, %s, %p)\n", debugstr_us(api_set), debugstr_us(parent), host );
    if (!api_set || !host) return STATUS_INVALID_PARAMETER;
    host->Length = 0;
    host->MaximumLength = 0;
    host->Buffer = NULL;
    return STATUS_NOT_FOUND;
}
