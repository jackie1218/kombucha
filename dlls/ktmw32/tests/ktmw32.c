/*
 * Conformance tests for ktmw32.dll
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

#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "rpc.h"
#include "ktmtypes.h"
#include "ktmw32.h"
#include "wine/test.h"

static HANDLE (WINAPI *pPrivCreateTransaction)(LPSECURITY_ATTRIBUTES, LPGUID, DWORD, DWORD, DWORD, DWORD, LPWSTR);
static BOOL   (WINAPI *pPrivIsLogWritableTransactionManager)(HANDLE);
static BOOL   (WINAPI *pPrivPropagationComplete)(HANDLE, ULONG, ULONG, PVOID);
static BOOL   (WINAPI *pPrivPropagationFailed)(HANDLE, ULONG);
static BOOL   (WINAPI *pPrivRegisterProtocolAddressInformation)(HANDLE, PCRM_PROTOCOL_ID, ULONG, PVOID, DWORD);

static void test_exports(void)
{
    static const char *exports[] =
    {
        "CommitComplete",
        "CommitEnlistment",
        "CommitTransaction",
        "CommitTransactionAsync",
        "CreateEnlistment",
        "CreateResourceManager",
        "CreateTransaction",
        "CreateTransactionManager",
        "GetCurrentClockTransactionManager",
        "GetEnlistmentId",
        "GetEnlistmentRecoveryInformation",
        "GetNotificationResourceManager",
        "GetNotificationResourceManagerAsync",
        "GetTransactionId",
        "GetTransactionInformation",
        "GetTransactionManagerId",
        "OpenEnlistment",
        "OpenResourceManager",
        "OpenTransaction",
        "OpenTransactionManager",
        "OpenTransactionManagerById",
        "PrePrepareComplete",
        "PrePrepareEnlistment",
        "PrepareComplete",
        "PrepareEnlistment",
        "PrivCreateTransaction",
        "PrivIsLogWritableTransactionManager",
        "PrivPropagationComplete",
        "PrivPropagationFailed",
        "PrivRegisterProtocolAddressInformation",
        "ReadOnlyEnlistment",
        "RecoverEnlistment",
        "RecoverResourceManager",
        "RecoverTransactionManager",
        "RenameTransactionManager",
        "RollbackComplete",
        "RollbackEnlistment",
        "RollbackTransaction",
        "RollbackTransactionAsync",
        "RollforwardTransactionManager",
        "SetEnlistmentRecoveryInformation",
        "SetResourceManagerCompletionPort",
        "SetTransactionInformation",
        "SinglePhaseReject",
    };
    HMODULE hktm = LoadLibraryA("ktmw32.dll");
    DWORD i;

    ok(hktm != NULL, "Failed to load ktmw32.dll: %lu\n", GetLastError());
    ok(ARRAY_SIZE(exports) == 44, "expected 44 exports\n");
    if (!hktm) return;

    for (i = 0; i < ARRAY_SIZE(exports); i++)
        ok(GetProcAddress(hktm, exports[i]) != NULL, "missing export %s\n", exports[i]);

    pPrivCreateTransaction = (void *)GetProcAddress(hktm, "PrivCreateTransaction");
    pPrivIsLogWritableTransactionManager = (void *)GetProcAddress(hktm, "PrivIsLogWritableTransactionManager");
    pPrivPropagationComplete = (void *)GetProcAddress(hktm, "PrivPropagationComplete");
    pPrivPropagationFailed = (void *)GetProcAddress(hktm, "PrivPropagationFailed");
    pPrivRegisterProtocolAddressInformation = (void *)GetProcAddress(hktm, "PrivRegisterProtocolAddressInformation");

    FreeLibrary(hktm);
}

static void test_transaction_lifecycle_and_validation(void)
{
    GUID uow, got_id;
    HANDLE htx, htx_open, htx_dup = NULL;
    DWORD outcome = 0, iso_lvl = 0, iso_flags = 0, timeout = 0;
    WCHAR desc[128], long_desc[65];
    BOOL ret;
    int i;

    UuidCreate(&uow);

    /* CreateTransaction rejects non-NULL UOW */
    SetLastError(0xdeadbeef);
    htx = CreateTransaction(NULL, &uow, 0, 0, 0, 0, NULL);
    ok(htx == INVALID_HANDLE_VALUE, "CreateTransaction with UOW should fail\n");
    ok(GetLastError() == ERROR_INVALID_PARAMETER, "got error %lu\n", GetLastError());

    /* PrivCreateTransaction accepts custom UOW */
    SetLastError(0xdeadbeef);
    htx = pPrivCreateTransaction(NULL, &uow, 0, 0, 0, 5000, (WCHAR *)L"priv-tx");
    ok(htx != INVALID_HANDLE_VALUE, "PrivCreateTransaction failed: %lu\n", GetLastError());
    ok(GetLastError() == ERROR_SUCCESS, "PrivCreateTransaction LastError=%lu\n", GetLastError());
    ok(GetTransactionId(htx, &got_id), "GetTransactionId failed\n");
    ok(IsEqualGUID(&uow, &got_id), "PrivCreateTransaction UOW mismatch\n");
    ok(GetTransactionInformation(htx, &outcome, NULL, NULL, &timeout, 0, NULL), "GetTxInfo failed\n");
    ok(outcome == TransactionOutcomeUndetermined && timeout == 5000,
       "outcome=%lu timeout=%lu\n", outcome, timeout);
    ok(CloseHandle(htx), "CloseHandle(priv tx) failed\n");

    /* Standard CreateTransaction with Timeout=0 -> INFINITE */
    SetLastError(0xdeadbeef);
    htx = CreateTransaction(NULL, NULL, 0, 1, 2, 0, (WCHAR *)L"desc");
    ok(htx != INVALID_HANDLE_VALUE, "CreateTransaction failed: %lu\n", GetLastError());
    ok(GetLastError() == ERROR_SUCCESS, "CreateTransaction LastError=%lu\n", GetLastError());

    memset(desc, 0, sizeof(desc));
    ret = GetTransactionInformation(htx, &outcome, &iso_lvl, &iso_flags, &timeout, ARRAY_SIZE(desc), desc);
    ok(ret, "GetTransactionInformation failed: %lu\n", GetLastError());
    ok(outcome == TransactionOutcomeUndetermined, "outcome=%lu\n", outcome);
    ok(iso_lvl == 1 && iso_flags == 2, "iso=%lu/%lu\n", iso_lvl, iso_flags);
    ok(timeout == INFINITE, "timeout=0x%lx\n", timeout);
    ok(!wcscmp(desc, L"desc"), "desc=%s\n", wine_dbgstr_w(desc));

    /* Short description buffer (in WCHARs!) -> ERROR_MORE_DATA while Outcome is still populated */
    outcome = 0;
    SetLastError(0);
    ret = GetTransactionInformation(htx, &outcome, NULL, NULL, NULL, 2, desc);
    ok(!ret && GetLastError() == ERROR_MORE_DATA, "short buf ret=%d err=%lu\n", ret, GetLastError());
    ok(outcome == TransactionOutcomeUndetermined, "outcome not populated on short buf\n");

    /* SetTransactionInformation with 64 non-NUL WCHARs -> E_INVALIDARG (0x80070057) */
    for (i = 0; i < 64; i++) long_desc[i] = 'X';
    long_desc[64] = 0;
    SetLastError(0);
    ret = SetTransactionInformation(htx, 0, 0, 0, long_desc);
    ok(!ret && GetLastError() == (DWORD)E_INVALIDARG, "64-char SetTxInfo ret=%d err=0x%lx\n", ret, GetLastError());

    /* Valid SetTransactionInformation */
    ok(SetTransactionInformation(htx, 3, 4, 2500, (WCHAR *)L"updated"), "SetTxInfo failed\n");
    ok(GetTransactionInformation(htx, NULL, &iso_lvl, &iso_flags, &timeout, ARRAY_SIZE(desc), desc),
       "GetTxInfo after set failed\n");
    ok(iso_lvl == 3 && iso_flags == 4 && timeout == 2500 && !wcscmp(desc, L"updated"),
       "updated fields mismatch\n");

    /* OpenTransaction */
    SetLastError(0);
    ok(OpenTransaction(TRANSACTION_ALL_ACCESS, NULL) == INVALID_HANDLE_VALUE &&
       GetLastError() == ERROR_INVALID_PARAMETER, "OpenTransaction(NULL) failed\n");

    ok(GetTransactionId(htx, &uow), "GetTransactionId failed\n");
    htx_open = OpenTransaction(TRANSACTION_ALL_ACCESS, &uow);
    ok(htx_open != INVALID_HANDLE_VALUE && htx_open != htx, "OpenTransaction failed: %lu\n", GetLastError());
    ok(GetTransactionId(htx_open, &got_id) && IsEqualGUID(&uow, &got_id), "opened TX ID mismatch\n");

    /* DuplicateHandle compatibility */
    ok(DuplicateHandle(GetCurrentProcess(), htx, GetCurrentProcess(), &htx_dup, 0, FALSE, DUPLICATE_SAME_ACCESS),
       "DuplicateHandle failed\n");
    ok(GetTransactionId(htx_dup, &got_id) && IsEqualGUID(&uow, &got_id), "dup handle GetTransactionId failed\n");

    /* Commit via duplicated handle, verify error codes on repeat commit/rollback */
    ok(CommitTransaction(htx_dup), "CommitTransaction(dup) failed: %lu\n", GetLastError());
    ok(GetTransactionInformation(htx, &outcome, NULL, NULL, NULL, 0, NULL) &&
       outcome == TransactionOutcomeCommitted, "expected Committed\n");

    SetLastError(0);
    ok(!CommitTransaction(htx) && GetLastError() == ERROR_TRANSACTION_ALREADY_COMMITTED,
       "second commit err=%lu\n", GetLastError());
    SetLastError(0);
    ok(!RollbackTransaction(htx) && GetLastError() == ERROR_TRANSACTION_ALREADY_COMMITTED,
       "rollback after commit err=%lu\n", GetLastError());

    ok(CloseHandle(htx_dup), "CloseHandle(dup) failed\n");
    ok(CloseHandle(htx_open), "CloseHandle(open) failed\n");
    ok(CloseHandle(htx), "CloseHandle(tx) failed\n");

    /* Using closed handle -> ERROR_INVALID_HANDLE */
    SetLastError(0);
    ok(!GetTransactionId(htx, &got_id) && GetLastError() == ERROR_INVALID_HANDLE,
       "closed handle err=%lu\n", GetLastError());

    /* Rollback lifecycle */
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    ok(htx != INVALID_HANDLE_VALUE, "CreateTransaction 2 failed\n");
    ok(RollbackTransaction(htx), "RollbackTransaction failed\n");
    ok(GetTransactionInformation(htx, &outcome, NULL, NULL, NULL, 0, NULL) &&
       outcome == TransactionOutcomeAborted, "expected Aborted\n");
    SetLastError(0);
    ok(!RollbackTransaction(htx) && GetLastError() == ERROR_TRANSACTION_ALREADY_ABORTED,
       "second rollback err=%lu\n", GetLastError());
    ok(CloseHandle(htx), "CloseHandle(tx2) failed\n");
}

static void test_tm_rm_lifecycle_and_recovery(void)
{
    HANDLE htm, htm2, hrm, hrm2;
    GUID tm_id, got_tm_id, rm_id, proto_id;
    LARGE_INTEGER clock, new_clock;
    TRANSACTION_NOTIFICATION notif;
    ULONG ret_len = 0;
    BYTE proto_info[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

    /* Invalid CreateTransactionManager (no VOLATILE and no log path) */
    SetLastError(0);
    htm = CreateTransactionManager(NULL, NULL, 0, 0);
    ok(htm == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_PARAMETER,
       "invalid TM err=%lu\n", GetLastError());

    /* Valid volatile TM */
    SetLastError(0xdeadbeef);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    ok(htm != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS,
       "CreateTransactionManager failed: %lu\n", GetLastError());

    /* Handle validated BEFORE output pointer */
    SetLastError(0);
    ok(!GetTransactionManagerId(INVALID_HANDLE_VALUE, NULL) && GetLastError() == ERROR_INVALID_HANDLE,
       "bad handle + NULL out err=%lu\n", GetLastError());
    SetLastError(0);
    ok(!GetTransactionManagerId(htm, NULL) && GetLastError() == ERROR_INVALID_PARAMETER,
       "good handle + NULL out err=%lu\n", GetLastError());

    ok(GetTransactionManagerId(htm, &tm_id), "GetTransactionManagerId failed\n");
    ok(GetCurrentClockTransactionManager(htm, &clock) && clock.QuadPart >= 1,
       "GetCurrentClockTransactionManager failed\n");

    new_clock.QuadPart = clock.QuadPart + 10;
    ok(RollforwardTransactionManager(htm, &new_clock), "RollforwardTransactionManager failed\n");
    ok(GetCurrentClockTransactionManager(htm, &clock) && clock.QuadPart == new_clock.QuadPart,
       "clock did not advance\n");

    ok(RecoverTransactionManager(htm), "RecoverTransactionManager failed\n");
    ok(pPrivIsLogWritableTransactionManager(htm), "PrivIsLogWritableTransactionManager failed\n");

    htm2 = OpenTransactionManagerById(&tm_id, TRANSACTIONMANAGER_ALL_ACCESS, 0);
    ok(htm2 != INVALID_HANDLE_VALUE, "OpenTransactionManagerById failed: %lu\n", GetLastError());
    ok(GetTransactionManagerId(htm2, &got_tm_id) && IsEqualGUID(&tm_id, &got_tm_id), "opened TM ID mismatch\n");
    ok(CloseHandle(htm2), "CloseHandle(htm2) failed\n");

    /* CreateResourceManager + duplicate returns ERROR_ALREADY_EXISTS */
    UuidCreate(&rm_id);
    SetLastError(0xdeadbeef);
    hrm = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, (WCHAR *)L"test-rm");
    ok(hrm != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS,
       "CreateResourceManager failed: %lu\n", GetLastError());

    SetLastError(0xdeadbeef);
    hrm2 = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, (WCHAR *)L"test-rm");
    ok(hrm2 != INVALID_HANDLE_VALUE && GetLastError() == ERROR_ALREADY_EXISTS,
       "dup CreateResourceManager err=%lu\n", GetLastError());
    ok(CloseHandle(hrm2), "CloseHandle(hrm2) failed\n");

    hrm2 = OpenResourceManager(RESOURCEMANAGER_ALL_ACCESS, htm, &rm_id);
    ok(hrm2 != INVALID_HANDLE_VALUE, "OpenResourceManager failed: %lu\n", GetLastError());
    ok(CloseHandle(hrm2), "CloseHandle(hrm2) failed\n");

    /* Protocol registration + duplicate check + PrivPropagation* */
    UuidCreate(&proto_id);
    ok(pPrivRegisterProtocolAddressInformation(hrm, &proto_id, sizeof(proto_info), proto_info, 0),
       "PrivRegisterProtocolAddressInformation failed: %lu\n", GetLastError());
    SetLastError(0);
    ok(!pPrivRegisterProtocolAddressInformation(hrm, &proto_id, sizeof(proto_info), proto_info, 0) &&
       GetLastError() == ERROR_CRM_PROTOCOL_ALREADY_EXISTS, "dup protocol err=%lu\n", GetLastError());
    ok(!pPrivPropagationComplete(hrm, 999, 0, NULL), "PrivPropagationComplete expected FALSE\n");
    ok(!pPrivPropagationFailed(hrm, 999), "PrivPropagationFailed expected FALSE\n");

    /* RecoverResourceManager enqueues TRANSACTION_NOTIFY_LAST_RECOVER */
    ok(RecoverResourceManager(hrm), "RecoverResourceManager failed\n");
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 0, &ret_len),
       "GetNotificationResourceManager after recover failed: %lu\n", GetLastError());
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_LAST_RECOVER,
       "expected LAST_RECOVER, got 0x%lx\n", notif.TransactionNotification);

    /* Persistent TM Open/Rename round-trip */
    htm2 = CreateTransactionManager(NULL, (WCHAR *)L"C:\\ktm_test_log_1.blf", 0, 0);
    ok(htm2 != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS,
       "persistent TM create failed: %lu\n", GetLastError());
    if (htm2 != INVALID_HANDLE_VALUE)
    {
        HANDLE htm_open;
        ok(GetTransactionManagerId(htm2, &tm_id), "get persistent TM id failed\n");
        htm_open = OpenTransactionManager((WCHAR *)L"C:\\ktm_test_log_1.blf", TRANSACTIONMANAGER_ALL_ACCESS, 0);
        ok(htm_open != INVALID_HANDLE_VALUE, "OpenTransactionManager failed: %lu\n", GetLastError());
        ok(RenameTransactionManager((WCHAR *)L"C:\\ktm_test_log_2.blf", &tm_id), "RenameTM failed\n");
        CloseHandle(htm_open);
        htm_open = OpenTransactionManager((WCHAR *)L"C:\\ktm_test_log_2.blf", TRANSACTIONMANAGER_ALL_ACCESS, 0);
        ok(htm_open != INVALID_HANDLE_VALUE, "OpenTransactionManager after rename failed\n");
        CloseHandle(htm_open);
        CloseHandle(htm2);
    }

    ok(CloseHandle(hrm), "CloseHandle(hrm) failed\n");
    ok(CloseHandle(htm), "CloseHandle(htm) failed\n");
}

struct commit_thread_arg
{
    HANDLE htx;
    BOOL result;
    DWORD err;
};

static DWORD WINAPI commit_worker_proc(LPVOID param)
{
    struct commit_thread_arg *arg = param;
    SetLastError(0);
    arg->result = CommitTransaction(arg->htx);
    arg->err = GetLastError();
    return 0;
}

static void test_two_phase_commit(void)
{
    HANDLE htm, hrm, htx, hen, hthread;
    GUID rm_id;
    PVOID custom_key = (PVOID)(ULONG_PTR)0x12345678;
    struct commit_thread_arg arg;
    TRANSACTION_NOTIFICATION notif;
    ULONG ret_len = 0;
    DWORD outcome = 0;

    UuidCreate(&rm_id);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    hrm = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen = CreateEnlistment(NULL, hrm, htx,
                           TRANSACTION_NOTIFY_PREPREPARE | TRANSACTION_NOTIFY_PREPARE |
                           TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                           0, custom_key);
    ok(hen != INVALID_HANDLE_VALUE, "CreateEnlistment failed: %lu\n", GetLastError());

    arg.htx = htx;
    arg.result = FALSE;
    arg.err = 0;
    hthread = CreateThread(NULL, 0, commit_worker_proc, &arg, 0, NULL);
    ok(hthread != NULL, "CreateThread failed\n");

    /* Phase 0: PREPREPARE */
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len),
       "wait PREPREPARE failed: %lu\n", GetLastError());
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_PREPREPARE &&
       notif.TransactionKey == custom_key,
       "got notif=0x%lx key=%p\n", notif.TransactionNotification, notif.TransactionKey);
    ok(PrePrepareComplete(hen, NULL), "PrePrepareComplete failed: %lu\n", GetLastError());

    /* Phase 1: PREPARE */
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len),
       "wait PREPARE failed: %lu\n", GetLastError());
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE, "got notif=0x%lx\n",
       notif.TransactionNotification);
    ok(PrepareComplete(hen, NULL), "PrepareComplete failed: %lu\n", GetLastError());

    /* Phase 2: COMMIT */
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len),
       "wait COMMIT failed: %lu\n", GetLastError());
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT, "got notif=0x%lx\n",
       notif.TransactionNotification);
    ok(CommitComplete(hen, NULL), "CommitComplete failed: %lu\n", GetLastError());

    ok(WaitForSingleObject(hthread, 2000) == WAIT_OBJECT_0, "commit thread did not finish\n");
    ok(arg.result == TRUE, "CommitTransaction returned FALSE, err=%lu\n", arg.err);
    ok(GetTransactionInformation(htx, &outcome, NULL, NULL, NULL, 0, NULL) &&
       outcome == TransactionOutcomeCommitted, "outcome=%lu\n", outcome);

    CloseHandle(hthread);
    CloseHandle(hen);
    CloseHandle(htx);
    CloseHandle(hrm);
    CloseHandle(htm);
}

static void test_abort_readonly_and_single_phase(void)
{
    HANDLE htm, hrm, htx, hen1, hen2, hthread;
    GUID rm_id;
    struct commit_thread_arg arg;
    TRANSACTION_NOTIFICATION notif;
    ULONG ret_len = 0;

    UuidCreate(&rm_id);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    hrm = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);

    /* (a) Two enlistments: EN1 PrepareComplete, EN2 RollbackEnlistment -> EN1 gets ROLLBACK */
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen1 = CreateEnlistment(NULL, hrm, htx,
                            TRANSACTION_NOTIFY_PREPARE | TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                            0, (PVOID)1);
    hen2 = CreateEnlistment(NULL, hrm, htx,
                            TRANSACTION_NOTIFY_PREPARE | TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                            0, (PVOID)2);
    arg.htx = htx;
    hthread = CreateThread(NULL, 0, commit_worker_proc, &arg, 0, NULL);

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE, "abort EN1 prepare failed\n");
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE, "abort EN2 prepare failed\n");

    ok(PrepareComplete(hen1, NULL), "PrepareComplete(hen1) failed\n");
    ok(RollbackEnlistment(hen2, NULL), "RollbackEnlistment(hen2) failed\n");

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_ROLLBACK && notif.TransactionKey == (PVOID)1,
       "expected ROLLBACK for EN1, got 0x%lx key=%p\n", notif.TransactionNotification, notif.TransactionKey);
    ok(RollbackComplete(hen1, NULL), "RollbackComplete(hen1) failed\n");

    ok(WaitForSingleObject(hthread, 2000) == WAIT_OBJECT_0, "abort thread hung\n");
    ok(arg.result == FALSE && arg.err == ERROR_TRANSACTION_ALREADY_ABORTED,
       "expected ABORTED, got result=%d err=%lu\n", arg.result, arg.err);

    CloseHandle(hthread);
    CloseHandle(hen1);
    CloseHandle(hen2);
    CloseHandle(htx);

    /* (b) ReadOnlyEnlistment during PREPREPARE -> commits immediately without PREPARE/COMMIT */
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen1 = CreateEnlistment(NULL, hrm, htx,
                            TRANSACTION_NOTIFY_PREPREPARE | TRANSACTION_NOTIFY_PREPARE | TRANSACTION_NOTIFY_COMMIT,
                            0, (PVOID)3);
    arg.htx = htx;
    hthread = CreateThread(NULL, 0, commit_worker_proc, &arg, 0, NULL);

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPREPARE, "readonly preprepare failed\n");
    ok(ReadOnlyEnlistment(hen1, NULL), "ReadOnlyEnlistment failed\n");
    ok(WaitForSingleObject(hthread, 2000) == WAIT_OBJECT_0 && arg.result == TRUE,
       "readonly commit failed: res=%d err=%lu\n", arg.result, arg.err);

    CloseHandle(hthread);
    CloseHandle(hen1);
    CloseHandle(htx);

    /* (c) Single-phase commit + SinglePhaseReject -> falls back to PREPARE -> COMMIT */
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen1 = CreateEnlistment(NULL, hrm, htx,
                            TRANSACTION_NOTIFY_SINGLE_PHASE_COMMIT | TRANSACTION_NOTIFY_PREPARE |
                            TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                            0, (PVOID)4);
    arg.htx = htx;
    hthread = CreateThread(NULL, 0, commit_worker_proc, &arg, 0, NULL);

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_SINGLE_PHASE_COMMIT,
       "expected SINGLE_PHASE_COMMIT, got 0x%lx\n", notif.TransactionNotification);
    ok(SinglePhaseReject(hen1, NULL), "SinglePhaseReject failed: %lu\n", GetLastError());

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE, "fallback PREPARE failed\n");
    ok(PrepareComplete(hen1, NULL), "fallback PrepareComplete failed\n");

    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 2000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT, "fallback COMMIT failed\n");
    ok(CommitComplete(hen1, NULL), "fallback CommitComplete failed\n");

    ok(WaitForSingleObject(hthread, 2000) == WAIT_OBJECT_0 && arg.result == TRUE,
       "single-phase fallback commit failed\n");

    CloseHandle(hthread);
    CloseHandle(hen1);
    CloseHandle(htx);
    CloseHandle(hrm);
    CloseHandle(htm);
}

static void test_async_overlapped_and_iocp(void)
{
    HANDLE htm, hrm, htx, hen, iocp;
    GUID rm_id;
    TRANSACTION_NOTIFICATION notif;
    ULONG ret_len = 0;
    OVERLAPPED ov;
    DWORD bytes = 0;
    ULONG_PTR got_key = 0, expected_key = 0x55AA1122;
    LPOVERLAPPED got_ov = NULL;
    BOOL ret;

    UuidCreate(&rm_id);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    hrm = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);

    /* Timeout -> WAIT_TIMEOUT (258) */
    SetLastError(0);
    ret = GetNotificationResourceManager(hrm, &notif, sizeof(notif), 10, &ret_len);
    ok(!ret && GetLastError() == WAIT_TIMEOUT, "expected WAIT_TIMEOUT, got ret=%d err=%lu\n",
       ret, GetLastError());

    /* Async with NULL OVERLAPPED -> ERROR_INVALID_PARAMETER */
    SetLastError(0);
    ret = GetNotificationResourceManagerAsync(hrm, &notif, sizeof(notif), &ret_len, NULL);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "NULL ov got ret=%d err=%lu\n",
       ret, GetLastError());

    /* Async with OVERLAPPED + Event -> ERROR_IO_PENDING, then signaled on CommitTransactionAsync */
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen = CreateEnlistment(NULL, hrm, htx, TRANSACTION_NOTIFY_PREPARE | TRANSACTION_NOTIFY_COMMIT, 0, (PVOID)7);

    memset(&ov, 0, sizeof(ov));
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    SetLastError(0);
    ret = GetNotificationResourceManagerAsync(hrm, &notif, sizeof(notif), &ret_len, &ov);
    ok(!ret && GetLastError() == ERROR_IO_PENDING, "async pending got ret=%d err=%lu\n",
       ret, GetLastError());

    ok(CommitTransactionAsync(htx), "CommitTransactionAsync failed\n");
    ok(WaitForSingleObject(ov.hEvent, 1000) == WAIT_OBJECT_0, "ov.hEvent not signaled\n");
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE && notif.TransactionKey == (PVOID)7,
       "async notif=0x%lx key=%p\n", notif.TransactionNotification, notif.TransactionKey);
    ok(PrepareComplete(hen, NULL), "PrepareComplete failed\n");

    /* Bind IOCP and verify GetQueuedCompletionStatus receives COMMIT notification */
    iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    ok(iocp != NULL, "CreateIoCompletionPort failed\n");
    ok(SetResourceManagerCompletionPort(hrm, iocp, expected_key),
       "SetResourceManagerCompletionPort failed: %lu\n", GetLastError());

    ResetEvent(ov.hEvent);
    ret = GetNotificationResourceManagerAsync(hrm, &notif, sizeof(notif), &ret_len, &ov);
    ok(ret || GetLastError() == ERROR_IO_PENDING, "IOCP async got ret=%d err=%lu\n", ret, GetLastError());
    ok(GetQueuedCompletionStatus(iocp, &bytes, &got_key, &got_ov, 1000),
       "GetQueuedCompletionStatus failed: %lu\n", GetLastError());
    ok(got_key == expected_key && got_ov == &ov && bytes == sizeof(TRANSACTION_NOTIFICATION),
       "IOCP mismatch key=%Ix ov=%p bytes=%lu\n", got_key, got_ov, bytes);
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT, "expected COMMIT\n");
    ok(CommitComplete(hen, NULL), "CommitComplete failed\n");

    CloseHandle(ov.hEvent);
    CloseHandle(iocp);
    CloseHandle(hen);
    CloseHandle(htx);
    CloseHandle(hrm);
    CloseHandle(htm);
}

static void test_recovery_info_and_auto_rollback(void)
{
    HANDLE htm, hrm, htx, hen, hen2;
    GUID rm_id, en_id, got_en_id;
    BYTE blob[16] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
                      0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, 0xff };
    BYTE out_buf[16];
    ULONG used = 0, ret_len = 0;
    TRANSACTION_NOTIFICATION notif;

    UuidCreate(&rm_id);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    hrm = CreateResourceManager(NULL, &rm_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);
    hen = CreateEnlistment(NULL, hrm, htx,
                           TRANSACTION_NOTIFY_PREPARE | TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                           0, (PVOID)99);

    /* Enlistment ID + OpenEnlistment + RecoverEnlistment */
    ok(GetEnlistmentId(hen, &en_id), "GetEnlistmentId failed\n");
    hen2 = OpenEnlistment(ENLISTMENT_ALL_ACCESS, hrm, &en_id);
    ok(hen2 != INVALID_HANDLE_VALUE, "OpenEnlistment failed: %lu\n", GetLastError());
    ok(GetEnlistmentId(hen2, &got_en_id) && IsEqualGUID(&en_id, &got_en_id), "opened EN ID mismatch\n");
    ok(RecoverEnlistment(hen2, (PVOID)100), "RecoverEnlistment failed\n");
    CloseHandle(hen2);

    /* Recovery information round-trip */
    ok(SetEnlistmentRecoveryInformation(hen, sizeof(blob), blob),
       "SetEnlistmentRecoveryInformation failed: %lu\n", GetLastError());
    SetLastError(0);
    ok(!GetEnlistmentRecoveryInformation(hen, 4, out_buf, &used) &&
       GetLastError() == ERROR_INSUFFICIENT_BUFFER && used == sizeof(blob),
       "short recovery info err=%lu used=%lu\n", GetLastError(), used);
    memset(out_buf, 0, sizeof(out_buf));
    ok(GetEnlistmentRecoveryInformation(hen, sizeof(out_buf), out_buf, &used) &&
       used == sizeof(blob) && !memcmp(out_buf, blob, sizeof(blob)),
       "recovery info mismatch\n");

    /* Close hTx without committing -> auto-rollback delivers TRANSACTION_NOTIFY_ROLLBACK! */
    ok(CloseHandle(htx), "CloseHandle(htx) failed\n");
    ok(GetNotificationResourceManager(hrm, &notif, sizeof(notif), 1000, &ret_len),
       "auto-rollback notification missing: %lu\n", GetLastError());
    ok(notif.TransactionNotification == TRANSACTION_NOTIFY_ROLLBACK && notif.TransactionKey == (PVOID)100,
       "expected ROLLBACK key=100, got 0x%lx key=%p\n", notif.TransactionNotification, notif.TransactionKey);
    ok(RollbackComplete(hen, NULL), "RollbackComplete failed\n");

    CloseHandle(hen);
    CloseHandle(hrm);
    CloseHandle(htm);
}

static void test_superior_enlistment(void)
{
    HANDLE htm, hrm_sup, hrm_sub, htx, hen_sup, hen_sub, hen_dup_sup;
    GUID rm_sup_id, rm_sub_id;
    TRANSACTION_NOTIFICATION notif;
    ULONG ret_len = 0;
    DWORD outcome = 0;

    UuidCreate(&rm_sup_id);
    UuidCreate(&rm_sub_id);
    htm = CreateTransactionManager(NULL, NULL, TRANSACTION_MANAGER_VOLATILE, 0);
    hrm_sup = CreateResourceManager(NULL, &rm_sup_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);
    hrm_sub = CreateResourceManager(NULL, &rm_sub_id, RESOURCE_MANAGER_VOLATILE, htm, NULL);
    htx = CreateTransaction(NULL, NULL, 0, 0, 0, 0, NULL);

    hen_sup = CreateEnlistment(NULL, hrm_sup, htx,
                               TRANSACTION_NOTIFY_COMMIT_REQUEST |
                               TRANSACTION_NOTIFY_PREPREPARE_COMPLETE |
                               TRANSACTION_NOTIFY_PREPARE_COMPLETE |
                               TRANSACTION_NOTIFY_COMMIT_COMPLETE |
                               TRANSACTION_NOTIFY_ROLLBACK |
                               TRANSACTION_NOTIFY_ROLLBACK_COMPLETE,
                               ENLISTMENT_SUPERIOR, (PVOID)0xAA);
    ok(hen_sup != INVALID_HANDLE_VALUE, "superior CreateEnlistment failed: %lu\n", GetLastError());

    /* Second superior on same TX -> ERROR_TRANSACTION_SUPERIOR_EXISTS */
    SetLastError(0);
    hen_dup_sup = CreateEnlistment(NULL, hrm_sup, htx, TRANSACTION_NOTIFY_COMMIT_REQUEST,
                                   ENLISTMENT_SUPERIOR, (PVOID)0xBB);
    ok(hen_dup_sup == INVALID_HANDLE_VALUE && GetLastError() == ERROR_TRANSACTION_SUPERIOR_EXISTS,
       "dup superior err=%lu\n", GetLastError());

    hen_sub = CreateEnlistment(NULL, hrm_sub, htx,
                               TRANSACTION_NOTIFY_PREPREPARE | TRANSACTION_NOTIFY_PREPARE |
                               TRANSACTION_NOTIFY_COMMIT | TRANSACTION_NOTIFY_ROLLBACK,
                               0, (PVOID)0xCC);
    ok(hen_sub != INVALID_HANDLE_VALUE, "subordinate CreateEnlistment failed\n");

    /* Calling PrepareEnlistment on a non-superior enlistment -> ERROR_ENLISTMENT_NOT_SUPERIOR (6820) */
    SetLastError(0);
    ok(!PrepareEnlistment(hen_sub, NULL) && GetLastError() == ERROR_ENLISTMENT_NOT_SUPERIOR,
       "non-superior PrepareEnlistment err=%lu\n", GetLastError());

    /* Drive full superior flow */
    ok(CommitTransactionAsync(htx), "CommitTransactionAsync failed\n");
    ok(GetNotificationResourceManager(hrm_sup, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT_REQUEST,
       "expected COMMIT_REQUEST, got 0x%lx\n", notif.TransactionNotification);

    ok(PrePrepareEnlistment(hen_sup, NULL), "PrePrepareEnlistment failed\n");
    ok(GetNotificationResourceManager(hrm_sub, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPREPARE, "sub PREPREPARE failed\n");
    ok(PrePrepareComplete(hen_sub, NULL), "PrePrepareComplete failed\n");
    ok(GetNotificationResourceManager(hrm_sup, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPREPARE_COMPLETE, "sup PREPREPARE_COMPLETE failed\n");

    ok(PrepareEnlistment(hen_sup, NULL), "PrepareEnlistment failed\n");
    ok(GetNotificationResourceManager(hrm_sub, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE, "sub PREPARE failed\n");
    ok(PrepareComplete(hen_sub, NULL), "PrepareComplete failed\n");
    ok(GetNotificationResourceManager(hrm_sup, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_PREPARE_COMPLETE, "sup PREPARE_COMPLETE failed\n");

    ok(CommitEnlistment(hen_sup, NULL), "CommitEnlistment failed\n");
    ok(GetNotificationResourceManager(hrm_sub, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT, "sub COMMIT failed\n");
    ok(CommitComplete(hen_sub, NULL), "CommitComplete failed\n");
    ok(GetNotificationResourceManager(hrm_sup, &notif, sizeof(notif), 1000, &ret_len) &&
       notif.TransactionNotification == TRANSACTION_NOTIFY_COMMIT_COMPLETE, "sup COMMIT_COMPLETE failed\n");

    ok(GetTransactionInformation(htx, &outcome, NULL, NULL, NULL, 0, NULL) &&
       outcome == TransactionOutcomeCommitted, "superior outcome=%lu\n", outcome);

    CloseHandle(hen_sub);
    CloseHandle(hen_sup);
    CloseHandle(htx);
    CloseHandle(hrm_sub);
    CloseHandle(hrm_sup);
    CloseHandle(htm);
}

START_TEST(ktmw32)
{
    test_exports();
    test_transaction_lifecycle_and_validation();
    test_tm_rm_lifecycle_and_recovery();
    test_two_phase_commit();
    test_abort_readonly_and_single_phase();
    test_async_overlapped_and_iocp();
    test_recovery_info_and_auto_rollback();
    test_superior_enlistment();
}
