/*
 * NtDll CSRSS client functions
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

typedef struct _CSR_CAPTURE_BUFFER
{
    ULONG Length;
    struct _CSR_CAPTURE_BUFFER *RelatedCaptureBuffer;
    ULONG CountMessagePointers;
    PCHAR FreeSpace;
    ULONG_PTR MessagePointerOffsets[1];
} CSR_CAPTURE_BUFFER, *PCSR_CAPTURE_BUFFER;

/***********************************************************************
 *      CsrAllocateCaptureBuffer   (NTDLL.@)
 */
PVOID WINAPI CsrAllocateCaptureBuffer( ULONG arg_count, ULONG buffer_size )
{
    PCSR_CAPTURE_BUFFER buf;
    ULONG header_size, total_size;

    TRACE( "(%lu, %lu)\n", arg_count, buffer_size );

    if (arg_count > 0x10000 || buffer_size > 0x7fffffff)
        return NULL;

    header_size = FIELD_OFFSET( CSR_CAPTURE_BUFFER, MessagePointerOffsets[arg_count] );
    if (buffer_size > 0x7fffffff - header_size - (arg_count * 4) - 4)
        return NULL;

    total_size = (header_size + buffer_size + (arg_count * 4) + 3) & ~3u;
    buf = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, total_size );
    if (!buf) return NULL;

    buf->Length = total_size;
    buf->CountMessagePointers = 0;
    buf->FreeSpace = (PCHAR)buf + header_size;
    return buf;
}

/***********************************************************************
 *      CsrFreeCaptureBuffer   (NTDLL.@)
 */
void WINAPI CsrFreeCaptureBuffer( PVOID capture_buffer )
{
    TRACE( "(%p)\n", capture_buffer );
    if (capture_buffer)
        RtlFreeHeap( GetProcessHeap(), 0, capture_buffer );
}

/***********************************************************************
 *      CsrAllocateMessagePointer   (NTDLL.@)
 */
ULONG WINAPI CsrAllocateMessagePointer( PVOID capture_buffer, ULONG length, PVOID *pointer )
{
    PCSR_CAPTURE_BUFFER buf = capture_buffer;
    ULONG aligned_len;
    PCHAR end_ptr;

    TRACE( "(%p, %lu, %p)\n", capture_buffer, length, pointer );

    if (!pointer) return 0;
    if (!length || !buf)
    {
        *pointer = NULL;
        return 0;
    }

    aligned_len = (length + 3) & ~3u;
    end_ptr = (PCHAR)buf + buf->Length;
    if (buf->FreeSpace + aligned_len > end_ptr)
    {
        *pointer = NULL;
        return 0;
    }

    *pointer = buf->FreeSpace;
    buf->FreeSpace += aligned_len;
    buf->MessagePointerOffsets[buf->CountMessagePointers++] = (ULONG_PTR)pointer;
    return aligned_len;
}

/***********************************************************************
 *      CsrCaptureMessageBuffer   (NTDLL.@)
 */
void WINAPI CsrCaptureMessageBuffer( PVOID capture_buffer, PVOID buffer, ULONG length, PVOID *captured_buffer )
{
    TRACE( "(%p, %p, %lu, %p)\n", capture_buffer, buffer, length, captured_buffer );

    if (!captured_buffer) return;
    CsrAllocateMessagePointer( capture_buffer, length, captured_buffer );
    if (buffer && length && *captured_buffer)
        memcpy( *captured_buffer, buffer, length );
}

/***********************************************************************
 *      CsrCaptureMessageString   (NTDLL.@)
 */
void WINAPI CsrCaptureMessageString( PVOID capture_buffer, PCSTR string, ULONG length,
                                     ULONG max_length, PSTRING captured_string )
{
    ULONG alloc_len;

    TRACE( "(%p, %p, %lu, %lu, %p)\n", capture_buffer, string, length, max_length, captured_string );

    if (!captured_string) return;

    if (!string || !max_length)
    {
        captured_string->Length = 0;
        captured_string->MaximumLength = (USHORT)max_length;
        captured_string->Buffer = NULL;
        return;
    }

    if (length > max_length) length = max_length;
    captured_string->Length = (USHORT)length;
    alloc_len = CsrAllocateMessagePointer( capture_buffer, max_length, (PVOID *)&captured_string->Buffer );
    captured_string->MaximumLength = (USHORT)alloc_len;
    if (captured_string->Buffer)
    {
        if (length) memcpy( captured_string->Buffer, string, length );
        if (length < alloc_len) captured_string->Buffer[length] = '\0';
    }
}

/***********************************************************************
 *      CsrCaptureTimeout   (NTDLL.@)
 */
PLARGE_INTEGER WINAPI CsrCaptureTimeout( ULONG milliseconds, PLARGE_INTEGER timeout )
{
    if (milliseconds == INFINITE) return NULL;
    if (timeout) timeout->QuadPart = (LONGLONG)milliseconds * -10000;
    return timeout;
}

/***********************************************************************
 *      CsrClientCallServer   (NTDLL.@)
 */
NTSTATUS WINAPI CsrClientCallServer( PVOID api_message, PVOID capture_buffer,
                                     ULONG api_number, ULONG data_length )
{
    FIXME( "(%p, %p, %#lx, %lu): stub\n", api_message, capture_buffer, api_number, data_length );
    return STATUS_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      CsrClientConnectToServer   (NTDLL.@)
 */
NTSTATUS WINAPI CsrClientConnectToServer( PCWSTR object_dir, ULONG server_dll_index,
                                          PVOID connection_info, PULONG connection_info_len,
                                          PBOOLEAN called_from_server )
{
    FIXME( "(%s, %lu, %p, %p, %p): stub\n", debugstr_w(object_dir), server_dll_index,
           connection_info, connection_info_len, called_from_server );
    if (called_from_server) *called_from_server = FALSE;
    return STATUS_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      CsrIdentifyAlertableThread   (NTDLL.@)
 */
NTSTATUS WINAPI CsrIdentifyAlertableThread( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      CsrSetPriorityClass   (NTDLL.@)
 */
NTSTATUS WINAPI CsrSetPriorityClass( HANDLE process, PULONG priority_class )
{
    TRACE( "(%p, %p)\n", process, priority_class );
    return STATUS_INVALID_PARAMETER;
}

/***********************************************************************
 *      CsrGetProcessId   (NTDLL.@)
 */
HANDLE WINAPI CsrGetProcessId( void )
{
    return (HANDLE)0;
}

/***********************************************************************
 *      CsrVerifyRegion   (NTDLL.@)
 */
BOOLEAN WINAPI CsrVerifyRegion( PVOID buffer, ULONG length )
{
    TRACE( "(%p, %lu)\n", buffer, length );
    return buffer != NULL;
}

/***********************************************************************
 *      CsrCaptureMessageMultiUnicodeStringsInPlace   (NTDLL.@)
 */
NTSTATUS WINAPI CsrCaptureMessageMultiUnicodeStringsInPlace( PVOID *capture_buffer,
                                                             ULONG count,
                                                             PUNICODE_STRING *strings )
{
    ULONG i, total = 0;

    TRACE( "(%p, %lu, %p)\n", capture_buffer, count, strings );

    if (!capture_buffer) return STATUS_INVALID_PARAMETER;
    if (!count) return STATUS_SUCCESS;
    if (!strings) return STATUS_INVALID_PARAMETER;

    for (i = 0; i < count; i++)
    {
        if (strings[i]) total += strings[i]->Length + sizeof(WCHAR);
    }

    if (!*capture_buffer)
    {
        *capture_buffer = CsrAllocateCaptureBuffer( count, total );
        if (!*capture_buffer) return STATUS_NO_MEMORY;
    }

    for (i = 0; i < count; i++)
    {
        if (strings[i] && strings[i]->Buffer && strings[i]->Length)
        {
            PVOID copy = NULL;
            CsrCaptureMessageBuffer( *capture_buffer, strings[i]->Buffer,
                                     strings[i]->Length, &copy );
            strings[i]->Buffer = copy;
        }
    }
    return STATUS_SUCCESS;
}
