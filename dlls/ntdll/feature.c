/*
 * NtDll Feature Management and AppModel/Capability functions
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

extern NTSTATUS WINAPI RtlGetAppContainerSidType( PSID sid, ULONG *sid_type );

static volatile LONG feature_change_token = 1;
static volatile LONG64 feature_change_stamp = 1;

typedef struct _RTL_FEATURE_CONFIGURATION_LOCAL
{
    ULONG FeatureId;
    ULONG Flags;
    ULONG VariantPayload;
} RTL_FEATURE_CONFIGURATION_LOCAL;

/***********************************************************************
 *      RtlGetFeatureToggleConfiguration   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetFeatureToggleConfiguration( ULONG feature_id, ULONGLONG flags, ULONG *config )
{
    TRACE( "(%lu, %I64x, %p)\n", feature_id, flags, config );

    if (!config) return STATUS_INVALID_PARAMETER;
    *config = 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlGetFeatureTogglesChangeToken   (NTDLL.@)
 */
ULONG WINAPI RtlGetFeatureTogglesChangeToken( void )
{
    return (ULONG)feature_change_token;
}

/***********************************************************************
 *      RtlNotifyFeatureToggleUsage   (NTDLL.@)
 */
NTSTATUS WINAPI RtlNotifyFeatureToggleUsage( ULONG feature_id, ULONGLONG flags, ULONG usage_kind )
{
    TRACE( "(%lu, %I64x, %lu)\n", feature_id, flags, usage_kind );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlLogUnexpectedCodepath   (NTDLL.@)
 */
void WINAPI RtlLogUnexpectedCodepath( void *context )
{
    TRACE( "(%p)\n", context );
}

/***********************************************************************
 *      RtlQueryFeatureConfiguration   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryFeatureConfiguration( ULONG feature_id, ULONG config_type,
                                              ULONGLONG *change_stamp, void *configuration )
{
    TRACE( "(%lu, %lu, %p, %p)\n", feature_id, config_type, change_stamp, configuration );

    if (!configuration) return STATUS_INVALID_PARAMETER;
    if (change_stamp) *change_stamp = (ULONGLONG)feature_change_stamp;
    memset( configuration, 0, sizeof(RTL_FEATURE_CONFIGURATION_LOCAL) );
    return STATUS_NO_MORE_MATCHES;
}

/***********************************************************************
 *      RtlQueryInternalFeatureConfiguration   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryInternalFeatureConfiguration( ULONG feature_id, ULONG config_type,
                                                      ULONGLONG *change_stamp, void *configuration )
{
    return RtlQueryFeatureConfiguration( feature_id, config_type, change_stamp, configuration );
}

/***********************************************************************
 *      RtlQueryAllFeatureConfigurations   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryAllFeatureConfigurations( ULONG config_type, ULONGLONG *change_stamp,
                                                  void *configurations, SIZE_T *count )
{
    TRACE( "(%lu, %p, %p, %p)\n", config_type, change_stamp, configurations, count );

    if (!count) return STATUS_INVALID_PARAMETER;
    if (change_stamp) *change_stamp = (ULONGLONG)feature_change_stamp;
    *count = 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryAllInternalFeatureConfigurations   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryAllInternalFeatureConfigurations( ULONG config_type, ULONGLONG *change_stamp,
                                                          void *configurations, SIZE_T *count )
{
    return RtlQueryAllFeatureConfigurations( config_type, change_stamp, configurations, count );
}

/***********************************************************************
 *      RtlQueryAllInternalRuntimeFeatureConfigurations   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryAllInternalRuntimeFeatureConfigurations( ULONG config_type, ULONG reserved,
                                                                 ULONGLONG *change_stamp,
                                                                 void *configurations, SIZE_T *count )
{
    TRACE( "(%lu, %lu, %p, %p, %p)\n", config_type, reserved, change_stamp, configurations, count );
    return RtlQueryAllFeatureConfigurations( config_type, change_stamp, configurations, count );
}

/***********************************************************************
 *      RtlQueryFeatureConfigurationChangeStamp   (NTDLL.@)
 */
ULONGLONG WINAPI RtlQueryFeatureConfigurationChangeStamp( void )
{
    return (ULONGLONG)feature_change_stamp;
}

/***********************************************************************
 *      RtlSetFeatureConfigurations   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSetFeatureConfigurations( const ULONGLONG *previous_stamp, ULONG config_type,
                                             const void *updates, SIZE_T update_count )
{
    TRACE( "(%p, %lu, %p, %Iu)\n", previous_stamp, config_type, updates, update_count );
    InterlockedIncrement64( &feature_change_stamp );
    InterlockedIncrement( &feature_change_token );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlOverwriteFeatureConfigurationBuffer   (NTDLL.@)
 */
NTSTATUS WINAPI RtlOverwriteFeatureConfigurationBuffer( ULONG config_type, const ULONGLONG *change_stamp,
                                                        const void *buffer, ULONG buffer_size )
{
    TRACE( "(%lu, %p, %p, %lu)\n", config_type, change_stamp, buffer, buffer_size );
    InterlockedIncrement64( &feature_change_stamp );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlRegisterFeatureConfigurationChangeNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlRegisterFeatureConfigurationChangeNotification( void *callback, void *context,
                                                                   ULONGLONG *change_stamp,
                                                                   void **registration )
{
    TRACE( "(%p, %p, %p, %p)\n", callback, context, change_stamp, registration );

    if (!callback || !registration) return STATUS_INVALID_PARAMETER;
    if (change_stamp) *change_stamp = (ULONGLONG)feature_change_stamp;
    *registration = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(void *) * 2 );
    if (!*registration) return STATUS_NO_MEMORY;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlUnregisterFeatureConfigurationChangeNotification   (NTDLL.@)
 */
void WINAPI RtlUnregisterFeatureConfigurationChangeNotification( void *registration )
{
    TRACE( "(%p)\n", registration );
    if (registration) RtlFreeHeap( GetProcessHeap(), 0, registration );
}

/***********************************************************************
 *      RtlNotifyFeatureUsage   (NTDLL.@)
 */
NTSTATUS WINAPI RtlNotifyFeatureUsage( const void *report )
{
    TRACE( "(%p)\n", report );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlSubscribeForFeatureUsageNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSubscribeForFeatureUsageNotification( const void *subscriptions, SIZE_T count )
{
    TRACE( "(%p, %Iu)\n", subscriptions, count );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlUnsubscribeFromFeatureUsageNotifications   (NTDLL.@)
 */
NTSTATUS WINAPI RtlUnsubscribeFromFeatureUsageNotifications( const void *subscriptions, SIZE_T count )
{
    TRACE( "(%p, %Iu)\n", subscriptions, count );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryFeatureUsageNotificationSubscriptions   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryFeatureUsageNotificationSubscriptions( void *subscriptions, SIZE_T *count )
{
    TRACE( "(%p, %p)\n", subscriptions, count );
    if (!count) return STATUS_INVALID_PARAMETER;
    *count = 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlIsFeatureEnabledForEnterprise   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsFeatureEnabledForEnterprise( ULONG feature_id )
{
    TRACE( "(%lu)\n", feature_id );
    return FALSE;
}

/***********************************************************************
 *      RtlIsEnclaveFeaturePresent   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsEnclaveFeaturePresent( ULONG feature )
{
    TRACE( "(%#lx)\n", feature );
    return FALSE;
}

/***********************************************************************
 *      RtlIsStateSeparationEnabled   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsStateSeparationEnabled( void )
{
    return FALSE;
}

/***********************************************************************
 *      RtlOsDeploymentState   (NTDLL.@)
 */
ULONG WINAPI RtlOsDeploymentState( ULONG flags )
{
    TRACE( "(%#lx)\n", flags );
    return 1; /* OS_DEPLOYMENT_STANDARD */
}

/***********************************************************************
 *      RtlInitializeAtomPackage   (NTDLL.@)
 */
NTSTATUS WINAPI RtlInitializeAtomPackage( ULONG reserved )
{
    TRACE( "(%#lx)\n", reserved );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlAppxIsFileOwnedByTrustedInstaller   (NTDLL.@)
 */
NTSTATUS WINAPI RtlAppxIsFileOwnedByTrustedInstaller( HANDLE file, BOOLEAN *is_owned )
{
    TRACE( "(%p, %p)\n", file, is_owned );
    if (!is_owned) return STATUS_INVALID_PARAMETER;
    *is_owned = FALSE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCapabilityCheck   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCapabilityCheck( HANDLE token, const UNICODE_STRING *capability, BOOLEAN *has_capability )
{
    TRACE( "(%p, %s, %p)\n", token, debugstr_us(capability), has_capability );
    if (!capability || !has_capability) return STATUS_INVALID_PARAMETER;
    *has_capability = TRUE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlCapabilityCheckForSingleSessionSku   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCapabilityCheckForSingleSessionSku( HANDLE token, const UNICODE_STRING *capability,
                                                       BOOLEAN *has_capability )
{
    return RtlCapabilityCheck( token, capability, has_capability );
}

/***********************************************************************
 *      RtlIsCapabilitySid   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsCapabilitySid( PSID sid )
{
    static const SID_IDENTIFIER_AUTHORITY app_pkg_auth = { SECURITY_APP_PACKAGE_AUTHORITY };
    const SID *s = sid;

    if (!sid || !RtlValidSid( sid )) return FALSE;
    return !memcmp( &s->IdentifierAuthority, &app_pkg_auth, sizeof(app_pkg_auth) ) &&
           s->SubAuthorityCount >= 2 && s->SubAuthority[0] == 3; /* SECURITY_CAPABILITY_BASE_RID */
}

/***********************************************************************
 *      RtlIsPackageSid   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsPackageSid( PSID sid )
{
    ULONG sid_type = 0;
    return RtlGetAppContainerSidType( sid, &sid_type ) == STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlGetAppContainerParent   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetAppContainerParent( PSID app_container_sid, PSID *parent_sid )
{
    static const SID_IDENTIFIER_AUTHORITY app_pkg_auth = { SECURITY_APP_PACKAGE_AUTHORITY };
    const SID *s = app_container_sid;
    ULONG sid_type = 0;
    SID *out;
    ULONG size;

    TRACE( "(%p, %p)\n", app_container_sid, parent_sid );

    if (!parent_sid) return STATUS_INVALID_PARAMETER;
    *parent_sid = NULL;

    if (RtlGetAppContainerSidType( app_container_sid, &sid_type ) != STATUS_SUCCESS || sid_type != 1)
        return STATUS_INVALID_SID;

    size = RtlLengthRequiredSid( SECURITY_APP_PACKAGE_RID_COUNT );
    out = RtlAllocateHeap( GetProcessHeap(), 0, size );
    if (!out) return STATUS_NO_MEMORY;

    RtlInitializeSid( out, (PSID_IDENTIFIER_AUTHORITY)&app_pkg_auth, SECURITY_APP_PACKAGE_RID_COUNT );
    memcpy( out->SubAuthority, s->SubAuthority, SECURITY_APP_PACKAGE_RID_COUNT * sizeof(DWORD) );
    *parent_sid = out;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlIsParentOfChildAppContainer   (NTDLL.@)
 */
BOOLEAN WINAPI RtlIsParentOfChildAppContainer( PSID parent_sid, PSID child_sid )
{
    PSID actual_parent = NULL;
    BOOLEAN match = FALSE;

    if (!parent_sid || !child_sid) return FALSE;
    if (RtlGetAppContainerParent( child_sid, &actual_parent ) == STATUS_SUCCESS)
    {
        match = RtlEqualSid( parent_sid, actual_parent );
        RtlFreeHeap( GetProcessHeap(), 0, actual_parent );
    }
    return match;
}

/***********************************************************************
 *      RtlGetAppContainerNamedObjectPath   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetAppContainerNamedObjectPath( HANDLE token, PSID app_container_sid,
                                                   BOOLEAN relative, UNICODE_STRING *path )
{
    static const WCHAR base_path[] = L"\\BaseNamedObjects";
    USHORT bytes = sizeof(base_path) - sizeof(WCHAR);

    TRACE( "(%p, %p, %u, %p)\n", token, app_container_sid, relative, path );

    if (!path) return STATUS_INVALID_PARAMETER;
    path->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, bytes + sizeof(WCHAR) );
    if (!path->Buffer) return STATUS_NO_MEMORY;
    memcpy( path->Buffer, base_path, bytes + sizeof(WCHAR) );
    path->Length = bytes;
    path->MaximumLength = bytes + sizeof(WCHAR);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlGetPersistedStateLocation   (NTDLL.@)
 */
NTSTATUS WINAPI RtlGetPersistedStateLocation( const WCHAR *source_id, const WCHAR *custom_value,
                                              const WCHAR *default_path, ULONG target_type,
                                              WCHAR *target_buffer, ULONG target_buffer_length,
                                              ULONG *required_length )
{
    ULONG len;

    TRACE( "(%s, %s, %s, %lu, %p, %lu, %p)\n", debugstr_w(source_id), debugstr_w(custom_value),
           debugstr_w(default_path), target_type, target_buffer, target_buffer_length, required_length );

    if (!source_id) return STATUS_INVALID_PARAMETER;
    if (!default_path) return STATUS_OBJECT_NAME_NOT_FOUND;

    len = (wcslen( default_path ) + 1) * sizeof(WCHAR);
    if (required_length) *required_length = len;
    if (!target_buffer || target_buffer_length < len)
        return STATUS_BUFFER_TOO_SMALL;

    memcpy( target_buffer, default_path, len );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryPackageClaims   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryPackageClaims( HANDLE token, WCHAR *pkg_full_name, SIZE_T *pkg_size,
                                       WCHAR *app_id, SIZE_T *app_id_size, GUID *dynamic_id,
                                       void *pkg_info, void *app_info )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p, %p)\n", token, pkg_full_name, pkg_size,
           app_id, app_id_size, dynamic_id, pkg_info, app_info );
    return STATUS_NOT_FOUND;
}

/***********************************************************************
 *      RtlpGetDeviceFamilyInfoEnum   (NTDLL.@)
 */
void WINAPI RtlpGetDeviceFamilyInfoEnum( ULONGLONG *version, DWORD *family, DWORD *form )
{
    RtlGetDeviceFamilyInfoEnum( version, family, form );
}

#ifdef _WIN64
/***********************************************************************
 *      RtlWow64GetCpuAreaEnabledFeatures   (NTDLL.@)
 */
ULONGLONG WINAPI RtlWow64GetCpuAreaEnabledFeatures( ULONG *context_flags )
{
    if (!context_flags) return 0;
    if (*context_flags & 0x10000)
        return RtlGetEnabledExtendedFeatures( ~0ULL );
    return 0;
}
#endif
