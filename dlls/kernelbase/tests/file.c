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

static void test_modern_file_and_ioring(HMODULE hmod)
{
    typedef struct { UINT32 Required; UINT32 Advisory; } IORING_CREATE_FLAGS_T;
    typedef struct { IORING_VERSION IoRingVersion; IORING_CREATE_FLAGS_T Flags; UINT32 SqSize; UINT32 CqSize; } IORING_INFO_T;
    typedef struct { UINT32 Kind; union { HANDLE Handle; UINT32 Index; } u; } IORING_HANDLE_REF_T;
    typedef struct { UINT32 Kind; union { void *Address; struct { UINT32 idx; UINT32 off; } reg; } u; } IORING_BUFFER_REF_T;
    typedef struct { UINT_PTR UserData; HRESULT ResultCode; ULONG_PTR Information; } IORING_CQE_T;

    BOOL (WINAPI *pCreateDirectory2W)(LPCWSTR, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
    BOOL (WINAPI *pDeleteFile2W)(LPCWSTR, DWORD);
    BOOL (WINAPI *pRemoveDirectory2W)(LPCWSTR, DWORD);
    HANDLE (WINAPI *pCreateFile3)(LPCWSTR, DWORD, DWORD, DWORD, void *);
    LPWSTR *(WINAPI *pCommandLineToArgvW)(LPCWSTR, int *);
    HRESULT (WINAPI *pCreateIoRing)(IORING_VERSION, IORING_CREATE_FLAGS_T, UINT32, UINT32, void **);
    HRESULT (WINAPI *pCloseIoRing)(void *);
    HRESULT (WINAPI *pGetIoRingInfo)(void *, IORING_INFO_T *);
    BOOL (WINAPI *pIsIoRingOpSupported)(void *, UINT32);
    HRESULT (WINAPI *pBuildIoRingWriteFile)(void *, IORING_HANDLE_REF_T, IORING_BUFFER_REF_T, UINT32, UINT64, UINT32, UINT_PTR, UINT32);
    HRESULT (WINAPI *pBuildIoRingReadFile)(void *, IORING_HANDLE_REF_T, IORING_BUFFER_REF_T, UINT32, UINT64, UINT_PTR, UINT32);
    HRESULT (WINAPI *pSubmitIoRing)(void *, UINT32, UINT32, UINT32 *);
    HRESULT (WINAPI *pPopIoRingCompletion)(void *, IORING_CQE_T *);
    WCHAR temp_path[MAX_PATH], dir[MAX_PATH], file[MAX_PATH];
    HANDLE h;
    int argc = 0;
    LPWSTR *argv;

    pCreateDirectory2W = (void *)GetProcAddress(hmod, "CreateDirectory2W");
    pDeleteFile2W = (void *)GetProcAddress(hmod, "DeleteFile2W");
    pRemoveDirectory2W = (void *)GetProcAddress(hmod, "RemoveDirectory2W");
    pCreateFile3 = (void *)GetProcAddress(hmod, "CreateFile3");
    pCommandLineToArgvW = (void *)GetProcAddress(hmod, "CommandLineToArgvW");
    pCreateIoRing = (void *)GetProcAddress(hmod, "CreateIoRing");
    pCloseIoRing = (void *)GetProcAddress(hmod, "CloseIoRing");
    pGetIoRingInfo = (void *)GetProcAddress(hmod, "GetIoRingInfo");
    pIsIoRingOpSupported = (void *)GetProcAddress(hmod, "IsIoRingOpSupported");
    pBuildIoRingWriteFile = (void *)GetProcAddress(hmod, "BuildIoRingWriteFile");
    pBuildIoRingReadFile = (void *)GetProcAddress(hmod, "BuildIoRingReadFile");
    pSubmitIoRing = (void *)GetProcAddress(hmod, "SubmitIoRing");
    pPopIoRingCompletion = (void *)GetProcAddress(hmod, "PopIoRingCompletion");

    if (pCommandLineToArgvW)
    {
        argv = pCommandLineToArgvW(L"app.exe \"hello world\" foo", &argc);
        ok(argv != NULL && argc == 3, "got argc %d\n", argc);
        if (argv)
        {
            ok(!wcscmp(argv[0], L"app.exe"), "argv[0]=%s\n", wine_dbgstr_w(argv[0]));
            ok(!wcscmp(argv[1], L"hello world"), "argv[1]=%s\n", wine_dbgstr_w(argv[1]));
            ok(!wcscmp(argv[2], L"foo"), "argv[2]=%s\n", wine_dbgstr_w(argv[2]));
            LocalFree(argv);
        }
    }

    GetTempPathW(ARRAY_SIZE(temp_path), temp_path);
    swprintf(dir, ARRAY_SIZE(dir), L"%skombucha_f3_test", temp_path);
    swprintf(file, ARRAY_SIZE(file), L"%s\\test.bin", dir);

    if (pCreateDirectory2W && pCreateFile3 && pDeleteFile2W && pRemoveDirectory2W)
    {
        RemoveDirectoryW(dir);
        ok(pCreateDirectory2W(dir, 0, 0, 0, NULL), "CreateDirectory2W failed: %lu\n", GetLastError());
        h = pCreateFile3(file, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS, NULL);
        ok(h != INVALID_HANDLE_VALUE, "CreateFile3 failed: %lu\n", GetLastError());
        if (h != INVALID_HANDLE_VALUE)
        {
            if (pCreateIoRing && pCloseIoRing && pGetIoRingInfo && pIsIoRingOpSupported &&
                pBuildIoRingWriteFile && pBuildIoRingReadFile && pSubmitIoRing && pPopIoRingCompletion)
            {
                void *ring = NULL;
                IORING_CREATE_FLAGS_T flags = { 0, 0 };
                IORING_INFO_T info;
                IORING_HANDLE_REF_T href;
                IORING_BUFFER_REF_T bref;
                IORING_CQE_T cqe;
                char wbuf[] = "kombucha-ioring";
                char rbuf[32] = { 0 };
                UINT32 submitted = 0;
                HRESULT hr;

                hr = pCreateIoRing(IORING_VERSION_3, flags, 8, 16, &ring);
                ok(hr == S_OK && ring != NULL, "CreateIoRing got %#lx\n", hr);
                if (hr == S_OK)
                {
                    memset(&info, 0, sizeof(info));
                    ok(pGetIoRingInfo(ring, &info) == S_OK && info.IoRingVersion == IORING_VERSION_3, "GetIoRingInfo failed\n");
                    ok(pIsIoRingOpSupported(ring, 1), "IORING_OP_READ not supported\n");
                    memset(&href, 0, sizeof(href));
                    href.u.Handle = h;
                    memset(&bref, 0, sizeof(bref));
                    bref.u.Address = wbuf;
                    ok(pBuildIoRingWriteFile(ring, href, bref, sizeof(wbuf) - 1, 0, 0, 0x11, 0) == S_OK, "BuildWrite failed\n");
                    bref.u.Address = rbuf;
                    ok(pBuildIoRingReadFile(ring, href, bref, sizeof(wbuf) - 1, 0, 0x22, 0) == S_OK, "BuildRead failed\n");
                    ok(pSubmitIoRing(ring, 2, 0, &submitted) == S_OK && submitted == 2, "SubmitIoRing failed (%u)\n", submitted);
                    ok(pPopIoRingCompletion(ring, &cqe) == S_OK && cqe.UserData == 0x11 && cqe.ResultCode == S_OK, "Pop CQE 1 failed\n");
                    ok(pPopIoRingCompletion(ring, &cqe) == S_OK && cqe.UserData == 0x22 && cqe.ResultCode == S_OK, "Pop CQE 2 failed\n");
                    ok(!strcmp(rbuf, wbuf), "IoRing read mismatch: %s\n", rbuf);
                    ok(pCloseIoRing(ring) == S_OK, "CloseIoRing failed\n");
                }
            }
            CloseHandle(h);
        }
        ok(pDeleteFile2W(file, 0), "DeleteFile2W failed: %lu\n", GetLastError());
        ok(pRemoveDirectory2W(dir, 0), "RemoveDirectory2W failed: %lu\n", GetLastError());
    }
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
    test_modern_file_and_ioring(hmod);
}
