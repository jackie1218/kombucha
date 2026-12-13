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

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "oleauto.h"
#include "propsys.h"

#include "mf_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(mf);

static const IID IID_IMFTranscodeProfile =
    {0x4adfdba3, 0x7ab0, 0x4953, {0xa6, 0x2b, 0x46, 0x1e, 0x7f, 0xf3, 0xda, 0x1e}};

static const IID IID_IMFSignedLibrary =
    {0x4a724bca, 0xff6a, 0x4c07, {0x8e, 0x0d, 0x7a, 0x35, 0x84, 0x21, 0xcf, 0x06}};

typedef struct IMFTranscodeProfile IMFTranscodeProfile;
typedef struct IMFTranscodeProfileVtbl
{
    HRESULT (WINAPI *QueryInterface)(IMFTranscodeProfile *This, REFIID riid, void **ppvObject);
    ULONG   (WINAPI *AddRef)(IMFTranscodeProfile *This);
    ULONG   (WINAPI *Release)(IMFTranscodeProfile *This);
    HRESULT (WINAPI *SetAudioAttributes)(IMFTranscodeProfile *This, IMFAttributes *pAttrs);
    HRESULT (WINAPI *GetAudioAttributes)(IMFTranscodeProfile *This, IMFAttributes **ppAttrs);
    HRESULT (WINAPI *SetVideoAttributes)(IMFTranscodeProfile *This, IMFAttributes *pAttrs);
    HRESULT (WINAPI *GetVideoAttributes)(IMFTranscodeProfile *This, IMFAttributes **ppAttrs);
    HRESULT (WINAPI *SetContainerAttributes)(IMFTranscodeProfile *This, IMFAttributes *pAttrs);
    HRESULT (WINAPI *GetContainerAttributes)(IMFTranscodeProfile *This, IMFAttributes **ppAttrs);
} IMFTranscodeProfileVtbl;

struct IMFTranscodeProfile
{
    const IMFTranscodeProfileVtbl *lpVtbl;
};

#define IMFTranscodeProfile_AddRef(This) ((This)->lpVtbl->AddRef(This))

typedef struct IMFSignedLibrary IMFSignedLibrary;
typedef struct IMFSignedLibraryVtbl
{
    HRESULT (WINAPI *QueryInterface)(IMFSignedLibrary *This, REFIID riid, void **ppvObject);
    ULONG   (WINAPI *AddRef)(IMFSignedLibrary *This);
    ULONG   (WINAPI *Release)(IMFSignedLibrary *This);
    HRESULT (WINAPI *GetProcedureAddress)(IMFSignedLibrary *This, LPCSTR name, PVOID *address);
} IMFSignedLibraryVtbl;

struct IMFSignedLibrary
{
    const IMFSignedLibraryVtbl *lpVtbl;
};

#define IMFSignedLibrary_AddRef(This) ((This)->lpVtbl->AddRef(This))

/* =========================================================================
 * PropertyStore & PropVariant Helpers
 * ========================================================================= */

struct named_prop_entry
{
    WCHAR *name;
    PROPVARIANT value;
};

struct named_property_store
{
    INamedPropertyStore INamedPropertyStore_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    struct named_prop_entry *entries;
    size_t count;
    size_t capacity;
};

static struct named_property_store *impl_from_INamedPropertyStore(INamedPropertyStore *iface)
{
    return CONTAINING_RECORD(iface, struct named_property_store, INamedPropertyStore_iface);
}

static HRESULT WINAPI named_propstore_QueryInterface(INamedPropertyStore *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_INamedPropertyStore) || IsEqualIID(riid, &IID_IUnknown))
    {
        *out = iface;
        INamedPropertyStore_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI named_propstore_AddRef(INamedPropertyStore *iface)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);
    return InterlockedIncrement(&store->ref);
}

static ULONG WINAPI named_propstore_Release(INamedPropertyStore *iface)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);
    ULONG ref = InterlockedDecrement(&store->ref);
    if (!ref)
    {
        size_t i;
        for (i = 0; i < store->count; ++i)
        {
            free(store->entries[i].name);
            PropVariantClear(&store->entries[i].value);
        }
        free(store->entries);
        DeleteCriticalSection(&store->cs);
        free(store);
    }
    return ref;
}

static HRESULT WINAPI named_propstore_GetNamedValue(INamedPropertyStore *iface, LPCWSTR name, PROPVARIANT *value)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);
    HRESULT hr = S_OK;
    size_t i;

    if (!name || !value)
        return E_POINTER;

    PropVariantInit(value);

    EnterCriticalSection(&store->cs);
    for (i = 0; i < store->count; ++i)
    {
        if (!wcsicmp(store->entries[i].name, name))
        {
            hr = PropVariantCopy(value, &store->entries[i].value);
            break;
        }
    }
    LeaveCriticalSection(&store->cs);
    return hr;
}

static HRESULT WINAPI named_propstore_SetNamedValue(INamedPropertyStore *iface, LPCWSTR name, REFPROPVARIANT value)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);
    HRESULT hr = S_OK;
    size_t i;

    if (!name || !value)
        return E_POINTER;

    EnterCriticalSection(&store->cs);
    for (i = 0; i < store->count; ++i)
    {
        if (!wcsicmp(store->entries[i].name, name))
        {
            PROPVARIANT copy;
            PropVariantInit(&copy);
            if (SUCCEEDED(hr = PropVariantCopy(&copy, value)))
            {
                PropVariantClear(&store->entries[i].value);
                store->entries[i].value = copy;
            }
            LeaveCriticalSection(&store->cs);
            return hr;
        }
    }

    if (!mf_array_reserve((void **)&store->entries, &store->capacity, store->count + 1, sizeof(*store->entries)))
    {
        LeaveCriticalSection(&store->cs);
        return E_OUTOFMEMORY;
    }

    if (!(store->entries[store->count].name = wcsdup(name)))
    {
        LeaveCriticalSection(&store->cs);
        return E_OUTOFMEMORY;
    }

    PropVariantInit(&store->entries[store->count].value);
    hr = PropVariantCopy(&store->entries[store->count].value, value);
    if (SUCCEEDED(hr))
        store->count++;
    else
        free(store->entries[store->count].name);

    LeaveCriticalSection(&store->cs);
    return hr;
}

static HRESULT WINAPI named_propstore_GetNameCount(INamedPropertyStore *iface, DWORD *count)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);

    if (!count)
        return E_POINTER;

    EnterCriticalSection(&store->cs);
    *count = (DWORD)store->count;
    LeaveCriticalSection(&store->cs);
    return S_OK;
}

static HRESULT WINAPI named_propstore_GetNameAt(INamedPropertyStore *iface, DWORD index, BSTR *name)
{
    struct named_property_store *store = impl_from_INamedPropertyStore(iface);
    HRESULT hr = S_OK;

    if (!name)
        return E_POINTER;

    *name = NULL;

    EnterCriticalSection(&store->cs);
    if (index >= store->count)
        hr = E_INVALIDARG;
    else if (!(*name = SysAllocString(store->entries[index].name)))
        hr = E_OUTOFMEMORY;
    LeaveCriticalSection(&store->cs);
    return hr;
}

static const INamedPropertyStoreVtbl named_propstore_vtbl =
{
    named_propstore_QueryInterface,
    named_propstore_AddRef,
    named_propstore_Release,
    named_propstore_GetNamedValue,
    named_propstore_SetNamedValue,
    named_propstore_GetNameCount,
    named_propstore_GetNameAt,
};

HRESULT WINAPI CreateNamedPropertyStore(INamedPropertyStore **store)
{
    struct named_property_store *obj;

    TRACE("%p.\n", store);

    if (!store)
        return E_POINTER;

    *store = NULL;

    if (!(obj = calloc(1, sizeof(*obj))))
        return E_OUTOFMEMORY;

    obj->INamedPropertyStore_iface.lpVtbl = &named_propstore_vtbl;
    obj->ref = 1;
    InitializeCriticalSection(&obj->cs);

    *store = &obj->INamedPropertyStore_iface;
    return S_OK;
}

HRESULT WINAPI CopyPropertyStore(IPropertyStore *dest, IPropertyStore *src, DWORD flags)
{
    DWORD count = 0, i;
    HRESULT hr;

    TRACE("%p, %p, %#lx.\n", dest, src, flags);

    if (!dest || !src)
        return E_INVALIDARG;

    if (FAILED(hr = IPropertyStore_GetCount(src, &count)))
        return hr;

    for (i = 0; i < count; ++i)
    {
        PROPERTYKEY key;
        PROPVARIANT val;

        if (FAILED(hr = IPropertyStore_GetAt(src, i, &key)))
            return hr;
        PropVariantInit(&val);
        if (FAILED(hr = IPropertyStore_GetValue(src, &key, &val)))
            return hr;
        hr = IPropertyStore_SetValue(dest, &key, &val);
        PropVariantClear(&val);
        if (FAILED(hr))
            return hr;
    }

    return S_OK;
}

HRESULT WINAPI MergePropertyStore(IPropertyStore *dest, IPropertyStore *src, DWORD flags)
{
    TRACE("%p, %p, %#lx.\n", dest, src, flags);
    return CopyPropertyStore(dest, src, flags);
}

HRESULT WINAPI AppendPropVariant(PROPVARIANT *dest, const PROPVARIANT *src)
{
    TRACE("%p, %p.\n", dest, src);

    if (!dest || !src)
        return E_INVALIDARG;

    if (dest->vt == VT_EMPTY)
        return PropVariantCopy(dest, src);

    if (src->vt == VT_EMPTY)
        return S_OK;

    if ((dest->vt == VT_LPWSTR || dest->vt == (VT_VECTOR | VT_LPWSTR)) &&
        (src->vt == VT_LPWSTR || src->vt == (VT_VECTOR | VT_LPWSTR)))
    {
        ULONG d_cnt = (dest->vt == VT_LPWSTR) ? 1 : dest->calpwstr.cElems;
        ULONG s_cnt = (src->vt == VT_LPWSTR) ? 1 : src->calpwstr.cElems;
        WCHAR **elems;
        ULONG i;

        if (!(elems = CoTaskMemAlloc((d_cnt + s_cnt) * sizeof(*elems))))
            return E_OUTOFMEMORY;
        memset(elems, 0, (d_cnt + s_cnt) * sizeof(*elems));

        for (i = 0; i < d_cnt; ++i)
        {
            const WCHAR *s = (dest->vt == VT_LPWSTR) ? dest->pwszVal : dest->calpwstr.pElems[i];
            size_t bytes = s ? (lstrlenW(s) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
            if (!(elems[i] = CoTaskMemAlloc(bytes)))
                goto oom;
            memcpy(elems[i], s ? s : L"", bytes);
        }
        for (i = 0; i < s_cnt; ++i)
        {
            const WCHAR *s = (src->vt == VT_LPWSTR) ? src->pwszVal : src->calpwstr.pElems[i];
            size_t bytes = s ? (lstrlenW(s) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
            if (!(elems[d_cnt + i] = CoTaskMemAlloc(bytes)))
                goto oom;
            memcpy(elems[d_cnt + i], s ? s : L"", bytes);
        }

        PropVariantClear(dest);
        dest->vt = VT_VECTOR | VT_LPWSTR;
        dest->calpwstr.cElems = d_cnt + s_cnt;
        dest->calpwstr.pElems = elems;
        return S_OK;

    oom:
        for (i = 0; i < d_cnt + s_cnt; ++i)
            CoTaskMemFree(elems[i]);
        CoTaskMemFree(elems);
        return E_OUTOFMEMORY;
    }

    return E_INVALIDARG;
}

HRESULT WINAPI ConvertPropVariant(PROPVARIANT *var, VARTYPE target_vt)
{
    PROPVARIANT out;
    double num = 0.0;
    BOOL is_num = FALSE;

    TRACE("%p, %#x.\n", var, target_vt);

    if (!var)
        return E_INVALIDARG;

    if (var->vt == target_vt)
        return S_OK;

    PropVariantInit(&out);

    switch (var->vt)
    {
        case VT_I4:   num = (double)var->lVal; is_num = TRUE; break;
        case VT_UI4:  num = (double)var->ulVal; is_num = TRUE; break;
        case VT_I8:   num = (double)var->hVal.QuadPart; is_num = TRUE; break;
        case VT_UI8:  num = (double)var->uhVal.QuadPart; is_num = TRUE; break;
        case VT_R4:   num = (double)var->fltVal; is_num = TRUE; break;
        case VT_R8:   num = var->dblVal; is_num = TRUE; break;
        case VT_BOOL: num = var->boolVal ? 1.0 : 0.0; is_num = TRUE; break;
        default: break;
    }

    if (is_num)
    {
        out.vt = target_vt;
        switch (target_vt)
        {
            case VT_I4:   out.lVal = (LONG)num; break;
            case VT_UI4:  out.ulVal = (ULONG)num; break;
            case VT_I8:   out.hVal.QuadPart = (LONGLONG)num; break;
            case VT_UI8:  out.uhVal.QuadPart = (ULONGLONG)num; break;
            case VT_R4:   out.fltVal = (float)num; break;
            case VT_R8:   out.dblVal = num; break;
            case VT_BOOL: out.boolVal = num != 0.0 ? VARIANT_TRUE : VARIANT_FALSE; break;
            default:      return E_NOTIMPL;
        }
        PropVariantClear(var);
        *var = out;
        return S_OK;
    }

    return E_NOTIMPL;
}

HRESULT WINAPI ExtractPropVariant(const PROPVARIANT *src, ULONG index, PROPVARIANT *dest)
{
    TRACE("%p, %lu, %p.\n", src, index, dest);

    if (!src || !dest)
        return E_INVALIDARG;

    PropVariantInit(dest);

    if (!(src->vt & VT_VECTOR))
    {
        if (index != 0)
            return E_INVALIDARG;
        return PropVariantCopy(dest, src);
    }

    switch (src->vt)
    {
        case VT_VECTOR | VT_LPWSTR:
        {
            const WCHAR *s;
            size_t bytes;
            if (index >= src->calpwstr.cElems)
                return E_INVALIDARG;
            s = src->calpwstr.pElems[index];
            bytes = s ? (lstrlenW(s) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
            if (!(dest->pwszVal = CoTaskMemAlloc(bytes)))
                return E_OUTOFMEMORY;
            memcpy(dest->pwszVal, s ? s : L"", bytes);
            dest->vt = VT_LPWSTR;
            return S_OK;
        }
        case VT_VECTOR | VT_UI4:
            if (index >= src->caul.cElems)
                return E_INVALIDARG;
            dest->vt = VT_UI4;
            dest->ulVal = src->caul.pElems[index];
            return S_OK;
        case VT_VECTOR | VT_UI1:
            if (index >= src->caub.cElems)
                return E_INVALIDARG;
            dest->vt = VT_UI1;
            dest->bVal = src->caub.pElems[index];
            return S_OK;
        default:
            return E_NOTIMPL;
    }
}

/* =========================================================================
 * Scheme & ByteStream Plugins
 * ========================================================================= */

HRESULT WINAPI MFCreateFileSchemePlugin(REFIID riid, void **obj)
{
    TRACE("%s, %p.\n", debugstr_guid(riid), obj);

    if (!riid || !obj)
        return E_INVALIDARG;

    *obj = NULL;
    return file_scheme_handler_construct(riid, obj);
}

HRESULT WINAPI MFCreateHttpSchemePlugin(REFIID riid, void **obj)
{
    TRACE("%s, %p.\n", debugstr_guid(riid), obj);

    if (!riid || !obj)
        return E_INVALIDARG;

    *obj = NULL;
    return http_scheme_handler_construct(riid, obj);
}

HRESULT WINAPI MFCreateSecureHttpSchemePlugin(REFIID riid, void **obj)
{
    TRACE("%s, %p.\n", debugstr_guid(riid), obj);

    if (!riid || !obj)
        return E_INVALIDARG;

    *obj = NULL;
    return secure_http_scheme_handler_construct(riid, obj);
}

HRESULT WINAPI MFCreateUrlmonSchemePlugin(REFIID riid, void **obj)
{
    TRACE("%s, %p.\n", debugstr_guid(riid), obj);

    if (!riid || !obj)
        return E_INVALIDARG;

    *obj = NULL;
    return urlmon_scheme_handler_construct(riid, obj);
}

HRESULT WINAPI MFCreateNetSchemePlugin(REFIID riid, void **obj)
{
    TRACE("%s, %p.\n", debugstr_guid(riid), obj);

    if (!riid || !obj)
        return E_INVALIDARG;

    *obj = NULL;
    return http_scheme_handler_construct(riid, obj);
}

HRESULT WINAPI MFCreateASFByteStreamPlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateLPCMByteStreamPlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMP3ByteStreamPlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateNSCByteStreamPlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSAMIByteStreamPlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateDrmNetNDSchemePlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSoundEventSchemePlugin(REFIID riid, void **obj)
{
    FIXME("%s, %p: stub.\n", debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateRemoteDesktopPlugin(void **plugin)
{
    FIXME("%p: stub.\n", plugin);

    if (!plugin)
        return E_POINTER;

    *plugin = NULL;
    return E_NOTIMPL;
}

/* =========================================================================
 * Device Source Activate, Transcode, Service & Source Helpers
 * ========================================================================= */

static HRESULT device_source_activate_create(IMFAttributes *attrs, void *context, IUnknown **object)
{
    IMFMediaSource *source = NULL;
    HRESULT hr;

    if (FAILED(hr = MFCreateDeviceSource(attrs, &source)))
        return hr;

    *object = (IUnknown *)source;
    return S_OK;
}

static void device_source_activate_shutdown(void *context, IUnknown *object)
{
    IMFMediaSource *source;
    if (SUCCEEDED(IUnknown_QueryInterface(object, &IID_IMFMediaSource, (void **)&source)))
    {
        IMFMediaSource_Shutdown(source);
        IMFMediaSource_Release(source);
    }
}

static const struct activate_funcs device_source_activate_funcs =
{
    device_source_activate_create,
    device_source_activate_shutdown,
    NULL,
};

HRESULT WINAPI MFCreateDeviceSourceActivate(IMFAttributes *attrs, IMFActivate **activate)
{
    HRESULT hr;

    TRACE("%p, %p.\n", attrs, activate);

    if (!attrs || !activate)
        return E_INVALIDARG;

    *activate = NULL;

    if (FAILED(hr = create_activation_object(NULL, &device_source_activate_funcs, activate)))
        return hr;

    hr = IMFAttributes_CopyAllItems(attrs, (IMFAttributes *)*activate);
    if (FAILED(hr))
    {
        IMFActivate_Release(*activate);
        *activate = NULL;
    }

    return hr;
}

HRESULT WINAPI MFGetMultipleServiceProviders(IUnknown *unk, REFGUID guid_service, REFIID riid, void **out)
{
    TRACE("%p, %s, %s, %p.\n", unk, debugstr_guid(guid_service), debugstr_guid(riid), out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    if (!unk || !guid_service || !riid)
        return E_INVALIDARG;

    return MFGetService(unk, guid_service, riid, out);
}

HRESULT WINAPI MFCreateAggregateSource(IMFCollection *source_collection, IMFMediaSource **agg_source)
{
    FIXME("%p, %p: stub.\n", source_collection, agg_source);

    if (!agg_source)
        return E_POINTER;

    *agg_source = NULL;
    if (!source_collection)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateAppSourceProxy(IUnknown *app_source, IMFAsyncCallback *cb, IUnknown **proxy)
{
    FIXME("%p, %p, %p: stub.\n", app_source, cb, proxy);

    if (!proxy)
        return E_POINTER;

    *proxy = NULL;
    if (!app_source)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMediaProcessor(IUnknown **processor)
{
    FIXME("%p: stub.\n", processor);

    if (!processor)
        return E_POINTER;

    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateMuxSink(GUID output_subtype, IMFAttributes *output_attrs,
        IMFByteStream *output_bytestream, IMFMediaSink **mux_sink)
{
    FIXME("%s, %p, %p, %p: stub.\n", debugstr_guid(&output_subtype), output_attrs, output_bytestream, mux_sink);

    if (!mux_sink)
        return E_POINTER;

    *mux_sink = NULL;
    if (!output_bytestream)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSequencerSourceRemoteStream(IUnknown *arg1, IUnknown *arg2, IUnknown **out)
{
    FIXME("%p, %p, %p: stub.\n", arg1, arg2, out);

    if (!out)
        return E_POINTER;

    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateWMAEncoderActivate(IMFMediaType *media_type, IPropertyStore *config, IMFActivate **activate)
{
    FIXME("%p, %p, %p: stub.\n", media_type, config, activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    if (!media_type)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateWMVEncoderActivate(IMFMediaType *media_type, IPropertyStore *config, IMFActivate **activate)
{
    FIXME("%p, %p, %p: stub.\n", media_type, config, activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    if (!media_type)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/* =========================================================================
 * Transcode Profile & Topology Helpers
 * ========================================================================= */

struct transcode_profile
{
    IMFTranscodeProfile IMFTranscodeProfile_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    IMFAttributes *audio_attrs;
    IMFAttributes *video_attrs;
    IMFAttributes *container_attrs;
};

static struct transcode_profile *impl_from_IMFTranscodeProfile(IMFTranscodeProfile *iface)
{
    return CONTAINING_RECORD(iface, struct transcode_profile, IMFTranscodeProfile_iface);
}

static HRESULT WINAPI transcode_profile_QueryInterface(IMFTranscodeProfile *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IMFTranscodeProfile) || IsEqualIID(riid, &IID_IUnknown))
    {
        *out = iface;
        IMFTranscodeProfile_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI transcode_profile_AddRef(IMFTranscodeProfile *iface)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    return InterlockedIncrement(&p->ref);
}

static ULONG WINAPI transcode_profile_Release(IMFTranscodeProfile *iface)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    ULONG ref = InterlockedDecrement(&p->ref);
    if (!ref)
    {
        if (p->audio_attrs) IMFAttributes_Release(p->audio_attrs);
        if (p->video_attrs) IMFAttributes_Release(p->video_attrs);
        if (p->container_attrs) IMFAttributes_Release(p->container_attrs);
        DeleteCriticalSection(&p->cs);
        free(p);
    }
    return ref;
}

static HRESULT clone_attributes(IMFAttributes *src, IMFAttributes **dst)
{
    IMFAttributes *copy = NULL;
    HRESULT hr;

    *dst = NULL;
    if (!src)
        return S_OK;

    if (FAILED(hr = MFCreateAttributes(&copy, 0)))
        return hr;

    if (FAILED(hr = IMFAttributes_CopyAllItems(src, copy)))
    {
        IMFAttributes_Release(copy);
        return hr;
    }

    *dst = copy;
    return S_OK;
}

static HRESULT WINAPI transcode_profile_SetAudioAttributes(IMFTranscodeProfile *iface, IMFAttributes *attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    IMFAttributes *copy = NULL;
    HRESULT hr;

    if (FAILED(hr = clone_attributes(attrs, &copy)))
        return hr;

    EnterCriticalSection(&p->cs);
    if (p->audio_attrs)
        IMFAttributes_Release(p->audio_attrs);
    p->audio_attrs = copy;
    LeaveCriticalSection(&p->cs);
    return S_OK;
}

static HRESULT WINAPI transcode_profile_GetAudioAttributes(IMFTranscodeProfile *iface, IMFAttributes **attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    HRESULT hr;

    if (!attrs)
        return E_POINTER;

    EnterCriticalSection(&p->cs);
    hr = clone_attributes(p->audio_attrs, attrs);
    LeaveCriticalSection(&p->cs);
    return hr;
}

static HRESULT WINAPI transcode_profile_SetVideoAttributes(IMFTranscodeProfile *iface, IMFAttributes *attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    IMFAttributes *copy = NULL;
    HRESULT hr;

    if (FAILED(hr = clone_attributes(attrs, &copy)))
        return hr;

    EnterCriticalSection(&p->cs);
    if (p->video_attrs)
        IMFAttributes_Release(p->video_attrs);
    p->video_attrs = copy;
    LeaveCriticalSection(&p->cs);
    return S_OK;
}

static HRESULT WINAPI transcode_profile_GetVideoAttributes(IMFTranscodeProfile *iface, IMFAttributes **attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    HRESULT hr;

    if (!attrs)
        return E_POINTER;

    EnterCriticalSection(&p->cs);
    hr = clone_attributes(p->video_attrs, attrs);
    LeaveCriticalSection(&p->cs);
    return hr;
}

static HRESULT WINAPI transcode_profile_SetContainerAttributes(IMFTranscodeProfile *iface, IMFAttributes *attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    IMFAttributes *copy = NULL;
    HRESULT hr;

    if (FAILED(hr = clone_attributes(attrs, &copy)))
        return hr;

    EnterCriticalSection(&p->cs);
    if (p->container_attrs)
        IMFAttributes_Release(p->container_attrs);
    p->container_attrs = copy;
    LeaveCriticalSection(&p->cs);
    return S_OK;
}

static HRESULT WINAPI transcode_profile_GetContainerAttributes(IMFTranscodeProfile *iface, IMFAttributes **attrs)
{
    struct transcode_profile *p = impl_from_IMFTranscodeProfile(iface);
    HRESULT hr;

    if (!attrs)
        return E_POINTER;

    EnterCriticalSection(&p->cs);
    hr = clone_attributes(p->container_attrs, attrs);
    LeaveCriticalSection(&p->cs);
    return hr;
}

static const IMFTranscodeProfileVtbl transcode_profile_vtbl =
{
    transcode_profile_QueryInterface,
    transcode_profile_AddRef,
    transcode_profile_Release,
    transcode_profile_SetAudioAttributes,
    transcode_profile_GetAudioAttributes,
    transcode_profile_SetVideoAttributes,
    transcode_profile_GetVideoAttributes,
    transcode_profile_SetContainerAttributes,
    transcode_profile_GetContainerAttributes,
};

HRESULT WINAPI MFCreateTranscodeProfile(IMFTranscodeProfile **profile)
{
    struct transcode_profile *p;

    TRACE("%p.\n", profile);

    if (!profile)
        return E_POINTER;

    *profile = NULL;

    if (!(p = calloc(1, sizeof(*p))))
        return E_OUTOFMEMORY;

    p->IMFTranscodeProfile_iface.lpVtbl = &transcode_profile_vtbl;
    p->ref = 1;
    InitializeCriticalSection(&p->cs);

    *profile = &p->IMFTranscodeProfile_iface;
    return S_OK;
}

HRESULT WINAPI MFCreateTranscodeSinkActivate(IMFActivate **activate)
{
    FIXME("%p: stub.\n", activate);

    if (!activate)
        return E_POINTER;

    *activate = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranscodeTopology(IMFMediaSource *src, LPCWSTR output_url,
        IMFTranscodeProfile *profile, IMFTopology **topology)
{
    FIXME("%p, %s, %p, %p: stub.\n", src, debugstr_w(output_url), profile, topology);

    if (!topology)
        return E_POINTER;

    *topology = NULL;
    if (!src || !output_url || !profile)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranscodeTopologyFromByteStream(IMFMediaSource *src, IMFByteStream *output_stream,
        IMFTranscodeProfile *profile, IMFTopology **topology)
{
    FIXME("%p, %p, %p, %p: stub.\n", src, output_stream, profile, topology);

    if (!topology)
        return E_POINTER;

    *topology = NULL;
    if (!src || !output_stream || !profile)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/* =========================================================================
 * ASF Container Helpers
 * ========================================================================= */

HRESULT WINAPI MFCreateASFContentInfo(void **content_info)
{
    FIXME("%p: stub.\n", content_info);
    if (!content_info) return E_POINTER;
    *content_info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFIndexer(void **indexer)
{
    FIXME("%p: stub.\n", indexer);
    if (!indexer) return E_POINTER;
    *indexer = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFIndexerByteStream(IMFByteStream *content_bs, QWORD index_start_offset,
        IMFByteStream **index_bs)
{
    FIXME("%p, %I64u, %p: stub.\n", content_bs, index_start_offset, index_bs);
    if (!index_bs) return E_POINTER;
    *index_bs = NULL;
    if (!content_bs) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFMediaSink(IMFByteStream *bytestream, IMFMediaSink **media_sink)
{
    FIXME("%p, %p: stub.\n", bytestream, media_sink);
    if (!media_sink) return E_POINTER;
    *media_sink = NULL;
    if (!bytestream) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFMediaSinkActivate(LPCWSTR file_name, IUnknown *content_info,
        IMFActivate **activate)
{
    FIXME("%s, %p, %p: stub.\n", debugstr_w(file_name), content_info, activate);
    if (!activate) return E_POINTER;
    *activate = NULL;
    if (!file_name || !content_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFMultiplexer(void **mux)
{
    FIXME("%p: stub.\n", mux);
    if (!mux) return E_POINTER;
    *mux = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFProfile(void **profile)
{
    FIXME("%p: stub.\n", profile);
    if (!profile) return E_POINTER;
    *profile = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFProfileFromPresentationDescriptor(IMFPresentationDescriptor *pd,
        void **profile)
{
    FIXME("%p, %p: stub.\n", pd, profile);
    if (!profile) return E_POINTER;
    *profile = NULL;
    if (!pd) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFSplitter(void **splitter)
{
    FIXME("%p: stub.\n", splitter);
    if (!splitter) return E_POINTER;
    *splitter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFStreamSelector(IUnknown *profile, void **selector)
{
    FIXME("%p, %p: stub.\n", profile, selector);
    if (!selector) return E_POINTER;
    *selector = NULL;
    if (!profile) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFStreamingMediaSink(IMFByteStream *bytestream, IMFMediaSink **media_sink)
{
    FIXME("%p, %p: stub.\n", bytestream, media_sink);
    if (!media_sink) return E_POINTER;
    *media_sink = NULL;
    if (!bytestream) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateASFStreamingMediaSinkActivate(IMFActivate *bs_activate, IUnknown *content_info,
        IMFActivate **activate)
{
    FIXME("%p, %p, %p: stub.\n", bs_activate, content_info, activate);
    if (!activate) return E_POINTER;
    *activate = NULL;
    if (!bs_activate || !content_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreatePresentationDescriptorFromASFProfile(IUnknown *profile,
        IMFPresentationDescriptor **pd)
{
    FIXME("%p, %p: stub.\n", profile, pd);
    if (!pd) return E_POINTER;
    *pd = NULL;
    if (!profile) return E_INVALIDARG;
    return E_NOTIMPL;
}

/* =========================================================================
 * PMP, Protected Environment, Signed Library & System/Local IDs
 * ========================================================================= */

HRESULT WINAPI MFCreatePMPHost(DWORD flags, void **host, IMFAttributes **attrs)
{
    FIXME("%#lx, %p, %p: stub.\n", flags, host, attrs);
    if (!host) return E_POINTER;
    *host = NULL;
    if (attrs) *attrs = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreatePMPMediaSession(DWORD flags, IMFAttributes *config,
        IMFMediaSession **session, IMFActivate **enabler)
{
    FIXME("%#lx, %p, %p, %p: stub.\n", flags, config, session, enabler);
    if (!session) return E_POINTER;
    *session = NULL;
    if (enabler) *enabler = NULL;
    return MFCreateMediaSession(config, session);
}

HRESULT WINAPI MFCreatePMPServer(DWORD flags, void **server)
{
    FIXME("%#lx, %p: stub.\n", flags, server);
    if (!server) return E_POINTER;
    *server = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateProtectedEnvironmentAccess(void **access)
{
    FIXME("%p: stub.\n", access);
    if (!access) return E_POINTER;
    *access = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateEncryptedMediaExtensionsStoreActivate(IUnknown *host_app,
        IStream *stream, LPCWSTR class_id, IMFActivate **activate)
{
    FIXME("%p, %p, %s, %p: stub.\n", host_app, stream, debugstr_w(class_id), activate);
    if (!activate) return E_POINTER;
    *activate = NULL;
    if (!host_app || !class_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSystemId(void **system_id)
{
    FIXME("%p: stub.\n", system_id);
    if (!system_id) return E_POINTER;
    *system_id = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetLocalId(const BYTE *verifier, UINT32 size, LPWSTR *id)
{
    FIXME("%p, %u, %p: stub.\n", verifier, size, id);
    if (!id) return E_POINTER;
    *id = NULL;
    if (!verifier || !size) return E_INVALIDARG;
    return E_NOTIMPL;
}

struct signed_library
{
    IMFSignedLibrary IMFSignedLibrary_iface;
    LONG ref;
    HMODULE module;
};

static struct signed_library *impl_from_IMFSignedLibrary(IMFSignedLibrary *iface)
{
    return CONTAINING_RECORD(iface, struct signed_library, IMFSignedLibrary_iface);
}

static HRESULT WINAPI signed_library_QueryInterface(IMFSignedLibrary *iface, REFIID riid, void **out)
{
    if (IsEqualIID(riid, &IID_IMFSignedLibrary) || IsEqualIID(riid, &IID_IUnknown))
    {
        *out = iface;
        IMFSignedLibrary_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI signed_library_AddRef(IMFSignedLibrary *iface)
{
    struct signed_library *lib = impl_from_IMFSignedLibrary(iface);
    return InterlockedIncrement(&lib->ref);
}

static ULONG WINAPI signed_library_Release(IMFSignedLibrary *iface)
{
    struct signed_library *lib = impl_from_IMFSignedLibrary(iface);
    ULONG ref = InterlockedDecrement(&lib->ref);
    if (!ref)
    {
        if (lib->module)
            FreeLibrary(lib->module);
        free(lib);
    }
    return ref;
}

static HRESULT WINAPI signed_library_GetProcedureAddress(IMFSignedLibrary *iface, LPCSTR name, PVOID *address)
{
    struct signed_library *lib = impl_from_IMFSignedLibrary(iface);
    FARPROC proc;

    if (!name || !address)
        return E_INVALIDARG;

    *address = NULL;
    if (!(proc = GetProcAddress(lib->module, name)))
        return HRESULT_FROM_WIN32(GetLastError());

    *address = (void *)proc;
    return S_OK;
}

static const IMFSignedLibraryVtbl signed_library_vtbl =
{
    signed_library_QueryInterface,
    signed_library_AddRef,
    signed_library_Release,
    signed_library_GetProcedureAddress,
};

HRESULT WINAPI MFLoadSignedLibrary(LPCWSTR name, IMFSignedLibrary **lib)
{
    struct signed_library *obj;
    HMODULE mod;

    TRACE("%s, %p.\n", debugstr_w(name), lib);

    if (!lib)
        return E_POINTER;

    *lib = NULL;
    if (!name || !*name)
        return E_INVALIDARG;

    if (!(mod = LoadLibraryW(name)))
        return HRESULT_FROM_WIN32(GetLastError());

    if (!(obj = calloc(1, sizeof(*obj))))
    {
        FreeLibrary(mod);
        return E_OUTOFMEMORY;
    }

    obj->IMFSignedLibrary_iface.lpVtbl = &signed_library_vtbl;
    obj->ref = 1;
    obj->module = mod;

    *lib = &obj->IMFSignedLibrary_iface;
    return S_OK;
}

HRESULT WINAPI MFRR_CreateActivate(IUnknown *unk, IMFActivate **activate)
{
    FIXME("%p, %p: stub.\n", unk, activate);
    if (!activate) return E_POINTER;
    *activate = NULL;
    return E_NOTIMPL;
}

/* =========================================================================
 * Network Cache, Credential Cache, Proxy Locator & Activation Factory
 * ========================================================================= */

HRESULT WINAPI MFCreateByteCacheFile(LPCWSTR url, IUnknown **cache_file)
{
    FIXME("%s, %p: stub.\n", debugstr_w(url), cache_file);
    if (!cache_file) return E_POINTER;
    *cache_file = NULL;
    if (!url) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateCacheManager(DWORD flags, IUnknown **manager)
{
    FIXME("%#lx, %p: stub.\n", flags, manager);
    if (!manager) return E_POINTER;
    *manager = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateCredentialCache(void **cache)
{
    FIXME("%p: stub.\n", cache);
    if (!cache) return E_POINTER;
    *cache = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateFileBlockMap(DWORD arg1, LPCWSTR path, DWORD arg3, DWORD arg4,
        void *arg5, void *arg6, void *arg7, IUnknown **block_map)
{
    FIXME("%#lx, %s, %#lx, %#lx, %p, %p, %p, %p: stub.\n",
            arg1, debugstr_w(path), arg3, arg4, arg5, arg6, arg7, block_map);
    if (!block_map) return E_POINTER;
    *block_map = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateProxyLocator(LPCWSTR protocol, IPropertyStore *proxy_config,
        void **proxy_locator)
{
    FIXME("%s, %p, %p: stub.\n", debugstr_w(protocol), proxy_config, proxy_locator);
    if (!proxy_locator) return E_POINTER;
    *proxy_locator = NULL;
    if (!protocol) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DllGetActivationFactory(void *activatable_class_id, void **factory)
{
    FIXME("%p, %p: stub.\n", activatable_class_id, factory);
    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!activatable_class_id) return E_INVALIDARG;
    return CLASS_E_CLASSNOTAVAILABLE;
}
