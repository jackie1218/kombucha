/*
 * Internal definitions for AUTHZ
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

#ifndef __AUTHZ_PRIVATE_H__
#define __AUTHZ_PRIVATE_H__

#include <stdarg.h>
#include <stdlib.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnt.h"
#include "winternl.h"
#include "authz.h"

#ifndef SYSTEM_AUDIT_OBJECT_ACE_TYPE
#define SYSTEM_AUDIT_OBJECT_ACE_TYPE ACCESS_AUDIT_OBJECT_ACE_TYPE
#endif

DECLARE_HANDLE(AUTHZ_AUDIT_QUEUE_HANDLE);
typedef AUTHZ_AUDIT_QUEUE_HANDLE *PAUTHZ_AUDIT_QUEUE_HANDLE;

struct authz_rm
{
    DWORD flags;
    PFN_AUTHZ_DYNAMIC_ACCESS_CHECK access_checker;
    PFN_AUTHZ_COMPUTE_DYNAMIC_GROUPS compute_dyn_groups;
    PFN_AUTHZ_FREE_DYNAMIC_GROUPS free_dyn_groups;
    PFN_AUTHZ_GET_CENTRAL_ACCESS_POLICY get_cap;
    PFN_AUTHZ_FREE_CENTRAL_ACCESS_POLICY free_cap;
    WCHAR *name;
};

struct authz_attr_list
{
    AUTHZ_SECURITY_ATTRIBUTE_V1 *attrs;
    DWORD count;
    DWORD capacity;
};

struct authz_sid_list
{
    SID_AND_ATTRIBUTES *sids;
    DWORD count;
    DWORD capacity;
};

struct authz_client_context
{
    DWORD flags;
    struct authz_rm *rm;
    PSID user_sid;
    struct authz_sid_list groups;
    struct authz_sid_list restricted_sids;
    struct authz_sid_list device_sids;
    PSID app_container_sid;
    struct authz_sid_list capabilities;
    struct authz_attr_list security_attrs;
    struct authz_attr_list user_claims;
    struct authz_attr_list device_claims;
    LARGE_INTEGER expiration_time;
    LUID id;
    LUID auth_id;
};

struct authz_access_check_results
{
    struct authz_client_context *ctx;
    PSECURITY_DESCRIPTOR sd;
    PSECURITY_DESCRIPTOR *opt_sds;
    DWORD opt_sd_count;
};

struct authz_audit_event_type
{
    DWORD flags;
    USHORT category_id;
    USHORT audit_id;
    USHORT param_count;
};

struct authz_audit_queue
{
    DWORD flags;
    DWORD high_water_mark;
    DWORD low_water_mark;
    DWORD thread_priority;
};

struct authz_audit_event
{
    DWORD flags;
    struct authz_rm *rm;
    struct authz_audit_event_type *event_type;
    PAUDIT_PARAMS audit_params;
    struct authz_audit_queue *audit_queue;
    DWORD timeout;
    WCHAR *operation_type;
    WCHAR *object_type;
    WCHAR *object_name;
    WCHAR *additional_info;
    WCHAR *additional_info2;
};

WCHAR *authz_strdupW(const WCHAR *str);
PSID authz_dup_sid(PSID sid);

#endif
