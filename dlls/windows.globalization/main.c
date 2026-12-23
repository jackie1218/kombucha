/* WinRT Windows.Globalization implementation
 *
 * Copyright 2021 Rémi Bernon for CodeWeavers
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

WINE_DEFAULT_DEBUG_CHANNEL(locale);

HRESULT glob_alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc( count * sizeof(IID) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, src, count * sizeof(IID) );
    return S_OK;
}

/*
 *
 * IIterator<HSTRING> / IVectorView<HSTRING> / IVector<HSTRING>
 *
 */

struct iterator_hstring
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;

    IVectorView_HSTRING *view;
    UINT32 index;
    UINT32 size;
};

static inline struct iterator_hstring *impl_from_IIterator_HSTRING( IIterator_HSTRING *iface )
{
    return CONTAINING_RECORD(iface, struct iterator_hstring, IIterator_HSTRING_iface);
}

static HRESULT WINAPI iterator_hstring_QueryInterface( IIterator_HSTRING *iface, REFIID iid, void **out )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IIterator_HSTRING))
    {
        IInspectable_AddRef((*out = &impl->IIterator_HSTRING_iface));
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI iterator_hstring_AddRef( IIterator_HSTRING *iface )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p increasing refcount to %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI iterator_hstring_Release( IIterator_HSTRING *iface )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    TRACE("iface %p decreasing refcount to %lu.\n", iface, ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        IVectorView_HSTRING_Release(impl->view);
        free(impl);
    }

    return ref;
}

static HRESULT WINAPI iterator_hstring_GetIids( IIterator_HSTRING *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IIterator_HSTRING };
    return glob_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI iterator_hstring_GetRuntimeClassName( IIterator_HSTRING *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IIterator`1<String>";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI iterator_hstring_GetTrustLevel( IIterator_HSTRING *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI iterator_hstring_get_Current( IIterator_HSTRING *iface, HSTRING *value )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    return IVectorView_HSTRING_GetAt(impl->view, impl->index, value);
}

static HRESULT WINAPI iterator_hstring_get_HasCurrent( IIterator_HSTRING *iface, boolean *value )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->size;
    return S_OK;
}

static HRESULT WINAPI iterator_hstring_MoveNext( IIterator_HSTRING *iface, boolean *value )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->size) impl->index++;
    return IIterator_HSTRING_get_HasCurrent(iface, value);
}

static HRESULT WINAPI iterator_hstring_GetMany( IIterator_HSTRING *iface, UINT32 items_size,
                                                HSTRING *items, UINT *count )
{
    struct iterator_hstring *impl = impl_from_IIterator_HSTRING(iface);
    HRESULT hr;
    TRACE("iface %p, items_size %u, items %p, count %p.\n", iface, items_size, items, count);
    hr = IVectorView_HSTRING_GetMany(impl->view, impl->index, items_size, items, count);
    if (SUCCEEDED(hr) && count) impl->index += *count;
    return hr;
}

static const IIterator_HSTRINGVtbl iterator_hstring_vtbl =
{
    iterator_hstring_QueryInterface,
    iterator_hstring_AddRef,
    iterator_hstring_Release,
    iterator_hstring_GetIids,
    iterator_hstring_GetRuntimeClassName,
    iterator_hstring_GetTrustLevel,
    iterator_hstring_get_Current,
    iterator_hstring_get_HasCurrent,
    iterator_hstring_MoveNext,
    iterator_hstring_GetMany,
};

struct hstring_vector
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    ULONG count;
    HSTRING values[];
};

C_ASSERT(sizeof(struct hstring_vector) == offsetof(struct hstring_vector, values[0]));

static inline struct hstring_vector *impl_from_IVectorView_HSTRING(IVectorView_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstring_vector, IVectorView_HSTRING_iface);
}

static HRESULT STDMETHODCALLTYPE hstring_vector_QueryInterface(IVectorView_HSTRING *iface,
        REFIID iid, void **out)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IVectorView_HSTRING))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IVectorView_HSTRING_iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IIterable_HSTRING_iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE hstring_vector_AddRef(IVectorView_HSTRING *iface)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE hstring_vector_Release(IVectorView_HSTRING *iface)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    if (ref == 0)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        while (impl->count--) WindowsDeleteString(impl->values[impl->count]);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE hstring_vector_GetIids(IVectorView_HSTRING *iface,
        ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    return glob_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT STDMETHODCALLTYPE hstring_vector_GetRuntimeClassName(IVectorView_HSTRING *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IVectorView`1<String>";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE hstring_vector_GetTrustLevel(IVectorView_HSTRING *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vector_GetAt(IVectorView_HSTRING *iface,
        UINT32 index, HSTRING *value)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);

    TRACE("iface %p, index %#x, value %p.\n", iface, index, value);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString(impl->values[index], value);
}

static HRESULT STDMETHODCALLTYPE hstring_vector_get_Size(IVectorView_HSTRING *iface,
        UINT32 *value)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = impl->count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vector_IndexOf(IVectorView_HSTRING *iface,
        HSTRING element, UINT32 *index, BOOLEAN *found)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG i;
    INT32 order;

    TRACE("iface %p, element %p, index %p, found %p.\n", iface, element, index, found);
    if (!index || !found) return E_INVALIDARG;

    for (i = 0; i < impl->count; ++i)
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->values[i], element, &order)) && order == 0)
            break;

    if (i < impl->count)
    {
        *found = TRUE;
        *index = i;
    }
    else
    {
        *found = FALSE;
        *index = 0;
    }

    return S_OK;
}

static HRESULT STDMETHODCALLTYPE hstring_vector_GetMany(IVectorView_HSTRING *iface,
        UINT32 start_index, UINT32 items_size, HSTRING *items, UINT *count)
{
    struct hstring_vector *impl = impl_from_IVectorView_HSTRING(iface);
    HRESULT hr = S_OK;
    UINT32 i, limit;

    TRACE("iface %p, start_index %#x, items %p, count %p.\n", iface, start_index, items, count);
    if (!count || (items_size && !items)) return E_INVALIDARG;

    if (items_size) memset(items, 0, items_size * sizeof(*items));

    limit = (start_index < impl->count) ? min(items_size, (UINT32)(impl->count - start_index)) : 0;
    for (i = 0; i < limit; ++i)
        if (FAILED(hr = WindowsDuplicateString(impl->values[start_index + i], items + i)))
            break;

    if (FAILED(hr))
    {
        while (i--) WindowsDeleteString(items[i]);
        *count = 0;
        return hr;
    }
    *count = i;
    return S_OK;
}

static const struct IVectorView_HSTRINGVtbl hstring_vector_vtbl =
{
    hstring_vector_QueryInterface,
    hstring_vector_AddRef,
    hstring_vector_Release,
    hstring_vector_GetIids,
    hstring_vector_GetRuntimeClassName,
    hstring_vector_GetTrustLevel,
    hstring_vector_GetAt,
    hstring_vector_get_Size,
    hstring_vector_IndexOf,
    hstring_vector_GetMany,
};

static const struct IIterable_HSTRINGVtbl iterable_view_hstring_vtbl;

HRESULT hstring_vector_create(HSTRING *values, SIZE_T count, IVectorView_HSTRING **out)
{
    struct hstring_vector *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!(impl = malloc(offsetof(struct hstring_vector, values[count])))) return E_OUTOFMEMORY;
    impl->ftm = NULL;
    impl->ref = 1;

    impl->IVectorView_HSTRING_iface.lpVtbl = &hstring_vector_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &iterable_view_hstring_vtbl;
    impl->count = (ULONG)count;
    if (count && values) memcpy(impl->values, values, count * sizeof(HSTRING));
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_HSTRING_iface, &impl->ftm);

    *out = &impl->IVectorView_HSTRING_iface;
    return S_OK;
}

DEFINE_IINSPECTABLE_(iterable_view_hstring, IIterable_HSTRING, struct hstring_vector, view_impl_from_IIterable_HSTRING,
                     IIterable_HSTRING_iface, &impl->IVectorView_HSTRING_iface)

static HRESULT WINAPI iterable_view_hstring_First( IIterable_HSTRING *iface, IIterator_HSTRING **value )
{
    struct hstring_vector *impl = view_impl_from_IIterable_HSTRING(iface);
    struct iterator_hstring *iter;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;

    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_HSTRING_iface.lpVtbl = &iterator_hstring_vtbl;
    iter->ref = 1;

    IVectorView_HSTRING_AddRef((iter->view = &impl->IVectorView_HSTRING_iface));
    iter->size = impl->count;
    CoCreateFreeThreadedMarshaler((IUnknown *)&iter->IIterator_HSTRING_iface, &iter->ftm);

    *value = &iter->IIterator_HSTRING_iface;
    return S_OK;
}

static const struct IIterable_HSTRINGVtbl iterable_view_hstring_vtbl =
{
    iterable_view_hstring_QueryInterface,
    iterable_view_hstring_AddRef,
    iterable_view_hstring_Release,
    iterable_view_hstring_GetIids,
    iterable_view_hstring_GetRuntimeClassName,
    iterable_view_hstring_GetTrustLevel,
    iterable_view_hstring_First,
};

/*
 * Mutable IVector<HSTRING> (for ILanguageStatics3::GetMuiCompatibleLanguageListFromLanguageTags)
 */

struct hstring_mut_vector
{
    IVector_HSTRING IVector_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING *values;
    UINT32 count;
    UINT32 cap;
};

static inline struct hstring_mut_vector *mut_from_IVector(IVector_HSTRING *i)
{
    return CONTAINING_RECORD(i, struct hstring_mut_vector, IVector_HSTRING_iface);
}

static HRESULT WINAPI mut_vec_QI(IVector_HSTRING *iface, REFIID iid, void **out)
{
    struct hstring_mut_vector *impl = mut_from_IVector(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVector_HSTRING))
    { *out = &impl->IVector_HSTRING_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    { *out = &impl->IIterable_HSTRING_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mut_vec_AddRef(IVector_HSTRING *i) { return InterlockedIncrement(&mut_from_IVector(i)->ref); }
static ULONG WINAPI mut_vec_Release(IVector_HSTRING *i)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++) WindowsDeleteString(impl->values[k]);
        free(impl->values);
        free(impl);
    }
    return ref;
}
static HRESULT WINAPI mut_vec_GetIids(IVector_HSTRING *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVector_HSTRING, IID_IIterable_HSTRING };
    return glob_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI mut_vec_GetRCN(IVector_HSTRING *i, HSTRING *n)
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IVector`1<String>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, n);
}
static HRESULT WINAPI mut_vec_GetTL(IVector_HSTRING *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI mut_vec_GetAt(IVector_HSTRING *i, UINT32 idx, HSTRING *v)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    if (!v) return E_INVALIDARG;
    *v = NULL;
    if (idx >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString(impl->values[idx], v);
}
static HRESULT WINAPI mut_vec_get_Size(IVector_HSTRING *i, UINT32 *v) { if (!v) return E_INVALIDARG; *v = mut_from_IVector(i)->count; return S_OK; }
static HRESULT WINAPI mut_vec_GetView(IVector_HSTRING *i, IVectorView_HSTRING **v)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    HSTRING *copy = NULL;
    UINT32 k;
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    if (impl->count)
    {
        copy = calloc(impl->count, sizeof(HSTRING));
        if (!copy) return E_OUTOFMEMORY;
        for (k = 0; k < impl->count; k++) WindowsDuplicateString(impl->values[k], &copy[k]);
    }
    hr = hstring_vector_create(copy, impl->count, v);
    if (FAILED(hr) && copy) for (k = 0; k < impl->count; k++) WindowsDeleteString(copy[k]);
    free(copy);
    return hr;
}
static HRESULT WINAPI mut_vec_IndexOf(IVector_HSTRING *i, HSTRING elem, UINT32 *idx, boolean *found)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    UINT32 k;
    INT32 ord;
    if (!idx || !found) return E_INVALIDARG;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->values[k], elem, &ord)) && ord == 0)
        { *idx = k; *found = TRUE; return S_OK; }
    }
    *idx = 0; *found = FALSE; return S_OK;
}
static HRESULT WINAPI mut_vec_SetAt(IVector_HSTRING *i, UINT32 idx, HSTRING v)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    HSTRING dup = NULL;
    HRESULT hr;
    if (idx >= impl->count) return E_BOUNDS;
    if (FAILED(hr = WindowsDuplicateString(v, &dup))) return hr;
    WindowsDeleteString(impl->values[idx]);
    impl->values[idx] = dup;
    return S_OK;
}
static HRESULT WINAPI mut_vec_InsertAt(IVector_HSTRING *i, UINT32 idx, HSTRING v)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    HSTRING dup = NULL;
    HRESULT hr;
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 4;
        HSTRING *grown = realloc(impl->values, ncap * sizeof(HSTRING));
        if (!grown) return E_OUTOFMEMORY;
        impl->values = grown;
        impl->cap = ncap;
    }
    if (FAILED(hr = WindowsDuplicateString(v, &dup))) return hr;
    if (idx < impl->count)
        memmove(&impl->values[idx + 1], &impl->values[idx], (impl->count - idx) * sizeof(HSTRING));
    impl->values[idx] = dup;
    impl->count++;
    return S_OK;
}
static HRESULT WINAPI mut_vec_RemoveAt(IVector_HSTRING *i, UINT32 idx)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    if (idx >= impl->count) return E_BOUNDS;
    WindowsDeleteString(impl->values[idx]);
    if (idx + 1 < impl->count)
        memmove(&impl->values[idx], &impl->values[idx + 1], (impl->count - idx - 1) * sizeof(HSTRING));
    impl->count--;
    return S_OK;
}
static HRESULT WINAPI mut_vec_Append(IVector_HSTRING *i, HSTRING v) { return mut_vec_InsertAt(i, mut_from_IVector(i)->count, v); }
static HRESULT WINAPI mut_vec_RemoveAtEnd(IVector_HSTRING *i)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    if (!impl->count) return E_BOUNDS;
    return mut_vec_RemoveAt(i, impl->count - 1);
}
static HRESULT WINAPI mut_vec_Clear(IVector_HSTRING *i)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    while (impl->count) WindowsDeleteString(impl->values[--impl->count]);
    return S_OK;
}
static HRESULT WINAPI mut_vec_GetMany(IVector_HSTRING *i, UINT32 start, UINT32 sz, HSTRING *items, UINT32 *count)
{
    struct hstring_mut_vector *impl = mut_from_IVector(i);
    UINT32 k, limit;
    HRESULT hr = S_OK;
    if (!count || (sz && !items)) return E_INVALIDARG;
    if (sz) memset(items, 0, sz * sizeof(HSTRING));
    limit = (start < impl->count) ? min(sz, impl->count - start) : 0;
    for (k = 0; k < limit; k++)
        if (FAILED(hr = WindowsDuplicateString(impl->values[start + k], &items[k]))) break;
    if (FAILED(hr))
    {
        while (k--) WindowsDeleteString(items[k]);
        *count = 0;
        return hr;
    }
    *count = k;
    return S_OK;
}
static HRESULT WINAPI mut_vec_ReplaceAll(IVector_HSTRING *i, UINT32 sz, HSTRING *items)
{
    UINT32 k;
    HRESULT hr;
    if (sz && !items) return E_INVALIDARG;
    mut_vec_Clear(i);
    for (k = 0; k < sz; k++)
        if (FAILED(hr = mut_vec_Append(i, items[k]))) return hr;
    return S_OK;
}

static const IVector_HSTRINGVtbl mut_vec_vtbl =
{
    mut_vec_QI, mut_vec_AddRef, mut_vec_Release,
    mut_vec_GetIids, mut_vec_GetRCN, mut_vec_GetTL,
    mut_vec_GetAt, mut_vec_get_Size, mut_vec_GetView, mut_vec_IndexOf,
    mut_vec_SetAt, mut_vec_InsertAt, mut_vec_RemoveAt, mut_vec_Append,
    mut_vec_RemoveAtEnd, mut_vec_Clear, mut_vec_GetMany, mut_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE_(mut_iter, IIterable_HSTRING, struct hstring_mut_vector, mut_from_IIterable,
                     IIterable_HSTRING_iface, &impl->IVector_HSTRING_iface)
static HRESULT WINAPI mut_iter_First(IIterable_HSTRING *iface, IIterator_HSTRING **out)
{
    struct hstring_mut_vector *impl = mut_from_IIterable(iface);
    IVectorView_HSTRING *view = NULL;
    IIterable_HSTRING *itbl = NULL;
    HRESULT hr;
    if (FAILED(hr = mut_vec_GetView(&impl->IVector_HSTRING_iface, &view))) return hr;
    hr = IVectorView_HSTRING_QueryInterface(view, &IID_IIterable_HSTRING, (void **)&itbl);
    if (SUCCEEDED(hr)) { hr = IIterable_HSTRING_First(itbl, out); IIterable_HSTRING_Release(itbl); }
    IVectorView_HSTRING_Release(view);
    return hr;
}
static const IIterable_HSTRINGVtbl mut_iter_vtbl =
{
    mut_iter_QueryInterface, mut_iter_AddRef, mut_iter_Release,
    mut_iter_GetIids, mut_iter_GetRuntimeClassName, mut_iter_GetTrustLevel,
    mut_iter_First,
};

HRESULT hstring_mutable_vector_create(HSTRING *values, SIZE_T count, IVector_HSTRING **out)
{
    struct hstring_mut_vector *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVector_HSTRING_iface.lpVtbl = &mut_vec_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &mut_iter_vtbl;
    impl->ref = 1;
    if (count > 0 && values)
    {
        impl->values = malloc(count * sizeof(HSTRING));
        if (!impl->values) { free(impl); return E_OUTOFMEMORY; }
        memcpy(impl->values, values, count * sizeof(HSTRING));
        impl->count = (UINT32)count;
        impl->cap = (UINT32)count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVector_HSTRING_iface, &impl->ftm);
    *out = &impl->IVector_HSTRING_iface;
    return S_OK;
}

/*
 * =========================================================================
 * Windows.Globalization.Language
 * =========================================================================
 */

struct language
{
    ILanguage ILanguage_iface;
    ILanguage2 ILanguage2_iface;
    ILanguage3 ILanguage3_iface;
    ILanguageExtensionSubtags ILanguageExtensionSubtags_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR name[LOCALE_NAME_MAX_LENGTH];
};

static inline struct language *impl_from_ILanguage(ILanguage *iface)
{
    return CONTAINING_RECORD(iface, struct language, ILanguage_iface);
}

static HRESULT STDMETHODCALLTYPE language_QueryInterface(ILanguage *iface, REFIID iid, void **out)
{
    struct language *language = impl_from_ILanguage(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_ILanguage))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguage2))
    {
        IUnknown_AddRef(&language->ILanguage2_iface);
        *out = &language->ILanguage2_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguage3))
    {
        IUnknown_AddRef(&language->ILanguage3_iface);
        *out = &language->ILanguage3_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguageExtensionSubtags))
    {
        IUnknown_AddRef(&language->ILanguageExtensionSubtags_iface);
        *out = &language->ILanguageExtensionSubtags_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && language->ftm)
        return IUnknown_QueryInterface(language->ftm, iid, out);

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE language_AddRef(ILanguage *iface)
{
    struct language *language = impl_from_ILanguage(iface);
    ULONG ref = InterlockedIncrement(&language->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE language_Release(ILanguage *iface)
{
    struct language *language = impl_from_ILanguage(iface);
    ULONG ref = InterlockedDecrement(&language->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    if (!ref)
    {
        if (language->ftm) IUnknown_Release(language->ftm);
        free(language);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE language_GetIids(ILanguage *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_ILanguage, IID_ILanguage2, IID_ILanguage3, IID_ILanguageExtensionSubtags };
    return glob_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT STDMETHODCALLTYPE language_GetRuntimeClassName(ILanguage *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Globalization.Language";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE language_GetTrustLevel(ILanguage *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE language_get_LanguageTag(ILanguage *iface, HSTRING *value)
{
    struct language *language = impl_from_ILanguage(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(language->name, wcslen(language->name), value);
}

static HRESULT STDMETHODCALLTYPE language_get_DisplayName(ILanguage *iface, HSTRING *value)
{
    struct language *language = impl_from_ILanguage(iface);
    HSTRING tag_hs = NULL, res = NULL;
    WCHAR buf[256];
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (SUCCEEDED(WindowsCreateString(language->name, wcslen(language->name), &tag_hs)))
    {
        hr = Bcp47GetLocalizedName(tag_hs, &res);
        WindowsDeleteString(tag_hs);
        if (SUCCEEDED(hr) && res && !WindowsIsStringEmpty(res))
        {
            *value = res;
            return S_OK;
        }
        WindowsDeleteString(res);
    }

    if (GetLocaleInfoEx(language->name, LOCALE_SLOCALIZEDDISPLAYNAME, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
        return WindowsCreateString(buf, wcslen(buf), value);

    return WindowsCreateString(language->name, wcslen(language->name), value);
}

static HRESULT STDMETHODCALLTYPE language_get_NativeName(ILanguage *iface, HSTRING *value)
{
    struct language *language = impl_from_ILanguage(iface);
    HSTRING tag_hs = NULL, res = NULL;
    WCHAR buf[256];
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (SUCCEEDED(WindowsCreateString(language->name, wcslen(language->name), &tag_hs)))
    {
        hr = Bcp47GetNativeName(tag_hs, &res);
        WindowsDeleteString(tag_hs);
        if (SUCCEEDED(hr) && res && !WindowsIsStringEmpty(res))
        {
            *value = res;
            return S_OK;
        }
        WindowsDeleteString(res);
    }

    if (GetLocaleInfoEx(language->name, LOCALE_SNATIVEDISPLAYNAME, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
        return WindowsCreateString(buf, wcslen(buf), value);

    return WindowsCreateString(language->name, wcslen(language->name), value);
}

static HRESULT STDMETHODCALLTYPE language_get_Script(ILanguage *iface, HSTRING *value)
{
    struct language *language = impl_from_ILanguage(iface);
    HSTRING tag_hs = NULL, script = NULL;
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (SUCCEEDED(WindowsCreateString(language->name, wcslen(language->name), &tag_hs)))
    {
        hr = Bcp47GetIsoScriptCode(tag_hs, &script);
        WindowsDeleteString(tag_hs);
        if (SUCCEEDED(hr) && script && !WindowsIsStringEmpty(script))
        {
            *value = script;
            return S_OK;
        }
        WindowsDeleteString(script);
    }

    /* Verified Windows 11 fallback when script cannot be inferred (e.g., "qaa") */
    return WindowsCreateString(L"Zyyy", 4, value);
}

static const struct ILanguageVtbl language_vtbl =
{
    language_QueryInterface,
    language_AddRef,
    language_Release,
    language_GetIids,
    language_GetRuntimeClassName,
    language_GetTrustLevel,
    language_get_LanguageTag,
    language_get_DisplayName,
    language_get_NativeName,
    language_get_Script,
};

DEFINE_IINSPECTABLE(language2, ILanguage2, struct language, ILanguage_iface)

static HRESULT STDMETHODCALLTYPE language2_get_LayoutDirection(ILanguage2 *iface, enum LanguageLayoutDirection *value)
{
    struct language *language = impl_from_ILanguage2(iface);
    HSTRING tag_hs = NULL;
    INT dir = BCP47_DIRECTIONALITY_INVALID;
    DWORD reading_layout = 0;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;

    if (SUCCEEDED(WindowsCreateString(language->name, wcslen(language->name), &tag_hs)))
    {
        HRESULT hr = Bcp47GetDirectionality(tag_hs, &dir);
        WindowsDeleteString(tag_hs);
        if (SUCCEEDED(hr) && dir >= BCP47_DIRECTIONALITY_LTR && dir <= BCP47_DIRECTIONALITY_TTB_RTL)
        {
            *value = (enum LanguageLayoutDirection)dir;
            return S_OK;
        }
    }

    if (GetLocaleInfoEx(language->name, LOCALE_IREADINGLAYOUT | LOCALE_RETURN_NUMBER,
                        (void *)&reading_layout, sizeof(reading_layout) / sizeof(WCHAR)))
    {
        *value = (enum LanguageLayoutDirection)reading_layout;
        return S_OK;
    }

    *value = LanguageLayoutDirection_Ltr;
    return S_OK;
}

static const struct ILanguage2Vtbl language2_vtbl =
{
    language2_QueryInterface,
    language2_AddRef,
    language2_Release,
    language2_GetIids,
    language2_GetRuntimeClassName,
    language2_GetTrustLevel,
    language2_get_LayoutDirection,
};

DEFINE_IINSPECTABLE(language3, ILanguage3, struct language, ILanguage_iface)

static HRESULT STDMETHODCALLTYPE language3_get_AbbreviatedName(ILanguage3 *iface, HSTRING *value)
{
    struct language *language = impl_from_ILanguage3(iface);
    HSTRING tag_hs = NULL, abbr = NULL;
    WCHAR buf[32];
    SIZE_T i;

    TRACE("iface %p, value %p.\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (SUCCEEDED(WindowsCreateString(language->name, wcslen(language->name), &tag_hs)))
    {
        HRESULT hr = Bcp47GetAbbreviation(tag_hs, &abbr);
        WindowsDeleteString(tag_hs);
        if (SUCCEEDED(hr) && abbr && !WindowsIsStringEmpty(abbr))
        {
            *value = abbr;
            return S_OK;
        }
        WindowsDeleteString(abbr);
    }

    if (GetLocaleInfoEx(language->name, LOCALE_SABBREVLANGNAME, buf, ARRAY_SIZE(buf)) > 0 && buf[0])
        return WindowsCreateString(buf, wcslen(buf), value);

    /* Fallback: uppercased primary language subtag */
    for (i = 0; i < 3 && language->name[i] && language->name[i] != '-'; i++)
    {
        WCHAR c = language->name[i];
        buf[i] = (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
    }
    buf[i] = 0;
    return WindowsCreateString(buf, i, value);
}

static const struct ILanguage3Vtbl language3_vtbl =
{
    language3_QueryInterface,
    language3_AddRef,
    language3_Release,
    language3_GetIids,
    language3_GetRuntimeClassName,
    language3_GetTrustLevel,
    language3_get_AbbreviatedName,
};

DEFINE_IINSPECTABLE(lang_ext, ILanguageExtensionSubtags, struct language, ILanguage_iface)

static HRESULT STDMETHODCALLTYPE lang_ext_GetExtensionSubtags(ILanguageExtensionSubtags *iface,
        HSTRING singleton, IVectorView_HSTRING **value)
{
    struct language *language = impl_from_ILanguageExtensionSubtags(iface);
    const WCHAR *s, *p;
    UINT32 slen = 0;
    WCHAR target;
    HSTRING items[32];
    SIZE_T count = 0;
    BOOL in_ext = FALSE, first_tok = TRUE;
    HRESULT hr;

    TRACE("iface %p, singleton %s, value %p.\n", iface, debugstr_hstring(singleton), value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (!singleton) return E_INVALIDARG;
    s = WindowsGetStringRawBuffer(singleton, &slen);
    if (slen != 1) return E_INVALIDARG;
    target = s[0];
    if (!((target >= '0' && target <= '9') || (target >= 'a' && target <= 'z') || (target >= 'A' && target <= 'Z')))
        return E_INVALIDARG;
    if (target >= 'A' && target <= 'Z') target = target - 'A' + 'a';

    /* Tokenize BCP-47 tag on '-' and extract subtags following -<singleton>- */
    p = language->name;
    while (*p)
    {
        const WCHAR *start = p;
        SIZE_T tlen;
        while (*p && *p != '-') p++;
        tlen = (SIZE_T)(p - start);

        if (!first_tok)
        {
            if (tlen == 1)
            {
                WCHAR c = start[0];
                if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
                if (in_ext) break; /* next singleton terminates this extension */
                if (c == target) in_ext = TRUE;
                else if (c == 'x') break; /* private-use terminates standard extensions */
            }
            else if (in_ext && tlen > 0 && count < ARRAY_SIZE(items))
            {
                if (FAILED(hr = WindowsCreateString(start, (UINT32)tlen, &items[count])))
                {
                    while (count--) WindowsDeleteString(items[count]);
                    return hr;
                }
                count++;
            }
        }
        first_tok = FALSE;
        if (*p == '-') p++;
    }

    hr = hstring_vector_create(items, count, value);
    if (FAILED(hr))
        while (count--) WindowsDeleteString(items[count]);
    return hr;
}

static const struct ILanguageExtensionSubtagsVtbl lang_ext_vtbl =
{
    lang_ext_QueryInterface,
    lang_ext_AddRef,
    lang_ext_Release,
    lang_ext_GetIids,
    lang_ext_GetRuntimeClassName,
    lang_ext_GetTrustLevel,
    lang_ext_GetExtensionSubtags,
};

/*
 * Language Factory & Statics 1..3
 */

struct language_factory
{
    IActivationFactory IActivationFactory_iface;
    ILanguageFactory ILanguageFactory_iface;
    ILanguageStatics ILanguageStatics_iface;
    ILanguageStatics2 ILanguageStatics2_iface;
    ILanguageStatics3 ILanguageStatics3_iface;
    LONG ref;
};

static inline struct language_factory *impl_language_factory_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct language_factory, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE windows_globalization_language_factory_QueryInterface(
        IActivationFactory *iface, REFIID iid, void **out)
{
    struct language_factory *factory = impl_language_factory_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguageFactory))
    {
        IUnknown_AddRef(iface);
        *out = &factory->ILanguageFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguageStatics))
    {
        IUnknown_AddRef(iface);
        *out = &factory->ILanguageStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguageStatics2))
    {
        IUnknown_AddRef(iface);
        *out = &factory->ILanguageStatics2_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ILanguageStatics3))
    {
        IUnknown_AddRef(iface);
        *out = &factory->ILanguageStatics3_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE windows_globalization_language_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_language_factory_from_IActivationFactory(iface)->ref);
}

static ULONG STDMETHODCALLTYPE windows_globalization_language_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_language_factory_from_IActivationFactory(iface)->ref);
}

static HRESULT STDMETHODCALLTYPE language_factory_af_GetIids(IActivationFactory *iface, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_ILanguageFactory, IID_ILanguageStatics,
                         IID_ILanguageStatics2, IID_ILanguageStatics3 };
    return glob_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT STDMETHODCALLTYPE language_factory_af_GetRCN(IActivationFactory *iface, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT STDMETHODCALLTYPE language_factory_af_GetTL(IActivationFactory *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT STDMETHODCALLTYPE language_factory_af_Activate(IActivationFactory *iface, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl activation_factory_language_vtbl =
{
    windows_globalization_language_factory_QueryInterface,
    windows_globalization_language_factory_AddRef,
    windows_globalization_language_factory_Release,
    language_factory_af_GetIids,
    language_factory_af_GetRCN,
    language_factory_af_GetTL,
    language_factory_af_Activate,
};

DEFINE_IINSPECTABLE(language_factory, ILanguageFactory, struct language_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE language_factory_CreateLanguage(
        ILanguageFactory *iface, HSTRING tag, ILanguage **value)
{
    BOOL well_formed = FALSE;
    HSTRING normalized = NULL;
    const WCHAR *norm_str;
    struct language *language;

    TRACE("iface %p, tag %s, value %p.\n", iface, debugstr_hstring(tag), value);

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!tag || WindowsIsStringEmpty(tag)) return E_INVALIDARG;

    if (FAILED(Bcp47IsWellFormed(tag, &well_formed)) || !well_formed)
        return E_INVALIDARG;

    if (SUCCEEDED(Bcp47Normalize(tag, &normalized)) && normalized && !WindowsIsStringEmpty(normalized))
        norm_str = WindowsGetStringRawBuffer(normalized, NULL);
    else
        norm_str = WindowsGetStringRawBuffer(tag, NULL);

    if (!(language = calloc(1, sizeof(*language))))
    {
        WindowsDeleteString(normalized);
        return E_OUTOFMEMORY;
    }

    language->ILanguage_iface.lpVtbl = &language_vtbl;
    language->ILanguage2_iface.lpVtbl = &language2_vtbl;
    language->ILanguage3_iface.lpVtbl = &language3_vtbl;
    language->ILanguageExtensionSubtags_iface.lpVtbl = &lang_ext_vtbl;
    language->ref = 1;
    lstrcpynW(language->name, norm_str, ARRAY_SIZE(language->name));
    CoCreateFreeThreadedMarshaler((IUnknown *)&language->ILanguage_iface, &language->ftm);

    WindowsDeleteString(normalized);
    *value = &language->ILanguage_iface;
    return S_OK;
}

static const struct ILanguageFactoryVtbl language_factory_vtbl =
{
    language_factory_QueryInterface,
    language_factory_AddRef,
    language_factory_Release,
    language_factory_GetIids,
    language_factory_GetRuntimeClassName,
    language_factory_GetTrustLevel,
    language_factory_CreateLanguage,
};

DEFINE_IINSPECTABLE(language_statics, ILanguageStatics, struct language_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE language_statics_IsWellFormed(ILanguageStatics *iface, HSTRING tag, BOOLEAN *result)
{
    BOOL wf = FALSE;
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    if (!tag || WindowsIsStringEmpty(tag)) return S_OK;
    if (SUCCEEDED(Bcp47IsWellFormed(tag, &wf)))
        *result = wf ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE language_statics_get_CurrentInputMethodLanguageTag(ILanguageStatics *iface, HSTRING *value)
{
    HKL hkl;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    if (!value) return E_INVALIDARG;
    *value = NULL;
    hkl = GetKeyboardLayout(0);
    if (hkl && SUCCEEDED(Bcp47FromHkl(hkl, value)) && *value && !WindowsIsStringEmpty(*value))
        return S_OK;
    WindowsDeleteString(*value);
    *value = NULL;
    if (hkl && SUCCEEDED(Bcp47FromLcid(MAKELCID(LOWORD(hkl), SORT_DEFAULT), value)) && *value && !WindowsIsStringEmpty(*value))
        return S_OK;
    WindowsDeleteString(*value);
    *value = NULL;
    if (!GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)))
        lstrcpynW(locale, L"en-US", ARRAY_SIZE(locale));
    return WindowsCreateString(locale, wcslen(locale), value);
}

static const struct ILanguageStaticsVtbl language_statics_vtbl =
{
    language_statics_QueryInterface,
    language_statics_AddRef,
    language_statics_Release,
    language_statics_GetIids,
    language_statics_GetRuntimeClassName,
    language_statics_GetTrustLevel,
    language_statics_IsWellFormed,
    language_statics_get_CurrentInputMethodLanguageTag,
};

DEFINE_IINSPECTABLE(language_statics2, ILanguageStatics2, struct language_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE language_statics2_TrySetInputMethodLanguageTag(ILanguageStatics2 *iface, HSTRING tag, BOOLEAN *result)
{
    if (!result) return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

static const struct ILanguageStatics2Vtbl language_statics2_vtbl =
{
    language_statics2_QueryInterface,
    language_statics2_AddRef,
    language_statics2_Release,
    language_statics2_GetIids,
    language_statics2_GetRuntimeClassName,
    language_statics2_GetTrustLevel,
    language_statics2_TrySetInputMethodLanguageTag,
};

DEFINE_IINSPECTABLE(language_statics3, ILanguageStatics3, struct language_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE language_statics3_GetMuiCompatibleLanguageListFromLanguageTags(
        ILanguageStatics3 *iface, IIterable_HSTRING *tags, IVector_HSTRING **result)
{
    IIterator_HSTRING *it = NULL;
    HSTRING *items = NULL;
    UINT32 count = 0, cap = 0;
    boolean has = FALSE;
    HRESULT hr;

    if (!result || !tags) return E_INVALIDARG;
    *result = NULL;

    hr = IIterable_HSTRING_First(tags, &it);
    if (FAILED(hr)) return hr;

    while (SUCCEEDED(IIterator_HSTRING_get_HasCurrent(it, &has)) && has)
    {
        HSTRING cur = NULL, mui = NULL;
        if (SUCCEEDED(IIterator_HSTRING_get_Current(it, &cur)) && cur)
        {
            if (FAILED(Bcp47GetMuiForm(cur, &mui)) || !mui || WindowsIsStringEmpty(mui))
            {
                WindowsDeleteString(mui);
                WindowsDuplicateString(cur, &mui);
            }
            WindowsDeleteString(cur);
            if (mui && !WindowsIsStringEmpty(mui))
            {
                BOOL dup = FALSE;
                UINT32 k;
                const WCHAR *ms = WindowsGetStringRawBuffer(mui, NULL);
                for (k = 0; k < count; k++)
                {
                    if (!wcsicmp(WindowsGetStringRawBuffer(items[k], NULL), ms)) { dup = TRUE; break; }
                }
                if (!dup)
                {
                    if (count == cap)
                    {
                        UINT32 ncap = cap ? cap * 2 : 4;
                        HSTRING *grown = realloc(items, ncap * sizeof(HSTRING));
                        if (!grown) { WindowsDeleteString(mui); hr = E_OUTOFMEMORY; break; }
                        items = grown;
                        cap = ncap;
                    }
                    items[count++] = mui;
                }
                else
                    WindowsDeleteString(mui);
            }
            else
                WindowsDeleteString(mui);
        }
        if (FAILED(IIterator_HSTRING_MoveNext(it, &has)) || !has) break;
    }
    IIterator_HSTRING_Release(it);

    if (SUCCEEDED(hr))
        hr = hstring_mutable_vector_create(items, count, result);
    if (FAILED(hr))
        while (count--) WindowsDeleteString(items[count]);
    free(items);
    return hr;
}

static const struct ILanguageStatics3Vtbl language_statics3_vtbl =
{
    language_statics3_QueryInterface,
    language_statics3_AddRef,
    language_statics3_Release,
    language_statics3_GetIids,
    language_statics3_GetRuntimeClassName,
    language_statics3_GetTrustLevel,
    language_statics3_GetMuiCompatibleLanguageListFromLanguageTags,
};

static struct language_factory language_factory =
{
    {&activation_factory_language_vtbl},
    {&language_factory_vtbl},
    {&language_statics_vtbl},
    {&language_statics2_vtbl},
    {&language_statics3_vtbl},
    0
};

/*
 * =========================================================================
 * Windows.System.UserProfile.GlobalizationPreferences & ForUser
 * =========================================================================
 */

static HRESULT get_pref_calendars(IVectorView_HSTRING **out)
{
    DWORD cal_type = CAL_GREGORIAN;
    const WCHAR *name = L"GregorianCalendar";
    HSTRING hs = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ICALENDARTYPE | LOCALE_RETURN_NUMBER,
                    (WCHAR *)&cal_type, sizeof(cal_type) / sizeof(WCHAR));
    switch (cal_type)
    {
    case CAL_GREGORIAN:
    case CAL_GREGORIAN_US:
    case CAL_GREGORIAN_ME_FRENCH:
    case CAL_GREGORIAN_ARABIC:
    case CAL_GREGORIAN_XLIT_ENGLISH:
    case CAL_GREGORIAN_XLIT_FRENCH: name = L"GregorianCalendar"; break;
    case CAL_JAPAN:                 name = L"JapaneseCalendar"; break;
    case CAL_TAIWAN:                name = L"TaiwanCalendar"; break;
    case CAL_KOREA:                 name = L"KoreanCalendar"; break;
    case CAL_HIJRI:                 name = L"HijriCalendar"; break;
    case CAL_THAI:                  name = L"ThaiCalendar"; break;
    case CAL_HEBREW:                name = L"HebrewCalendar"; break;
    case CAL_UMALQURA:              name = L"UmAlQuraCalendar"; break;
    default:                        name = L"GregorianCalendar"; break;
    }

    if (FAILED(hr = WindowsCreateString(name, wcslen(name), &hs))) return hr;
    hr = hstring_vector_create(&hs, 1, out);
    if (FAILED(hr)) WindowsDeleteString(hs);
    return hr;
}

static HRESULT get_pref_clocks(IVectorView_HSTRING **out)
{
    WCHAR fmt[64] = {0};
    const WCHAR *clk = L"24HourClock";
    HSTRING hs = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STIMEFORMAT, fmt, ARRAY_SIZE(fmt)) > 0)
    {
        if (wcschr(fmt, 'h') && !wcschr(fmt, 'H'))
            clk = L"12HourClock";
        else
            clk = L"24HourClock";
    }

    if (FAILED(hr = WindowsCreateString(clk, wcslen(clk), &hs))) return hr;
    hr = hstring_vector_create(&hs, 1, out);
    if (FAILED(hr)) WindowsDeleteString(hs);
    return hr;
}

static HRESULT get_pref_currencies(IVectorView_HSTRING **out)
{
    WCHAR curr[16] = {0};
    HSTRING hs = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SINTLSYMBOL, curr, ARRAY_SIZE(curr)) || !curr[0])
        lstrcpynW(curr, L"USD", ARRAY_SIZE(curr));

    if (FAILED(hr = WindowsCreateString(curr, wcslen(curr), &hs))) return hr;
    hr = hstring_vector_create(&hs, 1, out);
    if (FAILED(hr)) WindowsDeleteString(hs);
    return hr;
}

static void append_unique_tag(HSTRING *arr, SIZE_T *count, SIZE_T max_count, const WCHAR *tag)
{
    SIZE_T i;
    if (!tag || !tag[0] || *count >= max_count) return;
    for (i = 0; i < *count; i++)
        if (!wcsicmp(WindowsGetStringRawBuffer(arr[i], NULL), tag)) return;
    if (SUCCEEDED(WindowsCreateString(tag, wcslen(tag), &arr[*count])))
        (*count)++;
}

static HRESULT get_pref_languages(IVectorView_HSTRING **out)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH] = {0};
    HSTRING items[16];
    SIZE_T count = 0;
    HSTRING user_langs = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    /* Index 0 MUST match GetUserDefaultLocaleName */
    if (GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) && locale[0])
        append_unique_tag(items, &count, ARRAY_SIZE(items), locale);

    if (SUCCEEDED(GetUserLanguages(L';', &user_langs)) && user_langs && !WindowsIsStringEmpty(user_langs))
    {
        const WCHAR *p = WindowsGetStringRawBuffer(user_langs, NULL);
        while (*p && count < ARRAY_SIZE(items))
        {
            const WCHAR *s = p;
            WCHAR tok[LOCALE_NAME_MAX_LENGTH];
            SIZE_T tlen;
            while (*p && *p != ';') p++;
            tlen = (SIZE_T)(p - s);
            if (tlen > 0 && tlen < ARRAY_SIZE(tok))
            {
                memcpy(tok, s, tlen * sizeof(WCHAR));
                tok[tlen] = 0;
                append_unique_tag(items, &count, ARRAY_SIZE(items), tok);
            }
            if (*p == ';') p++;
        }
        WindowsDeleteString(user_langs);
    }

    if (count == 0)
        append_unique_tag(items, &count, ARRAY_SIZE(items), L"en-US");

    hr = hstring_vector_create(items, count, out);
    if (FAILED(hr))
        while (count--) WindowsDeleteString(items[count]);
    return hr;
}

static HRESULT get_pref_home_region(HSTRING *out)
{
    WCHAR country[16] = {0};
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!GetUserDefaultGeoName(country, ARRAY_SIZE(country)) || !country[0])
        lstrcpynW(country, L"US", ARRAY_SIZE(country));
    return WindowsCreateString(country, wcslen(country), out);
}

static HRESULT get_pref_week_starts_on(enum DayOfWeek *out)
{
    DWORD win32_first_day = 6; /* default Sunday in Win32 (6) -> (6 + 1) % 7 = 0 (Sunday) */
    if (!out) return E_INVALIDARG;
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                    (WCHAR *)&win32_first_day, sizeof(win32_first_day) / sizeof(WCHAR));
    /* CRITICAL mapping: Win32 0=Monday..6=Sunday -> WinRT 0=Sunday..6=Saturday */
    *out = (enum DayOfWeek)((win32_first_day + 1) % 7);
    return S_OK;
}

/* GlobalizationPreferencesForUser */
struct glob_prefs_for_user
{
    IGlobalizationPreferencesForUser IGlobalizationPreferencesForUser_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *user;
};

static inline struct glob_prefs_for_user *gpfu_from_iface(IGlobalizationPreferencesForUser *i)
{
    return CONTAINING_RECORD(i, struct glob_prefs_for_user, IGlobalizationPreferencesForUser_iface);
}

static HRESULT WINAPI gpfu_QI(IGlobalizationPreferencesForUser *i, REFIID iid, void **o)
{
    struct glob_prefs_for_user *impl = gpfu_from_iface(i);
    if (!o) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &local_IID_IGlobalizationPreferencesForUser))
    { *o = i; IInspectable_AddRef(*o); return S_OK; }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, o);
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI gpfu_AddRef(IGlobalizationPreferencesForUser *i) { return InterlockedIncrement(&gpfu_from_iface(i)->ref); }
static ULONG WINAPI gpfu_Release(IGlobalizationPreferencesForUser *i)
{
    struct glob_prefs_for_user *impl = gpfu_from_iface(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->user) IUser_Release(impl->user);
        free(impl);
    }
    return ref;
}
static HRESULT WINAPI gpfu_GetIids(IGlobalizationPreferencesForUser *i, ULONG *c, IID **id)
{
    const IID list[] = { local_IID_IGlobalizationPreferencesForUser };
    return glob_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI gpfu_GetRCN(IGlobalizationPreferencesForUser *i, HSTRING *n)
{
    static const WCHAR name[] = L"Windows.System.UserProfile.GlobalizationPreferencesForUser";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, n);
}
static HRESULT WINAPI gpfu_GetTL(IGlobalizationPreferencesForUser *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI gpfu_get_User(IGlobalizationPreferencesForUser *i, IUser **v)
{
    struct glob_prefs_for_user *impl = gpfu_from_iface(i);
    if (!v) return E_INVALIDARG;
    *v = impl->user;
    if (*v) IUser_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI gpfu_get_Calendars(IGlobalizationPreferencesForUser *i, IVectorView_HSTRING **v) { return get_pref_calendars(v); }
static HRESULT WINAPI gpfu_get_Clocks(IGlobalizationPreferencesForUser *i, IVectorView_HSTRING **v) { return get_pref_clocks(v); }
static HRESULT WINAPI gpfu_get_Currencies(IGlobalizationPreferencesForUser *i, IVectorView_HSTRING **v) { return get_pref_currencies(v); }
static HRESULT WINAPI gpfu_get_Languages(IGlobalizationPreferencesForUser *i, IVectorView_HSTRING **v) { return get_pref_languages(v); }
static HRESULT WINAPI gpfu_get_HomeGeographicRegion(IGlobalizationPreferencesForUser *i, HSTRING *v) { return get_pref_home_region(v); }
static HRESULT WINAPI gpfu_get_WeekStartsOn(IGlobalizationPreferencesForUser *i, enum DayOfWeek *v) { return get_pref_week_starts_on(v); }

static const IGlobalizationPreferencesForUserVtbl gpfu_vtbl =
{
    gpfu_QI, gpfu_AddRef, gpfu_Release, gpfu_GetIids, gpfu_GetRCN, gpfu_GetTL,
    gpfu_get_User, gpfu_get_Calendars, gpfu_get_Clocks, gpfu_get_Currencies,
    gpfu_get_Languages, gpfu_get_HomeGeographicRegion, gpfu_get_WeekStartsOn,
};

struct windows_globalization
{
    IActivationFactory IActivationFactory_iface;
    IGlobalizationPreferencesStatics IGlobalizationPreferencesStatics_iface;
    IGlobalizationPreferencesStatics2 IGlobalizationPreferencesStatics2_iface;
    IGlobalizationPreferencesStatics3 IGlobalizationPreferencesStatics3_iface;
    LONG ref;
};

static inline struct windows_globalization *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct windows_globalization, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE windows_globalization_QueryInterface(
        IActivationFactory *iface, REFIID iid, void **out)
{
    struct windows_globalization *impl = impl_from_IActivationFactory(iface);
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IGlobalizationPreferencesStatics))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IGlobalizationPreferencesStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &local_IID_IGlobalizationPreferencesStatics2))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IGlobalizationPreferencesStatics2_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &local_IID_IGlobalizationPreferencesStatics3))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IGlobalizationPreferencesStatics3_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE windows_globalization_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_IActivationFactory(iface)->ref);
}

static ULONG STDMETHODCALLTYPE windows_globalization_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_IActivationFactory(iface)->ref);
}

static HRESULT STDMETHODCALLTYPE windows_globalization_GetIids(IActivationFactory *iface, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IGlobalizationPreferencesStatics,
                         local_IID_IGlobalizationPreferencesStatics2, local_IID_IGlobalizationPreferencesStatics3 };
    return glob_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT STDMETHODCALLTYPE windows_globalization_GetRuntimeClassName(IActivationFactory *iface, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT STDMETHODCALLTYPE windows_globalization_GetTrustLevel(IActivationFactory *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT STDMETHODCALLTYPE windows_globalization_ActivateInstance(IActivationFactory *iface, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    windows_globalization_QueryInterface,
    windows_globalization_AddRef,
    windows_globalization_Release,
    windows_globalization_GetIids,
    windows_globalization_GetRuntimeClassName,
    windows_globalization_GetTrustLevel,
    windows_globalization_ActivateInstance,
};

DEFINE_IINSPECTABLE(globalization_preferences, IGlobalizationPreferencesStatics, struct windows_globalization, IActivationFactory_iface)
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_Calendars(IGlobalizationPreferencesStatics *i, IVectorView_HSTRING **o) { return get_pref_calendars(o); }
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_Clocks(IGlobalizationPreferencesStatics *i, IVectorView_HSTRING **o) { return get_pref_clocks(o); }
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_Currencies(IGlobalizationPreferencesStatics *i, IVectorView_HSTRING **o) { return get_pref_currencies(o); }
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_Languages(IGlobalizationPreferencesStatics *i, IVectorView_HSTRING **o) { return get_pref_languages(o); }
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_HomeGeographicRegion(IGlobalizationPreferencesStatics *i, HSTRING *o) { return get_pref_home_region(o); }
static HRESULT STDMETHODCALLTYPE globalization_preferences_get_WeekStartsOn(IGlobalizationPreferencesStatics *i, enum DayOfWeek *o) { return get_pref_week_starts_on(o); }

static const struct IGlobalizationPreferencesStaticsVtbl globalization_preferences_vtbl =
{
    globalization_preferences_QueryInterface,
    globalization_preferences_AddRef,
    globalization_preferences_Release,
    globalization_preferences_GetIids,
    globalization_preferences_GetRuntimeClassName,
    globalization_preferences_GetTrustLevel,
    globalization_preferences_get_Calendars,
    globalization_preferences_get_Clocks,
    globalization_preferences_get_Currencies,
    globalization_preferences_get_Languages,
    globalization_preferences_get_HomeGeographicRegion,
    globalization_preferences_get_WeekStartsOn,
};

DEFINE_IINSPECTABLE(gp2, IGlobalizationPreferencesStatics2, struct windows_globalization, IActivationFactory_iface)
static HRESULT WINAPI gp2_TrySetHomeGeographicRegion(IGlobalizationPreferencesStatics2 *i, HSTRING region, boolean *res)
{
    if (!res) return E_INVALIDARG;
    *res = FALSE;
    return S_OK;
}
static HRESULT WINAPI gp2_TrySetLanguages(IGlobalizationPreferencesStatics2 *i, IIterable_HSTRING *langs, boolean *res)
{
    if (!res) return E_INVALIDARG;
    *res = FALSE;
    return S_OK;
}
static const IGlobalizationPreferencesStatics2Vtbl gp2_vtbl =
{
    gp2_QueryInterface, gp2_AddRef, gp2_Release, gp2_GetIids, gp2_GetRuntimeClassName, gp2_GetTrustLevel,
    gp2_TrySetHomeGeographicRegion, gp2_TrySetLanguages,
};

DEFINE_IINSPECTABLE(gp3, IGlobalizationPreferencesStatics3, struct windows_globalization, IActivationFactory_iface)
static HRESULT WINAPI gp3_GetForUser(IGlobalizationPreferencesStatics3 *i, IUser *user, IGlobalizationPreferencesForUser **res)
{
    struct glob_prefs_for_user *obj;
    if (!user || !res) return E_INVALIDARG;
    *res = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->IGlobalizationPreferencesForUser_iface.lpVtbl = &gpfu_vtbl;
    obj->ref = 1;
    obj->user = user;
    IUser_AddRef(user);
    CoCreateFreeThreadedMarshaler((IUnknown *)&obj->IGlobalizationPreferencesForUser_iface, &obj->ftm);
    *res = &obj->IGlobalizationPreferencesForUser_iface;
    return S_OK;
}
static const IGlobalizationPreferencesStatics3Vtbl gp3_vtbl =
{
    gp3_QueryInterface, gp3_AddRef, gp3_Release, gp3_GetIids, gp3_GetRuntimeClassName, gp3_GetTrustLevel,
    gp3_GetForUser,
};

static struct windows_globalization userprofile_preferences =
{
    {&activation_factory_vtbl},
    {&globalization_preferences_vtbl},
    {&gp2_vtbl},
    {&gp3_vtbl},
    0
};

/*
 * =========================================================================
 * Windows.Globalization.ApplicationLanguages
 * =========================================================================
 */

static SRWLOCK app_lang_lock = SRWLOCK_INIT;
static WCHAR app_lang_override[LOCALE_NAME_MAX_LENGTH];

static BOOL find_current_manifest_path(WCHAR path_out[MAX_PATH])
{
    UINT32 plen = MAX_PATH;
    WCHAR pkg_path[MAX_PATH];
    DWORD len;

    if (GetCurrentPackagePath(&plen, pkg_path) == ERROR_SUCCESS && pkg_path[0])
    {
        swprintf(path_out, MAX_PATH, L"%s\\AppxManifest.xml", pkg_path);
        if (GetFileAttributesW(path_out) != INVALID_FILE_ATTRIBUTES)
            return TRUE;
    }

    len = GetEnvironmentVariableW(L"WINE_APPX_MANIFEST", path_out, MAX_PATH);
    if (len > 0 && len < MAX_PATH && GetFileAttributesW(path_out) != INVALID_FILE_ATTRIBUTES)
        return TRUE;

    return FALSE;
}

static SIZE_T parse_manifest_languages(HSTRING *items, SIZE_T max_items)
{
    WCHAR manifest_path[MAX_PATH];
    HANDLE h;
    LARGE_INTEGER fsize;
    BYTE *raw;
    DWORD nread = 0;
    WCHAR *xml = NULL;
    const WCHAR *p;
    SIZE_T count = 0;

    if (!find_current_manifest_path(manifest_path))
        return 0;

    h = CreateFileW(manifest_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;

    if (!GetFileSizeEx(h, &fsize) || fsize.QuadPart <= 0 || fsize.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle(h);
        return 0;
    }

    raw = malloc((SIZE_T)fsize.QuadPart + 2);
    if (!raw) { CloseHandle(h); return 0; }
    if (!ReadFile(h, raw, (DWORD)fsize.QuadPart, &nread, NULL))
    {
        free(raw);
        CloseHandle(h);
        return 0;
    }
    CloseHandle(h);
    raw[nread] = 0;
    raw[nread + 1] = 0;

    if (nread >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        SIZE_T wchars = (nread - 2) / 2;
        xml = malloc((wchars + 1) * sizeof(WCHAR));
        if (xml) { memcpy(xml, raw + 2, wchars * sizeof(WCHAR)); xml[wchars] = 0; }
    }
    else
    {
        const char *utf8 = (const char *)raw;
        DWORD ulen = nread;
        int wlen;
        if (ulen >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) { utf8 += 3; ulen -= 3; }
        wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)ulen, NULL, 0);
        if (wlen > 0 && (xml = malloc((wlen + 1) * sizeof(WCHAR))))
        {
            MultiByteToWideChar(CP_UTF8, 0, utf8, (int)ulen, xml, wlen);
            xml[wlen] = 0;
        }
    }
    free(raw);
    if (!xml) return 0;

    /* Scan for <Resource ... Language="xxx" .../> elements */
    p = xml;
    while (*p && count < max_items)
    {
        const WCHAR *tag = wcsstr(p, L"<Resource");
        const WCHAR *end, *attr;
        if (!tag) break;
        if (tag[9] != ' ' && tag[9] != '\t' && tag[9] != '\r' && tag[9] != '\n')
        {
            p = tag + 9;
            continue;
        }
        end = wcschr(tag, '>');
        if (!end) break;

        attr = wcsstr(tag, L"Language=");
        if (attr && attr < end)
        {
            WCHAR quote = attr[9];
            if (quote == '"' || quote == '\'')
            {
                const WCHAR *vstart = attr + 10;
                const WCHAR *vend = wcschr(vstart, quote);
                if (vend && vend < end && vend > vstart && (SIZE_T)(vend - vstart) < LOCALE_NAME_MAX_LENGTH)
                {
                    WCHAR lang[LOCALE_NAME_MAX_LENGTH];
                    SIZE_T llen = (SIZE_T)(vend - vstart);
                    memcpy(lang, vstart, llen * sizeof(WCHAR));
                    lang[llen] = 0;
                    if (_wcsicmp(lang, L"x-generate"))
                        append_unique_tag(items, &count, max_items, lang);
                }
            }
        }
        p = end + 1;
    }

    free(xml);
    return count;
}

struct application_languages
{
    IActivationFactory IActivationFactory_iface;
    IApplicationLanguagesStatics IApplicationLanguagesStatics_iface;
    IApplicationLanguagesStatics2 IApplicationLanguagesStatics2_iface;
    LONG ref;
};

static inline struct application_languages *impl_application_languages_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct application_languages, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE application_languages_activation_factory_QueryInterface(
        IActivationFactory *iface, REFIID iid, void **out)
{
    struct application_languages *languages = impl_application_languages_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IApplicationLanguagesStatics))
    {
        IUnknown_AddRef(&languages->IApplicationLanguagesStatics_iface);
        *out = &languages->IApplicationLanguagesStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IApplicationLanguagesStatics2))
    {
        IUnknown_AddRef(&languages->IApplicationLanguagesStatics2_iface);
        *out = &languages->IApplicationLanguagesStatics2_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE application_languages_activation_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_application_languages_from_IActivationFactory(iface)->ref);
}

static ULONG STDMETHODCALLTYPE application_languages_activation_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_application_languages_from_IActivationFactory(iface)->ref);
}

static HRESULT STDMETHODCALLTYPE application_languages_activation_factory_GetIids(
        IActivationFactory *iface, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IApplicationLanguagesStatics, IID_IApplicationLanguagesStatics2 };
    return glob_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT STDMETHODCALLTYPE application_languages_activation_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT STDMETHODCALLTYPE application_languages_activation_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT STDMETHODCALLTYPE application_languages_activation_factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl application_languages_activation_factory_vtbl =
{
    application_languages_activation_factory_QueryInterface,
    application_languages_activation_factory_AddRef,
    application_languages_activation_factory_Release,
    application_languages_activation_factory_GetIids,
    application_languages_activation_factory_GetRuntimeClassName,
    application_languages_activation_factory_GetTrustLevel,
    application_languages_activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(application_languages_statics, IApplicationLanguagesStatics, struct application_languages, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE application_languages_statics_get_PrimaryLanguageOverride(
        IApplicationLanguagesStatics *iface, HSTRING *value)
{
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared(&app_lang_lock);
    hr = WindowsCreateString(app_lang_override, wcslen(app_lang_override), value);
    ReleaseSRWLockShared(&app_lang_lock);
    return hr;
}

static HRESULT STDMETHODCALLTYPE application_languages_statics_put_PrimaryLanguageOverride(
        IApplicationLanguagesStatics *iface, HSTRING value)
{
    if (!value || WindowsIsStringEmpty(value))
    {
        AcquireSRWLockExclusive(&app_lang_lock);
        app_lang_override[0] = 0;
        ReleaseSRWLockExclusive(&app_lang_lock);
        return S_OK;
    }

    {
        BOOL well_formed = FALSE;
        HSTRING norm = NULL;
        const WCHAR *s;

        if (FAILED(Bcp47IsWellFormed(value, &well_formed)) || !well_formed)
            return E_INVALIDARG;

        if (SUCCEEDED(Bcp47Normalize(value, &norm)) && norm && !WindowsIsStringEmpty(norm))
            s = WindowsGetStringRawBuffer(norm, NULL);
        else
            s = WindowsGetStringRawBuffer(value, NULL);

        AcquireSRWLockExclusive(&app_lang_lock);
        lstrcpynW(app_lang_override, s, ARRAY_SIZE(app_lang_override));
        ReleaseSRWLockExclusive(&app_lang_lock);

        WindowsDeleteString(norm);
        return S_OK;
    }
}

static HRESULT compute_app_languages(IVectorView_HSTRING **value)
{
    HSTRING items[32], manifest_items[24];
    SIZE_T count = 0, mcount = 0, i;
    WCHAR override_copy[LOCALE_NAME_MAX_LENGTH];
    WCHAR locale[LOCALE_NAME_MAX_LENGTH] = {0};
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared(&app_lang_lock);
    lstrcpynW(override_copy, app_lang_override, ARRAY_SIZE(override_copy));
    ReleaseSRWLockShared(&app_lang_lock);

    if (override_copy[0])
        append_unique_tag(items, &count, ARRAY_SIZE(items), override_copy);

    mcount = parse_manifest_languages(manifest_items, ARRAY_SIZE(manifest_items));
    if (mcount > 0)
    {
        for (i = 0; i < mcount; i++)
        {
            append_unique_tag(items, &count, ARRAY_SIZE(items), WindowsGetStringRawBuffer(manifest_items[i], NULL));
            WindowsDeleteString(manifest_items[i]);
        }
    }
    else
    {
        if (GetUserDefaultLocaleName(locale, ARRAY_SIZE(locale)) && locale[0])
            append_unique_tag(items, &count, ARRAY_SIZE(items), locale);

        {
            HSTRING user_langs = NULL;
            if (SUCCEEDED(GetUserLanguages(L';', &user_langs)) && user_langs && !WindowsIsStringEmpty(user_langs))
            {
                const WCHAR *p = WindowsGetStringRawBuffer(user_langs, NULL);
                while (*p && count < ARRAY_SIZE(items))
                {
                    const WCHAR *s = p;
                    WCHAR tok[LOCALE_NAME_MAX_LENGTH];
                    SIZE_T tlen;
                    while (*p && *p != ';') p++;
                    tlen = (SIZE_T)(p - s);
                    if (tlen > 0 && tlen < ARRAY_SIZE(tok))
                    {
                        memcpy(tok, s, tlen * sizeof(WCHAR));
                        tok[tlen] = 0;
                        append_unique_tag(items, &count, ARRAY_SIZE(items), tok);
                    }
                    if (*p == ';') p++;
                }
                WindowsDeleteString(user_langs);
            }
        }
    }

    if (count == 0)
        append_unique_tag(items, &count, ARRAY_SIZE(items), L"en-US");

    hr = hstring_vector_create(items, count, value);
    if (FAILED(hr))
        while (count--) WindowsDeleteString(items[count]);
    return hr;
}

static HRESULT STDMETHODCALLTYPE application_languages_statics_get_Languages(
        IApplicationLanguagesStatics *iface, IVectorView_HSTRING **value)
{
    return compute_app_languages(value);
}

static HRESULT STDMETHODCALLTYPE application_languages_statics_get_ManifestLanguages(
        IApplicationLanguagesStatics *iface, IVectorView_HSTRING **value)
{
    HSTRING items[32];
    SIZE_T count;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    count = parse_manifest_languages(items, ARRAY_SIZE(items));
    hr = hstring_vector_create(items, count, value);
    if (FAILED(hr))
        while (count--) WindowsDeleteString(items[count]);
    return hr;
}

static const struct IApplicationLanguagesStaticsVtbl application_languages_statics_vtbl =
{
    application_languages_statics_QueryInterface,
    application_languages_statics_AddRef,
    application_languages_statics_Release,
    application_languages_statics_GetIids,
    application_languages_statics_GetRuntimeClassName,
    application_languages_statics_GetTrustLevel,
    application_languages_statics_get_PrimaryLanguageOverride,
    application_languages_statics_put_PrimaryLanguageOverride,
    application_languages_statics_get_Languages,
    application_languages_statics_get_ManifestLanguages
};

DEFINE_IINSPECTABLE(app_lang_statics2, IApplicationLanguagesStatics2, struct application_languages, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE app_lang_statics2_GetLanguagesForUser(
        IApplicationLanguagesStatics2 *iface, IUser *user, IVectorView_HSTRING **value)
{
    if (!user || !value) return E_INVALIDARG;
    return compute_app_languages(value);
}

static const struct IApplicationLanguagesStatics2Vtbl application_languages_statics2_vtbl =
{
    app_lang_statics2_QueryInterface,
    app_lang_statics2_AddRef,
    app_lang_statics2_Release,
    app_lang_statics2_GetIids,
    app_lang_statics2_GetRuntimeClassName,
    app_lang_statics2_GetTrustLevel,
    app_lang_statics2_GetLanguagesForUser,
};

static struct application_languages application_languages =
{
    {&application_languages_activation_factory_vtbl},
    {&application_languages_statics_vtbl},
    {&application_languages_statics2_vtbl},
    1
};

/*
 * =========================================================================
 * DLL Entrypoints
 * =========================================================================
 */

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;
    BOOL has_null = FALSE;

    TRACE("classid %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer(classid, NULL);

    if (!wcscmp(name, RuntimeClass_Windows_System_UserProfile_GlobalizationPreferences))
        *factory = &userprofile_preferences.IActivationFactory_iface;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_Language))
        *factory = &language_factory.IActivationFactory_iface;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_GeographicRegion))
        *factory = geographic_region_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_ApplicationLanguages))
        *factory = &application_languages.IActivationFactory_iface;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_Calendar))
        *factory = calendar_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_CalendarIdentifiers))
        *factory = calendar_identifiers_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_ClockIdentifiers))
        *factory = clock_identifiers_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_CurrencyIdentifiers))
        *factory = currency_identifiers_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumeralSystemIdentifiers))
        *factory = numeral_system_identifiers_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_CurrencyAmount))
        *factory = currency_amount_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_DateTimeFormatting_DateTimeFormatter))
        *factory = datetime_formatter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_DecimalFormatter))
        *factory = decimal_formatter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_PercentFormatter))
        *factory = percent_formatter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_PermilleFormatter))
        *factory = permille_formatter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_CurrencyFormatter))
        *factory = currency_formatter_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_SignificantDigitsNumberRounder))
        *factory = significant_digits_rounder_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_IncrementNumberRounder))
        *factory = increment_rounder_factory;
    else if (!wcscmp(name, RuntimeClass_Windows_Globalization_NumberFormatting_NumeralSystemTranslator))
        *factory = numeral_system_translator_factory;
    else if (!wcscmp(name, L"Windows.Globalization.Fonts.LanguageFontGroup"))
        *factory = language_font_group_factory;

    if (*factory)
    {
        IUnknown_AddRef(*factory);
        return S_OK;
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}
