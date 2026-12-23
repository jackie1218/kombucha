/*
 * Delivery Optimization IDOManager and IEnumUnknown implementation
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

#include "dosvc_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dosvc);

struct do_enum_downloads
{
    IEnumUnknown IEnumUnknown_iface;
    LONG refs;
    IUnknown **items;
    ULONG count;
    ULONG index;
};

static inline struct do_enum_downloads *impl_from_IEnumUnknown(IEnumUnknown *iface)
{
    return CONTAINING_RECORD(iface, struct do_enum_downloads, IEnumUnknown_iface);
}

static HRESULT WINAPI do_enum_QueryInterface(IEnumUnknown *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IEnumUnknown))
    {
        *ppv = iface;
        IEnumUnknown_AddRef(iface);
        return S_OK;
    }

    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI do_enum_AddRef(IEnumUnknown *iface)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);
    return InterlockedIncrement(&impl->refs);
}

static ULONG WINAPI do_enum_Release(IEnumUnknown *iface)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);
    LONG refs = InterlockedDecrement(&impl->refs);

    if (!refs)
    {
        ULONG i;
        for (i = 0; i < impl->count; i++)
            IUnknown_Release(impl->items[i]);
        HeapFree(GetProcessHeap(), 0, impl->items);
        HeapFree(GetProcessHeap(), 0, impl);
        InterlockedDecrement(&dosvc_module_ref);
    }
    return refs;
}

static HRESULT WINAPI do_enum_Next(IEnumUnknown *iface, ULONG celt, IUnknown **rgelt, ULONG *fetched)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);
    ULONG i = 0;

    if (!rgelt) return E_POINTER;
    if (celt > 1 && !fetched) return E_INVALIDARG;

    while (i < celt && impl->index < impl->count)
    {
        rgelt[i] = impl->items[impl->index++];
        IUnknown_AddRef(rgelt[i]);
        i++;
    }

    if (fetched)
        *fetched = i;

    return (i == celt) ? S_OK : S_FALSE;
}

static HRESULT WINAPI do_enum_Skip(IEnumUnknown *iface, ULONG celt)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);

    if (impl->index + celt > impl->count)
    {
        impl->index = impl->count;
        return S_FALSE;
    }

    impl->index += celt;
    return S_OK;
}

static HRESULT WINAPI do_enum_Reset(IEnumUnknown *iface)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);
    impl->index = 0;
    return S_OK;
}

static HRESULT do_enum_create_from_array(IUnknown **items, ULONG count, ULONG index, IEnumUnknown **out);

static HRESULT WINAPI do_enum_Clone(IEnumUnknown *iface, IEnumUnknown **ppenum)
{
    struct do_enum_downloads *impl = impl_from_IEnumUnknown(iface);

    if (!ppenum) return E_POINTER;
    return do_enum_create_from_array(impl->items, impl->count, impl->index, ppenum);
}

static const IEnumUnknownVtbl do_enum_vtbl =
{
    do_enum_QueryInterface,
    do_enum_AddRef,
    do_enum_Release,
    do_enum_Next,
    do_enum_Skip,
    do_enum_Reset,
    do_enum_Clone
};

static HRESULT do_enum_create_from_array(IUnknown **items, ULONG count, ULONG index, IEnumUnknown **out)
{
    struct do_enum_downloads *impl;
    ULONG i;

    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;

    if (count)
    {
        impl->items = HeapAlloc(GetProcessHeap(), 0, count * sizeof(IUnknown *));
        if (!impl->items)
        {
            HeapFree(GetProcessHeap(), 0, impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            IUnknown_AddRef(impl->items[i]);
        }
    }

    impl->IEnumUnknown_iface.lpVtbl = &do_enum_vtbl;
    impl->refs = 1;
    impl->count = count;
    impl->index = index;
    InterlockedIncrement(&dosvc_module_ref);

    *out = &impl->IEnumUnknown_iface;
    return S_OK;
}

static inline struct do_manager *impl_from_IDOManager(IDOManager *iface)
{
    return CONTAINING_RECORD(iface, struct do_manager, IDOManager_iface);
}

static HRESULT WINAPI do_manager_QueryInterface(IDOManager *iface, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IDOManager))
    {
        *ppv = iface;
        IDOManager_AddRef(iface);
        return S_OK;
    }

    FIXME("interface %s not implemented\n", debugstr_guid(riid));
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI do_manager_AddRef(IDOManager *iface)
{
    return 2;
}

static ULONG WINAPI do_manager_Release(IDOManager *iface)
{
    return 1;
}

static HRESULT WINAPI do_manager_CreateDownload(IDOManager *iface, IDODownload **download)
{
    struct do_manager *mgr = impl_from_IDOManager(iface);

    TRACE("(%p, %p)\n", iface, download);

    if (!download) return E_POINTER;
    *download = NULL;

    return do_download_create(mgr, download);
}

static HRESULT WINAPI do_manager_EnumDownloads(IDOManager *iface,
        const DO_DOWNLOAD_ENUM_CATEGORY *category, IEnumUnknown **ppEnum)
{
    struct do_manager *mgr = impl_from_IDOManager(iface);
    struct list *cursor;
    IUnknown **items = NULL;
    ULONG capacity = 0, count = 0;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, category, ppEnum);

    if (!ppEnum) return E_POINTER;
    *ppEnum = NULL;

    if (category)
    {
        if (!category->Value)
            return E_INVALIDARG;

        switch (category->Property)
        {
        case DODownloadProperty_Id:
        case DODownloadProperty_Uri:
        case DODownloadProperty_ContentId:
        case DODownloadProperty_DisplayName:
        case DODownloadProperty_LocalPath:
            break;
        default:
            return E_INVALIDARG;
        }
    }

    EnterCriticalSection(&mgr->cs);

    LIST_FOR_EACH(cursor, &mgr->downloads)
    {
        struct do_download *dl = do_download_from_entry(cursor);
        IDODownload *dl_iface;

        if (!do_download_try_addref(dl))
            continue;

        if (category && !do_download_matches_category(dl, category))
        {
            IDODownload_Release(do_download_iface(dl));
            continue;
        }

        if (count == capacity)
        {
            ULONG new_cap = capacity ? capacity * 2 : 8;
            IUnknown **new_items = items
                ? HeapReAlloc(GetProcessHeap(), 0, items, new_cap * sizeof(IUnknown *))
                : HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(IUnknown *));
            if (!new_items)
            {
                ULONG i;
                IDODownload_Release(do_download_iface(dl));
                for (i = 0; i < count; i++)
                    IUnknown_Release(items[i]);
                HeapFree(GetProcessHeap(), 0, items);
                LeaveCriticalSection(&mgr->cs);
                return E_OUTOFMEMORY;
            }
            items = new_items;
            capacity = new_cap;
        }

        dl_iface = do_download_iface(dl);
        items[count++] = (IUnknown *)dl_iface;
    }

    LeaveCriticalSection(&mgr->cs);

    hr = do_enum_create_from_array(items, count, 0, ppEnum);

    while (count--)
        IUnknown_Release(items[count]);
    HeapFree(GetProcessHeap(), 0, items);

    return hr;
}

static const IDOManagerVtbl do_manager_vtbl =
{
    do_manager_QueryInterface,
    do_manager_AddRef,
    do_manager_Release,
    do_manager_CreateDownload,
    do_manager_EnumDownloads
};

struct do_manager global_do_manager =
{
    { &do_manager_vtbl }
};

void do_manager_shutdown_downloads(struct do_manager *mgr)
{
    struct list *cursor, *next;
    IDODownload **to_pause = NULL;
    ULONG count = 0, capacity = 0, i;

    EnterCriticalSection(&mgr->cs);
    LIST_FOR_EACH_SAFE(cursor, next, &mgr->downloads)
    {
        struct do_download *dl = do_download_from_entry(cursor);
        IDODownload *dl_iface = do_download_iface(dl);

        if (!do_download_try_addref(dl))
            continue;

        if (count == capacity)
        {
            ULONG new_cap = capacity ? capacity * 2 : 8;
            IDODownload **new_arr = to_pause
                ? HeapReAlloc(GetProcessHeap(), 0, to_pause, new_cap * sizeof(IDODownload *))
                : HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(IDODownload *));
            if (new_arr)
            {
                to_pause = new_arr;
                capacity = new_cap;
            }
        }
        if (count < capacity)
            to_pause[count++] = dl_iface;
        else
            IDODownload_Release(dl_iface);
    }
    LeaveCriticalSection(&mgr->cs);

    for (i = 0; i < count; i++)
    {
        do_download_pause_for_shutdown(to_pause[i]);
        IDODownload_Release(to_pause[i]);
    }
    HeapFree(GetProcessHeap(), 0, to_pause);
}
