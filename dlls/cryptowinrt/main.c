/*
 * Copyright 2022 Nikolay Sivov for CodeWeavers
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

#include "initguid.h"
#include "private.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "wine/debug.h"
#include "objbase.h"

#include "bcrypt.h"
#include "wincrypt.h"

#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypto);

struct crypto_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG refcount;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
};

static inline struct crypto_buffer *impl_from_IBuffer(IBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct crypto_buffer, IBuffer_iface);
}

static inline struct crypto_buffer *impl_from_IBufferByteAccess(IBufferByteAccess *iface)
{
    return CONTAINING_RECORD(iface, struct crypto_buffer, IBufferByteAccess_iface);
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_QueryInterface(IBuffer *iface, REFIID iid, void **out)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IBuffer))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IBuffer_iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IBufferByteAccess))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IBufferByteAccess_iface;
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE crypto_buffer_AddRef(IBuffer *iface)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);
    return InterlockedIncrement(&impl->refcount);
}

static ULONG STDMETHODCALLTYPE crypto_buffer_Release(IBuffer *iface)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);
    ULONG refcount = InterlockedDecrement(&impl->refcount);

    if (!refcount)
    {
        free(impl->data);
        free(impl);
    }
    return refcount;
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_GetIids(IBuffer *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 1;
    *iids = CoTaskMemAlloc(sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IBuffer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_GetRuntimeClassName(IBuffer *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.Buffer";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_GetTrustLevel(IBuffer *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_get_Capacity(IBuffer *iface, UINT32 *value)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->capacity;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_get_Length(IBuffer *iface, UINT32 *value)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->length;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_put_Length(IBuffer *iface, UINT32 value)
{
    struct crypto_buffer *impl = impl_from_IBuffer(iface);

    if (value > impl->capacity)
        return E_INVALIDARG;
    impl->length = value;
    return S_OK;
}

static const struct IBufferVtbl crypto_buffer_vtbl =
{
    crypto_buffer_QueryInterface,
    crypto_buffer_AddRef,
    crypto_buffer_Release,
    crypto_buffer_GetIids,
    crypto_buffer_GetRuntimeClassName,
    crypto_buffer_GetTrustLevel,
    crypto_buffer_get_Capacity,
    crypto_buffer_get_Length,
    crypto_buffer_put_Length,
};

static HRESULT STDMETHODCALLTYPE crypto_buffer_access_QueryInterface(IBufferByteAccess *iface, REFIID iid, void **out)
{
    struct crypto_buffer *impl = impl_from_IBufferByteAccess(iface);
    return IBuffer_QueryInterface(&impl->IBuffer_iface, iid, out);
}

static ULONG STDMETHODCALLTYPE crypto_buffer_access_AddRef(IBufferByteAccess *iface)
{
    struct crypto_buffer *impl = impl_from_IBufferByteAccess(iface);
    return IBuffer_AddRef(&impl->IBuffer_iface);
}

static ULONG STDMETHODCALLTYPE crypto_buffer_access_Release(IBufferByteAccess *iface)
{
    struct crypto_buffer *impl = impl_from_IBufferByteAccess(iface);
    return IBuffer_Release(&impl->IBuffer_iface);
}

static HRESULT STDMETHODCALLTYPE crypto_buffer_access_Buffer(IBufferByteAccess *iface, byte **value)
{
    struct crypto_buffer *impl = impl_from_IBufferByteAccess(iface);

    if (!value) return E_INVALIDARG;
    *value = impl->data;
    return S_OK;
}

static const struct IBufferByteAccessVtbl crypto_buffer_access_vtbl =
{
    crypto_buffer_access_QueryInterface,
    crypto_buffer_access_AddRef,
    crypto_buffer_access_Release,
    crypto_buffer_access_Buffer,
};

HRESULT crypto_buffer_create(UINT32 capacity, UINT32 length, const BYTE *data, IBuffer **out)
{
    struct crypto_buffer *impl;

    if (!out || length > capacity)
        return E_INVALIDARG;

    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IBuffer_iface.lpVtbl = &crypto_buffer_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &crypto_buffer_access_vtbl;
    impl->refcount = 1;
    impl->capacity = capacity;
    impl->length = length;

    if (capacity)
    {
        if (!(impl->data = calloc(1, capacity)))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        if (data && length)
            memcpy(impl->data, data, length);
    }

    *out = &impl->IBuffer_iface;
    return S_OK;
}

HRESULT crypto_buffer_get_bytes(IBuffer *buffer, const BYTE **data, UINT32 *length)
{
    IBufferByteAccess *access;
    byte *ptr = NULL;
    UINT32 len = 0;
    HRESULT hr;

    *data = NULL;
    *length = 0;

    if (!buffer)
        return S_OK;

    if (FAILED(hr = IBuffer_get_Length(buffer, &len)))
        return hr;

    *length = len;
    if (!len)
        return S_OK;

    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access)))
        return hr;

    hr = IBufferByteAccess_Buffer(access, &ptr);
    IBufferByteAccess_Release(access);
    if (FAILED(hr))
        return hr;

    *data = ptr;
    return S_OK;
}

struct cryptobuffer_factory
{
    IActivationFactory IActivationFactory_iface;
    ICryptographicBufferStatics ICryptographicBufferStatics_iface;
    LONG refcount;
};

static inline struct cryptobuffer_factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct cryptobuffer_factory, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_factory_QueryInterface(
        IActivationFactory *iface, REFIID iid, void **out)
{
    struct cryptobuffer_factory *factory = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = &factory->IActivationFactory_iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_ICryptographicBufferStatics))
    {
        IUnknown_AddRef(iface);
        *out = &factory->ICryptographicBufferStatics_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE cryptobuffer_factory_AddRef(IActivationFactory *iface)
{
    struct cryptobuffer_factory *factory = impl_from_IActivationFactory(iface);
    ULONG refcount = InterlockedIncrement(&factory->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE cryptobuffer_factory_Release(IActivationFactory *iface)
{
    struct cryptobuffer_factory *factory = impl_from_IActivationFactory(iface);
    ULONG refcount = InterlockedDecrement(&factory->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_factory_GetIids(
        IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_factory_GetRuntimeClassName(
        IActivationFactory *iface, HSTRING *class_name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_factory_GetTrustLevel(
        IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_factory_ActivateInstance(
        IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl cryptobuffer_factory_vtbl =
{
    cryptobuffer_factory_QueryInterface,
    cryptobuffer_factory_AddRef,
    cryptobuffer_factory_Release,
    /* IInspectable methods */
    cryptobuffer_factory_GetIids,
    cryptobuffer_factory_GetRuntimeClassName,
    cryptobuffer_factory_GetTrustLevel,
    /* IActivationFactory methods */
    cryptobuffer_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(cryptobuffer_statics, ICryptographicBufferStatics, struct cryptobuffer_factory, IActivationFactory_iface);

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_Compare(
        ICryptographicBufferStatics *iface, IBuffer *object1, IBuffer *object2, boolean *is_equal)
{
    const BYTE *data1, *data2;
    UINT32 len1, len2;
    HRESULT hr;

    TRACE("iface %p, object1 %p, object2 %p, is_equal %p.\n", iface, object1, object2, is_equal);

    if (!is_equal)
        return E_INVALIDARG;
    *is_equal = FALSE;

    if (FAILED(hr = crypto_buffer_get_bytes(object1, &data1, &len1)))
        return hr;
    if (FAILED(hr = crypto_buffer_get_bytes(object2, &data2, &len2)))
        return hr;

    if (len1 == len2 && (!len1 || !memcmp(data1, data2, len1)))
        *is_equal = TRUE;

    return S_OK;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_GenerateRandom(
        ICryptographicBufferStatics *iface, UINT32 length, IBuffer **buffer)
{
    IBufferByteAccess *access;
    byte *data = NULL;
    NTSTATUS status;
    HRESULT hr;

    TRACE("iface %p, length %u, buffer %p.\n", iface, length, buffer);

    if (!buffer)
        return E_INVALIDARG;

    if (FAILED(hr = crypto_buffer_create(length, length, NULL, buffer)))
        return hr;

    if (length)
    {
        if (FAILED(hr = IBuffer_QueryInterface(*buffer, &IID_IBufferByteAccess, (void **)&access)))
        {
            IBuffer_Release(*buffer);
            *buffer = NULL;
            return hr;
        }
        hr = IBufferByteAccess_Buffer(access, &data);
        IBufferByteAccess_Release(access);
        if (FAILED(hr))
        {
            IBuffer_Release(*buffer);
            *buffer = NULL;
            return hr;
        }
        status = BCryptGenRandom(NULL, data, length, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        if (status)
        {
            IBuffer_Release(*buffer);
            *buffer = NULL;
            return HRESULT_FROM_NT(status);
        }
    }

    return S_OK;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_GenerateRandomNumber(
        ICryptographicBufferStatics *iface, UINT32 *value)
{
    NTSTATUS status;

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value)
        return E_INVALIDARG;

    status = BCryptGenRandom(NULL, (UCHAR *)value, sizeof(*value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return status ? HRESULT_FROM_NT(status) : S_OK;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_CreateFromByteArray(
        ICryptographicBufferStatics *iface, UINT32 value_size, BYTE *value, IBuffer **buffer)
{
    TRACE("iface %p, value_size %u, value %p, buffer %p.\n", iface, value_size, value, buffer);

    if (!buffer || (value_size && !value))
        return E_INVALIDARG;

    return crypto_buffer_create(value_size, value_size, value, buffer);
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_CopyToByteArray(
        ICryptographicBufferStatics *iface, IBuffer *buffer, UINT32 *value_size, BYTE **value)
{
    const BYTE *data;
    UINT32 len;
    HRESULT hr;

    TRACE("iface %p, buffer %p, value_size %p, value %p.\n", iface, buffer, value_size, value);

    if (!value_size || !value)
        return E_INVALIDARG;

    *value_size = 0;
    *value = NULL;

    if (FAILED(hr = crypto_buffer_get_bytes(buffer, &data, &len)))
        return hr;

    if (!len)
        return S_OK;

    if (!(*value = CoTaskMemAlloc(len)))
        return E_OUTOFMEMORY;

    memcpy(*value, data, len);
    *value_size = len;
    return S_OK;
}

static int hex_nibble(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_DecodeFromHexString(
        ICryptographicBufferStatics *iface, HSTRING value, IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len, i, out_len;
    BYTE *bytes;
    HRESULT hr;

    TRACE("iface %p, value %s, buffer %p.\n", iface, debugstr_hstring(value), buffer);

    if (!buffer)
        return E_INVALIDARG;
    *buffer = NULL;

    str = WindowsGetStringRawBuffer(value, &len);
    if (!len)
        return crypto_buffer_create(0, 0, NULL, buffer);

    if (len & 1)
        return E_INVALIDARG;

    out_len = len / 2;
    if (!(bytes = malloc(out_len)))
        return E_OUTOFMEMORY;

    for (i = 0; i < out_len; ++i)
    {
        int hi = hex_nibble(str[2 * i]);
        int lo = hex_nibble(str[2 * i + 1]);
        if (hi < 0 || lo < 0)
        {
            free(bytes);
            return E_INVALIDARG;
        }
        bytes[i] = (BYTE)((hi << 4) | lo);
    }

    hr = crypto_buffer_create(out_len, out_len, bytes, buffer);
    free(bytes);
    return hr;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_EncodeToHexString(
        ICryptographicBufferStatics *iface, IBuffer *buffer, HSTRING *value)
{
    static const WCHAR hex_digits[] = L"0123456789abcdef";
    HSTRING_BUFFER str_buffer;
    const BYTE *data;
    UINT32 len, i;
    WCHAR *str;
    HRESULT hr;

    TRACE("iface %p, buffer %p, value %p.\n", iface, buffer, value);

    if (!value)
        return E_INVALIDARG;
    *value = NULL;

    if (FAILED(hr = crypto_buffer_get_bytes(buffer, &data, &len)))
        return hr;

    if (!len)
        return WindowsCreateString(NULL, 0, value);

    if (FAILED(hr = WindowsPreallocateStringBuffer(len * 2, &str, &str_buffer)))
        return hr;

    for (i = 0; i < len; ++i)
    {
        str[2 * i] = hex_digits[data[i] >> 4];
        str[2 * i + 1] = hex_digits[data[i] & 0x0f];
    }

    return WindowsPromoteStringBuffer(str_buffer, value);
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_DecodeFromBase64String(
        ICryptographicBufferStatics *iface, HSTRING value, IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len;
    DWORD bin_len = 0;
    BYTE *bytes;
    HRESULT hr;

    TRACE("iface %p, value %s, buffer %p.\n", iface, debugstr_hstring(value), buffer);

    if (!buffer)
        return E_INVALIDARG;
    *buffer = NULL;

    str = WindowsGetStringRawBuffer(value, &len);
    if (!len)
        return crypto_buffer_create(0, 0, NULL, buffer);

    if (!CryptStringToBinaryW(str, len, CRYPT_STRING_BASE64, NULL, &bin_len, NULL, NULL))
        return E_INVALIDARG;

    if (!bin_len)
        return crypto_buffer_create(0, 0, NULL, buffer);

    if (!(bytes = malloc(bin_len)))
        return E_OUTOFMEMORY;

    if (!CryptStringToBinaryW(str, len, CRYPT_STRING_BASE64, bytes, &bin_len, NULL, NULL))
    {
        free(bytes);
        return E_INVALIDARG;
    }

    hr = crypto_buffer_create(bin_len, bin_len, bytes, buffer);
    free(bytes);
    return hr;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_EncodeToBase64String(
        ICryptographicBufferStatics *iface, IBuffer *buffer, HSTRING *value)
{
    const BYTE *data = NULL;
    UINT32 length = 0;
    DWORD ret_length = 0;
    WCHAR *str;
    HRESULT hr;

    TRACE("iface %p, buffer %p, value %p.\n", iface, buffer, value);

    if (!value)
        return E_INVALIDARG;
    *value = NULL;

    if (FAILED(hr = crypto_buffer_get_bytes(buffer, &data, &length)))
        return hr;

    if (!length)
        return WindowsCreateString(NULL, 0, value);

    if (!data)
        return E_FAIL;

    if (!CryptBinaryToStringW(data, length, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, NULL, &ret_length))
        return E_FAIL;

    if (!ret_length)
        return WindowsCreateString(NULL, 0, value);

    if (!(str = malloc(ret_length * sizeof(WCHAR))))
        return E_OUTOFMEMORY;

    if (!CryptBinaryToStringW(data, length, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, str, &ret_length))
    {
        free(str);
        return E_FAIL;
    }

    /* CryptBinaryToStringW returns the character count excluding NUL on conversion. */
    hr = WindowsCreateString(str, ret_length, value);
    free(str);
    return hr;
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_ConvertStringToBinary(
        ICryptographicBufferStatics *iface, HSTRING value, BinaryStringEncoding encoding,
        IBuffer **buffer)
{
    const WCHAR *str;
    UINT32 len, i;
    HRESULT hr;

    TRACE("iface %p, value %s, encoding %d, buffer %p.\n", iface, debugstr_hstring(value), encoding, buffer);

    if (!buffer)
        return E_INVALIDARG;
    *buffer = NULL;

    str = WindowsGetStringRawBuffer(value, &len);
    if (!len)
        return crypto_buffer_create(0, 0, NULL, buffer);

    switch (encoding)
    {
    case BinaryStringEncoding_Utf8:
    {
        int utf8_len = WideCharToMultiByte(CP_UTF8, 0, str, (int)len, NULL, 0, NULL, NULL);
        BYTE *bytes;
        if (utf8_len <= 0)
            return HRESULT_FROM_WIN32(GetLastError());
        if (!(bytes = malloc((size_t)utf8_len)))
            return E_OUTOFMEMORY;
        if (WideCharToMultiByte(CP_UTF8, 0, str, (int)len, (char *)bytes, utf8_len, NULL, NULL) <= 0)
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            free(bytes);
            return hr;
        }
        hr = crypto_buffer_create((UINT32)utf8_len, (UINT32)utf8_len, bytes, buffer);
        free(bytes);
        return hr;
    }
    case BinaryStringEncoding_Utf16LE:
        return crypto_buffer_create(len * sizeof(WCHAR), len * sizeof(WCHAR), (const BYTE *)str, buffer);
    case BinaryStringEncoding_Utf16BE:
    {
        BYTE *bytes = malloc(len * sizeof(WCHAR));
        if (!bytes)
            return E_OUTOFMEMORY;
        for (i = 0; i < len; ++i)
        {
            bytes[2 * i] = (BYTE)(str[i] >> 8);
            bytes[2 * i + 1] = (BYTE)(str[i] & 0xff);
        }
        hr = crypto_buffer_create(len * sizeof(WCHAR), len * sizeof(WCHAR), bytes, buffer);
        free(bytes);
        return hr;
    }
    default:
        return E_INVALIDARG;
    }
}

static HRESULT STDMETHODCALLTYPE cryptobuffer_statics_ConvertBinaryToString(
        ICryptographicBufferStatics *iface, BinaryStringEncoding encoding, IBuffer *buffer, HSTRING *value)
{
    const BYTE *data;
    UINT32 len, i;
    HRESULT hr;

    TRACE("iface %p, encoding %d, buffer %p, value %p.\n", iface, encoding, buffer, value);

    if (!value)
        return E_INVALIDARG;
    *value = NULL;

    if (FAILED(hr = crypto_buffer_get_bytes(buffer, &data, &len)))
        return hr;

    if (!len)
        return WindowsCreateString(NULL, 0, value);

    switch (encoding)
    {
    case BinaryStringEncoding_Utf8:
    {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)len, NULL, 0);
        WCHAR *wstr;
        if (wlen <= 0)
            return HRESULT_FROM_WIN32(GetLastError());
        if (!(wstr = malloc((size_t)wlen * sizeof(WCHAR))))
            return E_OUTOFMEMORY;
        if (MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)len, wstr, wlen) <= 0)
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            free(wstr);
            return hr;
        }
        hr = WindowsCreateString(wstr, (UINT32)wlen, value);
        free(wstr);
        return hr;
    }
    case BinaryStringEncoding_Utf16LE:
        if (len & 1)
            return E_INVALIDARG;
        return WindowsCreateString((const WCHAR *)data, len / sizeof(WCHAR), value);
    case BinaryStringEncoding_Utf16BE:
    {
        UINT32 wlen;
        WCHAR *wstr;
        if (len & 1)
            return E_INVALIDARG;
        wlen = len / sizeof(WCHAR);
        if (!(wstr = malloc(wlen * sizeof(WCHAR))))
            return E_OUTOFMEMORY;
        for (i = 0; i < wlen; ++i)
            wstr[i] = (WCHAR)(((UINT16)data[2 * i] << 8) | data[2 * i + 1]);
        hr = WindowsCreateString(wstr, wlen, value);
        free(wstr);
        return hr;
    }
    default:
        return E_INVALIDARG;
    }
}

static const struct ICryptographicBufferStaticsVtbl cryptobuffer_statics_vtbl =
{
    cryptobuffer_statics_QueryInterface,
    cryptobuffer_statics_AddRef,
    cryptobuffer_statics_Release,
    /* IInspectable methods */
    cryptobuffer_statics_GetIids,
    cryptobuffer_statics_GetRuntimeClassName,
    cryptobuffer_statics_GetTrustLevel,
    /* ICryptographicBufferStatics methods */
    cryptobuffer_statics_Compare,
    cryptobuffer_statics_GenerateRandom,
    cryptobuffer_statics_GenerateRandomNumber,
    cryptobuffer_statics_CreateFromByteArray,
    cryptobuffer_statics_CopyToByteArray,
    cryptobuffer_statics_DecodeFromHexString,
    cryptobuffer_statics_EncodeToHexString,
    cryptobuffer_statics_DecodeFromBase64String,
    cryptobuffer_statics_EncodeToBase64String,
    cryptobuffer_statics_ConvertStringToBinary,
    cryptobuffer_statics_ConvertBinaryToString,
};

static struct cryptobuffer_factory cryptobuffer_factory =
{
    .IActivationFactory_iface.lpVtbl = &cryptobuffer_factory_vtbl,
    .ICryptographicBufferStatics_iface.lpVtbl = &cryptobuffer_statics_vtbl,
    .refcount = 1,
};

IActivationFactory *cryptobuffer_activation_factory = &cryptobuffer_factory.IActivationFactory_iface;

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name = WindowsGetStringRawBuffer(classid, NULL);

    TRACE("classid %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory)
        return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_CryptographicBuffer))
        IActivationFactory_QueryInterface(cryptobuffer_activation_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Credentials_KeyCredentialManager))
        IActivationFactory_QueryInterface(credentials_activation_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmNames))
        IActivationFactory_QueryInterface(hash_algorithm_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmProvider))
        IActivationFactory_QueryInterface(hash_algorithm_provider_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmNames))
        IActivationFactory_QueryInterface(mac_algorithm_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmProvider))
        IActivationFactory_QueryInterface(mac_algorithm_provider_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_SymmetricAlgorithmNames))
        IActivationFactory_QueryInterface(symmetric_algorithm_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider))
        IActivationFactory_QueryInterface(symmetric_key_provider_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricAlgorithmNames))
        IActivationFactory_QueryInterface(asymmetric_algorithm_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider))
        IActivationFactory_QueryInterface(asymmetric_key_provider_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmNames))
        IActivationFactory_QueryInterface(kdf_algorithm_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmProvider))
        IActivationFactory_QueryInterface(kdf_algorithm_provider_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationParameters))
        IActivationFactory_QueryInterface(kdf_parameters_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_EccCurveNames))
        IActivationFactory_QueryInterface(ecc_curve_names_factory, &IID_IActivationFactory, (void **)factory);
    else if (!wcscmp(name, RuntimeClass_Windows_Security_Cryptography_Core_CryptographicEngine))
        IActivationFactory_QueryInterface(cryptographic_engine_factory, &IID_IActivationFactory, (void **)factory);

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
