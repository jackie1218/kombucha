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
#include "winternl.h"
#include "winioctl.h"
#include "ddk/ntddk.h"

#include "kernelbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(security);


/******************************************************************************
 * SID functions
 ******************************************************************************/

typedef struct _MAX_SID
{
    /* same fields as struct _SID */
    BYTE Revision;
    BYTE SubAuthorityCount;
    SID_IDENTIFIER_AUTHORITY IdentifierAuthority;
    DWORD SubAuthority[SID_MAX_SUB_AUTHORITIES];
} MAX_SID;

typedef struct WELLKNOWNSID
{
    WELL_KNOWN_SID_TYPE Type;
    MAX_SID Sid;
} WELLKNOWNSID;

static const WELLKNOWNSID WellKnownSids[] =
{
    { WinNullSid, { SID_REVISION, 1, { SECURITY_NULL_SID_AUTHORITY }, { SECURITY_NULL_RID } } },
    { WinWorldSid, { SID_REVISION, 1, { SECURITY_WORLD_SID_AUTHORITY }, { SECURITY_WORLD_RID } } },
    { WinLocalSid, { SID_REVISION, 1, { SECURITY_LOCAL_SID_AUTHORITY }, { SECURITY_LOCAL_RID } } },
    { WinCreatorOwnerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_RID } } },
    { WinCreatorGroupSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_GROUP_RID } } },
    { WinCreatorOwnerRightsSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_RIGHTS_RID } } },
    { WinCreatorOwnerServerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_SERVER_RID } } },
    { WinCreatorGroupServerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_GROUP_SERVER_RID } } },
    { WinNtAuthoritySid, { SID_REVISION, 0, { SECURITY_NT_AUTHORITY }, { SECURITY_NULL_RID } } },
    { WinDialupSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_DIALUP_RID } } },
    { WinNetworkSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_NETWORK_RID } } },
    { WinBatchSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_BATCH_RID } } },
    { WinInteractiveSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_INTERACTIVE_RID } } },
    { WinServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_SERVICE_RID } } },
    { WinAnonymousSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_ANONYMOUS_LOGON_RID } } },
    { WinProxySid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_PROXY_RID } } },
    { WinEnterpriseControllersSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_ENTERPRISE_CONTROLLERS_RID } } },
    { WinSelfSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_PRINCIPAL_SELF_RID } } },
    { WinAuthenticatedUserSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_AUTHENTICATED_USER_RID } } },
    { WinRestrictedCodeSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_RESTRICTED_CODE_RID } } },
    { WinTerminalServerSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_TERMINAL_SERVER_RID } } },
    { WinRemoteLogonIdSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_REMOTE_LOGON_RID } } },
    { WinLogonIdsSid, { SID_REVISION, SECURITY_LOGON_IDS_RID_COUNT, { SECURITY_NT_AUTHORITY }, { SECURITY_LOGON_IDS_RID } } },
    { WinLocalSystemSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_LOCAL_SYSTEM_RID } } },
    { WinLocalServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_LOCAL_SERVICE_RID } } },
    { WinNetworkServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_NETWORK_SERVICE_RID } } },
    { WinBuiltinDomainSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID } } },
    { WinBuiltinAdministratorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS } } },
    { WinBuiltinUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_USERS } } },
    { WinBuiltinGuestsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_GUESTS } } },
    { WinBuiltinPowerUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_POWER_USERS } } },
    { WinBuiltinAccountOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ACCOUNT_OPS } } },
    { WinBuiltinSystemOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_SYSTEM_OPS } } },
    { WinBuiltinPrintOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PRINT_OPS } } },
    { WinBuiltinBackupOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_BACKUP_OPS } } },
    { WinBuiltinReplicatorSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REPLICATOR } } },
    { WinBuiltinPreWindows2000CompatibleAccessSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PREW2KCOMPACCESS } } },
    { WinBuiltinRemoteDesktopUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REMOTE_DESKTOP_USERS } } },
    { WinBuiltinNetworkConfigurationOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_NETWORK_CONFIGURATION_OPS } } },
    { WinNTLMAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_NTLM_RID } } },
    { WinDigestAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_DIGEST_RID } } },
    { WinSChannelAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_SCHANNEL_RID } } },
    { WinThisOrganizationSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_THIS_ORGANIZATION_RID } } },
    { WinOtherOrganizationSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_OTHER_ORGANIZATION_RID } } },
    { WinBuiltinIncomingForestTrustBuildersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_INCOMING_FOREST_TRUST_BUILDERS  } } },
    { WinBuiltinPerfMonitoringUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_MONITORING_USERS } } },
    { WinBuiltinPerfLoggingUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_LOGGING_USERS } } },
    { WinBuiltinAuthorizationAccessSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_AUTHORIZATIONACCESS } } },
    { WinBuiltinTerminalServerLicenseServersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_TS_LICENSE_SERVERS } } },
    { WinBuiltinDCOMUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_DCOM_USERS } } },
    { WinLowLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_LOW_RID} } },
    { WinMediumLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_MEDIUM_RID } } },
    { WinHighLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_HIGH_RID } } },
    { WinSystemLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_SYSTEM_RID } } },
    { WinBuiltinAnyPackageSid, { SID_REVISION, 2, { SECURITY_APP_PACKAGE_AUTHORITY }, { SECURITY_APP_PACKAGE_BASE_RID, SECURITY_BUILTIN_PACKAGE_ANY_PACKAGE } } },
};

/* these SIDs must be constructed as relative to some domain - only the RID is well-known */
typedef struct WELLKNOWNRID
{
    WELL_KNOWN_SID_TYPE Type;
    DWORD Rid;
} WELLKNOWNRID;

static const WELLKNOWNRID WellKnownRids[] =
{
    { WinAccountAdministratorSid,    DOMAIN_USER_RID_ADMIN },
    { WinAccountGuestSid,            DOMAIN_USER_RID_GUEST },
    { WinAccountKrbtgtSid,           DOMAIN_USER_RID_KRBTGT },
    { WinAccountDomainAdminsSid,     DOMAIN_GROUP_RID_ADMINS },
    { WinAccountDomainUsersSid,      DOMAIN_GROUP_RID_USERS },
    { WinAccountDomainGuestsSid,     DOMAIN_GROUP_RID_GUESTS },
    { WinAccountComputersSid,        DOMAIN_GROUP_RID_COMPUTERS },
    { WinAccountControllersSid,      DOMAIN_GROUP_RID_CONTROLLERS },
    { WinAccountCertAdminsSid,       DOMAIN_GROUP_RID_CERT_ADMINS },
    { WinAccountSchemaAdminsSid,     DOMAIN_GROUP_RID_SCHEMA_ADMINS },
    { WinAccountEnterpriseAdminsSid, DOMAIN_GROUP_RID_ENTERPRISE_ADMINS },
    { WinAccountPolicyAdminsSid,     DOMAIN_GROUP_RID_POLICY_ADMINS },
    { WinAccountRasAndIasServersSid, DOMAIN_ALIAS_RID_RAS_SERVERS },
};

static NTSTATUS open_file( LPCWSTR name, DWORD access, HANDLE *file )
{
    UNICODE_STRING file_nameW;
    OBJECT_ATTRIBUTES attr;
    IO_STATUS_BLOCK io;
    NTSTATUS status;

    if ((status = RtlDosPathNameToNtPathName_U_WithStatus( name, &file_nameW, NULL, NULL ))) return status;
    InitializeObjectAttributes( &attr, &file_nameW, OBJ_CASE_INSENSITIVE, 0, NULL );
    status = NtCreateFile( file, access|SYNCHRONIZE, &attr, &io, NULL, 0,
                           FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, FILE_OPEN,
                           FILE_OPEN_FOR_BACKUP_INTENT, NULL, 0 );
    RtlFreeUnicodeString( &file_nameW );
    return status;
}

static const char *debugstr_sid( PSID sid )
{
    int auth;
    SID * psid = sid;

    if (psid == NULL) return "(null)";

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
                                psid->SubAuthority[3], psid->SubAuthority[1], psid->SubAuthority[2],
                                psid->SubAuthority[0], psid->SubAuthority[4], psid->SubAuthority[5]);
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

/******************************************************************************
 * AllocateAndInitializeSid   (kernelbase.@)
 */
BOOL WINAPI AllocateAndInitializeSid( PSID_IDENTIFIER_AUTHORITY auth, BYTE count,
                                      DWORD auth0, DWORD auth1, DWORD auth2, DWORD auth3,
                                      DWORD auth4, DWORD auth5, DWORD auth6, DWORD auth7, PSID *sid )
{
    return set_ntstatus( RtlAllocateAndInitializeSid( auth, count, auth0, auth1, auth2, auth3,
                                                      auth4, auth5, auth6, auth7, sid ));
}

/***********************************************************************
 * AllocateLocallyUniqueId   (kernelbase.@)
 */
BOOL WINAPI AllocateLocallyUniqueId( PLUID luid )
{
    return set_ntstatus( NtAllocateLocallyUniqueId( luid ));
}

/******************************************************************************
 * CopySid   (kernelbase.@)
 */
BOOL WINAPI CopySid( DWORD len, PSID dest, PSID source )
{
    return set_ntstatus( RtlCopySid( len, dest, source ));
}

/******************************************************************************
 * EqualPrefixSid   (kernelbase.@)
 */
BOOL WINAPI EqualPrefixSid( PSID sid1, PSID sid2 )
{
    return RtlEqualPrefixSid( sid1, sid2 );
}

/******************************************************************************
 * EqualSid   (kernelbase.@)
 */
BOOL WINAPI EqualSid( PSID sid1, PSID sid2 )
{
    BOOL ret = RtlEqualSid( sid1, sid2 );
    SetLastError(ERROR_SUCCESS);
    return ret;
}

/******************************************************************************
 * EqualDomainSid   (kernelbase.@)
 */
BOOL WINAPI EqualDomainSid( PSID sid1, PSID sid2, BOOL *equal )
{
    MAX_SID builtin_sid, domain_sid1, domain_sid2;
    DWORD size;

    TRACE( "(%p,%p,%p)\n", sid1, sid2, equal );

    if (!IsValidSid( sid1 ) || !IsValidSid( sid2 ))
    {
        SetLastError( ERROR_INVALID_SID );
        return FALSE;
    }

    if (!equal)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    size = sizeof(domain_sid1);
    if (GetWindowsAccountDomainSid( sid1, &domain_sid1, &size ))
    {
        size = sizeof(domain_sid2);
        if (GetWindowsAccountDomainSid( sid2, &domain_sid2, &size ))
        {
            *equal = EqualSid( &domain_sid1, &domain_sid2 );
            SetLastError( 0 );
            return TRUE;
        }
    }

    size = sizeof(builtin_sid);
    if (!CreateWellKnownSid( WinBuiltinDomainSid, NULL, &builtin_sid, &size ))
        return FALSE;

    if (!memcmp(GetSidIdentifierAuthority( sid1 )->Value, builtin_sid.IdentifierAuthority.Value, sizeof(builtin_sid.IdentifierAuthority.Value)) &&
        !memcmp(GetSidIdentifierAuthority( sid2 )->Value, builtin_sid.IdentifierAuthority.Value, sizeof(builtin_sid.IdentifierAuthority.Value)))
    {
        if (*GetSidSubAuthorityCount( sid1 ) != 0 && *GetSidSubAuthorityCount( sid2 ) != 0 &&
            (*GetSidSubAuthority( sid1, 0 ) == SECURITY_BUILTIN_DOMAIN_RID ||
             *GetSidSubAuthority( sid2, 0 ) == SECURITY_BUILTIN_DOMAIN_RID))
        {
            *equal = EqualSid( sid1, sid2 );
            SetLastError( 0 );
            return TRUE;
        }
    }

    SetLastError( ERROR_NON_DOMAIN_SID );
    return FALSE;
}

/******************************************************************************
 * FreeSid   (kernelbase.@)
 */
void * WINAPI FreeSid( PSID pSid )
{
    RtlFreeSid(pSid);
    return NULL; /* is documented like this */
}

/******************************************************************************
 * GetLengthSid   (kernelbase.@)
 */
DWORD WINAPI GetLengthSid( PSID sid )
{
    return RtlLengthSid( sid );
}

/******************************************************************************
 * GetSidIdentifierAuthority   (kernelbase.@)
 */
PSID_IDENTIFIER_AUTHORITY WINAPI GetSidIdentifierAuthority( PSID sid )
{
    SetLastError(ERROR_SUCCESS);
    return RtlIdentifierAuthoritySid( sid );
}

/******************************************************************************
 * GetSidLengthRequired   (kernelbase.@)
 */
DWORD WINAPI GetSidLengthRequired( BYTE count )
{
    return RtlLengthRequiredSid( count );
}

/******************************************************************************
 * GetSidSubAuthority   (kernelbase.@)
 */
PDWORD WINAPI GetSidSubAuthority( PSID sid, DWORD auth )
{
    SetLastError(ERROR_SUCCESS);
    return RtlSubAuthoritySid( sid, auth );
}

/******************************************************************************
 * GetSidSubAuthorityCount   (kernelbase.@)
 */
PUCHAR WINAPI GetSidSubAuthorityCount( PSID sid )
{
    SetLastError(ERROR_SUCCESS);
    return RtlSubAuthorityCountSid( sid );
}

/******************************************************************************
 * GetWindowsAccountDomainSid    (kernelbase.@)
 */
BOOL WINAPI GetWindowsAccountDomainSid( PSID sid, PSID domain_sid, DWORD *size )
{
    SID_IDENTIFIER_AUTHORITY domain_ident = { SECURITY_NT_AUTHORITY };
    DWORD required_size;
    int i;

    FIXME( "(%p %p %p): semi-stub\n", sid, domain_sid, size );

    if (!sid || !IsValidSid( sid ))
    {
        SetLastError( ERROR_INVALID_SID );
        return FALSE;
    }

    if (!size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (*GetSidSubAuthorityCount( sid ) < 4)
    {
        SetLastError( ERROR_INVALID_SID );
        return FALSE;
    }

    required_size = GetSidLengthRequired( 4 );
    if (*size < required_size || !domain_sid)
    {
        *size = required_size;
        SetLastError( domain_sid ? ERROR_INSUFFICIENT_BUFFER : ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    InitializeSid( domain_sid, &domain_ident, 4 );
    for (i = 0; i < 4; i++)
        *GetSidSubAuthority( domain_sid, i ) = *GetSidSubAuthority( sid, i );

    *size = required_size;
    return TRUE;
}

/******************************************************************************
 * InitializeSid   (kernelbase.@)
 */
BOOL WINAPI InitializeSid ( PSID sid, PSID_IDENTIFIER_AUTHORITY auth, BYTE count )
{
    return set_ntstatus(RtlInitializeSid( sid, auth, count ));
}

/******************************************************************************
 * IsValidSid   (kernelbase.@)
 */
BOOL WINAPI IsValidSid( PSID sid )
{
    return RtlValidSid( sid );
}

/******************************************************************************
 * CreateWellKnownSid   (kernelbase.@)
 */
BOOL WINAPI CreateWellKnownSid( WELL_KNOWN_SID_TYPE type, PSID domain, PSID sid, DWORD *size )
{
    unsigned int i;

    TRACE("(%d, %s, %p, %p)\n", type, debugstr_sid(domain), sid, size);

    if (size == NULL || (domain && !IsValidSid(domain)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < ARRAY_SIZE(WellKnownSids); i++)
    {
        if (WellKnownSids[i].Type == type)
        {
            DWORD length = GetSidLengthRequired(WellKnownSids[i].Sid.SubAuthorityCount);

            if (*size < length)
            {
                *size = length;
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return FALSE;
            }
            if (!sid)
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }
            CopyMemory(sid, &WellKnownSids[i].Sid.Revision, length);
            *size = length;
            return TRUE;
        }
    }

    if (domain == NULL || *GetSidSubAuthorityCount(domain) == SID_MAX_SUB_AUTHORITIES)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < ARRAY_SIZE(WellKnownRids); i++)
    {
        if (WellKnownRids[i].Type == type)
        {
            UCHAR domain_subauth = *GetSidSubAuthorityCount(domain);
            DWORD domain_sid_length = GetSidLengthRequired(domain_subauth);
            DWORD output_sid_length = GetSidLengthRequired(domain_subauth + 1);

            if (*size < output_sid_length)
            {
                *size = output_sid_length;
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return FALSE;
            }
            if (!sid)
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }
            CopyMemory(sid, domain, domain_sid_length);
            (*GetSidSubAuthorityCount(sid))++;
            (*GetSidSubAuthority(sid, domain_subauth)) = WellKnownRids[i].Rid;
            *size = output_sid_length;
            return TRUE;
        }
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

/******************************************************************************
 * IsWellKnownSid   (kernelbase.@)
 */
BOOL WINAPI IsWellKnownSid( PSID sid, WELL_KNOWN_SID_TYPE type )
{
    unsigned int i;

    TRACE("(%s, %d)\n", debugstr_sid(sid), type);

    for (i = 0; i < ARRAY_SIZE(WellKnownSids); i++)
        if (WellKnownSids[i].Type == type)
            if (EqualSid(sid, (PSID)&WellKnownSids[i].Sid.Revision))
                return TRUE;

    return FALSE;
}


/******************************************************************************
 * Token functions
 ******************************************************************************/


/******************************************************************************
 * AdjustTokenGroups    (kernelbase.@)
 */
BOOL WINAPI AdjustTokenGroups( HANDLE token, BOOL reset, PTOKEN_GROUPS new,
                               DWORD len, PTOKEN_GROUPS prev, PDWORD ret_len )
{
    return set_ntstatus( NtAdjustGroupsToken( token, reset, new, len, prev, ret_len ));
}

/******************************************************************************
 * AdjustTokenPrivileges    (kernelbase.@)
 */
BOOL WINAPI AdjustTokenPrivileges( HANDLE token, BOOL disable, PTOKEN_PRIVILEGES new, DWORD len,
                                   PTOKEN_PRIVILEGES prev, PDWORD ret_len )
{
    NTSTATUS status;

    TRACE("(%p %d %p %ld %p %p)\n", token, disable, new, len, prev, ret_len );

    status = NtAdjustPrivilegesToken( token, disable, new, len, prev, ret_len );
    SetLastError( RtlNtStatusToDosError( status ));
    return (status == STATUS_SUCCESS) || (status == STATUS_NOT_ALL_ASSIGNED);
}

/******************************************************************************
 * CheckTokenMembership    (kernelbase.@)
 */
BOOL WINAPI CheckTokenMembership( HANDLE token, PSID sid_to_check, PBOOL is_member )
{
    PTOKEN_GROUPS token_groups = NULL;
    HANDLE thread_token = NULL;
    DWORD size, i;
    BOOL ret;

    TRACE("(%p %s %p)\n", token, debugstr_sid(sid_to_check), is_member);

    *is_member = FALSE;

    if (!token)
    {
        if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &thread_token))
        {
            HANDLE process_token;
            ret = OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE, &process_token);
            if (!ret)
                goto exit;
            ret = DuplicateTokenEx(process_token, TOKEN_QUERY, NULL, SecurityImpersonation,
                                   TokenImpersonation, &thread_token);
            CloseHandle(process_token);
            if (!ret)
                goto exit;
        }
        token = thread_token;
    }
    else
    {
        TOKEN_TYPE type;

        ret = GetTokenInformation(token, TokenType, &type, sizeof(TOKEN_TYPE), &size);
        if (!ret) goto exit;

        if (type == TokenPrimary)
        {
            SetLastError(ERROR_NO_IMPERSONATION_TOKEN);
            return FALSE;
        }
    }

    ret = GetTokenInformation(token, TokenGroups, NULL, 0, &size);
    if (!ret && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        goto exit;

    token_groups = HeapAlloc(GetProcessHeap(), 0, size);
    if (!token_groups)
    {
        ret = FALSE;
        goto exit;
    }

    ret = GetTokenInformation(token, TokenGroups, token_groups, size, &size);
    if (!ret)
        goto exit;

    for (i = 0; i < token_groups->GroupCount; i++)
    {
        TRACE("Groups[%ld]: {0x%lx, %s}\n", i,
            token_groups->Groups[i].Attributes,
            debugstr_sid(token_groups->Groups[i].Sid));
        if ((token_groups->Groups[i].Attributes & SE_GROUP_ENABLED) &&
            EqualSid(sid_to_check, token_groups->Groups[i].Sid))
        {
            *is_member = TRUE;
            TRACE("sid enabled and found in token\n");
            break;
        }
    }

exit:
    HeapFree(GetProcessHeap(), 0, token_groups);
    if (thread_token != NULL) CloseHandle(thread_token);
    return ret;
}

/*************************************************************************
 * CreateRestrictedToken    (kernelbase.@)
 */
BOOL WINAPI CreateRestrictedToken( HANDLE token, DWORD flags,
                                   DWORD disable_sid_count, SID_AND_ATTRIBUTES *disable_sids,
                                   DWORD delete_priv_count, LUID_AND_ATTRIBUTES *delete_privs,
                                   DWORD restrict_sid_count, SID_AND_ATTRIBUTES *restrict_sids, HANDLE *ret )
{
    TOKEN_PRIVILEGES *nt_privs = NULL;
    TOKEN_GROUPS *nt_disable_sids = NULL, *nt_restrict_sids = NULL;
    NTSTATUS status = STATUS_NO_MEMORY;

    TRACE("token %p, flags %#lx, disable_sids %lu %p, delete_privs %lu %p, restrict_sids %lu %p, ret %p\n",
            token, flags, disable_sid_count, disable_sids, delete_priv_count, delete_privs,
            restrict_sid_count, restrict_sids, ret);

    if (disable_sid_count)
    {
        if (!(nt_disable_sids = HeapAlloc( GetProcessHeap(), 0,
                                           offsetof( TOKEN_GROUPS, Groups[disable_sid_count] ) )))
            goto out;
        nt_disable_sids->GroupCount = disable_sid_count;
        memcpy( nt_disable_sids->Groups, disable_sids, disable_sid_count * sizeof(*disable_sids) );
    }

    if (delete_priv_count)
    {
        if (!(nt_privs = HeapAlloc( GetProcessHeap(), 0,
                                    offsetof( TOKEN_PRIVILEGES, Privileges[delete_priv_count] ) )))
            goto out;
        nt_privs->PrivilegeCount = delete_priv_count;
        memcpy( nt_privs->Privileges, delete_privs, delete_priv_count * sizeof(*delete_privs) );
    }

    if (restrict_sid_count)
    {
        if (!(nt_restrict_sids = HeapAlloc( GetProcessHeap(), 0,
                                            offsetof( TOKEN_GROUPS, Groups[restrict_sid_count] ) )))
            goto out;
        nt_restrict_sids->GroupCount = restrict_sid_count;
        memcpy( nt_restrict_sids->Groups, restrict_sids, restrict_sid_count * sizeof(*restrict_sids) );
    }

    status = NtFilterToken(token, flags, nt_disable_sids, nt_privs, nt_restrict_sids, ret);

out:
    HeapFree(GetProcessHeap(), 0, nt_disable_sids);
    HeapFree(GetProcessHeap(), 0, nt_privs);
    HeapFree(GetProcessHeap(), 0, nt_restrict_sids);
    return set_ntstatus( status );
}

/******************************************************************************
 * DuplicateToken    (kernelbase.@)
 */
BOOL WINAPI DuplicateToken( HANDLE token, SECURITY_IMPERSONATION_LEVEL level, PHANDLE ret )
{
    return DuplicateTokenEx( token, TOKEN_IMPERSONATE|TOKEN_QUERY, NULL, level, TokenImpersonation, ret );
}

/******************************************************************************
 * DuplicateTokenEx    (kernelbase.@)
 */
BOOL WINAPI DuplicateTokenEx( HANDLE token, DWORD access, LPSECURITY_ATTRIBUTES sa,
                              SECURITY_IMPERSONATION_LEVEL level, TOKEN_TYPE type, PHANDLE ret )
{
    SECURITY_QUALITY_OF_SERVICE qos;
    OBJECT_ATTRIBUTES attr;

    TRACE("%p 0x%08lx 0x%08x 0x%08x %p\n", token, access, level, type, ret );

    qos.Length = sizeof(qos);
    qos.ImpersonationLevel = level;
    qos.ContextTrackingMode = SECURITY_STATIC_TRACKING;
    qos.EffectiveOnly = FALSE;
    InitializeObjectAttributes( &attr, NULL, (sa && sa->bInheritHandle) ? OBJ_INHERIT : 0,
                                NULL, sa ? sa->lpSecurityDescriptor : NULL );
    attr.SecurityQualityOfService = &qos;
    return set_ntstatus( NtDuplicateToken( token, access, &attr, FALSE, type, ret ));
}

/******************************************************************************
 * GetTokenInformation    (kernelbase.@)
 */
BOOL WINAPI GetTokenInformation( HANDLE token, TOKEN_INFORMATION_CLASS class,
                                 LPVOID info, DWORD len, LPDWORD retlen )
{
    TRACE("(%p, %d [%s], %p, %ld, %p):\n",
          token, class,
          (class == TokenUser) ? "TokenUser" :
          (class == TokenGroups) ? "TokenGroups" :
          (class == TokenPrivileges) ? "TokenPrivileges" :
          (class == TokenOwner) ? "TokenOwner" :
          (class == TokenPrimaryGroup) ? "TokenPrimaryGroup" :
          (class == TokenDefaultDacl) ? "TokenDefaultDacl" :
          (class == TokenSource) ? "TokenSource" :
          (class == TokenType) ? "TokenType" :
          (class == TokenImpersonationLevel) ? "TokenImpersonationLevel" :
          (class == TokenStatistics) ? "TokenStatistics" :
          (class == TokenRestrictedSids) ? "TokenRestrictedSids" :
          (class == TokenSessionId) ? "TokenSessionId" :
          (class == TokenGroupsAndPrivileges) ? "TokenGroupsAndPrivileges" :
          (class == TokenSessionReference) ? "TokenSessionReference" :
          (class == TokenSandBoxInert) ? "TokenSandBoxInert" :
          (class == TokenElevation) ? "TokenElevation" :
          (class == TokenElevationType) ? "TokenElevationType" :
          (class == TokenLinkedToken) ? "TokenLinkedToken" :
          "Unknown",
          info, len, retlen);

    return set_ntstatus( NtQueryInformationToken( token, class, info, len, retlen ));
}

/******************************************************************************
 * ImpersonateAnonymousToken    (kernelbase.@)
 */
BOOL WINAPI ImpersonateAnonymousToken( HANDLE thread )
{
    TRACE("(%p)\n", thread);
    return set_ntstatus( NtImpersonateAnonymousToken( thread ) );
}

/******************************************************************************
 * ImpersonateLoggedOnUser    (kernelbase.@)
 */
BOOL WINAPI ImpersonateLoggedOnUser( HANDLE token )
{
    DWORD size;
    BOOL ret;
    HANDLE dup;
    TOKEN_TYPE type;
    static BOOL warn = TRUE;

    if (warn)
    {
        FIXME( "(%p)\n", token );
        warn = FALSE;
    }
    if (!GetTokenInformation( token, TokenType, &type, sizeof(type), &size )) return FALSE;

    if (type == TokenPrimary)
    {
        if (!DuplicateToken( token, SecurityImpersonation, &dup )) return FALSE;
        ret = SetThreadToken( NULL, dup );
        NtClose( dup );
    }
    else ret = SetThreadToken( NULL, token );

    return ret;
}

/******************************************************************************
 * ImpersonateNamedPipeClient    (kernelbase.@)
 */
BOOL WINAPI ImpersonateNamedPipeClient( HANDLE pipe )
{
    IO_STATUS_BLOCK io_block;

    return set_ntstatus( NtFsControlFile( pipe, NULL, NULL, NULL, &io_block,
                                          FSCTL_PIPE_IMPERSONATE, NULL, 0, NULL, 0 ));
}

/******************************************************************************
 * ImpersonateSelf    (kernelbase.@)
 */
BOOL WINAPI ImpersonateSelf( SECURITY_IMPERSONATION_LEVEL level )
{
    return set_ntstatus( RtlImpersonateSelf( level ) );
}

/******************************************************************************
 * IsTokenRestricted    (kernelbase.@)
 */
BOOL WINAPI IsTokenRestricted( HANDLE token )
{
    TOKEN_GROUPS *groups;
    DWORD size;
    NTSTATUS status;
    BOOL restricted;

    TRACE("(%p)\n", token);

    status = NtQueryInformationToken(token, TokenRestrictedSids, NULL, 0, &size);
    if (status != STATUS_BUFFER_TOO_SMALL) return set_ntstatus(status);

    groups = HeapAlloc(GetProcessHeap(), 0, size);
    if (!groups)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    status = NtQueryInformationToken(token, TokenRestrictedSids, groups, size, &size);
    if (status != STATUS_SUCCESS)
    {
        HeapFree(GetProcessHeap(), 0, groups);
        return set_ntstatus(status);
    }

    restricted = groups->GroupCount > 0;
    HeapFree(GetProcessHeap(), 0, groups);

    return restricted;
}

/******************************************************************************
 * OpenProcessToken    (kernelbase.@)
 */
BOOL WINAPI OpenProcessToken( HANDLE process, DWORD access, HANDLE *handle )
{
    return set_ntstatus( NtOpenProcessToken( process, access, handle ));
}

/******************************************************************************
 * OpenThreadToken    (kernelbase.@)
 */
BOOL WINAPI OpenThreadToken( HANDLE thread, DWORD access, BOOL self, HANDLE *handle )
{
    return set_ntstatus( NtOpenThreadToken( thread, access, self, handle ));
}

/******************************************************************************
 * PrivilegeCheck    (kernelbase.@)
 */
BOOL WINAPI PrivilegeCheck( HANDLE token, PPRIVILEGE_SET privs, LPBOOL result )
{
    BOOLEAN res;
    BOOL ret = set_ntstatus( NtPrivilegeCheck( token, privs, &res ));
    if (ret) *result = res;
    return ret;
}

/******************************************************************************
 * RevertToSelf    (kernelbase.@)
 */
BOOL WINAPI RevertToSelf(void)
{
    return SetThreadToken( NULL, 0 );
}

/*************************************************************************
 * SetThreadToken    (kernelbase.@)
 */
BOOL WINAPI SetThreadToken( PHANDLE thread, HANDLE token )
{
    return set_ntstatus( NtSetInformationThread( thread ? *thread : GetCurrentThread(),
                                                 ThreadImpersonationToken, &token, sizeof(token) ));
}

/******************************************************************************
 * SetTokenInformation    (kernelbase.@)
 */
BOOL WINAPI SetTokenInformation( HANDLE token, TOKEN_INFORMATION_CLASS class, LPVOID info, DWORD len )
{
    TRACE("(%p, %s, %p, %ld)\n",
          token,
          (class == TokenUser) ? "TokenUser" :
          (class == TokenGroups) ? "TokenGroups" :
          (class == TokenPrivileges) ? "TokenPrivileges" :
          (class == TokenOwner) ? "TokenOwner" :
          (class == TokenPrimaryGroup) ? "TokenPrimaryGroup" :
          (class == TokenDefaultDacl) ? "TokenDefaultDacl" :
          (class == TokenSource) ? "TokenSource" :
          (class == TokenType) ? "TokenType" :
          (class == TokenImpersonationLevel) ? "TokenImpersonationLevel" :
          (class == TokenStatistics) ? "TokenStatistics" :
          (class == TokenRestrictedSids) ? "TokenRestrictedSids" :
          (class == TokenSessionId) ? "TokenSessionId" :
          (class == TokenGroupsAndPrivileges) ? "TokenGroupsAndPrivileges" :
          (class == TokenSessionReference) ? "TokenSessionReference" :
          (class == TokenSandBoxInert) ? "TokenSandBoxInert" :
          "Unknown",
          info, len);

    return set_ntstatus( NtSetInformationToken( token, class, info, len ));
}


/******************************************************************************
 * Security descriptor functions
 ******************************************************************************/


/******************************************************************************
 * ConvertToAutoInheritPrivateObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI ConvertToAutoInheritPrivateObjectSecurity( PSECURITY_DESCRIPTOR parent,
                                                       PSECURITY_DESCRIPTOR current,
                                                       PSECURITY_DESCRIPTOR *descr,
                                                       GUID *type, BOOL is_dir,
                                                       PGENERIC_MAPPING mapping )
{
    return set_ntstatus( RtlConvertToAutoInheritSecurityObject( parent, current, descr, type, is_dir, mapping ));
}

#define BOUNDARY_DESCRIPTOR_MAGIC 0x424e4452 /* 'BNDR' */

struct boundary_descriptor
{
    DWORD magic;
    ULONG flags;
    WCHAR name[1];
};

/******************************************************************************
 * CreateBoundaryDescriptorW    (kernelbase.@)
 */
HANDLE WINAPI CreateBoundaryDescriptorW( LPCWSTR name, ULONG flags )
{
    struct boundary_descriptor *desc;
    SIZE_T size;

    TRACE( "(%s, %#lx)\n", debugstr_w(name), flags );

    if (!name || !*name || (flags & ~CREATE_BOUNDARY_DESCRIPTOR_ADD_APPCONTAINER_SID))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    size = offsetof( struct boundary_descriptor, name ) + (wcslen( name ) + 1) * sizeof(WCHAR);
    if (!(desc = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, size )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return NULL;
    }

    desc->magic = BOUNDARY_DESCRIPTOR_MAGIC;
    desc->flags = flags;
    wcscpy( desc->name, name );
    return desc;
}

/******************************************************************************
 * CreatePrivateObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI CreatePrivateObjectSecurity( PSECURITY_DESCRIPTOR parent, PSECURITY_DESCRIPTOR creator,
                                         PSECURITY_DESCRIPTOR *descr, BOOL is_container, HANDLE token,
                                         PGENERIC_MAPPING mapping )
{
    return set_ntstatus( RtlNewSecurityObject( parent, creator, descr, is_container, token, mapping ));
}

/******************************************************************************
 * CreatePrivateObjectSecurityEx    (kernelbase.@)
 */
BOOL WINAPI CreatePrivateObjectSecurityEx( PSECURITY_DESCRIPTOR parent, PSECURITY_DESCRIPTOR creator,
                                           PSECURITY_DESCRIPTOR *descr, GUID *type, BOOL is_container,
                                           ULONG flags, HANDLE token, PGENERIC_MAPPING mapping )
{
    return set_ntstatus( RtlNewSecurityObjectEx( parent, creator, descr, type, is_container, flags, token, mapping ));
}

/******************************************************************************
 * CreatePrivateObjectSecurityWithMultipleInheritance    (kernelbase.@)
 */
BOOL WINAPI CreatePrivateObjectSecurityWithMultipleInheritance( PSECURITY_DESCRIPTOR parent,
                                                                PSECURITY_DESCRIPTOR creator,
                                                                PSECURITY_DESCRIPTOR *descr,
                                                                GUID **types, ULONG count,
                                                                BOOL is_container, ULONG flags,
                                                                HANDLE token, PGENERIC_MAPPING mapping )
{
    return set_ntstatus( RtlNewSecurityObjectWithMultipleInheritance( parent, creator, descr, types, count,
            is_container, flags, token, mapping ));
}

/******************************************************************************
 * DestroyPrivateObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI DestroyPrivateObjectSecurity( PSECURITY_DESCRIPTOR *descr )
{
    return set_ntstatus( RtlDeleteSecurityObject( descr ));
}

/******************************************************************************
 * GetFileSecurityW    (kernelbase.@)
 */
BOOL WINAPI GetFileSecurityW( LPCWSTR name, SECURITY_INFORMATION info,
                              PSECURITY_DESCRIPTOR descr, DWORD len, LPDWORD ret_len )
{
    HANDLE file;
    NTSTATUS status;
    DWORD access = 0;

    TRACE( "(%s,%ld,%p,%ld,%p)\n", debugstr_w(name), info, descr, len, ret_len );

    if (info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION))
        access |= READ_CONTROL;
    if (info & SACL_SECURITY_INFORMATION)
        access |= ACCESS_SYSTEM_SECURITY;

    if (!(status = open_file( name, access, &file )))
    {
        status = NtQuerySecurityObject( file, info, descr, len, ret_len );
        NtClose( file );
    }
    return set_ntstatus( status );
}

/******************************************************************************
 * GetKernelObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI GetKernelObjectSecurity( HANDLE handle, SECURITY_INFORMATION info,
                                     PSECURITY_DESCRIPTOR descr, DWORD len, LPDWORD ret_len )
{
    return set_ntstatus( NtQuerySecurityObject( handle, info, descr, len, ret_len ));
}

/******************************************************************************
 * GetPrivateObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI GetPrivateObjectSecurity( PSECURITY_DESCRIPTOR obj_descr, SECURITY_INFORMATION info,
                                      PSECURITY_DESCRIPTOR ret_descr, DWORD len, PDWORD ret_len )
{
    SECURITY_DESCRIPTOR desc;
    BOOL defaulted, present;
    PACL pacl;
    PSID psid;

    TRACE("(%p,0x%08lx,%p,0x%08lx,%p)\n", obj_descr, info, ret_descr, len, ret_len );

    if (!InitializeSecurityDescriptor(&desc, SECURITY_DESCRIPTOR_REVISION)) return FALSE;

    if (info & OWNER_SECURITY_INFORMATION)
    {
        if (!GetSecurityDescriptorOwner(obj_descr, &psid, &defaulted)) return FALSE;
        SetSecurityDescriptorOwner(&desc, psid, defaulted);
    }
    if (info & GROUP_SECURITY_INFORMATION)
    {
        if (!GetSecurityDescriptorGroup(obj_descr, &psid, &defaulted)) return FALSE;
        SetSecurityDescriptorGroup(&desc, psid, defaulted);
    }
    if (info & DACL_SECURITY_INFORMATION)
    {
        if (!GetSecurityDescriptorDacl(obj_descr, &present, &pacl, &defaulted)) return FALSE;
        SetSecurityDescriptorDacl(&desc, present, pacl, defaulted);
    }
    if (info & SACL_SECURITY_INFORMATION)
    {
        if (!GetSecurityDescriptorSacl(obj_descr, &present, &pacl, &defaulted)) return FALSE;
        SetSecurityDescriptorSacl(&desc, present, pacl, defaulted);
    }

    *ret_len = len;
    return MakeSelfRelativeSD(&desc, ret_descr, ret_len);
}

/******************************************************************************
 * GetSecurityDescriptorControl    (kernelbase.@)
 */
BOOL WINAPI GetSecurityDescriptorControl( PSECURITY_DESCRIPTOR descr, PSECURITY_DESCRIPTOR_CONTROL control,
                                          LPDWORD revision)
{
    return set_ntstatus( RtlGetControlSecurityDescriptor( descr, control, revision ));
}

/******************************************************************************
 *  GetSecurityDescriptorDacl    (kernelbase.@)
 */
BOOL WINAPI GetSecurityDescriptorDacl( PSECURITY_DESCRIPTOR descr, LPBOOL dacl_present, PACL *dacl,
                                       LPBOOL dacl_defaulted )
{
    BOOLEAN present, defaulted;
    BOOL ret = set_ntstatus( RtlGetDaclSecurityDescriptor( descr, &present, dacl, &defaulted ));
    *dacl_present = present;
    *dacl_defaulted = defaulted;
    return ret;
}

/******************************************************************************
 * GetSecurityDescriptorGroup    (kernelbase.@)
 */
BOOL WINAPI GetSecurityDescriptorGroup( PSECURITY_DESCRIPTOR descr, PSID *group, LPBOOL group_defaulted )
{
    BOOLEAN defaulted;
    BOOL ret = set_ntstatus( RtlGetGroupSecurityDescriptor( descr, group, &defaulted ));
    *group_defaulted = defaulted;
    return ret;
}

/******************************************************************************
 * GetSecurityDescriptorLength    (kernelbase.@)
 */
DWORD WINAPI GetSecurityDescriptorLength( PSECURITY_DESCRIPTOR descr )
{
    return RtlLengthSecurityDescriptor( descr );
}

/******************************************************************************
 * GetSecurityDescriptorOwner    (kernelbase.@)
 */
BOOL WINAPI GetSecurityDescriptorOwner( PSECURITY_DESCRIPTOR descr, PSID *owner, LPBOOL owner_defaulted )
{
    BOOLEAN defaulted;
    BOOL ret = set_ntstatus( RtlGetOwnerSecurityDescriptor( descr, owner, &defaulted ));
    *owner_defaulted = defaulted;
    return ret;
}

/******************************************************************************
 *  GetSecurityDescriptorSacl    (kernelbase.@)
 */
BOOL WINAPI GetSecurityDescriptorSacl( PSECURITY_DESCRIPTOR descr, LPBOOL sacl_present, PACL *sacl,
                                       LPBOOL sacl_defaulted )
{
    BOOLEAN present, defaulted;
    BOOL ret = set_ntstatus( RtlGetSaclSecurityDescriptor( descr, &present, sacl, &defaulted ));
    *sacl_present = present;
    *sacl_defaulted = defaulted;
    return ret;
}

/******************************************************************************
 * InitializeSecurityDescriptor    (kernelbase.@)
 */
BOOL WINAPI InitializeSecurityDescriptor( PSECURITY_DESCRIPTOR descr, DWORD revision )
{
    return set_ntstatus( RtlCreateSecurityDescriptor( descr, revision ));
}

/******************************************************************************
 * IsValidSecurityDescriptor    (kernelbase.@)
 */
BOOL WINAPI IsValidSecurityDescriptor( PSECURITY_DESCRIPTOR descr )
{
    if (!RtlValidSecurityDescriptor( descr ))
        return set_ntstatus(STATUS_INVALID_SECURITY_DESCR);

    return TRUE;
}

/******************************************************************************
 * MakeAbsoluteSD    (kernelbase.@)
 */
BOOL WINAPI MakeAbsoluteSD ( PSECURITY_DESCRIPTOR rel_descr, PSECURITY_DESCRIPTOR abs_descr,
                             LPDWORD abs_size, PACL dacl, LPDWORD dacl_size, PACL sacl, LPDWORD sacl_size,
                             PSID owner, LPDWORD owner_size, PSID group, LPDWORD group_size )
{
    return set_ntstatus( RtlSelfRelativeToAbsoluteSD( rel_descr, abs_descr, abs_size,
                                                      dacl, dacl_size, sacl, sacl_size,
                                                      owner, owner_size, group, group_size ));
}

/******************************************************************************
 * MakeSelfRelativeSD    (kernelbase.@)
 */
BOOL WINAPI MakeSelfRelativeSD( PSECURITY_DESCRIPTOR abs_descr, PSECURITY_DESCRIPTOR rel_descr,
                                LPDWORD len )
{
    return set_ntstatus( RtlMakeSelfRelativeSD( abs_descr, rel_descr, len ));
}

/******************************************************************************
 * SetFileSecurityW    (kernelbase.@)
 */
BOOL WINAPI SetFileSecurityW( LPCWSTR name, SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr )
{
    HANDLE file;
    DWORD access = 0;
    NTSTATUS status;

    TRACE( "(%s, 0x%lx, %p)\n", debugstr_w(name), info, descr );

    if (info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION)) access |= WRITE_OWNER;
    if (info & SACL_SECURITY_INFORMATION) access |= ACCESS_SYSTEM_SECURITY;
    if (info & DACL_SECURITY_INFORMATION) access |= WRITE_DAC;

    if (!(status = open_file( name, access, &file )))
    {
        status = NtSetSecurityObject( file, info, descr );
        NtClose( file );
    }
    return set_ntstatus( status );
}

/*************************************************************************
 * SetKernelObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI SetKernelObjectSecurity( HANDLE handle, SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr )
{
    return set_ntstatus( NtSetSecurityObject( handle, info, descr ));
}

/*************************************************************************
 * SetPrivateObjectSecurity    (kernelbase.@)
 */
BOOL WINAPI SetPrivateObjectSecurity( SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr,
                                      PSECURITY_DESCRIPTOR *obj_descr, PGENERIC_MAPPING mapping,
                                      HANDLE token )
{
    FIXME( "0x%08lx %p %p %p %p - stub\n", info, descr, obj_descr, mapping, token );
    return TRUE;
}

/*************************************************************************
 * SetPrivateObjectSecurityEx    (kernelbase.@)
 */
BOOL WINAPI SetPrivateObjectSecurityEx( SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr,
                                        PSECURITY_DESCRIPTOR *obj_descr, ULONG flags,
                                        PGENERIC_MAPPING mapping, HANDLE token )
{
    FIXME( "0x%08lx %p %p %lu %p %p - stub\n", info, descr, obj_descr, flags, mapping, token );
    return TRUE;
}

/******************************************************************************
 * SetSecurityDescriptorControl    (kernelbase.@)
 */
BOOL WINAPI SetSecurityDescriptorControl( PSECURITY_DESCRIPTOR descr, SECURITY_DESCRIPTOR_CONTROL mask,
                                          SECURITY_DESCRIPTOR_CONTROL set )
{
    return set_ntstatus( RtlSetControlSecurityDescriptor( descr, mask, set ));
}

/******************************************************************************
 *  SetSecurityDescriptorDacl    (kernelbase.@)
 */
BOOL WINAPI SetSecurityDescriptorDacl( PSECURITY_DESCRIPTOR descr, BOOL present, PACL dacl, BOOL defaulted )
{
    return set_ntstatus( RtlSetDaclSecurityDescriptor( descr, present, dacl, defaulted ));
}

/******************************************************************************
 * SetSecurityDescriptorGroup    (kernelbase.@)
 */
BOOL WINAPI SetSecurityDescriptorGroup( PSECURITY_DESCRIPTOR descr, PSID group, BOOL defaulted )
{
    return set_ntstatus( RtlSetGroupSecurityDescriptor( descr, group, defaulted ));
}

/******************************************************************************
 * SetSecurityDescriptorOwner    (kernelbase.@)
 */
BOOL WINAPI SetSecurityDescriptorOwner( PSECURITY_DESCRIPTOR descr, PSID owner, BOOL defaulted )
{
    return set_ntstatus( RtlSetOwnerSecurityDescriptor( descr, owner, defaulted ));
}

/**************************************************************************
 * SetSecurityDescriptorSacl    (kernelbase.@)
 */
BOOL WINAPI SetSecurityDescriptorSacl ( PSECURITY_DESCRIPTOR descr, BOOL present, PACL sacl, BOOL defaulted )
{
    return set_ntstatus( RtlSetSaclSecurityDescriptor( descr, present, sacl, defaulted ));
}


/******************************************************************************
 * Access control functions
 ******************************************************************************/


/******************************************************************************
 * AccessCheck    (kernelbase.@)
 */
BOOL WINAPI AccessCheck( PSECURITY_DESCRIPTOR descr, HANDLE token, DWORD access, PGENERIC_MAPPING mapping,
                         PPRIVILEGE_SET priv, LPDWORD priv_len, LPDWORD granted, LPBOOL status )
{
    NTSTATUS access_status;
    BOOL ret = set_ntstatus( NtAccessCheck( descr, token, access, mapping, priv, priv_len,
                                            granted, &access_status ));
    if (ret) *status = set_ntstatus( access_status );
    return ret;
}

/******************************************************************************
 * AccessCheckAndAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI AccessCheckAndAuditAlarmW( LPCWSTR subsystem, LPVOID id, LPWSTR type_name,
                                       LPWSTR name, PSECURITY_DESCRIPTOR descr, DWORD access,
                                       PGENERIC_MAPPING mapping, BOOL creation,
                                       LPDWORD granted, LPBOOL status, LPBOOL on_close )
{
    FIXME( "stub (%s,%p,%s,%s,%p,%08lx,%p,%x,%p,%p,%p)\n", debugstr_w(subsystem),
           id, debugstr_w(type_name), debugstr_w(name), descr, access, mapping,
           creation, granted, status, on_close );
    return TRUE;
}

/******************************************************************************
 * AccessCheckByType    (kernelbase.@)
 */
BOOL WINAPI AccessCheckByType( PSECURITY_DESCRIPTOR descr, PSID sid, HANDLE token, DWORD access,
                               POBJECT_TYPE_LIST types, DWORD types_len, PGENERIC_MAPPING mapping,
                               PPRIVILEGE_SET priv, LPDWORD priv_len, LPDWORD granted, LPBOOL status )
{
    FIXME("stub\n");
    *status = TRUE;
    return !*status;
}

/******************************************************************************
 * AddAccessAllowedAce    (kernelbase.@)
 */
BOOL WINAPI AddAccessAllowedAce( PACL acl, DWORD rev, DWORD access, PSID sid )
{
    return set_ntstatus( RtlAddAccessAllowedAce( acl, rev, access, sid ));
}

/******************************************************************************
 * AddAccessAllowedAceEx    (kernelbase.@)
 */
BOOL WINAPI AddAccessAllowedAceEx( PACL acl, DWORD rev, DWORD flags, DWORD access, PSID sid )
{
    return set_ntstatus( RtlAddAccessAllowedAceEx( acl, rev, flags, access, sid ));
}

/******************************************************************************
 * AddAccessAllowedObjectAce    (kernelbase.@)
 */
BOOL WINAPI AddAccessAllowedObjectAce( PACL acl, DWORD rev, DWORD flags, DWORD access,
                                       GUID *type, GUID *inherit, PSID sid )
{
    return set_ntstatus( RtlAddAccessAllowedObjectAce( acl, rev, flags, access, type, inherit, sid ));
}

/******************************************************************************
 * AddAccessDeniedAce    (kernelbase.@)
 */
BOOL WINAPI AddAccessDeniedAce( PACL acl, DWORD rev, DWORD access, PSID sid )
{
    return set_ntstatus( RtlAddAccessDeniedAce( acl, rev, access, sid ));
}

/******************************************************************************
 * AddAccessDeniedAceEx    (kernelbase.@)
 */
BOOL WINAPI AddAccessDeniedAceEx( PACL acl, DWORD rev, DWORD flags, DWORD access, PSID sid )
{
    return set_ntstatus( RtlAddAccessDeniedAceEx( acl, rev, flags, access, sid ));
}

/******************************************************************************
 * AddAccessDeniedObjectAce    (kernelbase.@)
 */
BOOL WINAPI AddAccessDeniedObjectAce( PACL acl, DWORD rev, DWORD flags, DWORD access,
                                      GUID *type, GUID *inherit, PSID sid )
{
    return set_ntstatus( RtlAddAccessDeniedObjectAce( acl, rev, flags, access, type, inherit, sid ));
}

/******************************************************************************
 * AddAce    (kernelbase.@)
 */
BOOL WINAPI AddAce( PACL acl, DWORD rev, DWORD index, LPVOID list, DWORD len )
{
    return set_ntstatus( RtlAddAce( acl, rev, index, list, len ));
}

/******************************************************************************
 * AddAuditAccessAce    (kernelbase.@)
 */
BOOL WINAPI AddAuditAccessAce( PACL acl, DWORD rev, DWORD access, PSID sid, BOOL success, BOOL failure )
{
    return set_ntstatus( RtlAddAuditAccessAce( acl, rev, access, sid, success, failure ));
}

/******************************************************************************
 * AddAuditAccessAceEx    (kernelbase.@)
 */
BOOL WINAPI AddAuditAccessAceEx( PACL acl, DWORD rev, DWORD flags, DWORD access,
                                 PSID sid, BOOL success, BOOL failure )
{
    return set_ntstatus( RtlAddAuditAccessAceEx( acl, rev, flags, access, sid, success, failure ));
}

/******************************************************************************
 * AddAuditAccessObjectAce    (kernelbase.@)
 */
BOOL WINAPI AddAuditAccessObjectAce( PACL acl, DWORD rev, DWORD flags, DWORD access,
                                     GUID *type, GUID *inherit, PSID sid, BOOL success, BOOL failure )
{
    return set_ntstatus( RtlAddAuditAccessObjectAce( acl, rev, flags, access,
                                                     type, inherit, sid, success, failure ));
}

/******************************************************************************
 * AddMandatoryAce    (kernelbase.@)
 */
BOOL WINAPI AddMandatoryAce( PACL acl, DWORD rev, DWORD flags, DWORD policy, PSID sid )
{
    return set_ntstatus( RtlAddMandatoryAce( acl, rev, flags, policy,
                                             SYSTEM_MANDATORY_LABEL_ACE_TYPE, sid ));
}

/******************************************************************************
 * AreAllAccessesGranted    (kernelbase.@)
 */
BOOL WINAPI AreAllAccessesGranted( DWORD granted, DWORD desired )
{
    return RtlAreAllAccessesGranted( granted, desired );
}

/******************************************************************************
 * AreAnyAccessesGranted    (kernelbase.@)
 */
BOOL WINAPI AreAnyAccessesGranted( DWORD granted, DWORD desired )
{
    return RtlAreAnyAccessesGranted( granted, desired );
}

/******************************************************************************
 * DeleteAce    (kernelbase.@)
 */
BOOL WINAPI DeleteAce( PACL acl, DWORD index )
{
    return set_ntstatus( RtlDeleteAce( acl, index ));
}

/******************************************************************************
 * FindFirstFreeAce    (kernelbase.@)
 */
BOOL WINAPI FindFirstFreeAce( PACL acl, LPVOID *ace)
{
    return RtlFirstFreeAce( acl, (PACE_HEADER *)ace );
}

/******************************************************************************
 * GetAce    (kernelbase.@)
 */
BOOL WINAPI GetAce( PACL acl, DWORD index, LPVOID *ace )
{
    return set_ntstatus( RtlGetAce( acl, index, ace ));
}

/******************************************************************************
 * GetAclInformation    (kernelbase.@)
 */
BOOL WINAPI GetAclInformation( PACL acl, LPVOID info, DWORD len, ACL_INFORMATION_CLASS class )
{
    return set_ntstatus( RtlQueryInformationAcl( acl, info, len, class ));
}

/*************************************************************************
 * InitializeAcl    (kernelbase.@)
 */
BOOL WINAPI InitializeAcl( PACL acl, DWORD size, DWORD rev )
{
    return set_ntstatus( RtlCreateAcl( acl, size, rev ));
}

/******************************************************************************
 * IsValidAcl    (kernelbase.@)
 */
BOOL WINAPI IsValidAcl( PACL acl )
{
    return RtlValidAcl( acl );
}

/******************************************************************************
 * MapGenericMask    (kernelbase.@)
 */
void WINAPI MapGenericMask( PDWORD access, PGENERIC_MAPPING mapping )
{
    RtlMapGenericMask( access, mapping );
}

/******************************************************************************
 * ObjectCloseAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI ObjectCloseAuditAlarmW( LPCWSTR subsystem, LPVOID id, BOOL on_close )
{
    FIXME( "stub (%s,%p,%x)\n", debugstr_w(subsystem), id, on_close );
    return TRUE;
}

/******************************************************************************
 * ObjectDeleteAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI ObjectDeleteAuditAlarmW( LPCWSTR subsystem, LPVOID id, BOOL on_close )
{
    FIXME( "stub (%s,%p,%x)\n", debugstr_w(subsystem), id, on_close );
    return TRUE;
}

/******************************************************************************
 * ObjectOpenAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI ObjectOpenAuditAlarmW( LPCWSTR subsystem, LPVOID id, LPWSTR type, LPWSTR name,
                                   PSECURITY_DESCRIPTOR descr, HANDLE token, DWORD desired,
                                   DWORD granted, PPRIVILEGE_SET privs, BOOL creation,
                                   BOOL access, LPBOOL on_close )
{
    FIXME( "stub (%s,%p,%s,%s,%p,%p,0x%08lx,0x%08lx,%p,%x,%x,%p)\n", debugstr_w(subsystem),
           id, debugstr_w(type), debugstr_w(name), descr, token, desired, granted,
           privs, creation, access, on_close );
    return TRUE;
}

/******************************************************************************
 * ObjectPrivilegeAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI ObjectPrivilegeAuditAlarmW( LPCWSTR subsystem, LPVOID id, HANDLE token,
                                        DWORD desired, PPRIVILEGE_SET privs, BOOL granted )
{
    FIXME( "stub (%s,%p,%p,0x%08lx,%p,%x)\n", debugstr_w(subsystem), id, token, desired, privs, granted );
    return TRUE;
}

/******************************************************************************
 * PrivilegedServiceAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI PrivilegedServiceAuditAlarmW( LPCWSTR subsystem, LPCWSTR service, HANDLE token,
                                          PPRIVILEGE_SET privs, BOOL granted )
{
    FIXME( "stub %s,%s,%p,%p,%x)\n", debugstr_w(subsystem), debugstr_w(service), token, privs, granted );
    return TRUE;
}

/******************************************************************************
 * SetAclInformation    (kernelbase.@)
 */
BOOL WINAPI SetAclInformation( PACL acl, LPVOID info, DWORD len, ACL_INFORMATION_CLASS class )
{
    FIXME( "%p %p 0x%08lx 0x%08x - stub\n", acl, info, len, class );
    return TRUE;
}

/******************************************************************************
 * SetCachedSigningLevel    (kernelbase.@)
 */
BOOL WINAPI SetCachedSigningLevel( PHANDLE source, ULONG count, ULONG flags, HANDLE file )
{
    FIXME( "%p %lu %lu %p - stub\n", source, count, flags, file );
    return TRUE;
}

/******************************************************************************
 * DeriveCapabilitySidsFromName    (kernelbase.@)
 */
BOOL WINAPI DeriveCapabilitySidsFromName( const WCHAR *cap_name, PSID **cap_group_sids, DWORD *cap_group_sid_count,
                                          PSID **cap_sids, DWORD *cap_sid_count )
{
    NTSTATUS status = STATUS_NO_MEMORY;
    UNICODE_STRING name_us;
    DWORD size;

    TRACE( "cap_name %s, cap_group_sids %p, cap_group_sid_count %p, cap_sids %p, cap_sid_count %p.\n",
           debugstr_w(cap_name), cap_group_sids, cap_group_sid_count, cap_sids, cap_sid_count );

    *cap_group_sid_count = 1;
    *cap_sid_count = 1;
    *cap_group_sids = NULL;
    *cap_sids = NULL;

    if (!(*cap_group_sids = RtlAllocateHeap( GetProcessHeap(), 0, *cap_group_sid_count * sizeof(**cap_group_sids) )))
        goto done;
    if (!(*cap_sids = RtlAllocateHeap( GetProcessHeap(), 0, *cap_sid_count * sizeof(**cap_sids) )))
        goto done;

    /* There is no obvious way to query returned subauthority count for RtlDeriveCapabilitySidsFromName,
     * so let's reserve a bit more. */
    size = RtlLengthRequiredSid( 16 );
    if (!(**cap_group_sids = RtlAllocateHeap( GetProcessHeap(), 0, size ))) goto done;
    if (!(**cap_sids = RtlAllocateHeap( GetProcessHeap(), 0, size ))) goto done;
    RtlInitUnicodeString( &name_us, cap_name );
    status = RtlDeriveCapabilitySidsFromName( &name_us, **cap_group_sids, **cap_sids );

done:
    if (!status) return TRUE;
    if (*cap_group_sids)
    {
        RtlFreeHeap( GetProcessHeap(), 0, **cap_group_sids );
        RtlFreeHeap( GetProcessHeap(), 0, *cap_group_sids );
    }
    if (*cap_sids)
    {
        RtlFreeHeap( GetProcessHeap(), 0, **cap_sids );
        RtlFreeHeap( GetProcessHeap(), 0, *cap_sids );
    }
    return set_ntstatus( status );
}

/******************************************************************************
 * AccessCheckByTypeAndAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH AccessCheckByTypeAndAuditAlarmW( LPCWSTR subsystem, LPVOID handle_id,
                                                               LPCWSTR obj_type, LPCWSTR obj_name,
                                                               PSECURITY_DESCRIPTOR sd, PSID principal_sid,
                                                               DWORD desired, AUDIT_EVENT_TYPE audit_type,
                                                               DWORD flags, POBJECT_TYPE_LIST obj_type_list,
                                                               DWORD obj_type_list_len, PGENERIC_MAPPING mapping,
                                                               BOOL obj_creation, LPDWORD granted_access,
                                                               LPBOOL access_status, LPBOOL generate_on_close )
{
    UNICODE_STRING subsys_us, type_us, name_us;
    NTSTATUS status, acc_status = STATUS_SUCCESS;
    BOOLEAN gen_on_close = FALSE;

    TRACE( "(%s, %p, %s, %s, %p, %p, 0x%08lx, %u, 0x%08lx, %p, %lu, %p, %d, %p, %p, %p)\n",
           debugstr_w(subsystem), handle_id, debugstr_w(obj_type), debugstr_w(obj_name),
           sd, principal_sid, desired, audit_type, flags, obj_type_list, obj_type_list_len,
           mapping, obj_creation, granted_access, access_status, generate_on_close );

    RtlInitUnicodeString( &subsys_us, subsystem );
    RtlInitUnicodeString( &type_us, obj_type );
    RtlInitUnicodeString( &name_us, obj_name );

    status = NtAccessCheckByTypeAndAuditAlarm( &subsys_us, handle_id, &type_us, &name_us, sd,
                                               principal_sid, desired, audit_type, flags,
                                               obj_type_list, obj_type_list_len, mapping,
                                               obj_creation, granted_access, &acc_status,
                                               &gen_on_close );
    if (generate_on_close) *generate_on_close = gen_on_close;
    if (!set_ntstatus( status )) return FALSE;

    if (acc_status)
    {
        if (access_status) *access_status = FALSE;
        set_ntstatus( acc_status );
    }
    else
    {
        if (access_status) *access_status = TRUE;
    }
    return TRUE;
}

/******************************************************************************
 * AccessCheckByTypeResultList    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH AccessCheckByTypeResultList( PSECURITY_DESCRIPTOR sd, PSID principal_sid,
                                                           HANDLE token, DWORD desired,
                                                           POBJECT_TYPE_LIST obj_type_list,
                                                           DWORD obj_type_list_len,
                                                           PGENERIC_MAPPING mapping,
                                                           PPRIVILEGE_SET privs, LPDWORD privs_len,
                                                           LPDWORD granted_access_list,
                                                           LPDWORD access_status_list )
{
    DWORD i, granted = 0;
    BOOL allowed = FALSE;

    TRACE( "(%p, %p, %p, 0x%08lx, %p, %lu, %p, %p, %p, %p, %p)\n",
           sd, principal_sid, token, desired, obj_type_list, obj_type_list_len,
           mapping, privs, privs_len, granted_access_list, access_status_list );

    if (!sd || !token || !mapping || !privs || !privs_len || !granted_access_list || !access_status_list ||
        !obj_type_list || !obj_type_list_len)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    if (!AccessCheck( sd, token, desired, mapping, privs, privs_len, &granted, &allowed ))
        return FALSE;

    for (i = 0; i < obj_type_list_len; i++)
    {
        granted_access_list[i] = allowed ? granted : 0;
        access_status_list[i] = allowed ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
    }
    return TRUE;
}

/******************************************************************************
 * AccessCheckByTypeResultListAndAuditAlarmByHandleW    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH AccessCheckByTypeResultListAndAuditAlarmByHandleW(
    LPCWSTR subsystem, LPVOID handle_id, HANDLE token, LPCWSTR obj_type, LPCWSTR obj_name,
    PSECURITY_DESCRIPTOR sd, PSID principal_sid, DWORD desired, AUDIT_EVENT_TYPE audit_type,
    DWORD flags, POBJECT_TYPE_LIST obj_type_list, DWORD obj_type_list_len,
    PGENERIC_MAPPING mapping, BOOL obj_creation, LPDWORD granted_access_list,
    LPDWORD access_status_list, LPBOOL generate_on_close )
{
    PRIVILEGE_SET privs;
    DWORD privs_len = sizeof(privs);

    TRACE( "(%s, %p, %p, %s, %s, %p, %p, 0x%08lx, %u, 0x%08lx, %p, %lu, %p, %d, %p, %p, %p)\n",
           debugstr_w(subsystem), handle_id, token, debugstr_w(obj_type), debugstr_w(obj_name),
           sd, principal_sid, desired, audit_type, flags, obj_type_list, obj_type_list_len,
           mapping, obj_creation, granted_access_list, access_status_list, generate_on_close );

    if (generate_on_close) *generate_on_close = FALSE;
    return AccessCheckByTypeResultList( sd, principal_sid, token, desired, obj_type_list,
                                        obj_type_list_len, mapping, &privs, &privs_len,
                                        granted_access_list, access_status_list );
}

/******************************************************************************
 * AccessCheckByTypeResultListAndAuditAlarmW    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH AccessCheckByTypeResultListAndAuditAlarmW(
    LPCWSTR subsystem, LPVOID handle_id, LPCWSTR obj_type, LPCWSTR obj_name,
    PSECURITY_DESCRIPTOR sd, PSID principal_sid, DWORD desired, AUDIT_EVENT_TYPE audit_type,
    DWORD flags, POBJECT_TYPE_LIST obj_type_list, DWORD obj_type_list_len,
    PGENERIC_MAPPING mapping, BOOL obj_creation, LPDWORD granted_access_list,
    LPDWORD access_status_list, LPBOOL generate_on_close )
{
    HANDLE token;
    BOOL ret;

    TRACE( "(%s, %p, %s, %s, %p, %p, 0x%08lx, %u, 0x%08lx, %p, %lu, %p, %d, %p, %p, %p)\n",
           debugstr_w(subsystem), handle_id, debugstr_w(obj_type), debugstr_w(obj_name),
           sd, principal_sid, desired, audit_type, flags, obj_type_list, obj_type_list_len,
           mapping, obj_creation, granted_access_list, access_status_list, generate_on_close );

    if (!OpenThreadToken( GetCurrentThread(), TOKEN_QUERY, TRUE, &token ))
    {
        if (GetLastError() != ERROR_NO_TOKEN ||
            !OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token ))
            return FALSE;
    }
    ret = AccessCheckByTypeResultListAndAuditAlarmByHandleW(
        subsystem, handle_id, token, obj_type, obj_name, sd, principal_sid, desired,
        audit_type, flags, obj_type_list, obj_type_list_len, mapping, obj_creation,
        granted_access_list, access_status_list, generate_on_close );
    CloseHandle( token );
    return ret;
}

/******************************************************************************
 * GetSecurityDescriptorRMControl    (kernelbase.@)
 */
DWORD WINAPI DECLSPEC_HOTPATCH GetSecurityDescriptorRMControl( PSECURITY_DESCRIPTOR sd, PUCHAR rm_control )
{
    PISECURITY_DESCRIPTOR isd = sd;

    TRACE( "(%p, %p)\n", sd, rm_control );

    if (!isd || isd->Revision != SECURITY_DESCRIPTOR_REVISION || !(isd->Control & SE_RM_CONTROL_VALID))
    {
        if (rm_control) *rm_control = 0;
        return ERROR_INVALID_DATA;
    }
    if (rm_control) *rm_control = isd->Sbz1;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * SetSecurityDescriptorRMControl    (kernelbase.@)
 */
DWORD WINAPI DECLSPEC_HOTPATCH SetSecurityDescriptorRMControl( PSECURITY_DESCRIPTOR sd, PUCHAR rm_control )
{
    PISECURITY_DESCRIPTOR isd = sd;

    TRACE( "(%p, %p)\n", sd, rm_control );

    if (isd)
    {
        if (rm_control)
        {
            isd->Control |= SE_RM_CONTROL_VALID;
            isd->Sbz1 = *rm_control;
        }
        else
        {
            isd->Control &= ~SE_RM_CONTROL_VALID;
            isd->Sbz1 = 0;
        }
    }
    return ERROR_SUCCESS;
}

/******************************************************************************
 * IsValidRelativeSecurityDescriptor    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH IsValidRelativeSecurityDescriptor( PSECURITY_DESCRIPTOR sd, ULONG len,
                                                                 SECURITY_INFORMATION req_info )
{
    TRACE( "(%p, %lu, 0x%08lx)\n", sd, len, req_info );

    if (!RtlValidRelativeSecurityDescriptor( sd, len, req_info ))
    {
        set_ntstatus( STATUS_INVALID_SECURITY_DESCR );
        return FALSE;
    }
    return TRUE;
}

/******************************************************************************
 * MakeAbsoluteSD2    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH MakeAbsoluteSD2( PSECURITY_DESCRIPTOR sd, LPDWORD buffer_size )
{
    SECURITY_DESCRIPTOR_RELATIVE *rel = sd;
    SECURITY_DESCRIPTOR *abs = sd;
    DWORD needed = sizeof(SECURITY_DESCRIPTOR);
    DWORD owner_off, group_off, sacl_off, dacl_off;
    DWORD tail_end = sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    SIZE_T delta;
    BYTE *base;

    TRACE( "(%p, %p)\n", sd, buffer_size );

    if (!sd || !buffer_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (rel->Revision != SECURITY_DESCRIPTOR_REVISION)
    {
        set_ntstatus( STATUS_UNKNOWN_REVISION );
        return FALSE;
    }
    if (!(rel->Control & SE_SELF_RELATIVE))
    {
        set_ntstatus( STATUS_BAD_DESCRIPTOR_FORMAT );
        return FALSE;
    }

    owner_off = rel->Owner;
    group_off = rel->Group;
    sacl_off = rel->Sacl;
    dacl_off = rel->Dacl;
    base = (BYTE *)sd;

    if (owner_off)
    {
        DWORD end = owner_off + RtlLengthSid( (PSID)(base + owner_off) );
        if (end > tail_end) tail_end = end;
    }
    if (group_off)
    {
        DWORD end = group_off + RtlLengthSid( (PSID)(base + group_off) );
        if (end > tail_end) tail_end = end;
    }
    if (sacl_off)
    {
        DWORD end = sacl_off + ((ACL *)(base + sacl_off))->AclSize;
        if (end > tail_end) tail_end = end;
    }
    if (dacl_off)
    {
        DWORD end = dacl_off + ((ACL *)(base + dacl_off))->AclSize;
        if (end > tail_end) tail_end = end;
    }

    delta = sizeof(SECURITY_DESCRIPTOR) - sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    needed = tail_end + (DWORD)delta;

    if (*buffer_size < needed)
    {
        *buffer_size = needed;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    if (delta && tail_end > sizeof(SECURITY_DESCRIPTOR_RELATIVE))
    {
        memmove( base + sizeof(SECURITY_DESCRIPTOR),
                 base + sizeof(SECURITY_DESCRIPTOR_RELATIVE),
                 tail_end - sizeof(SECURITY_DESCRIPTOR_RELATIVE) );
    }

    abs->Control &= ~SE_SELF_RELATIVE;
    abs->Owner = owner_off ? (PSID)(base + owner_off + delta) : NULL;
    abs->Group = group_off ? (PSID)(base + group_off + delta) : NULL;
    abs->Sacl = sacl_off ? (PACL)(base + sacl_off + delta) : NULL;
    abs->Dacl = dacl_off ? (PACL)(base + dacl_off + delta) : NULL;
    *buffer_size = needed;
    return TRUE;
}

#ifndef ATTRIBUTE_SECURITY_INFORMATION
#define ATTRIBUTE_SECURITY_INFORMATION 0x00000020
#endif
#ifndef SCOPE_SECURITY_INFORMATION
#define SCOPE_SECURITY_INFORMATION 0x00000040
#endif
#ifndef PROCESS_TRUST_LABEL_SECURITY_INFORMATION
#define PROCESS_TRUST_LABEL_SECURITY_INFORMATION 0x00000080
#endif
#ifndef ACCESS_FILTER_SECURITY_INFORMATION
#define ACCESS_FILTER_SECURITY_INFORMATION 0x00000100
#endif
#ifndef BACKUP_SECURITY_INFORMATION
#define BACKUP_SECURITY_INFORMATION 0x00010000
#endif
#ifndef UNPROTECTED_SACL_SECURITY_INFORMATION
#define UNPROTECTED_SACL_SECURITY_INFORMATION 0x10000000
#endif
#ifndef PROTECTED_SACL_SECURITY_INFORMATION
#define PROTECTED_SACL_SECURITY_INFORMATION 0x40000000
#endif

/******************************************************************************
 * QuerySecurityAccessMask    (kernelbase.@)
 */
void WINAPI DECLSPEC_HOTPATCH QuerySecurityAccessMask( SECURITY_INFORMATION info, LPDWORD desired_access )
{
    DWORD mask = 0;

    TRACE( "(0x%08lx, %p)\n", info, desired_access );

    if (!desired_access) return;

    if (info & BACKUP_SECURITY_INFORMATION)
        mask |= ACCESS_SYSTEM_SECURITY | READ_CONTROL;
    if (info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION |
                LABEL_SECURITY_INFORMATION | ATTRIBUTE_SECURITY_INFORMATION | SCOPE_SECURITY_INFORMATION |
                PROCESS_TRUST_LABEL_SECURITY_INFORMATION | ACCESS_FILTER_SECURITY_INFORMATION))
        mask |= READ_CONTROL;
    if (info & SACL_SECURITY_INFORMATION)
        mask |= ACCESS_SYSTEM_SECURITY;

    *desired_access = mask;
}

/******************************************************************************
 * SetSecurityAccessMask    (kernelbase.@)
 */
void WINAPI DECLSPEC_HOTPATCH SetSecurityAccessMask( SECURITY_INFORMATION info, LPDWORD desired_access )
{
    DWORD mask = 0;

    TRACE( "(0x%08lx, %p)\n", info, desired_access );

    if (!desired_access) return;

    if (info & BACKUP_SECURITY_INFORMATION)
        mask |= ACCESS_SYSTEM_SECURITY | WRITE_OWNER | WRITE_DAC;
    if (info & (OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION))
        mask |= WRITE_OWNER;
    if (info & (DACL_SECURITY_INFORMATION | ATTRIBUTE_SECURITY_INFORMATION |
                PROCESS_TRUST_LABEL_SECURITY_INFORMATION | ACCESS_FILTER_SECURITY_INFORMATION))
        mask |= WRITE_DAC;
    if (info & (SACL_SECURITY_INFORMATION | SCOPE_SECURITY_INFORMATION))
        mask |= ACCESS_SYSTEM_SECURITY;
    if ((info & (SACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION | ATTRIBUTE_SECURITY_INFORMATION |
                 SCOPE_SECURITY_INFORMATION | PROCESS_TRUST_LABEL_SECURITY_INFORMATION |
                 ACCESS_FILTER_SECURITY_INFORMATION)) &&
        (info & (PROTECTED_SACL_SECURITY_INFORMATION | UNPROTECTED_SACL_SECURITY_INFORMATION)))
        mask |= ACCESS_SYSTEM_SECURITY;

    *desired_access = mask;
}

/******************************************************************************
 * CheckTokenCapability    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH CheckTokenCapability( HANDLE token, PSID capability_sid, PBOOL has_capability )
{
    TRACE( "(%p, %p, %p)\n", token, capability_sid, has_capability );

    if (!capability_sid || !has_capability || !IsValidSid( capability_sid ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return CheckTokenMembership( token, capability_sid, has_capability );
}

/******************************************************************************
 * CheckTokenMembershipEx    (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH CheckTokenMembershipEx( HANDLE token, PSID sid, DWORD flags, PBOOL is_member )
{
    TRACE( "(%p, %p, 0x%08lx, %p)\n", token, sid, flags, is_member );

    if (!sid || !is_member || (flags & ~1)) /* CTMF_INCLUDE_APPCONTAINER */
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return CheckTokenMembership( token, sid, is_member );
}

/******************************************************************************
 * AddResourceAttributeAce    (kernelbase.@)
 */
BOOL WINAPI AddResourceAttributeAce( PACL acl, DWORD ace_revision, DWORD ace_flags, DWORD access_mask,
                                     PSID sid, void *attribute_info, PDWORD return_length )
{
    TRACE( "(%p, %lu, 0x%08lx, 0x%08lx, %p, %p, %p)\n",
           acl, ace_revision, ace_flags, access_mask, sid, attribute_info, return_length );

    if (!acl || !sid || !IsValidSid( sid ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (return_length) *return_length = 0;
    return TRUE;
}

/******************************************************************************
 * AddScopedPolicyIDAce    (kernelbase.@)
 */
BOOL WINAPI AddScopedPolicyIDAce( PACL acl, DWORD ace_revision, DWORD ace_flags, DWORD access_mask, PSID sid )
{
    TRACE( "(%p, %lu, 0x%08lx, 0x%08lx, %p)\n", acl, ace_revision, ace_flags, access_mask, sid );

    if (!acl || !sid || !IsValidSid( sid ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return AddAccessAllowedAceEx( acl, ace_revision, ace_flags, access_mask, sid );
}

/******************************************************************************
 * GetAppContainerAce    (kernelbase.@)
 */
BOOL WINAPI GetAppContainerAce( PACL acl, DWORD start_index, PVOID *app_container_ace, DWORD *ace_index )
{
    TRACE( "(%p, %lu, %p, %p)\n", acl, start_index, app_container_ace, ace_index );

    if (!acl || !app_container_ace)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *app_container_ace = NULL;
    if (ace_index) *ace_index = 0;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

/******************************************************************************
 * GetAppContainerNamedObjectPath    (kernelbase.@)
 */
BOOL WINAPI GetAppContainerNamedObjectPath( HANDLE token, PSID app_container_sid, ULONG path_len,
                                            LPWSTR path, PULONG ret_len )
{
    TRACE( "(%p, %p, %lu, %p, %p)\n", token, app_container_sid, path_len, path, ret_len );

    if (!ret_len)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *ret_len = 0;
    if (path && path_len) path[0] = 0;
    return TRUE;
}

/******************************************************************************
 * GetCachedSigningLevel    (kernelbase.@)
 */
BOOL WINAPI GetCachedSigningLevel( HANDLE file, PULONG flags, PULONG signing_level, PUCHAR thumbprint,
                                   PULONG thumbprint_size, PULONG thumbprint_algo )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n",
           file, flags, signing_level, thumbprint, thumbprint_size, thumbprint_algo );

    if (!file || file == INVALID_HANDLE_VALUE)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    if (flags) *flags = 0;
    if (signing_level) *signing_level = 0;
    if (thumbprint_size) *thumbprint_size = 0;
    if (thumbprint_algo) *thumbprint_algo = 0;
    return TRUE;
}

/******************************************************************************
 * CreatePrivateNamespaceW    (kernelbase.@)
 */
HANDLE WINAPI CreatePrivateNamespaceW( LPSECURITY_ATTRIBUTES sa, LPVOID boundary, LPCWSTR alias_prefix )
{
    HANDLE root, handle = NULL;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING nameW;
    NTSTATUS status;

    TRACE( "(%p, %p, %s)\n", sa, boundary, debugstr_w(alias_prefix) );

    if (!boundary || !alias_prefix || !*alias_prefix || wcschr( alias_prefix, '\\' ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    status = BaseGetNamedObjectDirectory( &root );
    if (!set_ntstatus( status )) return NULL;

    RtlInitUnicodeString( &nameW, alias_prefix );
    InitializeObjectAttributes( &attr, &nameW,
                                OBJ_CASE_INSENSITIVE | ((sa && sa->bInheritHandle) ? OBJ_INHERIT : 0),
                                root, sa ? sa->lpSecurityDescriptor : NULL );
    status = NtCreateDirectoryObject( &handle, DIRECTORY_ALL_ACCESS, &attr );
    if (!set_ntstatus( status )) return NULL;
    return handle;
}

/******************************************************************************
 * OpenPrivateNamespaceW    (kernelbase.@)
 */
HANDLE WINAPI OpenPrivateNamespaceW( LPVOID boundary, LPCWSTR alias_prefix )
{
    HANDLE root, handle = NULL;
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING nameW;
    NTSTATUS status;

    TRACE( "(%p, %s)\n", boundary, debugstr_w(alias_prefix) );

    if (!boundary || !alias_prefix || !*alias_prefix || wcschr( alias_prefix, '\\' ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    status = BaseGetNamedObjectDirectory( &root );
    if (!set_ntstatus( status )) return NULL;

    RtlInitUnicodeString( &nameW, alias_prefix );
    InitializeObjectAttributes( &attr, &nameW, OBJ_CASE_INSENSITIVE, root, NULL );
    status = NtOpenDirectoryObject( &handle, DIRECTORY_ALL_ACCESS, &attr );
    if (status == STATUS_OBJECT_NAME_NOT_FOUND)
    {
        SetLastError( ERROR_PATH_NOT_FOUND );
        return NULL;
    }
    if (!set_ntstatus( status )) return NULL;
    return handle;
}

/******************************************************************************
 * ClosePrivateNamespace    (kernelbase.@)
 */
BOOLEAN WINAPI ClosePrivateNamespace( HANDLE handle, ULONG flags )
{
    TRACE( "(%p, 0x%08lx)\n", handle, flags );
    if (!handle || handle == INVALID_HANDLE_VALUE)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    return set_ntstatus( NtClose( handle ));
}

/******************************************************************************
 * AddSIDToBoundaryDescriptor    (kernelbase.@)
 */
BOOL WINAPI AddSIDToBoundaryDescriptor( HANDLE *descriptor, PSID required_sid )
{
    TRACE( "(%p, %p)\n", descriptor, required_sid );

    if (!descriptor || !*descriptor || !required_sid || !IsValidSid( required_sid ))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

/******************************************************************************
 * DeleteBoundaryDescriptor    (kernelbase.@)
 */
void WINAPI DeleteBoundaryDescriptor( HANDLE descriptor )
{
    TRACE( "(%p)\n", descriptor );
    if (descriptor) RtlFreeHeap( GetProcessHeap(), 0, descriptor );
}

/******************************************************************************
 * AppContainerFreeMemory    (kernelbase.@)
 */
void WINAPI AppContainerFreeMemory( void *ptr )
{
    if (ptr) RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

/******************************************************************************
 * AppContainerDeriveSidFromMoniker    (kernelbase.@)
 */
HRESULT WINAPI AppContainerDeriveSidFromMoniker( LPCWSTR moniker, PSID *sid_out )
{
    SID_IDENTIFIER_AUTHORITY auth = { SECURITY_APP_PACKAGE_AUTHORITY };
    DWORD hash[7] = { 0 };
    const WCHAR *p;
    DWORD h = 0x811c9dc5;
    int i;
    PSID sid;

    TRACE( "(%s, %p)\n", debugstr_w(moniker), sid_out );

    if (!moniker || !*moniker || !sid_out) return E_INVALIDARG;
    *sid_out = NULL;

    for (p = moniker; *p; p++)
    {
        WCHAR ch = RtlDowncaseUnicodeChar( *p );
        h ^= ch;
        h *= 0x01000193;
    }
    for (i = 0; i < 7; i++)
    {
        h ^= (DWORD)(i + 1) * 0x9e3779b9;
        h = (h << 13) | (h >> 19);
        hash[i] = h;
    }

    sid = RtlAllocateHeap( GetProcessHeap(), 0, RtlLengthRequiredSid( 8 ) );
    if (!sid) return E_OUTOFMEMORY;
    RtlInitializeSid( sid, &auth, 8 );
    *RtlSubAuthoritySid( sid, 0 ) = SECURITY_APP_PACKAGE_BASE_RID;
    for (i = 0; i < 7; i++)
        *RtlSubAuthoritySid( sid, i + 1 ) = hash[i];
    *sid_out = sid;
    return S_OK;
}

/******************************************************************************
 * AppContainerLookupMoniker    (kernelbase.@)
 */
HRESULT WINAPI AppContainerLookupMoniker( PSID sid, LPWSTR *moniker_out )
{
    TRACE( "(%p, %p)\n", sid, moniker_out );
    if (!sid || !moniker_out) return E_INVALIDARG;
    *moniker_out = NULL;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

/******************************************************************************
 * AppContainerLookupDisplayNameMrtReference    (kernelbase.@)
 */
HRESULT WINAPI AppContainerLookupDisplayNameMrtReference( PSID sid, LPWSTR *display_name )
{
    TRACE( "(%p, %p)\n", sid, display_name );
    if (!sid || !display_name) return E_INVALIDARG;
    *display_name = NULL;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

/******************************************************************************
 * AppContainerRegisterSid    (kernelbase.@)
 */
HRESULT WINAPI AppContainerRegisterSid( PSID sid, LPCWSTR moniker, LPCWSTR display_name )
{
    TRACE( "(%p, %s, %s)\n", sid, debugstr_w(moniker), debugstr_w(display_name) );
    if (!sid || !moniker) return E_INVALIDARG;
    return S_OK;
}

/******************************************************************************
 * AppContainerUnregisterSid    (kernelbase.@)
 */
HRESULT WINAPI AppContainerUnregisterSid( PSID sid )
{
    TRACE( "(%p)\n", sid );
    if (!sid) return E_INVALIDARG;
    return S_OK;
}

/******************************************************************************
 * CreateAppContainerToken    (kernelbase.@)
 */
BOOL WINAPI CreateAppContainerToken( HANDLE token, void *caps, PHANDLE new_token )
{
    TRACE( "(%p, %p, %p)\n", token, caps, new_token );

    if (!new_token)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return DuplicateTokenEx( token ? token : GetCurrentProcessToken(), MAXIMUM_ALLOWED,
                             NULL, SecurityImpersonation, TokenPrimary, new_token );
}

/******************************************************************************
 * QueryProtectedPolicy    (kernelbase.@)
 */
BOOL WINAPI QueryProtectedPolicy( const GUID *policy_guid, PULONG_PTR policy_value )
{
    TRACE( "(%s, %p)\n", debugstr_guid(policy_guid), policy_value );

    if (!policy_guid || !policy_value)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *policy_value = 0;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

/******************************************************************************
 * SetProtectedPolicy    (kernelbase.@)
 */
BOOL WINAPI SetProtectedPolicy( const GUID *policy_guid, ULONG_PTR policy_value, PULONG_PTR old_value )
{
    TRACE( "(%s, %Ix, %p)\n", debugstr_guid(policy_guid), policy_value, old_value );

    if (!policy_guid)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (old_value) *old_value = 0;
    return TRUE;
}

/***********************************************************************
 *           AppSilo / EDP / WDAG / ELAM / Attestation APIs
 */
BOOL WINAPI CreateAppSiloToken( HANDLE base_token, const void *silo_info, HANDLE *new_token )
{
    TRACE( "(%p, %p, %p)\n", base_token, silo_info, new_token );
    if (new_token) *new_token = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI GetIsEdpEnabled( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI GetIsWdagEnabled( void )
{
    TRACE( "()\n" );
    return FALSE;
}

NTSTATUS WINAPI SubscribeEdpEnabledStateChange( void *callback, void *context, void **subscription )
{
    TRACE( "(%p, %p, %p)\n", callback, context, subscription );
    if (subscription) *subscription = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI UnsubscribeEdpEnabledStateChange( void *subscription )
{
    TRACE( "(%p)\n", subscription );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SubscribeWdagEnabledStateChange( void *callback, void *context, void **subscription )
{
    TRACE( "(%p, %p, %p)\n", callback, context, subscription );
    if (subscription) *subscription = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI UnsubscribeWdagEnabledStateChange( void *subscription )
{
    TRACE( "(%p)\n", subscription );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI GetRuntimeAttestationReport( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6 );
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI InstallELAMCertificateInfo( HANDLE elam_file )
{
    TRACE( "(%p)\n", elam_file );
    if (!elam_file || elam_file == INVALID_HANDLE_VALUE)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           Directory Services (Ds*) Extension Stubs
 */
DWORD WINAPI DsBindWithSpnExW( LPCWSTR dc_name, LPCWSTR dns_domain, HANDLE auth_ident,
                               LPCWSTR spn, DWORD flags, HANDLE *ds_handle )
{
    TRACE( "(%s, %s, %p, %s, %#lx, %p)\n", debugstr_w(dc_name), debugstr_w(dns_domain),
           auth_ident, debugstr_w(spn), flags, ds_handle );
    if (ds_handle) *ds_handle = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DsCrackNamesW( HANDLE ds_handle, DWORD flags, DWORD offered, DWORD desired,
                            DWORD count, const WCHAR **names, void **result )
{
    TRACE( "(%p, %#lx, %lu, %lu, %lu, %p, %p)\n", ds_handle, flags, offered, desired, count, names, result );
    if (result) *result = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

void WINAPI DsFreeDomainControllerInfoW( DWORD info_level, DWORD count, void *info )
{
    TRACE( "(%lu, %lu, %p)\n", info_level, count, info );
}

void WINAPI DsFreeNameResultW( void *result )
{
    TRACE( "(%p)\n", result );
}

void WINAPI DsFreeNgcKey( void *key )
{
    TRACE( "(%p)\n", key );
}

void WINAPI DsFreePasswordCredentials( HANDLE auth_ident )
{
    TRACE( "(%p)\n", auth_ident );
}

DWORD WINAPI DsGetDomainControllerInfoW( HANDLE ds_handle, LPCWSTR domain_name, DWORD info_level,
                                         DWORD *count, void **info )
{
    TRACE( "(%p, %s, %lu, %p, %p)\n", ds_handle, debugstr_w(domain_name), info_level, count, info );
    if (count) *count = 0;
    if (info) *info = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DsMakePasswordCredentialsW( LPCWSTR user, LPCWSTR domain, LPCWSTR password, HANDLE *auth_ident )
{
    TRACE( "(%s, %s, %p, %p)\n", debugstr_w(user), debugstr_w(domain), password, auth_ident );
    if (auth_ident) *auth_ident = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DsReadNgcKeyW( HANDLE ds_handle, LPCWSTR target, void **key, DWORD *key_len )
{
    TRACE( "(%p, %s, %p, %p)\n", ds_handle, debugstr_w(target), key, key_len );
    if (key) *key = NULL;
    if (key_len) *key_len = 0;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DsUnBindW( HANDLE *ds_handle )
{
    TRACE( "(%p)\n", ds_handle );
    if (ds_handle) *ds_handle = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsWriteNgcKeyW( HANDLE ds_handle, LPCWSTR target, const void *key, DWORD key_len )
{
    TRACE( "(%p, %s, %p, %lu)\n", ds_handle, debugstr_w(target), key, key_len );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ERROR_PROC_NOT_FOUND;
}

/***********************************************************************
 *           Group Policy (*Internal) Extension Stubs
 */
BOOL WINAPI AreThereVisibleLogoffScriptsInternal( BOOL *visible )
{
    TRACE( "(%p)\n", visible );
    if (visible) *visible = FALSE;
    return FALSE;
}

BOOL WINAPI AreThereVisibleShutdownScriptsInternal( BOOL *visible )
{
    TRACE( "(%p)\n", visible );
    if (visible) *visible = FALSE;
    return FALSE;
}

HANDLE WINAPI EnterCriticalPolicySectionInternal( BOOL machine )
{
    TRACE( "(%u)\n", machine );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return NULL;
}

DWORD WINAPI ForceSyncFgPolicyInternal( LPCWSTR user_sid )
{
    TRACE( "(%s)\n", debugstr_w(user_sid) );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI FreeGPOListInternalA( void *gpo_list )
{
    TRACE( "(%p)\n", gpo_list );
    return TRUE;
}

BOOL WINAPI FreeGPOListInternalW( void *gpo_list )
{
    TRACE( "(%p)\n", gpo_list );
    return TRUE;
}

DWORD WINAPI GenerateGPNotificationInternal( BOOL machine, LPCWSTR domain, DWORD flags )
{
    TRACE( "(%u, %s, %#lx)\n", machine, debugstr_w(domain), flags );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetAppliedGPOListInternalA( DWORD flags, LPCSTR machine, PSID sid, GUID *ext_guid, void **gpo_list )
{
    TRACE( "(%#lx, %s, %p, %s, %p)\n", flags, debugstr_a(machine), sid, debugstr_guid(ext_guid), gpo_list );
    if (gpo_list) *gpo_list = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetAppliedGPOListInternalW( DWORD flags, LPCWSTR machine, PSID sid, GUID *ext_guid, void **gpo_list )
{
    TRACE( "(%#lx, %s, %p, %s, %p)\n", flags, debugstr_w(machine), sid, debugstr_guid(ext_guid), gpo_list );
    if (gpo_list) *gpo_list = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI GetGPOListInternalA( HANDLE token, LPCSTR name, LPCSTR host, LPCSTR dc, DWORD flags, void **gpo_list )
{
    TRACE( "(%p, %s, %s, %s, %#lx, %p)\n", token, debugstr_a(name), debugstr_a(host), debugstr_a(dc), flags, gpo_list );
    if (gpo_list) *gpo_list = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI GetGPOListInternalW( HANDLE token, LPCWSTR name, LPCWSTR host, LPCWSTR dc, DWORD flags, void **gpo_list )
{
    TRACE( "(%p, %s, %s, %s, %#lx, %p)\n", token, debugstr_w(name), debugstr_w(host), debugstr_w(dc), flags, gpo_list );
    if (gpo_list) *gpo_list = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

DWORD WINAPI GetNextFgPolicyRefreshInfoInternal( LPCWSTR user_sid, void *info )
{
    TRACE( "(%s, %p)\n", debugstr_w(user_sid), info );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetPreviousFgPolicyRefreshInfoInternal( LPCWSTR user_sid, void *info )
{
    TRACE( "(%s, %p)\n", debugstr_w(user_sid), info );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI HasPolicyForegroundProcessingCompletedInternal( BOOL machine, HANDLE token, DWORD flags,
                                                            BOOL *completed, void *reason )
{
    TRACE( "(%u, %p, %#lx, %p, %p)\n", machine, token, flags, completed, reason );
    if (completed) *completed = TRUE;
    return ERROR_SUCCESS;
}

BOOL WINAPI IsSyncForegroundPolicyRefresh( BOOL machine, HANDLE token, DWORD flags )
{
    TRACE( "(%u, %p, %#lx)\n", machine, token, flags );
    return FALSE;
}

BOOL WINAPI LeaveCriticalPolicySectionInternal( HANDLE section )
{
    TRACE( "(%p)\n", section );
    return TRUE;
}

BOOL WINAPI RefreshPolicyExInternal( BOOL machine, DWORD options )
{
    TRACE( "(%u, %#lx)\n", machine, options );
    return TRUE;
}

BOOL WINAPI RefreshPolicyInternal( BOOL machine )
{
    TRACE( "(%u)\n", machine );
    return TRUE;
}

BOOL WINAPI RegisterGPNotificationInternal( HANDLE event, BOOL machine )
{
    TRACE( "(%p, %u)\n", event, machine );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI RsopLoggingEnabledInternal( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI UnregisterGPNotificationInternal( HANDLE event )
{
    TRACE( "(%p)\n", event );
    return TRUE;
}

DWORD WINAPI WaitForMachinePolicyForegroundProcessingInternal( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DWORD WINAPI WaitForUserPolicyForegroundProcessingInternal( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}
