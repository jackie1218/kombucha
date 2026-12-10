/*
 * Waitable timers management
 *
 * Copyright (C) 1999 Alexandre Julliard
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

#include "config.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/types.h>
#include <stdarg.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"

#include "file.h"
#include "handle.h"
#include "request.h"

static const WCHAR timer_name[] = {'T','i','m','e','r'};
static const WCHAR irtimer_name[] = {'I','R','T','i','m','e','r'};

struct type_descr timer_type =
{
    { timer_name, sizeof(timer_name) },   /* name */
    TIMER_ALL_ACCESS,                     /* valid_access */
    {                                     /* mapping */
        STANDARD_RIGHTS_READ | TIMER_QUERY_STATE,
        STANDARD_RIGHTS_WRITE | TIMER_MODIFY_STATE,
        STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE,
        TIMER_ALL_ACCESS
    },
};

struct type_descr irtimer_type =
{
    { irtimer_name, sizeof(irtimer_name) }, /* name */
    TIMER_ALL_ACCESS,                       /* valid_access */
    {                                       /* mapping */
        STANDARD_RIGHTS_READ | TIMER_QUERY_STATE,
        STANDARD_RIGHTS_WRITE | TIMER_MODIFY_STATE,
        STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE,
        TIMER_ALL_ACCESS
    },
};

struct timer
{
    struct object        obj;       /* object header */
    struct object       *sync;      /* sync object for wait/signal */
    int                  manual;    /* manual reset */
    int                  no_wake;   /* TIMER_NO_WAKE (Timer2) */
    int                  signaled;  /* current signaled state */
    abstime_t            period;    /* timer period in 100ns units */
    abstime_t            when;      /* next expiration */
    struct timeout_user *timeout;   /* timeout user */
    struct thread       *thread;    /* thread that set the APC function */
    client_ptr_t         callback;  /* callback APC function */
    client_ptr_t         arg;       /* callback argument */
};

struct timer_init_data
{
    int manual;
    int no_wake;
};

static void timer_dump( struct object *obj, int verbose );
static bool timer_init( struct object *obj, const void *init_data );
static struct object *timer_get_sync( struct object *obj );
static void timer_destroy( struct object *obj );

static const struct object_ops timer_ops =
{
    .size     = sizeof(struct timer),
    .type     = &timer_type,
    .dump     = timer_dump,
    .init     = timer_init,
    .get_sync = timer_get_sync,
    .destroy  = timer_destroy,
};

static const struct object_ops irtimer_ops =
{
    .size     = sizeof(struct timer),
    .type     = &irtimer_type,
    .dump     = timer_dump,
    .init     = timer_init,
    .get_sync = timer_get_sync,
    .destroy  = timer_destroy,
};


/* callback on timer expiration */
static void timer_callback( void *private )
{
    struct timer *timer = (struct timer *)private;

    /* queue an APC */
    if (timer->thread)
    {
        union apc_call data;

        assert (timer->callback);
        memset( &data, 0, sizeof(data) );
        data.type         = APC_USER;
        data.user.flags   = 0;
        data.user.func    = timer->callback;
        data.user.args[0] = timer->arg;
        data.user.args[1] = (unsigned int)timer->when;
        data.user.args[2] = timer->when >> 32;

        if (!thread_queue_apc( NULL, timer->thread, &timer->obj, &data ))
        {
            release_object( timer->thread );
            timer->thread = NULL;
        }
    }

    if (timer->period)  /* schedule the next expiration */
    {
        unsigned long long cur, per;
        if (timer->when > 0) timer->when = -monotonic_time;
        cur = (unsigned long long)(-timer->when);
        per = (unsigned long long)timer->period;
        if (per > (unsigned long long)LLONG_MAX - cur) timer->when = -LLONG_MAX;
        else timer->when = -(abstime_t)(cur + per);
        timer->timeout = add_timeout_user( abstime_to_timeout(timer->when), timer_callback, timer );
    }
    else timer->timeout = NULL;

    timer->signaled = 1;
    signal_sync( timer->sync );
}

static int timer_is_signaled( struct timer *timer )
{
    int peek = inproc_sync_is_signaled_peek( timer->sync );
    if (peek >= 0) timer->signaled = peek;
    return timer->signaled;
}

/* cancel a running timer */
static int cancel_timer( struct timer *timer )
{
    int signaled = timer_is_signaled( timer );

    if (timer->timeout)
    {
        remove_timeout_user( timer->timeout );
        timer->timeout = NULL;
    }
    if (timer->thread)
    {
        thread_cancel_apc( timer->thread, &timer->obj, APC_USER );
        release_object( timer->thread );
        timer->thread = NULL;
    }
    return signaled;
}

/* set the timer expiration and period (period in 100ns units) */
static int set_timer( struct timer *timer, timeout_t expire, abstime_t period,
                      client_ptr_t callback, client_ptr_t arg )
{
    int signaled = cancel_timer( timer );
    timer->signaled = 0;
    reset_sync( timer->sync );
    if (expire <= 0)
    {
        unsigned long long rel = (expire == LLONG_MIN) ? (unsigned long long)LLONG_MAX : (unsigned long long)(-expire);
        unsigned long long mono = (unsigned long long)monotonic_time;
        if (rel > (unsigned long long)LLONG_MAX - mono) timer->when = -LLONG_MAX;
        else timer->when = -(abstime_t)(rel + mono);
    }
    else
        timer->when = max( expire, current_time );
    timer->period   = period;
    timer->callback = callback;
    timer->arg      = arg;
    if (callback) timer->thread = (struct thread *)grab_object( current );
    if (expire == 0 || (expire > 0 && expire <= current_time))
    {
        timer_callback( timer );
    }
    else if (expire != TIMEOUT_INFINITE)
    {
        timer->timeout = add_timeout_user( expire, timer_callback, timer );
    }
    return signaled;
}

static void timer_dump( struct object *obj, int verbose )
{
    struct timer *timer = (struct timer *)obj;
    timeout_t timeout = abstime_to_timeout( timer->when );
    assert( obj->ops == &timer_ops || obj->ops == &irtimer_ops );
    fprintf( stderr, "Timer manual=%d when=%s period=%llu\n",
             timer->manual, get_timeout_str(timeout), (unsigned long long)timer->period );
}

static bool timer_init( struct object *obj, const void *init_data )
{
    struct timer *timer = (struct timer *)obj;
    const struct timer_init_data *data = init_data;

    timer->sync     = NULL;
    timer->manual   = data->manual;
    timer->no_wake  = data->no_wake;
    timer->signaled = 0;
    timer->when     = 0;
    timer->period   = 0;
    timer->timeout  = NULL;
    timer->thread   = NULL;
    return !!(timer->sync = create_internal_sync( data->manual, 0 ));
}

static struct object *timer_get_sync( struct object *obj )
{
    struct timer *timer = (struct timer *)obj;
    assert( obj->ops == &timer_ops || obj->ops == &irtimer_ops );
    return grab_object( timer->sync );
}

static void timer_destroy( struct object *obj )
{
    struct timer *timer = (struct timer *)obj;
    assert( obj->ops == &timer_ops || obj->ops == &irtimer_ops );

    if (timer->timeout) remove_timeout_user( timer->timeout );
    if (timer->thread) release_object( timer->thread );
    if (timer->sync) release_object( timer->sync );
}

/* create a timer */
DECL_HANDLER(create_timer)
{
    struct timer_init_data data = { .manual = req->manual, .no_wake = 0 };
    struct object_params params = { .ops = &timer_ops, .access = req->access, .init_data = &data };

    if (!get_req_object_attributes( &params )) return;
    reply->handle = create_named_obj_handle( current->process, &params );
    if (params.root) release_object( params.root );
}

/* open a handle to a timer */
DECL_HANDLER(open_timer)
{
    reply->handle = open_object( current->process, req->rootdir, req->access,
                                 &timer_ops, get_req_unicode_str(), req->attributes );
}

/* set a waitable timer */
DECL_HANDLER(set_timer)
{
    struct timer *timer;

    if (req->allow_irtimer)
    {
        struct object *obj = get_handle_obj( current->process, req->handle, TIMER_MODIFY_STATE, NULL );
        if (!obj) return;
        if (obj->ops != &timer_ops && obj->ops != &irtimer_ops)
        {
            release_object( obj );
            set_error( STATUS_OBJECT_TYPE_MISMATCH );
            return;
        }
        timer = (struct timer *)obj;
    }
    else
    {
        timer = (struct timer *)get_handle_obj( current->process, req->handle,
                                                TIMER_MODIFY_STATE, &timer_ops );
        if (!timer) return;
    }

    reply->signaled = set_timer( timer, req->expire, (abstime_t)(unsigned int)req->period * 10000,
                                 req->callback, req->arg );
    release_object( timer );
}

/* cancel a waitable timer */
DECL_HANDLER(cancel_timer)
{
    struct timer *timer;

    if ((timer = (struct timer *)get_handle_obj( current->process, req->handle,
                                                 TIMER_MODIFY_STATE, &timer_ops )))
    {
        reply->signaled = cancel_timer( timer );
        release_object( timer );
    }
}

/* Get information on a waitable timer */
DECL_HANDLER(get_timer_info)
{
    struct timer *timer;

    if ((timer = (struct timer *)get_handle_obj( current->process, req->handle,
                                                 TIMER_QUERY_STATE, &timer_ops )))
    {
        reply->when      = timer->when;
        reply->signaled  = timer_is_signaled( timer );
        release_object( timer );
    }
}

/* create a Timer2 (IRTimer) */
DECL_HANDLER(create_timer2)
{
    struct timer_init_data data =
    {
        .manual  = !!(req->attributes & 0x80000000),
        .no_wake = !!(req->attributes & 0x00000008),
    };
    struct object_params params = { .ops = &irtimer_ops, .access = req->access, .init_data = &data };

    if ((req->attributes & ~0x8000000e) || (req->attributes & 0xe) == 0xa || (req->attributes & 0xe) == 0xe)
    {
        set_error( STATUS_INVALID_PARAMETER_4 );
        return;
    }
    if (!get_req_object_attributes( &params )) return;
    reply->handle = create_named_obj_handle( current->process, &params );
    if (params.root) release_object( params.root );
}

/* set a Timer2 (IRTimer) */
DECL_HANDLER(set_timer2)
{
    struct timer *timer;

    if (!(timer = (struct timer *)get_handle_obj( current->process, req->handle,
                                                  TIMER_MODIFY_STATE, &irtimer_ops )))
        return;

    if (timer->no_wake && req->period != 0)
    {
        set_error( STATUS_INVALID_PARAMETER );
        release_object( timer );
        return;
    }

    set_timer( timer, req->expire, req->period, 0, 0 );
    release_object( timer );
}

/* cancel a Timer2 (IRTimer) */
DECL_HANDLER(cancel_timer2)
{
    struct timer *timer;

    if ((timer = (struct timer *)get_handle_obj( current->process, req->handle,
                                                 TIMER_MODIFY_STATE, &irtimer_ops )))
    {
        cancel_timer( timer );
        release_object( timer );
    }
}
