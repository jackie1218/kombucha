/*
 * Client License Service (ClipSVC)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(clipsvc);

static const WCHAR clipsvc_store_key[] = L"Software\\Wine\\ClipSVC";
static const WCHAR clipsvc_licenses_key[] = L"Software\\Wine\\ClipSVC\\Licenses";

static void *svchost_globals;
static SERVICE_STATUS_HANDLE svc_status_handle;
static HANDLE svc_stop_event;
static DWORD svc_current_state = SERVICE_STOPPED;

static void clipsvc_update_status(DWORD state, DWORD exit_code, DWORD wait_hint)
{
    SERVICE_STATUS status;

    svc_current_state = state;

    status.dwServiceType = SERVICE_WIN32_SHARE_PROCESS;
    status.dwCurrentState = state;
    status.dwControlsAccepted = (state == SERVICE_RUNNING)
            ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN) : 0;
    status.dwWin32ExitCode = exit_code;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint = 0;
    status.dwWaitHint = wait_hint;

    if (svc_status_handle)
        SetServiceStatus(svc_status_handle, &status);
}

static void clipsvc_ensure_license_store(void)
{
    HKEY key = NULL, lic_key = NULL;
    BYTE device_id[16];
    DWORD type = 0, size = sizeof(device_id);
    LONG res;

    res = RegCreateKeyExW(HKEY_LOCAL_MACHINE, clipsvc_store_key, 0, NULL, 0,
            KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &key, NULL);
    if (res != ERROR_SUCCESS)
    {
        WARN("Failed to open/create ClipSVC store key, err %ld\n", res);
        return;
    }

    if (RegQueryValueExW(key, L"DeviceUniqueId", NULL, &type, device_id, &size) != ERROR_SUCCESS
            || type != REG_BINARY || size != sizeof(device_id))
    {
        ULONGLONG seed = GetTickCount64() ^ ((ULONGLONG)GetCurrentProcessId() << 32);
        DWORD i;

        for (i = 0; i < sizeof(device_id); i++)
        {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            device_id[i] = (BYTE)(seed >> 56);
        }
        /* RFC 4122 version 4 UUID variant bits */
        device_id[6] = (device_id[6] & 0x0f) | 0x40;
        device_id[8] = (device_id[8] & 0x3f) | 0x80;

        RegSetValueExW(key, L"DeviceUniqueId", 0, REG_BINARY, device_id, sizeof(device_id));
    }

    RegCloseKey(key);

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, clipsvc_licenses_key, 0, NULL, 0,
            KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &lic_key, NULL) == ERROR_SUCCESS)
        RegCloseKey(lic_key);
}

static DWORD WINAPI clipsvc_ctrl_handler(DWORD control, DWORD event_type,
        void *event_data, void *context)
{
    TRACE("control %#lx, event_type %#lx, event_data %p, context %p\n",
            control, event_type, event_data, context);

    switch (control)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        clipsvc_update_status(SERVICE_STOP_PENDING, NO_ERROR, 1000);
        if (svc_stop_event)
            SetEvent(svc_stop_event);
        return NO_ERROR;

    case SERVICE_CONTROL_INTERROGATE:
        clipsvc_update_status(svc_current_state, NO_ERROR, 0);
        return NO_ERROR;

    default:
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
    svchost_globals = globals;
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    HANDLE stop_event;

    TRACE("(%lu, %p) globals=%p\n", argc, argv, svchost_globals);

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stop_event)
    {
        ERR("CreateEventW failed, err %lu\n", GetLastError());
        return;
    }
    svc_stop_event = stop_event;

    svc_status_handle = RegisterServiceCtrlHandlerExW(L"ClipSVC", clipsvc_ctrl_handler, NULL);
    if (!svc_status_handle)
    {
        ERR("RegisterServiceCtrlHandlerExW failed, err %lu\n", GetLastError());
        CloseHandle(stop_event);
        svc_stop_event = NULL;
        return;
    }

    clipsvc_update_status(SERVICE_START_PENDING, NO_ERROR, 2000);
    clipsvc_ensure_license_store();
    clipsvc_update_status(SERVICE_RUNNING, NO_ERROR, 0);

    WaitForSingleObject(stop_event, INFINITE);

    svc_stop_event = NULL;
    CloseHandle(stop_event);

    clipsvc_update_status(SERVICE_STOPPED, NO_ERROR, 0);
    TRACE("ClipSVC stopped\n");
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
