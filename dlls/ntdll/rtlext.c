/*
 * NtDll Extended Process, Thread, Exception, Profiling, TraceDatabase, Image,
 * CorrelationVector, Placeholder, WoW64, and Utility functions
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
 * ActivationContext, FLS, TLS, Thread/Process helpers
 * ===================================================================== */

NTSTATUS WINAPI RtlAllocateActivationContextStack( ACTIVATION_CONTEXT_STACK **stack )
{
    ACTIVATION_CONTEXT_STACK *s;

    if (!stack) return STATUS_INVALID_PARAMETER;
    s = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*s) );
    if (!s) return STATUS_NO_MEMORY;
    InitializeListHead( &s->FrameListCache );
    *stack = s;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlFlsAllocEx( PFLS_CALLBACK_FUNCTION callback, ULONG flags, ULONG *index )
{
    return RtlFlsAlloc( callback, index );
}

void * WINAPI RtlFlsGetValue2( ULONG index )
{
    void *val = NULL;
    if (RtlFlsGetValue( index, &val ) != STATUS_SUCCESS) return NULL;
    return val;
}

NTSTATUS WINAPI RtlTlsAlloc( ULONG *index )
{
    ULONG idx;
    if (!index) return STATUS_INVALID_PARAMETER;
    idx = RtlFindClearBitsAndSet( NtCurrentTeb()->Peb->TlsBitmap, 1, 0 );
    if (idx == ~0u) return STATUS_NO_MEMORY;
    NtCurrentTeb()->TlsSlots[idx] = NULL;
    *index = idx;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlTlsFree( ULONG index )
{
    if (index >= 64) return STATUS_INVALID_PARAMETER;
    NtCurrentTeb()->TlsSlots[index] = NULL;
    RtlClearBits( NtCurrentTeb()->Peb->TlsBitmap, index, 1 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlTlsSetValue( ULONG index, void *value )
{
    if (index >= 64) return STATUS_INVALID_PARAMETER;
    NtCurrentTeb()->TlsSlots[index] = value;
    return STATUS_SUCCESS;
}

static ULONGLONG current_wob_ticket = 0;

void WINAPI RtlClearThreadWorkOnBehalfTicket( void )
{
    current_wob_ticket = 0;
}

NTSTATUS WINAPI RtlGetThreadWorkOnBehalfTicket( ULONGLONG *ticket, ULONG *flags )
{
    if (ticket) *ticket = current_wob_ticket;
    if (flags) *flags = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetThreadWorkOnBehalfTicket( const ULONGLONG *ticket )
{
    current_wob_ticket = ticket ? *ticket : 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryPriorityForWobTicket( const ULONGLONG *ticket, ULONG *priority )
{
    if (!ticket || !priority) return STATUS_INVALID_PARAMETER;
    *priority = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryQosForWobTicket( const ULONGLONG *ticket, ULONG flags, ULONG *qos )
{
    if (!ticket || !qos) return STATUS_INVALID_PARAMETER;
    *qos = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlCloneUserProcess( ULONG flags, PSECURITY_DESCRIPTOR proc_sd,
                                     PSECURITY_DESCRIPTOR thread_sd, HANDLE debug_port,
                                     RTL_USER_PROCESS_INFORMATION *info )
{
    FIXME( "(%#lx, %p, %p, %p, %p): stub\n", flags, proc_sd, thread_sd, debug_port, info );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlCreateProcessParametersWithTemplate( RTL_USER_PROCESS_PARAMETERS **params,
                                                        const RTL_USER_PROCESS_PARAMETERS *tpl,
                                                        ULONG flags )
{
    if (!params) return STATUS_INVALID_PARAMETER;
    return RtlCreateProcessParametersEx( params, tpl ? (UNICODE_STRING *)&tpl->ImagePathName : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->DllPath : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->CurrentDirectory.DosPath : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->CommandLine : NULL,
                                         tpl ? tpl->Environment : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->WindowTitle : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->Desktop : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->ShellInfo : NULL,
                                         tpl ? (UNICODE_STRING *)&tpl->RuntimeInfo : NULL, flags );
}

NTSTATUS WINAPI RtlCreateProcessReflection( HANDLE process, ULONG flags, void *start_routine,
                                            void *start_ctx, HANDLE event, void *reflection_info )
{
    FIXME( "(%p, %#lx, %p, %p, %p, %p): stub\n", process, flags, start_routine, start_ctx, event, reflection_info );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlCreateUserProcessEx( const UNICODE_STRING *path, RTL_USER_PROCESS_PARAMETERS *params,
                                        void *ext_params, RTL_USER_PROCESS_INFORMATION *info, ULONG flags )
{
    return RtlCreateUserProcess( (UNICODE_STRING *)path, 0, params, NULL, NULL, NULL, FALSE, NULL, NULL, info );
}

NTSTATUS WINAPI RtlEnableThreadProfiling( HANDLE thread, ULONG flags, ULONGLONG hw_counters, HANDLE *perf_handle )
{
    if (!perf_handle) return STATUS_INVALID_PARAMETER;
    *perf_handle = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ULONG) );
    return *perf_handle ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

NTSTATUS WINAPI RtlDisableThreadProfiling( HANDLE perf_handle )
{
    if (!perf_handle) return STATUS_INVALID_PARAMETER;
    RtlFreeHeap( GetProcessHeap(), 0, perf_handle );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryThreadProfiling( HANDLE thread, BOOLEAN *enabled )
{
    if (!enabled) return STATUS_INVALID_PARAMETER;
    *enabled = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlReadThreadProfilingData( HANDLE perf_handle, ULONG flags, void *perf_data )
{
    if (!perf_handle || !perf_data) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

ULONG WINAPI RtlGetActiveConsoleId( void )
{
    return NtCurrentTeb()->Peb->SessionId;
}

HANDLE WINAPI RtlGetConsoleSessionForegroundProcessId( void )
{
    return NtCurrentTeb()->ClientId.UniqueProcess;
}

USHORT WINAPI RtlGetCurrentThreadPrimaryGroup( void )
{
    return 0;
}

BOOLEAN WINAPI RtlIsCurrentThreadAttachExempt( void )
{
    return FALSE;
}

BOOLEAN WINAPI RtlIsThreadWithinLoaderCallout( void )
{
    return FALSE;
}

NTSTATUS WINAPI RtlRegisterThreadWithCsrss( void )
{
    return STATUS_SUCCESS;
}

NTSTATUS __cdecl RtlSetProcessIsCritical( BOOLEAN new_val, BOOLEAN *old_val, BOOLEAN check_flag )
{
    if (old_val) *old_val = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS __cdecl RtlSetThreadIsCritical( BOOLEAN new_val, BOOLEAN *old_val, BOOLEAN check_flag )
{
    if (old_val) *old_val = FALSE;
    return STATUS_SUCCESS;
}

static char proc_placeholder_mode = 0; /* PHCM_APPLICATION_DEFAULT */
static char thread_placeholder_mode = 0;

char WINAPI RtlSetProcessPlaceholderCompatibilityMode( char mode )
{
    char old = proc_placeholder_mode;
    proc_placeholder_mode = mode;
    return old;
}

char WINAPI RtlQueryThreadPlaceholderCompatibilityMode( void )
{
    return thread_placeholder_mode;
}

char WINAPI RtlSetThreadPlaceholderCompatibilityMode( char mode )
{
    char old = thread_placeholder_mode;
    thread_placeholder_mode = mode;
    return old;
}

void WINAPI RtlSetProxiedProcessId( ULONG pid )
{
    TRACE( "(%lu)\n", pid );
}

void WINAPI RtlSetThreadPoolStartFunc( void *start_fn, void *exit_fn )
{
    TRACE( "(%p, %p)\n", start_fn, exit_fn );
}

void WINAPI RtlSetThreadSubProcessTag( void *tag )
{
    NtCurrentTeb()->SubProcessTag = tag;
}

BOOLEAN WINAPI RtlValidProcessProtection( UCHAR protection )
{
    return TRUE;
}

/* =====================================================================
 * Exception, Pointer Encoding, CFG, and WoW64 helpers
 * ===================================================================== */

LONG WINAPI RtlKnownExceptionFilter( EXCEPTION_POINTERS *ep )
{
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI RtlUnhandledExceptionFilter2( EXCEPTION_POINTERS *ep, ULONG flags )
{
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI RtlUnhandledExceptionFilter( EXCEPTION_POINTERS *ep )
{
    return RtlUnhandledExceptionFilter2( ep, 0 );
}

NTSTATUS WINAPI RtlReportExceptionEx( EXCEPTION_RECORD *rec, CONTEXT *ctx, ULONG flags,
                                      ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%p, %p, %#lx)\n", rec, ctx, flags );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlReportException( EXCEPTION_RECORD *rec, CONTEXT *ctx, ULONG flags )
{
    return RtlReportExceptionEx( rec, ctx, flags, 0, 0 );
}

NTSTATUS WINAPI RtlReportSilentProcessExit( HANDLE process, NTSTATUS exit_status )
{
    TRACE( "(%p, %#lx)\n", process, exit_status );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlWerpReportException( ULONG pid, HANDLE shared_mem, ULONG flags,
                                        void *p4, void *p5, ULONG *p6 )
{
    TRACE( "(%lu, %p, %#lx)\n", pid, shared_mem, flags );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlRaiseCustomSystemEventTrigger( const void *config )
{
    if (!config) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

ULONG WINAPI RtlLogStackBackTrace( void )
{
    return 0;
}

void * WINAPI RtlGetReturnAddressHijackTarget( void )
{
    return NULL;
}

NTSTATUS WINAPI RtlGuardCheckLongJumpTarget( void *target, ULONG flags, ULONG *result )
{
    if (result) *result = 1;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlValidateUserCallTarget( void *target, ULONG flags )
{
    return target != NULL;
}

NTSTATUS WINAPI RtlEncodeRemotePointer( HANDLE process, void *ptr, void **encoded )
{
    if (!encoded) return STATUS_INVALID_PARAMETER;
    *encoded = RtlEncodePointer( ptr );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlDecodeRemotePointer( HANDLE process, void *ptr, void **decoded )
{
    if (!decoded) return STATUS_INVALID_PARAMETER;
    *decoded = RtlDecodePointer( ptr );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlWow64CallFunction64( ULONG a1, ULONG a2, ULONG a3, ULONG a4, ULONG a5, ULONG a6, ULONG a7 )
{
    return STATUS_NOT_IMPLEMENTED;
}

USHORT WINAPI RtlWow64GetEquivalentMachineCHPE( USHORT machine )
{
    return machine;
}

NTSTATUS WINAPI RtlWow64LogMessageInEventLogger( ULONG a1, const WCHAR *a2, NTSTATUS a3 )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpQueryProcessDebugInformationRemote( PDEBUG_BUFFER buf )
{
    if (!buf) return STATUS_INVALID_PARAMETER;
    return RtlQueryProcessDebugInformation( HandleToULong( NtCurrentTeb()->ClientId.UniqueProcess ),
                                            buf->InfoClassMask, buf );
}

#ifdef _WIN64
static LIST_ENTRY rtl_func_table_list_head = { &rtl_func_table_list_head, &rtl_func_table_list_head };

void WINAPI RtlCaptureContext2( CONTEXT *context )
{
    RtlCaptureContext( context );
}

LIST_ENTRY * WINAPI RtlGetFunctionTableListHead( void )
{
    return &rtl_func_table_list_head;
}

NTSTATUS WINAPI RtlPrepareForProcessCloning( void )
{
    return STATUS_SUCCESS;
}

void WINAPI RtlCompleteProcessCloning( BOOLEAN is_child )
{
}

NTSTATUS WINAPI RtlCreateUserFiberShadowStack( void *a1, SIZE_T a2, void **a3 )
{
    if (a3) *a3 = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlFreeUserFiberShadowStack( void *stack )
{
    return STATUS_SUCCESS;
}

void WINAPI RtlRaiseNoncontinuableException( EXCEPTION_RECORD *rec, CONTEXT *ctx )
{
    if (rec) rec->ExceptionFlags |= EXCEPTION_NONCONTINUABLE;
    RtlRaiseException( rec );
}

void WINAPI RtlRaiseExceptionForReturnAddressHijack( void )
{
    EXCEPTION_RECORD rec;
    memset( &rec, 0, sizeof(rec) );
    rec.ExceptionCode = STATUS_STACK_BUFFER_OVERRUN;
    rec.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
    RtlRaiseException( &rec );
}

NTSTATUS WINAPI RtlWow64ChangeProcessState( HANDLE process, ULONG a2, ULONG a3, void *a4 )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlWow64ChangeThreadState( HANDLE thread, ULONG a2, ULONG a3, void *a4 )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlWow64SuspendProcess( HANDLE process )
{
    return NtSuspendProcess( process );
}

NTSTATUS WINAPI RtlpQueryProcessDebugInformationFromWow64( ULONG flags, PDEBUG_BUFFER buf )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlpWow64CtxFromAmd64( ULONG flags, const CONTEXT *amd64, void *wow_ctx )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlpWow64GetContextOnAmd64( HANDLE thread, void *ctx )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlpWow64SetContextOnAmd64( HANDLE thread, const void *ctx )
{
    return STATUS_NOT_IMPLEMENTED;
}
#endif

#ifdef __i386__
ULONG WINAPI NtWow64GetCurrentProcessorNumber( void )
{
    return NtGetCurrentProcessorNumber();
}

void WINAPI NtWow64GetCurrentProcessorNumberEx( PROCESSOR_NUMBER *num )
{
    RtlGetCurrentProcessorNumberEx( num );
}

NTSTATUS WINAPI NtWow64DebuggerCall( ULONG service, ULONG a1, ULONG a2, ULONG a3, ULONG a4 )
{
    return STATUS_NOT_IMPLEMENTED;
}
#endif

/* =====================================================================
 * TraceDatabase, DebugInfo, Image, CorrelationVector, Placeholder, Misc
 * ===================================================================== */

typedef struct _RTL_TRACE_DB_LOCAL
{
    RTL_SRWLOCK lock;
    ULONG buckets;
    ULONG tag;
} RTL_TRACE_DB_LOCAL;

void * WINAPI RtlTraceDatabaseCreate( ULONG buckets, SIZE_T max_size, ULONG flags, ULONG tag, void *hash_fn )
{
    RTL_TRACE_DB_LOCAL *db = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*db) );
    if (db)
    {
        RtlInitializeSRWLock( &db->lock );
        db->buckets = buckets;
        db->tag = tag;
    }
    return db;
}

BOOLEAN WINAPI RtlTraceDatabaseDestroy( void *db )
{
    if (!db) return FALSE;
    RtlFreeHeap( GetProcessHeap(), 0, db );
    return TRUE;
}

BOOLEAN WINAPI RtlTraceDatabaseAdd( void *db, ULONG count, void **trace, void **block_out )
{
    if (block_out) *block_out = NULL;
    return db != NULL;
}

BOOLEAN WINAPI RtlTraceDatabaseFind( void *db, ULONG count, void **trace, void **block_out )
{
    if (block_out) *block_out = NULL;
    return FALSE;
}

BOOLEAN WINAPI RtlTraceDatabaseEnumerate( void *db, void *enum_ctx, void **block_out )
{
    if (block_out) *block_out = NULL;
    return FALSE;
}

void WINAPI RtlTraceDatabaseLock( void *db_ptr )
{
    RTL_TRACE_DB_LOCAL *db = db_ptr;
    if (db) RtlAcquireSRWLockExclusive( &db->lock );
}

void WINAPI RtlTraceDatabaseUnlock( void *db_ptr )
{
    RTL_TRACE_DB_LOCAL *db = db_ptr;
    if (db) RtlReleaseSRWLockExclusive( &db->lock );
}

BOOLEAN WINAPI RtlTraceDatabaseValidate( void *db )
{
    return db != NULL;
}

void * WINAPI RtlCommitDebugInfo( PDEBUG_BUFFER buf, SIZE_T size )
{
    if (!buf || !size) return NULL;
    return RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, size );
}

void WINAPI RtlDeCommitDebugInfo( PDEBUG_BUFFER buf, void *ptr, SIZE_T size )
{
    if (ptr) RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

NTSTATUS WINAPI RtlSetProcessDebugInformation( HANDLE pid, ULONG mask, PDEBUG_BUFFER buf )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlComputePrivatizedDllName_U( const UNICODE_STRING *dll_name, UNICODE_STRING *real_name,
                                               UNICODE_STRING *local_name )
{
    if (!dll_name) return STATUS_INVALID_PARAMETER;
    if (real_name) *real_name = *dll_name;
    if (local_name) *local_name = *dll_name;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetImageFileMachines( const WCHAR *file_path, USHORT *machines )
{
    if (!machines) return STATUS_INVALID_PARAMETER;
#ifdef _WIN64
    *machines = IMAGE_FILE_MACHINE_AMD64;
#else
    *machines = IMAGE_FILE_MACHINE_I386;
#endif
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlImageNtHeaderEx( ULONG flags, void *base, ULONGLONG size, IMAGE_NT_HEADERS **out_headers )
{
    IMAGE_NT_HEADERS *nt;

    if (!out_headers) return STATUS_INVALID_PARAMETER;
    *out_headers = NULL;
    if (!base) return STATUS_INVALID_PARAMETER;
    nt = RtlImageNtHeader( (HMODULE)base );
    if (!nt) return STATUS_INVALID_IMAGE_FORMAT;
    *out_headers = nt;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryImageMitigationPolicy( const WCHAR *image_path, ULONG policy, ULONG flags,
                                               void *buffer, ULONG buffer_size )
{
    if (buffer && buffer_size) memset( buffer, 0, buffer_size );
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

NTSTATUS WINAPI RtlSetImageMitigationPolicy( const WCHAR *image_path, ULONG policy, ULONG flags,
                                             const void *buffer, ULONG buffer_size )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryModuleInformation( ULONG *info_len, ULONG size_per_mod, void *info_buf )
{
    if (!info_len) return STATUS_INVALID_PARAMETER;
    *info_len = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlLockModuleSection( void *address )
{
    return address ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlUnlockModuleSection( void *address )
{
    return address ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

typedef struct _CORRELATION_VECTOR_LOCAL
{
    CHAR Version;
    CHAR Vector[129];
} CORRELATION_VECTOR_LOCAL;

NTSTATUS WINAPI RtlInitializeCorrelationVector( void *cv_ptr, int version, const GUID *guid )
{
    CORRELATION_VECTOR_LOCAL *cv = cv_ptr;
    if (!cv) return STATUS_INVALID_PARAMETER;
    memset( cv, 0, sizeof(*cv) );
    cv->Version = (CHAR)(version ? version : 2);
    strcpy( cv->Vector, "AAAAAAAAAAAAAAAAAAAAAA.0" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlIncrementCorrelationVector( void *cv_ptr )
{
    CORRELATION_VECTOR_LOCAL *cv = cv_ptr;
    if (!cv) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlExtendCorrelationVector( void *cv_ptr )
{
    CORRELATION_VECTOR_LOCAL *cv = cv_ptr;
    size_t len;
    if (!cv) return STATUS_INVALID_PARAMETER;
    len = strlen( cv->Vector );
    if (len + 2 >= sizeof(cv->Vector)) return STATUS_BUFFER_OVERFLOW;
    strcat( cv->Vector, ".0" );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlValidateCorrelationVector( const void *cv_ptr )
{
    const CORRELATION_VECTOR_LOCAL *cv = cv_ptr;
    if (!cv || (cv->Version != 1 && cv->Version != 2)) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlIsPartialPlaceholder( ULONG attrs, ULONG reparse_tag )
{
    return (attrs & 0x00440000) != 0;
}

BOOLEAN WINAPI RtlIsCloudFilesPlaceholder( ULONG attrs, ULONG reparse_tag )
{
    if (!(attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return FALSE;
    return (reparse_tag & 0xffff) == 0x901a;
}

NTSTATUS WINAPI RtlIsPartialPlaceholderFileHandle( HANDLE file, BOOLEAN *is_partial )
{
    if (!is_partial) return STATUS_INVALID_PARAMETER;
    *is_partial = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlIsPartialPlaceholderFileInfo( const void *info, ULONG info_class, BOOLEAN *is_partial )
{
    if (!is_partial) return STATUS_INVALID_PARAMETER;
    *is_partial = FALSE;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlIsNonEmptyDirectoryReparsePointAllowed( ULONG reparse_tag )
{
    return (reparse_tag & 0xffff) == 0x901a;
}

void WINAPI RtlApplicationVerifierStop( ULONG_PTR code, const char *msg, ULONG_PTR p1, const char *d1,
                                        ULONG_PTR p2, const char *d2, ULONG_PTR p3, const char *d3,
                                        ULONG_PTR p4, const char *d4 )
{
    FIXME( "code=%Ix msg=%s\n", code, debugstr_a(msg) );
}

NTSTATUS WINAPI RtlCompareAltitudes( const UNICODE_STRING *a1, const UNICODE_STRING *a2 )
{
    return (NTSTATUS)RtlCompareUnicodeString( a1, a2, FALSE );
}

NTSTATUS WINAPI RtlConnectToSm( const UNICODE_STRING *port_name, HANDLE port, ULONG image_type, HANDLE *sm_port )
{
    if (sm_port) *sm_port = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlSendMsgToSm( HANDLE sm_port, void *msg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RtlFindClosestEncodableLength( ULONGLONG source_len, ULONGLONG *target_len )
{
    if (!target_len) return STATUS_INVALID_PARAMETER;
    *target_len = source_len;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetSessionProperties( ULONG flags, ULONG *props )
{
    if (props) *props = 0;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlIsApiSetImplemented( const char *contract )
{
    return contract != NULL && contract[0] != 0;
}

BOOLEAN WINAPI RtlIsMultiSessionSku( void )
{
    return FALSE;
}

BOOLEAN WINAPI RtlIsMultiUsersInSessionSku( void )
{
    return FALSE;
}

NTSTATUS WINAPI RtlQueryElevationFlags( ULONG *flags )
{
    if (!flags) return STATUS_INVALID_PARAMETER;
    *flags = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlQueryResourcePolicy( ULONG a1, ULONG a2, void *a3, ULONG a4 )
{
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlQueryValidationRunlevel( const UNICODE_STRING *name )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSwitchedVVI( const RTL_OSVERSIONINFOEXW *ver, ULONG type_mask, ULONGLONG cond_mask )
{
    return RtlVerifyVersionInfo( ver, type_mask, cond_mask );
}

ULONGLONG WINAPI RtlUdiv128( ULONGLONG high, ULONGLONG low, ULONGLONG divisor, ULONGLONG *remainder )
{
    ULONGLONG q = 0, r = high;
    int i;

    if (!divisor)
    {
        if (remainder) *remainder = 0;
        return 0;
    }
    if (!high)
    {
        if (remainder) *remainder = low % divisor;
        return low / divisor;
    }
    for (i = 63; i >= 0; i--)
    {
        ULONGLONG carry = (r >> 63) & 1;
        r = (r << 1) | ((low >> i) & 1);
        if (carry || r >= divisor)
        {
            r -= divisor;
            q |= 1ULL << i;
        }
    }
    if (remainder) *remainder = r;
    return q;
}

void WINAPI RtlXSave( void *area, ULONGLONG mask )
{
    TRACE( "(%p, %I64x)\n", area, mask );
}

void WINAPI RtlXRestore( const void *area, ULONGLONG mask )
{
    TRACE( "(%p, %I64x)\n", area, mask );
}
