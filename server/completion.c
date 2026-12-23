/*
 * Server-side IO completion ports implementation
 *
 * Copyright (C) 2007 Andrey Turkin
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

/* FIXME: "max concurrent active threads" parameter is not used */

#include "config.h"

#include <stdarg.h>
#include <stdio.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"

#include "object.h"
#include "file.h"
#include "handle.h"
#include "request.h"


static const WCHAR completion_name[] = {'I','o','C','o','m','p','l','e','t','i','o','n'};

struct type_descr completion_type =
{
    { completion_name, sizeof(completion_name) },   /* name */
    IO_COMPLETION_ALL_ACCESS,                       /* valid_access */
    {                                               /* mapping */
        STANDARD_RIGHTS_READ | IO_COMPLETION_QUERY_STATE,
        STANDARD_RIGHTS_WRITE | IO_COMPLETION_MODIFY_STATE,
        STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE,
        IO_COMPLETION_ALL_ACCESS
    },
};

struct wait_completion_packet;

struct comp_msg
{
    struct   list queue_entry;
    apc_param_t   ckey;
    apc_param_t   cvalue;
    apc_param_t   information;
    unsigned int  status;
    struct wait_completion_packet *packet;
};

#define COMP_MSG_POOL_MAX 256

static struct list comp_msg_pool = LIST_INIT( comp_msg_pool );
static unsigned int comp_msg_pool_count;

static struct comp_msg *alloc_comp_msg( void )
{
    struct list *ptr = list_head( &comp_msg_pool );
    if (ptr)
    {
        list_remove( ptr );
        comp_msg_pool_count--;
        return LIST_ENTRY( ptr, struct comp_msg, queue_entry );
    }
    return mem_alloc( sizeof(struct comp_msg) );
}

static void free_comp_msg( struct comp_msg *msg )
{
    if (!msg) return;
    if (comp_msg_pool_count < COMP_MSG_POOL_MAX)
    {
        list_add_head( &comp_msg_pool, &msg->queue_entry );
        comp_msg_pool_count++;
    }
    else
    {
        free( msg );
    }
}

struct completion;

static void detach_comp_msg_packet( struct comp_msg *msg );
static void poll_completion_wait_packets( struct completion *completion );

struct completion_wait
{
    struct object      obj;
    obj_handle_t       handle;
    struct completion *completion;
    struct thread     *thread;
    struct comp_msg   *msg;
    struct list        wait_queue_entry;
};

struct completion
{
    struct object       obj;
    struct object      *sync;
    struct list         queue;
    struct list         wait_queue;
    struct list         wait_packets;
    unsigned int        depth;
    unsigned int        concurrent;
    unsigned int        client_signaled_wcps;
};

static void completion_wait_dump( struct object*, int );
static int completion_wait_signaled( struct object *obj, struct wait_queue_entry *entry );
static void completion_wait_satisfied( struct object *obj, struct wait_queue_entry *entry );
static void completion_wait_destroy( struct object * );

static const struct object_ops completion_wait_ops =
{
    .size         = sizeof(struct completion_wait),
    .type         = &no_type,
    .dump         = completion_wait_dump,
    .add_queue    = add_queue,
    .remove_queue = remove_queue,
    .signaled     = completion_wait_signaled,
    .satisfied    = completion_wait_satisfied,
    .destroy      = completion_wait_destroy,
};

static void completion_wait_destroy( struct object *obj )
{
    struct completion_wait *wait = (struct completion_wait *)obj;

    free_comp_msg( wait->msg );
}

static void completion_wait_dump( struct object *obj, int verbose )
{
    struct completion_wait *wait = (struct completion_wait *)obj;

    assert( obj->ops == &completion_wait_ops );
    fprintf( stderr, "Completion wait completion=%p\n", wait->completion );
}

static int completion_wait_signaled( struct object *obj, struct wait_queue_entry *entry )
{
    struct completion_wait *wait = (struct completion_wait *)obj;

    assert( obj->ops == &completion_wait_ops );
    if (!wait->completion) return 1;
    return wait->completion->depth;
}

static void completion_wait_satisfied( struct object *obj, struct wait_queue_entry *entry )
{
    struct completion_wait *wait = (struct completion_wait *)obj;
    struct list *msg_entry;
    struct comp_msg *msg;

    assert( obj->ops == &completion_wait_ops );
    if (!wait->completion)
    {
        make_wait_abandoned( entry );
        return;
    }
    msg_entry = list_head( &wait->completion->queue );
    assert( msg_entry );
    msg = LIST_ENTRY( msg_entry, struct comp_msg, queue_entry );
    --wait->completion->depth;
    list_remove( &msg->queue_entry );
    detach_comp_msg_packet( msg );
    free_comp_msg( wait->msg );
    wait->msg = msg;
}

struct completion_init_data
{
    unsigned int concurrent;
};

static void completion_dump( struct object*, int );
static bool completion_init( struct object *obj, const void *init_data );
static struct object *completion_get_sync( struct object * );
static int completion_close_handle( struct object *obj, struct process *process, obj_handle_t handle );
static void completion_destroy( struct object * );

static const struct object_ops completion_ops =
{
    .size         = sizeof(struct completion),
    .type         = &completion_type,
    .dump         = completion_dump,
    .init         = completion_init,
    .get_sync     = completion_get_sync,
    .close_handle = completion_close_handle,
    .destroy      = completion_destroy,
};

static void completion_destroy( struct object *obj)
{
    struct completion *completion = (struct completion *) obj;
    struct comp_msg *tmp, *next;

    LIST_FOR_EACH_ENTRY_SAFE( tmp, next, &completion->queue, struct comp_msg, queue_entry )
    {
        detach_comp_msg_packet( tmp );
        free_comp_msg( tmp );
    }

    if (completion->sync) release_object( completion->sync );
}

static void completion_dump( struct object *obj, int verbose )
{
    struct completion *completion = (struct completion *) obj;

    assert( obj->ops == &completion_ops );
    fprintf( stderr, "Completion depth=%u\n", completion->depth );
}

static bool completion_init( struct object *obj, const void *init_data )
{
    struct completion *completion = (struct completion *)obj;
    const struct completion_init_data *data = init_data;

    completion->depth = 0;
    completion->concurrent = data->concurrent;
    completion->client_signaled_wcps = 0;
    list_init( &completion->queue );
    list_init( &completion->wait_queue );
    list_init( &completion->wait_packets );
    return !!(completion->sync = create_internal_sync( 1, 0 ));
}

static struct object *completion_get_sync( struct object *obj )
{
    struct completion *completion = (struct completion *)obj;
    assert( obj->ops == &completion_ops );
    return grab_object( completion->sync );
}

static void cancel_completion_wait_packets( struct completion *completion );

static int completion_close_handle( struct object *obj, struct process *process, obj_handle_t handle )
{
    struct completion *completion = (struct completion *)obj;
    struct completion_wait *wait, *wait_next;
    struct comp_msg *tmp, *next;

    if (completion->obj.handle_count != 1) return 1;

    cancel_completion_wait_packets( completion );

    LIST_FOR_EACH_ENTRY_SAFE( tmp, next, &completion->queue, struct comp_msg, queue_entry )
    {
        if (tmp->packet)
        {
            list_remove( &tmp->queue_entry );
            completion->depth--;
            detach_comp_msg_packet( tmp );
            free_comp_msg( tmp );
        }
    }

    LIST_FOR_EACH_ENTRY_SAFE( wait, wait_next, &completion->wait_queue, struct completion_wait, wait_queue_entry )
    {
        assert( wait->completion );
        wait->completion = NULL;
        list_remove( &wait->wait_queue_entry );
        if (!wait->msg)
        {
            wake_up( &wait->obj, 0 );
            cleanup_thread_completion( wait->thread );
        }
    }
    signal_sync( completion->sync );
    return 1;
}

void cleanup_thread_completion( struct thread *thread )
{
    if (!thread->completion_wait) return;

    if (thread->completion_wait->handle)
    {
        close_handle( thread->process, thread->completion_wait->handle );
        thread->completion_wait->handle = 0;
    }
    if (thread->completion_wait->completion) list_remove( &thread->completion_wait->wait_queue_entry );
    release_object( &thread->completion_wait->obj );
    thread->completion_wait = NULL;
}

static struct completion_wait *create_completion_wait( struct thread *thread )
{
    struct completion_wait *wait;

    if (!(wait = alloc_object( &completion_wait_ops ))) return NULL;
    wait->completion = NULL;
    wait->thread = thread;
    wait->msg = NULL;
    if (!(wait->handle = alloc_handle( current->process, wait, SYNCHRONIZE, 0 )))
    {
        release_object( &wait->obj );
        return NULL;
    }
    return wait;
}

struct completion *get_completion_obj( struct process *process, obj_handle_t handle, unsigned int access )
{
    return (struct completion *) get_handle_obj( process, handle, access, &completion_ops );
}

static void enqueue_comp_msg( struct completion *completion, struct comp_msg *msg )
{
    struct completion_wait *wait;

    list_add_tail( &completion->queue, &msg->queue_entry );
    completion->depth++;
    LIST_FOR_EACH_ENTRY( wait, &completion->wait_queue, struct completion_wait, wait_queue_entry )
    {
        wake_up( &wait->obj, 1 );
        if (list_empty( &completion->queue )) return;
    }
    if (!list_empty( &completion->queue )) signal_sync( completion->sync );
}

void add_completion( struct completion *completion, apc_param_t ckey, apc_param_t cvalue,
                     unsigned int status, apc_param_t information )
{
    struct comp_msg *msg = alloc_comp_msg();

    if (!msg)
        return;

    msg->ckey = ckey;
    msg->cvalue = cvalue;
    msg->status = status;
    msg->information = information;
    msg->packet = NULL;

    enqueue_comp_msg( completion, msg );
}

/* create a completion */
DECL_HANDLER(create_completion)
{
    struct completion_init_data data = { .concurrent = req->concurrent };
    struct object_params params = { .ops = &completion_ops, .access = req->access, .init_data = &data };

    if (!get_req_object_attributes( &params )) return;
    reply->handle = create_named_obj_handle( current->process, &params );
    if (params.root) release_object( params.root );
}

/* open a completion */
DECL_HANDLER(open_completion)
{
    reply->handle = open_object( current->process, req->rootdir, req->access,
                                 &completion_ops, get_req_unicode_str(), req->attributes );
}


/* add completion to completion port */
DECL_HANDLER(add_completion)
{
    struct completion* completion = get_completion_obj( current->process, req->handle, IO_COMPLETION_MODIFY_STATE );
    struct reserve *reserve = NULL;

    if (!completion) return;

    if (req->reserve_handle && !(reserve = get_completion_reserve_obj( current->process, req->reserve_handle, 0 )))
    {
        release_object( completion );
        return;
    }

    add_completion( completion, req->ckey, req->cvalue, req->status, req->information );

    if (reserve) release_object( reserve );
    release_object( completion );
}

/* get completion from completion port */
DECL_HANDLER(remove_completion)
{
    struct completion* completion = get_completion_obj( current->process, req->handle, IO_COMPLETION_MODIFY_STATE );
    struct list *entry;
    struct comp_msg *msg;

    if (!completion) return;

    poll_completion_wait_packets( completion );

    entry = list_head( &completion->queue );
    if (req->alertable && !list_empty( &current->user_apc )
        && !(entry && current->completion_wait && current->completion_wait->completion == completion))
    {
        set_error( STATUS_USER_APC );
        release_object( completion );
        return;
    }
    if (current->completion_wait)
    {
        list_remove( &current->completion_wait->wait_queue_entry );
    }
    else if (!(current->completion_wait = create_completion_wait( current )))
    {
        release_object( completion );
        return;
    }
    current->completion_wait->completion = completion;
    list_add_head( &completion->wait_queue, &current->completion_wait->wait_queue_entry );
    if (!entry)
    {
        reply->wait_handle = current->completion_wait->handle;
        set_error( STATUS_PENDING );
    }
    else
    {
        list_remove( entry );
        completion->depth--;
        msg = LIST_ENTRY( entry, struct comp_msg, queue_entry );
        detach_comp_msg_packet( msg );
        reply->ckey = msg->ckey;
        reply->cvalue = msg->cvalue;
        reply->status = msg->status;
        reply->information = msg->information;
        free_comp_msg( msg );
        reply->wait_handle = 0;
        if (list_empty( &completion->queue )) reset_sync( completion->sync );
    }

    release_object( completion );
}

/* get completion after successful waiting for it */
DECL_HANDLER(get_thread_completion)
{
    struct comp_msg *msg;

    if (!current->completion_wait || !(msg = current->completion_wait->msg))
    {
        set_error( STATUS_INVALID_HANDLE );
        return;
    }

    reply->ckey = msg->ckey;
    reply->cvalue = msg->cvalue;
    reply->status = msg->status;
    reply->information = msg->information;
    free_comp_msg( msg );
    current->completion_wait->msg = NULL;
    if (!current->completion_wait->completion) cleanup_thread_completion( current );
}

/* get queue depth for completion port */
DECL_HANDLER(query_completion)
{
    struct completion* completion = get_completion_obj( current->process, req->handle, IO_COMPLETION_QUERY_STATE );

    if (!completion) return;

    poll_completion_wait_packets( completion );
    reply->depth = completion->depth;

    release_object( completion );
}


/* WaitCompletionPacket object implementation */

#define WAIT_COMPLETION_PACKET_MODIFY_STATE 0x0001
#define WAIT_COMPLETION_PACKET_ALL_ACCESS   (STANDARD_RIGHTS_REQUIRED | WAIT_COMPLETION_PACKET_MODIFY_STATE)

static const WCHAR wait_completion_packet_name[] =
    {'W','a','i','t','C','o','m','p','l','e','t','i','o','n','P','a','c','k','e','t'};

struct type_descr wait_completion_packet_type =
{
    { wait_completion_packet_name, sizeof(wait_completion_packet_name) },
    WAIT_COMPLETION_PACKET_ALL_ACCESS,
    {
        STANDARD_RIGHTS_READ,
        STANDARD_RIGHTS_WRITE | WAIT_COMPLETION_PACKET_MODIFY_STATE,
        STANDARD_RIGHTS_EXECUTE,
        WAIT_COMPLETION_PACKET_ALL_ACCESS
    },
};

enum wcp_state
{
    WCP_UNASSOCIATED = 0,
    WCP_ASSOCIATED   = 1,
    WCP_QUEUED       = 2,
};

struct wait_completion_packet
{
    struct object      obj;
    enum wcp_state     state;
    struct completion *completion;
    struct object     *target;
    struct object     *target_sync;
    struct comp_msg   *msg;
    apc_param_t        ckey;
    apc_param_t        cvalue;
    apc_param_t        information;
    unsigned int       status;
    int                inproc_client_signaled;
    struct list        active_entry;
    struct list        sync_entry;
    struct list        comp_entry;
};

#define WCP_SYNC_HASH_SIZE 256
#define WCP_SYNC_HASH_MASK (WCP_SYNC_HASH_SIZE - 1)

static struct list active_wait_packets = LIST_INIT( active_wait_packets );
static struct list wcp_sync_hash[WCP_SYNC_HASH_SIZE];
static int wcp_sync_hash_initialized = 0;
static unsigned int active_wcp_count = 0;
static unsigned int inproc_client_wcp_count = 0;
static struct timeout_user *wcp_poll_timeout = NULL;

static inline unsigned int wcp_sync_hash_index( const struct object *sync )
{
    ULONG_PTR key = (ULONG_PTR)sync;
    return (unsigned int)((key >> 4) ^ (key >> 12)) & WCP_SYNC_HASH_MASK;
}

static void init_wcp_sync_hash( void )
{
    unsigned int i;
    for (i = 0; i < WCP_SYNC_HASH_SIZE; i++) list_init( &wcp_sync_hash[i] );
    wcp_sync_hash_initialized = 1;
}

static void wcp_dump( struct object *obj, int verbose );
static bool wcp_init( struct object *obj, const void *init_data );
static void wcp_destroy( struct object *obj );

static const struct object_ops wait_completion_packet_ops =
{
    .size    = sizeof(struct wait_completion_packet),
    .type    = &wait_completion_packet_type,
    .dump    = wcp_dump,
    .init    = wcp_init,
    .destroy = wcp_destroy,
};

static void wcp_poll_timeout_cb( void *private );

static void update_wcp_poll_timer( void )
{
    if (inproc_client_wcp_count && !wcp_poll_timeout)
        wcp_poll_timeout = add_timeout_user( -5 * 10000, wcp_poll_timeout_cb, NULL );
    else if (!inproc_client_wcp_count && wcp_poll_timeout)
    {
        remove_timeout_user( wcp_poll_timeout );
        wcp_poll_timeout = NULL;
    }
}

static void wcp_unlink_associated( struct wait_completion_packet *pkt )
{
    assert( pkt->state == WCP_ASSOCIATED );
    list_remove( &pkt->active_entry );
    list_remove( &pkt->sync_entry );
    list_remove( &pkt->comp_entry );
    assert( active_wcp_count > 0 );
    active_wcp_count--;
    if (pkt->inproc_client_signaled)
    {
        pkt->inproc_client_signaled = 0;
        assert( pkt->completion && pkt->completion->client_signaled_wcps > 0 );
        pkt->completion->client_signaled_wcps--;
        assert( inproc_client_wcp_count > 0 );
        inproc_client_wcp_count--;
        update_wcp_poll_timer();
    }
    if (pkt->target_sync)
    {
        release_object( pkt->target_sync );
        pkt->target_sync = NULL;
    }
    if (pkt->target)
    {
        release_object( pkt->target );
        pkt->target = NULL;
    }
}

static void detach_comp_msg_packet( struct comp_msg *msg )
{
    if (msg->packet)
    {
        struct wait_completion_packet *pkt = msg->packet;
        msg->packet = NULL;
        pkt->msg = NULL;
        pkt->state = WCP_UNASSOCIATED;
        if (pkt->completion)
        {
            release_object( pkt->completion );
            pkt->completion = NULL;
        }
        release_object( pkt );
    }
}

static void cancel_completion_wait_packets( struct completion *completion )
{
    struct wait_completion_packet *pkt, *next;

    LIST_FOR_EACH_ENTRY_SAFE( pkt, next, &completion->wait_packets, struct wait_completion_packet, comp_entry )
    {
        wcp_unlink_associated( pkt );
        pkt->state = WCP_UNASSOCIATED;
        release_object( pkt->completion );
        pkt->completion = NULL;
    }
}

static void wcp_dump( struct object *obj, int verbose )
{
    struct wait_completion_packet *pkt = (struct wait_completion_packet *)obj;
    assert( obj->ops == &wait_completion_packet_ops );
    fprintf( stderr, "WaitCompletionPacket state=%d\n", pkt->state );
}

static bool wcp_init( struct object *obj, const void *init_data )
{
    struct wait_completion_packet *pkt = (struct wait_completion_packet *)obj;
    pkt->state = WCP_UNASSOCIATED;
    pkt->completion = NULL;
    pkt->target = NULL;
    pkt->target_sync = NULL;
    pkt->msg = NULL;
    pkt->inproc_client_signaled = 0;
    list_init( &pkt->active_entry );
    list_init( &pkt->sync_entry );
    list_init( &pkt->comp_entry );
    return true;
}

static void wcp_destroy( struct object *obj )
{
    struct wait_completion_packet *pkt = (struct wait_completion_packet *)obj;
    assert( obj->ops == &wait_completion_packet_ops );
    if (pkt->state == WCP_ASSOCIATED) wcp_unlink_associated( pkt );
    if (pkt->completion) release_object( pkt->completion );
}

static int try_acquire_sync_nonblocking( struct object *sync )
{
    int ret = inproc_sync_try_acquire( sync );
    if (ret >= 0) return ret;
    if (sync->ops->signaled && sync->ops->signaled( sync, NULL ))
    {
        if (sync->ops->satisfied) sync->ops->satisfied( sync, NULL );
        return 1;
    }
    return 0;
}

static int fire_wait_completion_packet( struct wait_completion_packet *pkt )
{
    struct completion *completion = pkt->completion;
    struct comp_msg *msg = alloc_comp_msg();

    if (!msg) return 0;

    if (pkt->state == WCP_ASSOCIATED) wcp_unlink_associated( pkt );

    msg->ckey = pkt->ckey;
    msg->cvalue = pkt->cvalue;
    msg->status = pkt->status;
    msg->information = pkt->information;
    msg->packet = (struct wait_completion_packet *)grab_object( pkt );
    pkt->msg = msg;
    pkt->state = WCP_QUEUED;

    enqueue_comp_msg( completion, msg );
    return 1;
}

void notify_wait_completion_packets( struct object *sync )
{
    struct list *bucket;
    struct wait_completion_packet *pkt, *next;

    if (!active_wcp_count) return;
    bucket = &wcp_sync_hash[wcp_sync_hash_index( sync )];
    LIST_FOR_EACH_ENTRY_SAFE( pkt, next, bucket, struct wait_completion_packet, sync_entry )
    {
        if (pkt->target_sync != sync) continue;
        if (try_acquire_sync_nonblocking( sync ))
            fire_wait_completion_packet( pkt );
    }
}

static void poll_completion_wait_packets( struct completion *completion )
{
    struct wait_completion_packet *pkt, *next;

    if (!completion->client_signaled_wcps) return;
    LIST_FOR_EACH_ENTRY_SAFE( pkt, next, &completion->wait_packets, struct wait_completion_packet, comp_entry )
    {
        if (!pkt->inproc_client_signaled) continue;
        if (try_acquire_sync_nonblocking( pkt->target_sync ))
            fire_wait_completion_packet( pkt );
    }
}

static void poll_active_wait_completion_packets( void )
{
    struct wait_completion_packet *pkt, *next;

    if (!active_wcp_count) return;
    LIST_FOR_EACH_ENTRY_SAFE( pkt, next, &active_wait_packets, struct wait_completion_packet, active_entry )
    {
        if (try_acquire_sync_nonblocking( pkt->target_sync ))
            fire_wait_completion_packet( pkt );
    }
}

static void wcp_poll_timeout_cb( void *private )
{
    wcp_poll_timeout = NULL;
    poll_active_wait_completion_packets();
    update_wcp_poll_timer();
}

DECL_HANDLER(create_wait_completion_packet)
{
    struct object_params params = { .ops = &wait_completion_packet_ops, .access = req->access };

    if (!get_req_object_attributes( &params )) return;
    reply->handle = create_named_obj_handle( current->process, &params );
    if (params.root) release_object( params.root );
}

DECL_HANDLER(associate_wait_completion_packet)
{
    struct wait_completion_packet *pkt;
    struct completion *completion;
    struct object *target, *sync;

    if (!(pkt = (struct wait_completion_packet *)get_handle_obj( current->process, req->packet,
                                                                 WAIT_COMPLETION_PACKET_MODIFY_STATE,
                                                                 &wait_completion_packet_ops )))
        return;

    if (!(completion = get_completion_obj( current->process, req->completion, IO_COMPLETION_MODIFY_STATE )))
    {
        release_object( pkt );
        return;
    }

    if (!(target = get_handle_obj( current->process, req->target, SYNCHRONIZE, NULL )))
    {
        release_object( completion );
        release_object( pkt );
        return;
    }

    if (target->ops->type == &mutex_type || target->ops->type == &completion_type)
    {
        set_error( STATUS_INVALID_PARAMETER_3 );
        goto done;
    }

    if (target->ops->get_sync)
        sync = target->ops->get_sync( target );
    else
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        goto done;
    }

    if (!sync)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        goto done;
    }

    if (pkt->state != WCP_UNASSOCIATED)
    {
        release_object( sync );
        set_error( STATUS_INVALID_PARAMETER_1 );
        goto done;
    }

    pkt->completion  = (struct completion *)grab_object( completion );
    pkt->ckey        = req->ckey;
    pkt->cvalue      = req->cvalue;
    pkt->status      = req->status;
    pkt->information = req->information;

    if (try_acquire_sync_nonblocking( sync ))
    {
        release_object( sync );
        if (!fire_wait_completion_packet( pkt ))
        {
            release_object( pkt->completion );
            pkt->completion = NULL;
            goto done;
        }
        reply->already_signaled = 1;
    }
    else
    {
        if (!wcp_sync_hash_initialized) init_wcp_sync_hash();
        pkt->state = WCP_ASSOCIATED;
        pkt->target = grab_object( target );
        pkt->target_sync = sync;
        pkt->inproc_client_signaled = inproc_sync_is_client_signaled( sync );
        list_add_tail( &active_wait_packets, &pkt->active_entry );
        list_add_tail( &wcp_sync_hash[wcp_sync_hash_index( sync )], &pkt->sync_entry );
        list_add_tail( &completion->wait_packets, &pkt->comp_entry );
        active_wcp_count++;
        if (pkt->inproc_client_signaled)
        {
            completion->client_signaled_wcps++;
            inproc_client_wcp_count++;
            update_wcp_poll_timer();
        }
        reply->already_signaled = 0;
    }

done:
    release_object( target );
    release_object( completion );
    release_object( pkt );
}

DECL_HANDLER(cancel_wait_completion_packet)
{
    struct wait_completion_packet *pkt;

    if (!(pkt = (struct wait_completion_packet *)get_handle_obj( current->process, req->packet,
                                                                 WAIT_COMPLETION_PACKET_MODIFY_STATE,
                                                                 &wait_completion_packet_ops )))
        return;

    if (pkt->state == WCP_ASSOCIATED && pkt->inproc_client_signaled)
    {
        struct object *sync = grab_object( pkt->target_sync );
        notify_wait_completion_packets( sync );
        release_object( sync );
    }

    switch (pkt->state)
    {
    case WCP_UNASSOCIATED:
        set_error( STATUS_CANCELLED );
        break;
    case WCP_ASSOCIATED:
        wcp_unlink_associated( pkt );
        pkt->state = WCP_UNASSOCIATED;
        if (pkt->completion)
        {
            release_object( pkt->completion );
            pkt->completion = NULL;
        }
        break;
    case WCP_QUEUED:
        if (req->remove_signaled)
        {
            struct completion *completion = pkt->completion;
            struct comp_msg *msg = pkt->msg;
            assert( completion && msg );
            list_remove( &msg->queue_entry );
            completion->depth--;
            if (list_empty( &completion->queue )) reset_sync( completion->sync );
            detach_comp_msg_packet( msg );
            free_comp_msg( msg );
        }
        else
        {
            set_error( STATUS_PENDING );
        }
        break;
    }

    release_object( pkt );
}

DECL_HANDLER(poll_wait_completion_packets)
{
    if (req->pulse && req->handle)
    {
        struct object *obj = get_handle_obj( current->process, req->handle, 0, NULL );
        if (obj)
        {
            struct object *sync = obj->ops->get_sync ? obj->ops->get_sync( obj ) : NULL;
            if (sync)
            {
                if (active_wcp_count)
                {
                    int manual = inproc_sync_is_manual_event( sync );
                    struct list *bucket = &wcp_sync_hash[wcp_sync_hash_index( sync )];
                    struct wait_completion_packet *pkt, *next;
                    LIST_FOR_EACH_ENTRY_SAFE( pkt, next, bucket,
                                              struct wait_completion_packet, sync_entry )
                    {
                        if (pkt->target_sync != sync) continue;
                        fire_wait_completion_packet( pkt );
                        if (!manual) break;
                    }
                }
                release_object( sync );
            }
            release_object( obj );
        }
        clear_error();
        return;
    }
    poll_active_wait_completion_packets();
}
