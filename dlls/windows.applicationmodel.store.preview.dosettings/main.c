/*
 * WinRT Windows.ApplicationModel.Store.Preview.DeliveryOptimizationSettings
 *
 * Copyright 2026 Kombucha contributors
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

#include <stdarg.h>
#include <stddef.h>

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winstring.h"
#include "objbase.h"
#include "activation.h"
#include "roapi.h"

#define WIDL_using_Windows_ApplicationModel_Store_Preview
#include "windows.applicationmodel.store.preview.dosettings.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dosettings);

static LONG module_ref = 0;

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

struct do_settings
{
    IDeliveryOptimizationSettings IDeliveryOptimizationSettings_iface;
    LONG ref;
    DeliveryOptimizationDownloadMode mode;
    DeliveryOptimizationDownloadModeSource source;
};

static inline struct do_settings *impl_from_IDeliveryOptimizationSettings(
        IDeliveryOptimizationSettings *iface)
{
    return CONTAINING_RECORD(iface, struct do_settings, IDeliveryOptimizationSettings_iface);
}

static HRESULT WINAPI do_settings_QueryInterface(IDeliveryOptimizationSettings *iface,
        REFIID iid, void **out)
{
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IDeliveryOptimizationSettings))
    {
        *out = iface;
        IDeliveryOptimizationSettings_AddRef(iface);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI do_settings_AddRef(IDeliveryOptimizationSettings *iface)
{
    struct do_settings *impl = impl_from_IDeliveryOptimizationSettings(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI do_settings_Release(IDeliveryOptimizationSettings *iface)
{
    struct do_settings *impl = impl_from_IDeliveryOptimizationSettings(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        HeapFree(GetProcessHeap(), 0, impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI do_settings_GetIids(IDeliveryOptimizationSettings *iface,
        ULONG *iid_count, IID **iids)
{
    static const IID list[] = { IID_IDeliveryOptimizationSettings };
    return alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI do_settings_GetRuntimeClassName(IDeliveryOptimizationSettings *iface,
        HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Store_Preview_DeliveryOptimizationSettings,
            wcslen(RuntimeClass_Windows_ApplicationModel_Store_Preview_DeliveryOptimizationSettings),
            class_name);
}

static HRESULT WINAPI do_settings_GetTrustLevel(IDeliveryOptimizationSettings *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI do_settings_get_DownloadMode(IDeliveryOptimizationSettings *iface,
        DeliveryOptimizationDownloadMode *value)
{
    struct do_settings *impl = impl_from_IDeliveryOptimizationSettings(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->mode;
    return S_OK;
}

static HRESULT WINAPI do_settings_get_DownloadModeSource(IDeliveryOptimizationSettings *iface,
        DeliveryOptimizationDownloadModeSource *value)
{
    struct do_settings *impl = impl_from_IDeliveryOptimizationSettings(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->source;
    return S_OK;
}

static const struct IDeliveryOptimizationSettingsVtbl do_settings_vtbl =
{
    do_settings_QueryInterface,
    do_settings_AddRef,
    do_settings_Release,
    do_settings_GetIids,
    do_settings_GetRuntimeClassName,
    do_settings_GetTrustLevel,
    do_settings_get_DownloadMode,
    do_settings_get_DownloadModeSource,
};

static void read_policy_settings(DeliveryOptimizationDownloadMode *mode,
        DeliveryOptimizationDownloadModeSource *source)
{
    HKEY hkey = NULL;
    DWORD policy_val = 0, type = 0, size = sizeof(policy_val);

    *mode = DeliveryOptimizationDownloadMode_HttpOnly;
    *source = DeliveryOptimizationDownloadModeSource_Default;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization",
            0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(hkey, L"DODownloadMode", NULL, &type,
                (BYTE *)&policy_val, &size) == ERROR_SUCCESS &&
            type == REG_DWORD && size == sizeof(DWORD))
        {
            switch (policy_val)
            {
            case 0:
                *mode = DeliveryOptimizationDownloadMode_HttpOnly;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            case 1:
                *mode = DeliveryOptimizationDownloadMode_Lan;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            case 2:
                *mode = DeliveryOptimizationDownloadMode_Group;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            case 3:
                *mode = DeliveryOptimizationDownloadMode_Internet;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            case 99:
                *mode = DeliveryOptimizationDownloadMode_Simple;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            case 100:
                *mode = DeliveryOptimizationDownloadMode_Bypass;
                *source = DeliveryOptimizationDownloadModeSource_Policy;
                break;
            default:
                WARN("unknown DODownloadMode policy value %lu, using default\n", policy_val);
                break;
            }
        }
        RegCloseKey(hkey);
    }
}

struct do_settings_factory
{
    IActivationFactory IActivationFactory_iface;
    IDeliveryOptimizationSettingsStatics IDeliveryOptimizationSettingsStatics_iface;
    LONG ref;
};

static inline struct do_settings_factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct do_settings_factory, IActivationFactory_iface);
}

static inline struct do_settings_factory *impl_from_IDeliveryOptimizationSettingsStatics(
        IDeliveryOptimizationSettingsStatics *iface)
{
    return CONTAINING_RECORD(iface, struct do_settings_factory,
            IDeliveryOptimizationSettingsStatics_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct do_settings_factory *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDeliveryOptimizationSettingsStatics))
    {
        *out = &impl->IDeliveryOptimizationSettingsStatics_iface;
        IDeliveryOptimizationSettingsStatics_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    struct do_settings_factory *impl = impl_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    struct do_settings_factory *impl = impl_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    static const IID list[] = { IID_IActivationFactory, IID_IDeliveryOptimizationSettingsStatics };
    return alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

static HRESULT WINAPI statics_QueryInterface(IDeliveryOptimizationSettingsStatics *iface,
        REFIID iid, void **out)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_QueryInterface(&impl->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI statics_AddRef(IDeliveryOptimizationSettingsStatics *iface)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_AddRef(&impl->IActivationFactory_iface);
}

static ULONG WINAPI statics_Release(IDeliveryOptimizationSettingsStatics *iface)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_Release(&impl->IActivationFactory_iface);
}

static HRESULT WINAPI statics_GetIids(IDeliveryOptimizationSettingsStatics *iface,
        ULONG *iid_count, IID **iids)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_GetIids(&impl->IActivationFactory_iface, iid_count, iids);
}

static HRESULT WINAPI statics_GetRuntimeClassName(IDeliveryOptimizationSettingsStatics *iface,
        HSTRING *class_name)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_GetRuntimeClassName(&impl->IActivationFactory_iface, class_name);
}

static HRESULT WINAPI statics_GetTrustLevel(IDeliveryOptimizationSettingsStatics *iface,
        TrustLevel *trust_level)
{
    struct do_settings_factory *impl = impl_from_IDeliveryOptimizationSettingsStatics(iface);
    return IActivationFactory_GetTrustLevel(&impl->IActivationFactory_iface, trust_level);
}

static HRESULT WINAPI statics_GetCurrentSettings(IDeliveryOptimizationSettingsStatics *iface,
        IDeliveryOptimizationSettings **result)
{
    struct do_settings *impl;

    TRACE("iface %p, result %p.\n", iface, result);

    if (!result) return E_INVALIDARG;
    *result = NULL;

    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IDeliveryOptimizationSettings_iface.lpVtbl = &do_settings_vtbl;
    impl->ref = 1;
    read_policy_settings(&impl->mode, &impl->source);
    InterlockedIncrement(&module_ref);

    *result = &impl->IDeliveryOptimizationSettings_iface;
    return S_OK;
}

static const struct IDeliveryOptimizationSettingsStaticsVtbl statics_vtbl =
{
    statics_QueryInterface,
    statics_AddRef,
    statics_Release,
    statics_GetIids,
    statics_GetRuntimeClassName,
    statics_GetTrustLevel,
    statics_GetCurrentSettings,
};

static struct do_settings_factory settings_factory =
{
    { &factory_vtbl },
    { &statics_vtbl },
    1,
};

HRESULT WINAPI DllCanUnloadNow(void)
{
    return (module_ref || settings_factory.ref > 1) ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Store_Preview_DeliveryOptimizationSettings))
        return IActivationFactory_QueryInterface(&settings_factory.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}
