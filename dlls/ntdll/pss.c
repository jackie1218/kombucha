/*
 * NtDll Process Snapshot (PssNt) functions
 *
 * Copyright 2026 Wine contributors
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
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

#define PSS_SNAPSHOT_MAGIC 0x5053534e /* 'PSSN' */

typedef struct _PSSNT_SNAPSHOT
{
    ULONG magic;
    ULONG capture_flags;
    ULONG thread_context_flags;
    HANDLE process_handle;
    LARGE_INTEGER capture_time;
} PSSNT_SNAPSHOT;

/***********************************************************************
 *      PssNtCaptureSnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtCaptureSnapshot( HANDLE *snapshot_handle, HANDLE process_handle,
                                      ULONG capture_flags, ULONG thread_context_flags )
{
    PSSNT_SNAPSHOT *snap;

    TRACE( "(%p, %p, %#lx, %#lx)\n", snapshot_handle, process_handle, capture_flags, thread_context_flags );

    if (!snapshot_handle || !process_handle) return STATUS_INVALID_PARAMETER;
    *snapshot_handle = NULL;

    snap = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*snap) );
    if (!snap) return STATUS_NO_MEMORY;

    snap->magic = PSS_SNAPSHOT_MAGIC;
    snap->capture_flags = capture_flags;
    snap->thread_context_flags = thread_context_flags;
    snap->process_handle = process_handle;
    NtQuerySystemTime( &snap->capture_time );

    *snapshot_handle = (HANDLE)snap;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PssNtDuplicateSnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtDuplicateSnapshot( HANDLE source_process, HANDLE snapshot_handle,
                                        HANDLE target_process, HANDLE *target_snapshot_handle,
                                        ULONG flags )
{
    PSSNT_SNAPSHOT *src = (PSSNT_SNAPSHOT *)snapshot_handle;
    PSSNT_SNAPSHOT *dst;

    TRACE( "(%p, %p, %p, %p, %#lx)\n", source_process, snapshot_handle,
           target_process, target_snapshot_handle, flags );

    if (!src || src->magic != PSS_SNAPSHOT_MAGIC || !target_snapshot_handle)
        return STATUS_INVALID_PARAMETER;

    dst = RtlAllocateHeap( GetProcessHeap(), 0, sizeof(*dst) );
    if (!dst) return STATUS_NO_MEMORY;
    *dst = *src;
    *target_snapshot_handle = (HANDLE)dst;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PssNtFreeSnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtFreeSnapshot( HANDLE snapshot_handle )
{
    PSSNT_SNAPSHOT *snap = (PSSNT_SNAPSHOT *)snapshot_handle;

    TRACE( "(%p)\n", snapshot_handle );

    if (!snap || snap->magic != PSS_SNAPSHOT_MAGIC)
        return STATUS_INVALID_HANDLE;

    snap->magic = 0;
    RtlFreeHeap( GetProcessHeap(), 0, snap );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PssNtFreeRemoteSnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtFreeRemoteSnapshot( HANDLE process_handle, HANDLE snapshot_handle )
{
    TRACE( "(%p, %p)\n", process_handle, snapshot_handle );
    return PssNtFreeSnapshot( snapshot_handle );
}

/***********************************************************************
 *      PssNtFreeWalkMarker   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtFreeWalkMarker( HANDLE walk_marker )
{
    TRACE( "(%p)\n", walk_marker );
    if (!walk_marker) return STATUS_INVALID_HANDLE;
    RtlFreeHeap( GetProcessHeap(), 0, walk_marker );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PssNtQuerySnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtQuerySnapshot( HANDLE snapshot_handle, ULONG info_class,
                                    void *buffer, ULONG buffer_length )
{
    PSSNT_SNAPSHOT *snap = (PSSNT_SNAPSHOT *)snapshot_handle;

    TRACE( "(%p, %lu, %p, %lu)\n", snapshot_handle, info_class, buffer, buffer_length );

    if (!snap || snap->magic != PSS_SNAPSHOT_MAGIC) return STATUS_INVALID_HANDLE;
    if (!buffer && buffer_length) return STATUS_INVALID_PARAMETER;
    if (buffer && buffer_length) memset( buffer, 0, buffer_length );
    return STATUS_NOT_SUPPORTED;
}

/***********************************************************************
 *      PssNtValidateDescriptor   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtValidateDescriptor( const void *descriptor, ULONG flags )
{
    TRACE( "(%p, %#lx)\n", descriptor, flags );
    if (!descriptor) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PssNtWalkSnapshot   (NTDLL.@)
 */
NTSTATUS WINAPI PssNtWalkSnapshot( HANDLE snapshot_handle, ULONG info_class, HANDLE walk_marker,
                                   void *buffer, ULONG buffer_length )
{
    PSSNT_SNAPSHOT *snap = (PSSNT_SNAPSHOT *)snapshot_handle;

    TRACE( "(%p, %lu, %p, %p, %lu)\n", snapshot_handle, info_class, walk_marker, buffer, buffer_length );

    if (!snap || snap->magic != PSS_SNAPSHOT_MAGIC) return STATUS_INVALID_HANDLE;
    return STATUS_NO_MORE_ENTRIES;
}
