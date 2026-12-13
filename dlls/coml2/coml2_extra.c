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

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

static void *get_ole32_proc(const char *name)
{
    static HMODULE ole32_mod;
    HMODULE mod = ole32_mod;

    if (!mod)
    {
        mod = GetModuleHandleW(L"ole32.dll");
        if (!mod) mod = LoadLibraryW(L"ole32.dll");
        if (mod) ole32_mod = mod;
    }
    return mod ? GetProcAddress(mod, name) : NULL;
}

HRESULT WINAPI Coml2DllGetClassObject(REFCLSID clsid, REFIID iid, void **ppv)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(clsid), debugstr_guid(iid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **ppv)
{
    return Coml2DllGetClassObject(clsid, iid, ppv);
}

HRESULT WINAPI StgCreateDocfile(const OLECHAR *name, DWORD grf_mode, DWORD reserved, IStorage **stg)
{
    HRESULT (WINAPI *fn)(const OLECHAR *, DWORD, DWORD, IStorage **) = get_ole32_proc("StgCreateDocfile");
    if (fn) return fn(name, grf_mode, reserved, stg);
    if (stg) *stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgCreateDocfileOnILockBytes(ILockBytes *lkbyt, DWORD grf_mode, DWORD reserved, IStorage **stg)
{
    HRESULT (WINAPI *fn)(ILockBytes *, DWORD, DWORD, IStorage **) = get_ole32_proc("StgCreateDocfileOnILockBytes");
    if (fn) return fn(lkbyt, grf_mode, reserved, stg);
    if (stg) *stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgCreatePropStg(IUnknown *unk, REFFMTID fmtid, const CLSID *clsid,
        DWORD grf_flags, DWORD reserved, IPropertyStorage **prop_stg)
{
    HRESULT (WINAPI *fn)(IUnknown *, REFFMTID, const CLSID *, DWORD, DWORD, IPropertyStorage **) = get_ole32_proc("StgCreatePropStg");
    if (fn) return fn(unk, fmtid, clsid, grf_flags, reserved, prop_stg);
    if (prop_stg) *prop_stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgCreateStorageEx(const WCHAR *name, DWORD grf_mode, DWORD stgfmt,
        DWORD grf_attrs, STGOPTIONS *stg_options, PSECURITY_DESCRIPTOR sd, REFIID riid, void **out)
{
    HRESULT (WINAPI *fn)(const WCHAR *, DWORD, DWORD, DWORD, STGOPTIONS *, PSECURITY_DESCRIPTOR, REFIID, void **) = get_ole32_proc("StgCreateStorageEx");
    if (fn) return fn(name, grf_mode, stgfmt, grf_attrs, stg_options, sd, riid, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgOpenPropStg(IUnknown *unk, REFFMTID fmtid, DWORD grf_flags,
        DWORD reserved, IPropertyStorage **prop_stg)
{
    HRESULT (WINAPI *fn)(IUnknown *, REFFMTID, DWORD, DWORD, IPropertyStorage **) = get_ole32_proc("StgOpenPropStg");
    if (fn) return fn(unk, fmtid, grf_flags, reserved, prop_stg);
    if (prop_stg) *prop_stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgOpenStorage(const OLECHAR *name, IStorage *priority, DWORD grf_mode,
        SNB exclude, DWORD reserved, IStorage **stg)
{
    HRESULT (WINAPI *fn)(const OLECHAR *, IStorage *, DWORD, SNB, DWORD, IStorage **) = get_ole32_proc("StgOpenStorage");
    if (fn) return fn(name, priority, grf_mode, exclude, reserved, stg);
    if (stg) *stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgOpenStorageEx(const WCHAR *name, DWORD grf_mode, DWORD stgfmt,
        DWORD grf_attrs, STGOPTIONS *stg_options, void *reserved, REFIID riid, void **out)
{
    HRESULT (WINAPI *fn)(const WCHAR *, DWORD, DWORD, DWORD, STGOPTIONS *, void *, REFIID, void **) = get_ole32_proc("StgOpenStorageEx");
    if (fn) return fn(name, grf_mode, stgfmt, grf_attrs, stg_options, reserved, riid, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgOpenStorageOnILockBytes(ILockBytes *lkbyt, IStorage *priority, DWORD grf_mode,
        SNB exclude, DWORD reserved, IStorage **stg)
{
    HRESULT (WINAPI *fn)(ILockBytes *, IStorage *, DWORD, SNB, DWORD, IStorage **) = get_ole32_proc("StgOpenStorageOnILockBytes");
    if (fn) return fn(lkbyt, priority, grf_mode, exclude, reserved, stg);
    if (stg) *stg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI StgSetTimes(const WCHAR *name, const FILETIME *ctime,
        const FILETIME *atime, const FILETIME *mtime)
{
    HRESULT (WINAPI *fn)(const WCHAR *, const FILETIME *, const FILETIME *, const FILETIME *) = get_ole32_proc("StgSetTimes");
    if (fn) return fn(name, ctime, atime, mtime);
    return E_NOTIMPL;
}
