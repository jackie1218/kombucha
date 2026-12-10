/*
 * Security functions
 *
 * Copyright 1996-1998 Marcus Meissner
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

#if 0
#pragma makedep unix
#endif

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "unix_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/***********************************************************************
 *             NtCreateToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateToken( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                               TOKEN_TYPE type, LUID *auth_id, LARGE_INTEGER *expire, TOKEN_USER *user,
                               TOKEN_GROUPS *groups, TOKEN_PRIVILEGES *privs, TOKEN_OWNER *owner,
                               TOKEN_PRIMARY_GROUP *group, TOKEN_DEFAULT_DACL *dacl, TOKEN_SOURCE *source)
{
    SECURITY_IMPERSONATION_LEVEL level = SecurityAnonymous;
    unsigned int status, i, *attrs;
    data_size_t objattr_size, sid_size, size;
    struct object_attributes *objattr;
    void *sid_info;
    BYTE *p;
    SID *sid;

    TRACE( "(%p,0x%08x,%p,%d,%p,%p,%p,%p,%p,%p,%p,%p,%p)\n", handle, access, attr,
            type, auth_id, expire, user, groups, privs, owner, group, dacl, source );

    *handle = 0;
    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &objattr_size ))) return status;

    if (attr->SecurityQualityOfService)
    {
        SECURITY_QUALITY_OF_SERVICE *qos = attr->SecurityQualityOfService;
        TRACE( "ObjectAttributes->SecurityQualityOfService = {%d, %d, %d, %s}\n",
               qos->Length, qos->ImpersonationLevel, qos->ContextTrackingMode,
               qos->EffectiveOnly ? "TRUE" : "FALSE");
        level = qos->ImpersonationLevel;
    }

    /* User SID + Owner SID + Primary group SID + Group attribute array + Group SID array */
    sid = user->User.Sid;
    sid_size = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );

    sid = owner->Owner;
    sid_size += offsetof( SID, SubAuthority[sid->SubAuthorityCount] );

    sid = group->PrimaryGroup;
    sid_size += offsetof( SID, SubAuthority[sid->SubAuthorityCount] );

    sid_size += groups->GroupCount * sizeof( attrs[0] );

    for (i = 0; i < groups->GroupCount; i++)
    {
        sid = groups->Groups[i].Sid;
        sid_size += offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
    }

    sid_info = malloc( sid_size );
    if (!sid_info)
    {
        free( objattr );
        return STATUS_NO_MEMORY;
    }

    p = sid_info;
    sid = user->User.Sid;
    size = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
    memcpy( p, sid, size );
    p += size;

    sid = owner->Owner;
    size = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
    memcpy( p, sid, size );
    p += size;

    sid = group->PrimaryGroup;
    size = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
    memcpy( p, sid, size );
    p += size;

    attrs = (unsigned int *)p;
    p = (BYTE *)&attrs[groups->GroupCount];
    for (i = 0; i < groups->GroupCount; i++)
    {
        sid = groups->Groups[i].Sid;
        attrs[i] = groups->Groups[i].Attributes;
        size = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        memcpy( p, sid, size );
        p += size;
    }

    SERVER_START_REQ( create_token )
    {
        req->auth_id.low_part = auth_id->LowPart;
        req->auth_id.high_part = auth_id->HighPart;
        if (source)
        {
            req->source_id.low_part = source->SourceIdentifier.LowPart;
            req->source_id.high_part = source->SourceIdentifier.HighPart;
            memcpy( &req->source_name_lo, source->SourceName, 4 );
            memcpy( &req->source_name_hi, source->SourceName + 4, 4 );
        }
        req->access = access;
        req->primary = (type == TokenPrimary);
        req->impersonation_level = level;
        req->expire = expire->QuadPart;

        wine_server_add_data( req, objattr, objattr_size );

        req->group_count = groups->GroupCount;
        wine_server_add_data( req, sid_info, sid_size );

        req->priv_count = privs->PrivilegeCount;
        wine_server_add_data( req, privs->Privileges, privs->PrivilegeCount * sizeof(privs->Privileges[0]) );

        if (dacl && dacl->DefaultDacl)
            wine_server_add_data( req, dacl->DefaultDacl, dacl->DefaultDacl->AclSize );

        status = wine_server_call( req );
        if (!status) *handle = wine_server_ptr_handle( reply->token );
    }
    SERVER_END_REQ;

    free( sid_info );
    free( objattr );

    return status;
}


/***********************************************************************
 *             NtOpenProcessToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenProcessToken( HANDLE process, DWORD access, HANDLE *handle )
{
    return NtOpenProcessTokenEx( process, access, 0, handle );
}


/***********************************************************************
 *             NtOpenProcessTokenEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenProcessTokenEx( HANDLE process, DWORD access, DWORD attributes, HANDLE *handle )
{
    unsigned int ret;

    TRACE( "(%p,0x%08x,0x%08x,%p)\n", process, access, attributes, handle );

    if (!handle || !virtual_check_buffer_for_write( handle, sizeof(*handle) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)handle & (sizeof(HANDLE) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    *handle = 0;

    SERVER_START_REQ( open_token )
    {
        req->handle     = wine_server_obj_handle( process );
        req->access     = access;
        req->attributes = attributes & 0x00001DF2;
        req->flags      = 0;
        ret = wine_server_call( req );
        if (!ret) *handle = wine_server_ptr_handle( reply->token );
    }
    SERVER_END_REQ;
    return ret;
}


/***********************************************************************
 *             NtOpenThreadToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenThreadToken( HANDLE thread, DWORD access, BOOLEAN self, HANDLE *handle )
{
    return NtOpenThreadTokenEx( thread, access, self, 0, handle );
}


/***********************************************************************
 *             NtOpenThreadTokenEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenThreadTokenEx( HANDLE thread, DWORD access, BOOLEAN self, DWORD attributes,
                                     HANDLE *handle )
{
    unsigned int ret;

    TRACE( "(%p,0x%08x,%u,0x%08x,%p)\n", thread, access, self, attributes, handle );

    if (!handle || !virtual_check_buffer_for_write( handle, sizeof(*handle) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)handle & (sizeof(HANDLE) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    *handle = 0;

    SERVER_START_REQ( open_token )
    {
        req->handle     = wine_server_obj_handle( thread );
        req->access     = access;
        req->attributes = attributes & 0x00001DF2;
        req->flags      = OPEN_TOKEN_THREAD;
        if (self) req->flags |= OPEN_TOKEN_AS_SELF;
        ret = wine_server_call( req );
        if (!ret) *handle = wine_server_ptr_handle( reply->token );
    }
    SERVER_END_REQ;
    return ret;
}


/***********************************************************************
 *             NtDuplicateToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtDuplicateToken( HANDLE token, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                  BOOLEAN effective_only, TOKEN_TYPE type, HANDLE *handle )
{
    SECURITY_IMPERSONATION_LEVEL level = SecurityAnonymous;
    unsigned int status;
    data_size_t len;
    struct object_attributes *objattr;

    if (!handle || !virtual_check_buffer_for_write( handle, sizeof(*handle) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)handle & (sizeof(HANDLE) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    *handle = 0;

    if (type != TokenPrimary && type != TokenImpersonation)
        return STATUS_INVALID_PARAMETER;

    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return status;

    if (attr && attr->SecurityQualityOfService)
    {
        SECURITY_QUALITY_OF_SERVICE *qos = attr->SecurityQualityOfService;
        if (!virtual_check_buffer_for_read( qos, sizeof(*qos) ))
        {
            free( objattr );
            return STATUS_ACCESS_VIOLATION;
        }
        TRACE( "ObjectAttributes->SecurityQualityOfService = {%d, %d, %d, %s}\n",
               qos->Length, qos->ImpersonationLevel, qos->ContextTrackingMode,
               qos->EffectiveOnly ? "TRUE" : "FALSE");
        if (qos->ImpersonationLevel < SecurityAnonymous || qos->ImpersonationLevel > SecurityDelegation)
        {
            free( objattr );
            return STATUS_BAD_IMPERSONATION_LEVEL;
        }
        level = qos->ImpersonationLevel;
    }

    SERVER_START_REQ( duplicate_token )
    {
        req->handle              = wine_server_obj_handle( token );
        req->access              = access;
        req->primary             = (type == TokenPrimary);
        req->impersonation_level = level;
        req->effective_only      = effective_only != 0;
        wine_server_add_data( req, objattr, len );
        status = wine_server_call( req );
        if (!status) *handle = wine_server_ptr_handle( reply->new_handle );
    }
    SERVER_END_REQ;
    free( objattr );
    return status;
}

static const char *debugstr_TokenInformationClass( TOKEN_INFORMATION_CLASS class )
{
    static const char * const names[] =
    {
        NULL,
        "TokenUser",
        "TokenGroups",
        "TokenPrivileges",
        "TokenOwner",
        "TokenPrimaryGroup",
        "TokenDefaultDacl",
        "TokenSource",
        "TokenType",
        "TokenImpersonationLevel",
        "TokenStatistics",
        "TokenRestrictedSids",
        "TokenSessionId",
        "TokenGroupsAndPrivileges",
        "TokenSessionReference",
        "TokenSandBoxInert",
        "TokenAuditPolicy",
        "TokenOrigin",
        "TokenElevationType",
        "TokenLinkedToken",
        "TokenElevation",
        "TokenHasRestrictions",
        "TokenAccessInformation",
        "TokenVirtualizationAllowed",
        "TokenVirtualizationEnabled",
        "TokenIntegrityLevel",
        "TokenUIAccess",
        "TokenMandatoryPolicy",
        "TokenLogonSid",
        "TokenIsAppContainer",
        "TokenCapabilities",
        "TokenAppContainerSid",
        "TokenAppContainerNumber",
        "TokenUserClaimAttributes",
        "TokenDeviceClaimAttributes",
        "TokenRestrictedUserClaimAttributes",
        "TokenRestrictedDeviceClaimAttributes",
        "TokenDeviceGroups",
        "TokenRestrictedDeviceGroups",
        "TokenSecurityAttributes",
        "TokenIsRestricted",
        "TokenProcessTrustLevel",
        "TokenPrivateNameSpace",
        "TokenSingletonAttributes",
        "TokenBnoIsolation",
        "TokenChildProcessFlags",
        "TokenIsLessPrivilegedAppContainer",
        "TokenIsSandboxed",
        "TokenIsAppSilo",
        "TokenLoggingInformation",
    };

    if (class < ARRAY_SIZE(names) && names[class]) return names[class];
    return wine_dbg_sprintf( "%u", class );
}

struct token_security_attributes_hdr
{
    USHORT Version;
    USHORT Reserved;
    ULONG  AttributeCount;
    void  *pAttributeV1;
};

struct token_bno_isolation_info
{
    WCHAR  *IsolationPrefix;
    BOOLEAN IsolationEnabled;
};

struct token_access_info_full
{
    SID_AND_ATTRIBUTES_HASH *SidHash;
    SID_AND_ATTRIBUTES_HASH *RestrictedSidHash;
    TOKEN_PRIVILEGES        *Privileges;
    LUID                     AuthenticationId;
    TOKEN_TYPE               TokenType;
    SECURITY_IMPERSONATION_LEVEL ImpersonationLevel;
    TOKEN_MANDATORY_POLICY   MandatoryPolicy;
    DWORD                    Flags;
    DWORD                    AppContainerNumber;
    PSID                     PackageSid;
    SID_AND_ATTRIBUTES_HASH *CapabilitiesHash;
    PSID                     TrustLevelSid;
    void                    *SecurityAttributes;
};

static int is_valid_query_token_class( TOKEN_INFORMATION_CLASS class )
{
    switch ((unsigned int)class)
    {
    case TokenUser:
    case TokenGroups:
    case TokenPrivileges:
    case TokenOwner:
    case TokenPrimaryGroup:
    case TokenDefaultDacl:
    case TokenSource:
    case TokenType:
    case TokenImpersonationLevel:
    case TokenStatistics:
    case TokenRestrictedSids:
    case TokenSessionId:
    case TokenGroupsAndPrivileges:
    case TokenSandBoxInert:
    case TokenAuditPolicy:
    case TokenOrigin:
    case TokenElevationType:
    case TokenLinkedToken:
    case TokenElevation:
    case TokenHasRestrictions:
    case TokenAccessInformation:
    case TokenVirtualizationAllowed:
    case TokenVirtualizationEnabled:
    case TokenIntegrityLevel:
    case TokenUIAccess:
    case TokenMandatoryPolicy:
    case TokenLogonSid:
    case TokenIsAppContainer:
    case TokenCapabilities:
    case TokenAppContainerSid:
    case TokenAppContainerNumber:
    case TokenUserClaimAttributes:
    case TokenDeviceClaimAttributes:
    case TokenDeviceGroups:
    case TokenSecurityAttributes:
    case TokenIsRestricted:
    case TokenProcessTrustLevel:
    case TokenPrivateNameSpace:
    case TokenSingletonAttributes:
    case TokenBnoIsolation:
    case TokenIsSandboxed:
    case TokenIsAppSilo:
        return 1;
    default:
        return 0;
    }
}

static NTSTATUS query_token_groups_raw( HANDLE token, unsigned int which, unsigned int attr_mask,
                                        void **buf_out, ULONG *count_out, ULONG *sid_len_out )
{
    ULONG cap = 256;
    unsigned int status;

    for (;;)
    {
        void *buf = malloc( cap );
        ULONG attr_len = 0, sid_len = 0;
        if (!buf) return STATUS_NO_MEMORY;

        SERVER_START_REQ( get_token_groups )
        {
            req->handle = wine_server_obj_handle( token );
            req->attr_mask = attr_mask;
            req->which = which;
            wine_server_set_reply( req, buf, cap );
            status = wine_server_call( req );
            attr_len = reply->attr_len;
            sid_len = reply->sid_len;
        }
        SERVER_END_REQ;

        if (status == STATUS_BUFFER_TOO_SMALL)
        {
            free( buf );
            cap = attr_len + sid_len;
            if (!cap) cap = 16;
            continue;
        }
        if (status)
        {
            free( buf );
            return status;
        }
        *buf_out = buf;
        *count_out = attr_len / sizeof(unsigned int);
        *sid_len_out = sid_len;
        return STATUS_SUCCESS;
    }
}

static NTSTATUS query_token_sid_raw( HANDLE token, unsigned int which_sid,
                                     void **buf_out, ULONG *sid_len_out )
{
    ULONG cap = SECURITY_MAX_SID_SIZE;
    unsigned int status;
    void *buf = malloc( cap );
    ULONG sid_len = 0;

    if (!buf) return STATUS_NO_MEMORY;
    SERVER_START_REQ( get_token_sid )
    {
        req->handle = wine_server_obj_handle( token );
        req->which_sid = which_sid;
        wine_server_set_reply( req, buf, cap );
        status = wine_server_call( req );
        sid_len = reply->sid_len;
    }
    SERVER_END_REQ;
    if (status)
    {
        free( buf );
        return status;
    }
    if (!sid_len)
    {
        free( buf );
        *buf_out = NULL;
        *sid_len_out = 0;
        return STATUS_SUCCESS;
    }
    *buf_out = buf;
    *sid_len_out = sid_len;
    return STATUS_SUCCESS;
}

static NTSTATUS query_token_privs_raw( HANDLE token, void **buf_out, ULONG *len_out )
{
    ULONG cap = 512;
    unsigned int status;

    for (;;)
    {
        void *buf = malloc( cap );
        ULONG needed = 0;
        if (!buf) return STATUS_NO_MEMORY;

        SERVER_START_REQ( get_token_privileges )
        {
            req->handle = wine_server_obj_handle( token );
            wine_server_set_reply( req, buf, cap );
            status = wine_server_call( req );
            needed = reply->len;
        }
        SERVER_END_REQ;

        if (status == STATUS_BUFFER_TOO_SMALL)
        {
            free( buf );
            cap = needed ? needed : 16;
            continue;
        }
        if (status)
        {
            free( buf );
            return status;
        }
        *buf_out = buf;
        *len_out = needed;
        return STATUS_SUCCESS;
    }
}

/***********************************************************************
 *             NtQueryInformationToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryInformationToken( HANDLE token, TOKEN_INFORMATION_CLASS class,
                                         void *info, ULONG length, ULONG *retlen )
{
    unsigned int status = STATUS_SUCCESS;

    TRACE( "(%p,%s,%p,%d,%p)\n", token, debugstr_TokenInformationClass(class), info, length, retlen );

    /* 1. Probe output buffers FIRST (ReturnLength is mandatory) */
    if (!retlen || !virtual_check_buffer_for_write( retlen, sizeof(*retlen) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)retlen & 3)
        return STATUS_DATATYPE_MISALIGNMENT;
    if (length)
    {
        if (!info || !virtual_check_buffer_for_write( info, length ))
            return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)info & 3)
            return STATUS_DATATYPE_MISALIGNMENT;
    }

    /* 2. Validate TokenInformationClass BEFORE handle reference */
    if (!is_valid_query_token_class( class ))
        return STATUS_INVALID_INFO_CLASS;

    /* 3. Special pre-handle exact length check for TokenElevation (20) ONLY */
    if (class == TokenElevation)
    {
        *retlen = sizeof(TOKEN_ELEVATION);
        if (length != sizeof(TOKEN_ELEVATION))
            return STATUS_INFO_LENGTH_MISMATCH;
    }

    switch (class)
    {
    case TokenUser:
    case TokenIntegrityLevel:
    {
        void *sid_buf = NULL;
        ULONG sid_len = 0, needed;
        status = query_token_sid_raw( token, class, &sid_buf, &sid_len );
        if (status) return status;
        needed = sizeof(TOKEN_USER) + sid_len;
        *retlen = needed;
        if (length < needed)
        {
            free( sid_buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            TOKEN_USER *tuser = info;
            PSID sid = tuser + 1;
            tuser->User.Sid = sid;
            tuser->User.Attributes = (class == TokenIntegrityLevel)
                ? (SE_GROUP_INTEGRITY | SE_GROUP_INTEGRITY_ENABLED) : 0;
            memcpy( sid, sid_buf, sid_len );
        }
        free( sid_buf );
        return STATUS_SUCCESS;
    }

    case TokenOwner:
    case TokenPrimaryGroup:
    case TokenAppContainerSid:
    case TokenProcessTrustLevel:
    {
        void *sid_buf = NULL;
        ULONG sid_len = 0, needed;
        status = query_token_sid_raw( token, class, &sid_buf, &sid_len );
        if (status) return status;
        needed = sizeof(PVOID) + sid_len;
        *retlen = needed;
        if (length < needed)
        {
            free( sid_buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        if (sid_buf && sid_len)
        {
            TOKEN_OWNER *towner = info;
            PSID sid = towner + 1;
            towner->Owner = sid;
            memcpy( sid, sid_buf, sid_len );
        }
        else
        {
            *(void **)info = NULL;
        }
        free( sid_buf );
        return STATUS_SUCCESS;
    }

    case TokenGroups:
    case TokenRestrictedSids:
    case TokenLogonSid:
    case TokenCapabilities:
    {
        void *buffer = NULL;
        ULONG i, count = 0, sid_len = 0, needed_size;
        unsigned int which = (class == TokenRestrictedSids) ? 1 : (class == TokenCapabilities) ? 2 : 0;
        unsigned int attr_mask = (class == TokenLogonSid) ? SE_GROUP_LOGON_ID : 0;

        status = query_token_groups_raw( token, which, attr_mask, &buffer, &count, &sid_len );
        if (status) return status;

        needed_size = offsetof( TOKEN_GROUPS, Groups[count] ) + sid_len;
        *retlen = needed_size;
        if (length < needed_size)
        {
            free( buffer );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            TOKEN_GROUPS *groups = info;
            unsigned int *attr = buffer;
            SID *sids = (SID *)&groups->Groups[count];

            groups->GroupCount = count;
            if (sid_len) memcpy( sids, attr + count, sid_len );
            for (i = 0; i < count; i++)
            {
                groups->Groups[i].Attributes = attr[i];
                groups->Groups[i].Sid = sids;
                sids = (SID *)((char *)sids + offsetof( SID, SubAuthority[sids->SubAuthorityCount] ));
            }
        }
        free( buffer );
        return STATUS_SUCCESS;
    }

    case TokenDeviceGroups:
    {
        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status) return status;
        *retlen = sizeof(TOKEN_GROUPS);
        if (length < sizeof(TOKEN_GROUPS)) return STATUS_BUFFER_TOO_SMALL;
        memset( info, 0, sizeof(TOKEN_GROUPS) );
        return STATUS_SUCCESS;
    }

    case TokenPrivileges:
    {
        void *buf = NULL;
        ULONG priv_len = 0, needed;
        status = query_token_privs_raw( token, &buf, &priv_len );
        if (status) return status;
        needed = FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) + priv_len;
        *retlen = needed;
        if (length < needed)
        {
            free( buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            TOKEN_PRIVILEGES *tpriv = info;
            tpriv->PrivilegeCount = priv_len / sizeof(LUID_AND_ATTRIBUTES);
            if (priv_len) memcpy( tpriv->Privileges, buf, priv_len );
        }
        free( buf );
        return STATUS_SUCCESS;
    }

    case TokenDefaultDacl:
    {
        ULONG cap = 256, acl_len = 0, needed;
        void *buf;
        for (;;)
        {
            if (!(buf = malloc( cap ))) return STATUS_NO_MEMORY;
            SERVER_START_REQ( get_token_default_dacl )
            {
                req->handle = wine_server_obj_handle( token );
                wine_server_set_reply( req, buf, cap );
                status = wine_server_call( req );
                acl_len = reply->acl_len;
            }
            SERVER_END_REQ;
            if (status == STATUS_BUFFER_TOO_SMALL)
            {
                free( buf );
                cap = acl_len ? acl_len : 16;
                continue;
            }
            break;
        }
        if (status) { free( buf ); return status; }
        needed = sizeof(TOKEN_DEFAULT_DACL) + acl_len;
        *retlen = needed;
        if (length < needed)
        {
            free( buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            TOKEN_DEFAULT_DACL *default_dacl = info;
            if (acl_len)
            {
                ACL *acl = (ACL *)(default_dacl + 1);
                memcpy( acl, buf, acl_len );
                default_dacl->DefaultDacl = acl;
            }
            else
            {
                default_dacl->DefaultDacl = NULL;
            }
        }
        free( buf );
        return STATUS_SUCCESS;
    }

    case TokenSource:
    {
        TOKEN_SOURCE src;
        SERVER_START_REQ( get_token_ext_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->access = TOKEN_QUERY_SOURCE;
            if (!(status = wine_server_call( req )))
            {
                memcpy( src.SourceName, &reply->source_name_lo, 4 );
                memcpy( src.SourceName + 4, &reply->source_name_hi, 4 );
                src.SourceIdentifier.LowPart  = reply->source_id.low_part;
                src.SourceIdentifier.HighPart = reply->source_id.high_part;
            }
        }
        SERVER_END_REQ;
        if (status) return status;
        *retlen = sizeof(TOKEN_SOURCE);
        if (length < sizeof(TOKEN_SOURCE)) return STATUS_BUFFER_TOO_SMALL;
        *(TOKEN_SOURCE *)info = src;
        return STATUS_SUCCESS;
    }

    case TokenType:
    case TokenImpersonationLevel:
    case TokenStatistics:
    case TokenSessionId:
    case TokenElevationType:
    case TokenElevation:
    case TokenSandBoxInert:
    case TokenHasRestrictions:
    case TokenVirtualizationAllowed:
    case TokenVirtualizationEnabled:
    case TokenUIAccess:
    case TokenIsAppContainer:
    case TokenIsRestricted:
    case TokenPrivateNameSpace:
    case TokenIsSandboxed:
    case TokenIsAppSilo:
    {
        struct
        {
            LUID token_id, modified_id, auth_id;
            ULONG session_id, flags;
            int primary, imp_level, elev_type, is_elevated, group_count, priv_count;
        } ti;
        abstime_t expire = 0x7fffffffffffffffLL;

        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            if (!(status = wine_server_call( req )))
            {
                ti.token_id.LowPart     = reply->token_id.low_part;
                ti.token_id.HighPart    = reply->token_id.high_part;
                ti.modified_id.LowPart  = reply->modified_id.low_part;
                ti.modified_id.HighPart = reply->modified_id.high_part;
                ti.auth_id.LowPart      = reply->auth_id.low_part;
                ti.auth_id.HighPart     = reply->auth_id.high_part;
                ti.session_id           = reply->session_id;
                ti.primary              = reply->primary;
                ti.imp_level            = reply->impersonation_level;
                ti.elev_type            = reply->elevation_type;
                ti.is_elevated          = reply->is_elevated;
                ti.group_count          = reply->group_count;
                ti.priv_count           = reply->privilege_count;
                ti.flags                = reply->flags;
            }
        }
        SERVER_END_REQ;
        if (status) return status;

        if (class == TokenImpersonationLevel)
        {
            if (ti.primary) return STATUS_INVALID_INFO_CLASS;
            *retlen = sizeof(SECURITY_IMPERSONATION_LEVEL);
            if (length < sizeof(SECURITY_IMPERSONATION_LEVEL)) return STATUS_BUFFER_TOO_SMALL;
            *(SECURITY_IMPERSONATION_LEVEL *)info = ti.imp_level;
            return STATUS_SUCCESS;
        }
        if (class == TokenStatistics)
        {
            SERVER_START_REQ( get_token_ext_info )
            {
                req->handle = wine_server_obj_handle( token );
                req->access = TOKEN_QUERY;
                if (!wine_server_call( req )) expire = reply->expire;
            }
            SERVER_END_REQ;
            *retlen = sizeof(TOKEN_STATISTICS);
            if (length < sizeof(TOKEN_STATISTICS)) return STATUS_BUFFER_TOO_SMALL;
            {
                TOKEN_STATISTICS *st = info;
                st->TokenId            = ti.token_id;
                st->AuthenticationId   = ti.auth_id;
                st->ExpirationTime.QuadPart = expire;
                st->TokenType          = ti.primary ? TokenPrimary : TokenImpersonation;
                st->ImpersonationLevel = ti.primary ? SecurityAnonymous : ti.imp_level;
                st->DynamicCharged     = 0;
                st->DynamicAvailable   = 0;
                st->GroupCount         = ti.group_count;
                st->PrivilegeCount     = ti.priv_count;
                st->ModifiedId         = ti.modified_id;
            }
            return STATUS_SUCCESS;
        }

        *retlen = sizeof(DWORD);
        if (length < sizeof(DWORD)) return STATUS_BUFFER_TOO_SMALL;
        switch (class)
        {
        case TokenType:                 *(DWORD *)info = ti.primary ? TokenPrimary : TokenImpersonation; break;
        case TokenSessionId:            *(DWORD *)info = ti.session_id; break;
        case TokenElevationType:        *(DWORD *)info = ti.elev_type; break;
        case TokenElevation:            *(DWORD *)info = ti.is_elevated; break;
        case TokenSandBoxInert:         *(DWORD *)info = !!(ti.flags & TOKEN_INFO_SANDBOX_INERT); break;
        case TokenHasRestrictions:      *(DWORD *)info = !!(ti.flags & TOKEN_INFO_HAS_RESTRICTIONS); break;
        case TokenVirtualizationAllowed:*(DWORD *)info = !!(ti.flags & TOKEN_INFO_VIRT_ALLOWED); break;
        case TokenVirtualizationEnabled:*(DWORD *)info = !!(ti.flags & TOKEN_INFO_VIRT_ENABLED); break;
        case TokenUIAccess:             *(DWORD *)info = !!(ti.flags & TOKEN_INFO_UI_ACCESS); break;
        case TokenIsAppContainer:       *(DWORD *)info = !!(ti.flags & TOKEN_INFO_IS_APPCONTAINER); break;
        case TokenIsRestricted:         *(DWORD *)info = !!(ti.flags & TOKEN_INFO_IS_RESTRICTED); break;
        case TokenPrivateNameSpace:     *(DWORD *)info = !!(ti.flags & TOKEN_INFO_PRIVATE_NAMESPACE); break;
        case TokenIsSandboxed:          *(DWORD *)info = !!(ti.flags & TOKEN_INFO_IS_SANDBOXED); break;
        case TokenIsAppSilo:            *(DWORD *)info = !!(ti.flags & TOKEN_INFO_IS_APPSILO); break;
        default: break;
        }
        return STATUS_SUCCESS;
    }

    case TokenOrigin:
    case TokenMandatoryPolicy:
    case TokenAppContainerNumber:
    {
        LUID origin = {0, 0};
        ULONG mandatory_policy = 0, ac_num = 0;

        SERVER_START_REQ( get_token_ext_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->access = TOKEN_QUERY;
            if (!(status = wine_server_call( req )))
            {
                origin.LowPart  = reply->origin_id.low_part;
                origin.HighPart = reply->origin_id.high_part;
                mandatory_policy = reply->mandatory_policy;
                ac_num = reply->appcontainer_number;
            }
        }
        SERVER_END_REQ;
        if (status) return status;

        if (class == TokenOrigin)
        {
            *retlen = sizeof(TOKEN_ORIGIN);
            if (length < sizeof(TOKEN_ORIGIN)) return STATUS_BUFFER_TOO_SMALL;
            ((TOKEN_ORIGIN *)info)->OriginatingLogonSession = origin;
        }
        else if (class == TokenMandatoryPolicy)
        {
            *retlen = sizeof(TOKEN_MANDATORY_POLICY);
            if (length < sizeof(TOKEN_MANDATORY_POLICY)) return STATUS_BUFFER_TOO_SMALL;
            ((TOKEN_MANDATORY_POLICY *)info)->Policy = mandatory_policy;
        }
        else
        {
            *retlen = sizeof(DWORD);
            if (length < sizeof(DWORD)) return STATUS_BUFFER_TOO_SMALL;
            *(DWORD *)info = ac_num;
        }
        return STATUS_SUCCESS;
    }

    case TokenAuditPolicy:
    {
        BYTE policy[31];
        SERVER_START_REQ( get_token_audit_policy )
        {
            req->handle = wine_server_obj_handle( token );
            wine_server_set_reply( req, policy, sizeof(policy) );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status) return status;
        *retlen = sizeof(policy);
        if (length < sizeof(policy)) return STATUS_BUFFER_TOO_SMALL;
        memcpy( info, policy, sizeof(policy) );
        return STATUS_SUCCESS;
    }

    case TokenLinkedToken:
    {
        if (length != sizeof(TOKEN_LINKED_TOKEN))
        {
            SERVER_START_REQ( get_token_info )
            {
                req->handle = wine_server_obj_handle( token );
                status = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (status) return status;
            *retlen = sizeof(TOKEN_LINKED_TOKEN);
            return STATUS_INFO_LENGTH_MISMATCH;
        }
        SERVER_START_REQ( create_linked_token )
        {
            TOKEN_LINKED_TOKEN *linked = info;
            req->handle = wine_server_obj_handle( token );
            status = wine_server_call( req );
            if (!status)
            {
                linked->LinkedToken = wine_server_ptr_handle( reply->linked );
                *retlen = sizeof(TOKEN_LINKED_TOKEN);
            }
        }
        SERVER_END_REQ;
        return status;
    }

    case TokenGroupsAndPrivileges:
    {
        void *user_buf = NULL, *grp_buf = NULL, *restr_buf = NULL, *priv_buf = NULL;
        ULONG user_len = 0, grp_cnt = 0, grp_slen = 0, restr_cnt = 0, restr_slen = 0, priv_len = 0;
        LUID auth_id = {0, 0};
        ULONG sid_count, sids_bytes, restr_bytes, needed, i;

        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            if (!(status = wine_server_call( req )))
            {
                auth_id.LowPart = reply->auth_id.low_part;
                auth_id.HighPart = reply->auth_id.high_part;
            }
        }
        SERVER_END_REQ;
        if (status) return status;

        if ((status = query_token_sid_raw( token, TokenUser, &user_buf, &user_len ))) return status;
        if ((status = query_token_groups_raw( token, 0, 0, &grp_buf, &grp_cnt, &grp_slen )) ||
            (status = query_token_groups_raw( token, 1, 0, &restr_buf, &restr_cnt, &restr_slen )) ||
            (status = query_token_privs_raw( token, &priv_buf, &priv_len )))
        {
            free( user_buf ); free( grp_buf ); free( restr_buf ); free( priv_buf );
            return status;
        }

        sid_count = 1 + grp_cnt;
        sids_bytes = sid_count * sizeof(SID_AND_ATTRIBUTES) + user_len + grp_slen;
        restr_bytes = restr_cnt * sizeof(SID_AND_ATTRIBUTES) + restr_slen;
        needed = sizeof(TOKEN_GROUPS_AND_PRIVILEGES) + sids_bytes + restr_bytes + priv_len;
        *retlen = needed;
        if (length < needed)
        {
            free( user_buf ); free( grp_buf ); free( restr_buf ); free( priv_buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            TOKEN_GROUPS_AND_PRIVILEGES *out = info;
            char *p = (char *)(out + 1);
            SID_AND_ATTRIBUTES *sa = (SID_AND_ATTRIBUTES *)p;
            char *sid_dst = (char *)&sa[sid_count];
            unsigned int *attrs = grp_buf;
            SID *src_sid = (SID *)(attrs + grp_cnt);

            out->SidCount = sid_count;
            out->SidLength = sids_bytes;
            out->Sids = sa;
            sa[0].Sid = sid_dst;
            sa[0].Attributes = 0;
            memcpy( sid_dst, user_buf, user_len );
            sid_dst += user_len;
            for (i = 0; i < grp_cnt; i++)
            {
                ULONG sl = offsetof( SID, SubAuthority[src_sid->SubAuthorityCount] );
                sa[1 + i].Sid = sid_dst;
                sa[1 + i].Attributes = attrs[i];
                memcpy( sid_dst, src_sid, sl );
                sid_dst += sl;
                src_sid = (SID *)((char *)src_sid + sl);
            }
            p = sid_dst;

            out->RestrictedSidCount = restr_cnt;
            out->RestrictedSidLength = restr_bytes;
            if (restr_cnt)
            {
                SID_AND_ATTRIBUTES *rsa = (SID_AND_ATTRIBUTES *)p;
                char *rsid_dst = (char *)&rsa[restr_cnt];
                unsigned int *rattrs = restr_buf;
                SID *rsrc = (SID *)(rattrs + restr_cnt);
                out->RestrictedSids = rsa;
                for (i = 0; i < restr_cnt; i++)
                {
                    ULONG sl = offsetof( SID, SubAuthority[rsrc->SubAuthorityCount] );
                    rsa[i].Sid = rsid_dst;
                    rsa[i].Attributes = rattrs[i];
                    memcpy( rsid_dst, rsrc, sl );
                    rsid_dst += sl;
                    rsrc = (SID *)((char *)rsrc + sl);
                }
                p = rsid_dst;
            }
            else out->RestrictedSids = NULL;

            out->PrivilegeCount = priv_len / sizeof(LUID_AND_ATTRIBUTES);
            out->PrivilegeLength = priv_len;
            if (priv_len)
            {
                out->Privileges = (LUID_AND_ATTRIBUTES *)p;
                memcpy( p, priv_buf, priv_len );
            }
            else out->Privileges = NULL;
            out->AuthenticationId = auth_id;
        }
        free( user_buf ); free( grp_buf ); free( restr_buf ); free( priv_buf );
        return STATUS_SUCCESS;
    }

    case TokenAccessInformation:
    {
        void *user_buf = NULL, *grp_buf = NULL, *restr_buf = NULL, *cap_buf = NULL, *priv_buf = NULL;
        void *ac_buf = NULL, *trust_buf = NULL;
        ULONG user_len = 0, grp_cnt = 0, grp_slen = 0, restr_cnt = 0, restr_slen = 0;
        ULONG cap_cnt = 0, cap_slen = 0, priv_len = 0, ac_len = 0, trust_len = 0;
        LUID auth_id = {0, 0};
        int primary = 1, imp_level = 0;
        ULONG mandatory_policy = 1, ac_num = 0, tflags = 0;
        ULONG sid_cnt, priv_struct_len, needed, i;

        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            if (!(status = wine_server_call( req )))
            {
                auth_id.LowPart = reply->auth_id.low_part;
                auth_id.HighPart = reply->auth_id.high_part;
                primary = reply->primary;
                imp_level = reply->impersonation_level;
                tflags = reply->flags;
            }
        }
        SERVER_END_REQ;
        if (status) return status;

        SERVER_START_REQ( get_token_ext_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->access = TOKEN_QUERY;
            if (!wine_server_call( req ))
            {
                mandatory_policy = reply->mandatory_policy;
                ac_num = reply->appcontainer_number;
            }
        }
        SERVER_END_REQ;

        if ((status = query_token_sid_raw( token, TokenUser, &user_buf, &user_len )) ||
            (status = query_token_groups_raw( token, 0, 0, &grp_buf, &grp_cnt, &grp_slen )) ||
            (status = query_token_groups_raw( token, 1, 0, &restr_buf, &restr_cnt, &restr_slen )) ||
            (status = query_token_groups_raw( token, 2, 0, &cap_buf, &cap_cnt, &cap_slen )) ||
            (status = query_token_privs_raw( token, &priv_buf, &priv_len )) ||
            (status = query_token_sid_raw( token, TokenAppContainerSid, &ac_buf, &ac_len )) ||
            (status = query_token_sid_raw( token, TokenProcessTrustLevel, &trust_buf, &trust_len )))
        {
            free( user_buf ); free( grp_buf ); free( restr_buf ); free( cap_buf );
            free( priv_buf ); free( ac_buf ); free( trust_buf );
            return status;
        }

        sid_cnt = 1 + grp_cnt;
        priv_struct_len = (FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) + priv_len + 7) & ~7u;
        needed = sizeof(struct token_access_info_full)
               + 3 * sizeof(SID_AND_ATTRIBUTES_HASH)
               + sid_cnt * sizeof(SID_AND_ATTRIBUTES) + ((user_len + grp_slen + 7) & ~7u)
               + restr_cnt * sizeof(SID_AND_ATTRIBUTES) + ((restr_slen + 7) & ~7u)
               + cap_cnt * sizeof(SID_AND_ATTRIBUTES) + ((cap_slen + 7) & ~7u)
               + priv_struct_len
               + ((ac_len + 7) & ~7u)
               + ((trust_len + 7) & ~7u)
               + sizeof(struct token_security_attributes_hdr);
        *retlen = needed;
        if (length < needed)
        {
            free( user_buf ); free( grp_buf ); free( restr_buf ); free( cap_buf );
            free( priv_buf ); free( ac_buf ); free( trust_buf );
            return STATUS_BUFFER_TOO_SMALL;
        }
        {
            struct token_access_info_full *out = info;
            char *p = (char *)(out + 1);
            SID_AND_ATTRIBUTES_HASH *sid_hash, *restr_hash, *cap_hash;
            SID_AND_ATTRIBUTES *sa;
            char *sdst;
            unsigned int *attrs;
            SID *src;
            TOKEN_PRIVILEGES *tp;
            struct token_security_attributes_hdr *sec_attr;

            memset( info, 0, needed );
            sid_hash = (SID_AND_ATTRIBUTES_HASH *)p; p += sizeof(*sid_hash);
            restr_hash = (SID_AND_ATTRIBUTES_HASH *)p; p += sizeof(*restr_hash);
            cap_hash = (SID_AND_ATTRIBUTES_HASH *)p; p += sizeof(*cap_hash);

            out->SidHash = sid_hash;
            out->RestrictedSidHash = restr_hash;
            out->CapabilitiesHash = cap_hash;
            out->AuthenticationId = auth_id;
            out->TokenType = primary ? TokenPrimary : TokenImpersonation;
            out->ImpersonationLevel = primary ? SecurityAnonymous : imp_level;
            out->MandatoryPolicy.Policy = mandatory_policy;
            out->Flags = (tflags & TOKEN_INFO_HAS_RESTRICTIONS) ? 0x10 : 0;
            out->AppContainerNumber = ac_num;

            /* SidHash */
            sa = (SID_AND_ATTRIBUTES *)p;
            sdst = (char *)&sa[sid_cnt];
            sid_hash->SidCount = sid_cnt;
            sid_hash->SidAttr = sa;
            sa[0].Sid = sdst;
            sa[0].Attributes = 0;
            memcpy( sdst, user_buf, user_len );
            sdst += user_len;
            attrs = grp_buf;
            src = (SID *)(attrs + grp_cnt);
            for (i = 0; i < grp_cnt; i++)
            {
                ULONG sl = offsetof( SID, SubAuthority[src->SubAuthorityCount] );
                sa[1 + i].Sid = sdst;
                sa[1 + i].Attributes = attrs[i];
                memcpy( sdst, src, sl );
                sdst += sl;
                src = (SID *)((char *)src + sl);
            }
            p = (char *)&sa[sid_cnt] + ((user_len + grp_slen + 7) & ~7u);

            /* RestrictedSidHash */
            restr_hash->SidCount = restr_cnt;
            if (restr_cnt)
            {
                sa = (SID_AND_ATTRIBUTES *)p;
                sdst = (char *)&sa[restr_cnt];
                restr_hash->SidAttr = sa;
                attrs = restr_buf;
                src = (SID *)(attrs + restr_cnt);
                for (i = 0; i < restr_cnt; i++)
                {
                    ULONG sl = offsetof( SID, SubAuthority[src->SubAuthorityCount] );
                    sa[i].Sid = sdst;
                    sa[i].Attributes = attrs[i];
                    memcpy( sdst, src, sl );
                    sdst += sl;
                    src = (SID *)((char *)src + sl);
                }
                p = (char *)&sa[restr_cnt] + ((restr_slen + 7) & ~7u);
            }

            /* CapabilitiesHash */
            cap_hash->SidCount = cap_cnt;
            if (cap_cnt)
            {
                sa = (SID_AND_ATTRIBUTES *)p;
                sdst = (char *)&sa[cap_cnt];
                cap_hash->SidAttr = sa;
                attrs = cap_buf;
                src = (SID *)(attrs + cap_cnt);
                for (i = 0; i < cap_cnt; i++)
                {
                    ULONG sl = offsetof( SID, SubAuthority[src->SubAuthorityCount] );
                    sa[i].Sid = sdst;
                    sa[i].Attributes = attrs[i];
                    memcpy( sdst, src, sl );
                    sdst += sl;
                    src = (SID *)((char *)src + sl);
                }
                p = (char *)&sa[cap_cnt] + ((cap_slen + 7) & ~7u);
            }

            /* Privileges */
            tp = (TOKEN_PRIVILEGES *)p;
            tp->PrivilegeCount = priv_len / sizeof(LUID_AND_ATTRIBUTES);
            if (priv_len) memcpy( tp->Privileges, priv_buf, priv_len );
            out->Privileges = tp;
            p += priv_struct_len;

            if (ac_buf && ac_len)
            {
                out->PackageSid = p;
                memcpy( p, ac_buf, ac_len );
                p += (ac_len + 7) & ~7u;
            }
            if (trust_buf && trust_len)
            {
                out->TrustLevelSid = p;
                memcpy( p, trust_buf, trust_len );
                p += (trust_len + 7) & ~7u;
            }
            sec_attr = (struct token_security_attributes_hdr *)p;
            sec_attr->Version = 1;
            sec_attr->Reserved = 0;
            sec_attr->AttributeCount = 0;
            sec_attr->pAttributeV1 = NULL;
            out->SecurityAttributes = sec_attr;
        }
        free( user_buf ); free( grp_buf ); free( restr_buf ); free( cap_buf );
        free( priv_buf ); free( ac_buf ); free( trust_buf );
        return STATUS_SUCCESS;
    }

    case TokenUserClaimAttributes:
    case TokenDeviceClaimAttributes:
    case TokenSecurityAttributes:
    case TokenSingletonAttributes:
    {
        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status) return status;
        *retlen = sizeof(struct token_security_attributes_hdr);
        if (length < sizeof(struct token_security_attributes_hdr)) return STATUS_BUFFER_TOO_SMALL;
        {
            struct token_security_attributes_hdr *hdr = info;
            hdr->Version = 1;
            hdr->Reserved = 0;
            hdr->AttributeCount = 0;
            hdr->pAttributeV1 = NULL;
        }
        return STATUS_SUCCESS;
    }

    case TokenBnoIsolation:
    {
        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status) return status;
        *retlen = sizeof(struct token_bno_isolation_info);
        if (length < sizeof(struct token_bno_isolation_info)) return STATUS_BUFFER_TOO_SMALL;
        memset( info, 0, sizeof(struct token_bno_isolation_info) );
        return STATUS_SUCCESS;
    }

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}

static int is_valid_set_token_class( TOKEN_INFORMATION_CLASS class )
{
    switch ((unsigned int)class)
    {
    case TokenOwner:
    case TokenPrimaryGroup:
    case TokenDefaultDacl:
    case TokenSessionId:
    case TokenSessionReference:
    case TokenAuditPolicy:
    case TokenOrigin:
    case TokenLinkedToken:
    case TokenVirtualizationAllowed:
    case TokenVirtualizationEnabled:
    case TokenIntegrityLevel:
    case TokenUIAccess:
    case TokenMandatoryPolicy:
    case TokenIsAppContainer:
    case TokenSecurityAttributes:
    case TokenPrivateNameSpace:
    case TokenChildProcessFlags:
    case 52:
    case 58:
        return 1;
    default:
        return 0;
    }
}

/***********************************************************************
 *             NtSetInformationToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationToken( HANDLE token, TOKEN_INFORMATION_CLASS class,
                                       void *info, ULONG length )
{
    unsigned int ret = STATUS_SUCCESS;

    TRACE( "%p %d %p %u\n", token, class, info, length );

    /* 1. Reject non-writable classes BEFORE handle check */
    if (!is_valid_set_token_class( class ))
        return STATUS_INVALID_INFO_CLASS;

    /* 2. Probe input buffer when length > 0 */
    if (length)
    {
        if (!info || !virtual_check_buffer_for_read( info, length ))
            return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)info & 3)
            return STATUS_DATATYPE_MISALIGNMENT;
    }

    switch ((unsigned int)class)
    {
    case TokenDefaultDacl:
        if (length < sizeof(TOKEN_DEFAULT_DACL)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( set_token_default_dacl )
        {
            ACL *acl = ((TOKEN_DEFAULT_DACL *)info)->DefaultDacl;
            WORD size = 0;

            if (acl)
            {
                if (!virtual_check_buffer_for_read( acl, sizeof(*acl) ) ||
                    !virtual_check_buffer_for_read( acl, acl->AclSize ))
                    return STATUS_ACCESS_VIOLATION;
                size = acl->AclSize;
            }
            req->handle = wine_server_obj_handle( token );
            wine_server_add_data( req, acl, size );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;

    case TokenOwner:
    case TokenPrimaryGroup:
    {
        SID *sid;
        ULONG sid_len = 0;
        if (length < sizeof(PVOID)) return STATUS_INFO_LENGTH_MISMATCH;
        sid = *(SID **)info;
        if (sid)
        {
            if (!virtual_check_buffer_for_read( sid, offsetof( SID, SubAuthority[0] ) ))
                return STATUS_ACCESS_VIOLATION;
            if (sid->Revision != SID_REVISION || sid->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
                return (class == TokenOwner) ? STATUS_INVALID_OWNER : STATUS_INVALID_PRIMARY_GROUP;
            sid_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
            if (!virtual_check_buffer_for_read( sid, sid_len ))
                return STATUS_ACCESS_VIOLATION;
        }
        SERVER_START_REQ( set_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            if (sid && sid_len) wine_server_add_data( req, sid, sid_len );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;
    }

    case TokenIntegrityLevel:
    {
        TOKEN_MANDATORY_LABEL *tml = info;
        SID *sid;
        ULONG sid_len = 0;
        if (length < sizeof(TOKEN_MANDATORY_LABEL)) return STATUS_INFO_LENGTH_MISMATCH;
        sid = tml->Label.Sid;
        if (sid)
        {
            if (!virtual_check_buffer_for_read( sid, offsetof( SID, SubAuthority[0] ) ))
                return STATUS_ACCESS_VIOLATION;
            if (sid->Revision != SID_REVISION || sid->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
                sid_len = 0;
            else
            {
                sid_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
                if (!virtual_check_buffer_for_read( sid, sid_len ))
                    return STATUS_ACCESS_VIOLATION;
            }
        }
        SERVER_START_REQ( set_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            if (sid && sid_len) wine_server_add_data( req, sid, sid_len );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;
    }

    case TokenSessionId:
    case TokenSessionReference:
    case TokenVirtualizationAllowed:
    case TokenVirtualizationEnabled:
    case TokenUIAccess:
    case TokenMandatoryPolicy:
    case TokenPrivateNameSpace:
    case TokenChildProcessFlags:
    case TokenIsAppContainer:
        if (length < sizeof(DWORD)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( set_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            req->val = *(DWORD *)info;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;

    case TokenOrigin:
        if (length < sizeof(TOKEN_ORIGIN)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( set_token_info )
        {
            TOKEN_ORIGIN *org = info;
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            req->luid_val.low_part  = org->OriginatingLogonSession.LowPart;
            req->luid_val.high_part = org->OriginatingLogonSession.HighPart;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;

    case TokenLinkedToken:
        if (length != sizeof(TOKEN_LINKED_TOKEN)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( set_token_info )
        {
            TOKEN_LINKED_TOKEN *lt = info;
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            req->linked_handle = wine_server_obj_handle( lt->LinkedToken );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;

    case TokenAuditPolicy:
        if (length < sizeof(TOKEN_AUDIT_POLICY)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( set_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            wine_server_add_data( req, info, min( length, 31u ) );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;

    default:
        SERVER_START_REQ( set_token_info )
        {
            req->handle = wine_server_obj_handle( token );
            req->info_class = class;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        return ret;
    }
}


/***********************************************************************
 *             NtCreateLowBoxToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateLowBoxToken( HANDLE *token_handle, HANDLE token, ACCESS_MASK access,
                                     OBJECT_ATTRIBUTES *attr, SID *sid, ULONG count,
                                     SID_AND_ATTRIBUTES *capabilities, ULONG handle_count, HANDLE *handles )
{
    static const SID_IDENTIFIER_AUTHORITY app_pkg_auth = { SECURITY_APP_PACKAGE_AUTHORITY };
    struct object_attributes *objattr;
    data_size_t objattr_len, data_len, pkg_len;
    unsigned int status, i, *cap_attrs;
    BYTE *buf, *p;

    TRACE( "(%p, %p, %#x, %p, %p, %u, %p, %u, %p)\n",
           token_handle, token, access, attr, sid, count, capabilities, handle_count, handles );

    if (!token_handle) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)token_handle & (sizeof(HANDLE) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    if (!virtual_check_buffer_for_write( token_handle, sizeof(*token_handle) ))
        return STATUS_ACCESS_VIOLATION;
    *token_handle = 0;

    if ((count && !capabilities) || (handle_count && !handles) || count > 0x10000 || handle_count > 0x10000)
        return STATUS_INVALID_PARAMETER;
    if (handle_count && !virtual_check_buffer_for_read( handles, handle_count * sizeof(HANDLE) ))
        return STATUS_ACCESS_VIOLATION;
    if (!sid || !virtual_check_buffer_for_read( sid, offsetof( SID, SubAuthority[0] ) ))
        return STATUS_ACCESS_VIOLATION;
    if (sid->Revision != SID_REVISION || sid->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
        return STATUS_INVALID_PARAMETER;
    pkg_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
    if (!virtual_check_buffer_for_read( sid, pkg_len ))
        return STATUS_ACCESS_VIOLATION;
    if (memcmp( &sid->IdentifierAuthority, &app_pkg_auth, sizeof(app_pkg_auth) ) ||
        sid->SubAuthorityCount < 1 || sid->SubAuthority[0] != SECURITY_APP_PACKAGE_BASE_RID)
        return STATUS_INVALID_PARAMETER;
    if (sid->SubAuthorityCount != 8 && sid->SubAuthorityCount != 12)
        return STATUS_INVALID_PACKAGE_SID_LENGTH;

    if (count)
    {
        if (!virtual_check_buffer_for_read( capabilities, count * sizeof(*capabilities) ))
            return STATUS_ACCESS_VIOLATION;
    }

    data_len = pkg_len + count * sizeof(unsigned int);
    for (i = 0; i < count; i++)
    {
        SID *csid = capabilities[i].Sid;
        ULONG clen;
        if (!csid || !virtual_check_buffer_for_read( csid, offsetof( SID, SubAuthority[0] ) ))
            return STATUS_ACCESS_VIOLATION;
        if (csid->Revision != SID_REVISION || csid->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES ||
            memcmp( &csid->IdentifierAuthority, &app_pkg_auth, sizeof(app_pkg_auth) ) ||
            csid->SubAuthorityCount < 2 || csid->SubAuthority[0] != 3 ||
            (capabilities[i].Attributes & ~SE_GROUP_ENABLED))
            return STATUS_INVALID_PARAMETER;
        clen = offsetof( SID, SubAuthority[csid->SubAuthorityCount] );
        if (!virtual_check_buffer_for_read( csid, clen ))
            return STATUS_ACCESS_VIOLATION;
        data_len += clen;
    }

    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &objattr_len )))
        return status;

    if (!(buf = malloc( data_len )))
    {
        free( objattr );
        return STATUS_NO_MEMORY;
    }
    p = buf;
    memcpy( p, sid, pkg_len );
    p += pkg_len;
    cap_attrs = (unsigned int *)p;
    p = (BYTE *)&cap_attrs[count];
    for (i = 0; i < count; i++)
    {
        SID *csid = capabilities[i].Sid;
        ULONG clen = offsetof( SID, SubAuthority[csid->SubAuthorityCount] );
        cap_attrs[i] = capabilities[i].Attributes;
        memcpy( p, csid, clen );
        p += clen;
    }

    SERVER_START_REQ( create_lowbox_token )
    {
        req->token = wine_server_obj_handle( token );
        req->access = access;
        req->capability_count = count;
        wine_server_add_data( req, objattr, objattr_len );
        wine_server_add_data( req, buf, data_len );
        status = wine_server_call( req );
        if (!status) *token_handle = wine_server_ptr_handle( reply->new_handle );
    }
    SERVER_END_REQ;

    free( buf );
    free( objattr );
    return status;
}


/***********************************************************************
 *             NtAdjustGroupsToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtAdjustGroupsToken( HANDLE token, BOOLEAN reset, TOKEN_GROUPS *groups,
                                     ULONG length, TOKEN_GROUPS *prev, ULONG *retlen )
{
    FIXME( "%p %d %p %u %p %p\n", token, reset, groups, length, prev, retlen );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *             NtAdjustPrivilegesToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtAdjustPrivilegesToken( HANDLE token, BOOLEAN disable, TOKEN_PRIVILEGES *privs,
                                         DWORD length, TOKEN_PRIVILEGES *prev, DWORD *retlen )
{
    unsigned int ret;
    ULONG priv_count = 0;

    TRACE( "(%p,0x%08x,%p,0x%08x,%p,%p)\n", token, disable, privs, length, prev, retlen );

    if (!disable)
    {
        if (!privs) return STATUS_INVALID_PARAMETER;
        if ((ULONG_PTR)privs & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( privs, FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) ))
            return STATUS_ACCESS_VIOLATION;
        priv_count = privs->PrivilegeCount;
        if (priv_count > 0x1000000 ||
            !virtual_check_buffer_for_read( privs, FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges[priv_count] ) ))
            return STATUS_ACCESS_VIOLATION;
    }

    if (prev)
    {
        if (!retlen || !virtual_check_buffer_for_write( retlen, sizeof(*retlen) ))
            return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)retlen & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (length)
        {
            if ((ULONG_PTR)prev & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if (!virtual_check_buffer_for_write( prev, length ))
                return STATUS_ACCESS_VIOLATION;
        }
    }

    SERVER_START_REQ( adjust_token_privileges )
    {
        req->handle = wine_server_obj_handle( token );
        req->disable_all = disable != 0;
        req->get_modified_state = (prev != NULL);
        req->prev_len = length;
        if (!disable && priv_count)
            wine_server_add_data( req, privs->Privileges,
                                  priv_count * sizeof(privs->Privileges[0]) );
        if (prev && length >= FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ))
            wine_server_set_reply( req, prev->Privileges,
                                   length - FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) );
        ret = wine_server_call( req );
        if (prev)
        {
            if (!ret || ret == STATUS_NOT_ALL_ASSIGNED || ret == STATUS_BUFFER_TOO_SMALL)
                *retlen = reply->len + FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges );
            if (!ret || ret == STATUS_NOT_ALL_ASSIGNED)
                prev->PrivilegeCount = reply->len / sizeof(LUID_AND_ATTRIBUTES);
        }
    }
    SERVER_END_REQ;
    return ret;
}


/***********************************************************************
 *             NtFilterToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtFilterToken( HANDLE token, ULONG flags, TOKEN_GROUPS *disable_sids,
                               TOKEN_PRIVILEGES *privileges, TOKEN_GROUPS *restrict_sids, HANDLE *new_token )
{
    data_size_t privileges_len = 0;
    data_size_t disable_len = 0;
    data_size_t restrict_len = 0;
    BYTE *disable_buf = NULL, *restrict_buf = NULL;
    unsigned int status;

    TRACE( "%p %#x %p %p %p %p\n", token, flags, disable_sids, privileges,
           restrict_sids, new_token );

    if (!new_token || !virtual_check_buffer_for_write( new_token, sizeof(*new_token) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)new_token & (sizeof(HANDLE) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    *new_token = 0;

    if (flags & ~(DISABLE_MAX_PRIVILEGE | SANDBOX_INERT | LUA_TOKEN | WRITE_RESTRICTED))
        return STATUS_INVALID_PARAMETER;
    if ((flags & WRITE_RESTRICTED) && (!restrict_sids || !restrict_sids->GroupCount))
        return STATUS_INVALID_PARAMETER;

    if (privileges)
    {
        if (!virtual_check_buffer_for_read( privileges, FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) ))
            return STATUS_ACCESS_VIOLATION;
        privileges_len = privileges->PrivilegeCount * sizeof(LUID_AND_ATTRIBUTES);
        if (privileges_len && !virtual_check_buffer_for_read( privileges->Privileges, privileges_len ))
            return STATUS_ACCESS_VIOLATION;
    }

    if (disable_sids)
    {
        DWORD len, i;
        BYTE *tmp;

        if (!virtual_check_buffer_for_read( disable_sids, offsetof( TOKEN_GROUPS, Groups[0] ) ))
            return STATUS_ACCESS_VIOLATION;
        for (i = 0; i < disable_sids->GroupCount; i++)
        {
            SID *sid = disable_sids->Groups[i].Sid;
            if (!sid || !virtual_check_buffer_for_read( sid, offsetof( SID, SubAuthority[0] ) ))
                return STATUS_ACCESS_VIOLATION;
            disable_len += offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        }
        if (disable_len)
        {
            if (!(disable_buf = malloc( disable_len ))) return STATUS_NO_MEMORY;
            for (i = 0, tmp = disable_buf; i < disable_sids->GroupCount; i++, tmp += len)
            {
                SID *sid = disable_sids->Groups[i].Sid;
                len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
                memcpy( tmp, sid, len );
            }
        }
    }

    if (restrict_sids)
    {
        DWORD len, i;
        BYTE *tmp;

        if (!virtual_check_buffer_for_read( restrict_sids, offsetof( TOKEN_GROUPS, Groups[0] ) ))
        {
            free( disable_buf );
            return STATUS_ACCESS_VIOLATION;
        }
        for (i = 0; i < restrict_sids->GroupCount; i++)
        {
            SID *sid = restrict_sids->Groups[i].Sid;
            if (!sid || !virtual_check_buffer_for_read( sid, offsetof( SID, SubAuthority[0] ) ))
            {
                free( disable_buf );
                return STATUS_ACCESS_VIOLATION;
            }
            restrict_len += offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        }
        if (restrict_len)
        {
            if (!(restrict_buf = malloc( restrict_len )))
            {
                free( disable_buf );
                return STATUS_NO_MEMORY;
            }
            for (i = 0, tmp = restrict_buf; i < restrict_sids->GroupCount; i++, tmp += len)
            {
                SID *sid = restrict_sids->Groups[i].Sid;
                len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
                memcpy( tmp, sid, len );
            }
        }
    }

    SERVER_START_REQ( filter_token )
    {
        req->handle            = wine_server_obj_handle( token );
        req->flags             = flags;
        req->privileges_size   = privileges_len;
        req->disable_sids_size = disable_len;
        if (privileges && privileges_len)
            wine_server_add_data( req, privileges->Privileges, privileges_len );
        if (disable_buf && disable_len)
            wine_server_add_data( req, disable_buf, disable_len );
        if (restrict_buf && restrict_len)
            wine_server_add_data( req, restrict_buf, restrict_len );
        status = wine_server_call( req );
        if (!status) *new_token = wine_server_ptr_handle( reply->new_handle );
    }
    SERVER_END_REQ;

    free( restrict_buf );
    free( disable_buf );
    return status;
}



/***********************************************************************
 *             NtPrivilegeCheck  (NTDLL.@)
 */
NTSTATUS WINAPI NtPrivilegeCheck( HANDLE token, PRIVILEGE_SET *privs, BOOLEAN *res )
{
    unsigned int status;

    if (!privs || !res ||
        !virtual_check_buffer_for_write( res, sizeof(*res) ) ||
        !virtual_check_buffer_for_read( privs, offsetof( PRIVILEGE_SET, Privilege[0] ) ))
        return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)privs & 3) return STATUS_DATATYPE_MISALIGNMENT;
    if (privs->PrivilegeCount &&
        !virtual_check_buffer_for_write( privs->Privilege, privs->PrivilegeCount * sizeof(privs->Privilege[0]) ))
        return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( check_token_privileges )
    {
        req->handle = wine_server_obj_handle( token );
        req->all_required = (privs->Control & PRIVILEGE_SET_ALL_NECESSARY) != 0;
        wine_server_add_data( req, privs->Privilege, privs->PrivilegeCount * sizeof(privs->Privilege[0]) );
        wine_server_set_reply( req, privs->Privilege, privs->PrivilegeCount * sizeof(privs->Privilege[0]) );
        status = wine_server_call( req );
        if (status == STATUS_SUCCESS) *res = reply->has_privileges != 0;
    }
    SERVER_END_REQ;
    return status;
}


/***********************************************************************
 *             NtImpersonateAnonymousToken  (NTDLL.@)
 */
NTSTATUS WINAPI NtImpersonateAnonymousToken( HANDLE thread )
{
    FIXME( "(%p): stub\n", thread );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *             NtAccessCheck  (NTDLL.@)
 */
NTSTATUS WINAPI NtAccessCheck( PSECURITY_DESCRIPTOR descr, HANDLE token, ACCESS_MASK access,
                               GENERIC_MAPPING *mapping, PRIVILEGE_SET *privs, ULONG *retlen,
                               ULONG *access_granted, NTSTATUS *access_status)
{
    struct object_attributes *objattr;
    data_size_t len;
    OBJECT_ATTRIBUTES attr;
    unsigned int status;
    ULONG priv_len;

    TRACE( "(%p, %p, %08x, %p, %p, %p, %p, %p)\n",
           descr, token, access, mapping, privs, retlen, access_granted, access_status );

    if (!descr || !mapping || !privs || !retlen || !access_granted || !access_status ||
        !virtual_check_buffer_for_read( mapping, sizeof(*mapping) ) ||
        !virtual_check_buffer_for_write( retlen, sizeof(*retlen) ) ||
        !virtual_check_buffer_for_write( access_granted, sizeof(*access_granted) ) ||
        !virtual_check_buffer_for_write( access_status, sizeof(*access_status) ))
        return STATUS_ACCESS_VIOLATION;
    priv_len = *retlen;
    if (priv_len && !virtual_check_buffer_for_write( privs, priv_len ))
        return STATUS_ACCESS_VIOLATION;

    /* reuse the object attribute SD marshalling */
    InitializeObjectAttributes( &attr, NULL, 0, 0, descr );
    if ((status = wine_server_alloc_object_attributes( &attr, &objattr, &len ))) return status;

    SERVER_START_REQ( access_check )
    {
        ULONG reply_priv_len = priv_len > offsetof( PRIVILEGE_SET, Privilege )
                             ? priv_len - offsetof( PRIVILEGE_SET, Privilege ) : 0;
        req->handle = wine_server_obj_handle( token );
        req->desired_access = access;
        req->mapping.read = mapping->GenericRead;
        req->mapping.write = mapping->GenericWrite;
        req->mapping.exec = mapping->GenericExecute;
        req->mapping.all = mapping->GenericAll;
        wine_server_add_data( req, objattr + 1, objattr->sd_len );
        if (reply_priv_len)
            wine_server_set_reply( req, privs->Privilege, reply_priv_len );

        status = wine_server_call( req );

        if (status == STATUS_SUCCESS)
        {
            ULONG needed = max( offsetof( PRIVILEGE_SET, Privilege ) + reply->privileges_len, sizeof(PRIVILEGE_SET) );
            *retlen = needed;
            if (priv_len >= needed)
            {
                privs->PrivilegeCount = reply->privileges_len / sizeof(LUID_AND_ATTRIBUTES);
                *access_status = reply->access_status;
                *access_granted = reply->access_granted;
            }
            else status = STATUS_BUFFER_TOO_SMALL;
        }
    }
    SERVER_END_REQ;
    free( objattr );
    return status;
}


/***********************************************************************
 *             NtAccessCheckAndAuditAlarm  (NTDLL.@)
 */
NTSTATUS WINAPI NtAccessCheckAndAuditAlarm( UNICODE_STRING *subsystem, HANDLE handle,
                                            UNICODE_STRING *typename, UNICODE_STRING *objectname,
                                            PSECURITY_DESCRIPTOR descr, ACCESS_MASK access,
                                            GENERIC_MAPPING *mapping, BOOLEAN creation,
                                            ACCESS_MASK *access_granted, NTSTATUS *access_status,
                                            BOOLEAN *onclose )
{
    FIXME( "(%s, %p, %s, %p, 0x%08x, %p, %d, %p, %p, %p), stub\n",
           debugstr_us(subsystem), handle, debugstr_us(typename), descr, access,
           mapping, creation, access_granted, access_status, onclose );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *             NtAccessCheckByTypeAndAuditAlarm  (NTDLL.@)
 */
NTSTATUS WINAPI NtAccessCheckByTypeAndAuditAlarm( UNICODE_STRING *subsystem, HANDLE handle,
                                                  UNICODE_STRING *typename, UNICODE_STRING *objectname,
                                                  PSECURITY_DESCRIPTOR descr, PSID sid, ACCESS_MASK access,
                                                  AUDIT_EVENT_TYPE audit_type, ULONG flags,
                                                  OBJECT_TYPE_LIST *obj_list, ULONG list_len,
                                                  GENERIC_MAPPING *mapping, BOOLEAN creation,
                                                  ACCESS_MASK *access_granted, NTSTATUS *access_status,
                                                  BOOLEAN *onclose )
{
    FIXME( "(%s, %p, %s, %s, %p, 0x%08x, %u, %x, %p, %u, %p, %d, %p, %p, %p), stub\n",
           debugstr_us(subsystem), handle, debugstr_us(typename), debugstr_us(objectname),
           descr, access, audit_type, flags, obj_list, list_len,
           mapping, creation, access_granted, access_status, onclose );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *             NtCloseObjectAuditAlarm  (NTDLL.@)
 */
NTSTATUS WINAPI NtCloseObjectAuditAlarm( UNICODE_STRING *subsystem, HANDLE handle, BOOLEAN onclose )
{
    FIXME( "%s %p %u: stub\n", debugstr_us(subsystem), handle, onclose );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *             NtQuerySecurityObject  (NTDLL.@)
 */
NTSTATUS WINAPI NtQuerySecurityObject( HANDLE handle, SECURITY_INFORMATION info,
                                       PSECURITY_DESCRIPTOR descr, ULONG length, ULONG *retlen )
{
    SECURITY_DESCRIPTOR_RELATIVE *psd = descr;
    unsigned int status;
    void *buffer;
    unsigned int buffer_size = 512;

    TRACE( "(%p,0x%08x,%p,0x%08x,%p)\n", handle, info, descr, length, retlen );

    if (!retlen || !virtual_check_buffer_for_write( retlen, sizeof(*retlen) ))
        return STATUS_ACCESS_VIOLATION;
    if (length && (!descr || !virtual_check_buffer_for_write( descr, length )))
        return STATUS_ACCESS_VIOLATION;

    for (;;)
    {
        if (!(buffer = malloc( buffer_size ))) return STATUS_NO_MEMORY;

        SERVER_START_REQ( get_security_object )
        {
            req->handle = wine_server_obj_handle( handle );
            req->security_info = info;
            wine_server_set_reply( req, buffer, buffer_size );
            status = wine_server_call( req );
            buffer_size = reply->sd_len;
        }
        SERVER_END_REQ;

        if (status == STATUS_BUFFER_TOO_SMALL)
        {
            free( buffer );
            continue;
        }
        if (status == STATUS_SUCCESS)
        {
            struct security_descriptor *sd = buffer;

            if (!buffer_size) memset( sd, 0, sizeof(*sd) );
            *retlen = sizeof(*psd) + sd->owner_len + sd->group_len + sd->sacl_len + sd->dacl_len;
            if (length >= *retlen)
            {
                DWORD len = sizeof(*psd);
                memset( psd, 0, len );
                psd->Revision = SECURITY_DESCRIPTOR_REVISION;
                psd->Control = sd->control | SE_SELF_RELATIVE;
                if (sd->owner_len) { psd->Owner = len; len += sd->owner_len; }
                if (sd->group_len) { psd->Group = len; len += sd->group_len; }
                if (sd->sacl_len) { psd->Sacl = len; len += sd->sacl_len; }
                if (sd->dacl_len) { psd->Dacl = len; len += sd->dacl_len; }
                /* owner, group, sacl and dacl are the same type as in the server
                 * and in the same order so we copy the memory in one block */
                memcpy( psd + 1, sd + 1, len - sizeof(*psd) );
            }
            else status = STATUS_BUFFER_TOO_SMALL;
        }
        free( buffer );
        return status;
    }
}


/***********************************************************************
 *             NtSetSecurityObject  (NTDLL.@)
 */
NTSTATUS WINAPI NtSetSecurityObject( HANDLE handle, SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr )
{
    struct object_attributes *objattr = NULL;
    struct security_descriptor *sd = NULL;
    data_size_t len = 0;
    OBJECT_ATTRIBUTES attr;
    unsigned int status, sd_status = STATUS_SUCCESS;

    TRACE( "%p 0x%08x %p\n", handle, info, descr );

    if (!descr || !virtual_check_buffer_for_read( descr, sizeof(SECURITY_DESCRIPTOR_RELATIVE) ))
    {
        sd_status = STATUS_ACCESS_VIOLATION;
    }
    else
    {
        /* reuse the object attribute SD marshalling */
        InitializeObjectAttributes( &attr, NULL, 0, 0, descr );
        if ((sd_status = wine_server_alloc_object_attributes( &attr, &objattr, &len )) == STATUS_SUCCESS)
        {
            sd = (struct security_descriptor *)(objattr + 1);
            if ((info & OWNER_SECURITY_INFORMATION) && !sd->owner_len)
                sd_status = STATUS_INVALID_SECURITY_DESCR;
            else if ((info & GROUP_SECURITY_INFORMATION) && !sd->group_len)
                sd_status = STATUS_INVALID_SECURITY_DESCR;
            else
            {
                if (info & (SACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION)) sd->control |= SE_SACL_PRESENT;
                if (info & DACL_SECURITY_INFORMATION) sd->control |= SE_DACL_PRESENT;
            }
        }
    }

    /* Always call server so handle & access rights are validated BEFORE SD errors */
    SERVER_START_REQ( set_security_object )
    {
        req->handle = wine_server_obj_handle( handle );
        req->security_info = info;
        req->sd_status = sd_status;
        if (!sd_status && sd)
            wine_server_add_data( req, sd, objattr->sd_len );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;
    free( objattr );
    return status;
}


/***********************************************************************
 *             NtAllocateLocallyUniqueId  (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateLocallyUniqueId( LUID *luid )
{
    unsigned int status;

    TRACE( "%p\n", luid );

    if (!luid) return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( allocate_locally_unique_id )
    {
        status = wine_server_call( req );
        if (!status)
        {
            luid->LowPart = reply->luid.low_part;
            luid->HighPart = reply->luid.high_part;
        }
    }
    SERVER_END_REQ;
    return status;
}


/***********************************************************************
 *             NtAllocateUuids  (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateUuids( ULARGE_INTEGER *time, ULONG *delta, ULONG *sequence, UCHAR *seed )
{
    FIXME( "(%p,%p,%p,%p), stub.\n", time, delta, sequence, seed );
    return STATUS_SUCCESS;
}
