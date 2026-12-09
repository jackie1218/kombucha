/*
 * AppModel (AppPolicyGet*, Package Identity, and AUMID) conformance tests
 *
 * Copyright 2026 Wine Project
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
#include <stdio.h>

#include <ntstatus.h>
#define WIN32_NO_STATUS
#include <windef.h>
#include <winbase.h>
#include <winreg.h>
#include <winerror.h>
#include <winnt.h>
#include <winternl.h>
#include <appmodel.h>

#include "wine/test.h"

static LONG (WINAPI *pVerifyApplicationUserModelId)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageFamilyName)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageFullName)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageId)(const PACKAGE_ID *);
static LONG (WINAPI *pPackagePublisherIdFromPublisher)(const WCHAR *, UINT32 *, WCHAR *);
static LONG (WINAPI *pGetCurrentPackagePath2)(PackagePathType, UINT32 *, WCHAR *);
static LONG (WINAPI *pGetCurrentPackageInfo2)(UINT32, PackagePathType, UINT32 *, BYTE *, UINT32 *);
static LONG (WINAPI *pGetCurrentPackageApplicationContext)(INT32, VOID *, PACKAGE_APPLICATION_CONTEXT_REFERENCE *);
static LONG (WINAPI *pGetPackagePathByFullName2)(const WCHAR *, PackagePathType, UINT32 *, WCHAR *);
static LONG (WINAPI *pGetPackageInfo2)(PACKAGE_INFO_REFERENCE, UINT32, PackagePathType, UINT32 *, BYTE *, UINT32 *);
static HMODULE (WINAPI *pLoadPackagedLibrary)(LPCWSTR, DWORD);
static NTSTATUS (WINAPI *pRtlQueryPackageIdentity)(HANDLE, WCHAR *, SIZE_T *, WCHAR *, SIZE_T *, BOOLEAN *);
static NTSTATUS (WINAPI *pRtlQueryPackageIdentityEx)(HANDLE, WCHAR *, SIZE_T *, WCHAR *, SIZE_T *, GUID *, ULONG64 *);

typedef LONG (WINAPI *app_policy_fn)(HANDLE, DWORD *);

static void test_app_policy_one(HMODULE hmod, const char *modname, const char *name,
                                DWORD expected_default, HANDLE real_token, HANDLE restricted_token)
{
    app_policy_fn fn = (void *)GetProcAddress(hmod, name);
    DWORD val;
    LONG ret;

    ok(fn != NULL, "%s!%s not exported\n", modname, name);
    if (!fn) return;

    winetest_push_context("%s!%s", modname, name);

    /* NULL checks */
    val = 0xdeadbeef;
    ret = fn(NULL, &val);
    ok(ret == ERROR_INVALID_PARAMETER, "NULL token: got %ld\n", ret);

    ret = fn(GetCurrentProcessToken(), NULL);
    ok(ret == ERROR_INVALID_PARAMETER, "NULL policy: got %ld\n", ret);

    ret = fn(NULL, NULL);
    ok(ret == ERROR_INVALID_PARAMETER, "both NULL: got %ld\n", ret);

    /* Invalid handle -> HRESULT_FROM_NT(STATUS_INVALID_HANDLE) = 0xD0000008 */
    val = 0xdeadbeef;
    ret = fn((HANDLE)(ULONG_PTR)0xdeadbeef, &val);
    ok(ret == (LONG)HRESULT_FROM_NT(STATUS_INVALID_HANDLE),
       "invalid handle: got %#lx, expected %#lx\n", ret, (LONG)HRESULT_FROM_NT(STATUS_INVALID_HANDLE));
    ok(val == 0, "invalid handle: policy = %lu\n", val);

    /* Wrong object type (process handle) -> HRESULT_FROM_NT(STATUS_OBJECT_TYPE_MISMATCH) = 0xD0000024 */
    val = 0xdeadbeef;
    ret = fn(GetCurrentProcess(), &val);
    ok(ret == (LONG)HRESULT_FROM_NT(STATUS_OBJECT_TYPE_MISMATCH),
       "process handle: got %#lx, expected %#lx\n", ret, (LONG)HRESULT_FROM_NT(STATUS_OBJECT_TYPE_MISMATCH));
    ok(val == 0, "process handle: policy = %lu\n", val);

    /* Token without TOKEN_QUERY -> HRESULT_FROM_NT(STATUS_ACCESS_DENIED) = 0xD0000022 */
    if (restricted_token)
    {
        val = 0xdeadbeef;
        ret = fn(restricted_token, &val);
        ok(ret == (LONG)HRESULT_FROM_NT(STATUS_ACCESS_DENIED),
           "no TOKEN_QUERY: got %#lx, expected %#lx\n", ret, (LONG)HRESULT_FROM_NT(STATUS_ACCESS_DENIED));
        ok(val == 0, "no TOKEN_QUERY: policy = %lu\n", val);
    }

    /* Valid pseudo-handles */
    val = 0xdeadbeef;
    ret = fn(GetCurrentProcessToken(), &val);
    ok(ret == ERROR_SUCCESS, "GetCurrentProcessToken: got %#lx\n", ret);
    ok(val == expected_default, "GetCurrentProcessToken: got %lu, expected %lu\n", val, expected_default);

    val = 0xdeadbeef;
    ret = fn(GetCurrentThreadEffectiveToken(), &val);
    ok(ret == ERROR_SUCCESS, "GetCurrentThreadEffectiveToken: got %#lx\n", ret);
    ok(val == expected_default, "GetCurrentThreadEffectiveToken: got %lu, expected %lu\n", val, expected_default);

    /* Real token with TOKEN_QUERY */
    if (real_token)
    {
        val = 0xdeadbeef;
        ret = fn(real_token, &val);
        ok(ret == ERROR_SUCCESS, "real token: got %#lx\n", ret);
        ok(val == expected_default, "real token: got %lu, expected %lu\n", val, expected_default);
    }

    winetest_pop_context();
}

static void test_app_policies(void)
{
    static const struct
    {
        const char *name;
        DWORD expected;
    } policies[] =
    {
        { "AppPolicyGetProcessTerminationMethod",    AppPolicyProcessTerminationMethod_ExitProcess },
        { "AppPolicyGetThreadInitializationType",    AppPolicyThreadInitializationType_None },
        { "AppPolicyGetShowDeveloperDiagnostic",     AppPolicyShowDeveloperDiagnostic_ShowUI },
        { "AppPolicyGetWindowingModel",              AppPolicyWindowingModel_ClassicDesktop },
        { "AppPolicyGetMediaFoundationCodecLoading", AppPolicyMediaFoundationCodecLoading_All },
        { "AppPolicyGetClrCompat",                   AppPolicyClrCompat_ClassicDesktop },
        { "AppPolicyGetCreateFileAccess",            AppPolicyCreateFileAccess_Full },
        { "AppPolicyGetLifecycleManagement",         AppPolicyLifecycleManagement_Unmanaged },
    };
    HMODULE hkb = GetModuleHandleA("kernelbase.dll");
    HMODULE hk32 = GetModuleHandleA("kernel32.dll");
    HANDLE real_token = NULL, restricted_token = NULL;
    unsigned int i;

    ok(AppPolicyClrCompat_ClassicDesktop == 1, "AppPolicyClrCompat_ClassicDesktop = %d\n", AppPolicyClrCompat_ClassicDesktop);
    ok(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &real_token),
       "OpenProcessToken(TOKEN_QUERY) failed: %lu\n", GetLastError());
    OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_DEFAULT, &restricted_token);

    for (i = 0; i < ARRAY_SIZE(policies); i++)
    {
        test_app_policy_one(hkb, "kernelbase", policies[i].name, policies[i].expected, real_token, restricted_token);
        test_app_policy_one(hk32, "kernel32", policies[i].name, policies[i].expected, real_token, restricted_token);
    }

    if (real_token) CloseHandle(real_token);
    if (restricted_token) CloseHandle(restricted_token);
}

static void test_current_and_process_package_queries(void)
{
    HMODULE hk32 = GetModuleHandleA("kernel32.dll");
    WCHAR buf[64];
    BYTE bbuf[64];
    UINT32 len, count;
    PACKAGE_INFO_REFERENCE ref;
    PACKAGE_ID valid_id;
    LONG ret;

    /* Verify kernel32 forwarders exist */
    ok(GetProcAddress(hk32, "GetCurrentPackageId") != NULL, "kernel32!GetCurrentPackageId missing\n");
    ok(GetProcAddress(hk32, "GetCurrentPackageFullName") != NULL, "kernel32!GetCurrentPackageFullName missing\n");
    ok(GetProcAddress(hk32, "GetCurrentPackageFamilyName") != NULL, "kernel32!GetCurrentPackageFamilyName missing\n");
    ok(GetProcAddress(hk32, "GetCurrentPackageInfo") != NULL, "kernel32!GetCurrentPackageInfo missing\n");
    ok(GetProcAddress(hk32, "GetCurrentPackagePath") != NULL, "kernel32!GetCurrentPackagePath missing\n");
    ok(GetProcAddress(hk32, "GetCurrentApplicationUserModelId") != NULL, "kernel32!GetCurrentApplicationUserModelId missing\n");
    ok(GetProcAddress(hk32, "GetPackageFullName") != NULL, "kernel32!GetPackageFullName missing\n");
    ok(GetProcAddress(hk32, "GetPackageFamilyName") != NULL, "kernel32!GetPackageFamilyName missing\n");
    ok(GetProcAddress(hk32, "GetPackageId") != NULL, "kernel32!GetPackageId missing\n");
    ok(GetProcAddress(hk32, "GetPackageInfo") != NULL, "kernel32!GetPackageInfo missing\n");
    ok(GetProcAddress(hk32, "GetPackagePath") != NULL, "kernel32!GetPackagePath missing\n");
    ok(GetProcAddress(hk32, "GetPackagePathByFullName") != NULL, "kernel32!GetPackagePathByFullName missing\n");
    ok(GetProcAddress(hk32, "GetApplicationUserModelId") != NULL, "kernel32!GetApplicationUserModelId missing\n");
    ok(GetProcAddress(hk32, "OpenPackageInfoByFullName") != NULL, "kernel32!OpenPackageInfoByFullName missing\n");
    ok(GetProcAddress(hk32, "ClosePackageInfo") != NULL, "kernel32!ClosePackageInfo missing\n");

    /* Parameter validation MUST happen BEFORE APPMODEL_ERROR_NO_PACKAGE / NO_APPLICATION */
    ok(GetCurrentPackageId(NULL, bbuf) == ERROR_INVALID_PARAMETER, "GetCurrentPackageId(NULL, buf)\n");
    len = 10;
    ok(GetCurrentPackageId(&len, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentPackageId(&10, NULL)\n");
    len = 0;
    ok(GetCurrentPackageId(&len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetCurrentPackageId(&0, NULL)\n");

    ok(GetCurrentPackageFullName(NULL, buf) == ERROR_INVALID_PARAMETER, "GetCurrentPackageFullName(NULL, buf)\n");
    len = 10;
    ok(GetCurrentPackageFullName(&len, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentPackageFullName(&10, NULL)\n");
    len = 0;
    ok(GetCurrentPackageFullName(&len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetCurrentPackageFullName(&0, NULL)\n");

    ok(GetCurrentPackageFamilyName(NULL, buf) == ERROR_INVALID_PARAMETER, "GetCurrentPackageFamilyName(NULL, buf)\n");
    len = 10;
    ok(GetCurrentPackageFamilyName(&len, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentPackageFamilyName(&10, NULL)\n");
    len = 0;
    ok(GetCurrentPackageFamilyName(&len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetCurrentPackageFamilyName(&0, NULL)\n");

    ok(GetCurrentPackagePath(NULL, buf) == ERROR_INVALID_PARAMETER, "GetCurrentPackagePath(NULL, buf)\n");
    len = 10;
    ok(GetCurrentPackagePath(&len, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentPackagePath(&10, NULL)\n");
    len = 0;
    ok(GetCurrentPackagePath(&len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetCurrentPackagePath(&0, NULL)\n");

    ok(GetCurrentPackageInfo(0, NULL, bbuf, &count) == ERROR_INVALID_PARAMETER, "GetCurrentPackageInfo(NULL len)\n");
    len = 10;
    ok(GetCurrentPackageInfo(0, &len, NULL, &count) == ERROR_INVALID_PARAMETER, "GetCurrentPackageInfo(&10, NULL)\n");
    len = sizeof(bbuf);
    ok(GetCurrentPackageInfo(0, &len, bbuf, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentPackageInfo(buf, NULL count)\n");
    len = 0;
    ok(GetCurrentPackageInfo(0, &len, NULL, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetCurrentPackageInfo(&0, NULL, NULL)\n");

    ok(GetCurrentApplicationUserModelId(NULL, buf) == ERROR_INVALID_PARAMETER, "GetCurrentAUMID(NULL)\n");
    len = 10;
    ok(GetCurrentApplicationUserModelId(&len, NULL) == ERROR_INVALID_PARAMETER, "GetCurrentAUMID(&10, NULL)\n");
    len = 0;
    ok(GetCurrentApplicationUserModelId(&len, NULL) == APPMODEL_ERROR_NO_APPLICATION, "GetCurrentAUMID(&0, NULL)\n");

    /* Process handle variants */
    len = 0;
    ok(GetPackageFullName(NULL, &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackageFullName(NULL)\n");
    ok(GetPackageFullName(GetCurrentProcess(), NULL, buf) == ERROR_INVALID_PARAMETER, "GetPackageFullName(proc, NULL)\n");
    len = 10;
    ok(GetPackageFullName(GetCurrentProcess(), &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackageFullName(proc, &10, NULL)\n");
    len = 0;
    ret = GetPackageFullName((HANDLE)(ULONG_PTR)0xdeadbeef, &len, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "GetPackageFullName(0xdeadbeef): got %ld\n", ret);
    len = 0;
    ok(GetPackageFullName(GetCurrentProcess(), &len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetPackageFullName(cur)\n");

    len = 0;
    ok(GetPackageFamilyName(NULL, &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackageFamilyName(NULL)\n");
    ret = GetPackageFamilyName((HANDLE)(ULONG_PTR)0xdeadbeef, &len, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "GetPackageFamilyName(0xdeadbeef): got %ld\n", ret);
    ok(GetPackageFamilyName(GetCurrentProcess(), &len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetPackageFamilyName(cur)\n");

    len = 0;
    ok(GetPackageId(NULL, &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackageId(NULL)\n");
    ret = GetPackageId((HANDLE)(ULONG_PTR)0xdeadbeef, &len, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "GetPackageId(0xdeadbeef): got %ld\n", ret);
    ok(GetPackageId(GetCurrentProcess(), &len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "GetPackageId(cur)\n");

    len = 0;
    ok(GetApplicationUserModelId(NULL, &len, NULL) == ERROR_INVALID_PARAMETER, "GetAUMID(NULL)\n");
    ret = GetApplicationUserModelId((HANDLE)(ULONG_PTR)0xdeadbeef, &len, NULL);
    ok(ret == ERROR_INVALID_HANDLE, "GetAUMID(0xdeadbeef): got %ld\n", ret);
    ok(GetApplicationUserModelId(GetCurrentProcess(), &len, NULL) == APPMODEL_ERROR_NO_APPLICATION, "GetAUMID(cur)\n");

    /* GetPackagePathByFullName, GetPackagePath, OpenPackageInfoByFullName, GetPackageInfo, ClosePackageInfo */
    len = 0;
    ok(GetPackagePathByFullName(NULL, &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackagePathByFullName(NULL)\n");
    ok(GetPackagePathByFullName(L"invalid", &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackagePathByFullName(invalid)\n");
    ok(GetPackagePathByFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", &len, NULL) == ERROR_NOT_FOUND,
       "GetPackagePathByFullName(valid)\n");

    memset(&valid_id, 0, sizeof(valid_id));
    valid_id.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    valid_id.version.Major = 1;
    valid_id.name = (WCHAR *)L"Contoso.App";
    valid_id.publisherId = (WCHAR *)L"8wekyb3d8bbwe";
    len = 0;
    ok(GetPackagePath(NULL, 0, &len, NULL) == ERROR_INVALID_PARAMETER, "GetPackagePath(NULL)\n");
    ok(GetPackagePath(&valid_id, 0, &len, NULL) == ERROR_NOT_FOUND, "GetPackagePath(valid)\n");

    ok(OpenPackageInfoByFullName(NULL, 0, &ref) == ERROR_INVALID_PARAMETER, "OpenPackageInfo(NULL)\n");
    ok(OpenPackageInfoByFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", 1, &ref) == ERROR_INVALID_PARAMETER,
       "OpenPackageInfo(reserved=1)\n");
    ok(OpenPackageInfoByFullName(L"invalid", 0, &ref) == ERROR_INVALID_PARAMETER, "OpenPackageInfo(invalid)\n");
    ok(OpenPackageInfoByFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", 0, &ref) == ERROR_NOT_FOUND,
       "OpenPackageInfo(valid)\n");

    len = 0;
    ok(GetPackageInfo(NULL, 0, &len, NULL, NULL) == ERROR_INVALID_PARAMETER, "GetPackageInfo(NULL)\n");
    ok(ClosePackageInfo(NULL) == ERROR_INVALID_PARAMETER, "ClosePackageInfo(NULL)\n");
}

static void test_package_parsers_and_formatters(void)
{
    static const struct
    {
        UINT32 arch;
        const WCHAR *arch_str;
    } archs[] =
    {
        { PROCESSOR_ARCHITECTURE_INTEL,         L"x86" },
        { PROCESSOR_ARCHITECTURE_ARM,           L"arm" },
        { PROCESSOR_ARCHITECTURE_AMD64,         L"x64" },
        { PROCESSOR_ARCHITECTURE_NEUTRAL,       L"neutral" },
        { PROCESSOR_ARCHITECTURE_ARM64,         L"arm64" },
        { PROCESSOR_ARCHITECTURE_IA32_ON_ARM64, L"x86a64" },
        { PROCESSOR_ARCHITECTURE_UNKNOWN,       L"unknown" },
    };
    static const WCHAR *invalid_names[] =
    {
        L"ab",            /* too short */
        L"con",
        L"NUL",
        L"com1",
        L"LPT9",
        L"con.foo",
        L"xn--abc",
        L"foo.xn--bar",
        L"foo.",          /* trailing dot */
        L"bad_name",      /* underscore */
        L"bad name",      /* space */
    };
    static const WCHAR *invalid_pubids[] =
    {
        L"8wekyb3d8bbwi", /* 'i' forbidden */
        L"8wekyb3d8bbwl", /* 'l' forbidden */
        L"8wekyb3d8bbwo", /* 'o' forbidden */
        L"8wekyb3d8bbwu", /* 'u' forbidden */
        L"8wekyb3d8bbwI", /* 'I' forbidden */
        L"8wekyb3d8bbwL", /* 'L' forbidden */
        L"8wekyb3d8bbwO", /* 'O' forbidden */
        L"8wekyb3d8bbwU", /* 'U' forbidden */
        L"8wekyb3d8bbw",  /* len 12 */
        L"8wekyb3d8bbwee",/* len 14 */
    };
    PACKAGE_ID id, *parsed;
    BYTE id_buf[512];
    WCHAR out[256], name_buf[64], pub_buf[32];
    UINT32 len, len2, expected_bytes;
    unsigned int i;
    LONG ret;

    /* Publisher ID KAT: Microsoft -> 8wekyb3d8bbwe */
    memset(&id, 0, sizeof(id));
    id.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    id.version.Major = 1;
    id.version.Minor = 2;
    id.version.Build = 3;
    id.version.Revision = 4;
    id.name = (WCHAR *)L"Contoso.App";
    id.publisher = (WCHAR *)L"CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US";
    id.resourceId = NULL;
    id.publisherId = NULL;

    /* Probe with 0, req - 1, then exact req */
    len = 0;
    ret = PackageFullNameFromId(&id, &len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "got %ld\n", ret);
    ok(len == wcslen(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe") + 1, "len = %u\n", len);

    len = len - 1;
    out[0] = 'X';
    ret = PackageFullNameFromId(&id, &len, out);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "req-1 got %ld\n", ret);
    ok(out[0] == 'X', "buffer modified on insufficient buffer\n");

    ret = PackageFullNameFromId(&id, &len, out);
    ok(ret == ERROR_SUCCESS, "exact got %ld\n", ret);
    ok(!wcscmp(out, L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe"), "got %s\n", debugstr_w(out));

    /* Round-trip through PackageIdFromFullName */
    expected_bytes = sizeof(PACKAGE_ID) + (UINT32)((wcslen(L"Contoso.App") + 1 + 1 + 14) * sizeof(WCHAR));
    ok(expected_bytes == (sizeof(void *) == 8 ? 0x50 : 0x40) + wcslen(L"Contoso.App") * 2,
       "expected_bytes = %u\n", expected_bytes);
    len = 0;
    ret = PackageIdFromFullName(out, PACKAGE_INFORMATION_BASIC, &len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "got %ld\n", ret);
    ok(len == expected_bytes, "len = %u, expected %u\n", len, expected_bytes);

    ret = PackageIdFromFullName(out, PACKAGE_INFORMATION_BASIC, &len, id_buf);
    ok(ret == ERROR_SUCCESS, "got %ld\n", ret);
    parsed = (PACKAGE_ID *)id_buf;
    ok(!wcscmp(parsed->name, L"Contoso.App"), "name = %s\n", debugstr_w(parsed->name));
    ok(parsed->resourceId != NULL && !wcscmp(parsed->resourceId, L""), "resourceId = %s\n", debugstr_w(parsed->resourceId));
    ok(!wcscmp(parsed->publisherId, L"8wekyb3d8bbwe"), "pubId = %s\n", debugstr_w(parsed->publisherId));
    ok(parsed->publisher == NULL, "publisher = %p\n", parsed->publisher);
    ok(parsed->processorArchitecture == PROCESSOR_ARCHITECTURE_AMD64, "arch = %u\n", parsed->processorArchitecture);

    /* PACKAGE_INFORMATION_FULL returns ERROR_NOT_FOUND for valid non-installed name */
    len = sizeof(id_buf);
    ret = PackageIdFromFullName(out, PACKAGE_INFORMATION_FULL, &len, id_buf);
    ok(ret == ERROR_NOT_FOUND, "FULL got %ld\n", ret);

    /* All 7 architectures */
    for (i = 0; i < ARRAY_SIZE(archs); i++)
    {
        WCHAR expected[128];
        id.processorArchitecture = archs[i].arch;
        id.resourceId = (WCHAR *)L"res.1";
        id.publisherId = (WCHAR *)L"8wekyb3d8bbwe";
        len = ARRAY_SIZE(out);
        ret = PackageFullNameFromId(&id, &len, out);
        ok(ret == ERROR_SUCCESS, "arch %u: got %ld\n", archs[i].arch, ret);
        swprintf(expected, ARRAY_SIZE(expected), L"Contoso.App_1.2.3.4_%s_res.1_8wekyb3d8bbwe", archs[i].arch_str);
        ok(!wcscmp(out, expected), "arch %u: got %s, expected %s\n", archs[i].arch, debugstr_w(out), debugstr_w(expected));

        len = sizeof(id_buf);
        ret = PackageIdFromFullName(out, 0, &len, id_buf);
        ok(ret == ERROR_SUCCESS, "parse arch %u: got %ld\n", archs[i].arch, ret);
        ok(parsed->processorArchitecture == archs[i].arch, "parsed arch %u != %u\n",
           parsed->processorArchitecture, archs[i].arch);
    }

    /* Neutral tilde '~' resourceId allowed ONLY for PROCESSOR_ARCHITECTURE_NEUTRAL */
    id.resourceId = (WCHAR *)L"~";
    id.processorArchitecture = PROCESSOR_ARCHITECTURE_NEUTRAL;
    len = ARRAY_SIZE(out);
    ok(PackageFullNameFromId(&id, &len, out) == ERROR_SUCCESS, "neutral ~ should succeed\n");
    ok(!wcscmp(out, L"Contoso.App_1.2.3.4_neutral_~_8wekyb3d8bbwe"), "got %s\n", debugstr_w(out));
    ok(pVerifyPackageFullName(out) == ERROR_SUCCESS, "Verify neutral ~ should succeed\n");

    id.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    len = ARRAY_SIZE(out);
    ok(PackageFullNameFromId(&id, &len, out) == ERROR_INVALID_PARAMETER, "x64 ~ must fail\n");
    ok(pVerifyPackageFullName(L"Contoso.App_1.2.3.4_x64_~_8wekyb3d8bbwe") == ERROR_INVALID_PARAMETER,
       "Verify x64 ~ must fail\n");

    /* Invalid names & reserved names */
    id.resourceId = NULL;
    id.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    for (i = 0; i < ARRAY_SIZE(invalid_names); i++)
    {
        id.name = (WCHAR *)invalid_names[i];
        len = ARRAY_SIZE(out);
        ret = PackageFullNameFromId(&id, &len, out);
        ok(ret == ERROR_INVALID_PARAMETER, "invalid name %s: got %ld\n", debugstr_w(invalid_names[i]), ret);
    }

    /* Invalid publisherIds (Crockford exclusion i/l/o/u) */
    id.name = (WCHAR *)L"Contoso.App";
    for (i = 0; i < ARRAY_SIZE(invalid_pubids); i++)
    {
        id.publisherId = (WCHAR *)invalid_pubids[i];
        len = ARRAY_SIZE(out);
        ret = PackageFullNameFromId(&id, &len, out);
        ok(ret == ERROR_INVALID_PARAMETER, "invalid pubid %s: got %ld\n", debugstr_w(invalid_pubids[i]), ret);
    }

    /* PackageFamilyNameFromId ignores arch/resourceId */
    id.processorArchitecture = 9999;
    id.resourceId = (WCHAR *)L"~~~invalid~~~";
    id.publisherId = NULL;
    id.publisher = (WCHAR *)L"CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US";
    len = ARRAY_SIZE(out);
    ret = PackageFamilyNameFromId(&id, &len, out);
    ok(ret == ERROR_SUCCESS, "PackageFamilyNameFromId got %ld\n", ret);
    ok(!wcscmp(out, L"Contoso.App_8wekyb3d8bbwe"), "got %s\n", debugstr_w(out));
    ok(len == wcslen(L"Contoso.App_8wekyb3d8bbwe") + 1, "len = %u\n", len);

    /* PackageFamilyNameFromFullName validates full name completely */
    len = ARRAY_SIZE(out);
    ok(PackageFamilyNameFromFullName(L"Contoso.App_1.2.3.4_bogus__8wekyb3d8bbwe", &len, out) == ERROR_INVALID_PARAMETER,
       "bogus arch must fail\n");
    len = 0;
    ok(PackageFamilyNameFromFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", &len, NULL) == ERROR_INSUFFICIENT_BUFFER,
       "probe failed\n");
    ok(len == wcslen(L"Contoso.App_8wekyb3d8bbwe") + 1, "len = %u\n", len);
    ret = PackageFamilyNameFromFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", &len, out);
    ok(ret == ERROR_SUCCESS && !wcscmp(out, L"Contoso.App_8wekyb3d8bbwe"), "got %ld %s\n", ret, debugstr_w(out));

    /* PackageNameAndPublisherIdFromFamilyName dual-buffer contract */
    name_buf[0] = 'A';
    pub_buf[0] = 'B';
    len = ARRAY_SIZE(name_buf);
    len2 = 5; /* too small for publisherId (needs 14) */
    ret = PackageNameAndPublisherIdFromFamilyName(L"Contoso.App_8wekyb3d8bbwe", &len, name_buf, &len2, pub_buf);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "dual buffer got %ld\n", ret);
    ok(len == wcslen(L"Contoso.App") + 1, "req name len = %u\n", len);
    ok(len2 == 14, "req pub len = %u\n", len2);
    ok(name_buf[0] == 'A' && pub_buf[0] == 'B', "buffers must remain unmodified on INSUFFICIENT_BUFFER\n");

    ret = PackageNameAndPublisherIdFromFamilyName(L"Contoso.App_8wekyb3d8bbwe", &len, name_buf, &len2, pub_buf);
    ok(ret == ERROR_SUCCESS, "got %ld\n", ret);
    ok(!wcscmp(name_buf, L"Contoso.App"), "name = %s\n", debugstr_w(name_buf));
    ok(!wcscmp(pub_buf, L"8wekyb3d8bbwe"), "pub = %s\n", debugstr_w(pub_buf));
}

static void test_aumid_and_verify(void)
{
    WCHAR aumid[256], pfn[128], praid[128], long_praid[66];
    UINT32 len, len2;
    PACKAGE_ID id;
    LONG ret;
    int i;

    /* Format & Parse valid AUMID */
    len = 0;
    ret = FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App.Main1", &len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "got %ld\n", ret);
    ok(len == wcslen(L"Contoso.App_8wekyb3d8bbwe!App.Main1") + 1, "len = %u\n", len);

    ret = FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App.Main1", &len, aumid);
    ok(ret == ERROR_SUCCESS, "got %ld\n", ret);
    ok(!wcscmp(aumid, L"Contoso.App_8wekyb3d8bbwe!App.Main1"), "got %s\n", debugstr_w(aumid));

    /* Invalid PRAIDs: '-', '_', '!', space, empty, length 65 */
    len = ARRAY_SIZE(aumid);
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"", &len, aumid) == ERROR_INVALID_PARAMETER, "empty praid\n");
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App-1", &len, aumid) == ERROR_INVALID_PARAMETER, "hyphen praid\n");
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App_1", &len, aumid) == ERROR_INVALID_PARAMETER, "underscore praid\n");
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App!1", &len, aumid) == ERROR_INVALID_PARAMETER, "bang praid\n");
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", L"App 1", &len, aumid) == ERROR_INVALID_PARAMETER, "space praid\n");
    for (i = 0; i < 65; i++) long_praid[i] = 'a';
    long_praid[65] = 0;
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", long_praid, &len, aumid) == ERROR_INVALID_PARAMETER, "len 65 praid\n");
    long_praid[64] = 0;
    ok(FormatApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe", long_praid, &len, aumid) == ERROR_SUCCESS, "len 64 praid\n");

    /* Dual-buffer ParseApplicationUserModelId */
    pfn[0] = 'P';
    praid[0] = 'R';
    len = 5;
    len2 = ARRAY_SIZE(praid);
    ret = ParseApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe!App.Main1", &len, pfn, &len2, praid);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "got %ld\n", ret);
    ok(len == wcslen(L"Contoso.App_8wekyb3d8bbwe") + 1, "req pfn = %u\n", len);
    ok(len2 == wcslen(L"App.Main1") + 1, "req praid = %u\n", len2);
    ok(pfn[0] == 'P' && praid[0] == 'R', "buffers modified on INSUFFICIENT_BUFFER\n");

    ret = ParseApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe!App.Main1", &len, pfn, &len2, praid);
    ok(ret == ERROR_SUCCESS, "got %ld\n", ret);
    ok(!wcscmp(pfn, L"Contoso.App_8wekyb3d8bbwe"), "pfn = %s\n", debugstr_w(pfn));
    ok(!wcscmp(praid, L"App.Main1"), "praid = %s\n", debugstr_w(praid));

    /* All 4 Verify* APIs */
    ok(pVerifyApplicationUserModelId != NULL, "VerifyApplicationUserModelId missing\n");
    ok(pVerifyPackageFamilyName != NULL, "VerifyPackageFamilyName missing\n");
    ok(pVerifyPackageFullName != NULL, "VerifyPackageFullName missing\n");
    ok(pVerifyPackageId != NULL, "VerifyPackageId missing\n");

    ok(pVerifyApplicationUserModelId(NULL) == ERROR_INVALID_PARAMETER, "VerifyAUMID(NULL)\n");
    ok(pVerifyApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe!App.Main1") == ERROR_SUCCESS, "VerifyAUMID(valid)\n");
    ok(pVerifyApplicationUserModelId(L"Contoso.App_8wekyb3d8bbwe!App-1") == ERROR_INVALID_PARAMETER, "VerifyAUMID(invalid)\n");

    ok(pVerifyPackageFamilyName(NULL) == ERROR_INVALID_PARAMETER, "VerifyPFN(NULL)\n");
    ok(pVerifyPackageFamilyName(L"Contoso.App_8wekyb3d8bbwe") == ERROR_SUCCESS, "VerifyPFN(valid)\n");
    ok(pVerifyPackageFamilyName(L"con_8wekyb3d8bbwe") == ERROR_INVALID_PARAMETER, "VerifyPFN(reserved)\n");

    ok(pVerifyPackageFullName(NULL) == ERROR_INVALID_PARAMETER, "VerifyFullName(NULL)\n");
    ok(pVerifyPackageFullName(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe") == ERROR_SUCCESS, "VerifyFullName(valid)\n");
    ok(pVerifyPackageFullName(L"Contoso.App_1.2.3.4_x64_8wekyb3d8bbwe") == ERROR_INVALID_PARAMETER, "VerifyFullName(3 underscores)\n");

    memset(&id, 0, sizeof(id));
    id.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    id.name = (WCHAR *)L"Contoso.App";
    id.publisherId = (WCHAR *)L"8wekyb3d8bbwe";
    ok(pVerifyPackageId(NULL) == ERROR_INVALID_PARAMETER, "VerifyPackageId(NULL)\n");
    ok(pVerifyPackageId(&id) == ERROR_SUCCESS, "VerifyPackageId(valid)\n");
    id.name = (WCHAR *)L"nul";
    ok(pVerifyPackageId(&id) == ERROR_INVALID_PARAMETER, "VerifyPackageId(reserved)\n");
}

static void test_publisher_id_from_publisher(void)
{
    WCHAR buf[32], too_long[8194];
    UINT32 len;
    LONG ret;
    int i;

    ok(pPackagePublisherIdFromPublisher != NULL, "kernelbase!PackagePublisherIdFromPublisher missing\n");
    if (!pPackagePublisherIdFromPublisher) return;

    /* Invalid publisher strings */
    len = ARRAY_SIZE(buf);
    ok(pPackagePublisherIdFromPublisher(NULL, &len, buf) == ERROR_INVALID_PARAMETER, "NULL publisher\n");
    ok(pPackagePublisherIdFromPublisher(L"", &len, buf) == ERROR_INVALID_PARAMETER, "empty publisher\n");
    ok(pPackagePublisherIdFromPublisher(L"ab", &len, buf) == ERROR_INVALID_PARAMETER, "len 2 publisher\n");
    for (i = 0; i < 8193; i++) too_long[i] = 'a';
    too_long[8193] = 0;
    ok(pPackagePublisherIdFromPublisher(too_long, &len, buf) == ERROR_INVALID_PARAMETER, "len 8193 publisher\n");

    /* Invalid length / buffer params */
    ok(pPackagePublisherIdFromPublisher(L"CN=Test", NULL, buf) == ERROR_INVALID_PARAMETER, "NULL len\n");
    len = 14;
    ok(pPackagePublisherIdFromPublisher(L"CN=Test", &len, NULL) == ERROR_INVALID_PARAMETER, "len 14 NULL buf\n");

    /* Size probe (len=0, NULL buf) */
    len = 0;
    ret = pPackagePublisherIdFromPublisher(
        L"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US", &len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "probe got %ld\n", ret);
    ok(len == 14, "probe len = %u\n", len);

    /* Insufficient buffer (len=13) leaves output untouched */
    len = 13;
    buf[0] = 'Z';
    ret = pPackagePublisherIdFromPublisher(
        L"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US", &len, buf);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "len 13 got %ld\n", ret);
    ok(len == 14, "len 13 req = %u\n", len);
    ok(buf[0] == 'Z', "buffer modified on insufficient buffer\n");

    /* Self-check vector 1: Microsoft Windows -> cw5n1h2txyewy */
    ret = pPackagePublisherIdFromPublisher(
        L"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US", &len, buf);
    ok(ret == ERROR_SUCCESS, "KAT1 got %ld\n", ret);
    ok(len == 14, "KAT1 len = %u\n", len);
    ok(!wcscmp(buf, L"cw5n1h2txyewy"), "KAT1 got %s\n", debugstr_w(buf));

    /* Self-check vector 2: Microsoft Corporation -> 8wekyb3d8bbwe */
    len = ARRAY_SIZE(buf);
    ret = pPackagePublisherIdFromPublisher(
        L"CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US", &len, buf);
    ok(ret == ERROR_SUCCESS, "KAT2 got %ld\n", ret);
    ok(len == 14, "KAT2 len = %u\n", len);
    ok(!wcscmp(buf, L"8wekyb3d8bbwe"), "KAT2 got %s\n", debugstr_w(buf));
}

static void test_unpackaged_extended_apis(void)
{
    WCHAR buf[64];
    BYTE bbuf[64];
    UINT32 len, count;
    PACKAGE_APPLICATION_CONTEXT_REFERENCE app_ctx = (PACKAGE_APPLICATION_CONTEXT_REFERENCE)(ULONG_PTR)0xdead;
    SIZE_T fn_sz, app_sz;
    BOOLEAN packaged;
    GUID dyn_id;
    ULONG64 flags;
    HMODULE hmod;
    NTSTATUS status;

    ok(pGetCurrentPackagePath2 != NULL, "GetCurrentPackagePath2 missing\n");
    ok(pGetCurrentPackageInfo2 != NULL, "GetCurrentPackageInfo2 missing\n");
    ok(pGetCurrentPackageApplicationContext != NULL, "GetCurrentPackageApplicationContext missing\n");
    ok(pGetPackagePathByFullName2 != NULL, "GetPackagePathByFullName2 missing\n");
    ok(pGetPackageInfo2 != NULL, "GetPackageInfo2 missing\n");
    ok(pLoadPackagedLibrary != NULL, "LoadPackagedLibrary missing\n");
    ok(pRtlQueryPackageIdentity != NULL, "ntdll!RtlQueryPackageIdentity missing\n");
    ok(pRtlQueryPackageIdentityEx != NULL, "ntdll!RtlQueryPackageIdentityEx missing\n");

    if (pGetCurrentPackagePath2)
    {
        len = 0;
        ok(pGetCurrentPackagePath2((PackagePathType)6, &len, NULL) == ERROR_INVALID_PARAMETER, "Path2 invalid type\n");
        ok(pGetCurrentPackagePath2(PackagePathType_Install, NULL, buf) == ERROR_INVALID_PARAMETER, "Path2 NULL len\n");
        len = 10;
        ok(pGetCurrentPackagePath2(PackagePathType_Install, &len, NULL) == ERROR_INVALID_PARAMETER, "Path2 &10 NULL\n");
        len = 0;
        ok(pGetCurrentPackagePath2(PackagePathType_Install, &len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "Path2 install\n");
        ok(pGetCurrentPackagePath2(PackagePathType_Effective, &len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "Path2 effective\n");
    }

    if (pGetCurrentPackageInfo2)
    {
        len = 0;
        ok(pGetCurrentPackageInfo2(0, (PackagePathType)6, &len, NULL, NULL) == ERROR_INVALID_PARAMETER, "Info2 invalid type\n");
        ok(pGetCurrentPackageInfo2(0, PackagePathType_Install, NULL, bbuf, &count) == ERROR_INVALID_PARAMETER, "Info2 NULL len\n");
        len = 0;
        ok(pGetCurrentPackageInfo2(0, PackagePathType_Install, &len, NULL, NULL) == APPMODEL_ERROR_NO_PACKAGE, "Info2 unpackaged\n");
    }

    if (pGetCurrentPackageApplicationContext)
    {
        ok(pGetCurrentPackageApplicationContext(0, NULL, NULL) == ERROR_INVALID_PARAMETER, "AppCtx NULL out\n");
        ok(pGetCurrentPackageApplicationContext(0, (void *)1, &app_ctx) == ERROR_INVALID_PARAMETER, "AppCtx reserved\n");
        ok(pGetCurrentPackageApplicationContext(0, NULL, &app_ctx) == APPMODEL_ERROR_NO_PACKAGE, "AppCtx unpackaged\n");
        ok(app_ctx == NULL, "AppCtx out = %p\n", app_ctx);
    }

    if (pGetPackagePathByFullName2)
    {
        len = 0;
        ok(pGetPackagePathByFullName2(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", (PackagePathType)6, &len, NULL) == ERROR_INVALID_PARAMETER,
           "PathByFullName2 invalid type\n");
        ok(pGetPackagePathByFullName2(L"Contoso.App_1.2.3.4_x64__8wekyb3d8bbwe", PackagePathType_Effective, &len, NULL) == ERROR_NOT_FOUND,
           "PathByFullName2 not found\n");
    }

    if (pGetPackageInfo2)
    {
        PACKAGE_INFO_REFERENCE bad_ref = (PACKAGE_INFO_REFERENCE)(ULONG_PTR)0xdeadbeef;
        len = 0;
        ok(pGetPackageInfo2(NULL, 0, PackagePathType_Install, &len, NULL, NULL) == ERROR_INVALID_PARAMETER, "GetPackageInfo2 NULL ref\n");
        ok(GetPackageInfo(bad_ref, 0, &len, NULL, NULL) == ERROR_INVALID_PARAMETER, "GetPackageInfo invalid ref\n");
        ok(pGetPackageInfo2(bad_ref, 0, PackagePathType_Install, &len, NULL, NULL) == ERROR_INVALID_PARAMETER, "GetPackageInfo2 invalid ref\n");
        ok(ClosePackageInfo(bad_ref) == ERROR_INVALID_PARAMETER, "ClosePackageInfo invalid ref\n");
    }

    /* LoadPackagedLibrary: arg validation runs BEFORE APPMODEL_ERROR_NO_PACKAGE */
    if (pLoadPackagedLibrary)
    {
        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"foo.dll", 1);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "reserved=1: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(NULL, 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "NULL name: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "empty name: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"C:\\Windows\\System32\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "abs path: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "leading backslash: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"..\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "dotdot: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L".. \\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "dotdot trailing space: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"sub\\.. \\..\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "nested dotdot trailing space: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"...\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "triple-dot segment: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"foo\x01.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "control char: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"sub\\..\\kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "nested dotdot: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"../kernel32.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "slash dotdot: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"kernel32.dll", 0);
        ok(!hmod && GetLastError() == APPMODEL_ERROR_NO_PACKAGE, "valid rel unpackaged: %p err %lu\n", hmod, GetLastError());
    }

    if (pRtlQueryPackageIdentity && pRtlQueryPackageIdentityEx)
    {
        fn_sz = sizeof(buf);
        app_sz = sizeof(buf);
        status = pRtlQueryPackageIdentity(GetCurrentProcessToken(), buf, &fn_sz, buf, &app_sz, &packaged);
        ok(status == STATUS_NOT_FOUND, "unpackaged RtlQueryPackageIdentity: %#lx\n", status);
        status = pRtlQueryPackageIdentityEx(GetCurrentProcessToken(), buf, &fn_sz, buf, &app_sz, &dyn_id, &flags);
        ok(status == STATUS_NOT_FOUND, "unpackaged RtlQueryPackageIdentityEx: %#lx\n", status);
    }
}

/* =========================================================================
 * Live Packaged Process Tests (real AppxManifest.xml + child processes)
 * ========================================================================= */

#define TEST_PUBLISHER L"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US"
#define TEST_PUB_ID    L"cw5n1h2txyewy"
#ifdef _WIN64
#define TEST_ARCH_STR  L"x64"
#define TEST_ARCH_CODE PROCESSOR_ARCHITECTURE_AMD64
#else
#define TEST_ARCH_STR  L"x86"
#define TEST_ARCH_CODE PROCESSOR_ARCHITECTURE_INTEL
#endif
#define TEST_FULLNAME  L"Contoso.LiveUwpApp_1.2.3.4_" TEST_ARCH_STR L"__" TEST_PUB_ID
#define TEST_FAMILY    L"Contoso.LiveUwpApp_" TEST_PUB_ID
#define TEST_DEP_FULL  L"Contoso.Framework_2.0.0.0_neutral__" TEST_PUB_ID
#define TEST_DEP_FAM   L"Contoso.Framework_" TEST_PUB_ID

static BOOL write_file_bytes(const WCHAR *path, const void *data, DWORD len)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    BOOL ok_res;

    if (f == INVALID_HANDLE_VALUE) return FALSE;
    ok_res = WriteFile(f, data, len, &written, NULL) && written == len;
    CloseHandle(f);
    return ok_res;
}

static BOOL write_minimal_pe_dll(const WCHAR *path)
{
    BYTE image[0x400];
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS *nt;
    IMAGE_SECTION_HEADER *sec;

    memset(image, 0, sizeof(image));
    dos = (IMAGE_DOS_HEADER *)image;
    dos->e_magic = IMAGE_DOS_SIGNATURE;
    dos->e_lfanew = 0x80;

    nt = (IMAGE_NT_HEADERS *)(image + dos->e_lfanew);
    nt->Signature = IMAGE_NT_SIGNATURE;
#ifdef _WIN64
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    nt->FileHeader.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_DLL | IMAGE_FILE_LARGE_ADDRESS_AWARE;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt->OptionalHeader.ImageBase = 0x180000000ULL;
#else
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_I386;
    nt->FileHeader.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_DLL | IMAGE_FILE_32BIT_MACHINE;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    nt->OptionalHeader.ImageBase = 0x10000000;
#endif
    nt->FileHeader.NumberOfSections = 1;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(nt->OptionalHeader);

    nt->OptionalHeader.AddressOfEntryPoint = 0x1000;
    nt->OptionalHeader.SectionAlignment = 0x1000;
    nt->OptionalHeader.FileAlignment = 0x200;
    nt->OptionalHeader.MajorOperatingSystemVersion = 6;
    nt->OptionalHeader.MinorOperatingSystemVersion = 0;
    nt->OptionalHeader.MajorSubsystemVersion = 6;
    nt->OptionalHeader.MinorSubsystemVersion = 0;
    nt->OptionalHeader.SizeOfImage = 0x2000;
    nt->OptionalHeader.SizeOfHeaders = 0x200;
    nt->OptionalHeader.Subsystem = IMAGE_SUBSYSTEM_WINDOWS_CUI;
    nt->OptionalHeader.DllCharacteristics = IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE | IMAGE_DLLCHARACTERISTICS_NX_COMPAT;
    nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;

    sec = IMAGE_FIRST_SECTION(nt);
    memcpy(sec->Name, ".text", 5);
    sec->Misc.VirtualSize = 0x10;
    sec->VirtualAddress = 0x1000;
    sec->SizeOfRawData = 0x200;
    sec->PointerToRawData = 0x200;
    sec->Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ;

    /* DllMain: return TRUE */
#ifdef _WIN64
    image[0x200] = 0xb8; image[0x201] = 0x01; image[0x202] = 0x00; image[0x203] = 0x00; image[0x204] = 0x00; /* mov eax, 1 */
    image[0x205] = 0xc3; /* ret */
#else
    image[0x200] = 0xb8; image[0x201] = 0x01; image[0x202] = 0x00; image[0x203] = 0x00; image[0x204] = 0x00; /* mov eax, 1 */
    image[0x205] = 0xc2; image[0x206] = 0x0c; image[0x207] = 0x00; /* ret 12 */
#endif
    return write_file_bytes(path, image, sizeof(image));
}

static BOOL ptr_in_range(const void *ptr, const BYTE *base, UINT32 size)
{
    return (const BYTE *)ptr >= base && (const BYTE *)ptr < base + size;
}

static void check_policy_values(const DWORD expected[8])
{
    static const char * const names[8] =
    {
        "AppPolicyGetProcessTerminationMethod",
        "AppPolicyGetThreadInitializationType",
        "AppPolicyGetShowDeveloperDiagnostic",
        "AppPolicyGetWindowingModel",
        "AppPolicyGetMediaFoundationCodecLoading",
        "AppPolicyGetClrCompat",
        "AppPolicyGetCreateFileAccess",
        "AppPolicyGetLifecycleManagement",
    };
    HMODULE mods[2];
    HANDLE real_token = NULL;
    unsigned int m, i;

    mods[0] = GetModuleHandleA("kernelbase.dll");
    mods[1] = GetModuleHandleA("kernel32.dll");
    OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &real_token);

    for (m = 0; m < 2; m++)
    {
        for (i = 0; i < 8; i++)
        {
            app_policy_fn fn = (void *)GetProcAddress(mods[m], names[i]);
            DWORD val = 0xdeadbeef;
            LONG ret;

            ok(fn != NULL, "missing %s\n", names[i]);
            if (!fn) continue;

            ret = fn(GetCurrentProcessToken(), &val);
            ok(ret == ERROR_SUCCESS && val == expected[i], "%s (proc tok): ret=%ld val=%lu expected=%lu\n",
               names[i], ret, val, expected[i]);

            val = 0xdeadbeef;
            ret = fn(GetCurrentThreadEffectiveToken(), &val);
            ok(ret == ERROR_SUCCESS && val == expected[i], "%s (eff tok): ret=%ld val=%lu expected=%lu\n",
               names[i], ret, val, expected[i]);

            if (real_token)
            {
                val = 0xdeadbeef;
                ret = fn(real_token, &val);
                ok(ret == ERROR_SUCCESS && val == expected[i], "%s (real tok): ret=%ld val=%lu expected=%lu\n",
                   names[i], ret, val, expected[i]);
            }
        }
    }

    if (real_token) CloseHandle(real_token);
}

static void run_child_uwp(void)
{
    static const DWORD uwp_policies[8] =
    {
        AppPolicyProcessTerminationMethod_TerminateProcess,
        AppPolicyThreadInitializationType_InitializeWinRT,
        AppPolicyShowDeveloperDiagnostic_ShowUI,
        AppPolicyWindowingModel_Universal,
        AppPolicyMediaFoundationCodecLoading_InboxOnly,
        AppPolicyClrCompat_Universal,
        AppPolicyCreateFileAccess_Limited,
        AppPolicyLifecycleManagement_Managed,
    };
    WCHAR expected_root[MAX_PATH], expected_dep[MAX_PATH], abs_dll[MAX_PATH];
    WCHAR wbuf[MAX_PATH * 2], appbuf[128];
    BYTE bbuf[4096];
    UINT32 len, count;
    SIZE_T fn_sz, app_sz;
    BOOLEAN packaged;
    GUID dyn_id;
    ULONG64 flags;
    PACKAGE_ID *pid;
    PACKAGE_INFO *pinfo;
    PACKAGE_INFO_REFERENCE ref = NULL;
    PACKAGE_APPLICATION_CONTEXT_REFERENCE ctx0 = NULL, ctx1 = NULL, ctx2 = NULL;
    HANDLE real_proc = NULL, real_tok = NULL;
    HMODULE hmod;
    LONG ret;
    NTSTATUS status;
    WCHAR *slash;

    /* Determine expected MainPkg & DepPkg paths from our own exe path */
    ok(GetModuleFileNameW(NULL, expected_root, ARRAY_SIZE(expected_root)) > 0, "GetModuleFileNameW failed\n");
    slash = wcsrchr(expected_root, '\\');
    ok(slash != NULL, "no backslash in exe path\n");
    if (!slash) return;
    *slash = 0;

    wcscpy(expected_dep, expected_root);
    slash = wcsrchr(expected_dep, '\\');
    ok(slash != NULL, "no parent backslash\n");
    if (!slash) return;
    wcscpy(slash + 1, L"DepPkg");

    /* 1. GetCurrentPackageFullName */
    len = 0;
    ret = GetCurrentPackageFullName(&len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "FullName probe: %ld\n", ret);
    ok(len == wcslen(TEST_FULLNAME) + 1, "FullName len: %u\n", len);

    len = len - 1;
    wbuf[0] = 'X';
    ret = GetCurrentPackageFullName(&len, wbuf);
    ok(ret == ERROR_INSUFFICIENT_BUFFER, "FullName req-1: %ld\n", ret);
    ok(wbuf[0] == 'X', "FullName touched buffer on INSUFFICIENT_BUFFER\n");

    ret = GetCurrentPackageFullName(&len, wbuf);
    ok(ret == ERROR_SUCCESS, "FullName exact: %ld\n", ret);
    ok(!wcscmp(wbuf, TEST_FULLNAME), "FullName = %s\n", debugstr_w(wbuf));

    /* 2. GetCurrentPackageFamilyName */
    len = 0;
    ret = GetCurrentPackageFamilyName(&len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && len == wcslen(TEST_FAMILY) + 1, "Family probe: %ld len=%u\n", ret, len);
    ret = GetCurrentPackageFamilyName(&len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FAMILY), "Family = %s (%ld)\n", debugstr_w(wbuf), ret);

    /* 3. GetCurrentApplicationUserModelId */
    len = 0;
    ret = GetCurrentApplicationUserModelId(&len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && len == wcslen(TEST_FAMILY L"!MainApp") + 1, "AUMID probe: %ld len=%u\n", ret, len);
    ret = GetCurrentApplicationUserModelId(&len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FAMILY L"!MainApp"), "AUMID = %s (%ld)\n", debugstr_w(wbuf), ret);

    /* 4. GetCurrentPackagePath & GetCurrentPackagePath2 */
    len = 0;
    ret = GetCurrentPackagePath(&len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && len == wcslen(expected_root) + 1, "Path probe: %ld len=%u\n", ret, len);
    ret = GetCurrentPackagePath(&len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "Path = %s, expected %s\n",
       debugstr_w(wbuf), debugstr_w(expected_root));

    len = ARRAY_SIZE(wbuf);
    ret = pGetCurrentPackagePath2(PackagePathType_Effective, &len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "Path2 Effective: %ld %s\n", ret, debugstr_w(wbuf));
    len = ARRAY_SIZE(wbuf);
    ret = pGetCurrentPackagePath2(PackagePathType_Mutable, &len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "Path2 Mutable: %ld %s\n", ret, debugstr_w(wbuf));
    len = ARRAY_SIZE(wbuf);
    ret = pGetCurrentPackagePath2(PackagePathType_EffectiveExternal, &len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "Path2 EffExt: %ld %s\n", ret, debugstr_w(wbuf));
    len = ARRAY_SIZE(wbuf);
    ok(pGetCurrentPackagePath2(PackagePathType_MachineExternal, &len, wbuf) == ERROR_NOT_FOUND, "Path2 MachineExt\n");
    ok(pGetCurrentPackagePath2(PackagePathType_UserExternal, &len, wbuf) == ERROR_NOT_FOUND, "Path2 UserExt\n");
    ok(pGetCurrentPackagePath2((PackagePathType)6, &len, wbuf) == ERROR_INVALID_PARAMETER, "Path2 invalid\n");

    /* 5. GetCurrentPackageId (check all 4 pointers relocated strictly inside caller's buffer!) */
    len = 0;
    ret = GetCurrentPackageId(&len, NULL);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && len > sizeof(PACKAGE_ID), "PkgId probe: %ld len=%u\n", ret, len);
    ok(len <= sizeof(bbuf), "PkgId len %u too big\n", len);

    len = len - 1;
    bbuf[0] = 0xAA;
    ret = GetCurrentPackageId(&len, bbuf);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && bbuf[0] == 0xAA, "PkgId req-1: %ld\n", ret);

    ret = GetCurrentPackageId(&len, bbuf);
    ok(ret == ERROR_SUCCESS, "PkgId exact: %ld\n", ret);
    pid = (PACKAGE_ID *)bbuf;
    ok(pid->processorArchitecture == TEST_ARCH_CODE, "arch = %u\n", pid->processorArchitecture);
    ok(pid->version.Major == 1 && pid->version.Minor == 2 && pid->version.Build == 3 && pid->version.Revision == 4,
       "ver = %u.%u.%u.%u\n", pid->version.Major, pid->version.Minor, pid->version.Build, pid->version.Revision);
    ok(ptr_in_range(pid->name, bbuf, len) && !wcscmp(pid->name, L"Contoso.LiveUwpApp"), "name = %s\n", debugstr_w(pid->name));
    ok(ptr_in_range(pid->publisher, bbuf, len) && !wcscmp(pid->publisher, TEST_PUBLISHER), "pub = %s\n", debugstr_w(pid->publisher));
    ok(ptr_in_range(pid->resourceId, bbuf, len) && !wcscmp(pid->resourceId, L""), "res = %s\n", debugstr_w(pid->resourceId));
    ok(ptr_in_range(pid->publisherId, bbuf, len) && !wcscmp(pid->publisherId, TEST_PUB_ID), "pubId = %s\n", debugstr_w(pid->publisherId));

    /* 6. GetCurrentPackageInfo & GetCurrentPackageInfo2 (main + sibling dependency Contoso.Framework!) */
    len = 0;
    count = 99;
    ret = GetCurrentPackageInfo(PACKAGE_FILTER_HEAD, &len, NULL, &count);
    ok(ret == ERROR_INSUFFICIENT_BUFFER && count == 1, "Info HEAD probe: %ld count=%u\n", ret, count);
    ret = GetCurrentPackageInfo(PACKAGE_FILTER_HEAD, &len, bbuf, &count);
    ok(ret == ERROR_SUCCESS && count == 1, "Info HEAD: %ld count=%u\n", ret, count);
    pinfo = (PACKAGE_INFO *)bbuf;
    ok(ptr_in_range(pinfo[0].path, bbuf, len) && !wcsicmp(pinfo[0].path, expected_root), "Info[0].path = %s\n", debugstr_w(pinfo[0].path));
    ok(ptr_in_range(pinfo[0].packageFullName, bbuf, len) && !wcscmp(pinfo[0].packageFullName, TEST_FULLNAME), "Info[0].full\n");
    ok(ptr_in_range(pinfo[0].packageFamilyName, bbuf, len) && !wcscmp(pinfo[0].packageFamilyName, TEST_FAMILY), "Info[0].fam\n");
    ok(ptr_in_range(pinfo[0].packageId.publisher, bbuf, len) && !wcscmp(pinfo[0].packageId.publisher, TEST_PUBLISHER), "Info[0].pub\n");

    len = sizeof(bbuf);
    count = 0;
    ret = pGetCurrentPackageInfo2(PACKAGE_FILTER_DIRECT, PackagePathType_Effective, &len, bbuf, &count);
    ok(ret == ERROR_SUCCESS && count == 2, "Info2 DIRECT: %ld count=%u\n", ret, count);
    if (ret == ERROR_SUCCESS && count == 2)
    {
        pinfo = (PACKAGE_INFO *)bbuf;
        ok(!wcscmp(pinfo[0].packageFullName, TEST_FULLNAME), "Info2[0] = %s\n", debugstr_w(pinfo[0].packageFullName));
        ok(!wcscmp(pinfo[1].packageFullName, TEST_DEP_FULL), "Info2[1] = %s\n", debugstr_w(pinfo[1].packageFullName));
        ok(!wcscmp(pinfo[1].packageFamilyName, TEST_DEP_FAM), "Info2[1].fam = %s\n", debugstr_w(pinfo[1].packageFamilyName));
        ok(!wcsicmp(pinfo[1].path, expected_dep), "Info2[1].path = %s, expected %s\n",
           debugstr_w(pinfo[1].path), debugstr_w(expected_dep));
    }

    len = sizeof(bbuf);
    count = 99;
    ret = GetCurrentPackageInfo(PACKAGE_FILTER_DYNAMIC, &len, bbuf, &count);
    ok(ret == ERROR_SUCCESS && count == 0 && len == 0, "Info DYNAMIC: %ld count=%u len=%u\n", ret, count, len);

    /* 7. GetCurrentPackageApplicationContext */
    ok(pGetCurrentPackageApplicationContext(0, NULL, &ctx0) == ERROR_SUCCESS && ctx0 != NULL, "AppCtx(0)\n");
    ok(pGetCurrentPackageApplicationContext(1, NULL, &ctx1) == ERROR_SUCCESS && ctx1 != NULL && ctx1 != ctx0, "AppCtx(1)\n");
    ok(pGetCurrentPackageApplicationContext(2, NULL, &ctx2) == ERROR_SUCCESS && ctx2 != NULL && ctx2 != ctx1, "AppCtx(2)\n");
    ok(pGetCurrentPackageApplicationContext(3, NULL, &ctx2) == ERROR_INVALID_INDEX, "AppCtx(3) out of bounds\n");
    ok(pGetCurrentPackageApplicationContext(-1, NULL, &ctx2) == ERROR_INVALID_INDEX, "AppCtx(-1) out of bounds\n");

    /* 8. Process-handle variants for self */
    len = ARRAY_SIZE(wbuf);
    ok(GetPackageFullName(GetCurrentProcess(), &len, wbuf) == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FULLNAME), "GetPackageFullName(self)\n");
    len = ARRAY_SIZE(wbuf);
    ok(GetPackageFamilyName(GetCurrentProcess(), &len, wbuf) == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FAMILY), "GetPackageFamilyName(self)\n");
    len = sizeof(bbuf);
    ok(GetPackageId(GetCurrentProcess(), &len, bbuf) == ERROR_SUCCESS, "GetPackageId(self)\n");
    len = ARRAY_SIZE(wbuf);
    ok(GetApplicationUserModelId(GetCurrentProcess(), &len, wbuf) == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FAMILY L"!MainApp"), "GetAUMID(self)\n");

    real_proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, GetCurrentProcessId());
    if (real_proc)
    {
        len = ARRAY_SIZE(wbuf);
        ok(GetPackageFullName(real_proc, &len, wbuf) == ERROR_SUCCESS && !wcscmp(wbuf, TEST_FULLNAME), "GetPackageFullName(real self)\n");
        CloseHandle(real_proc);
    }

    /* 9. GetPackagePathByFullName[2], GetPackagePath, PackageIdFromFullName(FULL), OpenPackageInfoByFullName */
    len = ARRAY_SIZE(wbuf);
    ret = GetPackagePathByFullName(TEST_FULLNAME, &len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "PathByFullName main: %ld %s\n", ret, debugstr_w(wbuf));

    len = ARRAY_SIZE(wbuf);
    ret = pGetPackagePathByFullName2(TEST_DEP_FULL, PackagePathType_Effective, &len, wbuf);
    ok(ret == ERROR_SUCCESS && !wcsicmp(wbuf, expected_dep), "PathByFullName2 dep: %ld %s\n", ret, debugstr_w(wbuf));

    len = ARRAY_SIZE(wbuf);
    ok(GetPackagePath((const PACKAGE_ID *)bbuf, 0, &len, wbuf) == ERROR_SUCCESS && !wcsicmp(wbuf, expected_root), "GetPackagePath(self id)\n");

    len = sizeof(bbuf);
    ret = PackageIdFromFullName(TEST_FULLNAME, PACKAGE_INFORMATION_FULL, &len, bbuf);
    ok(ret == ERROR_SUCCESS, "PackageIdFromFullName FULL: %ld\n", ret);
    pid = (PACKAGE_ID *)bbuf;
    ok(pid->publisher != NULL && !wcscmp(pid->publisher, TEST_PUBLISHER), "FULL publisher = %s\n", debugstr_w(pid->publisher));

    ret = OpenPackageInfoByFullName(TEST_FULLNAME, 0, &ref);
    ok(ret == ERROR_SUCCESS && ref != NULL, "OpenPackageInfo main: %ld ref=%p\n", ret, ref);
    if (ref)
    {
        len = 0;
        count = 0;
        ret = GetPackageInfo(ref, PACKAGE_FILTER_DIRECT, &len, NULL, &count);
        ok(ret == ERROR_INSUFFICIENT_BUFFER && count == 2, "GetPackageInfo probe: %ld count=%u\n", ret, count);
        ret = pGetPackageInfo2(ref, PACKAGE_FILTER_DIRECT, PackagePathType_Install, &len, bbuf, &count);
        ok(ret == ERROR_SUCCESS && count == 2, "GetPackageInfo2: %ld count=%u\n", ret, count);
        ok(ClosePackageInfo(ref) == ERROR_SUCCESS, "ClosePackageInfo main\n");
        /* Double-close & use-after-close must safely return ERROR_INVALID_PARAMETER */
        ok(ClosePackageInfo(ref) == ERROR_INVALID_PARAMETER, "ClosePackageInfo double-close\n");
        len = 0;
        count = 0;
        ok(GetPackageInfo(ref, PACKAGE_FILTER_DIRECT, &len, NULL, &count) == ERROR_INVALID_PARAMETER,
           "GetPackageInfo after close\n");
        ok(pGetPackageInfo2(ref, PACKAGE_FILTER_DIRECT, PackagePathType_Install, &len, NULL, &count) == ERROR_INVALID_PARAMETER,
           "GetPackageInfo2 after close\n");
    }

    ref = NULL;
    ret = OpenPackageInfoByFullName(TEST_DEP_FULL, 0, &ref);
    ok(ret == ERROR_SUCCESS && ref != NULL, "OpenPackageInfo dep: %ld\n", ret);
    if (ref)
    {
        len = sizeof(bbuf);
        count = 0;
        ret = GetPackageInfo(ref, PACKAGE_FILTER_HEAD, &len, bbuf, &count);
        ok(ret == ERROR_SUCCESS && count == 1, "GetPackageInfo dep: %ld count=%u\n", ret, count);
        ok(ClosePackageInfo(ref) == ERROR_SUCCESS, "ClosePackageInfo dep\n");
    }

    /* 10. ntdll!RtlQueryPackageIdentity & RtlQueryPackageIdentityEx (byte sizes!) */
    fn_sz = 0;
    app_sz = 0;
    status = pRtlQueryPackageIdentity(GetCurrentProcessToken(), NULL, &fn_sz, NULL, &app_sz, &packaged);
    ok(status == STATUS_BUFFER_TOO_SMALL, "RtlQuery probe: %#lx\n", status);
    ok(fn_sz == (wcslen(TEST_FULLNAME) + 1) * sizeof(WCHAR), "RtlQuery fn_sz = %u\n", (UINT)fn_sz);
    ok(app_sz == (wcslen(L"MainApp") + 1) * sizeof(WCHAR), "RtlQuery app_sz = %u\n", (UINT)app_sz);

    fn_sz -= 2;
    wbuf[0] = 'Q';
    status = pRtlQueryPackageIdentity(GetCurrentProcessToken(), wbuf, &fn_sz, appbuf, &app_sz, &packaged);
    ok(status == STATUS_BUFFER_TOO_SMALL && wbuf[0] == 'Q', "RtlQuery small buf: %#lx\n", status);

    packaged = FALSE;
    status = pRtlQueryPackageIdentity(GetCurrentProcessToken(), wbuf, &fn_sz, appbuf, &app_sz, &packaged);
    ok(status == STATUS_SUCCESS, "RtlQuery exact: %#lx\n", status);
    ok(!wcscmp(wbuf, TEST_FULLNAME), "RtlQuery fullname = %s\n", debugstr_w(wbuf));
    ok(!wcscmp(appbuf, L"MainApp"), "RtlQuery appid = %s\n", debugstr_w(appbuf));
    ok(packaged == TRUE, "RtlQuery packaged = %d\n", packaged);

    memset(&dyn_id, 0xCC, sizeof(dyn_id));
    flags = 0;
    fn_sz = sizeof(wbuf);
    app_sz = sizeof(appbuf);
    status = pRtlQueryPackageIdentityEx(GetCurrentThreadEffectiveToken(), wbuf, &fn_sz, appbuf, &app_sz, &dyn_id, &flags);
    ok(status == STATUS_SUCCESS, "RtlQueryEx: %#lx\n", status);
    ok(!wcscmp(wbuf, TEST_FULLNAME) && !wcscmp(appbuf, L"MainApp"), "RtlQueryEx strings\n");
    ok(flags != 0, "RtlQueryEx flags = 0\n");
    ok(dyn_id.Data1 == 0 && dyn_id.Data2 == 0 && dyn_id.Data3 == 0, "RtlQueryEx dynamic_id not zeroed\n");

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &real_tok))
    {
        flags = 0;
        status = pRtlQueryPackageIdentityEx(real_tok, NULL, NULL, NULL, NULL, NULL, &flags);
        ok(status == STATUS_SUCCESS && flags != 0, "RtlQueryEx real tok flags-only: %#lx\n", status);
        CloseHandle(real_tok);
    }

    /* 11. LoadPackagedLibrary: in-package, subdir without ext, dep package, and traversal/escape rejection! */
    hmod = pLoadPackagedLibrary(L"pkg_helper.dll", 0);
    ok(hmod != NULL, "LoadPackagedLibrary(pkg_helper.dll) failed: %lu\n", GetLastError());
    if (hmod) FreeLibrary(hmod);

    hmod = pLoadPackagedLibrary(L"sub\\nested_helper", 0);
    ok(hmod != NULL, "LoadPackagedLibrary(sub\\nested_helper) failed: %lu\n", GetLastError());
    if (hmod) FreeLibrary(hmod);

    hmod = pLoadPackagedLibrary(L"dep_helper.dll", 0);
    ok(hmod != NULL, "LoadPackagedLibrary(dep_helper.dll) failed: %lu\n", GetLastError());
    if (hmod) FreeLibrary(hmod);

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"..\\outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal ..\\outside.dll: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"sub\\..\\..\\outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal nested: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"../outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal slash: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L".. \\outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal trailing space: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"sub\\.. \\..\\outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal nested trailing space: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"...\\outside.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "traversal triple-dot: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"pkg\x01.dll", 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "control char packaged: %p err %lu\n", hmod, GetLastError());

    /* Symlink escape rejection (file symlink & directory symlink pointing outside package root) */
    swprintf(abs_dll, ARRAY_SIZE(abs_dll), L"%s\\escape_link.dll", expected_root);
    if (GetFileAttributesW(abs_dll) != INVALID_FILE_ATTRIBUTES)
    {
        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"escape_link.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "file symlink escape: %p err %lu\n", hmod, GetLastError());

        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"escape_link", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "file symlink escape (no ext): %p err %lu\n", hmod, GetLastError());
    }
    swprintf(abs_dll, ARRAY_SIZE(abs_dll), L"%s\\escape_dir\\outside.dll", expected_root);
    if (GetFileAttributesW(abs_dll) != INVALID_FILE_ATTRIBUTES)
    {
        SetLastError(0xdeadbeef);
        hmod = pLoadPackagedLibrary(L"escape_dir\\outside.dll", 0);
        ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "dir symlink escape: %p err %lu\n", hmod, GetLastError());
    }

    swprintf(abs_dll, ARRAY_SIZE(abs_dll), L"%s\\pkg_helper.dll", expected_root);
    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(abs_dll, 0);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "absolute path: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"pkg_helper.dll", 1);
    ok(!hmod && GetLastError() == ERROR_INVALID_PARAMETER, "reserved != 0: %p err %lu\n", hmod, GetLastError());

    SetLastError(0xdeadbeef);
    hmod = pLoadPackagedLibrary(L"nonexistent_pkg_lib_xyz.dll", 0);
    ok(!hmod && GetLastError() == ERROR_MOD_NOT_FOUND, "missing dll: %p err %lu\n", hmod, GetLastError());

    /* 12. AppPolicyGet* in UWP mode */
    check_policy_values(uwp_policies);
}

static void run_child_desktop(void)
{
    static const DWORD desktop_pkg_policies[8] =
    {
        AppPolicyProcessTerminationMethod_ExitProcess,
        AppPolicyThreadInitializationType_None,
        AppPolicyShowDeveloperDiagnostic_ShowUI,
        AppPolicyWindowingModel_ClassicDesktop,
        AppPolicyMediaFoundationCodecLoading_All,
        AppPolicyClrCompat_PackagedDesktop,
        AppPolicyCreateFileAccess_Full,
        AppPolicyLifecycleManagement_Unmanaged,
    };
    WCHAR buf[256], appbuf[128];
    UINT32 len = ARRAY_SIZE(buf);
    SIZE_T fn_sz = sizeof(buf), app_sz = sizeof(appbuf);
    BOOLEAN packaged = FALSE;

    ok(GetCurrentApplicationUserModelId(&len, buf) == ERROR_SUCCESS, "desktop AUMID failed\n");
    ok(!wcscmp(buf, TEST_FAMILY L"!AltDesktop"), "desktop AUMID = %s\n", debugstr_w(buf));
    ok(pRtlQueryPackageIdentity(GetCurrentProcessToken(), buf, &fn_sz, appbuf, &app_sz, &packaged) == STATUS_SUCCESS,
       "desktop RtlQuery failed\n");
    ok(!wcscmp(appbuf, L"AltDesktop") && packaged == TRUE, "desktop appid = %s\n", debugstr_w(appbuf));
    check_policy_values(desktop_pkg_policies);
}

static void run_child_subdir(void)
{
    WCHAR buf[256];
    UINT32 len = ARRAY_SIZE(buf);

    ok(GetCurrentPackageFullName(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, TEST_FULLNAME),
       "subdir fullname = %s\n", debugstr_w(buf));
    len = ARRAY_SIZE(buf);
    ok(GetCurrentApplicationUserModelId(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, TEST_FAMILY L"!SubApp"),
       "subdir AUMID = %s\n", debugstr_w(buf));
}

static void run_child_unrelated(void)
{
    UINT32 len = 0;
    SIZE_T sz = 0;

    ok(GetCurrentPackageFullName(&len, NULL) == APPMODEL_ERROR_NO_PACKAGE, "unrelated exe must be unpackaged\n");
    ok(pRtlQueryPackageIdentity(GetCurrentProcessToken(), NULL, &sz, NULL, NULL, NULL) == STATUS_NOT_FOUND,
       "unrelated RtlQuery must return STATUS_NOT_FOUND\n");
}

static void run_child_env_manifest(void)
{
    WCHAR buf[256], appbuf[128];
    UINT32 len = ARRAY_SIZE(buf);
    SIZE_T fn_sz = sizeof(buf), app_sz = sizeof(appbuf);
    BOOLEAN packaged = FALSE;

    ok(GetCurrentPackageFullName(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, TEST_FULLNAME),
       "env manifest fullname = %s\n", debugstr_w(buf));
    ok(pRtlQueryPackageIdentity(GetCurrentProcessToken(), buf, &fn_sz, appbuf, &app_sz, &packaged) == STATUS_SUCCESS &&
       !wcscmp(buf, TEST_FULLNAME) && packaged == TRUE, "env manifest RtlQuery failed\n");
}

static void run_child_env_fullname(void)
{
    static const WCHAR expected_fn[] = L"Contoso.EnvApp_3.4.5.6_neutral__" TEST_PUB_ID;
    static const WCHAR expected_fam[] = L"Contoso.EnvApp_" TEST_PUB_ID;
    WCHAR buf[256], appbuf[128];
    UINT32 len = ARRAY_SIZE(buf);
    SIZE_T fn_sz = sizeof(buf), app_sz = sizeof(appbuf);
    BOOLEAN packaged = FALSE;

    ok(GetCurrentPackageFullName(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, expected_fn),
       "env fullname = %s\n", debugstr_w(buf));
    len = ARRAY_SIZE(buf);
    ok(GetCurrentPackageFamilyName(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, expected_fam),
       "env family = %s\n", debugstr_w(buf));
    len = ARRAY_SIZE(buf);
    ok(GetCurrentApplicationUserModelId(&len, buf) == ERROR_SUCCESS && !wcscmp(buf, L"Contoso.EnvApp_" TEST_PUB_ID L"!EnvMain"),
       "env AUMID = %s\n", debugstr_w(buf));
    ok(pRtlQueryPackageIdentity(GetCurrentProcessToken(), buf, &fn_sz, appbuf, &app_sz, &packaged) == STATUS_SUCCESS &&
       !wcscmp(buf, expected_fn) && !wcscmp(appbuf, L"EnvMain") && packaged == TRUE,
       "env fullname RtlQuery failed\n");
}

static void run_spawned_child(const WCHAR *exe, const WCHAR *mode, BOOL verify_cross_process)
{
    WCHAR cmdline[MAX_PATH * 2];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    DWORD exit_code = 0xdeadbeef;
    DWORD flags = verify_cross_process ? CREATE_SUSPENDED : 0;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));

    swprintf(cmdline, ARRAY_SIZE(cmdline), L"\"%s\" appmodel %s", exe, mode);
    ok(CreateProcessW(exe, cmdline, NULL, NULL, FALSE, flags, NULL, NULL, &si, &pi),
       "CreateProcessW(%s) failed: %lu\n", debugstr_w(mode), GetLastError());
    if (!pi.hProcess) return;

    if (verify_cross_process)
    {
        WCHAR buf[256];
        BYTE id_buf[512];
        UINT32 len;
        PACKAGE_ID *pid;
        LONG ret;

        len = ARRAY_SIZE(buf);
        ret = GetPackageFullName(pi.hProcess, &len, buf);
        ok(ret == ERROR_SUCCESS && !wcscmp(buf, TEST_FULLNAME), "cross-proc FullName: %ld %s\n", ret, debugstr_w(buf));

        len = ARRAY_SIZE(buf);
        ret = GetPackageFamilyName(pi.hProcess, &len, buf);
        ok(ret == ERROR_SUCCESS && !wcscmp(buf, TEST_FAMILY), "cross-proc FamilyName: %ld %s\n", ret, debugstr_w(buf));

        len = sizeof(id_buf);
        ret = GetPackageId(pi.hProcess, &len, id_buf);
        ok(ret == ERROR_SUCCESS, "cross-proc PackageId: %ld\n", ret);
        if (ret == ERROR_SUCCESS)
        {
            pid = (PACKAGE_ID *)id_buf;
            ok(!wcscmp(pid->name, L"Contoso.LiveUwpApp") && !wcscmp(pid->publisherId, TEST_PUB_ID),
               "cross-proc PackageId fields\n");
        }

        len = ARRAY_SIZE(buf);
        ret = GetApplicationUserModelId(pi.hProcess, &len, buf);
        ok(ret == ERROR_SUCCESS && !wcscmp(buf, TEST_FAMILY L"!MainApp"),
           "cross-proc AUMID: %ld %s\n", ret, debugstr_w(buf));

        ResumeThread(pi.hThread);
    }

    ok(WaitForSingleObject(pi.hProcess, 15000) == WAIT_OBJECT_0, "child %s timed out\n", debugstr_w(mode));
    ok(GetExitCodeProcess(pi.hProcess, &exit_code), "GetExitCodeProcess failed\n");
    ok(exit_code == 0, "child %s exited with %lu\n", debugstr_w(mode), exit_code);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

static void test_packaged_live(void)
{
    static const char main_manifest_fmt[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<!-- Clean-room test manifest -->\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\"\r\n"
        "         xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\">\r\n"
        "  <Identity Name=\"Contoso.LiveUwpApp\"\r\n"
        "            Publisher=\"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US\"\r\n"
        "            Version=\"1.2.3.4\"\r\n"
        "            ProcessorArchitecture=\"%s\" />\r\n"
        "  <Properties>\r\n"
        "    <DisplayName>Contoso Live App</DisplayName>\r\n"
        "    <PublisherDisplayName>Contoso</PublisherDisplayName>\r\n"
        "    <Logo>Assets\\Logo.png</Logo>\r\n"
        "  </Properties>\r\n"
        "  <Dependencies>\r\n"
        "    <PackageDependency Name=\"Contoso.Framework\" MinVersion=\"1.0.0.0\"\r\n"
        "                       Publisher=\"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US\" />\r\n"
        "  </Dependencies>\r\n"
        "  <Applications>\r\n"
        "    <Application Id=\"MainApp\" Executable=\"appx_child.exe\" EntryPoint=\"Contoso.LiveUwpApp.App\">\r\n"
        "      <uap:VisualElements DisplayName=\"Main\" Description=\"Test\" />\r\n"
        "    </Application>\r\n"
        "    <Application Id=\"AltDesktop\" Executable=\"other.exe\" EntryPoint=\"Windows.FullTrustApplication\" />\r\n"
        "    <Application Id=\"SubApp\" Executable=\"bin\\sub_child.exe\" EntryPoint=\"Contoso.LiveUwpApp.Sub\" />\r\n"
        "  </Applications>\r\n"
        "</Package>\r\n";
    static const char dep_manifest[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\r\n"
        "  <Identity Name=\"Contoso.Framework\"\r\n"
        "            Publisher=\"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US\"\r\n"
        "            Version=\"2.0.0.0\"\r\n"
        "            ProcessorArchitecture=\"neutral\" />\r\n"
        "  <Properties>\r\n"
        "    <Framework>true</Framework>\r\n"
        "  </Properties>\r\n"
        "</Package>\r\n";
    char main_manifest[2048];
    WCHAR temp_base[MAX_PATH], root_dir[MAX_PATH], main_dir[MAX_PATH], dep_dir[MAX_PATH];
    WCHAR sub_dir[MAX_PATH], bin_dir[MAX_PATH], self_exe[MAX_PATH];
    WCHAR main_manifest_path[MAX_PATH], dep_manifest_path[MAX_PATH];
    WCHAR child_exe[MAX_PATH], sub_exe[MAX_PATH], unrelated_exe[MAX_PATH];
    WCHAR pkg_dll[MAX_PATH], nested_dll[MAX_PATH], dep_dll[MAX_PATH], outside_dll[MAX_PATH];
    WCHAR escape_link[MAX_PATH], escape_dir[MAX_PATH];
    WCHAR odd_utf16_path[MAX_PATH], trunc_xml_path[MAX_PATH], valid_utf16_path[MAX_PATH];
    BOOL has_file_symlink = FALSE, has_dir_symlink = FALSE;

    ok(GetTempPathW(ARRAY_SIZE(temp_base), temp_base) > 0, "GetTempPathW failed\n");
    ok(GetModuleFileNameW(NULL, self_exe, ARRAY_SIZE(self_exe)) > 0, "GetModuleFileNameW failed\n");

    swprintf(root_dir, ARRAY_SIZE(root_dir), L"%swine_appx_test_%lu", temp_base, GetCurrentProcessId());
    swprintf(main_dir, ARRAY_SIZE(main_dir), L"%s\\MainPkg", root_dir);
    swprintf(dep_dir, ARRAY_SIZE(dep_dir), L"%s\\DepPkg", root_dir);
    swprintf(sub_dir, ARRAY_SIZE(sub_dir), L"%s\\sub", main_dir);
    swprintf(bin_dir, ARRAY_SIZE(bin_dir), L"%s\\bin", main_dir);

    ok(CreateDirectoryW(root_dir, NULL), "CreateDirectory root failed: %lu\n", GetLastError());
    ok(CreateDirectoryW(main_dir, NULL), "CreateDirectory main failed: %lu\n", GetLastError());
    ok(CreateDirectoryW(dep_dir, NULL), "CreateDirectory dep failed: %lu\n", GetLastError());
    ok(CreateDirectoryW(sub_dir, NULL), "CreateDirectory sub failed: %lu\n", GetLastError());
    ok(CreateDirectoryW(bin_dir, NULL), "CreateDirectory bin failed: %lu\n", GetLastError());

#ifdef _WIN64
    snprintf(main_manifest, sizeof(main_manifest), main_manifest_fmt, "x64");
#else
    snprintf(main_manifest, sizeof(main_manifest), main_manifest_fmt, "x86");
#endif

    swprintf(main_manifest_path, ARRAY_SIZE(main_manifest_path), L"%s\\AppxManifest.xml", main_dir);
    swprintf(dep_manifest_path, ARRAY_SIZE(dep_manifest_path), L"%s\\AppxManifest.xml", dep_dir);
    swprintf(child_exe, ARRAY_SIZE(child_exe), L"%s\\appx_child.exe", main_dir);
    swprintf(sub_exe, ARRAY_SIZE(sub_exe), L"%s\\sub_child.exe", bin_dir);
    swprintf(unrelated_exe, ARRAY_SIZE(unrelated_exe), L"%s\\unrelated.exe", bin_dir);
    swprintf(pkg_dll, ARRAY_SIZE(pkg_dll), L"%s\\pkg_helper.dll", main_dir);
    swprintf(nested_dll, ARRAY_SIZE(nested_dll), L"%s\\nested_helper.dll", sub_dir);
    swprintf(dep_dll, ARRAY_SIZE(dep_dll), L"%s\\dep_helper.dll", dep_dir);
    swprintf(outside_dll, ARRAY_SIZE(outside_dll), L"%s\\outside.dll", root_dir);
    swprintf(escape_link, ARRAY_SIZE(escape_link), L"%s\\escape_link.dll", main_dir);
    swprintf(escape_dir, ARRAY_SIZE(escape_dir), L"%s\\escape_dir", main_dir);
    swprintf(odd_utf16_path, ARRAY_SIZE(odd_utf16_path), L"%s\\odd_utf16.xml", root_dir);
    swprintf(trunc_xml_path, ARRAY_SIZE(trunc_xml_path), L"%s\\trunc.xml", root_dir);
    swprintf(valid_utf16_path, ARRAY_SIZE(valid_utf16_path), L"%s\\valid_utf16.xml", root_dir);

    ok(write_file_bytes(main_manifest_path, main_manifest, (DWORD)strlen(main_manifest)), "write main manifest\n");
    ok(write_file_bytes(dep_manifest_path, dep_manifest, (DWORD)strlen(dep_manifest)), "write dep manifest\n");
    ok(CopyFileW(self_exe, child_exe, FALSE), "copy child_exe\n");
    ok(CopyFileW(self_exe, sub_exe, FALSE), "copy sub_exe\n");
    ok(CopyFileW(self_exe, unrelated_exe, FALSE), "copy unrelated_exe\n");
    ok(write_minimal_pe_dll(pkg_dll), "write pkg_dll\n");
    ok(write_minimal_pe_dll(nested_dll), "write nested_dll\n");
    ok(write_minimal_pe_dll(dep_dll), "write dep_dll\n");
    ok(write_minimal_pe_dll(outside_dll), "write outside_dll\n");

    has_file_symlink = CreateSymbolicLinkW(escape_link, outside_dll, 0) ||
                       CreateSymbolicLinkW(escape_link, outside_dll, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE);
    ok(has_file_symlink, "CreateSymbolicLinkW(file) failed: %lu\n", GetLastError());
    has_dir_symlink = CreateSymbolicLinkW(escape_dir, root_dir, SYMBOLIC_LINK_FLAG_DIRECTORY) ||
                      CreateSymbolicLinkW(escape_dir, root_dir, SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE);
    ok(has_dir_symlink, "CreateSymbolicLinkW(dir) failed: %lu\n", GetLastError());

    /* 1. Live UWP child + cross-process parent queries */
    run_spawned_child(child_exe, L"child_uwp", TRUE);

    /* 2. Packaged desktop child selected via WINE_APPX_APPID */
    SetEnvironmentVariableW(L"WINE_APPX_APPID", L"AltDesktop");
    run_spawned_child(child_exe, L"child_desktop", FALSE);
    SetEnvironmentVariableW(L"WINE_APPX_APPID", NULL);

    /* 3. Subdirectory exe matching <Application Executable="bin\sub_child.exe"> */
    run_spawned_child(sub_exe, L"child_subdir", FALSE);

    /* 4. Unrelated exe in bin\ must stay unpackaged */
    run_spawned_child(unrelated_exe, L"child_unrelated", FALSE);

    /* 5. Priority 1: Explicit WINE_APPX_MANIFEST from unpackaged exe */
    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", main_manifest_path);
    run_spawned_child(self_exe, L"child_env_manifest", FALSE);
    SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);

    /* 6. Priority 3: Explicit WINE_PACKAGE_FULL_NAME + WINE_APPX_APPID */
    SetEnvironmentVariableW(L"WINE_PACKAGE_FULL_NAME", L"Contoso.EnvApp_3.4.5.6_neutral__" TEST_PUB_ID);
    SetEnvironmentVariableW(L"WINE_APPX_APPID", L"EnvMain");
    run_spawned_child(self_exe, L"child_env_fullname", FALSE);
    SetEnvironmentVariableW(L"WINE_PACKAGE_FULL_NAME", NULL);
    SetEnvironmentVariableW(L"WINE_APPX_APPID", NULL);

    /* 7. Registered package directory via HKCU\Software\Wine\AppX\Packages\<FullName> */
    {
        typedef LSTATUS (WINAPI *pRegCreateKeyExW)(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, REGSAM, const LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
        typedef LSTATUS (WINAPI *pRegSetValueExW)(HKEY, LPCWSTR, DWORD, DWORD, const BYTE *, DWORD);
        typedef LSTATUS (WINAPI *pRegDeleteKeyExW)(HKEY, LPCWSTR, REGSAM, DWORD);
        typedef LSTATUS (WINAPI *pRegCloseKey)(HKEY);
        HMODULE hkb = GetModuleHandleA("kernelbase.dll");
        pRegCreateKeyExW fnCreate = (void *)GetProcAddress(hkb, "RegCreateKeyExW");
        pRegSetValueExW fnSetVal = (void *)GetProcAddress(hkb, "RegSetValueExW");
        pRegDeleteKeyExW fnDelKey = (void *)GetProcAddress(hkb, "RegDeleteKeyExW");
        pRegCloseKey fnClose = (void *)GetProcAddress(hkb, "RegCloseKey");
        HKEY hkey = NULL;
        WCHAR reg_subkey[256];

        ok(fnCreate && fnSetVal && fnDelKey && fnClose, "Reg* exports missing in kernelbase\n");
        if (fnCreate && fnSetVal && fnDelKey && fnClose)
        {
            swprintf(reg_subkey, ARRAY_SIZE(reg_subkey), L"Software\\Wine\\AppX\\Packages\\%s", TEST_FULLNAME);
            if (fnCreate(HKEY_CURRENT_USER, reg_subkey, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL) == ERROR_SUCCESS)
            {
                WCHAR pbuf[MAX_PATH];
                BYTE ibuf[4096];
                UINT32 plen, pcnt;
                PACKAGE_INFO_REFERENCE rref = NULL;
                LONG rret;

                fnSetVal(hkey, L"Path", 0, REG_SZ, (const BYTE *)main_dir, (DWORD)((wcslen(main_dir) + 1) * sizeof(WCHAR)));
                fnClose(hkey);

                /* Unpackaged parent can now query registered package by full name! */
                plen = ARRAY_SIZE(pbuf);
                rret = GetPackagePathByFullName(TEST_FULLNAME, &plen, pbuf);
                ok(rret == ERROR_SUCCESS && !wcsicmp(pbuf, main_dir),
                   "reg GetPackagePathByFullName: %ld %s\n", rret, debugstr_w(pbuf));

                plen = sizeof(ibuf);
                rret = PackageIdFromFullName(TEST_FULLNAME, PACKAGE_INFORMATION_FULL, &plen, ibuf);
                ok(rret == ERROR_SUCCESS && ((PACKAGE_ID *)ibuf)->publisher != NULL &&
                   !wcscmp(((PACKAGE_ID *)ibuf)->publisher, TEST_PUBLISHER),
                   "reg PackageIdFromFullName(FULL): %ld\n", rret);

                rret = OpenPackageInfoByFullName(TEST_FULLNAME, 0, &rref);
                ok(rret == ERROR_SUCCESS && rref != NULL, "reg OpenPackageInfo: %ld\n", rret);
                if (rref)
                {
                    plen = sizeof(ibuf);
                    pcnt = 0;
                    rret = GetPackageInfo(rref, PACKAGE_FILTER_DIRECT, &plen, ibuf, &pcnt);
                    ok(rret == ERROR_SUCCESS && pcnt == 2, "reg GetPackageInfo: %ld cnt=%u\n", rret, pcnt);
                    ok(ClosePackageInfo(rref) == ERROR_SUCCESS, "reg ClosePackageInfo\n");
                }

                /* Child with WINE_PACKAGE_FULL_NAME resolves manifest from registered directory */
                SetEnvironmentVariableW(L"WINE_PACKAGE_FULL_NAME", TEST_FULLNAME);
                run_spawned_child(self_exe, L"child_env_manifest", FALSE);
                SetEnvironmentVariableW(L"WINE_PACKAGE_FULL_NAME", NULL);

                fnDelKey(HKEY_CURRENT_USER, reg_subkey, 0, 0);
            }
        }
    }

    /* 8. Malformed manifests (odd-byte UTF-16 & EOF-truncated <Identity) must be rejected;
     *    valid UTF-16LE manifest (with non-BMP entity) must load cleanly */
    {
        static const char trunc_manifest[] =
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
            "<Package><Identity Name=\"Contoso.Trunc\" "
            "Publisher=\"CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US\" "
            "Version=\"1.2.3.4\" ProcessorArchitecture=\"neutral\"";
        WCHAR wide_manifest[2048];
        BYTE utf16_buf[2 + sizeof(wide_manifest) + 1];
        size_t mlen = strlen(main_manifest), k;

        ok(mlen > 0 && mlen < ARRAY_SIZE(wide_manifest), "main_manifest len = %u\n", (UINT)mlen);
        if (mlen > 0 && mlen < ARRAY_SIZE(wide_manifest))
        {
            DWORD byte_len = (DWORD)(mlen * sizeof(WCHAR));
            for (k = 0; k < mlen; k++)
                wide_manifest[k] = (WCHAR)(unsigned char)main_manifest[k];
            utf16_buf[0] = 0xFF;
            utf16_buf[1] = 0xFE;
            memcpy(utf16_buf + 2, wide_manifest, byte_len);

            /* Valid even-byte UTF-16LE manifest must work */
            ok(write_file_bytes(valid_utf16_path, utf16_buf, 2 + byte_len), "write valid utf16 manifest\n");
            SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", valid_utf16_path);
            run_spawned_child(self_exe, L"child_env_manifest", FALSE);
            SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);

            /* Odd-byte UTF-16LE manifest must be rejected by both kernelbase and ntdll */
            utf16_buf[2 + byte_len] = 0x20;
            ok(write_file_bytes(odd_utf16_path, utf16_buf, 2 + byte_len + 1), "write odd utf16 manifest\n");
            SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", odd_utf16_path);
            run_spawned_child(self_exe, L"child_unrelated", FALSE);
            SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);
        }

        /* EOF-truncated <Identity tag without '>' must be rejected by both kernelbase and ntdll */
        ok(write_file_bytes(trunc_xml_path, trunc_manifest, (DWORD)strlen(trunc_manifest)), "write trunc manifest\n");
        SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", trunc_xml_path);
        run_spawned_child(self_exe, L"child_unrelated", FALSE);
        SetEnvironmentVariableW(L"WINE_APPX_MANIFEST", NULL);
    }

    /* Cleanup */
    DeleteFileW(valid_utf16_path);
    DeleteFileW(trunc_xml_path);
    DeleteFileW(odd_utf16_path);
    if (has_dir_symlink) RemoveDirectoryW(escape_dir);
    if (has_file_symlink) DeleteFileW(escape_link);
    DeleteFileW(outside_dll);
    DeleteFileW(dep_dll);
    DeleteFileW(nested_dll);
    DeleteFileW(pkg_dll);
    DeleteFileW(unrelated_exe);
    DeleteFileW(sub_exe);
    DeleteFileW(child_exe);
    DeleteFileW(dep_manifest_path);
    DeleteFileW(main_manifest_path);
    RemoveDirectoryW(bin_dir);
    RemoveDirectoryW(sub_dir);
    RemoveDirectoryW(dep_dir);
    RemoveDirectoryW(main_dir);
    RemoveDirectoryW(root_dir);
}

START_TEST(appmodel)
{
    HMODULE hkb = GetModuleHandleA("kernelbase.dll");
    HMODULE hnt = GetModuleHandleA("ntdll.dll");
    char **argv;
    int argc;

    pVerifyApplicationUserModelId = (void *)GetProcAddress(hkb, "VerifyApplicationUserModelId");
    pVerifyPackageFamilyName = (void *)GetProcAddress(hkb, "VerifyPackageFamilyName");
    pVerifyPackageFullName = (void *)GetProcAddress(hkb, "VerifyPackageFullName");
    pVerifyPackageId = (void *)GetProcAddress(hkb, "VerifyPackageId");
    pPackagePublisherIdFromPublisher = (void *)GetProcAddress(hkb, "PackagePublisherIdFromPublisher");
    pGetCurrentPackagePath2 = (void *)GetProcAddress(hkb, "GetCurrentPackagePath2");
    pGetCurrentPackageInfo2 = (void *)GetProcAddress(hkb, "GetCurrentPackageInfo2");
    pGetCurrentPackageApplicationContext = (void *)GetProcAddress(hkb, "GetCurrentPackageApplicationContext");
    pGetPackagePathByFullName2 = (void *)GetProcAddress(hkb, "GetPackagePathByFullName2");
    pGetPackageInfo2 = (void *)GetProcAddress(hkb, "GetPackageInfo2");
    pLoadPackagedLibrary = (void *)GetProcAddress(hkb, "LoadPackagedLibrary");
    pRtlQueryPackageIdentity = (void *)GetProcAddress(hnt, "RtlQueryPackageIdentity");
    pRtlQueryPackageIdentityEx = (void *)GetProcAddress(hnt, "RtlQueryPackageIdentityEx");

    argc = winetest_get_mainargs(&argv);
    if (argc >= 3)
    {
        if (!strcmp(argv[2], "child_uwp")) { run_child_uwp(); return; }
        if (!strcmp(argv[2], "child_desktop")) { run_child_desktop(); return; }
        if (!strcmp(argv[2], "child_subdir")) { run_child_subdir(); return; }
        if (!strcmp(argv[2], "child_unrelated")) { run_child_unrelated(); return; }
        if (!strcmp(argv[2], "child_env_manifest")) { run_child_env_manifest(); return; }
        if (!strcmp(argv[2], "child_env_fullname")) { run_child_env_fullname(); return; }
    }

    test_app_policies();
    test_current_and_process_package_queries();
    test_package_parsers_and_formatters();
    test_aumid_and_verify();
    test_publisher_id_from_publisher();
    test_unpackaged_extended_apis();
    test_packaged_live();
}
