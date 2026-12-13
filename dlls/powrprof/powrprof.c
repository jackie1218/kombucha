/*
 * Copyright (C) 2005 Benjamin Cutler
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winreg.h"
#include "winternl.h"
#include "powersetting.h"
#include "powrprof.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(powrprof);

/* Notes to implementors:
 * #1: The native implementation of these functions attempted to read in
 * registry entries that I was unable to locate on any of the Windows
 * machines I checked, but I only had desktops available, so maybe
 * laptop users will have better luck. They return FNF errors because
 * that's what the native DLL was returning during my tests.
 * #2: These functions call NtPowerInformation but I don't know what they
 * do with the results, and NtPowerInformation doesn't do much in WINE yet
 * anyway.
 * #3: Since I can't get several other functions working (see note #1),
 * implementing these functions is going to have to wait until somebody can
 * cobble together some sane test input. */

static const WCHAR szPowerCfgSubKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Controls Folder\\PowerCfg";
static HANDLE PPRegSemaphore = NULL;

NTSTATUS WINAPI CallNtPowerInformation(
	POWER_INFORMATION_LEVEL InformationLevel,
	PVOID lpInputBuffer, ULONG nInputBufferSize,
	PVOID lpOutputBuffer, ULONG nOutputBufferSize)
{
   return NtPowerInformation(InformationLevel, lpInputBuffer,
      nInputBufferSize, lpOutputBuffer, nOutputBufferSize);
}

BOOLEAN WINAPI CanUserWritePwrScheme(VOID)
{
   HKEY hKey = NULL;
   LONG r;
   BOOLEAN bSuccess = TRUE;

   TRACE("()\n");

   r = RegOpenKeyExW(HKEY_LOCAL_MACHINE, szPowerCfgSubKey, 0, KEY_READ | KEY_WRITE, &hKey);

   if (r != ERROR_SUCCESS) {
      TRACE("RegOpenKeyEx failed: %ld\n", r);
      bSuccess = FALSE;
   }

   SetLastError(r);
   RegCloseKey(hKey);
   return bSuccess;
}

BOOLEAN WINAPI DeletePwrScheme(UINT uiIndex)
{
   /* FIXME: See note #1 */
   FIXME("(%d) stub!\n", uiIndex);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI EnumPwrSchemes(PWRSCHEMESENUMPROC lpfnPwrSchemesEnumProc,
			LPARAM lParam)
{
   /* FIXME: See note #1 */
   FIXME("(%p, %Id) stub!\n", lpfnPwrSchemesEnumProc, lParam);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI GetActivePwrScheme(PUINT puiID)
{
   /* FIXME: See note #1 */
   FIXME("(%p) stub!\n", puiID);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI GetCurrentPowerPolicies(
	PGLOBAL_POWER_POLICY pGlobalPowerPolicy,
	PPOWER_POLICY pPowerPolicy)
{
   /* FIXME: See note #2 */
   SYSTEM_POWER_POLICY ACPower, DCPower;

   FIXME("(%p, %p) stub!\n", pGlobalPowerPolicy, pPowerPolicy);

   NtPowerInformation(SystemPowerPolicyAc, 0, 0, &ACPower, sizeof(SYSTEM_POWER_POLICY));
   NtPowerInformation(SystemPowerPolicyDc, 0, 0, &DCPower, sizeof(SYSTEM_POWER_POLICY));

   return FALSE;
}

BOOLEAN WINAPI GetPwrCapabilities(
	PSYSTEM_POWER_CAPABILITIES lpSystemPowerCapabilities)
{
   NTSTATUS r;

   TRACE("(%p)\n", lpSystemPowerCapabilities);

   r = NtPowerInformation(SystemPowerCapabilities, 0, 0, lpSystemPowerCapabilities, sizeof(SYSTEM_POWER_CAPABILITIES));

   SetLastError(RtlNtStatusToDosError(r));

   return r == STATUS_SUCCESS;
}

BOOLEAN WINAPI GetPwrDiskSpindownRange(PUINT RangeMax, PUINT RangeMin)
{
   HKEY hKey;
   BYTE lpValue[40];
   LONG r;
   DWORD cbValue = sizeof(lpValue);

   TRACE("(%p, %p)\n", RangeMax, RangeMin);

   if (RangeMax == NULL || RangeMin == NULL) {
      SetLastError(ERROR_INVALID_PARAMETER);
      return FALSE;
   }

   SetLastError(ERROR_SUCCESS);

   WaitForSingleObject(PPRegSemaphore, INFINITE);

   r = RegOpenKeyExW(HKEY_LOCAL_MACHINE, szPowerCfgSubKey, 0, KEY_READ, &hKey);
   if (r != ERROR_SUCCESS) {
      TRACE("RegOpenKeyEx failed: %ld\n", r);
      TRACE("Using defaults: 3600, 3\n");
      *RangeMax = 3600;
      *RangeMin = 3;
      ReleaseSemaphore(PPRegSemaphore, 1, NULL);
      return TRUE;
   }

   r = RegQueryValueExW(hKey, L"DiskSpindownMax", 0, 0, lpValue, &cbValue);
   if (r != ERROR_SUCCESS) {
      TRACE("Couldn't open DiskSpinDownMax: %ld\n", r);
      TRACE("Using default: 3600\n");
      *RangeMax = 3600;
   } else {
      *RangeMax = wcstol((LPCWSTR)lpValue, NULL, 10);
   }

   cbValue = sizeof(lpValue);

   r = RegQueryValueExW(hKey, L"DiskSpindownMin", 0, 0, lpValue, &cbValue);
   if (r != ERROR_SUCCESS) {
      TRACE("Couldn't open DiskSpinDownMin: %ld\n", r);
      TRACE("Using default: 3\n");
      *RangeMin = 3;
   } else {
      *RangeMin = wcstol((LPCWSTR)lpValue, NULL, 10);
   }

   RegCloseKey(hKey);

   ReleaseSemaphore(PPRegSemaphore, 1, NULL);

   return TRUE;
}

BOOLEAN WINAPI IsAdminOverrideActive(PADMINISTRATOR_POWER_POLICY p)
{
   FIXME("( %p) stub!\n", p);
   return FALSE;
}

BOOLEAN WINAPI IsPwrHibernateAllowed(VOID)
{
   SYSTEM_POWER_CAPABILITIES PowerCaps;
   NtPowerInformation(SystemPowerCapabilities, NULL, 0, &PowerCaps, sizeof(PowerCaps));
   return PowerCaps.SystemS4 && PowerCaps.HiberFilePresent;
}

BOOLEAN WINAPI IsPwrShutdownAllowed(VOID)
{
   SYSTEM_POWER_CAPABILITIES PowerCaps;
   NtPowerInformation(SystemPowerCapabilities, NULL, 0, &PowerCaps, sizeof(PowerCaps));
   return PowerCaps.SystemS5;
}

BOOLEAN WINAPI IsPwrSuspendAllowed(VOID)
{
   SYSTEM_POWER_CAPABILITIES PowerCaps;
   NtPowerInformation(SystemPowerCapabilities, NULL, 0, &PowerCaps, sizeof(PowerCaps));
   return PowerCaps.SystemS1 && PowerCaps.SystemS2 && PowerCaps.SystemS3;
}

BOOLEAN WINAPI ReadGlobalPwrPolicy(PGLOBAL_POWER_POLICY pGlobalPowerPolicy)
{
   /* FIXME: See note #1 */
   FIXME("(%p) stub!\n", pGlobalPowerPolicy);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI ReadProcessorPwrScheme(UINT uiID,
			PMACHINE_PROCESSOR_POWER_POLICY pMachineProcessorPowerPolicy)
{
   /* FIXME: See note #1 */
   FIXME("(%d, %p) stub!\n", uiID, pMachineProcessorPowerPolicy);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI ReadPwrScheme(UINT uiID,
	PPOWER_POLICY pPowerPolicy)
{
   /* FIXME: See note #1 */
   FIXME("(%d, %p) stub!\n", uiID, pPowerPolicy);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI SetActivePwrScheme(UINT uiID,
	PGLOBAL_POWER_POLICY lpGlobalPowerPolicy,
	PPOWER_POLICY lpPowerPolicy)
{
   /* FIXME: See note #1 */
   FIXME("(%d, %p, %p) stub!\n", uiID, lpGlobalPowerPolicy, lpPowerPolicy);
   SetLastError(ERROR_FILE_NOT_FOUND);
   return FALSE;
}

BOOLEAN WINAPI SetSuspendState(BOOLEAN Hibernate, BOOLEAN ForceCritical,
	BOOLEAN DisableWakeEvent)
{
   /* FIXME: I have NO idea how you're supposed to call NtInitiatePowerAction
    * here, because it's not a documented function that I can find */
   FIXME("(%d, %d, %d) stub!\n", Hibernate, ForceCritical, DisableWakeEvent);
   return TRUE;
}

BOOLEAN WINAPI WriteGlobalPwrPolicy(PGLOBAL_POWER_POLICY pGlobalPowerPolicy)
{
   /* FIXME: See note #3 */
   FIXME("(%p) stub!\n", pGlobalPowerPolicy);
   SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
   return FALSE;
}

BOOLEAN WINAPI WriteProcessorPwrScheme(UINT ID,
	PMACHINE_PROCESSOR_POWER_POLICY pMachineProcessorPowerPolicy)
{
   /* FIXME: See note #3 */
   FIXME("(%d, %p) stub!\n", ID, pMachineProcessorPowerPolicy);
   SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
   return FALSE;
}

BOOLEAN WINAPI WritePwrScheme(PUINT puiID, LPWSTR lpszName, LPWSTR lpszDescription,
	PPOWER_POLICY pPowerPolicy)
{
   /* FIXME: See note #3 */
   FIXME("(%p, %s, %s, %p) stub!\n", puiID, debugstr_w(lpszName), debugstr_w(lpszDescription), pPowerPolicy);
   SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
   return FALSE;
}

static const GUID guid_balanced =
    { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };
static const GUID guid_high_perf =
    { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
static const GUID guid_power_saver =
    { 0xa1841308, 0x3541, 0x4fab, { 0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a } };

static const struct
{
    const GUID *guid;
    const WCHAR *name;
    const WCHAR *desc;
} default_power_schemes[] =
{
    { &guid_balanced,    L"Balanced",         L"Automatically balances performance with energy consumption." },
    { &guid_high_perf,   L"High performance", L"Favors performance, but may use more energy." },
    { &guid_power_saver, L"Power saver",      L"Saves energy by reducing performance where possible." },
};

static CRITICAL_SECTION cs_power_store;
static CRITICAL_SECTION_DEBUG cs_power_store_dbg =
{
    0, 0, &cs_power_store,
    { &cs_power_store_dbg.ProcessLocksList, &cs_power_store_dbg.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": power_store") }
};
static CRITICAL_SECTION cs_power_store = { &cs_power_store_dbg, -1, 0, 0, 0, 0 };

static GUID active_power_scheme =
    { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };
static GUID active_overlay_scheme;
static LONG power_notify_seq;

struct power_value_entry
{
    struct power_value_entry *next;
    GUID scheme;
    GUID subgroup;
    GUID setting;
    DWORD ac_index;
    DWORD dc_index;
    DWORD ac_default;
    DWORD dc_default;
    DWORD val_min;
    DWORD val_max;
    DWORD val_inc;
    DWORD attributes;
};

static struct power_value_entry *power_values;

static struct power_value_entry *find_or_create_power_value(const GUID *scheme, const GUID *subgroup,
                                                            const GUID *setting, BOOL create)
{
    const GUID *eff_scheme = scheme ? scheme : &active_power_scheme;
    static const GUID zero_guid;
    const GUID *eff_sub = subgroup ? subgroup : &zero_guid;
    const GUID *eff_set = setting ? setting : &zero_guid;
    struct power_value_entry *e;

    for (e = power_values; e; e = e->next)
    {
        if (!memcmp(&e->scheme, eff_scheme, sizeof(GUID)) &&
            !memcmp(&e->subgroup, eff_sub, sizeof(GUID)) &&
            !memcmp(&e->setting, eff_set, sizeof(GUID)))
            return e;
    }
    if (!create) return NULL;

    e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*e));
    if (!e) return NULL;
    e->scheme = *eff_scheme;
    e->subgroup = *eff_sub;
    e->setting = *eff_set;
    e->val_max = 100;
    e->val_inc = 1;
    e->next = power_values;
    power_values = e;
    return e;
}

static DWORD copy_power_wstr(const WCHAR *str, UCHAR *buffer, DWORD *buffer_size)
{
    DWORD needed;

    if (!buffer_size) return ERROR_INVALID_PARAMETER;
    needed = (lstrlenW(str) + 1) * sizeof(WCHAR);
    if (!buffer || *buffer_size < needed)
    {
        *buffer_size = needed;
        return buffer ? ERROR_MORE_DATA : ERROR_SUCCESS;
    }
    memcpy(buffer, str, needed);
    *buffer_size = needed;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetActiveScheme(HKEY UserRootPowerKey, GUID **polguid)
{
    GUID *out;

    TRACE("(%p, %p)\n", UserRootPowerKey, polguid);

    if (!polguid)
        return ERROR_INVALID_PARAMETER;

    out = LocalAlloc(LMEM_FIXED, sizeof(GUID));
    if (!out)
        return ERROR_OUTOFMEMORY;

    EnterCriticalSection(&cs_power_store);
    *out = active_power_scheme;
    LeaveCriticalSection(&cs_power_store);

    *polguid = out;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetActiveScheme(HKEY UserRootPowerKey, const GUID *polguid)
{
    TRACE("(%p, %s)\n", UserRootPowerKey, wine_dbgstr_guid(polguid));

    if (!polguid)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&cs_power_store);
    active_power_scheme = *polguid;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadACValue(HKEY RootPowerKey, const GUID *Scheme, const GUID *SubGroup,
                              const GUID *PowerSettings, PULONG Type, LPBYTE Buffer, LPDWORD BufferSize)
{
    DWORD val = 0;

    TRACE("(%p, %s, %s, %s, %p, %p, %p)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Type, Buffer, BufferSize);

    if (!BufferSize)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&cs_power_store);
    {
        struct power_value_entry *e = find_or_create_power_value(Scheme, SubGroup, PowerSettings, FALSE);
        if (e) val = e->ac_index;
    }
    LeaveCriticalSection(&cs_power_store);

    if (Type) *Type = REG_DWORD;
    if (!Buffer || *BufferSize < sizeof(DWORD))
    {
        *BufferSize = sizeof(DWORD);
        return Buffer ? ERROR_MORE_DATA : ERROR_SUCCESS;
    }
    *(DWORD *)Buffer = val;
    *BufferSize = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadDCValue(HKEY RootPowerKey, const GUID *Scheme, const GUID *SubGroup,
                              const GUID *PowerSettings, PULONG Type, PUCHAR Buffer, DWORD *BufferSize)
{
    DWORD val = 0;

    TRACE("(%p, %s, %s, %s, %p, %p, %p)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Type, Buffer, BufferSize);

    if (!BufferSize)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&cs_power_store);
    {
        struct power_value_entry *e = find_or_create_power_value(Scheme, SubGroup, PowerSettings, FALSE);
        if (e) val = e->dc_index;
    }
    LeaveCriticalSection(&cs_power_store);

    if (Type) *Type = REG_DWORD;
    if (!Buffer || *BufferSize < sizeof(DWORD))
    {
        *BufferSize = sizeof(DWORD);
        return Buffer ? ERROR_MORE_DATA : ERROR_SUCCESS;
    }
    *(DWORD *)Buffer = val;
    *BufferSize = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadFriendlyName(HKEY RootPowerKey, const GUID *Scheme,
        const GUID *SubGroup, const GUID *PowerSettings, UCHAR *Buffer,
        DWORD *BufferSize)
{
    unsigned i;

    TRACE("(%p, %s, %s, %s, %p, %p)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Buffer, BufferSize);

    if (!BufferSize)
        return ERROR_INVALID_PARAMETER;

    if (Scheme && !SubGroup && !PowerSettings)
    {
        for (i = 0; i < ARRAY_SIZE(default_power_schemes); i++)
        {
            if (!memcmp(Scheme, default_power_schemes[i].guid, sizeof(GUID)))
                return copy_power_wstr(default_power_schemes[i].name, Buffer, BufferSize);
        }
    }
    return copy_power_wstr(L"Balanced", Buffer, BufferSize);
}

DWORD WINAPI PowerReadDescription(HKEY RootPowerKey, const GUID *Scheme,
        const GUID *SubGroup, const GUID *PowerSettings, UCHAR *Buffer,
        DWORD *BufferSize)
{
    unsigned i;

    TRACE("(%p, %s, %s, %s, %p, %p)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Buffer, BufferSize);

    if (!BufferSize)
        return ERROR_INVALID_PARAMETER;

    if (Scheme && !SubGroup && !PowerSettings)
    {
        for (i = 0; i < ARRAY_SIZE(default_power_schemes); i++)
        {
            if (!memcmp(Scheme, default_power_schemes[i].guid, sizeof(GUID)))
                return copy_power_wstr(default_power_schemes[i].desc, Buffer, BufferSize);
        }
    }
    return copy_power_wstr(L"", Buffer, BufferSize);
}

DWORD WINAPI PowerWriteFriendlyName(HKEY RootPowerKey, const GUID *Scheme, const GUID *SubGroup,
                                    const GUID *PowerSettings, UCHAR *Buffer, DWORD BufferSize)
{
    TRACE("(%p, %s, %s, %s, %p, %lu)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Buffer, BufferSize);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteDescription(HKEY RootPowerKey, const GUID *Scheme, const GUID *SubGroup,
                                   const GUID *PowerSettings, UCHAR *Buffer, DWORD BufferSize)
{
    TRACE("(%p, %s, %s, %s, %p, %lu)\n", RootPowerKey, debugstr_guid(Scheme),
          debugstr_guid(SubGroup), debugstr_guid(PowerSettings), Buffer, BufferSize);
    return ERROR_SUCCESS;
}

POWER_PLATFORM_ROLE WINAPI PowerDeterminePlatformRole(void)
{
    TRACE("()\n");
    return PlatformRoleDesktop;
}

POWER_PLATFORM_ROLE WINAPI PowerDeterminePlatformRoleEx(ULONG version)
{
    TRACE("(%lu)\n", version);
    return PlatformRoleDesktop;
}

DWORD WINAPI PowerEnumerate(HKEY key, const GUID *scheme, const GUID *subgroup, POWER_DATA_ACCESSOR flags,
                            ULONG index, UCHAR *buffer, DWORD *buffer_size)
{
    TRACE("(%p, %s, %s, %d, %lu, %p, %p)\n", key, debugstr_guid(scheme), debugstr_guid(subgroup),
          flags, index, buffer, buffer_size);

    if (!buffer_size)
        return ERROR_INVALID_PARAMETER;

    if (flags == ACCESS_SCHEME)
    {
        if (index >= ARRAY_SIZE(default_power_schemes))
            return ERROR_NO_MORE_ITEMS;
        if (!buffer || *buffer_size < sizeof(GUID))
        {
            *buffer_size = sizeof(GUID);
            return buffer ? ERROR_MORE_DATA : ERROR_SUCCESS;
        }
        memcpy(buffer, default_power_schemes[index].guid, sizeof(GUID));
        *buffer_size = sizeof(GUID);
        return ERROR_SUCCESS;
    }

    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI PowerRegisterSuspendResumeNotification(DWORD flags, HANDLE recipient, PHPOWERNOTIFY handle)
{
    TRACE("(0x%08lx, %p, %p)\n", flags, recipient, handle);

    if (!recipient || !handle)
        return ERROR_INVALID_PARAMETER;

    *handle = (HPOWERNOTIFY)(ULONG_PTR)InterlockedIncrement(&power_notify_seq);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerUnregisterSuspendResumeNotification(HPOWERNOTIFY handle)
{
    TRACE("(%p)\n", handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSettingRegisterNotification(const GUID *setting, DWORD flags, HANDLE recipient, PHPOWERNOTIFY handle)
{
    TRACE("(%s, 0x%08lx, %p, %p)\n", debugstr_guid(setting), flags, recipient, handle);

    if (!setting || !recipient || !handle)
        return ERROR_INVALID_PARAMETER;

    *handle = (HPOWERNOTIFY)(ULONG_PTR)InterlockedIncrement(&power_notify_seq);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSettingRegisterNotificationEx(const GUID *setting, DWORD flags, HANDLE recipient,
                                                DWORD reserved, PHPOWERNOTIFY handle)
{
    TRACE("(%s, 0x%08lx, %p, %#lx, %p)\n", debugstr_guid(setting), flags, recipient, reserved, handle);
    return PowerSettingRegisterNotification(setting, flags, recipient, handle);
}

DWORD WINAPI PowerSettingUnregisterNotification(HPOWERNOTIFY handle)
{
    TRACE("(%p)\n", handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadACValueIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD *index)
{
    struct power_value_entry *e;

    TRACE("(%p, %s, %s, %s, %p)\n", key, debugstr_guid(scheme), debugstr_guid(subgroup), debugstr_guid(setting), index);

    if (!index)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, FALSE);
    *index = e ? e->ac_index : 0;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteACValueIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD index)
{
    struct power_value_entry *e;

    TRACE("(%p, %s, %s, %s, 0x%08lx)\n", key, debugstr_guid(scheme), debugstr_guid(subgroup), debugstr_guid(setting), index);

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, TRUE);
    if (e) e->ac_index = index;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadDCValueIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD *index)
{
    struct power_value_entry *e;

    TRACE("(%p, %s, %s, %s, %p)\n", key, debugstr_guid(scheme), debugstr_guid(subgroup), debugstr_guid(setting), index);

    if (!index)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, FALSE);
    *index = e ? e->dc_index : 0;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteDCValueIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD index)
{
    struct power_value_entry *e;

    TRACE("(%p, %s, %s, %s, 0x%08lx)\n", key, debugstr_guid(scheme), debugstr_guid(subgroup), debugstr_guid(setting), index);

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, TRUE);
    if (e) e->dc_index = index;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadACDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD *index)
{
    struct power_value_entry *e;

    if (!index) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, FALSE);
    *index = e ? e->ac_default : 0;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadDCDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD *index)
{
    struct power_value_entry *e;

    if (!index) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, FALSE);
    *index = e ? e->dc_default : 0;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteACDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD index)
{
    struct power_value_entry *e;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, TRUE);
    if (e) e->ac_default = index;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerWriteDCDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting, DWORD index)
{
    struct power_value_entry *e;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(scheme, subgroup, setting, TRUE);
    if (e) e->dc_default = index;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadACValueIndexEx(HKEY key, const GUID *scheme, const GUID *subgroup,
                                     const GUID *setting, DWORD *index, DWORD *flags, DWORD *extra)
{
    if (flags) *flags = 0;
    if (extra) *extra = 0;
    return PowerReadACValueIndex(key, scheme, subgroup, setting, index);
}

DWORD WINAPI PowerReadDCValueIndexEx(HKEY key, const GUID *scheme, const GUID *subgroup,
                                     const GUID *setting, DWORD *index, DWORD *flags, DWORD *extra)
{
    if (flags) *flags = 0;
    if (extra) *extra = 0;
    return PowerReadDCValueIndex(key, scheme, subgroup, setting, index);
}

DWORD WINAPI PowerRestoreACDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting)
{
    DWORD def = 0;
    PowerReadACDefaultIndex(key, scheme, subgroup, setting, &def);
    return PowerWriteACValueIndex(key, scheme, subgroup, setting, def);
}

DWORD WINAPI PowerRestoreDCDefaultIndex(HKEY key, const GUID *scheme, const GUID *subgroup, const GUID *setting)
{
    DWORD def = 0;
    PowerReadDCDefaultIndex(key, scheme, subgroup, setting, &def);
    return PowerWriteDCValueIndex(key, scheme, subgroup, setting, def);
}

DWORD WINAPI PowerReadSettingAttributes(const GUID *subgroup, const GUID *setting)
{
    struct power_value_entry *e;
    DWORD attr;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, FALSE);
    attr = e ? e->attributes : 0;
    LeaveCriticalSection(&cs_power_store);
    return attr;
}

DWORD WINAPI PowerWriteSettingAttributes(const GUID *subgroup, const GUID *setting, DWORD attributes)
{
    struct power_value_entry *e;

    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, TRUE);
    if (e) e->attributes = attributes;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadValueMin(HKEY key, const GUID *subgroup, const GUID *setting, DWORD *min_val)
{
    struct power_value_entry *e;
    if (!min_val) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, FALSE);
    *min_val = e ? e->val_min : 0;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteValueMin(HKEY key, const GUID *subgroup, const GUID *setting, DWORD min_val)
{
    struct power_value_entry *e;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, TRUE);
    if (e) e->val_min = min_val;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadValueMax(HKEY key, const GUID *subgroup, const GUID *setting, DWORD *max_val)
{
    struct power_value_entry *e;
    if (!max_val) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, FALSE);
    *max_val = e ? e->val_max : 100;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteValueMax(HKEY key, const GUID *subgroup, const GUID *setting, DWORD max_val)
{
    struct power_value_entry *e;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, TRUE);
    if (e) e->val_max = max_val;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadValueIncrement(HKEY key, const GUID *subgroup, const GUID *setting, DWORD *inc)
{
    struct power_value_entry *e;
    if (!inc) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, FALSE);
    *inc = e ? e->val_inc : 1;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteValueIncrement(HKEY key, const GUID *subgroup, const GUID *setting, DWORD inc)
{
    struct power_value_entry *e;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, TRUE);
    if (e) e->val_inc = inc;
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerReadValueUnitsSpecifier(HKEY key, const GUID *subgroup, const GUID *setting,
                                          UCHAR *buffer, DWORD *buffer_size)
{
    return copy_power_wstr(L"", buffer, buffer_size);
}

DWORD WINAPI PowerWriteValueUnitsSpecifier(HKEY key, const GUID *subgroup, const GUID *setting,
                                           UCHAR *buffer, DWORD buffer_size)
{
    return ERROR_SUCCESS;
}

BOOLEAN WINAPI PowerIsSettingRangeDefined(const GUID *subgroup, const GUID *setting)
{
    return TRUE;
}

DWORD WINAPI PowerCreateSetting(HKEY key, const GUID *subgroup, const GUID *setting)
{
    struct power_value_entry *e;
    if (!subgroup || !setting) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    e = find_or_create_power_value(NULL, subgroup, setting, TRUE);
    LeaveCriticalSection(&cs_power_store);
    return e ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI PowerCreatePossibleSetting(HKEY key, const GUID *subgroup, const GUID *setting, ULONG idx)
{
    return PowerCreateSetting(key, subgroup, setting);
}

DWORD WINAPI PowerRemovePowerSetting(const GUID *subgroup, const GUID *setting)
{
    if (!subgroup || !setting) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadIconResourceSpecifier(HKEY key, const GUID *scheme, const GUID *subgroup,
                                            const GUID *setting, UCHAR *buffer, DWORD *buffer_size)
{
    return copy_power_wstr(L"", buffer, buffer_size);
}

DWORD WINAPI PowerWriteIconResourceSpecifier(HKEY key, const GUID *scheme, const GUID *subgroup,
                                             const GUID *setting, UCHAR *buffer, DWORD buffer_size)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadPossibleValue(HKEY key, const GUID *subgroup, const GUID *setting, ULONG *type,
                                    ULONG idx, UCHAR *buffer, DWORD *buffer_size)
{
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI PowerWritePossibleValue(HKEY key, const GUID *subgroup, const GUID *setting, ULONG type,
                                     ULONG idx, UCHAR *buffer, DWORD buffer_size)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadPossibleFriendlyName(HKEY key, const GUID *subgroup, const GUID *setting,
                                           ULONG idx, UCHAR *buffer, DWORD *buffer_size)
{
    return copy_power_wstr(L"", buffer, buffer_size);
}

DWORD WINAPI PowerWritePossibleFriendlyName(HKEY key, const GUID *subgroup, const GUID *setting,
                                            ULONG idx, UCHAR *buffer, DWORD buffer_size)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReadPossibleDescription(HKEY key, const GUID *subgroup, const GUID *setting,
                                          ULONG idx, UCHAR *buffer, DWORD *buffer_size)
{
    return copy_power_wstr(L"", buffer, buffer_size);
}

DWORD WINAPI PowerWritePossibleDescription(HKEY key, const GUID *subgroup, const GUID *setting,
                                           ULONG idx, UCHAR *buffer, DWORD buffer_size)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerDeleteScheme(HKEY key, const GUID *scheme)
{
    TRACE("(%p, %s)\n", key, debugstr_guid(scheme));
    if (!scheme) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerDuplicateScheme(HKEY key, const GUID *src, GUID **dst)
{
    GUID *out;

    TRACE("(%p, %s, %p)\n", key, debugstr_guid(src), dst);
    if (!src || !dst) return ERROR_INVALID_PARAMETER;

    out = LocalAlloc(LMEM_FIXED, sizeof(GUID));
    if (!out) return ERROR_OUTOFMEMORY;
    *out = *src;
    out->Data1 ^= GetTickCount();
    *dst = out;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerImportPowerScheme(HKEY key, LPCWSTR file_path, GUID **dst)
{
    FIXME("(%p, %s, %p) stub\n", key, debugstr_w(file_path), dst);
    if (!file_path || !dst) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PowerRestoreDefaultPowerSchemes(void)
{
    EnterCriticalSection(&cs_power_store);
    active_power_scheme = guid_balanced;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRestoreIndividualDefaultPowerScheme(const GUID *scheme)
{
    if (!scheme) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerCanRestoreIndividualDefaultPowerScheme(const GUID *scheme)
{
    unsigned i;
    if (!scheme) return ERROR_INVALID_PARAMETER;
    for (i = 0; i < ARRAY_SIZE(default_power_schemes); i++)
    {
        if (!memcmp(scheme, default_power_schemes[i].guid, sizeof(GUID)))
            return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PowerReplaceDefaultPowerSchemes(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetActualOverlayScheme(GUID *guid)
{
    if (!guid) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    *guid = active_overlay_scheme;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetEffectiveOverlayScheme(GUID *guid)
{
    return PowerGetActualOverlayScheme(guid);
}

DWORD WINAPI PowerSetActiveOverlayScheme(const GUID *guid)
{
    if (!guid) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&cs_power_store);
    active_overlay_scheme = *guid;
    LeaveCriticalSection(&cs_power_store);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSettingAccessCheck(POWER_DATA_ACCESSOR flags, const GUID *guid)
{
    TRACE("(%d, %s)\n", flags, debugstr_guid(guid));
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSettingAccessCheckEx(POWER_DATA_ACCESSOR flags, const GUID *guid, REGSAM access)
{
    TRACE("(%d, %s, %#lx)\n", flags, debugstr_guid(guid), access);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerApplySettingChanges(const GUID *subgroup, const GUID *setting)
{
    TRACE("(%s, %s)\n", debugstr_guid(subgroup), debugstr_guid(setting));
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReapplyActiveScheme(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerOpenSystemPowerKey(HKEY *phkey, REGSAM access, BOOL open_existing)
{
    if (!phkey) return ERROR_INVALID_PARAMETER;
    if (open_existing)
        return RegOpenKeyExW(HKEY_LOCAL_MACHINE, szPowerCfgSubKey, 0, access, phkey);
    return RegCreateKeyExW(HKEY_LOCAL_MACHINE, szPowerCfgSubKey, 0, NULL, 0, access, NULL, phkey, NULL);
}

DWORD WINAPI PowerOpenUserPowerKey(HKEY *phkey, REGSAM access, BOOL open_existing)
{
    if (!phkey) return ERROR_INVALID_PARAMETER;
    if (open_existing)
        return RegOpenKeyExW(HKEY_CURRENT_USER, szPowerCfgSubKey, 0, access, phkey);
    return RegCreateKeyExW(HKEY_CURRENT_USER, szPowerCfgSubKey, 0, NULL, 0, access, NULL, phkey, NULL);
}

DWORD WINAPI PowerReadSecurityDescriptor(POWER_DATA_ACCESSOR flags, const GUID *guid, PWSTR *sddl)
{
    if (!sddl) return ERROR_INVALID_PARAMETER;
    *sddl = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PowerWriteSecurityDescriptor(POWER_DATA_ACCESSOR flags, const GUID *guid, PCWSTR sddl)
{
    if (!sddl) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

HRESULT WINAPI PowerRegisterForEffectivePowerModeNotifications(ULONG version, EFFECTIVE_POWER_MODE_CALLBACK *callback, void *context, void **handle)
{
    TRACE("(%lu, %p, %p, %p)\n", version, callback, context, handle);

    if (!callback || !handle || version < 1 || version > 2)
        return E_INVALIDARG;

    *handle = (void *)(ULONG_PTR)InterlockedIncrement(&power_notify_seq);
    callback(EffectivePowerModeBalanced, context);
    return S_OK;
}

HRESULT WINAPI PowerUnregisterFromEffectivePowerModeNotifications(void *handle)
{
    TRACE("(%p)\n", handle);
    if (!handle)
        return E_INVALIDARG;
    return S_OK;
}

BOOLEAN WINAPI DevicePowerOpen(ULONG debug_mask)
{
    TRACE("(%#lx)\n", debug_mask);
    return TRUE;
}

BOOLEAN WINAPI DevicePowerClose(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOLEAN WINAPI DevicePowerEnumDevices(ULONG query_index, ULONG query_interpretation_flags,
                                      ULONG query_flags, PBYTE buffer, PULONG buffer_size)
{
    TRACE("(%lu, %#lx, %#lx, %p, %p)\n", query_index, query_interpretation_flags, query_flags, buffer, buffer_size);
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

DWORD WINAPI DevicePowerSetDeviceState(LPCWSTR device_description, ULONG set_flags, PVOID set_data)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(device_description), set_flags, set_data);
    if (!device_description)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

BOOLEAN WINAPI ValidatePowerPolicies(PGLOBAL_POWER_POLICY global_policy, PPOWER_POLICY policy)
{
    TRACE("(%p, %p)\n", global_policy, policy);
    return TRUE;
}

BOOLEAN WINAPI LoadCurrentPwrScheme(HWND hwnd, HINSTANCE hinst, LPCSTR cmdline, int show)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_a(cmdline), show);
    return TRUE;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
   switch(fdwReason) {
      case DLL_PROCESS_ATTACH: {

         HKEY hKey;
         LONG r;

         DisableThreadLibraryCalls(hinstDLL);

         r = RegOpenKeyExW(HKEY_LOCAL_MACHINE, szPowerCfgSubKey, 0, KEY_READ | KEY_WRITE, &hKey);

         if (r != ERROR_SUCCESS) {
            TRACE("Couldn't open registry key HKLM\\%s, using some sane(?) defaults\n", debugstr_w(szPowerCfgSubKey));
         } else {
            BYTE lpValue[40];
            DWORD cbValue = sizeof(lpValue);
            r = RegQueryValueExW(hKey, L"LastID", 0, 0, lpValue, &cbValue);
            if (r != ERROR_SUCCESS) {
               TRACE("Couldn't open registry entry HKLM\\%s\\LastID, using some sane(?) defaults\n", debugstr_w(szPowerCfgSubKey));
            }
            RegCloseKey(hKey);
         }

         PPRegSemaphore = CreateSemaphoreW(NULL, 1, 1, L"PowerProfileRegistrySemaphore");
         if (PPRegSemaphore == NULL) {
            ERR("Couldn't create Semaphore: %ld\n", GetLastError());
            return FALSE;
         }
         break;
      }
      case DLL_PROCESS_DETACH:
         if (lpvReserved) break;
         CloseHandle(PPRegSemaphore);
         break;
    }
    return TRUE;
}

DWORD WINAPI GUIDFormatToGlobalPowerPolicy(const void *src, GLOBAL_POWER_POLICY *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (!src || !dst) return ERROR_INVALID_PARAMETER;
    return ReadGlobalPwrPolicy(dst) ? ERROR_SUCCESS : GetLastError();
}

DWORD WINAPI GUIDFormatToPowerPolicy(const void *src, POWER_POLICY *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (!src || !dst) return ERROR_INVALID_PARAMETER;
    memset(dst, 0, sizeof(*dst));
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerPolicyToGUIDFormat(const POWER_POLICY *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (!src || !dst) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI MergeLegacyPwrScheme(UINT index, const void *src, const void *policy, void *out)
{
    FIXME("(%u, %p, %p, %p) stub\n", index, src, policy, out);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerApplyPowerRequestOverride(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerCleanupOverrides(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerClearUserAwayPrediction(BOOLEAN clear_all)
{
    FIXME("(%u) stub\n", clear_all);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerCloseEnvironmentalMonitor(HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    if (!handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerCloseLimitsMitigation(HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    if (!handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerCloseLimitsPolicy(HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    if (!handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

void WINAPI PowerDebugDifPowerPolicies(const void *p1, const void *p2, const void *p3, const void *p4)
{
    TRACE("(%p, %p, %p, %p)\n", p1, p2, p3, p4);
}

void WINAPI PowerDebugDifSystemPowerPolicies(const void *p1, const void *p2, const void *p3, const void *p4)
{
    TRACE("(%p, %p, %p, %p)\n", p1, p2, p3, p4);
}

void WINAPI PowerDebugDumpPowerPolicy(const void *p1, const void *p2, const void *p3)
{
    TRACE("(%p, %p, %p)\n", p1, p2, p3);
}

void WINAPI PowerDebugDumpPowerScheme(const void *p1, const void *p2, const void *p3)
{
    TRACE("(%p, %p, %p)\n", p1, p2, p3);
}

void WINAPI PowerDebugDumpSystemPowerCapabilities(const void *p1, const void *p2, const void *p3)
{
    TRACE("(%p, %p, %p)\n", p1, p2, p3);
}

void WINAPI PowerDebugDumpSystemPowerPolicy(const void *p1, const void *p2, const void *p3)
{
    TRACE("(%p, %p, %p)\n", p1, p2, p3);
}

DWORD WINAPI PowerEnumerateSettings(const GUID *subgroup, void *context)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(subgroup), context);
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI PowerGetAdaptiveStandbyDiagnostics(DWORD flags, DWORD type, void *buffer)
{
    FIXME("(%#lx, %lu, %p) stub\n", flags, type, buffer);
    if (!buffer) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PowerGetOverlaySchemes(GUID *schemes, DWORD *count, BOOLEAN include_inactive)
{
    FIXME("(%p, %p, %u) stub\n", schemes, count, include_inactive);
    if (!schemes || !count) return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetProfiles(GUID *profiles, DWORD *count)
{
    FIXME("(%p, %p) stub\n", profiles, count);
    if (!count) return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetUserAwayMinPredictionConfidence(DWORD *confidence)
{
    FIXME("(%p) stub\n", confidence);
    if (!confidence) return ERROR_INVALID_PARAMETER;
    *confidence = 0;
    return ERROR_SUCCESS;
}

static GUID g_ac_power_mode = { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };
static GUID g_dc_power_mode = { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };

DWORD WINAPI PowerGetUserConfiguredACPowerMode(GUID *mode)
{
    TRACE("(%p)\n", mode);
    if (!mode) return ERROR_INVALID_PARAMETER;
    *mode = g_ac_power_mode;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerGetUserConfiguredDCPowerMode(GUID *mode)
{
    TRACE("(%p)\n", mode);
    if (!mode) return ERROR_INVALID_PARAMETER;
    *mode = g_dc_power_mode;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetUserConfiguredACPowerMode(const GUID *mode)
{
    TRACE("(%s)\n", debugstr_guid(mode));
    if (!mode) return ERROR_INVALID_PARAMETER;
    g_ac_power_mode = *mode;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetUserConfiguredDCPowerMode(const GUID *mode)
{
    TRACE("(%s)\n", debugstr_guid(mode));
    if (!mode) return ERROR_INVALID_PARAMETER;
    g_dc_power_mode = *mode;
    return ERROR_SUCCESS;
}

NTSTATUS WINAPI PowerInformationWithPrivileges(POWER_INFORMATION_LEVEL level, void *in_buf,
        ULONG in_len, void *out_buf, ULONG out_len)
{
    return CallNtPowerInformation(level, in_buf, in_len, out_buf, out_len);
}

DWORD WINAPI PowerReadProfileAlias(HKEY root, const GUID *profile, void *buffer, DWORD *buffer_size)
{
    FIXME("(%p, %s, %p, %p) stub\n", root, debugstr_guid(profile), buffer, buffer_size);
    if (!buffer_size) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI PowerRefreshProfileSettings(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRegisterEnvironmentalMonitor(const void *info, HANDLE *handle)
{
    FIXME("(%p, %p) stub\n", info, handle);
    if (!info || !handle) return ERROR_INVALID_PARAMETER;
    *handle = (HANDLE)(ULONG_PTR)0x454d0001;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRegisterLimitsMitigation(const void *info, HANDLE *handle)
{
    FIXME("(%p, %p) stub\n", info, handle);
    if (!info || !handle) return ERROR_INVALID_PARAMETER;
    *handle = (HANDLE)(ULONG_PTR)0x4c4d0001;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRegisterLimitsPolicy(const void *info, HANDLE *handle)
{
    FIXME("(%p, %p) stub\n", info, handle);
    if (!info || !handle) return ERROR_INVALID_PARAMETER;
    *handle = (HANDLE)(ULONG_PTR)0x4c500001;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReportLimitsEvent(const void *event)
{
    FIXME("(%p) stub\n", event);
    if (!event) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerReportThermalEvent(const void *event)
{
    FIXME("(%p) stub\n", event);
    if (!event) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRestoreACProfileIndex(HKEY root, const GUID *profile, const GUID *setting)
{
    FIXME("(%p, %s, %s) stub\n", root, debugstr_guid(profile), debugstr_guid(setting));
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerRestoreDCProfileIndex(HKEY root, const GUID *profile, const GUID *setting)
{
    FIXME("(%p, %s, %s) stub\n", root, debugstr_guid(profile), debugstr_guid(setting));
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetAlsBrightnessOffset(DWORD offset)
{
    FIXME("(%lu) stub\n", offset);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetBrightnessAndTransitionTimes(const void *info)
{
    FIXME("(%p) stub\n", info);
    if (!info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerSetUserAwayPrediction(ULONG count, const void *predictions, BOOLEAN flag1, BOOLEAN flag2)
{
    FIXME("(%lu, %p, %u, %u) stub\n", count, predictions, flag1, flag2);
    if (count && !predictions) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerUpdateEnvironmentalMonitorState(HANDLE handle, DWORD state, DWORD flags)
{
    FIXME("(%p, %lu, %#lx) stub\n", handle, state, flags);
    if (!handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerUpdateEnvironmentalMonitorThresholds(HANDLE handle, const void *thresholds, DWORD count)
{
    FIXME("(%p, %p, %lu) stub\n", handle, thresholds, count);
    if (!handle) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerUpdateLimitsMitigation(HANDLE handle, const void *info)
{
    FIXME("(%p, %p) stub\n", handle, info);
    if (!handle || !info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteACProfileIndex(HKEY root, const GUID *profile, const GUID *setting, DWORD index)
{
    FIXME("(%p, %s, %s, %lu) stub\n", root, debugstr_guid(profile), debugstr_guid(setting), index);
    return ERROR_SUCCESS;
}

DWORD WINAPI PowerWriteDCProfileIndex(HKEY root, const GUID *profile, const GUID *setting, DWORD index)
{
    FIXME("(%p, %s, %s, %lu) stub\n", root, debugstr_guid(profile), debugstr_guid(setting), index);
    return ERROR_SUCCESS;
}
