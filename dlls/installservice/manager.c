/*
 * Microsoft Store Install Service (InstallService.dll) - AppInstallManager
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

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

struct tracked_item_entry
{
    struct list entry;
    IAppInstallItem *item;
};

struct manager_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *handler;
};

struct app_install_manager
{
    IAppInstallManager IAppInstallManager_iface;
    IAppInstallManager2 IAppInstallManager2_iface;
    IAppInstallManager3 IAppInstallManager3_iface;
    IAppInstallManager4 IAppInstallManager4_iface;
    IAppInstallManager5 IAppInstallManager5_iface;
    IAppInstallManager6 IAppInstallManager6_iface;
    IAppInstallManager7 IAppInstallManager7_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    HSTRING acquisition_identity;
    struct list active_items;
    INT64 next_token;
    struct list completed_handlers;
    struct list status_changed_handlers;
};

static inline struct app_install_manager *impl_from_IAppInstallManager(IAppInstallManager *iface)
{
    return CONTAINING_RECORD(iface, struct app_install_manager, IAppInstallManager_iface);
}

static void free_manager_handlers(struct list *handlers)
{
    struct manager_handler_entry *entry, *next;

    LIST_FOR_EACH_ENTRY_SAFE(entry, next, handlers, struct manager_handler_entry, entry)
    {
        list_remove(&entry->entry);
        ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_Release(entry->handler);
        free(entry);
    }
}

static void fire_manager_handlers(struct app_install_manager *impl, struct list *handlers, IAppInstallItem *item)
{
    struct manager_handler_entry *entry, *copy, *next;
    struct list snapshot = LIST_INIT(snapshot);
    IAppInstallManagerItemEventArgs *args = NULL;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, handlers, struct manager_handler_entry, entry)
    {
        if (!(copy = calloc(1, sizeof(*copy)))) continue;
        copy->handler = entry->handler;
        ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_AddRef(copy->handler);
        list_add_tail(&snapshot, &copy->entry);
    }
    LeaveCriticalSection(&impl->cs);

    if (list_empty(&snapshot)) return;

    if (FAILED(app_install_manager_item_event_args_create(item, &args)))
    {
        free_manager_handlers(&snapshot);
        return;
    }

    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &snapshot, struct manager_handler_entry, entry)
    {
        ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_Invoke(
            entry->handler, &impl->IAppInstallManager_iface, args);
        list_remove(&entry->entry);
        ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_Release(entry->handler);
        free(entry);
    }

    IAppInstallManagerItemEventArgs_Release(args);
}

static HRESULT manager_add_handler(struct app_install_manager *impl, struct list *handlers,
                                   ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *handler,
                                   EventRegistrationToken *token)
{
    struct manager_handler_entry *entry;

    if (!handler || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;

    entry->handler = handler;
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_AddRef(handler);

    EnterCriticalSection(&impl->cs);
    entry->token.value = ++impl->next_token;
    *token = entry->token;
    list_add_tail(handlers, &entry->entry);
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT manager_remove_handler(struct app_install_manager *impl, struct list *handlers,
                                      EventRegistrationToken token)
{
    struct manager_handler_entry *entry, *found = NULL;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, handlers, struct manager_handler_entry, entry)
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
        ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs_Release(found->handler);
        free(found);
    }
    return S_OK;
}

void app_install_manager_notify_item_status_changed(struct app_install_manager *impl, IAppInstallItem *item)
{
    fire_manager_handlers(impl, &impl->status_changed_handlers, item);
}

void app_install_manager_notify_item_completed(struct app_install_manager *impl, IAppInstallItem *item)
{
    struct tracked_item_entry *entry, *found = NULL;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, &impl->active_items, struct tracked_item_entry, entry)
    {
        if (entry->item == item)
        {
            list_remove(&entry->entry);
            found = entry;
            break;
        }
    }
    LeaveCriticalSection(&impl->cs);

    fire_manager_handlers(impl, &impl->completed_handlers, item);

    if (found)
    {
        app_install_item_detach_owner(found->item);
        IAppInstallItem_Release(found->item);
        free(found);
    }
}

static HRESULT manager_snapshot_items(struct app_install_manager *impl, IVectorView_AppInstallItem **out)
{
    struct tracked_item_entry *entry;
    IAppInstallItem **items = NULL;
    UINT32 count = 0, i = 0;
    HRESULT hr;

    if (!out) return E_POINTER;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, &impl->active_items, struct tracked_item_entry, entry)
        count++;

    if (count)
    {
        if (!(items = calloc(count, sizeof(*items))))
        {
            LeaveCriticalSection(&impl->cs);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(entry, &impl->active_items, struct tracked_item_entry, entry)
        {
            items[i] = entry->item;
            IAppInstallItem_AddRef(items[i]);
            i++;
        }
    }
    LeaveCriticalSection(&impl->cs);

    hr = item_vector_view_create(items, count, out);
    for (i = 0; i < count; i++)
        IAppInstallItem_Release(items[i]);
    free(items);
    return hr;
}

static IAppInstallItem *manager_find_item(struct app_install_manager *impl, HSTRING product_id)
{
    struct tracked_item_entry *entry;
    IAppInstallItem *found = NULL;

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, &impl->active_items, struct tracked_item_entry, entry)
    {
        if (app_install_item_matches_product(entry->item, product_id))
        {
            found = entry->item;
            IAppInstallItem_AddRef(found);
            break;
        }
    }
    LeaveCriticalSection(&impl->cs);
    return found;
}

static HRESULT manager_track_new_item(struct app_install_manager *impl,
                                      const struct app_install_item_params *params,
                                      IAppInstallItem **out)
{
    struct tracked_item_entry *entry;
    IAppInstallItem *item = NULL;
    HRESULT hr;

    hr = app_install_item_create(impl, params, &item);
    if (FAILED(hr)) return hr;

    if (!(entry = calloc(1, sizeof(*entry))))
    {
        app_install_item_detach_owner(item);
        IAppInstallItem_Release(item);
        return E_OUTOFMEMORY;
    }

    entry->item = item;
    IAppInstallItem_AddRef(item);

    EnterCriticalSection(&impl->cs);
    list_add_tail(&impl->active_items, &entry->entry);
    LeaveCriticalSection(&impl->cs);

    fire_manager_handlers(impl, &impl->status_changed_handlers, item);
    app_install_item_start_worker(item);

    *out = item;
    return S_OK;
}

/* ============================================================================
 * IAppInstallManager
 * ============================================================================ */

static HRESULT WINAPI manager_QueryInterface(IAppInstallManager *iface, REFIID iid, void **out)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstallManager))
    {
        *out = &impl->IAppInstallManager_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager2))
    {
        *out = &impl->IAppInstallManager2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager3))
    {
        *out = &impl->IAppInstallManager3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager4))
    {
        *out = &impl->IAppInstallManager4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager5))
    {
        *out = &impl->IAppInstallManager5_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager6))
    {
        *out = &impl->IAppInstallManager6_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallManager7))
    {
        *out = &impl->IAppInstallManager7_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI manager_AddRef(IAppInstallManager *iface)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI manager_Release(IAppInstallManager *iface)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        struct tracked_item_entry *entry, *next;

        LIST_FOR_EACH_ENTRY_SAFE(entry, next, &impl->active_items, struct tracked_item_entry, entry)
        {
            list_remove(&entry->entry);
            app_install_item_detach_owner(entry->item);
            IAppInstallItem_Release(entry->item);
            free(entry);
        }
        free_manager_handlers(&impl->completed_handlers);
        free_manager_handlers(&impl->status_changed_handlers);
        if (impl->acquisition_identity) WindowsDeleteString(impl->acquisition_identity);
        DeleteCriticalSection(&impl->cs);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI manager_GetIids(IAppInstallManager *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] =
    {
        IID_IAppInstallManager,
        IID_IAppInstallManager2,
        IID_IAppInstallManager3,
        IID_IAppInstallManager4,
        IID_IAppInstallManager5,
        IID_IAppInstallManager6,
        IID_IAppInstallManager7,
    };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI manager_GetRuntimeClassName(IAppInstallManager *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManager,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManager),
                               class_name);
}

static HRESULT WINAPI manager_GetTrustLevel(IAppInstallManager *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI manager_get_AppInstallItems(IAppInstallManager *iface, IVectorView_AppInstallItem **value)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    return manager_snapshot_items(impl, value);
}

static HRESULT WINAPI manager_Cancel(IAppInstallManager *iface, HSTRING product_id)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    IAppInstallItem *item;
    HRESULT hr = S_OK;

    TRACE("iface %p, product_id %s.\n", iface, debugstr_hstring(product_id));

    item = manager_find_item(impl, product_id);
    if (item)
    {
        hr = IAppInstallItem_Cancel(item);
        IAppInstallItem_Release(item);
    }
    return hr;
}

static HRESULT WINAPI manager_Pause(IAppInstallManager *iface, HSTRING product_id)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    IAppInstallItem *item;
    HRESULT hr = S_OK;

    TRACE("iface %p, product_id %s.\n", iface, debugstr_hstring(product_id));

    item = manager_find_item(impl, product_id);
    if (item)
    {
        hr = IAppInstallItem_Pause(item);
        IAppInstallItem_Release(item);
    }
    return hr;
}

static HRESULT WINAPI manager_Restart(IAppInstallManager *iface, HSTRING product_id)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    IAppInstallItem *item;
    HRESULT hr = S_OK;

    TRACE("iface %p, product_id %s.\n", iface, debugstr_hstring(product_id));

    item = manager_find_item(impl, product_id);
    if (item)
    {
        hr = IAppInstallItem_Restart(item);
        IAppInstallItem_Release(item);
    }
    return hr;
}

static HRESULT WINAPI manager_add_ItemCompleted(
    IAppInstallManager *iface,
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *handler,
    EventRegistrationToken *token)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    return manager_add_handler(impl, &impl->completed_handlers, handler, token);
}

static HRESULT WINAPI manager_remove_ItemCompleted(IAppInstallManager *iface, EventRegistrationToken token)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    return manager_remove_handler(impl, &impl->completed_handlers, token);
}

static HRESULT WINAPI manager_add_ItemStatusChanged(
    IAppInstallManager *iface,
    ITypedEventHandler_AppInstallManager_AppInstallManagerItemEventArgs *handler,
    EventRegistrationToken *token)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    return manager_add_handler(impl, &impl->status_changed_handlers, handler, token);
}

static HRESULT WINAPI manager_remove_ItemStatusChanged(IAppInstallManager *iface, EventRegistrationToken token)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    return manager_remove_handler(impl, &impl->status_changed_handlers, token);
}

static HRESULT WINAPI manager_get_AutoUpdateSetting(IAppInstallManager *iface, AutoUpdateSetting *value)
{
    TRACE("iface %p, value %p.\n", iface, value);
    return installservice_read_auto_update_setting(value);
}

static HRESULT WINAPI manager_put_AutoUpdateSetting(IAppInstallManager *iface, AutoUpdateSetting value)
{
    TRACE("iface %p, value %d.\n", iface, value);
    return installservice_write_auto_update_setting(value);
}

static HRESULT WINAPI manager_get_AcquisitionIdentity(IAppInstallManager *iface, HSTRING *value)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    HRESULT hr;

    if (!value) return E_POINTER;

    EnterCriticalSection(&impl->cs);
    if (impl->acquisition_identity)
        hr = WindowsDuplicateString(impl->acquisition_identity, value);
    else
    {
        *value = NULL;
        hr = S_OK;
    }
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI manager_put_AcquisitionIdentity(IAppInstallManager *iface, HSTRING value)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    HSTRING dup = NULL;
    HRESULT hr;

    if (value)
    {
        hr = WindowsDuplicateString(value, &dup);
        if (FAILED(hr)) return hr;
    }

    EnterCriticalSection(&impl->cs);
    if (impl->acquisition_identity) WindowsDeleteString(impl->acquisition_identity);
    impl->acquisition_identity = dup;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI manager_GetIsApplicableAsync(IAppInstallManager *iface, HSTRING product_id,
                                                   HSTRING sku_id, IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, product_id %s, sku_id %s, operation %p.\n",
          iface, debugstr_hstring(product_id), debugstr_hstring(sku_id), operation);
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static HRESULT WINAPI manager_StartAppInstallAsync(IAppInstallManager *iface, HSTRING product_id,
                                                   HSTRING sku_id, boolean repair,
                                                   boolean force_use_of_non_removable_storage,
                                                   IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    struct app_install_item_params params = { 0 };
    IAppInstallItem *item = NULL;
    HRESULT hr;

    TRACE("iface %p, product_id %s, sku_id %s, repair %d, force_non_removable %d, operation %p.\n",
          iface, debugstr_hstring(product_id), debugstr_hstring(sku_id), repair,
          force_use_of_non_removable_storage, operation);

    if (!operation) return E_POINTER;

    params.product_id = product_id;
    params.install_type = repair ? AppInstallType_Repair : AppInstallType_Install;
    params.is_user_initiated = TRUE;

    hr = manager_track_new_item(impl, &params, &item);
    if (FAILED(hr)) return hr;

    hr = async_op_item_create(item, S_OK, operation);
    IAppInstallItem_Release(item);
    return hr;
}

static HRESULT WINAPI manager_UpdateAppByPackageFamilyNameAsync(IAppInstallManager *iface,
                                                                HSTRING package_family_name,
                                                                IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager(iface);
    struct app_install_item_params params = { 0 };
    IAppInstallItem *item = NULL;
    HRESULT hr;

    TRACE("iface %p, pfn %s, operation %p.\n", iface, debugstr_hstring(package_family_name), operation);
    if (!operation) return E_POINTER;

    params.product_id = package_family_name;
    params.package_family_name = package_family_name;
    params.install_type = AppInstallType_Update;
    params.is_user_initiated = TRUE;

    hr = manager_track_new_item(impl, &params, &item);
    if (FAILED(hr)) return hr;

    hr = async_op_item_create(item, S_OK, operation);
    IAppInstallItem_Release(item);
    return hr;
}

static HRESULT WINAPI manager_SearchForUpdatesAsync(IAppInstallManager *iface, HSTRING product_id,
                                                    HSTRING sku_id,
                                                    IAsyncOperation_AppInstallItem **operation)
{
    TRACE("iface %p, product_id %s, sku_id %s, operation %p.\n",
          iface, debugstr_hstring(product_id), debugstr_hstring(sku_id), operation);
    return async_op_item_create(NULL, S_OK, operation);
}

static HRESULT WINAPI manager_SearchForAllUpdatesAsync(IAppInstallManager *iface,
                                                       IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    IVectorView_AppInstallItem *empty = NULL;
    HRESULT hr;

    TRACE("iface %p, operation %p.\n", iface, operation);
    if (!operation) return E_POINTER;

    hr = item_vector_view_create(NULL, 0, &empty);
    if (FAILED(hr)) return hr;

    hr = async_op_items_create(empty, S_OK, operation);
    IVectorView_AppInstallItem_Release(empty);
    return hr;
}

static HRESULT WINAPI manager_IsStoreBlockedByPolicyAsync(IAppInstallManager *iface,
                                                          HSTRING store_client_name,
                                                          HSTRING store_client_publisher,
                                                          IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, client %s, publisher %s, operation %p.\n",
          iface, debugstr_hstring(store_client_name), debugstr_hstring(store_client_publisher), operation);
    return async_op_boolean_create(FALSE, S_OK, operation);
}

static HRESULT WINAPI manager_GetIsAppAllowedToInstallAsync(IAppInstallManager *iface, HSTRING product_id,
                                                            IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, product_id %s, operation %p.\n", iface, debugstr_hstring(product_id), operation);
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static const IAppInstallManagerVtbl manager_vtbl =
{
    manager_QueryInterface,
    manager_AddRef,
    manager_Release,
    manager_GetIids,
    manager_GetRuntimeClassName,
    manager_GetTrustLevel,
    manager_get_AppInstallItems,
    manager_Cancel,
    manager_Pause,
    manager_Restart,
    manager_add_ItemCompleted,
    manager_remove_ItemCompleted,
    manager_add_ItemStatusChanged,
    manager_remove_ItemStatusChanged,
    manager_get_AutoUpdateSetting,
    manager_put_AutoUpdateSetting,
    manager_get_AcquisitionIdentity,
    manager_put_AcquisitionIdentity,
    manager_GetIsApplicableAsync,
    manager_StartAppInstallAsync,
    manager_UpdateAppByPackageFamilyNameAsync,
    manager_SearchForUpdatesAsync,
    manager_SearchForAllUpdatesAsync,
    manager_IsStoreBlockedByPolicyAsync,
    manager_GetIsAppAllowedToInstallAsync,
};

/* ============================================================================
 * IAppInstallManager2
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager2, IAppInstallManager2, struct app_install_manager, IAppInstallManager_iface)

static HRESULT WINAPI manager2_StartAppInstallWithTelemetryAsync(
    IAppInstallManager2 *iface, HSTRING product_id, HSTRING sku_id, boolean repair,
    boolean force_use_of_non_removable_storage, HSTRING catalog_id, HSTRING bundle_id,
    HSTRING correlation_vector, IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_StartAppInstallAsync(&impl->IAppInstallManager_iface, product_id, sku_id, repair,
                                        force_use_of_non_removable_storage, operation);
}

static HRESULT WINAPI manager2_UpdateAppByPackageFamilyNameWithTelemetryAsync(
    IAppInstallManager2 *iface, HSTRING package_family_name, HSTRING correlation_vector,
    IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_UpdateAppByPackageFamilyNameAsync(&impl->IAppInstallManager_iface, package_family_name, operation);
}

static HRESULT WINAPI manager2_SearchForUpdatesWithTelemetryAsync(
    IAppInstallManager2 *iface, HSTRING product_id, HSTRING sku_id, HSTRING catalog_id,
    HSTRING correlation_vector, IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_SearchForUpdatesAsync(&impl->IAppInstallManager_iface, product_id, sku_id, operation);
}

static HRESULT WINAPI manager2_SearchForAllUpdatesWithTelemetryAsync(
    IAppInstallManager2 *iface, HSTRING correlation_vector,
    IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_SearchForAllUpdatesAsync(&impl->IAppInstallManager_iface, operation);
}

static HRESULT WINAPI manager2_GetIsAppAllowedToInstallWithTelemetryAsync(
    IAppInstallManager2 *iface, HSTRING product_id, HSTRING sku_id, HSTRING catalog_id,
    HSTRING correlation_vector, IAsyncOperation_boolean **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_GetIsAppAllowedToInstallAsync(&impl->IAppInstallManager_iface, product_id, operation);
}

static HRESULT WINAPI manager2_CancelWithTelemetry(IAppInstallManager2 *iface, HSTRING product_id,
                                                   HSTRING correlation_vector)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_Cancel(&impl->IAppInstallManager_iface, product_id);
}

static HRESULT WINAPI manager2_PauseWithTelemetry(IAppInstallManager2 *iface, HSTRING product_id,
                                                  HSTRING correlation_vector)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_Pause(&impl->IAppInstallManager_iface, product_id);
}

static HRESULT WINAPI manager2_RestartWithTelemetry(IAppInstallManager2 *iface, HSTRING product_id,
                                                    HSTRING correlation_vector)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager2(iface);
    return manager_Restart(&impl->IAppInstallManager_iface, product_id);
}

static const IAppInstallManager2Vtbl manager2_vtbl =
{
    manager2_QueryInterface,
    manager2_AddRef,
    manager2_Release,
    manager2_GetIids,
    manager2_GetRuntimeClassName,
    manager2_GetTrustLevel,
    manager2_StartAppInstallWithTelemetryAsync,
    manager2_UpdateAppByPackageFamilyNameWithTelemetryAsync,
    manager2_SearchForUpdatesWithTelemetryAsync,
    manager2_SearchForAllUpdatesWithTelemetryAsync,
    manager2_GetIsAppAllowedToInstallWithTelemetryAsync,
    manager2_CancelWithTelemetry,
    manager2_PauseWithTelemetry,
    manager2_RestartWithTelemetry,
};

/* ============================================================================
 * IAppInstallManager3
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager3, IAppInstallManager3, struct app_install_manager, IAppInstallManager_iface)

static HRESULT start_product_install_common(struct app_install_manager *impl, IUser *user,
                                            HSTRING product_id, boolean repair,
                                            IAppInstallOptions *options,
                                            IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_item_params params = { 0 };
    IAppInstallItem *item = NULL;
    IVectorView_AppInstallItem *view = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;

    if (options && !repair)
        IAppInstallOptions_get_Repair(options, &repair);

    params.product_id = product_id;
    params.install_type = repair ? AppInstallType_Repair : AppInstallType_Install;
    params.is_user_initiated = TRUE;
    params.user = user;
    params.options = options;

    hr = manager_track_new_item(impl, &params, &item);
    if (FAILED(hr)) return hr;

    hr = item_vector_view_create(&item, 1, &view);
    IAppInstallItem_Release(item);
    if (FAILED(hr)) return hr;

    hr = async_op_items_create(view, S_OK, operation);
    IVectorView_AppInstallItem_Release(view);
    return hr;
}

static HRESULT WINAPI manager3_StartProductInstallAsync(
    IAppInstallManager3 *iface, HSTRING product_id, HSTRING catalog_id, HSTRING flight_id,
    HSTRING client_id, boolean repair, boolean force_use_of_non_removable_storage,
    HSTRING correlation_vector, IPackageVolume *target_volume,
    IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager3(iface);
    TRACE("iface %p, product_id %s, repair %d, target_volume %p.\n",
          iface, debugstr_hstring(product_id), repair, target_volume);
    return start_product_install_common(impl, NULL, product_id, repair, NULL, operation);
}

static HRESULT WINAPI manager3_StartProductInstallForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING product_id, HSTRING catalog_id,
    HSTRING flight_id, HSTRING client_id, boolean repair,
    boolean force_use_of_non_removable_storage, HSTRING correlation_vector,
    IPackageVolume *target_volume, IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager3(iface);
    TRACE("iface %p, user %p, product_id %s, repair %d.\n",
          iface, user, debugstr_hstring(product_id), repair);
    return start_product_install_common(impl, user, product_id, repair, NULL, operation);
}

static HRESULT WINAPI manager3_UpdateAppByPackageFamilyNameForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING package_family_name,
    HSTRING correlation_vector, IAsyncOperation_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager3(iface);
    struct app_install_item_params params = { 0 };
    IAppInstallItem *item = NULL;
    HRESULT hr;

    TRACE("iface %p, user %p, pfn %s.\n", iface, user, debugstr_hstring(package_family_name));
    if (!operation) return E_POINTER;

    params.product_id = package_family_name;
    params.package_family_name = package_family_name;
    params.install_type = AppInstallType_Update;
    params.is_user_initiated = TRUE;
    params.user = user;

    hr = manager_track_new_item(impl, &params, &item);
    if (FAILED(hr)) return hr;

    hr = async_op_item_create(item, S_OK, operation);
    IAppInstallItem_Release(item);
    return hr;
}

static HRESULT WINAPI manager3_SearchForUpdatesForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING product_id, HSTRING sku_id,
    HSTRING catalog_id, HSTRING correlation_vector, IAsyncOperation_AppInstallItem **operation)
{
    return async_op_item_create(NULL, S_OK, operation);
}

static HRESULT WINAPI manager3_SearchForAllUpdatesForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING correlation_vector,
    IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager3(iface);
    return manager_SearchForAllUpdatesAsync(&impl->IAppInstallManager_iface, operation);
}

static HRESULT WINAPI manager3_GetIsAppAllowedToInstallForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING product_id, HSTRING sku_id,
    HSTRING catalog_id, HSTRING correlation_vector, IAsyncOperation_boolean **operation)
{
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static HRESULT WINAPI manager3_GetIsApplicableForUserAsync(
    IAppInstallManager3 *iface, IUser *user, HSTRING product_id, HSTRING sku_id,
    IAsyncOperation_boolean **operation)
{
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static HRESULT WINAPI manager3_MoveToFrontOfDownloadQueue(IAppInstallManager3 *iface,
                                                          HSTRING product_id,
                                                          HSTRING correlation_vector)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager3(iface);
    struct tracked_item_entry *entry;

    TRACE("iface %p, product_id %s, cv %s.\n",
          iface, debugstr_hstring(product_id), debugstr_hstring(correlation_vector));

    EnterCriticalSection(&impl->cs);
    LIST_FOR_EACH_ENTRY(entry, &impl->active_items, struct tracked_item_entry, entry)
    {
        if (app_install_item_matches_product(entry->item, product_id))
        {
            list_remove(&entry->entry);
            list_add_head(&impl->active_items, &entry->entry);
            break;
        }
    }
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppInstallManager3Vtbl manager3_vtbl =
{
    manager3_QueryInterface,
    manager3_AddRef,
    manager3_Release,
    manager3_GetIids,
    manager3_GetRuntimeClassName,
    manager3_GetTrustLevel,
    manager3_StartProductInstallAsync,
    manager3_StartProductInstallForUserAsync,
    manager3_UpdateAppByPackageFamilyNameForUserAsync,
    manager3_SearchForUpdatesForUserAsync,
    manager3_SearchForAllUpdatesForUserAsync,
    manager3_GetIsAppAllowedToInstallForUserAsync,
    manager3_GetIsApplicableForUserAsync,
    manager3_MoveToFrontOfDownloadQueue,
};

/* ============================================================================
 * IAppInstallManager4
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager4, IAppInstallManager4, struct app_install_manager, IAppInstallManager_iface)

static HRESULT get_entitlement_common(HSTRING store_id, IAsyncOperation_GetEntitlementResult **operation)
{
    IGetEntitlementResult *result = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;

    hr = get_entitlement_result_create(GetEntitlementStatus_Succeeded, FALSE, L"", L"", L"", &result);
    if (FAILED(hr)) return hr;

    hr = async_op_entitlement_create(result, S_OK, operation);
    IGetEntitlementResult_Release(result);
    return hr;
}

static HRESULT WINAPI manager4_GetFreeUserEntitlementAsync(
    IAppInstallManager4 *iface, HSTRING store_id, HSTRING campaign_id, HSTRING correlation_vector,
    IAsyncOperation_GetEntitlementResult **operation)
{
    TRACE("iface %p, store_id %s, campaign_id %s.\n",
          iface, debugstr_hstring(store_id), debugstr_hstring(campaign_id));
    return get_entitlement_common(store_id, operation);
}

static HRESULT WINAPI manager4_GetFreeUserEntitlementForUserAsync(
    IAppInstallManager4 *iface, IUser *user, HSTRING store_id, HSTRING campaign_id,
    HSTRING correlation_vector, IAsyncOperation_GetEntitlementResult **operation)
{
    TRACE("iface %p, user %p, store_id %s.\n", iface, user, debugstr_hstring(store_id));
    return get_entitlement_common(store_id, operation);
}

static HRESULT WINAPI manager4_GetFreeDeviceEntitlementAsync(
    IAppInstallManager4 *iface, HSTRING store_id, HSTRING campaign_id, HSTRING correlation_vector,
    IAsyncOperation_GetEntitlementResult **operation)
{
    TRACE("iface %p, store_id %s, campaign_id %s.\n",
          iface, debugstr_hstring(store_id), debugstr_hstring(campaign_id));
    return get_entitlement_common(store_id, operation);
}

static const IAppInstallManager4Vtbl manager4_vtbl =
{
    manager4_QueryInterface,
    manager4_AddRef,
    manager4_Release,
    manager4_GetIids,
    manager4_GetRuntimeClassName,
    manager4_GetTrustLevel,
    manager4_GetFreeUserEntitlementAsync,
    manager4_GetFreeUserEntitlementForUserAsync,
    manager4_GetFreeDeviceEntitlementAsync,
};

/* ============================================================================
 * IAppInstallManager5
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager5, IAppInstallManager5, struct app_install_manager, IAppInstallManager_iface)

static HRESULT WINAPI manager5_get_AppInstallItemsWithGroupSupport(
    IAppInstallManager5 *iface, IVectorView_AppInstallItem **value)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager5(iface);
    return manager_snapshot_items(impl, value);
}

static const IAppInstallManager5Vtbl manager5_vtbl =
{
    manager5_QueryInterface,
    manager5_AddRef,
    manager5_Release,
    manager5_GetIids,
    manager5_GetRuntimeClassName,
    manager5_GetTrustLevel,
    manager5_get_AppInstallItemsWithGroupSupport,
};

/* ============================================================================
 * IAppInstallManager6
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager6, IAppInstallManager6, struct app_install_manager, IAppInstallManager_iface)

static HRESULT WINAPI manager6_SearchForAllUpdatesWithUpdateOptionsAsync(
    IAppInstallManager6 *iface, HSTRING correlation_vector, HSTRING client_id,
    IAppUpdateOptions *update_options, IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager6(iface);
    return manager_SearchForAllUpdatesAsync(&impl->IAppInstallManager_iface, operation);
}

static HRESULT WINAPI manager6_SearchForAllUpdatesWithUpdateOptionsForUserAsync(
    IAppInstallManager6 *iface, IUser *user, HSTRING correlation_vector, HSTRING client_id,
    IAppUpdateOptions *update_options, IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager6(iface);
    return manager_SearchForAllUpdatesAsync(&impl->IAppInstallManager_iface, operation);
}

static HRESULT WINAPI manager6_SearchForUpdatesWithUpdateOptionsAsync(
    IAppInstallManager6 *iface, HSTRING product_id, HSTRING sku_id, HSTRING correlation_vector,
    HSTRING client_id, IAppUpdateOptions *update_options, IAsyncOperation_AppInstallItem **operation)
{
    return async_op_item_create(NULL, S_OK, operation);
}

static HRESULT WINAPI manager6_SearchForUpdatesWithUpdateOptionsForUserAsync(
    IAppInstallManager6 *iface, IUser *user, HSTRING product_id, HSTRING sku_id,
    HSTRING correlation_vector, HSTRING client_id, IAppUpdateOptions *update_options,
    IAsyncOperation_AppInstallItem **operation)
{
    return async_op_item_create(NULL, S_OK, operation);
}

static HRESULT WINAPI manager6_StartProductInstallWithOptionsAsync(
    IAppInstallManager6 *iface, HSTRING product_id, HSTRING flight_id, HSTRING client_id,
    HSTRING correlation_vector, IAppInstallOptions *install_options,
    IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager6(iface);
    TRACE("iface %p, product_id %s, options %p.\n", iface, debugstr_hstring(product_id), install_options);
    return start_product_install_common(impl, NULL, product_id, FALSE, install_options, operation);
}

static HRESULT WINAPI manager6_StartProductInstallWithOptionsForUserAsync(
    IAppInstallManager6 *iface, IUser *user, HSTRING product_id, HSTRING flight_id, HSTRING client_id,
    HSTRING correlation_vector, IAppInstallOptions *install_options,
    IAsyncOperation_IVectorView_AppInstallItem **operation)
{
    struct app_install_manager *impl = impl_from_IAppInstallManager6(iface);
    TRACE("iface %p, user %p, product_id %s, options %p.\n",
          iface, user, debugstr_hstring(product_id), install_options);
    return start_product_install_common(impl, user, product_id, FALSE, install_options, operation);
}

static HRESULT WINAPI manager6_GetIsPackageIdentityAllowedToInstallAsync(
    IAppInstallManager6 *iface, HSTRING correlation_vector, HSTRING package_identity_name,
    HSTRING publisher_certificate_name, IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, identity %s, publisher %s.\n",
          iface, debugstr_hstring(package_identity_name), debugstr_hstring(publisher_certificate_name));
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static HRESULT WINAPI manager6_GetIsPackageIdentityAllowedToInstallForUserAsync(
    IAppInstallManager6 *iface, IUser *user, HSTRING correlation_vector,
    HSTRING package_identity_name, HSTRING publisher_certificate_name,
    IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, user %p, identity %s, publisher %s.\n",
          iface, user, debugstr_hstring(package_identity_name), debugstr_hstring(publisher_certificate_name));
    return async_op_boolean_create(TRUE, S_OK, operation);
}

static const IAppInstallManager6Vtbl manager6_vtbl =
{
    manager6_QueryInterface,
    manager6_AddRef,
    manager6_Release,
    manager6_GetIids,
    manager6_GetRuntimeClassName,
    manager6_GetTrustLevel,
    manager6_SearchForAllUpdatesWithUpdateOptionsAsync,
    manager6_SearchForAllUpdatesWithUpdateOptionsForUserAsync,
    manager6_SearchForUpdatesWithUpdateOptionsAsync,
    manager6_SearchForUpdatesWithUpdateOptionsForUserAsync,
    manager6_StartProductInstallWithOptionsAsync,
    manager6_StartProductInstallWithOptionsForUserAsync,
    manager6_GetIsPackageIdentityAllowedToInstallAsync,
    manager6_GetIsPackageIdentityAllowedToInstallForUserAsync,
};

/* ============================================================================
 * IAppInstallManager7
 * ============================================================================ */

DEFINE_IINSPECTABLE(manager7, IAppInstallManager7, struct app_install_manager, IAppInstallManager_iface)

static HRESULT WINAPI manager7_get_CanInstallForAllUsers(IAppInstallManager7 *iface, boolean *value)
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}

static const IAppInstallManager7Vtbl manager7_vtbl =
{
    manager7_QueryInterface,
    manager7_AddRef,
    manager7_Release,
    manager7_GetIids,
    manager7_GetRuntimeClassName,
    manager7_GetTrustLevel,
    manager7_get_CanInstallForAllUsers,
};

/* ============================================================================
 * AppInstallManager Activation Factory
 * ============================================================================ */

static HRESULT WINAPI manager_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = iface;
        IActivationFactory_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI manager_factory_AddRef(IActivationFactory *iface)
{
    installservice_lock_module();
    return 2;
}

static ULONG WINAPI manager_factory_Release(IActivationFactory *iface)
{
    installservice_unlock_module();
    return 1;
}

static HRESULT WINAPI manager_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI manager_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI manager_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI manager_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct app_install_manager *impl;

    if (!instance) return E_POINTER;
    *instance = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppInstallManager_iface.lpVtbl = &manager_vtbl;
    impl->IAppInstallManager2_iface.lpVtbl = &manager2_vtbl;
    impl->IAppInstallManager3_iface.lpVtbl = &manager3_vtbl;
    impl->IAppInstallManager4_iface.lpVtbl = &manager4_vtbl;
    impl->IAppInstallManager5_iface.lpVtbl = &manager5_vtbl;
    impl->IAppInstallManager6_iface.lpVtbl = &manager6_vtbl;
    impl->IAppInstallManager7_iface.lpVtbl = &manager7_vtbl;
    impl->ref = 1;
    InitializeCriticalSection(&impl->cs);
    list_init(&impl->active_items);
    list_init(&impl->completed_handlers);
    list_init(&impl->status_changed_handlers);

    installservice_lock_module();
    *instance = (IInspectable *)&impl->IAppInstallManager_iface;
    return S_OK;
}

static const IActivationFactoryVtbl manager_factory_vtbl =
{
    manager_factory_QueryInterface,
    manager_factory_AddRef,
    manager_factory_Release,
    manager_factory_GetIids,
    manager_factory_GetRuntimeClassName,
    manager_factory_GetTrustLevel,
    manager_factory_ActivateInstance,
};

static IActivationFactory manager_factory_obj = { &manager_factory_vtbl };
IActivationFactory *app_install_manager_factory = &manager_factory_obj;
