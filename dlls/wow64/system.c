/*
 * WoW64 system functions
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
#include "wow64_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wow);

static void put_system_basic_information( SYSTEM_BASIC_INFORMATION32 *info32,
                                          const SYSTEM_BASIC_INFORMATION *info )
{
    info32->unknown                      = info->unknown;
    info32->KeMaximumIncrement           = info->KeMaximumIncrement;
    info32->PageSize                     = info->PageSize;
    info32->MmNumberOfPhysicalPages      = info->MmNumberOfPhysicalPages;
    info32->MmLowestPhysicalPage         = info->MmLowestPhysicalPage;
    info32->MmHighestPhysicalPage        = info->MmHighestPhysicalPage;
    info32->AllocationGranularity        = info->AllocationGranularity;
    info32->LowestUserAddress            = PtrToUlong( info->LowestUserAddress );
    info32->HighestUserAddress           = PtrToUlong( info->HighestUserAddress );
    info32->ActiveProcessorsAffinityMask = info->ActiveProcessorsAffinityMask;
    info32->NumberOfProcessors           = info->NumberOfProcessors;
}


static void put_group_affinity( GROUP_AFFINITY32 *info32, const GROUP_AFFINITY *info )
{
    info32->Mask = info->Mask;
    info32->Group = info->Group;
}


static void put_logical_proc_info_ex( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32 *info32,
                                      const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info )
{
    ULONG i;

    info32->Relationship = info->Relationship;
    info32->Size = offsetof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32, Processor );
    switch (info->Relationship)
    {
    case RelationProcessorCore:
    case RelationProcessorPackage:
        info32->Processor.Flags           = info->Processor.Flags;
        info32->Processor.EfficiencyClass = info->Processor.EfficiencyClass;
        info32->Processor.GroupCount      = info->Processor.GroupCount;
        for (i = 0; i < info->Processor.GroupCount; i++)
            put_group_affinity( &info32->Processor.GroupMask[i], &info->Processor.GroupMask[i] );
        info32->Size += offsetof( PROCESSOR_RELATIONSHIP32, GroupMask[i] );
        break;
    case RelationNumaNode:
        info32->NumaNode.NodeNumber = info->NumaNode.NodeNumber;
        put_group_affinity( &info32->NumaNode.GroupMask, &info->NumaNode.GroupMask );
        info32->Size += sizeof(info32->NumaNode);
        break;
    case RelationCache:
        info32->Cache.Level         = info->Cache.Level;
        info32->Cache.Associativity = info->Cache.Associativity;
        info32->Cache.LineSize      = info->Cache.LineSize;
        info32->Cache.CacheSize     = info->Cache.CacheSize;
        info32->Cache.Type          = info->Cache.Type;
        put_group_affinity( &info32->Cache.GroupMask, &info->Cache.GroupMask );
        info32->Size += sizeof(info32->Cache);
        break;
    case RelationGroup:
        info32->Group.MaximumGroupCount = info->Group.MaximumGroupCount;
        info32->Group.ActiveGroupCount = info->Group.ActiveGroupCount;
        for (i = 0; i < info->Group.MaximumGroupCount; i++)
        {
            info32->Group.GroupInfo[i].MaximumProcessorCount = info->Group.GroupInfo[i].MaximumProcessorCount;
            info32->Group.GroupInfo[i].ActiveProcessorCount = info->Group.GroupInfo[i].ActiveProcessorCount;
            info32->Group.GroupInfo[i].ActiveProcessorMask = info->Group.GroupInfo[i].ActiveProcessorMask;
        }
        info32->Size += offsetof( GROUP_RELATIONSHIP32, GroupInfo[i] );
        break;
    default:
        break;
    }
}


static NTSTATUS put_system_proc_info( SYSTEM_PROCESS_INFORMATION32 *info32,
                                      const SYSTEM_PROCESS_INFORMATION *info,
                                      BOOL ext_info, ULONG len, ULONG *retlen )
{
    ULONG inpos = 0, outpos = 0, i;
    SYSTEM_PROCESS_INFORMATION32 *prev = NULL;
    ULONG ti_size = (ext_info ? sizeof(SYSTEM_EXTENDED_THREAD_INFORMATION) : sizeof(SYSTEM_THREAD_INFORMATION));
    ULONG ti_size32 = (ext_info ? sizeof(SYSTEM_EXTENDED_THREAD_INFORMATION32) : sizeof(SYSTEM_THREAD_INFORMATION32));

    for (;;)
    {
        SYSTEM_EXTENDED_THREAD_INFORMATION *ti;
        SYSTEM_EXTENDED_THREAD_INFORMATION32 *ti32;
        SYSTEM_PROCESS_INFORMATION *proc = (SYSTEM_PROCESS_INFORMATION *)((char *)info + inpos);
        SYSTEM_PROCESS_INFORMATION32 *proc32 = (SYSTEM_PROCESS_INFORMATION32 *)((char *)info32 + outpos);
        ULONG proc_len = offsetof( SYSTEM_PROCESS_INFORMATION32, ti ) + proc->dwThreadCount * ti_size32;

        if (outpos + proc_len + proc->ProcessName.MaximumLength <= len)
        {
            memset( proc32, 0, proc_len );

            proc32->dwThreadCount                = proc->dwThreadCount;
            proc32->WorkingSetPrivateSize        = proc->WorkingSetPrivateSize;
            proc32->HardFaultCount               = proc->HardFaultCount;
            proc32->NumberOfThreadsHighWatermark = proc->NumberOfThreadsHighWatermark;
            proc32->CycleTime                    = proc->CycleTime;
            proc32->CreationTime                 = proc->CreationTime;
            proc32->UserTime                     = proc->UserTime;
            proc32->KernelTime                   = proc->KernelTime;
            proc32->ProcessName.Length           = proc->ProcessName.Length;
            proc32->ProcessName.MaximumLength    = proc->ProcessName.MaximumLength;
            proc32->ProcessName.Buffer           = PtrToUlong( (char *)proc32 + proc_len );
            proc32->dwBasePriority               = proc->dwBasePriority;
            proc32->UniqueProcessId              = HandleToULong( proc->UniqueProcessId );
            proc32->ParentProcessId              = HandleToULong( proc->ParentProcessId );
            proc32->HandleCount                  = proc->HandleCount;
            proc32->SessionId                    = proc->SessionId;
            proc32->UniqueProcessKey             = proc->UniqueProcessKey;
            proc32->ioCounters                   = proc->ioCounters;
            put_vm_counters( &proc32->vmCounters, &proc->vmCounters, sizeof(proc32->vmCounters) );
            for (i = 0; i < proc->dwThreadCount; i++)
            {
                ti = (SYSTEM_EXTENDED_THREAD_INFORMATION *)((char *)proc->ti + i * ti_size);
                ti32 = (SYSTEM_EXTENDED_THREAD_INFORMATION32 *)((char *)proc32->ti + i * ti_size32);
                ti32->ThreadInfo.KernelTime        = ti->ThreadInfo.KernelTime;
                ti32->ThreadInfo.UserTime          = ti->ThreadInfo.UserTime;
                ti32->ThreadInfo.CreateTime        = ti->ThreadInfo.CreateTime;
                ti32->ThreadInfo.dwTickCount       = ti->ThreadInfo.dwTickCount;
                ti32->ThreadInfo.StartAddress      = PtrToUlong( ti->ThreadInfo.StartAddress );
                ti32->ThreadInfo.dwCurrentPriority = ti->ThreadInfo.dwCurrentPriority;
                ti32->ThreadInfo.dwBasePriority    = ti->ThreadInfo.dwBasePriority;
                ti32->ThreadInfo.dwContextSwitches = ti->ThreadInfo.dwContextSwitches;
                ti32->ThreadInfo.dwThreadState     = ti->ThreadInfo.dwThreadState;
                ti32->ThreadInfo.dwWaitReason      = ti->ThreadInfo.dwWaitReason;
                put_client_id( &ti32->ThreadInfo.ClientId, &ti->ThreadInfo.ClientId );
                if (ext_info)
                {
                    ti32->StackBase         = PtrToUlong( ti->StackBase );
                    ti32->StackLimit        = PtrToUlong( ti->StackLimit );
                    ti32->Win32StartAddress = PtrToUlong( ti->Win32StartAddress );
                    ti32->TebBase           = PtrToUlong( ti->TebBase );
                    ti32->Reserved2         = ti->Reserved2;
                    ti32->Reserved3         = ti->Reserved3;
                    ti32->Reserved4         = ti->Reserved4;
                }
            }
            memcpy( (char *)proc32 + proc_len, proc->ProcessName.Buffer,
                    proc->ProcessName.MaximumLength );

            if (prev) prev->NextEntryOffset = (char *)proc32 - (char *)prev;
            prev = proc32;
        }
        outpos += proc_len + proc->ProcessName.MaximumLength;
        outpos = (outpos + 7) & ~(ULONG_PTR)7;
        inpos += proc->NextEntryOffset;
        if (!proc->NextEntryOffset) break;
    }
    if (retlen) *retlen = outpos;
    if (outpos <= len) return STATUS_SUCCESS;
    else return STATUS_INFO_LENGTH_MISMATCH;
}


/**********************************************************************
 *           wow64_NtDisplayString
 */
NTSTATUS WINAPI wow64_NtDisplayString( UINT *args )
{
    const UNICODE_STRING32 *str32 = get_ptr( &args );

    UNICODE_STRING str;

    return NtDisplayString( unicode_str_32to64( &str, str32 ));
}


/**********************************************************************
 *           wow64_NtInitiatePowerAction
 */
NTSTATUS WINAPI wow64_NtInitiatePowerAction( UINT *args )
{
    POWER_ACTION action = get_ulong( &args );
    SYSTEM_POWER_STATE state = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    BOOLEAN async = get_ulong( &args );

    return NtInitiatePowerAction( action, state, flags, async );
}


/**********************************************************************
 *           wow64_NtLoadDriver
 */
NTSTATUS WINAPI wow64_NtLoadDriver( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );

    UNICODE_STRING str;

    return NtLoadDriver( unicode_str_32to64( &str, str32 ));
}


/**********************************************************************
 *           wow64_NtPowerInformation
 */
NTSTATUS WINAPI wow64_NtPowerInformation( UINT *args )
{
    POWER_INFORMATION_LEVEL level = get_ulong( &args );
    void *in_buf = get_ptr( &args );
    ULONG in_len = get_ulong( &args );
    void *out_buf = get_ptr( &args );
    ULONG out_len = get_ulong( &args );

    switch (level)
    {
    case SystemPowerCapabilities:   /* SYSTEM_POWER_CAPABILITIES */
    case SystemBatteryState:   /* SYSTEM_BATTERY_STATE */
    case SystemExecutionState:   /* ULONG */
    case ProcessorInformation:   /* PROCESSOR_POWER_INFORMATION */
        return NtPowerInformation( level, in_buf, in_len, out_buf, out_len );

    default:
        FIXME( "unsupported level %u\n", level );
        return STATUS_NOT_IMPLEMENTED;
    }
}


/**********************************************************************
 *           wow64_NtQueryLicenseValue
 */
NTSTATUS WINAPI wow64_NtQueryLicenseValue( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );
    ULONG *type = get_ptr( &args );
    void *buffer = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    UNICODE_STRING str;

    return NtQueryLicenseValue( unicode_str_32to64( &str, str32 ), type, buffer, len, retlen );
}


static NTSTATUS probe_read32( const void *ptr, ULONG len )
{
    const volatile char *p = ptr;
    ULONG pos;

    if (!len) return STATUS_SUCCESS;
    if (!ptr || (ULONG_PTR)ptr + len < (ULONG_PTR)ptr) return STATUS_ACCESS_VIOLATION;
    for (pos = 0; pos < len; pos += 4096) (void)p[pos];
    (void)p[len - 1];
    return STATUS_SUCCESS;
}

static NTSTATUS probe_write32( void *ptr, ULONG len )
{
    volatile char *p = ptr;
    ULONG pos;

    if (!len) return STATUS_SUCCESS;
    if (!ptr || (ULONG_PTR)ptr + len < (ULONG_PTR)ptr) return STATUS_ACCESS_VIOLATION;
    for (pos = 0; pos < len; pos += 4096) p[pos] |= 0;
    p[len - 1] |= 0;
    return STATUS_SUCCESS;
}

static NTSTATUS check_sys_env_privilege(void)
{
    HANDLE token = 0;
    PRIVILEGE_SET privs;
    BOOLEAN has_priv = FALSE;
    NTSTATUS status;

    status = NtOpenThreadToken( GetCurrentThread(), TOKEN_QUERY, TRUE, &token );
    if (status == STATUS_NO_TOKEN)
        status = NtOpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token );
    if (status) return status;

    privs.PrivilegeCount = 1;
    privs.Control = PRIVILEGE_SET_ALL_NECESSARY;
    privs.Privilege[0].Luid.LowPart = SE_SYSTEM_ENVIRONMENT_PRIVILEGE;
    privs.Privilege[0].Luid.HighPart = 0;
    privs.Privilege[0].Attributes = 0;

    status = NtPrivilegeCheck( token, &privs, &has_priv );
    NtClose( token );
    if (!status && !has_priv) status = STATUS_PRIVILEGE_NOT_HELD;
    return status;
}

/**********************************************************************
 *           wow64_NtQuerySystemEnvironmentValue
 */
NTSTATUS WINAPI wow64_NtQuerySystemEnvironmentValue( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );
    WCHAR *buffer = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    UNICODE_STRING str;
    NTSTATUS status;

    if ((status = check_sys_env_privilege())) return status;
    if (!str32) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)str32 & 3) return STATUS_DATATYPE_MISALIGNMENT;
    return NtQuerySystemEnvironmentValue( unicode_str_32to64( &str, str32 ), buffer, len, retlen );
}


/**********************************************************************
 *           wow64_NtQuerySystemEnvironmentValueEx
 */
NTSTATUS WINAPI wow64_NtQuerySystemEnvironmentValueEx( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );
    GUID *vendor = get_ptr( &args );
    void *buffer = get_ptr( &args );
    ULONG *retlen = get_ptr( &args );
    ULONG *attrib = get_ptr( &args );

    UNICODE_STRING str;
    NTSTATUS status;

    if ((status = check_sys_env_privilege())) return status;
    if (!str32) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)str32 & 3) return STATUS_DATATYPE_MISALIGNMENT;
    return NtQuerySystemEnvironmentValueEx( unicode_str_32to64( &str, str32 ),
                                            vendor, buffer, retlen, attrib );
}


/**********************************************************************
 *           wow64_NtQuerySystemInformation
 */
NTSTATUS WINAPI wow64_NtQuerySystemInformation( UINT *args )
{
    SYSTEM_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    NTSTATUS status;

    switch (class)
    {
    case SystemPerformanceInformation:  /* SYSTEM_PERFORMANCE_INFORMATION */
    case SystemTimeOfDayInformation:  /* SYSTEM_TIMEOFDAY_INFORMATION */
    case SystemProcessorPerformanceInformation:  /* SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION */
    case SystemInterruptInformation:  /* SYSTEM_INTERRUPT_INFORMATION */
    case SystemTimeAdjustmentInformation:  /* SYSTEM_TIME_ADJUSTMENT_QUERY */
    case SystemKernelDebuggerInformation:  /* SYSTEM_KERNEL_DEBUGGER_INFORMATION */
    case SystemCurrentTimeZoneInformation:   /* RTL_TIME_ZONE_INFORMATION */
    case SystemRecommendedSharedDataAlignment:  /* ULONG */
    case SystemFirmwareTableInformation:  /* SYSTEM_FIRMWARE_TABLE_INFORMATION */
    case SystemProcessorIdleCycleTimeInformation:  /* ULONG64[] */
    case SystemDynamicTimeZoneInformation:  /* RTL_DYNAMIC_TIME_ZONE_INFORMATION */
    case SystemCodeIntegrityInformation:  /* SYSTEM_CODEINTEGRITY_INFORMATION */
    case SystemSecureBootInformation:  /* SYSTEM_SECUREBOOT_INFORMATION */
    case SystemKernelDebuggerInformationEx:  /* SYSTEM_KERNEL_DEBUGGER_INFORMATION_EX */
    case SystemCpuSetInformation:  /* SYSTEM_CPU_SET_INFORMATION */
    case SystemSpeculationControlInformation:  /* SYSTEM_SPECULATION_CONTROL_INFORMATION */
    case SystemLeapSecondInformation: /* SYSTEM_LEAP_SECOND_INFORMATION */
    case SystemShadowStackInformation:  /* SYSTEM_SHADOW_STACK_INFORMATION */
    case SystemProcessorBrandString:  /* char[] */
    case SystemProcessorFeaturesInformation:  /* SYSTEM_PROCESSOR_FEATURES_INFORMATION */
    case SystemWineVersionInformation:  /* char[] */
        return NtQuerySystemInformation( class, ptr, len, retlen );

    case SystemPolicyInformation:  /* SYSTEM_POLICY_INFORMATION */
    {
        SYSTEM_POLICY_INFORMATION info;
        SYSTEM_POLICY_INFORMATION32 *info32 = ptr;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;
        if (len != sizeof(*info32))
        {
            if (retlen) *retlen = sizeof(*info32);
            return STATUS_INFO_LENGTH_MISMATCH;
        }
        info.InputData = ULongToPtr( info32->InputData );
        info.OutputData = ULongToPtr( info32->OutputData );
        info.InputDataSize = info32->InputDataSize;
        info.OutputDataSize = info32->OutputDataSize;
        info.Version = info32->Version;
        info.Status = info32->Status;
        status = NtQuerySystemInformation( class, &info, sizeof(info), NULL );
        if (!status)
        {
            info32->OutputDataSize = info.OutputDataSize;
            info32->Status = info.Status;
        }
        if (retlen) *retlen = sizeof(*info32);
        return status;
    }

    case SystemCpuInformation:  /* SYSTEM_CPU_INFORMATION */
    case SystemEmulationProcessorInformation:  /* SYSTEM_CPU_INFORMATION */
        status = NtQuerySystemInformation( SystemEmulationProcessorInformation, ptr, len, retlen );
        if (!status && pBTCpuUpdateProcessorInformation) pBTCpuUpdateProcessorInformation( ptr );
        return status;

    case SystemBasicInformation:  /* SYSTEM_BASIC_INFORMATION */
    case SystemEmulationBasicInformation:  /* SYSTEM_BASIC_INFORMATION */
        if (len == sizeof(SYSTEM_BASIC_INFORMATION32))
        {
            SYSTEM_BASIC_INFORMATION info;
            SYSTEM_BASIC_INFORMATION32 *info32 = ptr;

            if (!(status = NtQuerySystemInformation( SystemEmulationBasicInformation, &info, sizeof(info), NULL )))
                put_system_basic_information( info32, &info );
        }
        else status = STATUS_INFO_LENGTH_MISMATCH;
        if (retlen) *retlen = sizeof(SYSTEM_BASIC_INFORMATION32);
        return status;

    case SystemProcessInformation:  /* SYSTEM_PROCESS_INFORMATION */
    case SystemExtendedProcessInformation:  /* SYSTEM_PROCESS_INFORMATION */
    {
        ULONG size = 0, retsize = 0, tries;
        SYSTEM_PROCESS_INFORMATION *info = NULL;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;

        size = min( max( len, (ULONG)65536 ), (ULONG)0x100000 );
        for (tries = 0; tries < 8; tries++)
        {
            info = Wow64AllocateTemp( size );
            if (!info) return STATUS_NO_MEMORY;
            status = NtQuerySystemInformation( class, info, size, &retsize );
            if (status != STATUS_INFO_LENGTH_MISMATCH) break;
            if (retsize <= size || retsize > ~0u - 4096) break;
            size = retsize + 4096;
        }
        if (status)
        {
            if (status == STATUS_INFO_LENGTH_MISMATCH && retlen) *retlen = retsize;
            return status;
        }
        return put_system_proc_info( ptr, info, class == SystemExtendedProcessInformation, len, retlen );
    }

    case SystemModuleInformation:  /* RTL_PROCESS_MODULES */
    {
        ULONG ret_size = 0;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;

        if (len >= sizeof(RTL_PROCESS_MODULES32))
        {
            RTL_PROCESS_MODULES *info;
            RTL_PROCESS_MODULES32 *info32 = ptr;
            ULONG count = (len - offsetof( RTL_PROCESS_MODULES32, Modules )) / sizeof(info32->Modules[0]);
            ULONG i, size;

            if (count > (~0u - offsetof( RTL_PROCESS_MODULES, Modules )) / sizeof(RTL_PROCESS_MODULE_INFORMATION))
                return STATUS_NO_MEMORY;
            size = offsetof( RTL_PROCESS_MODULES, Modules[count] );
            if (!(info = Wow64AllocateTemp( size ))) return STATUS_NO_MEMORY;
            if (!(status = NtQuerySystemInformation( class, info, size, &ret_size )))
            {
                info32->ModulesCount = info->ModulesCount;
                for (i = 0; i < info->ModulesCount; i++)
                {
                    info32->Modules[i].Section           = HandleToULong( info->Modules[i].Section );
                    info32->Modules[i].MappedBaseAddress = 0;
                    info32->Modules[i].ImageBaseAddress  = 0;
                    info32->Modules[i].ImageSize         = info->Modules[i].ImageSize;
                    info32->Modules[i].Flags             = info->Modules[i].Flags;
                    info32->Modules[i].LoadOrderIndex    = info->Modules[i].LoadOrderIndex;
                    info32->Modules[i].InitOrderIndex    = info->Modules[i].InitOrderIndex;
                    info32->Modules[i].LoadCount         = info->Modules[i].LoadCount;
                    info32->Modules[i].NameOffset        = info->Modules[i].NameOffset;
                    strcpy( (char *)info32->Modules[i].Name, (char *)info->Modules[i].Name );
                }
            }
        }
        else status = NtQuerySystemInformation( class, NULL, 0, &ret_size );

        if (retlen)
        {
            if (ret_size >= offsetof( RTL_PROCESS_MODULES, Modules ))
            {
                ULONG count = (ret_size - offsetof( RTL_PROCESS_MODULES, Modules )) / sizeof(RTL_PROCESS_MODULE_INFORMATION);
                *retlen = offsetof( RTL_PROCESS_MODULES32, Modules[count] );
            }
            else *retlen = 0;
        }
        return status;
    }

    case SystemProcessIdInformation:  /* SYSTEM_PROCESS_ID_INFORMATION */
    {
        SYSTEM_PROCESS_ID_INFORMATION32 *info32 = ptr;
        SYSTEM_PROCESS_ID_INFORMATION info;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *retlen = sizeof(*info32);
        if (len != sizeof(*info32)) return STATUS_INFO_LENGTH_MISMATCH;

        info.ProcessId = info32->ProcessId;
        unicode_str_32to64( &info.ImageName, &info32->ImageName );
        status = NtQuerySystemInformation( class, &info, sizeof(info), NULL );
        if (!status || status == STATUS_INFO_LENGTH_MISMATCH)
            info32->ImageName.MaximumLength = info.ImageName.MaximumLength;
        if (!status)
            info32->ImageName.Length = info.ImageName.Length;
        return status;
    }

    case SystemHandleInformation:  /* SYSTEM_HANDLE_INFORMATION */
    {
        ULONG ret_size = 0;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;

        if (len >= sizeof(SYSTEM_HANDLE_INFORMATION32))
        {
            SYSTEM_HANDLE_INFORMATION *info;
            SYSTEM_HANDLE_INFORMATION32 *info32 = ptr;
            ULONG count = (len - offsetof(SYSTEM_HANDLE_INFORMATION32, Handle)) / sizeof(SYSTEM_HANDLE_ENTRY32);
            ULONG i, size;

            if (count > (~0u - offsetof( SYSTEM_HANDLE_INFORMATION, Handle )) / sizeof(SYSTEM_HANDLE_ENTRY))
                return STATUS_NO_MEMORY;
            size = offsetof( SYSTEM_HANDLE_INFORMATION, Handle[count] );
            if (!(info = Wow64AllocateTemp( size ))) return STATUS_NO_MEMORY;
            if (!(status = NtQuerySystemInformation( class, info, size, &ret_size )))
            {
                info32->Count = info->Count;
                for (i = 0; i < info->Count; i++)
                {
                    info32->Handle[i].OwnerPid      = info->Handle[i].OwnerPid;
                    info32->Handle[i].ObjectType    = info->Handle[i].ObjectType;
                    info32->Handle[i].HandleFlags   = info->Handle[i].HandleFlags;
                    info32->Handle[i].HandleValue   = info->Handle[i].HandleValue;
                    info32->Handle[i].ObjectPointer = PtrToUlong( info->Handle[i].ObjectPointer );
                    info32->Handle[i].AccessMask    = info->Handle[i].AccessMask;
                }
            }
            if (retlen)
            {
                if (ret_size >= offsetof( SYSTEM_HANDLE_INFORMATION, Handle ))
                {
                    ULONG count = (ret_size - offsetof(SYSTEM_HANDLE_INFORMATION, Handle)) / sizeof(SYSTEM_HANDLE_ENTRY);
                    *retlen = offsetof( SYSTEM_HANDLE_INFORMATION32, Handle[count] );
                }
                else *retlen = sizeof(SYSTEM_HANDLE_INFORMATION32);
            }
            return status;
        }
        if (retlen) *retlen = sizeof(SYSTEM_HANDLE_INFORMATION32);
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    case SystemFileCacheInformation:   /* SYSTEM_CACHE_INFORMATION */
        if (len >= sizeof(SYSTEM_CACHE_INFORMATION32))
        {
            SYSTEM_CACHE_INFORMATION info;
            SYSTEM_CACHE_INFORMATION32 *info32 = ptr;

            if (!(status = NtQuerySystemInformation( class, &info, sizeof(info), NULL )))
            {
                info32->CurrentSize                           = info.CurrentSize;
                info32->PeakSize                              = info.PeakSize;
                info32->PageFaultCount                        = info.PageFaultCount;
                info32->MinimumWorkingSet                     = info.MinimumWorkingSet;
                info32->MaximumWorkingSet                     = info.MaximumWorkingSet;
                info32->CurrentSizeIncludingTransitionInPages = info.CurrentSizeIncludingTransitionInPages;
                info32->PeakSizeIncludingTransitionInPages    = info.PeakSizeIncludingTransitionInPages;
                info32->TransitionRePurposeCount              = info.TransitionRePurposeCount;
                info32->Flags                                 = info.Flags;
            }
        }
        else status = STATUS_INFO_LENGTH_MISMATCH;
        if (retlen) *retlen = sizeof(SYSTEM_CACHE_INFORMATION32);
        return status;

    case SystemRegistryQuotaInformation:  /* SYSTEM_REGISTRY_QUOTA_INFORMATION */
        if (len >= sizeof(SYSTEM_REGISTRY_QUOTA_INFORMATION32))
        {
            SYSTEM_REGISTRY_QUOTA_INFORMATION info;
            SYSTEM_REGISTRY_QUOTA_INFORMATION32 *info32 = ptr;

            if (!(status = NtQuerySystemInformation( class, &info, sizeof(info), NULL )))
            {
                info32->RegistryQuotaAllowed = info.RegistryQuotaAllowed;
                info32->RegistryQuotaUsed = info.RegistryQuotaUsed;
                info32->Reserved1 = PtrToUlong( info.Reserved1 );
            }
        }
        else status = STATUS_INFO_LENGTH_MISMATCH;
        if (retlen) *retlen = sizeof(SYSTEM_REGISTRY_QUOTA_INFORMATION32);
        return status;

    case SystemNumaProcessorMap:
    {
        SYSTEM_NUMA_INFORMATION info;
        SYSTEM_NUMA_INFORMATION32 *info32 = ptr;
        static const unsigned int max_node_number = ARRAY_SIZE(info32->ActiveProcessorsGroupAffinity) - 1;
        unsigned int i;

        if (len < sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (len < sizeof(*info32))
        {
            if ((status = NtQuerySystemInformation( class, info32, sizeof(ULONG), retlen ))) return status;
            info32->HighestNodeNumber = min( info32->HighestNodeNumber, max_node_number );
            return STATUS_SUCCESS;
        }
        if (len < sizeof(*info32)) return STATUS_SUCCESS;
        if ((status = NtQuerySystemInformation( class, &info, sizeof(info), NULL ))) return status;
        info32->HighestNodeNumber = min( info.HighestNodeNumber, max_node_number );
        if (retlen)
            *retlen = offsetof(SYSTEM_NUMA_INFORMATION32, ActiveProcessorsGroupAffinity[info32->HighestNodeNumber + 1]);
        for (i = 0; i <= info32->HighestNodeNumber; ++i)
        {
            info32->ActiveProcessorsGroupAffinity[i].Group = info.ActiveProcessorsGroupAffinity[i].Group;
            info32->ActiveProcessorsGroupAffinity[i].Mask = info.ActiveProcessorsGroupAffinity[i].Mask;
            memcpy( info32->ActiveProcessorsGroupAffinity[i].Reserved, info.ActiveProcessorsGroupAffinity[i].Reserved,
                    sizeof( info32->ActiveProcessorsGroupAffinity[i].Reserved ));
        }
        return STATUS_SUCCESS;
    }

    case SystemExtendedHandleInformation:  /* SYSTEM_HANDLE_INFORMATION_EX */
    {
        ULONG ret_size = 0;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;

        if (len >= sizeof(SYSTEM_HANDLE_INFORMATION_EX32))
        {
            SYSTEM_HANDLE_INFORMATION_EX *info;
            SYSTEM_HANDLE_INFORMATION_EX32 *info32 = ptr;
            ULONG count = (len - offsetof(SYSTEM_HANDLE_INFORMATION_EX32, Handles)) / sizeof(info32->Handles[0]);
            ULONG i, size;

            if (count > (~0u - offsetof( SYSTEM_HANDLE_INFORMATION_EX, Handles )) / sizeof(info->Handles[0]))
                return STATUS_NO_MEMORY;
            size = offsetof( SYSTEM_HANDLE_INFORMATION_EX, Handles[count] );
            if (!(info = Wow64AllocateTemp( size ))) return STATUS_NO_MEMORY;
            if (!(status = NtQuerySystemInformation( class, info, size, &ret_size )))
            {
                info32->NumberOfHandles = info->NumberOfHandles;
                info32->Reserved        = info->Reserved;
                for (i = 0; i < info->NumberOfHandles; i++)
                {
                    info32->Handles[i].Object                = PtrToUlong( info->Handles[i].Object );
                    info32->Handles[i].UniqueProcessId       = info->Handles[i].UniqueProcessId;
                    info32->Handles[i].HandleValue           = info->Handles[i].HandleValue;
                    info32->Handles[i].GrantedAccess         = info->Handles[i].GrantedAccess;
                    info32->Handles[i].CreatorBackTraceIndex = info->Handles[i].CreatorBackTraceIndex;
                    info32->Handles[i].ObjectTypeIndex       = info->Handles[i].ObjectTypeIndex;
                    info32->Handles[i].HandleAttributes      = info->Handles[i].HandleAttributes;
                    info32->Handles[i].Reserved              = info->Handles[i].Reserved;
                }
            }
            if (retlen)
            {
                if (ret_size >= offsetof( SYSTEM_HANDLE_INFORMATION_EX, Handles ))
                {
                    ULONG count = (ret_size - offsetof(SYSTEM_HANDLE_INFORMATION_EX, Handles)) / sizeof(SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX);
                    *retlen = offsetof( SYSTEM_HANDLE_INFORMATION_EX32, Handles[count] );
                }
                else *retlen = sizeof(SYSTEM_HANDLE_INFORMATION_EX32);
            }
            return status;
        }
        if (retlen) *retlen = sizeof(SYSTEM_HANDLE_INFORMATION_EX32);
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    case SystemLogicalProcessorInformation:  /* SYSTEM_LOGICAL_PROCESSOR_INFORMATION */
        {
            SYSTEM_LOGICAL_PROCESSOR_INFORMATION *info = NULL;
            SYSTEM_LOGICAL_PROCESSOR_INFORMATION32 *info32 = ptr;
            ULONG i, size = 0, count, alloc_size;

            if (len)
            {
                if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
                if ((status = probe_write32( ptr, len ))) return status;
            }
            if (retlen) *(volatile ULONG *)retlen |= 0;
            if (len > ~0u / 2) return STATUS_NO_MEMORY;
            alloc_size = len * 2;
            if (alloc_size && !(info = Wow64AllocateTemp( alloc_size ))) return STATUS_NO_MEMORY;
            status = NtQuerySystemInformation( class, info, alloc_size, &size );
            if (status && status != STATUS_INFO_LENGTH_MISMATCH) return status;
            count = size / sizeof(*info);
            if (!status && len >= count * sizeof(*info32))
            {
                for (i = 0; i < count; i++)
                {
                    info32[i].ProcessorMask = info[i].ProcessorMask;
                    info32[i].Relationship  = info[i].Relationship;
                    info32[i].Reserved[0]   = info[i].Reserved[0];
                    info32[i].Reserved[1]   = info[i].Reserved[1];
                }
            }
            else status = STATUS_INFO_LENGTH_MISMATCH;
            if (retlen) *retlen = count * sizeof(*info32);
            return status;
        }

    case SystemModuleInformationEx:   /* RTL_PROCESS_MODULE_INFORMATION_EX */
    {
        ULONG ret_size = 0;

        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;

        if (len >= sizeof(RTL_PROCESS_MODULE_INFORMATION_EX32) + sizeof(USHORT))
        {
            RTL_PROCESS_MODULE_INFORMATION_EX *info;
            RTL_PROCESS_MODULE_INFORMATION_EX32 *info32 = ptr;
            ULONG count = (len - sizeof(info32->NextOffset)) / sizeof(*info32);
            ULONG i, size;

            if (count > (~0u - sizeof(info->NextOffset)) / sizeof(*info))
                return STATUS_NO_MEMORY;
            size = count * sizeof(*info) + sizeof(info->NextOffset);
            if (!(info = Wow64AllocateTemp( size ))) return STATUS_NO_MEMORY;
            if (!(status = NtQuerySystemInformation( class, info, size, &ret_size )))
            {
                RTL_PROCESS_MODULE_INFORMATION_EX *mod = info;
                for (i = 0; mod->NextOffset; i++)
                {
                    info32[i].NextOffset                 = sizeof(*info32);
                    info32[i].BaseInfo.Section           = HandleToULong( mod->BaseInfo.Section );
                    info32[i].BaseInfo.MappedBaseAddress = 0;
                    info32[i].BaseInfo.ImageBaseAddress  = 0;
                    info32[i].BaseInfo.ImageSize         = mod->BaseInfo.ImageSize;
                    info32[i].BaseInfo.Flags             = mod->BaseInfo.Flags;
                    info32[i].BaseInfo.LoadOrderIndex    = mod->BaseInfo.LoadOrderIndex;
                    info32[i].BaseInfo.InitOrderIndex    = mod->BaseInfo.InitOrderIndex;
                    info32[i].BaseInfo.LoadCount         = mod->BaseInfo.LoadCount;
                    info32[i].BaseInfo.NameOffset        = mod->BaseInfo.NameOffset;
                    info32[i].ImageCheckSum              = mod->ImageCheckSum;
                    info32[i].TimeDateStamp              = mod->TimeDateStamp;
                    info32[i].DefaultBase                = 0;
                    strcpy( (char *)info32[i].BaseInfo.Name, (char *)mod->BaseInfo.Name );
                    mod = (RTL_PROCESS_MODULE_INFORMATION_EX *)((char *)mod + mod->NextOffset);
                }
                info32[i].NextOffset = 0;
            }
        }
        else status = NtQuerySystemInformation( class, NULL, 0, &ret_size );

        if (retlen)
        {
            if (ret_size >= sizeof(USHORT))
            {
                ULONG count = (ret_size - sizeof(USHORT)) / sizeof(RTL_PROCESS_MODULE_INFORMATION_EX);
                *retlen = count * sizeof(RTL_PROCESS_MODULE_INFORMATION_EX32) + sizeof(USHORT);
            }
            else *retlen = 0;
        }
        return status;
    }

    case SystemNativeBasicInformation:
        return STATUS_INVALID_INFO_CLASS;

    default:
        FIXME( "unsupported class %u\n", class );
        return STATUS_INVALID_INFO_CLASS;
    }
}


/**********************************************************************
 *           wow64_NtQuerySystemInformationEx
 */
NTSTATUS WINAPI wow64_NtQuerySystemInformationEx( UINT *args )
{
    SYSTEM_INFORMATION_CLASS class = get_ulong( &args );
    void *query = get_ptr( &args );
    ULONG query_len = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    HANDLE handle;
    NTSTATUS status;

    if (!query || !query_len) return STATUS_INVALID_PARAMETER;

    switch (class)
    {
    case SystemProcessorIdleCycleTimeInformation:
        return NtQuerySystemInformationEx( class, query, query_len, ptr, len, retlen );

    case SystemLogicalProcessorInformationEx:  /* SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX */
    {
        SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32 *ex32, *info32 = ptr;
        SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *ex, *info;
        DWORD relation;
        ULONG size = 0, size32, pos = 0, pos32 = 0;

        if ((ULONG_PTR)query & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if ((status = probe_read32( query, query_len ))) return status;
        if (len)
        {
            if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
            if ((status = probe_write32( ptr, len ))) return status;
        }
        if (retlen) *(volatile ULONG *)retlen |= 0;
        if (query_len < sizeof(DWORD)) return STATUS_INVALID_PARAMETER;
        relation = *(DWORD *)query;
        status = NtQuerySystemInformationEx( class, &relation, sizeof(relation), NULL, 0, &size );
        if (status != STATUS_INFO_LENGTH_MISMATCH)
        {
            if (!status && retlen) *retlen = 0;
            return status;
        }
        if (!(info = Wow64AllocateTemp( size ))) return STATUS_NO_MEMORY;
        status = NtQuerySystemInformationEx( class, &relation, sizeof(relation), info, size, &size );
        if (!status)
        {
            for (pos = pos32 = 0; pos < size; pos += ex->Size, pos32 += size32)
            {
                ex = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)((char *)info + pos);
                ex32 = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32 *)((char *)info32 + pos32);

                switch (ex->Relationship)
                {
                case RelationProcessorCore:
                case RelationProcessorPackage:
                    size32 = offsetof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32,
                                       Processor.GroupMask[ex->Processor.GroupCount] );
                    break;
                case RelationNumaNode:
                    size32 = offsetof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32, NumaNode ) + sizeof( ex32->NumaNode );
                    break;
                case RelationCache:
                    size32 = offsetof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32, Cache ) + sizeof( ex32->Cache );
                    break;
                case RelationGroup:
                    size32 = offsetof( SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX32,
                                       Group.GroupInfo[ex->Group.MaximumGroupCount] );
                    break;
                default:
                    size32 = 0;
                    continue;
                }
                if (pos32 + size32 <= len) put_logical_proc_info_ex( ex32, ex );
            }
            if (pos32 > len) status = STATUS_INFO_LENGTH_MISMATCH;
            size = pos32;
        }
        if (retlen) *retlen = size;
        return status;
    }

    case SystemCpuSetInformation:  /* SYSTEM_CPU_SET_INFORMATION */
    case SystemSupportedProcessorArchitectures:  /* SYSTEM_SUPPORTED_PROCESSOR_ARCHITECTURES_INFORMATION */
    case SystemSupportedProcessorArchitectures2: /* SYSTEM_SUPPORTED_PROCESSOR_ARCHITECTURES_INFORMATION */
        if ((ULONG_PTR)query & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if ((status = probe_read32( query, query_len ))) return status;
        if (query_len < sizeof(LONG)) return STATUS_INVALID_PARAMETER;
        handle = LongToHandle( *(LONG *)query );
        return NtQuerySystemInformationEx( class, &handle, sizeof(handle), ptr, len, retlen );

    default:
        FIXME( "unsupported class %u\n", class );
        return STATUS_INVALID_INFO_CLASS;
    }
}


/**********************************************************************
 *           wow64_NtQuerySystemTime
 */
NTSTATUS WINAPI wow64_NtQuerySystemTime( UINT *args )
{
    LARGE_INTEGER *time = get_ptr( &args );

    return NtQuerySystemTime( time );
}


/**********************************************************************
 *           wow64_NtRaiseHardError
 */
NTSTATUS WINAPI wow64_NtRaiseHardError( UINT *args )
{
    NTSTATUS status = get_ulong( &args );
    ULONG count = get_ulong( &args );
    ULONG params_mask = get_ulong( &args );
    ULONG *params = get_ptr( &args );
    HARDERROR_RESPONSE_OPTION option = get_ulong( &args );
    HARDERROR_RESPONSE *response = get_ptr( &args );

    FIXME( "%08lx %lu %lx %p %u %p: stub\n", status, count, params_mask, params, option, response );
    return STATUS_NOT_IMPLEMENTED;
}


/**********************************************************************
 *           wow64_NtSetIntervalProfile
 */
NTSTATUS WINAPI wow64_NtSetIntervalProfile( UINT *args )
{
    ULONG interval = get_ulong( &args );
    KPROFILE_SOURCE source = get_ulong( &args );

    return NtSetIntervalProfile( interval, source );
}


/**********************************************************************
 *           wow64_NtSetSystemInformation
 */
NTSTATUS WINAPI wow64_NtSetSystemInformation( UINT *args )
{
    SYSTEM_INFORMATION_CLASS class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG len = get_ulong( &args );

    return NtSetSystemInformation( class, info, len );
}


/**********************************************************************
 *           wow64_NtSetSystemTime
 */
NTSTATUS WINAPI wow64_NtSetSystemTime( UINT *args )
{
    const LARGE_INTEGER *new = get_ptr( &args );
    LARGE_INTEGER *old = get_ptr( &args );

    return NtSetSystemTime( new, old );
}


/**********************************************************************
 *           wow64_NtShutdownSystem
 */
NTSTATUS WINAPI wow64_NtShutdownSystem( UINT *args )
{
    SHUTDOWN_ACTION action = get_ulong( &args );

    return NtShutdownSystem( action );
}


/**********************************************************************
 *           wow64_NtApphelpCacheControl
 */
NTSTATUS WINAPI wow64_NtApphelpCacheControl( UINT *args )
{
    ULONG class = get_ulong( &args );
    void *context = get_ptr( &args );

    return NtApphelpCacheControl( class, context );
}


/**********************************************************************
 *           wow64_NtTraceEvent
 */
NTSTATUS WINAPI wow64_NtTraceEvent( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG flags = get_ulong( &args );
    ULONG size = get_ulong( &args );
    void *data = get_ptr( &args );

    return NtTraceEvent( handle, flags | 0x80000000, size, data );
}


/**********************************************************************
 *           wow64_NtSystemDebugControl
 */
NTSTATUS WINAPI wow64_NtSystemDebugControl( UINT *args )
{
    SYSDBG_COMMAND command = get_ulong( &args );
    void *in_buf = get_ptr( &args );
    ULONG in_len = get_ulong( &args );
    void *out_buf = get_ptr( &args );
    ULONG out_len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    switch (command)
    {
    case SysDbgBreakPoint:
    case SysDbgEnableKernelDebugger:
    case SysDbgDisableKernelDebugger:
    case SysDbgGetAutoKdEnable:
    case SysDbgSetAutoKdEnable:
    case SysDbgGetPrintBufferSize:
    case SysDbgSetPrintBufferSize:
    case SysDbgGetKdUmExceptionEnable:
    case SysDbgSetKdUmExceptionEnable:
    case SysDbgGetTriageDump:
    case SysDbgGetKdBlockEnable:
    case SysDbgSetKdBlockEnable:
    case SysDbgRegisterForUmBreakInfo:
    case SysDbgGetUmBreakPid:
    case SysDbgClearUmBreakPid:
    case SysDbgGetUmAttachPid:
    case SysDbgClearUmAttachPid:
        return NtSystemDebugControl( command, in_buf, in_len, out_buf, out_len, retlen );

    default:
        return STATUS_NOT_IMPLEMENTED;  /* not implemented on Windows either */
    }
}


/**********************************************************************
 *           wow64_NtUnloadDriver
 */
NTSTATUS WINAPI wow64_NtUnloadDriver( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );

    UNICODE_STRING str;

    return NtUnloadDriver( unicode_str_32to64( &str, str32 ));
}


/**********************************************************************
 *           wow64_NtWow64GetNativeSystemInformation
 */
NTSTATUS WINAPI wow64_NtWow64GetNativeSystemInformation( UINT *args )
{
    ULONG class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    NTSTATUS status;

    switch (class)
    {
    case SystemBasicInformation:
    case SystemEmulationBasicInformation:
        if (len == sizeof(SYSTEM_BASIC_INFORMATION32))
        {
            SYSTEM_BASIC_INFORMATION info;
            SYSTEM_BASIC_INFORMATION32 *info32 = ptr;

            if (!(status = NtQuerySystemInformation( class, &info, sizeof(info), NULL )))
                put_system_basic_information( info32, &info );
        }
        else status = STATUS_INFO_LENGTH_MISMATCH;
        if (retlen) *retlen = sizeof(SYSTEM_BASIC_INFORMATION32);
        return status;

    case SystemCpuInformation:
    case SystemEmulationProcessorInformation:
    case SystemNativeBasicInformation:
        return NtQuerySystemInformation( class, ptr, len, retlen );

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}


/**********************************************************************
 *           wow64_NtFlushWriteBuffer
 */
NTSTATUS WINAPI wow64_NtFlushWriteBuffer( UINT *args )
{
    return NtFlushWriteBuffer();
}

NTSTATUS WINAPI wow64_NtIsSystemResumeAutomatic( UINT *args )
{
    return NtIsSystemResumeAutomatic();
}

NTSTATUS WINAPI wow64_NtIsUILanguageComitted( UINT *args )
{
    return NtIsUILanguageComitted();
}

NTSTATUS WINAPI wow64_NtQueryAuxiliaryCounterFrequency( UINT *args )
{
    LARGE_INTEGER *freq = get_ptr( &args );
    return NtQueryAuxiliaryCounterFrequency( freq );
}

NTSTATUS WINAPI wow64_NtQueryDebugFilterState( UINT *args )
{
    ULONG component_id = get_ulong( &args );
    ULONG level = get_ulong( &args );
    return NtQueryDebugFilterState( component_id, level );
}

/* WNF thunks */

NTSTATUS WINAPI wow64_NtCreateWnfStateName( UINT *args )
{
    void *state_name = get_ptr( &args );
    ULONG lifetime = get_ulong( &args );
    ULONG scope = get_ulong( &args );
    BOOLEAN persist = get_ulong( &args );
    void *type_id = get_ptr( &args );
    ULONG max_size = get_ulong( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    SECURITY_DESCRIPTOR sd;

    return NtCreateWnfStateName( state_name, lifetime, scope, persist, type_id, max_size, secdesc_32to64( &sd, sd32 ) );
}

NTSTATUS WINAPI wow64_NtDeleteWnfStateName( UINT *args )
{
    const void *state_name = get_ptr( &args );
    return NtDeleteWnfStateName( state_name );
}

NTSTATUS WINAPI wow64_NtQueryWnfStateData( UINT *args )
{
    const void *state_name = get_ptr( &args );
    const void *type_id = get_ptr( &args );
    const void *scope = get_ptr( &args );
    ULONG *change_stamp = get_ptr( &args );
    void *buffer = get_ptr( &args );
    ULONG *buffer_size = get_ptr( &args );

    return NtQueryWnfStateData( state_name, type_id, scope, change_stamp, buffer, buffer_size );
}

NTSTATUS WINAPI wow64_NtUpdateWnfStateData( UINT *args )
{
    const void *state_name = get_ptr( &args );
    const void *buffer = get_ptr( &args );
    ULONG length = get_ulong( &args );
    const void *type_id = get_ptr( &args );
    const void *scope = get_ptr( &args );
    ULONG matching_stamp = get_ulong( &args );
    BOOLEAN check_stamp = get_ulong( &args );

    return NtUpdateWnfStateData( state_name, buffer, length, type_id, scope, matching_stamp, check_stamp );
}

NTSTATUS WINAPI wow64_NtDeleteWnfStateData( UINT *args )
{
    const void *state_name = get_ptr( &args );
    const void *scope = get_ptr( &args );

    return NtDeleteWnfStateData( state_name, scope );
}

NTSTATUS WINAPI wow64_NtQueryWnfStateNameInformation( UINT *args )
{
    const void *state_name = get_ptr( &args );
    ULONG info_class = get_ulong( &args );
    const void *scope = get_ptr( &args );
    void *info_buf = get_ptr( &args );
    ULONG info_size = get_ulong( &args );

    return NtQueryWnfStateNameInformation( state_name, info_class, scope, info_buf, info_size );
}

NTSTATUS WINAPI wow64_NtSubscribeWnfStateChange( UINT *args )
{
    const void *state_name = get_ptr( &args );
    ULONG *change_stamp = get_ptr( &args );
    ULONG event_mask = get_ulong( &args );
    void *sub_id = get_ptr( &args );

    return NtSubscribeWnfStateChange( state_name, change_stamp, event_mask, sub_id );
}

NTSTATUS WINAPI wow64_NtUnsubscribeWnfStateChange( UINT *args )
{
    const void *state_name = get_ptr( &args );
    return NtUnsubscribeWnfStateChange( state_name );
}

NTSTATUS WINAPI wow64_NtGetCompleteWnfStateSubscription( UINT *args )
{
    const void *old_name = get_ptr( &args );
    ULONG64 *old_pid = get_ptr( &args );
    ULONG old_opts = get_ulong( &args );
    ULONG old_mask = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG size = get_ulong( &args );

    return NtGetCompleteWnfStateSubscription( old_name, old_pid, old_opts, old_mask, buffer, size );
}

NTSTATUS WINAPI wow64_NtSetWnfProcessNotificationEvent( UINT *args )
{
    HANDLE event = get_handle( &args );
    return NtSetWnfProcessNotificationEvent( event );
}

/* Boot, Driver, System Environment, MUI, Power, Profile, KTM, Session, Misc thunks */

NTSTATUS WINAPI wow64_NtAddBootEntry( UINT *args )
{
    void *entry = get_ptr( &args );
    ULONG *id = get_ptr( &args );
    return NtAddBootEntry( entry, id );
}

NTSTATUS WINAPI wow64_NtDeleteBootEntry( UINT *args )
{
    ULONG id = get_ulong( &args );
    return NtDeleteBootEntry( id );
}

NTSTATUS WINAPI wow64_NtModifyBootEntry( UINT *args )
{
    void *entry = get_ptr( &args );
    return NtModifyBootEntry( entry );
}

NTSTATUS WINAPI wow64_NtEnumerateBootEntries( UINT *args )
{
    void *buffer = get_ptr( &args );
    ULONG *length = get_ptr( &args );
    return NtEnumerateBootEntries( buffer, length );
}

NTSTATUS WINAPI wow64_NtQueryBootEntryOrder( UINT *args )
{
    ULONG *ids = get_ptr( &args );
    ULONG *count = get_ptr( &args );
    return NtQueryBootEntryOrder( ids, count );
}

NTSTATUS WINAPI wow64_NtSetBootEntryOrder( UINT *args )
{
    ULONG *ids = get_ptr( &args );
    ULONG count = get_ulong( &args );
    return NtSetBootEntryOrder( ids, count );
}

NTSTATUS WINAPI wow64_NtQueryBootOptions( UINT *args )
{
    void *options = get_ptr( &args );
    ULONG *length = get_ptr( &args );
    return NtQueryBootOptions( options, length );
}

NTSTATUS WINAPI wow64_NtSetBootOptions( UINT *args )
{
    void *options = get_ptr( &args );
    ULONG fields = get_ulong( &args );
    return NtSetBootOptions( options, fields );
}

NTSTATUS WINAPI wow64_NtFilterBootOption( UINT *args )
{
    ULONG op = get_ulong( &args );
    ULONG obj_type = get_ulong( &args );
    ULONG elem_type = get_ulong( &args );
    void *data = get_ptr( &args );
    ULONG data_size = get_ulong( &args );
    return NtFilterBootOption( op, obj_type, elem_type, data, data_size );
}

NTSTATUS WINAPI wow64_NtSerializeBoot( UINT *args )
{
    return NtSerializeBoot();
}

NTSTATUS WINAPI wow64_NtDisableLastKnownGood( UINT *args )
{
    return NtDisableLastKnownGood();
}

NTSTATUS WINAPI wow64_NtEnableLastKnownGood( UINT *args )
{
    return NtEnableLastKnownGood();
}

NTSTATUS WINAPI wow64_NtAddDriverEntry( UINT *args )
{
    void *entry = get_ptr( &args );
    ULONG *id = get_ptr( &args );
    return NtAddDriverEntry( entry, id );
}

NTSTATUS WINAPI wow64_NtDeleteDriverEntry( UINT *args )
{
    ULONG id = get_ulong( &args );
    return NtDeleteDriverEntry( id );
}

NTSTATUS WINAPI wow64_NtModifyDriverEntry( UINT *args )
{
    void *entry = get_ptr( &args );
    return NtModifyDriverEntry( entry );
}

NTSTATUS WINAPI wow64_NtEnumerateDriverEntries( UINT *args )
{
    void *buffer = get_ptr( &args );
    ULONG *length = get_ptr( &args );
    return NtEnumerateDriverEntries( buffer, length );
}

NTSTATUS WINAPI wow64_NtQueryDriverEntryOrder( UINT *args )
{
    ULONG *ids = get_ptr( &args );
    ULONG *count = get_ptr( &args );
    return NtQueryDriverEntryOrder( ids, count );
}

NTSTATUS WINAPI wow64_NtSetDriverEntryOrder( UINT *args )
{
    ULONG *ids = get_ptr( &args );
    ULONG count = get_ulong( &args );
    return NtSetDriverEntryOrder( ids, count );
}

NTSTATUS WINAPI wow64_NtEnumerateSystemEnvironmentValuesEx( UINT *args )
{
    ULONG info_class = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG *length = get_ptr( &args );
    return NtEnumerateSystemEnvironmentValuesEx( info_class, buffer, length );
}

NTSTATUS WINAPI wow64_NtSetSystemEnvironmentValue( UINT *args )
{
    UNICODE_STRING32 *name32 = get_ptr( &args );
    UNICODE_STRING32 *val32 = get_ptr( &args );
    UNICODE_STRING name, val;
    return NtSetSystemEnvironmentValue( unicode_str_32to64( &name, name32 ), unicode_str_32to64( &val, val32 ) );
}

NTSTATUS WINAPI wow64_NtSetSystemEnvironmentValueEx( UINT *args )
{
    UNICODE_STRING32 *name32 = get_ptr( &args );
    GUID *vendor = get_ptr( &args );
    void *val = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG attrs = get_ulong( &args );
    UNICODE_STRING name;
    return NtSetSystemEnvironmentValueEx( unicode_str_32to64( &name, name32 ), vendor, val, length, attrs );
}

NTSTATUS WINAPI wow64_NtFlushInstallUILanguage( UINT *args )
{
    LANGID lang = (LANGID)get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtFlushInstallUILanguage( lang, flags );
}

NTSTATUS WINAPI wow64_NtGetMUIRegistryInfo( UINT *args )
{
    ULONG flags = get_ulong( &args );
    ULONG *size = get_ptr( &args );
    void *data = get_ptr( &args );
    return NtGetMUIRegistryInfo( flags, size, data );
}

NTSTATUS WINAPI wow64_NtGetDevicePowerState( UINT *args )
{
    HANDLE device = get_handle( &args );
    DEVICE_POWER_STATE *state = get_ptr( &args );
    return NtGetDevicePowerState( device, state );
}

NTSTATUS WINAPI wow64_NtSetSystemPowerState( UINT *args )
{
    POWER_ACTION action = get_ulong( &args );
    SYSTEM_POWER_STATE min_state = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtSetSystemPowerState( action, min_state, flags );
}

NTSTATUS WINAPI wow64_NtCreateProfile( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    HANDLE process = get_handle( &args );
    void *base = get_ptr( &args );
    ULONG size = get_ulong( &args );
    ULONG bucket = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG buf_size = get_ulong( &args );
    KPROFILE_SOURCE source = get_ulong( &args );
    KAFFINITY affinity = get_ulong( &args );
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateProfile( &handle, process, base, size, bucket, buffer, buf_size, source, affinity );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtCreateProfileEx( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    HANDLE process = get_handle( &args );
    void *base = get_ptr( &args );
    SIZE_T size = get_ulong( &args );
    ULONG bucket = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG buf_size = get_ulong( &args );
    KPROFILE_SOURCE source = get_ulong( &args );
    USHORT group_count = (USHORT)get_ulong( &args );
    USHORT *group_affinity = get_ptr( &args );
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateProfileEx( &handle, process, base, size, bucket, buffer, buf_size, source, group_count, group_affinity );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtStartProfile( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtStartProfile( handle );
}

NTSTATUS WINAPI wow64_NtStopProfile( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtStopProfile( handle );
}

NTSTATUS WINAPI wow64_NtQueryIntervalProfile( UINT *args )
{
    KPROFILE_SOURCE source = get_ulong( &args );
    ULONG *interval = get_ptr( &args );
    return NtQueryIntervalProfile( source, interval );
}

NTSTATUS WINAPI wow64_NtDrawText( UINT *args )
{
    UNICODE_STRING32 *str32 = get_ptr( &args );
    UNICODE_STRING str;
    return NtDrawText( unicode_str_32to64( &str, str32 ) );
}

NTSTATUS WINAPI wow64_NtDirectGraphicsCall( UINT *args )
{
    ULONG func = get_ulong( &args );
    ULONG in_size = get_ulong( &args );
    void *in_buf = get_ptr( &args );
    ULONG out_size = get_ulong( &args );
    void *out_buf = get_ptr( &args );
    return NtDirectGraphicsCall( func, in_size, in_buf, out_size, out_buf );
}

NTSTATUS WINAPI wow64_NtLockProductActivationKeys( UINT *args )
{
    ULONG *pver = get_ptr( &args );
    ULONG *psafe = get_ptr( &args );
    return NtLockProductActivationKeys( pver, psafe );
}

NTSTATUS WINAPI wow64_NtManageHotPatch( UINT *args )
{
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG info_len = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtManageHotPatch( info_class, info, info_len, ret_len );
}

NTSTATUS WINAPI wow64_NtManageWobTicket( UINT *args )
{
    ULONG op = get_ulong( &args );
    void *in_buf = get_ptr( &args );
    ULONG in_len = get_ulong( &args );
    void *out_buf = get_ptr( &args );
    return NtManageWobTicket( op, in_buf, in_len, out_buf );
}

NTSTATUS WINAPI wow64_NtMapCMFModule( UINT *args )
{
    ULONG what = get_ulong( &args );
    ULONG index = get_ulong( &args );
    ULONG *cache_idx = get_ptr( &args );
    ULONG *cache_flags = get_ptr( &args );
    ULONG *view_size = get_ptr( &args );
    ULONG *base32 = get_ptr( &args );
    void *base = NULL;
    NTSTATUS status;

    status = NtMapCMFModule( what, index, cache_idx, cache_flags, view_size, base32 ? &base : NULL );
    put_addr( base32, base );
    return status;
}

NTSTATUS WINAPI wow64_NtPlugPlayControl( UINT *args )
{
    ULONG control_class = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG length = get_ulong( &args );
    return NtPlugPlayControl( control_class, buffer, length );
}

NTSTATUS WINAPI wow64_NtSetDefaultHardErrorPort( UINT *args )
{
    HANDLE port = get_handle( &args );
    return NtSetDefaultHardErrorPort( port );
}

NTSTATUS WINAPI wow64_NtSetUuidSeed( UINT *args )
{
    UCHAR *seed = get_ptr( &args );
    return NtSetUuidSeed( seed );
}

NTSTATUS WINAPI wow64_NtVdmControl( UINT *args )
{
    ULONG service = get_ulong( &args );
    void *data = get_ptr( &args );
    return NtVdmControl( service, data );
}

NTSTATUS WINAPI wow64_NtOpenSession( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenSession( &handle, access, objattr_32to64( &attr, attr32 ) );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtNotifyChangeSession( UINT *args )
{
    HANDLE session = get_handle( &args );
    ULONG seq = get_ulong( &args );
    LARGE_INTEGER *time = get_ptr( &args );
    ULONG action = get_ulong( &args );
    ULONG state = get_ulong( &args );
    void *data = get_ptr( &args );
    ULONG data_len = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtNotifyChangeSession( session, seq, time, action, state, data, data_len, flags );
}

/* KTM thunks */

NTSTATUS WINAPI wow64_NtCreateTransactionManager( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    UNICODE_STRING32 *log32 = get_ptr( &args );
    ULONG opts = get_ulong( &args );
    ULONG strength = get_ulong( &args );
    struct object_attr64 attr;
    UNICODE_STRING log;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateTransactionManager( &handle, access, objattr_32to64( &attr, attr32 ),
                                         unicode_str_32to64( &log, log32 ), opts, strength );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtOpenTransactionManager( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    UNICODE_STRING32 *log32 = get_ptr( &args );
    GUID *guid = get_ptr( &args );
    ULONG opts = get_ulong( &args );
    struct object_attr64 attr;
    UNICODE_STRING log;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenTransactionManager( &handle, access, objattr_32to64( &attr, attr32 ),
                                       unicode_str_32to64( &log, log32 ), guid, opts );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtQueryInformationTransactionManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtQueryInformationTransactionManager( handle, info_class, info, length, ret_len );
}

NTSTATUS WINAPI wow64_NtSetInformationTransactionManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    return NtSetInformationTransactionManager( handle, info_class, info, length );
}

NTSTATUS WINAPI wow64_NtRecoverTransactionManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtRecoverTransactionManager( handle );
}

NTSTATUS WINAPI wow64_NtRenameTransactionManager( UINT *args )
{
    UNICODE_STRING32 *log32 = get_ptr( &args );
    GUID *guid = get_ptr( &args );
    UNICODE_STRING log;
    return NtRenameTransactionManager( unicode_str_32to64( &log, log32 ), guid );
}

NTSTATUS WINAPI wow64_NtRollforwardTransactionManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtRollforwardTransactionManager( handle, clock );
}

NTSTATUS WINAPI wow64_NtCreateResourceManager( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    HANDLE tm = get_handle( &args );
    GUID *guid = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG opts = get_ulong( &args );
    UNICODE_STRING32 *desc32 = get_ptr( &args );
    struct object_attr64 attr;
    UNICODE_STRING desc;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateResourceManager( &handle, access, tm, guid, objattr_32to64( &attr, attr32 ),
                                      opts, unicode_str_32to64( &desc, desc32 ) );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtOpenResourceManager( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    HANDLE tm = get_handle( &args );
    GUID *guid = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenResourceManager( &handle, access, tm, guid, objattr_32to64( &attr, attr32 ) );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtQueryInformationResourceManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtQueryInformationResourceManager( handle, info_class, info, length, ret_len );
}

NTSTATUS WINAPI wow64_NtSetInformationResourceManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    return NtSetInformationResourceManager( handle, info_class, info, length );
}

NTSTATUS WINAPI wow64_NtRecoverResourceManager( UINT *args )
{
    HANDLE handle = get_handle( &args );
    return NtRecoverResourceManager( handle );
}

NTSTATUS WINAPI wow64_NtGetNotificationResourceManager( UINT *args )
{
    HANDLE rm = get_handle( &args );
    void *notif = get_ptr( &args );
    ULONG length = get_ulong( &args );
    LARGE_INTEGER *timeout = get_ptr( &args );
    ULONG *ret_len = get_ptr( &args );
    ULONG async_flag = get_ulong( &args );
    ULONG_PTR async_ctx = get_ulong( &args );
    return NtGetNotificationResourceManager( rm, notif, length, timeout, ret_len, async_flag, async_ctx );
}

NTSTATUS WINAPI wow64_NtRegisterProtocolAddressInformation( UINT *args )
{
    HANDLE rm = get_handle( &args );
    GUID *proto = get_ptr( &args );
    ULONG size = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG opts = get_ulong( &args );
    return NtRegisterProtocolAddressInformation( rm, proto, size, info, opts );
}

NTSTATUS WINAPI wow64_NtOpenTransaction( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    GUID *uow = get_ptr( &args );
    HANDLE tm = get_handle( &args );
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenTransaction( &handle, access, objattr_32to64( &attr, attr32 ), uow, tm );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtQueryInformationTransaction( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtQueryInformationTransaction( handle, info_class, info, length, ret_len );
}

NTSTATUS WINAPI wow64_NtSetInformationTransaction( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    return NtSetInformationTransaction( handle, info_class, info, length );
}

NTSTATUS WINAPI wow64_NtEnumerateTransactionObject( UINT *args )
{
    HANDLE root = get_handle( &args );
    ULONG query_type = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtEnumerateTransactionObject( root, query_type, buffer, length, ret_len );
}

NTSTATUS WINAPI wow64_NtFreezeTransactions( UINT *args )
{
    LARGE_INTEGER *freeze = get_ptr( &args );
    LARGE_INTEGER *thaw = get_ptr( &args );
    return NtFreezeTransactions( freeze, thaw );
}

NTSTATUS WINAPI wow64_NtThawTransactions( UINT *args )
{
    return NtThawTransactions();
}

NTSTATUS WINAPI wow64_NtCreateEnlistment( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    HANDLE rm = get_handle( &args );
    HANDLE tx = get_handle( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    ULONG opts = get_ulong( &args );
    ULONG mask = get_ulong( &args );
    void *key = get_ptr( &args );
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateEnlistment( &handle, access, rm, tx, objattr_32to64( &attr, attr32 ), opts, mask, key );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtOpenEnlistment( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    HANDLE rm = get_handle( &args );
    GUID *guid = get_ptr( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtOpenEnlistment( &handle, access, rm, guid, objattr_32to64( &attr, attr32 ) );
    put_handle( handle_ptr, handle );
    return status;
}

NTSTATUS WINAPI wow64_NtQueryInformationEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );
    return NtQueryInformationEnlistment( handle, info_class, info, length, ret_len );
}

NTSTATUS WINAPI wow64_NtSetInformationEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG length = get_ulong( &args );
    return NtSetInformationEnlistment( handle, info_class, info, length );
}

NTSTATUS WINAPI wow64_NtRecoverEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    void *key = get_ptr( &args );
    return NtRecoverEnlistment( handle, key );
}

NTSTATUS WINAPI wow64_NtReadOnlyEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtReadOnlyEnlistment( handle, clock );
}

NTSTATUS WINAPI wow64_NtPrePrepareEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtPrePrepareEnlistment( handle, clock );
}

NTSTATUS WINAPI wow64_NtPrePrepareComplete( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtPrePrepareComplete( handle, clock );
}

NTSTATUS WINAPI wow64_NtPrepareEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtPrepareEnlistment( handle, clock );
}

NTSTATUS WINAPI wow64_NtPrepareComplete( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtPrepareComplete( handle, clock );
}

NTSTATUS WINAPI wow64_NtCommitEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtCommitEnlistment( handle, clock );
}

NTSTATUS WINAPI wow64_NtCommitComplete( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtCommitComplete( handle, clock );
}

NTSTATUS WINAPI wow64_NtRollbackEnlistment( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtRollbackEnlistment( handle, clock );
}

NTSTATUS WINAPI wow64_NtRollbackComplete( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtRollbackComplete( handle, clock );
}

NTSTATUS WINAPI wow64_NtSinglePhaseReject( UINT *args )
{
    HANDLE handle = get_handle( &args );
    LARGE_INTEGER *clock = get_ptr( &args );
    return NtSinglePhaseReject( handle, clock );
}

NTSTATUS WINAPI wow64_NtPropagationComplete( UINT *args )
{
    HANDLE rm = get_handle( &args );
    ULONG cookie = get_ulong( &args );
    ULONG len = get_ulong( &args );
    void *buf = get_ptr( &args );
    return NtPropagationComplete( rm, cookie, len, buf );
}

NTSTATUS WINAPI wow64_NtPropagationFailed( UINT *args )
{
    HANDLE rm = get_handle( &args );
    ULONG cookie = get_ulong( &args );
    NTSTATUS status = get_ulong( &args );
    return NtPropagationFailed( rm, cookie, status );
}
