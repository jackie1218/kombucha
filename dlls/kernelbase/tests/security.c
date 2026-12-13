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

#include "wine/test.h"

static BOOL (WINAPI *pDeriveCapabilitySidsFromName)(const WCHAR *, PSID **, DWORD *, PSID **, DWORD *);

static NTSTATUS (WINAPI *pRtlDeriveCapabilitySidsFromName)(UNICODE_STRING *, PSID, PSID);

static void test_DeriveCapabilitySidsFromName(void)
{
    BYTE auth_count_sid, auth_count_group_sid;
    PSID *check_group_sid, *check_sid;
    DWORD sid_count, group_sid_count;
    PSID *group_sids, *sids;
    UNICODE_STRING name_us;
    NTSTATUS status;
    DWORD size;
    BOOL bret;

    if (!pDeriveCapabilitySidsFromName)
    {
        win_skip ("DeriveCapabilitySidsFromName is not available.\n");
        return;
    }

    if (0)
    {
        /* Crashes on Windows. */
        pDeriveCapabilitySidsFromName(L"test", NULL, &group_sid_count, NULL, &sid_count);
    }

    sid_count = group_sid_count = 0xdeadbeef;
    SetLastError(0xdeadbeef);
    bret = pDeriveCapabilitySidsFromName(L"test", &group_sids, &group_sid_count, &sids, &sid_count);
    ok(bret && GetLastError() == 0xdeadbeef, "got bret %d, err %lu.\n", bret, GetLastError());
    ok(group_sid_count == 1, "got %lu.\n", group_sid_count);
    ok(sid_count == 1, "got %lu.\n", sid_count);

    auth_count_sid = *RtlSubAuthorityCountSid(sids[0]);
    auth_count_group_sid = *RtlSubAuthorityCountSid(group_sids[0]);

    size = RtlLengthRequiredSid(auth_count_sid);
    check_sid = malloc( size );
    size = RtlLengthRequiredSid(auth_count_group_sid);
    check_group_sid = malloc( size );

    RtlInitUnicodeString(&name_us, L"test");
    status = pRtlDeriveCapabilitySidsFromName(&name_us, check_group_sid, check_sid);
    ok(!status, "failed, status %#lx.\n", status);
    ok(!memcmp(sids[0], check_sid, RtlLengthRequiredSid(auth_count_sid)), "mismatch.\n");
    ok(!memcmp(group_sids[0], check_group_sid, RtlLengthRequiredSid(auth_count_group_sid)), "mismatch.\n");

    free(check_sid);
    free(check_group_sid);

    LocalFree(group_sids[0]);
    LocalFree(group_sids);
    LocalFree(sids[0]);
    LocalFree(sids);
}

static void test_security_stubs_and_helpers(HMODULE hmod)
{
    void (WINAPI *pQuerySecurityAccessMask)(SECURITY_INFORMATION, LPDWORD);
    void (WINAPI *pSetSecurityAccessMask)(SECURITY_INFORMATION, LPDWORD);
    DWORD (WINAPI *pGetSecurityDescriptorRMControl)(PSECURITY_DESCRIPTOR, PUCHAR);
    DWORD (WINAPI *pSetSecurityDescriptorRMControl)(PSECURITY_DESCRIPTOR, PUCHAR);
    BOOL (WINAPI *pIsValidRelativeSecurityDescriptor)(PSECURITY_DESCRIPTOR, ULONG, SECURITY_INFORMATION);
    BOOL (WINAPI *pMakeAbsoluteSD2)(PSECURITY_DESCRIPTOR, LPDWORD);
    HRESULT (WINAPI *pAppContainerDeriveSidFromMoniker)(LPCWSTR, PSID *);
    void (WINAPI *pAppContainerFreeMemory)(void *);
    BOOL (WINAPI *pInitializeSecurityDescriptor)(PSECURITY_DESCRIPTOR, DWORD);
    BOOL (WINAPI *pMakeSelfRelativeSD)(PSECURITY_DESCRIPTOR, PSECURITY_DESCRIPTOR, LPDWORD);
    BOOL (WINAPI *pIsValidSid)(PSID);
    SECURITY_DESCRIPTOR sd;
    BYTE rel_buf[256];
    DWORD mask = 0, rel_size, ret;
    UCHAR rm = 0x5a, out_rm = 0;
    BOOL bret;
    PSID sid = NULL;
    HRESULT hr;

    pQuerySecurityAccessMask = (void *)GetProcAddress(hmod, "QuerySecurityAccessMask");
    pSetSecurityAccessMask = (void *)GetProcAddress(hmod, "SetSecurityAccessMask");
    pGetSecurityDescriptorRMControl = (void *)GetProcAddress(hmod, "GetSecurityDescriptorRMControl");
    pSetSecurityDescriptorRMControl = (void *)GetProcAddress(hmod, "SetSecurityDescriptorRMControl");
    pIsValidRelativeSecurityDescriptor = (void *)GetProcAddress(hmod, "IsValidRelativeSecurityDescriptor");
    pMakeAbsoluteSD2 = (void *)GetProcAddress(hmod, "MakeAbsoluteSD2");
    pAppContainerDeriveSidFromMoniker = (void *)GetProcAddress(hmod, "AppContainerDeriveSidFromMoniker");
    pAppContainerFreeMemory = (void *)GetProcAddress(hmod, "AppContainerFreeMemory");
    pInitializeSecurityDescriptor = (void *)GetProcAddress(hmod, "InitializeSecurityDescriptor");
    pMakeSelfRelativeSD = (void *)GetProcAddress(hmod, "MakeSelfRelativeSD");
    pIsValidSid = (void *)GetProcAddress(hmod, "IsValidSid");

    if (pQuerySecurityAccessMask && pSetSecurityAccessMask)
    {
        pQuerySecurityAccessMask(OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &mask);
        ok(mask == READ_CONTROL, "got mask %#lx\n", mask);
        pQuerySecurityAccessMask(SACL_SECURITY_INFORMATION, &mask);
        ok(mask == ACCESS_SYSTEM_SECURITY, "got mask %#lx\n", mask);
        pQuerySecurityAccessMask(OWNER_SECURITY_INFORMATION | SACL_SECURITY_INFORMATION, &mask);
        ok(mask == (READ_CONTROL | ACCESS_SYSTEM_SECURITY), "got mask %#lx\n", mask);

        pSetSecurityAccessMask(OWNER_SECURITY_INFORMATION, &mask);
        ok(mask == WRITE_OWNER, "got mask %#lx\n", mask);
        pSetSecurityAccessMask(DACL_SECURITY_INFORMATION, &mask);
        ok(mask == WRITE_DAC, "got mask %#lx\n", mask);
        pSetSecurityAccessMask(SACL_SECURITY_INFORMATION, &mask);
        ok(mask == ACCESS_SYSTEM_SECURITY, "got mask %#lx\n", mask);
    }

    if (pGetSecurityDescriptorRMControl && pSetSecurityDescriptorRMControl && pInitializeSecurityDescriptor)
    {
        ok(pInitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION), "init sd failed\n");
        ret = pGetSecurityDescriptorRMControl(&sd, &out_rm);
        ok(ret == ERROR_INVALID_DATA, "got %lu\n", ret);
        ret = pSetSecurityDescriptorRMControl(&sd, &rm);
        ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
        ret = pGetSecurityDescriptorRMControl(&sd, &out_rm);
        ok(ret == ERROR_SUCCESS && out_rm == 0x5a, "got %lu, rm=%#x\n", ret, out_rm);
        ret = pSetSecurityDescriptorRMControl(&sd, NULL);
        ok(ret == ERROR_SUCCESS, "got %lu\n", ret);
        ret = pGetSecurityDescriptorRMControl(&sd, &out_rm);
        ok(ret == ERROR_INVALID_DATA, "got %lu\n", ret);
    }

    if (pIsValidRelativeSecurityDescriptor && pMakeAbsoluteSD2 && pInitializeSecurityDescriptor && pMakeSelfRelativeSD)
    {
        ok(pInitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION), "init sd failed\n");
        rel_size = sizeof(rel_buf);
        ok(pMakeSelfRelativeSD(&sd, rel_buf, &rel_size), "MakeSelfRelativeSD failed: %lu\n", GetLastError());
        bret = pIsValidRelativeSecurityDescriptor(rel_buf, rel_size, 0);
        ok(bret, "IsValidRelativeSecurityDescriptor failed: %lu\n", GetLastError());
        rel_size = sizeof(rel_buf);
        bret = pMakeAbsoluteSD2(rel_buf, &rel_size);
        ok(bret, "MakeAbsoluteSD2 failed: %lu\n", GetLastError());
    }

    if (pAppContainerDeriveSidFromMoniker && pAppContainerFreeMemory && pIsValidSid)
    {
        hr = pAppContainerDeriveSidFromMoniker(L"Test.AppContainer.Moniker", &sid);
        ok(hr == S_OK && sid != NULL, "got hr %#lx, sid %p\n", hr, sid);
        if (sid)
        {
            ok(pIsValidSid(sid), "derived SID invalid\n");
            pAppContainerFreeMemory(sid);
        }
    }
}

START_TEST(security)
{
    HMODULE hmod, ntdll;

    hmod = LoadLibraryA("kernelbase.dll");
    pDeriveCapabilitySidsFromName = (void *)GetProcAddress(hmod, "DeriveCapabilitySidsFromName");

    ntdll = LoadLibraryA("ntdll.dll");
    pRtlDeriveCapabilitySidsFromName = (void *)GetProcAddress(ntdll, "RtlDeriveCapabilitySidsFromName");

    test_DeriveCapabilitySidsFromName();
    test_security_stubs_and_helpers(hmod);
}
