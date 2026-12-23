/*
 * Unit tests for rmclient.dll (Windows.System.MemoryManager)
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

#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System
#include "windows.system.h"

#include "wine/test.h"

static const IID iid_reference_tracker =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

struct test_limit_handler
{
    IEventHandler_AppMemoryUsageLimitChangingEventArgs IEventHandler_iface;
    LONG ref;
    LONG call_count;
    UINT64 last_old_limit;
    UINT64 last_new_limit;
};

static inline struct test_limit_handler *impl_from_limit_handler(
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct test_limit_handler, IEventHandler_iface);
}

static HRESULT WINAPI test_limit_handler_QI(
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IEventHandler_AppMemoryUsageLimitChangingEventArgs))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_limit_handler_AddRef(
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *iface)
{
    return InterlockedIncrement(&impl_from_limit_handler(iface)->ref);
}

static ULONG WINAPI test_limit_handler_Release(
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *iface)
{
    return InterlockedDecrement(&impl_from_limit_handler(iface)->ref);
}

static HRESULT WINAPI test_limit_handler_Invoke(
        IEventHandler_AppMemoryUsageLimitChangingEventArgs *iface,
        IInspectable *sender, IAppMemoryUsageLimitChangingEventArgs *args)
{
    struct test_limit_handler *impl = impl_from_limit_handler(iface);
    HRESULT hr;

    InterlockedIncrement(&impl->call_count);
    if (args)
    {
        hr = IAppMemoryUsageLimitChangingEventArgs_get_OldLimit(args, &impl->last_old_limit);
        ok(hr == S_OK, "get_OldLimit hr %#lx\n", hr);
        hr = IAppMemoryUsageLimitChangingEventArgs_get_NewLimit(args, &impl->last_new_limit);
        ok(hr == S_OK, "get_NewLimit hr %#lx\n", hr);
    }
    return S_OK;
}

static const IEventHandler_AppMemoryUsageLimitChangingEventArgsVtbl test_limit_handler_vtbl =
{
    test_limit_handler_QI,
    test_limit_handler_AddRef,
    test_limit_handler_Release,
    test_limit_handler_Invoke,
};

struct test_insp_handler
{
    IEventHandler_IInspectable IEventHandler_iface;
    LONG ref;
};

static inline struct test_insp_handler *impl_from_insp_handler(IEventHandler_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct test_insp_handler, IEventHandler_iface);
}

static HRESULT WINAPI test_insp_handler_QI(IEventHandler_IInspectable *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IEventHandler_IInspectable))
    {
        *out = iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_insp_handler_AddRef(IEventHandler_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_insp_handler(iface)->ref);
}

static ULONG WINAPI test_insp_handler_Release(IEventHandler_IInspectable *iface)
{
    return InterlockedDecrement(&impl_from_insp_handler(iface)->ref);
}

static HRESULT WINAPI test_insp_handler_Invoke(IEventHandler_IInspectable *iface,
        IInspectable *sender, IInspectable *args)
{
    return S_OK;
}

static const IEventHandler_IInspectableVtbl test_insp_handler_vtbl =
{
    test_insp_handler_QI,
    test_insp_handler_AddRef,
    test_insp_handler_Release,
    test_insp_handler_Invoke,
};

static void test_memory_manager(void)
{
    static const WCHAR class_name[] = L"Windows.System.MemoryManager";
    IActivationFactory *factory = NULL;
    IMemoryManagerStatics *statics = NULL;
    IMemoryManagerStatics2 *statics2 = NULL;
    IMemoryManagerStatics3 *statics3 = NULL;
    IMemoryManagerStatics4 *statics4 = NULL;
    IAppMemoryReport *app_report = NULL;
    IAppMemoryReport2 *app_report2 = NULL;
    IProcessMemoryReport *proc_report = NULL;
    IUnknown *unk = NULL;
    HSTRING str = NULL;
    UINT64 usage = 0, limit = 0, expected_limit = 0, new_limit = 0;
    UINT64 priv_commit = 0, peak_commit = 0, total_commit = 0, commit_limit = 0, exp_commit_limit = 0;
    UINT64 priv_ws = 0, total_ws = 0;
    AppMemoryUsageLevel level = (AppMemoryUsageLevel)-1;
    EventRegistrationToken tok_inc = {0}, tok_dec = {0}, tok_lim = {0};
    boolean set_ok = FALSE;
    struct test_limit_handler limit_handler;
    struct test_insp_handler insp_handler;
    HRESULT hr;

    hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &str);
    ok(hr == S_OK, "WindowsCreateString hr %#lx\n", hr);

    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory hr %#lx\n", hr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("Windows.System.MemoryManager not registered, skipping.\n");
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "IReferenceTracker QI got hr %#lx, unk %p\n", hr, unk);

    hr = IActivationFactory_QueryInterface(factory, &IID_IMemoryManagerStatics, (void **)&statics);
    ok(hr == S_OK && statics != NULL, "QI IMemoryManagerStatics hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IMemoryManagerStatics2, (void **)&statics2);
    ok(hr == S_OK && statics2 != NULL, "QI IMemoryManagerStatics2 hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IMemoryManagerStatics3, (void **)&statics3);
    ok(hr == S_OK && statics3 != NULL, "QI IMemoryManagerStatics3 hr %#lx\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IMemoryManagerStatics4, (void **)&statics4);
    ok(hr == S_OK && statics4 != NULL, "QI IMemoryManagerStatics4 hr %#lx\n", hr);

    hr = IMemoryManagerStatics_get_AppMemoryUsage(statics, NULL);
    ok(hr == E_INVALIDARG, "get_AppMemoryUsage(NULL) hr %#lx\n", hr);
    hr = IMemoryManagerStatics_get_AppMemoryUsage(statics, &usage);
    ok(hr == S_OK, "get_AppMemoryUsage hr %#lx\n", hr);

    hr = IMemoryManagerStatics_get_AppMemoryUsageLimit(statics, &limit);
    ok(hr == S_OK && limit > 0, "get_AppMemoryUsageLimit hr %#lx, limit %I64u\n", hr, limit);

    hr = IMemoryManagerStatics4_get_ExpectedAppMemoryUsageLimit(statics4, &expected_limit);
    ok(hr == S_OK && expected_limit == limit,
       "get_ExpectedAppMemoryUsageLimit hr %#lx, expected %I64u vs %I64u\n", hr, expected_limit, limit);

    hr = IMemoryManagerStatics_get_AppMemoryUsageLevel(statics, &level);
    ok(hr == S_OK, "get_AppMemoryUsageLevel hr %#lx\n", hr);
    ok(level == AppMemoryUsageLevel_Low || level == AppMemoryUsageLevel_Medium ||
       level == AppMemoryUsageLevel_High || level == AppMemoryUsageLevel_OverLimit,
       "unexpected usage level %d\n", level);

    hr = IMemoryManagerStatics2_GetAppMemoryReport(statics2, &app_report);
    ok(hr == S_OK && app_report != NULL, "GetAppMemoryReport hr %#lx\n", hr);
    hr = IAppMemoryReport_QueryInterface(app_report, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "AppMemoryReport IReferenceTracker hr %#lx\n", hr);
    hr = IAppMemoryReport_get_PrivateCommitUsage(app_report, &priv_commit);
    ok(hr == S_OK, "get_PrivateCommitUsage hr %#lx\n", hr);
    hr = IAppMemoryReport_get_PeakPrivateCommitUsage(app_report, &peak_commit);
    ok(hr == S_OK && peak_commit >= priv_commit, "get_PeakPrivateCommitUsage hr %#lx\n", hr);
    hr = IAppMemoryReport_get_TotalCommitUsage(app_report, &total_commit);
    ok(hr == S_OK, "get_TotalCommitUsage hr %#lx\n", hr);
    hr = IAppMemoryReport_get_TotalCommitLimit(app_report, &commit_limit);
    ok(hr == S_OK && commit_limit == limit, "get_TotalCommitLimit hr %#lx\n", hr);

    hr = IAppMemoryReport_QueryInterface(app_report, &IID_IAppMemoryReport2, (void **)&app_report2);
    ok(hr == S_OK && app_report2 != NULL, "QI IAppMemoryReport2 hr %#lx\n", hr);
    hr = IAppMemoryReport2_get_ExpectedTotalCommitLimit(app_report2, &exp_commit_limit);
    ok(hr == S_OK && exp_commit_limit == limit, "get_ExpectedTotalCommitLimit hr %#lx\n", hr);
    IAppMemoryReport2_Release(app_report2);
    IAppMemoryReport_Release(app_report);

    hr = IMemoryManagerStatics2_GetProcessMemoryReport(statics2, &proc_report);
    ok(hr == S_OK && proc_report != NULL, "GetProcessMemoryReport hr %#lx\n", hr);
    hr = IProcessMemoryReport_QueryInterface(proc_report, &iid_reference_tracker, (void **)&unk);
    ok(hr == E_NOINTERFACE && unk == NULL, "ProcessMemoryReport IReferenceTracker hr %#lx\n", hr);
    hr = IProcessMemoryReport_get_PrivateWorkingSetUsage(proc_report, &priv_ws);
    ok(hr == S_OK, "get_PrivateWorkingSetUsage hr %#lx\n", hr);
    hr = IProcessMemoryReport_get_TotalWorkingSetUsage(proc_report, &total_ws);
    ok(hr == S_OK && total_ws >= priv_ws, "get_TotalWorkingSetUsage hr %#lx\n", hr);
    IProcessMemoryReport_Release(proc_report);

    memset(&insp_handler, 0, sizeof(insp_handler));
    insp_handler.IEventHandler_iface.lpVtbl = &test_insp_handler_vtbl;
    insp_handler.ref = 1;

    hr = IMemoryManagerStatics_add_AppMemoryUsageIncreased(statics, &insp_handler.IEventHandler_iface, &tok_inc);
    ok(hr == S_OK && tok_inc.value != 0, "add_AppMemoryUsageIncreased hr %#lx\n", hr);
    hr = IMemoryManagerStatics_add_AppMemoryUsageDecreased(statics, &insp_handler.IEventHandler_iface, &tok_dec);
    ok(hr == S_OK && tok_dec.value != 0 && tok_dec.value != tok_inc.value,
       "add_AppMemoryUsageDecreased hr %#lx\n", hr);
    hr = IMemoryManagerStatics_remove_AppMemoryUsageIncreased(statics, tok_inc);
    ok(hr == S_OK, "remove_AppMemoryUsageIncreased hr %#lx\n", hr);
    hr = IMemoryManagerStatics_remove_AppMemoryUsageDecreased(statics, tok_dec);
    ok(hr == S_OK, "remove_AppMemoryUsageDecreased hr %#lx\n", hr);

    memset(&limit_handler, 0, sizeof(limit_handler));
    limit_handler.IEventHandler_iface.lpVtbl = &test_limit_handler_vtbl;
    limit_handler.ref = 1;

    hr = IMemoryManagerStatics_add_AppMemoryUsageLimitChanging(statics, &limit_handler.IEventHandler_iface, &tok_lim);
    ok(hr == S_OK && tok_lim.value != 0, "add_AppMemoryUsageLimitChanging hr %#lx\n", hr);

    new_limit = limit / 2;
    hr = IMemoryManagerStatics3_TrySetAppMemoryUsageLimit(statics3, new_limit, &set_ok);
    ok(hr == S_OK && set_ok == TRUE, "TrySetAppMemoryUsageLimit hr %#lx, set_ok %d\n", hr, set_ok);
    ok(limit_handler.call_count == 1, "expected 1 limit changing callback, got %ld\n", limit_handler.call_count);
    ok(limit_handler.last_old_limit == limit, "old_limit mismatch\n");
    ok(limit_handler.last_new_limit == new_limit, "new_limit mismatch\n");

    hr = IMemoryManagerStatics_get_AppMemoryUsageLimit(statics, &expected_limit);
    ok(hr == S_OK && expected_limit == new_limit, "updated limit mismatch\n");

    /* Restore original limit */
    hr = IMemoryManagerStatics_remove_AppMemoryUsageLimitChanging(statics, tok_lim);
    ok(hr == S_OK, "remove_AppMemoryUsageLimitChanging hr %#lx\n", hr);
    hr = IMemoryManagerStatics3_TrySetAppMemoryUsageLimit(statics3, limit, &set_ok);
    ok(hr == S_OK && set_ok == TRUE, "restore TrySetAppMemoryUsageLimit hr %#lx\n", hr);
    ok(limit_handler.call_count == 1, "callback should not fire after removal, got %ld\n", limit_handler.call_count);

    IMemoryManagerStatics4_Release(statics4);
    IMemoryManagerStatics3_Release(statics3);
    IMemoryManagerStatics2_Release(statics2);
    IMemoryManagerStatics_Release(statics);
    IActivationFactory_Release(factory);
}

START_TEST(rmclient)
{
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize hr %#lx\n", hr);

    test_memory_manager();

    RoUninitialize();
}
