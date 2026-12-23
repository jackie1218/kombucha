/*
 * Microsoft Store Install Service (InstallService.dll) - DLL entrypoints & OOP/internal factories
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

#include "initguid.h"
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

LONG installservice_module_ref = 0;

/* CLSID_InstallServiceUserBroker: {082bc1fc-591a-4a9e-9d90-8ab689f49519} */
DEFINE_GUID(CLSID_InstallServiceUserBroker,
            0x082bc1fc, 0x591a, 0x4a9e, 0x9d, 0x90, 0x8a, 0xb6, 0x89, 0xf4, 0x95, 0x19);

static const WCHAR class_install_app_infoW[] =
    L"Windows.ApplicationModel.Store.Preview.InstallControl.Internal.InstallAppInfo";
static const WCHAR class_install_service_controlW[] =
    L"Windows.Internal.InstallService.Control.InstallServiceControl";
static const WCHAR class_wu_install_controlW[] =
    L"WindowsUpdate.Internal.InstallControl";
static const WCHAR class_wu_app_offload_settingsW[] =
    L"WindowsUpdate.Internal.AppOffloadSettings";

HRESULT installservice_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

/* ============================================================================
 * Clean-room OOP / internal WinRT class stub object & factory
 * (InstallAppInfo, InstallServiceControl, WindowsUpdate.Internal.*)
 * ============================================================================ */

struct internal_object
{
    IInspectable IInspectable_iface;
    LONG ref;
    const WCHAR *class_name;
};

static inline struct internal_object *impl_from_internal_IInspectable(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct internal_object, IInspectable_iface);
}

static HRESULT WINAPI internal_obj_QueryInterface(IInspectable *iface, REFIID iid, void **out)
{
    struct internal_object *impl = impl_from_internal_IInspectable(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &impl->IInspectable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s: interface %s not implemented, returning E_NOINTERFACE.\n",
          debugstr_w(impl->class_name), debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI internal_obj_AddRef(IInspectable *iface)
{
    struct internal_object *impl = impl_from_internal_IInspectable(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI internal_obj_Release(IInspectable *iface)
{
    struct internal_object *impl = impl_from_internal_IInspectable(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI internal_obj_GetIids(IInspectable *iface, ULONG *iid_count, IID **iids)
{
    return installservice_alloc_iids(NULL, 0, iid_count, iids);
}

static HRESULT WINAPI internal_obj_GetRuntimeClassName(IInspectable *iface, HSTRING *class_name)
{
    struct internal_object *impl = impl_from_internal_IInspectable(iface);
    if (!class_name) return E_POINTER;
    return WindowsCreateString(impl->class_name, wcslen(impl->class_name), class_name);
}

static HRESULT WINAPI internal_obj_GetTrustLevel(IInspectable *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static const IInspectableVtbl internal_obj_vtbl =
{
    internal_obj_QueryInterface,
    internal_obj_AddRef,
    internal_obj_Release,
    internal_obj_GetIids,
    internal_obj_GetRuntimeClassName,
    internal_obj_GetTrustLevel,
};

struct internal_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
};

static inline struct internal_factory *impl_from_internal_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct internal_factory, IActivationFactory_iface);
}

static HRESULT WINAPI internal_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct internal_factory *impl = impl_from_internal_factory(iface);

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

    FIXME("%s factory: interface %s not implemented, returning E_NOINTERFACE.\n",
          debugstr_w(impl->class_name), debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI internal_factory_AddRef(IActivationFactory *iface)
{
    installservice_lock_module();
    return 2;
}

static ULONG WINAPI internal_factory_Release(IActivationFactory *iface)
{
    installservice_unlock_module();
    return 1;
}

static HRESULT WINAPI internal_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI internal_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI internal_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI internal_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct internal_factory *factory = impl_from_internal_factory(iface);
    struct internal_object *obj;

    TRACE("class %s, instance %p.\n", debugstr_w(factory->class_name), instance);

    if (!instance) return E_POINTER;
    *instance = NULL;

    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;

    obj->IInspectable_iface.lpVtbl = &internal_obj_vtbl;
    obj->ref = 1;
    obj->class_name = factory->class_name;

    installservice_lock_module();
    *instance = &obj->IInspectable_iface;
    return S_OK;
}

static const IActivationFactoryVtbl internal_factory_vtbl =
{
    internal_factory_QueryInterface,
    internal_factory_AddRef,
    internal_factory_Release,
    internal_factory_GetIids,
    internal_factory_GetRuntimeClassName,
    internal_factory_GetTrustLevel,
    internal_factory_ActivateInstance,
};

static struct internal_factory install_app_info_factory =
    { { &internal_factory_vtbl }, class_install_app_infoW };
static struct internal_factory install_service_control_factory =
    { { &internal_factory_vtbl }, class_install_service_controlW };
static struct internal_factory wu_install_control_factory =
    { { &internal_factory_vtbl }, class_wu_install_controlW };
static struct internal_factory wu_app_offload_settings_factory =
    { { &internal_factory_vtbl }, class_wu_app_offload_settingsW };

/* ============================================================================
 * COM User Broker IClassFactory ({082bc1fc-591a-4a9e-9d90-8ab689f49519})
 * ============================================================================ */

static HRESULT WINAPI broker_cf_QueryInterface(IClassFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IClassFactory))
    {
        *out = iface;
        IClassFactory_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI broker_cf_AddRef(IClassFactory *iface)
{
    installservice_lock_module();
    return 2;
}

static ULONG WINAPI broker_cf_Release(IClassFactory *iface)
{
    installservice_unlock_module();
    return 1;
}

static HRESULT WINAPI broker_cf_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID iid, void **out)
{
    struct internal_object *obj;
    HRESULT hr;

    TRACE("outer %p, iid %s, out %p.\n", outer, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;

    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;

    obj->IInspectable_iface.lpVtbl = &internal_obj_vtbl;
    obj->ref = 1;
    obj->class_name = L"InstallServiceUserBroker";
    installservice_lock_module();

    hr = IInspectable_QueryInterface(&obj->IInspectable_iface, iid, out);
    IInspectable_Release(&obj->IInspectable_iface);
    return hr;
}

static HRESULT WINAPI broker_cf_LockServer(IClassFactory *iface, BOOL lock)
{
    if (lock) installservice_lock_module();
    else installservice_unlock_module();
    return S_OK;
}

static const IClassFactoryVtbl broker_cf_vtbl =
{
    broker_cf_QueryInterface,
    broker_cf_AddRef,
    broker_cf_Release,
    broker_cf_CreateInstance,
    broker_cf_LockServer,
};

static IClassFactory broker_class_factory = { &broker_cf_vtbl };

/* ============================================================================
 * Standard DLL exports
 * ============================================================================ */

/***********************************************************************
 *      DllCanUnloadNow (installservice.2)
 */
HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", installservice_module_ref);
    return installservice_module_ref ? S_FALSE : S_OK;
}

/***********************************************************************
 *      DllGetActivationFactory (installservice.3)
 */
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_POINTER;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallManager))
        return IActivationFactory_QueryInterface(app_install_manager_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppInstallOptions))
        return IActivationFactory_QueryInterface(app_install_options_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_InstallControl_AppUpdateOptions))
        return IActivationFactory_QueryInterface(app_update_options_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, class_install_app_infoW))
        return IActivationFactory_QueryInterface(&install_app_info_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, class_install_service_controlW))
        return IActivationFactory_QueryInterface(&install_service_control_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, class_wu_install_controlW))
        return IActivationFactory_QueryInterface(&wu_install_control_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, class_wu_app_offload_settingsW))
        return IActivationFactory_QueryInterface(&wu_app_offload_settings_factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)factory);

    WARN("Unknown activatable class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}

/***********************************************************************
 *      DllGetClassObject (installservice.4)
 */
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    TRACE("clsid %s, riid %s, out %p.\n", debugstr_guid(clsid), debugstr_guid(riid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(clsid, &CLSID_InstallServiceUserBroker))
        return IClassFactory_QueryInterface(&broker_class_factory, riid, out);

    FIXME("clsid %s not implemented.\n", debugstr_guid(clsid));
    return CLASS_E_CLASSNOTAVAILABLE;
}
