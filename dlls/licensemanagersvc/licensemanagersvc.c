/*
 * Windows License Manager Service (LicenseManagerSvc)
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
#include "winsvc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(licensemgrsvc);

static SERVICE_STATUS_HANDLE svc_status_handle;
static HANDLE svc_stop_event;
static DWORD svc_current_state = SERVICE_STOPPED;

static void lm_update_status(DWORD state, DWORD exit_code, DWORD wait_hint)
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

static DWORD WINAPI lm_ctrl_handler(DWORD control, DWORD event_type,
        void *event_data, void *context)
{
    TRACE("control %#lx, event_type %#lx, event_data %p, context %p\n",
            control, event_type, event_data, context);

    switch (control)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        lm_update_status(SERVICE_STOP_PENDING, NO_ERROR, 1000);
        if (svc_stop_event)
            SetEvent(svc_stop_event);
        return NO_ERROR;

    case SERVICE_CONTROL_INTERROGATE:
        lm_update_status(svc_current_state, NO_ERROR, 0);
        return NO_ERROR;

    default:
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    HANDLE stop_event;

    TRACE("(%lu, %p)\n", argc, argv);

    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stop_event)
    {
        ERR("CreateEventW failed, err %lu\n", GetLastError());
        return;
    }
    svc_stop_event = stop_event;

    svc_status_handle = RegisterServiceCtrlHandlerExW(L"LicenseManager", lm_ctrl_handler, NULL);
    if (!svc_status_handle)
    {
        ERR("RegisterServiceCtrlHandlerExW failed, err %lu\n", GetLastError());
        CloseHandle(stop_event);
        svc_stop_event = NULL;
        return;
    }

    lm_update_status(SERVICE_START_PENDING, NO_ERROR, 2000);
    lm_update_status(SERVICE_RUNNING, NO_ERROR, 0);

    WaitForSingleObject(stop_event, INFINITE);

    svc_stop_event = NULL;
    CloseHandle(stop_event);

    lm_update_status(SERVICE_STOPPED, NO_ERROR, 0);
    TRACE("LicenseManager service stopped\n");
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
