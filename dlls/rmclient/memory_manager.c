/*
 * WinRT Windows.System.MemoryManager Implementation (rmclient.dll)
 *
 * Copyright (C) 2026 Wine contributors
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
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "psapi.h"
#include "objbase.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System
#include "windows.system.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rmclient);

static SRWLOCK mm_lock = SRWLOCK_INIT;
static BOOL mm_limit_initialized = FALSE;
static UINT64 mm_usage_limit = 0;
static INT64 mm_next_token = 0;

struct inspectable_handler_entry
{
    struct list entry;
    INT64 token;
    IEventHandler_IInspectable *handler;
};

struct limit_handler_entry
{
    struct list entry;
    INT64 token;
    IEventHandler_AppMemoryUsageLimitChangingEventArgs *handler;
};

static struct list mm_increased_handlers = LIST_INIT(mm_increased_handlers);
static struct list mm_decreased_handlers = LIST_INIT(mm_decreased_handlers);
static struct list mm_limit_changing_handlers = LIST_INIT(mm_limit_changing_handlers);

static BOOL is_reference_tracker(REFIID iid)
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    return IsEqualGUID(iid, &iid_ref_tracker);
}

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

static UINT64 get_total_phys_memory(void)
{
    MEMORYSTATUSEX ms;

    memset(&ms, 0, sizeof(ms));
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms) && ms.ullTotalPhys > 0)
        return ms.ullTotalPhys;

    return (UINT64)4 * 1024 * 1024 * 1024;
}

static UINT64 get_current_usage_limit(void)
{
    UINT64 limit;

    AcquireSRWLockExclusive(&mm_lock);
    if (!mm_limit_initialized)
    {
        mm_usage_limit = get_total_phys_memory();
        mm_limit_initialized = TRUE;
    }
    limit = mm_usage_limit;
    ReleaseSRWLockExclusive(&mm_lock);
    return limit;
}

struct rm_process_memory_counters_ex
{
    PROCESS_MEMORY_COUNTERS base;
    SIZE_T PrivateUsage;
};

static void query_process_memory(struct rm_process_memory_counters_ex *pmc)
{
    memset(pmc, 0, sizeof(*pmc));
    pmc->base.cb = sizeof(*pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc->base, sizeof(*pmc)))
    {
        if (pmc->base.cb < sizeof(*pmc))
            pmc->PrivateUsage = pmc->base.PagefileUsage;
    }
}

/* =====================================================================
 * Windows.System.AppMemoryUsageLimitChangingEventArgs
 * ===================================================================== */
struct limit_changing_args
{
    IAppMemoryUsageLimitChangingEventArgs IArgs_iface;
    IUnknown *ftm;
    LONG ref;
    UINT64 old_limit;
    UINT64 new_limit;
};

static inline struct limit_changing_args *impl_from_limit_args(IAppMemoryUsageLimitChangingEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct limit_changing_args, IArgs_iface);
}

static HRESULT WINAPI limit_args_QueryInterface(IAppMemoryUsageLimitChangingEventArgs *iface, REFIID iid, void **out)
{
    struct limit_changing_args *impl = impl_from_limit_args(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppMemoryUsageLimitChangingEventArgs))
    {
        *out = &impl->IArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI limit_args_AddRef(IAppMemoryUsageLimitChangingEventArgs *iface)
{
    return InterlockedIncrement(&impl_from_limit_args(iface)->ref);
}

static ULONG WINAPI limit_args_Release(IAppMemoryUsageLimitChangingEventArgs *iface)
{
    struct limit_changing_args *impl = impl_from_limit_args(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI limit_args_GetIids(IAppMemoryUsageLimitChangingEventArgs *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IAppMemoryUsageLimitChangingEventArgs };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI limit_args_GetRuntimeClassName(IAppMemoryUsageLimitChangingEventArgs *iface, HSTRING *name)
{
    static const WCHAR s[] = L"Windows.System.AppMemoryUsageLimitChangingEventArgs";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, name);
}

static HRESULT WINAPI limit_args_GetTrustLevel(IAppMemoryUsageLimitChangingEventArgs *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI limit_args_get_OldLimit(IAppMemoryUsageLimitChangingEventArgs *iface, UINT64 *value)
{
    struct limit_changing_args *impl = impl_from_limit_args(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->old_limit;
    return S_OK;
}

static HRESULT WINAPI limit_args_get_NewLimit(IAppMemoryUsageLimitChangingEventArgs *iface, UINT64 *value)
{
    struct limit_changing_args *impl = impl_from_limit_args(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->new_limit;
    return S_OK;
}

static const IAppMemoryUsageLimitChangingEventArgsVtbl limit_args_vtbl =
{
    limit_args_QueryInterface,
    limit_args_AddRef,
    limit_args_Release,
    limit_args_GetIids,
    limit_args_GetRuntimeClassName,
    limit_args_GetTrustLevel,
    limit_args_get_OldLimit,
    limit_args_get_NewLimit,
};

static HRESULT limit_changing_args_create(UINT64 old_limit, UINT64 new_limit,
                                          IAppMemoryUsageLimitChangingEventArgs **out)
{
    struct limit_changing_args *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IArgs_iface.lpVtbl = &limit_args_vtbl;
    impl->ref = 1;
    impl->old_limit = old_limit;
    impl->new_limit = new_limit;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IArgs_iface, &impl->ftm);
    *out = &impl->IArgs_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.AppMemoryReport
 * ===================================================================== */
struct app_memory_report
{
    IAppMemoryReport IAppMemoryReport_iface;
    IAppMemoryReport2 IAppMemoryReport2_iface;
    IUnknown *ftm;
    LONG ref;
    UINT64 private_commit;
    UINT64 peak_private_commit;
    UINT64 total_commit;
    UINT64 total_commit_limit;
    UINT64 expected_total_commit_limit;
};

static inline struct app_memory_report *impl_from_app_report(IAppMemoryReport *iface)
{
    return CONTAINING_RECORD(iface, struct app_memory_report, IAppMemoryReport_iface);
}

static inline struct app_memory_report *impl_from_app_report2(IAppMemoryReport2 *iface)
{
    return CONTAINING_RECORD(iface, struct app_memory_report, IAppMemoryReport2_iface);
}

static HRESULT WINAPI app_report_QueryInterface(IAppMemoryReport *iface, REFIID iid, void **out)
{
    struct app_memory_report *impl = impl_from_app_report(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppMemoryReport))
    {
        *out = &impl->IAppMemoryReport_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppMemoryReport2))
    {
        *out = &impl->IAppMemoryReport2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI app_report_AddRef(IAppMemoryReport *iface)
{
    return InterlockedIncrement(&impl_from_app_report(iface)->ref);
}

static ULONG WINAPI app_report_Release(IAppMemoryReport *iface)
{
    struct app_memory_report *impl = impl_from_app_report(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI app_report_GetIids(IAppMemoryReport *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IAppMemoryReport, IID_IAppMemoryReport2 };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI app_report_GetRuntimeClassName(IAppMemoryReport *iface, HSTRING *name)
{
    static const WCHAR s[] = L"Windows.System.AppMemoryReport";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, name);
}

static HRESULT WINAPI app_report_GetTrustLevel(IAppMemoryReport *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI app_report_get_PrivateCommitUsage(IAppMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_app_report(iface)->private_commit;
    return S_OK;
}

static HRESULT WINAPI app_report_get_PeakPrivateCommitUsage(IAppMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_app_report(iface)->peak_private_commit;
    return S_OK;
}

static HRESULT WINAPI app_report_get_TotalCommitUsage(IAppMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_app_report(iface)->total_commit;
    return S_OK;
}

static HRESULT WINAPI app_report_get_TotalCommitLimit(IAppMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_app_report(iface)->total_commit_limit;
    return S_OK;
}

static const IAppMemoryReportVtbl app_report_vtbl =
{
    app_report_QueryInterface,
    app_report_AddRef,
    app_report_Release,
    app_report_GetIids,
    app_report_GetRuntimeClassName,
    app_report_GetTrustLevel,
    app_report_get_PrivateCommitUsage,
    app_report_get_PeakPrivateCommitUsage,
    app_report_get_TotalCommitUsage,
    app_report_get_TotalCommitLimit,
};

static HRESULT WINAPI app_report2_QueryInterface(IAppMemoryReport2 *iface, REFIID iid, void **out)
{
    return app_report_QueryInterface(&impl_from_app_report2(iface)->IAppMemoryReport_iface, iid, out);
}

static ULONG WINAPI app_report2_AddRef(IAppMemoryReport2 *iface)
{
    return app_report_AddRef(&impl_from_app_report2(iface)->IAppMemoryReport_iface);
}

static ULONG WINAPI app_report2_Release(IAppMemoryReport2 *iface)
{
    return app_report_Release(&impl_from_app_report2(iface)->IAppMemoryReport_iface);
}

static HRESULT WINAPI app_report2_GetIids(IAppMemoryReport2 *iface, ULONG *count, IID **iids)
{
    return app_report_GetIids(&impl_from_app_report2(iface)->IAppMemoryReport_iface, count, iids);
}

static HRESULT WINAPI app_report2_GetRuntimeClassName(IAppMemoryReport2 *iface, HSTRING *name)
{
    return app_report_GetRuntimeClassName(&impl_from_app_report2(iface)->IAppMemoryReport_iface, name);
}

static HRESULT WINAPI app_report2_GetTrustLevel(IAppMemoryReport2 *iface, TrustLevel *level)
{
    return app_report_GetTrustLevel(&impl_from_app_report2(iface)->IAppMemoryReport_iface, level);
}

static HRESULT WINAPI app_report2_get_ExpectedTotalCommitLimit(IAppMemoryReport2 *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_app_report2(iface)->expected_total_commit_limit;
    return S_OK;
}

static const IAppMemoryReport2Vtbl app_report2_vtbl =
{
    app_report2_QueryInterface,
    app_report2_AddRef,
    app_report2_Release,
    app_report2_GetIids,
    app_report2_GetRuntimeClassName,
    app_report2_GetTrustLevel,
    app_report2_get_ExpectedTotalCommitLimit,
};

static HRESULT app_memory_report_create(IAppMemoryReport **out)
{
    struct app_memory_report *impl;
    struct rm_process_memory_counters_ex pmc;
    UINT64 limit;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    query_process_memory(&pmc);
    limit = get_current_usage_limit();

    impl->IAppMemoryReport_iface.lpVtbl = &app_report_vtbl;
    impl->IAppMemoryReport2_iface.lpVtbl = &app_report2_vtbl;
    impl->ref = 1;
    impl->private_commit = pmc.PrivateUsage;
    impl->peak_private_commit = pmc.base.PeakPagefileUsage >= pmc.PrivateUsage ? pmc.base.PeakPagefileUsage : pmc.PrivateUsage;
    impl->total_commit = pmc.base.PagefileUsage >= pmc.PrivateUsage ? pmc.base.PagefileUsage : pmc.PrivateUsage;
    impl->total_commit_limit = limit;
    impl->expected_total_commit_limit = limit;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppMemoryReport_iface, &impl->ftm);

    *out = &impl->IAppMemoryReport_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.ProcessMemoryReport
 * ===================================================================== */
struct process_memory_report
{
    IProcessMemoryReport IProcessMemoryReport_iface;
    IUnknown *ftm;
    LONG ref;
    UINT64 private_ws;
    UINT64 total_ws;
};

static inline struct process_memory_report *impl_from_proc_report(IProcessMemoryReport *iface)
{
    return CONTAINING_RECORD(iface, struct process_memory_report, IProcessMemoryReport_iface);
}

static HRESULT WINAPI proc_report_QueryInterface(IProcessMemoryReport *iface, REFIID iid, void **out)
{
    struct process_memory_report *impl = impl_from_proc_report(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProcessMemoryReport))
    {
        *out = &impl->IProcessMemoryReport_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI proc_report_AddRef(IProcessMemoryReport *iface)
{
    return InterlockedIncrement(&impl_from_proc_report(iface)->ref);
}

static ULONG WINAPI proc_report_Release(IProcessMemoryReport *iface)
{
    struct process_memory_report *impl = impl_from_proc_report(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI proc_report_GetIids(IProcessMemoryReport *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IProcessMemoryReport };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI proc_report_GetRuntimeClassName(IProcessMemoryReport *iface, HSTRING *name)
{
    static const WCHAR s[] = L"Windows.System.ProcessMemoryReport";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, name);
}

static HRESULT WINAPI proc_report_GetTrustLevel(IProcessMemoryReport *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI proc_report_get_PrivateWorkingSetUsage(IProcessMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_proc_report(iface)->private_ws;
    return S_OK;
}

static HRESULT WINAPI proc_report_get_TotalWorkingSetUsage(IProcessMemoryReport *iface, UINT64 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_proc_report(iface)->total_ws;
    return S_OK;
}

static const IProcessMemoryReportVtbl proc_report_vtbl =
{
    proc_report_QueryInterface,
    proc_report_AddRef,
    proc_report_Release,
    proc_report_GetIids,
    proc_report_GetRuntimeClassName,
    proc_report_GetTrustLevel,
    proc_report_get_PrivateWorkingSetUsage,
    proc_report_get_TotalWorkingSetUsage,
};

static HRESULT process_memory_report_create(IProcessMemoryReport **out)
{
    struct process_memory_report *impl;
    struct rm_process_memory_counters_ex pmc;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    query_process_memory(&pmc);

    impl->IProcessMemoryReport_iface.lpVtbl = &proc_report_vtbl;
    impl->ref = 1;
    impl->total_ws = pmc.base.WorkingSetSize;
    impl->private_ws = pmc.PrivateUsage <= pmc.base.WorkingSetSize ? pmc.PrivateUsage : pmc.base.WorkingSetSize;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IProcessMemoryReport_iface, &impl->ftm);

    *out = &impl->IProcessMemoryReport_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.MemoryManager Activation Factory & Statics 1..4
 * ===================================================================== */
struct memory_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IMemoryManagerStatics IMemoryManagerStatics_iface;
    IMemoryManagerStatics2 IMemoryManagerStatics2_iface;
    IMemoryManagerStatics3 IMemoryManagerStatics3_iface;
    IMemoryManagerStatics4 IMemoryManagerStatics4_iface;
    LONG ref;
};

static inline struct memory_manager_statics *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct memory_manager_statics, IActivationFactory_iface);
}

static inline struct memory_manager_statics *impl_from_IMemoryManagerStatics(IMemoryManagerStatics *iface)
{
    return CONTAINING_RECORD(iface, struct memory_manager_statics, IMemoryManagerStatics_iface);
}

static inline struct memory_manager_statics *impl_from_IMemoryManagerStatics2(IMemoryManagerStatics2 *iface)
{
    return CONTAINING_RECORD(iface, struct memory_manager_statics, IMemoryManagerStatics2_iface);
}

static inline struct memory_manager_statics *impl_from_IMemoryManagerStatics3(IMemoryManagerStatics3 *iface)
{
    return CONTAINING_RECORD(iface, struct memory_manager_statics, IMemoryManagerStatics3_iface);
}

static inline struct memory_manager_statics *impl_from_IMemoryManagerStatics4(IMemoryManagerStatics4 *iface)
{
    return CONTAINING_RECORD(iface, struct memory_manager_statics, IMemoryManagerStatics4_iface);
}

static HRESULT WINAPI mm_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct memory_manager_statics *impl = impl_from_IActivationFactory(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMemoryManagerStatics))
    {
        *out = &impl->IMemoryManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMemoryManagerStatics2))
    {
        *out = &impl->IMemoryManagerStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMemoryManagerStatics3))
    {
        *out = &impl->IMemoryManagerStatics3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMemoryManagerStatics4))
    {
        *out = &impl->IMemoryManagerStatics4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mm_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_IActivationFactory(iface)->ref);
}

static ULONG WINAPI mm_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_IActivationFactory(iface)->ref);
}

static HRESULT WINAPI mm_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IMemoryManagerStatics,
        IID_IMemoryManagerStatics2,
        IID_IMemoryManagerStatics3,
        IID_IMemoryManagerStatics4,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI mm_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    static const WCHAR s[] = L"Windows.System.MemoryManager";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, name);
}

static HRESULT WINAPI mm_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mm_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl mm_factory_vtbl =
{
    mm_factory_QueryInterface,
    mm_factory_AddRef,
    mm_factory_Release,
    mm_factory_GetIids,
    mm_factory_GetRuntimeClassName,
    mm_factory_GetTrustLevel,
    mm_factory_ActivateInstance,
};

/* IMemoryManagerStatics */
static HRESULT WINAPI mm_statics_QueryInterface(IMemoryManagerStatics *iface, REFIID iid, void **out)
{
    return mm_factory_QueryInterface(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI mm_statics_AddRef(IMemoryManagerStatics *iface)
{
    return mm_factory_AddRef(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface);
}

static ULONG WINAPI mm_statics_Release(IMemoryManagerStatics *iface)
{
    return mm_factory_Release(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI mm_statics_GetIids(IMemoryManagerStatics *iface, ULONG *count, IID **iids)
{
    return mm_factory_GetIids(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI mm_statics_GetRuntimeClassName(IMemoryManagerStatics *iface, HSTRING *name)
{
    return mm_factory_GetRuntimeClassName(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI mm_statics_GetTrustLevel(IMemoryManagerStatics *iface, TrustLevel *level)
{
    return mm_factory_GetTrustLevel(&impl_from_IMemoryManagerStatics(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI mm_statics_get_AppMemoryUsage(IMemoryManagerStatics *iface, UINT64 *value)
{
    struct rm_process_memory_counters_ex pmc;

    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    query_process_memory(&pmc);
    *value = pmc.PrivateUsage;
    return S_OK;
}

static HRESULT WINAPI mm_statics_get_AppMemoryUsageLimit(IMemoryManagerStatics *iface, UINT64 *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = get_current_usage_limit();
    return S_OK;
}

static HRESULT WINAPI mm_statics_get_AppMemoryUsageLevel(IMemoryManagerStatics *iface, AppMemoryUsageLevel *value)
{
    struct rm_process_memory_counters_ex pmc;
    UINT64 usage, limit;
    double ratio;

    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;

    query_process_memory(&pmc);
    usage = pmc.PrivateUsage;
    limit = get_current_usage_limit();

    if (limit == 0)
    {
        *value = usage > 0 ? AppMemoryUsageLevel_OverLimit : AppMemoryUsageLevel_Low;
        return S_OK;
    }

    if (usage > limit)
    {
        *value = AppMemoryUsageLevel_OverLimit;
        return S_OK;
    }

    ratio = (double)usage / (double)limit;
    if (ratio < 0.50)
        *value = AppMemoryUsageLevel_Low;
    else if (ratio < 0.80)
        *value = AppMemoryUsageLevel_Medium;
    else
        *value = AppMemoryUsageLevel_High;
    return S_OK;
}

static HRESULT add_inspectable_handler(struct list *head, IEventHandler_IInspectable *handler,
                                       EventRegistrationToken *token)
{
    struct inspectable_handler_entry *entry;

    if (!handler || !token) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    entry->handler = handler;
    IEventHandler_IInspectable_AddRef(handler);

    AcquireSRWLockExclusive(&mm_lock);
    entry->token = ++mm_next_token;
    list_add_tail(head, &entry->entry);
    ReleaseSRWLockExclusive(&mm_lock);

    token->value = entry->token;
    return S_OK;
}

static HRESULT remove_inspectable_handler(struct list *head, EventRegistrationToken token)
{
    struct inspectable_handler_entry *entry, *next;
    IEventHandler_IInspectable *to_release = NULL;

    AcquireSRWLockExclusive(&mm_lock);
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, head, struct inspectable_handler_entry, entry)
    {
        if (entry->token == token.value)
        {
            list_remove(&entry->entry);
            to_release = entry->handler;
            free(entry);
            break;
        }
    }
    ReleaseSRWLockExclusive(&mm_lock);

    if (to_release) IEventHandler_IInspectable_Release(to_release);
    return S_OK;
}

static HRESULT WINAPI mm_statics_add_AppMemoryUsageIncreased(IMemoryManagerStatics *iface,
        IEventHandler_IInspectable *handler, EventRegistrationToken *token)
{
    TRACE("(%p, %p, %p)\n", iface, handler, token);
    return add_inspectable_handler(&mm_increased_handlers, handler, token);
}

static HRESULT WINAPI mm_statics_remove_AppMemoryUsageIncreased(IMemoryManagerStatics *iface,
        EventRegistrationToken token)
{
    TRACE("(%p, %I64d)\n", iface, token.value);
    return remove_inspectable_handler(&mm_increased_handlers, token);
}

static HRESULT WINAPI mm_statics_add_AppMemoryUsageDecreased(IMemoryManagerStatics *iface,
        IEventHandler_IInspectable *handler, EventRegistrationToken *token)
{
    TRACE("(%p, %p, %p)\n", iface, handler, token);
    return add_inspectable_handler(&mm_decreased_handlers, handler, token);
}

static HRESULT WINAPI mm_statics_remove_AppMemoryUsageDecreased(IMemoryManagerStatics *iface,
        EventRegistrationToken token)
{
    TRACE("(%p, %I64d)\n", iface, token.value);
    return remove_inspectable_handler(&mm_decreased_handlers, token);
}

static HRESULT WINAPI mm_statics_add_AppMemoryUsageLimitChanging(IMemoryManagerStatics *iface,
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *handler, EventRegistrationToken *token)
{
    struct limit_handler_entry *entry;

    TRACE("(%p, %p, %p)\n", iface, handler, token);
    if (!handler || !token) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    entry->handler = handler;
    IEventHandler_AppMemoryUsageLimitChangingEventArgs_AddRef(handler);

    AcquireSRWLockExclusive(&mm_lock);
    entry->token = ++mm_next_token;
    list_add_tail(&mm_limit_changing_handlers, &entry->entry);
    ReleaseSRWLockExclusive(&mm_lock);

    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI mm_statics_remove_AppMemoryUsageLimitChanging(IMemoryManagerStatics *iface,
        EventRegistrationToken token)
{
    struct limit_handler_entry *entry, *next;
    IEventHandler_AppMemoryUsageLimitChangingEventArgs *to_release = NULL;

    TRACE("(%p, %I64d)\n", iface, token.value);
    AcquireSRWLockExclusive(&mm_lock);
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &mm_limit_changing_handlers, struct limit_handler_entry, entry)
    {
        if (entry->token == token.value)
        {
            list_remove(&entry->entry);
            to_release = entry->handler;
            free(entry);
            break;
        }
    }
    ReleaseSRWLockExclusive(&mm_lock);

    if (to_release) IEventHandler_AppMemoryUsageLimitChangingEventArgs_Release(to_release);
    return S_OK;
}

static const IMemoryManagerStaticsVtbl mm_statics_vtbl =
{
    mm_statics_QueryInterface,
    mm_statics_AddRef,
    mm_statics_Release,
    mm_statics_GetIids,
    mm_statics_GetRuntimeClassName,
    mm_statics_GetTrustLevel,
    mm_statics_get_AppMemoryUsage,
    mm_statics_get_AppMemoryUsageLimit,
    mm_statics_get_AppMemoryUsageLevel,
    mm_statics_add_AppMemoryUsageIncreased,
    mm_statics_remove_AppMemoryUsageIncreased,
    mm_statics_add_AppMemoryUsageDecreased,
    mm_statics_remove_AppMemoryUsageDecreased,
    mm_statics_add_AppMemoryUsageLimitChanging,
    mm_statics_remove_AppMemoryUsageLimitChanging,
};

/* IMemoryManagerStatics2 */
static HRESULT WINAPI mm_statics2_QueryInterface(IMemoryManagerStatics2 *iface, REFIID iid, void **out)
{
    return mm_factory_QueryInterface(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI mm_statics2_AddRef(IMemoryManagerStatics2 *iface)
{
    return mm_factory_AddRef(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface);
}

static ULONG WINAPI mm_statics2_Release(IMemoryManagerStatics2 *iface)
{
    return mm_factory_Release(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI mm_statics2_GetIids(IMemoryManagerStatics2 *iface, ULONG *count, IID **iids)
{
    return mm_factory_GetIids(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI mm_statics2_GetRuntimeClassName(IMemoryManagerStatics2 *iface, HSTRING *name)
{
    return mm_factory_GetRuntimeClassName(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI mm_statics2_GetTrustLevel(IMemoryManagerStatics2 *iface, TrustLevel *level)
{
    return mm_factory_GetTrustLevel(&impl_from_IMemoryManagerStatics2(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI mm_statics2_GetAppMemoryReport(IMemoryManagerStatics2 *iface, IAppMemoryReport **report)
{
    TRACE("(%p, %p)\n", iface, report);
    return app_memory_report_create(report);
}

static HRESULT WINAPI mm_statics2_GetProcessMemoryReport(IMemoryManagerStatics2 *iface, IProcessMemoryReport **report)
{
    TRACE("(%p, %p)\n", iface, report);
    return process_memory_report_create(report);
}

static const IMemoryManagerStatics2Vtbl mm_statics2_vtbl =
{
    mm_statics2_QueryInterface,
    mm_statics2_AddRef,
    mm_statics2_Release,
    mm_statics2_GetIids,
    mm_statics2_GetRuntimeClassName,
    mm_statics2_GetTrustLevel,
    mm_statics2_GetAppMemoryReport,
    mm_statics2_GetProcessMemoryReport,
};

/* IMemoryManagerStatics3 */
static HRESULT WINAPI mm_statics3_QueryInterface(IMemoryManagerStatics3 *iface, REFIID iid, void **out)
{
    return mm_factory_QueryInterface(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI mm_statics3_AddRef(IMemoryManagerStatics3 *iface)
{
    return mm_factory_AddRef(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface);
}

static ULONG WINAPI mm_statics3_Release(IMemoryManagerStatics3 *iface)
{
    return mm_factory_Release(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI mm_statics3_GetIids(IMemoryManagerStatics3 *iface, ULONG *count, IID **iids)
{
    return mm_factory_GetIids(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI mm_statics3_GetRuntimeClassName(IMemoryManagerStatics3 *iface, HSTRING *name)
{
    return mm_factory_GetRuntimeClassName(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI mm_statics3_GetTrustLevel(IMemoryManagerStatics3 *iface, TrustLevel *level)
{
    return mm_factory_GetTrustLevel(&impl_from_IMemoryManagerStatics3(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI mm_statics3_TrySetAppMemoryUsageLimit(IMemoryManagerStatics3 *iface, UINT64 value, boolean *result)
{
    UINT64 total_phys, clamped, old_limit;
    IEventHandler_AppMemoryUsageLimitChangingEventArgs **snapshot = NULL;
    struct limit_handler_entry *entry;
    size_t count = 0, i = 0;

    TRACE("(%p, %I64u, %p)\n", iface, value, result);
    if (!result) return E_INVALIDARG;

    total_phys = get_total_phys_memory();
    clamped = value > total_phys ? total_phys : value;

    AcquireSRWLockExclusive(&mm_lock);
    if (!mm_limit_initialized)
    {
        mm_usage_limit = total_phys;
        mm_limit_initialized = TRUE;
    }
    old_limit = mm_usage_limit;
    mm_usage_limit = clamped;

    if (old_limit != clamped)
    {
        LIST_FOR_EACH_ENTRY(entry, &mm_limit_changing_handlers, struct limit_handler_entry, entry)
            count++;

        if (count > 0)
        {
            snapshot = malloc(count * sizeof(*snapshot));
            if (snapshot)
            {
                LIST_FOR_EACH_ENTRY(entry, &mm_limit_changing_handlers, struct limit_handler_entry, entry)
                {
                    snapshot[i] = entry->handler;
                    IEventHandler_AppMemoryUsageLimitChangingEventArgs_AddRef(snapshot[i]);
                    i++;
                }
            }
            else
            {
                count = 0;
            }
        }
    }
    ReleaseSRWLockExclusive(&mm_lock);

    if (snapshot && count > 0)
    {
        IAppMemoryUsageLimitChangingEventArgs *args = NULL;

        if (SUCCEEDED(limit_changing_args_create(old_limit, clamped, &args)))
        {
            for (i = 0; i < count; i++)
                IEventHandler_AppMemoryUsageLimitChangingEventArgs_Invoke(snapshot[i], NULL, args);
            IAppMemoryUsageLimitChangingEventArgs_Release(args);
        }
        for (i = 0; i < count; i++)
            IEventHandler_AppMemoryUsageLimitChangingEventArgs_Release(snapshot[i]);
        free(snapshot);
    }

    *result = TRUE;
    return S_OK;
}

static const IMemoryManagerStatics3Vtbl mm_statics3_vtbl =
{
    mm_statics3_QueryInterface,
    mm_statics3_AddRef,
    mm_statics3_Release,
    mm_statics3_GetIids,
    mm_statics3_GetRuntimeClassName,
    mm_statics3_GetTrustLevel,
    mm_statics3_TrySetAppMemoryUsageLimit,
};

/* IMemoryManagerStatics4 */
static HRESULT WINAPI mm_statics4_QueryInterface(IMemoryManagerStatics4 *iface, REFIID iid, void **out)
{
    return mm_factory_QueryInterface(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI mm_statics4_AddRef(IMemoryManagerStatics4 *iface)
{
    return mm_factory_AddRef(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface);
}

static ULONG WINAPI mm_statics4_Release(IMemoryManagerStatics4 *iface)
{
    return mm_factory_Release(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI mm_statics4_GetIids(IMemoryManagerStatics4 *iface, ULONG *count, IID **iids)
{
    return mm_factory_GetIids(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI mm_statics4_GetRuntimeClassName(IMemoryManagerStatics4 *iface, HSTRING *name)
{
    return mm_factory_GetRuntimeClassName(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI mm_statics4_GetTrustLevel(IMemoryManagerStatics4 *iface, TrustLevel *level)
{
    return mm_factory_GetTrustLevel(&impl_from_IMemoryManagerStatics4(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI mm_statics4_get_ExpectedAppMemoryUsageLimit(IMemoryManagerStatics4 *iface, UINT64 *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = get_current_usage_limit();
    return S_OK;
}

static const IMemoryManagerStatics4Vtbl mm_statics4_vtbl =
{
    mm_statics4_QueryInterface,
    mm_statics4_AddRef,
    mm_statics4_Release,
    mm_statics4_GetIids,
    mm_statics4_GetRuntimeClassName,
    mm_statics4_GetTrustLevel,
    mm_statics4_get_ExpectedAppMemoryUsageLimit,
};

static struct memory_manager_statics memory_manager_factory =
{
    { &mm_factory_vtbl },
    { &mm_statics_vtbl },
    { &mm_statics2_vtbl },
    { &mm_statics3_vtbl },
    { &mm_statics4_vtbl },
    1,
};

/* Minimal non-activatable factory for auxiliary registered classes */
struct stub_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
    LONG ref;
};

static inline struct stub_factory *impl_from_stub_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct stub_factory, IActivationFactory_iface);
}

static HRESULT WINAPI stub_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct stub_factory *impl = impl_from_stub_factory(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI stub_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_stub_factory(iface)->ref);
}

static ULONG WINAPI stub_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_stub_factory(iface)->ref);
}

static HRESULT WINAPI stub_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI stub_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    struct stub_factory *impl = impl_from_stub_factory(iface);
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(impl->class_name, (UINT32)wcslen(impl->class_name), name);
}

static HRESULT WINAPI stub_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI stub_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl stub_factory_vtbl =
{
    stub_factory_QueryInterface,
    stub_factory_AddRef,
    stub_factory_Release,
    stub_factory_GetIids,
    stub_factory_GetRuntimeClassName,
    stub_factory_GetTrustLevel,
    stub_factory_ActivateInstance,
};

static struct stub_factory app_report_factory =
    { { &stub_factory_vtbl }, L"Windows.System.AppMemoryReport", 1 };
static struct stub_factory proc_report_factory =
    { { &stub_factory_vtbl }, L"Windows.System.ProcessMemoryReport", 1 };
static struct stub_factory limit_args_factory =
    { { &stub_factory_vtbl }, L"Windows.System.AppMemoryUsageLimitChangingEventArgs", 1 };

HRESULT memory_manager_get_activation_factory(PVOID activatable_class_id, void **factory)
{
    HSTRING classid = (HSTRING)activatable_class_id;
    const WCHAR *buffer;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);
    if (!buffer) return CLASS_E_CLASSNOTAVAILABLE;

    if (!wcscmp(buffer, RuntimeClass_Windows_System_MemoryManager))
    {
        *factory = &memory_manager_factory.IActivationFactory_iface;
        IActivationFactory_AddRef((IActivationFactory *)*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_AppMemoryReport))
    {
        *factory = &app_report_factory.IActivationFactory_iface;
        IActivationFactory_AddRef((IActivationFactory *)*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_ProcessMemoryReport))
    {
        *factory = &proc_report_factory.IActivationFactory_iface;
        IActivationFactory_AddRef((IActivationFactory *)*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_AppMemoryUsageLimitChangingEventArgs))
    {
        *factory = &limit_args_factory.IActivationFactory_iface;
        IActivationFactory_AddRef((IActivationFactory *)*factory);
        return S_OK;
    }

    FIXME("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}
