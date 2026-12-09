/*
 * Copyright (C) 2023 Paul Gofman for CodeWeavers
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
#include <stdlib.h>

#include <ntstatus.h>
#define WIN32_NO_STATUS
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <winternl.h>
#include <fileapifromapp.h>
#include <ioringapi.h>

#include "wine/test.h"

static HRESULT (WINAPI *pQueryIoRingCapabilities)(IORING_CAPABILITIES *);
static BOOL   (WINAPI *pCopyFileFromAppW)(LPCWSTR, LPCWSTR, BOOL);
static BOOL   (WINAPI *pCreateDirectoryFromAppW)(LPCWSTR, LPSECURITY_ATTRIBUTES);
static HANDLE (WINAPI *pCreateFileFromAppW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static HANDLE (WINAPI *pCreateFile2FromAppW)(LPCWSTR, DWORD, DWORD, DWORD, LPCREATEFILE2_EXTENDED_PARAMETERS);
static BOOL   (WINAPI *pDeleteFileFromAppW)(LPCWSTR);
static HANDLE (WINAPI *pFindFirstFileExFromAppW)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
static BOOL   (WINAPI *pGetFileAttributesExFromAppW)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
static BOOL   (WINAPI *pMoveFileFromAppW)(LPCWSTR, LPCWSTR);
static BOOL   (WINAPI *pRemoveDirectoryFromAppW)(LPCWSTR);
static BOOL   (WINAPI *pReplaceFileFromAppW)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPVOID, LPVOID);
static BOOL   (WINAPI *pSetFileAttributesFromAppW)(LPCWSTR, DWORD);
static BOOL   (WINAPI *pGetFileInformationByName)(PCWSTR, FILE_INFO_BY_NAME_CLASS, PVOID, ULONG);

static void test_ioring_caps(void)
{
    IORING_CAPABILITIES caps;
    HRESULT hr;

    if (!pQueryIoRingCapabilities)
    {
        win_skip("QueryIoRingCapabilities is not available, skipping tests.\n");
        return;
    }

    memset(&caps, 0xcc, sizeof(caps));
    hr = pQueryIoRingCapabilities(&caps);
    ok(hr == S_OK, "got %#lx.\n", hr);
    ok(caps.MaxVersion >= IORING_VERSION_1, "got version %u.\n", caps.MaxVersion);
    ok(caps.MaxSubmissionQueueSize > 0, "got sq size %u.\n", caps.MaxSubmissionQueueSize);
    ok(caps.MaxCompletionQueueSize > 0, "got cq size %u.\n", caps.MaxCompletionQueueSize);
    hr = pQueryIoRingCapabilities(NULL);
    ok(hr == E_POINTER, "got %#lx.\n", hr);
}

static void test_file_fromapp(void)
{
    static const char * const fromapp_exports[] =
    {
        "CopyFileFromAppW",
        "CreateDirectoryFromAppW",
        "CreateFile2FromAppW",
        "CreateFileFromAppW",
        "DeleteFileFromAppW",
        "FindFirstFileExFromAppW",
        "GetFileAttributesExFromAppW",
        "MoveFileFromAppW",
        "RemoveDirectoryFromAppW",
        "ReplaceFileFromAppW",
        "SetFileAttributesFromAppW",
    };
    WCHAR tmpdir[MAX_PATH], dir[MAX_PATH], f1[MAX_PATH], f2[MAX_PATH], f3[MAX_PATH], backup[MAX_PATH], pattern[MAX_PATH];
    CREATEFILE2_EXTENDED_PARAMETERS ext;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    WIN32_FIND_DATAW fd;
    HMODULE hapi;
    HANDLE h, hfind;
    DWORD written;
    unsigned int i;
    BOOL ret;

    /* Verify apiset dynamic resolution */
    hapi = LoadLibraryA("api-ms-win-core-file-fromapp-l1-1-0.dll");
    ok(hapi != NULL, "LoadLibrary(api-ms-win-core-file-fromapp-l1-1-0) failed: %lu\n", GetLastError());
    if (hapi)
    {
        for (i = 0; i < ARRAY_SIZE(fromapp_exports); i++)
            ok(GetProcAddress(hapi, fromapp_exports[i]) != NULL,
               "api-ms-win-core-file-fromapp-l1-1-0!%s missing\n", fromapp_exports[i]);
        FreeLibrary(hapi);
    }

    ok(GetTempPathW(ARRAY_SIZE(tmpdir), tmpdir) != 0, "GetTempPathW failed\n");
    swprintf(dir, ARRAY_SIZE(dir), L"%sfromapp_test_%lu", tmpdir, GetCurrentProcessId());
    swprintf(f1, ARRAY_SIZE(f1), L"%s\\file1.txt", dir);
    swprintf(f2, ARRAY_SIZE(f2), L"%s\\file2.txt", dir);
    swprintf(f3, ARRAY_SIZE(f3), L"%s\\file3.txt", dir);
    swprintf(backup, ARRAY_SIZE(backup), L"%s\\backup.txt", dir);
    swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\*.txt", dir);

    RemoveDirectoryW(dir);

    /* CreateDirectoryFromAppW */
    SetLastError(0xdeadbeef);
    ret = pCreateDirectoryFromAppW(dir, NULL);
    ok(ret && GetLastError() == ERROR_SUCCESS, "CreateDirectoryFromAppW ret=%d err=%lu\n", ret, GetLastError());

    /* CreateFileFromAppW */
    SetLastError(0xdeadbeef);
    h = pCreateFileFromAppW(f1, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(h != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS, "CreateFileFromAppW h=%p err=%lu\n", h, GetLastError());
    ok(WriteFile(h, "hello", 5, &written, NULL) && written == 5, "WriteFile failed\n");
    CloseHandle(h);

    /* CreateFile2FromAppW */
    memset(&ext, 0, sizeof(ext));
    ext.dwSize = sizeof(ext);
    ext.dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    SetLastError(0xdeadbeef);
    h = pCreateFile2FromAppW(f2, GENERIC_READ | GENERIC_WRITE, 0, CREATE_ALWAYS, &ext);
    ok(h != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS, "CreateFile2FromAppW h=%p err=%lu\n", h, GetLastError());
    ok(WriteFile(h, "world!!", 7, &written, NULL) && written == 7, "WriteFile failed\n");
    CloseHandle(h);

    /* GetFileAttributesExFromAppW */
    SetLastError(0xdeadbeef);
    ret = pGetFileAttributesExFromAppW(f1, GetFileExInfoStandard, &fad);
    ok(ret && GetLastError() == ERROR_SUCCESS, "GetFileAttributesExFromAppW ret=%d err=%lu\n", ret, GetLastError());
    ok(fad.nFileSizeLow == 5, "size = %lu\n", fad.nFileSizeLow);

    /* SetFileAttributesFromAppW */
    SetLastError(0xdeadbeef);
    ret = pSetFileAttributesFromAppW(f1, FILE_ATTRIBUTE_READONLY);
    ok(ret && GetLastError() == ERROR_SUCCESS, "SetFileAttributesFromAppW ret=%d err=%lu\n", ret, GetLastError());
    ret = pGetFileAttributesExFromAppW(f1, GetFileExInfoStandard, &fad);
    ok(ret && (fad.dwFileAttributes & FILE_ATTRIBUTE_READONLY), "attrs = %#lx\n", fad.dwFileAttributes);
    SetLastError(0xdeadbeef);
    ret = pSetFileAttributesFromAppW(f1, FILE_ATTRIBUTE_NORMAL);
    ok(ret && GetLastError() == ERROR_SUCCESS, "SetFileAttributesFromAppW clear ret=%d err=%lu\n", ret, GetLastError());

    /* FindFirstFileExFromAppW */
    SetLastError(0xdeadbeef);
    hfind = pFindFirstFileExFromAppW(pattern, FindExInfoStandard, &fd, FindExSearchNameMatch, NULL, 0);
    ok(hfind != INVALID_HANDLE_VALUE && GetLastError() == ERROR_SUCCESS,
       "FindFirstFileExFromAppW h=%p err=%lu\n", hfind, GetLastError());
    if (hfind != INVALID_HANDLE_VALUE) FindClose(hfind);

    /* CopyFileFromAppW */
    SetLastError(0xdeadbeef);
    ret = pCopyFileFromAppW(f1, f3, TRUE);
    ok(ret && GetLastError() == ERROR_SUCCESS, "CopyFileFromAppW ret=%d err=%lu\n", ret, GetLastError());
    ret = pCopyFileFromAppW(f1, f3, TRUE);
    ok(!ret && GetLastError() == ERROR_FILE_EXISTS, "CopyFileFromAppW dup ret=%d err=%lu\n", ret, GetLastError());

    /* ReplaceFileFromAppW */
    SetLastError(0xdeadbeef);
    ret = pReplaceFileFromAppW(f1, f2, backup, 0, NULL, NULL);
    ok(ret && GetLastError() == ERROR_SUCCESS, "ReplaceFileFromAppW ret=%d err=%lu\n", ret, GetLastError());
    ret = pGetFileAttributesExFromAppW(f1, GetFileExInfoStandard, &fad);
    ok(ret && fad.nFileSizeLow == 7, "replaced size = %lu\n", fad.nFileSizeLow);

    /* MoveFileFromAppW */
    SetLastError(0xdeadbeef);
    ret = pMoveFileFromAppW(f3, f2);
    ok(ret && GetLastError() == ERROR_SUCCESS, "MoveFileFromAppW ret=%d err=%lu\n", ret, GetLastError());

    /* DeleteFileFromAppW */
    SetLastError(0xdeadbeef);
    ret = pDeleteFileFromAppW(f1);
    ok(ret && GetLastError() == ERROR_SUCCESS, "DeleteFileFromAppW f1 ret=%d err=%lu\n", ret, GetLastError());
    ret = pDeleteFileFromAppW(f2);
    ok(ret && GetLastError() == ERROR_SUCCESS, "DeleteFileFromAppW f2 ret=%d err=%lu\n", ret, GetLastError());
    ret = pDeleteFileFromAppW(backup);
    ok(ret && GetLastError() == ERROR_SUCCESS, "DeleteFileFromAppW backup ret=%d err=%lu\n", ret, GetLastError());

    /* Failure propagation */
    ret = pDeleteFileFromAppW(f1);
    ok(!ret && GetLastError() == ERROR_FILE_NOT_FOUND, "DeleteFileFromAppW missing ret=%d err=%lu\n", ret, GetLastError());

    /* RemoveDirectoryFromAppW */
    SetLastError(0xdeadbeef);
    ret = pRemoveDirectoryFromAppW(dir);
    ok(ret && GetLastError() == ERROR_SUCCESS, "RemoveDirectoryFromAppW ret=%d err=%lu\n", ret, GetLastError());
}

static void test_GetFileInformationByName(void)
{
    typedef BOOL (WINAPI *get_info_by_name_fn)(PCWSTR, FILE_INFO_BY_NAME_CLASS, PVOID, ULONG);
    HMODULE hk32 = GetModuleHandleA("kernel32.dll");
    get_info_by_name_fn pGetFileInformationByName_k32 = (void *)GetProcAddress(hk32, "GetFileInformationByName");
    WCHAR tmpdir[MAX_PATH], dir[MAX_PATH], file[MAX_PATH], link[MAX_PATH], missing[MAX_PATH];
    FILE_STAT_INFORMATION st;
    FILE_STAT_LX_INFORMATION lx;
    FILE_CASE_SENSITIVE_INFORMATION cs;
    FILE_STAT_BASIC_INFORMATION basic;
    DWORD written;
    HANDLE h;
    BOOL ret;

    ok(pGetFileInformationByName_k32 != NULL, "kernel32!GetFileInformationByName not exported\n");

    ok(GetTempPathW(ARRAY_SIZE(tmpdir), tmpdir) != 0, "GetTempPathW failed\n");
    swprintf(dir, ARRAY_SIZE(dir), L"%sfiname_test_%lu", tmpdir, GetCurrentProcessId());
    swprintf(file, ARRAY_SIZE(file), L"%s\\target.bin", dir);
    swprintf(link, ARRAY_SIZE(link), L"%s\\symlink.bin", dir);
    swprintf(missing, ARRAY_SIZE(missing), L"%s\\nonexistent.bin", dir);

    CreateDirectoryW(dir, NULL);
    h = CreateFileW(file, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(h != INVALID_HANDLE_VALUE, "CreateFileW failed: %lu\n", GetLastError());
    ok(WriteFile(h, "0123456789abc", 13, &written, NULL) && written == 13, "WriteFile failed\n");
    CloseHandle(h);

    /* Invalid class -> ERROR_INVALID_PARAMETER */
    SetLastError(0xdeadbeef);
    ret = pGetFileInformationByName(file, MaximumFileInfoByNameClass, &st, sizeof(st));
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "invalid class ret=%d err=%lu\n", ret, GetLastError());

    /* Undersized buffers -> ERROR_BAD_LENGTH (24) BEFORE path check */
    SetLastError(0xdeadbeef);
    ret = pGetFileInformationByName(missing, FileStatByNameInfo, &st, sizeof(st) - 1);
    ok(!ret && GetLastError() == ERROR_BAD_LENGTH, "stat short ret=%d err=%lu\n", ret, GetLastError());
    ret = pGetFileInformationByName(missing, FileStatLxByNameInfo, &lx, sizeof(lx) - 1);
    ok(!ret && GetLastError() == ERROR_BAD_LENGTH, "statlx short ret=%d err=%lu\n", ret, GetLastError());
    ret = pGetFileInformationByName(missing, FileCaseSensitiveByNameInfo, &cs, sizeof(cs) - 1);
    ok(!ret && GetLastError() == ERROR_BAD_LENGTH, "cs short ret=%d err=%lu\n", ret, GetLastError());
    ret = pGetFileInformationByName(missing, FileStatBasicByNameInfo, &basic, sizeof(basic) - 1);
    ok(!ret && GetLastError() == ERROR_BAD_LENGTH, "statbasic short ret=%d err=%lu\n", ret, GetLastError());

    /* Non-existent file -> ERROR_FILE_NOT_FOUND */
    ret = pGetFileInformationByName(missing, FileStatByNameInfo, &st, sizeof(st));
    ok(!ret && GetLastError() == ERROR_FILE_NOT_FOUND, "missing ret=%d err=%lu\n", ret, GetLastError());

    /* Query regular file across all 4 classes */
    memset(&st, 0xaa, sizeof(st));
    ret = pGetFileInformationByName(file, FileStatByNameInfo, &st, sizeof(st));
    ok(ret, "FileStatByNameInfo failed: %lu\n", GetLastError());
    ok(st.EndOfFile.QuadPart == 13, "EndOfFile = %I64d\n", st.EndOfFile.QuadPart);
    ok(st.FileId.QuadPart != 0, "FileId = 0\n");
    ok(!(st.FileAttributes & FILE_ATTRIBUTE_DIRECTORY), "attrs = %#lx\n", st.FileAttributes);
    ok(st.ReparseTag == 0, "ReparseTag = %#lx\n", st.ReparseTag);

    memset(&lx, 0xaa, sizeof(lx));
    ret = pGetFileInformationByName_k32(file, FileStatLxByNameInfo, &lx, sizeof(lx));
    ok(ret, "FileStatLxByNameInfo failed: %lu\n", GetLastError());
    ok(lx.EndOfFile.QuadPart == 13, "lx EndOfFile = %I64d\n", lx.EndOfFile.QuadPart);
    ok(lx.FileId.QuadPart == st.FileId.QuadPart, "lx FileId mismatch\n");
    ok((lx.LxFlags & LX_FILE_METADATA_HAS_MODE) != 0, "LxFlags = %#lx\n", lx.LxFlags);
    ok(lx.LxMode != 0, "LxMode = 0\n");

    memset(&basic, 0xaa, sizeof(basic));
    ret = pGetFileInformationByName(file, FileStatBasicByNameInfo, &basic, sizeof(basic));
    ok(ret, "FileStatBasicByNameInfo failed: %lu\n", GetLastError());
    ok(basic.EndOfFile.QuadPart == 13, "basic EndOfFile = %I64d\n", basic.EndOfFile.QuadPart);
    ok(basic.FileId.QuadPart == st.FileId.QuadPart, "basic FileId mismatch\n");
    ok(*(ULONGLONG *)&basic.FileId128 == (ULONGLONG)st.FileId.QuadPart, "FileId128 low mismatch\n");
    ok(*((ULONGLONG *)&basic.FileId128 + 1) == 0, "FileId128 high != 0\n");

    /* Query directory including FileCaseSensitiveByNameInfo */
    memset(&st, 0xaa, sizeof(st));
    ret = pGetFileInformationByName(dir, FileStatByNameInfo, &st, sizeof(st));
    ok(ret && (st.FileAttributes & FILE_ATTRIBUTE_DIRECTORY), "dir stat ret=%d attrs=%#lx\n", ret, st.FileAttributes);

    memset(&cs, 0xaa, sizeof(cs));
    ret = pGetFileInformationByName(dir, FileCaseSensitiveByNameInfo, &cs, sizeof(cs));
    ok(ret, "dir FileCaseSensitiveByNameInfo failed: %lu\n", GetLastError());
    ok((cs.Flags & ~FILE_CS_FLAG_CASE_SENSITIVE_DIR) == 0, "cs.Flags = %#lx\n", cs.Flags);

    /* Query symlink without following reparse point */
    if (CreateSymbolicLinkW(link, file, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
    {
        memset(&st, 0xaa, sizeof(st));
        ret = pGetFileInformationByName(link, FileStatByNameInfo, &st, sizeof(st));
        ok(ret, "symlink FileStatByNameInfo failed: %lu\n", GetLastError());
        ok((st.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0, "symlink attrs = %#lx\n", st.FileAttributes);
        ok(st.ReparseTag == IO_REPARSE_TAG_SYMLINK, "symlink ReparseTag = %#lx\n", st.ReparseTag);
        DeleteFileW(link);
    }

    DeleteFileW(file);
    RemoveDirectoryW(dir);
}

START_TEST(file)
{
    HMODULE hmod;

    hmod = LoadLibraryA("kernelbase.dll");
    pQueryIoRingCapabilities = (void *)GetProcAddress(hmod, "QueryIoRingCapabilities");
    pCopyFileFromAppW = (void *)GetProcAddress(hmod, "CopyFileFromAppW");
    pCreateDirectoryFromAppW = (void *)GetProcAddress(hmod, "CreateDirectoryFromAppW");
    pCreateFileFromAppW = (void *)GetProcAddress(hmod, "CreateFileFromAppW");
    pCreateFile2FromAppW = (void *)GetProcAddress(hmod, "CreateFile2FromAppW");
    pDeleteFileFromAppW = (void *)GetProcAddress(hmod, "DeleteFileFromAppW");
    pFindFirstFileExFromAppW = (void *)GetProcAddress(hmod, "FindFirstFileExFromAppW");
    pGetFileAttributesExFromAppW = (void *)GetProcAddress(hmod, "GetFileAttributesExFromAppW");
    pMoveFileFromAppW = (void *)GetProcAddress(hmod, "MoveFileFromAppW");
    pRemoveDirectoryFromAppW = (void *)GetProcAddress(hmod, "RemoveDirectoryFromAppW");
    pReplaceFileFromAppW = (void *)GetProcAddress(hmod, "ReplaceFileFromAppW");
    pSetFileAttributesFromAppW = (void *)GetProcAddress(hmod, "SetFileAttributesFromAppW");
    pGetFileInformationByName = (void *)GetProcAddress(hmod, "GetFileInformationByName");

    test_ioring_caps();
    test_file_fromapp();
    test_GetFileInformationByName();
}
