/*
 * In-process synchronization primitives
 *
 * Copyright (C) 2021-2022 Elizabeth Figura for CodeWeavers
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
#include <errno.h>
#include <stdint.h>
#include <stdio.h>

#include "ntstatus.h"
#include "winternl.h"

#include "file.h"
#include "handle.h"
#include "process.h"
#include "request.h"
#include "thread.h"
#include "user.h"

#ifdef HAVE_LINUX_NTSYNC_H
# include <linux/ntsync.h>
#endif

#ifdef NTSYNC_IOC_EVENT_READ

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

int get_inproc_device_fd(void)
{
    static int fd = -2;
    if (fd == -2) fd = open( "/dev/ntsync", O_CLOEXEC | O_RDONLY );
    return fd;
}

#define INPROC_MUTEX_HASH_SIZE 64

struct inproc_sync
{
    struct object          obj;  /* object header */
    enum inproc_sync_type  type;
    int                    fd;
    process_id_t           owner_pid;    /* creator process id if private, 0 if shared */
    int                    may_be_owned; /* non-zero if mutex was created owned or exported */
    struct list            entry;
};

static struct list process_inproc_mutexes[INPROC_MUTEX_HASH_SIZE];
static int process_inproc_mutexes_inited;
static struct list shared_inproc_mutexes = LIST_INIT( shared_inproc_mutexes );

static inline unsigned int inproc_mutex_hash( process_id_t pid )
{
    return ((unsigned int)pid * 2654435761u) % INPROC_MUTEX_HASH_SIZE;
}

static void init_inproc_mutex_buckets(void)
{
    unsigned int i;
    if (process_inproc_mutexes_inited) return;
    for (i = 0; i < INPROC_MUTEX_HASH_SIZE; i++) list_init( &process_inproc_mutexes[i] );
    process_inproc_mutexes_inited = 1;
}

struct orphaned_inproc_mutex
{
    struct list          entry;
    int                  fd;
    process_id_t         owner_pid;
    struct timeout_user *gc_timeout;
};

static struct list orphaned_inproc_mutexes = LIST_INIT( orphaned_inproc_mutexes );

static int is_inproc_mutex_owner_alive( unsigned int tid )
{
    unsigned int saved_err = get_error();
    struct thread *thread = get_thread_from_id( tid );
    int alive = (thread && thread->state != TERMINATED);
    if (thread) release_object( thread );
    else set_error( saved_err );
    return alive;
}

static void orphan_mutex_gc_timeout( void *private )
{
    struct orphaned_inproc_mutex *orph = private;
    struct ntsync_mutex_args args;
    int ret;

    orph->gc_timeout = NULL;
    ret = ioctl( orph->fd, NTSYNC_IOC_MUTEX_READ, &args );
    if (ret == -1 || !args.count)
    {
        list_remove( &orph->entry );
        close( orph->fd );
        free( orph );
        return;
    }
    if (!is_inproc_mutex_owner_alive( args.owner ))
        ioctl( orph->fd, NTSYNC_IOC_MUTEX_KILL, &args.owner );
    orph->gc_timeout = add_timeout_user( -TICKS_PER_SEC / 4, orphan_mutex_gc_timeout, orph );
}

static void inproc_sync_dump( struct object *obj, int verbose );
static int inproc_sync_signal( struct object *obj, unsigned int access, int signal );
static void inproc_sync_destroy( struct object *obj );

static const struct object_ops inproc_sync_ops =
{
    .size    = sizeof(struct inproc_sync),
    .type    = &no_type,
    .dump    = inproc_sync_dump,
    .signal  = inproc_sync_signal,
    .destroy = inproc_sync_destroy,
};

int get_inproc_sync_fd( struct inproc_sync *sync )
{
    if (!sync) return -1;
    return sync->fd;
}

struct inproc_sync *create_inproc_internal_sync( int manual, int signaled )
{
    struct ntsync_event_args args = {.signaled = signaled, .manual = manual};
    struct inproc_sync *event;

    if (!(event = alloc_object( &inproc_sync_ops ))) return NULL;
    event->type         = INPROC_SYNC_INTERNAL;
    event->fd           = ioctl( get_inproc_device_fd(), NTSYNC_IOC_CREATE_EVENT, &args );
    event->owner_pid    = 0;
    event->may_be_owned = 0;
    list_init( &event->entry );

    if (event->fd == -1)
    {
        set_error( STATUS_TOO_MANY_OPENED_FILES );
        release_object( event );
        return NULL;
    }
    return event;
}

struct inproc_sync *create_inproc_event_sync( int manual, int signaled )
{
    struct ntsync_event_args args = {.signaled = signaled, .manual = manual};
    struct inproc_sync *event;

    if (!(event = alloc_object( &inproc_sync_ops ))) return NULL;
    event->type         = INPROC_SYNC_EVENT;
    event->fd           = ioctl( get_inproc_device_fd(), NTSYNC_IOC_CREATE_EVENT, &args );
    event->owner_pid    = 0;
    event->may_be_owned = 0;
    list_init( &event->entry );

    if (event->fd == -1)
    {
        set_error( STATUS_TOO_MANY_OPENED_FILES );
        release_object( event );
        return NULL;
    }
    return event;
}

struct inproc_sync *create_inproc_mutex_sync( thread_id_t owner, unsigned int count )
{
    struct ntsync_mutex_args args = {.owner = owner, .count = count};
    struct inproc_sync *mutex;

    if (!(mutex = alloc_object( &inproc_sync_ops ))) return NULL;
    mutex->type         = INPROC_SYNC_MUTEX;
    mutex->fd           = ioctl( get_inproc_device_fd(), NTSYNC_IOC_CREATE_MUTEX, &args );
    mutex->may_be_owned = (count != 0);
    init_inproc_mutex_buckets();
    if (current && current->process)
    {
        mutex->owner_pid = current->process->id;
        list_add_tail( &process_inproc_mutexes[inproc_mutex_hash( mutex->owner_pid )], &mutex->entry );
    }
    else
    {
        mutex->owner_pid = 0;
        list_add_tail( &shared_inproc_mutexes, &mutex->entry );
    }

    if (mutex->fd == -1)
    {
        set_error( STATUS_TOO_MANY_OPENED_FILES );
        release_object( mutex );
        return NULL;
    }
    return mutex;
}

struct inproc_sync *create_inproc_semaphore_sync( unsigned int initial, unsigned int max )
{
    struct ntsync_sem_args args = {.count = initial, .max = max};
    struct inproc_sync *sem;

    if (!(sem = alloc_object( &inproc_sync_ops ))) return NULL;
    sem->type         = INPROC_SYNC_SEMAPHORE;
    sem->fd           = ioctl( get_inproc_device_fd(), NTSYNC_IOC_CREATE_SEM, &args );
    sem->owner_pid    = 0;
    sem->may_be_owned = 0;
    list_init( &sem->entry );

    if (sem->fd == -1)
    {
        set_error( STATUS_TOO_MANY_OPENED_FILES );
        release_object( sem );
        return NULL;
    }
    return sem;
}

static void inproc_sync_dump( struct object *obj, int verbose )
{
    struct inproc_sync *sync = (struct inproc_sync *)obj;
    assert( obj->ops == &inproc_sync_ops );
    fprintf( stderr, "Inproc sync type=%d, fd=%d\n", sync->type, sync->fd );
}

void signal_inproc_sync( struct inproc_sync *sync )
{
    __u32 count;
    if (debug_level) fprintf( stderr, "set_inproc_event %d\n", sync->fd );
    ioctl( sync->fd, NTSYNC_IOC_EVENT_SET, &count );
    notify_wait_completion_packets( &sync->obj );
}

void reset_inproc_sync( struct inproc_sync *sync )
{
    __u32 count;
    if (debug_level) fprintf( stderr, "reset_inproc_event %d\n", sync->fd );
    ioctl( sync->fd, NTSYNC_IOC_EVENT_RESET, &count );
}

static int inproc_sync_signal( struct object *obj, unsigned int access, int signal )
{
    struct inproc_sync *sync = (struct inproc_sync *)obj;
    assert( obj->ops == &inproc_sync_ops );

    assert( sync->type == INPROC_SYNC_INTERNAL || sync->type == INPROC_SYNC_EVENT ); /* never called for mutex / semaphore */
    assert( signal == 0 || signal == 1 ); /* never called from signal_object */

    if (signal) signal_inproc_sync( sync );
    else reset_inproc_sync( sync );
    return 1;
}

static void inproc_sync_destroy( struct object *obj )
{
    struct inproc_sync *sync = (struct inproc_sync *)obj;
    assert( obj->ops == &inproc_sync_ops );
    list_remove( &sync->entry );
    if (sync->fd != -1 && sync->type == INPROC_SYNC_MUTEX && sync->may_be_owned)
    {
        struct ntsync_mutex_args args;
        if (!ioctl( sync->fd, NTSYNC_IOC_MUTEX_READ, &args ) && args.count)
        {
            struct orphaned_inproc_mutex *orph = mem_alloc( sizeof(*orph) );
            if (orph)
            {
                if (!is_inproc_mutex_owner_alive( args.owner ))
                    ioctl( sync->fd, NTSYNC_IOC_MUTEX_KILL, &args.owner );
                orph->fd = sync->fd;
                orph->owner_pid = sync->owner_pid;
                orph->gc_timeout = add_timeout_user( -TICKS_PER_SEC / 4, orphan_mutex_gc_timeout, orph );
                list_add_tail( &orphaned_inproc_mutexes, &orph->entry );
                return;
            }
        }
    }
    if (sync->fd != -1) close( sync->fd );
}

void abandon_inproc_mutexes( thread_id_t tid )
{
    struct inproc_sync *mutex;
    struct orphaned_inproc_mutex *orph, *next;
    unsigned int saved_err = get_error();
    struct thread *thread = get_thread_from_id( tid );
    process_id_t pid = (thread && thread->process) ? thread->process->id : 0;

    if (thread) release_object( thread );
    else set_error( saved_err );

    if (process_inproc_mutexes_inited)
    {
        if (pid)
        {
            struct list *bucket = &process_inproc_mutexes[inproc_mutex_hash( pid )];
            LIST_FOR_EACH_ENTRY( mutex, bucket, struct inproc_sync, entry )
                if (mutex->owner_pid == pid && mutex->may_be_owned)
                    ioctl( mutex->fd, NTSYNC_IOC_MUTEX_KILL, &tid );
        }
        else
        {
            unsigned int i;
            for (i = 0; i < INPROC_MUTEX_HASH_SIZE; i++)
                LIST_FOR_EACH_ENTRY( mutex, &process_inproc_mutexes[i], struct inproc_sync, entry )
                    if (mutex->may_be_owned)
                        ioctl( mutex->fd, NTSYNC_IOC_MUTEX_KILL, &tid );
        }
    }

    LIST_FOR_EACH_ENTRY( mutex, &shared_inproc_mutexes, struct inproc_sync, entry )
        if (mutex->may_be_owned)
            ioctl( mutex->fd, NTSYNC_IOC_MUTEX_KILL, &tid );

    LIST_FOR_EACH_ENTRY_SAFE( orph, next, &orphaned_inproc_mutexes, struct orphaned_inproc_mutex, entry )
    {
        if (pid && orph->owner_pid && orph->owner_pid != pid) continue;
        if (!ioctl( orph->fd, NTSYNC_IOC_MUTEX_KILL, &tid ) && !orph->gc_timeout)
            orph->gc_timeout = add_timeout_user( -TICKS_PER_SEC / 4, orphan_mutex_gc_timeout, orph );
    }
}

int inproc_sync_try_acquire( struct object *obj )
{
    struct ntsync_wait_args args = { 0 };
    struct inproc_sync *sync;
    int fd;

    if (obj->ops != &inproc_sync_ops) return -1;
    sync = (struct inproc_sync *)obj;
    fd = sync->fd;
    args.objs = (uintptr_t)&fd;
    args.count = 1;
    args.timeout = 0;
    args.owner = 1;
    args.index = ~0u;
    return ioctl( get_inproc_device_fd(), NTSYNC_IOC_WAIT_ANY, &args ) == 0 ? 1 : 0;
}

int inproc_sync_is_client_signaled( struct object *obj )
{
    struct inproc_sync *sync;

    if (obj->ops != &inproc_sync_ops) return 0;
    sync = (struct inproc_sync *)obj;
    return sync->type == INPROC_SYNC_EVENT || sync->type == INPROC_SYNC_SEMAPHORE;
}

int inproc_sync_is_manual_event( struct object *obj )
{
    struct ntsync_event_args args;
    struct inproc_sync *sync;

    if (obj->ops != &inproc_sync_ops) return -1;
    sync = (struct inproc_sync *)obj;
    if (sync->type != INPROC_SYNC_EVENT && sync->type != INPROC_SYNC_INTERNAL) return 0;
    if (ioctl( sync->fd, NTSYNC_IOC_EVENT_READ, &args ) == -1) return 0;
    return !!args.manual;
}

int inproc_sync_is_signaled_peek( struct object *obj )
{
    struct ntsync_event_args args;
    struct inproc_sync *sync;

    if (obj->ops != &inproc_sync_ops) return -1;
    sync = (struct inproc_sync *)obj;
    if (sync->type != INPROC_SYNC_EVENT && sync->type != INPROC_SYNC_INTERNAL) return -1;
    if (ioctl( sync->fd, NTSYNC_IOC_EVENT_READ, &args ) == -1) return -1;
    return !!args.signaled;
}

static int get_obj_inproc_sync( struct object *obj, int *type )
{
    struct object *sync;
    int fd = -1;

    if (!(sync = get_obj_sync( obj ))) return -1;
    if (sync->ops == &inproc_sync_ops)
    {
        struct inproc_sync *inproc = (struct inproc_sync *)sync;
        *type = inproc->type;
        fd = inproc->fd;
        if (inproc->type == INPROC_SYNC_MUTEX)
        {
            inproc->may_be_owned = 1;
            if (inproc->owner_pid &&
                (!current || !current->process || current->process->id != inproc->owner_pid))
            {
                list_remove( &inproc->entry );
                inproc->owner_pid = 0;
                list_add_tail( &shared_inproc_mutexes, &inproc->entry );
            }
        }
    }

    release_object( sync );
    return fd;
}

#else /* NTSYNC_IOC_EVENT_READ */

int get_inproc_device_fd(void)
{
    return -1;
}

int get_inproc_sync_fd( struct inproc_sync *sync )
{
    return -1;
}

struct inproc_sync *create_inproc_internal_sync( int manual, int signaled )
{
    return NULL;
}

struct inproc_sync *create_inproc_event_sync( int manual, int signaled )
{
    return NULL;
}

struct inproc_sync *create_inproc_mutex_sync( thread_id_t owner, unsigned int count )
{
    return NULL;
}

struct inproc_sync *create_inproc_semaphore_sync( unsigned int initial, unsigned int max )
{
    return NULL;
}

void signal_inproc_sync( struct inproc_sync *sync )
{
}

void reset_inproc_sync( struct inproc_sync *sync )
{
}

void abandon_inproc_mutexes( thread_id_t tid )
{
}

int inproc_sync_try_acquire( struct object *obj )
{
    return -1;
}

int inproc_sync_is_client_signaled( struct object *obj )
{
    return 0;
}

int inproc_sync_is_manual_event( struct object *obj )
{
    return -1;
}

int inproc_sync_is_signaled_peek( struct object *obj )
{
    return -1;
}

static int get_obj_inproc_sync( struct object *obj, int *type )
{
    return -1;
}

#endif /* NTSYNC_IOC_EVENT_READ */

DECL_HANDLER(get_inproc_sync_fd)
{
    struct object *obj;
    int fd;

    if (!(obj = get_handle_obj( current->process, req->handle, 0, NULL ))) return;

    reply->access = get_handle_access( current->process, req->handle );

    if ((fd = get_obj_inproc_sync( obj, &reply->type )) < 0) set_error( STATUS_NOT_IMPLEMENTED );
    else send_client_fd( current->process, fd, req->handle );

    release_object( obj );
}
