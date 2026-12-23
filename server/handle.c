/*
 * Server-side handle management
 *
 * Copyright (C) 1998 Alexandre Julliard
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
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"

#include "handle.h"
#include "process.h"
#include "thread.h"
#include "security.h"
#include "request.h"

struct handle_entry
{
    struct object *ptr;       /* object */
    unsigned int   access;    /* access rights (or next free index if !ptr) */
    int            prev_free; /* previous free index in freelist (if !ptr) */
};

struct handle_table
{
    struct object        obj;         /* object header */
    struct process      *process;     /* process owning this table */
    int                  count;       /* number of allocated entries */
    int                  last;        /* last used entry */
    int                  free;        /* head of intrusive free list (-1 if empty) */
    struct handle_entry *entries;     /* handle entries */
};

static struct handle_table *global_table;

/* reserved handle access rights */
#define RESERVED_SHIFT         26
#define RESERVED_INHERIT       (HANDLE_FLAG_INHERIT << RESERVED_SHIFT)
#define RESERVED_CLOSE_PROTECT (HANDLE_FLAG_PROTECT_FROM_CLOSE << RESERVED_SHIFT)
#define RESERVED_ALL           (RESERVED_INHERIT | RESERVED_CLOSE_PROTECT)

#define MIN_HANDLE_ENTRIES  32
#define MAX_HANDLE_ENTRIES  0x00ffffff


/* handle to table index conversion */

/* handles are a multiple of 4 under NT; handle 0 is not used */
static inline obj_handle_t index_to_handle( int index )
{
    return (obj_handle_t)((index + 1) << 2);
}
static inline int handle_to_index( obj_handle_t handle )
{
    return (handle >> 2) - 1;
}

/* global handle conversion */

#define HANDLE_OBFUSCATOR 0x544a4def

static inline int handle_is_global( obj_handle_t handle)
{
    return (handle ^ HANDLE_OBFUSCATOR) <= (MAX_HANDLE_ENTRIES << 2);
}
static inline obj_handle_t handle_local_to_global( obj_handle_t handle )
{
    if (!handle) return 0;
    return handle ^ HANDLE_OBFUSCATOR;
}
static inline obj_handle_t handle_global_to_local( obj_handle_t handle )
{
    return handle ^ HANDLE_OBFUSCATOR;
}

/* grab an object and increment its handle count */
static struct object *grab_object_for_handle( struct object *obj )
{
    obj->handle_count++;
    obj->ops->type->handle_count++;
    obj->ops->type->handle_max = max( obj->ops->type->handle_max, obj->ops->type->handle_count );
    return grab_object( obj );
}

/* release an object and decrement its handle count */
static void release_object_from_handle( struct object *obj )
{
    assert( obj->handle_count );
    obj->ops->type->handle_count--;
    obj->handle_count--;
    release_object( obj );
}

static void handle_table_dump( struct object *obj, int verbose );
static void handle_table_destroy( struct object *obj );

static const struct object_ops handle_table_ops =
{
    .size    = sizeof(struct handle_table),
    .type    = &no_type,
    .dump    = handle_table_dump,
    .destroy = handle_table_destroy,
};

/* dump a handle table */
static void handle_table_dump( struct object *obj, int verbose )
{
    int i;
    struct handle_table *table = (struct handle_table *)obj;
    struct handle_entry *entry;

    assert( obj->ops == &handle_table_ops );

    fprintf( stderr, "Handle table last=%d count=%d process=%p\n",
             table->last, table->count, table->process );
    if (!verbose) return;
    entry = table->entries;
    for (i = 0; i <= table->last; i++, entry++)
    {
        if (!entry->ptr) continue;
        fprintf( stderr, "    %04x: %p %08x ",
                 index_to_handle(i), entry->ptr, entry->access );
        dump_object_name( entry->ptr );
        entry->ptr->ops->dump( entry->ptr, 0 );
    }
}

/* destroy a handle table */
static void handle_table_destroy( struct object *obj )
{
    int i;
    struct handle_table *table = (struct handle_table *)obj;
    struct handle_entry *entry;

    assert( obj->ops == &handle_table_ops );

    for (i = 0, entry = table->entries; i <= table->last; i++, entry++)
    {
        struct object *obj = entry->ptr;
        entry->ptr = NULL;
        if (obj)
        {
            if (table->process && obj->ops->close_handle)
                obj->ops->close_handle( obj, table->process, index_to_handle(i) );
            release_object_from_handle( obj );
        }
    }
    free( table->entries );
}

/* close all the process handles and free the handle table */
void close_process_handles( struct process *process )
{
    struct handle_table *table = process->handles;

    process->handles = NULL;
    if (table) release_object( table );
}

/* push a free slot index (< table->last) onto the intrusive doubly-linked freelist */
static inline void freelist_push( struct handle_table *table, int index )
{
    struct handle_entry *entry = table->entries + index;
    int head = table->free;

    entry->access    = (unsigned int)head;
    entry->prev_free = -1;
    if (head != -1) table->entries[head].prev_free = index;
    table->free = index;
}

/* remove a free slot index from the intrusive doubly-linked freelist */
static inline void freelist_remove( struct handle_table *table, int index )
{
    struct handle_entry *entry = table->entries + index;
    int prev = entry->prev_free;
    int next = (int)entry->access;

    if (prev != -1) table->entries[prev].access = (unsigned int)next;
    else table->free = next;
    if (next != -1) table->entries[next].prev_free = prev;
}

/* allocate a new handle table */
struct handle_table *alloc_handle_table( struct process *process, int count )
{
    struct handle_table *table;

    if (count < MIN_HANDLE_ENTRIES) count = MIN_HANDLE_ENTRIES;
    if (!(table = alloc_object( &handle_table_ops )))
        return NULL;
    table->process = process;
    table->count   = count;
    table->last    = -1;
    table->free    = -1;
    if ((table->entries = mem_alloc( count * sizeof(*table->entries) ))) return table;
    release_object( table );
    return NULL;
}

/* grow a handle table */
static int grow_handle_table( struct handle_table *table )
{
    struct handle_entry *new_entries;
    int count = min( table->count * 2, MAX_HANDLE_ENTRIES );

    if (count == table->count ||
        !(new_entries = realloc( table->entries, count * sizeof(struct handle_entry) )))
    {
        set_error( STATUS_INSUFFICIENT_RESOURCES );
        return 0;
    }
    table->entries = new_entries;
    table->count   = count;
    return 1;
}

/* allocate the first free entry in the handle table */
static obj_handle_t alloc_entry( struct handle_table *table, void *obj, unsigned int access )
{
    struct handle_entry *entry;
    int i;

    if (table->free != -1)
    {
        i = table->free;
        freelist_remove( table, i );
        entry = table->entries + i;
    }
    else
    {
        i = table->last + 1;
        if (i >= table->count)
        {
            if (!grow_handle_table( table )) return 0;
        }
        table->last = i;
        entry = table->entries + i;
    }
    entry->ptr    = grab_object_for_handle( obj );
    entry->access = access;
    return index_to_handle(i);
}

/* allocate a handle for an object, incrementing its refcount */
static obj_handle_t alloc_handle_entry( struct process *process, void *ptr,
                                        unsigned int access, unsigned int attr )
{
    struct object *obj = ptr;

    assert( !(access & RESERVED_ALL) );
    if (attr & OBJ_INHERIT) access |= RESERVED_INHERIT;
    if (!process->handles)
    {
        set_error( STATUS_PROCESS_IS_TERMINATING );
        return 0;
    }
    return alloc_entry( process->handles, obj, access );
}

/* allocate a handle for an object, incrementing its refcount */
/* return the handle, or 0 on error */
obj_handle_t alloc_handle_no_access_check( struct process *process, void *ptr, unsigned int access, unsigned int attr )
{
    struct object *obj = ptr;
    if (access & MAXIMUM_ALLOWED) access = GENERIC_ALL;
    access = map_obj_access( obj, access ) & ~RESERVED_ALL;
    return alloc_handle_entry( process, ptr, access, attr );
}

/* allocate a handle for an object, checking the dacl allows the process to */
/* access it and incrementing its refcount */
/* return the handle, or 0 on error */
obj_handle_t alloc_handle( struct process *process, void *ptr, unsigned int access, unsigned int attr )
{
    struct object *obj = ptr;

    if (!(access = map_obj_access( obj, access ) & ~RESERVED_ALL))
    {
        set_error( STATUS_ACCESS_DENIED );
        return 0;
    }
    if (!check_object_access( NULL, obj, &access )) return 0;
    return alloc_handle_entry( process, ptr, access, attr );
}

/* allocate a global handle for an object, incrementing its refcount */
/* return the handle, or 0 on error */
static obj_handle_t alloc_global_handle_no_access_check( void *obj, unsigned int access )
{
    if (!global_table)
    {
        if (!(global_table = alloc_handle_table( NULL, 0 )))
            return 0;
        make_object_permanent( &global_table->obj );
    }
    return handle_local_to_global( alloc_entry( global_table, obj, access ));
}

/* allocate a global handle for an object, checking the dacl allows the */
/* process to access it and incrementing its refcount and incrementing its refcount */
/* return the handle, or 0 on error */
static obj_handle_t alloc_global_handle( void *obj, unsigned int access )
{
    if (access && !check_object_access( NULL, obj, &access )) return 0;
    return alloc_global_handle_no_access_check( obj, access );
}

/* return a handle entry, or NULL if the handle is invalid */
static struct handle_entry *get_handle( struct process *process, obj_handle_t handle )
{
    struct handle_table *table = process->handles;
    struct handle_entry *entry;
    int index;

    if (handle_is_global(handle))
    {
        handle = handle_global_to_local(handle);
        table = global_table;
    }
    if (!table) return NULL;
    index = handle_to_index( handle );
    if (index < 0) return NULL;
    if (index > table->last) return NULL;
    entry = table->entries + index;
    if (!entry->ptr) return NULL;
    return entry;
}

/* attempt to shrink a table */
static void shrink_handle_table( struct handle_table *table )
{
    struct handle_entry *new_entries;
    int count = table->count;

    while (table->last >= 0 && !table->entries[table->last].ptr)
    {
        freelist_remove( table, table->last );
        table->last--;
    }
    if (table->last >= count / 4) return;  /* no need to shrink */
    if (count < MIN_HANDLE_ENTRIES * 2) return;  /* too small to shrink */
    count /= 2;
    if (!(new_entries = realloc( table->entries, count * sizeof(*new_entries) ))) return;
    table->count   = count;
    table->entries = new_entries;
}

static void inherit_handle( struct process *parent, const obj_handle_t handle, struct handle_table *table )
{
    struct handle_entry *dst, *src;
    int index;

    dst = table->entries;

    src = get_handle( parent, handle );
    if (!src || !(src->access & RESERVED_INHERIT)) return;
    index = handle_to_index( handle );
    if (dst[index].ptr) return;
    grab_object_for_handle( src->ptr );
    dst[index] = *src;
    table->last = max( table->last, index );
}

/* copy the handle table of the parent process */
/* return 1 if OK, 0 on error */
struct handle_table *copy_handle_table( struct process *process, struct process *parent,
                                        const obj_handle_t *handles, unsigned int handle_count,
                                        const obj_handle_t *std_handles )
{
    struct handle_table *parent_table = parent->handles;
    struct handle_table *table;
    int i;

    assert( parent_table );
    assert( parent_table->obj.ops == &handle_table_ops );

    if (!(table = alloc_handle_table( process, parent_table->count )))
        return NULL;

    if (handles)
    {
        memset( table->entries, 0, parent_table->count * sizeof(*table->entries) );

        for (i = 0; i < handle_count; i++)
        {
            inherit_handle( parent, handles[i], table );
        }

        for (i = 0; i < 3; i++)
        {
            inherit_handle( parent, std_handles[i], table );
        }
    }
    else
    {
        if ((table->last = parent_table->last) >= 0)
        {
            struct handle_entry *ptr = table->entries;
            memcpy( ptr, parent_table->entries, (table->last + 1) * sizeof(struct handle_entry) );
            for (i = 0; i <= table->last; i++, ptr++)
            {
                if (!ptr->ptr) continue;
                if (ptr->access & RESERVED_INHERIT) grab_object_for_handle( ptr->ptr );
                else ptr->ptr = NULL; /* don't inherit this entry */
            }
        }
    }
    /* trim trailing empty slots and build the freelist for holes below table->last */
    while (table->last >= 0 && !table->entries[table->last].ptr)
        table->last--;
    for (i = table->last - 1; i >= 0; i--)
    {
        if (!table->entries[i].ptr) freelist_push( table, i );
    }
    /* attempt to shrink the table */
    shrink_handle_table( table );
    return table;
}

/* close a handle and decrement the refcount of the associated object */
unsigned int close_handle( struct process *process, obj_handle_t handle )
{
    struct handle_table *table;
    struct handle_entry *entry;
    struct object *obj;
    int index = handle_to_index( handle );

    if (!(entry = get_handle( process, handle ))) return STATUS_INVALID_HANDLE;
    if (entry->access & RESERVED_CLOSE_PROTECT) return STATUS_HANDLE_NOT_CLOSABLE;
    obj = entry->ptr;
    if (obj->ops->close_handle && !obj->ops->close_handle( obj, process, handle ))
        return STATUS_HANDLE_NOT_CLOSABLE;

    if (handle_is_global(handle))
    {
        table = global_table;
        index = handle_to_index( handle_global_to_local( handle ) );
    }
    else
    {
        table = process->handles;
    }
    table->entries[index].ptr = NULL;
    if (index == table->last)
    {
        table->last--;
        shrink_handle_table( table );
    }
    else
    {
        freelist_push( table, index );
    }
    release_object_from_handle( obj );
    return STATUS_SUCCESS;
}

/* retrieve the object corresponding to one of the magic pseudo-handles */
static inline struct object *get_magic_handle( struct process *process, obj_handle_t handle )
{
    if (!current || process != current->process) return NULL;
    switch(handle)
    {
        case 0xfffffffa:  /* current thread impersonation token pseudo-handle */
            return (struct object *)thread_get_impersonation_token( current );
        case 0xfffffffb:  /* current thread token pseudo-handle */
            return (struct object *)current->token;
        case 0xfffffffc:  /* current process token pseudo-handle */
            return (struct object *)current->process->token;
        case 0xfffffffe:  /* current thread pseudo-handle */
            return &current->obj;
        case 0x7fffffff:  /* current process pseudo-handle */
        case 0xffffffff:  /* current process pseudo-handle */
            return (struct object *)current->process;
        default:
            return NULL;
    }
}

/* retrieve the object corresponding to a handle, incrementing its refcount */
struct object *get_handle_obj( struct process *process, obj_handle_t handle,
                               unsigned int access, const struct object_ops *ops )
{
    struct handle_entry *entry;
    struct object *obj;

    if (!(obj = get_magic_handle( process, handle )))
    {
        if (current && process == current->process && handle == 0xfffffffb &&
            (!ops || ops->type == &token_type))
        {
            set_error( STATUS_NO_TOKEN );
            return NULL;
        }
        if (!(entry = get_handle( process, handle )))
        {
            set_error( STATUS_INVALID_HANDLE );
            return NULL;
        }
        obj = entry->ptr;
        if (ops && (obj->ops != ops))
        {
            set_error( STATUS_OBJECT_TYPE_MISMATCH );  /* not the right type */
            return NULL;
        }
        if ((entry->access & access) != access)
        {
            set_error( STATUS_ACCESS_DENIED );
            return NULL;
        }
    }
    else if (ops && (obj->ops != ops))
    {
        set_error( STATUS_OBJECT_TYPE_MISMATCH );  /* not the right type */
        return NULL;
    }
    return grab_object( obj );
}

/* retrieve the access rights of a given handle */
unsigned int get_handle_access( struct process *process, obj_handle_t handle )
{
    struct handle_entry *entry;

    if (get_magic_handle( process, handle )) return ~RESERVED_ALL;  /* magic handles have all access rights */
    if (!(entry = get_handle( process, handle ))) return 0;
    return entry->access & ~RESERVED_ALL;
}

/* find the first inherited handle of the given type */
/* this is needed for window stations and desktops (don't ask...) */
obj_handle_t find_inherited_handle( struct process *process, const struct object_ops *ops )
{
    struct handle_table *table = process->handles;
    struct handle_entry *ptr;
    int i;

    if (!table) return 0;

    for (i = 0, ptr = table->entries; i <= table->last; i++, ptr++)
    {
        if (!ptr->ptr) continue;
        if (ptr->ptr->ops != ops) continue;
        if (ptr->access & RESERVED_INHERIT) return index_to_handle(i);
    }
    return 0;
}

/* return number of open handles to the object in the process */
unsigned int get_obj_handle_count( struct process *process, const struct object *obj )
{
    struct handle_table *table = process->handles;
    struct handle_entry *ptr;
    unsigned int count = 0;
    int i;

    if (!table) return 0;

    for (i = 0, ptr = table->entries; i <= table->last; i++, ptr++)
        if (ptr->ptr == obj) ++count;
    return count;
}

/* get/set the handle reserved flags */
/* return the old flags (or -1 on error) */
static int set_handle_flags( struct process *process, obj_handle_t handle,
                             unsigned int mask, unsigned int flags )
{
    struct handle_entry *entry;
    unsigned int old_access;

    if (get_magic_handle( process, handle ))
    {
        /* we can retrieve but not set info for magic handles */
        if (mask) set_error( STATUS_ACCESS_DENIED );
        return 0;
    }
    if (!(entry = get_handle( process, handle )))
    {
        set_error( mask ? STATUS_ACCESS_DENIED : STATUS_INVALID_HANDLE );
        return -1;
    }
    old_access = entry->access;
    mask  = (mask << RESERVED_SHIFT) & RESERVED_ALL;
    flags = (flags << RESERVED_SHIFT) & mask;
    entry->access = (entry->access & ~mask) | flags;
    return (old_access & RESERVED_ALL) >> RESERVED_SHIFT;
}

/* duplicate a handle */
obj_handle_t duplicate_handle( struct process *src, obj_handle_t src_handle, struct process *dst,
                               unsigned int access, unsigned int attr, unsigned int options )
{
    obj_handle_t res;
    struct handle_entry *entry;
    unsigned int src_access, src_flags;
    struct object *obj;

    if (!(options & DUPLICATE_SAME_ACCESS) && (access & 0x0ce00000))
    {
        set_error( STATUS_ACCESS_DENIED );
        return 0;
    }

    if (current && src == current->process && src_handle == 0xfffffffb && !current->token)
    {
        set_error( STATUS_NO_TOKEN );
        return 0;
    }

    if (!(obj = get_handle_obj( src, src_handle, 0, NULL ))) return 0;
    if ((entry = get_handle( src, src_handle )))
        src_access = entry->access;
    else  /* pseudo-handle, give it full access */
        src_access = map_obj_access( obj, GENERIC_ALL );
    src_flags = (src_access & RESERVED_ALL) >> RESERVED_SHIFT;
    src_access &= ~RESERVED_ALL;

    if (options & DUPLICATE_SAME_ACCESS)
        access = src_access;
    else
        access = map_obj_access( obj, access ) & ~RESERVED_ALL;

    /* asking for the more access rights than src_access? */
    if (access & ~src_access)
    {
        if ((current->token && !check_object_access( current->token, obj, &access )) ||
            (dst && !check_object_access( dst->token, obj, &access )))
        {
            release_object( obj );
            return 0;
        }

        if (options & DUPLICATE_MAKE_GLOBAL)
            res = alloc_global_handle( obj, access );
        else if ((options & DUPLICATE_CLOSE_SOURCE) && src == dst &&
                 entry && !(entry->access & RESERVED_CLOSE_PROTECT))
        {
            if (attr & OBJ_INHERIT) access |= RESERVED_INHERIT;
            if (attr & OBJ_PROTECT_CLOSE) access |= RESERVED_CLOSE_PROTECT;
            entry->access = access;
            res = src_handle;
        }
        else
            res = alloc_handle_no_access_check( dst, obj, access, attr );
    }
    else
    {
        if (options & DUPLICATE_MAKE_GLOBAL)
            res = alloc_global_handle_no_access_check( obj, access );
        else if ((options & DUPLICATE_CLOSE_SOURCE) && src == dst &&
                 entry && !(entry->access & RESERVED_CLOSE_PROTECT))
        {
            if (attr & OBJ_INHERIT) access |= RESERVED_INHERIT;
            if (attr & OBJ_PROTECT_CLOSE) access |= RESERVED_CLOSE_PROTECT;
            entry->access = access;
            res = src_handle;
        }
        else
            res = alloc_handle_entry( dst, obj, access, attr );
    }

    if (res && dst)
    {
        if (options & DUPLICATE_SAME_ATTRIBUTES)
            set_handle_flags( dst, res, ~0u, src_flags );
        else if (attr & OBJ_PROTECT_CLOSE)
            set_handle_flags( dst, res, HANDLE_FLAG_PROTECT_FROM_CLOSE, HANDLE_FLAG_PROTECT_FROM_CLOSE );
    }

    release_object( obj );
    return res;
}

/* open a new handle to an existing object */
obj_handle_t open_object( struct process *process, obj_handle_t parent, unsigned int access,
                          const struct object_ops *ops, struct unicode_str name,
                          unsigned int attributes )
{
    obj_handle_t handle = 0;
    struct object *obj;
    struct object_params params = { .ops = ops, .name = name, .attr = attributes };

    if (parent)
    {
        if (name.len)
            params.root = get_directory_obj( process, parent );
        else  /* opening the object itself can work for non-directories too */
            params.root = get_handle_obj( process, parent, 0, NULL );
        if (!params.root) return 0;
    }

    if ((obj = open_named_object( &params )))
    {
        handle = alloc_handle( process, obj, access, attributes );
        release_object( obj );
    }
    if (params.root) release_object( params.root );
    return handle;
}

/* return the size of the handle table of a given process */
unsigned int get_handle_table_count( struct process *process )
{
    if (!process->handles) return 0;
    return process->handles->count;
}

/* close a handle */
DECL_HANDLER(close_handle)
{
    unsigned int err = close_handle( current->process, req->handle );
    set_error( err );
}

/* set a handle information */
DECL_HANDLER(set_handle_info)
{
    reply->old_flags = set_handle_flags( current->process, req->handle, req->mask, req->flags );
}

/* duplicate a handle */
DECL_HANDLER(dup_handle)
{
    struct process *src, *dst = NULL;
    unsigned int options = req->options & (DUPLICATE_CLOSE_SOURCE | DUPLICATE_SAME_ACCESS |
                                           DUPLICATE_SAME_ATTRIBUTES | DUPLICATE_MAKE_GLOBAL);

    reply->handle = 0;
    if (!(src = get_process_from_handle( req->src_process, PROCESS_DUP_HANDLE ))) return;

    if (options & DUPLICATE_MAKE_GLOBAL)
    {
        if (!(options & DUPLICATE_SAME_ACCESS) && (req->access & 0x0ce00000))
        {
            set_error( STATUS_ACCESS_DENIED );
            release_object( src );
            return;
        }
        reply->handle = duplicate_handle( src, req->src_handle, NULL,
                                          req->access, req->attributes, options );
    }
    else if (!req->dst_process)
    {
        if (options & DUPLICATE_CLOSE_SOURCE)
        {
            if (!get_magic_handle( src, req->src_handle ))
            {
                unsigned int err = close_handle( src, req->src_handle );
                if (err && err != STATUS_HANDLE_NOT_CLOSABLE) set_error( err );
            }
        }
        else set_error( STATUS_INVALID_PARAMETER );
        release_object( src );
        return;
    }
    else if ((dst = get_process_from_handle( req->dst_process, PROCESS_DUP_HANDLE )))
    {
        if (!(options & DUPLICATE_SAME_ACCESS) && (req->access & 0x0ce00000))
        {
            set_error( STATUS_ACCESS_DENIED );
            release_object( dst );
            release_object( src );
            return;
        }
        reply->handle = duplicate_handle( src, req->src_handle, dst,
                                          req->access, req->attributes, options );
        release_object( dst );
    }

    /* close the handle no matter what happened (ignoring close status) */
    if ((options & DUPLICATE_CLOSE_SOURCE) && (src != dst || req->src_handle != reply->handle))
    {
        unsigned int saved_err = get_error();
        if (!get_magic_handle( src, req->src_handle ))
            close_handle( src, req->src_handle );
        set_error( saved_err );
    }
    release_object( src );
}

DECL_HANDLER(get_object_info)
{
    struct object *obj;
    struct handle_entry *entry;
    const struct security_descriptor *sd;
    data_size_t name_len = 0;

    if (!(obj = get_handle_obj( current->process, req->handle, 0, NULL ))) return;

    reply->access = get_handle_access( current->process, req->handle );
    reply->ref_count = obj->refcount;
    reply->handle_count = obj->handle_count;
    reply->attributes = 0;
    if (obj->is_permanent) reply->attributes |= OBJ_PERMANENT;
    if (obj->is_exclusive) reply->attributes |= OBJ_EXCLUSIVE;
    if ((entry = get_handle( current->process, req->handle )))
    {
        if (entry->access & RESERVED_INHERIT) reply->attributes |= OBJ_INHERIT;
        if (entry->access & RESERVED_CLOSE_PROTECT) reply->attributes |= OBJ_PROTECT_CLOSE;
    }
    reply->creation_time = obj->creation_time;
    if (obj->ops->get_full_name)
    {
        WCHAR *name = obj->ops->get_full_name( obj, 0, &name_len );
        free( name );
        clear_error();
    }
    else if (obj->name)
    {
        struct object *ptr = obj;
        while (ptr && ptr->name)
        {
            name_len += ptr->name->len + sizeof(WCHAR);
            ptr = ptr->name->parent;
        }
    }
    reply->name_len = name_len;
    reply->type_len = obj->ops->type->name.len;
    sd = obj->ops->get_sd ? obj->ops->get_sd( obj ) : obj->sd;
    reply->sd_len = sd ? (sizeof(*sd) + sd->owner_len + sd->group_len + sd->sacl_len + sd->dacl_len) : 0;
    release_object( obj );
}

DECL_HANDLER(get_object_name)
{
    struct object *obj;
    WCHAR *name;

    if (!(obj = get_handle_obj( current->process, req->handle, 0, NULL ))) return;

    if (obj->ops->get_full_name)
        name = obj->ops->get_full_name( obj, get_reply_max_size(), &reply->total );
    else
        name = default_get_full_name( obj, get_reply_max_size(), &reply->total );

    if (name) set_reply_data_ptr( name, min( reply->total, get_reply_max_size() ));
    release_object( obj );
}

DECL_HANDLER(set_security_object)
{
    data_size_t sd_size = get_req_data_size();
    const struct security_descriptor *sd = get_req_data();
    struct object *obj;
    unsigned int access = 0;
    unsigned int info = req->security_info;

    /* Exact Windows 11 access-mask mapping for NtSetSecurityObject */
    if (info & 0x00010013) /* OWNER | GROUP | LABEL | BACKUP */
        access |= WRITE_OWNER;
    if (info & 0x000100A4) /* DACL | ATTRIBUTE | PROCESS_TRUST_LABEL | BACKUP */
        access |= WRITE_DAC;
    if ((info & 0x00010148) || /* SACL | SCOPE | ACCESS_FILTER | BACKUP */
        ((info & 0x50000000) && (info & 0x000001F8))) /* (UN)PROTECTED_SACL with SACL-family bit */
        access |= ACCESS_SYSTEM_SECURITY;

    /* Reference handle FIRST before validating security descriptor */
    if (!(obj = get_handle_obj( current->process, req->handle, access, NULL ))) return;

    if (req->sd_status)
    {
        set_error( req->sd_status );
        release_object( obj );
        return;
    }

    if (!sd_is_valid( sd, sd_size ))
    {
        set_error( STATUS_INVALID_SECURITY_DESCR );
        release_object( obj );
        return;
    }

    if (((info & OWNER_SECURITY_INFORMATION) && !sd->owner_len) ||
        ((info & GROUP_SECURITY_INFORMATION) && !sd->group_len))
    {
        set_error( STATUS_INVALID_SECURITY_DESCR );
        release_object( obj );
        return;
    }

    if (obj->ops->set_sd) obj->ops->set_sd( obj, sd, info );
    else default_set_sd( obj, sd, info );

    release_object( obj );
}

DECL_HANDLER(get_security_object)
{
    const struct security_descriptor *sd;
    struct object *obj;
    unsigned int access = 0;
    unsigned int info = req->security_info;
    struct security_descriptor req_sd;
    int present;
    const struct sid *owner, *group;
    const struct acl *sacl, *dacl;
    struct acl *label_acl = NULL;

    /* Exact Windows 11 access-mask mapping for NtQuerySecurityObject */
    if (info & 0x000101F7) /* OWNER|GROUP|DACL|LABEL|ATTRIBUTE|SCOPE|PROCESS_TRUST_LABEL|ACCESS_FILTER|BACKUP */
        access |= READ_CONTROL;
    if (info & 0x00010008) /* SACL | BACKUP */
        access |= ACCESS_SYSTEM_SECURITY;

    if (!(obj = get_handle_obj( current->process, req->handle, access, NULL ))) return;

    if (info & 0x00010000) /* BACKUP_SECURITY_INFORMATION */
        info |= OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION |
                DACL_SECURITY_INFORMATION | SACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION;

    sd = obj->ops->get_sd ? obj->ops->get_sd( obj ) : obj->sd;
    if (sd)
    {
        req_sd.control = sd->control & ~SE_SELF_RELATIVE;

        owner = sd_get_owner( sd );
        if (info & OWNER_SECURITY_INFORMATION)
            req_sd.owner_len = sd->owner_len;
        else
            req_sd.owner_len = 0;

        group = sd_get_group( sd );
        if (info & GROUP_SECURITY_INFORMATION)
            req_sd.group_len = sd->group_len;
        else
            req_sd.group_len = 0;

        sacl = sd_get_sacl( sd, &present );
        if (info & SACL_SECURITY_INFORMATION && present)
            req_sd.sacl_len = sd->sacl_len;
        else if (info & LABEL_SECURITY_INFORMATION && present && sacl)
        {
            if (!(label_acl = extract_security_labels( sacl ))) goto done;
            req_sd.sacl_len = label_acl->size;
            sacl = label_acl;
        }
        else
            req_sd.sacl_len = 0;

        dacl = sd_get_dacl( sd, &present );
        if (info & DACL_SECURITY_INFORMATION && present)
            req_sd.dacl_len = sd->dacl_len;
        else
            req_sd.dacl_len = 0;

        reply->sd_len = sizeof(req_sd) + req_sd.owner_len + req_sd.group_len +
            req_sd.sacl_len + req_sd.dacl_len;
        if (reply->sd_len <= get_reply_max_size())
        {
            char *ptr = set_reply_data_size(reply->sd_len);
            if (ptr)
            {
                ptr = mem_append( ptr, &req_sd, sizeof(req_sd) );
                ptr = mem_append( ptr, owner, req_sd.owner_len );
                ptr = mem_append( ptr, group, req_sd.group_len );
                ptr = mem_append( ptr, sacl, req_sd.sacl_len );
                mem_append( ptr, dacl, req_sd.dacl_len );
            }
        }
        else
            set_error(STATUS_BUFFER_TOO_SMALL);
    }

done:
    release_object( obj );
    free( label_acl );
}

struct enum_handle_info
{
    unsigned int count;
    struct handle_info *handle;
};

static int enum_handles( struct process *process, void *user )
{
    struct enum_handle_info *info = user;
    struct handle_table *table = process->handles;
    struct handle_entry *entry;
    struct handle_info *handle;
    int i;

    if (!table)
        return 0;

    for (i = 0, entry = table->entries; i <= table->last; i++, entry++)
    {
        if (!entry->ptr) continue;
        if (!info->handle)
        {
            info->count++;
            continue;
        }
        assert( info->count );
        handle = info->handle++;
        handle->owner      = process->id;
        handle->handle     = index_to_handle(i);
        handle->access     = entry->access & ~RESERVED_ALL;
        handle->type       = entry->ptr->ops->type->index;
        handle->attributes = 0;
        if (entry->access & RESERVED_INHERIT) handle->attributes |= OBJ_INHERIT;
        if (entry->access & RESERVED_CLOSE_PROTECT) handle->attributes |= OBJ_PROTECT_CLOSE;
        info->count--;
    }

    return 0;
}

DECL_HANDLER(get_system_handles)
{
    struct enum_handle_info info;
    struct handle_info *handle;
    data_size_t max_handles = get_reply_max_size() / sizeof(*handle);

    info.handle = NULL;
    info.count  = 0;
    enum_processes( enum_handles, &info );
    reply->count = info.count;

    if (max_handles < info.count)
        set_error( STATUS_BUFFER_TOO_SMALL );
    else if ((handle = set_reply_data_size( info.count * sizeof(*handle) )))
    {
        info.handle = handle;
        enum_processes( enum_handles, &info );
    }
}

struct enum_process_handles_info
{
    const struct object_ops *ops;
    int (*cb)(struct process*, struct object*, void*);
    void *user;
};

static int enum_process_handles_cb( struct process *process, void *user )
{
    struct enum_process_handles_info *info = user;
    struct handle_table *table = process->handles;
    struct handle_entry *entry;
    int i;

    if (!table)
        return 0;

    for (i = 0, entry = table->entries; i <= table->last; i++, entry++)
    {
        if (!entry->ptr || entry->ptr->ops != info->ops) continue;
        if ((info->cb)( process, entry->ptr, info->user )) return 1;
    }

    return 0;
}

void enum_handles_of_type( const struct object_ops *ops,
                           int (*cb)(struct process*, struct object*, void*), void *user )
{
    struct enum_process_handles_info info;
    info.ops = ops;
    info.cb = cb;
    info.user = user;

    enum_processes( enum_process_handles_cb, &info );
}

DECL_HANDLER(set_object_permanence)
{
    const unsigned int access = req->permanent ? 0 : DELETE;
    struct object *obj;

    if (req->permanent && !current->process->is_system &&
        !thread_single_check_privilege( current, SeCreatePermanentPrivilege ))
    {
        set_error( STATUS_PRIVILEGE_NOT_HELD );
        return;
    }

    if (!(obj = get_handle_obj( current->process, req->handle, access, NULL ))) return;

    if (req->permanent && !obj->is_permanent)
    {
        grab_object( obj );
        make_object_permanent( obj );
    }
    else if (!req->permanent && obj->is_permanent)
    {
        make_object_temporary( obj );
        release_object( obj );
    }
    release_object( obj );
}

DECL_HANDLER(compare_objects)
{
    struct object *obj1, *obj2;

    if (!(obj1 = get_handle_obj( current->process, req->first, 0, NULL ))) return;
    if (!(obj2 = get_handle_obj( current->process, req->second, 0, NULL )))
    {
        release_object( obj1 );
        return;
    }

    if (obj1 != obj2) set_error( STATUS_NOT_SAME_OBJECT );

    release_object( obj2 );
    release_object( obj1 );
}
