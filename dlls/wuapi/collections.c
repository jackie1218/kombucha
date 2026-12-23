/*
 * WUAPI collections, WebProxy, ServiceManager, AgentInfo, and InstallationAgent
 *
 * Copyright 2026 Kombucha contributors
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

#define COBJMACROS

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "wuapi.h"
#include "wuapi_private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wuapi);

/* ---- Generic IEnumVARIANT over a snapshot of VARIANTs ---- */

struct variant_enum
{
    IEnumVARIANT IEnumVARIANT_iface;
    LONG refs;
    VARIANT *items;
    ULONG count;
    ULONG index;
};

static inline struct variant_enum *impl_from_IEnumVARIANT( IEnumVARIANT *iface )
{
    return CONTAINING_RECORD(iface, struct variant_enum, IEnumVARIANT_iface);
}

static HRESULT WINAPI variant_enum_QueryInterface( IEnumVARIANT *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IEnumVARIANT))
    {
        *ppv = iface;
        IEnumVARIANT_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI variant_enum_AddRef( IEnumVARIANT *iface )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    return InterlockedIncrement(&impl->refs);
}

static ULONG WINAPI variant_enum_Release( IEnumVARIANT *iface )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        ULONG i;
        for (i = 0; i < impl->count; i++)
            VariantClear(&impl->items[i]);
        HeapFree(GetProcessHeap(), 0, impl->items);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}

static HRESULT WINAPI variant_enum_Next( IEnumVARIANT *iface, ULONG celt, VARIANT *rgvar, ULONG *fetched )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    ULONG i = 0;

    if (!rgvar) return E_POINTER;
    if (celt > 1 && !fetched) return E_INVALIDARG;

    while (i < celt && impl->index < impl->count)
    {
        VariantInit(&rgvar[i]);
        VariantCopy(&rgvar[i], &impl->items[impl->index++]);
        i++;
    }
    if (fetched) *fetched = i;
    return (i == celt) ? S_OK : S_FALSE;
}

static HRESULT WINAPI variant_enum_Skip( IEnumVARIANT *iface, ULONG celt )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    if (impl->index + celt > impl->count)
    {
        impl->index = impl->count;
        return S_FALSE;
    }
    impl->index += celt;
    return S_OK;
}

static HRESULT WINAPI variant_enum_Reset( IEnumVARIANT *iface )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    impl->index = 0;
    return S_OK;
}

static HRESULT variant_enum_create( const VARIANT *items, ULONG count, ULONG index, IUnknown **out );

static HRESULT WINAPI variant_enum_Clone( IEnumVARIANT *iface, IEnumVARIANT **ppenum )
{
    struct variant_enum *impl = impl_from_IEnumVARIANT(iface);
    IUnknown *unk = NULL;
    HRESULT hr;

    if (!ppenum) return E_POINTER;
    hr = variant_enum_create(impl->items, impl->count, impl->index, &unk);
    if (SUCCEEDED(hr))
        *ppenum = (IEnumVARIANT *)unk;
    return hr;
}

static const IEnumVARIANTVtbl variant_enum_vtbl =
{
    variant_enum_QueryInterface,
    variant_enum_AddRef,
    variant_enum_Release,
    variant_enum_Next,
    variant_enum_Skip,
    variant_enum_Reset,
    variant_enum_Clone
};

static HRESULT variant_enum_create( const VARIANT *items, ULONG count, ULONG index, IUnknown **out )
{
    struct variant_enum *impl;
    ULONG i;

    if (!out) return E_POINTER;
    *out = NULL;

    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (count)
    {
        impl->items = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(VARIANT));
        if (!impl->items)
        {
            HeapFree(GetProcessHeap(), 0, impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            VariantInit(&impl->items[i]);
            VariantCopy(&impl->items[i], &items[i]);
        }
    }

    impl->IEnumVARIANT_iface.lpVtbl = &variant_enum_vtbl;
    impl->refs = 1;
    impl->count = count;
    impl->index = index;
    *out = (IUnknown *)&impl->IEnumVARIANT_iface;
    return S_OK;
}

/* ---- IUpdateCollection ---- */

struct update_collection
{
    IUpdateCollection IUpdateCollection_iface;
    LONG refs;
    IUpdate **items;
    LONG count;
    LONG capacity;
};

static inline struct update_collection *impl_from_IUpdateCollection( IUpdateCollection *iface )
{
    return CONTAINING_RECORD(iface, struct update_collection, IUpdateCollection_iface);
}

static HRESULT WINAPI update_coll_QueryInterface( IUpdateCollection *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IUpdateCollection) ||
        IsEqualGUID(riid, &IID_IDispatch) ||
        IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IUpdateCollection_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI update_coll_AddRef( IUpdateCollection *iface )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    return InterlockedIncrement(&impl->refs);
}

static ULONG WINAPI update_coll_Release( IUpdateCollection *iface )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        LONG i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUpdate_Release(impl->items[i]);
        HeapFree(GetProcessHeap(), 0, impl->items);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}

static HRESULT WINAPI update_coll_GetTypeInfoCount( IUpdateCollection *iface, UINT *pctinfo )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI update_coll_GetTypeInfo( IUpdateCollection *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI update_coll_GetIDsOfNames( IUpdateCollection *iface, REFIID riid, LPOLESTR *rgszNames,
                                                 UINT cNames, LCID lcid, DISPID *rgDispId )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI update_coll_Invoke( IUpdateCollection *iface, DISPID dispIdMember, REFIID riid,
                                          LCID lcid, WORD wFlags, DISPPARAMS *pDispParams,
                                          VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI update_coll_get_Item( IUpdateCollection *iface, LONG index, IUpdate **retval )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    if (!retval) return E_POINTER;
    *retval = NULL;
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    *retval = impl->items[index];
    if (*retval) IUpdate_AddRef(*retval);
    return S_OK;
}

static HRESULT WINAPI update_coll_put_Item( IUpdateCollection *iface, LONG index, IUpdate *value )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    if (value) IUpdate_AddRef(value);
    if (impl->items[index]) IUpdate_Release(impl->items[index]);
    impl->items[index] = value;
    return S_OK;
}

static HRESULT WINAPI update_coll_get__NewEnum( IUpdateCollection *iface, IUnknown **retval )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    VARIANT *vars = NULL;
    LONG i;
    HRESULT hr;

    if (!retval) return E_POINTER;
    if (impl->count > 0)
    {
        vars = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, impl->count * sizeof(VARIANT));
        if (!vars) return E_OUTOFMEMORY;
        for (i = 0; i < impl->count; i++)
        {
            V_VT(&vars[i]) = VT_DISPATCH;
            V_DISPATCH(&vars[i]) = (IDispatch *)impl->items[i];
            if (impl->items[i]) IUpdate_AddRef(impl->items[i]);
        }
    }
    hr = variant_enum_create(vars, impl->count, 0, retval);
    for (i = 0; i < impl->count; i++)
        VariantClear(&vars[i]);
    HeapFree(GetProcessHeap(), 0, vars);
    return hr;
}

static HRESULT WINAPI update_coll_get_Count( IUpdateCollection *iface, LONG *retval )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    if (!retval) return E_POINTER;
    *retval = impl->count;
    return S_OK;
}

static HRESULT WINAPI update_coll_get_ReadOnly( IUpdateCollection *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static HRESULT update_coll_reserve( struct update_collection *impl, LONG needed )
{
    LONG new_cap;
    IUpdate **new_items;

    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    if (new_cap < needed) new_cap = needed;
    new_items = impl->items
        ? HeapReAlloc(GetProcessHeap(), 0, impl->items, new_cap * sizeof(IUpdate *))
        : HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(IUpdate *));
    if (!new_items) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI update_coll_Add( IUpdateCollection *iface, IUpdate *value, LONG *retval )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    hr = update_coll_reserve(impl, impl->count + 1);
    if (FAILED(hr)) return hr;

    IUpdate_AddRef(value);
    impl->items[impl->count] = value;
    if (retval) *retval = impl->count;
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI update_coll_Clear( IUpdateCollection *iface )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    LONG i;
    for (i = 0; i < impl->count; i++)
        if (impl->items[i]) IUpdate_Release(impl->items[i]);
    impl->count = 0;
    return S_OK;
}

static HRESULT WINAPI update_coll_Copy( IUpdateCollection *iface, IUpdateCollection **retval )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    IUpdateCollection *copy = NULL;
    LONG i;
    HRESULT hr;

    if (!retval) return E_POINTER;
    *retval = NULL;
    hr = UpdateCollection_create((LPVOID *)&copy);
    if (FAILED(hr)) return hr;
    for (i = 0; i < impl->count; i++)
    {
        hr = IUpdateCollection_Add(copy, impl->items[i], NULL);
        if (FAILED(hr))
        {
            IUpdateCollection_Release(copy);
            return hr;
        }
    }
    *retval = copy;
    return S_OK;
}

static HRESULT WINAPI update_coll_Insert( IUpdateCollection *iface, LONG index, IUpdate *value )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    HRESULT hr;

    if (!value || index < 0 || index > impl->count) return E_INVALIDARG;
    hr = update_coll_reserve(impl, impl->count + 1);
    if (FAILED(hr)) return hr;

    if (index < impl->count)
        memmove(&impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(IUpdate *));
    IUpdate_AddRef(value);
    impl->items[index] = value;
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI update_coll_RemoveAt( IUpdateCollection *iface, LONG index )
{
    struct update_collection *impl = impl_from_IUpdateCollection(iface);
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    if (impl->items[index]) IUpdate_Release(impl->items[index]);
    if (index + 1 < impl->count)
        memmove(&impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(IUpdate *));
    impl->count--;
    return S_OK;
}

static const struct IUpdateCollectionVtbl update_coll_vtbl =
{
    update_coll_QueryInterface,
    update_coll_AddRef,
    update_coll_Release,
    update_coll_GetTypeInfoCount,
    update_coll_GetTypeInfo,
    update_coll_GetIDsOfNames,
    update_coll_Invoke,
    update_coll_get_Item,
    update_coll_put_Item,
    update_coll_get__NewEnum,
    update_coll_get_Count,
    update_coll_get_ReadOnly,
    update_coll_Add,
    update_coll_Clear,
    update_coll_Copy,
    update_coll_Insert,
    update_coll_RemoveAt
};

HRESULT UpdateCollection_create( LPVOID *ppObj )
{
    struct update_collection *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IUpdateCollection_iface.lpVtbl = &update_coll_vtbl;
    impl->refs = 1;
    *ppObj = &impl->IUpdateCollection_iface;
    return S_OK;
}

/* ---- IStringCollection ---- */

struct string_collection
{
    IStringCollection IStringCollection_iface;
    LONG refs;
    BSTR *items;
    LONG count;
    LONG capacity;
};

static inline struct string_collection *impl_from_IStringCollection( IStringCollection *iface )
{
    return CONTAINING_RECORD(iface, struct string_collection, IStringCollection_iface);
}

static HRESULT WINAPI string_coll_QueryInterface( IStringCollection *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IStringCollection) ||
        IsEqualGUID(riid, &IID_IDispatch) ||
        IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IStringCollection_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI string_coll_AddRef( IStringCollection *iface )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    return InterlockedIncrement(&impl->refs);
}

static ULONG WINAPI string_coll_Release( IStringCollection *iface )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        LONG i;
        for (i = 0; i < impl->count; i++)
            SysFreeString(impl->items[i]);
        HeapFree(GetProcessHeap(), 0, impl->items);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}

static HRESULT WINAPI string_coll_GetTypeInfoCount( IStringCollection *iface, UINT *pctinfo ) { return E_NOTIMPL; }
static HRESULT WINAPI string_coll_GetTypeInfo( IStringCollection *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo ) { return E_NOTIMPL; }
static HRESULT WINAPI string_coll_GetIDsOfNames( IStringCollection *iface, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId ) { return E_NOTIMPL; }
static HRESULT WINAPI string_coll_Invoke( IStringCollection *iface, DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr ) { return E_NOTIMPL; }

static HRESULT WINAPI string_coll_get_Item( IStringCollection *iface, LONG index, BSTR *retval )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    if (!retval) return E_POINTER;
    *retval = NULL;
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    *retval = SysAllocString(impl->items[index] ? impl->items[index] : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI string_coll_put_Item( IStringCollection *iface, LONG index, BSTR value )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    BSTR copy;
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    copy = SysAllocString(value ? value : L"");
    if (!copy) return E_OUTOFMEMORY;
    SysFreeString(impl->items[index]);
    impl->items[index] = copy;
    return S_OK;
}

static HRESULT WINAPI string_coll_get__NewEnum( IStringCollection *iface, IUnknown **retval )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    VARIANT *vars = NULL;
    LONG i;
    HRESULT hr;

    if (!retval) return E_POINTER;
    if (impl->count > 0)
    {
        vars = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, impl->count * sizeof(VARIANT));
        if (!vars) return E_OUTOFMEMORY;
        for (i = 0; i < impl->count; i++)
        {
            V_VT(&vars[i]) = VT_BSTR;
            V_BSTR(&vars[i]) = SysAllocString(impl->items[i] ? impl->items[i] : L"");
        }
    }
    hr = variant_enum_create(vars, impl->count, 0, retval);
    for (i = 0; i < impl->count; i++)
        VariantClear(&vars[i]);
    HeapFree(GetProcessHeap(), 0, vars);
    return hr;
}

static HRESULT WINAPI string_coll_get_Count( IStringCollection *iface, LONG *retval )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    if (!retval) return E_POINTER;
    *retval = impl->count;
    return S_OK;
}

static HRESULT WINAPI string_coll_get_ReadOnly( IStringCollection *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static HRESULT string_coll_reserve( struct string_collection *impl, LONG needed )
{
    LONG new_cap;
    BSTR *new_items;
    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    if (new_cap < needed) new_cap = needed;
    new_items = impl->items
        ? HeapReAlloc(GetProcessHeap(), 0, impl->items, new_cap * sizeof(BSTR))
        : HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(BSTR));
    if (!new_items) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI string_coll_Add( IStringCollection *iface, BSTR value, LONG *retval )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    BSTR copy;
    HRESULT hr;

    hr = string_coll_reserve(impl, impl->count + 1);
    if (FAILED(hr)) return hr;
    copy = SysAllocString(value ? value : L"");
    if (!copy) return E_OUTOFMEMORY;
    impl->items[impl->count] = copy;
    if (retval) *retval = impl->count;
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI string_coll_Clear( IStringCollection *iface )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    LONG i;
    for (i = 0; i < impl->count; i++)
        SysFreeString(impl->items[i]);
    impl->count = 0;
    return S_OK;
}

static HRESULT WINAPI string_coll_Copy( IStringCollection *iface, IStringCollection **retval )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    IStringCollection *copy = NULL;
    LONG i;
    HRESULT hr;

    if (!retval) return E_POINTER;
    *retval = NULL;
    hr = StringCollection_create((LPVOID *)&copy);
    if (FAILED(hr)) return hr;
    for (i = 0; i < impl->count; i++)
    {
        hr = IStringCollection_Add(copy, impl->items[i], NULL);
        if (FAILED(hr))
        {
            IStringCollection_Release(copy);
            return hr;
        }
    }
    *retval = copy;
    return S_OK;
}

static HRESULT WINAPI string_coll_Insert( IStringCollection *iface, LONG index, BSTR value )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    BSTR copy;
    HRESULT hr;

    if (index < 0 || index > impl->count) return E_INVALIDARG;
    hr = string_coll_reserve(impl, impl->count + 1);
    if (FAILED(hr)) return hr;
    copy = SysAllocString(value ? value : L"");
    if (!copy) return E_OUTOFMEMORY;
    if (index < impl->count)
        memmove(&impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(BSTR));
    impl->items[index] = copy;
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI string_coll_RemoveAt( IStringCollection *iface, LONG index )
{
    struct string_collection *impl = impl_from_IStringCollection(iface);
    if (index < 0 || index >= impl->count) return E_INVALIDARG;
    SysFreeString(impl->items[index]);
    if (index + 1 < impl->count)
        memmove(&impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(BSTR));
    impl->count--;
    return S_OK;
}

static const struct IStringCollectionVtbl string_coll_vtbl =
{
    string_coll_QueryInterface,
    string_coll_AddRef,
    string_coll_Release,
    string_coll_GetTypeInfoCount,
    string_coll_GetTypeInfo,
    string_coll_GetIDsOfNames,
    string_coll_Invoke,
    string_coll_get_Item,
    string_coll_put_Item,
    string_coll_get__NewEnum,
    string_coll_get_Count,
    string_coll_get_ReadOnly,
    string_coll_Add,
    string_coll_Clear,
    string_coll_Copy,
    string_coll_Insert,
    string_coll_RemoveAt
};

HRESULT StringCollection_create( LPVOID *ppObj )
{
    struct string_collection *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IStringCollection_iface.lpVtbl = &string_coll_vtbl;
    impl->refs = 1;
    *ppObj = &impl->IStringCollection_iface;
    return S_OK;
}

/* ---- Empty Read-Only Collections (Category, Exception, History, Service) ---- */

#define DEFINE_EMPTY_COLLECTION(name, iface_type, item_type, ctor_name) \
struct name { iface_type iface; LONG refs; }; \
static inline struct name *impl_from_##name( iface_type *i ) { return CONTAINING_RECORD(i, struct name, iface); } \
static HRESULT WINAPI name##_QI( iface_type *i, REFIID riid, void **ppv ) \
{ \
    if (!ppv) return E_POINTER; \
    if (IsEqualGUID(riid, &IID_##iface_type) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown)) \
    { *ppv = i; IUnknown_AddRef((IUnknown *)i); return S_OK; } \
    *ppv = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI name##_AddRef( iface_type *i ) { return InterlockedIncrement(&impl_from_##name(i)->refs); } \
static ULONG WINAPI name##_Release( iface_type *i ) \
{ \
    struct name *impl = impl_from_##name(i); \
    LONG refs = InterlockedDecrement(&impl->refs); \
    if (!refs) HeapFree(GetProcessHeap(), 0, impl); \
    return refs; \
} \
static HRESULT WINAPI name##_GetTypeInfoCount( iface_type *i, UINT *p ) { return E_NOTIMPL; } \
static HRESULT WINAPI name##_GetTypeInfo( iface_type *i, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; } \
static HRESULT WINAPI name##_GetIDsOfNames( iface_type *i, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; } \
static HRESULT WINAPI name##_Invoke( iface_type *i, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; } \
static HRESULT WINAPI name##_get_Item( iface_type *i, LONG index, item_type **retval ) \
{ if (retval) *retval = NULL; return E_INVALIDARG; } \
static HRESULT WINAPI name##_get__NewEnum( iface_type *i, IUnknown **retval ) \
{ return variant_enum_create(NULL, 0, 0, retval); } \
static HRESULT WINAPI name##_get_Count( iface_type *i, LONG *retval ) \
{ if (!retval) return E_POINTER; *retval = 0; return S_OK; } \
static const struct iface_type##Vtbl name##_vtbl = \
{ \
    name##_QI, name##_AddRef, name##_Release, \
    name##_GetTypeInfoCount, name##_GetTypeInfo, name##_GetIDsOfNames, name##_Invoke, \
    name##_get_Item, name##_get__NewEnum, name##_get_Count \
}; \
HRESULT ctor_name( LPVOID *ppObj ) \
{ \
    struct name *impl; \
    if (!ppObj) return E_POINTER; \
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl)); \
    if (!impl) return E_OUTOFMEMORY; \
    impl->iface.lpVtbl = &name##_vtbl; \
    impl->refs = 1; \
    *ppObj = &impl->iface; \
    return S_OK; \
}

DEFINE_EMPTY_COLLECTION(category_coll, ICategoryCollection, ICategory, CategoryCollection_create)
DEFINE_EMPTY_COLLECTION(exception_coll, IUpdateExceptionCollection, IUpdateException, UpdateExceptionCollection_create)
DEFINE_EMPTY_COLLECTION(history_coll, IUpdateHistoryEntryCollection, IUpdateHistoryEntry, UpdateHistoryEntryCollection_create)
DEFINE_EMPTY_COLLECTION(service_coll, IUpdateServiceCollection, IUpdateService, UpdateServiceCollection_create)

/* ---- IWebProxy ---- */

struct web_proxy
{
    IWebProxy IWebProxy_iface;
    LONG refs;
    BSTR address;
    BSTR username;
    IStringCollection *bypass_list;
    VARIANT_BOOL bypass_local;
    VARIANT_BOOL auto_detect;
};

static inline struct web_proxy *impl_from_IWebProxy( IWebProxy *iface )
{
    return CONTAINING_RECORD(iface, struct web_proxy, IWebProxy_iface);
}

static HRESULT WINAPI web_proxy_QueryInterface( IWebProxy *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IWebProxy) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IWebProxy_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI web_proxy_AddRef( IWebProxy *iface )
{
    return InterlockedIncrement(&impl_from_IWebProxy(iface)->refs);
}

static ULONG WINAPI web_proxy_Release( IWebProxy *iface )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        SysFreeString(impl->address);
        SysFreeString(impl->username);
        if (impl->bypass_list) IStringCollection_Release(impl->bypass_list);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}

static HRESULT WINAPI web_proxy_GetTypeInfoCount( IWebProxy *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI web_proxy_GetTypeInfo( IWebProxy *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI web_proxy_GetIDsOfNames( IWebProxy *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI web_proxy_Invoke( IWebProxy *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI web_proxy_get_Address( IWebProxy *iface, BSTR *retval )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(impl->address ? impl->address : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI web_proxy_put_Address( IWebProxy *iface, BSTR value )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(impl->address);
    impl->address = copy;
    return S_OK;
}

static HRESULT WINAPI web_proxy_get_BypassList( IWebProxy *iface, IStringCollection **retval )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    if (!retval) return E_POINTER;
    if (!impl->bypass_list)
    {
        HRESULT hr = StringCollection_create((LPVOID *)&impl->bypass_list);
        if (FAILED(hr)) return hr;
    }
    *retval = impl->bypass_list;
    IStringCollection_AddRef(*retval);
    return S_OK;
}

static HRESULT WINAPI web_proxy_put_BypassList( IWebProxy *iface, IStringCollection *value )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    if (value) IStringCollection_AddRef(value);
    if (impl->bypass_list) IStringCollection_Release(impl->bypass_list);
    impl->bypass_list = value;
    return S_OK;
}

static HRESULT WINAPI web_proxy_get_BypassProxyOnLocal( IWebProxy *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IWebProxy(iface)->bypass_local;
    return S_OK;
}

static HRESULT WINAPI web_proxy_put_BypassProxyOnLocal( IWebProxy *iface, VARIANT_BOOL value )
{
    impl_from_IWebProxy(iface)->bypass_local = value;
    return S_OK;
}

static HRESULT WINAPI web_proxy_get_ReadOnly( IWebProxy *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static HRESULT WINAPI web_proxy_get_UserName( IWebProxy *iface, BSTR *retval )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(impl->username ? impl->username : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI web_proxy_put_UserName( IWebProxy *iface, BSTR value )
{
    struct web_proxy *impl = impl_from_IWebProxy(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(impl->username);
    impl->username = copy;
    return S_OK;
}

static HRESULT WINAPI web_proxy_SetPassword( IWebProxy *iface, BSTR value )
{
    return S_OK;
}

static HRESULT WINAPI web_proxy_PromptForCredentials( IWebProxy *iface, IUnknown *parentWindow, BSTR title )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI web_proxy_PromptForCredentialsFromHwnd( IWebProxy *iface, HWND parentWindow, BSTR title )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI web_proxy_get_AutoDetect( IWebProxy *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IWebProxy(iface)->auto_detect;
    return S_OK;
}

static HRESULT WINAPI web_proxy_put_AutoDetect( IWebProxy *iface, VARIANT_BOOL value )
{
    impl_from_IWebProxy(iface)->auto_detect = value;
    return S_OK;
}

static const struct IWebProxyVtbl web_proxy_vtbl =
{
    web_proxy_QueryInterface,
    web_proxy_AddRef,
    web_proxy_Release,
    web_proxy_GetTypeInfoCount,
    web_proxy_GetTypeInfo,
    web_proxy_GetIDsOfNames,
    web_proxy_Invoke,
    web_proxy_get_Address,
    web_proxy_put_Address,
    web_proxy_get_BypassList,
    web_proxy_put_BypassList,
    web_proxy_get_BypassProxyOnLocal,
    web_proxy_put_BypassProxyOnLocal,
    web_proxy_get_ReadOnly,
    web_proxy_get_UserName,
    web_proxy_put_UserName,
    web_proxy_SetPassword,
    web_proxy_PromptForCredentials,
    web_proxy_PromptForCredentialsFromHwnd,
    web_proxy_get_AutoDetect,
    web_proxy_put_AutoDetect
};

HRESULT WebProxy_create( LPVOID *ppObj )
{
    struct web_proxy *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IWebProxy_iface.lpVtbl = &web_proxy_vtbl;
    impl->refs = 1;
    impl->auto_detect = VARIANT_TRUE;
    *ppObj = &impl->IWebProxy_iface;
    return S_OK;
}

/* ---- IWindowsUpdateAgentInfo ---- */

struct wua_info
{
    IWindowsUpdateAgentInfo IWindowsUpdateAgentInfo_iface;
    LONG refs;
};

static inline struct wua_info *impl_from_IWindowsUpdateAgentInfo( IWindowsUpdateAgentInfo *iface )
{
    return CONTAINING_RECORD(iface, struct wua_info, IWindowsUpdateAgentInfo_iface);
}

static HRESULT WINAPI wua_info_QueryInterface( IWindowsUpdateAgentInfo *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IWindowsUpdateAgentInfo) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IWindowsUpdateAgentInfo_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wua_info_AddRef( IWindowsUpdateAgentInfo *iface )
{
    return InterlockedIncrement(&impl_from_IWindowsUpdateAgentInfo(iface)->refs);
}

static ULONG WINAPI wua_info_Release( IWindowsUpdateAgentInfo *iface )
{
    struct wua_info *impl = impl_from_IWindowsUpdateAgentInfo(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}

static HRESULT WINAPI wua_info_GetTypeInfoCount( IWindowsUpdateAgentInfo *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI wua_info_GetTypeInfo( IWindowsUpdateAgentInfo *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI wua_info_GetIDsOfNames( IWindowsUpdateAgentInfo *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI wua_info_Invoke( IWindowsUpdateAgentInfo *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI wua_info_GetInfo( IWindowsUpdateAgentInfo *iface, VARIANT varInfoIdentifier, VARIANT *retval )
{
    if (!retval) return E_POINTER;
    VariantInit(retval);

    if (V_VT(&varInfoIdentifier) != VT_BSTR || !V_BSTR(&varInfoIdentifier))
        return E_INVALIDARG;

    if (!_wcsicmp(V_BSTR(&varInfoIdentifier), L"ApiMajorVersion"))
    {
        V_VT(retval) = VT_I4;
        V_I4(retval) = 2;
        return S_OK;
    }
    if (!_wcsicmp(V_BSTR(&varInfoIdentifier), L"ApiMinorVersion"))
    {
        V_VT(retval) = VT_I4;
        V_I4(retval) = 0;
        return S_OK;
    }
    if (!_wcsicmp(V_BSTR(&varInfoIdentifier), L"ProductVersionString"))
    {
        V_VT(retval) = VT_BSTR;
        V_BSTR(retval) = SysAllocString(L"10.0.22621.1");
        return V_BSTR(retval) ? S_OK : E_OUTOFMEMORY;
    }

    FIXME("unknown info identifier %s\n", debugstr_w(V_BSTR(&varInfoIdentifier)));
    return E_INVALIDARG;
}

static const struct IWindowsUpdateAgentInfoVtbl wua_info_vtbl =
{
    wua_info_QueryInterface,
    wua_info_AddRef,
    wua_info_Release,
    wua_info_GetTypeInfoCount,
    wua_info_GetTypeInfo,
    wua_info_GetIDsOfNames,
    wua_info_Invoke,
    wua_info_GetInfo
};

HRESULT WindowsUpdateAgentInfo_create( LPVOID *ppObj )
{
    struct wua_info *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IWindowsUpdateAgentInfo_iface.lpVtbl = &wua_info_vtbl;
    impl->refs = 1;
    *ppObj = &impl->IWindowsUpdateAgentInfo_iface;
    return S_OK;
}

/* ---- IUpdateServiceManager ---- */

struct update_service_manager
{
    IUpdateServiceManager IUpdateServiceManager_iface;
    LONG refs;
};

static inline struct update_service_manager *impl_from_IUpdateServiceManager( IUpdateServiceManager *iface )
{
    return CONTAINING_RECORD(iface, struct update_service_manager, IUpdateServiceManager_iface);
}

static HRESULT WINAPI svcmgr_QueryInterface( IUpdateServiceManager *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IUpdateServiceManager) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IUpdateServiceManager_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI svcmgr_AddRef( IUpdateServiceManager *iface )
{
    return InterlockedIncrement(&impl_from_IUpdateServiceManager(iface)->refs);
}

static ULONG WINAPI svcmgr_Release( IUpdateServiceManager *iface )
{
    struct update_service_manager *impl = impl_from_IUpdateServiceManager(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}

static HRESULT WINAPI svcmgr_GetTypeInfoCount( IUpdateServiceManager *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI svcmgr_GetTypeInfo( IUpdateServiceManager *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI svcmgr_GetIDsOfNames( IUpdateServiceManager *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI svcmgr_Invoke( IUpdateServiceManager *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI svcmgr_get_Services( IUpdateServiceManager *iface, IUpdateServiceCollection **retval )
{
    return UpdateServiceCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI svcmgr_AddService( IUpdateServiceManager *iface, BSTR serviceID, BSTR authCab, IUpdateService **retval )
{
    FIXME("(%p, %s, %s)\n", iface, debugstr_w(serviceID), debugstr_w(authCab));
    if (retval) *retval = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI svcmgr_RegisterServiceWithAU( IUpdateServiceManager *iface, BSTR serviceID )
{
    FIXME("(%p, %s)\n", iface, debugstr_w(serviceID));
    return S_OK;
}

static HRESULT WINAPI svcmgr_RemoveService( IUpdateServiceManager *iface, BSTR serviceID )
{
    FIXME("(%p, %s)\n", iface, debugstr_w(serviceID));
    return S_OK;
}

static HRESULT WINAPI svcmgr_UnregisterServiceWithAU( IUpdateServiceManager *iface, BSTR serviceID )
{
    FIXME("(%p, %s)\n", iface, debugstr_w(serviceID));
    return S_OK;
}

static HRESULT WINAPI svcmgr_AddScanPackageService( IUpdateServiceManager *iface, BSTR name, BSTR path, LONG flags, IUpdateService **retval )
{
    FIXME("(%p, %s, %s, %ld)\n", iface, debugstr_w(name), debugstr_w(path), flags);
    if (retval) *retval = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI svcmgr_SetOption( IUpdateServiceManager *iface, BSTR optionName, VARIANT optionValue )
{
    TRACE("(%p, %s)\n", iface, debugstr_w(optionName));
    return S_OK;
}

static const struct IUpdateServiceManagerVtbl svcmgr_vtbl =
{
    svcmgr_QueryInterface,
    svcmgr_AddRef,
    svcmgr_Release,
    svcmgr_GetTypeInfoCount,
    svcmgr_GetTypeInfo,
    svcmgr_GetIDsOfNames,
    svcmgr_Invoke,
    svcmgr_get_Services,
    svcmgr_AddService,
    svcmgr_RegisterServiceWithAU,
    svcmgr_RemoveService,
    svcmgr_UnregisterServiceWithAU,
    svcmgr_AddScanPackageService,
    svcmgr_SetOption
};

HRESULT UpdateServiceManager_create( LPVOID *ppObj )
{
    struct update_service_manager *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IUpdateServiceManager_iface.lpVtbl = &svcmgr_vtbl;
    impl->refs = 1;
    *ppObj = &impl->IUpdateServiceManager_iface;
    return S_OK;
}

/* ---- IInstallationAgent ---- */

struct installation_agent
{
    IInstallationAgent IInstallationAgent_iface;
    LONG refs;
};

static inline struct installation_agent *impl_from_IInstallationAgent( IInstallationAgent *iface )
{
    return CONTAINING_RECORD(iface, struct installation_agent, IInstallationAgent_iface);
}

static HRESULT WINAPI install_agent_QueryInterface( IInstallationAgent *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationAgent) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationAgent_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI install_agent_AddRef( IInstallationAgent *iface )
{
    return InterlockedIncrement(&impl_from_IInstallationAgent(iface)->refs);
}

static ULONG WINAPI install_agent_Release( IInstallationAgent *iface )
{
    struct installation_agent *impl = impl_from_IInstallationAgent(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}

static HRESULT WINAPI install_agent_GetTypeInfoCount( IInstallationAgent *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI install_agent_GetTypeInfo( IInstallationAgent *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI install_agent_GetIDsOfNames( IInstallationAgent *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI install_agent_Invoke( IInstallationAgent *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI install_agent_RecordInstallationResult( IInstallationAgent *iface,
        BSTR cookie, LONG errorCode, IStringCollection *extendedReportingData )
{
    TRACE("(%p, %s, %ld, %p)\n", iface, debugstr_w(cookie), errorCode, extendedReportingData);
    return S_OK;
}

static const struct IInstallationAgentVtbl install_agent_vtbl =
{
    install_agent_QueryInterface,
    install_agent_AddRef,
    install_agent_Release,
    install_agent_GetTypeInfoCount,
    install_agent_GetTypeInfo,
    install_agent_GetIDsOfNames,
    install_agent_Invoke,
    install_agent_RecordInstallationResult
};

HRESULT InstallationAgent_create( LPVOID *ppObj )
{
    struct installation_agent *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IInstallationAgent_iface.lpVtbl = &install_agent_vtbl;
    impl->refs = 1;
    *ppObj = &impl->IInstallationAgent_iface;
    return S_OK;
}
