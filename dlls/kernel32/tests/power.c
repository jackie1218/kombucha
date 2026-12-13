/*
 * Unit tests for power management functions
 *
 * Copyright (c) 2019 Alex Henrie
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

#include "wine/test.h"

void test_GetSystemPowerStatus(void)
{
    SYSTEM_POWER_STATUS ps;
    BOOL ret;
    BYTE capacity_flags, expected_capacity_flags;

    if (0) /* crashes */
        GetSystemPowerStatus(NULL);

    memset(&ps, 0x23, sizeof(ps));
    ret = GetSystemPowerStatus(&ps);
    ok(ret == TRUE, "expected TRUE\n");

    if (ps.BatteryFlag == BATTERY_FLAG_UNKNOWN)
    {
        skip("GetSystemPowerStatus not implemented or not working\n");
        return;
    }
    else if (ps.BatteryFlag != BATTERY_FLAG_NO_BATTERY)
    {
        trace("battery detected\n");
        expected_capacity_flags = 0;
        if (ps.BatteryLifePercent > 66)
            expected_capacity_flags |= BATTERY_FLAG_HIGH;
        if (ps.BatteryLifePercent < 33)
            expected_capacity_flags |= BATTERY_FLAG_LOW;
        if (ps.BatteryLifePercent < 5)
            expected_capacity_flags |= BATTERY_FLAG_CRITICAL;
        capacity_flags = (ps.BatteryFlag & ~BATTERY_FLAG_CHARGING);
        ok(capacity_flags == expected_capacity_flags,
           "expected %u%%-charged battery to have capacity flags 0x%02x, got 0x%02x\n",
           ps.BatteryLifePercent, expected_capacity_flags, capacity_flags);
        ok(ps.BatteryLifeTime <= ps.BatteryFullLifeTime,
           "expected BatteryLifeTime %lu to be less than or equal to BatteryFullLifeTime %lu\n",
           ps.BatteryLifeTime, ps.BatteryFullLifeTime);
        if (ps.BatteryFlag & BATTERY_FLAG_CHARGING)
        {
            ok(ps.BatteryLifeTime == BATTERY_LIFE_UNKNOWN,
               "expected BatteryLifeTime to be -1 when charging, got %lu\n", ps.BatteryLifeTime);
            ok(ps.BatteryFullLifeTime == BATTERY_LIFE_UNKNOWN,
               "expected BatteryFullLifeTime to be -1 when charging, got %lu\n", ps.BatteryFullLifeTime);
        }
    }
    else
    {
        trace("no battery detected\n");
        ok(ps.ACLineStatus == AC_LINE_ONLINE,
           "expected ACLineStatus to be 1, got %u\n", ps.ACLineStatus);
        ok(ps.BatteryLifePercent == BATTERY_PERCENTAGE_UNKNOWN,
           "expected BatteryLifePercent to be -1, got %u\n", ps.BatteryLifePercent);
        ok(ps.BatteryLifeTime == BATTERY_LIFE_UNKNOWN,
           "expected BatteryLifeTime to be -1, got %lu\n", ps.BatteryLifeTime);
        ok(ps.BatteryFullLifeTime == BATTERY_LIFE_UNKNOWN,
           "expected BatteryFullLifeTime to be -1, got %lu\n", ps.BatteryFullLifeTime);
    }
}

static void test_new_kernel32_apis(void)
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    HRESULT (WINAPI *pGetSystemPowerStatus2)(SYSTEM_POWER_STATUS *);
    BOOL (WINAPI *pIsNativeVhdBoot)(PBOOL);
    BOOL (WINAPI *pOOBEComplete)(PBOOL);
    BOOL (WINAPI *pCancelDeviceWakeupRequest)(HANDLE);
    BOOL (WINAPI *pIsCalendarLeapYear)(DWORD, UINT, UINT);
    BOOL (WINAPI *pIsCalendarLeapDay)(DWORD, UINT, UINT, UINT, UINT);
    BOOL (WINAPI *pGetCalendarDaysInMonth)(DWORD, UINT, UINT, UINT);
    PLARGE_INTEGER (WINAPI *pBaseFormatTimeOut)(PLARGE_INTEGER, DWORD);
    ATOM (WINAPI *pGlobalAddAtomExW)(LPCWSTR, DWORD);
    SYSTEM_POWER_STATUS sps;
    BOOL flag = FALSE;
    LARGE_INTEGER li;
    ATOM atom;

    pGetSystemPowerStatus2 = (void *)GetProcAddress(k32, "GetSystemPowerStatus2");
    pIsNativeVhdBoot = (void *)GetProcAddress(k32, "IsNativeVhdBoot");
    pOOBEComplete = (void *)GetProcAddress(k32, "OOBEComplete");
    pCancelDeviceWakeupRequest = (void *)GetProcAddress(k32, "CancelDeviceWakeupRequest");
    pIsCalendarLeapYear = (void *)GetProcAddress(k32, "IsCalendarLeapYear");
    pIsCalendarLeapDay = (void *)GetProcAddress(k32, "IsCalendarLeapDay");
    pGetCalendarDaysInMonth = (void *)GetProcAddress(k32, "GetCalendarDaysInMonth");
    pBaseFormatTimeOut = (void *)GetProcAddress(k32, "BaseFormatTimeOut");
    pGlobalAddAtomExW = (void *)GetProcAddress(k32, "GlobalAddAtomExW");

    if (pGetSystemPowerStatus2)
    {
        ok(pGetSystemPowerStatus2(NULL) == E_POINTER, "expected E_POINTER\n");
        ok(pGetSystemPowerStatus2(&sps) == S_OK, "GetSystemPowerStatus2 failed\n");
    }
    if (pIsNativeVhdBoot)
    {
        flag = TRUE;
        ok(pIsNativeVhdBoot(&flag) && !flag, "IsNativeVhdBoot failed\n");
    }
    if (pOOBEComplete)
    {
        flag = FALSE;
        ok(pOOBEComplete(&flag) && flag, "OOBEComplete failed\n");
    }
    if (pCancelDeviceWakeupRequest)
    {
        SetLastError(0xdeadbeef);
        ok(!pCancelDeviceWakeupRequest(NULL), "expected FALSE\n");
        ok(GetLastError() == ERROR_CALL_NOT_IMPLEMENTED, "got %lu\n", GetLastError());
    }
    if (pIsCalendarLeapYear && pIsCalendarLeapDay && pGetCalendarDaysInMonth)
    {
        ok(pIsCalendarLeapYear(1, 2024, 1), "2024 should be leap year\n");
        ok(!pIsCalendarLeapYear(1, 2023, 1), "2023 should not be leap year\n");
        ok(pIsCalendarLeapDay(1, 2024, 2, 29, 1), "2024-02-29 should be leap day\n");
        ok(pGetCalendarDaysInMonth(1, 2, 2024, 1) == 29, "Feb 2024 should have 29 days\n");
        ok(pGetCalendarDaysInMonth(1, 2, 2023, 1) == 28, "Feb 2023 should have 28 days\n");
    }
    if (pBaseFormatTimeOut)
    {
        ok(pBaseFormatTimeOut(&li, INFINITE) == NULL, "INFINITE should return NULL\n");
        ok(pBaseFormatTimeOut(&li, 100) == &li && li.QuadPart == -1000000, "100ms timeout mismatch\n");
    }
    if (pGlobalAddAtomExW)
    {
        atom = pGlobalAddAtomExW(L"KombuchaTestAtomEx", 0);
        ok(atom != 0, "GlobalAddAtomExW failed\n");
        if (atom) GlobalDeleteAtom(atom);
    }
}

START_TEST(power)
{
    test_GetSystemPowerStatus();
    test_new_kernel32_apis();
}
