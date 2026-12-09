/*
 * Copyright 2021 Dmitry Timoshkov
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
#include "winreg.h"
#include "winevt.h"
#include "wine/test.h"

static void test_EvtGetChannelConfigProperty(void)
{
    HKEY key;
    EVT_HANDLE config;
    DWORD size, ret;
    struct
    {
        EVT_VARIANT var;
        WCHAR buf[MAX_PATH];
    } path;

    ret = RegCreateKeyW(HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Services\\EventLog\\Winetest", &key);
    if (ret == ERROR_ACCESS_DENIED)
    {
        skip("Not enough privileges to modify HKLM\n");
        return;
    }
    ok(ret == ERROR_SUCCESS, "RegCreateKey error %lu\n", ret);

    config = EvtOpenChannelConfig(NULL, L"Winetest", 0);
    ok(config != NULL, "EvtOpenChannelConfig error %lu\n", GetLastError());

    ret = EvtGetChannelConfigProperty(config, EvtChannelLoggingConfigLogFilePath, 0, 0, NULL, &size);
    ok(!ret, "EvtGetChannelConfigProperty should fail\n");
    ok(GetLastError() == ERROR_INSUFFICIENT_BUFFER, "got %lu\n", GetLastError());
    ok(size < sizeof(path), "got %lu\n", size);

    memset(&path, 0, sizeof(path));
    path.var.Count = 0xdeadbeef;
    path.var.Type = 0xdeadbeef;
    ret = EvtGetChannelConfigProperty(config, EvtChannelLoggingConfigLogFilePath, 0, size, (EVT_VARIANT *)&path, &size);
    ok(ret, "EvtGetChannelConfigProperty error %lu\n", GetLastError());
    ok(path.var.Count == 0xdeadbeef, "got %lu\n", path.var.Count);
    ok(path.var.Type == EvtVarTypeString, "got %lu\n", path.var.Type);
    ok(size == sizeof(EVT_VARIANT) + (wcslen(path.var.StringVal) + 1) * sizeof(WCHAR), "got %lu\n", size);
    ok(path.var.StringVal == path.buf, "path.var.StringVal = %p, path.buf = %p\n", path.var.StringVal, path.buf);

    EvtClose(config);

    RegDeleteKeyW(key, L"");
    RegCloseKey(key);
}

static void test_handles_and_lifecycle(void)
{
    EVT_HANDLE bm;
    DWORD used = 0;
    WCHAR buf[64];
    BOOL ret;

    SetLastError(0xdeadbeef);
    ret = EvtClose(NULL);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "ret=%d err=%lu\n", ret, GetLastError());

    SetLastError(0xdeadbeef);
    ret = EvtClose((EVT_HANDLE)0xdeadbeef);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "ret=%d err=%lu\n", ret, GetLastError());

    bm = EvtCreateBookmark(NULL);
    ok(bm != NULL && GetLastError() == ERROR_SUCCESS, "bm=%p err=%lu\n", bm, GetLastError());

    /* Passing wrong handle type must fail with ERROR_INVALID_HANDLE */
    ret = EvtNextChannelPath(bm, ARRAY_SIZE(buf), buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "ret=%d err=%lu\n", ret, GetLastError());

    ret = EvtClose(bm);
    ok(ret && GetLastError() == ERROR_SUCCESS, "ret=%d err=%lu\n", ret, GetLastError());

    /* Double close must fail with ERROR_INVALID_HANDLE */
    ret = EvtClose(bm);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "ret=%d err=%lu\n", ret, GetLastError());

    /* EvtCancel */
    ret = EvtCancel(NULL);
    ok(ret && GetLastError() == ERROR_SUCCESS, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtCancel((EVT_HANDLE)0xdeadbeef);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "ret=%d err=%lu\n", ret, GetLastError());
}

static void test_session_and_extended_status(void)
{
    EVT_RPC_LOGIN login;
    EVT_HANDLE sess;
    WCHAR buf[128];
    DWORD used = 99;
    BOOL ret;

    memset(&login, 0, sizeof(login));

    sess = EvtOpenSession((EVT_LOGIN_CLASS)0, &login, 0, 0);
    ok(!sess && GetLastError() == ERROR_INVALID_PARAMETER, "sess=%p err=%lu\n", sess, GetLastError());

    sess = EvtOpenSession(EvtRpcLogin, NULL, 0, 0);
    ok(!sess && GetLastError() == ERROR_INVALID_PARAMETER, "sess=%p err=%lu\n", sess, GetLastError());

    sess = EvtOpenSession(EvtRpcLogin, &login, 0, 1);
    ok(!sess && GetLastError() == ERROR_INVALID_PARAMETER, "sess=%p err=%lu\n", sess, GetLastError());

    sess = EvtOpenSession(EvtRpcLogin, &login, 1000, 0);
    ok(!sess && GetLastError() == ERROR_NOT_SUPPORTED, "sess=%p err=%lu\n", sess, GetLastError());

    login.Server = (LPWSTR)L"localhost";
    sess = EvtOpenSession(EvtRpcLogin, &login, 0, 0);
    ok(sess != NULL && GetLastError() == ERROR_SUCCESS, "sess=%p err=%lu\n", sess, GetLastError());
    ok(EvtClose(sess), "EvtClose session failed\n");

    ret = EvtGetExtendedStatus(0, NULL, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetExtendedStatus(ARRAY_SIZE(buf), buf, NULL);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());

    used = 99;
    buf[0] = L'X';
    ret = EvtGetExtendedStatus(ARRAY_SIZE(buf), buf, &used);
    ok(ret && GetLastError() == ERROR_SUCCESS, "ret=%d err=%lu\n", ret, GetLastError());
    ok(used == 0 && buf[0] == L'\0', "used=%lu buf[0]=%#x\n", used, buf[0]);
}

static void test_channel_enum_and_config(void)
{
    EVT_HANDLE ch_enum, cfg;
    WCHAR name[256];
    DWORD used = 0, count = 0;
    BOOL found_app = FALSE, found_sys = FALSE, ret;
    HKEY key = NULL;
    EVT_VARIANT var;
    BYTE big_buf[512];

    ch_enum = EvtOpenChannelEnum(NULL, 1);
    ok(!ch_enum && GetLastError() == ERROR_INVALID_PARAMETER, "h=%p err=%lu\n", ch_enum, GetLastError());

    ch_enum = EvtOpenChannelEnum((EVT_HANDLE)0xdeadbeef, 0);
    ok(!ch_enum && GetLastError() == ERROR_INVALID_HANDLE, "h=%p err=%lu\n", ch_enum, GetLastError());

    ch_enum = EvtOpenChannelEnum(NULL, 0);
    ok(ch_enum != NULL && GetLastError() == ERROR_SUCCESS, "h=%p err=%lu\n", ch_enum, GetLastError());

    /* First item sizing with BufferSize == 0 must fail without advancing cursor */
    ret = EvtNextChannelPath(ch_enum, 0, NULL, &used);
    ok(!ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && used > 1,
       "ret=%d err=%lu used=%lu\n", ret, GetLastError(), used);

    for (;;)
    {
        used = 0;
        ret = EvtNextChannelPath(ch_enum, ARRAY_SIZE(name), name, &used);
        if (!ret)
        {
            ok(GetLastError() == ERROR_NO_MORE_ITEMS, "err=%lu\n", GetLastError());
            break;
        }
        ok(GetLastError() == ERROR_SUCCESS, "err=%lu\n", GetLastError());
        ok(used == wcslen(name) + 1, "used=%lu len=%Iu\n", used, wcslen(name));
        if (!_wcsicmp(name, L"Application")) found_app = TRUE;
        if (!_wcsicmp(name, L"System")) found_sys = TRUE;
        count++;
    }
    ok(count >= 2 && found_app && found_sys, "count=%lu app=%d sys=%d\n", count, found_app, found_sys);
    ok(EvtClose(ch_enum), "EvtClose enum failed\n");

    /* Nonexistent channel config */
    cfg = EvtOpenChannelConfig(NULL, L"NonExistentChannel_Kombucha_Test_XYZ", 0);
    ok(!cfg && GetLastError() == ERROR_EVT_CHANNEL_NOT_FOUND, "cfg=%p err=%lu\n", cfg, GetLastError());

    /* Create temporary channel to test Get/Set/Save */
    if (RegCreateKeyW(HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Services\\EventLog\\WinetestCfg", &key) == ERROR_SUCCESS)
    {
        cfg = EvtOpenChannelConfig(NULL, L"WinetestCfg", 0);
        ok(cfg != NULL, "EvtOpenChannelConfig failed %lu\n", GetLastError());

        /* Enabled */
        memset(&var, 0, sizeof(var));
        var.Count = 0x11223344;
        ret = EvtGetChannelConfigProperty(cfg, EvtChannelConfigEnabled, 0, sizeof(var), &var, &used);
        ok(ret && var.Type == EvtVarTypeBoolean && var.BooleanVal == TRUE && var.Count == 0x11223344,
           "ret=%d type=%lu val=%d cnt=%#lx\n", ret, var.Type, var.BooleanVal, var.Count);

        /* MaxSize default */
        memset(&var, 0, sizeof(var));
        ret = EvtGetChannelConfigProperty(cfg, EvtChannelLoggingConfigMaxSize, 0, sizeof(var), &var, &used);
        ok(ret && var.Type == EvtVarTypeUInt64 && var.UInt64Val == 20 * 1024 * 1024,
           "ret=%d type=%lu max=%I64u\n", ret, var.Type, var.UInt64Val);

        /* PublisherList is read-only -> ERROR_INVALID_OPERATION (4317) */
        ret = EvtGetChannelConfigProperty(cfg, EvtChannelPublisherList, 0, sizeof(big_buf), (PEVT_VARIANT)big_buf, &used);
        ok(ret && ((PEVT_VARIANT)big_buf)->Type == (EvtVarTypeString | EVT_VARIANT_TYPE_ARRAY),
           "ret=%d type=%#lx\n", ret, ((PEVT_VARIANT)big_buf)->Type);

        memset(&var, 0, sizeof(var));
        var.Type = EvtVarTypeNull;
        ret = EvtSetChannelConfigProperty(cfg, EvtChannelPublisherList, 0, &var);
        ok(!ret && GetLastError() == ERROR_INVALID_OPERATION, "ret=%d err=%lu\n", ret, GetLastError());

        /* Set MaxSize and Save, then reopen to verify persistence */
        memset(&var, 0, sizeof(var));
        var.Type = EvtVarTypeUInt64;
        var.UInt64Val = 4194304;
        ret = EvtSetChannelConfigProperty(cfg, EvtChannelLoggingConfigMaxSize, 0, &var);
        ok(ret && GetLastError() == ERROR_SUCCESS, "ret=%d err=%lu\n", ret, GetLastError());

        ret = EvtSaveChannelConfig(cfg, 0);
        ok(ret && GetLastError() == ERROR_SUCCESS, "ret=%d err=%lu\n", ret, GetLastError());
        EvtClose(cfg);

        cfg = EvtOpenChannelConfig(NULL, L"WinetestCfg", 0);
        ok(cfg != NULL, "reopen failed %lu\n", GetLastError());
        memset(&var, 0, sizeof(var));
        ret = EvtGetChannelConfigProperty(cfg, EvtChannelLoggingConfigMaxSize, 0, sizeof(var), &var, &used);
        ok(ret && var.Type == EvtVarTypeUInt64 && var.UInt64Val == 4194304,
           "reopen maxsize: ret=%d type=%lu val=%I64u\n", ret, var.Type, var.UInt64Val);
        EvtClose(cfg);

        RegDeleteKeyW(key, L"");
        RegCloseKey(key);
    }
}

static void test_publishers_metadata_and_arrays(void)
{
    HKEY pub_root = NULL, pub_key = NULL;
    EVT_HANDLE pub_enum, meta, arr, ev_enum;
    WCHAR name[256];
    DWORD used = 0, arr_size = 0;
    BOOL found = FALSE, ret;
    EVT_VARIANT var;
    BYTE buf[512];
    static const WCHAR test_guidW[] = L"{11223344-5566-7788-99AA-BBCCDDEEFF00}";
    static const WCHAR test_pubW[]  = L"KombuchaTestPublisher";
    static const WCHAR test_msgW[]  = L"%SystemRoot%\\System32\\kernel32.dll";

    /* Missing publisher -> ERROR_FILE_NOT_FOUND */
    meta = EvtOpenPublisherMetadata(NULL, L"NoSuchPublisher_Kombucha_XYZ", NULL, 0, 0);
    ok(!meta && GetLastError() == ERROR_FILE_NOT_FOUND, "meta=%p err=%lu\n", meta, GetLastError());

    /* Register temporary Crimson publisher */
    if (RegCreateKeyW(HKEY_LOCAL_MACHINE,
                      L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WINEVT\\Publishers", &pub_root) != ERROR_SUCCESS)
    {
        skip("Cannot write WINEVT\\Publishers\n");
        return;
    }
    if (RegCreateKeyW(pub_root, test_guidW, &pub_key) != ERROR_SUCCESS)
    {
        RegCloseKey(pub_root);
        skip("Cannot create test publisher key\n");
        return;
    }

    RegSetValueExW(pub_key, NULL, 0, REG_SZ, (const BYTE *)test_pubW, sizeof(test_pubW));
    RegSetValueExW(pub_key, L"MessageFileName", 0, REG_SZ, (const BYTE *)test_msgW, sizeof(test_msgW));

    /* Enumerate publishers */
    pub_enum = EvtOpenPublisherEnum(NULL, 0);
    ok(pub_enum != NULL, "EvtOpenPublisherEnum failed %lu\n", GetLastError());
    ret = EvtNextPublisherId(pub_enum, 0, NULL, &used);
    ok(!ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && used > 1,
       "ret=%d err=%lu used=%lu\n", ret, GetLastError(), used);

    for (;;)
    {
        ret = EvtNextPublisherId(pub_enum, ARRAY_SIZE(name), name, &used);
        if (!ret)
        {
            ok(GetLastError() == ERROR_NO_MORE_ITEMS, "err=%lu\n", GetLastError());
            break;
        }
        if (!_wcsicmp(name, test_pubW))
            found = TRUE;
    }
    ok(found, "test publisher not found in enum\n");
    ok(EvtClose(pub_enum), "EvtClose pub_enum failed\n");

    /* Open publisher metadata */
    meta = EvtOpenPublisherMetadata(NULL, test_pubW, NULL, 0, 0);
    ok(meta != NULL && GetLastError() == ERROR_SUCCESS, "meta=%p err=%lu\n", meta, GetLastError());

    /* Child-item property IDs must be rejected with ERROR_INVALID_PARAMETER */
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataChannelReferencePath, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataLevelName, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataTaskName, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataOpcodeName, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataKeywordName, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());

    /* GUID and MessageFilePath */
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataPublisherGuid, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == EvtVarTypeGuid && used == sizeof(EVT_VARIANT) + sizeof(GUID),
       "guid: ret=%d type=%lu used=%lu\n", ret, ((PEVT_VARIANT)buf)->Type, used);
    ok(((PEVT_VARIANT)buf)->GuidVal->Data1 == 0x11223344, "Data1=%#lx\n", ((PEVT_VARIANT)buf)->GuidVal->Data1);

    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataMessageFilePath, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == EvtVarTypeString && !wcscmp(((PEVT_VARIANT)buf)->StringVal, test_msgW),
       "msgfile: ret=%d\n", ret);

    /* Object array (Levels) */
    memset(&var, 0, sizeof(var));
    ret = EvtGetPublisherMetadataProperty(meta, EvtPublisherMetadataLevels, 0, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeEvtHandle && var.EvtHandleVal != NULL,
       "levels: ret=%d type=%lu h=%p\n", ret, var.Type, var.EvtHandleVal);
    arr = var.EvtHandleVal;

    ret = EvtGetObjectArraySize(arr, &arr_size);
    ok(ret && arr_size == 5, "arr_size: ret=%d size=%lu\n", ret, arr_size);

    ret = EvtGetObjectArrayProperty(arr, EvtPublisherMetadataLevelName, 0, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == EvtVarTypeString, "level0 name: ret=%d\n", ret);

    ret = EvtGetObjectArrayProperty(arr, EvtPublisherMetadataLevelValue, 0, 0, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeUInt32 && var.UInt32Val == 1, "level0 val: ret=%d val=%u\n", ret, var.UInt32Val);

    /* Mismatched property ID on Levels array -> ERROR_INVALID_PARAMETER */
    ret = EvtGetObjectArrayProperty(arr, EvtPublisherMetadataTaskName, 0, 0, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "mismatch: ret=%d err=%lu\n", ret, GetLastError());

    ok(EvtClose(arr), "EvtClose arr failed\n");

    /* Event metadata enum */
    ev_enum = EvtOpenEventMetadataEnum(meta, 0);
    ok(ev_enum != NULL, "EvtOpenEventMetadataEnum failed %lu\n", GetLastError());
    ok(EvtNextEventMetadata(ev_enum, 0) == NULL && GetLastError() == ERROR_NO_MORE_ITEMS,
       "err=%lu\n", GetLastError());
    ok(EvtClose(ev_enum), "EvtClose ev_enum failed\n");

    ok(EvtClose(meta), "EvtClose meta failed\n");

    RegDeleteKeyW(pub_key, L"");
    RegCloseKey(pub_key);
    RegCloseKey(pub_root);
}

static DWORD WINAPI dummy_sub_cb(EVT_SUBSCRIBE_NOTIFY_ACTION action, PVOID ctx, EVT_HANDLE ev)
{
    return ERROR_SUCCESS;
}

static void test_log_query_seek_render_bookmarks_format(void)
{
    WCHAR temp_dir[MAX_PATH], log_file[MAX_PATH], exp_file[MAX_PATH];
    EVT_HANDLE log_h, q, evs[4], bm, ctx_sys, ctx_user, ctx_vals, sub;
    HANDLE hfile, sig_ev;
    EVT_VARIANT var;
    BYTE buf[2048];
    WCHAR wbuf[2048];
    DWORD used = 0, prop_count = 0, returned = 0, written = 0;
    BOOL ret;

    static const WCHAR sample_eventsW[] =
        L"<Events>"
        L"<Event xmlns='http://schemas.microsoft.com/win/2004/08/events/event'>"
        L"<System><Provider Name='KombuchaProvider'/><EventID>1001</EventID><Version>0</Version>"
        L"<Level>4</Level><Task>0</Task><Opcode>0</Opcode><Keywords>0x8000000000000000</Keywords>"
        L"<TimeCreated SystemTime='2026-01-01T12:00:00.0000000Z'/><EventRecordID>10</EventRecordID>"
        L"<Correlation/><Execution ProcessID='1234' ThreadID='5678'/><Channel>Application</Channel>"
        L"<Computer>TESTHOST</Computer><Security/></System>"
        L"<EventData><Data Name='Key'>Alpha</Data><Data Name='Num'>42</Data></EventData></Event>"
        L"<Event xmlns='http://schemas.microsoft.com/win/2004/08/events/event'>"
        L"<System><Provider Name='KombuchaProvider'/><EventID>1002</EventID><Version>0</Version>"
        L"<Level>2</Level><Task>0</Task><Opcode>0</Opcode><Keywords>0x8000000000000000</Keywords>"
        L"<TimeCreated SystemTime='2026-01-01T12:01:00.0000000Z'/><EventRecordID>11</EventRecordID>"
        L"<Correlation/><Execution ProcessID='1234' ThreadID='5678'/><Channel>Application</Channel>"
        L"<Computer>TESTHOST</Computer><Security/></System>"
        L"<EventData><Data Name='Key'>Beta</Data></EventData></Event>"
        L"</Events>";

    /* EvtOpenLog validation */
    log_h = EvtOpenLog(NULL, L"Application", 0);
    ok(!log_h && GetLastError() == ERROR_INVALID_PARAMETER, "h=%p err=%lu\n", log_h, GetLastError());
    log_h = EvtOpenLog(NULL, L"Application", EvtOpenChannelPath | EvtOpenFilePath);
    ok(!log_h && GetLastError() == ERROR_INVALID_PARAMETER, "h=%p err=%lu\n", log_h, GetLastError());

    log_h = EvtOpenLog(NULL, L"Application", EvtOpenChannelPath);
    ok(log_h != NULL && GetLastError() == ERROR_SUCCESS, "h=%p err=%lu\n", log_h, GetLastError());

    /* EvtGetLogInfo validation: (0, non-NULL, &used) -> ERROR_INVALID_PARAMETER */
    ret = EvtGetLogInfo(log_h, EvtLogNumberOfLogRecords, 0, &var, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtGetLogInfo(log_h, EvtLogNumberOfLogRecords, 0, NULL, &used);
    ok(!ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && used == sizeof(EVT_VARIANT),
       "ret=%d err=%lu used=%lu\n", ret, GetLastError(), used);
    ret = EvtGetLogInfo(log_h, EvtLogNumberOfLogRecords, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeUInt64, "ret=%d type=%lu\n", ret, var.Type);
    ret = EvtGetLogInfo(log_h, EvtLogFull, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeBoolean && var.BooleanVal == FALSE, "ret=%d type=%lu\n", ret, var.Type);
    ok(EvtClose(log_h), "EvtClose log failed\n");

    /* Write sample log file to temp dir and test full file log + query + seek + render + bookmark + format */
    GetTempPathW(ARRAY_SIZE(temp_dir), temp_dir);
    swprintf(log_file, ARRAY_SIZE(log_file), L"%swevt_sample_%lu.evtx", temp_dir, GetCurrentProcessId());
    swprintf(exp_file, ARRAY_SIZE(exp_file), L"%swevt_export_%lu.evtx", temp_dir, GetCurrentProcessId());
    DeleteFileW(log_file);
    DeleteFileW(exp_file);

    hfile = CreateFileW(log_file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hfile != INVALID_HANDLE_VALUE, "CreateFileW failed %lu\n", GetLastError());
    {
        WORD bom = 0xfeff;
        WriteFile(hfile, &bom, sizeof(bom), &written, NULL);
        WriteFile(hfile, sample_eventsW, (DWORD)(wcslen(sample_eventsW) * sizeof(WCHAR)), &written, NULL);
    }
    CloseHandle(hfile);

    /* EvtExportLog validation & round-trip */
    ret = EvtExportLog(NULL, log_file, L"*", exp_file, 0);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtExportLog(NULL, log_file, L"*", exp_file, EvtExportLogFilePath);
    ok(ret && GetLastError() == ERROR_SUCCESS, "export ret=%d err=%lu\n", ret, GetLastError());

    /* EvtArchiveExportedLog */
    ret = EvtArchiveExportedLog(NULL, exp_file, 0, 0);
    ok(ret && GetLastError() == ERROR_SUCCESS, "archive ret=%d err=%lu\n", ret, GetLastError());

    /* EvtOpenLog on exported file */
    log_h = EvtOpenLog(NULL, exp_file, EvtOpenFilePath);
    ok(log_h != NULL, "EvtOpenLog file failed %lu\n", GetLastError());
    ret = EvtGetLogInfo(log_h, EvtLogNumberOfLogRecords, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeUInt64 && var.UInt64Val == 2,
       "file rec count: ret=%d val=%I64u\n", ret, var.UInt64Val);
    ret = EvtGetLogInfo(log_h, EvtLogOldestRecordNumber, sizeof(var), &var, &used);
    ok(ret && var.Type == EvtVarTypeUInt64 && var.UInt64Val == 10,
       "oldest rec: ret=%d val=%I64u\n", ret, var.UInt64Val);
    ok(EvtClose(log_h), "EvtClose file log failed\n");

    /* EvtClearLog validation */
    ret = EvtClearLog(NULL, L"Application", NULL, 1);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtClearLog(NULL, NULL, NULL, 0);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "ret=%d err=%lu\n", ret, GetLastError());

    /* EvtQuery validation */
    q = EvtQuery(NULL, L"Application", L"*", 0);
    ok(!q && GetLastError() == ERROR_INVALID_PARAMETER, "q=%p err=%lu\n", q, GetLastError());
    q = EvtQuery(NULL, L"Application", L"*", EvtQueryChannelPath | EvtQueryFilePath);
    ok(!q && GetLastError() == ERROR_INVALID_PARAMETER, "q=%p err=%lu\n", q, GetLastError());
    q = EvtQuery(NULL, L"Application", L"*", EvtQueryChannelPath | EvtQueryForwardDirection | EvtQueryReverseDirection);
    ok(!q && GetLastError() == ERROR_INVALID_PARAMETER, "q=%p err=%lu\n", q, GetLastError());

    /* Query exported file */
    q = EvtQuery(NULL, exp_file, L"*", EvtQueryFilePath | EvtQueryForwardDirection);
    ok(q != NULL && GetLastError() == ERROR_SUCCESS, "EvtQuery file failed %lu\n", GetLastError());

    /* EvtGetQueryInfo */
    ret = EvtGetQueryInfo(q, EvtQueryNames, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == (EvtVarTypeString | EVT_VARIANT_TYPE_ARRAY) && ((PEVT_VARIANT)buf)->Count == 1,
       "query names: ret=%d type=%#lx cnt=%lu\n", ret, ((PEVT_VARIANT)buf)->Type, ((PEVT_VARIANT)buf)->Count);
    ret = EvtGetQueryInfo(q, EvtQueryStatuses, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == (EvtVarTypeUInt32 | EVT_VARIANT_TYPE_ARRAY) &&
       ((PEVT_VARIANT)buf)->Count == 1 && ((PEVT_VARIANT)buf)->UInt32Arr[0] == ERROR_SUCCESS,
       "query statuses: ret=%d\n", ret);

    /* EvtNext rejects non-zero flags */
    returned = 99;
    ret = EvtNext(q, 1, evs, 0, 1, &returned);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "EvtNext flags!=0: ret=%d err=%lu\n", ret, GetLastError());

    /* EvtNext */
    returned = 0;
    ret = EvtNext(q, 2, evs, 0, 0, &returned);
    ok(ret && returned == 2 && GetLastError() == ERROR_SUCCESS, "EvtNext ret=%d cnt=%lu err=%lu\n", ret, returned, GetLastError());

    /* End of query -> ERROR_NO_MORE_ITEMS */
    returned = 99;
    ret = EvtNext(q, 1, &evs[2], 0, 0, &returned);
    ok(!ret && returned == 0 && GetLastError() == ERROR_NO_MORE_ITEMS, "ret=%d cnt=%lu err=%lu\n", ret, returned, GetLastError());

    /* EvtGetEventInfo */
    ret = EvtGetEventInfo(evs[0], EvtEventQueryIDs, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == (EvtVarTypeUInt32 | EVT_VARIANT_TYPE_ARRAY) && ((PEVT_VARIANT)buf)->Count == 1,
       "EvtEventQueryIDs ret=%d\n", ret);
    ret = EvtGetEventInfo(evs[0], EvtEventPath, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == EvtVarTypeString && !wcscmp(((PEVT_VARIANT)buf)->StringVal, L"Application"),
       "EvtEventPath ret=%d\n", ret);

    /* Bookmarks: empty -> render -> update -> render */
    bm = EvtCreateBookmark(NULL);
    ok(bm != NULL, "EvtCreateBookmark(NULL) failed %lu\n", GetLastError());
    ret = EvtRender(NULL, bm, EvtRenderBookmark, 0, NULL, &used, &prop_count);
    ok(!ret && GetLastError() == ERROR_INSUFFICIENT_BUFFER && used > 0, "bm size: ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtRender(NULL, bm, EvtRenderBookmark, sizeof(wbuf), wbuf, &used, &prop_count);
    ok(ret && !wcscmp(wbuf, L"<BookmarkList></BookmarkList>"), "empty bm=%s\n", wine_dbgstr_w(wbuf));

    ret = EvtUpdateBookmark(bm, evs[0]);
    ok(ret && GetLastError() == ERROR_SUCCESS, "EvtUpdateBookmark failed %lu\n", GetLastError());
    ret = EvtRender(NULL, bm, EvtRenderBookmark, sizeof(wbuf), wbuf, &used, &prop_count);
    ok(ret && wcsstr(wbuf, L"RecordId='10'") != NULL, "updated bm=%s\n", wine_dbgstr_w(wbuf));

    /* EvtSeek validation & 24-byte i386 stack purge check */
    ret = EvtSeek(q, 0, NULL, 100, EvtSeekRelativeToFirst);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "timeout!=0: ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtSeek(q, 0, bm, 0, EvtSeekRelativeToFirst);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "non-NULL bm with First: ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtSeek(q, 0, NULL, 0, EvtSeekRelativeToBookmark);
    ok(!ret && GetLastError() == ERROR_INVALID_HANDLE, "NULL bm with Bookmark: ret=%d err=%lu\n", ret, GetLastError());

    ret = EvtSeek(q, 1, bm, 0, EvtSeekRelativeToBookmark);
    ok(ret && GetLastError() == ERROR_SUCCESS, "seek bookmark+1: ret=%d err=%lu\n", ret, GetLastError());
    returned = 0;
    ret = EvtNext(q, 1, &evs[2], 0, 0, &returned);
    ok(ret && returned == 1, "next after seek: ret=%d cnt=%lu\n", ret, returned);

    /* EvtSeek extreme 64-bit signed overflow saturation & EvtSeekStrict */
    ret = EvtSeek(q, 0x7fffffffffffffffLL, NULL, 0, EvtSeekRelativeToLast | EvtSeekStrict);
    ok(!ret && GetLastError() == ERROR_NO_MORE_ITEMS, "seek overflow strict: ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtSeek(q, 0x7fffffffffffffffLL, NULL, 0, EvtSeekRelativeToLast);
    ok(ret && GetLastError() == ERROR_SUCCESS, "seek overflow clamp: ret=%d err=%lu\n", ret, GetLastError());
    ret = EvtNext(q, 1, &evs[3], 0, 0, &returned);
    ok(!ret && GetLastError() == ERROR_NO_MORE_ITEMS, "after max-clamp should be at end: err=%lu\n", GetLastError());
    ret = EvtSeek(q, (-0x7fffffffffffffffLL - 1), NULL, 0, EvtSeekRelativeToCurrent);
    ok(ret && GetLastError() == ERROR_SUCCESS, "seek min clamp: ret=%d err=%lu\n", ret, GetLastError());

    /* EvtCreateRenderContext validation & EvtRender Values/Xml */
    ctx_vals = EvtCreateRenderContext(0, NULL, EvtRenderContextValues);
    ok(!ctx_vals && GetLastError() == ERROR_INVALID_PARAMETER, "err=%lu\n", GetLastError());
    {
        LPCWSTR xpaths[2] = { L"Event/System/EventID", L"Event/EventData/Data[@Name='Key']" };
        ctx_sys = EvtCreateRenderContext(1, xpaths, EvtRenderContextSystem);
        ok(!ctx_sys && GetLastError() == ERROR_INVALID_PARAMETER, "System with paths should fail: err=%lu\n", GetLastError());

        ctx_sys = EvtCreateRenderContext(0, NULL, EvtRenderContextSystem);
        ok(ctx_sys != NULL, "System ctx failed %lu\n", GetLastError());
        ctx_user = EvtCreateRenderContext(0, NULL, EvtRenderContextUser);
        ok(ctx_user != NULL, "User ctx failed %lu\n", GetLastError());
        ctx_vals = EvtCreateRenderContext(2, xpaths, EvtRenderContextValues);
        ok(ctx_vals != NULL, "Values ctx failed %lu\n", GetLastError());
    }

    ret = EvtRender(ctx_sys, evs[2], EvtRenderEventValues, sizeof(buf), buf, &used, &prop_count);
    ok(ret && prop_count == EvtSystemPropertyIdEND, "sys render: ret=%d cnt=%lu\n", ret, prop_count);
    ok(((PEVT_VARIANT)buf)[EvtSystemEventID].UInt16Val == 1002, "eventID=%u\n", ((PEVT_VARIANT)buf)[EvtSystemEventID].UInt16Val);
    ok(((PEVT_VARIANT)buf)[EvtSystemEventRecordId].UInt64Val == 11, "recID=%I64u\n", ((PEVT_VARIANT)buf)[EvtSystemEventRecordId].UInt64Val);

    ret = EvtRender(ctx_vals, evs[0], EvtRenderEventValues, sizeof(buf), buf, &used, &prop_count);
    ok(ret && prop_count == 2, "vals render: ret=%d cnt=%lu\n", ret, prop_count);
    ok(((PEVT_VARIANT)buf)[0].UInt16Val == 1001, "xpath EventID=%u\n", ((PEVT_VARIANT)buf)[0].UInt16Val);
    ok(((PEVT_VARIANT)buf)[1].Type == EvtVarTypeString && !wcscmp(((PEVT_VARIANT)buf)[1].StringVal, L"Alpha"),
       "xpath Data Key=%s\n", wine_dbgstr_w(((PEVT_VARIANT)buf)[1].StringVal));

    ret = EvtRender(ctx_user, evs[0], EvtRenderEventValues, sizeof(buf), buf, &used, &prop_count);
    ok(ret && prop_count == 2 && !wcscmp(((PEVT_VARIANT)buf)[1].StringVal, L"42"),
       "user render: ret=%d cnt=%lu\n", ret, prop_count);

    ret = EvtRender(NULL, evs[0], EvtRenderEventXml, sizeof(wbuf), wbuf, &used, &prop_count);
    ok(ret && prop_count == 1 && wcsstr(wbuf, L"<EventID>1001</EventID>") != NULL,
       "xml render: ret=%d\n", ret);

    /* EvtFormatMessage validation & formatting */
    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, 0, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "flags=0: err=%lu\n", GetLastError());
    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, 10, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "flags=10: err=%lu\n", GetLastError());
    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, EvtFormatMessageXml, 0, NULL, NULL);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "both NULL: err=%lu\n", GetLastError());
    ret = EvtFormatMessage(NULL, evs[0], 100, 0, NULL, EvtFormatMessageId, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "Id with Event: err=%lu\n", GetLastError());

    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, EvtFormatMessageLevel, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(ret && !wcscmp(wbuf, L"Information") && used == wcslen(L"Information") + 1,
       "format level: ret=%d str=%s used=%lu\n", ret, wine_dbgstr_w(wbuf), used);

    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, EvtFormatMessageChannel, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(ret && !wcscmp(wbuf, L"Application") && used == wcslen(L"Application") + 1,
       "format channel: ret=%d str=%s used=%lu\n", ret, wine_dbgstr_w(wbuf), used);

    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, EvtFormatMessageProvider, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(ret && !wcscmp(wbuf, L"KombuchaProvider") && used == wcslen(L"KombuchaProvider") + 1,
       "format provider: ret=%d str=%s used=%lu\n", ret, wine_dbgstr_w(wbuf), used);

    ret = EvtFormatMessage(NULL, evs[0], 0, 0, NULL, EvtFormatMessageXml, ARRAY_SIZE(wbuf), wbuf, &used);
    ok(ret && used == wcslen(wbuf) + 1 && wcsstr(wbuf, L"KombuchaProvider") != NULL,
       "format xml: ret=%d used=%lu\n", ret, used);

    /* EvtSubscribe validation */
    sig_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    sub = EvtSubscribe(NULL, NULL, L"Application", L"*", NULL, NULL, NULL, EvtSubscribeToFutureEvents);
    ok(!sub && GetLastError() == ERROR_INVALID_PARAMETER, "both NULL: err=%lu\n", GetLastError());
    sub = EvtSubscribe(NULL, sig_ev, L"Application", L"*", NULL, NULL, dummy_sub_cb, EvtSubscribeToFutureEvents);
    ok(!sub && GetLastError() == ERROR_INVALID_PARAMETER, "both non-NULL: err=%lu\n", GetLastError());
    sub = EvtSubscribe(NULL, sig_ev, L"Application", L"*", bm, NULL, NULL, EvtSubscribeToFutureEvents);
    ok(!sub && GetLastError() == ERROR_INVALID_PARAMETER, "bm with Future: err=%lu\n", GetLastError());
    sub = EvtSubscribe(NULL, sig_ev, L"Application", L"*", NULL, NULL, NULL, EvtSubscribeStartAfterBookmark);
    ok(!sub && GetLastError() == ERROR_INVALID_PARAMETER, "NULL bm with AfterBookmark: err=%lu\n", GetLastError());

    sub = EvtSubscribe(NULL, sig_ev, L"Application", L"*", NULL, NULL, NULL, EvtSubscribeToFutureEvents);
    ok(sub != NULL && GetLastError() == ERROR_SUCCESS, "valid pull sub failed %lu\n", GetLastError());
    ok(EvtClose(sub), "EvtClose sub failed\n");
    CloseHandle(sig_ev);

    /* Push subscription + EvtGetQueryInfo + EvtClose */
    sub = EvtSubscribe(NULL, NULL, L"Application", L"*", NULL, NULL, dummy_sub_cb, EvtSubscribeToFutureEvents);
    ok(sub != NULL && GetLastError() == ERROR_SUCCESS, "valid push sub failed %lu\n", GetLastError());
    ret = EvtGetQueryInfo(sub, EvtQueryNames, sizeof(buf), (PEVT_VARIANT)buf, &used);
    ok(ret && ((PEVT_VARIANT)buf)->Type == (EvtVarTypeString | EVT_VARIANT_TYPE_ARRAY),
       "push sub query names: ret=%d\n", ret);
    ok(EvtClose(sub), "EvtClose push sub failed\n");

    /* Bookmark XML parsing round-trip & malformed XML rejection */
    {
        EVT_HANDLE bm2;
        bm2 = EvtCreateBookmark(L"not valid xml");
        ok(!bm2 && GetLastError() == ERROR_EVT_INVALID_EVENT_DATA, "bad bm: h=%p err=%lu\n", bm2, GetLastError());
        bm2 = EvtCreateBookmark(L"<BookmarkList><Bookmark Channel='Application' RecordId='10' IsCurrent='true'/></BookmarkList>");
        ok(bm2 != NULL && GetLastError() == ERROR_SUCCESS, "parsed bm failed %lu\n", GetLastError());
        ret = EvtRender(NULL, bm2, EvtRenderBookmark, sizeof(wbuf), wbuf, &used, &prop_count);
        ok(ret && wcsstr(wbuf, L"RecordId='10'") != NULL, "parsed bm render=%s\n", wine_dbgstr_w(wbuf));
        ok(EvtClose(bm2), "EvtClose bm2 failed\n");
    }

    EvtClose(ctx_vals);
    EvtClose(ctx_user);
    EvtClose(ctx_sys);
    EvtClose(bm);
    EvtClose(evs[2]);
    EvtClose(evs[1]);
    EvtClose(evs[0]);
    EvtClose(q);
    DeleteFileW(log_file);
    DeleteFileW(exp_file);
}

START_TEST(wevtapi)
{
    test_EvtGetChannelConfigProperty();
    test_handles_and_lifecycle();
    test_session_and_extended_status();
    test_channel_enum_and_config();
    test_publishers_metadata_and_arrays();
    test_log_query_seek_render_bookmarks_format();
}
