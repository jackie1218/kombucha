/*
 * Advanced Local Procedure Call
 *
 * Copyright 2026 Zhiyi Zhang for CodeWeavers
 * Copyright 2026 Kombucha contributors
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

#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"
#include "wine/server.h"
#include "unix_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(alpc);

struct alpc_port_associate_completion_port
{
    void  *CompletionKey;
    HANDLE CompletionPort;
};

static SIZE_T alpc_attr_size_for_mask( ULONG mask )
{
    SIZE_T size = 0;

    if (mask & ALPC_MESSAGE_SECURITY_ATTRIBUTE)       size += sizeof(ALPC_SECURITY_ATTR);
    if (mask & ALPC_MESSAGE_VIEW_ATTRIBUTE)           size += sizeof(ALPC_VIEW_ATTR);
    if (mask & ALPC_MESSAGE_CONTEXT_ATTRIBUTE)        size += sizeof(ALPC_CONTEXT_ATTR);
    if (mask & ALPC_MESSAGE_HANDLE_ATTRIBUTE)         size += sizeof(ALPC_HANDLE_ATTR);
    if (mask & ALPC_MESSAGE_TOKEN_ATTRIBUTE)          size += sizeof(ALPC_TOKEN_ATTR);
    if (mask & ALPC_MESSAGE_DIRECT_ATTRIBUTE)         size += sizeof(ALPC_DIRECT_ATTR);
    if (mask & ALPC_MESSAGE_WORK_ON_BEHALF_ATTRIBUTE) size += sizeof(ALPC_WORK_ON_BEHALF_ATTR);
    return size;
}

static void *alpc_get_attr_ptr( ALPC_MESSAGE_ATTRIBUTES *attrs, ULONG flag )
{
    ULONG higher;

    if (!attrs || !(attrs->AllocatedAttributes & flag)) return NULL;
    higher = attrs->AllocatedAttributes & ~(flag | (flag - 1));
    return (char *)attrs + sizeof(ALPC_MESSAGE_ATTRIBUTES) + alpc_attr_size_for_mask( higher );
}

static void alpc_extract_send_attrs( ALPC_MESSAGE_ATTRIBUTES *attrs, HANDLE *send_handle,
                                     ULONG *handle_flags, ACCESS_MASK *handle_access,
                                     ULONG_PTR *msg_context, ULONG *valid_attrs )
{
    *send_handle   = NULL;
    *handle_flags  = 0;
    *handle_access = 0;
    *msg_context   = 0;
    *valid_attrs   = 0;

    if (!attrs) return;
    *valid_attrs = attrs->ValidAttributes & attrs->AllocatedAttributes;

    if (*valid_attrs & ALPC_MESSAGE_HANDLE_ATTRIBUTE)
    {
        ALPC_HANDLE_ATTR *ha = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_HANDLE_ATTRIBUTE );
        if (ha)
        {
            *handle_flags = ha->Flags;
            if (!(ha->Flags & 0x20000)) /* not indirect array */
            {
                *send_handle   = ha->Handle;
                *handle_access = ha->DesiredAccess;
            }
            else
            {
                FIXME( "indirect ALPC_HANDLE_ATTR array (flags %#x) not yet supported\n", (unsigned int)ha->Flags );
            }
        }
    }

    if (*valid_attrs & ALPC_MESSAGE_CONTEXT_ATTRIBUTE)
    {
        ALPC_CONTEXT_ATTR *ca = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_CONTEXT_ATTRIBUTE );
        if (ca) *msg_context = (ULONG_PTR)ca->MessageContext;
    }
}

static void alpc_fill_recv_attrs( ALPC_MESSAGE_ATTRIBUTES *attrs, ULONG valid_attrs,
                                  ULONG_PTR port_context, ULONG_PTR msg_context,
                                  ULONG sequence, ULONG msg_id, ULONG callback_id,
                                  HANDLE recv_handle, ULONG handle_flags )
{
    if (!attrs) return;
    attrs->ValidAttributes = 0;

    if (attrs->AllocatedAttributes & ALPC_MESSAGE_CONTEXT_ATTRIBUTE)
    {
        ALPC_CONTEXT_ATTR *ca = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_CONTEXT_ATTRIBUTE );
        if (ca)
        {
            ca->PortContext    = (void *)port_context;
            ca->MessageContext = (void *)msg_context;
            ca->Sequence       = sequence;
            ca->MessageId      = msg_id;
            ca->CallbackId     = callback_id;
            attrs->ValidAttributes |= ALPC_MESSAGE_CONTEXT_ATTRIBUTE;
        }
    }

    if (recv_handle && (attrs->AllocatedAttributes & ALPC_MESSAGE_HANDLE_ATTRIBUTE))
    {
        ALPC_HANDLE_ATTR *ha = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_HANDLE_ATTRIBUTE );
        if (ha)
        {
            ha->Flags         = handle_flags & ~0x20000u;
            ha->Handle        = recv_handle;
            ha->ObjectType    = 0;
            ha->DesiredAccess = 0;
            attrs->ValidAttributes |= ALPC_MESSAGE_HANDLE_ATTRIBUTE;
        }
    }

    if ((valid_attrs & ALPC_MESSAGE_SECURITY_ATTRIBUTE) &&
        (attrs->AllocatedAttributes & ALPC_MESSAGE_SECURITY_ATTRIBUTE))
    {
        ALPC_SECURITY_ATTR *sa = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_SECURITY_ATTRIBUTE );
        if (sa)
        {
            memset( sa, 0, sizeof(*sa) );
            attrs->ValidAttributes |= ALPC_MESSAGE_SECURITY_ATTRIBUTE;
        }
    }

    if (attrs->AllocatedAttributes & ALPC_MESSAGE_TOKEN_ATTRIBUTE)
    {
        ALPC_TOKEN_ATTR *ta = alpc_get_attr_ptr( attrs, ALPC_MESSAGE_TOKEN_ATTRIBUTE );
        if (ta)
        {
            memset( ta, 0, sizeof(*ta) );
            attrs->ValidAttributes |= ALPC_MESSAGE_TOKEN_ATTRIBUTE;
        }
    }
}

static NTSTATUS alpc_recv_once( HANDLE port_handle, ULONG sync_msg_id, ULONG is_connect,
                                ALPC_PORT_MESSAGE *recv_msg, SIZE_T *recv_buffer_size,
                                ALPC_MESSAGE_ATTRIBUTES *recv_msg_attr )
{
    SIZE_T payload_cap = 0;
    unsigned int status;
    ULONG type_info = 0, msg_id = 0, callback_id = 0, sequence = 0;
    ULONG valid_attrs = 0, handle_flags = 0, total_data_len = 0;
    ULONG_PTR client_pid = 0, client_tid = 0;
    ULONG_PTR port_context = 0, msg_context = 0;
    HANDLE recv_handle = NULL;
    data_size_t actual_data = 0;

    if (recv_msg)
    {
        if (recv_buffer_size)
        {
            if (*recv_buffer_size >= sizeof(ALPC_PORT_MESSAGE))
                payload_cap = *recv_buffer_size - sizeof(ALPC_PORT_MESSAGE);
        }
        else if (recv_msg->TotalLength >= sizeof(ALPC_PORT_MESSAGE))
        {
            payload_cap = recv_msg->TotalLength - sizeof(ALPC_PORT_MESSAGE);
        }
    }

    SERVER_START_REQ( alpc_recv_message )
    {
        req->port        = wine_server_obj_handle( port_handle );
        req->sync_msg_id = sync_msg_id;
        req->is_connect  = is_connect;
        req->alloc_attrs = recv_msg_attr ? recv_msg_attr->AllocatedAttributes : 0;
        if (recv_msg && payload_cap)
            wine_server_set_reply( req, recv_msg + 1, payload_cap );
        status = wine_server_call( req );
        total_data_len = reply->total_data_len;
        if (!status)
        {
            type_info    = reply->type_info;
            msg_id       = reply->msg_id;
            callback_id  = reply->callback_id;
            sequence     = reply->sequence;
            client_pid   = reply->client_pid;
            client_tid   = reply->client_tid;
            valid_attrs  = reply->valid_attrs;
            recv_handle  = wine_server_ptr_handle( reply->recv_handle );
            handle_flags = reply->handle_flags;
            port_context = (ULONG_PTR)reply->port_context;
            msg_context  = (ULONG_PTR)reply->msg_context;
            actual_data  = wine_server_reply_size( reply );
        }
    }
    SERVER_END_REQ;

    if (status == STATUS_BUFFER_TOO_SMALL)
    {
        if (recv_buffer_size)
            *recv_buffer_size = sizeof(ALPC_PORT_MESSAGE) + total_data_len;
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (status) return status;

    if (recv_msg)
    {
        recv_msg->DataLength     = (USHORT)actual_data;
        recv_msg->TotalLength    = (USHORT)(sizeof(ALPC_PORT_MESSAGE) + actual_data);
        recv_msg->Type           = (USHORT)(type_info & 0xffff);
        recv_msg->DataInfoOffset = (USHORT)((type_info >> 16) & 0xffff);
        recv_msg->ClientId.UniqueProcess = (HANDLE)client_pid;
        recv_msg->ClientId.UniqueThread  = (HANDLE)client_tid;
        recv_msg->MessageId            = msg_id;
        recv_msg->CallbackId           = callback_id;
    }

    if (recv_buffer_size)
        *recv_buffer_size = sizeof(ALPC_PORT_MESSAGE) + actual_data;

    alpc_fill_recv_attrs( recv_msg_attr, valid_attrs, port_context, msg_context,
                          sequence, msg_id, callback_id, recv_handle, handle_flags );
    TRACE( "  alpc_recv_once(%p): type=%#x data=%u id=%u seq=%u pid=%lx tid=%lx port_ctx=%lx\n",
           port_handle, (unsigned int)type_info, (unsigned int)actual_data,
           (unsigned int)msg_id, (unsigned int)sequence, (unsigned long)client_pid,
           (unsigned long)client_tid, (unsigned long)port_context );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcAcceptConnectPort( HANDLE *communication_port, HANDLE connection_port,
                                         DWORD flags, OBJECT_ATTRIBUTES *obj_attr,
                                         ALPC_PORT_ATTRIBUTES *port_attr, void *port_context,
                                         ALPC_PORT_MESSAGE *send_msg,
                                         ALPC_MESSAGE_ATTRIBUTES *send_msg_attr, BOOLEAN accept )
{
    HANDLE send_handle = NULL;
    ULONG handle_flags = 0, valid_attrs = 0;
    ACCESS_MASK handle_access = 0;
    ULONG_PTR msg_context = 0;
    unsigned int status;
    SIZE_T payload_len = 0;

    TRACE( "%p, %p, %#x, %p, %p, %p, %p, %p, %d.\n", communication_port, connection_port,
           (unsigned int)flags, obj_attr, port_attr, port_context, send_msg, send_msg_attr, accept );

    if (!communication_port || !send_msg) return STATUS_INVALID_PARAMETER;
    *communication_port = NULL;

    if (send_msg->DataLength)
        payload_len = send_msg->DataLength;

    alpc_extract_send_attrs( send_msg_attr, &send_handle, &handle_flags, &handle_access,
                             &msg_context, &valid_attrs );

    SERVER_START_REQ( alpc_accept_connect_port )
    {
        req->conn_port     = wine_server_obj_handle( connection_port );
        req->send_handle   = wine_server_obj_handle( send_handle );
        req->flags         = port_attr ? port_attr->Flags : 0;
        req->msg_id        = send_msg->MessageId;
        req->accept        = accept ? 1 : 0;
        req->handle_flags  = handle_flags;
        req->handle_access = handle_access;
        req->valid_attrs   = valid_attrs;
        req->port_context  = (client_ptr_t)(ULONG_PTR)port_context;
        req->max_msg_len   = port_attr ? port_attr->MaxMessageLength : 65535;
        if (payload_len)
            wine_server_add_data( req, send_msg + 1, payload_len );
        if (!(status = wine_server_call( req )))
            *communication_port = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;

    TRACE( "returning %#x, comm_port %p.\n", status, *communication_port );
    return status;
}

NTSTATUS WINAPI NtAlpcConnectPort( HANDLE *port_handle, UNICODE_STRING *port_name,
                                   OBJECT_ATTRIBUTES *obj_attr, ALPC_PORT_ATTRIBUTES *port_attr,
                                   DWORD flags, PSID required_server_sid,
                                   ALPC_PORT_MESSAGE *connect_msg, SIZE_T *connect_msg_size,
                                   ALPC_MESSAGE_ATTRIBUTES *send_msg_attr,
                                   ALPC_MESSAGE_ATTRIBUTES *recv_msg_attr, LARGE_INTEGER *timeout )
{
    HANDLE ev = NULL, client_port = NULL, send_handle = NULL;
    ULONG handle_flags = 0, valid_attrs = 0, msg_id = 0;
    ACCESS_MASK handle_access = 0;
    ULONG_PTR msg_context = 0;
    SIZE_T payload_len = 0;
    NTSTATUS status;

    TRACE( "%p, %s, %p, %p, %#x, %p, %p, %p, %p, %p, %p.\n", port_handle,
           debugstr_us( port_name ), obj_attr, port_attr, (unsigned int)flags, required_server_sid,
           connect_msg, connect_msg_size, send_msg_attr, recv_msg_attr, timeout );

    if (!port_handle) return STATUS_ACCESS_VIOLATION;
    *port_handle = NULL;
    if (!port_name || !port_name->Buffer || !port_name->Length)
        return STATUS_INVALID_PARAMETER;

    if (connect_msg)
        payload_len = connect_msg->DataLength;

    alpc_extract_send_attrs( send_msg_attr, &send_handle, &handle_flags, &handle_access,
                             &msg_context, &valid_attrs );

    if ((status = NtCreateEvent( &ev, EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE )))
        return status;

    SERVER_START_REQ( alpc_connect_port )
    {
        req->rootdir       = obj_attr ? wine_server_obj_handle( obj_attr->RootDirectory ) : 0;
        req->reply_event   = wine_server_obj_handle( ev );
        req->send_handle   = wine_server_obj_handle( send_handle );
        req->attributes    = obj_attr ? obj_attr->Attributes : 0;
        req->flags         = port_attr ? port_attr->Flags : 0;
        req->handle_flags  = handle_flags;
        req->handle_access = handle_access;
        req->name_len      = port_name->Length;
        req->valid_attrs   = valid_attrs;
        req->max_msg_len   = port_attr ? port_attr->MaxMessageLength : 65535;
        wine_server_add_data( req, port_name->Buffer, port_name->Length );
        if (payload_len)
            wine_server_add_data( req, connect_msg + 1, payload_len );
        if (!(status = wine_server_call( req )))
        {
            client_port = wine_server_ptr_handle( reply->handle );
            msg_id      = reply->msg_id;
        }
    }
    SERVER_END_REQ;

    if (status)
    {
        NtClose( ev );
        TRACE( "alpc_connect_port failed %#x.\n", (unsigned int)status );
        return status;
    }

    for (;;)
    {
        status = alpc_recv_once( client_port, msg_id, 1, connect_msg, connect_msg_size, recv_msg_attr );
        if (status != STATUS_PENDING) break;

        status = NtWaitForSingleObject( ev, FALSE, timeout );
        if (status != STATUS_WAIT_0)
        {
            NtClose( ev );
            NtClose( client_port );
            return status;
        }
    }

    NtClose( ev );
    if (status)
    {
        NtClose( client_port );
        TRACE( "connect handshake failed %#x.\n", (unsigned int)status );
        return status;
    }

    *port_handle = client_port;
    TRACE( "connected client_port %p.\n", client_port );
    return STATUS_SUCCESS;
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
    unsigned int status;

    TRACE( "%p, %#x.\n", port_handle, (unsigned int)flags );

    SERVER_START_REQ( alpc_disconnect_port )
    {
        req->port  = wine_server_obj_handle( port_handle );
        req->flags = flags;
        status = wine_server_call( req );
    }
    SERVER_END_REQ;
    return status;
}

NTSTATUS WINAPI NtAlpcSendWaitReceivePort( HANDLE port_handle, ULONG flags,
                                           ALPC_PORT_MESSAGE *send_msg,
                                           ALPC_MESSAGE_ATTRIBUTES *send_msg_attr,
                                           ALPC_PORT_MESSAGE *recv_msg, SIZE_T *recv_buffer_size,
                                           ALPC_MESSAGE_ATTRIBUTES *recv_msg_attr,
                                           LARGE_INTEGER *timeout )
{
    NTSTATUS status = STATUS_SUCCESS;
    HANDLE sync_ev = NULL;
    ULONG sync_msg_id = 0;

    TRACE( "%p, %#x, %p, %p, %p, %p, %p, %p.\n", port_handle, (unsigned int)flags, send_msg,
           send_msg_attr, recv_msg, recv_buffer_size, recv_msg_attr, timeout );
    if (send_msg)
        TRACE( "  send_msg: type=%#x data=%u total=%u id=%u cb=%u pid=%p tid=%p\n",
               send_msg->Type, send_msg->DataLength, send_msg->TotalLength, (unsigned int)send_msg->MessageId,
               (unsigned int)send_msg->CallbackId, send_msg->ClientId.UniqueProcess, send_msg->ClientId.UniqueThread );

    if (!port_handle) return STATUS_INVALID_HANDLE;

    if (send_msg)
    {
        HANDLE send_handle = NULL;
        ULONG handle_flags = 0, valid_attrs = 0, assigned_id = 0;
        ACCESS_MASK handle_access = 0;
        ULONG_PTR msg_context = 0;
        SIZE_T payload_len = send_msg->DataLength;
        BOOL is_sync = ((flags & ALPC_MSGFLG_SYNC_REQUEST) && recv_msg != NULL);

        if (is_sync)
        {
            if ((status = NtCreateEvent( &sync_ev, EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE )))
                return status;
        }

        alpc_extract_send_attrs( send_msg_attr, &send_handle, &handle_flags, &handle_access,
                                 &msg_context, &valid_attrs );

        SERVER_START_REQ( alpc_send_message )
        {
            req->port          = wine_server_obj_handle( port_handle );
            req->reply_event   = wine_server_obj_handle( sync_ev );
            req->send_handle   = wine_server_obj_handle( send_handle );
            req->flags         = flags;
            req->type_info     = ((ULONG)send_msg->DataInfoOffset << 16) | send_msg->Type;
            req->msg_id        = send_msg->MessageId;
            req->callback_id   = send_msg->CallbackId;
            req->handle_flags  = handle_flags;
            req->handle_access = handle_access;
            req->valid_attrs   = valid_attrs;
            req->msg_context   = (client_ptr_t)msg_context;
            if (payload_len)
                wine_server_add_data( req, send_msg + 1, payload_len );
            if (!(status = wine_server_call( req )))
                assigned_id = reply->msg_id;
        }
        SERVER_END_REQ;

        if (status)
        {
            TRACE( "  alpc_send_message failed %#x\n", (unsigned int)status );
            if (sync_ev) NtClose( sync_ev );
            return status;
        }

        send_msg->MessageId = assigned_id;
        if (is_sync) sync_msg_id = assigned_id;
    }

    if (!recv_msg)
    {
        if (sync_ev) NtClose( sync_ev );
        return STATUS_SUCCESS;
    }

    for (;;)
    {
        status = alpc_recv_once( port_handle, sync_msg_id, 0, recv_msg, recv_buffer_size, recv_msg_attr );
        if (status != STATUS_PENDING) break;

        if (timeout && timeout->QuadPart == 0)
        {
            status = STATUS_TIMEOUT;
            break;
        }

        status = NtWaitForSingleObject( sync_ev ? sync_ev : port_handle, FALSE, timeout );
        if (status != STATUS_WAIT_0) break;
    }

    if (sync_ev) NtClose( sync_ev );
    return status;
}

NTSTATUS WINAPI NtAlpcImpersonateClientOfPort( HANDLE port_handle, ALPC_PORT_MESSAGE *msg, void *reserved )
{
    OBJECT_ATTRIBUTES attr = { sizeof(attr) };
    SECURITY_QUALITY_OF_SERVICE qos = { sizeof(qos), SecurityImpersonation, SECURITY_DYNAMIC_TRACKING, FALSE };
    HANDLE proc = NULL, thread = NULL, src_token = NULL, imp_token = NULL;
    NTSTATUS status;

    TRACE( "%p, %p, %p.\n", port_handle, msg, reserved );

    if (!port_handle) return STATUS_INVALID_HANDLE;
    if (!msg) return STATUS_INVALID_PARAMETER;

    if (msg->ClientId.UniqueThread)
    {
        CLIENT_ID cid = msg->ClientId;
        if (!NtOpenThread( &thread, THREAD_QUERY_LIMITED_INFORMATION, &attr, &cid ))
        {
            if (NtOpenThreadToken( thread, TOKEN_DUPLICATE | TOKEN_QUERY, TRUE, &src_token ))
                src_token = NULL;
            NtClose( thread );
        }
    }

    if (!src_token)
    {
        if (msg->ClientId.UniqueProcess)
        {
            CLIENT_ID cid = { msg->ClientId.UniqueProcess, NULL };
            if (!NtOpenProcess( &proc, PROCESS_QUERY_LIMITED_INFORMATION, &attr, &cid ))
            {
                NtOpenProcessToken( proc, TOKEN_DUPLICATE | TOKEN_QUERY, &src_token );
                NtClose( proc );
            }
        }
        if (!src_token)
            status = NtOpenProcessToken( NtCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY, &src_token );
        else
            status = STATUS_SUCCESS;
        if (status) return status;
    }

    attr.SecurityQualityOfService = &qos;
    status = NtDuplicateToken( src_token, TOKEN_IMPERSONATE | TOKEN_QUERY, &attr, FALSE,
                               TokenImpersonation, &imp_token );
    NtClose( src_token );
    if (status) return status;

    status = NtSetInformationThread( NtCurrentThread(), ThreadImpersonationToken,
                                     &imp_token, sizeof(imp_token) );
    NtClose( imp_token );
    return status;
}

NTSTATUS WINAPI NtAlpcCancelMessage( HANDLE port, ULONG flags, PVOID context )
{
    FIXME( "(%p, %#x, %p) stub\n", port, (unsigned int)flags, context );
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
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
    return NtAlpcConnectPort( port_handle, conn_attr ? conn_attr->ObjectName : NULL,
                              conn_attr ? conn_attr : obj_attr, port_attr,
                              flags, NULL, connect_msg, connect_msg_size, out_attr, in_attr, timeout );
}

NTSTATUS WINAPI NtAlpcCreatePortSection( HANDLE port, ULONG flags, HANDLE section, SIZE_T section_size,
                                         HANDLE *alpc_section, SIZE_T *actual_size )
{
    LARGE_INTEGER max_size;
    HANDLE sec_handle = NULL;
    NTSTATUS status;

    TRACE( "(%p, %#x, %p, %zu, %p, %p)\n", port, (unsigned int)flags, section, section_size,
           alpc_section, actual_size );
    if (!port) return STATUS_INVALID_HANDLE;
    if (!alpc_section) return STATUS_INVALID_PARAMETER;
    *alpc_section = NULL;

    if (section)
    {
        status = NtDuplicateObject( GetCurrentProcess(), section, GetCurrentProcess(), &sec_handle,
                                    SECTION_ALL_ACCESS, 0, 0 );
        if (status) return status;
    }
    else
    {
        max_size.QuadPart = section_size ? section_size : 4096;
        status = NtCreateSection( &sec_handle, SECTION_ALL_ACCESS, NULL, &max_size, PAGE_READWRITE, SEC_COMMIT, NULL );
        if (status) return status;
    }

    *alpc_section = sec_handle;
    if (actual_size) *actual_size = section_size ? section_size : 4096;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcCreateResourceReserve( HANDLE port, ULONG flags, SIZE_T msg_size, HANDLE *resource_id )
{
    TRACE( "(%p, %#x, %zu, %p)\n", port, (unsigned int)flags, msg_size, resource_id );
    if (!port) return STATUS_INVALID_HANDLE;
    if (!resource_id) return STATUS_INVALID_PARAMETER;
    *resource_id = (HANDLE)0x1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcCreateSectionView( HANDLE port, ULONG flags, ALPC_VIEW_ATTR *view_attr )
{
    void *base = NULL;
    SIZE_T size;
    NTSTATUS status;

    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, view_attr );
    if (!port) return STATUS_INVALID_HANDLE;
    if (!view_attr || !view_attr->SectionHandle) return STATUS_INVALID_PARAMETER;

    size = view_attr->ViewSize;
    status = NtMapViewOfSection( view_attr->SectionHandle, GetCurrentProcess(), &base, 0, 0, NULL,
                                 &size, ViewShare, 0, PAGE_READWRITE );
    if (!status)
    {
        view_attr->ViewBase = base;
        view_attr->ViewSize = size;
    }
    return status;
}

NTSTATUS WINAPI NtAlpcCreateSecurityContext( HANDLE port, ULONG flags, ALPC_SECURITY_ATTR *sec_attr )
{
    HANDLE token = NULL;
    NTSTATUS status;

    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, sec_attr );
    if (!port) return STATUS_INVALID_HANDLE;
    if (!sec_attr) return STATUS_INVALID_PARAMETER;

    status = NtOpenProcessToken( GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &token );
    if (!status)
        sec_attr->ContextHandle = token;
    else
        sec_attr->ContextHandle = (HANDLE)0x1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcDeletePortSection( HANDLE port, ULONG flags, HANDLE section )
{
    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, section );
    if (!port) return STATUS_INVALID_HANDLE;
    if (section) NtClose( section );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcDeleteResourceReserve( HANDLE port, ULONG flags, HANDLE resource_id )
{
    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, resource_id );
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcDeleteSectionView( HANDLE port, ULONG flags, PVOID view_base )
{
    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, view_base );
    if (!port) return STATUS_INVALID_HANDLE;
    if (view_base) return NtUnmapViewOfSection( GetCurrentProcess(), view_base );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcDeleteSecurityContext( HANDLE port, ULONG flags, HANDLE context )
{
    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, context );
    if (!port) return STATUS_INVALID_HANDLE;
    if (context && context != (HANDLE)0x1) NtClose( context );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtAlpcImpersonateClientContainerOfPort( HANDLE port, ALPC_PORT_MESSAGE *msg, ULONG flags )
{
    TRACE( "(%p, %p, %#x)\n", port, msg, (unsigned int)flags );
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcOpenSenderProcess( HANDLE *process, HANDLE port, ALPC_PORT_MESSAGE *msg,
                                         ULONG flags, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    OBJECT_ATTRIBUTES oa = { sizeof(oa) };

    TRACE( "(%p, %p, %p, %#x, %#x, %p)\n", process, port, msg, (unsigned int)flags, (unsigned int)access, attr );
    if (!process) return STATUS_ACCESS_VIOLATION;
    *process = NULL;
    if (!port) return STATUS_INVALID_HANDLE;
    if (!msg) return STATUS_INVALID_PARAMETER;
    return NtOpenProcess( process, access, attr ? attr : &oa, &msg->ClientId );
}

NTSTATUS WINAPI NtAlpcOpenSenderThread( HANDLE *thread, HANDLE port, ALPC_PORT_MESSAGE *msg,
                                        ULONG flags, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    OBJECT_ATTRIBUTES oa = { sizeof(oa) };

    TRACE( "(%p, %p, %p, %#x, %#x, %p)\n", thread, port, msg, (unsigned int)flags, (unsigned int)access, attr );
    if (!thread) return STATUS_ACCESS_VIOLATION;
    *thread = NULL;
    if (!port) return STATUS_INVALID_HANDLE;
    if (!msg) return STATUS_INVALID_PARAMETER;
    return NtOpenThread( thread, access, attr ? attr : &oa, &msg->ClientId );
}

NTSTATUS WINAPI NtAlpcQueryInformation( HANDLE port, ULONG info_class, PVOID info, ULONG length, ULONG *ret_len )
{
    unsigned int status;
    ULONG flags = 0, sequence = 0;
    ULONG_PTR port_context = 0;

    TRACE( "(%p, %u, %p, %u, %p)\n", port, (unsigned int)info_class, info, (unsigned int)length, ret_len );
    if (!port) return STATUS_INVALID_HANDLE;

    SERVER_START_REQ( alpc_query_port_info )
    {
        req->port       = wine_server_obj_handle( port );
        req->info_class = info_class;
        if (!(status = wine_server_call( req )))
        {
            flags        = reply->flags;
            sequence     = reply->sequence;
            port_context = (ULONG_PTR)reply->port_context;
        }
    }
    SERVER_END_REQ;
    if (status) return status;

    switch (info_class)
    {
    case 0: /* AlpcBasicInformation */
        if (ret_len) *ret_len = sizeof(ALPC_BASIC_INFORMATION);
        if (length < sizeof(ALPC_BASIC_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_INVALID_PARAMETER;
        {
            ALPC_BASIC_INFORMATION *bi = info;
            bi->Flags       = flags;
            bi->SequenceNo  = sequence;
            bi->PortContext = (void *)port_context;
        }
        return STATUS_SUCCESS;
    default:
        FIXME( "unhandled info_class %u\n", (unsigned int)info_class );
        return STATUS_NOT_IMPLEMENTED;
    }
}

NTSTATUS WINAPI NtAlpcQueryInformationMessage( HANDLE port, ALPC_PORT_MESSAGE *msg, ULONG info_class,
                                               PVOID info, ULONG length, ULONG *ret_len )
{
    FIXME( "(%p, %p, %u, %p, %u, %p) stub\n", port, msg, (unsigned int)info_class, info, (unsigned int)length, ret_len );
    return port ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcRevokeSecurityContext( HANDLE port, ULONG flags, HANDLE context )
{
    TRACE( "(%p, %#x, %p)\n", port, (unsigned int)flags, context );
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

NTSTATUS WINAPI NtAlpcSetInformation( HANDLE port, ULONG info_class, PVOID info, ULONG length )
{
    unsigned int status;

    TRACE( "(%p, %u, %p, %u)\n", port, (unsigned int)info_class, info, (unsigned int)length );
    if (!port) return STATUS_INVALID_HANDLE;

    switch (info_class)
    {
    case 0: /* AlpcBasicInformation */
        if (!info || length < sizeof(ALPC_BASIC_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( alpc_set_port_info )
        {
            const ALPC_BASIC_INFORMATION *bi = info;
            req->port         = wine_server_obj_handle( port );
            req->info_class   = 0;
            req->port_context = (client_ptr_t)(ULONG_PTR)bi->PortContext;
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        return status;

    case 2: /* AlpcAssociateCompletionPortInformation */
        if (!info || length < sizeof(struct alpc_port_associate_completion_port))
            return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( alpc_set_port_info )
        {
            const struct alpc_port_associate_completion_port *acp = info;
            req->port       = wine_server_obj_handle( port );
            req->info_class = 2;
            req->comp_port  = wine_server_obj_handle( acp->CompletionPort );
            req->comp_key   = (apc_param_t)(ULONG_PTR)acp->CompletionKey;
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        return status;

    default:
        FIXME( "ignoring info_class %u\n", (unsigned int)info_class );
        return STATUS_SUCCESS;
    }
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
