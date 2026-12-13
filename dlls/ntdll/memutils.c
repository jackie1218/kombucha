/*
 * NtDll Memory Zone, Lookaside, Stream, Resource, RCU, Heap, and NonVolatile helpers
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

/* =====================================================================
 * MemoryStream (matching Windows 11 26100 E_NOTIMPL / no-op behavior)
 * ===================================================================== */

void WINAPI RtlInitMemoryStream( void *stream ) {}
void WINAPI RtlInitOutOfProcessMemoryStream( void *stream ) {}
ULONG WINAPI RtlAddRefMemoryStream( void *stream ) { return 0; }
HRESULT WINAPI RtlCloneMemoryStream( void *stream, void **out ) { return E_NOTIMPL; }
HRESULT WINAPI RtlCommitMemoryStream( void *stream, ULONG flags ) { return E_NOTIMPL; }
HRESULT WINAPI RtlCopyMemoryStreamTo( void *stream, void *dst, ULONGLONG cb, ULONGLONG *read, ULONGLONG *written ) { return E_NOTIMPL; }
HRESULT WINAPI RtlCopyOutOfProcessMemoryStreamTo( void *stream, void *dst, ULONGLONG cb, ULONGLONG *read, ULONGLONG *written ) { return E_NOTIMPL; }
HRESULT WINAPI RtlLockMemoryStreamRegion( void *stream, ULONGLONG offset, ULONGLONG cb, ULONG lock_type ) { return E_NOTIMPL; }
HRESULT WINAPI RtlUnlockMemoryStreamRegion( void *stream, ULONGLONG offset, ULONGLONG cb, ULONG lock_type ) { return E_NOTIMPL; }
HRESULT WINAPI RtlSeekMemoryStream( void *stream, LONGLONG move, ULONG origin, ULONGLONG *new_pos ) { return E_NOTIMPL; }
HRESULT WINAPI RtlSetMemoryStreamSize( void *stream, ULONGLONG new_size ) { return E_NOTIMPL; }
HRESULT WINAPI RtlStatMemoryStream( void *stream, void *statstg, ULONG flags ) { return E_NOTIMPL; }

/* =====================================================================
 * MemoryZone
 * ===================================================================== */

typedef struct _RTL_MEMORY_ZONE_SEG
{
    struct _RTL_MEMORY_ZONE_SEG *next;
    SIZE_T size;
    SIZE_T used;
} RTL_MEMORY_ZONE_SEG;

typedef struct _RTL_MEMORY_ZONE_LOCAL
{
    RTL_SRWLOCK lock;
    RTL_MEMORY_ZONE_SEG *segments;
    SIZE_T seg_size;
} RTL_MEMORY_ZONE_LOCAL;

static RTL_MEMORY_ZONE_SEG *zone_alloc_segment( SIZE_T size )
{
    RTL_MEMORY_ZONE_SEG *seg;

    if (size < 4096) size = 4096;
    seg = RtlAllocateHeap( GetProcessHeap(), 0, sizeof(*seg) + size );
    if (!seg) return NULL;
    seg->next = NULL;
    seg->size = size;
    seg->used = 0;
    return seg;
}

NTSTATUS WINAPI RtlCreateMemoryZone( void **zone_out, SIZE_T initial_size, ULONG flags )
{
    RTL_MEMORY_ZONE_LOCAL *zone;

    TRACE( "(%p, %Iu, %#lx)\n", zone_out, initial_size, flags );
    if (!zone_out) return STATUS_INVALID_PARAMETER;
    *zone_out = NULL;

    zone = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*zone) );
    if (!zone) return STATUS_NO_MEMORY;

    RtlInitializeSRWLock( &zone->lock );
    zone->seg_size = initial_size ? initial_size : 4096;
    zone->segments = zone_alloc_segment( zone->seg_size );
    if (!zone->segments)
    {
        RtlFreeHeap( GetProcessHeap(), 0, zone );
        return STATUS_NO_MEMORY;
    }

    *zone_out = zone;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlDestroyMemoryZone( void *zone_ptr )
{
    RTL_MEMORY_ZONE_LOCAL *zone = zone_ptr;
    RTL_MEMORY_ZONE_SEG *seg, *next;

    if (!zone) return STATUS_INVALID_PARAMETER;
    for (seg = zone->segments; seg; seg = next)
    {
        next = seg->next;
        RtlFreeHeap( GetProcessHeap(), 0, seg );
    }
    RtlFreeHeap( GetProcessHeap(), 0, zone );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlAllocateMemoryZone( void *zone_ptr, SIZE_T block_size, void **block_out )
{
    RTL_MEMORY_ZONE_LOCAL *zone = zone_ptr;
    RTL_MEMORY_ZONE_SEG *seg;
    SIZE_T aligned = (block_size + 15) & ~(SIZE_T)15;

    if (!zone || !block_out) return STATUS_INVALID_PARAMETER;
    *block_out = NULL;

    RtlAcquireSRWLockExclusive( &zone->lock );
    seg = zone->segments;
    if (!seg || seg->size - seg->used < aligned)
    {
        SIZE_T sz = aligned > zone->seg_size ? aligned : zone->seg_size;
        seg = zone_alloc_segment( sz );
        if (!seg)
        {
            RtlReleaseSRWLockExclusive( &zone->lock );
            return STATUS_NO_MEMORY;
        }
        seg->next = zone->segments;
        zone->segments = seg;
    }
    *block_out = (BYTE *)(seg + 1) + seg->used;
    seg->used += aligned;
    RtlReleaseSRWLockExclusive( &zone->lock );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlResetMemoryZone( void *zone_ptr )
{
    RTL_MEMORY_ZONE_LOCAL *zone = zone_ptr;
    RTL_MEMORY_ZONE_SEG *seg;

    if (!zone) return STATUS_INVALID_PARAMETER;
    RtlAcquireSRWLockExclusive( &zone->lock );
    for (seg = zone->segments; seg; seg = seg->next) seg->used = 0;
    RtlReleaseSRWLockExclusive( &zone->lock );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlExtendMemoryZone( void *zone_ptr, SIZE_T increment )
{
    RTL_MEMORY_ZONE_LOCAL *zone = zone_ptr;
    RTL_MEMORY_ZONE_SEG *seg;

    if (!zone) return STATUS_INVALID_PARAMETER;
    seg = zone_alloc_segment( increment ? increment : zone->seg_size );
    if (!seg) return STATUS_NO_MEMORY;
    RtlAcquireSRWLockExclusive( &zone->lock );
    seg->next = zone->segments;
    zone->segments = seg;
    RtlReleaseSRWLockExclusive( &zone->lock );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlLockMemoryZone( void *zone_ptr )
{
    return zone_ptr ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlUnlockMemoryZone( void *zone_ptr )
{
    return zone_ptr ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/* =====================================================================
 * MemoryBlockLookaside
 * ===================================================================== */

typedef struct _RTL_LOOKASIDE_LOCAL
{
    SIZE_T block_size;
    SIZE_T max_blocks;
} RTL_LOOKASIDE_LOCAL;

NTSTATUS WINAPI RtlCreateMemoryBlockLookaside( void **lookaside_out, ULONG flags,
                                               ULONG initial_size, ULONG min_block, ULONG max_block )
{
    RTL_LOOKASIDE_LOCAL *la;

    if (!lookaside_out) return STATUS_INVALID_PARAMETER;
    la = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*la) );
    if (!la) return STATUS_NO_MEMORY;
    la->block_size = max_block ? max_block : (min_block ? min_block : 64);
    *lookaside_out = la;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlDestroyMemoryBlockLookaside( void *lookaside )
{
    if (!lookaside) return STATUS_INVALID_PARAMETER;
    RtlFreeHeap( GetProcessHeap(), 0, lookaside );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlAllocateMemoryBlockLookaside( void *lookaside, ULONG block_size, void **block_out )
{
    if (!lookaside || !block_out) return STATUS_INVALID_PARAMETER;
    *block_out = RtlAllocateHeap( GetProcessHeap(), 0, block_size ? block_size : 1 );
    return *block_out ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

NTSTATUS WINAPI RtlFreeMemoryBlockLookaside( void *lookaside, void *block )
{
    if (!lookaside) return STATUS_INVALID_PARAMETER;
    if (block) RtlFreeHeap( GetProcessHeap(), 0, block );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlExtendMemoryBlockLookaside( void *lookaside, ULONG increment )
{
    return lookaside ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlResetMemoryBlockLookaside( void *lookaside )
{
    return lookaside ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlLockMemoryBlockLookaside( void *lookaside )
{
    return lookaside ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS WINAPI RtlUnlockMemoryBlockLookaside( void *lookaside )
{
    return lookaside ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/* =====================================================================
 * Heap & Memory helpers
 * ===================================================================== */

ULONG WINAPI RtlMultipleAllocateHeap( HANDLE heap, ULONG flags, SIZE_T size, ULONG count, void **array )
{
    ULONG i;

    if (!heap || !array) return 0;
    for (i = 0; i < count; i++)
    {
        array[i] = RtlAllocateHeap( heap, flags, size );
        if (!array[i]) break;
    }
    return i;
}

ULONG WINAPI RtlMultipleFreeHeap( HANDLE heap, ULONG flags, ULONG count, void **array )
{
    ULONG i, freed = 0;

    if (!heap || !array) return 0;
    for (i = 0; i < count; i++)
    {
        if (array[i] && RtlFreeHeap( heap, flags, array[i] ))
            freed++;
    }
    return freed;
}

BOOLEAN WINAPI RtlIsZeroMemory( const void *buffer, SIZE_T length )
{
    const BYTE *p = buffer;
    SIZE_T i;

    for (i = 0; i < length; i++)
        if (p[i]) return FALSE;
    return TRUE;
}

BOOLEAN WINAPI RtlDetectHeapLeaks( void )
{
    return FALSE;
}

NTSTATUS WINAPI RtlDisownModuleHeapAllocation( HANDLE heap, void *allocation )
{
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlHeapTrkInitialize( void *reserved )
{
    return STATUS_SUCCESS;
}

#ifdef __i386__
void WINAPI RtlFillMemoryUlonglong( void *dst, SIZE_T length, ULONGLONG pattern )
{
    ULONGLONG *p = dst;
    SIZE_T count = length / sizeof(ULONGLONG);
    while (count--) *p++ = pattern;
}
#endif

/* =====================================================================
 * RCU (Read-Copy-Update) helpers
 * ===================================================================== */

void * WINAPI RtlRcuAllocate( SIZE_T size )
{
    return RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1 );
}

void WINAPI RtlRcuFree( void *ptr )
{
    if (ptr) RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

void * WINAPI RtlRcuReadLock( void )
{
    return NULL;
}

void WINAPI RtlRcuReadUnlock( void )
{
}

void WINAPI RtlRcuSynchronize( void *ctx )
{
}

/* =====================================================================
 * CM / IO Memory Resource encode/decode helpers
 * ===================================================================== */

typedef struct _CM_PARTIAL_RESOURCE_DESCRIPTOR_LOCAL
{
    UCHAR Type;
    UCHAR ShareDisposition;
    USHORT Flags;
    ULONGLONG Start;
    ULONG Length;
} CM_PARTIAL_RESOURCE_DESCRIPTOR_LOCAL;

typedef struct _IO_RESOURCE_DESCRIPTOR_LOCAL
{
    UCHAR Option;
    UCHAR Type;
    UCHAR ShareDisposition;
    UCHAR Spare1;
    USHORT Flags;
    USHORT Spare2;
    ULONG Length;
    ULONG Alignment;
    ULONGLONG MinimumAddress;
    ULONGLONG MaximumAddress;
} IO_RESOURCE_DESCRIPTOR_LOCAL;

ULONGLONG WINAPI RtlCmDecodeMemIoResource( const void *desc_ptr, ULONGLONG *start )
{
    const CM_PARTIAL_RESOURCE_DESCRIPTOR_LOCAL *desc = desc_ptr;
    ULONGLONG len;

    if (!desc) return 0;
    if (start) *start = desc->Start;
    len = desc->Length;
    if (desc->Type == 7) /* CmResourceTypeMemoryLarge */
    {
        if (desc->Flags & 0x0200) len <<= 8;
        else if (desc->Flags & 0x0400) len <<= 16;
        else if (desc->Flags & 0x0800) len <<= 32;
    }
    return len;
}

NTSTATUS WINAPI RtlCmEncodeMemIoResource( void *desc_ptr, UCHAR type, ULONGLONG length, ULONGLONG start )
{
    CM_PARTIAL_RESOURCE_DESCRIPTOR_LOCAL *desc = desc_ptr;

    if (!desc) return STATUS_INVALID_PARAMETER;
    desc->Type = type;
    desc->Start = start;
    desc->Length = (ULONG)length;
    return STATUS_SUCCESS;
}

ULONGLONG WINAPI RtlIoDecodeMemIoResource( const void *desc_ptr, ULONGLONG *alignment,
                                           ULONGLONG *min_addr, ULONGLONG *max_addr )
{
    const IO_RESOURCE_DESCRIPTOR_LOCAL *desc = desc_ptr;

    if (!desc) return 0;
    if (alignment) *alignment = desc->Alignment;
    if (min_addr) *min_addr = desc->MinimumAddress;
    if (max_addr) *max_addr = desc->MaximumAddress;
    return desc->Length;
}

NTSTATUS WINAPI RtlIoEncodeMemIoResource( void *desc_ptr, UCHAR type, ULONGLONG length,
                                          ULONGLONG alignment, ULONGLONG min_addr, ULONGLONG max_addr )
{
    IO_RESOURCE_DESCRIPTOR_LOCAL *desc = desc_ptr;

    if (!desc) return STATUS_INVALID_PARAMETER;
    desc->Type = type;
    desc->Length = (ULONG)length;
    desc->Alignment = (ULONG)alignment;
    desc->MinimumAddress = min_addr;
    desc->MaximumAddress = max_addr;
    return STATUS_SUCCESS;
}

/* =====================================================================
 * NonVolatile Memory helpers (x64-only)
 * ===================================================================== */

#ifdef _WIN64
NTSTATUS WINAPI RtlGetNonVolatileToken( void *nv_buffer, SIZE_T size, void **nv_token )
{
    if (!nv_token) return STATUS_INVALID_PARAMETER;
    *nv_token = (void *)1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlFreeNonVolatileToken( void *nv_token )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlFlushNonVolatileMemory( void *nv_token, void *nv_buffer, SIZE_T size, ULONG flags )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlDrainNonVolatileFlush( void *nv_token )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlWriteNonVolatileMemory( void *nv_token, void *nv_dst, const void *src,
                                           SIZE_T size, ULONG flags )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    if (size && nv_dst && src) memcpy( nv_dst, src, size );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlFillNonVolatileMemory( void *nv_token, void *nv_dst, SIZE_T size,
                                          BYTE value, ULONG flags )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    if (size && nv_dst) memset( nv_dst, value, size );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlFlushNonVolatileMemoryRanges( void *nv_token, const void *nv_ranges,
                                                 SIZE_T num_ranges, ULONG flags )
{
    if (!((ULONG_PTR)nv_token & 1)) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}
#endif
