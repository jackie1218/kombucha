/*
 * WinRT Modern Resource Technology (mrmcorer.dll) WinRT classes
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

WINE_DEFAULT_DEBUG_CHANNEL(mrmcorer);

/* Local private StorageFileStatics definition (avoids header conflict with windows.storage.idl) */
static const IID local_IID_IStorageFileStatics =
    {0x5984c710, 0xdaf2, 0x43c8, {0x8b, 0xb4, 0xa4, 0xd3, 0xea, 0xcf, 0xd0, 0x3f}};

typedef struct local_IStorageFileStatics local_IStorageFileStatics;
struct local_IStorageFileStaticsVtbl
{
    HRESULT (WINAPI *QueryInterface)(local_IStorageFileStatics *iface, REFIID iid, void **out);
    ULONG   (WINAPI *AddRef)(local_IStorageFileStatics *iface);
    ULONG   (WINAPI *Release)(local_IStorageFileStatics *iface);
    HRESULT (WINAPI *GetIids)(local_IStorageFileStatics *iface, ULONG *count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(local_IStorageFileStatics *iface, HSTRING *name);
    HRESULT (WINAPI *GetTrustLevel)(local_IStorageFileStatics *iface, TrustLevel *level);
    HRESULT (WINAPI *GetFileFromPathAsync)(local_IStorageFileStatics *iface, HSTRING path,
                                           IAsyncOperation_StorageFile **operation);
};
struct local_IStorageFileStatics { const struct local_IStorageFileStaticsVtbl *lpVtbl; };

/* Forward declarations */
extern HRESULT mrm_store_count_items(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *prefix, UINT32 *out_count);
extern BOOL mrm_store_has_item(struct mrm_store *store, const WCHAR *map_name,
                               const WCHAR *resource_path);

static HRESULT resource_context_create_copy(const struct mrm_context_snapshot *src, IResourceContext **out);
static HRESULT resource_context_snapshot(IResourceContext *ctx, struct mrm_context_snapshot *out);
static HRESULT resource_map_create(struct mrm_store *store, const WCHAR *map_name,
                                   const WCHAR *prefix, IResourceMap **out);
static HRESULT named_resource_create(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *full_path, INamedResource **out);
static HRESULT resource_candidate_create_from_eval(const struct mrm_eval_candidate *eval,
                                                   IResourceCandidate **out);
static HRESULT resource_manager_get_singleton(IResourceManager **out);

/* ==== Global qualifier overrides ==== */
static SRWLOCK global_quals_lock = SRWLOCK_INIT;
static struct mrm_context_snapshot global_quals = {0};

HRESULT mrm_global_qualifiers_apply(struct mrm_context_snapshot *snap)
{
    UINT32 i;
    HRESULT hr = S_OK;

    AcquireSRWLockShared(&global_quals_lock);
    for (i = 0; i < global_quals.count; i++)
    {
        hr = mrm_context_snapshot_set(snap, global_quals.entries[i].key,
                                      global_quals.entries[i].value);
        if (FAILED(hr)) break;
    }
    ReleaseSRWLockShared(&global_quals_lock);
    return hr;
}

static HRESULT global_qualifiers_set(const WCHAR *key, const WCHAR *value)
{
    HRESULT hr;
    if (!key || !key[0]) return E_INVALIDARG;
    AcquireSRWLockExclusive(&global_quals_lock);
    hr = mrm_context_snapshot_set(&global_quals, key, value ? value : L"");
    ReleaseSRWLockExclusive(&global_quals_lock);
    return hr;
}

static void global_qualifiers_reset_all(void)
{
    AcquireSRWLockExclusive(&global_quals_lock);
    mrm_context_snapshot_free(&global_quals);
    mrm_context_snapshot_init(&global_quals);
    ReleaseSRWLockExclusive(&global_quals_lock);
}

static void global_qualifiers_reset_key(const WCHAR *key)
{
    UINT32 i;
    if (!key) return;
    AcquireSRWLockExclusive(&global_quals_lock);
    for (i = 0; i < global_quals.count; i++)
    {
        if (!_wcsicmp(global_quals.entries[i].key, key))
        {
            free(global_quals.entries[i].key);
            free(global_quals.entries[i].value);
            if (i + 1 < global_quals.count)
                memmove(&global_quals.entries[i], &global_quals.entries[i + 1],
                        (global_quals.count - i - 1) * sizeof(*global_quals.entries));
            global_quals.count--;
            break;
        }
    }
    ReleaseSRWLockExclusive(&global_quals_lock);
}

/* ==== Common helpers ==== */
static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

HRESULT mrm_create_uri(const WCHAR *uri_str, IUriRuntimeClass **out)
{
    IActivationFactory *af = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    HSTRING cls = NULL, huri = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!uri_str) return E_INVALIDARG;

    hr = WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                             (UINT32)wcslen(RuntimeClass_Windows_Foundation_Uri), &cls);
    if (FAILED(hr)) return hr;
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(cls);
    if (FAILED(hr)) return hr;

    hr = IActivationFactory_QueryInterface(af, &IID_IUriRuntimeClassFactory, (void **)&uf);
    IActivationFactory_Release(af);
    if (FAILED(hr)) return hr;

    hr = WindowsCreateString(uri_str, (UINT32)wcslen(uri_str), &huri);
    if (SUCCEEDED(hr))
    {
        hr = IUriRuntimeClassFactory_CreateUri(uf, huri, out);
        WindowsDeleteString(huri);
    }
    IUriRuntimeClassFactory_Release(uf);
    return hr;
}

/* =====================================================================
 * Generic HSTRING VectorView + Iterable + Iterator
 * ===================================================================== */
struct hstr_vector_view
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 count;
    HSTRING *items;
};

struct hstr_iterator
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    struct hstr_vector_view *vec;
    UINT32 index;
};

static inline struct hstr_vector_view *impl_from_IVectorView_HSTRING(IVectorView_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstr_vector_view, IVectorView_HSTRING_iface);
}

static inline struct hstr_iterator *impl_from_IIterator_HSTRING(IIterator_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct hstr_iterator, IIterator_HSTRING_iface);
}

static HRESULT WINAPI hstr_iter_QueryInterface(IIterator_HSTRING *iface, REFIID iid, void **out)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_HSTRING))
    {
        *out = &impl->IIterator_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hstr_iter_AddRef(IIterator_HSTRING *iface)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI hstr_iter_Release(IIterator_HSTRING *iface)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        IVectorView_HSTRING_Release(&impl->vec->IVectorView_HSTRING_iface);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hstr_iter_GetIids(IIterator_HSTRING *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IIterator_HSTRING };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI hstr_iter_GetRuntimeClassName(IIterator_HSTRING *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IIterator`1<String>", 50, name);
}

static HRESULT WINAPI hstr_iter_GetTrustLevel(IIterator_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hstr_iter_get_Current(IIterator_HSTRING *iface, HSTRING *value)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->vec->count) return E_BOUNDS;
    return WindowsDuplicateString(impl->vec->items[impl->index], value);
}

static HRESULT WINAPI hstr_iter_get_HasCurrent(IIterator_HSTRING *iface, boolean *value)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->vec->count;
    return S_OK;
}

static HRESULT WINAPI hstr_iter_MoveNext(IIterator_HSTRING *iface, boolean *value)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->vec->count) impl->index++;
    *value = impl->index < impl->vec->count;
    return S_OK;
}

static HRESULT WINAPI hstr_iter_GetMany(IIterator_HSTRING *iface, UINT32 cap, HSTRING *items, UINT32 *actual)
{
    struct hstr_iterator *impl = impl_from_IIterator_HSTRING(iface);
    UINT32 n = 0;
    if (!actual || (cap && !items)) return E_INVALIDARG;
    while (n < cap && impl->index < impl->vec->count)
    {
        HRESULT hr = WindowsDuplicateString(impl->vec->items[impl->index], &items[n]);
        if (FAILED(hr))
        {
            while (n--) WindowsDeleteString(items[n]);
            *actual = 0;
            return hr;
        }
        impl->index++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_HSTRINGVtbl hstr_iter_vtbl =
{
    hstr_iter_QueryInterface,
    hstr_iter_AddRef,
    hstr_iter_Release,
    hstr_iter_GetIids,
    hstr_iter_GetRuntimeClassName,
    hstr_iter_GetTrustLevel,
    hstr_iter_get_Current,
    hstr_iter_get_HasCurrent,
    hstr_iter_MoveNext,
    hstr_iter_GetMany,
};

static HRESULT WINAPI hstr_vec_QueryInterface(IVectorView_HSTRING *iface, REFIID iid, void **out)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_HSTRING))
    {
        *out = &impl->IVectorView_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    {
        *out = &impl->IIterable_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI hstr_vec_AddRef(IVectorView_HSTRING *iface)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI hstr_vec_Release(IVectorView_HSTRING *iface)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->count; i++) WindowsDeleteString(impl->items[i]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI hstr_vec_GetIids(IVectorView_HSTRING *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI hstr_vec_GetRuntimeClassName(IVectorView_HSTRING *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IVectorView`1<String>", 52, name);
}

static HRESULT WINAPI hstr_vec_GetTrustLevel(IVectorView_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hstr_vec_GetAt(IVectorView_HSTRING *iface, UINT32 index, HSTRING *value)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    return WindowsDuplicateString(impl->items[index], value);
}

static HRESULT WINAPI hstr_vec_get_Size(IVectorView_HSTRING *iface, UINT32 *value)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->count;
    return S_OK;
}

static HRESULT WINAPI hstr_vec_IndexOf(IVectorView_HSTRING *iface, HSTRING element,
                                       UINT32 *index, boolean *found)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    UINT32 i;
    if (!index || !found) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        INT32 cmp = 1;
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->items[i], element, &cmp)) && cmp == 0)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    *index = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI hstr_vec_GetMany(IVectorView_HSTRING *iface, UINT32 start, UINT32 cap,
                                       HSTRING *items, UINT32 *actual)
{
    struct hstr_vector_view *impl = impl_from_IVectorView_HSTRING(iface);
    UINT32 n = 0;
    if (!actual || (cap && !items)) return E_INVALIDARG;
    if (cap) memset(items, 0, cap * sizeof(*items));
    while (n < cap && start + n < impl->count)
    {
        HRESULT hr = WindowsDuplicateString(impl->items[start + n], &items[n]);
        if (FAILED(hr))
        {
            while (n--) WindowsDeleteString(items[n]);
            *actual = 0;
            return hr;
        }
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_HSTRINGVtbl hstr_vec_vtbl =
{
    hstr_vec_QueryInterface,
    hstr_vec_AddRef,
    hstr_vec_Release,
    hstr_vec_GetIids,
    hstr_vec_GetRuntimeClassName,
    hstr_vec_GetTrustLevel,
    hstr_vec_GetAt,
    hstr_vec_get_Size,
    hstr_vec_IndexOf,
    hstr_vec_GetMany,
};

DEFINE_IINSPECTABLE(hstr_iterable, IIterable_HSTRING, struct hstr_vector_view, IVectorView_HSTRING_iface)

static HRESULT WINAPI hstr_iterable_First(IIterable_HSTRING *iface, IIterator_HSTRING **value)
{
    struct hstr_vector_view *impl = impl_from_IIterable_HSTRING(iface);
    struct hstr_iterator *iter;

    if (!value) return E_INVALIDARG;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->IIterator_HSTRING_iface.lpVtbl = &hstr_iter_vtbl;
    iter->ref = 1;
    iter->vec = impl;
    IVectorView_HSTRING_AddRef(&impl->IVectorView_HSTRING_iface);
    CoCreateFreeThreadedMarshaler((IUnknown *)&iter->IIterator_HSTRING_iface, &iter->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *value = &iter->IIterator_HSTRING_iface;
    return S_OK;
}

static const IIterable_HSTRINGVtbl hstr_iterable_vtbl =
{
    hstr_iterable_QueryInterface,
    hstr_iterable_AddRef,
    hstr_iterable_Release,
    hstr_iterable_GetIids,
    hstr_iterable_GetRuntimeClassName,
    hstr_iterable_GetTrustLevel,
    hstr_iterable_First,
};

/* Takes ownership of HSTRING elements in `items` */
static HRESULT hstr_vector_view_create(HSTRING *items, UINT32 count, IVectorView_HSTRING **out)
{
    struct hstr_vector_view *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_HSTRING_iface.lpVtbl = &hstr_vec_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &hstr_iterable_vtbl;
    impl->ref = 1;
    impl->count = count;
    if (count)
    {
        impl->items = malloc(count * sizeof(HSTRING));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        memcpy(impl->items, items, count * sizeof(HSTRING));
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->IVectorView_HSTRING_iface;
    return S_OK;
}

/* =====================================================================
 * Generic COM-object IVectorView<T*> + IIterable<T*> + IIterator<T*>
 * (Binary layout of IVectorView<T*>/IIterable<T*>/IIterator<T*> is
 * identical for all COM interface pointer types T*.)
 * ===================================================================== */
typedef struct generic_vec_view generic_vec_view;
typedef struct generic_vec_iter generic_vec_iter;

struct generic_vec_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *GetAt)(void *, UINT32, IUnknown **);
    HRESULT (WINAPI *get_Size)(void *, UINT32 *);
    HRESULT (WINAPI *IndexOf)(void *, IUnknown *, UINT32 *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, UINT32, IUnknown **, UINT32 *);
};

struct generic_iterable_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *First)(void *, void **);
};

struct generic_iter_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Current)(void *, IUnknown **);
    HRESULT (WINAPI *get_HasCurrent)(void *, boolean *);
    HRESULT (WINAPI *MoveNext)(void *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, IUnknown **, UINT32 *);
};

struct generic_vec_view
{
    const struct generic_vec_vtbl *vec_vtbl;
    const struct generic_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_vec;
    IID iid_iterable;
    IID iid_iterator;
    UINT32 count;
    IUnknown **items;
};

struct generic_vec_iter
{
    const struct generic_iter_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    struct generic_vec_view *vec;
    UINT32 index;
};

static HRESULT WINAPI giter_QI(void *iface, REFIID iid, void **out)
{
    struct generic_vec_iter *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->vec->iid_iterator))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI giter_AddRef(void *iface)
{
    struct generic_vec_iter *impl = iface;
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI giter_Release(void *iface)
{
    struct generic_vec_iter *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        impl->vec->vec_vtbl->Release(impl->vec);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI giter_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct generic_vec_iter *impl = iface;
    return alloc_iids(&impl->vec->iid_iterator, 1, c, iids);
}

static HRESULT WINAPI giter_GetRuntimeClassName(void *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IIterator`1", 42, name);
}

static HRESULT WINAPI giter_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI giter_get_Current(void *iface, IUnknown **value)
{
    struct generic_vec_iter *impl = iface;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->vec->count) return E_BOUNDS;
    *value = impl->vec->items[impl->index];
    if (*value) IUnknown_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI giter_get_HasCurrent(void *iface, boolean *value)
{
    struct generic_vec_iter *impl = iface;
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->vec->count;
    return S_OK;
}

static HRESULT WINAPI giter_MoveNext(void *iface, boolean *value)
{
    struct generic_vec_iter *impl = iface;
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->vec->count) impl->index++;
    *value = impl->index < impl->vec->count;
    return S_OK;
}

static HRESULT WINAPI giter_GetMany(void *iface, UINT32 cap, IUnknown **items, UINT32 *actual)
{
    struct generic_vec_iter *impl = iface;
    UINT32 n = 0;
    if (!actual || (cap && !items)) return E_INVALIDARG;
    while (n < cap && impl->index < impl->vec->count)
    {
        items[n] = impl->vec->items[impl->index];
        if (items[n]) IUnknown_AddRef(items[n]);
        impl->index++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct generic_iter_vtbl giter_vtbl =
{
    giter_QI, giter_AddRef, giter_Release,
    giter_GetIids, giter_GetRuntimeClassName, giter_GetTrustLevel,
    giter_get_Current, giter_get_HasCurrent, giter_MoveNext, giter_GetMany,
};

static HRESULT WINAPI gvec_QI(void *iface, REFIID iid, void **out)
{
    struct generic_vec_view *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_vec))
    {
        *out = &impl->vec_vtbl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iterable))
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

static ULONG WINAPI gvec_AddRef(void *iface)
{
    struct generic_vec_view *impl = iface;
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI gvec_Release(void *iface)
{
    struct generic_vec_view *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUnknown_Release(impl->items[i]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI gvec_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct generic_vec_view *impl = iface;
    IID list[2] = { impl->iid_vec, impl->iid_iterable };
    return alloc_iids(list, 2, c, iids);
}

static HRESULT WINAPI gvec_GetRuntimeClassName(void *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IVectorView`1", 44, name);
}

static HRESULT WINAPI gvec_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI gvec_GetAt(void *iface, UINT32 index, IUnknown **value)
{
    struct generic_vec_view *impl = iface;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    if (*value) IUnknown_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI gvec_get_Size(void *iface, UINT32 *value)
{
    struct generic_vec_view *impl = iface;
    if (!value) return E_INVALIDARG;
    *value = impl->count;
    return S_OK;
}

static HRESULT WINAPI gvec_IndexOf(void *iface, IUnknown *elem, UINT32 *index, boolean *found)
{
    struct generic_vec_view *impl = iface;
    UINT32 i;
    if (!index || !found) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == elem)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    *index = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI gvec_GetMany(void *iface, UINT32 start, UINT32 cap, IUnknown **items, UINT32 *actual)
{
    struct generic_vec_view *impl = iface;
    UINT32 n = 0;
    if (!actual || (cap && !items)) return E_INVALIDARG;
    if (cap) memset(items, 0, cap * sizeof(*items));
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IUnknown_AddRef(items[n]);
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct generic_vec_vtbl gvec_vtbl =
{
    gvec_QI, gvec_AddRef, gvec_Release,
    gvec_GetIids, gvec_GetRuntimeClassName, gvec_GetTrustLevel,
    gvec_GetAt, gvec_get_Size, gvec_IndexOf, gvec_GetMany,
};

static inline struct generic_vec_view *gvec_from_iterable(void *iface)
{
    return CONTAINING_RECORD(iface, struct generic_vec_view, iter_vtbl);
}

static HRESULT WINAPI giterable_QI(void *iface, REFIID iid, void **out)
{
    return gvec_QI(gvec_from_iterable(iface), iid, out);
}

static ULONG WINAPI giterable_AddRef(void *iface)
{
    return gvec_AddRef(gvec_from_iterable(iface));
}

static ULONG WINAPI giterable_Release(void *iface)
{
    return gvec_Release(gvec_from_iterable(iface));
}

static HRESULT WINAPI giterable_GetIids(void *iface, ULONG *c, IID **iids)
{
    return gvec_GetIids(gvec_from_iterable(iface), c, iids);
}

static HRESULT WINAPI giterable_GetRuntimeClassName(void *iface, HSTRING *name)
{
    return gvec_GetRuntimeClassName(gvec_from_iterable(iface), name);
}

static HRESULT WINAPI giterable_GetTrustLevel(void *iface, TrustLevel *level)
{
    return gvec_GetTrustLevel(gvec_from_iterable(iface), level);
}

static HRESULT WINAPI giterable_First(void *iface, void **value)
{
    struct generic_vec_view *vec = gvec_from_iterable(iface);
    struct generic_vec_iter *iter;
    if (!value) return E_INVALIDARG;
    if (!(iter = calloc(1, sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->vtbl = &giter_vtbl;
    iter->ref = 1;
    iter->vec = vec;
    gvec_AddRef(vec);
    CoCreateFreeThreadedMarshaler((IUnknown *)iter, &iter->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *value = iter;
    return S_OK;
}

static const struct generic_iterable_vtbl giterable_vtbl =
{
    giterable_QI, giterable_AddRef, giterable_Release,
    giterable_GetIids, giterable_GetRuntimeClassName, giterable_GetTrustLevel,
    giterable_First,
};

/* Takes ownership of refcounted COM pointers in `items` */
static HRESULT generic_vec_create(REFIID iid_vec, REFIID iid_iterable, REFIID iid_iterator,
                                  IUnknown **items, UINT32 count, void **out)
{
    struct generic_vec_view *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vec_vtbl = &gvec_vtbl;
    impl->iter_vtbl = &giterable_vtbl;
    impl->ref = 1;
    impl->iid_vec = *iid_vec;
    impl->iid_iterable = *iid_iterable;
    impl->iid_iterator = *iid_iterator;
    impl->count = count;
    if (count)
    {
        impl->items = malloc(count * sizeof(IUnknown *));
        if (!impl->items)
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        memcpy(impl->items, items, count * sizeof(IUnknown *));
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Immediate completed IAsyncOperation<IUnknown*> (for StorageFile / IRandomAccessStream)
 * ===================================================================== */
static LONG async_op_next_id = 0;

struct async_op_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, IUnknown **);
};

typedef HRESULT (WINAPI *async_handler_invoke_fn)(IUnknown *handler, void *op, AsyncStatus status);

struct completed_async_op
{
    const struct async_op_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IUnknown *handler;
    IUnknown *result;
};

static HRESULT WINAPI async_op_QI(void *iface, REFIID iid, void **out)
{
    struct completed_async_op *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_op_AddRef(void *iface)
{
    struct completed_async_op *impl = iface;
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI async_op_Release(void *iface)
{
    struct completed_async_op *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IUnknown_Release(impl->handler);
        if (impl->result) IUnknown_Release(impl->result);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI async_op_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct completed_async_op *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return alloc_iids(list, 2, c, iids);
}

static HRESULT WINAPI async_op_GetRuntimeClassName(void *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1", 36, name);
}

static HRESULT WINAPI async_op_GetTrustLevel(void *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_op_put_Completed(void *iface, IUnknown *handler)
{
    struct completed_async_op *impl = iface;
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        /* Delegate Invoke is slot 3 right after IUnknown::QI/AddRef/Release */
        void **vtbl = *(void ***)handler;
        async_handler_invoke_fn invoke = (async_handler_invoke_fn)vtbl[3];
        IUnknown_AddRef((IUnknown *)iface);
        IUnknown_AddRef(handler);
        invoke(handler, iface, st);
        IUnknown_Release(handler);
        IUnknown_Release((IUnknown *)iface);
    }
    return S_OK;
}

static HRESULT WINAPI async_op_get_Completed(void *iface, IUnknown **handler)
{
    struct completed_async_op *impl = iface;
    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI async_op_GetResults(void *iface, IUnknown **results)
{
    struct completed_async_op *impl = iface;
    HRESULT hr;
    if (!results) return E_INVALIDARG;
    *results = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    if (FAILED(impl->error_code))
    {
        hr = impl->error_code;
        ReleaseSRWLockShared(&impl->lock);
        return hr;
    }
    *results = impl->result;
    if (*results) IUnknown_AddRef(*results);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const struct async_op_vtbl completed_async_op_vtbl =
{
    async_op_QI, async_op_AddRef, async_op_Release,
    async_op_GetIids, async_op_GetRuntimeClassName, async_op_GetTrustLevel,
    async_op_put_Completed, async_op_get_Completed, async_op_GetResults,
};

static inline struct completed_async_op *async_from_info(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct completed_async_op, IAsyncInfo_iface);
}

static HRESULT WINAPI ainfo_QI(IAsyncInfo *iface, REFIID iid, void **out)
{
    return async_op_QI(async_from_info(iface), iid, out);
}
static ULONG WINAPI ainfo_AddRef(IAsyncInfo *iface) { return async_op_AddRef(async_from_info(iface)); }
static ULONG WINAPI ainfo_Release(IAsyncInfo *iface) { return async_op_Release(async_from_info(iface)); }
static HRESULT WINAPI ainfo_GetIids(IAsyncInfo *iface, ULONG *c, IID **iids) { return async_op_GetIids(async_from_info(iface), c, iids); }
static HRESULT WINAPI ainfo_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *n) { return async_op_GetRuntimeClassName(async_from_info(iface), n); }
static HRESULT WINAPI ainfo_GetTrustLevel(IAsyncInfo *iface, TrustLevel *l) { return async_op_GetTrustLevel(async_from_info(iface), l); }

static HRESULT WINAPI ainfo_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct completed_async_op *impl = async_from_info(iface);
    if (!id) return E_INVALIDARG;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI ainfo_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct completed_async_op *impl = async_from_info(iface);
    if (!status) return E_INVALIDARG;
    *status = impl->status;
    return S_OK;
}

static HRESULT WINAPI ainfo_get_ErrorCode(IAsyncInfo *iface, HRESULT *code)
{
    struct completed_async_op *impl = async_from_info(iface);
    if (!code) return E_INVALIDARG;
    *code = impl->error_code;
    return S_OK;
}

static HRESULT WINAPI ainfo_Cancel(IAsyncInfo *iface) { return S_OK; }

static HRESULT WINAPI ainfo_Close(IAsyncInfo *iface)
{
    struct completed_async_op *impl = async_from_info(iface);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    if (impl->result)
    {
        IUnknown_Release(impl->result);
        impl->result = NULL;
    }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl ainfo_vtbl =
{
    ainfo_QI, ainfo_AddRef, ainfo_Release,
    ainfo_GetIids, ainfo_GetRuntimeClassName, ainfo_GetTrustLevel,
    ainfo_get_Id, ainfo_get_Status, ainfo_get_ErrorCode, ainfo_Cancel, ainfo_Close,
};

/* Takes ownership of `result` (adds no ref; caller hands over its ref) */
static HRESULT completed_async_op_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    struct completed_async_op *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl))))
    {
        if (result) IUnknown_Release(result);
        return E_OUTOFMEMORY;
    }
    impl->vtbl = &completed_async_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ainfo_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&async_op_next_id);
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release(result);
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Minimal fallback IStorageFile/IStorageItem for GetValueAsFileAsync
 * (used only when Windows.Storage.StorageFile is not registered)
 * ===================================================================== */
struct fallback_storage_file
{
    IStorageFile IStorageFile_iface;
    IStorageItem IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *path;
};

static inline struct fallback_storage_file *impl_from_fallback_file(IStorageFile *iface)
{
    return CONTAINING_RECORD(iface, struct fallback_storage_file, IStorageFile_iface);
}

static HRESULT WINAPI fbfile_QI(IStorageFile *iface, REFIID iid, void **out)
{
    struct fallback_storage_file *impl = impl_from_fallback_file(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorageFile))
    {
        *out = &impl->IStorageFile_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorageItem))
    {
        *out = &impl->IStorageItem_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI fbfile_AddRef(IStorageFile *iface)
{
    return InterlockedIncrement(&impl_from_fallback_file(iface)->ref);
}

static ULONG WINAPI fbfile_Release(IStorageFile *iface)
{
    struct fallback_storage_file *impl = impl_from_fallback_file(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->path);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI fbfile_GetIids(IStorageFile *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IStorageFile, IID_IStorageItem };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI fbfile_GetRuntimeClassName(IStorageFile *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Storage.StorageFile", 27, name);
}

static HRESULT WINAPI fbfile_GetTrustLevel(IStorageFile *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI fbfile_get_FileType(IStorageFile *iface, HSTRING *value)
{
    struct fallback_storage_file *impl = impl_from_fallback_file(iface);
    const WCHAR *dot;
    if (!value) return E_INVALIDARG;
    dot = wcsrchr(impl->path, L'.');
    if (!dot) return WindowsCreateString(L"", 0, value);
    return WindowsCreateString(dot, (UINT32)wcslen(dot), value);
}

static HRESULT WINAPI fbfile_get_ContentType(IStorageFile *iface, HSTRING *value)
{
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(L"application/octet-stream", 24, value);
}

static HRESULT WINAPI fbfile_OpenAsync(IStorageFile *iface, FileAccessMode mode,
                                       IAsyncOperation_IRandomAccessStream **op)
{
    return E_NOTIMPL;
}
static HRESULT WINAPI fbfile_OpenTransactedWriteAsync(IStorageFile *iface,
                                                      IAsyncOperation_StorageStreamTransaction **op)
{
    return E_NOTIMPL;
}
static HRESULT WINAPI fbfile_Copy1(IStorageFile *iface, IStorageFolder *f, IAsyncOperation_StorageFile **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_Copy2(IStorageFile *iface, IStorageFolder *f, HSTRING n, IAsyncOperation_StorageFile **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_Copy3(IStorageFile *iface, IStorageFolder *f, HSTRING n, NameCollisionOption o, IAsyncOperation_StorageFile **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_CopyAndReplace(IStorageFile *iface, IStorageFile *f, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_Move1(IStorageFile *iface, IStorageFolder *f, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_Move2(IStorageFile *iface, IStorageFolder *f, HSTRING n, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_Move3(IStorageFile *iface, IStorageFolder *f, HSTRING n, NameCollisionOption o, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbfile_MoveAndReplace(IStorageFile *iface, IStorageFile *f, IAsyncAction **op) { return E_NOTIMPL; }

static const IStorageFileVtbl fbfile_vtbl =
{
    fbfile_QI, fbfile_AddRef, fbfile_Release,
    fbfile_GetIids, fbfile_GetRuntimeClassName, fbfile_GetTrustLevel,
    fbfile_get_FileType, fbfile_get_ContentType,
    fbfile_OpenAsync, fbfile_OpenTransactedWriteAsync,
    fbfile_Copy1, fbfile_Copy2, fbfile_Copy3, fbfile_CopyAndReplace,
    fbfile_Move1, fbfile_Move2, fbfile_Move3, fbfile_MoveAndReplace,
};

DEFINE_IINSPECTABLE(fbitem, IStorageItem, struct fallback_storage_file, IStorageFile_iface)

static HRESULT WINAPI fbitem_Rename1(IStorageItem *iface, HSTRING n, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbitem_Rename2(IStorageItem *iface, HSTRING n, NameCollisionOption o, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbitem_Delete1(IStorageItem *iface, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbitem_Delete2(IStorageItem *iface, StorageDeleteOption o, IAsyncAction **op) { return E_NOTIMPL; }
static HRESULT WINAPI fbitem_GetBasicProps(IStorageItem *iface, IAsyncOperation_BasicProperties **op) { return E_NOTIMPL; }

static HRESULT WINAPI fbitem_get_Name(IStorageItem *iface, HSTRING *value)
{
    struct fallback_storage_file *impl = impl_from_IStorageItem(iface);
    const WCHAR *slash;
    if (!value) return E_INVALIDARG;
    slash = wcsrchr(impl->path, L'\\');
    if (!slash) slash = wcsrchr(impl->path, L'/');
    slash = slash ? slash + 1 : impl->path;
    return WindowsCreateString(slash, (UINT32)wcslen(slash), value);
}

static HRESULT WINAPI fbitem_get_Path(IStorageItem *iface, HSTRING *value)
{
    struct fallback_storage_file *impl = impl_from_IStorageItem(iface);
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(impl->path, (UINT32)wcslen(impl->path), value);
}

static HRESULT WINAPI fbitem_get_Attributes(IStorageItem *iface, FileAttributes *value)
{
    struct fallback_storage_file *impl = impl_from_IStorageItem(iface);
    DWORD attr;
    if (!value) return E_INVALIDARG;
    attr = GetFileAttributesW(impl->path);
    if (attr == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(GetLastError());
    *value = (FileAttributes)(attr & (FileAttributes_ReadOnly | FileAttributes_Directory |
                                      FileAttributes_Archive | FileAttributes_Temporary |
                                      FileAttributes_LocallyIncomplete));
    return S_OK;
}

static HRESULT WINAPI fbitem_get_DateCreated(IStorageItem *iface, DateTime *value)
{
    struct fallback_storage_file *impl = impl_from_IStorageItem(iface);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!value) return E_INVALIDARG;
    if (!GetFileAttributesExW(impl->path, GetFileExInfoStandard, &data))
        return HRESULT_FROM_WIN32(GetLastError());
    value->UniversalTime = ((INT64)data.ftCreationTime.dwHighDateTime << 32) |
                           data.ftCreationTime.dwLowDateTime;
    return S_OK;
}

static HRESULT WINAPI fbitem_IsOfType(IStorageItem *iface, StorageItemTypes type, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = (type & StorageItemTypes_File) != 0;
    return S_OK;
}

static const IStorageItemVtbl fbitem_vtbl =
{
    fbitem_QueryInterface, fbitem_AddRef, fbitem_Release,
    fbitem_GetIids, fbitem_GetRuntimeClassName, fbitem_GetTrustLevel,
    fbitem_Rename1, fbitem_Rename2, fbitem_Delete1, fbitem_Delete2,
    fbitem_GetBasicProps, fbitem_get_Name, fbitem_get_Path,
    fbitem_get_Attributes, fbitem_get_DateCreated, fbitem_IsOfType,
};

static HRESULT create_storage_file_async_for_path(const WCHAR *full_path,
                                                  IAsyncOperation_StorageFile **op)
{
    HSTRING cls = NULL, hpath = NULL;
    IActivationFactory *af = NULL;
    local_IStorageFileStatics *sfs = NULL;
    HRESULT hr;

    /* Try canonical Windows.Storage.StorageFile first */
    hr = WindowsCreateString(L"Windows.Storage.StorageFile", 27, &cls);
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
        WindowsDeleteString(cls);
    }
    if (SUCCEEDED(hr) && af)
    {
        hr = IActivationFactory_QueryInterface(af, &local_IID_IStorageFileStatics, (void **)&sfs);
        IActivationFactory_Release(af);
        if (SUCCEEDED(hr) && sfs)
        {
            hr = WindowsCreateString(full_path, (UINT32)wcslen(full_path), &hpath);
            if (SUCCEEDED(hr))
            {
                hr = sfs->lpVtbl->GetFileFromPathAsync(sfs, hpath, op);
                WindowsDeleteString(hpath);
            }
            sfs->lpVtbl->Release(sfs);
            if (SUCCEEDED(hr)) return hr;
        }
    }

    /* Fallback: check disk and return completed async op wrapping local StorageFile */
    {
        DWORD attr = GetFileAttributesW(full_path);
        struct fallback_storage_file *file;

        if (attr == INVALID_FILE_ATTRIBUTES)
            return completed_async_op_create(&IID_IAsyncOperation_StorageFile,
                                             HRESULT_FROM_WIN32(GetLastError()), NULL, (void **)op);
        if (attr & FILE_ATTRIBUTE_DIRECTORY)
            return completed_async_op_create(&IID_IAsyncOperation_StorageFile,
                                             HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), NULL, (void **)op);

        if (!(file = calloc(1, sizeof(*file)))) return E_OUTOFMEMORY;
        file->IStorageFile_iface.lpVtbl = &fbfile_vtbl;
        file->IStorageItem_iface.lpVtbl = &fbitem_vtbl;
        file->ref = 1;
        file->path = wcsdup(full_path);
        if (!file->path)
        {
            free(file);
            return E_OUTOFMEMORY;
        }
        CoCreateFreeThreadedMarshaler((IUnknown *)&file->IStorageFile_iface, &file->ftm);
        InterlockedIncrement(&mrm_module_ref);
        return completed_async_op_create(&IID_IAsyncOperation_StorageFile, S_OK,
                                         (IUnknown *)&file->IStorageFile_iface, (void **)op);
    }
}

static HRESULT create_memory_stream_with_bytes(const BYTE *bytes, UINT32 len,
                                               IRandomAccessStream **out)
{
    HSTRING cls = NULL;
    IInspectable *insp = NULL;
    IRandomAccessStream *ras = NULL;
    IOutputStream *os = NULL;
    IActivationFactory *buf_af = NULL;
    IBufferFactory *bf = NULL;
    IBuffer *buf = NULL;
    IBufferByteAccess *bba = NULL;
    BYTE *ptr = NULL;
    __FIAsyncOperationWithProgress_2_UINT32_UINT32 *write_op = NULL;
    HRESULT hr;

    *out = NULL;

    hr = WindowsCreateString(RuntimeClass_Windows_Storage_Streams_InMemoryRandomAccessStream,
                             (UINT32)wcslen(RuntimeClass_Windows_Storage_Streams_InMemoryRandomAccessStream),
                             &cls);
    if (FAILED(hr)) return hr;
    hr = RoActivateInstance(cls, &insp);
    WindowsDeleteString(cls);
    if (FAILED(hr)) return hr;

    hr = IInspectable_QueryInterface(insp, &IID_IRandomAccessStream, (void **)&ras);
    IInspectable_Release(insp);
    if (FAILED(hr)) return hr;

    if (len > 0)
    {
        hr = WindowsCreateString(RuntimeClass_Windows_Storage_Streams_Buffer,
                                 (UINT32)wcslen(RuntimeClass_Windows_Storage_Streams_Buffer), &cls);
        if (SUCCEEDED(hr))
        {
            hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&buf_af);
            WindowsDeleteString(cls);
        }
        if (SUCCEEDED(hr))
        {
            hr = IActivationFactory_QueryInterface(buf_af, &IID_IBufferFactory, (void **)&bf);
            IActivationFactory_Release(buf_af);
        }
        if (SUCCEEDED(hr))
        {
            hr = IBufferFactory_Create(bf, len, &buf);
            IBufferFactory_Release(bf);
        }
        if (SUCCEEDED(hr))
            hr = IBuffer_put_Length(buf, len);
        if (SUCCEEDED(hr))
            hr = IBuffer_QueryInterface(buf, &IID_IBufferByteAccess, (void **)&bba);
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer(bba, &ptr);
            if (SUCCEEDED(hr) && ptr) memcpy(ptr, bytes, len);
            IBufferByteAccess_Release(bba);
        }
        if (SUCCEEDED(hr))
            hr = IRandomAccessStream_QueryInterface(ras, &IID_IOutputStream, (void **)&os);
        if (SUCCEEDED(hr))
        {
            hr = IOutputStream_WriteAsync(os, buf, &write_op);
            IOutputStream_Release(os);
        }
        if (SUCCEEDED(hr) && write_op)
        {
            IAsyncInfo *ai = NULL;
            if (SUCCEEDED(__FIAsyncOperationWithProgress_2_UINT32_UINT32_QueryInterface(write_op, &IID_IAsyncInfo, (void **)&ai)))
            {
                AsyncStatus st = Started;
                DWORD tries = 0;
                while (SUCCEEDED(IAsyncInfo_get_Status(ai, &st)) && st == Started && tries++ < 500)
                    Sleep(1);
                IAsyncInfo_Release(ai);
            }
            {
                UINT32 written = 0;
                hr = __FIAsyncOperationWithProgress_2_UINT32_UINT32_GetResults(write_op, &written);
            }
            __FIAsyncOperationWithProgress_2_UINT32_UINT32_Release(write_op);
        }
        if (buf) IBuffer_Release(buf);
        if (FAILED(hr))
        {
            IRandomAccessStream_Release(ras);
            return hr;
        }
        IRandomAccessStream_Seek(ras, 0);
    }

    *out = ras;
    return S_OK;
}

/* =====================================================================
 * ResourceQualifier
 * ===================================================================== */
struct resource_qualifier
{
    IResourceQualifier IResourceQualifier_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *name;
    WCHAR *value;
    boolean is_default;
    boolean is_match;
    double score;
};

static inline struct resource_qualifier *impl_from_IResourceQualifier(IResourceQualifier *iface)
{
    return CONTAINING_RECORD(iface, struct resource_qualifier, IResourceQualifier_iface);
}

static HRESULT WINAPI rqual_QI(IResourceQualifier *iface, REFIID iid, void **out)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceQualifier))
    {
        *out = &impl->IResourceQualifier_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rqual_AddRef(IResourceQualifier *iface)
{
    return InterlockedIncrement(&impl_from_IResourceQualifier(iface)->ref);
}

static ULONG WINAPI rqual_Release(IResourceQualifier *iface)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->name);
        free(impl->value);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rqual_GetIids(IResourceQualifier *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IResourceQualifier };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rqual_GetRuntimeClassName(IResourceQualifier *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceQualifier,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceQualifier),
                               name);
}

static HRESULT WINAPI rqual_GetTrustLevel(IResourceQualifier *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rqual_get_QualifierName(IResourceQualifier *iface, HSTRING *value)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(impl->name, (UINT32)wcslen(impl->name), value);
}

static HRESULT WINAPI rqual_get_QualifierValue(IResourceQualifier *iface, HSTRING *value)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(impl->value, (UINT32)wcslen(impl->value), value);
}

static HRESULT WINAPI rqual_get_IsDefault(IResourceQualifier *iface, boolean *value)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_default;
    return S_OK;
}

static HRESULT WINAPI rqual_get_IsMatch(IResourceQualifier *iface, boolean *value)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_match;
    return S_OK;
}

static HRESULT WINAPI rqual_get_Score(IResourceQualifier *iface, DOUBLE *value)
{
    struct resource_qualifier *impl = impl_from_IResourceQualifier(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->score;
    return S_OK;
}

static const IResourceQualifierVtbl rqual_vtbl =
{
    rqual_QI, rqual_AddRef, rqual_Release,
    rqual_GetIids, rqual_GetRuntimeClassName, rqual_GetTrustLevel,
    rqual_get_QualifierName, rqual_get_QualifierValue,
    rqual_get_IsDefault, rqual_get_IsMatch, rqual_get_Score,
};

static HRESULT resource_qualifier_create(const WCHAR *name, const WCHAR *value,
                                         boolean is_default, boolean is_match, double score,
                                         IResourceQualifier **out)
{
    struct resource_qualifier *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IResourceQualifier_iface.lpVtbl = &rqual_vtbl;
    impl->ref = 1;
    impl->name = wcsdup(name ? name : L"");
    impl->value = wcsdup(value ? value : L"");
    if (!impl->name || !impl->value)
    {
        free(impl->name);
        free(impl->value);
        free(impl);
        return E_OUTOFMEMORY;
    }
    impl->is_default = is_default;
    impl->is_match = is_match;
    impl->score = score;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IResourceQualifier_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->IResourceQualifier_iface;
    return S_OK;
}

/* =====================================================================
 * ResourceCandidate
 * ===================================================================== */
struct resource_candidate
{
    IResourceCandidate IResourceCandidate_iface;
    IResourceCandidate2 IResourceCandidate2_iface;
    IResourceCandidate3 IResourceCandidate3_iface;
    IUnknown *ftm;
    LONG ref;
    struct pri_candidate cand;
    boolean is_match;
    boolean is_match_as_default;
    boolean is_default;
    struct mrm_eval_qualifier *quals;
    UINT32 num_quals;
};

static inline struct resource_candidate *impl_from_IResourceCandidate(IResourceCandidate *iface)
{
    return CONTAINING_RECORD(iface, struct resource_candidate, IResourceCandidate_iface);
}

static HRESULT WINAPI rcand_QI(IResourceCandidate *iface, REFIID iid, void **out)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceCandidate))
    {
        *out = &impl->IResourceCandidate_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceCandidate2))
    {
        *out = &impl->IResourceCandidate2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceCandidate3))
    {
        *out = &impl->IResourceCandidate3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rcand_AddRef(IResourceCandidate *iface)
{
    return InterlockedIncrement(&impl_from_IResourceCandidate(iface)->ref);
}

static ULONG WINAPI rcand_Release(IResourceCandidate *iface)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        pri_candidate_free_fields(&impl->cand);
        for (i = 0; i < impl->num_quals; i++) free(impl->quals[i].value);
        free(impl->quals);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rcand_GetIids(IResourceCandidate *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IResourceCandidate, IID_IResourceCandidate2, IID_IResourceCandidate3 };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rcand_GetRuntimeClassName(IResourceCandidate *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceCandidate,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceCandidate),
                               name);
}

static HRESULT WINAPI rcand_GetTrustLevel(IResourceCandidate *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rcand_get_Qualifiers(IResourceCandidate *iface,
                                           IVectorView_ResourceQualifier **value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    IUnknown **items = NULL;
    UINT32 i;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->num_quals)
    {
        items = calloc(impl->num_quals, sizeof(*items));
        if (!items) return E_OUTOFMEMORY;
        for (i = 0; i < impl->num_quals; i++)
        {
            IResourceQualifier *q = NULL;
            hr = resource_qualifier_create(impl->quals[i].name, impl->quals[i].value,
                                           impl->quals[i].is_default, impl->quals[i].is_match,
                                           impl->quals[i].score, &q);
            if (FAILED(hr))
            {
                while (i--) IUnknown_Release(items[i]);
                free(items);
                return hr;
            }
            items[i] = (IUnknown *)q;
        }
    }
    hr = generic_vec_create(&IID_IVectorView_ResourceQualifier, &IID_IIterable_ResourceQualifier,
                            &IID_IIterator_ResourceQualifier, items, impl->num_quals, (void **)value);
    if (FAILED(hr) && items)
    {
        for (i = 0; i < impl->num_quals; i++) IUnknown_Release(items[i]);
    }
    free(items);
    return hr;
}

static HRESULT WINAPI rcand_get_IsMatch(IResourceCandidate *iface, boolean *value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_match;
    return S_OK;
}

static HRESULT WINAPI rcand_get_IsMatchAsDefault(IResourceCandidate *iface, boolean *value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_match_as_default;
    return S_OK;
}

static HRESULT WINAPI rcand_get_IsDefault(IResourceCandidate *iface, boolean *value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->is_default;
    return S_OK;
}

static HRESULT WINAPI rcand_get_ValueAsString(IResourceCandidate *iface, HSTRING *result)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (impl->cand.kind == ResourceCandidateKind_EmbeddedData)
        return HRESULT_FROM_WIN32(ERROR_MRM_RESOURCE_TYPE_MISMATCH);
    if (!impl->cand.value_str) return S_OK;
    return WindowsCreateString(impl->cand.value_str, (UINT32)wcslen(impl->cand.value_str), result);
}

static BOOL build_candidate_file_path(const struct pri_candidate *cand, WCHAR *out, UINT32 cap)
{
    const WCHAR *rel = cand->value_str;
    UINT32 i;
    if (!rel || !rel[0]) return FALSE;
    if ((rel[0] && rel[1] == L':') || (rel[0] == L'\\' && rel[1] == L'\\'))
    {
        if (wcslen(rel) >= cap) return FALSE;
        wcscpy(out, rel);
    }
    else if (cand->pri_dir && cand->pri_dir[0])
    {
        while (*rel == L'\\' || *rel == L'/') rel++;
        if (wcslen(cand->pri_dir) + 1 + wcslen(rel) >= cap) return FALSE;
        swprintf(out, cap, L"%s\\%s", cand->pri_dir, rel);
    }
    else
    {
        if (wcslen(rel) >= cap) return FALSE;
        wcscpy(out, rel);
    }
    for (i = 0; out[i]; i++)
        if (out[i] == L'/') out[i] = L'\\';
    return TRUE;
}

static HRESULT WINAPI rcand_GetValueAsFileAsync(IResourceCandidate *iface,
                                                IAsyncOperation_StorageFile **operation)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    WCHAR full_path[MAX_PATH];

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (impl->cand.kind != ResourceCandidateKind_File)
        return HRESULT_FROM_WIN32(ERROR_MRM_RESOURCE_TYPE_MISMATCH);
    if (!build_candidate_file_path(&impl->cand, full_path, ARRAY_SIZE(full_path)))
        return HRESULT_FROM_WIN32(ERROR_MRM_FILEPATH_TOO_LONG);
    return create_storage_file_async_for_path(full_path, operation);
}

static HRESULT WINAPI rcand_GetQualifierValue(IResourceCandidate *iface, HSTRING qualifier_name,
                                              HSTRING *value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate(iface);
    const WCHAR *qname;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!qualifier_name || WindowsIsStringEmpty(qualifier_name)) return S_OK;
    qname = WindowsGetStringRawBuffer(qualifier_name, NULL);

    for (i = 0; i < impl->num_quals; i++)
    {
        if (!_wcsicmp(impl->quals[i].name, qname))
            return WindowsCreateString(impl->quals[i].value, (UINT32)wcslen(impl->quals[i].value), value);
    }
    return S_OK;
}

static const IResourceCandidateVtbl rcand_vtbl =
{
    rcand_QI, rcand_AddRef, rcand_Release,
    rcand_GetIids, rcand_GetRuntimeClassName, rcand_GetTrustLevel,
    rcand_get_Qualifiers, rcand_get_IsMatch, rcand_get_IsMatchAsDefault,
    rcand_get_IsDefault, rcand_get_ValueAsString, rcand_GetValueAsFileAsync,
    rcand_GetQualifierValue,
};

DEFINE_IINSPECTABLE(rcand2, IResourceCandidate2, struct resource_candidate, IResourceCandidate_iface)

static HRESULT WINAPI rcand2_GetValueAsStreamAsync(IResourceCandidate2 *iface,
                                                   IAsyncOperation_IRandomAccessStream **operation)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate2(iface);
    IRandomAccessStream *ras = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    if (impl->cand.kind == ResourceCandidateKind_EmbeddedData)
    {
        hr = create_memory_stream_with_bytes(impl->cand.data, impl->cand.data_len, &ras);
        return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream, hr,
                                         (IUnknown *)ras, (void **)operation);
    }
    if (impl->cand.kind == ResourceCandidateKind_String)
    {
        const WCHAR *s = impl->cand.value_str ? impl->cand.value_str : L"";
        UINT32 bytes = (UINT32)(wcslen(s) * sizeof(WCHAR));
        hr = create_memory_stream_with_bytes((const BYTE *)s, bytes, &ras);
        return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream, hr,
                                         (IUnknown *)ras, (void **)operation);
    }
    /* File candidate: read bytes from disk into stream */
    {
        WCHAR full_path[MAX_PATH];
        HANDLE hfile;
        LARGE_INTEGER li;
        BYTE *buf;
        DWORD rd = 0;

        if (!build_candidate_file_path(&impl->cand, full_path, ARRAY_SIZE(full_path)))
            return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream,
                                             HRESULT_FROM_WIN32(ERROR_MRM_FILEPATH_TOO_LONG),
                                             NULL, (void **)operation);

        hfile = CreateFileW(full_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hfile == INVALID_HANDLE_VALUE)
            return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream,
                                             HRESULT_FROM_WIN32(GetLastError()),
                                             NULL, (void **)operation);

        if (!GetFileSizeEx(hfile, &li) || li.QuadPart < 0 || li.QuadPart > 64 * 1024 * 1024)
        {
            CloseHandle(hfile);
            return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream,
                                             E_FAIL, NULL, (void **)operation);
        }
        buf = li.QuadPart ? malloc((size_t)li.QuadPart) : NULL;
        if (li.QuadPart && !buf)
        {
            CloseHandle(hfile);
            return E_OUTOFMEMORY;
        }
        if (li.QuadPart && !ReadFile(hfile, buf, (DWORD)li.QuadPart, &rd, NULL))
        {
            DWORD err = GetLastError();
            free(buf);
            CloseHandle(hfile);
            return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream,
                                             HRESULT_FROM_WIN32(err), NULL, (void **)operation);
        }
        CloseHandle(hfile);
        hr = create_memory_stream_with_bytes(buf, rd, &ras);
        free(buf);
        return completed_async_op_create(&IID_IAsyncOperation_IRandomAccessStream, hr,
                                         (IUnknown *)ras, (void **)operation);
    }
}

static const IResourceCandidate2Vtbl rcand2_vtbl =
{
    rcand2_QueryInterface, rcand2_AddRef, rcand2_Release,
    rcand2_GetIids, rcand2_GetRuntimeClassName, rcand2_GetTrustLevel,
    rcand2_GetValueAsStreamAsync,
};

DEFINE_IINSPECTABLE(rcand3, IResourceCandidate3, struct resource_candidate, IResourceCandidate_iface)

static HRESULT WINAPI rcand3_get_Kind(IResourceCandidate3 *iface, ResourceCandidateKind *value)
{
    struct resource_candidate *impl = impl_from_IResourceCandidate3(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->cand.kind;
    return S_OK;
}

static const IResourceCandidate3Vtbl rcand3_vtbl =
{
    rcand3_QueryInterface, rcand3_AddRef, rcand3_Release,
    rcand3_GetIids, rcand3_GetRuntimeClassName, rcand3_GetTrustLevel,
    rcand3_get_Kind,
};

static HRESULT resource_candidate_create_from_eval(const struct mrm_eval_candidate *eval,
                                                   IResourceCandidate **out)
{
    struct resource_candidate *impl;
    UINT32 i;
    HRESULT hr;

    if (!out || !eval || !eval->cand) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IResourceCandidate_iface.lpVtbl = &rcand_vtbl;
    impl->IResourceCandidate2_iface.lpVtbl = &rcand2_vtbl;
    impl->IResourceCandidate3_iface.lpVtbl = &rcand3_vtbl;
    impl->ref = 1;

    hr = pri_candidate_clone(eval->cand, &impl->cand);
    if (FAILED(hr))
    {
        free(impl);
        return hr;
    }

    impl->is_match = eval->is_match;
    impl->is_match_as_default = eval->is_match_as_default;
    impl->is_default = eval->is_default;

    if (eval->num_quals)
    {
        impl->quals = calloc(eval->num_quals, sizeof(*impl->quals));
        if (!impl->quals)
        {
            pri_candidate_free_fields(&impl->cand);
            free(impl);
            return E_OUTOFMEMORY;
        }
        impl->num_quals = eval->num_quals;
        for (i = 0; i < eval->num_quals; i++)
        {
            impl->quals[i] = eval->quals[i];
            impl->quals[i].value = wcsdup(eval->quals[i].value ? eval->quals[i].value : L"");
            if (!impl->quals[i].value)
            {
                while (i--) free(impl->quals[i].value);
                free(impl->quals);
                pri_candidate_free_fields(&impl->cand);
                free(impl);
                return E_OUTOFMEMORY;
            }
        }
    }

    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IResourceCandidate_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->IResourceCandidate_iface;
    return S_OK;
}

/* =====================================================================
 * NamedResource
 * ===================================================================== */
struct named_resource
{
    INamedResource INamedResource_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_store *store;
    WCHAR *map_name;
    WCHAR *full_path;
};

static inline struct named_resource *impl_from_INamedResource(INamedResource *iface)
{
    return CONTAINING_RECORD(iface, struct named_resource, INamedResource_iface);
}

static HRESULT WINAPI nres_QI(INamedResource *iface, REFIID iid, void **out)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_INamedResource))
    {
        *out = &impl->INamedResource_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI nres_AddRef(INamedResource *iface)
{
    return InterlockedIncrement(&impl_from_INamedResource(iface)->ref);
}

static ULONG WINAPI nres_Release(INamedResource *iface)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->map_name);
        free(impl->full_path);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI nres_GetIids(INamedResource *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_INamedResource };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI nres_GetRuntimeClassName(INamedResource *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_NamedResource,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_NamedResource),
                               name);
}

static HRESULT WINAPI nres_GetTrustLevel(INamedResource *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI nres_get_Uri(INamedResource *iface, IUriRuntimeClass **value)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    size_t len;
    WCHAR *uri_s;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    len = 16 + (impl->map_name ? wcslen(impl->map_name) : 0) + wcslen(impl->full_path);
    if (!(uri_s = malloc(len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    swprintf(uri_s, len, L"ms-resource://%s/%s", impl->map_name ? impl->map_name : L"", impl->full_path);
    hr = mrm_create_uri(uri_s, value);
    free(uri_s);
    return hr;
}

static HRESULT named_resource_resolve_internal(struct named_resource *impl,
                                               IResourceContext *context,
                                               BOOL single,
                                               IResourceCandidate **single_out,
                                               IVectorView_ResourceCandidate **all_out)
{
    struct pri_candidate *cands = NULL;
    UINT32 num_cands = 0, eval_count = 0, i;
    struct mrm_context_snapshot snap;
    struct mrm_eval_candidate *evals = NULL;
    HRESULT hr;

    hr = mrm_store_collect_candidates(impl->store, impl->map_name, impl->full_path,
                                      &cands, &num_cands, NULL);
    if (FAILED(hr)) return hr;
    if (!num_cands) return HRESULT_FROM_WIN32(ERROR_MRM_NO_CANDIDATE);

    mrm_context_snapshot_init(&snap);
    if (context)
        hr = resource_context_snapshot(context, &snap);
    else
    {
        hr = mrm_context_snapshot_populate_defaults(&snap);
        if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(&snap);
    }

    if (SUCCEEDED(hr))
        hr = mrm_evaluate_candidates(cands, num_cands, &snap, &evals, &eval_count);
    mrm_context_snapshot_free(&snap);

    if (SUCCEEDED(hr))
    {
        if (single)
        {
            if (!eval_count || (!evals[0].is_match && !evals[0].is_match_as_default && !evals[0].is_default))
                hr = HRESULT_FROM_WIN32(ERROR_MRM_NO_MATCH_OR_DEFAULT_CANDIDATE);
            else
                hr = resource_candidate_create_from_eval(&evals[0], single_out);
        }
        else
        {
            IUnknown **items = eval_count ? calloc(eval_count, sizeof(*items)) : NULL;
            if (eval_count && !items) hr = E_OUTOFMEMORY;
            else
            {
                for (i = 0; i < eval_count; i++)
                {
                    IResourceCandidate *rc = NULL;
                    hr = resource_candidate_create_from_eval(&evals[i], &rc);
                    if (FAILED(hr))
                    {
                        while (i--) IUnknown_Release(items[i]);
                        break;
                    }
                    items[i] = (IUnknown *)rc;
                }
                if (SUCCEEDED(hr))
                {
                    hr = generic_vec_create(&IID_IVectorView_ResourceCandidate,
                                            &IID_IIterable_ResourceCandidate,
                                            &IID_IIterator_ResourceCandidate,
                                            items, eval_count, (void **)all_out);
                    if (FAILED(hr))
                        for (i = 0; i < eval_count; i++) IUnknown_Release(items[i]);
                }
                free(items);
            }
        }
    }

    mrm_eval_candidates_free(evals, eval_count);
    for (i = 0; i < num_cands; i++) pri_candidate_free_fields(&cands[i]);
    free(cands);
    return hr;
}

static HRESULT WINAPI nres_get_Candidates(INamedResource *iface,
                                          IVectorView_ResourceCandidate **value)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return named_resource_resolve_internal(impl, NULL, FALSE, NULL, value);
}

static HRESULT WINAPI nres_Resolve(INamedResource *iface, IResourceCandidate **result)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    return named_resource_resolve_internal(impl, NULL, TRUE, result, NULL);
}

static HRESULT WINAPI nres_ResolveForContext(INamedResource *iface, IResourceContext *ctx,
                                             IResourceCandidate **result)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    return named_resource_resolve_internal(impl, ctx, TRUE, result, NULL);
}

static HRESULT WINAPI nres_ResolveAll(INamedResource *iface, IVectorView_ResourceCandidate **result)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    return named_resource_resolve_internal(impl, NULL, FALSE, NULL, result);
}

static HRESULT WINAPI nres_ResolveAllForContext(INamedResource *iface, IResourceContext *ctx,
                                                IVectorView_ResourceCandidate **result)
{
    struct named_resource *impl = impl_from_INamedResource(iface);
    if (!result) return E_INVALIDARG;
    *result = NULL;
    return named_resource_resolve_internal(impl, ctx, FALSE, NULL, result);
}

static const INamedResourceVtbl nres_vtbl =
{
    nres_QI, nres_AddRef, nres_Release,
    nres_GetIids, nres_GetRuntimeClassName, nres_GetTrustLevel,
    nres_get_Uri, nres_get_Candidates,
    nres_Resolve, nres_ResolveForContext,
    nres_ResolveAll, nres_ResolveAllForContext,
};

static HRESULT named_resource_create(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *full_path, INamedResource **out)
{
    struct named_resource *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->INamedResource_iface.lpVtbl = &nres_vtbl;
    impl->ref = 1;
    impl->store = store;
    impl->map_name = map_name ? wcsdup(map_name) : NULL;
    impl->full_path = wcsdup(full_path ? full_path : L"");
    if ((map_name && !impl->map_name) || !impl->full_path)
    {
        free(impl->map_name);
        free(impl->full_path);
        free(impl);
        return E_OUTOFMEMORY;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->INamedResource_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->INamedResource_iface;
    return S_OK;
}

/* =====================================================================
 * ObservableMap<HSTRING, HSTRING> for ResourceContext::QualifierValues
 * ===================================================================== */
struct map_changed_args_hstr
{
    IMapChangedEventArgs_HSTRING IMapChangedEventArgs_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    CollectionChange change;
    HSTRING key;
};

static inline struct map_changed_args_hstr *impl_from_IMapChangedEventArgs_HSTRING(IMapChangedEventArgs_HSTRING *i)
{
    return CONTAINING_RECORD(i, struct map_changed_args_hstr, IMapChangedEventArgs_HSTRING_iface);
}

static HRESULT WINAPI mca_QI(IMapChangedEventArgs_HSTRING *iface, REFIID iid, void **out)
{
    struct map_changed_args_hstr *impl = impl_from_IMapChangedEventArgs_HSTRING(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapChangedEventArgs_HSTRING))
    {
        *out = &impl->IMapChangedEventArgs_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mca_AddRef(IMapChangedEventArgs_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_IMapChangedEventArgs_HSTRING(iface)->ref);
}

static ULONG WINAPI mca_Release(IMapChangedEventArgs_HSTRING *iface)
{
    struct map_changed_args_hstr *impl = impl_from_IMapChangedEventArgs_HSTRING(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        WindowsDeleteString(impl->key);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI mca_GetIids(IMapChangedEventArgs_HSTRING *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IMapChangedEventArgs_HSTRING };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI mca_GetRuntimeClassName(IMapChangedEventArgs_HSTRING *iface, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IMapChangedEventArgs`1<String>", 61, n);
}
static HRESULT WINAPI mca_GetTrustLevel(IMapChangedEventArgs_HSTRING *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mca_get_CollectionChange(IMapChangedEventArgs_HSTRING *iface, CollectionChange *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_IMapChangedEventArgs_HSTRING(iface)->change;
    return S_OK;
}
static HRESULT WINAPI mca_get_Key(IMapChangedEventArgs_HSTRING *iface, HSTRING *v)
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_IMapChangedEventArgs_HSTRING(iface)->key, v);
}

static const IMapChangedEventArgs_HSTRINGVtbl mca_vtbl =
{
    mca_QI, mca_AddRef, mca_Release,
    mca_GetIids, mca_GetRuntimeClassName, mca_GetTrustLevel,
    mca_get_CollectionChange, mca_get_Key,
};

struct kvp_hstr_hstr
{
    IKeyValuePair_HSTRING_HSTRING IKeyValuePair_HSTRING_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    HSTRING value;
};

static inline struct kvp_hstr_hstr *impl_from_kvp_hh(IKeyValuePair_HSTRING_HSTRING *i)
{
    return CONTAINING_RECORD(i, struct kvp_hstr_hstr, IKeyValuePair_HSTRING_HSTRING_iface);
}

static HRESULT WINAPI kvp_hh_QI(IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    struct kvp_hstr_hstr *impl = impl_from_kvp_hh(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_HSTRING))
    {
        *out = &impl->IKeyValuePair_HSTRING_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI kvp_hh_AddRef(IKeyValuePair_HSTRING_HSTRING *i) { return InterlockedIncrement(&impl_from_kvp_hh(i)->ref); }
static ULONG WINAPI kvp_hh_Release(IKeyValuePair_HSTRING_HSTRING *i)
{
    struct kvp_hstr_hstr *impl = impl_from_kvp_hh(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        WindowsDeleteString(impl->key);
        WindowsDeleteString(impl->value);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}
static HRESULT WINAPI kvp_hh_GetIids(IKeyValuePair_HSTRING_HSTRING *i, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IKeyValuePair_HSTRING_HSTRING };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI kvp_hh_GetRuntimeClassName(IKeyValuePair_HSTRING_HSTRING *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IKeyValuePair`2<String, String>", 62, n);
}
static HRESULT WINAPI kvp_hh_GetTrustLevel(IKeyValuePair_HSTRING_HSTRING *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI kvp_hh_get_Key(IKeyValuePair_HSTRING_HSTRING *i, HSTRING *k)
{
    if (!k) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_kvp_hh(i)->key, k);
}
static HRESULT WINAPI kvp_hh_get_Value(IKeyValuePair_HSTRING_HSTRING *i, HSTRING *v)
{
    if (!v) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_kvp_hh(i)->value, v);
}

static const IKeyValuePair_HSTRING_HSTRINGVtbl kvp_hh_vtbl =
{
    kvp_hh_QI, kvp_hh_AddRef, kvp_hh_Release,
    kvp_hh_GetIids, kvp_hh_GetRuntimeClassName, kvp_hh_GetTrustLevel,
    kvp_hh_get_Key, kvp_hh_get_Value,
};

static HRESULT kvp_hh_create(const WCHAR *k, const WCHAR *v, IKeyValuePair_HSTRING_HSTRING **out)
{
    struct kvp_hstr_hstr *impl = calloc(1, sizeof(*impl));
    HRESULT hr;
    if (!impl) return E_OUTOFMEMORY;
    impl->IKeyValuePair_HSTRING_HSTRING_iface.lpVtbl = &kvp_hh_vtbl;
    impl->ref = 1;
    hr = WindowsCreateString(k, (UINT32)wcslen(k), &impl->key);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(v, (UINT32)wcslen(v), &impl->value);
    if (FAILED(hr))
    {
        WindowsDeleteString(impl->key);
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IKeyValuePair_HSTRING_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->IKeyValuePair_HSTRING_HSTRING_iface;
    return S_OK;
}

struct map_view_hh
{
    IMapView_HSTRING_HSTRING IMapView_HSTRING_HSTRING_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_context_snapshot snap;
};

static inline struct map_view_hh *impl_from_map_view_hh(IMapView_HSTRING_HSTRING *i)
{
    return CONTAINING_RECORD(i, struct map_view_hh, IMapView_HSTRING_HSTRING_iface);
}

static HRESULT create_hh_iterator(const struct mrm_context_snapshot *snap,
                                  IIterator_IKeyValuePair_HSTRING_HSTRING **out)
{
    IUnknown **items = NULL;
    UINT32 i;
    HRESULT hr;
    void *vec = NULL;

    if (snap->count)
    {
        items = calloc(snap->count, sizeof(*items));
        if (!items) return E_OUTOFMEMORY;
        for (i = 0; i < snap->count; i++)
        {
            IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
            hr = kvp_hh_create(snap->entries[i].key, snap->entries[i].value, &kvp);
            if (FAILED(hr))
            {
                while (i--) IUnknown_Release(items[i]);
                free(items);
                return hr;
            }
            items[i] = (IUnknown *)kvp;
        }
    }
    hr = generic_vec_create(&IID_IUnknown, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING,
                            &IID_IIterator_IKeyValuePair_HSTRING_HSTRING, items, snap->count, &vec);
    if (FAILED(hr) && items)
    {
        for (i = 0; i < snap->count; i++) IUnknown_Release(items[i]);
    }
    free(items);
    if (FAILED(hr)) return hr;
    {
        IIterable_IKeyValuePair_HSTRING_HSTRING *it = NULL;
        hr = gvec_QI(vec, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&it);
        gvec_Release(vec);
        if (FAILED(hr)) return hr;
        hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First(it, out);
        IIterable_IKeyValuePair_HSTRING_HSTRING_Release(it);
        return hr;
    }
}

static HRESULT WINAPI mvhh_QI(IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    struct map_view_hh *impl = impl_from_map_view_hh(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_HSTRING))
    {
        *out = &impl->IMapView_HSTRING_HSTRING_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mvhh_AddRef(IMapView_HSTRING_HSTRING *i) { return InterlockedIncrement(&impl_from_map_view_hh(i)->ref); }
static ULONG WINAPI mvhh_Release(IMapView_HSTRING_HSTRING *i)
{
    struct map_view_hh *impl = impl_from_map_view_hh(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        mrm_context_snapshot_free(&impl->snap);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}
static HRESULT WINAPI mvhh_GetIids(IMapView_HSTRING_HSTRING *i, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IMapView_HSTRING_HSTRING, IID_IIterable_IKeyValuePair_HSTRING_HSTRING };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI mvhh_GetRuntimeClassName(IMapView_HSTRING_HSTRING *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IMapView`2<String, String>", 57, n);
}
static HRESULT WINAPI mvhh_GetTrustLevel(IMapView_HSTRING_HSTRING *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mvhh_Lookup(IMapView_HSTRING_HSTRING *i, HSTRING key, HSTRING *value)
{
    struct map_view_hh *impl = impl_from_map_view_hh(i);
    const WCHAR *k, *v;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    k = WindowsGetStringRawBuffer(key, NULL);
    v = mrm_context_snapshot_get(&impl->snap, k);
    if (!v) return E_BOUNDS;
    return WindowsCreateString(v, (UINT32)wcslen(v), value);
}
static HRESULT WINAPI mvhh_get_Size(IMapView_HSTRING_HSTRING *i, UINT32 *size)
{
    if (!size) return E_INVALIDARG;
    *size = impl_from_map_view_hh(i)->snap.count;
    return S_OK;
}
static HRESULT WINAPI mvhh_HasKey(IMapView_HSTRING_HSTRING *i, HSTRING key, boolean *found)
{
    struct map_view_hh *impl = impl_from_map_view_hh(i);
    if (!found) return E_INVALIDARG;
    *found = mrm_context_snapshot_get(&impl->snap, WindowsGetStringRawBuffer(key, NULL)) != NULL;
    return S_OK;
}
static HRESULT WINAPI mvhh_Split(IMapView_HSTRING_HSTRING *i, IMapView_HSTRING_HSTRING **f,
                                 IMapView_HSTRING_HSTRING **s)
{
    if (!f || !s) return E_INVALIDARG;
    *f = NULL;
    *s = NULL;
    return S_OK;
}

static const IMapView_HSTRING_HSTRINGVtbl mvhh_vtbl =
{
    mvhh_QI, mvhh_AddRef, mvhh_Release,
    mvhh_GetIids, mvhh_GetRuntimeClassName, mvhh_GetTrustLevel,
    mvhh_Lookup, mvhh_get_Size, mvhh_HasKey, mvhh_Split,
};

DEFINE_IINSPECTABLE_(mvhh_iter, IIterable_IKeyValuePair_HSTRING_HSTRING, struct map_view_hh,
                     impl_mvhh_from_iter, IIterable_iface, &impl->IMapView_HSTRING_HSTRING_iface)

static HRESULT WINAPI mvhh_iter_First(IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                      IIterator_IKeyValuePair_HSTRING_HSTRING **out)
{
    struct map_view_hh *impl = impl_mvhh_from_iter(iface);
    if (!out) return E_INVALIDARG;
    return create_hh_iterator(&impl->snap, out);
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl mvhh_iter_vtbl =
{
    mvhh_iter_QueryInterface, mvhh_iter_AddRef, mvhh_iter_Release,
    mvhh_iter_GetIids, mvhh_iter_GetRuntimeClassName, mvhh_iter_GetTrustLevel,
    mvhh_iter_First,
};

struct qual_map_handler_entry
{
    INT64 token;
    IMapChangedEventHandler_HSTRING_HSTRING *handler;
};

struct qual_observable_map
{
    IObservableMap_HSTRING_HSTRING IObservableMap_iface;
    IMap_HSTRING_HSTRING IMap_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    struct mrm_context_snapshot snap;
    struct qual_map_handler_entry *handlers;
    UINT32 num_handlers;
    INT64 next_token;
};

static inline struct qual_observable_map *impl_from_qmap(IObservableMap_HSTRING_HSTRING *i)
{
    return CONTAINING_RECORD(i, struct qual_observable_map, IObservableMap_iface);
}

static void qmap_fire_changed(struct qual_observable_map *impl, CollectionChange change, const WCHAR *key)
{
    IMapChangedEventHandler_HSTRING_HSTRING **list = NULL;
    UINT32 count = 0, i;
    struct map_changed_args_hstr *args;

    AcquireSRWLockShared(&impl->lock);
    if (impl->num_handlers)
    {
        list = malloc(impl->num_handlers * sizeof(*list));
        if (list)
        {
            count = impl->num_handlers;
            for (i = 0; i < count; i++)
            {
                list[i] = impl->handlers[i].handler;
                IMapChangedEventHandler_HSTRING_HSTRING_AddRef(list[i]);
            }
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    if (!count) return;

    args = calloc(1, sizeof(*args));
    if (args)
    {
        args->IMapChangedEventArgs_HSTRING_iface.lpVtbl = &mca_vtbl;
        args->ref = 1;
        args->change = change;
        if (key) WindowsCreateString(key, (UINT32)wcslen(key), &args->key);
        CoCreateFreeThreadedMarshaler((IUnknown *)&args->IMapChangedEventArgs_HSTRING_iface, &args->ftm);
        InterlockedIncrement(&mrm_module_ref);

        for (i = 0; i < count; i++)
        {
            IMapChangedEventHandler_HSTRING_HSTRING_Invoke(list[i], &impl->IObservableMap_iface,
                                                           &args->IMapChangedEventArgs_HSTRING_iface);
        }
        IMapChangedEventArgs_HSTRING_Release(&args->IMapChangedEventArgs_HSTRING_iface);
    }

    for (i = 0; i < count; i++)
        IMapChangedEventHandler_HSTRING_HSTRING_Release(list[i]);
    free(list);
}

static HRESULT WINAPI qmap_QI(IObservableMap_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    struct qual_observable_map *impl = impl_from_qmap(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IObservableMap_HSTRING_HSTRING))
    {
        *out = &impl->IObservableMap_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMap_HSTRING_HSTRING))
    {
        *out = &impl->IMap_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI qmap_AddRef(IObservableMap_HSTRING_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_qmap(iface)->ref);
}

static ULONG WINAPI qmap_Release(IObservableMap_HSTRING_HSTRING *iface)
{
    struct qual_observable_map *impl = impl_from_qmap(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->num_handlers; i++)
            IMapChangedEventHandler_HSTRING_HSTRING_Release(impl->handlers[i].handler);
        free(impl->handlers);
        mrm_context_snapshot_free(&impl->snap);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI qmap_GetIids(IObservableMap_HSTRING_HSTRING *iface, ULONG *c, IID **iids)
{
    const IID list[] =
    {
        IID_IObservableMap_HSTRING_HSTRING,
        IID_IMap_HSTRING_HSTRING,
        IID_IIterable_IKeyValuePair_HSTRING_HSTRING,
    };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI qmap_GetRuntimeClassName(IObservableMap_HSTRING_HSTRING *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.ApplicationModel.Resources.Core.ResourceQualifierObservableMap", 70, name);
}

static HRESULT WINAPI qmap_GetTrustLevel(IObservableMap_HSTRING_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI qmap_add_MapChanged(IObservableMap_HSTRING_HSTRING *iface,
                                          IMapChangedEventHandler_HSTRING_HSTRING *handler,
                                          EventRegistrationToken *token)
{
    struct qual_observable_map *impl = impl_from_qmap(iface);
    struct qual_map_handler_entry *new_arr;
    if (!handler || !token) return E_INVALIDARG;

    AcquireSRWLockExclusive(&impl->lock);
    new_arr = realloc(impl->handlers, (impl->num_handlers + 1) * sizeof(*new_arr));
    if (!new_arr)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_OUTOFMEMORY;
    }
    impl->handlers = new_arr;
    token->value = ++impl->next_token;
    impl->handlers[impl->num_handlers].token = token->value;
    impl->handlers[impl->num_handlers].handler = handler;
    IMapChangedEventHandler_HSTRING_HSTRING_AddRef(handler);
    impl->num_handlers++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI qmap_remove_MapChanged(IObservableMap_HSTRING_HSTRING *iface,
                                             EventRegistrationToken token)
{
    struct qual_observable_map *impl = impl_from_qmap(iface);
    UINT32 i;
    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->num_handlers; i++)
    {
        if (impl->handlers[i].token == token.value)
        {
            IMapChangedEventHandler_HSTRING_HSTRING_Release(impl->handlers[i].handler);
            if (i + 1 < impl->num_handlers)
                memmove(&impl->handlers[i], &impl->handlers[i + 1],
                        (impl->num_handlers - i - 1) * sizeof(*impl->handlers));
            impl->num_handlers--;
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IObservableMap_HSTRING_HSTRINGVtbl qmap_obs_vtbl =
{
    qmap_QI, qmap_AddRef, qmap_Release,
    qmap_GetIids, qmap_GetRuntimeClassName, qmap_GetTrustLevel,
    qmap_add_MapChanged, qmap_remove_MapChanged,
};

DEFINE_IINSPECTABLE_(qmap_map, IMap_HSTRING_HSTRING, struct qual_observable_map,
                     impl_qmap_from_map, IMap_iface, &impl->IObservableMap_iface)

static HRESULT WINAPI qmap_map_Lookup(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    const WCHAR *k, *v;
    HRESULT hr = E_BOUNDS;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    k = WindowsGetStringRawBuffer(key, NULL);
    AcquireSRWLockShared(&impl->lock);
    v = mrm_context_snapshot_get(&impl->snap, k);
    if (v) hr = WindowsCreateString(v, (UINT32)wcslen(v), value);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI qmap_map_get_Size(IMap_HSTRING_HSTRING *iface, UINT32 *size)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->snap.count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI qmap_map_HasKey(IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    if (!found) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *found = mrm_context_snapshot_get(&impl->snap, WindowsGetStringRawBuffer(key, NULL)) != NULL;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI qmap_map_GetView(IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **view)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    struct map_view_hh *mv;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!view) return E_INVALIDARG;
    *view = NULL;
    if (!(mv = calloc(1, sizeof(*mv)))) return E_OUTOFMEMORY;
    mv->IMapView_HSTRING_HSTRING_iface.lpVtbl = &mvhh_vtbl;
    mv->IIterable_iface.lpVtbl = &mvhh_iter_vtbl;
    mv->ref = 1;
    mrm_context_snapshot_init(&mv->snap);

    AcquireSRWLockShared(&impl->lock);
    for (i = 0; i < impl->snap.count; i++)
    {
        hr = mrm_context_snapshot_set(&mv->snap, impl->snap.entries[i].key, impl->snap.entries[i].value);
        if (FAILED(hr)) break;
    }
    ReleaseSRWLockShared(&impl->lock);
    if (FAILED(hr))
    {
        mrm_context_snapshot_free(&mv->snap);
        free(mv);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&mv->IMapView_HSTRING_HSTRING_iface, &mv->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *view = &mv->IMapView_HSTRING_HSTRING_iface;
    return S_OK;
}

static HRESULT WINAPI qmap_map_Insert(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value,
                                      boolean *replaced)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    const WCHAR *k, *v;
    boolean existed;
    HRESULT hr;

    if (!replaced) return E_INVALIDARG;
    k = WindowsGetStringRawBuffer(key, NULL);
    if (!k || !k[0]) return E_INVALIDARG;
    v = value ? WindowsGetStringRawBuffer(value, NULL) : L"";

    AcquireSRWLockExclusive(&impl->lock);
    existed = mrm_context_snapshot_get(&impl->snap, k) != NULL;
    hr = mrm_context_snapshot_set(&impl->snap, k, v);
    ReleaseSRWLockExclusive(&impl->lock);

    if (SUCCEEDED(hr))
    {
        *replaced = existed;
        qmap_fire_changed(impl, existed ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, k);
    }
    return hr;
}

static HRESULT WINAPI qmap_map_Remove(IMap_HSTRING_HSTRING *iface, HSTRING key)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    const WCHAR *k = WindowsGetStringRawBuffer(key, NULL);
    UINT32 i;
    BOOL removed = FALSE;

    AcquireSRWLockExclusive(&impl->lock);
    for (i = 0; i < impl->snap.count; i++)
    {
        if (!_wcsicmp(impl->snap.entries[i].key, k))
        {
            free(impl->snap.entries[i].key);
            free(impl->snap.entries[i].value);
            if (i + 1 < impl->snap.count)
                memmove(&impl->snap.entries[i], &impl->snap.entries[i + 1],
                        (impl->snap.count - i - 1) * sizeof(*impl->snap.entries));
            impl->snap.count--;
            removed = TRUE;
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (!removed) return E_BOUNDS;
    qmap_fire_changed(impl, CollectionChange_ItemRemoved, k);
    return S_OK;
}

static HRESULT WINAPI qmap_map_Clear(IMap_HSTRING_HSTRING *iface)
{
    struct qual_observable_map *impl = impl_qmap_from_map(iface);
    AcquireSRWLockExclusive(&impl->lock);
    mrm_context_snapshot_free(&impl->snap);
    mrm_context_snapshot_init(&impl->snap);
    ReleaseSRWLockExclusive(&impl->lock);
    qmap_fire_changed(impl, CollectionChange_Reset, L"");
    return S_OK;
}

static const IMap_HSTRING_HSTRINGVtbl qmap_map_vtbl =
{
    qmap_map_QueryInterface, qmap_map_AddRef, qmap_map_Release,
    qmap_map_GetIids, qmap_map_GetRuntimeClassName, qmap_map_GetTrustLevel,
    qmap_map_Lookup, qmap_map_get_Size, qmap_map_HasKey, qmap_map_GetView,
    qmap_map_Insert, qmap_map_Remove, qmap_map_Clear,
};

DEFINE_IINSPECTABLE_(qmap_iter, IIterable_IKeyValuePair_HSTRING_HSTRING, struct qual_observable_map,
                     impl_qmap_from_iter, IIterable_iface, &impl->IObservableMap_iface)

static HRESULT WINAPI qmap_iter_First(IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
                                      IIterator_IKeyValuePair_HSTRING_HSTRING **out)
{
    struct qual_observable_map *impl = impl_qmap_from_iter(iface);
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = create_hh_iterator(&impl->snap, out);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl qmap_iter_vtbl =
{
    qmap_iter_QueryInterface, qmap_iter_AddRef, qmap_iter_Release,
    qmap_iter_GetIids, qmap_iter_GetRuntimeClassName, qmap_iter_GetTrustLevel,
    qmap_iter_First,
};

/* =====================================================================
 * ResourceContext
 * ===================================================================== */
struct resource_context
{
    IResourceContext IResourceContext_iface;
    IUnknown *ftm;
    LONG ref;
    struct qual_observable_map *qmap;
};

static inline struct resource_context *impl_from_IResourceContext(IResourceContext *iface)
{
    return CONTAINING_RECORD(iface, struct resource_context, IResourceContext_iface);
}

static HRESULT resource_context_snapshot(IResourceContext *ctx, struct mrm_context_snapshot *out)
{
    IObservableMap_HSTRING_HSTRING *omap = NULL;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iter_able = NULL;
    IIterator_IKeyValuePair_HSTRING_HSTRING *iter = NULL;
    boolean has = FALSE;
    HRESULT hr;

    if (!ctx)
    {
        hr = mrm_context_snapshot_populate_defaults(out);
        if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(out);
        return hr;
    }

    hr = IResourceContext_get_QualifierValues(ctx, &omap);
    if (FAILED(hr)) return hr;
    hr = IObservableMap_HSTRING_HSTRING_QueryInterface(omap, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING,
                                                       (void **)&iter_able);
    IObservableMap_HSTRING_HSTRING_Release(omap);
    if (FAILED(hr)) return hr;

    hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First(iter_able, &iter);
    IIterable_IKeyValuePair_HSTRING_HSTRING_Release(iter_able);
    if (FAILED(hr)) return hr;

    while (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent(iter, &has)) && has)
    {
        IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
        if (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current(iter, &kvp)) && kvp)
        {
            HSTRING hk = NULL, hv = NULL;
            if (SUCCEEDED(IKeyValuePair_HSTRING_HSTRING_get_Key(kvp, &hk)) &&
                SUCCEEDED(IKeyValuePair_HSTRING_HSTRING_get_Value(kvp, &hv)))
            {
                mrm_context_snapshot_set(out, WindowsGetStringRawBuffer(hk, NULL),
                                         WindowsGetStringRawBuffer(hv, NULL));
            }
            WindowsDeleteString(hk);
            WindowsDeleteString(hv);
            IKeyValuePair_HSTRING_HSTRING_Release(kvp);
        }
        if (FAILED(IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext(iter, &has))) break;
    }
    IIterator_IKeyValuePair_HSTRING_HSTRING_Release(iter);
    return S_OK;
}

static HRESULT WINAPI rctx_QI(IResourceContext *iface, REFIID iid, void **out)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceContext))
    {
        *out = &impl->IResourceContext_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rctx_AddRef(IResourceContext *iface)
{
    return InterlockedIncrement(&impl_from_IResourceContext(iface)->ref);
}

static ULONG WINAPI rctx_Release(IResourceContext *iface)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->qmap) IObservableMap_HSTRING_HSTRING_Release(&impl->qmap->IObservableMap_iface);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rctx_GetIids(IResourceContext *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IResourceContext };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rctx_GetRuntimeClassName(IResourceContext *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext),
                               name);
}

static HRESULT WINAPI rctx_GetTrustLevel(IResourceContext *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rctx_get_QualifierValues(IResourceContext *iface,
                                               IObservableMap_HSTRING_HSTRING **value)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    if (!value) return E_INVALIDARG;
    *value = &impl->qmap->IObservableMap_iface;
    IObservableMap_HSTRING_HSTRING_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI rctx_Reset(IResourceContext *iface)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    struct mrm_context_snapshot fresh;
    HRESULT hr;

    mrm_context_snapshot_init(&fresh);
    hr = mrm_context_snapshot_populate_defaults(&fresh);
    if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(&fresh);
    if (FAILED(hr))
    {
        mrm_context_snapshot_free(&fresh);
        return hr;
    }

    AcquireSRWLockExclusive(&impl->qmap->lock);
    mrm_context_snapshot_free(&impl->qmap->snap);
    impl->qmap->snap = fresh;
    ReleaseSRWLockExclusive(&impl->qmap->lock);
    qmap_fire_changed(impl->qmap, CollectionChange_Reset, L"");
    return S_OK;
}

static HRESULT WINAPI rctx_ResetQualifierValues(IResourceContext *iface, IIterable_HSTRING *names)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    struct mrm_context_snapshot defaults;
    IIterator_HSTRING *iter = NULL;
    boolean has = FALSE;
    HRESULT hr;

    if (!names) return E_INVALIDARG;
    mrm_context_snapshot_init(&defaults);
    hr = mrm_context_snapshot_populate_defaults(&defaults);
    if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(&defaults);
    if (FAILED(hr))
    {
        mrm_context_snapshot_free(&defaults);
        return hr;
    }

    hr = IIterable_HSTRING_First(names, &iter);
    if (SUCCEEDED(hr))
    {
        while (SUCCEEDED(IIterator_HSTRING_get_HasCurrent(iter, &has)) && has)
        {
            HSTRING hk = NULL;
            if (SUCCEEDED(IIterator_HSTRING_get_Current(iter, &hk)) && hk)
            {
                const WCHAR *k = WindowsGetStringRawBuffer(hk, NULL);
                const WCHAR *def_v = mrm_context_snapshot_get(&defaults, k);
                AcquireSRWLockExclusive(&impl->qmap->lock);
                mrm_context_snapshot_set(&impl->qmap->snap, k, def_v ? def_v : L"");
                ReleaseSRWLockExclusive(&impl->qmap->lock);
                qmap_fire_changed(impl->qmap, CollectionChange_ItemChanged, k);
                WindowsDeleteString(hk);
            }
            if (FAILED(IIterator_HSTRING_MoveNext(iter, &has))) break;
        }
        IIterator_HSTRING_Release(iter);
    }
    mrm_context_snapshot_free(&defaults);
    return hr;
}

static HRESULT WINAPI rctx_OverrideToMatch(IResourceContext *iface,
                                           IIterable_ResourceQualifier *result)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    IIterator_ResourceQualifier *iter = NULL;
    boolean has = FALSE;
    HRESULT hr;

    if (!result) return E_INVALIDARG;
    hr = IIterable_ResourceQualifier_First(result, &iter);
    if (FAILED(hr)) return hr;

    while (SUCCEEDED(IIterator_ResourceQualifier_get_HasCurrent(iter, &has)) && has)
    {
        IResourceQualifier *q = NULL;
        if (SUCCEEDED(IIterator_ResourceQualifier_get_Current(iter, &q)) && q)
        {
            HSTRING hn = NULL, hv = NULL;
            if (SUCCEEDED(IResourceQualifier_get_QualifierName(q, &hn)) &&
                SUCCEEDED(IResourceQualifier_get_QualifierValue(q, &hv)))
            {
                const WCHAR *k = WindowsGetStringRawBuffer(hn, NULL);
                const WCHAR *v = WindowsGetStringRawBuffer(hv, NULL);
                AcquireSRWLockExclusive(&impl->qmap->lock);
                mrm_context_snapshot_set(&impl->qmap->snap, k, v);
                ReleaseSRWLockExclusive(&impl->qmap->lock);
                qmap_fire_changed(impl->qmap, CollectionChange_ItemChanged, k);
            }
            WindowsDeleteString(hn);
            WindowsDeleteString(hv);
            IResourceQualifier_Release(q);
        }
        if (FAILED(IIterator_ResourceQualifier_MoveNext(iter, &has))) break;
    }
    IIterator_ResourceQualifier_Release(iter);
    return S_OK;
}

static HRESULT WINAPI rctx_Clone(IResourceContext *iface, IResourceContext **clone)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    HRESULT hr;
    if (!clone) return E_INVALIDARG;
    *clone = NULL;
    AcquireSRWLockShared(&impl->qmap->lock);
    hr = resource_context_create_copy(&impl->qmap->snap, clone);
    ReleaseSRWLockShared(&impl->qmap->lock);
    return hr;
}

static HRESULT WINAPI rctx_get_Languages(IResourceContext *iface, IVectorView_HSTRING **value)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    WCHAR *langs_copy = NULL;
    HSTRING *arr = NULL;
    UINT32 count = 0, cap = 0, i;
    const WCHAR *p;
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    AcquireSRWLockShared(&impl->qmap->lock);
    {
        const WCHAR *v = mrm_context_snapshot_get(&impl->qmap->snap, L"Language");
        if (v && v[0]) langs_copy = wcsdup(v);
    }
    ReleaseSRWLockShared(&impl->qmap->lock);

    if (langs_copy)
    {
        p = langs_copy;
        while (*p)
        {
            const WCHAR *semi = wcschr(p, L';');
            size_t len = semi ? (size_t)(semi - p) : wcslen(p);
            if (len > 0)
            {
                if (count == cap)
                {
                    UINT32 ncap = cap ? cap * 2 : 4;
                    HSTRING *narr = realloc(arr, ncap * sizeof(*narr));
                    if (!narr) { hr = E_OUTOFMEMORY; break; }
                    arr = narr;
                    cap = ncap;
                }
                hr = WindowsCreateString(p, (UINT32)len, &arr[count]);
                if (FAILED(hr)) break;
                count++;
            }
            p = semi ? semi + 1 : p + len;
        }
        free(langs_copy);
    }

    if (SUCCEEDED(hr))
        hr = hstr_vector_view_create(arr, count, value);
    if (FAILED(hr))
    {
        for (i = 0; i < count; i++) WindowsDeleteString(arr[i]);
    }
    free(arr);
    return hr;
}

static HRESULT WINAPI rctx_put_Languages(IResourceContext *iface, IVectorView_HSTRING *languages)
{
    struct resource_context *impl = impl_from_IResourceContext(iface);
    UINT32 size = 0, i;
    size_t cap = 64, used = 0;
    WCHAR *joined = NULL;
    HRESULT hr;

    if (!languages) return E_INVALIDARG;
    hr = IVectorView_HSTRING_get_Size(languages, &size);
    if (FAILED(hr)) return hr;

    if (!(joined = calloc(cap, sizeof(WCHAR)))) return E_OUTOFMEMORY;
    for (i = 0; i < size; i++)
    {
        HSTRING h = NULL;
        UINT32 slen = 0;
        if (SUCCEEDED(IVectorView_HSTRING_GetAt(languages, i, &h)) && h)
        {
            const WCHAR *s = WindowsGetStringRawBuffer(h, &slen);
            if (s && slen > 0)
            {
                size_t need = used + (used ? 1 : 0) + slen + 1;
                if (need > cap)
                {
                    size_t ncap = cap;
                    WCHAR *grown;
                    while (ncap < need)
                    {
                        if (ncap > SIZE_MAX / 2 / sizeof(WCHAR)) { WindowsDeleteString(h); free(joined); return E_OUTOFMEMORY; }
                        ncap *= 2;
                    }
                    grown = realloc(joined, ncap * sizeof(WCHAR));
                    if (!grown) { WindowsDeleteString(h); free(joined); return E_OUTOFMEMORY; }
                    joined = grown;
                    cap = ncap;
                }
                if (used) joined[used++] = L';';
                memcpy(joined + used, s, slen * sizeof(WCHAR));
                used += slen;
                joined[used] = 0;
            }
            WindowsDeleteString(h);
        }
    }

    AcquireSRWLockExclusive(&impl->qmap->lock);
    hr = mrm_context_snapshot_set(&impl->qmap->snap, L"Language", joined);
    ReleaseSRWLockExclusive(&impl->qmap->lock);
    free(joined);
    if (SUCCEEDED(hr))
        qmap_fire_changed(impl->qmap, CollectionChange_ItemChanged, L"Language");
    return hr;
}

static const IResourceContextVtbl rctx_vtbl =
{
    rctx_QI, rctx_AddRef, rctx_Release,
    rctx_GetIids, rctx_GetRuntimeClassName, rctx_GetTrustLevel,
    rctx_get_QualifierValues, rctx_Reset, rctx_ResetQualifierValues,
    rctx_OverrideToMatch, rctx_Clone, rctx_get_Languages, rctx_put_Languages,
};

static HRESULT resource_context_create_copy(const struct mrm_context_snapshot *src, IResourceContext **out)
{
    struct resource_context *ctx;
    struct qual_observable_map *qmap;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(qmap = calloc(1, sizeof(*qmap)))) return E_OUTOFMEMORY;
    qmap->IObservableMap_iface.lpVtbl = &qmap_obs_vtbl;
    qmap->IMap_iface.lpVtbl = &qmap_map_vtbl;
    qmap->IIterable_iface.lpVtbl = &qmap_iter_vtbl;
    qmap->ref = 1;
    InitializeSRWLock(&qmap->lock);
    mrm_context_snapshot_init(&qmap->snap);

    if (src)
    {
        for (i = 0; i < src->count; i++)
        {
            hr = mrm_context_snapshot_set(&qmap->snap, src->entries[i].key, src->entries[i].value);
            if (FAILED(hr)) break;
        }
    }
    else
    {
        hr = mrm_context_snapshot_populate_defaults(&qmap->snap);
        if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(&qmap->snap);
    }
    if (FAILED(hr))
    {
        mrm_context_snapshot_free(&qmap->snap);
        free(qmap);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&qmap->IObservableMap_iface, &qmap->ftm);
    InterlockedIncrement(&mrm_module_ref);

    if (!(ctx = calloc(1, sizeof(*ctx))))
    {
        IObservableMap_HSTRING_HSTRING_Release(&qmap->IObservableMap_iface);
        return E_OUTOFMEMORY;
    }
    ctx->IResourceContext_iface.lpVtbl = &rctx_vtbl;
    ctx->ref = 1;
    ctx->qmap = qmap;
    CoCreateFreeThreadedMarshaler((IUnknown *)&ctx->IResourceContext_iface, &ctx->ftm);
    InterlockedIncrement(&mrm_module_ref);

    *out = &ctx->IResourceContext_iface;
    return S_OK;
}

/* ResourceContext ActivationFactory & Statics */
struct resource_context_factory
{
    IActivationFactory IActivationFactory_iface;
    IResourceContextStatics IResourceContextStatics_iface;
    IResourceContextStatics2 IResourceContextStatics2_iface;
    IResourceContextStatics3 IResourceContextStatics3_iface;
    IResourceContextStatics4 IResourceContextStatics4_iface;
    LONG ref;
};

static inline struct resource_context_factory *impl_from_rctx_af(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct resource_context_factory, IActivationFactory_iface);
}

static HRESULT WINAPI rctx_af_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct resource_context_factory *impl = impl_from_rctx_af(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceContextStatics))
    {
        *out = &impl->IResourceContextStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceContextStatics2))
    {
        *out = &impl->IResourceContextStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceContextStatics3))
    {
        *out = &impl->IResourceContextStatics3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceContextStatics4))
    {
        *out = &impl->IResourceContextStatics4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI rctx_af_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_rctx_af(i)->ref); }
static ULONG WINAPI rctx_af_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_rctx_af(i)->ref); }
static HRESULT WINAPI rctx_af_GetIids(IActivationFactory *i, ULONG *c, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory, IID_IResourceContextStatics,
        IID_IResourceContextStatics2, IID_IResourceContextStatics3,
        IID_IResourceContextStatics4,
    };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI rctx_af_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI rctx_af_GetTrustLevel(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI rctx_af_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    IResourceContext *ctx = NULL;
    HRESULT hr;
    if (!inst) return E_INVALIDARG;
    *inst = NULL;
    hr = resource_context_create_copy(NULL, &ctx);
    if (SUCCEEDED(hr)) *inst = (IInspectable *)ctx;
    return hr;
}

static const IActivationFactoryVtbl rctx_af_vtbl =
{
    rctx_af_QI, rctx_af_AddRef, rctx_af_Release,
    rctx_af_GetIids, rctx_af_GetRuntimeClassName, rctx_af_GetTrustLevel,
    rctx_af_ActivateInstance,
};

DEFINE_IINSPECTABLE(rctx_s1, IResourceContextStatics, struct resource_context_factory, IActivationFactory_iface)
static HRESULT WINAPI rctx_s1_CreateMatchingContext(IResourceContextStatics *iface,
                                                    IIterable_ResourceQualifier *quals,
                                                    IResourceContext **value)
{
    IResourceContext *ctx = NULL;
    HRESULT hr;
    if (!quals || !value) return E_INVALIDARG;
    *value = NULL;
    hr = resource_context_create_copy(NULL, &ctx);
    if (FAILED(hr)) return hr;
    hr = IResourceContext_OverrideToMatch(ctx, quals);
    if (FAILED(hr)) { IResourceContext_Release(ctx); return hr; }
    *value = ctx;
    return S_OK;
}
static const IResourceContextStaticsVtbl rctx_s1_vtbl =
{
    rctx_s1_QueryInterface, rctx_s1_AddRef, rctx_s1_Release,
    rctx_s1_GetIids, rctx_s1_GetRuntimeClassName, rctx_s1_GetTrustLevel,
    rctx_s1_CreateMatchingContext,
};

DEFINE_IINSPECTABLE(rctx_s2, IResourceContextStatics2, struct resource_context_factory, IActivationFactory_iface)
static HRESULT WINAPI rctx_s2_GetForCurrentView(IResourceContextStatics2 *iface, IResourceContext **value)
{
    return resource_context_create_copy(NULL, value);
}
static HRESULT WINAPI rctx_s2_SetGlobalQualifierValue(IResourceContextStatics2 *iface, HSTRING key, HSTRING value)
{
    const WCHAR *k = key ? WindowsGetStringRawBuffer(key, NULL) : NULL;
    const WCHAR *v = value ? WindowsGetStringRawBuffer(value, NULL) : L"";
    return global_qualifiers_set(k, v);
}
static HRESULT WINAPI rctx_s2_ResetGlobalQualifierValues(IResourceContextStatics2 *iface)
{
    global_qualifiers_reset_all();
    return S_OK;
}
static HRESULT WINAPI rctx_s2_ResetGlobalQualifierValuesForSpecified(IResourceContextStatics2 *iface,
                                                                     IIterable_HSTRING *names)
{
    IIterator_HSTRING *iter = NULL;
    boolean has = FALSE;
    HRESULT hr;
    if (!names) return E_INVALIDARG;
    hr = IIterable_HSTRING_First(names, &iter);
    if (FAILED(hr)) return hr;
    while (SUCCEEDED(IIterator_HSTRING_get_HasCurrent(iter, &has)) && has)
    {
        HSTRING hk = NULL;
        if (SUCCEEDED(IIterator_HSTRING_get_Current(iter, &hk)) && hk)
        {
            global_qualifiers_reset_key(WindowsGetStringRawBuffer(hk, NULL));
            WindowsDeleteString(hk);
        }
        if (FAILED(IIterator_HSTRING_MoveNext(iter, &has))) break;
    }
    IIterator_HSTRING_Release(iter);
    return S_OK;
}
static HRESULT WINAPI rctx_s2_GetForViewIndependentUse(IResourceContextStatics2 *iface, IResourceContext **value)
{
    return resource_context_create_copy(NULL, value);
}
static const IResourceContextStatics2Vtbl rctx_s2_vtbl =
{
    rctx_s2_QueryInterface, rctx_s2_AddRef, rctx_s2_Release,
    rctx_s2_GetIids, rctx_s2_GetRuntimeClassName, rctx_s2_GetTrustLevel,
    rctx_s2_GetForCurrentView, rctx_s2_SetGlobalQualifierValue,
    rctx_s2_ResetGlobalQualifierValues, rctx_s2_ResetGlobalQualifierValuesForSpecified,
    rctx_s2_GetForViewIndependentUse,
};

DEFINE_IINSPECTABLE(rctx_s3, IResourceContextStatics3, struct resource_context_factory, IActivationFactory_iface)
static HRESULT WINAPI rctx_s3_SetGlobalQualifierValueWithPersistence(IResourceContextStatics3 *iface,
                                                                     HSTRING key, HSTRING value,
                                                                     ResourceQualifierPersistence p)
{
    const WCHAR *k = key ? WindowsGetStringRawBuffer(key, NULL) : NULL;
    const WCHAR *v = value ? WindowsGetStringRawBuffer(value, NULL) : L"";
    return global_qualifiers_set(k, v);
}
static const IResourceContextStatics3Vtbl rctx_s3_vtbl =
{
    rctx_s3_QueryInterface, rctx_s3_AddRef, rctx_s3_Release,
    rctx_s3_GetIids, rctx_s3_GetRuntimeClassName, rctx_s3_GetTrustLevel,
    rctx_s3_SetGlobalQualifierValueWithPersistence,
};

DEFINE_IINSPECTABLE(rctx_s4, IResourceContextStatics4, struct resource_context_factory, IActivationFactory_iface)
static HRESULT WINAPI rctx_s4_GetForUIContext(IResourceContextStatics4 *iface, IUIContext *ctx,
                                              IResourceContext **result)
{
    if (!ctx || !result) return E_INVALIDARG;
    return resource_context_create_copy(NULL, result);
}
static const IResourceContextStatics4Vtbl rctx_s4_vtbl =
{
    rctx_s4_QueryInterface, rctx_s4_AddRef, rctx_s4_Release,
    rctx_s4_GetIids, rctx_s4_GetRuntimeClassName, rctx_s4_GetTrustLevel,
    rctx_s4_GetForUIContext,
};

static struct resource_context_factory resource_context_factory_obj =
{
    { &rctx_af_vtbl },
    { &rctx_s1_vtbl },
    { &rctx_s2_vtbl },
    { &rctx_s3_vtbl },
    { &rctx_s4_vtbl },
    1,
};

IActivationFactory *resource_context_factory = &resource_context_factory_obj.IActivationFactory_iface;

/* =====================================================================
 * Generic KeyValuePair<HSTRING, IUnknown*> helper for ResourceMap & AllResourceMaps
 * ===================================================================== */
struct kvp_obj_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Key)(void *, HSTRING *);
    HRESULT (WINAPI *get_Value)(void *, IUnknown **);
};

struct kvp_hstr_obj
{
    const struct kvp_obj_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_kvp;
    HSTRING key;
    IUnknown *value;
};

static HRESULT WINAPI kvp_ho_QI(void *iface, REFIID iid, void **out)
{
    struct kvp_hstr_obj *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_kvp))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI kvp_ho_AddRef(void *iface) { return InterlockedIncrement(&((struct kvp_hstr_obj *)iface)->ref); }
static ULONG WINAPI kvp_ho_Release(void *iface)
{
    struct kvp_hstr_obj *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        WindowsDeleteString(impl->key);
        if (impl->value) IUnknown_Release(impl->value);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}
static HRESULT WINAPI kvp_ho_GetIids(void *iface, ULONG *c, IID **iids)
{
    return alloc_iids(&((struct kvp_hstr_obj *)iface)->iid_kvp, 1, c, iids);
}
static HRESULT WINAPI kvp_ho_GetRuntimeClassName(void *iface, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IKeyValuePair`2", 46, n);
}
static HRESULT WINAPI kvp_ho_GetTrustLevel(void *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI kvp_ho_get_Key(void *iface, HSTRING *k)
{
    if (!k) return E_INVALIDARG;
    return WindowsDuplicateString(((struct kvp_hstr_obj *)iface)->key, k);
}
static HRESULT WINAPI kvp_ho_get_Value(void *iface, IUnknown **v)
{
    struct kvp_hstr_obj *impl = iface;
    if (!v) return E_INVALIDARG;
    *v = impl->value;
    if (*v) IUnknown_AddRef(*v);
    return S_OK;
}

static const struct kvp_obj_vtbl kvp_ho_vtbl =
{
    kvp_ho_QI, kvp_ho_AddRef, kvp_ho_Release,
    kvp_ho_GetIids, kvp_ho_GetRuntimeClassName, kvp_ho_GetTrustLevel,
    kvp_ho_get_Key, kvp_ho_get_Value,
};

static HRESULT kvp_hstr_obj_create(REFIID iid_kvp, const WCHAR *key, IUnknown *val, IUnknown **out)
{
    struct kvp_hstr_obj *impl = calloc(1, sizeof(*impl));
    HRESULT hr;
    if (!impl) { if (val) IUnknown_Release(val); return E_OUTOFMEMORY; }
    impl->vtbl = &kvp_ho_vtbl;
    impl->ref = 1;
    impl->iid_kvp = *iid_kvp;
    hr = WindowsCreateString(key, (UINT32)wcslen(key), &impl->key);
    if (FAILED(hr))
    {
        if (val) IUnknown_Release(val);
        free(impl);
        return hr;
    }
    impl->value = val; /* takes ownership */
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = (IUnknown *)impl;
    return S_OK;
}

/* =====================================================================
 * ResourceMap
 * ===================================================================== */
struct resource_map
{
    IResourceMap IResourceMap_iface;
    IMapView_HSTRING_NamedResource IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_NamedResource IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_store *store;
    WCHAR *map_name;
    WCHAR *prefix;
};

static inline struct resource_map *impl_from_IResourceMap(IResourceMap *iface)
{
    return CONTAINING_RECORD(iface, struct resource_map, IResourceMap_iface);
}

static WCHAR *join_resource_path(const WCHAR *prefix, const WCHAR *rel)
{
    size_t plen, rlen, total;
    WCHAR *res, *p;

    while (*rel == L'/' || *rel == L'\\') rel++;
    plen = prefix ? wcslen(prefix) : 0;
    while (plen > 0 && (prefix[plen - 1] == L'/' || prefix[plen - 1] == L'\\')) plen--;
    rlen = wcslen(rel);

    total = plen + (plen && rlen ? 1 : 0) + rlen + 1;
    if (!(res = malloc(total * sizeof(WCHAR)))) return NULL;
    p = res;
    if (plen)
    {
        memcpy(p, prefix, plen * sizeof(WCHAR));
        p += plen;
        if (rlen) *p++ = L'/';
    }
    if (rlen)
    {
        memcpy(p, rel, rlen * sizeof(WCHAR));
        p += rlen;
    }
    *p = 0;

    for (p = res; *p; p++)
        if (*p == L'\\') *p = L'/';
    while (p > res && *(p - 1) == L'/') *--p = 0;
    return res;
}

static HRESULT WINAPI rmap_QI(IResourceMap *iface, REFIID iid, void **out)
{
    struct resource_map *impl = impl_from_IResourceMap(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceMap))
    {
        *out = &impl->IResourceMap_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMapView_HSTRING_NamedResource))
    {
        *out = &impl->IMapView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_NamedResource))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rmap_AddRef(IResourceMap *iface)
{
    return InterlockedIncrement(&impl_from_IResourceMap(iface)->ref);
}

static ULONG WINAPI rmap_Release(IResourceMap *iface)
{
    struct resource_map *impl = impl_from_IResourceMap(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->map_name);
        free(impl->prefix);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rmap_GetIids(IResourceMap *iface, ULONG *c, IID **iids)
{
    const IID list[] =
    {
        IID_IResourceMap,
        IID_IMapView_HSTRING_NamedResource,
        IID_IIterable_IKeyValuePair_HSTRING_NamedResource,
    };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rmap_GetRuntimeClassName(IResourceMap *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceMap,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceMap),
                               name);
}

static HRESULT WINAPI rmap_GetTrustLevel(IResourceMap *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rmap_get_Uri(IResourceMap *iface, IUriRuntimeClass **uri)
{
    struct resource_map *impl = impl_from_IResourceMap(iface);
    WCHAR *m_copy = NULL;
    const WCHAR *m;
    size_t len;
    WCHAR *buf;
    HRESULT hr;

    if (!uri) return E_INVALIDARG;

    if (impl->map_name && impl->map_name[0])
        m = impl->map_name;
    else
    {
        AcquireSRWLockShared(&impl->store->lock);
        if (impl->store->primary_map_name && impl->store->primary_map_name[0])
            m_copy = wcsdup(impl->store->primary_map_name);
        ReleaseSRWLockShared(&impl->store->lock);
        m = m_copy ? m_copy : L"";
    }

    len = 18 + wcslen(m) + (impl->prefix ? wcslen(impl->prefix) : 0);
    if (!(buf = malloc(len * sizeof(WCHAR)))) { free(m_copy); return E_OUTOFMEMORY; }
    if (impl->prefix && impl->prefix[0])
        swprintf(buf, len, L"ms-resource://%s/%s", m, impl->prefix);
    else
        swprintf(buf, len, L"ms-resource://%s/", m);
    hr = mrm_create_uri(buf, uri);
    free(buf);
    free(m_copy);
    return hr;
}

static BOOL is_ms_appx_uri(const WCHAR *s)
{
    return s && (!_wcsnicmp(s, L"ms-appx://", 10) || !_wcsnicmp(s, L"ms-appx-web://", 14));
}

static HRESULT try_ms_appx_disk_fallback(struct mrm_store *store, const WCHAR *target_map,
                                         const WCHAR *target_path, IResourceCandidate **value)
{
    WCHAR pkg_root[MAX_PATH] = {0};
    WCHAR rel[MAX_PATH];
    WCHAR full[MAX_PATH];
    const WCHAR *sub = target_path;
    size_t rlen, i;
    DWORD attr;
    struct pri_candidate cand;
    struct mrm_eval_candidate eval;
    HRESULT hr;

    if (!sub || !sub[0]) return S_FALSE;
    if (!_wcsnicmp(sub, L"Files/", 6)) sub += 6;
    if (!sub[0]) return S_FALSE;

    if (!mrm_store_find_package_root(store, target_map, pkg_root, ARRAY_SIZE(pkg_root)))
    {
        if (target_map && target_map[0]) return S_FALSE;
        if (!mrm_get_current_package_info_helper(pkg_root, ARRAY_SIZE(pkg_root), NULL, 0, NULL, 0))
            return S_FALSE;
    }

    rlen = wcslen(sub);
    if (rlen >= ARRAY_SIZE(rel)) return S_FALSE;
    memcpy(rel, sub, (rlen + 1) * sizeof(WCHAR));
    for (i = 0; i < rlen; i++)
        if (rel[i] == L'/') rel[i] = L'\\';

    if (wcslen(pkg_root) + 1 + rlen >= ARRAY_SIZE(full)) return S_FALSE;
    swprintf(full, ARRAY_SIZE(full), L"%s\\%s", pkg_root, rel);
    attr = GetFileAttributesW(full);
    if ((attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) &&
        rlen > 5 && !_wcsicmp(rel + rlen - 5, L".xaml"))
    {
        wcscpy(rel + rlen - 5, L".xbf");
        swprintf(full, ARRAY_SIZE(full), L"%s\\%s", pkg_root, rel);
        attr = GetFileAttributesW(full);
    }
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
        return S_FALSE;

    memset(&cand, 0, sizeof(cand));
    cand.kind = ResourceCandidateKind_File;
    cand.value_str = rel;
    cand.pri_dir = pkg_root;

    memset(&eval, 0, sizeof(eval));
    eval.cand = &cand;
    eval.is_match = TRUE;
    eval.is_default = TRUE;
    eval.is_match_as_default = TRUE;

    hr = resource_candidate_create_from_eval(&eval, value);
    return SUCCEEDED(hr) ? S_OK : hr;
}

static HRESULT rmap_resolve_path(struct resource_map *impl, const WCHAR *resource,
                                 WCHAR **out_map, WCHAR **out_path)
{
    *out_map = NULL;
    *out_path = NULL;

    if (!_wcsnicmp(resource, L"ms-resource:", 12) || is_ms_appx_uri(resource) ||
        (resource[0] == L'@' && resource[1] == L'{'))
    {
        WCHAR *pkg = NULL;
        if (!mrm_parse_resource_uri(resource, &pkg, out_map, out_path))
            return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_RESOURCE_IDENTIFIER);
        free(pkg);
        if (!*out_map && impl->map_name && impl->map_name[0])
            *out_map = wcsdup(impl->map_name);
        return S_OK;
    }

    if (impl->map_name && impl->map_name[0])
        *out_map = wcsdup(impl->map_name);

    if (resource[0] == L'/')
        *out_path = join_resource_path(L"", resource + 1);
    else
        *out_path = join_resource_path(impl->prefix, resource);

    return *out_path ? S_OK : E_OUTOFMEMORY;
}

static HRESULT rmap_get_value_common(struct resource_map *impl, HSTRING resource,
                                     IResourceContext *context, IResourceCandidate **value)
{
    const WCHAR *res_str;
    WCHAR *target_map = NULL, *target_path = NULL;
    struct pri_candidate *cands = NULL;
    UINT32 num_cands = 0, eval_count = 0, i;
    struct mrm_context_snapshot snap;
    struct mrm_eval_candidate *evals = NULL;
    BOOL is_appx;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!resource || WindowsIsStringEmpty(resource)) return S_OK;
    res_str = WindowsGetStringRawBuffer(resource, NULL);
    is_appx = is_ms_appx_uri(res_str);

    hr = rmap_resolve_path(impl, res_str, &target_map, &target_path);
    if (FAILED(hr)) return hr;

    hr = mrm_store_collect_candidates(impl->store, target_map, target_path, &cands, &num_cands, NULL);
    /* .xaml -> .xbf fallback in PRI for compiled XAML files */
    if (mrm_is_not_found_hr(hr))
    {
        size_t tlen = wcslen(target_path);
        if (tlen > 5 && !_wcsicmp(target_path + tlen - 5, L".xaml"))
        {
            WCHAR *xbf_path = malloc((tlen + 1) * sizeof(WCHAR));
            if (xbf_path)
            {
                memcpy(xbf_path, target_path, (tlen - 5) * sizeof(WCHAR));
                wcscpy(xbf_path + tlen - 5, L".xbf");
                hr = mrm_store_collect_candidates(impl->store, target_map, xbf_path, &cands, &num_cands, NULL);
                free(xbf_path);
            }
        }
    }
    /* Dot-to-slash fallback if literal key not found (skip for Files/ paths) */
    if (mrm_is_not_found_hr(hr) && !is_appx && wcschr(target_path, L'.'))
    {
        WCHAR *alt = wcsdup(target_path);
        if (alt)
        {
            WCHAR *p;
            for (p = alt; *p; p++)
                if (*p == L'.') *p = L'/';
            hr = mrm_store_collect_candidates(impl->store, target_map, alt, &cands, &num_cands, NULL);
            free(alt);
        }
    }
    /* Disk fallback inside the package root for ms-appx:// URIs */
    if (mrm_is_not_found_hr(hr) && is_appx)
    {
        HRESULT dhr = try_ms_appx_disk_fallback(impl->store, target_map, target_path, value);
        free(target_map);
        free(target_path);
        return (dhr == S_FALSE) ? S_OK : dhr;
    }
    free(target_map);
    free(target_path);

    if (mrm_is_not_found_hr(hr)) return S_OK;
    if (FAILED(hr)) return hr;
    if (!num_cands) return S_OK;

    mrm_context_snapshot_init(&snap);
    if (context)
        hr = resource_context_snapshot(context, &snap);
    else
    {
        hr = mrm_context_snapshot_populate_defaults(&snap);
        if (SUCCEEDED(hr)) hr = mrm_global_qualifiers_apply(&snap);
    }

    if (SUCCEEDED(hr))
        hr = mrm_evaluate_candidates(cands, num_cands, &snap, &evals, &eval_count);
    mrm_context_snapshot_free(&snap);

    if (SUCCEEDED(hr))
    {
        if (!eval_count || (!evals[0].is_match && !evals[0].is_match_as_default && !evals[0].is_default))
            hr = S_OK; /* Not found -> S_OK + NULL */
        else
            hr = resource_candidate_create_from_eval(&evals[0], value);
    }

    mrm_eval_candidates_free(evals, eval_count);
    for (i = 0; i < num_cands; i++) pri_candidate_free_fields(&cands[i]);
    free(cands);
    return hr;
}

static HRESULT WINAPI rmap_GetValue(IResourceMap *iface, HSTRING resource, IResourceCandidate **value)
{
    return rmap_get_value_common(impl_from_IResourceMap(iface), resource, NULL, value);
}

static HRESULT WINAPI rmap_GetValueForContext(IResourceMap *iface, HSTRING resource,
                                              IResourceContext *ctx, IResourceCandidate **value)
{
    return rmap_get_value_common(impl_from_IResourceMap(iface), resource, ctx, value);
}

static HRESULT WINAPI rmap_GetSubtree(IResourceMap *iface, HSTRING reference, IResourceMap **map)
{
    struct resource_map *impl = impl_from_IResourceMap(iface);
    const WCHAR *ref_str;
    WCHAR *target_map = NULL, *new_prefix = NULL;
    HRESULT hr;

    if (!map) return E_INVALIDARG;
    *map = NULL;
    if (!reference || WindowsIsStringEmpty(reference))
        return resource_map_create(impl->store, impl->map_name, impl->prefix, map);

    ref_str = WindowsGetStringRawBuffer(reference, NULL);
    if (!_wcsnicmp(ref_str, L"ms-resource:", 12) || is_ms_appx_uri(ref_str) ||
        (ref_str[0] == L'@' && ref_str[1] == L'{'))
    {
        hr = rmap_resolve_path(impl, ref_str, &target_map, &new_prefix);
        if (FAILED(hr)) return hr;
    }
    else
    {
        if (impl->map_name && impl->map_name[0])
            target_map = wcsdup(impl->map_name);
        if (ref_str[0] == L'/')
            new_prefix = join_resource_path(L"", ref_str + 1);
        else
            new_prefix = join_resource_path(impl->prefix, ref_str);
        if (!new_prefix)
        {
            free(target_map);
            return E_OUTOFMEMORY;
        }
    }

    if (!mrm_store_has_subtree(impl->store, target_map, new_prefix))
    {
        free(target_map);
        free(new_prefix);
        return S_OK; /* *map == NULL */
    }
    hr = resource_map_create(impl->store, target_map, new_prefix, map);
    free(target_map);
    free(new_prefix);
    return hr;
}

static const IResourceMapVtbl rmap_vtbl =
{
    rmap_QI, rmap_AddRef, rmap_Release,
    rmap_GetIids, rmap_GetRuntimeClassName, rmap_GetTrustLevel,
    rmap_get_Uri, rmap_GetValue, rmap_GetValueForContext, rmap_GetSubtree,
};

DEFINE_IINSPECTABLE_(rmap_mv, IMapView_HSTRING_NamedResource, struct resource_map,
                     impl_rmap_from_mv, IMapView_iface, &impl->IResourceMap_iface)

static HRESULT WINAPI rmap_mv_Lookup(IMapView_HSTRING_NamedResource *iface, HSTRING key,
                                     INamedResource **value)
{
    struct resource_map *impl = impl_rmap_from_mv(iface);
    const WCHAR *k;
    WCHAR *full_path, *resolved_map = NULL;
    struct pri_candidate *cands = NULL;
    UINT32 n = 0, i;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!key || WindowsIsStringEmpty(key)) return E_BOUNDS;
    k = WindowsGetStringRawBuffer(key, NULL);
    full_path = join_resource_path(impl->prefix, k);
    if (!full_path) return E_OUTOFMEMORY;

    hr = mrm_store_collect_candidates(impl->store, impl->map_name, full_path, &cands, &n, &resolved_map);
    for (i = 0; i < n; i++) pri_candidate_free_fields(&cands[i]);
    free(cands);
    if (FAILED(hr) || !n)
    {
        free(resolved_map);
        free(full_path);
        return E_BOUNDS;
    }
    hr = named_resource_create(impl->store, resolved_map ? resolved_map : impl->map_name, full_path, value);
    free(resolved_map);
    free(full_path);
    return hr;
}

static HRESULT WINAPI rmap_mv_get_Size(IMapView_HSTRING_NamedResource *iface, UINT32 *size)
{
    struct resource_map *impl = impl_rmap_from_mv(iface);

    if (!size) return E_INVALIDARG;
    return mrm_store_count_items(impl->store, impl->map_name, impl->prefix, size);
}

static HRESULT WINAPI rmap_mv_HasKey(IMapView_HSTRING_NamedResource *iface, HSTRING key, boolean *found)
{
    struct resource_map *impl = impl_rmap_from_mv(iface);
    const WCHAR *k;
    WCHAR *full_path;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    if (!key || WindowsIsStringEmpty(key)) return S_OK;
    k = WindowsGetStringRawBuffer(key, NULL);
    full_path = join_resource_path(impl->prefix, k);
    if (!full_path) return S_OK;

    *found = mrm_store_has_item(impl->store, impl->map_name, full_path) ? TRUE : FALSE;
    free(full_path);
    return S_OK;
}

static HRESULT WINAPI rmap_mv_Split(IMapView_HSTRING_NamedResource *iface,
                                    IMapView_HSTRING_NamedResource **first,
                                    IMapView_HSTRING_NamedResource **second)
{
    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    return S_OK;
}

static const IMapView_HSTRING_NamedResourceVtbl rmap_mv_vtbl =
{
    rmap_mv_QueryInterface, rmap_mv_AddRef, rmap_mv_Release,
    rmap_mv_GetIids, rmap_mv_GetRuntimeClassName, rmap_mv_GetTrustLevel,
    rmap_mv_Lookup, rmap_mv_get_Size, rmap_mv_HasKey, rmap_mv_Split,
};

DEFINE_IINSPECTABLE_(rmap_iter, IIterable_IKeyValuePair_HSTRING_NamedResource, struct resource_map,
                     impl_rmap_from_iter, IIterable_iface, &impl->IResourceMap_iface)

static HRESULT WINAPI rmap_iter_First(IIterable_IKeyValuePair_HSTRING_NamedResource *iface,
                                      IIterator_IKeyValuePair_HSTRING_NamedResource **out)
{
    struct resource_map *impl = impl_rmap_from_iter(iface);
    WCHAR **keys = NULL, **paths = NULL;
    IUnknown **kvps = NULL;
    UINT32 count = 0, i;
    void *vec = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    hr = mrm_store_list_items(impl->store, impl->map_name, impl->prefix, &keys, &paths, &count);
    if (FAILED(hr)) return hr;

    if (count)
    {
        kvps = calloc(count, sizeof(*kvps));
        if (!kvps) hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < count; i++)
            {
                INamedResource *nr = NULL;
                hr = named_resource_create(impl->store, impl->map_name, paths[i], &nr);
                if (SUCCEEDED(hr))
                    hr = kvp_hstr_obj_create(&IID_IKeyValuePair_HSTRING_NamedResource,
                                             keys[i], (IUnknown *)nr, &kvps[i]);
                if (FAILED(hr))
                {
                    while (i--) IUnknown_Release(kvps[i]);
                    break;
                }
            }
        }
    }
    for (i = 0; i < count; i++) { free(keys[i]); free(paths[i]); }
    free(keys);
    free(paths);

    if (FAILED(hr)) { free(kvps); return hr; }

    hr = generic_vec_create(&IID_IUnknown, &IID_IIterable_IKeyValuePair_HSTRING_NamedResource,
                            &IID_IIterator_IKeyValuePair_HSTRING_NamedResource, kvps, count, &vec);
    if (FAILED(hr) && kvps)
        for (i = 0; i < count; i++) IUnknown_Release(kvps[i]);
    free(kvps);
    if (FAILED(hr)) return hr;

    {
        IIterable_IKeyValuePair_HSTRING_NamedResource *it = NULL;
        hr = gvec_QI(vec, &IID_IIterable_IKeyValuePair_HSTRING_NamedResource, (void **)&it);
        gvec_Release(vec);
        if (FAILED(hr)) return hr;
        hr = IIterable_IKeyValuePair_HSTRING_NamedResource_First(it, out);
        IIterable_IKeyValuePair_HSTRING_NamedResource_Release(it);
        return hr;
    }
}

static const IIterable_IKeyValuePair_HSTRING_NamedResourceVtbl rmap_iter_vtbl =
{
    rmap_iter_QueryInterface, rmap_iter_AddRef, rmap_iter_Release,
    rmap_iter_GetIids, rmap_iter_GetRuntimeClassName, rmap_iter_GetTrustLevel,
    rmap_iter_First,
};

static HRESULT resource_map_create(struct mrm_store *store, const WCHAR *map_name,
                                   const WCHAR *prefix, IResourceMap **out)
{
    struct resource_map *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IResourceMap_iface.lpVtbl = &rmap_vtbl;
    impl->IMapView_iface.lpVtbl = &rmap_mv_vtbl;
    impl->IIterable_iface.lpVtbl = &rmap_iter_vtbl;
    impl->ref = 1;
    impl->store = store;
    impl->map_name = map_name ? wcsdup(map_name) : NULL;
    impl->prefix = prefix ? wcsdup(prefix) : wcsdup(L"");
    if ((map_name && !impl->map_name) || !impl->prefix)
    {
        free(impl->map_name);
        free(impl->prefix);
        free(impl);
        return E_OUTOFMEMORY;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IResourceMap_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *out = &impl->IResourceMap_iface;
    return S_OK;
}

/* =====================================================================
 * AllResourceMaps: IMapView<HSTRING, ResourceMap*>
 * ===================================================================== */
struct all_maps_view
{
    IMapView_HSTRING_ResourceMap IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_ResourceMap IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_store *store;
};

static inline struct all_maps_view *impl_from_all_maps(IMapView_HSTRING_ResourceMap *i)
{
    return CONTAINING_RECORD(i, struct all_maps_view, IMapView_iface);
}

static HRESULT WINAPI amv_QI(IMapView_HSTRING_ResourceMap *iface, REFIID iid, void **out)
{
    struct all_maps_view *impl = impl_from_all_maps(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_ResourceMap))
    {
        *out = &impl->IMapView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_ResourceMap))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI amv_AddRef(IMapView_HSTRING_ResourceMap *i) { return InterlockedIncrement(&impl_from_all_maps(i)->ref); }
static ULONG WINAPI amv_Release(IMapView_HSTRING_ResourceMap *i)
{
    struct all_maps_view *impl = impl_from_all_maps(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}
static HRESULT WINAPI amv_GetIids(IMapView_HSTRING_ResourceMap *i, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IMapView_HSTRING_ResourceMap, IID_IIterable_IKeyValuePair_HSTRING_ResourceMap };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI amv_GetRuntimeClassName(IMapView_HSTRING_ResourceMap *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IMapView`2<String, Windows.ApplicationModel.Resources.Core.ResourceMap>", 102, n);
}
static HRESULT WINAPI amv_GetTrustLevel(IMapView_HSTRING_ResourceMap *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI amv_Lookup(IMapView_HSTRING_ResourceMap *iface, HSTRING key, IResourceMap **value)
{
    struct all_maps_view *impl = impl_from_all_maps(iface);
    const WCHAR *k;
    WCHAR **maps = NULL;
    UINT32 count = 0, i;
    HRESULT hr = E_BOUNDS;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!key || WindowsIsStringEmpty(key)) return E_BOUNDS;
    k = WindowsGetStringRawBuffer(key, NULL);

    if (FAILED(mrm_store_list_maps(impl->store, &maps, &count))) return E_OUTOFMEMORY;
    for (i = 0; i < count; i++)
    {
        if (!_wcsicmp(maps[i], k))
        {
            hr = resource_map_create(impl->store, maps[i], L"", value);
            break;
        }
    }
    for (i = 0; i < count; i++) free(maps[i]);
    free(maps);
    return hr;
}

static HRESULT WINAPI amv_get_Size(IMapView_HSTRING_ResourceMap *iface, UINT32 *size)
{
    struct all_maps_view *impl = impl_from_all_maps(iface);
    WCHAR **maps = NULL;
    UINT32 count = 0, i;
    HRESULT hr;
    if (!size) return E_INVALIDARG;
    hr = mrm_store_list_maps(impl->store, &maps, &count);
    for (i = 0; i < count; i++) free(maps[i]);
    free(maps);
    if (SUCCEEDED(hr)) *size = count;
    return hr;
}

static HRESULT WINAPI amv_HasKey(IMapView_HSTRING_ResourceMap *iface, HSTRING key, boolean *found)
{
    IResourceMap *rm = NULL;
    if (!found) return E_INVALIDARG;
    if (SUCCEEDED(amv_Lookup(iface, key, &rm)) && rm)
    {
        IResourceMap_Release(rm);
        *found = TRUE;
        return S_OK;
    }
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI amv_Split(IMapView_HSTRING_ResourceMap *iface,
                                IMapView_HSTRING_ResourceMap **f, IMapView_HSTRING_ResourceMap **s)
{
    if (!f || !s) return E_INVALIDARG;
    *f = NULL;
    *s = NULL;
    return S_OK;
}

static const IMapView_HSTRING_ResourceMapVtbl amv_vtbl =
{
    amv_QI, amv_AddRef, amv_Release,
    amv_GetIids, amv_GetRuntimeClassName, amv_GetTrustLevel,
    amv_Lookup, amv_get_Size, amv_HasKey, amv_Split,
};

DEFINE_IINSPECTABLE_(amv_iter, IIterable_IKeyValuePair_HSTRING_ResourceMap, struct all_maps_view,
                     impl_amv_from_iter, IIterable_iface, &impl->IMapView_iface)

static HRESULT WINAPI amv_iter_First(IIterable_IKeyValuePair_HSTRING_ResourceMap *iface,
                                     IIterator_IKeyValuePair_HSTRING_ResourceMap **out)
{
    struct all_maps_view *impl = impl_amv_from_iter(iface);
    WCHAR **maps = NULL;
    IUnknown **kvps = NULL;
    UINT32 count = 0, i;
    void *vec = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    hr = mrm_store_list_maps(impl->store, &maps, &count);
    if (FAILED(hr)) return hr;

    if (count)
    {
        kvps = calloc(count, sizeof(*kvps));
        if (!kvps) hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < count; i++)
            {
                IResourceMap *rm = NULL;
                hr = resource_map_create(impl->store, maps[i], L"", &rm);
                if (SUCCEEDED(hr))
                    hr = kvp_hstr_obj_create(&IID_IKeyValuePair_HSTRING_ResourceMap,
                                             maps[i], (IUnknown *)rm, &kvps[i]);
                if (FAILED(hr))
                {
                    while (i--) IUnknown_Release(kvps[i]);
                    break;
                }
            }
        }
    }
    for (i = 0; i < count; i++) free(maps[i]);
    free(maps);
    if (FAILED(hr)) { free(kvps); return hr; }

    hr = generic_vec_create(&IID_IUnknown, &IID_IIterable_IKeyValuePair_HSTRING_ResourceMap,
                            &IID_IIterator_IKeyValuePair_HSTRING_ResourceMap, kvps, count, &vec);
    if (FAILED(hr) && kvps)
        for (i = 0; i < count; i++) IUnknown_Release(kvps[i]);
    free(kvps);
    if (FAILED(hr)) return hr;

    {
        IIterable_IKeyValuePair_HSTRING_ResourceMap *it = NULL;
        hr = gvec_QI(vec, &IID_IIterable_IKeyValuePair_HSTRING_ResourceMap, (void **)&it);
        gvec_Release(vec);
        if (FAILED(hr)) return hr;
        hr = IIterable_IKeyValuePair_HSTRING_ResourceMap_First(it, out);
        IIterable_IKeyValuePair_HSTRING_ResourceMap_Release(it);
        return hr;
    }
}

static const IIterable_IKeyValuePair_HSTRING_ResourceMapVtbl amv_iter_vtbl =
{
    amv_iter_QueryInterface, amv_iter_AddRef, amv_iter_Release,
    amv_iter_GetIids, amv_iter_GetRuntimeClassName, amv_iter_GetTrustLevel,
    amv_iter_First,
};

/* =====================================================================
 * ResourceManager
 * ===================================================================== */
struct resource_manager
{
    IResourceManager IResourceManager_iface;
    IResourceManager2 IResourceManager2_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_store *store;
    IResourceContext *default_context;
};

static SRWLOCK rm_singleton_lock = SRWLOCK_INIT;
static struct resource_manager *rm_singleton = NULL;

static inline struct resource_manager *impl_from_IResourceManager(IResourceManager *iface)
{
    return CONTAINING_RECORD(iface, struct resource_manager, IResourceManager_iface);
}

static HRESULT WINAPI rmgr_QI(IResourceManager *iface, REFIID iid, void **out)
{
    struct resource_manager *impl = impl_from_IResourceManager(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceManager))
    {
        *out = &impl->IResourceManager_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceManager2))
    {
        *out = &impl->IResourceManager2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rmgr_AddRef(IResourceManager *iface)
{
    return InterlockedIncrement(&impl_from_IResourceManager(iface)->ref);
}

static ULONG WINAPI rmgr_Release(IResourceManager *iface)
{
    struct resource_manager *impl = impl_from_IResourceManager(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->default_context) IResourceContext_Release(impl->default_context);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rmgr_GetIids(IResourceManager *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IResourceManager, IID_IResourceManager2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rmgr_GetRuntimeClassName(IResourceManager *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager),
                               name);
}

static HRESULT WINAPI rmgr_GetTrustLevel(IResourceManager *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rmgr_get_MainResourceMap(IResourceManager *iface, IResourceMap **value)
{
    struct resource_manager *impl = impl_from_IResourceManager(iface);
    const WCHAR *primary;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->store->lock);
    primary = impl->store->primary_map_name ? impl->store->primary_map_name : L"";
    {
        WCHAR *dup = wcsdup(primary);
        ReleaseSRWLockShared(&impl->store->lock);
        if (!dup) return E_OUTOFMEMORY;
        {
            HRESULT hr = resource_map_create(impl->store, dup, L"", value);
            free(dup);
            return hr;
        }
    }
}

static HRESULT WINAPI rmgr_get_AllResourceMaps(IResourceManager *iface,
                                               IMapView_HSTRING_ResourceMap **maps)
{
    struct resource_manager *impl = impl_from_IResourceManager(iface);
    struct all_maps_view *amv;
    if (!maps) return E_INVALIDARG;
    if (!(amv = calloc(1, sizeof(*amv)))) return E_OUTOFMEMORY;
    amv->IMapView_iface.lpVtbl = &amv_vtbl;
    amv->IIterable_iface.lpVtbl = &amv_iter_vtbl;
    amv->ref = 1;
    amv->store = impl->store;
    CoCreateFreeThreadedMarshaler((IUnknown *)&amv->IMapView_iface, &amv->ftm);
    InterlockedIncrement(&mrm_module_ref);
    *maps = &amv->IMapView_iface;
    return S_OK;
}

static HRESULT WINAPI rmgr_get_DefaultContext(IResourceManager *iface, IResourceContext **value)
{
    struct resource_manager *impl = impl_from_IResourceManager(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->default_context;
    IResourceContext_AddRef(*value);
    return S_OK;
}

static HRESULT rmgr_load_or_unload_pri(struct resource_manager *impl, IIterable_IStorageFile *files,
                                       BOOL load)
{
    IIterator_IStorageFile *iter = NULL;
    boolean has = FALSE;
    HRESULT hr;

    if (!files) return E_INVALIDARG;
    hr = IIterable_IStorageFile_First(files, &iter);
    if (FAILED(hr)) return hr;

    while (SUCCEEDED(IIterator_IStorageFile_get_HasCurrent(iter, &has)) && has)
    {
        IStorageFile *sf = NULL;
        IStorageItem *si = NULL;
        HSTRING hpath = NULL;
        hr = IIterator_IStorageFile_get_Current(iter, &sf);
        if (FAILED(hr)) break;
        if (sf)
        {
            hr = IStorageFile_QueryInterface(sf, &IID_IStorageItem, (void **)&si);
            IStorageFile_Release(sf);
            if (FAILED(hr)) break;
            hr = IStorageItem_get_Path(si, &hpath);
            IStorageItem_Release(si);
            if (FAILED(hr)) break;
            {
                const WCHAR *p = WindowsGetStringRawBuffer(hpath, NULL);
                if (!p || !p[0]) hr = E_INVALIDARG;
                else hr = load ? mrm_store_load_file(impl->store, p) : mrm_store_unload_file(impl->store, p);
            }
            WindowsDeleteString(hpath);
            if (FAILED(hr)) break;
        }
        if (FAILED(IIterator_IStorageFile_MoveNext(iter, &has))) break;
    }
    IIterator_IStorageFile_Release(iter);
    return hr;
}

static HRESULT WINAPI rmgr_LoadPriFiles(IResourceManager *iface, IIterable_IStorageFile *files)
{
    return rmgr_load_or_unload_pri(impl_from_IResourceManager(iface), files, TRUE);
}

static HRESULT WINAPI rmgr_UnloadPriFiles(IResourceManager *iface, IIterable_IStorageFile *files)
{
    return rmgr_load_or_unload_pri(impl_from_IResourceManager(iface), files, FALSE);
}

static const IResourceManagerVtbl rmgr_vtbl =
{
    rmgr_QI, rmgr_AddRef, rmgr_Release,
    rmgr_GetIids, rmgr_GetRuntimeClassName, rmgr_GetTrustLevel,
    rmgr_get_MainResourceMap, rmgr_get_AllResourceMaps, rmgr_get_DefaultContext,
    rmgr_LoadPriFiles, rmgr_UnloadPriFiles,
};

DEFINE_IINSPECTABLE(rmgr2, IResourceManager2, struct resource_manager, IResourceManager_iface)

static HRESULT WINAPI rmgr2_GetAllNamedResourcesForPackage(IResourceManager2 *iface,
                                                           HSTRING package_name,
                                                           ResourceLayoutInfo layout_info,
                                                           IVectorView_NamedResource **table)
{
    struct resource_manager *impl = impl_from_IResourceManager2(iface);
    const WCHAR *pkg = package_name ? WindowsGetStringRawBuffer(package_name, NULL) : L"";
    WCHAR **keys = NULL, **paths = NULL;
    IUnknown **items = NULL;
    UINT32 count = 0, i;
    HRESULT hr;

    if (!table) return E_INVALIDARG;
    *table = NULL;
    hr = mrm_store_list_items(impl->store, pkg, L"", &keys, &paths, &count);
    if (FAILED(hr)) return hr;
    if (count)
    {
        items = calloc(count, sizeof(*items));
        if (!items) hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < count; i++)
            {
                INamedResource *nr = NULL;
                hr = named_resource_create(impl->store, pkg, paths[i], &nr);
                if (FAILED(hr))
                {
                    while (i--) IUnknown_Release(items[i]);
                    break;
                }
                items[i] = (IUnknown *)nr;
            }
        }
    }
    for (i = 0; i < count; i++) { free(keys[i]); free(paths[i]); }
    free(keys);
    free(paths);
    if (SUCCEEDED(hr))
    {
        hr = generic_vec_create(&IID_IVectorView_NamedResource, &IID_IIterable_NamedResource,
                                &IID_IIterator_NamedResource, items, count, (void **)table);
        if (FAILED(hr) && items)
            for (i = 0; i < count; i++) IUnknown_Release(items[i]);
    }
    free(items);
    return hr;
}

static HRESULT WINAPI rmgr2_GetAllSubtreesForPackage(IResourceManager2 *iface,
                                                     HSTRING package_name,
                                                     ResourceLayoutInfo layout_info,
                                                     IVectorView_ResourceMap **table)
{
    struct resource_manager *impl = impl_from_IResourceManager2(iface);
    const WCHAR *pkg = package_name ? WindowsGetStringRawBuffer(package_name, NULL) : L"";
    IResourceMap *root = NULL;
    IUnknown *item = NULL;
    HRESULT hr;

    if (!table) return E_INVALIDARG;
    *table = NULL;
    hr = resource_map_create(impl->store, pkg, L"", &root);
    if (FAILED(hr)) return hr;
    item = (IUnknown *)root;
    hr = generic_vec_create(&IID_IVectorView_ResourceMap, &IID_IIterable_ResourceMap,
                            &IID_IIterator_ResourceMap, &item, 1, (void **)table);
    if (FAILED(hr)) IResourceMap_Release(root);
    return hr;
}

static const IResourceManager2Vtbl rmgr2_vtbl =
{
    rmgr2_QueryInterface, rmgr2_AddRef, rmgr2_Release,
    rmgr2_GetIids, rmgr2_GetRuntimeClassName, rmgr2_GetTrustLevel,
    rmgr2_GetAllNamedResourcesForPackage, rmgr2_GetAllSubtreesForPackage,
};

static HRESULT resource_manager_get_singleton(IResourceManager **out)
{
    struct resource_manager *rm;
    HRESULT hr;

    TRACE("(%p)\n", out);
    if (!out) return E_INVALIDARG;
    *out = NULL;

    AcquireSRWLockShared(&rm_singleton_lock);
    if (rm_singleton)
    {
        *out = &rm_singleton->IResourceManager_iface;
        IResourceManager_AddRef(*out);
        ReleaseSRWLockShared(&rm_singleton_lock);
        return S_OK;
    }
    ReleaseSRWLockShared(&rm_singleton_lock);

    AcquireSRWLockExclusive(&rm_singleton_lock);
    if (!rm_singleton)
    {
        rm = calloc(1, sizeof(*rm));
        if (!rm)
        {
            ReleaseSRWLockExclusive(&rm_singleton_lock);
            return E_OUTOFMEMORY;
        }
        rm->IResourceManager_iface.lpVtbl = &rmgr_vtbl;
        rm->IResourceManager2_iface.lpVtbl = &rmgr2_vtbl;
        rm->ref = 1;
        rm->store = mrm_get_process_store();
        hr = resource_context_create_copy(NULL, &rm->default_context);
        if (FAILED(hr))
        {
            free(rm);
            ReleaseSRWLockExclusive(&rm_singleton_lock);
            return hr;
        }
        CoCreateFreeThreadedMarshaler((IUnknown *)&rm->IResourceManager_iface, &rm->ftm);
        InterlockedIncrement(&mrm_module_ref);
        rm_singleton = rm;
    }
    *out = &rm_singleton->IResourceManager_iface;
    IResourceManager_AddRef(*out);
    ReleaseSRWLockExclusive(&rm_singleton_lock);
    return S_OK;
}

/* ResourceManager Statics Factory */
struct resource_manager_factory
{
    IActivationFactory IActivationFactory_iface;
    IResourceManagerStatics IResourceManagerStatics_iface;
    LONG ref;
};

static inline struct resource_manager_factory *impl_from_rmgr_af(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct resource_manager_factory, IActivationFactory_iface);
}

static HRESULT WINAPI rmgr_af_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct resource_manager_factory *impl = impl_from_rmgr_af(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceManagerStatics))
    {
        *out = &impl->IResourceManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI rmgr_af_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_rmgr_af(i)->ref); }
static ULONG WINAPI rmgr_af_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_rmgr_af(i)->ref); }
static HRESULT WINAPI rmgr_af_GetIids(IActivationFactory *i, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IActivationFactory, IID_IResourceManagerStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI rmgr_af_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI rmgr_af_GetTrustLevel(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI rmgr_af_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl rmgr_af_vtbl =
{
    rmgr_af_QI, rmgr_af_AddRef, rmgr_af_Release,
    rmgr_af_GetIids, rmgr_af_GetRuntimeClassName, rmgr_af_GetTrustLevel,
    rmgr_af_ActivateInstance,
};

DEFINE_IINSPECTABLE(rmgr_s, IResourceManagerStatics, struct resource_manager_factory, IActivationFactory_iface)
static HRESULT WINAPI rmgr_s_get_Current(IResourceManagerStatics *iface, IResourceManager **value)
{
    return resource_manager_get_singleton(value);
}
static HRESULT WINAPI rmgr_s_IsResourceReference(IResourceManagerStatics *iface, HSTRING ref,
                                                 boolean *is_ref)
{
    if (!is_ref) return E_INVALIDARG;
    if (!ref || WindowsIsStringEmpty(ref))
    {
        *is_ref = FALSE;
        return S_OK;
    }
    *is_ref = mrm_is_resource_reference_str(WindowsGetStringRawBuffer(ref, NULL)) ? TRUE : FALSE;
    return S_OK;
}

static const IResourceManagerStaticsVtbl rmgr_s_vtbl =
{
    rmgr_s_QueryInterface, rmgr_s_AddRef, rmgr_s_Release,
    rmgr_s_GetIids, rmgr_s_GetRuntimeClassName, rmgr_s_GetTrustLevel,
    rmgr_s_get_Current, rmgr_s_IsResourceReference,
};

static struct resource_manager_factory resource_manager_factory_obj =
{
    { &rmgr_af_vtbl },
    { &rmgr_s_vtbl },
    1,
};

IActivationFactory *resource_manager_factory = &resource_manager_factory_obj.IActivationFactory_iface;

/* =====================================================================
 * ResourceLoader (Windows.ApplicationModel.Resources.ResourceLoader)
 * ===================================================================== */
struct resource_loader
{
    IResourceLoader IResourceLoader_iface;
    IResourceLoader2 IResourceLoader2_iface;
    IUnknown *ftm;
    LONG ref;
    struct mrm_store *store;
    WCHAR *map_name;
    WCHAR *subtree;
    IResourceContext *context;
};

static inline struct resource_loader *impl_from_IResourceLoader(IResourceLoader *iface)
{
    return CONTAINING_RECORD(iface, struct resource_loader, IResourceLoader_iface);
}

static HRESULT WINAPI rldr_QI(IResourceLoader *iface, REFIID iid, void **out)
{
    struct resource_loader *impl = impl_from_IResourceLoader(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceLoader))
    {
        *out = &impl->IResourceLoader_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoader2))
    {
        *out = &impl->IResourceLoader2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rldr_AddRef(IResourceLoader *iface)
{
    return InterlockedIncrement(&impl_from_IResourceLoader(iface)->ref);
}

static ULONG WINAPI rldr_Release(IResourceLoader *iface)
{
    struct resource_loader *impl = impl_from_IResourceLoader(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->context) IResourceContext_Release(impl->context);
        free(impl->map_name);
        free(impl->subtree);
        free(impl);
        InterlockedDecrement(&mrm_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rldr_GetIids(IResourceLoader *iface, ULONG *c, IID **iids)
{
    const IID list[] = { IID_IResourceLoader, IID_IResourceLoader2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}

static HRESULT WINAPI rldr_GetRuntimeClassName(IResourceLoader *iface, HSTRING *name)
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader),
                               name);
}

static HRESULT WINAPI rldr_GetTrustLevel(IResourceLoader *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT resolve_loader_string(struct mrm_store *store, const WCHAR *map_name,
                                     const WCHAR *path, IResourceContext *ctx, HSTRING *value)
{
    struct mrm_context_snapshot snap;
    WCHAR *resolved = NULL;
    HRESULT hr;

    *value = NULL;
    mrm_context_snapshot_init(&snap);
    hr = resource_context_snapshot(ctx, &snap);
    if (SUCCEEDED(hr))
    {
        hr = mrm_store_resolve_string(store, map_name, path, &snap, &resolved);
        /* Dot-to-slash rule (e.g. "MyButton.Content" -> "MyButton/Content") */
        if (mrm_is_not_found_hr(hr) && wcschr(path, L'.'))
        {
            WCHAR *alt = wcsdup(path);
            if (alt)
            {
                WCHAR *p;
                for (p = alt; *p; p++)
                    if (*p == L'.') *p = L'/';
                hr = mrm_store_resolve_string(store, map_name, alt, &snap, &resolved);
                free(alt);
            }
        }
    }
    mrm_context_snapshot_free(&snap);

    /* Normalize the 5 not-found HRESULTs to S_OK + empty string */
    if (mrm_is_not_found_hr(hr))
    {
        *value = NULL;
        return S_OK;
    }
    if (FAILED(hr)) return hr;
    hr = WindowsCreateString(resolved, (UINT32)wcslen(resolved), value);
    free(resolved);
    return hr;
}

static HRESULT WINAPI rldr_GetString(IResourceLoader *iface, HSTRING resource, HSTRING *value)
{
    struct resource_loader *impl = impl_from_IResourceLoader(iface);
    const WCHAR *res;
    WCHAR *full_path;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!resource || WindowsIsStringEmpty(resource)) return S_OK;

    res = WindowsGetStringRawBuffer(resource, NULL);
    if (!_wcsnicmp(res, L"ms-resource:", 12) || is_ms_appx_uri(res) || (res[0] == L'@' && res[1] == L'{'))
    {
        WCHAR *p_pkg = NULL, *p_map = NULL, *p_path = NULL;
        if (!mrm_parse_resource_uri(res, &p_pkg, &p_map, &p_path))
            return E_INVALIDARG;
        hr = resolve_loader_string(impl->store, p_map ? p_map : impl->map_name, p_path, impl->context, value);
        free(p_pkg);
        free(p_map);
        free(p_path);
        return hr;
    }

    if (res[0] == L'/')
        full_path = join_resource_path(L"", res + 1);
    else
        full_path = join_resource_path(impl->subtree, res);
    if (!full_path) return E_OUTOFMEMORY;

    hr = resolve_loader_string(impl->store, impl->map_name, full_path, impl->context, value);
    free(full_path);
    return hr;
}

static const IResourceLoaderVtbl rldr_vtbl =
{
    rldr_QI, rldr_AddRef, rldr_Release,
    rldr_GetIids, rldr_GetRuntimeClassName, rldr_GetTrustLevel,
    rldr_GetString,
};

DEFINE_IINSPECTABLE(rldr2, IResourceLoader2, struct resource_loader, IResourceLoader_iface)

static HRESULT resolve_uri_string(struct mrm_store *store, const WCHAR *default_map,
                                  IResourceContext *ctx, IUriRuntimeClass *uri, HSTRING *value)
{
    HSTRING scheme = NULL, raw = NULL;
    const WCHAR *scheme_s, *raw_s;
    WCHAR *p_pkg = NULL, *p_map = NULL, *p_path = NULL;
    HRESULT hr;

    if (!uri || !value) return E_INVALIDARG;
    *value = NULL;

    hr = IUriRuntimeClass_get_SchemeName(uri, &scheme);
    if (FAILED(hr)) return E_INVALIDARG;
    scheme_s = WindowsGetStringRawBuffer(scheme, NULL);
    if (!scheme_s || _wcsicmp(scheme_s, L"ms-resource"))
    {
        WindowsDeleteString(scheme);
        return E_INVALIDARG;
    }
    WindowsDeleteString(scheme);

    hr = IUriRuntimeClass_get_AbsoluteUri(uri, &raw);
    if (FAILED(hr) || !raw)
        hr = IUriRuntimeClass_get_RawUri(uri, &raw);
    if (FAILED(hr) || !raw) return E_INVALIDARG;

    raw_s = WindowsGetStringRawBuffer(raw, NULL);
    if (!mrm_parse_resource_uri(raw_s, &p_pkg, &p_map, &p_path))
    {
        WindowsDeleteString(raw);
        return E_INVALIDARG;
    }
    WindowsDeleteString(raw);

    hr = resolve_loader_string(store, p_map ? p_map : default_map, p_path, ctx, value);
    free(p_pkg);
    free(p_map);
    free(p_path);
    return hr;
}

static HRESULT WINAPI rldr2_GetStringForUri(IResourceLoader2 *iface, IUriRuntimeClass *uri,
                                            HSTRING *value)
{
    struct resource_loader *impl = impl_from_IResourceLoader2(iface);
    return resolve_uri_string(impl->store, impl->map_name, impl->context, uri, value);
}

static const IResourceLoader2Vtbl rldr2_vtbl =
{
    rldr2_QueryInterface, rldr2_AddRef, rldr2_Release,
    rldr2_GetIids, rldr2_GetRuntimeClassName, rldr2_GetTrustLevel,
    rldr2_GetStringForUri,
};

static HRESULT resource_loader_create(const WCHAR *name, BOOL validate_subtree, IResourceLoader **out)
{
    struct mrm_store *store = mrm_get_process_store();
    struct resource_loader *impl;
    WCHAR *map_name = NULL;
    WCHAR *subtree = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    if (!name || !name[0])
    {
        subtree = wcsdup(L"Resources");
    }
    else
    {
        /* Support either "SubtreeName" or "MapName/SubtreeName" */
        WCHAR *norm = join_resource_path(L"", name);
        if (!norm) return E_OUTOFMEMORY;

        if (validate_subtree)
        {
            BOOL found = mrm_store_has_subtree(store, NULL, norm);
            if (!found)
            {
                /* Check if `norm` or its first segment names a map in AllResourceMaps */
                WCHAR *slash = wcschr(norm, L'/');
                if (slash)
                {
                    size_t mlen = (size_t)(slash - norm);
                    WCHAR *cand_map = malloc((mlen + 1) * sizeof(WCHAR));
                    if (cand_map)
                    {
                        memcpy(cand_map, norm, mlen * sizeof(WCHAR));
                        cand_map[mlen] = 0;
                        if (mrm_store_has_subtree(store, cand_map, slash + 1))
                        {
                            map_name = cand_map;
                            subtree = wcsdup(slash + 1);
                            found = TRUE;
                        }
                        else free(cand_map);
                    }
                }
                else
                {
                    /* Check if norm itself is a map name */
                    WCHAR **maps = NULL;
                    UINT32 mc = 0, i;
                    if (SUCCEEDED(mrm_store_list_maps(store, &maps, &mc)))
                    {
                        for (i = 0; i < mc; i++)
                        {
                            if (!_wcsicmp(maps[i], norm))
                            {
                                map_name = wcsdup(maps[i]);
                                subtree = wcsdup(L"Resources");
                                found = TRUE;
                                break;
                            }
                        }
                        for (i = 0; i < mc; i++) free(maps[i]);
                        free(maps);
                    }
                }
            }
            if (!found)
            {
                free(norm);
                return HRESULT_FROM_WIN32(ERROR_MRM_MAP_NOT_FOUND);
            }
        }
        if (!subtree) subtree = norm;
        else free(norm);
    }

    if (!subtree) { free(map_name); return E_OUTOFMEMORY; }
    if (!(impl = calloc(1, sizeof(*impl))))
    {
        free(map_name);
        free(subtree);
        return E_OUTOFMEMORY;
    }
    impl->IResourceLoader_iface.lpVtbl = &rldr_vtbl;
    impl->IResourceLoader2_iface.lpVtbl = &rldr2_vtbl;
    impl->ref = 1;
    impl->store = store;
    impl->map_name = map_name;
    impl->subtree = subtree;

    hr = resource_context_create_copy(NULL, &impl->context);
    if (FAILED(hr))
    {
        free(impl->map_name);
        free(impl->subtree);
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IResourceLoader_iface, &impl->ftm);
    InterlockedIncrement(&mrm_module_ref);

    *out = &impl->IResourceLoader_iface;
    return S_OK;
}

/* ResourceLoader Factory & Statics */
struct resource_loader_factory
{
    IActivationFactory IActivationFactory_iface;
    IResourceLoaderFactory IResourceLoaderFactory_iface;
    IResourceLoaderStatics IResourceLoaderStatics_iface;
    IResourceLoaderStatics2 IResourceLoaderStatics2_iface;
    IResourceLoaderStatics3 IResourceLoaderStatics3_iface;
    IResourceLoaderStatics4 IResourceLoaderStatics4_iface;
    LONG ref;
};

static inline struct resource_loader_factory *impl_from_rldr_af(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct resource_loader_factory, IActivationFactory_iface);
}

static HRESULT WINAPI rldr_af_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct resource_loader_factory *impl = impl_from_rldr_af(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoaderFactory))
    {
        *out = &impl->IResourceLoaderFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoaderStatics))
    {
        *out = &impl->IResourceLoaderStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoaderStatics2))
    {
        *out = &impl->IResourceLoaderStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoaderStatics3))
    {
        *out = &impl->IResourceLoaderStatics3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IResourceLoaderStatics4))
    {
        *out = &impl->IResourceLoaderStatics4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI rldr_af_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_rldr_af(i)->ref); }
static ULONG WINAPI rldr_af_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_rldr_af(i)->ref); }
static HRESULT WINAPI rldr_af_GetIids(IActivationFactory *i, ULONG *c, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory, IID_IResourceLoaderFactory,
        IID_IResourceLoaderStatics, IID_IResourceLoaderStatics2,
        IID_IResourceLoaderStatics3, IID_IResourceLoaderStatics4,
    };
    return alloc_iids(list, ARRAY_SIZE(list), c, iids);
}
static HRESULT WINAPI rldr_af_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI rldr_af_GetTrustLevel(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI rldr_af_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    IResourceLoader *ldr = NULL;
    HRESULT hr;
    if (!inst) return E_INVALIDARG;
    *inst = NULL;
    hr = resource_loader_create(L"Resources", FALSE, &ldr);
    if (SUCCEEDED(hr)) *inst = (IInspectable *)ldr;
    return hr;
}

static const IActivationFactoryVtbl rldr_af_vtbl =
{
    rldr_af_QI, rldr_af_AddRef, rldr_af_Release,
    rldr_af_GetIids, rldr_af_GetRuntimeClassName, rldr_af_GetTrustLevel,
    rldr_af_ActivateInstance,
};

DEFINE_IINSPECTABLE(rldr_f, IResourceLoaderFactory, struct resource_loader_factory, IActivationFactory_iface)
static HRESULT WINAPI rldr_f_CreateResourceLoaderByName(IResourceLoaderFactory *iface, HSTRING name,
                                                        IResourceLoader **loader)
{
    const WCHAR *n = (name && !WindowsIsStringEmpty(name)) ? WindowsGetStringRawBuffer(name, NULL) : NULL;
    return resource_loader_create(n, n != NULL, loader);
}
static const IResourceLoaderFactoryVtbl rldr_f_vtbl =
{
    rldr_f_QueryInterface, rldr_f_AddRef, rldr_f_Release,
    rldr_f_GetIids, rldr_f_GetRuntimeClassName, rldr_f_GetTrustLevel,
    rldr_f_CreateResourceLoaderByName,
};

DEFINE_IINSPECTABLE(rldr_s1, IResourceLoaderStatics, struct resource_loader_factory, IActivationFactory_iface)
static HRESULT WINAPI rldr_s1_GetStringForReference(IResourceLoaderStatics *iface,
                                                    IUriRuntimeClass *uri, HSTRING *value)
{
    return resolve_uri_string(mrm_get_process_store(), NULL, NULL, uri, value);
}
static const IResourceLoaderStaticsVtbl rldr_s1_vtbl =
{
    rldr_s1_QueryInterface, rldr_s1_AddRef, rldr_s1_Release,
    rldr_s1_GetIids, rldr_s1_GetRuntimeClassName, rldr_s1_GetTrustLevel,
    rldr_s1_GetStringForReference,
};

DEFINE_IINSPECTABLE(rldr_s2, IResourceLoaderStatics2, struct resource_loader_factory, IActivationFactory_iface)
static HRESULT WINAPI rldr_s2_GetForCurrentView(IResourceLoaderStatics2 *iface, IResourceLoader **loader)
{
    return resource_loader_create(L"Resources", FALSE, loader);
}
static HRESULT WINAPI rldr_s2_GetForCurrentViewWithName(IResourceLoaderStatics2 *iface, HSTRING name,
                                                        IResourceLoader **loader)
{
    const WCHAR *n = (name && !WindowsIsStringEmpty(name)) ? WindowsGetStringRawBuffer(name, NULL) : NULL;
    return resource_loader_create(n, n != NULL, loader);
}
static HRESULT WINAPI rldr_s2_GetForViewIndependentUse(IResourceLoaderStatics2 *iface, IResourceLoader **loader)
{
    return resource_loader_create(L"Resources", FALSE, loader);
}
static HRESULT WINAPI rldr_s2_GetForViewIndependentUseWithName(IResourceLoaderStatics2 *iface, HSTRING name,
                                                               IResourceLoader **loader)
{
    const WCHAR *n = (name && !WindowsIsStringEmpty(name)) ? WindowsGetStringRawBuffer(name, NULL) : NULL;
    return resource_loader_create(n, n != NULL, loader);
}
static const IResourceLoaderStatics2Vtbl rldr_s2_vtbl =
{
    rldr_s2_QueryInterface, rldr_s2_AddRef, rldr_s2_Release,
    rldr_s2_GetIids, rldr_s2_GetRuntimeClassName, rldr_s2_GetTrustLevel,
    rldr_s2_GetForCurrentView, rldr_s2_GetForCurrentViewWithName,
    rldr_s2_GetForViewIndependentUse, rldr_s2_GetForViewIndependentUseWithName,
};

DEFINE_IINSPECTABLE(rldr_s3, IResourceLoaderStatics3, struct resource_loader_factory, IActivationFactory_iface)
static HRESULT WINAPI rldr_s3_GetForUIContext(IResourceLoaderStatics3 *iface, IUIContext *ctx,
                                              IResourceLoader **result)
{
    if (!ctx || !result) return E_INVALIDARG;
    return resource_loader_create(L"Resources", FALSE, result);
}
static const IResourceLoaderStatics3Vtbl rldr_s3_vtbl =
{
    rldr_s3_QueryInterface, rldr_s3_AddRef, rldr_s3_Release,
    rldr_s3_GetIids, rldr_s3_GetRuntimeClassName, rldr_s3_GetTrustLevel,
    rldr_s3_GetForUIContext,
};

DEFINE_IINSPECTABLE(rldr_s4, IResourceLoaderStatics4, struct resource_loader_factory, IActivationFactory_iface)
static HRESULT WINAPI rldr_s4_GetDefaultPriPath(IResourceLoaderStatics4 *iface, HSTRING pkg_full_name,
                                                HSTRING *value)
{
    WCHAR path[MAX_PATH];
    const WCHAR *pkg = (pkg_full_name && !WindowsIsStringEmpty(pkg_full_name)) ?
                       WindowsGetStringRawBuffer(pkg_full_name, NULL) : NULL;
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    hr = ResourceManagerQueueGetMrtCachePathForPackage(ARRAY_SIZE(path), path, pkg);
    if (FAILED(hr)) return hr;
    return WindowsCreateString(path, (UINT32)wcslen(path), value);
}
static const IResourceLoaderStatics4Vtbl rldr_s4_vtbl =
{
    rldr_s4_QueryInterface, rldr_s4_AddRef, rldr_s4_Release,
    rldr_s4_GetIids, rldr_s4_GetRuntimeClassName, rldr_s4_GetTrustLevel,
    rldr_s4_GetDefaultPriPath,
};

static struct resource_loader_factory resource_loader_factory_obj =
{
    { &rldr_af_vtbl },
    { &rldr_f_vtbl },
    { &rldr_s1_vtbl },
    { &rldr_s2_vtbl },
    { &rldr_s3_vtbl },
    { &rldr_s4_vtbl },
    1,
};

IActivationFactory *resource_loader_factory = &resource_loader_factory_obj.IActivationFactory_iface;
