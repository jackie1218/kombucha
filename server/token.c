/*
 * Tokens
 *
 * Copyright (C) 1998 Alexandre Julliard
 * Copyright (C) 2003 Mike McCormack
 * Copyright (C) 2005 Robert Shearman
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

#include "config.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <sys/types.h>
#include <unistd.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"

#include "handle.h"
#include "thread.h"
#include "process.h"
#include "request.h"
#include "security.h"

#define MAX_SUBAUTH_COUNT 1

const struct luid SeCreateTokenPrivilege          = {  2, 0 };
const struct luid SeIncreaseQuotaPrivilege        = {  5, 0 };
const struct luid SeTcbPrivilege                  = {  7, 0 };
const struct luid SeSecurityPrivilege             = {  8, 0 };
const struct luid SeTakeOwnershipPrivilege        = {  9, 0 };
const struct luid SeLoadDriverPrivilege           = { 10, 0 };
const struct luid SeSystemProfilePrivilege        = { 11, 0 };
const struct luid SeSystemtimePrivilege           = { 12, 0 };
const struct luid SeProfileSingleProcessPrivilege = { 13, 0 };
const struct luid SeIncreaseBasePriorityPrivilege = { 14, 0 };
const struct luid SeCreatePagefilePrivilege       = { 15, 0 };
const struct luid SeCreatePermanentPrivilege      = { 16, 0 };
const struct luid SeBackupPrivilege               = { 17, 0 };
const struct luid SeRestorePrivilege              = { 18, 0 };
const struct luid SeShutdownPrivilege             = { 19, 0 };
const struct luid SeDebugPrivilege                = { 20, 0 };
const struct luid SeSystemEnvironmentPrivilege    = { 22, 0 };
const struct luid SeChangeNotifyPrivilege         = { 23, 0 };
const struct luid SeRemoteShutdownPrivilege       = { 24, 0 };
const struct luid SeUndockPrivilege               = { 25, 0 };
const struct luid SeManageVolumePrivilege         = { 28, 0 };
const struct luid SeImpersonatePrivilege          = { 29, 0 };
const struct luid SeCreateGlobalPrivilege         = { 30, 0 };

struct sid_attrs
{
    const struct sid *sid;
    unsigned int      attrs;
};

const struct sid world_sid = { SID_REVISION, 1, SECURITY_WORLD_SID_AUTHORITY, { SECURITY_WORLD_RID } };
const struct sid local_system_sid = { SID_REVISION, 1, SECURITY_NT_AUTHORITY, { SECURITY_LOCAL_SYSTEM_RID } };
const struct sid local_user_sid = { SID_REVISION, 5, SECURITY_NT_AUTHORITY, { SECURITY_NT_NON_UNIQUE, 0, 0, 0, 1000 } };
const struct sid builtin_admins_sid = { SID_REVISION, 2, SECURITY_NT_AUTHORITY, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS } };
const struct sid builtin_users_sid = { SID_REVISION, 2, SECURITY_NT_AUTHORITY, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_USERS } };
const struct sid domain_users_sid = { SID_REVISION, 5, SECURITY_NT_AUTHORITY, { SECURITY_NT_NON_UNIQUE, 0, 0, 0, DOMAIN_GROUP_RID_USERS } };

static const struct sid local_sid = { SID_REVISION, 1, SECURITY_LOCAL_SID_AUTHORITY, { SECURITY_LOCAL_RID } };
static const struct sid interactive_sid = { SID_REVISION, 1, SECURITY_NT_AUTHORITY, { SECURITY_INTERACTIVE_RID } };
static const struct sid anonymous_logon_sid = { SID_REVISION, 1, SECURITY_NT_AUTHORITY, { SECURITY_ANONYMOUS_LOGON_RID } };
static const struct sid authenticated_user_sid = { SID_REVISION, 1, SECURITY_NT_AUTHORITY, { SECURITY_AUTHENTICATED_USER_RID } };
static const struct sid low_label_sid = { SID_REVISION, 1, SECURITY_MANDATORY_LABEL_AUTHORITY, { SECURITY_MANDATORY_LOW_RID } };
static const struct sid medium_label_sid = { SID_REVISION, 1, SECURITY_MANDATORY_LABEL_AUTHORITY, { SECURITY_MANDATORY_MEDIUM_RID } };
static const struct sid high_label_sid = { SID_REVISION, 1, SECURITY_MANDATORY_LABEL_AUTHORITY, { SECURITY_MANDATORY_HIGH_RID } };
static const struct sid all_app_packages_sid = { SID_REVISION, 2, SECURITY_APP_PACKAGE_AUTHORITY, { SECURITY_APP_PACKAGE_BASE_RID, 1 } };

static struct luid prev_luid_value = { 1000, 0 };
static unsigned int next_appcontainer_number = 1;

static const WCHAR token_name[] = {'T','o','k','e','n'};

struct type_descr token_type =
{
    { token_name, sizeof(token_name) },   /* name */
    TOKEN_ALL_ACCESS | SYNCHRONIZE,       /* valid_access */
    {                                     /* mapping */
        STANDARD_RIGHTS_READ | TOKEN_QUERY_SOURCE | TOKEN_QUERY | TOKEN_DUPLICATE,
        STANDARD_RIGHTS_WRITE | TOKEN_ADJUST_SESSIONID | TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_GROUPS
        | TOKEN_ADJUST_PRIVILEGES,
        STANDARD_RIGHTS_EXECUTE | TOKEN_IMPERSONATE | TOKEN_ASSIGN_PRIMARY,
        TOKEN_ALL_ACCESS
    },
};

struct token
{
    struct object  obj;             /* object header */
    struct luid    token_id;        /* system-unique id of token */
    struct luid    modified_id;     /* new id allocated every time token is modified */
    struct luid    auth_id;         /* authentication id */
    struct luid    origin_id;       /* originating logon session id */
    struct luid    source_id;       /* token source identifier */
    char           source_name[8];  /* token source name */
    abstime_t      expire;          /* expiration time */
    struct list    privileges;      /* privileges available to the token */
    ULONGLONG      present_priv_mask; /* bitmask of present privileges (high_part == 0, low_part < 64) */
    ULONGLONG      enabled_priv_mask; /* bitmask of enabled privileges (high_part == 0, low_part < 64) */
    unsigned int   priv_mask_valid; /* 1 if no duplicate standard privileges exist in token->privileges */
    struct list    groups;          /* groups that the user of this token belongs to (sid_and_attributes) */
    struct list    restricted_sids; /* restricting SIDs for filtered tokens */
    struct list    capabilities;    /* AppContainer capability SIDs */
    struct sid    *user;            /* SID of user this token represents */
    struct sid    *owner;           /* SID of owner */
    struct sid    *primary_group;   /* SID of user's primary group */
    struct sid    *integrity_level; /* Mandatory integrity level SID */
    struct sid    *appcontainer_sid;/* AppContainer package SID (NULL if not AppContainer) */
    struct sid    *trust_level_sid; /* Process trust level SID (NULL if none) */
    struct token  *linked_token;    /* Explicitly linked token (optional) */
    unsigned int   primary;         /* is this a primary or impersonation token? */
    unsigned int   session_id;      /* token session id */
    struct acl    *default_dacl;    /* the default DACL to assign to objects created by this user */
    int            impersonation_level; /* impersonation level this token is capable of if non-primary token */
    int            elevation;       /* elevation type */
    unsigned int   sandbox_inert;
    unsigned int   has_restrictions;
    unsigned int   is_restricted;
    unsigned int   write_restricted;
    unsigned int   virtualization_allowed;
    unsigned int   virtualization_enabled;
    unsigned int   ui_access;
    unsigned int   mandatory_policy;
    unsigned int   is_appcontainer;
    unsigned int   appcontainer_number;
    unsigned int   private_namespace;
    unsigned int   is_appsilo;
    unsigned int   child_process_flags;
    unsigned char  audit_policy[31];
    struct list    kernel_object;   /* list of kernel object pointers */
};

struct privilege
{
    struct list entry;
    struct luid luid;
    unsigned    enabled     : 1; /* is the privilege currently enabled? */
    unsigned    def         : 1; /* is the privilege enabled by default? */
    unsigned    sim_enabled : 1; /* dry-run state for atomic adjust */
    unsigned    sim_removed : 1; /* dry-run removal state for atomic adjust */
};

struct group
{
    struct list    entry;
    unsigned int   attrs;
    struct sid     sid;
};

static void token_dump( struct object *obj, int verbose );
static void token_destroy( struct object *obj );
static int token_set_sd( struct object *obj, const struct security_descriptor *sd,
                         unsigned int set_info );
static struct list *token_get_kernel_obj_list( struct object *obj );

static const struct object_ops token_ops =
{
    .size    = sizeof(struct token),
    .type    = &token_type,
    .dump    = token_dump,
    .set_sd  = token_set_sd,
    .get_kernel_obj_list = token_get_kernel_obj_list,
    .destroy = token_destroy,
};

static void token_dump( struct object *obj, int verbose )
{
    struct token *token = (struct token *)obj;
    assert( obj->ops == &token_ops );
    fprintf( stderr, "Token id=%d.%u primary=%u impersonation level=%d\n", token->token_id.high_part,
             token->token_id.low_part, token->primary, token->impersonation_level );
}

static int token_set_sd( struct object *obj, const struct security_descriptor *sd,
                         unsigned int set_info )
{
    return default_set_sd( obj, sd, set_info & ~LABEL_SECURITY_INFORMATION );
}

static struct list *token_get_kernel_obj_list( struct object *obj )
{
    struct token *token = (struct token *)obj;
    return &token->kernel_object;
}

void security_set_thread_token( struct thread *thread, obj_handle_t handle )
{
    if (!handle)
    {
        if (thread->token)
            release_object( thread->token );
        thread->token = NULL;
    }
    else
    {
        struct token *token = (struct token *)get_handle_obj( current->process,
                                                              handle,
                                                              TOKEN_IMPERSONATE,
                                                              &token_ops );
        if (token)
        {
            if (thread->token)
                release_object( thread->token );
            thread->token = token;
        }
    }
}

const struct sid *security_unix_uid_to_sid( uid_t uid )
{
    static uid_t server_uid;
    static int server_uid_init;

    if (!server_uid_init)
    {
        server_uid = getuid();
        server_uid_init = 1;
    }
    /* very simple mapping: either the current user or not the current user */
    if (uid == server_uid)
        return &local_user_sid;
    else
        return &anonymous_logon_sid;
}

static int acl_is_valid( const struct acl *acl, data_size_t size )
{
    ULONG i;
    const struct ace *ace;
    data_size_t rem;

    if (size < sizeof(*acl) || acl->size < sizeof(*acl) || acl->size > size) return FALSE;

    rem = min( acl->size, MAX_ACL_LEN ) - sizeof(*acl);

    for (i = 0, ace = ace_first( acl ); i < acl->count; i++, ace = ace_next( ace ))
    {
        if (rem < sizeof(*ace) || ace->size < sizeof(*ace) || rem < ace->size) return FALSE;
        rem -= ace->size;
        switch (ace->type)
        {
        case ACCESS_DENIED_ACE_TYPE:
        case ACCESS_ALLOWED_ACE_TYPE:
        case SYSTEM_AUDIT_ACE_TYPE:
        case SYSTEM_ALARM_ACE_TYPE:
        case SYSTEM_MANDATORY_LABEL_ACE_TYPE:
            break;
        default:
            return FALSE;
        }
        if (!sid_valid_size( (const struct sid *)(ace + 1), ace->size - sizeof(*ace) )) return FALSE;
    }
    return TRUE;
}

static unsigned int get_sid_count( const struct sid *sid, data_size_t size )
{
    unsigned int count;

    for (count = 0; sid_valid_size( sid, size ); count++)
    {
        size -= sid_len( sid );
        sid = (const struct sid *)((char *)sid + sid_len( sid ));
    }
    return count;
}

/* checks whether all members of a security descriptor fit inside the size
 * of memory specified */
int sd_is_valid( const struct security_descriptor *sd, data_size_t size )
{
    size_t offset = sizeof(struct security_descriptor);
    const struct sid *group;
    const struct sid *owner;
    const struct acl *sacl;
    const struct acl *dacl;
    int dummy;

    if (size < offset)
        return FALSE;

    if (sd->owner_len >= offsetof(struct sid, sub_auth[255]) || offset + sd->owner_len > size) return FALSE;
    owner = sd_get_owner( sd );
    offset += sd->owner_len;
    if (owner && !sid_valid_size( owner, sd->owner_len )) return FALSE;

    if (sd->group_len >= offsetof(struct sid, sub_auth[255]) || offset + sd->group_len > size) return FALSE;
    group = sd_get_group( sd );
    offset += sd->group_len;
    if (group && !sid_valid_size( group, sd->group_len )) return FALSE;

    if ((sd->sacl_len >= MAX_ACL_LEN) || (offset + sd->sacl_len > size))
        return FALSE;
    sacl = sd_get_sacl( sd, &dummy );
    if (sacl && !acl_is_valid( sacl, sd->sacl_len ))
        return FALSE;
    offset += sd->sacl_len;

    if ((sd->dacl_len >= MAX_ACL_LEN) || (offset + sd->dacl_len > size))
        return FALSE;
    dacl = sd_get_dacl( sd, &dummy );
    if (dacl && !acl_is_valid( dacl, sd->dacl_len ))
        return FALSE;

    return TRUE;
}

/* extract security labels from SACL */
struct acl *extract_security_labels( const struct acl *sacl )
{
    size_t size = sizeof(*sacl);
    const struct ace *ace;
    struct ace *label_ace;
    unsigned int i, count = 0;
    struct acl *label_acl;

    for (i = 0, ace = ace_first( sacl ); i < sacl->count; i++, ace = ace_next( ace ))
    {
        if (ace->type == SYSTEM_MANDATORY_LABEL_ACE_TYPE)
        {
            size += ace->size;
            count++;
        }
    }

    label_acl = mem_alloc( size );
    if (!label_acl) return NULL;

    label_acl->revision = sacl->revision;
    label_acl->pad1     = 0;
    label_acl->size     = size;
    label_acl->count    = count;
    label_acl->pad2     = 0;

    label_ace = ace_first( label_acl );
    for (i = 0, ace = ace_first( sacl ); i < sacl->count; i++, ace = ace_next( ace ))
        if (ace->type == SYSTEM_MANDATORY_LABEL_ACE_TYPE)
            label_ace = mem_append( label_ace, ace, ace->size );

    return label_acl;
}

/* replace security labels in an existing SACL */
struct acl *replace_security_labels( const struct acl *old_sacl, const struct acl *new_sacl )
{
    const struct ace *ace;
    struct ace *replaced_ace;
    unsigned int i, count = 0;
    unsigned char revision = ACL_REVISION;
    struct acl *replaced_acl;
    data_size_t size = sizeof(*replaced_acl);

    if (old_sacl)
    {
        revision = max( revision, old_sacl->revision );
        for (i = 0, ace = ace_first( old_sacl ); i < old_sacl->count; i++, ace = ace_next( ace ))
        {
            if (ace->type == SYSTEM_MANDATORY_LABEL_ACE_TYPE) continue;
            size += ace->size;
            count++;
        }
    }

    if (new_sacl)
    {
        revision = max( revision, new_sacl->revision );
        for (i = 0, ace = ace_first( new_sacl ); i < new_sacl->count; i++, ace = ace_next( ace ))
        {
            if (ace->type != SYSTEM_MANDATORY_LABEL_ACE_TYPE) continue;
            size += ace->size;
            count++;
        }
    }
    if (size > MAX_ACL_LEN)
    {
        set_error( STATUS_INVALID_ACL );
        return NULL;
    }

    replaced_acl = mem_alloc( size );
    if (!replaced_acl) return NULL;

    replaced_acl->revision = revision;
    replaced_acl->pad1     = 0;
    replaced_acl->size     = size;
    replaced_acl->count    = count;
    replaced_acl->pad2     = 0;

    replaced_ace = (struct ace *)(replaced_acl + 1);
    if (old_sacl)
    {
        for (i = 0, ace = ace_first( old_sacl ); i < old_sacl->count; i++, ace = ace_next( ace ))
            if (ace->type != SYSTEM_MANDATORY_LABEL_ACE_TYPE)
                replaced_ace = mem_append( replaced_ace, ace, ace->size );
    }

    if (new_sacl)
    {
        for (i = 0, ace = ace_first( new_sacl ); i < new_sacl->count; i++, ace = ace_next( ace ))
            if (ace->type == SYSTEM_MANDATORY_LABEL_ACE_TYPE)
                replaced_ace = mem_append( replaced_ace, ace, ace->size );
    }

    return replaced_acl;
}

static inline int is_equal_luid( struct luid luid1, struct luid luid2 )
{
    return (luid1.low_part == luid2.low_part && luid1.high_part == luid2.high_part);
}

static inline void allocate_luid( struct luid *luid )
{
    prev_luid_value.low_part++;
    *luid = prev_luid_value;
}

DECL_HANDLER( allocate_locally_unique_id )
{
    allocate_luid( &reply->luid );
}

static inline struct luid_attr luid_and_attr_from_privilege( const struct privilege *in )
{
    struct luid_attr ret = { in->luid };

    ret.attrs = (in->enabled ? SE_PRIVILEGE_ENABLED : 0) |
                (in->def ? SE_PRIVILEGE_ENABLED_BY_DEFAULT : 0);
    return ret;
}

static struct privilege *privilege_add( struct token *token, struct luid luid, int enabled )
{
    struct privilege *privilege = mem_alloc( sizeof(*privilege) );
    if (privilege)
    {
        privilege->luid = luid;
        privilege->def = privilege->enabled = (enabled != 0);
        list_add_tail( &token->privileges, &privilege->entry );
        if (luid.high_part == 0 && luid.low_part < 64)
        {
            ULONGLONG bit = (ULONGLONG)1 << luid.low_part;
            if (token->present_priv_mask & bit)
                token->priv_mask_valid = 0;
            else
            {
                token->present_priv_mask |= bit;
                if (privilege->enabled) token->enabled_priv_mask |= bit;
            }
        }
    }
    return privilege;
}

static inline void privilege_remove( struct token *token, struct privilege *privilege )
{
    if (token->priv_mask_valid &&
        privilege->luid.high_part == 0 && privilege->luid.low_part < 64)
    {
        ULONGLONG bit = (ULONGLONG)1 << privilege->luid.low_part;
        token->present_priv_mask &= ~bit;
        token->enabled_priv_mask &= ~bit;
    }
    list_remove( &privilege->entry );
    free( privilege );
}

static void free_group_list( struct list *head )
{
    struct list *cursor, *cursor_next;
    LIST_FOR_EACH_SAFE( cursor, cursor_next, head )
    {
        struct group *group = LIST_ENTRY( cursor, struct group, entry );
        list_remove( &group->entry );
        free( group );
    }
}

static int add_group_entry( struct list *head, const struct sid *sid, unsigned int attrs )
{
    size_t size = offsetof( struct group, sid.sub_auth[sid->sub_count] );
    struct group *group = mem_alloc( size );
    if (!group) return 0;
    group->attrs = attrs;
    copy_sid( &group->sid, sid );
    list_add_tail( head, &group->entry );
    return 1;
}

static int copy_group_list( struct list *dst, const struct list *src )
{
    const struct group *group;
    LIST_FOR_EACH_ENTRY( group, src, const struct group, entry )
    {
        if (!add_group_entry( dst, &group->sid, group->attrs )) return 0;
    }
    return 1;
}

static unsigned int token_get_flags( const struct token *token )
{
    unsigned int flags = 0;
    if (token->sandbox_inert)          flags |= TOKEN_INFO_SANDBOX_INERT;
    if (token->has_restrictions)       flags |= TOKEN_INFO_HAS_RESTRICTIONS;
    if (token->is_restricted)          flags |= TOKEN_INFO_IS_RESTRICTED;
    if (token->virtualization_allowed) flags |= TOKEN_INFO_VIRT_ALLOWED;
    if (token->virtualization_enabled) flags |= TOKEN_INFO_VIRT_ENABLED;
    if (token->ui_access)              flags |= TOKEN_INFO_UI_ACCESS;
    if (token->is_appcontainer)        flags |= TOKEN_INFO_IS_APPCONTAINER;
    if (token->private_namespace)      flags |= TOKEN_INFO_PRIVATE_NAMESPACE;
    if (token->is_appsilo)             flags |= TOKEN_INFO_IS_APPSILO;
    if (token->is_appcontainer || token->is_restricted ||
        (token->integrity_level && token->integrity_level->sub_count >= 1 &&
         token->integrity_level->sub_auth[0] <= SECURITY_MANDATORY_LOW_RID))
        flags |= TOKEN_INFO_IS_SANDBOXED;
    return flags;
}

static int caller_has_privilege( struct luid luid )
{
    struct token *tok = current->token ? current->token : current->process->token;
    const struct luid_attr req_priv = { luid, 0 };
    return tok && token_check_privileges( tok, TRUE, &req_priv, 1, NULL );
}

static int is_valid_integrity_sid( const struct sid *sid, data_size_t size )
{
    static const SID_IDENTIFIER_AUTHORITY label_auth = { SECURITY_MANDATORY_LABEL_AUTHORITY };
    if (!sid || !sid_valid_size( sid, size )) return 0;
    if (sid->revision != SID_REVISION || sid->sub_count != 1) return 0;
    if (memcmp( &sid->id_auth, &label_auth, sizeof(label_auth) )) return 0;
    return 1;
}

static void token_destroy( struct object *obj )
{
    struct token* token;
    struct list *cursor, *cursor_next;

    assert( obj->ops == &token_ops );
    token = (struct token *)obj;

    free( token->user );
    free( token->owner );
    free( token->primary_group );
    free( token->integrity_level );
    free( token->appcontainer_sid );
    free( token->trust_level_sid );
    if (token->linked_token) release_object( token->linked_token );

    LIST_FOR_EACH_SAFE( cursor, cursor_next, &token->privileges )
    {
        struct privilege *privilege = LIST_ENTRY( cursor, struct privilege, entry );
        privilege_remove( token, privilege );
    }

    free_group_list( &token->groups );
    free_group_list( &token->restricted_sids );
    free_group_list( &token->capabilities );

    free( token->default_dacl );
}

/* creates a new token.
 *  groups may be NULL if group_count is 0.
 *  privs may be NULL if priv_count is 0.
 *  default_dacl may be NULL, indicating that all objects created by the user
 *   are unsecured.
 *  modified_id may be NULL, indicating that a new modified_id luid should be
 *   allocated.
 */
static struct token *create_token( unsigned int primary, unsigned int session_id, const struct sid *user,
                                   const struct sid *owner, const struct sid *primary_group,
                                   const struct sid_attrs *groups, unsigned int group_count,
                                   const struct luid_attr *privs, unsigned int priv_count,
                                   const struct acl *default_dacl, const struct luid *modified_id,
                                   int impersonation_level, int elevation )
{
    struct token *token = alloc_object( &token_ops );
    if (token)
    {
        unsigned int i;

        allocate_luid( &token->token_id );
        if (modified_id)
            token->modified_id = *modified_id;
        else
            allocate_luid( &token->modified_id );
        allocate_luid( &token->auth_id );
        token->origin_id = token->auth_id;
        allocate_luid( &token->source_id );
        memcpy( token->source_name, "User32  ", 8 );
        token->expire = 0x7fffffffffffffffLL;
        list_init( &token->privileges );
        token->present_priv_mask = 0;
        token->enabled_priv_mask = 0;
        token->priv_mask_valid = 1;
        list_init( &token->groups );
        list_init( &token->restricted_sids );
        list_init( &token->capabilities );
        list_init( &token->kernel_object );
        token->primary = primary;
        token->session_id = session_id;
        /* primary tokens don't have impersonation levels */
        if (primary)
            token->impersonation_level = -1;
        else
            token->impersonation_level = impersonation_level;
        token->default_dacl = NULL;
        token->integrity_level = memdup( &high_label_sid, sid_len( &high_label_sid ) );
        token->appcontainer_sid = NULL;
        token->trust_level_sid = NULL;
        token->linked_token = NULL;
        token->elevation = elevation;
        token->sandbox_inert = 0;
        token->has_restrictions = 0;
        token->is_restricted = 0;
        token->write_restricted = 0;
        token->virtualization_allowed = 0;
        token->virtualization_enabled = 0;
        token->ui_access = 0;
        token->mandatory_policy = TOKEN_MANDATORY_POLICY_NO_WRITEUP;
        token->is_appcontainer = 0;
        token->appcontainer_number = 0;
        token->private_namespace = 0;
        token->is_appsilo = 0;
        token->child_process_flags = 0;
        memset( token->audit_policy, 0, sizeof(token->audit_policy) );

        /* copy user */
        token->user = memdup( user, sid_len( user ));
        if (!token->user)
        {
            release_object( token );
            return NULL;
        }

        /* copy owner */
        token->owner = memdup( owner, sid_len( owner ));
        if (!token->owner)
        {
            release_object( token );
            return NULL;
        }

        /* copy primary group */
        token->primary_group = memdup( primary_group, sid_len( primary_group ));
        if (!token->primary_group)
        {
            release_object( token );
            return NULL;
        }

        /* copy groups */
        for (i = 0; i < group_count; i++)
        {
            size_t size = offsetof( struct group, sid.sub_auth[groups[i].sid->sub_count] );
            struct group *group = mem_alloc( size );

            if (!group)
            {
                release_object( token );
                return NULL;
            }
            group->attrs = groups[i].attrs;
            copy_sid( &group->sid, groups[i].sid );
            list_add_tail( &token->groups, &group->entry );
        }

        /* copy privileges */
        for (i = 0; i < priv_count; i++)
        {
            /* note: we don't check uniqueness: the caller must make sure
             * privs doesn't contain any duplicate luids */
            if (!privilege_add( token, privs[i].luid, privs[i].attrs & SE_PRIVILEGE_ENABLED ))
            {
                release_object( token );
                return NULL;
            }
        }

        if (default_dacl)
        {
            token->default_dacl = memdup( default_dacl, default_dacl->size );
            if (!token->default_dacl)
            {
                release_object( token );
                return NULL;
            }
        }
    }
    return token;
}

static int filter_group( struct group *group, const struct sid *filter, unsigned int count )
{
    unsigned int i;

    for (i = 0; i < count; i++)
    {
        if (equal_sid( &group->sid, filter )) return 1;
        filter = (const struct sid *)((char *)filter + sid_len( filter ));
    }

    return 0;
}

static int filter_privilege( struct privilege *privilege, const struct luid_attr *filter, unsigned int count )
{
    unsigned int i;

    for (i = 0; i < count; i++)
        if (is_equal_luid( privilege->luid, filter[i].luid )) return 1;

    return 0;
}

static struct token *token_duplicate_ex( struct token *src_token, unsigned primary,
                                         int impersonation_level, int effective_only,
                                         const struct security_descriptor *sd,
                                         const struct luid_attr *remove_privs, unsigned int remove_priv_count,
                                         const struct sid *remove_groups, unsigned int remove_group_count )
{
    const struct luid *modified_id =
        (primary && !effective_only) || (!effective_only && impersonation_level == src_token->impersonation_level) ?
            &src_token->modified_id : NULL;
    struct token *token = NULL;
    struct privilege *privilege;
    struct group *group;

    if (!src_token->primary && primary && src_token->impersonation_level < SecurityImpersonation)
    {
        set_error( STATUS_BAD_IMPERSONATION_LEVEL );
        return NULL;
    }

    if (!primary &&
        (impersonation_level < SecurityAnonymous ||
         impersonation_level > SecurityDelegation ||
         (!src_token->primary && (impersonation_level > src_token->impersonation_level))))
    {
        set_error( STATUS_BAD_IMPERSONATION_LEVEL );
        return NULL;
    }

    token = create_token( primary, src_token->session_id, src_token->user, src_token->owner,
                          src_token->primary_group, NULL, 0, NULL, 0, src_token->default_dacl,
                          modified_id, impersonation_level, src_token->elevation );
    if (!token) return token;

    token->auth_id                = src_token->auth_id;
    token->origin_id              = src_token->origin_id;
    token->source_id              = src_token->source_id;
    memcpy( token->source_name, src_token->source_name, sizeof(token->source_name) );
    token->expire                 = src_token->expire;
    token->sandbox_inert          = src_token->sandbox_inert;
    token->has_restrictions       = src_token->has_restrictions;
    token->is_restricted          = src_token->is_restricted;
    token->write_restricted       = src_token->write_restricted;
    token->virtualization_allowed = src_token->virtualization_allowed;
    token->virtualization_enabled = src_token->virtualization_enabled;
    token->ui_access              = src_token->ui_access;
    token->mandatory_policy       = src_token->mandatory_policy;
    token->is_appcontainer        = src_token->is_appcontainer;
    token->appcontainer_number    = src_token->appcontainer_number;
    token->private_namespace      = src_token->private_namespace;
    token->is_appsilo             = src_token->is_appsilo;
    token->child_process_flags    = src_token->child_process_flags;
    memcpy( token->audit_policy, src_token->audit_policy, sizeof(token->audit_policy) );

    if (src_token->integrity_level)
    {
        free( token->integrity_level );
        token->integrity_level = memdup( src_token->integrity_level, sid_len( src_token->integrity_level ) );
        if (!token->integrity_level) { release_object( token ); return NULL; }
    }
    if (src_token->appcontainer_sid)
    {
        token->appcontainer_sid = memdup( src_token->appcontainer_sid, sid_len( src_token->appcontainer_sid ) );
        if (!token->appcontainer_sid) { release_object( token ); return NULL; }
    }
    if (src_token->trust_level_sid)
    {
        token->trust_level_sid = memdup( src_token->trust_level_sid, sid_len( src_token->trust_level_sid ) );
        if (!token->trust_level_sid) { release_object( token ); return NULL; }
    }
    if (!copy_group_list( &token->restricted_sids, &src_token->restricted_sids ) ||
        !copy_group_list( &token->capabilities, &src_token->capabilities ))
    {
        release_object( token );
        return NULL;
    }

    /* copy groups */
    LIST_FOR_EACH_ENTRY( group, &src_token->groups, struct group, entry )
    {
        size_t size = offsetof( struct group, sid.sub_auth[group->sid.sub_count] );
        struct group *newgroup;
        if (effective_only && !(group->attrs & SE_GROUP_ENABLED) && !(group->attrs & SE_GROUP_USE_FOR_DENY_ONLY))
            continue;
        newgroup = mem_alloc( size );
        if (!newgroup)
        {
            release_object( token );
            return NULL;
        }
        memcpy( newgroup, group, size );
        if (filter_group( group, remove_groups, remove_group_count ))
        {
            newgroup->attrs &= ~(SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT);
            newgroup->attrs |= SE_GROUP_USE_FOR_DENY_ONLY;
        }
        list_add_tail( &token->groups, &newgroup->entry );
    }

    /* copy privileges */
    LIST_FOR_EACH_ENTRY( privilege, &src_token->privileges, struct privilege, entry )
    {
        if (effective_only && !privilege->enabled) continue;
        if (filter_privilege( privilege, remove_privs, remove_priv_count )) continue;
        if (!privilege_add( token, privilege->luid, privilege->enabled ))
        {
            release_object( token );
            return NULL;
        }
    }

    if (sd) default_set_sd( &token->obj, sd, OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION |
                            DACL_SECURITY_INFORMATION | SACL_SECURITY_INFORMATION );

    if (src_token->obj.sd)
    {
        const struct acl *sacl;
        const struct ace *ace;
        unsigned int i;
        int present;

        sacl = sd_get_sacl( src_token->obj.sd, &present );
        if (present && sacl)
        {
            for (i = 0, ace = ace_first( sacl ); i < sacl->count; i++, ace = ace_next( ace ))
            {
                if (ace->type != SYSTEM_MANDATORY_LABEL_ACE_TYPE) continue;
                token_assign_label( token, (const struct sid *)(ace + 1) );
            }
        }
    }

    return token;
}

struct token *token_duplicate( struct token *src_token, unsigned primary,
                               int impersonation_level, const struct security_descriptor *sd,
                               const struct luid_attr *remove_privs, unsigned int remove_priv_count,
                               const struct sid *remove_groups, unsigned int remove_group_count)
{
    return token_duplicate_ex( src_token, primary, impersonation_level, 0, sd,
                               remove_privs, remove_priv_count, remove_groups, remove_group_count );
}

static struct acl *create_default_dacl( const struct sid *user )
{
    struct ace *ace;
    struct acl *default_dacl;
    size_t default_dacl_size = sizeof(*default_dacl) + 2 * sizeof(*ace) +
                               sid_len( &local_system_sid ) + sid_len( user );

    default_dacl = mem_alloc( default_dacl_size );
    if (!default_dacl) return NULL;

    default_dacl->revision = ACL_REVISION;
    default_dacl->pad1     = 0;
    default_dacl->size     = default_dacl_size;
    default_dacl->count    = 2;
    default_dacl->pad2     = 0;

    /* GENERIC_ALL for Local System */
    ace = set_ace( ace_first( default_dacl ), &local_system_sid, ACCESS_ALLOWED_ACE_TYPE, 0, GENERIC_ALL );
    /* GENERIC_ALL for specified user */
    set_ace( ace_next( ace ), user, ACCESS_ALLOWED_ACE_TYPE, 0, GENERIC_ALL );

    return default_dacl;
}

struct sid_data
{
    SID_IDENTIFIER_AUTHORITY idauth;
    int count;
    unsigned int subauth[MAX_SUBAUTH_COUNT];
};

static struct security_descriptor *create_security_label_sd( struct token *token, const struct sid *label_sid )
{
    size_t sid_size = sid_len( label_sid ), sacl_size, sd_size;
    struct security_descriptor *sd;
    struct acl *sacl;

    sacl_size = sizeof(*sacl) + sizeof(struct ace) + sid_size;
    sd_size = sizeof(struct security_descriptor) + sacl_size;
    if (!(sd = mem_alloc( sd_size )))
        return NULL;

    sd->control   = SE_SACL_PRESENT;
    sd->owner_len = 0;
    sd->group_len = 0;
    sd->sacl_len  = sacl_size;
    sd->dacl_len  = 0;

    sacl = (struct acl *)(sd + 1);
    sacl->revision = ACL_REVISION;
    sacl->pad1     = 0;
    sacl->size     = sacl_size;
    sacl->count    = 1;
    sacl->pad2     = 0;

    set_ace( ace_first( sacl ), label_sid, SYSTEM_MANDATORY_LABEL_ACE_TYPE, 0,
             SYSTEM_MANDATORY_LABEL_NO_WRITE_UP );
    assert( sd_is_valid( sd, sd_size ) );
    return sd;
}

int token_assign_label( struct token *token, const struct sid *label )
{
    struct security_descriptor *sd;
    struct sid *il_copy;
    int ret = 0;

    if ((il_copy = memdup( label, sid_len( label ) )))
    {
        free( token->integrity_level );
        token->integrity_level = il_copy;
    }

    if ((sd = create_security_label_sd( token, label )))
    {
        ret = set_sd_defaults_from_token( &token->obj, sd, LABEL_SECURITY_INFORMATION, token );
        free( sd );
    }

    return ret;
}

struct token *get_token_obj( struct process *process, obj_handle_t handle, unsigned int access )
{
    return (struct token *)get_handle_obj( process, handle, access, &token_ops );
}

struct token *token_create_admin( unsigned primary, int impersonation_level, int elevation, unsigned int session_id )
{
    struct token *token = NULL;
    struct sid alias_admins_sid = { SID_REVISION, 2, SECURITY_NT_AUTHORITY, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS }};
    struct sid alias_users_sid = { SID_REVISION, 2, SECURITY_NT_AUTHORITY, { SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_USERS }};
    /* on Windows, this value changes every time the user logs on */
    struct sid logon_sid = { SID_REVISION, 3, SECURITY_NT_AUTHORITY, { SECURITY_LOGON_IDS_RID, 0, 0 /* FIXME: should be randomly generated when tokens are inherited by new processes */ }};
    const struct sid *user_sid = security_unix_uid_to_sid( getuid() );
    struct acl *default_dacl = create_default_dacl( user_sid );
    const struct luid_attr admin_privs[] =
    {
        { SeChangeNotifyPrivilege, SE_PRIVILEGE_ENABLED },
        { SeTcbPrivilege, 0 },
        { SeSecurityPrivilege, 0 },
        { SeBackupPrivilege, 0 },
        { SeRestorePrivilege, 0 },
        { SeSystemtimePrivilege, 0 },
        { SeShutdownPrivilege, 0 },
        { SeRemoteShutdownPrivilege, 0 },
        { SeTakeOwnershipPrivilege, 0 },
        { SeDebugPrivilege, 0 },
        { SeSystemEnvironmentPrivilege, 0 },
        { SeSystemProfilePrivilege, 0 },
        { SeProfileSingleProcessPrivilege, 0 },
        { SeIncreaseBasePriorityPrivilege, 0 },
        { SeLoadDriverPrivilege, SE_PRIVILEGE_ENABLED },
        { SeCreatePagefilePrivilege, 0 },
        { SeIncreaseQuotaPrivilege, 0 },
        { SeUndockPrivilege, 0 },
        { SeManageVolumePrivilege, 0 },
        { SeImpersonatePrivilege, SE_PRIVILEGE_ENABLED },
        { SeCreateGlobalPrivilege, SE_PRIVILEGE_ENABLED },
    };
    /* note: we don't include non-builtin groups here for the user -
     * telling us these is the job of a client-side program */
    const struct sid_attrs admin_groups[] =
    {
        { &world_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY },
        { &local_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY },
        { &interactive_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY },
        { &authenticated_user_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY },
        { &domain_users_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY|SE_GROUP_OWNER },
        { &alias_admins_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY|SE_GROUP_OWNER },
        { &alias_users_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY },
        { &logon_sid, SE_GROUP_ENABLED|SE_GROUP_ENABLED_BY_DEFAULT|SE_GROUP_MANDATORY|SE_GROUP_LOGON_ID },
    };

    token = create_token( primary, session_id, user_sid, user_sid, &domain_users_sid,
                          admin_groups, ARRAY_SIZE( admin_groups ), admin_privs, ARRAY_SIZE( admin_privs ),
                          default_dacl, NULL, impersonation_level, elevation );

    /* Assign a high security label to the token. The default would be medium
     * but Wine provides admin access to all applications right now so high
     * makes more sense for the time being. */
    if (!token_assign_label( token, &high_label_sid ))
    {
        release_object( token );
        return NULL;
    }

    free( default_dacl );
    return token;
}

static struct privilege *token_find_privilege( struct token *token, struct luid luid, int enabled_only )
{
    struct privilege *privilege;

    if (token->priv_mask_valid && luid.high_part == 0 && luid.low_part < 64)
    {
        ULONGLONG bit = (ULONGLONG)1 << luid.low_part;
        if (!((enabled_only ? token->enabled_priv_mask : token->present_priv_mask) & bit))
            return NULL;
    }

    LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
    {
        if (is_equal_luid( luid, privilege->luid ))
        {
            if (enabled_only && !privilege->enabled)
                return NULL;
            return privilege;
        }
    }
    return NULL;
}

int token_check_privileges( struct token *token, int all_required, const struct luid_attr *reqprivs,
                            unsigned int count, struct luid_attr *usedprivs)
{
    unsigned int i, enabled_count = 0;

    for (i = 0; i < count; i++)
    {
        int enabled;

        if (token->priv_mask_valid &&
            reqprivs[i].luid.high_part == 0 && reqprivs[i].luid.low_part < 64)
        {
            enabled = !!(token->enabled_priv_mask & ((ULONGLONG)1 << reqprivs[i].luid.low_part));
        }
        else
        {
            struct privilege *privilege = token_find_privilege( token, reqprivs[i].luid, TRUE );
            enabled = (privilege && privilege->enabled);
        }

        if (usedprivs)
            usedprivs[i] = reqprivs[i];

        if (enabled)
        {
            enabled_count++;
            if (usedprivs) usedprivs[i].attrs |= SE_PRIVILEGE_USED_FOR_ACCESS;
            else if (!all_required) return TRUE;
        }
        else if (!usedprivs && all_required)
        {
            return FALSE;
        }
    }

    if (all_required)
        return (enabled_count == count);
    else
        return (enabled_count > 0);
}

int token_sid_present( struct token *token, const struct sid *sid, int deny )
{
    struct group *group;

    if (equal_sid( token->user, sid )) return TRUE;

    LIST_FOR_EACH_ENTRY( group, &token->groups, struct group, entry )
    {
        if (deny)
        {
            if (!(group->attrs & (SE_GROUP_ENABLED | SE_GROUP_USE_FOR_DENY_ONLY))) continue;
        }
        else
        {
            if (!(group->attrs & SE_GROUP_ENABLED) || (group->attrs & SE_GROUP_USE_FOR_DENY_ONLY)) continue;
        }
        if (equal_sid( &group->sid, sid )) return TRUE;
    }

    return FALSE;
}

static int token_restricted_sid_present( struct token *token, const struct sid *sid )
{
    struct group *group;
    LIST_FOR_EACH_ENTRY( group, &token->restricted_sids, struct group, entry )
    {
        if (equal_sid( &group->sid, sid )) return TRUE;
    }
    return FALSE;
}

static int token_appcontainer_sid_present( struct token *token, const struct sid *sid )
{
    struct group *group;
    if (equal_sid( &all_app_packages_sid, sid )) return TRUE;
    if (token->appcontainer_sid && equal_sid( token->appcontainer_sid, sid )) return TRUE;
    LIST_FOR_EACH_ENTRY( group, &token->capabilities, struct group, entry )
    {
        if (!(group->attrs & SE_GROUP_ENABLED)) continue;
        if (equal_sid( &group->sid, sid )) return TRUE;
    }
    return FALSE;
}

static unsigned int eval_dacl_pass( const struct acl *dacl, const struct generic_map *mapping,
                                    unsigned int desired_access, unsigned int initial_access,
                                    unsigned int initial_denied, struct token *token,
                                    int pass_mode )
{
    unsigned int current_access = initial_access;
    unsigned int denied_access = initial_denied;
    int max_allowed = !!(desired_access & MAXIMUM_ALLOWED);
    const struct ace *ace;
    ULONG i;

    if (!max_allowed && (current_access & desired_access) == desired_access &&
        !(desired_access & denied_access))
        return current_access & desired_access;

    for (i = 0, ace = ace_first( dacl ); i < dacl->count; i++, ace = ace_next( ace ))
    {
        const struct sid *sid;
        unsigned int access;
        int match = 0;

        if (ace->flags & INHERIT_ONLY_ACE) continue;

        switch (ace->type)
        {
        case ACCESS_DENIED_ACE_TYPE:
            access = map_access( ace->mask, mapping );
            if (max_allowed)
            {
                if (!(access & ~denied_access)) continue;
            }
            else
            {
                if (!(access & (desired_access & ~current_access))) continue;
            }
            sid = (const struct sid *)(ace + 1);
            if (pass_mode == 0) match = token_sid_present( token, sid, TRUE );
            else if (pass_mode == 1) match = token_restricted_sid_present( token, sid );
            else match = token_appcontainer_sid_present( token, sid );
            if (match)
            {
                if (max_allowed)
                    denied_access |= access;
                else
                {
                    denied_access |= (access & ~current_access);
                    if (desired_access & denied_access) return 0;
                }
            }
            break;
        case ACCESS_ALLOWED_ACE_TYPE:
            access = map_access( ace->mask, mapping );
            if (max_allowed)
            {
                if (!(access & ~(current_access | denied_access))) continue;
            }
            else
            {
                if (!(access & (desired_access & ~(current_access | denied_access)))) continue;
            }
            sid = (const struct sid *)(ace + 1);
            if (pass_mode == 0) match = token_sid_present( token, sid, FALSE );
            else if (pass_mode == 1) match = token_restricted_sid_present( token, sid );
            else match = token_appcontainer_sid_present( token, sid );
            if (match)
            {
                if (max_allowed)
                    current_access |= access;
                else
                    current_access |= (access & ~denied_access);
            }
            break;
        }

        if (!max_allowed &&
            (current_access & desired_access) == desired_access)
            break;
    }

    if (max_allowed)
        return current_access & ~denied_access;
    if ((current_access & desired_access) == desired_access)
        return current_access & desired_access;
    return 0;
}

/* Checks access to a security descriptor. 'sd' must have been validated by
 * caller. It returns STATUS_SUCCESS if call succeeded or an error indicating
 * the reason. 'status' parameter will indicate if access is granted or denied.
 *
 * If both returned value and 'status' are STATUS_SUCCESS then access is granted.
 */
static unsigned int token_access_check( struct token *token,
                                 const struct security_descriptor *sd,
                                 unsigned int desired_access,
                                 struct luid_attr *privs,
                                 unsigned int *priv_count,
                                 const struct generic_map *mapping,
                                 unsigned int *granted_access,
                                 unsigned int *status )
{
    unsigned int current_access = 0;
    unsigned int denied_access = 0;
    unsigned int il_blocked = 0;
    unsigned int granted;
    ULONG i;
    const struct acl *dacl, *sacl;
    int dacl_present, sacl_present;
    const struct ace *ace;
    const struct sid *owner;

    /* assume no access rights */
    *granted_access = 0;

    dacl = sd_get_dacl( sd, &dacl_present );
    sacl = sd_get_sacl( sd, &sacl_present );
    owner = sd_get_owner( sd );
    if (!owner || !sd_get_group( sd ))
    {
        if (priv_count) *priv_count = 0;
        return STATUS_INVALID_SECURITY_DESCR;
    }

    /* fail if desired_access contains generic rights */
    if (desired_access & (GENERIC_READ|GENERIC_WRITE|GENERIC_EXECUTE|GENERIC_ALL))
    {
        if (priv_count) *priv_count = 0;
        return STATUS_GENERIC_NOT_MAPPED;
    }

    /* 1: Mandatory Integrity Label check (BEFORE DACL and BEFORE NULL-DACL grant) */
    if (sacl_present && sacl)
    {
        unsigned int tok_rid = (token->integrity_level && token->integrity_level->sub_count >= 1)
                               ? token->integrity_level->sub_auth[0] : SECURITY_MANDATORY_MEDIUM_RID;
        for (i = 0, ace = ace_first( sacl ); i < sacl->count; i++, ace = ace_next( ace ))
        {
            const struct sid *label_sid;
            if (ace->type != SYSTEM_MANDATORY_LABEL_ACE_TYPE) continue;
            if (ace->flags & INHERIT_ONLY_ACE) continue;
            label_sid = (const struct sid *)(ace + 1);
            if (label_sid->sub_count >= 1 && tok_rid < label_sid->sub_auth[0])
            {
                if (ace->mask & SYSTEM_MANDATORY_LABEL_NO_WRITE_UP)
                    il_blocked |= (mapping->write & ~(READ_CONTROL | SYNCHRONIZE)) |
                                  WRITE_DAC | WRITE_OWNER | DELETE | ACCESS_SYSTEM_SECURITY;
                if (ace->mask & SYSTEM_MANDATORY_LABEL_NO_READ_UP)
                    il_blocked |= (mapping->read & ~(READ_CONTROL | SYNCHRONIZE));
                if (ace->mask & SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP)
                    il_blocked |= (mapping->exec & ~(READ_CONTROL | SYNCHRONIZE));
            }
        }
        if (il_blocked)
        {
            if (!(desired_access & MAXIMUM_ALLOWED) && (desired_access & il_blocked))
            {
                if (priv_count) *priv_count = 0;
                *granted_access = 0;
                *status = STATUS_ACCESS_DENIED;
                return STATUS_SUCCESS;
            }
            denied_access |= il_blocked;
        }
    }

    /* 2: Check ACCESS_SYSTEM_SECURITY BEFORE NULL-DACL early grant */
    if (desired_access & ACCESS_SYSTEM_SECURITY)
    {
        const struct luid_attr security_priv = { SeSecurityPrivilege, 0 };
        struct luid_attr retpriv = security_priv;
        if (token_check_privileges( token, TRUE, &security_priv, 1, &retpriv ))
        {
            if (priv_count)
            {
                if (*priv_count >= 1)
                {
                    *priv_count = 1;
                    *privs = retpriv;
                }
                else
                {
                    *priv_count = 1;
                    return STATUS_BUFFER_TOO_SMALL;
                }
            }
            current_access |= ACCESS_SYSTEM_SECURITY;
            if (desired_access == current_access)
            {
                *granted_access = current_access;
                return *status = STATUS_SUCCESS;
            }
        }
        else
        {
            if (priv_count) *priv_count = 0;
            *status = STATUS_PRIVILEGE_NOT_HELD;
            return STATUS_SUCCESS;
        }
    }
    else if (priv_count) *priv_count = 0;

    /* 3: Grant desired access if the object has NULL DACL */
    if (!dacl_present || !dacl)
    {
        if (desired_access & MAXIMUM_ALLOWED)
            *granted_access = (mapping->all | current_access) & ~denied_access;
        else
            *granted_access = desired_access;
        *status = *granted_access ? STATUS_SUCCESS : STATUS_ACCESS_DENIED;
        return STATUS_SUCCESS;
    }

    /* 4: Owner implicit rights: ONLY READ_CONTROL | WRITE_DAC (never DELETE/WRITE_OWNER/SYNCHRONIZE) */
    if (token_sid_present( token, owner, FALSE ))
    {
        unsigned int owner_rights = (READ_CONTROL | WRITE_DAC) & ~denied_access;
        current_access |= owner_rights;
        if (!(desired_access & MAXIMUM_ALLOWED) &&
            (current_access & desired_access) == desired_access &&
            !token->is_restricted && !token->is_appcontainer)
        {
            *granted_access = desired_access;
            return *status = STATUS_SUCCESS;
        }
    }

    /* 5: Pass 1 — Grant rights according to the DACL for normal token SIDs */
    granted = eval_dacl_pass( dacl, mapping, desired_access, current_access, denied_access, token, 0 );

    /* 6: Pass 2 — Restricted SIDs dual-pass check */
    if (granted && token->is_restricted)
    {
        unsigned int write_bits = (mapping->write & ~(READ_CONTROL | SYNCHRONIZE)) |
                                  WRITE_DAC | WRITE_OWNER | DELETE;
        if (!token->write_restricted || (granted & write_bits))
        {
            unsigned int restr_init = (current_access & ACCESS_SYSTEM_SECURITY);
            unsigned int restr_desired = (desired_access & MAXIMUM_ALLOWED) ? MAXIMUM_ALLOWED :
                                         (token->write_restricted ? (granted & write_bits) : granted);
            unsigned int restr_granted;
            if (token_restricted_sid_present( token, owner ))
                restr_init |= (READ_CONTROL | WRITE_DAC) & ~denied_access;
            restr_granted = eval_dacl_pass( dacl, mapping, restr_desired,
                                            restr_init, denied_access, token, 1 );
            if (token->write_restricted)
                granted = (granted & ~write_bits) | (granted & restr_granted & write_bits);
            else
                granted &= restr_granted;
            if (!(desired_access & MAXIMUM_ALLOWED) && (granted & desired_access) != desired_access)
                granted = 0;
        }
    }

    /* 7: Pass 3 — AppContainer dual-pass check */
    if (granted && token->is_appcontainer)
    {
        unsigned int ac_init = (current_access & ACCESS_SYSTEM_SECURITY);
        unsigned int ac_granted = eval_dacl_pass( dacl, mapping,
                                                  (desired_access & MAXIMUM_ALLOWED) ? MAXIMUM_ALLOWED : granted,
                                                  ac_init, denied_access, token, 2 );
        granted &= ac_granted;
        if (!(desired_access & MAXIMUM_ALLOWED) && (granted & desired_access) != desired_access)
            granted = 0;
    }

    *granted_access = granted;
    *status = *granted_access ? STATUS_SUCCESS : STATUS_ACCESS_DENIED;
    return STATUS_SUCCESS;
}

const struct acl *token_get_default_dacl( struct token *token )
{
    return token->default_dacl;
}

const struct sid *token_get_owner( struct token *token )
{
    return token->owner;
}

const struct sid *token_get_primary_group( struct token *token )
{
    return token->primary_group;
}

unsigned int token_get_session_id( struct token *token )
{
    return token->session_id;
}

int check_object_access(struct token *token, struct object *obj, unsigned int *access)
{
    struct generic_map mapping;
    unsigned int status;
    int res;

    if (!token)
        token = current->token ? current->token : current->process->token;

    mapping.all = map_obj_access( obj, GENERIC_ALL );

    if (!obj->sd)
    {
        if (*access & MAXIMUM_ALLOWED) *access = mapping.all;
        return TRUE;
    }

    mapping.read  = map_obj_access( obj, GENERIC_READ );
    mapping.write = map_obj_access( obj, GENERIC_WRITE );
    mapping.exec  = map_obj_access( obj, GENERIC_EXECUTE );

    res = token_access_check( token, obj->sd, *access, NULL, NULL,
                              &mapping, access, &status ) == STATUS_SUCCESS &&
          status == STATUS_SUCCESS;

    if (!res) set_error( STATUS_ACCESS_DENIED );
    return res;
}


/* create a security token */
DECL_HANDLER(create_token)
{
    struct token *token;
    struct object_params params;
    struct sid *user;
    struct sid *owner;
    struct sid *primary_group;
    struct sid_attrs *groups;
    struct luid_attr *privs;
    struct acl *dacl = NULL;
    unsigned int i;
    data_size_t data_size, groups_size;
    struct acl *default_dacl = NULL;
    unsigned int *attrs;
    struct sid *sid;

    if (!get_req_object_attributes( &params )) return;
    if (params.root) release_object( params.root );  /* unused */

    user = (struct sid *)get_req_data_after_objattr( &params, &data_size );

    if (!user || !sid_valid_size( user, data_size ))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    data_size -= sid_len( user );

    owner = (struct sid *)((char *)user + sid_len( user ));
    if (!sid_valid_size( owner, data_size ))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    data_size -= sid_len( owner );

    primary_group = (struct sid *)((char *)owner + sid_len( owner ));
    if (!sid_valid_size( primary_group, data_size ))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    data_size -= sid_len( primary_group );

    groups_size = req->group_count * sizeof( attrs[0] );

    if (data_size < groups_size)
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    groups = mem_alloc( req->group_count * sizeof( groups[0] ) );
    if (!groups) return;

    attrs = (unsigned int *)((char *)primary_group + sid_len( primary_group ));
    sid = (struct sid *)&attrs[req->group_count];

    for (i = 0; i < req->group_count; i++)
    {
        groups[i].attrs = attrs[i];
        groups[i].sid = sid;

        if (!sid_valid_size( sid, data_size - groups_size ))
        {
            free( groups );
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }

        groups_size += sid_len( sid );
        sid = (struct sid *)((char *)sid + sid_len( sid ));
    }

    data_size -= groups_size;

    if (data_size < req->priv_count * sizeof( privs[0] ))
    {
        free( groups );
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    privs = (struct luid_attr *)((char *)attrs + groups_size);
    data_size -= req->priv_count * sizeof( privs[0] );

    if (data_size)
    {
        dacl = (struct acl *)((char *)privs + req->priv_count * sizeof(privs[0]));
        if (!acl_is_valid( dacl, data_size ))
        {
            free( groups );
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }
    }
    else
        dacl = default_dacl = create_default_dacl( owner );

    token = create_token( req->primary, default_session_id, user, owner, primary_group, groups,
                          req->group_count, privs, req->priv_count, dacl, NULL,
                          req->impersonation_level, TokenElevationTypeFull );
    if (token)
    {
        token->auth_id   = req->auth_id;
        token->origin_id = req->auth_id;
        token->source_id = req->source_id;
        memcpy( token->source_name, &req->source_name_lo, 4 );
        memcpy( token->source_name + 4, &req->source_name_hi, 4 );
        token->expire    = req->expire;
        reply->token = alloc_handle( current->process, token, req->access, params.attr );
        release_object( token );
    }
    free( default_dacl );
    free( groups );
}


/* open a security token */
DECL_HANDLER(open_token)
{
    unsigned int attr = req->attributes & 0x00001DF2;

    if (req->flags & OPEN_TOKEN_THREAD)
    {
        struct thread *thread = get_thread_from_handle( req->handle, THREAD_QUERY_LIMITED_INFORMATION );
        if (thread)
        {
            if (thread->token)
            {
                if (!thread->token->primary && thread->token->impersonation_level <= SecurityAnonymous)
                    set_error( STATUS_CANT_OPEN_ANONYMOUS );
                else
                {
                    struct token *check_tok = (req->flags & OPEN_TOKEN_AS_SELF)
                        ? current->process->token
                        : (current->token ? current->token : current->process->token);
                    unsigned int access = map_obj_access( &thread->token->obj, req->access );
                    if (check_object_access( check_tok, &thread->token->obj, &access ))
                        reply->token = alloc_handle_no_access_check( current->process, thread->token,
                                                                     access, attr );
                }
            }
            else
                set_error( STATUS_NO_TOKEN );
            release_object( thread );
        }
    }
    else
    {
        struct process *process = get_process_from_handle( req->handle, PROCESS_QUERY_LIMITED_INFORMATION );
        if (process)
        {
            if (process->token)
                reply->token = alloc_handle( current->process, process->token, req->access, attr );
            else
                set_error( STATUS_NO_TOKEN );
            release_object( process );
        }
    }
}

/* adjust the privileges held by a token (two-pass atomic) */
DECL_HANDLER(adjust_token_privileges)
{
    struct token *token;
    unsigned int access = TOKEN_ADJUST_PRIVILEGES;

    if (req->get_modified_state) access |= TOKEN_QUERY;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 access, &token_ops )))
    {
        const struct luid_attr *privs = get_req_data();
        struct luid_attr *modified_privs = NULL;
        unsigned int priv_count = get_req_data_size() / sizeof(*privs);
        unsigned int modified_priv_count = 0;
        int not_all_assigned = 0, any_change = 0;
        struct privilege *privilege;
        unsigned int i;

        /* Pass 1: Dry-run sizing with ZERO mutations */
        LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
        {
            privilege->sim_enabled = privilege->enabled;
            privilege->sim_removed = 0;
        }

        if (req->disable_all)
        {
            LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
            {
                if (privilege->sim_enabled)
                {
                    privilege->sim_enabled = 0;
                    modified_priv_count++;
                    any_change = 1;
                }
            }
        }
        else
        {
            for (i = 0; i < priv_count; i++)
            {
                privilege = token_find_privilege( token, privs[i].luid, FALSE );
                if (!privilege || privilege->sim_removed)
                {
                    not_all_assigned = 1;
                    continue;
                }
                if (privs[i].attrs & SE_PRIVILEGE_REMOVED)
                {
                    privilege->sim_removed = 1;
                    any_change = 1;
                }
                else
                {
                    unsigned want = !!(privs[i].attrs & SE_PRIVILEGE_ENABLED);
                    if (want != privilege->sim_enabled)
                    {
                        privilege->sim_enabled = want;
                        modified_priv_count++;
                        any_change = 1;
                    }
                }
            }
        }

        reply->len = modified_priv_count * sizeof(struct luid_attr);
        if (req->get_modified_state &&
            (req->prev_len < sizeof(unsigned int) + reply->len || reply->len > get_reply_max_size()))
        {
            set_error( STATUS_BUFFER_TOO_SMALL );
            release_object( token );
            return;
        }

        /* Pass 2: Commit mutations and populate PreviousState */
        if (req->get_modified_state && modified_priv_count)
            modified_privs = set_reply_data_size( reply->len );

        if (req->disable_all)
        {
            LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
            {
                if (privilege->enabled)
                {
                    if (modified_privs)
                        *modified_privs++ = luid_and_attr_from_privilege( privilege );
                    privilege->enabled = 0;
                }
            }
            token->enabled_priv_mask = 0;
        }
        else
        {
            for (i = 0; i < priv_count; i++)
            {
                privilege = token_find_privilege( token, privs[i].luid, FALSE );
                if (!privilege) continue;
                if (privs[i].attrs & SE_PRIVILEGE_REMOVED)
                {
                    privilege_remove( token, privilege );
                }
                else
                {
                    unsigned want = !!(privs[i].attrs & SE_PRIVILEGE_ENABLED);
                    if (want != privilege->enabled)
                    {
                        if (modified_privs)
                            *modified_privs++ = luid_and_attr_from_privilege( privilege );
                        privilege->enabled = want;
                        if (token->priv_mask_valid &&
                            privilege->luid.high_part == 0 && privilege->luid.low_part < 64)
                        {
                            ULONGLONG bit = (ULONGLONG)1 << privilege->luid.low_part;
                            if (want) token->enabled_priv_mask |= bit;
                            else token->enabled_priv_mask &= ~bit;
                        }
                    }
                }
            }
        }

        if (any_change) allocate_luid( &token->modified_id );
        if (not_all_assigned) set_error( STATUS_NOT_ALL_ASSIGNED );

        release_object( token );
    }
}

/* retrieves the list of privileges that may be held be the token */
DECL_HANDLER(get_token_privileges)
{
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 TOKEN_QUERY,
                                                 &token_ops )))
    {
        int priv_count = 0;
        struct luid_attr *privs;
        struct privilege *privilege;

        LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
            priv_count++;

        reply->len = priv_count * sizeof(*privs);
        if (reply->len <= get_reply_max_size())
        {
            privs = set_reply_data_size( priv_count * sizeof(*privs) );
            if (privs)
                LIST_FOR_EACH_ENTRY( privilege, &token->privileges, struct privilege, entry )
                    *privs++ = luid_and_attr_from_privilege( privilege );
        }
        else
            set_error(STATUS_BUFFER_TOO_SMALL);

        release_object( token );
    }
}

/* creates a duplicate of the token */
DECL_HANDLER(duplicate_token)
{
    struct token *src_token;
    struct object_params params;

    if (!get_req_object_attributes( &params )) return;

    if ((src_token = (struct token *)get_handle_obj( current->process, req->handle,
                                                     TOKEN_DUPLICATE,
                                                     &token_ops )))
    {
        if (req->primary != 0 && req->primary != 1)
        {
            set_error( STATUS_INVALID_PARAMETER );
            release_object( src_token );
            if (params.root) release_object( params.root );
            return;
        }
        {
            struct token *token = token_duplicate_ex( src_token, req->primary, req->impersonation_level,
                                                      req->effective_only, params.sd, NULL, 0, NULL, 0 );
            if (token)
            {
                unsigned int access = req->access ? req->access : get_handle_access( current->process, req->handle );
                reply->new_handle = alloc_handle_no_access_check( current->process, token, access, params.attr );
                release_object( token );
            }
        }
        release_object( src_token );
    }
    if (params.root) release_object( params.root );
}

/* creates a restricted version of a token */
DECL_HANDLER(filter_token)
{
    struct token *src_token;

    if (req->flags & ~(DISABLE_MAX_PRIVILEGE | SANDBOX_INERT | LUA_TOKEN | WRITE_RESTRICTED))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    if ((src_token = (struct token *)get_handle_obj( current->process, req->handle, TOKEN_DUPLICATE, &token_ops )))
    {
        const char *data = get_req_data();
        data_size_t total_size = get_req_data_size();
        const struct luid_attr *filter_privileges = (const struct luid_attr *)data;
        unsigned int priv_count, disable_count, restrict_count, i;
        data_size_t priv_bytes, disable_bytes, restrict_bytes;
        const struct sid *disable_sids, *restrict_sids, *sid;
        struct token *token;

        priv_bytes = min( req->privileges_size, total_size );
        priv_count = priv_bytes / sizeof(struct luid_attr);
        disable_bytes = min( req->disable_sids_size, total_size - priv_bytes );
        disable_sids = (const struct sid *)(data + priv_bytes);
        disable_count = get_sid_count( disable_sids, disable_bytes );
        restrict_bytes = total_size - priv_bytes - disable_bytes;
        restrict_sids = (const struct sid *)(data + priv_bytes + disable_bytes);
        restrict_count = get_sid_count( restrict_sids, restrict_bytes );

        if ((req->flags & WRITE_RESTRICTED) && !restrict_count)
        {
            set_error( STATUS_INVALID_PARAMETER );
            release_object( src_token );
            return;
        }

        token = token_duplicate_ex( src_token, src_token->primary, src_token->impersonation_level, 0, NULL,
                                    filter_privileges, priv_count, disable_sids, disable_count );
        if (token)
        {
            if (req->flags & DISABLE_MAX_PRIVILEGE)
            {
                struct list *cursor, *next;
                LIST_FOR_EACH_SAFE( cursor, next, &token->privileges )
                {
                    struct privilege *priv = LIST_ENTRY( cursor, struct privilege, entry );
                    if (!is_equal_luid( priv->luid, SeChangeNotifyPrivilege ))
                        privilege_remove( token, priv );
                }
            }
            if (req->flags & SANDBOX_INERT)
                token->sandbox_inert = 1;
            if (req->flags & LUA_TOKEN)
            {
                struct group *grp;
                struct list *cursor, *next;
                LIST_FOR_EACH_ENTRY( grp, &token->groups, struct group, entry )
                {
                    if (equal_sid( &grp->sid, &builtin_admins_sid ))
                    {
                        grp->attrs &= ~(SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT);
                        grp->attrs |= SE_GROUP_USE_FOR_DENY_ONLY;
                    }
                }
                LIST_FOR_EACH_SAFE( cursor, next, &token->privileges )
                {
                    struct privilege *priv = LIST_ENTRY( cursor, struct privilege, entry );
                    if (!is_equal_luid( priv->luid, SeChangeNotifyPrivilege ) &&
                        !is_equal_luid( priv->luid, SeShutdownPrivilege ) &&
                        !is_equal_luid( priv->luid, SeUndockPrivilege ))
                        privilege_remove( token, priv );
                }
                token_assign_label( token, &medium_label_sid );
                token->elevation = TokenElevationTypeLimited;
            }
            if (req->flags & WRITE_RESTRICTED)
                token->write_restricted = 1;
            if (restrict_count)
            {
                if (src_token->is_restricted)
                {
                    struct list intersected = LIST_INIT( intersected );
                    for (i = 0, sid = restrict_sids; i < restrict_count; i++)
                    {
                        if (token_restricted_sid_present( token, sid ))
                        {
                            if (!add_group_entry( &intersected, sid,
                                                  SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_MANDATORY ))
                            {
                                free_group_list( &intersected );
                                release_object( token );
                                release_object( src_token );
                                return;
                            }
                        }
                        sid = (const struct sid *)((const char *)sid + sid_len( sid ));
                    }
                    free_group_list( &token->restricted_sids );
                    list_move_tail( &token->restricted_sids, &intersected );
                }
                else
                {
                    free_group_list( &token->restricted_sids );
                    for (i = 0, sid = restrict_sids; i < restrict_count; i++)
                    {
                        if (!add_group_entry( &token->restricted_sids, sid,
                                              SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_MANDATORY ))
                        {
                            release_object( token );
                            release_object( src_token );
                            return;
                        }
                        sid = (const struct sid *)((const char *)sid + sid_len( sid ));
                    }
                }
                token->is_restricted = 1;
            }
            if (priv_count || disable_count || restrict_count || req->flags)
            {
                token->has_restrictions = 1;
                allocate_luid( &token->modified_id );
            }

            {
                unsigned int access = get_handle_access( current->process, req->handle );
                reply->new_handle = alloc_handle_no_access_check( current->process, token, access, 0 );
            }
            release_object( token );
        }
        release_object( src_token );
    }
}

/* checks the specified privileges are held by the token */
DECL_HANDLER(check_token_privileges)
{
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 TOKEN_QUERY,
                                                 &token_ops )))
    {
        unsigned int count = get_req_data_size() / sizeof(struct luid_attr);

        if (!token->primary && token->impersonation_level <= SecurityAnonymous)
            set_error( STATUS_BAD_IMPERSONATION_LEVEL );
        else if (get_reply_max_size() >= count * sizeof(struct luid_attr))
        {
            struct luid_attr *usedprivs = set_reply_data_size( count * sizeof(*usedprivs) );
            reply->has_privileges = token_check_privileges( token, req->all_required, get_req_data(), count, usedprivs );
        }
        else
            set_error( STATUS_BUFFER_OVERFLOW );
        release_object( token );
    }
}

/* checks that a user represented by a token is allowed to access an object
 * represented by a security descriptor */
DECL_HANDLER(access_check)
{
    data_size_t sd_size = get_req_data_size();
    const struct security_descriptor *sd = get_req_data();
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 TOKEN_QUERY,
                                                 &token_ops )))
    {
        unsigned int status;
        struct luid_attr priv;
        unsigned int priv_count = 1;

        memset(&priv, 0, sizeof(priv));

        /* only impersonation tokens may be used with this function */
        if (token->primary)
        {
            set_error( STATUS_NO_IMPERSONATION_TOKEN );
            release_object( token );
            return;
        }
        /* anonymous impersonation tokens can't be used */
        if (token->impersonation_level <= SecurityAnonymous)
        {
            set_error( STATUS_BAD_IMPERSONATION_LEVEL );
            release_object( token );
            return;
        }
        if (!sd_is_valid( sd, sd_size ))
        {
            set_error( STATUS_INVALID_SECURITY_DESCR );
            release_object( token );
            return;
        }

        status = token_access_check( token, sd, req->desired_access, &priv, &priv_count, &req->mapping,
                                     &reply->access_granted, &reply->access_status );

        reply->privileges_len = priv_count*sizeof(struct luid_attr);

        if ((priv_count > 0) && (reply->privileges_len <= get_reply_max_size()))
        {
            struct luid_attr *privs = set_reply_data_size( priv_count * sizeof(*privs) );
            if (privs) memcpy( privs, &priv, sizeof(priv) );
        }

        set_error( status );
        release_object( token );
    }
}

/* retrieves an SID from the token */
DECL_HANDLER(get_token_sid)
{
    struct token *token;

    reply->sid_len = 0;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle, TOKEN_QUERY, &token_ops )))
    {
        const struct sid *sid = NULL;

        switch (req->which_sid)
        {
        case TokenUser:
            assert(token->user);
            sid = token->user;
            break;
        case TokenPrimaryGroup:
            sid = token->primary_group;
            break;
        case TokenOwner:
            sid = token->owner;
            break;
        case TokenIntegrityLevel:
            sid = token->integrity_level ? token->integrity_level : &high_label_sid;
            break;
        case TokenAppContainerSid:
            sid = token->appcontainer_sid;
            break;
        case TokenProcessTrustLevel:
            sid = token->trust_level_sid;
            break;
        default:
            set_error( STATUS_INVALID_PARAMETER );
            break;
        }

        if (sid)
        {
            reply->sid_len = sid_len( sid );
            if (reply->sid_len <= get_reply_max_size()) set_reply_data( sid, reply->sid_len );
            else set_error( STATUS_BUFFER_TOO_SMALL );
        }
        release_object( token );
    }
}

/* retrieves the groups, restricted SIDs, or capabilities of the token */
DECL_HANDLER(get_token_groups)
{
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle, TOKEN_QUERY, &token_ops )))
    {
        unsigned int group_count = 0;
        const struct group *group;
        const struct list *head;

        if (req->which == 1) head = &token->restricted_sids;
        else if (req->which == 2) head = &token->capabilities;
        else head = &token->groups;

        LIST_FOR_EACH_ENTRY( group, head, const struct group, entry )
        {
            if (req->attr_mask && !(group->attrs & req->attr_mask)) continue;
            group_count++;
            reply->sid_len += sid_len( &group->sid );
        }

        if (req->attr_mask == SE_GROUP_LOGON_ID && !group_count)
        {
            set_error( STATUS_NOT_FOUND );
            release_object( token );
            return;
        }

        reply->attr_len = sizeof(unsigned int) * group_count;

        if (reply->attr_len + reply->sid_len <= get_reply_max_size())
        {
            unsigned int *attr_ptr = set_reply_data_size( reply->attr_len + reply->sid_len );
            struct sid *sid = (struct sid *)(attr_ptr + group_count);

            if (attr_ptr)
            {
                LIST_FOR_EACH_ENTRY( group, head, const struct group, entry )
                {
                    if (req->attr_mask && !(group->attrs & req->attr_mask)) continue;
                    sid = copy_sid( sid, &group->sid );
                    *attr_ptr++ = group->attrs;
                }
            }
        }
        else set_error( STATUS_BUFFER_TOO_SMALL );

        release_object( token );
    }
}

DECL_HANDLER(get_token_info)
{
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle, TOKEN_QUERY, &token_ops )))
    {
        reply->token_id = token->token_id;
        reply->modified_id = token->modified_id;
        reply->auth_id = token->auth_id;
        reply->session_id = token->session_id;
        reply->primary = token->primary;
        reply->impersonation_level = token->impersonation_level;
        reply->elevation_type = token->elevation;
        /* Tokens with TokenElevationTypeDefault are considered elevated for the
           purposes of GetTokenInformation(TokenElevation) if they belong to the
           admins group. */
        if (token->elevation == TokenElevationTypeDefault)
            reply->is_elevated = token_sid_present( token, &builtin_admins_sid, FALSE );
        else
            reply->is_elevated = token->elevation == TokenElevationTypeFull;
        reply->group_count = list_count( &token->groups );
        reply->privilege_count = list_count( &token->privileges );
        reply->flags = token_get_flags( token );
        release_object( token );
    }
}

DECL_HANDLER(get_token_ext_info)
{
    struct token *token;
    unsigned int access = req->access ? req->access : TOKEN_QUERY;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle, access, &token_ops )))
    {
        reply->origin_id = token->origin_id;
        reply->source_id = token->source_id;
        reply->expire = token->expire;
        memcpy( &reply->source_name_lo, token->source_name, 4 );
        memcpy( &reply->source_name_hi, token->source_name + 4, 4 );
        reply->mandatory_policy = token->mandatory_policy;
        reply->appcontainer_number = token->appcontainer_number;
        reply->flags = token_get_flags( token );
        release_object( token );
    }
}

DECL_HANDLER(get_token_audit_policy)
{
    struct token *token;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle, TOKEN_QUERY, &token_ops )))
    {
        if (!caller_has_privilege( SeSecurityPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            release_object( token );
            return;
        }
        if (get_reply_max_size() >= sizeof(token->audit_policy))
            set_reply_data( token->audit_policy, sizeof(token->audit_policy) );
        else
            set_error( STATUS_BUFFER_TOO_SMALL );
        release_object( token );
    }
}

DECL_HANDLER(set_token_info)
{
    struct token *token;
    unsigned int access = TOKEN_ADJUST_DEFAULT;
    const void *data = get_req_data();
    data_size_t data_size = get_req_data_size();

    if (req->info_class == TokenSessionId)
        access |= TOKEN_ADJUST_SESSIONID;
    else if (req->info_class == TokenLinkedToken)
        access |= TOKEN_QUERY;

    if (!(token = (struct token *)get_handle_obj( current->process, req->handle, access, &token_ops )))
        return;

    if ((req->info_class == TokenLinkedToken && req->val == 0xdead0001) ||
        (req->info_class != TokenLinkedToken && req->linked_handle == 0xdead0001))
    {
        set_error( STATUS_INFO_LENGTH_MISMATCH );
        release_object( token );
        return;
    }

    switch (req->info_class)
    {
    case TokenOwner:
    {
        const struct sid *sid = data;
        struct group *group;
        int allowed = 0;

        if (!sid || !sid_valid_size( sid, data_size ))
        {
            set_error( STATUS_INVALID_OWNER );
            break;
        }
        if (equal_sid( token->user, sid )) allowed = 1;
        else
        {
            LIST_FOR_EACH_ENTRY( group, &token->groups, struct group, entry )
            {
                if ((group->attrs & SE_GROUP_OWNER) && equal_sid( &group->sid, sid ))
                {
                    allowed = 1;
                    break;
                }
            }
        }
        if (!allowed)
        {
            set_error( STATUS_INVALID_OWNER );
            break;
        }
        {
            struct sid *copy = memdup( sid, sid_len( sid ) );
            if (copy)
            {
                free( token->owner );
                token->owner = copy;
                allocate_luid( &token->modified_id );
            }
        }
        break;
    }
    case TokenPrimaryGroup:
    {
        const struct sid *sid = data;
        struct sid *copy;

        if (!sid || !sid_valid_size( sid, data_size ))
        {
            set_error( STATUS_INVALID_PRIMARY_GROUP );
            break;
        }
        copy = memdup( sid, sid_len( sid ) );
        if (copy)
        {
            free( token->primary_group );
            token->primary_group = copy;
            allocate_luid( &token->modified_id );
        }
        break;
    }
    case TokenSessionId:
        if (!caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->session_id = req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenSessionReference:
        if (!caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        break;
    case TokenAuditPolicy:
        if (!caller_has_privilege( SeSecurityPrivilege ) || !caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        if (data_size >= sizeof(token->audit_policy))
            memcpy( token->audit_policy, data, sizeof(token->audit_policy) );
        else if (data_size)
            memcpy( token->audit_policy, data, data_size );
        allocate_luid( &token->modified_id );
        break;
    case TokenOrigin:
        if (!caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->origin_id = req->luid_val;
        allocate_luid( &token->modified_id );
        break;
    case TokenLinkedToken:
    {
        struct token *linked;
        if (!caller_has_privilege( SeCreateTokenPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        if (token->linked_token)
        {
            set_error( STATUS_TOKEN_ALREADY_IN_USE );
            break;
        }
        if ((linked = (struct token *)get_handle_obj( current->process, req->linked_handle,
                                                      TOKEN_QUERY, &token_ops )))
        {
            struct token *walk;
            int cycle = 0;
            for (walk = linked; walk; walk = walk->linked_token)
            {
                if (walk == token) { cycle = 1; break; }
            }
            if (cycle)
            {
                set_error( STATUS_INVALID_PARAMETER );
                release_object( linked );
            }
            else
            {
                token->linked_token = linked; /* keep ref */
                allocate_luid( &token->modified_id );
            }
        }
        break;
    }
    case TokenVirtualizationAllowed:
        if (req->val && !caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->virtualization_allowed = !!req->val;
        if (!token->virtualization_allowed) token->virtualization_enabled = 0;
        allocate_luid( &token->modified_id );
        break;
    case TokenVirtualizationEnabled:
        if (req->val && !token->virtualization_allowed && !caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->virtualization_enabled = !!req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenIntegrityLevel:
    {
        const struct sid *sid = data;
        unsigned int cur_rid = (token->integrity_level && token->integrity_level->sub_count >= 1)
                               ? token->integrity_level->sub_auth[0] : SECURITY_MANDATORY_HIGH_RID;
        if (!is_valid_integrity_sid( sid, data_size ))
        {
            set_error( STATUS_INVALID_LABEL );
            break;
        }
        if (sid->sub_auth[0] > cur_rid && !caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token_assign_label( token, sid );
        allocate_luid( &token->modified_id );
        break;
    }
    case TokenUIAccess:
        if (req->val && !caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->ui_access = !!req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenMandatoryPolicy:
        if (req->val & ~TOKEN_MANDATORY_POLICY_VALID_MASK)
        {
            set_error( STATUS_INVALID_PARAMETER );
            break;
        }
        token->mandatory_policy = req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenPrivateNameSpace:
        if (!token->is_appcontainer)
        {
            set_error( STATUS_NOT_APPCONTAINER );
            break;
        }
        if (!caller_has_privilege( SeTcbPrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            break;
        }
        token->private_namespace = !!req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenChildProcessFlags:
        token->child_process_flags = req->val;
        allocate_luid( &token->modified_id );
        break;
    case TokenIsAppContainer:
    case TokenSecurityAttributes:
    case 52:
    case 58:
        if (!caller_has_privilege( SeTcbPrivilege ))
            set_error( STATUS_PRIVILEGE_NOT_HELD );
        break;
    default:
        set_error( STATUS_INVALID_INFO_CLASS );
        break;
    }

    release_object( token );
}

DECL_HANDLER(create_lowbox_token)
{
    static const SID_IDENTIFIER_AUTHORITY app_pkg_auth = { SECURITY_APP_PACKAGE_AUTHORITY };
    struct token *src_token, *token;
    struct object_params params;
    data_size_t data_size;
    const struct sid *pkg_sid, *cap_sid;
    const unsigned int *cap_attrs;
    unsigned int i, access;
    struct list *cursor, *next;

    if (!get_req_object_attributes( &params )) return;
    if (params.root) release_object( params.root );

    if (!(src_token = (struct token *)get_handle_obj( current->process, req->token,
                                                      TOKEN_DUPLICATE, &token_ops )))
        return;

    if (!src_token->primary && src_token->impersonation_level < SecurityImpersonation)
    {
        set_error( STATUS_BAD_IMPERSONATION_LEVEL );
        release_object( src_token );
        return;
    }

    pkg_sid = (const struct sid *)get_req_data_after_objattr( &params, &data_size );
    if (!pkg_sid || !sid_valid_size( pkg_sid, data_size ) ||
        pkg_sid->revision != SID_REVISION ||
        memcmp( &pkg_sid->id_auth, &app_pkg_auth, sizeof(app_pkg_auth) ) ||
        pkg_sid->sub_count < 1 || pkg_sid->sub_auth[0] != SECURITY_APP_PACKAGE_BASE_RID)
    {
        set_error( STATUS_INVALID_PARAMETER );
        release_object( src_token );
        return;
    }
    if (pkg_sid->sub_count != 8 && pkg_sid->sub_count != 12)
    {
        set_error( STATUS_INVALID_PACKAGE_SID_LENGTH );
        release_object( src_token );
        return;
    }
    if (src_token->is_appcontainer)
    {
        if (!src_token->appcontainer_sid || src_token->appcontainer_sid->sub_count != 8 ||
            pkg_sid->sub_count != 12 ||
            memcmp( src_token->appcontainer_sid->sub_auth, pkg_sid->sub_auth, 8 * sizeof(unsigned int) ))
        {
            set_error( STATUS_INVALID_PARAMETER_MIX );
            release_object( src_token );
            return;
        }
    }

    data_size -= sid_len( pkg_sid );
    if (req->capability_count > 0x10000 ||
        data_size < (data_size_t)req->capability_count * sizeof(unsigned int))
    {
        set_error( STATUS_INVALID_PARAMETER );
        release_object( src_token );
        return;
    }
    cap_attrs = (const unsigned int *)((const char *)pkg_sid + sid_len( pkg_sid ));
    cap_sid = (const struct sid *)&cap_attrs[req->capability_count];
    data_size -= (data_size_t)req->capability_count * sizeof(unsigned int);

    {
        const struct sid *scan = cap_sid;
        data_size_t rem = data_size;
        for (i = 0; i < req->capability_count; i++)
        {
            if (!sid_valid_size( scan, rem ) || scan->revision != SID_REVISION ||
                memcmp( &scan->id_auth, &app_pkg_auth, sizeof(app_pkg_auth) ) ||
                scan->sub_count < 2 || scan->sub_auth[0] != 3 ||
                (cap_attrs[i] & ~SE_GROUP_ENABLED))
            {
                set_error( STATUS_INVALID_PARAMETER );
                release_object( src_token );
                return;
            }
            if (src_token->is_appcontainer)
            {
                struct group *pgrp;
                int has_cap = 0;
                LIST_FOR_EACH_ENTRY( pgrp, &src_token->capabilities, struct group, entry )
                {
                    if ((pgrp->attrs & SE_GROUP_ENABLED) && equal_sid( &pgrp->sid, scan ))
                    {
                        has_cap = 1;
                        break;
                    }
                }
                if (!has_cap)
                {
                    set_error( STATUS_ACCESS_DENIED );
                    release_object( src_token );
                    return;
                }
            }
            rem -= sid_len( scan );
            scan = (const struct sid *)((const char *)scan + sid_len( scan ));
        }
    }

    token = token_duplicate_ex( src_token, src_token->primary, src_token->impersonation_level,
                                0, params.sd, NULL, 0, NULL, 0 );
    if (!token)
    {
        release_object( src_token );
        return;
    }

    token->is_appcontainer = 1;
    token->appcontainer_number = next_appcontainer_number++;
    free( token->appcontainer_sid );
    token->appcontainer_sid = memdup( pkg_sid, sid_len( pkg_sid ) );
    if (!token->appcontainer_sid)
    {
        release_object( token );
        release_object( src_token );
        return;
    }

    free_group_list( &token->capabilities );
    for (i = 0; i < req->capability_count; i++)
    {
        if (!add_group_entry( &token->capabilities, cap_sid, cap_attrs[i] | SE_GROUP_ENABLED ))
        {
            release_object( token );
            release_object( src_token );
            return;
        }
        cap_sid = (const struct sid *)((const char *)cap_sid + sid_len( cap_sid ));
    }

    /* Strip privileges except SeChangeNotifyPrivilege */
    LIST_FOR_EACH_SAFE( cursor, next, &token->privileges )
    {
        struct privilege *priv = LIST_ENTRY( cursor, struct privilege, entry );
        if (!is_equal_luid( priv->luid, SeChangeNotifyPrivilege ))
            privilege_remove( token, priv );
    }

    /* Add ALL APPLICATION PACKAGES group if not already present */
    if (!token_sid_present( token, &all_app_packages_sid, FALSE ))
        add_group_entry( &token->groups, &all_app_packages_sid,
                         SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_MANDATORY );

    /* Lower integrity level to Low */
    token_assign_label( token, &low_label_sid );
    token->elevation = TokenElevationTypeLimited;
    allocate_luid( &token->modified_id );

    access = req->access ? req->access : get_handle_access( current->process, req->token );
    reply->new_handle = alloc_handle_no_access_check( current->process, token, access, params.attr );
    release_object( token );
    release_object( src_token );
}

static int group_list_subset( const struct list *a, const struct list *b, int active_only )
{
    const struct group *ga, *gb;

    LIST_FOR_EACH_ENTRY( ga, a, const struct group, entry )
    {
        int found = 0;
        if (active_only && !(ga->attrs & (SE_GROUP_ENABLED | SE_GROUP_USE_FOR_DENY_ONLY))) continue;
        LIST_FOR_EACH_ENTRY( gb, b, const struct group, entry )
        {
            if (active_only && !(gb->attrs & (SE_GROUP_ENABLED | SE_GROUP_USE_FOR_DENY_ONLY))) continue;
            if (equal_sid( &ga->sid, &gb->sid ) &&
                (!active_only ||
                 ((ga->attrs & (SE_GROUP_ENABLED | SE_GROUP_USE_FOR_DENY_ONLY)) ==
                  (gb->attrs & (SE_GROUP_ENABLED | SE_GROUP_USE_FOR_DENY_ONLY)))))
            {
                found = 1;
                break;
            }
        }
        if (!found) return 0;
    }
    return 1;
}

static int compare_group_lists( const struct list *a, const struct list *b, int active_only )
{
    return group_list_subset( a, b, active_only ) && group_list_subset( b, a, active_only );
}

static int priv_list_subset( const struct list *a, const struct list *b )
{
    const struct privilege *pa, *pb;

    LIST_FOR_EACH_ENTRY( pa, a, const struct privilege, entry )
    {
        int found = 0;
        if (!pa->enabled) continue;
        LIST_FOR_EACH_ENTRY( pb, b, const struct privilege, entry )
        {
            if (pb->enabled && is_equal_luid( pa->luid, pb->luid ))
            {
                found = 1;
                break;
            }
        }
        if (!found) return 0;
    }
    return 1;
}

static int compare_privileges( const struct list *a, const struct list *b )
{
    return priv_list_subset( a, b ) && priv_list_subset( b, a );
}

static int equal_opt_sid( const struct sid *a, const struct sid *b )
{
    if (!a && !b) return 1;
    if (!a || !b) return 0;
    return equal_sid( a, b );
}

DECL_HANDLER(compare_tokens)
{
    struct token *first, *second;

    if (!(first = (struct token *)get_handle_obj( current->process, req->first, TOKEN_QUERY, &token_ops )))
        return;
    if (!(second = (struct token *)get_handle_obj( current->process, req->second, TOKEN_QUERY, &token_ops )))
    {
        release_object( first );
        return;
    }

    if (first == second)
    {
        reply->equal = 1;
    }
    else
    {
        reply->equal =
            equal_sid( first->user, second->user ) &&
            (first->is_restricted == second->is_restricted) &&
            (first->write_restricted == second->write_restricted) &&
            (first->sandbox_inert == second->sandbox_inert) &&
            (first->is_appcontainer == second->is_appcontainer) &&
            equal_opt_sid( first->integrity_level, second->integrity_level ) &&
            equal_opt_sid( first->appcontainer_sid, second->appcontainer_sid ) &&
            equal_opt_sid( first->trust_level_sid, second->trust_level_sid ) &&
            (!first->priv_mask_valid || !second->priv_mask_valid ||
             first->enabled_priv_mask == second->enabled_priv_mask) &&
            compare_group_lists( &first->groups, &second->groups, 1 ) &&
            compare_group_lists( &first->restricted_sids, &second->restricted_sids, 0 ) &&
            compare_group_lists( &first->capabilities, &second->capabilities, 1 ) &&
            compare_privileges( &first->privileges, &second->privileges );
    }

    release_object( second );
    release_object( first );
}

DECL_HANDLER(get_token_default_dacl)
{
    struct token *token;

    if (!(token = (struct token *)get_handle_obj( current->process, req->handle,
                                                  TOKEN_QUERY, &token_ops )))
        return;

    if (token->default_dacl)
    {
        reply->acl_len = token->default_dacl->size;
        if (reply->acl_len <= get_reply_max_size())
        {
            struct acl *acl_reply = set_reply_data_size( reply->acl_len );
            if (acl_reply) memcpy( acl_reply, token->default_dacl, reply->acl_len );
        }
        else set_error( STATUS_BUFFER_TOO_SMALL );
    }
    release_object( token );
}

DECL_HANDLER(set_token_default_dacl)
{
    struct token *token;
    const struct acl *acl = get_req_data();
    unsigned int acl_size = get_req_data_size();

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 TOKEN_ADJUST_DEFAULT,
                                                 &token_ops )))
    {
        struct acl *new_dacl = NULL;

        if (acl_size && !acl_is_valid( acl, acl_size ))
        {
            set_error( STATUS_INVALID_ACL );
            release_object( token );
            return;
        }
        if (acl_size && !(new_dacl = memdup( acl, acl_size )))
        {
            release_object( token );
            return;
        }
        free( token->default_dacl );
        token->default_dacl = new_dacl;
        allocate_luid( &token->modified_id );
        release_object( token );
    }
}

DECL_HANDLER(create_linked_token)
{
    struct token *token, *linked;
    int elevation;

    if ((token = (struct token *)get_handle_obj( current->process, req->handle,
                                                 TOKEN_QUERY, &token_ops )))
    {
        if (token->linked_token)
        {
            if (caller_has_privilege( SeTcbPrivilege ))
                linked = token_duplicate_ex( token->linked_token, token->linked_token->primary,
                                             token->linked_token->impersonation_level, 0, NULL, NULL, 0, NULL, 0 );
            else
                linked = token_duplicate_ex( token->linked_token, FALSE,
                                             SecurityIdentification, 0, NULL, NULL, 0, NULL, 0 );
            if (linked)
            {
                reply->linked = alloc_handle( current->process, linked, TOKEN_ALL_ACCESS, 0 );
                release_object( linked );
            }
            release_object( token );
            return;
        }
        if (token->is_appcontainer || token->has_restrictions)
        {
            set_error( STATUS_NO_SUCH_LOGON_SESSION );
            release_object( token );
            return;
        }
        switch (token->elevation)
        {
        case TokenElevationTypeFull:
            elevation = TokenElevationTypeLimited;
            break;
        case TokenElevationTypeLimited:
            elevation = TokenElevationTypeFull;
            break;
        default:
            set_error( STATUS_NO_SUCH_LOGON_SESSION );
            release_object( token );
            return;
        }
        if ((linked = token_create_admin( FALSE, SecurityImpersonation, elevation, token->session_id )))
        {
            reply->linked = alloc_handle( current->process, linked, TOKEN_ALL_ACCESS, 0 );
            release_object( linked );
        }
        release_object( token );
    }
}
