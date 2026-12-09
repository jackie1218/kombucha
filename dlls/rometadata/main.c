/*
 * Copyright 2024 Zhiyi Zhang for CodeWeavers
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
#include "initguid.h"
#include "objbase.h"
#include "cor.h"
#include "rometadata.h"
#include "rometadataapi.h"
#include "wine/debug.h"

#include "rometadatapriv.h"

WINE_DEFAULT_DEBUG_CHANNEL(rometadata);

struct dispenser_option
{
    GUID id;
    VARIANT value;
    WCHAR *lpwstr_copy;
};

struct metadata_dispenser
{
    IMetaDataDispenserEx IMetaDataDispenserEx_iface;
    LONG refcount;
    CRITICAL_SECTION cs;
    struct dispenser_option *options;
    ULONG options_count;
};

static inline struct metadata_dispenser *impl_from_IMetaDataDispenserEx(IMetaDataDispenserEx *iface)
{
    return CONTAINING_RECORD(iface, struct metadata_dispenser, IMetaDataDispenserEx_iface);
}

static HRESULT WINAPI MetaDataDispenser_QueryInterface(IMetaDataDispenserEx *iface, REFIID riid, void **obj)
{
    TRACE("%p %s %p\n", iface, debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;
    *obj = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualGUID(riid, &IID_IMetaDataDispenserEx)
        || IsEqualGUID(riid, &IID_IMetaDataDispenser)
        || IsEqualGUID(riid, &IID_IUnknown))
    {
        *obj = iface;
        IMetaDataDispenserEx_AddRef(iface);
        return S_OK;
    }

    FIXME("Unsupported interface %s\n", debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI MetaDataDispenser_AddRef(IMetaDataDispenserEx *iface)
{
    struct metadata_dispenser *this = impl_from_IMetaDataDispenserEx(iface);
    ULONG ref = InterlockedIncrement(&this->refcount);

    TRACE("%p ref=%lu\n", this, ref);

    return ref;
}

static ULONG WINAPI MetaDataDispenser_Release(IMetaDataDispenserEx *iface)
{
    struct metadata_dispenser *this = impl_from_IMetaDataDispenserEx(iface);
    ULONG ref = InterlockedDecrement(&this->refcount);

    TRACE("%p ref=%lu\n", this, ref);

    if (ref == 0)
    {
        ULONG i;
        for (i = 0; i < this->options_count; i++)
        {
            if (V_VT(&this->options[i].value) == VT_LPWSTR)
                free(this->options[i].lpwstr_copy);
            else
                VariantClear(&this->options[i].value);
        }
        free(this->options);
        DeleteCriticalSection(&this->cs);
        free(this);
    }

    return ref;
}

static HRESULT WINAPI MetaDataDispenser_DefineScope(IMetaDataDispenserEx *iface, REFCLSID rclsid,
                                                    DWORD create_flags, REFIID riid, IUnknown **obj)
{
    FIXME("%p %s %lx %s %p\n", iface, debugstr_guid(rclsid), create_flags, debugstr_guid(riid),
            obj);
    return E_NOTIMPL;
}

static HRESULT WINAPI MetaDataDispenser_OpenScope(IMetaDataDispenserEx *iface, const WCHAR *scope,
                                                  DWORD open_flags, REFIID riid, IUnknown **obj)
{
    IMetaDataTables *tables;
    HRESULT hr;

    TRACE("%p %s %lx %s %p\n", iface, debugstr_w(scope), open_flags, debugstr_guid(riid), obj);

    if (!obj) return E_INVALIDARG;
    *obj = NULL;
    hr = IMetaDataTables_create_from_file(scope, &tables);
    if (FAILED(hr))
        return hr;

    hr = IMetaDataTables_QueryInterface(tables, riid, (void **)obj);
    IMetaDataTables_Release(tables);
    return hr;
}

static HRESULT WINAPI MetaDataDispenser_OpenScopeOnMemory(IMetaDataDispenserEx *iface, const void *data,
                                                          ULONG data_size, DWORD open_flags, REFIID riid,
                                                          IUnknown **obj)
{
    IMetaDataTables *tables;
    HRESULT hr;

    TRACE("%p %p %lu %lx %s %p\n", iface, data, data_size, open_flags, debugstr_guid(riid), obj);

    if (!obj) return E_INVALIDARG;
    *obj = NULL;
    if (FAILED((hr = IMetaDataTables_create_from_data(data, data_size, &tables)))) return hr;
    hr = IMetaDataTables_QueryInterface(tables, riid, (void **)obj);
    IMetaDataTables_Release(tables);
    return hr;
}

static HRESULT WINAPI MetaDataDispenser_SetOption(IMetaDataDispenserEx *iface, REFGUID option_id, const VARIANT *value)
{
    struct metadata_dispenser *this = impl_from_IMetaDataDispenserEx(iface);
    struct dispenser_option *opt = NULL;
    VARIANT new_val, old_val;
    WCHAR *new_lpwstr = NULL, *old_lpwstr = NULL;
    BOOL had_old = FALSE;
    ULONG i;
    HRESULT hr = S_OK;

    TRACE("%p %s %s\n", iface, debugstr_guid(option_id), debugstr_variant(value));

    if (!option_id || !value)
        return E_INVALIDARG;

    VariantInit(&new_val);
    VariantInit(&old_val);

    if (V_VT(value) == VT_LPWSTR)
    {
        const WCHAR *src = (const WCHAR *)V_BYREF(value);
        if (src)
        {
            size_t len = wcslen(src) + 1;
            if (!(new_lpwstr = malloc(len * sizeof(WCHAR))))
                return E_OUTOFMEMORY;
            memcpy(new_lpwstr, src, len * sizeof(WCHAR));
        }
        V_VT(&new_val) = VT_LPWSTR;
        V_BYREF(&new_val) = new_lpwstr;
    }
    else
    {
        hr = VariantCopy(&new_val, value);
        if (FAILED(hr))
            return hr;
    }

    EnterCriticalSection(&this->cs);
    for (i = 0; i < this->options_count; i++)
    {
        if (IsEqualGUID(&this->options[i].id, option_id))
        {
            opt = &this->options[i];
            break;
        }
    }
    if (!opt)
    {
        struct dispenser_option *tmp = realloc(this->options, (this->options_count + 1) * sizeof(*tmp));
        if (!tmp)
        {
            LeaveCriticalSection(&this->cs);
            if (V_VT(&new_val) == VT_LPWSTR)
                free(new_lpwstr);
            else
                VariantClear(&new_val);
            return E_OUTOFMEMORY;
        }
        this->options = tmp;
        opt = &this->options[this->options_count++];
        memset(opt, 0, sizeof(*opt));
        VariantInit(&opt->value);
        opt->id = *option_id;
    }
    else
    {
        had_old = TRUE;
        old_val = opt->value;
        old_lpwstr = opt->lpwstr_copy;
    }

    opt->value = new_val;
    opt->lpwstr_copy = new_lpwstr;
    LeaveCriticalSection(&this->cs);

    if (had_old)
    {
        if (V_VT(&old_val) == VT_LPWSTR)
            free(old_lpwstr);
        else
            VariantClear(&old_val);
    }
    return S_OK;
}

static HRESULT WINAPI MetaDataDispenser_GetOption(IMetaDataDispenserEx *iface, REFGUID optionid, VARIANT *value)
{
    struct metadata_dispenser *this = impl_from_IMetaDataDispenserEx(iface);
    ULONG i;
    HRESULT hr = E_INVALIDARG;

    TRACE("%p %s %p\n", iface, debugstr_guid(optionid), value);

    if (!optionid || !value)
        return E_INVALIDARG;

    VariantInit(value);

    EnterCriticalSection(&this->cs);
    for (i = 0; i < this->options_count; i++)
    {
        if (IsEqualGUID(&this->options[i].id, optionid))
        {
            if (V_VT(&this->options[i].value) == VT_LPWSTR)
            {
                V_VT(value) = VT_LPWSTR;
                V_BYREF(value) = this->options[i].lpwstr_copy;
                hr = S_OK;
            }
            else
            {
                hr = VariantCopy(value, &this->options[i].value);
            }
            break;
        }
    }
    LeaveCriticalSection(&this->cs);
    return hr;
}

static HRESULT WINAPI MetaDataDispenser_OpenScopeOnITypeInfo(IMetaDataDispenserEx *iface, ITypeInfo *type_info,
                                                             DWORD open_flags, REFIID riid, IUnknown **obj)
{
    FIXME("%p %p %lu %s %p\n", iface, type_info, open_flags, debugstr_guid(riid), obj);
    return E_NOTIMPL;
}

static HRESULT WINAPI MetaDataDispenser_GetCORSystemDirectory(IMetaDataDispenserEx *iface, WCHAR *buffer,
                                                              DWORD buffer_size, DWORD *return_length)
{
    FIXME("%p %p %lu %p\n", iface, buffer, buffer_size, return_length);
    return E_NOTIMPL;
}

static HRESULT WINAPI MetaDataDispenser_FindAssembly(IMetaDataDispenserEx *iface, const WCHAR *app_base,
                                                     const WCHAR *private_bin, const WCHAR *global_bin,
                                                     const WCHAR *assembly_name, WCHAR *name, ULONG name_size,
                                                     ULONG *return_length)
{
    FIXME("%p %s %s %s %s %p %lu %p\n", iface, debugstr_w(app_base), debugstr_w(private_bin),
          debugstr_w(global_bin), debugstr_w(assembly_name), name, name_size, return_length);
    return E_NOTIMPL;
}

static HRESULT WINAPI MetaDataDispenser_FindAssemblyModule(IMetaDataDispenserEx *iface, const WCHAR *app_base,
                                                           const WCHAR *private_bin, const WCHAR *global_bin,
                                                           const WCHAR *assembly_name, const WCHAR *module_name,
                                                           WCHAR *name, ULONG name_size, ULONG *return_length)
{
    FIXME("%p %s %s %s %s %s %p %lu %p\n", iface, debugstr_w(app_base), debugstr_w(private_bin),
          debugstr_w(global_bin), debugstr_w(assembly_name), debugstr_w(module_name), name, name_size, return_length);
    return E_NOTIMPL;
}

static const struct IMetaDataDispenserExVtbl MetaDataDispenserExVtbl =
{
    MetaDataDispenser_QueryInterface,
    MetaDataDispenser_AddRef,
    MetaDataDispenser_Release,
    MetaDataDispenser_DefineScope,
    MetaDataDispenser_OpenScope,
    MetaDataDispenser_OpenScopeOnMemory,
    MetaDataDispenser_SetOption,
    MetaDataDispenser_GetOption,
    MetaDataDispenser_OpenScopeOnITypeInfo,
    MetaDataDispenser_GetCORSystemDirectory,
    MetaDataDispenser_FindAssembly,
    MetaDataDispenser_FindAssemblyModule
};

STDAPI MetaDataGetDispenser(REFCLSID rclsid, REFIID riid, void **obj)
{
    struct metadata_dispenser *dispenser;
    HRESULT hr;

    TRACE("%s %s %p\n", debugstr_guid(rclsid), debugstr_guid(riid), obj);

    if (!obj) return E_INVALIDARG;
    *obj = NULL;
    if (!rclsid || !IsEqualGUID(rclsid, &CLSID_CorMetaDataDispenser))
        return CLASS_E_CLASSNOTAVAILABLE;

    dispenser = calloc(1, sizeof(*dispenser));
    if (!dispenser)
        return E_OUTOFMEMORY;

    dispenser->IMetaDataDispenserEx_iface.lpVtbl = &MetaDataDispenserExVtbl;
    dispenser->refcount = 1;
    InitializeCriticalSection(&dispenser->cs);

    hr = IMetaDataDispenserEx_QueryInterface(&dispenser->IMetaDataDispenserEx_iface, riid, obj);
    IMetaDataDispenserEx_Release(&dispenser->IMetaDataDispenserEx_iface);
    return hr;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, void *reserved)
{
    TRACE("inst %p, reason %lu, reserved %p.\n", inst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(inst);

    return TRUE;
}
