/*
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

#define COBJMACROS

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "objbase.h"
#include "bcrypt.h"
#include "ks.h"
#include "ksmedia.h"
#include "dshow.h"
#include "dvdmedia.h"
#include "mmreg.h"
#include "d3d9.h"
#include "dxva2api.h"
#include "propsys.h"
#include "rtworkq.h"

#include "mfplat_private.h"

HRESULT WINAPI CreatePropertyStore(IPropertyStore **store);
HRESULT WINAPI MFCreateMFByteStreamWrapper(IMFByteStream *stream, IMFByteStream **wrapper);

WINE_DEFAULT_DEBUG_CHANNEL(mfplat);

static DWORD min_memory_alignment;

/* =========================================================================
 * Platform, Version, Endianness, Random, Feature & Configuration Helpers
 * ========================================================================= */

BOOL WINAPI MFPlatformBigEndian(void)
{
    return FALSE;
}

BOOL WINAPI MFPlatformLittleEndian(void)
{
    return TRUE;
}

DWORD WINAPI MFGetPlatformVersion(void)
{
    return MF_VERSION;
}

DWORD WINAPI MFGetPlatformFlags(void)
{
    TRACE("\n");
    return 0;
}

BOOL WINAPI MFIsFeatureEnabled(DWORD feature)
{
    TRACE("%#lx.\n", feature);
    return TRUE;
}

HRESULT WINAPI MFSetMinimumMemoryAlignment(DWORD alignment)
{
    TRACE("%#lx.\n", alignment);

    if (alignment && (alignment & (alignment - 1)))
    {
        DWORD p = 1;
        while (p < alignment && p < 0x80000000u)
            p <<= 1;
        alignment = p;
    }

    min_memory_alignment = alignment;
    return S_OK;
}

HRESULT WINAPI MFGetRandomNumber(BYTE *buffer, UINT32 size)
{
    NTSTATUS status;

    TRACE("%p, %u.\n", buffer, size);

    if (!buffer)
        return E_POINTER;

    if (!size)
        return S_OK;

    status = BCryptGenRandom(NULL, buffer, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status < 0)
        return HRESULT_FROM_NT(status);

    return S_OK;
}

HRESULT WINAPI MFCreateURLFromPath(const WCHAR *path, WCHAR **url)
{
    static const WCHAR prefix[] = L"file:///";
    size_t path_len, i, out_len;
    WCHAR *buf;

    TRACE("%s, %p.\n", debugstr_w(path), url);

    if (!path || !url)
        return E_INVALIDARG;

    *url = NULL;
    path_len = lstrlenW(path);
    out_len = ARRAY_SIZE(prefix) - 1 + path_len + 1;

    if (!(buf = CoTaskMemAlloc(out_len * sizeof(WCHAR))))
        return E_OUTOFMEMORY;

    memcpy(buf, prefix, (ARRAY_SIZE(prefix) - 1) * sizeof(WCHAR));
    for (i = 0; i < path_len; ++i)
        buf[ARRAY_SIZE(prefix) - 1 + i] = (path[i] == '\\') ? '/' : path[i];
    buf[out_len - 1] = 0;

    *url = buf;
    return S_OK;
}

static HKEY open_mf_config_key(const WCHAR *subkey)
{
    WCHAR key_path[512];
    HKEY hkey = NULL;

    if (subkey && *subkey)
        swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Microsoft\\Windows Media Foundation\\%s", subkey);
    else
        lstrcpynW(key_path, L"Software\\Microsoft\\Windows Media Foundation", ARRAY_SIZE(key_path));

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hkey) != ERROR_SUCCESS)
        return NULL;

    return hkey;
}

DWORD WINAPI MFGetConfigurationDWORD(const WCHAR *subkey, const WCHAR *value_name, DWORD default_value)
{
    DWORD val = default_value, type = 0, size = sizeof(val);
    HKEY hkey;

    TRACE("%s, %s, %#lx.\n", debugstr_w(subkey), debugstr_w(value_name), default_value);

    if (!value_name)
        return default_value;

    if ((hkey = open_mf_config_key(subkey)))
    {
        if (RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)&val, &size) != ERROR_SUCCESS || type != REG_DWORD)
            val = default_value;
        RegCloseKey(hkey);
    }

    return val;
}

HRESULT WINAPI MFGetConfigurationString(const WCHAR *subkey, const WCHAR *value_name, WCHAR *out, DWORD *out_len)
{
    DWORD type = 0, byte_size;
    HKEY hkey;
    LONG err;

    TRACE("%s, %s, %p, %p.\n", debugstr_w(subkey), debugstr_w(value_name), out, out_len);

    if (!value_name || !out_len)
        return E_INVALIDARG;

    if (!(hkey = open_mf_config_key(subkey)))
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    byte_size = out ? (*out_len * sizeof(WCHAR)) : 0;
    err = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)out, &byte_size);
    RegCloseKey(hkey);

    if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
        return HRESULT_FROM_WIN32(err);

    if (type != REG_SZ && type != REG_EXPAND_SZ)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATATYPE);

    *out_len = byte_size / sizeof(WCHAR);
    return (err == ERROR_MORE_DATA || !out) ? HRESULT_FROM_WIN32(ERROR_MORE_DATA) : S_OK;
}

HRESULT WINAPI MFGetConfigurationPolicy(const WCHAR *subkey, const WCHAR *value_name, void *out, DWORD *size)
{
    DWORD type = 0;
    HKEY hkey;
    LONG err;

    TRACE("%s, %s, %p, %p.\n", debugstr_w(subkey), debugstr_w(value_name), out, size);

    if (!value_name || !size)
        return E_INVALIDARG;

    if (!(hkey = open_mf_config_key(subkey)))
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    err = RegQueryValueExW(hkey, value_name, NULL, &type, out, size);
    RegCloseKey(hkey);

    return err == ERROR_SUCCESS ? S_OK : HRESULT_FROM_WIN32(err);
}

HRESULT WINAPI MFGetConfigurationStore(const WCHAR *subkey, const WCHAR *name, DWORD flags, IPropertyStore **store)
{
    FIXME("%s, %s, %#lx, %p: stub.\n", debugstr_w(subkey), debugstr_w(name), flags, store);

    if (!store)
        return E_POINTER;

    *store = NULL;
    return CreatePropertyStore(store);
}

/* =========================================================================
 * PropVariant, Collection & Serialization Helpers
 * ========================================================================= */

HRESULT WINAPI CopyPropVariant(PROPVARIANT *dest, const PROPVARIANT *src, DWORD flags)
{
    TRACE("%p, %p, %#lx.\n", dest, src, flags);

    if (!dest || !src)
        return E_INVALIDARG;

    return PropVariantCopy(dest, src);
}

HRESULT WINAPI CreatePropVariant(PROPVARIANT *var, VARTYPE vt, const void *data, ULONG size)
{
    TRACE("%p, %#x, %p, %lu.\n", var, vt, data, size);

    if (!var)
        return E_POINTER;

    PropVariantInit(var);

    if (vt == VT_EMPTY || vt == VT_NULL)
    {
        var->vt = vt;
        return S_OK;
    }

    if (!data)
        return E_INVALIDARG;

    switch (vt)
    {
        case VT_UI4:
            if (size && size < sizeof(UINT32)) return E_INVALIDARG;
            var->vt = VT_UI4;
            var->ulVal = *(const UINT32 *)data;
            return S_OK;
        case VT_UI8:
            if (size && size < sizeof(UINT64)) return E_INVALIDARG;
            var->vt = VT_UI8;
            var->uhVal.QuadPart = *(const UINT64 *)data;
            return S_OK;
        case VT_I8:
            if (size && size < sizeof(INT64)) return E_INVALIDARG;
            var->vt = VT_I8;
            var->hVal.QuadPart = *(const INT64 *)data;
            return S_OK;
        case VT_R8:
            if (size && size < sizeof(double)) return E_INVALIDARG;
            var->vt = VT_R8;
            var->dblVal = *(const double *)data;
            return S_OK;
        case VT_CLSID:
            if (size && size < sizeof(GUID)) return E_INVALIDARG;
            if (!(var->puuid = CoTaskMemAlloc(sizeof(GUID))))
                return E_OUTOFMEMORY;
            *var->puuid = *(const GUID *)data;
            var->vt = VT_CLSID;
            return S_OK;
        case VT_LPWSTR:
        {
            const WCHAR *str = data;
            size_t len = (lstrlenW(str) + 1) * sizeof(WCHAR);
            if (!(var->pwszVal = CoTaskMemAlloc(len)))
                return E_OUTOFMEMORY;
            memcpy(var->pwszVal, str, len);
            var->vt = VT_LPWSTR;
            return S_OK;
        }
        case VT_VECTOR | VT_UI1:
            if (size)
            {
                if (!(var->caub.pElems = CoTaskMemAlloc(size)))
                    return E_OUTOFMEMORY;
                memcpy(var->caub.pElems, data, size);
            }
            var->caub.cElems = size;
            var->vt = VT_VECTOR | VT_UI1;
            return S_OK;
        case VT_UNKNOWN:
            var->vt = VT_UNKNOWN;
            var->punkVal = (IUnknown *)data;
            IUnknown_AddRef(var->punkVal);
            return S_OK;
        default:
            WARN("Unsupported VARTYPE %#x.\n", vt);
            return E_INVALIDARG;
    }
}

HRESULT WINAPI DestroyPropVariant(PROPVARIANT *var)
{
    TRACE("%p.\n", var);

    if (!var)
        return E_POINTER;

    return PropVariantClear(var);
}

HRESULT WINAPI PropVariantToStream(const PROPVARIANT *var, IStream *stream)
{
    ULONG written;
    UINT32 len;
    HRESULT hr;

    TRACE("%p, %p.\n", var, stream);

    if (!var || !stream)
        return E_INVALIDARG;

    if (FAILED(hr = IStream_Write(stream, &var->vt, sizeof(var->vt), &written)))
        return hr;

    switch (var->vt)
    {
        case VT_EMPTY:
        case VT_NULL:
            return S_OK;
        case VT_I4:
        case VT_UI4:
            return IStream_Write(stream, &var->ulVal, sizeof(var->ulVal), &written);
        case VT_I8:
        case VT_UI8:
            return IStream_Write(stream, &var->uhVal.QuadPart, sizeof(var->uhVal.QuadPart), &written);
        case VT_R8:
            return IStream_Write(stream, &var->dblVal, sizeof(var->dblVal), &written);
        case VT_CLSID:
            if (!var->puuid) return E_INVALIDARG;
            return IStream_Write(stream, var->puuid, sizeof(GUID), &written);
        case VT_LPWSTR:
            len = var->pwszVal ? (UINT32)((lstrlenW(var->pwszVal) + 1) * sizeof(WCHAR)) : 0;
            if (FAILED(hr = IStream_Write(stream, &len, sizeof(len), &written)))
                return hr;
            return len ? IStream_Write(stream, var->pwszVal, len, &written) : S_OK;
        case VT_VECTOR | VT_UI1:
            len = var->caub.cElems;
            if (FAILED(hr = IStream_Write(stream, &len, sizeof(len), &written)))
                return hr;
            return len ? IStream_Write(stream, var->caub.pElems, len, &written) : S_OK;
        default:
            FIXME("Unsupported VARTYPE %#x.\n", var->vt);
            return E_NOTIMPL;
    }
}

HRESULT WINAPI PropVariantFromStream(IStream *stream, PROPVARIANT *var)
{
    ULONG read_bytes;
    VARTYPE vt = VT_EMPTY;
    UINT32 len;
    HRESULT hr;

    TRACE("%p, %p.\n", stream, var);

    if (!stream || !var)
        return E_INVALIDARG;

    PropVariantInit(var);

    if (FAILED(hr = IStream_Read(stream, &vt, sizeof(vt), &read_bytes)) || read_bytes != sizeof(vt))
        return FAILED(hr) ? hr : E_FAIL;

    switch (vt)
    {
        case VT_EMPTY:
        case VT_NULL:
            var->vt = vt;
            return S_OK;
        case VT_I4:
        case VT_UI4:
            if (FAILED(hr = IStream_Read(stream, &var->ulVal, sizeof(var->ulVal), &read_bytes)) || read_bytes != sizeof(var->ulVal))
                return FAILED(hr) ? hr : E_FAIL;
            var->vt = vt;
            return S_OK;
        case VT_I8:
        case VT_UI8:
            if (FAILED(hr = IStream_Read(stream, &var->uhVal.QuadPart, sizeof(var->uhVal.QuadPart), &read_bytes)) || read_bytes != sizeof(var->uhVal.QuadPart))
                return FAILED(hr) ? hr : E_FAIL;
            var->vt = vt;
            return S_OK;
        case VT_R8:
            if (FAILED(hr = IStream_Read(stream, &var->dblVal, sizeof(var->dblVal), &read_bytes)) || read_bytes != sizeof(var->dblVal))
                return FAILED(hr) ? hr : E_FAIL;
            var->vt = vt;
            return S_OK;
        case VT_CLSID:
            if (!(var->puuid = CoTaskMemAlloc(sizeof(GUID))))
                return E_OUTOFMEMORY;
            if (FAILED(hr = IStream_Read(stream, var->puuid, sizeof(GUID), &read_bytes)) || read_bytes != sizeof(GUID))
            {
                CoTaskMemFree(var->puuid);
                var->puuid = NULL;
                return FAILED(hr) ? hr : E_FAIL;
            }
            var->vt = VT_CLSID;
            return S_OK;
        case VT_LPWSTR:
            if (FAILED(hr = IStream_Read(stream, &len, sizeof(len), &read_bytes)) || read_bytes != sizeof(len))
                return FAILED(hr) ? hr : E_FAIL;
            if (len)
            {
                if (!(var->pwszVal = CoTaskMemAlloc(len)))
                    return E_OUTOFMEMORY;
                if (FAILED(hr = IStream_Read(stream, var->pwszVal, len, &read_bytes)) || read_bytes != len)
                {
                    CoTaskMemFree(var->pwszVal);
                    var->pwszVal = NULL;
                    return FAILED(hr) ? hr : E_FAIL;
                }
            }
            var->vt = VT_LPWSTR;
            return S_OK;
        case VT_VECTOR | VT_UI1:
            if (FAILED(hr = IStream_Read(stream, &len, sizeof(len), &read_bytes)) || read_bytes != sizeof(len))
                return FAILED(hr) ? hr : E_FAIL;
            if (len)
            {
                if (!(var->caub.pElems = CoTaskMemAlloc(len)))
                    return E_OUTOFMEMORY;
                if (FAILED(hr = IStream_Read(stream, var->caub.pElems, len, &read_bytes)) || read_bytes != len)
                {
                    CoTaskMemFree(var->caub.pElems);
                    var->caub.pElems = NULL;
                    return FAILED(hr) ? hr : E_FAIL;
                }
            }
            var->caub.cElems = len;
            var->vt = VT_VECTOR | VT_UI1;
            return S_OK;
        default:
            FIXME("Unsupported VARTYPE %#x.\n", vt);
            return E_NOTIMPL;
    }
}

HRESULT WINAPI MFAppendCollection(IMFCollection *dest, IMFCollection *src)
{
    DWORD count = 0, i;
    HRESULT hr;

    TRACE("%p, %p.\n", dest, src);

    if (!dest || !src)
        return E_INVALIDARG;

    if (FAILED(hr = IMFCollection_GetElementCount(src, &count)))
        return hr;

    for (i = 0; i < count; ++i)
    {
        IUnknown *elem = NULL;
        if (FAILED(hr = IMFCollection_GetElement(src, i, &elem)))
            return hr;
        hr = IMFCollection_AddElement(dest, elem);
        if (elem)
            IUnknown_Release(elem);
        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

HRESULT WINAPI MFSerializeMediaTypeToStream(IMFMediaType *type, IStream *stream)
{
    TRACE("%p, %p.\n", type, stream);

    if (!type || !stream)
        return E_INVALIDARG;

    return MFSerializeAttributesToStream((IMFAttributes *)type, 0, stream);
}

HRESULT WINAPI MFDeserializeMediaTypeFromStream(IMFMediaType *type, IStream *stream)
{
    TRACE("%p, %p.\n", type, stream);

    if (!type || !stream)
        return E_INVALIDARG;

    return MFDeserializeAttributesFromStream((IMFAttributes *)type, 0, stream);
}

HRESULT WINAPI MFSerializeEvent(IMFMediaEvent *event, DWORD flags, IStream *stream)
{
    MediaEventType type = MEUnknown;
    GUID ext_type = {0};
    HRESULT status = S_OK, hr;
    PROPVARIANT value;
    ULONG written;

    TRACE("%p, %#lx, %p.\n", event, flags, stream);

    if (!event || !stream)
        return E_INVALIDARG;

    PropVariantInit(&value);
    if (FAILED(hr = IMFMediaEvent_GetType(event, &type)))
        return hr;
    if (FAILED(hr = IMFMediaEvent_GetExtendedType(event, &ext_type)))
        return hr;
    if (FAILED(hr = IMFMediaEvent_GetStatus(event, &status)))
        return hr;
    if (FAILED(hr = IMFMediaEvent_GetValue(event, &value)))
        return hr;

    if (SUCCEEDED(hr))
        hr = IStream_Write(stream, &type, sizeof(type), &written);
    if (SUCCEEDED(hr))
        hr = IStream_Write(stream, &ext_type, sizeof(ext_type), &written);
    if (SUCCEEDED(hr))
        hr = IStream_Write(stream, &status, sizeof(status), &written);
    if (SUCCEEDED(hr))
        hr = PropVariantToStream(&value, stream);
    if (SUCCEEDED(hr))
        hr = MFSerializeAttributesToStream((IMFAttributes *)event, flags, stream);

    PropVariantClear(&value);
    return hr;
}

HRESULT WINAPI MFDeserializeEvent(IMFMediaEvent *event, DWORD flags, IStream *stream)
{
    MediaEventType type = MEUnknown;
    GUID ext_type = {0};
    HRESULT status = S_OK, hr;
    PROPVARIANT value;
    ULONG read_bytes;

    TRACE("%p, %#lx, %p.\n", event, flags, stream);

    if (!event || !stream)
        return E_INVALIDARG;

    PropVariantInit(&value);
    if (FAILED(hr = IStream_Read(stream, &type, sizeof(type), &read_bytes)) || read_bytes != sizeof(type))
        return FAILED(hr) ? hr : E_FAIL;
    if (FAILED(hr = IStream_Read(stream, &ext_type, sizeof(ext_type), &read_bytes)) || read_bytes != sizeof(ext_type))
        return FAILED(hr) ? hr : E_FAIL;
    if (FAILED(hr = IStream_Read(stream, &status, sizeof(status), &read_bytes)) || read_bytes != sizeof(status))
        return FAILED(hr) ? hr : E_FAIL;
    if (FAILED(hr = PropVariantFromStream(stream, &value)))
        return hr;

    hr = MFDeserializeAttributesFromStream((IMFAttributes *)event, flags, stream);
    PropVariantClear(&value);
    return hr;
}

HRESULT WINAPI MFSerializePresentationDescriptor(IMFPresentationDescriptor *pd, DWORD *size, BYTE **data)
{
    DWORD stream_count = 0, i;
    IStream *stream = NULL;
    HGLOBAL hglobal = NULL;
    STATSTG stat;
    void *ptr;
    ULONG written;
    HRESULT hr;

    TRACE("%p, %p, %p.\n", pd, size, data);

    if (!pd || !size || !data)
        return E_INVALIDARG;

    *size = 0;
    *data = NULL;

    if (FAILED(hr = CreateStreamOnHGlobal(NULL, TRUE, &stream)))
        return hr;

    hr = MFSerializeAttributesToStream((IMFAttributes *)pd, 0, stream);
    if (SUCCEEDED(hr))
        hr = IMFPresentationDescriptor_GetStreamDescriptorCount(pd, &stream_count);
    if (SUCCEEDED(hr))
        hr = IStream_Write(stream, &stream_count, sizeof(stream_count), &written);

    for (i = 0; SUCCEEDED(hr) && i < stream_count; ++i)
    {
        IMFStreamDescriptor *sd = NULL;
        IMFMediaTypeHandler *handler = NULL;
        DWORD stream_id = 0, type_count = 0, j;
        BOOL selected = FALSE;

        hr = IMFPresentationDescriptor_GetStreamDescriptorByIndex(pd, i, &selected, &sd);
        if (SUCCEEDED(hr))
            hr = IMFStreamDescriptor_GetStreamIdentifier(sd, &stream_id);
        if (SUCCEEDED(hr))
            hr = IStream_Write(stream, &stream_id, sizeof(stream_id), &written);
        if (SUCCEEDED(hr))
            hr = IStream_Write(stream, &selected, sizeof(selected), &written);
        if (SUCCEEDED(hr))
            hr = MFSerializeAttributesToStream((IMFAttributes *)sd, 0, stream);
        if (SUCCEEDED(hr))
            hr = IMFStreamDescriptor_GetMediaTypeHandler(sd, &handler);
        if (SUCCEEDED(hr))
            hr = IMFMediaTypeHandler_GetMediaTypeCount(handler, &type_count);
        if (SUCCEEDED(hr))
            hr = IStream_Write(stream, &type_count, sizeof(type_count), &written);
        for (j = 0; SUCCEEDED(hr) && j < type_count; ++j)
        {
            IMFMediaType *mt = NULL;
            hr = IMFMediaTypeHandler_GetMediaTypeByIndex(handler, j, &mt);
            if (SUCCEEDED(hr))
                hr = MFSerializeMediaTypeToStream(mt, stream);
            if (mt)
                IMFMediaType_Release(mt);
        }
        if (handler)
            IMFMediaTypeHandler_Release(handler);
        if (sd)
            IMFStreamDescriptor_Release(sd);
    }

    if (SUCCEEDED(hr))
        hr = IStream_Stat(stream, &stat, STATFLAG_NONAME);
    if (SUCCEEDED(hr))
        hr = GetHGlobalFromStream(stream, &hglobal);
    if (SUCCEEDED(hr))
    {
        DWORD total = (DWORD)stat.cbSize.QuadPart;
        if (!(*data = CoTaskMemAlloc(total)))
            hr = E_OUTOFMEMORY;
        else if ((ptr = GlobalLock(hglobal)))
        {
            memcpy(*data, ptr, total);
            GlobalUnlock(hglobal);
            *size = total;
        }
        else
        {
            CoTaskMemFree(*data);
            *data = NULL;
            hr = E_FAIL;
        }
    }

    IStream_Release(stream);
    return hr;
}

HRESULT WINAPI MFDeserializePresentationDescriptor(DWORD size, BYTE *data, IMFPresentationDescriptor **pd)
{
    IMFStreamDescriptor **sds = NULL;
    BOOL *selected_arr = NULL;
    DWORD stream_count = 0, i;
    IStream *stream = NULL;
    HGLOBAL hglobal = NULL;
    void *ptr;
    ULONG read_bytes;
    HRESULT hr;

    TRACE("%lu, %p, %p.\n", size, data, pd);

    if (!size || !data || !pd)
        return E_INVALIDARG;

    *pd = NULL;

    if (!(hglobal = GlobalAlloc(GMEM_MOVEABLE, size)))
        return E_OUTOFMEMORY;

    if ((ptr = GlobalLock(hglobal)))
    {
        memcpy(ptr, data, size);
        GlobalUnlock(hglobal);
    }

    if (FAILED(hr = CreateStreamOnHGlobal(hglobal, TRUE, &stream)))
    {
        GlobalFree(hglobal);
        return hr;
    }

    {
        IMFAttributes *pd_attrs = NULL;
        hr = MFCreateAttributes(&pd_attrs, 0);
        if (SUCCEEDED(hr))
            hr = MFDeserializeAttributesFromStream(pd_attrs, 0, stream);
        if (SUCCEEDED(hr))
            hr = IStream_Read(stream, &stream_count, sizeof(stream_count), &read_bytes);
        if (SUCCEEDED(hr) && read_bytes != sizeof(stream_count))
            hr = E_FAIL;

        if (SUCCEEDED(hr) && stream_count)
        {
            sds = calloc(stream_count, sizeof(*sds));
            selected_arr = calloc(stream_count, sizeof(*selected_arr));
            if (!sds || !selected_arr)
                hr = E_OUTOFMEMORY;
        }

        for (i = 0; SUCCEEDED(hr) && i < stream_count; ++i)
        {
            DWORD stream_id = 0, type_count = 0, j;
            IMFMediaType **types = NULL;
            IMFAttributes *sd_attrs = NULL;

            hr = IStream_Read(stream, &stream_id, sizeof(stream_id), &read_bytes);
            if (SUCCEEDED(hr))
                hr = IStream_Read(stream, &selected_arr[i], sizeof(BOOL), &read_bytes);
            if (SUCCEEDED(hr))
                hr = MFCreateAttributes(&sd_attrs, 0);
            if (SUCCEEDED(hr))
                hr = MFDeserializeAttributesFromStream(sd_attrs, 0, stream);
            if (SUCCEEDED(hr))
                hr = IStream_Read(stream, &type_count, sizeof(type_count), &read_bytes);
            if (SUCCEEDED(hr) && type_count)
            {
                if (!(types = calloc(type_count, sizeof(*types))))
                    hr = E_OUTOFMEMORY;
                for (j = 0; SUCCEEDED(hr) && j < type_count; ++j)
                {
                    hr = MFCreateMediaType(&types[j]);
                    if (SUCCEEDED(hr))
                        hr = MFDeserializeMediaTypeFromStream(types[j], stream);
                }
            }
            if (SUCCEEDED(hr))
                hr = MFCreateStreamDescriptor(stream_id, type_count, types, &sds[i]);
            if (SUCCEEDED(hr) && sd_attrs)
                IMFAttributes_CopyAllItems(sd_attrs, (IMFAttributes *)sds[i]);

            if (types)
            {
                for (j = 0; j < type_count; ++j)
                    if (types[j]) IMFMediaType_Release(types[j]);
                free(types);
            }
            if (sd_attrs)
                IMFAttributes_Release(sd_attrs);
        }

        if (SUCCEEDED(hr))
            hr = MFCreatePresentationDescriptor(stream_count, sds, pd);
        if (SUCCEEDED(hr) && pd_attrs)
            IMFAttributes_CopyAllItems(pd_attrs, (IMFAttributes *)*pd);
        for (i = 0; SUCCEEDED(hr) && i < stream_count; ++i)
        {
            if (selected_arr[i])
                IMFPresentationDescriptor_SelectStream(*pd, i);
        }

        if (pd_attrs)
            IMFAttributes_Release(pd_attrs);
    }

    if (sds)
    {
        for (i = 0; i < stream_count; ++i)
            if (sds[i]) IMFStreamDescriptor_Release(sds[i]);
        free(sds);
    }
    free(selected_arr);
    IStream_Release(stream);
    return hr;
}

/* =========================================================================
 * Video, Audio & Media Type Helpers (also imported by evr.dll)
 * ========================================================================= */

HRESULT WINAPI MFConvertColorInfoFromDXVA(MFVIDEOFORMAT *video_format, DWORD dxva_info)
{
    struct
    {
        UINT SampleFormat           : 8;
        UINT VideoChromaSubsampling : 4;
        UINT NominalRange           : 3;
        UINT VideoTransferMatrix    : 3;
        UINT VideoLighting          : 4;
        UINT VideoPrimaries         : 5;
        UINT VideoTransferFunction  : 5;
    } *dxva_format = (void *)&dxva_info;

    TRACE("%p, %#lx.\n", video_format, dxva_info);

    if (!video_format)
        return E_POINTER;

    video_format->videoInfo.InterlaceMode = dxva_format->SampleFormat;
    video_format->videoInfo.SourceChromaSubsampling = dxva_format->VideoChromaSubsampling;
    video_format->videoInfo.NominalRange = dxva_format->NominalRange;
    video_format->videoInfo.TransferMatrix = dxva_format->VideoTransferMatrix;
    video_format->videoInfo.SourceLighting = dxva_format->VideoLighting;
    video_format->videoInfo.ColorPrimaries = dxva_format->VideoPrimaries;
    video_format->videoInfo.TransferFunction = dxva_format->VideoTransferFunction;

    return S_OK;
}

static float fp16_to_fp32(WORD h)
{
    UINT32 sign = ((UINT32)(h & 0x8000)) << 16;
    UINT32 exp = (h >> 10) & 0x1f;
    UINT32 mant = h & 0x03ff;
    UINT32 bits;
    float f;

    if (exp == 0)
    {
        if (mant == 0)
        {
            bits = sign;
        }
        else
        {
            exp = 127 - 14;
            while (!(mant & 0x0400))
            {
                mant <<= 1;
                exp--;
            }
            mant &= 0x03ff;
            bits = sign | (exp << 23) | (mant << 13);
        }
    }
    else if (exp == 31)
    {
        bits = sign | 0x7f800000 | (mant << 13);
    }
    else
    {
        bits = sign | ((exp + (127 - 15)) << 23) | (mant << 13);
    }

    memcpy(&f, &bits, sizeof(f));
    return f;
}

static WORD fp32_to_fp16(float f)
{
    UINT32 bits;
    UINT32 sign, exp, mant;

    memcpy(&bits, &f, sizeof(bits));
    sign = (bits >> 16) & 0x8000;
    exp = (bits >> 23) & 0xff;
    mant = bits & 0x007fffff;

    if (exp == 0xff)
    {
        if (mant)
            return (WORD)(sign | 0x7e00 | (mant >> 13));
        return (WORD)(sign | 0x7c00);
    }

    if (exp > 127 + 15)
        return (WORD)(sign | 0x7c00);

    if (exp < 127 - 14)
    {
        int shift = (127 - 14) - (int)exp;
        if (shift > 24)
            return (WORD)sign;
        mant |= 0x00800000;
        return (WORD)(sign | (mant >> (shift + 13)));
    }

    return (WORD)(sign | ((exp - (127 - 15)) << 10) | (mant >> 13));
}

HRESULT WINAPI MFConvertFromFP16Array(float *dest, const WORD *src, DWORD count)
{
    DWORD i;

    TRACE("%p, %p, %lu.\n", dest, src, count);

    if (!dest || !src)
        return E_POINTER;

    for (i = 0; i < count; ++i)
        dest[i] = fp16_to_fp32(src[i]);

    return S_OK;
}

HRESULT WINAPI MFConvertToFP16Array(WORD *dest, const float *src, DWORD count)
{
    DWORD i;

    TRACE("%p, %p, %lu.\n", dest, src, count);

    if (!dest || !src)
        return E_POINTER;

    for (i = 0; i < count; ++i)
        dest[i] = fp32_to_fp16(src[i]);

    return S_OK;
}

DWORD WINAPI MFGetUncompressedVideoFormat(const MFVIDEOFORMAT *video_format)
{
    TRACE("%p.\n", video_format);

    if (!video_format)
        return 0;

    if (video_format->surfaceInfo.Format)
        return video_format->surfaceInfo.Format;

    if (!memcmp(&video_format->guidFormat.Data2, &MFVideoFormat_Base.Data2,
            sizeof(GUID) - sizeof(DWORD)))
        return video_format->guidFormat.Data1;

    return 0;
}

HRESULT WINAPI MFInitVideoFormat(MFVIDEOFORMAT *video_format, MFStandardVideoFormat type)
{
    TRACE("%p, %u.\n", video_format, type);

    if (!video_format)
        return E_INVALIDARG;

    memset(video_format, 0, sizeof(*video_format));
    video_format->dwSize = sizeof(*video_format);

    switch (type)
    {
        case MFStdVideoFormat_NTSC:
        case MFStdVideoFormat_ATSC_SD480i:
        case MFStdVideoFormat_DV_NTSC:
            video_format->videoInfo.dwWidth = 720;
            video_format->videoInfo.dwHeight = 480;
            video_format->videoInfo.PixelAspectRatio.Numerator = 10;
            video_format->videoInfo.PixelAspectRatio.Denominator = 11;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_FieldInterleavedLowerFirst;
            video_format->videoInfo.FramesPerSecond.Numerator = 30000;
            video_format->videoInfo.FramesPerSecond.Denominator = 1001;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT601;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_SMPTE170M;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        case MFStdVideoFormat_PAL:
        case MFStdVideoFormat_DV_PAL:
            video_format->videoInfo.dwWidth = 720;
            video_format->videoInfo.dwHeight = 576;
            video_format->videoInfo.PixelAspectRatio.Numerator = 12;
            video_format->videoInfo.PixelAspectRatio.Denominator = 11;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_FieldInterleavedUpperFirst;
            video_format->videoInfo.FramesPerSecond.Numerator = 25;
            video_format->videoInfo.FramesPerSecond.Denominator = 1;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT601;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_BT470_2_SysBG;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        case MFStdVideoFormat_DVD_NTSC:
            video_format->videoInfo.dwWidth = 720;
            video_format->videoInfo.dwHeight = 480;
            video_format->videoInfo.PixelAspectRatio.Numerator = 8;
            video_format->videoInfo.PixelAspectRatio.Denominator = 9;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_FieldInterleavedUpperFirst;
            video_format->videoInfo.FramesPerSecond.Numerator = 30000;
            video_format->videoInfo.FramesPerSecond.Denominator = 1001;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT601;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_SMPTE170M;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        case MFStdVideoFormat_DVD_PAL:
            video_format->videoInfo.dwWidth = 720;
            video_format->videoInfo.dwHeight = 576;
            video_format->videoInfo.PixelAspectRatio.Numerator = 16;
            video_format->videoInfo.PixelAspectRatio.Denominator = 15;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_FieldInterleavedUpperFirst;
            video_format->videoInfo.FramesPerSecond.Numerator = 25;
            video_format->videoInfo.FramesPerSecond.Denominator = 1;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT601;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_BT470_2_SysBG;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        case MFStdVideoFormat_ATSC_HD720p:
            video_format->videoInfo.dwWidth = 1280;
            video_format->videoInfo.dwHeight = 720;
            video_format->videoInfo.PixelAspectRatio.Numerator = 1;
            video_format->videoInfo.PixelAspectRatio.Denominator = 1;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_Progressive;
            video_format->videoInfo.FramesPerSecond.Numerator = 60000;
            video_format->videoInfo.FramesPerSecond.Denominator = 1001;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT709;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_BT709;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        case MFStdVideoFormat_ATSC_HD1080i:
            video_format->videoInfo.dwWidth = 1920;
            video_format->videoInfo.dwHeight = 1080;
            video_format->videoInfo.PixelAspectRatio.Numerator = 1;
            video_format->videoInfo.PixelAspectRatio.Denominator = 1;
            video_format->videoInfo.InterlaceMode = MFVideoInterlace_FieldInterleavedUpperFirst;
            video_format->videoInfo.FramesPerSecond.Numerator = 30000;
            video_format->videoInfo.FramesPerSecond.Denominator = 1001;
            video_format->videoInfo.TransferMatrix = MFVideoTransferMatrix_BT709;
            video_format->videoInfo.ColorPrimaries = MFVideoPrimaries_BT709;
            video_format->videoInfo.TransferFunction = MFVideoTransFunc_709;
            video_format->videoInfo.NominalRange = MFNominalRange_16_235;
            break;
        default:
            return E_INVALIDARG;
    }

    video_format->videoInfo.GeometricAperture.Area.cx = video_format->videoInfo.dwWidth;
    video_format->videoInfo.GeometricAperture.Area.cy = video_format->videoInfo.dwHeight;
    video_format->videoInfo.MinimumDisplayAperture = video_format->videoInfo.GeometricAperture;
    return S_OK;
}

HRESULT WINAPI MFCreateVideoMediaTypeFromBitMapInfoHeaderEx(const BITMAPINFOHEADER *bmih,
        UINT32 cb_bmih, DWORD par_x, DWORD par_y, MFVideoInterlaceMode interlace_mode,
        QWORD video_flags, DWORD fps_num, DWORD fps_den, DWORD max_bitrate,
        IMFVideoMediaType **video_type)
{
    IMFMediaType *mt = NULL;
    GUID subtype;
    DWORD fourcc;
    LONG width, height;
    HRESULT hr;

    TRACE("%p, %u, %lu, %lu, %u, %I64x, %lu, %lu, %lu, %p.\n", bmih, cb_bmih, par_x, par_y,
            interlace_mode, video_flags, fps_num, fps_den, max_bitrate, video_type);

    if (!bmih || !video_type || cb_bmih < sizeof(*bmih))
        return E_INVALIDARG;

    *video_type = NULL;

    width = bmih->biWidth;
    height = bmih->biHeight < 0 ? -bmih->biHeight : bmih->biHeight;
    if (width <= 0 || height <= 0)
        return E_INVALIDARG;

    if (bmih->biCompression == BI_RGB || bmih->biCompression == BI_BITFIELDS)
    {
        switch (bmih->biBitCount)
        {
            case 8:  subtype = MFVideoFormat_RGB8; break;
            case 16: subtype = (bmih->biCompression == BI_BITFIELDS) ? MFVideoFormat_RGB565 : MFVideoFormat_RGB555; break;
            case 24: subtype = MFVideoFormat_RGB24; break;
            case 32: subtype = MFVideoFormat_RGB32; break;
            default: return E_INVALIDARG;
        }
        fourcc = subtype.Data1;
    }
    else
    {
        subtype = MFVideoFormat_Base;
        subtype.Data1 = bmih->biCompression;
        fourcc = bmih->biCompression;
    }

    if (FAILED(hr = MFCreateMediaType(&mt)))
        return hr;

    IMFMediaType_SetGUID(mt, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    IMFMediaType_SetGUID(mt, &MF_MT_SUBTYPE, &subtype);
    IMFMediaType_SetUINT64(mt, &MF_MT_FRAME_SIZE, ((UINT64)width << 32) | (UINT32)height);
    if (par_x && par_y)
        IMFMediaType_SetUINT64(mt, &MF_MT_PIXEL_ASPECT_RATIO, ((UINT64)par_x << 32) | par_y);
    IMFMediaType_SetUINT32(mt, &MF_MT_INTERLACE_MODE, interlace_mode);
    if (fps_num && fps_den)
        IMFMediaType_SetUINT64(mt, &MF_MT_FRAME_RATE, ((UINT64)fps_num << 32) | fps_den);
    if (max_bitrate)
        IMFMediaType_SetUINT32(mt, &MF_MT_AVG_BITRATE, max_bitrate);
    {
        LONG stride = 0;
        if (SUCCEEDED(MFGetStrideForBitmapInfoHeader(fourcc, width, &stride)))
        {
            if (bmih->biHeight > 0 && (bmih->biCompression == BI_RGB || bmih->biCompression == BI_BITFIELDS))
                stride = -stride;
            IMFMediaType_SetUINT32(mt, &MF_MT_DEFAULT_STRIDE, (UINT32)stride);
        }
    }

    hr = IMFMediaType_QueryInterface(mt, &IID_IMFVideoMediaType, (void **)video_type);
    IMFMediaType_Release(mt);
    return hr;
}

HRESULT WINAPI MFCreateVideoMediaTypeFromBitMapInfoHeader(const BITMAPINFOHEADER *bmih,
        DWORD par_x, DWORD par_y, MFVideoInterlaceMode interlace_mode, QWORD video_flags,
        QWORD fps_num, QWORD fps_den, DWORD max_bitrate, IMFVideoMediaType **video_type)
{
    TRACE("%p, %lu, %lu, %u, %I64x, %I64u, %I64u, %lu, %p.\n", bmih, par_x, par_y,
            interlace_mode, video_flags, fps_num, fps_den, max_bitrate, video_type);

    if (!bmih || !video_type)
        return E_INVALIDARG;

    return MFCreateVideoMediaTypeFromBitMapInfoHeaderEx(bmih, bmih->biSize ? bmih->biSize : sizeof(*bmih),
            par_x, par_y, interlace_mode, video_flags, (DWORD)fps_num, (DWORD)fps_den, max_bitrate, video_type);
}

HRESULT WINAPI MFCreateVideoMediaTypeFromVideoInfoHeader2(const VIDEOINFOHEADER2 *vih2,
        DWORD size, QWORD add_video_flags, const GUID *subtype, IMFVideoMediaType **video_type)
{
    IMFMediaType *mt = NULL;
    HRESULT hr;

    TRACE("%p, %lu, %I64x, %s, %p.\n", vih2, size, add_video_flags, debugstr_guid(subtype), video_type);

    if (!vih2 || !video_type || size < sizeof(VIDEOINFOHEADER2))
        return E_INVALIDARG;

    *video_type = NULL;

    if (FAILED(hr = MFCreateMediaType(&mt)))
        return hr;

    hr = MFInitMediaTypeFromVideoInfoHeader2(mt, (const VIDEOINFOHEADER2 *)vih2, size, subtype);
    if (SUCCEEDED(hr))
        hr = IMFMediaType_QueryInterface(mt, &IID_IMFVideoMediaType, (void **)video_type);

    IMFMediaType_Release(mt);
    return hr;
}

HRESULT WINAPI MFCalculateBitmapImageSize(const BITMAPINFOHEADER *bmih, UINT32 cb_bmih,
        UINT32 *image_size, BOOL *known)
{
    DWORD fourcc;
    UINT32 width, height;
    GUID subtype;
    HRESULT hr;

    TRACE("%p, %u, %p, %p.\n", bmih, cb_bmih, image_size, known);

    if (!bmih || !image_size || cb_bmih < sizeof(*bmih))
        return E_INVALIDARG;

    if (known)
        *known = FALSE;
    *image_size = 0;

    if (bmih->biWidth <= 0 || bmih->biHeight == 0)
        return E_INVALIDARG;

    width = (UINT32)bmih->biWidth;
    height = (UINT32)(bmih->biHeight < 0 ? -bmih->biHeight : bmih->biHeight);

    if (bmih->biCompression == BI_RGB || bmih->biCompression == BI_BITFIELDS)
    {
        UINT32 stride = ((width * bmih->biBitCount + 31) / 32) * 4;
        *image_size = stride * height;
        if (known)
            *known = TRUE;
        return S_OK;
    }

    fourcc = bmih->biCompression;
    subtype = MFVideoFormat_Base;
    subtype.Data1 = fourcc;
    hr = MFCalculateImageSize(&subtype, width, height, image_size);
    if (SUCCEEDED(hr))
    {
        if (known)
            *known = TRUE;
        return S_OK;
    }

    if (bmih->biSizeImage)
    {
        *image_size = bmih->biSizeImage;
        return S_OK;
    }

    return MF_E_INVALIDMEDIATYPE;
}

HRESULT WINAPI MFValidateMediaTypeSize(GUID format_type, UINT8 *block, UINT32 size)
{
    TRACE("%s, %p, %u.\n", debugstr_guid(&format_type), block, size);

    if (!block && size)
        return E_INVALIDARG;

    if (IsEqualGUID(&format_type, &FORMAT_VideoInfo))
        return size >= sizeof(VIDEOINFOHEADER) ? S_OK : MF_E_INVALIDMEDIATYPE;
    if (IsEqualGUID(&format_type, &FORMAT_VideoInfo2))
        return size >= sizeof(VIDEOINFOHEADER2) ? S_OK : MF_E_INVALIDMEDIATYPE;
    if (IsEqualGUID(&format_type, &FORMAT_WaveFormatEx))
    {
        const WAVEFORMATEX *wfx = (const WAVEFORMATEX *)block;
        if (size < sizeof(PCMWAVEFORMAT))
            return MF_E_INVALIDMEDIATYPE;
        if (size >= sizeof(WAVEFORMATEX) && size < sizeof(WAVEFORMATEX) + wfx->cbSize)
            return MF_E_INVALIDMEDIATYPE;
        return S_OK;
    }
    if (IsEqualGUID(&format_type, &FORMAT_MPEGVideo))
        return size >= sizeof(MPEG1VIDEOINFO) ? S_OK : MF_E_INVALIDMEDIATYPE;
    if (IsEqualGUID(&format_type, &FORMAT_MPEG2Video))
        return size >= sizeof(MPEG2VIDEOINFO) ? S_OK : MF_E_INVALIDMEDIATYPE;
    if (IsEqualGUID(&format_type, &FORMAT_MFVideoFormat))
        return size >= sizeof(MFVIDEOFORMAT) ? S_OK : MF_E_INVALIDMEDIATYPE;

    return S_OK;
}

DWORD WINAPI FormatTagFromWfx(const WAVEFORMATEX *wfx)
{
    TRACE("%p.\n", wfx);

    if (!wfx)
        return 0;

    if (wfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wfx->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX))
        return ((const WAVEFORMATEXTENSIBLE *)wfx)->SubFormat.Data1;

    return wfx->wFormatTag;
}

HRESULT WINAPI ValidateWaveFormat(const WAVEFORMATEX *wfx)
{
    TRACE("%p.\n", wfx);

    if (!wfx)
        return E_POINTER;

    if (!wfx->nChannels || !wfx->nSamplesPerSec)
        return MF_E_INVALIDMEDIATYPE;

    if (wfx->wFormatTag == WAVE_FORMAT_PCM || wfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
    {
        if (!wfx->wBitsPerSample || !wfx->nBlockAlign)
            return MF_E_INVALIDMEDIATYPE;
        if (wfx->nBlockAlign != (wfx->nChannels * wfx->wBitsPerSample) / 8)
            return MF_E_INVALIDMEDIATYPE;
    }

    return S_OK;
}

HRESULT WINAPI GetAMSubtypeFromD3DFormat(GUID *subtype, DWORD d3dformat)
{
    TRACE("%p, %#lx.\n", subtype, d3dformat);

    if (!subtype)
        return E_POINTER;

    switch (d3dformat)
    {
        case D3DFMT_R8G8B8:      *subtype = MEDIASUBTYPE_RGB24; return S_OK;
        case D3DFMT_X8R8G8B8:    *subtype = MEDIASUBTYPE_RGB32; return S_OK;
        case D3DFMT_A8R8G8B8:    *subtype = MEDIASUBTYPE_ARGB32; return S_OK;
        case D3DFMT_R5G6B5:      *subtype = MEDIASUBTYPE_RGB565; return S_OK;
        case D3DFMT_X1R5G5B5:    *subtype = MEDIASUBTYPE_RGB555; return S_OK;
        case D3DFMT_P8:          *subtype = MEDIASUBTYPE_RGB8; return S_OK;
        default:
            *subtype = MFVideoFormat_Base;
            subtype->Data1 = d3dformat;
            return S_OK;
    }
}

DWORD WINAPI GetD3DFormatFromMFSubtype(const GUID *subtype)
{
    TRACE("%s.\n", debugstr_guid(subtype));

    if (!subtype)
        return D3DFMT_UNKNOWN;

    if (IsEqualGUID(subtype, &MFVideoFormat_RGB32) || IsEqualGUID(subtype, &MEDIASUBTYPE_RGB32))
        return D3DFMT_X8R8G8B8;
    if (IsEqualGUID(subtype, &MFVideoFormat_ARGB32) || IsEqualGUID(subtype, &MEDIASUBTYPE_ARGB32))
        return D3DFMT_A8R8G8B8;
    if (IsEqualGUID(subtype, &MFVideoFormat_RGB24) || IsEqualGUID(subtype, &MEDIASUBTYPE_RGB24))
        return D3DFMT_R8G8B8;
    if (IsEqualGUID(subtype, &MFVideoFormat_RGB565) || IsEqualGUID(subtype, &MEDIASUBTYPE_RGB565))
        return D3DFMT_R5G6B5;
    if (IsEqualGUID(subtype, &MFVideoFormat_RGB555) || IsEqualGUID(subtype, &MEDIASUBTYPE_RGB555))
        return D3DFMT_X1R5G5B5;
    if (IsEqualGUID(subtype, &MFVideoFormat_RGB8) || IsEqualGUID(subtype, &MEDIASUBTYPE_RGB8))
        return D3DFMT_P8;

    if (!memcmp(&subtype->Data2, &MFVideoFormat_Base.Data2, sizeof(GUID) - sizeof(DWORD)))
        return subtype->Data1;

    return D3DFMT_UNKNOWN;
}

HRESULT WINAPI MFIsBottomUpFormat(REFGUID subtype, BOOL *bottom_up)
{
    TRACE("%s, %p.\n", debugstr_guid(subtype), bottom_up);

    if (!subtype || !bottom_up)
        return E_INVALIDARG;

    if (IsEqualGUID(subtype, &MFVideoFormat_RGB32) ||
        IsEqualGUID(subtype, &MFVideoFormat_ARGB32) ||
        IsEqualGUID(subtype, &MFVideoFormat_RGB24) ||
        IsEqualGUID(subtype, &MFVideoFormat_RGB565) ||
        IsEqualGUID(subtype, &MFVideoFormat_RGB555) ||
        IsEqualGUID(subtype, &MFVideoFormat_RGB8))
    {
        *bottom_up = TRUE;
    }
    else
    {
        *bottom_up = FALSE;
    }

    return S_OK;
}

HRESULT WINAPI MFCreateMediaTypeFromProperties(IUnknown *props, IMFMediaType **type)
{
    IMFAttributes *attrs = NULL;
    HRESULT hr;

    TRACE("%p, %p.\n", props, type);

    if (!props || !type)
        return E_INVALIDARG;

    *type = NULL;

    if (FAILED(hr = MFCreateMediaType(type)))
        return hr;

    if (SUCCEEDED(IUnknown_QueryInterface(props, &IID_IMFAttributes, (void **)&attrs)))
    {
        hr = IMFAttributes_CopyAllItems(attrs, (IMFAttributes *)*type);
        IMFAttributes_Release(attrs);
    }

    if (FAILED(hr))
    {
        IMFMediaType_Release(*type);
        *type = NULL;
    }

    return hr;
}

HRESULT WINAPI MFCreatePropertiesFromMediaType(IMFMediaType *type, REFIID riid, void **props)
{
    IPropertyStore *store = NULL;
    HRESULT hr;

    TRACE("%p, %s, %p.\n", type, debugstr_guid(riid), props);

    if (!type || !riid || !props)
        return E_INVALIDARG;

    *props = NULL;

    if (FAILED(hr = CreatePropertyStore(&store)))
        return hr;

    hr = IPropertyStore_QueryInterface(store, riid, props);
    IPropertyStore_Release(store);
    return hr;
}

/* =========================================================================
 * Buffer, Sample & ByteStream Wrappers
 * ========================================================================= */

struct buffer_wrapper
{
    IMFMediaBuffer IMFMediaBuffer_iface;
    LONG ref;
    IMFMediaBuffer *inner;
    DWORD offset;
    DWORD max_length;
    DWORD current_length;
};

static struct buffer_wrapper *impl_from_buffer_wrapper(IMFMediaBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct buffer_wrapper, IMFMediaBuffer_iface);
}

static HRESULT WINAPI buffer_wrapper_QueryInterface(IMFMediaBuffer *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IMFMediaBuffer) || IsEqualIID(riid, &IID_IUnknown))
    {
        *out = iface;
        IMFMediaBuffer_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_wrapper_AddRef(IMFMediaBuffer *iface)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    return InterlockedIncrement(&buf->ref);
}

static ULONG WINAPI buffer_wrapper_Release(IMFMediaBuffer *iface)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    ULONG ref = InterlockedDecrement(&buf->ref);
    if (!ref)
    {
        IMFMediaBuffer_Release(buf->inner);
        free(buf);
    }
    return ref;
}

static HRESULT WINAPI buffer_wrapper_Lock(IMFMediaBuffer *iface, BYTE **data, DWORD *max_len, DWORD *cur_len)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    BYTE *inner_data = NULL;
    DWORD inner_max = 0, inner_cur = 0;
    HRESULT hr;

    if (!data)
        return E_POINTER;

    if (FAILED(hr = IMFMediaBuffer_Lock(buf->inner, &inner_data, &inner_max, &inner_cur)))
        return hr;

    *data = inner_data + buf->offset;
    if (max_len)
        *max_len = buf->max_length;
    if (cur_len)
        *cur_len = buf->current_length;

    return S_OK;
}

static HRESULT WINAPI buffer_wrapper_Unlock(IMFMediaBuffer *iface)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    return IMFMediaBuffer_Unlock(buf->inner);
}

static HRESULT WINAPI buffer_wrapper_GetCurrentLength(IMFMediaBuffer *iface, DWORD *cur_len)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    if (!cur_len)
        return E_POINTER;
    *cur_len = buf->current_length;
    return S_OK;
}

static HRESULT WINAPI buffer_wrapper_SetCurrentLength(IMFMediaBuffer *iface, DWORD cur_len)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    if (cur_len > buf->max_length)
        return E_INVALIDARG;
    buf->current_length = cur_len;
    return S_OK;
}

static HRESULT WINAPI buffer_wrapper_GetMaxLength(IMFMediaBuffer *iface, DWORD *max_len)
{
    struct buffer_wrapper *buf = impl_from_buffer_wrapper(iface);
    if (!max_len)
        return E_POINTER;
    *max_len = buf->max_length;
    return S_OK;
}

static const IMFMediaBufferVtbl buffer_wrapper_vtbl =
{
    buffer_wrapper_QueryInterface,
    buffer_wrapper_AddRef,
    buffer_wrapper_Release,
    buffer_wrapper_Lock,
    buffer_wrapper_Unlock,
    buffer_wrapper_GetCurrentLength,
    buffer_wrapper_SetCurrentLength,
    buffer_wrapper_GetMaxLength,
};

HRESULT WINAPI MFCreateMediaBufferWrapper(IMFMediaBuffer *buffer, DWORD offset, DWORD length, IMFMediaBuffer **out)
{
    struct buffer_wrapper *wrapper;
    DWORD cur_len = 0, max_len = 0;
    HRESULT hr;

    TRACE("%p, %lu, %lu, %p.\n", buffer, offset, length, out);

    if (!buffer || !out)
        return E_INVALIDARG;

    *out = NULL;

    if (FAILED(hr = IMFMediaBuffer_GetMaxLength(buffer, &max_len)))
        return hr;
    if (FAILED(hr = IMFMediaBuffer_GetCurrentLength(buffer, &cur_len)))
        return hr;

    if (offset > cur_len || length > cur_len - offset)
        return E_INVALIDARG;

    if (!(wrapper = calloc(1, sizeof(*wrapper))))
        return E_OUTOFMEMORY;

    wrapper->IMFMediaBuffer_iface.lpVtbl = &buffer_wrapper_vtbl;
    wrapper->ref = 1;
    wrapper->inner = buffer;
    IMFMediaBuffer_AddRef(buffer);
    wrapper->offset = offset;
    wrapper->max_length = length;
    wrapper->current_length = length;

    *out = &wrapper->IMFMediaBuffer_iface;
    return S_OK;
}

HRESULT WINAPI MFCreateMemoryBufferFromRawBuffer(DWORD max_length, DWORD current_length,
        BYTE *raw_buffer, IUnknown *owner, void *reserved, IMFMediaBuffer **out)
{
    IMFMediaBuffer *buf = NULL;
    BYTE *dst = NULL;
    HRESULT hr;

    TRACE("%lu, %lu, %p, %p, %p, %p.\n", max_length, current_length, raw_buffer, owner, reserved, out);

    if (!out || !raw_buffer || current_length > max_length)
        return E_INVALIDARG;

    *out = NULL;

    if (FAILED(hr = MFCreateMemoryBuffer(max_length, &buf)))
        return hr;

    if (current_length)
    {
        if (SUCCEEDED(hr = IMFMediaBuffer_Lock(buf, &dst, NULL, NULL)))
        {
            memcpy(dst, raw_buffer, current_length);
            IMFMediaBuffer_Unlock(buf);
            hr = IMFMediaBuffer_SetCurrentLength(buf, current_length);
        }
    }

    if (FAILED(hr))
        IMFMediaBuffer_Release(buf);
    else
        *out = buf;

    return hr;
}

HRESULT WINAPI MFCreateAlignedSharedMemoryBuffer(DWORD max_length, DWORD alignment,
        DWORD flags, HANDLE section, IMFMediaBuffer **out)
{
    TRACE("%lu, %lu, %#lx, %p, %p.\n", max_length, alignment, flags, section, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (alignment < min_memory_alignment)
        alignment = min_memory_alignment;
    return MFCreateAlignedMemoryBuffer(max_length, alignment, out);
}

HRESULT WINAPI MFCreate2DMediaBufferOn1DMediaBuffer(IMFMediaBuffer *buffer, DWORD width, DWORD height,
        DWORD fourcc, BOOL bottom_up, DWORD flags, IMFMediaBuffer **out)
{
    TRACE("%p, %lu, %lu, %#lx, %d, %#lx, %p.\n", buffer, width, height, fourcc, bottom_up, flags, out);

    if (!buffer || !out)
        return E_INVALIDARG;

    *out = NULL;
    return MFCreate2DMediaBuffer(width, height, fourcc, bottom_up, out);
}

HRESULT WINAPI MFCreateSharedMemoryMediaBufferFromMediaType(IMFMediaType *media_type, LONGLONG duration,
        DWORD min_length, DWORD min_alignment, DWORD flags, HANDLE section, IMFMediaBuffer **out)
{
    TRACE("%p, %I64d, %lu, %lu, %#lx, %p, %p.\n", media_type, duration, min_length, min_alignment,
            flags, section, out);

    if (!media_type || !out)
        return E_INVALIDARG;

    *out = NULL;
    return MFCreateMediaBufferFromMediaType(media_type, duration, min_length, min_alignment, out);
}

HRESULT WINAPI MFCreateDXGICrossAdapterBuffer(REFIID riid, IUnknown *surface, IUnknown *adapter,
        BOOL bottom_up, IMFMediaBuffer **out)
{
    FIXME("%s, %p, %p, %d, %p: stub.\n", debugstr_guid(riid), surface, adapter, bottom_up, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!riid || !surface)
        return E_INVALIDARG;

    return MFCreateDXGISurfaceBuffer(riid, surface, 0, bottom_up, out);
}

HRESULT WINAPI MFCreateStagingSurfaceWrapper(IUnknown *surface, DWORD flags, IUnknown **out)
{
    FIXME("%p, %#lx, %p: stub.\n", surface, flags, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!surface)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFGetDXGIDeviceManageMode(IMFDXGIDeviceManager *manager, DWORD *mode)
{
    TRACE("%p, %p.\n", manager, mode);

    if (!manager || !mode)
        return E_INVALIDARG;

    *mode = 0;
    return S_OK;
}

HRESULT WINAPI MFCreateWICBitmapBuffer(REFIID riid, IUnknown *bitmap, IMFMediaBuffer **out)
{
    FIXME("%s, %p, %p: stub.\n", debugstr_guid(riid), bitmap, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!riid || !bitmap)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateWICDecoderProxy(GUID clsid, IUnknown *unk, IUnknown **out)
{
    FIXME("%s, %p, %p: stub.\n", debugstr_guid(&clsid), unk, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMemoryStream(BYTE *buffer, DWORD size, DWORD flags, IMFByteStream **bytestream)
{
    IStream *stream = NULL;
    HGLOBAL hglobal = NULL;
    HRESULT hr;

    TRACE("%p, %lu, %#lx, %p.\n", buffer, size, flags, bytestream);

    if (!bytestream)
        return E_POINTER;

    *bytestream = NULL;

    if (size && !buffer)
        return E_INVALIDARG;

    if (!(hglobal = GlobalAlloc(GMEM_MOVEABLE, size ? size : 1)))
        return E_OUTOFMEMORY;

    if (size)
    {
        void *ptr = GlobalLock(hglobal);
        if (ptr)
        {
            memcpy(ptr, buffer, size);
            GlobalUnlock(hglobal);
        }
    }

    if (FAILED(hr = CreateStreamOnHGlobal(hglobal, TRUE, &stream)))
    {
        GlobalFree(hglobal);
        return hr;
    }

    if (!size)
    {
        ULARGE_INTEGER zero = {{0}};
        IStream_SetSize(stream, zero);
    }

    hr = MFCreateMFByteStreamOnStream(stream, bytestream);
    IStream_Release(stream);
    return hr;
}

HRESULT WINAPI MFCreateMFByteStreamOnIStreamWithFlags(IStream *stream, DWORD flags, IMFByteStream **bytestream)
{
    TRACE("%p, %#lx, %p.\n", stream, flags, bytestream);

    if (!stream || !bytestream)
        return E_INVALIDARG;

    return MFCreateMFByteStreamOnStream(stream, bytestream);
}

struct bytestream_istream
{
    IStream IStream_iface;
    LONG ref;
    IMFByteStream *bs;
};

static struct bytestream_istream *impl_from_bytestream_istream(IStream *iface)
{
    return CONTAINING_RECORD(iface, struct bytestream_istream, IStream_iface);
}

static HRESULT WINAPI bs_istream_QueryInterface(IStream *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IStream) || IsEqualIID(riid, &IID_ISequentialStream) ||
        IsEqualIID(riid, &IID_IUnknown))
    {
        *out = iface;
        IStream_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bs_istream_AddRef(IStream *iface)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    return InterlockedIncrement(&s->ref);
}

static ULONG WINAPI bs_istream_Release(IStream *iface)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    ULONG ref = InterlockedDecrement(&s->ref);
    if (!ref)
    {
        IMFByteStream_Release(s->bs);
        free(s);
    }
    return ref;
}

static HRESULT WINAPI bs_istream_Read(IStream *iface, void *pv, ULONG cb, ULONG *pcbRead)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    ULONG read = 0;
    HRESULT hr;

    if (!pv)
        return STG_E_INVALIDPOINTER;

    hr = IMFByteStream_Read(s->bs, pv, cb, &read);
    if (pcbRead)
        *pcbRead = read;
    if (SUCCEEDED(hr) && read < cb)
        return S_FALSE;
    return hr;
}

static HRESULT WINAPI bs_istream_Write(IStream *iface, const void *pv, ULONG cb, ULONG *pcbWritten)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    ULONG written = 0;
    HRESULT hr;

    if (!pv)
        return STG_E_INVALIDPOINTER;

    hr = IMFByteStream_Write(s->bs, pv, cb, &written);
    if (pcbWritten)
        *pcbWritten = written;
    return hr;
}

static HRESULT WINAPI bs_istream_Seek(IStream *iface, LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *new_pos)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    QWORD pos = 0, len = 0;
    HRESULT hr;

    switch (origin)
    {
        case STREAM_SEEK_SET:
            hr = IMFByteStream_Seek(s->bs, msoBegin, move.QuadPart, 0, &pos);
            break;
        case STREAM_SEEK_CUR:
            hr = IMFByteStream_Seek(s->bs, msoCurrent, move.QuadPart, 0, &pos);
            break;
        case STREAM_SEEK_END:
            if (FAILED(hr = IMFByteStream_GetLength(s->bs, &len)))
                return hr;
            hr = IMFByteStream_Seek(s->bs, msoBegin, (LONGLONG)len + move.QuadPart, 0, &pos);
            break;
        default:
            return STG_E_INVALIDFUNCTION;
    }

    if (SUCCEEDED(hr) && new_pos)
        new_pos->QuadPart = pos;
    return hr;
}

static HRESULT WINAPI bs_istream_SetSize(IStream *iface, ULARGE_INTEGER size)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    return IMFByteStream_SetLength(s->bs, size.QuadPart);
}

static HRESULT WINAPI bs_istream_CopyTo(IStream *iface, IStream *dest, ULARGE_INTEGER cb,
        ULARGE_INTEGER *pcbRead, ULARGE_INTEGER *pcbWritten)
{
    BYTE buf[4096];
    ULONGLONG remaining = cb.QuadPart, total_read = 0, total_written = 0;
    HRESULT hr = S_OK;

    if (!dest)
        return STG_E_INVALIDPOINTER;

    while (remaining)
    {
        ULONG chunk = remaining > sizeof(buf) ? sizeof(buf) : (ULONG)remaining;
        ULONG got = 0, put = 0;

        hr = IStream_Read(iface, buf, chunk, &got);
        if (FAILED(hr) || !got)
            break;
        total_read += got;
        hr = IStream_Write(dest, buf, got, &put);
        if (FAILED(hr))
            break;
        total_written += put;
        remaining -= got;
        if (got < chunk)
            break;
    }

    if (pcbRead)
        pcbRead->QuadPart = total_read;
    if (pcbWritten)
        pcbWritten->QuadPart = total_written;
    return FAILED(hr) ? hr : S_OK;
}

static HRESULT WINAPI bs_istream_Commit(IStream *iface, DWORD flags)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    return IMFByteStream_Flush(s->bs);
}

static HRESULT WINAPI bs_istream_Revert(IStream *iface)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI bs_istream_LockRegion(IStream *iface, ULARGE_INTEGER off, ULARGE_INTEGER cb, DWORD type)
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI bs_istream_UnlockRegion(IStream *iface, ULARGE_INTEGER off, ULARGE_INTEGER cb, DWORD type)
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI bs_istream_Stat(IStream *iface, STATSTG *stat, DWORD flags)
{
    struct bytestream_istream *s = impl_from_bytestream_istream(iface);
    QWORD len = 0;
    HRESULT hr;

    if (!stat)
        return STG_E_INVALIDPOINTER;

    memset(stat, 0, sizeof(*stat));
    stat->type = STGTY_STREAM;
    if (SUCCEEDED(hr = IMFByteStream_GetLength(s->bs, &len)))
        stat->cbSize.QuadPart = len;
    return S_OK;
}

static HRESULT WINAPI bs_istream_Clone(IStream *iface, IStream **clone)
{
    if (!clone)
        return STG_E_INVALIDPOINTER;
    *clone = NULL;
    return E_NOTIMPL;
}

static const IStreamVtbl bytestream_istream_vtbl =
{
    bs_istream_QueryInterface,
    bs_istream_AddRef,
    bs_istream_Release,
    bs_istream_Read,
    bs_istream_Write,
    bs_istream_Seek,
    bs_istream_SetSize,
    bs_istream_CopyTo,
    bs_istream_Commit,
    bs_istream_Revert,
    bs_istream_LockRegion,
    bs_istream_UnlockRegion,
    bs_istream_Stat,
    bs_istream_Clone,
};

HRESULT WINAPI MFCreateStreamOnMFByteStreamEx(IMFByteStream *bytestream, REFIID riid, void **out)
{
    struct bytestream_istream *s;
    HRESULT hr;

    TRACE("%p, %s, %p.\n", bytestream, debugstr_guid(riid), out);

    if (!bytestream || !riid || !out)
        return E_INVALIDARG;

    *out = NULL;

    if (!(s = calloc(1, sizeof(*s))))
        return E_OUTOFMEMORY;

    s->IStream_iface.lpVtbl = &bytestream_istream_vtbl;
    s->ref = 1;
    s->bs = bytestream;
    IMFByteStream_AddRef(bytestream);

    hr = IStream_QueryInterface(&s->IStream_iface, riid, out);
    IStream_Release(&s->IStream_iface);
    return hr;
}

HRESULT WINAPI MFCreateStreamOnMFByteStream(IMFByteStream *bytestream, IStream **stream)
{
    return MFCreateStreamOnMFByteStreamEx(bytestream, &IID_IStream, (void **)stream);
}

HRESULT WINAPI MFCreateReusableByteStream(IMFByteStream *inner, IMFByteStream **out)
{
    TRACE("%p, %p.\n", inner, out);

    if (!inner || !out)
        return E_INVALIDARG;

    return MFCreateMFByteStreamWrapper(inner, out);
}

HRESULT WINAPI MFCreateReusableByteStreamWithSharedLock(IMFByteStream *inner, IUnknown *lock, IMFByteStream **out)
{
    TRACE("%p, %p, %p.\n", inner, lock, out);

    if (!inner || !out)
        return E_INVALIDARG;

    return MFCreateMFByteStreamWrapper(inner, out);
}

HRESULT WINAPI MFCreateFileFromHandle(MF_FILE_ACCESSMODE access, MF_FILE_OPENMODE open_mode,
        MF_FILE_FLAGS flags, const WCHAR *url, HANDLE file, IMFByteStream **bytestream)
{
    FIXME("%u, %u, %#x, %s, %p, %p: stub.\n", access, open_mode, flags, debugstr_w(url), file, bytestream);

    if (!bytestream)
        return E_POINTER;

    *bytestream = NULL;
    if (!file || file == INVALID_HANDLE_VALUE)
        return E_HANDLE;

    if (url && *url)
        return MFCreateFile(access, open_mode, flags, url, bytestream);

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaEventResult(IMFMediaEvent *event, IMFAsyncResult **result)
{
    TRACE("%p, %p.\n", event, result);

    if (!event || !result)
        return E_INVALIDARG;

    return RtwqCreateAsyncResult((IUnknown *)event, NULL, NULL, (IRtwqAsyncResult **)result);
}

HRESULT WINAPI MFCombineSamples(IMFSample *dest, IMFSample *src, DWORD flags, DWORD *combined)
{
    DWORD count = 0, i;
    LONGLONG dur1 = 0, dur2 = 0;
    HRESULT hr;

    TRACE("%p, %p, %#lx, %p.\n", dest, src, flags, combined);

    if (!dest || !src)
        return E_INVALIDARG;

    if (combined)
        *combined = 0;

    if (FAILED(hr = IMFSample_GetBufferCount(src, &count)))
        return hr;

    for (i = 0; i < count; ++i)
    {
        IMFMediaBuffer *buf = NULL;
        if (FAILED(hr = IMFSample_GetBufferByIndex(src, i, &buf)))
            return hr;
        hr = IMFSample_AddBuffer(dest, buf);
        IMFMediaBuffer_Release(buf);
        if (FAILED(hr))
            return hr;
    }

    if (SUCCEEDED(IMFSample_GetSampleDuration(dest, &dur1)) &&
        SUCCEEDED(IMFSample_GetSampleDuration(src, &dur2)))
        IMFSample_SetSampleDuration(dest, dur1 + dur2);

    if (combined)
        *combined = count;

    return S_OK;
}

HRESULT WINAPI MFSplitSample(IMFSample *sample, IMFAsyncCallback *callback, DWORD flags, IUnknown *state)
{
    FIXME("%p, %p, %#lx, %p: stub.\n", sample, callback, flags, state);

    if (!sample || !callback)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/* =========================================================================
 * Mux Stream, Source Resolver, Local Registration & MFT Helpers
 * ========================================================================= */

HRESULT WINAPI MFCreateMuxStreamAttributes(IMFCollection *collection, IMFAttributes **attrs)
{
    TRACE("%p, %p.\n", collection, attrs);

    if (!attrs)
        return E_POINTER;

    *attrs = NULL;
    return MFCreateAttributes(attrs, 0);
}

HRESULT WINAPI MFCreateMuxStreamMediaType(IMFCollection *collection, IMFMediaType **type)
{
    TRACE("%p, %p.\n", collection, type);

    if (!type)
        return E_POINTER;

    *type = NULL;
    return MFCreateMediaType(type);
}

HRESULT WINAPI MFCreateMuxStreamSample(IMFCollection *collection, IMFSample **sample)
{
    TRACE("%p, %p.\n", collection, sample);

    if (!sample)
        return E_POINTER;

    *sample = NULL;
    return MFCreateSample(sample);
}

HRESULT WINAPI MFCreateSourceResolverInternal(IMFSourceResolver **resolver)
{
    TRACE("%p.\n", resolver);
    return MFCreateSourceResolver(resolver);
}

static HRESULT fill_string_vector_propvar(PROPVARIANT *propvar, const WCHAR *const *items, UINT32 count)
{
    UINT32 i;

    if (!propvar)
        return E_POINTER;

    PropVariantInit(propvar);

    if (!(propvar->calpwstr.pElems = CoTaskMemAlloc(count * sizeof(WCHAR *))))
        return E_OUTOFMEMORY;

    memset(propvar->calpwstr.pElems, 0, count * sizeof(WCHAR *));
    for (i = 0; i < count; ++i)
    {
        size_t bytes = (lstrlenW(items[i]) + 1) * sizeof(WCHAR);
        if (!(propvar->calpwstr.pElems[i] = CoTaskMemAlloc(bytes)))
        {
            propvar->vt = VT_VECTOR | VT_LPWSTR;
            propvar->calpwstr.cElems = i;
            PropVariantClear(propvar);
            return E_OUTOFMEMORY;
        }
        memcpy(propvar->calpwstr.pElems[i], items[i], bytes);
    }

    propvar->vt = VT_VECTOR | VT_LPWSTR;
    propvar->calpwstr.cElems = count;
    return S_OK;
}

HRESULT WINAPI MFGetSupportedMimeTypes(PROPVARIANT *propvar)
{
    static const WCHAR *const mimes[] =
    {
        L"audio/mpeg",
        L"audio/mp4",
        L"audio/wav",
        L"audio/x-wav",
        L"audio/aac",
        L"audio/flac",
        L"audio/x-ms-wma",
        L"video/mp4",
        L"video/mpeg",
        L"video/avi",
        L"video/x-msvideo",
        L"video/x-ms-wmv",
        L"video/x-ms-asf",
    };

    TRACE("%p.\n", propvar);
    return fill_string_vector_propvar(propvar, mimes, ARRAY_SIZE(mimes));
}

HRESULT WINAPI MFGetSupportedSchemes(PROPVARIANT *propvar)
{
    static const WCHAR *const schemes[] =
    {
        L"file:",
        L"http:",
        L"https:",
    };

    TRACE("%p.\n", propvar);
    return fill_string_vector_propvar(propvar, schemes, ARRAY_SIZE(schemes));
}

HRESULT WINAPI MFClearLocalMFTs(void)
{
    FIXME("stub.\n");
    return S_OK;
}

HRESULT WINAPI MFEnumLocalMFTRegistrations(IMFCollection **collection)
{
    TRACE("%p.\n", collection);

    if (!collection)
        return E_POINTER;

    return MFCreateCollection(collection);
}

HRESULT WINAPI MFInvalidateMFTEnumCache(void)
{
    TRACE("\n");
    return S_OK;
}

HRESULT WINAPI MFGetMFTMerit(IUnknown *mft, UINT32 verifier_size, const BYTE *verifier, DWORD *merit)
{
    FIXME("%p, %u, %p, %p: stub.\n", mft, verifier_size, verifier, merit);

    if (!mft || !merit)
        return E_INVALIDARG;

    *merit = 0;
    return MF_E_UNSUPPORTED_SERVICE;
}

HRESULT WINAPI MFHasLocallyRegisteredByteStreamHandlers(BOOL *has_handlers)
{
    TRACE("%p.\n", has_handlers);

    if (!has_handlers)
        return E_POINTER;

    *has_handlers = FALSE;
    return S_OK;
}

HRESULT WINAPI MFHasLocallyRegisteredSchemeHandlers(BOOL *has_handlers)
{
    TRACE("%p.\n", has_handlers);

    if (!has_handlers)
        return E_POINTER;

    *has_handlers = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsLocallyRegisteredMimeType(const WCHAR *mime_type, BOOL *registered)
{
    TRACE("%s, %p.\n", debugstr_w(mime_type), registered);

    if (!mime_type || !registered)
        return E_INVALIDARG;

    *registered = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsLocallyRegisteredSchemeHandler(const WCHAR *scheme, BOOL *registered)
{
    TRACE("%s, %p.\n", debugstr_w(scheme), registered);

    if (!scheme || !registered)
        return E_INVALIDARG;

    *registered = FALSE;
    return S_OK;
}

/* =========================================================================
 * Extension Activates, App Service & Out-of-Proc MFT Proxies
 * ========================================================================= */

HRESULT WINAPI MFCheckEnabledViaAppService(const WCHAR *app_id, const WCHAR *feature, BOOL *enabled)
{
    FIXME("%s, %s, %p: stub.\n", debugstr_w(app_id), debugstr_w(feature), enabled);

    if (!enabled)
        return E_POINTER;

    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI MFCreateByteStreamHandlerAppServiceActivate(IMFActivate **activate)
{
    FIXME("%p: stub.\n", activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateByteStreamHandlerInprocActivate(IMFActivate **activate)
{
    FIXME("%p: stub.\n", activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaExtensionActivate(const WCHAR *activatable_class_id, IUnknown *config,
        REFIID riid, void **out)
{
    FIXME("%s, %p, %s, %p: stub.\n", debugstr_w(activatable_class_id), config, debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!activatable_class_id || !riid)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaExtensionActivateNoInit(const WCHAR *activatable_class_id, IMFActivate **activate)
{
    FIXME("%s, %p: stub.\n", debugstr_w(activatable_class_id), activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    if (!activatable_class_id)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaExtensionAppServiceActivate(IMFActivate **activate)
{
    FIXME("%p: stub.\n", activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaExtensionInprocActivate(IMFActivate **activate)
{
    FIXME("%p: stub.\n", activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateOOPMFTProxy(IUnknown *remote, DWORD flags, REFIID riid, void **out)
{
    FIXME("%p, %#lx, %s, %p: stub.\n", remote, flags, debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!remote || !riid)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateOOPMFTRemote(IUnknown *mft, IUnknown **remote)
{
    FIXME("%p, %p: stub.\n", mft, remote);

    if (!remote)
        return E_POINTER;

    *remote = NULL;
    if (!mft)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/* =========================================================================
 * Content Protection & DRM Helpers
 * ========================================================================= */

HRESULT WINAPI MFCanEnableHWDRMByDefault(const GUID *protection_system, DWORD arg2, DWORD arg3,
        const void *arg4, const void *arg5, BOOL *can_enable, DWORD *reason)
{
    FIXME("%s, %#lx, %#lx, %p, %p, %p, %p: stub.\n", debugstr_guid(protection_system),
            arg2, arg3, arg4, arg5, can_enable, reason);

    if (can_enable)
        *can_enable = FALSE;
    if (reason)
        *reason = 0;

    return S_OK;
}

HRESULT WINAPI MFCreateContentDecryptorContext(REFGUID media_protection_system_id,
        IMFDXGIDeviceManager *device_manager, IUnknown *device, void **context)
{
    FIXME("%s, %p, %p, %p: stub.\n", debugstr_guid(media_protection_system_id),
            device_manager, device, context);

    if (!context)
        return E_POINTER;

    *context = NULL;
    if (!media_protection_system_id)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateContentProtectionDevice(REFGUID protection_system_id, void **device)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(protection_system_id), device);

    if (!device)
        return E_POINTER;

    *device = NULL;
    if (!protection_system_id)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateVideoDecryptorContext(REFGUID media_protection_system_id,
        IMFDXGIDeviceManager *device_manager, IUnknown *device, void **context)
{
    FIXME("%s, %p, %p, %p: stub.\n", debugstr_guid(media_protection_system_id),
            device_manager, device, context);

    if (!context)
        return E_POINTER;

    *context = NULL;
    if (!media_protection_system_id)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateEMEStoreObject(IUnknown **store)
{
    FIXME("%p: stub.\n", store);

    if (!store)
        return E_POINTER;

    *store = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSecureBufferAllocator(IUnknown **allocator)
{
    FIXME("%p: stub.\n", allocator);

    if (!allocator)
        return E_POINTER;

    *allocator = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetContentProtectionSystemCLSID(REFGUID protection_system_id, CLSID *clsid)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(protection_system_id), clsid);

    if (!protection_system_id || !clsid)
        return E_INVALIDARG;

    memset(clsid, 0, sizeof(*clsid));
    return MF_E_NOT_FOUND;
}

HRESULT WINAPI MFIsContentProtectionDeviceSupported(REFGUID protection_system_id, BOOL *supported)
{
    TRACE("%s, %p.\n", debugstr_guid(protection_system_id), supported);

    if (!protection_system_id || !supported)
        return E_INVALIDARG;

    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI MFSetWindowForContentProtection(HWND hwnd)
{
    FIXME("%p: stub.\n", hwnd);
    return S_OK;
}

HRESULT WINAPI MFStreamDescriptorProtectMediaType(IMFStreamDescriptor *sd, BOOL protect)
{
    FIXME("%p, %d: stub.\n", sd, protect);

    if (!sd)
        return E_INVALIDARG;

    return S_OK;
}

/* =========================================================================
 * Call Stack Tracing & Telemetry Helpers
 * ========================================================================= */

void WINAPI MFTraceError(HRESULT hr, const char *file, DWORD line, const char *func,
        const void *this_ptr, DWORD flags)
{
    TRACE("hr=%#lx file=%s line=%lu func=%s this=%p flags=%#lx.\n",
            hr, debugstr_a(file), line, debugstr_a(func), this_ptr, flags);
}

void WINAPI MFTraceFuncEnter(const char *func, const void *this_ptr, DWORD flags, const char *fmt)
{
    TRACE("func=%s this=%p flags=%#lx fmt=%s.\n", debugstr_a(func), this_ptr, flags, debugstr_a(fmt));
}

HRESULT WINAPI MFCallStackTracingClearSnapshot(void *snapshot)
{
    TRACE("%p.\n", snapshot);
    return S_OK;
}

HRESULT WINAPI MFCallStackTracingLogSessionErrors(GUID session_id, HRESULT error, DWORD flags,
        const WCHAR *message)
{
    TRACE("%s, %#lx, %#lx, %s.\n", debugstr_guid(&session_id), error, flags, debugstr_w(message));
    return S_OK;
}

HRESULT WINAPI MFCallStackTracingRestoreSnapshot(void *snapshot)
{
    TRACE("%p.\n", snapshot);
    return S_OK;
}

HRESULT WINAPI MFCallStackTracingTakeSnapshot(void **snapshot)
{
    TRACE("%p.\n", snapshot);

    if (!snapshot)
        return E_POINTER;

    *snapshot = NULL;
    return S_OK;
}

void *WINAPI MFGetCallStackTracingWeakReference(void)
{
    TRACE("\n");
    return NULL;
}

HRESULT WINAPI MFCreateTelemetrySession(GUID session_id, GUID activity_id, IUnknown **session)
{
    FIXME("%s, %s, %p: stub.\n", debugstr_guid(&session_id), debugstr_guid(&activity_id), session);

    if (!session)
        return E_POINTER;

    *session = NULL;
    return E_NOTIMPL;
}

/* =========================================================================
 * Network / Socket Address Helpers
 * ========================================================================= */

struct mf_sockaddr_in
{
    USHORT sin_family;
    USHORT sin_port;
    BYTE   sin_addr[4];
    BYTE   sin_zero[8];
};

struct mf_sockaddr_in6
{
    USHORT sin6_family;
    USHORT sin6_port;
    ULONG  sin6_flowinfo;
    BYTE   sin6_addr[16];
    ULONG  sin6_scope_id;
};

#define MF_AF_INET  2
#define MF_AF_INET6 23

BOOL WINAPI MFCompareSockaddrAddresses(const void *addr1, const void *addr2)
{
    const USHORT *fam1 = addr1, *fam2 = addr2;

    TRACE("%p, %p.\n", addr1, addr2);

    if (!addr1 || !addr2)
        return FALSE;

    if (*fam1 != *fam2)
        return FALSE;

    if (*fam1 == MF_AF_INET)
    {
        const struct mf_sockaddr_in *a1 = addr1, *a2 = addr2;
        return !memcmp(a1->sin_addr, a2->sin_addr, sizeof(a1->sin_addr));
    }
    if (*fam1 == MF_AF_INET6)
    {
        const struct mf_sockaddr_in6 *a1 = addr1, *a2 = addr2;
        return !memcmp(a1->sin6_addr, a2->sin6_addr, sizeof(a1->sin6_addr));
    }

    return FALSE;
}

HRESULT WINAPI MFSetSockaddrAny(void *addr, DWORD family)
{
    TRACE("%p, %lu.\n", addr, family);

    if (!addr)
        return E_POINTER;

    if (family == MF_AF_INET)
    {
        struct mf_sockaddr_in *a = addr;
        memset(a, 0, sizeof(*a));
        a->sin_family = MF_AF_INET;
        return S_OK;
    }
    if (family == MF_AF_INET6)
    {
        struct mf_sockaddr_in6 *a = addr;
        memset(a, 0, sizeof(*a));
        a->sin6_family = MF_AF_INET6;
        return S_OK;
    }

    return E_INVALIDARG;
}

HRESULT WINAPI MFGetNumericNameFromSockaddr(const void *addr, DWORD addr_len, WCHAR *name,
        DWORD name_len, DWORD flags)
{
    const USHORT *fam = addr;

    TRACE("%p, %lu, %p, %lu, %#lx.\n", addr, addr_len, name, name_len, flags);

    if (!addr || !name || !name_len)
        return E_INVALIDARG;

    if (*fam == MF_AF_INET && addr_len >= sizeof(struct mf_sockaddr_in))
    {
        const struct mf_sockaddr_in *a = addr;
        int n = swprintf(name, name_len, L"%u.%u.%u.%u",
                a->sin_addr[0], a->sin_addr[1], a->sin_addr[2], a->sin_addr[3]);
        return n > 0 ? S_OK : HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSockaddrFromNumericName(const WCHAR *name, void *addr, DWORD *addr_len)
{
    unsigned int b0, b1, b2, b3;

    TRACE("%s, %p, %p.\n", debugstr_w(name), addr, addr_len);

    if (!name || !addr || !addr_len)
        return E_INVALIDARG;

    if (swscanf(name, L"%u.%u.%u.%u", &b0, &b1, &b2, &b3) == 4 &&
        b0 <= 255 && b1 <= 255 && b2 <= 255 && b3 <= 255)
    {
        struct mf_sockaddr_in *a = addr;
        if (*addr_len < sizeof(*a))
        {
            *addr_len = sizeof(*a);
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        }
        memset(a, 0, sizeof(*a));
        a->sin_family = MF_AF_INET;
        a->sin_addr[0] = (BYTE)b0;
        a->sin_addr[1] = (BYTE)b1;
        a->sin_addr[2] = (BYTE)b2;
        a->sin_addr[3] = (BYTE)b3;
        *addr_len = sizeof(*a);
        return S_OK;
    }

    return E_INVALIDARG;
}

HRESULT WINAPI MFBeginGetHostByName(const WCHAR *host, IMFAsyncCallback *callback, IUnknown *state)
{
    FIXME("%s, %p, %p: stub.\n", debugstr_w(host), callback, state);

    if (!host || !callback)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFEndGetHostByName(IMFAsyncResult *result, void **addrs, DWORD *count)
{
    FIXME("%p, %p, %p: stub.\n", result, addrs, count);

    if (!result || !addrs || !count)
        return E_INVALIDARG;

    *addrs = NULL;
    *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetAdaptersAddresses(DWORD flags, void **addrs)
{
    FIXME("%#lx, %p: stub.\n", flags, addrs);

    if (!addrs)
        return E_POINTER;

    *addrs = NULL;
    return E_NOTIMPL;
}

void WINAPI MFFreeAdaptersAddresses(void *addrs)
{
    TRACE("%p.\n", addrs);
    CoTaskMemFree(addrs);
}

HRESULT WINAPI MFCreateSocket(DWORD family, DWORD type, DWORD protocol, IUnknown **socket)
{
    FIXME("%lu, %lu, %lu, %p: stub.\n", family, type, protocol, socket);

    if (!socket)
        return E_POINTER;

    *socket = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSocketListener(DWORD family, const void *addr, IUnknown **listener)
{
    FIXME("%lu, %p, %p: stub.\n", family, addr, listener);

    if (!listener)
        return E_POINTER;

    *listener = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateUdpSockets(DWORD arg1, DWORD arg2, DWORD arg3, void *arg4, void *arg5,
        void *arg6, void *arg7, void *arg8, IUnknown **out)
{
    FIXME("%lu, %lu, %lu, %p, %p, %p, %p, %p, %p: stub.\n",
            arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, out);

    if (out)
        *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFWrapSocket(UINT_PTR sock, DWORD family, const void *local_addr, DWORD local_len,
        const void *remote_addr, DWORD remote_len, IUnknown **out)
{
    FIXME("%#Ix, %lu, %p, %lu, %p, %lu, %p: stub.\n",
            sock, family, local_addr, local_len, remote_addr, remote_len, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    return E_NOTIMPL;
}
