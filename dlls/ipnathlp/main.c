/*
 * Microsoft NAT Helper Components (ipnathlp.dll, x64-only on Windows 11)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ipnathlp);

#define NH_FIXED_BUFFER_SIZE 16384

ULONG WINAPI NhInitializeBufferManagement(void)
{
    TRACE("()\n");
    return NO_ERROR;
}

ULONG WINAPI NhInitializeTraceManagement(void)
{
    TRACE("()\n");
    return NO_ERROR;
}

void * WINAPI NhAcquireFixedLengthBuffer(void)
{
    TRACE("()\n");
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, NH_FIXED_BUFFER_SIZE);
}

void * WINAPI NhAcquireVariableLengthBuffer(ULONG length)
{
    TRACE("(%lu)\n", length);
    if (!length) length = 1;
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, length);
}

void WINAPI NhReleaseBuffer(void *buffer)
{
    TRACE("(%p)\n", buffer);
    if (buffer) HeapFree(GetProcessHeap(), 0, buffer);
}

ULONG WINAPI NhCreateDatagramSocket(void *component, ULONG address, USHORT port, void **sock_out)
{
    FIXME("(%p, %#lx, %u, %p) stub\n", component, address, port, sock_out);
    if (sock_out) *sock_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NhCreateStreamSocket(ULONG address, void **sock_out)
{
    FIXME("(%#lx, %p) stub\n", address, sock_out);
    if (sock_out) *sock_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI NhDeleteSocket(void *sock)
{
    FIXME("(%p) stub\n", sock);
}

ULONG WINAPI NhAcceptStreamSocket(void *component, void *listen_sock, void *accept_sock,
        void *buffer, void *completion, void *ctx, void *ctx2)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", component, listen_sock, accept_sock,
          buffer, completion, ctx, ctx2);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NhReadDatagramSocket(void *component, void *sock, void *buffer, void *completion,
        void *ctx, void *ctx2)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", component, sock, buffer, completion, ctx, ctx2);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NhReadStreamSocket(void *component, void *sock, void *buffer, ULONG length,
        ULONG offset, void *completion, void *ctx, void *ctx2)
{
    FIXME("(%p, %p, %p, %lu, %lu, %p, %p, %p) stub\n", component, sock, buffer, length,
          offset, completion, ctx, ctx2);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NhWriteDatagramSocket(void *component, void *sock, ULONG addr, USHORT port,
        void *buffer, ULONG length, void *completion, void *ctx)
{
    FIXME("(%p, %p, %#lx, %u, %p, %lu, %p, %p) stub\n", component, sock, addr, port,
          buffer, length, completion, ctx);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NhWriteStreamSocket(void *component, void *sock, void *buffer, ULONG length,
        ULONG offset, void *completion, void *ctx, void *ctx2)
{
    FIXME("(%p, %p, %p, %lu, %lu, %p, %p, %p) stub\n", component, sock, buffer, length,
          offset, completion, ctx, ctx2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RegisterProtocol(void *routing_char, void *support_func)
{
    FIXME("(%p, %p) stub\n", routing_char, support_func);
    return ERROR_NOT_SUPPORTED;
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    FIXME("(%p) stub\n", globals);
}

void WINAPI ServiceMain(DWORD argc, WCHAR **argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}

ULONG WINAPI NatInitializeTranslator(HANDLE *translator_handle)
{
    FIXME("(%p) stub\n", translator_handle);
    if (!translator_handle) return ERROR_INVALID_PARAMETER;
    *translator_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI NatShutdownTranslator(HANDLE translator_handle)
{
    FIXME("(%p) stub\n", translator_handle);
}

ULONG WINAPI NatInitializePortReservation(USHORT block_size, HANDLE *reservation_handle)
{
    FIXME("(%u, %p) stub\n", block_size, reservation_handle);
    if (!reservation_handle) return ERROR_INVALID_PARAMETER;
    *reservation_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI NatShutdownPortReservation(HANDLE reservation_handle)
{
    FIXME("(%p) stub\n", reservation_handle);
}

ULONG WINAPI NatAcquirePortReservation(HANDLE reservation_handle, USHORT port_count,
        USHORT *port_base)
{
    FIXME("(%p, %u, %p) stub\n", reservation_handle, port_count, port_base);
    if (!reservation_handle || !port_base) return ERROR_INVALID_PARAMETER;
    *port_base = 0;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatReleasePortReservation(HANDLE reservation_handle, USHORT port_base,
        USHORT port_count)
{
    FIXME("(%p, %u, %u) stub\n", reservation_handle, port_base, port_count);
    if (!reservation_handle) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI NatCancelDynamicRedirect(HANDLE redirect_handle)
{
    FIXME("(%p) stub\n", redirect_handle);
    if (!redirect_handle) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

ULONG WINAPI NatCancelRedirect(HANDLE translator, UCHAR protocol, ULONG dest_addr,
        USHORT dest_port, ULONG src_addr, USHORT src_port)
{
    FIXME("(%p, %u, %#lx, %u, %#lx, %u) stub\n", translator, protocol, dest_addr, dest_port,
          src_addr, src_port);
    return ERROR_NOT_FOUND;
}

ULONG WINAPI NatCreateDynamicRedirect(DWORD flags, UCHAR protocol, ULONG src_addr,
        USHORT src_port, ULONG new_src_addr, USHORT new_src_port, ULONG restrict_adapter,
        HANDLE *redirect_handle, void *event)
{
    FIXME("(%#lx, %u, %#lx, %u, %#lx, %u, %lu, %p, %p) stub\n", flags, protocol, src_addr,
          src_port, new_src_addr, new_src_port, restrict_adapter, redirect_handle, event);
    if (redirect_handle) *redirect_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatCreateDynamicRedirectEx(DWORD flags, UCHAR protocol, ULONG src_addr,
        USHORT src_port, ULONG new_src_addr, USHORT new_src_port, ULONG restrict_adapter,
        ULONG timeout, HANDLE *redirect_handle, void *event)
{
    FIXME("(%#lx, %u, ..., %lu, %p, %p) stub\n", flags, protocol, timeout, redirect_handle, event);
    if (redirect_handle) *redirect_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatCreateDynamicFullRedirect(DWORD flags, UCHAR protocol, ULONG dest_addr,
        USHORT dest_port, ULONG src_addr, USHORT src_port, ULONG new_dest_addr,
        USHORT new_dest_port, ULONG new_src_addr, USHORT new_src_port, ULONG restrict_adapter,
        HANDLE *redirect_handle, void *event, void *reserved)
{
    FIXME("(%#lx, %u, ..., %p, %p, %p) stub\n", flags, protocol, redirect_handle, event, reserved);
    if (redirect_handle) *redirect_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatCreateRedirect(HANDLE translator, ULONG flags, UCHAR protocol, ULONG dest_addr,
        USHORT dest_port, ULONG src_addr, USHORT src_port, ULONG new_dest_addr,
        USHORT new_dest_port, ULONG new_src_addr, USHORT new_src_port, ULONG restrict_adapter,
        void *completion, void *ctx)
{
    FIXME("(%p, %#lx, %u, ...) stub\n", translator, flags, protocol);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatCreateRedirectEx(HANDLE translator, ULONG flags, UCHAR protocol, ULONG dest_addr,
        USHORT dest_port, ULONG src_addr, USHORT src_port, ULONG new_dest_addr,
        USHORT new_dest_port, ULONG new_src_addr, USHORT new_src_port, ULONG restrict_adapter,
        ULONG restrict_source, void *completion, void *ctx)
{
    FIXME("(%p, %#lx, %u, ..., %lu) stub\n", translator, flags, protocol, restrict_source);
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI NatLookupAndQueryInformationSessionMapping(HANDLE translator, UCHAR protocol,
        ULONG dest_addr, USHORT dest_port, ULONG src_addr, USHORT src_port,
        void *info, ULONG *info_size)
{
    FIXME("(%p, %u, %#lx, %u, %#lx, %u, %p, %p) stub\n", translator, protocol, dest_addr,
          dest_port, src_addr, src_port, info, info_size);
    if (info_size) *info_size = 0;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI NatQueryInformationRedirect(HANDLE translator, UCHAR protocol, ULONG dest_addr,
        USHORT dest_port, ULONG src_addr, USHORT src_port, void *info, ULONG *info_size,
        ULONG info_class)
{
    FIXME("(%p, %u, ..., %p, %p, %lu) stub\n", translator, protocol, info, info_size, info_class);
    if (info_size) *info_size = 0;
    return ERROR_NOT_FOUND;
}

ULONG WINAPI NatQueryInformationRedirectHandle(HANDLE redirect_handle, void *info,
        ULONG *info_size, ULONG info_class)
{
    FIXME("(%p, %p, %p, %lu) stub\n", redirect_handle, info, info_size, info_class);
    if (!redirect_handle || !info_size) return ERROR_INVALID_PARAMETER;
    *info_size = 0;
    return ERROR_INVALID_HANDLE;
}
