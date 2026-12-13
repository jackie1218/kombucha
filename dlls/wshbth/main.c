/*
 * Bluetooth Winsock Helper DLL (wshbth.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winsock2.h"
#include "bthdef.h"
#include "ws2bth.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wshbth);

typedef INT (WINAPI *LPNSPCLEANUP)(LPGUID);
typedef INT (WINAPI *LPNSPLOOKUPSERVICEBEGIN)(LPGUID, LPWSAQUERYSETW, LPWSASERVICECLASSINFOW, DWORD, LPHANDLE);
typedef INT (WINAPI *LPNSPLOOKUPSERVICENEXT)(HANDLE, DWORD, LPDWORD, LPWSAQUERYSETW);
typedef INT (WINAPI *LPNSPLOOKUPSERVICEEND)(HANDLE);
typedef INT (WINAPI *LPNSPSETSERVICE)(LPGUID, LPWSASERVICECLASSINFOW, LPWSAQUERYSETW, WSAESETSERVICEOP, DWORD);
typedef INT (WINAPI *LPNSPINSTALLSERVICECLASS)(LPGUID, LPWSASERVICECLASSINFOW);
typedef INT (WINAPI *LPNSPREMOVESERVICECLASS)(LPGUID, LPGUID);
typedef INT (WINAPI *LPNSPGETSERVICECLASSINFO)(LPGUID, LPDWORD, LPWSASERVICECLASSINFOW);
typedef INT (WINAPI *LPNSPIOCTL)(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPWSACOMPLETION, void *);

typedef struct _NSP_ROUTINE
{
    DWORD                    cbSize;
    DWORD                    dwMajorVersion;
    DWORD                    dwMinorVersion;
    LPNSPCLEANUP             NSPCleanup;
    LPNSPLOOKUPSERVICEBEGIN  NSPLookupServiceBegin;
    LPNSPLOOKUPSERVICENEXT   NSPLookupServiceNext;
    LPNSPLOOKUPSERVICEEND    NSPLookupServiceEnd;
    LPNSPSETSERVICE          NSPSetService;
    LPNSPINSTALLSERVICECLASS NSPInstallServiceClass;
    LPNSPREMOVESERVICECLASS  NSPRemoveServiceClass;
    LPNSPGETSERVICECLASSINFO NSPGetServiceClassInfo;
    LPNSPIOCTL               NSPIoctl;
} NSP_ROUTINE, *LPNSP_ROUTINE;

static const GUID WSHBTH_PROVIDER_GUID =
    {0x9fc73740, 0x830f, 0x454c, {0x9d, 0x05, 0x52, 0x0a, 0x1a, 0x2f, 0x08, 0x3b}};

static INT WINAPI bth_nsp_cleanup(LPGUID provider_id)
{
    TRACE("(%s)\n", debugstr_guid(provider_id));
    return NO_ERROR;
}

static INT WINAPI bth_nsp_lookup_service_begin(LPGUID provider_id, LPWSAQUERYSETW restrictions,
        LPWSASERVICECLASSINFOW info, DWORD flags, LPHANDLE lookup)
{
    FIXME("(%s, %p, %p, %#lx, %p) stub\n", debugstr_guid(provider_id), restrictions,
          info, flags, lookup);
    WSASetLastError(WSASERVICE_NOT_FOUND);
    return SOCKET_ERROR;
}

static INT WINAPI bth_nsp_lookup_service_next(HANDLE lookup, DWORD flags,
        LPDWORD buf_len, LPWSAQUERYSETW results)
{
    WSASetLastError(WSA_E_NO_MORE);
    return SOCKET_ERROR;
}

static INT WINAPI bth_nsp_lookup_service_end(HANDLE lookup)
{
    return NO_ERROR;
}

static INT WINAPI bth_nsp_set_service(LPGUID provider_id, LPWSASERVICECLASSINFOW info,
        LPWSAQUERYSETW reg_info, WSAESETSERVICEOP op, DWORD flags)
{
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI bth_nsp_install_service_class(LPGUID provider_id, LPWSASERVICECLASSINFOW info)
{
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI bth_nsp_remove_service_class(LPGUID provider_id, LPGUID class_id)
{
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI bth_nsp_get_service_class_info(LPGUID provider_id, LPDWORD buf_size,
        LPWSASERVICECLASSINFOW info)
{
    WSASetLastError(WSASERVICE_NOT_FOUND);
    return SOCKET_ERROR;
}

INT WINAPI NSPStartup(LPGUID provider_id, LPNSP_ROUTINE routines)
{
    TRACE("(%s, %p)\n", debugstr_guid(provider_id), routines);
    if (!provider_id || !routines || routines->cbSize < FIELD_OFFSET(NSP_ROUTINE, NSPIoctl))
    {
        WSASetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }
    routines->dwMajorVersion = 1;
    routines->dwMinorVersion = 1;
    routines->NSPCleanup = bth_nsp_cleanup;
    routines->NSPLookupServiceBegin = bth_nsp_lookup_service_begin;
    routines->NSPLookupServiceNext = bth_nsp_lookup_service_next;
    routines->NSPLookupServiceEnd = bth_nsp_lookup_service_end;
    routines->NSPSetService = bth_nsp_set_service;
    routines->NSPInstallServiceClass = bth_nsp_install_service_class;
    routines->NSPRemoveServiceClass = bth_nsp_remove_service_class;
    routines->NSPGetServiceClassInfo = bth_nsp_get_service_class_info;
    if (routines->cbSize >= sizeof(NSP_ROUTINE))
        routines->NSPIoctl = NULL;
    return NO_ERROR;
}

INT WINAPI WSHAddressToString(LPSOCKADDR addr, DWORD addr_len, LPWSAPROTOCOL_INFOW info,
        LPWSTR addr_str, LPDWORD addr_str_len)
{
    const SOCKADDR_BTH *bth = (const SOCKADDR_BTH *)addr;
    WCHAR buf[64];
    ULONGLONG ba;
    int len;

    TRACE("(%p, %lu, %p, %p, %p)\n", addr, addr_len, info, addr_str, addr_str_len);
    if (!addr || !addr_str_len) return WSAEFAULT;
    if (addr_len < sizeof(SOCKADDR_BTH) || bth->addressFamily != AF_BTH)
        return WSAEINVAL;

    ba = bth->btAddr;
    if (bth->port)
    {
        len = swprintf(buf, ARRAY_SIZE(buf), L"(%02X:%02X:%02X:%02X:%02X:%02X):%lu",
                (unsigned)((ba >> 40) & 0xff), (unsigned)((ba >> 32) & 0xff),
                (unsigned)((ba >> 24) & 0xff), (unsigned)((ba >> 16) & 0xff),
                (unsigned)((ba >> 8) & 0xff), (unsigned)(ba & 0xff), bth->port);
    }
    else
    {
        len = swprintf(buf, ARRAY_SIZE(buf), L"(%02X:%02X:%02X:%02X:%02X:%02X)",
                (unsigned)((ba >> 40) & 0xff), (unsigned)((ba >> 32) & 0xff),
                (unsigned)((ba >> 24) & 0xff), (unsigned)((ba >> 16) & 0xff),
                (unsigned)((ba >> 8) & 0xff), (unsigned)(ba & 0xff));
    }
    if (len < 0) return WSAEINVAL;
    if (!addr_str || *addr_str_len < (DWORD)(len + 1))
    {
        *addr_str_len = (DWORD)(len + 1);
        return WSAEFAULT;
    }
    memcpy(addr_str, buf, (len + 1) * sizeof(WCHAR));
    *addr_str_len = (DWORD)(len + 1);
    return NO_ERROR;
}

INT WINAPI WSHStringToAddress(LPWSTR addr_str, DWORD family, LPWSAPROTOCOL_INFOW info,
        LPSOCKADDR addr, LPDWORD addr_len)
{
    SOCKADDR_BTH *bth = (SOCKADDR_BTH *)addr;
    unsigned int b[6];
    ULONG port = 0;
    const WCHAR *p;
    int matched;

    TRACE("(%s, %lu, %p, %p, %p)\n", debugstr_w(addr_str), family, info, addr, addr_len);
    if (!addr_str || !addr || !addr_len) return WSAEFAULT;
    if (family != AF_BTH) return WSAEINVAL;
    if (*addr_len < sizeof(SOCKADDR_BTH))
    {
        *addr_len = sizeof(SOCKADDR_BTH);
        return WSAEFAULT;
    }

    p = addr_str;
    if (*p == '(') p++;
    matched = swscanf(p, L"%2x:%2x:%2x:%2x:%2x:%2x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]);
    if (matched != 6) return WSAEINVAL;

    memset(bth, 0, sizeof(*bth));
    bth->addressFamily = AF_BTH;
    bth->btAddr = ((ULONGLONG)b[0] << 40) | ((ULONGLONG)b[1] << 32) |
                  ((ULONGLONG)b[2] << 24) | ((ULONGLONG)b[3] << 16) |
                  ((ULONGLONG)b[4] << 8)  | (ULONGLONG)b[5];
    p = wcschr(p, ')');
    if (p && p[1] == ':')
    {
        swscanf(p + 2, L"%lu", &port);
        bth->port = port;
    }
    *addr_len = sizeof(SOCKADDR_BTH);
    return NO_ERROR;
}

INT WINAPI WSHEnumProtocols(LPINT protocols, LPWSTR transport_key, LPVOID buf, LPDWORD buf_len)
{
    FIXME("(%p, %s, %p, %p) stub\n", protocols, debugstr_w(transport_key), buf, buf_len);
    if (buf_len) *buf_len = 0;
    return 0;
}

INT WINAPI WSHGetBroadcastSockaddr(PVOID ctx, LPSOCKADDR sockaddr, PINT sockaddr_len)
{
    TRACE("(%p, %p, %p)\n", ctx, sockaddr, sockaddr_len);
    return WSAEOPNOTSUPP;
}

INT WINAPI WSHGetProviderGuid(LPWSTR provider_name, LPGUID provider_guid)
{
    TRACE("(%s, %p)\n", debugstr_w(provider_name), provider_guid);
    if (!provider_guid) return WSAEFAULT;
    *provider_guid = WSHBTH_PROVIDER_GUID;
    return NO_ERROR;
}

INT WINAPI WSHGetSockaddrType(LPSOCKADDR sockaddr, DWORD sockaddr_len, void *sockaddr_info)
{
    const SOCKADDR_BTH *bth = (const SOCKADDR_BTH *)sockaddr;
    DWORD *info = sockaddr_info;

    TRACE("(%p, %lu, %p)\n", sockaddr, sockaddr_len, sockaddr_info);
    if (!sockaddr || !sockaddr_info) return WSAEFAULT;
    if (sockaddr_len < sizeof(SOCKADDR_BTH) || bth->addressFamily != AF_BTH)
        return WSAEINVAL;

    /* SOCKADDR_INFO: { AddressInfo, EndpointInfo } */
    info[0] = (bth->btAddr == 0) ? 2 /* SockaddrAddressInfoWildcard */ : 0 /* Normal */;
    info[1] = (bth->port == 0 || bth->port == BT_PORT_ANY) ? 2 /* Wildcard */ : 0 /* Normal */;
    return NO_ERROR;
}

INT WINAPI WSHGetWildcardSockaddr(PVOID ctx, LPSOCKADDR sockaddr, PINT sockaddr_len)
{
    SOCKADDR_BTH *bth = (SOCKADDR_BTH *)sockaddr;

    TRACE("(%p, %p, %p)\n", ctx, sockaddr, sockaddr_len);
    if (!sockaddr || !sockaddr_len) return WSAEFAULT;
    if (*sockaddr_len < (INT)sizeof(SOCKADDR_BTH))
    {
        *sockaddr_len = sizeof(SOCKADDR_BTH);
        return WSAEFAULT;
    }
    memset(bth, 0, sizeof(*bth));
    bth->addressFamily = AF_BTH;
    bth->port = BT_PORT_ANY;
    *sockaddr_len = sizeof(SOCKADDR_BTH);
    return NO_ERROR;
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

DWORD WINAPI WSHGetWinsockMapping(void *mapping, DWORD mapping_len)
{
    TRACE("(%p, %lu)\n", mapping, mapping_len);
    if (mapping && mapping_len >= sizeof(DWORD) * 5)
    {
        DWORD *hdr = mapping;
        hdr[0] = 1;
        hdr[1] = 3;
        hdr[2] = AF_BTH;
        hdr[3] = SOCK_STREAM;
        hdr[4] = BTHPROTO_RFCOMM;
    }
    return sizeof(DWORD) * 5;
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
