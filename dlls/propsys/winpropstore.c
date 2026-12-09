/*
 * Window property store implementation (SHGetPropertyStoreForWindow)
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "objbase.h"
#include "propsys.h"
#include "propkey.h"
#include "propvarutil.h"
#include "wine/debug.h"

#include "propsys_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(propsys);

#define WINPROPSTORE_NULL_SENTINEL ((HANDLE)(ULONG_PTR)0xf0000000)

struct window_prop_store
{
    IPropertyStore IPropertyStore_iface;
    LONG ref;
    HWND hwnd;
    CRITICAL_SECTION lock;
    IUnknown *ftm;
    PROPERTYKEY *cached_keys;
    DWORD cached_count;
    BOOL cache_valid;
};

static inline struct window_prop_store *impl_from_IPropertyStore(IPropertyStore *iface)
{
    return CONTAINING_RECORD(iface, struct window_prop_store, IPropertyStore_iface);
}

static void winpropstore_invalidate_cache(struct window_prop_store *store)
{
    free(store->cached_keys);
    store->cached_keys = NULL;
    store->cached_count = 0;
    store->cache_valid = FALSE;
}

static HRESULT WINAPI winpropstore_QueryInterface(IPropertyStore *iface, REFIID riid, void **ppv)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPropertyStore))
    {
        *ppv = &store->IPropertyStore_iface;
        IPropertyStore_AddRef(iface);
        return S_OK;
    }

    if (IsEqualIID(riid, &IID_IMarshal))
    {
        EnterCriticalSection(&store->lock);
        if (!store->ftm)
            CoCreateFreeThreadedMarshaler((IUnknown *)&store->IPropertyStore_iface, &store->ftm);
        LeaveCriticalSection(&store->lock);

        if (store->ftm)
            return IUnknown_QueryInterface(store->ftm, riid, ppv);
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI winpropstore_AddRef(IPropertyStore *iface)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    ULONG ref = InterlockedIncrement(&store->ref);

    TRACE("(%p) refcount=%lu\n", iface, ref);
    return ref;
}

static ULONG WINAPI winpropstore_Release(IPropertyStore *iface)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    ULONG ref = InterlockedDecrement(&store->ref);

    TRACE("(%p) refcount=%lu\n", iface, ref);

    if (!ref)
    {
        if (store->ftm)
            IUnknown_Release(store->ftm);
        winpropstore_invalidate_cache(store);
        store->lock.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&store->lock);
        free(store);
    }
    return ref;
}

struct enum_props_ctx
{
    PROPERTYKEY *keys;
    DWORD count;
    DWORD cap;
    HRESULT hr;
};

static BOOL CALLBACK enum_window_props_cb(HWND hwnd, LPWSTR lpszString, HANDLE hData, ULONG_PTR dwData)
{
    struct enum_props_ctx *ctx = (struct enum_props_ctx *)dwData;
    PROPERTYKEY pkey;

    if (IS_INTRESOURCE(lpszString))
        return TRUE;

    if (SUCCEEDED(PSPropertyKeyFromString(lpszString, &pkey)))
    {
        if (ctx->count == ctx->cap)
        {
            DWORD new_cap;
            PROPERTYKEY *new_keys;
            if (ctx->cap > ((DWORD)-1) / 2 / sizeof(PROPERTYKEY))
            {
                ctx->hr = E_OUTOFMEMORY;
                return FALSE;
            }
            new_cap = ctx->cap ? ctx->cap * 2 : 8;
            new_keys = realloc(ctx->keys, new_cap * sizeof(PROPERTYKEY));
            if (!new_keys)
            {
                ctx->hr = E_OUTOFMEMORY;
                return FALSE;
            }
            ctx->keys = new_keys;
            ctx->cap = new_cap;
        }
        ctx->keys[ctx->count++] = pkey;
    }
    return TRUE;
}

static HRESULT winpropstore_ensure_cache(struct window_prop_store *store)
{
    struct enum_props_ctx ctx = {0};
    int ret;

    if (store->cache_valid)
        return S_OK;

    ctx.hr = S_OK;
    ret = EnumPropsExW(store->hwnd, enum_window_props_cb, (LPARAM)&ctx);
    if (FAILED(ctx.hr))
    {
        free(ctx.keys);
        return ctx.hr;
    }

    if (ret == -1)
    {
        free(ctx.keys);
        if (!IsWindow(store->hwnd))
            return E_FAIL;
        store->cached_keys = NULL;
        store->cached_count = 0;
        store->cache_valid = TRUE;
        return S_OK;
    }

    store->cached_keys = ctx.keys;
    store->cached_count = ctx.count;
    store->cache_valid = TRUE;
    return S_OK;
}

static HRESULT WINAPI winpropstore_GetCount(IPropertyStore *iface, DWORD *cProps)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, cProps);

    if (!cProps)
        return E_POINTER;
    *cProps = 0;

    EnterCriticalSection(&store->lock);
    hr = winpropstore_ensure_cache(store);
    if (SUCCEEDED(hr))
        *cProps = store->cached_count;
    LeaveCriticalSection(&store->lock);

    return hr;
}

static HRESULT WINAPI winpropstore_GetAt(IPropertyStore *iface, DWORD iProp, PROPERTYKEY *pkey)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", iface, iProp, pkey);

    if (!pkey)
        return E_POINTER;
    *pkey = PKEY_Null;

    EnterCriticalSection(&store->lock);
    hr = winpropstore_ensure_cache(store);
    if (SUCCEEDED(hr))
    {
        if (iProp >= store->cached_count)
            hr = E_INVALIDARG;
        else
            *pkey = store->cached_keys[iProp];
    }
    LeaveCriticalSection(&store->lock);

    return hr;
}

static HRESULT WINAPI winpropstore_GetValue(IPropertyStore *iface, REFPROPERTYKEY key, PROPVARIANT *pv)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    WCHAR key_buf[PKEYSTR_MAX];
    WCHAR val_buf[MAX_PATH];
    HANDLE h;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_propkey(key), pv);

    if (!pv)
        return E_POINTER;
    PropVariantInit(pv);

    if (!key)
        return E_POINTER;

    hr = PSStringFromPropertyKey(key, key_buf, ARRAY_SIZE(key_buf));
    if (FAILED(hr))
        return hr;

    h = GetPropW(store->hwnd, key_buf);
    if (!h)
        return S_OK;

    if (h == WINPROPSTORE_NULL_SENTINEL)
    {
        pv->vt = VT_NULL;
        return S_OK;
    }

    if ((ULONG_PTR)h >= 1 && (ULONG_PTR)h <= 0xffff &&
        GlobalGetAtomNameW((ATOM)(ULONG_PTR)h, val_buf, ARRAY_SIZE(val_buf)) != 0)
    {
        IPropertyDescription *desc = NULL;
        PROPDESC_TYPE_FLAGS type_flags = PDTF_DEFAULT;

        if (SUCCEEDED(propsys_get_property_description_by_key(key, &desc)))
        {
            IPropertyDescription_GetTypeFlags(desc, PDTF_MULTIPLEVALUES, &type_flags);
            IPropertyDescription_Release(desc);
        }

        if (type_flags & PDTF_MULTIPLEVALUES)
            hr = InitPropVariantFromStringAsVector(val_buf, pv);
        else
        {
            SIZE_T cb = (wcslen(val_buf) + 1) * sizeof(WCHAR);
            pv->pwszVal = CoTaskMemAlloc(cb);
            if (!pv->pwszVal)
                return E_OUTOFMEMORY;
            memcpy(pv->pwszVal, val_buf, cb);
            pv->vt = VT_LPWSTR;
            hr = S_OK;
        }

        if (SUCCEEDED(hr))
            hr = PSCoerceToCanonicalValue(key, pv);
        return hr;
    }

    return S_OK;
}

static HRESULT WINAPI winpropstore_SetValue(IPropertyStore *iface, REFPROPERTYKEY key, REFPROPVARIANT propvar)
{
    struct window_prop_store *store = impl_from_IPropertyStore(iface);
    WCHAR key_buf[PKEYSTR_MAX];
    WCHAR val_buf[MAX_PATH];
    HANDLE old;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_propkey(key), propvar);

    if (!key || !propvar)
        return E_POINTER;

    hr = PSStringFromPropertyKey(key, key_buf, ARRAY_SIZE(key_buf));
    if (FAILED(hr))
        return hr;

    /* Validate stringification before touching any existing window property */
    hr = PropVariantToString(propvar, val_buf, ARRAY_SIZE(val_buf));
    if (FAILED(hr))
        return hr;

    EnterCriticalSection(&store->lock);

    old = RemovePropW(store->hwnd, key_buf);
    if ((ULONG_PTR)old >= 1 && (ULONG_PTR)old <= 0xffff)
        GlobalDeleteAtom((ATOM)(ULONG_PTR)old);

    if (propvar->vt == VT_EMPTY)
    {
        hr = S_OK;
    }
    else if (propvar->vt == VT_NULL)
    {
        if (!SetPropW(store->hwnd, key_buf, WINPROPSTORE_NULL_SENTINEL))
        {
            DWORD err = GetLastError();
            hr = err ? HRESULT_FROM_WIN32(err) : E_FAIL;
        }
        else
            hr = S_OK;
    }
    else
    {
        ATOM atom = GlobalAddAtomW(val_buf);
        if (!atom)
        {
            DWORD err = GetLastError();
            hr = err ? HRESULT_FROM_WIN32(err) : E_FAIL;
        }
        else if (!SetPropW(store->hwnd, key_buf, (HANDLE)(ULONG_PTR)atom))
        {
            DWORD err = GetLastError();
            GlobalDeleteAtom(atom);
            hr = err ? HRESULT_FROM_WIN32(err) : E_FAIL;
        }
        else
            hr = S_OK;
    }

    winpropstore_invalidate_cache(store);
    LeaveCriticalSection(&store->lock);

    return hr;
}

static HRESULT WINAPI winpropstore_Commit(IPropertyStore *iface)
{
    TRACE("(%p)\n", iface);
    return S_OK;
}

static const IPropertyStoreVtbl winpropstore_vtbl =
{
    winpropstore_QueryInterface,
    winpropstore_AddRef,
    winpropstore_Release,
    winpropstore_GetCount,
    winpropstore_GetAt,
    winpropstore_GetValue,
    winpropstore_SetValue,
    winpropstore_Commit
};

HRESULT WINAPI SHGetPropertyStoreForWindow(HWND hwnd, REFIID riid, void **ppv)
{
    struct window_prop_store *store;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(riid), ppv);

    if (!hwnd)
        return E_INVALIDARG;

    if (!ppv)
        return E_POINTER;

    store = calloc(1, sizeof(*store));
    if (!store)
        return E_OUTOFMEMORY;

    store->IPropertyStore_iface.lpVtbl = &winpropstore_vtbl;
    store->ref = 1;
    store->hwnd = hwnd;
    InitializeCriticalSectionEx(&store->lock, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    store->lock.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": window_prop_store.lock");

    hr = IPropertyStore_QueryInterface(&store->IPropertyStore_iface, riid, ppv);
    IPropertyStore_Release(&store->IPropertyStore_iface);
    return hr;
}
