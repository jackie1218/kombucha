/*
 * SAM client library private definitions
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

#ifndef __SAMLIB_PRIVATE_H
#define __SAMLIB_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winnt.h"
#include "winternl.h"
#include "wine/debug.h"
#include "wine/list.h"

static inline const char *debugstr_us(const UNICODE_STRING *us)
{
    if (!us) return "<null>";
    return debugstr_wn(us->Buffer, us->Length / sizeof(WCHAR));
}

typedef PVOID SAM_HANDLE, *PSAM_HANDLE;
typedef ULONG SAM_ENUMERATION_HANDLE, *PSAM_ENUMERATION_HANDLE;

#define SAM_ALIGN_UP(val, align) (((SIZE_T)(val) + ((align) - 1)) & ~((SIZE_T)(align) - 1))

/* SAM access rights */
#define SAM_SERVER_CONNECT                  0x0001
#define SAM_SERVER_SHUTDOWN                 0x0002
#define SAM_SERVER_INITIALIZE               0x0004
#define SAM_SERVER_CREATE_DOMAIN            0x0008
#define SAM_SERVER_ENUMERATE_DOMAINS        0x0010
#define SAM_SERVER_LOOKUP_DOMAIN            0x0020
#define SAM_SERVER_ALL_ACCESS               (STANDARD_RIGHTS_REQUIRED | 0x003F)

#define DOMAIN_READ_PASSWORD_PARAMETERS     0x0001
#define DOMAIN_WRITE_PASSWORD_PARAMS        0x0002
#define DOMAIN_READ_OTHER_PARAMETERS        0x0004
#define DOMAIN_WRITE_OTHER_PARAMETERS       0x0008
#define DOMAIN_CREATE_USER                  0x0010
#define DOMAIN_CREATE_GROUP                 0x0020
#define DOMAIN_CREATE_ALIAS                 0x0040
#define DOMAIN_GET_ALIAS_MEMBERSHIP         0x0080
#define DOMAIN_LIST_ACCOUNTS                0x0100
#define DOMAIN_LOOKUP                       0x0200
#define DOMAIN_ADMINISTER_SERVER            0x0400
#define DOMAIN_ALL_ACCESS                   (STANDARD_RIGHTS_REQUIRED | 0x07FF)

#define USER_READ_GENERAL                   0x0001
#define USER_READ_PREFERENCES               0x0002
#define USER_WRITE_PREFERENCES              0x0004
#define USER_READ_LOGON                     0x0008
#define USER_READ_ACCOUNT                   0x0010
#define USER_WRITE_ACCOUNT                  0x0020
#define USER_CHANGE_PASSWORD                0x0040
#define USER_FORCE_PASSWORD_CHANGE          0x0080
#define USER_LIST_GROUPS                    0x0100
#define USER_READ_GROUP_INFORMATION         0x0200
#define USER_WRITE_GROUP_INFORMATION        0x0400
#define USER_ALL_ACCESS                     (STANDARD_RIGHTS_REQUIRED | 0x07FF)

#define GROUP_READ_INFORMATION              0x0001
#define GROUP_WRITE_ACCOUNT                 0x0002
#define GROUP_ADD_MEMBER                    0x0004
#define GROUP_REMOVE_MEMBER                 0x0008
#define GROUP_LIST_MEMBERS                  0x0010
#define GROUP_ALL_ACCESS                    (STANDARD_RIGHTS_REQUIRED | 0x001F)

#define ALIAS_ADD_MEMBER                    0x0001
#define ALIAS_REMOVE_MEMBER                 0x0002
#define ALIAS_LIST_MEMBERS                  0x0004
#define ALIAS_READ_INFORMATION              0x0008
#define ALIAS_WRITE_ACCOUNT                 0x0010
#define ALIAS_ALL_ACCESS                    (STANDARD_RIGHTS_REQUIRED | 0x001F)

/* User account control flags */
#define USER_ACCOUNT_DISABLED               0x00000001
#define USER_HOME_DIRECTORY_REQUIRED        0x00000002
#define USER_PASSWORD_NOT_REQUIRED          0x00000004
#define USER_TEMP_DUPLICATE_ACCOUNT         0x00000008
#define USER_NORMAL_ACCOUNT                 0x00000010
#define USER_MNS_LOGON_ACCOUNT              0x00000020
#define USER_INTERDOMAIN_TRUST_ACCOUNT      0x00000040
#define USER_WORKSTATION_TRUST_ACCOUNT      0x00000080
#define USER_SERVER_TRUST_ACCOUNT           0x00000100
#define USER_DONT_EXPIRE_PASSWORD           0x00000200
#define USER_ACCOUNT_AUTO_LOCKED            0x00000400
#define USER_ENCRYPTED_TEXT_PASSWORD_ALLOWED 0x00000800
#define USER_SMARTCARD_REQUIRED             0x00001000
#define USER_TRUSTED_FOR_DELEGATION         0x00002000
#define USER_NOT_DELEGATED                  0x00004000
#define USER_USE_DES_KEY_ONLY               0x00008000
#define USER_DONT_REQUIRE_PREAUTH           0x00010000
#define USER_PASSWORD_EXPIRED               0x00020000
#define USER_TRUSTED_TO_AUTHENTICATE_FOR_DELEGATION 0x00040000
#define USER_NO_AUTH_DATA_REQUIRED          0x00080000
#define USER_PARTIAL_SECRETS_ACCOUNT        0x00100000

#define USER_ACCOUNT_TYPE_MASK \
    (USER_TEMP_DUPLICATE_ACCOUNT | USER_NORMAL_ACCOUNT | USER_INTERDOMAIN_TRUST_ACCOUNT | \
     USER_WORKSTATION_TRUST_ACCOUNT | USER_SERVER_TRUST_ACCOUNT)

/* USER_ALL_INFORMATION WhichFields flags */
#define USER_ALL_USERNAME                   0x00000001
#define USER_ALL_FULLNAME                   0x00000002
#define USER_ALL_USERID                     0x00000004
#define USER_ALL_PRIMARYGROUPID             0x00000008
#define USER_ALL_ADMINCOMMENT               0x00000010
#define USER_ALL_USERCOMMENT                0x00000020
#define USER_ALL_HOMEDIRECTORY              0x00000040
#define USER_ALL_HOMEDIRECTORYDRIVE         0x00000080
#define USER_ALL_SCRIPTPATH                 0x00000100
#define USER_ALL_PROFILEPATH                0x00000200
#define USER_ALL_WORKSTATIONS               0x00000400
#define USER_ALL_LASTLOGON                  0x00000800
#define USER_ALL_LASTLOGOFF                 0x00001000
#define USER_ALL_LOGONHOURS                 0x00002000
#define USER_ALL_BADPASSWORDCOUNT           0x00004000
#define USER_ALL_LOGONCOUNT                 0x00008000
#define USER_ALL_PASSWORDCANCHANGE          0x00010000
#define USER_ALL_PASSWORDMUSTCHANGE         0x00020000
#define USER_ALL_PASSWORDLASTSET            0x00040000
#define USER_ALL_ACCOUNTEXPIRES             0x00080000
#define USER_ALL_USERACCOUNTCONTROL         0x00100000
#define USER_ALL_PARAMETERS                 0x00200000
#define USER_ALL_COUNTRYCODE                0x00400000
#define USER_ALL_CODEPAGE                   0x00800000
#define USER_ALL_NTPASSWORDPRESENT          0x01000000
#define USER_ALL_LMPASSWORDPRESENT          0x02000000
#define USER_ALL_PRIVATEDATA                0x04000000
#define USER_ALL_PASSWORDEXPIRED            0x08000000
#define USER_ALL_SECURITYDESCRIPTOR         0x10000000
#define USER_ALL_OWFPASSWORD                0x20000000

#define USER_ALL_READ_GENERAL_MASK          0x0000003F
#define USER_ALL_READ_LOGON_MASK            0x0003FFC0
#define USER_ALL_READ_ACCOUNT_MASK          0x00380000
#define USER_ALL_READ_PREFERENCES_MASK      0x00C00000

/* Domain password properties */
#define DOMAIN_PASSWORD_COMPLEX             0x00000001
#define DOMAIN_PASSWORD_NO_ANON_CHANGE      0x00000002
#define DOMAIN_PASSWORD_NO_CLEAR_CHANGE     0x00000004
#define DOMAIN_LOCKOUT_ADMINS               0x00000008
#define DOMAIN_PASSWORD_STORE_CLEARTEXT     0x00000010
#define DOMAIN_REFUSE_PASSWORD_CHANGE       0x00000020

/* SAM compatibility mode */
#define SAM_SID_COMPATIBILITY_ALL           0
#define SAM_SID_COMPATIBILITY_LAX           1
#define SAM_SID_COMPATIBILITY_STRICT        2

typedef struct _SAM_RID_ENUMERATION
{
    ULONG RelativeId;
    UNICODE_STRING Name;
} SAM_RID_ENUMERATION, *PSAM_RID_ENUMERATION;

typedef struct _GROUP_MEMBERSHIP
{
    ULONG RelativeId;
    ULONG Attributes;
} GROUP_MEMBERSHIP, *PGROUP_MEMBERSHIP;

typedef struct _LOGON_HOURS
{
    USHORT UnitsPerWeek;
    PUCHAR LogonHours;
} LOGON_HOURS, *PLOGON_HOURS;

typedef struct _SR_SECURITY_DESCRIPTOR
{
    ULONG Length;
    PUCHAR SecurityDescriptor;
} SR_SECURITY_DESCRIPTOR, *PSR_SECURITY_DESCRIPTOR;

typedef enum _DOMAIN_SERVER_ENABLE_STATE
{
    DomainServerEnabled = 1,
    DomainServerDisabled
} DOMAIN_SERVER_ENABLE_STATE, *PDOMAIN_SERVER_ENABLE_STATE;

typedef enum _DOMAIN_SERVER_ROLE
{
    DomainServerRoleBackup = 2,
    DomainServerRolePrimary = 3
} DOMAIN_SERVER_ROLE, *PDOMAIN_SERVER_ROLE;

typedef enum _DOMAIN_INFORMATION_CLASS
{
    DomainPasswordInformation = 1,
    DomainGeneralInformation,
    DomainLogoffInformation,
    DomainOemInformation,
    DomainNameInformation,
    DomainReplicationInformation,
    DomainServerRoleInformation,
    DomainModifiedInformation,
    DomainStateInformation,
    DomainUasInformation,
    DomainGeneralInformation2,
    DomainLockoutInformation,
    DomainModifiedInformation2
} DOMAIN_INFORMATION_CLASS;

typedef struct _DOMAIN_PASSWORD_INFORMATION
{
    USHORT MinPasswordLength;
    USHORT PasswordHistoryLength;
    ULONG PasswordProperties;
    LARGE_INTEGER MaxPasswordAge;
    LARGE_INTEGER MinPasswordAge;
} DOMAIN_PASSWORD_INFORMATION, *PDOMAIN_PASSWORD_INFORMATION;

typedef struct _DOMAIN_GENERAL_INFORMATION
{
    LARGE_INTEGER ForceLogoff;
    UNICODE_STRING OemInformation;
    UNICODE_STRING DomainName;
    UNICODE_STRING ReplicaSourceNodeName;
    LARGE_INTEGER DomainModifiedCount;
    DOMAIN_SERVER_ENABLE_STATE DomainServerState;
    DOMAIN_SERVER_ROLE DomainServerRole;
    BOOLEAN UasCompatibilityRequired;
    ULONG UserCount;
    ULONG GroupCount;
    ULONG AliasCount;
} DOMAIN_GENERAL_INFORMATION, *PDOMAIN_GENERAL_INFORMATION;

typedef struct _DOMAIN_GENERAL_INFORMATION2
{
    DOMAIN_GENERAL_INFORMATION I1;
    LARGE_INTEGER LockoutDuration;
    LARGE_INTEGER LockoutObservationWindow;
    USHORT LockoutThreshold;
} DOMAIN_GENERAL_INFORMATION2, *PDOMAIN_GENERAL_INFORMATION2;

typedef struct _DOMAIN_LOGOFF_INFORMATION
{
    LARGE_INTEGER ForceLogoff;
} DOMAIN_LOGOFF_INFORMATION, *PDOMAIN_LOGOFF_INFORMATION;

typedef struct _DOMAIN_OEM_INFORMATION
{
    UNICODE_STRING OemInformation;
} DOMAIN_OEM_INFORMATION, *PDOMAIN_OEM_INFORMATION;

typedef struct _DOMAIN_NAME_INFORMATION
{
    UNICODE_STRING DomainName;
} DOMAIN_NAME_INFORMATION, *PDOMAIN_NAME_INFORMATION;

typedef struct _DOMAIN_REPLICATION_INFORMATION
{
    UNICODE_STRING ReplicaSourceNodeName;
} DOMAIN_REPLICATION_INFORMATION, *PDOMAIN_REPLICATION_INFORMATION;

typedef struct _DOMAIN_SERVER_ROLE_INFORMATION
{
    DOMAIN_SERVER_ROLE DomainServerRole;
} DOMAIN_SERVER_ROLE_INFORMATION, *PDOMAIN_SERVER_ROLE_INFORMATION;

typedef struct _DOMAIN_MODIFIED_INFORMATION
{
    LARGE_INTEGER DomainModifiedCount;
    LARGE_INTEGER CreationTime;
} DOMAIN_MODIFIED_INFORMATION, *PDOMAIN_MODIFIED_INFORMATION;

typedef struct _DOMAIN_MODIFIED_INFORMATION2
{
    LARGE_INTEGER DomainModifiedCount;
    LARGE_INTEGER CreationTime;
    LARGE_INTEGER ModifiedCountAtLastPromotion;
} DOMAIN_MODIFIED_INFORMATION2, *PDOMAIN_MODIFIED_INFORMATION2;

typedef struct _DOMAIN_STATE_INFORMATION
{
    DOMAIN_SERVER_ENABLE_STATE DomainServerState;
} DOMAIN_STATE_INFORMATION, *PDOMAIN_STATE_INFORMATION;

typedef struct _DOMAIN_LOCKOUT_INFORMATION
{
    LARGE_INTEGER LockoutDuration;
    LARGE_INTEGER LockoutObservationWindow;
    USHORT LockoutThreshold;
} DOMAIN_LOCKOUT_INFORMATION, *PDOMAIN_LOCKOUT_INFORMATION;

typedef enum _GROUP_INFORMATION_CLASS
{
    GroupGeneralInformation = 1,
    GroupNameInformation,
    GroupAttributeInformation,
    GroupAdminCommentInformation,
    GroupReplicationInformation
} GROUP_INFORMATION_CLASS;

typedef struct _GROUP_GENERAL_INFORMATION
{
    UNICODE_STRING Name;
    ULONG Attributes;
    ULONG MemberCount;
    UNICODE_STRING AdminComment;
} GROUP_GENERAL_INFORMATION, *PGROUP_GENERAL_INFORMATION;

typedef struct _GROUP_NAME_INFORMATION
{
    UNICODE_STRING Name;
} GROUP_NAME_INFORMATION, *PGROUP_NAME_INFORMATION;

typedef struct _GROUP_ATTRIBUTE_INFORMATION
{
    ULONG Attributes;
} GROUP_ATTRIBUTE_INFORMATION, *PGROUP_ATTRIBUTE_INFORMATION;

typedef struct _GROUP_ADM_COMMENT_INFORMATION
{
    UNICODE_STRING AdminComment;
} GROUP_ADM_COMMENT_INFORMATION, *PGROUP_ADM_COMMENT_INFORMATION;

typedef enum _ALIAS_INFORMATION_CLASS
{
    AliasGeneralInformation = 1,
    AliasNameInformation,
    AliasAdminCommentInformation
} ALIAS_INFORMATION_CLASS;

typedef struct _ALIAS_GENERAL_INFORMATION
{
    UNICODE_STRING Name;
    ULONG MemberCount;
    UNICODE_STRING AdminComment;
} ALIAS_GENERAL_INFORMATION, *PALIAS_GENERAL_INFORMATION;

typedef struct _ALIAS_NAME_INFORMATION
{
    UNICODE_STRING Name;
} ALIAS_NAME_INFORMATION, *PALIAS_NAME_INFORMATION;

typedef struct _ALIAS_ADM_COMMENT_INFORMATION
{
    UNICODE_STRING AdminComment;
} ALIAS_ADM_COMMENT_INFORMATION, *PALIAS_ADM_COMMENT_INFORMATION;

typedef enum _USER_INFORMATION_CLASS
{
    UserGeneralInformation = 1,
    UserPreferencesInformation,
    UserLogonInformation,
    UserLogonHoursInformation,
    UserAccountInformation,
    UserNameInformation,
    UserAccountNameInformation,
    UserFullNameInformation,
    UserPrimaryGroupInformation,
    UserHomeInformation,
    UserScriptInformation,
    UserProfileInformation,
    UserAdminCommentInformation,
    UserWorkStationsInformation,
    UserSetPasswordInformation,
    UserControlInformation,
    UserExpiresInformation,
    UserInternal1Information,
    UserInternal2Information,
    UserParametersInformation,
    UserAllInformation,
    UserInternal3Information,
    UserInternal4Information,
    UserInternal5Information,
    UserInternal4InformationNew,
    UserInternal5InformationNew
} USER_INFORMATION_CLASS;

typedef struct _USER_GENERAL_INFORMATION
{
    UNICODE_STRING UserName;
    UNICODE_STRING FullName;
    ULONG PrimaryGroupId;
    UNICODE_STRING AdminComment;
    UNICODE_STRING UserComment;
} USER_GENERAL_INFORMATION, *PUSER_GENERAL_INFORMATION;

typedef struct _USER_PREFERENCES_INFORMATION
{
    UNICODE_STRING UserComment;
    UNICODE_STRING Reserved1;
    USHORT CountryCode;
    USHORT CodePage;
} USER_PREFERENCES_INFORMATION, *PUSER_PREFERENCES_INFORMATION;

typedef struct _USER_LOGON_INFORMATION
{
    UNICODE_STRING UserName;
    UNICODE_STRING FullName;
    ULONG UserId;
    ULONG PrimaryGroupId;
    UNICODE_STRING HomeDirectory;
    UNICODE_STRING HomeDirectoryDrive;
    UNICODE_STRING ScriptPath;
    UNICODE_STRING ProfilePath;
    UNICODE_STRING WorkStations;
    LARGE_INTEGER LastLogon;
    LARGE_INTEGER LastLogoff;
    LARGE_INTEGER PasswordLastSet;
    LARGE_INTEGER PasswordCanChange;
    LARGE_INTEGER PasswordMustChange;
    LOGON_HOURS LogonHours;
    USHORT BadPasswordCount;
    USHORT LogonCount;
    ULONG UserAccountControl;
} USER_LOGON_INFORMATION, *PUSER_LOGON_INFORMATION;

typedef struct _USER_LOGON_HOURS_INFORMATION
{
    LOGON_HOURS LogonHours;
} USER_LOGON_HOURS_INFORMATION, *PUSER_LOGON_HOURS_INFORMATION;

typedef struct _USER_ACCOUNT_INFORMATION
{
    UNICODE_STRING UserName;
    UNICODE_STRING FullName;
    ULONG UserId;
    ULONG PrimaryGroupId;
    UNICODE_STRING HomeDirectory;
    UNICODE_STRING HomeDirectoryDrive;
    UNICODE_STRING ScriptPath;
    UNICODE_STRING ProfilePath;
    UNICODE_STRING AdminComment;
    UNICODE_STRING WorkStations;
    LARGE_INTEGER LastLogon;
    LARGE_INTEGER LastLogoff;
    LOGON_HOURS LogonHours;
    USHORT BadPasswordCount;
    USHORT LogonCount;
    LARGE_INTEGER PasswordLastSet;
    LARGE_INTEGER AccountExpires;
    ULONG UserAccountControl;
} USER_ACCOUNT_INFORMATION, *PUSER_ACCOUNT_INFORMATION;

typedef struct _USER_NAME_INFORMATION
{
    UNICODE_STRING UserName;
    UNICODE_STRING FullName;
} USER_NAME_INFORMATION, *PUSER_NAME_INFORMATION;

typedef struct _USER_ACCOUNT_NAME_INFORMATION
{
    UNICODE_STRING UserName;
} USER_ACCOUNT_NAME_INFORMATION, *PUSER_ACCOUNT_NAME_INFORMATION;

typedef struct _USER_FULL_NAME_INFORMATION
{
    UNICODE_STRING FullName;
} USER_FULL_NAME_INFORMATION, *PUSER_FULL_NAME_INFORMATION;

typedef struct _USER_PRIMARY_GROUP_INFORMATION
{
    ULONG PrimaryGroupId;
} USER_PRIMARY_GROUP_INFORMATION, *PUSER_PRIMARY_GROUP_INFORMATION;

typedef struct _USER_HOME_INFORMATION
{
    UNICODE_STRING HomeDirectory;
    UNICODE_STRING HomeDirectoryDrive;
} USER_HOME_INFORMATION, *PUSER_HOME_INFORMATION;

typedef struct _USER_SCRIPT_INFORMATION
{
    UNICODE_STRING ScriptPath;
} USER_SCRIPT_INFORMATION, *PUSER_SCRIPT_INFORMATION;

typedef struct _USER_PROFILE_INFORMATION
{
    UNICODE_STRING ProfilePath;
} USER_PROFILE_INFORMATION, *PUSER_PROFILE_INFORMATION;

typedef struct _USER_ADMIN_COMMENT_INFORMATION
{
    UNICODE_STRING AdminComment;
} USER_ADMIN_COMMENT_INFORMATION, *PUSER_ADMIN_COMMENT_INFORMATION;

typedef struct _USER_WORKSTATIONS_INFORMATION
{
    UNICODE_STRING WorkStations;
} USER_WORKSTATIONS_INFORMATION, *PUSER_WORKSTATIONS_INFORMATION;

typedef struct _USER_SET_PASSWORD_INFORMATION
{
    UNICODE_STRING Password;
    BOOLEAN PasswordExpired;
} USER_SET_PASSWORD_INFORMATION, *PUSER_SET_PASSWORD_INFORMATION;

typedef struct _USER_CONTROL_INFORMATION
{
    ULONG UserAccountControl;
} USER_CONTROL_INFORMATION, *PUSER_CONTROL_INFORMATION;

typedef struct _USER_EXPIRES_INFORMATION
{
    LARGE_INTEGER AccountExpires;
} USER_EXPIRES_INFORMATION, *PUSER_EXPIRES_INFORMATION;

typedef struct _USER_PARAMETERS_INFORMATION
{
    UNICODE_STRING Parameters;
} USER_PARAMETERS_INFORMATION, *PUSER_PARAMETERS_INFORMATION;

typedef struct _USER_ALL_INFORMATION
{
    LARGE_INTEGER LastLogon;
    LARGE_INTEGER LastLogoff;
    LARGE_INTEGER PasswordLastSet;
    LARGE_INTEGER AccountExpires;
    LARGE_INTEGER PasswordCanChange;
    LARGE_INTEGER PasswordMustChange;
    UNICODE_STRING UserName;
    UNICODE_STRING FullName;
    UNICODE_STRING HomeDirectory;
    UNICODE_STRING HomeDirectoryDrive;
    UNICODE_STRING ScriptPath;
    UNICODE_STRING ProfilePath;
    UNICODE_STRING AdminComment;
    UNICODE_STRING WorkStations;
    UNICODE_STRING UserComment;
    UNICODE_STRING Parameters;
    UNICODE_STRING LmPassword;
    UNICODE_STRING NtPassword;
    UNICODE_STRING PrivateData;
    SR_SECURITY_DESCRIPTOR SecurityDescriptor;
    ULONG UserId;
    ULONG PrimaryGroupId;
    ULONG UserAccountControl;
    ULONG WhichFields;
    LOGON_HOURS LogonHours;
    USHORT BadPasswordCount;
    USHORT LogonCount;
    USHORT CountryCode;
    USHORT CodePage;
    BOOLEAN LmPasswordPresent;
    BOOLEAN NtPasswordPresent;
    BOOLEAN PasswordExpired;
    BOOLEAN PrivateDataSensitive;
} USER_ALL_INFORMATION, *PUSER_ALL_INFORMATION;

typedef enum _DOMAIN_DISPLAY_INFORMATION
{
    DomainDisplayUser = 1,
    DomainDisplayMachine,
    DomainDisplayGroup,
    DomainDisplayOemUser,
    DomainDisplayOemGroup
} DOMAIN_DISPLAY_INFORMATION, *PDOMAIN_DISPLAY_INFORMATION;

typedef struct _DOMAIN_DISPLAY_USER
{
    ULONG Index;
    ULONG Rid;
    ULONG AccountControl;
    UNICODE_STRING LogonName;
    UNICODE_STRING AdminComment;
    UNICODE_STRING FullName;
} DOMAIN_DISPLAY_USER, *PDOMAIN_DISPLAY_USER;

typedef struct _DOMAIN_DISPLAY_MACHINE
{
    ULONG Index;
    ULONG Rid;
    ULONG AccountControl;
    UNICODE_STRING Machine;
    UNICODE_STRING Comment;
} DOMAIN_DISPLAY_MACHINE, *PDOMAIN_DISPLAY_MACHINE;

typedef struct _DOMAIN_DISPLAY_GROUP
{
    ULONG Index;
    ULONG Rid;
    ULONG Attributes;
    UNICODE_STRING Group;
    UNICODE_STRING Comment;
} DOMAIN_DISPLAY_GROUP, *PDOMAIN_DISPLAY_GROUP;

typedef struct _DOMAIN_DISPLAY_OEM_USER
{
    ULONG Index;
    STRING OemUser;
} DOMAIN_DISPLAY_OEM_USER, *PDOMAIN_DISPLAY_OEM_USER;

typedef struct _DOMAIN_DISPLAY_OEM_GROUP
{
    ULONG Index;
    STRING OemGroup;
} DOMAIN_DISPLAY_OEM_GROUP, *PDOMAIN_DISPLAY_OEM_GROUP;

/* SamValidatePassword structures */
typedef enum _PASSWORD_POLICY_VALIDATION_TYPE
{
    SamValidateAuthentication = 1,
    SamValidatePasswordChange,
    SamValidatePasswordReset
} PASSWORD_POLICY_VALIDATION_TYPE;

typedef enum _SAM_VALIDATE_VALIDATION_STATUS
{
    SamValidateSuccess = 0,
    SamValidatePasswordMustChange,
    SamValidateAccountLockedOut,
    SamValidatePasswordExpired,
    SamValidatePasswordIncorrect,
    SamValidatePasswordIsInHistory,
    SamValidatePasswordTooShort,
    SamValidatePasswordTooLong,
    SamValidatePasswordNotComplexEnough,
    SamValidatePasswordTooRecent,
    SamValidatePasswordFilterError
} SAM_VALIDATE_VALIDATION_STATUS;

typedef struct _SAM_VALIDATE_PASSWORD_HASH
{
    ULONG Length;
    LPBYTE Hash;
} SAM_VALIDATE_PASSWORD_HASH, *PSAM_VALIDATE_PASSWORD_HASH;

typedef struct _SAM_VALIDATE_PERSISTED_FIELDS
{
    ULONG PresentFields;
    LARGE_INTEGER PasswordLastSet;
    LARGE_INTEGER BadPasswordTime;
    LARGE_INTEGER LockoutTime;
    ULONG BadPasswordCount;
    ULONG PasswordHistoryLength;
    PSAM_VALIDATE_PASSWORD_HASH PasswordHistory;
} SAM_VALIDATE_PERSISTED_FIELDS, *PSAM_VALIDATE_PERSISTED_FIELDS;

typedef struct _SAM_VALIDATE_AUTHENTICATION_INPUT_ARG
{
    SAM_VALIDATE_PERSISTED_FIELDS InputPersistedFields;
    BOOLEAN PasswordMatched;
} SAM_VALIDATE_AUTHENTICATION_INPUT_ARG, *PSAM_VALIDATE_AUTHENTICATION_INPUT_ARG;

typedef struct _SAM_VALIDATE_PASSWORD_CHANGE_INPUT_ARG
{
    SAM_VALIDATE_PERSISTED_FIELDS InputPersistedFields;
    UNICODE_STRING ClearPassword;
    UNICODE_STRING UserAccountName;
    SAM_VALIDATE_PASSWORD_HASH HashedPassword;
    BOOLEAN PasswordMatch;
} SAM_VALIDATE_PASSWORD_CHANGE_INPUT_ARG, *PSAM_VALIDATE_PASSWORD_CHANGE_INPUT_ARG;

typedef struct _SAM_VALIDATE_PASSWORD_RESET_INPUT_ARG
{
    SAM_VALIDATE_PERSISTED_FIELDS InputPersistedFields;
    UNICODE_STRING ClearPassword;
    UNICODE_STRING UserAccountName;
    SAM_VALIDATE_PASSWORD_HASH HashedPassword;
    BOOLEAN PasswordMustChangeAtNextLogon;
    BOOLEAN ClearLockout;
} SAM_VALIDATE_PASSWORD_RESET_INPUT_ARG, *PSAM_VALIDATE_PASSWORD_RESET_INPUT_ARG;

typedef union _SAM_VALIDATE_INPUT_ARG
{
    SAM_VALIDATE_AUTHENTICATION_INPUT_ARG ValidateAuthenticationInput;
    SAM_VALIDATE_PASSWORD_CHANGE_INPUT_ARG ValidatePasswordChangeInput;
    SAM_VALIDATE_PASSWORD_RESET_INPUT_ARG ValidatePasswordResetInput;
} SAM_VALIDATE_INPUT_ARG, *PSAM_VALIDATE_INPUT_ARG;

typedef struct _SAM_VALIDATE_STANDARD_OUTPUT_ARG
{
    SAM_VALIDATE_PERSISTED_FIELDS ChangedPersistedFields;
    SAM_VALIDATE_VALIDATION_STATUS ValidationStatus;
} SAM_VALIDATE_STANDARD_OUTPUT_ARG, *PSAM_VALIDATE_STANDARD_OUTPUT_ARG;

typedef union _SAM_VALIDATE_OUTPUT_ARG
{
    SAM_VALIDATE_STANDARD_OUTPUT_ARG ValidateAuthenticationOutput;
    SAM_VALIDATE_STANDARD_OUTPUT_ARG ValidatePasswordChangeOutput;
    SAM_VALIDATE_STANDARD_OUTPUT_ARG ValidatePasswordResetOutput;
} SAM_VALIDATE_OUTPUT_ARG, *PSAM_VALIDATE_OUTPUT_ARG;

/* Internal object model */
#define SAM_HANDLE_MAGIC 0x53414D48u /* 'SAMH' */

enum sam_object_type
{
    SAM_OBJ_SERVER = 1,
    SAM_OBJ_DOMAIN,
    SAM_OBJ_USER,
    SAM_OBJ_GROUP,
    SAM_OBJ_ALIAS
};

struct sam_group_member
{
    struct list entry;
    ULONG rid;
    ULONG attributes;
};

struct sam_alias_member
{
    struct list entry;
    PSID sid;
};

struct sam_user_obj
{
    struct list entry;
    ULONG rid;
    WCHAR *name;
    WCHAR *full_name;
    WCHAR *home_dir;
    WCHAR *home_dir_drive;
    WCHAR *script_path;
    WCHAR *profile_path;
    WCHAR *admin_comment;
    WCHAR *user_comment;
    WCHAR *workstations;
    WCHAR *parameters;
    WCHAR *password;
    ULONG primary_group_id;
    ULONG account_control;
    LARGE_INTEGER last_logon;
    LARGE_INTEGER last_logoff;
    LARGE_INTEGER password_last_set;
    LARGE_INTEGER account_expires;
    USHORT bad_password_count;
    USHORT logon_count;
    USHORT country_code;
    USHORT code_page;
    USHORT units_per_week;
    BYTE logon_hours[21];
    BOOLEAN password_expired;
    BOOLEAN builtin;
    PSECURITY_DESCRIPTOR sd;
    ULONG sd_len;
};

struct sam_group_obj
{
    struct list entry;
    ULONG rid;
    WCHAR *name;
    WCHAR *comment;
    ULONG attributes;
    BOOLEAN builtin;
    struct list members; /* struct sam_group_member */
    PSECURITY_DESCRIPTOR sd;
    ULONG sd_len;
};

struct sam_alias_obj
{
    struct list entry;
    ULONG rid;
    WCHAR *name;
    WCHAR *comment;
    BOOLEAN builtin;
    struct list members; /* struct sam_alias_member */
    PSECURITY_DESCRIPTOR sd;
    ULONG sd_len;
};

struct sam_domain_obj
{
    struct list entry;
    ULONG id;
    WCHAR *name;
    WCHAR *oem_info;
    WCHAR *replica_source;
    PSID sid;
    USHORT min_password_length;
    USHORT password_history_length;
    ULONG password_properties;
    LARGE_INTEGER max_password_age;
    LARGE_INTEGER min_password_age;
    LARGE_INTEGER force_logoff;
    LARGE_INTEGER lockout_duration;
    LARGE_INTEGER lockout_window;
    USHORT lockout_threshold;
    LARGE_INTEGER modified_count;
    LARGE_INTEGER creation_time;
    DOMAIN_SERVER_ENABLE_STATE server_state;
    DOMAIN_SERVER_ROLE server_role;
    BOOLEAN uas_compat;
    ULONG next_rid;
    struct list users;   /* struct sam_user_obj */
    struct list groups;  /* struct sam_group_obj */
    struct list aliases; /* struct sam_alias_obj */
    PSECURITY_DESCRIPTOR sd;
    ULONG sd_len;
};

struct sam_handle_obj
{
    struct list entry;
    ULONG magic;
    enum sam_object_type type;
    ACCESS_MASK access;
    ULONG domain_id;
    ULONG rid;
    PSECURITY_DESCRIPTOR server_sd;
    ULONG server_sd_len;
};

struct sam_notification_entry
{
    struct list entry;
    ULONG info_class;
    HANDLE event;
};

/* Store operations (store.c) */
extern void sam_store_init(void);
extern void sam_store_cleanup(void);
extern void sam_store_lock(void);
extern void sam_store_unlock(void);

extern void *sam_alloc(SIZE_T size);
extern void sam_free(void *ptr);
extern WCHAR *sam_strdup(const WCHAR *s);
extern WCHAR *sam_strdup_ustr(const UNICODE_STRING *ustr);
extern PSID sam_dup_sid(PSID sid);
extern PSID sam_make_rid_sid(PSID domain_sid, ULONG rid);
extern PSECURITY_DESCRIPTOR sam_create_default_sd(PSID owner_sid, ULONG *out_len);
extern NTSTATUS sam_set_sd(PSECURITY_DESCRIPTOR *dst, ULONG *dst_len, PSECURITY_DESCRIPTOR src);
extern NTSTATUS sam_query_sd(PSECURITY_DESCRIPTOR src, ULONG src_len, PSECURITY_DESCRIPTOR *out);

extern struct sam_handle_obj *sam_alloc_handle(enum sam_object_type type, ACCESS_MASK access,
                                               ULONG domain_id, ULONG rid);
extern struct sam_handle_obj *sam_validate_handle(SAM_HANDLE handle, enum sam_object_type expected_type,
                                                  NTSTATUS *status);
extern NTSTATUS sam_close_handle_locked(SAM_HANDLE handle);

extern struct sam_domain_obj *sam_find_domain_by_id(ULONG domain_id);
extern struct sam_domain_obj *sam_find_domain_by_sid(PSID sid);
extern struct sam_domain_obj *sam_find_domain_by_name(const WCHAR *name);
extern struct sam_user_obj *sam_find_user_by_rid(struct sam_domain_obj *dom, ULONG rid);
extern struct sam_user_obj *sam_find_user_by_name(struct sam_domain_obj *dom, const WCHAR *name);
extern struct sam_group_obj *sam_find_group_by_rid(struct sam_domain_obj *dom, ULONG rid);
extern struct sam_group_obj *sam_find_group_by_name(struct sam_domain_obj *dom, const WCHAR *name);
extern struct sam_alias_obj *sam_find_alias_by_rid(struct sam_domain_obj *dom, ULONG rid);
extern struct sam_alias_obj *sam_find_alias_by_name(struct sam_domain_obj *dom, const WCHAR *name);

extern struct sam_user_obj *sam_create_user_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                                ULONG account_control, ULONG rid, BOOLEAN builtin);
extern struct sam_group_obj *sam_create_group_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                                  const WCHAR *comment, ULONG rid, BOOLEAN builtin);
extern struct sam_alias_obj *sam_create_alias_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                                  const WCHAR *comment, ULONG rid, BOOLEAN builtin);
extern void sam_free_user_obj(struct sam_user_obj *u);
extern void sam_free_group_obj(struct sam_group_obj *g);
extern void sam_free_alias_obj(struct sam_alias_obj *a);

extern NTSTATUS sam_group_add_member_locked(struct sam_group_obj *grp, ULONG rid, ULONG attrs);
extern NTSTATUS sam_group_remove_member_locked(struct sam_group_obj *grp, ULONG rid);
extern NTSTATUS sam_alias_add_member_locked(struct sam_alias_obj *alias, PSID sid);
extern NTSTATUS sam_alias_remove_member_locked(struct sam_alias_obj *alias, PSID sid);
extern void sam_remove_sid_from_domain_aliases(struct sam_domain_obj *dom, PSID sid);
extern void sam_remove_rid_from_domain_groups(struct sam_domain_obj *dom, ULONG rid);

extern void sam_notify_change(ULONG info_class);
extern NTSTATUS sam_register_notification(ULONG info_class, HANDLE event);
extern NTSTATUS sam_unregister_notification(ULONG info_class, HANDLE event);

extern BOOLEAN sam_is_valid_account_name(const UNICODE_STRING *name);
extern struct list *sam_get_domains_list(void);

#endif /* __SAMLIB_PRIVATE_H */
