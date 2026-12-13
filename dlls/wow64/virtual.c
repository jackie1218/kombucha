/*
 * WoW64 virtual memory functions
 *
 * Copyright 2021 Alexandre Julliard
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "winioctl.h"
#include "wow64_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wow);

static BOOL WINAPIV send_cross_process_notification( HANDLE process, UINT id, const void *addr, SIZE_T size,
                                                     int nb_args, ... )
{
    CROSS_PROCESS_WORK_LIST *list;
    CROSS_PROCESS_WORK_ENTRY *entry;
    void *unused;
    HANDLE section;
    va_list args;
    int i;

    RtlOpenCrossProcessEmulatorWorkConnection( process, &section, (void **)&list );
    if (!list) return FALSE;
    if ((entry = RtlWow64PopCrossProcessWorkFromFreeList( &list->free_list )))
    {
        entry->id = id;
        entry->addr = (ULONG_PTR)addr;
        entry->size = size;
        if (nb_args)
        {
            va_start( args, nb_args );
            for (i = 0; i < nb_args; i++) entry->args[i] = va_arg( args, int );
            va_end( args );
        }
        RtlWow64PushCrossProcessWorkOntoWorkList( &list->work_list, entry, &unused );
    }
    NtUnmapViewOfSection( GetCurrentProcess(), list );
    NtClose( section );
    return TRUE;
}


typedef struct
{
    ULONG Offset;
    ULONG Flags;
} CFG_CALL_TARGET_INFO32;

typedef struct
{
    ULONG NumberOfEntries;
    ULONG Reserved;
    ULONG NumberOfEntriesProcessed;
    ULONG CallTargetInfo;
    ULONG Section;
    ULONG64 FileOffset;
} CFG_CALL_TARGET_LIST_INFORMATION32;

static MEMORY_RANGE_ENTRY *memory_range_entry_array_32to64( const MEMORY_RANGE_ENTRY32 *addresses32,
                                                            ULONG count )
{
    MEMORY_RANGE_ENTRY *addresses;
    ULONG i;

    if (!addresses32 || !count) return NULL;
    addresses = Wow64AllocateTemp( sizeof(MEMORY_RANGE_ENTRY) * count );
    if (!addresses) return NULL;

    for (i = 0; i < count; i++)
    {
        addresses[i].VirtualAddress = ULongToPtr( addresses32[i].VirtualAddress );
        addresses[i].NumberOfBytes = addresses32[i].NumberOfBytes;
    }

    return addresses;
}

static NTSTATUS mem_extended_parameters_32to64( MEM_EXTENDED_PARAMETER **ret_params,
                                                const MEM_EXTENDED_PARAMETER32 *params32, ULONG *count,
                                                BOOL set_limit )
{
    ULONG i;
    MEM_EXTENDED_PARAMETER *params;
    MEM_ADDRESS_REQUIREMENTS *req;
    MEM_ADDRESS_REQUIREMENTS32 *req32 = NULL;

    if (!*count && params32) return STATUS_INVALID_PARAMETER;
    if (*count && !params32) return STATUS_INVALID_PARAMETER;
    if (*count >= 7) return STATUS_INVALID_PARAMETER;
    if (!*count && !set_limit)
    {
        *ret_params = NULL;
        return STATUS_SUCCESS;
    }

    params = Wow64AllocateTemp( (*count + 1) * sizeof(*params) + sizeof(*req) );
    if (!params) return STATUS_NO_MEMORY;
    memset( params, 0, (*count + 1) * sizeof(*params) + sizeof(*req) );
    req = (MEM_ADDRESS_REQUIREMENTS *)(params + *count + 1);

    for (i = 0; i < *count; i++)
    {
        params[i].Type = params32[i].Type;
        params[i].Reserved = params32[i].Reserved;
        switch (params[i].Type)
        {
        case MemExtendedParameterAddressRequirements:
            req32 = ULongToPtr( params32[i].Pointer );
            params[i].Pointer = req32 ? req : NULL;
            break;
        case MemExtendedParameterAttributeFlags:
        case MemExtendedParameterNumaNode:
        case MemExtendedParameterImageMachine:
            params[i].ULong64 = params32[i].ULong64;
            break;
        case MemExtendedParameterPartitionHandle:
        case MemExtendedParameterUserPhysicalHandle:
            params[i].Handle = LongToHandle( params32[i].Handle );
            break;
        default:
            params[i].ULong64 = params32[i].ULong64;
            break;
        }
    }

    if (req32)
    {
        if (set_limit)
        {
            if (req32->LowestStartingAddress > highest_user_address) return STATUS_INVALID_PARAMETER;
            if (req32->HighestEndingAddress > highest_user_address) return STATUS_INVALID_PARAMETER;
        }
        req->LowestStartingAddress = ULongToPtr( req32->LowestStartingAddress );
        req->HighestEndingAddress  = ULongToPtr( req32->HighestEndingAddress );
        req->Alignment             = req32->Alignment;
    }
    else if (set_limit)
    {
        req->LowestStartingAddress = NULL;
        req->HighestEndingAddress  = (void *)highest_user_address;
        req->Alignment             = 0;

        params[i].Type = MemExtendedParameterAddressRequirements;
        params[i].Reserved = 0;
        params[i].Pointer = req;
        *count = i + 1;
    }
    *ret_params = *count ? params : NULL;
    return STATUS_SUCCESS;
}

static BOOL is_target_wow64( HANDLE process )
{
    ULONG_PTR wow64_info = 0;
    if (RtlIsCurrentProcess( process )) return TRUE;
    if (!NtQueryInformationProcess( process, ProcessWow64Information, &wow64_info, sizeof(wow64_info), NULL ))
        return wow64_info != 0;
    return TRUE;
}

static NTSTATUS section_extended_parameters_32to64( MEM_EXTENDED_PARAMETER **ret_params,
                                                    const MEM_EXTENDED_PARAMETER32 *params32,
                                                    ULONG count )
{
    MEM_EXTENDED_PARAMETER *params;
    ULONG i;

    if (!count && params32) return STATUS_INVALID_PARAMETER;
    if (count && !params32) return STATUS_INVALID_PARAMETER;
    if (count >= 7) return STATUS_INVALID_PARAMETER;
    if (!count)
    {
        *ret_params = NULL;
        return STATUS_SUCCESS;
    }

    params = Wow64AllocateTemp( count * sizeof(*params) );
    if (!params) return STATUS_NO_MEMORY;
    for (i = 0; i < count; i++)
    {
        params[i].Type = params32[i].Type;
        params[i].Reserved = params32[i].Reserved;
        params[i].ULong64 = params32[i].ULong64;
    }
    *ret_params = params;
    return STATUS_SUCCESS;
}

/**********************************************************************
 *           wow64_NtAllocateVirtualMemory
 */
NTSTATUS WINAPI wow64_NtAllocateVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG_PTR zero_bits = get_ulong( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG type = get_ulong( &args );
    ULONG protect = get_ulong( &args );

    void *addr;
    SIZE_T size;
    BOOL is_current = RtlIsCurrentProcess( process );
    BOOL target_wow64 = is_target_wow64( process );
    ULONG_PTR effective_zero_bits;
    NTSTATUS status;

    if (!addr32 || !size32) return STATUS_ACCESS_VIOLATION;
    addr = ULongToPtr( *addr32 );
    size = *size32;

    if (!addr && (type & MEM_COMMIT)) type |= MEM_RESERVE;
    if (target_wow64)
    {
        if (*addr32 > highest_user_address) return STATUS_CONFLICTING_ADDRESSES;
        if (*addr32 + size > highest_user_address + 1) return STATUS_CONFLICTING_ADDRESSES;
        effective_zero_bits = get_zero_bits( zero_bits );
    }
    else
    {
        effective_zero_bits = zero_bits;
    }

    if (!is_current) send_cross_process_notification( process, CrossProcessPreVirtualAlloc,
                                                      addr, size, 3, type, protect, 0 );
    else if (pBTCpuNotifyMemoryAlloc) pBTCpuNotifyMemoryAlloc( addr, size, type, protect, FALSE, 0 );

    status = NtAllocateVirtualMemory( process, &addr, effective_zero_bits, &size, type, protect );

    if (!is_current) send_cross_process_notification( process, CrossProcessPostVirtualAlloc,
                                                      addr, size, 3, type, protect, status );
    else if (pBTCpuNotifyMemoryAlloc) pBTCpuNotifyMemoryAlloc( addr, size, type, protect, TRUE, status );

    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtAllocateVirtualMemoryEx
 */
NTSTATUS WINAPI wow64_NtAllocateVirtualMemoryEx( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG type = get_ulong( &args );
    ULONG protect = get_ulong( &args );
    MEM_EXTENDED_PARAMETER32 *params32 = get_ptr( &args );
    ULONG count = get_ulong( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;
    MEM_EXTENDED_PARAMETER *params64 = NULL;
    BOOL is_current = RtlIsCurrentProcess( process );
    BOOL target_wow64 = is_target_wow64( process );
    BOOL set_limit;

    if (!addr32 || !size32) return STATUS_ACCESS_VIOLATION;
    addr = ULongToPtr( *addr32 );
    size = *size32;
    set_limit = (!*addr32 && target_wow64 && !(type & (MEM_RESET | MEM_RESET_UNDO | MEM_REPLACE_PLACEHOLDER)));

    if (!addr && (type & MEM_COMMIT)) type |= MEM_RESERVE;

    if (target_wow64)
    {
        if (*addr32 > highest_user_address) return STATUS_CONFLICTING_ADDRESSES;
        if (*addr32 + size > highest_user_address + 1) return STATUS_CONFLICTING_ADDRESSES;
    }
    if ((status = mem_extended_parameters_32to64( &params64, params32, &count, set_limit ))) return status;

    if (!is_current) send_cross_process_notification( process, CrossProcessPreVirtualAlloc,
                                                      addr, size, 3, type, protect, 0 );
    else if (pBTCpuNotifyMemoryAlloc) pBTCpuNotifyMemoryAlloc( addr, size, type, protect, FALSE, 0 );

    status = NtAllocateVirtualMemoryEx( process, &addr, &size, type, protect, params64, count );

    if (!is_current) send_cross_process_notification( process, CrossProcessPostVirtualAlloc,
                                                      addr, size, 3, type, protect, status );
    else if (pBTCpuNotifyMemoryAlloc) pBTCpuNotifyMemoryAlloc( addr, size, type, protect, TRUE, status );

    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtAreMappedFilesTheSame
 */
NTSTATUS WINAPI wow64_NtAreMappedFilesTheSame( UINT *args )
{
    void *ptr1 = get_ptr( &args );
    void *ptr2 = get_ptr( &args );

    return NtAreMappedFilesTheSame( ptr1, ptr2 );
}


/**********************************************************************
 *           wow64_NtCreateSectionEx
 */
NTSTATUS WINAPI wow64_NtCreateSectionEx( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    const LARGE_INTEGER *size = get_ptr( &args );
    ULONG protect = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    HANDLE file = get_handle( &args );
    MEM_EXTENDED_PARAMETER32 *params32 = get_ptr( &args );
    ULONG count = get_ulong( &args );

    MEM_EXTENDED_PARAMETER *params64;
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    if ((status = section_extended_parameters_32to64( &params64, params32, count ))) return status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtCreateSectionEx( &handle, access, objattr_32to64( &attr, attr32 ),
                                size, protect, flags, file, params64, count );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtFlushInstructionCache
 */
NTSTATUS WINAPI wow64_NtFlushInstructionCache( UINT *args )
{
    HANDLE process = get_handle( &args );
    const void *addr = get_ptr( &args );
    SIZE_T size = get_ulong( &args );

    if (RtlIsCurrentProcess( process ))
    {
        if (pBTCpuFlushInstructionCache2) pBTCpuFlushInstructionCache2( addr, size );
    }
    else send_cross_process_notification( process, CrossProcessFlushCache, addr, size, 0 );

    return NtFlushInstructionCache( process, addr, size );
}


/**********************************************************************
 *           wow64_NtFlushVirtualMemory
 */
NTSTATUS WINAPI wow64_NtFlushVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    IO_STATUS_BLOCK32 *io32 = get_ptr( &args );
    IO_STATUS_BLOCK io;

    void *addr;
    SIZE_T size;
    NTSTATUS status;

    if (io32)
    {
        io.Status = io32->Status;
        io.Information = io32->Information;
    }
    status = NtFlushVirtualMemory( process, (const void **)addr_32to64( &addr, addr32 ),
                                   size_32to64( &size, size32 ), io32 ? &io : NULL );
    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
        if (io32)
        {
            io32->Status = io.Status;
            io32->Information = min( io.Information, MAXDWORD );
        }
    }
    return status;
}


/**********************************************************************
 *           wow64_NtFreeVirtualMemory
 */
NTSTATUS WINAPI wow64_NtFreeVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG type = get_ulong( &args );

    void *addr;
    SIZE_T size;
    BOOL is_current = RtlIsCurrentProcess( process );
    NTSTATUS status;

    if (!addr32 || !size32) return STATUS_ACCESS_VIOLATION;
    addr = ULongToPtr( *addr32 );
    size = *size32;

    if (!is_current) send_cross_process_notification( process, CrossProcessPreVirtualFree,
                                                      addr, size, 2, type, 0 );
    else if (pBTCpuNotifyMemoryFree) pBTCpuNotifyMemoryFree( addr, size, type, FALSE, 0 );

    status = NtFreeVirtualMemory( process, &addr, &size, type );

    if (!is_current) send_cross_process_notification( process, CrossProcessPostVirtualFree,
                                                      addr, size, 2, type, status );
    else if (pBTCpuNotifyMemoryFree) pBTCpuNotifyMemoryFree( addr, size, type, TRUE, status );

    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtGetNlsSectionPtr
 */
NTSTATUS WINAPI wow64_NtGetNlsSectionPtr( UINT *args )
{
    ULONG type = get_ulong( &args );
    ULONG id = get_ulong( &args );
    void *unknown = get_ptr( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;

    status = NtGetNlsSectionPtr( type, id, unknown, addr_32to64( &addr, addr32 ),
                                 size_32to64( &size, size32 ));
    if (!status)
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtGetWriteWatch
 */
NTSTATUS WINAPI wow64_NtGetWriteWatch( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG flags = get_ulong( &args );
    void *base = get_ptr( &args );
    SIZE_T size = get_ulong( &args );
    ULONG *addr_ptr = get_ptr( &args );
    ULONG *count_ptr = get_ptr( &args );
    ULONG *granularity = get_ptr( &args );

    ULONG_PTR i, count, max_pages;
    void *stack_addrs[512];
    void **addresses;
    NTSTATUS status;

    if (flags & ~WRITE_WATCH_FLAG_RESET) return STATUS_INVALID_PARAMETER_2;
    if (!size) return STATUS_INVALID_PARAMETER_4;
    if (!count_ptr || !granularity) return STATUS_ACCESS_VIOLATION;
    count = *count_ptr;
    if (!count) return STATUS_INVALID_PARAMETER_6;
    if (!addr_ptr || count > (0xffffffffu / sizeof(ULONG)) ||
        (ULONG64)(ULONG_PTR)addr_ptr + (ULONG64)count * sizeof(ULONG) > 0x100000000ULL)
        return STATUS_ACCESS_VIOLATION;
    {
        char *p = (char *)addr_ptr;
        SIZE_T rem = count * sizeof(ULONG);

        while (rem > 0x1000)
        {
            __atomic_fetch_or( p, 0, __ATOMIC_RELAXED );
            p += 0x1000;
            rem -= 0x1000;
        }
        __atomic_fetch_or( &p[0], 0, __ATOMIC_RELAXED );
        __atomic_fetch_or( &p[rem - 1], 0, __ATOMIC_RELAXED );
    }

    max_pages = ((((ULONG64)(ULONG_PTR)base & 0xfff) + (ULONG64)size + 0xfff) >> 12);
    if (!max_pages) max_pages = 1;
    if (count > max_pages) count = max_pages;

    addresses = (count <= ARRAY_SIZE(stack_addrs)) ? stack_addrs : Wow64AllocateTemp( count * sizeof(*addresses) );
    if (!addresses) return STATUS_NO_MEMORY;
    if (!(status = NtGetWriteWatch( handle, flags, base, size, addresses, &count, granularity )))
    {
        for (i = 0; i < count; i++) addr_ptr[i] = PtrToUlong( addresses[i] );
        *count_ptr = count;
    }
    return status;
}


/**********************************************************************
 *           wow64_NtInitializeNlsFiles
 */
NTSTATUS WINAPI wow64_NtInitializeNlsFiles( UINT *args )
{
    ULONG *addr32 = get_ptr( &args );
    LCID *lcid = get_ptr( &args );
    LARGE_INTEGER *size = get_ptr( &args );

    void *addr;
    NTSTATUS status;

    status = NtInitializeNlsFiles( addr_32to64( &addr, addr32 ), lcid, size );
    if (!status) put_addr( addr32, addr );
    return status;
}


/**********************************************************************
 *           wow64_NtLockVirtualMemory
 */
NTSTATUS WINAPI wow64_NtLockVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG unknown = get_ulong( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;

    status = NtLockVirtualMemory( process, addr_32to64( &addr, addr32 ),
                                  size_32to64( &size, size32 ), unknown );
    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


static void notify_map_view_of_section( HANDLE handle, void *addr, SIZE_T size, ULONG alloc,
                                        ULONG protect, NTSTATUS *ret_status )
{
    SECTION_IMAGE_INFORMATION info;
    NTSTATUS status;

    if (!NtCurrentTeb()->Tib.ArbitraryUserPointer) return;
    if (NtQuerySection( handle, SectionImageInformation, &info, sizeof(info), NULL )) return;
    if (info.Machine != current_machine) return;
    init_image_mapping( addr );
    if (!pBTCpuNotifyMapViewOfSection) return;
    status = pBTCpuNotifyMapViewOfSection( NULL, addr, NULL, size, alloc, protect );
    if (NT_SUCCESS(status)) return;
    NtUnmapViewOfSection( GetCurrentProcess(), addr );
    *ret_status = status;
}

/**********************************************************************
 *           wow64_NtMapViewOfSection
 */
NTSTATUS WINAPI wow64_NtMapViewOfSection( UINT *args )
{
    HANDLE handle = get_handle( &args );
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG_PTR zero_bits = get_ulong( &args );
    SIZE_T commit = get_ulong( &args );
    const LARGE_INTEGER *offset = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    SECTION_INHERIT inherit = get_ulong( &args );
    ULONG alloc = get_ulong( &args );
    ULONG protect = get_ulong( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;
    BOOL is_current = RtlIsCurrentProcess( process );
    BOOL target_wow64 = is_target_wow64( process );
    void *prev = NtCurrentTeb()->Tib.ArbitraryUserPointer;

    if (target_wow64 && addr32)
    {
        if (*addr32 > highest_user_address) return STATUS_INVALID_PARAMETER;
        if (size32 && *addr32 + (SIZE_T)*size32 > highest_user_address + 1) return STATUS_CONFLICTING_ADDRESSES;
    }
    NtCurrentTeb()->Tib.ArbitraryUserPointer = ULongToPtr( NtCurrentTeb32()->Tib.ArbitraryUserPointer );
    status = NtMapViewOfSection( handle, process, addr_32to64( &addr, addr32 ),
                                 target_wow64 ? get_zero_bits( zero_bits ) : zero_bits,
                                 commit, offset, size_32to64( &size, size32 ), inherit, alloc, protect );
    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
        if (is_current)
            notify_map_view_of_section( handle, addr, size, alloc, protect, &status );
    }
    NtCurrentTeb()->Tib.ArbitraryUserPointer = prev;
    return status;
}

/**********************************************************************
 *           wow64_NtMapViewOfSectionEx
 */
NTSTATUS WINAPI wow64_NtMapViewOfSectionEx( UINT *args )
{
    HANDLE handle = get_handle( &args );
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    const LARGE_INTEGER *offset = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG alloc = get_ulong( &args );
    ULONG protect = get_ulong( &args );
    MEM_EXTENDED_PARAMETER32 *params32 = get_ptr( &args );
    ULONG count = get_ulong( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;
    MEM_EXTENDED_PARAMETER *params64 = NULL;
    BOOL is_current = RtlIsCurrentProcess( process );
    BOOL target_wow64 = is_target_wow64( process );
    BOOL set_limit = (addr32 && !*addr32 && target_wow64 && !(alloc & MEM_REPLACE_PLACEHOLDER));
    void *prev = NtCurrentTeb()->Tib.ArbitraryUserPointer;

    if (target_wow64 && addr32)
    {
        if (*addr32 > highest_user_address) return STATUS_INVALID_PARAMETER;
        if (size32 && *addr32 + (SIZE_T)*size32 > highest_user_address + 1) return STATUS_CONFLICTING_ADDRESSES;
    }
    if ((status = mem_extended_parameters_32to64( &params64, params32, &count, set_limit ))) return status;

    NtCurrentTeb()->Tib.ArbitraryUserPointer = ULongToPtr( NtCurrentTeb32()->Tib.ArbitraryUserPointer );
    status = NtMapViewOfSectionEx( handle, process, addr_32to64( &addr, addr32 ), offset,
                                   size_32to64( &size, size32 ), alloc, protect, params64, count );
    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
        if (is_current) notify_map_view_of_section( handle, addr, size, alloc, protect, &status );
    }
    NtCurrentTeb()->Tib.ArbitraryUserPointer = prev;
    return status;
}

/**********************************************************************
 *           wow64_NtProtectVirtualMemory
 */
NTSTATUS WINAPI wow64_NtProtectVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG new_prot = get_ulong( &args );
    ULONG *old_prot = get_ptr( &args );

    void *addr;
    SIZE_T size;
    BOOL is_current = RtlIsCurrentProcess( process );
    NTSTATUS status;

    if (!addr32 || !size32) return NtProtectVirtualMemory( process, addr_32to64( &addr, addr32 ),
                                                           size_32to64( &size, size32 ), new_prot, old_prot );
    addr = ULongToPtr( *addr32 );
    size = *size32;

    if (!is_current) send_cross_process_notification( process, CrossProcessPreVirtualProtect,
                                                      addr, size, 2, new_prot, 0 );
    else if (pBTCpuNotifyMemoryProtect) pBTCpuNotifyMemoryProtect( addr, size, new_prot, FALSE, 0 );

    status = NtProtectVirtualMemory( process, &addr, &size, new_prot, old_prot );

    if (!is_current) send_cross_process_notification( process, CrossProcessPostVirtualProtect,
                                                      addr, size, 2, new_prot, status );
    else if (pBTCpuNotifyMemoryProtect) pBTCpuNotifyMemoryProtect( addr, size, new_prot, TRUE, status );

    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtQueryVirtualMemory
 */
NTSTATUS WINAPI wow64_NtQueryVirtualMemory( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void *addr = get_ptr( &args );
    MEMORY_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    SIZE_T res_len = 0;
    BOOL write_retlen = FALSE;
    NTSTATUS status;

    switch (class)
    {
    case MemoryBasicInformation:
    case MemoryPrivilegedBasicInformation:
        if (len < sizeof(MEMORY_BASIC_INFORMATION32))
            status = STATUS_INFO_LENGTH_MISMATCH;
        else if ((ULONG_PTR)addr > 0xfffeffff)
            status = STATUS_INVALID_PARAMETER;
        else
        {
            MEMORY_BASIC_INFORMATION info;
            MEMORY_BASIC_INFORMATION32 *info32 = ptr;
            ULONG_PTR limit = highest_user_address;

            if (!RtlIsCurrentProcess( handle ))
            {
                ULONG_PTR wow64_info = 0;
                if (!NtQueryInformationProcess( handle, ProcessWow64Information, &wow64_info, sizeof(wow64_info), NULL ) && !wow64_info)
                    limit = 0xfffeffff;
            }
            if ((ULONG_PTR)addr > limit)
            {
                status = STATUS_INVALID_PARAMETER;
            }
            else if (!(status = NtQueryVirtualMemory( handle, addr, class, &info, sizeof(info), &res_len )))
            {
                if (!ptr) return STATUS_ACCESS_VIOLATION;
                if (info.BaseAddress == (void *)0x7fff0000 && limit == 0x7ffeffff)
                {
                    status = STATUS_INVALID_PARAMETER;
                }
                else
                {
                    info32->BaseAddress = PtrToUlong( info.BaseAddress );
                    info32->AllocationBase = PtrToUlong( info.AllocationBase );
                    info32->AllocationProtect = info.AllocationProtect;
                    info32->RegionSize = min( info.RegionSize, (SIZE_T)MAXDWORD );
                    info32->State = info.State;
                    info32->Protect = info.Protect;
                    info32->Type = info.Type;
                    if ((ULONG_PTR)info.BaseAddress + info.RegionSize > limit)
                        info32->RegionSize = (ULONG)(limit - (ULONG_PTR)info.BaseAddress + 1);
                    res_len = sizeof(MEMORY_BASIC_INFORMATION32);
                    write_retlen = TRUE;
                }
            }
        }
        break;

    case MemoryWorkingSetInformation:
    {
        ULONG *info32 = ptr;
        ULONG max_entries32;
        SIZE_T buf64_len;
        MEMORY_WORKING_SET_INFORMATION *info64;

        if (len < sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!ptr) return STATUS_ACCESS_VIOLATION;
        max_entries32 = (len - sizeof(ULONG)) / sizeof(ULONG);
        buf64_len = FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo) +
                    (SIZE_T)max_entries32 * sizeof(MEMORY_WORKING_SET_BLOCK);
        info64 = Wow64AllocateTemp( buf64_len );
        if (!info64) return STATUS_NO_MEMORY;

        status = NtQueryVirtualMemory( handle, addr, class, info64, buf64_len, &res_len );
        if (status == STATUS_SUCCESS || status == STATUS_INFO_LENGTH_MISMATCH)
        {
            ULONG out_count = 0, i;
            ULONG avail = (status == STATUS_SUCCESS) ? (ULONG)min( info64->NumberOfEntries, (ULONG_PTR)max_entries32 ) : 0;
            for (i = 0; i < avail; i++)
            {
                if (info64->WorkingSetInfo[i].VirtualPage <= 0xfffff)
                    info32[1 + out_count++] = (ULONG)info64->WorkingSetInfo[i].Flags;
            }
            if (status == STATUS_SUCCESS)
            {
                info32[0] = out_count;
                res_len = sizeof(ULONG) + (SIZE_T)out_count * sizeof(ULONG);
            }
            else
            {
                ULONG req_entries = (ULONG)min( info64->NumberOfEntries, (ULONG_PTR)MAXDWORD );
                info32[0] = req_entries;
                res_len = sizeof(ULONG) + (SIZE_T)req_entries * sizeof(ULONG);
            }
            write_retlen = TRUE;
        }
        break;
    }

    case MemoryMappedFilenameInformation:  /* MEMORY_SECTION_NAME */
    {
        MEMORY_SECTION_NAME *info;
        MEMORY_SECTION_NAME32 *info32 = ptr;
        SIZE_T size = len + sizeof(*info) - sizeof(*info32);

        if (len && !ptr) return STATUS_ACCESS_VIOLATION;
        info = Wow64AllocateTemp( size );
        if (!info) return STATUS_NO_MEMORY;
        status = NtQueryVirtualMemory( handle, addr, class, info, size, &res_len );
        if (!status)
        {
            if (len < sizeof(*info32))
            {
                status = STATUS_INFO_LENGTH_MISMATCH;
            }
            else
            {
                info32->SectionFileName.Length = info->SectionFileName.Length;
                info32->SectionFileName.MaximumLength = info->SectionFileName.MaximumLength;
                info32->SectionFileName.Buffer = PtrToUlong( info32 + 1 );
                memcpy( info32 + 1, info->SectionFileName.Buffer, info->SectionFileName.MaximumLength );
            }
        }
        if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW || status == STATUS_INFO_LENGTH_MISMATCH)
        {
            if (res_len >= sizeof(*info) - sizeof(*info32))
                res_len -= sizeof(*info) - sizeof(*info32);
            write_retlen = TRUE;
        }
        break;
    }

    case MemoryRegionInformation:
    case MemoryRegionInformationEx:
    {
        SIZE_T min_len32 = (class == MemoryRegionInformationEx)
            ? FIELD_OFFSET(MEMORY_REGION_INFORMATION32, PartitionId)
            : FIELD_OFFSET(MEMORY_REGION_INFORMATION32, CommitSize);
        if (len < min_len32)
            status = STATUS_INFO_LENGTH_MISMATCH;
        else if ((ULONG_PTR)addr > highest_user_address)
            status = STATUS_INVALID_PARAMETER;
        else
        {
            MEMORY_REGION_INFORMATION info;
            MEMORY_REGION_INFORMATION32 local32;
            SIZE_T out_len32;

            if (!ptr) return STATUS_ACCESS_VIOLATION;
            if (!(status = NtQueryVirtualMemory( handle, addr, class, &info, sizeof(info), &res_len )))
            {
                local32.AllocationBase = PtrToUlong( info.AllocationBase );
                local32.AllocationProtect = info.AllocationProtect;
                local32.RegionType = info.RegionType;
                local32.RegionSize = min( info.RegionSize, (SIZE_T)MAXDWORD );
                local32.CommitSize = min( info.CommitSize, (SIZE_T)MAXDWORD );
                local32.PartitionId = (ULONG)info.PartitionId;
                local32.NodePreference = (ULONG)info.NodePreference;
                if ((ULONG_PTR)info.AllocationBase + info.RegionSize > highest_user_address)
                    local32.RegionSize = (ULONG)(highest_user_address - (ULONG_PTR)info.AllocationBase + 1);

                if (len >= sizeof(local32))
                    out_len32 = sizeof(local32);
                else if (len >= FIELD_OFFSET(MEMORY_REGION_INFORMATION32, NodePreference))
                    out_len32 = FIELD_OFFSET(MEMORY_REGION_INFORMATION32, NodePreference);
                else if (len >= FIELD_OFFSET(MEMORY_REGION_INFORMATION32, PartitionId))
                    out_len32 = FIELD_OFFSET(MEMORY_REGION_INFORMATION32, PartitionId);
                else
                    out_len32 = FIELD_OFFSET(MEMORY_REGION_INFORMATION32, CommitSize);

                memcpy( ptr, &local32, out_len32 );
                res_len = out_len32;
                write_retlen = TRUE;
            }
        }
        break;
    }

    case MemoryWorkingSetExInformation:  /* MEMORY_WORKING_SET_EX_INFORMATION */
    {
        MEMORY_WORKING_SET_EX_INFORMATION32 *info32 = ptr;
        MEMORY_WORKING_SET_EX_INFORMATION *info;
        ULONG i, count = len / sizeof(*info32);

        if (len < sizeof(*info32)) return STATUS_INFO_LENGTH_MISMATCH;
        if (addr) return STATUS_INVALID_PARAMETER;
        if (!ptr) return STATUS_ACCESS_VIOLATION;

        info = Wow64AllocateTemp( count * sizeof(*info) );
        if (!info) return STATUS_NO_MEMORY;
        for (i = 0; i < count; i++) info[i].VirtualAddress = ULongToPtr( info32[i].VirtualAddress );
        if (!(status = NtQueryVirtualMemory( handle, addr, class, info, count * sizeof(*info), &res_len )))
        {
            count = res_len / sizeof(*info);
            for (i = 0; i < count; i++)
                info32[i].VirtualAttributes.Flags = info32[i].VirtualAddress ? (ULONG)info[i].VirtualAttributes.Flags : 0;
            res_len = count * sizeof(*info32);
            write_retlen = TRUE;
        }
        break;
    }

    case MemorySharedCommitInformation:
    {
        MEMORY_SHARED_COMMIT_INFORMATION info;

        if (len < sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!ptr) return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)addr > highest_user_address)
            status = STATUS_INVALID_PARAMETER;
        else if (!(status = NtQueryVirtualMemory( handle, addr, class, &info, sizeof(info), &res_len )))
        {
            put_size( ptr, info.CommitSize );
            res_len = sizeof(ULONG);
            write_retlen = TRUE;
        }
        break;
    }

    case MemoryImageInformation: /* MEMORY_IMAGE_INFORMATION */
    {
        if (len < sizeof(MEMORY_IMAGE_INFORMATION32)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!ptr) return STATUS_ACCESS_VIOLATION;

        if ((ULONG_PTR)addr > highest_user_address) status = STATUS_INVALID_PARAMETER;
        else
        {
            MEMORY_IMAGE_INFORMATION info;
            MEMORY_IMAGE_INFORMATION32 *info32 = ptr;

            if (!(status = NtQueryVirtualMemory( handle, addr, class, &info, sizeof(info), &res_len )))
            {
                info32->ImageBase   = PtrToUlong( info.ImageBase );
                info32->SizeOfImage = min( info.SizeOfImage, (SIZE_T)MAXDWORD );
                info32->ImageFlags  = info.ImageFlags;
                res_len = sizeof(MEMORY_IMAGE_INFORMATION32);
                write_retlen = TRUE;
            }
        }
        break;
    }

    case MemoryBadInformation:
        status = NtQueryVirtualMemory( handle, addr, class, ptr, len, &res_len );
        if (!status) write_retlen = TRUE;
        break;

    case MemoryBadInformationAllProcesses:
        return STATUS_NOT_SUPPORTED;

    case MemoryWineLoadUnixLibWow64:
    case MemoryWineLoadUnixLibByNameWow64:
        return STATUS_INVALID_INFO_CLASS;

    case MemoryWineLoadUnixLib:
        status = NtQueryVirtualMemory( handle, addr, MemoryWineLoadUnixLibWow64, ptr, len, &res_len );
        break;
    case MemoryWineLoadUnixLibByName:
    {
        UNICODE_STRING32 *str32 = addr;
        UNICODE_STRING str;

        status = NtQueryVirtualMemory( handle, unicode_str_32to64( &str, str32 ),
                                       MemoryWineLoadUnixLibByNameWow64, ptr, len, &res_len );
        break;
    }
    case MemoryWineUnloadUnixLib:
        status = NtQueryVirtualMemory( handle, addr, class, ptr, len, &res_len );
        break;

    default:
        FIXME( "unsupported class %u\n", class );
        return STATUS_INVALID_INFO_CLASS;
    }
    if (write_retlen) put_size( retlen, res_len );
    return status;
}


/**********************************************************************
 *           wow64_NtReadVirtualMemory
 */
NTSTATUS WINAPI wow64_NtReadVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    const void *addr = get_ptr( &args );
    void *buffer = get_ptr( &args );
    SIZE_T size = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    SIZE_T ret_size = 0;
    NTSTATUS status;

    if (retlen) ret_size = *retlen;
    status = NtReadVirtualMemory( process, addr, buffer, size, retlen ? &ret_size : NULL );
    if (retlen && (NT_SUCCESS(status) || status == STATUS_PARTIAL_COPY || status == STATUS_ACCESS_VIOLATION))
        put_size( retlen, ret_size );
    return status;
}


/**********************************************************************
 *           wow64_NtResetWriteWatch
 */
NTSTATUS WINAPI wow64_NtResetWriteWatch( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *base = get_ptr( &args );
    SIZE_T size = get_ulong( &args );

    return NtResetWriteWatch( process, base, size );
}


/**********************************************************************
 *           wow64_NtSetInformationVirtualMemory
 */
NTSTATUS WINAPI wow64_NtSetInformationVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    VIRTUAL_MEMORY_INFORMATION_CLASS info_class = get_ulong( &args );
    ULONG count = get_ulong( &args );
    MEMORY_RANGE_ENTRY32 *addresses32 = get_ptr( &args );
    PVOID ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );

    MEMORY_RANGE_ENTRY *addresses;

    switch (info_class)
    {
    case VmPrefetchInformation:
    case VmPagePriorityInformation:
    case VmPageDirtyStateInformation:
    case VmImageHotPatchInformation:
    case VmPhysicalContiguityInformation:
    case VmVirtualMachinePrepopulateInformation:
    case VmRemoveFromWorkingSetInformation:
        if (!count) return STATUS_INVALID_PARAMETER_3;
        if (!addresses32) return STATUS_ACCESS_VIOLATION;
        addresses = memory_range_entry_array_32to64( addresses32, count );
        if (!addresses) return STATUS_NO_MEMORY;
        return NtSetInformationVirtualMemory( process, info_class, count, addresses, ptr, len );

    case VmCfgCallTargetInformation:
    {
        CFG_CALL_TARGET_LIST_INFORMATION32 *cfg32 = ptr;
        CFG_CALL_TARGET_LIST_INFORMATION cfg64;
        CFG_CALL_TARGET_INFO32 *entries32;
        CFG_CALL_TARGET_INFO *entries64 = NULL;
        ULONG *processed32;
        ULONG processed64 = 0;
        ULONG i;
        NTSTATUS status;

        if (!ptr) return STATUS_INVALID_PARAMETER_5;
        if (len != sizeof(*cfg32)) return STATUS_INVALID_PARAMETER_6;
        if (!count) return STATUS_INVALID_PARAMETER_3;
        if (!addresses32) return STATUS_ACCESS_VIOLATION;
        addresses = memory_range_entry_array_32to64( addresses32, count );
        if (!addresses) return STATUS_NO_MEMORY;

        entries32 = ULongToPtr( cfg32->CallTargetInfo );
        processed32 = ULongToPtr( cfg32->NumberOfEntriesProcessed );
        if (cfg32->NumberOfEntries && entries32)
        {
            entries64 = Wow64AllocateTemp( cfg32->NumberOfEntries * sizeof(*entries64) );
            if (!entries64) return STATUS_NO_MEMORY;
            for (i = 0; i < cfg32->NumberOfEntries; i++)
            {
                entries64[i].Offset = entries32[i].Offset;
                entries64[i].Flags = entries32[i].Flags;
            }
        }
        cfg64.NumberOfEntries = cfg32->NumberOfEntries;
        cfg64.Reserved = cfg32->Reserved;
        cfg64.NumberOfEntriesProcessed = processed32 ? &processed64 : NULL;
        cfg64.CallTargetInfo = entries64;
        cfg64.Section = LongToHandle( cfg32->Section );
        cfg64.FileOffset = cfg32->FileOffset;

        status = NtSetInformationVirtualMemory( process, info_class, count, addresses, &cfg64, sizeof(cfg64) );
        if (NT_SUCCESS(status))
        {
            if (processed32) *processed32 = (ULONG)min( processed64, (ULONG_PTR)MAXDWORD );
            if (entries64 && entries32)
            {
                for (i = 0; i < cfg32->NumberOfEntries; i++)
                    entries32[i].Flags = (ULONG)entries64[i].Flags;
            }
        }
        return status;
    }

    default:
        FIXME( "(%p,info_class=%u,%lu,%p,%p,%lu): not implemented\n",
               process, info_class, count, addresses32, ptr, len );
        return STATUS_INVALID_PARAMETER_2;
    }
}


/**********************************************************************
 *           wow64_NtSetLdtEntries
 */
NTSTATUS WINAPI wow64_NtSetLdtEntries( UINT *args )
{
    ULONG sel1 = get_ulong( &args );
    ULONG entry1_low = get_ulong( &args );
    ULONG entry1_high = get_ulong( &args );
    ULONG sel2 = get_ulong( &args );
    ULONG entry2_low = get_ulong( &args );
    ULONG entry2_high = get_ulong( &args );

    return NtSetLdtEntries( sel1, entry1_low, entry1_high, sel2, entry2_low, entry2_high );
}


/**********************************************************************
 *           wow64_NtUnlockVirtualMemory
 */
NTSTATUS WINAPI wow64_NtUnlockVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *addr32 = get_ptr( &args );
    ULONG *size32 = get_ptr( &args );
    ULONG unknown = get_ulong( &args );

    void *addr;
    SIZE_T size;
    NTSTATUS status;

    status = NtUnlockVirtualMemory( process, addr_32to64( &addr, addr32 ),
                                    size_32to64( &size, size32 ), unknown );
    if (NT_SUCCESS(status))
    {
        put_addr( addr32, addr );
        put_size( size32, size );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtUnmapViewOfSection
 */
NTSTATUS WINAPI wow64_NtUnmapViewOfSection( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *addr = get_ptr( &args );

    BOOL is_current = RtlIsCurrentProcess( process );
    NTSTATUS status;

    if (is_current && pBTCpuNotifyUnmapViewOfSection) pBTCpuNotifyUnmapViewOfSection( addr, FALSE, 0 );
    status = NtUnmapViewOfSection( process, addr );
    if (is_current && pBTCpuNotifyUnmapViewOfSection) pBTCpuNotifyUnmapViewOfSection( addr, TRUE, status );
    return status;
}


/**********************************************************************
 *           wow64_NtUnmapViewOfSectionEx
 */
NTSTATUS WINAPI wow64_NtUnmapViewOfSectionEx( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *addr = get_ptr( &args );
    ULONG flags = get_ulong( &args );

    BOOL is_current = RtlIsCurrentProcess( process );
    NTSTATUS status;

    if (is_current && pBTCpuNotifyUnmapViewOfSection) pBTCpuNotifyUnmapViewOfSection( addr, FALSE, 0 );
    status = NtUnmapViewOfSectionEx( process, addr, flags );
    if (is_current && pBTCpuNotifyUnmapViewOfSection) pBTCpuNotifyUnmapViewOfSection( addr, TRUE, status );
    return status;
}


/**********************************************************************
 *           wow64_NtWow64AllocateVirtualMemory64
 */
NTSTATUS WINAPI wow64_NtWow64AllocateVirtualMemory64( UINT *args )
{
    HANDLE process = get_handle( &args );
    void **addr = get_ptr( &args );
    ULONG_PTR zero_bits = get_ulong64( &args );
    SIZE_T *size = get_ptr( &args );
    ULONG type = get_ulong( &args );
    ULONG protect = get_ulong( &args );

    return NtAllocateVirtualMemory( process, addr, zero_bits, size, type, protect );
}


/**********************************************************************
 *           wow64_NtWow64ReadVirtualMemory64
 */
NTSTATUS WINAPI wow64_NtWow64ReadVirtualMemory64( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *addr = (void *)(ULONG_PTR)get_ulong64( &args );
    void *buffer = get_ptr( &args );
    SIZE_T size = get_ulong64( &args );
    SIZE_T *ret_size = get_ptr( &args );

    return NtReadVirtualMemory( process, addr, buffer, size, ret_size );
}


/**********************************************************************
 *           wow64_NtWow64WriteVirtualMemory64
 */
NTSTATUS WINAPI wow64_NtWow64WriteVirtualMemory64( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *addr = (void *)(ULONG_PTR)get_ulong64( &args );
    const void *buffer = get_ptr( &args );
    SIZE_T size = get_ulong64( &args );
    SIZE_T *ret_size = get_ptr( &args );

    return NtWriteVirtualMemory( process, addr, buffer, size, ret_size );
}


/**********************************************************************
 *           wow64_NtWriteVirtualMemory
 */
NTSTATUS WINAPI wow64_NtWriteVirtualMemory( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *addr = get_ptr( &args );
    const void *buffer = get_ptr( &args );
    SIZE_T size = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    SIZE_T ret_size = 0;
    NTSTATUS status;

    if (retlen) ret_size = *retlen;
    status = NtWriteVirtualMemory( process, addr, buffer, size, retlen ? &ret_size : NULL );
    if (retlen && (NT_SUCCESS(status) || status == STATUS_PARTIAL_COPY || status == STATUS_ACCESS_VIOLATION))
        put_size( retlen, ret_size );
    return status;
}


/**********************************************************************
 *           wow64_NtReadVirtualMemoryEx
 */
NTSTATUS WINAPI wow64_NtReadVirtualMemoryEx( UINT *args )
{
    HANDLE process = get_handle( &args );
    const void *addr = get_ptr( &args );
    void *buffer = get_ptr( &args );
    SIZE_T size = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );
    ULONG flags = get_ulong( &args );

    SIZE_T ret_size = 0;
    NTSTATUS status;

    if (retlen) ret_size = *retlen;
    status = NtReadVirtualMemoryEx( process, addr, buffer, size, retlen ? &ret_size : NULL, flags );
    if (retlen && (NT_SUCCESS(status) || status == STATUS_PARTIAL_COPY || status == STATUS_ACCESS_VIOLATION))
        put_size( retlen, ret_size );
    return status;
}


/**********************************************************************
 *           wow64_NtExtendSection
 */
NTSTATUS WINAPI wow64_NtExtendSection( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *new_size = get_ptr( &args );

    return NtExtendSection( handle, new_size );
}


/**********************************************************************
 *           wow64_NtAllocateUserPhysicalPages
 */
NTSTATUS WINAPI wow64_NtAllocateUserPhysicalPages( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *num_pages32 = get_ptr( &args );
    ULONG *pfn_array32 = get_ptr( &args );

    ULONG_PTR num_pages, i;
    ULONG_PTR *pfn_array64;
    NTSTATUS status;

    if (!num_pages32) return STATUS_ACCESS_VIOLATION;
    num_pages = *num_pages32;
    if (!num_pages) return STATUS_INVALID_PARAMETER;
    if (!pfn_array32) return STATUS_ACCESS_VIOLATION;

    pfn_array64 = Wow64AllocateTemp( num_pages * sizeof(*pfn_array64) );
    if (!pfn_array64) return STATUS_NO_MEMORY;

    status = NtAllocateUserPhysicalPages( process, &num_pages, pfn_array64 );
    *num_pages32 = (ULONG)min( num_pages, (ULONG_PTR)~0u );
    if (NT_SUCCESS(status))
    {
        for (i = 0; i < num_pages; i++)
            pfn_array32[i] = (ULONG)pfn_array64[i];
    }
    return status;
}


/**********************************************************************
 *           wow64_NtAllocateUserPhysicalPagesEx
 */
NTSTATUS WINAPI wow64_NtAllocateUserPhysicalPagesEx( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *num_pages32 = get_ptr( &args );
    ULONG *pfn_array32 = get_ptr( &args );
    const MEM_EXTENDED_PARAMETER32 *params32 = get_ptr( &args );
    ULONG count = get_ulong( &args );

    MEM_EXTENDED_PARAMETER *params = NULL;
    ULONG_PTR num_pages, i;
    ULONG_PTR *pfn_array64;
    NTSTATUS status;

    if ((status = section_extended_parameters_32to64( &params, params32, count )))
        return status;

    if (!num_pages32) return STATUS_ACCESS_VIOLATION;
    num_pages = *num_pages32;
    if (!num_pages) return STATUS_INVALID_PARAMETER;
    if (!pfn_array32) return STATUS_ACCESS_VIOLATION;

    pfn_array64 = Wow64AllocateTemp( num_pages * sizeof(*pfn_array64) );
    if (!pfn_array64) return STATUS_NO_MEMORY;

    status = NtAllocateUserPhysicalPagesEx( process, &num_pages, pfn_array64, params, count );
    *num_pages32 = (ULONG)min( num_pages, (ULONG_PTR)~0u );
    if (NT_SUCCESS(status))
    {
        for (i = 0; i < num_pages; i++)
            pfn_array32[i] = (ULONG)pfn_array64[i];
    }
    return status;
}


/**********************************************************************
 *           wow64_NtFreeUserPhysicalPages
 */
NTSTATUS WINAPI wow64_NtFreeUserPhysicalPages( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *num_pages32 = get_ptr( &args );
    const ULONG *pfn_array32 = get_ptr( &args );

    ULONG_PTR num_pages, i;
    ULONG_PTR *pfn_array64 = NULL;
    NTSTATUS status;

    if (!num_pages32) return STATUS_ACCESS_VIOLATION;
    num_pages = *num_pages32;
    *num_pages32 = 0;
    if (!num_pages) return STATUS_INVALID_PARAMETER;
    if (!pfn_array32) return STATUS_ACCESS_VIOLATION;

    pfn_array64 = Wow64AllocateTemp( num_pages * sizeof(*pfn_array64) );
    if (!pfn_array64) return STATUS_NO_MEMORY;
    for (i = 0; i < num_pages; i++) pfn_array64[i] = pfn_array32[i];

    status = NtFreeUserPhysicalPages( process, &num_pages, pfn_array64 );
    *num_pages32 = (ULONG)min( num_pages, (ULONG_PTR)~0u );
    return status;
}


/**********************************************************************
 *           wow64_NtMapUserPhysicalPages
 */
NTSTATUS WINAPI wow64_NtMapUserPhysicalPages( UINT *args )
{
    void *addr = get_ptr( &args );
    ULONG_PTR num_pages = get_ulong( &args );
    const ULONG *pfn_array32 = get_ptr( &args );

    ULONG_PTR *pfn_array64 = NULL, i;

    if (!num_pages || num_pages > (0xffffffffu >> 12)) return STATUS_INVALID_PARAMETER;
    if (pfn_array32)
    {
        pfn_array64 = Wow64AllocateTemp( num_pages * sizeof(*pfn_array64) );
        if (!pfn_array64) return STATUS_NO_MEMORY;
        for (i = 0; i < num_pages; i++) pfn_array64[i] = pfn_array32[i];
    }
    return NtMapUserPhysicalPages( addr, num_pages, pfn_array64 );
}


/**********************************************************************
 *           wow64_NtMapUserPhysicalPagesScatter
 */
NTSTATUS WINAPI wow64_NtMapUserPhysicalPagesScatter( UINT *args )
{
    const ULONG *addrs32 = get_ptr( &args );
    ULONG_PTR num_pages = get_ulong( &args );
    const ULONG *pfn_array32 = get_ptr( &args );

    PVOID *addrs64 = NULL;
    ULONG_PTR *pfn_array64 = NULL, i;

    if (!num_pages || num_pages > (0xffffffffu >> 12)) return STATUS_INVALID_PARAMETER;
    if (!addrs32) return STATUS_ACCESS_VIOLATION;
    addrs64 = Wow64AllocateTemp( num_pages * sizeof(*addrs64) );
    if (!addrs64) return STATUS_NO_MEMORY;
    for (i = 0; i < num_pages; i++) addrs64[i] = ULongToPtr( addrs32[i] );
    if (pfn_array32)
    {
        pfn_array64 = Wow64AllocateTemp( num_pages * sizeof(*pfn_array64) );
        if (!pfn_array64) return STATUS_NO_MEMORY;
        for (i = 0; i < num_pages; i++) pfn_array64[i] = pfn_array32[i];
    }
    return NtMapUserPhysicalPagesScatter( addrs64, num_pages, pfn_array64 );
}


/**********************************************************************
 *           wow64_NtPssCaptureVaSpaceBulk
 */
NTSTATUS WINAPI wow64_NtPssCaptureVaSpaceBulk( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *base_address = get_ptr( &args );
    void *bulk_info = get_ptr( &args );
    SIZE_T bulk_size = get_ulong( &args );
    ULONG *ret_size32 = get_ptr( &args );

    MEMORY_BASIC_INFORMATION mbi;
    SIZE_T ret_size = 0;
    NTSTATUS status;

    if (!bulk_info || bulk_size < sizeof(MEMORY_BASIC_INFORMATION32))
    {
        put_size( ret_size32, sizeof(MEMORY_BASIC_INFORMATION32) );
        return STATUS_BUFFER_TOO_SMALL;
    }

    status = NtPssCaptureVaSpaceBulk( process, base_address, &mbi, sizeof(mbi), &ret_size );
    if (!status)
    {
        MEMORY_BASIC_INFORMATION32 *mbi32 = bulk_info;
        mbi32->BaseAddress = PtrToUlong( mbi.BaseAddress );
        mbi32->AllocationBase = PtrToUlong( mbi.AllocationBase );
        mbi32->AllocationProtect = mbi.AllocationProtect;
        mbi32->RegionSize = min( mbi.RegionSize, ~(ULONG)0 );
        mbi32->State = mbi.State;
        mbi32->Protect = mbi.Protect;
        mbi32->Type = mbi.Type;
        put_size( ret_size32, sizeof(*mbi32) );
    }
    return status;
}


/**********************************************************************
 *           wow64_NtCreateEnclave
 */
NTSTATUS WINAPI wow64_NtCreateEnclave( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG *base32 = get_ptr( &args );
    ULONG_PTR zero_bits = get_ulong( &args );
    SIZE_T size = get_ulong( &args );
    SIZE_T initial_commit = get_ulong( &args );
    ULONG enclave_type = get_ulong( &args );
    void *enclave_info = get_ptr( &args );
    ULONG info_len = get_ulong( &args );
    ULONG *enclave_error = get_ptr( &args );

    void *base = NULL;
    NTSTATUS status;

    status = NtCreateEnclave( process, addr_32to64( &base, base32 ), zero_bits, size,
                              initial_commit, enclave_type, enclave_info, info_len, enclave_error );
    if (!status) put_addr( base32, base );
    return status;
}


/**********************************************************************
 *           wow64_NtInitializeEnclave
 */
NTSTATUS WINAPI wow64_NtInitializeEnclave( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *base_address = get_ptr( &args );
    void *enclave_info = get_ptr( &args );
    ULONG info_len = get_ulong( &args );
    ULONG *enclave_error = get_ptr( &args );

    return NtInitializeEnclave( process, base_address, enclave_info, info_len, enclave_error );
}


/**********************************************************************
 *           wow64_NtLoadEnclaveData
 */
NTSTATUS WINAPI wow64_NtLoadEnclaveData( UINT *args )
{
    HANDLE process = get_handle( &args );
    void *base_address = get_ptr( &args );
    void *buffer = get_ptr( &args );
    SIZE_T buffer_size = get_ulong( &args );
    ULONG protect = get_ulong( &args );
    void *page_info = get_ptr( &args );
    ULONG info_len = get_ulong( &args );
    ULONG *written32 = get_ptr( &args );
    ULONG *enclave_error = get_ptr( &args );

    SIZE_T written = 0;
    NTSTATUS status;

    status = NtLoadEnclaveData( process, base_address, buffer, buffer_size, protect, page_info,
                                info_len, written32 ? &written : NULL, enclave_error );
    put_size( written32, written );
    return status;
}


/**********************************************************************
 *           wow64_NtCallEnclave
 */
NTSTATUS WINAPI wow64_NtCallEnclave( UINT *args )
{
    void *routine = get_ptr( &args );
    void *param = get_ptr( &args );
    BOOLEAN wait = get_ulong( &args );
    ULONG *ret_val32 = get_ptr( &args );

    void *ret_val = NULL;
    NTSTATUS status;

    status = NtCallEnclave( routine, param, wait, ret_val32 ? &ret_val : NULL );
    put_addr( ret_val32, ret_val );
    return status;
}


/**********************************************************************
 *           wow64_NtTerminateEnclave
 */
NTSTATUS WINAPI wow64_NtTerminateEnclave( UINT *args )
{
    void *base_address = get_ptr( &args );
    BOOLEAN wait = get_ulong( &args );

    return NtTerminateEnclave( base_address, wait );
}
