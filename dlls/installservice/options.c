/*
 * Microsoft Store Install Service (InstallService.dll) - AppInstallOptions & AppUpdateOptions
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

static HRESULT replace_hstring(HSTRING *dst, HSTRING src)
{
    HSTRING dup = NULL;
    HRESULT hr;

    if (src)
    {
        hr = WindowsDuplicateString(src, &dup);
        if (FAILED(hr)) return hr;
    }
    if (*dst) WindowsDeleteString(*dst);
    *dst = dup;
    return S_OK;
}

static HRESULT get_hstring(HSTRING src, HSTRING *out)
{
    if (!out) return E_POINTER;
    if (!src)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsDuplicateString(src, out);
}

/* ============================================================================
 * AppInstallOptions
 * ============================================================================ */

struct app_install_options
{
    IAppInstallOptions IAppInstallOptions_iface;
    IAppInstallOptions2 IAppInstallOptions2_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    HSTRING catalog_id;
    boolean force_use_of_non_removable_storage;
    boolean allow_forced_app_restart;
    boolean repair;
    IPackageVolume *target_volume;
    boolean launch_after_install;

    boolean pin_to_desktop_after_install;
    boolean pin_to_start_after_install;
    boolean pin_to_taskbar_after_install;
    AppInstallationToastNotificationMode completed_toast_mode;
    AppInstallationToastNotificationMode in_progress_toast_mode;
    boolean install_for_all_users;
    boolean stage_but_do_not_install;
    HSTRING campaign_id;
    HSTRING extended_campaign_id;
};

static inline struct app_install_options *impl_from_IAppInstallOptions(IAppInstallOptions *iface)
{
    return CONTAINING_RECORD(iface, struct app_install_options, IAppInstallOptions_iface);
}

static HRESULT WINAPI install_options_QueryInterface(IAppInstallOptions *iface, REFIID iid, void **out)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInstallOptions))
    {
        *out = &impl->IAppInstallOptions_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInstallOptions2))
    {
        *out = &impl->IAppInstallOptions2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI install_options_AddRef(IAppInstallOptions *iface)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI install_options_Release(IAppInstallOptions *iface)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->catalog_id) WindowsDeleteString(impl->catalog_id);
        if (impl->target_volume) IPackageVolume_Release(impl->target_volume);
        if (impl->campaign_id) WindowsDeleteString(impl->campaign_id);
        if (impl->extended_campaign_id) WindowsDeleteString(impl->extended_campaign_id);
        DeleteCriticalSection(&impl->cs);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI install_options_GetIids(IAppInstallOptions *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppInstallOptions, IID_IAppInstallOptions2 };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI install_options_GetRuntimeClassName(IAppInstallOptions *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallOptions,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallOptions),
                               class_name);
}

static HRESULT WINAPI install_options_GetTrustLevel(IAppInstallOptions *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI install_options_get_CatalogId(IAppInstallOptions *iface, HSTRING *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = get_hstring(impl->catalog_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_options_put_CatalogId(IAppInstallOptions *iface, HSTRING value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = replace_hstring(&impl->catalog_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_options_get_ForceUseOfNonRemovableStorage(IAppInstallOptions *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->force_use_of_non_removable_storage;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_put_ForceUseOfNonRemovableStorage(IAppInstallOptions *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    EnterCriticalSection(&impl->cs);
    impl->force_use_of_non_removable_storage = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_get_AllowForcedAppRestart(IAppInstallOptions *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->allow_forced_app_restart;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_put_AllowForcedAppRestart(IAppInstallOptions *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    EnterCriticalSection(&impl->cs);
    impl->allow_forced_app_restart = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_get_Repair(IAppInstallOptions *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->repair;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_put_Repair(IAppInstallOptions *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    EnterCriticalSection(&impl->cs);
    impl->repair = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_get_TargetVolume(IAppInstallOptions *iface, IPackageVolume **value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->target_volume;
    if (*value) IPackageVolume_AddRef(*value);
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_put_TargetVolume(IAppInstallOptions *iface, IPackageVolume *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    IPackageVolume *old;

    EnterCriticalSection(&impl->cs);
    old = impl->target_volume;
    impl->target_volume = value;
    if (value) IPackageVolume_AddRef(value);
    LeaveCriticalSection(&impl->cs);

    if (old) IPackageVolume_Release(old);
    return S_OK;
}

static HRESULT WINAPI install_options_get_LaunchAfterInstall(IAppInstallOptions *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->launch_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options_put_LaunchAfterInstall(IAppInstallOptions *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions(iface);
    EnterCriticalSection(&impl->cs);
    impl->launch_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppInstallOptionsVtbl install_options_vtbl =
{
    install_options_QueryInterface,
    install_options_AddRef,
    install_options_Release,
    install_options_GetIids,
    install_options_GetRuntimeClassName,
    install_options_GetTrustLevel,
    install_options_get_CatalogId,
    install_options_put_CatalogId,
    install_options_get_ForceUseOfNonRemovableStorage,
    install_options_put_ForceUseOfNonRemovableStorage,
    install_options_get_AllowForcedAppRestart,
    install_options_put_AllowForcedAppRestart,
    install_options_get_Repair,
    install_options_put_Repair,
    install_options_get_TargetVolume,
    install_options_put_TargetVolume,
    install_options_get_LaunchAfterInstall,
    install_options_put_LaunchAfterInstall,
};

DEFINE_IINSPECTABLE(install_options2, IAppInstallOptions2, struct app_install_options, IAppInstallOptions_iface)

static HRESULT WINAPI install_options2_get_PinToDesktopAfterInstall(IAppInstallOptions2 *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_desktop_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_PinToDesktopAfterInstall(IAppInstallOptions2 *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_desktop_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_PinToStartAfterInstall(IAppInstallOptions2 *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_start_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_PinToStartAfterInstall(IAppInstallOptions2 *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_start_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_PinToTaskbarAfterInstall(IAppInstallOptions2 *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->pin_to_taskbar_after_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_PinToTaskbarAfterInstall(IAppInstallOptions2 *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->pin_to_taskbar_after_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_CompletedInstallToastNotificationMode(
    IAppInstallOptions2 *iface, AppInstallationToastNotificationMode *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->completed_toast_mode;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_CompletedInstallToastNotificationMode(
    IAppInstallOptions2 *iface, AppInstallationToastNotificationMode value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->completed_toast_mode = value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_InstallInProgressToastNotificationMode(
    IAppInstallOptions2 *iface, AppInstallationToastNotificationMode *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->in_progress_toast_mode;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_InstallInProgressToastNotificationMode(
    IAppInstallOptions2 *iface, AppInstallationToastNotificationMode value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->in_progress_toast_mode = value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_InstallForAllUsers(IAppInstallOptions2 *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->install_for_all_users;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_InstallForAllUsers(IAppInstallOptions2 *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->install_for_all_users = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_StageButDoNotInstall(IAppInstallOptions2 *iface, boolean *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->stage_but_do_not_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_put_StageButDoNotInstall(IAppInstallOptions2 *iface, boolean value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->stage_but_do_not_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI install_options2_get_CampaignId(IAppInstallOptions2 *iface, HSTRING *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = get_hstring(impl->campaign_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_options2_put_CampaignId(IAppInstallOptions2 *iface, HSTRING value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = replace_hstring(&impl->campaign_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_options2_get_ExtendedCampaignId(IAppInstallOptions2 *iface, HSTRING *value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = get_hstring(impl->extended_campaign_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI install_options2_put_ExtendedCampaignId(IAppInstallOptions2 *iface, HSTRING value)
{
    struct app_install_options *impl = impl_from_IAppInstallOptions2(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = replace_hstring(&impl->extended_campaign_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static const IAppInstallOptions2Vtbl install_options2_vtbl =
{
    install_options2_QueryInterface,
    install_options2_AddRef,
    install_options2_Release,
    install_options2_GetIids,
    install_options2_GetRuntimeClassName,
    install_options2_GetTrustLevel,
    install_options2_get_PinToDesktopAfterInstall,
    install_options2_put_PinToDesktopAfterInstall,
    install_options2_get_PinToStartAfterInstall,
    install_options2_put_PinToStartAfterInstall,
    install_options2_get_PinToTaskbarAfterInstall,
    install_options2_put_PinToTaskbarAfterInstall,
    install_options2_get_CompletedInstallToastNotificationMode,
    install_options2_put_CompletedInstallToastNotificationMode,
    install_options2_get_InstallInProgressToastNotificationMode,
    install_options2_put_InstallInProgressToastNotificationMode,
    install_options2_get_InstallForAllUsers,
    install_options2_put_InstallForAllUsers,
    install_options2_get_StageButDoNotInstall,
    install_options2_put_StageButDoNotInstall,
    install_options2_get_CampaignId,
    install_options2_put_CampaignId,
    install_options2_get_ExtendedCampaignId,
    install_options2_put_ExtendedCampaignId,
};

static HRESULT WINAPI install_options_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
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

static ULONG WINAPI install_options_factory_AddRef(IActivationFactory *iface)
{
    installservice_lock_module();
    return 2;
}

static ULONG WINAPI install_options_factory_Release(IActivationFactory *iface)
{
    installservice_unlock_module();
    return 1;
}

static HRESULT WINAPI install_options_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI install_options_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI install_options_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI install_options_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct app_install_options *impl;

    if (!instance) return E_POINTER;
    *instance = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppInstallOptions_iface.lpVtbl = &install_options_vtbl;
    impl->IAppInstallOptions2_iface.lpVtbl = &install_options2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection(&impl->cs);

    installservice_lock_module();
    *instance = (IInspectable *)&impl->IAppInstallOptions_iface;
    return S_OK;
}

static const IActivationFactoryVtbl install_options_factory_vtbl =
{
    install_options_factory_QueryInterface,
    install_options_factory_AddRef,
    install_options_factory_Release,
    install_options_factory_GetIids,
    install_options_factory_GetRuntimeClassName,
    install_options_factory_GetTrustLevel,
    install_options_factory_ActivateInstance,
};

static IActivationFactory install_options_factory_obj = { &install_options_factory_vtbl };
IActivationFactory *app_install_options_factory = &install_options_factory_obj;

/* ============================================================================
 * AppUpdateOptions
 * ============================================================================ */

struct app_update_options
{
    IAppUpdateOptions IAppUpdateOptions_iface;
    IAppUpdateOptions2 IAppUpdateOptions2_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    HSTRING catalog_id;
    boolean allow_forced_app_restart;
    boolean auto_download_and_install;
};

static inline struct app_update_options *impl_from_IAppUpdateOptions(IAppUpdateOptions *iface)
{
    return CONTAINING_RECORD(iface, struct app_update_options, IAppUpdateOptions_iface);
}

static HRESULT WINAPI update_options_QueryInterface(IAppUpdateOptions *iface, REFIID iid, void **out)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppUpdateOptions))
    {
        *out = &impl->IAppUpdateOptions_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppUpdateOptions2))
    {
        *out = &impl->IAppUpdateOptions2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI update_options_AddRef(IAppUpdateOptions *iface)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI update_options_Release(IAppUpdateOptions *iface)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->catalog_id) WindowsDeleteString(impl->catalog_id);
        DeleteCriticalSection(&impl->cs);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI update_options_GetIids(IAppUpdateOptions *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppUpdateOptions, IID_IAppUpdateOptions2 };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI update_options_GetRuntimeClassName(IAppUpdateOptions *iface, HSTRING *class_name)
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppUpdateOptions,
                               wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppUpdateOptions),
                               class_name);
}

static HRESULT WINAPI update_options_GetTrustLevel(IAppUpdateOptions *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI update_options_get_CatalogId(IAppUpdateOptions *iface, HSTRING *value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = get_hstring(impl->catalog_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI update_options_put_CatalogId(IAppUpdateOptions *iface, HSTRING value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    HRESULT hr;
    EnterCriticalSection(&impl->cs);
    hr = replace_hstring(&impl->catalog_id, value);
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI update_options_get_AllowForcedAppRestart(IAppUpdateOptions *iface, boolean *value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->allow_forced_app_restart;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI update_options_put_AllowForcedAppRestart(IAppUpdateOptions *iface, boolean value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions(iface);
    EnterCriticalSection(&impl->cs);
    impl->allow_forced_app_restart = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppUpdateOptionsVtbl update_options_vtbl =
{
    update_options_QueryInterface,
    update_options_AddRef,
    update_options_Release,
    update_options_GetIids,
    update_options_GetRuntimeClassName,
    update_options_GetTrustLevel,
    update_options_get_CatalogId,
    update_options_put_CatalogId,
    update_options_get_AllowForcedAppRestart,
    update_options_put_AllowForcedAppRestart,
};

DEFINE_IINSPECTABLE(update_options2, IAppUpdateOptions2, struct app_update_options, IAppUpdateOptions_iface)

static HRESULT WINAPI update_options2_get_AutomaticallyDownloadAndInstallUpdateIfFound(
    IAppUpdateOptions2 *iface, boolean *value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions2(iface);
    if (!value) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    *value = impl->auto_download_and_install;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI update_options2_put_AutomaticallyDownloadAndInstallUpdateIfFound(
    IAppUpdateOptions2 *iface, boolean value)
{
    struct app_update_options *impl = impl_from_IAppUpdateOptions2(iface);
    EnterCriticalSection(&impl->cs);
    impl->auto_download_and_install = !!value;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static const IAppUpdateOptions2Vtbl update_options2_vtbl =
{
    update_options2_QueryInterface,
    update_options2_AddRef,
    update_options2_Release,
    update_options2_GetIids,
    update_options2_GetRuntimeClassName,
    update_options2_GetTrustLevel,
    update_options2_get_AutomaticallyDownloadAndInstallUpdateIfFound,
    update_options2_put_AutomaticallyDownloadAndInstallUpdateIfFound,
};

static HRESULT WINAPI update_options_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct app_update_options *impl;

    if (!instance) return E_POINTER;
    *instance = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAppUpdateOptions_iface.lpVtbl = &update_options_vtbl;
    impl->IAppUpdateOptions2_iface.lpVtbl = &update_options2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection(&impl->cs);

    installservice_lock_module();
    *instance = (IInspectable *)&impl->IAppUpdateOptions_iface;
    return S_OK;
}

static const IActivationFactoryVtbl update_options_factory_vtbl =
{
    install_options_factory_QueryInterface,
    install_options_factory_AddRef,
    install_options_factory_Release,
    install_options_factory_GetIids,
    install_options_factory_GetRuntimeClassName,
    install_options_factory_GetTrustLevel,
    update_options_factory_ActivateInstance,
};

static IActivationFactory update_options_factory_obj = { &update_options_factory_vtbl };
IActivationFactory *app_update_options_factory = &update_options_factory_obj;
