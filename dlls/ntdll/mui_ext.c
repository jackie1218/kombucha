/*
 * NtDll Extended MUI, Locale, Registry, Environment, Time, and BootStatus functions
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

extern ULONGLONG WINAPI RtlGetInterruptTimePrecise( LARGE_INTEGER *perf_counter );

/* =====================================================================
 * Locale, Culture, MUI, and UI Language functions
 * ===================================================================== */

BOOLEAN WINAPI RtlCultureNameToLCID( const UNICODE_STRING *name, LCID *lcid )
{
    if (!name || !lcid) return FALSE;
    return RtlLocaleNameToLcid( name->Buffer, lcid, 0 ) == STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlLCIDToCultureName( LCID lcid, UNICODE_STRING *name )
{
    if (!name) return FALSE;
    return RtlLcidToLocaleName( lcid, name, 0, FALSE ) == STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetParentLocaleName( const WCHAR *locale_name, UNICODE_STRING *parent_name,
                                        ULONG flags, BOOLEAN allocate )
{
    static const WCHAR empty[] = L"";
    const WCHAR *last_dash;
    USHORT len;

    if (!locale_name || !parent_name) return STATUS_INVALID_PARAMETER;
    last_dash = wcsrchr( locale_name, '-' );
    len = last_dash ? (USHORT)((last_dash - locale_name) * sizeof(WCHAR)) : 0;

    if (allocate)
    {
        parent_name->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, len + sizeof(WCHAR) );
        if (!parent_name->Buffer) return STATUS_NO_MEMORY;
        parent_name->MaximumLength = len + sizeof(WCHAR);
    }
    else if (parent_name->MaximumLength < len + sizeof(WCHAR))
    {
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (len) memcpy( parent_name->Buffer, locale_name, len );
    else memcpy( parent_name->Buffer, empty, sizeof(WCHAR) );
    parent_name->Buffer[len / sizeof(WCHAR)] = 0;
    parent_name->Length = len;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetThreadLangIdByIndex( HANDLE thread, ULONG index, LANGID *lang_id, ULONG flags )
{
    if (!lang_id) return STATUS_INVALID_PARAMETER;
    *lang_id = 0x0409;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetUILanguageInfo( ULONG flags, const WCHAR *languages, WCHAR *fallback,
                                      ULONG *fallback_len, ULONG *attributes )
{
    if (fallback_len) *fallback_len = 0;
    if (attributes) *attributes = 0;
    return STATUS_SUCCESS;
}

void WINAPI RtlCleanUpTEBLangLists( void )
{
}

NTSTATUS WINAPI RtlRestoreThreadPreferredUILanguages( HANDLE saved )
{
    if (saved) RtlFreeHeap( GetProcessHeap(), 0, saved );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetThreadPreferredUILanguages2( ULONG flags, const WCHAR *languages,
                                                   ULONG *num_languages, void **snapshot )
{
    if (snapshot) *snapshot = NULL;
    return RtlSetThreadPreferredUILanguages( flags, languages, num_languages );
}

NTSTATUS WINAPI RtlpConvertCultureNamesToLCIDs( const WCHAR *names, LCID *lcids )
{
    if (!names || !lcids) return STATUS_INVALID_PARAMETER;
    *lcids = 0x0409;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpConvertLCIDsToCultureNames( const LCID *lcids, WCHAR *names )
{
    if (!lcids || !names) return STATUS_INVALID_PARAMETER;
    names[0] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpGetLCIDFromLangInfoNode( void *reg_info, void *lang_node, LCID *lcid )
{
    if (lcid) *lcid = 0x0409;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpGetNameFromLangInfoNode( void *reg_info, void *lang_node, UNICODE_STRING *name )
{
    if (name) name->Length = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpGetSystemDefaultUILanguage( LANGID *lang_id, BOOLEAN check_mui )
{
    return NtQueryDefaultUILanguage( lang_id );
}

NTSTATUS WINAPI RtlpGetUserOrMachineUILanguage4NLS( ULONG flags, LANGID *lang_id, UNICODE_STRING *name )
{
    if (lang_id) *lang_id = 0x0409;
    if (name) name->Length = 0;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlpIsQualifiedLanguage( ULONG flags, const WCHAR *lang, BOOLEAN *qualified )
{
    if (qualified) *qualified = (lang != NULL && lang[0] != 0);
    return TRUE;
}

NTSTATUS WINAPI RtlpLoadMachineUIByPolicy( void *reg_info, ULONG flags, void *out )
{
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI RtlpLoadUserUIByPolicy( void *reg_info, ULONG flags, void *out )
{
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI RtlpRefreshCachedUILanguage( const WCHAR *lang, ULONG flags )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpSetInstallLanguage( LANGID lang_id, ULONG flags )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpSetPreferredUILanguages( ULONG flags, const WCHAR *languages, ULONG *num_languages )
{
    if (num_languages) *num_languages = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpSetUserPreferredUILanguages( ULONG flags, const WCHAR *languages, ULONG *num_languages )
{
    if (num_languages) *num_languages = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpVerifyAndCommitUILanguageSettings( void *settings )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpInitializeLangRegistryInfo( void **reg_info )
{
    if (!reg_info) return STATUS_INVALID_PARAMETER;
    *reg_info = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, 64 );
    return *reg_info ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

NTSTATUS WINAPI RtlpCreateProcessRegistryInfo( void **reg_info )
{
    return RtlpInitializeLangRegistryInfo( reg_info );
}

NTSTATUS WINAPI RtlpMuiFreeLangRegistryInfo( void *reg_info )
{
    if (reg_info) RtlFreeHeap( GetProcessHeap(), 0, reg_info );
    return STATUS_SUCCESS;
}

void * WINAPI RtlpMuiRegCreateRegistryInfo( void )
{
    return RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, 64 );
}

void WINAPI RtlpMuiRegFreeRegistryInfo( void *reg_info, ULONG flags )
{
    if (reg_info) RtlFreeHeap( GetProcessHeap(), 0, reg_info );
}

NTSTATUS WINAPI RtlpMuiRegLoadRegistryInfo( ULONG flags, void *reg_info )
{
    return reg_info ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlpCleanupRegistryKeys( void )
{
    return STATUS_SUCCESS;
}

/* =====================================================================
 * Registry, Environment, and Time extensions
 * ===================================================================== */

NTSTATUS WINAPI RtlQueryRegistryValueWithFallback( HANDLE primary_key, HANDLE fallback_key,
                                                   const UNICODE_STRING *value_name,
                                                   ULONG buf_len, ULONG *type,
                                                   void *buffer, ULONG *ret_len )
{
    BYTE stack_buf[256];
    KEY_VALUE_PARTIAL_INFORMATION *info = (KEY_VALUE_PARTIAL_INFORMATION *)stack_buf;
    ULONG needed = 0;
    NTSTATUS status;

    if (!value_name) return STATUS_INVALID_PARAMETER;
    status = NtQueryValueKey( primary_key, value_name, KeyValuePartialInformation,
                              info, sizeof(stack_buf), &needed );
    if (status == STATUS_OBJECT_NAME_NOT_FOUND && fallback_key)
        status = NtQueryValueKey( fallback_key, value_name, KeyValuePartialInformation,
                                  info, sizeof(stack_buf), &needed );
    if (status == STATUS_BUFFER_OVERFLOW || status == STATUS_BUFFER_TOO_SMALL)
    {
        info = RtlAllocateHeap( GetProcessHeap(), 0, needed );
        if (!info) return STATUS_NO_MEMORY;
        status = NtQueryValueKey( primary_key, value_name, KeyValuePartialInformation,
                                  info, needed, &needed );
        if (status == STATUS_OBJECT_NAME_NOT_FOUND && fallback_key)
            status = NtQueryValueKey( fallback_key, value_name, KeyValuePartialInformation,
                                      info, needed, &needed );
    }
    if (!status)
    {
        if (type) *type = info->Type;
        if (ret_len) *ret_len = info->DataLength;
        if (buffer && buf_len >= info->DataLength)
            memcpy( buffer, info->Data, info->DataLength );
        else if (buf_len < info->DataLength)
            status = STATUS_BUFFER_TOO_SMALL;
    }
    if ((BYTE *)info != stack_buf) RtlFreeHeap( GetProcessHeap(), 0, info );
    return status;
}

NTSTATUS WINAPI RtlCreateEnvironmentEx( const void *src_env, void **new_env, ULONG flags )
{
    return RtlCreateEnvironment( (flags & 1) != 0, (PWSTR *)new_env );
}

NTSTATUS WINAPI RtlSetEnvironmentStrings( WCHAR *new_env, SIZE_T env_size )
{
    TRACE( "(%p, %Iu)\n", new_env, env_size );
    if (!new_env) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetEnvironmentVar( WCHAR **env, const WCHAR *name, SIZE_T name_len,
                                      const WCHAR *value, SIZE_T value_len )
{
    UNICODE_STRING name_u, val_u;

    if (!name || name_len > 0x7fff || value_len > 0x7fff) return STATUS_INVALID_PARAMETER;
    name_u.Buffer = (WCHAR *)name;
    name_u.Length = (USHORT)(name_len * sizeof(WCHAR));
    name_u.MaximumLength = name_u.Length;
    val_u.Buffer = (WCHAR *)value;
    val_u.Length = (USHORT)(value_len * sizeof(WCHAR));
    val_u.MaximumLength = val_u.Length;
    return RtlSetEnvironmentVariable( env, &name_u, value ? &val_u : NULL );
}

NTSTATUS WINAPI RtlSetDynamicTimeZoneInformation( const RTL_DYNAMIC_TIME_ZONE_INFORMATION *tz )
{
    TRACE( "(%p)\n", tz );
    return STATUS_PRIVILEGE_NOT_HELD;
}

NTSTATUS WINAPI RtlpCheckDynamicTimeZoneInformation( const RTL_DYNAMIC_TIME_ZONE_INFORMATION *tz, ULONG flags )
{
    return tz ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlGetMultiTimePrecise( ULONGLONG *times, ULONG requested_mask, ULONG *returned_mask )
{
    LARGE_INTEGER sys_time, perf;
    ULONGLONG intr;

    if (!times || !returned_mask) return STATUS_INVALID_PARAMETER;
    *returned_mask = 0;
    if (requested_mask & 1)
    {
        intr = RtlGetInterruptTimePrecise( &perf );
        times[0] = intr;
        *returned_mask |= 1;
    }
    if (requested_mask & 2)
    {
        NtQuerySystemTime( &sys_time );
        times[1] = (ULONGLONG)sys_time.QuadPart;
        *returned_mask |= 2;
    }
    if (requested_mask & 4)
    {
        RtlQueryPerformanceCounter( &perf );
        times[2] = (ULONGLONG)perf.QuadPart;
        *returned_mask |= 4;
    }
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlpTimeFieldsToTime( PTIME_FIELDS fields, PLARGE_INTEGER time, void *reserved )
{
    return RtlTimeFieldsToTime( fields, time );
}

void WINAPI RtlpTimeToTimeFields( const LARGE_INTEGER *time, PTIME_FIELDS fields, void *reserved )
{
    RtlTimeToTimeFields( (PLARGE_INTEGER)time, fields );
}

NTSTATUS WINAPI RtlConvertHostPerfCounterToPerfCounter( ULONGLONG host_counter, ULONGLONG host_freq,
                                                        ULONGLONG *guest_counter )
{
    if (!guest_counter) return STATUS_INVALID_PARAMETER;
    *guest_counter = host_counter;
    return STATUS_SUCCESS;
}

/* =====================================================================
 * BootStatus & System Global Data
 * ===================================================================== */

NTSTATUS WINAPI RtlCreateBootStatusDataFile( const UNICODE_STRING *file_name )
{
    TRACE( "(%s)\n", debugstr_us(file_name) );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlLockBootStatusData( HANDLE *file_handle )
{
    if (!file_handle) return STATUS_INVALID_PARAMETER;
    *file_handle = (HANDLE)0x1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUnlockBootStatusData( HANDLE file_handle )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetSetBootStatusData( HANDLE file_handle, BOOLEAN read, ULONG data_class,
                                         void *buffer, ULONG buffer_size, ULONG *return_length )
{
    if (read && buffer && buffer_size) memset( buffer, 0, buffer_size );
    if (return_length) *return_length = buffer_size;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlRestoreBootStatusDefaults( HANDLE file_handle )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlRestoreSystemBootStatusDefaults( void )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetSystemBootStatus( ULONG data_class, void *buffer, ULONG size, ULONG *ret_len )
{
    if (buffer && size) memset( buffer, 0, size );
    if (ret_len) *ret_len = size;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetSystemBootStatusEx( void *items, ULONG count, ULONG flags )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetSystemBootStatus( ULONG data_class, const void *buffer, ULONG size, ULONG *ret_len )
{
    if (ret_len) *ret_len = size;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetSystemBootStatusEx( void *items, ULONG count, ULONG flags )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlCheckPortableOperatingSystem( BOOLEAN *is_portable )
{
    if (!is_portable) return STATUS_INVALID_PARAMETER;
    *is_portable = FALSE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlSetPortableOperatingSystem( BOOLEAN is_portable )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlCreateSystemVolumeInformationFolder( const UNICODE_STRING *volume_root )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetSystemGlobalData( ULONG data_id, void *buffer, ULONG size )
{
    if (!buffer || !size) return STATUS_INVALID_PARAMETER;
    memset( buffer, 0, size );
    return STATUS_SUCCESS;
}
