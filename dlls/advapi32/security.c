/*
 * Copyright 1999, 2000 Juergen Schmied <juergen.schmied@debitel.net>
 * Copyright 2003 CodeWeavers Inc. (Ulrich Czekalla)
 * Copyright 2006 Robert Reif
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
 *
 */

#include <stdarg.h>
#include <string.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winsafer.h"
#include "winternl.h"
#include "winioctl.h"
#include "accctrl.h"
#include "sddl.h"
#include "winsvc.h"
#include "aclapi.h"
#include "objbase.h"
#include "iads.h"
#include "advapi32_misc.h"
#include "lmcons.h"
#include "userenv.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(advapi);

static DWORD trustee_to_sid(DWORD nDestinationSidLength, PSID pDestinationSid, PTRUSTEEW pTrustee);

typedef struct _MAX_SID
{
    /* same fields as struct _SID */
    BYTE Revision;
    BYTE SubAuthorityCount;
    SID_IDENTIFIER_AUTHORITY IdentifierAuthority;
    DWORD SubAuthority[SID_MAX_SUB_AUTHORITIES];
} MAX_SID;

typedef struct _AccountSid {
    WELL_KNOWN_SID_TYPE type;
    LPCWSTR account;
    LPCWSTR domain;
    SID_NAME_USE name_use;
    LPCWSTR alias;
    SID_IDENTIFIER_AUTHORITY auth;
    BYTE subauth_count;
    DWORD subauth[2];
} AccountSid;

static const AccountSid ACCOUNT_SIDS[] = {
    { WinNullSid, L"NULL SID", L"", SidTypeWellKnownGroup, NULL, { SECURITY_NULL_SID_AUTHORITY }, 1, { SECURITY_NULL_RID } },
    { WinWorldSid, L"Everyone", L"", SidTypeWellKnownGroup, NULL, { SECURITY_WORLD_SID_AUTHORITY }, 1, { SECURITY_WORLD_RID } },
    { WinLocalSid, L"LOCAL", L"", SidTypeWellKnownGroup, NULL, { SECURITY_LOCAL_SID_AUTHORITY }, 1, { SECURITY_LOCAL_RID } },
    { WinCreatorOwnerSid, L"CREATOR OWNER", L"", SidTypeWellKnownGroup, NULL, { SECURITY_CREATOR_SID_AUTHORITY }, 1, { SECURITY_CREATOR_OWNER_RID } },
    { WinCreatorGroupSid, L"CREATOR GROUP", L"", SidTypeWellKnownGroup, NULL, { SECURITY_CREATOR_SID_AUTHORITY }, 1, { SECURITY_CREATOR_GROUP_RID } },
    { WinCreatorOwnerServerSid, L"CREATOR OWNER SERVER", L"", SidTypeWellKnownGroup, NULL, { SECURITY_CREATOR_SID_AUTHORITY }, 1, { SECURITY_CREATOR_OWNER_SERVER_RID } },
    { WinCreatorGroupServerSid, L"CREATOR GROUP SERVER", L"", SidTypeWellKnownGroup, NULL, { SECURITY_CREATOR_SID_AUTHORITY }, 1, { SECURITY_CREATOR_GROUP_SERVER_RID } },
    { WinNtAuthoritySid, L"NT Pseudo Domain", L"NT Pseudo Domain", SidTypeDomain, NULL, { SECURITY_NT_AUTHORITY }, 0, { SECURITY_NULL_RID } },
    { WinDialupSid, L"DIALUP", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_DIALUP_RID } },
    { WinNetworkSid, L"NETWORK", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_NETWORK_RID } },
    { WinBatchSid, L"BATCH", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_BATCH_RID } },
    { WinInteractiveSid, L"INTERACTIVE", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_INTERACTIVE_RID } },
    { WinServiceSid, L"SERVICE", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_SERVICE_RID } },
    { WinAnonymousSid, L"ANONYMOUS LOGON", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_ANONYMOUS_LOGON_RID } },
    { WinProxySid, L"PROXY", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_PROXY_RID } },
    { WinEnterpriseControllersSid, L"ENTERPRISE DOMAIN CONTROLLERS", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_ENTERPRISE_CONTROLLERS_RID } },
    { WinSelfSid, L"SELF", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_PRINCIPAL_SELF_RID } },
    { WinAuthenticatedUserSid, L"Authenticated Users", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_AUTHENTICATED_USER_RID } },
    { WinRestrictedCodeSid, L"RESTRICTED", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_RESTRICTED_CODE_RID } },
    { WinTerminalServerSid, L"TERMINAL SERVER USER", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_TERMINAL_SERVER_RID } },
    { WinRemoteLogonIdSid, L"REMOTE INTERACTIVE LOGON", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_REMOTE_LOGON_RID } },
    { WinLocalSystemSid, L"SYSTEM", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_LOCAL_SYSTEM_RID } },
    { WinLocalServiceSid, L"LOCAL SERVICE", L"NT AUTHORITY", SidTypeWellKnownGroup, L"LOCALSERVICE", { SECURITY_NT_AUTHORITY }, 1, { SECURITY_LOCAL_SERVICE_RID } },
    { WinNetworkServiceSid, L"NETWORK SERVICE", L"NT AUTHORITY", SidTypeWellKnownGroup, L"NETWORKSERVICE", { SECURITY_NT_AUTHORITY }, 1, { SECURITY_NETWORK_SERVICE_RID } },
    { WinBuiltinDomainSid, L"BUILTIN", L"BUILTIN", SidTypeDomain, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_BUILTIN_DOMAIN_RID } },
    { WinBuiltinAdministratorsSid, L"Administrators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS } },
    { WinBuiltinUsersSid, L"Users", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_USERS } },
    { WinBuiltinGuestsSid, L"Guests", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_GUESTS } },
    { WinBuiltinPowerUsersSid, L"Power Users", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_POWER_USERS } },
    { WinBuiltinAccountOperatorsSid, L"Account Operators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ACCOUNT_OPS } },
    { WinBuiltinSystemOperatorsSid, L"Server Operators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_SYSTEM_OPS } },
    { WinBuiltinPrintOperatorsSid, L"Print Operators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PRINT_OPS } },
    { WinBuiltinBackupOperatorsSid, L"Backup Operators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_BACKUP_OPS } },
    { WinBuiltinReplicatorSid, L"Replicators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REPLICATOR } },
    { WinBuiltinPreWindows2000CompatibleAccessSid, L"Pre-Windows 2000 Compatible Access", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PREW2KCOMPACCESS } },
    { WinBuiltinRemoteDesktopUsersSid, L"Remote Desktop Users", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REMOTE_DESKTOP_USERS } },
    { WinBuiltinNetworkConfigurationOperatorsSid, L"Network Configuration Operators", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_NETWORK_CONFIGURATION_OPS } },
    { WinNTLMAuthenticationSid, L"NTLM Authentication", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_NTLM_RID } },
    { WinDigestAuthenticationSid, L"Digest Authentication", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_DIGEST_RID } },
    { WinSChannelAuthenticationSid, L"SChannel Authentication", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_SCHANNEL_RID } },
    { WinThisOrganizationSid, L"This Organization", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_THIS_ORGANIZATION_RID } },
    { WinOtherOrganizationSid, L"Other Organization", L"NT AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_NT_AUTHORITY }, 1, { SECURITY_OTHER_ORGANIZATION_RID } },
    { WinBuiltinPerfMonitoringUsersSid, L"Performance Monitor Users", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_MONITORING_USERS } },
    { WinBuiltinPerfLoggingUsersSid, L"Performance Log Users", L"BUILTIN", SidTypeAlias, NULL, { SECURITY_NT_AUTHORITY }, 2, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_LOGGING_USERS } },
    { WinBuiltinAnyPackageSid, L"ALL APPLICATION PACKAGES", L"APPLICATION PACKAGE AUTHORITY", SidTypeWellKnownGroup, NULL, { SECURITY_APP_PACKAGE_AUTHORITY }, 2, { SECURITY_APP_PACKAGE_BASE_RID, SECURITY_BUILTIN_PACKAGE_ANY_PACKAGE } },
};

const char * debugstr_sid(PSID sid)
{
    int auth = 0;
    SID * psid = sid;

    if (psid == NULL)
        return "(null)";

    auth = psid->IdentifierAuthority.Value[5] +
           (psid->IdentifierAuthority.Value[4] << 8) +
           (psid->IdentifierAuthority.Value[3] << 16) +
           (psid->IdentifierAuthority.Value[2] << 24);

    switch (psid->SubAuthorityCount) {
    case 0:
        return wine_dbg_sprintf("S-%d-%d", psid->Revision, auth);
    case 1:
        return wine_dbg_sprintf("S-%d-%d-%lu", psid->Revision, auth,
            psid->SubAuthority[0]);
    case 2:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1]);
    case 3:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2]);
    case 4:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2],
            psid->SubAuthority[3]);
    case 5:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2],
            psid->SubAuthority[3], psid->SubAuthority[4]);
    case 6:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2],
            psid->SubAuthority[3], psid->SubAuthority[4], psid->SubAuthority[5]);
    case 7:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu-%lu-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2],
            psid->SubAuthority[3], psid->SubAuthority[4], psid->SubAuthority[5],
            psid->SubAuthority[6]);
    case 8:
        return wine_dbg_sprintf("S-%d-%d-%lu-%lu-%lu-%lu-%lu-%lu-%lu-%lu", psid->Revision, auth,
            psid->SubAuthority[0], psid->SubAuthority[1], psid->SubAuthority[2],
            psid->SubAuthority[3], psid->SubAuthority[4], psid->SubAuthority[5],
            psid->SubAuthority[6], psid->SubAuthority[7]);
    }
    return "(too-big)";
}

/* helper function for SE_FILE_OBJECT objects in [Get|Set]NamedSecurityInfo */
static inline DWORD get_security_file( LPCWSTR full_file_name, DWORD access, HANDLE *file )
{
    UNICODE_STRING file_nameW;
    OBJECT_ATTRIBUTES attr;
    IO_STATUS_BLOCK io;
    NTSTATUS status;

    if (!RtlDosPathNameToNtPathName_U( full_file_name, &file_nameW, NULL, NULL ))
        return ERROR_PATH_NOT_FOUND;
    attr.Length = sizeof(attr);
    attr.RootDirectory = 0;
    attr.Attributes = OBJ_CASE_INSENSITIVE;
    attr.ObjectName = &file_nameW;
    attr.SecurityDescriptor = NULL;
    attr.SecurityQualityOfService = NULL;
    status = NtCreateFile( file, access|SYNCHRONIZE, &attr, &io, NULL, 0,
                           FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, FILE_OPEN,
                           FILE_OPEN_FOR_BACKUP_INTENT, NULL, 0 );
    RtlFreeUnicodeString( &file_nameW );
    return RtlNtStatusToDosError( status );
}

/* helper function for SE_SERVICE objects in [Get|Set]NamedSecurityInfo */
static DWORD get_security_service( const WCHAR *full_service_name, DWORD access, HANDLE *service )
{
    SC_HANDLE manager = OpenSCManagerW( NULL, NULL, access );
    if (manager)
    {
        *service = OpenServiceW( manager, full_service_name, access);
        CloseServiceHandle( manager );
        if (*service)
            return ERROR_SUCCESS;
    }
    return GetLastError();
}

/* helper function for SE_REGISTRY_KEY objects in [Get|Set]NamedSecurityInfo */
static DWORD get_security_regkey( const WCHAR *full_key_name, DWORD access, HANDLE *key )
{
    const WCHAR *p = wcschr(full_key_name, '\\');
    int len = p-full_key_name;
    HKEY hParent;

    if (!p) return ERROR_INVALID_PARAMETER;
    if (!wcsncmp( full_key_name, L"CLASSES_ROOT", len ))
        hParent = HKEY_CLASSES_ROOT;
    else if (!wcsncmp( full_key_name, L"CURRENT_USER", len ))
        hParent = HKEY_CURRENT_USER;
    else if (!wcsncmp( full_key_name, L"MACHINE", len ))
        hParent = HKEY_LOCAL_MACHINE;
    else if (!wcsncmp( full_key_name, L"USERS", len ))
        hParent = HKEY_USERS;
    else
        return ERROR_INVALID_PARAMETER;
    return RegOpenKeyExW( hParent, p+1, 0, access, (HKEY *)key );
}


/************************************************************
 *                ADVAPI_IsLocalComputer
 *
 * Checks whether the server name indicates local machine.
 */
BOOL ADVAPI_IsLocalComputer(LPCWSTR ServerName)
{
    DWORD dwSize = MAX_COMPUTERNAME_LENGTH + 1;
    BOOL Result;
    LPWSTR buf;

    if (!ServerName || !ServerName[0])
        return TRUE;

    buf = malloc(dwSize * sizeof(WCHAR));
    Result = GetComputerNameW(buf,  &dwSize);
    if (Result && (ServerName[0] == '\\') && (ServerName[1] == '\\'))
        ServerName += 2;
    Result = Result && !wcscmp(ServerName, buf);
    free(buf);

    return Result;
}

/************************************************************
 *                ADVAPI_GetComputerSid
 */
BOOL ADVAPI_GetComputerSid(PSID sid)
{
    static const struct /* same fields as struct SID */
    {
        BYTE Revision;
        BYTE SubAuthorityCount;
        SID_IDENTIFIER_AUTHORITY IdentifierAuthority;
        DWORD SubAuthority[4];
    } computer_sid =
    { SID_REVISION, 4, { SECURITY_NT_AUTHORITY }, { SECURITY_NT_NON_UNIQUE, 0, 0, 0 } };

    memcpy( sid, &computer_sid, sizeof(computer_sid) );
    return TRUE;
}

DWORD WINAPI
GetEffectiveRightsFromAclA( PACL pacl, PTRUSTEEA pTrustee, PACCESS_MASK pAccessRights )
{
    FIXME("%p %p %p - stub\n", pacl, pTrustee, pAccessRights);

    *pAccessRights = STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL;
    return 0;
}

DWORD WINAPI
GetEffectiveRightsFromAclW( PACL pacl, PTRUSTEEW pTrustee, PACCESS_MASK pAccessRights )
{
    FIXME("%p %p %p - stub\n", pacl, pTrustee, pAccessRights);

    *pAccessRights = STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL;
    return 0;
}

/*	##############################################
	######	SECURITY DESCRIPTOR FUNCTIONS	######
	##############################################
*/

 /****************************************************************************** 
 * BuildSecurityDescriptorA [ADVAPI32.@]
 *
 * Builds a SD from 
 *
 * PARAMS
 *  pOwner                [I]
 *  pGroup                [I]
 *  cCountOfAccessEntries [I]
 *  pListOfAccessEntries  [I]
 *  cCountOfAuditEntries  [I]
 *  pListofAuditEntries   [I]
 *  pOldSD                [I]
 *  lpdwBufferLength      [I/O]
 *  pNewSD                [O]
 *
 * RETURNS
 *  Success: ERROR_SUCCESS
 *  Failure: nonzero error code from Winerror.h
 */
DWORD WINAPI BuildSecurityDescriptorA(
    IN PTRUSTEEA pOwner,
    IN PTRUSTEEA pGroup,
    IN ULONG cCountOfAccessEntries,
    IN PEXPLICIT_ACCESSA pListOfAccessEntries,
    IN ULONG cCountOfAuditEntries,
    IN PEXPLICIT_ACCESSA pListofAuditEntries,
    IN PSECURITY_DESCRIPTOR pOldSD,
    IN OUT PULONG lpdwBufferLength,
    OUT PSECURITY_DESCRIPTOR* pNewSD)
{ 
    FIXME("(%p,%p,%ld,%p,%ld,%p,%p,%p,%p) stub!\n",pOwner,pGroup,
          cCountOfAccessEntries,pListOfAccessEntries,cCountOfAuditEntries,
          pListofAuditEntries,pOldSD,lpdwBufferLength,pNewSD);
 
    return ERROR_CALL_NOT_IMPLEMENTED;
} 
 
/******************************************************************************
 * BuildSecurityDescriptorW [ADVAPI32.@]
 *
 * See BuildSecurityDescriptorA.
 */
DWORD WINAPI BuildSecurityDescriptorW(
    IN PTRUSTEEW pOwner,
    IN PTRUSTEEW pGroup,
    IN ULONG cCountOfAccessEntries,
    IN PEXPLICIT_ACCESSW pListOfAccessEntries,
    IN ULONG cCountOfAuditEntries,
    IN PEXPLICIT_ACCESSW pListOfAuditEntries,
    IN PSECURITY_DESCRIPTOR pOldSD,
    IN OUT PULONG lpdwBufferLength,
    OUT PSECURITY_DESCRIPTOR* pNewSD)
{ 
    SECURITY_DESCRIPTOR desc;
    NTSTATUS status;
    DWORD ret = ERROR_SUCCESS;

    TRACE("(%p,%p,%ld,%p,%ld,%p,%p,%p,%p)\n", pOwner, pGroup,
          cCountOfAccessEntries, pListOfAccessEntries, cCountOfAuditEntries,
          pListOfAuditEntries, pOldSD, lpdwBufferLength, pNewSD);
 
    if (pOldSD)
    {
        SECURITY_DESCRIPTOR_CONTROL control;
        DWORD desc_size, dacl_size = 0, sacl_size = 0, owner_size = 0, group_size = 0;
        PACL dacl = NULL, sacl = NULL;
        PSID owner = NULL, group = NULL;
        DWORD revision;

        if ((status = RtlGetControlSecurityDescriptor( pOldSD, &control, &revision )) != STATUS_SUCCESS)
            return RtlNtStatusToDosError( status );
        if (!(control & SE_SELF_RELATIVE))
            return ERROR_INVALID_SECURITY_DESCR;

        desc_size = sizeof(desc);
        status = RtlSelfRelativeToAbsoluteSD( pOldSD, &desc, &desc_size, dacl, &dacl_size, sacl, &sacl_size,
                                              owner, &owner_size, group, &group_size );
        if (status == STATUS_BUFFER_TOO_SMALL)
        {
            if (dacl_size)
                dacl = LocalAlloc( LMEM_FIXED, dacl_size );
            if (sacl_size)
                sacl = LocalAlloc( LMEM_FIXED, sacl_size );
            if (owner_size)
                owner = LocalAlloc( LMEM_FIXED, owner_size );
            if (group_size)
                group = LocalAlloc( LMEM_FIXED, group_size );

            desc_size = sizeof(desc);
            status = RtlSelfRelativeToAbsoluteSD( pOldSD, &desc, &desc_size, dacl, &dacl_size, sacl, &sacl_size,
                                                  owner, &owner_size, group, &group_size );
        }
        if (status != STATUS_SUCCESS)
        {
            LocalFree( dacl );
            LocalFree( sacl );
            LocalFree( owner );
            LocalFree( group );
            return RtlNtStatusToDosError( status );
        }
    }
    else
    {
        if ((status = RtlCreateSecurityDescriptor( &desc, SECURITY_DESCRIPTOR_REVISION )) != STATUS_SUCCESS)
            return RtlNtStatusToDosError( status );
    }

    if (pOwner)
    {
        LocalFree( desc.Owner );
        desc.Owner = LocalAlloc( LMEM_FIXED, sizeof(MAX_SID) );
        if ((ret = trustee_to_sid( sizeof(MAX_SID), desc.Owner, pOwner )))
            goto done;
    }

    if (pGroup)
    {
        LocalFree( desc.Group );
        desc.Group = LocalAlloc( LMEM_FIXED, sizeof(MAX_SID) );
        if ((ret = trustee_to_sid( sizeof(MAX_SID), desc.Group, pGroup )))
            goto done;
    }

    if (pListOfAccessEntries)
    {
        PACL new_dacl;

        if ((ret = SetEntriesInAclW( cCountOfAccessEntries, pListOfAccessEntries, desc.Dacl, &new_dacl )))
            goto done;

        LocalFree( desc.Dacl );
        desc.Dacl = new_dacl;
        desc.Control |= SE_DACL_PRESENT;
    }

    if (pListOfAuditEntries)
    {
        PACL new_sacl;

        if ((ret = SetEntriesInAclW( cCountOfAuditEntries, pListOfAuditEntries, desc.Sacl, &new_sacl )))
            goto done;

        LocalFree( desc.Sacl );
        desc.Sacl = new_sacl;
        desc.Control |= SE_SACL_PRESENT;
    }

    *lpdwBufferLength = RtlLengthSecurityDescriptor( &desc );
    *pNewSD = LocalAlloc( LMEM_FIXED, *lpdwBufferLength );

    if ((status = RtlMakeSelfRelativeSD( &desc, *pNewSD, lpdwBufferLength )) != STATUS_SUCCESS)
    {
        ret = RtlNtStatusToDosError( status );
        LocalFree( *pNewSD );
        *pNewSD = NULL;
    }

done:
    /* free absolute descriptor */
    LocalFree( desc.Owner );
    LocalFree( desc.Group );
    LocalFree( desc.Sacl );
    LocalFree( desc.Dacl );
    return ret;
} 

static const WCHAR * const WellKnownPrivNames[SE_MAX_WELL_KNOWN_PRIVILEGE + 1] =
{
    NULL,
    NULL,
    L"SeCreateTokenPrivilege",
    L"SeAssignPrimaryTokenPrivilege",
    L"SeLockMemoryPrivilege",
    L"SeIncreaseQuotaPrivilege",
    L"SeMachineAccountPrivilege",
    L"SeTcbPrivilege",
    L"SeSecurityPrivilege",
    L"SeTakeOwnershipPrivilege",
    L"SeLoadDriverPrivilege",
    L"SeSystemProfilePrivilege",
    L"SeSystemtimePrivilege",
    L"SeProfileSingleProcessPrivilege",
    L"SeIncreaseBasePriorityPrivilege",
    L"SeCreatePagefilePrivilege",
    L"SeCreatePermanentPrivilege",
    L"SeBackupPrivilege",
    L"SeRestorePrivilege",
    L"SeShutdownPrivilege",
    L"SeDebugPrivilege",
    L"SeAuditPrivilege",
    L"SeSystemEnvironmentPrivilege",
    L"SeChangeNotifyPrivilege",
    L"SeRemoteShutdownPrivilege",
    L"SeUndockPrivilege",
    L"SeSyncAgentPrivilege",
    L"SeEnableDelegationPrivilege",
    L"SeManageVolumePrivilege",
    L"SeImpersonatePrivilege",
    L"SeCreateGlobalPrivilege",
    L"SeTrustedCredManAccessPrivilege",
    L"SeRelabelPrivilege",
    L"SeIncreaseWorkingSetPrivilege",
    L"SeTimeZonePrivilege",
    L"SeCreateSymbolicLinkPrivilege",
    L"SeDelegateSessionUserImpersonatePrivilege",
};

const WCHAR *get_wellknown_privilege_name(const LUID *luid)
{
    if (luid->HighPart || luid->LowPart < SE_MIN_WELL_KNOWN_PRIVILEGE ||
            luid->LowPart > SE_MAX_WELL_KNOWN_PRIVILEGE || !WellKnownPrivNames[luid->LowPart])
        return NULL;

    return WellKnownPrivNames[luid->LowPart];
}

/******************************************************************************
 * LookupPrivilegeValueW			[ADVAPI32.@]
 *
 * See LookupPrivilegeValueA.
 */
BOOL WINAPI
LookupPrivilegeValueW( LPCWSTR lpSystemName, LPCWSTR lpName, PLUID lpLuid )
{
    UINT i;

    TRACE("%s,%s,%p\n",debugstr_w(lpSystemName), debugstr_w(lpName), lpLuid);

    if (!ADVAPI_IsLocalComputer(lpSystemName))
    {
        SetLastError(RPC_S_SERVER_UNAVAILABLE);
        return FALSE;
    }
    if (!lpName)
    {
        SetLastError(ERROR_NO_SUCH_PRIVILEGE);
        return FALSE;
    }
    for( i=SE_MIN_WELL_KNOWN_PRIVILEGE; i<=SE_MAX_WELL_KNOWN_PRIVILEGE; i++ )
    {
        if( !WellKnownPrivNames[i] )
            continue;
        if( wcsicmp( WellKnownPrivNames[i], lpName) )
            continue;
        lpLuid->LowPart = i;
        lpLuid->HighPart = 0;
        TRACE( "%s -> %08lx-%08lx\n",debugstr_w( lpSystemName ),
               lpLuid->HighPart, lpLuid->LowPart );
        return TRUE;
    }
    SetLastError(ERROR_NO_SUCH_PRIVILEGE);
    return FALSE;
}

/******************************************************************************
 * LookupPrivilegeValueA			[ADVAPI32.@]
 *
 * Retrieves LUID used on a system to represent the privilege name.
 *
 * PARAMS
 *  lpSystemName [I] Name of the system
 *  lpName       [I] Name of the privilege
 *  lpLuid       [O] Destination for the resulting LUID
 *
 * RETURNS
 *  Success: TRUE. lpLuid contains the requested LUID.
 *  Failure: FALSE.
 */
BOOL WINAPI
LookupPrivilegeValueA( LPCSTR lpSystemName, LPCSTR lpName, PLUID lpLuid )
{
    UNICODE_STRING lpSystemNameW;
    UNICODE_STRING lpNameW;
    BOOL ret;

    RtlCreateUnicodeStringFromAsciiz(&lpSystemNameW, lpSystemName);
    RtlCreateUnicodeStringFromAsciiz(&lpNameW,lpName);
    ret = LookupPrivilegeValueW(lpSystemNameW.Buffer, lpNameW.Buffer, lpLuid);
    RtlFreeUnicodeString(&lpNameW);
    RtlFreeUnicodeString(&lpSystemNameW);
    return ret;
}

BOOL WINAPI LookupPrivilegeDisplayNameA( LPCSTR lpSystemName, LPCSTR lpName, LPSTR lpDisplayName,
                                         LPDWORD cchDisplayName, LPDWORD lpLanguageId )
{
    FIXME("%s %s %s %p %p - stub\n", debugstr_a(lpSystemName), debugstr_a(lpName),
          lpDisplayName, cchDisplayName, lpLanguageId);

    return FALSE;
}

BOOL WINAPI LookupPrivilegeDisplayNameW( LPCWSTR lpSystemName, LPCWSTR lpName, LPWSTR lpDisplayName,
                                         LPDWORD cchDisplayName, LPDWORD lpLanguageId )
{
    FIXME("%s %s %p %p %p - stub\n", debugstr_w(lpSystemName), debugstr_w(lpName),
          lpDisplayName, cchDisplayName, lpLanguageId);

    return FALSE;
}

/******************************************************************************
 * LookupPrivilegeNameA			[ADVAPI32.@]
 *
 * See LookupPrivilegeNameW.
 */
BOOL WINAPI
LookupPrivilegeNameA( LPCSTR lpSystemName, PLUID lpLuid, LPSTR lpName,
 LPDWORD cchName)
{
    UNICODE_STRING lpSystemNameW;
    BOOL ret;
    DWORD wLen = 0;

    TRACE("%s %p %p %p\n", debugstr_a(lpSystemName), lpLuid, lpName, cchName);

    RtlCreateUnicodeStringFromAsciiz(&lpSystemNameW, lpSystemName);
    ret = LookupPrivilegeNameW(lpSystemNameW.Buffer, lpLuid, NULL, &wLen);
    if (!ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
    {
        LPWSTR lpNameW = malloc(wLen * sizeof(WCHAR));

        ret = LookupPrivilegeNameW(lpSystemNameW.Buffer, lpLuid, lpNameW,
         &wLen);
        if (ret)
        {
            /* Windows crashes if cchName is NULL, so will I */
            unsigned int len = WideCharToMultiByte(CP_ACP, 0, lpNameW, -1, lpName,
             *cchName, NULL, NULL);

            if (len == 0)
            {
                /* WideCharToMultiByte failed */
                ret = FALSE;
            }
            else if (len > *cchName)
            {
                *cchName = len;
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                ret = FALSE;
            }
            else
            {
                /* WideCharToMultiByte succeeded, output length needs to be
                 * length not including NULL terminator
                 */
                *cchName = len - 1;
            }
        }
        free(lpNameW);
    }
    RtlFreeUnicodeString(&lpSystemNameW);
    return ret;
}

/******************************************************************************
 * LookupPrivilegeNameW			[ADVAPI32.@]
 *
 * Retrieves the privilege name referred to by the LUID lpLuid.
 *
 * PARAMS
 *  lpSystemName [I]   Name of the system
 *  lpLuid       [I]   Privilege value
 *  lpName       [O]   Name of the privilege
 *  cchName      [I/O] Number of characters in lpName.
 *
 * RETURNS
 *  Success: TRUE. lpName contains the name of the privilege whose value is
 *  *lpLuid.
 *  Failure: FALSE.
 *
 * REMARKS
 *  Only well-known privilege names (those defined in winnt.h) can be retrieved
 *  using this function.
 *  If the length of lpName is too small, on return *cchName will contain the
 *  number of WCHARs needed to contain the privilege, including the NULL
 *  terminator, and GetLastError will return ERROR_INSUFFICIENT_BUFFER.
 *  On success, *cchName will contain the number of characters stored in
 *  lpName, NOT including the NULL terminator.
 */
BOOL WINAPI
LookupPrivilegeNameW( LPCWSTR lpSystemName, PLUID lpLuid, LPWSTR lpName,
 LPDWORD cchName)
{
    size_t privNameLen;

    TRACE("%s,%p,%p,%p\n",debugstr_w(lpSystemName), lpLuid, lpName, cchName);

    if (!ADVAPI_IsLocalComputer(lpSystemName))
    {
        SetLastError(RPC_S_SERVER_UNAVAILABLE);
        return FALSE;
    }
    if (lpLuid->HighPart || (lpLuid->LowPart < SE_MIN_WELL_KNOWN_PRIVILEGE ||
     lpLuid->LowPart > SE_MAX_WELL_KNOWN_PRIVILEGE))
    {
        SetLastError(ERROR_NO_SUCH_PRIVILEGE);
        return FALSE;
    }
    privNameLen = lstrlenW(WellKnownPrivNames[lpLuid->LowPart]);
    /* Windows crashes if cchName is NULL, so will I */
    if (*cchName <= privNameLen)
    {
        *cchName = privNameLen + 1;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    else
    {
        lstrcpyW(lpName, WellKnownPrivNames[lpLuid->LowPart]);
        *cchName = privNameLen;
        return TRUE;
    }
}

/******************************************************************************
 * GetFileSecurityA [ADVAPI32.@]
 *
 * Obtains Specified information about the security of a file or directory.
 *
 * PARAMS
 *  lpFileName           [I] Name of the file to get info for
 *  RequestedInformation [I] SE_ flags from "winnt.h"
 *  pSecurityDescriptor  [O] Destination for security information
 *  nLength              [I] Length of pSecurityDescriptor
 *  lpnLengthNeeded      [O] Destination for length of returned security information
 *
 * RETURNS
 *  Success: TRUE. pSecurityDescriptor contains the requested information.
 *  Failure: FALSE. lpnLengthNeeded contains the required space to return the info. 
 *
 * NOTES
 *  The information returned is constrained by the callers access rights and
 *  privileges.
 */
BOOL WINAPI
GetFileSecurityA( LPCSTR lpFileName,
                    SECURITY_INFORMATION RequestedInformation,
                    PSECURITY_DESCRIPTOR pSecurityDescriptor,
                    DWORD nLength, LPDWORD lpnLengthNeeded )
{
    BOOL r;
    LPWSTR name;

    name = strdupAW(lpFileName);
    r = GetFileSecurityW( name, RequestedInformation, pSecurityDescriptor,
                          nLength, lpnLengthNeeded );
    free( name );

    return r;
}

/******************************************************************************
 * LookupAccountSidA [ADVAPI32.@]
 */
BOOL WINAPI
LookupAccountSidA(
	IN LPCSTR system,
	IN PSID sid,
	OUT LPSTR account,
	IN OUT LPDWORD accountSize,
	OUT LPSTR domain,
	IN OUT LPDWORD domainSize,
	OUT PSID_NAME_USE name_use )
{
    DWORD len;
    BOOL r;
    LPWSTR systemW;
    LPWSTR accountW = NULL;
    LPWSTR domainW = NULL;
    DWORD accountSizeW = *accountSize;
    DWORD domainSizeW = *domainSize;

    systemW = strdupAW(system);
    if (account)
        accountW = malloc( accountSizeW * sizeof(WCHAR) );
    if (domain)
        domainW = malloc( domainSizeW * sizeof(WCHAR) );

    r = LookupAccountSidW( systemW, sid, accountW, &accountSizeW, domainW, &domainSizeW, name_use );

    if (r) {
        if (accountW && *accountSize) {
            len = WideCharToMultiByte( CP_ACP, 0, accountW, -1, NULL, 0, NULL, NULL );
            WideCharToMultiByte( CP_ACP, 0, accountW, -1, account, len, NULL, NULL );
            *accountSize = len;
        } else
            *accountSize = accountSizeW + 1;

        if (domainW && *domainSize) {
            len = WideCharToMultiByte( CP_ACP, 0, domainW, -1, NULL, 0, NULL, NULL );
            WideCharToMultiByte( CP_ACP, 0, domainW, -1, domain, len, NULL, NULL );
            *domainSize = len;
        } else
            *domainSize = domainSizeW + 1;
    }
    else
    {
        *accountSize = accountSizeW + 1;
        *domainSize = domainSizeW + 1;
    }

    free( systemW );
    free( accountW );
    free( domainW );

    return r;
}

/******************************************************************************
 * LookupAccountSidLocalA [ADVAPI32.@]
 */
BOOL WINAPI
LookupAccountSidLocalA(
	PSID sid,
	LPSTR account,
	LPDWORD accountSize,
	LPSTR domain,
	LPDWORD domainSize,
	PSID_NAME_USE name_use )
{
    return LookupAccountSidA(NULL, sid, account, accountSize, domain, domainSize, name_use);
}

static inline DWORD sha1_rol( DWORD val, unsigned int bits )
{
    return (val << bits) | (val >> (32 - bits));
}

static void sha1_transform( DWORD state[5], const BYTE block[64] )
{
    DWORD w[80], a, b, c, d, e, f, k, temp;
    unsigned int i;

    for (i = 0; i < 16; i++)
        w[i] = ((DWORD)block[i * 4] << 24) | ((DWORD)block[i * 4 + 1] << 16) |
               ((DWORD)block[i * 4 + 2] << 8) | block[i * 4 + 3];
    for (i = 16; i < 80; i++)
        w[i] = sha1_rol( w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1 );

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];

    for (i = 0; i < 80; i++)
    {
        if (i < 20)      { f = (b & c) | ((~b) & d);        k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
        temp = sha1_rol( a, 5 ) + f + e + k + w[i];
        e = d;
        d = c;
        c = sha1_rol( b, 30 );
        b = a;
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

static void sha1_digest( const BYTE *data, SIZE_T len, BYTE out[20] )
{
    DWORD state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    BYTE block[64];
    ULONGLONG bit_len = (ULONGLONG)len * 8;
    SIZE_T offset = 0;
    unsigned int i;

    while (len - offset >= 64)
    {
        sha1_transform( state, data + offset );
        offset += 64;
    }
    memset( block, 0, sizeof(block) );
    if (len > offset)
        memcpy( block, data + offset, len - offset );
    block[len - offset] = 0x80;
    if (len - offset >= 56)
    {
        sha1_transform( state, block );
        memset( block, 0, sizeof(block) );
    }
    for (i = 0; i < 8; i++)
        block[63 - i] = (BYTE)(bit_len >> (i * 8));
    sha1_transform( state, block );

    for (i = 0; i < 5; i++)
    {
        out[i * 4 + 0] = (BYTE)(state[i] >> 24);
        out[i * 4 + 1] = (BYTE)(state[i] >> 16);
        out[i * 4 + 2] = (BYTE)(state[i] >> 8);
        out[i * 4 + 3] = (BYTE)(state[i]);
    }
}

static BOOL build_service_sid( const WCHAR *name, DWORD name_len, MAX_SID *out_sid )
{
    static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    BYTE stack_utf16[512], digest[20];
    BYTE *utf16 = stack_utf16;
    DWORD i;

    if (!name || !name_len) return FALSE;
    if ((SIZE_T)name_len * 2 > sizeof(stack_utf16))
    {
        if (!(utf16 = malloc( (SIZE_T)name_len * 2 ))) return FALSE;
    }

    for (i = 0; i < name_len; i++)
    {
        WCHAR ch = RtlUpcaseUnicodeChar( name[i] );
        utf16[i * 2] = (BYTE)(ch & 0xff);
        utf16[i * 2 + 1] = (BYTE)(ch >> 8);
    }
    sha1_digest( utf16, (SIZE_T)name_len * 2, digest );
    if (utf16 != stack_utf16) free( utf16 );

    memset( out_sid, 0, sizeof(*out_sid) );
    out_sid->Revision = SID_REVISION;
    out_sid->SubAuthorityCount = 6;
    out_sid->IdentifierAuthority = nt_auth;
    out_sid->SubAuthority[0] = SECURITY_SERVICE_ID_BASE_RID;
    for (i = 0; i < 5; i++)
    {
        out_sid->SubAuthority[i + 1] =
            (DWORD)digest[i * 4] |
            ((DWORD)digest[i * 4 + 1] << 8) |
            ((DWORD)digest[i * 4 + 2] << 16) |
            ((DWORD)digest[i * 4 + 3] << 24);
    }
    return TRUE;
}

static BOOL service_exists_in_registry( const WCHAR *name, DWORD name_len )
{
    static const WCHAR prefix[] = L"SYSTEM\\CurrentControlSet\\Services\\";
    WCHAR key_path[ARRAY_SIZE(prefix) + 256];
    HKEY hkey;
    DWORD i;
    BOOL exists = FALSE;

    if (!name || !name_len || name_len > 256) return FALSE;
    for (i = 0; i < name_len; i++)
    {
        if (name[i] == '\\' || name[i] == '/' || name[i] == 0)
            return FALSE;
    }
    memcpy( key_path, prefix, (ARRAY_SIZE(prefix) - 1) * sizeof(WCHAR) );
    memcpy( key_path + ARRAY_SIZE(prefix) - 1, name, name_len * sizeof(WCHAR) );
    key_path[ARRAY_SIZE(prefix) - 1 + name_len] = 0;

    if (!RegOpenKeyExW( HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hkey ))
    {
        RegCloseKey( hkey );
        exists = TRUE;
    }
    return exists;
}

#define SERVICE_SID_CACHE_SIZE 64

struct service_sid_cache_entry
{
    DWORD subauth[5];
    DWORD name_len;
    WCHAR name[257];
};

static SRWLOCK service_sid_cache_lock = SRWLOCK_INIT;
static struct service_sid_cache_entry service_sid_cache[SERVICE_SID_CACHE_SIZE];
static unsigned int service_sid_cache_count;
static unsigned int service_sid_cache_next;

static BOOL service_sid_cache_lookup( const DWORD subauth[5], WCHAR *name_out, DWORD *len_out )
{
    unsigned int i;
    BOOL found = FALSE;

    AcquireSRWLockShared( &service_sid_cache_lock );
    for (i = 0; i < service_sid_cache_count; i++)
    {
        if (!memcmp( service_sid_cache[i].subauth, subauth, 5 * sizeof(DWORD) ))
        {
            memcpy( name_out, service_sid_cache[i].name, (service_sid_cache[i].name_len + 1) * sizeof(WCHAR) );
            *len_out = service_sid_cache[i].name_len;
            found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared( &service_sid_cache_lock );
    return found;
}

static void service_sid_cache_evict( const DWORD subauth[5] )
{
    unsigned int i;

    AcquireSRWLockExclusive( &service_sid_cache_lock );
    for (i = 0; i < service_sid_cache_count; i++)
    {
        if (!memcmp( service_sid_cache[i].subauth, subauth, 5 * sizeof(DWORD) ))
        {
            service_sid_cache_count--;
            if (i < service_sid_cache_count)
                service_sid_cache[i] = service_sid_cache[service_sid_cache_count];
            if (service_sid_cache_next >= service_sid_cache_count && service_sid_cache_count)
                service_sid_cache_next = 0;
            break;
        }
    }
    ReleaseSRWLockExclusive( &service_sid_cache_lock );
}

static void service_sid_cache_store( const DWORD subauth[5], const WCHAR *name, DWORD name_len, BOOL allow_evict )
{
    unsigned int i, slot;

    if (!name || !name_len || name_len > 256) return;

    AcquireSRWLockExclusive( &service_sid_cache_lock );
    for (i = 0; i < service_sid_cache_count; i++)
    {
        if (!memcmp( service_sid_cache[i].subauth, subauth, 5 * sizeof(DWORD) ))
        {
            memcpy( service_sid_cache[i].name, name, name_len * sizeof(WCHAR) );
            service_sid_cache[i].name[name_len] = 0;
            service_sid_cache[i].name_len = name_len;
            ReleaseSRWLockExclusive( &service_sid_cache_lock );
            return;
        }
    }
    if (service_sid_cache_count < SERVICE_SID_CACHE_SIZE)
    {
        slot = service_sid_cache_count++;
    }
    else if (allow_evict)
    {
        slot = service_sid_cache_next;
        service_sid_cache_next = (service_sid_cache_next + 1) % SERVICE_SID_CACHE_SIZE;
    }
    else
    {
        ReleaseSRWLockExclusive( &service_sid_cache_lock );
        return;
    }
    memcpy( service_sid_cache[slot].subauth, subauth, 5 * sizeof(DWORD) );
    memcpy( service_sid_cache[slot].name, name, name_len * sizeof(WCHAR) );
    service_sid_cache[slot].name[name_len] = 0;
    service_sid_cache[slot].name_len = name_len;
    ReleaseSRWLockExclusive( &service_sid_cache_lock );
}

/******************************************************************************
 * LookupAccountSidW [ADVAPI32.@]
 *
 * PARAMS
 *   system      []
 *   sid         []
 *   account     []
 *   accountSize []
 *   domain      []
 *   domainSize  []
 *   name_use    []
 */

BOOL WINAPI
LookupAccountSidW(
	IN LPCWSTR system,
	IN PSID sid,
	OUT LPWSTR account,
	IN OUT LPDWORD accountSize,
	OUT LPWSTR domain,
	IN OUT LPDWORD domainSize,
	OUT PSID_NAME_USE name_use )
{
    unsigned int j;
    const WCHAR * ac = NULL;
    const WCHAR * dm = NULL;
    SID_NAME_USE use = 0;
    WCHAR computer_name[MAX_COMPUTERNAME_LENGTH + 1];
    LPWSTR account_name = NULL;

    TRACE("(%s,sid=%s,%p,%p(%lu),%p,%p(%lu),%p)\n",
	  debugstr_w(system),debugstr_sid(sid),
	  account,accountSize,accountSize?*accountSize:0,
	  domain,domainSize,domainSize?*domainSize:0,
	  name_use);

    if (!ADVAPI_IsLocalComputer(system)) {
        FIXME("Only local computer supported!\n");
        SetLastError(RPC_S_SERVER_UNAVAILABLE);
        return FALSE;
    }

    /* check the well known SIDs first */
    if (IsValidSid(sid)) {
        const SID *s = (const SID *)sid;
        if (s->SubAuthorityCount <= 2) {
            for (j = 0; j < ARRAY_SIZE(ACCOUNT_SIDS); j++) {
                if (s->SubAuthorityCount == ACCOUNT_SIDS[j].subauth_count &&
                    !memcmp(&s->IdentifierAuthority, &ACCOUNT_SIDS[j].auth, sizeof(s->IdentifierAuthority)) &&
                    (s->SubAuthorityCount < 1 || s->SubAuthority[0] == ACCOUNT_SIDS[j].subauth[0]) &&
                    (s->SubAuthorityCount < 2 || s->SubAuthority[1] == ACCOUNT_SIDS[j].subauth[1]))
                {
                    ac = ACCOUNT_SIDS[j].account;
                    dm = ACCOUNT_SIDS[j].domain;
                    use = ACCOUNT_SIDS[j].name_use;
                    break;
                }
            }
        }
    }

    if (dm == NULL) {
        MAX_SID local;

        /* check for the local computer next */
        if (ADVAPI_GetComputerSid(&local)) {
            if (EqualSid(sid, &local)) {
                DWORD size = ARRAY_SIZE(computer_name);
                if (GetComputerNameW(computer_name, &size)) {
                    dm = computer_name;
                    ac = L"";
                    use = 3;
                }
            } else {
                local.SubAuthorityCount++;

                if (EqualPrefixSid(sid, &local)) {
                    DWORD size = ARRAY_SIZE(computer_name);
                    if (GetComputerNameW(computer_name, &size)) {
                        dm = computer_name;
                        use = 1;
                        switch (((MAX_SID *)sid)->SubAuthority[4]) {
                        case DOMAIN_USER_RID_ADMIN:
                            ac = L"Administrator";
                            break;
                        case DOMAIN_USER_RID_GUEST:
                            ac = L"Guest";
                            break;
                        case DOMAIN_GROUP_RID_ADMINS:
                            ac = L"Domain Admins";
                            break;
                        case DOMAIN_GROUP_RID_USERS:
                            ac = L"None";
                            use = SidTypeGroup;
                            break;
                        case DOMAIN_GROUP_RID_GUESTS:
                            ac = L"Domain Guests";
                            break;
                        case DOMAIN_GROUP_RID_COMPUTERS:
                            ac = L"Domain Computers";
                            break;
                        case DOMAIN_GROUP_RID_CONTROLLERS:
                            ac = L"Domain Controllers";
                            break;
                        case DOMAIN_GROUP_RID_CERT_ADMINS:
                            ac = L"Cert Publishers";
                            break;
                        case DOMAIN_GROUP_RID_SCHEMA_ADMINS:
                            ac = L"Schema Admins";
                            break;
                        case DOMAIN_GROUP_RID_ENTERPRISE_ADMINS:
                            ac = L"Enterprise Admins";
                            break;
                        case DOMAIN_GROUP_RID_POLICY_ADMINS:
                            ac = L"Group Policy Creator Owners";
                            break;
                        case DOMAIN_ALIAS_RID_RAS_SERVERS:
                            ac = L"RAS and IAS Servers";
                            break;
                        case 1000:	/* first user account */
                        {
                            DWORD length;

                            size = UNLEN + 1;
                            account_name = malloc(size * sizeof(WCHAR));
                            length = GetEnvironmentVariableW( L"WINEUSERNAME", account_name, size );
                            if (length && length < size)
                                ac = account_name;
                            else
                                dm = NULL;

                            break;
                        }
                        default:
                            dm = NULL;
                            break;
                        }
                    }
                }
            }
        }
    }

    if (dm == NULL && IsValidSid(sid)) {
        static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
        const SID *s = (const SID *)sid;

        if (!memcmp( &s->IdentifierAuthority, &nt_auth, sizeof(nt_auth) ) &&
            s->SubAuthorityCount >= 1 && s->SubAuthority[0] == SECURITY_SERVICE_ID_BASE_RID)
        {
            if (s->SubAuthorityCount == 1)
            {
                ac = L"";
                dm = L"NT SERVICE";
                use = SidTypeDomain;
            }
            else if (s->SubAuthorityCount == 6)
            {
                WCHAR cached_name[260];
                DWORD cached_len = 0;

                if (service_sid_cache_lookup( s->SubAuthority + 1, cached_name, &cached_len ))
                {
                    if (service_exists_in_registry( cached_name, cached_len ))
                    {
                        account_name = wcsdup( cached_name );
                        if (account_name)
                        {
                            ac = account_name;
                            dm = L"NT SERVICE";
                            use = SidTypeWellKnownGroup;
                        }
                    }
                    else
                    {
                        service_sid_cache_evict( s->SubAuthority + 1 );
                    }
                }

                if (dm == NULL)
                {
                    HKEY services_key;

                    if (!RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services",
                                        0, KEY_ENUMERATE_SUB_KEYS, &services_key ))
                    {
                        WCHAR subkey_name[260];
                        DWORD idx = 0;

                        for (;;)
                        {
                            DWORD name_len = ARRAY_SIZE(subkey_name);
                            LONG res = RegEnumKeyExW( services_key, idx++, subkey_name, &name_len,
                                                      NULL, NULL, NULL, NULL );
                            MAX_SID svc_sid;

                            if (res == ERROR_NO_MORE_ITEMS) break;
                            if (res != ERROR_SUCCESS) continue;
                            if (build_service_sid( subkey_name, name_len, &svc_sid ))
                            {
                                if (EqualSid( sid, &svc_sid ))
                                {
                                    service_sid_cache_store( svc_sid.SubAuthority + 1, subkey_name, name_len, TRUE );
                                    account_name = wcsdup( subkey_name );
                                    if (account_name)
                                    {
                                        ac = account_name;
                                        dm = L"NT SERVICE";
                                        use = SidTypeWellKnownGroup;
                                    }
                                    break;
                                }
                                service_sid_cache_store( svc_sid.SubAuthority + 1, subkey_name, name_len, FALSE );
                            }
                        }
                        RegCloseKey( services_key );
                    }
                }
            }
        }
    }

    if (dm) {
        DWORD ac_len = lstrlenW(ac);
        DWORD dm_len = lstrlenW(dm);
        BOOL status = TRUE;

        if (*accountSize > ac_len) {
            if (account)
                lstrcpyW(account, ac);
        }
        if (*domainSize > dm_len) {
            if (domain)
                lstrcpyW(domain, dm);
        }
        if ((*accountSize && *accountSize < ac_len) ||
            (!account && !*accountSize && ac_len)   ||
            (*domainSize && *domainSize < dm_len)   ||
            (!domain && !*domainSize && dm_len))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            status = FALSE;
        }
        if (*domainSize)
            *domainSize = dm_len;
        else
            *domainSize = dm_len + 1;
        if (*accountSize)
            *accountSize = ac_len;
        else
            *accountSize = ac_len + 1;

        free(account_name);
        if (status) *name_use = use;
        return status;
    }

    free(account_name);
    SetLastError(ERROR_NONE_MAPPED);
    return FALSE;
}

/******************************************************************************
 * LookupAccountSidLocalW [ADVAPI32.@]
 */
BOOL WINAPI
LookupAccountSidLocalW(
	PSID sid,
	LPWSTR account,
	LPDWORD accountSize,
	LPWSTR domain,
	LPDWORD domainSize,
	PSID_NAME_USE name_use )
{
    return LookupAccountSidW(NULL, sid, account, accountSize, domain, domainSize, name_use);
}

/******************************************************************************
 * SetFileSecurityA [ADVAPI32.@]
 *
 * See SetFileSecurityW.
 */
BOOL WINAPI SetFileSecurityA( LPCSTR lpFileName,
                                SECURITY_INFORMATION RequestedInformation,
                                PSECURITY_DESCRIPTOR pSecurityDescriptor)
{
    BOOL r;
    LPWSTR name;

    name = strdupAW(lpFileName);
    r = SetFileSecurityW( name, RequestedInformation, pSecurityDescriptor );
    free( name );

    return r;
}

/******************************************************************************
 * QueryWindows31FilesMigration [ADVAPI32.@]
 *
 * PARAMS
 *   x1 []
 */
BOOL WINAPI
QueryWindows31FilesMigration( DWORD x1 )
{
	FIXME("(%ld):stub\n",x1);
	return TRUE;
}

/******************************************************************************
 * SynchronizeWindows31FilesAndWindowsNTRegistry [ADVAPI32.@]
 *
 * PARAMS
 *   x1 []
 *   x2 []
 *   x3 []
 *   x4 []
 */
BOOL WINAPI
SynchronizeWindows31FilesAndWindowsNTRegistry( DWORD x1, DWORD x2, DWORD x3,
                                               DWORD x4 )
{
	FIXME("(0x%08lx,0x%08lx,0x%08lx,0x%08lx):stub\n",x1,x2,x3,x4);
	return TRUE;
}

/******************************************************************************
 * NotifyBootConfigStatus [ADVAPI32.@]
 *
 * PARAMS
 *   x1 []
 */
BOOL WINAPI
NotifyBootConfigStatus( BOOL x1 )
{
	FIXME("(0x%08d):stub\n",x1);
	return TRUE;
}

/******************************************************************************
 * LookupAccountNameA [ADVAPI32.@]
 */
BOOL WINAPI
LookupAccountNameA(
	IN LPCSTR system,
	IN LPCSTR account,
	OUT PSID sid,
	OUT LPDWORD cbSid,
	LPSTR ReferencedDomainName,
	IN OUT LPDWORD cbReferencedDomainName,
	OUT PSID_NAME_USE name_use )
{
    BOOL ret;
    UNICODE_STRING lpSystemW;
    UNICODE_STRING lpAccountW;
    LPWSTR lpReferencedDomainNameW = NULL;

    RtlCreateUnicodeStringFromAsciiz(&lpSystemW, system);
    RtlCreateUnicodeStringFromAsciiz(&lpAccountW, account);

    if (ReferencedDomainName)
        lpReferencedDomainNameW = malloc(*cbReferencedDomainName * sizeof(WCHAR));

    ret = LookupAccountNameW(lpSystemW.Buffer, lpAccountW.Buffer, sid, cbSid, lpReferencedDomainNameW,
        cbReferencedDomainName, name_use);

    if (ret && lpReferencedDomainNameW)
    {
        WideCharToMultiByte(CP_ACP, 0, lpReferencedDomainNameW, -1,
            ReferencedDomainName, *cbReferencedDomainName+1, NULL, NULL);
    }

    RtlFreeUnicodeString(&lpSystemW);
    RtlFreeUnicodeString(&lpAccountW);
    free(lpReferencedDomainNameW);

    return ret;
}

/******************************************************************************
 * lookup_user_account_name
 */
static BOOL lookup_user_account_name(PSID Sid, PDWORD cbSid, LPWSTR ReferencedDomainName,
                                     LPDWORD cchReferencedDomainName, PSID_NAME_USE peUse )
{
    char buffer[sizeof(TOKEN_USER) + sizeof(SID) + sizeof(DWORD)*SID_MAX_SUB_AUTHORITIES];
    DWORD len = sizeof(buffer);
    HANDLE token;
    BOOL ret;
    PSID pSid;
    WCHAR domainName[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD nameLen;

    if (!OpenThreadToken(GetCurrentThread(), TOKEN_READ, TRUE, &token))
    {
        if (GetLastError() != ERROR_NO_TOKEN) return FALSE;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_READ, &token)) return FALSE;
    }

    ret = GetTokenInformation(token, TokenUser, buffer, len, &len);
    CloseHandle( token );

    if (!ret) return FALSE;

    pSid = ((TOKEN_USER *)buffer)->User.Sid;

    if (Sid != NULL && (*cbSid >= GetLengthSid(pSid)))
       CopySid(*cbSid, Sid, pSid);
    if (*cbSid < GetLengthSid(pSid))
    {
       SetLastError(ERROR_INSUFFICIENT_BUFFER);
       ret = FALSE;
    }
    *cbSid = GetLengthSid(pSid);

    nameLen = MAX_COMPUTERNAME_LENGTH + 1;
    if (!GetComputerNameW(domainName, &nameLen))
    {
        domainName[0] = 0;
        nameLen = 0;
    }
    if (*cchReferencedDomainName <= nameLen || !ret)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        nameLen += 1;
        ret = FALSE;
    }
    else if (ReferencedDomainName)
        lstrcpyW(ReferencedDomainName, domainName);

    *cchReferencedDomainName = nameLen;

    if (ret)
        *peUse = SidTypeUser;

    return ret;
}

/******************************************************************************
 * lookup_computer_account_name
 */
static BOOL lookup_computer_account_name(PSID Sid, PDWORD cbSid, LPWSTR ReferencedDomainName,
                                         LPDWORD cchReferencedDomainName, PSID_NAME_USE peUse )
{
    MAX_SID local;
    BOOL ret;
    WCHAR domainName[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD nameLen;

    if ((ret = ADVAPI_GetComputerSid(&local)))
    {
        if (Sid != NULL && (*cbSid >= GetLengthSid(&local)))
           CopySid(*cbSid, Sid, &local);
        if (*cbSid < GetLengthSid(&local))
        {
           SetLastError(ERROR_INSUFFICIENT_BUFFER);
           ret = FALSE;
        }
        *cbSid = GetLengthSid(&local);
    }

    nameLen = MAX_COMPUTERNAME_LENGTH + 1;
    if (!GetComputerNameW(domainName, &nameLen))
    {
        domainName[0] = 0;
        nameLen = 0;
    }
    if (*cchReferencedDomainName <= nameLen || !ret)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        nameLen += 1;
        ret = FALSE;
    }
    else if (ReferencedDomainName)
        lstrcpyW(ReferencedDomainName, domainName);

    *cchReferencedDomainName = nameLen;

    if (ret)
        *peUse = SidTypeDomain;

    return ret;
}

static void split_domain_account( const LSA_UNICODE_STRING *str, LSA_UNICODE_STRING *account,
                                  LSA_UNICODE_STRING *domain )
{
    WCHAR *p = str->Buffer + str->Length / sizeof(WCHAR) - 1;

    while (p > str->Buffer && *p != '\\') p--;

    if (p >= str->Buffer && *p == '\\')
    {
        domain->Buffer = str->Buffer;
        domain->Length = (p - str->Buffer) * sizeof(WCHAR);

        account->Buffer = p + 1;
        account->Length = str->Length - ((p - str->Buffer + 1) * sizeof(WCHAR));
    }
    else
    {
        domain->Buffer = NULL;
        domain->Length = 0;

        account->Buffer = str->Buffer;
        account->Length = str->Length;
    }
}

static BOOL match_domain( ULONG idx, const LSA_UNICODE_STRING *domain )
{
    ULONG len = lstrlenW( ACCOUNT_SIDS[idx].domain );

    if (len == domain->Length / sizeof(WCHAR) && !wcsnicmp( domain->Buffer, ACCOUNT_SIDS[idx].domain, len ))
        return TRUE;

    return FALSE;
}

static BOOL match_account( ULONG idx, const LSA_UNICODE_STRING *account )
{
    ULONG len = lstrlenW( ACCOUNT_SIDS[idx].account );

    if (len == account->Length / sizeof(WCHAR) && !wcsnicmp( account->Buffer, ACCOUNT_SIDS[idx].account, len ))
        return TRUE;

    if (ACCOUNT_SIDS[idx].alias)
    {
        len = lstrlenW( ACCOUNT_SIDS[idx].alias );
        if (len == account->Length / sizeof(WCHAR) && !wcsnicmp( account->Buffer, ACCOUNT_SIDS[idx].alias, len ))
            return TRUE;
    }
    return FALSE;
}

/*
 * Helper function for LookupAccountNameW
 */
BOOL lookup_local_wellknown_name( const LSA_UNICODE_STRING *account_and_domain,
                                  PSID Sid, LPDWORD cbSid,
                                  LPWSTR ReferencedDomainName,
                                  LPDWORD cchReferencedDomainName,
                                  PSID_NAME_USE peUse, BOOL *handled )
{
    PSID pSid;
    LSA_UNICODE_STRING account, domain;
    BOOL ret = TRUE;
    ULONG i;

    *handled = FALSE;
    split_domain_account( account_and_domain, &account, &domain );

    for (i = 0; i < ARRAY_SIZE(ACCOUNT_SIDS); i++)
    {
        /* check domain first */
        if (domain.Buffer && !match_domain( i, &domain )) continue;

        if (match_account( i, &account ))
        {
            DWORD len, sidLen = SECURITY_MAX_SID_SIZE;

            if (!(pSid = malloc( sidLen ))) return FALSE;

            if ((ret = CreateWellKnownSid( ACCOUNT_SIDS[i].type, NULL, pSid, &sidLen )))
            {
                if (*cbSid < sidLen)
                {
                    SetLastError(ERROR_INSUFFICIENT_BUFFER);
                    ret = FALSE;
                }
                else if (Sid)
                {
                    CopySid(*cbSid, Sid, pSid);
                }
                *cbSid = sidLen;
            }

            len = lstrlenW( ACCOUNT_SIDS[i].domain );
            if (*cchReferencedDomainName <= len || !ret)
            {
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                len++;
                ret = FALSE;
            }
            else if (ReferencedDomainName)
            {
                lstrcpyW( ReferencedDomainName, ACCOUNT_SIDS[i].domain );
            }

            *cchReferencedDomainName = len;
            if (ret)
                *peUse = ACCOUNT_SIDS[i].name_use;

            free(pSid);
            *handled = TRUE;
            return ret;
        }
    }
    /* Check NT SERVICE domain and NT SERVICE\<ServiceName> per-service SIDs */
    if ((domain.Buffer && domain.Length / sizeof(WCHAR) == lstrlenW(L"NT SERVICE") &&
         !wcsnicmp( domain.Buffer, L"NT SERVICE", lstrlenW(L"NT SERVICE") )) ||
        (!domain.Buffer && account.Length / sizeof(WCHAR) == lstrlenW(L"NT SERVICE") &&
         !wcsnicmp( account.Buffer, L"NT SERVICE", lstrlenW(L"NT SERVICE") )))
    {
        static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
        MAX_SID svc_sid;
        DWORD sidLen, len;
        SID_NAME_USE sid_use;
        BOOL matched = FALSE;

        if (!domain.Buffer)
        {
            memset( &svc_sid, 0, sizeof(svc_sid) );
            svc_sid.Revision = SID_REVISION;
            svc_sid.SubAuthorityCount = 1;
            svc_sid.IdentifierAuthority = nt_auth;
            svc_sid.SubAuthority[0] = SECURITY_SERVICE_ID_BASE_RID;
            sid_use = SidTypeDomain;
            matched = TRUE;
        }
        else if (account.Length &&
                 service_exists_in_registry( account.Buffer, account.Length / sizeof(WCHAR) ) &&
                 build_service_sid( account.Buffer, account.Length / sizeof(WCHAR), &svc_sid ))
        {
            sid_use = SidTypeWellKnownGroup;
            matched = TRUE;
        }

        if (matched)
        {
            sidLen = GetLengthSid( &svc_sid );
            if (*cbSid < sidLen)
            {
                SetLastError( ERROR_INSUFFICIENT_BUFFER );
                ret = FALSE;
            }
            else if (Sid)
            {
                CopySid( *cbSid, Sid, &svc_sid );
            }
            *cbSid = sidLen;

            len = lstrlenW( L"NT SERVICE" );
            if (*cchReferencedDomainName <= len || !ret)
            {
                SetLastError( ERROR_INSUFFICIENT_BUFFER );
                len++;
                ret = FALSE;
            }
            else if (ReferencedDomainName)
            {
                lstrcpyW( ReferencedDomainName, L"NT SERVICE" );
            }

            *cchReferencedDomainName = len;
            if (ret)
                *peUse = sid_use;

            *handled = TRUE;
            return ret;
        }
    }

    return ret;
}

BOOL lookup_local_user_name( const LSA_UNICODE_STRING *account_and_domain,
                             PSID Sid, LPDWORD cbSid,
                             LPWSTR ReferencedDomainName,
                             LPDWORD cchReferencedDomainName,
                             PSID_NAME_USE peUse, BOOL *handled )
{
    DWORD nameLen;
    LPWSTR userName = NULL;
    LSA_UNICODE_STRING account, domain;
    BOOL ret = TRUE;

    *handled = FALSE;
    split_domain_account( account_and_domain, &account, &domain );

    /* Let the current Unix user id masquerade as first Windows user account */

    nameLen = UNLEN + 1;
    if (!(userName = malloc( nameLen * sizeof(WCHAR) ))) return FALSE;

    if (domain.Buffer)
    {
        /* check to make sure this account is on this computer */
        if (GetComputerNameW( userName, &nameLen ) &&
            (domain.Length / sizeof(WCHAR) != nameLen || wcsnicmp( domain.Buffer, userName, nameLen )))
        {
            SetLastError(ERROR_NONE_MAPPED);
            ret = FALSE;
        }
        nameLen = UNLEN + 1;
    }

    if (GetUserNameW( userName, &nameLen ) &&
        account.Length / sizeof(WCHAR) == nameLen - 1 && !wcsnicmp( account.Buffer, userName, nameLen - 1 ))
    {
            ret = lookup_user_account_name( Sid, cbSid, ReferencedDomainName, cchReferencedDomainName, peUse );
            *handled = TRUE;
    }
    else
    {
        nameLen = UNLEN + 1;
        if (GetComputerNameW( userName, &nameLen ) &&
            account.Length / sizeof(WCHAR) == nameLen && !wcsnicmp( account.Buffer, userName , nameLen ))
        {
            ret = lookup_computer_account_name( Sid, cbSid, ReferencedDomainName, cchReferencedDomainName, peUse );
            *handled = TRUE;
        }
    }

    free(userName);
    return ret;
}

/******************************************************************************
 * LookupAccountNameW [ADVAPI32.@]
 */
BOOL WINAPI LookupAccountNameW( LPCWSTR lpSystemName, LPCWSTR lpAccountName, PSID Sid,
                                LPDWORD cbSid, LPWSTR ReferencedDomainName,
                                LPDWORD cchReferencedDomainName, PSID_NAME_USE peUse )
{
    BOOL ret, handled;
    LSA_UNICODE_STRING account;

    TRACE("%s %s %p %p %p %p %p\n", debugstr_w(lpSystemName), debugstr_w(lpAccountName),
          Sid, cbSid, ReferencedDomainName, cchReferencedDomainName, peUse);

    if (!ADVAPI_IsLocalComputer( lpSystemName ))
    {
        FIXME("remote computer not supported\n");
        SetLastError( RPC_S_SERVER_UNAVAILABLE );
        return FALSE;
    }

    if (!lpAccountName || !wcscmp( lpAccountName, L"" ))
    {
        lpAccountName = L"BUILTIN";
    }

    RtlInitUnicodeString( &account, lpAccountName );

    /* Check well known SIDs first */
    ret = lookup_local_wellknown_name( &account, Sid, cbSid, ReferencedDomainName,
                                       cchReferencedDomainName, peUse, &handled );
    if (handled)
        return ret;

    /* Check user names */
    ret = lookup_local_user_name( &account, Sid, cbSid, ReferencedDomainName,
                                  cchReferencedDomainName, peUse, &handled);
    if (handled)
        return ret;

    SetLastError( ERROR_NONE_MAPPED );
    return FALSE;
}

/******************************************************************************
 * AccessCheckAndAuditAlarmA [ADVAPI32.@]
 */
BOOL WINAPI AccessCheckAndAuditAlarmA(LPCSTR Subsystem, LPVOID HandleId, LPSTR ObjectTypeName,
  LPSTR ObjectName, PSECURITY_DESCRIPTOR SecurityDescriptor, DWORD DesiredAccess,
  PGENERIC_MAPPING GenericMapping, BOOL ObjectCreation, LPDWORD GrantedAccess,
  LPBOOL AccessStatus, LPBOOL pfGenerateOnClose)
{
	FIXME("stub (%s,%p,%s,%s,%p,%08lx,%p,%x,%p,%p,%p)\n", debugstr_a(Subsystem),
		HandleId, debugstr_a(ObjectTypeName), debugstr_a(ObjectName),
		SecurityDescriptor, DesiredAccess, GenericMapping,
		ObjectCreation, GrantedAccess, AccessStatus, pfGenerateOnClose);
	return TRUE;
}

BOOL WINAPI ObjectCloseAuditAlarmA(LPCSTR SubsystemName, LPVOID HandleId, BOOL GenerateOnClose)
{
    FIXME("stub (%s,%p,%x)\n", debugstr_a(SubsystemName), HandleId, GenerateOnClose);

    return TRUE;
}

BOOL WINAPI ObjectOpenAuditAlarmA(LPCSTR SubsystemName, LPVOID HandleId, LPSTR ObjectTypeName,
  LPSTR ObjectName, PSECURITY_DESCRIPTOR pSecurityDescriptor, HANDLE ClientToken, DWORD DesiredAccess,
  DWORD GrantedAccess, PPRIVILEGE_SET Privileges, BOOL ObjectCreation, BOOL AccessGranted,
  LPBOOL GenerateOnClose)
{
	FIXME("stub (%s,%p,%s,%s,%p,%p,0x%08lx,0x%08lx,%p,%x,%x,%p)\n", debugstr_a(SubsystemName),
		HandleId, debugstr_a(ObjectTypeName), debugstr_a(ObjectName), pSecurityDescriptor,
        ClientToken, DesiredAccess, GrantedAccess, Privileges, ObjectCreation, AccessGranted,
        GenerateOnClose);

    return TRUE;
}

BOOL WINAPI ObjectPrivilegeAuditAlarmA( LPCSTR SubsystemName, LPVOID HandleId, HANDLE ClientToken,
  DWORD DesiredAccess, PPRIVILEGE_SET Privileges, BOOL AccessGranted)
{
    FIXME("stub (%s,%p,%p,0x%08lx,%p,%x)\n", debugstr_a(SubsystemName), HandleId, ClientToken,
          DesiredAccess, Privileges, AccessGranted);

    return TRUE;
}

BOOL WINAPI PrivilegedServiceAuditAlarmA( LPCSTR SubsystemName, LPCSTR ServiceName, HANDLE ClientToken,
                                   PPRIVILEGE_SET Privileges, BOOL AccessGranted)
{
    FIXME("stub (%s,%s,%p,%p,%x)\n", debugstr_a(SubsystemName), debugstr_a(ServiceName),
          ClientToken, Privileges, AccessGranted);

    return TRUE;
}

#define HKEY_SPECIAL_ROOT_FIRST   HKEY_CLASSES_ROOT
#define HKEY_SPECIAL_ROOT_LAST    HKEY_DYN_DATA

/******************************************************************************
 * GetSecurityInfo [ADVAPI32.@]
 *
 * Retrieves a copy of the security descriptor associated with an object.
 *
 * PARAMS
 *  hObject              [I] A handle for the object.
 *  ObjectType           [I] The type of object.
 *  SecurityInfo         [I] A bitmask indicating what info to retrieve.
 *  ppsidOwner           [O] If non-null, receives a pointer to the owner SID.
 *  ppsidGroup           [O] If non-null, receives a pointer to the group SID.
 *  ppDacl               [O] If non-null, receives a pointer to the DACL.
 *  ppSacl               [O] If non-null, receives a pointer to the SACL.
 *  ppSecurityDescriptor [O] Receives a pointer to the security descriptor,
 *                           which must be freed with LocalFree.
 *
 * RETURNS
 *  ERROR_SUCCESS if all's well, and a WIN32 error code otherwise.
 */
DWORD WINAPI GetSecurityInfo( HANDLE handle, SE_OBJECT_TYPE type, SECURITY_INFORMATION SecurityInfo,
                              PSID *ppsidOwner, PSID *ppsidGroup, PACL *ppDacl, PACL *ppSacl,
                              PSECURITY_DESCRIPTOR *ppSecurityDescriptor )
{
    PSECURITY_DESCRIPTOR sd;
    NTSTATUS status;
    ULONG size;
    BOOL present, defaulted;
    HKEY key = NULL;

    if (!handle)
        return ERROR_INVALID_HANDLE;

    /* A NULL descriptor is allowed if any one of the other pointers is not NULL */
    if (!(ppsidOwner||ppsidGroup||ppDacl||ppSacl||ppSecurityDescriptor)) return ERROR_INVALID_PARAMETER;

    /* If no descriptor, we have to check that there's a pointer for the requested information */
    if( !ppSecurityDescriptor && (
        ((SecurityInfo & OWNER_SECURITY_INFORMATION) && !ppsidOwner)
    ||  ((SecurityInfo & GROUP_SECURITY_INFORMATION) && !ppsidGroup)
    ||  ((SecurityInfo & DACL_SECURITY_INFORMATION)  && !ppDacl)
    ||  ((SecurityInfo & SACL_SECURITY_INFORMATION)  && !ppSacl)  ))
        return ERROR_INVALID_PARAMETER;

    switch (type)
    {
    case SE_SERVICE:
        if (!QueryServiceObjectSecurity( handle, SecurityInfo, NULL, 0, &size )
            && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            return GetLastError();

        if (!(sd = LocalAlloc( 0, size ))) return ERROR_NOT_ENOUGH_MEMORY;

        if (!QueryServiceObjectSecurity( handle, SecurityInfo, sd, size, &size ))
        {
            LocalFree(sd);
            return GetLastError();
        }
        break;

    case SE_WINDOW_OBJECT:
        if (!GetUserObjectSecurity( handle, &SecurityInfo, NULL, 0, &size )
                && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            return GetLastError();

        if (!(sd = LocalAlloc( 0, size )))
            return ERROR_NOT_ENOUGH_MEMORY;

        if (!GetUserObjectSecurity( handle, &SecurityInfo, sd, size, &size ))
        {
            LocalFree( sd );
            return GetLastError();
        }
        break;

    case SE_KERNEL_OBJECT:
    case SE_FILE_OBJECT:
    case SE_WMIGUID_OBJECT:
    case SE_REGISTRY_KEY:
        if (type == SE_REGISTRY_KEY && (HandleToUlong(handle) >= HandleToUlong(HKEY_SPECIAL_ROOT_FIRST))
                && (HandleToUlong(handle) <= HandleToUlong(HKEY_SPECIAL_ROOT_LAST)))
        {
            REGSAM access = READ_CONTROL;
            DWORD ret;

            if (SecurityInfo & SACL_SECURITY_INFORMATION)
                access |= ACCESS_SYSTEM_SECURITY;

            if ((ret = RegCreateKeyExW( handle, NULL, 0, NULL, 0, access, NULL, &key, NULL )))
                return ret;

            handle = key;
        }

        status = NtQuerySecurityObject( handle, SecurityInfo, NULL, 0, &size );
        if (status != STATUS_SUCCESS && status != STATUS_BUFFER_TOO_SMALL)
        {
            RegCloseKey( key );
            return RtlNtStatusToDosError( status );
        }

        if (!(sd = LocalAlloc( 0, size )))
        {
            RegCloseKey( key );
            return ERROR_NOT_ENOUGH_MEMORY;
        }

        if ((status = NtQuerySecurityObject( handle, SecurityInfo, sd, size, &size )))
        {
            RegCloseKey( key );
            LocalFree(sd);
            return RtlNtStatusToDosError( status );
        }
        RegCloseKey( key );
        break;

    default:
        FIXME("unimplemented type %u\n", type);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }

    if (ppsidOwner)
    {
        *ppsidOwner = NULL;
        GetSecurityDescriptorOwner(sd, ppsidOwner, &defaulted);
    }
    if (ppsidGroup)
    {
        *ppsidGroup = NULL;
        GetSecurityDescriptorGroup(sd, ppsidGroup, &defaulted);
    }
    if (ppDacl)
    {
        *ppDacl = NULL;
        GetSecurityDescriptorDacl(sd, &present, ppDacl, &defaulted);
    }
    if (ppSacl)
    {
        *ppSacl = NULL;
        GetSecurityDescriptorSacl(sd, &present, ppSacl, &defaulted);
    }
    if (ppSecurityDescriptor)
        *ppSecurityDescriptor = sd;

    /* The security descriptor (sd) cannot be freed if ppSecurityDescriptor is
     * NULL, because native happily returns the SIDs and ACLs that are requested
     * in this case.
     */

    return ERROR_SUCCESS;
}

/******************************************************************************
 * GetSecurityInfoExA [ADVAPI32.@]
 */
DWORD WINAPI GetSecurityInfoExA(
	HANDLE hObject, SE_OBJECT_TYPE ObjectType,
	SECURITY_INFORMATION SecurityInfo, LPCSTR lpProvider,
	LPCSTR lpProperty, PACTRL_ACCESSA *ppAccessList,
	PACTRL_AUDITA *ppAuditList, LPSTR *lppOwner, LPSTR *lppGroup
)
{
  FIXME("stub!\n");
  return ERROR_BAD_PROVIDER;
}

/******************************************************************************
 * GetSecurityInfoExW [ADVAPI32.@]
 */
DWORD WINAPI GetSecurityInfoExW(
	HANDLE hObject, SE_OBJECT_TYPE ObjectType, 
	SECURITY_INFORMATION SecurityInfo, LPCWSTR lpProvider,
	LPCWSTR lpProperty, PACTRL_ACCESSW *ppAccessList, 
	PACTRL_AUDITW *ppAuditList, LPWSTR *lppOwner, LPWSTR *lppGroup
)
{
  FIXME("stub!\n");
  return ERROR_BAD_PROVIDER; 
}

/******************************************************************************
 * BuildExplicitAccessWithNameA [ADVAPI32.@]
 */
VOID WINAPI BuildExplicitAccessWithNameA( PEXPLICIT_ACCESSA pExplicitAccess,
                                          LPSTR pTrusteeName, DWORD AccessPermissions,
                                          ACCESS_MODE AccessMode, DWORD Inheritance )
{
    TRACE("%p %s 0x%08lx 0x%08x 0x%08lx\n", pExplicitAccess, debugstr_a(pTrusteeName),
          AccessPermissions, AccessMode, Inheritance);

    pExplicitAccess->grfAccessPermissions = AccessPermissions;
    pExplicitAccess->grfAccessMode = AccessMode;
    pExplicitAccess->grfInheritance = Inheritance;

    pExplicitAccess->Trustee.pMultipleTrustee = NULL;
    pExplicitAccess->Trustee.MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pExplicitAccess->Trustee.TrusteeForm = TRUSTEE_IS_NAME;
    pExplicitAccess->Trustee.TrusteeType = TRUSTEE_IS_UNKNOWN;
    pExplicitAccess->Trustee.ptstrName = pTrusteeName;
}

/******************************************************************************
 * BuildExplicitAccessWithNameW [ADVAPI32.@]
 */
VOID WINAPI BuildExplicitAccessWithNameW( PEXPLICIT_ACCESSW pExplicitAccess,
                                          LPWSTR pTrusteeName, DWORD AccessPermissions,
                                          ACCESS_MODE AccessMode, DWORD Inheritance )
{
    TRACE("%p %s 0x%08lx 0x%08x 0x%08lx\n", pExplicitAccess, debugstr_w(pTrusteeName),
          AccessPermissions, AccessMode, Inheritance);

    pExplicitAccess->grfAccessPermissions = AccessPermissions;
    pExplicitAccess->grfAccessMode = AccessMode;
    pExplicitAccess->grfInheritance = Inheritance;

    pExplicitAccess->Trustee.pMultipleTrustee = NULL;
    pExplicitAccess->Trustee.MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pExplicitAccess->Trustee.TrusteeForm = TRUSTEE_IS_NAME;
    pExplicitAccess->Trustee.TrusteeType = TRUSTEE_IS_UNKNOWN;
    pExplicitAccess->Trustee.ptstrName = pTrusteeName;
}

/******************************************************************************
 * BuildTrusteeWithObjectsAndNameA [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithObjectsAndNameA( PTRUSTEEA pTrustee, POBJECTS_AND_NAME_A pObjName,
                                             SE_OBJECT_TYPE ObjectType, LPSTR ObjectTypeName,
                                             LPSTR InheritedObjectTypeName, LPSTR Name )
{
    DWORD ObjectsPresent = 0;

    TRACE("%p %p 0x%08x %p %p %s\n", pTrustee, pObjName,
          ObjectType, ObjectTypeName, InheritedObjectTypeName, debugstr_a(Name));

    /* Fill the OBJECTS_AND_NAME structure */
    pObjName->ObjectType = ObjectType;
    if (ObjectTypeName != NULL)
    {
        ObjectsPresent |= ACE_OBJECT_TYPE_PRESENT;
    }

    pObjName->InheritedObjectTypeName = InheritedObjectTypeName;
    if (InheritedObjectTypeName != NULL)
    {
        ObjectsPresent |= ACE_INHERITED_OBJECT_TYPE_PRESENT;
    }

    pObjName->ObjectsPresent = ObjectsPresent;
    pObjName->ptstrName = Name;

    /* Fill the TRUSTEE structure */
    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_OBJECTS_AND_NAME;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = (LPSTR)pObjName;
}

/******************************************************************************
 * BuildTrusteeWithObjectsAndNameW [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithObjectsAndNameW( PTRUSTEEW pTrustee, POBJECTS_AND_NAME_W pObjName,
                                             SE_OBJECT_TYPE ObjectType, LPWSTR ObjectTypeName,
                                             LPWSTR InheritedObjectTypeName, LPWSTR Name )
{
    DWORD ObjectsPresent = 0;

    TRACE("%p %p 0x%08x %p %p %s\n", pTrustee, pObjName,
          ObjectType, ObjectTypeName, InheritedObjectTypeName, debugstr_w(Name));

    /* Fill the OBJECTS_AND_NAME structure */
    pObjName->ObjectType = ObjectType;
    if (ObjectTypeName != NULL)
    {
        ObjectsPresent |= ACE_OBJECT_TYPE_PRESENT;
    }

    pObjName->InheritedObjectTypeName = InheritedObjectTypeName;
    if (InheritedObjectTypeName != NULL)
    {
        ObjectsPresent |= ACE_INHERITED_OBJECT_TYPE_PRESENT;
    }

    pObjName->ObjectsPresent = ObjectsPresent;
    pObjName->ptstrName = Name;

    /* Fill the TRUSTEE structure */
    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_OBJECTS_AND_NAME;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = (LPWSTR)pObjName;
}

/******************************************************************************
 * BuildTrusteeWithObjectsAndSidA [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithObjectsAndSidA( PTRUSTEEA pTrustee, POBJECTS_AND_SID pObjSid,
                                            GUID* pObjectGuid, GUID* pInheritedObjectGuid, PSID pSid )
{
    DWORD ObjectsPresent = 0;

    TRACE("%p %p %p %p %p\n", pTrustee, pObjSid, pObjectGuid, pInheritedObjectGuid, pSid);

    /* Fill the OBJECTS_AND_SID structure */
    if (pObjectGuid != NULL)
    {
        pObjSid->ObjectTypeGuid = *pObjectGuid;
        ObjectsPresent |= ACE_OBJECT_TYPE_PRESENT;
    }
    else
    {
        ZeroMemory(&pObjSid->ObjectTypeGuid,
                   sizeof(GUID));
    }

    if (pInheritedObjectGuid != NULL)
    {
        pObjSid->InheritedObjectTypeGuid = *pInheritedObjectGuid;
        ObjectsPresent |= ACE_INHERITED_OBJECT_TYPE_PRESENT;
    }
    else
    {
        ZeroMemory(&pObjSid->InheritedObjectTypeGuid,
                   sizeof(GUID));
    }

    pObjSid->ObjectsPresent = ObjectsPresent;
    pObjSid->pSid = pSid;

    /* Fill the TRUSTEE structure */
    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_OBJECTS_AND_SID;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = (LPSTR) pObjSid;
}

/******************************************************************************
 * BuildTrusteeWithObjectsAndSidW [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithObjectsAndSidW( PTRUSTEEW pTrustee, POBJECTS_AND_SID pObjSid,
                                            GUID* pObjectGuid, GUID* pInheritedObjectGuid, PSID pSid )
{
    DWORD ObjectsPresent = 0;

    TRACE("%p %p %p %p %p\n", pTrustee, pObjSid, pObjectGuid, pInheritedObjectGuid, pSid);

    /* Fill the OBJECTS_AND_SID structure */
    if (pObjectGuid != NULL)
    {
        pObjSid->ObjectTypeGuid = *pObjectGuid;
        ObjectsPresent |= ACE_OBJECT_TYPE_PRESENT;
    }
    else
    {
        ZeroMemory(&pObjSid->ObjectTypeGuid,
                   sizeof(GUID));
    }

    if (pInheritedObjectGuid != NULL)
    {
        pObjSid->InheritedObjectTypeGuid = *pInheritedObjectGuid;
        ObjectsPresent |= ACE_INHERITED_OBJECT_TYPE_PRESENT;
    }
    else
    {
        ZeroMemory(&pObjSid->InheritedObjectTypeGuid,
                   sizeof(GUID));
    }

    pObjSid->ObjectsPresent = ObjectsPresent;
    pObjSid->pSid = pSid;

    /* Fill the TRUSTEE structure */
    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_OBJECTS_AND_SID;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = (LPWSTR) pObjSid;
}

/******************************************************************************
 * BuildTrusteeWithSidA [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithSidA(PTRUSTEEA pTrustee, PSID pSid)
{
    TRACE("%p %p\n", pTrustee, pSid);

    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_SID;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = pSid;
}

/******************************************************************************
 * BuildTrusteeWithSidW [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithSidW(PTRUSTEEW pTrustee, PSID pSid)
{
    TRACE("%p %p\n", pTrustee, pSid);

    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_SID;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = pSid;
}

/******************************************************************************
 * BuildTrusteeWithNameA [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithNameA(PTRUSTEEA pTrustee, LPSTR name)
{
    TRACE("%p %s\n", pTrustee, debugstr_a(name) );

    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_NAME;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = name;
}

/******************************************************************************
 * BuildTrusteeWithNameW [ADVAPI32.@]
 */
VOID WINAPI BuildTrusteeWithNameW(PTRUSTEEW pTrustee, LPWSTR name)
{
    TRACE("%p %s\n", pTrustee, debugstr_w(name) );

    pTrustee->pMultipleTrustee = NULL;
    pTrustee->MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
    pTrustee->TrusteeForm = TRUSTEE_IS_NAME;
    pTrustee->TrusteeType = TRUSTEE_IS_UNKNOWN;
    pTrustee->ptstrName = name;
}

/****************************************************************************** 
 * GetTrusteeFormA [ADVAPI32.@] 
 */ 
TRUSTEE_FORM WINAPI GetTrusteeFormA(PTRUSTEEA pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return TRUSTEE_BAD_FORM; 
  
    return pTrustee->TrusteeForm; 
}  
  
/****************************************************************************** 
 * GetTrusteeFormW [ADVAPI32.@] 
 */ 
TRUSTEE_FORM WINAPI GetTrusteeFormW(PTRUSTEEW pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return TRUSTEE_BAD_FORM; 
  
    return pTrustee->TrusteeForm; 
}  
  
/****************************************************************************** 
 * GetTrusteeNameA [ADVAPI32.@] 
 */ 
LPSTR WINAPI GetTrusteeNameA(PTRUSTEEA pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return NULL; 
  
    return pTrustee->ptstrName; 
}  
  
/****************************************************************************** 
 * GetTrusteeNameW [ADVAPI32.@] 
 */ 
LPWSTR WINAPI GetTrusteeNameW(PTRUSTEEW pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return NULL; 
  
    return pTrustee->ptstrName; 
}  
  
/****************************************************************************** 
 * GetTrusteeTypeA [ADVAPI32.@] 
 */ 
TRUSTEE_TYPE WINAPI GetTrusteeTypeA(PTRUSTEEA pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return TRUSTEE_IS_UNKNOWN; 
  
    return pTrustee->TrusteeType; 
}  
  
/****************************************************************************** 
 * GetTrusteeTypeW [ADVAPI32.@] 
 */ 
TRUSTEE_TYPE WINAPI GetTrusteeTypeW(PTRUSTEEW pTrustee) 
{  
    TRACE("(%p)\n", pTrustee); 
  
    if (!pTrustee) 
        return TRUSTEE_IS_UNKNOWN; 
  
    return pTrustee->TrusteeType; 
} 
 
static DWORD trustee_name_A_to_W(TRUSTEE_FORM form, char *trustee_nameA, WCHAR **ptrustee_nameW)
{
    switch (form)
    {
    case TRUSTEE_IS_NAME:
    {
        *ptrustee_nameW = strdupAW(trustee_nameA);
        return ERROR_SUCCESS;
    }
    case TRUSTEE_IS_OBJECTS_AND_NAME:
    {
        OBJECTS_AND_NAME_A *objA = (OBJECTS_AND_NAME_A *)trustee_nameA;
        OBJECTS_AND_NAME_W *objW = NULL;

        if (objA)
        {
            if (!(objW = malloc( sizeof(OBJECTS_AND_NAME_W) )))
                return ERROR_NOT_ENOUGH_MEMORY;

            objW->ObjectsPresent = objA->ObjectsPresent;
            objW->ObjectType = objA->ObjectType;
            objW->ObjectTypeName = strdupAW(objA->ObjectTypeName);
            objW->InheritedObjectTypeName = strdupAW(objA->InheritedObjectTypeName);
            objW->ptstrName = strdupAW(objA->ptstrName);
        }

        *ptrustee_nameW = (WCHAR *)objW;
        return ERROR_SUCCESS;
    }
    /* These forms do not require conversion. */
    case TRUSTEE_IS_SID:
    case TRUSTEE_IS_OBJECTS_AND_SID:
        *ptrustee_nameW = (WCHAR *)trustee_nameA;
        return ERROR_SUCCESS;
    default:
        return ERROR_INVALID_PARAMETER;
    }
}

static void free_trustee_name(TRUSTEE_FORM form, WCHAR *trustee_nameW)
{
    switch (form)
    {
    case TRUSTEE_IS_NAME:
        free( trustee_nameW );
        break;
    case TRUSTEE_IS_OBJECTS_AND_NAME:
    {
        OBJECTS_AND_NAME_W *objW = (OBJECTS_AND_NAME_W *)trustee_nameW;

        if (objW)
        {
            free( objW->ptstrName );
            free( objW->InheritedObjectTypeName );
            free( objW->ObjectTypeName );
            free( objW );
        }

        break;
    }
    /* Other forms did not require allocation, so no freeing is necessary. */
    default:
        break;
    }
}

static DWORD trustee_to_sid( DWORD nDestinationSidLength, PSID pDestinationSid, PTRUSTEEW pTrustee )
{
    if (pTrustee->MultipleTrusteeOperation == TRUSTEE_IS_IMPERSONATE)
    {
        WARN("bad multiple trustee operation %d\n", pTrustee->MultipleTrusteeOperation);
        return ERROR_INVALID_PARAMETER;
    }

    switch (pTrustee->TrusteeForm)
    {
    case TRUSTEE_IS_SID:
        if (!CopySid(nDestinationSidLength, pDestinationSid, pTrustee->ptstrName))
        {
            WARN("bad sid %p\n", pTrustee->ptstrName);
            return ERROR_INVALID_PARAMETER;
        }
        break;
    case TRUSTEE_IS_NAME:
    {
        DWORD sid_size = nDestinationSidLength;
        DWORD domain_size = MAX_COMPUTERNAME_LENGTH + 1;
        SID_NAME_USE use;
        if (!wcscmp( pTrustee->ptstrName, L"CURRENT_USER" ))
        {
            if (!lookup_user_account_name( pDestinationSid, &sid_size, NULL, &domain_size, &use ))
            {
                return GetLastError();
            }
        }
        else if (!LookupAccountNameW(NULL, pTrustee->ptstrName, pDestinationSid, &sid_size, NULL, &domain_size, &use))
        {
            WARN("bad user name %s\n", debugstr_w(pTrustee->ptstrName));
            return ERROR_INVALID_PARAMETER;
        }
        break;
    }
    case TRUSTEE_IS_OBJECTS_AND_SID:
        FIXME("TRUSTEE_IS_OBJECTS_AND_SID unimplemented\n");
        break;
    case TRUSTEE_IS_OBJECTS_AND_NAME:
        FIXME("TRUSTEE_IS_OBJECTS_AND_NAME unimplemented\n");
        break;
    default:
        WARN("bad trustee form %d\n", pTrustee->TrusteeForm);
        return ERROR_INVALID_PARAMETER;
    }

    return ERROR_SUCCESS;
}

/******************************************************************************
 * SetEntriesInAclA [ADVAPI32.@]
 */
DWORD WINAPI SetEntriesInAclA( ULONG count, PEXPLICIT_ACCESSA pEntries,
                               PACL OldAcl, PACL* NewAcl )
{
    DWORD err = ERROR_SUCCESS;
    EXPLICIT_ACCESSW *pEntriesW;
    UINT alloc_index, free_index;

    TRACE("%ld %p %p %p\n", count, pEntries, OldAcl, NewAcl);

    if (NewAcl)
        *NewAcl = NULL;

    if (!count && !OldAcl)
        return ERROR_SUCCESS;

    pEntriesW = malloc( count * sizeof(EXPLICIT_ACCESSW) );
    if (!pEntriesW)
        return ERROR_NOT_ENOUGH_MEMORY;

    for (alloc_index = 0; alloc_index < count; ++alloc_index)
    {
        pEntriesW[alloc_index].grfAccessPermissions = pEntries[alloc_index].grfAccessPermissions;
        pEntriesW[alloc_index].grfAccessMode = pEntries[alloc_index].grfAccessMode;
        pEntriesW[alloc_index].grfInheritance = pEntries[alloc_index].grfInheritance;
        pEntriesW[alloc_index].Trustee.pMultipleTrustee = NULL; /* currently not supported */
        pEntriesW[alloc_index].Trustee.MultipleTrusteeOperation = pEntries[alloc_index].Trustee.MultipleTrusteeOperation;
        pEntriesW[alloc_index].Trustee.TrusteeForm = pEntries[alloc_index].Trustee.TrusteeForm;
        pEntriesW[alloc_index].Trustee.TrusteeType = pEntries[alloc_index].Trustee.TrusteeType;

        err = trustee_name_A_to_W( pEntries[alloc_index].Trustee.TrusteeForm,
                                   pEntries[alloc_index].Trustee.ptstrName,
                                   &pEntriesW[alloc_index].Trustee.ptstrName );
        if (err != ERROR_SUCCESS)
        {
            if (err == ERROR_INVALID_PARAMETER)
                WARN("bad trustee form %d for trustee %d\n",
                     pEntries[alloc_index].Trustee.TrusteeForm, alloc_index);

            goto cleanup;
        }
    }

    err = SetEntriesInAclW( count, pEntriesW, OldAcl, NewAcl );

cleanup:
    /* Free any previously allocated trustee name buffers, taking into account
     * a possible out-of-memory condition while building the EXPLICIT_ACCESSW
     * list. */
    for (free_index = 0; free_index < alloc_index; ++free_index)
        free_trustee_name( pEntriesW[free_index].Trustee.TrusteeForm, pEntriesW[free_index].Trustee.ptstrName );

    free( pEntriesW );
    return err;
}

/******************************************************************************
 * SetEntriesInAclW [ADVAPI32.@]
 */
DWORD WINAPI SetEntriesInAclW( ULONG count, PEXPLICIT_ACCESSW pEntries,
                               PACL OldAcl, PACL* NewAcl )
{
    ULONG i;
    PSID *ppsid;
    DWORD ret = ERROR_SUCCESS;
    DWORD acl_size = sizeof(ACL);
    NTSTATUS status;

    TRACE("%ld %p %p %p\n", count, pEntries, OldAcl, NewAcl);

    if (NewAcl)
        *NewAcl = NULL;

    if (!count && !OldAcl)
        return ERROR_SUCCESS;

    /* allocate array of maximum sized sids allowed */
    ppsid = malloc(count * (sizeof(SID *) + FIELD_OFFSET(SID, SubAuthority[SID_MAX_SUB_AUTHORITIES])));
    if (!ppsid)
        return ERROR_OUTOFMEMORY;

    for (i = 0; i < count; i++)
    {
        ppsid[i] = (char *)&ppsid[count] + i * FIELD_OFFSET(SID, SubAuthority[SID_MAX_SUB_AUTHORITIES]);

        TRACE("[%ld]:\n\tgrfAccessPermissions = 0x%lx\n\tgrfAccessMode = %d\n\tgrfInheritance = 0x%lx\n\t"
              "Trustee.pMultipleTrustee = %p\n\tMultipleTrusteeOperation = %d\n\tTrusteeForm = %d\n\t"
              "Trustee.TrusteeType = %d\n\tptstrName = %p\n", i,
              pEntries[i].grfAccessPermissions, pEntries[i].grfAccessMode, pEntries[i].grfInheritance,
              pEntries[i].Trustee.pMultipleTrustee, pEntries[i].Trustee.MultipleTrusteeOperation,
              pEntries[i].Trustee.TrusteeForm, pEntries[i].Trustee.TrusteeType,
              pEntries[i].Trustee.ptstrName);

        ret = trustee_to_sid( FIELD_OFFSET(SID, SubAuthority[SID_MAX_SUB_AUTHORITIES]), ppsid[i], &pEntries[i].Trustee);
        if (ret)
            goto exit;

        /* Note: we overestimate the ACL size here as a tradeoff between
         * instructions (simplicity) and memory */
        switch (pEntries[i].grfAccessMode)
        {
        case GRANT_ACCESS:
        case SET_ACCESS:
            acl_size += FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + GetLengthSid(ppsid[i]);
            break;
        case DENY_ACCESS:
            acl_size += FIELD_OFFSET(ACCESS_DENIED_ACE, SidStart) + GetLengthSid(ppsid[i]);
            break;
        case SET_AUDIT_SUCCESS:
        case SET_AUDIT_FAILURE:
            acl_size += FIELD_OFFSET(SYSTEM_AUDIT_ACE, SidStart) + GetLengthSid(ppsid[i]);
            break;
        case REVOKE_ACCESS:
            break;
        default:
            WARN("bad access mode %d for trustee %ld\n", pEntries[i].grfAccessMode, i);
            ret = ERROR_INVALID_PARAMETER;
            goto exit;
        }
    }

    if (OldAcl)
    {
        ACL_SIZE_INFORMATION size_info;

        status = RtlQueryInformationAcl(OldAcl, &size_info, sizeof(size_info), AclSizeInformation);
        if (status != STATUS_SUCCESS)
        {
            ret = RtlNtStatusToDosError(status);
            goto exit;
        }
        acl_size += size_info.AclBytesInUse - sizeof(ACL);
    }

    *NewAcl = LocalAlloc(0, acl_size);
    if (!*NewAcl)
    {
        ret = ERROR_OUTOFMEMORY;
        goto exit;
    }

    status = RtlCreateAcl( *NewAcl, acl_size, ACL_REVISION );
    if (status != STATUS_SUCCESS)
    {
        ret = RtlNtStatusToDosError(status);
        goto exit;
    }

    for (i = 0; i < count; i++)
    {
        switch (pEntries[i].grfAccessMode)
        {
        case GRANT_ACCESS:
            status = RtlAddAccessAllowedAceEx(*NewAcl, ACL_REVISION,
                                              pEntries[i].grfInheritance,
                                              pEntries[i].grfAccessPermissions,
                                              ppsid[i]);
            break;
        case SET_ACCESS:
        {
            ULONG j;
            BOOL add = TRUE;
            if (OldAcl)
            {
                for (j = 0; ; j++)
                {
                    const ACE_HEADER *existing_ace_header;
                    status = RtlGetAce(OldAcl, j, (LPVOID *)&existing_ace_header);
                    if (status != STATUS_SUCCESS)
                        break;
                    if (pEntries[i].grfAccessMode == SET_ACCESS &&
                        existing_ace_header->AceType == ACCESS_ALLOWED_ACE_TYPE &&
                        EqualSid(ppsid[i], &((ACCESS_ALLOWED_ACE *)existing_ace_header)->SidStart))
                    {
                        add = FALSE;
                        break;
                    }
                }
            }
            if (add)
                status = RtlAddAccessAllowedAceEx(*NewAcl, ACL_REVISION,
                                                  pEntries[i].grfInheritance,
                                                  pEntries[i].grfAccessPermissions,
                                                  ppsid[i]);
            break;
        }
        case DENY_ACCESS:
            status = RtlAddAccessDeniedAceEx(*NewAcl, ACL_REVISION,
                                             pEntries[i].grfInheritance,
                                             pEntries[i].grfAccessPermissions,
                                             ppsid[i]);
            break;
        case SET_AUDIT_SUCCESS:
            status = RtlAddAuditAccessAceEx(*NewAcl, ACL_REVISION,
                                            pEntries[i].grfInheritance,
                                            pEntries[i].grfAccessPermissions,
                                            ppsid[i], TRUE, FALSE);
            break;
        case SET_AUDIT_FAILURE:
            status = RtlAddAuditAccessAceEx(*NewAcl, ACL_REVISION,
                                            pEntries[i].grfInheritance,
                                            pEntries[i].grfAccessPermissions,
                                            ppsid[i], FALSE, TRUE);
            break;
        default:
            FIXME("unhandled access mode %d\n", pEntries[i].grfAccessMode);
        }
    }

    if (OldAcl)
    {
        for (i = 0; ; i++)
        {
            BOOL add = TRUE;
            ULONG j;
            const ACE_HEADER *old_ace_header;
            status = RtlGetAce(OldAcl, i, (LPVOID *)&old_ace_header);
            if (status != STATUS_SUCCESS) break;
            for (j = 0; j < count; j++)
            {
                if (pEntries[j].grfAccessMode == SET_ACCESS &&
                    old_ace_header->AceType == ACCESS_ALLOWED_ACE_TYPE &&
                    EqualSid(ppsid[j], &((ACCESS_ALLOWED_ACE *)old_ace_header)->SidStart))
                {
                    status = RtlAddAccessAllowedAceEx(*NewAcl, ACL_REVISION, pEntries[j].grfInheritance, pEntries[j].grfAccessPermissions, ppsid[j]);
                    add = FALSE;
                    break;
                }
                else if (pEntries[j].grfAccessMode == REVOKE_ACCESS)
                {
                    switch (old_ace_header->AceType)
                    {
                    case ACCESS_ALLOWED_ACE_TYPE:
                        if (EqualSid(ppsid[j], &((ACCESS_ALLOWED_ACE *)old_ace_header)->SidStart))
                            add = FALSE;
                        break;
                    case ACCESS_DENIED_ACE_TYPE:
                        /* REVOKE_ACCESS does not affect ACCESS_DENIED_ACE. */
                        break;
                    case SYSTEM_AUDIT_ACE_TYPE:
                        if (EqualSid(ppsid[j], &((SYSTEM_AUDIT_ACE *)old_ace_header)->SidStart))
                            add = FALSE;
                        break;
                    case SYSTEM_ALARM_ACE_TYPE:
                        if (EqualSid(ppsid[j], &((SYSTEM_ALARM_ACE *)old_ace_header)->SidStart))
                            add = FALSE;
                        break;
                    default:
                        FIXME("unhandled ace type %d\n", old_ace_header->AceType);
                    }

                    if (!add)
                        break;
                }
            }
            if (add)
                status = RtlAddAce(*NewAcl, ACL_REVISION, 1, (PACE_HEADER)old_ace_header, old_ace_header->AceSize);
            if (status != STATUS_SUCCESS)
            {
                WARN("RtlAddAce failed with error 0x%08lx\n", status);
                ret = RtlNtStatusToDosError(status);
                break;
            }
        }
    }

exit:
    free(ppsid);
    return ret;
}

/******************************************************************************
 * SetNamedSecurityInfoA [ADVAPI32.@]
 */
DWORD WINAPI SetNamedSecurityInfoA(LPSTR pObjectName,
        SE_OBJECT_TYPE ObjectType, SECURITY_INFORMATION SecurityInfo,
        PSID psidOwner, PSID psidGroup, PACL pDacl, PACL pSacl)
{
    LPWSTR wstr;
    DWORD r;

    TRACE("%s %d %ld %p %p %p %p\n", debugstr_a(pObjectName), ObjectType,
           SecurityInfo, psidOwner, psidGroup, pDacl, pSacl);

    wstr = strdupAW(pObjectName);
    r = SetNamedSecurityInfoW( wstr, ObjectType, SecurityInfo, psidOwner,
                           psidGroup, pDacl, pSacl );

    free( wstr );

    return r;
}

/******************************************************************************
 * SetNamedSecurityInfoW [ADVAPI32.@]
 */
DWORD WINAPI SetNamedSecurityInfoW(LPWSTR pObjectName,
        SE_OBJECT_TYPE ObjectType, SECURITY_INFORMATION SecurityInfo,
        PSID psidOwner, PSID psidGroup, PACL pDacl, PACL pSacl)
{
    DWORD access = 0;
    HANDLE handle;
    DWORD err;

    TRACE( "%s %d %ld %p %p %p %p\n", debugstr_w(pObjectName), ObjectType,
           SecurityInfo, psidOwner, psidGroup, pDacl, pSacl);

    if (!pObjectName) return ERROR_INVALID_PARAMETER;

    if (SecurityInfo & (OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION))
        access |= WRITE_OWNER;
    if (SecurityInfo & DACL_SECURITY_INFORMATION)
        access |= WRITE_DAC;
    if (SecurityInfo & SACL_SECURITY_INFORMATION)
        access |= ACCESS_SYSTEM_SECURITY;

    switch (ObjectType)
    {
    case SE_SERVICE:
        if (!(err = get_security_service( pObjectName, access, &handle )))
        {
            err = SetSecurityInfo( handle, ObjectType, SecurityInfo, psidOwner, psidGroup, pDacl, pSacl );
            CloseServiceHandle( handle );
        }
        break;
    case SE_REGISTRY_KEY:
        if (!(err = get_security_regkey( pObjectName, access, &handle )))
        {
            err = SetSecurityInfo( handle, ObjectType, SecurityInfo, psidOwner, psidGroup, pDacl, pSacl );
            RegCloseKey( handle );
        }
        break;
    case SE_FILE_OBJECT:
        if (SecurityInfo & DACL_SECURITY_INFORMATION)
            access |= READ_CONTROL;
        if (!(err = get_security_file( pObjectName, access, &handle )))
        {
            err = SetSecurityInfo( handle, ObjectType, SecurityInfo, psidOwner, psidGroup, pDacl, pSacl );
            CloseHandle( handle );
        }
        break;
    default:
        FIXME( "Object type %d is not currently supported.\n", ObjectType );
        return ERROR_SUCCESS;
    }
    return err;
}

/******************************************************************************
 * GetExplicitEntriesFromAclA [ADVAPI32.@]
 */
DWORD WINAPI GetExplicitEntriesFromAclA( PACL pacl, PULONG pcCountOfExplicitEntries,
        PEXPLICIT_ACCESSA* pListOfExplicitEntries)
{
    FIXME("%p %p %p\n",pacl, pcCountOfExplicitEntries, pListOfExplicitEntries);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * GetExplicitEntriesFromAclW [ADVAPI32.@]
 */
DWORD WINAPI GetExplicitEntriesFromAclW( PACL pacl, PULONG count, PEXPLICIT_ACCESSW *list )
{
    ACL_SIZE_INFORMATION sizeinfo;
    EXPLICIT_ACCESSW *entries;
    MAX_SID *sid_entries;
    ACE_HEADER *ace;
    NTSTATUS status;
    int i;

    TRACE("%p %p %p\n",pacl, count, list);

    if (!count || !list)
        return ERROR_INVALID_PARAMETER;

    status = RtlQueryInformationAcl(pacl, &sizeinfo, sizeof(sizeinfo), AclSizeInformation);
    if (status) return RtlNtStatusToDosError(status);

    if (!sizeinfo.AceCount)
    {
        *count = 0;
        *list = NULL;
        return ERROR_SUCCESS;
    }

    entries = LocalAlloc(LMEM_FIXED | LMEM_ZEROINIT, (sizeof(EXPLICIT_ACCESSW) + sizeof(MAX_SID)) * sizeinfo.AceCount);
    if (!entries) return ERROR_OUTOFMEMORY;
    sid_entries = (MAX_SID *)(entries + sizeinfo.AceCount);

    for (i = 0; i < sizeinfo.AceCount; i++)
    {
        status = RtlGetAce(pacl, i, (void**)&ace);
        if (status) goto error;

        switch (ace->AceType)
        {
            case ACCESS_ALLOWED_ACE_TYPE:
            {
                ACCESS_ALLOWED_ACE *allow = (ACCESS_ALLOWED_ACE *)ace;
                entries[i].grfAccessMode = GRANT_ACCESS;
                entries[i].grfInheritance = ace->AceFlags;
                entries[i].grfAccessPermissions = allow->Mask;

                CopySid(sizeof(MAX_SID), (PSID)&sid_entries[i], (PSID)&allow->SidStart);
                entries[i].Trustee.pMultipleTrustee = NULL;
                entries[i].Trustee.MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
                entries[i].Trustee.TrusteeForm = TRUSTEE_IS_SID;
                entries[i].Trustee.TrusteeType = TRUSTEE_IS_UNKNOWN;
                entries[i].Trustee.ptstrName = (WCHAR *)&sid_entries[i];
                break;
            }

            case ACCESS_DENIED_ACE_TYPE:
            {
                ACCESS_DENIED_ACE *deny = (ACCESS_DENIED_ACE *)ace;
                entries[i].grfAccessMode = DENY_ACCESS;
                entries[i].grfInheritance = ace->AceFlags;
                entries[i].grfAccessPermissions = deny->Mask;

                CopySid(sizeof(MAX_SID), (PSID)&sid_entries[i], (PSID)&deny->SidStart);
                entries[i].Trustee.pMultipleTrustee = NULL;
                entries[i].Trustee.MultipleTrusteeOperation = NO_MULTIPLE_TRUSTEE;
                entries[i].Trustee.TrusteeForm = TRUSTEE_IS_SID;
                entries[i].Trustee.TrusteeType = TRUSTEE_IS_UNKNOWN;
                entries[i].Trustee.ptstrName = (WCHAR *)&sid_entries[i];
                break;
            }

            default:
                FIXME("Unhandled ace type %d\n", ace->AceType);
                entries[i].grfAccessMode = NOT_USED_ACCESS;
                continue;
        }
    }

    *count = sizeinfo.AceCount;
    *list = entries;
    return ERROR_SUCCESS;

error:
    LocalFree(entries);
    return RtlNtStatusToDosError(status);
}

/******************************************************************************
 * GetAuditedPermissionsFromAclA [ADVAPI32.@]
 */
DWORD WINAPI GetAuditedPermissionsFromAclA( PACL pacl, PTRUSTEEA pTrustee, PACCESS_MASK pSuccessfulAuditedRights,
        PACCESS_MASK pFailedAuditRights)
{
    FIXME("%p %p %p %p\n",pacl, pTrustee, pSuccessfulAuditedRights, pFailedAuditRights);
    return ERROR_CALL_NOT_IMPLEMENTED;

}

/******************************************************************************
 * GetAuditedPermissionsFromAclW [ADVAPI32.@]
 */
DWORD WINAPI GetAuditedPermissionsFromAclW( PACL pacl, PTRUSTEEW pTrustee, PACCESS_MASK pSuccessfulAuditedRights,
        PACCESS_MASK pFailedAuditRights)
{
    FIXME("%p %p %p %p\n",pacl, pTrustee, pSuccessfulAuditedRights, pFailedAuditRights);
    return ERROR_CALL_NOT_IMPLEMENTED;

}

/******************************************************************************
 * ConvertStringSecurityDescriptorToSecurityDescriptorA [ADVAPI32.@]
 */
BOOL WINAPI ConvertStringSecurityDescriptorToSecurityDescriptorA(
        LPCSTR StringSecurityDescriptor,
        DWORD StringSDRevision,
        PSECURITY_DESCRIPTOR* SecurityDescriptor,
        PULONG SecurityDescriptorSize)
{
    BOOL ret;
    LPWSTR StringSecurityDescriptorW;

    TRACE("%s, %lu, %p, %p\n", debugstr_a(StringSecurityDescriptor), StringSDRevision,
          SecurityDescriptor, SecurityDescriptorSize);

    if(!StringSecurityDescriptor)
        return FALSE;

    StringSecurityDescriptorW = strdupAW(StringSecurityDescriptor);
    ret = ConvertStringSecurityDescriptorToSecurityDescriptorW(StringSecurityDescriptorW,
                                                               StringSDRevision, SecurityDescriptor,
                                                               SecurityDescriptorSize);
    free(StringSecurityDescriptorW);

    return ret;
}

/******************************************************************************
 * ConvertSecurityDescriptorToStringSecurityDescriptorA [ADVAPI32.@]
 */
BOOL WINAPI ConvertSecurityDescriptorToStringSecurityDescriptorA(PSECURITY_DESCRIPTOR SecurityDescriptor, DWORD SDRevision, SECURITY_INFORMATION Information, LPSTR *OutputString, PULONG OutputLen)
{
    LPWSTR wstr;
    ULONG len;
    if (ConvertSecurityDescriptorToStringSecurityDescriptorW(SecurityDescriptor, SDRevision, Information, &wstr, &len))
    {
        int lenA;

        lenA = WideCharToMultiByte(CP_ACP, 0, wstr, len, NULL, 0, NULL, NULL);
        *OutputString = malloc(lenA);
        WideCharToMultiByte(CP_ACP, 0, wstr, len, *OutputString, lenA, NULL, NULL);
        LocalFree(wstr);

        if (OutputLen != NULL)
            *OutputLen = lenA;
        return TRUE;
    }
    else
    {
        *OutputString = NULL;
        if (OutputLen)
            *OutputLen = 0;
        return FALSE;
    }
}

/******************************************************************************
 * ConvertStringSidToSidA [ADVAPI32.@]
 */
BOOL WINAPI ConvertStringSidToSidA(LPCSTR StringSid, PSID* Sid)
{
    BOOL bret = FALSE;

    TRACE("%s, %p\n", debugstr_a(StringSid), Sid);
    if (GetVersion() & 0x80000000)
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    else if (!StringSid || !Sid)
        SetLastError(ERROR_INVALID_PARAMETER);
    else
    {
        WCHAR *wStringSid = strdupAW(StringSid);
        bret = ConvertStringSidToSidW(wStringSid, Sid);
        free(wStringSid);
    }
    return bret;
}

/******************************************************************************
 * ConvertSidToStringSidA [ADVAPI32.@]
 */
BOOL WINAPI ConvertSidToStringSidA(PSID pSid, LPSTR *pstr)
{
    LPWSTR wstr = NULL;
    LPSTR str;
    UINT len;

    TRACE("%p %p\n", pSid, pstr );

    if( !ConvertSidToStringSidW( pSid, &wstr ) )
        return FALSE;

    len = WideCharToMultiByte( CP_ACP, 0, wstr, -1, NULL, 0, NULL, NULL );
    str = LocalAlloc( 0, len );
    WideCharToMultiByte( CP_ACP, 0, wstr, -1, str, len, NULL, NULL );
    LocalFree( wstr );

    *pstr = str;

    return TRUE;
}

/******************************************************************************
 * CreateProcessWithLogonW [ADVAPI32.@]
 */
BOOL WINAPI CreateProcessWithLogonW( LPCWSTR user_name, LPCWSTR domain, LPCWSTR password,
                                     DWORD logon_flags, LPCWSTR application_name, LPWSTR command_line,
                                     DWORD creation_flags, void *environment, LPCWSTR current_directory,
                                     STARTUPINFOW *startup_info, PROCESS_INFORMATION *process_information )
{
    HANDLE token;

    FIXME("%s %s %p 0x%08lx %s %s 0x%08lx %p %s %p %p: semi-stub\n", debugstr_w(user_name), debugstr_w(domain),
          password, logon_flags, debugstr_w(application_name), debugstr_w(command_line), creation_flags,
          environment, debugstr_w(current_directory), startup_info, process_information);

    if (LogonUserW(user_name, domain, password, 0, 0, &token))
    {
        void *env = environment;
        BOOL ret = TRUE;

        if (!environment)
        {
            ret = CreateEnvironmentBlock(&env, token, FALSE);
            creation_flags |= CREATE_UNICODE_ENVIRONMENT;
        }

        if (ret)
        {
            ret = CreateProcessAsUserW( token, application_name, command_line, NULL, NULL, FALSE,
                    creation_flags, env, current_directory, startup_info, process_information );
        }
        if (env != environment)
            DestroyEnvironmentBlock(env);
        CloseHandle(token);
        return ret;
    }

    return FALSE;
}

/******************************************************************************
 * CreateProcessWithTokenW [ADVAPI32.@]
 */
BOOL WINAPI CreateProcessWithTokenW(HANDLE token, DWORD logon_flags, LPCWSTR application_name, LPWSTR command_line,
        DWORD creation_flags, void *environment, LPCWSTR current_directory, STARTUPINFOW *startup_info,
        PROCESS_INFORMATION *process_information )
{
    FIXME("%p 0x%08lx %s %s 0x%08lx %p %s %p %p - semi-stub\n", token,
          logon_flags, debugstr_w(application_name), debugstr_w(command_line),
          creation_flags, environment, debugstr_w(current_directory),
          startup_info, process_information);

    /* FIXME: check if handles should be inherited */
    return CreateProcessAsUserW( token, application_name, command_line, NULL, NULL, FALSE, creation_flags,
                                 environment, current_directory, startup_info, process_information );
}

/******************************************************************************
 * GetNamedSecurityInfoA [ADVAPI32.@]
 */
DWORD WINAPI GetNamedSecurityInfoA(const char *pObjectName,
        SE_OBJECT_TYPE ObjectType, SECURITY_INFORMATION SecurityInfo,
        PSID* ppsidOwner, PSID* ppsidGroup, PACL* ppDacl, PACL* ppSacl,
        PSECURITY_DESCRIPTOR* ppSecurityDescriptor)
{
    LPWSTR wstr;
    DWORD r;

    TRACE("%s %d %ld %p %p %p %p %p\n", debugstr_a(pObjectName), ObjectType, SecurityInfo,
        ppsidOwner, ppsidGroup, ppDacl, ppSacl, ppSecurityDescriptor);

    wstr = strdupAW(pObjectName);
    r = GetNamedSecurityInfoW( wstr, ObjectType, SecurityInfo, ppsidOwner,
                           ppsidGroup, ppDacl, ppSacl, ppSecurityDescriptor );

    free( wstr );

    return r;
}

/******************************************************************************
 * GetNamedSecurityInfoW [ADVAPI32.@]
 */
DWORD WINAPI GetNamedSecurityInfoW( const WCHAR *name, SE_OBJECT_TYPE type,
    SECURITY_INFORMATION info, PSID* owner, PSID* group, PACL* dacl,
    PACL* sacl, PSECURITY_DESCRIPTOR* descriptor )
{
    DWORD access = 0;
    HANDLE handle;
    DWORD err;

    TRACE( "%s %d %ld %p %p %p %p %p\n", debugstr_w(name), type, info, owner,
           group, dacl, sacl, descriptor );

    /* A NULL descriptor is allowed if any one of the other pointers is not NULL */
    if (!name || !(owner||group||dacl||sacl||descriptor) ) return ERROR_INVALID_PARAMETER;

    /* If no descriptor, we have to check that there's a pointer for the requested information */
    if( !descriptor && (
        ((info & OWNER_SECURITY_INFORMATION) && !owner)
    ||  ((info & GROUP_SECURITY_INFORMATION) && !group)
    ||  ((info & DACL_SECURITY_INFORMATION)  && !dacl)
    ||  ((info & SACL_SECURITY_INFORMATION)  && !sacl)  ))
        return ERROR_INVALID_PARAMETER;

    if (info & (OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION))
        access |= READ_CONTROL;
    if (info & SACL_SECURITY_INFORMATION)
        access |= ACCESS_SYSTEM_SECURITY;

    switch (type)
    {
    case SE_SERVICE:
        if (!(err = get_security_service( name, access, &handle )))
        {
            err = GetSecurityInfo( handle, type, info, owner, group, dacl, sacl, descriptor );
            CloseServiceHandle( handle );
        }
        break;
    case SE_REGISTRY_KEY:
        if (!(err = get_security_regkey( name, access, &handle )))
        {
            err = GetSecurityInfo( handle, type, info, owner, group, dacl, sacl, descriptor );
            RegCloseKey( handle );
        }
        break;
    case SE_FILE_OBJECT:
        if (!(err = get_security_file( name, access, &handle )))
        {
            err = GetSecurityInfo( handle, type, info, owner, group, dacl, sacl, descriptor );
            CloseHandle( handle );
        }
        break;
    default:
        FIXME( "Object type %d is not currently supported.\n", type );
        if (owner) *owner = NULL;
        if (group) *group = NULL;
        if (dacl) *dacl = NULL;
        if (sacl) *sacl = NULL;
        if (descriptor) *descriptor = NULL;
        return ERROR_SUCCESS;
    }
    return err;
}

/******************************************************************************
 * GetNamedSecurityInfoExW [ADVAPI32.@]
 */
DWORD WINAPI GetNamedSecurityInfoExW( LPCWSTR object, SE_OBJECT_TYPE type,
    SECURITY_INFORMATION info, LPCWSTR provider, LPCWSTR property,
    PACTRL_ACCESSW* access_list, PACTRL_AUDITW* audit_list, LPWSTR* owner, LPWSTR* group )
{
    FIXME("(%s, %d, %ld, %s, %s, %p, %p, %p, %p) stub\n", debugstr_w(object), type, info,
        debugstr_w(provider), debugstr_w(property), access_list, audit_list, owner, group);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * GetNamedSecurityInfoExA [ADVAPI32.@]
 */
DWORD WINAPI GetNamedSecurityInfoExA( LPCSTR object, SE_OBJECT_TYPE type,
    SECURITY_INFORMATION info, LPCSTR provider, LPCSTR property,
    PACTRL_ACCESSA* access_list, PACTRL_AUDITA* audit_list, LPSTR* owner, LPSTR* group )
{
    FIXME("(%s, %d, %ld, %s, %s, %p, %p, %p, %p) stub\n", debugstr_a(object), type, info,
        debugstr_a(provider), debugstr_a(property), access_list, audit_list, owner, group);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DecryptFileW [ADVAPI32.@]
 */
BOOL WINAPI DecryptFileW(LPCWSTR lpFileName, DWORD dwReserved)
{
    FIXME("(%s, %08lx): stub\n", debugstr_w(lpFileName), dwReserved);
    return TRUE;
}

/******************************************************************************
 * DecryptFileA [ADVAPI32.@]
 */
BOOL WINAPI DecryptFileA(LPCSTR lpFileName, DWORD dwReserved)
{
    FIXME("(%s, %08lx): stub\n", debugstr_a(lpFileName), dwReserved);
    return TRUE;
}

/******************************************************************************
 * EncryptFileW [ADVAPI32.@]
 */
BOOL WINAPI EncryptFileW(LPCWSTR lpFileName)
{
    FIXME("(%s): stub\n", debugstr_w(lpFileName));
    return TRUE;
}

/******************************************************************************
 * EncryptFileA [ADVAPI32.@]
 */
BOOL WINAPI EncryptFileA(LPCSTR lpFileName)
{
    FIXME("(%s): stub\n", debugstr_a(lpFileName));
    return TRUE;
}

/******************************************************************************
 * FileEncryptionStatusW [ADVAPI32.@]
 */
BOOL WINAPI FileEncryptionStatusW(LPCWSTR lpFileName, LPDWORD lpStatus)
{
    FIXME("(%s %p): stub\n", debugstr_w(lpFileName), lpStatus);
    if (!lpStatus)
        return FALSE;
    *lpStatus = FILE_SYSTEM_NOT_SUPPORT;
    return TRUE;
}

/******************************************************************************
 * FileEncryptionStatusA [ADVAPI32.@]
 */
BOOL WINAPI FileEncryptionStatusA(LPCSTR lpFileName, LPDWORD lpStatus)
{
    FIXME("(%s %p): stub\n", debugstr_a(lpFileName), lpStatus);
    if (!lpStatus)
        return FALSE;
    *lpStatus = FILE_SYSTEM_NOT_SUPPORT;
    return TRUE;
}

static NTSTATUS combine_dacls(ACL *parent, ACL *child, ACL **result)
{
    NTSTATUS status;
    ACL *combined;
    int i;

    /* initialize a combined DACL containing both inherited and new ACEs */
    combined = calloc(1, child->AclSize + parent->AclSize);
    if (!combined)
        return STATUS_NO_MEMORY;

    status = RtlCreateAcl(combined, parent->AclSize+child->AclSize, ACL_REVISION);
    if (status != STATUS_SUCCESS)
    {
        free(combined);
        return status;
    }

    /* copy the new ACEs */
    for (i=0; i<child->AceCount; i++)
    {
        ACE_HEADER *ace;

        if (!GetAce(child, i, (void*)&ace))
            continue;
        if (!AddAce(combined, ACL_REVISION, MAXDWORD, ace, ace->AceSize))
            WARN("error adding new ACE\n");
    }

    /* copy the inherited ACEs */
    for (i=0; i<parent->AceCount; i++)
    {
        ACE_HEADER *ace;

        if (!GetAce(parent, i, (void*)&ace))
            continue;
        if (!(ace->AceFlags & (OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE)))
            continue;
        if ((ace->AceFlags & (OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE)) !=
                (OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE))
        {
            FIXME("unsupported flags: %x\n", ace->AceFlags);
            continue;
        }

        if (ace->AceFlags & NO_PROPAGATE_INHERIT_ACE)
            ace->AceFlags &= ~(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE|NO_PROPAGATE_INHERIT_ACE);
        ace->AceFlags &= ~INHERIT_ONLY_ACE;
        ace->AceFlags |= INHERITED_ACE;

        if (!AddAce(combined, ACL_REVISION, MAXDWORD, ace, ace->AceSize))
            WARN("error adding inherited ACE\n");
    }

    *result = combined;
    return STATUS_SUCCESS;
}

/******************************************************************************
 * SetSecurityInfo [ADVAPI32.@]
 */
DWORD WINAPI SetSecurityInfo(HANDLE handle, SE_OBJECT_TYPE ObjectType, 
                      SECURITY_INFORMATION SecurityInfo, PSID psidOwner,
                      PSID psidGroup, PACL pDacl, PACL pSacl)
{
    SECURITY_DESCRIPTOR sd;
    PACL dacl = pDacl;
    NTSTATUS status;

    if (!handle)
        return ERROR_INVALID_HANDLE;

    if (!InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION))
        return ERROR_INVALID_SECURITY_DESCR;

    if (SecurityInfo & OWNER_SECURITY_INFORMATION)
        SetSecurityDescriptorOwner(&sd, psidOwner, FALSE);
    if (SecurityInfo & GROUP_SECURITY_INFORMATION)
        SetSecurityDescriptorGroup(&sd, psidGroup, FALSE);
    if (SecurityInfo & DACL_SECURITY_INFORMATION)
    {
        if (ObjectType == SE_FILE_OBJECT && pDacl)
        {
            SECURITY_DESCRIPTOR_CONTROL control;
            PSECURITY_DESCRIPTOR psd;
            OBJECT_NAME_INFORMATION *name_info;
            DWORD size, rev;

            status = NtQuerySecurityObject(handle, SecurityInfo, NULL, 0, &size);
            if (status != STATUS_BUFFER_TOO_SMALL)
                return RtlNtStatusToDosError(status);

            psd = malloc(size);
            if (!psd)
                return ERROR_NOT_ENOUGH_MEMORY;

            status = NtQuerySecurityObject(handle, SecurityInfo, psd, size, &size);
            if (status)
            {
                free(psd);
                return RtlNtStatusToDosError(status);
            }

            status = RtlGetControlSecurityDescriptor(psd, &control, &rev);
            free(psd);
            if (status)
                return RtlNtStatusToDosError(status);
            /* TODO: copy some control flags to new sd */

            /* inherit parent directory DACL */
            if (!(control & SE_DACL_PROTECTED))
            {
                status = NtQueryObject(handle, ObjectNameInformation, NULL, 0, &size);
                if (status != STATUS_INFO_LENGTH_MISMATCH)
                    return RtlNtStatusToDosError(status);

                name_info = malloc(size);
                if (!name_info)
                    return ERROR_NOT_ENOUGH_MEMORY;

                status = NtQueryObject(handle, ObjectNameInformation, name_info, size, NULL);
                if (status)
                {
                    free(name_info);
                    return RtlNtStatusToDosError(status);
                }

                if (name_info->Name.Length && name_info->Name.Buffer[(name_info->Name.Length / 2) - 1] == '\\')
                    name_info->Name.Length -= 2;
                while (name_info->Name.Length && name_info->Name.Buffer[(name_info->Name.Length / 2) - 1] != '\\')
                    name_info->Name.Length -= 2;

                if (name_info->Name.Length)
                {
                    OBJECT_ATTRIBUTES attr;
                    IO_STATUS_BLOCK io;
                    HANDLE parent;
                    PSECURITY_DESCRIPTOR parent_sd;
                    ACL *parent_dacl;
                    DWORD err = ERROR_ACCESS_DENIED;

                    name_info->Name.Buffer[name_info->Name.Length/2] = 0;

                    attr.Length = sizeof(attr);
                    attr.RootDirectory = 0;
                    attr.Attributes = 0;
                    attr.ObjectName = &name_info->Name;
                    attr.SecurityDescriptor = NULL;
                    status = NtOpenFile(&parent, READ_CONTROL|SYNCHRONIZE, &attr, &io,
                            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                            FILE_OPEN_FOR_BACKUP_INTENT);
                    free(name_info);
                    if (!status)
                    {
                        err = GetSecurityInfo(parent, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                                NULL, NULL, &parent_dacl, NULL, &parent_sd);
                        CloseHandle(parent);
                    }

                    if (!err)
                    {
                        status = combine_dacls(parent_dacl, pDacl, &dacl);
                        LocalFree(parent_sd);
                        if (status != STATUS_SUCCESS)
                            return RtlNtStatusToDosError(status);
                    }
                }
                else
                    free(name_info);
            }
        }

        SetSecurityDescriptorDacl(&sd, TRUE, dacl, FALSE);
    }
    if (SecurityInfo & SACL_SECURITY_INFORMATION)
        SetSecurityDescriptorSacl(&sd, TRUE, pSacl, FALSE);

    switch (ObjectType)
    {
    case SE_FILE_OBJECT:
    case SE_KERNEL_OBJECT:
    case SE_WMIGUID_OBJECT:
    case SE_REGISTRY_KEY:
        status = NtSetSecurityObject(handle, SecurityInfo, &sd);
        break;

    default:
        FIXME("unimplemented type %u, returning success\n", ObjectType);
        status = STATUS_SUCCESS;
        break;

    }
    if (dacl != pDacl)
        free(dacl);
    return RtlNtStatusToDosError(status);
}

/******************************************************************************
 * SaferCreateLevel   [ADVAPI32.@]
 */
BOOL WINAPI SaferCreateLevel(DWORD ScopeId, DWORD LevelId, DWORD OpenFlags,
                             SAFER_LEVEL_HANDLE* LevelHandle, LPVOID lpReserved)
{
    FIXME("(%lu, %lx, %lu, %p, %p) stub\n", ScopeId, LevelId, OpenFlags, LevelHandle, lpReserved);

    *LevelHandle = (SAFER_LEVEL_HANDLE)0xdeadbeef;
    return TRUE;
}

/******************************************************************************
 * SaferComputeTokenFromLevel   [ADVAPI32.@]
 */
BOOL WINAPI SaferComputeTokenFromLevel(SAFER_LEVEL_HANDLE handle, HANDLE token, PHANDLE access_token,
                                       DWORD flags, LPVOID reserved)
{
    FIXME("(%p, %p, %p, %lx, %p) stub\n", handle, token, access_token, flags, reserved);

    *access_token = (flags & SAFER_TOKEN_NULL_IF_EQUAL) ? NULL : (HANDLE)0xdeadbeef;
    return TRUE;
}

/******************************************************************************
 * SaferCloseLevel   [ADVAPI32.@]
 */
BOOL WINAPI SaferCloseLevel(SAFER_LEVEL_HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    return TRUE;
}

/******************************************************************************
 * TreeSetNamedSecurityInfoW   [ADVAPI32.@]
 */
DWORD WINAPI TreeSetNamedSecurityInfoW(WCHAR *name, SE_OBJECT_TYPE type, SECURITY_INFORMATION info,
                                       SID *owner, SID *group, ACL *dacl, ACL *sacl, DWORD action,
                                       FN_PROGRESS progress, PROG_INVOKE_SETTING pis, void *args)
{
    FIXME("(%s, %d, %lu, %p, %p, %p, %p, %lu, %p, %d, %p) stub\n",
          debugstr_w(name), type, info, owner, group, dacl, sacl, action, progress, pis, args);

    return ERROR_SUCCESS;
}

/******************************************************************************
 * TreeResetNamedSecurityInfoW   [ADVAPI32.@]
 */
DWORD WINAPI TreeResetNamedSecurityInfoW( LPWSTR pObjectName,
                SE_OBJECT_TYPE ObjectType, SECURITY_INFORMATION SecurityInfo,
                PSID pOwner, PSID pGroup, PACL pDacl, PACL pSacl,
                BOOL KeepExplicit, FN_PROGRESS fnProgress,
                PROG_INVOKE_SETTING ProgressInvokeSetting, PVOID Args)
{
    FIXME("(%s, %i, %li, %p, %p, %p, %p, %i, %p, %i, %p) stub\n",
        debugstr_w(pObjectName), ObjectType, SecurityInfo, pOwner, pGroup,
        pDacl, pSacl, KeepExplicit, fnProgress, ProgressInvokeSetting, Args);

    return ERROR_SUCCESS;
}

/******************************************************************************
 * SaferGetPolicyInformation   [ADVAPI32.@]
 */
BOOL WINAPI SaferGetPolicyInformation(DWORD scope, SAFER_POLICY_INFO_CLASS class, DWORD size,
                                      PVOID buffer, PDWORD required, LPVOID lpReserved)
{
    FIXME("(%lu %u %lu %p %p %p) stub\n", scope, class, size, buffer, required, lpReserved);
    return FALSE;
}

/******************************************************************************
 * SaferIdentifyLevel   [ADVAPI32.@]
 */
BOOL WINAPI SaferIdentifyLevel(DWORD count, SAFER_CODE_PROPERTIES *properties, SAFER_LEVEL_HANDLE *handle,
                               void *reserved)
{
    FIXME("(%lu %p %p %p) stub\n", count, properties, handle, reserved);
    *handle = (SAFER_LEVEL_HANDLE)0xdeadbeef;
    return TRUE;
}

/******************************************************************************
 * IdentifyCodeAuthzLevelW   [ADVAPI32.@]
 */
BOOL WINAPI IdentifyCodeAuthzLevelW(DWORD count, SAFER_CODE_PROPERTIES *properties, SAFER_LEVEL_HANDLE *handle,
                                    void *reserved, void *extra)
{
    return SaferIdentifyLevel(count, properties, handle, reserved);
}

/******************************************************************************
 * SaferSetLevelInformation   [ADVAPI32.@]
 */
BOOL WINAPI SaferSetLevelInformation(SAFER_LEVEL_HANDLE handle, SAFER_OBJECT_INFO_CLASS infotype,
                                     LPVOID buffer, DWORD size)
{
    FIXME("(%p %u %p %lu) stub\n", handle, infotype, buffer, size);
    return FALSE;
}

/******************************************************************************
 * SaferiIsExecutableFileType   [ADVAPI32.@]
 */
BOOL WINAPI SaferiIsExecutableFileType(const WCHAR *path, BOOLEAN shell_execute)
{
    FIXME("(%s, %u) stub\n", debugstr_w(path), shell_execute);
    return FALSE;
}

/******************************************************************************
 * LookupSecurityDescriptorPartsA   [ADVAPI32.@]
 */
DWORD WINAPI LookupSecurityDescriptorPartsA(TRUSTEEA *owner, TRUSTEEA *group, ULONG *access_count,
                                            EXPLICIT_ACCESSA *access_list, ULONG *audit_count,
                                            EXPLICIT_ACCESSA *audit_list, SECURITY_DESCRIPTOR *descriptor)
{
    FIXME("(%p %p %p %p %p %p %p) stub\n", owner, group, access_count,
          access_list, audit_count, audit_list, descriptor);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * LookupSecurityDescriptorPartsW   [ADVAPI32.@]
 */
DWORD WINAPI LookupSecurityDescriptorPartsW(TRUSTEEW *owner, TRUSTEEW *group, ULONG *access_count,
                                            EXPLICIT_ACCESSW *access_list, ULONG *audit_count,
                                            EXPLICIT_ACCESSW *audit_list, SECURITY_DESCRIPTOR *descriptor)
{
    FIXME("(%p %p %p %p %p %p %p) stub\n", owner, group, access_count,
          access_list, audit_count, audit_list, descriptor);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * AddConditionalAce [ADVAPI32.@]
 */
BOOL WINAPI AddConditionalAce(PACL acl, DWORD ace_revision, DWORD ace_flags, UCHAR ace_type,
                               DWORD access_mask, PSID sid, PWCHAR condition, DWORD *length)
{
    FIXME("(%p %lx %lx %x %lx %p %s %p) stub\n", acl, ace_revision, ace_flags, ace_type,
           access_mask, sid, debugstr_w(condition), length);
    return FALSE;
}

DWORD WINAPI GetSecurityDescriptorRMControl(PSECURITY_DESCRIPTOR sd, PUCHAR rm_control)
{
    SECURITY_DESCRIPTOR *psd = sd;

    TRACE("(%p, %p)\n", sd, rm_control);
    if (!psd || !rm_control) return ERROR_INVALID_PARAMETER;
    if (!(psd->Control & SE_RM_CONTROL_VALID)) return ERROR_INVALID_DATA;
    *rm_control = psd->Sbz1;
    return ERROR_SUCCESS;
}

DWORD WINAPI SetSecurityDescriptorRMControl(PSECURITY_DESCRIPTOR sd, PUCHAR rm_control)
{
    SECURITY_DESCRIPTOR *psd = sd;

    TRACE("(%p, %p)\n", sd, rm_control);
    if (!psd) return ERROR_INVALID_PARAMETER;
    if (rm_control)
    {
        psd->Control |= SE_RM_CONTROL_VALID;
        psd->Sbz1 = *rm_control;
    }
    else
    {
        psd->Control &= ~SE_RM_CONTROL_VALID;
        psd->Sbz1 = 0;
    }
    return ERROR_SUCCESS;
}

#ifndef ATTRIBUTE_SECURITY_INFORMATION
#define ATTRIBUTE_SECURITY_INFORMATION 0x00000020
#endif
#ifndef SCOPE_SECURITY_INFORMATION
#define SCOPE_SECURITY_INFORMATION 0x00000040
#endif
#ifndef BACKUP_SECURITY_INFORMATION
#define BACKUP_SECURITY_INFORMATION 0x00010000
#endif

void WINAPI QuerySecurityAccessMask(SECURITY_INFORMATION sec_info, LPDWORD desired_access)
{
    DWORD mask = 0;

    TRACE("(%#lx, %p)\n", sec_info, desired_access);
    if (!desired_access) return;
    if (sec_info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION |
                    DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION |
                    ATTRIBUTE_SECURITY_INFORMATION | SCOPE_SECURITY_INFORMATION))
        mask |= READ_CONTROL;
    if (sec_info & SACL_SECURITY_INFORMATION)
        mask |= ACCESS_SYSTEM_SECURITY;
    if (sec_info & BACKUP_SECURITY_INFORMATION)
        mask |= READ_CONTROL | ACCESS_SYSTEM_SECURITY;
    *desired_access = mask;
}

void WINAPI SetSecurityAccessMask(SECURITY_INFORMATION sec_info, LPDWORD desired_access)
{
    DWORD mask = 0;

    TRACE("(%#lx, %p)\n", sec_info, desired_access);
    if (!desired_access) return;
    if (sec_info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION))
        mask |= WRITE_OWNER;
    if (sec_info & (DACL_SECURITY_INFORMATION | ATTRIBUTE_SECURITY_INFORMATION))
        mask |= WRITE_DAC;
    if (sec_info & (SACL_SECURITY_INFORMATION | SCOPE_SECURITY_INFORMATION))
        mask |= ACCESS_SYSTEM_SECURITY;
    if (sec_info & BACKUP_SECURITY_INFORMATION)
        mask |= WRITE_OWNER | WRITE_DAC | ACCESS_SYSTEM_SECURITY;
    *desired_access = mask;
}

BOOL WINAPI IsValidRelativeSecurityDescriptor(PSECURITY_DESCRIPTOR sd, ULONG sd_len, SECURITY_INFORMATION required_info)
{
    SECURITY_DESCRIPTOR_RELATIVE *rsd = sd;

    TRACE("(%p, %lu, %#lx)\n", sd, sd_len, required_info);
    if (!rsd || sd_len < sizeof(*rsd))
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }
    if (rsd->Revision != SECURITY_DESCRIPTOR_REVISION || !(rsd->Control & SE_SELF_RELATIVE))
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }
    if ((required_info & OWNER_SECURITY_INFORMATION) && !rsd->Owner)
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }
    if ((required_info & GROUP_SECURITY_INFORMATION) && !rsd->Group)
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }
    if ((rsd->Owner && rsd->Owner >= sd_len) || (rsd->Group && rsd->Group >= sd_len) ||
        (rsd->Dacl && rsd->Dacl >= sd_len) || (rsd->Sacl && rsd->Sacl >= sd_len))
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI MakeAbsoluteSD2(PSECURITY_DESCRIPTOR sd, LPDWORD buf_size)
{
    FIXME("(%p, %p): stub\n", sd, buf_size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI IsTokenUntrusted(HANDLE token)
{
    TRACE("(%p)\n", token);
    return FALSE;
}

BOOL WINAPI IsProcessRestricted(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI LogonUserExA(LPCSTR user, LPCSTR domain, LPCSTR password, DWORD logon_type,
                         DWORD logon_provider, PHANDLE token, PSID *logon_sid,
                         PVOID *profile_buf, LPDWORD profile_len, PQUOTA_LIMITS quota)
{
    TRACE("(%s, %s, %lu, %lu)\n", debugstr_a(user), debugstr_a(domain), logon_type, logon_provider);
    if (logon_sid) *logon_sid = NULL;
    if (profile_buf) *profile_buf = NULL;
    if (profile_len) *profile_len = 0;
    return LogonUserA(user, domain, password, logon_type, logon_provider, token);
}

BOOL WINAPI LogonUserExW(LPCWSTR user, LPCWSTR domain, LPCWSTR password, DWORD logon_type,
                         DWORD logon_provider, PHANDLE token, PSID *logon_sid,
                         PVOID *profile_buf, LPDWORD profile_len, PQUOTA_LIMITS quota)
{
    TRACE("(%s, %s, %lu, %lu)\n", debugstr_w(user), debugstr_w(domain), logon_type, logon_provider);
    if (logon_sid) *logon_sid = NULL;
    if (profile_buf) *profile_buf = NULL;
    if (profile_len) *profile_len = 0;
    return LogonUserW(user, domain, password, logon_type, logon_provider, token);
}

/* SAFER missing APIs */
BOOL WINAPI SaferGetLevelInformation(SAFER_LEVEL_HANDLE level, SAFER_OBJECT_INFO_CLASS info_type,
                                     LPVOID query_buf, DWORD in_size, LPDWORD out_size)
{
    FIXME("(%p, %u, %p, %lu, %p): stub\n", level, info_type, query_buf, in_size, out_size);
    if (out_size) *out_size = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SaferSetPolicyInformation(DWORD scope, SAFER_POLICY_INFO_CLASS info_class,
                                      DWORD info_size, PVOID info_buf, LPVOID reserved)
{
    FIXME("(%lu, %u, %lu, %p, %p): stub\n", scope, info_class, info_size, info_buf, reserved);
    return TRUE;
}

BOOL WINAPI SaferRecordEventLogEntry(SAFER_LEVEL_HANDLE level, LPCWSTR target_path, LPVOID reserved)
{
    FIXME("(%p, %s, %p): stub\n", level, debugstr_w(target_path), reserved);
    return TRUE;
}

BOOL WINAPI SaferiCompareTokenLevels(HANDLE token1, HANDLE token2, PDWORD result)
{
    FIXME("(%p, %p, %p): stub\n", token1, token2, result);
    if (result) *result = 0;
    return TRUE;
}

BOOL WINAPI SaferiIsDllAllowed(HANDLE file_handle, PUNICODE_STRING file_name)
{
    TRACE("(%p, %p)\n", file_handle, file_name);
    return TRUE;
}

BOOL WINAPI SaferiChangeRegistryScope(HKEY root, DWORD flags)
{
    FIXME("(%p, %#lx): stub\n", root, flags);
    return TRUE;
}

BOOL WINAPI SaferiPopulateDefaultsInRegistry(HKEY key, DWORD flags)
{
    FIXME("(%p, %#lx): stub\n", key, flags);
    return TRUE;
}

BOOL WINAPI SaferiSearchMatchingHashRules(ALG_ID hash_alg, PBYTE hash, DWORD hash_size,
                                          DWORD orig_size, PDWORD level_id, PDWORD ui_flags)
{
    FIXME("(%#x, %p, %lu, %lu, %p, %p): stub\n", hash_alg, hash, hash_size, orig_size, level_id, ui_flags);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

/* Multiple trustee / ACL / Inheritance helpers */
void WINAPI BuildImpersonateTrusteeA(PTRUSTEE_A trustee, PTRUSTEE_A impersonate)
{
    if (!trustee) return;
    trustee->pMultipleTrustee = impersonate;
    trustee->MultipleTrusteeOperation = TRUSTEE_IS_IMPERSONATE;
}

void WINAPI BuildImpersonateTrusteeW(PTRUSTEE_W trustee, PTRUSTEE_W impersonate)
{
    if (!trustee) return;
    trustee->pMultipleTrustee = impersonate;
    trustee->MultipleTrusteeOperation = TRUSTEE_IS_IMPERSONATE;
}

void WINAPI BuildImpersonateExplicitAccessWithNameA(PEXPLICIT_ACCESS_A ea, LPSTR trustee_name,
                                                    PTRUSTEE_A impersonate, DWORD permissions,
                                                    ACCESS_MODE mode, DWORD inheritance)
{
    BuildExplicitAccessWithNameA(ea, trustee_name, permissions, mode, inheritance);
    if (ea) BuildImpersonateTrusteeA(&ea->Trustee, impersonate);
}

void WINAPI BuildImpersonateExplicitAccessWithNameW(PEXPLICIT_ACCESS_W ea, LPWSTR trustee_name,
                                                    PTRUSTEE_W impersonate, DWORD permissions,
                                                    ACCESS_MODE mode, DWORD inheritance)
{
    BuildExplicitAccessWithNameW(ea, trustee_name, permissions, mode, inheritance);
    if (ea) BuildImpersonateTrusteeW(&ea->Trustee, impersonate);
}

PTRUSTEE_A WINAPI GetMultipleTrusteeA(PTRUSTEE_A trustee)
{
    return trustee ? trustee->pMultipleTrustee : NULL;
}

PTRUSTEE_W WINAPI GetMultipleTrusteeW(PTRUSTEE_W trustee)
{
    return trustee ? trustee->pMultipleTrustee : NULL;
}

MULTIPLE_TRUSTEE_OPERATION WINAPI GetMultipleTrusteeOperationA(PTRUSTEE_A trustee)
{
    return trustee ? trustee->MultipleTrusteeOperation : NO_MULTIPLE_TRUSTEE;
}

MULTIPLE_TRUSTEE_OPERATION WINAPI GetMultipleTrusteeOperationW(PTRUSTEE_W trustee)
{
    return trustee ? trustee->MultipleTrusteeOperation : NO_MULTIPLE_TRUSTEE;
}

DWORD WINAPI FreeInheritedFromArray(PINHERITED_FROMW inherit_array, USHORT ace_cnt, void *fn_array)
{
    USHORT i;
    if (inherit_array)
    {
        for (i = 0; i < ace_cnt; i++)
            LocalFree(inherit_array[i].AncestorName);
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI GetInheritanceSourceW(LPWSTR obj_name, SE_OBJECT_TYPE obj_type, SECURITY_INFORMATION sec_info,
                                   BOOL container, GUID **obj_types, DWORD guid_count, PACL acl,
                                   void *fn_array, PGENERIC_MAPPING generic_map, PINHERITED_FROMW inherit_array)
{
    FIXME("(%s, %d, %#lx): stub\n", debugstr_w(obj_name), obj_type, sec_info);
    if (acl && inherit_array) memset(inherit_array, 0, acl->AceCount * sizeof(*inherit_array));
    return ERROR_SUCCESS;
}

DWORD WINAPI GetInheritanceSourceA(LPSTR obj_name, SE_OBJECT_TYPE obj_type, SECURITY_INFORMATION sec_info,
                                   BOOL container, GUID **obj_types, DWORD guid_count, PACL acl,
                                   void *fn_array, PGENERIC_MAPPING generic_map, PINHERITED_FROMA inherit_array)
{
    FIXME("(%s, %d, %#lx): stub\n", debugstr_a(obj_name), obj_type, sec_info);
    if (acl && inherit_array) memset(inherit_array, 0, acl->AceCount * sizeof(*inherit_array));
    return ERROR_SUCCESS;
}

DWORD WINAPI TreeResetNamedSecurityInfoA(LPSTR obj_name, SE_OBJECT_TYPE obj_type, SECURITY_INFORMATION sec_info,
                                         PSID owner, PSID group, PACL dacl, PACL sacl, BOOL keep_explicit,
                                         FN_PROGRESS fn_progress, PROG_INVOKE_SETTING invoke_setting, PVOID args)
{
    FIXME("(%s, %d, %#lx): stub\n", debugstr_a(obj_name), obj_type, sec_info);
    return SetNamedSecurityInfoA(obj_name, obj_type, sec_info, owner, group, dacl, sacl);
}

DWORD WINAPI TreeSetNamedSecurityInfoA(LPSTR obj_name, SE_OBJECT_TYPE obj_type, SECURITY_INFORMATION sec_info,
                                       PSID owner, PSID group, PACL dacl, PACL sacl, DWORD action,
                                       FN_PROGRESS fn_progress, PROG_INVOKE_SETTING invoke_setting, PVOID args)
{
    FIXME("(%s, %d, %#lx, %#lx): stub\n", debugstr_a(obj_name), obj_type, sec_info, action);
    return SetNamedSecurityInfoA(obj_name, obj_type, sec_info, owner, group, dacl, sacl);
}

/* EFS APIs */
BOOL WINAPI EncryptionDisable(LPCWSTR dir_path, BOOL disable)
{
    FIXME("(%s, %d): stub\n", debugstr_w(dir_path), disable);
    return TRUE;
}

DWORD WINAPI AddUsersToEncryptedFile(LPCWSTR file_name, void *users)
{
    FIXME("(%s, %p): stub\n", debugstr_w(file_name), users);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI AddUsersToEncryptedFileEx(LPCWSTR file_name, void *users, DWORD flags, void *reserved)
{
    FIXME("(%s, %p, %#lx, %p): stub\n", debugstr_w(file_name), users, flags, reserved);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RemoveUsersFromEncryptedFile(LPCWSTR file_name, void *hashes)
{
    FIXME("(%s, %p): stub\n", debugstr_w(file_name), hashes);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI QueryUsersOnEncryptedFile(LPCWSTR file_name, void **users)
{
    FIXME("(%s, %p): stub\n", debugstr_w(file_name), users);
    if (users) *users = NULL;
    return ERROR_FILE_READ_ONLY;
}

DWORD WINAPI QueryRecoveryAgentsOnEncryptedFile(LPCWSTR file_name, void **agents)
{
    FIXME("(%s, %p): stub\n", debugstr_w(file_name), agents);
    if (agents) *agents = NULL;
    return ERROR_FILE_READ_ONLY;
}

void WINAPI FreeEncryptionCertificateHashList(void *users)
{
    LocalFree(users);
}

DWORD WINAPI SetUserFileEncryptionKey(void *cert)
{
    FIXME("(%p): stub\n", cert);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SetUserFileEncryptionKeyEx(void *cert, DWORD cap_id, DWORD flags, void *reserved)
{
    FIXME("(%p, %lu, %#lx, %p): stub\n", cert, cap_id, flags, reserved);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DuplicateEncryptionInfoFile(LPCWSTR src, LPCWSTR dst, DWORD creation_disp, DWORD attrs, const SECURITY_ATTRIBUTES *sa)
{
    FIXME("(%s, %s): stub\n", debugstr_w(src), debugstr_w(dst));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EncryptedFileKeyInfo(LPCWSTR file_name, DWORD info_class, void **key_info)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(file_name), info_class, key_info);
    if (key_info) *key_info = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI FreeEncryptedFileKeyInfo(void *key_info)
{
    LocalFree(key_info);
}

DWORD WINAPI GetEncryptedFileMetadata(LPCWSTR file_name, PDWORD len, PBYTE *metadata)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(file_name), len, metadata);
    if (len) *len = 0;
    if (metadata) *metadata = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SetEncryptedFileMetadata(LPCWSTR file_name, PBYTE old_meta, PBYTE new_meta, void *owner_hash, DWORD op, void *certs)
{
    FIXME("(%s): stub\n", debugstr_w(file_name));
    return ERROR_NOT_SUPPORTED;
}

void WINAPI FreeEncryptedFileMetadata(PBYTE metadata)
{
    LocalFree(metadata);
}

DWORD WINAPI FlushEfsCache(LPCWSTR volume)
{
    FIXME("(%s): stub\n", debugstr_w(volume));
    return ERROR_SUCCESS;
}

DWORD WINAPI UsePinForEncryptedFilesA(HANDLE a1, DWORD a2, void *a3)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI UsePinForEncryptedFilesW(HANDLE a1, DWORD a2, void *a3)
{
    return ERROR_NOT_SUPPORTED;
}

/* Audit A-variant & additional helpers */
BOOL WINAPI AuditLookupCategoryNameA(const GUID *cat, LPSTR *name)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(cat), name);
    if (name) *name = NULL;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AuditLookupSubCategoryNameA(const GUID *subcat, LPSTR *name)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(subcat), name);
    if (name) *name = NULL;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AuditQueryGlobalSaclA(LPCSTR obj_type, PACL *acl)
{
    if (!obj_type || !acl) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *acl = NULL;
    return TRUE;
}

BOOL WINAPI AuditSetGlobalSaclA(LPCSTR obj_type, PACL acl)
{
    if (!obj_type) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI AuditComputeEffectivePolicyByToken(HANDLE token, const GUID *subcats, ULONG count, void **policy)
{
    if (policy) *policy = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI AuditLookupCategoryGuidFromCategoryId(DWORD id, GUID *guid)
{
    if (!guid) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AuditLookupCategoryIdFromCategoryGuid(const GUID *guid, DWORD *id)
{
    if (!guid || !id) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

/* Remaining AccessCheck / AuditAlarm / SDDL / SiteSid / Misc security APIs */
BOOL WINAPI AccessCheckByTypeAndAuditAlarmA(
    LPCSTR subsys, LPVOID handle_id, LPCSTR obj_type, LPCSTR obj_name, PSECURITY_DESCRIPTOR sd,
    PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type, DWORD flags,
    POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access, LPBOOL access_status, LPBOOL generate_on_close)
{
    if (granted_access) *granted_access = desired_access;
    if (access_status) *access_status = TRUE;
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeAndAuditAlarmW(
    LPCWSTR subsys, LPVOID handle_id, LPCWSTR obj_type, LPCWSTR obj_name, PSECURITY_DESCRIPTOR sd,
    PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type, DWORD flags,
    POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access, LPBOOL access_status, LPBOOL generate_on_close)
{
    if (granted_access) *granted_access = desired_access;
    if (access_status) *access_status = TRUE;
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeResultList(
    PSECURITY_DESCRIPTOR sd, PSID principal_sid, HANDLE token, DWORD desired_access,
    POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, PPRIVILEGE_SET priv_set,
    LPDWORD priv_len, LPDWORD granted_access_list, LPDWORD access_status_list)
{
    DWORD i;
    for (i = 0; i < list_len; i++)
    {
        if (granted_access_list) granted_access_list[i] = desired_access;
        if (access_status_list) access_status_list[i] = ERROR_SUCCESS;
    }
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeResultListAndAuditAlarmA(
    LPCSTR subsys, LPVOID handle_id, LPCSTR obj_type, LPCSTR obj_name, PSECURITY_DESCRIPTOR sd,
    PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type, DWORD flags,
    POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access_list, LPDWORD access_status_list, LPBOOL generate_on_close)
{
    DWORD i;
    for (i = 0; i < list_len; i++)
    {
        if (granted_access_list) granted_access_list[i] = desired_access;
        if (access_status_list) access_status_list[i] = ERROR_SUCCESS;
    }
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeResultListAndAuditAlarmW(
    LPCWSTR subsys, LPVOID handle_id, LPCWSTR obj_type, LPCWSTR obj_name, PSECURITY_DESCRIPTOR sd,
    PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type, DWORD flags,
    POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access_list, LPDWORD access_status_list, LPBOOL generate_on_close)
{
    DWORD i;
    for (i = 0; i < list_len; i++)
    {
        if (granted_access_list) granted_access_list[i] = desired_access;
        if (access_status_list) access_status_list[i] = ERROR_SUCCESS;
    }
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeResultListAndAuditAlarmByHandleA(
    LPCSTR subsys, LPVOID handle_id, HANDLE client_token, LPCSTR obj_type, LPCSTR obj_name,
    PSECURITY_DESCRIPTOR sd, PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type,
    DWORD flags, POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access_list, LPDWORD access_status_list, LPBOOL generate_on_close)
{
    DWORD i;
    for (i = 0; i < list_len; i++)
    {
        if (granted_access_list) granted_access_list[i] = desired_access;
        if (access_status_list) access_status_list[i] = ERROR_SUCCESS;
    }
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI AccessCheckByTypeResultListAndAuditAlarmByHandleW(
    LPCWSTR subsys, LPVOID handle_id, HANDLE client_token, LPCWSTR obj_type, LPCWSTR obj_name,
    PSECURITY_DESCRIPTOR sd, PSID principal_sid, DWORD desired_access, AUDIT_EVENT_TYPE audit_type,
    DWORD flags, POBJECT_TYPE_LIST obj_list, DWORD list_len, PGENERIC_MAPPING map, BOOL creation,
    LPDWORD granted_access_list, LPDWORD access_status_list, LPBOOL generate_on_close)
{
    DWORD i;
    for (i = 0; i < list_len; i++)
    {
        if (granted_access_list) granted_access_list[i] = desired_access;
        if (access_status_list) access_status_list[i] = ERROR_SUCCESS;
    }
    if (generate_on_close) *generate_on_close = FALSE;
    return TRUE;
}

BOOL WINAPI ObjectDeleteAuditAlarmA(LPCSTR subsys, LPVOID handle_id, BOOL generate_on_close)
{
    return TRUE;
}

BOOL WINAPI ConvertSDToStringSDDomainW(PSID domain_sid, PSID root_sid, PSECURITY_DESCRIPTOR sd,
                                       DWORD rev, SECURITY_INFORMATION info, LPWSTR *str_sd, PULONG len)
{
    return ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, rev, info, str_sd, len);
}

BOOL WINAPI ConvertSDToStringSDRootDomainA(PSID root_sid, PSECURITY_DESCRIPTOR sd, DWORD rev,
                                           SECURITY_INFORMATION info, LPSTR *str_sd, PULONG len)
{
    return ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, rev, info, str_sd, len);
}

BOOL WINAPI ConvertStringSDToSDRootDomainA(PSID root_sid, LPCSTR str_sd, DWORD rev,
                                           PSECURITY_DESCRIPTOR *sd, PULONG len)
{
    return ConvertStringSecurityDescriptorToSecurityDescriptorA(str_sd, rev, sd, len);
}

DWORD WINAPI ConvertAccessToSecurityDescriptorA(void *a1, void *a2, LPSTR a3, LPSTR a4, PSECURITY_DESCRIPTOR *sd)
{
    if (sd) *sd = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI ConvertAccessToSecurityDescriptorW(void *a1, void *a2, LPWSTR a3, LPWSTR a4, PSECURITY_DESCRIPTOR *sd)
{
    if (sd) *sd = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI ConvertSecurityDescriptorToAccessA(HANDLE a1, SE_OBJECT_TYPE a2, PSECURITY_DESCRIPTOR a3, void *a4, void *a5, LPSTR *a6, LPSTR *a7)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI ConvertSecurityDescriptorToAccessW(HANDLE a1, SE_OBJECT_TYPE a2, PSECURITY_DESCRIPTOR a3, void *a4, void *a5, LPWSTR *a6, LPWSTR *a7)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI ConvertSecurityDescriptorToAccessNamedA(LPSTR a1, SE_OBJECT_TYPE a2, PSECURITY_DESCRIPTOR a3, void *a4, void *a5, LPSTR *a6, LPSTR *a7)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI ConvertSecurityDescriptorToAccessNamedW(LPWSTR a1, SE_OBJECT_TYPE a2, PSECURITY_DESCRIPTOR a3, void *a4, void *a5, LPWSTR *a6, LPWSTR *a7)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetAccessPermissionsForObjectA(LPSTR a1, SE_OBJECT_TYPE a2, LPSTR a3, LPSTR a4, PULONG a5, void **a6, PULONG a7, void **a8, void **a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetAccessPermissionsForObjectW(LPWSTR a1, SE_OBJECT_TYPE a2, LPWSTR a3, LPWSTR a4, PULONG a5, void **a6, PULONG a7, void **a8, void **a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetEntriesInAccessListA(ULONG a1, void *a2, ACCESS_MODE a3, LPSTR a4, void *a5, void **a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetEntriesInAccessListW(ULONG a1, void *a2, ACCESS_MODE a3, LPWSTR a4, void *a5, void **a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetEntriesInAuditListA(ULONG a1, void *a2, ACCESS_MODE a3, LPSTR a4, void *a5, void **a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetEntriesInAuditListW(ULONG a1, void *a2, ACCESS_MODE a3, LPWSTR a4, void *a5, void **a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetNamedSecurityInfoExA(LPSTR a1, SE_OBJECT_TYPE a2, SECURITY_INFORMATION a3, LPSTR a4, void *a5, void *a6, LPSTR a7, LPSTR a8, void *a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetNamedSecurityInfoExW(LPWSTR a1, SE_OBJECT_TYPE a2, SECURITY_INFORMATION a3, LPWSTR a4, void *a5, void *a6, LPWSTR a7, LPWSTR a8, void *a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetSecurityInfoExA(HANDLE a1, SE_OBJECT_TYPE a2, SECURITY_INFORMATION a3, LPSTR a4, void *a5, void *a6, LPSTR a7, LPSTR a8, void *a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetSecurityInfoExW(HANDLE a1, SE_OBJECT_TYPE a2, SECURITY_INFORMATION a3, LPWSTR a4, void *a5, void *a6, LPWSTR a7, LPWSTR a8, void *a9)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI TrusteeAccessToObjectA(LPSTR a1, SE_OBJECT_TYPE a2, LPSTR a3, ULONG a4, void *a5, void *a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI TrusteeAccessToObjectW(LPWSTR a1, SE_OBJECT_TYPE a2, LPWSTR a3, ULONG a4, void *a5, void *a6)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetOverlappedAccessResults(void *a1, BOOL a2, DWORD *a3, DWORD *a4)
{
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI CancelOverlappedAccess(void *a1)
{
    return ERROR_SUCCESS;
}

BOOL WINAPI GetStringConditionFromBinary(PBYTE a1, DWORD a2, DWORD a3, LPWSTR *a4)
{
    if (a4) *a4 = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

NTSTATUS WINAPI GetSiteSidFromToken(HANDLE token, PSID *sid)
{
    if (sid) *sid = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI GetMangledSiteSid(PSID sid, ULONG count, GUID *out)
{
    return STATUS_NOT_SUPPORTED;
}
