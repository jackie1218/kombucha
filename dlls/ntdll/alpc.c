/*
 * Advanced Local Procedure Call
 *
 * Copyright 2026 Zhiyi Zhang for CodeWeavers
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
#include <windef.h>
#include <winternl.h>
#include <ntstatus.h>
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(alpc);

SIZE_T WINAPI AlpcGetHeaderSize(ULONG attribute_flags)
{
    static const struct
    {
        ULONG attribute;
        SIZE_T size;
    } attribute_sizes[] =
    {
        /* Attribute with a higher bit is stored before that with a lower bit */
        {ALPC_MESSAGE_SECURITY_ATTRIBUTE, sizeof(ALPC_SECURITY_ATTR)},
        {ALPC_MESSAGE_VIEW_ATTRIBUTE, sizeof(ALPC_VIEW_ATTR)},
        {ALPC_MESSAGE_CONTEXT_ATTRIBUTE, sizeof(ALPC_CONTEXT_ATTR)},
        {ALPC_MESSAGE_HANDLE_ATTRIBUTE, sizeof(ALPC_HANDLE_ATTR)},
        {ALPC_MESSAGE_TOKEN_ATTRIBUTE, sizeof(ALPC_TOKEN_ATTR)},
        {ALPC_MESSAGE_DIRECT_ATTRIBUTE, sizeof(ALPC_DIRECT_ATTR)},
        {ALPC_MESSAGE_WORK_ON_BEHALF_ATTRIBUTE, sizeof(ALPC_WORK_ON_BEHALF_ATTR)},
    };
    unsigned int i;
    SIZE_T size;

    TRACE("%#lx.\n", attribute_flags);

    size = sizeof(ALPC_MESSAGE_ATTRIBUTES);
    for (i = 0; i < ARRAY_SIZE(attribute_sizes); i++)
    {
        if (attribute_flags & attribute_sizes[i].attribute)
            size += attribute_sizes[i].size;
    }

    return size;
}

void * WINAPI AlpcGetMessageAttribute(ALPC_MESSAGE_ATTRIBUTES *attributes, ULONG attribute_flag)
{
    TRACE("%p, %lx.\n", attributes, attribute_flag);

    /* If no flag is specified */
    if (!attribute_flag)
        return NULL;

    /* If more than one flag is specified */
    if (attribute_flag & (attribute_flag - 1))
        return NULL;

    /* If the specified flag is not in allocated attributes */
    if ((attribute_flag & attributes->AllocatedAttributes & ALPC_MESSAGE_ATTRIBUTE_ALL) != attribute_flag)
        return NULL;

    return (unsigned char *)attributes + AlpcGetHeaderSize(attributes->AllocatedAttributes & ~(attribute_flag | (attribute_flag - 1)));
}

NTSTATUS WINAPI AlpcInitializeMessageAttribute(ULONG attribute_flags, ALPC_MESSAGE_ATTRIBUTES *buffer,
                                               SIZE_T buffer_size, SIZE_T *required_buffer_size)
{
    TRACE("%#lx, %p, %Ix, %p.\n", attribute_flags, buffer, buffer_size, required_buffer_size);

    *required_buffer_size = AlpcGetHeaderSize(attribute_flags);

    if (buffer_size < *required_buffer_size)
        return STATUS_BUFFER_TOO_SMALL;

    if (buffer)
    {
        buffer->AllocatedAttributes = attribute_flags;
        buffer->ValidAttributes = 0;
    }

    return STATUS_SUCCESS;

}

ULONG WINAPI AlpcMaxAllowedMessageLength( void )
{
    return 0xffef;
}

NTSTATUS WINAPI AlpcRegisterCompletionList( HANDLE port_handle, void *buffer, ULONG size,
                                            ULONG concurrency_count, ULONG attribute_flags )
{
    TRACE( "(%p, %p, %lu, %lu, %#lx)\n", port_handle, buffer, size, concurrency_count, attribute_flags );
    if (!port_handle || !buffer || !size) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI AlpcUnregisterCompletionList( HANDLE port_handle )
{
    TRACE( "(%p)\n", port_handle );
    if (!port_handle) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI AlpcRundownCompletionList( HANDLE port_handle )
{
    TRACE( "(%p)\n", port_handle );
    if (!port_handle) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI AlpcAdjustCompletionListConcurrencyCount( HANDLE port_handle, ULONG concurrency_count )
{
    TRACE( "(%p, %lu)\n", port_handle, concurrency_count );
    if (!port_handle) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI AlpcRegisterCompletionListWorkerThread( void *completion_list )
{
    TRACE( "(%p)\n", completion_list );
    return completion_list != NULL;
}

BOOLEAN WINAPI AlpcUnregisterCompletionListWorkerThread( void *completion_list )
{
    TRACE( "(%p)\n", completion_list );
    return completion_list != NULL;
}

void WINAPI AlpcGetCompletionListLastMessageInformation( void *completion_list, ULONG *last_message_id,
                                                         ULONG *last_callback_id )
{
    TRACE( "(%p, %p, %p)\n", completion_list, last_message_id, last_callback_id );
    if (last_message_id) *last_message_id = 0;
    if (last_callback_id) *last_callback_id = 0;
}

ULONG WINAPI AlpcGetOutstandingCompletionListMessageCount( void *completion_list )
{
    TRACE( "(%p)\n", completion_list );
    return 0;
}

void * WINAPI AlpcGetMessageFromCompletionList( void *completion_list, void **message_attributes )
{
    TRACE( "(%p, %p)\n", completion_list, message_attributes );
    if (message_attributes) *message_attributes = NULL;
    return NULL;
}

void WINAPI AlpcFreeCompletionListMessage( void *completion_list, void *message )
{
    TRACE( "(%p, %p)\n", completion_list, message );
}

void * WINAPI AlpcGetCompletionListMessageAttributes( void *completion_list, void *message )
{
    TRACE( "(%p, %p)\n", completion_list, message );
    return NULL;
}
