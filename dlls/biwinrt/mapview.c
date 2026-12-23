/*
 * Background Infrastructure WinRT Client - IMapView Collection Implementations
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
 * Generic IMapView<GUID, IBackgroundTaskRegistration*> /
 *         IMapView<GUID, BackgroundTaskRegistration*>
 * ===================================================================== */
struct guid_map_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *Lookup)(void *, GUID, IBackgroundTaskRegistration **);
    HRESULT (WINAPI *get_Size)(void *, unsigned int *);
    HRESULT (WINAPI *HasKey)(void *, GUID, boolean *);
    HRESULT (WINAPI *Split)(void *, void **, void **);
};

struct guid_iterable_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *First)(void *, void **);
};

struct guid_iterator_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Current)(void *, void **);
    HRESULT (WINAPI *get_HasCurrent)(void *, boolean *);
    HRESULT (WINAPI *MoveNext)(void *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, void **, UINT32 *);
};

struct guid_kvp_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Key)(void *, GUID *);
    HRESULT (WINAPI *get_Value)(void *, IBackgroundTaskRegistration **);
};

struct guid_map_view
{
    const struct guid_map_vtbl *vtbl;
    const struct guid_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_map;
    IID iid_iter;
    IID iid_it;
    IID iid_kvp;
    struct biwinrt_guid_map_entry *entries;
    UINT32 count;
};

struct guid_kvp
{
    const struct guid_kvp_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_kvp;
    GUID key;
    IBackgroundTaskRegistration *value;
};

struct guid_map_iterator
{
    const struct guid_iterator_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    struct guid_map_view *map;
    UINT32 pos;
};

static HRESULT WINAPI gkvp_QueryInterface(void *iface, REFIID iid, void **out)
{
    struct guid_kvp *kvp = iface;

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &kvp->iid_kvp))
    {
        *out = kvp;
        InterlockedIncrement(&kvp->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && kvp->ftm)
        return IUnknown_QueryInterface(kvp->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI gkvp_AddRef(void *iface)
{
    return InterlockedIncrement(&((struct guid_kvp *)iface)->ref);
}

static ULONG WINAPI gkvp_Release(void *iface)
{
    struct guid_kvp *kvp = iface;
    ULONG ref = InterlockedDecrement(&kvp->ref);

    if (!ref)
    {
        if (kvp->ftm) IUnknown_Release(kvp->ftm);
        if (kvp->value) IBackgroundTaskRegistration_Release(kvp->value);
        free(kvp);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI gkvp_GetIids(void *iface, ULONG *count, IID **iids)
{
    return biwinrt_alloc_iids(&((struct guid_kvp *)iface)->iid_kvp, 1, count, iids);
}

static HRESULT WINAPI gkvp_GetRuntimeClassName(void *iface, HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IKeyValuePair`2", name);
}

static HRESULT WINAPI gkvp_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI gkvp_get_Key(void *iface, GUID *key)
{
    struct guid_kvp *kvp = iface;
    if (!key) return E_INVALIDARG;
    *key = kvp->key;
    return S_OK;
}

static HRESULT WINAPI gkvp_get_Value(void *iface, IBackgroundTaskRegistration **value)
{
    struct guid_kvp *kvp = iface;
    if (!value) return E_INVALIDARG;
    *value = kvp->value;
    if (*value) IBackgroundTaskRegistration_AddRef(*value);
    return S_OK;
}

static const struct guid_kvp_vtbl gkvp_vtbl =
{
    gkvp_QueryInterface,
    gkvp_AddRef,
    gkvp_Release,
    gkvp_GetIids,
    gkvp_GetRuntimeClassName,
    gkvp_GetTrustLevel,
    gkvp_get_Key,
    gkvp_get_Value,
};

static HRESULT guid_kvp_create(REFIID iid_kvp, const GUID *key, IBackgroundTaskRegistration *val, void **out)
{
    struct guid_kvp *kvp;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(kvp = calloc(1, sizeof(*kvp)))) return E_OUTOFMEMORY;

    kvp->vtbl = &gkvp_vtbl;
    kvp->ref = 1;
    kvp->iid_kvp = *iid_kvp;
    kvp->key = *key;
    kvp->value = val;
    if (val) IBackgroundTaskRegistration_AddRef(val);
    CoCreateFreeThreadedMarshaler((IUnknown *)kvp, &kvp->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = kvp;
    return S_OK;
}

static HRESULT WINAPI gmit_QueryInterface(void *iface, REFIID iid, void **out)
{
    struct guid_map_iterator *it = iface;

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &it->map->iid_it))
    {
        *out = it;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && it->ftm)
        return IUnknown_QueryInterface(it->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI gmit_AddRef(void *iface)
{
    return InterlockedIncrement(&((struct guid_map_iterator *)iface)->ref);
}

static ULONG WINAPI gmit_Release(void *iface)
{
    struct guid_map_iterator *it = iface;
    ULONG ref = InterlockedDecrement(&it->ref);

    if (!ref)
    {
        if (it->ftm) IUnknown_Release(it->ftm);
        it->map->vtbl->Release(it->map);
        free(it);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI gmit_GetIids(void *iface, ULONG *count, IID **iids)
{
    return biwinrt_alloc_iids(&((struct guid_map_iterator *)iface)->map->iid_it, 1, count, iids);
}

static HRESULT WINAPI gmit_GetRuntimeClassName(void *iface, HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IIterator`1", name);
}

static HRESULT WINAPI gmit_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI gmit_get_Current(void *iface, void **val)
{
    struct guid_map_iterator *it = iface;

    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (it->pos >= it->map->count) return E_BOUNDS;
    return guid_kvp_create(&it->map->iid_kvp, &it->map->entries[it->pos].key,
            it->map->entries[it->pos].value, val);
}

static HRESULT WINAPI gmit_get_HasCurrent(void *iface, boolean *has)
{
    struct guid_map_iterator *it = iface;

    if (!has) return E_INVALIDARG;
    *has = (it->pos < it->map->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI gmit_MoveNext(void *iface, boolean *has)
{
    struct guid_map_iterator *it = iface;

    if (!has) return E_INVALIDARG;
    if (it->pos < it->map->count) it->pos++;
    *has = (it->pos < it->map->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI gmit_GetMany(void *iface, UINT32 cap, void **buf, UINT32 *actual)
{
    struct guid_map_iterator *it = iface;
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    if (cap && !buf) return E_INVALIDARG;
    while (n < cap && it->pos < it->map->count)
    {
        HRESULT hr = guid_kvp_create(&it->map->iid_kvp, &it->map->entries[it->pos].key,
                it->map->entries[it->pos].value, &buf[n]);
        if (FAILED(hr))
        {
            while (n > 0)
            {
                n--;
                IUnknown_Release((IUnknown *)buf[n]);
            }
            *actual = 0;
            return hr;
        }
        it->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct guid_iterator_vtbl gmit_vtbl =
{
    gmit_QueryInterface,
    gmit_AddRef,
    gmit_Release,
    gmit_GetIids,
    gmit_GetRuntimeClassName,
    gmit_GetTrustLevel,
    gmit_get_Current,
    gmit_get_HasCurrent,
    gmit_MoveNext,
    gmit_GetMany,
};

static HRESULT WINAPI gmap_QueryInterface(void *iface, REFIID iid, void **out)
{
    struct guid_map_view *impl = iface;

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &impl->iid_map))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iter))
    {
        *out = &impl->iter_vtbl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI gmap_AddRef(void *iface)
{
    return InterlockedIncrement(&((struct guid_map_view *)iface)->ref);
}

static ULONG WINAPI gmap_Release(void *iface)
{
    struct guid_map_view *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++)
        {
            if (impl->entries[k].value)
                IBackgroundTaskRegistration_Release(impl->entries[k].value);
        }
        free(impl->entries);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI gmap_GetIids(void *iface, ULONG *count, IID **iids)
{
    struct guid_map_view *impl = iface;
    IID list[2];

    list[0] = impl->iid_map;
    list[1] = impl->iid_iter;
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI gmap_GetRuntimeClassName(void *iface, HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IMapView`2", name);
}

static HRESULT WINAPI gmap_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI gmap_Lookup(void *iface, GUID key, IBackgroundTaskRegistration **val)
{
    struct guid_map_view *impl = iface;
    UINT32 k;

    if (!val) return E_INVALIDARG;
    *val = NULL;
    for (k = 0; k < impl->count; k++)
    {
        if (IsEqualGUID(&impl->entries[k].key, &key))
        {
            *val = impl->entries[k].value;
            if (*val) IBackgroundTaskRegistration_AddRef(*val);
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI gmap_get_Size(void *iface, unsigned int *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = ((struct guid_map_view *)iface)->count;
    return S_OK;
}

static HRESULT WINAPI gmap_HasKey(void *iface, GUID key, boolean *found)
{
    struct guid_map_view *impl = iface;
    UINT32 k;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (IsEqualGUID(&impl->entries[k].key, &key))
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI gmap_Split(void *iface, void **first, void **second)
{
    struct guid_map_view *impl = iface;
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;

    if (impl->count < 2)
        return S_OK;

    mid = impl->count / 2;
    hr = biwinrt_guid_map_view_create(&impl->iid_map, &impl->iid_iter, &impl->iid_it,
            &impl->iid_kvp, impl->entries, mid, first);
    if (FAILED(hr)) return hr;

    hr = biwinrt_guid_map_view_create(&impl->iid_map, &impl->iid_iter, &impl->iid_it,
            &impl->iid_kvp, impl->entries + mid, impl->count - mid, second);
    if (FAILED(hr))
    {
        IUnknown_Release((IUnknown *)*first);
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const struct guid_map_vtbl gmap_vtbl =
{
    gmap_QueryInterface,
    gmap_AddRef,
    gmap_Release,
    gmap_GetIids,
    gmap_GetRuntimeClassName,
    gmap_GetTrustLevel,
    gmap_Lookup,
    gmap_get_Size,
    gmap_HasKey,
    gmap_Split,
};

static inline struct guid_map_view *gmap_from_iter(void *iface)
{
    return CONTAINING_RECORD(iface, struct guid_map_view, iter_vtbl);
}

static HRESULT WINAPI gmap_iter_QueryInterface(void *iface, REFIID iid, void **out)
{
    return gmap_QueryInterface(gmap_from_iter(iface), iid, out);
}

static ULONG WINAPI gmap_iter_AddRef(void *iface)
{
    return gmap_AddRef(gmap_from_iter(iface));
}

static ULONG WINAPI gmap_iter_Release(void *iface)
{
    return gmap_Release(gmap_from_iter(iface));
}

static HRESULT WINAPI gmap_iter_GetIids(void *iface, ULONG *count, IID **iids)
{
    return gmap_GetIids(gmap_from_iter(iface), count, iids);
}

static HRESULT WINAPI gmap_iter_GetRuntimeClassName(void *iface, HSTRING *name)
{
    return gmap_GetRuntimeClassName(gmap_from_iter(iface), name);
}

static HRESULT WINAPI gmap_iter_GetTrustLevel(void *iface, TrustLevel *level)
{
    return gmap_GetTrustLevel(gmap_from_iter(iface), level);
}

static HRESULT WINAPI gmap_iter_First(void *iface, void **out)
{
    struct guid_map_view *impl = gmap_from_iter(iface);
    struct guid_map_iterator *it;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;

    it->vtbl = &gmit_vtbl;
    it->ref = 1;
    it->map = impl;
    it->pos = 0;
    InterlockedIncrement(&impl->ref);
    CoCreateFreeThreadedMarshaler((IUnknown *)it, &it->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = it;
    return S_OK;
}

static const struct guid_iterable_vtbl gmap_iter_vtbl =
{
    gmap_iter_QueryInterface,
    gmap_iter_AddRef,
    gmap_iter_Release,
    gmap_iter_GetIids,
    gmap_iter_GetRuntimeClassName,
    gmap_iter_GetTrustLevel,
    gmap_iter_First,
};

HRESULT biwinrt_guid_map_view_create(REFIID iid_map, REFIID iid_iter, REFIID iid_it, REFIID iid_kvp,
        const struct biwinrt_guid_map_entry *entries, UINT32 count, void **out)
{
    struct guid_map_view *impl;
    UINT32 k;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->vtbl = &gmap_vtbl;
    impl->iter_vtbl = &gmap_iter_vtbl;
    impl->ref = 1;
    impl->iid_map = *iid_map;
    impl->iid_iter = *iid_iter;
    impl->iid_it = *iid_it;
    impl->iid_kvp = *iid_kvp;
    impl->count = count;

    if (count)
    {
        if (!(impl->entries = calloc(count, sizeof(*impl->entries))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (k = 0; k < count; k++)
        {
            impl->entries[k].key = entries[k].key;
            impl->entries[k].value = entries[k].value;
            if (entries[k].value)
                IBackgroundTaskRegistration_AddRef(entries[k].value);
        }
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = impl;
    return S_OK;
}

/* =====================================================================
 * IMapView<HSTRING, BackgroundTaskRegistrationGroup*>
 * ===================================================================== */
struct hstring_map_view
{
    IMapView_HSTRING_BackgroundTaskRegistrationGroup IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct biwinrt_hstring_map_entry *entries;
    UINT32 count;
};

struct hstring_kvp
{
    IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup IKeyValuePair_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IBackgroundTaskRegistrationGroup *value;
};

struct hstring_map_iterator
{
    IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    struct hstring_map_view *map;
    UINT32 pos;
};

static inline struct hstring_kvp *hkvp_from_iface(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_kvp, IKeyValuePair_iface);
}

static HRESULT WINAPI hkvp_QueryInterface(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        REFIID iid, void **out)
{
    struct hstring_kvp *kvp = hkvp_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup))
    {
        *out = &kvp->IKeyValuePair_iface;
        InterlockedIncrement(&kvp->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && kvp->ftm)
        return IUnknown_QueryInterface(kvp->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hkvp_AddRef(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return InterlockedIncrement(&hkvp_from_iface(iface)->ref);
}

static ULONG WINAPI hkvp_Release(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    struct hstring_kvp *kvp = hkvp_from_iface(iface);
    ULONG ref = InterlockedDecrement(&kvp->ref);

    if (!ref)
    {
        if (kvp->ftm) IUnknown_Release(kvp->ftm);
        WindowsDeleteString(kvp->key);
        if (kvp->value) IBackgroundTaskRegistrationGroup_Release(kvp->value);
        free(kvp);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hkvp_GetIids(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hkvp_GetRuntimeClassName(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IKeyValuePair`2", name);
}

static HRESULT WINAPI hkvp_GetTrustLevel(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hkvp_get_Key(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        HSTRING *key)
{
    return biwinrt_dup_hstring(hkvp_from_iface(iface)->key, key);
}

static HRESULT WINAPI hkvp_get_Value(IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        IBackgroundTaskRegistrationGroup **value)
{
    struct hstring_kvp *kvp = hkvp_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = kvp->value;
    if (*value) IBackgroundTaskRegistrationGroup_AddRef(*value);
    return S_OK;
}

static const IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroupVtbl hkvp_vtbl =
{
    hkvp_QueryInterface,
    hkvp_AddRef,
    hkvp_Release,
    hkvp_GetIids,
    hkvp_GetRuntimeClassName,
    hkvp_GetTrustLevel,
    hkvp_get_Key,
    hkvp_get_Value,
};

static HRESULT hstring_kvp_create(HSTRING key, IBackgroundTaskRegistrationGroup *val,
        IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup **out)
{
    struct hstring_kvp *kvp;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(kvp = calloc(1, sizeof(*kvp)))) return E_OUTOFMEMORY;

    kvp->IKeyValuePair_iface.lpVtbl = &hkvp_vtbl;
    kvp->ref = 1;
    hr = biwinrt_dup_hstring(key, &kvp->key);
    if (FAILED(hr))
    {
        free(kvp);
        return hr;
    }
    kvp->value = val;
    if (val) IBackgroundTaskRegistrationGroup_AddRef(val);
    CoCreateFreeThreadedMarshaler((IUnknown *)&kvp->IKeyValuePair_iface, &kvp->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &kvp->IKeyValuePair_iface;
    return S_OK;
}

static inline struct hstring_map_iterator *hmit_from_iface(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_map_iterator, IIterator_iface);
}

static HRESULT WINAPI hmit_QueryInterface(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, REFIID iid, void **out)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup))
    {
        *out = &it->IIterator_iface;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && it->ftm)
        return IUnknown_QueryInterface(it->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hmit_AddRef(IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return InterlockedIncrement(&hmit_from_iface(iface)->ref);
}

static ULONG WINAPI hmit_Release(IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);
    ULONG ref = InterlockedDecrement(&it->ref);

    if (!ref)
    {
        if (it->ftm) IUnknown_Release(it->ftm);
        IMapView_HSTRING_BackgroundTaskRegistrationGroup_Release(&it->map->IMapView_iface);
        free(it);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hmit_GetIids(IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hmit_GetRuntimeClassName(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IIterator`1", name);
}

static HRESULT WINAPI hmit_GetTrustLevel(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hmit_get_Current(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup **val)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);

    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (it->pos >= it->map->count) return E_BOUNDS;
    return hstring_kvp_create(it->map->entries[it->pos].key, it->map->entries[it->pos].value, val);
}

static HRESULT WINAPI hmit_get_HasCurrent(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, boolean *has)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);

    if (!has) return E_INVALIDARG;
    *has = (it->pos < it->map->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI hmit_MoveNext(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, boolean *has)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);

    if (!has) return E_INVALIDARG;
    if (it->pos < it->map->count) it->pos++;
    *has = (it->pos < it->map->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI hmit_GetMany(
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        UINT32 cap, IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup **buf, UINT32 *actual)
{
    struct hstring_map_iterator *it = hmit_from_iface(iface);
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    if (cap && !buf) return E_INVALIDARG;
    while (n < cap && it->pos < it->map->count)
    {
        HRESULT hr = hstring_kvp_create(it->map->entries[it->pos].key,
                it->map->entries[it->pos].value, &buf[n]);
        if (FAILED(hr))
        {
            while (n > 0)
            {
                n--;
                IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup_Release(buf[n]);
            }
            *actual = 0;
            return hr;
        }
        it->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroupVtbl hmit_vtbl =
{
    hmit_QueryInterface,
    hmit_AddRef,
    hmit_Release,
    hmit_GetIids,
    hmit_GetRuntimeClassName,
    hmit_GetTrustLevel,
    hmit_get_Current,
    hmit_get_HasCurrent,
    hmit_MoveNext,
    hmit_GetMany,
};

static inline struct hstring_map_view *hmap_from_iface(
        IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_map_view, IMapView_iface);
}

static inline struct hstring_map_view *hmap_from_iter(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_map_view, IIterable_iface);
}

static HRESULT WINAPI hmap_QueryInterface(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        REFIID iid, void **out)
{
    struct hstring_map_view *impl = hmap_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IMapView_HSTRING_BackgroundTaskRegistrationGroup))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hmap_AddRef(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return InterlockedIncrement(&hmap_from_iface(iface)->ref);
}

static ULONG WINAPI hmap_Release(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    struct hstring_map_view *impl = hmap_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++)
        {
            WindowsDeleteString(impl->entries[k].key);
            if (impl->entries[k].value)
                IBackgroundTaskRegistrationGroup_Release(impl->entries[k].value);
        }
        free(impl->entries);
        free(impl);
        InterlockedDecrement(&biwinrt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hmap_GetIids(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        ULONG *count, IID **iids)
{
    const IID list[2] =
    {
        IID_IMapView_HSTRING_BackgroundTaskRegistrationGroup,
        IID_IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup,
    };
    return biwinrt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hmap_GetRuntimeClassName(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        HSTRING *name)
{
    return biwinrt_create_hstring(L"Windows.Foundation.Collections.IMapView`2", name);
}

static HRESULT WINAPI hmap_GetTrustLevel(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hmap_Lookup(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        HSTRING key, IBackgroundTaskRegistrationGroup **val)
{
    struct hstring_map_view *impl = hmap_from_iface(iface);
    UINT32 k;
    INT32 cmp;

    if (!val) return E_INVALIDARG;
    *val = NULL;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[k].key, key, &cmp)) && cmp == 0)
        {
            *val = impl->entries[k].value;
            if (*val) IBackgroundTaskRegistrationGroup_AddRef(*val);
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI hmap_get_Size(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        unsigned int *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = hmap_from_iface(iface)->count;
    return S_OK;
}

static HRESULT WINAPI hmap_HasKey(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        HSTRING key, boolean *found)
{
    struct hstring_map_view *impl = hmap_from_iface(iface);
    UINT32 k;
    INT32 cmp;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[k].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI hmap_Split(IMapView_HSTRING_BackgroundTaskRegistrationGroup *iface,
        IMapView_HSTRING_BackgroundTaskRegistrationGroup **first,
        IMapView_HSTRING_BackgroundTaskRegistrationGroup **second)
{
    struct hstring_map_view *impl = hmap_from_iface(iface);
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;

    if (impl->count < 2)
        return S_OK;

    mid = impl->count / 2;
    hr = biwinrt_hstring_map_view_create(impl->entries, mid, first);
    if (FAILED(hr)) return hr;

    hr = biwinrt_hstring_map_view_create(impl->entries + mid, impl->count - mid, second);
    if (FAILED(hr))
    {
        IMapView_HSTRING_BackgroundTaskRegistrationGroup_Release(*first);
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const IMapView_HSTRING_BackgroundTaskRegistrationGroupVtbl hmap_vtbl =
{
    hmap_QueryInterface,
    hmap_AddRef,
    hmap_Release,
    hmap_GetIids,
    hmap_GetRuntimeClassName,
    hmap_GetTrustLevel,
    hmap_Lookup,
    hmap_get_Size,
    hmap_HasKey,
    hmap_Split,
};

static HRESULT WINAPI hmap_iter_QueryInterface(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, REFIID iid, void **out)
{
    return hmap_QueryInterface(&hmap_from_iter(iface)->IMapView_iface, iid, out);
}

static ULONG WINAPI hmap_iter_AddRef(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return hmap_AddRef(&hmap_from_iter(iface)->IMapView_iface);
}

static ULONG WINAPI hmap_iter_Release(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface)
{
    return hmap_Release(&hmap_from_iter(iface)->IMapView_iface);
}

static HRESULT WINAPI hmap_iter_GetIids(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        ULONG *count, IID **iids)
{
    return hmap_GetIids(&hmap_from_iter(iface)->IMapView_iface, count, iids);
}

static HRESULT WINAPI hmap_iter_GetRuntimeClassName(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, HSTRING *name)
{
    return hmap_GetRuntimeClassName(&hmap_from_iter(iface)->IMapView_iface, name);
}

static HRESULT WINAPI hmap_iter_GetTrustLevel(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface, TrustLevel *level)
{
    return hmap_GetTrustLevel(&hmap_from_iter(iface)->IMapView_iface, level);
}

static HRESULT WINAPI hmap_iter_First(
        IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup *iface,
        IIterator_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroup **out)
{
    struct hstring_map_view *impl = hmap_from_iter(iface);
    struct hstring_map_iterator *it;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;

    it->IIterator_iface.lpVtbl = &hmit_vtbl;
    it->ref = 1;
    it->map = impl;
    it->pos = 0;
    InterlockedIncrement(&impl->ref);
    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_BackgroundTaskRegistrationGroupVtbl hmap_iter_vtbl =
{
    hmap_iter_QueryInterface,
    hmap_iter_AddRef,
    hmap_iter_Release,
    hmap_iter_GetIids,
    hmap_iter_GetRuntimeClassName,
    hmap_iter_GetTrustLevel,
    hmap_iter_First,
};

HRESULT biwinrt_hstring_map_view_create(const struct biwinrt_hstring_map_entry *entries,
        UINT32 count, IMapView_HSTRING_BackgroundTaskRegistrationGroup **out)
{
    struct hstring_map_view *impl;
    UINT32 k;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IMapView_iface.lpVtbl = &hmap_vtbl;
    impl->IIterable_iface.lpVtbl = &hmap_iter_vtbl;
    impl->ref = 1;
    impl->count = count;

    if (count)
    {
        if (!(impl->entries = calloc(count, sizeof(*impl->entries))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (k = 0; k < count; k++)
        {
            hr = biwinrt_dup_hstring(entries[k].key, &impl->entries[k].key);
            if (FAILED(hr))
            {
                UINT32 j;
                for (j = 0; j < k; j++)
                {
                    WindowsDeleteString(impl->entries[j].key);
                    if (impl->entries[j].value)
                        IBackgroundTaskRegistrationGroup_Release(impl->entries[j].value);
                }
                free(impl->entries);
                free(impl);
                return hr;
            }
            impl->entries[k].value = entries[k].value;
            if (entries[k].value)
                IBackgroundTaskRegistrationGroup_AddRef(entries[k].value);
        }
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IMapView_iface, &impl->ftm);
    InterlockedIncrement(&biwinrt_module_ref);

    *out = &impl->IMapView_iface;
    return S_OK;
}
