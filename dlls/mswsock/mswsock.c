/*
 * MSWSOCK specific functions
 *
 * Copyright (C) 2003 André Johansen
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winsock2.h"
#include "mswsock.h"
#include "wine/afd.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mswsock);

static LPFN_ACCEPTEX acceptex_fn;
static LPFN_GETACCEPTEXSOCKADDRS acceptexsockaddrs_fn;
static LPFN_TRANSMITFILE transmitfile_fn;
static BOOL initialised;
static HANDLE afd_device_handle;

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls( hinst );
    else if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        HANDLE h = InterlockedExchangePointer( &afd_device_handle, NULL );
        if (h) NtClose( h );
    }
    return TRUE;
}

static HANDLE get_afd_device( void )
{
    HANDLE handle = InterlockedCompareExchangePointer( &afd_device_handle, NULL, NULL );
    if (!handle)
    {
        UNICODE_STRING string = RTL_CONSTANT_STRING( L"\\Device\\Afd" );
        OBJECT_ATTRIBUTES attr;
        IO_STATUS_BLOCK io;
        HANDLE new_handle = NULL;
        NTSTATUS status;

        InitializeObjectAttributes( &attr, &string, 0, NULL, NULL );
        status = NtOpenFile( &new_handle, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE,
                             &attr, &io, 0, FILE_SYNCHRONOUS_IO_NONALERT );
        if (status)
            return NULL;

        handle = InterlockedCompareExchangePointer( &afd_device_handle, new_handle, NULL );
        if (handle)
            NtClose( new_handle );
        else
            handle = new_handle;
    }
    return handle;
}

/* Get pointers to the ws2_32 implementations.
 * NOTE: This assumes that ws2_32 contains only one implementation
 * of these functions, i.e. that you cannot get different functions
 * back by passing another socket in. If that ever changes, we'll need
 * to think about associating the functions with the socket and
 * exposing that information to this dll somehow.
 */
static void get_fn(SOCKET s, GUID* guid, FARPROC* fn)
{
    FARPROC func;
    DWORD len;
    if (!WSAIoctl(s, SIO_GET_EXTENSION_FUNCTION_POINTER, guid, sizeof(*guid),
                  &func, sizeof(func), &len, NULL, NULL))
        *fn = func;
}

static void get_fn_pointers(SOCKET s)
{
    GUID acceptex_guid = WSAID_ACCEPTEX;
    GUID acceptexsockaddrs_guid = WSAID_GETACCEPTEXSOCKADDRS;
    GUID transmitfile_guid = WSAID_TRANSMITFILE;

    get_fn(s, &acceptex_guid, (FARPROC*)&acceptex_fn);
    get_fn(s, &acceptexsockaddrs_guid, (FARPROC*)&acceptexsockaddrs_fn);
    get_fn(s, &transmitfile_guid, (FARPROC*)&transmitfile_fn);
    initialised = TRUE;
}

/***********************************************************************
 *		AcceptEx (MSWSOCK.@)
 *
 * Accept a new connection, retrieving the connected addresses and initial data.
 *
 * listener       [I] Listening socket
 * acceptor       [I] Socket to accept on
 * dest           [O] Destination for initial data
 * dest_len       [I] Size of dest in bytes
 * local_addr_len [I] Number of bytes reserved in dest for local address
 * rem_addr_len   [I] Number of bytes reserved in dest for remote address
 * received       [O] Destination for number of bytes of initial data
 * overlapped     [I] For asynchronous execution
 *
 * RETURNS
 * Success: TRUE
 * Failure: FALSE. Use WSAGetLastError() for details of the error.
 */
BOOL WINAPI AcceptEx(SOCKET listener, SOCKET acceptor, PVOID dest, DWORD dest_len,
                     DWORD local_addr_len, DWORD rem_addr_len, LPDWORD received,
                     LPOVERLAPPED overlapped)
{
    if (!initialised)
        get_fn_pointers(acceptor);

    if (!acceptex_fn)
        return FALSE;

    return acceptex_fn(listener, acceptor, dest, dest_len, local_addr_len,
                       rem_addr_len, received, overlapped);
}

/***********************************************************************
 *		GetAcceptExSockaddrs (MSWSOCK.@)
 *
 * Get information about an accepted socket.
 *
 * data           [O] Destination for the first block of data from AcceptEx()
 * data_len       [I] length of data in bytes
 * local_len      [I] Bytes reserved for local addrinfo
 * rem_len        [I] Bytes reserved for remote addrinfo
 * local_addr     [O] Destination for local sockaddr
 * local_addr_len [I] Size of local_addr
 * rem_addr       [O] Destination for remote sockaddr
 * rem_addr_len   [I] Size of rem_addr
 *
 * RETURNS
 *  Nothing.
 */
VOID WINAPI GetAcceptExSockaddrs(PVOID data, DWORD data_len, DWORD local_len, DWORD rem_len,
                                 struct sockaddr **local_addr, LPINT local_addr_len,
                                 struct sockaddr **rem_addr, LPINT rem_addr_len)
{
    if (acceptexsockaddrs_fn)
        acceptexsockaddrs_fn(data, data_len, local_len, rem_len,
                             local_addr, local_addr_len, rem_addr, rem_addr_len);
}


/***********************************************************************
 *		TransmitFile (MSWSOCK.@)
 *
 * Transmit a file over a socket.
 *
 * PARAMS
 * s          [I] Handle to a connected socket
 * file       [I] Opened file handle for file to send
 * total_len  [I] Total number of file bytes to send
 * chunk_len  [I] Chunk size to send file in (0=default)
 * overlapped [I] For asynchronous operation
 * buffers    [I] Head/tail data, or NULL if none
 * flags      [I] TF_ Flags from mswsock.h
 *
 * RETURNS
 * Success: TRUE
 * Failure: FALSE. Use WSAGetLastError() for details of the error.
 */
BOOL WINAPI TransmitFile(SOCKET s, HANDLE file, DWORD total_len,
                         DWORD chunk_len, LPOVERLAPPED overlapped,
                         LPTRANSMIT_FILE_BUFFERS buffers, DWORD flags)
{
    if (!initialised)
        get_fn_pointers(s);

    if (!transmitfile_fn)
        return FALSE;

    return transmitfile_fn(s, file, total_len, chunk_len, overlapped, buffers, flags);
}

/***********************************************************************
 *		WSARecvEx (MSWSOCK.@)
 */
INT WINAPI WSARecvEx( SOCKET s, char *buf, INT len, INT *flags )
{
    WSABUF wsabuf;
    DWORD received = 0, wsa_flags;
    INT ret;

    TRACE( "(%Id, %p, %d, %p)\n", s, buf, len, flags );

    if (!flags || (len > 0 && !buf))
    {
        WSASetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    if (len < 0)
    {
        WSASetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }

    wsabuf.len = len;
    wsabuf.buf = buf;
    wsa_flags = *flags & ~MSG_PARTIAL;

    ret = WSARecv( s, &wsabuf, 1, &received, &wsa_flags, NULL, NULL );
    if (ret == SOCKET_ERROR)
    {
        if (WSAGetLastError() == WSAEMSGSIZE)
        {
            *flags = wsa_flags | MSG_PARTIAL;
            return received ? (INT)received : len;
        }
        return SOCKET_ERROR;
    }

    *flags = wsa_flags & ~MSG_PARTIAL;
    return (INT)received;
}

/***********************************************************************
 *		dn_expand (MSWSOCK.@)
 */
INT WINAPI dn_expand( const unsigned char *msg, const unsigned char *eomorig,
                      const unsigned char *comp_dn, char *exp_dn, INT length )
{
    const unsigned char *src = comp_dn;
    char *dst = exp_dn;
    char *dst_end;
    INT consumed = -1;
    INT hops = 0;

    TRACE( "(%p, %p, %p, %p, %d)\n", msg, eomorig, comp_dn, exp_dn, length );

    if (!msg || !eomorig || !comp_dn || !exp_dn || length <= 0 || comp_dn < msg || comp_dn >= eomorig)
        return -1;

    dst_end = exp_dn + length;

    while (src < eomorig)
    {
        unsigned char c = *src++;

        if (c == 0)
        {
            if (consumed < 0)
                consumed = (INT)(src - comp_dn);
            if (dst == exp_dn)
            {
                if (dst + 1 >= dst_end) return -1;
                *dst++ = '.';
            }
            *dst = '\0';
            return consumed;
        }

        if ((c & 0xc0) == 0xc0)
        {
            unsigned int offset;

            if (src >= eomorig) return -1;
            if (consumed < 0)
                consumed = (INT)((src + 1) - comp_dn);

            offset = ((c & 0x3f) << 8) | *src;
            if (msg + offset >= eomorig || ++hops > 128)
                return -1;
            src = msg + offset;
            continue;
        }

        if (c & 0xc0)
            return -1;

        if (src + c > eomorig)
            return -1;

        if (dst != exp_dn)
        {
            if (dst + 1 >= dst_end) return -1;
            *dst++ = '.';
        }

        if (dst + c >= dst_end)
            return -1;

        memcpy( dst, src, c );
        dst += c;
        src += c;
    }

    return -1;
}

/***********************************************************************
 *		inet_network (MSWSOCK.@)
 */
ULONG WINAPI inet_network( const char *cp )
{
    ULONG parts[4], val = 0;
    int nparts = 0, i;

    TRACE( "(%s)\n", debugstr_a(cp) );

    if (!cp || !*cp)
        return INADDR_NONE;

    for (;;)
    {
        ULONG part = 0;
        int base = 10;
        const char *start;

        if (nparts >= 4) return INADDR_NONE;

        if (*cp == '0')
        {
            cp++;
            if (*cp == 'x' || *cp == 'X')
            {
                base = 16;
                cp++;
            }
            else
            {
                base = 8;
            }
        }

        start = cp;
        while (*cp)
        {
            int digit;
            if (*cp >= '0' && *cp <= '9')
                digit = *cp - '0';
            else if (base == 16 && *cp >= 'a' && *cp <= 'f')
                digit = *cp - 'a' + 10;
            else if (base == 16 && *cp >= 'A' && *cp <= 'F')
                digit = *cp - 'A' + 10;
            else
                break;

            if (digit >= base)
                return INADDR_NONE;
            part = part * base + digit;
            cp++;
        }

        if (cp == start && base != 8)
            return INADDR_NONE;
        if (part > 0xff)
            return INADDR_NONE;

        parts[nparts++] = part;
        if (*cp == '.')
        {
            cp++;
            if (!*cp) return INADDR_NONE;
        }
        else if (*cp == '\0' || *cp == ' ' || *cp == '\t')
            break;
        else
            return INADDR_NONE;
    }

    for (i = 0; i < nparts; i++)
        val = (val << 8) | parts[i];

    return val;
}

/***********************************************************************
 *		getnetbyname (MSWSOCK.@)
 */
void * WINAPI getnetbyname( const char *name )
{
    TRACE( "(%s)\n", debugstr_a(name) );

    if (!name)
    {
        WSASetLastError( WSAEFAULT );
        return NULL;
    }

    WSASetLastError( WSANO_DATA );
    return NULL;
}

/***********************************************************************
 *		sethostname (MSWSOCK.@)
 */
INT WINAPI sethostname( const char *name, INT namelen )
{
    FIXME( "(%s, %d): stub\n", debugstr_an(name, namelen), namelen );

    if (!name || namelen < 0)
    {
        WSASetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    WSASetLastError( WSAEACCES );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		s_perror (MSWSOCK.@)
 */
void WINAPI s_perror( const char *msg, INT err )
{
    WARN( "%s: error %d\n", debugstr_a(msg), err );
}

/***********************************************************************
 *		rresvport (MSWSOCK.@)
 */
SOCKET WINAPI rresvport( INT *alport )
{
    struct sockaddr_in sin;
    SOCKET s;
    INT port;

    TRACE( "(%p)\n", alport );

    if (!alport)
    {
        WSASetLastError( WSAEFAULT );
        return INVALID_SOCKET;
    }

    s = socket( AF_INET, SOCK_STREAM, 0 );
    if (s == INVALID_SOCKET)
        return INVALID_SOCKET;

    memset( &sin, 0, sizeof(sin) );
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = INADDR_ANY;

    port = *alport;
    if (port < 512 || port >= 1024)
        port = 1023;

    for (; port >= 512; port--)
    {
        sin.sin_port = htons( (USHORT)port );
        if (!bind( s, (struct sockaddr *)&sin, sizeof(sin) ))
        {
            *alport = port;
            return s;
        }
        if (WSAGetLastError() != WSAEADDRINUSE)
            break;
    }

    {
        int err = WSAGetLastError();
        closesocket( s );
        WSASetLastError( err ? err : WSAEADDRINUSE );
        return INVALID_SOCKET;
    }
}

/***********************************************************************
 *		rcmd (MSWSOCK.@)
 */
SOCKET WINAPI rcmd( char **ahost, USHORT inport, const char *locuser,
                    const char *remuser, const char *cmd, SOCKET *fd2p )
{
    FIXME( "(%p, %u, %s, %s, %s, %p): stub\n", ahost, inport,
           debugstr_a(locuser), debugstr_a(remuser), debugstr_a(cmd), fd2p );
    WSASetLastError( WSAEOPNOTSUPP );
    return INVALID_SOCKET;
}

/***********************************************************************
 *		rexec (MSWSOCK.@)
 */
SOCKET WINAPI rexec( char **ahost, USHORT inport, const char *user,
                     const char *passwd, const char *cmd, SOCKET *fd2p )
{
    FIXME( "(%p, %u, %s, %p, %s, %p): stub\n", ahost, inport,
           debugstr_a(user), passwd, debugstr_a(cmd), fd2p );
    WSASetLastError( WSAEOPNOTSUPP );
    return INVALID_SOCKET;
}

/***********************************************************************
 *		GetSocketErrorMessageW (MSWSOCK.@)
 */
WCHAR * WINAPI GetSocketErrorMessageW( DWORD error )
{
    WCHAR *msg = NULL;

    TRACE( "(%lu)\n", error );

    if (!FormatMessageW( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                         FORMAT_MESSAGE_IGNORE_INSERTS,
                         NULL, error, 0, (WCHAR *)&msg, 0, NULL ))
        return NULL;

    return msg;
}

/***********************************************************************
 *		GetAddressByNameW (MSWSOCK.@)
 */
INT WINAPI GetAddressByNameW( DWORD namespace, GUID *service_type, WCHAR *service_name,
                              INT *protocols, DWORD resolution, void *service_async_info,
                              void *csaddr_buffer, DWORD *buffer_length, WCHAR *alias_buffer,
                              DWORD *alias_buffer_length )
{
    FIXME( "(%lu, %s, %s, %p, %#lx, %p, %p, %p, %p, %p): stub\n", namespace,
           debugstr_guid(service_type), debugstr_w(service_name), protocols, resolution,
           service_async_info, csaddr_buffer, buffer_length, alias_buffer, alias_buffer_length );

    if (!buffer_length || !service_type)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_NOT_SUPPORTED );
    return 0;
}

/***********************************************************************
 *		GetAddressByNameA (MSWSOCK.@)
 */
INT WINAPI GetAddressByNameA( DWORD namespace, GUID *service_type, char *service_name,
                              INT *protocols, DWORD resolution, void *service_async_info,
                              void *csaddr_buffer, DWORD *buffer_length, char *alias_buffer,
                              DWORD *alias_buffer_length )
{
    FIXME( "(%lu, %s, %s, %p, %#lx, %p, %p, %p, %p, %p): stub\n", namespace,
           debugstr_guid(service_type), debugstr_a(service_name), protocols, resolution,
           service_async_info, csaddr_buffer, buffer_length, alias_buffer, alias_buffer_length );

    if (!buffer_length || !service_type)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_NOT_SUPPORTED );
    return 0;
}

/***********************************************************************
 *		GetTypeByNameW (MSWSOCK.@)
 */
INT WINAPI GetTypeByNameW( WCHAR *service_name, GUID *service_type )
{
    FIXME( "(%s, %p): stub\n", debugstr_w(service_name), service_type );

    if (!service_name || !service_type)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		GetTypeByNameA (MSWSOCK.@)
 */
INT WINAPI GetTypeByNameA( char *service_name, GUID *service_type )
{
    FIXME( "(%s, %p): stub\n", debugstr_a(service_name), service_type );

    if (!service_name || !service_type)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		GetNameByTypeW (MSWSOCK.@)
 */
INT WINAPI GetNameByTypeW( GUID *service_type, WCHAR *service_name, DWORD name_length )
{
    FIXME( "(%s, %p, %lu): stub\n", debugstr_guid(service_type), service_name, name_length );

    if (!service_type || !service_name || !name_length)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		GetNameByTypeA (MSWSOCK.@)
 */
INT WINAPI GetNameByTypeA( GUID *service_type, char *service_name, DWORD name_length )
{
    FIXME( "(%s, %p, %lu): stub\n", debugstr_guid(service_type), service_name, name_length );

    if (!service_type || !service_name || !name_length)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		GetServiceW (MSWSOCK.@)
 */
INT WINAPI GetServiceW( DWORD namespace, GUID *guid, WCHAR *service_name, DWORD properties,
                        void *buffer, DWORD *buffer_size, void *async_info )
{
    FIXME( "(%lu, %s, %s, %#lx, %p, %p, %p): stub\n", namespace, debugstr_guid(guid),
           debugstr_w(service_name), properties, buffer, buffer_size, async_info );

    if (!guid || !service_name || !buffer_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		GetServiceA (MSWSOCK.@)
 */
INT WINAPI GetServiceA( DWORD namespace, GUID *guid, char *service_name, DWORD properties,
                        void *buffer, DWORD *buffer_size, void *async_info )
{
    FIXME( "(%lu, %s, %s, %#lx, %p, %p, %p): stub\n", namespace, debugstr_guid(guid),
           debugstr_a(service_name), properties, buffer, buffer_size, async_info );

    if (!guid || !service_name || !buffer_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    SetLastError( ERROR_SERVICE_NOT_FOUND );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		SetServiceW (MSWSOCK.@)
 */
INT WINAPI SetServiceW( DWORD namespace, DWORD operation, DWORD flags, void *service_info,
                        void *async_info, DWORD *status_flags )
{
    FIXME( "(%lu, %lu, %#lx, %p, %p, %p): stub\n", namespace, operation, flags,
           service_info, async_info, status_flags );

    if (!service_info)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    if (status_flags) *status_flags = 0;
    SetLastError( ERROR_NOT_SUPPORTED );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		SetServiceA (MSWSOCK.@)
 */
INT WINAPI SetServiceA( DWORD namespace, DWORD operation, DWORD flags, void *service_info,
                        void *async_info, DWORD *status_flags )
{
    FIXME( "(%lu, %lu, %#lx, %p, %p, %p): stub\n", namespace, operation, flags,
           service_info, async_info, status_flags );

    if (!service_info)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return SOCKET_ERROR;
    }

    if (status_flags) *status_flags = 0;
    SetLastError( ERROR_NOT_SUPPORTED );
    return SOCKET_ERROR;
}

/***********************************************************************
 *		MigrateWinsockConfiguration (MSWSOCK.@)
 */
DWORD WINAPI MigrateWinsockConfiguration( void *context, DWORD flags, DWORD reserved )
{
    FIXME( "(%p, %#lx, %#lx): stub\n", context, flags, reserved );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *		ProcessSocketNotifications (MSWSOCK.@)
 */
DWORD WINAPI MSWSOCK_ProcessSocketNotifications( HANDLE completionPort, UINT32 registrationCount,
                                                 SOCK_NOTIFY_REGISTRATION *registrationInfos,
                                                 UINT32 timeoutMs, ULONG completionCount,
                                                 OVERLAPPED_ENTRY *completionPortEntries,
                                                 UINT32 *receivedEntryCount )
{
    HANDLE afd;
    IO_STATUS_BLOCK io;
    NTSTATUS status;
    DWORD err;

    TRACE( "(%p, %u, %p, %u, %lu, %p, %p)\n", completionPort, registrationCount,
           registrationInfos, timeoutMs, completionCount, completionPortEntries,
           receivedEntryCount );

    if (((registrationCount == 0) != (registrationInfos == NULL)) ||
        ((completionCount == 0) != (completionPortEntries == NULL)) ||
        ((receivedEntryCount == NULL) != (completionPortEntries == NULL)) ||
        (timeoutMs != 0 && completionPortEntries == NULL))
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    if (registrationCount > 0)
    {
        struct afd_process_notifications_params *params;
        struct afd_notify_reg *regs;
        ULONG *results;
        size_t in_size, out_size;
        UINT32 i;

        if (registrationCount > (MAXDWORD - sizeof(*params)) / sizeof(*regs))
        {
            SetLastError( WSA_NOT_ENOUGH_MEMORY );
            return WSA_NOT_ENOUGH_MEMORY;
        }

        if (!(afd = get_afd_device()))
        {
            SetLastError( WSAENETDOWN );
            return WSAENETDOWN;
        }

        in_size = sizeof(*params) + registrationCount * sizeof(*regs);
        out_size = registrationCount * sizeof(*results);
        params = HeapAlloc( GetProcessHeap(), 0, in_size );
        results = HeapAlloc( GetProcessHeap(), 0, out_size );
        if (!params || !results)
        {
            HeapFree( GetProcessHeap(), 0, params );
            HeapFree( GetProcessHeap(), 0, results );
            SetLastError( WSA_NOT_ENOUGH_MEMORY );
            return WSA_NOT_ENOUGH_MEMORY;
        }

        params->port = HandleToULong( completionPort );
        params->count = registrationCount;
        regs = (struct afd_notify_reg *)(params + 1);
        for (i = 0; i < registrationCount; ++i)
        {
            regs[i].socket = HandleToULong( (HANDLE)registrationInfos[i].socket );
            regs[i].result = 0;
            regs[i].key = (ULONGLONG)(ULONG_PTR)registrationInfos[i].completionKey;
            regs[i].event_filter = registrationInfos[i].eventFilter;
            regs[i].operation = registrationInfos[i].operation;
            regs[i].trigger_flags = registrationInfos[i].triggerFlags;
            regs[i].reserved = 0;
        }

        status = NtDeviceIoControlFile( afd, NULL, NULL, NULL, &io,
                                        IOCTL_AFD_WINE_PROCESS_NOTIFICATIONS,
                                        params, (ULONG)in_size, results, (ULONG)out_size );
        if (!status)
        {
            for (i = 0; i < registrationCount; ++i)
                registrationInfos[i].registrationResult = results[i];
        }

        HeapFree( GetProcessHeap(), 0, params );
        HeapFree( GetProcessHeap(), 0, results );

        if (status)
        {
            err = RtlNtStatusToDosError( status );
            SetLastError( err );
            return err;
        }
    }

    if (completionCount == 0)
    {
        if (registrationCount == 0 && (afd = get_afd_device()))
        {
            struct afd_process_notifications_params params;

            params.port = HandleToULong( completionPort );
            params.count = 0;
            status = NtDeviceIoControlFile( afd, NULL, NULL, NULL, &io,
                                            IOCTL_AFD_WINE_PROCESS_NOTIFICATIONS,
                                            &params, sizeof(params), NULL, 0 );
            if (status)
            {
                err = RtlNtStatusToDosError( status );
                SetLastError( err );
                return err;
            }
        }
        SetLastError( ERROR_SUCCESS );
        return ERROR_SUCCESS;
    }

    {
        ULONG removed = 0;

        if (GetQueuedCompletionStatusEx( completionPort, completionPortEntries,
                                         completionCount, &removed, 0, FALSE ))
        {
            *receivedEntryCount = removed;
            SetLastError( ERROR_SUCCESS );
            return ERROR_SUCCESS;
        }

        err = GetLastError();
        if (err != WAIT_TIMEOUT)
        {
            *receivedEntryCount = 0;
            SetLastError( err );
            return err;
        }

        if ((afd = get_afd_device()))
        {
            struct afd_process_notifications_params params;

            params.port = HandleToULong( completionPort );
            params.count = 0;
            status = NtDeviceIoControlFile( afd, NULL, NULL, NULL, &io,
                                            IOCTL_AFD_WINE_PROCESS_NOTIFICATIONS,
                                            &params, sizeof(params), NULL, 0 );
            if (status)
            {
                err = RtlNtStatusToDosError( status );
                *receivedEntryCount = 0;
                SetLastError( err );
                return err;
            }
        }

        removed = 0;
        if (GetQueuedCompletionStatusEx( completionPort, completionPortEntries,
                                         completionCount, &removed, timeoutMs, FALSE ))
        {
            *receivedEntryCount = removed;
            SetLastError( ERROR_SUCCESS );
            return ERROR_SUCCESS;
        }

        err = GetLastError();
        *receivedEntryCount = 0;
        SetLastError( err );
        return err;
    }
}

/***********************************************************************
 *      MigrateWinsockConfigurationEx (MSWSOCK.@)
 */
DWORD WINAPI MigrateWinsockConfigurationEx( void *context, DWORD flags, DWORD reserved1,
                                            DWORD reserved2, DWORD reserved3 )
{
    TRACE( "(%p, 0x%lx, 0x%lx, 0x%lx, 0x%lx)\n", context, flags, reserved1, reserved2, reserved3 );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      NPLoadNameSpaces (MSWSOCK.@)
 */
INT WINAPI NPLoadNameSpaces( LPDWORD version, void *ns_routine, LPDWORD buf_len )
{
    TRACE( "(%p, %p, %p)\n", version, ns_routine, buf_len );
    if (!version || !buf_len)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }
    *buf_len = 0;
    return 0;
}

/***********************************************************************
 *      NSPStartup (MSWSOCK.@)
 */
INT WINAPI NSPStartup( LPGUID provider_id, void *nsp_routines )
{
    TRACE( "(%s, %p)\n", debugstr_guid(provider_id), nsp_routines );
    if (!provider_id || !nsp_routines)
    {
        WSASetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }
    WSASetLastError( WSAEINVAL );
    return SOCKET_ERROR;
}

struct wsp_upcall_table_raw
{
    void *fn[15];
};

/***********************************************************************
 *      WSPStartup (MSWSOCK.@)
 */
INT WINAPI WSPStartup( WORD version, void *wsp_data, WSAPROTOCOL_INFOW *protocol_info,
                       struct wsp_upcall_table_raw upcall_table, void *proc_table )
{
    TRACE( "(0x%04x, %p, %p, %p)\n", version, wsp_data, protocol_info, proc_table );
    if (!wsp_data || !protocol_info || !proc_table)
        return WSAEFAULT;
    if (LOBYTE( version ) != 2)
        return WSAVERNOTSUPPORTED;
    return WSAEPROVIDERFAILEDINIT;
}

/***********************************************************************
 *      StartWsdpService (MSWSOCK.@)
 */
DWORD WINAPI StartWsdpService( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      StopWsdpService (MSWSOCK.@)
 */
void WINAPI StopWsdpService( void )
{
    TRACE( "()\n" );
}

/***********************************************************************
 *      ServiceMain (MSWSOCK.@)
 */
void WINAPI ServiceMain( DWORD argc, LPWSTR *argv )
{
    TRACE( "(%lu, %p)\n", argc, argv );
}

/***********************************************************************
 *      SvchostPushServiceGlobals (MSWSOCK.@)
 */
void WINAPI SvchostPushServiceGlobals( void *globals )
{
    TRACE( "(%p)\n", globals );
}
