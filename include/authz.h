/*
 * Copyright (C) 2016 Alistair Leslie-Hughes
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

#ifndef __AUTHZ_H__
#define __AUTHZ_H__

#ifdef __cplusplus
extern "C" {
#endif

DECLARE_HANDLE(AUTHZ_ACCESS_CHECK_RESULTS_HANDLE);
DECLARE_HANDLE(AUTHZ_CLIENT_CONTEXT_HANDLE);
DECLARE_HANDLE(AUTHZ_RESOURCE_MANAGER_HANDLE);
DECLARE_HANDLE(AUTHZ_AUDIT_EVENT_HANDLE);
DECLARE_HANDLE(AUTHZ_AUDIT_EVENT_TYPE_HANDLE);
DECLARE_HANDLE(AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE);
DECLARE_HANDLE(AUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE);

typedef AUTHZ_ACCESS_CHECK_RESULTS_HANDLE *PAUTHZ_ACCESS_CHECK_RESULTS_HANDLE;
typedef AUTHZ_CLIENT_CONTEXT_HANDLE *PAUTHZ_CLIENT_CONTEXT_HANDLE;
typedef AUTHZ_RESOURCE_MANAGER_HANDLE *PAUTHZ_RESOURCE_MANAGER_HANDLE;
typedef AUTHZ_AUDIT_EVENT_HANDLE *PAUTHZ_AUDIT_EVENT_HANDLE;
typedef AUTHZ_AUDIT_EVENT_TYPE_HANDLE *PAUTHZ_AUDIT_EVENT_TYPE_HANDLE;
typedef AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE *PAUTHZ_SECURITY_EVENT_PROVIDER_HANDLE;
typedef AUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE *PAUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE;

#define AUTHZ_RM_FLAG_NO_AUDIT                              0x00000001
#define AUTHZ_RM_FLAG_INITIALIZE_UNDER_IMPERSONATION        0x00000002
#define AUTHZ_RM_FLAG_NO_CENTRAL_ACCESS_POLICIES            0x00000004
#define AUTHZ_VALID_RM_INIT_FLAGS (AUTHZ_RM_FLAG_NO_AUDIT | \
        AUTHZ_RM_FLAG_INITIALIZE_UNDER_IMPERSONATION | \
        AUTHZ_RM_FLAG_NO_CENTRAL_ACCESS_POLICIES)

#define AUTHZ_ACCESS_CHECK_NO_DEEP_COPY_SD                  0x00000001
#define AUTHZ_GENERATE_SUCCESS_AUDIT                        0x00000001
#define AUTHZ_GENERATE_FAILURE_AUDIT                        0x00000002

#define AUTHZ_SKIP_TOKEN_GROUPS                             0x00000002
#define AUTHZ_REQUIRE_S4U_LOGON                             0x00000004
#define AUTHZ_COMPUTE_PRIVILEGES                            0x00000008

#define AUTHZ_NO_SUCCESS_AUDIT                              0x00000001
#define AUTHZ_NO_FAILURE_AUDIT                              0x00000002
#define AUTHZ_NO_ALLOC_STRINGS                              0x00000004
#define AUTHZ_WPD_CATEGORY_FLAG                             0x00000010
#define AUTHZ_VALID_OBJECT_ACCESS_AUDIT_FLAGS (AUTHZ_NO_SUCCESS_AUDIT | \
        AUTHZ_NO_FAILURE_AUDIT | AUTHZ_NO_ALLOC_STRINGS | AUTHZ_WPD_CATEGORY_FLAG)

#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_INVALID               0x00
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_INT64                 0x01
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_UINT64                0x02
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_STRING                0x03
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_FQBN                  0x04
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_SID                   0x05
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_BOOLEAN               0x06
#define AUTHZ_SECURITY_ATTRIBUTE_TYPE_OCTET_STRING          0x10

#define AUTHZ_SECURITY_ATTRIBUTE_NON_INHERITABLE            0x0001
#define AUTHZ_SECURITY_ATTRIBUTE_VALUE_CASE_SENSITIVE       0x0002
#define AUTHZ_SECURITY_ATTRIBUTES_INFORMATION_VERSION_V1    1
#define AUTHZ_SECURITY_ATTRIBUTES_INFORMATION_VERSION       AUTHZ_SECURITY_ATTRIBUTES_INFORMATION_VERSION_V1

#define AUTHZ_INIT_INFO_VERSION_V1                          1
#define AUTHZ_RPC_INIT_INFO_CLIENT_VERSION_V1               1

#define APF_AuditFailure                                    0x00000000
#define APF_AuditSuccess                                    0x00000001

typedef enum _AUTHZ_CONTEXT_INFORMATION_CLASS
{
    AuthzContextInfoUserSid = 1,
    AuthzContextInfoGroupsSids,
    AuthzContextInfoRestrictedSids,
    AuthzContextInfoPrivileges,
    AuthzContextInfoExpirationTime,
    AuthzContextInfoServerContext,
    AuthzContextInfoIdentifier,
    AuthzContextInfoSource,
    AuthzContextInfoAll,
    AuthzContextInfoAuthenticationId,
    AuthzContextInfoSecurityAttributes,
    AuthzContextInfoDeviceSids,
    AuthzContextInfoUserClaims,
    AuthzContextInfoDeviceClaims,
    AuthzContextInfoAppContainerSid,
    AuthzContextInfoCapabilitySids
} AUTHZ_CONTEXT_INFORMATION_CLASS;

typedef enum _AUTHZ_AUDIT_EVENT_INFORMATION_CLASS
{
    AuthzAuditEventInfoFlags = 1,
    AuthzAuditEventInfoOperationType,
    AuthzAuditEventInfoObjectType,
    AuthzAuditEventInfoObjectName,
    AuthzAuditEventInfoAdditionalInfo
} AUTHZ_AUDIT_EVENT_INFORMATION_CLASS;

typedef enum _AUTHZ_SECURITY_ATTRIBUTE_OPERATION
{
    AUTHZ_SECURITY_ATTRIBUTE_OPERATION_NONE = 0,
    AUTHZ_SECURITY_ATTRIBUTE_OPERATION_REPLACE_ALL,
    AUTHZ_SECURITY_ATTRIBUTE_OPERATION_ADD,
    AUTHZ_SECURITY_ATTRIBUTE_OPERATION_DELETE,
    AUTHZ_SECURITY_ATTRIBUTE_OPERATION_REPLACE
} AUTHZ_SECURITY_ATTRIBUTE_OPERATION, *PAUTHZ_SECURITY_ATTRIBUTE_OPERATION;

typedef enum _AUTHZ_SID_OPERATION
{
    AUTHZ_SID_OPERATION_NONE = 0,
    AUTHZ_SID_OPERATION_REPLACE_ALL,
    AUTHZ_SID_OPERATION_ADD,
    AUTHZ_SID_OPERATION_DELETE,
    AUTHZ_SID_OPERATION_REPLACE
} AUTHZ_SID_OPERATION, *PAUTHZ_SID_OPERATION;

typedef enum _AUDIT_PARAM_TYPE
{
    APT_None = 1,
    APT_String,
    APT_Ulong,
    APT_Pointer,
    APT_Sid,
    APT_LogonId,
    APT_ObjectTypeList,
    APT_Luid,
    APT_Guid,
    APT_Time,
    APT_Int64,
    APT_IpAddress,
    APT_LogonIdWithSid
} AUDIT_PARAM_TYPE;

typedef struct _AUDIT_PARAM
{
    AUDIT_PARAM_TYPE Type;
    ULONG Length;
    DWORD Flags;
    union
    {
        ULONG_PTR Data0;
        WCHAR *String;
        ULONG_PTR u;
        SID *psid;
        GUID *pguid;
        ULONG LogonId_LowPart;
        void *pObjectTypes;
        void *pIpAddress;
    } DUMMYUNIONNAME;
    union
    {
        ULONG_PTR Data1;
        LONG LogonId_HighPart;
    } DUMMYUNIONNAME2;
} AUDIT_PARAM, *PAUDIT_PARAM;

typedef struct _AUDIT_PARAMS
{
    ULONG Length;
    DWORD Flags;
    USHORT Count;
    AUDIT_PARAM *Parameters;
} AUDIT_PARAMS, *PAUDIT_PARAMS;

typedef struct _AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE
{
    ULONG64 Version;
    WCHAR *pName;
} AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE, *PAUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE;

typedef struct _AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE
{
    void *pValue;
    ULONG ValueLength;
} AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE, *PAUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE;

typedef struct _AUTHZ_SECURITY_ATTRIBUTE_V1
{
    WCHAR *pName;
    USHORT ValueType;
    USHORT Reserved;
    ULONG Flags;
    ULONG ValueCount;
    union
    {
        LONG64 *pInt64;
        ULONG64 *pUint64;
        WCHAR **ppString;
        PAUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE pFqbn;
        PAUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE pOctetString;
    } Values;
} AUTHZ_SECURITY_ATTRIBUTE_V1, *PAUTHZ_SECURITY_ATTRIBUTE_V1;

typedef struct _AUTHZ_SECURITY_ATTRIBUTES_INFORMATION
{
    USHORT Version;
    USHORT Reserved;
    ULONG AttributeCount;
    union
    {
        PAUTHZ_SECURITY_ATTRIBUTE_V1 pAttributeV1;
    } Attribute;
} AUTHZ_SECURITY_ATTRIBUTES_INFORMATION, *PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION;

typedef BOOL (CALLBACK *PFN_AUTHZ_COMPUTE_DYNAMIC_GROUPS) (
        AUTHZ_CLIENT_CONTEXT_HANDLE handle, void *args,
        PSID_AND_ATTRIBUTES *sid_attr_array, DWORD *sid_cnt,
        PSID_AND_ATTRIBUTES *restricted_sid_attr_array,
        DWORD *restricted_sid_cnt);

typedef BOOL (CALLBACK *PFN_AUTHZ_DYNAMIC_ACCESS_CHECK) (
        AUTHZ_CLIENT_CONTEXT_HANDLE handle, PACE_HEADER ace,
        void *args, BOOL *ace_applicable);

typedef VOID (CALLBACK *PFN_AUTHZ_FREE_DYNAMIC_GROUPS) (
        PSID_AND_ATTRIBUTES sid_attr_array);

typedef BOOL (CALLBACK *PFN_AUTHZ_GET_CENTRAL_ACCESS_POLICY) (
        AUTHZ_CLIENT_CONTEXT_HANDLE handle, PSID capid,
        void *args, BOOL *central_access_policy_applicable,
        void **central_access_policy);

typedef VOID (CALLBACK *PFN_AUTHZ_FREE_CENTRAL_ACCESS_POLICY) (
        void *central_access_policy);

typedef struct _AUTHZ_INIT_INFO
{
    USHORT version;
    const WCHAR *szResourceManagerName;
    PFN_AUTHZ_DYNAMIC_ACCESS_CHECK pfnDynamicAccessCheck;
    PFN_AUTHZ_COMPUTE_DYNAMIC_GROUPS pfnComputeDynamicGroups;
    PFN_AUTHZ_FREE_DYNAMIC_GROUPS pfnFreeDynamicGroups;
    PFN_AUTHZ_GET_CENTRAL_ACCESS_POLICY pfnGetCentralAccessPolicy;
    PFN_AUTHZ_FREE_CENTRAL_ACCESS_POLICY pfnFreeCentralAccessPolicy;
} AUTHZ_INIT_INFO, *PAUTHZ_INIT_INFO;

typedef struct _AUTHZ_RPC_INIT_INFO_CLIENT
{
    USHORT version;
    WCHAR *ObjectUuid;
    WCHAR *ProtSeq;
    WCHAR *NetworkAddr;
    WCHAR *Endpoint;
    WCHAR *Options;
    WCHAR *ServerSpn;
} AUTHZ_RPC_INIT_INFO_CLIENT, *PAUTHZ_RPC_INIT_INFO_CLIENT;

typedef struct _AUTHZ_REGISTRATION_OBJECT_TYPE_NAME_OFFSET
{
    WCHAR *szObjectTypeName;
    DWORD dwOffset;
} AUTHZ_REGISTRATION_OBJECT_TYPE_NAME_OFFSET, *PAUTHZ_REGISTRATION_OBJECT_TYPE_NAME_OFFSET;

typedef struct _AUTHZ_ACCESS_REQUEST
{
    ACCESS_MASK       DesiredAccess;
    PSID              PrincipalSelfSid;
    POBJECT_TYPE_LIST ObjectTypeList;
    DWORD             ObjectTypeListLength;
    void              *OptionalArguments;
} AUTHZ_ACCESS_REQUEST, *PAUTHZ_ACCESS_REQUEST;

typedef struct _AUTHZ_ACCESS_REPLY
{
    DWORD       ResultListLength;
    ACCESS_MASK *GrantedAccessMask;
    DWORD       *SaclEvaluationResults;
    DWORD       *Error;
} AUTHZ_ACCESS_REPLY, *PAUTHZ_ACCESS_REPLY;

typedef struct _AUTHZ_SOURCE_SCHEMA_REGISTRATION
{
    DWORD dwFlags;
    WCHAR *szEventSourceName;
    WCHAR *szEventMessageFile;
    WCHAR *szEventSourceXmlSchemaFile;
    WCHAR *szEventAccessStringsFile;
    WCHAR *szExecutableImagePath;

    union
    {
        void *pReserved;
        GUID *pProviderGuid;
    } DUMMYUNIONNAME;

    DWORD dwObjectTypeNameCount;
    AUTHZ_REGISTRATION_OBJECT_TYPE_NAME_OFFSET ObjectTypeNames[ANYSIZE_ARRAY];
} AUTHZ_SOURCE_SCHEMA_REGISTRATION, *PAUTHZ_SOURCE_SCHEMA_REGISTRATION;

BOOL WINAPI AuthzAccessCheck(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply,
        AUTHZ_ACCESS_CHECK_RESULTS_HANDLE *access_check_result);
BOOL WINAPI AuthzAddSidsToContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PSID_AND_ATTRIBUTES sids, DWORD sid_count, PSID_AND_ATTRIBUTES restricted_sids,
        DWORD restricted_sid_count, PAUTHZ_CLIENT_CONTEXT_HANDLE new_client_context);
BOOL WINAPI AuthzCachedAccessCheck(DWORD flags,
        AUTHZ_ACCESS_CHECK_RESULTS_HANDLE access_check_result,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        AUTHZ_ACCESS_REPLY *reply);
BOOL WINAPI AuthzEnumerateSecurityEventSources(DWORD flags,
        PAUTHZ_SOURCE_SCHEMA_REGISTRATION buffer, DWORD *count, DWORD *length);
BOOL WINAPI AuthzEvaluateSacl(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, PACL sacl, ACCESS_MASK granted_access,
        BOOL access_granted, BOOL *generate_audit);
BOOL WINAPI AuthzFreeAuditEvent(AUTHZ_AUDIT_EVENT_HANDLE audit_event);
BOOL WINAPI AuthzFreeCentralAccessPolicyCache(void);
BOOL WINAPI AuthzFreeContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context);
BOOL WINAPI AuthzFreeHandle(AUTHZ_ACCESS_CHECK_RESULTS_HANDLE access_check_result);
BOOL WINAPI AuthzFreeResourceManager(AUTHZ_RESOURCE_MANAGER_HANDLE handle);
BOOL WINAPI AuthzGetInformationFromContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS info_class, DWORD buffer_size,
        DWORD *size_required, void *buffer);
BOOL WINAPI AuthzInitializeCompoundContext(AUTHZ_CLIENT_CONTEXT_HANDLE user_context,
        AUTHZ_CLIENT_CONTEXT_HANDLE device_context,
        PAUTHZ_CLIENT_CONTEXT_HANDLE compound_context);
BOOL WINAPI AuthzInitializeContextFromAuthzContext(DWORD flags,
        AUTHZ_CLIENT_CONTEXT_HANDLE client_context, LARGE_INTEGER *expiration_time,
        LUID id, void *dynamic_group, PAUTHZ_CLIENT_CONTEXT_HANDLE new_client_context);
BOOL WINAPI AuthzInitializeContextFromSid(DWORD flags, PSID sid,
        AUTHZ_RESOURCE_MANAGER_HANDLE resource_manager, LARGE_INTEGER *expire_time,
        LUID id, void *dynamic_group, AUTHZ_CLIENT_CONTEXT_HANDLE *client_context);
BOOL WINAPI AuthzInitializeContextFromToken(DWORD flags, HANDLE token_handle,
        AUTHZ_RESOURCE_MANAGER_HANDLE resource_manager, LARGE_INTEGER *expire_time,
        LUID id, void *dynamic_group, AUTHZ_CLIENT_CONTEXT_HANDLE *client_context);
BOOL WINAPIV AuthzInitializeObjectAccessAuditEvent(DWORD flags,
        AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info,
        PAUTHZ_AUDIT_EVENT_HANDLE audit_event, DWORD additional_param_count, ...);
BOOL WINAPIV AuthzInitializeObjectAccessAuditEvent2(DWORD flags,
        AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info,
        WCHAR *additional_info2, PAUTHZ_AUDIT_EVENT_HANDLE audit_event,
        DWORD additional_param_count, ...);
BOOL WINAPI AuthzInitializeRemoteResourceManager(PAUTHZ_RPC_INIT_INFO_CLIENT rpc_init_info,
        PAUTHZ_RESOURCE_MANAGER_HANDLE resource_manager);
BOOL WINAPI AuthzInitializeResourceManager(DWORD flags, PFN_AUTHZ_DYNAMIC_ACCESS_CHECK access_checker,
        PFN_AUTHZ_COMPUTE_DYNAMIC_GROUPS compute_dyn_groups, PFN_AUTHZ_FREE_DYNAMIC_GROUPS free_dyn_groups,
        const WCHAR *managername, AUTHZ_RESOURCE_MANAGER_HANDLE *handle);
BOOL WINAPI AuthzInitializeResourceManagerEx(DWORD flags, PAUTHZ_INIT_INFO init_info,
        PAUTHZ_RESOURCE_MANAGER_HANDLE resource_manager);
BOOL WINAPI AuthzInstallSecurityEventSource(DWORD flags, AUTHZ_SOURCE_SCHEMA_REGISTRATION *registration);
BOOL WINAPI AuthzModifyClaims(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS claim_class,
        PAUTHZ_SECURITY_ATTRIBUTE_OPERATION operations,
        PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION claims);
BOOL WINAPI AuthzModifySecurityAttributes(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PAUTHZ_SECURITY_ATTRIBUTE_OPERATION operations,
        PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION attributes);
BOOL WINAPI AuthzModifySids(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS sid_class,
        PAUTHZ_SID_OPERATION operations, PTOKEN_GROUPS sids);
BOOL WINAPI AuthzOpenObjectAudit(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply);
BOOL WINAPI AuthzRegisterCapChangeNotification(
        PAUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE subscription,
        LPTHREAD_START_ROUTINE callback, void *context);
BOOL WINAPI AuthzRegisterSecurityEventSource(DWORD flags, const WCHAR *event_source_name,
        PAUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider);
BOOL WINAPIV AuthzReportSecurityEvent(DWORD flags,
        AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider, DWORD audit_id,
        PSID user_sid, DWORD count, ...);
BOOL WINAPI AuthzReportSecurityEventFromParams(DWORD flags,
        AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider, DWORD audit_id,
        PSID user_sid, PAUDIT_PARAMS params);
BOOL WINAPI AuthzSetAppContainerInformation(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PSID app_container_sid, DWORD capability_count, PSID_AND_ATTRIBUTES capability_sids);
BOOL WINAPI AuthzUninstallSecurityEventSource(DWORD flags, const WCHAR *event_source_name);
BOOL WINAPI AuthzUnregisterCapChangeNotification(
        AUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE subscription);
BOOL WINAPI AuthzUnregisterSecurityEventSource(DWORD flags,
        PAUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider);

#ifdef __cplusplus
}
#endif

#endif
