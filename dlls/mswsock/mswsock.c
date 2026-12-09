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
INT WINAPI WSARecvEx(
	SOCKET s,   /* [in] Descriptor identifying a connected socket */
	char *buf,  /* [out] Buffer for the incoming data */
	INT len,    /* [in] Length of buf, in bytes */
        INT *flags) /* [in/out] Indicator specifying whether the message is
	               fully or partially received for datagram sockets */
{
    FIXME("not implemented\n");
    
    return SOCKET_ERROR;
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
