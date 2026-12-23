/*
 * Server-side file descriptor management
 *
 * Copyright (C) 2000, 2003 Alexandre Julliard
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
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <poll.h>
#ifdef HAVE_LINUX_MAJOR_H
#include <linux/major.h>
#endif
#ifdef HAVE_SYS_STATVFS_H
#include <sys/statvfs.h>
#endif
#ifdef HAVE_SYS_VFS_H
/* Work around a conflict with Solaris' system list defined in sys/list.h. */
#define list SYSLIST
#define list_next SYSLIST_NEXT
#define list_prev SYSLIST_PREV
#define list_head SYSLIST_HEAD
#define list_tail SYSLIST_TAIL
#define list_move_tail SYSLIST_MOVE_TAIL
#define list_remove SYSLIST_REMOVE
#include <sys/vfs.h>
#undef list
#undef list_next
#undef list_prev
#undef list_head
#undef list_tail
#undef list_move_tail
#undef list_remove
#endif
#ifdef HAVE_SYS_PARAM_H
#include <sys/param.h>
#endif
#ifdef HAVE_SYS_MOUNT_H
#include <sys/mount.h>
#endif
#ifdef HAVE_SYS_STATFS_H
#include <sys/statfs.h>
#endif
#ifdef HAVE_SYS_SYSCTL_H
#include <sys/sysctl.h>
#endif
#ifdef HAVE_SYS_EVENT_H
#include <sys/event.h>
#undef LIST_INIT
#undef LIST_ENTRY
#endif
#include <sys/stat.h>
#include <sys/time.h>
#ifdef MAJOR_IN_MKDEV
#include <sys/mkdev.h>
#elif defined(MAJOR_IN_SYSMACROS)
#include <sys/sysmacros.h>
#endif
#include <sys/types.h>
#include <unistd.h>
#ifdef HAVE_SYS_SYSCALL_H
#include <sys/syscall.h>
#endif
#ifdef HAVE_SYS_XATTR_H
#include <sys/xattr.h>
#endif
#ifdef HAVE_SYS_EXTATTR_H
#undef XATTR_ADDITIONAL_OPTIONS
#include <sys/extattr.h>
#endif

#include "ntstatus.h"
#include "object.h"
#include "file.h"
#include "handle.h"
#include "process.h"
#include "request.h"

#include "winternl.h"
#include "winioctl.h"
#include "ddk/ntifs.h"
#include "ddk/wdm.h"
#include "wine/ntfs_compat.h"

#if defined(HAVE_SYS_EPOLL_H) && defined(HAVE_EPOLL_CREATE)
# include <sys/epoll.h>
# define USE_EPOLL
#endif /* HAVE_SYS_EPOLL_H && HAVE_EPOLL_CREATE */

#if defined(HAVE_PORT_H) && defined(HAVE_PORT_CREATE)
# include <port.h>
# define USE_EVENT_PORTS
#endif /* HAVE_PORT_H && HAVE_PORT_CREATE */

/* Because of the stupid Posix locking semantics, we need to keep
 * track of all file descriptors referencing a given file, and not
 * close a single one until all the locks are gone (sigh).
 */

/* file descriptor object */

/* closed_fd is used to keep track of the unix fd belonging to a closed fd object */
struct closed_fd
{
    struct list     entry;      /* entry in inode closed list */
    int             unix_fd;    /* the unix file descriptor */
    unsigned int    disp_flags; /* the disposition flags */
    char           *unix_name;  /* name to unlink on close, points to parent fd unix_name */
};

struct fd
{
    struct object        obj;         /* object header */
    const struct fd_ops *fd_ops;      /* file descriptor operations */
    struct object       *sync;        /* sync object for wait/signal */
    struct inode        *inode;       /* inode that this fd belongs to */
    struct list          inode_entry; /* entry in inode fd list */
    struct closed_fd    *closed;      /* structure to store the unix fd at destroy time */
    struct object       *user;        /* object using this file descriptor */
    struct list          locks;       /* list of locks on this fd */
    client_ptr_t         map_addr;    /* default mapping address for PE files */
    mem_size_t           map_size;    /* mapping size for PE files */
    unsigned int         access;      /* file access (FILE_READ_DATA etc.) */
    unsigned int         options;     /* file options (FILE_DELETE_ON_CLOSE, FILE_SYNCHRONOUS...) */
    unsigned int         sharing;     /* file sharing mode */
    char                *unix_name;   /* unix file name */
    WCHAR               *nt_name;     /* NT file name */
    data_size_t          nt_namelen;  /* length of NT file name */
    int                  unix_fd;     /* unix file descriptor */
    unsigned int         no_fd_status;/* status to return when unix_fd is -1 */
    unsigned int         cacheable :1;/* can the fd be cached on the client side? */
    unsigned int         fs_locks :1; /* can we use filesystem locks for this fd? */
    unsigned int         signaled :1; /* signaled state for lazy fd->sync creation */
    int                  poll_index;  /* index of fd in poll array */
    struct async_queue   read_q;      /* async readers of this fd */
    struct async_queue   write_q;     /* async writers of this fd */
    struct async_queue   wait_q;      /* other async waiters of this fd */
    struct completion   *completion;  /* completion object attached to this fd */
    apc_param_t          comp_key;    /* completion key to set in completion events */
    unsigned int         comp_flags;  /* completion flags */
};

static void fd_dump( struct object *obj, int verbose );
static struct object *fd_get_sync( struct object *obj );
static void fd_destroy( struct object *obj );

static const struct object_ops fd_ops =
{
    .size     = sizeof(struct fd),
    .type     = &no_type,
    .dump     = fd_dump,
    .get_sync = fd_get_sync,
    .destroy  = fd_destroy,
};

/* device object */

#define DEVICE_HASH_SIZE 7
#define INODE_HASH_SIZE 1024

static inline unsigned int inode_hash( ino_t ino )
{
    return ((unsigned int)ino * 2654435761u) % INODE_HASH_SIZE;
}

static unsigned int active_file_locks;
static unsigned int active_delete_pending;

struct device
{
    struct object       obj;        /* object header */
    struct list         entry;      /* entry in device hash list */
    dev_t               dev;        /* device number */
    int                 removable;  /* removable device? (or -1 if unknown) */
    unsigned int        fs_flags;   /* cached filesystem compatibility flags */
    struct list         inode_hash[INODE_HASH_SIZE];  /* inodes hash table */
};

static void device_dump( struct object *obj, int verbose );
static void device_destroy( struct object *obj );

static const struct object_ops device_ops =
{
    .size    = sizeof(struct device),
    .type    = &no_type,
    .dump    = device_dump,
    .destroy = device_destroy,
};

/* inode object */

struct inode
{
    struct object       obj;        /* object header */
    struct list         entry;      /* inode hash list entry */
    struct device      *device;     /* device containing this inode */
    ino_t               ino;        /* inode number */
    int                 delete_pending; /* inode marked for deletion */
    struct list         open;       /* list of open file descriptors */
    struct list         locks;      /* list of file locks */
    struct list         closed;     /* list of file descriptors to close at destroy time */
};

static void set_inode_delete_pending( struct inode *inode, int pending )
{
    pending = !!pending;
    if (inode->delete_pending == pending) return;
    inode->delete_pending = pending;
    if (pending) active_delete_pending++;
    else active_delete_pending--;
    if (shared_session)
        __atomic_store_n( &shared_session->active_delete_pending, active_delete_pending, __ATOMIC_RELEASE );
}

static void inode_dump( struct object *obj, int verbose );
static void inode_destroy( struct object *obj );

static const struct object_ops inode_ops =
{
    .size    = sizeof(struct inode),
    .type    = &no_type,
    .dump    = inode_dump,
    .destroy = inode_destroy,
};

/* file lock object */

struct file_lock
{
    struct object       obj;         /* object header */
    struct object      *sync;        /* sync object for wait/signal */
    struct fd          *fd;          /* fd owning this lock */
    struct list         fd_entry;    /* entry in list of locks on a given fd */
    struct list         inode_entry; /* entry in inode list of locks */
    int                 shared;      /* shared lock? */
    unsigned int        signaled :1; /* signaled state for lazy lock->sync creation */
    unsigned int        key;         /* lock key */
    file_pos_t          start;       /* locked region is interval [start;end) */
    file_pos_t          end;
    struct process     *process;     /* process owning this lock */
    struct list         proc_entry;  /* entry in list of locks owned by the process */
};

static void file_lock_dump( struct object *obj, int verbose );
static struct object *file_lock_get_sync( struct object *obj );
static void file_lock_destroy( struct object *obj );

static const struct object_ops file_lock_ops =
{
    .size     = sizeof(struct file_lock),
    .type     = &no_type,
    .dump     = file_lock_dump,
    .get_sync = file_lock_get_sync,
    .destroy  = file_lock_destroy,
};


#define OFF_T_MAX       (~((file_pos_t)1 << (8*sizeof(off_t)-1)))
#define FILE_POS_T_MAX  (~(file_pos_t)0)

static file_pos_t max_unix_offset = OFF_T_MAX;

#define DUMP_LONG_LONG(val) do { \
    if (sizeof(val) > sizeof(unsigned long) && (val) > ~0UL) \
        fprintf( stderr, "%lx%08lx", (unsigned long)((unsigned long long)(val) >> 32), (unsigned long)(val) ); \
    else \
        fprintf( stderr, "%lx", (unsigned long)(val) ); \
  } while (0)



/****************************************************************/
/* timeouts support */

struct timeout_user
{
    struct list           entry;      /* entry in expired_list or freelist */
    abstime_t             when;       /* timeout expiry */
    uint64_t              seq;        /* insertion order tie-breaker */
    timeout_callback      callback;   /* callback function */
    void                 *private;    /* callback private data */
    int                   heap_idx;   /* index in timeout heap, or -1 if popped */
};

struct timeout_heap
{
    struct timeout_user **items;
    unsigned int          count;
    unsigned int          capacity;
    int                   is_abs;     /* 1 for abs_timeout_heap, 0 for rel_timeout_heap */
};

static struct timeout_heap abs_timeout_heap = { NULL, 0, 0, 1 };
static struct timeout_heap rel_timeout_heap = { NULL, 0, 0, 0 };
static struct list timeout_user_freelist = LIST_INIT(timeout_user_freelist);
static unsigned int timeout_user_freelist_count;
static uint64_t timeout_user_seq;
#define TIMEOUT_USER_FREELIST_MAX 256

static inline int timeout_before( const struct timeout_heap *heap,
                                  const struct timeout_user *a, const struct timeout_user *b )
{
    if (a->when != b->when)
        return heap->is_abs ? (a->when < b->when) : (a->when > b->when);
    return a->seq < b->seq;
}

static void timeout_heap_sift_up( struct timeout_heap *heap, unsigned int idx )
{
    struct timeout_user *item = heap->items[idx];

    while (idx > 0)
    {
        unsigned int parent = (idx - 1) >> 1;
        if (!timeout_before( heap, item, heap->items[parent] )) break;
        heap->items[idx] = heap->items[parent];
        heap->items[idx]->heap_idx = idx;
        idx = parent;
    }
    heap->items[idx] = item;
    item->heap_idx = idx;
}

static void timeout_heap_sift_down( struct timeout_heap *heap, unsigned int idx )
{
    struct timeout_user *item = heap->items[idx];
    unsigned int count = heap->count;

    for (;;)
    {
        unsigned int left = (idx << 1) + 1;
        unsigned int right = left + 1;
        unsigned int best = idx;

        if (left < count && timeout_before( heap, heap->items[left], item )) best = left;
        if (right < count && timeout_before( heap, heap->items[right],
                                             best == idx ? item : heap->items[best] ))
            best = right;
        if (best == idx) break;
        heap->items[idx] = heap->items[best];
        heap->items[idx]->heap_idx = idx;
        idx = best;
    }
    heap->items[idx] = item;
    item->heap_idx = idx;
}

static int timeout_heap_push( struct timeout_heap *heap, struct timeout_user *user )
{
    if (heap->count == heap->capacity)
    {
        unsigned int new_cap = heap->capacity ? heap->capacity * 2 : 64;
        struct timeout_user **new_items = realloc( heap->items, new_cap * sizeof(*new_items) );
        if (!new_items)
        {
            set_error( STATUS_NO_MEMORY );
            return 0;
        }
        heap->items = new_items;
        heap->capacity = new_cap;
    }
    heap->items[heap->count] = user;
    user->heap_idx = heap->count;
    timeout_heap_sift_up( heap, heap->count++ );
    return 1;
}

static void timeout_heap_remove( struct timeout_heap *heap, unsigned int idx )
{
    struct timeout_user *removed = heap->items[idx];
    struct timeout_user *last;

    assert( idx < heap->count );
    removed->heap_idx = -1;
    last = heap->items[--heap->count];
    if (idx < heap->count)
    {
        heap->items[idx] = last;
        last->heap_idx = idx;
        if (idx > 0 && timeout_before( heap, last, heap->items[(idx - 1) >> 1] ))
            timeout_heap_sift_up( heap, idx );
        else
            timeout_heap_sift_down( heap, idx );
    }
}

static inline struct timeout_user *timeout_heap_peek( const struct timeout_heap *heap )
{
    return heap->count ? heap->items[0] : NULL;
}

static struct timeout_user *alloc_timeout_user(void)
{
    struct list *ptr = list_head( &timeout_user_freelist );

    if (ptr)
    {
        list_remove( ptr );
        timeout_user_freelist_count--;
        return LIST_ENTRY( ptr, struct timeout_user, entry );
    }
    return mem_alloc( sizeof(struct timeout_user) );
}

static void free_timeout_user( struct timeout_user *user )
{
    if (timeout_user_freelist_count < TIMEOUT_USER_FREELIST_MAX)
    {
        list_add_head( &timeout_user_freelist, &user->entry );
        timeout_user_freelist_count++;
        return;
    }
    free( user );
}

timeout_t current_time;
timeout_t monotonic_time;

struct _KUSER_SHARED_DATA *user_shared_data = NULL;
static const timeout_t user_shared_data_timeout = 16 * 10000;

static void atomic_store_ulong(volatile ULONG *ptr, ULONG value)
{
    /* on x86 there should be total store order guarantees, so volatile is
     * enough to ensure the stores aren't reordered by the compiler, and then
     * they will always be seen in-order from other CPUs. On other archs, we
     * need atomic intrinsics to guarantee that. */
#if defined(__i386__) || defined(__x86_64__)
    *ptr = value;
#else
    __atomic_store_n(ptr, value, __ATOMIC_SEQ_CST);
#endif
}

static void atomic_store_long(volatile LONG *ptr, LONG value)
{
#if defined(__i386__) || defined(__x86_64__)
    *ptr = value;
#else
    __atomic_store_n(ptr, value, __ATOMIC_SEQ_CST);
#endif
}

static void set_user_shared_data_time(void)
{
    timeout_t tick_count = monotonic_time / 10000;
    static timeout_t last_timezone_update, last_timezone_bias = 65535, adjusted_timezone_bias;
    static int current_year = -1;
    timeout_t timezone_bias;
    struct tm *tm, tm1, tm2;
    time_t now;

    if (monotonic_time - last_timezone_update > TICKS_PER_SEC)
    {
        now = time( NULL );
        tm = gmtime( &now );
        timezone_bias = mktime( tm ) - now;
        tm = localtime( &now );
        if (current_year != tm->tm_year || last_timezone_bias != timezone_bias)
        {
            current_year = tm->tm_year;
            last_timezone_bias = adjusted_timezone_bias = timezone_bias;
            if (tm->tm_isdst)
            {
                tm1 = tm2 = *tm;
                tm1.tm_isdst = 0;
                tm2.tm_isdst = 1;
                adjusted_timezone_bias += mktime(&tm1) < mktime(&tm2) ? 3600 : -3600;
            }
        }
        timezone_bias = adjusted_timezone_bias;
        timezone_bias *= TICKS_PER_SEC;

        atomic_store_long(&user_shared_data->TimeZoneBias.High2Time, timezone_bias >> 32);
        atomic_store_ulong(&user_shared_data->TimeZoneBias.LowPart, timezone_bias);
        atomic_store_long(&user_shared_data->TimeZoneBias.High1Time, timezone_bias >> 32);

        last_timezone_update = monotonic_time;
    }

    atomic_store_long(&user_shared_data->SystemTime.High2Time, current_time >> 32);
    atomic_store_ulong(&user_shared_data->SystemTime.LowPart, current_time);
    atomic_store_long(&user_shared_data->SystemTime.High1Time, current_time >> 32);

    atomic_store_long(&user_shared_data->InterruptTime.High2Time, monotonic_time >> 32);
    atomic_store_ulong(&user_shared_data->InterruptTime.LowPart, monotonic_time);
    atomic_store_long(&user_shared_data->InterruptTime.High1Time, monotonic_time >> 32);

    atomic_store_long(&user_shared_data->TickCount.High2Time, tick_count >> 32);
    atomic_store_ulong(&user_shared_data->TickCount.LowPart, tick_count);
    atomic_store_long(&user_shared_data->TickCount.High1Time, tick_count >> 32);
    atomic_store_ulong(&user_shared_data->TickCountLowDeprecated, tick_count);
}

void set_current_time(void)
{
    static const timeout_t ticks_1601_to_1970 = (timeout_t)86400 * (369 * 365 + 89) * TICKS_PER_SEC;
    struct timeval now;
    gettimeofday( &now, NULL );
    current_time = (timeout_t)now.tv_sec * TICKS_PER_SEC + now.tv_usec * 10 + ticks_1601_to_1970;
    monotonic_time = monotonic_counter();
    if (user_shared_data) set_user_shared_data_time();
}

/* add a timeout user */
struct timeout_user *add_timeout_user( timeout_t when, timeout_callback func, void *private )
{
    struct timeout_user *user;
    struct timeout_heap *heap;

    if (!(user = alloc_timeout_user())) return NULL;
    user->when     = timeout_to_abstime( when );
    user->seq      = ++timeout_user_seq;
    user->callback = func;
    user->private  = private;
    user->heap_idx = -1;

    heap = (user->when > 0) ? &abs_timeout_heap : &rel_timeout_heap;
    if (!timeout_heap_push( heap, user ))
    {
        free_timeout_user( user );
        return NULL;
    }
    return user;
}

/* remove a timeout user */
void remove_timeout_user( struct timeout_user *user )
{
    if (user->heap_idx >= 0)
    {
        struct timeout_heap *heap = (user->when > 0) ? &abs_timeout_heap : &rel_timeout_heap;
        timeout_heap_remove( heap, user->heap_idx );
    }
    else
    {
        list_remove( &user->entry );
    }
    free_timeout_user( user );
}

/* return a text description of a timeout for debugging purposes */
const char *get_timeout_str( timeout_t timeout )
{
    static char buffer[64];
    long secs, nsecs;

    if (!timeout) return "0";
    if (timeout == TIMEOUT_INFINITE) return "infinite";

    if (timeout < 0)  /* relative */
    {
        secs = -timeout / TICKS_PER_SEC;
        nsecs = -timeout % TICKS_PER_SEC;
        snprintf( buffer, sizeof(buffer), "+%ld.%07ld", secs, nsecs );
    }
    else  /* absolute */
    {
        secs = (timeout - current_time) / TICKS_PER_SEC;
        nsecs = (timeout - current_time) % TICKS_PER_SEC;
        if (nsecs < 0)
        {
            nsecs += TICKS_PER_SEC;
            secs--;
        }
        if (secs >= 0)
            snprintf( buffer, sizeof(buffer), "%x%08x (+%ld.%07ld)",
                      (unsigned int)(timeout >> 32), (unsigned int)timeout, secs, nsecs );
        else
            snprintf( buffer, sizeof(buffer), "%x%08x (-%ld.%07ld)",
                      (unsigned int)(timeout >> 32), (unsigned int)timeout,
                      -(secs + 1), TICKS_PER_SEC - nsecs );
    }
    return buffer;
}


/****************************************************************/
/* poll support */

static struct fd **poll_users;              /* users array */
static struct pollfd *pollfd;               /* poll fd array */
static int nb_users;                        /* count of array entries actually in use */
static int active_users;                    /* current number of active users */
static int allocated_users;                 /* count of allocated entries in the array */
static struct fd **freelist;                /* list of free entries in the array */

static int get_next_timeout( struct timespec *ts );

static inline void fd_poll_event( struct fd *fd, int event )
{
    if (fd->fd_ops->poll_event) fd->fd_ops->poll_event( fd, event );
    else default_poll_event( fd, event );
}

#ifdef USE_EPOLL

static int epoll_fd = -1;

static inline void init_epoll(void)
{
    epoll_fd = epoll_create( 128 );
}

/* set the events that epoll waits for on this fd; helper for set_fd_events */
static inline void set_fd_epoll_events( struct fd *fd, int user, int events )
{
    struct epoll_event ev;
    int ctl;

    if (epoll_fd == -1) return;

    if (events == -1)  /* stop waiting on this fd completely */
    {
        if (pollfd[user].fd == -1) return;  /* already removed */
        ctl = EPOLL_CTL_DEL;
    }
    else if (pollfd[user].fd == -1)
    {
        ctl = EPOLL_CTL_ADD;
    }
    else
    {
        if (pollfd[user].events == events) return;  /* nothing to do */
        ctl = EPOLL_CTL_MOD;
    }

    ev.events = events;
    memset(&ev.data, 0, sizeof(ev.data));
    ev.data.u32 = user;

    if (epoll_ctl( epoll_fd, ctl, fd->unix_fd, &ev ) == -1)
    {
        if (errno == ENOMEM)  /* not enough memory, give up on epoll */
        {
            close( epoll_fd );
            epoll_fd = -1;
        }
        else perror( "epoll_ctl" );  /* should not happen */
    }
}

static inline void remove_epoll_user( struct fd *fd, int user )
{
    if (epoll_fd == -1) return;

    if (pollfd[user].fd != -1)
    {
        struct epoll_event dummy;
        epoll_ctl( epoll_fd, EPOLL_CTL_DEL, fd->unix_fd, &dummy );
    }
}

static inline void main_loop_epoll(void)
{
    int i, ret, timeout;
    struct timespec ts;
    struct epoll_event events[128];
#ifdef HAVE_EPOLL_PWAIT2
    static int failed_epoll_pwait2 = 0;
#endif

    assert( POLLIN == EPOLLIN );
    assert( POLLOUT == EPOLLOUT );
    assert( POLLERR == EPOLLERR );
    assert( POLLHUP == EPOLLHUP );

    if (epoll_fd == -1) return;

    while (active_users)
    {
        timeout = get_next_timeout( &ts );

        if (!active_users) break;  /* last user removed by a timeout */
        if (epoll_fd == -1) break;  /* an error occurred with epoll */

#ifdef HAVE_EPOLL_PWAIT2
        if (!failed_epoll_pwait2)
        {
            ret = epoll_pwait2( epoll_fd, events, ARRAY_SIZE( events ), timeout == -1 ? NULL : &ts, NULL );
            if (ret == -1 && errno == ENOSYS)
                failed_epoll_pwait2 = 1;
        }
        if (failed_epoll_pwait2)
#endif
            ret = epoll_wait( epoll_fd, events, ARRAY_SIZE( events ), timeout );

        set_current_time();

        /* put the events into the pollfd array first, like poll does */
        for (i = 0; i < ret; i++)
        {
            int user = events[i].data.u32;
            pollfd[user].revents = events[i].events;
        }

        /* read events from the pollfd array, as set_fd_events may modify them */
        for (i = 0; i < ret; i++)
        {
            int user = events[i].data.u32;
            if (pollfd[user].revents) fd_poll_event( poll_users[user], pollfd[user].revents );
        }
    }
}

#elif defined(HAVE_KQUEUE)

static int kqueue_fd = -1;

static inline void init_epoll(void)
{
    kqueue_fd = kqueue();
}

static inline void set_fd_epoll_events( struct fd *fd, int user, int events )
{
    struct kevent ev[2];

    if (kqueue_fd == -1) return;

    EV_SET( &ev[0], fd->unix_fd, EVFILT_READ, 0, NOTE_LOWAT, 1, (void *)(long)user );
    EV_SET( &ev[1], fd->unix_fd, EVFILT_WRITE, 0, NOTE_LOWAT, 1, (void *)(long)user );

    if (events == -1)  /* stop waiting on this fd completely */
    {
        if (pollfd[user].fd == -1) return;  /* already removed */
        ev[0].flags |= EV_DELETE;
        ev[1].flags |= EV_DELETE;
    }
    else if (pollfd[user].fd == -1)
    {
        ev[0].flags |= EV_ADD | ((events & POLLIN) ? EV_ENABLE : EV_DISABLE);
        ev[1].flags |= EV_ADD | ((events & POLLOUT) ? EV_ENABLE : EV_DISABLE);
    }
    else
    {
        if (pollfd[user].events == events) return;  /* nothing to do */
        ev[0].flags |= (events & POLLIN) ? EV_ENABLE : EV_DISABLE;
        ev[1].flags |= (events & POLLOUT) ? EV_ENABLE : EV_DISABLE;
    }

    if (kevent( kqueue_fd, ev, 2, NULL, 0, NULL ) == -1)
    {
        if (errno == ENOMEM)  /* not enough memory, give up on kqueue */
        {
            close( kqueue_fd );
            kqueue_fd = -1;
        }
        else perror( "kevent" );  /* should not happen */
    }
}

static inline void remove_epoll_user( struct fd *fd, int user )
{
    if (kqueue_fd == -1) return;

    if (pollfd[user].fd != -1)
    {
        struct kevent ev[2];

        EV_SET( &ev[0], fd->unix_fd, EVFILT_READ, EV_DELETE, 0, 0, 0 );
        EV_SET( &ev[1], fd->unix_fd, EVFILT_WRITE, EV_DELETE, 0, 0, 0 );
        kevent( kqueue_fd, ev, 2, NULL, 0, NULL );
    }
}

static inline void main_loop_epoll(void)
{
    int i, ret, timeout;
    struct timespec ts;
    struct kevent events[128];

    if (kqueue_fd == -1) return;

    while (active_users)
    {
        timeout = get_next_timeout( &ts );

        if (!active_users) break;  /* last user removed by a timeout */
        if (kqueue_fd == -1) break;  /* an error occurred with kqueue */

        ret = kevent( kqueue_fd, NULL, 0, events, ARRAY_SIZE( events ), timeout == -1 ? NULL : &ts );

        set_current_time();

        /* put the events into the pollfd array first, like poll does */
        for (i = 0; i < ret; i++)
        {
            long user = (long)events[i].udata;
            pollfd[user].revents = 0;
        }
        for (i = 0; i < ret; i++)
        {
            long user = (long)events[i].udata;
            if (events[i].filter == EVFILT_READ) pollfd[user].revents |= POLLIN;
            else if (events[i].filter == EVFILT_WRITE) pollfd[user].revents |= POLLOUT;
            if (events[i].flags & EV_EOF) pollfd[user].revents |= POLLHUP;
            if (events[i].flags & EV_ERROR) pollfd[user].revents |= POLLERR;
        }

        /* read events from the pollfd array, as set_fd_events may modify them */
        for (i = 0; i < ret; i++)
        {
            long user = (long)events[i].udata;
            if (pollfd[user].revents) fd_poll_event( poll_users[user], pollfd[user].revents );
            pollfd[user].revents = 0;
        }
    }
}

#elif defined(USE_EVENT_PORTS)

static int port_fd = -1;

static inline void init_epoll(void)
{
    port_fd = port_create();
}

static inline void set_fd_epoll_events( struct fd *fd, int user, int events )
{
    int ret;

    if (port_fd == -1) return;

    if (events == -1)  /* stop waiting on this fd completely */
    {
        if (pollfd[user].fd == -1) return;  /* already removed */
        port_dissociate( port_fd, PORT_SOURCE_FD, fd->unix_fd );
    }
    else if (pollfd[user].fd == -1)
    {
        ret = port_associate( port_fd, PORT_SOURCE_FD, fd->unix_fd, events, (void *)user );
    }
    else
    {
        if (pollfd[user].events == events) return;  /* nothing to do */
        ret = port_associate( port_fd, PORT_SOURCE_FD, fd->unix_fd, events, (void *)user );
    }

    if (ret == -1)
    {
        if (errno == ENOMEM)  /* not enough memory, give up on port_associate */
        {
            close( port_fd );
            port_fd = -1;
        }
        else perror( "port_associate" );  /* should not happen */
    }
}

static inline void remove_epoll_user( struct fd *fd, int user )
{
    if (port_fd == -1) return;

    if (pollfd[user].fd != -1)
    {
        port_dissociate( port_fd, PORT_SOURCE_FD, fd->unix_fd );
    }
}

static inline void main_loop_epoll(void)
{
    int i, nget, ret, timeout;
    struct timespec ts;
    port_event_t events[128];

    if (port_fd == -1) return;

    while (active_users)
    {
        timeout = get_next_timeout( &ts );
        nget = 1;

        if (!active_users) break;  /* last user removed by a timeout */
        if (port_fd == -1) break;  /* an error occurred with event completion */

        ret = port_getn( port_fd, events, ARRAY_SIZE( events ), &nget, timeout == -1 ? NULL : &ts );

	if (ret == -1) break;  /* an error occurred with event completion */

        set_current_time();

        /* put the events into the pollfd array first, like poll does */
        for (i = 0; i < nget; i++)
        {
            long user = (long)events[i].portev_user;
            pollfd[user].revents = events[i].portev_events;
        }

        /* read events from the pollfd array, as set_fd_events may modify them */
        for (i = 0; i < nget; i++)
        {
            long user = (long)events[i].portev_user;
            if (pollfd[user].revents) fd_poll_event( poll_users[user], pollfd[user].revents );
            /* if we are still interested, reassociate the fd */
            if (pollfd[user].fd != -1) {
                port_associate( port_fd, PORT_SOURCE_FD, pollfd[user].fd, pollfd[user].events, (void *)user );
            }
        }
    }
}

#else /* HAVE_KQUEUE */

static inline void init_epoll(void) { }
static inline void set_fd_epoll_events( struct fd *fd, int user, int events ) { }
static inline void remove_epoll_user( struct fd *fd, int user ) { }
static inline void main_loop_epoll(void) { }

#endif /* USE_EPOLL */


/* add a user in the poll array and return its index, or -1 on failure */
static int add_poll_user( struct fd *fd )
{
    int ret;
    if (freelist)
    {
        ret = freelist - poll_users;
        freelist = (struct fd **)poll_users[ret];
    }
    else
    {
        if (nb_users == allocated_users)
        {
            struct fd **newusers;
            struct pollfd *newpoll;
            int new_count = allocated_users ? (allocated_users + allocated_users / 2) : 16;
            if (!(newusers = realloc( poll_users, new_count * sizeof(*poll_users) ))) return -1;
            if (!(newpoll = realloc( pollfd, new_count * sizeof(*pollfd) )))
            {
                if (allocated_users)
                    poll_users = newusers;
                else
                    free( newusers );
                return -1;
            }
            poll_users = newusers;
            pollfd = newpoll;
            if (!allocated_users) init_epoll();
            allocated_users = new_count;
        }
        ret = nb_users++;
    }
    pollfd[ret].fd = -1;
    pollfd[ret].events = 0;
    pollfd[ret].revents = 0;
    poll_users[ret] = fd;
    active_users++;
    return ret;
}

/* remove a user from the poll list */
static void remove_poll_user( struct fd *fd, int user )
{
    assert( user >= 0 );
    assert( poll_users[user] == fd );

    remove_epoll_user( fd, user );
    pollfd[user].fd = -1;
    pollfd[user].events = 0;
    pollfd[user].revents = 0;
    poll_users[user] = (struct fd *)freelist;
    freelist = &poll_users[user];
    active_users--;
}

/* process pending timeouts and return the time until the next timeout in milliseconds,
 * and full nanosecond precision in the timespec parameter if given */
static int get_next_timeout( struct timespec *ts )
{
    timeout_t ret = user_shared_data ? user_shared_data_timeout : -1;

    if (abs_timeout_heap.count || rel_timeout_heap.count)
    {
        struct list expired_list, *ptr;
        struct timeout_user *timeout;

        /* first remove all expired timers from the list */

        list_init( &expired_list );
        while ((timeout = timeout_heap_peek( &abs_timeout_heap )) != NULL)
        {
            if (timeout->when <= current_time)
            {
                timeout_heap_remove( &abs_timeout_heap, 0 );
                list_add_tail( &expired_list, &timeout->entry );
            }
            else break;
        }
        while ((timeout = timeout_heap_peek( &rel_timeout_heap )) != NULL)
        {
            if (-timeout->when <= monotonic_time)
            {
                timeout_heap_remove( &rel_timeout_heap, 0 );
                list_add_tail( &expired_list, &timeout->entry );
            }
            else break;
        }

        /* now call the callback for all the removed timers */

        while ((ptr = list_head( &expired_list )) != NULL)
        {
            timeout = LIST_ENTRY( ptr, struct timeout_user, entry );
            list_remove( &timeout->entry );
            timeout->callback( timeout->private );
            free_timeout_user( timeout );
        }

        if ((timeout = timeout_heap_peek( &abs_timeout_heap )) != NULL)
        {
            timeout_t diff = timeout->when - current_time;
            if (diff < 0) diff = 0;
            if (ret == -1 || diff < ret) ret = diff;
        }

        if ((timeout = timeout_heap_peek( &rel_timeout_heap )) != NULL)
        {
            timeout_t diff = -timeout->when - monotonic_time;
            if (diff < 0) diff = 0;
            if (ret == -1 || diff < ret) ret = diff;
        }
    }

    /* infinite */
    if (ret == -1) return -1;

    if (ts)
    {
        ts->tv_sec = ret / TICKS_PER_SEC;
        ts->tv_nsec = (ret % TICKS_PER_SEC) * 100;
    }

    /* convert to milliseconds, ceil to avoid spinning with 0 timeout */
    ret = (ret + 9999) / 10000;
    if (ret > INT_MAX) ret = INT_MAX;
    return ret;
}

/* server main poll() loop */
void main_loop(void)
{
    int i, ret, timeout;

    set_current_time();
    server_start_time = current_time;

    main_loop_epoll();
    /* fall through to normal poll loop */

    while (active_users)
    {
        timeout = get_next_timeout( NULL );

        if (!active_users) break;  /* last user removed by a timeout */

        ret = poll( pollfd, nb_users, timeout );
        set_current_time();

        if (ret > 0)
        {
            for (i = 0; i < nb_users; i++)
            {
                if (pollfd[i].revents)
                {
                    fd_poll_event( poll_users[i], pollfd[i].revents );
                    if (!--ret) break;
                }
            }
        }
    }
}


/****************************************************************/
/* device functions */

static struct list device_hash[DEVICE_HASH_SIZE];

static int is_device_removable( dev_t dev, int unix_fd )
{
#if defined(linux) && defined(HAVE_FSTATFS)
    struct statfs stfs;

    /* check for floppy disk */
    if (major(dev) == FLOPPY_MAJOR) return 1;

    if (fstatfs( unix_fd, &stfs ) == -1) return 0;
    return (stfs.f_type == 0x9660 ||    /* iso9660 */
            stfs.f_type == 0x9fa1 ||    /* supermount */
            stfs.f_type == 0x15013346); /* udf */
#elif defined(__FreeBSD__) || defined(__FreeBSD_kernel__) || defined(__DragonFly__) || defined(__APPLE__)
    struct statfs stfs;

    if (fstatfs( unix_fd, &stfs ) == -1) return 0;
    return (!strcmp("cd9660", stfs.f_fstypename) || !strcmp("udf", stfs.f_fstypename));
#elif defined(__NetBSD__)
    struct statvfs stfs;

    if (fstatvfs( unix_fd, &stfs ) == -1) return 0;
    return (!strcmp("cd9660", stfs.f_fstypename) || !strcmp("udf", stfs.f_fstypename));
#elif defined(sun)
# include <sys/dkio.h>
# include <sys/vtoc.h>
    struct dk_cinfo dkinf;
    if (ioctl( unix_fd, DKIOCINFO, &dkinf ) == -1) return 0;
    return (dkinf.dki_ctype == DKC_CDROM ||
            dkinf.dki_ctype == DKC_NCRFLOPPY ||
            dkinf.dki_ctype == DKC_SMSFLOPPY ||
            dkinf.dki_ctype == DKC_INTEL82072 ||
            dkinf.dki_ctype == DKC_INTEL82077);
#else
    return 0;
#endif
}

/* retrieve the device object for a given fd, creating it if needed */
static struct device *get_device( dev_t dev, int unix_fd )
{
    struct device *device;
    unsigned int i, hash = dev % DEVICE_HASH_SIZE;

    if (device_hash[hash].next)
    {
        LIST_FOR_EACH_ENTRY( device, &device_hash[hash], struct device, entry )
            if (device->dev == dev) return (struct device *)grab_object( device );
    }
    else list_init( &device_hash[hash] );

    /* not found, create it */

    if (unix_fd == -1) return NULL;
    if ((device = alloc_object( &device_ops )))
    {
        device->dev = dev;
        device->removable = is_device_removable( dev, unix_fd );
        device->fs_flags = wine_get_fs_flags_fd( unix_fd );
        for (i = 0; i < INODE_HASH_SIZE; i++) list_init( &device->inode_hash[i] );
        list_add_head( &device_hash[hash], &device->entry );
    }
    return device;
}

static void device_dump( struct object *obj, int verbose )
{
    struct device *device = (struct device *)obj;
    fprintf( stderr, "Device dev=" );
    DUMP_LONG_LONG( device->dev );
    fprintf( stderr, "\n" );
}

static void device_destroy( struct object *obj )
{
    struct device *device = (struct device *)obj;
    unsigned int i;

    for (i = 0; i < INODE_HASH_SIZE; i++)
        assert( list_empty(&device->inode_hash[i]) );

    list_remove( &device->entry );  /* remove it from the hash table */
}

/****************************************************************/
/* inode functions */

static void unlink_closed_fd( struct inode *inode, struct closed_fd *fd )
{
    /* make sure it is still the same file */
    struct stat st;
    if (!stat( fd->unix_name, &st ) && st.st_dev == inode->device->dev && st.st_ino == inode->ino)
    {
        if (S_ISDIR(st.st_mode)) rmdir( fd->unix_name );
        else unlink( fd->unix_name );
    }
}

/* close all pending file descriptors in the closed list */
static void inode_close_pending( struct inode *inode, int keep_unlinks )
{
    struct list *ptr = list_head( &inode->closed );

    while (ptr)
    {
        struct closed_fd *fd = LIST_ENTRY( ptr, struct closed_fd, entry );
        struct list *next = list_next( &inode->closed, ptr );

        if (fd->unix_fd != -1)
        {
            close( fd->unix_fd );
            fd->unix_fd = -1;
        }

        /* get rid of it unless there's an unlink pending on that file */
        if (!keep_unlinks || !(fd->disp_flags & FILE_DISPOSITION_DELETE))
        {
            list_remove( ptr );
            free( fd->unix_name );
            free( fd );
        }
        ptr = next;
    }
}

static void inode_dump( struct object *obj, int verbose )
{
    struct inode *inode = (struct inode *)obj;
    fprintf( stderr, "Inode device=%p ino=", inode->device );
    DUMP_LONG_LONG( inode->ino );
    fprintf( stderr, "\n" );
}

static void inode_destroy( struct object *obj )
{
    struct inode *inode = (struct inode *)obj;
    struct list *ptr;

    assert( list_empty(&inode->open) );
    assert( list_empty(&inode->locks) );

    set_inode_delete_pending( inode, 0 );
    list_remove( &inode->entry );

    while ((ptr = list_head( &inode->closed )))
    {
        struct closed_fd *fd = LIST_ENTRY( ptr, struct closed_fd, entry );
        list_remove( ptr );
        if (fd->unix_fd != -1) close( fd->unix_fd );
        if (fd->disp_flags & FILE_DISPOSITION_DELETE)
            unlink_closed_fd( inode, fd );
        free( fd->unix_name );
        free( fd );
    }
    release_object( inode->device );
}

/* find an existing inode object without creating one */
static struct inode *find_inode( dev_t dev, ino_t ino )
{
    struct device *device;
    struct inode *inode;
    unsigned int dhash = dev % DEVICE_HASH_SIZE;
    unsigned int hash = inode_hash( ino );

    if (!device_hash[dhash].next) return NULL;
    LIST_FOR_EACH_ENTRY( device, &device_hash[dhash], struct device, entry )
    {
        if (device->dev != dev) continue;
        LIST_FOR_EACH_ENTRY( inode, &device->inode_hash[hash], struct inode, entry )
            if (inode->ino == ino) return inode;
        break;
    }
    return NULL;
}

/* retrieve the inode object for a given fd, creating it if needed */
static struct inode *get_inode( dev_t dev, ino_t ino, int unix_fd )
{
    struct device *device;
    struct inode *inode;
    unsigned int hash = inode_hash( ino );

    if (!(device = get_device( dev, unix_fd ))) return NULL;

    LIST_FOR_EACH_ENTRY( inode, &device->inode_hash[hash], struct inode, entry )
    {
        if (inode->ino == ino)
        {
            release_object( device );
            return (struct inode *)grab_object( inode );
        }
    }

    /* not found, create it */
    if ((inode = alloc_object( &inode_ops )))
    {
        inode->device = device;
        inode->ino    = ino;
        inode->delete_pending = 0;
        list_init( &inode->open );
        list_init( &inode->locks );
        list_init( &inode->closed );
        list_add_head( &device->inode_hash[hash], &inode->entry );
    }
    else release_object( device );

    return inode;
}

static int inode_has_pending_close( struct inode *inode, const char *path )
{
    struct closed_fd *fd;

    LIST_FOR_EACH_ENTRY( fd, &inode->closed, struct closed_fd, entry )
        if (!strcmp( fd->unix_name, path )) return 1;
    return 0;
}

/* add fd to the inode list of file descriptors to close */
static void inode_add_closed_fd( struct inode *inode, struct closed_fd *fd )
{
    if ((fd->disp_flags & FILE_DISPOSITION_DELETE) &&
        !(fd->disp_flags & FILE_DISPOSITION_POSIX_SEMANTICS) &&
        !list_empty( &inode->open ))
    {
        set_inode_delete_pending( inode, 1 );
    }

    if (!list_empty( &inode->locks ))
    {
        list_add_head( &inode->closed, &fd->entry );
    }
    else if ((fd->disp_flags & FILE_DISPOSITION_DELETE) &&
        (fd->disp_flags & FILE_DISPOSITION_POSIX_SEMANTICS))
    {
        /* close the fd and unlink it at once */
        if (fd->unix_fd != -1) close( fd->unix_fd );
        unlink_closed_fd( inode, fd );
        free( fd->unix_name );
        free( fd );
    }
    else if ((fd->disp_flags & FILE_DISPOSITION_DELETE) && !inode_has_pending_close( inode, fd->unix_name ))
    {
        /* close the fd but keep the structure around for unlink */
        if (fd->unix_fd != -1) close( fd->unix_fd );
        fd->unix_fd = -1;
        list_add_head( &inode->closed, &fd->entry );
    }
    else  /* no locks on this inode and no unlink, get rid of the fd */
    {
        if (fd->unix_fd != -1) close( fd->unix_fd );
        free( fd->unix_name );
        free( fd );
    }
}


/****************************************************************/
/* file lock functions */

static void file_lock_dump( struct object *obj, int verbose )
{
    struct file_lock *lock = (struct file_lock *)obj;
    fprintf( stderr, "Lock %s fd=%p proc=%p start=",
             lock->shared ? "shared" : "excl", lock->fd, lock->process );
    DUMP_LONG_LONG( lock->start );
    fprintf( stderr, " end=" );
    DUMP_LONG_LONG( lock->end );
    fprintf( stderr, "\n" );
}

static struct object *file_lock_get_sync( struct object *obj )
{
    struct file_lock *lock = (struct file_lock *)obj;
    assert( obj->ops == &file_lock_ops );
    if (!lock->sync && !(lock->sync = create_internal_sync( 1, lock->signaled ))) return NULL;
    return grab_object( lock->sync );
}

static void file_lock_destroy( struct object *obj )
{
    struct file_lock *lock = (struct file_lock *)obj;
    assert( obj->ops == &file_lock_ops );
    if (lock->sync) release_object( lock->sync );
}

/* set (or remove) a Unix lock if possible for the given range */
static int set_unix_lock( struct fd *fd, file_pos_t start, file_pos_t end, int type )
{
    struct flock fl;

    if (!fd->fs_locks) return 1;  /* no fs locks possible for this fd */
    for (;;)
    {
        if (start == end) return 1;  /* can't set zero-byte lock */
        if (start > max_unix_offset) return 1;  /* ignore it */
        fl.l_type   = type;
        fl.l_whence = SEEK_SET;
        fl.l_start  = start;
        if (!end || end > max_unix_offset) fl.l_len = 0;
        else fl.l_len = end - start;
        if (fcntl( fd->unix_fd, F_SETLK, &fl ) != -1) return 1;

        switch(errno)
        {
        case EACCES:
            /* check whether locks work at all on this file system */
            if (fcntl( fd->unix_fd, F_GETLK, &fl ) != -1)
            {
                set_error( STATUS_FILE_LOCK_CONFLICT );
                return 0;
            }
            /* fall through */
        case EIO:
        case ENOLCK:
        case ENOTSUP:
            /* no locking on this fs, just ignore it */
            fd->fs_locks = 0;
            return 1;
        case EAGAIN:
            set_error( STATUS_FILE_LOCK_CONFLICT );
            return 0;
        case EBADF:
            /* this can happen if we try to set a write lock on a read-only file */
            /* try to at least grab a read lock */
            if (fl.l_type == F_WRLCK)
            {
                type = F_RDLCK;
                break; /* retry */
            }
            set_error( STATUS_ACCESS_DENIED );
            return 0;
#ifdef EOVERFLOW
        case EOVERFLOW:
#endif
        case EINVAL:
            /* this can happen if off_t is 64-bit but the kernel only supports 32-bit */
            /* in that case we shrink the limit and retry */
            if (max_unix_offset > INT_MAX)
            {
                max_unix_offset = INT_MAX;
                break;  /* retry */
            }
            /* fall through */
        default:
            file_set_error();
            return 0;
        }
    }
}

/* check if interval [start;end) overlaps the lock */
static inline int lock_overlaps( struct file_lock *lock, file_pos_t start, file_pos_t end )
{
    if (lock->end && start >= lock->end) return 0;
    if (end && lock->start >= end) return 0;
    return 1;
}

/* remove Unix locks for all bytes in the specified area that are no longer locked */
static void remove_unix_locks( struct fd *fd, file_pos_t start, file_pos_t end )
{
    struct hole
    {
        struct hole *next;
        struct hole *prev;
        file_pos_t   start;
        file_pos_t   end;
    } *first, *cur, *next, *buffer;

    struct file_lock *lock;
    int count = 0;

    if (!fd->inode) return;
    if (!fd->fs_locks) return;
    if (start == end || start > max_unix_offset) return;
    if (!end || end > max_unix_offset) end = max_unix_offset + 1;

    /* count the number of locks overlapping the specified area */

    LIST_FOR_EACH_ENTRY( lock, &fd->inode->locks, struct file_lock, inode_entry )
    {
        if (lock->start == lock->end) continue;
        if (lock_overlaps( lock, start, end )) count++;
    }

    if (!count)  /* no locks at all, we can unlock everything */
    {
        set_unix_lock( fd, start, end, F_UNLCK );
        return;
    }

    /* allocate space for the list of holes */
    /* max. number of holes is number of locks + 1 */

    if (!(buffer = malloc( sizeof(*buffer) * (count+1) ))) return;
    first = buffer;
    first->next  = NULL;
    first->prev  = NULL;
    first->start = start;
    first->end   = end;
    next = first + 1;

    /* build a sorted list of unlocked holes in the specified area */

    LIST_FOR_EACH_ENTRY( lock, &fd->inode->locks, struct file_lock, inode_entry )
    {
        if (lock->start == lock->end) continue;
        if (!lock_overlaps( lock, start, end )) continue;

        /* go through all the holes touched by this lock */
        for (cur = first; cur; cur = cur->next)
        {
            if (cur->end <= lock->start) continue; /* hole is before start of lock */
            if (lock->end && cur->start >= lock->end) break;  /* hole is after end of lock */

            /* now we know that lock is overlapping hole */

            if (cur->start >= lock->start)  /* lock starts before hole, shrink from start */
            {
                cur->start = lock->end;
                if (cur->start && cur->start < cur->end) break;  /* done with this lock */
                /* now hole is empty, remove it */
                if (cur->next) cur->next->prev = cur->prev;
                if (cur->prev) cur->prev->next = cur->next;
                else if (!(first = cur->next)) goto done;  /* no more holes at all */
            }
            else if (!lock->end || cur->end <= lock->end)  /* lock larger than hole, shrink from end */
            {
                cur->end = lock->start;
                assert( cur->start < cur->end );
            }
            else  /* lock is in the middle of hole, split hole in two */
            {
                next->prev = cur;
                next->next = cur->next;
                cur->next = next;
                next->start = lock->end;
                next->end = cur->end;
                cur->end = lock->start;
                assert( next->start < next->end );
                assert( cur->end < next->start );
                next++;
                break;  /* done with this lock */
            }
        }
    }

    /* clear Unix locks for all the holes */

    for (cur = first; cur; cur = cur->next)
        set_unix_lock( fd, cur->start, cur->end, F_UNLCK );

 done:
    free( buffer );
}

/* create a new lock on a fd */
static struct file_lock *add_lock( struct fd *fd, int shared, unsigned int key, file_pos_t start, file_pos_t end )
{
    struct file_lock *lock;

    if (!(lock = alloc_object( &file_lock_ops ))) return NULL;
    lock->sync     = NULL;
    lock->shared   = shared;
    lock->signaled = 0;
    lock->key      = key;
    lock->start    = start;
    lock->end      = end;
    lock->fd       = fd;
    lock->process  = current->process;

    /* now try to set a Unix lock */
    if (!set_unix_lock( lock->fd, lock->start, lock->end, lock->shared ? F_RDLCK : F_WRLCK )) goto error;
    list_add_tail( &fd->locks, &lock->fd_entry );
    list_add_tail( &fd->inode->locks, &lock->inode_entry );
    list_add_tail( &lock->process->locks, &lock->proc_entry );
    active_file_locks++;
    if (shared_session)
        __atomic_store_n( &shared_session->active_file_locks, active_file_locks, __ATOMIC_RELEASE );
    return lock;

error:
    release_object( lock );
    return NULL;
}

/* remove an existing lock */
static void remove_lock( struct file_lock *lock, int remove_unix )
{
    struct inode *inode = lock->fd->inode;

    list_remove( &lock->fd_entry );
    list_remove( &lock->inode_entry );
    list_remove( &lock->proc_entry );
    active_file_locks--;
    if (shared_session)
        __atomic_store_n( &shared_session->active_file_locks, active_file_locks, __ATOMIC_RELEASE );
    if (remove_unix) remove_unix_locks( lock->fd, lock->start, lock->end );
    if (list_empty( &inode->locks )) inode_close_pending( inode, 1 );
    lock->process = NULL;
    lock->signaled = 1;
    if (lock->sync) signal_sync( lock->sync );
    release_object( lock );
}

/* remove all locks owned by a given process */
void remove_process_locks( struct process *process )
{
    struct list *ptr;

    while ((ptr = list_head( &process->locks )))
    {
        struct file_lock *lock = LIST_ENTRY( ptr, struct file_lock, proc_entry );
        remove_lock( lock, 1 );  /* this removes it from the list */
    }
}

/* remove all locks on a given fd */
static void remove_fd_locks( struct fd *fd )
{
    file_pos_t start = FILE_POS_T_MAX, end = 0;
    struct list *ptr;

    while ((ptr = list_head( &fd->locks )))
    {
        struct file_lock *lock = LIST_ENTRY( ptr, struct file_lock, fd_entry );
        if (lock->start < start) start = lock->start;
        if (!lock->end || lock->end > end) end = lock->end - 1;
        remove_lock( lock, 0 );
    }
    if (start < end) remove_unix_locks( fd, start, end + 1 );
}

/* add a lock on an fd */
/* returns handle to wait on */
obj_handle_t lock_fd( struct fd *fd, file_pos_t start, file_pos_t count, unsigned int key, int shared, int wait )
{
    struct file_lock *lock;
    file_pos_t end = start + count;

    if (!fd->inode)  /* not a regular file */
    {
        set_error( STATUS_INVALID_DEVICE_REQUEST );
        return 0;
    }

    /* don't allow wrapping locks */
    if (end && end < start)
    {
        set_error( STATUS_INVALID_PARAMETER );
        return 0;
    }

    /* check if another lock on that file overlaps the area */
    LIST_FOR_EACH_ENTRY( lock, &fd->inode->locks, struct file_lock, inode_entry )
    {
        if (!lock_overlaps( lock, start, end )) continue;
        if (shared && (lock->shared || (lock->fd == fd && lock->key == key))) continue;
        /* found one */
        if (!wait)
        {
            set_error( STATUS_LOCK_NOT_GRANTED );
            return 0;
        }
        set_error( STATUS_PENDING );
        return alloc_handle( current->process, lock, SYNCHRONIZE, 0 );
    }

    /* not found, add it */
    if (add_lock( fd, shared, key, start, end )) return 0;
    if (get_error() == STATUS_FILE_LOCK_CONFLICT)
    {
        /* Unix lock conflict -> tell client to wait and retry */
        if (wait) set_error( STATUS_PENDING );
        else set_error( STATUS_LOCK_NOT_GRANTED );
    }
    return 0;
}

/* remove a lock on an fd */
void unlock_fd( struct fd *fd, file_pos_t start, file_pos_t count, unsigned int key )
{
    struct file_lock *lock;
    file_pos_t end = start + count;

    /* find an existing lock with the exact same parameters */
    LIST_FOR_EACH_ENTRY( lock, &fd->locks, struct file_lock, fd_entry )
    {
        if ((lock->start == start) && (lock->end == end) && (lock->key == key))
        {
            remove_lock( lock, 1 );
            return;
        }
    }
    set_error( STATUS_RANGE_NOT_LOCKED );
}

/* check whether reading or writing [start, start + count) conflicts with any lock */
void check_fd_lock( struct fd *fd, file_pos_t start, file_pos_t count, unsigned int key, int write )
{
    struct file_lock *lock;
    file_pos_t end;

    if (!fd->inode || !count) return;
    end = start + count;
    if (end && end < start) end = 0;

    LIST_FOR_EACH_ENTRY( lock, &fd->inode->locks, struct file_lock, inode_entry )
    {
        if (lock->start == lock->end) continue;
        if (!lock_overlaps( lock, start, end )) continue;
        if (!write && lock->shared) continue;
        if (lock->fd == fd && lock->key == key && (!write || !lock->shared)) continue;
        set_error( STATUS_FILE_LOCK_CONFLICT );
        return;
    }
}


/****************************************************************/
/* file descriptor functions */

static void fd_dump( struct object *obj, int verbose )
{
    struct fd *fd = (struct fd *)obj;
    fprintf( stderr, "Fd unix_fd=%d user=%p options=%08x", fd->unix_fd, fd->user, fd->options );
    if (fd->inode) fprintf( stderr, " inode=%p disp_flags=%x", fd->inode, fd->closed->disp_flags );
    fprintf( stderr, "\n" );
}

static struct object *fd_get_sync( struct object *obj )
{
    struct fd *fd = (struct fd *)obj;
    if (!fd->sync && !(fd->sync = create_internal_sync( 1, fd->signaled ))) return NULL;
    return grab_object( fd->sync );
}

static void fd_destroy( struct object *obj )
{
    struct fd *fd = (struct fd *)obj;

    free_async_queue( &fd->read_q );
    free_async_queue( &fd->write_q );
    free_async_queue( &fd->wait_q );

    if (fd->map_addr) free_map_addr( fd->map_addr, fd->map_size );
    if (fd->completion) release_object( fd->completion );
    remove_fd_locks( fd );
    list_remove( &fd->inode_entry );
    if (fd->poll_index != -1) remove_poll_user( fd, fd->poll_index );
    free( fd->nt_name );
    if (fd->inode)
    {
        inode_add_closed_fd( fd->inode, fd->closed );
        release_object( fd->inode );
    }
    else  /* no inode, close it right away */
    {
        if (fd->unix_fd != -1) close( fd->unix_fd );
        free( fd->unix_name );
    }
    if (fd->sync) release_object( fd->sync );
}

static inline bool is_replace_file_disposition( unsigned int disposition )
{
    return (disposition == FILE_SUPERSEDE ||
            disposition == FILE_OVERWRITE ||
            disposition == FILE_OVERWRITE_IF);
}

/* check if the desired access is possible without violating */
/* the sharing mode of other opens of the same file */
static unsigned int check_sharing( struct fd *fd, unsigned int access, unsigned int sharing,
                                   unsigned int disposition, unsigned int options )
{
    /* only a few access bits are meaningful wrt sharing */
    const unsigned int read_access = FILE_READ_DATA | FILE_EXECUTE;
    const unsigned int write_access = FILE_WRITE_DATA | FILE_APPEND_DATA;
    const unsigned int all_access = read_access | write_access | DELETE;

    unsigned int existing_sharing = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    unsigned int existing_access = 0;
    struct fd *fd_ptr;

    fd->access = access;
    fd->sharing = sharing;

    LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
    {
        if (fd_ptr == fd) continue;
        /* if access mode is 0, sharing mode is ignored */
        if (fd_ptr->access & all_access) existing_sharing &= fd_ptr->sharing;
        existing_access |= fd_ptr->access;
    }

    if (((access & read_access) && !(existing_sharing & FILE_SHARE_READ)) ||
        ((access & write_access) && !(existing_sharing & FILE_SHARE_WRITE)) ||
        ((access & DELETE) && !(existing_sharing & FILE_SHARE_DELETE)))
        return STATUS_SHARING_VIOLATION;
    if (((existing_access & FILE_MAPPING_WRITE) && !(sharing & FILE_SHARE_WRITE)) ||
        ((existing_access & FILE_MAPPING_IMAGE) && (access & FILE_WRITE_DATA)))
        return STATUS_SHARING_VIOLATION;
    if ((existing_access & FILE_MAPPING_IMAGE) && (options & FILE_DELETE_ON_CLOSE))
        return STATUS_CANNOT_DELETE;
    if ((existing_access & FILE_MAPPING_ACCESS) && is_replace_file_disposition( disposition ))
        return STATUS_USER_MAPPED_FILE;
    if (!(access & all_access))
        return 0;  /* if access mode is 0, sharing mode is ignored (except for mappings) */
    if (((existing_access & read_access) && !(sharing & FILE_SHARE_READ)) ||
        ((existing_access & write_access) && !(sharing & FILE_SHARE_WRITE)) ||
        ((existing_access & DELETE) && !(sharing & FILE_SHARE_DELETE)))
        return STATUS_SHARING_VIOLATION;
    return 0;
}

/* set the events that select waits for on this fd */
void set_fd_events( struct fd *fd, int events )
{
    int user = fd->poll_index;
    assert( poll_users[user] == fd );

    set_fd_epoll_events( fd, user, events );

    if (events == -1)  /* stop waiting on this fd completely */
    {
        pollfd[user].fd = -1;
        pollfd[user].events = POLLERR;
        pollfd[user].revents = 0;
    }
    else
    {
        pollfd[user].fd = fd->unix_fd;
        pollfd[user].events = events;
    }
}

/* get the events we want to poll() for */
static int get_poll_events( struct fd *fd )
{
    if (fd->fd_ops->get_poll_events) return fd->fd_ops->get_poll_events( fd );
    return default_fd_get_poll_events( fd );
}

/* prepare an fd for unmounting its corresponding device */
static inline void unmount_fd( struct fd *fd )
{
    assert( fd->inode );

    async_wake_up( &fd->read_q, STATUS_VOLUME_DISMOUNTED );
    async_wake_up( &fd->write_q, STATUS_VOLUME_DISMOUNTED );

    if (fd->poll_index != -1) set_fd_events( fd, -1 );

    if (fd->unix_fd != -1) close( fd->unix_fd );

    fd->unix_fd = -1;
    fd->no_fd_status = STATUS_VOLUME_DISMOUNTED;
    fd->closed->unix_fd = -1;
    fd->closed->disp_flags = 0;

    /* stop using Unix locks on this fd (existing locks have been removed by close) */
    fd->fs_locks = 0;
}

/* allocate an fd object, without setting the unix fd yet */
static struct fd *alloc_fd_object(void)
{
    struct fd *fd = alloc_object( &fd_ops );

    if (!fd) return NULL;

    fd->fd_ops     = NULL;
    fd->sync       = NULL;
    fd->user       = NULL;
    fd->inode      = NULL;
    fd->closed     = NULL;
    fd->map_addr   = 0;
    fd->map_size   = 0;
    fd->access     = 0;
    fd->options    = 0;
    fd->sharing    = 0;
    fd->unix_fd    = -1;
    fd->unix_name  = NULL;
    fd->nt_name    = NULL;
    fd->nt_namelen = 0;
    fd->cacheable  = 0;
    fd->fs_locks   = 1;
    fd->signaled   = 1;
    fd->poll_index = -1;
    fd->completion = NULL;
    fd->comp_flags = 0;
    init_async_queue( &fd->read_q );
    init_async_queue( &fd->write_q );
    init_async_queue( &fd->wait_q );
    list_init( &fd->inode_entry );
    list_init( &fd->locks );

    if ((fd->poll_index = add_poll_user( fd )) == -1) goto error;

    return fd;

error:
    release_object( fd );
    return NULL;
}

/* allocate a pseudo fd object, for objects that need to behave like files but don't have a unix fd */
struct fd *alloc_pseudo_fd( const struct fd_ops *fd_user_ops, struct object *user, unsigned int options )
{
    struct fd *fd = alloc_object( &fd_ops );

    if (!fd) return NULL;

    fd->fd_ops     = fd_user_ops;
    fd->sync       = NULL;
    fd->user       = user;
    fd->inode      = NULL;
    fd->closed     = NULL;
    fd->map_addr   = 0;
    fd->map_size   = 0;
    fd->access     = 0;
    fd->options    = options;
    fd->sharing    = 0;
    fd->unix_name  = NULL;
    fd->nt_name    = NULL;
    fd->nt_namelen = 0;
    fd->unix_fd    = -1;
    fd->cacheable  = 0;
    fd->fs_locks   = 0;
    fd->signaled   = 1;
    fd->poll_index = -1;
    fd->completion = NULL;
    fd->comp_flags = 0;
    fd->no_fd_status = STATUS_BAD_DEVICE_TYPE;
    init_async_queue( &fd->read_q );
    init_async_queue( &fd->write_q );
    init_async_queue( &fd->wait_q );
    list_init( &fd->inode_entry );
    list_init( &fd->locks );

    return fd;
}

/* duplicate an fd object for a different user */
struct fd *dup_fd_object( struct fd *orig, unsigned int access, unsigned int sharing, unsigned int options )
{
    unsigned int err;
    struct fd *fd = alloc_fd_object();

    if (!fd) return NULL;

    fd->options    = options;
    fd->cacheable  = orig->cacheable;

    if (orig->unix_name)
    {
        if (!(fd->unix_name = mem_alloc( strlen(orig->unix_name) + 1 ))) goto failed;
        strcpy( fd->unix_name, orig->unix_name );
    }
    if (orig->nt_namelen)
    {
        if (!(fd->nt_name = memdup( orig->nt_name, orig->nt_namelen ))) goto failed;
        fd->nt_namelen = orig->nt_namelen;
    }

    if (orig->inode)
    {
        struct closed_fd *closed = mem_alloc( sizeof(*closed) );
        if (!closed) goto failed;
        if ((fd->unix_fd = dup( orig->unix_fd )) == -1)
        {
            file_set_error();
            free( closed );
            goto failed;
        }
        closed->unix_fd = fd->unix_fd;
        closed->disp_flags = 0;
        closed->unix_name = fd->unix_name;
        fd->closed = closed;
        fd->inode = (struct inode *)grab_object( orig->inode );
        list_add_head( &fd->inode->open, &fd->inode_entry );
        if ((err = check_sharing( fd, access, sharing, FILE_OPEN, options )))
        {
            set_error( err );
            goto failed;
        }
    }
    else if ((fd->unix_fd = dup( orig->unix_fd )) == -1)
    {
        file_set_error();
        goto failed;
    }
    return fd;

failed:
    release_object( fd );
    return NULL;
}

/* find an existing fd object that can be reused for a mapping */
struct fd *get_fd_object_for_mapping( struct fd *fd, unsigned int access, unsigned int sharing )
{
    struct fd *fd_ptr;

    if (!fd->inode) return NULL;

    LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
        if (fd_ptr->access == access && fd_ptr->sharing == sharing)
            return (struct fd *)grab_object( fd_ptr );

    return NULL;
}

/* sets the user of an fd that previously had no user */
void set_fd_user( struct fd *fd, const struct fd_ops *user_ops, struct object *user )
{
    assert( fd->fd_ops == NULL );
    fd->fd_ops = user_ops;
    fd->user   = user;
}

char *dup_fd_name( struct fd *root, const char *name )
{
    char *ret;

    if (!root) return strdup( name );
    if (!root->unix_name) return NULL;

    /* skip . prefix */
    if (name[0] == '.' && (!name[1] || name[1] == '/')) name++;

    if ((ret = malloc( strlen(root->unix_name) + strlen(name) + 2 )))
    {
        strcpy( ret, root->unix_name );
        if (name[0] && name[0] != '/') strcat( ret, "/" );
        strcat( ret, name );
    }
    return ret;
}

static WCHAR *dup_nt_name( struct fd *root, struct unicode_str name, data_size_t *len )
{
    WCHAR *ptr, *ret;

    if (!root)
    {
        *len = name.len;
        if (!name.len) return NULL;
        return memdup( name.str, name.len );
    }
    if (!root->nt_namelen) return NULL;

    /* skip . prefix */
    if (name.len && name.str[0] == '.' && (name.len == sizeof(WCHAR) || name.str[1] == '\\'))
    {
        name.str++;
        name.len -= sizeof(WCHAR);
    }
    if ((ret = malloc( root->nt_namelen + name.len + sizeof(WCHAR) )))
    {
        ptr = mem_append( ret, root->nt_name, root->nt_namelen );
        if (name.len && name.str[0] != '\\' && ptr[-1] != '\\') *ptr++ = '\\';
        ptr = mem_append( ptr, name.str, name.len );
        *len = (ptr - ret) * sizeof(WCHAR);
    }
    return ret;
}

struct unicode_str get_nt_name( struct fd *fd )
{
    struct unicode_str name = { .str = fd->nt_name, .len = fd->nt_namelen };
    return name;
}

static int open_file_or_dir( const char *name, unsigned int access, int flags, mode_t mode )
{
    int fd, rw_mode = O_RDONLY;

    if (access & (FILE_WRITE_DATA | FILE_APPEND_DATA))
        rw_mode = (access & FILE_READ_DATA) ? O_RDWR : O_WRONLY;

    fd = open( name, rw_mode | flags | O_NONBLOCK, mode );

    /* if we tried to open a directory for write access, retry read-only */
    if (fd == -1 && errno == EISDIR && (rw_mode != O_RDONLY || (flags & O_CREAT)))
        fd = open( name, O_RDONLY | O_NONBLOCK, mode );

    return fd;
}

static int validate_ntfs_create_name( const char *name, int is_relative )
{
    const char *p, *end;

    if (!name || !name[0]) return 1;

    end = name + strlen( name );
    while (end > name && end[-1] == '/') end--;
    if (end == name) return 1;

    if (!is_relative)
    {
        p = end;
        while (p > name && p[-1] != '/') p--;
        if ((end - p == 1 && p[0] == '.') ||
            (end - p == 2 && p[0] == '.' && p[1] == '.'))
            return 1;
        return wine_is_valid_ntfs_component_a( p, (size_t)(end - p) );
    }

    p = name;
    while (p < end)
    {
        const char *slash;
        size_t comp_len;

        while (p < end && *p == '/') p++;
        if (p >= end) break;
        slash = p;
        while (slash < end && *slash != '/') slash++;
        comp_len = (size_t)(slash - p);
        if (!((comp_len == 1 && p[0] == '.') ||
              (comp_len == 2 && p[0] == '.' && p[1] == '.')))
        {
            if (!wine_is_valid_ntfs_component_a( p, comp_len ))
                return 0;
        }
        p = slash;
    }
    return 1;
}

static int ntfs_name_iequal( const char *a, const char *b, size_t b_len )
{
    size_t i;

    for (i = 0; i < b_len; i++)
    {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (!ca) return 0;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb - 'A' + 'a');
        if (ca != cb) return 0;
    }
    return a[b_len] == 0;
}

static int find_ntfs_case_collision( const char *path, char *out, size_t out_size )
{
    const char *end, *base;
    size_t base_len, dir_len;
    char dir_buf[PATH_MAX];
    const char *dir_path;
    DIR *dir;
    struct dirent *de;

    if (!path || !path[0]) return 0;

    end = path + strlen( path );
    while (end > path && end[-1] == '/') end--;
    if (end == path) return 0;

    base = end;
    while (base > path && base[-1] != '/') base--;
    base_len = (size_t)(end - base);
    if (!base_len ||
        (base_len == 1 && base[0] == '.') ||
        (base_len == 2 && base[0] == '.' && base[1] == '.'))
        return 0;

    if (base == path)
    {
        dir_path = ".";
        dir_len = 0;
    }
    else if (base == path + 1 && path[0] == '/')
    {
        dir_path = "/";
        dir_len = 1;
    }
    else
    {
        dir_len = (size_t)(base - path - 1);
        if (dir_len >= sizeof(dir_buf)) return 0;
        memcpy( dir_buf, path, dir_len );
        dir_buf[dir_len] = 0;
        dir_path = dir_buf;
    }

    dir = opendir( dir_path );
    if (!dir) return 0;

    while ((de = readdir( dir )))
    {
        if (!strcmp( de->d_name, "." ) || !strcmp( de->d_name, ".." )) continue;
        if (ntfs_name_iequal( de->d_name, base, base_len ))
        {
            int n;
            if (dir_len == 0)
                n = snprintf( out, out_size, "%s", de->d_name );
            else if (dir_len == 1 && dir_path[0] == '/')
                n = snprintf( out, out_size, "/%s", de->d_name );
            else
                n = snprintf( out, out_size, "%s/%s", dir_path, de->d_name );
            closedir( dir );
            return (n > 0 && (size_t)n < out_size) ? 1 : 0;
        }
    }

    closedir( dir );
    return 0;
}

static char *resolve_fd_path( int unix_fd, struct fd *root, const char *name )
{
    char *path, *ret = NULL;
#ifdef __linux__
    if (unix_fd != -1)
    {
        char proc_path[32];
        char buf[PATH_MAX];
        ssize_t len;

        snprintf( proc_path, sizeof(proc_path), "/proc/self/fd/%d", unix_fd );
        len = readlink( proc_path, buf, sizeof(buf) - 1 );
        if (len > 0 && len < (ssize_t)sizeof(buf) - 1 && buf[0] == '/')
        {
            static const char deleted_suffix[] = " (deleted)";
            const size_t suffix_len = sizeof(deleted_suffix) - 1;
            if ((size_t)len < suffix_len ||
                memcmp( buf + len - suffix_len, deleted_suffix, suffix_len ))
            {
                buf[len] = 0;
                if ((ret = malloc( (size_t)len + 1 )))
                {
                    memcpy( ret, buf, (size_t)len + 1 );
                    return ret;
                }
            }
        }
    }
#endif
    if ((path = dup_fd_name( root, name )))
    {
        ret = realpath( path, NULL );
        free( path );
    }
    return ret;
}

/* open() wrapper that returns a struct fd with no fd user set */
struct fd *open_fd( struct fd *root, const char *name, struct unicode_str nt_name,
                    mode_t *mode, unsigned int access, unsigned int sharing,
                    unsigned int disposition, unsigned int options )
{
    struct stat st;
    struct closed_fd *closed_fd;
    struct fd *fd;
    int root_fd = -1;
    const char *open_name = name;
    char collision_buf[PATH_MAX];
    unsigned int fs_flags;
    int is_creating;

    if ((options & FILE_DELETE_ON_CLOSE) && !(access & DELETE))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return NULL;
    }
    if ((options & FILE_DIRECTORY_FILE) && (options & FILE_NON_DIRECTORY_FILE))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return NULL;
    }

    if (!(fd = alloc_fd_object())) return NULL;

    fd->options = options;
    if (!(closed_fd = mem_alloc( sizeof(*closed_fd) )))
    {
        release_object( fd );
        return NULL;
    }

    if (root)
    {
        if ((root_fd = get_unix_fd( root )) == -1) goto error;
        if (fchdir( root_fd ) == -1)
        {
            file_set_error();
            root_fd = -1;
            goto error;
        }
    }

    if (options & FILE_DIRECTORY_FILE)
        is_creating = (disposition == FILE_CREATE || disposition == FILE_OPEN_IF);
    else
        is_creating = (disposition == FILE_CREATE || disposition == FILE_OVERWRITE_IF ||
                       disposition == FILE_OPEN_IF || disposition == FILE_SUPERSEDE);

    if (is_creating)
    {
        if (root && root->inode && root->inode->device)
            fs_flags = root->inode->device->fs_flags;
        else
            fs_flags = (root_fd != -1) ? wine_get_fs_flags_fd( root_fd )
                                       : wine_get_fs_flags_path( open_name );
        if (fs_flags & WINE_FS_WIN_NAMES)
        {
            if (!validate_ntfs_create_name( open_name, root_fd != -1 ))
            {
                set_error( STATUS_OBJECT_NAME_INVALID );
                goto error;
            }
            if (!(fs_flags & WINE_FS_NOCASE) && lstat( open_name, &st ) == -1 && errno == ENOENT)
            {
                if (find_ntfs_case_collision( open_name, collision_buf, sizeof(collision_buf) ))
                {
                    if (disposition == FILE_CREATE)
                    {
                        set_error( STATUS_OBJECT_NAME_COLLISION );
                        goto error;
                    }
                    open_name = collision_buf;
                }
            }
        }
    }

    if (active_delete_pending && !stat( open_name, &st ))
    {
        struct inode *existing = find_inode( st.st_dev, st.st_ino );
        if (existing && existing->delete_pending)
        {
            set_error( STATUS_DELETE_PENDING );
            goto error;
        }
    }

    if (options & FILE_DIRECTORY_FILE)
    {
        switch (disposition)
        {
        case FILE_CREATE:
        case FILE_OPEN_IF:
            if (mkdir( open_name, *mode ) != -1) break;
            if (errno == EEXIST && disposition == FILE_OPEN_IF) break;
            file_set_error();
            goto error;
        case FILE_OPEN:
            break;
        case FILE_SUPERSEDE:
        case FILE_OVERWRITE:
        case FILE_OVERWRITE_IF:
            set_error( STATUS_INVALID_PARAMETER );
            goto error;
        }
        fd->unix_fd = open( open_name, O_RDONLY | O_NONBLOCK, *mode );
    }
    else
    {
        switch (disposition)
        {
        case FILE_OPEN:
            fd->unix_fd = open_file_or_dir( open_name, access, 0, *mode );
            break;
        case FILE_CREATE:
            fd->unix_fd = open_file_or_dir( open_name, access, O_CREAT | O_EXCL, *mode );
            break;
        case FILE_OVERWRITE:
            fd->unix_fd = open_file_or_dir( open_name, access | FILE_WRITE_DATA, 0, *mode );
            break;
        case FILE_OVERWRITE_IF:
            fd->unix_fd = open_file_or_dir( open_name, access | FILE_WRITE_DATA, O_CREAT, *mode );
            break;
        case FILE_OPEN_IF:
        case FILE_SUPERSEDE:
            fd->unix_fd = open_file_or_dir( open_name, access, O_CREAT, *mode );
            break;
        }
    }

    if (fd->unix_fd == -1)
    {
        /* check for trailing slash on file path */
        if ((errno == ENOENT || (errno == ENOTDIR && !(options & FILE_DIRECTORY_FILE))) && open_name[strlen(open_name) - 1] == '/')
            set_error( STATUS_OBJECT_NAME_INVALID );
        else
            file_set_error();
        goto error;
    }

    fd->nt_name = dup_nt_name( root, nt_name, &fd->nt_namelen );
    fd->unix_name = NULL;
    fstat( fd->unix_fd, &st );
    *mode = st.st_mode;

    /* only bother with an inode for normal files and directories */
    if (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode))
    {
        unsigned int err;
        struct inode *inode = get_inode( st.st_dev, st.st_ino, fd->unix_fd );

        if (!inode)
        {
            /* we can close the fd because there are no others open on the same file,
             * otherwise we wouldn't have failed to allocate a new inode
             */
            goto error;
        }

        fd->unix_name = resolve_fd_path( fd->unix_fd, root, open_name );

        closed_fd->unix_fd = fd->unix_fd;
        closed_fd->unix_name = fd->unix_name;
        closed_fd->disp_flags = 0;
        fd->inode = inode;
        fd->closed = closed_fd;
        fd->cacheable = !inode->device->removable;
        list_add_head( &inode->open, &fd->inode_entry );
        closed_fd = NULL;

        /* check directory options */
        if (inode->delete_pending)
        {
            set_error( STATUS_DELETE_PENDING );
            goto error;
        }
        if ((options & FILE_DIRECTORY_FILE) && !S_ISDIR(st.st_mode))
        {
            set_error( STATUS_NOT_A_DIRECTORY );
            goto error;
        }
        if ((options & FILE_NON_DIRECTORY_FILE) && S_ISDIR(st.st_mode))
        {
            set_error( STATUS_FILE_IS_A_DIRECTORY );
            goto error;
        }
        if ((err = check_sharing( fd, access, sharing, disposition, options )))
        {
            set_error( err );
            goto error;
        }

        /* can't unlink files if we don't have permission to access */
        if ((options & FILE_DELETE_ON_CLOSE) &&
            (disposition == FILE_OPEN || disposition == FILE_OVERWRITE) &&
            !(st.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)))
        {
            set_error( STATUS_CANNOT_DELETE );
            goto error;
        }

        fd->closed->disp_flags = (options & FILE_DELETE_ON_CLOSE) ? FILE_DISPOSITION_DELETE : 0;

        if (is_replace_file_disposition( disposition ))
        {
            if (S_ISDIR(st.st_mode))
            {
                set_error( STATUS_OBJECT_NAME_COLLISION );
                goto error;
            }
            ftruncate( fd->unix_fd, 0 );
        }
    }
    else  /* special file */
    {
        if (options & FILE_DELETE_ON_CLOSE)  /* we can't unlink special files */
        {
            set_error( STATUS_INVALID_PARAMETER );
            goto error;
        }
        free( closed_fd );
        fd->cacheable = 1;
    }

#ifdef HAVE_POSIX_FADVISE
    switch (options & (FILE_SEQUENTIAL_ONLY | FILE_RANDOM_ACCESS))
    {
    case FILE_SEQUENTIAL_ONLY:
        posix_fadvise( fd->unix_fd, 0, 0, POSIX_FADV_SEQUENTIAL );
        break;
    case FILE_RANDOM_ACCESS:
        posix_fadvise( fd->unix_fd, 0, 0, POSIX_FADV_RANDOM );
        break;
    }
#endif

    if (root_fd != -1) fchdir( server_dir_fd ); /* go back to the server dir */
    return fd;

error:
    release_object( fd );
    free( closed_fd );
    if (root_fd != -1) fchdir( server_dir_fd ); /* go back to the server dir */
    return NULL;
}

/* create an fd for an anonymous file */
/* if the function fails the unix fd is closed */
struct fd *create_anonymous_fd( const struct fd_ops *fd_user_ops, int unix_fd, struct object *user,
                                unsigned int options )
{
    struct fd *fd = alloc_fd_object();

    if (fd)
    {
        set_fd_user( fd, fd_user_ops, user );
        fd->unix_fd = unix_fd;
        fd->options = options;
        return fd;
    }
    close( unix_fd );
    return NULL;
}

/* retrieve the object that is using an fd */
void *get_fd_user( struct fd *fd )
{
    return fd->user;
}

/* retrieve the opening options for the fd */
unsigned int get_fd_options( struct fd *fd )
{
    return fd->options;
}

/* retrieve the completion flags for the fd */
unsigned int get_fd_comp_flags( struct fd *fd )
{
    return fd->comp_flags;
}

/* check if fd is in overlapped mode */
int is_fd_overlapped( struct fd *fd )
{
    return !(fd->options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT));
}

/* retrieve the unix fd for an object */
int get_unix_fd( struct fd *fd )
{
    if (fd->unix_fd == -1) set_error( fd->no_fd_status );
    return fd->unix_fd;
}

/* retrieve the suggested mapping address for the fd */
client_ptr_t get_fd_map_address( struct fd *fd )
{
    return fd->map_addr;
}

/* set the suggested mapping address for the fd */
void set_fd_map_address( struct fd *fd, client_ptr_t addr, mem_size_t size )
{
    assert( !fd->map_addr );
    fd->map_addr = addr;
    fd->map_size = size;
}

/* check if two file descriptors point to the same file */
int is_same_file_fd( struct fd *fd1, struct fd *fd2 )
{
    return fd1->inode == fd2->inode;
}

/* allow the fd to be cached (can't be reset once set) */
void allow_fd_caching( struct fd *fd )
{
    fd->cacheable = 1;
}

/* check if fd is on a removable device */
int is_fd_removable( struct fd *fd )
{
    return (fd->inode && fd->inode->device->removable);
}

/* set or clear the fd signaled state */
void set_fd_signaled( struct fd *fd, int signaled )
{
    if (fd->comp_flags & FILE_SKIP_SET_EVENT_ON_HANDLE) return;
    fd->signaled = !!signaled;
    if (fd->sync)
    {
        if (signaled) signal_sync( fd->sync );
        else reset_sync( fd->sync );
    }
}

/* check if events are pending and if yes return which one(s) */
int check_fd_events( struct fd *fd, int events )
{
    struct pollfd pfd;

    if (fd->unix_fd == -1) return POLLERR;
    if (fd->inode) return events;  /* regular files are always signaled */

    pfd.fd     = fd->unix_fd;
    pfd.events = events;
    if (poll( &pfd, 1, 0 ) <= 0) return 0;
    return pfd.revents;
}

/* default get_sync() routine for objects that poll() on an fd */
struct object *default_fd_get_sync( struct object *obj )
{
    struct fd *fd = get_obj_fd( obj );
    struct object *sync = get_obj_sync( &fd->obj );
    release_object( fd );
    return sync;
}

/* default get_full_name() routine for objects with an fd */
WCHAR *default_fd_get_full_name( struct object *obj, data_size_t max, data_size_t *ret_len )
{
    struct fd *fd = get_obj_fd( obj );
    WCHAR *ret = NULL;

    if (fd->nt_name)
    {
        *ret_len = fd->nt_namelen;
        ret = memdup( fd->nt_name, fd->nt_namelen );
    }
    release_object( fd );
    if (*ret_len > max) set_error( STATUS_BUFFER_OVERFLOW );
    return ret;
}

int default_fd_get_poll_events( struct fd *fd )
{
    int events = 0;

    if (async_waiting( &fd->read_q )) events |= POLLIN;
    if (async_waiting( &fd->write_q )) events |= POLLOUT;
    return events;
}

/* default handler for poll() events */
void default_poll_event( struct fd *fd, int event )
{
    if (event & (POLLIN | POLLERR | POLLHUP)) async_wake_up( &fd->read_q, STATUS_ALERTED );
    if (event & (POLLOUT | POLLERR | POLLHUP)) async_wake_up( &fd->write_q, STATUS_ALERTED );

    /* if an error occurred, stop polling this fd to avoid busy-looping */
    if (event & (POLLERR | POLLHUP)) set_fd_events( fd, -1 );
    else if (!fd->inode) set_fd_events( fd, get_poll_events( fd ) );
}

void fd_queue_async( struct fd *fd, struct async *async, int type )
{
    struct async_queue *queue;

    switch (type)
    {
    case ASYNC_TYPE_READ:
        queue = &fd->read_q;
        break;
    case ASYNC_TYPE_WRITE:
        queue = &fd->write_q;
        break;
    case ASYNC_TYPE_WAIT:
        queue = &fd->wait_q;
        break;
    default:
        queue = NULL;
        assert(0);
    }

    queue_async( queue, async );

    if (type != ASYNC_TYPE_WAIT)
    {
        if (!fd->inode)
            set_fd_events( fd, get_poll_events( fd ) );
        else  /* regular files are always ready for read and write */
            async_wake_up( queue, STATUS_ALERTED );
    }
}

void fd_async_wake_up( struct fd *fd, int type, unsigned int status )
{
    switch (type)
    {
    case ASYNC_TYPE_READ:
        async_wake_up( &fd->read_q, status );
        break;
    case ASYNC_TYPE_WRITE:
        async_wake_up( &fd->write_q, status );
        break;
    case ASYNC_TYPE_WAIT:
        async_wake_up( &fd->wait_q, status );
        break;
    default:
        assert(0);
    }
}

void fd_cancel_async( struct fd *fd, struct async *async )
{
    if (fd->fd_ops->cancel_async) fd->fd_ops->cancel_async( fd, async );
    else async_terminate( async, STATUS_CANCELLED );
}

void fd_reselect_async( struct fd *fd, struct async_queue *queue )
{
    if (fd->fd_ops->reselect_async) fd->fd_ops->reselect_async( fd, queue );
    else default_fd_reselect_async( fd, queue );
}

void default_fd_queue_async( struct fd *fd, struct async *async, int type, int count )
{
    fd_queue_async( fd, async, type );
    set_error( STATUS_PENDING );
}

/* default reselect_async() fd routine */
void default_fd_reselect_async( struct fd *fd, struct async_queue *queue )
{
    if (queue == &fd->read_q || queue == &fd->write_q)
    {
        int poll_events = get_poll_events( fd );
        int events = check_fd_events( fd, poll_events );
        if (events) fd_poll_event( fd, events );
        else set_fd_events( fd, poll_events );
    }
}

static int is_dir_empty( int fd )
{
    DIR *dir;
    int empty;
    struct dirent *de;

    if ((fd = dup( fd )) == -1)
        return -1;

    if (!(dir = fdopendir( fd )))
    {
        close( fd );
        return -1;
    }

    rewinddir( dir );
    empty = 1;
    while (empty && (de = readdir( dir )))
    {
        if (!strcmp( de->d_name, "." ) || !strcmp( de->d_name, ".." )) continue;
        empty = 0;
    }
    closedir( dir );
    return empty;
}

/* close all Unix file descriptors on a device to allow unmounting it */
static void unmount_device( dev_t dev )
{
    unsigned int i;
    struct device *device;
    struct inode *inode;
    struct fd *fd;

    if (!(device = get_device( dev, -1 ))) return;

    for (i = 0; i < INODE_HASH_SIZE; i++)
    {
        LIST_FOR_EACH_ENTRY( inode, &device->inode_hash[i], struct inode, entry )
        {
            LIST_FOR_EACH_ENTRY( fd, &inode->open, struct fd, inode_entry )
            {
                unmount_fd( fd );
            }
            inode_close_pending( inode, 0 );
        }
    }
    /* remove it from the hash table */
    list_remove( &device->entry );
    list_init( &device->entry );
    release_object( device );
}

#ifndef XATTR_USER_PREFIX
# define XATTR_USER_PREFIX "user."
#endif
#ifndef XATTR_USER_PREFIX_LEN
# define XATTR_USER_PREFIX_LEN (sizeof(XATTR_USER_PREFIX) - 1)
#endif

#define XATTR_REPARSE XATTR_USER_PREFIX "WINEREPARSE"

static int xattr_fset( int filedes, const char *name, const void *value, size_t size )
{
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fsetxattr( filedes, name, value, size, 0, 0 );
# else
    return fsetxattr( filedes, name, value, size, 0 );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_set_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}

static int xattr_fget( int filedes, const char *name, void *value, size_t size )
{
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fgetxattr( filedes, name, value, size, 0, 0 );
# else
    return fgetxattr( filedes, name, value, size );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_get_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}

static int xattr_fremove( int filedes, const char *name )
{
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fremovexattr( filedes, name, 0 );
# else
    return fremovexattr( filedes, name );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_delete_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN] );
#else
    errno = ENOSYS;
    return -1;
#endif
}

static void set_reparse_point( struct fd *fd, struct async *async )
{
    const REPARSE_DATA_BUFFER *data = get_req_data();
    data_size_t data_size = get_req_data_size();
    char *reparse_name;
    struct stat st;
    size_t len;

    if (!fd->unix_name)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }

    if (fd->unix_fd != -1 && wine_needs_win_names_fd( fd->unix_fd ))
    {
        set_error( STATUS_NOT_SUPPORTED );
        return;
    }

    if (data_size < offsetof( REPARSE_DATA_BUFFER, GenericReparseBuffer ) ||
        data_size > MAXIMUM_REPARSE_DATA_BUFFER_SIZE)
    {
        set_error( STATUS_INVALID_BUFFER_SIZE );
        return;
    }

    if (!data->ReparseTag)
    {
        set_error( STATUS_IO_REPARSE_TAG_INVALID );
        return;
    }

    if (fstat( fd->unix_fd, &st ) == -1)
    {
        file_set_error();
        return;
    }

    if (data->ReparseTag == IO_REPARSE_TAG_MOUNT_POINT)
    {
        size_t hdr_size = offsetof( REPARSE_DATA_BUFFER, MountPointReparseBuffer.PathBuffer );
        size_t path_len;
        if (!S_ISDIR(st.st_mode))
        {
            set_error( STATUS_NOT_A_DIRECTORY );
            return;
        }
        if (data_size < hdr_size)
        {
            set_error( STATUS_IO_REPARSE_DATA_INVALID );
            return;
        }
        path_len = data_size - hdr_size;
        if (!data->MountPointReparseBuffer.SubstituteNameLength ||
            (data->MountPointReparseBuffer.SubstituteNameOffset & 1) ||
            (data->MountPointReparseBuffer.SubstituteNameLength & 1) ||
            (data->MountPointReparseBuffer.PrintNameOffset & 1) ||
            (data->MountPointReparseBuffer.PrintNameLength & 1) ||
            (size_t)data->MountPointReparseBuffer.SubstituteNameOffset +
                data->MountPointReparseBuffer.SubstituteNameLength > path_len ||
            (size_t)data->MountPointReparseBuffer.PrintNameOffset +
                data->MountPointReparseBuffer.PrintNameLength > path_len)
        {
            set_error( STATUS_IO_REPARSE_DATA_INVALID );
            return;
        }
    }
    else if (data->ReparseTag == IO_REPARSE_TAG_SYMLINK)
    {
        size_t hdr_size = offsetof( REPARSE_DATA_BUFFER, SymbolicLinkReparseBuffer.PathBuffer );
        size_t path_len;
        if (!S_ISDIR(st.st_mode) && st.st_size > 0)
        {
            set_error( STATUS_IO_REPARSE_DATA_INVALID );
            return;
        }
        if (data_size < hdr_size)
        {
            set_error( STATUS_IO_REPARSE_DATA_INVALID );
            return;
        }
        path_len = data_size - hdr_size;
        if (!data->SymbolicLinkReparseBuffer.SubstituteNameLength ||
            (data->SymbolicLinkReparseBuffer.SubstituteNameOffset & 1) ||
            (data->SymbolicLinkReparseBuffer.SubstituteNameLength & 1) ||
            (data->SymbolicLinkReparseBuffer.PrintNameOffset & 1) ||
            (data->SymbolicLinkReparseBuffer.PrintNameLength & 1) ||
            (size_t)data->SymbolicLinkReparseBuffer.SubstituteNameOffset +
                data->SymbolicLinkReparseBuffer.SubstituteNameLength > path_len ||
            (size_t)data->SymbolicLinkReparseBuffer.PrintNameOffset +
                data->SymbolicLinkReparseBuffer.PrintNameLength > path_len)
        {
            set_error( STATUS_IO_REPARSE_DATA_INVALID );
            return;
        }
    }

    if (S_ISDIR(st.st_mode) && !(data->ReparseTag & 0x10000000) && !is_dir_empty( fd->unix_fd ))
    {
        set_error( STATUS_DIRECTORY_NOT_EMPTY );
        return;
    }

    if (xattr_fset( fd->unix_fd, XATTR_REPARSE, data, data_size ) < 0)
    {
        file_set_error();
        return;
    }

    len = strlen( fd->unix_name );
    if (fd->unix_name[len - 1] != '?')
    {
        /* we are adding a reparse point where there previously was not one;
         * move the file out of the way so open attempts will fail */
        char *old_name = fd->unix_name;
        struct fd *other;

        if (!(reparse_name = mem_alloc( len + 2 )))
        {
            xattr_fremove( fd->unix_fd, XATTR_REPARSE );
            return;
        }
        memcpy( reparse_name, old_name, len );
        strcpy( reparse_name + len, "?" );

        if (rename( old_name, reparse_name ))
        {
            int saved_errno = errno;
            xattr_fremove( fd->unix_fd, XATTR_REPARSE );
            errno = saved_errno;
            file_set_error();
            free( reparse_name );
            return;
        }
        fd->closed->unix_name = fd->unix_name = reparse_name;
        if (fd->inode)
        {
            LIST_FOR_EACH_ENTRY( other, &fd->inode->open, struct fd, inode_entry )
            {
                char *dup;
                if (other == fd || !other->unix_name || strcmp( other->unix_name, old_name )) continue;
                dup = mem_alloc( len + 2 );
                if (dup)
                {
                    memcpy( dup, reparse_name, len + 2 );
                    free( other->unix_name );
                    other->unix_name = dup;
                    if (other->closed) other->closed->unix_name = dup;
                }
            }
        }
        free( old_name );
    }
}

static void get_reparse_point( struct fd *fd, struct async *async )
{
    /* we can't just allocate get_reply_max_size() here;
     * Linux won't return any data if the size is too small */
    char buffer[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    int ret;

    if (!fd->unix_name)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }

    if (!get_reply_max_size())
    {
        set_error( STATUS_INVALID_USER_BUFFER );
        return;
    }

    if (fd->unix_fd != -1 && wine_needs_win_names_fd( fd->unix_fd ))
    {
        set_error( STATUS_NOT_A_REPARSE_POINT );
        return;
    }

    if (fd->unix_name[strlen( fd->unix_name ) - 1] != '?')
    {
        set_error( STATUS_NOT_A_REPARSE_POINT );
        return;
    }

    if (get_reply_max_size() < sizeof(REPARSE_GUID_DATA_BUFFER))
    {
        set_error( STATUS_BUFFER_TOO_SMALL );
        return;
    }

    ret = xattr_fget( fd->unix_fd, XATTR_REPARSE, buffer, sizeof(buffer) );
    if (ret >= 0)
    {
        if (ret > get_reply_max_size())
        {
            set_error( STATUS_BUFFER_OVERFLOW );
            ret = get_reply_max_size();
        }
        set_reply_data( buffer, ret );
    }
    else file_set_error();
}

static void delete_reparse_point( struct fd *fd, struct async *async )
{
    const REPARSE_DATA_BUFFER *data = get_req_data();
    char *base_name;
    size_t len;

    if (!fd->unix_name)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }

    if (!get_req_data_size())
    {
        set_error( STATUS_INVALID_BUFFER_SIZE );
        return;
    }

    if (fd->unix_fd != -1 && wine_needs_win_names_fd( fd->unix_fd ))
    {
        set_error( STATUS_NOT_A_REPARSE_POINT );
        return;
    }

    len = strlen( fd->unix_name );
    if (fd->unix_name[len - 1] != '?')
    {
        set_error( STATUS_NOT_A_REPARSE_POINT );
        return;
    }

    if (get_req_data_size() != sizeof(REPARSE_DATA_BUFFER) || data->ReparseDataLength)
    {
        set_error( STATUS_IO_REPARSE_DATA_INVALID );
        return;
    }

    if (!data->ReparseTag)
    {
        set_error( STATUS_IO_REPARSE_TAG_INVALID );
        return;
    }

    {
        char existing[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
        int ret = xattr_fget( fd->unix_fd, XATTR_REPARSE, existing, sizeof(existing) );
        if (ret >= (int)sizeof(ULONG))
        {
            ULONG existing_tag;
            memcpy( &existing_tag, existing, sizeof(existing_tag) );
            if (existing_tag != data->ReparseTag)
            {
                set_error( STATUS_IO_REPARSE_TAG_MISMATCH );
                return;
            }
        }
    }

    if (!(base_name = mem_alloc( len )))
        return;
    memcpy( base_name, fd->unix_name, len - 1 );
    base_name[len - 1] = 0;

    if (rename( fd->unix_name, base_name ) < 0)
    {
        file_set_error();
        free( base_name );
        return;
    }

    {
        char *old_name = fd->unix_name;
        struct fd *other;

        fd->closed->unix_name = fd->unix_name = base_name;
        if (fd->inode)
        {
            LIST_FOR_EACH_ENTRY( other, &fd->inode->open, struct fd, inode_entry )
            {
                char *dup;
                if (other == fd || !other->unix_name || strcmp( other->unix_name, old_name )) continue;
                dup = mem_alloc( len );
                if (dup)
                {
                    memcpy( dup, base_name, len );
                    free( other->unix_name );
                    other->unix_name = dup;
                    if (other->closed) other->closed->unix_name = dup;
                }
            }
        }
        free( old_name );
    }

    xattr_fremove( fd->unix_fd, XATTR_REPARSE );
}

/* default get_file_info() routine */
void default_fd_get_file_info( struct fd *fd, obj_handle_t handle, unsigned int info_class )
{
    switch (info_class)
    {
    case FileAccessInformation:
        {
            FILE_ACCESS_INFORMATION info;
            if (get_reply_max_size() < sizeof(info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }
            info.AccessFlags = get_handle_access( current->process, handle );
            set_reply_data( &info, sizeof(info) );
            break;
        }
    case FileModeInformation:
        {
            FILE_MODE_INFORMATION info;
            if (get_reply_max_size() < sizeof(info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }
            info.Mode = fd->options & ( FILE_WRITE_THROUGH
                                      | FILE_SEQUENTIAL_ONLY
                                      | FILE_NO_INTERMEDIATE_BUFFERING
                                      | FILE_SYNCHRONOUS_IO_ALERT
                                      | FILE_SYNCHRONOUS_IO_NONALERT );
            set_reply_data( &info, sizeof(info) );
            break;
        }
    case FileIoCompletionNotificationInformation:
        {
            FILE_IO_COMPLETION_NOTIFICATION_INFORMATION info;
            if (get_reply_max_size() < sizeof(info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }
            info.Flags = fd->comp_flags;
            set_reply_data( &info, sizeof(info) );
            break;
        }
    case WineFileUnixNameInformation:
        if (fd->unix_name)
        {
            data_size_t len = strlen( fd->unix_name );
            data_size_t data_len = offsetof( WINE_FILE_UNIX_NAME_INFORMATION, Name[len] );
            WINE_FILE_UNIX_NAME_INFORMATION *info;

            if (get_reply_max_size() < sizeof(*info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }
            if (get_reply_max_size() < data_len)
            {
                set_error( STATUS_BUFFER_OVERFLOW );
                data_len = sizeof(*info);
            }
            if (!(info = set_reply_data_size( data_len ))) break;
            info->Length = len;
            memcpy( info->Name, fd->unix_name, data_len - sizeof(*info) );
        }
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        break;
    default:
        set_error( STATUS_NOT_IMPLEMENTED );
    }
}

static void set_fd_eof( struct fd *fd, file_pos_t eof )
{
    struct stat st;

    if (!fd->inode)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }

    if (fd->unix_fd == -1)
    {
        set_error( fd->no_fd_status );
        return;
    }
    if (fstat( fd->unix_fd, &st) == -1)
    {
        file_set_error();
        return;
    }
    if (eof < st.st_size)
    {
        struct fd *fd_ptr;
        LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
        {
            if (fd_ptr->access & FILE_MAPPING_ACCESS)
            {
                set_error( STATUS_USER_MAPPED_FILE );
                return;
            }
        }
        if (ftruncate( fd->unix_fd, eof ) == -1) file_set_error();
    }
    else grow_file( fd->unix_fd, eof );
}

/* default set_file_info() routine */
void default_fd_set_file_info( struct fd *fd, struct async *async, unsigned int info_class )
{
    switch (info_class)
    {
    case FileIoCompletionNotificationInformation:
        {
            const FILE_IO_COMPLETION_NOTIFICATION_INFORMATION *info = get_req_data();

            if (get_req_data_size() < sizeof(*info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }

            if (is_fd_overlapped( fd ))
            {
                if (info->Flags & FILE_SKIP_SET_EVENT_ON_HANDLE)
                    set_fd_signaled( fd, 0 );
                /* removing flags is not allowed */
                fd->comp_flags |= info->Flags & ( FILE_SKIP_COMPLETION_PORT_ON_SUCCESS
                                                | FILE_SKIP_SET_EVENT_ON_HANDLE
                                                | FILE_SKIP_SET_USER_EVENT_ON_FAST_IO );
            }
            else set_error( STATUS_INVALID_PARAMETER );
            break;
        }

    case FileEndOfFileInformation:
        {
            const FILE_END_OF_FILE_INFORMATION *info = get_req_data();

            if (get_req_data_size() < sizeof(*info))
            {
                set_error( STATUS_INFO_LENGTH_MISMATCH );
                return;
            }

            set_fd_eof( fd, info->EndOfFile.QuadPart );
            break;
        }

    default:
        set_error( STATUS_NOT_IMPLEMENTED );
    }
}

/* default ioctl() routine */
void default_fd_ioctl( struct fd *fd, ioctl_code_t code, struct async *async )
{
    switch(code)
    {
    case FSCTL_SET_REPARSE_POINT:
        set_reparse_point( fd, async );
        break;

    case FSCTL_GET_REPARSE_POINT:
        get_reparse_point( fd, async );
        break;

    case FSCTL_DELETE_REPARSE_POINT:
        delete_reparse_point( fd, async );
        break;

    default:
        set_error( STATUS_INVALID_DEVICE_REQUEST );
    }
}

/* same as get_handle_obj but retrieve the struct fd associated to the object */
static struct fd *get_handle_fd_obj( struct process *process, obj_handle_t handle,
                                     unsigned int access )
{
    struct fd *fd = NULL;
    struct object *obj;

    if ((obj = get_handle_obj( process, handle, access, NULL )))
    {
        fd = get_obj_fd( obj );
        release_object( obj );
    }
    return fd;
}

/* set disposition for the fd */
static void set_fd_disposition( struct fd *fd, unsigned int flags )
{
    struct stat st;

    if (!fd->inode)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }

    if (fd->unix_fd == -1)
    {
        set_error( fd->no_fd_status );
        return;
    }

    if (flags & FILE_DISPOSITION_DELETE)
    {
        struct fd *fd_ptr;

        LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
        {
            if (fd_ptr->access & FILE_MAPPING_ACCESS)
            {
                set_error( STATUS_CANNOT_DELETE );
                return;
            }
        }

        if (fstat( fd->unix_fd, &st ) == -1)
        {
            file_set_error();
            return;
        }
        if (S_ISREG( st.st_mode ))  /* can't unlink files we don't have permission to write */
        {
            if (!(flags & FILE_DISPOSITION_IGNORE_READONLY_ATTRIBUTE) &&
                !(st.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)))
            {
                set_error( STATUS_CANNOT_DELETE );
                return;
            }
        }
        else if (S_ISDIR( st.st_mode ))  /* can't remove non-empty directories */
        {
            switch (is_dir_empty( fd->unix_fd ))
            {
            case -1:
                file_set_error();
                return;
            case 0:
                set_error( STATUS_DIRECTORY_NOT_EMPTY );
                return;
            }
        }
        else  /* can't unlink special files */
        {
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }
    }

    if (flags & FILE_DISPOSITION_ON_CLOSE)
        fd->options &= ~FILE_DELETE_ON_CLOSE;

    if (flags & FILE_DISPOSITION_DELETE)
    {
        set_inode_delete_pending( fd->inode, 1 );
        fd->closed->disp_flags =
            (flags & (FILE_DISPOSITION_DELETE | FILE_DISPOSITION_POSIX_SEMANTICS)) |
            ((fd->options & FILE_DELETE_ON_CLOSE) ? FILE_DISPOSITION_DELETE : 0);
    }
    else
    {
        struct fd *fd_ptr;
        struct closed_fd *closed_ptr;

        set_inode_delete_pending( fd->inode, 0 );
        LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
        {
            if (!(fd_ptr->options & FILE_DELETE_ON_CLOSE))
                fd_ptr->closed->disp_flags &= ~(FILE_DISPOSITION_DELETE | FILE_DISPOSITION_POSIX_SEMANTICS);
        }
        LIST_FOR_EACH_ENTRY( closed_ptr, &fd->inode->closed, struct closed_fd, entry )
        {
            closed_ptr->disp_flags &= ~(FILE_DISPOSITION_DELETE | FILE_DISPOSITION_POSIX_SEMANTICS);
        }
        fd->closed->disp_flags = (fd->options & FILE_DELETE_ON_CLOSE) ? FILE_DISPOSITION_DELETE : 0;
    }
}

static int dir_has_open_children( struct inode *dir_inode, const char *dir_name )
{
    struct device *device = dir_inode->device;
    size_t dir_len = strlen( dir_name );
    unsigned int i;

    for (i = 0; i < INODE_HASH_SIZE; i++)
    {
        struct inode *inode;
        LIST_FOR_EACH_ENTRY( inode, &device->inode_hash[i], struct inode, entry )
        {
            struct fd *fd_ptr;
            if (inode == dir_inode) continue;
            LIST_FOR_EACH_ENTRY( fd_ptr, &inode->open, struct fd, inode_entry )
            {
                if (fd_ptr->unix_name &&
                    !strncmp( fd_ptr->unix_name, dir_name, dir_len ) &&
                    fd_ptr->unix_name[dir_len] == '/')
                    return 1;
            }
        }
    }
    return 0;
}

/* set new name for the fd */
static void set_fd_name( struct fd *fd, struct fd *root, const char *nameptr, data_size_t len,
                         struct unicode_str nt_name, int create_link, unsigned int flags )
{
    struct inode *inode;
    struct fd *fd_ptr;
    struct stat st, st2;
    char *name, *new_unix_name;
    char collision_buf[PATH_MAX];
    unsigned int dst_fs_flags;
    const char *existing_target = NULL;
    int have_st2 = !fstat( fd->unix_fd, &st2 );
    const unsigned int replace = flags & FILE_RENAME_REPLACE_IF_EXISTS;
    const data_size_t orig_len = len;

    if (!fd->inode || !fd->unix_name)
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );
        return;
    }
    if (fd->unix_fd == -1)
    {
        set_error( fd->no_fd_status );
        return;
    }

    if (!len || ((nameptr[0] == '/') ^ !root))
    {
        set_error( STATUS_OBJECT_PATH_SYNTAX_BAD );
        return;
    }
    if (!(name = mem_alloc( len + 2 ))) return;
    memcpy( name, nameptr, len );
    if (fd->unix_name[strlen( fd->unix_name ) - 1] == '?' && name[len - 1] != '?' &&
        !(fd->inode->device ? (fd->inode->device->fs_flags & WINE_FS_WIN_NAMES)
                            : wine_needs_win_names_fd( fd->unix_fd )))
        name[len++] = '?';
    name[len] = 0;

    if (root)
    {
        char *combined_name = dup_fd_name( root, name );
        if (!combined_name)
        {
            set_error( STATUS_NO_MEMORY );
            goto failed;
        }
        free( name );
        name = combined_name;
    }

    if (root && root->inode && root->inode->device && !memchr( nameptr, '/', orig_len ))
        dst_fs_flags = root->inode->device->fs_flags;
    else
        dst_fs_flags = wine_get_fs_flags_path( name );
    if ((dst_fs_flags & WINE_FS_WIN_NAMES) && !validate_ntfs_create_name( name, 0 ))
    {
        set_error( STATUS_OBJECT_NAME_INVALID );
        goto failed;
    }

    /* when creating a hard link, source cannot be a dir */
    if (create_link && have_st2 && S_ISDIR( st2.st_mode ))
    {
        set_error( STATUS_FILE_IS_A_DIRECTORY );
        goto failed;
    }

    /* cannot rename a directory if any child inside it has an open handle */
    if (!create_link && have_st2 && S_ISDIR( st2.st_mode ) &&
        dir_has_open_children( fd->inode, fd->unix_name ))
    {
        set_error( STATUS_ACCESS_DENIED );
        goto failed;
    }

    if (!stat( name, &st ))
    {
        existing_target = name;
    }
    else if ((dst_fs_flags & WINE_FS_WIN_NAMES) && !(dst_fs_flags & WINE_FS_NOCASE) &&
             find_ntfs_case_collision( name, collision_buf, sizeof(collision_buf) ) &&
             !stat( collision_buf, &st ))
    {
        existing_target = collision_buf;
    }

    if (existing_target)
    {
        if (have_st2 && st.st_ino == st2.st_ino && st.st_dev == st2.st_dev)
        {
            if (create_link)
            {
                if (!replace) set_error( STATUS_OBJECT_NAME_COLLISION );
                free( name );
                return;
            }
            if (existing_target == name && !strcmp( fd->unix_name, name ))
            {
                free( name );
                return;
            }
            /* case-only rename on the same inode: fall through to rename() */
        }
        else
        {
            if (!replace)
            {
                set_error( STATUS_OBJECT_NAME_COLLISION );
                goto failed;
            }

            /* can't replace directories or special files */
            if (!S_ISREG( st.st_mode ))
            {
                set_error( STATUS_ACCESS_DENIED );
                goto failed;
            }

            /* read-only files cannot be replaced */
            if (!(st.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)) &&
                !(flags & FILE_RENAME_IGNORE_READONLY_ATTRIBUTE))
            {
                set_error( STATUS_ACCESS_DENIED );
                goto failed;
            }

            /* can't replace an opened file */
            if ((inode = get_inode( st.st_dev, st.st_ino, -1 )))
            {
                int is_empty = list_empty( &inode->open );
                release_object( inode );
                if (!is_empty)
                {
                    set_error( STATUS_ACCESS_DENIED );
                    goto failed;
                }
            }

            /* link() expects that the target doesn't exist;
             * rename() cannot replace files with directories, and on case-sensitive NTFS
             * must unlink a case-colliding target so two case-variants never coexist */
            if (create_link || existing_target != name || (have_st2 && S_ISDIR( st2.st_mode )))
            {
                if (unlink( existing_target ))
                {
                    file_set_error();
                    goto failed;
                }
            }
        }
    }

    if (create_link)
    {
        if (link( fd->unix_name, name ))
            file_set_error();
        free( name );
        return;
    }

    if (rename( fd->unix_name, name ))
    {
        file_set_error();
        goto failed;
    }

    if (is_file_executable( fd->unix_name ) != is_file_executable( name ) && !fstat( fd->unix_fd, &st ))
    {
        if (is_file_executable( name ))
            /* set executable bit where read bit is set */
            st.st_mode |= (st.st_mode & 0444) >> 2;
        else
            st.st_mode &= ~0111;
        fchmod( fd->unix_fd, st.st_mode );
    }

    new_unix_name = realpath( name, NULL );
    free( name );
    if (!new_unix_name)
    {
        set_error( STATUS_NO_MEMORY );
        return;
    }

    {
        char *old_unix_name = fd->unix_name;
        LIST_FOR_EACH_ENTRY( fd_ptr, &fd->inode->open, struct fd, inode_entry )
        {
            char *dup_u;
            WCHAR *dup_nt;
            data_size_t dup_ntlen;

            if (fd_ptr == fd) continue;
            if (!fd_ptr->unix_name || !old_unix_name || strcmp( fd_ptr->unix_name, old_unix_name )) continue;
            dup_u = strdup( new_unix_name );
            if (!dup_u) continue;
            dup_nt = dup_nt_name( root, nt_name, &dup_ntlen );
            free( fd_ptr->nt_name );
            fd_ptr->nt_name = dup_nt;
            fd_ptr->nt_namelen = dup_nt ? dup_ntlen : 0;
            free( fd_ptr->unix_name );
            fd_ptr->closed->unix_name = fd_ptr->unix_name = dup_u;
        }
        {
            WCHAR *dup_nt;
            data_size_t dup_ntlen;
            dup_nt = dup_nt_name( root, nt_name, &dup_ntlen );
            free( fd->nt_name );
            fd->nt_name = dup_nt;
            fd->nt_namelen = dup_nt ? dup_ntlen : 0;
            free( old_unix_name );
            fd->closed->unix_name = fd->unix_name = new_unix_name;
        }
    }
    return;

failed:
    free( name );
}

struct completion *fd_get_completion( struct fd *fd, apc_param_t *p_key )
{
    *p_key = fd->comp_key;
    return fd->completion ? (struct completion *)grab_object( fd->completion ) : NULL;
}

void fd_copy_completion( struct fd *src, struct fd *dst )
{
    assert( !dst->completion );
    dst->completion = fd_get_completion( src, &dst->comp_key );
    dst->comp_flags = src->comp_flags;
}

/* flush a file buffers */
DECL_HANDLER(flush)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->async.handle, 0 );
    struct async *async;

    if (!fd) return;

    if (is_named_pipe_fd( fd ) && !(get_handle_access( current->process, req->async.handle ) & FILE_WRITE_DATA))
    {
        set_error( STATUS_ACCESS_DENIED );
        release_object( fd );
        return;
    }

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->flush) fd->fd_ops->flush( fd, async );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->event = async_handoff( async, NULL, 1 );
        release_object( async );
    }
    release_object( fd );
}

/* query file info */
DECL_HANDLER(get_file_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, 0 );

    if (fd)
    {
        if (fd->fd_ops->get_file_info) fd->fd_ops->get_file_info( fd, req->handle, req->info_class );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        release_object( fd );
    }
}

static unsigned int get_set_info_class_access( unsigned int class )
{
    switch (class)
    {
        case FilePipeInformation: return FILE_WRITE_ATTRIBUTES;
        default: return 0;
    }
}

/* set file info */
DECL_HANDLER(set_file_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, get_set_info_class_access( req->info_class ));
    struct async *async;

    if (!fd) return;

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->set_file_info) fd->fd_ops->set_file_info( fd, async, req->info_class );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->wait = async_handoff( async, NULL, 1 );
        release_object( async );
    }
    release_object( fd );
}

/* query volume info */
DECL_HANDLER(get_volume_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, 0 );
    struct async *async;

    if (!fd) return;

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->get_volume_info) fd->fd_ops->get_volume_info( fd, async, req->info_class );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->wait = async_handoff( async, NULL, 1 );
        release_object( async );
    }
    release_object( fd );
}

/* open a file object */
DECL_HANDLER(open_file_object)
{
    struct object *obj, *result;
    struct object_params params = { .name = get_req_unicode_str(), .attr = req->attributes };
    struct fd *fd;
    struct async *async;

    if (req->rootdir && !(params.root = get_handle_obj( current->process, req->rootdir, 0, NULL ))) return;

    obj = open_named_object( &params );
    if (params.root) release_object( params.root );
    if (!obj) return;

    if (!obj->ops->open_file) set_error( STATUS_OBJECT_TYPE_MISMATCH );
    else if ((result = obj->ops->open_file( obj, req->access, req->sharing, req->options )))
    {
        struct async_data async_data = {.user = req->async_user};

        reply->handle = alloc_handle( current->process, result, req->access, req->attributes );
        async_data.handle = reply->handle;

        if (reply->handle && (fd = get_obj_fd( result )))
        {
            if (fd->fd_ops->create && (async = create_request_async( fd, &async_data, 1 )))
            {
                fd->fd_ops->create( fd, async, req->access, req->sharing, req->options );
                reply->wait = async_handoff( async, NULL, 1 );
                release_object( async );
            }
            release_object( fd );
        }

        release_object( result );
    }
    release_object( obj );
}

/* get the Unix name from a file handle */
DECL_HANDLER(get_handle_unix_name)
{
    struct fd *fd;

    if ((fd = get_handle_fd_obj( current->process, req->handle, 0 )))
    {
        if (fd->unix_name)
        {
            data_size_t name_len = strlen( fd->unix_name );
            reply->name_len = name_len;
            if (name_len <= get_reply_max_size()) set_reply_data( fd->unix_name, name_len );
            else set_error( STATUS_BUFFER_OVERFLOW );
        }
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        release_object( fd );
    }
}

/* get a Unix fd to access a file */
DECL_HANDLER(get_handle_fd)
{
    struct fd *fd;

    if ((fd = get_handle_fd_obj( current->process, req->handle, 0 )))
    {
        int unix_fd = get_unix_fd( fd );
        reply->cacheable = fd->cacheable;
        if (unix_fd != -1)
        {
            reply->type = fd->fd_ops->get_fd_type( fd );
            reply->options = fd->options;
            reply->access = get_handle_access( current->process, req->handle );
            send_client_fd( current->process, unix_fd, req->handle );
        }
        release_object( fd );
    }
}

/* get a mach_port_t associated with an object */
DECL_HANDLER(get_handle_mach_port)
{
    struct object *obj;
    mach_port_t port;

    if ((obj = get_handle_obj( current->process, req->handle, 0, NULL )))
    {
        if ((port = get_obj_mach_port( obj )))
        {
            reply->access = get_handle_access( current->process, req->handle );
            send_client_mach_port( current->process, port, req->handle );
        }
        release_object( obj );
    }
}

/* perform a read on a file object */
DECL_HANDLER(read)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->async.handle, FILE_READ_DATA );
    struct async *async;

    if (!fd) return;

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->read) fd->fd_ops->read( fd, async, req->pos );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->wait = async_handoff( async, NULL, 0 );
        reply->options = fd->options;
        release_object( async );
    }
    release_object( fd );
}

/* perform a write on a file object */
DECL_HANDLER(write)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->async.handle, FILE_WRITE_DATA );
    struct async *async;

    if (!fd) return;

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->write) fd->fd_ops->write( fd, async, req->pos );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->wait = async_handoff( async, &reply->size, 0 );
        reply->options = fd->options;
        release_object( async );
    }
    release_object( fd );
}

/* perform an ioctl on a file */
DECL_HANDLER(ioctl)
{
    unsigned int access = (req->code >> 14) & (FILE_READ_DATA|FILE_WRITE_DATA);
    struct fd *fd = get_handle_fd_obj( current->process, req->async.handle, access );
    struct async *async;

    if (!fd) return;

    if ((async = create_request_async( fd, &req->async, 0 )))
    {
        if (fd->fd_ops->ioctl) fd->fd_ops->ioctl( fd, req->code, async );
        else set_error( STATUS_OBJECT_TYPE_MISMATCH );
        reply->wait = async_handoff( async, NULL, 0 );
        reply->options = fd->options;
        release_object( async );
    }
    release_object( fd );
}

/* create / reschedule an async I/O */
DECL_HANDLER(register_async)
{
    unsigned int access;
    struct async *async;
    struct fd *fd;

    switch(req->type)
    {
    case ASYNC_TYPE_READ:
        access = FILE_READ_DATA;
        break;
    case ASYNC_TYPE_WRITE:
        access = FILE_WRITE_DATA;
        break;
    default:
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    if ((fd = get_handle_fd_obj( current->process, req->async.handle, access )))
    {
        if (!fd->fd_ops->queue_async) set_error( STATUS_OBJECT_TYPE_MISMATCH );
        else if (get_unix_fd( fd ) != -1 && (async = create_async( fd, current, &req->async, NULL )))
        {
            fd->fd_ops->queue_async( fd, async, req->type, req->count );
            release_object( async );
        }
        release_object( fd );
    }
}

/* attach completion object to a fd */
DECL_HANDLER(set_completion_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, 0 );

    if (fd)
    {
        if (!is_fd_overlapped( fd ))
            set_error( STATUS_INVALID_PARAMETER );
        else if (req->replace)
        {
            if (!list_empty( &fd->read_q.queue ) || !list_empty( &fd->write_q.queue ) ||
                !list_empty( &fd->wait_q.queue ))
            {
                set_error( STATUS_INVALID_PARAMETER );
            }
            else if (req->chandle)
            {
                struct completion *comp = get_completion_obj( current->process, req->chandle, IO_COMPLETION_MODIFY_STATE );
                if (comp)
                {
                    if (fd->completion) release_object( fd->completion );
                    fd->completion = comp;
                    fd->comp_key = req->ckey;
                    set_fd_signaled( fd, 1 );
                }
            }
            else
            {
                if (fd->completion) release_object( fd->completion );
                fd->completion = NULL;
                fd->comp_key = 0;
            }
        }
        else if (!fd->completion)
        {
            fd->completion = get_completion_obj( current->process, req->chandle, IO_COMPLETION_MODIFY_STATE );
            fd->comp_key = req->ckey;
            set_fd_signaled( fd, 1 );
        }
        else set_error( STATUS_INVALID_PARAMETER );
        release_object( fd );
    }
}

/* get fd access/options/delete_pending metadata */
DECL_HANDLER(get_fd_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, 0 );
    if (fd)
    {
        reply->access = get_handle_access( current->process, req->handle );
        reply->options = fd->options;
        reply->delete_pending = fd->inode ? fd->inode->delete_pending : 0;
        release_object( fd );
    }
}

/* set fd mode options */
DECL_HANDLER(set_fd_mode)
{
    const unsigned int allowed = FILE_WRITE_THROUGH | FILE_SEQUENTIAL_ONLY |
                                 FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT;
    struct fd *fd;

    if ((req->options & ~allowed) ||
        (req->options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) ==
        (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }

    if ((fd = get_handle_fd_obj( current->process, req->handle, 0 )))
    {
        unsigned int access = get_handle_access( current->process, req->handle );
        if ((req->options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) &&
            !(access & SYNCHRONIZE))
        {
            set_error( STATUS_INVALID_PARAMETER );
        }
        else
        {
            fd->options = (fd->options & ~allowed) | req->options;
        }
        release_object( fd );
    }
}

/* push new completion msg into a completion queue attached to the fd */
DECL_HANDLER(add_fd_completion)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, 0 );
    if (fd)
    {
        if (fd->completion && (req->async || !(fd->comp_flags & FILE_SKIP_COMPLETION_PORT_ON_SUCCESS)))
            add_completion( fd->completion, fd->comp_key, req->cvalue, req->status, req->information );
        release_object( fd );
    }
}

/* set fd disposition information */
DECL_HANDLER(set_fd_disp_info)
{
    struct fd *fd = get_handle_fd_obj( current->process, req->handle, DELETE );
    if (fd)
    {
        set_fd_disposition( fd, req->flags );
        release_object( fd );
    }
}

/* set fd name information */
DECL_HANDLER(set_fd_name_info)
{
    struct fd *fd, *root_fd = NULL;
    struct unicode_str nt_name;

    if (req->namelen > get_req_data_size())
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }
    nt_name.str = get_req_data();
    nt_name.len = (req->namelen / sizeof(WCHAR)) * sizeof(WCHAR);

    if (req->rootdir)
    {
        struct dir *root;

        if (!(root = get_dir_obj( current->process, req->rootdir, 0 ))) return;
        root_fd = get_obj_fd( (struct object *)root );
        release_object( root );
        if (!root_fd) return;
    }

    if ((fd = get_handle_fd_obj( current->process, req->handle, req->link ? 0 : DELETE )))
    {
        set_fd_name( fd, root_fd, (const char *)get_req_data() + req->namelen,
                     get_req_data_size() - req->namelen, nt_name, req->link, req->flags );
        release_object( fd );
    }
    if (root_fd) release_object( root_fd );
}

DECL_HANDLER(unmount_device)
{
    unmount_device( req->dev );
}
