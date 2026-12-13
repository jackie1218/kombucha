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

#if 0
#pragma makedep unix
#endif

#include "ntstatus.h"
#include "wine/debug.h"
#include "wine/server.h"
#include "unix_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(alpc);

NTSTATUS WINAPI NtAlpcAcceptConnectPort( HANDLE *communication_port, HANDLE connection_port,
                                         DWORD flags, OBJECT_ATTRIBUTES *obj_attr,
                                         ALPC_PORT_ATTRIBUTES *port_attr, void *port_context,
                                         ALPC_PORT_MESSAGE *send_msg,
                                         ALPC_MESSAGE_ATTRIBUTES *send_msg_attr, BOOLEAN accept )
{
    FIXME( "%p, %p, %#x, %p, %p, %p, %p, %p, %d stub!\n", communication_port, connection_port,
           (unsigned int)flags, obj_attr, port_attr, port_context, send_msg, send_msg_attr, accept );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtAlpcConnectPort( HANDLE *port_handle, UNICODE_STRING *port_name,
                                   OBJECT_ATTRIBUTES *obj_attr, ALPC_PORT_ATTRIBUTES *port_attr,
                                   DWORD flags, PSID required_server_sid,
                                   ALPC_PORT_MESSAGE *connect_msg, SIZE_T *connect_msg_size,
                                   ALPC_MESSAGE_ATTRIBUTES *send_msg_attr,
                                   ALPC_MESSAGE_ATTRIBUTES *recv_msg_attr, LARGE_INTEGER *timeout )
{
    FIXME( "%p, %s, %p, %p, %#x, %p, %p, %p, %p, %p, %p stub!\n", port_handle,
           debugstr_us( port_name ), obj_attr, port_attr, (unsigned int)flags, required_server_sid,
           connect_msg, connect_msg_size, send_msg_attr, recv_msg_attr, timeout );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtAlpcCreatePort( HANDLE *port_handle, OBJECT_ATTRIBUTES *attr, ALPC_PORT_ATTRIBUTES *port_attr )
{
    struct object_attributes *objattr = NULL;
    unsigned int status;
    data_size_t len = 0;

    TRACE( "%p, %p, %p.\n", port_handle, attr, port_attr );

    if (!port_handle) return STATUS_ACCESS_VIOLATION;

    *port_handle = NULL;

    if (port_attr)
        TRACE( "port attributes: flags %#x qos (length %#x impersonation_level %d tracking_mode %d "
               "effective only %d) max_msg_length %#lx memory_bandwidth %#lx max_pool_usage %#lx "
               "max_section_size %#lx max_view_size %#lx max_total_section_size %#lx.\n",
               port_attr->Flags, port_attr->SecurityQos.Length, port_attr->SecurityQos.ImpersonationLevel,
               port_attr->SecurityQos.ContextTrackingMode, port_attr->SecurityQos.EffectiveOnly,
               port_attr->MaxMessageLength, port_attr->MemoryBandwidth, port_attr->MaxPoolUsage,
               port_attr->MaxSectionSize, port_attr->MaxViewSize, port_attr->MaxTotalSectionSize );

    if (port_attr && port_attr->Flags & 0x100000) return STATUS_INVALID_PARAMETER;

    if (attr)
    {
        if (attr->ObjectName) TRACE( "name %s.\n", debugstr_us( attr->ObjectName ) );
        if ((status = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return status;
    }

    SERVER_START_REQ( alpc_create_port )
    {
        if (port_attr)
        {
            req->flags = port_attr->Flags;
            req->max_msg_len = port_attr->MaxMessageLength;
        }
        else
        {
            req->flags = 0;
            req->max_msg_len = 65535;
        }
        wine_server_add_data( req, objattr, len );
        if (!(status = wine_server_call( req )))
        {
            *port_handle = wine_server_ptr_handle( reply->handle );
            TRACE( "created %p.\n", *port_handle );
        }
        else
        {
            WARN( "status %#x.\n", status );
        }
    }
    SERVER_END_REQ;
    free( objattr );
    return status;
}

NTSTATUS WINAPI NtAlpcDisconnectPort( HANDLE port_handle, ULONG flags )
{
    FIXME( "%p, %#x stub!\n", port_handle, (unsigned int)flags );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtAlpcSendWaitReceivePort( HANDLE port_handle, ULONG flags,
                                           ALPC_PORT_MESSAGE *send_msg,
                                           ALPC_MESSAGE_ATTRIBUTES *send_msg_attr,
                                           ALPC_PORT_MESSAGE *recv_msg, SIZE_T *recv_buffer_size,
                                           ALPC_MESSAGE_ATTRIBUTES *recv_msg_attr,
                                           LARGE_INTEGER *timeout )
{
    FIXME( "%p, %#x, %p, %p, %p, %p, %p, %p stub!\n", port_handle, (unsigned int)flags, send_msg,
           send_msg_attr, recv_msg, recv_buffer_size, recv_msg_attr, timeout );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtAlpcImpersonateClientOfPort( HANDLE port_handle, ALPC_PORT_MESSAGE *msg, void *reserved )
{
    FIXME( "%p, %p, %p stub!\n", port_handle, msg, reserved );
    return STATUS_NOT_IMPLEMENTED;
}


NTSTATUS WINAPI NtAlpcCancelMessage( HANDLE port, ULONG flags, PVOID context )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, context );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcConnectPortEx( HANDLE *port_handle, OBJECT_ATTRIBUTES *conn_attr,
                                     OBJECT_ATTRIBUTES *obj_attr, ALPC_PORT_ATTRIBUTES *port_attr,
                                     ULONG flags, PSECURITY_DESCRIPTOR server_sd,
                                     ALPC_PORT_MESSAGE *connect_msg, SIZE_T *connect_msg_size,
                                     ALPC_MESSAGE_ATTRIBUTES *out_attr, ALPC_MESSAGE_ATTRIBUTES *in_attr,
                                     LARGE_INTEGER *timeout )
{
    TRACE( "(%p, %p, %p, %p, %#x, %p, %p, %p, %p, %p, %p)\n", port_handle, conn_attr, obj_attr,
           port_attr, (unsigned int)flags, server_sd, connect_msg, connect_msg_size, out_attr, in_attr, timeout );
    return NtAlpcConnectPort( port_handle, conn_attr ? conn_attr->ObjectName : NULL, obj_attr, port_attr,
                              flags, NULL, connect_msg, connect_msg_size, out_attr, in_attr, timeout );
}

NTSTATUS WINAPI NtAlpcCreatePortSection( HANDLE port, ULONG flags, HANDLE section, SIZE_T section_size,
                                         HANDLE *alpc_section, SIZE_T *actual_size )
{
    FIXME( "(%p, %#x, %p, %zu, %p, %p) stub\n", port, (unsigned int)flags, section, section_size,
           alpc_section, actual_size );
    if (!alpc_section) return STATUS_INVALID_PARAMETER;
    *alpc_section = NULL;
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcCreateResourceReserve( HANDLE port, ULONG flags, SIZE_T msg_size, HANDLE *resource_id )
{
    FIXME( "(%p, %#x, %zu, %p) stub\n", port, (unsigned int)flags, msg_size, resource_id );
    if (!resource_id) return STATUS_INVALID_PARAMETER;
    *resource_id = NULL;
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcCreateSectionView( HANDLE port, ULONG flags, ALPC_VIEW_ATTR *view_attr )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, view_attr );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcCreateSecurityContext( HANDLE port, ULONG flags, ALPC_SECURITY_ATTR *sec_attr )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, sec_attr );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcDeletePortSection( HANDLE port, ULONG flags, HANDLE section )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, section );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcDeleteResourceReserve( HANDLE port, ULONG flags, HANDLE resource_id )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, resource_id );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcDeleteSectionView( HANDLE port, ULONG flags, PVOID view_base )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, view_base );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcDeleteSecurityContext( HANDLE port, ULONG flags, HANDLE context )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, context );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcImpersonateClientContainerOfPort( HANDLE port, ALPC_PORT_MESSAGE *msg, ULONG flags )
{
    FIXME( "(%p, %p, %#x) stub\n", port, msg, (unsigned int)flags );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcOpenSenderProcess( HANDLE *process, HANDLE port, ALPC_PORT_MESSAGE *msg,
                                         ULONG flags, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %p, %p, %#x, %#x, %p) stub\n", process, port, msg, (unsigned int)flags, (unsigned int)access, attr );
    if (!process) return STATUS_ACCESS_VIOLATION;
    *process = NULL;
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcOpenSenderThread( HANDLE *thread, HANDLE port, ALPC_PORT_MESSAGE *msg,
                                        ULONG flags, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %p, %p, %#x, %#x, %p) stub\n", thread, port, msg, (unsigned int)flags, (unsigned int)access, attr );
    if (!thread) return STATUS_ACCESS_VIOLATION;
    *thread = NULL;
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcQueryInformation( HANDLE port, ULONG info_class, PVOID info, ULONG length, ULONG *ret_len )
{
    FIXME( "(%p, %u, %p, %u, %p) stub\n", port, (unsigned int)info_class, info, (unsigned int)length, ret_len );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcQueryInformationMessage( HANDLE port, ALPC_PORT_MESSAGE *msg, ULONG info_class,
                                               PVOID info, ULONG length, ULONG *ret_len )
{
    FIXME( "(%p, %p, %u, %p, %u, %p) stub\n", port, msg, (unsigned int)info_class, info, (unsigned int)length, ret_len );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcRevokeSecurityContext( HANDLE port, ULONG flags, HANDLE context )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, context );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcSetInformation( HANDLE port, ULONG info_class, PVOID info, ULONG length )
{
    FIXME( "(%p, %u, %p, %u) stub\n", port, (unsigned int)info_class, info, (unsigned int)length );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtCreateWaitablePort( HANDLE *handle, OBJECT_ATTRIBUTES *attr, ULONG max_conn_len,
                                      ULONG max_msg_len, ULONG max_pool_usage )
{
    FIXME( "(%p, %p, %u, %u, %u) stub\n", handle, attr, (unsigned int)max_conn_len,
           (unsigned int)max_msg_len, (unsigned int)max_pool_usage );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtQueryInformationPort( HANDLE port, PORT_INFORMATION_CLASS info_class,
                                        PVOID info, ULONG length, ULONG *ret_len )
{
    FIXME( "(%p, %u, %p, %u, %p) stub\n", port, info_class, info, (unsigned int)length, ret_len );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtReplyWaitReplyPort( HANDLE port, LPC_MESSAGE *msg )
{
    FIXME( "(%p, %p) stub\n", port, msg );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtRequestPort( HANDLE port, LPC_MESSAGE *msg )
{
    FIXME( "(%p, %p) stub\n", port, msg );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtQueryPortInformationProcess( void )
{
    TRACE( "()\n" );
    return STATUS_SUCCESS;
}
