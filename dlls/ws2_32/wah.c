/*
 * Winsock Architecture Helper (Wah*) functions
 *
 * Clean-room implementation for ws2_32.dll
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winsock2.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(winsock);

#define WAH_HASH_BUCKETS 64

typedef struct _WSHANDLE_CONTEXT
{
    HANDLE Handle;
    LONG   RefCount;
} WSHANDLE_CONTEXT, *LPWSHANDLE_CONTEXT;

struct wah_context_entry
{
    struct list entry;
    LPWSHANDLE_CONTEXT context;
};

struct wah_context_table
{
    CRITICAL_SECTION cs;
    struct list buckets[WAH_HASH_BUCKETS];
};

typedef struct _WSATHREADID_WAH
{
    HANDLE ThreadHandle;
    DWORD_PTR Reserved;
} WSATHREADID_WAH, *LPWSATHREADID_WAH;

typedef BOOL (WINAPI *LPFN_WAH_ENUM_PROC)( void *param, LPWSHANDLE_CONTEXT ctx );
typedef void (WINAPI *LPFN_WAH_USER_APC)( ULONG_PTR context );

struct wah_helper_object
{
    DWORD magic;
    CRITICAL_SECTION cs;
    struct list events;
};

struct wah_notify_node
{
    struct list entry;
    HANDLE event;
};

#define WAH_MAGIC_APC    0x57414841 /* WAHA */
#define WAH_MAGIC_HANDLE 0x57414848 /* WAHH */
#define WAH_MAGIC_NOTIFY 0x5741484E /* WAHN */

static LONG wah_non_ifs_refcount;
static LONG wah_next_socket_handle = 0x10000;

static unsigned int wah_hash_handle( HANDLE h )
{
    ULONG_PTR v = (ULONG_PTR)h;
    return (unsigned int)((v ^ (v >> 4) ^ (v >> 10)) & (WAH_HASH_BUCKETS - 1));
}

static struct wah_helper_object *wah_alloc_helper( DWORD magic )
{
    struct wah_helper_object *obj = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj) );
    if (!obj) return NULL;
    obj->magic = magic;
    InitializeCriticalSection( &obj->cs );
    list_init( &obj->events );
    return obj;
}

static void wah_free_helper( struct wah_helper_object *obj )
{
    struct wah_notify_node *node, *next;
    EnterCriticalSection( &obj->cs );
    LIST_FOR_EACH_ENTRY_SAFE( node, next, &obj->events, struct wah_notify_node, entry )
    {
        list_remove( &node->entry );
        HeapFree( GetProcessHeap(), 0, node );
    }
    LeaveCriticalSection( &obj->cs );
    DeleteCriticalSection( &obj->cs );
    obj->magic = 0;
    HeapFree( GetProcessHeap(), 0, obj );
}

/***********************************************************************
 *      WEP (WS2_32.500)
 */
void WINAPI WEP( void )
{
    TRACE( "()\n" );
}

/***********************************************************************
 *      WahCreateHandleContextTable (WS2_32.@)
 */
DWORD WINAPI WahCreateHandleContextTable( void **table_out )
{
    struct wah_context_table *table;
    unsigned int i;

    TRACE( "(%p)\n", table_out );

    if (!table_out)
        return ERROR_INVALID_PARAMETER;

    table = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*table) );
    if (!table)
        return ERROR_NOT_ENOUGH_MEMORY;

    InitializeCriticalSection( &table->cs );
    for (i = 0; i < WAH_HASH_BUCKETS; i++)
        list_init( &table->buckets[i] );

    *table_out = table;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahDestroyHandleContextTable (WS2_32.@)
 */
DWORD WINAPI WahDestroyHandleContextTable( void *table_ptr )
{
    struct wah_context_table *table = table_ptr;
    unsigned int i;

    TRACE( "(%p)\n", table );

    if (!table)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection( &table->cs );
    for (i = 0; i < WAH_HASH_BUCKETS; i++)
    {
        struct wah_context_entry *ent, *next;
        LIST_FOR_EACH_ENTRY_SAFE( ent, next, &table->buckets[i], struct wah_context_entry, entry )
        {
            list_remove( &ent->entry );
            HeapFree( GetProcessHeap(), 0, ent );
        }
    }
    LeaveCriticalSection( &table->cs );
    DeleteCriticalSection( &table->cs );
    HeapFree( GetProcessHeap(), 0, table );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahInsertHandleContext (WS2_32.@)
 */
LPWSHANDLE_CONTEXT WINAPI WahInsertHandleContext( void *table_ptr, LPWSHANDLE_CONTEXT ctx )
{
    struct wah_context_table *table = table_ptr;
    struct wah_context_entry *ent, *new_ent;
    unsigned int bucket;

    TRACE( "(%p, %p)\n", table, ctx );

    if (!table || !ctx)
        return NULL;

    bucket = wah_hash_handle( ctx->Handle );

    EnterCriticalSection( &table->cs );
    LIST_FOR_EACH_ENTRY( ent, &table->buckets[bucket], struct wah_context_entry, entry )
    {
        if (ent->context->Handle == ctx->Handle)
        {
            LPWSHANDLE_CONTEXT prev = ent->context;
            ent->context = ctx;
            LeaveCriticalSection( &table->cs );
            return prev;
        }
    }

    new_ent = HeapAlloc( GetProcessHeap(), 0, sizeof(*new_ent) );
    if (!new_ent)
    {
        LeaveCriticalSection( &table->cs );
        return NULL;
    }
    new_ent->context = ctx;
    list_add_head( &table->buckets[bucket], &new_ent->entry );
    LeaveCriticalSection( &table->cs );
    return ctx;
}

/***********************************************************************
 *      WahReferenceContextByHandle (WS2_32.@)
 */
LPWSHANDLE_CONTEXT WINAPI WahReferenceContextByHandle( void *table_ptr, HANDLE handle )
{
    struct wah_context_table *table = table_ptr;
    struct wah_context_entry *ent;
    LPWSHANDLE_CONTEXT found = NULL;
    unsigned int bucket;

    TRACE( "(%p, %p)\n", table, handle );

    if (!table)
        return NULL;

    bucket = wah_hash_handle( handle );
    EnterCriticalSection( &table->cs );
    LIST_FOR_EACH_ENTRY( ent, &table->buckets[bucket], struct wah_context_entry, entry )
    {
        if (ent->context->Handle == handle)
        {
            found = ent->context;
            InterlockedIncrement( &found->RefCount );
            break;
        }
    }
    LeaveCriticalSection( &table->cs );
    return found;
}

/***********************************************************************
 *      WahRemoveHandleContext (WS2_32.@)
 */
DWORD WINAPI WahRemoveHandleContext( void *table_ptr, LPWSHANDLE_CONTEXT ctx )
{
    struct wah_context_table *table = table_ptr;
    struct wah_context_entry *ent, *next;
    unsigned int bucket;
    DWORD ret = ERROR_INVALID_PARAMETER;

    TRACE( "(%p, %p)\n", table, ctx );

    if (!table || !ctx)
        return ERROR_INVALID_PARAMETER;

    bucket = wah_hash_handle( ctx->Handle );
    EnterCriticalSection( &table->cs );
    LIST_FOR_EACH_ENTRY_SAFE( ent, next, &table->buckets[bucket], struct wah_context_entry, entry )
    {
        if (ent->context == ctx)
        {
            list_remove( &ent->entry );
            HeapFree( GetProcessHeap(), 0, ent );
            ret = ERROR_SUCCESS;
            break;
        }
    }
    LeaveCriticalSection( &table->cs );
    return ret;
}

/***********************************************************************
 *      WahEnumerateHandleContexts (WS2_32.@)
 */
BOOL WINAPI WahEnumerateHandleContexts( void *table_ptr, LPFN_WAH_ENUM_PROC enum_proc, void *param )
{
    struct wah_context_table *table = table_ptr;
    unsigned int i;
    BOOL cont = TRUE;

    TRACE( "(%p, %p, %p)\n", table, enum_proc, param );

    if (!table || !enum_proc)
        return FALSE;

    EnterCriticalSection( &table->cs );
    for (i = 0; i < WAH_HASH_BUCKETS && cont; i++)
    {
        struct wah_context_entry *ent, *next;
        LIST_FOR_EACH_ENTRY_SAFE( ent, next, &table->buckets[i], struct wah_context_entry, entry )
        {
            cont = enum_proc( param, ent->context );
            if (!cont) break;
        }
    }
    LeaveCriticalSection( &table->cs );
    return cont;
}

/***********************************************************************
 *      WahOpenApcHelper (WS2_32.@)
 */
DWORD WINAPI WahOpenApcHelper( HANDLE *helper_out )
{
    struct wah_helper_object *obj;

    TRACE( "(%p)\n", helper_out );

    if (!helper_out)
        return ERROR_INVALID_PARAMETER;

    obj = wah_alloc_helper( WAH_MAGIC_APC );
    if (!obj)
        return ERROR_NOT_ENOUGH_MEMORY;

    *helper_out = (HANDLE)obj;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCloseApcHelper (WS2_32.@)
 */
DWORD WINAPI WahCloseApcHelper( HANDLE helper )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p)\n", helper );

    if (!obj || obj->magic != WAH_MAGIC_APC)
        return ERROR_INVALID_PARAMETER;

    wah_free_helper( obj );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahOpenCurrentThread (WS2_32.@)
 */
DWORD WINAPI WahOpenCurrentThread( HANDLE helper, LPWSATHREADID_WAH thread_id )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;
    HANDLE dup = NULL;

    TRACE( "(%p, %p)\n", helper, thread_id );

    if (!obj || obj->magic != WAH_MAGIC_APC || !thread_id)
        return ERROR_INVALID_PARAMETER;

    if (!DuplicateHandle( GetCurrentProcess(), GetCurrentThread(),
                          GetCurrentProcess(), &dup, 0, FALSE, DUPLICATE_SAME_ACCESS ))
        return GetLastError();

    thread_id->ThreadHandle = dup;
    thread_id->Reserved = (DWORD_PTR)GetCurrentThreadId();
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCloseThread (WS2_32.@)
 */
DWORD WINAPI WahCloseThread( HANDLE helper, LPWSATHREADID_WAH thread_id )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p, %p)\n", helper, thread_id );

    if (!obj || obj->magic != WAH_MAGIC_APC || !thread_id || !thread_id->ThreadHandle)
        return ERROR_INVALID_PARAMETER;

    CloseHandle( thread_id->ThreadHandle );
    thread_id->ThreadHandle = NULL;
    thread_id->Reserved = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahQueueUserApc (WS2_32.@)
 */
DWORD WINAPI WahQueueUserApc( HANDLE helper, LPWSATHREADID_WAH thread_id,
                              LPFN_WAH_USER_APC apc_routine, ULONG_PTR apc_ctx )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p, %p, %p, %Ix)\n", helper, thread_id, apc_routine, apc_ctx );

    if (!obj || obj->magic != WAH_MAGIC_APC || !thread_id || !thread_id->ThreadHandle || !apc_routine)
        return ERROR_INVALID_PARAMETER;

    if (!QueueUserAPC( (PAPCFUNC)apc_routine, thread_id->ThreadHandle, apc_ctx ))
        return GetLastError();

    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahOpenHandleHelper (WS2_32.@)
 */
DWORD WINAPI WahOpenHandleHelper( HANDLE *helper_out )
{
    struct wah_helper_object *obj;

    TRACE( "(%p)\n", helper_out );

    if (!helper_out)
        return ERROR_INVALID_PARAMETER;

    obj = wah_alloc_helper( WAH_MAGIC_HANDLE );
    if (!obj)
        return ERROR_NOT_ENOUGH_MEMORY;

    *helper_out = (HANDLE)obj;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCloseHandleHelper (WS2_32.@)
 */
DWORD WINAPI WahCloseHandleHelper( HANDLE helper )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p)\n", helper );

    if (!obj || obj->magic != WAH_MAGIC_HANDLE)
        return ERROR_INVALID_PARAMETER;

    wah_free_helper( obj );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCreateSocketHandle (WS2_32.@)
 */
DWORD WINAPI WahCreateSocketHandle( HANDLE helper, SOCKET *sock_out )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;
    LONG id;

    TRACE( "(%p, %p)\n", helper, sock_out );

    if (!obj || obj->magic != WAH_MAGIC_HANDLE || !sock_out)
        return ERROR_INVALID_PARAMETER;

    id = InterlockedAdd( &wah_next_socket_handle, 4 );
    *sock_out = (SOCKET)(ULONG_PTR)id;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCloseSocketHandle (WS2_32.@)
 */
DWORD WINAPI WahCloseSocketHandle( HANDLE helper, SOCKET sock )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p, %Id)\n", helper, sock );

    if (!obj || obj->magic != WAH_MAGIC_HANDLE || sock == INVALID_SOCKET)
        return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCompleteRequest (WS2_32.@)
 */
DWORD WINAPI WahCompleteRequest( HANDLE helper, SOCKET sock, OVERLAPPED *ov,
                                 DWORD status, DWORD bytes )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p, %Id, %p, %lu, %lu)\n", helper, sock, ov, status, bytes );

    if (!obj || obj->magic != WAH_MAGIC_HANDLE || !ov)
        return ERROR_INVALID_PARAMETER;

    ov->Internal = status;
    ov->InternalHigh = bytes;
    if (ov->hEvent)
        SetEvent( (HANDLE)((ULONG_PTR)ov->hEvent & ~(ULONG_PTR)1) );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahEnableNonIFSHandleSupport (WS2_32.@)
 */
DWORD WINAPI WahEnableNonIFSHandleSupport( void )
{
    TRACE( "()\n" );
    InterlockedIncrement( &wah_non_ifs_refcount );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahDisableNonIFSHandleSupport (WS2_32.@)
 */
DWORD WINAPI WahDisableNonIFSHandleSupport( void )
{
    TRACE( "()\n" );
    if (wah_non_ifs_refcount > 0)
        InterlockedDecrement( &wah_non_ifs_refcount );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahOpenNotificationHandleHelper (WS2_32.@)
 */
DWORD WINAPI WahOpenNotificationHandleHelper( HANDLE *helper_out )
{
    struct wah_helper_object *obj;

    TRACE( "(%p)\n", helper_out );

    if (!helper_out)
        return ERROR_INVALID_PARAMETER;

    obj = wah_alloc_helper( WAH_MAGIC_NOTIFY );
    if (!obj)
        return ERROR_NOT_ENOUGH_MEMORY;

    *helper_out = (HANDLE)obj;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCloseNotificationHandleHelper (WS2_32.@)
 */
DWORD WINAPI WahCloseNotificationHandleHelper( HANDLE helper )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p)\n", helper );

    if (!obj || obj->magic != WAH_MAGIC_NOTIFY)
        return ERROR_INVALID_PARAMETER;

    wah_free_helper( obj );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahCreateNotificationHandle (WS2_32.@)
 */
DWORD WINAPI WahCreateNotificationHandle( HANDLE helper, HANDLE *notify_out )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;
    struct wah_notify_node *node;
    HANDLE ev;

    TRACE( "(%p, %p)\n", helper, notify_out );

    if (!obj || obj->magic != WAH_MAGIC_NOTIFY || !notify_out)
        return ERROR_INVALID_PARAMETER;

    ev = CreateEventW( NULL, TRUE, FALSE, NULL );
    if (!ev)
        return GetLastError();

    node = HeapAlloc( GetProcessHeap(), 0, sizeof(*node) );
    if (!node)
    {
        CloseHandle( ev );
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    node->event = ev;
    EnterCriticalSection( &obj->cs );
    list_add_tail( &obj->events, &node->entry );
    LeaveCriticalSection( &obj->cs );

    *notify_out = ev;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahWaitForNotification (WS2_32.@)
 */
DWORD WINAPI WahWaitForNotification( HANDLE helper, HANDLE notify_handle,
                                     OVERLAPPED *ov, LPWSAOVERLAPPED_COMPLETION_ROUTINE cb )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;

    TRACE( "(%p, %p, %p, %p)\n", helper, notify_handle, ov, cb );

    if (!obj || obj->magic != WAH_MAGIC_NOTIFY || !notify_handle)
        return ERROR_INVALID_PARAMETER;

    if (ov)
    {
        ov->Internal = 0;
        ov->InternalHigh = 0;
        return ERROR_IO_PENDING;
    }

    if (WaitForSingleObject( notify_handle, INFINITE ) == WAIT_OBJECT_0)
        return ERROR_SUCCESS;
    return GetLastError();
}

/***********************************************************************
 *      WahNotifyAllProcesses (WS2_32.@)
 */
DWORD WINAPI WahNotifyAllProcesses( HANDLE helper )
{
    struct wah_helper_object *obj = (struct wah_helper_object *)helper;
    struct wah_notify_node *node;

    TRACE( "(%p)\n", helper );

    if (!obj || obj->magic != WAH_MAGIC_NOTIFY)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection( &obj->cs );
    LIST_FOR_EACH_ENTRY( node, &obj->events, struct wah_notify_node, entry )
        SetEvent( node->event );
    LeaveCriticalSection( &obj->cs );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      WahWriteLSPEvent (WS2_32.@)
 */
DWORD WINAPI WahWriteLSPEvent( void *event_guid, DWORD category )
{
    TRACE( "(%p, 0x%lx)\n", event_guid, category );
    return ERROR_SUCCESS;
}
