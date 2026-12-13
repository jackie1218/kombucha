/*
 * IEEE 802.1X Supplicant Library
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
#include <stdio.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(onex);

typedef struct _ONEX_SUPPLICANT_PORT_INFO
{
    DWORD raw[531];
} ONEX_SUPPLICANT_PORT_INFO;

C_ASSERT(sizeof(ONEX_SUPPLICANT_PORT_INFO) == 2124);

static LONG onex_init_count;

DWORD WINAPI OneXAddEapAttributes(HANDLE port, void *attrs, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", port, attrs, arg3, arg4);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXAddTLV(HANDLE port, DWORD type, DWORD length, const BYTE *value, void *arg5)
{
    FIXME("(%p, %lu, %lu, %p, %p) stub\n", port, type, length, value, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCompareAuthParams(const void *params1, const void *params2, void *arg3,
        void *arg4, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", params1, params2, arg3, arg4, arg5, arg6, arg7);
    if (!params1 || !params2) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCopyAuthParams(const void *src, void **dst, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", src, dst, arg3);
    if (!src || !dst) return ERROR_INVALID_PARAMETER;
    *dst = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCreateDefaultProfile(DWORD flags, void *arg2, void *arg3, void **profile, void *arg5)
{
    FIXME("(%#lx, %p, %p, %p, %p) stub\n", flags, arg2, arg3, profile, arg5);
    if (profile) *profile = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCreateDefaultProfileWithEapMethodId(DWORD flags, void *arg2, void *arg3,
        void **profile, void *arg5)
{
    FIXME("(%#lx, %p, %p, %p, %p) stub\n", flags, arg2, arg3, profile, arg5);
    if (profile) *profile = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCreateDiscoveryProfiles(DWORD flags, void *arg2, DWORD arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%#lx, %p, %lu, %p, %p, %p, %p) stub\n", flags, arg2, arg3, arg4, arg5, arg6, arg7);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXCreateSupplicantPort(DWORD version, ONEX_SUPPLICANT_PORT_INFO port_info,
        DWORD flags1, void *context, HANDLE *out_port, DWORD flags2)
{
    FIXME("(%lu, %#lx, %#lx, %p, %p, %#lx) stub\n",
          version, port_info.raw[0], flags1, context, out_port, flags2);
    if (version != 1) return ERROR_NOT_SUPPORTED;
    if (!context || !out_port) return ERROR_INVALID_PARAMETER;
    *out_port = NULL;
    return ERROR_NOT_SUPPORTED;
}

#ifdef __i386__
__asm__(".globl _OneXCreateSupplicantPort_i386\n"
        "_OneXCreateSupplicantPort_i386 = _OneXCreateSupplicantPort@2144\n");
#endif

DWORD WINAPI OneXDeInitialize(void *reserved)
{
    TRACE("(%p)\n", reserved);
    if (InterlockedDecrement(&onex_init_count) < 0)
        InterlockedExchange(&onex_init_count, 0);
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXDestroySupplicantPort(HANDLE port, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", port, arg2, arg3);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXForceAuthenticatedState(HANDLE port, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", port, arg2, arg3, arg4);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI OneXFreeAuthParams(void *params)
{
    TRACE("(%p)\n", params);
    if (params)
        HeapFree(GetProcessHeap(), 0, params);
}

void WINAPI OneXFreeMemory(void *mem)
{
    TRACE("(%p)\n", mem);
    if (mem)
        HeapFree(GetProcessHeap(), 0, mem);
}

DWORD WINAPI OneXIndicatePacket(HANDLE port, DWORD packet_len, const BYTE *packet,
        void *arg4, void *arg5)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", port, packet_len, packet, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXIndicateSessionChange(HANDLE port, DWORD event_type, DWORD session_id, void *arg4)
{
    FIXME("(%p, %lu, %lu, %p) stub\n", port, event_type, session_id, arg4);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXInitialize(void *reserved)
{
    TRACE("(%p)\n", reserved);
    InterlockedIncrement(&onex_init_count);
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXQueryAuthParams(HANDLE port, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXQueryPendingUIRequest(HANDLE port, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5, arg6);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI OneXQueryState(HANDLE port, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXQueryStatistics(HANDLE port, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXReasonCodeToString(DWORD reason_code, DWORD buffer_size, LPWSTR buffer, void *reserved)
{
    int written;

    TRACE("(%#lx, %lu, %p, %p)\n", reason_code, buffer_size, buffer, reserved);
    if (!buffer || !buffer_size) return ERROR_INVALID_PARAMETER;
    written = swprintf(buffer, buffer_size, L"OneX reason code 0x%08lx", reason_code);
    if (written < 0)
    {
        buffer[buffer_size - 1] = 0;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXRestartReasonCodeToString(DWORD restart_reason, DWORD buffer_size, LPWSTR buffer,
        void *reserved)
{
    int written;

    TRACE("(%#lx, %lu, %p, %p)\n", restart_reason, buffer_size, buffer, reserved);
    if (!buffer || !buffer_size) return ERROR_INVALID_PARAMETER;
    written = swprintf(buffer, buffer_size, L"OneX restart reason 0x%08lx", restart_reason);
    if (written < 0)
    {
        buffer[buffer_size - 1] = 0;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXSetAuthParams(HANDLE port, void *arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXSetRuntimeState(HANDLE port, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", port, arg2, arg3, arg4);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXStartAuthentication(HANDLE port, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", port, arg2, arg3, arg4);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXStopAuthentication(HANDLE port, void *arg2, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", port, arg2, arg3);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI OneXUIResponse(HANDLE port, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          port, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXUpdatePortProfile(HANDLE port, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5, arg6);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OneXUpdateProfilePostDiscovery(HANDLE port, void *arg2, void *arg3,
        void *arg4, void *arg5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", port, arg2, arg3, arg4, arg5);
    if (!port) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}
