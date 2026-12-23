/*
 * WinRT Windows.ApplicationModel.Store.CurrentApp & Preview.StorePreview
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

/* =====================================================================
 * LicenseInformation
 * ===================================================================== */
struct license_info
{
    ILicenseInformation ILicenseInformation_iface;
    IUnknown *ftm;
    LONG ref;
    boolean is_active;
    IMapView_HSTRING_ProductLicense *product_licenses;
    LONG next_cookie;
};

static inline struct license_info *li_from(ILicenseInformation *i) { return CONTAINING_RECORD(i, struct license_info, ILicenseInformation_iface); }

static HRESULT WINAPI li_QI(ILicenseInformation *iface, REFIID iid, void **out)
{
    struct license_info *impl = li_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ILicenseInformation))
    {
        *out = &impl->ILicenseInformation_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI li_AddRef(ILicenseInformation *i) { return InterlockedIncrement(&li_from(i)->ref); }
static ULONG WINAPI li_Release(ILicenseInformation *i)
{
    struct license_info *impl = li_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->product_licenses) IMapView_HSTRING_ProductLicense_Release(impl->product_licenses);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI li_GetIids(ILicenseInformation *i, ULONG *c, IID **id) { const IID list[1] = { IID_ILicenseInformation }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI li_GetRCN(ILicenseInformation *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_LicenseInformation, n); }
static HRESULT WINAPI li_GetTL(ILicenseInformation *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI li_get_ProductLicenses(ILicenseInformation *i, IMapView_HSTRING_ProductLicense **v)
{
    struct license_info *impl = li_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->product_licenses;
    if (*v) IMapView_HSTRING_ProductLicense_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI li_get_ExpirationDate(ILicenseInformation *i, DateTime *v) { if (!v) return E_INVALIDARG; v->UniversalTime = 0x7fffffffffffffffLL; return S_OK; }
static HRESULT WINAPI li_get_IsActive(ILicenseInformation *i, boolean *v) { if (!v) return E_INVALIDARG; *v = li_from(i)->is_active; return S_OK; }
static HRESULT WINAPI li_get_IsTrial(ILicenseInformation *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI li_add_LicenseChanged(ILicenseInformation *i, ILicenseChangedEventHandler *h, EventRegistrationToken *cookie)
{
    if (!cookie) return E_INVALIDARG;
    cookie->value = InterlockedIncrement(&li_from(i)->next_cookie);
    return S_OK;
}
static HRESULT WINAPI li_remove_LicenseChanged(ILicenseInformation *i, EventRegistrationToken cookie) { return S_OK; }

static const ILicenseInformationVtbl li_vtbl =
{
    li_QI, li_AddRef, li_Release, li_GetIids, li_GetRCN, li_GetTL,
    li_get_ProductLicenses, li_get_ExpirationDate, li_get_IsActive, li_get_IsTrial,
    li_add_LicenseChanged, li_remove_LicenseChanged,
};

static HRESULT license_info_create(boolean is_active, ILicenseInformation **out)
{
    struct license_info *impl;
    HRESULT hr;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->ILicenseInformation_iface.lpVtbl = &li_vtbl;
    impl->ref = 1;
    impl->is_active = is_active;
    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_ProductLicense,
            &IID_IIterable_IKeyValuePair_HSTRING_ProductLicense,
            &IID_IIterator_IKeyValuePair_HSTRING_ProductLicense,
            &IID_IKeyValuePair_HSTRING_ProductLicense,
            NULL, 0, (void **)&impl->product_licenses);
    if (FAILED(hr)) { free(impl); return hr; }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->ILicenseInformation_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->ILicenseInformation_iface;
    return S_OK;
}

/* =====================================================================
 * ListingInformation
 * ===================================================================== */
struct listing_info
{
    IListingInformation IListingInformation_iface;
    IListingInformation2 IListingInformation2_iface;
    IUnknown *ftm;
    LONG ref;
    IMapView_HSTRING_ProductListing *product_listings;
};

static inline struct listing_info *lst_from(IListingInformation *i) { return CONTAINING_RECORD(i, struct listing_info, IListingInformation_iface); }

static HRESULT WINAPI lst_QI(IListingInformation *iface, REFIID iid, void **out)
{
    struct listing_info *impl = lst_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IListingInformation))
    {
        *out = &impl->IListingInformation_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IListingInformation2))
    {
        *out = &impl->IListingInformation2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI lst_AddRef(IListingInformation *i) { return InterlockedIncrement(&lst_from(i)->ref); }
static ULONG WINAPI lst_Release(IListingInformation *i)
{
    struct listing_info *impl = lst_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->product_listings) IMapView_HSTRING_ProductListing_Release(impl->product_listings);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI lst_GetIids(IListingInformation *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IListingInformation, IID_IListingInformation2 };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI lst_GetRCN(IListingInformation *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_ListingInformation, n); }
static HRESULT WINAPI lst_GetTL(IListingInformation *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI lst_get_CurrentMarket(IListingInformation *i, HSTRING *v) { return store_create_hstring_from_wstr(L"en-US", v); }
static HRESULT WINAPI lst_get_Description(IListingInformation *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }
static HRESULT WINAPI lst_get_ProductListings(IListingInformation *i, IMapView_HSTRING_ProductListing **v)
{
    struct listing_info *impl = lst_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->product_listings;
    if (*v) IMapView_HSTRING_ProductListing_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI lst_get_FormattedPrice(IListingInformation *i, HSTRING *v) { return store_create_hstring_from_wstr(L"$0.00", v); }
static HRESULT WINAPI lst_get_Name(IListingInformation *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }
static HRESULT WINAPI lst_get_AgeRating(IListingInformation *i, UINT32 *v) { if (!v) return E_INVALIDARG; *v = 0; return S_OK; }
static const IListingInformationVtbl lst_vtbl =
{
    lst_QI, lst_AddRef, lst_Release, lst_GetIids, lst_GetRCN, lst_GetTL,
    lst_get_CurrentMarket, lst_get_Description, lst_get_ProductListings,
    lst_get_FormattedPrice, lst_get_Name, lst_get_AgeRating,
};

DEFINE_IINSPECTABLE(lst2, IListingInformation2, struct listing_info, IListingInformation_iface)
static HRESULT WINAPI lst2_get_FormattedBasePrice(IListingInformation2 *i, HSTRING *v) { return store_create_hstring_from_wstr(L"$0.00", v); }
static HRESULT WINAPI lst2_get_SaleEndDate(IListingInformation2 *i, DateTime *v) { if (!v) return E_INVALIDARG; v->UniversalTime = 0; return S_OK; }
static HRESULT WINAPI lst2_get_IsOnSale(IListingInformation2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI lst2_get_CurrencyCode(IListingInformation2 *i, HSTRING *v) { return store_create_hstring_from_wstr(L"USD", v); }
static const IListingInformation2Vtbl lst2_vtbl =
{
    lst2_QueryInterface, lst2_AddRef, lst2_Release,
    lst2_GetIids, lst2_GetRuntimeClassName, lst2_GetTrustLevel,
    lst2_get_FormattedBasePrice, lst2_get_SaleEndDate, lst2_get_IsOnSale, lst2_get_CurrencyCode,
};

static HRESULT listing_info_create(IListingInformation **out)
{
    struct listing_info *impl;
    HRESULT hr;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IListingInformation_iface.lpVtbl = &lst_vtbl;
    impl->IListingInformation2_iface.lpVtbl = &lst2_vtbl;
    impl->ref = 1;
    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_ProductListing,
            &IID_IIterable_IKeyValuePair_HSTRING_ProductListing,
            &IID_IIterator_IKeyValuePair_HSTRING_ProductListing,
            &IID_IKeyValuePair_HSTRING_ProductListing,
            NULL, 0, (void **)&impl->product_listings);
    if (FAILED(hr)) { free(impl); return hr; }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IListingInformation_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IListingInformation_iface;
    return S_OK;
}

/* =====================================================================
 * PurchaseResults
 * ===================================================================== */
struct legacy_purchase_results
{
    IPurchaseResults IPurchaseResults_iface;
    IUnknown *ftm;
    LONG ref;
    ProductPurchaseStatus status;
    HSTRING offer_id;
};
static inline struct legacy_purchase_results *lpr_from(IPurchaseResults *i) { return CONTAINING_RECORD(i, struct legacy_purchase_results, IPurchaseResults_iface); }
static HRESULT WINAPI lpr_QI(IPurchaseResults *iface, REFIID iid, void **out)
{
    struct legacy_purchase_results *impl = lpr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPurchaseResults))
    {
        *out = &impl->IPurchaseResults_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI lpr_AddRef(IPurchaseResults *i) { return InterlockedIncrement(&lpr_from(i)->ref); }
static ULONG WINAPI lpr_Release(IPurchaseResults *i)
{
    struct legacy_purchase_results *impl = lpr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); WindowsDeleteString(impl->offer_id); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI lpr_GetIids(IPurchaseResults *i, ULONG *c, IID **id) { const IID list[1] = { IID_IPurchaseResults }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI lpr_GetRCN(IPurchaseResults *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_PurchaseResults, n); }
static HRESULT WINAPI lpr_GetTL(IPurchaseResults *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI lpr_get_Status(IPurchaseResults *i, ProductPurchaseStatus *v) { if (!v) return E_INVALIDARG; *v = lpr_from(i)->status; return S_OK; }
static HRESULT WINAPI lpr_get_TransactionId(IPurchaseResults *i, GUID *v) { if (!v) return E_INVALIDARG; memset(v, 0, sizeof(*v)); return S_OK; }
static HRESULT WINAPI lpr_get_ReceiptXml(IPurchaseResults *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }
static HRESULT WINAPI lpr_get_OfferId(IPurchaseResults *i, HSTRING *v) { return store_dup_hstring(lpr_from(i)->offer_id, v); }
static const IPurchaseResultsVtbl lpr_vtbl =
{
    lpr_QI, lpr_AddRef, lpr_Release, lpr_GetIids, lpr_GetRCN, lpr_GetTL,
    lpr_get_Status, lpr_get_TransactionId, lpr_get_ReceiptXml, lpr_get_OfferId,
};

static HRESULT legacy_purchase_results_create(ProductPurchaseStatus status, HSTRING offer_id,
        IPurchaseResults **out)
{
    struct legacy_purchase_results *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IPurchaseResults_iface.lpVtbl = &lpr_vtbl;
    impl->ref = 1;
    impl->status = status;
    store_dup_hstring(offer_id, &impl->offer_id);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPurchaseResults_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IPurchaseResults_iface;
    return S_OK;
}

/* =====================================================================
 * ProductPurchaseDisplayProperties
 * ===================================================================== */
struct prod_disp_props
{
    IProductPurchaseDisplayProperties IProductPurchaseDisplayProperties_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING name;
    HSTRING desc;
    IUriRuntimeClass *image;
};
static inline struct prod_disp_props *pdp_from(IProductPurchaseDisplayProperties *i) { return CONTAINING_RECORD(i, struct prod_disp_props, IProductPurchaseDisplayProperties_iface); }
static HRESULT WINAPI pdp_QI(IProductPurchaseDisplayProperties *iface, REFIID iid, void **out)
{
    struct prod_disp_props *impl = pdp_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IProductPurchaseDisplayProperties))
    {
        *out = &impl->IProductPurchaseDisplayProperties_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pdp_AddRef(IProductPurchaseDisplayProperties *i) { return InterlockedIncrement(&pdp_from(i)->ref); }
static ULONG WINAPI pdp_Release(IProductPurchaseDisplayProperties *i)
{
    struct prod_disp_props *impl = pdp_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->image) IUriRuntimeClass_Release(impl->image);
        WindowsDeleteString(impl->name);
        WindowsDeleteString(impl->desc);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI pdp_GetIids(IProductPurchaseDisplayProperties *i, ULONG *c, IID **id) { const IID list[1] = { IID_IProductPurchaseDisplayProperties }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI pdp_GetRCN(IProductPurchaseDisplayProperties *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_ProductPurchaseDisplayProperties, n); }
static HRESULT WINAPI pdp_GetTL(IProductPurchaseDisplayProperties *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pdp_get_Name(IProductPurchaseDisplayProperties *i, HSTRING *v)
{
    struct prod_disp_props *impl = pdp_from(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = store_dup_hstring(impl->name, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI pdp_put_Name(IProductPurchaseDisplayProperties *i, HSTRING v)
{
    struct prod_disp_props *impl = pdp_from(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(v, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(impl->name);
    impl->name = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pdp_get_Description(IProductPurchaseDisplayProperties *i, HSTRING *v)
{
    struct prod_disp_props *impl = pdp_from(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = store_dup_hstring(impl->desc, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI pdp_put_Description(IProductPurchaseDisplayProperties *i, HSTRING v)
{
    struct prod_disp_props *impl = pdp_from(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(v, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(impl->desc);
    impl->desc = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pdp_get_Image(IProductPurchaseDisplayProperties *i, IUriRuntimeClass **v)
{
    struct prod_disp_props *impl = pdp_from(i);
    if (!v) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *v = impl->image;
    if (*v) IUriRuntimeClass_AddRef(*v);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pdp_put_Image(IProductPurchaseDisplayProperties *i, IUriRuntimeClass *v)
{
    struct prod_disp_props *impl = pdp_from(i);
    IUriRuntimeClass *old;
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->image;
    impl->image = v;
    if (v) IUriRuntimeClass_AddRef(v);
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUriRuntimeClass_Release(old);
    return S_OK;
}
static const IProductPurchaseDisplayPropertiesVtbl pdp_vtbl =
{
    pdp_QI, pdp_AddRef, pdp_Release, pdp_GetIids, pdp_GetRCN, pdp_GetTL,
    pdp_get_Name, pdp_put_Name, pdp_get_Description, pdp_put_Description, pdp_get_Image, pdp_put_Image,
};

static HRESULT prod_disp_props_create(HSTRING name, IProductPurchaseDisplayProperties **out)
{
    struct prod_disp_props *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IProductPurchaseDisplayProperties_iface.lpVtbl = &pdp_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    store_dup_hstring(name, &impl->name);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IProductPurchaseDisplayProperties_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IProductPurchaseDisplayProperties_iface;
    return S_OK;
}

struct prod_disp_props_factory
{
    IActivationFactory IActivationFactory_iface;
    IProductPurchaseDisplayPropertiesFactory IProductPurchaseDisplayPropertiesFactory_iface;
    LONG ref;
};
static inline struct prod_disp_props_factory *pdpf_from(IActivationFactory *i) { return CONTAINING_RECORD(i, struct prod_disp_props_factory, IActivationFactory_iface); }
static HRESULT WINAPI pdpf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct prod_disp_props_factory *impl = pdpf_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IProductPurchaseDisplayPropertiesFactory))
    {
        *out = &impl->IProductPurchaseDisplayPropertiesFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pdpf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&pdpf_from(i)->ref); }
static ULONG WINAPI pdpf_Release(IActivationFactory *i) { return InterlockedDecrement(&pdpf_from(i)->ref); }
static HRESULT WINAPI pdpf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IProductPurchaseDisplayPropertiesFactory };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI pdpf_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_ProductPurchaseDisplayProperties, n); }
static HRESULT WINAPI pdpf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pdpf_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    return prod_disp_props_create(NULL, (IProductPurchaseDisplayProperties **)out);
}
static const IActivationFactoryVtbl pdpf_vtbl = { pdpf_QI, pdpf_AddRef, pdpf_Release, pdpf_GetIids, pdpf_GetRCN, pdpf_GetTL, pdpf_ActivateInstance };

DEFINE_IINSPECTABLE(pdpf2, IProductPurchaseDisplayPropertiesFactory, struct prod_disp_props_factory, IActivationFactory_iface)
static HRESULT WINAPI pdpf2_CreateProductPurchaseDisplayProperties(IProductPurchaseDisplayPropertiesFactory *i,
        HSTRING name, IProductPurchaseDisplayProperties **out)
{
    return prod_disp_props_create(name, out);
}
static const IProductPurchaseDisplayPropertiesFactoryVtbl pdpf2_vtbl =
{
    pdpf2_QueryInterface, pdpf2_AddRef, pdpf2_Release,
    pdpf2_GetIids, pdpf2_GetRuntimeClassName, pdpf2_GetTrustLevel,
    pdpf2_CreateProductPurchaseDisplayProperties,
};
static struct prod_disp_props_factory prod_disp_props_factory_impl = { { &pdpf_vtbl }, { &pdpf2_vtbl }, 1 };
IActivationFactory *product_purchase_display_properties_factory = &prod_disp_props_factory_impl.IActivationFactory_iface;

/* =====================================================================
 * CurrentApp static factory
 * ===================================================================== */
struct current_app_factory
{
    IActivationFactory IActivationFactory_iface;
    ICurrentApp ICurrentApp_iface;
    ICurrentApp2Statics ICurrentApp2Statics_iface;
    ICurrentAppStaticsWithFiltering ICurrentAppStaticsWithFiltering_iface;
    ICurrentAppWithConsumables ICurrentAppWithConsumables_iface;
    ICurrentAppWithCampaignId ICurrentAppWithCampaignId_iface;
    LONG ref;
};

static inline struct current_app_factory *ca_from(IActivationFactory *i) { return CONTAINING_RECORD(i, struct current_app_factory, IActivationFactory_iface); }

static HRESULT WINAPI ca_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct current_app_factory *impl = ca_from(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICurrentApp)) { *out = &impl->ICurrentApp_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICurrentApp2Statics)) { *out = &impl->ICurrentApp2Statics_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICurrentAppStaticsWithFiltering)) { *out = &impl->ICurrentAppStaticsWithFiltering_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICurrentAppWithConsumables)) { *out = &impl->ICurrentAppWithConsumables_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICurrentAppWithCampaignId)) { *out = &impl->ICurrentAppWithCampaignId_iface; IInspectable_AddRef(*out); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ca_factory_AddRef(IActivationFactory *i) { return InterlockedIncrement(&ca_from(i)->ref); }
static ULONG WINAPI ca_factory_Release(IActivationFactory *i) { return InterlockedDecrement(&ca_from(i)->ref); }
static HRESULT WINAPI ca_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[6] =
    {
        IID_IActivationFactory, IID_ICurrentApp, IID_ICurrentApp2Statics,
        IID_ICurrentAppStaticsWithFiltering, IID_ICurrentAppWithConsumables, IID_ICurrentAppWithCampaignId,
    };
    return store_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ca_factory_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_CurrentApp, n); }
static HRESULT WINAPI ca_factory_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ca_factory_ActivateInstance(IActivationFactory *i, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl ca_factory_vtbl =
{
    ca_factory_QI, ca_factory_AddRef, ca_factory_Release,
    ca_factory_GetIids, ca_factory_GetRCN, ca_factory_GetTL, ca_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(ca1, ICurrentApp, struct current_app_factory, IActivationFactory_iface)
static HRESULT WINAPI ca1_get_LicenseInformation(ICurrentApp *iface, ILicenseInformation **value)
{
    WCHAR pfn[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 len = ARRAY_SIZE(pfn);
    BOOL licensed = FALSE;

    if (!value) return E_INVALIDARG;
    if (SUCCEEDED(store_get_current_pfn(pfn, &len)))
        ClipGetIsAppLicensed(pfn, NULL, NULL, NULL, NULL, &licensed, NULL);
    return license_info_create(licensed ? TRUE : FALSE, value);
}
static HRESULT WINAPI ca1_get_LinkUri(ICurrentApp *iface, IUriRuntimeClass **value) { if (!value) return E_INVALIDARG; *value = NULL; return S_OK; }
static HRESULT WINAPI ca1_get_AppId(ICurrentApp *iface, GUID *value) { if (!value) return E_INVALIDARG; memset(value, 0, sizeof(*value)); return S_OK; }
static HRESULT WINAPI ca1_RequestAppPurchaseAsync(ICurrentApp *iface, boolean include_receipt, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI ca1_RequestProductPurchaseAsync(ICurrentApp *iface, HSTRING product_id, boolean include_receipt, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI ca1_LoadListingInformationAsync(ICurrentApp *iface, IAsyncOperation_ListingInformation **op)
{
    IListingInformation *lst = NULL;
    HRESULT hr = listing_info_create(&lst);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_ListingInformation, S_OK, (IUnknown *)lst, (void **)op);
}
static HRESULT WINAPI ca1_GetAppReceiptAsync(ICurrentApp *iface, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI ca1_GetProductReceiptAsync(ICurrentApp *iface, HSTRING product_id, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static const ICurrentAppVtbl ca1_vtbl =
{
    ca1_QueryInterface, ca1_AddRef, ca1_Release, ca1_GetIids, ca1_GetRuntimeClassName, ca1_GetTrustLevel,
    ca1_get_LicenseInformation, ca1_get_LinkUri, ca1_get_AppId, ca1_RequestAppPurchaseAsync,
    ca1_RequestProductPurchaseAsync, ca1_LoadListingInformationAsync, ca1_GetAppReceiptAsync, ca1_GetProductReceiptAsync,
};

DEFINE_IINSPECTABLE(ca2, ICurrentApp2Statics, struct current_app_factory, IActivationFactory_iface)
static HRESULT WINAPI ca2_GetCustomerPurchaseIdAsync(ICurrentApp2Statics *i, HSTRING ticket, HSTRING pub_uid, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI ca2_GetCustomerCollectionsIdAsync(ICurrentApp2Statics *i, HSTRING ticket, HSTRING pub_uid, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static const ICurrentApp2StaticsVtbl ca2_vtbl =
{
    ca2_QueryInterface, ca2_AddRef, ca2_Release, ca2_GetIids, ca2_GetRuntimeClassName, ca2_GetTrustLevel,
    ca2_GetCustomerPurchaseIdAsync, ca2_GetCustomerCollectionsIdAsync,
};

DEFINE_IINSPECTABLE(caf, ICurrentAppStaticsWithFiltering, struct current_app_factory, IActivationFactory_iface)
static HRESULT WINAPI caf_LoadListingInformationByProductIdsAsync(ICurrentAppStaticsWithFiltering *i,
        IIterable_HSTRING *product_ids, IAsyncOperation_ListingInformation **op)
{
    IListingInformation *lst = NULL;
    HRESULT hr = listing_info_create(&lst);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_ListingInformation, S_OK, (IUnknown *)lst, (void **)op);
}
static HRESULT WINAPI caf_LoadListingInformationByKeywordsAsync(ICurrentAppStaticsWithFiltering *i,
        IIterable_HSTRING *keywords, IAsyncOperation_ListingInformation **op)
{
    return caf_LoadListingInformationByProductIdsAsync(i, keywords, op);
}
static HRESULT WINAPI caf_ReportProductFulfillment(ICurrentAppStaticsWithFiltering *i, HSTRING product_id)
{
    return S_OK;
}
static const ICurrentAppStaticsWithFilteringVtbl caf_vtbl =
{
    caf_QueryInterface, caf_AddRef, caf_Release, caf_GetIids, caf_GetRuntimeClassName, caf_GetTrustLevel,
    caf_LoadListingInformationByProductIdsAsync, caf_LoadListingInformationByKeywordsAsync, caf_ReportProductFulfillment,
};

DEFINE_IINSPECTABLE(cac, ICurrentAppWithConsumables, struct current_app_factory, IActivationFactory_iface)
static HRESULT WINAPI cac_ReportConsumableFulfillmentAsync(ICurrentAppWithConsumables *i,
        HSTRING product_id, GUID tx_id, IAsyncOperation_FulfillmentResult **op)
{
    return store_async_uint32_create(&IID_IAsyncOperation_FulfillmentResult, S_OK,
            FulfillmentResult_NothingToFulfill, (void **)op);
}
static HRESULT WINAPI cac_RequestProductPurchaseWithResultsAsync(ICurrentAppWithConsumables *i,
        HSTRING product_id, IAsyncOperation_PurchaseResults **op)
{
    IPurchaseResults *res = NULL;
    HRESULT hr = legacy_purchase_results_create(ProductPurchaseStatus_NotPurchased, NULL, &res);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_PurchaseResults, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI cac_RequestProductPurchaseWithDisplayPropertiesAsync(ICurrentAppWithConsumables *i,
        HSTRING product_id, HSTRING offer_id, IProductPurchaseDisplayProperties *props,
        IAsyncOperation_PurchaseResults **op)
{
    IPurchaseResults *res = NULL;
    HRESULT hr = legacy_purchase_results_create(ProductPurchaseStatus_NotPurchased, offer_id, &res);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_PurchaseResults, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI cac_GetUnfulfilledConsumablesAsync(ICurrentAppWithConsumables *i,
        IAsyncOperation_IVectorView_UnfulfilledConsumable **op)
{
    IVectorView_UnfulfilledConsumable *view = NULL;
    HRESULT hr = store_vector_view_obj_create(&IID_IVectorView_UnfulfilledConsumable,
            &IID_IIterable_UnfulfilledConsumable, &IID_IIterator_UnfulfilledConsumable,
            NULL, 0, (void **)&view);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_IVectorView_UnfulfilledConsumable,
            S_OK, (IUnknown *)view, (void **)op);
}
static const ICurrentAppWithConsumablesVtbl cac_vtbl =
{
    cac_QueryInterface, cac_AddRef, cac_Release, cac_GetIids, cac_GetRuntimeClassName, cac_GetTrustLevel,
    cac_ReportConsumableFulfillmentAsync, cac_RequestProductPurchaseWithResultsAsync,
    cac_RequestProductPurchaseWithDisplayPropertiesAsync, cac_GetUnfulfilledConsumablesAsync,
};

DEFINE_IINSPECTABLE(cacam, ICurrentAppWithCampaignId, struct current_app_factory, IActivationFactory_iface)
static HRESULT WINAPI cacam_GetAppPurchaseCampaignIdAsync(ICurrentAppWithCampaignId *i, IAsyncOperation_HSTRING **op)
{
    return store_async_hstring_create(S_OK, NULL, op);
}
static const ICurrentAppWithCampaignIdVtbl cacam_vtbl =
{
    cacam_QueryInterface, cacam_AddRef, cacam_Release,
    cacam_GetIids, cacam_GetRuntimeClassName, cacam_GetTrustLevel,
    cacam_GetAppPurchaseCampaignIdAsync,
};

static struct current_app_factory current_app_factory_impl =
{
    { &ca_factory_vtbl }, { &ca1_vtbl }, { &ca2_vtbl }, { &caf_vtbl }, { &cac_vtbl }, { &cacam_vtbl }, 1,
};
IActivationFactory *current_app_factory = &current_app_factory_impl.IActivationFactory_iface;

/* =====================================================================
 * StorePreview (Windows.ApplicationModel.Store.Preview.StorePreview)
 * ===================================================================== */
struct preview_purchase_results
{
    IStorePreviewPurchaseResults IStorePreviewPurchaseResults_iface;
    IUnknown *ftm;
    LONG ref;
    StorePreviewProductPurchaseStatus status;
};
static inline struct preview_purchase_results *ppr_from(IStorePreviewPurchaseResults *i) { return CONTAINING_RECORD(i, struct preview_purchase_results, IStorePreviewPurchaseResults_iface); }
static HRESULT WINAPI ppr_QI(IStorePreviewPurchaseResults *iface, REFIID iid, void **out)
{
    struct preview_purchase_results *impl = ppr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePreviewPurchaseResults))
    {
        *out = &impl->IStorePreviewPurchaseResults_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ppr_AddRef(IStorePreviewPurchaseResults *i) { return InterlockedIncrement(&ppr_from(i)->ref); }
static ULONG WINAPI ppr_Release(IStorePreviewPurchaseResults *i)
{
    struct preview_purchase_results *impl = ppr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI ppr_GetIids(IStorePreviewPurchaseResults *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStorePreviewPurchaseResults }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI ppr_GetRCN(IStorePreviewPurchaseResults *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_Preview_StorePreviewPurchaseResults, n); }
static HRESULT WINAPI ppr_GetTL(IStorePreviewPurchaseResults *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ppr_get_ProductPurchaseStatus(IStorePreviewPurchaseResults *i, StorePreviewProductPurchaseStatus *v) { if (!v) return E_INVALIDARG; *v = ppr_from(i)->status; return S_OK; }
static const IStorePreviewPurchaseResultsVtbl ppr_vtbl =
{
    ppr_QI, ppr_AddRef, ppr_Release, ppr_GetIids, ppr_GetRCN, ppr_GetTL, ppr_get_ProductPurchaseStatus,
};

struct store_preview_factory
{
    IActivationFactory IActivationFactory_iface;
    IStorePreview IStorePreview_iface;
    LONG ref;
};
static inline struct store_preview_factory *sprev_from(IActivationFactory *i) { return CONTAINING_RECORD(i, struct store_preview_factory, IActivationFactory_iface); }
static HRESULT WINAPI sprev_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct store_preview_factory *impl = sprev_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorePreview))
    {
        *out = &impl->IStorePreview_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sprev_AddRef(IActivationFactory *i) { return InterlockedIncrement(&sprev_from(i)->ref); }
static ULONG WINAPI sprev_Release(IActivationFactory *i) { return InterlockedDecrement(&sprev_from(i)->ref); }
static HRESULT WINAPI sprev_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IStorePreview };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sprev_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_Store_Preview_StorePreview, n); }
static HRESULT WINAPI sprev_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sprev_ActivateInstance(IActivationFactory *i, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl sprev_factory_vtbl = { sprev_QI, sprev_AddRef, sprev_Release, sprev_GetIids, sprev_GetRCN, sprev_GetTL, sprev_ActivateInstance };

DEFINE_IINSPECTABLE(sprev1, IStorePreview, struct store_preview_factory, IActivationFactory_iface)
static HRESULT WINAPI sprev1_RequestProductPurchaseByProductIdAndSkuIdAsync(IStorePreview *i,
        HSTRING product_id, HSTRING sku_id, IAsyncOperation_StorePreviewPurchaseResults **op)
{
    struct preview_purchase_results *res;
    if (!op) return E_INVALIDARG;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IStorePreviewPurchaseResults_iface.lpVtbl = &ppr_vtbl;
    res->ref = 1;
    res->status = StorePreviewProductPurchaseStatus_NotPurchased;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStorePreviewPurchaseResults_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);
    return store_async_obj_create(&IID_IAsyncOperation_StorePreviewPurchaseResults, S_OK,
            (IUnknown *)&res->IStorePreviewPurchaseResults_iface, (void **)op);
}
static HRESULT WINAPI sprev1_LoadAddOnProductInfosAsync(IStorePreview *i,
        IAsyncOperation_IVectorView_StorePreviewProductInfo **op)
{
    IVectorView_StorePreviewProductInfo *view = NULL;
    HRESULT hr = store_vector_view_obj_create(&IID_IVectorView_StorePreviewProductInfo,
            &IID_IIterable_StorePreviewProductInfo, &IID_IIterator_StorePreviewProductInfo,
            NULL, 0, (void **)&view);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_IVectorView_StorePreviewProductInfo,
            S_OK, (IUnknown *)view, (void **)op);
}
static const IStorePreviewVtbl sprev1_vtbl =
{
    sprev1_QueryInterface, sprev1_AddRef, sprev1_Release,
    sprev1_GetIids, sprev1_GetRuntimeClassName, sprev1_GetTrustLevel,
    sprev1_RequestProductPurchaseByProductIdAndSkuIdAsync,
    sprev1_LoadAddOnProductInfosAsync,
};
static struct store_preview_factory store_preview_factory_impl = { { &sprev_factory_vtbl }, { &sprev1_vtbl }, 1 };
IActivationFactory *store_preview_factory = &store_preview_factory_impl.IActivationFactory_iface;
