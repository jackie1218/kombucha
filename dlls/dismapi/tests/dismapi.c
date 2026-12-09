/*
 * Conformance tests for dismapi.dll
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

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <windows.h>
#include <fci.h>
#include <dismapi.h>

#include "wine/test.h"

/* Compile-time #pragma pack(push, 1) ABI layout verification */
#ifdef _WIN64
C_ASSERT(sizeof(DismFeature) == 12);
C_ASSERT(offsetof(DismFeature, State) == 8);
C_ASSERT(sizeof(DismFeatureInfo) == 44);
C_ASSERT(offsetof(DismFeatureInfo, DisplayName) == 12);
C_ASSERT(offsetof(DismFeatureInfo, CustomProperty) == 32);
C_ASSERT(offsetof(DismFeatureInfo, CustomPropertyCount) == 40);
C_ASSERT(sizeof(DismPackage) == 32);
C_ASSERT(offsetof(DismPackage, InstallTime) == 16);
C_ASSERT(sizeof(DismPackageInfo) == 172);
C_ASSERT(offsetof(DismPackageInfo, Copyright) == 36);
C_ASSERT(offsetof(DismPackageInfo, Feature) == 160);
C_ASSERT(offsetof(DismPackageInfo, FeatureCount) == 168);
C_ASSERT(sizeof(DismPackageInfoEx) == 180);
C_ASSERT(offsetof(DismPackageInfoEx, CapabilityId) == 172);
C_ASSERT(sizeof(DismCapability) == 12);
C_ASSERT(sizeof(DismCapabilityInfo) == 36);
C_ASSERT(offsetof(DismCapabilityInfo, DisplayName) == 12);
C_ASSERT(offsetof(DismCapabilityInfo, DownloadSize) == 28);
#else
C_ASSERT(sizeof(DismFeature) == 8);
C_ASSERT(offsetof(DismFeature, State) == 4);
C_ASSERT(sizeof(DismFeatureInfo) == 28);
C_ASSERT(offsetof(DismFeatureInfo, DisplayName) == 8);
C_ASSERT(offsetof(DismFeatureInfo, CustomProperty) == 20);
C_ASSERT(offsetof(DismFeatureInfo, CustomPropertyCount) == 24);
C_ASSERT(sizeof(DismPackage) == 28);
C_ASSERT(offsetof(DismPackage, InstallTime) == 12);
C_ASSERT(sizeof(DismPackageInfo) == 124);
C_ASSERT(offsetof(DismPackageInfo, Copyright) == 32);
C_ASSERT(offsetof(DismPackageInfo, Feature) == 116);
C_ASSERT(offsetof(DismPackageInfo, FeatureCount) == 120);
C_ASSERT(sizeof(DismPackageInfoEx) == 128);
C_ASSERT(offsetof(DismPackageInfoEx, CapabilityId) == 124);
C_ASSERT(sizeof(DismCapability) == 8);
C_ASSERT(sizeof(DismCapabilityInfo) == 24);
C_ASSERT(offsetof(DismCapabilityInfo, DisplayName) == 8);
C_ASSERT(offsetof(DismCapabilityInfo, DownloadSize) == 16);
#endif

static void test_abi_packing(void)
{
#ifdef _WIN64
    ok(sizeof(DismFeature) == 12, "DismFeature size %u\n", (UINT)sizeof(DismFeature));
    ok(sizeof(DismFeatureInfo) == 44, "DismFeatureInfo size %u\n", (UINT)sizeof(DismFeatureInfo));
    ok(offsetof(DismFeatureInfo, DisplayName) == 12, "DisplayName offset %u\n",
       (UINT)offsetof(DismFeatureInfo, DisplayName));
    ok(sizeof(DismPackage) == 32, "DismPackage size %u\n", (UINT)sizeof(DismPackage));
    ok(sizeof(DismPackageInfo) == 172, "DismPackageInfo size %u\n", (UINT)sizeof(DismPackageInfo));
    ok(offsetof(DismPackageInfo, Copyright) == 36, "Copyright offset %u\n",
       (UINT)offsetof(DismPackageInfo, Copyright));
    ok(sizeof(DismPackageInfoEx) == 180, "DismPackageInfoEx size %u\n", (UINT)sizeof(DismPackageInfoEx));
    ok(sizeof(DismCapabilityInfo) == 36, "DismCapabilityInfo size %u\n", (UINT)sizeof(DismCapabilityInfo));
#else
    ok(sizeof(DismFeature) == 8, "DismFeature size %u\n", (UINT)sizeof(DismFeature));
    ok(sizeof(DismFeatureInfo) == 28, "DismFeatureInfo size %u\n", (UINT)sizeof(DismFeatureInfo));
    ok(offsetof(DismFeatureInfo, DisplayName) == 8, "DisplayName offset %u\n",
       (UINT)offsetof(DismFeatureInfo, DisplayName));
    ok(sizeof(DismPackage) == 28, "DismPackage size %u\n", (UINT)sizeof(DismPackage));
    ok(sizeof(DismPackageInfo) == 124, "DismPackageInfo size %u\n", (UINT)sizeof(DismPackageInfo));
    ok(offsetof(DismPackageInfo, Copyright) == 32, "Copyright offset %u\n",
       (UINT)offsetof(DismPackageInfo, Copyright));
    ok(sizeof(DismPackageInfoEx) == 128, "DismPackageInfoEx size %u\n", (UINT)sizeof(DismPackageInfoEx));
    ok(sizeof(DismCapabilityInfo) == 24, "DismCapabilityInfo size %u\n", (UINT)sizeof(DismCapabilityInfo));
#endif
}

static void test_lifecycle_and_errors(void)
{
    DismSession session = 0;
    DismString *err_msg = (DismString *)0xdeadbeef;
    HRESULT hr;

    /* Before initialization */
    hr = DismShutdown();
    ok(hr == DISMAPI_E_DISMAPI_NOT_INITIALIZED, "DismShutdown before init: %#lx\n", hr);

    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &session);
    ok(hr == DISMAPI_E_DISMAPI_NOT_INITIALIZED, "DismOpenSession before init: %#lx\n", hr);

    hr = DismGetLastErrorMessage(&err_msg);
    ok(hr == DISMAPI_E_DISMAPI_NOT_INITIALIZED, "DismGetLastErrorMessage before init: %#lx\n", hr);

    hr = DismDelete(NULL);
    ok(hr == DISMAPI_E_DISMAPI_NOT_INITIALIZED, "DismDelete(NULL) before init: %#lx\n", hr);

    /* Invalid DismInitialize parameters */
    hr = DismInitialize(DismLogErrors, L"", NULL);
    ok(hr == E_INVALIDARG, "empty LogFilePath: %#lx\n", hr);

    hr = DismInitialize(DismLogErrors, NULL, L"");
    ok(hr == E_INVALIDARG, "empty ScratchDirectory: %#lx\n", hr);

    hr = DismInitialize((DismLogLevel)99, NULL, NULL);
    ok(hr == E_INVALIDARG, "invalid LogLevel: %#lx\n", hr);

    /* Refcounted initialization */
    hr = DismInitialize(DismLogErrors, NULL, NULL);
    ok(hr == S_OK, "first DismInitialize: %#lx\n", hr);

    hr = DismInitialize(DismLogErrors, NULL, NULL);
    ok(hr == S_FALSE, "second DismInitialize: %#lx\n", hr);

    /* Empty last error returns S_FALSE and NULL pointer */
    err_msg = (DismString *)0xdeadbeef;
    hr = DismGetLastErrorMessage(&err_msg);
    ok(hr == S_FALSE, "clean DismGetLastErrorMessage: %#lx\n", hr);
    ok(err_msg == NULL, "expected NULL err_msg, got %p\n", err_msg);

    /* DismDelete(NULL) succeeds; invalid pointer is safely rejected */
    hr = DismDelete(NULL);
    ok(hr == S_OK, "DismDelete(NULL): %#lx\n", hr);

    hr = DismDelete((void *)0xdeadbeef);
    ok(hr == E_INVALIDARG, "DismDelete(invalid): %#lx\n", hr);

    /* Online session parameter validation */
    hr = DismOpenSession(DISM_ONLINE_IMAGE, L"Windows", NULL, &session);
    ok(hr == E_INVALIDARG, "online with WindowsDirectory: %#lx\n", hr);

    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, L"C:", &session);
    ok(hr == E_INVALIDARG, "online with SystemDrive: %#lx\n", hr);

    hr = DismOpenSession(NULL, NULL, NULL, &session);
    ok(hr == E_INVALIDARG, "NULL ImagePath: %#lx\n", hr);

    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "NULL Session out: %#lx\n", hr);

    /* Open valid online session */
    session = 0;
    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &session);
    ok(hr == S_OK, "DismOpenSession(online): %#lx\n", hr);
    ok(session != 0, "expected non-zero session handle\n");

    /* First DismShutdown decrements refcount 2 -> 1 */
    hr = DismShutdown();
    ok(hr == S_FALSE, "first DismShutdown (refcount 2->1): %#lx\n", hr);

    /* Second DismShutdown fails while session is still open */
    hr = DismShutdown();
    ok(hr == DISMAPI_E_OPEN_SESSION_HANDLES, "DismShutdown with open session: %#lx\n", hr);

    /* Invalid / valid / double close */
    hr = DismCloseSession(999999);
    ok(hr == DISMAPI_E_INVALID_DISM_SESSION, "DismCloseSession(999999): %#lx\n", hr);

    hr = DismCloseSession(session);
    ok(hr == S_OK, "DismCloseSession(session): %#lx\n", hr);

    hr = DismCloseSession(session);
    ok(hr == DISMAPI_E_INVALID_DISM_SESSION, "double DismCloseSession: %#lx\n", hr);

    /* Final shutdown succeeds */
    hr = DismShutdown();
    ok(hr == S_OK, "final DismShutdown: %#lx\n", hr);

    hr = DismShutdown();
    ok(hr == DISMAPI_E_DISMAPI_NOT_INITIALIZED, "extra DismShutdown: %#lx\n", hr);
}

/* ======================== Minimal FCI CAB Builder ======================== */

static FNFCIALLOC(fci_alloc) { return malloc(cb); }
static FNFCIFREE(fci_free) { free(memory); }

static FNFCIOPEN(fci_open)
{
    HANDLE h;
    DWORD access = 0, disp = OPEN_EXISTING;

    if ((oflag & (_O_RDONLY | _O_WRONLY | _O_RDWR)) == _O_RDONLY)
        access = GENERIC_READ;
    else if (oflag & _O_WRONLY)
        access = GENERIC_WRITE;
    else
        access = GENERIC_READ | GENERIC_WRITE;

    if ((oflag & (_O_CREAT | _O_TRUNC)) == (_O_CREAT | _O_TRUNC))
        disp = CREATE_ALWAYS;
    else if (oflag & _O_CREAT)
        disp = OPEN_ALWAYS;
    else if (oflag & _O_TRUNC)
        disp = TRUNCATE_EXISTING;

    h = CreateFileA(pszFile, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        *err = GetLastError();
        return -1;
    }
    return (INT_PTR)h;
}

static FNFCIREAD(fci_read)
{
    DWORD rd = 0;
    if (!ReadFile((HANDLE)hf, memory, cb, &rd, NULL))
    {
        *err = GetLastError();
        return (UINT)-1;
    }
    return rd;
}

static FNFCIWRITE(fci_write)
{
    DWORD wr = 0;
    if (!WriteFile((HANDLE)hf, memory, cb, &wr, NULL))
    {
        *err = GetLastError();
        return (UINT)-1;
    }
    return wr;
}

static FNFCICLOSE(fci_close)
{
    if (!CloseHandle((HANDLE)hf))
    {
        *err = GetLastError();
        return -1;
    }
    return 0;
}

static FNFCISEEK(fci_seek)
{
    DWORD method = (seektype == SEEK_CUR) ? FILE_CURRENT :
                   (seektype == SEEK_END) ? FILE_END : FILE_BEGIN;
    DWORD pos = SetFilePointer((HANDLE)hf, dist, NULL, method);
    if (pos == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
    {
        *err = GetLastError();
        return -1;
    }
    return (LONG)pos;
}

static FNFCIDELETE(fci_delete)
{
    if (!DeleteFileA(pszFile))
    {
        *err = GetLastError();
        return -1;
    }
    return 0;
}

static FNFCIGETTEMPFILE(fci_get_temp_file)
{
    char tmp_dir[MAX_PATH], tmp_file[MAX_PATH];
    if (!GetTempPathA(sizeof(tmp_dir), tmp_dir)) return FALSE;
    if (!GetTempFileNameA(tmp_dir, "cab", 0, tmp_file)) return FALSE;
    DeleteFileA(tmp_file);
    if ((int)strlen(tmp_file) + 1 > cbTempName) return FALSE;
    strcpy(pszTempName, tmp_file);
    return TRUE;
}

static FNFCIFILEPLACED(fci_file_placed) { return 0; }
static FNFCIGETNEXTCABINET(fci_next_cab) { return FALSE; }
static FNFCISTATUS(fci_status) { return 0; }

static FNFCIGETOPENINFO(fci_get_open_info)
{
    HANDLE h = CreateFileA(pszName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        *err = GetLastError();
        return -1;
    }
    *pdate = 0;
    *ptime = 0;
    *pattribs = 0;
    return (INT_PTR)h;
}

static BOOL build_test_cab(const char *cab_dir, const char *cab_name, const char *mum_path)
{
    CCAB ccab;
    ERF erf;
    HFCI hfci;
    BOOL ok_add, ok_flush;

    memset(&ccab, 0, sizeof(ccab));
    memset(&erf, 0, sizeof(erf));
    ccab.cb = CB_MAX_DISK;
    ccab.cbFolderThresh = CB_MAX_DISK;
    ccab.iCab = 1;
    ccab.iDisk = 1;
    ccab.setID = 1234;
    strcpy(ccab.szDisk, "Disk1");
    strcpy(ccab.szCab, cab_name);
    snprintf(ccab.szCabPath, sizeof(ccab.szCabPath), "%s\\", cab_dir);

    hfci = FCICreate(&erf, fci_file_placed, fci_alloc, fci_free,
                     fci_open, fci_read, fci_write, fci_close,
                     fci_seek, fci_delete, fci_get_temp_file, &ccab, NULL);
    if (!hfci) return FALSE;

    ok_add = FCIAddFile(hfci, (char *)mum_path, (char *)"update.mum", FALSE,
                        fci_next_cab, fci_status, fci_get_open_info, tcompTYPE_MSZIP);
    ok_flush = ok_add && FCIFlushCabinet(hfci, FALSE, fci_next_cab, fci_status);
    FCIDestroy(hfci);
    return ok_flush;
}

/* ======================== Progress Callback ======================== */

struct progress_ctx
{
    UINT calls;
    UINT last_current;
    UINT last_total;
    DWORD magic;
};

static void CALLBACK test_progress_cb(UINT current, UINT total, PVOID user_data)
{
    struct progress_ctx *ctx = user_data;
    if (ctx && ctx->magic == 0x51a7c0de)
    {
        ctx->calls++;
        ctx->last_current = current;
        ctx->last_total = total;
    }
}

static void test_online_operations(void)
{
    static const WCHAR pkg_id[] = L"Wine-DismTest-Package~31bf3856ad364e35~amd64~~10.0.1.0";
    static const char mum_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v3\" manifestVersion=\"1.0\"\r\n"
        "          displayName=\"Wine DISM Test Package\" description=\"Synthetic CBS test package\"\r\n"
        "          company=\"WineHQ\" copyright=\"Wine\">\r\n"
        "  <assemblyIdentity name=\"Wine-DismTest-Package\" version=\"10.0.1.0\"\r\n"
        "                    processorArchitecture=\"amd64\" language=\"neutral\"\r\n"
        "                    publicKeyToken=\"31bf3856ad364e35\"/>\r\n"
        "  <package identifier=\"Wine-DismTest-Package\" releaseType=\"Update\" restart=\"no\">\r\n"
        "    <update name=\"WineDismTestUpdate\" displayName=\"Wine DISM Test Update\">\r\n"
        "      <selectable disposition=\"staged\"/>\r\n"
        "    </update>\r\n"
        "  </package>\r\n"
        "</assembly>\r\n";

    DismSession session = 0, session2 = 0;
    DismPackage *pkgs = NULL;
    DismPackageInfo *pkg_info = NULL;
    DismPackageInfoEx *pkg_info_ex = NULL;
    DismFeature *feats = NULL, *parents = NULL;
    DismFeatureInfo *feat_info = NULL;
    DismCapability *caps = NULL;
    DismCapabilityInfo *cap_info = NULL;
    DismString *err_msg = NULL;
    UINT count = 0, i;
    BOOL found_netfx3 = FALSE, found_netfx4 = FALSE, found_parent = FALSE, found_pkg = FALSE;
    struct progress_ctx pctx;
    char tmp_dir[MAX_PATH], mum_path[MAX_PATH], cab_pathA[MAX_PATH];
    WCHAR cab_pathW[MAX_PATH];
    HANDLE hf;
    DWORD wr;
    HRESULT hr;

    hr = DismInitialize(DismLogErrorsWarningsInfo, NULL, NULL);
    ok(hr == S_OK, "DismInitialize: %#lx\n", hr);

    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &session);
    ok(hr == S_OK, "DismOpenSession: %#lx\n", hr);
    if (FAILED(hr))
    {
        DismShutdown();
        return;
    }

    /* 1. Packages enumeration and info */
    hr = DismGetPackages(session, &pkgs, &count);
    ok(hr == S_OK, "DismGetPackages: %#lx\n", hr);
    ok(count >= 1, "expected at least 1 package, got %u\n", count);
    if (SUCCEEDED(hr) && count >= 1)
    {
        ok(pkgs[0].PackageName != NULL && pkgs[0].PackageName[0] != 0,
           "expected non-empty PackageName\n");

        hr = DismGetPackageInfo(session, pkgs[0].PackageName, DismPackageName, &pkg_info);
        ok(hr == S_OK, "DismGetPackageInfo: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            ok(pkg_info->PackageName != NULL, "pkg_info->PackageName NULL\n");
            ok(DismDelete(pkg_info) == S_OK, "DismDelete(pkg_info) failed\n");
        }

        hr = DismGetPackageInfoEx(session, pkgs[0].PackageName, DismPackageName, &pkg_info_ex);
        ok(hr == S_OK, "DismGetPackageInfoEx: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            ok(pkg_info_ex->PackageName != NULL, "pkg_info_ex->PackageName NULL\n");
            ok(DismDelete(pkg_info_ex) == S_OK, "DismDelete(pkg_info_ex) failed\n");
        }

        ok(DismDelete(pkgs) == S_OK, "DismDelete(pkgs) failed\n");
    }

    /* 2. Feature enumeration (iterating packed struct array!) */
    hr = DismGetFeatures(session, NULL, DismPackageNone, &feats, &count);
    ok(hr == S_OK, "DismGetFeatures: %#lx\n", hr);
    ok(count >= 2, "expected >= 2 features, got %u\n", count);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < count; i++)
        {
            ok(feats[i].FeatureName != NULL, "feats[%u].FeatureName NULL\n", i);
            if (feats[i].FeatureName && !wcscmp(feats[i].FeatureName, L"NetFx3"))
                found_netfx3 = TRUE;
            if (feats[i].FeatureName && !wcscmp(feats[i].FeatureName, L"NetFx4-AdvSrvs"))
                found_netfx4 = TRUE;
        }
        ok(found_netfx3, "NetFx3 missing from DismGetFeatures\n");
        ok(found_netfx4, "NetFx4-AdvSrvs missing from DismGetFeatures\n");
        ok(DismDelete(feats) == S_OK, "DismDelete(feats) failed\n");
    }

    /* 3. Feature info + unknown feature error message */
    hr = DismGetFeatureInfo(session, L"NetFx3", NULL, DismPackageNone, &feat_info);
    ok(hr == S_OK, "DismGetFeatureInfo(NetFx3): %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        ok(feat_info->FeatureName && !wcscmp(feat_info->FeatureName, L"NetFx3"),
           "unexpected FeatureName %s\n", wine_dbgstr_w(feat_info->FeatureName));
        ok(feat_info->DisplayName != NULL && feat_info->DisplayName[0] != 0,
           "expected non-empty DisplayName\n");
        ok(DismDelete(feat_info) == S_OK, "DismDelete(feat_info) failed\n");
    }

    feat_info = NULL;
    hr = DismGetFeatureInfo(session, L"NoSuchFeature_DismTest", NULL, DismPackageNone, &feat_info);
    ok(hr == DISMAPI_E_UNKNOWN_FEATURE, "unknown feature hr=%#lx\n", hr);

    err_msg = NULL;
    hr = DismGetLastErrorMessage(&err_msg);
    ok(hr == S_OK, "DismGetLastErrorMessage after error: %#lx\n", hr);
    if (SUCCEEDED(hr) && err_msg)
    {
        ok(err_msg->Value != NULL && err_msg->Value[0] != 0, "expected non-empty error message\n");
        ok(DismDelete(err_msg) == S_OK, "DismDelete(err_msg) failed\n");
        ok(DismDelete(err_msg) == E_INVALIDARG, "double DismDelete(err_msg) should return E_INVALIDARG\n");
    }

    /* 4. Feature parent relationship & /All behavior */
    hr = DismGetFeatureParent(session, L"NetFx4Extended-ASPNET45", NULL, DismPackageNone,
                              &parents, &count);
    ok(hr == S_OK, "DismGetFeatureParent: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < count; i++)
        {
            if (parents[i].FeatureName && !wcscmp(parents[i].FeatureName, L"NetFx4-AdvSrvs"))
                found_parent = TRUE;
        }
        ok(found_parent, "expected NetFx4-AdvSrvs as parent of NetFx4Extended-ASPNET45\n");
        ok(DismDelete(parents) == S_OK, "DismDelete(parents) failed\n");
    }

    /* Ensure child and parent start disabled */
    DismDisableFeature(session, L"NetFx4Extended-ASPNET45", NULL, FALSE, NULL, NULL, NULL);
    DismDisableFeature(session, L"NetFx4-AdvSrvs", NULL, FALSE, NULL, NULL, NULL);

    /* Enabling child without EnableAll should fail because parent is disabled */
    hr = DismEnableFeature(session, L"NetFx4Extended-ASPNET45", NULL, DismPackageNone,
                           FALSE, NULL, 0, FALSE, NULL, NULL, NULL);
    ok(FAILED(hr), "expected failure enabling child without parent, got %#lx\n", hr);

    /* Enabling child with EnableAll=TRUE auto-enables NetFx4-AdvSrvs */
    hr = DismEnableFeature(session, L"NetFx4Extended-ASPNET45", NULL, DismPackageNone,
                           FALSE, NULL, 0, TRUE, NULL, NULL, NULL);
    ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
       "DismEnableFeature(/All): %#lx\n", hr);

    hr = DismGetFeatureInfo(session, L"NetFx4-AdvSrvs", NULL, DismPackageNone, &feat_info);
    ok(hr == S_OK && feat_info->FeatureState == DismStateInstalled,
       "expected NetFx4-AdvSrvs installed, hr=%#lx state=%d\n", hr, feat_info ? feat_info->FeatureState : -1);
    if (feat_info) DismDelete(feat_info);

    /* Revert NetFx4 features cleanly */
    DismDisableFeature(session, L"NetFx4Extended-ASPNET45", NULL, FALSE, NULL, NULL, NULL);
    DismDisableFeature(session, L"NetFx4-AdvSrvs", NULL, FALSE, NULL, NULL, NULL);

    /* 5. Progress callback validation and NetFx3 round-trip persistence */
    hr = DismEnableFeature(session, L"NetFx3", NULL, DismPackageNone, FALSE, NULL, 0, TRUE,
                           NULL, NULL, (PVOID)1);
    ok(hr == E_INVALIDARG, "UserData!=NULL && Progress==NULL: %#lx\n", hr);

    memset(&pctx, 0, sizeof(pctx));
    pctx.magic = 0x51a7c0de;
    hr = DismEnableFeature(session, L"NetFx3", NULL, DismPackageNone, FALSE, NULL, 0, TRUE,
                           NULL, test_progress_cb, &pctx);
    ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
       "DismEnableFeature(NetFx3): %#lx\n", hr);
    ok(pctx.calls > 0, "expected progress callback to be invoked, calls=%u\n", pctx.calls);

    /* Persist across session close + reopen */
    ok(DismCloseSession(session) == S_OK, "close session failed\n");
    session = 0;

    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &session2);
    ok(hr == S_OK, "reopen session2: %#lx\n", hr);

    feat_info = NULL;
    hr = DismGetFeatureInfo(session2, L"NetFx3", NULL, DismPackageNone, &feat_info);
    ok(hr == S_OK && feat_info->FeatureState == DismStateInstalled,
       "NetFx3 persisted state: hr=%#lx state=%d\n", hr, feat_info ? feat_info->FeatureState : -1);
    if (feat_info) DismDelete(feat_info);

    memset(&pctx, 0, sizeof(pctx));
    pctx.magic = 0x51a7c0de;
    hr = DismDisableFeature(session2, L"NetFx3", NULL, FALSE, NULL, test_progress_cb, &pctx);
    ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
       "DismDisableFeature(NetFx3): %#lx\n", hr);
    ok(pctx.calls > 0, "expected progress callback on disable\n");

    feat_info = NULL;
    hr = DismGetFeatureInfo(session2, L"NetFx3", NULL, DismPackageNone, &feat_info);
    ok(hr == S_OK && feat_info->FeatureState == DismStateStaged,
       "NetFx3 disabled state: hr=%#lx state=%d\n", hr, feat_info ? feat_info->FeatureState : -1);
    if (feat_info) DismDelete(feat_info);

    /* 6. Capabilities */
    hr = DismGetCapabilities(session2, &caps, &count);
    ok(hr == S_OK, "DismGetCapabilities: %#lx\n", hr);
    ok(count >= 1, "expected >= 1 capability, got %u\n", count);
    if (SUCCEEDED(hr) && caps)
        ok(DismDelete(caps) == S_OK, "DismDelete(caps) failed\n");

    hr = DismGetCapabilityInfo(session2, L"NetFX3~~~~", &cap_info);
    ok(hr == S_OK, "DismGetCapabilityInfo(NetFX3~~~~): %#lx\n", hr);
    if (SUCCEEDED(hr) && cap_info)
    {
        ok(cap_info->Name && !wcscmp(cap_info->Name, L"NetFX3~~~~"),
           "unexpected capability name %s\n", wine_dbgstr_w(cap_info->Name));
        ok(DismDelete(cap_info) == S_OK, "DismDelete(cap_info) failed\n");
    }

    hr = DismAddCapability(session2, L"NetFX3~~~~", FALSE, NULL, 0, NULL, NULL, NULL);
    ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
       "DismAddCapability: %#lx\n", hr);

    hr = DismRemoveCapability(session2, L"NetFX3~~~~", NULL, NULL, NULL);
    ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
       "DismRemoveCapability: %#lx\n", hr);

    /* 7. DismAddPackage / DismRemovePackage with synthetic CAB */
    GetTempPathA(sizeof(tmp_dir), tmp_dir);
    snprintf(mum_path, sizeof(mum_path), "%supdate_%lu.mum", tmp_dir, (unsigned long)GetCurrentProcessId());
    hf = CreateFileA(mum_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hf != INVALID_HANDLE_VALUE, "failed to create temp mum\n");
    if (hf != INVALID_HANDLE_VALUE)
    {
        WriteFile(hf, mum_xml, (DWORD)strlen(mum_xml), &wr, NULL);
        CloseHandle(hf);

        if (tmp_dir[strlen(tmp_dir) - 1] == '\\')
            tmp_dir[strlen(tmp_dir) - 1] = 0;

        snprintf(cab_pathA, sizeof(cab_pathA), "%s\\dismtest_%lu.cab", tmp_dir, (unsigned long)GetCurrentProcessId());
        if (build_test_cab(tmp_dir, strrchr(cab_pathA, '\\') + 1, mum_path))
        {
            MultiByteToWideChar(CP_ACP, 0, cab_pathA, -1, cab_pathW, ARRAY_SIZE(cab_pathW));

            hr = DismAddPackage(session2, cab_pathW, FALSE, FALSE, NULL, NULL, NULL);
            ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
               "DismAddPackage: %#lx\n", hr);

            pkgs = NULL;
            count = 0;
            hr = DismGetPackages(session2, &pkgs, &count);
            ok(hr == S_OK, "DismGetPackages after add: %#lx\n", hr);
            found_pkg = FALSE;
            if (SUCCEEDED(hr))
            {
                for (i = 0; i < count; i++)
                {
                    if (pkgs[i].PackageName && !wcsicmp(pkgs[i].PackageName, pkg_id))
                        found_pkg = TRUE;
                }
                DismDelete(pkgs);
            }
            ok(found_pkg, "added test package not found in DismGetPackages\n");

            hr = DismRemovePackage(session2, pkg_id, DismPackageName, NULL, NULL, NULL);
            ok(hr == S_OK || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED),
               "DismRemovePackage: %#lx\n", hr);

            pkgs = NULL;
            count = 0;
            hr = DismGetPackages(session2, &pkgs, &count);
            ok(hr == S_OK, "DismGetPackages after remove: %#lx\n", hr);
            found_pkg = FALSE;
            if (SUCCEEDED(hr))
            {
                for (i = 0; i < count; i++)
                {
                    if (pkgs[i].PackageName && !wcsicmp(pkgs[i].PackageName, pkg_id))
                        found_pkg = TRUE;
                }
                DismDelete(pkgs);
            }
            ok(!found_pkg, "removed test package still present in DismGetPackages\n");

            DeleteFileA(cab_pathA);
        }
        else
        {
            ok(0, "failed to build synthetic test CAB via FCI\n");
        }
        DeleteFileA(mum_path);
    }

    /* 8. Separator-only feature name & reserved storage session validation */
    hr = DismEnableFeature(session2, L";;;", NULL, DismPackageNone, FALSE, NULL, 0, FALSE, NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "DismEnableFeature(L\";;;\") expected E_INVALIDARG, got %#lx\n", hr);

    hr = DismDisableFeature(session2, L";;;", NULL, FALSE, NULL, NULL, NULL);
    ok(hr == E_INVALIDARG, "DismDisableFeature(L\";;;\") expected E_INVALIDARG, got %#lx\n", hr);

    {
        DWORD rs_state = 0xdeadbeef;
        hr = DismGetReservedStorageState(999999, &rs_state);
        ok(hr == DISMAPI_E_INVALID_DISM_SESSION, "invalid session reserved storage got %#lx\n", hr);
        hr = DismGetReservedStorageState(session2, &rs_state);
        ok(hr == S_OK, "valid session reserved storage got %#lx\n", hr);
    }

    ok(DismCloseSession(session2) == S_OK, "DismCloseSession(session2) failed\n");
    ok(DismShutdown() == S_OK, "DismShutdown failed\n");
}

struct cross_thread_ctx
{
    DismSession session;
    HRESULT hr;
};

static DWORD WINAPI open_session_thread(void *param)
{
    struct cross_thread_ctx *ctx = param;
    ctx->hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &ctx->session);
    return 0;
}

static DWORD WINAPI close_session_thread(void *param)
{
    struct cross_thread_ctx *ctx = param;
    ctx->hr = DismCloseSession(ctx->session);
    return 0;
}

static void test_cross_thread_session(void)
{
    struct cross_thread_ctx ctx;
    HANDLE th;
    HRESULT hr;

    hr = DismInitialize(DismLogErrors, NULL, NULL);
    ok(hr == S_OK, "DismInitialize(cross-thread): %#lx\n", hr);
    if (FAILED(hr)) return;

    /* Open on worker thread, close on main thread */
    ctx.session = 0;
    ctx.hr = E_FAIL;
    th = CreateThread(NULL, 0, open_session_thread, &ctx, 0, NULL);
    ok(th != NULL, "CreateThread(open) failed\n");
    if (th)
    {
        WaitForSingleObject(th, 15000);
        CloseHandle(th);
        ok(ctx.hr == S_OK && ctx.session != 0, "worker DismOpenSession: %#lx s=%u\n", ctx.hr, ctx.session);
        if (ctx.session)
        {
            hr = DismCloseSession(ctx.session);
            ok(hr == S_OK, "main-thread DismCloseSession: %#lx\n", hr);
        }
    }

    /* Open on main thread, close on worker thread */
    ctx.session = 0;
    ctx.hr = E_FAIL;
    hr = DismOpenSession(DISM_ONLINE_IMAGE, NULL, NULL, &ctx.session);
    ok(hr == S_OK && ctx.session != 0, "main DismOpenSession: %#lx\n", hr);
    if (SUCCEEDED(hr) && ctx.session)
    {
        th = CreateThread(NULL, 0, close_session_thread, &ctx, 0, NULL);
        ok(th != NULL, "CreateThread(close) failed\n");
        if (th)
        {
            WaitForSingleObject(th, 15000);
            CloseHandle(th);
            ok(ctx.hr == S_OK, "worker DismCloseSession: %#lx\n", ctx.hr);
        }
    }

    ok(DismShutdown() == S_OK, "DismShutdown(cross-thread) failed\n");
}

START_TEST(dismapi)
{
    test_abi_packing();
    test_lifecycle_and_errors();
    test_online_operations();
    test_cross_thread_session();
}
