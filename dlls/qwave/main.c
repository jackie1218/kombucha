/*
 * Copyright 2018 Louis Lenders
 * Copyright 2019 Vijay Kiran Kamuju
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
#include "qos2.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(qwave);

BOOL WINAPI QOSCreateHandle(PQOS_VERSION version, PHANDLE handle)
{
    FIXME("%p %p stub!\n", version, handle);
    if (!version || !((version->MajorVersion == 1) && (version->MinorVersion == 0)) || !handle)
        SetLastError(ERROR_INVALID_PARAMETER);
    else
        SetLastError(ERROR_SERVICE_ALREADY_RUNNING);
    return FALSE;
}

BOOL WINAPI QOSAddSocketToFlow(HANDLE handle, SOCKET socket, PSOCKADDR addr,
                               QOS_TRAFFIC_TYPE traffictype, DWORD flags, PQOS_FLOWID flowid)
{
    FIXME("%p, %Ix, %p, %d, 0x%08lx, %p stub!\n", handle, socket, addr, traffictype, flags, flowid);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSCloseHandle(HANDLE handle)
{
    FIXME("%p stub!\n", handle);
    return FALSE;
}

BOOL WINAPI QOSCancel(HANDLE handle, LPOVERLAPPED overlapped)
{
    FIXME("%p, %p stub!\n", handle, overlapped);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSEnumerateFlows(HANDLE handle, PULONG size, PVOID buffer)
{
    FIXME("%p, %p, %p stub!\n", handle, size, buffer);
    if (!handle || !size)
        SetLastError(ERROR_INVALID_PARAMETER);
    else
        SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSNotifyFlow(HANDLE handle, QOS_FLOWID flow_id, QOS_NOTIFY_FLOW operation,
                          PULONG size, PVOID buffer, DWORD flags, LPOVERLAPPED overlapped)
{
    FIXME("%p, %#lx, %d, %p, %p, %#lx, %p stub!\n", handle, flow_id, operation, size, buffer, flags, overlapped);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSQueryFlow(HANDLE handle, QOS_FLOWID flow_id, QOS_QUERY_FLOW operation,
                         PULONG size, PVOID buffer, DWORD flags, LPOVERLAPPED overlapped)
{
    FIXME("%p, %#lx, %d, %p, %p, %#lx, %p stub!\n", handle, flow_id, operation, size, buffer, flags, overlapped);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSRemoveSocketFromFlow(HANDLE handle, SOCKET socket, QOS_FLOWID flow_id, DWORD flags)
{
    FIXME("%p, %Ix, %#lx, %#lx stub!\n", handle, socket, flow_id, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSSetFlow(HANDLE handle, QOS_FLOWID flow_id, QOS_SET_FLOW operation,
                       ULONG size, PVOID buffer, DWORD flags, LPOVERLAPPED overlapped)
{
    FIXME("%p, %#lx, %d, %lu, %p, %#lx, %p stub!\n", handle, flow_id, operation, size, buffer, flags, overlapped);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSStartTrackingClient(HANDLE handle, PSOCKADDR dest_addr, DWORD flags)
{
    FIXME("%p, %p, %#lx stub!\n", handle, dest_addr, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI QOSStopTrackingClient(HANDLE handle, PSOCKADDR dest_addr, DWORD flags)
{
    FIXME("%p, %p, %#lx stub!\n", handle, dest_addr, flags);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

DWORD WINAPI QDLHPathDiagnostics(void *a1, DWORD a2, void *a3, void *a4, void *a5)
{
    FIXME("%p, %#lx, %p, %p, %p stub!\n", a1, a2, a3, a4, a5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI QDLHStartDiagnosingPath(void *a1, void *a2, void *a3)
{
    FIXME("%p, %p, %p stub!\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

void WINAPI ServiceMain(DWORD argc, WCHAR **argv)
{
    FIXME("%lu, %p stub!\n", argc, argv);
}
