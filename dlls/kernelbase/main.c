/*
 * Copyright 2016 Michael Müller
 * Copyright 2017 Andrey Gusev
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

#define COBJMACROS

#include "ntstatus.h"
#include "windows.h"
#include "appmodel.h"
#include "shlwapi.h"
#include "perflib.h"
#include "winternl.h"
#include "winperf.h"

#include "wine/debug.h"
#include "kernelbase.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(kernelbase);


BOOL is_wow64 = FALSE;

/***********************************************************************
 *           DllMain
 */
BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved )
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls( hinst );
        IsWow64Process( GetCurrentProcess(), &is_wow64 );
        init_global_data();
        init_locale( hinst );
        init_startup_info( NtCurrentTeb()->Peb->ProcessParameters );
        init_console();
    }
    return TRUE;
}


/***********************************************************************
 *           MulDiv   (kernelbase.@)
 */
INT WINAPI MulDiv( INT a, INT b, INT c )
{
    LONGLONG ret;

    if (!c) return -1;

    /* We want to deal with a positive divisor to simplify the logic. */
    if (c < 0)
    {
        a = -a;
        c = -c;
    }

    /* If the result is positive, we "add" to round. else, we subtract to round. */
    if ((a < 0 && b < 0) || (a >= 0 && b >= 0))
        ret = (((LONGLONG)a * b) + (c / 2)) / c;
    else
        ret = (((LONGLONG)a * b) - (c / 2)) / c;

    if (ret > 2147483647 || ret < -2147483647) return -1;
    return ret;
}

static LONG app_policy_query_token( HANDLE token, BOOL *is_uwp, BOOL *is_packaged )
{
    TOKEN_STATISTICS tok_stats, cur_stats;
    DWORD is_app = 0, retlen = 0;
    NTSTATUS status;

    *is_uwp = FALSE;
    *is_packaged = FALSE;

    status = NtQueryInformationToken( token, TokenStatistics, &tok_stats, sizeof(tok_stats), &retlen );
    if (status < 0)
        return HRESULT_FROM_NT( status );

    if (NtQueryInformationToken( token, TokenIsAppContainer, &is_app, sizeof(is_app), &retlen ) == STATUS_SUCCESS && is_app)
    {
        *is_uwp = TRUE;
        *is_packaged = TRUE;
        return ERROR_SUCCESS;
    }

    if (token == GetCurrentProcessToken() ||
        (NtQueryInformationToken( GetCurrentProcessToken(), TokenStatistics,
                                  &cur_stats, sizeof(cur_stats), &retlen ) == STATUS_SUCCESS &&
         tok_stats.TokenId.LowPart == cur_stats.TokenId.LowPart &&
         tok_stats.TokenId.HighPart == cur_stats.TokenId.HighPart))
    {
        appmodel_get_process_policy_mode( is_packaged, is_uwp );
    }
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetClrCompat (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetClrCompat( HANDLE token, AppPolicyClrCompat *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    if (is_uwp) *policy = AppPolicyClrCompat_Universal;
    else if (is_packaged) *policy = AppPolicyClrCompat_PackagedDesktop;
    else *policy = AppPolicyClrCompat_ClassicDesktop;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetCreateFileAccess (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetCreateFileAccess( HANDLE token, AppPolicyCreateFileAccess *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyCreateFileAccess_Limited : AppPolicyCreateFileAccess_Full;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetLifecycleManagement (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetLifecycleManagement( HANDLE token, AppPolicyLifecycleManagement *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyLifecycleManagement_Managed : AppPolicyLifecycleManagement_Unmanaged;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetMediaFoundationCodecLoading (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetMediaFoundationCodecLoading( HANDLE token, AppPolicyMediaFoundationCodecLoading *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyMediaFoundationCodecLoading_InboxOnly : AppPolicyMediaFoundationCodecLoading_All;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetProcessTerminationMethod (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetProcessTerminationMethod( HANDLE token, AppPolicyProcessTerminationMethod *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyProcessTerminationMethod_TerminateProcess : AppPolicyProcessTerminationMethod_ExitProcess;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetThreadInitializationType (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetThreadInitializationType( HANDLE token, AppPolicyThreadInitializationType *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyThreadInitializationType_InitializeWinRT : AppPolicyThreadInitializationType_None;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetShowDeveloperDiagnostic (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetShowDeveloperDiagnostic( HANDLE token, AppPolicyShowDeveloperDiagnostic *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = AppPolicyShowDeveloperDiagnostic_ShowUI;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          AppPolicyGetWindowingModel (KERNELBASE.@)
 */
LONG WINAPI AppPolicyGetWindowingModel( HANDLE token, AppPolicyWindowingModel *policy )
{
    BOOL is_uwp, is_packaged;
    LONG ret;

    TRACE( "(%p, %p)\n", token, policy );

    if (!token || !policy) return ERROR_INVALID_PARAMETER;
    *policy = 0;

    if ((ret = app_policy_query_token( token, &is_uwp, &is_packaged )))
        return ret;

    *policy = is_uwp ? AppPolicyWindowingModel_Universal : AppPolicyWindowingModel_ClassicDesktop;
    return ERROR_SUCCESS;
}

struct counterset_template
{
    PERF_COUNTERSET_INFO counterset;
    PERF_COUNTER_INFO counter[1];
};

struct counterset_instance
{
    struct list entry;
    struct counterset_template *template;
    PERF_COUNTERSET_INSTANCE instance;
};

struct perf_provider
{
    GUID guid;
    PERFLIBREQUEST callback;
    struct counterset_template **countersets;
    unsigned int counterset_count;

    struct list instance_list;
};

static struct perf_provider *perf_provider_from_handle(HANDLE prov)
{
    return (struct perf_provider *)prov;
}

/***********************************************************************
 *           PerfCreateInstance   (KERNELBASE.@)
 */
PERF_COUNTERSET_INSTANCE WINAPI *PerfCreateInstance( HANDLE handle, const GUID *guid,
                                                     const WCHAR *name, ULONG id )
{
    struct perf_provider *prov = perf_provider_from_handle( handle );
    struct counterset_template *template;
    struct counterset_instance *inst;
    unsigned int i;
    ULONG size;

    FIXME( "handle %p, guid %s, name %s, id %lu semi-stub.\n", handle, debugstr_guid(guid), debugstr_w(name), id );

    if (!prov || !guid || !name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    for (i = 0; i < prov->counterset_count; ++i)
        if (IsEqualGUID(guid, &prov->countersets[i]->counterset.CounterSetGuid)) break;

    if (i == prov->counterset_count)
    {
        SetLastError( ERROR_NOT_FOUND );
        return NULL;
    }

    template = prov->countersets[i];

    LIST_FOR_EACH_ENTRY(inst, &prov->instance_list, struct counterset_instance, entry)
    {
        if (inst->template == template && inst->instance.InstanceId == id)
        {
            SetLastError( ERROR_ALREADY_EXISTS );
            return NULL;
        }
    }

    size = (sizeof(PERF_COUNTERSET_INSTANCE) + template->counterset.NumCounters * sizeof(UINT64)
            + (lstrlenW( name ) + 1) * sizeof(WCHAR) + 7) & ~7;
    inst = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY,
                      offsetof(struct counterset_instance, instance) + size );
    if (!inst)
    {
        SetLastError( ERROR_OUTOFMEMORY );
        return NULL;
    }

    inst->template = template;
    inst->instance.CounterSetGuid = *guid;
    inst->instance.dwSize = size;
    inst->instance.InstanceId = id;
    inst->instance.InstanceNameOffset = sizeof(PERF_COUNTERSET_INSTANCE)
                                        + template->counterset.NumCounters * sizeof(UINT64);
    inst->instance.InstanceNameSize = (lstrlenW( name ) + 1) * sizeof(WCHAR);
    memcpy( (BYTE *)&inst->instance + inst->instance.InstanceNameOffset, name, inst->instance.InstanceNameSize );
    list_add_tail( &prov->instance_list, &inst->entry );

    return &inst->instance;
}

/***********************************************************************
 *           PerfDeleteInstance   (KERNELBASE.@)
 */
ULONG WINAPI PerfDeleteInstance(HANDLE provider, PERF_COUNTERSET_INSTANCE *block)
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    struct counterset_instance *inst;

    TRACE( "provider %p, block %p.\n", provider, block );

    if (!prov || !block) return ERROR_INVALID_PARAMETER;

    inst = CONTAINING_RECORD(block, struct counterset_instance, instance);
    list_remove( &inst->entry );
    HeapFree( GetProcessHeap(), 0, inst );

    return ERROR_SUCCESS;
}

/***********************************************************************
 *           PerfSetCounterSetInfo   (KERNELBASE.@)
 */
ULONG WINAPI PerfSetCounterSetInfo( HANDLE handle, PERF_COUNTERSET_INFO *template, ULONG size )
{
    struct perf_provider *prov = perf_provider_from_handle( handle );
    struct counterset_template **new_array;
    struct counterset_template *new;
    unsigned int i;

    FIXME( "handle %p, template %p, size %lu semi-stub.\n", handle, template, size );

    if (!prov || !template) return ERROR_INVALID_PARAMETER;
    if (!template->NumCounters) return ERROR_INVALID_PARAMETER;
    if (size < sizeof(*template) || (size - (sizeof(*template))) / sizeof(PERF_COUNTER_INFO) < template->NumCounters)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < prov->counterset_count; ++i)
    {
        if (IsEqualGUID( &template->CounterSetGuid, &prov->countersets[i]->counterset.CounterSetGuid ))
            return ERROR_ALREADY_EXISTS;
    }

    size = offsetof( struct counterset_template, counter[template->NumCounters] );
    if (!(new = HeapAlloc( GetProcessHeap(), 0, size ))) return ERROR_OUTOFMEMORY;

    if (prov->counterset_count)
        new_array = HeapReAlloc( GetProcessHeap(), 0, prov->countersets,
                                 sizeof(*prov->countersets) * (prov->counterset_count + 1) );
    else
        new_array = HeapAlloc( GetProcessHeap(), 0, sizeof(*prov->countersets) );

    if (!new_array)
    {
        HeapFree( GetProcessHeap(), 0, new );
        return ERROR_OUTOFMEMORY;
    }
    memcpy( new, template, size );
    for (i = 0; i < template->NumCounters; ++i)
        new->counter[i].Offset = i * sizeof(UINT64);
    new_array[prov->counterset_count++] = new;
    prov->countersets = new_array;

    return STATUS_SUCCESS;
}

static PERF_COUNTER_INFO* get_performance_counter_info(PERF_COUNTERSET_INSTANCE *instance, ULONG counter_id)
{
    unsigned int i;
    struct counterset_template *template;
    struct counterset_instance *inst;

    inst = CONTAINING_RECORD(instance, struct counterset_instance, instance);
    template = inst->template;

    for (i = 0; i < template->counterset.NumCounters; ++i)
        if (template->counter[i].CounterId == counter_id) return  &template->counter[i];

    return NULL;
}

/***********************************************************************
 *           PerfSetCounterRefValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfSetCounterRefValue(HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                    ULONG counterid, void *address)
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO* counter;

    FIXME( "provider %p, instance %p, counterid %lu, address %p semi-stub.\n",
           provider, instance, counterid, address );

    if (!prov || !instance || !address) return ERROR_INVALID_PARAMETER;

    counter = get_performance_counter_info(instance, counterid);

    if (counter == NULL) return ERROR_NOT_FOUND;
    if (!(counter->Attrib & PERF_ATTRIB_BY_REFERENCE)) return ERROR_INVALID_PARAMETER;

    *(void **)((BYTE *)(instance + 1) + counter->Offset) = address;

    return STATUS_SUCCESS;
}

/***********************************************************************
 *           PerfSetULongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfSetULongCounterValue(HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                      ULONG counterid, ULONG value)
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO* counter;

    TRACE( "provider %p, instance %p, counterid %lu, address %lu semi-stub.\n",
           provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;

    counter = get_performance_counter_info(instance, counterid);

    if (counter == NULL) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (counter->Type & PERF_SIZE_LARGE) return ERROR_INVALID_PARAMETER;

    *(ULONG*)((BYTE *)(instance + 1) + counter->Offset) = value;

    return STATUS_SUCCESS;
}

/***********************************************************************
 *           PerfSetULongLongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfSetULongLongCounterValue(HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                          ULONG counterid, ULONGLONG value)
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO* counter;

    TRACE( "provider %p, instance %p, counterid %lu, address %I64u semi-stub.\n",
           provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;

    counter = get_performance_counter_info(instance, counterid);

    if (counter == NULL) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (!(counter->Type & PERF_SIZE_LARGE)) return ERROR_INVALID_PARAMETER;

    *(ULONGLONG*)((BYTE *)(instance + 1) + counter->Offset) = value;

    return STATUS_SUCCESS;
}

/***********************************************************************
 *           PerfIncrementULongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfIncrementULongCounterValue( HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                             ULONG counterid, ULONG value )
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO *counter;

    TRACE( "provider %p, instance %p, counterid %lu, value %lu.\n", provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;
    counter = get_performance_counter_info( instance, counterid );
    if (!counter) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (counter->Type & PERF_SIZE_LARGE) return ERROR_INVALID_PARAMETER;

    InterlockedExchangeAdd( (LONG *)((BYTE *)(instance + 1) + counter->Offset), (LONG)value );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           PerfDecrementULongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfDecrementULongCounterValue( HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                             ULONG counterid, ULONG value )
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO *counter;

    TRACE( "provider %p, instance %p, counterid %lu, value %lu.\n", provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;
    counter = get_performance_counter_info( instance, counterid );
    if (!counter) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (counter->Type & PERF_SIZE_LARGE) return ERROR_INVALID_PARAMETER;

    InterlockedExchangeAdd( (LONG *)((BYTE *)(instance + 1) + counter->Offset), -(LONG)value );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           PerfIncrementULongLongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfIncrementULongLongCounterValue( HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                                 ULONG counterid, ULONGLONG value )
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO *counter;

    TRACE( "provider %p, instance %p, counterid %lu, value %I64u.\n", provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;
    counter = get_performance_counter_info( instance, counterid );
    if (!counter) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (!(counter->Type & PERF_SIZE_LARGE)) return ERROR_INVALID_PARAMETER;

    InterlockedExchangeAdd64( (LONGLONG *)((BYTE *)(instance + 1) + counter->Offset), (LONGLONG)value );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           PerfDecrementULongLongCounterValue   (KERNELBASE.@)
 */
ULONG WINAPI PerfDecrementULongLongCounterValue( HANDLE provider, PERF_COUNTERSET_INSTANCE *instance,
                                                 ULONG counterid, ULONGLONG value )
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    PERF_COUNTER_INFO *counter;

    TRACE( "provider %p, instance %p, counterid %lu, value %I64u.\n", provider, instance, counterid, value );

    if (!prov || !instance) return ERROR_INVALID_PARAMETER;
    counter = get_performance_counter_info( instance, counterid );
    if (!counter) return ERROR_NOT_FOUND;
    if (counter->Attrib & PERF_ATTRIB_BY_REFERENCE) return ERROR_INVALID_PARAMETER;
    if (!(counter->Type & PERF_SIZE_LARGE)) return ERROR_INVALID_PARAMETER;

    InterlockedExchangeAdd64( (LONGLONG *)((BYTE *)(instance + 1) + counter->Offset), -(LONGLONG)value );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           PerfQueryInstance   (KERNELBASE.@)
 */
PERF_COUNTERSET_INSTANCE * WINAPI PerfQueryInstance( HANDLE provider, const GUID *guid,
                                                     const WCHAR *name, ULONG id )
{
    struct perf_provider *prov = perf_provider_from_handle( provider );
    struct counterset_instance *inst;

    TRACE( "provider %p, guid %s, name %s, id %lu.\n", provider, debugstr_guid(guid), debugstr_w(name), id );

    if (!prov || !guid || !name)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    LIST_FOR_EACH_ENTRY( inst, &prov->instance_list, struct counterset_instance, entry )
    {
        const WCHAR *inst_name = (const WCHAR *)((const BYTE *)&inst->instance + inst->instance.InstanceNameOffset);
        if (IsEqualGUID( &inst->instance.CounterSetGuid, guid ) &&
            inst->instance.InstanceId == id && !wcscmp( inst_name, name ))
            return &inst->instance;
    }

    SetLastError( ERROR_NOT_FOUND );
    return NULL;
}

/***********************************************************************
 *           PerfStartProvider   (KERNELBASE.@)
 */
ULONG WINAPI PerfStartProvider( GUID *guid, PERFLIBREQUEST callback, HANDLE *provider )
{
    PERF_PROVIDER_CONTEXT ctx;

    FIXME( "guid %s, callback %p, provider %p semi-stub.\n", debugstr_guid(guid), callback, provider );

    memset( &ctx, 0, sizeof(ctx) );
    ctx.ContextSize = sizeof(ctx);
    ctx.ControlCallback = callback;

    return PerfStartProviderEx( guid, &ctx, provider );
}

/***********************************************************************
 *           PerfStartProviderEx   (KERNELBASE.@)
 */
ULONG WINAPI PerfStartProviderEx( GUID *guid, PERF_PROVIDER_CONTEXT *context, HANDLE *provider )
{
    struct perf_provider *prov;

    FIXME( "guid %s, context %p, provider %p semi-stub.\n", debugstr_guid(guid), context, provider );

    if (!guid || !context || !provider) return ERROR_INVALID_PARAMETER;
    if (context->ContextSize < sizeof(*context)) return ERROR_INVALID_PARAMETER;

    if (context->MemAllocRoutine || context->MemFreeRoutine)
        FIXME("Memory allocation routine is not supported.\n");

    if (!(prov = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*prov) ))) return ERROR_OUTOFMEMORY;
    list_init( &prov->instance_list );
    memcpy( &prov->guid, guid, sizeof(prov->guid) );
    prov->callback = context->ControlCallback;
    *provider = prov;

    return STATUS_SUCCESS;
}

/***********************************************************************
 *           PerfStopProvider   (KERNELBASE.@)
 */
ULONG WINAPI PerfStopProvider(HANDLE handle)
{
    struct perf_provider *prov = perf_provider_from_handle( handle );
    struct counterset_instance *inst, *next;
    unsigned int i;

    TRACE( "handle %p.\n", handle );

    if (!list_empty( &prov->instance_list ))
        WARN( "Stopping provider with active counter instances.\n" );

    LIST_FOR_EACH_ENTRY_SAFE(inst, next, &prov->instance_list, struct counterset_instance, entry)
    {
        list_remove( &inst->entry );
        HeapFree( GetProcessHeap(), 0, inst );
    }

    for (i = 0; i < prov->counterset_count; ++i)
        HeapFree( GetProcessHeap(), 0, prov->countersets[i] );
    HeapFree( GetProcessHeap(), 0, prov->countersets );
    HeapFree( GetProcessHeap(), 0, prov );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *           QuirkIsEnabled   (KERNELBASE.@)
 */
BOOL WINAPI QuirkIsEnabled(void *arg)
{
    FIXME("(%p): stub\n", arg);
    return FALSE;
}

/***********************************************************************
 *          QuirkIsEnabled3 (KERNELBASE.@)
 */
BOOL WINAPI QuirkIsEnabled3(void *unk1, void *unk2)
{
    static int once;

    if (!once++)
        FIXME("(%p, %p) stub!\n", unk1, unk2);

    return FALSE;
}

HRESULT WINAPI QISearch(void *base, const QITAB *table, REFIID riid, void **obj)
{
    const QITAB *ptr;
    IUnknown *unk;

    TRACE("%p, %p, %s, %p\n", base, table, debugstr_guid(riid), obj);

    if (!obj)
        return E_POINTER;

    for (ptr = table; ptr->piid; ++ptr)
    {
        TRACE("trying (offset %ld) %s\n", ptr->dwOffset, debugstr_guid(ptr->piid));
        if (IsEqualIID(riid, ptr->piid))
        {
            unk = (IUnknown *)((BYTE *)base + ptr->dwOffset);
            TRACE("matched, returning (%p)\n", unk);
            *obj = unk;
            IUnknown_AddRef(unk);
            return S_OK;
        }
    }

    if (IsEqualIID(riid, &IID_IUnknown))
    {
        unk = (IUnknown *)((BYTE *)base + table->dwOffset);
        TRACE("returning first for IUnknown (%p)\n", unk);
        *obj = unk;
        IUnknown_AddRef(unk);
        return S_OK;
    }

    WARN("Not found %s.\n", debugstr_guid(riid));
    *obj = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI GetAcceptLanguagesA(LPSTR langbuf, DWORD *buflen)
{
    DWORD buflenW, convlen;
    WCHAR *langbufW;
    HRESULT hr;

    TRACE("%p, %p, *%p: %ld\n", langbuf, buflen, buflen, buflen ? *buflen : -1);

    if (!langbuf || !buflen || !*buflen)
        return E_FAIL;

    buflenW = *buflen;
    langbufW = HeapAlloc(GetProcessHeap(), 0, sizeof(WCHAR) * buflenW);
    hr = GetAcceptLanguagesW(langbufW, &buflenW);

    if (hr == S_OK)
    {
        convlen = WideCharToMultiByte(CP_ACP, 0, langbufW, -1, langbuf, *buflen, NULL, NULL);
        convlen--;  /* do not count the terminating 0 */
    }
    else  /* copy partial string anyway */
    {
        convlen = WideCharToMultiByte(CP_ACP, 0, langbufW, *buflen, langbuf, *buflen, NULL, NULL);
        if (convlen < *buflen)
        {
            langbuf[convlen] = 0;
            convlen--;  /* do not count the terminating 0 */
        }
        else
        {
            convlen = *buflen;
        }
    }
    *buflen = buflenW ? convlen : 0;

    HeapFree(GetProcessHeap(), 0, langbufW);
    return hr;
}

static HRESULT lcid_to_rfc1766(LCID lcid, WCHAR *rfc1766, INT len)
{
    WCHAR buffer[6 /* MAX_RFC1766_NAME */];
    INT n = GetLocaleInfoW(lcid, LOCALE_SISO639LANGNAME, buffer, ARRAY_SIZE(buffer));
    INT i;

    if (n)
    {
        i = PRIMARYLANGID(lcid);
        if ((((i == LANG_ENGLISH) || (i == LANG_CHINESE) || (i == LANG_ARABIC)) &&
            (SUBLANGID(lcid) == SUBLANG_DEFAULT)) ||
            (SUBLANGID(lcid) > SUBLANG_DEFAULT)) {

            buffer[n - 1] = '-';
            i = GetLocaleInfoW(lcid, LOCALE_SISO3166CTRYNAME, buffer + n, ARRAY_SIZE(buffer) - n);
            if (!i)
                buffer[n - 1] = '\0';
        }
        else
            i = 0;

        LCMapStringW(LOCALE_USER_DEFAULT, LCMAP_LOWERCASE, buffer, n + i, rfc1766, len);
        return ((n + i) > len) ? E_INVALIDARG : S_OK;
    }
    return E_FAIL;
}

HRESULT WINAPI GetAcceptLanguagesW(WCHAR *langbuf, DWORD *buflen)
{
    DWORD mystrlen, mytype;
    WCHAR *mystr;
    LCID mylcid;
    HKEY mykey;
    LONG lres;
    DWORD len;

    TRACE("%p, %p, *%p: %ld\n", langbuf, buflen, buflen, buflen ? *buflen : -1);

    if (!langbuf || !buflen || !*buflen)
        return E_FAIL;

    mystrlen = (*buflen > 20) ? *buflen : 20 ;
    len = mystrlen * sizeof(WCHAR);
    mystr = HeapAlloc(GetProcessHeap(), 0, len);
    mystr[0] = 0;
    RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Internet Explorer\\International",
                  0, KEY_QUERY_VALUE, &mykey);
    lres = RegQueryValueExW(mykey, L"AcceptLanguage", 0, &mytype, (PBYTE)mystr, &len);
    RegCloseKey(mykey);
    len = lstrlenW(mystr);

    if (!lres && (*buflen > len))
    {
        lstrcpyW(langbuf, mystr);
        *buflen = len;
        HeapFree(GetProcessHeap(), 0, mystr);
        return S_OK;
    }

    /* Did not find a value in the registry or the user buffer is too small */
    mylcid = GetUserDefaultLCID();
    lcid_to_rfc1766(mylcid, mystr, mystrlen);
    len = lstrlenW(mystr);

    memcpy(langbuf, mystr, min(*buflen, len + 1)*sizeof(WCHAR));
    HeapFree(GetProcessHeap(), 0, mystr);

    if (*buflen > len)
    {
        *buflen = len;
        return S_OK;
    }

    *buflen = 0;
    return E_NOT_SUFFICIENT_BUFFER;
}

HRESULT WINAPI GetIntegratedDisplaySize( double *sz_inches )
{
    FIXME( "%p stub.\n", sz_inches );
    return E_NOTIMPL;
}

/***********************************************************************
 *           BaseCheckAppcompatCache   (kernelbase.@)
 */
BOOL WINAPI BaseCheckAppcompatCache( LPCWSTR path, HANDLE file, LPCWSTR env, DWORD *reason )
{
    TRACE( "(%s, %p, %p, %p)\n", debugstr_w(path), file, env, reason );
    if (reason) *reason = 0;
    return FALSE;
}

/***********************************************************************
 *           BaseCleanupAppcompatCacheSupport   (kernelbase.@)
 */
BOOL WINAPI BaseCleanupAppcompatCacheSupport( void *param )
{
    TRACE( "(%p)\n", param );
    return FALSE;
}

/***********************************************************************
 *           BaseDumpAppcompatCache   (kernelbase.@)
 */
BOOL WINAPI BaseDumpAppcompatCache( void )
{
    TRACE( "()\n" );
    return FALSE;
}

/***********************************************************************
 *           BaseInitAppcompatCacheSupport   (kernelbase.@)
 */
BOOL WINAPI BaseInitAppcompatCacheSupport( void )
{
    TRACE( "()\n" );
    return FALSE;
}

/***********************************************************************
 *           BaseUpdateAppcompatCache   (kernelbase.@)
 */
BOOL WINAPI BaseUpdateAppcompatCache( LPCWSTR path, HANDLE file, BOOL remove )
{
    TRACE( "(%s, %p, %d)\n", debugstr_w(path), file, remove );
    return FALSE;
}

/***********************************************************************
 *           CheckGroupPolicyEnabled   (kernelbase.@)
 */
BOOL WINAPI CheckGroupPolicyEnabled( LPCWSTR name, BOOL is_machine )
{
    HKEY root = is_machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY key;
    DWORD value = 0, type = 0, size = sizeof(value);
    BOOL enabled = FALSE;

    TRACE( "(%s, %d)\n", debugstr_w(name), is_machine );

    if (!name) return FALSE;
    if (!RegOpenKeyExW( root, L"Software\\Policies\\Microsoft\\Control Panel\\International",
                        0, KEY_QUERY_VALUE, &key ))
    {
        if (!RegQueryValueExW( key, name, NULL, &type, (BYTE *)&value, &size ) &&
            type == REG_DWORD && value)
            enabled = TRUE;
        RegCloseKey( key );
    }
    return enabled;
}

#ifndef __i386__
/***********************************************************************
 *           __misaligned_access   (kernelbase.@)
 */
void __cdecl __misaligned_access( void )
{
}
#endif


/***********************************************************************
 *           GetOsSafeBootMode   (kernelbase.@)
 */
BOOL WINAPI GetOsSafeBootMode( PDWORD flags )
{
    TRACE( "(%p)\n", flags );
    if (!flags)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *flags = 0;
    return TRUE;
}

/***********************************************************************
 *           GetOsManufacturingMode   (kernelbase.@)
 */
BOOL WINAPI GetOsManufacturingMode( PBOOL enabled )
{
    TRACE( "(%p)\n", enabled );
    if (!enabled)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           SetComputerNameEx2W   (kernelbase.@)
 */
BOOL WINAPI SetComputerNameEx2W( COMPUTER_NAME_FORMAT type, DWORD flags, LPCWSTR name )
{
    TRACE( "(%u, 0x%08lx, %s)\n", type, flags, debugstr_w(name) );
    return SetComputerNameExW( type, name );
}

/***********************************************************************
 *           WTSGetServiceSessionId   (kernelbase.@)
 */
ULONG WINAPI WTSGetServiceSessionId( void )
{
    return 0;
}

/***********************************************************************
 *           WTSIsServerContainer   (kernelbase.@)
 */
BOOL WINAPI WTSIsServerContainer( void )
{
    return FALSE;
}

/***********************************************************************
 *           CeipIsOptedIn   (kernelbase.@)
 */
BOOL WINAPI CeipIsOptedIn( void )
{
    return FALSE;
}

/***********************************************************************
 *           IsDeveloperModeEnabled   (kernelbase.@)
 */
HRESULT WINAPI IsDeveloperModeEnabled( BOOL *enabled )
{
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

/***********************************************************************
 *           IsDeveloperModePolicyApplied   (kernelbase.@)
 */
HRESULT WINAPI IsDeveloperModePolicyApplied( BOOL *applied )
{
    if (!applied) return E_INVALIDARG;
    *applied = FALSE;
    return S_OK;
}

/***********************************************************************
 *           IsSideloadingEnabled   (kernelbase.@)
 */
HRESULT WINAPI IsSideloadingEnabled( BOOL *enabled )
{
    if (!enabled) return E_INVALIDARG;
    *enabled = TRUE;
    return S_OK;
}

/***********************************************************************
 *           IsSideloadingPolicyApplied   (kernelbase.@)
 */
HRESULT WINAPI IsSideloadingPolicyApplied( BOOL *applied )
{
    if (!applied) return E_INVALIDARG;
    *applied = FALSE;
    return S_OK;
}

typedef struct _GAMING_DEVICE_MODEL_INFORMATION_LOCAL
{
    DWORD vendorId;
    DWORD deviceId;
} GAMING_DEVICE_MODEL_INFORMATION_LOCAL;

/***********************************************************************
 *           GetGamingDeviceModelInformation   (kernelbase.@)
 */
HRESULT WINAPI GetGamingDeviceModelInformation( GAMING_DEVICE_MODEL_INFORMATION_LOCAL *info )
{
    TRACE( "(%p)\n", info );
    if (!info) return E_INVALIDARG;
    info->vendorId = 0; /* GAMING_DEVICE_VENDOR_ID_NONE */
    info->deviceId = 0; /* GAMING_DEVICE_DEVICE_ID_NONE */
    return S_OK;
}

/***********************************************************************
 *           BaseFormatObjectAttributes   (kernelbase.@)
 */
POBJECT_ATTRIBUTES WINAPI BaseFormatObjectAttributes( POBJECT_ATTRIBUTES attr,
                                                      PSECURITY_ATTRIBUTES sa,
                                                      PUNICODE_STRING name,
                                                      POBJECT_ATTRIBUTES *out )
{
    TRACE( "(%p, %p, %p, %p)\n", attr, sa, name, out );

    if (!attr)
    {
        if (out) *out = NULL;
        return NULL;
    }

    if (!sa && !name)
    {
        if (out) *out = NULL;
        return NULL;
    }

    attr->Length = sizeof(*attr);
    attr->RootDirectory = NULL;
    attr->ObjectName = name;
    attr->Attributes = (sa && sa->bInheritHandle) ? OBJ_INHERIT : 0;
    attr->SecurityDescriptor = sa ? sa->lpSecurityDescriptor : NULL;
    attr->SecurityQualityOfService = NULL;
    if (out) *out = attr;
    return attr;
}

/***********************************************************************
 *           BaseCheckAppcompatCacheEx   (kernelbase.@)
 */
BOOL WINAPI BaseCheckAppcompatCacheEx( LPCWSTR path, HANDLE file, LPCWSTR env, USHORT exe_type,
                                       DWORD *reason, DWORD *flags, DWORD *data_size,
                                       void **data, void *extra )
{
    TRACE( "(%s, %p, %p, %u, %p, %p, %p, %p, %p)\n",
           debugstr_w(path), file, env, exe_type, reason, flags, data_size, data, extra );
    if (reason) *reason = 0;
    if (flags) *flags = 0;
    if (data_size) *data_size = 0;
    if (data) *data = NULL;
    return FALSE;
}

/***********************************************************************
 *           BaseIsAppcompatInfrastructureDisabled   (kernelbase.@)
 */
BOOL WINAPI BaseIsAppcompatInfrastructureDisabled( void )
{
    return TRUE;
}

/***********************************************************************
 *           QuirkIsEnabled2   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabled2( void *a, void *b, void *c )
{
    return FALSE;
}

/***********************************************************************
 *           QuirkGetData   (kernelbase.@)
 */
BOOL WINAPI QuirkGetData( void *a, void *b )
{
    return FALSE;
}

/***********************************************************************
 *           QuirkGetData2   (kernelbase.@)
 */
BOOL WINAPI QuirkGetData2( void *a, void *b )
{
    return FALSE;
}

/***********************************************************************
 *           QuirkIsEnabledForProcess   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabledForProcess( HANDLE process, void *quirk, BOOL *enabled )
{
    if (enabled) *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           QuirkIsEnabledForPackage   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabledForPackage( LPCWSTR pkg, DWORD a, void *b, BOOL *enabled )
{
    if (enabled) *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           QuirkIsEnabledForPackage2   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabledForPackage2( LPCWSTR pkg, DWORD a, DWORD b, void *c, void *d, BOOL *enabled )
{
    if (enabled) *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           QuirkIsEnabledForPackage3   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabledForPackage3( LPCWSTR pkg, DWORD a, void *b, void *c, BOOL *enabled )
{
    if (enabled) *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           QuirkIsEnabledForPackage4   (kernelbase.@)
 */
BOOL WINAPI QuirkIsEnabledForPackage4( LPCWSTR pkg, DWORD a, void *b, void *c, BOOL *enabled )
{
    if (enabled) *enabled = FALSE;
    return TRUE;
}

/***********************************************************************
 *           PCW (Performance Counters for Windows) APIs
 */
NTSTATUS WINAPI PcwAddQueryItem( HANDLE query, const WCHAR *path, void *user_data, void *p4,
                                 void *p5, void *p6, void *p7, void *p8, void *p9 )
{
    TRACE( "(%p, %s, %p, %p, %p, %p, %p, %p, %p)\n", query, debugstr_w(path), user_data, p4, p5, p6, p7, p8, p9 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwClearCounterSetSecurity( const UNICODE_STRING *name )
{
    TRACE( "(%p)\n", name );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwCollectData( HANDLE query, void *buf, ULONG size, ULONG *ret_size )
{
    TRACE( "(%p, %p, %lu, %p)\n", query, buf, size, ret_size );
    if (ret_size) *ret_size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwCompleteNotification( HANDLE notifier, void *p2, void *p3, void *p4, void *p5 )
{
    TRACE( "(%p, %p, %p, %p, %p)\n", notifier, p2, p3, p4, p5 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwCreateNotifier( HANDLE *notifier, const UNICODE_STRING *name )
{
    TRACE( "(%p, %p)\n", notifier, name );
    if (notifier) *notifier = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwCreateQuery( HANDLE *query, void *reserved )
{
    TRACE( "(%p, %p)\n", query, reserved );
    if (query) *query = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwDisconnectCounterSet( HANDLE notifier, void *p2 )
{
    TRACE( "(%p, %p)\n", notifier, p2 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwEnumerateInstances( const UNICODE_STRING *machine, const UNICODE_STRING *counterset,
                                       const UNICODE_STRING *instance, void *buf, ULONG size, ULONG *ret_size )
{
    TRACE( "(%p, %p, %p, %p, %lu, %p)\n", machine, counterset, instance, buf, size, ret_size );
    if (ret_size) *ret_size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwIsNotifierAlive( const UNICODE_STRING *machine, const UNICODE_STRING *name, BOOLEAN *alive )
{
    TRACE( "(%p, %p, %p)\n", machine, name, alive );
    if (alive) *alive = FALSE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwQueryCounterSetSecurity( const UNICODE_STRING *name, SECURITY_INFORMATION info,
                                            PSECURITY_DESCRIPTOR sd, ULONG size, ULONG *needed )
{
    TRACE( "(%p, %#lx, %p, %lu, %p)\n", name, info, sd, size, needed );
    if (needed) *needed = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwReadNotificationData( HANDLE notifier, void *buf, ULONG size, ULONG *ret_size )
{
    TRACE( "(%p, %p, %lu, %p)\n", notifier, buf, size, ret_size );
    if (ret_size) *ret_size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwRegisterCounterSet( HANDLE notifier, void *reg_info, ULONG size )
{
    TRACE( "(%p, %p, %lu)\n", notifier, reg_info, size );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwRemoveQueryItem( HANDLE query, ULONG item_id )
{
    TRACE( "(%p, %lu)\n", query, item_id );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwSendNotification( HANDLE notifier, void *p2, void *p3, void *p4,
                                     void *p5, void *p6, void *p7, void *p8 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p, %p)\n", notifier, p2, p3, p4, p5, p6, p7, p8 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwSendStatelessNotification( void *p1, void *p2, void *p3, void *p4,
                                              void *p5, void *p6, void *p7, void *p8 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6, p7, p8 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwSetCounterSetSecurity( const UNICODE_STRING *name, SECURITY_INFORMATION info,
                                          PSECURITY_DESCRIPTOR sd )
{
    TRACE( "(%p, %#lx, %p)\n", name, info, sd );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PcwSetQueryItemUserData( HANDLE query, ULONG item_id, void *user_data )
{
    TRACE( "(%p, %lu, %p)\n", query, item_id, user_data );
    return STATUS_NOT_IMPLEMENTED;
}

/***********************************************************************
 *           AppCompat & Internal String Routine Accessors
 */
void WINAPI BaseFreeAppCompatDataForProcess( void *data )
{
    TRACE( "(%p)\n", data );
    if (data) RtlFreeHeap( GetProcessHeap(), 0, data );
}

BOOL WINAPI BaseReadAppCompatDataForProcess( HANDLE process, void **data, SIZE_T *size )
{
    TRACE( "(%p, %p, %p)\n", process, data, size );
    if (data) *data = NULL;
    if (size) *size = 0;
    SetLastError( ERROR_NOT_FOUND );
    return FALSE;
}

NTSTATUS WINAPI BasepAdjustObjectAttributesForPrivateNamespace( OBJECT_ATTRIBUTES *attr )
{
    TRACE( "(%p)\n", attr );
    return STATUS_SUCCESS;
}

void * WINAPI GetAdjustObjectAttributesForPrivateNamespaceRoutine( void )
{
    return BasepAdjustObjectAttributesForPrivateNamespace;
}

void * WINAPI GetEightBitStringToUnicodeSizeRoutine( void )
{
    return AreFileApisANSI() ? (void *)RtlAnsiStringToUnicodeSize : (void *)RtlOemStringToUnicodeSize;
}

void * WINAPI GetEightBitStringToUnicodeStringRoutine( void )
{
    return AreFileApisANSI() ? (void *)RtlAnsiStringToUnicodeString : (void *)RtlOemStringToUnicodeString;
}

void * WINAPI GetUnicodeStringToEightBitSizeRoutine( void )
{
    return AreFileApisANSI() ? (void *)RtlUnicodeStringToAnsiSize : (void *)RtlUnicodeStringToOemSize;
}

void * WINAPI GetUnicodeStringToEightBitStringRoutine( void )
{
    return AreFileApisANSI() ? (void *)RtlUnicodeStringToAnsiString : (void *)RtlUnicodeStringToOemString;
}

/***********************************************************************
 *           KernelBase MinCRT Exports
 */
#ifdef _WIN64
int kernelbase___argc = 0;
WCHAR **kernelbase___wargv = NULL;
#else
void *Wow64Transition = NULL;
#endif

typedef void (__cdecl *kb_pvfv_t)(void);
typedef int (__cdecl *kb_pifv_t)(void);
typedef int (__cdecl *kb_onexit_t)(void);

static kb_onexit_t *kb_onexit_table = NULL;
static size_t kb_onexit_count = 0;
static size_t kb_onexit_cap = 0;
static RTL_CRITICAL_SECTION kb_onexit_cs;
static RTL_CRITICAL_SECTION_DEBUG kb_onexit_cs_debug =
{
    0, 0, &kb_onexit_cs,
    { &kb_onexit_cs_debug.ProcessLocksList, &kb_onexit_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": kb_onexit_cs") }
};
static RTL_CRITICAL_SECTION kb_onexit_cs = { &kb_onexit_cs_debug, -1, 0, 0, 0, 0 };

void __cdecl kernelbase__initterm( kb_pvfv_t *start, kb_pvfv_t *end )
{
    while (start < end)
    {
        if (*start) (*start)();
        start++;
    }
}

int __cdecl kernelbase__initterm_e( kb_pifv_t *start, kb_pifv_t *end )
{
    int ret = 0;
    while (start < end && !ret)
    {
        if (*start) ret = (*start)();
        start++;
    }
    return ret;
}

kb_onexit_t __cdecl kernelbase___dllonexit3( kb_onexit_t func, kb_onexit_t **start, kb_onexit_t **end )
{
    size_t count;
    kb_onexit_t *new_tbl;

    if (!func || !start || !end) return NULL;
    if (!*start)
    {
        *start = RtlAllocateHeap( GetProcessHeap(), 0, 32 * sizeof(kb_onexit_t) );
        if (!*start) return NULL;
        *end = *start;
    }
    count = (size_t)(*end - *start);
    new_tbl = RtlReAllocateHeap( GetProcessHeap(), 0, *start, (count + 2) * sizeof(kb_onexit_t) );
    if (!new_tbl) return NULL;
    *start = new_tbl;
    new_tbl[count] = func;
    *end = new_tbl + count + 1;
    return func;
}

kb_onexit_t __cdecl kernelbase__onexit( kb_onexit_t func )
{
    kb_onexit_t *new_tbl;
    if (!func) return NULL;
    RtlEnterCriticalSection( &kb_onexit_cs );
    if (kb_onexit_count >= kb_onexit_cap)
    {
        size_t new_cap = kb_onexit_cap ? kb_onexit_cap * 2 : 32;
        new_tbl = kb_onexit_table
            ? RtlReAllocateHeap( GetProcessHeap(), 0, kb_onexit_table, new_cap * sizeof(kb_onexit_t) )
            : RtlAllocateHeap( GetProcessHeap(), 0, new_cap * sizeof(kb_onexit_t) );
        if (!new_tbl)
        {
            RtlLeaveCriticalSection( &kb_onexit_cs );
            return NULL;
        }
        kb_onexit_table = new_tbl;
        kb_onexit_cap = new_cap;
    }
    kb_onexit_table[kb_onexit_count++] = func;
    RtlLeaveCriticalSection( &kb_onexit_cs );
    return func;
}

int __cdecl kernelbase_atexit( void (__cdecl *func)(void) )
{
    return kernelbase__onexit( (kb_onexit_t)func ) ? 0 : -1;
}

void __cdecl kernelbase__cexit( void )
{
    RtlEnterCriticalSection( &kb_onexit_cs );
    while (kb_onexit_count > 0)
    {
        kb_onexit_t fn = kb_onexit_table[--kb_onexit_count];
        RtlLeaveCriticalSection( &kb_onexit_cs );
        if (fn) fn();
        RtlEnterCriticalSection( &kb_onexit_cs );
    }
    RtlLeaveCriticalSection( &kb_onexit_cs );
}

void __cdecl kernelbase__c_exit( void )
{
    RtlEnterCriticalSection( &kb_onexit_cs );
    kb_onexit_count = 0;
    RtlLeaveCriticalSection( &kb_onexit_cs );
}

void __cdecl kernelbase__exit( int code )
{
    TerminateProcess( GetCurrentProcess(), (UINT)code );
}

void __cdecl kernelbase_exit( int code )
{
    kernelbase__cexit();
    RtlExitUserProcess( (UINT)code );
}

void __cdecl kernelbase__amsg_exit( int rterrnum )
{
    WARN( "rterrnum %d\n", rterrnum );
    RtlExitUserProcess( 255 );
}

int __cdecl kernelbase__purecall( void )
{
    RaiseException( STATUS_NOT_IMPLEMENTED, EXCEPTION_NONCONTINUABLE, 0, NULL );
    return 0;
}

void __cdecl kernelbase__invalid_parameter( const WCHAR *expr, const WCHAR *func,
                                            const WCHAR *file, unsigned int line, uintptr_t reserved )
{
    WARN( "(%s, %s, %s, %u)\n", debugstr_w(expr), debugstr_w(func), debugstr_w(file), line );
    RaiseException( STATUS_INVALID_CRUNTIME_PARAMETER, EXCEPTION_NONCONTINUABLE, 0, NULL );
}

int __cdecl kernelbase___wgetmainargs( int *argc, WCHAR ***argv, WCHAR ***envp, int do_wildcard, void *startup_info )
{
    static WCHAR *empty_argv[1] = { NULL };
    static WCHAR *empty_envp[1] = { NULL };
    if (argc) *argc = 0;
    if (argv) *argv = empty_argv;
    if (envp) *envp = empty_envp;
    return 0;
}

__int64 __cdecl kernelbase__time64( __int64 *timer )
{
    LARGE_INTEGER sys_time;
    __int64 unix_secs;

    NtQuerySystemTime( &sys_time );
    unix_secs = (sys_time.QuadPart - 116444736000000000LL) / 10000000LL;
    if (timer) *timer = unix_secs;
    return unix_secs;
}

INT_PTR __cdecl kernelbase_time( INT_PTR *timer )
{
    __int64 secs = kernelbase__time64( NULL );
    if (timer) *timer = (INT_PTR)secs;
    return (INT_PTR)secs;
}

int __cdecl kernelbase_hgets( WCHAR *buf, int max_chars, HANDLE handle )
{
    DWORD read_count = 0;
    int pos = 0;

    if (!buf || max_chars <= 0) return 0;
    while (pos < max_chars - 1)
    {
        WCHAR ch = 0;
        if (!ReadFile( handle, &ch, sizeof(WCHAR), &read_count, NULL ) || read_count < sizeof(WCHAR))
            break;
        buf[pos++] = ch;
        if (ch == '\n') break;
    }
    buf[pos] = 0;
    return pos;
}

static int kb_vwprintf_handle( HANDLE h, const WCHAR *fmt, va_list ap )
{
    WCHAR stack_buf[1024];
    int len;
    DWORD written;

    if (!fmt) return -1;
    len = _vsnwprintf( stack_buf, ARRAY_SIZE(stack_buf) - 1, fmt, ap );
    if (len < 0) len = ARRAY_SIZE(stack_buf) - 1;
    stack_buf[len] = 0;
    if (h && h != INVALID_HANDLE_VALUE && len > 0)
    {
        if (!WriteConsoleW( h, stack_buf, len, &written, NULL ))
        {
            char mb[2048];
            int mblen = WideCharToMultiByte( CP_UTF8, 0, stack_buf, len, mb, sizeof(mb), NULL, NULL );
            if (mblen > 0) WriteFile( h, mb, mblen, &written, NULL );
        }
    }
    return len;
}

int __cdecl kernelbase_hwprintf( HANDLE handle, const WCHAR *fmt, ... )
{
    va_list ap;
    int ret;
    va_start( ap, fmt );
    ret = kb_vwprintf_handle( handle, fmt, ap );
    va_end( ap );
    return ret;
}

int __cdecl kernelbase_wprintf( const WCHAR *fmt, ... )
{
    va_list ap;
    int ret;
    va_start( ap, fmt );
    ret = kb_vwprintf_handle( GetStdHandle( STD_OUTPUT_HANDLE ), fmt, ap );
    va_end( ap );
    return ret;
}
