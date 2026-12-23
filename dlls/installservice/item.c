/*
 * Microsoft Store Install Service (InstallService.dll) - AppInstallItem, AppInstallStatus,
 * AppInstallManagerItemEventArgs, and GetEntitlementResult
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
#include "winhttp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

/* ============================================================================
 * AppInstallStatus
 * ============================================================================ */

struct app_install_status
{
    IAppInstallStatus IAppInstallStatus_iface;
    IAppInstallStatus2 IAppInstallStatus2_iface;
    IAppInstallStatus3 IAppInstallStatus3_iface;
    LONG ref;

    AppInstallState install_state;
    UINT64 download_size_in_bytes;
    UINT64 bytes_downloaded;
    DOUBLE percent_complete;
    HRESULT error_code;
    IUser *user;
    boolean ready_for_launch;
    boolean is_staged;
};

static inline struct app_install_status *impl_from_IAppInstallStatus(IAppInstallStatus *iface)
{
    return CONTAINING_RECORD(iface, struct app_install_status, IAppInstallStatus_iface);
}

static HRESULT WINAPI install_status_QueryInterface(IAppInstallStatus *iface, REFIID iid, void **out)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstallStatus))
    {
        *out = &impl->IAppInstallStatus_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallStatus2))
    {
        *out = &impl->IAppInstallStatus2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallStatus3))
    {
        *out = &impl->IAppInstallStatus3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI install_status_AddRef(IAppInstallStatus *iface)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI install_status_Release(IAppInstallStatus *iface)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->user) IUser_Release(impl->user);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI install_status_GetIids(IAppInstallStatus *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppInstallStatus, IID_IAppInstallStatus2, IID_IAppInstallStatus3 };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI install_status_GetRuntimeClassName(IAppInstallStatus *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallStatus,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallStatus),
                               class_name);
}

static HRESULT WINAPI install_status_GetTrustLevel(IAppInstallStatus *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI install_status_get_InstallState(IAppInstallStatus *iface, AppInstallState *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    if (!value) return E_POINTER;
    *value = impl->install_state;
    return S_OK;
}

static HRESULT WINAPI install_status_get_DownloadSizeInBytes(IAppInstallStatus *iface, UINT64 *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    if (!value) return E_POINTER;
    *value = impl->download_size_in_bytes;
    return S_OK;
}

static HRESULT WINAPI install_status_get_BytesDownloaded(IAppInstallStatus *iface, UINT64 *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    if (!value) return E_POINTER;
    *value = impl->bytes_downloaded;
    return S_OK;
}

static HRESULT WINAPI install_status_get_PercentComplete(IAppInstallStatus *iface, DOUBLE *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    if (!value) return E_POINTER;
    *value = impl->percent_complete;
    return S_OK;
}

static HRESULT WINAPI install_status_get_ErrorCode(IAppInstallStatus *iface, HRESULT *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus(iface);
    if (!value) return E_POINTER;
    *value = impl->error_code;
    return S_OK;
}

static const IAppInstallStatusVtbl install_status_vtbl =
{
    install_status_QueryInterface,
    install_status_AddRef,
    install_status_Release,
    install_status_GetIids,
    install_status_GetRuntimeClassName,
    install_status_GetTrustLevel,
    install_status_get_InstallState,
    install_status_get_DownloadSizeInBytes,
    install_status_get_BytesDownloaded,
    install_status_get_PercentComplete,
    install_status_get_ErrorCode,
};

DEFINE_IINSPECTABLE(install_status2, IAppInstallStatus2, struct app_install_status, IAppInstallStatus_iface)

static HRESULT WINAPI install_status2_get_User(IAppInstallStatus2 *iface, IUser **value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus2(iface);
    if (!value) return E_POINTER;
    *value = impl->user;
    if (*value) IUser_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI install_status2_get_ReadyForLaunch(IAppInstallStatus2 *iface, boolean *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus2(iface);
    if (!value) return E_POINTER;
    *value = impl->ready_for_launch;
    return S_OK;
}

static const IAppInstallStatus2Vtbl install_status2_vtbl =
{
    install_status2_QueryInterface,
    install_status2_AddRef,
    install_status2_Release,
    install_status2_GetIids,
    install_status2_GetRuntimeClassName,
    install_status2_GetTrustLevel,
    install_status2_get_User,
    install_status2_get_ReadyForLaunch,
};

DEFINE_IINSPECTABLE(install_status3, IAppInstallStatus3, struct app_install_status, IAppInstallStatus_iface)

static HRESULT WINAPI install_status3_get_IsStaged(IAppInstallStatus3 *iface, boolean *value)
{
    struct app_install_status *impl = impl_from_IAppInstallStatus3(iface);
    if (!value) return E_POINTER;
    *value = impl->is_staged;
    return S_OK;
}

static const IAppInstallStatus3Vtbl install_status3_vtbl =
{
    install_status3_QueryInterface,
    install_status3_AddRef,
    install_status3_Release,
    install_status3_GetIids,
    install_status3_GetRuntimeClassName,
    install_status3_GetTrustLevel,
    install_status3_get_IsStaged,
};

HRESULT app_install_status_create(AppInstallState state, UINT64 download_size, UINT64 bytes_downloaded,
                                  DOUBLE percent_complete, HRESULT error_code, IUser *user,
                                  boolean ready_for_launch, boolean is_staged,
                                  IAppInstallStatus **out)
{
    struct app_install_status *impl;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppInstallStatus_iface.lpVtbl = &install_status_vtbl;
    impl->IAppInstallStatus2_iface.lpVtbl = &install_status2_vtbl;
    impl->IAppInstallStatus3_iface.lpVtbl = &install_status3_vtbl;
    impl->ref = 1;
    impl->install_state = state;
    impl->download_size_in_bytes = download_size;
    impl->bytes_downloaded = bytes_downloaded;
    impl->percent_complete = percent_complete;
    impl->error_code = error_code;
    impl->user = user;
    if (user) IUser_AddRef(user);
    impl->ready_for_launch = ready_for_launch;
    impl->is_staged = is_staged;

    installservice_lock_module();
    *out = &impl->IAppInstallStatus_iface;
    return S_OK;
}

/* ============================================================================
 * AppInstallManagerItemEventArgs
 * ============================================================================ */

struct item_event_args
{
    IAppInstallManagerItemEventArgs IAppInstallManagerItemEventArgs_iface;
    LONG ref;

    IAppInstallItem *item;
};

static inline struct item_event_args *impl_from_IAppInstallManagerItemEventArgs(IAppInstallManagerItemEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct item_event_args, IAppInstallManagerItemEventArgs_iface);
}

static HRESULT WINAPI item_event_args_QueryInterface(IAppInstallManagerItemEventArgs *iface, REFIID iid, void **out)
{
    struct item_event_args *impl = impl_from_IAppInstallManagerItemEventArgs(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstallManagerItemEventArgs))
    {
        *out = &impl->IAppInstallManagerItemEventArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI item_event_args_AddRef(IAppInstallManagerItemEventArgs *iface)
{
    struct item_event_args *impl = impl_from_IAppInstallManagerItemEventArgs(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI item_event_args_Release(IAppInstallManagerItemEventArgs *iface)
{
    struct item_event_args *impl = impl_from_IAppInstallManagerItemEventArgs(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->item) IAppInstallItem_Release(impl->item);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI item_event_args_GetIids(IAppInstallManagerItemEventArgs *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppInstallManagerItemEventArgs };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI item_event_args_GetRuntimeClassName(IAppInstallManagerItemEventArgs *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManagerItemEventArgs,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManagerItemEventArgs),
                               class_name);
}

static HRESULT WINAPI item_event_args_GetTrustLevel(IAppInstallManagerItemEventArgs *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI item_event_args_get_Item(IAppInstallManagerItemEventArgs *iface, IAppInstallItem **value)
{
    struct item_event_args *impl = impl_from_IAppInstallManagerItemEventArgs(iface);
    if (!value) return E_POINTER;
    *value = impl->item;
    if (*value) IAppInstallItem_AddRef(*value);
    return S_OK;
}

static const IAppInstallManagerItemEventArgsVtbl item_event_args_vtbl =
{
    item_event_args_QueryInterface,
    item_event_args_AddRef,
    item_event_args_Release,
    item_event_args_GetIids,
    item_event_args_GetRuntimeClassName,
    item_event_args_GetTrustLevel,
    item_event_args_get_Item,
};

HRESULT app_install_manager_item_event_args_create(IAppInstallItem *item,
                                                   IAppInstallManagerItemEventArgs **out)
{
    struct item_event_args *impl;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppInstallManagerItemEventArgs_iface.lpVtbl = &item_event_args_vtbl;
    impl->ref = 1;
    impl->item = item;
    if (item) IAppInstallItem_AddRef(item);

    installservice_lock_module();
    *out = &impl->IAppInstallManagerItemEventArgs_iface;
    return S_OK;
}

/* ============================================================================
 * GetEntitlementResult
 * ============================================================================ */

struct entitlement_result
{
    IGetEntitlementResult IGetEntitlementResult_iface;
    IGetEntitlementResult2 IGetEntitlementResult2_iface;
    LONG ref;

    GetEntitlementStatus status;
    boolean is_already_owned;
    HSTRING order_id;
    HSTRING sku_id;
    HSTRING availability_id;
};

static inline struct entitlement_result *impl_from_IGetEntitlementResult(IGetEntitlementResult *iface)
{
    return CONTAINING_RECORD(iface, struct entitlement_result, IGetEntitlementResult_iface);
}

static HRESULT WINAPI entitlement_QueryInterface(IGetEntitlementResult *iface, REFIID iid, void **out)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IGetEntitlementResult))
    {
        *out = &impl->IGetEntitlementResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IGetEntitlementResult2))
    {
        *out = &impl->IGetEntitlementResult2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI entitlement_AddRef(IGetEntitlementResult *iface)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI entitlement_Release(IGetEntitlementResult *iface)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->order_id) WindowsDeleteString(impl->order_id);
        if (impl->sku_id) WindowsDeleteString(impl->sku_id);
        if (impl->availability_id) WindowsDeleteString(impl->availability_id);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI entitlement_GetIids(IGetEntitlementResult *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IGetEntitlementResult, IID_IGetEntitlementResult2 };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI entitlement_GetRuntimeClassName(IGetEntitlementResult *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_GetEntitlementResult,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_GetEntitlementResult),
                               class_name);
}

static HRESULT WINAPI entitlement_GetTrustLevel(IGetEntitlementResult *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI entitlement_get_Status(IGetEntitlementResult *iface, GetEntitlementStatus *value)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult(iface);
    if (!value) return E_POINTER;
    *value = impl->status;
    return S_OK;
}

static const IGetEntitlementResultVtbl entitlement_vtbl =
{
    entitlement_QueryInterface,
    entitlement_AddRef,
    entitlement_Release,
    entitlement_GetIids,
    entitlement_GetRuntimeClassName,
    entitlement_GetTrustLevel,
    entitlement_get_Status,
};

DEFINE_IINSPECTABLE(entitlement2, IGetEntitlementResult2, struct entitlement_result, IGetEntitlementResult_iface)

static HRESULT WINAPI entitlement2_get_IsAlreadyOwned(IGetEntitlementResult2 *iface, boolean *value)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult2(iface);
    if (!value) return E_POINTER;
    *value = impl->is_already_owned;
    return S_OK;
}

static HRESULT WINAPI entitlement2_get_OrderId(IGetEntitlementResult2 *iface, HSTRING *value)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult2(iface);
    if (!value) return E_POINTER;
    return impl->order_id ? WindowsDuplicateString(impl->order_id, value) : ((*value = NULL), S_OK);
}

static HRESULT WINAPI entitlement2_get_SkuId(IGetEntitlementResult2 *iface, HSTRING *value)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult2(iface);
    if (!value) return E_POINTER;
    return impl->sku_id ? WindowsDuplicateString(impl->sku_id, value) : ((*value = NULL), S_OK);
}

static HRESULT WINAPI entitlement2_get_AvailabilityId(IGetEntitlementResult2 *iface, HSTRING *value)
{
    struct entitlement_result *impl = impl_from_IGetEntitlementResult2(iface);
    if (!value) return E_POINTER;
    return impl->availability_id ? WindowsDuplicateString(impl->availability_id, value) : ((*value = NULL), S_OK);
}

static const IGetEntitlementResult2Vtbl entitlement2_vtbl =
{
    entitlement2_QueryInterface,
    entitlement2_AddRef,
    entitlement2_Release,
    entitlement2_GetIids,
    entitlement2_GetRuntimeClassName,
    entitlement2_GetTrustLevel,
    entitlement2_get_IsAlreadyOwned,
    entitlement2_get_OrderId,
    entitlement2_get_SkuId,
    entitlement2_get_AvailabilityId,
};

HRESULT get_entitlement_result_create(GetEntitlementStatus status, boolean is_already_owned,
                                      const WCHAR *order_id, const WCHAR *sku_id,
                                      const WCHAR *availability_id,
                                      IGetEntitlementResult **out)
{
    struct entitlement_result *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IGetEntitlementResult_iface.lpVtbl = &entitlement_vtbl;
    impl->IGetEntitlementResult2_iface.lpVtbl = &entitlement2_vtbl;
    impl->ref = 1;
    impl->status = status;
    impl->is_already_owned = is_already_owned;

    if (order_id && order_id[0])
    {
        hr = WindowsCreateString(order_id, wcslen(order_id), &impl->order_id);
        if (FAILED(hr)) goto fail;
    }
    if (sku_id && sku_id[0])
    {
        hr = WindowsCreateString(sku_id, wcslen(sku_id), &impl->sku_id);
        if (FAILED(hr)) goto fail;
    }
    if (availability_id && availability_id[0])
    {
        hr = WindowsCreateString(availability_id, wcslen(availability_id), &impl->availability_id);
        if (FAILED(hr)) goto fail;
    }

    installservice_lock_module();
    *out = &impl->IGetEntitlementResult_iface;
    return S_OK;

fail:
    if (impl->order_id) WindowsDeleteString(impl->order_id);
    if (impl->sku_id) WindowsDeleteString(impl->sku_id);
    if (impl->availability_id) WindowsDeleteString(impl->availability_id);
    free(impl);
    return hr;
}

/* ============================================================================
 * AppInstallItem
 * ============================================================================ */

struct item_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_AppInstallItem_IInspectable *handler;
};

struct app_install_item
{
    IAppInstallItem IAppInstallItem_iface;
    IAppInstallItem2 IAppInstallItem2_iface;
    IAppInstallItem3 IAppInstallItem3_iface;
    IAppInstallItem4 IAppInstallItem4_iface;
    IAppInstallItem5 IAppInstallItem5_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    struct app_install_manager *owner; /* weak; cleared on manager destroy */

    HSTRING product_id;
    HSTRING package_family_name;
    AppInstallType install_type;
    boolean is_user_initiated;
    IUser *user;

    AppInstallState install_state;
    UINT64 download_size_in_bytes;
    UINT64 bytes_downloaded;
    DOUBLE percent_complete;
    HRESULT error_code;
    boolean ready_for_launch;
    boolean is_staged;

    boolean launch_after_install;
    boolean pin_to_desktop_after_install;
    boolean pin_to_start_after_install;
    boolean pin_to_taskbar_after_install;
    AppInstallationToastNotificationMode completed_toast_mode;
    AppInstallationToastNotificationMode in_progress_toast_mode;

    INT64 next_token;
    struct list completed_handlers;
    struct list status_changed_handlers;

    HANDLE state_event;
    HANDLE worker_thread;
    DWORD worker_tid;
    void *active_http_handle;
};

static inline struct app_install_item *impl_from_IAppInstallItem(IAppInstallItem *iface)
{
    return CONTAINING_RECORD(iface, struct app_install_item, IAppInstallItem_iface);
}

static void free_handler_list(struct list *handlers)
{
    struct item_handler_entry *entry, *next;

    LIST_FOR_EACH_ENTRY_SAFE(entry, next, handlers, struct item_handler_entry, entry)
    {
        list_remove(&entry->entry);
        ITypedEventHandler_AppInstallItem_IInspectable_Release(entry->handler);
        free(entry);
    }
}

static void fire_item_handlers(struct app_install_item *impl, struct list *handlers)
{
    struct item_handler_entry *entry, *copy, *next;
    struct list snapshot = LIST_INIT(snapshot);

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, handlers, struct item_handler_entry, entry)
    {
        if (!(copy = calloc(1, sizeof(*copy)))) continue;
        copy->handler = entry->handler;
        ITypedEventHandler_AppInstallItem_IInspectable_AddRef(copy->handler);
        list_add_tail(&snapshot, &copy->entry);
    }
    LeaveCriticalSection(&impl->cs);

    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &snapshot, struct item_handler_entry, entry)
    {
        ITypedEventHandler_AppInstallItem_IInspectable_Invoke(entry->handler, &impl->IAppInstallItem_iface, NULL);
        list_remove(&entry->entry);
        ITypedEventHandler_AppInstallItem_IInspectable_Release(entry->handler);
        free(entry);
    }
}

static HRESULT item_add_handler(struct app_install_item *impl, struct list *handlers,
                                ITypedEventHandler_AppInstallItem_IInspectable *handler,
                                EventRegistrationToken *token)
{
    struct item_handler_entry *entry;

    if (!handler || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    entry->handler = handler;
    ITypedEventHandler_AppInstallItem_IInspectable_AddRef(handler);

    EnterCriticalSection(&impl->cs);
    entry->token.value = ++impl->next_token;
    *token = entry->token;
    list_add_tail(handlers, &entry->entry);
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT item_remove_handler(struct app_install_item *impl, struct list *handlers,
                                   EventRegistrationToken token)
{
    struct item_handler_entry *entry, *found = NULL;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, handlers, struct item_handler_entry, entry)
    {
        if (entry->token.value == token.value)
        {
            list_remove(&entry->entry);
            found = entry;
            break;
        }
    }
    LeaveCriticalSection(&impl->cs);

    if (found)
    {
        ITypedEventHandler_AppInstallItem_IInspectable_Release(found->handler);
        free(found);
    }
    return S_OK;
}

static void item_notify_status_changed(struct app_install_item *impl, boolean also_completed)
{
    struct app_install_manager *owner;

    IAppInstallItem_AddRef(&impl->IAppInstallItem_iface);

    fire_item_handlers(impl, &impl->status_changed_handlers);

    EnterCriticalSection(&impl->cs);
    owner = impl->owner;
    LeaveCriticalSection(&impl->cs);
    if (owner)
        app_install_manager_notify_item_status_changed(owner, &impl->IAppInstallItem_iface);

    if (also_completed)
    {
        fire_item_handlers(impl, &impl->completed_handlers);
        EnterCriticalSection(&impl->cs);
        owner = impl->owner;
        LeaveCriticalSection(&impl->cs);
        if (owner)
            app_install_manager_notify_item_completed(owner, &impl->IAppInstallItem_iface);
    }

    IAppInstallItem_Release(&impl->IAppInstallItem_iface);
}

static HRESULT WINAPI install_item_QueryInterface(IAppInstallItem *iface, REFIID iid, void **out)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstallItem))
    {
        *out = &impl->IAppInstallItem_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallItem2))
    {
        *out = &impl->IAppInstallItem2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallItem3))
    {
        *out = &impl->IAppInstallItem3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallItem4))
    {
        *out = &impl->IAppInstallItem4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallItem5))
    {
        *out = &impl->IAppInstallItem5_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI install_item_AddRef(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI install_item_Release(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        free_handler_list(&impl->completed_handlers);
        free_handler_list(&impl->status_changed_handlers);
        if (impl->product_id) WindowsDeleteString(impl->product_id);
        if (impl->package_family_name) WindowsDeleteString(impl->package_family_name);
        if (impl->user) IUser_Release(impl->user);
        if (impl->worker_thread) CloseHandle(impl->worker_thread);
        if (impl->state_event) CloseHandle(impl->state_event);
        DeleteCriticalSection(&impl->cs);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI install_item_GetIids(IAppInstallItem *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] =
    {
        IID_IAppInstallItem,
        IID_IAppInstallItem2,
        IID_IAppInstallItem3,
        IID_IAppInstallItem4,
        IID_IAppInstallItem5,
    };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI install_item_GetRuntimeClassName(IAppInstallItem *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallItem,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallItem),
                               class_name);
}

static HRESULT WINAPI install_item_GetTrustLevel(IAppInstallItem *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI install_item_get_ProductId(IAppInstallItem *iface, HSTRING *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    if (!value) return E_POINTER;
    return impl->product_id ? WindowsDuplicateString(impl->product_id, value) : ((*value = NULL), S_OK);
}

static HRESULT WINAPI install_item_get_PackageFamilyName(IAppInstallItem *iface, HSTRING *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    HRESULT hr;

    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    hr = impl->package_family_name ? WindowsDuplicateString(impl->package_family_name, value) : ((*value = NULL), S_OK);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_item_get_InstallType(IAppInstallItem *iface, AppInstallType *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    if (!value) return E_POINTER;
    *value = impl->install_type;
    return S_OK;
}

static HRESULT WINAPI install_item_get_IsUserInitiated(IAppInstallItem *iface, boolean *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    if (!value) return E_POINTER;
    *value = impl->is_user_initiated;
    return S_OK;
}

static HRESULT WINAPI install_item_GetCurrentStatus(IAppInstallItem *iface, IAppInstallStatus **value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    AppInstallState state;
    UINT64 dl_size, bytes_dl;
    DOUBLE pct;
    HRESULT err;
    IUser *user;
    boolean ready, staged;
    HRESULT hr;

    if (!value) return E_POINTER;

    EnterCriticalSection(&impl->cs);
    state = impl->install_state;
    dl_size = impl->download_size_in_bytes;
    bytes_dl = impl->bytes_downloaded;
    pct = impl->percent_complete;
    err = impl->error_code;
    user = impl->user;
    if (user) IUser_AddRef(user);
    ready = impl->ready_for_launch;
    staged = impl->is_staged;
    LeaveCriticalSection(&impl->cs);

    hr = app_install_status_create(state, dl_size, bytes_dl, pct, err, user, ready, staged, value);
    if (user) IUser_Release(user);
    return hr;
}

static HRESULT WINAPI install_item_Cancel(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    boolean changed = FALSE;
    HANDLE worker = NULL;
    void *abort_handle = NULL;

    TRACE("iface %p.\n", iface);

    EnterCriticalSection(&impl->cs);
    if (impl->install_state != AppInstallState_Canceled &&
        impl->install_state != AppInstallState_Completed)
    {
        impl->install_state = AppInstallState_Canceled;
        changed = TRUE;
    }
    abort_handle = impl->active_http_handle;
    impl->active_http_handle = NULL;
    if (impl->state_event)
        SetEvent(impl->state_event);
    if (impl->worker_thread && impl->worker_tid != GetCurrentThreadId())
    {
        worker = impl->worker_thread;
        impl->worker_thread = NULL;
        impl->worker_tid = 0;
    }
    LeaveCriticalSection(&impl->cs);

    if (abort_handle)
        WinHttpCloseHandle((HINTERNET)abort_handle);

    if (changed)
        item_notify_status_changed(impl, TRUE);

    if (worker)
    {
        WaitForSingleObject(worker, 2000);
        CloseHandle(worker);
    }

    return S_OK;
}

static HRESULT WINAPI install_item_Pause(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    boolean changed = FALSE;

    TRACE("iface %p.\n", iface);

    EnterCriticalSection(&impl->cs);
    if (impl->install_state != AppInstallState_Paused &&
        impl->install_state != AppInstallState_Completed &&
        impl->install_state != AppInstallState_Canceled &&
        impl->install_state != AppInstallState_Error)
    {
        impl->install_state = AppInstallState_Paused;
        changed = TRUE;
        if (impl->state_event)
            SetEvent(impl->state_event);
    }
    LeaveCriticalSection(&impl->cs);

    if (changed)
        item_notify_status_changed(impl, FALSE);

    return S_OK;
}

static HRESULT WINAPI install_item_Restart(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    boolean changed = FALSE;
    boolean need_worker = FALSE;

    TRACE("iface %p.\n", iface);

    EnterCriticalSection(&impl->cs);
    if (impl->install_state == AppInstallState_Paused ||
        impl->install_state == AppInstallState_PausedLowBattery ||
        impl->install_state == AppInstallState_PausedWiFiRecommended ||
        impl->install_state == AppInstallState_PausedWiFiRequired ||
        impl->install_state == AppInstallState_Error ||
        impl->install_state == AppInstallState_Canceled)
    {
        impl->install_state = AppInstallState_Starting;
        impl->error_code = S_OK;
        changed = TRUE;
        if (impl->state_event)
            SetEvent(impl->state_event);
        if (!impl->worker_thread)
            need_worker = TRUE;
    }
    LeaveCriticalSection(&impl->cs);

    if (changed)
        item_notify_status_changed(impl, FALSE);

    if (need_worker)
        app_install_item_start_worker(&impl->IAppInstallItem_iface);

    return S_OK;
}

static HRESULT WINAPI install_item_add_Completed(
    IAppInstallItem *iface, ITypedEventHandler_AppInstallItem_IInspectable *handler,
    EventRegistrationToken *token)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    return item_add_handler(impl, &impl->completed_handlers, handler, token);
}

static HRESULT WINAPI install_item_remove_Completed(IAppInstallItem *iface, EventRegistrationToken token)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    return item_remove_handler(impl, &impl->completed_handlers, token);
}

static HRESULT WINAPI install_item_add_StatusChanged(
    IAppInstallItem *iface, ITypedEventHandler_AppInstallItem_IInspectable *handler,
    EventRegistrationToken *token)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    return item_add_handler(impl, &impl->status_changed_handlers, handler, token);
}

static HRESULT WINAPI install_item_remove_StatusChanged(IAppInstallItem *iface, EventRegistrationToken token)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    return item_remove_handler(impl, &impl->status_changed_handlers, token);
}

static const IAppInstallItemVtbl install_item_vtbl =
{
    install_item_QueryInterface,
    install_item_AddRef,
    install_item_Release,
    install_item_GetIids,
    install_item_GetRuntimeClassName,
    install_item_GetTrustLevel,
    install_item_get_ProductId,
    install_item_get_PackageFamilyName,
    install_item_get_InstallType,
    install_item_get_IsUserInitiated,
    install_item_GetCurrentStatus,
    install_item_Cancel,
    install_item_Pause,
    install_item_Restart,
    install_item_add_Completed,
    install_item_remove_Completed,
    install_item_add_StatusChanged,
    install_item_remove_StatusChanged,
};

DEFINE_IINSPECTABLE(install_item2, IAppInstallItem2, struct app_install_item, IAppInstallItem_iface)

static HRESULT WINAPI install_item2_CancelWithTelemetry(IAppInstallItem2 *iface, HSTRING correlation_vector)
{
    struct app_install_item *impl = impl_from_IAppInstallItem2(iface);
    TRACE("iface %p, cv %s.\n", iface, debugstr_hstring(correlation_vector));
    return install_item_Cancel(&impl->IAppInstallItem_iface);
}

static HRESULT WINAPI install_item2_PauseWithTelemetry(IAppInstallItem2 *iface, HSTRING correlation_vector)
{
    struct app_install_item *impl = impl_from_IAppInstallItem2(iface);
    TRACE("iface %p, cv %s.\n", iface, debugstr_hstring(correlation_vector));
    return install_item_Pause(&impl->IAppInstallItem_iface);
}

static HRESULT WINAPI install_item2_RestartWithTelemetry(IAppInstallItem2 *iface, HSTRING correlation_vector)
{
    struct app_install_item *impl = impl_from_IAppInstallItem2(iface);
    TRACE("iface %p, cv %s.\n", iface, debugstr_hstring(correlation_vector));
    return install_item_Restart(&impl->IAppInstallItem_iface);
}

static const IAppInstallItem2Vtbl install_item2_vtbl =
{
    install_item2_QueryInterface,
    install_item2_AddRef,
    install_item2_Release,
    install_item2_GetIids,
    install_item2_GetRuntimeClassName,
    install_item2_GetTrustLevel,
    install_item2_CancelWithTelemetry,
    install_item2_PauseWithTelemetry,
    install_item2_RestartWithTelemetry,
};

DEFINE_IINSPECTABLE(install_item3, IAppInstallItem3, struct app_install_item, IAppInstallItem_iface)

static HRESULT WINAPI install_item3_get_Children(IAppInstallItem3 *iface, IVectorView_AppInstallItem **value)
{
    return item_vector_view_create(NULL, 0, value);
}

static HRESULT WINAPI install_item3_get_ItemOperationsMightAffectOtherItems(IAppInstallItem3 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const IAppInstallItem3Vtbl install_item3_vtbl =
{
    install_item3_QueryInterface,
    install_item3_AddRef,
    install_item3_Release,
    install_item3_GetIids,
    install_item3_GetRuntimeClassName,
    install_item3_GetTrustLevel,
    install_item3_get_Children,
    install_item3_get_ItemOperationsMightAffectOtherItems,
};

DEFINE_IINSPECTABLE(install_item4, IAppInstallItem4, struct app_install_item, IAppInstallItem_iface)

static HRESULT WINAPI install_item4_get_LaunchAfterInstall(IAppInstallItem4 *iface, boolean *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem4(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->launch_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item4_put_LaunchAfterInstall(IAppInstallItem4 *iface, boolean value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem4(iface);
    EnterCriticalSection(&impl->cs);
    impl->launch_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppInstallItem4Vtbl install_item4_vtbl =
{
    install_item4_QueryInterface,
    install_item4_AddRef,
    install_item4_Release,
    install_item4_GetIids,
    install_item4_GetRuntimeClassName,
    install_item4_GetTrustLevel,
    install_item4_get_LaunchAfterInstall,
    install_item4_put_LaunchAfterInstall,
};

DEFINE_IINSPECTABLE(install_item5, IAppInstallItem5, struct app_install_item, IAppInstallItem_iface)

static HRESULT WINAPI install_item5_get_PinToDesktopAfterInstall(IAppInstallItem5 *iface, boolean *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_desktop_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_put_PinToDesktopAfterInstall(IAppInstallItem5 *iface, boolean value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_desktop_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_get_PinToStartAfterInstall(IAppInstallItem5 *iface, boolean *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_start_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_put_PinToStartAfterInstall(IAppInstallItem5 *iface, boolean value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_start_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_get_PinToTaskbarAfterInstall(IAppInstallItem5 *iface, boolean *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_taskbar_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_put_PinToTaskbarAfterInstall(IAppInstallItem5 *iface, boolean value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_taskbar_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_get_CompletedInstallToastNotificationMode(
    IAppInstallItem5 *iface, AppInstallationToastNotificationMode *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->completed_toast_mode;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_put_CompletedInstallToastNotificationMode(
    IAppInstallItem5 *iface, AppInstallationToastNotificationMode value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    EnterCriticalSection(&impl->cs);
    impl->completed_toast_mode = value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_get_InstallInProgressToastNotificationMode(
    IAppInstallItem5 *iface, AppInstallationToastNotificationMode *value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->in_progress_toast_mode;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_item5_put_InstallInProgressToastNotificationMode(
    IAppInstallItem5 *iface, AppInstallationToastNotificationMode value)
{
    struct app_install_item *impl = impl_from_IAppInstallItem5(iface);
    EnterCriticalSection(&impl->cs);
    impl->in_progress_toast_mode = value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppInstallItem5Vtbl install_item5_vtbl =
{
    install_item5_QueryInterface,
    install_item5_AddRef,
    install_item5_Release,
    install_item5_GetIids,
    install_item5_GetRuntimeClassName,
    install_item5_GetTrustLevel,
    install_item5_get_PinToDesktopAfterInstall,
    install_item5_put_PinToDesktopAfterInstall,
    install_item5_get_PinToStartAfterInstall,
    install_item5_put_PinToStartAfterInstall,
    install_item5_get_PinToTaskbarAfterInstall,
    install_item5_put_PinToTaskbarAfterInstall,
    install_item5_get_CompletedInstallToastNotificationMode,
    install_item5_put_CompletedInstallToastNotificationMode,
    install_item5_get_InstallInProgressToastNotificationMode,
    install_item5_put_InstallInProgressToastNotificationMode,
};

HRESULT app_install_item_create(struct app_install_manager *owner,
                                const struct app_install_item_params *params,
                                IAppInstallItem **out)
{
    struct app_install_item *impl;
    HRESULT hr = S_OK;

    if (!out || !params) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppInstallItem_iface.lpVtbl = &install_item_vtbl;
    impl->IAppInstallItem2_iface.lpVtbl = &install_item2_vtbl;
    impl->IAppInstallItem3_iface.lpVtbl = &install_item3_vtbl;
    impl->IAppInstallItem4_iface.lpVtbl = &install_item4_vtbl;
    impl->IAppInstallItem5_iface.lpVtbl = &install_item5_vtbl;
    impl->ref = 1;
    InitializeCriticalSection(&impl->cs);
    list_init(&impl->completed_handlers);
    list_init(&impl->status_changed_handlers);

    impl->owner = owner;
    impl->install_type = params->install_type;
    impl->is_user_initiated = params->is_user_initiated;
    impl->install_state = AppInstallState_Pending;
    impl->error_code = S_OK;
    impl->state_event = CreateEventW(NULL, FALSE, FALSE, NULL);

    if (params->product_id)
    {
        const WCHAR *raw = WindowsGetStringRawBuffer(params->product_id, NULL);
        const WCHAR *slash = raw ? wcschr(raw, '/') : NULL;
        if (slash && slash > raw)
            hr = WindowsCreateString(raw, (UINT32)(slash - raw), &impl->product_id);
        else
            hr = WindowsDuplicateString(params->product_id, &impl->product_id);
        if (FAILED(hr)) goto fail;
    }
    if (params->package_family_name)
    {
        hr = WindowsDuplicateString(params->package_family_name, &impl->package_family_name);
        if (FAILED(hr)) goto fail;
    }
    if (params->user)
    {
        impl->user = params->user;
        IUser_AddRef(impl->user);
    }

    if (params->options)
    {
        IAppInstallOptions2 *opts2 = NULL;

        IAppInstallOptions_get_LaunchAfterInstall(params->options, &impl->launch_after_install);
        if (SUCCEEDED(IAppInstallOptions_QueryInterface(params->options, &IID_IAppInstallOptions2, (void **)&opts2)))
        {
            IAppInstallOptions2_get_PinToDesktopAfterInstall(opts2, &impl->pin_to_desktop_after_install);
            IAppInstallOptions2_get_PinToStartAfterInstall(opts2, &impl->pin_to_start_after_install);
            IAppInstallOptions2_get_PinToTaskbarAfterInstall(opts2, &impl->pin_to_taskbar_after_install);
            IAppInstallOptions2_get_CompletedInstallToastNotificationMode(opts2, &impl->completed_toast_mode);
            IAppInstallOptions2_get_InstallInProgressToastNotificationMode(opts2, &impl->in_progress_toast_mode);
            IAppInstallOptions2_Release(opts2);
        }
    }

    installservice_lock_module();
    *out = &impl->IAppInstallItem_iface;
    return S_OK;

fail:
    if (impl->product_id) WindowsDeleteString(impl->product_id);
    if (impl->package_family_name) WindowsDeleteString(impl->package_family_name);
    if (impl->user) IUser_Release(impl->user);
    if (impl->state_event) CloseHandle(impl->state_event);
    DeleteCriticalSection(&impl->cs);
    free(impl);
    return hr;
}

void app_install_item_detach_owner(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);

    EnterCriticalSection(&impl->cs);
    impl->owner = NULL;
    LeaveCriticalSection(&impl->cs);
}

boolean app_install_item_matches_product(IAppInstallItem *iface, HSTRING product_id)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    const WCHAR *a, *b, *sa, *sb;
    size_t la, lb;

    if (!product_id || !impl->product_id) return FALSE;
    a = WindowsGetStringRawBuffer(impl->product_id, NULL);
    b = WindowsGetStringRawBuffer(product_id, NULL);
    if (!a || !b) return FALSE;
    sa = wcschr(a, '/');
    sb = wcschr(b, '/');
    la = sa ? (size_t)(sa - a) : wcslen(a);
    lb = sb ? (size_t)(sb - b) : wcslen(b);
    return la == lb && !wcsnicmp(a, b, la);
}

void app_install_item_get_product_id_copy(IAppInstallItem *iface, WCHAR *buf, size_t cap)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    const WCHAR *raw;

    if (!buf || !cap) return;
    buf[0] = 0;
    if (!impl->product_id) return;
    raw = WindowsGetStringRawBuffer(impl->product_id, NULL);
    if (!raw) return;
    lstrcpynW(buf, raw, (int)cap);
}

void app_install_item_set_package_family_name(IAppInstallItem *iface, const WCHAR *pfn)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    HSTRING hstr = NULL;

    if (!pfn || !pfn[0]) return;
    if (FAILED(WindowsCreateString(pfn, (UINT32)wcslen(pfn), &hstr))) return;

    EnterCriticalSection(&impl->cs);
    if (impl->package_family_name) WindowsDeleteString(impl->package_family_name);
    impl->package_family_name = hstr;
    LeaveCriticalSection(&impl->cs);
}

boolean app_install_item_update_progress(IAppInstallItem *iface, AppInstallState state,
                                         UINT64 dl_size, UINT64 bytes_dl, DOUBLE pct,
                                         HRESULT error_code, boolean ready_for_launch,
                                         boolean also_completed)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);

    EnterCriticalSection(&impl->cs);
    if (impl->install_state == AppInstallState_Canceled ||
        impl->install_state == AppInstallState_Completed)
    {
        LeaveCriticalSection(&impl->cs);
        return FALSE;
    }
    impl->install_state = state;
    if (dl_size) impl->download_size_in_bytes = dl_size;
    if (bytes_dl || state == AppInstallState_Downloading) impl->bytes_downloaded = bytes_dl;
    impl->percent_complete = pct;
    impl->error_code = error_code;
    impl->ready_for_launch = ready_for_launch;
    LeaveCriticalSection(&impl->cs);

    item_notify_status_changed(impl, also_completed);
    return TRUE;
}

AppInstallState app_install_item_get_state(IAppInstallItem *iface)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    AppInstallState st;

    EnterCriticalSection(&impl->cs);
    st = impl->install_state;
    LeaveCriticalSection(&impl->cs);
    return st;
}

boolean app_install_item_wait_if_paused(IAppInstallItem *iface, DWORD delay_ms)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    DWORD start = GetTickCount();

    for (;;)
    {
        AppInstallState st;
        boolean paused;
        DWORD elapsed, rem;

        EnterCriticalSection(&impl->cs);
        st = impl->install_state;
        LeaveCriticalSection(&impl->cs);

        if (st == AppInstallState_Canceled || st == AppInstallState_Completed)
            return FALSE;

        paused = (st == AppInstallState_Paused ||
                  st == AppInstallState_PausedLowBattery ||
                  st == AppInstallState_PausedWiFiRecommended ||
                  st == AppInstallState_PausedWiFiRequired);

        if (!paused)
        {
            if (delay_ms == 0) return TRUE;
            elapsed = GetTickCount() - start;
            if (elapsed >= delay_ms) return TRUE;
            rem = delay_ms - elapsed;
        }
        else
        {
            rem = 250;
        }

        if (impl->state_event)
            WaitForSingleObject(impl->state_event, rem);
        else
            Sleep(rem > 50 ? 50 : rem);
    }
}

void app_install_item_set_abort_handle(IAppInstallItem *iface, void *handle)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);

    EnterCriticalSection(&impl->cs);
    impl->active_http_handle = handle;
    LeaveCriticalSection(&impl->cs);
}

boolean app_install_item_take_abort_handle(IAppInstallItem *iface, void *handle)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    boolean owned = FALSE;

    EnterCriticalSection(&impl->cs);
    if (impl->active_http_handle == handle)
    {
        impl->active_http_handle = NULL;
        owned = TRUE;
    }
    LeaveCriticalSection(&impl->cs);
    return owned;
}

void app_install_item_attach_worker(IAppInstallItem *iface, HANDLE thread, DWORD tid)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    HANDLE old = NULL;

    EnterCriticalSection(&impl->cs);
    old = impl->worker_thread;
    impl->worker_thread = thread;
    impl->worker_tid = tid;
    LeaveCriticalSection(&impl->cs);

    if (old) CloseHandle(old);
}

void app_install_item_clear_worker(IAppInstallItem *iface, DWORD tid)
{
    struct app_install_item *impl = impl_from_IAppInstallItem(iface);
    HANDLE old = NULL;

    EnterCriticalSection(&impl->cs);
    if (impl->worker_tid == tid)
    {
        old = impl->worker_thread;
        impl->worker_thread = NULL;
        impl->worker_tid = 0;
    }
    LeaveCriticalSection(&impl->cs);

    if (old) CloseHandle(old);
}
