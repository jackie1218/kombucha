/*
 * Unit test suite for the virtual memory APIs.
 *
 * Copyright 2019 Remi Bernon for CodeWeavers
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winternl.h"
#include "wine/test.h"
#include "ddk/wdm.h"

static unsigned int page_size;

static DWORD64 (WINAPI *pGetEnabledXStateFeatures)(void);
static NTSTATUS (WINAPI *pRtlCreateUserStack)(SIZE_T, SIZE_T, ULONG, SIZE_T, SIZE_T, INITIAL_TEB *);
static NTSTATUS (WINAPI *pRtlCreateUserThread)(HANDLE, SECURITY_DESCRIPTOR*, BOOLEAN, ULONG, SIZE_T,
                                               SIZE_T, PRTL_THREAD_START_ROUTINE, void*, HANDLE*, CLIENT_ID* );
static ULONG64 (WINAPI *pRtlGetEnabledExtendedFeatures)(ULONG64);
static NTSTATUS (WINAPI *pRtlFreeUserStack)(void *);
static void * (WINAPI *pRtlFindExportedRoutineByName)(HMODULE,const char*);
static BOOL (WINAPI *pIsWow64Process)(HANDLE, PBOOL);
static NTSTATUS (WINAPI *pNtAllocateVirtualMemoryEx)(HANDLE, PVOID *, SIZE_T *, ULONG, ULONG,
                                                     MEM_EXTENDED_PARAMETER *, ULONG);
static NTSTATUS (WINAPI *pNtMapViewOfSectionEx)(HANDLE, HANDLE, PVOID *, const LARGE_INTEGER *, SIZE_T *,
        ULONG, ULONG, MEM_EXTENDED_PARAMETER *, ULONG);
static NTSTATUS (WINAPI *pNtSetInformationVirtualMemory)(HANDLE, VIRTUAL_MEMORY_INFORMATION_CLASS,
                                                         ULONG_PTR, PMEMORY_RANGE_ENTRY,
                                                         PVOID, ULONG);
static NTSTATUS (WINAPI *pNtExtendSection)(HANDLE, PLARGE_INTEGER);
static NTSTATUS (WINAPI *pNtUnmapViewOfSectionEx)(HANDLE, PVOID, ULONG);
static NTSTATUS (WINAPI *pNtReadVirtualMemoryEx)(HANDLE, const void *, void *, SIZE_T, SIZE_T *, ULONG);
static NTSTATUS (WINAPI *pNtAllocateUserPhysicalPages)(HANDLE, ULONG_PTR *, ULONG_PTR *);
static NTSTATUS (WINAPI *pNtAllocateUserPhysicalPagesEx)(HANDLE, ULONG_PTR *, ULONG_PTR *,
                                                         MEM_EXTENDED_PARAMETER *, ULONG);
static NTSTATUS (WINAPI *pNtFreeUserPhysicalPages)(HANDLE, ULONG_PTR *, ULONG_PTR *);
static NTSTATUS (WINAPI *pNtMapUserPhysicalPages)(void *, ULONG_PTR, ULONG_PTR *);
static NTSTATUS (WINAPI *pNtMapUserPhysicalPagesScatter)(void **, ULONG_PTR, ULONG_PTR *);
static DWORD (WINAPI *pOfferVirtualMemory)(void *, SIZE_T, OFFER_PRIORITY);
static DWORD (WINAPI *pReclaimVirtualMemory)(const void *, SIZE_T);
static DWORD (WINAPI *pDiscardVirtualMemory)(void *, SIZE_T);
static BOOL (WINAPI *pQueryVirtualMemoryInformation)(HANDLE, const void *, WIN32_MEMORY_INFORMATION_CLASS,
                                                     void *, SIZE_T, SIZE_T *);

#ifndef __aarch64__
static NTSTATUS (WINAPI *pRtlGetNativeSystemInformation)(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);
#endif

#ifdef __x86_64__
static BOOLEAN (WINAPI *pRtlIsEcCode)(const void *);
#endif

static const BOOL is_win64 = sizeof(void*) != sizeof(int);
static BOOL is_wow64;
static BOOL old_wow64;

static SYSTEM_BASIC_INFORMATION sbi;

static inline void *get_rva( HMODULE module, DWORD va )
{
    return (void *)((char *)module + va);
}

static HANDLE create_target_process(const char *arg)
{
    char **argv;
    char cmdline[MAX_PATH];
    PROCESS_INFORMATION pi;
    BOOL ret;
    STARTUPINFOA si = { 0 };
    si.cb = sizeof(si);

    winetest_get_mainargs(&argv);
    sprintf(cmdline, "%s %s %s", argv[0], argv[1], arg);
    ret = CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    ok(ret, "error: %lu\n", GetLastError());
    ret = CloseHandle(pi.hThread);
    ok(ret, "error %lu\n", GetLastError());
    return pi.hProcess;
}

static UINT_PTR get_zero_bits(UINT_PTR p)
{
    UINT_PTR z = 0;

#ifdef _WIN64
    if (p >= 0xffffffff)
        return (~(UINT_PTR)0) >> get_zero_bits(p >> 32);
#endif

    if (p == 0) return 0;
    while ((p >> (31 - z)) != 1) z++;
    return z;
}

static UINT_PTR get_zero_bits_mask(ULONG_PTR z)
{
    if (z >= 32)
    {
        z = get_zero_bits(z);
#ifdef _WIN64
        if (z >= 32) return z;
#endif
    }
    return (~(UINT32)0) >> z;
}

static void test_NtAllocateVirtualMemory(void)
{
    SYSTEM_INFO si;
    void *addr1, *addr2;
    NTSTATUS status;
    ULONG_PTR max_address, granularity_mask;
    SIZE_T size;
    NTSTATUS limit_status;
    ULONG_PTR zero_bits;

    /* simple allocation should success */
    size = 0x1000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_SUCCESS, "NtAllocateVirtualMemory returned %08lx\n", status);

    /* allocation conflicts because of 64k align */
    size = 0x1000;
    addr2 = (char *)addr1 + 0x1000;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "NtAllocateVirtualMemory returned %08lx\n", status);

    /* it should conflict, even when zero_bits is explicitly set */
    size = 0x1000;
    addr2 = (char *)addr1 + 0x1000;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, 12, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "NtAllocateVirtualMemory returned %08lx\n", status);

    /* 1 zero bits should zero 63-31 upper bits */
    size = 0x1000;
    addr2 = NULL;
    zero_bits = 1;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, zero_bits, &size,
                                     MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                     PAGE_READWRITE);
    ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY ||
       broken(status == STATUS_INVALID_PARAMETER_3) /* winxp */,
       "NtAllocateVirtualMemory returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok(((UINT_PTR)addr2 >> (32 - zero_bits)) == 0,
           "NtAllocateVirtualMemory returned address: %p\n", addr2);

        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
        ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory return %08lx, addr2: %p\n", status, addr2);
    }

    for (zero_bits = 2; zero_bits <= 20; zero_bits++)
    {
        size = 0x1000;
        addr2 = NULL;
        status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, zero_bits, &size,
                                         MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                         PAGE_READWRITE);
        ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY ||
           broken(zero_bits == 20 && status == STATUS_CONFLICTING_ADDRESSES) /* w1064v1809 */,
           "NtAllocateVirtualMemory with %d zero_bits returned %08lx\n", (int)zero_bits, status);
        if (status == STATUS_SUCCESS)
        {
            ok(((UINT_PTR)addr2 >> (32 - zero_bits)) == 0,
               "NtAllocateVirtualMemory with %d zero_bits returned address %p\n", (int)zero_bits, addr2);

            size = 0;
            status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
            ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory return %08lx, addr2: %p\n", status, addr2);
        }
    }

    /* 21 zero bits never succeeds */
    size = 0x1000;
    addr2 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, 21, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_NO_MEMORY || status == STATUS_INVALID_PARAMETER,
       "NtAllocateVirtualMemory returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
        ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory return %08lx, addr2: %p\n", status, addr2);
    }

    /* 22 zero bits is invalid */
    size = 0x1000;
    addr2 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, 22, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
       "NtAllocateVirtualMemory returned %08lx\n", status);

    /* zero bits > 31 should be considered as a leading zeroes bitmask on 64bit and WoW64 */
    size = 0x1000;
    addr2 = NULL;
    zero_bits = 0x1aaaaaaa;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, zero_bits, &size,
                                      MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                      PAGE_READWRITE);

    if (!is_win64 && !is_wow64)
    {
        ok(status == STATUS_INVALID_PARAMETER_3, "NtAllocateVirtualMemory returned %08lx\n", status);
    }
    else
    {
        ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY,
           "NtAllocateVirtualMemory returned %08lx\n", status);
        if (status == STATUS_SUCCESS)
        {
            ok(((UINT_PTR)addr2 & ~get_zero_bits_mask(zero_bits)) == 0 &&
               ((UINT_PTR)addr2 & ~zero_bits) != 0, /* only the leading zeroes matter */
               "NtAllocateVirtualMemory returned address %p\n", addr2);

            size = 0;
            status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
            ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory return %08lx, addr2: %p\n", status, addr2);
        }
    }

    /* AT_ROUND_TO_PAGE flag is not supported for NtAllocateVirtualMemory */
    size = 0x1000;
    addr2 = (char *)addr1 + 0x1000;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr2, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT | AT_ROUND_TO_PAGE, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER_5 || status == STATUS_INVALID_PARAMETER,
       "NtAllocateVirtualMemory returned %08lx\n", status);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory failed\n");

    /* NtFreeVirtualMemory tests */

    size = 0x10000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_SUCCESS, "NtAllocateVirtualMemory returned %08lx\n", status);

    size = 2;
    addr2 = (char *)addr1 + 0x1fff;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_DECOMMIT);
    ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory failed %lx\n", status);
    ok( size == 0x2000, "wrong size %Ix\n", size );
    ok( addr2 == (char *)addr1 + 0x1000, "wrong addr %p\n", addr2 );

    size = 0;
    addr2 = (char *)addr1 + 0x1001;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_DECOMMIT);
    ok(status == STATUS_FREE_VM_NOT_AT_BASE, "NtFreeVirtualMemory failed %lx\n", status);
    ok( size == 0, "wrong size %Ix\n", size );
    ok( addr2 == (char *)addr1 + 0x1001, "wrong addr %p\n", addr2 );

    size = 0;
    addr2 = (char *)addr1 + 0xffe;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_DECOMMIT);
    ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory failed %lx\n", status);
    ok( size == 0 || broken(size == 0x10000) /* <= win10 1709 */, "wrong size %Ix\n", size );
    ok( addr2 == addr1, "wrong addr %p\n", addr2 );

    size = 0;
    addr2 = (char *)addr1 + 0x1001;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
    ok(status == STATUS_FREE_VM_NOT_AT_BASE, "NtFreeVirtualMemory failed %lx\n", status);
    ok( size == 0, "wrong size %Ix\n", size );
    ok( addr2 == (char *)addr1 + 0x1001, "wrong addr %p\n", addr2 );

    size = 0;
    addr2 = (char *)addr1 + 0xfff;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr2, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory failed %lx\n", status);
    ok( size == 0x10000, "wrong size %Ix\n", size );
    ok( addr2 == addr1, "wrong addr %p\n", addr2 );

    /* Placeholder functionality */
    size = 0x10000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS);
    ok(!!status, "Unexpected status %08lx.\n", status);

    GetSystemInfo(&si);
    max_address = (ULONG_PTR)si.lpMaximumApplicationAddress;
    granularity_mask = si.dwAllocationGranularity - 1;
    limit_status = is_win64 || old_wow64 ? STATUS_INVALID_PARAMETER : STATUS_CONFLICTING_ADDRESSES;

    size = 0x1000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "NtAllocateVirtualMemory returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok((char *)addr1 + size - 1 <= (char *)si.lpMaximumApplicationAddress,
           "NtAllocateVirtualMemory returned address range %p-%p above maximum application address %p\n",
           addr1, (char *)addr1 + size - 1, si.lpMaximumApplicationAddress);

        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
        ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory returned %08lx\n", status);
    }

    size = 0x1000;
    addr1 = (void *)((max_address + si.dwAllocationGranularity) & ~granularity_mask);
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == limit_status, "NtAllocateVirtualMemory returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        size = 0;
        NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    }

    size = si.dwAllocationGranularity * 2;
    addr1 = (void *)(max_address & ~granularity_mask);
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size,
                                     MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == limit_status, "NtAllocateVirtualMemory returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        size = 0;
        NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    }
}

#define check_region_size(p, s) check_region_size_(p, s, __LINE__)
static void check_region_size_(void *p, SIZE_T s, unsigned int line)
{
    MEMORY_BASIC_INFORMATION mbi;
    NTSTATUS status;
    SIZE_T size;

    memset(&mbi, 0, sizeof(mbi));
    status = NtQueryVirtualMemory( NtCurrentProcess(), p, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok_(__FILE__,line)( !status, "Unexpected return value %08lx\n", status );
    ok_(__FILE__,line)( size == sizeof(mbi), "Unexpected return value.\n");
    ok_(__FILE__,line)( mbi.RegionSize == s, "Unexpected size %Iu, expected %Iu.\n", mbi.RegionSize, s);
}

static void test_NtAllocateVirtualMemoryEx(void)
{
    MEMORY_REGION_INFORMATION mri;
    MEMORY_BASIC_INFORMATION mbi;
    MEM_EXTENDED_PARAMETER ext[2];
    char *p, *p1, *p2, *p3;
    void *addresses[16];
    SIZE_T size, size2;
    ULONG granularity;
    NTSTATUS status;
    ULONG_PTR max_address, granularity_mask;
    ULONG_PTR count;
    NTSTATUS limit_status;
    SYSTEM_INFO si;
    void *addr1;

    if (!pNtAllocateVirtualMemoryEx)
    {
        win_skip("NtAllocateVirtualMemoryEx() is missing\n");
        return;
    }

    size = 0x1000;
    addr1 = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    /* specifying a count of >0 with NULL parameters should fail */
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, NULL, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    /* NULL process handle */
    size = 0x1000;
    addr1 = NULL;
    status = pNtAllocateVirtualMemoryEx(NULL, &addr1, &size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_HANDLE, "Unexpected status %08lx.\n", status);

    /* Placeholder functionality */
    size = 0x10000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER,
            PAGE_READWRITE, NULL, 0);
    ok(!status, "Unexpected status %08lx.\n", status);

    memset(addr1, 0xcc, size);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&addr1, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(!status, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER,
            PAGE_READONLY, NULL, 0);
    ok(!status, "Unexpected status %08lx.\n", status);

    ok(!*(unsigned int *)addr1, "Got %#x.\n", *(unsigned int *)addr1);

    status = NtQueryVirtualMemory( NtCurrentProcess(), addr1, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(mbi.AllocationProtect == PAGE_READONLY, "Unexpected protection %#lx.\n", mbi.AllocationProtect);
    ok(mbi.State == MEM_COMMIT, "Unexpected state %#lx.\n", mbi.State);
    ok(mbi.Type == MEM_PRIVATE, "Unexpected type %#lx.\n", mbi.Type);
    ok(mbi.RegionSize == 0x10000, "Unexpected size.\n");

    size = 0x10000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&addr1, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(!status, "Unexpected status %08lx.\n", status);

    status = NtQueryVirtualMemory( NtCurrentProcess(), addr1, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(mbi.AllocationProtect == PAGE_NOACCESS, "Unexpected protection %#lx.\n", mbi.AllocationProtect);
    ok(mbi.State == MEM_RESERVE, "Unexpected state %#lx.\n", mbi.State);
    ok(mbi.Type == MEM_PRIVATE, "Unexpected type %#lx.\n", mbi.Type);
    ok(mbi.RegionSize == 0x10000, "Unexpected size.\n");

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size = 0x1000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_REPLACE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_COMMIT, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_COMMIT | MEM_REPLACE_PLACEHOLDER,
            PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size,
            MEM_WRITE_WATCH | MEM_RESERVE | MEM_REPLACE_PLACEHOLDER,
            PAGE_READONLY, NULL, 0);
    ok(!status || broken(status == STATUS_INVALID_PARAMETER) /* Win10 1809, the version where
            NtAllocateVirtualMemoryEx is introduced */, "Unexpected status %08lx.\n", status);

    if (!status)
    {
        size = 0x10000;
        status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_COMMIT, PAGE_READWRITE, NULL, 0);
        ok(!status, "Unexpected status %08lx.\n", status);

        status = NtQueryVirtualMemory( NtCurrentProcess(), addr1, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
        ok(!status, "Unexpected status %08lx.\n", status);
        ok(mbi.AllocationProtect == PAGE_READONLY, "Unexpected protection %#lx.\n", mbi.AllocationProtect);
        ok(mbi.State == MEM_COMMIT, "Unexpected state %#lx.\n", mbi.State);
        ok(mbi.Type == MEM_PRIVATE, "Unexpected type %#lx.\n", mbi.Type);
        ok(mbi.RegionSize == 0x10000, "Unexpected size.\n");

        size = 0x10000;
        count = ARRAY_SIZE(addresses);
        status = NtGetWriteWatch( NtCurrentProcess(), WRITE_WATCH_FLAG_RESET, addr1, size,
                                  addresses, &count, &granularity );
        ok(!status, "Unexpected status %08lx.\n", status);
        ok(!count, "Unexpected count %u.\n", (unsigned int)count);
        *((char *)addr1 + 0x1000) = 1;
        count = ARRAY_SIZE(addresses);
        status = NtGetWriteWatch( NtCurrentProcess(), WRITE_WATCH_FLAG_RESET, addr1, size,
                                  addresses, &count, &granularity );
        ok(!status, "Unexpected status %08lx.\n", status);
        ok(count == 1, "Unexpected count %u.\n", (unsigned int)count);
        ok(addresses[0] == (char *)addr1 + 0x1000, "Unexpected address %p.\n", addresses[0]);

        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
        ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    }

    /* Placeholder region splitting. */
    addr1 = NULL;
    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    p = addr1;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);
    ok(size == 0x10000, "Unexpected size %#Ix.\n", size);
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size == 0x10000, "Unexpected size %#Ix.\n", size);
    ok(p == addr1, "Unexpected addr %p, expected %p.\n", p, addr1);


    /* Split in three regions. */
    addr1 = NULL;
    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&addr1, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    p = addr1;
    p1 = p + size / 2;
    p2 = p1 + size / 4;
    size2 = size / 4;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == p + size / 2, "Unexpected addr %p, expected %p.\n", p, p + size / 2);

    check_region_size(p, size / 2);
    check_region_size(p1, size / 4);
    check_region_size(p2, size - size / 2 - size / 4);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p == addr1, "Unexpected addr %p, expected %p.\n", p, addr1);
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == p + size / 2, "Unexpected addr %p, expected %p.\n", p1, p + size / 2);
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p2, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p2 == p1 + size / 4, "Unexpected addr %p, expected %p.\n", p2, p1 + size / 4);

    /* Split in two regions, specifying lower part. */
    addr1 = NULL;
    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    size2 = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&addr1, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_INVALID_PARAMETER_3, "Unexpected status %08lx.\n", status);
    ok(!size2, "Unexpected size %#Ix.\n", size2);

    p1 = addr1;
    p2 = p1 + size / 4;
    p3 = p2 + size / 4;
    size2 = size / 4;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(p1 == addr1, "Unexpected address.\n");
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == addr1, "Unexpected addr %p, expected %p.\n", p1, addr1);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p2, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    check_region_size(p1, p2 - p1);
    check_region_size(p2, p3 - p2);
    check_region_size(p3, size - (p3 - p1));

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size, MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_INVALID_PARAMETER_4, "Unexpected status %08lx.\n", status);

    size2 = size + 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size2 = size - 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    p1 = (char *)addr1 + 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);
    p1 = addr1;

    size2 = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_INVALID_PARAMETER_3, "Unexpected status %08lx.\n", status);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size, MEM_RELEASE);
    ok(status == STATUS_UNABLE_TO_FREE_VM, "Unexpected status %08lx.\n", status);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size == 0x10000, "Unexpected size %#Ix.\n", size);
    ok(p1 == addr1, "Unexpected addr %p, expected %p.\n", p1, addr1);
    check_region_size(p1, size);

    size2 = size / 4;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == addr1, "Unexpected addr %p, expected %p.\n", p1, addr1);
    check_region_size(p1, size / 4);
    check_region_size(p2, size - size / 4);

    size2 = size - size / 4;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), (void **)&p2, &size2, MEM_RESERVE | MEM_REPLACE_PLACEHOLDER,
            PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size2 = size - size / 4;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p2, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0xc000, "Unexpected size %#Ix.\n", size2);
    ok(p2 == p1 + size / 4, "Unexpected addr %p, expected %p.\n", p2, p1 + size / 4);

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size, MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);

    size2 = size / 4;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x4000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == addr1, "Unexpected addr %p, expected %p.\n", p1, addr1);

    size2 = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p3, &size2, MEM_RELEASE);
    ok(status == STATUS_MEMORY_NOT_ALLOCATED, "Unexpected status %08lx.\n", status);

    /* Split in two regions, specifying second half. */
    addr1 = NULL;
    size = 0x10000;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,
            PAGE_NOACCESS, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size == 0x10000, "Unexpected size %#Ix.\n", size);

    p1 = addr1;
    p2 = p1 + size / 2;

    size2 = size / 2;
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p2, &size2, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x8000, "Unexpected size %#Ix.\n", size2);
    ok(p2 == p1 + size / 2, "Unexpected addr %p, expected %p.\n", p2, p1 + size / 2);
    check_region_size(p1, size / 2);
    check_region_size(p2, size / 2);

    status = NtQueryVirtualMemory( NtCurrentProcess(), p1, MemoryBasicInformation, &mbi, sizeof(mbi), NULL );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status );
    ok( mbi.AllocationBase == p1, "got %p.\n", mbi.AllocationBase );
    ok( mbi.Type == MEM_PRIVATE, "got %#lx.\n", mbi.Type );
    ok( mbi.State == MEM_RESERVE, "got %#lx.\n", mbi.State );
    ok( mbi.RegionSize == size / 2, "Unexpected size %Iu, expected %Iu.\n", mbi.RegionSize, size / 2 );
    ok( mbi.AllocationProtect == PAGE_NOACCESS, "got %#lx.\n", mbi.AllocationProtect );
    status = NtQueryVirtualMemory( NtCurrentProcess(), p1, MemoryRegionInformation, &mri, sizeof(mri), NULL );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status );
    ok( mri.AllocationBase == p1, "got %p.\n", mri.AllocationBase );
    ok( mri.RegionSize == size / 2, "Unexpected size %Iu, expected %Iu.\n", mri.RegionSize, size / 2 );
    ok( !mri.CommitSize, "Unexpected size %Iu.\n", mri.CommitSize );
    ok( mri.AllocationProtect == PAGE_NOACCESS, "got %#lx.\n", mri.AllocationProtect );

    status = NtQueryVirtualMemory( NtCurrentProcess(), p2, MemoryBasicInformation, &mbi, sizeof(mbi), NULL );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status );
    ok( mbi.AllocationBase == p2, "got %p.\n", mbi.AllocationBase );
    ok( mbi.Type == MEM_PRIVATE, "got %#lx.\n", mbi.Type );
    ok( mbi.State == MEM_RESERVE, "got %#lx.\n", mbi.State );
    ok( mbi.RegionSize == size / 2, "Unexpected size %Iu, expected %Iu.\n", mbi.RegionSize, size / 2 );
    ok( mbi.AllocationProtect == PAGE_NOACCESS, "got %#lx.\n", mbi.AllocationProtect );
    status = NtQueryVirtualMemory( NtCurrentProcess(), p2, MemoryRegionInformation, &mri, sizeof(mri), NULL );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status );
    ok( mri.AllocationBase == p2, "got %p.\n", mri.AllocationBase );
    ok( mri.RegionSize == size / 2, "Unexpected size %Iu, expected %Iu.\n", mri.RegionSize, size / 2 );
    ok( !mri.CommitSize, "Unexpected size %Iu.\n", mri.CommitSize );
    ok( mri.AllocationProtect == PAGE_NOACCESS, "got %#lx.\n", mri.AllocationProtect );

    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p1, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x8000, "Unexpected size %#Ix.\n", size2);
    ok(p1 == addr1, "Unexpected addr %p, expected %p.\n", p1, addr1);
    status = NtFreeVirtualMemory(NtCurrentProcess(), (void **)&p2, &size2, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(size2 == 0x8000, "Unexpected size %#Ix.\n", size2);
    ok(p2 == p1 + size / 2, "Unexpected addr %p, expected %p.\n", p2, p1 + size / 2);

    memset( ext, 0, sizeof(ext) );
    ext[0].Type = MemExtendedParameterAttributeFlags;
    ext[0].ULong = 0;
    ext[1].Type = MemExtendedParameterAttributeFlags;
    ext[1].ULong = 0;
    size = 0x10000;
    addr1 = NULL;
    status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
                                         PAGE_EXECUTE_READWRITE, ext, 1 );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    NtFreeVirtualMemory( NtCurrentProcess(), &addr1, &size, MEM_DECOMMIT );
    status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
                                         PAGE_EXECUTE_READWRITE, ext, 2 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    GetSystemInfo(&si);
    max_address = (ULONG_PTR)si.lpMaximumApplicationAddress;
    granularity_mask = si.dwAllocationGranularity - 1;
    limit_status = is_win64 || old_wow64 ? STATUS_INVALID_PARAMETER : STATUS_CONFLICTING_ADDRESSES;

    size = 0x1000;
    addr1 = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size,
                                        MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                        PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_SUCCESS, "NtAllocateVirtualMemoryEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok((char *)addr1 + size - 1 <= (char *)si.lpMaximumApplicationAddress,
           "NtAllocateVirtualMemoryEx returned address range %p-%p above maximum application address %p\n",
           addr1, (char *)addr1 + size - 1, si.lpMaximumApplicationAddress);

        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
        ok(status == STATUS_SUCCESS, "NtFreeVirtualMemory returned %08lx\n", status);
    }

    size = 0x1000;
    addr1 = (void *)((max_address + si.dwAllocationGranularity) & ~granularity_mask);
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size,
                                        MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                        PAGE_READWRITE, NULL, 0);
    ok(status == limit_status, "NtAllocateVirtualMemoryEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        size = 0;
        NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    }

    size = si.dwAllocationGranularity * 2;
    addr1 = (void *)(max_address & ~granularity_mask);
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr1, &size,
                                        MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN,
                                        PAGE_READWRITE, NULL, 0);
    ok(status == limit_status, "NtAllocateVirtualMemoryEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        size = 0;
        NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    }

    memset( ext, 0, sizeof(ext) );
    ext[0].Type = MemExtendedParameterAttributeFlags;
    ext[0].ULong = MEM_EXTENDED_PARAMETER_EC_CODE;
    size = 0x10000;
    addr1 = NULL;
    status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
                                         PAGE_EXECUTE_READWRITE, ext, 1 );
#ifdef __x86_64__
    if (pRtlGetNativeSystemInformation)
    {
        SYSTEM_CPU_INFORMATION cpu_info;

        pRtlGetNativeSystemInformation( SystemCpuInformation, &cpu_info, sizeof(cpu_info), NULL );
        if (cpu_info.ProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64)
        {
            ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
            if (pRtlIsEcCode) ok( pRtlIsEcCode( addr1 ), "not EC code %p\n", addr1 );
            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr1, &size, MEM_RELEASE );

            size = 0x10000;
            addr1 = NULL;
            status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_RESERVE,
                                                 PAGE_EXECUTE_READWRITE, NULL, 0 );
            ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
            if (pRtlIsEcCode) ok( !pRtlIsEcCode( addr1 ), "EC code %p\n", addr1 );
            size = 0x1000;
            status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_COMMIT,
                                                 PAGE_EXECUTE_READWRITE, ext, 1 );
            ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
            if (pRtlIsEcCode)
            {
                ok( pRtlIsEcCode( addr1 ), "not EC code %p\n", addr1 );
                ok( !pRtlIsEcCode( (char *)addr1 + 0x1000 ), "EC code %p\n", (char *)addr1 + 0x1000 );
            }
            size = 0x2000;
            status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_COMMIT,
                                                 PAGE_EXECUTE_READWRITE, NULL, 0 );
            ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
            if (pRtlIsEcCode)
            {
                ok( pRtlIsEcCode( addr1 ), "not EC code %p\n", addr1 );
                ok( !pRtlIsEcCode( (char *)addr1 + 0x1000 ), "EC code %p\n", (char *)addr1 + 0x1000 );
            }

            NtFreeVirtualMemory( NtCurrentProcess(), &addr1, &size, MEM_DECOMMIT );
            if (pRtlIsEcCode) ok( pRtlIsEcCode( addr1 ), "not EC code %p\n", addr1 );

            size = 0x2000;
            ext[0].ULong = 0;
            status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr1, &size, MEM_COMMIT,
                                                 PAGE_EXECUTE_READWRITE, ext, 1 );
            ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
            if (pRtlIsEcCode)
            {
                ok( pRtlIsEcCode( addr1 ), "not EC code %p\n", addr1 );
                ok( !pRtlIsEcCode( (char *)addr1 + 0x1000 ), "EC code %p\n", (char *)addr1 + 0x1000 );
            }

            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr1, &size, MEM_RELEASE );
            return;
        }
    }
#endif
    ok(status == STATUS_INVALID_PARAMETER || status == STATUS_NOT_SUPPORTED,
       "Unexpected status %08lx.\n", status);
}

static void test_NtAllocateVirtualMemoryEx_address_requirements(void)
{
    MEM_EXTENDED_PARAMETER ext[2];
    MEM_ADDRESS_REQUIREMENTS a;
    NTSTATUS status;
    SYSTEM_INFO si;
    SIZE_T size;
    void *addr;

    if (!pNtAllocateVirtualMemoryEx)
    {
        win_skip("NtAllocateVirtualMemoryEx() is missing\n");
        return;
    }

    GetSystemInfo(&si);

    memset(&ext, 0, sizeof(ext));
    ext[0].Type = 0;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    memset(&ext, 0, sizeof(ext));
    ext[0].Type = MemExtendedParameterMax;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    memset(&a, 0, sizeof(a));
    ext[0].Type = MemExtendedParameterAddressRequirements;
    ext[0].Pointer = &a;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    ext[1] = ext[0];
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 2);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = NULL;
    a.Alignment = 0;

    a.HighestEndingAddress = (void *)(0x20001000 + 1);
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20001000 - 2);
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20000800 - 1);
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (char *)si.lpMaximumApplicationAddress + 0x1000;
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (char *)si.lpMaximumApplicationAddress;
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    size = 0x40000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(!((ULONG_PTR)addr & 0xffff), "Unexpected addr %p.\n", addr);
    ok((ULONG_PTR)addr + size <= 0x20001000, "Unexpected addr %p.\n", addr);

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);


    size = 0x40000;
    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 24, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
            "Unexpected status %08lx.\n", status);

    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 0xffffffff, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE);
    if (is_win64 || is_wow64)
        ok(!status || status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);
    else
        ok(status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
                "Unexpected status %08lx.\n", status);

    if (!status)
    {
        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
        ok(!status, "Unexpected status %08lx.\n", status);
    }

    a.HighestEndingAddress = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status || status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx.\n", status);
    if (!status)
    {
        size = 0;
        status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
        ok(!status, "Unexpected status %08lx.\n", status);
    }


    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    a.Alignment = 0x10000;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(!((ULONG_PTR)addr & 0xffff), "Unexpected addr %p.\n", addr);
    ok((ULONG_PTR)addr + size < 0x20001000, "Unexpected addr %p.\n", addr);
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    a.Alignment = 0x20000000;
    size = 0x2000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_NO_MEMORY, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = NULL;
    a.Alignment = 0x8000;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.Alignment = 0x30000;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.Alignment = 0x40000;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(!((ULONG_PTR)addr & 0x3ffff), "Unexpected addr %p.\n", addr);
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_COMMIT,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)0x20001000;
    a.Alignment = 0;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)(0x20001000 - 1);
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)(0x20001000 + 1);
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)0x30000000;
    a.HighestEndingAddress = (void *)0x20000000;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)0x20000000;
    a.HighestEndingAddress = 0;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(addr >= (void *)0x20000000, "Unexpected addr %p.\n", addr);
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (void *)0x20000000;
    a.HighestEndingAddress = (void *)0x2fffffff;
    size = 0x1000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(addr >= (void *)0x20000000 && addr < (void *)0x30000000, "Unexpected addr %p.\n", addr);
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(!status, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = (char *)si.lpMaximumApplicationAddress + 1;
    a.HighestEndingAddress = 0;
    size = 0x10000;
    addr = NULL;
    status = pNtAllocateVirtualMemoryEx(NtCurrentProcess(), &addr, &size, MEM_RESERVE,
                                        PAGE_EXECUTE_READWRITE, ext, 1);
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);
}

struct test_stack_size_thread_args
{
    DWORD expect_committed;
    DWORD expect_reserved;
};

static void DECLSPEC_NOINLINE force_stack_grow(void)
{
    volatile int buffer[0x2000];
    int i;

    for (i = 0; i < ARRAY_SIZE(buffer); i++) buffer[i] = 0xdeadbeef;
    (void)buffer[0];
}

static void DECLSPEC_NOINLINE force_stack_grow_small(void)
{
    volatile int buffer[0x400];
    int i;

    for (i = 0; i < ARRAY_SIZE(buffer); i++) buffer[i] = 0xdeadbeef;
    (void)buffer[0];
}

static DWORD WINAPI test_stack_size_thread(void *ptr)
{
    struct test_stack_size_thread_args *args = ptr;
    MEMORY_BASIC_INFORMATION mbi;
    NTSTATUS status;
    SIZE_T size, guard_size;
    DWORD committed, reserved;
    void *addr;

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    reserved = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->DeallocationStack;
    ok( committed == args->expect_committed || broken(committed == 0x1000), "unexpected stack committed size %lx, expected %lx\n", committed, args->expect_committed );
    ok( reserved == args->expect_reserved, "unexpected stack reserved size %lx, expected %lx\n", reserved, args->expect_reserved );

    addr = (char *)NtCurrentTeb()->DeallocationStack;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.AllocationBase == NtCurrentTeb()->DeallocationStack, "unexpected AllocationBase %p, expected %p\n", mbi.AllocationBase, NtCurrentTeb()->DeallocationStack );
    ok( mbi.AllocationProtect == PAGE_READWRITE, "unexpected AllocationProtect %#lx, expected %#x\n", mbi.AllocationProtect, PAGE_READWRITE );
    ok( mbi.BaseAddress == addr, "unexpected BaseAddress %p, expected %p\n", mbi.BaseAddress, addr );
    ok( mbi.State == MEM_RESERVE, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_RESERVE );
    ok( mbi.Protect == 0, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, 0 );
    ok( mbi.Type == MEM_PRIVATE, "unexpected Type %#lx, expected %#x\n", mbi.Type, MEM_PRIVATE );


    force_stack_grow();

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    reserved = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->DeallocationStack;
    ok( committed == 0x9000, "unexpected stack committed size %lx, expected 9000\n", committed );
    ok( reserved == args->expect_reserved, "unexpected stack reserved size %lx, expected %lx\n", reserved, args->expect_reserved );


    /* reserved area shrinks whenever stack grows */

    addr = (char *)NtCurrentTeb()->DeallocationStack;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.AllocationBase == NtCurrentTeb()->DeallocationStack, "unexpected AllocationBase %p, expected %p\n", mbi.AllocationBase, NtCurrentTeb()->DeallocationStack );
    ok( mbi.AllocationProtect == PAGE_READWRITE, "unexpected AllocationProtect %#lx, expected %#x\n", mbi.AllocationProtect, PAGE_READWRITE );
    ok( mbi.BaseAddress == addr, "unexpected BaseAddress %p, expected %p\n", mbi.BaseAddress, addr );
    ok( mbi.State == MEM_RESERVE, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_RESERVE );
    ok( mbi.Protect == 0, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, 0 );
    ok( mbi.Type == MEM_PRIVATE, "unexpected Type %#lx, expected %#x\n", mbi.Type, MEM_PRIVATE );

    guard_size = reserved - committed - mbi.RegionSize;
    ok( guard_size == 0x1000 || guard_size == 0x2000 || guard_size == 0x3000, "unexpected guard_size %I64x, expected 1000, 2000 or 3000\n", (UINT64)guard_size );

    /* the commit area is initially preceded by guard pages */

    addr = (char *)NtCurrentTeb()->DeallocationStack + mbi.RegionSize;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.AllocationBase == NtCurrentTeb()->DeallocationStack, "unexpected AllocationBase %p, expected %p\n", mbi.AllocationBase, NtCurrentTeb()->DeallocationStack );
    ok( mbi.AllocationProtect == PAGE_READWRITE, "unexpected AllocationProtect %#lx, expected %#x\n", mbi.AllocationProtect, PAGE_READWRITE );
    ok( mbi.BaseAddress == addr, "unexpected BaseAddress %p, expected %p\n", mbi.BaseAddress, addr );
    ok( mbi.RegionSize == guard_size, "unexpected RegionSize %I64x, expected 3000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == (PAGE_READWRITE|PAGE_GUARD), "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE|PAGE_GUARD );
    ok( mbi.Type == MEM_PRIVATE, "unexpected Type %#lx, expected %#x\n", mbi.Type, MEM_PRIVATE );

    addr = (char *)NtCurrentTeb()->Tib.StackLimit;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.AllocationBase == NtCurrentTeb()->DeallocationStack, "unexpected AllocationBase %p, expected %p\n", mbi.AllocationBase, NtCurrentTeb()->DeallocationStack );
    ok( mbi.AllocationProtect == PAGE_READWRITE, "unexpected AllocationProtect %#lx, expected %#x\n", mbi.AllocationProtect, PAGE_READWRITE );
    ok( mbi.BaseAddress == addr, "unexpected BaseAddress %p, expected %p\n", mbi.BaseAddress, addr );
    ok( mbi.RegionSize == committed, "unexpected RegionSize %I64x, expected %I64x\n", (UINT64)mbi.RegionSize, (UINT64)committed );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );
    ok( mbi.Type == MEM_PRIVATE, "unexpected Type %#lx, expected %#x\n", mbi.Type, MEM_PRIVATE );

    return 0;
}

static DWORD WINAPI test_stack_growth_thread(void *ptr)
{
    MEMORY_BASIC_INFORMATION mbi;
    NTSTATUS status;
    SIZE_T size, guard_size;
    DWORD committed;
    void *addr;
    DWORD prot;
    void *tmp;

    test_stack_size_thread( ptr );
    if (!is_win64) return 0;

    addr = (char *)NtCurrentTeb()->DeallocationStack;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );

    guard_size = (char *)NtCurrentTeb()->Tib.StackLimit - (char *)NtCurrentTeb()->DeallocationStack - mbi.RegionSize;
    ok( guard_size == 0x1000 || guard_size == 0x2000 || guard_size == 0x3000, "unexpected guard_size %I64x, expected 1000, 2000 or 3000\n", (UINT64)guard_size );

    /* setting a guard page shrinks stack automatically */

    addr = (char *)NtCurrentTeb()->Tib.StackLimit + 0x2000;
    size = 0x1000;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD );
    ok( !status, "NtAllocateVirtualMemory returned %08lx\n", status );

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x6000, "unexpected stack committed size %lx, expected 6000\n", committed );

    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)addr - 0x2000, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x2000, "unexpected RegionSize %I64x, expected 2000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );

    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x1000, "unexpected RegionSize %I64x, expected 1000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == (PAGE_READWRITE|PAGE_GUARD), "unexpected Protect %#lx, expected %#x\n", mbi.Protect, (PAGE_READWRITE|PAGE_GUARD) );

    addr = (char *)NtCurrentTeb()->Tib.StackLimit;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x6000, "unexpected RegionSize %I64x, expected 6000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );


    /* guard pages are restored as the stack grows back */

    addr = (char *)NtCurrentTeb()->Tib.StackLimit + 0x4000;
    tmp = (char *)addr - guard_size - 0x1000;
    size = 0x1000;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD );
    ok( !status, "NtAllocateVirtualMemory returned %08lx\n", status );

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x1000, "unexpected stack committed size %lx, expected 1000\n", committed );

    status = NtQueryVirtualMemory( NtCurrentProcess(), tmp, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == guard_size + 0x1000, "unexpected RegionSize %I64x, expected %I64x\n", (UINT64)mbi.RegionSize, (UINT64)(guard_size + 0x1000) );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );

    force_stack_grow_small();

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x2000, "unexpected stack committed size %lx, expected 2000\n", committed );

    status = NtQueryVirtualMemory( NtCurrentProcess(), tmp, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x1000, "unexpected RegionSize %I64x, expected 1000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );

    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)tmp + 0x1000, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == guard_size, "unexpected RegionSize %I64x, expected %I64x\n", (UINT64)mbi.RegionSize, (UINT64)guard_size );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == (PAGE_READWRITE|PAGE_GUARD), "unexpected Protect %#lx, expected %#x\n", mbi.Protect, (PAGE_READWRITE|PAGE_GUARD) );


    /* forcing stack limit over guard pages still shrinks the stack on page fault */

    addr = (char *)tmp + guard_size + 0x1000;
    size = 0x1000;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD );
    ok( !status, "NtAllocateVirtualMemory returned %08lx\n", status );

    NtCurrentTeb()->Tib.StackLimit = (char *)tmp;

    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)tmp + 0x1000, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == guard_size + 0x1000, "unexpected RegionSize %I64x, expected %I64x\n", (UINT64)mbi.RegionSize, (UINT64)(guard_size + 0x1000) );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == (PAGE_READWRITE|PAGE_GUARD), "unexpected Protect %#lx, expected %#x\n", mbi.Protect, (PAGE_READWRITE|PAGE_GUARD) );

    force_stack_grow_small();

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x2000, "unexpected stack committed size %lx, expected 2000\n", committed );


    /* it works with NtProtectVirtualMemory as well */

    force_stack_grow();

    addr = (char *)NtCurrentTeb()->Tib.StackLimit + 0x2000;
    size = 0x1000;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE | PAGE_GUARD, &prot );
    ok( !status, "NtProtectVirtualMemory returned %08lx\n", status );
    ok( prot == PAGE_READWRITE, "unexpected prot %#lx, expected %#x\n", prot, PAGE_READWRITE );

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x6000, "unexpected stack committed size %lx, expected 6000\n", committed );

    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)addr - 0x2000, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x2000, "unexpected RegionSize %I64x, expected 2000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );

    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x1000, "unexpected RegionSize %I64x, expected 1000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == (PAGE_READWRITE|PAGE_GUARD), "unexpected Protect %#lx, expected %#x\n", mbi.Protect, (PAGE_READWRITE|PAGE_GUARD) );

    addr = (char *)NtCurrentTeb()->Tib.StackLimit;
    status = NtQueryVirtualMemory( NtCurrentProcess(), addr, MemoryBasicInformation, &mbi, sizeof(mbi), &size );
    ok( !status, "NtQueryVirtualMemory returned %08lx\n", status );
    ok( mbi.RegionSize == 0x6000, "unexpected RegionSize %I64x, expected 6000\n", (UINT64)mbi.RegionSize );
    ok( mbi.State == MEM_COMMIT, "unexpected State %#lx, expected %#x\n", mbi.State, MEM_COMMIT );
    ok( mbi.Protect == PAGE_READWRITE, "unexpected Protect %#lx, expected %#x\n", mbi.Protect, PAGE_READWRITE );


    /* clearing the guard pages doesn't change StackLimit back */

    force_stack_grow();

    addr = (char *)NtCurrentTeb()->Tib.StackLimit + 0x2000;
    size = 0x1000;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE | PAGE_GUARD, &prot );
    ok( !status, "NtProtectVirtualMemory returned %08lx\n", status );
    ok( prot == PAGE_READWRITE, "unexpected prot %#lx, expected %#x\n", prot, PAGE_READWRITE );

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x6000, "unexpected stack committed size %lx, expected 6000\n", committed );

    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &prot );
    ok( !status, "NtProtectVirtualMemory returned %08lx\n", status );
    ok( prot == (PAGE_READWRITE | PAGE_GUARD), "unexpected prot %#lx, expected %#x\n", prot, (PAGE_READWRITE | PAGE_GUARD) );

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x6000, "unexpected stack committed size %lx, expected 6000\n", committed );

    /* and as we messed with it and it now doesn't fault, it doesn't grow back either */

    force_stack_grow();

    committed = (char *)NtCurrentTeb()->Tib.StackBase - (char *)NtCurrentTeb()->Tib.StackLimit;
    ok( committed == 0x6000, "unexpected stack committed size %lx, expected 6000\n", committed );

    ExitThread(0);
}

static DWORD WINAPI test_stack_size_dummy_thread(void *ptr)
{
    return 0;
}

static void test_RtlCreateUserStack(void)
{
    IMAGE_NT_HEADERS *nt = RtlImageNtHeader( NtCurrentTeb()->Peb->ImageBaseAddress );
    struct test_stack_size_thread_args args;
    SIZE_T default_commit = nt->OptionalHeader.SizeOfStackCommit;
    SIZE_T default_reserve = nt->OptionalHeader.SizeOfStackReserve;
    MEMORY_BASIC_INFORMATION mbi;
    INITIAL_TEB stack = {0};
    unsigned int i;
    NTSTATUS ret;
    HANDLE thread;
    CLIENT_ID id;
    SIZE_T szret;

    struct
    {
        SIZE_T commit, reserve, commit_align, reserve_align, expect_commit, expect_reserve;
    }
    tests[] =
    {
        {       0,        0,      1,        1, default_commit, default_reserve},
        {  0x2000,        0,      1,        1,         0x2000, default_reserve},
        {  0x4000,        0,      1,        1,         0x4000, default_reserve},
        {       0, 0x200000,      1,        1, default_commit, 0x200000},
        {  0x4000, 0x200000,      1,        1,         0x4000, 0x200000},
        {0x100000, 0x100000,      1,        1,       0x100000, 0x100000},
        { 0xff000, 0x100000,      1,        1,        0xff000, 0x100000},
        { 0x20000,  0x20000,      1,        1,        0x20000, 0x100000},

        {       0, 0x110000,      1,        1, default_commit, 0x110000},
        {       0, 0x110000,      1,  0x40000, default_commit, 0x140000},
        {       0, 0x140000,      1,  0x40000, default_commit, 0x140000},
        { 0x11000, 0x140000,      1,  0x40000,        0x11000, 0x140000},
        { 0x11000, 0x140000, 0x4000,  0x40000,        0x14000, 0x140000},
        {       0,        0, 0x4000, 0x400000,
                (default_commit + 0x3fff) & ~0x3fff,
                (default_reserve + 0x3fffff) & ~0x3fffff},
    };

    if (!pRtlCreateUserStack)
    {
        win_skip("RtlCreateUserStack() is missing\n");
        return;
    }

    for (i = 0; i < ARRAY_SIZE(tests); ++i)
    {
        memset(&stack, 0xcc, sizeof(stack));
        ret = pRtlCreateUserStack(tests[i].commit, tests[i].reserve, 0,
                tests[i].commit_align, tests[i].reserve_align, &stack);
        ok(!ret, "%u: got status %#lx\n", i, ret);
        ok(!stack.OldStackBase, "%u: got OldStackBase %p\n", i, stack.OldStackBase);
        ok(!stack.OldStackLimit, "%u: got OldStackLimit %p\n", i, stack.OldStackLimit);
        ok(!((ULONG_PTR)stack.DeallocationStack & (page_size - 1)),
                "%u: got unaligned memory %p\n", i, stack.DeallocationStack);
        ok((ULONG_PTR)stack.StackBase - (ULONG_PTR)stack.DeallocationStack == tests[i].expect_reserve,
                "%u: got reserve %#Ix\n", i, (ULONG_PTR)stack.StackBase - (ULONG_PTR)stack.DeallocationStack);
        ok((ULONG_PTR)stack.StackBase - (ULONG_PTR)stack.StackLimit == tests[i].expect_commit,
                "%u: got commit %#Ix\n", i, (ULONG_PTR)stack.StackBase - (ULONG_PTR)stack.StackLimit);
        szret = VirtualQuery(stack.DeallocationStack, &mbi, sizeof(mbi));
        ok(szret == sizeof(mbi), "got %Iu.\n", szret);
        ok(mbi.AllocationBase == stack.DeallocationStack, "got %p, %p.\n", mbi.AllocationBase, stack.DeallocationStack);
        if (tests[i].commit + 2 * page_size <= max( tests[i].reserve, 0x100000))
        {
            ok(mbi.State == MEM_RESERVE, "%u: got %#lx.\n", i, mbi.State);
            ok(!mbi.Protect, "%u: got %#lx.\n", i, mbi.Protect);
        }
        else if (tests[i].commit + page_size <= max( tests[i].reserve, 0x100000))
        {
            ok(mbi.State == MEM_COMMIT, "%u: got %#lx.\n", i, mbi.State);
            ok(mbi.Protect == (PAGE_READWRITE | PAGE_GUARD), "%u: got %#lx.\n", i, mbi.Protect);
        }
        else
        {
            ok(mbi.State == MEM_COMMIT, "%u: got %#lx.\n", i, mbi.State);
            ok(mbi.Protect == PAGE_READWRITE, "%u: got %#lx.\n", i, mbi.Protect);
        }
        pRtlFreeUserStack(stack.DeallocationStack);
    }

    ret = pRtlCreateUserStack(0x11000, 0x110000, 0, 1, 0, &stack);
    ok(ret == STATUS_INVALID_PARAMETER, "got %#lx\n", ret);

    ret = pRtlCreateUserStack(0x11000, 0x110000, 0, 0, 1, &stack);
    ok(ret == STATUS_INVALID_PARAMETER, "got %#lx\n", ret);

    args.expect_committed = 0x4000;
    args.expect_reserved = default_reserve;
    thread = CreateThread(NULL, 0x3f00, test_stack_growth_thread, &args, 0, NULL);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);

    args.expect_committed = default_commit < 0x2000 ? 0x2000 : default_commit;
    args.expect_reserved = 0x400000;
    thread = CreateThread(NULL, 0x3ff000, test_stack_growth_thread, &args, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);

    if (is_win64)
    {
        thread = CreateThread(NULL, 0x80000000, test_stack_size_dummy_thread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        ok(thread != NULL, "CreateThread with huge stack failed\n");
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }

    args.expect_committed = default_commit < 0x2000 ? 0x2000 : default_commit;
    args.expect_reserved = 0x100000;
    for (i = 0; i < 32; i++)
    {
        ULONG mask = ~0u >> i;
        NTSTATUS expect_ret = STATUS_SUCCESS;

        if (i == 12) expect_ret = STATUS_CONFLICTING_ADDRESSES;
        else if (i >= 13) expect_ret = STATUS_INVALID_PARAMETER;
        ret = pRtlCreateUserStack( args.expect_committed, args.expect_reserved, i, 0x1000, 0x1000, &stack );
        ok( ret == expect_ret || ret == STATUS_NO_MEMORY ||
            (ret == STATUS_INVALID_PARAMETER_3 && expect_ret == STATUS_INVALID_PARAMETER) ||
            broken( i == 1 && ret == STATUS_INVALID_PARAMETER_3 ), /* win7 */
            "%u: got %lx / %lx\n", i, ret, expect_ret );
        if (!ret) pRtlFreeUserStack( stack.DeallocationStack );
        ret = pRtlCreateUserThread( GetCurrentProcess(), NULL, FALSE, i,
                                    args.expect_reserved, args.expect_committed,
                                    (void *)test_stack_size_thread, &args, &thread, &id );
        ok( ret == expect_ret || ret == STATUS_NO_MEMORY ||
            (ret == STATUS_INVALID_PARAMETER_3 && expect_ret == STATUS_INVALID_PARAMETER) ||
            broken( i == 1 && ret == STATUS_INVALID_PARAMETER_3 ), /* win7 */
            "%u: got %lx / %lx\n", i, ret, expect_ret );
        if (!ret)
        {
            WaitForSingleObject( thread, INFINITE );
            CloseHandle( thread );
        }

        if (mask <= 31) continue;
        if (!is_win64 && !is_wow64) expect_ret = STATUS_INVALID_PARAMETER_3;
        ret = pRtlCreateUserStack( args.expect_committed, args.expect_reserved, mask, 0x1000, 0x1000, &stack );
        ok( ret == expect_ret || ret == STATUS_NO_MEMORY ||
            (ret == STATUS_INVALID_PARAMETER_3 && expect_ret == STATUS_INVALID_PARAMETER),
            "%08lx: got %lx / %lx\n", mask, ret, expect_ret );
        if (!ret) pRtlFreeUserStack( stack.DeallocationStack );
        ret = pRtlCreateUserThread( GetCurrentProcess(), NULL, FALSE, mask,
                                    args.expect_reserved, args.expect_committed,
                                    (void *)test_stack_size_thread, &args, &thread, &id );
        ok( ret == expect_ret || ret == STATUS_NO_MEMORY ||
            (ret == STATUS_INVALID_PARAMETER_3 && expect_ret == STATUS_INVALID_PARAMETER),
            "%08lx: got %lx / %lx\n", mask, ret, expect_ret );
        if (!ret)
        {
            WaitForSingleObject( thread, INFINITE );
            CloseHandle( thread );
        }
    }
}

static void test_NtMapViewOfSection(void)
{
    static const char testfile[] = "testfile.xxx";
    static const char data[] = "test data for NtMapViewOfSection";
    char buffer[sizeof(data)];
    HANDLE file, mapping, process;
    void *ptr, *ptr2, *mem, *mem2;
    BOOL ret;
    DWORD status, written;
    SIZE_T size, size2, result;
    LARGE_INTEGER offset;
    ULONG_PTR max_address, granularity_mask;
    ULONG_PTR zero_bits;
    NTSTATUS limit_status;
    SYSTEM_INFO si;

    file = CreateFileA(testfile, GENERIC_READ|GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0);
    ok(file != INVALID_HANDLE_VALUE, "Failed to create test file\n");
    WriteFile(file, data, sizeof(data), &written, NULL);
    SetFilePointer(file, 4096, NULL, FILE_BEGIN);
    SetEndOfFile(file);

    /* read/write mapping */

    mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 4096, NULL);
    ok(mapping != 0, "CreateFileMapping failed\n");

    process = create_target_process("sleep");
    ok(process != NULL, "Can't start process\n");

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, NULL, &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_INVALID_HANDLE, "NtMapViewOfSection returned %08lx\n", status);

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "NtMapViewOfSection returned %08lx\n", status);
    ok(!((ULONG_PTR)ptr & 0xffff), "returned memory %p is not aligned to 64k\n", ptr);

    ret = ReadProcessMemory(process, ptr, buffer, sizeof(buffer), &result);
    ok(ret, "ReadProcessMemory failed\n");
    ok(result == sizeof(buffer), "ReadProcessMemory didn't read all data (%Ix)\n", result);
    ok(!memcmp(buffer, data, sizeof(buffer)), "Wrong data read\n");

    /* 1 zero bits should zero 63-31 upper bits */
    ptr2 = NULL;
    size = 0;
    zero_bits = 1;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, zero_bits, 0, &offset, &size, 1, MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY,
       "NtMapViewOfSection returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok(((UINT_PTR)ptr2 >> (32 - zero_bits)) == 0,
           "NtMapViewOfSection returned address: %p\n", ptr2);

        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
    }

    for (zero_bits = 2; zero_bits <= 20; zero_bits++)
    {
        ptr2 = NULL;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, zero_bits, 0, &offset, &size, 1, MEM_TOP_DOWN, PAGE_READWRITE);
        ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY,
           "NtMapViewOfSection with %d zero_bits returned %08lx\n", (int)zero_bits, status);
        if (status == STATUS_SUCCESS)
        {
            ok(((UINT_PTR)ptr2 >> (32 - zero_bits)) == 0,
               "NtMapViewOfSection with %d zero_bits returned address %p\n", (int)zero_bits, ptr2);

            status = NtUnmapViewOfSection(process, ptr2);
            ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
        }
    }

    /* 21 zero bits never succeeds */
    ptr2 = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, 21, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_NO_MEMORY || status == STATUS_INVALID_PARAMETER,
       "NtMapViewOfSection returned %08lx\n", status);

    /* 22 zero bits is invalid */
    ptr2 = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, 22, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER_4 || status == STATUS_INVALID_PARAMETER,
       "NtMapViewOfSection returned %08lx\n", status);

    /* zero bits > 31 should be considered as a leading zeroes bitmask on 64bit and WoW64 */
    ptr2 = NULL;
    size = 0;
    zero_bits = 0x1aaaaaaa;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, zero_bits, 0, &offset, &size, 1, MEM_TOP_DOWN, PAGE_READWRITE);

    if (!is_win64 && !is_wow64)
    {
        ok(status == STATUS_INVALID_PARAMETER_4, "NtMapViewOfSection returned %08lx\n", status);
    }
    else
    {
        ok(status == STATUS_SUCCESS || status == STATUS_NO_MEMORY,
           "NtMapViewOfSection returned %08lx\n", status);
        if (status == STATUS_SUCCESS)
        {
            ok(((UINT_PTR)ptr2 & ~get_zero_bits_mask(zero_bits)) == 0 &&
               ((UINT_PTR)ptr2 & ~zero_bits) != 0, /* only the leading zeroes matter */
               "NtMapViewOfSection returned address %p\n", ptr2);

            status = NtUnmapViewOfSection(process, ptr2);
            ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
        }
    }

    /* mapping at the same page conflicts */
    ptr2 = ptr;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "NtMapViewOfSection returned %08lx\n", status);

    /* offset has to be aligned */
    ptr2 = ptr;
    size = 0;
    offset.QuadPart = 1;
    status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_MAPPED_ALIGNMENT, "NtMapViewOfSection returned %08lx\n", status);

    /* ptr has to be aligned */
    ptr2 = (char *)ptr + 42;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_MAPPED_ALIGNMENT, "NtMapViewOfSection returned %08lx\n", status);

    /* still not 64k aligned */
    ptr2 = (char *)ptr + 0x1000;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_MAPPED_ALIGNMENT, "NtMapViewOfSection returned %08lx\n", status);

    /* when an address is passed, it has to satisfy the provided number of zero bits */
    ptr2 = (char *)ptr + 0x1000;
    size = 0;
    offset.QuadPart = 0;
    zero_bits = get_zero_bits(((UINT_PTR)ptr2) >> 1);
    status = NtMapViewOfSection(mapping, process, &ptr2, zero_bits, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER_4 || status == STATUS_INVALID_PARAMETER,
       "NtMapViewOfSection returned %08lx\n", status);

    ptr2 = (char *)ptr + 0x1000;
    size = 0;
    offset.QuadPart = 0;
    zero_bits = get_zero_bits((UINT_PTR)ptr2);
    status = NtMapViewOfSection(mapping, process, &ptr2, zero_bits, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_MAPPED_ALIGNMENT, "NtMapViewOfSection returned %08lx\n", status);

    if (!is_win64 && !is_wow64)
    {
        /* new memory region conflicts with previous mapping */
        ptr2 = ptr;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_CONFLICTING_ADDRESSES, "NtMapViewOfSection returned %08lx\n", status);

        ptr2 = (char *)ptr + 42;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_CONFLICTING_ADDRESSES, "NtMapViewOfSection returned %08lx\n", status);

        /* in contrary to regular NtMapViewOfSection, only 4kb align is enforced */
        ptr2 = (char *)ptr + 0x1000;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_SUCCESS, "NtMapViewOfSection returned %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x1000,
           "expected address %p, got %p\n", (char *)ptr + 0x1000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

        /* the address is rounded down if not on a page boundary */
        ptr2 = (char *)ptr + 0x1001;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_SUCCESS, "NtMapViewOfSection returned %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x1000,
           "expected address %p, got %p\n", (char *)ptr + 0x1000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

        ptr2 = (char *)ptr + 0x2000;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_SUCCESS, "NtMapViewOfSection returned %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x2000,
           "expected address %p, got %p\n", (char *)ptr + 0x2000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
    }
    else
    {
        ptr2 = (char *)ptr + 0x1000;
        size = 0;
        offset.QuadPart = 0;
        status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset,
                                    &size, 1, AT_ROUND_TO_PAGE, PAGE_READWRITE);
        ok(status == STATUS_INVALID_PARAMETER_9 || status == STATUS_INVALID_PARAMETER,
           "NtMapViewOfSection returned %08lx\n", status);
    }

    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    NtClose(mapping);

    CloseHandle(file);
    DeleteFileA(testfile);

    /* test zero_bits > 31 with a 64-bit DLL file image mapping */
    if (is_win64)
    {
        file = CreateFileA("c:\\windows\\system32\\version.dll", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0);
        ok(file != INVALID_HANDLE_VALUE, "Failed to open version.dll\n");

        mapping = CreateFileMappingA(file, NULL, PAGE_READONLY|SEC_IMAGE, 0, 0, NULL);
        ok(mapping != 0, "CreateFileMapping failed\n");

        ptr = NULL;
        size = 0;
        offset.QuadPart = 0;
        zero_bits = 0x7fffffff;
        status = NtMapViewOfSection(mapping, process, &ptr, zero_bits, 0, &offset, &size, 1, 0, PAGE_READONLY);

        ok(status == STATUS_SUCCESS || status == STATUS_IMAGE_NOT_AT_BASE, "NtMapViewOfSection returned %08lx\n", status);
        ok(!((ULONG_PTR)ptr & 0xffff), "returned memory %p is not aligned to 64k\n", ptr);
        ok(((UINT_PTR)ptr & ~get_zero_bits_mask(zero_bits)) == 0, "NtMapViewOfSection returned address %p\n", ptr);

        status = NtUnmapViewOfSection(process, ptr);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

        NtClose(mapping);
        CloseHandle(file);
    }

    /* image offset */

    GetSystemInfo(&si);

    file = CreateFileA("c:\\windows\\system32\\ntdll.dll", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0);
    ok(file != INVALID_HANDLE_VALUE, "Failed to open ntdll.dll\n");

    mapping = CreateFileMappingA(file, NULL, PAGE_READONLY|SEC_IMAGE, 0, 0, NULL);
    ok(mapping != 0, "CreateFileMapping failed\n");

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, process, &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY);
    ok(status == STATUS_IMAGE_NOT_AT_BASE, "NtMapViewOfSection returned %08lx\n", status);

    ptr2 = NULL;
    size2 = 0;
    offset.QuadPart = si.dwAllocationGranularity;
    status = NtMapViewOfSection(mapping, process, &ptr2, 0, 0, &offset, &size2, 1, 0, PAGE_READONLY);
    ok(status == STATUS_IMAGE_NOT_AT_BASE, "NtMapViewOfSection returned %08lx\n", status);

    ok(size2 == size - si.dwAllocationGranularity, "got unexpected sizes %Ix, %Ix\n", size, size2);
    size2 = size - si.dwAllocationGranularity;

    mem = malloc(size2);
    ret = ReadProcessMemory(process, (char*)ptr + si.dwAllocationGranularity, mem, size2, &result);
    ok(ret, "ReadProcessMemory failed\n");
    ok(size2 == result, "ReadProcessMemory didn't read all data (%Ix)\n", result);

    mem2 = malloc(size2);
    ret = ReadProcessMemory(process, ptr2, mem2, size2, &result);
    ok(ret, "ReadProcessMemory failed\n");
    ok(size2 == result, "ReadProcessMemory didn't read all data (%Ix)\n", result);

    ok(memcmp(mem, mem2, size2) == 0, "memory does not match\n");

    free(mem);
    free(mem2);

    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    status = NtUnmapViewOfSection(process, ptr2);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    NtClose(mapping);
    CloseHandle(file);

    GetSystemInfo(&si);
    max_address = (ULONG_PTR)si.lpMaximumApplicationAddress;
    granularity_mask = si.dwAllocationGranularity - 1;
    limit_status = is_win64 || old_wow64 ? STATUS_INVALID_PARAMETER : STATUS_CONFLICTING_ADDRESSES;

    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x40000, NULL);
    ok(mapping != 0, "CreateFileMapping failed, error %lu\n", GetLastError());
    if (!mapping)
    {
        TerminateProcess(process, 0);
        CloseHandle(process);
        return;
    }

    offset.QuadPart = 0;
    size = 0x1000;
    ptr = NULL;
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size,
                                1, MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "NtMapViewOfSection returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok((char *)ptr + size - 1 <= (char *)si.lpMaximumApplicationAddress,
           "NtMapViewOfSection returned address range %p-%p above maximum application address %p\n",
           ptr, (char *)ptr + size - 1, si.lpMaximumApplicationAddress);

        status = NtUnmapViewOfSection(NtCurrentProcess(), ptr);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
    }

    offset.QuadPart = 0;
    size = 0x1000;
    ptr = (void *)((max_address + si.dwAllocationGranularity) & ~granularity_mask);
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size,
                                1, MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == STATUS_INVALID_PARAMETER, "NtMapViewOfSection returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
        NtUnmapViewOfSection(NtCurrentProcess(), ptr);

    offset.QuadPart = 0;
    size = si.dwAllocationGranularity * 2;
    ptr = (void *)(max_address & ~granularity_mask);
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size,
                                1, MEM_TOP_DOWN, PAGE_READWRITE);
    ok(status == limit_status, "NtMapViewOfSection returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
        NtUnmapViewOfSection(NtCurrentProcess(), ptr);

    CloseHandle(mapping);

    TerminateProcess(process, 0);
    CloseHandle(process);
}

static void test_NtMapViewOfSectionEx(void)
{
    static const char testfile[] = "testfile.xxx";
    static const char data[] = "test data for NtMapViewOfSectionEx";
    char buffer[sizeof(data)];
    MEM_EXTENDED_PARAMETER ext[2];
    MEM_ADDRESS_REQUIREMENTS a;
    SYSTEM_INFO si;
    HANDLE file, mapping, process;
    DWORD status, written;
    SIZE_T size, result;
    LARGE_INTEGER offset;
    ULONG_PTR max_address, granularity_mask;
    NTSTATUS limit_status;
    void *ptr, *ptr2;
    BOOL ret;

    if (!pNtMapViewOfSectionEx)
    {
        win_skip("NtMapViewOfSectionEx() is not supported.\n");
        return;
    }

    GetSystemInfo(&si);
    max_address = (ULONG_PTR)si.lpMaximumApplicationAddress;
    granularity_mask = si.dwAllocationGranularity - 1;
    limit_status = is_win64 || old_wow64 ? STATUS_INVALID_PARAMETER : STATUS_CONFLICTING_ADDRESSES;

    file = CreateFileA(testfile, GENERIC_READ|GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0);
    ok(file != INVALID_HANDLE_VALUE, "Failed to create test file\n");
    WriteFile(file, data, sizeof(data), &written, NULL);
    SetFilePointer(file, 0x40000, NULL, FILE_BEGIN);
    SetEndOfFile(file);

    /* read/write mapping */

    mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0x40000, NULL);
    ok(mapping != 0, "CreateFileMapping failed\n");

    process = create_target_process("sleep");
    ok(process != NULL, "Can't start process\n");

    offset.QuadPart = 0;
    size = 0x1000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx(mapping, NtCurrentProcess(), &ptr, &offset, &size,
                                   MEM_TOP_DOWN, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_SUCCESS, "NtMapViewOfSectionEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
    {
        ok((char *)ptr + size - 1 <= (char *)si.lpMaximumApplicationAddress,
           "NtMapViewOfSectionEx returned address range %p-%p above maximum application address %p\n",
           ptr, (char *)ptr + size - 1, si.lpMaximumApplicationAddress);

        status = NtUnmapViewOfSection(NtCurrentProcess(), ptr);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
    }

    offset.QuadPart = 0;
    size = 0x1000;
    ptr = (void *)((max_address + si.dwAllocationGranularity) & ~granularity_mask);
    status = pNtMapViewOfSectionEx(mapping, NtCurrentProcess(), &ptr, &offset, &size,
                                   MEM_TOP_DOWN, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_PARAMETER, "NtMapViewOfSectionEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
        NtUnmapViewOfSection(NtCurrentProcess(), ptr);

    offset.QuadPart = 0;
    size = si.dwAllocationGranularity * 2;
    ptr = (void *)(max_address & ~granularity_mask);
    status = pNtMapViewOfSectionEx(mapping, NtCurrentProcess(), &ptr, &offset, &size,
                                   MEM_TOP_DOWN, PAGE_READWRITE, NULL, 0);
    ok(status == limit_status, "NtMapViewOfSectionEx returned %08lx\n", status);
    if (status == STATUS_SUCCESS)
        NtUnmapViewOfSection(NtCurrentProcess(), ptr);

    ptr = NULL;
    size = 0x1000;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx(mapping, NULL, &ptr, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_INVALID_HANDLE, "Unexpected status %08lx\n", status);

    ptr = NULL;
    size = 0x1000;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx(mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx\n", status);
    ok(!((ULONG_PTR)ptr & 0xffff), "returned memory %p is not aligned to 64k\n", ptr);

    ret = ReadProcessMemory(process, ptr, buffer, sizeof(buffer), &result);
    ok(ret, "ReadProcessMemory failed\n");
    ok(result == sizeof(buffer), "ReadProcessMemory didn't read all data (%Ix)\n", result);
    ok(!memcmp(buffer, data, sizeof(buffer)), "Wrong data read\n");

    /* mapping at the same page conflicts */
    ptr2 = ptr;
    size = 0;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx\n", status);

    /* offset has to be aligned */
    ptr2 = ptr;
    size = 0;
    offset.QuadPart = 1;
    status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_MAPPED_ALIGNMENT, "Unexpected status %08lx\n", status);

    /* ptr has to be aligned */
    ptr2 = (char *)ptr + 42;
    size = 0;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_MAPPED_ALIGNMENT, "Unexpected status %08lx\n", status);

    /* still not 64k aligned */
    ptr2 = (char *)ptr + 0x1000;
    size = 0;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, 0, PAGE_READWRITE, NULL, 0);
    ok(status == STATUS_MAPPED_ALIGNMENT, "Unexpected status %08lx\n", status);

    if (!is_win64 && !is_wow64)
    {
        /* new memory region conflicts with previous mapping */
        ptr2 = ptr;
        size = 0x1000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx\n", status);

        ptr2 = (char *)ptr + 42;
        size = 0x1000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_CONFLICTING_ADDRESSES, "Unexpected status %08lx\n", status);

        /* in contrary to regular NtMapViewOfSection, only 4kb align is enforced */
        ptr2 = (char *)ptr + 0x1000;
        size = 0x1000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_SUCCESS, "Unexpected status %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x1000,
           "expected address %p, got %p\n", (char *)ptr + 0x1000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

        /* the address is rounded down if not on a page boundary */
        ptr2 = (char *)ptr + 0x1001;
        size = 0x1000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_SUCCESS, "Unexpected status %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x1000,
           "expected address %p, got %p\n", (char *)ptr + 0x1000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

        ptr2 = (char *)ptr + 0x2000;
        size = 0x1000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_SUCCESS, "Unexpected status %08lx\n", status);
        ok((char *)ptr2 == (char *)ptr + 0x2000,
           "expected address %p, got %p\n", (char *)ptr + 0x2000, ptr2);
        status = NtUnmapViewOfSection(process, ptr2);
        ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);
    }
    else
    {
        ptr2 = (char *)ptr + 0x1000;
        size = 0;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx(mapping, process, &ptr2, &offset, &size, AT_ROUND_TO_PAGE, PAGE_READWRITE, NULL, 0);
        ok(status == STATUS_INVALID_PARAMETER, "NtMapViewOfSectionEx returned %08lx\n", status);
    }

    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    /* extended parameters */

    memset(&ext, 0, sizeof(ext));
    ext[0].Type = 0;
    size = 0x1000;
    ptr = NULL;
    offset.QuadPart = 0;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    memset(&ext, 0, sizeof(ext));
    ext[0].Type = MemExtendedParameterMax;
    size = 0x1000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    memset(&a, 0, sizeof(a));
    ext[0].Type = MemExtendedParameterAddressRequirements;
    ext[0].Pointer = &a;
    size = 0x1000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(!status, "Unexpected status %08lx.\n", status);
    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    ext[1] = ext[0];
    size = 0x1000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 2 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.LowestStartingAddress = NULL;
    a.Alignment = 0;
    a.HighestEndingAddress = (void *)(0x20001000 + 1);
    size = 0x10000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20001000 - 2);
    size = 0x10000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (void *)(0x20000800 - 1);
    size = 0x10000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (char *)si.lpMaximumApplicationAddress + 0x1000;
    size = 0x10000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = (char *)si.lpMaximumApplicationAddress;
    size = 0x10000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(!status, "Unexpected status %08lx.\n", status);
    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    size = 0x40000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(!status, "Unexpected status %08lx.\n", status);
    ok(!((ULONG_PTR)ptr & 0xffff), "Unexpected addr %p.\n", ptr);
    ok((ULONG_PTR)ptr + size <= 0x20001000, "Unexpected addr %p.\n", ptr);
    status = NtUnmapViewOfSection(process, ptr);
    ok(status == STATUS_SUCCESS, "NtUnmapViewOfSection returned %08lx\n", status);

    size = 0x40000;
    a.HighestEndingAddress = (void *)(0x20001000 - 1);
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    a.HighestEndingAddress = NULL;
    a.Alignment = 0x30000;
    size = 0x1000;
    ptr = NULL;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
    ok(status == STATUS_INVALID_PARAMETER, "Unexpected status %08lx.\n", status);

    for (a.Alignment = 1; a.Alignment; a.Alignment *= 2)
    {
        size = 0x1000;
        ptr = NULL;
        status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READWRITE, ext, 1 );
        ok(status == STATUS_INVALID_PARAMETER, "Align %Ix unexpected status %08lx.\n", a.Alignment, status);
    }

    NtClose(mapping);

    CloseHandle(file);
    DeleteFileA(testfile);

    file = CreateFileA( "c:\\windows\\system32\\version.dll", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "Failed to open version.dll\n" );
    mapping = CreateFileMappingA( file, NULL, PAGE_READONLY | SEC_IMAGE, 0, 0, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    memset(&ext, 0, sizeof(ext));
    ext[0].Type = MemExtendedParameterImageMachine;
    ext[0].ULong = 0;
    ptr = NULL;
    size = 0;
    status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READONLY, ext, 1 );
    if (status != STATUS_INVALID_PARAMETER)
    {
        ok(status == STATUS_SUCCESS || status == STATUS_IMAGE_NOT_AT_BASE, "NtMapViewOfSection returned %08lx\n", status);
        NtUnmapViewOfSection(process, ptr);

        ext[1].Type = MemExtendedParameterImageMachine;
        ext[1].ULong = 0;
        ptr = NULL;
        size = 0;
        status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READONLY, ext, 2 );
        ok(status == STATUS_INVALID_PARAMETER, "NtMapViewOfSection returned %08lx\n", status);

        ext[0].ULong = IMAGE_FILE_MACHINE_R3000;
        ext[1].ULong = IMAGE_FILE_MACHINE_R4000;
        ptr = NULL;
        size = 0;
        status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READONLY, ext, 2 );
        ok(status == STATUS_INVALID_PARAMETER, "NtMapViewOfSection returned %08lx\n", status);

        ptr = NULL;
        size = 0;
        status = pNtMapViewOfSectionEx( mapping, process, &ptr, &offset, &size, 0, PAGE_READONLY, ext, 1 );
        ok(status == STATUS_NOT_SUPPORTED, "NtMapViewOfSection returned %08lx\n", status);
    }
    else win_skip( "MemExtendedParameterImageMachine not supported\n" );

    NtClose(mapping);
    CloseHandle(file);

    TerminateProcess(process, 0);
    CloseHandle(process);
}

static void test_user_shared_data(void)
{
    struct old_xstate_configuration
    {
        ULONG64 EnabledFeatures;
        ULONG Size;
        ULONG OptimizedSave:1;
        ULONG CompactionEnabled:1;
        XSTATE_FEATURE Features[MAXIMUM_XSTATE_FEATURES];
    };

    ULONG feature_offsets[] =
    {
            0,
            160, /*offsetof(XMM_SAVE_AREA32, XmmRegisters)*/
            512  /* sizeof(XMM_SAVE_AREA32) */ + offsetof(XSTATE, YmmContext),
    };
    ULONG feature_sizes[] =
    {
            160,
            256, /*sizeof(M128A) * 16 */
            sizeof(YMMCONTEXT),
    };
    const KUSER_SHARED_DATA *user_shared_data = (void *)0x7ffe0000;
    XSTATE_CONFIGURATION xstate = user_shared_data->XState;
    ULONG64 feature_mask;
    ULONG64 supported_xstate_features = (1 << XSTATE_LEGACY_FLOATING_POINT) | (1 << XSTATE_LEGACY_SSE) | (1 << XSTATE_AVX);
    ULONG xstate_part_size = sizeof(XSTATE);
    unsigned int i;

    ok(user_shared_data->NumberOfPhysicalPages == sbi.MmNumberOfPhysicalPages,
            "Got number of physical pages %#lx, expected %#lx.\n",
            user_shared_data->NumberOfPhysicalPages, sbi.MmNumberOfPhysicalPages);

#if defined(__i386__) || defined(__x86_64__)
    ok(user_shared_data->ProcessorFeatures[PF_RDTSC_INSTRUCTION_AVAILABLE] /* Supported since Pentium CPUs. */,
            "_RDTSC not available.\n");
#endif
    ok(user_shared_data->ActiveProcessorCount == NtCurrentTeb()->Peb->NumberOfProcessors
            || broken(!user_shared_data->ActiveProcessorCount) /* before Win7 */,
            "Got unexpected ActiveProcessorCount %lu.\n", user_shared_data->ActiveProcessorCount);
    ok(user_shared_data->ActiveGroupCount == 1
            || broken(!user_shared_data->ActiveGroupCount) /* before Win7 */,
            "Got unexpected ActiveGroupCount %u.\n", user_shared_data->ActiveGroupCount);

    if (!pRtlGetEnabledExtendedFeatures)
    {
        win_skip("RtlGetEnabledExtendedFeatures is not available.\n");
        return;
    }

    feature_mask = pRtlGetEnabledExtendedFeatures(~(ULONG64)0);
    if (!feature_mask)
    {
        skip("XState features are not available.\n");
        return;
    }

    if (!xstate.EnabledFeatures)
    {
        struct old_xstate_configuration *xs_old
                = (struct old_xstate_configuration *)((char *)user_shared_data + 0x3e0);

        ok(feature_mask == xs_old->EnabledFeatures, "Got unexpected xs_old->EnabledFeatures %s.\n",
                wine_dbgstr_longlong(xs_old->EnabledFeatures));
        win_skip("Old structure layout.\n");
        return;
    }

    if (!(xstate.EnabledFeatures & (1 << XSTATE_AVX)))
    {
        trace("AVX not present\n");
        feature_offsets[2] = 0;
        feature_sizes[2] = 0;
        xstate_part_size = offsetof( XSTATE, YmmContext );
        supported_xstate_features = (1 << XSTATE_LEGACY_FLOATING_POINT) | (1 << XSTATE_LEGACY_SSE);
    }

    trace("XState EnabledFeatures %#I64x, EnabledSupervisorFeatures %#I64x, EnabledVolatileFeatures %I64x.\n",
            xstate.EnabledFeatures, xstate.EnabledSupervisorFeatures, xstate.EnabledVolatileFeatures);
    feature_mask = pRtlGetEnabledExtendedFeatures(0);
    ok(!feature_mask, "Got unexpected feature_mask %s.\n", wine_dbgstr_longlong(feature_mask));
    feature_mask = pRtlGetEnabledExtendedFeatures(~(ULONG64)0);
    ok(feature_mask == (xstate.EnabledFeatures | xstate.EnabledSupervisorFeatures), "Got unexpected feature_mask %s.\n",
            wine_dbgstr_longlong(feature_mask));
    feature_mask = pGetEnabledXStateFeatures();
    ok(feature_mask == (xstate.EnabledFeatures | xstate.EnabledSupervisorFeatures), "Got unexpected feature_mask %s.\n",
            wine_dbgstr_longlong(feature_mask));
    ok((xstate.EnabledFeatures & supported_xstate_features) == supported_xstate_features,
            "Got unexpected EnabledFeatures %s.\n", wine_dbgstr_longlong(xstate.EnabledFeatures));
    ok((xstate.EnabledVolatileFeatures & supported_xstate_features) == (xstate.EnabledFeatures & supported_xstate_features),
            "Got unexpected EnabledVolatileFeatures %s.\n", wine_dbgstr_longlong(xstate.EnabledVolatileFeatures));
    ok(xstate.Size >= 512 + xstate_part_size,
            "Got unexpected Size %lu, expected %lu.\n", xstate.Size, (ULONG)(512 + xstate_part_size));
    if (xstate.CompactionEnabled)
        ok(xstate.OptimizedSave, "Got zero OptimizedSave with compaction enabled.\n");
    ok(!xstate.AlignedFeatures, "Got unexpected AlignedFeatures %s.\n",
            wine_dbgstr_longlong(xstate.AlignedFeatures));
    ok(xstate.AllFeatureSize >= 512 + xstate_part_size
            || !xstate.AllFeatureSize /* win8 on CPUs without XSAVEC */,
            "Got unexpected AllFeatureSize %lu.\n", xstate.AllFeatureSize);

    for (i = 0; i < ARRAY_SIZE(feature_sizes); ++i)
    {
        ok(xstate.AllFeatures[i] == feature_sizes[i]
                || !xstate.AllFeatures[i] /* win8+ on CPUs without XSAVEC */,
                "Got unexpected AllFeatures[%u] %lu, expected %lu.\n", i,
                xstate.AllFeatures[i], feature_sizes[i]);
        ok(xstate.Features[i].Size == feature_sizes[i], "Got unexpected Features[%u].Size %lu, expected %lu.\n", i,
                xstate.Features[i].Size, feature_sizes[i]);
        ok(xstate.Features[i].Offset == feature_offsets[i], "Got unexpected Features[%u].Offset %lu, expected %lu.\n",
                i, xstate.Features[i].Offset, feature_offsets[i]);
    }
}

static void perform_relocations( void *module, INT_PTR delta )
{
    IMAGE_NT_HEADERS *nt;
    IMAGE_BASE_RELOCATION *rel, *end;
    const IMAGE_DATA_DIRECTORY *relocs;
    const IMAGE_SECTION_HEADER *sec;
    ULONG protect_old[96], i;

    nt = RtlImageNtHeader( module );
    relocs = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (!relocs->VirtualAddress || !relocs->Size) return;
    sec = IMAGE_FIRST_SECTION( nt );
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        void *addr = (char *)module + sec[i].VirtualAddress;
        SIZE_T size = sec[i].SizeOfRawData;
        NtProtectVirtualMemory( NtCurrentProcess(), &addr,
                                &size, PAGE_READWRITE, &protect_old[i] );
    }
    rel = (IMAGE_BASE_RELOCATION *)((char *)module + relocs->VirtualAddress);
    end = (IMAGE_BASE_RELOCATION *)((char *)rel + relocs->Size);
    while (rel && rel < end - 1 && rel->SizeOfBlock)
        rel = LdrProcessRelocationBlock( (char *)module + rel->VirtualAddress,
                                         (rel->SizeOfBlock - sizeof(*rel)) / sizeof(USHORT),
                                         (USHORT *)(rel + 1), delta );
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        void *addr = (char *)module + sec[i].VirtualAddress;
        SIZE_T size = sec[i].SizeOfRawData;
        NtProtectVirtualMemory( NtCurrentProcess(), &addr,
                                &size, protect_old[i], &protect_old[i] );
    }
}


static void test_syscalls(void)
{
    HMODULE module = GetModuleHandleW( L"ntdll.dll" );
    HANDLE handle;
    NTSTATUS status;
    NTSTATUS (WINAPI *pNtClose)(HANDLE);
    WCHAR path[MAX_PATH];
    HANDLE file, mapping;
    INT_PTR delta;
    void *ptr;

    /* initial image */
    pNtClose = (void *)GetProcAddress( module, "NtClose" );
    handle = CreateEventW( NULL, FALSE, FALSE, NULL );
    ok( handle != 0, "CreateEventWfailed %lu\n", GetLastError() );
    status = pNtClose( handle );
    ok( !status, "NtClose failed %lx\n", status );
    status = pNtClose( handle );
    ok( status == STATUS_INVALID_HANDLE, "NtClose failed %lx\n", status );

    /* syscall thunk copy */
    ptr = VirtualAlloc( NULL, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE );
    ok( ptr != NULL, "VirtualAlloc failed\n" );
    memcpy( ptr, pNtClose, 32 );
    pNtClose = ptr;
    handle = CreateEventW( NULL, FALSE, FALSE, NULL );
    ok( handle != 0, "CreateEventWfailed %lu\n", GetLastError() );
    status = pNtClose( handle );
    ok( !status, "NtClose failed %lx\n", status );
    status = pNtClose( handle );
    ok( status == STATUS_INVALID_HANDLE, "NtClose failed %lx\n", status );
    VirtualFree( ptr, 0, MEM_FREE );

    /* new mapping */
    GetModuleFileNameW( module, path, MAX_PATH );
    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "can't open %s: %lu\n", wine_dbgstr_w(path), GetLastError() );
    mapping = CreateFileMappingW( file, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0, NULL );
    ok( mapping != NULL, "CreateFileMappingW failed err %lu\n", GetLastError() );
    ptr = MapViewOfFile( mapping, FILE_MAP_READ, 0, 0, 0 );
    ok( ptr != NULL, "MapViewOfFile failed err %lu\n", GetLastError() );
    CloseHandle( mapping );
    delta = (char *)ptr - (char *)module;

    if (memcmp( ptr, module, 0x1000 ))
    {
        skip( "modules are not identical (non-PE build?)\n" );
        UnmapViewOfFile( ptr );
        CloseHandle( file );
        return;
    }
    perform_relocations( ptr, delta );
    pNtClose = (void *)GetProcAddress( module, "NtClose" );

    if (pRtlFindExportedRoutineByName)
    {
        void *func = pRtlFindExportedRoutineByName( module, "NtClose" );
        ok( func == (void *)pNtClose, "wrong ptr %p / %p\n", func, pNtClose );
        func = pRtlFindExportedRoutineByName( ptr, "NtClose" );
        ok( (char *)func - (char *)pNtClose == delta, "wrong ptr %p / %p\n", func, pNtClose );
    }
    else win_skip( "RtlFindExportedRoutineByName not supported\n" );

    if (!memcmp( pNtClose, (char *)pNtClose + delta, 32 ))
    {
        pNtClose = (void *)((char *)pNtClose + delta);
        handle = CreateEventW( NULL, FALSE, FALSE, NULL );
        ok( handle != 0, "CreateEventWfailed %lu\n", GetLastError() );
        status = pNtClose( handle );
        ok( !status, "NtClose failed %lx\n", status );
        status = pNtClose( handle );
        ok( status == STATUS_INVALID_HANDLE, "NtClose failed %lx\n", status );
    }
    else
    {
#ifdef __i386__
        NTSTATUS (WINAPI *pNtQueryInformationProcess)(HANDLE, PROCESSINFOCLASS, void *, ULONG, ULONG *);
        PROCESS_BASIC_INFORMATION pbi;
        void *exec_mem, *va_ptr;
        ULONG size;
        BOOL ret;

        exec_mem = VirtualAlloc( NULL, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE );
        ok( !!exec_mem, "got NULL.\n" );

        /* NtQueryInformationProcess is special. */
        pNtQueryInformationProcess = (void *)GetProcAddress( module, "NtQueryInformationProcess" );
        va_ptr = RtlImageRvaToVa( RtlImageNtHeader(module), module,
                                  (char *)pNtQueryInformationProcess - (char *)module, NULL );
        ok( !!va_ptr, "offset not found %p / %p\n", pNtQueryInformationProcess, module );
        ret = SetFilePointer( file, (char *)va_ptr - (char *)module, NULL, FILE_BEGIN );
        ok( ret, "got %d, err %lu.\n", ret, GetLastError() );
        ret = ReadFile( file, exec_mem, 32, NULL, NULL );
        ok( ret, "got %d, err %lu.\n", ret, GetLastError() );
        if (!memcmp( exec_mem, pNtQueryInformationProcess, 5 ))
        {
            pNtQueryInformationProcess = exec_mem;
            /* The thunk still works without relocation. */
            status = pNtQueryInformationProcess( GetCurrentProcess(), ProcessBasicInformation, &pbi, sizeof(pbi), &size );
            ok( !status, "got %#lx.\n", status );
            ok( size == sizeof(pbi), "got %lu.\n", size );
            ok( pbi.PebBaseAddress == NtCurrentTeb()->Peb, "got %p, %p.\n", pbi.PebBaseAddress, NtCurrentTeb()->Peb );
        }
        else
            ok( 0, "file on disk doesn't match syscall %x / %x\n",
                *(UINT *)pNtQueryInformationProcess, *(UINT *)exec_mem );

        VirtualFree( exec_mem, 0, MEM_RELEASE );
#elif defined __x86_64__
        ok( 0, "syscall thunk relocated\n" );
#else
        skip( "syscall thunk relocated\n" );
#endif
    }
    CloseHandle( file );
    UnmapViewOfFile( ptr );
}

static void test_invalid_syscalls(void)
{
    HMODULE module = GetModuleHandleW( L"ntdll.dll" );
    NTSTATUS (WINAPI *pNtImpersonateAnonymousToken)( HANDLE thread );
    NTSTATUS status;
    DWORD prot, i;
    LONG old_id, new_id, *id;

    /* grab a syscall that's unlikely to be used while we are testing */
    pNtImpersonateAnonymousToken = (void *)GetProcAddress( module, "NtImpersonateAnonymousToken" );
    if (!pNtImpersonateAnonymousToken)
    {
        win_skip( "NtImpersonateAnonymousToken not supported\n" );
        return;
    }
    status = pNtImpersonateAnonymousToken( 0 );
    ok( status == STATUS_INVALID_HANDLE || status == STATUS_NOT_IMPLEMENTED, "wrong status %lx\n", status );
    VirtualProtect( pNtImpersonateAnonymousToken, 32, PAGE_EXECUTE_READWRITE, &prot );
    for (i = 0; i < 4; i++)
    {
        new_id = 0x666 | (i << 12);
        winetest_push_context( "%04lx", new_id );
#ifdef __i386__
        id = (LONG *)((BYTE *)pNtImpersonateAnonymousToken + 1);
        new_id = (*id & ~0xffff) | new_id;
#elif defined __x86_64__
        id = (LONG *)pNtImpersonateAnonymousToken + 1;
        new_id = (*id & ~0xffff) | new_id;
#elif defined __aarch64__
        id = (LONG *)pNtImpersonateAnonymousToken;
        new_id = (*id & ~(0xffff << 5)) | (new_id << 5);
#elif defined __arm__
        id = (LONG *)(((ULONG_PTR)pNtImpersonateAnonymousToken & ~1) + 2);
        new_id = 0x0c00f240 | ((new_id & 0xff) << 16) | ((new_id & 0xf00) << 20) | (new_id >> 12); /* movw ip, #0xnnn */
#endif
        old_id = *id;
        *id = new_id;
        NtFlushInstructionCache( GetCurrentProcess(), pNtImpersonateAnonymousToken, 32 );
        status = pNtImpersonateAnonymousToken( 0 );
        ok( status == STATUS_INVALID_SYSTEM_SERVICE, "wrong status %lx\n", status );
        *id = old_id;
        NtFlushInstructionCache( GetCurrentProcess(), pNtImpersonateAnonymousToken, 32 );
        winetest_pop_context();
    }
    VirtualProtect( pNtImpersonateAnonymousToken, 32, prot, &prot );
}

struct syscall_export
{
    UINT        rva;
    int         id;
    const char *name;
};

static int CDECL sort_syscalls( const void *a, const void *b )
{
    const struct syscall_export *exp_a = a;
    const struct syscall_export *exp_b = b;
    int ret = exp_a->rva - exp_b->rva;
    if (!ret) ret = strcmp( exp_a->name, exp_b->name );
    return ret;
}

static int get_syscall_id( void *code )
{
#ifdef __i386__
    static const BYTE patterns[][18] =
    {
        { 0xb8, 0, 0, 0, 0, 0xba, 0, 0, 0, 0, 0xff, 0xd2 }, /* >= win10 */
        { 0xb8, 0, 0, 0, 0, 0xba, 0, 0, 0, 0, 0xff, 0x12 }, /* winxp */
        { 0xb8, 0, 0, 0, 0, 0x64, 0xff, 0x15, 0xc0, 0, 0, 0 },  /* nt */
        { 0xb8, 0, 0, 0, 0, 0x8d, 0x54, 0x24, 0x04, 0xcd, 0x2e }, /* nt */
        { 0xb8, 0, 0, 0, 0, 0xb9, 0, 0, 0, 0, 0x8d, 0x54, 0x24, 0x04, 0x64, 0xff, 0x15, 0xc0 }, /* vista */
        { 0xb8, 0, 0, 0, 0, 0x33, 0xc9, 0x8d, 0x54, 0x24, 0x04, 0x64, 0xff, 0x15, 0xc0 }, /* vista */
        { 0xb8, 0, 0, 0, 0, 0xe8, 0, 0, 0, 0, 0x8d, 0x54, 0x24, 0x04, 0x64, 0xff, 0x15, 0xc0 }, /* win8 */
        { 0xb8, 0, 0, 0, 0, 0xe8, 0x01, 0, 0, 0, 0xc3, 0x8b, 0xd4, 0x0f, 0x34, 0xc3 },  /* win8 */
        { 0xb8, 0, 0, 0, 0, 0xe8, 0x03, 0, 0, 0, 0xc2, 0, 0, 0x8b, 0xd4, 0x0f, 0x34, 0xc3 }, /* win8 */
    };
    const BYTE *instr = code;
    UINT i, j;

    for (i = 0; i < ARRAY_SIZE(patterns); i++)
    {
        for (j = 0; j < ARRAY_SIZE(patterns[0]); j++)
            if (patterns[i][j] && patterns[i][j] != instr[j]) break;
        if (j == ARRAY_SIZE(patterns[0]))
            return *(UINT *)(instr + 1);
    }
#elif defined __x86_64__
    static const BYTE patterns[][20] =
    {
        { 0x4c, 0x8b, 0xd1, 0xb8, 0, 0, 0, 0, 0xf6, 0x04, 0x25, 0x08, 0x03, 0xfe,
          0x7f, 0x01, 0x75, 0x03, 0x0f, 0x05 },  /* >= win10 */
        { 0x4c, 0x8b, 0xd1, 0xb8, 0, 0, 0, 0, 0x0f, 0x05, 0xc3 }, /* < win10 */
    };
    const BYTE *instr = code;
    UINT i, j;

    for (i = 0; i < ARRAY_SIZE(patterns); i++)
    {
        for (j = 0; j < ARRAY_SIZE(patterns[0]); j++)
            if (patterns[i][j] && patterns[i][j] != instr[j]) break;
        if (j == ARRAY_SIZE(patterns[0]))
            return ((UINT *)instr)[1];
    }
#elif defined __aarch64__
    const UINT *instr = code;

    if ((instr[0] & 0xffe0001f) == 0xd4000001 && instr[1] == 0xd65f03c0)  /* windows */
        return (instr[0] >> 5) & 0xffff;
    if ((instr[0] & 0xffe0001f) == 0xd2800008 && instr[1] == 0xaa1e03e9 &&
        instr[3] == 0xf9400210 && instr[4] == 0xd63f0200 && instr[5] == 0xd65f03c0) /* wine */
        return (instr[0] >> 5) & 0xffff;
#elif defined __arm__
    const USHORT *instr = code;

    if (instr[0] == 0xb40f && (instr[2] & 0x0f00) == 0x0c00 &&
        ((instr[3] == 0xdef8 && instr[4] == 0xb004 && instr[5] == 0x4770) ||  /* windows */
         (instr[3] == 0x4673 && instr[6] == 0xb004 && instr[7] == 0x4770)))  /* wine */
    {
        USHORT imm = ((instr[1] & 0x400) << 1) | (instr[2] & 0xff) | ((instr[2] >> 4) & 0x0700);
        if ((instr[1] & 0xfbf0) == 0xf240)  /* T3 */
        {
            return imm | (instr[1] & 0x0f) << 12;
        }
        else if ((instr[1] & 0xfbf0) == 0xf040)  /* T2 */
        {
            switch (imm >> 8)
            {
            case 0: return imm;
            case 1: return (imm & 0xff);
            case 2: return (imm & 0xff) << 8;
            case 3: return (imm & 0xff) | ((imm & 0xff) << 8);
            default: return (0x80 | (imm & 0x7f)) << (32 - (imm >> 7));
            }
        }
    }
#endif
    return -1;
}

static void test_syscall_numbers(void)
{
    struct syscall_export syscalls[4096];
    HMODULE module = GetModuleHandleA( "ntdll.dll" );
    IMAGE_EXPORT_DIRECTORY *exports;
    ULONG size;
    int pos;
    const WORD *ordinals;
    const DWORD *names, *functions;
    static const char *prefix[] = { "Nt", "Zw" };

    exports = RtlImageDirectoryEntryToData( module, TRUE, IMAGE_DIRECTORY_ENTRY_EXPORT, &size );
    names = get_rva( module, exports->AddressOfNames );
    ordinals = get_rva( module, exports->AddressOfNameOrdinals );
    functions = get_rva( module, exports->AddressOfFunctions );

    for (unsigned int test = 0; test < ARRAY_SIZE(prefix); test++)
    {
        for (int i = pos = 0; i < exports->NumberOfNames; i++)
        {
            char *name = get_rva( module, names[i] );
            if (strncmp( name, prefix[test], strlen(prefix[test]) )) continue;
            if (!strcmp( name, "NtGetTickCount" ) ||
                !strcmp( name, "NtCurrentTeb" ) ||
                !strncmp( name, "NtdllDialogWndProc", 18 ) ||
                !strncmp( name, "NtdllDefWindowProc", 18 ) ||
                !strncmp( name + 2, "Wow64Csr", 8 ) ||
                !strcmp( name + 2, "Wow64CallFunction64" ) ||
                !strcmp( name + 2, "Wow64DebuggerCall" ) ||
                !strncmp( name + 2, "Wow64GetCurrentProcessorNumber", 30 ))
                continue;  /* these are special */
            syscalls[pos].rva  = functions[ordinals[i]];
#ifdef __arm__
            syscalls[pos].rva &= ~1; /* thumb */
#endif
            syscalls[pos].id   = get_syscall_id( get_rva( module, syscalls[pos].rva ));
            syscalls[pos].name = name;
            pos++;
        }
        ok( pos, "no syscalls found\n" );
        qsort( syscalls, pos, sizeof(*syscalls), sort_syscalls );
        for (int i = 0, expect = 0; i < pos; i++, expect++)
        {
            if (syscalls[i].id == -1)
            {
                /* these may not be real syscalls */
                ok( !strcmp( syscalls[i].name + strlen(prefix[test]), "QuerySystemTime" ) ||
                    !strcmp( syscalls[i].name + strlen(prefix[test]), "QueryInformationProcess" ),
                    "not a syscall %04x %s\n", i, syscalls[i].name );
            }
            else if (LOWORD(syscalls[i].id) > expect)
            {
                ok( 0, "missing syscall %04x\n", expect );
                i--;
            }
            else
            {
                ok( LOWORD(syscalls[i].id) == expect, "wrong id %04x / %04x for %s\n",
                    syscalls[i].id, expect, syscalls[i].name );
            }
        }
    }
}

static void test_syscall_abi(void)
{
    LCID user_lcid, system_lcid, prev_user_lcid = 0, lcid;
    NTSTATUS (WINAPI *pNtQueryDefaultLocale)( ULONG user, LCID *lcid );

    /* test that BOOLEAN values are correctly extended */

    pNtQueryDefaultLocale = (void *)GetProcAddress( GetModuleHandleA("ntdll.dll"), "NtQueryDefaultLocale" );
    pNtQueryDefaultLocale( 0, &system_lcid );
    pNtQueryDefaultLocale( 1, &user_lcid );
    if (system_lcid == user_lcid)
    {
        prev_user_lcid = user_lcid;
        user_lcid += 0x400;
        NtSetDefaultLocale( TRUE, user_lcid );
    }
    pNtQueryDefaultLocale( 0, &lcid );
    ok( lcid == system_lcid, "got %04lx / %04lx\n", lcid, system_lcid );
    for (ULONG i = 1; i < 0x10000; i <<= 1)
    {
        LCID expect = LOBYTE(i) ? user_lcid : system_lcid;
        pNtQueryDefaultLocale( i, &lcid );
        ok( lcid == expect, "%lx: got %04lx / %04lx\n", i, lcid, expect );
    }
    if (prev_user_lcid) NtSetDefaultLocale( TRUE, prev_user_lcid );
}

static void test_NtFreeVirtualMemory(void)
{
    void *addr1, *addr;
    NTSTATUS status;
    SIZE_T size;

    size = 0x10000;
    addr1 = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr1, 0, &size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    size = 0;
    status = NtFreeVirtualMemory(NULL, &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_INVALID_HANDLE, "Unexpected status %08lx.\n", status);

    addr = (char *)addr1 + 0x1000;
    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_FREE_VM_NOT_AT_BASE, "Unexpected status %08lx.\n", status);

    size = 0x11000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_UNABLE_TO_FREE_VM, "Unexpected status %08lx.\n", status);

    addr = (char *)addr1 + 0x1001;
    size = 0xffff;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_UNABLE_TO_FREE_VM, "Unexpected status %08lx.\n", status);
    ok(size == 0xffff, "Unexpected size %p.\n", (void *)size);
    ok(addr == (char *)addr1 + 0x1001, "Got addr %p, addr1 %p.\n", addr, addr1);

    size = 0xfff;
    addr = (char *)addr1 + 0x1001;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    *(volatile char *)addr1 = 1;
    *((volatile char *)addr1 + 0x2000) = 1;
    ok(size == 0x1000, "Unexpected size %p.\n", (void *)size);
    ok(addr == (char *)addr1 + 0x1000, "Got addr %p, addr1 %p.\n", addr, addr1);

    size = 0xfff;
    addr = (char *)addr1 + 1;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    *((volatile char *)addr1 + 0x2000) = 1;
    ok(size == 0x1000, "Unexpected size %p.\n", (void *)size);
    ok(addr == addr1, "Got addr %p, addr1 %p.\n", addr, addr1);

    size = 0x1000;
    addr = addr1;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 0, &size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(addr == addr1, "Unexpected addr %p, addr1 %p.\n", addr, addr1);
    ok(size == 0x1000, "Unexpected size %p.\n", (void *)size);

    size = 0x10000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_DECOMMIT);
    ok(status == STATUS_UNABLE_TO_FREE_VM, "Unexpected status %08lx.\n", status);

    size = 0x10000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_UNABLE_TO_FREE_VM, "Unexpected status %08lx.\n", status);

    size = 0;
    addr = (char *)addr1 + 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_MEMORY_NOT_ALLOCATED, "Unexpected status %08lx.\n", status);

    size = 0x1000;
    addr = (char *)addr1 + 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_DECOMMIT);
    ok(status == STATUS_MEMORY_NOT_ALLOCATED, "Unexpected status %08lx.\n", status);

    size = 0;
    addr = (char *)addr1 + 0x2000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    size = 0x1000;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr1, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
}

static void test_NtProtectVirtualMemory(void)
{
    void *addr, *addr2;
    NTSTATUS status;
    SIZE_T size;
    DWORD old_prot;

    size = page_size * 16;
    addr = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 0, &size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    old_prot = 0;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READONLY, &old_prot);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_READWRITE, "Unexpected old_prot %lx.\n", old_prot);

    status = NtProtectVirtualMemory(NULL, &addr, &size, PAGE_READONLY, &old_prot);
    ok(status == STATUS_INVALID_HANDLE, "Unexpected status %08lx.\n", status);

    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READONLY, NULL);
    ok(status == STATUS_ACCESS_VIOLATION, "Unexpected status %08lx.\n", status);

    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, 0, &old_prot);
    ok(status == STATUS_INVALID_PAGE_PROTECTION, "Unexpected status %08lx.\n", status);

    size = page_size * 8;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_READONLY, "Unexpected old_prot %lx.\n", old_prot);
    addr = (char *)addr + page_size * 8;
    old_prot = 0;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_EXECUTE_READWRITE, &old_prot);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_READONLY, "Unexpected old_prot %lx.\n", old_prot);
    addr = (char *)addr - page_size * 8;
    size = page_size * 16;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_EXECUTE_READ, &old_prot);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_READWRITE, "Unexpected old_prot %lx.\n", old_prot);

    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    addr = NULL;
    size = page_size;
    old_prot = 0;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READONLY, &old_prot);
    /* todo: STATUS_INVALID_PARAMETER in wine, STATUS_CONFLICTING_ADDRESSES in win64 */
    ok(status, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_NOACCESS || broken(old_prot) /* win7 */, "Unexpected old_prot %lx.\n", old_prot);

    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 0, &size, MEM_RESERVE, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    old_prot = 0;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READONLY, &old_prot);
    ok(status == STATUS_NOT_COMMITTED, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_NOACCESS || broken(old_prot) /* win7 */, "Unexpected old_prot %lx.\n", old_prot);
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &addr, 0, &size, MEM_COMMIT, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    addr2 = addr;
    addr = (char *)addr + 1;
    size = 1;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_READONLY, &old_prot);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(old_prot == PAGE_READWRITE, "Unexpected old_prot %lx.\n", old_prot);
    ok(size == page_size, "Unexpected size %p.\n",  (void *)size);
    ok(addr == addr2, "Got addr %p, addr2 %p.\n", addr, addr2);

    status = NtFreeVirtualMemory(NtCurrentProcess(), &addr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
}

static void test_prefetch(void)
{
    NTSTATUS status;
    MEMORY_RANGE_ENTRY entries[2] = {{ 0 }};
    ULONG reservedarg = 0;
    char stackmem[] = "Test stack mem";
    static char testmem[] = "Test memory range data";

    if (!pNtSetInformationVirtualMemory)
    {
        skip("no NtSetInformationVirtualMemory in ntdll\n");
        return;
    }

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), -1, 1, entries, NULL, 32);
    ok( status == STATUS_INVALID_PARAMETER_2,
        "NtSetInformationVirtualMemory unexpected status on invalid info class (1): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), -1, 0, NULL, NULL, 0);
    ok( status == STATUS_INVALID_PARAMETER_2 || (is_wow64 && status == STATUS_INVALID_PARAMETER_3),
        "NtSetInformationVirtualMemory unexpected status on invalid info class (2): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), -1, 1, NULL, NULL, 32);
    ok( status == STATUS_INVALID_PARAMETER_2 || (is_wow64 && status == STATUS_ACCESS_VIOLATION),
        "NtSetInformationVirtualMemory unexpected status on invalid info class (3): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, NULL, 0 );
    ok( status == STATUS_INVALID_PARAMETER_5 ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on NULL info data (1): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, NULL, NULL, 0 );
    ok( status == STATUS_INVALID_PARAMETER_5 || (is_wow64 && status == STATUS_ACCESS_VIOLATION),
        "NtSetInformationVirtualMemory unexpected status on NULL info data (2): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             0, NULL, NULL, 0 );
    ok( status == STATUS_INVALID_PARAMETER_5 || (is_wow64 && status == STATUS_INVALID_PARAMETER_3),
        "NtSetInformationVirtualMemory unexpected status on NULL info data (3): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) * 2 );
    ok( status == STATUS_INVALID_PARAMETER_6,
        "NtSetInformationVirtualMemory unexpected status on extended info data (1): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             0, NULL, &reservedarg, sizeof(reservedarg) * 2 );
    ok( status == STATUS_INVALID_PARAMETER_6 || (is_wow64 && status == STATUS_INVALID_PARAMETER_3),
        "NtSetInformationVirtualMemory unexpected status on extended info data (2): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) / 2 );
    ok( status == STATUS_INVALID_PARAMETER_6,
        "NtSetInformationVirtualMemory unexpected status on shrunk info data (1): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             0, NULL, &reservedarg, sizeof(reservedarg) / 2 );
    ok( status == STATUS_INVALID_PARAMETER_6 || (is_wow64 && status == STATUS_INVALID_PARAMETER_3),
        "NtSetInformationVirtualMemory unexpected status on shrunk info data (2): %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             0, NULL, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_INVALID_PARAMETER_3,
        "NtSetInformationVirtualMemory unexpected status on 0 entries: %08lx\n", status);

    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, NULL, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_ACCESS_VIOLATION,
        "NtSetInformationVirtualMemory unexpected status on NULL entries: %08lx\n", status);

    entries[0].VirtualAddress = NULL;
    entries[0].NumberOfBytes = 0;
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_INVALID_PARAMETER_4 ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 1 empty entry: %08lx\n", status);

    entries[0].VirtualAddress = NULL;
    entries[0].NumberOfBytes = page_size;
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_SUCCESS ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 1 NULL address entry: %08lx\n", status);

    entries[0].VirtualAddress = (void *)((ULONG_PTR)testmem & -(ULONG_PTR)page_size);
    entries[0].NumberOfBytes = page_size;
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_SUCCESS ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 1 page-aligned entry: %08lx\n", status);

    entries[0].VirtualAddress = testmem;
    entries[0].NumberOfBytes = sizeof(testmem);
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_SUCCESS ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 1 entry: %08lx\n", status);

    entries[0].VirtualAddress = NULL;
    entries[0].NumberOfBytes = page_size;
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             1, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_SUCCESS ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 1 unmapped entry: %08lx\n", status);

    entries[0].VirtualAddress = (void *)((ULONG_PTR)testmem & -(ULONG_PTR)page_size);
    entries[0].NumberOfBytes = page_size;
    entries[1].VirtualAddress = (void *)((ULONG_PTR)stackmem & -(ULONG_PTR)page_size);
    entries[1].NumberOfBytes = page_size;
    status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPrefetchInformation,
                                             2, entries, &reservedarg, sizeof(reservedarg) );
    ok( status == STATUS_SUCCESS ||
        broken( is_wow64 && status == STATUS_INVALID_PARAMETER_6 ) /* win10 1507 */,
        "NtSetInformationVirtualMemory unexpected status on 2 page-aligned entries: %08lx\n", status);
}

static void test_query_region_information(void)
{
    MEMORY_REGION_INFORMATION info;
    LARGE_INTEGER offset;
    SIZE_T len, size;
    NTSTATUS status;
    HANDLE mapping;
    void *ptr, *addr;
    ULONG old;

    size = 0x10000;
    ptr = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &ptr, 0, &size, MEM_RESERVE, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

#ifdef _WIN64
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info,
            FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info,
            FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info,
            FIELD_OFFSET(MEMORY_REGION_INFORMATION, RegionSize), &len);
    ok(status == STATUS_INFO_LENGTH_MISMATCH, "Unexpected status %08lx.\n", status);
#endif

    len = 0;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READWRITE, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == size, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(!info.CommitSize, "Unexpected commit size %#Ix.\n", info.CommitSize);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &ptr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    /* Committed size */
    size = 0x10000;
    ptr = NULL;
    status = NtAllocateVirtualMemory(NtCurrentProcess(), &ptr, 0, &size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    len = 0;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READWRITE, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == size, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(info.CommitSize == size, "Unexpected commit size %#Ix.\n", info.CommitSize);

    len = 0;
    addr = (char *)ptr + 0x1000;
    size = 0x1000;
    status = NtProtectVirtualMemory(NtCurrentProcess(), &addr, &size, PAGE_NOACCESS, &old );
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READWRITE, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 0x10000, "Unexpected region size %#Ix.\n", info.RegionSize);
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(info.CommitSize == 0x10000, "Unexpected commit size %#Ix.\n", info.CommitSize);

    len = 0;
    status = NtQueryVirtualMemory(NtCurrentProcess(), (char *)ptr + 0x1000, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READWRITE, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 0x10000, "Unexpected region size %#Ix.\n", info.RegionSize);
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(info.CommitSize == 0x10000, "Unexpected commit size %#Ix.\n", info.CommitSize);

    size = 0;
    status = NtFreeVirtualMemory(NtCurrentProcess(), &ptr, &size, MEM_RELEASE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    memset(&info, 0xcc, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_INVALID_ADDRESS, "Unexpected status %08lx.\n", status);
    ok(info.AllocationBase == (void *)(ULONG_PTR)0xcccccccccccccccc, "got %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == 0xcccccccc, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(info.RegionType == 0xcccccccc, "got %#lx.\n", info.RegionType);

    /* Pagefile mapping */
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE | SEC_COMMIT, 0, 4096, NULL);
    ok(mapping != 0, "CreateFileMapping failed\n");

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    len = 0;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READONLY, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 4096, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(!info.CommitSize, "Unexpected commit size %#Ix.\n", info.CommitSize);

    status = NtUnmapViewOfSection(NtCurrentProcess(), ptr);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_WRITECOPY);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    len = 0;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_WRITECOPY, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 4096, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(info.CommitSize == 4096, "Unexpected commit size %#Ix.\n", info.CommitSize);

    len = 0;
    *(volatile int *)ptr = 1;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_WRITECOPY, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 4096, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(info.CommitSize == 4096, "Unexpected commit size %#Ix.\n", info.CommitSize);

    status = NtUnmapViewOfSection(NtCurrentProcess(), ptr);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection(mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READWRITE);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    *(volatile int *)ptr = 1;

    len = 0;
    memset(&info, 0x11, sizeof(info));
    status = NtQueryVirtualMemory(NtCurrentProcess(), ptr, MemoryRegionInformation, &info, sizeof(info), &len);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);
    ok(len == sizeof(info) ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId)) /* <= Win10-1909 */ ||
       broken(len >= offsetof(MEMORY_REGION_INFORMATION, CommitSize)) /* Win7 */,
       "Unexpected len %Ix\n", len);
    ok(info.AllocationBase == ptr, "Unexpected base %p.\n", info.AllocationBase);
    ok(info.AllocationProtect == PAGE_READWRITE, "Unexpected protection %lu.\n", info.AllocationProtect);
    ok(!info.Private, "Unexpected flag %d.\n", info.Private);
    ok(!info.MappedDataFile, "Unexpected flag %d.\n", info.MappedDataFile);
    ok(!info.MappedImage, "Unexpected flag %d.\n", info.MappedImage);
    ok(!info.MappedPageFile, "Unexpected flag %d.\n", info.MappedPageFile);
    ok(!info.MappedPhysical, "Unexpected flag %d.\n", info.MappedPhysical);
    ok(!info.DirectMapped, "Unexpected flag %d.\n", info.DirectMapped);
    ok(info.RegionSize == 4096, "Unexpected region size.\n");
    if (len >= offsetof(MEMORY_REGION_INFORMATION, PartitionId))
        ok(!info.CommitSize, "Unexpected commit size %#Ix.\n", info.CommitSize);

    status = NtUnmapViewOfSection(NtCurrentProcess(), ptr);
    ok(status == STATUS_SUCCESS, "Unexpected status %08lx.\n", status);

    NtClose(mapping);
}

static void test_query_image_information(void)
{
    MEMORY_IMAGE_INFORMATION info;
    IMAGE_NT_HEADERS *nt;
    LARGE_INTEGER offset;
    SIZE_T len, size;
    NTSTATUS status;
    HANDLE mapping, file;
    void *ptr;

    /* virtual allocation */

    size = 0x8000;
    ptr = NULL;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &ptr, 0, &size, MEM_RESERVE, PAGE_READWRITE );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );

    len = 0xdead;
    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), ptr, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    if (status == STATUS_INVALID_INFO_CLASS)
    {
        win_skip( "MemoryImageInformation not supported\n" );
        NtUnmapViewOfSection( NtCurrentProcess(), ptr );
        return;
    }
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( len == sizeof(info), "wrong len %Ix\n", len );
    ok( !info.ImageBase, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( !info.SizeOfImage, "wrong size %Ix/%Ix\n", info.SizeOfImage, size );
    ok( !info.ImageFlags, "wrong flags %lx\n", info.ImageFlags );

    len = 0xdead;
    status = NtQueryVirtualMemory( NtCurrentProcess(), ptr, MemoryImageInformation,
                                   &info, sizeof(info) + 2, &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( len == sizeof(info), "wrong len %Ix\n", len );

    len = 0xdead;
    status = NtQueryVirtualMemory( NtCurrentProcess(), ptr, MemoryImageInformation,
                                   &info, sizeof(info) - 1, &len );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "Unexpected status %08lx\n", status );
    ok( len == 0xdead, "wrong len %Ix\n", len );

    len = 0xdead;
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + size, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_INVALID_ADDRESS, "Unexpected status %08lx\n", status );
    ok( len == 0xdead || broken(len == sizeof(info)), "wrong len %Ix\n", len );

    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( !info.ImageBase, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( !info.SizeOfImage, "wrong size %Ix/%Ix\n", info.SizeOfImage, size );
    ok( !info.ImageFlags, "wrong flags %lx\n", info.ImageFlags );

    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &ptr, &size, MEM_RELEASE );

    /* mapped dll */

    ptr = GetModuleHandleA( "ntdll.dll" );
    nt = RtlImageNtHeader( ptr );
    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( info.ImageBase == ptr, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( info.SizeOfImage == nt->OptionalHeader.SizeOfImage, "wrong size %Ix/%x\n",
        info.SizeOfImage, (UINT)nt->OptionalHeader.SizeOfImage );
    ok( !info.ImagePartialMap, "wrong partial map\n" );
    ok( !info.ImageNotExecutable, "wrong not executable\n" );
    ok( info.ImageSigningLevel == 0 || info.ImageSigningLevel == 12,
        "wrong signing level %u\n", info.ImageSigningLevel );

    /* image mapping */

    file = CreateFileA( "c:\\windows\\system32\\kernel32.dll", GENERIC_READ, FILE_SHARE_READ, NULL,
                        OPEN_EXISTING, 0, 0 );
    mapping = CreateFileMappingA( file, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY );
    ok( status == STATUS_IMAGE_NOT_AT_BASE, "Unexpected status %08lx\n", status );
    NtClose( mapping );

    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( info.ImageBase == ptr, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( info.SizeOfImage == size, "wrong size %Ix/%Ix\n", info.SizeOfImage, size );
    ok( !info.ImagePartialMap, "wrong partial map\n" );
    ok( !info.ImageNotExecutable, "wrong not executable\n" );
    ok( info.ImageSigningLevel == 0 || info.ImageSigningLevel == 12,
        "wrong signing level %u\n", info.ImageSigningLevel );

    NtUnmapViewOfSection( NtCurrentProcess(), ptr );

    /* partial image mapping */

    file = CreateFileA( "c:\\windows\\system32\\kernel32.dll", GENERIC_READ, FILE_SHARE_READ, NULL,
                        OPEN_EXISTING, 0, 0 );
    mapping = CreateFileMappingA( file, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0x4000, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY );
    ok( status == STATUS_IMAGE_NOT_AT_BASE, "Unexpected status %08lx\n", status );
    ok( size == 0x4000, "wrong size %Ix\n", size );
    NtClose( mapping );

    nt = RtlImageNtHeader( ptr );
    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( info.ImageBase == ptr, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( info.SizeOfImage == nt->OptionalHeader.SizeOfImage, "wrong size %Ix/%x\n",
        info.SizeOfImage, (UINT)nt->OptionalHeader.SizeOfImage );
    ok( info.ImagePartialMap, "wrong partial map\n" );
    ok( !info.ImageNotExecutable, "wrong not executable\n" );
    ok( info.ImageSigningLevel == 0 || info.ImageSigningLevel == 12,
        "wrong signing level %u\n", info.ImageSigningLevel );

    NtUnmapViewOfSection( NtCurrentProcess(), ptr );

    file = CreateFileA( "c:\\windows\\system32\\kernel32.dll", GENERIC_READ, FILE_SHARE_READ, NULL,
                        OPEN_EXISTING, 0, 0 );
    mapping = CreateFileMappingA( file, NULL, SEC_IMAGE | PAGE_READONLY, 0, 0, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    ptr = NULL;
    size = 0x5000;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY );
    ok( status == STATUS_IMAGE_NOT_AT_BASE, "Unexpected status %08lx\n", status );
    ok( size == 0x5000, "wrong size %Ix\n", size );
    NtClose( mapping );

    nt = RtlImageNtHeader( ptr );
    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( info.ImageBase == ptr, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( info.SizeOfImage == nt->OptionalHeader.SizeOfImage, "wrong size %Ix/%x\n",
        info.SizeOfImage, (UINT)nt->OptionalHeader.SizeOfImage );
    ok( info.ImagePartialMap, "wrong partial map\n" );
    ok( !info.ImageNotExecutable, "wrong not executable\n" );
    ok( info.ImageSigningLevel == 0 || info.ImageSigningLevel == 12,
        "wrong signing level %u\n", info.ImageSigningLevel );

    NtUnmapViewOfSection( NtCurrentProcess(), ptr );

    /* non-image mapping */

    mapping = CreateFileMappingA( file, NULL, PAGE_READONLY, 0, 0x10000, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    NtClose( mapping );

    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( !info.ImageBase, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( !info.SizeOfImage, "wrong size %Ix/%Ix\n", info.SizeOfImage, size );
    ok( !info.ImageFlags, "wrong flags %lx\n", info.ImageFlags );

    NtUnmapViewOfSection( NtCurrentProcess(), ptr );

    /* pagefile mapping */

    mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x10000, NULL );
    ok( mapping != 0, "CreateFileMapping failed\n" );

    ptr = NULL;
    size = 0;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &ptr, 0, 0, &offset, &size, 1, 0, PAGE_READONLY );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    NtClose( mapping );

    memset( &info, 0xcc, sizeof(info) );
    status = NtQueryVirtualMemory( NtCurrentProcess(), (char *)ptr + 0x1234, MemoryImageInformation,
                                   &info, sizeof(info), &len );
    ok( status == STATUS_SUCCESS, "Unexpected status %08lx\n", status );
    ok( !info.ImageBase, "wrong image base %p/%p\n", info.ImageBase, ptr );
    ok( !info.SizeOfImage, "wrong size %Ix/%Ix\n", info.SizeOfImage, size );
    ok( !info.ImageFlags, "wrong flags %lx\n", info.ImageFlags );

    NtUnmapViewOfSection( NtCurrentProcess(), ptr );
    NtClose( file );
}

static int *write_addr;
static int got_exception;

static LONG CALLBACK exec_write_handler( EXCEPTION_POINTERS *ptrs )
{
    MANAGE_WRITES_TO_EXECUTABLE_MEMORY mem = { .Version = 2, .ThreadAllowWrites = 1 };
    EXCEPTION_RECORD *rec = ptrs->ExceptionRecord;
    NTSTATUS status;

    got_exception++;
    ok( rec->ExceptionCode == STATUS_IN_PAGE_ERROR, "wrong exception %lx\n", rec->ExceptionCode );
    ok( rec->NumberParameters == 3, "wrong params %lx\n", rec->NumberParameters );
    ok( rec->ExceptionInformation[0] == 1, "not write access %Ix\n", rec->ExceptionInformation[0] );
    ok( (int *)rec->ExceptionInformation[1] == write_addr,
        "wrong address %p / %p\n", (void *)rec->ExceptionInformation[1], write_addr );
    ok( rec->ExceptionInformation[2] == STATUS_EXECUTABLE_MEMORY_WRITE, "wrong status %Ix\n",
        rec->ExceptionInformation[2] );

    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) );
    ok( !status, "NtSetInformationThread failed %lx\n", status );
    *write_addr = 0;  /* make the page dirty to prevent further exceptions */
    mem.ThreadAllowWrites = 0;
    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) );
    ok( !status, "NtSetInformationThread failed %lx\n", status );
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void test_exec_memory_writes(void)
{
    NTSTATUS status;
    void *ptr, *handler;
    MANAGE_WRITES_TO_EXECUTABLE_MEMORY mem = { .Version = 2 };
    MEMORY_RANGE_ENTRY range;
    ULONG flag, len, granularity;
    ULONG_PTR count;
    void *addresses[4];
    DWORD old_prot;
    WCHAR path[MAX_PATH];
    HANDLE file;
    IO_STATUS_BLOCK io;

    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) );
#ifdef __aarch64__
    ok( !status, "NtSetInformationProcess failed %lx\n", status );
#else
    if (!status)
    {
        SYSTEM_CPU_INFORMATION info;
        ULONG len;

        pRtlGetNativeSystemInformation( SystemCpuInformation, &info, sizeof(info), &len );
        ok (info.ProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64, "succeeded on non-ARM64\n" );
        mem.ProcessEnableWriteExceptions = 1;
        NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                 &mem, sizeof(mem) );
        skip( "skipping test on ARM64EC\n" );
        return;
    }
    ok( status == STATUS_INVALID_INFO_CLASS || status == STATUS_NOT_SUPPORTED,
        "NtSetInformationProcess failed %lx\n", status );
#endif
    if (status) return;
    handler = RtlAddVectoredExceptionHandler( TRUE, exec_write_handler );

    /* test anon mapping */

    ptr = VirtualAlloc( NULL, page_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    write_addr = (int *)ptr + 3;

    mem.ProcessEnableWriteExceptions = 1;
    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) );
    ok( !status, "NtSetInformationProcess failed %lx\n", status );

    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 0, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    VirtualProtect( ptr, page_size, PAGE_EXECUTE_READWRITE, &old_prot );
    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    /* no longer failing on dirty page */
    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 0, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    /* setting permissions resets protection */
    VirtualProtect( ptr, page_size, PAGE_EXECUTE_READWRITE, &old_prot );
    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    /* clearing dirty state also resets protection */
    range.VirtualAddress = ptr;
    range.NumberOfBytes = 1;
    flag = 0;
    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( !status, "NtSetInformationVirtualMemory failed %lx\n", status );

    /* making page dirty is not allowed */
    flag = 1;
    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( status == STATUS_INVALID_PARAMETER_5, "NtSetInformationVirtualMemory failed %lx\n", status );

    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    GetModuleFileNameW( 0, path, MAX_PATH );
    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "can't open %s: %lu\n", debugstr_w(path), GetLastError() );
    /* reading into protected page crashes on Windows */
    if (0) VirtualProtect( ptr, page_size, PAGE_EXECUTE_READWRITE, &old_prot );
    status = NtReadFile( file, 0, NULL, NULL, &io, write_addr, 8, NULL, NULL );
    ok( !status, "NtReadFile failed %lx\n", status );
    CloseHandle( file );

    VirtualFree( ptr, 0, MEM_RELEASE );

    /* test PE mapping */

    ptr = GetModuleHandleA( NULL );
    write_addr = (int *)ptr + 3;
    VirtualProtect( ptr, page_size, PAGE_EXECUTE_WRITECOPY, &old_prot );

    got_exception = 0;
    *write_addr = 0;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    got_exception = 0;
    *write_addr = 0;
    ok( got_exception == 0, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    VirtualProtect( ptr, page_size, PAGE_EXECUTE_WRITECOPY, &old_prot );
    got_exception = 0;
    *write_addr = 0;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    range.VirtualAddress = write_addr;
    range.NumberOfBytes = 1;
    flag = 0;
    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( !status, "NtSetInformationVirtualMemory failed %lx\n", status );
    got_exception = 0;
    *write_addr = 0;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    /* test interactions with write watches */

    ptr = VirtualAlloc( NULL, page_size, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE );
    write_addr = (int *)ptr + 3;

    VirtualProtect( ptr, page_size, PAGE_EXECUTE_READWRITE, &old_prot );
    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    count = ARRAY_SIZE(addresses);
    status = NtGetWriteWatch( GetCurrentProcess(), 0, ptr, page_size, addresses, &count, &granularity );
    ok( !status, "NtGetWriteWatch failed %lx\n", status );
    ok( count == 1, "got count %Iu\n", count );
    ok( addresses[0] == ptr, "wrong ptr %p / %p\n", addresses[0], ptr );

    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 0, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    count = ARRAY_SIZE(addresses);
    status = NtGetWriteWatch( GetCurrentProcess(), WRITE_WATCH_FLAG_RESET,
                              ptr, page_size, addresses, &count, &granularity );
    ok( !status, "NtGetWriteWatch failed %lx\n", status );
    ok( count == 1, "got count %Iu\n", count );
    ok( addresses[0] == ptr, "wrong ptr %p / %p\n", addresses[0], ptr );

    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    count = ARRAY_SIZE(addresses);
    status = NtGetWriteWatch( GetCurrentProcess(), 0, ptr, page_size, addresses, &count, &granularity );
    ok( !status, "NtGetWriteWatch failed %lx\n", status );
    ok( count == 1, "got count %Iu\n", count );
    ok( addresses[0] == ptr, "wrong ptr %p / %p\n", addresses[0], ptr );

    range.VirtualAddress = ptr;
    range.NumberOfBytes = 1;
    flag = 0;
    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( !status, "NtSetInformationVirtualMemory failed %lx\n", status );

    count = ARRAY_SIZE(addresses);
    status = NtGetWriteWatch( GetCurrentProcess(), 0, ptr, page_size, addresses, &count, &granularity );
    ok( !status, "NtGetWriteWatch failed %lx\n", status );
    ok( count == 0, "got count %Iu\n", count );

    got_exception = 0;
    *write_addr = 0x123456;
    ok( got_exception == 1, "wrong number of exceptions %u\n", got_exception );
    write_addr++;

    /* test some invalid calls */

    VirtualFree( ptr, 0, MEM_RELEASE );
    flag = 0;
    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( status == STATUS_MEMORY_NOT_ALLOCATED, "NtSetInformationVirtualMemory failed %lx\n", status );

    mem.ProcessEnableWriteExceptions = 0;
    NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                             &mem, sizeof(mem) );

    status = pNtSetInformationVirtualMemory( GetCurrentProcess(), VmPageDirtyStateInformation,
                                             1, &range, &flag, sizeof(flag) );
    ok( status == STATUS_NOT_SUPPORTED, "NtSetInformationVirtualMemory failed %lx\n", status );
    status = NtQueryInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                        &mem, sizeof(mem), &len );
    ok( status == STATUS_INVALID_INFO_CLASS, "NtQueryInformationProcess failed %lx\n", status );

    mem.ProcessEnableWriteExceptions = 1;
    mem.ThreadAllowWrites = 1;
    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) );
    ok( status == STATUS_INVALID_PARAMETER, "NtSetInformationProcess failed %lx\n", status );
    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) );
    ok( status == STATUS_INVALID_PARAMETER, "NtSetInformationThread failed %lx\n", status );
    mem.ProcessEnableWriteExceptions = 0;
    mem.ThreadAllowWrites = 0;
    mem.Version = 3;
    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) );
    ok( status == STATUS_REVISION_MISMATCH, "NtSetInformationThread failed %lx\n", status );
    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) );
    ok( status == STATUS_REVISION_MISMATCH, "NtSetInformationProcess failed %lx\n", status );
    mem.Version = 2;
    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) - 1 );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "NtSetInformationThread failed %lx\n", status );
    status = NtSetInformationThread( GetCurrentThread(), ThreadManageWritesToExecutableMemory,
                                     &mem, sizeof(mem) + 1 );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "NtSetInformationThread failed %lx\n", status );
    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) - 1 );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "NtSetInformationProcess failed %lx\n", status );
    status = NtSetInformationProcess( GetCurrentProcess(), ProcessManageWritesToExecutableMemory,
                                      &mem, sizeof(mem) + 1 );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "NtSetInformationProcess failed %lx\n", status );

    RtlRemoveVectoredExceptionHandler( handler );
}

static void test_protection_validation_matrix(void)
{
    static const DWORD invalid_prots[] =
    {
        PAGE_NOACCESS | PAGE_GUARD,
        PAGE_GUARD | PAGE_NOCACHE,
        PAGE_NOCACHE | PAGE_WRITECOMBINE,
        PAGE_WRITECOMBINE | PAGE_EXECUTE_READ,
        PAGE_READWRITE | 0x800,
        PAGE_READWRITE | 0x10000,
    };
    void *base = NULL, *addr;
    SIZE_T size = page_size;
    ULONG old_prot;
    NTSTATUS status;
    unsigned int i;

    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "NtAllocateVirtualMemory failed %#lx\n", status );

    for (i = 0; i < ARRAY_SIZE(invalid_prots); i++)
    {
        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size,
                                          MEM_RESERVE | MEM_COMMIT, invalid_prots[i] );
        ok( status == STATUS_INVALID_PAGE_PROTECTION, "%u: NtAllocateVirtualMemory(%#lx) got %#lx\n",
            i, invalid_prots[i], status );

        addr = base;
        size = page_size;
        old_prot = 0xdeadbeef;
        status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, invalid_prots[i], &old_prot );
        ok( status == STATUS_INVALID_PAGE_PROTECTION, "%u: NtProtectVirtualMemory(%#lx) got %#lx\n",
            i, invalid_prots[i], status );
    }

    /* PAGE_TARGETS_NO_UPDATE on non-executable page */
    addr = NULL;
    size = page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READONLY | PAGE_TARGETS_NO_UPDATE );
    ok( status == STATUS_INVALID_PAGE_PROTECTION, "NtAllocateVirtualMemory(TARGETS_NO_UPDATE) got %#lx\n", status );

    addr = base;
    size = page_size;
    old_prot = 0xdeadbeef;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size,
                                     PAGE_READONLY | PAGE_TARGETS_NO_UPDATE, &old_prot );
    ok( status == STATUS_INVALID_PARAMETER_4 || status == STATUS_INVALID_PAGE_PROTECTION,
        "NtProtectVirtualMemory(TARGETS_NO_UPDATE) got %#lx\n", status );

    /* Validation precedence: invalid NewAccessProtection wins over NULL OldAccessProtection & bad handle */
    addr = base;
    size = page_size;
    status = NtProtectVirtualMemory( (HANDLE)(ULONG_PTR)0xdeadbeef, &addr, &size,
                                     PAGE_NOACCESS | PAGE_GUARD, NULL );
    ok( status == STATUS_INVALID_PAGE_PROTECTION, "precedence check got %#lx\n", status );

    size = 0;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &base, &size, MEM_RELEASE );
    ok( !status, "NtFreeVirtualMemory failed %#lx\n", status );
}

static void test_mem_reset_and_undo(void)
{
    static const char testfile[] = "test_reset_backing.tmp";
    void *base = NULL, *addr, *view = NULL;
    HANDLE file, mapping;
    LARGE_INTEGER offset;
    SIZE_T size;
    DWORD written;
    NTSTATUS status;
    unsigned int i;

    /* 1. Sub-page MEM_RESET covering no complete page -> STATUS_CONFLICTING_ADDRESSES */
    size = 2 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "alloc failed %#lx\n", status );
    memset( base, 0xaa, 2 * page_size );

    addr = (char *)base + 0x100;
    size = 0x800;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET, PAGE_READWRITE );
    ok( status == STATUS_CONFLICTING_ADDRESSES, "sub-page MEM_RESET got %#lx\n", status );
    for (i = 0; i < 2 * page_size; i++)
    {
        if (((unsigned char *)base)[i] != 0xaa)
        {
            ok( 0, "byte %u modified after failed sub-page MEM_RESET\n", i );
            break;
        }
    }
    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &base, &size, MEM_RELEASE );

    /* 2. Inward rounding on 3-page region: [base+0x100, base+0x2100) resets ONLY page 1 */
    base = NULL;
    size = 3 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "alloc 3 pages failed %#lx\n", status );
    memset( base, 0xaa, 3 * page_size );

    addr = (char *)base + 0x100;
    size = 2 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET, PAGE_READWRITE );
    ok( !status, "inward MEM_RESET got %#lx\n", status );
    ok( addr == (char *)base + page_size, "got addr %p, expected %p\n", addr, (char *)base + page_size );
    ok( size == page_size, "got size %#Ix, expected %#x\n", size, page_size );
    for (i = 0; i < page_size; i++)
    {
        if (((unsigned char *)base)[i] != 0xaa || ((unsigned char *)base)[2 * page_size + i] != 0xaa)
        {
            ok( 0, "boundary page corrupted at offset %u\n", i );
            break;
        }
    }

    /* MEM_RESET_UNDO on private committed range */
    addr = base;
    size = 3 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET_UNDO, PAGE_READWRITE );
    ok( !status, "MEM_RESET_UNDO got %#lx\n", status );

    /* MEM_RESET | MEM_COMMIT is invalid */
    addr = base;
    size = page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET | MEM_COMMIT, PAGE_READWRITE );
    ok( status == STATUS_INVALID_PARAMETER, "MEM_RESET|MEM_COMMIT got %#lx\n", status );

    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &base, &size, MEM_RELEASE );

    /* 3. MEM_RESET on file-backed view -> STATUS_USER_MAPPED_FILE */
    file = CreateFileA( testfile, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "CreateFile failed %lu\n", GetLastError() );
    WriteFile( file, "hello", 5, &written, NULL );
    SetFilePointer( file, page_size, NULL, FILE_BEGIN );
    SetEndOfFile( file );
    mapping = CreateFileMappingA( file, NULL, PAGE_READWRITE, 0, page_size, NULL );
    ok( !!mapping, "CreateFileMapping failed %lu\n", GetLastError() );
    view = MapViewOfFile( mapping, FILE_MAP_WRITE, 0, 0, page_size );
    ok( !!view, "MapViewOfFile failed %lu\n", GetLastError() );
    addr = view;
    size = page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET, PAGE_READWRITE );
    ok( status == STATUS_USER_MAPPED_FILE, "MEM_RESET on file view got %#lx\n", status );
    UnmapViewOfFile( view );
    CloseHandle( mapping );
    CloseHandle( file );
    DeleteFileA( testfile );

    /* 4. MEM_RESET on PAGE_READONLY anonymous section view -> STATUS_SECTION_PROTECTION */
    mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, page_size, NULL );
    ok( !!mapping, "CreateFileMapping anon failed %lu\n", GetLastError() );
    view = NULL;
    offset.QuadPart = 0;
    size = page_size;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 ViewShare, 0, PAGE_READONLY );
    ok( !status, "NtMapViewOfSection failed %#lx\n", status );
    addr = view;
    size = page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0, &size, MEM_RESET, PAGE_READWRITE );
    ok( status == STATUS_SECTION_PROTECTION, "MEM_RESET on RO section got %#lx\n", status );
    NtUnmapViewOfSection( NtCurrentProcess(), view );
    CloseHandle( mapping );
}

static void test_zerobits_and_extparams_edge_cases(void)
{
    MEM_EXTENDED_PARAMETER ext;
    MEM_ADDRESS_REQUIREMENTS req;
    HANDLE mapping;
    LARGE_INTEGER offset;
    void *addr;
    SIZE_T size;
    NTSTATUS status;

    if (is_win64)
    {
        /* 64-bit ZeroBits boundary: 21 valid, 22..32 & 0x3ff invalid, 0x400 valid */
        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 21, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( status == STATUS_SUCCESS || status == STATUS_NO_MEMORY, "ZeroBits=21 got %#lx\n", status );
        if (!status)
        {
            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
        }

        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 22, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
            "ZeroBits=22 got %#lx\n", status );

        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 32, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
            "ZeroBits=32 got %#lx\n", status );

        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0x3ff, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( status == STATUS_INVALID_PARAMETER_3 || status == STATUS_INVALID_PARAMETER,
            "ZeroBits=0x3ff got %#lx\n", status );

        /* 0x400 is accepted as a bitmask (not STATUS_INVALID_PARAMETER_3), though below min addr */
        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0x400, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( status == STATUS_NO_MEMORY || status == STATUS_SUCCESS, "ZeroBits=0x400 got %#lx\n", status );
        if (!status)
        {
            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
        }

        addr = NULL;
        size = page_size;
        status = NtAllocateVirtualMemory( NtCurrentProcess(), &addr, 0x7fffffff, &size,
                                          MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
        ok( !status, "ZeroBits=0x7fffffff got %#lx\n", status );
        if (!status)
        {
            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
        }
    }

    if (pNtAllocateVirtualMemoryEx)
    {
        /* WoW64 & native: addr == NULL with AllocationType == 0 must fail */
        addr = NULL;
        size = page_size;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size, 0, PAGE_READWRITE, NULL, 0 );
        ok( status == STATUS_INVALID_PARAMETER, "AllocEx(NULL, type=0) got %#lx\n", status );

        /* count == 0 with non-NULL params */
        memset( &ext, 0, sizeof(ext) );
        addr = NULL;
        size = page_size;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size,
                                             MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &ext, 0 );
        ok( status == STATUS_INVALID_PARAMETER, "AllocEx(count=0, params!=NULL) got %#lx\n", status );

        /* Non-zero Reserved field */
        memset( &ext, 0, sizeof(ext) );
        ext.Type = MemExtendedParameterNumaNode;
        ext.Reserved = 1;
        addr = NULL;
        size = page_size;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size,
                                             MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &ext, 1 );
        ok( status == STATUS_INVALID_PARAMETER, "AllocEx(Reserved=1) got %#lx\n", status );

        /* Even non-page-end HighestEndingAddress */
        memset( &req, 0, sizeof(req) );
        memset( &ext, 0, sizeof(ext) );
        req.HighestEndingAddress = (void *)0x10000000;
        ext.Type = MemExtendedParameterAddressRequirements;
        ext.Pointer = &req;
        addr = NULL;
        size = page_size;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size,
                                             MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &ext, 1 );
        ok( status == STATUS_INVALID_PARAMETER, "AllocEx(even HighestEndingAddress) got %#lx\n", status );

        if (is_win64)
        {
            req.HighestEndingAddress = (void *)(ULONG_PTR)0x7fffffff0000ULL;
            addr = NULL;
            size = page_size;
            status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size,
                                                 MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &ext, 1 );
            ok( status == STATUS_INVALID_PARAMETER, "AllocEx(HighestEndingAddress=0x7fffffff0000) got %#lx\n", status );
        }

        /* Disallowed MemExtendedParameterImageMachine in AllocEx */
        memset( &ext, 0, sizeof(ext) );
        ext.Type = MemExtendedParameterImageMachine;
        ext.ULong = IMAGE_FILE_MACHINE_AMD64;
        addr = NULL;
        size = page_size;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &addr, &size,
                                             MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &ext, 1 );
        ok( status == STATUS_INVALID_PARAMETER, "AllocEx(ImageMachine) got %#lx\n", status );
    }

    if (pNtMapViewOfSectionEx)
    {
        mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x20000, NULL );
        ok( !!mapping, "CreateFileMapping failed\n" );

        /* Non-zero Alignment in NtMapViewOfSectionEx */
        memset( &req, 0, sizeof(req) );
        memset( &ext, 0, sizeof(ext) );
        req.Alignment = 0x20000;
        ext.Type = MemExtendedParameterAddressRequirements;
        ext.Pointer = &req;
        addr = NULL;
        size = 0x10000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx( mapping, NtCurrentProcess(), &addr, &offset, &size,
                                        0, PAGE_READWRITE, &ext, 1 );
        ok( status == STATUS_INVALID_PARAMETER, "MapViewEx(Alignment=0x20000) got %#lx\n", status );

        /* Disallowed PartitionHandle in MapViewEx */
        memset( &ext, 0, sizeof(ext) );
        ext.Type = MemExtendedParameterPartitionHandle;
        addr = NULL;
        size = 0x10000;
        offset.QuadPart = 0;
        status = pNtMapViewOfSectionEx( mapping, NtCurrentProcess(), &addr, &offset, &size,
                                        0, PAGE_READWRITE, &ext, 1 );
        ok( status == STATUS_INVALID_PARAMETER, "MapViewEx(PartitionHandle) got %#lx\n", status );

        CloseHandle( mapping );
    }
}

static void test_free_protect_precedence(void)
{
    HANDLE mapping;
    LARGE_INTEGER offset;
    void *base = NULL, *addr, *view = NULL;
    SIZE_T size;
    ULONG old_prot;
    NTSTATUS status;

    /* 1. NtFreeVirtualMemory on mapped section view -> STATUS_UNABLE_TO_DELETE_SECTION */
    mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, page_size, NULL );
    ok( !!mapping, "CreateFileMapping failed\n" );
    view = MapViewOfFile( mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, page_size );
    ok( !!view, "MapViewOfFile failed\n" );
    addr = view;
    size = 0;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
    ok( status == STATUS_UNABLE_TO_DELETE_SECTION, "NtFreeVirtualMemory on section got %#lx\n", status );
    UnmapViewOfFile( view );
    CloseHandle( mapping );

    /* 2. NtFreeVirtualMemory invalid FreeType / alignment errors */
    size = 0x20000;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "alloc failed %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, 0 );
    ok( status == STATUS_INVALID_PARAMETER_4, "FreeType=0 got %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_DECOMMIT | MEM_RELEASE );
    ok( status == STATUS_INVALID_PARAMETER_4, "DECOMMIT|RELEASE got %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_DECOMMIT | MEM_PRESERVE_PLACEHOLDER );
    ok( status == STATUS_INVALID_PARAMETER_4, "DECOMMIT|PRESERVE_PLACEHOLDER got %#lx\n", status );

    addr = (char *)base + 0x100;
    size = 0x10000;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER );
    ok( status == STATUS_INVALID_PARAMETER_2, "unaligned base PRESERVE_PLACEHOLDER got %#lx\n", status );

    addr = base;
    size = 0x100;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER );
    ok( status == STATUS_INVALID_PARAMETER_3, "unaligned size PRESERVE_PLACEHOLDER got %#lx\n", status );

    /* 3. NtProtectVirtualMemory on locked page -> STATUS_WAS_UNLOCKED */
    addr = base;
    size = page_size;
    status = NtLockVirtualMemory( NtCurrentProcess(), &addr, &size, 1 );
    ok( !status, "NtLockVirtualMemory failed %#lx\n", status );
    addr = base;
    size = page_size;
    old_prot = 0;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_NOACCESS, &old_prot );
    ok( status == STATUS_WAS_UNLOCKED, "Protect locked->NOACCESS got %#lx\n", status );
    ok( old_prot == PAGE_READWRITE, "got old_prot %#lx\n", old_prot );

    addr = base;
    size = page_size;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot );
    ok( !status, "restore RW failed %#lx\n", status );
    addr = base;
    size = page_size;
    status = NtLockVirtualMemory( NtCurrentProcess(), &addr, &size, 1 );
    ok( !status, "NtLockVirtualMemory 2 failed %#lx\n", status );
    addr = base;
    size = page_size;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE | PAGE_GUARD, &old_prot );
    ok( status == STATUS_WAS_UNLOCKED, "Protect locked->GUARD got %#lx\n", status );

    /* Free and check NtProtectVirtualMemory on MEM_FREE -> STATUS_CONFLICTING_ADDRESSES */
    addr = base;
    size = 0;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
    ok( !status, "free failed %#lx\n", status );
    addr = base;
    size = page_size;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot );
    ok( status == STATUS_CONFLICTING_ADDRESSES, "Protect on MEM_FREE got %#lx\n", status );

    /* 4. Placeholder MEM_DECOMMIT -> STATUS_MEMORY_NOT_ALLOCATED & Protect -> STATUS_CONFLICTING_ADDRESSES */
    if (pNtAllocateVirtualMemoryEx)
    {
        base = NULL;
        size = 0x10000;
        status = pNtAllocateVirtualMemoryEx( NtCurrentProcess(), &base, &size,
                                             MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, NULL, 0 );
        if (!status)
        {
            addr = base;
            size = page_size;
            status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_DECOMMIT );
            ok( status == STATUS_MEMORY_NOT_ALLOCATED, "DECOMMIT on placeholder got %#lx\n", status );

            addr = base;
            size = page_size;
            status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot );
            ok( status == STATUS_CONFLICTING_ADDRESSES, "Protect on placeholder got %#lx\n", status );

            addr = base;
            size = 0;
            NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
        }
    }

    /* 5. PAGE_READONLY section -> PAGE_READWRITE => STATUS_SECTION_PROTECTION */
    mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READONLY, 0, page_size, NULL );
    ok( !!mapping, "CreateFileMapping RO failed\n" );
    view = NULL;
    offset.QuadPart = 0;
    size = page_size;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 ViewShare, 0, PAGE_READONLY );
    ok( !status, "map RO failed %#lx\n", status );
    addr = view;
    size = page_size;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot );
    ok( status == STATUS_SECTION_PROTECTION, "Protect RO section->RW got %#lx\n", status );
    NtUnmapViewOfSection( NtCurrentProcess(), view );
    CloseHandle( mapping );

    /* 6. SEC_NO_CHANGE section rejects protection changes with STATUS_SECTION_PROTECTION */
    offset.QuadPart = page_size;
    status = NtCreateSection( &mapping, SECTION_ALL_ACCESS, NULL, &offset,
                              PAGE_READWRITE, SEC_COMMIT | SEC_NO_CHANGE, NULL );
    ok( !status, "NtCreateSection(SEC_NO_CHANGE) failed %#lx\n", status );
    if (!status)
    {
        view = NULL;
        offset.QuadPart = 0;
        size = page_size;
        status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                     ViewShare, 0, PAGE_READWRITE );
        ok( !status, "map SEC_NO_CHANGE failed %#lx\n", status );
        addr = view;
        size = page_size;
        status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READONLY, &old_prot );
        ok( status == STATUS_SECTION_PROTECTION, "Protect SEC_NO_CHANGE got %#lx\n", status );
        NtUnmapViewOfSection( NtCurrentProcess(), view );
        NtClose( mapping );
    }
}

static void test_query_virtual_memory_classes(void)
{
    HANDLE lim_proc, mapping;
    void *base = NULL, *free_addr, *view;
    MEMORY_BASIC_INFORMATION mbi;
    MEMORY_REGION_INFORMATION reg;
    MEMORY_IMAGE_INFORMATION img;
    MEMORY_SHARED_COMMIT_INFORMATION shared_commit;
    MEMORY_WORKING_SET_EX_INFORMATION wsex;
    MEMORY_WORKING_SET_INFORMATION ws;
    char name_buf[1024];
    SIZE_T size, ret_len;
    NTSTATUS status;
    BOOL bret;

    size = 2 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "alloc failed %#lx\n", status );

    /* Obtain a guaranteed MEM_FREE address */
    free_addr = NULL;
    size = 0x10000;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &free_addr, 0, &size, MEM_RESERVE, PAGE_NOACCESS );
    ok( !status, "reserve temp failed %#lx\n", status );
    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &free_addr, &size, MEM_RELEASE );

    /* 1. PROCESS_QUERY_LIMITED_INFORMATION access matrix */
    lim_proc = OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, GetCurrentProcessId() );
    ok( !!lim_proc, "OpenProcess(QUERY_LIMITED) failed %lu\n", GetLastError() );
    if (lim_proc)
    {
        status = NtQueryVirtualMemory( lim_proc, base, MemoryBasicInformation, &mbi, sizeof(mbi), &ret_len );
        ok( !status, "QUERY_LIMITED class 0 got %#lx\n", status );

        status = NtQueryVirtualMemory( lim_proc, GetModuleHandleA("ntdll.dll"),
                                       MemoryMappedFilenameInformation, name_buf, sizeof(name_buf), &ret_len );
        ok( !status, "QUERY_LIMITED class 2 got %#lx\n", status );

        status = NtQueryVirtualMemory( lim_proc, base, MemoryRegionInformation, &reg, sizeof(reg), &ret_len );
        ok( !status, "QUERY_LIMITED class 3 got %#lx\n", status );

        status = NtQueryVirtualMemory( lim_proc, GetModuleHandleA("ntdll.dll"),
                                       MemoryImageInformation, &img, sizeof(img), &ret_len );
        ok( !status, "QUERY_LIMITED class 6 got %#lx\n", status );

        status = NtQueryVirtualMemory( lim_proc, base, MemoryRegionInformationEx, &reg, sizeof(reg), &ret_len );
        ok( !status, "QUERY_LIMITED class 7 got %#lx\n", status );

        /* Class 5 (MemorySharedCommitInformation) on mapped section */
        mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, page_size, NULL );
        view = MapViewOfFile( mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, page_size );
        ok( !!view, "MapViewOfFile failed\n" );
        status = NtQueryVirtualMemory( lim_proc, view, MemorySharedCommitInformation,
                                       &shared_commit, sizeof(shared_commit), &ret_len );
        ok( !status, "QUERY_LIMITED class 5 got %#lx\n", status );
        ok( ret_len == sizeof(shared_commit), "class 5 ret_len %#Ix\n", ret_len );
        ok( shared_commit.CommitSize >= page_size, "class 5 CommitSize %#Ix\n", shared_commit.CommitSize );
        UnmapViewOfFile( view );
        CloseHandle( mapping );

        /* Classes 1 & 4 require PROCESS_QUERY_INFORMATION */
        status = NtQueryVirtualMemory( lim_proc, NULL, MemoryWorkingSetInformation, &ws, sizeof(ws), &ret_len );
        ok( status == STATUS_ACCESS_DENIED, "QUERY_LIMITED class 1 got %#lx\n", status );

        memset( &wsex, 0, sizeof(wsex) );
        wsex.VirtualAddress = base;
        status = NtQueryVirtualMemory( lim_proc, NULL, MemoryWorkingSetExInformation, &wsex, sizeof(wsex), &ret_len );
        ok( status == STATUS_ACCESS_DENIED, "QUERY_LIMITED class 4 got %#lx\n", status );

        CloseHandle( lim_proc );
    }

    /* 2. MemoryImageInformation (6) on MEM_FREE vs MEM_PRIVATE */
    memset( &img, 0xaa, sizeof(img) );
    ret_len = 0x1234;
    status = NtQueryVirtualMemory( NtCurrentProcess(), free_addr, MemoryImageInformation,
                                   &img, sizeof(img), &ret_len );
    ok( status == STATUS_INVALID_ADDRESS, "ImageInfo on MEM_FREE got %#lx\n", status );
    ok( ret_len == 0x1234, "ret_len modified on MEM_FREE: %#Ix\n", ret_len );

    memset( &img, 0xaa, sizeof(img) );
    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryImageInformation,
                                   &img, sizeof(img), &ret_len );
    ok( !status, "ImageInfo on MEM_PRIVATE got %#lx\n", status );
    ok( ret_len == sizeof(img), "got ret_len %#Ix\n", ret_len );
    ok( !img.ImageBase && !img.SizeOfImage && !img.ImageFlags, "expected zeroed ImageInfo\n" );

    /* 3. MemoryRegionInformation (3) vs MemoryRegionInformationEx (7) tiered sizes & RegionType */
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformation,
                                   &reg, FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize) - 4, &ret_len );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "class 3 too small got %#lx\n", status );

    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformation,
                                   &reg, FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize), &ret_len );
    ok( !status, "class 3 tier1 got %#lx\n", status );
    ok( ret_len == FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize), "class 3 tier1 len %#Ix\n", ret_len );
    ok( reg.RegionType == MEM_PRIVATE, "class 3 RegionType %#lx, expected MEM_PRIVATE\n", reg.RegionType );

    /* Class 7 requires at least PartitionId offset */
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformationEx,
                                   &reg, FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize), &ret_len );
    ok( status == STATUS_INFO_LENGTH_MISMATCH, "class 7 tier1 got %#lx\n", status );

    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformationEx,
                                   &reg, FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId), &ret_len );
    ok( !status, "class 7 tier2 got %#lx\n", status );
    ok( ret_len == FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId), "class 7 tier2 len %#Ix\n", ret_len );
    ok( reg.Private && !reg.MappedDataFile && !reg.MappedImage, "class 7 flags %#lx\n", reg.RegionType );

    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformationEx,
                                   &reg, FIELD_OFFSET(MEMORY_REGION_INFORMATION, NodePreference), &ret_len );
    ok( !status, "class 7 tier3 got %#lx\n", status );
    ok( ret_len == FIELD_OFFSET(MEMORY_REGION_INFORMATION, NodePreference), "class 7 tier3 len %#Ix\n", ret_len );

    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), base, MemoryRegionInformationEx,
                                   &reg, sizeof(reg), &ret_len );
    ok( !status, "class 7 full got %#lx\n", status );
    ok( ret_len == sizeof(reg), "class 7 full len %#Ix\n", ret_len );
    ok( reg.NodePreference == ~(ULONG_PTR)0 || reg.NodePreference == 0xffffffff,
        "got NodePreference %#Ix\n", reg.NodePreference );

    if (pQueryVirtualMemoryInformation)
    {
        memset( &reg, 0, sizeof(reg) );
        ret_len = 0;
        bret = pQueryVirtualMemoryInformation( NtCurrentProcess(), base, MemoryRegionInfo,
                                               &reg, sizeof(reg), &ret_len );
        ok( bret, "QueryVirtualMemoryInformation failed %lu\n", GetLastError() );
        ok( reg.Private, "QueryVirtualMemoryInformation expected Private=1, got %#lx\n", reg.RegionType );
    }

    /* 4. MemoryWorkingSetInformation (1) basic check & MM_* protection index */
    memset( &ws, 0, sizeof(ws) );
    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), NULL, MemoryWorkingSetInformation,
                                   &ws, sizeof(ws), &ret_len );
    ok( status == STATUS_SUCCESS || status == STATUS_INFO_LENGTH_MISMATCH, "class 1 got %#lx\n", status );
    ok( ws.NumberOfEntries > 0, "class 1 expected NumberOfEntries > 0\n" );
    if (ws.NumberOfEntries > 0)
    {
        SIZE_T ws_len = FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo) +
                        (ws.NumberOfEntries + 64) * sizeof(MEMORY_WORKING_SET_BLOCK);
        MEMORY_WORKING_SET_INFORMATION *ws_full = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, ws_len );
        if (ws_full)
        {
            status = NtQueryVirtualMemory( NtCurrentProcess(), NULL, MemoryWorkingSetInformation,
                                           ws_full, ws_len, &ret_len );
            if (!status)
            {
                ULONG_PTR target_page = (ULONG_PTR)base >> 12;
                ULONG_PTR j;
                for (j = 0; j < ws_full->NumberOfEntries; j++)
                {
                    if (ws_full->WorkingSetInfo[j].VirtualPage == target_page)
                    {
                        ok( ws_full->WorkingSetInfo[j].Protection == 4,
                            "expected MM_READWRITE (4), got %u\n", (unsigned)ws_full->WorkingSetInfo[j].Protection );
                        break;
                    }
                }
            }
            HeapFree( GetProcessHeap(), 0, ws_full );
        }
    }

    /* 5. MemoryMappedFilenameInformation (2) small-buffer & WoW64 no-underflow check */
    ret_len = 0x12345678;
    status = NtQueryVirtualMemory( NtCurrentProcess(), free_addr, MemoryMappedFilenameInformation,
                                   name_buf, sizeof(name_buf), &ret_len );
    ok( status == STATUS_INVALID_ADDRESS, "class 2 on MEM_FREE got %#lx\n", status );
    ok( ret_len != (SIZE_T)0xfffffff8 && ret_len == 0x12345678, "class 2 MEM_FREE ret_len %#Ix\n", ret_len );

    ret_len = 0;
    status = NtQueryVirtualMemory( NtCurrentProcess(), GetModuleHandleA("ntdll.dll"),
                                   MemoryMappedFilenameInformation, name_buf, sizeof(UNICODE_STRING), &ret_len );
    ok( status == STATUS_BUFFER_OVERFLOW, "class 2 small buf got %#lx\n", status );
    ok( ret_len > sizeof(UNICODE_STRING) && ret_len < sizeof(name_buf), "class 2 required len %#Ix\n", ret_len );

    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &base, &size, MEM_RELEASE );
}

static void test_section_extensions_and_queries(void)
{
    static const char testfile[] = "test_extend_sec.tmp";
    HANDLE file, mapping, ro_mapping;
    LARGE_INTEGER sec_size, new_size, file_size, offset;
    void *view = NULL;
    SIZE_T size, ret_len;
    ULONG_PTR orig_base, reloc_delta;
    ULONG old_prot;
    MEMORY_IMAGE_INFORMATION img;
    NTSTATUS status;

    /* 1. NtExtendSection */
    if (pNtExtendSection)
    {
        file = CreateFileA( testfile, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 );
        ok( file != INVALID_HANDLE_VALUE, "CreateFile failed %lu\n", GetLastError() );
        SetFilePointer( file, page_size, NULL, FILE_BEGIN );
        SetEndOfFile( file );

        sec_size.QuadPart = page_size;
        status = NtCreateSection( &mapping, SECTION_ALL_ACCESS, NULL, &sec_size,
                                  PAGE_READWRITE, SEC_COMMIT, file );
        ok( !status, "NtCreateSection failed %#lx\n", status );

        /* Extend from 0x1000 to 0x4000 */
        new_size.QuadPart = 4 * page_size;
        status = pNtExtendSection( mapping, &new_size );
        ok( !status, "NtExtendSection grow got %#lx\n", status );
        ok( new_size.QuadPart == 4 * page_size, "got new_size %#I64x\n", new_size.QuadPart );
        ok( GetFileSizeEx( file, &file_size ), "GetFileSizeEx failed\n" );
        ok( file_size.QuadPart == 4 * page_size, "got file_size %#I64x\n", file_size.QuadPart );

        /* Attempt shrink to 0x2000: succeeds and returns current 0x4000 */
        new_size.QuadPart = 2 * page_size;
        status = pNtExtendSection( mapping, &new_size );
        ok( !status, "NtExtendSection shrink got %#lx\n", status );
        ok( new_size.QuadPart == 4 * page_size, "shrink returned %#I64x\n", new_size.QuadPart );

        /* Missing SECTION_EXTEND_SIZE -> STATUS_ACCESS_DENIED */
        ok( DuplicateHandle( NtCurrentProcess(), mapping, NtCurrentProcess(), &ro_mapping,
                             SECTION_QUERY | SECTION_MAP_READ, FALSE, 0 ), "DuplicateHandle failed\n" );
        new_size.QuadPart = 8 * page_size;
        status = pNtExtendSection( ro_mapping, &new_size );
        ok( status == STATUS_ACCESS_DENIED, "NtExtendSection no access got %#lx\n", status );
        NtClose( ro_mapping );
        NtClose( mapping );
        CloseHandle( file );
        DeleteFileA( testfile );

        new_size.QuadPart = -1;
        status = pNtExtendSection( (HANDLE)(ULONG_PTR)0xdeadbeef, &new_size );
        ok( status == STATUS_INVALID_HANDLE, "NtExtendSection bad handle + neg size got %#lx\n", status );

        /* Pagefile-backed section -> STATUS_SECTION_NOT_EXTENDED */
        sec_size.QuadPart = page_size;
        status = NtCreateSection( &mapping, SECTION_ALL_ACCESS, NULL, &sec_size,
                                  PAGE_READWRITE, SEC_COMMIT, NULL );
        ok( !status, "NtCreateSection pagefile failed %#lx\n", status );
        new_size.QuadPart = 4 * page_size;
        status = pNtExtendSection( mapping, &new_size );
        ok( status == STATUS_SECTION_NOT_EXTENDED, "NtExtendSection pagefile got %#lx\n", status );
        NtClose( mapping );

        /* SEC_IMAGE section -> STATUS_SECTION_NOT_EXTENDED */
        file = CreateFileA( "c:\\windows\\system32\\kernel32.dll", GENERIC_READ, FILE_SHARE_READ,
                            NULL, OPEN_EXISTING, 0, 0 );
        ok( file != INVALID_HANDLE_VALUE, "open kernel32 failed\n" );
        status = NtCreateSection( &mapping, SECTION_ALL_ACCESS, NULL, NULL,
                                  PAGE_READONLY, SEC_IMAGE, file );
        ok( !status, "NtCreateSection image failed %#lx\n", status );
        new_size.QuadPart = 0x1000000;
        status = pNtExtendSection( mapping, &new_size );
        ok( status == STATUS_SECTION_NOT_EXTENDED, "NtExtendSection image got %#lx\n", status );

        /* 2. NtQuerySection classes 2, 3, and unknown 99 (WoW64 thunk lives in wow64/sync.c) */
        reloc_delta = 0xdeadbeef;
        ret_len = 0;
        status = NtQuerySection( mapping, SectionRelocationInformation, &reloc_delta, sizeof(reloc_delta), &ret_len );
        todo_wine_if( is_wow64 && status == STATUS_NOT_IMPLEMENTED )
        ok( status == STATUS_SUCCESS || status == STATUS_INVALID_INFO_CLASS, "QuerySection class 2 got %#lx\n", status );
        if (!status) ok( ret_len == sizeof(reloc_delta), "class 2 ret_len %#Ix\n", ret_len );

        orig_base = 0;
        ret_len = 0;
        status = NtQuerySection( mapping, SectionOriginalBaseInformation, &orig_base, sizeof(orig_base), &ret_len );
        todo_wine_if( is_wow64 && status == STATUS_NOT_IMPLEMENTED )
        ok( !status, "QuerySection class 3 got %#lx\n", status );
        if (!status)
        {
            ok( ret_len == sizeof(orig_base), "class 3 ret_len %#Ix\n", ret_len );
            ok( orig_base != 0, "expected non-zero original image base\n" );
        }

        status = NtQuerySection( mapping, 99, &orig_base, sizeof(orig_base), &ret_len );
        todo_wine_if( is_wow64 && status == STATUS_NOT_IMPLEMENTED )
        ok( status == STATUS_INVALID_INFO_CLASS, "QuerySection class 99 got %#lx\n", status );

        NtClose( mapping );

        /* 3. SEC_IMAGE_NO_EXECUTE */
        status = NtCreateSection( &mapping, SECTION_QUERY | SECTION_MAP_READ, NULL, NULL,
                                  PAGE_READONLY, SEC_IMAGE_NO_EXECUTE, file );
        ok( !status, "NtCreateSection(SEC_IMAGE_NO_EXECUTE) got %#lx\n", status );
        if (!status)
        {
            view = NULL;
            size = 0;
            offset.QuadPart = 0;
            status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                         ViewShare, 0, PAGE_READONLY );
            ok( status == STATUS_SUCCESS || status == STATUS_IMAGE_NOT_AT_BASE,
                "map SEC_IMAGE_NO_EXECUTE got %#lx\n", status );
            if (NT_SUCCESS(status))
            {
                memset( &img, 0, sizeof(img) );
                status = NtQueryVirtualMemory( NtCurrentProcess(), view, MemoryImageInformation,
                                               &img, sizeof(img), &ret_len );
                ok( !status, "ImageInfo got %#lx\n", status );
                ok( img.ImageNotExecutable, "expected ImageNotExecutable == 1\n" );

                offset.QuadPart = 0;
                size = page_size;
                {
                    void *prot_addr = view;
                    status = NtProtectVirtualMemory( NtCurrentProcess(), &prot_addr, &size,
                                                     PAGE_EXECUTE_READ, &old_prot );
                    ok( status == STATUS_SECTION_PROTECTION, "Protect NO_EXECUTE->RX got %#lx\n", status );
                }
                NtUnmapViewOfSection( NtCurrentProcess(), view );
            }
            NtClose( mapping );
        }
        CloseHandle( file );
    }

    /* 4. NtMapViewOfSection InheritDisposition & MEM_COMMIT + NtUnmapViewOfSectionEx flags */
    mapping = CreateFileMappingA( INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, page_size, NULL );
    ok( !!mapping, "CreateFileMapping failed\n" );

    view = NULL;
    size = page_size;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 0, 0, PAGE_READWRITE );
    ok( status == STATUS_INVALID_PARAMETER_8, "InheritDisposition=0 got %#lx\n", status );

    view = NULL;
    size = page_size;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 3, 0, PAGE_READWRITE );
    ok( status == STATUS_INVALID_PARAMETER_8, "InheritDisposition=3 got %#lx\n", status );

    view = NULL;
    size = page_size;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 ViewShare, MEM_COMMIT, PAGE_READWRITE );
    ok( status == STATUS_INVALID_PARAMETER_9, "AllocationType=MEM_COMMIT got %#lx\n", status );

    view = NULL;
    size = page_size;
    offset.QuadPart = 0;
    status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0, 0, &offset, &size,
                                 ViewShare, 0, PAGE_READONLY | PAGE_TARGETS_INVALID );
    ok( status == STATUS_INVALID_PAGE_PROTECTION, "MapView(RO|TARGETS_INVALID) got %#lx\n", status );

    if (is_win64)
    {
        view = NULL;
        size = page_size;
        offset.QuadPart = 0;
        status = NtMapViewOfSection( mapping, NtCurrentProcess(), &view, 0x3ff, 0, &offset, &size,
                                     ViewShare, 0, PAGE_READWRITE );
        ok( status == STATUS_INVALID_PARAMETER_4, "MapView(ZeroBits=0x3ff) got %#lx\n", status );
    }

    if (pNtUnmapViewOfSectionEx)
    {
        view = MapViewOfFile( mapping, FILE_MAP_READ, 0, 0, page_size );
        ok( !!view, "MapViewOfFile failed\n" );
        status = pNtUnmapViewOfSectionEx( NtCurrentProcess(), view, 0x100 );
        ok( status == STATUS_INVALID_PARAMETER_3, "UnmapViewEx bad flags got %#lx\n", status );
        status = pNtUnmapViewOfSectionEx( NtCurrentProcess(), view, 0 );
        ok( !status, "UnmapViewEx valid got %#lx\n", status );
    }
    CloseHandle( mapping );
}

static void test_vm_misc_conformance(void)
{
    static const char testfile[] = "test_flush_vm.tmp";
    const KUSER_SHARED_DATA *usd = (const KUSER_SHARED_DATA *)0x7ffe0000;
    HANDLE file, mapping;
    void *base = NULL, *addr, *view;
    char buf[32], dst[32];
    SIZE_T size, bytes;
    IO_STATUS_BLOCK iosb;
    MEMORY_RANGE_ENTRY range;
    ULONG prio, processed, old_prot, gran;
    CFG_CALL_TARGET_INFO cfg_target;
    CFG_CALL_TARGET_LIST_INFORMATION cfg_list;
    ULONG_PTR ww_count, awe_pages, pfn;
    void *ww_addrs[4];
    DWORD err;
    NTSTATUS status;

    /* 1. Zero-length NtReadVirtualMemory / NtWriteVirtualMemory short-circuit & invalid handle retlen */
    bytes = 0x12345678;
    status = NtReadVirtualMemory( (HANDLE)(ULONG_PTR)0xdeadbeef, NULL, buf, 0, &bytes );
    ok( !status, "zero-len NtReadVirtualMemory got %#lx\n", status );
    ok( bytes == 0, "zero-len read bytes %#Ix\n", bytes );

    bytes = 0x12345678;
    status = NtWriteVirtualMemory( (HANDLE)(ULONG_PTR)0xdeadbeef, NULL, buf, 0, &bytes );
    ok( !status, "zero-len NtWriteVirtualMemory got %#lx\n", status );
    ok( bytes == 0, "zero-len write bytes %#Ix\n", bytes );

    bytes = 0x12345678;
    status = NtReadVirtualMemory( (HANDLE)(ULONG_PTR)0xdeadbeef, buf, dst, sizeof(dst), &bytes );
    ok( status == STATUS_INVALID_HANDLE, "bad handle read got %#lx\n", status );
    ok( bytes == 0x12345678, "bad handle read overwrote bytes: %#Ix\n", bytes );

    bytes = 0x12345678;
    status = NtWriteVirtualMemory( (HANDLE)(ULONG_PTR)0xdeadbeef, dst, buf, sizeof(buf), &bytes );
    ok( status == STATUS_INVALID_HANDLE, "bad handle write got %#lx\n", status );
    ok( bytes == 0x12345678, "bad handle write overwrote bytes: %#Ix\n", bytes );

    /* Bad bytes_read / bytes_written pointer must return STATUS_ACCESS_VIOLATION, not crash */
    status = NtReadVirtualMemory( NtCurrentProcess(), buf, dst, sizeof(buf), (SIZE_T *)(ULONG_PTR)0x10 );
    ok( status == STATUS_ACCESS_VIOLATION, "read bad retlen ptr got %#lx\n", status );
    status = NtWriteVirtualMemory( NtCurrentProcess(), dst, buf, sizeof(buf), (SIZE_T *)(ULONG_PTR)0x10 );
    ok( status == STATUS_ACCESS_VIOLATION, "write bad retlen ptr got %#lx\n", status );

    if (pNtReadVirtualMemoryEx)
    {
        memset( buf, 0x5c, sizeof(buf) );
        memset( dst, 0, sizeof(dst) );
        bytes = 0;
        status = pNtReadVirtualMemoryEx( NtCurrentProcess(), buf, dst, sizeof(buf), &bytes, 0 );
        ok( !status, "NtReadVirtualMemoryEx got %#lx\n", status );
        ok( bytes == sizeof(buf) && !memcmp( buf, dst, sizeof(buf) ), "NtReadVirtualMemoryEx data mismatch\n" );

        status = pNtReadVirtualMemoryEx( NtCurrentProcess(), buf, dst, sizeof(buf), &bytes, 0xdead );
        ok( status == STATUS_INVALID_PARAMETER, "NtReadVirtualMemoryEx bad flags got %#lx\n", status );
    }

    /* 2. NtFlushVirtualMemory: NULL io, size==0 at non-zero offset, and WoW64 io32 copyback */
    file = CreateFileA( testfile, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "CreateFile failed\n" );
    SetFilePointer( file, 2 * page_size, NULL, FILE_BEGIN );
    SetEndOfFile( file );
    mapping = CreateFileMappingA( file, NULL, PAGE_READWRITE, 0, 2 * page_size, NULL );
    ok( !!mapping, "CreateFileMapping failed\n" );
    view = MapViewOfFile( mapping, FILE_MAP_WRITE, 0, 0, 2 * page_size );
    ok( !!view, "MapViewOfFile failed\n" );

    addr = view;
    size = page_size;
    status = NtFlushVirtualMemory( NtCurrentProcess(), (const void **)&addr, &size, NULL );
    ok( status == STATUS_ACCESS_VIOLATION, "Flush(io=NULL) got %#lx\n", status );

    addr = (char *)view + page_size;
    size = 0;
    iosb.Status = 0xdeadbeef;
    iosb.Information = 0xdeadbeef;
    status = NtFlushVirtualMemory( NtCurrentProcess(), (const void **)&addr, &size, &iosb );
    ok( !status, "Flush(offset=0x1000, size=0) got %#lx\n", status );
    ok( size == page_size, "Flush(size=0) returned size %#Ix, expected %#x\n", size, page_size );
    ok( iosb.Status == STATUS_SUCCESS, "Flush iosb.Status = %#lx (expected 0)\n", iosb.Status );

    UnmapViewOfFile( view );
    CloseHandle( mapping );
    CloseHandle( file );
    DeleteFileA( testfile );

    /* 3. NtLockVirtualMemory MapType validation */
    size = 2 * page_size;
    status = NtAllocateVirtualMemory( NtCurrentProcess(), &base, 0, &size,
                                      MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE );
    ok( !status, "alloc failed %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtLockVirtualMemory( NtCurrentProcess(), &addr, &size, 0 );
    ok( status == STATUS_INVALID_PARAMETER, "Lock(MapType=0) got %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtLockVirtualMemory( NtCurrentProcess(), &addr, &size, 4 );
    ok( status == STATUS_INVALID_PARAMETER, "Lock(MapType=4) got %#lx\n", status );

    addr = base;
    size = page_size;
    status = NtLockVirtualMemory( NtCurrentProcess(), &addr, &size, 2 );
    ok( status == STATUS_PRIVILEGE_NOT_HELD || status == STATUS_SUCCESS, "Lock(MapType=2) got %#lx\n", status );
    if (!status) NtUnlockVirtualMemory( NtCurrentProcess(), &addr, &size, 2 );

    /* 4. NtGetWriteWatch / NtResetWriteWatch invalid handle & flags */
    ww_count = ARRAY_SIZE(ww_addrs);
    status = NtGetWriteWatch( (HANDLE)(ULONG_PTR)0xdeadbeef, 0, base, page_size, ww_addrs, &ww_count, &gran );
    ok( status == STATUS_INVALID_HANDLE, "GetWriteWatch bad handle got %#lx\n", status );

    ww_count = ARRAY_SIZE(ww_addrs);
    status = NtGetWriteWatch( NtCurrentProcess(), 2, base, page_size, ww_addrs, &ww_count, &gran );
    ok( status == STATUS_INVALID_PARAMETER_2, "GetWriteWatch flags=2 got %#lx\n", status );

    status = NtResetWriteWatch( (HANDLE)(ULONG_PTR)0xdeadbeef, base, page_size );
    ok( status == STATUS_INVALID_HANDLE, "ResetWriteWatch bad handle got %#lx\n", status );

    /* Wrapping count in NtGetWriteWatch must return STATUS_ACCESS_VIOLATION */
    ww_count = (~(ULONG_PTR)0 / sizeof(void *)) + 2;
    status = NtGetWriteWatch( NtCurrentProcess(), 0, base, page_size, ww_addrs, &ww_count, &gran );
    ok( status == STATUS_ACCESS_VIOLATION, "GetWriteWatch wrap count got %#lx\n", status );

    /* 5. NtSetInformationVirtualMemory classes 1, 2, 7 (native & WoW64) */
    if (pNtSetInformationVirtualMemory)
    {
        range.VirtualAddress = base;
        range.NumberOfBytes = page_size;

        prio = 5;
        status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPagePriorityInformation,
                                                 1, &range, &prio, sizeof(prio) );
        ok( !status, "VmPagePriorityInformation(5) got %#lx\n", status );

        prio = 0;
        status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPagePriorityInformation,
                                                 1, &range, &prio, sizeof(prio) );
        ok( status == STATUS_INVALID_PARAMETER, "VmPagePriorityInformation(0) got %#lx\n", status );

        prio = 6;
        status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmPagePriorityInformation,
                                                 1, &range, &prio, sizeof(prio) );
        ok( status == STATUS_INVALID_PARAMETER, "VmPagePriorityInformation(6) got %#lx\n", status );

        processed = 0xdeadbeef;
        cfg_target.Offset = 0;
        cfg_target.Flags = CFG_CALL_TARGET_VALID;
        memset( &cfg_list, 0, sizeof(cfg_list) );
        cfg_list.NumberOfEntries = 1;
        cfg_list.NumberOfEntriesProcessed = &processed;
        cfg_list.CallTargetInfo = &cfg_target;
        status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmCfgCallTargetInformation,
                                                 1, &range, &cfg_list, sizeof(cfg_list) );
        ok( !status || status == STATUS_NOT_SUPPORTED, "VmCfgCallTargetInformation got %#lx\n", status );
        if (!status) ok( processed == 1, "CFG processed = %lu\n", processed );

        status = pNtSetInformationVirtualMemory( NtCurrentProcess(), VmRemoveFromWorkingSetInformation,
                                                 1, &range, NULL, 0 );
        ok( !status, "VmRemoveFromWorkingSetInformation got %#lx\n", status );
    }

    /* 6. OfferVirtualMemory / ReclaimVirtualMemory / DiscardVirtualMemory */
    if (pOfferVirtualMemory && pReclaimVirtualMemory && pDiscardVirtualMemory)
    {
        err = pOfferVirtualMemory( (char *)base + 1, page_size, VmOfferPriorityNormal );
        ok( err == ERROR_INVALID_PARAMETER, "Offer unaligned addr got %lu\n", err );
        err = pOfferVirtualMemory( base, page_size + 1, VmOfferPriorityNormal );
        ok( err == ERROR_INVALID_PARAMETER, "Offer unaligned size got %lu\n", err );
        err = pOfferVirtualMemory( base, page_size, 0 );
        ok( err == ERROR_INVALID_PARAMETER, "Offer bad priority got %lu\n", err );

        err = pReclaimVirtualMemory( base, page_size );
        ok( err == ERROR_INVALID_PARAMETER || err == ERROR_INVALID_ADDRESS,
            "Reclaim non-offered RW got %lu\n", err );

        err = pOfferVirtualMemory( base, page_size, VmOfferPriorityNormal );
        ok( !err, "Offer valid got %lu\n", err );
        err = pReclaimVirtualMemory( base, page_size );
        ok( !err || err == ERROR_BUSY, "Reclaim offered got %lu\n", err );

        err = pDiscardVirtualMemory( (char *)base + 1, page_size );
        ok( err == ERROR_INVALID_PARAMETER, "Discard unaligned got %lu\n", err );
        err = pDiscardVirtualMemory( base, page_size );
        ok( !err, "Discard valid got %lu\n", err );
    }

    size = 0;
    NtFreeVirtualMemory( NtCurrentProcess(), &base, &size, MEM_RELEASE );

    /* 7. KUSER_SHARED_DATA immutability and populated fields */
    addr = (void *)0x7ffe0000;
    size = page_size;
    status = NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &old_prot );
    ok( status == STATUS_CONFLICTING_ADDRESSES || status == STATUS_ACCESS_DENIED,
        "Protect KUSER_SHARED_DATA got %#lx\n", status );

    addr = (void *)0x7ffe0000;
    size = 0;
    status = NtFreeVirtualMemory( NtCurrentProcess(), &addr, &size, MEM_RELEASE );
    ok( status == STATUS_MEMORY_NOT_ALLOCATED || status == STATUS_INVALID_PARAMETER,
        "Free KUSER_SHARED_DATA got %#lx\n", status );

    ok( usd->QpcFrequency != 0, "KUSER_SHARED_DATA.QpcFrequency == 0\n" );
    ok( usd->Cookie != 0, "KUSER_SHARED_DATA.Cookie == 0\n" );
    ok( usd->BootId >= 1, "KUSER_SHARED_DATA.BootId == %lu\n", usd->BootId );
    ok( usd->UnparkedProcessorCount == usd->ActiveProcessorCount,
        "UnparkedProcessorCount %u != ActiveProcessorCount %lu\n",
        usd->UnparkedProcessorCount, usd->ActiveProcessorCount );
    ok( usd->ImageNumberLow != 0, "KUSER_SHARED_DATA.ImageNumberLow == 0\n" );

    /* 8. AWE syscall validation */
    if (pNtAllocateUserPhysicalPages && pNtFreeUserPhysicalPages && pNtMapUserPhysicalPages)
    {
        awe_pages = 0;
        pfn = 0;
        status = pNtAllocateUserPhysicalPages( NtCurrentProcess(), &awe_pages, &pfn );
        ok( status == STATUS_INVALID_PARAMETER, "AllocAWE(0) got %#lx\n", status );

        awe_pages = 1;
        pfn = 0xdead;
        status = pNtFreeUserPhysicalPages( NtCurrentProcess(), &awe_pages, &pfn );
        ok( status == STATUS_INVALID_PARAMETER_1, "FreeAWE without pool got %#lx\n", status );
        ok( awe_pages == 0, "FreeAWE did not zero *NumberOfPages: %#Ix\n", awe_pages );

        status = pNtMapUserPhysicalPages( NULL, 0, NULL );
        ok( status == STATUS_INVALID_PARAMETER, "MapAWE(0) got %#lx\n", status );

        if (pNtAllocateUserPhysicalPagesEx)
        {
            MEM_EXTENDED_PARAMETER ext;
            memset( &ext, 0, sizeof(ext) );
            ext.Type = MemExtendedParameterAddressRequirements;
            ext.Pointer = (void *)(ULONG_PTR)0x10;
            awe_pages = 1;
            pfn = 0;
            status = pNtAllocateUserPhysicalPagesEx( NtCurrentProcess(), &awe_pages, &pfn, &ext, 1 );
            ok( status == STATUS_INVALID_PARAMETER, "AllocAWEEx bad ext got %#lx\n", status );
        }

        if (!is_win64)
        {
            status = pNtMapUserPhysicalPages( NULL, 0x200000, &pfn );
            ok( status == STATUS_INVALID_PARAMETER, "MapAWE huge 32-bit count got %#lx\n", status );
        }

        if (pNtMapUserPhysicalPagesScatter)
        {
            status = pNtMapUserPhysicalPagesScatter( NULL, 0, NULL );
            ok( status == STATUS_INVALID_PARAMETER, "MapAWEScatter(0) got %#lx\n", status );
        }
    }
}

START_TEST(virtual)
{
    HMODULE mod;

    int argc;
    char **argv;
    argc = winetest_get_mainargs(&argv);

    if (argc >= 3)
    {
        if (!strcmp(argv[2], "sleep"))
        {
            Sleep(5000); /* spawned process runs for at most 5 seconds */
            return;
        }
        return;
    }

    mod = GetModuleHandleA("kernel32.dll");
    pIsWow64Process = (void *)GetProcAddress(mod, "IsWow64Process");
    pGetEnabledXStateFeatures = (void *)GetProcAddress(mod, "GetEnabledXStateFeatures");
    mod = GetModuleHandleA("kernelbase.dll");
    if (mod)
    {
        pOfferVirtualMemory = (void *)GetProcAddress(mod, "OfferVirtualMemory");
        pReclaimVirtualMemory = (void *)GetProcAddress(mod, "ReclaimVirtualMemory");
        pDiscardVirtualMemory = (void *)GetProcAddress(mod, "DiscardVirtualMemory");
        pQueryVirtualMemoryInformation = (void *)GetProcAddress(mod, "QueryVirtualMemoryInformation");
    }
    mod = GetModuleHandleA("ntdll.dll");
    pRtlCreateUserStack = (void *)GetProcAddress(mod, "RtlCreateUserStack");
    pRtlCreateUserThread = (void *)GetProcAddress(mod, "RtlCreateUserThread");
    pRtlFreeUserStack = (void *)GetProcAddress(mod, "RtlFreeUserStack");
    pRtlFindExportedRoutineByName = (void *)GetProcAddress(mod, "RtlFindExportedRoutineByName");
    pRtlGetEnabledExtendedFeatures = (void *)GetProcAddress(mod, "RtlGetEnabledExtendedFeatures");
    pNtAllocateVirtualMemoryEx = (void *)GetProcAddress(mod, "NtAllocateVirtualMemoryEx");
    pNtMapViewOfSectionEx = (void *)GetProcAddress(mod, "NtMapViewOfSectionEx");
    pNtSetInformationVirtualMemory = (void *)GetProcAddress(mod, "NtSetInformationVirtualMemory");
    pNtExtendSection = (void *)GetProcAddress(mod, "NtExtendSection");
    pNtUnmapViewOfSectionEx = (void *)GetProcAddress(mod, "NtUnmapViewOfSectionEx");
    pNtReadVirtualMemoryEx = (void *)GetProcAddress(mod, "NtReadVirtualMemoryEx");
    pNtAllocateUserPhysicalPages = (void *)GetProcAddress(mod, "NtAllocateUserPhysicalPages");
    pNtAllocateUserPhysicalPagesEx = (void *)GetProcAddress(mod, "NtAllocateUserPhysicalPagesEx");
    pNtFreeUserPhysicalPages = (void *)GetProcAddress(mod, "NtFreeUserPhysicalPages");
    pNtMapUserPhysicalPages = (void *)GetProcAddress(mod, "NtMapUserPhysicalPages");
    pNtMapUserPhysicalPagesScatter = (void *)GetProcAddress(mod, "NtMapUserPhysicalPagesScatter");

#ifndef __aarch64__
    pRtlGetNativeSystemInformation = (void *)GetProcAddress(mod, "RtlGetNativeSystemInformation");
#endif
#ifdef __x86_64__
    pRtlIsEcCode = (void *)GetProcAddress(mod, "RtlIsEcCode");
#endif

    NtQuerySystemInformation(SystemBasicInformation, &sbi, sizeof(sbi), NULL);
    trace("system page size %#lx\n", sbi.PageSize);
    page_size = sbi.PageSize;
    if (!pIsWow64Process || !pIsWow64Process(NtCurrentProcess(), &is_wow64)) is_wow64 = FALSE;
    if (is_wow64)
    {
        TEB64 *teb64 = ULongToPtr( NtCurrentTeb()->GdiBatchCount );
        if (teb64)
        {
            PEB64 *peb64 = ULongToPtr(teb64->Peb);
            old_wow64 = !peb64->LdrData;
        }
    }

    test_NtAllocateVirtualMemory();
    test_NtAllocateVirtualMemoryEx();
    test_NtAllocateVirtualMemoryEx_address_requirements();
    test_NtFreeVirtualMemory();
    test_NtProtectVirtualMemory();
    test_RtlCreateUserStack();
    test_NtMapViewOfSection();
    test_NtMapViewOfSectionEx();
    test_prefetch();
    test_user_shared_data();
    test_syscalls();
    test_invalid_syscalls();
    test_syscall_numbers();
    test_syscall_abi();
    test_query_region_information();
    test_query_image_information();
    test_exec_memory_writes();
    test_protection_validation_matrix();
    test_mem_reset_and_undo();
    test_zerobits_and_extparams_edge_cases();
    test_free_protect_precedence();
    test_query_virtual_memory_classes();
    test_section_extensions_and_queries();
    test_vm_misc_conformance();
}
