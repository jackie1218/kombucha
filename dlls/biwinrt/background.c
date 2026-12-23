/*
 * Background Infrastructure WinRT Client - Background Tasks Runtime Classes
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

#include "private.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(biwinrt);

static SRWLOCK registry_lock = SRWLOCK_INIT;
static struct list registered_tasks = LIST_INIT(registered_tasks);
static struct list live_groups = LIST_INIT(live_groups);
static LONG64 next_event_token = 0;

struct task_reg_entry
{
    struct list entry;
    GUID task_id;
    struct bg_task_registration *reg;
};

struct handler_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

struct bg_task_registration
{
    IBackgroundTaskRegistration IBackgroundTaskRegistration_iface;
    IBackgroundTaskRegistration2 IBackgroundTaskRegistration2_iface;
    IBackgroundTaskRegistration3 IBackgroundTaskRegistration3_iface;
    IBackgroundTaskRegistration4 IBackgroundTaskRegistration4_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    GUID task_id;
    HSTRING name;
    IBackgroundTrigger *trigger;
    IBackgroundTaskRegistrationGroup *task_group;
    struct list progress_handlers;
    struct list completed_handlers;
};

struct bg_task_reg_group
{
    IBackgroundTaskRegistrationGroup IBackgroundTaskRegistrationGroup_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING id;
    HSTRING name;
    struct list activated_handlers;
    struct list global_entry;
    BOOL in_global_list;
};

static void free_handler_list(struct list *head)
{
    struct handler_entry *cur, *next;

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, head, struct handler_entry, entry)
    {
        list_remove(&cur->entry);
        if (cur->handler) IUnknown_Release(cur->handler);
        free(cur);
    }
}

static HRESULT add_handler(SRWLOCK *lock, struct list *head, IUnknown *handler,
        EventRegistrationToken *token)
{
    struct handler_entry *node;

    if (!handler || !token) return E_INVALIDARG;
    if (!(node = calloc(1, sizeof(*node)))) return E_OUTOFMEMORY;

    node->token = InterlockedIncrement64(&next_event_token);
    node->handler = handler;
    IUnknown_AddRef(handler);

    AcquireSRWLockExclusive(lock);
    list_add_tail(head, &node->entry);
    ReleaseSRWLockExclusive(lock);

    token->value = node->token;
    return S_OK;
}

static HRESULT remove_handler(SRWLOCK *lock, struct list *head, EventRegistrationToken token)
{
    struct handler_entry *cur, *next;
    IUnknown *to_release = NULL;

    AcquireSRWLockExclusive(lock);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, head, struct handler_entry, entry)
    {
        if (cur->token == token.value)
        {
            list_remove(&cur->entry);
            to_release = cur->handler;
            free(cur);
            break;
        }
    }
    ReleaseSRWLockExclusive(lock);

    if (to_release) IUnknown_Release(to_release);
    return S_OK;
}

static BOOL try_addref_group(struct bg_task_reg_group *grp)
{
    LONG cur;

    for (;;)
    {
        cur = ReadNoFence(&grp->ref);
        if (cur <= 0) return FALSE;
        if (InterlockedCompareExchange(&grp->ref, cur + 1, cur) == cur)
            return TRUE;
    }
}

/* =====================================================================
 * BackgroundTaskDeferral
 * ===================================================================== */
struct bg_task_deferral
{
    IBackgroundTaskDeferral IBackgroundTaskDeferral_iface;
    IUnknown *ftm;
    LONG ref;
    LONG completed;
};

static inline struct bg_task_deferral *def_from_iface(IBackgroundTaskDeferral *iface)
{
    return CONTAINING_RECORD(iface, struct bg_task_deferral, IBackgroundTaskDeferral_iface);
}

static HRESULT WINAPI def_QueryInterface(IBackgroundTaskDeferral *iface, REFIID iid, void **out)
{
    struct bg_task_deferral *impl = def_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskDeferral))
    {
        *out = &impl->IBackgroundTaskDeferral_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI def_AddRef(IBackgroundTaskDeferral *iface)
{
    return InterlockedIncrement(&def_from_iface(iface)->ref);
}

static ULONG WINAPI def_Release(IBackgroundTaskDeferral *iface)
{
    struct bg_task_deferral *impl = def_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI def_GetIids(IBackgroundTaskDeferral *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IBackgroundTaskDeferral };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI def_GetRuntimeClassName(IBackgroundTaskDeferral *iface, HSTRING *name)
{
    return biwinrt_create_hstring(RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskDeferral, name);
}

static HRESULT WINAPI def_GetTrustLevel(IBackgroundTaskDeferral *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI def_Complete(IBackgroundTaskDeferral *iface)
{
    struct bg_task_deferral *impl = def_from_iface(iface);

    TRACE("iface %p.\n", iface);
    InterlockedExchange(&impl->completed, 1);
    return S_OK;
}

static const IBackgroundTaskDeferralVtbl def_vtbl =
{
    def_QueryInterface,
    def_AddRef,
    def_Release,
    def_GetIids,
    def_GetRuntimeClassName,
    def_GetTrustLevel,
    def_Complete,
};

HRESULT biwinrt_deferral_create(IBackgroundTaskDeferral **out)
{
    struct bg_task_deferral *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTaskDeferral_iface.lpVtbl = &def_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskDeferral_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &impl->IBackgroundTaskDeferral_iface;
    return S_OK;
}

/* =====================================================================
 * BackgroundTaskCompletedEventArgs
 * ===================================================================== */
struct bg_completed_args
{
    IBackgroundTaskCompletedEventArgs IBackgroundTaskCompletedEventArgs_iface;
    IUnknown *ftm;
    LONG ref;
    GUID instance_id;
    HRESULT result;
};

static inline struct bg_completed_args *comp_from_iface(IBackgroundTaskCompletedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct bg_completed_args, IBackgroundTaskCompletedEventArgs_iface);
}

static HRESULT WINAPI comp_QueryInterface(IBackgroundTaskCompletedEventArgs *iface, REFIID iid, void **out)
{
    struct bg_completed_args *impl = comp_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskCompletedEventArgs))
    {
        *out = &impl->IBackgroundTaskCompletedEventArgs_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI comp_AddRef(IBackgroundTaskCompletedEventArgs *iface)
{
    return InterlockedIncrement(&comp_from_iface(iface)->ref);
}

static ULONG WINAPI comp_Release(IBackgroundTaskCompletedEventArgs *iface)
{
    struct bg_completed_args *impl = comp_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI comp_GetIids(IBackgroundTaskCompletedEventArgs *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IBackgroundTaskCompletedEventArgs };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI comp_GetRuntimeClassName(IBackgroundTaskCompletedEventArgs *iface, HSTRING *name)
{
    return biwinrt_create_hstring(
            RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskCompletedEventArgs, name);
}

static HRESULT WINAPI comp_GetTrustLevel(IBackgroundTaskCompletedEventArgs *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI comp_get_InstanceId(IBackgroundTaskCompletedEventArgs *iface, GUID *value)
{
    if (!value) return E_INVALIDARG;
    *value = comp_from_iface(iface)->instance_id;
    return S_OK;
}

static HRESULT WINAPI comp_CheckResult(IBackgroundTaskCompletedEventArgs *iface)
{
    return comp_from_iface(iface)->result;
}

static const IBackgroundTaskCompletedEventArgsVtbl comp_vtbl =
{
    comp_QueryInterface,
    comp_AddRef,
    comp_Release,
    comp_GetIids,
    comp_GetRuntimeClassName,
    comp_GetTrustLevel,
    comp_get_InstanceId,
    comp_CheckResult,
};

HRESULT biwinrt_completed_args_create(const GUID *instance_id, HRESULT result,
        IBackgroundTaskCompletedEventArgs **out)
{
    struct bg_completed_args *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTaskCompletedEventArgs_iface.lpVtbl = &comp_vtbl;
    impl->ref = 1;
    if (instance_id) impl->instance_id = *instance_id;
    impl->result = result;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskCompletedEventArgs_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &impl->IBackgroundTaskCompletedEventArgs_iface;
    return S_OK;
}

/* =====================================================================
 * BackgroundTaskProgressEventArgs
 * ===================================================================== */
struct bg_progress_args
{
    IBackgroundTaskProgressEventArgs IBackgroundTaskProgressEventArgs_iface;
    IUnknown *ftm;
    LONG ref;
    GUID instance_id;
    UINT32 progress;
};

static inline struct bg_progress_args *prog_from_iface(IBackgroundTaskProgressEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct bg_progress_args, IBackgroundTaskProgressEventArgs_iface);
}

static HRESULT WINAPI prog_QueryInterface(IBackgroundTaskProgressEventArgs *iface, REFIID iid, void **out)
{
    struct bg_progress_args *impl = prog_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskProgressEventArgs))
    {
        *out = &impl->IBackgroundTaskProgressEventArgs_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI prog_AddRef(IBackgroundTaskProgressEventArgs *iface)
{
    return InterlockedIncrement(&prog_from_iface(iface)->ref);
}

static ULONG WINAPI prog_Release(IBackgroundTaskProgressEventArgs *iface)
{
    struct bg_progress_args *impl = prog_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI prog_GetIids(IBackgroundTaskProgressEventArgs *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IBackgroundTaskProgressEventArgs };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI prog_GetRuntimeClassName(IBackgroundTaskProgressEventArgs *iface, HSTRING *name)
{
    return biwinrt_create_hstring(
            RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskProgressEventArgs, name);
}

static HRESULT WINAPI prog_GetTrustLevel(IBackgroundTaskProgressEventArgs *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI prog_get_InstanceId(IBackgroundTaskProgressEventArgs *iface, GUID *value)
{
    if (!value) return E_INVALIDARG;
    *value = prog_from_iface(iface)->instance_id;
    return S_OK;
}

static HRESULT WINAPI prog_get_Progress(IBackgroundTaskProgressEventArgs *iface, UINT32 *value)
{
    if (!value) return E_INVALIDARG;
    *value = prog_from_iface(iface)->progress;
    return S_OK;
}

static const IBackgroundTaskProgressEventArgsVtbl prog_vtbl =
{
    prog_QueryInterface,
    prog_AddRef,
    prog_Release,
    prog_GetIids,
    prog_GetRuntimeClassName,
    prog_GetTrustLevel,
    prog_get_InstanceId,
    prog_get_Progress,
};

HRESULT biwinrt_progress_args_create(const GUID *instance_id, UINT32 progress,
        IBackgroundTaskProgressEventArgs **out)
{
    struct bg_progress_args *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTaskProgressEventArgs_iface.lpVtbl = &prog_vtbl;
    impl->ref = 1;
    if (instance_id) impl->instance_id = *instance_id;
    impl->progress = progress;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskProgressEventArgs_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &impl->IBackgroundTaskProgressEventArgs_iface;
    return S_OK;
}

/* =====================================================================
 * BackgroundTaskRegistrationGroup
 * ===================================================================== */
static inline struct bg_task_reg_group *grp_from_iface(IBackgroundTaskRegistrationGroup *iface)
{
    return CONTAINING_RECORD(iface, struct bg_task_reg_group, IBackgroundTaskRegistrationGroup_iface);
}

static HRESULT WINAPI grp_QueryInterface(IBackgroundTaskRegistrationGroup *iface, REFIID iid, void **out)
{
    struct bg_task_reg_group *impl = grp_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskRegistrationGroup))
    {
        *out = &impl->IBackgroundTaskRegistrationGroup_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI grp_AddRef(IBackgroundTaskRegistrationGroup *iface)
{
    return InterlockedIncrement(&grp_from_iface(iface)->ref);
}

static ULONG WINAPI grp_Release(IBackgroundTaskRegistrationGroup *iface)
{
    struct bg_task_reg_group *impl = grp_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        AcquireSRWLockExclusive(&registry_lock);
        if (impl->in_global_list)
        {
            list_remove(&impl->global_entry);
            impl->in_global_list = FALSE;
        }
        ReleaseSRWLockExclusive(&registry_lock);

        free_handler_list(&impl->activated_handlers);
        WindowsDeleteString(impl->id);
        WindowsDeleteString(impl->name);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI grp_GetIids(IBackgroundTaskRegistrationGroup *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IBackgroundTaskRegistrationGroup };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI grp_GetRuntimeClassName(IBackgroundTaskRegistrationGroup *iface, HSTRING *name)
{
    return biwinrt_create_hstring(
            RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistrationGroup, name);
}

static HRESULT WINAPI grp_GetTrustLevel(IBackgroundTaskRegistrationGroup *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI grp_get_Id(IBackgroundTaskRegistrationGroup *iface, HSTRING *value)
{
    return biwinrt_dup_hstring(grp_from_iface(iface)->id, value);
}

static HRESULT WINAPI grp_get_Name(IBackgroundTaskRegistrationGroup *iface, HSTRING *value)
{
    return biwinrt_dup_hstring(grp_from_iface(iface)->name, value);
}

static HRESULT WINAPI grp_add_BackgroundActivated(IBackgroundTaskRegistrationGroup *iface,
        ITypedEventHandler_BackgroundTaskRegistrationGroup_BackgroundActivatedEventArgs *handler,
        EventRegistrationToken *token)
{
    struct bg_task_reg_group *impl = grp_from_iface(iface);

    TRACE("iface %p, handler %p, token %p.\n", iface, handler, token);
    return add_handler(&impl->lock, &impl->activated_handlers, (IUnknown *)handler, token);
}

static HRESULT WINAPI grp_remove_BackgroundActivated(IBackgroundTaskRegistrationGroup *iface,
        EventRegistrationToken token)
{
    struct bg_task_reg_group *impl = grp_from_iface(iface);

    TRACE("iface %p, token %I64d.\n", iface, token.value);
    return remove_handler(&impl->lock, &impl->activated_handlers, token);
}

static HRESULT WINAPI grp_get_AllTasks(IBackgroundTaskRegistrationGroup *iface,
        IMapView_GUID_BackgroundTaskRegistration **value)
{
    struct bg_task_reg_group *impl = grp_from_iface(iface);
    struct biwinrt_guid_map_entry *entries = NULL;
    struct task_reg_entry *cur;
    UINT32 count = 0, cap = 0, k;
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared(&registry_lock);
    LIST_FOR_EACH_ENTRY(cur, &registered_tasks, struct task_reg_entry, entry)
    {
        if (cur->reg->task_group)
        {
            HSTRING grp_id = NULL;
            INT32 cmp = -1;
            if (SUCCEEDED(IBackgroundTaskRegistrationGroup_get_Id(cur->reg->task_group, &grp_id)))
            {
                if (SUCCEEDED(WindowsCompareStringOrdinal(grp_id, impl->id, &cmp)) && cmp == 0)
                    cap++;
                WindowsDeleteString(grp_id);
            }
        }
    }

    if (cap)
    {
        entries = calloc(cap, sizeof(*entries));
        if (!entries)
        {
            ReleaseSRWLockShared(&registry_lock);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(cur, &registered_tasks, struct task_reg_entry, entry)
        {
            if (cur->reg->task_group && count < cap)
            {
                HSTRING grp_id = NULL;
                INT32 cmp = -1;
                if (SUCCEEDED(IBackgroundTaskRegistrationGroup_get_Id(cur->reg->task_group, &grp_id)))
                {
                    if (SUCCEEDED(WindowsCompareStringOrdinal(grp_id, impl->id, &cmp)) && cmp == 0)
                    {
                        entries[count].key = cur->task_id;
                        entries[count].value = &cur->reg->IBackgroundTaskRegistration_iface;
                        IBackgroundTaskRegistration_AddRef(entries[count].value);
                        count++;
                    }
                    WindowsDeleteString(grp_id);
                }
            }
        }
    }
    ReleaseSRWLockShared(&registry_lock);

    hr = biwinrt_guid_map_view_create(&IID_IMapView_GUID_BackgroundTaskRegistration,
            &IID_IIterable_IKeyValuePair_GUID_BackgroundTaskRegistration,
            &IID_IIterator_IKeyValuePair_GUID_BackgroundTaskRegistration,
            &IID_IKeyValuePair_GUID_BackgroundTaskRegistration,
            entries, count, (void **)value);

    for (k = 0; k < count; k++)
        IBackgroundTaskRegistration_Release(entries[k].value);
    free(entries);

    return hr;
}

static const IBackgroundTaskRegistrationGroupVtbl grp_vtbl =
{
    grp_QueryInterface,
    grp_AddRef,
    grp_Release,
    grp_GetIids,
    grp_GetRuntimeClassName,
    grp_GetTrustLevel,
    grp_get_Id,
    grp_get_Name,
    grp_add_BackgroundActivated,
    grp_remove_BackgroundActivated,
    grp_get_AllTasks,
};

static HRESULT create_registration_group(HSTRING id, HSTRING name,
        IBackgroundTaskRegistrationGroup **group)
{
    struct bg_task_reg_group *impl;
    HRESULT hr;

    if (!group) return E_INVALIDARG;
    *group = NULL;
    if (!id || WindowsIsStringEmpty(id)) return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTaskRegistrationGroup_iface.lpVtbl = &grp_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->activated_handlers);

    hr = biwinrt_dup_hstring(id, &impl->id);
    if (SUCCEEDED(hr) && name)
        hr = biwinrt_dup_hstring(name, &impl->name);
    if (FAILED(hr))
    {
        WindowsDeleteString(impl->id);
        WindowsDeleteString(impl->name);
        free(impl);
        return hr;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskRegistrationGroup_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    AcquireSRWLockExclusive(&registry_lock);
    list_add_tail(&live_groups, &impl->global_entry);
    impl->in_global_list = TRUE;
    ReleaseSRWLockExclusive(&registry_lock);

    *group = &impl->IBackgroundTaskRegistrationGroup_iface;
    return S_OK;
}

struct grp_factory
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTaskRegistrationGroupFactory IBackgroundTaskRegistrationGroupFactory_iface;
    LONG ref;
};

static inline struct grp_factory *grpf_from_act(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct grp_factory, IActivationFactory_iface);
}

static HRESULT WINAPI grpf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct grp_factory *impl = grpf_from_act(iface);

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
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistrationGroupFactory))
    {
        *out = &impl->IBackgroundTaskRegistrationGroupFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI grpf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&grpf_from_act(iface)->ref);
}

static ULONG WINAPI grpf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&grpf_from_act(iface)->ref);
}

static HRESULT WINAPI grpf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_IBackgroundTaskRegistrationGroupFactory };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI grpf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI grpf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI grpf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl grpf_act_vtbl =
{
    grpf_QueryInterface,
    grpf_AddRef,
    grpf_Release,
    grpf_GetIids,
    grpf_GetRuntimeClassName,
    grpf_GetTrustLevel,
    grpf_ActivateInstance,
};

DEFINE_IINSPECTABLE(grpf_typed, IBackgroundTaskRegistrationGroupFactory, struct grp_factory, IActivationFactory_iface)

static HRESULT WINAPI grpf_typed_Create(IBackgroundTaskRegistrationGroupFactory *iface,
        HSTRING id, IBackgroundTaskRegistrationGroup **group)
{
    TRACE("iface %p, id %s, group %p.\n", iface, debugstr_hstring(id), group);
    return create_registration_group(id, NULL, group);
}

static HRESULT WINAPI grpf_typed_CreateWithName(IBackgroundTaskRegistrationGroupFactory *iface,
        HSTRING id, HSTRING name, IBackgroundTaskRegistrationGroup **group)
{
    TRACE("iface %p, id %s, name %s, group %p.\n", iface, debugstr_hstring(id), debugstr_hstring(name), group);
    return create_registration_group(id, name, group);
}

static const IBackgroundTaskRegistrationGroupFactoryVtbl grpf_typed_vtbl =
{
    grpf_typed_QueryInterface,
    grpf_typed_AddRef,
    grpf_typed_Release,
    grpf_typed_GetIids,
    grpf_typed_GetRuntimeClassName,
    grpf_typed_GetTrustLevel,
    grpf_typed_Create,
    grpf_typed_CreateWithName,
};

static struct grp_factory group_factory_obj =
{
    { &grpf_act_vtbl },
    { &grpf_typed_vtbl },
    1,
};

IActivationFactory *background_task_registration_group_factory = &group_factory_obj.IActivationFactory_iface;

/* =====================================================================
 * BackgroundTaskRegistration (1..4) & Statics (1..2)
 * ===================================================================== */
static inline struct bg_task_registration *reg_from_iface(IBackgroundTaskRegistration *iface)
{
    return CONTAINING_RECORD(iface, struct bg_task_registration, IBackgroundTaskRegistration_iface);
}

static HRESULT WINAPI reg_QueryInterface(IBackgroundTaskRegistration *iface, REFIID iid, void **out)
{
    struct bg_task_registration *impl = reg_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskRegistration))
    {
        *out = &impl->IBackgroundTaskRegistration_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistration2))
    {
        *out = &impl->IBackgroundTaskRegistration2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistration3))
    {
        *out = &impl->IBackgroundTaskRegistration3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistration4))
    {
        *out = &impl->IBackgroundTaskRegistration4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI reg_AddRef(IBackgroundTaskRegistration *iface)
{
    return InterlockedIncrement(&reg_from_iface(iface)->ref);
}

static ULONG WINAPI reg_Release(IBackgroundTaskRegistration *iface)
{
    struct bg_task_registration *impl = reg_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        free_handler_list(&impl->progress_handlers);
        free_handler_list(&impl->completed_handlers);
        WindowsDeleteString(impl->name);
        if (impl->trigger) IBackgroundTrigger_Release(impl->trigger);
        if (impl->task_group) IBackgroundTaskRegistrationGroup_Release(impl->task_group);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI reg_GetIids(IBackgroundTaskRegistration *iface, ULONG *count, IID **iids)
{
    const IID list[4] =
    {
        IID_IBackgroundTaskRegistration,
        IID_IBackgroundTaskRegistration2,
        IID_IBackgroundTaskRegistration3,
        IID_IBackgroundTaskRegistration4,
    };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI reg_GetRuntimeClassName(IBackgroundTaskRegistration *iface, HSTRING *name)
{
    return biwinrt_create_hstring(
            RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskRegistration, name);
}

static HRESULT WINAPI reg_GetTrustLevel(IBackgroundTaskRegistration *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI reg_get_TaskId(IBackgroundTaskRegistration *iface, GUID *value)
{
    if (!value) return E_INVALIDARG;
    *value = reg_from_iface(iface)->task_id;
    return S_OK;
}

static HRESULT WINAPI reg_get_Name(IBackgroundTaskRegistration *iface, HSTRING *value)
{
    return biwinrt_dup_hstring(reg_from_iface(iface)->name, value);
}

static HRESULT WINAPI reg_add_Progress(IBackgroundTaskRegistration *iface,
        IBackgroundTaskProgressEventHandler *handler, EventRegistrationToken *cookie)
{
    struct bg_task_registration *impl = reg_from_iface(iface);

    TRACE("iface %p, handler %p, cookie %p.\n", iface, handler, cookie);
    return add_handler(&impl->lock, &impl->progress_handlers, (IUnknown *)handler, cookie);
}

static HRESULT WINAPI reg_remove_Progress(IBackgroundTaskRegistration *iface,
        EventRegistrationToken cookie)
{
    struct bg_task_registration *impl = reg_from_iface(iface);

    TRACE("iface %p, cookie %I64d.\n", iface, cookie.value);
    return remove_handler(&impl->lock, &impl->progress_handlers, cookie);
}

static HRESULT WINAPI reg_add_Completed(IBackgroundTaskRegistration *iface,
        IBackgroundTaskCompletedEventHandler *handler, EventRegistrationToken *cookie)
{
    struct bg_task_registration *impl = reg_from_iface(iface);

    TRACE("iface %p, handler %p, cookie %p.\n", iface, handler, cookie);
    return add_handler(&impl->lock, &impl->completed_handlers, (IUnknown *)handler, cookie);
}

static HRESULT WINAPI reg_remove_Completed(IBackgroundTaskRegistration *iface,
        EventRegistrationToken cookie)
{
    struct bg_task_registration *impl = reg_from_iface(iface);

    TRACE("iface %p, cookie %I64d.\n", iface, cookie.value);
    return remove_handler(&impl->lock, &impl->completed_handlers, cookie);
}

static HRESULT WINAPI reg_Unregister(IBackgroundTaskRegistration *iface, boolean cancel_task)
{
    struct bg_task_registration *impl = reg_from_iface(iface);
    struct task_reg_entry *cur, *next;
    struct bg_task_registration *to_release = NULL;

    TRACE("iface %p, cancel_task %d.\n", iface, cancel_task);

    AcquireSRWLockExclusive(&registry_lock);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &registered_tasks, struct task_reg_entry, entry)
    {
        if (IsEqualGUID(&cur->task_id, &impl->task_id))
        {
            list_remove(&cur->entry);
            to_release = cur->reg;
            free(cur);
            break;
        }
    }
    ReleaseSRWLockExclusive(&registry_lock);

    if (to_release)
        IBackgroundTaskRegistration_Release(&to_release->IBackgroundTaskRegistration_iface);

    return S_OK;
}

static const IBackgroundTaskRegistrationVtbl reg_vtbl =
{
    reg_QueryInterface,
    reg_AddRef,
    reg_Release,
    reg_GetIids,
    reg_GetRuntimeClassName,
    reg_GetTrustLevel,
    reg_get_TaskId,
    reg_get_Name,
    reg_add_Progress,
    reg_remove_Progress,
    reg_add_Completed,
    reg_remove_Completed,
    reg_Unregister,
};

DEFINE_IINSPECTABLE(reg2, IBackgroundTaskRegistration2, struct bg_task_registration, IBackgroundTaskRegistration_iface)

static HRESULT WINAPI reg2_get_Trigger(IBackgroundTaskRegistration2 *iface, IBackgroundTrigger **value)
{
    struct bg_task_registration *impl = impl_from_IBackgroundTaskRegistration2(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->trigger;
    if (*value) IBackgroundTrigger_AddRef(*value);
    return S_OK;
}

static const IBackgroundTaskRegistration2Vtbl reg2_vtbl =
{
    reg2_QueryInterface,
    reg2_AddRef,
    reg2_Release,
    reg2_GetIids,
    reg2_GetRuntimeClassName,
    reg2_GetTrustLevel,
    reg2_get_Trigger,
};

DEFINE_IINSPECTABLE(reg3, IBackgroundTaskRegistration3, struct bg_task_registration, IBackgroundTaskRegistration_iface)

static HRESULT WINAPI reg3_get_TaskGroup(IBackgroundTaskRegistration3 *iface,
        IBackgroundTaskRegistrationGroup **value)
{
    struct bg_task_registration *impl = impl_from_IBackgroundTaskRegistration3(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->task_group;
    if (*value) IBackgroundTaskRegistrationGroup_AddRef(*value);
    return S_OK;
}

static const IBackgroundTaskRegistration3Vtbl reg3_vtbl =
{
    reg3_QueryInterface,
    reg3_AddRef,
    reg3_Release,
    reg3_GetIids,
    reg3_GetRuntimeClassName,
    reg3_GetTrustLevel,
    reg3_get_TaskGroup,
};

DEFINE_IINSPECTABLE(reg4, IBackgroundTaskRegistration4, struct bg_task_registration, IBackgroundTaskRegistration_iface)

static HRESULT WINAPI reg4_get_TaskLastThrottledInStandbyTimestamp(IBackgroundTaskRegistration4 *iface,
        DateTime *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    value->UniversalTime = 0;
    return S_OK;
}

static HRESULT WINAPI reg4_get_AppEnergyUsePredictionContribution(IBackgroundTaskRegistration4 *iface,
        DOUBLE *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = 0.0;
    return S_OK;
}

static const IBackgroundTaskRegistration4Vtbl reg4_vtbl =
{
    reg4_QueryInterface,
    reg4_AddRef,
    reg4_Release,
    reg4_GetIids,
    reg4_GetRuntimeClassName,
    reg4_GetTrustLevel,
    reg4_get_TaskLastThrottledInStandbyTimestamp,
    reg4_get_AppEnergyUsePredictionContribution,
};

static HRESULT create_and_register_task(HSTRING name, IBackgroundTrigger *trigger,
        IBackgroundTaskRegistrationGroup *task_group, IBackgroundTaskRegistration **out)
{
    struct bg_task_registration *impl;
    struct task_reg_entry *node;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!name || WindowsIsStringEmpty(name) || !trigger)
        return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    if (!(node = calloc(1, sizeof(*node))))
    {
        free(impl);
        return E_OUTOFMEMORY;
    }

    impl->IBackgroundTaskRegistration_iface.lpVtbl = &reg_vtbl;
    impl->IBackgroundTaskRegistration2_iface.lpVtbl = &reg2_vtbl;
    impl->IBackgroundTaskRegistration3_iface.lpVtbl = &reg3_vtbl;
    impl->IBackgroundTaskRegistration4_iface.lpVtbl = &reg4_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->progress_handlers);
    list_init(&impl->completed_handlers);

    hr = CoCreateGuid(&impl->task_id);
    if (SUCCEEDED(hr))
        hr = biwinrt_dup_hstring(name, &impl->name);
    if (FAILED(hr))
    {
        WindowsDeleteString(impl->name);
        free(node);
        free(impl);
        return hr;
    }

    impl->trigger = trigger;
    IBackgroundTrigger_AddRef(trigger);
    impl->task_group = task_group;
    if (task_group) IBackgroundTaskRegistrationGroup_AddRef(task_group);

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskRegistration_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    node->task_id = impl->task_id;
    node->reg = impl;
    /* Table holds one reference until Unregister() */
    InterlockedIncrement(&impl->ref);

    AcquireSRWLockExclusive(&registry_lock);
    list_add_tail(&registered_tasks, &node->entry);
    ReleaseSRWLockExclusive(&registry_lock);

    *out = &impl->IBackgroundTaskRegistration_iface;
    return S_OK;
}

struct reg_statics
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTaskRegistrationStatics IBackgroundTaskRegistrationStatics_iface;
    IBackgroundTaskRegistrationStatics2 IBackgroundTaskRegistrationStatics2_iface;
    LONG ref;
};

static inline struct reg_statics *regs_from_act(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct reg_statics, IActivationFactory_iface);
}

static HRESULT WINAPI regs_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct reg_statics *impl = regs_from_act(iface);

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
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistrationStatics))
    {
        *out = &impl->IBackgroundTaskRegistrationStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskRegistrationStatics2))
    {
        *out = &impl->IBackgroundTaskRegistrationStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI regs_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&regs_from_act(iface)->ref);
}

static ULONG WINAPI regs_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&regs_from_act(iface)->ref);
}

static HRESULT WINAPI regs_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[3] =
    {
        IID_IActivationFactory,
        IID_IBackgroundTaskRegistrationStatics,
        IID_IBackgroundTaskRegistrationStatics2,
    };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI regs_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI regs_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI regs_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl regs_act_vtbl =
{
    regs_QueryInterface,
    regs_AddRef,
    regs_Release,
    regs_GetIids,
    regs_GetRuntimeClassName,
    regs_GetTrustLevel,
    regs_ActivateInstance,
};

DEFINE_IINSPECTABLE(regs1, IBackgroundTaskRegistrationStatics, struct reg_statics, IActivationFactory_iface)

static HRESULT WINAPI regs1_get_AllTasks(IBackgroundTaskRegistrationStatics *iface,
        IMapView_GUID_IBackgroundTaskRegistration **tasks)
{
    struct biwinrt_guid_map_entry *entries = NULL;
    struct task_reg_entry *cur;
    UINT32 count = 0, cap = 0, k;
    HRESULT hr;

    TRACE("iface %p, tasks %p.\n", iface, tasks);

    if (!tasks) return E_INVALIDARG;
    *tasks = NULL;

    AcquireSRWLockShared(&registry_lock);
    LIST_FOR_EACH_ENTRY(cur, &registered_tasks, struct task_reg_entry, entry)
        cap++;

    if (cap)
    {
        entries = calloc(cap, sizeof(*entries));
        if (!entries)
        {
            ReleaseSRWLockShared(&registry_lock);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(cur, &registered_tasks, struct task_reg_entry, entry)
        {
            if (count < cap)
            {
                entries[count].key = cur->task_id;
                entries[count].value = &cur->reg->IBackgroundTaskRegistration_iface;
                IBackgroundTaskRegistration_AddRef(entries[count].value);
                count++;
            }
        }
    }
    ReleaseSRWLockShared(&registry_lock);

    hr = biwinrt_guid_map_view_create(&IID_IMapView_GUID_IBackgroundTaskRegistration,
            &IID_IIterable_IKeyValuePair_GUID_IBackgroundTaskRegistration,
            &IID_IIterator_IKeyValuePair_GUID_IBackgroundTaskRegistration,
            &IID_IKeyValuePair_GUID_IBackgroundTaskRegistration,
            entries, count, (void **)tasks);

    for (k = 0; k < count; k++)
        IBackgroundTaskRegistration_Release(entries[k].value);
    free(entries);

    return hr;
}

static const IBackgroundTaskRegistrationStaticsVtbl regs1_vtbl =
{
    regs1_QueryInterface,
    regs1_AddRef,
    regs1_Release,
    regs1_GetIids,
    regs1_GetRuntimeClassName,
    regs1_GetTrustLevel,
    regs1_get_AllTasks,
};

DEFINE_IINSPECTABLE(regs2, IBackgroundTaskRegistrationStatics2, struct reg_statics, IActivationFactory_iface)

static HRESULT WINAPI regs2_get_AllTaskGroups(IBackgroundTaskRegistrationStatics2 *iface,
        IMapView_HSTRING_BackgroundTaskRegistrationGroup **value)
{
    struct biwinrt_hstring_map_entry *entries = NULL;
    struct bg_task_reg_group *grp;
    UINT32 count = 0, cap = 0, k;
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared(&registry_lock);
    LIST_FOR_EACH_ENTRY(grp, &live_groups, struct bg_task_reg_group, global_entry)
        cap++;

    if (cap)
    {
        entries = calloc(cap, sizeof(*entries));
        if (!entries)
        {
            ReleaseSRWLockShared(&registry_lock);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(grp, &live_groups, struct bg_task_reg_group, global_entry)
        {
            if (count < cap && try_addref_group(grp))
            {
                entries[count].key = grp->id;
                entries[count].value = &grp->IBackgroundTaskRegistrationGroup_iface;
                count++;
            }
        }
    }
    ReleaseSRWLockShared(&registry_lock);

    hr = biwinrt_hstring_map_view_create(entries, count, value);

    for (k = 0; k < count; k++)
        IBackgroundTaskRegistrationGroup_Release(entries[k].value);
    free(entries);

    return hr;
}

static HRESULT WINAPI regs2_GetTaskGroup(IBackgroundTaskRegistrationStatics2 *iface,
        HSTRING group_id, IBackgroundTaskRegistrationGroup **value)
{
    struct bg_task_reg_group *grp;
    INT32 cmp;

    TRACE("iface %p, group_id %s, value %p.\n", iface, debugstr_hstring(group_id), value);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!group_id || WindowsIsStringEmpty(group_id)) return E_INVALIDARG;

    AcquireSRWLockShared(&registry_lock);
    LIST_FOR_EACH_ENTRY(grp, &live_groups, struct bg_task_reg_group, global_entry)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(grp->id, group_id, &cmp)) && cmp == 0)
        {
            if (try_addref_group(grp))
            {
                *value = &grp->IBackgroundTaskRegistrationGroup_iface;
                break;
            }
        }
    }
    ReleaseSRWLockShared(&registry_lock);

    return S_OK;
}

static const IBackgroundTaskRegistrationStatics2Vtbl regs2_vtbl =
{
    regs2_QueryInterface,
    regs2_AddRef,
    regs2_Release,
    regs2_GetIids,
    regs2_GetRuntimeClassName,
    regs2_GetTrustLevel,
    regs2_get_AllTaskGroups,
    regs2_GetTaskGroup,
};

static struct reg_statics reg_statics_obj =
{
    { &regs_act_vtbl },
    { &regs1_vtbl },
    { &regs2_vtbl },
    1,
};

IActivationFactory *background_task_registration_factory = &reg_statics_obj.IActivationFactory_iface;

/* =====================================================================
 * BackgroundTaskBuilder (1..6) & Statics
 * ===================================================================== */
struct bg_task_builder
{
    IBackgroundTaskBuilder IBackgroundTaskBuilder_iface;
    IBackgroundTaskBuilder2 IBackgroundTaskBuilder2_iface;
    IBackgroundTaskBuilder3 IBackgroundTaskBuilder3_iface;
    IBackgroundTaskBuilder4 IBackgroundTaskBuilder4_iface;
    IBackgroundTaskBuilder5 IBackgroundTaskBuilder5_iface;
    IBackgroundTaskBuilder6 IBackgroundTaskBuilder6_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING name;
    HSTRING task_entry_point;
    GUID entry_point_clsid;
    BOOL has_entry_point_clsid;
    IBackgroundTrigger *trigger;
    IBackgroundCondition **conditions;
    UINT32 condition_count;
    UINT32 condition_cap;
    IBackgroundTaskRegistrationGroup *task_group;
    boolean cancel_on_condition_loss;
    boolean is_network_requested;
    boolean allow_running_in_standby;
};

static inline struct bg_task_builder *bld_from_iface(IBackgroundTaskBuilder *iface)
{
    return CONTAINING_RECORD(iface, struct bg_task_builder, IBackgroundTaskBuilder_iface);
}

static HRESULT WINAPI bld_QueryInterface(IBackgroundTaskBuilder *iface, REFIID iid, void **out)
{
    struct bg_task_builder *impl = bld_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTaskBuilder))
    {
        *out = &impl->IBackgroundTaskBuilder_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilder2))
    {
        *out = &impl->IBackgroundTaskBuilder2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilder3))
    {
        *out = &impl->IBackgroundTaskBuilder3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilder4))
    {
        *out = &impl->IBackgroundTaskBuilder4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilder5))
    {
        *out = &impl->IBackgroundTaskBuilder5_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilder6))
    {
        *out = &impl->IBackgroundTaskBuilder6_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bld_AddRef(IBackgroundTaskBuilder *iface)
{
    return InterlockedIncrement(&bld_from_iface(iface)->ref);
}

static ULONG WINAPI bld_Release(IBackgroundTaskBuilder *iface)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        UINT32 k;
        WindowsDeleteString(impl->name);
        WindowsDeleteString(impl->task_entry_point);
        if (impl->trigger) IBackgroundTrigger_Release(impl->trigger);
        for (k = 0; k < impl->condition_count; k++)
            IBackgroundCondition_Release(impl->conditions[k]);
        free(impl->conditions);
        if (impl->task_group) IBackgroundTaskRegistrationGroup_Release(impl->task_group);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI bld_GetIids(IBackgroundTaskBuilder *iface, ULONG *count, IID **iids)
{
    const IID list[6] =
    {
        IID_IBackgroundTaskBuilder,
        IID_IBackgroundTaskBuilder2,
        IID_IBackgroundTaskBuilder3,
        IID_IBackgroundTaskBuilder4,
        IID_IBackgroundTaskBuilder5,
        IID_IBackgroundTaskBuilder6,
    };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI bld_GetRuntimeClassName(IBackgroundTaskBuilder *iface, HSTRING *name)
{
    return biwinrt_create_hstring(
            RuntimeClass_Windows_ApplicationModel_Background_BackgroundTaskBuilder, name);
}

static HRESULT WINAPI bld_GetTrustLevel(IBackgroundTaskBuilder *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bld_put_TaskEntryPoint(IBackgroundTaskBuilder *iface, HSTRING value)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    HSTRING copy = NULL, old;
    HRESULT hr;

    TRACE("iface %p, value %s.\n", iface, debugstr_hstring(value));
    hr = biwinrt_dup_hstring(value, &copy);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    old = impl->task_entry_point;
    impl->task_entry_point = copy;
    ReleaseSRWLockExclusive(&impl->lock);

    WindowsDeleteString(old);
    return S_OK;
}

static HRESULT WINAPI bld_get_TaskEntryPoint(IBackgroundTaskBuilder *iface, HSTRING *value)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = biwinrt_dup_hstring(impl->task_entry_point, value);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI bld_SetTrigger(IBackgroundTaskBuilder *iface, IBackgroundTrigger *trigger)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    IBackgroundTrigger *old;

    TRACE("iface %p, trigger %p.\n", iface, trigger);
    if (!trigger) return E_INVALIDARG;

    IBackgroundTrigger_AddRef(trigger);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->trigger;
    impl->trigger = trigger;
    ReleaseSRWLockExclusive(&impl->lock);

    if (old) IBackgroundTrigger_Release(old);
    return S_OK;
}

static HRESULT WINAPI bld_AddCondition(IBackgroundTaskBuilder *iface, IBackgroundCondition *condition)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    IBackgroundCondition **new_arr;
    UINT32 new_cap;

    TRACE("iface %p, condition %p.\n", iface, condition);
    if (!condition) return E_INVALIDARG;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->condition_count == impl->condition_cap)
    {
        new_cap = impl->condition_cap ? impl->condition_cap * 2 : 4;
        new_arr = realloc(impl->conditions, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            ReleaseSRWLockExclusive(&impl->lock);
            return E_OUTOFMEMORY;
        }
        impl->conditions = new_arr;
        impl->condition_cap = new_cap;
    }
    IBackgroundCondition_AddRef(condition);
    impl->conditions[impl->condition_count++] = condition;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld_put_Name(IBackgroundTaskBuilder *iface, HSTRING value)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    HSTRING copy = NULL, old;
    HRESULT hr;

    TRACE("iface %p, value %s.\n", iface, debugstr_hstring(value));
    hr = biwinrt_dup_hstring(value, &copy);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    old = impl->name;
    impl->name = copy;
    ReleaseSRWLockExclusive(&impl->lock);

    WindowsDeleteString(old);
    return S_OK;
}

static HRESULT WINAPI bld_get_Name(IBackgroundTaskBuilder *iface, HSTRING *value)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = biwinrt_dup_hstring(impl->name, value);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI bld_Register(IBackgroundTaskBuilder *iface, IBackgroundTaskRegistration **task)
{
    struct bg_task_builder *impl = bld_from_iface(iface);
    HSTRING name = NULL;
    IBackgroundTrigger *trigger = NULL;
    IBackgroundTaskRegistrationGroup *group = NULL;
    HRESULT hr;

    TRACE("iface %p, task %p.\n", iface, task);

    if (!task) return E_INVALIDARG;
    *task = NULL;

    AcquireSRWLockShared(&impl->lock);
    biwinrt_dup_hstring(impl->name, &name);
    trigger = impl->trigger;
    if (trigger) IBackgroundTrigger_AddRef(trigger);
    group = impl->task_group;
    if (group) IBackgroundTaskRegistrationGroup_AddRef(group);
    ReleaseSRWLockShared(&impl->lock);

    hr = create_and_register_task(name, trigger, group, task);

    WindowsDeleteString(name);
    if (trigger) IBackgroundTrigger_Release(trigger);
    if (group) IBackgroundTaskRegistrationGroup_Release(group);
    return hr;
}

static const IBackgroundTaskBuilderVtbl bld_vtbl =
{
    bld_QueryInterface,
    bld_AddRef,
    bld_Release,
    bld_GetIids,
    bld_GetRuntimeClassName,
    bld_GetTrustLevel,
    bld_put_TaskEntryPoint,
    bld_get_TaskEntryPoint,
    bld_SetTrigger,
    bld_AddCondition,
    bld_put_Name,
    bld_get_Name,
    bld_Register,
};

DEFINE_IINSPECTABLE(bld2, IBackgroundTaskBuilder2, struct bg_task_builder, IBackgroundTaskBuilder_iface)

static HRESULT WINAPI bld2_put_CancelOnConditionLoss(IBackgroundTaskBuilder2 *iface, boolean value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder2(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->cancel_on_condition_loss = !!value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld2_get_CancelOnConditionLoss(IBackgroundTaskBuilder2 *iface, boolean *value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder2(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->cancel_on_condition_loss;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const IBackgroundTaskBuilder2Vtbl bld2_vtbl =
{
    bld2_QueryInterface,
    bld2_AddRef,
    bld2_Release,
    bld2_GetIids,
    bld2_GetRuntimeClassName,
    bld2_GetTrustLevel,
    bld2_put_CancelOnConditionLoss,
    bld2_get_CancelOnConditionLoss,
};

DEFINE_IINSPECTABLE(bld3, IBackgroundTaskBuilder3, struct bg_task_builder, IBackgroundTaskBuilder_iface)

static HRESULT WINAPI bld3_put_IsNetworkRequested(IBackgroundTaskBuilder3 *iface, boolean value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder3(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->is_network_requested = !!value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld3_get_IsNetworkRequested(IBackgroundTaskBuilder3 *iface, boolean *value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder3(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->is_network_requested;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const IBackgroundTaskBuilder3Vtbl bld3_vtbl =
{
    bld3_QueryInterface,
    bld3_AddRef,
    bld3_Release,
    bld3_GetIids,
    bld3_GetRuntimeClassName,
    bld3_GetTrustLevel,
    bld3_put_IsNetworkRequested,
    bld3_get_IsNetworkRequested,
};

DEFINE_IINSPECTABLE(bld4, IBackgroundTaskBuilder4, struct bg_task_builder, IBackgroundTaskBuilder_iface)

static HRESULT WINAPI bld4_get_TaskGroup(IBackgroundTaskBuilder4 *iface,
        IBackgroundTaskRegistrationGroup **value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder4(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->task_group;
    if (*value) IBackgroundTaskRegistrationGroup_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld4_put_TaskGroup(IBackgroundTaskBuilder4 *iface,
        IBackgroundTaskRegistrationGroup *value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder4(iface);
    IBackgroundTaskRegistrationGroup *old;

    if (value) IBackgroundTaskRegistrationGroup_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->task_group;
    impl->task_group = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IBackgroundTaskRegistrationGroup_Release(old);
    return S_OK;
}

static const IBackgroundTaskBuilder4Vtbl bld4_vtbl =
{
    bld4_QueryInterface,
    bld4_AddRef,
    bld4_Release,
    bld4_GetIids,
    bld4_GetRuntimeClassName,
    bld4_GetTrustLevel,
    bld4_get_TaskGroup,
    bld4_put_TaskGroup,
};

DEFINE_IINSPECTABLE(bld5, IBackgroundTaskBuilder5, struct bg_task_builder, IBackgroundTaskBuilder_iface)

static HRESULT WINAPI bld5_SetTaskEntryPointClsid(IBackgroundTaskBuilder5 *iface, GUID task_entry_point)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder5(iface);

    TRACE("iface %p, task_entry_point %s.\n", iface, debugstr_guid(&task_entry_point));

    AcquireSRWLockExclusive(&impl->lock);
    impl->entry_point_clsid = task_entry_point;
    impl->has_entry_point_clsid = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IBackgroundTaskBuilder5Vtbl bld5_vtbl =
{
    bld5_QueryInterface,
    bld5_AddRef,
    bld5_Release,
    bld5_GetIids,
    bld5_GetRuntimeClassName,
    bld5_GetTrustLevel,
    bld5_SetTaskEntryPointClsid,
};

DEFINE_IINSPECTABLE(bld6, IBackgroundTaskBuilder6, struct bg_task_builder, IBackgroundTaskBuilder_iface)

static HRESULT WINAPI bld6_get_AllowRunningTaskInStandby(IBackgroundTaskBuilder6 *iface, boolean *value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder6(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->allow_running_in_standby;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld6_put_AllowRunningTaskInStandby(IBackgroundTaskBuilder6 *iface, boolean value)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder6(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->allow_running_in_standby = !!value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld6_Validate(IBackgroundTaskBuilder6 *iface, boolean *result)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder6(iface);

    if (!result) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *result = (impl->trigger != NULL && impl->name != NULL && !WindowsIsStringEmpty(impl->name))
            ? TRUE : FALSE;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bld6_Register(IBackgroundTaskBuilder6 *iface, HSTRING task_name,
        IBackgroundTaskRegistration **result)
{
    struct bg_task_builder *impl = impl_from_IBackgroundTaskBuilder6(iface);
    HSTRING copy = NULL, old = NULL;
    IBackgroundTrigger *trigger = NULL;
    IBackgroundTaskRegistrationGroup *group = NULL;
    HRESULT hr;

    TRACE("iface %p, task_name %s, result %p.\n", iface, debugstr_hstring(task_name), result);

    if (!result) return E_INVALIDARG;
    *result = NULL;

    if (!task_name || WindowsIsStringEmpty(task_name))
        return E_INVALIDARG;

    hr = biwinrt_dup_hstring(task_name, &copy);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    old = impl->name;
    impl->name = copy;
    trigger = impl->trigger;
    if (trigger) IBackgroundTrigger_AddRef(trigger);
    group = impl->task_group;
    if (group) IBackgroundTaskRegistrationGroup_AddRef(group);
    ReleaseSRWLockExclusive(&impl->lock);

    WindowsDeleteString(old);

    hr = create_and_register_task(task_name, trigger, group, result);

    if (trigger) IBackgroundTrigger_Release(trigger);
    if (group) IBackgroundTaskRegistrationGroup_Release(group);
    return hr;
}

static const IBackgroundTaskBuilder6Vtbl bld6_vtbl =
{
    bld6_QueryInterface,
    bld6_AddRef,
    bld6_Release,
    bld6_GetIids,
    bld6_GetRuntimeClassName,
    bld6_GetTrustLevel,
    bld6_get_AllowRunningTaskInStandby,
    bld6_put_AllowRunningTaskInStandby,
    bld6_Validate,
    bld6_Register,
};

struct bld_factory
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTaskBuilderStatics IBackgroundTaskBuilderStatics_iface;
    LONG ref;
};

static inline struct bld_factory *bldf_from_act(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct bld_factory, IActivationFactory_iface);
}

static HRESULT WINAPI bldf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct bld_factory *impl = bldf_from_act(iface);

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
    if (IsEqualGUID(iid, &IID_IBackgroundTaskBuilderStatics))
    {
        *out = &impl->IBackgroundTaskBuilderStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bldf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&bldf_from_act(iface)->ref);
}

static ULONG WINAPI bldf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&bldf_from_act(iface)->ref);
}

static HRESULT WINAPI bldf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_IBackgroundTaskBuilderStatics };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI bldf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI bldf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bldf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct bg_task_builder *impl;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (!instance) return E_INVALIDARG;
    *instance = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTaskBuilder_iface.lpVtbl = &bld_vtbl;
    impl->IBackgroundTaskBuilder2_iface.lpVtbl = &bld2_vtbl;
    impl->IBackgroundTaskBuilder3_iface.lpVtbl = &bld3_vtbl;
    impl->IBackgroundTaskBuilder4_iface.lpVtbl = &bld4_vtbl;
    impl->IBackgroundTaskBuilder5_iface.lpVtbl = &bld5_vtbl;
    impl->IBackgroundTaskBuilder6_iface.lpVtbl = &bld6_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTaskBuilder_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *instance = (IInspectable *)&impl->IBackgroundTaskBuilder_iface;
    return S_OK;
}

static const IActivationFactoryVtbl bldf_act_vtbl =
{
    bldf_QueryInterface,
    bldf_AddRef,
    bldf_Release,
    bldf_GetIids,
    bldf_GetRuntimeClassName,
    bldf_GetTrustLevel,
    bldf_ActivateInstance,
};

DEFINE_IINSPECTABLE(bldf_statics, IBackgroundTaskBuilderStatics, struct bld_factory, IActivationFactory_iface)

static HRESULT WINAPI bldf_statics_get_IsRunningTaskInStandbySupported(
        IBackgroundTaskBuilderStatics *iface, boolean *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static const IBackgroundTaskBuilderStaticsVtbl bldf_statics_vtbl =
{
    bldf_statics_QueryInterface,
    bldf_statics_AddRef,
    bldf_statics_Release,
    bldf_statics_GetIids,
    bldf_statics_GetRuntimeClassName,
    bldf_statics_GetTrustLevel,
    bldf_statics_get_IsRunningTaskInStandbySupported,
};

static struct bld_factory builder_factory_obj =
{
    { &bldf_act_vtbl },
    { &bldf_statics_vtbl },
    1,
};

IActivationFactory *background_task_builder_factory = &builder_factory_obj.IActivationFactory_iface;

/* =====================================================================
 * Windows.ApplicationModel.Background.PushNotificationTrigger
 * ===================================================================== */
static const IID IID_IPushNotificationTriggerFactory_local =
    {0x6dd8ed1b, 0x458e, 0x4fc2, {0xbc, 0x2e, 0xd5, 0x66, 0x4f, 0x77, 0xed, 0x19}};

struct push_notification_trigger
{
    IBackgroundTrigger IBackgroundTrigger_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING app_id;
};

static inline struct push_notification_trigger *pnt_from_iface(IBackgroundTrigger *iface)
{
    return CONTAINING_RECORD(iface, struct push_notification_trigger, IBackgroundTrigger_iface);
}

static HRESULT WINAPI pnt_QueryInterface(IBackgroundTrigger *iface, REFIID iid, void **out)
{
    struct push_notification_trigger *impl = pnt_from_iface(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBackgroundTrigger))
    {
        *out = &impl->IBackgroundTrigger_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pnt_AddRef(IBackgroundTrigger *iface)
{
    return InterlockedIncrement(&pnt_from_iface(iface)->ref);
}

static ULONG WINAPI pnt_Release(IBackgroundTrigger *iface)
{
    struct push_notification_trigger *impl = pnt_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->app_id) WindowsDeleteString(impl->app_id);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI pnt_GetIids(IBackgroundTrigger *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IBackgroundTrigger };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI pnt_GetRuntimeClassName(IBackgroundTrigger *iface, HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.ApplicationModel.Background.PushNotificationTrigger", name);
}

static HRESULT WINAPI pnt_GetTrustLevel(IBackgroundTrigger *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const IBackgroundTriggerVtbl pnt_vtbl =
{
    pnt_QueryInterface,
    pnt_AddRef,
    pnt_Release,
    pnt_GetIids,
    pnt_GetRuntimeClassName,
    pnt_GetTrustLevel,
};

static HRESULT pnt_create(HSTRING app_id, IBackgroundTrigger **out)
{
    struct push_notification_trigger *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IBackgroundTrigger_iface.lpVtbl = &pnt_vtbl;
    impl->ref = 1;
    if (app_id && FAILED(hr = biwinrt_dup_hstring(app_id, &impl->app_id)))
    {
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IBackgroundTrigger_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &impl->IBackgroundTrigger_iface;
    return S_OK;
}

typedef struct IPushNotificationTriggerFactory_local IPushNotificationTriggerFactory_local;
typedef struct IPushNotificationTriggerFactory_localVtbl
{
    HRESULT (WINAPI *QueryInterface)(IPushNotificationTriggerFactory_local *, REFIID, void **);
    ULONG (WINAPI *AddRef)(IPushNotificationTriggerFactory_local *);
    ULONG (WINAPI *Release)(IPushNotificationTriggerFactory_local *);
    HRESULT (WINAPI *GetIids)(IPushNotificationTriggerFactory_local *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(IPushNotificationTriggerFactory_local *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(IPushNotificationTriggerFactory_local *, TrustLevel *);
    HRESULT (WINAPI *Create)(IPushNotificationTriggerFactory_local *, HSTRING, IBackgroundTrigger **);
} IPushNotificationTriggerFactory_localVtbl;

struct IPushNotificationTriggerFactory_local
{
    const IPushNotificationTriggerFactory_localVtbl *lpVtbl;
};

struct pnt_factory
{
    IActivationFactory IActivationFactory_iface;
    IPushNotificationTriggerFactory_local IPushNotificationTriggerFactory_iface;
    LONG ref;
};

static inline struct pnt_factory *pntf_from_act(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct pnt_factory, IActivationFactory_iface);
}

static HRESULT WINAPI pntf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct pnt_factory *impl = pntf_from_act(iface);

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
    if (IsEqualGUID(iid, &IID_IPushNotificationTriggerFactory_local))
    {
        *out = &impl->IPushNotificationTriggerFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pntf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&pntf_from_act(iface)->ref);
}

static ULONG WINAPI pntf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&pntf_from_act(iface)->ref);
}

static HRESULT WINAPI pntf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_IPushNotificationTriggerFactory_local };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI pntf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI pntf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pntf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    TRACE("iface %p, instance %p.\n", iface, instance);
    return pnt_create(NULL, (IBackgroundTrigger **)instance);
}

static const IActivationFactoryVtbl pntf_act_vtbl =
{
    pntf_QueryInterface,
    pntf_AddRef,
    pntf_Release,
    pntf_GetIids,
    pntf_GetRuntimeClassName,
    pntf_GetTrustLevel,
    pntf_ActivateInstance,
};

DEFINE_IINSPECTABLE_(pntf_create_if, IPushNotificationTriggerFactory_local, struct pnt_factory,
                     pntf_from_create, IPushNotificationTriggerFactory_iface, &impl->IActivationFactory_iface)

static HRESULT WINAPI pntf_create_Create(IPushNotificationTriggerFactory_local *iface,
        HSTRING app_id, IBackgroundTrigger **result)
{
    TRACE("iface %p, app_id %s, result %p.\n", iface, debugstr_hstring(app_id), result);
    return pnt_create(app_id, result);
}

static const IPushNotificationTriggerFactory_localVtbl pntf_create_vtbl =
{
    pntf_create_if_QueryInterface,
    pntf_create_if_AddRef,
    pntf_create_if_Release,
    pntf_create_if_GetIids,
    pntf_create_if_GetRuntimeClassName,
    pntf_create_if_GetTrustLevel,
    pntf_create_Create,
};

static struct pnt_factory pnt_factory_obj =
{
    { &pntf_act_vtbl },
    { &pntf_create_vtbl },
    1,
};

IActivationFactory *push_notification_trigger_factory = &pnt_factory_obj.IActivationFactory_iface;
