/*
 * Windows Firewall API - legacy Internet Connection Firewall (ICF) helpers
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

#include "firewallapi_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(firewallapi);

DWORD WINAPI IcfConnect(HANDLE *handle)
{
    TRACE("(%p)\n", handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    *handle = FwAlloc(sizeof(DWORD));
    return *handle ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

void WINAPI IcfDisconnect(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    FwFree(handle);
}

DWORD WINAPI IcfAddrChangeNotificationCreate(DWORD flags, HANDLE *handle)
{
    HANDLE evt;

    if (!handle)
        return ERROR_INVALID_PARAMETER;
    evt = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!evt)
        return GetLastError();
    *handle = evt;
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfChangeNotificationCreate(DWORD flags, HANDLE *handle)
{
    return IcfAddrChangeNotificationCreate(flags, handle);
}

void WINAPI IcfChangeNotificationDestroy(HANDLE handle)
{
    if (handle)
        CloseHandle(handle);
}

void WINAPI IcfFreeDynamicFwPorts(void *ports)
{
    FwFree(ports);
}

void WINAPI IcfFreeProfile(void *profile)
{
    FwFree(profile);
}

void WINAPI IcfFreeTickets(void *tickets)
{
    FwFree(tickets);
}

DWORD WINAPI IcfGetCurrentProfileType(HANDLE handle, DWORD *profile_type)
{
    if (!profile_type)
        return ERROR_INVALID_PARAMETER;
    *profile_type = 1; /* ICF_PROFILE_TYPE_STANDARD */
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfGetDynamicFwPorts(HANDLE handle, void **ports)
{
    if (ports) *ports = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfGetOperationalMode(HANDLE handle, DWORD profile_type, DWORD *op_mode)
{
    if (!op_mode)
        return ERROR_INVALID_PARAMETER;
    *op_mode = 0; /* disabled */
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfGetProfile(HANDLE handle, DWORD profile_type, DWORD flags, void **out_profile)
{
    FIXME("(%p, %lu, %#lx, %p) stub\n", handle, profile_type, flags, out_profile);
    if (!out_profile)
        return ERROR_INVALID_PARAMETER;
    *out_profile = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI IcfGetTickets(HANDLE handle, void **tickets)
{
    if (tickets) *tickets = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfIsPortAllowed(HANDLE handle, const WCHAR *image, DWORD ip_ver, WORD port,
                              const WCHAR *local_addr, DWORD proto, BOOL *allowed, BOOL *restricted)
{
    TRACE("(%p, %s, %lu, %u, %s, %lu, %p, %p)\n", handle, debugstr_w(image), ip_ver, port,
          debugstr_w(local_addr), proto, allowed, restricted);
    if (allowed) *allowed = TRUE;
    if (restricted) *restricted = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfOpenDynamicFwPortWithoutSocket(HANDLE handle, DWORD proto, WORD port,
                                               DWORD flags, void *reserved)
{
    FIXME("(%p, %lu, %u, %#lx, %p) stub\n", handle, proto, port, flags, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI IcfSubNetsGetScope(const void *subnets, DWORD *scope)
{
    if (scope) *scope = 0; /* ALL */
    return ERROR_SUCCESS;
}
