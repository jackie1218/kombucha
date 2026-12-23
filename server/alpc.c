/*
 * Server-side advanced local procedure call management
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
 *
 */

#include "config.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <sys/types.h>

#include "windef.h"
#include "winternl.h"
#include "ntstatus.h"

#include "object.h"
#include "file.h"
#include "handle.h"
#include "thread.h"
#include "process.h"
#include "security.h"
#include "request.h"

static const WCHAR alpc_port_name[] = {'A','L','P','C',' ','P','o','r','t'};

struct type_descr alpc_port_type =
{
    { alpc_port_name, sizeof(alpc_port_name) }, /* name */
    ALPC_PORT_ALL_ACCESS,                       /* valid_access */
    {                                           /* mapping */
         STANDARD_RIGHTS_READ | ALPC_PORT_QUERY_STATE,
         DELETE | ALPC_PORT_QUERY_STATE,
         0,
         ALPC_PORT_ALL_ACCESS
    },
};

enum alpc_port_enum_type
{
    CONNECTION_PORT,
    SERVER_COMM_PORT,
    CLIENT_COMM_PORT
};

enum alpc_port_status
{
    UNINITIALIZED,
    CONNECTING,
    CONNECTED,
    REFUSED,
    DISCONNECTED
};

struct alpc_port;

struct alpc_message
{
    struct list    entry;
    unsigned int   type_info;      /* low16: ALPC_MESSAGE_TYPE_*, high16: DataInfoOffset */
    unsigned int   msg_id;
    unsigned int   callback_id;
    unsigned int   sequence;
    process_id_t   client_pid;
    thread_id_t    client_tid;
    unsigned int   valid_attrs;
    client_ptr_t   port_context;
    client_ptr_t   msg_context;
    struct object *passed_obj;     /* optional object for ALPC_MESSAGE_HANDLE_ATTRIBUTE */
    unsigned int   handle_flags;
    unsigned int   handle_access;
    data_size_t    data_len;
    char          *data;
};

struct alpc_pending_reply
{
    struct list          sender_entry;   /* in sender_port->pending_replies */
    struct list          target_entry;   /* in target_port->awaiting_replies */
    int                  in_sender;
    int                  in_target;
    unsigned int         msg_id;
    int                  is_connect;
    int                  done;
    int                  disconnected;
    int                  refused;
    struct alpc_port    *sender_port;    /* weak, cleared on sender destroy */
    struct alpc_port    *target_port;    /* weak, cleared on target destroy */
    struct event        *reply_event;    /* grabbed ref, signaled on reply/disconnect */
    struct alpc_message *reply_msg;
};

struct alpc_port
{
    struct object            obj;            /* object header */
    struct object           *sync;           /* internal manual-reset sync object */
    enum alpc_port_enum_type type;           /* connection, server comm, or client comm */
    enum alpc_port_status    status;         /* port status */
    struct thread           *thread;         /* thread owning the port */
    unsigned int             flags;          /* flags in port attributes */
    mem_size_t               max_msg_len;    /* max message length in port attributes */
    client_ptr_t             port_context;   /* server port context */
    unsigned int             sequence;       /* sequence counter */
    struct alpc_port        *conn_port;      /* weak pointer to CONNECTION_PORT (for comm ports) */
    struct alpc_port        *peer;           /* weak pointer to paired comm port */
    struct list              comm_entry;     /* in conn_port->comm_ports (for comm ports) */
    int                      in_comm_list;
    struct list              comm_ports;     /* CONNECTION_PORT: all attached comm ports */
    struct list              msg_queue;      /* queued incoming alpc_message entries */
    struct list              pending_replies;/* outgoing requests awaiting reply on this port */
    struct list              awaiting_replies;/* incoming requests awaiting our reply */
    struct completion       *completion;     /* optional associated IO completion port */
    apc_param_t              completion_key; /* key for IO completion notifications */
};

struct alpc_port_init_data
{
    enum alpc_port_enum_type type;
    unsigned int             flags;
    mem_size_t               max_msg_len;
};

static unsigned int alpc_next_msg_id = 1;

static unsigned int alloc_alpc_msg_id( void )
{
    unsigned int id = alpc_next_msg_id++;
    if (!id) id = alpc_next_msg_id++;
    return id;
}

static void alpc_message_free( struct alpc_message *msg )
{
    if (!msg) return;
    if (msg->passed_obj) release_object( msg->passed_obj );
    free( msg->data );
    free( msg );
}

static struct alpc_message *alpc_message_alloc( const void *data, data_size_t data_len )
{
    struct alpc_message *msg;

    if (!(msg = mem_alloc( sizeof(*msg) ))) return NULL;
    memset( msg, 0, sizeof(*msg) );
    if (data_len)
    {
        if (!(msg->data = mem_alloc( data_len )))
        {
            free( msg );
            return NULL;
        }
        memcpy( msg->data, data, data_len );
        msg->data_len = data_len;
    }
    return msg;
}

static void alpc_pending_reply_unlink_target( struct alpc_pending_reply *pr )
{
    if (pr->in_target)
    {
        list_remove( &pr->target_entry );
        pr->in_target = 0;
    }
    pr->target_port = NULL;
}

static void alpc_pending_reply_free( struct alpc_pending_reply *pr )
{
    if (!pr) return;
    if (pr->in_sender)
    {
        list_remove( &pr->sender_entry );
        pr->in_sender = 0;
    }
    alpc_pending_reply_unlink_target( pr );
    if (pr->reply_event) release_object( pr->reply_event );
    alpc_message_free( pr->reply_msg );
    free( pr );
}

static void alpc_port_update_sync( struct alpc_port *port )
{
    if (!port || !port->sync) return;
    if (port->status == DISCONNECTED || port->status == REFUSED || !list_empty( &port->msg_queue ))
        signal_sync( port->sync );
    else
        reset_sync( port->sync );
}

static void alpc_port_enqueue_msg( struct alpc_port *port, struct alpc_message *msg )
{
    list_add_tail( &port->msg_queue, &msg->entry );
    alpc_port_update_sync( port );
    if (port->completion)
        add_completion( port->completion, port->completion_key, 0, STATUS_SUCCESS, 0 );
}

static void alpc_port_disconnect_internal( struct alpc_port *port, int notify_peer )
{
    struct alpc_pending_reply *pr, *pr_next;
    struct alpc_port *peer = port->peer;

    if (port->status == DISCONNECTED) return;
    port->status = DISCONNECTED;

    /* Fail any incoming requests that were waiting for this port to reply */
    LIST_FOR_EACH_ENTRY_SAFE( pr, pr_next, &port->awaiting_replies, struct alpc_pending_reply, target_entry )
    {
        alpc_pending_reply_unlink_target( pr );
        pr->disconnected = 1;
        if (pr->reply_event) set_event( pr->reply_event );
    }

    /* Wake any outgoing sync requests on this port */
    LIST_FOR_EACH_ENTRY_SAFE( pr, pr_next, &port->pending_replies, struct alpc_pending_reply, sender_entry )
    {
        alpc_pending_reply_unlink_target( pr );
        pr->disconnected = 1;
        if (pr->reply_event) set_event( pr->reply_event );
    }

    if (port->type == CONNECTION_PORT)
    {
        struct alpc_port *child, *child_next;
        LIST_FOR_EACH_ENTRY_SAFE( child, child_next, &port->comm_ports, struct alpc_port, comm_entry )
        {
            list_remove( &child->comm_entry );
            child->in_comm_list = 0;
            child->conn_port = NULL;
            if (child->type == CLIENT_COMM_PORT && child->status == CONNECTING)
                alpc_port_disconnect_internal( child, 0 );
        }
    }
    else
    {
        if (port->in_comm_list)
        {
            list_remove( &port->comm_entry );
            port->in_comm_list = 0;
        }
        port->conn_port = NULL;
    }

    if (peer)
    {
        port->peer = NULL;
        peer->peer = NULL;
        if (notify_peer && peer->status != DISCONNECTED)
        {
            struct alpc_port *target_q = (peer->type == SERVER_COMM_PORT && peer->conn_port)
                                         ? peer->conn_port : peer;
            struct alpc_message *close_msg = alpc_message_alloc( NULL, 0 );
            if (close_msg)
            {
                close_msg->type_info = ALPC_MESSAGE_TYPE_PORT_CLOSED;
                close_msg->msg_id = alloc_alpc_msg_id();
                close_msg->port_context = peer->port_context;
                close_msg->valid_attrs = ALPC_MESSAGE_CONTEXT_ATTRIBUTE;
                alpc_port_enqueue_msg( target_q, close_msg );
            }
            if (peer->type == CLIENT_COMM_PORT)
                alpc_port_disconnect_internal( peer, 0 );
        }
    }

    alpc_port_update_sync( port );
}

static void alpc_port_dump( struct object *obj, int verbose );
static bool alpc_port_init( struct object *obj, const void *init_data );
static struct object *alpc_port_get_sync( struct object *obj );
static int alpc_port_close_handle( struct object *obj, struct process *process, obj_handle_t handle );
static void alpc_port_destroy( struct object *obj );

static const struct object_ops alpc_port_ops =
{
    .size         = sizeof(struct alpc_port),
    .type         = &alpc_port_type,
    .dump         = alpc_port_dump,
    .init         = alpc_port_init,
    .get_sync     = alpc_port_get_sync,
    .close_handle = alpc_port_close_handle,
    .destroy      = alpc_port_destroy
};

static void alpc_port_dump( struct object *obj, int verbose )
{
    struct alpc_port *port = (struct alpc_port *)obj;
    assert( obj->ops == &alpc_port_ops );
    fprintf( stderr, "ALPC Port type=%d status=%d\n", port->type, port->status );
}

static bool alpc_port_init( struct object *obj, const void *init_data )
{
    struct alpc_port *port = (struct alpc_port *)obj;
    const struct alpc_port_init_data *data = init_data;

    port->type           = data->type;
    port->flags          = data->flags;
    port->max_msg_len    = data->max_msg_len ? data->max_msg_len : 65535;
    port->status         = UNINITIALIZED;
    port->thread         = (struct thread *)grab_object( current );
    port->port_context   = 0;
    port->sequence       = 0;
    port->conn_port      = NULL;
    port->peer           = NULL;
    port->in_comm_list   = 0;
    port->completion     = NULL;
    port->completion_key = 0;
    list_init( &port->comm_ports );
    list_init( &port->msg_queue );
    list_init( &port->pending_replies );
    list_init( &port->awaiting_replies );

    if (!(port->sync = create_internal_sync( 1, 0 )))
    {
        release_object( port->thread );
        return false;
    }
    return true;
}

static struct object *alpc_port_get_sync( struct object *obj )
{
    struct alpc_port *port = (struct alpc_port *)obj;
    assert( obj->ops == &alpc_port_ops );
    return grab_object( port->sync );
}

static int alpc_port_close_handle( struct object *obj, struct process *process, obj_handle_t handle )
{
    struct alpc_port *port = (struct alpc_port *)obj;
    assert( obj->ops == &alpc_port_ops );
    /* If closing the last handle on a port, notify peer */
    if (obj->handle_count <= 1)
        alpc_port_disconnect_internal( port, 1 );
    return 1;
}

static void alpc_port_destroy( struct object *obj )
{
    struct alpc_port *port = (struct alpc_port *)obj;
    struct alpc_message *msg, *msg_next;
    struct alpc_pending_reply *pr, *pr_next;

    assert( obj->ops == &alpc_port_ops );
    alpc_port_disconnect_internal( port, 1 );

    LIST_FOR_EACH_ENTRY_SAFE( msg, msg_next, &port->msg_queue, struct alpc_message, entry )
    {
        list_remove( &msg->entry );
        alpc_message_free( msg );
    }

    LIST_FOR_EACH_ENTRY_SAFE( pr, pr_next, &port->pending_replies, struct alpc_pending_reply, sender_entry )
    {
        alpc_pending_reply_free( pr );
    }

    if (port->completion) release_object( port->completion );
    if (port->sync) release_object( port->sync );
    release_object( port->thread );
}

static struct alpc_port *get_alpc_port_obj( struct process *process, obj_handle_t handle, unsigned int access )
{
    return (struct alpc_port *)get_handle_obj( process, handle, access, &alpc_port_ops );
}

static struct alpc_pending_reply *find_awaiting_reply( struct alpc_port *port, unsigned int msg_id )
{
    struct alpc_pending_reply *pr;

    if (!msg_id || !port) return NULL;
    LIST_FOR_EACH_ENTRY( pr, &port->awaiting_replies, struct alpc_pending_reply, target_entry )
    {
        if (pr->msg_id == msg_id) return pr;
    }
    if (port->conn_port && port->conn_port != port)
    {
        LIST_FOR_EACH_ENTRY( pr, &port->conn_port->awaiting_replies, struct alpc_pending_reply, target_entry )
        {
            if (pr->msg_id == msg_id) return pr;
        }
    }
    return NULL;
}

static struct alpc_pending_reply *find_pending_reply( struct alpc_port *port, unsigned int msg_id )
{
    struct alpc_pending_reply *pr;

    if (!msg_id || !port) return NULL;
    LIST_FOR_EACH_ENTRY( pr, &port->pending_replies, struct alpc_pending_reply, sender_entry )
    {
        if (pr->msg_id == msg_id) return pr;
    }
    return NULL;
}

/* Create an ALPC port */
DECL_HANDLER(alpc_create_port)
{
    struct alpc_port *alpc_port;
    struct alpc_port_init_data data = { .type = CONNECTION_PORT, .flags = req->flags,
                                        .max_msg_len = req->max_msg_len };
    struct object_params params = { .ops = &alpc_port_ops, .init_data = &data };

    if (!get_req_object_attributes( &params )) return;

    if ((alpc_port = create_named_object( &params )))
    {
        reply->handle = alloc_handle( current->process, alpc_port, ALPC_PORT_ALL_ACCESS, params.attr );
        release_object( alpc_port );
    }

    if (params.root) release_object( params.root );
}

/* Connect to a named ALPC connection port */
DECL_HANDLER(alpc_connect_port)
{
    const char *req_data = get_req_data();
    data_size_t total_len = get_req_data_size();
    struct object_params params = { .ops = &alpc_port_ops, .attr = req->attributes };
    struct alpc_port_init_data init = { .type = CLIENT_COMM_PORT, .flags = req->flags,
                                        .max_msg_len = req->max_msg_len };
    struct alpc_port *conn_port = NULL, *client_port = NULL;
    struct alpc_message *msg = NULL;
    struct alpc_pending_reply *pr = NULL;
    struct event *ev = NULL;
    struct object *passed_obj = NULL;
    data_size_t payload_len;
    unsigned int msg_id;

    if (req->name_len > total_len || (req->name_len & 1))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }
    payload_len = total_len - req->name_len;

    if (req->rootdir)
    {
        if (!(params.root = get_directory_obj( current->process, req->rootdir )))
            return;
    }
    params.name.str = (const WCHAR *)req_data;
    params.name.len = req->name_len;

    conn_port = open_named_object( &params );
    if (params.root) release_object( params.root );
    if (!conn_port) return;

    if (conn_port->type != CONNECTION_PORT || conn_port->status == DISCONNECTED)
    {
        release_object( conn_port );
        set_error( STATUS_PORT_CONNECTION_REFUSED );
        return;
    }

    if (req->reply_event)
    {
        if (!(ev = get_event_obj( current->process, req->reply_event, EVENT_MODIFY_STATE )))
        {
            release_object( conn_port );
            return;
        }
    }

    if (req->send_handle)
    {
        if (!(passed_obj = get_handle_obj( current->process, req->send_handle, 0, NULL )))
        {
            if (ev) release_object( ev );
            release_object( conn_port );
            return;
        }
    }

    {
        struct object_params cparams = { .ops = &alpc_port_ops, .init_data = &init };
        client_port = create_named_object( &cparams );
    }
    if (!client_port)
    {
        if (passed_obj) release_object( passed_obj );
        if (ev) release_object( ev );
        release_object( conn_port );
        return;
    }

    msg = alpc_message_alloc( req_data + req->name_len, payload_len );
    pr = mem_alloc( sizeof(*pr) );
    if (!msg || !pr)
    {
        alpc_message_free( msg );
        free( pr );
        if (passed_obj) release_object( passed_obj );
        if (ev) release_object( ev );
        release_object( client_port );
        release_object( conn_port );
        set_error( STATUS_NO_MEMORY );
        return;
    }

    msg_id = alloc_alpc_msg_id();

    client_port->status = CONNECTING;
    client_port->conn_port = conn_port;
    list_add_tail( &conn_port->comm_ports, &client_port->comm_entry );
    client_port->in_comm_list = 1;

    msg->type_info     = ALPC_MESSAGE_TYPE_CONNECTION_REQUEST;
    msg->msg_id        = msg_id;
    msg->client_pid    = current->process->id;
    msg->client_tid    = current->id;
    msg->valid_attrs   = req->valid_attrs;
    msg->passed_obj    = passed_obj;
    msg->handle_flags  = req->handle_flags;
    msg->handle_access = req->handle_access;

    memset( pr, 0, sizeof(*pr) );
    pr->msg_id      = msg_id;
    pr->is_connect  = 1;
    pr->sender_port = client_port;
    pr->target_port = conn_port;
    pr->reply_event = ev;
    list_add_tail( &client_port->pending_replies, &pr->sender_entry );
    pr->in_sender = 1;
    list_add_tail( &conn_port->awaiting_replies, &pr->target_entry );
    pr->in_target = 1;

    reply->handle = alloc_handle( current->process, client_port, ALPC_PORT_ALL_ACCESS, 0 );
    reply->msg_id = msg_id;
    if (!reply->handle)
    {
        alpc_pending_reply_free( pr );
        alpc_message_free( msg );
        release_object( client_port );
        release_object( conn_port );
        return;
    }

    alpc_port_enqueue_msg( conn_port, msg );
    release_object( client_port );
    release_object( conn_port );
}

/* Accept or refuse a pending ALPC connection request */
DECL_HANDLER(alpc_accept_connect_port)
{
    struct alpc_port *conn_port, *client_port, *server_port = NULL;
    struct alpc_pending_reply *pr;
    struct object *passed_obj = NULL;
    struct alpc_message *reply_msg = NULL;

    if (!(conn_port = get_alpc_port_obj( current->process, req->conn_port, 0 )))
        return;

    pr = find_awaiting_reply( conn_port, req->msg_id );
    if (!pr || !pr->is_connect || !pr->sender_port)
    {
        release_object( conn_port );
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    client_port = pr->sender_port;

    if (!req->accept)
    {
        alpc_pending_reply_unlink_target( pr );
        client_port->status = REFUSED;
        pr->refused = 1;
        pr->done = 1;
        if (pr->reply_event) set_event( pr->reply_event );
        alpc_port_update_sync( client_port );
        reply->handle = 0;
        release_object( conn_port );
        return;
    }

    if (req->send_handle)
    {
        if (!(passed_obj = get_handle_obj( current->process, req->send_handle, 0, NULL )))
        {
            release_object( conn_port );
            return;
        }
    }

    {
        struct alpc_port_init_data init = { .type = SERVER_COMM_PORT, .flags = req->flags,
                                            .max_msg_len = req->max_msg_len };
        struct object_params sparams = { .ops = &alpc_port_ops, .init_data = &init };
        server_port = create_named_object( &sparams );
    }
    if (!server_port)
    {
        if (passed_obj) release_object( passed_obj );
        release_object( conn_port );
        return;
    }

    reply_msg = alpc_message_alloc( get_req_data(), get_req_data_size() );
    if (!reply_msg)
    {
        if (passed_obj) release_object( passed_obj );
        release_object( server_port );
        release_object( conn_port );
        set_error( STATUS_NO_MEMORY );
        return;
    }

    reply->handle = alloc_handle( current->process, server_port, ALPC_PORT_ALL_ACCESS, 0 );
    if (!reply->handle)
    {
        alpc_message_free( reply_msg );
        if (passed_obj) release_object( passed_obj );
        release_object( server_port );
        release_object( conn_port );
        return;
    }

    server_port->status       = CONNECTED;
    server_port->port_context = req->port_context;
    server_port->conn_port    = conn_port;
    server_port->peer         = client_port;
    list_add_tail( &conn_port->comm_ports, &server_port->comm_entry );
    server_port->in_comm_list = 1;

    client_port->status = CONNECTED;
    client_port->peer   = server_port;

    reply_msg->type_info     = ALPC_MESSAGE_TYPE_CONNECTION_REPLY;
    reply_msg->msg_id        = req->msg_id;
    reply_msg->client_pid    = current->process->id;
    reply_msg->client_tid    = current->id;
    reply_msg->valid_attrs   = req->valid_attrs;
    reply_msg->passed_obj    = passed_obj;
    reply_msg->handle_flags  = req->handle_flags;
    reply_msg->handle_access = req->handle_access;

    alpc_pending_reply_unlink_target( pr );
    pr->reply_msg = reply_msg;
    pr->done = 1;
    if (pr->reply_event) set_event( pr->reply_event );
    alpc_port_update_sync( client_port );

    release_object( server_port );
    release_object( conn_port );
}

/* Send an ALPC message (request, datagram, or reply) */
DECL_HANDLER(alpc_send_message)
{
    struct alpc_port *port, *target = NULL;
    struct alpc_message *msg = NULL;
    struct object *passed_obj = NULL;
    struct event *ev = NULL;
    unsigned int msg_type = req->type_info & 0xffff;
    struct alpc_pending_reply *reply_pr = NULL;
    int is_reply = 0;

    if (!(port = get_alpc_port_obj( current->process, req->port, 0 )))
        return;

    if (port->status == DISCONNECTED || port->status == REFUSED)
    {
        release_object( port );
        set_error( STATUS_PORT_DISCONNECTED );
        return;
    }

    if (req->send_handle)
    {
        if (!(passed_obj = get_handle_obj( current->process, req->send_handle, 0, NULL )))
        {
            release_object( port );
            return;
        }
    }

    /* Check if this is a reply to an awaiting request */
    if (req->msg_id && ((req->flags & ALPC_MSGFLG_REPLY_MESSAGE) ||
                        msg_type == ALPC_MESSAGE_TYPE_REPLY ||
                        port->type == CONNECTION_PORT ||
                        find_awaiting_reply( port, req->msg_id )))
    {
        reply_pr = find_awaiting_reply( port, req->msg_id );
        if (reply_pr) is_reply = 1;
    }

    if (is_reply)
    {
        msg = alpc_message_alloc( get_req_data(), get_req_data_size() );
        if (!msg)
        {
            if (passed_obj) release_object( passed_obj );
            release_object( port );
            set_error( STATUS_NO_MEMORY );
            return;
        }

        msg->type_info     = (req->type_info & 0xffff0000) | ALPC_MESSAGE_TYPE_REPLY;
        msg->msg_id        = req->msg_id;
        msg->callback_id   = req->callback_id;
        msg->sequence      = ++port->sequence;
        msg->client_pid    = current->process->id;
        msg->client_tid    = current->id;
        msg->valid_attrs   = req->valid_attrs | ALPC_MESSAGE_CONTEXT_ATTRIBUTE;
        msg->port_context  = port->port_context;
        msg->msg_context   = req->msg_context;
        msg->passed_obj    = passed_obj;
        msg->handle_flags  = req->handle_flags;
        msg->handle_access = req->handle_access;

        alpc_pending_reply_unlink_target( reply_pr );
        if (reply_pr->reply_event)
        {
            reply_pr->reply_msg = msg;
            reply_pr->done = 1;
            set_event( reply_pr->reply_event );
        }
        else if (reply_pr->sender_port)
        {
            struct alpc_port *sp = reply_pr->sender_port;
            alpc_pending_reply_free( reply_pr );
            alpc_port_enqueue_msg( sp, msg );
        }
        else
        {
            alpc_pending_reply_free( reply_pr );
            alpc_message_free( msg );
        }

        reply->msg_id   = req->msg_id;
        reply->sequence = port->sequence;
        release_object( port );
        return;
    }

    /* New request or datagram: resolve target queue */
    if (port->type == CLIENT_COMM_PORT)
    {
        if (!port->peer || !port->peer->conn_port || port->peer->conn_port->status == DISCONNECTED)
        {
            if (passed_obj) release_object( passed_obj );
            release_object( port );
            set_error( STATUS_PORT_DISCONNECTED );
            return;
        }
        target = port->peer->conn_port;
    }
    else if (port->type == SERVER_COMM_PORT)
    {
        if (!port->peer || port->peer->status == DISCONNECTED)
        {
            if (passed_obj) release_object( passed_obj );
            release_object( port );
            set_error( STATUS_PORT_DISCONNECTED );
            return;
        }
        target = port->peer;
    }
    else
    {
        /* Sending a new message on a CONNECTION_PORT posts to the connection port itself */
        target = port;
    }

    if (req->reply_event)
    {
        if (!(ev = get_event_obj( current->process, req->reply_event, EVENT_MODIFY_STATE )))
        {
            if (passed_obj) release_object( passed_obj );
            release_object( port );
            return;
        }
    }

    msg = alpc_message_alloc( get_req_data(), get_req_data_size() );
    if (!msg)
    {
        if (ev) release_object( ev );
        if (passed_obj) release_object( passed_obj );
        release_object( port );
        set_error( STATUS_NO_MEMORY );
        return;
    }

    if (!msg_type)
        msg_type = (req->flags & ALPC_MSGFLG_SYNC_REQUEST) ? ALPC_MESSAGE_TYPE_REQUEST : ALPC_MESSAGE_TYPE_DATAGRAM;

    msg->type_info     = (req->type_info & 0xffff0000) | msg_type;
    msg->msg_id        = alloc_alpc_msg_id();
    msg->callback_id   = req->callback_id;
    msg->sequence      = ++port->sequence;
    msg->client_pid    = current->process->id;
    msg->client_tid    = current->id;
    msg->valid_attrs   = req->valid_attrs | ALPC_MESSAGE_CONTEXT_ATTRIBUTE;
    msg->port_context  = (port->type == CLIENT_COMM_PORT && port->peer) ? port->peer->port_context : port->port_context;
    msg->msg_context   = req->msg_context;
    msg->passed_obj    = passed_obj;
    msg->handle_flags  = req->handle_flags;
    msg->handle_access = req->handle_access;

    if ((req->flags & ALPC_MSGFLG_SYNC_REQUEST) || ev || msg_type == ALPC_MESSAGE_TYPE_REQUEST)
    {
        struct alpc_pending_reply *pr = mem_alloc( sizeof(*pr) );
        if (!pr)
        {
            if (ev) release_object( ev );
            alpc_message_free( msg );
            release_object( port );
            set_error( STATUS_NO_MEMORY );
            return;
        }
        memset( pr, 0, sizeof(*pr) );
        pr->msg_id      = msg->msg_id;
        pr->sender_port = port;
        pr->target_port = target;
        pr->reply_event = ev;
        list_add_tail( &port->pending_replies, &pr->sender_entry );
        pr->in_sender = 1;
        list_add_tail( &target->awaiting_replies, &pr->target_entry );
        pr->in_target = 1;
    }

    reply->msg_id   = msg->msg_id;
    reply->sequence = msg->sequence;
    alpc_port_enqueue_msg( target, msg );
    release_object( port );
}

/* Receive an ALPC message (or sync/connect reply) */
DECL_HANDLER(alpc_recv_message)
{
    struct alpc_port *port;
    struct alpc_message *msg = NULL;
    struct alpc_pending_reply *pr = NULL;
    data_size_t max_reply = get_reply_max_size();

    if (!(port = get_alpc_port_obj( current->process, req->port, 0 )))
        return;

    if (req->sync_msg_id)
    {
        pr = find_pending_reply( port, req->sync_msg_id );
        if (!pr)
        {
            release_object( port );
            set_error( STATUS_PORT_DISCONNECTED );
            return;
        }
        if (!pr->done && !pr->disconnected)
        {
            release_object( port );
            set_error( STATUS_PENDING );
            return;
        }
        if (pr->refused)
        {
            alpc_pending_reply_free( pr );
            release_object( port );
            set_error( STATUS_PORT_CONNECTION_REFUSED );
            return;
        }
        if (!pr->reply_msg)
        {
            alpc_pending_reply_free( pr );
            release_object( port );
            set_error( STATUS_PORT_DISCONNECTED );
            return;
        }
        msg = pr->reply_msg;
    }
    else
    {
        struct list *head = list_head( &port->msg_queue );
        if (!head)
        {
            unsigned int status = (port->status == DISCONNECTED || port->status == REFUSED)
                                  ? STATUS_PORT_DISCONNECTED : STATUS_PENDING;
            release_object( port );
            set_error( status );
            return;
        }
        msg = LIST_ENTRY( head, struct alpc_message, entry );
    }

    reply->total_data_len = msg->data_len;
    if (msg->data_len > max_reply)
    {
        release_object( port );
        set_error( STATUS_BUFFER_TOO_SMALL );
        return;
    }

    reply->type_info    = msg->type_info;
    reply->msg_id       = msg->msg_id;
    reply->callback_id  = msg->callback_id;
    reply->sequence     = msg->sequence;
    reply->client_pid   = msg->client_pid;
    reply->client_tid   = msg->client_tid;
    reply->valid_attrs  = msg->valid_attrs & req->alloc_attrs;
    reply->port_context = msg->port_context;
    reply->msg_context  = msg->msg_context;
    reply->handle_flags = msg->handle_flags;
    reply->recv_handle  = 0;

    if (msg->passed_obj && (req->alloc_attrs & ALPC_MESSAGE_HANDLE_ATTRIBUTE))
    {
        unsigned int access = msg->handle_access ? msg->handle_access : MAXIMUM_ALLOWED;
        reply->recv_handle = alloc_handle_no_access_check( current->process, msg->passed_obj, access, 0 );
        if (reply->recv_handle)
            reply->valid_attrs |= ALPC_MESSAGE_HANDLE_ATTRIBUTE;
    }

    if (msg->data_len)
        set_reply_data( msg->data, msg->data_len );

    if (pr)
    {
        alpc_pending_reply_free( pr );
    }
    else
    {
        list_remove( &msg->entry );
        alpc_message_free( msg );
        alpc_port_update_sync( port );
    }

    release_object( port );
}

/* Disconnect an ALPC port */
DECL_HANDLER(alpc_disconnect_port)
{
    struct alpc_port *port;

    if (!(port = get_alpc_port_obj( current->process, req->port, 0 )))
        return;

    alpc_port_disconnect_internal( port, 1 );
    release_object( port );
}

/* Set ALPC port information */
DECL_HANDLER(alpc_set_port_info)
{
    struct alpc_port *port;

    if (!(port = get_alpc_port_obj( current->process, req->port, 0 )))
        return;

    switch (req->info_class)
    {
    case 0: /* AlpcBasicInformation */
        port->port_context = req->port_context;
        break;
    case 2: /* AlpcAssociateCompletionPortInformation */
        if (req->comp_port)
        {
            struct completion *comp = get_completion_obj( current->process, req->comp_port, IO_COMPLETION_MODIFY_STATE );
            if (!comp)
            {
                release_object( port );
                return;
            }
            if (port->completion) release_object( port->completion );
            port->completion = comp;
            port->completion_key = req->comp_key;
            if (!list_empty( &port->msg_queue ))
                add_completion( port->completion, port->completion_key, 0, STATUS_SUCCESS, 0 );
        }
        else
        {
            if (port->completion) release_object( port->completion );
            port->completion = NULL;
            port->completion_key = 0;
        }
        break;
    default:
        break;
    }

    release_object( port );
}

/* Query ALPC port information */
DECL_HANDLER(alpc_query_port_info)
{
    struct alpc_port *port;

    if (!(port = get_alpc_port_obj( current->process, req->port, 0 )))
        return;

    reply->flags        = port->flags;
    reply->sequence     = port->sequence;
    reply->port_context = port->port_context;
    reply->max_msg_len  = port->max_msg_len;
    release_object( port );
}
