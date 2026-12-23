/*
 * Copyright 2024-2026 Zhiyi Zhang for CodeWeavers
 * Copyright 2026 Wine Contributors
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

#include <stdlib.h>
#include <string.h>
#include "private.h"
#include "iertutil_classes.h"

extern HRESULT WINAPI PrivateCoInternetCombineIUri(IUri *pBaseUri, IUri *pRelativeUri,
                                                   DWORD dwCombineFlags, IUri **ppCombinedUri,
                                                   DWORD_PTR dwReserved, IUnknown *protocol_info,
                                                   DWORD extra_flags, DWORD_PTR reserved2);
extern const WCHAR * WINAPI wine_get_canonicalized_uri(IUri *uri);

WINE_DEFAULT_DEBUG_CHANNEL(iertutil);

static int hex_digit_value(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static BOOL is_uri_unreserved(unsigned char ch)
{
    return (ch >= 'A' && ch <= 'Z')
        || (ch >= 'a' && ch <= 'z')
        || (ch >= '0' && ch <= '9')
        || ch == '-' || ch == '_' || ch == '.' || ch == '~';
}

static HRESULT url_unescape_wstr(const WCHAR *src, UINT32 src_len, BOOL plus_to_space, HSTRING *out)
{
    char *utf8 = NULL;
    size_t utf8_len = 0, utf8_cap;
    UINT32 i;
    int wlen;
    WCHAR *wbuf = NULL;
    HSTRING_BUFFER hbuf = NULL;
    HRESULT hr = S_OK;

    *out = NULL;
    if (!src || !src_len)
        return S_OK;

    if (src_len > (UINT32)INT_MAX / 3)
        return E_OUTOFMEMORY;

    utf8_cap = (size_t)src_len * 3 + 1;
    if (!(utf8 = malloc(utf8_cap)))
        return E_OUTOFMEMORY;

    for (i = 0; i < src_len; i++)
    {
        WCHAR ch = src[i];

        if (plus_to_space && ch == '+')
        {
            utf8[utf8_len++] = ' ';
        }
        else if (ch == '%' && i + 2 < src_len)
        {
            int hi = hex_digit_value(src[i + 1]);
            int lo = hex_digit_value(src[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                utf8[utf8_len++] = (char)((hi << 4) | lo);
                i += 2;
                continue;
            }
            utf8[utf8_len++] = '%';
        }
        else if (ch < 0x80)
        {
            utf8[utf8_len++] = (char)ch;
        }
        else
        {
            int unit_count = 1, encoded;

            if (IS_HIGH_SURROGATE(ch) && i + 1 < src_len && IS_LOW_SURROGATE(src[i + 1]))
                unit_count = 2;

            encoded = WideCharToMultiByte(CP_UTF8, 0, &src[i], unit_count, NULL, 0, NULL, NULL);
            if (encoded > 0)
            {
                if ((size_t)encoded > utf8_cap - utf8_len)
                {
                    size_t new_cap;
                    char *tmp;
                    if (utf8_cap > (((size_t)-1) - (size_t)encoded) / 2)
                    {
                        free(utf8);
                        return E_OUTOFMEMORY;
                    }
                    new_cap = utf8_cap * 2 + (size_t)encoded;
                    tmp = realloc(utf8, new_cap);
                    if (!tmp)
                    {
                        free(utf8);
                        return E_OUTOFMEMORY;
                    }
                    utf8 = tmp;
                    utf8_cap = new_cap;
                }
                WideCharToMultiByte(CP_UTF8, 0, &src[i], unit_count, utf8 + utf8_len, encoded, NULL, NULL);
                utf8_len += (size_t)encoded;
            }
            if (unit_count == 2)
                i++;
        }
    }

    if (!utf8_len)
    {
        free(utf8);
        return S_OK;
    }

    if (utf8_len > (size_t)INT_MAX)
    {
        free(utf8);
        return E_OUTOFMEMORY;
    }

    wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)utf8_len, NULL, 0);
    if (wlen <= 0)
    {
        free(utf8);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    hr = WindowsPreallocateStringBuffer((UINT32)wlen, &wbuf, &hbuf);
    if (SUCCEEDED(hr))
    {
        MultiByteToWideChar(CP_UTF8, 0, utf8, (int)utf8_len, wbuf, wlen);
        hr = WindowsPromoteStringBuffer(hbuf, out);
        if (FAILED(hr))
            WindowsDeleteStringBuffer(hbuf);
    }

    free(utf8);
    return hr;
}

static HRESULT url_escape_wstr(const WCHAR *src, UINT32 src_len, HSTRING *out)
{
    static const WCHAR hex_digits[] = L"0123456789ABCDEF";
    char *utf8 = NULL;
    int utf8_len, i;
    UINT64 out_len = 0;
    UINT32 pos = 0;
    WCHAR *wbuf = NULL;
    HSTRING_BUFFER hbuf = NULL;
    HRESULT hr;

    *out = NULL;
    if (!src || !src_len)
        return S_OK;
    if (src_len > (UINT32)INT_MAX)
        return E_OUTOFMEMORY;

    utf8_len = WideCharToMultiByte(CP_UTF8, 0, src, (int)src_len, NULL, 0, NULL, NULL);
    if (utf8_len <= 0)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!(utf8 = malloc((size_t)utf8_len)))
        return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, 0, src, (int)src_len, utf8, utf8_len, NULL, NULL);

    for (i = 0; i < utf8_len; i++)
        out_len += is_uri_unreserved((unsigned char)utf8[i]) ? 1 : 3;

    if (out_len > 0xffffffffu)
    {
        free(utf8);
        return E_OUTOFMEMORY;
    }

    hr = WindowsPreallocateStringBuffer((UINT32)out_len, &wbuf, &hbuf);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < utf8_len; i++)
        {
            unsigned char b = (unsigned char)utf8[i];
            if (is_uri_unreserved(b))
            {
                wbuf[pos++] = (WCHAR)b;
            }
            else
            {
                wbuf[pos++] = '%';
                wbuf[pos++] = hex_digits[b >> 4];
                wbuf[pos++] = hex_digits[b & 0x0f];
            }
        }
        hr = WindowsPromoteStringBuffer(hbuf, out);
        if (FAILED(hr))
            WindowsDeleteStringBuffer(hbuf);
    }

    free(utf8);
    return hr;
}

/***********************************************************************
 *      Windows.Foundation.WwwFormUrlDecoder
 */

struct decoder_entry
{
    IWwwFormUrlDecoderEntry IWwwFormUrlDecoderEntry_iface;
    LONG ref;
    HSTRING name;
    HSTRING value;
};

static inline struct decoder_entry *impl_from_IWwwFormUrlDecoderEntry(IWwwFormUrlDecoderEntry *iface)
{
    return CONTAINING_RECORD(iface, struct decoder_entry, IWwwFormUrlDecoderEntry_iface);
}

static HRESULT STDMETHODCALLTYPE decoder_entry_QueryInterface(IWwwFormUrlDecoderEntry *iface,
        REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IWwwFormUrlDecoderEntry))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE decoder_entry_AddRef(IWwwFormUrlDecoderEntry *iface)
{
    struct decoder_entry *impl = impl_from_IWwwFormUrlDecoderEntry(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE decoder_entry_Release(IWwwFormUrlDecoderEntry *iface)
{
    struct decoder_entry *impl = impl_from_IWwwFormUrlDecoderEntry(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->name);
        WindowsDeleteString(impl->value);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE decoder_entry_GetIids(IWwwFormUrlDecoderEntry *iface,
        ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IWwwFormUrlDecoderEntry;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE decoder_entry_GetRuntimeClassName(IWwwFormUrlDecoderEntry *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.WwwFormUrlDecoderEntry";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE decoder_entry_GetTrustLevel(IWwwFormUrlDecoderEntry *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE decoder_entry_get_Name(IWwwFormUrlDecoderEntry *iface, HSTRING *value)
{
    struct decoder_entry *impl = impl_from_IWwwFormUrlDecoderEntry(iface);
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl->name, value);
}

static HRESULT STDMETHODCALLTYPE decoder_entry_get_Value(IWwwFormUrlDecoderEntry *iface, HSTRING *value)
{
    struct decoder_entry *impl = impl_from_IWwwFormUrlDecoderEntry(iface);
    if (!value) return E_POINTER;
    return WindowsDuplicateString(impl->value, value);
}

static const IWwwFormUrlDecoderEntryVtbl decoder_entry_vtbl =
{
    decoder_entry_QueryInterface,
    decoder_entry_AddRef,
    decoder_entry_Release,
    decoder_entry_GetIids,
    decoder_entry_GetRuntimeClassName,
    decoder_entry_GetTrustLevel,
    decoder_entry_get_Name,
    decoder_entry_get_Value,
};

static HRESULT decoder_entry_create(HSTRING name, HSTRING value, IWwwFormUrlDecoderEntry **out)
{
    struct decoder_entry *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IWwwFormUrlDecoderEntry_iface.lpVtbl = &decoder_entry_vtbl;
    impl->ref = 1;
    hr = WindowsDuplicateString(name, &impl->name);
    if (SUCCEEDED(hr))
        hr = WindowsDuplicateString(value, &impl->value);
    if (FAILED(hr))
    {
        WindowsDeleteString(impl->name);
        free(impl);
        return hr;
    }

    *out = &impl->IWwwFormUrlDecoderEntry_iface;
    return S_OK;
}

struct www_decoder
{
    IWwwFormUrlDecoderRuntimeClass IWwwFormUrlDecoderRuntimeClass_iface;
    IVectorView_IWwwFormUrlDecoderEntry IVectorView_iface;
    IIterable_IWwwFormUrlDecoderEntry IIterable_iface;
    LONG ref;
    IWwwFormUrlDecoderEntry **entries;
    UINT32 count;
};

struct www_decoder_iter
{
    IIterator_IWwwFormUrlDecoderEntry IIterator_iface;
    LONG ref;
    struct www_decoder *decoder;
    UINT32 index;
};

static inline struct www_decoder_iter *impl_from_www_iter(IIterator_IWwwFormUrlDecoderEntry *iface)
{
    return CONTAINING_RECORD(iface, struct www_decoder_iter, IIterator_iface);
}

static HRESULT STDMETHODCALLTYPE www_iter_QueryInterface(IIterator_IWwwFormUrlDecoderEntry *iface,
        REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IIterator_IWwwFormUrlDecoderEntry))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE www_iter_AddRef(IIterator_IWwwFormUrlDecoderEntry *iface)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE www_iter_Release(IIterator_IWwwFormUrlDecoderEntry *iface)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        IWwwFormUrlDecoderRuntimeClass_Release(&impl->decoder->IWwwFormUrlDecoderRuntimeClass_iface);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE www_iter_GetIids(IIterator_IWwwFormUrlDecoderEntry *iface,
        ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IIterator_IWwwFormUrlDecoderEntry;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_iter_GetRuntimeClassName(IIterator_IWwwFormUrlDecoderEntry *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.IWwwFormUrlDecoderEntry>";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE www_iter_GetTrustLevel(IIterator_IWwwFormUrlDecoderEntry *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_iter_get_Current(IIterator_IWwwFormUrlDecoderEntry *iface,
        IWwwFormUrlDecoderEntry **value)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);

    if (!value) return E_POINTER;
    *value = NULL;
    if (impl->index >= impl->decoder->count) return E_BOUNDS;
    *value = impl->decoder->entries[impl->index];
    IWwwFormUrlDecoderEntry_AddRef(*value);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_iter_get_HasCurrent(IIterator_IWwwFormUrlDecoderEntry *iface,
        boolean *value)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);
    if (!value) return E_POINTER;
    *value = impl->index < impl->decoder->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_iter_MoveNext(IIterator_IWwwFormUrlDecoderEntry *iface,
        boolean *value)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);
    if (!value) return E_POINTER;
    if (impl->index < impl->decoder->count)
        impl->index++;
    *value = impl->index < impl->decoder->count ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_iter_GetMany(IIterator_IWwwFormUrlDecoderEntry *iface,
        UINT32 items_size, IWwwFormUrlDecoderEntry **items, UINT32 *actual)
{
    struct www_decoder_iter *impl = impl_from_www_iter(iface);
    UINT32 count = 0;

    if (!actual) return E_POINTER;
    *actual = 0;
    if (items_size && !items) return E_POINTER;

    while (count < items_size && impl->index < impl->decoder->count)
    {
        items[count] = impl->decoder->entries[impl->index++];
        IWwwFormUrlDecoderEntry_AddRef(items[count]);
        count++;
    }
    *actual = count;
    return S_OK;
}

static const IIterator_IWwwFormUrlDecoderEntryVtbl www_iter_vtbl =
{
    www_iter_QueryInterface,
    www_iter_AddRef,
    www_iter_Release,
    www_iter_GetIids,
    www_iter_GetRuntimeClassName,
    www_iter_GetTrustLevel,
    www_iter_get_Current,
    www_iter_get_HasCurrent,
    www_iter_MoveNext,
    www_iter_GetMany,
};

static inline struct www_decoder *impl_from_IWwwFormUrlDecoderRuntimeClass(
        IWwwFormUrlDecoderRuntimeClass *iface)
{
    return CONTAINING_RECORD(iface, struct www_decoder, IWwwFormUrlDecoderRuntimeClass_iface);
}

static HRESULT STDMETHODCALLTYPE www_decoder_QueryInterface(IWwwFormUrlDecoderRuntimeClass *iface,
        REFIID iid, void **out)
{
    struct www_decoder *impl = impl_from_IWwwFormUrlDecoderRuntimeClass(iface);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IWwwFormUrlDecoderRuntimeClass))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IVectorView_IWwwFormUrlDecoderEntry))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IVectorView_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IWwwFormUrlDecoderEntry))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IIterable_iface;
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE www_decoder_AddRef(IWwwFormUrlDecoderRuntimeClass *iface)
{
    struct www_decoder *impl = impl_from_IWwwFormUrlDecoderRuntimeClass(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE www_decoder_Release(IWwwFormUrlDecoderRuntimeClass *iface)
{
    struct www_decoder *impl = impl_from_IWwwFormUrlDecoderRuntimeClass(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            IWwwFormUrlDecoderEntry_Release(impl->entries[i]);
        free(impl->entries);
        free(impl);
    }
    return ref;
}

static HRESULT STDMETHODCALLTYPE www_decoder_GetIids(IWwwFormUrlDecoderRuntimeClass *iface,
        ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(3 * sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IWwwFormUrlDecoderRuntimeClass;
    out[1] = IID_IVectorView_IWwwFormUrlDecoderEntry;
    out[2] = IID_IIterable_IWwwFormUrlDecoderEntry;
    *iid_count = 3;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_decoder_GetRuntimeClassName(IWwwFormUrlDecoderRuntimeClass *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.WwwFormUrlDecoder";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE www_decoder_GetTrustLevel(IWwwFormUrlDecoderRuntimeClass *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_decoder_GetFirstValueByName(IWwwFormUrlDecoderRuntimeClass *iface,
        HSTRING name, HSTRING *value)
{
    struct www_decoder *impl = impl_from_IWwwFormUrlDecoderRuntimeClass(iface);
    UINT32 i;

    if (!value) return E_POINTER;
    *value = NULL;

    for (i = 0; i < impl->count; i++)
    {
        HSTRING entry_name = NULL;
        INT32 cmp = -1;

        if (SUCCEEDED(IWwwFormUrlDecoderEntry_get_Name(impl->entries[i], &entry_name)))
        {
            WindowsCompareStringOrdinal(entry_name, name, &cmp);
            WindowsDeleteString(entry_name);
            if (cmp == 0)
                return IWwwFormUrlDecoderEntry_get_Value(impl->entries[i], value);
        }
    }

    return E_INVALIDARG;
}

static const IWwwFormUrlDecoderRuntimeClassVtbl www_decoder_vtbl =
{
    www_decoder_QueryInterface,
    www_decoder_AddRef,
    www_decoder_Release,
    www_decoder_GetIids,
    www_decoder_GetRuntimeClassName,
    www_decoder_GetTrustLevel,
    www_decoder_GetFirstValueByName,
};

DEFINE_IINSPECTABLE_(www_decoder_vec, IVectorView_IWwwFormUrlDecoderEntry, struct www_decoder,
        impl_from_www_vec, IVectorView_iface, &impl->IWwwFormUrlDecoderRuntimeClass_iface)

static HRESULT STDMETHODCALLTYPE www_decoder_vec_GetAt(IVectorView_IWwwFormUrlDecoderEntry *iface,
        UINT32 index, IWwwFormUrlDecoderEntry **item)
{
    struct www_decoder *impl = impl_from_www_vec(iface);

    if (!item) return E_POINTER;
    *item = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *item = impl->entries[index];
    IWwwFormUrlDecoderEntry_AddRef(*item);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_decoder_vec_get_Size(IVectorView_IWwwFormUrlDecoderEntry *iface,
        UINT32 *size)
{
    struct www_decoder *impl = impl_from_www_vec(iface);
    if (!size) return E_POINTER;
    *size = impl->count;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_decoder_vec_IndexOf(IVectorView_IWwwFormUrlDecoderEntry *iface,
        IWwwFormUrlDecoderEntry *value, UINT32 *index, boolean *found)
{
    struct www_decoder *impl = impl_from_www_vec(iface);
    UINT32 i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    if (!value) return S_OK;

    for (i = 0; i < impl->count; i++)
    {
        if (impl->entries[i] == value)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_decoder_vec_GetMany(IVectorView_IWwwFormUrlDecoderEntry *iface,
        UINT32 start_index, UINT32 items_size, IWwwFormUrlDecoderEntry **items, UINT32 *actual)
{
    struct www_decoder *impl = impl_from_www_vec(iface);
    UINT32 count = 0;

    if (!actual) return E_POINTER;
    *actual = 0;
    if (start_index > impl->count) return E_BOUNDS;
    if (items_size && !items) return E_POINTER;

    while (count < items_size && start_index + count < impl->count)
    {
        items[count] = impl->entries[start_index + count];
        IWwwFormUrlDecoderEntry_AddRef(items[count]);
        count++;
    }
    *actual = count;
    return S_OK;
}

static const IVectorView_IWwwFormUrlDecoderEntryVtbl www_decoder_vec_vtbl =
{
    www_decoder_vec_QueryInterface,
    www_decoder_vec_AddRef,
    www_decoder_vec_Release,
    www_decoder_vec_GetIids,
    www_decoder_vec_GetRuntimeClassName,
    www_decoder_vec_GetTrustLevel,
    www_decoder_vec_GetAt,
    www_decoder_vec_get_Size,
    www_decoder_vec_IndexOf,
    www_decoder_vec_GetMany,
};

DEFINE_IINSPECTABLE_(www_decoder_iter_iface, IIterable_IWwwFormUrlDecoderEntry, struct www_decoder,
        impl_from_www_iterable, IIterable_iface, &impl->IWwwFormUrlDecoderRuntimeClass_iface)

static HRESULT STDMETHODCALLTYPE www_decoder_iterable_First(IIterable_IWwwFormUrlDecoderEntry *iface,
        IIterator_IWwwFormUrlDecoderEntry **first)
{
    struct www_decoder *impl = impl_from_www_iterable(iface);
    struct www_decoder_iter *iter;

    if (!first) return E_POINTER;
    *first = NULL;

    if (!(iter = calloc(1, sizeof(*iter))))
        return E_OUTOFMEMORY;

    iter->IIterator_iface.lpVtbl = &www_iter_vtbl;
    iter->ref = 1;
    iter->decoder = impl;
    iter->index = 0;
    IWwwFormUrlDecoderRuntimeClass_AddRef(&impl->IWwwFormUrlDecoderRuntimeClass_iface);

    *first = &iter->IIterator_iface;
    return S_OK;
}

static const IIterable_IWwwFormUrlDecoderEntryVtbl www_decoder_iterable_vtbl =
{
    www_decoder_iter_iface_QueryInterface,
    www_decoder_iter_iface_AddRef,
    www_decoder_iter_iface_Release,
    www_decoder_iter_iface_GetIids,
    www_decoder_iter_iface_GetRuntimeClassName,
    www_decoder_iter_iface_GetTrustLevel,
    www_decoder_iterable_First,
};

static HRESULT www_decoder_create_from_hstring(HSTRING query, IWwwFormUrlDecoderRuntimeClass **out)
{
    struct www_decoder *impl;
    const WCHAR *raw, *p, *end;
    UINT32 len = 0, cap = 0;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IWwwFormUrlDecoderRuntimeClass_iface.lpVtbl = &www_decoder_vtbl;
    impl->IVectorView_iface.lpVtbl = &www_decoder_vec_vtbl;
    impl->IIterable_iface.lpVtbl = &www_decoder_iterable_vtbl;
    impl->ref = 1;

    raw = WindowsGetStringRawBuffer(query, &len);
    p = raw;
    end = raw + len;

    if (p < end && *p == '?')
        p++;

    while (p < end)
    {
        const WCHAR *amp = p;
        const WCHAR *eq = NULL;
        HSTRING name = NULL, val = NULL;
        IWwwFormUrlDecoderEntry *entry = NULL;

        while (amp < end && *amp != '&')
        {
            if (!eq && *amp == '=') eq = amp;
            amp++;
        }

        if (amp > p)
        {
            if (eq)
            {
                hr = url_unescape_wstr(p, (UINT32)(eq - p), TRUE, &name);
                if (SUCCEEDED(hr))
                    hr = url_unescape_wstr(eq + 1, (UINT32)(amp - (eq + 1)), TRUE, &val);
            }
            else
            {
                hr = url_unescape_wstr(p, (UINT32)(amp - p), TRUE, &name);
            }

            if (SUCCEEDED(hr))
                hr = decoder_entry_create(name, val, &entry);
            WindowsDeleteString(name);
            WindowsDeleteString(val);

            if (FAILED(hr))
                break;

            if (impl->count == cap)
            {
                UINT32 new_cap = cap ? cap * 2 : 8;
                IWwwFormUrlDecoderEntry **tmp = realloc(impl->entries, new_cap * sizeof(*tmp));
                if (!tmp)
                {
                    IWwwFormUrlDecoderEntry_Release(entry);
                    hr = E_OUTOFMEMORY;
                    break;
                }
                impl->entries = tmp;
                cap = new_cap;
            }
            impl->entries[impl->count++] = entry;
        }

        p = (amp < end) ? amp + 1 : end;
    }

    if (FAILED(hr))
    {
        IWwwFormUrlDecoderRuntimeClass_Release(&impl->IWwwFormUrlDecoderRuntimeClass_iface);
        return hr;
    }

    *out = &impl->IWwwFormUrlDecoderRuntimeClass_iface;
    return S_OK;
}

struct www_decoder_factory
{
    IActivationFactory IActivationFactory_iface;
    IWwwFormUrlDecoderRuntimeClassFactory IWwwFormUrlDecoderRuntimeClassFactory_iface;
    LONG ref;
};

static inline struct www_decoder_factory *www_factory_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct www_decoder_factory, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE www_af_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct www_decoder_factory *impl = www_factory_from_IActivationFactory(iface);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWwwFormUrlDecoderRuntimeClassFactory))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IWwwFormUrlDecoderRuntimeClassFactory_iface;
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE www_af_AddRef(IActivationFactory *iface)
{
    struct www_decoder_factory *impl = www_factory_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE www_af_Release(IActivationFactory *iface)
{
    struct www_decoder_factory *impl = www_factory_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT STDMETHODCALLTYPE www_af_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IWwwFormUrlDecoderRuntimeClassFactory;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_af_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.WwwFormUrlDecoder";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE www_af_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE www_af_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl www_af_vtbl =
{
    www_af_QueryInterface,
    www_af_AddRef,
    www_af_Release,
    www_af_GetIids,
    www_af_GetRuntimeClassName,
    www_af_GetTrustLevel,
    www_af_ActivateInstance,
};

DEFINE_IINSPECTABLE(www_factory, IWwwFormUrlDecoderRuntimeClassFactory, struct www_decoder_factory,
        IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE www_factory_CreateWwwFormUrlDecoder(
        IWwwFormUrlDecoderRuntimeClassFactory *iface, HSTRING query,
        IWwwFormUrlDecoderRuntimeClass **instance)
{
    TRACE("iface %p, query %s, instance %p.\n", iface, debugstr_hstring(query), instance);
    return www_decoder_create_from_hstring(query, instance);
}

static const IWwwFormUrlDecoderRuntimeClassFactoryVtbl www_factory_vtbl =
{
    www_factory_QueryInterface,
    www_factory_AddRef,
    www_factory_Release,
    www_factory_GetIids,
    www_factory_GetRuntimeClassName,
    www_factory_GetTrustLevel,
    www_factory_CreateWwwFormUrlDecoder,
};

static struct www_decoder_factory www_decoder_factory =
{
    {&www_af_vtbl},
    {&www_factory_vtbl},
    1
};

/***********************************************************************
 *      Windows.Foundation.Uri
 */

struct uri
{
    IUriRuntimeClass IUriRuntimeClass_iface;
    IUriRuntimeClassWithAbsoluteCanonicalUri IUriRuntimeClassWithAbsoluteCanonicalUri_iface;
    IStringable IStringable_iface;
    IUri *uri;
    LONG ref;
};

static HRESULT uri_create_from_iuri(IUri *iuri, IUriRuntimeClass **instance);

static inline struct uri *impl_from_IUriRuntimeClass(IUriRuntimeClass *iface)
{
    return CONTAINING_RECORD(iface, struct uri, IUriRuntimeClass_iface);
}

static HRESULT STDMETHODCALLTYPE uri_QueryInterface(IUriRuntimeClass *iface, REFIID iid, void **out)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IUriRuntimeClass))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUriRuntimeClassWithAbsoluteCanonicalUri))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IUriRuntimeClassWithAbsoluteCanonicalUri_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStringable))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IStringable_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE uri_AddRef(IUriRuntimeClass *iface)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE uri_Release(IUriRuntimeClass *iface)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    TRACE("iface %p, ref %lu.\n", iface, ref);

    if (!ref)
    {
        IUri_Release(impl->uri);
        free(impl);
    }

    return ref;
}

static HRESULT STDMETHODCALLTYPE uri_GetIids(IUriRuntimeClass *iface, ULONG *iid_count,
        IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(3 * sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IUriRuntimeClass;
    out[1] = IID_IUriRuntimeClassWithAbsoluteCanonicalUri;
    out[2] = IID_IStringable;
    *iid_count = 3;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE uri_GetRuntimeClassName(IUriRuntimeClass *iface,
                                                         HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Uri";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE uri_GetTrustLevel(IUriRuntimeClass *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT uri_prop_to_hstring(IUri *uri, Uri_PROPERTY prop, HSTRING *out)
{
    BSTR bstr = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;

    hr = IUri_GetPropertyBSTR(uri, prop, &bstr, 0);
    if (FAILED(hr))
    {
        *out = NULL;
        return hr;
    }

    if (hr == S_FALSE || !SysStringLen(bstr))
    {
        SysFreeString(bstr);
        *out = NULL;
        return S_OK;
    }

    hr = WindowsCreateString(bstr, SysStringLen(bstr), out);
    SysFreeString(bstr);
    return hr;
}

static HRESULT STDMETHODCALLTYPE uri_AbsoluteUri(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_ABSOLUTE_URI, value);
}

static HRESULT STDMETHODCALLTYPE uri_DisplayUri(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_DISPLAY_URI, value);
}

static HRESULT STDMETHODCALLTYPE uri_Domain(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_DOMAIN, value);
}

static HRESULT STDMETHODCALLTYPE uri_Extension(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_EXTENSION, value);
}

static HRESULT STDMETHODCALLTYPE uri_Fragment(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_FRAGMENT, value);
}

static HRESULT STDMETHODCALLTYPE uri_Host(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_HOST, value);
}

static HRESULT STDMETHODCALLTYPE uri_Password(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_PASSWORD, value);
}

static HRESULT STDMETHODCALLTYPE uri_Path(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_PATH, value);
}

static HRESULT STDMETHODCALLTYPE uri_Query(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_QUERY, value);
}

static HRESULT STDMETHODCALLTYPE uri_QueryParsed(IUriRuntimeClass *iface,
                                                 IWwwFormUrlDecoderRuntimeClass **decoder)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);
    HSTRING query = NULL;
    HRESULT hr;

    TRACE("iface %p, decoder %p.\n", iface, decoder);

    if (!decoder) return E_POINTER;
    *decoder = NULL;

    if (FAILED(hr = uri_prop_to_hstring(impl->uri, Uri_PROPERTY_QUERY, &query)))
        return hr;

    hr = www_decoder_create_from_hstring(query, decoder);
    WindowsDeleteString(query);
    return hr;
}

static HRESULT STDMETHODCALLTYPE uri_RawUri(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_RAW_URI, value);
}

static HRESULT STDMETHODCALLTYPE uri_SchemeName(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_SCHEME_NAME, value);
}

static HRESULT STDMETHODCALLTYPE uri_UserName(IUriRuntimeClass *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_USER_NAME, value);
}

static HRESULT STDMETHODCALLTYPE uri_Port(IUriRuntimeClass *iface, INT32 *value)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);
    DWORD port;
    HRESULT hr;

    TRACE("iface %p, value %p.\n", iface, value);

    hr = IUri_GetPropertyDWORD(impl->uri, Uri_PROPERTY_PORT, &port, 0);
    if (hr == S_OK)
    {
        *value = port;
        return S_OK;
    }

    return S_FALSE;
}

static HRESULT STDMETHODCALLTYPE uri_Suspicious(IUriRuntimeClass *iface, boolean *value)
{
    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const struct IUriRuntimeClassVtbl uri_vtbl;

static HRESULT STDMETHODCALLTYPE uri_Equals(IUriRuntimeClass *iface, IUriRuntimeClass *other,
                                            boolean *value)
{
    HSTRING a = NULL, b = NULL;
    INT32 cmp = -1;
    HRESULT hr;

    TRACE("iface %p, other %p, value %p.\n", iface, other, value);

    if (!value) return E_POINTER;
    *value = FALSE;
    if (!other) return S_OK;

    if (other->lpVtbl == &uri_vtbl)
    {
        struct uri *impl = impl_from_IUriRuntimeClass(iface);
        struct uri *other_impl = impl_from_IUriRuntimeClass(other);
        DWORD props_a = 0, props_b = 0;

        if (SUCCEEDED(IUri_GetProperties(impl->uri, &props_a)) &&
            SUCCEEDED(IUri_GetProperties(other_impl->uri, &props_b)) &&
            !(props_a & Uri_HAS_USER_INFO) && !(props_b & Uri_HAS_USER_INFO))
        {
            const WCHAR *ca = (props_a & Uri_HAS_ABSOLUTE_URI) ? wine_get_canonicalized_uri(impl->uri) : L"";
            const WCHAR *cb = (props_b & Uri_HAS_ABSOLUTE_URI) ? wine_get_canonicalized_uri(other_impl->uri) : L"";

            if (ca && cb)
            {
                *value = !wcscmp(ca, cb) ? TRUE : FALSE;
                return S_OK;
            }
        }
    }

    if (FAILED(hr = IUriRuntimeClass_get_AbsoluteUri(iface, &a)))
        return hr;
    if (FAILED(hr = IUriRuntimeClass_get_AbsoluteUri(other, &b)))
    {
        WindowsDeleteString(a);
        return hr;
    }

    WindowsCompareStringOrdinal(a, b, &cmp);
    WindowsDeleteString(a);
    WindowsDeleteString(b);
    *value = (cmp == 0) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE uri_CombineUri(IUriRuntimeClass *iface, HSTRING relative_uri,
                                                IUriRuntimeClass **instance)
{
    struct uri *impl = impl_from_IUriRuntimeClass(iface);
    const WCHAR *raw_rel;
    IUri *rel_iuri = NULL, *combined_iuri = NULL;
    HRESULT hr;

    TRACE("iface %p, relative_uri %s, instance %p.\n", iface, debugstr_hstring(relative_uri), instance);

    if (!instance) return E_POINTER;
    *instance = NULL;

    raw_rel = WindowsGetStringRawBuffer(relative_uri, NULL);
    hr = CreateUri(raw_rel, Uri_CREATE_ALLOW_RELATIVE | Uri_CREATE_NO_DECODE_EXTRA_INFO, 0, &rel_iuri);
    if (FAILED(hr))
        return E_INVALIDARG;

    hr = PrivateCoInternetCombineIUri(impl->uri, rel_iuri, 0, &combined_iuri, 0, NULL, 0, 0);
    IUri_Release(rel_iuri);
    if (FAILED(hr))
        return E_INVALIDARG;

    hr = uri_create_from_iuri(combined_iuri, instance);
    IUri_Release(combined_iuri);
    return hr;
}

static const struct IUriRuntimeClassVtbl uri_vtbl =
{
    uri_QueryInterface,
    uri_AddRef,
    uri_Release,
    /* IInspectable methods */
    uri_GetIids,
    uri_GetRuntimeClassName,
    uri_GetTrustLevel,
    /* IUriRuntimeClass methods */
    uri_AbsoluteUri,
    uri_DisplayUri,
    uri_Domain,
    uri_Extension,
    uri_Fragment,
    uri_Host,
    uri_Password,
    uri_Path,
    uri_Query,
    uri_QueryParsed,
    uri_RawUri,
    uri_SchemeName,
    uri_UserName,
    uri_Port,
    uri_Suspicious,
    uri_Equals,
    uri_CombineUri,
};

DEFINE_IINSPECTABLE(uri_canon, IUriRuntimeClassWithAbsoluteCanonicalUri, struct uri, IUriRuntimeClass_iface)

static HRESULT STDMETHODCALLTYPE uri_canon_AbsoluteCanonicalUri(
        IUriRuntimeClassWithAbsoluteCanonicalUri *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClassWithAbsoluteCanonicalUri(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_ABSOLUTE_URI, value);
}

static HRESULT STDMETHODCALLTYPE uri_canon_DisplayIri(
        IUriRuntimeClassWithAbsoluteCanonicalUri *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IUriRuntimeClassWithAbsoluteCanonicalUri(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    return uri_prop_to_hstring(impl->uri, Uri_PROPERTY_DISPLAY_URI, value);
}

static const IUriRuntimeClassWithAbsoluteCanonicalUriVtbl uri_canon_vtbl =
{
    uri_canon_QueryInterface,
    uri_canon_AddRef,
    uri_canon_Release,
    uri_canon_GetIids,
    uri_canon_GetRuntimeClassName,
    uri_canon_GetTrustLevel,
    uri_canon_AbsoluteCanonicalUri,
    uri_canon_DisplayIri,
};

DEFINE_IINSPECTABLE(uri_stringable, IStringable, struct uri, IUriRuntimeClass_iface)

static HRESULT STDMETHODCALLTYPE uri_stringable_ToString(IStringable *iface, HSTRING *value)
{
    struct uri *impl = impl_from_IStringable(iface);
    TRACE("iface %p, value %p.\n", iface, value);
    return uri_AbsoluteUri(&impl->IUriRuntimeClass_iface, value);
}

static const IStringableVtbl uri_stringable_vtbl =
{
    uri_stringable_QueryInterface,
    uri_stringable_AddRef,
    uri_stringable_Release,
    uri_stringable_GetIids,
    uri_stringable_GetRuntimeClassName,
    uri_stringable_GetTrustLevel,
    uri_stringable_ToString,
};

static HRESULT uri_create_from_iuri(IUri *iuri, IUriRuntimeClass **instance)
{
    struct uri *uri_impl;

    if (!(uri_impl = calloc(1, sizeof(*uri_impl))))
        return E_OUTOFMEMORY;

    uri_impl->IUriRuntimeClass_iface.lpVtbl = &uri_vtbl;
    uri_impl->IUriRuntimeClassWithAbsoluteCanonicalUri_iface.lpVtbl = &uri_canon_vtbl;
    uri_impl->IStringable_iface.lpVtbl = &uri_stringable_vtbl;
    uri_impl->uri = iuri;
    IUri_AddRef(iuri);
    uri_impl->ref = 1;

    *instance = &uri_impl->IUriRuntimeClass_iface;
    return S_OK;
}

struct iertutil
{
    IActivationFactory IActivationFactory_iface;
    IUriRuntimeClassFactory IUriRuntimeClassFactory_iface;
    IUriEscapeStatics IUriEscapeStatics_iface;
    LONG ref;
};

static inline struct iertutil *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct iertutil, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE iertutil_QueryInterface(IActivationFactory *iface, REFIID iid,
                                                         void **out)
{
    struct iertutil *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IUriRuntimeClassFactory))
    {
        IUriRuntimeClassFactory_AddRef(&impl->IUriRuntimeClassFactory_iface);
        *out = &impl->IUriRuntimeClassFactory_iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IUriEscapeStatics))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IUriEscapeStatics_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE iertutil_AddRef(IActivationFactory *iface)
{
    struct iertutil *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE iertutil_Release(IActivationFactory *iface)
{
    struct iertutil *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT STDMETHODCALLTYPE iertutil_GetIids(IActivationFactory *iface, ULONG *iid_count,
                                                  IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IUriRuntimeClassFactory;
    out[1] = IID_IUriEscapeStatics;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE iertutil_GetRuntimeClassName(IActivationFactory *iface,
                                                              HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Uri";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE iertutil_GetTrustLevel(IActivationFactory *iface,
                                                        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE iertutil_ActivateInstance(IActivationFactory *iface,
                                                           IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    iertutil_QueryInterface,
    iertutil_AddRef,
    iertutil_Release,
    /* IInspectable methods */
    iertutil_GetIids,
    iertutil_GetRuntimeClassName,
    iertutil_GetTrustLevel,
    /* IActivationFactory methods */
    iertutil_ActivateInstance,
};

DEFINE_IINSPECTABLE(uri_factory, IUriRuntimeClassFactory, struct iertutil, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE uri_factory_CreateUri(IUriRuntimeClassFactory *iface,
                                                       HSTRING uri_string,
                                                       IUriRuntimeClass **instance)
{
    const WCHAR *raw_buffer;
    HRESULT hr;
    IUri *uri;

    TRACE("iface %p, uri_string %s, instance %p.\n", iface, debugstr_hstring(uri_string), instance);

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!uri_string)
        return E_POINTER;

    raw_buffer = WindowsGetStringRawBuffer(uri_string, NULL);
    hr = CreateUri(raw_buffer, Uri_CREATE_ALLOW_IMPLICIT_FILE_SCHEME | Uri_CREATE_NO_DECODE_EXTRA_INFO, 0, &uri);
    if (FAILED(hr))
        return E_INVALIDARG;

    hr = uri_create_from_iuri(uri, instance);
    IUri_Release(uri);
    return hr;
}

static HRESULT STDMETHODCALLTYPE uri_factory_CreateWithRelativeUri(IUriRuntimeClassFactory *iface,
                                                                   HSTRING base_uri,
                                                                   HSTRING relative_uri,
                                                                   IUriRuntimeClass **instance)
{
    IUriRuntimeClass *base = NULL;
    HRESULT hr;

    TRACE("iface %p, base_uri %s, relative_uri %s, instance %p.\n", iface,
          debugstr_hstring(base_uri), debugstr_hstring(relative_uri), instance);

    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!base_uri) return E_POINTER;

    if (FAILED(hr = uri_factory_CreateUri(iface, base_uri, &base)))
        return hr;

    hr = IUriRuntimeClass_CombineUri(base, relative_uri, instance);
    IUriRuntimeClass_Release(base);
    return hr;
}

static const struct IUriRuntimeClassFactoryVtbl uri_factory_vtbl =
{
    uri_factory_QueryInterface,
    uri_factory_AddRef,
    uri_factory_Release,
    /* IInspectable methods */
    uri_factory_GetIids,
    uri_factory_GetRuntimeClassName,
    uri_factory_GetTrustLevel,
    /* IUriRuntimeClassFactory methods */
    uri_factory_CreateUri,
    uri_factory_CreateWithRelativeUri,
};

DEFINE_IINSPECTABLE(uri_escape_statics, IUriEscapeStatics, struct iertutil, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE uri_escape_statics_UnescapeComponent(IUriEscapeStatics *iface,
        HSTRING to_unescape, HSTRING *value)
{
    const WCHAR *raw;
    UINT32 len = 0;

    TRACE("iface %p, to_unescape %s, value %p.\n", iface, debugstr_hstring(to_unescape), value);

    if (!value) return E_POINTER;
    *value = NULL;
    if (WindowsIsStringEmpty(to_unescape)) return S_OK;

    raw = WindowsGetStringRawBuffer(to_unescape, &len);
    return url_unescape_wstr(raw, len, FALSE, value);
}

static HRESULT STDMETHODCALLTYPE uri_escape_statics_EscapeComponent(IUriEscapeStatics *iface,
        HSTRING to_escape, HSTRING *value)
{
    const WCHAR *raw;
    UINT32 len = 0;

    TRACE("iface %p, to_escape %s, value %p.\n", iface, debugstr_hstring(to_escape), value);

    if (!value) return E_POINTER;
    *value = NULL;
    if (WindowsIsStringEmpty(to_escape)) return S_OK;

    raw = WindowsGetStringRawBuffer(to_escape, &len);
    return url_escape_wstr(raw, len, value);
}

static const IUriEscapeStaticsVtbl uri_escape_statics_vtbl =
{
    uri_escape_statics_QueryInterface,
    uri_escape_statics_AddRef,
    uri_escape_statics_Release,
    uri_escape_statics_GetIids,
    uri_escape_statics_GetRuntimeClassName,
    uri_escape_statics_GetTrustLevel,
    uri_escape_statics_UnescapeComponent,
    uri_escape_statics_EscapeComponent,
};

static struct iertutil iertutil =
{
    {&activation_factory_vtbl},
    {&uri_factory_vtbl},
    {&uri_escape_statics_vtbl},
    1
};

typedef struct
{
    IClassFactory IClassFactory_iface;
    HRESULT (*pfnCreateInstance)(IUnknown *pUnkOuter, LPVOID *ppObj);
} ClassFactory;

static inline ClassFactory *impl_from_IClassFactory(IClassFactory *iface)
{
    return CONTAINING_RECORD(iface, ClassFactory, IClassFactory_iface);
}

static HRESULT WINAPI CF_QueryInterface(IClassFactory *iface, REFIID riid, void **ppv)
{
    *ppv = NULL;

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IClassFactory))
    {
        *ppv = iface;
        return S_OK;
    }

    WARN("(%p)->(%s %p)\n", iface, debugstr_guid(riid), ppv);
    return E_NOINTERFACE;
}

static ULONG WINAPI CF_AddRef(IClassFactory *iface)
{
    return 2;
}

static ULONG WINAPI CF_Release(IClassFactory *iface)
{
    return 1;
}

static HRESULT WINAPI CF_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID riid,
                                        void **ppv)
{
    ClassFactory *This = impl_from_IClassFactory(iface);
    IUnknown *unk;
    HRESULT hr;

    TRACE("(%p)->(%p %s %p)\n", iface, outer, debugstr_guid(riid), ppv);

    *ppv = NULL;

    if (outer && !IsEqualGUID(riid, &IID_IUnknown))
        return CLASS_E_NOAGGREGATION;

    hr = This->pfnCreateInstance(outer, (void **)&unk);
    if (FAILED(hr))
        return hr;

    hr = IUnknown_QueryInterface(unk, riid, ppv);
    IUnknown_Release(unk);
    return hr;
}

static HRESULT WINAPI CF_LockServer(IClassFactory *iface, BOOL dolock)
{
    TRACE("(%d)\n", dolock);
    return S_OK;
}

static const IClassFactoryVtbl ClassFactoryVtbl =
{
    CF_QueryInterface,
    CF_AddRef,
    CF_Release,
    CF_CreateInstance,
    CF_LockServer
};

static ClassFactory CUriCF = {{&ClassFactoryVtbl}, Uri_Construct};

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    TRACE("clsid %s, riid %s, out %p.\n", debugstr_guid(clsid), debugstr_guid(riid), out);

    if (IsEqualGUID(clsid, &CLSID_CUri))
        return IClassFactory_QueryInterface(&CUriCF.IClassFactory_iface, riid, out);

    FIXME("%s: no class found.\n", debugstr_guid(clsid));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;

    TRACE("classid %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_POINTER;
    *factory = NULL;

    name = WindowsGetStringRawBuffer(classid, NULL);
    if (!wcscmp(name, L"Windows.Foundation.Uri"))
        *factory = &iertutil.IActivationFactory_iface;
    else if (!wcscmp(name, L"Windows.Foundation.WwwFormUrlDecoder"))
        *factory = &www_decoder_factory.IActivationFactory_iface;
    else
        return CLASS_E_CLASSNOTAVAILABLE;

    IUnknown_AddRef(*factory);
    return S_OK;
}
