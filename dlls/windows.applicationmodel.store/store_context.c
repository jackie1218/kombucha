/*
 * WinRT Windows.Services.Store Implementation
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
 * StorePurchaseResult
 * ===================================================================== */
struct store_purchase_result
{
    IStorePurchaseResult IStorePurchaseResult_iface;
    IUnknown *ftm;
    LONG ref;
    StorePurchaseStatus status;
    HRESULT extended_error;
};

static inline struct store_purchase_result *spr_from(IStorePurchaseResult *i)
{
    return CONTAINING_RECORD(i, struct store_purchase_result, IStorePurchaseResult_iface);
}

static HRESULT WINAPI spr_QI(IStorePurchaseResult *iface, REFIID iid, void **out)
{
    struct store_purchase_result *impl = spr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePurchaseResult))
    {
        *out = &impl->IStorePurchaseResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spr_AddRef(IStorePurchaseResult *i) { return InterlockedIncrement(&spr_from(i)->ref); }
static ULONG WINAPI spr_Release(IStorePurchaseResult *i)
{
    struct store_purchase_result *impl = spr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI spr_GetIids(IStorePurchaseResult *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStorePurchaseResult };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI spr_GetRCN(IStorePurchaseResult *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePurchaseResult, n);
}
static HRESULT WINAPI spr_GetTL(IStorePurchaseResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spr_get_Status(IStorePurchaseResult *i, StorePurchaseStatus *v) { if (!v) return E_INVALIDARG; *v = spr_from(i)->status; return S_OK; }
static HRESULT WINAPI spr_get_ExtendedError(IStorePurchaseResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = spr_from(i)->extended_error; return S_OK; }

static const IStorePurchaseResultVtbl spr_vtbl =
{
    spr_QI, spr_AddRef, spr_Release, spr_GetIids, spr_GetRCN, spr_GetTL,
    spr_get_Status, spr_get_ExtendedError,
};

static HRESULT store_purchase_result_create(StorePurchaseStatus status, HRESULT ext_err,
        IStorePurchaseResult **out)
{
    struct store_purchase_result *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStorePurchaseResult_iface.lpVtbl = &spr_vtbl;
    impl->ref = 1;
    impl->status = status;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorePurchaseResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStorePurchaseResult_iface;
    return S_OK;
}

/* =====================================================================
 * StorePrice
 * ===================================================================== */
struct store_price
{
    IStorePrice IStorePrice_iface;
    IStorePrice2 IStorePrice2_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct store_price *sprice_from(IStorePrice *i) { return CONTAINING_RECORD(i, struct store_price, IStorePrice_iface); }

static HRESULT WINAPI sprice_QI(IStorePrice *iface, REFIID iid, void **out)
{
    struct store_price *impl = sprice_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePrice))
    {
        *out = &impl->IStorePrice_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorePrice2))
    {
        *out = &impl->IStorePrice2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sprice_AddRef(IStorePrice *i) { return InterlockedIncrement(&sprice_from(i)->ref); }
static ULONG WINAPI sprice_Release(IStorePrice *i)
{
    struct store_price *impl = sprice_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sprice_GetIids(IStorePrice *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IStorePrice, IID_IStorePrice2 };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sprice_GetRCN(IStorePrice *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePrice, n);
}
static HRESULT WINAPI sprice_GetTL(IStorePrice *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sprice_get_FormattedBasePrice(IStorePrice *i, HSTRING *v) { return store_create_hstring_from_wstr(L"$0.00", v); }
static HRESULT WINAPI sprice_get_FormattedPrice(IStorePrice *i, HSTRING *v) { return store_create_hstring_from_wstr(L"$0.00", v); }
static HRESULT WINAPI sprice_get_IsOnSale(IStorePrice *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI sprice_get_SaleEndDate(IStorePrice *i, DateTime *v) { if (!v) return E_INVALIDARG; v->UniversalTime = 0; return S_OK; }
static HRESULT WINAPI sprice_get_CurrencyCode(IStorePrice *i, HSTRING *v) { return store_create_hstring_from_wstr(L"USD", v); }
static HRESULT WINAPI sprice_get_FormattedRecurrencePrice(IStorePrice *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }

static const IStorePriceVtbl sprice_vtbl =
{
    sprice_QI, sprice_AddRef, sprice_Release, sprice_GetIids, sprice_GetRCN, sprice_GetTL,
    sprice_get_FormattedBasePrice, sprice_get_FormattedPrice, sprice_get_IsOnSale,
    sprice_get_SaleEndDate, sprice_get_CurrencyCode, sprice_get_FormattedRecurrencePrice,
};

DEFINE_IINSPECTABLE(sprice2, IStorePrice2, struct store_price, IStorePrice_iface)
static HRESULT WINAPI sprice2_get_UnformattedBasePrice(IStorePrice2 *i, HSTRING *v) { return store_create_hstring_from_wstr(L"0.00", v); }
static HRESULT WINAPI sprice2_get_UnformattedPrice(IStorePrice2 *i, HSTRING *v) { return store_create_hstring_from_wstr(L"0.00", v); }
static HRESULT WINAPI sprice2_get_UnformattedRecurrencePrice(IStorePrice2 *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }

static const IStorePrice2Vtbl sprice2_vtbl =
{
    sprice2_QueryInterface, sprice2_AddRef, sprice2_Release,
    sprice2_GetIids, sprice2_GetRuntimeClassName, sprice2_GetTrustLevel,
    sprice2_get_UnformattedBasePrice, sprice2_get_UnformattedPrice, sprice2_get_UnformattedRecurrencePrice,
};

static HRESULT store_price_create(IStorePrice **out)
{
    struct store_price *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStorePrice_iface.lpVtbl = &sprice_vtbl;
    impl->IStorePrice2_iface.lpVtbl = &sprice2_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorePrice_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStorePrice_iface;
    return S_OK;
}

/* =====================================================================
 * StoreProduct
 * ===================================================================== */
struct store_product
{
    IStoreProduct IStoreProduct_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING store_id;
    HSTRING title;
    HSTRING product_kind;
    IStorePrice *price;
};

static inline struct store_product *sprod_from(IStoreProduct *i) { return CONTAINING_RECORD(i, struct store_product, IStoreProduct_iface); }

static HRESULT WINAPI sprod_QI(IStoreProduct *iface, REFIID iid, void **out)
{
    struct store_product *impl = sprod_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreProduct))
    {
        *out = &impl->IStoreProduct_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sprod_AddRef(IStoreProduct *i) { return InterlockedIncrement(&sprod_from(i)->ref); }
static ULONG WINAPI sprod_Release(IStoreProduct *i)
{
    struct store_product *impl = sprod_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->price) IStorePrice_Release(impl->price);
        WindowsDeleteString(impl->store_id);
        WindowsDeleteString(impl->title);
        WindowsDeleteString(impl->product_kind);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sprod_GetIids(IStoreProduct *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStoreProduct };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI sprod_GetRCN(IStoreProduct *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProduct, n);
}
static HRESULT WINAPI sprod_GetTL(IStoreProduct *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sprod_get_StoreId(IStoreProduct *i, HSTRING *v) { return store_dup_hstring(sprod_from(i)->store_id, v); }
static HRESULT WINAPI sprod_get_Language(IStoreProduct *i, HSTRING *v) { return store_create_hstring_from_wstr(L"en-US", v); }
static HRESULT WINAPI sprod_get_Title(IStoreProduct *i, HSTRING *v) { return store_dup_hstring(sprod_from(i)->title, v); }
static HRESULT WINAPI sprod_get_Description(IStoreProduct *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }
static HRESULT WINAPI sprod_get_ProductKind(IStoreProduct *i, HSTRING *v) { return store_dup_hstring(sprod_from(i)->product_kind, v); }
static HRESULT WINAPI sprod_get_HasDigitalDownload(IStoreProduct *i, boolean *v) { if (!v) return E_INVALIDARG; *v = TRUE; return S_OK; }
static HRESULT WINAPI sprod_get_Keywords(IStoreProduct *i, IVectorView_HSTRING **v) { return store_vector_view_hstring_create(NULL, 0, v); }
static HRESULT WINAPI sprod_get_Images(IStoreProduct *i, IVectorView_StoreImage **v)
{
    return store_vector_view_obj_create(&IID_IVectorView_StoreImage, &IID_IIterable_StoreImage,
            &IID_IIterator_StoreImage, NULL, 0, (void **)v);
}
static HRESULT WINAPI sprod_get_Videos(IStoreProduct *i, IVectorView_StoreVideo **v)
{
    return store_vector_view_obj_create(&IID_IVectorView_StoreVideo, &IID_IIterable_StoreVideo,
            &IID_IIterator_StoreVideo, NULL, 0, (void **)v);
}
static HRESULT WINAPI sprod_get_Skus(IStoreProduct *i, IVectorView_StoreSku **v)
{
    return store_vector_view_obj_create(&IID_IVectorView_StoreSku, &IID_IIterable_StoreSku,
            &IID_IIterator_StoreSku, NULL, 0, (void **)v);
}
static HRESULT WINAPI sprod_get_IsInUserCollection(IStoreProduct *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI sprod_get_Price(IStoreProduct *i, IStorePrice **v)
{
    struct store_product *impl = sprod_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->price;
    if (*v) IStorePrice_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sprod_get_ExtendedJsonData(IStoreProduct *i, HSTRING *v) { return store_create_hstring_from_wstr(L"{}", v); }
static HRESULT WINAPI sprod_get_LinkUri(IStoreProduct *i, IUriRuntimeClass **v) { if (!v) return E_INVALIDARG; *v = NULL; return S_OK; }
static HRESULT WINAPI sprod_GetIsAnySkuInstalledAsync(IStoreProduct *i, IAsyncOperation_boolean **op)
{
    return store_async_bool_create(S_OK, FALSE, op);
}
static HRESULT WINAPI sprod_RequestPurchaseAsync(IStoreProduct *i, IAsyncOperation_StorePurchaseResult **op)
{
    IStorePurchaseResult *res = NULL;
    HRESULT hr = store_purchase_result_create(StorePurchaseStatus_NotPurchased, S_OK, &res);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StorePurchaseResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sprod_RequestPurchaseWithPurchasePropertiesAsync(IStoreProduct *i,
        IStorePurchaseProperties *props, IAsyncOperation_StorePurchaseResult **op)
{
    return sprod_RequestPurchaseAsync(i, op);
}
static HRESULT WINAPI sprod_get_InAppOfferToken(IStoreProduct *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }

static const IStoreProductVtbl sprod_vtbl =
{
    sprod_QI, sprod_AddRef, sprod_Release, sprod_GetIids, sprod_GetRCN, sprod_GetTL,
    sprod_get_StoreId, sprod_get_Language, sprod_get_Title, sprod_get_Description,
    sprod_get_ProductKind, sprod_get_HasDigitalDownload, sprod_get_Keywords, sprod_get_Images,
    sprod_get_Videos, sprod_get_Skus, sprod_get_IsInUserCollection, sprod_get_Price,
    sprod_get_ExtendedJsonData, sprod_get_LinkUri, sprod_GetIsAnySkuInstalledAsync,
    sprod_RequestPurchaseAsync, sprod_RequestPurchaseWithPurchasePropertiesAsync, sprod_get_InAppOfferToken,
};

static HRESULT store_product_create(const WCHAR *store_id, const WCHAR *title,
        const WCHAR *kind, IStoreProduct **out)
{
    struct store_product *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreProduct_iface.lpVtbl = &sprod_vtbl;
    impl->ref = 1;
    if (FAILED(hr = store_price_create(&impl->price)))
    {
        free(impl);
        return hr;
    }
    store_create_hstring_from_wstr(store_id, &impl->store_id);
    store_create_hstring_from_wstr(title, &impl->title);
    store_create_hstring_from_wstr(kind, &impl->product_kind);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreProduct_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreProduct_iface;
    return S_OK;
}

/* =====================================================================
 * StoreProductResult
 * ===================================================================== */
struct store_product_result
{
    IStoreProductResult IStoreProductResult_iface;
    IUnknown *ftm;
    LONG ref;
    IStoreProduct *product;
    HRESULT extended_error;
};

static inline struct store_product_result *spres_from(IStoreProductResult *i) { return CONTAINING_RECORD(i, struct store_product_result, IStoreProductResult_iface); }

static HRESULT WINAPI spres_QI(IStoreProductResult *iface, REFIID iid, void **out)
{
    struct store_product_result *impl = spres_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreProductResult))
    {
        *out = &impl->IStoreProductResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spres_AddRef(IStoreProductResult *i) { return InterlockedIncrement(&spres_from(i)->ref); }
static ULONG WINAPI spres_Release(IStoreProductResult *i)
{
    struct store_product_result *impl = spres_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->product) IStoreProduct_Release(impl->product);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI spres_GetIids(IStoreProductResult *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStoreProductResult };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI spres_GetRCN(IStoreProductResult *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProductResult, n);
}
static HRESULT WINAPI spres_GetTL(IStoreProductResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spres_get_Product(IStoreProductResult *i, IStoreProduct **v)
{
    struct store_product_result *impl = spres_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->product;
    if (*v) IStoreProduct_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI spres_get_ExtendedError(IStoreProductResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = spres_from(i)->extended_error;
    return S_OK;
}
static const IStoreProductResultVtbl spres_vtbl =
{
    spres_QI, spres_AddRef, spres_Release, spres_GetIids, spres_GetRCN, spres_GetTL,
    spres_get_Product, spres_get_ExtendedError,
};

static HRESULT store_product_result_create(IStoreProduct *product, HRESULT ext_err,
        IStoreProductResult **out)
{
    struct store_product_result *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreProductResult_iface.lpVtbl = &spres_vtbl;
    impl->ref = 1;
    impl->product = product;
    if (product) IStoreProduct_AddRef(product);
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreProductResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreProductResult_iface;
    return S_OK;
}

/* =====================================================================
 * StoreProductQueryResult & StoreProductPagedQueryResult
 * ===================================================================== */
struct store_product_query_result
{
    IStoreProductQueryResult IStoreProductQueryResult_iface;
    IUnknown *ftm;
    LONG ref;
    IMapView_HSTRING_StoreProduct *products;
    HRESULT extended_error;
};

static inline struct store_product_query_result *spqr_from(IStoreProductQueryResult *i) { return CONTAINING_RECORD(i, struct store_product_query_result, IStoreProductQueryResult_iface); }

static HRESULT WINAPI spqr_QI(IStoreProductQueryResult *iface, REFIID iid, void **out)
{
    struct store_product_query_result *impl = spqr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreProductQueryResult))
    {
        *out = &impl->IStoreProductQueryResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spqr_AddRef(IStoreProductQueryResult *i) { return InterlockedIncrement(&spqr_from(i)->ref); }
static ULONG WINAPI spqr_Release(IStoreProductQueryResult *i)
{
    struct store_product_query_result *impl = spqr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->products) IMapView_HSTRING_StoreProduct_Release(impl->products);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI spqr_GetIids(IStoreProductQueryResult *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStoreProductQueryResult };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI spqr_GetRCN(IStoreProductQueryResult *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProductQueryResult, n);
}
static HRESULT WINAPI spqr_GetTL(IStoreProductQueryResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spqr_get_Products(IStoreProductQueryResult *i, IMapView_HSTRING_StoreProduct **v)
{
    struct store_product_query_result *impl = spqr_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->products;
    if (*v) IMapView_HSTRING_StoreProduct_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI spqr_get_ExtendedError(IStoreProductQueryResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = spqr_from(i)->extended_error;
    return S_OK;
}
static const IStoreProductQueryResultVtbl spqr_vtbl =
{
    spqr_QI, spqr_AddRef, spqr_Release, spqr_GetIids, spqr_GetRCN, spqr_GetTL,
    spqr_get_Products, spqr_get_ExtendedError,
};

static HRESULT store_product_query_result_create(HRESULT ext_err, IStoreProductQueryResult **out)
{
    struct store_product_query_result *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreProductQueryResult_iface.lpVtbl = &spqr_vtbl;
    impl->ref = 1;
    impl->extended_error = ext_err;
    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_StoreProduct,
            &IID_IIterable_IKeyValuePair_HSTRING_StoreProduct,
            &IID_IIterator_IKeyValuePair_HSTRING_StoreProduct,
            &IID_IKeyValuePair_HSTRING_StoreProduct,
            NULL, 0, (void **)&impl->products);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreProductQueryResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreProductQueryResult_iface;
    return S_OK;
}

struct store_product_paged_result
{
    IStoreProductPagedQueryResult IStoreProductPagedQueryResult_iface;
    IUnknown *ftm;
    LONG ref;
    IMapView_HSTRING_StoreProduct *products;
    HRESULT extended_error;
};

static inline struct store_product_paged_result *sppqr_from(IStoreProductPagedQueryResult *i) { return CONTAINING_RECORD(i, struct store_product_paged_result, IStoreProductPagedQueryResult_iface); }
static HRESULT store_product_paged_result_create(HRESULT ext_err, IStoreProductPagedQueryResult **out);

static HRESULT WINAPI sppqr_QI(IStoreProductPagedQueryResult *iface, REFIID iid, void **out)
{
    struct store_product_paged_result *impl = sppqr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreProductPagedQueryResult))
    {
        *out = &impl->IStoreProductPagedQueryResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sppqr_AddRef(IStoreProductPagedQueryResult *i) { return InterlockedIncrement(&sppqr_from(i)->ref); }
static ULONG WINAPI sppqr_Release(IStoreProductPagedQueryResult *i)
{
    struct store_product_paged_result *impl = sppqr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->products) IMapView_HSTRING_StoreProduct_Release(impl->products);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sppqr_GetIids(IStoreProductPagedQueryResult *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IStoreProductPagedQueryResult };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI sppqr_GetRCN(IStoreProductPagedQueryResult *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProductPagedQueryResult, n);
}
static HRESULT WINAPI sppqr_GetTL(IStoreProductPagedQueryResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sppqr_get_Products(IStoreProductPagedQueryResult *i, IMapView_HSTRING_StoreProduct **v)
{
    struct store_product_paged_result *impl = sppqr_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->products;
    if (*v) IMapView_HSTRING_StoreProduct_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sppqr_get_HasMoreResults(IStoreProductPagedQueryResult *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI sppqr_get_ExtendedError(IStoreProductPagedQueryResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = sppqr_from(i)->extended_error; return S_OK; }
static HRESULT WINAPI sppqr_GetNextAsync(IStoreProductPagedQueryResult *i, IAsyncOperation_StoreProductPagedQueryResult **op)
{
    IStoreProductPagedQueryResult *next = NULL;
    HRESULT hr = store_product_paged_result_create(S_OK, &next);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreProductPagedQueryResult, S_OK, (IUnknown *)next, (void **)op);
}
static const IStoreProductPagedQueryResultVtbl sppqr_vtbl =
{
    sppqr_QI, sppqr_AddRef, sppqr_Release, sppqr_GetIids, sppqr_GetRCN, sppqr_GetTL,
    sppqr_get_Products, sppqr_get_HasMoreResults, sppqr_get_ExtendedError, sppqr_GetNextAsync,
};

static HRESULT store_product_paged_result_create(HRESULT ext_err, IStoreProductPagedQueryResult **out)
{
    struct store_product_paged_result *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreProductPagedQueryResult_iface.lpVtbl = &sppqr_vtbl;
    impl->ref = 1;
    impl->extended_error = ext_err;
    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_StoreProduct,
            &IID_IIterable_IKeyValuePair_HSTRING_StoreProduct,
            &IID_IIterator_IKeyValuePair_HSTRING_StoreProduct,
            &IID_IKeyValuePair_HSTRING_StoreProduct,
            NULL, 0, (void **)&impl->products);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreProductPagedQueryResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreProductPagedQueryResult_iface;
    return S_OK;
}

/* =====================================================================
 * StoreAppLicense
 * ===================================================================== */
struct store_app_license
{
    IStoreAppLicense IStoreAppLicense_iface;
    IStoreAppLicense2 IStoreAppLicense2_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING sku_store_id;
    boolean is_active;
    IMapView_HSTRING_StoreLicense *addons;
};

static inline struct store_app_license *sal_from(IStoreAppLicense *i) { return CONTAINING_RECORD(i, struct store_app_license, IStoreAppLicense_iface); }

static HRESULT WINAPI sal_QI(IStoreAppLicense *iface, REFIID iid, void **out)
{
    struct store_app_license *impl = sal_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreAppLicense))
    {
        *out = &impl->IStoreAppLicense_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreAppLicense2))
    {
        *out = &impl->IStoreAppLicense2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sal_AddRef(IStoreAppLicense *i) { return InterlockedIncrement(&sal_from(i)->ref); }
static ULONG WINAPI sal_Release(IStoreAppLicense *i)
{
    struct store_app_license *impl = sal_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->addons) IMapView_HSTRING_StoreLicense_Release(impl->addons);
        WindowsDeleteString(impl->sku_store_id);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sal_GetIids(IStoreAppLicense *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IStoreAppLicense, IID_IStoreAppLicense2 };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sal_GetRCN(IStoreAppLicense *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreAppLicense, n);
}
static HRESULT WINAPI sal_GetTL(IStoreAppLicense *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sal_get_SkuStoreId(IStoreAppLicense *i, HSTRING *v) { return store_dup_hstring(sal_from(i)->sku_store_id, v); }
static HRESULT WINAPI sal_get_IsActive(IStoreAppLicense *i, boolean *v) { if (!v) return E_INVALIDARG; *v = sal_from(i)->is_active; return S_OK; }
static HRESULT WINAPI sal_get_IsTrial(IStoreAppLicense *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI sal_get_ExpirationDate(IStoreAppLicense *i, DateTime *v) { if (!v) return E_INVALIDARG; v->UniversalTime = 0x7fffffffffffffffLL; return S_OK; }
static HRESULT WINAPI sal_get_ExtendedJsonData(IStoreAppLicense *i, HSTRING *v) { return store_create_hstring_from_wstr(L"{}", v); }
static HRESULT WINAPI sal_get_AddOnLicenses(IStoreAppLicense *i, IMapView_HSTRING_StoreLicense **v)
{
    struct store_app_license *impl = sal_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->addons;
    if (*v) IMapView_HSTRING_StoreLicense_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sal_get_TrialTimeRemaining(IStoreAppLicense *i, TimeSpan *v) { if (!v) return E_INVALIDARG; v->Duration = 0; return S_OK; }
static HRESULT WINAPI sal_get_IsTrialOwnedByThisUser(IStoreAppLicense *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI sal_get_TrialUniqueId(IStoreAppLicense *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }

static const IStoreAppLicenseVtbl sal_vtbl =
{
    sal_QI, sal_AddRef, sal_Release, sal_GetIids, sal_GetRCN, sal_GetTL,
    sal_get_SkuStoreId, sal_get_IsActive, sal_get_IsTrial, sal_get_ExpirationDate,
    sal_get_ExtendedJsonData, sal_get_AddOnLicenses, sal_get_TrialTimeRemaining,
    sal_get_IsTrialOwnedByThisUser, sal_get_TrialUniqueId,
};

DEFINE_IINSPECTABLE(sal2, IStoreAppLicense2, struct store_app_license, IStoreAppLicense_iface)
static HRESULT WINAPI sal2_get_IsDiscLicense(IStoreAppLicense2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }

static const IStoreAppLicense2Vtbl sal2_vtbl =
{
    sal2_QueryInterface, sal2_AddRef, sal2_Release,
    sal2_GetIids, sal2_GetRuntimeClassName, sal2_GetTrustLevel,
    sal2_get_IsDiscLicense,
};

static HRESULT store_app_license_create(const WCHAR *sku_id, boolean is_active, IStoreAppLicense **out)
{
    struct store_app_license *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreAppLicense_iface.lpVtbl = &sal_vtbl;
    impl->IStoreAppLicense2_iface.lpVtbl = &sal2_vtbl;
    impl->ref = 1;
    impl->is_active = is_active;
    store_create_hstring_from_wstr(sku_id, &impl->sku_store_id);
    hr = store_map_view_obj_create(&IID_IMapView_HSTRING_StoreLicense,
            &IID_IIterable_IKeyValuePair_HSTRING_StoreLicense,
            &IID_IIterator_IKeyValuePair_HSTRING_StoreLicense,
            &IID_IKeyValuePair_HSTRING_StoreLicense,
            NULL, 0, (void **)&impl->addons);
    if (FAILED(hr))
    {
        WindowsDeleteString(impl->sku_store_id);
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreAppLicense_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreAppLicense_iface;
    return S_OK;
}

/* =====================================================================
 * StoreConsumableResult / StorePackageLicense / StoreAcquireLicenseResult /
 * StoreCanAcquireLicenseResult / StorePackageUpdateResult /
 * StoreUninstallStorePackageResult / StoreRateAndReviewResult / StoreSendRequestResult
 * ===================================================================== */
struct store_consumable_result
{
    IStoreConsumableResult IStoreConsumableResult_iface;
    IUnknown *ftm;
    LONG ref;
    StoreConsumableStatus status;
    GUID tracking_id;
    UINT32 balance;
    HRESULT extended_error;
};

static inline struct store_consumable_result *scr_from(IStoreConsumableResult *i) { return CONTAINING_RECORD(i, struct store_consumable_result, IStoreConsumableResult_iface); }
static HRESULT WINAPI scr_QI(IStoreConsumableResult *iface, REFIID iid, void **out)
{
    struct store_consumable_result *impl = scr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreConsumableResult))
    {
        *out = &impl->IStoreConsumableResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI scr_AddRef(IStoreConsumableResult *i) { return InterlockedIncrement(&scr_from(i)->ref); }
static ULONG WINAPI scr_Release(IStoreConsumableResult *i)
{
    struct store_consumable_result *impl = scr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI scr_GetIids(IStoreConsumableResult *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreConsumableResult }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI scr_GetRCN(IStoreConsumableResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreConsumableResult, n); }
static HRESULT WINAPI scr_GetTL(IStoreConsumableResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI scr_get_Status(IStoreConsumableResult *i, StoreConsumableStatus *v) { if (!v) return E_INVALIDARG; *v = scr_from(i)->status; return S_OK; }
static HRESULT WINAPI scr_get_TrackingId(IStoreConsumableResult *i, GUID *v) { if (!v) return E_INVALIDARG; *v = scr_from(i)->tracking_id; return S_OK; }
static HRESULT WINAPI scr_get_BalanceRemaining(IStoreConsumableResult *i, UINT32 *v) { if (!v) return E_INVALIDARG; *v = scr_from(i)->balance; return S_OK; }
static HRESULT WINAPI scr_get_ExtendedError(IStoreConsumableResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = scr_from(i)->extended_error; return S_OK; }
static const IStoreConsumableResultVtbl scr_vtbl =
{
    scr_QI, scr_AddRef, scr_Release, scr_GetIids, scr_GetRCN, scr_GetTL,
    scr_get_Status, scr_get_TrackingId, scr_get_BalanceRemaining, scr_get_ExtendedError,
};

static HRESULT store_consumable_result_create(StoreConsumableStatus status, GUID tracking_id,
        UINT32 balance, HRESULT ext_err, IStoreConsumableResult **out)
{
    struct store_consumable_result *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreConsumableResult_iface.lpVtbl = &scr_vtbl;
    impl->ref = 1;
    impl->status = status;
    impl->tracking_id = tracking_id;
    impl->balance = balance;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreConsumableResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreConsumableResult_iface;
    return S_OK;
}

struct store_package_license
{
    IStorePackageLicense IStorePackageLicense_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    IPackage *package;
    boolean valid;
};

static inline struct store_package_license *spl_from(IStorePackageLicense *i) { return CONTAINING_RECORD(i, struct store_package_license, IStorePackageLicense_iface); }
static HRESULT WINAPI spl_QI(IStorePackageLicense *iface, REFIID iid, void **out)
{
    struct store_package_license *impl = spl_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePackageLicense))
    {
        *out = &impl->IStorePackageLicense_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spl_AddRef(IStorePackageLicense *i) { return InterlockedIncrement(&spl_from(i)->ref); }
static ULONG WINAPI spl_Release(IStorePackageLicense *i)
{
    struct store_package_license *impl = spl_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->package) IPackage_Release(impl->package);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI spl_GetIids(IStorePackageLicense *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IStorePackageLicense, IID_IClosable };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI spl_GetRCN(IStorePackageLicense *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePackageLicense, n); }
static HRESULT WINAPI spl_GetTL(IStorePackageLicense *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spl_add_LicenseLost(IStorePackageLicense *i, ITypedEventHandler_StorePackageLicense_IInspectable *h, EventRegistrationToken *tok)
{
    if (!tok) return E_INVALIDARG;
    tok->value = 1;
    return S_OK;
}
static HRESULT WINAPI spl_remove_LicenseLost(IStorePackageLicense *i, EventRegistrationToken tok) { return S_OK; }
static HRESULT WINAPI spl_get_Package(IStorePackageLicense *i, IPackage **v)
{
    struct store_package_license *impl = spl_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->package;
    if (*v) IPackage_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI spl_get_IsValid(IStorePackageLicense *i, boolean *v) { if (!v) return E_INVALIDARG; *v = spl_from(i)->valid; return S_OK; }
static HRESULT WINAPI spl_ReleaseLicense(IStorePackageLicense *i) { spl_from(i)->valid = FALSE; return S_OK; }
static const IStorePackageLicenseVtbl spl_vtbl =
{
    spl_QI, spl_AddRef, spl_Release, spl_GetIids, spl_GetRCN, spl_GetTL,
    spl_add_LicenseLost, spl_remove_LicenseLost, spl_get_Package, spl_get_IsValid, spl_ReleaseLicense,
};

DEFINE_IINSPECTABLE(splc, IClosable, struct store_package_license, IStorePackageLicense_iface)
static HRESULT WINAPI splc_Close(IClosable *i) { impl_from_IClosable(i)->valid = FALSE; return S_OK; }
static const IClosableVtbl splc_vtbl =
{
    splc_QueryInterface, splc_AddRef, splc_Release,
    splc_GetIids, splc_GetRuntimeClassName, splc_GetTrustLevel,
    splc_Close,
};

struct store_acquire_result
{
    IStoreAcquireLicenseResult IStoreAcquireLicenseResult_iface;
    IUnknown *ftm;
    LONG ref;
    IStorePackageLicense *license;
    HRESULT extended_error;
};
static inline struct store_acquire_result *sar_from(IStoreAcquireLicenseResult *i) { return CONTAINING_RECORD(i, struct store_acquire_result, IStoreAcquireLicenseResult_iface); }
static HRESULT WINAPI sar_QI(IStoreAcquireLicenseResult *iface, REFIID iid, void **out)
{
    struct store_acquire_result *impl = sar_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreAcquireLicenseResult))
    {
        *out = &impl->IStoreAcquireLicenseResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sar_AddRef(IStoreAcquireLicenseResult *i) { return InterlockedIncrement(&sar_from(i)->ref); }
static ULONG WINAPI sar_Release(IStoreAcquireLicenseResult *i)
{
    struct store_acquire_result *impl = sar_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); if (impl->license) IStorePackageLicense_Release(impl->license); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI sar_GetIids(IStoreAcquireLicenseResult *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreAcquireLicenseResult }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI sar_GetRCN(IStoreAcquireLicenseResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreAcquireLicenseResult, n); }
static HRESULT WINAPI sar_GetTL(IStoreAcquireLicenseResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sar_get_StorePackageLicense(IStoreAcquireLicenseResult *i, IStorePackageLicense **v)
{
    struct store_acquire_result *impl = sar_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->license;
    if (*v) IStorePackageLicense_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sar_get_ExtendedError(IStoreAcquireLicenseResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = sar_from(i)->extended_error; return S_OK; }
static const IStoreAcquireLicenseResultVtbl sar_vtbl =
{
    sar_QI, sar_AddRef, sar_Release, sar_GetIids, sar_GetRCN, sar_GetTL,
    sar_get_StorePackageLicense, sar_get_ExtendedError,
};

struct store_can_acquire_result
{
    IStoreCanAcquireLicenseResult IStoreCanAcquireLicenseResult_iface;
    IUnknown *ftm;
    LONG ref;
    HRESULT extended_error;
    StoreCanLicenseStatus status;
};
static inline struct store_can_acquire_result *scar_from(IStoreCanAcquireLicenseResult *i) { return CONTAINING_RECORD(i, struct store_can_acquire_result, IStoreCanAcquireLicenseResult_iface); }
static HRESULT WINAPI scar_QI(IStoreCanAcquireLicenseResult *iface, REFIID iid, void **out)
{
    struct store_can_acquire_result *impl = scar_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreCanAcquireLicenseResult))
    {
        *out = &impl->IStoreCanAcquireLicenseResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI scar_AddRef(IStoreCanAcquireLicenseResult *i) { return InterlockedIncrement(&scar_from(i)->ref); }
static ULONG WINAPI scar_Release(IStoreCanAcquireLicenseResult *i)
{
    struct store_can_acquire_result *impl = scar_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI scar_GetIids(IStoreCanAcquireLicenseResult *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreCanAcquireLicenseResult }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI scar_GetRCN(IStoreCanAcquireLicenseResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreCanAcquireLicenseResult, n); }
static HRESULT WINAPI scar_GetTL(IStoreCanAcquireLicenseResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI scar_get_ExtendedError(IStoreCanAcquireLicenseResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = scar_from(i)->extended_error; return S_OK; }
static HRESULT WINAPI scar_get_LicensableSku(IStoreCanAcquireLicenseResult *i, HSTRING *v) { return store_create_hstring_from_wstr(L"", v); }
static HRESULT WINAPI scar_get_Status(IStoreCanAcquireLicenseResult *i, StoreCanLicenseStatus *v) { if (!v) return E_INVALIDARG; *v = scar_from(i)->status; return S_OK; }
static const IStoreCanAcquireLicenseResultVtbl scar_vtbl =
{
    scar_QI, scar_AddRef, scar_Release, scar_GetIids, scar_GetRCN, scar_GetTL,
    scar_get_ExtendedError, scar_get_LicensableSku, scar_get_Status,
};

struct store_update_result
{
    IStorePackageUpdateResult IStorePackageUpdateResult_iface;
    IStorePackageUpdateResult2 IStorePackageUpdateResult2_iface;
    IUnknown *ftm;
    LONG ref;
    StorePackageUpdateState state;
};
static inline struct store_update_result *sur_from(IStorePackageUpdateResult *i) { return CONTAINING_RECORD(i, struct store_update_result, IStorePackageUpdateResult_iface); }
static HRESULT WINAPI sur_QI(IStorePackageUpdateResult *iface, REFIID iid, void **out)
{
    struct store_update_result *impl = sur_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePackageUpdateResult))
    {
        *out = &impl->IStorePackageUpdateResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorePackageUpdateResult2))
    {
        *out = &impl->IStorePackageUpdateResult2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sur_AddRef(IStorePackageUpdateResult *i) { return InterlockedIncrement(&sur_from(i)->ref); }
static ULONG WINAPI sur_Release(IStorePackageUpdateResult *i)
{
    struct store_update_result *impl = sur_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI sur_GetIids(IStorePackageUpdateResult *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IStorePackageUpdateResult, IID_IStorePackageUpdateResult2 };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sur_GetRCN(IStorePackageUpdateResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePackageUpdateResult, n); }
static HRESULT WINAPI sur_GetTL(IStorePackageUpdateResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sur_get_OverallState(IStorePackageUpdateResult *i, StorePackageUpdateState *v) { if (!v) return E_INVALIDARG; *v = sur_from(i)->state; return S_OK; }
static HRESULT WINAPI sur_get_StorePackageUpdateStatuses(IStorePackageUpdateResult *i, IVectorView_StorePackageUpdateStatus **v)
{
    return store_vector_view_update_status_create(NULL, 0, v);
}
static const IStorePackageUpdateResultVtbl sur_vtbl =
{
    sur_QI, sur_AddRef, sur_Release, sur_GetIids, sur_GetRCN, sur_GetTL,
    sur_get_OverallState, sur_get_StorePackageUpdateStatuses,
};

DEFINE_IINSPECTABLE(sur2, IStorePackageUpdateResult2, struct store_update_result, IStorePackageUpdateResult_iface)
static HRESULT WINAPI sur2_get_StoreQueueItems(IStorePackageUpdateResult2 *i, IVectorView_StoreQueueItem **v)
{
    return store_vector_view_obj_create(&IID_IVectorView_StoreQueueItem, &IID_IIterable_StoreQueueItem,
            &IID_IIterator_StoreQueueItem, NULL, 0, (void **)v);
}
static const IStorePackageUpdateResult2Vtbl sur2_vtbl =
{
    sur2_QueryInterface, sur2_AddRef, sur2_Release,
    sur2_GetIids, sur2_GetRuntimeClassName, sur2_GetTrustLevel,
    sur2_get_StoreQueueItems,
};

static HRESULT store_update_result_create(StorePackageUpdateState state, IStorePackageUpdateResult **out)
{
    struct store_update_result *impl;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStorePackageUpdateResult_iface.lpVtbl = &sur_vtbl;
    impl->IStorePackageUpdateResult2_iface.lpVtbl = &sur2_vtbl;
    impl->ref = 1;
    impl->state = state;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorePackageUpdateResult_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStorePackageUpdateResult_iface;
    return S_OK;
}

struct store_uninstall_result
{
    IStoreUninstallStorePackageResult IStoreUninstallStorePackageResult_iface;
    IUnknown *ftm;
    LONG ref;
    HRESULT extended_error;
    StoreUninstallStorePackageStatus status;
};
static inline struct store_uninstall_result *sun_from(IStoreUninstallStorePackageResult *i) { return CONTAINING_RECORD(i, struct store_uninstall_result, IStoreUninstallStorePackageResult_iface); }
static HRESULT WINAPI sun_QI(IStoreUninstallStorePackageResult *iface, REFIID iid, void **out)
{
    struct store_uninstall_result *impl = sun_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreUninstallStorePackageResult))
    {
        *out = &impl->IStoreUninstallStorePackageResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sun_AddRef(IStoreUninstallStorePackageResult *i) { return InterlockedIncrement(&sun_from(i)->ref); }
static ULONG WINAPI sun_Release(IStoreUninstallStorePackageResult *i)
{
    struct store_uninstall_result *impl = sun_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI sun_GetIids(IStoreUninstallStorePackageResult *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreUninstallStorePackageResult }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI sun_GetRCN(IStoreUninstallStorePackageResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreUninstallStorePackageResult, n); }
static HRESULT WINAPI sun_GetTL(IStoreUninstallStorePackageResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sun_get_ExtendedError(IStoreUninstallStorePackageResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = sun_from(i)->extended_error; return S_OK; }
static HRESULT WINAPI sun_get_Status(IStoreUninstallStorePackageResult *i, StoreUninstallStorePackageStatus *v) { if (!v) return E_INVALIDARG; *v = sun_from(i)->status; return S_OK; }
static const IStoreUninstallStorePackageResultVtbl sun_vtbl =
{
    sun_QI, sun_AddRef, sun_Release, sun_GetIids, sun_GetRCN, sun_GetTL,
    sun_get_ExtendedError, sun_get_Status,
};

struct store_rate_result
{
    IStoreRateAndReviewResult IStoreRateAndReviewResult_iface;
    IUnknown *ftm;
    LONG ref;
};
static inline struct store_rate_result *srr_from(IStoreRateAndReviewResult *i) { return CONTAINING_RECORD(i, struct store_rate_result, IStoreRateAndReviewResult_iface); }
static HRESULT WINAPI srr_QI(IStoreRateAndReviewResult *iface, REFIID iid, void **out)
{
    struct store_rate_result *impl = srr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreRateAndReviewResult))
    {
        *out = &impl->IStoreRateAndReviewResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI srr_AddRef(IStoreRateAndReviewResult *i) { return InterlockedIncrement(&srr_from(i)->ref); }
static ULONG WINAPI srr_Release(IStoreRateAndReviewResult *i)
{
    struct store_rate_result *impl = srr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI srr_GetIids(IStoreRateAndReviewResult *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreRateAndReviewResult }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI srr_GetRCN(IStoreRateAndReviewResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreRateAndReviewResult, n); }
static HRESULT WINAPI srr_GetTL(IStoreRateAndReviewResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI srr_get_ExtendedError(IStoreRateAndReviewResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = S_OK; return S_OK; }
static HRESULT WINAPI srr_get_ExtendedJsonData(IStoreRateAndReviewResult *i, HSTRING *v) { return store_create_hstring_from_wstr(L"{}", v); }
static HRESULT WINAPI srr_get_WasUpdated(IStoreRateAndReviewResult *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI srr_get_Status(IStoreRateAndReviewResult *i, StoreRateAndReviewStatus *v) { if (!v) return E_INVALIDARG; *v = StoreRateAndReviewStatus_CanceledByUser; return S_OK; }
static const IStoreRateAndReviewResultVtbl srr_vtbl =
{
    srr_QI, srr_AddRef, srr_Release, srr_GetIids, srr_GetRCN, srr_GetTL,
    srr_get_ExtendedError, srr_get_ExtendedJsonData, srr_get_WasUpdated, srr_get_Status,
};

/* =====================================================================
 * StoreContext (IStoreContext .. IStoreContext5)
 * ===================================================================== */
struct store_context
{
    IStoreContext IStoreContext_iface;
    IStoreContext2 IStoreContext2_iface;
    IStoreContext3 IStoreContext3_iface;
    IStoreContext4 IStoreContext4_iface;
    IStoreContext5 IStoreContext5_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *user;
    LONG next_event_token;
};

static inline struct store_context *sc_from(IStoreContext *i) { return CONTAINING_RECORD(i, struct store_context, IStoreContext_iface); }

static HRESULT WINAPI sc_QI(IStoreContext *iface, REFIID iid, void **out)
{
    struct store_context *impl = sc_from(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreContext))
    {
        *out = &impl->IStoreContext_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreContext2)) { *out = &impl->IStoreContext2_iface; InterlockedIncrement(&impl->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IStoreContext3)) { *out = &impl->IStoreContext3_iface; InterlockedIncrement(&impl->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IStoreContext4)) { *out = &impl->IStoreContext4_iface; InterlockedIncrement(&impl->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IStoreContext5)) { *out = &impl->IStoreContext5_iface; InterlockedIncrement(&impl->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sc_AddRef(IStoreContext *i) { return InterlockedIncrement(&sc_from(i)->ref); }
static ULONG WINAPI sc_Release(IStoreContext *i)
{
    struct store_context *impl = sc_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->user) IUser_Release(impl->user);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sc_GetIids(IStoreContext *i, ULONG *c, IID **id)
{
    const IID list[5] = { IID_IStoreContext, IID_IStoreContext2, IID_IStoreContext3, IID_IStoreContext4, IID_IStoreContext5 };
    return store_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI sc_GetRCN(IStoreContext *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreContext, n);
}
static HRESULT WINAPI sc_GetTL(IStoreContext *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sc_get_User(IStoreContext *iface, IUser **value)
{
    struct store_context *impl = sc_from(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->user;
    if (*value) IUser_AddRef(*value);
    return S_OK;
}
static HRESULT WINAPI sc_add_OfflineLicensesChanged(IStoreContext *iface,
        ITypedEventHandler_StoreContext_IInspectable *handler, EventRegistrationToken *token)
{
    struct store_context *impl = sc_from(iface);
    if (!token) return E_INVALIDARG;
    token->value = InterlockedIncrement(&impl->next_event_token);
    return S_OK;
}
static HRESULT WINAPI sc_remove_OfflineLicensesChanged(IStoreContext *iface, EventRegistrationToken token)
{
    return S_OK;
}
static HRESULT WINAPI sc_GetCustomerPurchaseIdAsync(IStoreContext *iface, HSTRING service_ticket,
        HSTRING publisher_user_id, IAsyncOperation_HSTRING **op)
{
    TRACE("(%p, %s, %s)\n", iface, debugstr_hstring(service_ticket), debugstr_hstring(publisher_user_id));
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI sc_GetCustomerCollectionsIdAsync(IStoreContext *iface, HSTRING service_ticket,
        HSTRING publisher_user_id, IAsyncOperation_HSTRING **op)
{
    TRACE("(%p, %s, %s)\n", iface, debugstr_hstring(service_ticket), debugstr_hstring(publisher_user_id));
    return store_async_hstring_create(S_OK, NULL, op);
}
static HRESULT WINAPI sc_GetAppLicenseAsync(IStoreContext *iface, IAsyncOperation_StoreAppLicense **op)
{
    WCHAR pfn[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 len = ARRAY_SIZE(pfn);
    BOOL is_licensed = FALSE;
    IStoreAppLicense *lic = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, op);
    if (!op) return E_INVALIDARG;

    if (SUCCEEDED(store_get_current_pfn(pfn, &len)))
        ClipGetIsAppLicensed(pfn, NULL, NULL, NULL, NULL, &is_licensed, NULL);
    else
        pfn[0] = 0;

    hr = store_app_license_create(pfn, is_licensed ? TRUE : FALSE, &lic);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreAppLicense, S_OK, (IUnknown *)lic, (void **)op);
}
static HRESULT WINAPI sc_GetStoreProductForCurrentAppAsync(IStoreContext *iface,
        IAsyncOperation_StoreProductResult **op)
{
    WCHAR pfn[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 len = ARRAY_SIZE(pfn);
    IStoreProduct *prod = NULL;
    IStoreProductResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, op);
    if (!op) return E_INVALIDARG;

    if (FAILED(store_get_current_pfn(pfn, &len)))
        pfn[0] = 0;

    hr = store_product_create(pfn, pfn, L"Application", &prod);
    if (FAILED(hr)) return hr;
    hr = store_product_result_create(prod, S_OK, &res);
    IStoreProduct_Release(prod);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreProductResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_GetStoreProductsAsync(IStoreContext *iface, IIterable_HSTRING *kinds,
        IIterable_HSTRING *store_ids, IAsyncOperation_StoreProductQueryResult **op)
{
    IStoreProductQueryResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %p, %p)\n", iface, kinds, store_ids, op);
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_product_query_result_create(S_OK, &res))) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreProductQueryResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_GetAssociatedStoreProductsAsync(IStoreContext *iface, IIterable_HSTRING *kinds,
        IAsyncOperation_StoreProductQueryResult **op)
{
    return sc_GetStoreProductsAsync(iface, kinds, NULL, op);
}
static HRESULT WINAPI sc_GetAssociatedStoreProductsWithPagingAsync(IStoreContext *iface,
        IIterable_HSTRING *kinds, UINT32 max_items, IAsyncOperation_StoreProductPagedQueryResult **op)
{
    IStoreProductPagedQueryResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %u, %p)\n", iface, kinds, max_items, op);
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_product_paged_result_create(S_OK, &res))) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreProductPagedQueryResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_GetUserCollectionAsync(IStoreContext *iface, IIterable_HSTRING *kinds,
        IAsyncOperation_StoreProductQueryResult **op)
{
    return sc_GetStoreProductsAsync(iface, kinds, NULL, op);
}
static HRESULT WINAPI sc_GetUserCollectionWithPagingAsync(IStoreContext *iface,
        IIterable_HSTRING *kinds, UINT32 max_items, IAsyncOperation_StoreProductPagedQueryResult **op)
{
    return sc_GetAssociatedStoreProductsWithPagingAsync(iface, kinds, max_items, op);
}
static HRESULT WINAPI sc_ReportConsumableFulfillmentAsync(IStoreContext *iface,
        HSTRING store_id, UINT32 qty, GUID tracking_id, IAsyncOperation_StoreConsumableResult **op)
{
    IStoreConsumableResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %u, %s)\n", iface, debugstr_hstring(store_id), qty, debugstr_guid(&tracking_id));
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_consumable_result_create(StoreConsumableStatus_Succeeded, tracking_id, 0, S_OK, &res)))
        return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreConsumableResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_GetConsumableBalanceRemainingAsync(IStoreContext *iface,
        HSTRING store_id, IAsyncOperation_StoreConsumableResult **op)
{
    GUID zero = {0};
    IStoreConsumableResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %s)\n", iface, debugstr_hstring(store_id));
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_consumable_result_create(StoreConsumableStatus_Succeeded, zero, 0, S_OK, &res)))
        return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StoreConsumableResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_AcquireStoreLicenseForOptionalPackageAsync(IStoreContext *iface,
        IPackage *optional_package, IAsyncOperation_StoreAcquireLicenseResult **op)
{
    struct store_package_license *lic;
    struct store_acquire_result *res;
    WCHAR pfn[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 len = ARRAY_SIZE(pfn);

    TRACE("(%p, %p, %p)\n", iface, optional_package, op);
    if (!op) return E_INVALIDARG;

    if (SUCCEEDED(store_get_current_pfn(pfn, &len)))
        EnsureStoreLicenseForOptionalPackageUsage(pfn, L"", NULL);

    if (!(lic = calloc(1, sizeof(*lic)))) return E_OUTOFMEMORY;
    lic->IStorePackageLicense_iface.lpVtbl = &spl_vtbl;
    lic->IClosable_iface.lpVtbl = &splc_vtbl;
    lic->ref = 1;
    lic->package = optional_package;
    if (optional_package) IPackage_AddRef(optional_package);
    lic->valid = TRUE;
    CoCreateFreeThreadedMarshaler((IUnknown *)&lic->IStorePackageLicense_iface, &lic->ftm);
    InterlockedIncrement(&store_module_ref);

    if (!(res = calloc(1, sizeof(*res))))
    {
        IStorePackageLicense_Release(&lic->IStorePackageLicense_iface);
        return E_OUTOFMEMORY;
    }
    res->IStoreAcquireLicenseResult_iface.lpVtbl = &sar_vtbl;
    res->ref = 1;
    res->license = &lic->IStorePackageLicense_iface;
    res->extended_error = S_OK;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStoreAcquireLicenseResult_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);

    return store_async_obj_create(&IID_IAsyncOperation_StoreAcquireLicenseResult, S_OK,
            (IUnknown *)&res->IStoreAcquireLicenseResult_iface, (void **)op);
}
static HRESULT WINAPI sc_RequestPurchaseAsync(IStoreContext *iface, HSTRING store_id,
        IAsyncOperation_StorePurchaseResult **op)
{
    IStorePurchaseResult *res = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_hstring(store_id), op);
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_purchase_result_create(StorePurchaseStatus_NotPurchased, S_OK, &res)))
        return hr;
    return store_async_obj_create(&IID_IAsyncOperation_StorePurchaseResult, S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_RequestPurchaseWithPurchasePropertiesAsync(IStoreContext *iface,
        HSTRING store_id, IStorePurchaseProperties *props, IAsyncOperation_StorePurchaseResult **op)
{
    return sc_RequestPurchaseAsync(iface, store_id, op);
}
static HRESULT WINAPI sc_GetAppAndOptionalStorePackageUpdatesAsync(IStoreContext *iface,
        IAsyncOperation_IVectorView_StorePackageUpdate **op)
{
    IVectorView_StorePackageUpdate *view = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, op);
    if (!op) return E_INVALIDARG;
    hr = store_vector_view_obj_create(&IID_IVectorView_StorePackageUpdate,
            &IID_IIterable_StorePackageUpdate, &IID_IIterator_StorePackageUpdate,
            NULL, 0, (void **)&view);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_IVectorView_StorePackageUpdate,
            S_OK, (IUnknown *)view, (void **)op);
}
static HRESULT sc_create_update_progress_op(
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    IStorePackageUpdateResult *res = NULL;
    HRESULT hr;
    if (!op) return E_INVALIDARG;
    if (FAILED(hr = store_update_result_create(StorePackageUpdateState_Completed, &res)))
        return hr;
    return store_async_progress_obj_create(
            &IID_IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus,
            S_OK, (IUnknown *)res, (void **)op);
}
static HRESULT WINAPI sc_RequestDownloadStorePackageUpdatesAsync(IStoreContext *iface,
        IIterable_StorePackageUpdate *updates,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    TRACE("(%p, %p, %p)\n", iface, updates, op);
    return sc_create_update_progress_op(op);
}
static HRESULT WINAPI sc_RequestDownloadAndInstallStorePackageUpdatesAsync(IStoreContext *iface,
        IIterable_StorePackageUpdate *updates,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    TRACE("(%p, %p, %p)\n", iface, updates, op);
    return sc_create_update_progress_op(op);
}
static HRESULT WINAPI sc_RequestDownloadAndInstallStorePackagesAsync(IStoreContext *iface,
        IIterable_HSTRING *store_ids,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    TRACE("(%p, %p, %p)\n", iface, store_ids, op);
    return sc_create_update_progress_op(op);
}

static const IStoreContextVtbl sc_vtbl =
{
    sc_QI, sc_AddRef, sc_Release, sc_GetIids, sc_GetRCN, sc_GetTL,
    sc_get_User, sc_add_OfflineLicensesChanged, sc_remove_OfflineLicensesChanged,
    sc_GetCustomerPurchaseIdAsync, sc_GetCustomerCollectionsIdAsync, sc_GetAppLicenseAsync,
    sc_GetStoreProductForCurrentAppAsync, sc_GetStoreProductsAsync,
    sc_GetAssociatedStoreProductsAsync, sc_GetAssociatedStoreProductsWithPagingAsync,
    sc_GetUserCollectionAsync, sc_GetUserCollectionWithPagingAsync,
    sc_ReportConsumableFulfillmentAsync, sc_GetConsumableBalanceRemainingAsync,
    sc_AcquireStoreLicenseForOptionalPackageAsync, sc_RequestPurchaseAsync,
    sc_RequestPurchaseWithPurchasePropertiesAsync, sc_GetAppAndOptionalStorePackageUpdatesAsync,
    sc_RequestDownloadStorePackageUpdatesAsync, sc_RequestDownloadAndInstallStorePackageUpdatesAsync,
    sc_RequestDownloadAndInstallStorePackagesAsync,
};

/* --- IStoreContext2 --- */
DEFINE_IINSPECTABLE(sc2, IStoreContext2, struct store_context, IStoreContext_iface)

static HRESULT WINAPI sc2_FindStoreProductForPackageAsync(IStoreContext2 *iface,
        IIterable_HSTRING *kinds, IPackage *package, IAsyncOperation_StoreProductResult **op)
{
    struct store_context *impl = impl_from_IStoreContext2(iface);
    TRACE("(%p, %p, %p, %p)\n", iface, kinds, package, op);
    return sc_GetStoreProductForCurrentAppAsync(&impl->IStoreContext_iface, op);
}

static const IStoreContext2Vtbl sc2_vtbl =
{
    sc2_QueryInterface, sc2_AddRef, sc2_Release,
    sc2_GetIids, sc2_GetRuntimeClassName, sc2_GetTrustLevel,
    sc2_FindStoreProductForPackageAsync,
};

/* --- IStoreContext3 --- */
DEFINE_IINSPECTABLE(sc3, IStoreContext3, struct store_context, IStoreContext_iface)

static HRESULT WINAPI sc3_get_CanSilentlyDownloadStorePackageUpdates(IStoreContext3 *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI sc3_TrySilentDownloadStorePackageUpdatesAsync(IStoreContext3 *iface,
        IIterable_StorePackageUpdate *updates,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    return sc_create_update_progress_op(op);
}
static HRESULT WINAPI sc3_TrySilentDownloadAndInstallStorePackageUpdatesAsync(IStoreContext3 *iface,
        IIterable_StorePackageUpdate *updates,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    return sc_create_update_progress_op(op);
}
static HRESULT sc3_create_can_acquire_op(IAsyncOperation_StoreCanAcquireLicenseResult **op)
{
    struct store_can_acquire_result *res;
    if (!op) return E_INVALIDARG;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IStoreCanAcquireLicenseResult_iface.lpVtbl = &scar_vtbl;
    res->ref = 1;
    res->extended_error = S_OK;
    res->status = StoreCanLicenseStatus_NotLicensableToUser;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStoreCanAcquireLicenseResult_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);
    return store_async_obj_create(&IID_IAsyncOperation_StoreCanAcquireLicenseResult, S_OK,
            (IUnknown *)&res->IStoreCanAcquireLicenseResult_iface, (void **)op);
}
static HRESULT WINAPI sc3_CanAcquireStoreLicenseForOptionalPackageAsync(IStoreContext3 *iface,
        IPackage *optional_package, IAsyncOperation_StoreCanAcquireLicenseResult **op)
{
    return sc3_create_can_acquire_op(op);
}
static HRESULT WINAPI sc3_CanAcquireStoreLicenseAsync(IStoreContext3 *iface,
        HSTRING store_id, IAsyncOperation_StoreCanAcquireLicenseResult **op)
{
    return sc3_create_can_acquire_op(op);
}
static HRESULT WINAPI sc3_GetStoreProductsWithOptionsAsync(IStoreContext3 *iface,
        IIterable_HSTRING *kinds, IIterable_HSTRING *store_ids, IStoreProductOptions *options,
        IAsyncOperation_StoreProductQueryResult **op)
{
    struct store_context *impl = impl_from_IStoreContext3(iface);
    return sc_GetStoreProductsAsync(&impl->IStoreContext_iface, kinds, store_ids, op);
}
static HRESULT sc3_create_empty_queue_op(IAsyncOperation_IVectorView_StoreQueueItem **op)
{
    IVectorView_StoreQueueItem *view = NULL;
    HRESULT hr;
    if (!op) return E_INVALIDARG;
    hr = store_vector_view_obj_create(&IID_IVectorView_StoreQueueItem, &IID_IIterable_StoreQueueItem,
            &IID_IIterator_StoreQueueItem, NULL, 0, (void **)&view);
    if (FAILED(hr)) return hr;
    return store_async_obj_create(&IID_IAsyncOperation_IVectorView_StoreQueueItem, S_OK,
            (IUnknown *)view, (void **)op);
}
static HRESULT WINAPI sc3_GetAssociatedStoreQueueItemsAsync(IStoreContext3 *iface,
        IAsyncOperation_IVectorView_StoreQueueItem **op)
{
    return sc3_create_empty_queue_op(op);
}
static HRESULT WINAPI sc3_GetStoreQueueItemsAsync(IStoreContext3 *iface,
        IIterable_HSTRING *store_ids, IAsyncOperation_IVectorView_StoreQueueItem **op)
{
    return sc3_create_empty_queue_op(op);
}
static HRESULT WINAPI sc3_RequestDownloadAndInstallStorePackagesWithInstallOptionsAsync(IStoreContext3 *iface,
        IIterable_HSTRING *store_ids, IStorePackageInstallOptions *options,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    return sc_create_update_progress_op(op);
}
static HRESULT WINAPI sc3_DownloadAndInstallStorePackagesAsync(IStoreContext3 *iface,
        IIterable_HSTRING *store_ids,
        IAsyncOperationWithProgress_StorePackageUpdateResult_StorePackageUpdateStatus **op)
{
    return sc_create_update_progress_op(op);
}
static HRESULT sc3_create_uninstall_op(IAsyncOperation_StoreUninstallStorePackageResult **op)
{
    struct store_uninstall_result *res;
    if (!op) return E_INVALIDARG;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IStoreUninstallStorePackageResult_iface.lpVtbl = &sun_vtbl;
    res->ref = 1;
    res->extended_error = S_OK;
    res->status = StoreUninstallStorePackageStatus_UninstallNotApplicable;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStoreUninstallStorePackageResult_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);
    return store_async_obj_create(&IID_IAsyncOperation_StoreUninstallStorePackageResult, S_OK,
            (IUnknown *)&res->IStoreUninstallStorePackageResult_iface, (void **)op);
}
static HRESULT WINAPI sc3_RequestUninstallStorePackageAsync(IStoreContext3 *iface, IPackage *pkg,
        IAsyncOperation_StoreUninstallStorePackageResult **op)
{
    return sc3_create_uninstall_op(op);
}
static HRESULT WINAPI sc3_RequestUninstallStorePackageByStoreIdAsync(IStoreContext3 *iface, HSTRING id,
        IAsyncOperation_StoreUninstallStorePackageResult **op)
{
    return sc3_create_uninstall_op(op);
}
static HRESULT WINAPI sc3_UninstallStorePackageAsync(IStoreContext3 *iface, IPackage *pkg,
        IAsyncOperation_StoreUninstallStorePackageResult **op)
{
    return sc3_create_uninstall_op(op);
}
static HRESULT WINAPI sc3_UninstallStorePackageByStoreIdAsync(IStoreContext3 *iface, HSTRING id,
        IAsyncOperation_StoreUninstallStorePackageResult **op)
{
    return sc3_create_uninstall_op(op);
}

static const IStoreContext3Vtbl sc3_vtbl =
{
    sc3_QueryInterface, sc3_AddRef, sc3_Release,
    sc3_GetIids, sc3_GetRuntimeClassName, sc3_GetTrustLevel,
    sc3_get_CanSilentlyDownloadStorePackageUpdates,
    sc3_TrySilentDownloadStorePackageUpdatesAsync,
    sc3_TrySilentDownloadAndInstallStorePackageUpdatesAsync,
    sc3_CanAcquireStoreLicenseForOptionalPackageAsync,
    sc3_CanAcquireStoreLicenseAsync,
    sc3_GetStoreProductsWithOptionsAsync,
    sc3_GetAssociatedStoreQueueItemsAsync,
    sc3_GetStoreQueueItemsAsync,
    sc3_RequestDownloadAndInstallStorePackagesWithInstallOptionsAsync,
    sc3_DownloadAndInstallStorePackagesAsync,
    sc3_RequestUninstallStorePackageAsync,
    sc3_RequestUninstallStorePackageByStoreIdAsync,
    sc3_UninstallStorePackageAsync,
    sc3_UninstallStorePackageByStoreIdAsync,
};

/* --- IStoreContext4 --- */
DEFINE_IINSPECTABLE(sc4, IStoreContext4, struct store_context, IStoreContext_iface)

static HRESULT WINAPI sc4_RequestRateAndReviewAppAsync(IStoreContext4 *iface,
        IAsyncOperation_StoreRateAndReviewResult **op)
{
    struct store_rate_result *res;
    if (!op) return E_INVALIDARG;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IStoreRateAndReviewResult_iface.lpVtbl = &srr_vtbl;
    res->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStoreRateAndReviewResult_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);
    return store_async_obj_create(&IID_IAsyncOperation_StoreRateAndReviewResult, S_OK,
            (IUnknown *)&res->IStoreRateAndReviewResult_iface, (void **)op);
}
static HRESULT WINAPI sc4_SetInstallOrderForAssociatedStoreQueueItemsAsync(IStoreContext4 *iface,
        IIterable_StoreQueueItem *items, IAsyncOperation_IVectorView_StoreQueueItem **op)
{
    return sc3_create_empty_queue_op(op);
}

static const IStoreContext4Vtbl sc4_vtbl =
{
    sc4_QueryInterface, sc4_AddRef, sc4_Release,
    sc4_GetIids, sc4_GetRuntimeClassName, sc4_GetTrustLevel,
    sc4_RequestRateAndReviewAppAsync,
    sc4_SetInstallOrderForAssociatedStoreQueueItemsAsync,
};

/* --- IStoreContext5 --- */
DEFINE_IINSPECTABLE(sc5, IStoreContext5, struct store_context, IStoreContext_iface)

static HRESULT WINAPI sc5_GetUserPurchaseHistoryAsync(IStoreContext5 *iface,
        IIterable_HSTRING *kinds, IAsyncOperation_StoreProductQueryResult **op)
{
    struct store_context *impl = impl_from_IStoreContext5(iface);
    return sc_GetStoreProductsAsync(&impl->IStoreContext_iface, kinds, NULL, op);
}
static HRESULT WINAPI sc5_GetAssociatedStoreProductsByInAppOfferTokenAsync(IStoreContext5 *iface,
        IIterable_HSTRING *tokens, IAsyncOperation_StoreProductQueryResult **op)
{
    struct store_context *impl = impl_from_IStoreContext5(iface);
    return sc_GetStoreProductsAsync(&impl->IStoreContext_iface, NULL, tokens, op);
}
static HRESULT WINAPI sc5_RequestPurchaseByInAppOfferTokenAsync(IStoreContext5 *iface,
        HSTRING token, IAsyncOperation_StorePurchaseResult **op)
{
    struct store_context *impl = impl_from_IStoreContext5(iface);
    return sc_RequestPurchaseAsync(&impl->IStoreContext_iface, token, op);
}

static const IStoreContext5Vtbl sc5_vtbl =
{
    sc5_QueryInterface, sc5_AddRef, sc5_Release,
    sc5_GetIids, sc5_GetRuntimeClassName, sc5_GetTrustLevel,
    sc5_GetUserPurchaseHistoryAsync,
    sc5_GetAssociatedStoreProductsByInAppOfferTokenAsync,
    sc5_RequestPurchaseByInAppOfferTokenAsync,
};

static HRESULT store_context_create(IUser *user, IStoreContext **out)
{
    struct store_context *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreContext_iface.lpVtbl = &sc_vtbl;
    impl->IStoreContext2_iface.lpVtbl = &sc2_vtbl;
    impl->IStoreContext3_iface.lpVtbl = &sc3_vtbl;
    impl->IStoreContext4_iface.lpVtbl = &sc4_vtbl;
    impl->IStoreContext5_iface.lpVtbl = &sc5_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef(user);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreContext_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStoreContext_iface;
    return S_OK;
}

/* --- StoreContext activation factory --- */
struct store_context_factory
{
    IActivationFactory IActivationFactory_iface;
    IStoreContextStatics IStoreContextStatics_iface;
    LONG ref;
};

static inline struct store_context_factory *scf_from(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct store_context_factory, IActivationFactory_iface);
}

static HRESULT WINAPI scf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct store_context_factory *impl = scf_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreContextStatics))
    {
        *out = &impl->IStoreContextStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI scf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&scf_from(i)->ref); }
static ULONG WINAPI scf_Release(IActivationFactory *i) { return InterlockedDecrement(&scf_from(i)->ref); }
static HRESULT WINAPI scf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IStoreContextStatics };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI scf_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreContext, n);
}
static HRESULT WINAPI scf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI scf_ActivateInstance(IActivationFactory *i, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl scf_vtbl =
{
    scf_QI, scf_AddRef, scf_Release, scf_GetIids, scf_GetRCN, scf_GetTL, scf_ActivateInstance,
};

DEFINE_IINSPECTABLE(scs, IStoreContextStatics, struct store_context_factory, IActivationFactory_iface)
static HRESULT WINAPI scs_GetDefault(IStoreContextStatics *iface, IStoreContext **value)
{
    TRACE("(%p)\n", value);
    return store_context_create(NULL, value);
}
static HRESULT WINAPI scs_GetForUser(IStoreContextStatics *iface, IUser *user, IStoreContext **value)
{
    TRACE("(%p, %p)\n", user, value);
    return store_context_create(user, value);
}

static const IStoreContextStaticsVtbl scs_vtbl =
{
    scs_QueryInterface, scs_AddRef, scs_Release,
    scs_GetIids, scs_GetRuntimeClassName, scs_GetTrustLevel,
    scs_GetDefault, scs_GetForUser,
};

static struct store_context_factory store_context_factory_impl =
{
    { &scf_vtbl },
    { &scs_vtbl },
    1,
};

IActivationFactory *store_context_factory = &store_context_factory_impl.IActivationFactory_iface;

/* =====================================================================
 * Activatable Companion Classes: StorePurchaseProperties,
 * StorePackageInstallOptions, StoreProductOptions, StoreRequestHelper
 * ===================================================================== */
struct store_purchase_props
{
    IStorePurchaseProperties IStorePurchaseProperties_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING name;
    HSTRING json;
};
static inline struct store_purchase_props *spp_from(IStorePurchaseProperties *i) { return CONTAINING_RECORD(i, struct store_purchase_props, IStorePurchaseProperties_iface); }
static HRESULT WINAPI spp_QI(IStorePurchaseProperties *iface, REFIID iid, void **out)
{
    struct store_purchase_props *impl = spp_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePurchaseProperties))
    {
        *out = &impl->IStorePurchaseProperties_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spp_AddRef(IStorePurchaseProperties *i) { return InterlockedIncrement(&spp_from(i)->ref); }
static ULONG WINAPI spp_Release(IStorePurchaseProperties *i)
{
    struct store_purchase_props *impl = spp_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); WindowsDeleteString(impl->name); WindowsDeleteString(impl->json); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI spp_GetIids(IStorePurchaseProperties *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStorePurchaseProperties }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI spp_GetRCN(IStorePurchaseProperties *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePurchaseProperties, n); }
static HRESULT WINAPI spp_GetTL(IStorePurchaseProperties *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spp_get_Name(IStorePurchaseProperties *i, HSTRING *v)
{
    struct store_purchase_props *impl = spp_from(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = store_dup_hstring(impl->name, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI spp_put_Name(IStorePurchaseProperties *i, HSTRING v)
{
    struct store_purchase_props *impl = spp_from(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(v, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(impl->name);
    impl->name = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI spp_get_ExtendedJsonData(IStorePurchaseProperties *i, HSTRING *v)
{
    struct store_purchase_props *impl = spp_from(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = store_dup_hstring(impl->json, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI spp_put_ExtendedJsonData(IStorePurchaseProperties *i, HSTRING v)
{
    struct store_purchase_props *impl = spp_from(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(v, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(impl->json);
    impl->json = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static const IStorePurchasePropertiesVtbl spp_vtbl =
{
    spp_QI, spp_AddRef, spp_Release, spp_GetIids, spp_GetRCN, spp_GetTL,
    spp_get_Name, spp_put_Name, spp_get_ExtendedJsonData, spp_put_ExtendedJsonData,
};

static HRESULT store_purchase_props_create(HSTRING name, IStorePurchaseProperties **out)
{
    struct store_purchase_props *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStorePurchaseProperties_iface.lpVtbl = &spp_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    store_dup_hstring(name, &impl->name);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorePurchaseProperties_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IStorePurchaseProperties_iface;
    return S_OK;
}

struct store_purchase_props_factory
{
    IActivationFactory IActivationFactory_iface;
    IStorePurchasePropertiesFactory IStorePurchasePropertiesFactory_iface;
    LONG ref;
};
static inline struct store_purchase_props_factory *sppf_from(IActivationFactory *i) { return CONTAINING_RECORD(i, struct store_purchase_props_factory, IActivationFactory_iface); }
static HRESULT WINAPI sppf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct store_purchase_props_factory *impl = sppf_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorePurchasePropertiesFactory))
    {
        *out = &impl->IStorePurchasePropertiesFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sppf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&sppf_from(i)->ref); }
static ULONG WINAPI sppf_Release(IActivationFactory *i) { return InterlockedDecrement(&sppf_from(i)->ref); }
static HRESULT WINAPI sppf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IStorePurchasePropertiesFactory };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sppf_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePurchaseProperties, n); }
static HRESULT WINAPI sppf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sppf_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    return store_purchase_props_create(NULL, (IStorePurchaseProperties **)out);
}
static const IActivationFactoryVtbl sppf_vtbl =
{
    sppf_QI, sppf_AddRef, sppf_Release, sppf_GetIids, sppf_GetRCN, sppf_GetTL, sppf_ActivateInstance,
};
DEFINE_IINSPECTABLE(sppf2, IStorePurchasePropertiesFactory, struct store_purchase_props_factory, IActivationFactory_iface)
static HRESULT WINAPI sppf2_Create(IStorePurchasePropertiesFactory *i, HSTRING name, IStorePurchaseProperties **out)
{
    return store_purchase_props_create(name, out);
}
static const IStorePurchasePropertiesFactoryVtbl sppf2_vtbl =
{
    sppf2_QueryInterface, sppf2_AddRef, sppf2_Release,
    sppf2_GetIids, sppf2_GetRuntimeClassName, sppf2_GetTrustLevel,
    sppf2_Create,
};
static struct store_purchase_props_factory store_purchase_props_factory_impl =
{
    { &sppf_vtbl }, { &sppf2_vtbl }, 1,
};
IActivationFactory *store_purchase_properties_factory = &store_purchase_props_factory_impl.IActivationFactory_iface;

/* StorePackageInstallOptions */
struct store_install_opts
{
    IStorePackageInstallOptions IStorePackageInstallOptions_iface;
    IUnknown *ftm;
    LONG ref;
    boolean allow_restart;
};
static inline struct store_install_opts *sio_from(IStorePackageInstallOptions *i) { return CONTAINING_RECORD(i, struct store_install_opts, IStorePackageInstallOptions_iface); }
static HRESULT WINAPI sio_QI(IStorePackageInstallOptions *iface, REFIID iid, void **out)
{
    struct store_install_opts *impl = sio_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorePackageInstallOptions))
    {
        *out = &impl->IStorePackageInstallOptions_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sio_AddRef(IStorePackageInstallOptions *i) { return InterlockedIncrement(&sio_from(i)->ref); }
static ULONG WINAPI sio_Release(IStorePackageInstallOptions *i)
{
    struct store_install_opts *impl = sio_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI sio_GetIids(IStorePackageInstallOptions *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStorePackageInstallOptions }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI sio_GetRCN(IStorePackageInstallOptions *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePackageInstallOptions, n); }
static HRESULT WINAPI sio_GetTL(IStorePackageInstallOptions *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sio_get_AllowForcedAppRestart(IStorePackageInstallOptions *i, boolean *v) { if (!v) return E_INVALIDARG; *v = sio_from(i)->allow_restart; return S_OK; }
static HRESULT WINAPI sio_put_AllowForcedAppRestart(IStorePackageInstallOptions *i, boolean v) { sio_from(i)->allow_restart = v; return S_OK; }
static const IStorePackageInstallOptionsVtbl sio_vtbl =
{
    sio_QI, sio_AddRef, sio_Release, sio_GetIids, sio_GetRCN, sio_GetTL,
    sio_get_AllowForcedAppRestart, sio_put_AllowForcedAppRestart,
};
static HRESULT WINAPI siof_QI(IActivationFactory *i, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = i;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI siof_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI siof_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI siof_GetIids(IActivationFactory *i, ULONG *c, IID **id) { const IID list[1] = { IID_IActivationFactory }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI siof_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StorePackageInstallOptions, n); }
static HRESULT WINAPI siof_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI siof_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    struct store_install_opts *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStorePackageInstallOptions_iface.lpVtbl = &sio_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorePackageInstallOptions_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = (IInspectable *)&impl->IStorePackageInstallOptions_iface;
    return S_OK;
}
static const IActivationFactoryVtbl siof_vtbl = { siof_QI, siof_AddRef, siof_Release, siof_GetIids, siof_GetRCN, siof_GetTL, siof_ActivateInstance };
static IActivationFactory siof_impl = { &siof_vtbl };
IActivationFactory *store_package_install_options_factory = &siof_impl;

/* StoreProductOptions */
struct store_product_opts
{
    IStoreProductOptions IStoreProductOptions_iface;
    IUnknown *ftm;
    LONG ref;
    IVector_HSTRING *filters;
};
static inline struct store_product_opts *spo_from(IStoreProductOptions *i) { return CONTAINING_RECORD(i, struct store_product_opts, IStoreProductOptions_iface); }
static HRESULT WINAPI spo_QI(IStoreProductOptions *iface, REFIID iid, void **out)
{
    struct store_product_opts *impl = spo_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreProductOptions))
    {
        *out = &impl->IStoreProductOptions_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI spo_AddRef(IStoreProductOptions *i) { return InterlockedIncrement(&spo_from(i)->ref); }
static ULONG WINAPI spo_Release(IStoreProductOptions *i)
{
    struct store_product_opts *impl = spo_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); if (impl->filters) IVector_HSTRING_Release(impl->filters); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI spo_GetIids(IStoreProductOptions *i, ULONG *c, IID **id) { const IID list[1] = { IID_IStoreProductOptions }; return store_alloc_iids(list, 1, c, id); }
static HRESULT WINAPI spo_GetRCN(IStoreProductOptions *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProductOptions, n); }
static HRESULT WINAPI spo_GetTL(IStoreProductOptions *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI spo_get_ActionFilters(IStoreProductOptions *i, IVector_HSTRING **v)
{
    struct store_product_opts *impl = spo_from(i);
    if (!v) return E_INVALIDARG;
    *v = impl->filters;
    if (*v) IVector_HSTRING_AddRef(*v);
    return S_OK;
}
static const IStoreProductOptionsVtbl spo_vtbl = { spo_QI, spo_AddRef, spo_Release, spo_GetIids, spo_GetRCN, spo_GetTL, spo_get_ActionFilters };
static HRESULT WINAPI spof_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreProductOptions, n); }
static HRESULT WINAPI spof_ActivateInstance(IActivationFactory *i, IInspectable **out)
{
    struct store_product_opts *impl;
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IStoreProductOptions_iface.lpVtbl = &spo_vtbl;
    impl->ref = 1;
    if (FAILED(hr = store_vector_hstring_create(&impl->filters))) { free(impl); return hr; }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStoreProductOptions_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = (IInspectable *)&impl->IStoreProductOptions_iface;
    return S_OK;
}
static const IActivationFactoryVtbl spof_vtbl = { siof_QI, siof_AddRef, siof_Release, siof_GetIids, spof_GetRCN, siof_GetTL, spof_ActivateInstance };
static IActivationFactory spof_impl = { &spof_vtbl };
IActivationFactory *store_product_options_factory = &spof_impl;

/* StoreSendRequestResult & StoreRequestHelper */
struct store_send_req_result
{
    IStoreSendRequestResult IStoreSendRequestResult_iface;
    IStoreSendRequestResult2 IStoreSendRequestResult2_iface;
    IUnknown *ftm;
    LONG ref;
    HRESULT extended_error;
    UINT32 http_status;
};
static inline struct store_send_req_result *ssrr_from(IStoreSendRequestResult *i) { return CONTAINING_RECORD(i, struct store_send_req_result, IStoreSendRequestResult_iface); }
static HRESULT WINAPI ssrr_QI(IStoreSendRequestResult *iface, REFIID iid, void **out)
{
    struct store_send_req_result *impl = ssrr_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStoreSendRequestResult))
    {
        *out = &impl->IStoreSendRequestResult_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreSendRequestResult2))
    {
        *out = &impl->IStoreSendRequestResult2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ssrr_AddRef(IStoreSendRequestResult *i) { return InterlockedIncrement(&ssrr_from(i)->ref); }
static ULONG WINAPI ssrr_Release(IStoreSendRequestResult *i)
{
    struct store_send_req_result *impl = ssrr_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&store_module_ref); }
    return ref;
}
static HRESULT WINAPI ssrr_GetIids(IStoreSendRequestResult *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IStoreSendRequestResult, IID_IStoreSendRequestResult2 };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI ssrr_GetRCN(IStoreSendRequestResult *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreSendRequestResult, n); }
static HRESULT WINAPI ssrr_GetTL(IStoreSendRequestResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ssrr_get_Response(IStoreSendRequestResult *i, HSTRING *v) { return store_create_hstring_from_wstr(L"{}", v); }
static HRESULT WINAPI ssrr_get_ExtendedError(IStoreSendRequestResult *i, HRESULT *v) { if (!v) return E_INVALIDARG; *v = ssrr_from(i)->extended_error; return S_OK; }
static const IStoreSendRequestResultVtbl ssrr_vtbl =
{
    ssrr_QI, ssrr_AddRef, ssrr_Release, ssrr_GetIids, ssrr_GetRCN, ssrr_GetTL,
    ssrr_get_Response, ssrr_get_ExtendedError,
};
DEFINE_IINSPECTABLE(ssrr2, IStoreSendRequestResult2, struct store_send_req_result, IStoreSendRequestResult_iface)
static HRESULT WINAPI ssrr2_get_HttpStatusCode(IStoreSendRequestResult2 *i, UINT32 *v) { if (!v) return E_INVALIDARG; *v = impl_from_IStoreSendRequestResult2(i)->http_status; return S_OK; }
static const IStoreSendRequestResult2Vtbl ssrr2_vtbl =
{
    ssrr2_QueryInterface, ssrr2_AddRef, ssrr2_Release,
    ssrr2_GetIids, ssrr2_GetRuntimeClassName, ssrr2_GetTrustLevel,
    ssrr2_get_HttpStatusCode,
};

struct store_req_helper_factory
{
    IActivationFactory IActivationFactory_iface;
    IStoreRequestHelperStatics IStoreRequestHelperStatics_iface;
    LONG ref;
};
static inline struct store_req_helper_factory *srh_from(IActivationFactory *i) { return CONTAINING_RECORD(i, struct store_req_helper_factory, IActivationFactory_iface); }
static HRESULT WINAPI srh_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct store_req_helper_factory *impl = srh_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStoreRequestHelperStatics))
    {
        *out = &impl->IStoreRequestHelperStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI srh_AddRef(IActivationFactory *i) { return InterlockedIncrement(&srh_from(i)->ref); }
static ULONG WINAPI srh_Release(IActivationFactory *i) { return InterlockedDecrement(&srh_from(i)->ref); }
static HRESULT WINAPI srh_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IActivationFactory, IID_IStoreRequestHelperStatics };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI srh_GetRCN(IActivationFactory *i, HSTRING *n) { return store_create_hstring_from_wstr(RuntimeClass_Windows_Services_Store_StoreRequestHelper, n); }
static HRESULT WINAPI srh_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI srh_ActivateInstance(IActivationFactory *i, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl srh_vtbl = { srh_QI, srh_AddRef, srh_Release, srh_GetIids, srh_GetRCN, srh_GetTL, srh_ActivateInstance };

DEFINE_IINSPECTABLE(srhs, IStoreRequestHelperStatics, struct store_req_helper_factory, IActivationFactory_iface)
static HRESULT WINAPI srhs_SendRequestAsync(IStoreRequestHelperStatics *i, IStoreContext *ctx,
        UINT32 kind, HSTRING params, IAsyncOperation_StoreSendRequestResult **op)
{
    struct store_send_req_result *res;
    TRACE("(%p, %u, %s, %p)\n", ctx, kind, debugstr_hstring(params), op);
    if (!op) return E_INVALIDARG;
    if (!(res = calloc(1, sizeof(*res)))) return E_OUTOFMEMORY;
    res->IStoreSendRequestResult_iface.lpVtbl = &ssrr_vtbl;
    res->IStoreSendRequestResult2_iface.lpVtbl = &ssrr2_vtbl;
    res->ref = 1;
    res->extended_error = S_OK;
    res->http_status = 200;
    CoCreateFreeThreadedMarshaler((IUnknown *)&res->IStoreSendRequestResult_iface, &res->ftm);
    InterlockedIncrement(&store_module_ref);
    return store_async_obj_create(&IID_IAsyncOperation_StoreSendRequestResult, S_OK,
            (IUnknown *)&res->IStoreSendRequestResult_iface, (void **)op);
}
static const IStoreRequestHelperStaticsVtbl srhs_vtbl =
{
    srhs_QueryInterface, srhs_AddRef, srhs_Release,
    srhs_GetIids, srhs_GetRuntimeClassName, srhs_GetTrustLevel,
    srhs_SendRequestAsync,
};
static struct store_req_helper_factory store_req_helper_factory_impl = { { &srh_vtbl }, { &srhs_vtbl }, 1 };
IActivationFactory *store_request_helper_factory = &store_req_helper_factory_impl.IActivationFactory_iface;
