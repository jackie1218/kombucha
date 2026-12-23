/*
 * Unit test suite for Background Copy File Interface
 *
 * Copyright 2007 Google (Roy Shea)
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

#include <stdio.h>

#include <shlwapi.h>

#define COBJMACROS

#include "wine/test.h"
#include "bits.h"
#include "bits4_0.h"
#include "bits5_0.h"
#include "bits10_1.h"

/* Globals used by many tests */
static WCHAR test_localFile[MAX_PATH];
static  WCHAR test_remoteUrl[MAX_PATH];
static IBackgroundCopyJob *test_job;
static IBackgroundCopyManager *test_manager;
static IEnumBackgroundCopyFiles *test_enumFiles;
static IBackgroundCopyFile *test_file;

/* Helper function to add a file to a job.  The helper function takes base
   file name and creates properly formed path and URL strings for creation of
   the file. */
static HRESULT addFileHelper(IBackgroundCopyJob* job,
        const WCHAR *localName, const WCHAR *remoteName)
{
    DWORD urlSize;

    GetCurrentDirectoryW(MAX_PATH, test_localFile);
    PathAppendW(test_localFile, localName);
    GetCurrentDirectoryW(MAX_PATH, test_remoteUrl);
    PathAppendW(test_remoteUrl, remoteName);
    urlSize = MAX_PATH;
    UrlCreateFromPathW(test_remoteUrl, test_remoteUrl, &urlSize, 0);
    UrlUnescapeW(test_remoteUrl, NULL, &urlSize, URL_UNESCAPE_INPLACE);

    return IBackgroundCopyJob_AddFile(job, test_remoteUrl, test_localFile);
}

static HRESULT test_create_manager(void)
{
    HRESULT hres;
    IBackgroundCopyManager *manager = NULL;

    /* Creating BITS instance */
    hres = CoCreateInstance(&CLSID_BackgroundCopyManager, NULL, CLSCTX_LOCAL_SERVER,
                            &IID_IBackgroundCopyManager, (void **) &manager);

    if(hres == HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED)) {
        win_skip("Needed Service is disabled\n");
        return hres;
    }

    if (hres == S_OK)
    {
        IBackgroundCopyJob *job;
        GUID jobId;

        hres = IBackgroundCopyManager_CreateJob(manager, L"Test", BG_JOB_TYPE_DOWNLOAD, &jobId, &job);
        if (hres == S_OK)
        {
            hres = addFileHelper(job, L"local", L"remote");
            if (hres != S_OK)
                win_skip("AddFile() with file:// protocol failed. Tests will be skipped.\n");
            IBackgroundCopyJob_Release(job);
        }
        IBackgroundCopyManager_Release(manager);
    }

    return hres;
}

/* Generic test setup */
static BOOL setup(void)
{
    HRESULT hres;
    GUID test_jobId;

    test_manager = NULL;
    test_job = NULL;
    memset(&test_jobId, 0, sizeof test_jobId);

    hres = CoCreateInstance(&CLSID_BackgroundCopyManager, NULL,
            CLSCTX_LOCAL_SERVER, &IID_IBackgroundCopyManager,
            (void **) &test_manager);
    if(hres != S_OK)
        return FALSE;

    hres = IBackgroundCopyManager_CreateJob(test_manager, L"Test",
            BG_JOB_TYPE_DOWNLOAD, &test_jobId, &test_job);
    if(hres != S_OK)
    {
        IBackgroundCopyManager_Release(test_manager);
        return FALSE;
    }

    if (addFileHelper(test_job, L"local", L"remote") != S_OK
        || IBackgroundCopyJob_EnumFiles(test_job, &test_enumFiles) != S_OK)
    {
        IBackgroundCopyJob_Release(test_job);
        IBackgroundCopyManager_Release(test_manager);
        return FALSE;
    }

    hres = IEnumBackgroundCopyFiles_Next(test_enumFiles, 1, &test_file, NULL);
    if(hres != S_OK)
    {
        IEnumBackgroundCopyFiles_Release(test_enumFiles);
        IBackgroundCopyJob_Release(test_job);
        IBackgroundCopyManager_Release(test_manager);
        return FALSE;
    }

    return TRUE;
}

/* Generic test cleanup */
static void teardown(void)
{
    IBackgroundCopyFile_Release(test_file);
    IEnumBackgroundCopyFiles_Release(test_enumFiles);
    IBackgroundCopyJob_Release(test_job);
    IBackgroundCopyManager_Release(test_manager);
}

/* Test that the remote name is properly set */
static void test_GetRemoteName(void)
{
    HRESULT hres;
    LPWSTR name;

    hres = IBackgroundCopyFile_GetRemoteName(test_file, &name);
    ok(hres == S_OK, "GetRemoteName failed: %08lx\n", hres);
    ok(lstrcmpW(name, test_remoteUrl) == 0, "Got incorrect remote name\n");
    CoTaskMemFree(name);
}

/* Test that the local name is properly set */
static void test_GetLocalName(void)
{
    HRESULT hres;
    LPWSTR name;

    hres = IBackgroundCopyFile_GetLocalName(test_file, &name);
    ok(hres == S_OK, "GetLocalName failed: %08lx\n", hres);
    ok(lstrcmpW(name, test_localFile) == 0, "Got incorrect local name\n");
    CoTaskMemFree(name);
}

/* Test getting the progress of a file*/
static void test_GetProgress_PreTransfer(void)
{
    HRESULT hres;
    BG_FILE_PROGRESS progress;

    hres = IBackgroundCopyFile_GetProgress(test_file, &progress);
    ok(hres == S_OK, "GetProgress failed: %08lx\n", hres);
    ok(progress.BytesTotal == BG_SIZE_UNKNOWN, "Got incorrect total size: %s\n",
       wine_dbgstr_longlong(progress.BytesTotal));
    ok(progress.BytesTransferred == 0, "Got incorrect number of transferred bytes: %s\n",
       wine_dbgstr_longlong(progress.BytesTransferred));
    ok(progress.Completed == FALSE, "Got incorrect completion status\n");
}

/* Test BITS 2.0-10.1 file interfaces (IBackgroundCopyFile2..6) */
static void test_file_modern_interfaces(void)
{
    IBackgroundCopyFile2 *file2 = NULL;
    IBackgroundCopyFile3 *file3 = NULL;
    IBackgroundCopyFile4 *file4 = NULL;
    IBackgroundCopyFile5 *file5 = NULL;
    IBackgroundCopyFile6 *file6 = NULL;
    HRESULT hr;

    hr = IBackgroundCopyFile_QueryInterface(test_file, &IID_IBackgroundCopyFile2, (void **)&file2);
    ok(hr == S_OK, "QI IBackgroundCopyFile2 failed: 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        DWORD count = 0;
        BG_FILE_RANGE *ranges = NULL;
        LPWSTR remote = NULL;

        hr = IBackgroundCopyFile2_GetFileRanges(file2, &count, &ranges);
        ok(hr == S_OK && count == 1 && ranges != NULL, "GetFileRanges: 0x%08lx count=%lu\n", hr, count);
        CoTaskMemFree(ranges);

        hr = IBackgroundCopyFile2_SetRemoteName(file2, L"http://example.invalid/updated.bin");
        ok(hr == S_OK, "SetRemoteName failed: 0x%08lx\n", hr);
        hr = IBackgroundCopyFile2_GetRemoteName(file2, &remote);
        ok(hr == S_OK && !lstrcmpW(remote, L"http://example.invalid/updated.bin"), "GetRemoteName: 0x%08lx\n", hr);
        CoTaskMemFree(remote);
        IBackgroundCopyFile2_Release(file2);
    }

    hr = IBackgroundCopyFile_QueryInterface(test_file, &IID_IBackgroundCopyFile3, (void **)&file3);
    ok(hr == S_OK, "QI IBackgroundCopyFile3 failed: 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        LPWSTR tmp = NULL;
        BOOL val = TRUE;

        hr = IBackgroundCopyFile3_GetTemporaryName(file3, &tmp);
        ok(hr == S_OK, "GetTemporaryName failed: 0x%08lx\n", hr);
        CoTaskMemFree(tmp);

        hr = IBackgroundCopyFile3_SetValidationState(file3, TRUE);
        ok(hr == S_OK, "SetValidationState failed: 0x%08lx\n", hr);
        val = FALSE;
        hr = IBackgroundCopyFile3_GetValidationState(file3, &val);
        ok(hr == S_OK && val == TRUE, "GetValidationState: 0x%08lx %d\n", hr, val);

        val = TRUE;
        hr = IBackgroundCopyFile3_IsDownloadedFromPeer(file3, &val);
        ok(hr == S_OK && val == FALSE, "IsDownloadedFromPeer: 0x%08lx %d\n", hr, val);
        IBackgroundCopyFile3_Release(file3);
    }

    hr = IBackgroundCopyFile_QueryInterface(test_file, &IID_IBackgroundCopyFile4, (void **)&file4);
    ok(hr == S_OK, "QI IBackgroundCopyFile4 failed: 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        UINT64 origin = 1, peers = 1;
        hr = IBackgroundCopyFile4_GetPeerDownloadStats(file4, &origin, &peers);
        ok(hr == S_OK && origin == 0 && peers == 0, "GetPeerDownloadStats: 0x%08lx\n", hr);
        IBackgroundCopyFile4_Release(file4);
    }

    hr = IBackgroundCopyFile_QueryInterface(test_file, &IID_IBackgroundCopyFile5, (void **)&file5);
    ok(hr == S_OK, "QI IBackgroundCopyFile5 failed: 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        BITS_FILE_PROPERTY_VALUE val;
        hr = IBackgroundCopyFile5_GetProperty(file5, BITS_FILE_PROPERTY_ID_HTTP_RESPONSE_HEADERS, &val);
        ok(hr == S_OK && val.String != NULL, "GetProperty HTTP_RESPONSE_HEADERS: 0x%08lx\n", hr);
        CoTaskMemFree(val.String);
        IBackgroundCopyFile5_Release(file5);
    }

    hr = IBackgroundCopyFile_QueryInterface(test_file, &IID_IBackgroundCopyFile6, (void **)&file6);
    ok(hr == S_OK, "QI IBackgroundCopyFile6 failed: 0x%08lx\n", hr);
    if (SUCCEEDED(hr))
    {
        BG_FILE_RANGE req = { 0, 512 };
        BG_FILE_RANGE *filled = NULL;
        DWORD count = 99;

        hr = IBackgroundCopyFile6_UpdateDownloadPosition(file6, 256);
        ok(hr == S_OK, "UpdateDownloadPosition failed: 0x%08lx\n", hr);
        hr = IBackgroundCopyFile6_RequestFileRanges(file6, 1, &req);
        ok(hr == S_OK, "RequestFileRanges failed: 0x%08lx\n", hr);
        hr = IBackgroundCopyFile6_GetFilledFileRanges(file6, &count, &filled);
        ok(hr == S_OK && count == 0 && filled == NULL, "GetFilledFileRanges: 0x%08lx count=%lu\n", hr, count);
        CoTaskMemFree(filled);
        IBackgroundCopyFile6_Release(file6);
    }
}

typedef void (*test_t)(void);

START_TEST(file)
{
    static const test_t tests[] = {
        test_GetRemoteName,
        test_GetLocalName,
        test_GetProgress_PreTransfer,
        test_file_modern_interfaces,
        0
    };
    const test_t *test;
    int i;

    CoInitialize(NULL);

    if (FAILED(test_create_manager()))
    {
        CoUninitialize();
        win_skip("Failed to create Manager instance, skipping tests\n");
        return;
    }

    for (test = tests, i = 0; *test; ++test, ++i)
    {
        /* Keep state separate between tests. */
        if (!setup())
        {
            ok(0, "tests:%d: Unable to setup test\n", i);
            break;
        }
        (*test)();
        teardown();
    }
    CoUninitialize();
}
