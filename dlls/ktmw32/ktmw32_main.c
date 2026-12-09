/*
 * Kernel Transaction Manager (KTM) Win32 implementation (ktmw32.dll)
 *
 * Copyright 2010 Vincent Povirk for CodeWeavers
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

#include <stdarg.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "rpc.h"
#include "ktmtypes.h"
#include "ktmw32.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(ktmw32);

/* Private exports also implemented here */
HANDLE WINAPI PrivCreateTransaction(LPSECURITY_ATTRIBUTES, LPGUID, DWORD, DWORD, DWORD, DWORD, LPWSTR);
BOOL   WINAPI PrivIsLogWritableTransactionManager(HANDLE);
BOOL   WINAPI PrivPropagationComplete(HANDLE, ULONG, ULONG, PVOID);
BOOL   WINAPI PrivPropagationFailed(HANDLE, ULONG);
BOOL   WINAPI PrivRegisterProtocolAddressInformation(HANDLE, PCRM_PROTOCOL_ID, ULONG, PVOID, DWORD);

enum ktm_obj_type
{
    KTM_OBJ_TM = 1,
    KTM_OBJ_RM,
    KTM_OBJ_TX,
    KTM_OBJ_EN
};

struct ktm_obj
{
    struct list all_entry;
    enum ktm_obj_type type;
    HANDLE identity_handle;
    LONG internal_refs;
    BOOL orphan_handled;
    BOOL freed;
};

struct ktm_handle_cache_entry
{
    struct list entry;
    HANDLE handle;
    struct ktm_obj *obj;
};

struct ktm_protocol_reg
{
    struct list entry;
    CRM_PROTOCOL_ID id;
    DWORD options;
    ULONG info_size;
    BYTE *info_data;
};

struct ktm_notif
{
    struct list entry;
    PVOID key;
    ULONG mask;
    LARGE_INTEGER tm_clock;
    ULONG arg_len;
    BYTE *arg_data;
};

struct ktm_async_waiter
{
    struct list entry;
    PTRANSACTION_NOTIFICATION buf;
    ULONG buf_len;
    PULONG return_length;
    LPOVERLAPPED ov;
};

struct ktm_tm
{
    struct ktm_obj obj;
    struct list tm_entry;
    GUID id;
    WCHAR *nt_log_path;
    ULONG create_options;
    LONGLONG virtual_clock;
    BOOL online;
    BOOL recovered;
    BOOL is_default_volatile;
    struct list rms; /* struct ktm_rm */
};

struct ktm_rm
{
    struct ktm_obj obj;
    struct list tm_rm_entry;
    struct ktm_tm *tm;
    GUID id;
    DWORD create_options;
    WCHAR description[MAX_RESOURCEMANAGER_DESCRIPTION_LENGTH + 1];
    BOOL recovered;
    HANDLE notif_event;
    HANDLE iocp;
    ULONG_PTR completion_key;
    struct list notif_queue;   /* struct ktm_notif */
    struct list async_waiters; /* struct ktm_async_waiter */
    struct list enlistments;   /* struct ktm_en */
    struct list protocols;     /* struct ktm_protocol_reg */
};

enum tx_state
{
    TX_ACTIVE = 0,
    TX_SUPERIOR_COMMIT_REQUESTED,
    TX_PREPREPARING,
    TX_PREPARING,
    TX_PREPARED,
    TX_SINGLE_PHASE,
    TX_COMMITTING,
    TX_COMMITTED,
    TX_ROLLING_BACK,
    TX_ROLLED_BACK
};

enum en_state
{
    EN_ACTIVE = 0,
    EN_PREPREPARING,
    EN_PREPREPARED,
    EN_PREPARING,
    EN_PREPARED,
    EN_SINGLE_PHASE,
    EN_COMMITTING,
    EN_COMMITTED,
    EN_ROLLING_BACK,
    EN_ROLLED_BACK,
    EN_READONLY
};

struct ktm_en;

struct ktm_tx
{
    struct ktm_obj obj;
    struct list tx_entry;
    struct ktm_tm *tm;
    GUID id;
    DWORD create_options;
    DWORD isolation_level;
    DWORD isolation_flags;
    DWORD timeout_ms;
    ULONGLONG deadline_ms;
    WCHAR description[MAX_TRANSACTION_DESCRIPTION_LENGTH];
    enum tx_state state;
    TRANSACTION_OUTCOME outcome;
    HANDLE done_event;
    struct ktm_en *superior_en;
    struct list enlistments; /* struct ktm_en */
};

struct ktm_en
{
    struct ktm_obj obj;
    struct list tx_en_entry;
    struct list rm_en_entry;
    struct ktm_tx *tx;
    struct ktm_rm *rm;
    GUID id;
    NOTIFICATION_MASK mask;
    DWORD create_options;
    BOOL is_superior;
    PVOID key;
    enum en_state state;
    BYTE *recovery_data;
    ULONG recovery_len;
};

static CRITICAL_SECTION ktm_cs;
static CRITICAL_SECTION_DEBUG ktm_cs_debug =
{
    0, 0, &ktm_cs,
    { &ktm_cs_debug.ProcessLocksList, &ktm_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": ktm_cs") }
};
static CRITICAL_SECTION ktm_cs = { &ktm_cs_debug, -1, 0, 0, 0, 0 };

static struct list g_all_objs = LIST_INIT(g_all_objs);
static struct list g_handle_cache = LIST_INIT(g_handle_cache);
static struct list g_tms = LIST_INIT(g_tms);
static struct list g_txs = LIST_INIT(g_txs);
static struct ktm_tm *g_default_tm = NULL;
static HANDLE g_sweep_timer = NULL;

static void ktm_sweep_locked(void);
static void tx_initiate_rollback_locked(struct ktm_tx *tx, struct ktm_en *initiator);

static WCHAR *ktm_dup_wstr(LPCWSTR s)
{
    SIZE_T bytes;
    WCHAR *out;
    if (!s) return NULL;
    bytes = (wcslen(s) + 1) * sizeof(WCHAR);
    out = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (out) memcpy(out, s, bytes);
    return out;
}

static BOOL ktm_needs_background_sweep_locked(void)
{
    struct ktm_tm *tm;
    struct ktm_rm *rm;
    struct ktm_tx *tx;

    LIST_FOR_EACH_ENTRY(tx, &g_txs, struct ktm_tx, tx_entry)
    {
        if (tx->state == TX_ACTIVE && tx->deadline_ms != 0)
            return TRUE;
    }
    LIST_FOR_EACH_ENTRY(tm, &g_tms, struct ktm_tm, tm_entry)
    {
        LIST_FOR_EACH_ENTRY(rm, &tm->rms, struct ktm_rm, tm_rm_entry)
        {
            if (!list_empty(&rm->async_waiters))
                return TRUE;
        }
    }
    return FALSE;
}

static VOID CALLBACK ktm_sweep_timer_cb(PVOID param, BOOLEAN timer_fired)
{
    HANDLE old_timer = NULL;

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    if (g_sweep_timer && !ktm_needs_background_sweep_locked())
    {
        old_timer = g_sweep_timer;
        g_sweep_timer = NULL;
    }
    LeaveCriticalSection(&ktm_cs);

    if (old_timer)
        DeleteTimerQueueTimer(NULL, old_timer, NULL);
}

static void ktm_ensure_sweep_timer_locked(void)
{
    if (!g_sweep_timer && ktm_needs_background_sweep_locked())
        CreateTimerQueueTimer(&g_sweep_timer, NULL, ktm_sweep_timer_cb, NULL, 25, 25, WT_EXECUTEDEFAULT);
}

static void ktm_cache_evict_obj_locked(struct ktm_obj *obj)
{
    struct ktm_handle_cache_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE(e, next, &g_handle_cache, struct ktm_handle_cache_entry, entry)
    {
        if (e->obj == obj)
        {
            list_remove(&e->entry);
            HeapFree(GetProcessHeap(), 0, e);
        }
    }
}

static void ktm_cache_put_locked(HANDLE h, struct ktm_obj *obj)
{
    struct ktm_handle_cache_entry *e;
    LIST_FOR_EACH_ENTRY(e, &g_handle_cache, struct ktm_handle_cache_entry, entry)
    {
        if (e->handle == h)
        {
            e->obj = obj;
            return;
        }
    }
    e = HeapAlloc(GetProcessHeap(), 0, sizeof(*e));
    if (e)
    {
        e->handle = h;
        e->obj = obj;
        list_add_head(&g_handle_cache, &e->entry);
    }
}

static HANDLE ktm_alloc_object_handle_locked(struct ktm_obj *obj, enum ktm_obj_type type,
                                             LPSECURITY_ATTRIBUTES sa)
{
    HANDLE user_h, id_h = NULL;

    user_h = CreateEventW(sa, TRUE, FALSE, NULL);
    if (!user_h)
        return INVALID_HANDLE_VALUE;

    if (!DuplicateHandle(GetCurrentProcess(), user_h, GetCurrentProcess(), &id_h,
                         0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        DWORD err = GetLastError();
        CloseHandle(user_h);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    obj->type = type;
    obj->identity_handle = id_h;
    obj->internal_refs = 0;
    obj->orphan_handled = FALSE;
    obj->freed = FALSE;
    list_add_tail(&g_all_objs, &obj->all_entry);
    ktm_cache_put_locked(user_h, obj);
    return user_h;
}

static HANDLE ktm_dup_object_handle_locked(struct ktm_obj *obj)
{
    HANDLE user_h = NULL;
    if (!obj || !obj->identity_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }
    if (!DuplicateHandle(GetCurrentProcess(), obj->identity_handle, GetCurrentProcess(), &user_h,
                         0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        return INVALID_HANDLE_VALUE;
    }
    obj->orphan_handled = FALSE;
    ktm_cache_put_locked(user_h, obj);
    return user_h;
}

static struct ktm_obj *ktm_lookup_locked(HANDLE h, enum ktm_obj_type expected_type)
{
    struct ktm_handle_cache_entry *e, *next;
    struct ktm_obj *obj;

    if (!h || h == INVALID_HANDLE_VALUE)
        return NULL;

    /* Fast path */
    LIST_FOR_EACH_ENTRY_SAFE(e, next, &g_handle_cache, struct ktm_handle_cache_entry, entry)
    {
        if (e->handle == h)
        {
            if (e->obj->identity_handle &&
                NtCompareObjects(h, e->obj->identity_handle) == STATUS_SUCCESS)
            {
                return (e->obj->type == expected_type) ? e->obj : NULL;
            }
            /* Stale / recycled handle value: evict and fall through */
            list_remove(&e->entry);
            HeapFree(GetProcessHeap(), 0, e);
            break;
        }
    }

    /* Slow path: handles created via user DuplicateHandle or recycled into another KTM object */
    LIST_FOR_EACH_ENTRY(obj, &g_all_objs, struct ktm_obj, all_entry)
    {
        if (obj->identity_handle && NtCompareObjects(h, obj->identity_handle) == STATUS_SUCCESS)
        {
            ktm_cache_put_locked(h, obj);
            return (obj->type == expected_type) ? obj : NULL;
        }
    }

    return NULL;
}

static void ktm_advance_clock_locked(struct ktm_tm *tm, const LARGE_INTEGER *clock)
{
    if (!tm) return;
    if (clock && clock->QuadPart > tm->virtual_clock)
        tm->virtual_clock = clock->QuadPart;
}

static void rm_post_notification_locked(struct ktm_rm *rm, PVOID key, ULONG mask,
                                        const void *arg_data, ULONG arg_len)
{
    LONGLONG ts;
    ULONG req_sz = sizeof(TRANSACTION_NOTIFICATION) + arg_len;
    struct ktm_notif *n;

    if (!rm) return;
    ts = ++rm->tm->virtual_clock;

    /* First check pending async OVERLAPPED waiters */
    while (!list_empty(&rm->async_waiters))
    {
        struct ktm_async_waiter *w = LIST_ENTRY(list_head(&rm->async_waiters),
                                                struct ktm_async_waiter, entry);
        list_remove(&w->entry);

        if (w->buf_len >= req_sz)
        {
            w->buf->TransactionKey = key;
            w->buf->TransactionNotification = mask;
            w->buf->TmVirtualClock.QuadPart = ts;
            w->buf->ArgumentLength = arg_len;
            if (arg_len && arg_data)
                memcpy(w->buf + 1, arg_data, arg_len);
            if (w->return_length) *w->return_length = req_sz;
            w->ov->Internal = STATUS_SUCCESS;
            w->ov->InternalHigh = req_sz;
            if (w->ov->hEvent)
                SetEvent((HANDLE)((ULONG_PTR)w->ov->hEvent & ~(ULONG_PTR)1));
            if (rm->iocp && (((ULONG_PTR)w->ov->hEvent & 1) == 0))
                PostQueuedCompletionStatus(rm->iocp, req_sz, rm->completion_key, w->ov);
            HeapFree(GetProcessHeap(), 0, w);
            return;
        }
        else
        {
            if (w->return_length) *w->return_length = req_sz;
            w->ov->Internal = STATUS_BUFFER_TOO_SMALL;
            w->ov->InternalHigh = 0;
            if (w->ov->hEvent)
                SetEvent((HANDLE)((ULONG_PTR)w->ov->hEvent & ~(ULONG_PTR)1));
            if (rm->iocp && (((ULONG_PTR)w->ov->hEvent & 1) == 0))
                PostQueuedCompletionStatus(rm->iocp, 0, rm->completion_key, w->ov);
            HeapFree(GetProcessHeap(), 0, w);
            /* Keep notification for next waiter or queue */
        }
    }

    n = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*n));
    if (!n) return;
    n->key = key;
    n->mask = mask;
    n->tm_clock.QuadPart = ts;
    n->arg_len = arg_len;
    if (arg_len && arg_data)
    {
        n->arg_data = HeapAlloc(GetProcessHeap(), 0, arg_len);
        if (n->arg_data)
            memcpy(n->arg_data, arg_data, arg_len);
        else
            n->arg_len = 0;
    }
    list_add_tail(&rm->notif_queue, &n->entry);
    if (rm->notif_event) SetEvent(rm->notif_event);
}

/* =========================================================================
 * Transaction 2PC / Single-Phase / Superior State Machine (all under ktm_cs)
 * ========================================================================= */

static void tx_check_commit_barrier_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (!en->is_superior && en->state == EN_COMMITTING)
            return;
    }
    tx->state = TX_COMMITTED;
    tx->outcome = TransactionOutcomeCommitted;
    SetEvent(tx->done_event);
    if (tx->superior_en && (tx->superior_en->mask & TRANSACTION_NOTIFY_COMMIT_COMPLETE))
        rm_post_notification_locked(tx->superior_en->rm, tx->superior_en->key,
                                    TRANSACTION_NOTIFY_COMMIT_COMPLETE, NULL, 0);
}

static void tx_advance_to_commit_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    BOOL any = FALSE;

    tx->state = TX_COMMITTING;
    tx->outcome = TransactionOutcomeCommitted;

    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en->is_superior || en->state == EN_READONLY) continue;
        if (en->mask & TRANSACTION_NOTIFY_COMMIT)
        {
            en->state = EN_COMMITTING;
            rm_post_notification_locked(en->rm, en->key, TRANSACTION_NOTIFY_COMMIT, NULL, 0);
            any = TRUE;
        }
        else
        {
            en->state = EN_COMMITTED;
        }
    }

    if (!any)
        tx_check_commit_barrier_locked(tx);
}

static void tx_check_prepare_barrier_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (!en->is_superior && en->state == EN_PREPARING)
            return;
    }
    if (tx->superior_en)
    {
        tx->state = TX_PREPARED;
        if (tx->superior_en->mask & TRANSACTION_NOTIFY_PREPARE_COMPLETE)
            rm_post_notification_locked(tx->superior_en->rm, tx->superior_en->key,
                                        TRANSACTION_NOTIFY_PREPARE_COMPLETE, NULL, 0);
    }
    else
    {
        tx_advance_to_commit_locked(tx);
    }
}

static void tx_advance_to_prepare_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    BOOL any = FALSE;

    tx->state = TX_PREPARING;

    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en->is_superior || en->state == EN_READONLY) continue;
        if (en->mask & TRANSACTION_NOTIFY_PREPARE)
        {
            en->state = EN_PREPARING;
            rm_post_notification_locked(en->rm, en->key, TRANSACTION_NOTIFY_PREPARE, NULL, 0);
            any = TRUE;
        }
        else
        {
            en->state = EN_PREPARED;
        }
    }

    if (!any)
        tx_check_prepare_barrier_locked(tx);
}

static void tx_check_preprepare_barrier_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (!en->is_superior && en->state == EN_PREPREPARING)
            return;
    }
    if (tx->superior_en)
    {
        if (tx->superior_en->mask & TRANSACTION_NOTIFY_PREPREPARE_COMPLETE)
            rm_post_notification_locked(tx->superior_en->rm, tx->superior_en->key,
                                        TRANSACTION_NOTIFY_PREPREPARE_COMPLETE, NULL, 0);
    }
    else
    {
        tx_advance_to_prepare_locked(tx);
    }
}

static void tx_advance_to_preprepare_locked(struct ktm_tx *tx)
{
    struct ktm_en *en;
    BOOL any = FALSE;

    tx->state = TX_PREPREPARING;

    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en->is_superior || en->state == EN_READONLY) continue;
        if (en->mask & TRANSACTION_NOTIFY_PREPREPARE)
        {
            en->state = EN_PREPREPARING;
            rm_post_notification_locked(en->rm, en->key, TRANSACTION_NOTIFY_PREPREPARE, NULL, 0);
            any = TRUE;
        }
        else
        {
            en->state = EN_PREPREPARED;
        }
    }

    if (!any)
        tx_check_preprepare_barrier_locked(tx);
}

static void tx_check_rollback_barrier_locked(struct ktm_tx *tx, BOOL notify_superior_complete)
{
    struct ktm_en *en;
    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en->state == EN_ROLLING_BACK)
            return;
    }
    tx->state = TX_ROLLED_BACK;
    tx->outcome = TransactionOutcomeAborted;
    SetEvent(tx->done_event);
    if (notify_superior_complete && tx->superior_en &&
        (tx->superior_en->mask & TRANSACTION_NOTIFY_ROLLBACK_COMPLETE))
    {
        rm_post_notification_locked(tx->superior_en->rm, tx->superior_en->key,
                                    TRANSACTION_NOTIFY_ROLLBACK_COMPLETE, NULL, 0);
    }
}

static void tx_initiate_rollback_locked(struct ktm_tx *tx, struct ktm_en *initiator)
{
    struct ktm_en *en;
    BOOL any = FALSE;
    BOOL superior_initiated = (initiator != NULL && initiator == tx->superior_en);

    tx->state = TX_ROLLING_BACK;
    tx->outcome = TransactionOutcomeAborted;

    if (initiator)
        initiator->state = EN_ROLLED_BACK;

    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en == initiator || en->state == EN_READONLY || en->state == EN_ROLLED_BACK)
            continue;
        if (en->mask & TRANSACTION_NOTIFY_ROLLBACK)
        {
            en->state = EN_ROLLING_BACK;
            rm_post_notification_locked(en->rm, en->key, TRANSACTION_NOTIFY_ROLLBACK, NULL, 0);
            any = TRUE;
        }
        else
        {
            en->state = EN_ROLLED_BACK;
        }
    }

    if (!any)
        tx_check_rollback_barrier_locked(tx, superior_initiated);
}

static void tx_initiate_commit_locked(struct ktm_tx *tx)
{
    struct ktm_en *en, *single_en = NULL;
    DWORD active_subs = 0, want_preprepare = 0, want_single = 0;

    if (tx->superior_en)
    {
        tx->state = TX_SUPERIOR_COMMIT_REQUESTED;
        rm_post_notification_locked(tx->superior_en->rm, tx->superior_en->key,
                                    TRANSACTION_NOTIFY_COMMIT_REQUEST, NULL, 0);
        return;
    }

    LIST_FOR_EACH_ENTRY(en, &tx->enlistments, struct ktm_en, tx_en_entry)
    {
        if (en->is_superior || en->state == EN_READONLY) continue;
        active_subs++;
        single_en = en;
        if (en->mask & TRANSACTION_NOTIFY_PREPREPARE) want_preprepare++;
        if (en->mask & TRANSACTION_NOTIFY_SINGLE_PHASE_COMMIT) want_single++;
    }

    if (active_subs == 0)
    {
        tx->state = TX_COMMITTED;
        tx->outcome = TransactionOutcomeCommitted;
        SetEvent(tx->done_event);
        return;
    }

    if (active_subs == 1 && want_preprepare == 0 && want_single == 1)
    {
        tx->state = TX_SINGLE_PHASE;
        single_en->state = EN_SINGLE_PHASE;
        rm_post_notification_locked(single_en->rm, single_en->key,
                                    TRANSACTION_NOTIFY_SINGLE_PHASE_COMMIT, NULL, 0);
        return;
    }

    tx_advance_to_preprepare_locked(tx);
}

/* =========================================================================
 * Orphan Handle Detection & Automatic Cleanup / Rollback (under ktm_cs)
 * ========================================================================= */

static void ktm_free_en_locked(struct ktm_en *en)
{
    ktm_cache_evict_obj_locked(&en->obj);
    list_remove(&en->obj.all_entry);
    list_remove(&en->tx_en_entry);
    list_remove(&en->rm_en_entry);
    if (en->tx->superior_en == en) en->tx->superior_en = NULL;
    en->tx->obj.internal_refs--;
    en->rm->obj.internal_refs--;
    if (en->obj.identity_handle) CloseHandle(en->obj.identity_handle);
    HeapFree(GetProcessHeap(), 0, en->recovery_data);
    HeapFree(GetProcessHeap(), 0, en);
}

static void ktm_free_tx_locked(struct ktm_tx *tx)
{
    ktm_cache_evict_obj_locked(&tx->obj);
    list_remove(&tx->obj.all_entry);
    list_remove(&tx->tx_entry);
    if (tx->tm) tx->tm->obj.internal_refs--;
    if (tx->done_event) CloseHandle(tx->done_event);
    if (tx->obj.identity_handle) CloseHandle(tx->obj.identity_handle);
    HeapFree(GetProcessHeap(), 0, tx);
}

static void ktm_free_rm_locked(struct ktm_rm *rm)
{
    struct ktm_notif *n, *nnext;
    struct ktm_async_waiter *w, *wnext;
    struct ktm_protocol_reg *p, *pnext;

    ktm_cache_evict_obj_locked(&rm->obj);
    list_remove(&rm->obj.all_entry);
    list_remove(&rm->tm_rm_entry);
    if (rm->tm) rm->tm->obj.internal_refs--;

    LIST_FOR_EACH_ENTRY_SAFE(n, nnext, &rm->notif_queue, struct ktm_notif, entry)
    {
        list_remove(&n->entry);
        HeapFree(GetProcessHeap(), 0, n->arg_data);
        HeapFree(GetProcessHeap(), 0, n);
    }
    LIST_FOR_EACH_ENTRY_SAFE(w, wnext, &rm->async_waiters, struct ktm_async_waiter, entry)
    {
        list_remove(&w->entry);
        HeapFree(GetProcessHeap(), 0, w);
    }
    LIST_FOR_EACH_ENTRY_SAFE(p, pnext, &rm->protocols, struct ktm_protocol_reg, entry)
    {
        list_remove(&p->entry);
        HeapFree(GetProcessHeap(), 0, p->info_data);
        HeapFree(GetProcessHeap(), 0, p);
    }
    if (rm->iocp) CloseHandle(rm->iocp);
    if (rm->notif_event) CloseHandle(rm->notif_event);
    if (rm->obj.identity_handle) CloseHandle(rm->obj.identity_handle);
    HeapFree(GetProcessHeap(), 0, rm);
}

static void ktm_free_tm_locked(struct ktm_tm *tm)
{
    ktm_cache_evict_obj_locked(&tm->obj);
    list_remove(&tm->obj.all_entry);
    list_remove(&tm->tm_entry);
    if (g_default_tm == tm) g_default_tm = NULL;
    HeapFree(GetProcessHeap(), 0, tm->nt_log_path);
    if (tm->obj.identity_handle) CloseHandle(tm->obj.identity_handle);
    HeapFree(GetProcessHeap(), 0, tm);
}

static BOOL ktm_obj_has_no_user_handles(const struct ktm_obj *obj)
{
    OBJECT_BASIC_INFORMATION obi;
    NTSTATUS status;

    if (!obj->identity_handle) return TRUE;
    status = NtQueryObject(obj->identity_handle, ObjectBasicInformation, &obi, sizeof(obi), NULL);
    return (status == STATUS_SUCCESS && obi.HandleCount <= 1);
}

static void ktm_sweep_locked(void)
{
    ULONGLONG now = GetTickCount64();
    struct ktm_tx *tx, *tx_next;
    struct ktm_tm *tm, *tm_next;

    /* 1. Check TX timeouts and orphaned TX handles (auto-rollback) */
    LIST_FOR_EACH_ENTRY_SAFE(tx, tx_next, &g_txs, struct ktm_tx, tx_entry)
    {
        if (tx->state == TX_ACTIVE && tx->deadline_ms != 0 && now >= tx->deadline_ms)
            tx_initiate_rollback_locked(tx, NULL);

        if (ktm_obj_has_no_user_handles(&tx->obj))
        {
            if (!tx->obj.orphan_handled)
            {
                tx->obj.orphan_handled = TRUE;
                if (tx->state == TX_ACTIVE && !tx->superior_en)
                    tx_initiate_rollback_locked(tx, NULL);
            }
            if (tx->obj.internal_refs == 0 && list_empty(&tx->enlistments))
                ktm_free_tx_locked(tx);
        }
    }

    /* 2. Clean up orphaned ENs, RMs, and TMs once their child refs drop to 0 */
    LIST_FOR_EACH_ENTRY_SAFE(tm, tm_next, &g_tms, struct ktm_tm, tm_entry)
    {
        struct ktm_rm *rm, *rm_next;
        LIST_FOR_EACH_ENTRY_SAFE(rm, rm_next, &tm->rms, struct ktm_rm, tm_rm_entry)
        {
            struct ktm_en *en, *en_next;
            LIST_FOR_EACH_ENTRY_SAFE(en, en_next, &rm->enlistments, struct ktm_en, rm_en_entry)
            {
                if (ktm_obj_has_no_user_handles(&en->obj) && en->obj.internal_refs == 0 &&
                    (en->tx->state == TX_COMMITTED || en->tx->state == TX_ROLLED_BACK ||
                     en->state == EN_READONLY))
                {
                    ktm_free_en_locked(en);
                }
            }
            if (ktm_obj_has_no_user_handles(&rm->obj) && rm->obj.internal_refs == 0 &&
                list_empty(&rm->enlistments) && list_empty(&rm->async_waiters))
            {
                ktm_free_rm_locked(rm);
            }
        }
        if (!tm->is_default_volatile && ktm_obj_has_no_user_handles(&tm->obj) &&
            tm->obj.internal_refs == 0 && list_empty(&tm->rms))
        {
            ktm_free_tm_locked(tm);
        }
    }
}

static struct ktm_tm *ktm_get_default_tm_locked(void)
{
    struct ktm_tm *tm;

    if (g_default_tm) return g_default_tm;

    tm = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tm));
    if (!tm) return NULL;
    UuidCreate(&tm->id);
    tm->create_options = TRANSACTION_MANAGER_VOLATILE;
    tm->virtual_clock = 1;
    tm->online = TRUE;
    tm->recovered = TRUE;
    tm->is_default_volatile = TRUE;
    tm->obj.type = KTM_OBJ_TM;
    tm->obj.internal_refs = 1;
    list_init(&tm->rms);
    list_add_tail(&g_all_objs, &tm->obj.all_entry);
    list_add_tail(&g_tms, &tm->tm_entry);
    g_default_tm = tm;
    return tm;
}

/* =========================================================================
 * Transaction Manager APIs
 * ========================================================================= */

HANDLE WINAPI CreateTransactionManager(LPSECURITY_ATTRIBUTES lpTransactionAttributes,
                                       LPWSTR LogFileName, ULONG CreateOptions,
                                       ULONG CommitStrength)
{
    UNICODE_STRING nt_path = { 0 };
    struct ktm_tm *tm;
    HANDLE h;

    TRACE("(%p, %s, 0x%lx, %lu)\n", lpTransactionAttributes, debugstr_w(LogFileName),
          CreateOptions, CommitStrength);

    if ((CreateOptions & ~TRANSACTION_MANAGER_MAXIMUM_OPTION) != 0 || CommitStrength != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (!LogFileName && !(CreateOptions & TRANSACTION_MANAGER_VOLATILE))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (LogFileName && (CreateOptions & TRANSACTION_MANAGER_VOLATILE))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (LogFileName)
    {
        NTSTATUS st = RtlDosPathNameToNtPathName_U_WithStatus(LogFileName, &nt_path, NULL, NULL);
        if (st != STATUS_SUCCESS)
        {
            SetLastError(RtlNtStatusToDosError(st));
            return INVALID_HANDLE_VALUE;
        }
        if (!nt_path.Buffer || !nt_path.Length)
        {
            RtlFreeUnicodeString(&nt_path);
            SetLastError(ERROR_INVALID_PARAMETER);
            return INVALID_HANDLE_VALUE;
        }
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    if (nt_path.Buffer)
    {
        LIST_FOR_EACH_ENTRY(tm, &g_tms, struct ktm_tm, tm_entry)
        {
            if (tm->nt_log_path && !wcsicmp(tm->nt_log_path, nt_path.Buffer))
            {
                h = ktm_dup_object_handle_locked(&tm->obj);
                LeaveCriticalSection(&ktm_cs);
                RtlFreeUnicodeString(&nt_path);
                if (h != INVALID_HANDLE_VALUE) SetLastError(ERROR_ALREADY_EXISTS);
                return h;
            }
        }
    }

    tm = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tm));
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        if (nt_path.Buffer) RtlFreeUnicodeString(&nt_path);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    UuidCreate(&tm->id);
    if (nt_path.Buffer)
    {
        tm->nt_log_path = ktm_dup_wstr(nt_path.Buffer);
        if (!tm->nt_log_path)
        {
            HeapFree(GetProcessHeap(), 0, tm);
            LeaveCriticalSection(&ktm_cs);
            RtlFreeUnicodeString(&nt_path);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return INVALID_HANDLE_VALUE;
        }
    }
    tm->create_options = CreateOptions;
    tm->virtual_clock = 1;
    tm->online = TRUE;
    tm->recovered = (CreateOptions & TRANSACTION_MANAGER_VOLATILE) != 0;
    list_init(&tm->rms);

    h = ktm_alloc_object_handle_locked(&tm->obj, KTM_OBJ_TM, lpTransactionAttributes);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        HeapFree(GetProcessHeap(), 0, tm->nt_log_path);
        HeapFree(GetProcessHeap(), 0, tm);
        LeaveCriticalSection(&ktm_cs);
        if (nt_path.Buffer) RtlFreeUnicodeString(&nt_path);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    list_add_tail(&g_tms, &tm->tm_entry);
    LeaveCriticalSection(&ktm_cs);
    if (nt_path.Buffer) RtlFreeUnicodeString(&nt_path);
    SetLastError(ERROR_SUCCESS);
    return h;
}

HANDLE WINAPI OpenTransactionManager(LPWSTR LogFileName, ACCESS_MASK DesiredAccess, ULONG OpenOptions)
{
    UNICODE_STRING nt_path = { 0 };
    NTSTATUS st;
    struct ktm_tm *tm;
    HANDLE h = INVALID_HANDLE_VALUE;

    TRACE("(%s, 0x%lx, 0x%lx)\n", debugstr_w(LogFileName), DesiredAccess, OpenOptions);

    if (!LogFileName)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    st = RtlDosPathNameToNtPathName_U_WithStatus(LogFileName, &nt_path, NULL, NULL);
    if (st != STATUS_SUCCESS)
    {
        SetLastError(RtlNtStatusToDosError(st));
        return INVALID_HANDLE_VALUE;
    }
    if (!nt_path.Buffer || !nt_path.Length)
    {
        RtlFreeUnicodeString(&nt_path);
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    LIST_FOR_EACH_ENTRY(tm, &g_tms, struct ktm_tm, tm_entry)
    {
        if (tm->nt_log_path && !wcsicmp(tm->nt_log_path, nt_path.Buffer))
        {
            h = ktm_dup_object_handle_locked(&tm->obj);
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);
    RtlFreeUnicodeString(&nt_path);

    if (h == INVALID_HANDLE_VALUE)
        SetLastError(ERROR_FILE_NOT_FOUND);
    return h;
}

HANDLE WINAPI OpenTransactionManagerById(LPGUID TransactionManagerId, ACCESS_MASK DesiredAccess,
                                         ULONG OpenOptions)
{
    struct ktm_tm *tm;
    HANDLE h = INVALID_HANDLE_VALUE;

    TRACE("(%s, 0x%lx, 0x%lx)\n", debugstr_guid(TransactionManagerId), DesiredAccess, OpenOptions);

    if (!TransactionManagerId)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    LIST_FOR_EACH_ENTRY(tm, &g_tms, struct ktm_tm, tm_entry)
    {
        if (!tm->is_default_volatile && IsEqualGUID(&tm->id, TransactionManagerId))
        {
            h = ktm_dup_object_handle_locked(&tm->obj);
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);

    if (h == INVALID_HANDLE_VALUE)
        SetLastError(ERROR_TRANSACTIONMANAGER_NOT_FOUND);
    return h;
}

BOOL WINAPI RecoverTransactionManager(HANDLE TransactionManagerHandle)
{
    struct ktm_tm *tm;

    TRACE("(%p)\n", TransactionManagerHandle);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    tm = (struct ktm_tm *)ktm_lookup_locked(TransactionManagerHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    tm->recovered = TRUE;
    tm->online = TRUE;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RollforwardTransactionManager(HANDLE TransactionManagerHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_tm *tm;

    TRACE("(%p, %p)\n", TransactionManagerHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    tm = (struct ktm_tm *)ktm_lookup_locked(TransactionManagerHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    ktm_advance_clock_locked(tm, TmVirtualClock);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RenameTransactionManager(LPWSTR LogFileName, LPGUID ExistingTransactionManagerGuid)
{
    UNICODE_STRING nt_path = { 0 };
    NTSTATUS st;
    struct ktm_tm *tm;
    BOOL found = FALSE;

    TRACE("(%s, %s)\n", debugstr_w(LogFileName), debugstr_guid(ExistingTransactionManagerGuid));

    if (!LogFileName || !ExistingTransactionManagerGuid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    st = RtlDosPathNameToNtPathName_U_WithStatus(LogFileName, &nt_path, NULL, NULL);
    if (st != STATUS_SUCCESS)
    {
        SetLastError(RtlNtStatusToDosError(st));
        return FALSE;
    }
    if (!nt_path.Buffer || !nt_path.Length)
    {
        RtlFreeUnicodeString(&nt_path);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    LIST_FOR_EACH_ENTRY(tm, &g_tms, struct ktm_tm, tm_entry)
    {
        if (!tm->is_default_volatile && IsEqualGUID(&tm->id, ExistingTransactionManagerGuid))
        {
            WCHAR *copy = ktm_dup_wstr(nt_path.Buffer);
            if (!copy)
            {
                LeaveCriticalSection(&ktm_cs);
                RtlFreeUnicodeString(&nt_path);
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return FALSE;
            }
            HeapFree(GetProcessHeap(), 0, tm->nt_log_path);
            tm->nt_log_path = copy;
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);
    RtlFreeUnicodeString(&nt_path);

    if (!found)
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI GetTransactionManagerId(HANDLE TransactionManagerHandle, LPGUID TransactionManagerId)
{
    struct ktm_tm *tm;

    TRACE("(%p, %p)\n", TransactionManagerHandle, TransactionManagerId);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    tm = (struct ktm_tm *)ktm_lookup_locked(TransactionManagerHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!TransactionManagerId)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *TransactionManagerId = tm->id;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI GetCurrentClockTransactionManager(HANDLE TransactionManagerHandle,
                                              PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_tm *tm;

    TRACE("(%p, %p)\n", TransactionManagerHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    tm = (struct ktm_tm *)ktm_lookup_locked(TransactionManagerHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!TmVirtualClock)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    TmVirtualClock->QuadPart = tm->virtual_clock;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI PrivIsLogWritableTransactionManager(HANDLE TransactionManagerHandle)
{
    struct ktm_tm *tm;
    BOOL writable;

    TRACE("(%p)\n", TransactionManagerHandle);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    tm = (struct ktm_tm *)ktm_lookup_locked(TransactionManagerHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    writable = tm->online;
    LeaveCriticalSection(&ktm_cs);

    if (!writable)
    {
        SetLastError(ERROR_TRANSACTIONMANAGER_NOT_ONLINE);
        return FALSE;
    }
    return TRUE;
}

/* =========================================================================
 * Resource Manager APIs
 * ========================================================================= */

HANDLE WINAPI CreateResourceManager(LPSECURITY_ATTRIBUTES lpResourceManagerAttributes,
                                    LPGUID ResourceManagerId, DWORD CreateOptions,
                                    HANDLE TmHandle, LPWSTR Description)
{
    struct ktm_tm *tm;
    struct ktm_rm *rm;
    HANDLE h;

    TRACE("(%p, %s, 0x%lx, %p, %s)\n", lpResourceManagerAttributes, debugstr_guid(ResourceManagerId),
          CreateOptions, TmHandle, debugstr_w(Description));

    if (!ResourceManagerId || (CreateOptions & ~RESOURCE_MANAGER_MAXIMUM_OPTION) != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (Description && wcslen(Description) > MAX_RESOURCEMANAGER_DESCRIPTION_LENGTH)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tm = (struct ktm_tm *)ktm_lookup_locked(TmHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }

    if ((tm->create_options & TRANSACTION_MANAGER_VOLATILE) &&
        !(CreateOptions & RESOURCE_MANAGER_VOLATILE))
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    /* Check if RM with same GUID already exists on this TM */
    LIST_FOR_EACH_ENTRY(rm, &tm->rms, struct ktm_rm, tm_rm_entry)
    {
        if (IsEqualGUID(&rm->id, ResourceManagerId))
        {
            h = ktm_dup_object_handle_locked(&rm->obj);
            LeaveCriticalSection(&ktm_cs);
            if (h != INVALID_HANDLE_VALUE) SetLastError(ERROR_ALREADY_EXISTS);
            return h;
        }
    }

    rm = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rm));
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    rm->tm = tm;
    rm->id = *ResourceManagerId;
    rm->create_options = CreateOptions;
    if (Description)
        lstrcpynW(rm->description, Description, ARRAY_SIZE(rm->description));
    rm->notif_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    list_init(&rm->notif_queue);
    list_init(&rm->async_waiters);
    list_init(&rm->enlistments);
    list_init(&rm->protocols);

    if (!rm->notif_event)
    {
        DWORD err = GetLastError();
        HeapFree(GetProcessHeap(), 0, rm);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    h = ktm_alloc_object_handle_locked(&rm->obj, KTM_OBJ_RM, lpResourceManagerAttributes);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        CloseHandle(rm->notif_event);
        HeapFree(GetProcessHeap(), 0, rm);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    tm->obj.internal_refs++;
    list_add_tail(&tm->rms, &rm->tm_rm_entry);
    LeaveCriticalSection(&ktm_cs);
    SetLastError(ERROR_SUCCESS);
    return h;
}

HANDLE WINAPI OpenResourceManager(DWORD dwDesiredAccess, HANDLE TmHandle, LPGUID ResourceManagerId)
{
    struct ktm_tm *tm;
    struct ktm_rm *rm;
    HANDLE h = INVALID_HANDLE_VALUE;

    TRACE("(0x%lx, %p, %s)\n", dwDesiredAccess, TmHandle, debugstr_guid(ResourceManagerId));

    if (!ResourceManagerId)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tm = (struct ktm_tm *)ktm_lookup_locked(TmHandle, KTM_OBJ_TM);
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }

    LIST_FOR_EACH_ENTRY(rm, &tm->rms, struct ktm_rm, tm_rm_entry)
    {
        if (IsEqualGUID(&rm->id, ResourceManagerId))
        {
            h = ktm_dup_object_handle_locked(&rm->obj);
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);

    if (h == INVALID_HANDLE_VALUE)
        SetLastError(ERROR_RESOURCEMANAGER_NOT_FOUND);
    return h;
}

BOOL WINAPI RecoverResourceManager(HANDLE ResourceManagerHandle)
{
    struct ktm_rm *rm;

    TRACE("(%p)\n", ResourceManagerHandle);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    rm->recovered = TRUE;
    rm_post_notification_locked(rm, NULL, TRANSACTION_NOTIFY_LAST_RECOVER, NULL, 0);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI SetResourceManagerCompletionPort(HANDLE ResourceManagerHandle,
                                             HANDLE IoCompletionPortHandle,
                                             ULONG_PTR CompletionKey)
{
    HANDLE dup_iocp = NULL;
    struct ktm_rm *rm;

    TRACE("(%p, %p, %Ix)\n", ResourceManagerHandle, IoCompletionPortHandle, CompletionKey);

    if (!IoCompletionPortHandle || IoCompletionPortHandle == INVALID_HANDLE_VALUE ||
        !DuplicateHandle(GetCurrentProcess(), IoCompletionPortHandle, GetCurrentProcess(),
                         &dup_iocp, 0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        CloseHandle(dup_iocp);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (rm->iocp) CloseHandle(rm->iocp);
    rm->iocp = dup_iocp;
    rm->completion_key = CompletionKey;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

static BOOL dequeue_notification_locked(struct ktm_rm *rm, PTRANSACTION_NOTIFICATION out_buf,
                                        ULONG buf_len, PULONG ret_len, DWORD *out_err)
{
    struct ktm_notif *n;
    ULONG req_sz;

    if (list_empty(&rm->notif_queue))
    {
        *out_err = WAIT_TIMEOUT;
        return FALSE;
    }

    n = LIST_ENTRY(list_head(&rm->notif_queue), struct ktm_notif, entry);
    req_sz = sizeof(TRANSACTION_NOTIFICATION) + n->arg_len;
    if (ret_len) *ret_len = req_sz;

    if (buf_len < req_sz)
    {
        *out_err = ERROR_INSUFFICIENT_BUFFER;
        return FALSE;
    }

    list_remove(&n->entry);
    if (list_empty(&rm->notif_queue) && rm->notif_event)
        ResetEvent(rm->notif_event);

    out_buf->TransactionKey = n->key;
    out_buf->TransactionNotification = n->mask;
    out_buf->TmVirtualClock = n->tm_clock;
    out_buf->ArgumentLength = n->arg_len;
    if (n->arg_len && n->arg_data)
        memcpy(out_buf + 1, n->arg_data, n->arg_len);

    HeapFree(GetProcessHeap(), 0, n->arg_data);
    HeapFree(GetProcessHeap(), 0, n);
    *out_err = ERROR_SUCCESS;
    return TRUE;
}

BOOL WINAPI GetNotificationResourceManager(HANDLE ResourceManagerHandle,
                                           PTRANSACTION_NOTIFICATION TransactionNotification,
                                           ULONG NotificationLength, DWORD dwMilliseconds,
                                           PULONG ReturnLength)
{
    struct ktm_rm *rm;
    HANDLE notif_event;
    ULONGLONG start_ms = GetTickCount64();
    DWORD err = ERROR_SUCCESS;

    TRACE("(%p, %p, %lu, %lu, %p)\n", ResourceManagerHandle, TransactionNotification,
          NotificationLength, dwMilliseconds, ReturnLength);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (!TransactionNotification || NotificationLength < sizeof(TRANSACTION_NOTIFICATION))
    {
        if (TransactionNotification && ReturnLength)
            *ReturnLength = sizeof(TRANSACTION_NOTIFICATION);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(TransactionNotification ? ERROR_INSUFFICIENT_BUFFER : ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    rm->obj.internal_refs++;
    notif_event = rm->notif_event;

    for (;;)
    {
        if (dequeue_notification_locked(rm, TransactionNotification, NotificationLength, ReturnLength, &err))
        {
            rm->obj.internal_refs--;
            LeaveCriticalSection(&ktm_cs);
            return TRUE;
        }
        if (err == ERROR_INSUFFICIENT_BUFFER)
        {
            rm->obj.internal_refs--;
            LeaveCriticalSection(&ktm_cs);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        if (dwMilliseconds == 0)
        {
            rm->obj.internal_refs--;
            LeaveCriticalSection(&ktm_cs);
            SetLastError(WAIT_TIMEOUT);
            return FALSE;
        }
        else
        {
            DWORD wait_slice;
            if (dwMilliseconds == INFINITE)
            {
                wait_slice = 25;
            }
            else
            {
                ULONGLONG elapsed = GetTickCount64() - start_ms;
                if (elapsed >= dwMilliseconds)
                {
                    rm->obj.internal_refs--;
                    LeaveCriticalSection(&ktm_cs);
                    SetLastError(WAIT_TIMEOUT);
                    return FALSE;
                }
                wait_slice = (DWORD)min((ULONGLONG)25, (ULONGLONG)dwMilliseconds - elapsed);
            }

            LeaveCriticalSection(&ktm_cs);
            WaitForSingleObject(notif_event, wait_slice);
            EnterCriticalSection(&ktm_cs);
            ktm_sweep_locked();
        }
    }
}

BOOL WINAPI GetNotificationResourceManagerAsync(HANDLE ResourceManagerHandle,
                                                PTRANSACTION_NOTIFICATION TransactionNotification,
                                                ULONG TransactionNotificationLength,
                                                PULONG ReturnLength, LPOVERLAPPED lpOverlapped)
{
    struct ktm_rm *rm;
    struct ktm_async_waiter *w;
    DWORD err = ERROR_SUCCESS;
    ULONG written = 0;

    TRACE("(%p, %p, %lu, %p, %p)\n", ResourceManagerHandle, TransactionNotification,
          TransactionNotificationLength, ReturnLength, lpOverlapped);

    if (!lpOverlapped)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (!TransactionNotification || TransactionNotificationLength < sizeof(TRANSACTION_NOTIFICATION))
    {
        if (TransactionNotification && ReturnLength)
            *ReturnLength = sizeof(TRANSACTION_NOTIFICATION);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(TransactionNotification ? ERROR_INSUFFICIENT_BUFFER : ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!list_empty(&rm->notif_queue))
    {
        if (dequeue_notification_locked(rm, TransactionNotification, TransactionNotificationLength,
                                        &written, &err))
        {
            if (ReturnLength) *ReturnLength = written;
            lpOverlapped->Internal = STATUS_SUCCESS;
            lpOverlapped->InternalHigh = written;
            if (lpOverlapped->hEvent)
                SetEvent((HANDLE)((ULONG_PTR)lpOverlapped->hEvent & ~(ULONG_PTR)1));
            if (rm->iocp && (((ULONG_PTR)lpOverlapped->hEvent & 1) == 0))
                PostQueuedCompletionStatus(rm->iocp, written, rm->completion_key, lpOverlapped);
            LeaveCriticalSection(&ktm_cs);
            return TRUE;
        }
        if (ReturnLength) *ReturnLength = written;
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return FALSE;
    }

    w = HeapAlloc(GetProcessHeap(), 0, sizeof(*w));
    if (!w)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (lpOverlapped->hEvent)
        ResetEvent((HANDLE)((ULONG_PTR)lpOverlapped->hEvent & ~(ULONG_PTR)1));
    lpOverlapped->Internal = STATUS_PENDING;
    lpOverlapped->InternalHigh = 0;

    w->buf = TransactionNotification;
    w->buf_len = TransactionNotificationLength;
    w->return_length = ReturnLength;
    w->ov = lpOverlapped;
    list_add_tail(&rm->async_waiters, &w->entry);
    ktm_ensure_sweep_timer_locked();

    LeaveCriticalSection(&ktm_cs);
    SetLastError(ERROR_IO_PENDING);
    return FALSE;
}

/* =========================================================================
 * Transaction APIs
 * ========================================================================= */

static HANDLE create_transaction_internal(LPSECURITY_ATTRIBUTES lpTransactionAttributes,
                                          LPGUID UOW, DWORD CreateOptions, DWORD IsolationLevel,
                                          DWORD IsolationFlags, DWORD Timeout, LPWSTR Description)
{
    struct ktm_tm *tm;
    struct ktm_tx *tx;
    HANDLE h;
    SIZE_T desc_len = 0;

    if ((CreateOptions & ~TRANSACTION_MAXIMUM_OPTION) != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (Description)
    {
        while (desc_len < MAX_TRANSACTION_DESCRIPTION_LENGTH && Description[desc_len])
            desc_len++;
        if (desc_len >= MAX_TRANSACTION_DESCRIPTION_LENGTH)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return INVALID_HANDLE_VALUE;
        }
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tm = ktm_get_default_tm_locked();
    if (!tm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    tx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tx));
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    tx->tm = tm;
    if (UOW)
        tx->id = *UOW;
    else
        UuidCreate(&tx->id);
    tx->create_options = CreateOptions;
    tx->isolation_level = IsolationLevel;
    tx->isolation_flags = IsolationFlags;
    if (Timeout == 0 || Timeout == INFINITE)
    {
        tx->timeout_ms = INFINITE;
        tx->deadline_ms = 0;
    }
    else
    {
        tx->timeout_ms = Timeout;
        tx->deadline_ms = GetTickCount64() + Timeout;
    }
    if (Description && desc_len)
        memcpy(tx->description, Description, desc_len * sizeof(WCHAR));
    tx->description[desc_len] = 0;
    tx->state = TX_ACTIVE;
    tx->outcome = TransactionOutcomeUndetermined;
    tx->done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    list_init(&tx->enlistments);

    if (!tx->done_event)
    {
        DWORD err = GetLastError();
        HeapFree(GetProcessHeap(), 0, tx);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    h = ktm_alloc_object_handle_locked(&tx->obj, KTM_OBJ_TX, lpTransactionAttributes);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        CloseHandle(tx->done_event);
        HeapFree(GetProcessHeap(), 0, tx);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    tm->obj.internal_refs++;
    list_add_tail(&g_txs, &tx->tx_entry);
    if (tx->deadline_ms != 0)
        ktm_ensure_sweep_timer_locked();

    LeaveCriticalSection(&ktm_cs);
    SetLastError(ERROR_SUCCESS);
    return h;
}

HANDLE WINAPI CreateTransaction(LPSECURITY_ATTRIBUTES lpTransactionAttributes, LPGUID UOW,
                                DWORD CreateOptions, DWORD IsolationLevel, DWORD IsolationFlags,
                                DWORD Timeout, LPWSTR Description)
{
    TRACE("(%p, %s, 0x%lx, %lu, 0x%lx, %lu, %s)\n", lpTransactionAttributes, debugstr_guid(UOW),
          CreateOptions, IsolationLevel, IsolationFlags, Timeout, debugstr_w(Description));

    if (UOW != NULL)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    return create_transaction_internal(lpTransactionAttributes, NULL, CreateOptions,
                                       IsolationLevel, IsolationFlags, Timeout, Description);
}

HANDLE WINAPI PrivCreateTransaction(LPSECURITY_ATTRIBUTES lpTransactionAttributes, LPGUID UOW,
                                    DWORD CreateOptions, DWORD IsolationLevel, DWORD IsolationFlags,
                                    DWORD Timeout, LPWSTR Description)
{
    TRACE("(%p, %s, 0x%lx, %lu, 0x%lx, %lu, %s)\n", lpTransactionAttributes, debugstr_guid(UOW),
          CreateOptions, IsolationLevel, IsolationFlags, Timeout, debugstr_w(Description));

    return create_transaction_internal(lpTransactionAttributes, UOW, CreateOptions,
                                       IsolationLevel, IsolationFlags, Timeout, Description);
}

HANDLE WINAPI OpenTransaction(DWORD dwDesiredAccess, LPGUID TransactionId)
{
    struct ktm_tx *tx;
    HANDLE h = INVALID_HANDLE_VALUE;

    TRACE("(0x%lx, %s)\n", dwDesiredAccess, debugstr_guid(TransactionId));

    if (!TransactionId)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    LIST_FOR_EACH_ENTRY(tx, &g_txs, struct ktm_tx, tx_entry)
    {
        if (IsEqualGUID(&tx->id, TransactionId))
        {
            h = ktm_dup_object_handle_locked(&tx->obj);
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);

    if (h == INVALID_HANDLE_VALUE)
        SetLastError(ERROR_TRANSACTION_NOT_FOUND);
    return h;
}

BOOL WINAPI GetTransactionId(HANDLE TransactionHandle, LPGUID TransactionId)
{
    struct ktm_tx *tx;

    TRACE("(%p, %p)\n", TransactionHandle, TransactionId);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!TransactionId)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *TransactionId = tx->id;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI GetTransactionInformation(HANDLE TransactionHandle, PDWORD Outcome,
                                      PDWORD IsolationLevel, PDWORD IsolationFlags,
                                      PDWORD Timeout, DWORD BufferLength, LPWSTR Description)
{
    struct ktm_tx *tx;
    SIZE_T desc_chars;

    TRACE("(%p, %p, %p, %p, %p, %lu, %p)\n", TransactionHandle, Outcome, IsolationLevel,
          IsolationFlags, Timeout, BufferLength, Description);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (Outcome) *Outcome = tx->outcome;
    if (IsolationLevel) *IsolationLevel = tx->isolation_level;
    if (IsolationFlags) *IsolationFlags = tx->isolation_flags;
    if (Timeout) *Timeout = tx->timeout_ms;

    if (Description)
    {
        desc_chars = wcslen(tx->description);
        if (BufferLength < desc_chars + 1)
        {
            LeaveCriticalSection(&ktm_cs);
            SetLastError(ERROR_MORE_DATA);
            return FALSE;
        }
        memcpy(Description, tx->description, (desc_chars + 1) * sizeof(WCHAR));
    }

    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI SetTransactionInformation(HANDLE TransactionHandle, DWORD IsolationLevel,
                                      DWORD IsolationFlags, DWORD Timeout, LPWSTR Description)
{
    struct ktm_tx *tx;
    SIZE_T desc_len = 0;

    TRACE("(%p, %lu, 0x%lx, %lu, %p)\n", TransactionHandle, IsolationLevel, IsolationFlags,
          Timeout, Description);

    /* Validate Description BEFORE checking handle (StrSafe 64-WCHAR limit -> E_INVALIDARG) */
    if (Description)
    {
        while (desc_len < MAX_TRANSACTION_DESCRIPTION_LENGTH && Description[desc_len])
            desc_len++;
        if (desc_len >= MAX_TRANSACTION_DESCRIPTION_LENGTH)
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (tx->state == TX_COMMITTED || tx->state == TX_COMMITTING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return FALSE;
    }
    if (tx->state == TX_ROLLED_BACK || tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return FALSE;
    }

    tx->isolation_level = IsolationLevel;
    tx->isolation_flags = IsolationFlags;
    if (Timeout == 0 || Timeout == INFINITE)
    {
        tx->timeout_ms = INFINITE;
        tx->deadline_ms = 0;
    }
    else
    {
        tx->timeout_ms = Timeout;
        tx->deadline_ms = GetTickCount64() + Timeout;
        ktm_ensure_sweep_timer_locked();
    }
    if (Description)
    {
        if (desc_len) memcpy(tx->description, Description, desc_len * sizeof(WCHAR));
        tx->description[desc_len] = 0;
    }

    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

static BOOL commit_transaction_internal(HANDLE TransactionHandle, BOOL wait)
{
    struct ktm_tx *tx;
    HANDLE done_event;
    TRANSACTION_OUTCOME outcome;

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (tx->state == TX_COMMITTED)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return FALSE;
    }
    if (tx->state == TX_ROLLED_BACK || tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return FALSE;
    }
    if (tx->state != TX_ACTIVE)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_NOT_ACTIVE);
        return FALSE;
    }

    tx_initiate_commit_locked(tx);

    if (!wait || tx->state == TX_COMMITTED)
    {
        LeaveCriticalSection(&ktm_cs);
        return TRUE;
    }

    tx->obj.internal_refs++;
    done_event = tx->done_event;

    while (tx->state != TX_COMMITTED && tx->state != TX_ROLLED_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        WaitForSingleObject(done_event, 25);
        EnterCriticalSection(&ktm_cs);
        ktm_sweep_locked();
    }

    outcome = tx->outcome;
    tx->obj.internal_refs--;
    LeaveCriticalSection(&ktm_cs);

    if (outcome == TransactionOutcomeCommitted)
        return TRUE;

    SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
    return FALSE;
}

BOOL WINAPI CommitTransaction(HANDLE TransactionHandle)
{
    TRACE("(%p)\n", TransactionHandle);
    return commit_transaction_internal(TransactionHandle, TRUE);
}

BOOL WINAPI CommitTransactionAsync(HANDLE TransactionHandle)
{
    TRACE("(%p)\n", TransactionHandle);
    return commit_transaction_internal(TransactionHandle, FALSE);
}

static BOOL rollback_transaction_internal(HANDLE TransactionHandle, BOOL wait)
{
    struct ktm_tx *tx;
    HANDLE done_event;

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (tx->state == TX_COMMITTED || tx->state == TX_COMMITTING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return FALSE;
    }
    if (tx->state == TX_ROLLED_BACK || tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return FALSE;
    }

    tx_initiate_rollback_locked(tx, NULL);

    if (!wait || tx->state == TX_ROLLED_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        return TRUE;
    }

    tx->obj.internal_refs++;
    done_event = tx->done_event;

    while (tx->state != TX_ROLLED_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        WaitForSingleObject(done_event, 25);
        EnterCriticalSection(&ktm_cs);
        ktm_sweep_locked();
    }

    tx->obj.internal_refs--;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RollbackTransaction(HANDLE TransactionHandle)
{
    TRACE("(%p)\n", TransactionHandle);
    return rollback_transaction_internal(TransactionHandle, TRUE);
}

BOOL WINAPI RollbackTransactionAsync(HANDLE TransactionHandle)
{
    TRACE("(%p)\n", TransactionHandle);
    return rollback_transaction_internal(TransactionHandle, FALSE);
}

/* =========================================================================
 * Enlistment APIs
 * ========================================================================= */

HANDLE WINAPI CreateEnlistment(LPSECURITY_ATTRIBUTES lpEnlistmentAttributes,
                               HANDLE ResourceManagerHandle, HANDLE TransactionHandle,
                               NOTIFICATION_MASK NotificationMask, DWORD CreateOptions,
                               PVOID EnlistmentKey)
{
    struct ktm_rm *rm;
    struct ktm_tx *tx;
    struct ktm_en *en;
    HANDLE h;

    TRACE("(%p, %p, %p, 0x%lx, 0x%lx, %p)\n", lpEnlistmentAttributes, ResourceManagerHandle,
          TransactionHandle, NotificationMask, CreateOptions, EnlistmentKey);

    if ((CreateOptions & ~ENLISTMENT_MAXIMUM_OPTION) != 0 ||
        NotificationMask == 0 || (NotificationMask & ~0x7FFFFFFFu) != 0)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    tx = (struct ktm_tx *)ktm_lookup_locked(TransactionHandle, KTM_OBJ_TX);
    if (!rm || !tx)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }

    if (tx->state == TX_COMMITTED || tx->state == TX_COMMITTING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return INVALID_HANDLE_VALUE;
    }
    if (tx->state == TX_ROLLED_BACK || tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return INVALID_HANDLE_VALUE;
    }
    if (tx->state != TX_ACTIVE)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_NOT_ACTIVE);
        return INVALID_HANDLE_VALUE;
    }

    if ((CreateOptions & ENLISTMENT_SUPERIOR) && tx->superior_en != NULL)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_SUPERIOR_EXISTS);
        return INVALID_HANDLE_VALUE;
    }

    en = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*en));
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    UuidCreate(&en->id);
    en->tx = tx;
    en->rm = rm;
    en->mask = NotificationMask;
    en->create_options = CreateOptions;
    en->is_superior = (CreateOptions & ENLISTMENT_SUPERIOR) != 0;
    en->key = EnlistmentKey;
    en->state = EN_ACTIVE;

    h = ktm_alloc_object_handle_locked(&en->obj, KTM_OBJ_EN, lpEnlistmentAttributes);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        HeapFree(GetProcessHeap(), 0, en);
        LeaveCriticalSection(&ktm_cs);
        SetLastError(err);
        return INVALID_HANDLE_VALUE;
    }

    tx->obj.internal_refs++;
    rm->obj.internal_refs++;
    list_add_tail(&tx->enlistments, &en->tx_en_entry);
    list_add_tail(&rm->enlistments, &en->rm_en_entry);
    if (en->is_superior) tx->superior_en = en;

    LeaveCriticalSection(&ktm_cs);
    SetLastError(ERROR_SUCCESS);
    return h;
}

HANDLE WINAPI OpenEnlistment(DWORD dwDesiredAccess, HANDLE ResourceManagerHandle, LPGUID EnlistmentId)
{
    struct ktm_rm *rm;
    struct ktm_en *en;
    HANDLE h = INVALID_HANDLE_VALUE;

    TRACE("(0x%lx, %p, %s)\n", dwDesiredAccess, ResourceManagerHandle, debugstr_guid(EnlistmentId));

    if (!EnlistmentId)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }

    LIST_FOR_EACH_ENTRY(en, &rm->enlistments, struct ktm_en, rm_en_entry)
    {
        if (IsEqualGUID(&en->id, EnlistmentId))
        {
            h = ktm_dup_object_handle_locked(&en->obj);
            break;
        }
    }
    LeaveCriticalSection(&ktm_cs);

    if (h == INVALID_HANDLE_VALUE)
        SetLastError(ERROR_ENLISTMENT_NOT_FOUND);
    return h;
}

BOOL WINAPI GetEnlistmentId(HANDLE EnlistmentHandle, LPGUID EnlistmentId)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, EnlistmentId);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!EnlistmentId)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *EnlistmentId = en->id;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI SetEnlistmentRecoveryInformation(HANDLE EnlistmentHandle, ULONG BufferSize, PVOID Buffer)
{
    struct ktm_en *en;
    BYTE *copy = NULL;

    TRACE("(%p, %lu, %p)\n", EnlistmentHandle, BufferSize, Buffer);

    if (BufferSize > 0 && !Buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (BufferSize > 0)
    {
        copy = HeapAlloc(GetProcessHeap(), 0, BufferSize);
        if (!copy)
        {
            LeaveCriticalSection(&ktm_cs);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        memcpy(copy, Buffer, BufferSize);
    }

    HeapFree(GetProcessHeap(), 0, en->recovery_data);
    en->recovery_data = copy;
    en->recovery_len = BufferSize;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI GetEnlistmentRecoveryInformation(HANDLE EnlistmentHandle, ULONG BufferSize,
                                             PVOID Buffer, PULONG BufferUsed)
{
    struct ktm_en *en;

    TRACE("(%p, %lu, %p, %p)\n", EnlistmentHandle, BufferSize, Buffer, BufferUsed);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (BufferUsed) *BufferUsed = en->recovery_len;

    if (BufferSize < en->recovery_len)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    if (en->recovery_len > 0 && !Buffer)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (en->recovery_len > 0)
        memcpy(Buffer, en->recovery_data, en->recovery_len);

    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RecoverEnlistment(HANDLE EnlistmentHandle, PVOID EnlistmentKey)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, EnlistmentKey);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    en->key = EnlistmentKey;
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

/* =========================================================================
 * Subordinate Enlistment Response APIs
 * ========================================================================= */

BOOL WINAPI PrePrepareComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (en->state != EN_PREPREPARING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->state = EN_PREPREPARED;
    tx_check_preprepare_barrier_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI PrepareComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (en->state != EN_PREPARING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->state = EN_PREPARED;
    tx_check_prepare_barrier_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI CommitComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (en->state != EN_COMMITTING && en->state != EN_SINGLE_PHASE)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->state = EN_COMMITTED;
    tx_check_commit_barrier_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RollbackComplete(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (en->state != EN_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->state = EN_ROLLED_BACK;
    tx_check_rollback_barrier_locked(en->tx, en->tx->superior_en != NULL &&
                                     en->tx->superior_en->state == EN_ROLLED_BACK);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI ReadOnlyEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;
    enum en_state prev_state;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    prev_state = en->state;
    if (prev_state != EN_ACTIVE && prev_state != EN_PREPREPARING &&
        prev_state != EN_PREPREPARED && prev_state != EN_PREPARING &&
        prev_state != EN_SINGLE_PHASE)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->state = EN_READONLY;

    if (en->tx->state == TX_SINGLE_PHASE)
        tx_check_commit_barrier_locked(en->tx);
    else if (en->tx->state == TX_PREPREPARING)
        tx_check_preprepare_barrier_locked(en->tx);
    else if (en->tx->state == TX_PREPARING)
        tx_check_prepare_barrier_locked(en->tx);

    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI SinglePhaseReject(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (en->state != EN_SINGLE_PHASE || en->tx->state != TX_SINGLE_PHASE)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    en->tx->state = TX_PREPARING;
    if (en->mask & TRANSACTION_NOTIFY_PREPARE)
    {
        en->state = EN_PREPARING;
        rm_post_notification_locked(en->rm, en->key, TRANSACTION_NOTIFY_PREPARE, NULL, 0);
    }
    else
    {
        en->state = EN_PREPARED;
        tx_check_prepare_barrier_locked(en->tx);
    }

    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

/* =========================================================================
 * Superior Enlistment & RM-Initiated Phase APIs
 * ========================================================================= */

BOOL WINAPI PrePrepareEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!en->is_superior)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_ENLISTMENT_NOT_SUPERIOR);
        return FALSE;
    }
    if (en->tx->state != TX_ACTIVE && en->tx->state != TX_SUPERIOR_COMMIT_REQUESTED)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    tx_advance_to_preprepare_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI PrepareEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!en->is_superior)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_ENLISTMENT_NOT_SUPERIOR);
        return FALSE;
    }
    if (en->tx->state != TX_ACTIVE && en->tx->state != TX_SUPERIOR_COMMIT_REQUESTED &&
        en->tx->state != TX_PREPREPARING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    tx_advance_to_prepare_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI CommitEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!en->is_superior)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_ENLISTMENT_NOT_SUPERIOR);
        return FALSE;
    }
    if (en->tx->state == TX_COMMITTED || en->tx->state == TX_COMMITTING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return FALSE;
    }
    if (en->tx->state == TX_ROLLED_BACK || en->tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    tx_advance_to_commit_locked(en->tx);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI RollbackEnlistment(HANDLE EnlistmentHandle, PLARGE_INTEGER TmVirtualClock)
{
    struct ktm_en *en;

    TRACE("(%p, %p)\n", EnlistmentHandle, TmVirtualClock);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    en = (struct ktm_en *)ktm_lookup_locked(EnlistmentHandle, KTM_OBJ_EN);
    if (!en)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (en->tx->state == TX_COMMITTED || en->tx->state == TX_COMMITTING)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_COMMITTED);
        return FALSE;
    }
    if (en->tx->state == TX_ROLLED_BACK || en->tx->state == TX_ROLLING_BACK)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_TRANSACTION_ALREADY_ABORTED);
        return FALSE;
    }

    ktm_advance_clock_locked(en->rm->tm, TmVirtualClock);
    tx_initiate_rollback_locked(en->tx, en);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

/* =========================================================================
 * Private Propagation Exports
 * ========================================================================= */

BOOL WINAPI PrivRegisterProtocolAddressInformation(HANDLE ResourceManager,
                                                   PCRM_PROTOCOL_ID ProtocolId,
                                                   ULONG ProtocolInformationSize,
                                                   PVOID ProtocolInformation,
                                                   DWORD CreateOptions)
{
    struct ktm_rm *rm;
    struct ktm_protocol_reg *p;

    TRACE("(%p, %s, %lu, %p, 0x%lx)\n", ResourceManager, debugstr_guid(ProtocolId),
          ProtocolInformationSize, ProtocolInformation, CreateOptions);

    if (!ProtocolId || (CreateOptions & ~CRM_PROTOCOL_MAXIMUM_OPTION) != 0 ||
        (ProtocolInformationSize > 0 && !ProtocolInformation))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();

    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManager, KTM_OBJ_RM);
    if (!rm)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    LIST_FOR_EACH_ENTRY(p, &rm->protocols, struct ktm_protocol_reg, entry)
    {
        if (IsEqualGUID(&p->id, ProtocolId))
        {
            LeaveCriticalSection(&ktm_cs);
            SetLastError(ERROR_CRM_PROTOCOL_ALREADY_EXISTS);
            return FALSE;
        }
    }

    p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*p));
    if (!p)
    {
        LeaveCriticalSection(&ktm_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    p->id = *ProtocolId;
    p->options = CreateOptions;
    p->info_size = ProtocolInformationSize;
    if (ProtocolInformationSize > 0)
    {
        p->info_data = HeapAlloc(GetProcessHeap(), 0, ProtocolInformationSize);
        if (!p->info_data)
        {
            HeapFree(GetProcessHeap(), 0, p);
            LeaveCriticalSection(&ktm_cs);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        memcpy(p->info_data, ProtocolInformation, ProtocolInformationSize);
    }
    list_add_tail(&rm->protocols, &p->entry);
    LeaveCriticalSection(&ktm_cs);
    return TRUE;
}

BOOL WINAPI PrivPropagationComplete(HANDLE ResourceManagerHandle, ULONG RequestCookie,
                                    ULONG BufferLength, PVOID Buffer)
{
    struct ktm_rm *rm;

    TRACE("(%p, %lu, %lu, %p)\n", ResourceManagerHandle, RequestCookie, BufferLength, Buffer);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    LeaveCriticalSection(&ktm_cs);

    if (!rm)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
    return FALSE;
}

BOOL WINAPI PrivPropagationFailed(HANDLE ResourceManagerHandle, ULONG RequestCookie)
{
    struct ktm_rm *rm;

    TRACE("(%p, %lu)\n", ResourceManagerHandle, RequestCookie);

    EnterCriticalSection(&ktm_cs);
    ktm_sweep_locked();
    rm = (struct ktm_rm *)ktm_lookup_locked(ResourceManagerHandle, KTM_OBJ_RM);
    LeaveCriticalSection(&ktm_cs);

    if (!rm)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_TRANSACTION_REQUEST_NOT_VALID);
    return FALSE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            HANDLE timer = NULL;
            EnterCriticalSection(&ktm_cs);
            timer = g_sweep_timer;
            g_sweep_timer = NULL;
            LeaveCriticalSection(&ktm_cs);
            if (timer) DeleteTimerQueueTimer(NULL, timer, INVALID_HANDLE_VALUE);
        }
        break;
    }
    return TRUE;
}
