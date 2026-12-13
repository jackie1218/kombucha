/*
 * Time Zone Auto Update (tzautoupdate.dll)
 *
 * Copyright 2026 Wine contributors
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winsvc.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tzautoupdate);

static const WCHAR tzautoupdate_reg_path[] = L"SYSTEM\\CurrentControlSet\\Services\\tzautoupdate";

static void *svchost_globals;
static LONG tz_auto_update_enabled = 0;

static void sync_state_to_registry(BOOL enabled)
{
    HKEY key = NULL;
    DWORD start_val = enabled ? SERVICE_DEMAND_START : SERVICE_DISABLED;

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, tzautoupdate_reg_path, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &key, NULL) == ERROR_SUCCESS)
    {
        RegSetValueExW(key, L"Start", 0, REG_DWORD, (const BYTE *)&start_val, sizeof(start_val));
        RegCloseKey(key);
    }
}

static BOOL read_state_from_registry(BOOL *out_enabled)
{
    HKEY key = NULL;
    DWORD start_val = 0, type = 0, size = sizeof(start_val);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, tzautoupdate_reg_path, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS)
    {
        LONG res = RegQueryValueExW(key, L"Start", NULL, &type, (BYTE *)&start_val, &size);
        RegCloseKey(key);
        if (res == ERROR_SUCCESS && type == REG_DWORD)
        {
            *out_enabled = (start_val != SERVICE_DISABLED);
            return TRUE;
        }
    }
    return FALSE;
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    TRACE("(%lu, %p) globals=%p\n", argc, argv, svchost_globals);
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
    svchost_globals = globals;
}

HRESULT WINAPI AttemptToUpdateTimeZone(DWORD *result)
{
    TRACE("(%p)\n", result);

    if (result)
        *result = 0;

    return S_OK;
}

HRESULT WINAPI AttemptToUpdateTimeZoneAndEnableChangeDetection(DWORD *result)
{
    TRACE("(%p)\n", result);

    if (result)
        *result = 0;

    return S_OK;
}

HRESULT WINAPI DisableTimeZoneAutoUpdate(void)
{
    TRACE("()\n");

    InterlockedExchange(&tz_auto_update_enabled, 0);
    sync_state_to_registry(FALSE);
    return S_OK;
}

HRESULT WINAPI EnableTimeZoneAutoUpdate(void)
{
    TRACE("()\n");

    InterlockedExchange(&tz_auto_update_enabled, 1);
    sync_state_to_registry(TRUE);
    return S_OK;
}

HRESULT WINAPI IsTimeZoneAutoUpdateEnabled(BOOL *enabled)
{
    BOOL reg_enabled = FALSE;

    TRACE("(%p)\n", enabled);

    if (!enabled)
        return E_INVALIDARG;

    if (read_state_from_registry(&reg_enabled))
        *enabled = reg_enabled;
    else
        *enabled = (InterlockedCompareExchange(&tz_auto_update_enabled, 0, 0) != 0);

    TRACE("-> %d\n", *enabled);
    return S_OK;
}

HRESULT WINAPI ReadOneSettingsData(BOOL force, void *data)
{
    TRACE("(%d, %p)\n", force, data);

    if (!data)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetActivationFactory(void *classid, void **factory)
{
    TRACE("(%p, %p)\n", classid, factory);

    if (!factory)
        return E_INVALIDARG;

    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}
