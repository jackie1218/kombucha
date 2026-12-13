/*
 * QoS Winsock Helper DLL (wshqos.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winsock2.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wshqos);

static const GUID WSHQOS_PROVIDER_GUID =
    {0x9d60a9e0, 0x337a, 0x11d0, {0xbd, 0x88, 0x00, 0x00, 0xc0, 0x82, 0xe6, 0x9a}};

INT WINAPI WSHAddressToString(LPSOCKADDR addr, DWORD addr_len, LPWSAPROTOCOL_INFOW info,
        LPWSTR addr_str, LPDWORD addr_str_len)
{
    TRACE("(%p, %lu, %p, %p, %p)\n", addr, addr_len, info, addr_str, addr_str_len);
    if (!addr || !addr_str_len) return WSAEFAULT;
    return WSAAddressToStringW(addr, addr_len, info, addr_str, addr_str_len)
            ? WSAGetLastError() : NO_ERROR;
}

INT WINAPI WSHStringToAddress(LPWSTR addr_str, DWORD family, LPWSAPROTOCOL_INFOW info,
        LPSOCKADDR addr, LPDWORD addr_len)
{
    INT len;
    INT ret;

    TRACE("(%s, %lu, %p, %p, %p)\n", debugstr_w(addr_str), family, info, addr, addr_len);
    if (!addr_str || !addr || !addr_len) return WSAEFAULT;
    len = (INT)*addr_len;
    ret = WSAStringToAddressW(addr_str, (INT)family, info, addr, &len);
    *addr_len = (DWORD)len;
    return ret ? WSAGetLastError() : NO_ERROR;
}

INT WINAPI WSHEnumProtocols(LPINT protocols, LPWSTR transport_key, LPVOID buf, LPDWORD buf_len)
{
    FIXME("(%p, %s, %p, %p) stub\n", protocols, debugstr_w(transport_key), buf, buf_len);
    if (buf_len) *buf_len = 0;
    return 0;
}

INT WINAPI WSHGetProviderGuid(LPWSTR provider_name, LPGUID provider_guid)
{
    TRACE("(%s, %p)\n", debugstr_w(provider_name), provider_guid);
    if (!provider_guid) return WSAEFAULT;
    *provider_guid = WSHQOS_PROVIDER_GUID;
    return NO_ERROR;
}

INT WINAPI WSHGetSockaddrType(LPSOCKADDR sockaddr, DWORD sockaddr_len, void *sockaddr_info)
{
    FIXME("(%p, %lu, %p) stub\n", sockaddr, sockaddr_len, sockaddr_info);
    if (!sockaddr || !sockaddr_info) return WSAEFAULT;
    return WSAEINVAL;
}

INT WINAPI WSHGetSocketInformation(PVOID ctx, SOCKET sock, HANDLE addr_obj, HANDLE conn_obj,
        INT level, INT optname, PCHAR optval, PINT optlen)
{
    FIXME("(%p, %Ix, %p, %p, %d, %d, %p, %p) stub\n", ctx, sock, addr_obj, conn_obj,
          level, optname, optval, optlen);
    return WSAENOPROTOOPT;
}

INT WINAPI WSHSetSocketInformation(PVOID ctx, SOCKET sock, HANDLE addr_obj, HANDLE conn_obj,
        INT level, INT optname, PCHAR optval, INT optlen)
{
    FIXME("(%p, %Ix, %p, %p, %d, %d, %p, %d) stub\n", ctx, sock, addr_obj, conn_obj,
          level, optname, optval, optlen);
    return WSAENOPROTOOPT;
}

INT WINAPI WSHGetWSAProtocolInfo(LPWSTR provider_name, LPWSAPROTOCOL_INFOW *info, LPDWORD count)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(provider_name), info, count);
    if (info) *info = NULL;
    if (count) *count = 0;
    return NO_ERROR;
}

INT WINAPI WSHGetWildcardSockaddr(PVOID ctx, LPSOCKADDR sockaddr, PINT sockaddr_len)
{
    FIXME("(%p, %p, %p) stub\n", ctx, sockaddr, sockaddr_len);
    if (!sockaddr || !sockaddr_len) return WSAEFAULT;
    return WSAEINVAL;
}

DWORD WINAPI WSHGetWinsockMapping(void *mapping, DWORD mapping_len)
{
    FIXME("(%p, %lu) stub\n", mapping, mapping_len);
    if (mapping && mapping_len >= sizeof(DWORD) * 2)
    {
        DWORD *hdr = mapping;
        hdr[0] = 0;
        hdr[1] = 3;
    }
    return sizeof(DWORD) * 2;
}

INT WINAPI WSHIoctl(PVOID ctx, SOCKET sock, HANDLE addr_obj, HANDLE conn_obj, DWORD ioctl_code,
        LPVOID in_buf, DWORD in_len, LPVOID out_buf, DWORD out_len, LPDWORD bytes_ret,
        LPWSAOVERLAPPED ovl, LPWSAOVERLAPPED_COMPLETION_ROUTINE comp, LPBOOL needs_completion)
{
    FIXME("(%p, %Ix, %#lx, ...) stub\n", ctx, sock, ioctl_code);
    if (bytes_ret) *bytes_ret = 0;
    if (needs_completion) *needs_completion = FALSE;
    return WSAEINVAL;
}

INT WINAPI WSHJoinLeaf(PVOID ctx, SOCKET sock, HANDLE addr_obj, HANDLE conn_obj,
        PVOID leaf_ctx, SOCKET leaf_sock, LPSOCKADDR addr, DWORD addr_len,
        LPWSABUF caller_data, LPWSABUF callee_data, LPQOS sqos, LPQOS gqos, DWORD flags)
{
    FIXME("(%p, %Ix, ..., %#lx) stub\n", ctx, sock, flags);
    return WSAEINVAL;
}

INT WINAPI WSHNotify(PVOID ctx, SOCKET sock, HANDLE addr_obj, HANDLE conn_obj, DWORD event)
{
    TRACE("(%p, %Ix, %p, %p, %#lx)\n", ctx, sock, addr_obj, conn_obj, event);
    return NO_ERROR;
}

INT WINAPI WSHOpenSocket(PINT family, PINT type, PINT protocol, PUNICODE_STRING device_name,
        PVOID *ctx, PDWORD events)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", family, type, protocol, device_name, ctx, events);
    return WSAEAFNOSUPPORT;
}

INT WINAPI WSHOpenSocket2(PINT family, PINT type, PINT protocol, GROUP group, DWORD flags,
        PUNICODE_STRING device_name, PVOID *ctx, PDWORD events)
{
    FIXME("(%p, %p, %p, %u, %#lx, %p, %p, %p) stub\n", family, type, protocol, group,
          flags, device_name, ctx, events);
    return WSAEAFNOSUPPORT;
}
