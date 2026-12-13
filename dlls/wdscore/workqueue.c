/*
 * Windows Deployment Services Core (wdscore.dll) - WorkQueue & PubSub
 *
 * Copyright 2026 Kombucha Contributors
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

#include "wdscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wdscore);

typedef DWORD (WINAPI *WDS_CALLBACK)(DWORD event_id, const WDS_DATA *data, PVOID context);

typedef struct _WDS_SUBSCRIPTION
{
    struct _WDS_SUBSCRIPTION *next;
    DWORD handle;
    DWORD group_id;
    DWORD event_id;
    WDS_CALLBACK callback;
    PVOID context;
    DWORD flags;
} WDS_SUBSCRIPTION;

typedef struct _WDS_QUEUED_EVENT
{
    struct _WDS_QUEUED_EVENT *next;
    DWORD group_id;
    DWORD event_id;
    WDS_DATA data;
    DWORD flags;
    BOOL offline;
} WDS_QUEUED_EVENT;

static CRITICAL_SECTION g_wq_cs;
static BOOL g_wq_init = FALSE;
static WDS_SUBSCRIPTION *g_subs = NULL;
static WDS_QUEUED_EVENT *g_queue_head = NULL;
static WDS_QUEUED_EVENT *g_queue_tail = NULL;
static DWORD g_next_sub_handle = 1;
static DWORD g_current_group = 0;
static DWORD g_next_group = 0;
static LONG g_group_lock_count = 0;
static DWORD g_group_lock_thread = 0;
static BOOL g_exit_enabled = FALSE;
static BOOL g_exit_immediate = FALSE;
static DWORD g_exit_code = 0;
static WDS_DATA g_exit_data;

void wdscore_workqueue_init(void)
{
    if (!g_wq_init)
    {
        InitializeCriticalSection(&g_wq_cs);
        memset(&g_exit_data, 0, sizeof(g_exit_data));
        g_wq_init = TRUE;
    }
}

void wdscore_workqueue_cleanup(void)
{
    WDS_SUBSCRIPTION *sub, *snext;
    WDS_QUEUED_EVENT *ev, *enext;

    if (!g_wq_init)
        return;

    EnterCriticalSection(&g_wq_cs);
    for (sub = g_subs; sub; sub = snext)
    {
        snext = sub->next;
        HeapFree(GetProcessHeap(), 0, sub);
    }
    g_subs = NULL;

    for (ev = g_queue_head; ev; ev = enext)
    {
        enext = ev->next;
        WdsFreeData(&ev->data);
        HeapFree(GetProcessHeap(), 0, ev);
    }
    g_queue_head = g_queue_tail = NULL;
    WdsFreeData(&g_exit_data);
    LeaveCriticalSection(&g_wq_cs);

    DeleteCriticalSection(&g_wq_cs);
    g_wq_init = FALSE;
}

/***********************************************************************
 *          WdsInitializeCallbackArray (wdscore.@)
 */
BOOL WINAPI WdsInitializeCallbackArray(PVOID module_handle, PVOID callback_array, DWORD count)
{
    TRACE("(%p, %p, %lu)\n", module_handle, callback_array, (unsigned long)count);

    if (!callback_array || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *          WdsSubscribeEx (wdscore.@)
 */
HANDLE WINAPI WdsSubscribeEx(DWORD group_id, DWORD event_id, PVOID callback,
                             PVOID context, DWORD flags)
{
    WDS_SUBSCRIPTION *sub;
    DWORD handle;

    TRACE("(%#lx, %#lx, %p, %p, %#lx)\n", (unsigned long)group_id, (unsigned long)event_id,
          callback, context, (unsigned long)flags);

    if (!callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    wdscore_workqueue_init();
    sub = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub));
    if (!sub)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    EnterCriticalSection(&g_wq_cs);
    handle = g_next_sub_handle++;
    sub->handle = handle;
    sub->group_id = group_id;
    sub->event_id = event_id;
    sub->callback = (WDS_CALLBACK)callback;
    sub->context = context;
    sub->flags = flags;
    sub->next = g_subs;
    g_subs = sub;
    LeaveCriticalSection(&g_wq_cs);

    return (HANDLE)(ULONG_PTR)handle;
}

/***********************************************************************
 *          WdsUnsubscribe (wdscore.@)
 */
BOOL WINAPI WdsUnsubscribe(HANDLE sub_handle)
{
    WDS_SUBSCRIPTION **pp, *sub;
    DWORD target = (DWORD)(ULONG_PTR)sub_handle;

    TRACE("(%p)\n", sub_handle);

    if (!g_wq_init || !sub_handle)
        return FALSE;

    EnterCriticalSection(&g_wq_cs);
    for (pp = &g_subs; *pp; pp = &(*pp)->next)
    {
        sub = *pp;
        if (sub->handle == target)
        {
            *pp = sub->next;
            HeapFree(GetProcessHeap(), 0, sub);
            LeaveCriticalSection(&g_wq_cs);
            return TRUE;
        }
    }
    LeaveCriticalSection(&g_wq_cs);
    return FALSE;
}

/***********************************************************************
 *          WdsUnsubscribeEx (wdscore.@)
 */
BOOL WINAPI WdsUnsubscribeEx(DWORD group_id, DWORD event_id, PVOID callback, PVOID context)
{
    WDS_SUBSCRIPTION **pp, *sub;
    BOOL removed = FALSE;

    TRACE("(%#lx, %#lx, %p, %p)\n", (unsigned long)group_id, (unsigned long)event_id,
          callback, context);

    if (!g_wq_init)
        return FALSE;

    EnterCriticalSection(&g_wq_cs);
    pp = &g_subs;
    while (*pp)
    {
        sub = *pp;
        if ((!group_id || sub->group_id == group_id) &&
            (!event_id || sub->event_id == event_id) &&
            (!callback || sub->callback == (WDS_CALLBACK)callback) &&
            (!context || sub->context == context))
        {
            *pp = sub->next;
            HeapFree(GetProcessHeap(), 0, sub);
            removed = TRUE;
        }
        else
        {
            pp = &(*pp)->next;
        }
    }
    LeaveCriticalSection(&g_wq_cs);
    return removed;
}

static BOOL enqueue_event(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                          DWORD flags, BOOL offline)
{
    WDS_QUEUED_EVENT *ev;

    wdscore_workqueue_init();
    ev = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ev));
    if (!ev)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    ev->group_id = group_id;
    ev->event_id = event_id;
    ev->flags = flags;
    ev->offline = offline;
    if (data && !WdsDuplicateData(data, &ev->data))
    {
        HeapFree(GetProcessHeap(), 0, ev);
        return FALSE;
    }

    EnterCriticalSection(&g_wq_cs);
    if (g_queue_tail)
        g_queue_tail->next = ev;
    else
        g_queue_head = ev;
    g_queue_tail = ev;
    LeaveCriticalSection(&g_wq_cs);
    return TRUE;
}

static BOOL dispatch_event_immediate(DWORD group_id, DWORD event_id, const WDS_DATA *data)
{
    WDS_SUBSCRIPTION *sub;

    if (!g_wq_init)
        return TRUE;

    EnterCriticalSection(&g_wq_cs);
    for (sub = g_subs; sub; sub = sub->next)
    {
        if ((sub->group_id == 0 || sub->group_id == group_id) &&
            (sub->event_id == 0 || sub->event_id == event_id) &&
            sub->callback)
        {
            WDS_CALLBACK cb = sub->callback;
            PVOID ctx = sub->context;
            LeaveCriticalSection(&g_wq_cs);
            cb(event_id, data, ctx);
            EnterCriticalSection(&g_wq_cs);
            break;
        }
    }
    LeaveCriticalSection(&g_wq_cs);
    return TRUE;
}

/***********************************************************************
 *          Publish API
 */
BOOL WINAPI WdsPublishEx(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                         DWORD flags, DWORD priority, PVOID result_cb, PVOID context)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %lu, %p, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data,
          (unsigned long)flags, (unsigned long)priority, result_cb, context);
    return enqueue_event(group_id, event_id, data, flags, FALSE);
}

BOOL WINAPI WdsPublish(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                       DWORD flags, PVOID result_cb, PVOID context)
{
    return WdsPublishEx(group_id, event_id, data, flags, 0, result_cb, context);
}

BOOL WINAPI WdsPublishImmediateEx(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                                  DWORD flags, PVOID out_result)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data, (unsigned long)flags, out_result);
    return dispatch_event_immediate(group_id, event_id, data);
}

BOOL WINAPI WdsPublishImmediateAsync(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                                     DWORD flags, PVOID result_cb, PVOID context)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %p, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data,
          (unsigned long)flags, result_cb, context);
    return dispatch_event_immediate(group_id, event_id, data);
}

BOOL WINAPI WdsPublishOffline(DWORD group_id, DWORD event_id, const WDS_DATA *data,
                              DWORD flags, PVOID result_cb, PVOID context)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %p, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data,
          (unsigned long)flags, result_cb, context);
    return enqueue_event(group_id, event_id, data, flags, TRUE);
}

/***********************************************************************
 *          WorkQueue Execution & Iteration API
 */
BOOL WINAPI WdsExecuteWorkQueueEx(DWORD start_group, DWORD end_group, PVOID data,
                                  DWORD flags, PVOID cb, PVOID ctx, PDWORD out_exit_code)
{
    WDS_QUEUED_EVENT *ev;

    TRACE("(%#lx, %#lx, %p, %#lx, %p, %p, %p)\n",
          (unsigned long)start_group, (unsigned long)end_group, data,
          (unsigned long)flags, cb, ctx, out_exit_code);

    wdscore_workqueue_init();
    EnterCriticalSection(&g_wq_cs);
    g_current_group = g_next_group ? g_next_group : start_group;
    g_next_group = 0;
    g_exit_immediate = FALSE;
    LeaveCriticalSection(&g_wq_cs);

    while (!g_exit_immediate)
    {
        EnterCriticalSection(&g_wq_cs);
        ev = g_queue_head;
        if (ev)
        {
            g_queue_head = ev->next;
            if (!g_queue_head)
                g_queue_tail = NULL;
        }
        LeaveCriticalSection(&g_wq_cs);

        if (!ev)
            break;

        dispatch_event_immediate(ev->group_id, ev->event_id, &ev->data);
        WdsFreeData(&ev->data);
        HeapFree(GetProcessHeap(), 0, ev);
        if (g_exit_enabled)
            break;
    }

    if (out_exit_code)
        *out_exit_code = g_exit_code;
    return TRUE;
}

BOOL WINAPI WdsExecuteWorkQueue(DWORD start_group, DWORD end_group, PVOID data,
                                DWORD flags, PVOID cb, PVOID ctx)
{
    return WdsExecuteWorkQueueEx(start_group, end_group, data, flags, cb, ctx, NULL);
}

BOOL WINAPI WdsExecuteWorkQueue2(DWORD start_group, DWORD end_group, PVOID data,
                                 DWORD flags, PVOID cb, PVOID ctx)
{
    return WdsExecuteWorkQueueEx(start_group, end_group, data, flags, cb, ctx, NULL);
}

BOOL WINAPI WdsIterateQueue(DWORD group_id, DWORD event_id, PVOID data,
                            DWORD flags, PVOID cb, PVOID ctx, PVOID reserved)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %p, %p, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data,
          (unsigned long)flags, cb, ctx, reserved);
    return TRUE;
}

BOOL WINAPI WdsIterateOfflineQueue(DWORD group_id, DWORD event_id, PVOID data,
                                   DWORD flags, PVOID cb, PVOID ctx, PVOID reserved)
{
    TRACE("(%#lx, %#lx, %p, %#lx, %p, %p, %p)\n",
          (unsigned long)group_id, (unsigned long)event_id, data,
          (unsigned long)flags, cb, ctx, reserved);
    return TRUE;
}

/***********************************************************************
 *          Execution Group & Exit Control API
 */
BOOL WINAPI WdsSetNextExecutionGroup(DWORD group_id)
{
    TRACE("(%#lx)\n", (unsigned long)group_id);

    if (!group_id)
        return FALSE;

    wdscore_workqueue_init();
    EnterCriticalSection(&g_wq_cs);
    g_next_group = group_id;
    LeaveCriticalSection(&g_wq_cs);
    return TRUE;
}

BOOL WINAPI WdsGetCurrentExecutionGroup(PDWORD out_group, PDWORD out_flags)
{
    TRACE("(%p, %p)\n", out_group, out_flags);

    if (!out_flags)
        return FALSE;

    if (out_group)
        *out_group = g_current_group;
    *out_flags = 0;
    return TRUE;
}

BOOL WINAPI WdsLockExecutionGroup(void)
{
    DWORD tid = GetCurrentThreadId();

    TRACE("()\n");

    wdscore_workqueue_init();
    EnterCriticalSection(&g_wq_cs);
    if (g_group_lock_count == 0 || g_group_lock_thread == tid)
    {
        g_group_lock_thread = tid;
        g_group_lock_count++;
        LeaveCriticalSection(&g_wq_cs);
        return TRUE;
    }
    LeaveCriticalSection(&g_wq_cs);
    return FALSE;
}

BOOL WINAPI WdsUnlockExecutionGroup(void)
{
    DWORD tid = GetCurrentThreadId();

    TRACE("()\n");

    if (!g_wq_init)
        return FALSE;

    EnterCriticalSection(&g_wq_cs);
    if (g_group_lock_count > 0 && g_group_lock_thread == tid)
    {
        g_group_lock_count--;
        if (g_group_lock_count == 0)
            g_group_lock_thread = 0;
        LeaveCriticalSection(&g_wq_cs);
        return TRUE;
    }
    LeaveCriticalSection(&g_wq_cs);
    return FALSE;
}

BOOL WINAPI WdsEnableExit(DWORD exit_code)
{
    TRACE("(%#lx)\n", (unsigned long)exit_code);
    g_exit_code = exit_code;
    g_exit_enabled = TRUE;
    return TRUE;
}

BOOL WINAPI WdsEnableExitEx(DWORD exit_code, const WDS_DATA *exit_data)
{
    TRACE("(%#lx, %p)\n", (unsigned long)exit_code, exit_data);

    wdscore_workqueue_init();
    if (exit_data)
    {
        EnterCriticalSection(&g_wq_cs);
        WdsFreeData(&g_exit_data);
        WdsDuplicateData(exit_data, &g_exit_data);
        LeaveCriticalSection(&g_wq_cs);
    }
    return WdsEnableExit(exit_code);
}

BOOL WINAPI WdsExitImmediately(DWORD exit_code)
{
    TRACE("(%#lx)\n", (unsigned long)exit_code);
    g_exit_code = exit_code;
    g_exit_immediate = TRUE;
    return TRUE;
}

BOOL WINAPI WdsExitImmediatelyEx(DWORD exit_code, const WDS_DATA *exit_data)
{
    TRACE("(%#lx, %p)\n", (unsigned long)exit_code, exit_data);

    wdscore_workqueue_init();
    if (exit_data)
    {
        EnterCriticalSection(&g_wq_cs);
        WdsFreeData(&g_exit_data);
        WdsDuplicateData(exit_data, &g_exit_data);
        LeaveCriticalSection(&g_wq_cs);
    }
    return WdsExitImmediately(exit_code);
}
