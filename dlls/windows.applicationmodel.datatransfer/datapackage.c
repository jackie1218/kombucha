/*
 * WinRT Windows.ApplicationModel.DataTransfer DataPackage & DataPackageView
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

WINE_DEFAULT_DEBUG_CHANNEL(datatransfer);

static LONG64 dp_next_event_token = 0;

/* =====================================================================
 * KeyValuePair<HSTRING, IInspectable*> + Iterator + MapView
 * ===================================================================== */

struct kvp_entry
{
    HSTRING key;
    IInspectable *value;
};

struct kvp_obj
{
    IKeyValuePair_HSTRING_IInspectable IKeyValuePair_HSTRING_IInspectable_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IInspectable *value;
};

static inline struct kvp_obj *kvp_from_iface(IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct kvp_obj, IKeyValuePair_HSTRING_IInspectable_iface);
}

static HRESULT WINAPI kvp_QueryInterface(IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct kvp_obj *impl = kvp_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IKeyValuePair_HSTRING_IInspectable_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI kvp_AddRef(IKeyValuePair_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&kvp_from_iface(iface)->ref);
}

static ULONG WINAPI kvp_Release(IKeyValuePair_HSTRING_IInspectable *iface)
{
    struct kvp_obj *impl = kvp_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->key);
        if (impl->value) IInspectable_Release(impl->value);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI kvp_GetIids(IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IKeyValuePair_HSTRING_IInspectable };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI kvp_GetRuntimeClassName(IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IKeyValuePair`2<String, Object>", name);
}

static HRESULT WINAPI kvp_GetTrustLevel(IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kvp_get_Key(IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *key)
{
    return dt_dup_hstring(kvp_from_iface(iface)->key, key);
}

static HRESULT WINAPI kvp_get_Value(IKeyValuePair_HSTRING_IInspectable *iface, IInspectable **value)
{
    struct kvp_obj *impl = kvp_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->value;
    if (*value) IInspectable_AddRef(*value);
    return S_OK;
}

static const IKeyValuePair_HSTRING_IInspectableVtbl kvp_vtbl =
{
    kvp_QueryInterface,
    kvp_AddRef,
    kvp_Release,
    kvp_GetIids,
    kvp_GetRuntimeClassName,
    kvp_GetTrustLevel,
    kvp_get_Key,
    kvp_get_Value,
};

static HRESULT kvp_create(HSTRING key, IInspectable *value, IKeyValuePair_HSTRING_IInspectable **out)
{
    struct kvp_obj *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dt_dup_hstring(key, &impl->key);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->IKeyValuePair_HSTRING_IInspectable_iface.lpVtbl = &kvp_vtbl;
    impl->ref = 1;
    impl->value = value;
    if (value) IInspectable_AddRef(value);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IKeyValuePair_HSTRING_IInspectable_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IKeyValuePair_HSTRING_IInspectable_iface;
    return S_OK;
}

struct kvp_iterator
{
    IIterator_IKeyValuePair_HSTRING_IInspectable IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    struct kvp_entry *entries;
    UINT32 count;
    UINT32 index;
};

static inline struct kvp_iterator *kvp_iter_from_iface(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct kvp_iterator, IIterator_iface);
}

static HRESULT WINAPI kvp_iter_QueryInterface(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                              REFIID iid, void **out)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterator_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI kvp_iter_AddRef(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&kvp_iter_from_iface(iface)->ref);
}

static ULONG WINAPI kvp_iter_Release(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString(impl->entries[i].key);
            if (impl->entries[i].value) IInspectable_Release(impl->entries[i].value);
        }
        free(impl->entries);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI kvp_iter_GetIids(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                       ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IIterator_IKeyValuePair_HSTRING_IInspectable };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI kvp_iter_GetRuntimeClassName(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                                   HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Object>>", name);
}

static HRESULT WINAPI kvp_iter_GetTrustLevel(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                             TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kvp_iter_get_Current(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                           IKeyValuePair_HSTRING_IInspectable **value)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    return kvp_create(impl->entries[impl->index].key, impl->entries[impl->index].value, value);
}

static HRESULT WINAPI kvp_iter_get_HasCurrent(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                              boolean *value)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI kvp_iter_MoveNext(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                        boolean *value)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);

    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI kvp_iter_GetMany(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
                                       UINT32 capacity, IKeyValuePair_HSTRING_IInspectable **items,
                                       UINT32 *actual)
{
    struct kvp_iterator *impl = kvp_iter_from_iface(iface);
    UINT32 copied = 0;
    HRESULT hr;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;

    while (copied < capacity && impl->index < impl->count)
    {
        hr = kvp_create(impl->entries[impl->index].key, impl->entries[impl->index].value, &items[copied]);
        if (FAILED(hr))
        {
            while (copied--) IKeyValuePair_HSTRING_IInspectable_Release(items[copied]);
            return hr;
        }
        copied++;
        impl->index++;
    }
    *actual = copied;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_IInspectableVtbl kvp_iter_vtbl =
{
    kvp_iter_QueryInterface,
    kvp_iter_AddRef,
    kvp_iter_Release,
    kvp_iter_GetIids,
    kvp_iter_GetRuntimeClassName,
    kvp_iter_GetTrustLevel,
    kvp_iter_get_Current,
    kvp_iter_get_HasCurrent,
    kvp_iter_MoveNext,
    kvp_iter_GetMany,
};

static HRESULT kvp_iter_create(const struct kvp_entry *entries, UINT32 count,
                               IIterator_IKeyValuePair_HSTRING_IInspectable **out)
{
    struct kvp_iterator *impl;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IIterator_iface.lpVtbl = &kvp_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->entries = calloc(count, sizeof(*impl->entries));
        if (!impl->entries)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(entries[i].key, &impl->entries[i].key);
            if (FAILED(hr))
            {
                while (i--)
                {
                    WindowsDeleteString(impl->entries[i].key);
                    if (impl->entries[i].value) IInspectable_Release(impl->entries[i].value);
                }
                free(impl->entries);
                free(impl);
                return hr;
            }
            impl->entries[i].value = entries[i].value;
            if (entries[i].value) IInspectable_AddRef(entries[i].value);
        }
        impl->count = count;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IIterator_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IIterator_iface;
    return S_OK;
}

struct kvp_map_view
{
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct kvp_entry *entries;
    UINT32 count;
};

static inline struct kvp_map_view *kvp_mv_from_iface(IMapView_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct kvp_map_view, IMapView_iface);
}

static HRESULT kvp_mv_create(const struct kvp_entry *entries, UINT32 count,
                             IMapView_HSTRING_IInspectable **out);

static HRESULT WINAPI kvp_mv_QueryInterface(IMapView_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct kvp_map_view *impl = kvp_mv_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_IInspectable))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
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

static ULONG WINAPI kvp_mv_AddRef(IMapView_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&kvp_mv_from_iface(iface)->ref);
}

static ULONG WINAPI kvp_mv_Release(IMapView_HSTRING_IInspectable *iface)
{
    struct kvp_map_view *impl = kvp_mv_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString(impl->entries[i].key);
            if (impl->entries[i].value) IInspectable_Release(impl->entries[i].value);
        }
        free(impl->entries);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI kvp_mv_GetIids(IMapView_HSTRING_IInspectable *iface, ULONG *count, IID **iids)
{
    const IID list[2] =
    {
        IID_IMapView_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI kvp_mv_GetRuntimeClassName(IMapView_HSTRING_IInspectable *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IMapView`2<String, Object>", name);
}

static HRESULT WINAPI kvp_mv_GetTrustLevel(IMapView_HSTRING_IInspectable *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kvp_mv_Lookup(IMapView_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    struct kvp_map_view *impl = kvp_mv_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *value = impl->entries[i].value;
            if (*value) IInspectable_AddRef(*value);
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI kvp_mv_get_Size(IMapView_HSTRING_IInspectable *iface, unsigned int *size)
{
    if (!size) return E_INVALIDARG;
    *size = kvp_mv_from_iface(iface)->count;
    return S_OK;
}

static HRESULT WINAPI kvp_mv_HasKey(IMapView_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    struct kvp_map_view *impl = kvp_mv_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;

    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI kvp_mv_Split(IMapView_HSTRING_IInspectable *iface,
                                   IMapView_HSTRING_IInspectable **first,
                                   IMapView_HSTRING_IInspectable **second)
{
    struct kvp_map_view *impl = kvp_mv_from_iface(iface);
    UINT32 half;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    if (impl->count < 2) return S_OK;

    half = impl->count / 2;
    hr = kvp_mv_create(impl->entries, half, first);
    if (FAILED(hr)) return hr;
    hr = kvp_mv_create(impl->entries + half, impl->count - half, second);
    if (FAILED(hr))
    {
        IMapView_HSTRING_IInspectable_Release(*first);
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const IMapView_HSTRING_IInspectableVtbl kvp_mv_vtbl =
{
    kvp_mv_QueryInterface,
    kvp_mv_AddRef,
    kvp_mv_Release,
    kvp_mv_GetIids,
    kvp_mv_GetRuntimeClassName,
    kvp_mv_GetTrustLevel,
    kvp_mv_Lookup,
    kvp_mv_get_Size,
    kvp_mv_HasKey,
    kvp_mv_Split,
};

DEFINE_IINSPECTABLE_(kvp_mv_iter, IIterable_IKeyValuePair_HSTRING_IInspectable,
                     struct kvp_map_view, kvp_mv_iter_from_iface, IIterable_iface, &impl->IMapView_iface)

static HRESULT WINAPI kvp_mv_iter_First(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
                                        IIterator_IKeyValuePair_HSTRING_IInspectable **first)
{
    struct kvp_map_view *impl = kvp_mv_iter_from_iface(iface);
    return kvp_iter_create(impl->entries, impl->count, first);
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl kvp_mv_iter_vtbl =
{
    kvp_mv_iter_QueryInterface,
    kvp_mv_iter_AddRef,
    kvp_mv_iter_Release,
    kvp_mv_iter_GetIids,
    kvp_mv_iter_GetRuntimeClassName,
    kvp_mv_iter_GetTrustLevel,
    kvp_mv_iter_First,
};

static HRESULT kvp_mv_create(const struct kvp_entry *entries, UINT32 count,
                             IMapView_HSTRING_IInspectable **out)
{
    struct kvp_map_view *impl;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IMapView_iface.lpVtbl = &kvp_mv_vtbl;
    impl->IIterable_iface.lpVtbl = &kvp_mv_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->entries = calloc(count, sizeof(*impl->entries));
        if (!impl->entries)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(entries[i].key, &impl->entries[i].key);
            if (FAILED(hr))
            {
                while (i--)
                {
                    WindowsDeleteString(impl->entries[i].key);
                    if (impl->entries[i].value) IInspectable_Release(impl->entries[i].value);
                }
                free(impl->entries);
                free(impl);
                return hr;
            }
            impl->entries[i].value = entries[i].value;
            if (entries[i].value) IInspectable_AddRef(entries[i].value);
        }
        impl->count = count;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IMapView_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IMapView_iface;
    return S_OK;
}

/* =====================================================================
 * ResourceMap: IMap<HSTRING, RandomAccessStreamReference*> + IMapView
 * ===================================================================== */

struct res_entry
{
    HSTRING key;
    IRandomAccessStreamReference *value;
};

struct resource_map_view
{
    IMapView_HSTRING_RandomAccessStreamReference IMapView_iface;
    IUnknown *ftm;
    LONG ref;
    struct res_entry *entries;
    UINT32 count;
};

static inline struct resource_map_view *rmv_from_iface(IMapView_HSTRING_RandomAccessStreamReference *iface)
{
    return CONTAINING_RECORD(iface, struct resource_map_view, IMapView_iface);
}

static HRESULT resource_map_view_create(const struct res_entry *entries, UINT32 count,
                                        IMapView_HSTRING_RandomAccessStreamReference **out);

static HRESULT WINAPI rmv_QueryInterface(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                         REFIID iid, void **out)
{
    struct resource_map_view *impl = rmv_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_RandomAccessStreamReference))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rmv_AddRef(IMapView_HSTRING_RandomAccessStreamReference *iface)
{
    return InterlockedIncrement(&rmv_from_iface(iface)->ref);
}

static ULONG WINAPI rmv_Release(IMapView_HSTRING_RandomAccessStreamReference *iface)
{
    struct resource_map_view *impl = rmv_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString(impl->entries[i].key);
            if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
        }
        free(impl->entries);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rmv_GetIids(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                  ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IMapView_HSTRING_RandomAccessStreamReference };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI rmv_GetRuntimeClassName(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                              HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IMapView`2<String, Windows.Storage.Streams.RandomAccessStreamReference>", name);
}

static HRESULT WINAPI rmv_GetTrustLevel(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                        TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rmv_Lookup(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                 HSTRING key, IRandomAccessStreamReference **value)
{
    struct resource_map_view *impl = rmv_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *value = impl->entries[i].value;
            if (*value) IRandomAccessStreamReference_AddRef(*value);
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI rmv_get_Size(IMapView_HSTRING_RandomAccessStreamReference *iface, unsigned int *size)
{
    if (!size) return E_INVALIDARG;
    *size = rmv_from_iface(iface)->count;
    return S_OK;
}

static HRESULT WINAPI rmv_HasKey(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                 HSTRING key, boolean *found)
{
    struct resource_map_view *impl = rmv_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI rmv_Split(IMapView_HSTRING_RandomAccessStreamReference *iface,
                                IMapView_HSTRING_RandomAccessStreamReference **first,
                                IMapView_HSTRING_RandomAccessStreamReference **second)
{
    struct resource_map_view *impl = rmv_from_iface(iface);
    UINT32 half;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    if (impl->count < 2) return S_OK;

    half = impl->count / 2;
    hr = resource_map_view_create(impl->entries, half, first);
    if (FAILED(hr)) return hr;
    hr = resource_map_view_create(impl->entries + half, impl->count - half, second);
    if (FAILED(hr))
    {
        IMapView_HSTRING_RandomAccessStreamReference_Release(*first);
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const IMapView_HSTRING_RandomAccessStreamReferenceVtbl rmv_vtbl =
{
    rmv_QueryInterface,
    rmv_AddRef,
    rmv_Release,
    rmv_GetIids,
    rmv_GetRuntimeClassName,
    rmv_GetTrustLevel,
    rmv_Lookup,
    rmv_get_Size,
    rmv_HasKey,
    rmv_Split,
};

static HRESULT resource_map_view_create(const struct res_entry *entries, UINT32 count,
                                        IMapView_HSTRING_RandomAccessStreamReference **out)
{
    struct resource_map_view *impl;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IMapView_iface.lpVtbl = &rmv_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->entries = calloc(count, sizeof(*impl->entries));
        if (!impl->entries)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(entries[i].key, &impl->entries[i].key);
            if (FAILED(hr))
            {
                while (i--)
                {
                    WindowsDeleteString(impl->entries[i].key);
                    if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
                }
                free(impl->entries);
                free(impl);
                return hr;
            }
            impl->entries[i].value = entries[i].value;
            if (entries[i].value) IRandomAccessStreamReference_AddRef(entries[i].value);
        }
        impl->count = count;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IMapView_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IMapView_iface;
    return S_OK;
}

struct resource_map
{
    IMap_HSTRING_RandomAccessStreamReference IMap_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    struct res_entry *entries;
    UINT32 count;
    UINT32 capacity;
};

static inline struct resource_map *rm_from_iface(IMap_HSTRING_RandomAccessStreamReference *iface)
{
    return CONTAINING_RECORD(iface, struct resource_map, IMap_iface);
}

static HRESULT WINAPI rm_QueryInterface(IMap_HSTRING_RandomAccessStreamReference *iface,
                                        REFIID iid, void **out)
{
    struct resource_map *impl = rm_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMap_HSTRING_RandomAccessStreamReference))
    {
        *out = &impl->IMap_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rm_AddRef(IMap_HSTRING_RandomAccessStreamReference *iface)
{
    return InterlockedIncrement(&rm_from_iface(iface)->ref);
}

static ULONG WINAPI rm_Release(IMap_HSTRING_RandomAccessStreamReference *iface)
{
    struct resource_map *impl = rm_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
        {
            WindowsDeleteString(impl->entries[i].key);
            if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
        }
        free(impl->entries);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rm_GetIids(IMap_HSTRING_RandomAccessStreamReference *iface,
                                 ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IMap_HSTRING_RandomAccessStreamReference };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI rm_GetRuntimeClassName(IMap_HSTRING_RandomAccessStreamReference *iface,
                                             HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IMap`2<String, Windows.Storage.Streams.RandomAccessStreamReference>", name);
}

static HRESULT WINAPI rm_GetTrustLevel(IMap_HSTRING_RandomAccessStreamReference *iface,
                                       TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rm_Lookup(IMap_HSTRING_RandomAccessStreamReference *iface,
                                HSTRING key, IRandomAccessStreamReference **value)
{
    struct resource_map *impl = rm_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *value = impl->entries[i].value;
            if (*value) IRandomAccessStreamReference_AddRef(*value);
            ReleaseSRWLockShared(&impl->lock);
            return S_OK;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return E_BOUNDS;
}

static HRESULT WINAPI rm_get_Size(IMap_HSTRING_RandomAccessStreamReference *iface, unsigned int *size)
{
    struct resource_map *impl = rm_from_iface(iface);

    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI rm_HasKey(IMap_HSTRING_RandomAccessStreamReference *iface,
                                HSTRING key, boolean *found)
{
    struct resource_map *impl = rm_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI rm_GetView(IMap_HSTRING_RandomAccessStreamReference *iface,
                                 IMapView_HSTRING_RandomAccessStreamReference **view)
{
    struct resource_map *impl = rm_from_iface(iface);
    HRESULT hr;

    if (!view) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = resource_map_view_create(impl->entries, impl->count, view);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI rm_Insert(IMap_HSTRING_RandomAccessStreamReference *iface,
                                HSTRING key, IRandomAccessStreamReference *value, boolean *replaced)
{
    struct resource_map *impl = rm_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;
    HSTRING dup = NULL;
    HRESULT hr;

    if (!replaced) return E_INVALIDARG;
    *replaced = FALSE;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            if (value) IRandomAccessStreamReference_AddRef(value);
            if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
            impl->entries[i].value = value;
            *replaced = TRUE;
            ReleaseSRWLockExclusive(&impl->lock);
            return S_OK;
        }
    }

    hr = dt_dup_hstring(key, &dup);
    if (FAILED(hr))
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return hr;
    }

    if (impl->count == impl->capacity)
    {
        UINT32 new_cap = impl->capacity ? impl->capacity * 2 : 8;
        struct res_entry *new_arr = realloc(impl->entries, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            WindowsDeleteString(dup);
            ReleaseSRWLockExclusive(&impl->lock);
            return E_OUTOFMEMORY;
        }
        impl->entries = new_arr;
        impl->capacity = new_cap;
    }

    impl->entries[impl->count].key = dup;
    impl->entries[impl->count].value = value;
    if (value) IRandomAccessStreamReference_AddRef(value);
    impl->count++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI rm_Remove(IMap_HSTRING_RandomAccessStreamReference *iface, HSTRING key)
{
    struct resource_map *impl = rm_from_iface(iface);
    INT32 cmp = 0;
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[i].key, key, &cmp)) && cmp == 0)
        {
            WindowsDeleteString(impl->entries[i].key);
            if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
            if (i + 1 < impl->count)
                memmove(&impl->entries[i], &impl->entries[i + 1],
                        (impl->count - i - 1) * sizeof(*impl->entries));
            impl->count--;
            ReleaseSRWLockExclusive(&impl->lock);
            return S_OK;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    return E_BOUNDS;
}

static HRESULT WINAPI rm_Clear(IMap_HSTRING_RandomAccessStreamReference *iface)
{
    struct resource_map *impl = rm_from_iface(iface);
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        WindowsDeleteString(impl->entries[i].key);
        if (impl->entries[i].value) IRandomAccessStreamReference_Release(impl->entries[i].value);
    }
    impl->count = 0;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IMap_HSTRING_RandomAccessStreamReferenceVtbl rm_vtbl =
{
    rm_QueryInterface,
    rm_AddRef,
    rm_Release,
    rm_GetIids,
    rm_GetRuntimeClassName,
    rm_GetTrustLevel,
    rm_Lookup,
    rm_get_Size,
    rm_HasKey,
    rm_GetView,
    rm_Insert,
    rm_Remove,
    rm_Clear,
};

static HRESULT resource_map_create(IMap_HSTRING_RandomAccessStreamReference **out)
{
    struct resource_map *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IMap_iface.lpVtbl = &rm_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IMap_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IMap_iface;
    return S_OK;
}

/* =====================================================================
 * DataPackagePropertySet & DataPackagePropertySetView
 * ===================================================================== */

struct dp_property_set
{
    IDataPackagePropertySet IDataPackagePropertySet_iface;
    IDataPackagePropertySet2 IDataPackagePropertySet2_iface;
    IDataPackagePropertySet3 IDataPackagePropertySet3_iface;
    IDataPackagePropertySet4 IDataPackagePropertySet4_iface;
    IMap_HSTRING_IInspectable IMap_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;

    HSTRING title;
    HSTRING description;
    IRandomAccessStreamReference *thumbnail;
    IVector_HSTRING *file_types;
    HSTRING app_name;
    IUriRuntimeClass *app_listing_uri;
    IUriRuntimeClass *content_src_weblink;
    IUriRuntimeClass *content_src_applink;
    HSTRING package_family_name;
    IRandomAccessStreamReference *square30x30_logo;
    Color logo_bg_color;
    HSTRING enterprise_id;
    HSTRING user_activity_json;

    struct kvp_entry *custom;
    UINT32 custom_count;
    UINT32 custom_cap;
};

static inline struct dp_property_set *dpps_from_iface(IDataPackagePropertySet *iface)
{
    return CONTAINING_RECORD(iface, struct dp_property_set, IDataPackagePropertySet_iface);
}

static HRESULT WINAPI dpps_QueryInterface(IDataPackagePropertySet *iface, REFIID iid, void **out)
{
    struct dp_property_set *impl = dpps_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataPackagePropertySet))
    {
        *out = &impl->IDataPackagePropertySet_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySet2))
    {
        *out = &impl->IDataPackagePropertySet2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySet3))
    {
        *out = &impl->IDataPackagePropertySet3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySet4))
    {
        *out = &impl->IDataPackagePropertySet4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMap_HSTRING_IInspectable))
    {
        *out = &impl->IMap_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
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

static ULONG WINAPI dpps_AddRef(IDataPackagePropertySet *iface)
{
    return InterlockedIncrement(&dpps_from_iface(iface)->ref);
}

static ULONG WINAPI dpps_Release(IDataPackagePropertySet *iface)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        WindowsDeleteString(impl->title);
        WindowsDeleteString(impl->description);
        if (impl->thumbnail) IRandomAccessStreamReference_Release(impl->thumbnail);
        if (impl->file_types) IVector_HSTRING_Release(impl->file_types);
        WindowsDeleteString(impl->app_name);
        if (impl->app_listing_uri) IUriRuntimeClass_Release(impl->app_listing_uri);
        if (impl->content_src_weblink) IUriRuntimeClass_Release(impl->content_src_weblink);
        if (impl->content_src_applink) IUriRuntimeClass_Release(impl->content_src_applink);
        WindowsDeleteString(impl->package_family_name);
        if (impl->square30x30_logo) IRandomAccessStreamReference_Release(impl->square30x30_logo);
        WindowsDeleteString(impl->enterprise_id);
        WindowsDeleteString(impl->user_activity_json);
        for (i = 0; i < impl->custom_count; i++)
        {
            WindowsDeleteString(impl->custom[i].key);
            if (impl->custom[i].value) IInspectable_Release(impl->custom[i].value);
        }
        free(impl->custom);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dpps_GetIids(IDataPackagePropertySet *iface, ULONG *count, IID **iids)
{
    const IID list[6] =
    {
        IID_IDataPackagePropertySet,
        IID_IDataPackagePropertySet2,
        IID_IDataPackagePropertySet3,
        IID_IDataPackagePropertySet4,
        IID_IMap_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dpps_GetRuntimeClassName(IDataPackagePropertySet *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackagePropertySet, name);
}

static HRESULT WINAPI dpps_GetTrustLevel(IDataPackagePropertySet *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT dpps_get_str(struct dp_property_set *impl, HSTRING *field, HSTRING *out)
{
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = dt_dup_hstring(*field, out);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT dpps_put_str(struct dp_property_set *impl, HSTRING *field, HSTRING val)
{
    HSTRING dup = NULL;
    HRESULT hr = dt_dup_hstring(val, &dup);
    if (FAILED(hr)) return hr;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(*field);
    *field = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_get_Title(IDataPackagePropertySet *iface, HSTRING *value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_get_str(impl, &impl->title, value);
}

static HRESULT WINAPI dpps_put_Title(IDataPackagePropertySet *iface, HSTRING value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_put_str(impl, &impl->title, value);
}

static HRESULT WINAPI dpps_get_Description(IDataPackagePropertySet *iface, HSTRING *value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_get_str(impl, &impl->description, value);
}

static HRESULT WINAPI dpps_put_Description(IDataPackagePropertySet *iface, HSTRING value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_put_str(impl, &impl->description, value);
}

static HRESULT WINAPI dpps_get_Thumbnail(IDataPackagePropertySet *iface, IRandomAccessStreamReference **value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->thumbnail;
    if (*value) IRandomAccessStreamReference_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_put_Thumbnail(IDataPackagePropertySet *iface, IRandomAccessStreamReference *value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    IRandomAccessStreamReference *old;
    if (value) IRandomAccessStreamReference_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->thumbnail;
    impl->thumbnail = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IRandomAccessStreamReference_Release(old);
    return S_OK;
}

static HRESULT WINAPI dpps_get_FileTypes(IDataPackagePropertySet *iface, IVector_HSTRING **value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->file_types;
    if (*value) IVector_HSTRING_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dpps_get_ApplicationName(IDataPackagePropertySet *iface, HSTRING *value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_get_str(impl, &impl->app_name, value);
}

static HRESULT WINAPI dpps_put_ApplicationName(IDataPackagePropertySet *iface, HSTRING value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    return dpps_put_str(impl, &impl->app_name, value);
}

static HRESULT WINAPI dpps_get_ApplicationListingUri(IDataPackagePropertySet *iface, IUriRuntimeClass **value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->app_listing_uri;
    if (*value) IUriRuntimeClass_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_put_ApplicationListingUri(IDataPackagePropertySet *iface, IUriRuntimeClass *value)
{
    struct dp_property_set *impl = dpps_from_iface(iface);
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->app_listing_uri;
    impl->app_listing_uri = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUriRuntimeClass_Release(old);
    return S_OK;
}

static const IDataPackagePropertySetVtbl dpps_vtbl =
{
    dpps_QueryInterface,
    dpps_AddRef,
    dpps_Release,
    dpps_GetIids,
    dpps_GetRuntimeClassName,
    dpps_GetTrustLevel,
    dpps_get_Title,
    dpps_put_Title,
    dpps_get_Description,
    dpps_put_Description,
    dpps_get_Thumbnail,
    dpps_put_Thumbnail,
    dpps_get_FileTypes,
    dpps_get_ApplicationName,
    dpps_put_ApplicationName,
    dpps_get_ApplicationListingUri,
    dpps_put_ApplicationListingUri,
};

DEFINE_IINSPECTABLE(dpps2, IDataPackagePropertySet2, struct dp_property_set, IDataPackagePropertySet_iface)

static HRESULT WINAPI dpps2_get_ContentSourceWebLink(IDataPackagePropertySet2 *iface, IUriRuntimeClass **value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->content_src_weblink;
    if (*value) IUriRuntimeClass_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps2_put_ContentSourceWebLink(IDataPackagePropertySet2 *iface, IUriRuntimeClass *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->content_src_weblink;
    impl->content_src_weblink = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUriRuntimeClass_Release(old);
    return S_OK;
}

static HRESULT WINAPI dpps2_get_ContentSourceApplicationLink(IDataPackagePropertySet2 *iface, IUriRuntimeClass **value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->content_src_applink;
    if (*value) IUriRuntimeClass_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps2_put_ContentSourceApplicationLink(IDataPackagePropertySet2 *iface, IUriRuntimeClass *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    IUriRuntimeClass *old;
    if (value) IUriRuntimeClass_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->content_src_applink;
    impl->content_src_applink = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUriRuntimeClass_Release(old);
    return S_OK;
}

static HRESULT WINAPI dpps2_get_PackageFamilyName(IDataPackagePropertySet2 *iface, HSTRING *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    return dpps_get_str(impl, &impl->package_family_name, value);
}

static HRESULT WINAPI dpps2_put_PackageFamilyName(IDataPackagePropertySet2 *iface, HSTRING value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    return dpps_put_str(impl, &impl->package_family_name, value);
}

static HRESULT WINAPI dpps2_get_Square30x30Logo(IDataPackagePropertySet2 *iface, IRandomAccessStreamReference **value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->square30x30_logo;
    if (*value) IRandomAccessStreamReference_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps2_put_Square30x30Logo(IDataPackagePropertySet2 *iface, IRandomAccessStreamReference *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    IRandomAccessStreamReference *old;
    if (value) IRandomAccessStreamReference_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->square30x30_logo;
    impl->square30x30_logo = value;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IRandomAccessStreamReference_Release(old);
    return S_OK;
}

static HRESULT WINAPI dpps2_get_LogoBackgroundColor(IDataPackagePropertySet2 *iface, Color *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->logo_bg_color;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps2_put_LogoBackgroundColor(IDataPackagePropertySet2 *iface, Color value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet2(iface);
    AcquireSRWLockExclusive(&impl->lock);
    impl->logo_bg_color = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IDataPackagePropertySet2Vtbl dpps2_vtbl =
{
    dpps2_QueryInterface,
    dpps2_AddRef,
    dpps2_Release,
    dpps2_GetIids,
    dpps2_GetRuntimeClassName,
    dpps2_GetTrustLevel,
    dpps2_get_ContentSourceWebLink,
    dpps2_put_ContentSourceWebLink,
    dpps2_get_ContentSourceApplicationLink,
    dpps2_put_ContentSourceApplicationLink,
    dpps2_get_PackageFamilyName,
    dpps2_put_PackageFamilyName,
    dpps2_get_Square30x30Logo,
    dpps2_put_Square30x30Logo,
    dpps2_get_LogoBackgroundColor,
    dpps2_put_LogoBackgroundColor,
};

DEFINE_IINSPECTABLE(dpps3, IDataPackagePropertySet3, struct dp_property_set, IDataPackagePropertySet_iface)

static HRESULT WINAPI dpps3_get_EnterpriseId(IDataPackagePropertySet3 *iface, HSTRING *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet3(iface);
    return dpps_get_str(impl, &impl->enterprise_id, value);
}

static HRESULT WINAPI dpps3_put_EnterpriseId(IDataPackagePropertySet3 *iface, HSTRING value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet3(iface);
    return dpps_put_str(impl, &impl->enterprise_id, value);
}

static const IDataPackagePropertySet3Vtbl dpps3_vtbl =
{
    dpps3_QueryInterface,
    dpps3_AddRef,
    dpps3_Release,
    dpps3_GetIids,
    dpps3_GetRuntimeClassName,
    dpps3_GetTrustLevel,
    dpps3_get_EnterpriseId,
    dpps3_put_EnterpriseId,
};

DEFINE_IINSPECTABLE(dpps4, IDataPackagePropertySet4, struct dp_property_set, IDataPackagePropertySet_iface)

static HRESULT WINAPI dpps4_get_ContentSourceUserActivityJson(IDataPackagePropertySet4 *iface, HSTRING *value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet4(iface);
    return dpps_get_str(impl, &impl->user_activity_json, value);
}

static HRESULT WINAPI dpps4_put_ContentSourceUserActivityJson(IDataPackagePropertySet4 *iface, HSTRING value)
{
    struct dp_property_set *impl = impl_from_IDataPackagePropertySet4(iface);
    return dpps_put_str(impl, &impl->user_activity_json, value);
}

static const IDataPackagePropertySet4Vtbl dpps4_vtbl =
{
    dpps4_QueryInterface,
    dpps4_AddRef,
    dpps4_Release,
    dpps4_GetIids,
    dpps4_GetRuntimeClassName,
    dpps4_GetTrustLevel,
    dpps4_get_ContentSourceUserActivityJson,
    dpps4_put_ContentSourceUserActivityJson,
};

DEFINE_IINSPECTABLE_(dpps_map, IMap_HSTRING_IInspectable, struct dp_property_set,
                     dpps_from_map, IMap_iface, &impl->IDataPackagePropertySet_iface)

static HRESULT WINAPI dpps_map_Lookup(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            *value = impl->custom[i].value;
            if (*value) IInspectable_AddRef(*value);
            ReleaseSRWLockShared(&impl->lock);
            return S_OK;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return E_BOUNDS;
}

static HRESULT WINAPI dpps_map_get_Size(IMap_HSTRING_IInspectable *iface, unsigned int *size)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->custom_count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_map_HasKey(IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_map_GetView(IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    HRESULT hr;

    if (!view) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = kvp_mv_create(impl->custom, impl->custom_count, view);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI dpps_map_Insert(IMap_HSTRING_IInspectable *iface, HSTRING key,
                                      IInspectable *value, boolean *replaced)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    INT32 cmp = 0;
    UINT32 i;
    HSTRING dup = NULL;
    HRESULT hr;

    if (!replaced) return E_INVALIDARG;
    *replaced = FALSE;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            if (value) IInspectable_AddRef(value);
            if (impl->custom[i].value) IInspectable_Release(impl->custom[i].value);
            impl->custom[i].value = value;
            *replaced = TRUE;
            ReleaseSRWLockExclusive(&impl->lock);
            return S_OK;
        }
    }

    hr = dt_dup_hstring(key, &dup);
    if (FAILED(hr))
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return hr;
    }

    if (impl->custom_count == impl->custom_cap)
    {
        UINT32 new_cap = impl->custom_cap ? impl->custom_cap * 2 : 8;
        struct kvp_entry *new_arr = realloc(impl->custom, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            WindowsDeleteString(dup);
            ReleaseSRWLockExclusive(&impl->lock);
            return E_OUTOFMEMORY;
        }
        impl->custom = new_arr;
        impl->custom_cap = new_cap;
    }

    impl->custom[impl->custom_count].key = dup;
    impl->custom[impl->custom_count].value = value;
    if (value) IInspectable_AddRef(value);
    impl->custom_count++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dpps_map_Remove(IMap_HSTRING_IInspectable *iface, HSTRING key)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    INT32 cmp = 0;
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            WindowsDeleteString(impl->custom[i].key);
            if (impl->custom[i].value) IInspectable_Release(impl->custom[i].value);
            if (i + 1 < impl->custom_count)
                memmove(&impl->custom[i], &impl->custom[i + 1],
                        (impl->custom_count - i - 1) * sizeof(*impl->custom));
            impl->custom_count--;
            ReleaseSRWLockExclusive(&impl->lock);
            return S_OK;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    return E_BOUNDS;
}

static HRESULT WINAPI dpps_map_Clear(IMap_HSTRING_IInspectable *iface)
{
    struct dp_property_set *impl = dpps_from_map(iface);
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->custom_count; i++)
    {
        WindowsDeleteString(impl->custom[i].key);
        if (impl->custom[i].value) IInspectable_Release(impl->custom[i].value);
    }
    impl->custom_count = 0;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IMap_HSTRING_IInspectableVtbl dpps_map_vtbl =
{
    dpps_map_QueryInterface,
    dpps_map_AddRef,
    dpps_map_Release,
    dpps_map_GetIids,
    dpps_map_GetRuntimeClassName,
    dpps_map_GetTrustLevel,
    dpps_map_Lookup,
    dpps_map_get_Size,
    dpps_map_HasKey,
    dpps_map_GetView,
    dpps_map_Insert,
    dpps_map_Remove,
    dpps_map_Clear,
};

DEFINE_IINSPECTABLE_(dpps_iter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct dp_property_set,
                     dpps_from_iter, IIterable_iface, &impl->IDataPackagePropertySet_iface)

static HRESULT WINAPI dpps_iter_First(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
                                      IIterator_IKeyValuePair_HSTRING_IInspectable **first)
{
    struct dp_property_set *impl = dpps_from_iter(iface);
    HRESULT hr;

    AcquireSRWLockShared(&impl->lock);
    hr = kvp_iter_create(impl->custom, impl->custom_count, first);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl dpps_iter_vtbl =
{
    dpps_iter_QueryInterface,
    dpps_iter_AddRef,
    dpps_iter_Release,
    dpps_iter_GetIids,
    dpps_iter_GetRuntimeClassName,
    dpps_iter_GetTrustLevel,
    dpps_iter_First,
};

static HRESULT dp_property_set_create(struct dp_property_set **out)
{
    struct dp_property_set *impl;
    HRESULT hr;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dt_create_hstring_vector(&impl->file_types);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->IDataPackagePropertySet_iface.lpVtbl = &dpps_vtbl;
    impl->IDataPackagePropertySet2_iface.lpVtbl = &dpps2_vtbl;
    impl->IDataPackagePropertySet3_iface.lpVtbl = &dpps3_vtbl;
    impl->IDataPackagePropertySet4_iface.lpVtbl = &dpps4_vtbl;
    impl->IMap_iface.lpVtbl = &dpps_map_vtbl;
    impl->IIterable_iface.lpVtbl = &dpps_iter_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IDataPackagePropertySet_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = impl;
    return S_OK;
}

/* DataPackagePropertySetView */

struct dp_property_set_view
{
    IDataPackagePropertySetView IDataPackagePropertySetView_iface;
    IDataPackagePropertySetView2 IDataPackagePropertySetView2_iface;
    IDataPackagePropertySetView3 IDataPackagePropertySetView3_iface;
    IDataPackagePropertySetView4 IDataPackagePropertySetView4_iface;
    IDataPackagePropertySetView5 IDataPackagePropertySetView5_iface;
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;

    HSTRING title;
    HSTRING description;
    IRandomAccessStreamReference *thumbnail;
    IVectorView_HSTRING *file_types;
    HSTRING app_name;
    IUriRuntimeClass *app_listing_uri;
    IUriRuntimeClass *content_src_weblink;
    IUriRuntimeClass *content_src_applink;
    HSTRING package_family_name;
    IRandomAccessStreamReference *square30x30_logo;
    Color logo_bg_color;
    HSTRING enterprise_id;
    HSTRING user_activity_json;
    boolean is_from_roaming;

    struct kvp_entry *custom;
    UINT32 custom_count;
};

static inline struct dp_property_set_view *dppsv_from_iface(IDataPackagePropertySetView *iface)
{
    return CONTAINING_RECORD(iface, struct dp_property_set_view, IDataPackagePropertySetView_iface);
}

static HRESULT WINAPI dppsv_QueryInterface(IDataPackagePropertySetView *iface, REFIID iid, void **out)
{
    struct dp_property_set_view *impl = dppsv_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataPackagePropertySetView))
    {
        *out = &impl->IDataPackagePropertySetView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySetView2))
    {
        *out = &impl->IDataPackagePropertySetView2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySetView3))
    {
        *out = &impl->IDataPackagePropertySetView3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySetView4))
    {
        *out = &impl->IDataPackagePropertySetView4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackagePropertySetView5))
    {
        *out = &impl->IDataPackagePropertySetView5_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMapView_HSTRING_IInspectable))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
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

static ULONG WINAPI dppsv_AddRef(IDataPackagePropertySetView *iface)
{
    return InterlockedIncrement(&dppsv_from_iface(iface)->ref);
}

static ULONG WINAPI dppsv_Release(IDataPackagePropertySetView *iface)
{
    struct dp_property_set_view *impl = dppsv_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        WindowsDeleteString(impl->title);
        WindowsDeleteString(impl->description);
        if (impl->thumbnail) IRandomAccessStreamReference_Release(impl->thumbnail);
        if (impl->file_types) IVectorView_HSTRING_Release(impl->file_types);
        WindowsDeleteString(impl->app_name);
        if (impl->app_listing_uri) IUriRuntimeClass_Release(impl->app_listing_uri);
        if (impl->content_src_weblink) IUriRuntimeClass_Release(impl->content_src_weblink);
        if (impl->content_src_applink) IUriRuntimeClass_Release(impl->content_src_applink);
        WindowsDeleteString(impl->package_family_name);
        if (impl->square30x30_logo) IRandomAccessStreamReference_Release(impl->square30x30_logo);
        WindowsDeleteString(impl->enterprise_id);
        WindowsDeleteString(impl->user_activity_json);
        for (i = 0; i < impl->custom_count; i++)
        {
            WindowsDeleteString(impl->custom[i].key);
            if (impl->custom[i].value) IInspectable_Release(impl->custom[i].value);
        }
        free(impl->custom);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dppsv_GetIids(IDataPackagePropertySetView *iface, ULONG *count, IID **iids)
{
    const IID list[7] =
    {
        IID_IDataPackagePropertySetView,
        IID_IDataPackagePropertySetView2,
        IID_IDataPackagePropertySetView3,
        IID_IDataPackagePropertySetView4,
        IID_IDataPackagePropertySetView5,
        IID_IMapView_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dppsv_GetRuntimeClassName(IDataPackagePropertySetView *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackagePropertySetView, name);
}

static HRESULT WINAPI dppsv_GetTrustLevel(IDataPackagePropertySetView *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dppsv_get_Title(IDataPackagePropertySetView *iface, HSTRING *value)
{
    return dt_dup_hstring(dppsv_from_iface(iface)->title, value);
}

static HRESULT WINAPI dppsv_get_Description(IDataPackagePropertySetView *iface, HSTRING *value)
{
    return dt_dup_hstring(dppsv_from_iface(iface)->description, value);
}

static HRESULT WINAPI dppsv_get_Thumbnail(IDataPackagePropertySetView *iface, IRandomAccessStreamReference **value)
{
    struct dp_property_set_view *impl = dppsv_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->thumbnail;
    if (*value) IRandomAccessStreamReference_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dppsv_get_FileTypes(IDataPackagePropertySetView *iface, IVectorView_HSTRING **value)
{
    struct dp_property_set_view *impl = dppsv_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->file_types;
    if (*value) IVectorView_HSTRING_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dppsv_get_ApplicationName(IDataPackagePropertySetView *iface, HSTRING *value)
{
    return dt_dup_hstring(dppsv_from_iface(iface)->app_name, value);
}

static HRESULT WINAPI dppsv_get_ApplicationListingUri(IDataPackagePropertySetView *iface, IUriRuntimeClass **value)
{
    struct dp_property_set_view *impl = dppsv_from_iface(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->app_listing_uri;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}

static const IDataPackagePropertySetViewVtbl dppsv_vtbl =
{
    dppsv_QueryInterface,
    dppsv_AddRef,
    dppsv_Release,
    dppsv_GetIids,
    dppsv_GetRuntimeClassName,
    dppsv_GetTrustLevel,
    dppsv_get_Title,
    dppsv_get_Description,
    dppsv_get_Thumbnail,
    dppsv_get_FileTypes,
    dppsv_get_ApplicationName,
    dppsv_get_ApplicationListingUri,
};

DEFINE_IINSPECTABLE(dppsv2, IDataPackagePropertySetView2, struct dp_property_set_view, IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv2_get_PackageFamilyName(IDataPackagePropertySetView2 *iface, HSTRING *value)
{
    return dt_dup_hstring(impl_from_IDataPackagePropertySetView2(iface)->package_family_name, value);
}

static HRESULT WINAPI dppsv2_get_ContentSourceWebLink(IDataPackagePropertySetView2 *iface, IUriRuntimeClass **value)
{
    struct dp_property_set_view *impl = impl_from_IDataPackagePropertySetView2(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->content_src_weblink;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dppsv2_get_ContentSourceApplicationLink(IDataPackagePropertySetView2 *iface, IUriRuntimeClass **value)
{
    struct dp_property_set_view *impl = impl_from_IDataPackagePropertySetView2(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->content_src_applink;
    if (*value) IUriRuntimeClass_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dppsv2_get_Square30x30Logo(IDataPackagePropertySetView2 *iface, IRandomAccessStreamReference **value)
{
    struct dp_property_set_view *impl = impl_from_IDataPackagePropertySetView2(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->square30x30_logo;
    if (*value) IRandomAccessStreamReference_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dppsv2_get_LogoBackgroundColor(IDataPackagePropertySetView2 *iface, Color *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_IDataPackagePropertySetView2(iface)->logo_bg_color;
    return S_OK;
}

static const IDataPackagePropertySetView2Vtbl dppsv2_vtbl =
{
    dppsv2_QueryInterface,
    dppsv2_AddRef,
    dppsv2_Release,
    dppsv2_GetIids,
    dppsv2_GetRuntimeClassName,
    dppsv2_GetTrustLevel,
    dppsv2_get_PackageFamilyName,
    dppsv2_get_ContentSourceWebLink,
    dppsv2_get_ContentSourceApplicationLink,
    dppsv2_get_Square30x30Logo,
    dppsv2_get_LogoBackgroundColor,
};

DEFINE_IINSPECTABLE(dppsv3, IDataPackagePropertySetView3, struct dp_property_set_view, IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv3_get_EnterpriseId(IDataPackagePropertySetView3 *iface, HSTRING *value)
{
    return dt_dup_hstring(impl_from_IDataPackagePropertySetView3(iface)->enterprise_id, value);
}

static const IDataPackagePropertySetView3Vtbl dppsv3_vtbl =
{
    dppsv3_QueryInterface,
    dppsv3_AddRef,
    dppsv3_Release,
    dppsv3_GetIids,
    dppsv3_GetRuntimeClassName,
    dppsv3_GetTrustLevel,
    dppsv3_get_EnterpriseId,
};

DEFINE_IINSPECTABLE(dppsv4, IDataPackagePropertySetView4, struct dp_property_set_view, IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv4_get_ContentSourceUserActivityJson(IDataPackagePropertySetView4 *iface, HSTRING *value)
{
    return dt_dup_hstring(impl_from_IDataPackagePropertySetView4(iface)->user_activity_json, value);
}

static const IDataPackagePropertySetView4Vtbl dppsv4_vtbl =
{
    dppsv4_QueryInterface,
    dppsv4_AddRef,
    dppsv4_Release,
    dppsv4_GetIids,
    dppsv4_GetRuntimeClassName,
    dppsv4_GetTrustLevel,
    dppsv4_get_ContentSourceUserActivityJson,
};

DEFINE_IINSPECTABLE(dppsv5, IDataPackagePropertySetView5, struct dp_property_set_view, IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv5_get_IsFromRoamingClipboard(IDataPackagePropertySetView5 *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_IDataPackagePropertySetView5(iface)->is_from_roaming;
    return S_OK;
}

static const IDataPackagePropertySetView5Vtbl dppsv5_vtbl =
{
    dppsv5_QueryInterface,
    dppsv5_AddRef,
    dppsv5_Release,
    dppsv5_GetIids,
    dppsv5_GetRuntimeClassName,
    dppsv5_GetTrustLevel,
    dppsv5_get_IsFromRoamingClipboard,
};

DEFINE_IINSPECTABLE_(dppsv_mv, IMapView_HSTRING_IInspectable, struct dp_property_set_view,
                     dppsv_from_mv, IMapView_iface, &impl->IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv_mv_Lookup(IMapView_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    struct dp_property_set_view *impl = dppsv_from_mv(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            *value = impl->custom[i].value;
            if (*value) IInspectable_AddRef(*value);
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT WINAPI dppsv_mv_get_Size(IMapView_HSTRING_IInspectable *iface, unsigned int *size)
{
    if (!size) return E_INVALIDARG;
    *size = dppsv_from_mv(iface)->custom_count;
    return S_OK;
}

static HRESULT WINAPI dppsv_mv_HasKey(IMapView_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    struct dp_property_set_view *impl = dppsv_from_mv(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    for (i = 0; i < impl->custom_count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->custom[i].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI dppsv_mv_Split(IMapView_HSTRING_IInspectable *iface,
                                     IMapView_HSTRING_IInspectable **first,
                                     IMapView_HSTRING_IInspectable **second)
{
    struct dp_property_set_view *impl = dppsv_from_mv(iface);
    UINT32 half;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    if (impl->custom_count < 2) return S_OK;

    half = impl->custom_count / 2;
    hr = kvp_mv_create(impl->custom, half, first);
    if (FAILED(hr)) return hr;
    hr = kvp_mv_create(impl->custom + half, impl->custom_count - half, second);
    if (FAILED(hr))
    {
        IMapView_HSTRING_IInspectable_Release(*first);
        *first = NULL;
        return hr;
    }
    return S_OK;
}

static const IMapView_HSTRING_IInspectableVtbl dppsv_mv_vtbl =
{
    dppsv_mv_QueryInterface,
    dppsv_mv_AddRef,
    dppsv_mv_Release,
    dppsv_mv_GetIids,
    dppsv_mv_GetRuntimeClassName,
    dppsv_mv_GetTrustLevel,
    dppsv_mv_Lookup,
    dppsv_mv_get_Size,
    dppsv_mv_HasKey,
    dppsv_mv_Split,
};

DEFINE_IINSPECTABLE_(dppsv_iter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct dp_property_set_view,
                     dppsv_from_iter, IIterable_iface, &impl->IDataPackagePropertySetView_iface)

static HRESULT WINAPI dppsv_iter_First(IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
                                       IIterator_IKeyValuePair_HSTRING_IInspectable **first)
{
    struct dp_property_set_view *impl = dppsv_from_iter(iface);
    return kvp_iter_create(impl->custom, impl->custom_count, first);
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl dppsv_iter_vtbl =
{
    dppsv_iter_QueryInterface,
    dppsv_iter_AddRef,
    dppsv_iter_Release,
    dppsv_iter_GetIids,
    dppsv_iter_GetRuntimeClassName,
    dppsv_iter_GetTrustLevel,
    dppsv_iter_First,
};

static HRESULT dp_property_set_create_view(struct dp_property_set *src, IDataPackagePropertySetView **out)
{
    struct dp_property_set_view *view;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    view = calloc(1, sizeof(*view));
    if (!view) return E_OUTOFMEMORY;

    view->IDataPackagePropertySetView_iface.lpVtbl = &dppsv_vtbl;
    view->IDataPackagePropertySetView2_iface.lpVtbl = &dppsv2_vtbl;
    view->IDataPackagePropertySetView3_iface.lpVtbl = &dppsv3_vtbl;
    view->IDataPackagePropertySetView4_iface.lpVtbl = &dppsv4_vtbl;
    view->IDataPackagePropertySetView5_iface.lpVtbl = &dppsv5_vtbl;
    view->IMapView_iface.lpVtbl = &dppsv_mv_vtbl;
    view->IIterable_iface.lpVtbl = &dppsv_iter_vtbl;
    view->ref = 1;

    AcquireSRWLockShared(&src->lock);
    dt_dup_hstring(src->title, &view->title);
    dt_dup_hstring(src->description, &view->description);
    view->thumbnail = src->thumbnail;
    if (view->thumbnail) IRandomAccessStreamReference_AddRef(view->thumbnail);
    if (src->file_types) IVector_HSTRING_GetView(src->file_types, &view->file_types);
    dt_dup_hstring(src->app_name, &view->app_name);
    view->app_listing_uri = src->app_listing_uri;
    if (view->app_listing_uri) IUriRuntimeClass_AddRef(view->app_listing_uri);
    view->content_src_weblink = src->content_src_weblink;
    if (view->content_src_weblink) IUriRuntimeClass_AddRef(view->content_src_weblink);
    view->content_src_applink = src->content_src_applink;
    if (view->content_src_applink) IUriRuntimeClass_AddRef(view->content_src_applink);
    dt_dup_hstring(src->package_family_name, &view->package_family_name);
    view->square30x30_logo = src->square30x30_logo;
    if (view->square30x30_logo) IRandomAccessStreamReference_AddRef(view->square30x30_logo);
    view->logo_bg_color = src->logo_bg_color;
    dt_dup_hstring(src->enterprise_id, &view->enterprise_id);
    dt_dup_hstring(src->user_activity_json, &view->user_activity_json);
    view->is_from_roaming = FALSE;

    if (src->custom_count)
    {
        view->custom = calloc(src->custom_count, sizeof(*view->custom));
        if (!view->custom)
        {
            hr = E_OUTOFMEMORY;
        }
        else
        {
            for (i = 0; i < src->custom_count; i++)
            {
                dt_dup_hstring(src->custom[i].key, &view->custom[i].key);
                view->custom[i].value = src->custom[i].value;
                if (view->custom[i].value) IInspectable_AddRef(view->custom[i].value);
            }
            view->custom_count = src->custom_count;
        }
    }
    ReleaseSRWLockShared(&src->lock);

    InterlockedIncrement(&dt_module_ref);
    if (FAILED(hr))
    {
        IDataPackagePropertySetView_Release(&view->IDataPackagePropertySetView_iface);
        return hr;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&view->IDataPackagePropertySetView_iface, &view->ftm);
    *out = &view->IDataPackagePropertySetView_iface;
    return S_OK;
}

/* =====================================================================
 * DataProviderDeferral & DataProviderRequest
 * ===================================================================== */

struct dp_provider_deferral
{
    IDataProviderDeferral IDataProviderDeferral_iface;
    IUnknown *ftm;
    LONG ref;
    HANDLE event;
};

static inline struct dp_provider_deferral *dpd_from_iface(IDataProviderDeferral *iface)
{
    return CONTAINING_RECORD(iface, struct dp_provider_deferral, IDataProviderDeferral_iface);
}

static HRESULT WINAPI dpd_QueryInterface(IDataProviderDeferral *iface, REFIID iid, void **out)
{
    struct dp_provider_deferral *impl = dpd_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataProviderDeferral))
    {
        *out = &impl->IDataProviderDeferral_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dpd_AddRef(IDataProviderDeferral *iface)
{
    return InterlockedIncrement(&dpd_from_iface(iface)->ref);
}

static ULONG WINAPI dpd_Release(IDataProviderDeferral *iface)
{
    struct dp_provider_deferral *impl = dpd_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->event) CloseHandle(impl->event);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dpd_GetIids(IDataProviderDeferral *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IDataProviderDeferral };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dpd_GetRuntimeClassName(IDataProviderDeferral *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataProviderDeferral, name);
}

static HRESULT WINAPI dpd_GetTrustLevel(IDataProviderDeferral *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dpd_Complete(IDataProviderDeferral *iface)
{
    struct dp_provider_deferral *impl = dpd_from_iface(iface);
    if (impl->event) SetEvent(impl->event);
    return S_OK;
}

static const IDataProviderDeferralVtbl dpd_vtbl =
{
    dpd_QueryInterface,
    dpd_AddRef,
    dpd_Release,
    dpd_GetIids,
    dpd_GetRuntimeClassName,
    dpd_GetTrustLevel,
    dpd_Complete,
};

struct dp_provider_request
{
    IDataProviderRequest IDataProviderRequest_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING format_id;
    DateTime deadline;
    IInspectable *data;
    BOOL data_set;
    BOOL has_deferral;
    HANDLE deferral_event;
};

static inline struct dp_provider_request *dpr_from_iface(IDataProviderRequest *iface)
{
    return CONTAINING_RECORD(iface, struct dp_provider_request, IDataProviderRequest_iface);
}

static HRESULT WINAPI dpr_QueryInterface(IDataProviderRequest *iface, REFIID iid, void **out)
{
    struct dp_provider_request *impl = dpr_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataProviderRequest))
    {
        *out = &impl->IDataProviderRequest_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dpr_AddRef(IDataProviderRequest *iface)
{
    return InterlockedIncrement(&dpr_from_iface(iface)->ref);
}

static ULONG WINAPI dpr_Release(IDataProviderRequest *iface)
{
    struct dp_provider_request *impl = dpr_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->format_id);
        if (impl->data) IInspectable_Release(impl->data);
        if (impl->deferral_event) CloseHandle(impl->deferral_event);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dpr_GetIids(IDataProviderRequest *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IDataProviderRequest };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dpr_GetRuntimeClassName(IDataProviderRequest *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataProviderRequest, name);
}

static HRESULT WINAPI dpr_GetTrustLevel(IDataProviderRequest *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dpr_get_FormatId(IDataProviderRequest *iface, HSTRING *value)
{
    return dt_dup_hstring(dpr_from_iface(iface)->format_id, value);
}

static HRESULT WINAPI dpr_get_Deadline(IDataProviderRequest *iface, DateTime *value)
{
    if (!value) return E_INVALIDARG;
    *value = dpr_from_iface(iface)->deadline;
    return S_OK;
}

static HRESULT WINAPI dpr_GetDeferral(IDataProviderRequest *iface, IDataProviderDeferral **value)
{
    struct dp_provider_request *impl = dpr_from_iface(iface);
    struct dp_provider_deferral *def;
    HANDLE dup_evt = NULL;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->deferral_event)
        impl->deferral_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    impl->has_deferral = TRUE;
    if (impl->deferral_event)
        DuplicateHandle(GetCurrentProcess(), impl->deferral_event,
                        GetCurrentProcess(), &dup_evt, 0, FALSE, DUPLICATE_SAME_ACCESS);
    ReleaseSRWLockExclusive(&impl->lock);

    def = calloc(1, sizeof(*def));
    if (!def)
    {
        if (dup_evt) CloseHandle(dup_evt);
        return E_OUTOFMEMORY;
    }

    def->IDataProviderDeferral_iface.lpVtbl = &dpd_vtbl;
    def->ref = 1;
    def->event = dup_evt;
    CoCreateFreeThreadedMarshaler((IUnknown *)&def->IDataProviderDeferral_iface, &def->ftm);
    InterlockedIncrement(&dt_module_ref);
    *value = &def->IDataProviderDeferral_iface;
    return S_OK;
}

static HRESULT WINAPI dpr_SetData(IDataProviderRequest *iface, IInspectable *value)
{
    struct dp_provider_request *impl = dpr_from_iface(iface);
    IInspectable *old;

    if (value) IInspectable_AddRef(value);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->data;
    impl->data = value;
    impl->data_set = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IInspectable_Release(old);
    return S_OK;
}

static const IDataProviderRequestVtbl dpr_vtbl =
{
    dpr_QueryInterface,
    dpr_AddRef,
    dpr_Release,
    dpr_GetIids,
    dpr_GetRuntimeClassName,
    dpr_GetTrustLevel,
    dpr_get_FormatId,
    dpr_get_Deadline,
    dpr_GetDeferral,
    dpr_SetData,
};

static HRESULT invoke_data_provider(HSTRING format_id, IDataProviderHandler *handler, IInspectable **out_data)
{
    struct dp_provider_request *req;
    FILETIME ft;
    ULARGE_INTEGER uli;
    HRESULT hr;

    if (!out_data) return E_INVALIDARG;
    *out_data = NULL;
    if (!handler) return E_INVALIDARG;

    req = calloc(1, sizeof(*req));
    if (!req) return E_OUTOFMEMORY;

    hr = dt_dup_hstring(format_id, &req->format_id);
    if (FAILED(hr))
    {
        free(req);
        return hr;
    }

    GetSystemTimeAsFileTime(&ft);
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    req->deadline.UniversalTime = (INT64)(uli.QuadPart + 50000000ULL); /* +5s */

    req->IDataProviderRequest_iface.lpVtbl = &dpr_vtbl;
    req->ref = 1;
    InitializeSRWLock(&req->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&req->IDataProviderRequest_iface, &req->ftm);
    InterlockedIncrement(&dt_module_ref);

    hr = IDataProviderHandler_Invoke(handler, &req->IDataProviderRequest_iface);

    if (SUCCEEDED(hr) && req->has_deferral && req->deferral_event)
        WaitForSingleObject(req->deferral_event, 2000);

    AcquireSRWLockShared(&req->lock);
    if (req->data_set && req->data)
    {
        *out_data = req->data;
        IInspectable_AddRef(*out_data);
        hr = S_OK;
    }
    else if (SUCCEEDED(hr))
    {
        hr = DV_E_FORMATETC;
    }
    ReleaseSRWLockShared(&req->lock);

    IDataProviderRequest_Release(&req->IDataProviderRequest_iface);
    return hr;
}

/* =====================================================================
 * OperationCompletedEventArgs
 * ===================================================================== */

struct op_completed_args
{
    IOperationCompletedEventArgs IOperationCompletedEventArgs_iface;
    IOperationCompletedEventArgs2 IOperationCompletedEventArgs2_iface;
    IUnknown *ftm;
    LONG ref;
    DataPackageOperation operation;
    HSTRING accepted_format_id;
};

static inline struct op_completed_args *oca_from_iface(IOperationCompletedEventArgs *iface)
{
    return CONTAINING_RECORD(iface, struct op_completed_args, IOperationCompletedEventArgs_iface);
}

static HRESULT WINAPI oca_QueryInterface(IOperationCompletedEventArgs *iface, REFIID iid, void **out)
{
    struct op_completed_args *impl = oca_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IOperationCompletedEventArgs))
    {
        *out = &impl->IOperationCompletedEventArgs_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IOperationCompletedEventArgs2))
    {
        *out = &impl->IOperationCompletedEventArgs2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI oca_AddRef(IOperationCompletedEventArgs *iface)
{
    return InterlockedIncrement(&oca_from_iface(iface)->ref);
}

static ULONG WINAPI oca_Release(IOperationCompletedEventArgs *iface)
{
    struct op_completed_args *impl = oca_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->accepted_format_id);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI oca_GetIids(IOperationCompletedEventArgs *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IOperationCompletedEventArgs, IID_IOperationCompletedEventArgs2 };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI oca_GetRuntimeClassName(IOperationCompletedEventArgs *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_OperationCompletedEventArgs, name);
}

static HRESULT WINAPI oca_GetTrustLevel(IOperationCompletedEventArgs *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI oca_get_Operation(IOperationCompletedEventArgs *iface, DataPackageOperation *value)
{
    if (!value) return E_INVALIDARG;
    *value = oca_from_iface(iface)->operation;
    return S_OK;
}

static const IOperationCompletedEventArgsVtbl oca_vtbl =
{
    oca_QueryInterface,
    oca_AddRef,
    oca_Release,
    oca_GetIids,
    oca_GetRuntimeClassName,
    oca_GetTrustLevel,
    oca_get_Operation,
};

DEFINE_IINSPECTABLE(oca2, IOperationCompletedEventArgs2, struct op_completed_args, IOperationCompletedEventArgs_iface)

static HRESULT WINAPI oca2_get_AcceptedFormatId(IOperationCompletedEventArgs2 *iface, HSTRING *value)
{
    return dt_dup_hstring(impl_from_IOperationCompletedEventArgs2(iface)->accepted_format_id, value);
}

static const IOperationCompletedEventArgs2Vtbl oca2_vtbl =
{
    oca2_QueryInterface,
    oca2_AddRef,
    oca2_Release,
    oca2_GetIids,
    oca2_GetRuntimeClassName,
    oca2_GetTrustLevel,
    oca2_get_AcceptedFormatId,
};

static HRESULT op_completed_args_create(DataPackageOperation op, HSTRING accepted_fmt,
                                        IOperationCompletedEventArgs **out)
{
    struct op_completed_args *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dt_dup_hstring(accepted_fmt, &impl->accepted_format_id);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->IOperationCompletedEventArgs_iface.lpVtbl = &oca_vtbl;
    impl->IOperationCompletedEventArgs2_iface.lpVtbl = &oca2_vtbl;
    impl->ref = 1;
    impl->operation = op;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IOperationCompletedEventArgs_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IOperationCompletedEventArgs_iface;
    return S_OK;
}

/* =====================================================================
 * DataPackage Entry & Event Storage
 * ===================================================================== */

enum dp_entry_kind
{
    DP_ENTRY_INSPECTABLE = 0,
    DP_ENTRY_STRING,
    DP_ENTRY_URI,
    DP_ENTRY_BITMAP,
    DP_ENTRY_STORAGE_ITEMS,
    DP_ENTRY_PROVIDER,
};

struct dp_format_entry
{
    HSTRING format_id;
    enum dp_entry_kind kind;
    union
    {
        IInspectable *obj;
        HSTRING str;
        IUriRuntimeClass *uri;
        IRandomAccessStreamReference *bitmap;
        struct
        {
            IStorageItem **items;
            UINT32 count;
        } storage;
        IDataProviderHandler *provider;
    } u;
};

struct dp_event_slot
{
    INT64 token;
    IUnknown *handler;
};

struct dp_event_list
{
    struct dp_event_slot *slots;
    UINT32 count;
    UINT32 cap;
};

static void dp_entry_clear(struct dp_format_entry *e)
{
    UINT32 i;

    WindowsDeleteString(e->format_id);
    e->format_id = NULL;

    switch (e->kind)
    {
    case DP_ENTRY_INSPECTABLE:
        if (e->u.obj) IInspectable_Release(e->u.obj);
        break;
    case DP_ENTRY_STRING:
        WindowsDeleteString(e->u.str);
        break;
    case DP_ENTRY_URI:
        if (e->u.uri) IUriRuntimeClass_Release(e->u.uri);
        break;
    case DP_ENTRY_BITMAP:
        if (e->u.bitmap) IRandomAccessStreamReference_Release(e->u.bitmap);
        break;
    case DP_ENTRY_STORAGE_ITEMS:
        for (i = 0; i < e->u.storage.count; i++)
            if (e->u.storage.items[i]) IStorageItem_Release(e->u.storage.items[i]);
        free(e->u.storage.items);
        break;
    case DP_ENTRY_PROVIDER:
        if (e->u.provider) IDataProviderHandler_Release(e->u.provider);
        break;
    }
    memset(&e->u, 0, sizeof(e->u));
}

static HRESULT dp_entry_clone(const struct dp_format_entry *src, struct dp_format_entry *dst)
{
    UINT32 i;
    HRESULT hr;

    memset(dst, 0, sizeof(*dst));
    hr = dt_dup_hstring(src->format_id, &dst->format_id);
    if (FAILED(hr)) return hr;

    dst->kind = src->kind;
    switch (src->kind)
    {
    case DP_ENTRY_INSPECTABLE:
        dst->u.obj = src->u.obj;
        if (dst->u.obj) IInspectable_AddRef(dst->u.obj);
        break;
    case DP_ENTRY_STRING:
        hr = dt_dup_hstring(src->u.str, &dst->u.str);
        if (FAILED(hr))
        {
            WindowsDeleteString(dst->format_id);
            return hr;
        }
        break;
    case DP_ENTRY_URI:
        dst->u.uri = src->u.uri;
        if (dst->u.uri) IUriRuntimeClass_AddRef(dst->u.uri);
        break;
    case DP_ENTRY_BITMAP:
        dst->u.bitmap = src->u.bitmap;
        if (dst->u.bitmap) IRandomAccessStreamReference_AddRef(dst->u.bitmap);
        break;
    case DP_ENTRY_STORAGE_ITEMS:
        if (src->u.storage.count)
        {
            dst->u.storage.items = calloc(src->u.storage.count, sizeof(IStorageItem *));
            if (!dst->u.storage.items)
            {
                WindowsDeleteString(dst->format_id);
                return E_OUTOFMEMORY;
            }
            for (i = 0; i < src->u.storage.count; i++)
            {
                dst->u.storage.items[i] = src->u.storage.items[i];
                if (dst->u.storage.items[i]) IStorageItem_AddRef(dst->u.storage.items[i]);
            }
            dst->u.storage.count = src->u.storage.count;
        }
        break;
    case DP_ENTRY_PROVIDER:
        dst->u.provider = src->u.provider;
        if (dst->u.provider) IDataProviderHandler_AddRef(dst->u.provider);
        break;
    }
    return S_OK;
}

static BOOL format_id_equals(HSTRING a, HSTRING b)
{
    const WCHAR *sa = a ? WindowsGetStringRawBuffer(a, NULL) : L"";
    const WCHAR *sb = b ? WindowsGetStringRawBuffer(b, NULL) : L"";
    return _wcsicmp(sa, sb) == 0;
}

static BOOL format_id_equals_wstr(HSTRING a, const WCHAR *wstr)
{
    const WCHAR *sa = a ? WindowsGetStringRawBuffer(a, NULL) : L"";
    return _wcsicmp(sa, wstr ? wstr : L"") == 0;
}

static HRESULT event_list_add(struct dp_event_list *list, IUnknown *handler, EventRegistrationToken *token)
{
    if (!handler || !token) return E_INVALIDARG;
    if (list->count == list->cap)
    {
        UINT32 new_cap = list->cap ? list->cap * 2 : 4;
        struct dp_event_slot *new_slots = realloc(list->slots, new_cap * sizeof(*new_slots));
        if (!new_slots) return E_OUTOFMEMORY;
        list->slots = new_slots;
        list->cap = new_cap;
    }
    token->value = InterlockedIncrement64(&dp_next_event_token);
    IUnknown_AddRef(handler);
    list->slots[list->count].token = token->value;
    list->slots[list->count].handler = handler;
    list->count++;
    return S_OK;
}

static void event_list_remove(struct dp_event_list *list, EventRegistrationToken token)
{
    UINT32 i;
    for (i = 0; i < list->count; i++)
    {
        if (list->slots[i].token == token.value)
        {
            if (list->slots[i].handler) IUnknown_Release(list->slots[i].handler);
            if (i + 1 < list->count)
                memmove(&list->slots[i], &list->slots[i + 1],
                        (list->count - i - 1) * sizeof(*list->slots));
            list->count--;
            return;
        }
    }
}

static void event_list_free(struct dp_event_list *list)
{
    UINT32 i;
    for (i = 0; i < list->count; i++)
        if (list->slots[i].handler) IUnknown_Release(list->slots[i].handler);
    free(list->slots);
    list->slots = NULL;
    list->count = 0;
    list->cap = 0;
}

/* =====================================================================
 * DataPackage & DataPackageView
 * ===================================================================== */

struct data_package
{
    IDataPackage IDataPackage_iface;
    IDataPackage2 IDataPackage2_iface;
    IDataPackage3 IDataPackage3_iface;
    IDataPackage4 IDataPackage4_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;

    DataPackageOperation requested_op;
    struct dp_property_set *properties;
    IMap_HSTRING_RandomAccessStreamReference *resource_map;

    struct dp_format_entry *entries;
    UINT32 entry_count;
    UINT32 entry_cap;

    struct dp_event_list op_completed_events;
    struct dp_event_list destroyed_events;
    struct dp_event_list share_completed_events;
    struct dp_event_list share_canceled_events;
};

struct data_package_view
{
    IDataPackageView IDataPackageView_iface;
    IDataPackageView2 IDataPackageView2_iface;
    IDataPackageView3 IDataPackageView3_iface;
    IDataPackageView4 IDataPackageView4_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;

    struct data_package *source_pkg;
    DataPackageOperation requested_op;
    IDataPackagePropertySetView *properties;
    IMapView_HSTRING_RandomAccessStreamReference *resource_map;
    HSTRING accepted_format_id;

    struct dp_format_entry *entries;
    UINT32 entry_count;
};

static inline struct data_package *dp_from_iface(IDataPackage *iface)
{
    return CONTAINING_RECORD(iface, struct data_package, IDataPackage_iface);
}

static inline struct data_package_view *dpv_from_iface(IDataPackageView *iface)
{
    return CONTAINING_RECORD(iface, struct data_package_view, IDataPackageView_iface);
}

static void dp_fire_operation_completed(struct data_package *pkg, DataPackageOperation op,
                                        HSTRING accepted_fmt)
{
    IOperationCompletedEventArgs *args = NULL;
    IUnknown **handlers = NULL;
    UINT32 count = 0, i;

    if (!pkg) return;

    AcquireSRWLockShared(&pkg->lock);
    count = pkg->op_completed_events.count;
    if (count)
    {
        handlers = calloc(count, sizeof(IUnknown *));
        if (handlers)
        {
            for (i = 0; i < count; i++)
            {
                handlers[i] = pkg->op_completed_events.slots[i].handler;
                IUnknown_AddRef(handlers[i]);
            }
        }
    }
    ReleaseSRWLockShared(&pkg->lock);

    if (!handlers || !count)
    {
        free(handlers);
        return;
    }

    if (SUCCEEDED(op_completed_args_create(op, accepted_fmt, &args)))
    {
        for (i = 0; i < count; i++)
        {
            ITypedEventHandler_DataPackage_OperationCompletedEventArgs *h =
                (ITypedEventHandler_DataPackage_OperationCompletedEventArgs *)handlers[i];
            ITypedEventHandler_DataPackage_OperationCompletedEventArgs_Invoke(
                h, &pkg->IDataPackage_iface, args);
        }
        IOperationCompletedEventArgs_Release(args);
    }

    for (i = 0; i < count; i++)
        IUnknown_Release(handlers[i]);
    free(handlers);
}

static const IDataPackageVtbl dp_vtbl;

void dt_data_package_notify_destroyed(IDataPackage *iface)
{
    struct data_package *pkg;
    IUnknown **handlers = NULL;
    UINT32 count = 0, i;

    if (!iface || iface->lpVtbl != &dp_vtbl) return;
    pkg = dp_from_iface(iface);

    AcquireSRWLockShared(&pkg->lock);
    count = pkg->destroyed_events.count;
    if (count)
    {
        handlers = calloc(count, sizeof(IUnknown *));
        if (handlers)
        {
            for (i = 0; i < count; i++)
            {
                handlers[i] = pkg->destroyed_events.slots[i].handler;
                IUnknown_AddRef(handlers[i]);
            }
        }
    }
    ReleaseSRWLockShared(&pkg->lock);

    if (!handlers || !count)
    {
        free(handlers);
        return;
    }

    for (i = 0; i < count; i++)
    {
        ITypedEventHandler_DataPackage_IInspectable *h =
            (ITypedEventHandler_DataPackage_IInspectable *)handlers[i];
        ITypedEventHandler_DataPackage_IInspectable_Invoke(h, iface, NULL);
        IUnknown_Release(handlers[i]);
    }
    free(handlers);
}

/* ----- DataPackageView methods ----- */

static HRESULT WINAPI dpv_QueryInterface(IDataPackageView *iface, REFIID iid, void **out)
{
    struct data_package_view *impl = dpv_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataPackageView))
    {
        *out = &impl->IDataPackageView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackageView2))
    {
        *out = &impl->IDataPackageView2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackageView3))
    {
        *out = &impl->IDataPackageView3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackageView4))
    {
        *out = &impl->IDataPackageView4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dpv_AddRef(IDataPackageView *iface)
{
    return InterlockedIncrement(&dpv_from_iface(iface)->ref);
}

static ULONG WINAPI dpv_Release(IDataPackageView *iface)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        if (impl->source_pkg) IDataPackage_Release(&impl->source_pkg->IDataPackage_iface);
        if (impl->properties) IDataPackagePropertySetView_Release(impl->properties);
        if (impl->resource_map) IMapView_HSTRING_RandomAccessStreamReference_Release(impl->resource_map);
        WindowsDeleteString(impl->accepted_format_id);
        for (i = 0; i < impl->entry_count; i++)
            dp_entry_clear(&impl->entries[i]);
        free(impl->entries);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dpv_GetIids(IDataPackageView *iface, ULONG *count, IID **iids)
{
    const IID list[4] =
    {
        IID_IDataPackageView,
        IID_IDataPackageView2,
        IID_IDataPackageView3,
        IID_IDataPackageView4,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dpv_GetRuntimeClassName(IDataPackageView *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackageView, name);
}

static HRESULT WINAPI dpv_GetTrustLevel(IDataPackageView *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dpv_get_Properties(IDataPackageView *iface, IDataPackagePropertySetView **value)
{
    struct data_package_view *impl = dpv_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->properties;
    if (*value) IDataPackagePropertySetView_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dpv_get_RequestedOperation(IDataPackageView *iface, DataPackageOperation *value)
{
    if (!value) return E_INVALIDARG;
    *value = dpv_from_iface(iface)->requested_op;
    return S_OK;
}

static HRESULT WINAPI dpv_ReportOperationCompleted(IDataPackageView *iface, DataPackageOperation value)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING accepted = NULL;

    AcquireSRWLockShared(&impl->lock);
    dt_dup_hstring(impl->accepted_format_id, &accepted);
    ReleaseSRWLockShared(&impl->lock);

    if (impl->source_pkg)
        dp_fire_operation_completed(impl->source_pkg, value, accepted);

    WindowsDeleteString(accepted);
    return S_OK;
}

static HRESULT WINAPI dpv_get_AvailableFormats(IDataPackageView *iface, IVectorView_HSTRING **format_ids)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING *fmts = NULL;
    UINT32 i;
    HRESULT hr;

    if (!format_ids) return E_INVALIDARG;
    *format_ids = NULL;

    AcquireSRWLockShared(&impl->lock);
    if (impl->entry_count)
    {
        fmts = calloc(impl->entry_count, sizeof(HSTRING));
        if (!fmts)
        {
            ReleaseSRWLockShared(&impl->lock);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < impl->entry_count; i++)
            fmts[i] = impl->entries[i].format_id;
    }
    hr = dt_create_hstring_vector_view(fmts, impl->entry_count, format_ids);
    ReleaseSRWLockShared(&impl->lock);
    free(fmts);
    return hr;
}

static HRESULT WINAPI dpv_Contains(IDataPackageView *iface, HSTRING format_id, boolean *value)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = FALSE;
    if (!format_id || WindowsIsStringEmpty(format_id)) return S_OK;

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals(impl->entries[i].format_id, format_id))
        {
            *value = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT dpv_resolve_entry_obj(struct data_package_view *impl, HSTRING format_id,
                                     IInspectable **out_obj)
{
    UINT32 i;
    IDataProviderHandler *provider = NULL;
    HSTRING fmt_dup = NULL;
    HRESULT hr = DV_E_FORMATETC;

    *out_obj = NULL;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals(impl->entries[i].format_id, format_id))
        {
            struct dp_format_entry *e = &impl->entries[i];
            switch (e->kind)
            {
            case DP_ENTRY_INSPECTABLE:
                *out_obj = e->u.obj;
                if (*out_obj) IInspectable_AddRef(*out_obj);
                hr = S_OK;
                break;
            case DP_ENTRY_STRING:
                hr = dt_box_hstring(e->u.str, out_obj);
                break;
            case DP_ENTRY_URI:
                if (e->u.uri)
                    hr = IUriRuntimeClass_QueryInterface(e->u.uri, &IID_IInspectable, (void **)out_obj);
                else
                    hr = S_OK;
                break;
            case DP_ENTRY_BITMAP:
                if (e->u.bitmap)
                    hr = IRandomAccessStreamReference_QueryInterface(e->u.bitmap, &IID_IInspectable, (void **)out_obj);
                else
                    hr = S_OK;
                break;
            case DP_ENTRY_STORAGE_ITEMS:
            {
                IVectorView_IStorageItem *vv = NULL;
                hr = dt_create_storage_item_vector_view(e->u.storage.items, e->u.storage.count, &vv);
                if (SUCCEEDED(hr))
                {
                    hr = IVectorView_IStorageItem_QueryInterface(vv, &IID_IInspectable, (void **)out_obj);
                    IVectorView_IStorageItem_Release(vv);
                }
                break;
            }
            case DP_ENTRY_PROVIDER:
                provider = e->u.provider;
                if (provider) IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
                break;
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, out_obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
    }
    return hr;
}

static HRESULT dpv_resolve_entry_string(struct data_package_view *impl, const WCHAR *fmt_wstr,
                                        HSTRING fmt_hstr, HSTRING *out_str)
{
    UINT32 i;
    IDataProviderHandler *provider = NULL;
    IInspectable *obj = NULL;
    HSTRING fmt_dup = NULL;
    HRESULT hr = DV_E_FORMATETC;

    *out_str = NULL;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        BOOL match = fmt_hstr ? format_id_equals(impl->entries[i].format_id, fmt_hstr)
                              : format_id_equals_wstr(impl->entries[i].format_id, fmt_wstr);
        if (match)
        {
            struct dp_format_entry *e = &impl->entries[i];
            if (e->kind == DP_ENTRY_STRING)
            {
                hr = dt_dup_hstring(e->u.str, out_str);
            }
            else if (e->kind == DP_ENTRY_INSPECTABLE)
            {
                obj = e->u.obj;
                if (obj) IInspectable_AddRef(obj);
            }
            else if (e->kind == DP_ENTRY_PROVIDER)
            {
                provider = e->u.provider;
                if (provider) IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, &obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
    }
    if (obj)
    {
        hr = dt_unbox_hstring(obj, out_str);
        IInspectable_Release(obj);
    }
    return hr;
}

static HRESULT dpv_resolve_entry_uri(struct data_package_view *impl, const WCHAR *fmt_wstr,
                                     IUriRuntimeClass **out_uri)
{
    UINT32 i;
    IDataProviderHandler *provider = NULL;
    IInspectable *obj = NULL;
    HSTRING fmt_dup = NULL;
    HRESULT hr = DV_E_FORMATETC;

    *out_uri = NULL;
    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals_wstr(impl->entries[i].format_id, fmt_wstr))
        {
            struct dp_format_entry *e = &impl->entries[i];
            if (e->kind == DP_ENTRY_URI)
            {
                *out_uri = e->u.uri;
                if (*out_uri) IUriRuntimeClass_AddRef(*out_uri);
                hr = S_OK;
            }
            else if (e->kind == DP_ENTRY_INSPECTABLE)
            {
                obj = e->u.obj;
                if (obj) IInspectable_AddRef(obj);
            }
            else if (e->kind == DP_ENTRY_PROVIDER)
            {
                provider = e->u.provider;
                if (provider) IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, &obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
    }
    if (obj)
    {
        hr = IInspectable_QueryInterface(obj, &IID_IUriRuntimeClass, (void **)out_uri);
        IInspectable_Release(obj);
    }
    return hr;
}

static HRESULT WINAPI dpv_GetDataAsync(IDataPackageView *iface, HSTRING format_id,
                                       IAsyncOperation_IInspectable **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    IInspectable *obj = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!format_id || WindowsIsStringEmpty(format_id)) return E_INVALIDARG;

    hr = dpv_resolve_entry_obj(impl, format_id, &obj);
    op_hr = dt_create_async_op_inspectable(hr, obj, operation);
    if (obj) IInspectable_Release(obj);
    return op_hr;
}

static HRESULT WINAPI dpv_GetTextAsync(IDataPackageView *iface, IAsyncOperation_HSTRING **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING val = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_string(impl, DT_FMT_TEXT, NULL, &val);
    op_hr = dt_create_async_op_hstring(hr, val, operation);
    WindowsDeleteString(val);
    return op_hr;
}

static HRESULT WINAPI dpv_GetCustomTextAsync(IDataPackageView *iface, HSTRING format_id,
                                             IAsyncOperation_HSTRING **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING val = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!format_id || WindowsIsStringEmpty(format_id)) return E_INVALIDARG;

    hr = dpv_resolve_entry_string(impl, NULL, format_id, &val);
    op_hr = dt_create_async_op_hstring(hr, val, operation);
    WindowsDeleteString(val);
    return op_hr;
}

static HRESULT WINAPI dpv_GetUriAsync(IDataPackageView *iface, IAsyncOperation_Uri **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    IUriRuntimeClass *uri = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_uri(impl, DT_FMT_URI, &uri);
    if (FAILED(hr))
        hr = dpv_resolve_entry_uri(impl, DT_FMT_WEBLINK, &uri);
    if (FAILED(hr))
        hr = dpv_resolve_entry_uri(impl, DT_FMT_APPLINK, &uri);

    op_hr = dt_create_async_op_uri(hr, uri, operation);
    if (uri) IUriRuntimeClass_Release(uri);
    return op_hr;
}

static HRESULT WINAPI dpv_GetHtmlFormatAsync(IDataPackageView *iface, IAsyncOperation_HSTRING **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING val = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_string(impl, DT_FMT_HTML, NULL, &val);
    op_hr = dt_create_async_op_hstring(hr, val, operation);
    WindowsDeleteString(val);
    return op_hr;
}

static HRESULT WINAPI dpv_GetResourceMapAsync(IDataPackageView *iface,
                                              IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    return dt_create_async_op_resource_map(S_OK, impl->resource_map, operation);
}

static HRESULT WINAPI dpv_GetRtfAsync(IDataPackageView *iface, IAsyncOperation_HSTRING **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    HSTRING val = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_string(impl, DT_FMT_RTF, NULL, &val);
    op_hr = dt_create_async_op_hstring(hr, val, operation);
    WindowsDeleteString(val);
    return op_hr;
}

static HRESULT WINAPI dpv_GetBitmapAsync(IDataPackageView *iface,
                                         IAsyncOperation_RandomAccessStreamReference **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    IRandomAccessStreamReference *bmp = NULL;
    IDataProviderHandler *provider = NULL;
    IInspectable *obj = NULL;
    HSTRING fmt_dup = NULL;
    UINT32 i;
    HRESULT hr = DV_E_FORMATETC, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals_wstr(impl->entries[i].format_id, DT_FMT_BITMAP))
        {
            struct dp_format_entry *e = &impl->entries[i];
            if (e->kind == DP_ENTRY_BITMAP)
            {
                bmp = e->u.bitmap;
                if (bmp) IRandomAccessStreamReference_AddRef(bmp);
                hr = S_OK;
            }
            else if (e->kind == DP_ENTRY_INSPECTABLE)
            {
                obj = e->u.obj;
                if (obj) IInspectable_AddRef(obj);
            }
            else if (e->kind == DP_ENTRY_PROVIDER)
            {
                provider = e->u.provider;
                if (provider) IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, &obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
    }
    if (obj)
    {
        hr = IInspectable_QueryInterface(obj, &IID_IRandomAccessStreamReference, (void **)&bmp);
        IInspectable_Release(obj);
    }

    op_hr = dt_create_async_op_stream_ref(hr, bmp, operation);
    if (bmp) IRandomAccessStreamReference_Release(bmp);
    return op_hr;
}

static HRESULT WINAPI dpv_GetStorageItemsAsync(IDataPackageView *iface,
                                               IAsyncOperation_IVectorView_IStorageItem **operation)
{
    struct data_package_view *impl = dpv_from_iface(iface);
    IVectorView_IStorageItem *vv = NULL;
    IDataProviderHandler *provider = NULL;
    IInspectable *obj = NULL;
    HSTRING fmt_dup = NULL;
    UINT32 i;
    HRESULT hr = DV_E_FORMATETC, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals_wstr(impl->entries[i].format_id, DT_FMT_STORAGE_ITEMS))
        {
            struct dp_format_entry *e = &impl->entries[i];
            if (e->kind == DP_ENTRY_STORAGE_ITEMS)
            {
                hr = dt_create_storage_item_vector_view(e->u.storage.items, e->u.storage.count, &vv);
            }
            else if (e->kind == DP_ENTRY_INSPECTABLE)
            {
                obj = e->u.obj;
                if (obj) IInspectable_AddRef(obj);
            }
            else if (e->kind == DP_ENTRY_PROVIDER)
            {
                provider = e->u.provider;
                if (provider) IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, &obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
    }
    if (obj)
    {
        hr = IInspectable_QueryInterface(obj, &IID_IVectorView_IStorageItem, (void **)&vv);
        IInspectable_Release(obj);
    }

    op_hr = dt_create_async_op_storage_items(hr, vv, operation);
    if (vv) IVectorView_IStorageItem_Release(vv);
    return op_hr;
}

static const IDataPackageViewVtbl dpv_vtbl =
{
    dpv_QueryInterface,
    dpv_AddRef,
    dpv_Release,
    dpv_GetIids,
    dpv_GetRuntimeClassName,
    dpv_GetTrustLevel,
    dpv_get_Properties,
    dpv_get_RequestedOperation,
    dpv_ReportOperationCompleted,
    dpv_get_AvailableFormats,
    dpv_Contains,
    dpv_GetDataAsync,
    dpv_GetTextAsync,
    dpv_GetCustomTextAsync,
    dpv_GetUriAsync,
    dpv_GetHtmlFormatAsync,
    dpv_GetResourceMapAsync,
    dpv_GetRtfAsync,
    dpv_GetBitmapAsync,
    dpv_GetStorageItemsAsync,
};

DEFINE_IINSPECTABLE(dpv2, IDataPackageView2, struct data_package_view, IDataPackageView_iface)

static HRESULT WINAPI dpv2_GetApplicationLinkAsync(IDataPackageView2 *iface, IAsyncOperation_Uri **operation)
{
    struct data_package_view *impl = impl_from_IDataPackageView2(iface);
    IUriRuntimeClass *uri = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_uri(impl, DT_FMT_APPLINK, &uri);
    op_hr = dt_create_async_op_uri(hr, uri, operation);
    if (uri) IUriRuntimeClass_Release(uri);
    return op_hr;
}

static HRESULT WINAPI dpv2_GetWebLinkAsync(IDataPackageView2 *iface, IAsyncOperation_Uri **operation)
{
    struct data_package_view *impl = impl_from_IDataPackageView2(iface);
    IUriRuntimeClass *uri = NULL;
    HRESULT hr, op_hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    hr = dpv_resolve_entry_uri(impl, DT_FMT_WEBLINK, &uri);
    op_hr = dt_create_async_op_uri(hr, uri, operation);
    if (uri) IUriRuntimeClass_Release(uri);
    return op_hr;
}

static const IDataPackageView2Vtbl dpv2_vtbl =
{
    dpv2_QueryInterface,
    dpv2_AddRef,
    dpv2_Release,
    dpv2_GetIids,
    dpv2_GetRuntimeClassName,
    dpv2_GetTrustLevel,
    dpv2_GetApplicationLinkAsync,
    dpv2_GetWebLinkAsync,
};

DEFINE_IINSPECTABLE(dpv3, IDataPackageView3, struct data_package_view, IDataPackageView_iface)

static HRESULT WINAPI dpv3_RequestAccessAsync(IDataPackageView3 *iface,
                                              IAsyncOperation_ProtectionPolicyEvaluationResult **operation)
{
    return dt_create_async_op_protection_policy(S_OK, ProtectionPolicyEvaluationResult_Allowed, operation);
}

static HRESULT WINAPI dpv3_RequestAccessWithEnterpriseIdAsync(IDataPackageView3 *iface,
                                                              HSTRING enterprise_id,
                                                              IAsyncOperation_ProtectionPolicyEvaluationResult **operation)
{
    return dt_create_async_op_protection_policy(S_OK, ProtectionPolicyEvaluationResult_Allowed, operation);
}

static HRESULT WINAPI dpv3_UnlockAndAssumeEnterpriseIdentity(IDataPackageView3 *iface,
                                                             ProtectionPolicyEvaluationResult *result)
{
    if (!result) return E_INVALIDARG;
    *result = ProtectionPolicyEvaluationResult_Allowed;
    return S_OK;
}

static const IDataPackageView3Vtbl dpv3_vtbl =
{
    dpv3_QueryInterface,
    dpv3_AddRef,
    dpv3_Release,
    dpv3_GetIids,
    dpv3_GetRuntimeClassName,
    dpv3_GetTrustLevel,
    dpv3_RequestAccessAsync,
    dpv3_RequestAccessWithEnterpriseIdAsync,
    dpv3_UnlockAndAssumeEnterpriseIdentity,
};

DEFINE_IINSPECTABLE(dpv4, IDataPackageView4, struct data_package_view, IDataPackageView_iface)

static HRESULT WINAPI dpv4_SetAcceptedFormatId(IDataPackageView4 *iface, HSTRING format_id)
{
    struct data_package_view *impl = impl_from_IDataPackageView4(iface);
    HSTRING dup = NULL;
    HRESULT hr = dt_dup_hstring(format_id, &dup);

    if (FAILED(hr)) return hr;
    AcquireSRWLockExclusive(&impl->lock);
    WindowsDeleteString(impl->accepted_format_id);
    impl->accepted_format_id = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IDataPackageView4Vtbl dpv4_vtbl =
{
    dpv4_QueryInterface,
    dpv4_AddRef,
    dpv4_Release,
    dpv4_GetIids,
    dpv4_GetRuntimeClassName,
    dpv4_GetTrustLevel,
    dpv4_SetAcceptedFormatId,
};

/* ----- DataPackage internal entry helpers ----- */

static HRESULT dp_set_entry(struct data_package *impl, const struct dp_format_entry *new_entry)
{
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals(impl->entries[i].format_id, new_entry->format_id))
        {
            dp_entry_clear(&impl->entries[i]);
            impl->entries[i] = *new_entry;
            ReleaseSRWLockExclusive(&impl->lock);
            return S_OK;
        }
    }

    if (impl->entry_count == impl->entry_cap)
    {
        UINT32 new_cap = impl->entry_cap ? impl->entry_cap * 2 : 8;
        struct dp_format_entry *new_arr = realloc(impl->entries, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            ReleaseSRWLockExclusive(&impl->lock);
            return E_OUTOFMEMORY;
        }
        impl->entries = new_arr;
        impl->entry_cap = new_cap;
    }

    impl->entries[impl->entry_count++] = *new_entry;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT dp_set_string_format(struct data_package *impl, const WCHAR *fmt_wstr, HSTRING value)
{
    struct dp_format_entry entry;
    HRESULT hr;

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_STRING;

    hr = dt_create_hstring_from_wstr(fmt_wstr, &entry.format_id);
    if (FAILED(hr)) return hr;

    hr = dt_dup_hstring(value, &entry.u.str);
    if (FAILED(hr))
    {
        WindowsDeleteString(entry.format_id);
        return hr;
    }

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

static HRESULT dp_set_uri_format(struct data_package *impl, const WCHAR *fmt_wstr, IUriRuntimeClass *value)
{
    struct dp_format_entry entry;
    HRESULT hr;

    if (!value) return E_INVALIDARG;

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_URI;

    hr = dt_create_hstring_from_wstr(fmt_wstr, &entry.format_id);
    if (FAILED(hr)) return hr;

    entry.u.uri = value;
    IUriRuntimeClass_AddRef(value);

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

/* ----- DataPackage methods ----- */

static HRESULT WINAPI dp_QueryInterface(IDataPackage *iface, REFIID iid, void **out)
{
    struct data_package *impl = dp_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDataPackage))
    {
        *out = &impl->IDataPackage_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackage2))
    {
        *out = &impl->IDataPackage2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackage3))
    {
        *out = &impl->IDataPackage3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataPackage4))
    {
        *out = &impl->IDataPackage4_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dp_AddRef(IDataPackage *iface)
{
    return InterlockedIncrement(&dp_from_iface(iface)->ref);
}

static ULONG WINAPI dp_Release(IDataPackage *iface)
{
    struct data_package *impl = dp_from_iface(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        if (impl->properties) IDataPackagePropertySet_Release(&impl->properties->IDataPackagePropertySet_iface);
        if (impl->resource_map) IMap_HSTRING_RandomAccessStreamReference_Release(impl->resource_map);
        for (i = 0; i < impl->entry_count; i++)
            dp_entry_clear(&impl->entries[i]);
        free(impl->entries);
        event_list_free(&impl->op_completed_events);
        event_list_free(&impl->destroyed_events);
        event_list_free(&impl->share_completed_events);
        event_list_free(&impl->share_canceled_events);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI dp_GetIids(IDataPackage *iface, ULONG *count, IID **iids)
{
    const IID list[4] =
    {
        IID_IDataPackage,
        IID_IDataPackage2,
        IID_IDataPackage3,
        IID_IDataPackage4,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dp_GetRuntimeClassName(IDataPackage *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage, name);
}

static HRESULT WINAPI dp_GetTrustLevel(IDataPackage *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dp_GetView(IDataPackage *iface, IDataPackageView **result)
{
    struct data_package *impl = dp_from_iface(iface);
    struct data_package_view *view;
    UINT32 i;
    HRESULT hr;

    if (!result) return E_INVALIDARG;
    *result = NULL;

    view = calloc(1, sizeof(*view));
    if (!view) return E_OUTOFMEMORY;

    view->IDataPackageView_iface.lpVtbl = &dpv_vtbl;
    view->IDataPackageView2_iface.lpVtbl = &dpv2_vtbl;
    view->IDataPackageView3_iface.lpVtbl = &dpv3_vtbl;
    view->IDataPackageView4_iface.lpVtbl = &dpv4_vtbl;
    view->ref = 1;
    InitializeSRWLock(&view->lock);
    InterlockedIncrement(&dt_module_ref);

    view->source_pkg = impl;
    IDataPackage_AddRef(iface);

    hr = dp_property_set_create_view(impl->properties, &view->properties);
    if (FAILED(hr))
    {
        IDataPackageView_Release(&view->IDataPackageView_iface);
        return hr;
    }

    hr = IMap_HSTRING_RandomAccessStreamReference_GetView(impl->resource_map, &view->resource_map);
    if (FAILED(hr))
    {
        IDataPackageView_Release(&view->IDataPackageView_iface);
        return hr;
    }

    AcquireSRWLockShared(&impl->lock);
    view->requested_op = impl->requested_op;
    if (impl->entry_count)
    {
        view->entries = calloc(impl->entry_count, sizeof(*view->entries));
        if (!view->entries)
        {
            hr = E_OUTOFMEMORY;
        }
        else
        {
            for (i = 0; i < impl->entry_count; i++)
            {
                hr = dp_entry_clone(&impl->entries[i], &view->entries[i]);
                if (FAILED(hr)) break;
                view->entry_count++;
            }
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (FAILED(hr))
    {
        IDataPackageView_Release(&view->IDataPackageView_iface);
        return hr;
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&view->IDataPackageView_iface, &view->ftm);
    *result = &view->IDataPackageView_iface;
    return S_OK;
}

static HRESULT WINAPI dp_get_Properties(IDataPackage *iface, IDataPackagePropertySet **value)
{
    struct data_package *impl = dp_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = &impl->properties->IDataPackagePropertySet_iface;
    IDataPackagePropertySet_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dp_get_RequestedOperation(IDataPackage *iface, DataPackageOperation *value)
{
    struct data_package *impl = dp_from_iface(iface);

    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->requested_op;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dp_put_RequestedOperation(IDataPackage *iface, DataPackageOperation value)
{
    struct data_package *impl = dp_from_iface(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->requested_op = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dp_add_OperationCompleted(IDataPackage *iface,
                                                ITypedEventHandler_DataPackage_OperationCompletedEventArgs *handler,
                                                EventRegistrationToken *token)
{
    struct data_package *impl = dp_from_iface(iface);
    HRESULT hr;

    AcquireSRWLockExclusive(&impl->lock);
    hr = event_list_add(&impl->op_completed_events, (IUnknown *)handler, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static HRESULT WINAPI dp_remove_OperationCompleted(IDataPackage *iface, EventRegistrationToken token)
{
    struct data_package *impl = dp_from_iface(iface);

    AcquireSRWLockExclusive(&impl->lock);
    event_list_remove(&impl->op_completed_events, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dp_add_Destroyed(IDataPackage *iface,
                                       ITypedEventHandler_DataPackage_IInspectable *handler,
                                       EventRegistrationToken *token)
{
    struct data_package *impl = dp_from_iface(iface);
    HRESULT hr;

    AcquireSRWLockExclusive(&impl->lock);
    hr = event_list_add(&impl->destroyed_events, (IUnknown *)handler, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static HRESULT WINAPI dp_remove_Destroyed(IDataPackage *iface, EventRegistrationToken token)
{
    struct data_package *impl = dp_from_iface(iface);

    AcquireSRWLockExclusive(&impl->lock);
    event_list_remove(&impl->destroyed_events, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dp_SetData(IDataPackage *iface, HSTRING format_id, IInspectable *value)
{
    struct data_package *impl = dp_from_iface(iface);
    struct dp_format_entry entry;
    HRESULT hr;

    if (!format_id || WindowsIsStringEmpty(format_id)) return E_INVALIDARG;

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_INSPECTABLE;

    hr = dt_dup_hstring(format_id, &entry.format_id);
    if (FAILED(hr)) return hr;

    entry.u.obj = value;
    if (value) IInspectable_AddRef(value);

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

static HRESULT WINAPI dp_SetDataProvider(IDataPackage *iface, HSTRING format_id,
                                         IDataProviderHandler *delay_renderer)
{
    struct data_package *impl = dp_from_iface(iface);
    struct dp_format_entry entry;
    HRESULT hr;

    if (!format_id || WindowsIsStringEmpty(format_id) || !delay_renderer)
        return E_INVALIDARG;

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_PROVIDER;

    hr = dt_dup_hstring(format_id, &entry.format_id);
    if (FAILED(hr)) return hr;

    entry.u.provider = delay_renderer;
    IDataProviderHandler_AddRef(delay_renderer);

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

static HRESULT WINAPI dp_SetText(IDataPackage *iface, HSTRING value)
{
    return dp_set_string_format(dp_from_iface(iface), DT_FMT_TEXT, value);
}

static HRESULT WINAPI dp_SetUri(IDataPackage *iface, IUriRuntimeClass *value)
{
    return dp_set_uri_format(dp_from_iface(iface), DT_FMT_URI, value);
}

static HRESULT WINAPI dp_SetHtmlFormat(IDataPackage *iface, HSTRING value)
{
    return dp_set_string_format(dp_from_iface(iface), DT_FMT_HTML, value);
}

static HRESULT WINAPI dp_get_ResourceMap(IDataPackage *iface,
                                         IMap_HSTRING_RandomAccessStreamReference **value)
{
    struct data_package *impl = dp_from_iface(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->resource_map;
    if (*value) IMap_HSTRING_RandomAccessStreamReference_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI dp_SetRtf(IDataPackage *iface, HSTRING value)
{
    return dp_set_string_format(dp_from_iface(iface), DT_FMT_RTF, value);
}

static HRESULT WINAPI dp_SetBitmap(IDataPackage *iface, IRandomAccessStreamReference *value)
{
    struct data_package *impl = dp_from_iface(iface);
    struct dp_format_entry entry;
    HRESULT hr;

    if (!value) return E_INVALIDARG;

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_BITMAP;

    hr = dt_create_hstring_from_wstr(DT_FMT_BITMAP, &entry.format_id);
    if (FAILED(hr)) return hr;

    entry.u.bitmap = value;
    IRandomAccessStreamReference_AddRef(value);

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

static HRESULT dp_set_storage_items_common(struct data_package *impl,
                                           IIterable_IStorageItem *value, boolean read_only)
{
    IIterator_IStorageItem *iter = NULL;
    IStorageItem **items = NULL;
    UINT32 count = 0, cap = 0, i;
    boolean has_cur = FALSE;
    struct dp_format_entry entry;
    HRESULT hr;

    if (!value) return E_INVALIDARG;

    hr = IIterable_IStorageItem_First(value, &iter);
    if (FAILED(hr)) return hr;

    hr = IIterator_IStorageItem_get_HasCurrent(iter, &has_cur);
    while (SUCCEEDED(hr) && has_cur)
    {
        IStorageItem *item = NULL;
        hr = IIterator_IStorageItem_get_Current(iter, &item);
        if (FAILED(hr)) break;

        if (count == cap)
        {
            UINT32 new_cap = cap ? cap * 2 : 8;
            IStorageItem **new_arr = realloc(items, new_cap * sizeof(IStorageItem *));
            if (!new_arr)
            {
                if (item) IStorageItem_Release(item);
                hr = E_OUTOFMEMORY;
                break;
            }
            items = new_arr;
            cap = new_cap;
        }
        items[count++] = item;
        hr = IIterator_IStorageItem_MoveNext(iter, &has_cur);
    }

    IIterator_IStorageItem_Release(iter);
    if (FAILED(hr))
    {
        for (i = 0; i < count; i++)
            if (items[i]) IStorageItem_Release(items[i]);
        free(items);
        return hr;
    }

    memset(&entry, 0, sizeof(entry));
    entry.kind = DP_ENTRY_STORAGE_ITEMS;
    entry.u.storage.items = items;
    entry.u.storage.count = count;

    hr = dt_create_hstring_from_wstr(DT_FMT_STORAGE_ITEMS, &entry.format_id);
    if (FAILED(hr))
    {
        dp_entry_clear(&entry);
        return hr;
    }

    hr = dp_set_entry(impl, &entry);
    if (FAILED(hr)) dp_entry_clear(&entry);
    return hr;
}

static HRESULT WINAPI dp_SetStorageItemsReadOnly(IDataPackage *iface, IIterable_IStorageItem *value)
{
    return dp_set_storage_items_common(dp_from_iface(iface), value, TRUE);
}

static HRESULT WINAPI dp_SetStorageItems(IDataPackage *iface, IIterable_IStorageItem *value, boolean read_only)
{
    return dp_set_storage_items_common(dp_from_iface(iface), value, read_only);
}

static const IDataPackageVtbl dp_vtbl =
{
    dp_QueryInterface,
    dp_AddRef,
    dp_Release,
    dp_GetIids,
    dp_GetRuntimeClassName,
    dp_GetTrustLevel,
    dp_GetView,
    dp_get_Properties,
    dp_get_RequestedOperation,
    dp_put_RequestedOperation,
    dp_add_OperationCompleted,
    dp_remove_OperationCompleted,
    dp_add_Destroyed,
    dp_remove_Destroyed,
    dp_SetData,
    dp_SetDataProvider,
    dp_SetText,
    dp_SetUri,
    dp_SetHtmlFormat,
    dp_get_ResourceMap,
    dp_SetRtf,
    dp_SetBitmap,
    dp_SetStorageItemsReadOnly,
    dp_SetStorageItems,
};

DEFINE_IINSPECTABLE(dp2, IDataPackage2, struct data_package, IDataPackage_iface)

static HRESULT WINAPI dp2_SetApplicationLink(IDataPackage2 *iface, IUriRuntimeClass *value)
{
    return dp_set_uri_format(impl_from_IDataPackage2(iface), DT_FMT_APPLINK, value);
}

static HRESULT WINAPI dp2_SetWebLink(IDataPackage2 *iface, IUriRuntimeClass *value)
{
    return dp_set_uri_format(impl_from_IDataPackage2(iface), DT_FMT_WEBLINK, value);
}

static const IDataPackage2Vtbl dp2_vtbl =
{
    dp2_QueryInterface,
    dp2_AddRef,
    dp2_Release,
    dp2_GetIids,
    dp2_GetRuntimeClassName,
    dp2_GetTrustLevel,
    dp2_SetApplicationLink,
    dp2_SetWebLink,
};

DEFINE_IINSPECTABLE(dp3, IDataPackage3, struct data_package, IDataPackage_iface)

static HRESULT WINAPI dp3_add_ShareCompleted(IDataPackage3 *iface,
                                             ITypedEventHandler_DataPackage_ShareCompletedEventArgs *handler,
                                             EventRegistrationToken *token)
{
    struct data_package *impl = impl_from_IDataPackage3(iface);
    HRESULT hr;

    AcquireSRWLockExclusive(&impl->lock);
    hr = event_list_add(&impl->share_completed_events, (IUnknown *)handler, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static HRESULT WINAPI dp3_remove_ShareCompleted(IDataPackage3 *iface, EventRegistrationToken token)
{
    struct data_package *impl = impl_from_IDataPackage3(iface);

    AcquireSRWLockExclusive(&impl->lock);
    event_list_remove(&impl->share_completed_events, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IDataPackage3Vtbl dp3_vtbl =
{
    dp3_QueryInterface,
    dp3_AddRef,
    dp3_Release,
    dp3_GetIids,
    dp3_GetRuntimeClassName,
    dp3_GetTrustLevel,
    dp3_add_ShareCompleted,
    dp3_remove_ShareCompleted,
};

DEFINE_IINSPECTABLE(dp4, IDataPackage4, struct data_package, IDataPackage_iface)

static HRESULT WINAPI dp4_add_ShareCanceled(IDataPackage4 *iface,
                                            ITypedEventHandler_DataPackage_IInspectable *handler,
                                            EventRegistrationToken *token)
{
    struct data_package *impl = impl_from_IDataPackage4(iface);
    HRESULT hr;

    AcquireSRWLockExclusive(&impl->lock);
    hr = event_list_add(&impl->share_canceled_events, (IUnknown *)handler, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static HRESULT WINAPI dp4_remove_ShareCanceled(IDataPackage4 *iface, EventRegistrationToken token)
{
    struct data_package *impl = impl_from_IDataPackage4(iface);

    AcquireSRWLockExclusive(&impl->lock);
    event_list_remove(&impl->share_canceled_events, token);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IDataPackage4Vtbl dp4_vtbl =
{
    dp4_QueryInterface,
    dp4_AddRef,
    dp4_Release,
    dp4_GetIids,
    dp4_GetRuntimeClassName,
    dp4_GetTrustLevel,
    dp4_add_ShareCanceled,
    dp4_remove_ShareCanceled,
};

/* ----- Internal DataPackage helpers for clipboard.c ----- */

HRESULT dt_data_package_create(IDataPackage **out)
{
    struct data_package *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    hr = dp_property_set_create(&impl->properties);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    hr = resource_map_create(&impl->resource_map);
    if (FAILED(hr))
    {
        IDataPackagePropertySet_Release(&impl->properties->IDataPackagePropertySet_iface);
        free(impl);
        return hr;
    }

    impl->IDataPackage_iface.lpVtbl = &dp_vtbl;
    impl->IDataPackage2_iface.lpVtbl = &dp2_vtbl;
    impl->IDataPackage3_iface.lpVtbl = &dp3_vtbl;
    impl->IDataPackage4_iface.lpVtbl = &dp4_vtbl;
    impl->ref = 1;
    impl->requested_op = DataPackageOperation_None;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IDataPackage_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);

    *out = &impl->IDataPackage_iface;
    return S_OK;
}

HRESULT dt_data_package_materialize_providers(IDataPackage *iface)
{
    struct data_package *impl;
    UINT32 i;

    if (!iface || iface->lpVtbl != &dp_vtbl) return S_OK;
    impl = dp_from_iface(iface);

    for (;;)
    {
        IDataProviderHandler *provider = NULL;
        HSTRING fmt = NULL;
        IInspectable *obj = NULL;
        HRESULT hr;

        AcquireSRWLockShared(&impl->lock);
        for (i = 0; i < impl->entry_count; i++)
        {
            if (impl->entries[i].kind == DP_ENTRY_PROVIDER && impl->entries[i].u.provider)
            {
                provider = impl->entries[i].u.provider;
                IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(impl->entries[i].format_id, &fmt);
                break;
            }
        }
        ReleaseSRWLockShared(&impl->lock);

        if (!provider) break;

        hr = invoke_data_provider(fmt, provider, &obj);
        IDataProviderHandler_Release(provider);

        AcquireSRWLockExclusive(&impl->lock);
        for (i = 0; i < impl->entry_count; i++)
        {
            if (impl->entries[i].kind == DP_ENTRY_PROVIDER &&
                format_id_equals(impl->entries[i].format_id, fmt))
            {
                IDataProviderHandler_Release(impl->entries[i].u.provider);
                if (SUCCEEDED(hr) && obj)
                {
                    impl->entries[i].kind = DP_ENTRY_INSPECTABLE;
                    impl->entries[i].u.obj = obj;
                    obj = NULL;
                }
                else
                {
                    impl->entries[i].kind = DP_ENTRY_INSPECTABLE;
                    impl->entries[i].u.obj = NULL;
                }
                break;
            }
        }
        ReleaseSRWLockExclusive(&impl->lock);

        if (obj) IInspectable_Release(obj);
        WindowsDeleteString(fmt);
    }

    return S_OK;
}

static HRESULT dp_extract_string_format(IDataPackage *iface, const WCHAR *fmt_wstr, HSTRING *out)
{
    struct data_package *impl;
    IDataProviderHandler *provider = NULL;
    IInspectable *obj = NULL;
    HSTRING fmt_dup = NULL;
    UINT32 i;
    HRESULT hr = S_FALSE;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!iface || iface->lpVtbl != &dp_vtbl) return S_FALSE;

    impl = dp_from_iface(iface);

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->entry_count; i++)
    {
        if (format_id_equals_wstr(impl->entries[i].format_id, fmt_wstr))
        {
            struct dp_format_entry *e = &impl->entries[i];
            if (e->kind == DP_ENTRY_STRING)
            {
                hr = dt_dup_hstring(e->u.str, out);
            }
            else if (e->kind == DP_ENTRY_INSPECTABLE && e->u.obj)
            {
                obj = e->u.obj;
                IInspectable_AddRef(obj);
            }
            else if (e->kind == DP_ENTRY_PROVIDER && e->u.provider)
            {
                provider = e->u.provider;
                IDataProviderHandler_AddRef(provider);
                dt_dup_hstring(e->format_id, &fmt_dup);
            }
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    if (provider)
    {
        hr = invoke_data_provider(fmt_dup, provider, &obj);
        IDataProviderHandler_Release(provider);
        WindowsDeleteString(fmt_dup);
        if (FAILED(hr)) return S_FALSE;
    }

    if (obj)
    {
        hr = dt_unbox_hstring(obj, out);
        IInspectable_Release(obj);
        return SUCCEEDED(hr) ? S_OK : S_FALSE;
    }

    return hr;
}

HRESULT dt_data_package_extract_text(IDataPackage *pkg, HSTRING *out)
{
    return dp_extract_string_format(pkg, DT_FMT_TEXT, out);
}

HRESULT dt_data_package_extract_html(IDataPackage *pkg, HSTRING *out)
{
    return dp_extract_string_format(pkg, DT_FMT_HTML, out);
}

HRESULT dt_data_package_extract_rtf(IDataPackage *pkg, HSTRING *out)
{
    return dp_extract_string_format(pkg, DT_FMT_RTF, out);
}

/* =====================================================================
 * DataPackage Activation Factory
 * ===================================================================== */

struct dp_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct dp_factory *dpf_from_iface(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct dp_factory, IActivationFactory_iface);
}

static HRESULT WINAPI dpf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct dp_factory *impl = dpf_from_iface(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dpf_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&dpf_from_iface(iface)->ref);
}

static ULONG WINAPI dpf_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&dpf_from_iface(iface)->ref);
}

static HRESULT WINAPI dpf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IActivationFactory };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI dpf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI dpf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dpf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    IDataPackage *pkg = NULL;
    HRESULT hr;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (!instance) return E_INVALIDARG;
    *instance = NULL;

    hr = dt_data_package_create(&pkg);
    if (FAILED(hr)) return hr;

    hr = IDataPackage_QueryInterface(pkg, &IID_IInspectable, (void **)instance);
    IDataPackage_Release(pkg);
    return hr;
}

static const IActivationFactoryVtbl dpf_vtbl =
{
    dpf_QueryInterface,
    dpf_AddRef,
    dpf_Release,
    dpf_GetIids,
    dpf_GetRuntimeClassName,
    dpf_GetTrustLevel,
    dpf_ActivateInstance,
};

static struct dp_factory dp_factory_singleton =
{
    { &dpf_vtbl },
    1,
};

IActivationFactory *data_package_factory = &dp_factory_singleton.IActivationFactory_iface;
