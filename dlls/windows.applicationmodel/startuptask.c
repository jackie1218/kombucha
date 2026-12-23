/* WinRT Windows.ApplicationModel.StartupTask Implementation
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

/* =====================================================================
 * Completed IAsyncOperation<StartupTaskState>
 * ===================================================================== */
struct startup_state_async
{
    IAsyncOperation_StartupTaskState IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 id;
    StartupTaskState result;
    HRESULT hr_res;
    IAsyncOperationCompletedHandler_StartupTaskState *handler;
};

static LONG next_startup_async_id = 100;

static inline struct startup_state_async *ssa_from_op(IAsyncOperation_StartupTaskState *iface)
{
    return CONTAINING_RECORD(iface, struct startup_state_async, IAsyncOperation_iface);
}

static HRESULT WINAPI ssa_QueryInterface(IAsyncOperation_StartupTaskState *iface, REFIID iid, void **out)
{
    struct startup_state_async *impl = ssa_from_op(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_StartupTaskState))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ssa_AddRef(IAsyncOperation_StartupTaskState *iface)
{
    return InterlockedIncrement(&ssa_from_op(iface)->ref);
}

static ULONG WINAPI ssa_Release(IAsyncOperation_StartupTaskState *iface)
{
    struct startup_state_async *impl = ssa_from_op(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_StartupTaskState_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI ssa_GetIids(IAsyncOperation_StartupTaskState *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IAsyncOperation_StartupTaskState, IID_IAsyncInfo };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ssa_GetRuntimeClassName(IAsyncOperation_StartupTaskState *iface, HSTRING *name)
{
    static const WCHAR n[] = L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.StartupTaskState>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(n, ARRAY_SIZE(n) - 1, name);
}

static HRESULT WINAPI ssa_GetTrustLevel(IAsyncOperation_StartupTaskState *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ssa_put_Completed(IAsyncOperation_StartupTaskState *iface,
        IAsyncOperationCompletedHandler_StartupTaskState *handler)
{
    struct startup_state_async *impl = ssa_from_op(iface);
    AsyncStatus st = SUCCEEDED(impl->hr_res) ? Completed : Error;

    if (impl->handler) IAsyncOperationCompletedHandler_StartupTaskState_Release(impl->handler);
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_StartupTaskState_AddRef(handler);
        IAsyncOperation_StartupTaskState_AddRef(iface);
        IAsyncOperationCompletedHandler_StartupTaskState_AddRef(handler);
        IAsyncOperationCompletedHandler_StartupTaskState_Invoke(handler, iface, st);
        IAsyncOperationCompletedHandler_StartupTaskState_Release(handler);
        IAsyncOperation_StartupTaskState_Release(iface);
    }
    return S_OK;
}

static HRESULT WINAPI ssa_get_Completed(IAsyncOperation_StartupTaskState *iface,
        IAsyncOperationCompletedHandler_StartupTaskState **handler)
{
    struct startup_state_async *impl = ssa_from_op(iface);
    if (!handler) return E_INVALIDARG;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_StartupTaskState_AddRef(*handler);
    return S_OK;
}

static HRESULT WINAPI ssa_GetResults(IAsyncOperation_StartupTaskState *iface, StartupTaskState *result)
{
    struct startup_state_async *impl = ssa_from_op(iface);
    if (!result) return E_INVALIDARG;
    *result = impl->result;
    return impl->hr_res;
}

static const struct IAsyncOperation_StartupTaskStateVtbl ssa_vtbl =
{
    ssa_QueryInterface,
    ssa_AddRef,
    ssa_Release,
    ssa_GetIids,
    ssa_GetRuntimeClassName,
    ssa_GetTrustLevel,
    ssa_put_Completed,
    ssa_get_Completed,
    ssa_GetResults,
};

DEFINE_IINSPECTABLE(ssai, IAsyncInfo, struct startup_state_async, IAsyncOperation_iface)

static HRESULT WINAPI ssai_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    if (!id) return E_INVALIDARG;
    *id = impl_from_IAsyncInfo(iface)->id;
    return S_OK;
}

static HRESULT WINAPI ssai_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct startup_state_async *impl = impl_from_IAsyncInfo(iface);
    if (!status) return E_INVALIDARG;
    *status = SUCCEEDED(impl->hr_res) ? Completed : Error;
    return S_OK;
}

static HRESULT WINAPI ssai_get_ErrorCode(IAsyncInfo *iface, HRESULT *err)
{
    if (!err) return E_INVALIDARG;
    *err = impl_from_IAsyncInfo(iface)->hr_res;
    return S_OK;
}

static HRESULT WINAPI ssai_Cancel(IAsyncInfo *iface) { return S_OK; }
static HRESULT WINAPI ssai_Close(IAsyncInfo *iface) { return S_OK; }

static const struct IAsyncInfoVtbl ssai_vtbl =
{
    ssai_QueryInterface,
    ssai_AddRef,
    ssai_Release,
    ssai_GetIids,
    ssai_GetRuntimeClassName,
    ssai_GetTrustLevel,
    ssai_get_Id,
    ssai_get_Status,
    ssai_get_ErrorCode,
    ssai_Cancel,
    ssai_Close,
};

static HRESULT startup_state_async_create(StartupTaskState state, HRESULT hr_res,
        IAsyncOperation_StartupTaskState **out)
{
    struct startup_state_async *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &ssa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ssai_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement(&next_startup_async_id);
    impl->result = state;
    impl->hr_res = hr_res;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * StartupTask (IStartupTask)
 * ===================================================================== */
struct startup_task
{
    IStartupTask IStartupTask_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct appmodel_weak_ref *weak_ref;
    IUnknown *ftm;
    LONG ref;
    HSTRING task_id;
    StartupTaskState state;
};

static inline struct startup_task *impl_from_IStartupTask(IStartupTask *iface)
{
    return CONTAINING_RECORD(iface, struct startup_task, IStartupTask_iface);
}

static HRESULT WINAPI startup_task_QueryInterface(IStartupTask *iface, REFIID iid, void **out)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IStartupTask))
    {
        *out = &impl->IStartupTask_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    if (!appmodel_is_reference_tracker(iid))
        FIXME("unsupported interface %s.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI startup_task_AddRef(IStartupTask *iface)
{
    return InterlockedIncrement(&impl_from_IStartupTask(iface)->ref);
}

static ULONG WINAPI startup_task_Release(IStartupTask *iface)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        appmodel_weak_ref_invalidate(&impl->weak_ref);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->task_id) WindowsDeleteString(impl->task_id);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI startup_task_GetIids(IStartupTask *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IStartupTask };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI startup_task_GetRuntimeClassName(IStartupTask *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.StartupTask";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI startup_task_GetTrustLevel(IStartupTask *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI startup_task_RequestEnableAsync(IStartupTask *iface,
        IAsyncOperation_StartupTaskState **operation)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);
    TRACE("iface %p, task_id %s.\n", iface, debugstr_hstring(impl->task_id));
    impl->state = StartupTaskState_Enabled;
    return startup_state_async_create(impl->state, S_OK, operation);
}

static HRESULT WINAPI startup_task_Disable(IStartupTask *iface)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);
    TRACE("iface %p, task_id %s.\n", iface, debugstr_hstring(impl->task_id));
    impl->state = StartupTaskState_Disabled;
    return S_OK;
}

static HRESULT WINAPI startup_task_get_State(IStartupTask *iface, StartupTaskState *value)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->state;
    return S_OK;
}

static HRESULT WINAPI startup_task_get_TaskId(IStartupTask *iface, HSTRING *value)
{
    struct startup_task *impl = impl_from_IStartupTask(iface);
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString(impl->task_id, value);
}

static const struct IStartupTaskVtbl startup_task_vtbl =
{
    startup_task_QueryInterface,
    startup_task_AddRef,
    startup_task_Release,
    startup_task_GetIids,
    startup_task_GetRuntimeClassName,
    startup_task_GetTrustLevel,
    startup_task_RequestEnableAsync,
    startup_task_Disable,
    startup_task_get_State,
    startup_task_get_TaskId,
};

DEFINE_APPMODEL_WEAK_REF_SOURCE(startup_task, struct startup_task, IStartupTask_iface)

static HRESULT startup_task_create(HSTRING task_id, IStartupTask **out)
{
    struct startup_task *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStartupTask_iface.lpVtbl = &startup_task_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &startup_task_weak_vtbl;
    impl->ref = 1;
    impl->state = StartupTaskState_Disabled;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStartupTask_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    if (task_id && FAILED(hr = WindowsDuplicateString(task_id, &impl->task_id)))
    {
        IStartupTask_Release(&impl->IStartupTask_iface);
        return hr;
    }

    *out = &impl->IStartupTask_iface;
    return S_OK;
}

/* =====================================================================
 * StartupTaskStatics (IActivationFactory + IStartupTaskStatics)
 * ===================================================================== */
struct startup_task_statics
{
    IActivationFactory IActivationFactory_iface;
    IStartupTaskStatics IStartupTaskStatics_iface;
    LONG ref;
};

static inline struct startup_task_statics *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct startup_task_statics, IActivationFactory_iface);
}

static HRESULT WINAPI stf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct startup_task_statics *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStartupTaskStatics))
    {
        *out = &impl->IStartupTaskStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    if (!appmodel_is_reference_tracker(iid))
        FIXME("unsupported interface %s.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI stf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_IActivationFactory(iface)->ref);
}

static ULONG WINAPI stf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_IActivationFactory(iface)->ref);
}

static HRESULT WINAPI stf_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory, IID_IStartupTaskStatics };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI stf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.StartupTask";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI stf_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI stf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl stf_vtbl =
{
    stf_QueryInterface,
    stf_AddRef,
    stf_Release,
    stf_GetIids,
    stf_GetRuntimeClassName,
    stf_GetTrustLevel,
    stf_ActivateInstance,
};

DEFINE_IINSPECTABLE(sts, IStartupTaskStatics, struct startup_task_statics, IActivationFactory_iface)

static HRESULT WINAPI sts_GetForCurrentPackageAsync(IStartupTaskStatics *iface,
        IAsyncOperation_IVectorView_StartupTask **operation)
{
    IVectorView_StartupTask *vec = NULL;
    HRESULT hr;

    TRACE("iface %p, operation %p.\n", iface, operation);
    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = appmodel_vec_create(&IID_IVectorView_StartupTask, &IID_IIterable_StartupTask,
                             &IID_IIterator_StartupTask, NULL, 0, (void **)&vec);
    if (FAILED(hr)) return hr;

    hr = appmodel_async_obj_create(&IID_IAsyncOperation_IVectorView_StartupTask, S_OK,
                                   (IUnknown *)vec, (void **)operation);
    return hr;
}

static HRESULT WINAPI sts_GetAsync(IStartupTaskStatics *iface, HSTRING task_id,
        IAsyncOperation_StartupTask **operation)
{
    IStartupTask *task = NULL;
    HRESULT hr;

    TRACE("iface %p, task_id %s, operation %p.\n", iface, debugstr_hstring(task_id), operation);
    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = startup_task_create(task_id, &task);
    if (FAILED(hr)) return hr;

    hr = appmodel_async_obj_create(&IID_IAsyncOperation_StartupTask, S_OK,
                                   (IUnknown *)task, (void **)operation);
    return hr;
}

static const struct IStartupTaskStaticsVtbl sts_vtbl =
{
    sts_QueryInterface,
    sts_AddRef,
    sts_Release,
    sts_GetIids,
    sts_GetRuntimeClassName,
    sts_GetTrustLevel,
    sts_GetForCurrentPackageAsync,
    sts_GetAsync,
};

static struct startup_task_statics startup_task_statics =
{
    { &stf_vtbl },
    { &sts_vtbl },
    1,
};

IActivationFactory *startup_task_factory = &startup_task_statics.IActivationFactory_iface;
