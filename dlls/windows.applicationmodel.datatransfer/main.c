/*
 * WinRT Windows.ApplicationModel.DataTransfer Implementation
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

#include "initguid.h"
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(datatransfer);

LONG dt_module_ref = 0;
static LONG dt_async_next_id = 0;

/* =====================================================================
 * Common helpers
 * ===================================================================== */

HRESULT dt_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

HRESULT dt_create_hstring_from_wstr(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

HRESULT dt_dup_hstring(HSTRING src, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!src)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsDuplicateString(src, out);
}

HRESULT dt_box_hstring(HSTRING value, IInspectable **out)
{
    IPropertyValueStatics *statics = NULL;
    HSTRING cls = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                             (UINT32)wcslen(RuntimeClass_Windows_Foundation_PropertyValue), &cls);
    if (FAILED(hr)) return hr;

    hr = RoGetActivationFactory(cls, &IID_IPropertyValueStatics, (void **)&statics);
    WindowsDeleteString(cls);
    if (FAILED(hr)) return hr;

    hr = IPropertyValueStatics_CreateString(statics, value, out);
    IPropertyValueStatics_Release(statics);
    return hr;
}

HRESULT dt_unbox_hstring(IInspectable *obj, HSTRING *out)
{
    IPropertyValue *pv = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!obj) return E_INVALIDARG;

    hr = IInspectable_QueryInterface(obj, &IID_IPropertyValue, (void **)&pv);
    if (FAILED(hr)) return hr;

    hr = IPropertyValue_GetString(pv, out);
    IPropertyValue_Release(pv);
    return hr;
}

/* =====================================================================
 * IIterator<HSTRING>
 * ===================================================================== */

struct hstring_iterator
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *items;
    UINT32 count;
    UINT32 index;
};

static inline struct hstring_iterator *impl_from_IIterator_HSTRING(IIterator_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_iterator, IIterator_HSTRING_iface);
}

static HRESULT WINAPI hstring_iter_QueryInterface(IIterator_HSTRING *iface, REFIID iid, void **out)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_HSTRING))
    {
        *out = &impl->IIterator_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hstring_iter_AddRef(IIterator_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_HSTRING(iface)->ref);
}

static ULONG WINAPI hstring_iter_Release(IIterator_HSTRING *iface)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            WindowsDeleteString(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hstring_iter_GetIids(IIterator_HSTRING *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IIterator_HSTRING };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hstring_iter_GetRuntimeClassName(IIterator_HSTRING *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1<String>", name);
}

static HRESULT WINAPI hstring_iter_GetTrustLevel(IIterator_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hstring_iter_get_Current(IIterator_HSTRING *iface, HSTRING *value)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    return dt_dup_hstring(impl->items[impl->index], value);
}

static HRESULT WINAPI hstring_iter_get_HasCurrent(IIterator_HSTRING *iface, boolean *value)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI hstring_iter_MoveNext(IIterator_HSTRING *iface, boolean *value)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);

    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI hstring_iter_GetMany(IIterator_HSTRING *iface, UINT32 capacity,
                                           HSTRING *items, UINT32 *actual)
{
    struct hstring_iterator *impl = impl_from_IIterator_HSTRING(iface);
    UINT32 copied = 0;
    HRESULT hr;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;

    while (copied < capacity && impl->index < impl->count)
    {
        hr = dt_dup_hstring(impl->items[impl->index], &items[copied]);
        if (FAILED(hr))
        {
            while (copied--) WindowsDeleteString(items[copied]);
            return hr;
        }
        copied++;
        impl->index++;
    }
    *actual = copied;
    return S_OK;
}

static const IIterator_HSTRINGVtbl hstring_iter_vtbl =
{
    hstring_iter_QueryInterface,
    hstring_iter_AddRef,
    hstring_iter_Release,
    hstring_iter_GetIids,
    hstring_iter_GetRuntimeClassName,
    hstring_iter_GetTrustLevel,
    hstring_iter_get_Current,
    hstring_iter_get_HasCurrent,
    hstring_iter_MoveNext,
    hstring_iter_GetMany,
};

static HRESULT hstring_iter_create(const HSTRING *items, UINT32 count, IIterator_HSTRING **out)
{
    struct hstring_iterator *impl;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IIterator_HSTRING_iface.lpVtbl = &hstring_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->items = calloc(count, sizeof(HSTRING));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(items[i], &impl->items[i]);
            if (FAILED(hr))
            {
                while (i--) WindowsDeleteString(impl->items[i]);
                free(impl->items);
                free(impl);
                return hr;
            }
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IIterator_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IIterator_HSTRING_iface;
    return S_OK;
}

/* =====================================================================
 * IVectorView<HSTRING>
 * ===================================================================== */

struct hstring_vector_view
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *items;
    UINT32 count;
};

static inline struct hstring_vector_view *impl_from_IVectorView_HSTRING(IVectorView_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_vector_view, IVectorView_HSTRING_iface);
}

static HRESULT WINAPI hstring_vv_QueryInterface(IVectorView_HSTRING *iface, REFIID iid, void **out)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_HSTRING))
    {
        *out = &impl->IVectorView_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    {
        *out = &impl->IIterable_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hstring_vv_AddRef(IVectorView_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IVectorView_HSTRING(iface)->ref);
}

static ULONG WINAPI hstring_vv_Release(IVectorView_HSTRING *iface)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            WindowsDeleteString(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hstring_vv_GetIids(IVectorView_HSTRING *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hstring_vv_GetRuntimeClassName(IVectorView_HSTRING *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1<String>", name);
}

static HRESULT WINAPI hstring_vv_GetTrustLevel(IVectorView_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hstring_vv_GetAt(IVectorView_HSTRING *iface, UINT32 index, HSTRING *value)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    return dt_dup_hstring(impl->items[index], value);
}

static HRESULT WINAPI hstring_vv_get_Size(IVectorView_HSTRING *iface, UINT32 *size)
{
    if (!size) return E_INVALIDARG;
    *size = impl_from_IVectorView_HSTRING(iface)->count;
    return S_OK;
}

static HRESULT WINAPI hstring_vv_IndexOf(IVectorView_HSTRING *iface, HSTRING element,
                                         UINT32 *index, BOOLEAN *found)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;

    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->items[i], element, &cmp)) && cmp == 0)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI hstring_vv_GetMany(IVectorView_HSTRING *iface, UINT32 start, UINT32 capacity,
                                         HSTRING *items, UINT32 *actual)
{
    struct hstring_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    UINT32 copied = 0;
    HRESULT hr;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;
    if (start > impl->count) return E_BOUNDS;

    while (copied < capacity && start + copied < impl->count)
    {
        hr = dt_dup_hstring(impl->items[start + copied], &items[copied]);
        if (FAILED(hr))
        {
            while (copied--) WindowsDeleteString(items[copied]);
            return hr;
        }
        copied++;
    }
    *actual = copied;
    return S_OK;
}

static const IVectorView_HSTRINGVtbl hstring_vv_vtbl =
{
    hstring_vv_QueryInterface,
    hstring_vv_AddRef,
    hstring_vv_Release,
    hstring_vv_GetIids,
    hstring_vv_GetRuntimeClassName,
    hstring_vv_GetTrustLevel,
    hstring_vv_GetAt,
    hstring_vv_get_Size,
    hstring_vv_IndexOf,
    hstring_vv_GetMany,
};

DEFINE_IINSPECTABLE(hstring_vv_iter, IIterable_HSTRING, struct hstring_vector_view, IVectorView_HSTRING_iface)

static HRESULT WINAPI hstring_vv_iter_First(IIterable_HSTRING *iface, IIterator_HSTRING **first)
{
    struct hstring_vector_view *impl = impl_from_IIterable_HSTRING(iface);
    return hstring_iter_create(impl->items, impl->count, first);
}

static const IIterable_HSTRINGVtbl hstring_vv_iter_vtbl =
{
    hstring_vv_iter_QueryInterface,
    hstring_vv_iter_AddRef,
    hstring_vv_iter_Release,
    hstring_vv_iter_GetIids,
    hstring_vv_iter_GetRuntimeClassName,
    hstring_vv_iter_GetTrustLevel,
    hstring_vv_iter_First,
};

HRESULT dt_create_hstring_vector_view(const HSTRING *items, UINT32 count, IVectorView_HSTRING **out)
{
    struct hstring_vector_view *impl;
    UINT32 i;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IVectorView_HSTRING_iface.lpVtbl = &hstring_vv_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &hstring_vv_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->items = calloc(count, sizeof(HSTRING));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(items[i], &impl->items[i]);
            if (FAILED(hr))
            {
                while (i--) WindowsDeleteString(impl->items[i]);
                free(impl->items);
                free(impl);
                return hr;
            }
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IVectorView_HSTRING_iface;
    return S_OK;
}

/* =====================================================================
 * IVector<HSTRING>
 * ===================================================================== */

struct hstring_vector
{
    IVector_HSTRING IVector_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING *items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct hstring_vector *impl_from_IVector_HSTRING(IVector_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_vector, IVector_HSTRING_iface);
}

static HRESULT WINAPI hstring_vec_QueryInterface(IVector_HSTRING *iface, REFIID iid, void **out)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVector_HSTRING))
    {
        *out = &impl->IVector_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    {
        *out = &impl->IIterable_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hstring_vec_AddRef(IVector_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IVector_HSTRING(iface)->ref);
}

static ULONG WINAPI hstring_vec_Release(IVector_HSTRING *iface)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            WindowsDeleteString(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hstring_vec_GetIids(IVector_HSTRING *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IVector_HSTRING, IID_IIterable_HSTRING };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hstring_vec_GetRuntimeClassName(IVector_HSTRING *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVector`1<String>", name);
}

static HRESULT WINAPI hstring_vec_GetTrustLevel(IVector_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hstring_vec_GetAt(IVector_HSTRING *iface, UINT32 index, HSTRING *value)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (index >= impl->count)
    {
        ReleaseSRWLockShared(&impl->lock);
        return E_BOUNDS;
    }
    hr = dt_dup_hstring(impl->items[index], value);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI hstring_vec_get_Size(IVector_HSTRING *iface, UINT32 *size)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);

    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_GetView(IVector_HSTRING *iface, IVectorView_HSTRING **view)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HRESULT hr;

    if (!view) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = dt_create_hstring_vector_view(impl->items, impl->count, view);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI hstring_vec_IndexOf(IVector_HSTRING *iface, HSTRING element,
                                          UINT32 *index, BOOLEAN *found)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    INT32 cmp = 0;
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->items[i], element, &cmp)) && cmp == 0)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_SetAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HSTRING dup = NULL;
    HRESULT hr;

    hr = dt_dup_hstring(value, &dup);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        WindowsDeleteString(dup);
        return E_BOUNDS;
    }
    WindowsDeleteString(impl->items[index]);
    impl->items[index] = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT hstring_vec_ensure_cap(struct hstring_vector *impl, UINT32 needed)
{
    UINT32 new_cap;
    HSTRING *new_items;

    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    while (new_cap < needed) new_cap *= 2;
    new_items = realloc(impl->items, new_cap * sizeof(HSTRING));
    if (!new_items) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI hstring_vec_InsertAt(IVector_HSTRING *iface, UINT32 index, HSTRING value)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HSTRING dup = NULL;
    HRESULT hr;

    hr = dt_dup_hstring(value, &dup);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    if (index > impl->count)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        WindowsDeleteString(dup);
        return E_BOUNDS;
    }
    hr = hstring_vec_ensure_cap(impl, impl->count + 1);
    if (FAILED(hr))
    {
        ReleaseSRWLockExclusive(&impl->lock);
        WindowsDeleteString(dup);
        return hr;
    }
    if (index < impl->count)
        memmove(&impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(HSTRING));
    impl->items[index] = dup;
    impl->count++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_RemoveAt(IVector_HSTRING *iface, UINT32 index)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);

    AcquireSRWLockExclusive(&impl->lock);
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_BOUNDS;
    }
    WindowsDeleteString(impl->items[index]);
    if (index + 1 < impl->count)
        memmove(&impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(HSTRING));
    impl->count--;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_Append(IVector_HSTRING *iface, HSTRING value)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HSTRING dup = NULL;
    HRESULT hr;

    hr = dt_dup_hstring(value, &dup);
    if (FAILED(hr)) return hr;

    AcquireSRWLockExclusive(&impl->lock);
    hr = hstring_vec_ensure_cap(impl, impl->count + 1);
    if (FAILED(hr))
    {
        ReleaseSRWLockExclusive(&impl->lock);
        WindowsDeleteString(dup);
        return hr;
    }
    impl->items[impl->count++] = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_RemoveAtEnd(IVector_HSTRING *iface)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);

    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->count)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_BOUNDS;
    }
    WindowsDeleteString(impl->items[--impl->count]);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_Clear(IVector_HSTRING *iface)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    UINT32 i;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->count; i++)
        WindowsDeleteString(impl->items[i]);
    impl->count = 0;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI hstring_vec_GetMany(IVector_HSTRING *iface, UINT32 start, UINT32 capacity,
                                          HSTRING *items, UINT32 *actual)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    UINT32 copied = 0;
    HRESULT hr;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;

    AcquireSRWLockShared(&impl->lock);
    if (start > impl->count)
    {
        ReleaseSRWLockShared(&impl->lock);
        return E_BOUNDS;
    }
    while (copied < capacity && start + copied < impl->count)
    {
        hr = dt_dup_hstring(impl->items[start + copied], &items[copied]);
        if (FAILED(hr))
        {
            while (copied--) WindowsDeleteString(items[copied]);
            ReleaseSRWLockShared(&impl->lock);
            return hr;
        }
        copied++;
    }
    ReleaseSRWLockShared(&impl->lock);
    *actual = copied;
    return S_OK;
}

static HRESULT WINAPI hstring_vec_ReplaceAll(IVector_HSTRING *iface, UINT32 count, HSTRING *items)
{
    struct hstring_vector *impl = impl_from_IVector_HSTRING(iface);
    HSTRING *new_items = NULL;
    UINT32 i;
    HRESULT hr;

    if (count && !items) return E_INVALIDARG;
    if (count)
    {
        new_items = calloc(count, sizeof(HSTRING));
        if (!new_items) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            hr = dt_dup_hstring(items[i], &new_items[i]);
            if (FAILED(hr))
            {
                while (i--) WindowsDeleteString(new_items[i]);
                free(new_items);
                return hr;
            }
        }
    }

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->count; i++)
        WindowsDeleteString(impl->items[i]);
    free(impl->items);
    impl->items = new_items;
    impl->count = count;
    impl->capacity = count;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IVector_HSTRINGVtbl hstring_vec_vtbl =
{
    hstring_vec_QueryInterface,
    hstring_vec_AddRef,
    hstring_vec_Release,
    hstring_vec_GetIids,
    hstring_vec_GetRuntimeClassName,
    hstring_vec_GetTrustLevel,
    hstring_vec_GetAt,
    hstring_vec_get_Size,
    hstring_vec_GetView,
    hstring_vec_IndexOf,
    hstring_vec_SetAt,
    hstring_vec_InsertAt,
    hstring_vec_RemoveAt,
    hstring_vec_Append,
    hstring_vec_RemoveAtEnd,
    hstring_vec_Clear,
    hstring_vec_GetMany,
    hstring_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_(hstring_vec_iter, IIterable_HSTRING, struct hstring_vector,
                     impl_from_vec_IIterable_HSTRING, IIterable_HSTRING_iface, &impl->IVector_HSTRING_iface)

static HRESULT WINAPI hstring_vec_iter_First(IIterable_HSTRING *iface, IIterator_HSTRING **first)
{
    struct hstring_vector *impl = impl_from_vec_IIterable_HSTRING(iface);
    HRESULT hr;

    AcquireSRWLockShared(&impl->lock);
    hr = hstring_iter_create(impl->items, impl->count, first);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IIterable_HSTRINGVtbl hstring_vec_iter_vtbl =
{
    hstring_vec_iter_QueryInterface,
    hstring_vec_iter_AddRef,
    hstring_vec_iter_Release,
    hstring_vec_iter_GetIids,
    hstring_vec_iter_GetRuntimeClassName,
    hstring_vec_iter_GetTrustLevel,
    hstring_vec_iter_First,
};

HRESULT dt_create_hstring_vector(IVector_HSTRING **out)
{
    struct hstring_vector *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IVector_HSTRING_iface.lpVtbl = &hstring_vec_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &hstring_vec_iter_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVector_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IVector_HSTRING_iface;
    return S_OK;
}

/* =====================================================================
 * IVectorView<IStorageItem*> + IIterator<IStorageItem*>
 * ===================================================================== */

struct storage_item_iterator
{
    IIterator_IStorageItem IIterator_IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    IStorageItem **items;
    UINT32 count;
    UINT32 index;
};

static inline struct storage_item_iterator *impl_from_IIterator_IStorageItem(IIterator_IStorageItem *iface)
{
    return CONTAINING_RECORD(iface, struct storage_item_iterator, IIterator_IStorageItem_iface);
}

static HRESULT WINAPI si_iter_QueryInterface(IIterator_IStorageItem *iface, REFIID iid, void **out)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_IStorageItem))
    {
        *out = &impl->IIterator_IStorageItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI si_iter_AddRef(IIterator_IStorageItem *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_IStorageItem(iface)->ref);
}

static ULONG WINAPI si_iter_Release(IIterator_IStorageItem *iface)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IStorageItem_Release(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI si_iter_GetIids(IIterator_IStorageItem *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IIterator_IStorageItem };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI si_iter_GetRuntimeClassName(IIterator_IStorageItem *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.IStorageItem>", name);
}

static HRESULT WINAPI si_iter_GetTrustLevel(IIterator_IStorageItem *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_iter_get_Current(IIterator_IStorageItem *iface, IStorageItem **value)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    *value = impl->items[impl->index];
    if (*value) IStorageItem_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI si_iter_get_HasCurrent(IIterator_IStorageItem *iface, boolean *value)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI si_iter_MoveNext(IIterator_IStorageItem *iface, boolean *value)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);

    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI si_iter_GetMany(IIterator_IStorageItem *iface, UINT32 capacity,
                                      IStorageItem **items, UINT32 *actual)
{
    struct storage_item_iterator *impl = impl_from_IIterator_IStorageItem(iface);
    UINT32 copied = 0;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    while (copied < capacity && impl->index < impl->count)
    {
        items[copied] = impl->items[impl->index];
        if (items[copied]) IStorageItem_AddRef(items[copied]);
        copied++;
        impl->index++;
    }
    *actual = copied;
    return S_OK;
}

static const IIterator_IStorageItemVtbl si_iter_vtbl =
{
    si_iter_QueryInterface,
    si_iter_AddRef,
    si_iter_Release,
    si_iter_GetIids,
    si_iter_GetRuntimeClassName,
    si_iter_GetTrustLevel,
    si_iter_get_Current,
    si_iter_get_HasCurrent,
    si_iter_MoveNext,
    si_iter_GetMany,
};

static HRESULT si_iter_create(IStorageItem *const *items, UINT32 count, IIterator_IStorageItem **out)
{
    struct storage_item_iterator *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IIterator_IStorageItem_iface.lpVtbl = &si_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->items = calloc(count, sizeof(IStorageItem *));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (items[i]) IStorageItem_AddRef(items[i]);
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IIterator_IStorageItem_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IIterator_IStorageItem_iface;
    return S_OK;
}

struct storage_item_vector_view
{
    IVectorView_IStorageItem IVectorView_IStorageItem_iface;
    IIterable_IStorageItem IIterable_IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    IStorageItem **items;
    UINT32 count;
};

static inline struct storage_item_vector_view *impl_from_IVectorView_IStorageItem(IVectorView_IStorageItem *iface)
{
    return CONTAINING_RECORD(iface, struct storage_item_vector_view, IVectorView_IStorageItem_iface);
}

static HRESULT WINAPI si_vv_QueryInterface(IVectorView_IStorageItem *iface, REFIID iid, void **out)
{
    struct storage_item_vector_view *impl = impl_from_IVectorView_IStorageItem(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_IStorageItem))
    {
        *out = &impl->IVectorView_IStorageItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IStorageItem))
    {
        *out = &impl->IIterable_IStorageItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI si_vv_AddRef(IVectorView_IStorageItem *iface)
{
    return InterlockedIncrement(&impl_from_IVectorView_IStorageItem(iface)->ref);
}

static ULONG WINAPI si_vv_Release(IVectorView_IStorageItem *iface)
{
    struct storage_item_vector_view *impl = impl_from_IVectorView_IStorageItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IStorageItem_Release(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI si_vv_GetIids(IVectorView_IStorageItem *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IVectorView_IStorageItem, IID_IIterable_IStorageItem };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI si_vv_GetRuntimeClassName(IVectorView_IStorageItem *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>", name);
}

static HRESULT WINAPI si_vv_GetTrustLevel(IVectorView_IStorageItem *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_vv_GetAt(IVectorView_IStorageItem *iface, UINT32 index, IStorageItem **value)
{
    struct storage_item_vector_view *impl = impl_from_IVectorView_IStorageItem(iface);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    if (*value) IStorageItem_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI si_vv_get_Size(IVectorView_IStorageItem *iface, UINT32 *size)
{
    if (!size) return E_INVALIDARG;
    *size = impl_from_IVectorView_IStorageItem(iface)->count;
    return S_OK;
}

static HRESULT WINAPI si_vv_IndexOf(IVectorView_IStorageItem *iface, IStorageItem *element,
                                    UINT32 *index, BOOLEAN *found)
{
    struct storage_item_vector_view *impl = impl_from_IVectorView_IStorageItem(iface);
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;

    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI si_vv_GetMany(IVectorView_IStorageItem *iface, UINT32 start, UINT32 capacity,
                                    IStorageItem **items, UINT32 *actual)
{
    struct storage_item_vector_view *impl = impl_from_IVectorView_IStorageItem(iface);
    UINT32 copied = 0;

    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;
    if (start > impl->count) return E_BOUNDS;

    while (copied < capacity && start + copied < impl->count)
    {
        items[copied] = impl->items[start + copied];
        if (items[copied]) IStorageItem_AddRef(items[copied]);
        copied++;
    }
    *actual = copied;
    return S_OK;
}

static const IVectorView_IStorageItemVtbl si_vv_vtbl =
{
    si_vv_QueryInterface,
    si_vv_AddRef,
    si_vv_Release,
    si_vv_GetIids,
    si_vv_GetRuntimeClassName,
    si_vv_GetTrustLevel,
    si_vv_GetAt,
    si_vv_get_Size,
    si_vv_IndexOf,
    si_vv_GetMany,
};

DEFINE_IINSPECTABLE(si_vv_iter, IIterable_IStorageItem, struct storage_item_vector_view, IVectorView_IStorageItem_iface)

static HRESULT WINAPI si_vv_iter_First(IIterable_IStorageItem *iface, IIterator_IStorageItem **first)
{
    struct storage_item_vector_view *impl = impl_from_IIterable_IStorageItem(iface);
    return si_iter_create(impl->items, impl->count, first);
}

static const IIterable_IStorageItemVtbl si_vv_iter_vtbl =
{
    si_vv_iter_QueryInterface,
    si_vv_iter_AddRef,
    si_vv_iter_Release,
    si_vv_iter_GetIids,
    si_vv_iter_GetRuntimeClassName,
    si_vv_iter_GetTrustLevel,
    si_vv_iter_First,
};

HRESULT dt_create_storage_item_vector_view(IStorageItem *const *items, UINT32 count,
                                           IVectorView_IStorageItem **out)
{
    struct storage_item_vector_view *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IVectorView_IStorageItem_iface.lpVtbl = &si_vv_vtbl;
    impl->IIterable_IStorageItem_iface.lpVtbl = &si_vv_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        impl->items = calloc(count, sizeof(IStorageItem *));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (items[i]) IStorageItem_AddRef(items[i]);
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_IStorageItem_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IVectorView_IStorageItem_iface;
    return S_OK;
}

/* =====================================================================
 * Empty IVectorView<ClipboardHistoryItem*>
 * ===================================================================== */

struct history_item_iterator
{
    IIterator_ClipboardHistoryItem IIterator_ClipboardHistoryItem_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct history_item_iterator *impl_from_IIterator_ClipboardHistoryItem(IIterator_ClipboardHistoryItem *iface)
{
    return CONTAINING_RECORD(iface, struct history_item_iterator, IIterator_ClipboardHistoryItem_iface);
}

static HRESULT WINAPI hi_iter_QueryInterface(IIterator_ClipboardHistoryItem *iface, REFIID iid, void **out)
{
    struct history_item_iterator *impl = impl_from_IIterator_ClipboardHistoryItem(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_ClipboardHistoryItem))
    {
        *out = &impl->IIterator_ClipboardHistoryItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hi_iter_AddRef(IIterator_ClipboardHistoryItem *iface)
{
    return InterlockedIncrement(&impl_from_IIterator_ClipboardHistoryItem(iface)->ref);
}

static ULONG WINAPI hi_iter_Release(IIterator_ClipboardHistoryItem *iface)
{
    struct history_item_iterator *impl = impl_from_IIterator_ClipboardHistoryItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hi_iter_GetIids(IIterator_ClipboardHistoryItem *iface, ULONG *count, IID **iids)
{
    const IID list[1] = { IID_IIterator_ClipboardHistoryItem };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hi_iter_GetRuntimeClassName(IIterator_ClipboardHistoryItem *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.DataTransfer.ClipboardHistoryItem>", name);
}

static HRESULT WINAPI hi_iter_GetTrustLevel(IIterator_ClipboardHistoryItem *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hi_iter_get_Current(IIterator_ClipboardHistoryItem *iface, IClipboardHistoryItem **value)
{
    if (value) *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI hi_iter_get_HasCurrent(IIterator_ClipboardHistoryItem *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI hi_iter_MoveNext(IIterator_ClipboardHistoryItem *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI hi_iter_GetMany(IIterator_ClipboardHistoryItem *iface, UINT32 capacity,
                                      IClipboardHistoryItem **items, UINT32 *actual)
{
    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IIterator_ClipboardHistoryItemVtbl hi_iter_vtbl =
{
    hi_iter_QueryInterface,
    hi_iter_AddRef,
    hi_iter_Release,
    hi_iter_GetIids,
    hi_iter_GetRuntimeClassName,
    hi_iter_GetTrustLevel,
    hi_iter_get_Current,
    hi_iter_get_HasCurrent,
    hi_iter_MoveNext,
    hi_iter_GetMany,
};

struct history_item_vector_view
{
    IVectorView_ClipboardHistoryItem IVectorView_ClipboardHistoryItem_iface;
    IIterable_ClipboardHistoryItem IIterable_ClipboardHistoryItem_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct history_item_vector_view *impl_from_IVectorView_ClipboardHistoryItem(IVectorView_ClipboardHistoryItem *iface)
{
    return CONTAINING_RECORD(iface, struct history_item_vector_view, IVectorView_ClipboardHistoryItem_iface);
}

static HRESULT WINAPI hi_vv_QueryInterface(IVectorView_ClipboardHistoryItem *iface, REFIID iid, void **out)
{
    struct history_item_vector_view *impl = impl_from_IVectorView_ClipboardHistoryItem(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_ClipboardHistoryItem))
    {
        *out = &impl->IVectorView_ClipboardHistoryItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_ClipboardHistoryItem))
    {
        *out = &impl->IIterable_ClipboardHistoryItem_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hi_vv_AddRef(IVectorView_ClipboardHistoryItem *iface)
{
    return InterlockedIncrement(&impl_from_IVectorView_ClipboardHistoryItem(iface)->ref);
}

static ULONG WINAPI hi_vv_Release(IVectorView_ClipboardHistoryItem *iface)
{
    struct history_item_vector_view *impl = impl_from_IVectorView_ClipboardHistoryItem(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&dt_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hi_vv_GetIids(IVectorView_ClipboardHistoryItem *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IVectorView_ClipboardHistoryItem, IID_IIterable_ClipboardHistoryItem };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hi_vv_GetRuntimeClassName(IVectorView_ClipboardHistoryItem *iface, HSTRING *name)
{
    return dt_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.DataTransfer.ClipboardHistoryItem>", name);
}

static HRESULT WINAPI hi_vv_GetTrustLevel(IVectorView_ClipboardHistoryItem *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hi_vv_GetAt(IVectorView_ClipboardHistoryItem *iface, UINT32 index,
                                  IClipboardHistoryItem **value)
{
    if (value) *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI hi_vv_get_Size(IVectorView_ClipboardHistoryItem *iface, UINT32 *size)
{
    if (!size) return E_INVALIDARG;
    *size = 0;
    return S_OK;
}

static HRESULT WINAPI hi_vv_IndexOf(IVectorView_ClipboardHistoryItem *iface, IClipboardHistoryItem *element,
                                    UINT32 *index, BOOLEAN *found)
{
    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI hi_vv_GetMany(IVectorView_ClipboardHistoryItem *iface, UINT32 start, UINT32 capacity,
                                    IClipboardHistoryItem **items, UINT32 *actual)
{
    if (!actual || (capacity && !items)) return E_INVALIDARG;
    *actual = 0;
    if (start > 0) return E_BOUNDS;
    return S_OK;
}

static const IVectorView_ClipboardHistoryItemVtbl hi_vv_vtbl =
{
    hi_vv_QueryInterface,
    hi_vv_AddRef,
    hi_vv_Release,
    hi_vv_GetIids,
    hi_vv_GetRuntimeClassName,
    hi_vv_GetTrustLevel,
    hi_vv_GetAt,
    hi_vv_get_Size,
    hi_vv_IndexOf,
    hi_vv_GetMany,
};

DEFINE_IINSPECTABLE(hi_vv_iter, IIterable_ClipboardHistoryItem, struct history_item_vector_view, IVectorView_ClipboardHistoryItem_iface)

static HRESULT WINAPI hi_vv_iter_First(IIterable_ClipboardHistoryItem *iface,
                                       IIterator_ClipboardHistoryItem **first)
{
    struct history_item_iterator *iter;

    if (!first) return E_INVALIDARG;
    *first = NULL;
    iter = calloc(1, sizeof(*iter));
    if (!iter) return E_OUTOFMEMORY;

    iter->IIterator_ClipboardHistoryItem_iface.lpVtbl = &hi_iter_vtbl;
    iter->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&iter->IIterator_ClipboardHistoryItem_iface, &iter->ftm);
    InterlockedIncrement(&dt_module_ref);
    *first = &iter->IIterator_ClipboardHistoryItem_iface;
    return S_OK;
}

static const IIterable_ClipboardHistoryItemVtbl hi_vv_iter_vtbl =
{
    hi_vv_iter_QueryInterface,
    hi_vv_iter_AddRef,
    hi_vv_iter_Release,
    hi_vv_iter_GetIids,
    hi_vv_iter_GetRuntimeClassName,
    hi_vv_iter_GetTrustLevel,
    hi_vv_iter_First,
};

HRESULT dt_create_history_item_vector_view(IVectorView_ClipboardHistoryItem **out)
{
    struct history_item_vector_view *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IVectorView_ClipboardHistoryItem_iface.lpVtbl = &hi_vv_vtbl;
    impl->IIterable_ClipboardHistoryItem_iface.lpVtbl = &hi_vv_iter_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_ClipboardHistoryItem_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IVectorView_ClipboardHistoryItem_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<T> implementations
 * ===================================================================== */

#define DEFINE_ASYNC_OP_COMMON(pfx, op_iface, handler_iface, op_iid, rcn_wstr, val_type, free_stmt, copy_stmt) \
struct pfx##_op                                                                                \
{                                                                                              \
    op_iface op_iface##_iface;                                                                 \
    IAsyncInfo IAsyncInfo_iface;                                                               \
    IUnknown *ftm;                                                                             \
    LONG ref;                                                                                  \
    SRWLOCK lock;                                                                              \
    UINT32 id;                                                                                 \
    HRESULT error_code;                                                                        \
    AsyncStatus status;                                                                        \
    BOOL closed;                                                                               \
    BOOL handler_set;                                                                          \
    handler_iface *handler;                                                                    \
    val_type result;                                                                           \
};                                                                                             \
                                                                                               \
static inline struct pfx##_op *pfx##_from_op(op_iface *iface)                                  \
{                                                                                              \
    return CONTAINING_RECORD(iface, struct pfx##_op, op_iface##_iface);                        \
}                                                                                              \
                                                                                               \
static inline struct pfx##_op *pfx##_from_info(IAsyncInfo *iface)                              \
{                                                                                              \
    return CONTAINING_RECORD(iface, struct pfx##_op, IAsyncInfo_iface);                        \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_QueryInterface(op_iface *iface, REFIID iid, void **out)            \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_op(iface);                                              \
    if (!out) return E_POINTER;                                                                \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||              \
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &(op_iid)))                    \
    {                                                                                          \
        *out = &impl->op_iface##_iface;                                                        \
        InterlockedIncrement(&impl->ref);                                                      \
        return S_OK;                                                                           \
    }                                                                                          \
    if (IsEqualGUID(iid, &IID_IAsyncInfo))                                                     \
    {                                                                                          \
        *out = &impl->IAsyncInfo_iface;                                                        \
        InterlockedIncrement(&impl->ref);                                                      \
        return S_OK;                                                                           \
    }                                                                                          \
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)                                          \
        return IUnknown_QueryInterface(impl->ftm, iid, out);                                   \
    *out = NULL;                                                                               \
    return E_NOINTERFACE;                                                                      \
}                                                                                              \
                                                                                               \
static ULONG WINAPI pfx##_AddRef(op_iface *iface)                                              \
{                                                                                              \
    return InterlockedIncrement(&pfx##_from_op(iface)->ref);                                   \
}                                                                                              \
                                                                                               \
static ULONG WINAPI pfx##_Release(op_iface *iface)                                             \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_op(iface);                                              \
    ULONG ref = InterlockedDecrement(&impl->ref);                                              \
    if (!ref)                                                                                  \
    {                                                                                          \
        free_stmt;                                                                             \
        if (impl->handler) handler_iface##_Release(impl->handler);                             \
        if (impl->ftm) IUnknown_Release(impl->ftm);                                            \
        free(impl);                                                                            \
        InterlockedDecrement(&dt_module_ref);                                                  \
    }                                                                                          \
    return ref;                                                                                \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_GetIids(op_iface *iface, ULONG *count, IID **iids)                 \
{                                                                                              \
    const IID list[2] = { op_iid, IID_IAsyncInfo };                                            \
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);                                 \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_GetRuntimeClassName(op_iface *iface, HSTRING *name)                \
{                                                                                              \
    return dt_create_hstring_from_wstr(rcn_wstr, name);                                        \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_GetTrustLevel(op_iface *iface, TrustLevel *level)                  \
{                                                                                              \
    if (!level) return E_INVALIDARG;                                                           \
    *level = BaseTrust;                                                                        \
    return S_OK;                                                                               \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_put_Completed(op_iface *iface, handler_iface *handler)             \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_op(iface);                                              \
    AsyncStatus st;                                                                            \
    AcquireSRWLockExclusive(&impl->lock);                                                      \
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }            \
    if (impl->handler_set)                                                                     \
    {                                                                                          \
        ReleaseSRWLockExclusive(&impl->lock);                                                  \
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;                                                  \
    }                                                                                          \
    impl->handler_set = TRUE;                                                                  \
    impl->handler = handler;                                                                   \
    if (handler) handler_iface##_AddRef(handler);                                              \
    st = impl->status;                                                                         \
    ReleaseSRWLockExclusive(&impl->lock);                                                      \
    if (handler)                                                                               \
    {                                                                                          \
        op_iface##_AddRef(iface);                                                              \
        handler_iface##_AddRef(handler);                                                       \
        handler_iface##_Invoke(handler, iface, st);                                            \
        handler_iface##_Release(handler);                                                      \
        op_iface##_Release(iface);                                                             \
    }                                                                                          \
    return S_OK;                                                                               \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_get_Completed(op_iface *iface, handler_iface **handler)            \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_op(iface);                                              \
    if (!handler) return E_INVALIDARG;                                                         \
    *handler = NULL;                                                                           \
    AcquireSRWLockShared(&impl->lock);                                                         \
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }               \
    *handler = impl->handler;                                                                  \
    if (*handler) handler_iface##_AddRef(*handler);                                            \
    ReleaseSRWLockShared(&impl->lock);                                                         \
    return S_OK;                                                                               \
}                                                                                              \
                                                                                               \
static HRESULT WINAPI pfx##_GetResults(op_iface *iface, val_type *out_val)                     \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_op(iface);                                              \
    HRESULT hr;                                                                                \
    if (!out_val) return E_INVALIDARG;                                                         \
    memset(out_val, 0, sizeof(*out_val));                                                      \
    AcquireSRWLockShared(&impl->lock);                                                         \
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }               \
    if (FAILED(impl->error_code))                                                              \
    {                                                                                          \
        hr = impl->error_code;                                                                 \
        ReleaseSRWLockShared(&impl->lock);                                                     \
        return hr;                                                                             \
    }                                                                                          \
    hr = S_OK;                                                                                 \
    copy_stmt;                                                                                 \
    ReleaseSRWLockShared(&impl->lock);                                                         \
    return hr;                                                                                 \
}                                                                                              \
                                                                                               \
static const op_iface##Vtbl pfx##_vtbl =                                                       \
{                                                                                              \
    pfx##_QueryInterface, pfx##_AddRef, pfx##_Release,                                         \
    pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel,                             \
    pfx##_put_Completed, pfx##_get_Completed, pfx##_GetResults,                                \
};                                                                                             \
                                                                                               \
static HRESULT WINAPI pfx##_info_QI(IAsyncInfo *i, REFIID iid, void **o)                       \
{                                                                                              \
    return pfx##_QueryInterface(&pfx##_from_info(i)->op_iface##_iface, iid, o);                \
}                                                                                              \
static ULONG WINAPI pfx##_info_AddRef(IAsyncInfo *i)                                           \
{                                                                                              \
    return pfx##_AddRef(&pfx##_from_info(i)->op_iface##_iface);                                \
}                                                                                              \
static ULONG WINAPI pfx##_info_Release(IAsyncInfo *i)                                          \
{                                                                                              \
    return pfx##_Release(&pfx##_from_info(i)->op_iface##_iface);                               \
}                                                                                              \
static HRESULT WINAPI pfx##_info_GetIids(IAsyncInfo *i, ULONG *c, IID **id)                    \
{                                                                                              \
    return pfx##_GetIids(&pfx##_from_info(i)->op_iface##_iface, c, id);                        \
}                                                                                              \
static HRESULT WINAPI pfx##_info_GetRCN(IAsyncInfo *i, HSTRING *n)                             \
{                                                                                              \
    return pfx##_GetRuntimeClassName(&pfx##_from_info(i)->op_iface##_iface, n);                \
}                                                                                              \
static HRESULT WINAPI pfx##_info_GetTL(IAsyncInfo *i, TrustLevel *l)                           \
{                                                                                              \
    return pfx##_GetTrustLevel(&pfx##_from_info(i)->op_iface##_iface, l);                      \
}                                                                                              \
static HRESULT WINAPI pfx##_info_get_Id(IAsyncInfo *i, UINT32 *id)                             \
{                                                                                              \
    if (!id) return E_INVALIDARG;                                                              \
    *id = pfx##_from_info(i)->id;                                                              \
    return S_OK;                                                                               \
}                                                                                              \
static HRESULT WINAPI pfx##_info_get_Status(IAsyncInfo *i, AsyncStatus *s)                     \
{                                                                                              \
    if (!s) return E_INVALIDARG;                                                               \
    *s = pfx##_from_info(i)->status;                                                           \
    return S_OK;                                                                               \
}                                                                                              \
static HRESULT WINAPI pfx##_info_get_ErrorCode(IAsyncInfo *i, HRESULT *e)                      \
{                                                                                              \
    if (!e) return E_INVALIDARG;                                                               \
    *e = pfx##_from_info(i)->error_code;                                                       \
    return S_OK;                                                                               \
}                                                                                              \
static HRESULT WINAPI pfx##_info_Cancel(IAsyncInfo *i) { return S_OK; }                        \
static HRESULT WINAPI pfx##_info_Close(IAsyncInfo *i)                                          \
{                                                                                              \
    struct pfx##_op *impl = pfx##_from_info(i);                                                \
    AcquireSRWLockExclusive(&impl->lock);                                                      \
    impl->closed = TRUE;                                                                       \
    ReleaseSRWLockExclusive(&impl->lock);                                                      \
    return S_OK;                                                                               \
}                                                                                              \
                                                                                               \
static const IAsyncInfoVtbl pfx##_info_vtbl =                                                  \
{                                                                                              \
    pfx##_info_QI, pfx##_info_AddRef, pfx##_info_Release,                                      \
    pfx##_info_GetIids, pfx##_info_GetRCN, pfx##_info_GetTL,                                   \
    pfx##_info_get_Id, pfx##_info_get_Status, pfx##_info_get_ErrorCode,                        \
    pfx##_info_Cancel, pfx##_info_Close,                                                       \
};

DEFINE_ASYNC_OP_COMMON(
    ao_hstring,
    IAsyncOperation_HSTRING,
    IAsyncOperationCompletedHandler_HSTRING,
    IID_IAsyncOperation_HSTRING,
    L"Windows.Foundation.IAsyncOperation`1<String>",
    HSTRING,
    WindowsDeleteString(impl->result),
    hr = dt_dup_hstring(impl->result, out_val)
)

HRESULT dt_create_async_op_hstring(HRESULT hr_res, HSTRING value, IAsyncOperation_HSTRING **out)
{
    struct ao_hstring_op *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res))
    {
        hr = dt_dup_hstring(value, &impl->result);
        if (FAILED(hr))
        {
            free(impl);
            return hr;
        }
    }

    impl->IAsyncOperation_HSTRING_iface.lpVtbl = &ao_hstring_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_hstring_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_HSTRING_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_insp,
    IAsyncOperation_IInspectable,
    IAsyncOperationCompletedHandler_IInspectable,
    IID_IAsyncOperation_IInspectable,
    L"Windows.Foundation.IAsyncOperation`1<Object>",
    IInspectable *,
    do { if (impl->result) IInspectable_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IInspectable_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_inspectable(HRESULT hr_res, IInspectable *value,
                                       IAsyncOperation_IInspectable **out)
{
    struct ao_insp_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IInspectable_AddRef(value);
    }

    impl->IAsyncOperation_IInspectable_iface.lpVtbl = &ao_insp_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_insp_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_IInspectable_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_IInspectable_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_uri,
    IAsyncOperation_Uri,
    IAsyncOperationCompletedHandler_Uri,
    IID_IAsyncOperation_Uri,
    L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Uri>",
    IUriRuntimeClass *,
    do { if (impl->result) IUriRuntimeClass_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IUriRuntimeClass_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_uri(HRESULT hr_res, IUriRuntimeClass *value, IAsyncOperation_Uri **out)
{
    struct ao_uri_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IUriRuntimeClass_AddRef(value);
    }

    impl->IAsyncOperation_Uri_iface.lpVtbl = &ao_uri_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_uri_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_Uri_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_Uri_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_streamref,
    IAsyncOperation_RandomAccessStreamReference,
    IAsyncOperationCompletedHandler_RandomAccessStreamReference,
    IID_IAsyncOperation_RandomAccessStreamReference,
    L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.RandomAccessStreamReference>",
    IRandomAccessStreamReference *,
    do { if (impl->result) IRandomAccessStreamReference_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IRandomAccessStreamReference_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_stream_ref(HRESULT hr_res, IRandomAccessStreamReference *value,
                                      IAsyncOperation_RandomAccessStreamReference **out)
{
    struct ao_streamref_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IRandomAccessStreamReference_AddRef(value);
    }

    impl->IAsyncOperation_RandomAccessStreamReference_iface.lpVtbl = &ao_streamref_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_streamref_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_RandomAccessStreamReference_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_RandomAccessStreamReference_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_storage_items,
    IAsyncOperation_IVectorView_IStorageItem,
    IAsyncOperationCompletedHandler_IVectorView_IStorageItem,
    IID_IAsyncOperation_IVectorView_IStorageItem,
    L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>>",
    IVectorView_IStorageItem *,
    do { if (impl->result) IVectorView_IStorageItem_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IVectorView_IStorageItem_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_storage_items(HRESULT hr_res, IVectorView_IStorageItem *value,
                                         IAsyncOperation_IVectorView_IStorageItem **out)
{
    struct ao_storage_items_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IVectorView_IStorageItem_AddRef(value);
    }

    impl->IAsyncOperation_IVectorView_IStorageItem_iface.lpVtbl = &ao_storage_items_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_storage_items_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_IVectorView_IStorageItem_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_IVectorView_IStorageItem_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_resmap,
    IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference,
    IAsyncOperationCompletedHandler_IMapView_HSTRING_RandomAccessStreamReference,
    IID_IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference,
    L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IMapView`2<String, Windows.Storage.Streams.RandomAccessStreamReference>>",
    IMapView_HSTRING_RandomAccessStreamReference *,
    do { if (impl->result) IMapView_HSTRING_RandomAccessStreamReference_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IMapView_HSTRING_RandomAccessStreamReference_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_resource_map(HRESULT hr_res,
                                        IMapView_HSTRING_RandomAccessStreamReference *value,
                                        IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference **out)
{
    struct ao_resmap_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IMapView_HSTRING_RandomAccessStreamReference_AddRef(value);
    }

    impl->IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference_iface.lpVtbl = &ao_resmap_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_resmap_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_prot,
    IAsyncOperation_ProtectionPolicyEvaluationResult,
    IAsyncOperationCompletedHandler_ProtectionPolicyEvaluationResult,
    IID_IAsyncOperation_ProtectionPolicyEvaluationResult,
    L"Windows.Foundation.IAsyncOperation`1<Windows.Security.EnterpriseData.ProtectionPolicyEvaluationResult>",
    ProtectionPolicyEvaluationResult,
    do {} while (0),
    *out_val = impl->result
)

HRESULT dt_create_async_op_protection_policy(HRESULT hr_res,
                                             ProtectionPolicyEvaluationResult value,
                                             IAsyncOperation_ProtectionPolicyEvaluationResult **out)
{
    struct ao_prot_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    impl->IAsyncOperation_ProtectionPolicyEvaluationResult_iface.lpVtbl = &ao_prot_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_prot_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = value;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_ProtectionPolicyEvaluationResult_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_ProtectionPolicyEvaluationResult_iface;
    return S_OK;
}

DEFINE_ASYNC_OP_COMMON(
    ao_history,
    IAsyncOperation_ClipboardHistoryItemsResult,
    IAsyncOperationCompletedHandler_ClipboardHistoryItemsResult,
    IID_IAsyncOperation_ClipboardHistoryItemsResult,
    L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.DataTransfer.ClipboardHistoryItemsResult>",
    IClipboardHistoryItemsResult *,
    do { if (impl->result) IClipboardHistoryItemsResult_Release(impl->result); } while (0),
    do { *out_val = impl->result; if (*out_val) IClipboardHistoryItemsResult_AddRef(*out_val); } while (0)
)

HRESULT dt_create_async_op_clipboard_history(HRESULT hr_res,
                                             IClipboardHistoryItemsResult *value,
                                             IAsyncOperation_ClipboardHistoryItemsResult **out)
{
    struct ao_history_op *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (SUCCEEDED(hr_res) && value)
    {
        impl->result = value;
        IClipboardHistoryItemsResult_AddRef(value);
    }

    impl->IAsyncOperation_ClipboardHistoryItemsResult_iface.lpVtbl = &ao_history_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ao_history_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&dt_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_ClipboardHistoryItemsResult_iface, &impl->ftm);
    InterlockedIncrement(&dt_module_ref);
    *out = &impl->IAsyncOperation_ClipboardHistoryItemsResult_iface;
    return S_OK;
}

/* =====================================================================
 * StandardDataFormats (Statics 1..3)
 * ===================================================================== */

struct standard_data_formats_statics
{
    IActivationFactory IActivationFactory_iface;
    IStandardDataFormatsStatics IStandardDataFormatsStatics_iface;
    IStandardDataFormatsStatics2 IStandardDataFormatsStatics2_iface;
    IStandardDataFormatsStatics3 IStandardDataFormatsStatics3_iface;
    LONG ref;
};

static inline struct standard_data_formats_statics *sdf_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct standard_data_formats_statics, IActivationFactory_iface);
}

static HRESULT WINAPI sdf_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct standard_data_formats_statics *impl = sdf_from_factory(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStandardDataFormatsStatics))
    {
        *out = &impl->IStandardDataFormatsStatics_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStandardDataFormatsStatics2))
    {
        *out = &impl->IStandardDataFormatsStatics2_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStandardDataFormatsStatics3))
    {
        *out = &impl->IStandardDataFormatsStatics3_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sdf_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&sdf_from_factory(iface)->ref);
}

static ULONG WINAPI sdf_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&sdf_from_factory(iface)->ref);
}

static HRESULT WINAPI sdf_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[4] =
    {
        IID_IActivationFactory,
        IID_IStandardDataFormatsStatics,
        IID_IStandardDataFormatsStatics2,
        IID_IStandardDataFormatsStatics3,
    };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI sdf_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI sdf_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sdf_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl sdf_factory_vtbl =
{
    sdf_factory_QueryInterface,
    sdf_factory_AddRef,
    sdf_factory_Release,
    sdf_factory_GetIids,
    sdf_factory_GetRuntimeClassName,
    sdf_factory_GetTrustLevel,
    sdf_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(sdf_statics, IStandardDataFormatsStatics, struct standard_data_formats_statics, IActivationFactory_iface)

static HRESULT WINAPI sdf_get_Text(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_TEXT, value);
}

static HRESULT WINAPI sdf_get_Uri(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_URI, value);
}

static HRESULT WINAPI sdf_get_Html(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_HTML, value);
}

static HRESULT WINAPI sdf_get_Rtf(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_RTF, value);
}

static HRESULT WINAPI sdf_get_Bitmap(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_BITMAP, value);
}

static HRESULT WINAPI sdf_get_StorageItems(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_STORAGE_ITEMS, value);
}

static const IStandardDataFormatsStaticsVtbl sdf_statics_vtbl =
{
    sdf_statics_QueryInterface,
    sdf_statics_AddRef,
    sdf_statics_Release,
    sdf_statics_GetIids,
    sdf_statics_GetRuntimeClassName,
    sdf_statics_GetTrustLevel,
    sdf_get_Text,
    sdf_get_Uri,
    sdf_get_Html,
    sdf_get_Rtf,
    sdf_get_Bitmap,
    sdf_get_StorageItems,
};

DEFINE_IINSPECTABLE(sdf_statics2, IStandardDataFormatsStatics2, struct standard_data_formats_statics, IActivationFactory_iface)

static HRESULT WINAPI sdf_get_WebLink(IStandardDataFormatsStatics2 *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_WEBLINK, value);
}

static HRESULT WINAPI sdf_get_ApplicationLink(IStandardDataFormatsStatics2 *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_APPLINK, value);
}

static const IStandardDataFormatsStatics2Vtbl sdf_statics2_vtbl =
{
    sdf_statics2_QueryInterface,
    sdf_statics2_AddRef,
    sdf_statics2_Release,
    sdf_statics2_GetIids,
    sdf_statics2_GetRuntimeClassName,
    sdf_statics2_GetTrustLevel,
    sdf_get_WebLink,
    sdf_get_ApplicationLink,
};

DEFINE_IINSPECTABLE(sdf_statics3, IStandardDataFormatsStatics3, struct standard_data_formats_statics, IActivationFactory_iface)

static HRESULT WINAPI sdf_get_UserActivityJsonArray(IStandardDataFormatsStatics3 *iface, HSTRING *value)
{
    return dt_create_hstring_from_wstr(DT_FMT_USER_ACTIVITY, value);
}

static const IStandardDataFormatsStatics3Vtbl sdf_statics3_vtbl =
{
    sdf_statics3_QueryInterface,
    sdf_statics3_AddRef,
    sdf_statics3_Release,
    sdf_statics3_GetIids,
    sdf_statics3_GetRuntimeClassName,
    sdf_statics3_GetTrustLevel,
    sdf_get_UserActivityJsonArray,
};

static struct standard_data_formats_statics sdf_statics_singleton =
{
    { &sdf_factory_vtbl },
    { &sdf_statics_vtbl },
    { &sdf_statics2_vtbl },
    { &sdf_statics3_vtbl },
    1,
};

IActivationFactory *standard_data_formats_factory = &sdf_statics_singleton.IActivationFactory_iface;

/* =====================================================================
 * HtmlFormatHelper (CF_HTML v0.9)
 * ===================================================================== */

static int ascii_tolower(int c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static const char *find_substr_ci(const char *haystack, size_t hay_len, const char *needle)
{
    size_t needle_len = strlen(needle);
    size_t i, j;

    if (!needle_len || needle_len > hay_len) return NULL;
    for (i = 0; i <= hay_len - needle_len; i++)
    {
        for (j = 0; j < needle_len; j++)
        {
            if (ascii_tolower((unsigned char)haystack[i + j]) !=
                ascii_tolower((unsigned char)needle[j]))
                break;
        }
        if (j == needle_len) return haystack + i;
    }
    return NULL;
}

static BOOL parse_cf_html_offset(const char *buf, size_t len, const char *key, size_t *out_val)
{
    const char *p = find_substr_ci(buf, len, key);
    size_t val = 0;
    BOOL has_digit = FALSE;

    if (!p) return FALSE;
    p += strlen(key);
    while (p < buf + len && (*p == ' ' || *p == '\t')) p++;
    while (p < buf + len && *p >= '0' && *p <= '9')
    {
        val = val * 10 + (size_t)(*p - '0');
        has_digit = TRUE;
        p++;
    }
    if (!has_digit) return FALSE;
    *out_val = val;
    return TRUE;
}

static BOOL is_tag_delim(char c)
{
    return c == '>' || c == '/' || c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char *strip_script_elements(const char *src, size_t src_len, size_t *out_len)
{
    char *dst = malloc(src_len + 1);
    size_t i = 0, w = 0;

    if (!dst) return NULL;

    while (i < src_len)
    {
        if (src[i] == '<' && i + 7 <= src_len &&
            ascii_tolower((unsigned char)src[i + 1]) == 's' &&
            ascii_tolower((unsigned char)src[i + 2]) == 'c' &&
            ascii_tolower((unsigned char)src[i + 3]) == 'r' &&
            ascii_tolower((unsigned char)src[i + 4]) == 'i' &&
            ascii_tolower((unsigned char)src[i + 5]) == 'p' &&
            ascii_tolower((unsigned char)src[i + 6]) == 't' &&
            (i + 7 == src_len || is_tag_delim(src[i + 7])))
        {
            const char *open_end = NULL;
            const char *close_tag = NULL;
            size_t j = i + 7;

            while (j < src_len && src[j] != '>') j++;
            if (j >= src_len) break;
            open_end = src + j;

            /* Self-closing <script ... /> */
            if (j > i + 7 && src[j - 1] == '/')
            {
                i = j + 1;
                continue;
            }

            close_tag = find_substr_ci(open_end + 1, src_len - (size_t)(open_end + 1 - src), "</script");
            if (!close_tag) break;

            j = (size_t)(close_tag - src) + 8;
            while (j < src_len && src[j] != '>') j++;
            i = (j < src_len) ? (j + 1) : src_len;
            continue;
        }
        dst[w++] = src[i++];
    }

    dst[w] = '\0';
    *out_len = w;
    return dst;
}

struct html_format_helper_statics
{
    IActivationFactory IActivationFactory_iface;
    IHtmlFormatHelperStatics IHtmlFormatHelperStatics_iface;
    LONG ref;
};

static inline struct html_format_helper_statics *hfh_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct html_format_helper_statics, IActivationFactory_iface);
}

static HRESULT WINAPI hfh_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct html_format_helper_statics *impl = hfh_from_factory(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IHtmlFormatHelperStatics))
    {
        *out = &impl->IHtmlFormatHelperStatics_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hfh_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&hfh_from_factory(iface)->ref);
}

static ULONG WINAPI hfh_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&hfh_from_factory(iface)->ref);
}

static HRESULT WINAPI hfh_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IActivationFactory, IID_IHtmlFormatHelperStatics };
    return dt_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI hfh_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI hfh_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hfh_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl hfh_factory_vtbl =
{
    hfh_factory_QueryInterface,
    hfh_factory_AddRef,
    hfh_factory_Release,
    hfh_factory_GetIids,
    hfh_factory_GetRuntimeClassName,
    hfh_factory_GetTrustLevel,
    hfh_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(hfh_statics, IHtmlFormatHelperStatics, struct html_format_helper_statics, IActivationFactory_iface)

static HRESULT WINAPI hfh_GetStaticFragment(IHtmlFormatHelperStatics *iface,
                                            HSTRING html_format, HSTRING *html_fragment)
{
    static const char start_marker[] = "<!--StartFragment-->";
    static const char end_marker[] = "<!--EndFragment-->";
    const WCHAR *raw;
    UINT32 raw_len = 0;
    int utf8_len, wlen;
    char *utf8_buf = NULL, *clean_buf = NULL;
    WCHAR *wbuf = NULL;
    const char *frag_start = NULL;
    const char *frag_end = NULL;
    const char *m_start, *m_end;
    size_t start_off = 0, end_off = 0, frag_len = 0, clean_len = 0;
    HRESULT hr = S_OK;

    TRACE("iface %p, html_format %s, html_fragment %p.\n",
          iface, debugstr_hstring(html_format), html_fragment);

    if (!html_fragment) return E_INVALIDARG;
    *html_fragment = NULL;

    if (!html_format || WindowsIsStringEmpty(html_format))
        return S_OK;

    raw = WindowsGetStringRawBuffer(html_format, &raw_len);
    utf8_len = WideCharToMultiByte(CP_UTF8, 0, raw, (int)raw_len, NULL, 0, NULL, NULL);
    if (utf8_len <= 0) return S_OK;

    utf8_buf = malloc((size_t)utf8_len + 1);
    if (!utf8_buf) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, 0, raw, (int)raw_len, utf8_buf, utf8_len, NULL, NULL);
    utf8_buf[utf8_len] = '\0';

    m_start = find_substr_ci(utf8_buf, (size_t)utf8_len, start_marker);
    if (m_start)
    {
        const char *after = m_start + sizeof(start_marker) - 1;
        m_end = find_substr_ci(after, (size_t)(utf8_buf + utf8_len - after), end_marker);
        if (m_end)
        {
            frag_start = after;
            frag_end = m_end;
        }
    }

    if (!frag_start)
    {
        if (parse_cf_html_offset(utf8_buf, (size_t)utf8_len, "StartFragment:", &start_off) &&
            parse_cf_html_offset(utf8_buf, (size_t)utf8_len, "EndFragment:", &end_off) &&
            start_off <= end_off && end_off <= (size_t)utf8_len)
        {
            frag_start = utf8_buf + start_off;
            frag_end = utf8_buf + end_off;
        }
        else
        {
            frag_start = utf8_buf;
            frag_end = utf8_buf + utf8_len;
        }
    }

    frag_len = (size_t)(frag_end - frag_start);
    clean_buf = strip_script_elements(frag_start, frag_len, &clean_len);
    free(utf8_buf);
    if (!clean_buf) return E_OUTOFMEMORY;

    if (clean_len > 0)
    {
        wlen = MultiByteToWideChar(CP_UTF8, 0, clean_buf, (int)clean_len, NULL, 0);
        if (wlen > 0)
        {
            wbuf = malloc((size_t)wlen * sizeof(WCHAR));
            if (!wbuf)
            {
                free(clean_buf);
                return E_OUTOFMEMORY;
            }
            MultiByteToWideChar(CP_UTF8, 0, clean_buf, (int)clean_len, wbuf, wlen);
            hr = WindowsCreateString(wbuf, (UINT32)wlen, html_fragment);
            free(wbuf);
        }
    }

    free(clean_buf);
    return hr;
}

static HRESULT WINAPI hfh_CreateHtmlFormat(IHtmlFormatHelperStatics *iface,
                                           HSTRING html_fragment, HSTRING *html_format)
{
    static const char prefix[] = "<html>\r\n<body>\r\n<!--StartFragment-->";
    static const char suffix[] = "<!--EndFragment-->\r\n</body>\r\n</html>";
    const WCHAR *raw = NULL;
    UINT32 raw_len = 0;
    int frag_utf8_len = 0, wlen;
    char *frag_utf8 = NULL;
    char *out_utf8 = NULL;
    WCHAR *wbuf = NULL;
    unsigned int start_html, end_html, start_frag, end_frag;
    int hdr_len;
    size_t total_len;
    HRESULT hr = S_OK;

    TRACE("iface %p, html_fragment %s, html_format %p.\n",
          iface, debugstr_hstring(html_fragment), html_format);

    if (!html_format) return E_INVALIDARG;
    *html_format = NULL;

    if (html_fragment && !WindowsIsStringEmpty(html_fragment))
    {
        raw = WindowsGetStringRawBuffer(html_fragment, &raw_len);
        frag_utf8_len = WideCharToMultiByte(CP_UTF8, 0, raw, (int)raw_len, NULL, 0, NULL, NULL);
        if (frag_utf8_len < 0) return E_FAIL;
        if (frag_utf8_len > 0)
        {
            frag_utf8 = malloc((size_t)frag_utf8_len);
            if (!frag_utf8) return E_OUTOFMEMORY;
            WideCharToMultiByte(CP_UTF8, 0, raw, (int)raw_len, frag_utf8, frag_utf8_len, NULL, NULL);
        }
    }

    /* Header size is always exactly 105 bytes:
     * "Version:0.9\r\n"                 (13)
     * "StartHTML:0000000105\r\n"        (22)
     * "EndHTML:0000000XXX\r\n"          (20)
     * "StartFragment:0000000141\r\n"    (26)
     * "EndFragment:0000000YYY\r\n"      (24)
     * Total = 105 bytes.
     */
    start_html = 105;
    start_frag = start_html + (unsigned int)(sizeof(prefix) - 1); /* 105 + 36 = 141 */
    end_frag = start_frag + (unsigned int)frag_utf8_len;
    end_html = end_frag + (unsigned int)(sizeof(suffix) - 1);     /* end_frag + 36 */

    total_len = (size_t)end_html;
    out_utf8 = malloc(total_len + 1);
    if (!out_utf8)
    {
        free(frag_utf8);
        return E_OUTOFMEMORY;
    }

    hdr_len = sprintf(out_utf8,
                      "Version:0.9\r\n"
                      "StartHTML:%010u\r\n"
                      "EndHTML:%010u\r\n"
                      "StartFragment:%010u\r\n"
                      "EndFragment:%010u\r\n",
                      start_html, end_html, start_frag, end_frag);
    if (hdr_len != 105)
    {
        free(frag_utf8);
        free(out_utf8);
        return E_FAIL;
    }

    memcpy(out_utf8 + start_html, prefix, sizeof(prefix) - 1);
    if (frag_utf8_len > 0)
        memcpy(out_utf8 + start_frag, frag_utf8, (size_t)frag_utf8_len);
    memcpy(out_utf8 + end_frag, suffix, sizeof(suffix) - 1);
    out_utf8[total_len] = '\0';

    free(frag_utf8);

    wlen = MultiByteToWideChar(CP_UTF8, 0, out_utf8, (int)total_len, NULL, 0);
    if (wlen <= 0)
    {
        free(out_utf8);
        return E_FAIL;
    }

    wbuf = malloc((size_t)wlen * sizeof(WCHAR));
    if (!wbuf)
    {
        free(out_utf8);
        return E_OUTOFMEMORY;
    }
    MultiByteToWideChar(CP_UTF8, 0, out_utf8, (int)total_len, wbuf, wlen);
    free(out_utf8);

    hr = WindowsCreateString(wbuf, (UINT32)wlen, html_format);
    free(wbuf);
    return hr;
}

static const IHtmlFormatHelperStaticsVtbl hfh_statics_vtbl =
{
    hfh_statics_QueryInterface,
    hfh_statics_AddRef,
    hfh_statics_Release,
    hfh_statics_GetIids,
    hfh_statics_GetRuntimeClassName,
    hfh_statics_GetTrustLevel,
    hfh_GetStaticFragment,
    hfh_CreateHtmlFormat,
};

static struct html_format_helper_statics hfh_statics_singleton =
{
    { &hfh_factory_vtbl },
    { &hfh_statics_vtbl },
    1,
};

IActivationFactory *html_format_helper_factory = &hfh_statics_singleton.IActivationFactory_iface;

/* =====================================================================
 * DLL Exports
 * ===================================================================== */

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", dt_module_ref);
    return dt_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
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

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_Clipboard))
        return IActivationFactory_QueryInterface(clipboard_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_ClipboardContentOptions))
        return IActivationFactory_QueryInterface(clipboard_content_options_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackage))
        return IActivationFactory_QueryInterface(data_package_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_StandardDataFormats))
        return IActivationFactory_QueryInterface(standard_data_formats_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_DataTransfer_HtmlFormatHelper))
        return IActivationFactory_QueryInterface(html_format_helper_factory, &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}
