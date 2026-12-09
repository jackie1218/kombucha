/*
 * Restart Manager (rstrtmgr.dll) conformance tests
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

#include <stdarg.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "restartmanager.h"
#include "wine/test.h"

static void test_struct_layouts(void)
{
    ok(sizeof(RM_UNIQUE_PROCESS) == 12, "got %Iu\n", sizeof(RM_UNIQUE_PROCESS));
    ok(sizeof(RM_PROCESS_INFO) == 668, "got %Iu\n", sizeof(RM_PROCESS_INFO));
    ok(sizeof(RM_FILTER_INFO) == (sizeof(void *) == 8 ? 32 : 24), "got %Iu\n", sizeof(RM_FILTER_INFO));
    ok(CCH_RM_SESSION_KEY == 32, "got %u\n", (unsigned)CCH_RM_SESSION_KEY);
    ok(CCH_RM_MAX_APP_NAME == 255, "got %u\n", (unsigned)CCH_RM_MAX_APP_NAME);
    ok(CCH_RM_MAX_SVC_NAME == 63, "got %u\n", (unsigned)CCH_RM_MAX_SVC_NAME);
    ok(CH_RM_MAX_SVC_NAME == 63, "got %u\n", (unsigned)CH_RM_MAX_SVC_NAME);
}

static void test_RmReserveHeap(void)
{
    DWORD ret;

    /* Must run before any RmStartSession / RmJoinSession allocates RM heap */
    ret = RmReserveHeap(0);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    ret = RmReserveHeap(0x500001);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    ret = RmReserveHeap(0x10000);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    ret = RmReserveHeap(0x10000);
    ok(ret == ERROR_ACCESS_DENIED, "got %lu\n", ret);
}

static void test_session_lifecycle(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD handles[64];
    DWORD h, extra, ret;
    UINT i;

    ret = RmStartSession(NULL, 0, key);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    h = 0x12345678;
    ret = RmStartSession(&h, 0, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ok(h == 0xffffffff, "got %#lx\n", h);

    memset(key, 0xaa, sizeof(key));
    h = 0xffffffff;
    ret = RmStartSession(&h, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(h < 64, "got %lu\n", h);
    ok(wcslen(key) == CCH_RM_SESSION_KEY, "got len %Iu\n", wcslen(key));
    for (i = 0; i < CCH_RM_SESSION_KEY; i++)
    {
        BOOL is_lower_hex = (key[i] >= L'0' && key[i] <= L'9') || (key[i] >= L'a' && key[i] <= L'f');
        ok(is_lower_hex, "key[%u] = %#x not lowercase hex\n", i, key[i]);
    }

    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Double-end and out-of-range handles */
    ret = RmEndSession(h);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmEndSession(64);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);
    ret = RmEndSession(0xffffffff);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);

    /* Non-zero dwSessionFlags is ignored on Win11 */
    ret = RmStartSession(&h, 0x1234, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Fill all 64 session slots (including slot 0) */
    for (i = 0; i < 64; i++)
    {
        ret = RmStartSession(&handles[i], 0, key);
        ok(ret == ERROR_SUCCESS, "slot %u failed: %lu\n", i, ret);
        ok(handles[i] < 64, "slot %u handle %lu\n", i, handles[i]);
    }

    extra = 0x1234;
    ret = RmStartSession(&extra, 0, key);
    ok(ret == ERROR_MAX_SESSIONS_REACHED, "got %lu\n", ret);
    ok(extra == 0xffffffff, "got %#lx\n", extra);

    for (i = 0; i < 64; i++)
    {
        ret = RmEndSession(handles[i]);
        ok(ret == ERROR_SUCCESS, "end slot %u failed: %lu\n", i, ret);
    }
}

static void test_join_and_secondary(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    WCHAR upper_key[CCH_RM_SESSION_KEY + 1];
    DWORD primary, secondary, ret, reboot, needed_bytes;
    UINT needed, count;
    UINT i;

    secondary = 0x1234;
    ret = RmJoinSession(NULL, L"0123456789abcdef0123456789abcdef");
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmJoinSession(&secondary, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ok(secondary == 0xffffffff, "got %#lx\n", secondary);

    ret = RmJoinSession(&secondary, L"");
    ok(ret == ERROR_BAD_ARGUMENTS, "empty key got %lu\n", ret);
    ret = RmJoinSession(&secondary, L"ab");
    ok(ret == ERROR_BAD_ARGUMENTS, "even short key got %lu\n", ret);
    ret = RmJoinSession(&secondary, L"short");
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmJoinSession(&secondary, L"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz");
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmJoinSession(&secondary, L"0123456789abcdef0123456789abcdef0");
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    /* Valid 32-hex key that does not match any active session */
    ret = RmJoinSession(&secondary, L"00000000000000000000000000000000");
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    ret = RmStartSession(&primary, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Join using uppercase version of key */
    for (i = 0; i <= CCH_RM_SESSION_KEY; i++)
        upper_key[i] = (key[i] >= L'a' && key[i] <= L'f') ? (WCHAR)(key[i] - L'a' + L'A') : key[i];

    ret = RmJoinSession(&secondary, upper_key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(secondary != primary && secondary < 64, "primary=%lu secondary=%lu\n", primary, secondary);

    /* Allowed on secondary */
    ret = RmRegisterResources(secondary, 0, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmCancelCurrentTask(secondary);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Disallowed on secondary -> ERROR_SESSION_CREDENTIAL_CONFLICT */
    needed = 0; count = 0; reboot = 0;
    ret = RmGetList(secondary, &needed, &count, NULL, &reboot);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    ret = RmAddFilter(secondary, L"foo.dll", NULL, NULL, RmNoShutdown);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    ret = RmRemoveFilter(secondary, L"foo.dll", NULL, NULL);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    needed_bytes = 0;
    ret = RmGetFilterList(secondary, NULL, 0, &needed_bytes);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    ret = RmShutdown(secondary, 0, NULL);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    ret = RmRestart(secondary, 0, NULL);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);

    /* Ending secondary keeps primary alive */
    ret = RmEndSession(secondary);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    needed = 0; count = 0; reboot = 0;
    ret = RmGetList(primary, &needed, &count, NULL, &reboot);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Ending primary prevents future joins */
    ret = RmEndSession(primary);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    ret = RmJoinSession(&secondary, key);
    ok(ret == ERROR_SESSION_CREDENTIAL_CONFLICT, "got %lu\n", ret);
}

static void test_register_and_get_list(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD h, ret, reboot;
    UINT needed, count;
    FILETIME create_t, exit_t, kernel_t, user_t;
    RM_UNIQUE_PROCESS sys_procs[2];
    RM_UNIQUE_PROCESS self_proc;
    RM_PROCESS_INFO infos[8];

    ret = RmRegisterResources(64, 0, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);

    ret = RmStartSession(&h, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Parameter validation */
    ret = RmRegisterResources(h, 1, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmRegisterResources(h, 0, NULL, 1, NULL, 0, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmRegisterResources(h, 0, NULL, 0, NULL, 1, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    ret = RmRegisterResources(h, 0, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* PID 0 and PID 4 silently skipped */
    memset(sys_procs, 0, sizeof(sys_procs));
    sys_procs[0].dwProcessId = 0;
    sys_procs[1].dwProcessId = 4;
    ret = RmRegisterResources(h, 0, NULL, 2, sys_procs, 0, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    needed = 99; count = 0; reboot = 99;
    ret = RmGetList(h, &needed, &count, NULL, &reboot);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(needed == 0, "got needed %u\n", needed);
    ok(count == 0, "got count %u\n", count);
    ok(reboot == RmRebootReasonNone, "got reboot %#lx\n", reboot);

    /* RmGetList invalid arguments */
    ret = RmGetList(h, NULL, &count, NULL, &reboot);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmGetList(h, &needed, NULL, NULL, &reboot);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmGetList(h, &needed, &count, NULL, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    count = 1;
    ret = RmGetList(h, &needed, &count, NULL, &reboot);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    /* Register self by process AND by executable file path */
    ok(GetProcessTimes(GetCurrentProcess(), &create_t, &exit_t, &kernel_t, &user_t), "GetProcessTimes failed\n");
    self_proc.dwProcessId = GetCurrentProcessId();
    self_proc.ProcessStartTime = create_t;

    {
        WCHAR exe_path[MAX_PATH];
        LPCWSTR files[1];
        if (GetModuleFileNameW(NULL, exe_path, ARRAY_SIZE(exe_path)))
        {
            files[0] = exe_path;
            ret = RmRegisterResources(h, 1, files, 0, NULL, 0, NULL);
            ok(ret == ERROR_SUCCESS, "register self exe failed: %lu\n", ret);
        }
    }

    ret = RmRegisterResources(h, 0, NULL, 1, &self_proc, 0, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    needed = 0; count = 0; reboot = 0;
    ret = RmGetList(h, &needed, &count, NULL, &reboot);
    ok(ret == ERROR_MORE_DATA, "got %lu\n", ret);
    ok(needed == 1, "got needed %u\n", needed);
    ok(count == 0, "got count %u\n", count);
    ok((reboot & RmRebootReasonDetectedSelf) != 0, "got reboot %#lx\n", reboot);

    count = ARRAY_SIZE(infos);
    memset(infos, 0, sizeof(infos));
    ret = RmGetList(h, &needed, &count, infos, &reboot);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(needed == 1 && count == 1, "needed=%u count=%u\n", needed, count);
    ok(infos[0].Process.dwProcessId == self_proc.dwProcessId, "got pid %lu\n", infos[0].Process.dwProcessId);
    ok(infos[0].Process.ProcessStartTime.dwLowDateTime == create_t.dwLowDateTime &&
       infos[0].Process.ProcessStartTime.dwHighDateTime == create_t.dwHighDateTime, "start time mismatch\n");
    ok((infos[0].AppStatus & RmStatusRunning) != 0, "got status %#lx\n", infos[0].AppStatus);

    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
}

static void test_filters(void)
{
    const DWORD align = sizeof(void *);
    const DWORD hdr = sizeof(RM_FILTER_INFO);
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD h, ret, needed_bytes, expected_bytes, reboot;
    FILETIME create_t, exit_t, kernel_t, user_t;
    RM_UNIQUE_PROCESS self_proc;
    BYTE buf[1024];
    RM_FILTER_INFO *fi;
    RM_PROCESS_INFO infos[4];
    UINT needed, count;
    DWORD stride_file, stride_svc;

    ret = RmStartSession(&h, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    ok(GetProcessTimes(GetCurrentProcess(), &create_t, &exit_t, &kernel_t, &user_t), "GetProcessTimes failed\n");
    self_proc.dwProcessId = GetCurrentProcessId();
    self_proc.ProcessStartTime = create_t;

    /* Invalid filter arguments */
    ret = RmAddFilter(h, NULL, NULL, NULL, RmNoShutdown);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmAddFilter(h, L"a.dll", &self_proc, NULL, RmNoShutdown);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmAddFilter(h, L"", NULL, NULL, RmNoShutdown);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmAddFilter(h, L"a.dll", NULL, NULL, RmInvalidFilterAction);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmAddFilter(h, L"a.dll", NULL, NULL, (RM_FILTER_ACTION)3);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    /* Empty filter list */
    needed_bytes = 0xdeadbeef;
    ret = RmGetFilterList(h, NULL, 0, &needed_bytes);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(needed_bytes == 0, "got %lu\n", needed_bytes);

    ret = RmGetFilterList(h, NULL, 0, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);
    ret = RmGetFilterList(h, NULL, 16, &needed_bytes);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    /* Add file, process, and service filters */
    ret = RmAddFilter(h, L"C:\\test\\mod.dll", NULL, NULL, RmNoRestart);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmAddFilter(h, NULL, &self_proc, NULL, RmNoShutdown);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmAddFilter(h, NULL, NULL, L"MySvc", RmNoRestart);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* Update existing file filter in place (different case) */
    ret = RmAddFilter(h, L"c:\\TEST\\MOD.DLL", NULL, NULL, RmNoShutdown);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    stride_file = (hdr + (DWORD)((wcslen(L"C:\\test\\mod.dll") + 1) * sizeof(WCHAR)) + align - 1) & ~(align - 1);
    stride_svc  = (hdr + (DWORD)((wcslen(L"MySvc") + 1) * sizeof(WCHAR)) + align - 1) & ~(align - 1);
    expected_bytes = stride_file + hdr + stride_svc;

    needed_bytes = 0;
    ret = RmGetFilterList(h, NULL, 0, &needed_bytes);
    ok(ret == ERROR_MORE_DATA, "got %lu\n", ret);
    ok(needed_bytes == expected_bytes, "expected %lu, got %lu\n", expected_bytes, needed_bytes);

    memset(buf, 0xcc, sizeof(buf));
    ret = RmGetFilterList(h, buf, needed_bytes, &needed_bytes);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(needed_bytes == expected_bytes, "got %lu\n", needed_bytes);

    /* Verify entry 0 (file, updated to RmNoShutdown) */
    fi = (RM_FILTER_INFO *)buf;
    ok(fi->FilterTrigger == RmFilterTriggerFile, "got %u\n", fi->FilterTrigger);
    ok(fi->FilterAction == RmNoShutdown, "got %u\n", fi->FilterAction);
    ok(fi->cbNextOffset == stride_file, "got %lu expected %lu\n", fi->cbNextOffset, stride_file);
    ok((BYTE *)fi->strFilename >= buf && (BYTE *)fi->strFilename < buf + needed_bytes, "str outside buf\n");
    ok(!_wcsicmp(fi->strFilename, L"C:\\test\\mod.dll"), "got %s\n", wine_dbgstr_w(fi->strFilename));

    /* Verify entry 1 (process) */
    fi = (RM_FILTER_INFO *)((BYTE *)fi + fi->cbNextOffset);
    ok(fi->FilterTrigger == RmFilterTriggerProcess, "got %u\n", fi->FilterTrigger);
    ok(fi->FilterAction == RmNoShutdown, "got %u\n", fi->FilterAction);
    ok(fi->cbNextOffset == hdr, "got %lu expected %lu\n", fi->cbNextOffset, hdr);
    ok(fi->Process.dwProcessId == self_proc.dwProcessId, "got pid %lu\n", fi->Process.dwProcessId);

    /* Verify entry 2 (service, final record has cbNextOffset == 0) */
    fi = (RM_FILTER_INFO *)((BYTE *)fi + fi->cbNextOffset);
    ok(fi->FilterTrigger == RmFilterTriggerService, "got %u\n", fi->FilterTrigger);
    ok(fi->FilterAction == RmNoRestart, "got %u\n", fi->FilterAction);
    ok(fi->cbNextOffset == 0, "final cbNextOffset = %lu\n", fi->cbNextOffset);
    ok((BYTE *)fi->strServiceShortName >= buf && (BYTE *)fi->strServiceShortName < buf + needed_bytes, "svc outside buf\n");
    ok(!wcscmp(fi->strServiceShortName, L"MySvc"), "got %s\n", wine_dbgstr_w(fi->strServiceShortName));

    /* Check RmGetList reflects RmStatusShutdownMasked on filtered self process */
    ret = RmRegisterResources(h, 0, NULL, 1, &self_proc, 0, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    count = ARRAY_SIZE(infos);
    ret = RmGetList(h, &needed, &count, infos, &reboot);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(count == 1, "got %u\n", count);
    ok((infos[0].AppStatus & RmStatusShutdownMasked) != 0, "got status %#lx\n", infos[0].AppStatus);

    /* Remove non-existent filter -> ERROR_FILE_NOT_FOUND */
    ret = RmRemoveFilter(h, L"does_not_exist.dll", NULL, NULL);
    ok(ret == ERROR_FILE_NOT_FOUND, "got %lu\n", ret);

    /* Remove all three filters */
    ret = RmRemoveFilter(h, L"c:\\test\\mod.dll", NULL, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmRemoveFilter(h, NULL, &self_proc, NULL);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmRemoveFilter(h, NULL, NULL, L"mysvc");
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    needed_bytes = 99;
    ret = RmGetFilterList(h, NULL, 0, &needed_bytes);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(needed_bytes == 0, "got %lu\n", needed_bytes);

    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
}

static UINT cb_calls;
static UINT cb_last_pct;
static BOOL cb_monotonic;

static void WINAPI status_callback(UINT pct)
{
    if (cb_calls > 0 && pct < cb_last_pct)
        cb_monotonic = FALSE;
    cb_last_pct = pct;
    cb_calls++;
}

static void test_state_machine_and_callbacks(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD h, ret;

    ret = RmStartSession(&h, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);

    /* RmRestart before RmShutdown -> ERROR_REQUEST_OUT_OF_SEQUENCE */
    ret = RmRestart(h, 0, NULL);
    ok(ret == ERROR_REQUEST_OUT_OF_SEQUENCE, "got %lu\n", ret);

    /* Invalid flags to RmShutdown -> ERROR_BAD_ARGUMENTS */
    ret = RmShutdown(h, 0x02, NULL);
    ok(ret == ERROR_BAD_ARGUMENTS, "got %lu\n", ret);

    /* Valid RmShutdown with WINAPI callback (verifies i386 stdcall stack balance!) */
    cb_calls = 0; cb_last_pct = 0; cb_monotonic = TRUE;
    ret = RmShutdown(h, 0, status_callback);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(cb_calls >= 2, "got %u calls\n", cb_calls);
    ok(cb_monotonic, "callback percentages not monotonic\n");
    ok(cb_last_pct == 100, "last pct = %u\n", cb_last_pct);

    /* RmRegisterResources after RmShutdown -> ERROR_REQUEST_OUT_OF_SEQUENCE */
    ret = RmRegisterResources(h, 0, NULL, 0, NULL, 0, NULL);
    ok(ret == ERROR_REQUEST_OUT_OF_SEQUENCE, "got %lu\n", ret);

    /* Valid RmRestart after RmShutdown with WINAPI callback */
    cb_calls = 0; cb_last_pct = 0; cb_monotonic = TRUE;
    ret = RmRestart(h, 0, status_callback);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ok(cb_calls == 4, "got %u calls\n", cb_calls);
    ok(cb_monotonic, "callback percentages not monotonic\n");
    ok(cb_last_pct == 100, "last pct = %u\n", cb_last_pct);

    /* RmShutdown after RmRestart -> ERROR_REQUEST_OUT_OF_SEQUENCE (even with bad flags) */
    ret = RmShutdown(h, 0, NULL);
    ok(ret == ERROR_REQUEST_OUT_OF_SEQUENCE, "got %lu\n", ret);
    ret = RmShutdown(h, 0x02, NULL);
    ok(ret == ERROR_REQUEST_OUT_OF_SEQUENCE, "bad flags in RESTART state got %lu\n", ret);

    /* RmCancelCurrentTask valid vs invalid */
    ret = RmCancelCurrentTask(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    ret = RmCancelCurrentTask(64);
    ok(ret == ERROR_INVALID_HANDLE, "got %lu\n", ret);

    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
}

static DWORD cancel_session_handle;

static void WINAPI cancel_in_callback(UINT pct)
{
    RmCancelCurrentTask(cancel_session_handle);
}

static void test_cancel_during_shutdown(void)
{
    WCHAR key[CCH_RM_SESSION_KEY + 1];
    DWORD h, ret;

    ret = RmStartSession(&h, 0, key);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
    cancel_session_handle = h;
    ret = RmShutdown(h, 0, cancel_in_callback);
    ok(ret == ERROR_CANCELLED, "expected ERROR_CANCELLED, got %lu\n", ret);
    ret = RmRestart(h, 0, cancel_in_callback);
    ok(ret == ERROR_CANCELLED, "expected ERROR_CANCELLED on restart, got %lu\n", ret);
    ret = RmEndSession(h);
    ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
}

START_TEST(rstrtmgr)
{
    test_struct_layouts();
    test_RmReserveHeap();
    test_session_lifecycle();
    test_join_and_secondary();
    test_register_and_get_list();
    test_filters();
    test_state_machine_and_callbacks();
    test_cancel_during_shutdown();
}
