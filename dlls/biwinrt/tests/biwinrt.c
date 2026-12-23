/*
 * Unit tests for Windows.ApplicationModel.Background.* (biwinrt, execmodelclient,
 * SystemEventsBroker, TimeBroker)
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
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Background
#include "windows.foundation.h"
#include "windows.applicationmodel.activation.h"
#include "windows.applicationmodel.background.h"

#include "wine/test.h"

DEFINE_GUID(IID_Test_IReferenceTracker, 0x11d3b13a, 0x180e, 0x4789, 0xa8,0xbe, 0x77,0x12,0x88,0x28,0x93,0xe6);
DEFINE_GUID(CLSID_Test_EntryPoint, 0x12345678, 0x9abc, 0x4def, 0x80,0x11, 0x22,0x33,0x44,0x55,0x66,0x77);

static void check_no_reference_tracker(IUnknown *unk, const char *label)
{
    void *ptr = (void *)0xdeadbeef;
    HRESULT hr = IUnknown_QueryInterface(unk, &IID_Test_IReferenceTracker, &ptr);
    ok(hr == E_NOINTERFACE && ptr == NULL, "%s: IReferenceTracker got hr %#lx, ptr %p.\n", label, hr, ptr);
}

struct status_handler
{
    IAsyncOperationCompletedHandler_BackgroundAccessStatus iface;
    LONG ref;
    BOOL invoked;
    AsyncStatus status;
};

static HRESULT WINAPI status_handler_QI(IAsyncOperationCompletedHandler_BackgroundAccessStatus *iface,
        REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperationCompletedHandler_BackgroundAccessStatus))
    {
        *out = iface;
        IAsyncOperationCompletedHandler_BackgroundAccessStatus_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI status_handler_AddRef(IAsyncOperationCompletedHandler_BackgroundAccessStatus *iface)
{
    struct status_handler *impl = CONTAINING_RECORD(iface, struct status_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI status_handler_Release(IAsyncOperationCompletedHandler_BackgroundAccessStatus *iface)
{
    struct status_handler *impl = CONTAINING_RECORD(iface, struct status_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI status_handler_Invoke(IAsyncOperationCompletedHandler_BackgroundAccessStatus *iface,
        IAsyncOperation_BackgroundAccessStatus *op, AsyncStatus status)
{
    struct status_handler *impl = CONTAINING_RECORD(iface, struct status_handler, iface);
    impl->invoked = TRUE;
    impl->status = status;
    return S_OK;
}

static const IAsyncOperationCompletedHandler_BackgroundAccessStatusVtbl status_handler_vtbl =
{
    status_handler_QI,
    status_handler_AddRef,
    status_handler_Release,
    status_handler_Invoke,
};

struct dummy_progress_handler
{
    IBackgroundTaskProgressEventHandler iface;
    LONG ref;
};

static HRESULT WINAPI prog_handler_QI(IBackgroundTaskProgressEventHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IBackgroundTaskProgressEventHandler))
    {
        *out = iface;
        IBackgroundTaskProgressEventHandler_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI prog_handler_AddRef(IBackgroundTaskProgressEventHandler *iface)
{
    struct dummy_progress_handler *impl = CONTAINING_RECORD(iface, struct dummy_progress_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI prog_handler_Release(IBackgroundTaskProgressEventHandler *iface)
{
    struct dummy_progress_handler *impl = CONTAINING_RECORD(iface, struct dummy_progress_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI prog_handler_Invoke(IBackgroundTaskProgressEventHandler *iface,
        IBackgroundTaskRegistration *sender, IBackgroundTaskProgressEventArgs *args)
{
    return S_OK;
}

static const IBackgroundTaskProgressEventHandlerVtbl prog_handler_vtbl =
{
    prog_handler_QI,
    prog_handler_AddRef,
    prog_handler_Release,
    prog_handler_Invoke,
};

struct dummy_completed_handler
{
    IBackgroundTaskCompletedEventHandler iface;
    LONG ref;
};

static HRESULT WINAPI comp_handler_QI(IBackgroundTaskCompletedEventHandler *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IBackgroundTaskCompletedEventHandler))
    {
        *out = iface;
        IBackgroundTaskCompletedEventHandler_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI comp_handler_AddRef(IBackgroundTaskCompletedEventHandler *iface)
{
    struct dummy_completed_handler *impl = CONTAINING_RECORD(iface, struct dummy_completed_handler, iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI comp_handler_Release(IBackgroundTaskCompletedEventHandler *iface)
{
    struct dummy_completed_handler *impl = CONTAINING_RECORD(iface, struct dummy_completed_handler, iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI comp_handler_Invoke(IBackgroundTaskCompletedEventHandler *iface,
        IBackgroundTaskRegistration *sender, IBackgroundTaskCompletedEventArgs *args)
{
    return S_OK;
}

static const IBackgroundTaskCompletedEventHandlerVtbl comp_handler_vtbl =
{
    comp_handler_QI,
    comp_handler_AddRef,
    comp_handler_Release,
    comp_handler_Invoke,
};

static void test_BackgroundExecutionManager(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_Background_BackgroundExecutionManager;
    IActivationFactory *factory = NULL;
    IBackgroundExecutionManagerStatics *s1 = NULL;
    IBackgroundExecutionManagerStatics2 *s2 = NULL;
    IBackgroundExecutionManagerStatics3 *s3 = NULL;
    IAsyncOperation_BackgroundAccessStatus *op_status = NULL;
    IAsyncOperation_boolean *op_bool = NULL;
    IAsyncInfo *info = NULL;
    BackgroundAccessStatus status = BackgroundAccessStatus_Unspecified;
    AsyncStatus async_status = Started;
    boolean granted = FALSE;
    HSTRING str, app_id, reason;
    struct status_handler handler = { { &status_handler_vtbl }, 1, FALSE, Started };
    HRESULT hr;

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(BackgroundExecutionManager) got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    check_no_reference_tracker((IUnknown *)factory, "BackgroundExecutionManager factory");

    hr = IActivationFactory_QueryInterface(factory, &IID_IBackgroundExecutionManagerStatics, (void **)&s1);
    ok(hr == S_OK && s1 != NULL, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IBackgroundExecutionManagerStatics2, (void **)&s2);
    ok(hr == S_OK && s2 != NULL, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(factory, &IID_IBackgroundExecutionManagerStatics3, (void **)&s3);
    ok(hr == S_OK && s3 != NULL, "got hr %#lx.\n", hr);

    hr = WindowsCreateString(L"TestApp", 7, &app_id);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = WindowsCreateString(L"TestReason", 10, &reason);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    if (s1)
    {
        hr = IBackgroundExecutionManagerStatics_GetAccessStatus(s1, &status);
        ok(hr == S_OK && status == BackgroundAccessStatus_AlwaysAllowed,
                "GetAccessStatus got hr %#lx, status %d.\n", hr, status);

        status = BackgroundAccessStatus_Unspecified;
        hr = IBackgroundExecutionManagerStatics_GetAccessStatusForApplication(s1, app_id, &status);
        ok(hr == S_OK && status == BackgroundAccessStatus_AlwaysAllowed,
                "GetAccessStatusForApplication got hr %#lx, status %d.\n", hr, status);

        hr = IBackgroundExecutionManagerStatics_RemoveAccess(s1);
        ok(hr == S_OK, "RemoveAccess got hr %#lx.\n", hr);
        hr = IBackgroundExecutionManagerStatics_RemoveAccessForApplication(s1, app_id);
        ok(hr == S_OK, "RemoveAccessForApplication got hr %#lx.\n", hr);

        hr = IBackgroundExecutionManagerStatics_RequestAccessAsync(s1, &op_status);
        ok(hr == S_OK && op_status != NULL, "RequestAccessAsync got hr %#lx.\n", hr);
        if (op_status)
        {
            check_no_reference_tracker((IUnknown *)op_status, "IAsyncOperation<BackgroundAccessStatus>");

            hr = IAsyncOperation_BackgroundAccessStatus_QueryInterface(op_status, &IID_IAsyncInfo, (void **)&info);
            ok(hr == S_OK && info != NULL, "QI(IAsyncInfo) got hr %#lx.\n", hr);
            if (info)
            {
                hr = IAsyncInfo_get_Status(info, &async_status);
                ok(hr == S_OK && async_status == Completed, "get_Status got hr %#lx, st %d.\n", hr, async_status);
                IAsyncInfo_Release(info);
            }

            hr = IAsyncOperation_BackgroundAccessStatus_put_Completed(op_status, &handler.iface);
            ok(hr == S_OK && handler.invoked && handler.status == Completed,
                    "put_Completed got hr %#lx, invoked %d.\n", hr, handler.invoked);

            status = BackgroundAccessStatus_Unspecified;
            hr = IAsyncOperation_BackgroundAccessStatus_GetResults(op_status, &status);
            ok(hr == S_OK && status == BackgroundAccessStatus_AlwaysAllowed,
                    "GetResults got hr %#lx, status %d.\n", hr, status);
            IAsyncOperation_BackgroundAccessStatus_Release(op_status);
        }
    }

    if (s2)
    {
        hr = IBackgroundExecutionManagerStatics2_RequestAccessKindAsync(s2,
                BackgroundAccessRequestKind_AlwaysAllowed, reason, &op_bool);
        ok(hr == S_OK && op_bool != NULL, "RequestAccessKindAsync got hr %#lx.\n", hr);
        if (op_bool)
        {
            check_no_reference_tracker((IUnknown *)op_bool, "IAsyncOperation<boolean>");
            granted = FALSE;
            hr = IAsyncOperation_boolean_GetResults(op_bool, &granted);
            ok(hr == S_OK && granted == TRUE, "GetResults got hr %#lx, granted %d.\n", hr, granted);
            IAsyncOperation_boolean_Release(op_bool);
        }
    }

    if (s3)
    {
        status = BackgroundAccessStatus_Unspecified;
        hr = IBackgroundExecutionManagerStatics3_GetAccessStatusForModernStandby(s3, &status);
        ok(hr == S_OK && status == BackgroundAccessStatus_AlwaysAllowed,
                "GetAccessStatusForModernStandby got hr %#lx, status %d.\n", hr, status);

        op_bool = NULL;
        hr = IBackgroundExecutionManagerStatics3_RequestAccessKindForModernStandbyAsync(s3,
                BackgroundAccessRequestKind_AlwaysAllowed, reason, &op_bool);
        ok(hr == S_OK && op_bool != NULL, "RequestAccessKindForModernStandbyAsync got hr %#lx.\n", hr);
        if (op_bool)
        {
            granted = FALSE;
            hr = IAsyncOperation_boolean_GetResults(op_bool, &granted);
            ok(hr == S_OK && granted == TRUE, "GetResults got hr %#lx, granted %d.\n", hr, granted);
            IAsyncOperation_boolean_Release(op_bool);
        }
    }

    WindowsDeleteString(app_id);
    WindowsDeleteString(reason);
    if (s3) IBackgroundExecutionManagerStatics3_Release(s3);
    if (s2) IBackgroundExecutionManagerStatics2_Release(s2);
    if (s1) IBackgroundExecutionManagerStatics_Release(s1);
    IActivationFactory_Release(factory);
}

static void test_TriggersAndConditions(void)
{
    IActivationFactory *factory = NULL;
    ISystemTriggerFactory *st_factory = NULL;
    ISystemTrigger *sys_trigger = NULL;
    ISystemConditionFactory *sc_factory = NULL;
    ISystemCondition *sys_cond = NULL;
    ITimeTriggerFactory *tt_factory = NULL;
    ITimeTrigger *time_trigger = NULL;
    IBackgroundTrigger *bg_trigger = NULL;
    IBackgroundCondition *bg_cond = NULL;
    SystemTriggerType trigger_type;
    SystemConditionType cond_type;
    UINT32 freshness;
    boolean one_shot;
    HSTRING str;
    HRESULT hr;

    /* SystemTrigger */
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_SystemTrigger,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_SystemTrigger), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(SystemTrigger) got hr %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        check_no_reference_tracker((IUnknown *)factory, "SystemTrigger factory");
        hr = IActivationFactory_QueryInterface(factory, &IID_ISystemTriggerFactory, (void **)&st_factory);
        ok(hr == S_OK && st_factory != NULL, "got hr %#lx.\n", hr);
        if (st_factory)
        {
            hr = ISystemTriggerFactory_Create(st_factory, SystemTriggerType_Invalid, FALSE, &sys_trigger);
            ok(hr == E_INVALIDARG && sys_trigger == NULL, "SystemTrigger(Invalid) got hr %#lx.\n", hr);

            hr = ISystemTriggerFactory_Create(st_factory, SystemTriggerType_InternetAvailable, TRUE, &sys_trigger);
            ok(hr == S_OK && sys_trigger != NULL, "SystemTrigger(InternetAvailable) got hr %#lx.\n", hr);
            if (sys_trigger)
            {
                check_no_reference_tracker((IUnknown *)sys_trigger, "SystemTrigger");
                hr = ISystemTrigger_get_TriggerType(sys_trigger, &trigger_type);
                ok(hr == S_OK && trigger_type == SystemTriggerType_InternetAvailable, "got %d.\n", trigger_type);
                hr = ISystemTrigger_get_OneShot(sys_trigger, &one_shot);
                ok(hr == S_OK && one_shot == TRUE, "got %d.\n", one_shot);
                hr = ISystemTrigger_QueryInterface(sys_trigger, &IID_IBackgroundTrigger, (void **)&bg_trigger);
                ok(hr == S_OK && bg_trigger != NULL, "QI(IBackgroundTrigger) got hr %#lx.\n", hr);
                if (bg_trigger) IBackgroundTrigger_Release(bg_trigger);
                ISystemTrigger_Release(sys_trigger);
            }
            ISystemTriggerFactory_Release(st_factory);
        }
        IActivationFactory_Release(factory);
    }

    /* SystemCondition */
    factory = NULL;
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_SystemCondition,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_SystemCondition), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(SystemCondition) got hr %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        check_no_reference_tracker((IUnknown *)factory, "SystemCondition factory");
        hr = IActivationFactory_QueryInterface(factory, &IID_ISystemConditionFactory, (void **)&sc_factory);
        ok(hr == S_OK && sc_factory != NULL, "got hr %#lx.\n", hr);
        if (sc_factory)
        {
            hr = ISystemConditionFactory_Create(sc_factory, SystemConditionType_Invalid, &sys_cond);
            ok(hr == E_INVALIDARG && sys_cond == NULL, "SystemCondition(Invalid) got hr %#lx.\n", hr);

            hr = ISystemConditionFactory_Create(sc_factory, SystemConditionType_InternetAvailable, &sys_cond);
            ok(hr == S_OK && sys_cond != NULL, "SystemCondition(InternetAvailable) got hr %#lx.\n", hr);
            if (sys_cond)
            {
                check_no_reference_tracker((IUnknown *)sys_cond, "SystemCondition");
                hr = ISystemCondition_get_ConditionType(sys_cond, &cond_type);
                ok(hr == S_OK && cond_type == SystemConditionType_InternetAvailable, "got %d.\n", cond_type);
                hr = ISystemCondition_QueryInterface(sys_cond, &IID_IBackgroundCondition, (void **)&bg_cond);
                ok(hr == S_OK && bg_cond != NULL, "QI(IBackgroundCondition) got hr %#lx.\n", hr);
                if (bg_cond) IBackgroundCondition_Release(bg_cond);
                ISystemCondition_Release(sys_cond);
            }
            ISystemConditionFactory_Release(sc_factory);
        }
        IActivationFactory_Release(factory);
    }

    /* TimeTrigger */
    factory = NULL;
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "RoGetActivationFactory(TimeTrigger) got hr %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        check_no_reference_tracker((IUnknown *)factory, "TimeTrigger factory");
        hr = IActivationFactory_QueryInterface(factory, &IID_ITimeTriggerFactory, (void **)&tt_factory);
        ok(hr == S_OK && tt_factory != NULL, "got hr %#lx.\n", hr);
        if (tt_factory)
        {
            hr = ITimeTriggerFactory_Create(tt_factory, 0, FALSE, &time_trigger);
            ok(hr == E_INVALIDARG && time_trigger == NULL, "TimeTrigger(0) got hr %#lx.\n", hr);

            hr = ITimeTriggerFactory_Create(tt_factory, 14, FALSE, &time_trigger);
            ok(hr == E_INVALIDARG && time_trigger == NULL, "TimeTrigger(14) got hr %#lx.\n", hr);

            hr = ITimeTriggerFactory_Create(tt_factory, 15, FALSE, &time_trigger);
            ok(hr == S_OK && time_trigger != NULL, "TimeTrigger(15) got hr %#lx.\n", hr);
            if (time_trigger)
            {
                check_no_reference_tracker((IUnknown *)time_trigger, "TimeTrigger");
                hr = ITimeTrigger_get_FreshnessTime(time_trigger, &freshness);
                ok(hr == S_OK && freshness == 15, "got freshness %u.\n", freshness);
                hr = ITimeTrigger_get_OneShot(time_trigger, &one_shot);
                ok(hr == S_OK && one_shot == FALSE, "got one_shot %d.\n", one_shot);
                bg_trigger = NULL;
                hr = ITimeTrigger_QueryInterface(time_trigger, &IID_IBackgroundTrigger, (void **)&bg_trigger);
                ok(hr == S_OK && bg_trigger != NULL, "QI(IBackgroundTrigger) got hr %#lx.\n", hr);
                if (bg_trigger) IBackgroundTrigger_Release(bg_trigger);
                ITimeTrigger_Release(time_trigger);
            }
            ITimeTriggerFactory_Release(tt_factory);
        }
        IActivationFactory_Release(factory);
    }
}

static void test_BuilderRegistrationAndGroup(void)
{
    IActivationFactory *bld_factory = NULL, *reg_factory = NULL, *grp_factory = NULL, *tt_act = NULL;
    IBackgroundTaskBuilderStatics *bld_statics = NULL;
    IBackgroundTaskBuilder *bld = NULL;
    IBackgroundTaskBuilder2 *bld2 = NULL;
    IBackgroundTaskBuilder3 *bld3 = NULL;
    IBackgroundTaskBuilder4 *bld4 = NULL;
    IBackgroundTaskBuilder5 *bld5 = NULL;
    IBackgroundTaskBuilder6 *bld6 = NULL;
    IBackgroundTaskRegistrationStatics *reg_s1 = NULL;
    IBackgroundTaskRegistrationStatics2 *reg_s2 = NULL;
    IBackgroundTaskRegistrationGroupFactory *grp_f = NULL;
    IBackgroundTaskRegistrationGroup *group = NULL, *got_group = NULL;
    ITimeTriggerFactory *tt_f = NULL;
    ITimeTrigger *tt = NULL;
    IBackgroundTrigger *trigger = NULL, *got_trigger = NULL;
    IBackgroundTaskRegistration *reg = NULL, *looked_up = NULL;
    IBackgroundTaskRegistration2 *reg2 = NULL;
    IBackgroundTaskRegistration3 *reg3 = NULL;
    IBackgroundTaskRegistration4 *reg4 = NULL;
    IMapView_GUID_IBackgroundTaskRegistration *all_tasks = NULL;
    IMapView_GUID_BackgroundTaskRegistration *grp_tasks = NULL;
    IMapView_HSTRING_BackgroundTaskRegistrationGroup *all_groups = NULL;
    IIterable_IKeyValuePair_GUID_IBackgroundTaskRegistration *iterable = NULL;
    IIterator_IKeyValuePair_GUID_IBackgroundTaskRegistration *iterator = NULL;
    IKeyValuePair_GUID_IBackgroundTaskRegistration *kvp = NULL;
    IInspectable *insp = NULL;
    HSTRING str, name, entry_pt, grp_id, grp_name, out_str = NULL;
    GUID task_id = {0}, task_id2 = {0}, kvp_key = {0}, zero_guid = {0};
    IBackgroundTaskRegistration *reg_named = NULL;
    HSTRING name2 = NULL;
    DateTime ts;
    DOUBLE energy = -1.0;
    EventRegistrationToken tok1 = {0}, tok2 = {0};
    struct dummy_progress_handler ph = { { &prog_handler_vtbl }, 1 };
    struct dummy_completed_handler ch = { { &comp_handler_vtbl }, 1 };
    boolean flag = FALSE, has_key = FALSE, has_cur = FALSE;
    unsigned int size = 0;
    HRESULT hr;

    /* Create a TimeTrigger to pass to BackgroundTaskBuilder */
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_TimeTrigger), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&tt_act);
    WindowsDeleteString(str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    if (FAILED(hr)) return;

    hr = IActivationFactory_QueryInterface(tt_act, &IID_ITimeTriggerFactory, (void **)&tt_f);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = ITimeTriggerFactory_Create(tt_f, 30, TRUE, &tt);
    ok(hr == S_OK && tt != NULL, "got hr %#lx.\n", hr);
    hr = ITimeTrigger_QueryInterface(tt, &IID_IBackgroundTrigger, (void **)&trigger);
    ok(hr == S_OK && trigger != NULL, "got hr %#lx.\n", hr);
    ITimeTrigger_Release(tt);
    ITimeTriggerFactory_Release(tt_f);
    IActivationFactory_Release(tt_act);

    /* Create BackgroundTaskRegistrationGroup */
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistrationGroup,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistrationGroup), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&grp_factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    if (FAILED(hr))
    {
        IBackgroundTrigger_Release(trigger);
        return;
    }
    check_no_reference_tracker((IUnknown *)grp_factory, "BackgroundTaskRegistrationGroup factory");

    hr = IActivationFactory_QueryInterface(grp_factory, &IID_IBackgroundTaskRegistrationGroupFactory, (void **)&grp_f);
    ok(hr == S_OK && grp_f != NULL, "got hr %#lx.\n", hr);

    hr = IBackgroundTaskRegistrationGroupFactory_Create(grp_f, NULL, &group);
    ok(hr == E_INVALIDARG && group == NULL, "Create(NULL) got hr %#lx.\n", hr);

    hr = WindowsCreateString(L"TestGroupId", 11, &grp_id);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = WindowsCreateString(L"TestGroupName", 13, &grp_name);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IBackgroundTaskRegistrationGroupFactory_CreateWithName(grp_f, grp_id, grp_name, &group);
    ok(hr == S_OK && group != NULL, "CreateWithName got hr %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)group, "BackgroundTaskRegistrationGroup");

    hr = IBackgroundTaskRegistrationGroup_get_Id(group, &out_str);
    ok(hr == S_OK && out_str && !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"TestGroupId"),
            "get_Id got hr %#lx.\n", hr);
    WindowsDeleteString(out_str);
    out_str = NULL;

    hr = IBackgroundTaskRegistrationGroup_get_Name(group, &out_str);
    ok(hr == S_OK && out_str && !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"TestGroupName"),
            "get_Name got hr %#lx.\n", hr);
    WindowsDeleteString(out_str);
    out_str = NULL;

    /* Activate BackgroundTaskBuilder */
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskBuilder,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskBuilder), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&bld_factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)bld_factory, "BackgroundTaskBuilder factory");

    hr = IActivationFactory_QueryInterface(bld_factory, &IID_IBackgroundTaskBuilderStatics, (void **)&bld_statics);
    ok(hr == S_OK && bld_statics != NULL, "QI(IBackgroundTaskBuilderStatics) got hr %#lx.\n", hr);
    flag = TRUE;
    hr = IBackgroundTaskBuilderStatics_get_IsRunningTaskInStandbySupported(bld_statics, &flag);
    ok(hr == S_OK, "get_IsRunningTaskInStandbySupported got hr %#lx.\n", hr);
    IBackgroundTaskBuilderStatics_Release(bld_statics);

    hr = IActivationFactory_ActivateInstance(bld_factory, &insp);
    ok(hr == S_OK && insp != NULL, "ActivateInstance(BackgroundTaskBuilder) got hr %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)insp, "BackgroundTaskBuilder");

    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder, (void **)&bld);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder2, (void **)&bld2);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder3, (void **)&bld3);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder4, (void **)&bld4);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder5, (void **)&bld5);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IInspectable_QueryInterface(insp, &IID_IBackgroundTaskBuilder6, (void **)&bld6);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    IInspectable_Release(insp);

    /* Validate fails before Name and Trigger are set */
    flag = TRUE;
    hr = IBackgroundTaskBuilder6_Validate(bld6, &flag);
    ok(hr == S_OK && flag == FALSE, "Validate before config got hr %#lx, flag %d.\n", hr, flag);

    hr = IBackgroundTaskBuilder_Register(bld, &reg);
    ok(hr == E_INVALIDARG && reg == NULL, "Register before config got hr %#lx.\n", hr);

    /* Configure all builder properties */
    hr = WindowsCreateString(L"TestBgTask", 10, &name);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = WindowsCreateString(L"Test.EntryPoint", 15, &entry_pt);
    ok(hr == S_OK, "got hr %#lx.\n", hr);

    hr = IBackgroundTaskBuilder_put_Name(bld, name);
    ok(hr == S_OK, "put_Name got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder_put_TaskEntryPoint(bld, entry_pt);
    ok(hr == S_OK, "put_TaskEntryPoint got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder_SetTrigger(bld, trigger);
    ok(hr == S_OK, "SetTrigger got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder2_put_CancelOnConditionLoss(bld2, TRUE);
    ok(hr == S_OK, "put_CancelOnConditionLoss got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder2_get_CancelOnConditionLoss(bld2, &flag);
    ok(hr == S_OK && flag == TRUE, "get_CancelOnConditionLoss got %d.\n", flag);
    hr = IBackgroundTaskBuilder3_put_IsNetworkRequested(bld3, TRUE);
    ok(hr == S_OK, "put_IsNetworkRequested got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder3_get_IsNetworkRequested(bld3, &flag);
    ok(hr == S_OK && flag == TRUE, "get_IsNetworkRequested got %d.\n", flag);
    hr = IBackgroundTaskBuilder4_put_TaskGroup(bld4, group);
    ok(hr == S_OK, "put_TaskGroup got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder5_SetTaskEntryPointClsid(bld5, CLSID_Test_EntryPoint);
    ok(hr == S_OK, "SetTaskEntryPointClsid got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder6_put_AllowRunningTaskInStandby(bld6, TRUE);
    ok(hr == S_OK, "put_AllowRunningTaskInStandby got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder6_get_AllowRunningTaskInStandby(bld6, &flag);
    ok(hr == S_OK && flag == TRUE, "get_AllowRunningTaskInStandby got %d.\n", flag);

    flag = FALSE;
    hr = IBackgroundTaskBuilder6_Validate(bld6, &flag);
    ok(hr == S_OK && flag == TRUE, "Validate after config got hr %#lx, flag %d.\n", hr, flag);

    /* Register task */
    hr = IBackgroundTaskBuilder_Register(bld, &reg);
    ok(hr == S_OK && reg != NULL, "Register got hr %#lx.\n", hr);
    if (reg)
    {
        check_no_reference_tracker((IUnknown *)reg, "BackgroundTaskRegistration");

        hr = IBackgroundTaskRegistration_get_TaskId(reg, &task_id);
        ok(hr == S_OK && !IsEqualGUID(&task_id, &zero_guid), "get_TaskId got hr %#lx.\n", hr);

        hr = IBackgroundTaskRegistration_get_Name(reg, &out_str);
        ok(hr == S_OK && out_str && !wcscmp(WindowsGetStringRawBuffer(out_str, NULL), L"TestBgTask"),
                "get_Name got hr %#lx.\n", hr);
        WindowsDeleteString(out_str);
        out_str = NULL;

        hr = IBackgroundTaskRegistration_add_Progress(reg, &ph.iface, &tok1);
        ok(hr == S_OK && tok1.value != 0, "add_Progress got hr %#lx, tok %I64d.\n", hr, tok1.value);
        hr = IBackgroundTaskRegistration_remove_Progress(reg, tok1);
        ok(hr == S_OK, "remove_Progress got hr %#lx.\n", hr);

        hr = IBackgroundTaskRegistration_add_Completed(reg, &ch.iface, &tok2);
        ok(hr == S_OK && tok2.value != 0, "add_Completed got hr %#lx, tok %I64d.\n", hr, tok2.value);
        hr = IBackgroundTaskRegistration_remove_Completed(reg, tok2);
        ok(hr == S_OK, "remove_Completed got hr %#lx.\n", hr);

        hr = IBackgroundTaskRegistration_QueryInterface(reg, &IID_IBackgroundTaskRegistration2, (void **)&reg2);
        ok(hr == S_OK && reg2 != NULL, "QI(reg2) got hr %#lx.\n", hr);
        hr = IBackgroundTaskRegistration2_get_Trigger(reg2, &got_trigger);
        ok(hr == S_OK && got_trigger == trigger, "get_Trigger got hr %#lx.\n", hr);
        if (got_trigger) IBackgroundTrigger_Release(got_trigger);
        IBackgroundTaskRegistration2_Release(reg2);

        hr = IBackgroundTaskRegistration_QueryInterface(reg, &IID_IBackgroundTaskRegistration3, (void **)&reg3);
        ok(hr == S_OK && reg3 != NULL, "QI(reg3) got hr %#lx.\n", hr);
        hr = IBackgroundTaskRegistration3_get_TaskGroup(reg3, &got_group);
        ok(hr == S_OK && got_group == group, "get_TaskGroup got hr %#lx.\n", hr);
        if (got_group) IBackgroundTaskRegistrationGroup_Release(got_group);
        IBackgroundTaskRegistration3_Release(reg3);

        hr = IBackgroundTaskRegistration_QueryInterface(reg, &IID_IBackgroundTaskRegistration4, (void **)&reg4);
        ok(hr == S_OK && reg4 != NULL, "QI(reg4) got hr %#lx.\n", hr);
        hr = IBackgroundTaskRegistration4_get_TaskLastThrottledInStandbyTimestamp(reg4, &ts);
        ok(hr == S_OK, "get_TaskLastThrottledInStandbyTimestamp got hr %#lx.\n", hr);
        hr = IBackgroundTaskRegistration4_get_AppEnergyUsePredictionContribution(reg4, &energy);
        ok(hr == S_OK && energy == 0.0, "get_AppEnergyUsePredictionContribution got hr %#lx.\n", hr);
        IBackgroundTaskRegistration4_Release(reg4);
    }

    /* BackgroundTaskRegistrationStatics 1 & 2 */
    hr = WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistration,
            wcslen(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistration), &str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&reg_factory);
    WindowsDeleteString(str);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    check_no_reference_tracker((IUnknown *)reg_factory, "BackgroundTaskRegistration factory");

    hr = IActivationFactory_QueryInterface(reg_factory, &IID_IBackgroundTaskRegistrationStatics, (void **)&reg_s1);
    ok(hr == S_OK && reg_s1 != NULL, "got hr %#lx.\n", hr);
    hr = IActivationFactory_QueryInterface(reg_factory, &IID_IBackgroundTaskRegistrationStatics2, (void **)&reg_s2);
    ok(hr == S_OK && reg_s2 != NULL, "got hr %#lx.\n", hr);

    hr = IBackgroundTaskRegistrationStatics_get_AllTasks(reg_s1, &all_tasks);
    ok(hr == S_OK && all_tasks != NULL, "get_AllTasks got hr %#lx.\n", hr);
    if (all_tasks)
    {
        check_no_reference_tracker((IUnknown *)all_tasks, "IMapView<GUID, IBackgroundTaskRegistration*>");
        hr = IMapView_GUID_IBackgroundTaskRegistration_get_Size(all_tasks, &size);
        ok(hr == S_OK && size >= 1, "AllTasks size %u.\n", size);

        hr = IMapView_GUID_IBackgroundTaskRegistration_HasKey(all_tasks, task_id, &has_key);
        ok(hr == S_OK && has_key == TRUE, "HasKey got hr %#lx, found %d.\n", hr, has_key);

        hr = IMapView_GUID_IBackgroundTaskRegistration_Lookup(all_tasks, task_id, &looked_up);
        ok(hr == S_OK && looked_up != NULL, "Lookup got hr %#lx.\n", hr);
        if (looked_up) IBackgroundTaskRegistration_Release(looked_up);

        hr = IMapView_GUID_IBackgroundTaskRegistration_QueryInterface(all_tasks,
                &IID_IIterable_IKeyValuePair_GUID_IBackgroundTaskRegistration, (void **)&iterable);
        ok(hr == S_OK && iterable != NULL, "QI(IIterable) got hr %#lx.\n", hr);
        if (iterable)
        {
            hr = IIterable_IKeyValuePair_GUID_IBackgroundTaskRegistration_First(iterable, &iterator);
            ok(hr == S_OK && iterator != NULL, "First got hr %#lx.\n", hr);
            if (iterator)
            {
                hr = IIterator_IKeyValuePair_GUID_IBackgroundTaskRegistration_get_HasCurrent(iterator, &has_cur);
                ok(hr == S_OK && has_cur == TRUE, "HasCurrent got %d.\n", has_cur);
                hr = IIterator_IKeyValuePair_GUID_IBackgroundTaskRegistration_get_Current(iterator, &kvp);
                ok(hr == S_OK && kvp != NULL, "Current got hr %#lx.\n", hr);
                if (kvp)
                {
                    hr = IKeyValuePair_GUID_IBackgroundTaskRegistration_get_Key(kvp, &kvp_key);
                    ok(hr == S_OK && IsEqualGUID(&kvp_key, &task_id), "get_Key mismatch.\n");
                    IKeyValuePair_GUID_IBackgroundTaskRegistration_Release(kvp);
                }
                IIterator_IKeyValuePair_GUID_IBackgroundTaskRegistration_Release(iterator);
            }
            IIterable_IKeyValuePair_GUID_IBackgroundTaskRegistration_Release(iterable);
        }
        IMapView_GUID_IBackgroundTaskRegistration_Release(all_tasks);
    }

    /* Group AllTasks and Statics2 AllTaskGroups / GetTaskGroup */
    hr = IBackgroundTaskRegistrationGroup_get_AllTasks(group, &grp_tasks);
    ok(hr == S_OK && grp_tasks != NULL, "group->get_AllTasks got hr %#lx.\n", hr);
    if (grp_tasks)
    {
        size = 0;
        hr = IMapView_GUID_BackgroundTaskRegistration_get_Size(grp_tasks, &size);
        ok(hr == S_OK && size == 1, "group AllTasks size %u.\n", size);
        IMapView_GUID_BackgroundTaskRegistration_Release(grp_tasks);
    }

    hr = IBackgroundTaskRegistrationStatics2_get_AllTaskGroups(reg_s2, &all_groups);
    ok(hr == S_OK && all_groups != NULL, "get_AllTaskGroups got hr %#lx.\n", hr);
    if (all_groups)
    {
        has_key = FALSE;
        hr = IMapView_HSTRING_BackgroundTaskRegistrationGroup_HasKey(all_groups, grp_id, &has_key);
        ok(hr == S_OK && has_key == TRUE, "AllTaskGroups HasKey got %d.\n", has_key);
        IMapView_HSTRING_BackgroundTaskRegistrationGroup_Release(all_groups);
    }

    got_group = NULL;
    hr = IBackgroundTaskRegistrationStatics2_GetTaskGroup(reg_s2, grp_id, &got_group);
    ok(hr == S_OK && got_group == group, "GetTaskGroup got hr %#lx, ptr %p.\n", hr, got_group);
    if (got_group) IBackgroundTaskRegistrationGroup_Release(got_group);

    /* Unregister removes task from AllTasks */
    if (reg)
    {
        hr = IBackgroundTaskRegistration_Unregister(reg, TRUE);
        ok(hr == S_OK, "Unregister got hr %#lx.\n", hr);

        all_tasks = NULL;
        hr = IBackgroundTaskRegistrationStatics_get_AllTasks(reg_s1, &all_tasks);
        ok(hr == S_OK && all_tasks != NULL, "get_AllTasks after Unregister got hr %#lx.\n", hr);
        if (all_tasks)
        {
            has_key = TRUE;
            hr = IMapView_GUID_IBackgroundTaskRegistration_HasKey(all_tasks, task_id, &has_key);
            ok(hr == S_OK && has_key == FALSE, "HasKey after Unregister got %d.\n", has_key);
            IMapView_GUID_IBackgroundTaskRegistration_Release(all_tasks);
        }
        IBackgroundTaskRegistration_Release(reg);
    }

    /* Also verify IBackgroundTaskBuilder6::Register(taskName) */
    hr = WindowsCreateString(L"TestBgTaskNamed", 15, &name2);
    ok(hr == S_OK, "got hr %#lx.\n", hr);
    hr = IBackgroundTaskBuilder6_Register(bld6, name2, &reg_named);
    ok(hr == S_OK && reg_named != NULL, "IBackgroundTaskBuilder6::Register got hr %#lx.\n", hr);
    if (reg_named)
    {
        hr = IBackgroundTaskRegistration_get_TaskId(reg_named, &task_id2);
        ok(hr == S_OK && !IsEqualGUID(&task_id2, &zero_guid) && !IsEqualGUID(&task_id2, &task_id),
                "reg_named TaskId got hr %#lx.\n", hr);
        hr = IBackgroundTaskRegistration_Unregister(reg_named, FALSE);
        ok(hr == S_OK, "Unregister reg_named got hr %#lx.\n", hr);
        IBackgroundTaskRegistration_Release(reg_named);
    }
    WindowsDeleteString(name2);

    WindowsDeleteString(name);
    WindowsDeleteString(entry_pt);
    WindowsDeleteString(grp_id);
    WindowsDeleteString(grp_name);
    IBackgroundTaskRegistrationStatics2_Release(reg_s2);
    IBackgroundTaskRegistrationStatics_Release(reg_s1);
    IActivationFactory_Release(reg_factory);
    IBackgroundTaskBuilder6_Release(bld6);
    IBackgroundTaskBuilder5_Release(bld5);
    IBackgroundTaskBuilder4_Release(bld4);
    IBackgroundTaskBuilder3_Release(bld3);
    IBackgroundTaskBuilder2_Release(bld2);
    IBackgroundTaskBuilder_Release(bld);
    IActivationFactory_Release(bld_factory);
    IBackgroundTaskRegistrationGroup_Release(group);
    IBackgroundTaskRegistrationGroupFactory_Release(grp_f);
    IActivationFactory_Release(grp_factory);
    IBackgroundTrigger_Release(trigger);
}

START_TEST(biwinrt)
{
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize got hr %#lx.\n", hr);

    test_BackgroundExecutionManager();
    test_TriggersAndConditions();
    test_BuilderRegistrationAndGroup();

    RoUninitialize();
}
