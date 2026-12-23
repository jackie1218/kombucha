/*
 * WinRT Windows.ApplicationModel.Store.Preview.StoreConfiguration & Helpers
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

WINE_DEFAULT_DEBUG_CHANNEL(store);

static const WCHAR store_cfg_reg_path[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Store\\Configuration";
static const WCHAR bios_reg_path[] = L"HARDWARE\\DESCRIPTION\\System\\BIOS";

static HRESULT cfg_write_reg_hstring(const WCHAR *value_name, HSTRING val)
{
    HKEY key = NULL;
    LONG res;

    res = RegCreateKeyExW(HKEY_CURRENT_USER, store_cfg_reg_path, 0, NULL, 0,
            KEY_SET_VALUE, NULL, &key, NULL);
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);

    if (!val || WindowsIsStringEmpty(val))
    {
        RegDeleteValueW(key, value_name);
    }
    else
    {
        UINT32 len = 0;
        const WCHAR *raw = WindowsGetStringRawBuffer(val, &len);
        res = RegSetValueExW(key, value_name, 0, REG_SZ, (const BYTE *)raw, (len + 1) * sizeof(WCHAR));
        if (res != ERROR_SUCCESS)
        {
            RegCloseKey(key);
            return HRESULT_FROM_WIN32(res);
        }
    }

    RegCloseKey(key);
    return S_OK;
}

static HRESULT cfg_read_reg_hstring(const WCHAR *value_name, HSTRING *out)
{
    HKEY key = NULL;
    DWORD type = 0, size = 0;
    WCHAR *buf;
    LONG res;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, store_cfg_reg_path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return S_OK;

    res = RegQueryValueExW(key, value_name, NULL, &type, NULL, &size);
    if (res != ERROR_SUCCESS || type != REG_SZ || size <= sizeof(WCHAR))
    {
        RegCloseKey(key);
        return S_OK;
    }

    buf = malloc(size + sizeof(WCHAR));
    if (!buf)
    {
        RegCloseKey(key);
        return E_OUTOFMEMORY;
    }

    res = RegQueryValueExW(key, value_name, NULL, &type, (BYTE *)buf, &size);
    RegCloseKey(key);
    if (res == ERROR_SUCCESS && type == REG_SZ)
    {
        buf[size / sizeof(WCHAR)] = 0;
        store_create_hstring_from_wstr(buf, out);
    }
    free(buf);
    return S_OK;
}

static void cfg_read_bios_string(const WCHAR *val_name, const WCHAR *fallback, HSTRING *out)
{
    HKEY key = NULL;
    WCHAR buf[256];
    DWORD type = 0, size = sizeof(buf) - sizeof(WCHAR);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, bios_reg_path, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(key, val_name, NULL, &type, (BYTE *)buf, &size) == ERROR_SUCCESS
                && type == REG_SZ && size > sizeof(WCHAR))
        {
            buf[size / sizeof(WCHAR)] = 0;
            RegCloseKey(key);
            store_create_hstring_from_wstr(buf, out);
            return;
        }
        RegCloseKey(key);
    }
    store_create_hstring_from_wstr(fallback, out);
}

/* =====================================================================
 * StoreHardwareManufacturerInfo
 * ===================================================================== */
struct store_hw_info
{
    IStoreHardwareManufacturerInfo IStoreHardwareManufacturerInfo_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING hw_mfr_id;
    HSTRING content_modifier_id;
    HSTRING model_name;
    HSTRING mfr_name;
};

static inline struct store_hw_info *hw_from(IStoreHardwareManufacturerInfo *i)
{
    return CONTAINING_RECORD(i, struct store_hw_info, IStoreHardwareManufacturerInfo_iface);
}

static HRESULT WINAPI hw_QI(IStoreHardwareManufacturerInfo *iface, REFIID iid, void **out)
{
    struct store_hw_info *impl = hw_from(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreHardwareManufacturerInfo))
    {
        *out = &impl->IStoreHardwareManufacturerInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hw_AddRef(IStoreHardwareManufacturerInfo *i) { return InterlockedIncrement(&hw_from(i)->ref); }
static ULONG WINAPI hw_Release(IStoreHardwareManufacturerInfo *i)
{
    struct store_hw_info *impl = hw_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        WindowsDeleteString(impl->hw_mfr_id);
        WindowsDeleteString(impl->content_modifier_id);
        WindowsDeleteString(impl->model_name);
        WindowsDeleteString(impl->mfr_name);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hw_GetIids(IStoreHardwareManufacturerInfo *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStoreHardwareManufacturerInfo };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI hw_GetRCN(IStoreHardwareManufacturerInfo *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_Preview_StoreHardwareManufacturerInfo, n);
}
static HRESULT WINAPI hw_GetTL(IStoreHardwareManufacturerInfo *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI hw_get_HardwareManufacturerId(IStoreHardwareManufacturerInfo *i, HSTRING *val)
{
    return store_dup_hstring(hw_from(i)->hw_mfr_id, val);
}
static HRESULT WINAPI hw_get_StoreContentModifierId(IStoreHardwareManufacturerInfo *i, HSTRING *val)
{
    return store_dup_hstring(hw_from(i)->content_modifier_id, val);
}
static HRESULT WINAPI hw_get_ModelName(IStoreHardwareManufacturerInfo *i, HSTRING *val)
{
    return store_dup_hstring(hw_from(i)->model_name, val);
}
static HRESULT WINAPI hw_get_ManufacturerName(IStoreHardwareManufacturerInfo *i, HSTRING *val)
{
    return store_dup_hstring(hw_from(i)->mfr_name, val);
}

static const IStoreHardwareManufacturerInfoVtbl hw_vtbl =
{
    hw_QI, hw_AddRef, hw_Release, hw_GetIids, hw_GetRCN, hw_GetTL,
    hw_get_HardwareManufacturerId,
    hw_get_StoreContentModifierId,
    hw_get_ModelName,
    hw_get_ManufacturerName,
};

static HRESULT store_hw_info_create(IStoreHardwareManufacturerInfo **out)
{
    struct store_hw_info *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreHardwareManufacturerInfo_iface.lpVtbl = &hw_vtbl;
    impl->ref = 1;
    cfg_read_reg_hstring(L"HardwareManufacturerId", &impl->hw_mfr_id);
    cfg_read_reg_hstring(L"StoreContentModifierId", &impl->content_modifier_id);
    cfg_read_bios_string(L"SystemProductName", L"PC", &impl->model_name);
    cfg_read_bios_string(L"SystemManufacturer", L"Generic", &impl->mfr_name);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreHardwareManufacturerInfo_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreHardwareManufacturerInfo_iface;
    return S_OK;
}

/* =====================================================================
 * StoreConfiguration static factory (IStoreConfigurationStatics .. 5)
 * ===================================================================== */
struct store_config_factory
{
    IActivationFactory IActivationFactory_iface;
    IStoreConfigurationStatics IStoreConfigurationStatics_iface;
    IStoreConfigurationStatics2 IStoreConfigurationStatics2_iface;
    IStoreConfigurationStatics3 IStoreConfigurationStatics3_iface;
    IStoreConfigurationStatics4 IStoreConfigurationStatics4_iface;
    IStoreConfigurationStatics5 IStoreConfigurationStatics5_iface;
    LONG ref;
};

static inline struct store_config_factory *cfg_from_factory(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct store_config_factory, IActivationFactory_iface);
}

static HRESULT WINAPI cfg_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct store_config_factory *impl = cfg_from_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreConfigurationStatics))
    {
        *out = &impl->IStoreConfigurationStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreConfigurationStatics2))
    {
        *out = &impl->IStoreConfigurationStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreConfigurationStatics3))
    {
        *out = &impl->IStoreConfigurationStatics3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreConfigurationStatics4))
    {
        *out = &impl->IStoreConfigurationStatics4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreConfigurationStatics5))
    {
        *out = &impl->IStoreConfigurationStatics5_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cfg_factory_AddRef(IActivationFactory *i) { return InterlockedIncrement(&cfg_from_factory(i)->ref); }
static ULONG WINAPI cfg_factory_Release(IActivationFactory *i) { return InterlockedDecrement(&cfg_from_factory(i)->ref); }

static HRESULT WINAPI cfg_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[6] =
    {
        IID_IActivationFactory,
        IID_IStoreConfigurationStatics,
        IID_IStoreConfigurationStatics2,
        IID_IStoreConfigurationStatics3,
        IID_IStoreConfigurationStatics4,
        IID_IStoreConfigurationStatics5,
    };
    return store_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI cfg_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_Preview_StoreConfiguration, n);
}

static HRESULT WINAPI cfg_factory_GetTL(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI cfg_factory_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl cfg_factory_vtbl =
{
    cfg_factory_QI, cfg_factory_AddRef, cfg_factory_Release,
    cfg_factory_GetIids, cfg_factory_GetRCN, cfg_factory_GetTL,
    cfg_factory_ActivateInstance,
};

/* --- IStoreConfigurationStatics --- */
DEFINE_IINSPECTABLE(cfg1, IStoreConfigurationStatics, struct store_config_factory, IActivationFactory_iface)

static HRESULT WINAPI cfg1_SetSystemConfiguration(IStoreConfigurationStatics *iface,
        HSTRING hw_mfr_id, HSTRING content_modifier_id, DateTime expiration, HSTRING hw_descriptor)
{
    TRACE("(%s, %s, %I64d, %s)\n", debugstr_hstring(hw_mfr_id),
            debugstr_hstring(content_modifier_id), expiration.UniversalTime, debugstr_hstring(hw_descriptor));
    cfg_write_reg_hstring(L"HardwareManufacturerId", hw_mfr_id);
    cfg_write_reg_hstring(L"StoreContentModifierId", content_modifier_id);
    return S_OK;
}

static HRESULT WINAPI cfg1_SetMobileOperatorConfiguration(IStoreConfigurationStatics *iface,
        HSTRING operator_id, UINT32 app_limit_mb, UINT32 update_limit_mb)
{
    TRACE("(%s, %u, %u)\n", debugstr_hstring(operator_id), app_limit_mb, update_limit_mb);
    return S_OK;
}

static HRESULT WINAPI cfg1_SetStoreWebAccountId(IStoreConfigurationStatics *iface, HSTRING web_account_id)
{
    TRACE("(%s)\n", debugstr_hstring(web_account_id));
    return cfg_write_reg_hstring(L"StoreWebAccountId", web_account_id);
}

static HRESULT WINAPI cfg1_IsStoreWebAccountId(IStoreConfigurationStatics *iface,
        HSTRING web_account_id, boolean *value)
{
    HSTRING stored = NULL;
    INT32 cmp = 1;

    TRACE("(%s, %p)\n", debugstr_hstring(web_account_id), value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;

    if (web_account_id && !WindowsIsStringEmpty(web_account_id) &&
        SUCCEEDED(cfg_read_reg_hstring(L"StoreWebAccountId", &stored)) && stored)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(stored, web_account_id, &cmp)) && cmp == 0)
            *value = TRUE;
        WindowsDeleteString(stored);
    }
    return S_OK;
}

static HRESULT WINAPI cfg1_get_HardwareManufacturerInfo(IStoreConfigurationStatics *iface,
        IStoreHardwareManufacturerInfo **value)
{
    TRACE("(%p)\n", value);
    return store_hw_info_create(value);
}

static BOOL is_system_feature_supported(StoreSystemFeature feat)
{
    SYSTEM_INFO si;
    MEMORYSTATUSEX ms;
    ULONGLONG ram_mb = 0;

    GetNativeSystemInfo(&si);
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms))
        ram_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);

    switch (feat)
    {
    case StoreSystemFeature_ArchitectureX86:
        return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL ||
               si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
    case StoreSystemFeature_ArchitectureX64:
        return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
    case StoreSystemFeature_ArchitectureArm:
        return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM;
    case StoreSystemFeature_ArchitectureArm64:
        return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64;

    /* Standard PC graphics & display features supported on modern Linux/Wine/DXVK/VKD3D */
    case StoreSystemFeature_DirectX9:
    case StoreSystemFeature_DirectX10:
    case StoreSystemFeature_DirectX11:
    case StoreSystemFeature_D3D12HardwareFL11:
    case StoreSystemFeature_D3D12HardwareFL12:
    case StoreSystemFeature_VideoMemory1GB:
    case StoreSystemFeature_VideoMemory2GB:
    case StoreSystemFeature_VideoMemory4GB:
    case StoreSystemFeature_VideoMemory6GB:
    case StoreSystemFeature_Resolution720P:
    case StoreSystemFeature_ResolutionWvga:
    case StoreSystemFeature_ResolutionWvgaOr720P:
    case StoreSystemFeature_ResolutionWxga:
    case StoreSystemFeature_ResolutionWvgaOrWxga:
    case StoreSystemFeature_ResolutionWxgaOr720P:
        return TRUE;

    /* Physical RAM thresholds */
    case StoreSystemFeature_Memory300MB: return ram_mb >= 300;
    case StoreSystemFeature_Memory750MB: return ram_mb >= 750;
    case StoreSystemFeature_Memory1GB:   return ram_mb >= 900;
    case StoreSystemFeature_Memory2GB:   return ram_mb >= 1800;
    case StoreSystemFeature_Memory4GB:   return ram_mb >= 3600;
    case StoreSystemFeature_Memory6GB:   return ram_mb >= 5500;
    case StoreSystemFeature_Memory8GB:   return ram_mb >= 7400;
    case StoreSystemFeature_Memory12GB:  return ram_mb >= 11200;
    case StoreSystemFeature_Memory16GB:  return ram_mb >= 15000;
    case StoreSystemFeature_Memory20GB:  return ram_mb >= 19000;

    /* Mobile-only sensors */
    case StoreSystemFeature_CameraFront:
    case StoreSystemFeature_CameraRear:
    case StoreSystemFeature_Gyroscope:
    case StoreSystemFeature_Hover:
    case StoreSystemFeature_Magnetometer:
    case StoreSystemFeature_Nfc:
        return FALSE;

    default:
        return FALSE;
    }
}

static HRESULT WINAPI cfg1_FilterUnsupportedSystemFeaturesAsync(IStoreConfigurationStatics *iface,
        IIterable_StoreSystemFeature *features,
        IAsyncOperation_IVectorView_StoreSystemFeature **operation)
{
    UINT32 unsupported[64];
    UINT32 count = 0;
    IVectorView_StoreSystemFeature *view = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", features, operation);
    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    if (features)
    {
        IIterator_StoreSystemFeature *it = NULL;
        if (SUCCEEDED(IIterable_StoreSystemFeature_First(features, &it)) && it)
        {
            boolean has = FALSE;
            while (SUCCEEDED(IIterator_StoreSystemFeature_get_HasCurrent(it, &has)) && has)
            {
                StoreSystemFeature feat;
                if (SUCCEEDED(IIterator_StoreSystemFeature_get_Current(it, &feat)))
                {
                    if (!is_system_feature_supported(feat) && count < ARRAY_SIZE(unsupported))
                        unsupported[count++] = (UINT32)feat;
                }
                if (FAILED(IIterator_StoreSystemFeature_MoveNext(it, &has)) || !has)
                    break;
            }
            IIterator_StoreSystemFeature_Release(it);
        }
    }

    hr = store_vector_view_uint32_create(&IID_IVectorView_StoreSystemFeature,
            &IID_IIterable_StoreSystemFeature, &IID_IIterator_StoreSystemFeature,
            unsupported, count, (void **)&view);
    if (FAILED(hr)) return hr;

    return store_async_obj_create(&IID_IAsyncOperation_IVectorView_StoreSystemFeature,
            S_OK, (IUnknown *)view, (void **)operation);
}

static const IStoreConfigurationStaticsVtbl cfg1_vtbl =
{
    cfg1_QueryInterface, cfg1_AddRef, cfg1_Release,
    cfg1_GetIids, cfg1_GetRuntimeClassName, cfg1_GetTrustLevel,
    cfg1_SetSystemConfiguration,
    cfg1_SetMobileOperatorConfiguration,
    cfg1_SetStoreWebAccountId,
    cfg1_IsStoreWebAccountId,
    cfg1_get_HardwareManufacturerInfo,
    cfg1_FilterUnsupportedSystemFeaturesAsync,
};

/* --- IStoreConfigurationStatics2 --- */
DEFINE_IINSPECTABLE(cfg2, IStoreConfigurationStatics2, struct store_config_factory, IActivationFactory_iface)

static HRESULT WINAPI cfg2_get_PurchasePromptingPolicy(IStoreConfigurationStatics2 *iface,
        IReference_UINT32 **value)
{
    HKEY key = NULL;
    DWORD policy = 0, type = 0, size = sizeof(policy);

    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, store_cfg_reg_path, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(key, L"PurchasePromptingPolicy", NULL, &type, (BYTE *)&policy, &size) == ERROR_SUCCESS
                && type == REG_DWORD)
        {
            RegCloseKey(key);
            return store_ref_uint32_create(policy, value);
        }
        RegCloseKey(key);
    }
    return S_OK;
}

static HRESULT WINAPI cfg2_put_PurchasePromptingPolicy(IStoreConfigurationStatics2 *iface,
        IReference_UINT32 *value)
{
    HKEY key = NULL;
    LONG res;

    TRACE("(%p)\n", value);
    res = RegCreateKeyExW(HKEY_CURRENT_USER, store_cfg_reg_path, 0, NULL, 0,
            KEY_SET_VALUE, NULL, &key, NULL);
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);

    if (!value)
    {
        RegDeleteValueW(key, L"PurchasePromptingPolicy");
    }
    else
    {
        UINT32 policy = 0;
        HRESULT hr = IReference_UINT32_get_Value(value, &policy);
        if (FAILED(hr))
        {
            RegCloseKey(key);
            return hr;
        }
        res = RegSetValueExW(key, L"PurchasePromptingPolicy", 0, REG_DWORD,
                (const BYTE *)&policy, sizeof(policy));
        if (res != ERROR_SUCCESS)
        {
            RegCloseKey(key);
            return HRESULT_FROM_WIN32(res);
        }
    }

    RegCloseKey(key);
    return S_OK;
}

static const IStoreConfigurationStatics2Vtbl cfg2_vtbl =
{
    cfg2_QueryInterface, cfg2_AddRef, cfg2_Release,
    cfg2_GetIids, cfg2_GetRuntimeClassName, cfg2_GetTrustLevel,
    cfg2_get_PurchasePromptingPolicy,
    cfg2_put_PurchasePromptingPolicy,
};

/* --- IStoreConfigurationStatics3 --- */
DEFINE_IINSPECTABLE(cfg3, IStoreConfigurationStatics3, struct store_config_factory, IActivationFactory_iface)

static HRESULT WINAPI cfg3_HasStoreWebAccount(IStoreConfigurationStatics3 *iface, boolean *value)
{
    HSTRING stored = NULL;

    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;

    if (SUCCEEDED(cfg_read_reg_hstring(L"StoreWebAccountId", &stored)) && stored)
    {
        *value = !WindowsIsStringEmpty(stored);
        WindowsDeleteString(stored);
    }
    return S_OK;
}

static HRESULT WINAPI cfg3_HasStoreWebAccountForUser(IStoreConfigurationStatics3 *iface,
        IUser *user, boolean *value)
{
    TRACE("(%p, %p)\n", user, value);
    return cfg3_HasStoreWebAccount(iface, value);
}

static HRESULT WINAPI cfg3_GetStoreLogDataAsync(IStoreConfigurationStatics3 *iface,
        StoreLogOptions options, IAsyncOperation_IRandomAccessStreamReference **operation)
{
    TRACE("(%#x, %p)\n", options, operation);
    if (!operation) return E_INVALIDARG;
    return store_async_obj_create(&IID_IAsyncOperation_IRandomAccessStreamReference,
            S_OK, NULL, (void **)operation);
}

static HRESULT WINAPI cfg3_SetStoreWebAccountIdForUser(IStoreConfigurationStatics3 *iface,
        IUser *user, HSTRING web_account_id)
{
    TRACE("(%p, %s)\n", user, debugstr_hstring(web_account_id));
    return cfg_write_reg_hstring(L"StoreWebAccountId", web_account_id);
}

static HRESULT WINAPI cfg3_IsStoreWebAccountIdForUser(IStoreConfigurationStatics3 *iface,
        IUser *user, HSTRING web_account_id, boolean *value)
{
    struct store_config_factory *impl = impl_from_IStoreConfigurationStatics3(iface);
    TRACE("(%p, %s, %p)\n", user, debugstr_hstring(web_account_id), value);
    return cfg1_IsStoreWebAccountId(&impl->IStoreConfigurationStatics_iface, web_account_id, value);
}

static HRESULT WINAPI cfg3_GetPurchasePromptingPolicyForUser(IStoreConfigurationStatics3 *iface,
        IUser *user, IReference_UINT32 **value)
{
    struct store_config_factory *impl = impl_from_IStoreConfigurationStatics3(iface);
    TRACE("(%p, %p)\n", user, value);
    return cfg2_get_PurchasePromptingPolicy(&impl->IStoreConfigurationStatics2_iface, value);
}

static HRESULT WINAPI cfg3_SetPurchasePromptingPolicyForUser(IStoreConfigurationStatics3 *iface,
        IUser *user, IReference_UINT32 *value)
{
    struct store_config_factory *impl = impl_from_IStoreConfigurationStatics3(iface);
    TRACE("(%p, %p)\n", user, value);
    return cfg2_put_PurchasePromptingPolicy(&impl->IStoreConfigurationStatics2_iface, value);
}

static const IStoreConfigurationStatics3Vtbl cfg3_vtbl =
{
    cfg3_QueryInterface, cfg3_AddRef, cfg3_Release,
    cfg3_GetIids, cfg3_GetRuntimeClassName, cfg3_GetTrustLevel,
    cfg3_HasStoreWebAccount,
    cfg3_HasStoreWebAccountForUser,
    cfg3_GetStoreLogDataAsync,
    cfg3_SetStoreWebAccountIdForUser,
    cfg3_IsStoreWebAccountIdForUser,
    cfg3_GetPurchasePromptingPolicyForUser,
    cfg3_SetPurchasePromptingPolicyForUser,
};

/* --- IStoreConfigurationStatics4 --- */
DEFINE_IINSPECTABLE(cfg4, IStoreConfigurationStatics4, struct store_config_factory, IActivationFactory_iface)

static HRESULT WINAPI cfg4_GetStoreWebAccountId(IStoreConfigurationStatics4 *iface, HSTRING *value)
{
    TRACE("(%p)\n", value);
    return cfg_read_reg_hstring(L"StoreWebAccountId", value);
}

static HRESULT WINAPI cfg4_GetStoreWebAccountIdForUser(IStoreConfigurationStatics4 *iface,
        IUser *user, HSTRING *value)
{
    TRACE("(%p, %p)\n", user, value);
    return cfg_read_reg_hstring(L"StoreWebAccountId", value);
}

static HRESULT WINAPI cfg4_SetEnterpriseStoreWebAccountId(IStoreConfigurationStatics4 *iface,
        HSTRING web_account_id)
{
    TRACE("(%s)\n", debugstr_hstring(web_account_id));
    return cfg_write_reg_hstring(L"EnterpriseStoreWebAccountId", web_account_id);
}

static HRESULT WINAPI cfg4_SetEnterpriseStoreWebAccountIdForUser(IStoreConfigurationStatics4 *iface,
        IUser *user, HSTRING web_account_id)
{
    TRACE("(%p, %s)\n", user, debugstr_hstring(web_account_id));
    return cfg_write_reg_hstring(L"EnterpriseStoreWebAccountId", web_account_id);
}

static HRESULT WINAPI cfg4_GetEnterpriseStoreWebAccountId(IStoreConfigurationStatics4 *iface,
        HSTRING *value)
{
    TRACE("(%p)\n", value);
    return cfg_read_reg_hstring(L"EnterpriseStoreWebAccountId", value);
}

static HRESULT WINAPI cfg4_GetEnterpriseStoreWebAccountIdForUser(IStoreConfigurationStatics4 *iface,
        IUser *user, HSTRING *value)
{
    TRACE("(%p, %p)\n", user, value);
    return cfg_read_reg_hstring(L"EnterpriseStoreWebAccountId", value);
}

static HRESULT WINAPI cfg4_ShouldRestrictToEnterpriseStoreOnly(IStoreConfigurationStatics4 *iface,
        boolean *value)
{
    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI cfg4_ShouldRestrictToEnterpriseStoreOnlyForUser(IStoreConfigurationStatics4 *iface,
        IUser *user, boolean *value)
{
    TRACE("(%p, %p)\n", user, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static const IStoreConfigurationStatics4Vtbl cfg4_vtbl =
{
    cfg4_QueryInterface, cfg4_AddRef, cfg4_Release,
    cfg4_GetIids, cfg4_GetRuntimeClassName, cfg4_GetTrustLevel,
    cfg4_GetStoreWebAccountId,
    cfg4_GetStoreWebAccountIdForUser,
    cfg4_SetEnterpriseStoreWebAccountId,
    cfg4_SetEnterpriseStoreWebAccountIdForUser,
    cfg4_GetEnterpriseStoreWebAccountId,
    cfg4_GetEnterpriseStoreWebAccountIdForUser,
    cfg4_ShouldRestrictToEnterpriseStoreOnly,
    cfg4_ShouldRestrictToEnterpriseStoreOnlyForUser,
};

/* --- IStoreConfigurationStatics5 --- */
DEFINE_IINSPECTABLE(cfg5, IStoreConfigurationStatics5, struct store_config_factory, IActivationFactory_iface)

static HRESULT WINAPI cfg5_IsPinToDesktopSupported(IStoreConfigurationStatics5 *iface, boolean *value)
{
    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI cfg5_IsPinToTaskbarSupported(IStoreConfigurationStatics5 *iface, boolean *value)
{
    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI cfg5_IsPinToStartSupported(IStoreConfigurationStatics5 *iface, boolean *value)
{
    TRACE("(%p)\n", value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI cfg5_PinToDesktop(IStoreConfigurationStatics5 *iface, HSTRING app_pfn)
{
    TRACE("(%s)\n", debugstr_hstring(app_pfn));
    return S_OK;
}

static HRESULT WINAPI cfg5_PinToDesktopForUser(IStoreConfigurationStatics5 *iface,
        IUser *user, HSTRING app_pfn)
{
    TRACE("(%p, %s)\n", user, debugstr_hstring(app_pfn));
    return S_OK;
}

static const IStoreConfigurationStatics5Vtbl cfg5_vtbl =
{
    cfg5_QueryInterface, cfg5_AddRef, cfg5_Release,
    cfg5_GetIids, cfg5_GetRuntimeClassName, cfg5_GetTrustLevel,
    cfg5_IsPinToDesktopSupported,
    cfg5_IsPinToTaskbarSupported,
    cfg5_IsPinToStartSupported,
    cfg5_PinToDesktop,
    cfg5_PinToDesktopForUser,
};

static struct store_config_factory store_config_factory_impl =
{
    { &cfg_factory_vtbl },
    { &cfg1_vtbl },
    { &cfg2_vtbl },
    { &cfg3_vtbl },
    { &cfg4_vtbl },
    { &cfg5_vtbl },
    1,
};

IActivationFactory *store_configuration_factory = &store_config_factory_impl.IActivationFactory_iface;

/* =====================================================================
 * WebAuthenticationCoreManagerHelper
 * ===================================================================== */
struct web_auth_helper_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAuthenticationCoreManagerHelper IWebAuthenticationCoreManagerHelper_iface;
    LONG ref;
};

static inline struct web_auth_helper_factory *wah_from_factory(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct web_auth_helper_factory, IActivationFactory_iface);
}

static HRESULT WINAPI wah_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct web_auth_helper_factory *impl = wah_from_factory(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWebAuthenticationCoreManagerHelper))
    {
        *out = &impl->IWebAuthenticationCoreManagerHelper_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wah_factory_AddRef(IActivationFactory *i) { return InterlockedIncrement(&wah_from_factory(i)->ref); }
static ULONG WINAPI wah_factory_Release(IActivationFactory *i) { return InterlockedDecrement(&wah_from_factory(i)->ref); }
static HRESULT WINAPI wah_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IWebAuthenticationCoreManagerHelper };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI wah_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_Preview_WebAuthenticationCoreManagerHelper, n);
}
static HRESULT WINAPI wah_factory_GetTL(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI wah_factory_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl wah_factory_vtbl =
{
    wah_factory_QI, wah_factory_AddRef, wah_factory_Release,
    wah_factory_GetIids, wah_factory_GetRCN, wah_factory_GetTL,
    wah_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(wah, IWebAuthenticationCoreManagerHelper, struct web_auth_helper_factory, IActivationFactory_iface)

static HRESULT WINAPI wah_RequestTokenWithUIElementHostingAsync(IWebAuthenticationCoreManagerHelper *iface,
        IInspectable *request, IInspectable *ui_element, IAsyncOperation_IInspectable **async_info)
{
    FIXME("(%p, %p, %p) stub\n", request, ui_element, async_info);
    if (!async_info) return E_INVALIDARG;
    return store_async_obj_create(&IID_IAsyncOperation_IInspectable, E_NOTIMPL, NULL, (void **)async_info);
}

static HRESULT WINAPI wah_RequestTokenWithUIElementHostingAndWebAccountAsync(IWebAuthenticationCoreManagerHelper *iface,
        IInspectable *request, IInspectable *web_account, IInspectable *ui_element,
        IAsyncOperation_IInspectable **async_info)
{
    FIXME("(%p, %p, %p, %p) stub\n", request, web_account, ui_element, async_info);
    if (!async_info) return E_INVALIDARG;
    return store_async_obj_create(&IID_IAsyncOperation_IInspectable, E_NOTIMPL, NULL, (void **)async_info);
}

static const IWebAuthenticationCoreManagerHelperVtbl wah_vtbl =
{
    wah_QueryInterface, wah_AddRef, wah_Release,
    wah_GetIids, wah_GetRuntimeClassName, wah_GetTrustLevel,
    wah_RequestTokenWithUIElementHostingAsync,
    wah_RequestTokenWithUIElementHostingAndWebAccountAsync,
};

static struct web_auth_helper_factory web_auth_helper_factory_impl =
{
    { &wah_factory_vtbl },
    { &wah_vtbl },
    1,
};

IActivationFactory *web_auth_helper_factory = &web_auth_helper_factory_impl.IActivationFactory_iface;
