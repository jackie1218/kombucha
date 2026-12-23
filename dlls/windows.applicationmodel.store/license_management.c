/*
 * WinRT Windows.ApplicationModel.Store.LicenseManagement Implementation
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

/* =====================================================================
 * LicenseSatisfactionInfo
 * ===================================================================== */
struct license_sat_info
{
    ILicenseSatisfactionInfo ILicenseSatisfactionInfo_iface;
    IUnknown *ftm;
    LONG ref;
    boolean satisfied_by_device;
    boolean satisfied_by_open_license;
    boolean satisfied_by_trial;
    boolean satisfied_by_pass;
    boolean satisfied_by_install_media;
    boolean satisfied_by_signed_in_user;
    boolean is_satisfied;
};

static inline struct license_sat_info *lsi_from(ILicenseSatisfactionInfo *i)
{
    return CONTAINING_RECORD(i, struct license_sat_info, ILicenseSatisfactionInfo_iface);
}

static HRESULT WINAPI lsi_QI(ILicenseSatisfactionInfo *iface, REFIID iid, void **out)
{
    struct license_sat_info *impl = lsi_from(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ILicenseSatisfactionInfo))
    {
        *out = &impl->ILicenseSatisfactionInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lsi_AddRef(ILicenseSatisfactionInfo *i) { return InterlockedIncrement(&lsi_from(i)->ref); }
static ULONG WINAPI lsi_Release(ILicenseSatisfactionInfo *i)
{
    struct license_sat_info *impl = lsi_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI lsi_GetIids(ILicenseSatisfactionInfo *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_ILicenseSatisfactionInfo };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI lsi_GetRCN(ILicenseSatisfactionInfo *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_LicenseManagement_LicenseSatisfactionInfo, n);
}
static HRESULT WINAPI lsi_GetTL(ILicenseSatisfactionInfo *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI lsi_get_SatisfiedByDevice(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_device; return S_OK; }
static HRESULT WINAPI lsi_get_SatisfiedByOpenLicense(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_open_license; return S_OK; }
static HRESULT WINAPI lsi_get_SatisfiedByTrial(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_trial; return S_OK; }
static HRESULT WINAPI lsi_get_SatisfiedByPass(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_pass; return S_OK; }
static HRESULT WINAPI lsi_get_SatisfiedByInstallMedia(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_install_media; return S_OK; }
static HRESULT WINAPI lsi_get_SatisfiedBySignedInUser(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->satisfied_by_signed_in_user; return S_OK; }
static HRESULT WINAPI lsi_get_IsSatisfied(ILicenseSatisfactionInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = lsi_from(i)->is_satisfied; return S_OK; }

static const ILicenseSatisfactionInfoVtbl lsi_vtbl =
{
    lsi_QI, lsi_AddRef, lsi_Release, lsi_GetIids, lsi_GetRCN, lsi_GetTL,
    lsi_get_SatisfiedByDevice,
    lsi_get_SatisfiedByOpenLicense,
    lsi_get_SatisfiedByTrial,
    lsi_get_SatisfiedByPass,
    lsi_get_SatisfiedByInstallMedia,
    lsi_get_SatisfiedBySignedInUser,
    lsi_get_IsSatisfied,
};

static HRESULT license_sat_info_create(boolean satisfied, ILicenseSatisfactionInfo **out)
{
    struct license_sat_info *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->ILicenseSatisfactionInfo_iface.lpVtbl = &lsi_vtbl;
    impl->ref = 1;
    impl->satisfied_by_device = satisfied;
    impl->is_satisfied = satisfied;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ILicenseSatisfactionInfo_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->ILicenseSatisfactionInfo_iface;
    return S_OK;
}

/* =====================================================================
 * LicenseSatisfactionResult
 * ===================================================================== */
struct license_sat_result
{
    ILicenseSatisfactionResult ILicenseSatisfactionResult_iface;
    IUnknown *ftm;
    LONG ref;
    IMapView_HSTRING_LicenseSatisfactionInfo *infos;
    HRESULT extended_error;
};

static inline struct license_sat_result *lsr_from(ILicenseSatisfactionResult *i)
{
    return CONTAINING_RECORD(i, struct license_sat_result, ILicenseSatisfactionResult_iface);
}

static HRESULT WINAPI lsr_QI(ILicenseSatisfactionResult *iface, REFIID iid, void **out)
{
    struct license_sat_result *impl = lsr_from(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ILicenseSatisfactionResult))
    {
        *out = &impl->ILicenseSatisfactionResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lsr_AddRef(ILicenseSatisfactionResult *i) { return InterlockedIncrement(&lsr_from(i)->ref); }
static ULONG WINAPI lsr_Release(ILicenseSatisfactionResult *i)
{
    struct license_sat_result *impl = lsr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->infos) IMapView_HSTRING_LicenseSatisfactionInfo_Release(impl->infos);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI lsr_GetIids(ILicenseSatisfactionResult *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_ILicenseSatisfactionResult };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI lsr_GetRCN(ILicenseSatisfactionResult *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_LicenseManagement_LicenseSatisfactionResult, n);
}
static HRESULT WINAPI lsr_GetTL(ILicenseSatisfactionResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI lsr_get_LicenseSatisfactionInfos(ILicenseSatisfactionResult *i,
        IMapView_HSTRING_LicenseSatisfactionInfo **value)
{
    struct license_sat_result *impl = lsr_from(i);
    if (!value) return E_INVALIDARG;
    *value = impl->infos;
    if (*value) IMapView_HSTRING_LicenseSatisfactionInfo_AddRef(*value);
    return S_OK;
}
static HRESULT WINAPI lsr_get_ExtendedError(ILicenseSatisfactionResult *i, HRESULT *value)
{
    if (!value) return E_INVALIDARG;
    *value = lsr_from(i)->extended_error;
    return S_OK;
}

static const ILicenseSatisfactionResultVtbl lsr_vtbl =
{
    lsr_QI, lsr_AddRef, lsr_Release, lsr_GetIids, lsr_GetRCN, lsr_GetTL,
    lsr_get_LicenseSatisfactionInfos,
    lsr_get_ExtendedError,
};

static HRESULT license_sat_result_create(IMapView_HSTRING_LicenseSatisfactionInfo *infos,
        HRESULT ext_err, ILicenseSatisfactionResult **out)
{
    struct license_sat_result *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->ILicenseSatisfactionResult_iface.lpVtbl = &lsr_vtbl;
    impl->ref = 1;
    impl->infos = infos;
    if (infos) IMapView_HSTRING_LicenseSatisfactionInfo_AddRef(infos);
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ILicenseSatisfactionResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->ILicenseSatisfactionResult_iface;
    return S_OK;
}

/* =====================================================================
 * LicenseManager static factory (ILicenseManagerStatics + 2)
 * ===================================================================== */
struct license_mgr_factory
{
    IActivationFactory IActivationFactory_iface;
    ILicenseManagerStatics ILicenseManagerStatics_iface;
    ILicenseManagerStatics2 ILicenseManagerStatics2_iface;
    LONG ref;
};

static inline struct license_mgr_factory *lm_from_factory(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct license_mgr_factory, IActivationFactory_iface);
}

static HRESULT WINAPI lm_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct license_mgr_factory *impl = lm_from_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILicenseManagerStatics))
    {
        *out = &impl->ILicenseManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILicenseManagerStatics2))
    {
        *out = &impl->ILicenseManagerStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lm_factory_AddRef(IActivationFactory *i) { return InterlockedIncrement(&lm_from_factory(i)->ref); }
static ULONG WINAPI lm_factory_Release(IActivationFactory *i) { return InterlockedDecrement(&lm_from_factory(i)->ref); }

static HRESULT WINAPI lm_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[3] = { IID_IActivationFactory, IID_ILicenseManagerStatics, IID_ILicenseManagerStatics2 };
    return store_alloc_iids(list, 3, c, id);
}
static HRESULT WINAPI lm_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_LicenseManagement_LicenseManager, n);
}
static HRESULT WINAPI lm_factory_GetTL(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI lm_factory_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl lm_factory_vtbl =
{
    lm_factory_QI, lm_factory_AddRef, lm_factory_Release,
    lm_factory_GetIids, lm_factory_GetRCN, lm_factory_GetTL,
    lm_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(lm1, ILicenseManagerStatics, struct license_mgr_factory, IActivationFactory_iface)

static HRESULT WINAPI lm1_AddLicenseAsync(ILicenseManagerStatics *iface, IBuffer *license,
        IAsyncAction **action)
{
    IBufferByteAccess *access = NULL;
    BYTE *bytes = NULL;
    UINT32 len = 0;
    HANDLE clip = NULL;
    HRESULT hr = S_OK;

    TRACE("(%p, %p)\n", license, action);
    if (!action) return E_INVALIDARG;
    *action = NULL;
    if (!license) return E_INVALIDARG;

    hr = IBuffer_get_Length(license, &len);
    if (SUCCEEDED(hr) && len > 0)
    {
        hr = IBuffer_QueryInterface(license, &IID_IBufferByteAccess, (void **)&access);
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer(access, &bytes);
            if (SUCCEEDED(hr) && bytes)
            {
                if (SUCCEEDED(hr = ClipOpen(&clip)))
                {
                    hr = ClipInstallLicense(clip, bytes, len, NULL, NULL);
                    ClipClose(clip);
                }
            }
            IBufferByteAccess_Release(access);
        }
    }

    return store_async_action_create(hr, action);
}

static HRESULT WINAPI lm1_GetSatisfactionInfosAsync(ILicenseManagerStatics *iface,
        IIterable_HSTRING *content_ids, IIterable_HSTRING *key_ids,
        IAsyncOperation_LicenseSatisfactionResult **operation)
{
    struct store_map_entry *entries = NULL;
    UINT32 count = 0, cap = 0, i;
    IMapView_HSTRING_LicenseSatisfactionInfo *map_view = NULL;
    ILicenseSatisfactionResult *result = NULL;
    HANDLE clip = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", content_ids, key_ids, operation);
    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    ClipOpen(&clip);

    if (content_ids)
    {
        IIterator_HSTRING *it = NULL;
        if (SUCCEEDED(IIterable_HSTRING_First(content_ids, &it)) && it)
        {
            boolean has = FALSE;
            while (SUCCEEDED(IIterator_HSTRING_get_HasCurrent(it, &has)) && has)
            {
                HSTRING cid = NULL;
                if (SUCCEEDED(IIterator_HSTRING_get_Current(it, &cid)) && cid)
                {
                    const WCHAR *raw = WindowsGetStringRawBuffer(cid, NULL);
                    DWORD satisfied = 0;
                    ILicenseSatisfactionInfo *info = NULL;

                    if (clip && raw && raw[0])
                        ClipGetQueryResults(clip, raw, &satisfied, NULL);

                    if (SUCCEEDED(license_sat_info_create(satisfied != 0, &info)))
                    {
                        if (count == cap)
                        {
                            UINT32 new_cap = cap ? cap * 2 : 8;
                            struct store_map_entry *ne = realloc(entries, new_cap * sizeof(*entries));
                            if (ne) { entries = ne; cap = new_cap; }
                        }
                        if (count < cap)
                        {
                            entries[count].key = cid;
                            entries[count].value = (IUnknown *)info;
                            count++;
                            cid = NULL;
                        }
                        else
                        {
                            ILicenseSatisfactionInfo_Release(info);
                        }
                    }
                    WindowsDeleteString(cid);
                }
                if (FAILED(IIterator_HSTRING_MoveNext(it, &has)) || !has)
                    break;
            }
            IIterator_HSTRING_Release(it);
        }
    }

    if (clip) ClipClose(clip);

    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_LicenseSatisfactionInfo,
            &IID_IIterable_IKeyValuePair_HSTRING_LicenseSatisfactionInfo,
            &IID_IIterator_IKeyValuePair_HSTRING_LicenseSatisfactionInfo,
            &IID_IKeyValuePair_HSTRING_LicenseSatisfactionInfo,
            entries, count, (void **)&map_view);

    for (i = 0; i < count; i++)
    {
        WindowsDeleteString(entries[i].key);
        if (entries[i].value) IUnknown_Release(entries[i].value);
    }
    free(entries);

    if (FAILED(hr)) return hr;

    hr = license_sat_result_create(map_view, S_OK, &result);
    IMapView_HSTRING_LicenseSatisfactionInfo_Release(map_view);
    if (FAILED(hr)) return hr;

    return store_async_obj_create(&IID_IAsyncOperation_LicenseSatisfactionResult,
            S_OK, (IUnknown *)result, (void **)operation);
}

static const ILicenseManagerStaticsVtbl lm1_vtbl =
{
    lm1_QueryInterface, lm1_AddRef, lm1_Release,
    lm1_GetIids, lm1_GetRuntimeClassName, lm1_GetTrustLevel,
    lm1_AddLicenseAsync,
    lm1_GetSatisfactionInfosAsync,
};

DEFINE_IINSPECTABLE(lm2, ILicenseManagerStatics2, struct license_mgr_factory, IActivationFactory_iface)

static HRESULT WINAPI lm2_RefreshLicensesAsync(ILicenseManagerStatics2 *iface,
        LicenseRefreshOption refresh_option, IAsyncAction **action)
{
    HANDLE clip = NULL;
    HRESULT hr = S_OK;

    TRACE("(%d, %p)\n", refresh_option, action);
    if (!action) return E_INVALIDARG;
    *action = NULL;

    if (SUCCEEDED(ClipOpen(&clip)))
    {
        hr = ClipRefreshLicense(clip, NULL);
        ClipClose(clip);
    }
    Reset();

    return store_async_action_create(hr, action);
}

static const ILicenseManagerStatics2Vtbl lm2_vtbl =
{
    lm2_QueryInterface, lm2_AddRef, lm2_Release,
    lm2_GetIids, lm2_GetRuntimeClassName, lm2_GetTrustLevel,
    lm2_RefreshLicensesAsync,
};

static struct license_mgr_factory license_mgr_factory_impl =
{
    { &lm_factory_vtbl },
    { &lm1_vtbl },
    { &lm2_vtbl },
    1,
};

IActivationFactory *license_manager_factory = &license_mgr_factory_impl.IActivationFactory_iface;
