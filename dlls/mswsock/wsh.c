/*
 * MSWSOCK Windows Sockets Helper (WSH) functions for TCP/IPv4 and TCP/IPv6
 *
 * Clean-room implementation for mswsock.dll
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winsock2.h"
#include "ws2tcpip.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mswsock);

/* Standard WSH sockaddr classification types from wsahelp.h */
typedef enum _SOCKADDR_ADDRESS_INFO
{
    SockaddrAddressInfoNormal = 0,
    SockaddrAddressInfoWildcard,
    SockaddrAddressInfoBroadcast,
    SockaddrAddressInfoLoopback
} SOCKADDR_ADDRESS_INFO;

typedef enum _SOCKADDR_ENDPOINT_INFO
{
    SockaddrEndpointInfoNormal = 0,
    SockaddrEndpointInfoWildcard,
    SockaddrEndpointInfoReserved
} SOCKADDR_ENDPOINT_INFO;

typedef struct _SOCKADDR_INFO
{
    SOCKADDR_ADDRESS_INFO AddressInfo;
    SOCKADDR_ENDPOINT_INFO EndpointInfo;
} SOCKADDR_INFO, *PSOCKADDR_INFO;

typedef struct _WINSOCK_MAPPING_TUPLE
{
    DWORD AddressFamily;
    DWORD SocketType;
    DWORD Protocol;
} WINSOCK_MAPPING_TUPLE;

typedef struct _WINSOCK_MAPPING_HDR
{
    DWORD Rows;
    DWORD Columns;
    WINSOCK_MAPPING_TUPLE Mapping[1];
} WINSOCK_MAPPING_HDR;

struct wsh_socket_ctx
{
    INT family;
    INT type;
    INT protocol;
    DWORD flags;
};

/* MSAFD TCP/IPv4 and TCP/IPv6 provider GUIDs */
static const GUID tcpip4_provider_guid =
    { 0xe70f1aa0, 0xab8b, 0x11cf, { 0x8c, 0xa3, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92 } };
static const GUID tcpip6_provider_guid =
    { 0xf9eab0c0, 0x26d4, 0x11d0, { 0xbb, 0xbf, 0x00, 0xaa, 0x00, 0x6c, 0x34, 0xe4 } };

static const WINSOCK_MAPPING_TUPLE tcpip4_tuples[] =
{
    { AF_INET, SOCK_STREAM, IPPROTO_TCP },
    { AF_INET, SOCK_STREAM, 0 },
    { AF_INET, SOCK_DGRAM,  IPPROTO_UDP },
    { AF_INET, SOCK_DGRAM,  0 },
    { AF_INET, SOCK_RAW,    IPPROTO_ICMP },
    { AF_INET, SOCK_RAW,    0 },
};

static const WINSOCK_MAPPING_TUPLE tcpip6_tuples[] =
{
    { AF_INET6, SOCK_STREAM, IPPROTO_TCP },
    { AF_INET6, SOCK_STREAM, 0 },
    { AF_INET6, SOCK_DGRAM,  IPPROTO_UDP },
    { AF_INET6, SOCK_DGRAM,  0 },
    { AF_INET6, SOCK_RAW,    IPPROTO_ICMPV6 },
    { AF_INET6, SOCK_RAW,    0 },
};

static INT wsh_address_to_string( INT expected_af, SOCKADDR *addr, DWORD addr_len,
                                  WSAPROTOCOL_INFOW *proto, WCHAR *str, DWORD *str_len )
{
    if (!addr || !str_len)
        return WSAEFAULT;
    if (addr->sa_family != expected_af)
        return WSAEAFNOSUPPORT;
    if (WSAAddressToStringW( addr, addr_len, proto, str, str_len ) == SOCKET_ERROR)
        return WSAGetLastError();
    return NO_ERROR;
}

static INT wsh_string_to_address( INT expected_af, WCHAR *str, DWORD af,
                                  WSAPROTOCOL_INFOW *proto, SOCKADDR *addr, DWORD *addr_len )
{
    INT len;
    if (!str || !addr || !addr_len)
        return WSAEFAULT;
    if (af != (DWORD)expected_af)
        return WSAEAFNOSUPPORT;
    len = (INT)*addr_len;
    if (WSAStringToAddressW( str, (INT)af, proto, addr, &len ) == SOCKET_ERROR)
    {
        *addr_len = (DWORD)len;
        return WSAGetLastError();
    }
    *addr_len = (DWORD)len;
    return NO_ERROR;
}

static DWORD wsh_get_mapping( const WINSOCK_MAPPING_TUPLE *tuples, DWORD count,
                              WINSOCK_MAPPING_HDR *mapping, DWORD mapping_len )
{
    DWORD needed = FIELD_OFFSET( WINSOCK_MAPPING_HDR, Mapping ) + count * sizeof(*tuples);
    if (mapping && mapping_len >= needed)
    {
        mapping->Rows = count;
        mapping->Columns = 3;
        memcpy( mapping->Mapping, tuples, count * sizeof(*tuples) );
    }
    return needed;
}

static INT wsh_open_socket_common( INT expected_af, INT *af, INT *type, INT *proto,
                                   DWORD flags, UNICODE_STRING *transport_name,
                                   void **ctx_out, DWORD *notify_events )
{
    struct wsh_socket_ctx *ctx;

    if (!af || !type || !proto || !ctx_out || !notify_events)
        return WSAEINVAL;

    if (*af != expected_af)
        return WSAEAFNOSUPPORT;

    if (*type != SOCK_STREAM && *type != SOCK_DGRAM && *type != SOCK_RAW)
        return WSAESOCKTNOSUPPORT;

    if (*proto == 0)
    {
        if (*type == SOCK_STREAM) *proto = IPPROTO_TCP;
        else if (*type == SOCK_DGRAM) *proto = IPPROTO_UDP;
        else *proto = (expected_af == AF_INET) ? IPPROTO_ICMP : IPPROTO_ICMPV6;
    }

    ctx = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx) );
    if (!ctx)
        return WSAENOBUFS;

    ctx->family = *af;
    ctx->type = *type;
    ctx->protocol = *proto;
    ctx->flags = flags;

    if (transport_name)
    {
        static const WCHAR tcp_dev[] = L"\\Device\\Tcp";
        static const WCHAR udp_dev[] = L"\\Device\\Udp";
        static const WCHAR raw_dev[] = L"\\Device\\RawIp";
        const WCHAR *dev = (*type == SOCK_STREAM) ? tcp_dev :
                           (*type == SOCK_DGRAM) ? udp_dev : raw_dev;
        RtlInitUnicodeString( transport_name, dev );
    }

    *ctx_out = ctx;
    *notify_events = 0;
    return NO_ERROR;
}

static INT wsh_notify_common( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn, DWORD notify_event )
{
    TRACE( "(%p, %Id, %p, %p, 0x%lx)\n", ctx, sock, tdi_addr, tdi_conn, notify_event );
    if (notify_event == 0x80 && ctx) /* WSH_NOTIFY_CLOSE */
        HeapFree( GetProcessHeap(), 0, ctx );
    return NO_ERROR;
}

/* ==================== TCP/IPv4 WSH exports ==================== */

INT WINAPI Tcpip4_WSHAddressToString( SOCKADDR *addr, DWORD addr_len, WSAPROTOCOL_INFOW *proto,
                                      WCHAR *str, DWORD *str_len )
{
    TRACE( "(%p, %lu, %p, %p, %p)\n", addr, addr_len, proto, str, str_len );
    return wsh_address_to_string( AF_INET, addr, addr_len, proto, str, str_len );
}

DWORD WINAPI Tcpip4_WSHEnumProtocols( INT *protocols, WCHAR *key, void *buf, DWORD *buf_len )
{
    TRACE( "(%p, %s, %p, %p)\n", protocols, debugstr_w(key), buf, buf_len );
    if (!buf_len) return 0;
    *buf_len = 0;
    return 0;
}

INT WINAPI Tcpip4_WSHGetBroadcastSockaddr( void *ctx, SOCKADDR *addr, INT *addr_len )
{
    struct sockaddr_in *sin = (struct sockaddr_in *)addr;

    TRACE( "(%p, %p, %p)\n", ctx, addr, addr_len );
    if (!addr || !addr_len) return WSAEFAULT;
    if (*addr_len < (INT)sizeof(*sin))
    {
        *addr_len = sizeof(*sin);
        return WSAEFAULT;
    }
    memset( sin, 0, sizeof(*sin) );
    sin->sin_family = AF_INET;
    sin->sin_addr.s_addr = INADDR_BROADCAST;
    *addr_len = sizeof(*sin);
    return NO_ERROR;
}

INT WINAPI Tcpip4_WSHGetProviderGuid( WCHAR *name, GUID *guid )
{
    TRACE( "(%s, %p)\n", debugstr_w(name), guid );
    if (!name || !guid) return WSAEINVAL;
    *guid = tcpip4_provider_guid;
    return NO_ERROR;
}

INT WINAPI Tcpip4_WSHGetSockaddrType( SOCKADDR *addr, DWORD addr_len, PSOCKADDR_INFO info )
{
    const struct sockaddr_in *sin = (const struct sockaddr_in *)addr;

    TRACE( "(%p, %lu, %p)\n", addr, addr_len, info );
    if (!addr || !info) return WSAEFAULT;
    if (addr_len < sizeof(*sin)) return WSAEFAULT;
    if (sin->sin_family != AF_INET) return WSAEAFNOSUPPORT;

    if (sin->sin_addr.s_addr == INADDR_ANY)
        info->AddressInfo = SockaddrAddressInfoWildcard;
    else if (sin->sin_addr.s_addr == INADDR_BROADCAST)
        info->AddressInfo = SockaddrAddressInfoBroadcast;
    else if ((ntohl( sin->sin_addr.s_addr ) & 0xff000000) == 0x7f000000)
        info->AddressInfo = SockaddrAddressInfoLoopback;
    else
        info->AddressInfo = SockaddrAddressInfoNormal;

    if (sin->sin_port == 0)
        info->EndpointInfo = SockaddrEndpointInfoWildcard;
    else if (ntohs( sin->sin_port ) < 1024)
        info->EndpointInfo = SockaddrEndpointInfoReserved;
    else
        info->EndpointInfo = SockaddrEndpointInfoNormal;

    return NO_ERROR;
}

INT WINAPI Tcpip4_WSHGetSocketInformation( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                                           INT level, INT optname, char *optval, INT *optlen )
{
    TRACE( "(%p, %Id, %p, %p, %d, %d, %p, %p)\n", ctx, sock, tdi_addr, tdi_conn, level, optname, optval, optlen );
    if (!optval || !optlen) return WSAEFAULT;
    if (sock != INVALID_SOCKET && getsockopt( sock, level, optname, optval, optlen ) == 0)
        return NO_ERROR;
    return WSAENOPROTOOPT;
}

INT WINAPI Tcpip4_WSHGetWSAProtocolInfo( WCHAR *provider_name, WSAPROTOCOL_INFOW **info, DWORD *count )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(provider_name), info, count );
    if (!provider_name || !info || !count) return WSAEINVAL;
    *info = NULL;
    *count = 0;
    return WSAEINVAL;
}

INT WINAPI Tcpip4_WSHGetWildcardSockaddr( void *ctx, SOCKADDR *addr, INT *addr_len )
{
    struct sockaddr_in *sin = (struct sockaddr_in *)addr;

    TRACE( "(%p, %p, %p)\n", ctx, addr, addr_len );
    if (!addr || !addr_len) return WSAEFAULT;
    if (*addr_len < (INT)sizeof(*sin))
    {
        *addr_len = sizeof(*sin);
        return WSAEFAULT;
    }
    memset( sin, 0, sizeof(*sin) );
    sin->sin_family = AF_INET;
    sin->sin_addr.s_addr = INADDR_ANY;
    *addr_len = sizeof(*sin);
    return NO_ERROR;
}

DWORD WINAPI Tcpip4_WSHGetWinsockMapping( void *mapping, DWORD mapping_len )
{
    TRACE( "(%p, %lu)\n", mapping, mapping_len );
    return wsh_get_mapping( tcpip4_tuples, ARRAY_SIZE(tcpip4_tuples), mapping, mapping_len );
}

INT WINAPI Tcpip4_WSHIoctl( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                            DWORD code, void *in_buf, DWORD in_len, void *out_buf, DWORD out_len,
                            DWORD *bytes_ret, OVERLAPPED *ov, void *completion, BOOL *needs_completion )
{
    TRACE( "(%p, %Id, 0x%lx)\n", ctx, sock, code );
    if (needs_completion) *needs_completion = FALSE;
    if (bytes_ret) *bytes_ret = 0;
    return WSAEINVAL;
}

INT WINAPI Tcpip4_WSHJoinLeaf( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                               void *leaf_ctx, SOCKET leaf_sock, SOCKADDR *addr, DWORD addr_len,
                               WSABUF *caller_data, WSABUF *callee_data, QOS *sqos, QOS *gqos, DWORD flags )
{
    TRACE( "(%p, %Id, %p, %lu, 0x%lx)\n", ctx, sock, addr, addr_len, flags );
    if (!addr || addr_len < sizeof(struct sockaddr_in))
        return WSAEINVAL;
    return WSAEOPNOTSUPP;
}

INT WINAPI Tcpip4_WSHNotify( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn, DWORD notify_event )
{
    return wsh_notify_common( ctx, sock, tdi_addr, tdi_conn, notify_event );
}

INT WINAPI Tcpip4_WSHOpenSocket( INT *af, INT *type, INT *proto, UNICODE_STRING *transport_name,
                                 void **ctx_out, DWORD *notify_events )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", af, type, proto, transport_name, ctx_out, notify_events );
    return wsh_open_socket_common( AF_INET, af, type, proto, 0, transport_name, ctx_out, notify_events );
}

INT WINAPI Tcpip4_WSHOpenSocket2( INT *af, INT *type, INT *proto, GROUP group, DWORD flags,
                                  UNICODE_STRING *transport_name, void **ctx_out, DWORD *notify_events )
{
    TRACE( "(%p, %p, %p, %u, 0x%lx, %p, %p, %p)\n", af, type, proto, group, flags, transport_name, ctx_out, notify_events );
    return wsh_open_socket_common( AF_INET, af, type, proto, flags, transport_name, ctx_out, notify_events );
}

INT WINAPI Tcpip4_WSHSetSocketInformation( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                                           INT level, INT optname, char *optval, INT optlen )
{
    TRACE( "(%p, %Id, %p, %p, %d, %d, %p, %d)\n", ctx, sock, tdi_addr, tdi_conn, level, optname, optval, optlen );
    if (!optval) return WSAEFAULT;
    if (sock != INVALID_SOCKET && setsockopt( sock, level, optname, optval, optlen ) == 0)
        return NO_ERROR;
    return WSAENOPROTOOPT;
}

INT WINAPI Tcpip4_WSHStringToAddress( WCHAR *str, DWORD af, WSAPROTOCOL_INFOW *proto,
                                      SOCKADDR *addr, DWORD *addr_len )
{
    TRACE( "(%s, %lu, %p, %p, %p)\n", debugstr_w(str), af, proto, addr, addr_len );
    return wsh_string_to_address( AF_INET, str, af, proto, addr, addr_len );
}

/* ==================== TCP/IPv6 WSH exports ==================== */

INT WINAPI Tcpip6_WSHAddressToString( SOCKADDR *addr, DWORD addr_len, WSAPROTOCOL_INFOW *proto,
                                      WCHAR *str, DWORD *str_len )
{
    TRACE( "(%p, %lu, %p, %p, %p)\n", addr, addr_len, proto, str, str_len );
    return wsh_address_to_string( AF_INET6, addr, addr_len, proto, str, str_len );
}

DWORD WINAPI Tcpip6_WSHEnumProtocols( INT *protocols, WCHAR *key, void *buf, DWORD *buf_len )
{
    TRACE( "(%p, %s, %p, %p)\n", protocols, debugstr_w(key), buf, buf_len );
    if (!buf_len) return 0;
    *buf_len = 0;
    return 0;
}

INT WINAPI Tcpip6_WSHGetProviderGuid( WCHAR *name, GUID *guid )
{
    TRACE( "(%s, %p)\n", debugstr_w(name), guid );
    if (!name || !guid) return WSAEINVAL;
    *guid = tcpip6_provider_guid;
    return NO_ERROR;
}

INT WINAPI Tcpip6_WSHGetSockaddrType( SOCKADDR *addr, DWORD addr_len, PSOCKADDR_INFO info )
{
    const struct sockaddr_in6 *sin6 = (const struct sockaddr_in6 *)addr;

    TRACE( "(%p, %lu, %p)\n", addr, addr_len, info );
    if (!addr || !info) return WSAEFAULT;
    if (addr_len < sizeof(*sin6)) return WSAEFAULT;
    if (sin6->sin6_family != AF_INET6) return WSAEAFNOSUPPORT;

    if (IN6_IS_ADDR_UNSPECIFIED( &sin6->sin6_addr ))
        info->AddressInfo = SockaddrAddressInfoWildcard;
    else if (IN6_IS_ADDR_LOOPBACK( &sin6->sin6_addr ))
        info->AddressInfo = SockaddrAddressInfoLoopback;
    else
        info->AddressInfo = SockaddrAddressInfoNormal;

    if (sin6->sin6_port == 0)
        info->EndpointInfo = SockaddrEndpointInfoWildcard;
    else if (ntohs( sin6->sin6_port ) < 1024)
        info->EndpointInfo = SockaddrEndpointInfoReserved;
    else
        info->EndpointInfo = SockaddrEndpointInfoNormal;

    return NO_ERROR;
}

INT WINAPI Tcpip6_WSHGetSocketInformation( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                                           INT level, INT optname, char *optval, INT *optlen )
{
    TRACE( "(%p, %Id, %p, %p, %d, %d, %p, %p)\n", ctx, sock, tdi_addr, tdi_conn, level, optname, optval, optlen );
    if (!optval || !optlen) return WSAEFAULT;
    if (sock != INVALID_SOCKET && getsockopt( sock, level, optname, optval, optlen ) == 0)
        return NO_ERROR;
    return WSAENOPROTOOPT;
}

INT WINAPI Tcpip6_WSHGetWSAProtocolInfo( WCHAR *provider_name, WSAPROTOCOL_INFOW **info, DWORD *count )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(provider_name), info, count );
    if (!provider_name || !info || !count) return WSAEINVAL;
    *info = NULL;
    *count = 0;
    return WSAEINVAL;
}

INT WINAPI Tcpip6_WSHGetWildcardSockaddr( void *ctx, SOCKADDR *addr, INT *addr_len )
{
    struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)addr;

    TRACE( "(%p, %p, %p)\n", ctx, addr, addr_len );
    if (!addr || !addr_len) return WSAEFAULT;
    if (*addr_len < (INT)sizeof(*sin6))
    {
        *addr_len = sizeof(*sin6);
        return WSAEFAULT;
    }
    memset( sin6, 0, sizeof(*sin6) );
    sin6->sin6_family = AF_INET6;
    *addr_len = sizeof(*sin6);
    return NO_ERROR;
}

DWORD WINAPI Tcpip6_WSHGetWinsockMapping( void *mapping, DWORD mapping_len )
{
    TRACE( "(%p, %lu)\n", mapping, mapping_len );
    return wsh_get_mapping( tcpip6_tuples, ARRAY_SIZE(tcpip6_tuples), mapping, mapping_len );
}

INT WINAPI Tcpip6_WSHIoctl( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                            DWORD code, void *in_buf, DWORD in_len, void *out_buf, DWORD out_len,
                            DWORD *bytes_ret, OVERLAPPED *ov, void *completion, BOOL *needs_completion )
{
    TRACE( "(%p, %Id, 0x%lx)\n", ctx, sock, code );
    if (needs_completion) *needs_completion = FALSE;
    if (bytes_ret) *bytes_ret = 0;
    return WSAEINVAL;
}

INT WINAPI Tcpip6_WSHJoinLeaf( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                               void *leaf_ctx, SOCKET leaf_sock, SOCKADDR *addr, DWORD addr_len,
                               WSABUF *caller_data, WSABUF *callee_data, QOS *sqos, QOS *gqos, DWORD flags )
{
    TRACE( "(%p, %Id, %p, %lu, 0x%lx)\n", ctx, sock, addr, addr_len, flags );
    if (!addr || addr_len < sizeof(struct sockaddr_in6))
        return WSAEINVAL;
    return WSAEOPNOTSUPP;
}

INT WINAPI Tcpip6_WSHNotify( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn, DWORD notify_event )
{
    return wsh_notify_common( ctx, sock, tdi_addr, tdi_conn, notify_event );
}

INT WINAPI Tcpip6_WSHOpenSocket( INT *af, INT *type, INT *proto, UNICODE_STRING *transport_name,
                                 void **ctx_out, DWORD *notify_events )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", af, type, proto, transport_name, ctx_out, notify_events );
    return wsh_open_socket_common( AF_INET6, af, type, proto, 0, transport_name, ctx_out, notify_events );
}

INT WINAPI Tcpip6_WSHOpenSocket2( INT *af, INT *type, INT *proto, GROUP group, DWORD flags,
                                  UNICODE_STRING *transport_name, void **ctx_out, DWORD *notify_events )
{
    TRACE( "(%p, %p, %p, %u, 0x%lx, %p, %p, %p)\n", af, type, proto, group, flags, transport_name, ctx_out, notify_events );
    return wsh_open_socket_common( AF_INET6, af, type, proto, flags, transport_name, ctx_out, notify_events );
}

INT WINAPI Tcpip6_WSHSetSocketInformation( void *ctx, SOCKET sock, HANDLE tdi_addr, HANDLE tdi_conn,
                                           INT level, INT optname, char *optval, INT optlen )
{
    TRACE( "(%p, %Id, %p, %p, %d, %d, %p, %d)\n", ctx, sock, tdi_addr, tdi_conn, level, optname, optval, optlen );
    if (!optval) return WSAEFAULT;
    if (sock != INVALID_SOCKET && setsockopt( sock, level, optname, optval, optlen ) == 0)
        return NO_ERROR;
    return WSAENOPROTOOPT;
}

INT WINAPI Tcpip6_WSHStringToAddress( WCHAR *str, DWORD af, WSAPROTOCOL_INFOW *proto,
                                      SOCKADDR *addr, DWORD *addr_len )
{
    TRACE( "(%s, %lu, %p, %p, %p)\n", debugstr_w(str), af, proto, addr, addr_len );
    return wsh_string_to_address( AF_INET6, str, af, proto, addr, addr_len );
}
