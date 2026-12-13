/*
 * Cluster resource service management utilities (resutils.dll)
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

#include "resutils_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(resutils);

DWORD WINAPI ResUtilStartResourceService(LPCWSTR pszServiceName, LPSC_HANDLE phServiceHandle)
{
    SC_HANDLE scm, svc;
    SERVICE_STATUS status;
    DWORD err = ERROR_SUCCESS;

    TRACE("(%s, %p)\n", debugstr_w(pszServiceName), phServiceHandle);

    if (!pszServiceName)
        return ERROR_INVALID_PARAMETER;

    if (phServiceHandle)
        *phServiceHandle = NULL;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm)
        return GetLastError();

    svc = OpenServiceW(scm, pszServiceName, SERVICE_START | SERVICE_QUERY_STATUS | SERVICE_STOP);
    CloseServiceHandle(scm);
    if (!svc)
        return GetLastError();

    if (!StartServiceW(svc, 0, NULL))
    {
        err = GetLastError();
        if (err == ERROR_SERVICE_ALREADY_RUNNING)
            err = ERROR_SUCCESS;
    }

    if (err == ERROR_SUCCESS)
    {
        DWORD start = GetTickCount();
        while (QueryServiceStatus(svc, &status))
        {
            if (status.dwCurrentState == SERVICE_RUNNING)
                break;
            if (status.dwCurrentState == SERVICE_STOPPED)
            {
                err = status.dwWin32ExitCode ? status.dwWin32ExitCode : ERROR_SERVICE_NOT_ACTIVE;
                break;
            }
            if (GetTickCount() - start > 30000)
            {
                err = ERROR_TIMEOUT;
                break;
            }
            Sleep(100);
        }
    }

    if (err == ERROR_SUCCESS && phServiceHandle)
        *phServiceHandle = svc;
    else
        CloseServiceHandle(svc);

    return err;
}

DWORD WINAPI ResUtilStopService(SC_HANDLE hServiceHandle)
{
    SERVICE_STATUS status;
    DWORD err = ERROR_SUCCESS;
    DWORD start;

    TRACE("(%p)\n", hServiceHandle);

    if (!hServiceHandle)
        return ERROR_INVALID_HANDLE;

    if (!ControlService(hServiceHandle, SERVICE_CONTROL_STOP, &status))
    {
        err = GetLastError();
        if (err == ERROR_SERVICE_NOT_ACTIVE)
        {
            CloseServiceHandle(hServiceHandle);
            return ERROR_SUCCESS;
        }
        CloseServiceHandle(hServiceHandle);
        return err;
    }

    start = GetTickCount();
    while (status.dwCurrentState != SERVICE_STOPPED)
    {
        if (GetTickCount() - start > 30000)
        {
            err = ERROR_TIMEOUT;
            break;
        }
        Sleep(100);
        if (!QueryServiceStatus(hServiceHandle, &status))
        {
            err = GetLastError();
            break;
        }
    }

    CloseServiceHandle(hServiceHandle);
    return err;
}

DWORD WINAPI ResUtilStopResourceService(LPCWSTR pszServiceName)
{
    SC_HANDLE scm, svc;

    TRACE("(%s)\n", debugstr_w(pszServiceName));

    if (!pszServiceName)
        return ERROR_INVALID_PARAMETER;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm)
        return GetLastError();

    svc = OpenServiceW(scm, pszServiceName, SERVICE_STOP | SERVICE_QUERY_STATUS);
    CloseServiceHandle(scm);
    if (!svc)
        return GetLastError();

    return ResUtilStopService(svc);
}

DWORD WINAPI ResUtilVerifyService(SC_HANDLE hServiceHandle)
{
    SERVICE_STATUS status;

    TRACE("(%p)\n", hServiceHandle);

    if (!hServiceHandle)
        return ERROR_INVALID_HANDLE;

    if (!QueryServiceStatus(hServiceHandle, &status))
        return GetLastError();

    if (status.dwCurrentState != SERVICE_RUNNING && status.dwCurrentState != SERVICE_START_PENDING)
        return ERROR_SERVICE_NOT_ACTIVE;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilVerifyResourceService(LPCWSTR pszServiceName)
{
    SC_HANDLE scm, svc;
    DWORD err;

    TRACE("(%s)\n", debugstr_w(pszServiceName));

    if (!pszServiceName)
        return ERROR_INVALID_PARAMETER;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm)
        return GetLastError();

    svc = OpenServiceW(scm, pszServiceName, SERVICE_QUERY_STATUS);
    CloseServiceHandle(scm);
    if (!svc)
        return GetLastError();

    err = ResUtilVerifyService(svc);
    CloseServiceHandle(svc);
    return err;
}

DWORD WINAPI ResUtilSetResourceServiceStartParametersEx(LPCWSTR pszServiceName, SC_HANDLE schSCMHandle,
                                                        LPSC_HANDLE phService, DWORD dwDesiredAccess,
                                                        PLOG_EVENT_ROUTINE pfnLogEvent,
                                                        RESOURCE_HANDLE hResourceHandle)
{
    SC_HANDLE scm = schSCMHandle;
    SC_HANDLE svc;
    DWORD needed = 0, err = ERROR_SUCCESS;
    LPQUERY_SERVICE_CONFIGW cfg = NULL;

    TRACE("(%s, %p, %p, %#lx, %p, %p)\n", debugstr_w(pszServiceName), schSCMHandle, phService,
          dwDesiredAccess, pfnLogEvent, hResourceHandle);

    if (!pszServiceName || !phService)
        return ERROR_INVALID_PARAMETER;

    *phService = NULL;

    if (!scm)
    {
        scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
        if (!scm)
            return GetLastError();
    }

    svc = OpenServiceW(scm, pszServiceName,
                       dwDesiredAccess | SERVICE_QUERY_CONFIG | SERVICE_CHANGE_CONFIG);
    if (!schSCMHandle)
        CloseServiceHandle(scm);

    if (!svc)
    {
        err = GetLastError();
        if (pfnLogEvent)
            pfnLogEvent(hResourceHandle, LOG_ERROR,
                        L"ResUtilSetResourceServiceStartParametersEx: OpenService failed, error %u.\n", err);
        return err;
    }

    QueryServiceConfigW(svc, NULL, 0, &needed);
    if (needed)
    {
        cfg = LocalAlloc(LMEM_FIXED, needed);
        if (!cfg)
        {
            CloseServiceHandle(svc);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        if (QueryServiceConfigW(svc, cfg, needed, &needed))
        {
            if (cfg->dwStartType == SERVICE_DISABLED)
            {
                err = ERROR_SERVICE_DISABLED;
            }
            else if (cfg->dwStartType != SERVICE_DEMAND_START)
            {
                if (!ChangeServiceConfigW(svc, SERVICE_NO_CHANGE, SERVICE_DEMAND_START,
                                          SERVICE_NO_CHANGE, NULL, NULL, NULL, NULL, NULL, NULL, NULL))
                    err = GetLastError();
            }
        }
        else
        {
            err = GetLastError();
        }
        LocalFree(cfg);
    }

    if (err == ERROR_SUCCESS)
        *phService = svc;
    else
        CloseServiceHandle(svc);

    return err;
}

DWORD WINAPI ResUtilSetResourceServiceStartParameters(LPCWSTR pszServiceName, SC_HANDLE schSCMHandle,
                                                      LPSC_HANDLE phService,
                                                      PLOG_EVENT_ROUTINE pfnLogEvent,
                                                      RESOURCE_HANDLE hResourceHandle)
{
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(pszServiceName), schSCMHandle, phService,
          pfnLogEvent, hResourceHandle);

    return ResUtilSetResourceServiceStartParametersEx(pszServiceName, schSCMHandle, phService,
                                                      SERVICE_ALL_ACCESS, pfnLogEvent, hResourceHandle);
}

DWORD WINAPI ResUtilTerminateServiceProcessFromResDll(DWORD dwServicePid, BOOL bOffline,
                                                      PDWORD pdwResourceState,
                                                      PLOG_EVENT_ROUTINE pfnLogEvent,
                                                      RESOURCE_HANDLE hResourceHandle)
{
    HANDLE proc;
    DWORD err = ERROR_SUCCESS;

    TRACE("(%lu, %d, %p, %p, %p)\n", dwServicePid, bOffline, pdwResourceState, pfnLogEvent, hResourceHandle);

    if (pdwResourceState)
        *pdwResourceState = ClusterResourceFailed;

    if (!dwServicePid)
        return ERROR_INVALID_PARAMETER;

    proc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, dwServicePid);
    if (!proc)
    {
        err = GetLastError();
        if (err == ERROR_INVALID_PARAMETER)
        {
            if (pdwResourceState)
                *pdwResourceState = ClusterResourceOffline;
            return ERROR_SUCCESS;
        }
        return err;
    }

    if (!TerminateProcess(proc, 0))
    {
        err = GetLastError();
        if (WaitForSingleObject(proc, 0) == WAIT_OBJECT_0)
            err = ERROR_SUCCESS;
    }
    else
    {
        WaitForSingleObject(proc, 5000);
    }

    CloseHandle(proc);

    if (err == ERROR_SUCCESS && pdwResourceState)
        *pdwResourceState = ClusterResourceOffline;

    return err;
}
