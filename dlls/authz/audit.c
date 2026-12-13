/*
 * AUTHZ Audit, Security Event Source, CAP and Claim Dictionary Implementation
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

#include "authz_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(authz);

#define MAX_AUDIT_PARAMS 30

struct authz_event_source
{
    WCHAR *name;
};

struct authz_cap_subscription
{
    LPTHREAD_START_ROUTINE callback;
    void *context;
};

struct authz_claim_dictionary
{
    WCHAR *domain_name;
    DWORD flags;
};

/***********************************************************************
 *              AuthziAllocateAuditParams (AUTHZ.@)
 */
BOOL WINAPI AuthziAllocateAuditParams(PAUDIT_PARAMS *params, USHORT num_params)
{
    AUDIT_PARAMS *p;
    SIZE_T size;

    TRACE("(%p, %u)\n", params, num_params);

    if (!params)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *params = NULL;

    if ((DWORD)num_params + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    size = sizeof(AUDIT_PARAMS) + ((SIZE_T)num_params + 2) * sizeof(AUDIT_PARAM);
    p = LocalAlloc(LPTR, size);
    if (!p)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    p->Length = (ULONG)size;
    p->Count = num_params;
    p->Parameters = (AUDIT_PARAM *)(p + 1);
    *params = p;
    return TRUE;
}

/***********************************************************************
 *              AuthziFreeAuditParams (AUTHZ.@)
 */
BOOL WINAPI AuthziFreeAuditParams(PAUDIT_PARAMS params)
{
    TRACE("(%p)\n", params);

    if (params)
        LocalFree(params);
    return TRUE;
}

static BOOL populate_audit_params_va(PAUDIT_PARAMS params, DWORD flags, USHORT num_params, va_list ap)
{
    USHORT i;

    if (!params || !params->Parameters || (DWORD)num_params + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    params->Flags = flags;
    params->Count = num_params;

    for (i = 0; i < num_params; i++)
    {
        AUDIT_PARAM_TYPE type = (AUDIT_PARAM_TYPE)va_arg(ap, int);
        AUDIT_PARAM *dst = &params->Parameters[i];

        memset(dst, 0, sizeof(*dst));
        dst->Type = type;

        switch (type)
        {
        case APT_None:
            break;
        case APT_String:
            dst->String = va_arg(ap, WCHAR *);
            break;
        case APT_Ulong:
            dst->u = va_arg(ap, ULONG);
            break;
        case APT_Pointer:
            dst->Data0 = (ULONG_PTR)va_arg(ap, void *);
            break;
        case APT_Sid:
            dst->psid = va_arg(ap, SID *);
            break;
        case APT_LogonId:
        case APT_Luid:
        {
            LUID luid = va_arg(ap, LUID);
            dst->LogonId_LowPart = luid.LowPart;
            dst->LogonId_HighPart = luid.HighPart;
            break;
        }
        case APT_Guid:
            dst->pguid = va_arg(ap, GUID *);
            break;
        case APT_ObjectTypeList:
            dst->pObjectTypes = va_arg(ap, void *);
            break;
        case APT_Time:
        case APT_Int64:
        {
            INT64 val = va_arg(ap, INT64);
            dst->Data0 = (ULONG_PTR)(val & 0xffffffff);
            dst->Data1 = (ULONG_PTR)((UINT64)val >> 32);
            break;
        }
        case APT_IpAddress:
            dst->pIpAddress = va_arg(ap, void *);
            break;
        case APT_LogonIdWithSid:
            dst->psid = va_arg(ap, SID *);
            dst->Data1 = (ULONG_PTR)va_arg(ap, void *);
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
    }

    return TRUE;
}

/***********************************************************************
 *              AuthziInitializeAuditParams (AUTHZ.@)
 */
BOOL WINAPIV AuthziInitializeAuditParams(DWORD flags, PAUDIT_PARAMS params, PSID *user_sid,
        const WCHAR *subsystem_name, DWORD num_params, ...)
{
    va_list ap;
    BOOL ret;
    USHORT count = (USHORT)num_params;

    TRACE("(%#lx, %p, %p, %s, %u)\n", flags, params, user_sid,
            debugstr_w(subsystem_name), count);

    if (user_sid)
        *user_sid = NULL;

    if (!params || (DWORD)count + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    va_start(ap, num_params);
    ret = populate_audit_params_va(params, flags & 1, count, ap);
    va_end(ap);
    return ret;
}

/***********************************************************************
 *              AuthziInitializeAuditParamsWithRM (AUTHZ.@)
 */
BOOL WINAPIV AuthziInitializeAuditParamsWithRM(DWORD flags, AUTHZ_RESOURCE_MANAGER_HANDLE rm,
        USHORT num_params, PAUDIT_PARAMS params, ...)
{
    va_list ap;
    BOOL ret;

    TRACE("(%#lx, %p, %u, %p)\n", flags, rm, num_params, params);

    if (!rm || !params || (DWORD)num_params + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    va_start(ap, params);
    ret = populate_audit_params_va(params, flags, num_params, ap);
    va_end(ap);
    return ret;
}

/***********************************************************************
 *              AuthziInitializeAuditParamsFromArray (AUTHZ.@)
 */
BOOL WINAPI AuthziInitializeAuditParamsFromArray(DWORD flags, AUTHZ_RESOURCE_MANAGER_HANDLE rm,
        USHORT num_params, PAUDIT_PARAM param_array, PAUDIT_PARAMS *params)
{
    PAUDIT_PARAMS out = NULL;

    TRACE("(%#lx, %p, %u, %p, %p)\n", flags, rm, num_params, param_array, params);

    if (!rm || !param_array || !params || (DWORD)num_params + 2 > 32)
    {
        if (params)
            *params = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!AuthziAllocateAuditParams(&out, num_params))
        return FALSE;

    out->Flags = flags;
    out->Count = num_params;
    if (num_params)
        memcpy(out->Parameters, param_array, num_params * sizeof(AUDIT_PARAM));

    *params = out;
    return TRUE;
}

/***********************************************************************
 *              AuthziInitializeAuditEventType (AUTHZ.@)
 */
BOOL WINAPI AuthziInitializeAuditEventType(DWORD flags, USHORT category_id, USHORT audit_id,
        USHORT param_count, PAUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type)
{
    struct authz_audit_event_type *et;

    TRACE("(%#lx, %u, %u, %u, %p)\n", flags, category_id, audit_id, param_count, audit_event_type);

    if (!audit_event_type)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *audit_event_type = NULL;

    et = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*et));
    if (!et)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    et->flags = flags;
    et->category_id = (flags & 1) ? 3 : category_id;
    et->audit_id = (flags & 1) ? 0x1236 : audit_id;
    et->param_count = (flags & 1) ? param_count : (USHORT)(param_count + 2);

    *audit_event_type = (AUTHZ_AUDIT_EVENT_TYPE_HANDLE)et;
    return TRUE;
}

/***********************************************************************
 *              AuthziModifyAuditEventType (AUTHZ.@)
 */
BOOL WINAPI AuthziModifyAuditEventType(DWORD flags, USHORT category_id, USHORT audit_id,
        USHORT param_count, AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type)
{
    struct authz_audit_event_type *et = (struct authz_audit_event_type *)audit_event_type;

    TRACE("(%#lx, %u, %u, %u, %p)\n", flags, category_id, audit_id, param_count, audit_event_type);

    if (!et)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (flags & 1)
        et->audit_id = audit_id;
    if (flags & 6)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthziFreeAuditEventType (AUTHZ.@)
 */
BOOL WINAPI AuthziFreeAuditEventType(AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type)
{
    TRACE("(%p)\n", audit_event_type);

    if (audit_event_type)
        HeapFree(GetProcessHeap(), 0, audit_event_type);
    return TRUE;
}

/***********************************************************************
 *              AuthziInitializeAuditQueue (AUTHZ.@)
 */
BOOL WINAPI AuthziInitializeAuditQueue(DWORD flags, DWORD high_water_mark, DWORD low_water_mark,
        void *reserved, PAUTHZ_AUDIT_QUEUE_HANDLE audit_queue)
{
    struct authz_audit_queue *q;

    TRACE("(%#lx, %lu, %lu, %p, %p)\n", flags, high_water_mark, low_water_mark,
            reserved, audit_queue);

    if (!audit_queue)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *audit_queue = NULL;

    q = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*q));
    if (!q)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    q->flags = flags;
    q->high_water_mark = high_water_mark;
    q->low_water_mark = low_water_mark;
    *audit_queue = (AUTHZ_AUDIT_QUEUE_HANDLE)q;
    return TRUE;
}

/***********************************************************************
 *              AuthziModifyAuditQueue (AUTHZ.@)
 */
BOOL WINAPI AuthziModifyAuditQueue(AUTHZ_AUDIT_QUEUE_HANDLE audit_queue, DWORD flags,
        DWORD new_flags, DWORD high_water_mark, DWORD low_water_mark, DWORD thread_priority)
{
    struct authz_audit_queue *q = (struct authz_audit_queue *)audit_queue;

    TRACE("(%p, %#lx, %#lx, %lu, %lu, %lu)\n", audit_queue, flags, new_flags,
            high_water_mark, low_water_mark, thread_priority);

    if (!q)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (flags & 8)
        q->flags = new_flags;
    if (flags & 1)
        q->high_water_mark = high_water_mark;
    if (flags & 2)
        q->low_water_mark = low_water_mark;
    if (flags & 4)
        q->thread_priority = thread_priority;

    return TRUE;
}

/***********************************************************************
 *              AuthziFreeAuditQueue (AUTHZ.@)
 */
BOOL WINAPI AuthziFreeAuditQueue(AUTHZ_AUDIT_QUEUE_HANDLE audit_queue)
{
    TRACE("(%p)\n", audit_queue);

    if (audit_queue)
        HeapFree(GetProcessHeap(), 0, audit_queue);
    return TRUE;
}

static struct authz_audit_event *alloc_audit_event(DWORD flags, const WCHAR *op_type,
        const WCHAR *obj_type, const WCHAR *obj_name, const WCHAR *info1, const WCHAR *info2)
{
    struct authz_audit_event *ev;

    ev = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ev));
    if (!ev)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    ev->flags = flags;
    if (flags & AUTHZ_NO_ALLOC_STRINGS)
    {
        ev->operation_type = (WCHAR *)op_type;
        ev->object_type = (WCHAR *)obj_type;
        ev->object_name = (WCHAR *)obj_name;
        ev->additional_info = (WCHAR *)info1;
        ev->additional_info2 = (WCHAR *)info2;
    }
    else
    {
        ev->operation_type = authz_strdupW(op_type);
        ev->object_type = authz_strdupW(obj_type);
        ev->object_name = authz_strdupW(obj_name);
        ev->additional_info = authz_strdupW(info1);
        ev->additional_info2 = authz_strdupW(info2);
    }

    return ev;
}

/***********************************************************************
 *              AuthzInitializeObjectAccessAuditEvent2 (AUTHZ.@)
 */
BOOL WINAPIV AuthzInitializeObjectAccessAuditEvent2(DWORD flags,
        AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info,
        WCHAR *additional_info2, PAUTHZ_AUDIT_EVENT_HANDLE audit_event,
        DWORD additional_param_count, ...)
{
    struct authz_audit_event *ev;

    TRACE("(%#lx, %p, %s, %s, %s, %s, %s, %p, %lu)\n", flags, audit_event_type,
            debugstr_w(operation_type), debugstr_w(object_type), debugstr_w(object_name),
            debugstr_w(additional_info), debugstr_w(additional_info2),
            audit_event, additional_param_count);

    if (!audit_event || audit_event_type || additional_param_count ||
            !operation_type || !object_type || !object_name ||
            !additional_info || !additional_info2 ||
            (flags & ~0x1f))
    {
        if (audit_event)
            *audit_event = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *audit_event = NULL;

    ev = alloc_audit_event(flags, operation_type, object_type, object_name,
            additional_info, additional_info2);
    if (!ev)
        return FALSE;

    *audit_event = (AUTHZ_AUDIT_EVENT_HANDLE)ev;
    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeObjectAccessAuditEvent (AUTHZ.@)
 */
BOOL WINAPIV AuthzInitializeObjectAccessAuditEvent(DWORD flags,
        AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info,
        PAUTHZ_AUDIT_EVENT_HANDLE audit_event, DWORD additional_param_count, ...)
{
    static WCHAR empty[] = L"";

    TRACE("(%#lx, %p, %s, %s, %s, %s, %p, %lu)\n", flags, audit_event_type,
            debugstr_w(operation_type), debugstr_w(object_type), debugstr_w(object_name),
            debugstr_w(additional_info), audit_event, additional_param_count);

    return AuthzInitializeObjectAccessAuditEvent2(flags, audit_event_type, operation_type,
            object_type, object_name, additional_info, empty, audit_event, additional_param_count);
}

/***********************************************************************
 *              AuthziInitializeAuditEvent (AUTHZ.@)
 */
BOOL WINAPI AuthziInitializeAuditEvent(DWORD flags, AUTHZ_RESOURCE_MANAGER_HANDLE rm,
        AUTHZ_AUDIT_EVENT_TYPE_HANDLE audit_event_type, PAUDIT_PARAMS audit_params,
        AUTHZ_AUDIT_QUEUE_HANDLE audit_queue, DWORD timeout, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info,
        PAUTHZ_AUDIT_EVENT_HANDLE audit_event)
{
    struct authz_audit_event *ev;

    TRACE("(%#lx, %p, %p, %p, %p, %lu, %s, %s, %s, %s, %p)\n", flags, rm, audit_event_type,
            audit_params, audit_queue, timeout, debugstr_w(operation_type),
            debugstr_w(object_type), debugstr_w(object_name),
            debugstr_w(additional_info), audit_event);

    if (!audit_event || !audit_event_type || !operation_type || !object_type ||
            !object_name || !additional_info)
    {
        if (audit_event)
            *audit_event = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *audit_event = NULL;

    ev = alloc_audit_event(flags, operation_type, object_type, object_name,
            additional_info, NULL);
    if (!ev)
        return FALSE;

    ev->rm = (struct authz_rm *)rm;
    ev->event_type = (struct authz_audit_event_type *)audit_event_type;
    ev->audit_params = audit_params;
    ev->audit_queue = (struct authz_audit_queue *)audit_queue;
    ev->timeout = timeout;

    *audit_event = (AUTHZ_AUDIT_EVENT_HANDLE)ev;
    return TRUE;
}

/***********************************************************************
 *              AuthziModifyAuditEvent2 (AUTHZ.@)
 */
BOOL WINAPI AuthziModifyAuditEvent2(DWORD flags, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        DWORD new_flags, PAUDIT_PARAMS audit_params, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name, WCHAR *additional_info)
{
    struct authz_audit_event *ev = (struct authz_audit_event *)audit_event;

    TRACE("(%#lx, %p, %#lx, %p, %s, %s, %s, %s)\n", flags, audit_event, new_flags, audit_params,
            debugstr_w(operation_type), debugstr_w(object_type),
            debugstr_w(object_name), debugstr_w(additional_info));

    if (!ev || (flags & ~0x3f) || !(ev->flags & AUTHZ_NO_ALLOC_STRINGS))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (flags & 0x01)
        ev->flags = new_flags;
    if (flags & 0x02)
        ev->audit_params = audit_params;
    if (flags & 0x04)
        ev->operation_type = operation_type;
    if (flags & 0x08)
        ev->object_type = object_type;
    if (flags & 0x10)
        ev->object_name = object_name;
    if (flags & 0x20)
        ev->additional_info = additional_info;

    return TRUE;
}

/***********************************************************************
 *              AuthziModifyAuditEvent (AUTHZ.@)
 */
BOOL WINAPI AuthziModifyAuditEvent(DWORD flags, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        DWORD new_flags, PAUDIT_PARAMS audit_params, WCHAR *operation_type,
        WCHAR *object_type, WCHAR *object_name)
{
    TRACE("(%#lx, %p, %#lx, %p, %s, %s, %s)\n", flags, audit_event, new_flags, audit_params,
            debugstr_w(operation_type), debugstr_w(object_type), debugstr_w(object_name));

    return AuthziModifyAuditEvent2(flags, audit_event, new_flags, audit_params,
            operation_type, object_type, object_name, NULL);
}

/***********************************************************************
 *              AuthzFreeAuditEvent (AUTHZ.@)
 */
BOOL WINAPI AuthzFreeAuditEvent(AUTHZ_AUDIT_EVENT_HANDLE audit_event)
{
    struct authz_audit_event *ev = (struct authz_audit_event *)audit_event;

    TRACE("(%p)\n", audit_event);

    if (!ev)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!(ev->flags & AUTHZ_NO_ALLOC_STRINGS))
    {
        HeapFree(GetProcessHeap(), 0, ev->operation_type);
        HeapFree(GetProcessHeap(), 0, ev->object_type);
        HeapFree(GetProcessHeap(), 0, ev->object_name);
        HeapFree(GetProcessHeap(), 0, ev->additional_info);
        HeapFree(GetProcessHeap(), 0, ev->additional_info2);
    }

    HeapFree(GetProcessHeap(), 0, ev);
    return TRUE;
}

/***********************************************************************
 *              AuthziLogAuditEvent (AUTHZ.@)
 */
BOOL WINAPI AuthziLogAuditEvent(DWORD flags, AUTHZ_AUDIT_EVENT_HANDLE audit_event, void *reserved)
{
    TRACE("(%#lx, %p, %p)\n", flags, audit_event, reserved);

    if (!audit_event)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthziSourceAudit (AUTHZ.@)
 */
BOOL WINAPIV AuthziSourceAudit(DWORD flags, USHORT category_id, USHORT audit_id,
        const WCHAR *source, PSID user_sid, DWORD count, ...)
{
    USHORT param_count = (USHORT)count;

    TRACE("(%#lx, %u, %u, %s, %p, %u)\n", flags, category_id, audit_id,
            debugstr_w(source), user_sid, param_count);

    if ((DWORD)param_count + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthziGenerateAdminAlertAuditW (AUTHZ.@)
 */
BOOL WINAPI AuthziGenerateAdminAlertAuditW(const WCHAR *source, const WCHAR *message,
        DWORD flags, DWORD reserved)
{
    TRACE("(%s, %s, %#lx, %#lx)\n", debugstr_w(source), debugstr_w(message), flags, reserved);
    return TRUE;
}

/***********************************************************************
 *              AuthzInstallSecurityEventSource (AUTHZ.@)
 */
BOOL WINAPI AuthzInstallSecurityEventSource(DWORD flags,
        AUTHZ_SOURCE_SCHEMA_REGISTRATION *registration)
{
    TRACE("(%#lx, %p)\n", flags, registration);

    if (flags || !registration || !registration->szEventSourceName)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzUninstallSecurityEventSource (AUTHZ.@)
 */
BOOL WINAPI AuthzUninstallSecurityEventSource(DWORD flags, const WCHAR *event_source_name)
{
    TRACE("(%#lx, %s)\n", flags, debugstr_w(event_source_name));

    if (flags || !event_source_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzEnumerateSecurityEventSources (AUTHZ.@)
 */
BOOL WINAPI AuthzEnumerateSecurityEventSources(DWORD flags,
        PAUTHZ_SOURCE_SCHEMA_REGISTRATION buffer, DWORD *count, DWORD *length)
{
    TRACE("(%#lx, %p, %p, %p)\n", flags, buffer, count, length);

    if (flags || !count || !length)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *count = 0;
    *length = 0;
    return TRUE;
}

/***********************************************************************
 *              AuthzRegisterSecurityEventSource (AUTHZ.@)
 */
BOOL WINAPI AuthzRegisterSecurityEventSource(DWORD flags, const WCHAR *event_source_name,
        PAUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider)
{
    struct authz_event_source *src;

    TRACE("(%#lx, %s, %p)\n", flags, debugstr_w(event_source_name), event_provider);

    if (flags || !event_source_name || !event_provider)
    {
        if (event_provider)
            *event_provider = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *event_provider = NULL;

    src = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*src));
    if (!src)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    src->name = authz_strdupW(event_source_name);
    if (!src->name)
    {
        HeapFree(GetProcessHeap(), 0, src);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    *event_provider = (AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE)src;
    return TRUE;
}

/***********************************************************************
 *              AuthzUnregisterSecurityEventSource (AUTHZ.@)
 */
BOOL WINAPI AuthzUnregisterSecurityEventSource(DWORD flags,
        PAUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider)
{
    struct authz_event_source *src;

    TRACE("(%#lx, %p)\n", flags, event_provider);

    if (flags || !event_provider || !*event_provider)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    src = (struct authz_event_source *)*event_provider;
    *event_provider = NULL;
    HeapFree(GetProcessHeap(), 0, src->name);
    HeapFree(GetProcessHeap(), 0, src);
    return TRUE;
}

/***********************************************************************
 *              AuthzReportSecurityEventFromParams (AUTHZ.@)
 */
BOOL WINAPI AuthzReportSecurityEventFromParams(DWORD flags,
        AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider, DWORD audit_id,
        PSID user_sid, PAUDIT_PARAMS params)
{
    TRACE("(%#lx, %p, %lu, %p, %p)\n", flags, event_provider, audit_id, user_sid, params);

    if (!event_provider || !params)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzReportSecurityEvent (AUTHZ.@)
 */
BOOL WINAPIV AuthzReportSecurityEvent(DWORD flags,
        AUTHZ_SECURITY_EVENT_PROVIDER_HANDLE event_provider, DWORD audit_id,
        PSID user_sid, DWORD count, ...)
{
    TRACE("(%#lx, %p, %lu, %p, %lu)\n", flags, event_provider, audit_id, user_sid, count);

    if (!event_provider || count + 2 > 32)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzFreeCentralAccessPolicyCache (AUTHZ.@)
 */
BOOL WINAPI AuthzFreeCentralAccessPolicyCache(void)
{
    TRACE("()\n");
    return TRUE;
}

/***********************************************************************
 *              AuthzRegisterCapChangeNotification (AUTHZ.@)
 */
BOOL WINAPI AuthzRegisterCapChangeNotification(
        PAUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE subscription,
        LPTHREAD_START_ROUTINE callback, void *context)
{
    struct authz_cap_subscription *sub;

    TRACE("(%p, %p, %p)\n", subscription, callback, context);

    if (!subscription || !callback)
    {
        if (subscription)
            *subscription = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    sub = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub));
    if (!sub)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    sub->callback = callback;
    sub->context = context;
    *subscription = (AUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE)sub;
    return TRUE;
}

/***********************************************************************
 *              AuthzUnregisterCapChangeNotification (AUTHZ.@)
 */
BOOL WINAPI AuthzUnregisterCapChangeNotification(
        AUTHZ_CAP_CHANGE_SUBSCRIPTION_HANDLE subscription)
{
    TRACE("(%p)\n", subscription);

    if (!subscription)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    HeapFree(GetProcessHeap(), 0, subscription);
    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeRemoteAccessCheck (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeRemoteAccessCheck(void *init_info)
{
    TRACE("(%p)\n", init_info);
    return TRUE;
}

/***********************************************************************
 *              AuthzShutdownRemoteAccessCheck (AUTHZ.@)
 */
BOOL WINAPI AuthzShutdownRemoteAccessCheck(void)
{
    TRACE("()\n");
    return TRUE;
}

/***********************************************************************
 *              GenerateNewCAPID (AUTHZ.@)
 */
HRESULT WINAPI GenerateNewCAPID(PSID *cap_id)
{
    static const SID_IDENTIFIER_AUTHORITY cap_auth = { { 0, 0, 0, 0, 0, 17 } };
    DWORD sid_len;
    PSID sid;
    LARGE_INTEGER perf;
    DWORD tick;

    TRACE("(%p)\n", cap_id);

    if (!cap_id)
        return E_INVALIDARG;

    *cap_id = NULL;

    sid_len = GetSidLengthRequired(4);
    sid = LocalAlloc(LPTR, sid_len);
    if (!sid)
        return E_OUTOFMEMORY;

    if (!InitializeSid(sid, (PSID_IDENTIFIER_AUTHORITY)&cap_auth, 4))
    {
        LocalFree(sid);
        return E_FAIL;
    }

    QueryPerformanceCounter(&perf);
    tick = GetTickCount();
    *GetSidSubAuthority(sid, 0) = perf.LowPart ^ tick;
    *GetSidSubAuthority(sid, 1) = perf.HighPart ^ GetCurrentProcessId();
    *GetSidSubAuthority(sid, 2) = GetCurrentThreadId() ^ 0x5a5a5a5a;
    *GetSidSubAuthority(sid, 3) = (DWORD)(ULONG_PTR)sid;

    *cap_id = sid;
    return S_OK;
}

/***********************************************************************
 *              GetDefaultCAPESecurityDescriptor (AUTHZ.@)
 */
HRESULT WINAPI GetDefaultCAPESecurityDescriptor(PSECURITY_DESCRIPTOR *sd)
{
    SECURITY_DESCRIPTOR abs_sd;
    DWORD size = 0;
    PSECURITY_DESCRIPTOR self_rel;

    TRACE("(%p)\n", sd);

    if (!sd)
        return E_INVALIDARG;

    *sd = NULL;

    if (!InitializeSecurityDescriptor(&abs_sd, SECURITY_DESCRIPTOR_REVISION))
        return HRESULT_FROM_WIN32(GetLastError());

    if (!SetSecurityDescriptorDacl(&abs_sd, TRUE, NULL, FALSE))
        return HRESULT_FROM_WIN32(GetLastError());

    MakeSelfRelativeSD(&abs_sd, NULL, &size);
    if (!size)
        return E_FAIL;

    self_rel = LocalAlloc(LPTR, size);
    if (!self_rel)
        return E_OUTOFMEMORY;

    if (!MakeSelfRelativeSD(&abs_sd, self_rel, &size))
    {
        DWORD err = GetLastError();
        LocalFree(self_rel);
        return HRESULT_FROM_WIN32(err);
    }

    *sd = self_rel;
    return S_OK;
}

/***********************************************************************
 *              GetCentralAccessPoliciesByCapID (AUTHZ.@)
 */
DWORD WINAPI GetCentralAccessPoliciesByCapID(const WCHAR *domain, void *reserved,
        PSID *cap_ids, DWORD cap_id_count, void **policies, DWORD *policy_count, void **extra)
{
    TRACE("(%s, %p, %p, %lu, %p, %p, %p)\n", debugstr_w(domain), reserved,
            cap_ids, cap_id_count, policies, policy_count, extra);

    if (!cap_ids && cap_id_count)
        return ERROR_BAD_ARGUMENTS;

    if (policies)
        *policies = NULL;
    if (policy_count)
        *policy_count = 0;
    if (extra)
        *extra = NULL;

    return ERROR_SUCCESS;
}

/***********************************************************************
 *              GetCentralAccessPoliciesByDN (AUTHZ.@)
 */
DWORD WINAPI GetCentralAccessPoliciesByDN(const WCHAR **dns, DWORD dn_count,
        void **policies, DWORD *policy_count, void **extra)
{
    TRACE("(%p, %lu, %p, %p, %p)\n", dns, dn_count, policies, policy_count, extra);

    if (!dns && dn_count)
        return ERROR_BAD_ARGUMENTS;

    if (policies)
        *policies = NULL;
    if (policy_count)
        *policy_count = 0;
    if (extra)
        *extra = NULL;

    return ERROR_SUCCESS;
}

/***********************************************************************
 *              InitializeClaimDictionary (AUTHZ.@)
 */
HRESULT WINAPI InitializeClaimDictionary(const WCHAR *domain_name, DWORD flags, void **dictionary)
{
    struct authz_claim_dictionary *dict;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(domain_name), flags, dictionary);

    if (!dictionary)
        return E_INVALIDARG;

    if (!flags && domain_name)
        return E_INVALIDARG;

    if (flags && !domain_name)
        return E_INVALIDARG;

    *dictionary = NULL;

    dict = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*dict));
    if (!dict)
        return E_OUTOFMEMORY;

    dict->flags = flags;
    if (domain_name)
    {
        dict->domain_name = authz_strdupW(domain_name);
        if (!dict->domain_name)
        {
            HeapFree(GetProcessHeap(), 0, dict);
            return E_OUTOFMEMORY;
        }
    }

    *dictionary = dict;
    return S_OK;
}

/***********************************************************************
 *              RefreshClaimDictionary (AUTHZ.@)
 */
HRESULT WINAPI RefreshClaimDictionary(void *dictionary)
{
    TRACE("(%p)\n", dictionary);

    if (!dictionary)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *              FreeClaimDictionary (AUTHZ.@)
 */
void WINAPI FreeClaimDictionary(void *dictionary)
{
    struct authz_claim_dictionary *dict = (struct authz_claim_dictionary *)dictionary;

    TRACE("(%p)\n", dictionary);

    if (!dict)
        return;

    HeapFree(GetProcessHeap(), 0, dict->domain_name);
    HeapFree(GetProcessHeap(), 0, dict);
}

/***********************************************************************
 *              GetClaimDefinitions (AUTHZ.@)
 */
HRESULT WINAPI GetClaimDefinitions(void *dictionary, DWORD type, void **definitions, DWORD *count)
{
    TRACE("(%p, %lu, %p, %p)\n", dictionary, type, definitions, count);

    if (!dictionary || !definitions || !count || type > 2)
        return E_INVALIDARG;

    *definitions = NULL;
    *count = 0;
    return S_OK;
}

/***********************************************************************
 *              FreeClaimDefinitions (AUTHZ.@)
 */
void WINAPI FreeClaimDefinitions(void *definitions, DWORD count)
{
    TRACE("(%p, %lu)\n", definitions, count);

    if (definitions)
        LocalFree(definitions);
}

/***********************************************************************
 *              GetClaimDomainInfo (AUTHZ.@)
 */
HRESULT WINAPI GetClaimDomainInfo(void *dictionary, WCHAR **domain_name, WCHAR **forest_name)
{
    struct authz_claim_dictionary *dict = (struct authz_claim_dictionary *)dictionary;

    TRACE("(%p, %p, %p)\n", dictionary, domain_name, forest_name);

    if (!dict || !domain_name || !forest_name)
        return E_INVALIDARG;

    *domain_name = NULL;
    *forest_name = NULL;
    return S_OK;
}
