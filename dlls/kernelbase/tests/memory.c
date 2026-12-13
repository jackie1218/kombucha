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

#include "wine/test.h"

static UINT WINAPI (WINAPI *pEnumSystemFirmwareTables)(DWORD provider, void *buffer, DWORD size);

static void test_enum_system_firmware_tables(void)
{
    UINT res;
    DWORD err;

    if (!pEnumSystemFirmwareTables)
    {
        win_skip("Function EnumSystemFirmwareTables not available, skipping.\n");
        return;
    }

    /* Applications may use e.g. 'ACPI', which we currently don't support.
     * We should at the very least return valid error codes for it.
     * Test with a definitely-invalid provider so it also fails on real Windows. */
    SetLastError(0xdeadbeef);
    res = pEnumSystemFirmwareTables(~0u, NULL, 0);
    err = GetLastError();
    ok(res == 0, "Unexpected firmware table count for invalid provider: %d\n", res);
    ok(err == ERROR_INVALID_FUNCTION, "Unexpected error for invalid provider: %ld\n", err);
}

static void test_new_kernelbase_process_memory_apis(HMODULE hmod)
{
    LPVOID (WINAPI *pTlsGetValue2)(DWORD);
    PVOID (WINAPI *pFlsGetValue2)(ULONG);
    BOOL (WINAPI *pIsProcessCritical)(HANDLE, PBOOL);
    HRESULT (WINAPI *pIsWow64GuestMachineSupported)(USHORT, BOOL *);
    BOOL (WINAPI *pGetMemoryErrorHandlingCapabilities)(PULONG);
    DWORD (WINAPI *pPssWalkMarkerCreate)(const void *, HANDLE *);
    DWORD (WINAPI *pPssWalkMarkerFree)(HANDLE);
    DWORD (WINAPI *pPssWalkMarkerGetPosition)(HANDLE, ULONG_PTR *);
    DWORD (WINAPI *pPssWalkMarkerSetPosition)(HANDLE, ULONG_PTR);
    DWORD (WINAPI *pPssWalkMarkerSeekToBeginning)(HANDLE);
    DWORD idx, err;
    void *val;
    BOOL bval = TRUE;
    ULONG caps = 0xdeadbeef;
    HANDLE marker = NULL;
    ULONG_PTR pos = 0;
    HRESULT hr;

    pTlsGetValue2 = (void *)GetProcAddress(hmod, "TlsGetValue2");
    pFlsGetValue2 = (void *)GetProcAddress(hmod, "FlsGetValue2");
    pIsProcessCritical = (void *)GetProcAddress(hmod, "IsProcessCritical");
    pIsWow64GuestMachineSupported = (void *)GetProcAddress(hmod, "IsWow64GuestMachineSupported");
    pGetMemoryErrorHandlingCapabilities = (void *)GetProcAddress(hmod, "GetMemoryErrorHandlingCapabilities");
    pPssWalkMarkerCreate = (void *)GetProcAddress(hmod, "PssWalkMarkerCreate");
    pPssWalkMarkerFree = (void *)GetProcAddress(hmod, "PssWalkMarkerFree");
    pPssWalkMarkerGetPosition = (void *)GetProcAddress(hmod, "PssWalkMarkerGetPosition");
    pPssWalkMarkerSetPosition = (void *)GetProcAddress(hmod, "PssWalkMarkerSetPosition");
    pPssWalkMarkerSeekToBeginning = (void *)GetProcAddress(hmod, "PssWalkMarkerSeekToBeginning");

    if (pTlsGetValue2)
    {
        idx = TlsAlloc();
        ok(idx != TLS_OUT_OF_INDEXES, "TlsAlloc failed\n");
        ok(TlsSetValue(idx, (void *)0x1234), "TlsSetValue failed\n");
        SetLastError(0xdeadbeef);
        val = pTlsGetValue2(idx);
        ok(val == (void *)0x1234, "got %p\n", val);
        ok(GetLastError() == 0xdeadbeef, "TlsGetValue2 modified LastError: %lu\n", GetLastError());
        TlsFree(idx);
    }

    if (pFlsGetValue2)
    {
        idx = FlsAlloc(NULL);
        ok(idx != FLS_OUT_OF_INDEXES, "FlsAlloc failed\n");
        ok(FlsSetValue(idx, (void *)0x5678), "FlsSetValue failed\n");
        SetLastError(0xdeadbeef);
        val = pFlsGetValue2(idx);
        ok(val == (void *)0x5678, "got %p\n", val);
        ok(GetLastError() == 0xdeadbeef, "FlsGetValue2 modified LastError: %lu\n", GetLastError());
        FlsFree(idx);
    }

    if (pIsProcessCritical)
    {
        ok(pIsProcessCritical(GetCurrentProcess(), &bval), "IsProcessCritical failed: %lu\n", GetLastError());
        ok(!bval, "expected current process not critical\n");
    }

    if (pIsWow64GuestMachineSupported)
    {
        hr = pIsWow64GuestMachineSupported(IMAGE_FILE_MACHINE_I386, &bval);
        ok(hr == S_OK, "got hr %#lx\n", hr);
    }

    if (pGetMemoryErrorHandlingCapabilities)
    {
        ok(pGetMemoryErrorHandlingCapabilities(&caps), "GetMemoryErrorHandlingCapabilities failed\n");
        ok(caps == 0, "got caps %#lx\n", caps);
    }

    if (pPssWalkMarkerCreate && pPssWalkMarkerFree && pPssWalkMarkerGetPosition &&
        pPssWalkMarkerSetPosition && pPssWalkMarkerSeekToBeginning)
    {
        err = pPssWalkMarkerCreate(NULL, &marker);
        ok(err == ERROR_SUCCESS && marker != NULL, "PssWalkMarkerCreate got %lu\n", err);
        err = pPssWalkMarkerSetPosition(marker, 42);
        ok(err == ERROR_SUCCESS, "SetPosition got %lu\n", err);
        err = pPssWalkMarkerGetPosition(marker, &pos);
        ok(err == ERROR_SUCCESS && pos == 42, "GetPosition got %lu, pos %lu\n", err, (unsigned long)pos);
        err = pPssWalkMarkerSeekToBeginning(marker);
        ok(err == ERROR_SUCCESS, "SeekToBeginning got %lu\n", err);
        err = pPssWalkMarkerGetPosition(marker, &pos);
        ok(err == ERROR_SUCCESS && pos == 0, "GetPosition after seek got %lu, pos %lu\n", err, (unsigned long)pos);
        err = pPssWalkMarkerFree(marker);
        ok(err == ERROR_SUCCESS, "Free got %lu\n", err);
    }
}

START_TEST(memory)
{
    HMODULE hmod;

    hmod = LoadLibraryA("kernelbase.dll");
    pEnumSystemFirmwareTables = (void *)GetProcAddress(hmod, "EnumSystemFirmwareTables");

    test_enum_system_firmware_tables();
    test_new_kernelbase_process_memory_apis(hmod);
}
