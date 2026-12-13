/* Avrt dll implementation
 *
 * Copyright (C) 2009 Maarten Lankhorst
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "avrt.h"

WINE_DEFAULT_DEBUG_CHANNEL(avrt);

#define AVRT_HANDLE_MAGIC 0x41565254
#define AVRT_GROUP_MAGIC  0x41565447
#define AVRT_DEFAULT_RESPONSIVENESS 20

struct avrt_task_handle
{
    DWORD magic;
    DWORD task_index;
    AVRT_PRIORITY priority;
    DWORD mode;
    DWORD flags;
    WCHAR task_name[64];
};

struct avrt_ordering_group
{
    struct list entry;
    DWORD magic;
    LONG refcount;
    GUID guid;
    LARGE_INTEGER period;
    LARGE_INTEGER timeout;
    WCHAR task_name[64];
    BOOL deleted;
};

struct avrt_group_context
{
    DWORD magic;
    struct avrt_ordering_group *group;
    BOOL is_parent;
    BOOL before;
};

static CRITICAL_SECTION avrt_cs;
static CRITICAL_SECTION_DEBUG avrt_cs_debug =
{
    0, 0, &avrt_cs,
    { &avrt_cs_debug.ProcessLocksList, &avrt_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": avrt_cs") }
};
static CRITICAL_SECTION avrt_cs = { &avrt_cs_debug, -1, 0, 0, 0, 0 };

static struct list ordering_groups = LIST_INIT(ordering_groups);
static LONG next_task_index = 1;
static LONG next_guid_seq = 1;

static inline WCHAR *strdupAW(const char *src)
{
    int len;
    WCHAR *dst;
    if (!src) return NULL;
    len = MultiByteToWideChar(CP_ACP, 0, src, -1, NULL, 0);
    if ((dst = malloc(len * sizeof(*dst)))) MultiByteToWideChar(CP_ACP, 0, src, -1, dst, len);
    return dst;
}

static struct avrt_task_handle *alloc_task_handle(const WCHAR *name, DWORD *index, DWORD flags)
{
    struct avrt_task_handle *handle;

    if (!(handle = calloc(1, sizeof(*handle))))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    handle->magic = AVRT_HANDLE_MAGIC;
    handle->priority = AVRT_PRIORITY_NORMAL;
    handle->flags = flags;
    if (name)
        lstrcpynW(handle->task_name, name, ARRAY_SIZE(handle->task_name));

    if (*index == 0)
        *index = (DWORD)InterlockedIncrement(&next_task_index);
    handle->task_index = *index;

    return handle;
}

static BOOL is_valid_task_handle(HANDLE h)
{
    struct avrt_task_handle *handle = h;
    return handle && handle != INVALID_HANDLE_VALUE && handle->magic == AVRT_HANDLE_MAGIC;
}

static BOOL is_null_guid(const GUID *guid)
{
    static const GUID zero_guid;
    return !memcmp(guid, &zero_guid, sizeof(*guid));
}

static void generate_group_guid(GUID *guid)
{
    ULONGLONG tick = GetTickCount64();
    DWORD seq = (DWORD)InterlockedIncrement(&next_guid_seq);
    DWORD pid = GetCurrentProcessId();

    guid->Data1 = (DWORD)(tick ^ (seq * 2654435761u));
    guid->Data2 = (WORD)(pid & 0xffff);
    guid->Data3 = (WORD)(0x4000 | (seq & 0x0fff));
    guid->Data4[0] = (BYTE)(0x80 | ((tick >> 8) & 0x3f));
    guid->Data4[1] = (BYTE)(tick >> 16);
    guid->Data4[2] = (BYTE)(tick >> 24);
    guid->Data4[3] = (BYTE)(tick >> 32);
    guid->Data4[4] = (BYTE)(seq & 0xff);
    guid->Data4[5] = (BYTE)((seq >> 8) & 0xff);
    guid->Data4[6] = (BYTE)((pid >> 16) & 0xff);
    guid->Data4[7] = (BYTE)((pid >> 24) & 0xff);
}

HANDLE WINAPI AvSetMmThreadCharacteristicsA(const char *name, DWORD *index)
{
    WCHAR *nameW = NULL;
    HANDLE ret;

    if (name && !(nameW = strdupAW(name)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    ret = AvSetMmThreadCharacteristicsW(nameW, index);

    free(nameW);
    return ret;
}

HANDLE WINAPI AvSetMmThreadCharacteristicsW(const WCHAR *name, DWORD *index)
{
    TRACE("(%s, %p)\n", debugstr_w(name), index);

    if (!name || !*name)
    {
        SetLastError(ERROR_INVALID_TASK_NAME);
        return NULL;
    }

    if (!index)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    return alloc_task_handle(name, index, 0);
}

HANDLE WINAPI AvSetMmMaxThreadCharacteristicsA(const char *task1, const char *task2, DWORD *index)
{
    WCHAR *task1W = NULL, *task2W = NULL;
    HANDLE ret;

    if (task1 && !(task1W = strdupAW(task1)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    if (task2 && !(task2W = strdupAW(task2)))
    {
        free(task1W);
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    ret = AvSetMmMaxThreadCharacteristicsW(task1W, task2W, index);

    free(task2W);
    free(task1W);
    return ret;
}

HANDLE WINAPI AvSetMmMaxThreadCharacteristicsW(const WCHAR *task1, const WCHAR *task2, DWORD *index)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(task1), debugstr_w(task2), index);

    if (!task1 || !*task1)
    {
        SetLastError(ERROR_INVALID_TASK_NAME);
        return NULL;
    }

    if (!index)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    return alloc_task_handle(task1, index, 0);
}

BOOL WINAPI AvRevertMmThreadCharacteristics(HANDLE avrt_handle)
{
    struct avrt_task_handle *handle = avrt_handle;

    TRACE("(%p)\n", avrt_handle);

    if (!avrt_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (avrt_handle == INVALID_HANDLE_VALUE)
        return TRUE;

    if (handle->magic != AVRT_HANDLE_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    handle->magic = 0;
    free(handle);
    return TRUE;
}

BOOL WINAPI AvSetMmThreadPriority(HANDLE avrt_handle, AVRT_PRIORITY prio)
{
    struct avrt_task_handle *handle = avrt_handle;

    TRACE("(%p, %d)\n", avrt_handle, prio);

    if (prio < AVRT_PRIORITY_VERYLOW || prio > AVRT_PRIORITY_CRITICAL)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (avrt_handle == INVALID_HANDLE_VALUE)
        return TRUE;

    if (!is_valid_task_handle(avrt_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    handle->priority = prio;
    return TRUE;
}

BOOL WINAPI AvQuerySystemResponsiveness(HANDLE avrt_handle, ULONG *value)
{
    TRACE("(%p, %p)\n", avrt_handle, value);

    if (!value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (avrt_handle != INVALID_HANDLE_VALUE && !is_valid_task_handle(avrt_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    *value = AVRT_DEFAULT_RESPONSIVENESS;
    return TRUE;
}

HANDLE WINAPI AvCreateTaskIndex(LPCWSTR task_name, LPDWORD task_index, DWORD flags)
{
    TRACE("(%s, %p, %#lx)\n", debugstr_w(task_name), task_index, flags);

    if (!task_name || !*task_name)
    {
        SetLastError(ERROR_INVALID_TASK_NAME);
        return NULL;
    }

    if (!task_index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    return alloc_task_handle(task_name, task_index, flags);
}

BOOL WINAPI AvQueryTaskIndexValue(HANDLE task_handle, PULONG task_index_value)
{
    struct avrt_task_handle *handle = task_handle;

    TRACE("(%p, %p)\n", task_handle, task_index_value);

    if (!task_index_value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (task_handle == INVALID_HANDLE_VALUE)
    {
        *task_index_value = ~0u;
        return TRUE;
    }

    if (!is_valid_task_handle(task_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    *task_index_value = handle->task_index;
    return TRUE;
}

BOOL WINAPI AvSetMultimediaMode(HANDLE task_handle, DWORD mode)
{
    struct avrt_task_handle *handle = task_handle;

    TRACE("(%p, %#lx)\n", task_handle, mode);

    if (task_handle == INVALID_HANDLE_VALUE)
        return TRUE;

    if (!is_valid_task_handle(task_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    handle->mode = mode;
    return TRUE;
}

BOOL WINAPI AvTaskIndexYield(HANDLE task_handle, DWORD flags, DWORD timeout)
{
    TRACE("(%p, %#lx, %lu)\n", task_handle, flags, timeout);

    if (task_handle != INVALID_HANDLE_VALUE && !is_valid_task_handle(task_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    SwitchToThread();
    return TRUE;
}

BOOL WINAPI AvTaskIndexYieldCancel(HANDLE task_handle)
{
    TRACE("(%p)\n", task_handle);

    if (task_handle != INVALID_HANDLE_VALUE && !is_valid_task_handle(task_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    return TRUE;
}

HANDLE WINAPI AvThreadOpenTaskIndex(HANDLE task_handle)
{
    struct avrt_task_handle *src = task_handle;
    DWORD idx;

    TRACE("(%p)\n", task_handle);

    if (task_handle == INVALID_HANDLE_VALUE)
        return INVALID_HANDLE_VALUE;

    if (!is_valid_task_handle(task_handle))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    idx = src->task_index;
    return alloc_task_handle(src->task_name, &idx, src->flags);
}

static void release_ordering_group(struct avrt_ordering_group *group)
{
    if (!InterlockedDecrement(&group->refcount))
    {
        EnterCriticalSection(&avrt_cs);
        list_remove(&group->entry);
        LeaveCriticalSection(&avrt_cs);
        group->magic = 0;
        free(group);
    }
}

BOOL WINAPI AvRtCreateThreadOrderingGroupExW(PHANDLE context, PLARGE_INTEGER period,
        GUID *group_guid, PLARGE_INTEGER timeout, LPCWSTR task_name)
{
    struct avrt_ordering_group *group;
    struct avrt_group_context *ctx;

    TRACE("(%p, %p, %p, %p, %s)\n", context, period, group_guid, timeout, debugstr_w(task_name));

    if (!context || !period || !group_guid || period->QuadPart <= 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *context = NULL;

    if (is_null_guid(group_guid))
        generate_group_guid(group_guid);

    if (!(group = calloc(1, sizeof(*group))))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (!(ctx = calloc(1, sizeof(*ctx))))
    {
        free(group);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    group->magic = AVRT_GROUP_MAGIC;
    group->refcount = 1;
    group->guid = *group_guid;
    group->period = *period;
    if (timeout && timeout != THREAD_ORDER_GROUP_INFINITE_TIMEOUT)
        group->timeout = *timeout;
    if (task_name)
        lstrcpynW(group->task_name, task_name, ARRAY_SIZE(group->task_name));

    ctx->magic = AVRT_GROUP_MAGIC;
    ctx->group = group;
    ctx->is_parent = TRUE;

    EnterCriticalSection(&avrt_cs);
    list_add_tail(&ordering_groups, &group->entry);
    LeaveCriticalSection(&avrt_cs);

    *context = ctx;
    return TRUE;
}

BOOL WINAPI AvRtCreateThreadOrderingGroupExA(PHANDLE context, PLARGE_INTEGER period,
        GUID *group_guid, PLARGE_INTEGER timeout, LPCSTR task_name)
{
    WCHAR *task_nameW = NULL;
    BOOL ret;

    if (task_name && !(task_nameW = strdupAW(task_name)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    ret = AvRtCreateThreadOrderingGroupExW(context, period, group_guid, timeout, task_nameW);
    free(task_nameW);
    return ret;
}

BOOL WINAPI AvRtCreateThreadOrderingGroup(PHANDLE context, PLARGE_INTEGER period,
        GUID *group_guid, PLARGE_INTEGER timeout)
{
    return AvRtCreateThreadOrderingGroupExW(context, period, group_guid, timeout, NULL);
}

BOOL WINAPI AvRtJoinThreadOrderingGroup(PHANDLE context, GUID *group_guid, BOOL before)
{
    struct avrt_ordering_group *group, *found = NULL;
    struct avrt_group_context *ctx;

    TRACE("(%p, %s, %d)\n", context, debugstr_guid(group_guid), before);

    if (!context || !group_guid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *context = NULL;

    EnterCriticalSection(&avrt_cs);
    LIST_FOR_EACH_ENTRY(group, &ordering_groups, struct avrt_ordering_group, entry)
    {
        if (!group->deleted && !memcmp(&group->guid, group_guid, sizeof(*group_guid)))
        {
            InterlockedIncrement(&group->refcount);
            found = group;
            break;
        }
    }
    LeaveCriticalSection(&avrt_cs);

    if (!found)
    {
        SetLastError(ERROR_NOT_FOUND);
        return FALSE;
    }

    if (!(ctx = calloc(1, sizeof(*ctx))))
    {
        release_ordering_group(found);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    ctx->magic = AVRT_GROUP_MAGIC;
    ctx->group = found;
    ctx->is_parent = FALSE;
    ctx->before = before;

    *context = ctx;
    return TRUE;
}

BOOL WINAPI AvRtWaitOnThreadOrderingGroup(HANDLE context)
{
    struct avrt_group_context *ctx = context;

    TRACE("(%p)\n", context);

    if (!ctx || ctx->magic != AVRT_GROUP_MAGIC || !ctx->group)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (ctx->group->deleted)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    SwitchToThread();
    return TRUE;
}

BOOL WINAPI AvRtLeaveThreadOrderingGroup(HANDLE context)
{
    struct avrt_group_context *ctx = context;

    TRACE("(%p)\n", context);

    if (!ctx || ctx->magic != AVRT_GROUP_MAGIC || !ctx->group)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    ctx->magic = 0;
    release_ordering_group(ctx->group);
    free(ctx);
    return TRUE;
}

BOOL WINAPI AvRtDeleteThreadOrderingGroup(HANDLE context)
{
    struct avrt_group_context *ctx = context;

    TRACE("(%p)\n", context);

    if (!ctx || ctx->magic != AVRT_GROUP_MAGIC || !ctx->group)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    ctx->group->deleted = TRUE;
    ctx->magic = 0;
    release_ordering_group(ctx->group);
    free(ctx);
    return TRUE;
}
