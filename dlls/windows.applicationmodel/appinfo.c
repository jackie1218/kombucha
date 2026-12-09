/* WinRT Windows.ApplicationModel.AppInfo & AppDisplayInfo Implementation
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

/* ==== AppDisplayInfo ==== */
struct app_display_info
{
    IAppDisplayInfo IAppDisplayInfo_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *display_name;
    WCHAR *description;
    WCHAR *pkg_root;
    WCHAR *logo_rel;
};

static inline struct app_display_info *impl_from_IAppDisplayInfo(IAppDisplayInfo *iface)
{
    return CONTAINING_RECORD(iface, struct app_display_info, IAppDisplayInfo_iface);
}

static HRESULT WINAPI display_info_QueryInterface(IAppDisplayInfo *iface, REFIID iid, void **out)
{
    struct app_display_info *impl = impl_from_IAppDisplayInfo(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppDisplayInfo))
    {
        *out = &impl->IAppDisplayInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI display_info_AddRef(IAppDisplayInfo *iface)
{
    return InterlockedIncrement(&impl_from_IAppDisplayInfo(iface)->ref);
}

static ULONG WINAPI display_info_Release(IAppDisplayInfo *iface)
{
    struct app_display_info *impl = impl_from_IAppDisplayInfo(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->display_name);
        free(impl->description);
        free(impl->pkg_root);
        free(impl->logo_rel);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI display_info_GetIids(IAppDisplayInfo *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppDisplayInfo };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI display_info_GetRuntimeClassName(IAppDisplayInfo *iface, HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppDisplayInfo,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppDisplayInfo),
                               class_name);
}

static HRESULT WINAPI display_info_GetTrustLevel(IAppDisplayInfo *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI display_info_get_DisplayName(IAppDisplayInfo *iface, HSTRING *value)
{
    struct app_display_info *impl = impl_from_IAppDisplayInfo(iface);
    const WCHAR *s = impl->display_name ? impl->display_name : L"";
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static HRESULT WINAPI display_info_get_Description(IAppDisplayInfo *iface, HSTRING *value)
{
    struct app_display_info *impl = impl_from_IAppDisplayInfo(iface);
    const WCHAR *s = impl->description ? impl->description : L"";
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static HRESULT WINAPI display_info_GetLogo(IAppDisplayInfo *iface, Size size,
                                           IRandomAccessStreamReference **value)
{
    struct app_display_info *impl = impl_from_IAppDisplayInfo(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return appmodel_create_logo_stream_ref(impl->pkg_root, impl->logo_rel, value);
}

static const struct IAppDisplayInfoVtbl display_info_vtbl =
{
    display_info_QueryInterface,
    display_info_AddRef,
    display_info_Release,
    display_info_GetIids,
    display_info_GetRuntimeClassName,
    display_info_GetTrustLevel,
    display_info_get_DisplayName,
    display_info_get_Description,
    display_info_GetLogo,
};

static HRESULT app_display_info_create(const struct appmodel_package_data *data, IAppDisplayInfo **out)
{
    struct app_display_info *impl;
    const WCHAR *dn = (data->app_display_name && data->app_display_name[0]) ? data->app_display_name :
                      (data->display_name ? data->display_name : L"");
    const WCHAR *desc = (data->app_description && data->app_description[0]) ? data->app_description :
                        (data->description ? data->description : L"");
    const WCHAR *logo = (data->app_logo_rel && data->app_logo_rel[0]) ? data->app_logo_rel :
                        (data->logo_rel ? data->logo_rel : L"");

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAppDisplayInfo_iface.lpVtbl = &display_info_vtbl;
    impl->ref = 1;
    impl->display_name = wcsdup(dn);
    impl->description = wcsdup(desc);
    impl->pkg_root = wcsdup(data->installed_path ? data->installed_path : L"");
    impl->logo_rel = wcsdup(logo);
    if (!impl->display_name || !impl->description || !impl->pkg_root || !impl->logo_rel)
    {
        free(impl->display_name);
        free(impl->description);
        free(impl->pkg_root);
        free(impl->logo_rel);
        free(impl);
        return E_OUTOFMEMORY;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppDisplayInfo_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IAppDisplayInfo_iface;
    return S_OK;
}

/* ==== AppInfo ==== */
struct app_info
{
    IAppInfo IAppInfo_iface;
    IAppInfo2 IAppInfo2_iface;
    IAppInfo3 IAppInfo3_iface;
    IAppInfo4 IAppInfo4_iface;
    IUnknown *ftm;
    LONG ref;
    struct appmodel_package_data data;
};

static inline struct app_info *impl_from_IAppInfo(IAppInfo *iface)
{
    return CONTAINING_RECORD(iface, struct app_info, IAppInfo_iface);
}

static HRESULT WINAPI app_info_QueryInterface(IAppInfo *iface, REFIID iid, void **out)
{
    struct app_info *impl = impl_from_IAppInfo(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAppInfo))
    {
        *out = &impl->IAppInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInfo2))
    {
        *out = &impl->IAppInfo2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInfo3))
    {
        *out = &impl->IAppInfo3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppInfo4))
    {
        *out = &impl->IAppInfo4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI app_info_AddRef(IAppInfo *iface)
{
    return InterlockedIncrement(&impl_from_IAppInfo(iface)->ref);
}

static ULONG WINAPI app_info_Release(IAppInfo *iface)
{
    struct app_info *impl = impl_from_IAppInfo(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        appmodel_package_data_free(&impl->data);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI app_info_GetIids(IAppInfo *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAppInfo, IID_IAppInfo2, IID_IAppInfo3, IID_IAppInfo4 };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI app_info_GetRuntimeClassName(IAppInfo *iface, HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppInfo,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppInfo),
                               class_name);
}

static HRESULT WINAPI app_info_GetTrustLevel(IAppInfo *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI app_info_get_Id(IAppInfo *iface, HSTRING *value)
{
    struct app_info *impl = impl_from_IAppInfo(iface);
    const WCHAR *s = impl->data.app_id ? impl->data.app_id : L"App";
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static HRESULT WINAPI app_info_get_AppUserModelId(IAppInfo *iface, HSTRING *value)
{
    struct app_info *impl = impl_from_IAppInfo(iface);
    const WCHAR *s = impl->data.aumid ? impl->data.aumid : L"";
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static HRESULT WINAPI app_info_get_DisplayInfo(IAppInfo *iface, IAppDisplayInfo **value)
{
    struct app_info *impl = impl_from_IAppInfo(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return app_display_info_create(&impl->data, value);
}

static HRESULT WINAPI app_info_get_PackageFamilyName(IAppInfo *iface, HSTRING *value)
{
    struct app_info *impl = impl_from_IAppInfo(iface);
    const WCHAR *s = impl->data.family_name ? impl->data.family_name : L"";
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static const struct IAppInfoVtbl app_info_vtbl =
{
    app_info_QueryInterface,
    app_info_AddRef,
    app_info_Release,
    app_info_GetIids,
    app_info_GetRuntimeClassName,
    app_info_GetTrustLevel,
    app_info_get_Id,
    app_info_get_AppUserModelId,
    app_info_get_DisplayInfo,
    app_info_get_PackageFamilyName,
};

DEFINE_IINSPECTABLE(app_info2, IAppInfo2, struct app_info, IAppInfo_iface)

static HRESULT WINAPI app_info2_get_Package(IAppInfo2 *iface, IPackage **value)
{
    struct app_info *impl = impl_from_IAppInfo2(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return appmodel_create_package_from_data(&impl->data, value);
}

static const struct IAppInfo2Vtbl app_info2_vtbl =
{
    app_info2_QueryInterface,
    app_info2_AddRef,
    app_info2_Release,
    app_info2_GetIids,
    app_info2_GetRuntimeClassName,
    app_info2_GetTrustLevel,
    app_info2_get_Package,
};

DEFINE_IINSPECTABLE(app_info3, IAppInfo3, struct app_info, IAppInfo_iface)

static HRESULT WINAPI app_info3_get_ExecutionContext(IAppInfo3 *iface, AppExecutionContext *value)
{
    if (!value) return E_INVALIDARG;
    *value = AppExecutionContext_Host;
    return S_OK;
}

static const struct IAppInfo3Vtbl app_info3_vtbl =
{
    app_info3_QueryInterface,
    app_info3_AddRef,
    app_info3_Release,
    app_info3_GetIids,
    app_info3_GetRuntimeClassName,
    app_info3_GetTrustLevel,
    app_info3_get_ExecutionContext,
};

DEFINE_IINSPECTABLE(app_info4, IAppInfo4, struct app_info, IAppInfo_iface)

static HRESULT WINAPI app_info4_get_SupportedFileExtensions(IAppInfo4 *iface, UINT32 *value_size,
                                                            HSTRING **value)
{
    struct app_info *impl = impl_from_IAppInfo4(iface);
    UINT32 i;
    HSTRING *arr = NULL;
    HRESULT hr = S_OK;

    if (!value_size || !value) return E_INVALIDARG;
    *value_size = 0;
    *value = NULL;
    if (!impl->data.num_file_exts) return S_OK;

    arr = CoTaskMemAlloc(impl->data.num_file_exts * sizeof(HSTRING));
    if (!arr) return E_OUTOFMEMORY;
    memset(arr, 0, impl->data.num_file_exts * sizeof(HSTRING));

    for (i = 0; i < impl->data.num_file_exts; i++)
    {
        const WCHAR *ext = impl->data.file_exts[i] ? impl->data.file_exts[i] : L"";
        hr = WindowsCreateString(ext, (UINT32)wcslen(ext), &arr[i]);
        if (FAILED(hr))
        {
            while (i--) WindowsDeleteString(arr[i]);
            CoTaskMemFree(arr);
            return hr;
        }
    }
    *value_size = impl->data.num_file_exts;
    *value = arr;
    return S_OK;
}

static const struct IAppInfo4Vtbl app_info4_vtbl =
{
    app_info4_QueryInterface,
    app_info4_AddRef,
    app_info4_Release,
    app_info4_GetIids,
    app_info4_GetRuntimeClassName,
    app_info4_GetTrustLevel,
    app_info4_get_SupportedFileExtensions,
};

static HRESULT app_info_create_from_current(IAppInfo **out)
{
    struct app_info *impl;
    HRESULT hr;

    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    hr = appmodel_load_current_package(&impl->data);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->IAppInfo_iface.lpVtbl = &app_info_vtbl;
    impl->IAppInfo2_iface.lpVtbl = &app_info2_vtbl;
    impl->IAppInfo3_iface.lpVtbl = &app_info3_vtbl;
    impl->IAppInfo4_iface.lpVtbl = &app_info4_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppInfo_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IAppInfo_iface;
    return S_OK;
}

/* ==== AppInfo ActivationFactory & Statics ==== */
struct app_info_statics
{
    IActivationFactory IActivationFactory_iface;
    IAppInfoStatics IAppInfoStatics_iface;
    LONG ref;
};

static inline struct app_info_statics *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct app_info_statics, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct app_info_statics *impl = impl_from_IActivationFactory(iface);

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
    if (IsEqualGUID(iid, &IID_IAppInfoStatics))
    {
        *out = &impl->IAppInfoStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_IActivationFactory(iface)->ref);
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_IActivationFactory(iface)->ref);
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IActivationFactory, IID_IAppInfoStatics };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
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

DEFINE_IINSPECTABLE(app_info_statics, IAppInfoStatics, struct app_info_statics, IActivationFactory_iface)

static HRESULT WINAPI app_info_statics_get_Current(IAppInfoStatics *iface, IAppInfo **value)
{
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    hr = app_info_create_from_current(value);
    if (hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE) ||
        hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_APPLICATION))
    {
        *value = NULL;
        return S_OK;
    }
    return hr;
}

static HRESULT WINAPI app_info_statics_GetFromAppUserModelId(IAppInfoStatics *iface, HSTRING aumid,
                                                             IAppInfo **result)
{
    const WCHAR *aumid_s;
    struct app_info *impl;
    HRESULT hr;

    TRACE("iface %p, aumid %s, result %p.\n", iface, debugstr_hstring(aumid), result);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!aumid || WindowsIsStringEmpty(aumid)) return E_INVALIDARG;

    aumid_s = WindowsGetStringRawBuffer(aumid, NULL);
    hr = app_info_create_from_current((IAppInfo **)&impl);
    if (FAILED(hr)) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    if (!impl->data.aumid || _wcsicmp(impl->data.aumid, aumid_s))
    {
        IAppInfo_Release(&impl->IAppInfo_iface);
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }

    *result = &impl->IAppInfo_iface;
    return S_OK;
}

static HRESULT WINAPI app_info_statics_GetFromAppUserModelIdForUser(IAppInfoStatics *iface,
                                                                    IUser *user, HSTRING aumid,
                                                                    IAppInfo **result)
{
    TRACE("iface %p, user %p, aumid %s, result %p.\n", iface, user, debugstr_hstring(aumid), result);
    return app_info_statics_GetFromAppUserModelId(iface, aumid, result);
}

static const struct IAppInfoStaticsVtbl app_info_statics_vtbl =
{
    app_info_statics_QueryInterface,
    app_info_statics_AddRef,
    app_info_statics_Release,
    app_info_statics_GetIids,
    app_info_statics_GetRuntimeClassName,
    app_info_statics_GetTrustLevel,
    app_info_statics_get_Current,
    app_info_statics_GetFromAppUserModelId,
    app_info_statics_GetFromAppUserModelIdForUser,
};

static struct app_info_statics app_info_statics_obj =
{
    { &factory_vtbl },
    { &app_info_statics_vtbl },
    1,
};

IActivationFactory *app_info_factory = &app_info_statics_obj.IActivationFactory_iface;
