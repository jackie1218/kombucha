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

#include <ntstatus.h>
#define WIN32_NO_STATUS
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <winnt.h>
#include <winternl.h>
#include <appmodel.h>

#include "wine/test.h"

static LONG (WINAPI *pVerifyApplicationUserModelId)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageFamilyName)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageFullName)(const WCHAR *);
static LONG (WINAPI *pVerifyPackageId)(const PACKAGE_ID *);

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

START_TEST(appmodel)
{
    HMODULE hkb = GetModuleHandleA("kernelbase.dll");

    pVerifyApplicationUserModelId = (void *)GetProcAddress(hkb, "VerifyApplicationUserModelId");
    pVerifyPackageFamilyName = (void *)GetProcAddress(hkb, "VerifyPackageFamilyName");
    pVerifyPackageFullName = (void *)GetProcAddress(hkb, "VerifyPackageFullName");
    pVerifyPackageId = (void *)GetProcAddress(hkb, "VerifyPackageId");

    test_app_policies();
    test_current_and_process_package_queries();
    test_package_parsers_and_formatters();
    test_aumid_and_verify();
}
