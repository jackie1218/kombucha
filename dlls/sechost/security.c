/*
 * Security API
 *
 * Copyright 2003 CodeWeavers Inc. (Ulrich Czekalla)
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

#include <assert.h>
#include <stdarg.h>

#define WINADVAPI
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "sddl.h"
#include "iads.h"
#include "ntsecapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(security);

static const struct
{
    WCHAR str[3];
    DWORD value;
}
ace_rights[] =
{
    { L"GA", GENERIC_ALL },
    { L"GR", GENERIC_READ },
    { L"GW", GENERIC_WRITE },
    { L"GX", GENERIC_EXECUTE },

    { L"RC", READ_CONTROL },
    { L"SD", DELETE },
    { L"WD", WRITE_DAC },
    { L"WO", WRITE_OWNER },

    { L"RP", ADS_RIGHT_DS_READ_PROP },
    { L"WP", ADS_RIGHT_DS_WRITE_PROP },
    { L"CC", ADS_RIGHT_DS_CREATE_CHILD },
    { L"DC", ADS_RIGHT_DS_DELETE_CHILD },
    { L"LC", ADS_RIGHT_ACTRL_DS_LIST },
    { L"SW", ADS_RIGHT_DS_SELF },
    { L"LO", ADS_RIGHT_DS_LIST_OBJECT },
    { L"DT", ADS_RIGHT_DS_DELETE_TREE },
    { L"CR", ADS_RIGHT_DS_CONTROL_ACCESS },

    { L"FA", FILE_ALL_ACCESS },
    { L"FR", FILE_GENERIC_READ },
    { L"FW", FILE_GENERIC_WRITE },
    { L"FX", FILE_GENERIC_EXECUTE },

    { L"KA", KEY_ALL_ACCESS },
    { L"KR", KEY_READ },
    { L"KW", KEY_WRITE },
    { L"KX", KEY_EXECUTE },

    { L"NR", SYSTEM_MANDATORY_LABEL_NO_READ_UP },
    { L"NW", SYSTEM_MANDATORY_LABEL_NO_WRITE_UP },
    { L"NX", SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP },
};

struct max_sid
{
    /* same fields as struct _SID */
    BYTE Revision;
    BYTE SubAuthorityCount;
    SID_IDENTIFIER_AUTHORITY IdentifierAuthority;
    DWORD SubAuthority[SID_MAX_SUB_AUTHORITIES];
};

static const struct
{
    WCHAR str[2];
    WELL_KNOWN_SID_TYPE Type;
    struct max_sid sid;
}
well_known_sids[] =
{
    { {0,0}, WinNullSid, { SID_REVISION, 1, { SECURITY_NULL_SID_AUTHORITY }, { SECURITY_NULL_RID } } },
    { {'W','D'}, WinWorldSid, { SID_REVISION, 1, { SECURITY_WORLD_SID_AUTHORITY }, { SECURITY_WORLD_RID } } },
    { {0,0}, WinLocalSid, { SID_REVISION, 1, { SECURITY_LOCAL_SID_AUTHORITY }, { SECURITY_LOCAL_RID } } },
    { {'C','O'}, WinCreatorOwnerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_RID } } },
    { {'C','G'}, WinCreatorGroupSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_GROUP_RID } } },
    { {'O','W'}, WinCreatorOwnerRightsSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_RIGHTS_RID } } },
    { {0,0}, WinCreatorOwnerServerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_OWNER_SERVER_RID } } },
    { {0,0}, WinCreatorGroupServerSid, { SID_REVISION, 1, { SECURITY_CREATOR_SID_AUTHORITY }, { SECURITY_CREATOR_GROUP_SERVER_RID } } },
    { {0,0}, WinNtAuthoritySid, { SID_REVISION, 0, { SECURITY_NT_AUTHORITY }, { SECURITY_NULL_RID } } },
    { {0,0}, WinDialupSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_DIALUP_RID } } },
    { {'N','U'}, WinNetworkSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_NETWORK_RID } } },
    { {0,0}, WinBatchSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_BATCH_RID } } },
    { {'I','U'}, WinInteractiveSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_INTERACTIVE_RID } } },
    { {'S','U'}, WinServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_SERVICE_RID } } },
    { {'A','N'}, WinAnonymousSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_ANONYMOUS_LOGON_RID } } },
    { {0,0}, WinProxySid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_PROXY_RID } } },
    { {'E','D'}, WinEnterpriseControllersSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_ENTERPRISE_CONTROLLERS_RID } } },
    { {'P','S'}, WinSelfSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_PRINCIPAL_SELF_RID } } },
    { {'A','U'}, WinAuthenticatedUserSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_AUTHENTICATED_USER_RID } } },
    { {'R','C'}, WinRestrictedCodeSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_RESTRICTED_CODE_RID } } },
    { {0,0}, WinTerminalServerSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_TERMINAL_SERVER_RID } } },
    { {0,0}, WinRemoteLogonIdSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_REMOTE_LOGON_RID } } },
    { {0,0}, WinLogonIdsSid, { SID_REVISION, SECURITY_LOGON_IDS_RID_COUNT, { SECURITY_NT_AUTHORITY }, { SECURITY_LOGON_IDS_RID } } },
    { {'S','Y'}, WinLocalSystemSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_LOCAL_SYSTEM_RID } } },
    { {'L','S'}, WinLocalServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_LOCAL_SERVICE_RID } } },
    { {'N','S'}, WinNetworkServiceSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_NETWORK_SERVICE_RID } } },
    { {0,0}, WinBuiltinDomainSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID } } },
    { {'B','A'}, WinBuiltinAdministratorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS } } },
    { {'B','U'}, WinBuiltinUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_USERS } } },
    { {'B','G'}, WinBuiltinGuestsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_GUESTS } } },
    { {'P','U'}, WinBuiltinPowerUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_POWER_USERS } } },
    { {'A','O'}, WinBuiltinAccountOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ACCOUNT_OPS } } },
    { {'S','O'}, WinBuiltinSystemOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_SYSTEM_OPS } } },
    { {'P','O'}, WinBuiltinPrintOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PRINT_OPS } } },
    { {'B','O'}, WinBuiltinBackupOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_BACKUP_OPS } } },
    { {'R','E'}, WinBuiltinReplicatorSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REPLICATOR } } },
    { {'R','U'}, WinBuiltinPreWindows2000CompatibleAccessSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_PREW2KCOMPACCESS } } },
    { {'R','D'}, WinBuiltinRemoteDesktopUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_REMOTE_DESKTOP_USERS } } },
    { {'N','O'}, WinBuiltinNetworkConfigurationOperatorsSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_NETWORK_CONFIGURATION_OPS } } },
    { {0,0}, WinNTLMAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_NTLM_RID } } },
    { {0,0}, WinDigestAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_DIGEST_RID } } },
    { {0,0}, WinSChannelAuthenticationSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_PACKAGE_BASE_RID, SECURITY_PACKAGE_SCHANNEL_RID } } },
    { {0,0}, WinThisOrganizationSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_THIS_ORGANIZATION_RID } } },
    { {0,0}, WinOtherOrganizationSid, { SID_REVISION, 1, { SECURITY_NT_AUTHORITY }, { SECURITY_OTHER_ORGANIZATION_RID } } },
    { {0,0}, WinBuiltinIncomingForestTrustBuildersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_INCOMING_FOREST_TRUST_BUILDERS  } } },
    { {0,0}, WinBuiltinPerfMonitoringUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_MONITORING_USERS } } },
    { {0,0}, WinBuiltinPerfLoggingUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_LOGGING_USERS } } },
    { {0,0}, WinBuiltinAuthorizationAccessSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_AUTHORIZATIONACCESS } } },
    { {0,0}, WinBuiltinTerminalServerLicenseServersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_TS_LICENSE_SERVERS } } },
    { {0,0}, WinBuiltinDCOMUsersSid, { SID_REVISION, 2, { SECURITY_NT_AUTHORITY }, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_DCOM_USERS } } },
    { {'L','W'}, WinLowLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_LOW_RID} } },
    { {'M','E'}, WinMediumLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_MEDIUM_RID } } },
    { {'H','I'}, WinHighLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_HIGH_RID } } },
    { {'S','I'}, WinSystemLabelSid, { SID_REVISION, 1, { SECURITY_MANDATORY_LABEL_AUTHORITY}, { SECURITY_MANDATORY_SYSTEM_RID } } },
    { {'A','C'}, WinBuiltinAnyPackageSid, { SID_REVISION, 2, { SECURITY_APP_PACKAGE_AUTHORITY }, { SECURITY_APP_PACKAGE_BASE_RID, SECURITY_BUILTIN_PACKAGE_ANY_PACKAGE } } },
};

/* these SIDs must be constructed as relative to some domain - only the RID is well-known */
static const struct
{
    WCHAR str[2];
    WELL_KNOWN_SID_TYPE type;
    DWORD rid;
}
well_known_rids[] =
{
    { {'L','A'}, WinAccountAdministratorSid,    DOMAIN_USER_RID_ADMIN },
    { {'L','G'}, WinAccountGuestSid,            DOMAIN_USER_RID_GUEST },
    { {0,0},     WinAccountKrbtgtSid,           DOMAIN_USER_RID_KRBTGT },
    { {'D','A'}, WinAccountDomainAdminsSid,     DOMAIN_GROUP_RID_ADMINS },
    { {'D','U'}, WinAccountDomainUsersSid,      DOMAIN_GROUP_RID_USERS },
    { {'D','G'}, WinAccountDomainGuestsSid,     DOMAIN_GROUP_RID_GUESTS },
    { {'D','C'}, WinAccountComputersSid,        DOMAIN_GROUP_RID_COMPUTERS },
    { {'D','D'}, WinAccountControllersSid,      DOMAIN_GROUP_RID_CONTROLLERS },
    { {'C','A'}, WinAccountCertAdminsSid,       DOMAIN_GROUP_RID_CERT_ADMINS },
    { {'S','A'}, WinAccountSchemaAdminsSid,     DOMAIN_GROUP_RID_SCHEMA_ADMINS },
    { {'E','A'}, WinAccountEnterpriseAdminsSid, DOMAIN_GROUP_RID_ENTERPRISE_ADMINS },
    { {'P','A'}, WinAccountPolicyAdminsSid,     DOMAIN_GROUP_RID_POLICY_ADMINS },
    { {'R','S'}, WinAccountRasAndIasServersSid, DOMAIN_ALIAS_RID_RAS_SERVERS },
};


static void print_string(const WCHAR *string, int cch, WCHAR **pwptr, ULONG *plen)
{
    if (cch == -1)
        cch = wcslen(string);

    if (plen)
        *plen += cch;

    if (pwptr)
    {
        memcpy(*pwptr, string, sizeof(WCHAR)*cch);
        *pwptr += cch;
    }
}

static BOOL print_sid_numeric(PSID psid, WCHAR **pwptr, ULONG *plen)
{
    DWORD i;
    WCHAR buf[26];
    SID *pisid = psid;

    if( !IsValidSid( psid ) || pisid->Revision != SDDL_REVISION)
    {
        SetLastError(ERROR_INVALID_SID);
        return FALSE;
    }

    if (pisid->IdentifierAuthority.Value[0] ||
     pisid->IdentifierAuthority.Value[1])
    {
        FIXME("not matching MS' bugs\n");
        SetLastError(ERROR_INVALID_SID);
        return FALSE;
    }

    swprintf( buf, ARRAY_SIZE(buf), L"S-%u-%u", pisid->Revision, MAKELONG(
            MAKEWORD( pisid->IdentifierAuthority.Value[5], pisid->IdentifierAuthority.Value[4] ),
            MAKEWORD( pisid->IdentifierAuthority.Value[3], pisid->IdentifierAuthority.Value[2] )
            ) );
    print_string(buf, -1, pwptr, plen);

    for( i=0; i<pisid->SubAuthorityCount; i++ )
    {
        swprintf( buf, ARRAY_SIZE(buf), L"-%u", pisid->SubAuthority[i] );
        print_string(buf, -1, pwptr, plen);
    }
    return TRUE;
}

/******************************************************************************
 *     ConvertSidToStringSidW   (sechost.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH ConvertSidToStringSidW( PSID sid, WCHAR **pstr )
{
    DWORD len = 0;
    WCHAR *wstr, *wptr;

    TRACE("%p %p\n", sid, pstr );

    len = 0;
    if (!print_sid_numeric( sid, NULL, &len ))
        return FALSE;
    wstr = wptr = LocalAlloc( 0, (len + 1) * sizeof(WCHAR) );
    print_sid_numeric( sid, &wptr, NULL );
    *wptr = 0;

    *pstr = wstr;
    return TRUE;
}

static BOOL print_sid(PSID psid, WCHAR **pwptr, ULONG *plen)
{
    size_t i;
    for (i = 0; i < ARRAY_SIZE(well_known_sids); i++)
    {
        if (well_known_sids[i].str[0] && EqualSid(psid, (PSID)&well_known_sids[i].sid.Revision))
        {
            print_string(well_known_sids[i].str, 2, pwptr, plen);
            return TRUE;
        }
    }

    return print_sid_numeric(psid, pwptr, plen);
}

static void print_rights(DWORD mask, WCHAR **pwptr, ULONG *plen)
{
    static const WCHAR *bit_names[32] =
    {
            L"CC",  /*  0 */
            L"DC",
            L"LC",
            L"SW",
            L"RP",  /*  4 */
            L"WP",
            L"DT",
            L"LO",
            L"CR",  /*  8 */
            NULL,
            NULL,
            NULL,
            NULL,   /* 12 */
            NULL,
            NULL,
            NULL,
            L"SD",  /* 16 */
            L"RC",
            L"WD",
            L"WO",
            NULL,   /* 20 */
            NULL,
            NULL,
            NULL,
            NULL,   /* 24 */
            NULL,
            NULL,
            NULL,
            L"GA",  /* 28 */
            L"GX",
            L"GW",
            L"GR",
    };

    WCHAR buf[15];
    size_t i;

    if (mask == 0)
        return;

    /* first check if the right have name */
    for (i = 0; i < ARRAY_SIZE(ace_rights); i++)
    {
        if (mask == ace_rights[i].value)
        {
            print_string(ace_rights[i].str, -1, pwptr, plen);
            return;
        }
    }

    /* then check if it can be built from bit names */
    for (i = 0; i < 32; i++)
    {
        if ((mask & (1 << i)) && !bit_names[i])
        {
            /* can't be built from bit names */
            swprintf(buf, ARRAY_SIZE(buf), L"0x%x", mask);
            print_string(buf, -1, pwptr, plen);
            return;
        }
    }

    /* build from bit names */
    for (i = 0; i < 32; i++)
        if (mask & (1 << i))
            print_string(bit_names[i], -1, pwptr, plen);
}

static inline BOOL is_object_ace(BYTE type)
{
    switch (type)
    {
    case ACCESS_ALLOWED_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_OBJECT_ACE_TYPE:
    case ACCESS_AUDIT_OBJECT_ACE_TYPE:
    case ACCESS_ALARM_OBJECT_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE:
    case SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE:
    case SYSTEM_ALARM_CALLBACK_OBJECT_ACE_TYPE:
        return TRUE;

    default:
        return FALSE;
    }
}

static BOOL print_ace(void *pace, WCHAR **pwptr, ULONG *plen)
{
    ACCESS_ALLOWED_ACE *piace; /* all the supported ACEs have the same memory layout */
    DWORD *sid_start;

    piace = pace;

    if (piace->Header.AceType > ACCESS_MAX_MS_V5_ACE_TYPE || piace->Header.AceSize < sizeof(ACCESS_ALLOWED_ACE))
    {
        SetLastError(ERROR_INVALID_ACL);
        return FALSE;
    }

    print_string(L"(", -1, pwptr, plen);
    switch (piace->Header.AceType)
    {
        case ACCESS_ALLOWED_ACE_TYPE:
            print_string(L"A", -1, pwptr, plen);
            break;
        case ACCESS_DENIED_ACE_TYPE:
            print_string(L"D", -1, pwptr, plen);
            break;
        case SYSTEM_AUDIT_ACE_TYPE:
            print_string(L"AU", -1, pwptr, plen);
            break;
        case SYSTEM_ALARM_ACE_TYPE:
            print_string(L"AL", -1, pwptr, plen);
            break;
    }
    print_string(L";", -1, pwptr, plen);

    if (piace->Header.AceFlags & OBJECT_INHERIT_ACE)
        print_string(L"OI", -1, pwptr, plen);
    if (piace->Header.AceFlags & CONTAINER_INHERIT_ACE)
        print_string(L"CI", -1, pwptr, plen);
    if (piace->Header.AceFlags & NO_PROPAGATE_INHERIT_ACE)
        print_string(L"NP", -1, pwptr, plen);
    if (piace->Header.AceFlags & INHERIT_ONLY_ACE)
        print_string(L"IO", -1, pwptr, plen);
    if (piace->Header.AceFlags & INHERITED_ACE)
        print_string(L"ID", -1, pwptr, plen);
    if (piace->Header.AceFlags & SUCCESSFUL_ACCESS_ACE_FLAG)
        print_string(L"SA", -1, pwptr, plen);
    if (piace->Header.AceFlags & FAILED_ACCESS_ACE_FLAG)
        print_string(L"FA", -1, pwptr, plen);
    print_string(L";", -1, pwptr, plen);
    print_rights(piace->Mask, pwptr, plen);
    print_string(L";", -1, pwptr, plen);
    sid_start = &piace->SidStart;
    if (is_object_ace(piace->Header.AceType))
    {
        ACCESS_ALLOWED_OBJECT_ACE *objace = pace;

        sid_start++; /* Flags */
        if (objace->Flags & ACE_OBJECT_TYPE_PRESENT)
            sid_start += sizeof(GUID) / sizeof(*sid_start); /* ObjectType */
        if (objace->Flags & ACE_INHERITED_OBJECT_TYPE_PRESENT)
            sid_start += sizeof(GUID) / sizeof(*sid_start); /* InheritedObjectType */
    }
    /* objects not supported */
    print_string(L";", -1, pwptr, plen);
    /* objects not supported */
    print_string(L";", -1, pwptr, plen);
    if (!print_sid(sid_start, pwptr, plen))
        return FALSE;
    print_string(L")", -1, pwptr, plen);
    return TRUE;
}

static BOOL print_acl(ACL *pacl, WCHAR **pwptr, ULONG *plen, SECURITY_DESCRIPTOR_CONTROL control)
{
    WORD count;
    UINT i;

    if (control & SE_DACL_PROTECTED)
        print_string(L"P", -1, pwptr, plen);
    if (control & SE_DACL_AUTO_INHERIT_REQ)
        print_string(L"AR", -1, pwptr, plen);
    if (control & SE_DACL_AUTO_INHERITED)
        print_string(L"AI", -1, pwptr, plen);

    if (pacl == NULL)
        return TRUE;

    if (!IsValidAcl(pacl))
        return FALSE;

    count = pacl->AceCount;
    for (i = 0; i < count; i++)
    {
        void *ace;
        if (!GetAce(pacl, i, &ace))
            return FALSE;
        if (!print_ace(ace, pwptr, plen))
            return FALSE;
    }

    return TRUE;
}

static BOOL print_owner(PSECURITY_DESCRIPTOR sd, WCHAR **pwptr, ULONG *plen)
{
    BOOL defaulted;
    PSID psid;

    if (!GetSecurityDescriptorOwner(sd, &psid, &defaulted))
        return FALSE;

    if (psid == NULL)
        return TRUE;

    print_string(L"O:", -1, pwptr, plen);
    if (!print_sid(psid, pwptr, plen))
        return FALSE;
    return TRUE;
}

static BOOL print_group(PSECURITY_DESCRIPTOR sd, WCHAR **pwptr, ULONG *plen)
{
    BOOL defaulted;
    PSID psid;

    if (!GetSecurityDescriptorGroup(sd, &psid, &defaulted))
        return FALSE;

    if (psid == NULL)
        return TRUE;

    print_string(L"G:", -1, pwptr, plen);
    if (!print_sid(psid, pwptr, plen))
        return FALSE;
    return TRUE;
}

static BOOL print_dacl(PSECURITY_DESCRIPTOR sd, WCHAR **pwptr, ULONG *plen)
{
    SECURITY_DESCRIPTOR_CONTROL control;
    BOOL present, defaulted;
    DWORD revision;
    ACL *pacl;

    if (!GetSecurityDescriptorDacl(sd, &present, &pacl, &defaulted))
        return FALSE;

    if (!GetSecurityDescriptorControl(sd, &control, &revision))
        return FALSE;

    if (!present)
        return TRUE;

    print_string(L"D:", -1, pwptr, plen);
    if (!print_acl(pacl, pwptr, plen, control))
        return FALSE;
    return TRUE;
}

static BOOL print_sacl(PSECURITY_DESCRIPTOR sd, WCHAR **pwptr, ULONG *plen)
{
    SECURITY_DESCRIPTOR_CONTROL control;
    BOOL present, defaulted;
    DWORD revision;
    ACL *pacl;

    if (!GetSecurityDescriptorSacl(sd, &present, &pacl, &defaulted))
        return FALSE;

    if (!GetSecurityDescriptorControl(sd, &control, &revision))
        return FALSE;

    if (!present)
        return TRUE;

    print_string(L"S:", -1, pwptr, plen);
    if (!print_acl(pacl, pwptr, plen, control))
        return FALSE;
    return TRUE;
}

/******************************************************************************
 *     ConvertSecurityDescriptorToStringSecurityDescriptorW   (sechost.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH ConvertSecurityDescriptorToStringSecurityDescriptorW( PSECURITY_DESCRIPTOR sd,
        DWORD revision, SECURITY_INFORMATION flags, WCHAR **string, ULONG *ret_len )
{
    ULONG len = 0;
    WCHAR *wptr, *wstr;

    if (revision != SDDL_REVISION_1)
    {
        ERR("Unhandled SDDL revision %ld\n", revision);
        SetLastError( ERROR_UNKNOWN_REVISION );
        return FALSE;
    }

    if ((flags & OWNER_SECURITY_INFORMATION) && !print_owner(sd, NULL, &len))
        return FALSE;
    if ((flags & GROUP_SECURITY_INFORMATION) && !print_group(sd, NULL, &len))
        return FALSE;
    if ((flags & DACL_SECURITY_INFORMATION) && !print_dacl(sd, NULL, &len))
        return FALSE;
    if ((flags & SACL_SECURITY_INFORMATION) && !print_sacl(sd, NULL, &len))
        return FALSE;

    wstr = wptr = LocalAlloc( 0, (len + 1) * sizeof(WCHAR) );
    if ((flags & OWNER_SECURITY_INFORMATION) && !print_owner(sd, &wptr, NULL))
    {
        LocalFree(wstr);
        return FALSE;
    }
    if ((flags & GROUP_SECURITY_INFORMATION) && !print_group(sd, &wptr, NULL))
    {
        LocalFree(wstr);
        return FALSE;
    }
    if ((flags & DACL_SECURITY_INFORMATION) && !print_dacl(sd, &wptr, NULL))
    {
        LocalFree(wstr);
        return FALSE;
    }
    if ((flags & SACL_SECURITY_INFORMATION) && !print_sacl(sd, &wptr, NULL))
    {
        LocalFree(wstr);
        return FALSE;
    }
    *wptr = 0;

    TRACE("ret: %s, %ld\n", wine_dbgstr_w(wstr), len);
    *string = wstr;
    if (ret_len) *ret_len = wcslen(*string) + 1;
    return TRUE;
}

static BOOL get_computer_sid( PSID sid )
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

static BOOL parse_token( const WCHAR *string, const WCHAR **end, DWORD *result )
{
    if (string[0] == '0' && (string[1] == 'X' || string[1] == 'x'))
    {
        /* hexadecimal */
        *result = wcstoul( string + 2, (WCHAR**)&string, 16 );
        if (*string == '-')
            string++;
        *end = string;
        return TRUE;
    }
    else if (iswdigit(string[0]) || string[0] == '-')
    {
        *result = wcstoul( string, (WCHAR**)&string, 10 );
        if (*string == '-')
            string++;
        *end = string;
        return TRUE;
    }

    *result = 0;
    *end = string;
    return FALSE;
}

static DWORD get_sid_size( const WCHAR *string, const WCHAR **end )
{
    if ((string[0] == 'S' || string[0] == 's') && string[1] == '-') /* S-R-I(-S)+ */
    {
        int token_count = 0;
        DWORD value;

        string += 2;

        while (parse_token( string, &string, &value ))
            token_count++;

        if (end)
            *end = string;

        if (token_count >= 3)
            return GetSidLengthRequired( token_count - 2 );
    }
    else /* String constant format  - Only available in winxp and above */
    {
        unsigned int i;

        if (end)
            *end = string + 2;

        for (i = 0; i < ARRAY_SIZE(well_known_sids); i++)
        {
            if (!wcsnicmp( well_known_sids[i].str, string, 2 ))
                return GetSidLengthRequired( well_known_sids[i].sid.SubAuthorityCount );
        }

        for (i = 0; i < ARRAY_SIZE(well_known_rids); i++)
        {
            if (!wcsnicmp( well_known_rids[i].str, string, 2 ))
            {
                struct max_sid local;
                get_computer_sid(&local);
                return GetSidLengthRequired( *GetSidSubAuthorityCount(&local) + 1 );
            }
        }
    }

    return GetSidLengthRequired( 0 );
}

static BOOL parse_sid( const WCHAR *string, const WCHAR **end, SID *pisid, DWORD *size )
{
    while (*string == ' ')
        string++;

    if (!string[0] || !string[1])
    {
        SetLastError( ERROR_INVALID_SID );
        return FALSE;
    }

    *size = get_sid_size( string, end );
    if (!pisid) /* Simply compute the size */
        return TRUE;

    if ((string[0] == 'S' || string[0] == 's') && string[1] == '-') /* S-R-I-S-S */
    {
        DWORD i = 0, identAuth;
        DWORD csubauth = ((*size - GetSidLengthRequired(0)) / sizeof(DWORD));
        DWORD token;

        string += 2; /* Advance to Revision */
        parse_token( string, &string, &token );
        pisid->Revision = token;

        if (pisid->Revision != SDDL_REVISION)
        {
            TRACE("Revision %d is unknown\n", pisid->Revision);
            SetLastError( ERROR_INVALID_SID );
            return FALSE;
        }
        if (csubauth == 0)
        {
            TRACE("SubAuthorityCount is 0\n");
            SetLastError( ERROR_INVALID_SID );
            return FALSE;
        }

        pisid->SubAuthorityCount = csubauth;

        /* MS' implementation can't handle values greater than 2^32 - 1, so
         * we don't either; assume most significant bytes are always 0
         */
        pisid->IdentifierAuthority.Value[0] = 0;
        pisid->IdentifierAuthority.Value[1] = 0;
        parse_token( string, &string, &identAuth );
        pisid->IdentifierAuthority.Value[5] = identAuth & 0xff;
        pisid->IdentifierAuthority.Value[4] = (identAuth & 0xff00) >> 8;
        pisid->IdentifierAuthority.Value[3] = (identAuth & 0xff0000) >> 16;
        pisid->IdentifierAuthority.Value[2] = (identAuth & 0xff000000) >> 24;

        while (parse_token( string, &string, &token ))
        {
            pisid->SubAuthority[i++] = token;
        }

        if (i != pisid->SubAuthorityCount)
        {
            SetLastError( ERROR_INVALID_SID );
            return FALSE;
        }

        if (end)
            assert(*end == string);

        return TRUE;
    }
    else /* String constant format  - Only available in winxp and above */
    {
        unsigned int i;
        pisid->Revision = SDDL_REVISION;

        for (i = 0; i < ARRAY_SIZE(well_known_sids); i++)
        {
            if (!wcsnicmp(well_known_sids[i].str, string, 2))
            {
                DWORD j;
                pisid->SubAuthorityCount = well_known_sids[i].sid.SubAuthorityCount;
                pisid->IdentifierAuthority = well_known_sids[i].sid.IdentifierAuthority;
                for (j = 0; j < well_known_sids[i].sid.SubAuthorityCount; j++)
                    pisid->SubAuthority[j] = well_known_sids[i].sid.SubAuthority[j];
                return TRUE;
            }
        }

        for (i = 0; i < ARRAY_SIZE(well_known_rids); i++)
        {
            if (!wcsnicmp(well_known_rids[i].str, string, 2))
            {
                get_computer_sid(pisid);
                pisid->SubAuthority[pisid->SubAuthorityCount] = well_known_rids[i].rid;
                pisid->SubAuthorityCount++;
                return TRUE;
            }
        }

        FIXME("String constant not supported: %s\n", debugstr_wn(string, 2));
        SetLastError( ERROR_INVALID_SID );
        return FALSE;
    }
}

/******************************************************************************
 *     ConvertStringSidToSidW   (sechost.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH ConvertStringSidToSidW( const WCHAR *string, PSID *sid )
{
    DWORD size;
    const WCHAR *string_end;

    TRACE("%s, %p\n", debugstr_w(string), sid);

    if (GetVersion() & 0x80000000)
    {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }

    if (!string || !sid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!parse_sid( string, &string_end, NULL, &size ))
        return FALSE;

    if (*string_end)
    {
        SetLastError(ERROR_INVALID_SID);
        return FALSE;
    }

    *sid = LocalAlloc( 0, size );

    if (!parse_sid( string, NULL, *sid, &size ))
    {
        LocalFree( *sid );
        return FALSE;
    }
    return TRUE;
}

static DWORD parse_acl_flags( const WCHAR **string_ptr )
{
    DWORD flags = 0;
    const WCHAR *string = *string_ptr;

    while (*string && *string != '(')
    {
        if (*string == 'P')
        {
            flags |= SE_DACL_PROTECTED;
        }
        else if (*string == 'A')
        {
            string++;
            if (*string == 'R')
                flags |= SE_DACL_AUTO_INHERIT_REQ;
            else if (*string == 'I')
                flags |= SE_DACL_AUTO_INHERITED;
        }
        string++;
    }

    *string_ptr = string;
    return flags;
}

static BYTE parse_ace_type( const WCHAR **string_ptr )
{
    static const struct
    {
        const WCHAR *str;
        DWORD value;
    }
    ace_types[] =
    {
        { L"AL", SYSTEM_ALARM_ACE_TYPE },
        { L"AU", SYSTEM_AUDIT_ACE_TYPE },
        { L"A",  ACCESS_ALLOWED_ACE_TYPE },
        { L"D",  ACCESS_DENIED_ACE_TYPE },
        { L"ML", SYSTEM_MANDATORY_LABEL_ACE_TYPE },
        /*
        { ACCESS_ALLOWED_OBJECT_ACE_TYPE },
        { ACCESS_DENIED_OBJECT_ACE_TYPE },
        { SYSTEM_ALARM_OBJECT_ACE_TYPE },
        { SYSTEM_AUDIT_OBJECT_ACE_TYPE },
        */
    };

    const WCHAR *string = *string_ptr;
    unsigned int i;

    while (*string == ' ')
        string++;

    for (i = 0; i < ARRAY_SIZE(ace_types); ++i)
    {
        size_t len = wcslen( ace_types[i].str );
        if (!wcsncmp( string, ace_types[i].str, len ))
        {
            *string_ptr = string + len;
            return ace_types[i].value;
        }
    }
    return 0;
}

static DWORD parse_ace_flag( const WCHAR *string )
{
    static const struct
    {
        WCHAR str[3];
        DWORD value;
    }
    ace_flags[] =
    {
        { L"CI", CONTAINER_INHERIT_ACE },
        { L"FA", FAILED_ACCESS_ACE_FLAG },
        { L"ID", INHERITED_ACE },
        { L"IO", INHERIT_ONLY_ACE },
        { L"NP", NO_PROPAGATE_INHERIT_ACE },
        { L"OI", OBJECT_INHERIT_ACE },
        { L"SA", SUCCESSFUL_ACCESS_ACE_FLAG },
    };

    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(ace_flags); ++i)
    {
        if (!wcsncmp( string, ace_flags[i].str, 2 ))
            return ace_flags[i].value;
    }
    return 0;
}

static DWORD parse_ace_right( const WCHAR **string_ptr )
{
    const WCHAR *string = *string_ptr;
    unsigned int i;

    if (iswdigit( string[0] ))
        return wcstoul( string, (WCHAR **)string_ptr, 0 );

    for (i = 0; i < ARRAY_SIZE(ace_rights); ++i)
    {
        if (!wcsncmp( string, ace_rights[i].str, 2 ))
        {
            *string_ptr += 2;
            return ace_rights[i].value;
        }
    }
    return 0;
}

static BYTE parse_ace_flags( const WCHAR **string_ptr )
{
    const WCHAR *string = *string_ptr;
    BYTE flags = 0;

    while (*string == ' ')
        string++;

    while (*string != ';')
    {
        DWORD flag = parse_ace_flag( string );
        if (!flag) return 0;
        flags |= flag;
        string += 2;
    }

    *string_ptr = string;
    return flags;
}

static DWORD parse_ace_rights( const WCHAR **string_ptr )
{
    DWORD rights = 0;
    const WCHAR *string = *string_ptr;

    while (*string == ' ')
        string++;

    while (*string != ';')
    {
        DWORD right = parse_ace_right( &string );
        if (!right) return 0;
        rights |= right;
    }

    *string_ptr = string;
    return rights;
}

static BOOL parse_acl( const WCHAR *string, DWORD *flags, ACL *acl, DWORD *ret_size )
{
    DWORD val;
    DWORD sidlen;
    DWORD length = sizeof(ACL);
    DWORD acesize = 0;
    DWORD acecount = 0;
    ACCESS_ALLOWED_ACE *ace = NULL; /* pointer to current ACE */

    TRACE("%s\n", debugstr_w(string));

    if (acl) /* ace is only useful if we're setting values */
        ace = (ACCESS_ALLOWED_ACE *)(acl + 1);

    /* Parse ACL flags */
    *flags = parse_acl_flags( &string );

    /* Parse ACE */
    while (*string == '(')
    {
        string++;

        /* Parse ACE type */
        val = parse_ace_type( &string );
        if (ace)
            ace->Header.AceType = val;
        if (*string != ';')
        {
            SetLastError( RPC_S_INVALID_STRING_UUID );
            return FALSE;
        }
        string++;

        /* Parse ACE flags */
        val = parse_ace_flags( &string );
        if (ace)
            ace->Header.AceFlags = val;
        if (*string != ';')
            goto err;
        string++;

        /* Parse ACE rights */
        val = parse_ace_rights( &string );
        if (ace)
            ace->Mask = val;
        if (*string != ';')
            goto err;
        string++;

        /* Parse ACE object guid */
        while (*string == ' ')
            string++;
        if (*string != ';')
        {
            FIXME("Support for *_OBJECT_ACE_TYPE not implemented\n");
            goto err;
        }
        string++;

        /* Parse ACE inherit object guid */
        while (*string == ' ')
            string++;
        if (*string != ';')
        {
            FIXME("Support for *_OBJECT_ACE_TYPE not implemented\n");
            goto err;
        }
        string++;

        /* Parse ACE account sid */
        if (!parse_sid( string, &string, ace ? (SID *)&ace->SidStart : NULL, &sidlen ))
            goto err;

        while (*string == ' ')
            string++;

        if (*string != ')')
            goto err;
        string++;

        while (*string == ' ')
            string++;

        acesize = sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD) + sidlen;
        length += acesize;
        if (ace)
        {
            ace->Header.AceSize = acesize;
            ace = (ACCESS_ALLOWED_ACE *)((BYTE *)ace + acesize);
        }
        acecount++;
    }

    *ret_size = length;

    if (length > 0xffff)
    {
        ERR("ACL too large\n");
        goto err;
    }

    if (acl)
    {
        acl->AclRevision = ACL_REVISION;
        acl->Sbz1 = 0;
        acl->AclSize = length;
        acl->AceCount = acecount;
        acl->Sbz2 = 0;
    }
    return TRUE;

err:
    SetLastError( ERROR_INVALID_ACL );
    WARN("Invalid ACE string format\n");
    return FALSE;
}

static BOOL parse_sd( const WCHAR *string, SECURITY_DESCRIPTOR_RELATIVE *sd, DWORD *size)
{
    BOOL ret = FALSE;
    WCHAR toktype;
    WCHAR *tok;
    const WCHAR *lptoken;
    BYTE *next = NULL;
    DWORD len;

    *size = sizeof(SECURITY_DESCRIPTOR_RELATIVE);

    tok = malloc( (wcslen(string) + 1) * sizeof(WCHAR) );
    if (!tok)
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    if (sd)
        next = (BYTE *)(sd + 1);

    while (*string == ' ')
        string++;

    while (*string)
    {
        toktype = *string;

        /* Expect char identifier followed by ':' */
        string++;
        if (*string != ':')
        {
            SetLastError( ERROR_INVALID_PARAMETER );
            goto out;
        }
        string++;

        /* Extract token */
        lptoken = string;
        while (*lptoken && *lptoken != ':')
            lptoken++;

        if (*lptoken)
            lptoken--;

        len = lptoken - string;
        memcpy( tok, string, len * sizeof(WCHAR) );
        tok[len] = 0;

        switch (toktype)
        {
            case 'O':
            {
                DWORD bytes;

                if (!parse_sid( tok, NULL, (SID *)next, &bytes ))
                    goto out;

                if (sd)
                {
                    sd->Owner = next - (BYTE *)sd;
                    next += bytes; /* Advance to next token */
                }

                *size += bytes;

                break;
            }

            case 'G':
            {
                DWORD bytes;

                if (!parse_sid( tok, NULL, (SID *)next, &bytes ))
                    goto out;

                if (sd)
                {
                    sd->Group = next - (BYTE *)sd;
                    next += bytes; /* Advance to next token */
                }

                *size += bytes;

                break;
            }

            case 'D':
            {
                DWORD flags;
                DWORD bytes;

                if (!parse_acl( tok, &flags, (ACL *)next, &bytes ))
                    goto out;

                if (sd)
                {
                    sd->Control |= SE_DACL_PRESENT | flags;
                    sd->Dacl = next - (BYTE *)sd;
                    next += bytes; /* Advance to next token */
                }

                *size += bytes;

                break;
            }

            case 'S':
            {
                DWORD flags;
                DWORD bytes;

                if (!parse_acl( tok, &flags, (ACL *)next, &bytes ))
                    goto out;

                if (sd)
                {
                    sd->Control |= SE_SACL_PRESENT | flags;
                    sd->Sacl = next - (BYTE *)sd;
                    next += bytes; /* Advance to next token */
                }

                *size += bytes;

                break;
            }

            default:
                FIXME("Unknown token\n");
                SetLastError( ERROR_INVALID_PARAMETER );
                goto out;
        }

        string = lptoken;
    }

    ret = TRUE;

out:
    free(tok);
    return ret;
}

/******************************************************************************
 *     ConvertStringSecurityDescriptorToSecurityDescriptorW   (sechost.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH ConvertStringSecurityDescriptorToSecurityDescriptorW(
        const WCHAR *string, DWORD revision, PSECURITY_DESCRIPTOR *sd, ULONG *ret_size )
{
    DWORD size;
    SECURITY_DESCRIPTOR *psd;

    TRACE("%s, %lu, %p, %p\n", debugstr_w(string), revision, sd, ret_size);

    if (GetVersion() & 0x80000000)
    {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }
    if (!string || !sd)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (revision != SID_REVISION)
    {
        SetLastError(ERROR_UNKNOWN_REVISION);
        return FALSE;
    }

    /* Compute security descriptor length */
    if (!parse_sd( string, NULL, &size ))
        return FALSE;

    psd = *sd = LocalAlloc( GMEM_ZEROINIT, size );
    if (!psd)
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }

    psd->Revision = SID_REVISION;
    psd->Control |= SE_SELF_RELATIVE;

    if (!parse_sd( string, (SECURITY_DESCRIPTOR_RELATIVE *)psd, &size ))
    {
        LocalFree(psd);
        return FALSE;
    }

    if (ret_size) *ret_size = size;
    return TRUE;
}

/* Capability check APIs */
BOOL WINAPI CapabilityCheck( HANDLE token, const WCHAR *capability_name, BOOL *has_capability )
{
    TRACE("%p, %s, %p\n", token, debugstr_w(capability_name), has_capability);

    if (!capability_name || !capability_name[0] || !has_capability)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    *has_capability = TRUE;
    return TRUE;
}

BOOL WINAPI CapabilityCheckForSingleSessionSku( HANDLE token, const WCHAR *capability_name, BOOL *has_capability )
{
    return CapabilityCheck( token, capability_name, has_capability );
}

DWORD WINAPI RpcClientCapabilityCheck( const WCHAR *capability_name )
{
    TRACE("%s\n", debugstr_w(capability_name));
    if (!capability_name || !capability_name[0]) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/* Audit policy APIs */
void WINAPI AuditFree( void *buffer )
{
    LocalFree( buffer );
}

BOOL WINAPI AuditEnumerateCategories( GUID **categories, ULONG *count )
{
    FIXME("%p, %p: stub\n", categories, count);
    if (!categories || !count)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *categories = NULL;
    *count = 0;
    return TRUE;
}

BOOL WINAPI AuditEnumerateSubCategories( const GUID *category, BOOLEAN retrieve_all, GUID **subcategories, ULONG *count )
{
    FIXME("%s, %u, %p, %p: stub\n", debugstr_guid(category), retrieve_all, subcategories, count);
    if (!subcategories || !count)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *subcategories = NULL;
    *count = 0;
    return TRUE;
}

BOOL WINAPI AuditEnumeratePerUserPolicy( void **handles )
{
    FIXME("%p: stub\n", handles);
    if (!handles)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *handles = NULL;
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI AuditLookupCategoryNameW( const GUID *category, WCHAR **name )
{
    FIXME("%s, %p: stub\n", debugstr_guid(category), name);
    if (!category || !name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *name = NULL;
    SetLastError( ERROR_FILE_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI AuditLookupSubCategoryNameW( const GUID *subcategory, WCHAR **name )
{
    FIXME("%s, %p: stub\n", debugstr_guid(subcategory), name);
    if (!subcategory || !name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *name = NULL;
    SetLastError( ERROR_FILE_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI AuditSetSystemPolicy( void *policy, ULONG count )
{
    FIXME("%p, %lu: stub\n", policy, count);
    if (!policy || !count)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI AuditQueryPerUserPolicy( const PSID sid, const GUID *subcategories, ULONG count, void **policy )
{
    FIXME("%p, %p, %lu, %p: stub\n", sid, subcategories, count, policy);
    if (policy) *policy = NULL;
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI AuditSetPerUserPolicy( const PSID sid, void *policy, ULONG count )
{
    FIXME("%p, %p, %lu: stub\n", sid, policy, count);
    if (!sid || !policy || !count)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI AuditComputeEffectivePolicyBySid( const PSID sid, const GUID *subcategories, ULONG count, void **policy )
{
    FIXME("%p, %p, %lu, %p: stub\n", sid, subcategories, count, policy);
    if (policy) *policy = NULL;
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI AuditQueryGlobalSaclW( const WCHAR *object_type, PACL *acl )
{
    FIXME("%s, %p: stub\n", debugstr_w(object_type), acl);
    if (!object_type || !acl)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *acl = NULL;
    return TRUE;
}

BOOL WINAPI AuditSetGlobalSaclW( const WCHAR *object_type, PACL acl )
{
    FIXME("%s, %p: stub\n", debugstr_w(object_type), acl);
    if (!object_type)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI AuditQuerySecurity( SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR *sd )
{
    FIXME("%#lx, %p: stub\n", info, sd);
    if (!sd)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *sd = NULL;
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI AuditSetSecurity( SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR sd )
{
    FIXME("%#lx, %p: stub\n", info, sd);
    if (!sd)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    return TRUE;
}

/* SDDL domain / conditional ACE / sharing SD helpers */
BOOL WINAPI ConvertStringSDToSDDomainW( PSID domain_sid, PSID root_domain_sid, const WCHAR *str_sd,
                                        DWORD revision, PSECURITY_DESCRIPTOR *sd, ULONG *ret_size )
{
    TRACE("%p, %p, %s, %lu, %p, %p\n", domain_sid, root_domain_sid, debugstr_w(str_sd), revision, sd, ret_size);
    return ConvertStringSecurityDescriptorToSecurityDescriptorW( str_sd, revision, sd, ret_size );
}

BOOL WINAPI ConvertStringSDToSDDomainA( PSID domain_sid, PSID root_domain_sid, const char *str_sd,
                                        DWORD revision, PSECURITY_DESCRIPTOR *sd, ULONG *ret_size )
{
    WCHAR *str_w;
    DWORD len;
    BOOL ret;

    TRACE("%p, %p, %s, %lu, %p, %p\n", domain_sid, root_domain_sid, debugstr_a(str_sd), revision, sd, ret_size);
    if (!str_sd)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    len = MultiByteToWideChar( CP_ACP, 0, str_sd, -1, NULL, 0 );
    if (!(str_w = malloc( len * sizeof(WCHAR) )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    MultiByteToWideChar( CP_ACP, 0, str_sd, -1, str_w, len );
    ret = ConvertStringSecurityDescriptorToSecurityDescriptorW( str_w, revision, sd, ret_size );
    free( str_w );
    return ret;
}

BOOL WINAPI ConvertStringSDToSDRootDomainW( PSID root_domain_sid, const WCHAR *str_sd, DWORD revision,
                                            PSECURITY_DESCRIPTOR *sd, ULONG *ret_size )
{
    TRACE("%p, %s, %lu, %p, %p\n", root_domain_sid, debugstr_w(str_sd), revision, sd, ret_size);
    return ConvertStringSecurityDescriptorToSecurityDescriptorW( str_sd, revision, sd, ret_size );
}

BOOL WINAPI ConvertSDToStringSDRootDomainW( PSID root_domain_sid, PSECURITY_DESCRIPTOR sd, DWORD revision,
                                            SECURITY_INFORMATION sec_info, WCHAR **str_sd, ULONG *str_len )
{
    TRACE("%p, %p, %lu, %#lx, %p, %p\n", root_domain_sid, sd, revision, sec_info, str_sd, str_len);
    return ConvertSecurityDescriptorToStringSecurityDescriptorW( sd, revision, sec_info, str_sd, str_len );
}

BOOL WINAPI BuildSecurityDescriptorForSharingAccess( void *a1, void *a2, PSECURITY_DESCRIPTOR *sd, ULONG *len )
{
    FIXME("%p, %p, %p, %p: stub\n", a1, a2, sd, len);
    if (sd) *sd = NULL;
    if (len) *len = 0;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI BuildSecurityDescriptorForSharingAccessEx( void *a1, void *a2, DWORD a3, PSECURITY_DESCRIPTOR *sd, ULONG *len )
{
    FIXME("%p, %p, %#lx, %p, %p: stub\n", a1, a2, a3, sd, len);
    if (sd) *sd = NULL;
    if (len) *len = 0;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

NTSTATUS WINAPI QueryTransientObjectSecurityDescriptor( ULONG obj_type, const WCHAR *obj_name, PSECURITY_DESCRIPTOR *sd )
{
    FIXME("%lu, %s, %p: stub\n", obj_type, debugstr_w(obj_name), sd);
    if (sd) *sd = NULL;
    return STATUS_NOT_SUPPORTED;
}

void WINAPI FreeTransientObjectSecurityDescriptor( PSECURITY_DESCRIPTOR sd )
{
    LocalFree( sd );
}

/* Conditional ACE / SDDL helper exports */
DWORD WINAPI DecodeAttributeName( const WCHAR *encoded, ULONG len, WCHAR **decoded )
{
    FIXME("%s, %lu, %p: stub\n", debugstr_w(encoded), len, decoded);
    if (decoded) *decoded = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EncodeAttributeName( const WCHAR *name, ULONG len, WCHAR **encoded )
{
    FIXME("%s, %lu, %p: stub\n", debugstr_w(name), len, encoded);
    if (encoded) *encoded = NULL;
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI GetCharFromDigit( BYTE digit, WCHAR *ch )
{
    if (!ch || digit > 15) return FALSE;
    *ch = (digit < 10) ? ('0' + digit) : ('A' + (digit - 10));
    return TRUE;
}

BOOL WINAPI GetDigitFromChar( WCHAR ch, BYTE *digit )
{
    if (!digit) return FALSE;
    if (ch >= '0' && ch <= '9') { *digit = (BYTE)(ch - '0'); return TRUE; }
    if (ch >= 'a' && ch <= 'f') { *digit = (BYTE)(ch - 'a' + 10); return TRUE; }
    if (ch >= 'A' && ch <= 'F') { *digit = (BYTE)(ch - 'A' + 10); return TRUE; }
    return FALSE;
}

BOOL WINAPI IsArrayType( BYTE op_type )
{
    return op_type == 0x10;
}

BOOL WINAPI IsValueSizeFixed( BYTE op_type )
{
    return op_type >= 0x01 && op_type <= 0x04;
}

DWORD WINAPI GetOperatorCodeAtIndex( ULONG idx )
{
    FIXME("%lu: stub\n", idx);
    return 0;
}

ULONG WINAPI GetOperatorIndexByToken( BYTE token )
{
    FIXME("%#x: stub\n", token);
    return 0xffffffff;
}

BOOL WINAPI GetOperatorUnaryAtIndex( ULONG idx )
{
    FIXME("%lu: stub\n", idx);
    return FALSE;
}

void WINAPI FreeOperandValue( void *val )
{
    LocalFree( val );
}

DWORD WINAPI GetOperandValue( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9 )
{
    FIXME("stub\n");
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetPrintableOperandValue( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8 )
{
    FIXME("stub\n");
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI LocalGetConditionForString( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9 )
{
    FIXME("stub\n");
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI LocalGetReferencedTokenTypesForCondition( void *cond, ULONG len, ULONG *flags )
{
    FIXME("%p, %lu, %p: stub\n", cond, len, flags);
    if (flags) *flags = 0;
    return TRUE;
}

BOOL WINAPI LocalGetStringForCondition( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7 )
{
    FIXME("stub\n");
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI LocalGetSidForString( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8 )
{
    FIXME("stub\n");
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

BOOL WINAPI LocalGetStringForRelativeAttribute( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7 )
{
    FIXME("stub\n");
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

/* Account lookup local helpers */
BOOL WINAPI LookupAccountNameLocalA( LPCSTR account_name, PSID sid, LPDWORD sid_len,
                                     LPSTR domain_name, LPDWORD domain_len, PSID_NAME_USE use )
{
    typedef BOOL (WINAPI *fn_t)(LPCSTR, LPCSTR, PSID, LPDWORD, LPSTR, LPDWORD, PSID_NAME_USE);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LookupAccountNameA" ) : NULL;
    if (!fn) { SetLastError( ERROR_CALL_NOT_IMPLEMENTED ); return FALSE; }
    return fn( NULL, account_name, sid, sid_len, domain_name, domain_len, use );
}

BOOL WINAPI LookupAccountNameLocalW( LPCWSTR account_name, PSID sid, LPDWORD sid_len,
                                     LPWSTR domain_name, LPDWORD domain_len, PSID_NAME_USE use )
{
    typedef BOOL (WINAPI *fn_t)(LPCWSTR, LPCWSTR, PSID, LPDWORD, LPWSTR, LPDWORD, PSID_NAME_USE);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LookupAccountNameW" ) : NULL;
    if (!fn) { SetLastError( ERROR_CALL_NOT_IMPLEMENTED ); return FALSE; }
    return fn( NULL, account_name, sid, sid_len, domain_name, domain_len, use );
}

/* LSA Lookup & Secret APIs */
NTSTATUS WINAPI LsaLookupOpenLocalPolicy( PLSA_OBJECT_ATTRIBUTES attrs, ACCESS_MASK access, PLSA_HANDLE handle )
{
    typedef NTSTATUS (WINAPI *fn_t)(PLSA_UNICODE_STRING, PLSA_OBJECT_ATTRIBUTES, ACCESS_MASK, PLSA_HANDLE);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaOpenPolicy" ) : NULL;
    if (!fn) return STATUS_NOT_IMPLEMENTED;
    return fn( NULL, attrs, access, handle );
}

NTSTATUS WINAPI LsaLookupClose( LSA_HANDLE handle )
{
    typedef NTSTATUS (WINAPI *fn_t)(LSA_HANDLE);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaClose" ) : NULL;
    if (!fn) return STATUS_SUCCESS;
    return fn( handle );
}

NTSTATUS WINAPI LsaLookupFreeMemory( void *buf )
{
    typedef NTSTATUS (WINAPI *fn_t)(void *);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaFreeMemory" ) : NULL;
    if (!fn) return STATUS_SUCCESS;
    return fn( buf );
}

NTSTATUS WINAPI LsaLookupGetDomainInfo( LSA_HANDLE policy, ULONG info_class, void **domain_info )
{
    typedef NTSTATUS (WINAPI *fn_t)(LSA_HANDLE, POLICY_INFORMATION_CLASS, void **);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaQueryInformationPolicy" ) : NULL;
    if (!fn) return STATUS_NOT_IMPLEMENTED;
    return fn( policy, info_class, domain_info );
}

NTSTATUS WINAPI LsaLookupTranslateNames( LSA_HANDLE policy, ULONG flags, ULONG count,
                                         PLSA_UNICODE_STRING names, PLSA_REFERENCED_DOMAIN_LIST *domains,
                                         PLSA_TRANSLATED_SID2 *sids )
{
    typedef NTSTATUS (WINAPI *fn_t)(LSA_HANDLE, ULONG, ULONG, PLSA_UNICODE_STRING, PLSA_REFERENCED_DOMAIN_LIST *, PLSA_TRANSLATED_SID2 *);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaLookupNames2" ) : NULL;
    if (!fn) return STATUS_NOT_IMPLEMENTED;
    return fn( policy, flags, count, names, domains, sids );
}

NTSTATUS WINAPI LsaLookupTranslateSids( LSA_HANDLE policy, ULONG count, PSID *sids,
                                        PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_NAME *names )
{
    typedef NTSTATUS (WINAPI *fn_t)(LSA_HANDLE, ULONG, PSID *, PLSA_REFERENCED_DOMAIN_LIST *, PLSA_TRANSLATED_NAME *);
    HMODULE mod = LoadLibraryW( L"advapi32.dll" );
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "LsaLookupSids" ) : NULL;
    if (!fn) return STATUS_NOT_IMPLEMENTED;
    return fn( policy, count, sids, domains, names );
}

NTSTATUS WINAPI LsaLookupSids2( LSA_HANDLE policy, ULONG options, ULONG count, PSID *sids,
                                PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_NAME *names )
{
    TRACE("%p, %#lx, %lu, %p, %p, %p\n", policy, options, count, sids, domains, names);
    return LsaLookupTranslateSids( policy, count, sids, domains, names );
}

NTSTATUS WINAPI LsaLookupUserAccountType( PSID sid, ULONG *account_type )
{
    FIXME("%p, %p: stub\n", sid, account_type);
    if (!sid || !account_type) return STATUS_INVALID_PARAMETER;
    *account_type = 1; /* LocalUserAccountType */
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI LsaLookupManageSidNameMapping( ULONG op, void *input, void **output )
{
    FIXME("%lu, %p, %p: stub\n", op, input, output);
    if (output) *output = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI LsaCreateSecret( LSA_HANDLE policy, PLSA_UNICODE_STRING name, ACCESS_MASK access, PLSA_HANDLE secret )
{
    FIXME("%p, %p, %#lx, %p: stub\n", policy, name, access, secret);
    if (secret) *secret = (LSA_HANDLE)(ULONG_PTR)0x53454352;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI LsaOpenSecret( LSA_HANDLE policy, PLSA_UNICODE_STRING name, ACCESS_MASK access, PLSA_HANDLE secret )
{
    FIXME("%p, %p, %#lx, %p: stub\n", policy, name, access, secret);
    if (secret) *secret = NULL;
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

NTSTATUS WINAPI LsaQuerySecret( LSA_HANDLE secret, PLSA_UNICODE_STRING *curr_val, PLARGE_INTEGER curr_set_time,
                                PLSA_UNICODE_STRING *old_val, PLARGE_INTEGER old_set_time )
{
    FIXME("%p, %p, %p, %p, %p: stub\n", secret, curr_val, curr_set_time, old_val, old_set_time);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI LsaDelete( LSA_HANDLE object )
{
    FIXME("%p: stub\n", object);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI LsaICLookupNames( LSA_HANDLE policy, ULONG flags, ULONG count, PLSA_UNICODE_STRING names,
                                  PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_SID2 *sids,
                                  ULONG level, ULONG *mapped, ULONG a9, ULONG a10 )
{
    FIXME("%p, %#lx, %lu: stub\n", policy, flags, count);
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI LsaICLookupNamesWithCreds( const WCHAR *server, const WCHAR *domain, ULONG auth_type,
                                           void *auth_id, ULONG flags, ULONG count, PLSA_UNICODE_STRING names,
                                           PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_SID2 *sids,
                                           ULONG level, ULONG *mapped, ULONG a12 )
{
    FIXME("%s, %s, %lu: stub\n", debugstr_w(server), debugstr_w(domain), count);
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI LsaICLookupSids( LSA_HANDLE policy, ULONG count, PSID *sids,
                                 PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_NAME *names,
                                 ULONG level, ULONG *mapped, ULONG a8, ULONG a9 )
{
    FIXME("%p, %lu: stub\n", policy, count);
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI LsaICLookupSidsWithCreds( const WCHAR *server, const WCHAR *domain, ULONG auth_type,
                                          void *auth_id, ULONG count, PSID *sids,
                                          PLSA_REFERENCED_DOMAIN_LIST *domains, PLSA_TRANSLATED_NAME *names,
                                          ULONG level, ULONG *mapped, ULONG a11, ULONG a12 )
{
    FIXME("%s, %s, %lu: stub\n", debugstr_w(server), debugstr_w(domain), count);
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI LsaIOpenPolicyWithCreds( const WCHAR *server, void *auth_id, ULONG auth_type,
                                         PLSA_OBJECT_ATTRIBUTES attrs, ACCESS_MASK access, PLSA_HANDLE policy )
{
    FIXME("%s, %p, %lu, %p, %#lx, %p: stub\n", debugstr_w(server), auth_id, auth_type, attrs, access, policy);
    if (policy) *policy = NULL;
    return STATUS_NOT_SUPPORTED;
}

/* Credential Manager extended APIs */
BOOL WINAPI CredProtectA( BOOL as_self, LPSTR creds, DWORD creds_len, LPSTR protected_creds,
                          DWORD *protected_len, DWORD *prot_type )
{
    FIXME("%d, %p, %lu, %p, %p, %p: stub\n", as_self, creds, creds_len, protected_creds, protected_len, prot_type);
    if (!creds || !protected_len) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    if (*protected_len < creds_len + 1)
    {
        *protected_len = creds_len + 1;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }
    if (protected_creds)
    {
        memcpy( protected_creds, creds, creds_len );
        protected_creds[creds_len] = 0;
    }
    *protected_len = creds_len + 1;
    if (prot_type) *prot_type = 0;
    return TRUE;
}

BOOL WINAPI CredProtectW( BOOL as_self, LPWSTR creds, DWORD creds_len, LPWSTR protected_creds,
                          DWORD *protected_len, DWORD *prot_type )
{
    FIXME("%d, %p, %lu, %p, %p, %p: stub\n", as_self, creds, creds_len, protected_creds, protected_len, prot_type);
    if (!creds || !protected_len) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    if (*protected_len < creds_len + 1)
    {
        *protected_len = creds_len + 1;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }
    if (protected_creds)
    {
        memcpy( protected_creds, creds, creds_len * sizeof(WCHAR) );
        protected_creds[creds_len] = 0;
    }
    *protected_len = creds_len + 1;
    if (prot_type) *prot_type = 0;
    return TRUE;
}

BOOL WINAPI CredProtectEx( DWORD flags, LPWSTR creds, DWORD creds_len, LPWSTR protected_creds,
                           DWORD *protected_len, DWORD *prot_type )
{
    return CredProtectW( FALSE, creds, creds_len, protected_creds, protected_len, prot_type );
}

BOOL WINAPI CredUnprotectA( BOOL as_self, LPSTR protected_creds, DWORD protected_len,
                            LPSTR creds, DWORD *creds_len )
{
    FIXME("%d, %p, %lu, %p, %p: stub\n", as_self, protected_creds, protected_len, creds, creds_len);
    if (!protected_creds || !creds_len) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    if (*creds_len < protected_len + 1)
    {
        *creds_len = protected_len + 1;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }
    if (creds)
    {
        memcpy( creds, protected_creds, protected_len );
        creds[protected_len] = 0;
    }
    *creds_len = protected_len + 1;
    return TRUE;
}

BOOL WINAPI CredUnprotectW( BOOL as_self, LPWSTR protected_creds, DWORD protected_len,
                            LPWSTR creds, DWORD *creds_len )
{
    FIXME("%d, %p, %lu, %p, %p: stub\n", as_self, protected_creds, protected_len, creds, creds_len);
    if (!protected_creds || !creds_len) { SetLastError( ERROR_INVALID_PARAMETER ); return FALSE; }
    if (*creds_len < protected_len + 1)
    {
        *creds_len = protected_len + 1;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }
    if (creds)
    {
        memcpy( creds, protected_creds, protected_len * sizeof(WCHAR) );
        creds[protected_len] = 0;
    }
    *creds_len = protected_len + 1;
    return TRUE;
}

BOOL WINAPI CredUnprotectEx( DWORD flags, LPWSTR protected_creds, DWORD protected_len,
                             LPWSTR creds, DWORD *creds_len )
{
    return CredUnprotectW( FALSE, protected_creds, protected_len, creds, creds_len );
}

BOOL WINAPI CredIsProtectedA( LPSTR protected_creds, DWORD *prot_type )
{
    TRACE("%p, %p\n", protected_creds, prot_type);
    if (prot_type) *prot_type = 0;
    return FALSE;
}

BOOL WINAPI CredIsProtectedW( LPWSTR protected_creds, DWORD *prot_type )
{
    TRACE("%p, %p\n", protected_creds, prot_type);
    if (prot_type) *prot_type = 0;
    return FALSE;
}

BOOL WINAPI CredFindBestCredentialA( LPCSTR target, DWORD type, DWORD flags, void **cred )
{
    FIXME("%s, %lu, %#lx, %p: stub\n", debugstr_a(target), type, flags, cred);
    if (cred) *cred = NULL;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI CredFindBestCredentialW( LPCWSTR target, DWORD type, DWORD flags, void **cred )
{
    FIXME("%s, %lu, %#lx, %p: stub\n", debugstr_w(target), type, flags, cred);
    if (cred) *cred = NULL;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI CredGetTargetInfoA( LPCSTR target, DWORD flags, void **info )
{
    FIXME("%s, %#lx, %p: stub\n", debugstr_a(target), flags, info);
    if (info) *info = NULL;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI CredGetTargetInfoW( LPCWSTR target, DWORD flags, void **info )
{
    FIXME("%s, %#lx, %p: stub\n", debugstr_w(target), flags, info);
    if (info) *info = NULL;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI CredReadByTokenHandle( HANDLE token, LPCWSTR target, DWORD type, DWORD flags, void **cred )
{
    FIXME("%p, %s, %lu, %#lx, %p: stub\n", token, debugstr_w(target), type, flags, cred);
    if (cred) *cred = NULL;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

BOOL WINAPI CredWriteDomainCredentialsA( void *target_info, void *cred, DWORD flags )
{
    FIXME("%p, %p, %#lx: stub\n", target_info, cred, flags);
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI CredWriteDomainCredentialsW( void *target_info, void *cred, DWORD flags )
{
    FIXME("%p, %p, %#lx: stub\n", target_info, cred, flags);
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI CredBackupCredentials( HANDLE token, LPCWSTR path, void *key, DWORD key_len, DWORD flags )
{
    FIXME("%p, %s, %p, %lu, %#lx: stub\n", token, debugstr_w(path), key, key_len, flags);
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI CredRestoreCredentials( LPCWSTR path, void *key, DWORD key_len, DWORD flags )
{
    FIXME("%s, %p, %lu, %#lx: stub\n", debugstr_w(path), key, key_len, flags);
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI CredEncryptAndMarshalBinaryBlob( void *blob, void *target, LPWSTR *marshalled )
{
    FIXME("%p, %p, %p: stub\n", blob, target, marshalled);
    if (marshalled) *marshalled = NULL;
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

DWORD WINAPI CredParseUserNameWithType( LPCWSTR username, LPWSTR *out_user, LPWSTR *out_domain, DWORD *type )
{
    FIXME("%s, %p, %p, %p: stub\n", debugstr_w(username), out_user, out_domain, type);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI CredProfileLoaded( void )
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI CredProfileLoadedEx( DWORD flags )
{
    TRACE("%#lx\n", flags);
    return TRUE;
}

BOOL WINAPI CredProfileUnloaded( void )
{
    TRACE("()\n");
    return TRUE;
}

DWORD WINAPI CredpConvertCredential( DWORD a1, DWORD a2, void *a3, void **a4 )
{
    FIXME("stub\n");
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI CredpConvertOneCredentialSize( void *a1, DWORD a2 )
{
    FIXME("stub\n");
    return 0;
}

DWORD WINAPI CredpConvertTargetInfo( DWORD a1, void *a2, void **a3, DWORD *a4 )
{
    FIXME("stub\n");
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI CredpDecodeCredential( void *cred )
{
    FIXME("%p: stub\n", cred);
    return ERROR_SUCCESS;
}

DWORD WINAPI CredpEncodeCredential( void *cred )
{
    FIXME("%p: stub\n", cred);
    return ERROR_SUCCESS;
}

DWORD WINAPI CredpEncodeSecret( void *a1, void *a2, DWORD a3, void **a4, DWORD *a5 )
{
    FIXME("stub\n");
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/* Identity providers, Isolation containers, and Local RPC security */
DWORD WINAPI EnumerateIdentityProviders( DWORD flags, void **ctx, void **info )
{
    FIXME("%#lx, %p, %p: stub\n", flags, ctx, info);
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI GetDefaultIdentityProvider( void **info )
{
    FIXME("%p: stub\n", info);
    if (info) *info = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetIdentityProviderInfoByGUID( const GUID *guid, DWORD flags, void **info )
{
    FIXME("%s, %#lx, %p: stub\n", debugstr_guid(guid), flags, info);
    if (info) *info = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetIdentityProviderInfoByName( LPCWSTR name, DWORD flags, void **info )
{
    FIXME("%s, %#lx, %p: stub\n", debugstr_w(name), flags, info);
    if (info) *info = NULL;
    return ERROR_NOT_FOUND;
}

void WINAPI ReleaseIdentityProviderEnumContext( void *ctx )
{
    FIXME("%p: stub\n", ctx);
}

HRESULT WINAPI CreateIsolationContainer( LPCWSTR name, void *a2, void *a3, void **container )
{
    FIXME("%s, %p, %p, %p: stub\n", debugstr_w(name), a2, a3, container);
    if (container) *container = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DeleteIsolationContainer( LPCWSTR name, void *a2, DWORD flags )
{
    FIXME("%s, %p, %#lx: stub\n", debugstr_w(name), a2, flags);
    return E_NOTIMPL;
}

void WINAPI FreeContainer( void *container )
{
    LocalFree( container );
}

HRESULT WINAPI CreateIsolatedProcess( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7 )
{
    FIXME("stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetEmbeddedContainerIsolationPolicy( LPCWSTR path, void **policy )
{
    FIXME("%s, %p: stub\n", debugstr_w(path), policy);
    if (policy) *policy = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetEmbeddedImageMitigationPolicy( LPCWSTR path, DWORD flags, void *a3, void **policy )
{
    FIXME("%s, %#lx, %p, %p: stub\n", debugstr_w(path), flags, a3, policy);
    if (policy) *policy = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI LocalRpcBindingCreateWithSecurity( LPCWSTR endpoint, void *a2, void *a3, void *a4, void **binding )
{
    FIXME("%s: stub\n", debugstr_w(endpoint));
    if (binding) *binding = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI LocalRpcBindingSetAuthInfoEx( void *binding, void *security )
{
    FIXME("%p, %p: stub\n", binding, security);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SetLocalRpcServerInterfaceSecurity( void *iface, void *sd, DWORD flags )
{
    FIXME("%p, %p, %#lx: stub\n", iface, sd, flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI SetLocalRpcServerProtseqSecurity( void )
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}
