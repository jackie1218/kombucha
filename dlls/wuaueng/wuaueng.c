/*
 * Windows Update Agent Engine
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wuaueng);

static HANDLE wuau_stop_event;
static SERVICE_STATUS_HANDLE wuau_status_handle;
static SERVICE_STATUS wuau_status;

static void wuau_update_status(DWORD state, DWORD exit_code, DWORD wait_hint)
{
    wuau_status.dwServiceType = SERVICE_WIN32_SHARE_PROCESS;
    wuau_status.dwCurrentState = state;
    if (state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING)
        wuau_status.dwControlsAccepted = 0;
    else
        wuau_status.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    wuau_status.dwWin32ExitCode = exit_code;
    wuau_status.dwServiceSpecificExitCode = 0;
    wuau_status.dwCheckPoint = 0;
    wuau_status.dwWaitHint = wait_hint;

    if (!SetServiceStatus(wuau_status_handle, &wuau_status))
    {
        ERR("SetServiceStatus(%lu) failed: %lu\n", state, GetLastError());
        if (wuau_stop_event)
            SetEvent(wuau_stop_event);
    }
}

static DWORD WINAPI wuau_ctrl_handler(DWORD ctrl, DWORD event_type, void *event_data, void *context)
{
    TRACE("(%lu, %lu, %p, %p)\n", ctrl, event_type, event_data, context);

    switch (ctrl)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        TRACE("stopping wuauserv\n");
        wuau_update_status(SERVICE_STOP_PENDING, NO_ERROR, 3000);
        if (wuau_stop_event)
            SetEvent(wuau_stop_event);
        return NO_ERROR;

    case SERVICE_CONTROL_INTERROGATE:
        SetServiceStatus(wuau_status_handle, &wuau_status);
        return NO_ERROR;

    default:
        FIXME("ignoring service control %lu\n", ctrl);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

HRESULT WINAPI GeneralizeForImaging(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

void WINAPI WUServiceMain(DWORD argc, WCHAR **argv)
{
    BOOL com_init = FALSE;
    HRESULT hr;

    TRACE("(%lu, %p)\n", argc, argv);

    wuau_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!wuau_stop_event)
    {
        ERR("CreateEventW failed: %lu\n", GetLastError());
        return;
    }

    wuau_status_handle = RegisterServiceCtrlHandlerExW(L"wuauserv", wuau_ctrl_handler, NULL);
    if (!wuau_status_handle)
    {
        ERR("RegisterServiceCtrlHandlerExW failed: %lu\n", GetLastError());
        CloseHandle(wuau_stop_event);
        wuau_stop_event = NULL;
        return;
    }

    wuau_update_status(SERVICE_START_PENDING, NO_ERROR, 3000);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (SUCCEEDED(hr))
        com_init = TRUE;
    else
        WARN("CoInitializeEx returned %#lx\n", hr);

    wuau_update_status(SERVICE_RUNNING, NO_ERROR, 0);

    WaitForSingleObject(wuau_stop_event, INFINITE);

    if (com_init)
        CoUninitialize();

    wuau_update_status(SERVICE_STOPPED, NO_ERROR, 0);

    CloseHandle(wuau_stop_event);
    wuau_stop_event = NULL;
    TRACE("wuauserv stopped\n");
}

void WINAPI ServiceMain(DWORD argc, WCHAR **argv)
{
    TRACE("(%lu, %p)\n", argc, argv);
    WUServiceMain(argc, argv);
}
