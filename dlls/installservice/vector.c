/*
 * Microsoft Store Install Service (InstallService.dll) - IVectorView<AppInstallItem*>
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

struct item_iterator
{
    IIterator_AppInstallItem IIterator_AppInstallItem_iface;
    LONG ref;

    IVectorView_AppInstallItem *view;
    UINT32 index;
    UINT32 size;
};

static inline struct item_iterator *impl_from_IIterator_AppInstallItem(IIterator_AppInstallItem *iface)
{
    return CONTAINING_RECORD(iface, struct item_iterator, IIterator_AppInstallItem_iface);
}

static HRESULT WINAPI item_iterator_QueryInterface(IIterator_AppInstallItem *iface, REFIID iid, void **out)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IIterator_AppInstallItem))
    {
        *out = &impl->IIterator_AppInstallItem_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI item_iterator_AddRef(IIterator_AppInstallItem *iface)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI item_iterator_Release(IIterator_AppInstallItem *iface)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        IVectorView_AppInstallItem_Release(impl->view);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI item_iterator_GetIids(IIterator_AppInstallItem *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IIterator_AppInstallItem };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI item_iterator_GetRuntimeClassName(IIterator_AppInstallItem *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.Store.Preview.InstallControl.AppInstallItem>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI item_iterator_GetTrustLevel(IIterator_AppInstallItem *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI item_iterator_get_Current(IIterator_AppInstallItem *iface, IAppInstallItem **value)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    if (!value) return E_POINTER;
    if (impl->index >= impl->size)
    {
        *value = NULL;
        return E_BOUNDS;
    }
    return IVectorView_AppInstallItem_GetAt(impl->view, impl->index, value);
}

static HRESULT WINAPI item_iterator_get_HasCurrent(IIterator_AppInstallItem *iface, boolean *value)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    if (!value) return E_POINTER;
    *value = impl->index < impl->size;
    return S_OK;
}

static HRESULT WINAPI item_iterator_MoveNext(IIterator_AppInstallItem *iface, boolean *value)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    if (!value) return E_POINTER;
    if (impl->index < impl->size) impl->index++;
    *value = impl->index < impl->size;
    return S_OK;
}

static HRESULT WINAPI item_iterator_GetMany(IIterator_AppInstallItem *iface, UINT32 capacity,
                                            IAppInstallItem **items, UINT32 *actual)
{
    struct item_iterator *impl = impl_from_IIterator_AppInstallItem(iface);
    HRESULT hr;

    if (!actual || (capacity && !items)) return E_POINTER;

    hr = IVectorView_AppInstallItem_GetMany(impl->view, impl->index, capacity, items, actual);
    if (SUCCEEDED(hr)) impl->index += *actual;
    return hr;
}

static const IIterator_AppInstallItemVtbl item_iterator_vtbl =
{
    item_iterator_QueryInterface,
    item_iterator_AddRef,
    item_iterator_Release,
    item_iterator_GetIids,
    item_iterator_GetRuntimeClassName,
    item_iterator_GetTrustLevel,
    item_iterator_get_Current,
    item_iterator_get_HasCurrent,
    item_iterator_MoveNext,
    item_iterator_GetMany,
};

struct item_vector_view
{
    IVectorView_AppInstallItem IVectorView_AppInstallItem_iface;
    IIterable_AppInstallItem IIterable_AppInstallItem_iface;
    LONG ref;

    IAppInstallItem **items;
    UINT32 count;
};

static inline struct item_vector_view *impl_from_IVectorView_AppInstallItem(IVectorView_AppInstallItem *iface)
{
    return CONTAINING_RECORD(iface, struct item_vector_view, IVectorView_AppInstallItem_iface);
}

static HRESULT WINAPI item_vector_view_QueryInterface(IVectorView_AppInstallItem *iface, REFIID iid, void **out)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IVectorView_AppInstallItem))
    {
        *out = &impl->IVectorView_AppInstallItem_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_AppInstallItem))
    {
        *out = &impl->IIterable_AppInstallItem_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI item_vector_view_AddRef(IVectorView_AppInstallItem *iface)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI item_vector_view_Release(IVectorView_AppInstallItem *iface)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IAppInstallItem_Release(impl->items[i]);
        free(impl->items);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI item_vector_view_GetIids(IVectorView_AppInstallItem *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IVectorView_AppInstallItem, IID_IIterable_AppInstallItem };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI item_vector_view_GetRuntimeClassName(IVectorView_AppInstallItem *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Store.Preview.InstallControl.AppInstallItem>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI item_vector_view_GetTrustLevel(IVectorView_AppInstallItem *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI item_vector_view_GetAt(IVectorView_AppInstallItem *iface, UINT32 index,
                                             IAppInstallItem **value)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);

    if (!value) return E_POINTER;
    if (index >= impl->count)
    {
        *value = NULL;
        return E_BOUNDS;
    }

    *value = impl->items[index];
    if (*value) IAppInstallItem_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI item_vector_view_get_Size(IVectorView_AppInstallItem *iface, UINT32 *value)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);
    if (!value) return E_POINTER;
    *value = impl->count;
    return S_OK;
}

static HRESULT WINAPI item_vector_view_IndexOf(IVectorView_AppInstallItem *iface, IAppInstallItem *value,
                                               UINT32 *index, boolean *found)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);
    IUnknown *target_unk = NULL;
    UINT32 i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;

    if (value) IAppInstallItem_QueryInterface(value, &IID_IUnknown, (void **)&target_unk);

    for (i = 0; i < impl->count; i++)
    {
        IUnknown *elem_unk = NULL;
        if (impl->items[i]) IAppInstallItem_QueryInterface(impl->items[i], &IID_IUnknown, (void **)&elem_unk);
        if (elem_unk == target_unk)
        {
            if (elem_unk) IUnknown_Release(elem_unk);
            *index = i;
            *found = TRUE;
            break;
        }
        if (elem_unk) IUnknown_Release(elem_unk);
    }

    if (target_unk) IUnknown_Release(target_unk);
    return S_OK;
}

static HRESULT WINAPI item_vector_view_GetMany(IVectorView_AppInstallItem *iface, UINT32 start_index,
                                               UINT32 capacity, IAppInstallItem **items, UINT32 *actual)
{
    struct item_vector_view *impl = impl_from_IVectorView_AppInstallItem(iface);
    UINT32 i, n = 0;

    if (!actual || (capacity && !items)) return E_POINTER;
    *actual = 0;

    if (start_index >= impl->count) return S_OK;

    n = impl->count - start_index;
    if (n > capacity) n = capacity;

    for (i = 0; i < n; i++)
    {
        items[i] = impl->items[start_index + i];
        if (items[i]) IAppInstallItem_AddRef(items[i]);
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_AppInstallItemVtbl item_vector_view_vtbl =
{
    item_vector_view_QueryInterface,
    item_vector_view_AddRef,
    item_vector_view_Release,
    item_vector_view_GetIids,
    item_vector_view_GetRuntimeClassName,
    item_vector_view_GetTrustLevel,
    item_vector_view_GetAt,
    item_vector_view_get_Size,
    item_vector_view_IndexOf,
    item_vector_view_GetMany,
};

DEFINE_IINSPECTABLE(item_iterable, IIterable_AppInstallItem, struct item_vector_view, IVectorView_AppInstallItem_iface)

static HRESULT WINAPI item_iterable_First(IIterable_AppInstallItem *iface, IIterator_AppInstallItem **first)
{
    struct item_vector_view *impl = impl_from_IIterable_AppInstallItem(iface);
    struct item_iterator *iter;

    if (!first) return E_POINTER;
    *first = NULL;

    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;

    iter->IIterator_AppInstallItem_iface.lpVtbl = &item_iterator_vtbl;
    iter->ref = 1;
    iter->view = &impl->IVectorView_AppInstallItem_iface;
    IVectorView_AppInstallItem_AddRef(iter->view);
    iter->index = 0;
    iter->size = impl->count;

    installservice_lock_module();
    *first = &iter->IIterator_AppInstallItem_iface;
    return S_OK;
}

static const IIterable_AppInstallItemVtbl item_iterable_vtbl =
{
    item_iterable_QueryInterface,
    item_iterable_AddRef,
    item_iterable_Release,
    item_iterable_GetIids,
    item_iterable_GetRuntimeClassName,
    item_iterable_GetTrustLevel,
    item_iterable_First,
};

HRESULT item_vector_view_create(IAppInstallItem **items, UINT32 count,
                                IVectorView_AppInstallItem **out)
{
    struct item_vector_view *impl;
    UINT32 i;

    TRACE("items %p, count %u, out %p.\n", items, count, out);
    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    if (count)
    {
        if (!(impl->items = calloc(count, sizeof(*impl->items))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (items[i]) IAppInstallItem_AddRef(items[i]);
        }
    }

    impl->IVectorView_AppInstallItem_iface.lpVtbl = &item_vector_view_vtbl;
    impl->IIterable_AppInstallItem_iface.lpVtbl = &item_iterable_vtbl;
    impl->ref = 1;
    impl->count = count;

    installservice_lock_module();
    *out = &impl->IVectorView_AppInstallItem_iface;
    return S_OK;
}
