/*
 * propsys main
 *
 * Copyright 1997, 2002 Alexandre Julliard
 * Copyright 2008 James Hawkins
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
#include <stdio.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winuser.h"
#include "objbase.h"
#include "rpcproxy.h"
#include "shlwapi.h"
#include "propsys.h"
#include "propkey.h"
#include "propvarutil.h"
#include "wine/debug.h"

#include "propsys_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(propsys);

#define MIN_CANONICAL_FILETIME 0x000000c92a69c000ULL

static HRESULT check_com_initialized(void)
{
    APTTYPE type;
    APTTYPEQUALIFIER qualifier;
    return CoGetApartmentType(&type, &qualifier);
}

static HRESULT WINAPI ClassFactory_QueryInterface(IClassFactory *iface, REFIID riid, void **ppv)
{
    *ppv = NULL;

    if (IsEqualGUID(&IID_IUnknown, riid))
    {
        TRACE("(%p)->(IID_IUnknown %p)\n", iface, ppv);
        *ppv = iface;
    }
    else if (IsEqualGUID(&IID_IClassFactory, riid))
    {
        TRACE("(%p)->(IID_IClassFactory %p)\n", iface, ppv);
        *ppv = iface;
    }

    if (*ppv)
    {
        IUnknown_AddRef((IUnknown *)*ppv);
        return S_OK;
    }

    FIXME("(%p)->(%s %p)\n", iface, debugstr_guid(riid), ppv);
    return E_NOINTERFACE;
}

static ULONG WINAPI ClassFactory_AddRef(IClassFactory *iface)
{
    TRACE("(%p)\n", iface);
    return 2;
}

static ULONG WINAPI ClassFactory_Release(IClassFactory *iface)
{
    TRACE("(%p)\n", iface);
    return 1;
}

static HRESULT WINAPI ClassFactory_LockServer(IClassFactory *iface, BOOL fLock)
{
    TRACE("(%p)->(%x)\n", iface, fLock);
    return S_OK;
}

static HRESULT WINAPI InMemoryPropertyStoreFactory_CreateInstance(IClassFactory *iface, IUnknown *outer,
        REFIID riid, void **ppv)
{
    TRACE("(%p %s %p)\n", outer, debugstr_guid(riid), ppv);
    return PropertyStore_CreateInstance(outer, riid, ppv);
}

static const IClassFactoryVtbl InMemoryPropertyStoreFactoryVtbl =
{
    ClassFactory_QueryInterface,
    ClassFactory_AddRef,
    ClassFactory_Release,
    InMemoryPropertyStoreFactory_CreateInstance,
    ClassFactory_LockServer
};

static IClassFactory InMemoryPropertyStoreFactory = { &InMemoryPropertyStoreFactoryVtbl };

static HRESULT WINAPI InMemoryPropertyStoreMBVFactory_CreateInstance(IClassFactory *iface, IUnknown *outer,
        REFIID riid, void **ppv)
{
    TRACE("(%p %s %p)\n", outer, debugstr_guid(riid), ppv);
    return PropertyStoreMarshalByValue_CreateInstance(outer, riid, ppv);
}

static const IClassFactoryVtbl InMemoryPropertyStoreMBVFactoryVtbl =
{
    ClassFactory_QueryInterface,
    ClassFactory_AddRef,
    ClassFactory_Release,
    InMemoryPropertyStoreMBVFactory_CreateInstance,
    ClassFactory_LockServer
};

static IClassFactory InMemoryPropertyStoreMBVFactory = { &InMemoryPropertyStoreMBVFactoryVtbl };

static IPropertySystem propsys;

static HRESULT WINAPI propsys_factory_CreateInstance(IClassFactory *iface, IUnknown *outer, REFIID iid, void **out)
{
    TRACE("%p, %p, %s, %p\n", iface, outer, debugstr_guid(iid), out);

    *out = NULL;
    if (outer)
        return CLASS_E_NOAGGREGATION;
    return IPropertySystem_QueryInterface(&propsys, iid, out);
}

static const IClassFactoryVtbl PropertySystemFactoryVtbl =
{
    ClassFactory_QueryInterface,
    ClassFactory_AddRef,
    ClassFactory_Release,
    propsys_factory_CreateInstance,
    ClassFactory_LockServer
};

static IClassFactory PropertySystemFactory = { &PropertySystemFactoryVtbl };

extern HRESULT WINAPI PROPSYS_DllGetClassObject(REFCLSID, REFIID, LPVOID *);

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    TRACE("%s %s %p\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (IsEqualGUID(&CLSID_InMemoryPropertyStore, rclsid))
    {
        TRACE("(CLSID_InMemoryPropertyStore %s %p)\n", debugstr_guid(riid), ppv);
        return IClassFactory_QueryInterface(&InMemoryPropertyStoreFactory, riid, ppv);
    }
    if (IsEqualGUID(&CLSID_InMemoryPropertyStoreMarshalByValue, rclsid))
    {
        TRACE("(CLSID_InMemoryPropertyStoreMarshalByValue %s %p)\n", debugstr_guid(riid), ppv);
        return IClassFactory_QueryInterface(&InMemoryPropertyStoreMBVFactory, riid, ppv);
    }
    if (IsEqualGUID(&CLSID_PropertySystem, rclsid))
    {
        TRACE("(CLSID_PropertySystem %s %p)\n", debugstr_guid(riid), ppv);
        return IClassFactory_QueryInterface(&PropertySystemFactory, riid, ppv);
    }

    return PROPSYS_DllGetClassObject(rclsid, riid, ppv);
}

/* =========================================================================
 * Generic Display Formatting & Canonical Coercion
 * ========================================================================= */

static WCHAR *alloc_sanitized_wide(const WCHAR *src)
{
    SIZE_T len, i, out_len = 0;
    WCHAR *out;

    if (!src) src = L"";
    len = wcslen(src);
    out = CoTaskMemAlloc((len + 1) * sizeof(WCHAR));
    if (!out) return NULL;

    for (i = 0; i < len; i++)
    {
        WCHAR ch = src[i];
        if (ch == '\r')
        {
            if (i + 1 < len && src[i + 1] == '\n')
                i++;
            out[out_len++] = ' ';
        }
        else if (ch == '\n' || ch == '\t')
        {
            out[out_len++] = ' ';
        }
        else
        {
            out[out_len++] = ch;
        }
    }
    out[out_len] = 0;
    return out;
}

static HRESULT format_filetime_display(const FILETIME *ft, PROPDESC_FORMAT_FLAGS flags, LPWSTR *display)
{
    FILETIME local_ft;
    SYSTEMTIME st;
    WCHAR date_buf[128] = {0}, time_buf[128] = {0}, full_buf[260];
    BOOL show_date = !(flags & PDFF_HIDEDATE);
    BOOL show_time = !(flags & PDFF_HIDETIME);
    DWORD date_flags = (flags & PDFF_LONGDATE) ? DATE_LONGDATE : DATE_SHORTDATE;
    DWORD time_flags = (flags & PDFF_SHORTTIME) ? TIME_NOSECONDS : 0;

    if (!FileTimeToLocalFileTime(ft, &local_ft) || !FileTimeToSystemTime(&local_ft, &st))
        return E_FAIL;

    if (show_date)
        GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, date_flags, &st, NULL, date_buf, ARRAY_SIZE(date_buf), NULL);
    if (show_time)
        GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, time_flags, &st, NULL, time_buf, ARRAY_SIZE(time_buf));

    if (show_date && date_buf[0] && show_time && time_buf[0])
        swprintf(full_buf, ARRAY_SIZE(full_buf), L"%s %s", date_buf, time_buf);
    else if (show_date && date_buf[0])
        wcscpy(full_buf, date_buf);
    else if (show_time && time_buf[0])
        wcscpy(full_buf, time_buf);
    else
        full_buf[0] = 0;

    *display = CoTaskMemAlloc((wcslen(full_buf) + 1) * sizeof(WCHAR));
    if (!*display) return E_OUTOFMEMORY;
    wcscpy(*display, full_buf);
    return full_buf[0] ? S_OK : S_FALSE;
}

HRESULT propsys_format_generic(REFPROPVARIANT propvar, PROPDESC_FORMAT_FLAGS flags, LPWSTR *display)
{
    VARTYPE base;
    HRESULT hr;

    if (!display)
        return E_POINTER;
    *display = NULL;

    if (!propvar || !propvar_is_valid(propvar))
        return E_INVALIDARG;

    base = propvar->vt & VT_TYPEMASK;
    if (base == VT_UNKNOWN || base == VT_STREAM || base == VT_STREAMED_OBJECT)
        return E_INVALIDARG;

    if (propvar->vt == VT_EMPTY || propvar->vt == VT_NULL)
    {
        *display = CoTaskMemAlloc(sizeof(WCHAR));
        if (!*display) return E_OUTOFMEMORY;
        (*display)[0] = 0;
        return S_FALSE;
    }

    if (propvar->vt & (VT_VECTOR | VT_ARRAY))
    {
        ULONG count = PropVariantGetElementCount(propvar), i;
        WCHAR **parts;
        SIZE_T total = 0;
        WCHAR *buf, *p;

        if (count == 0)
        {
            *display = CoTaskMemAlloc(sizeof(WCHAR));
            if (!*display) return E_OUTOFMEMORY;
            (*display)[0] = 0;
            return S_FALSE;
        }

        parts = calloc(count, sizeof(WCHAR *));
        if (!parts) return E_OUTOFMEMORY;

        hr = S_OK;
        for (i = 0; i < count; i++)
        {
            PROPVARIANT elem;
            hr = InitPropVariantFromPropVariantVectorElem(propvar, i, &elem);
            if (SUCCEEDED(hr))
            {
                hr = propsys_format_generic(&elem, flags, &parts[i]);
                PropVariantClear(&elem);
            }
            if (FAILED(hr)) break;
            if (!parts[i])
            {
                parts[i] = CoTaskMemAlloc(sizeof(WCHAR));
                if (!parts[i]) { hr = E_OUTOFMEMORY; break; }
                parts[i][0] = 0;
            }
            total += wcslen(parts[i]);
            if (i + 1 < count) total += 2;
        }

        if (SUCCEEDED(hr))
        {
            buf = CoTaskMemAlloc((total + 1) * sizeof(WCHAR));
            if (!buf)
                hr = E_OUTOFMEMORY;
            else
            {
                p = buf;
                for (i = 0; i < count; i++)
                {
                    SIZE_T l = wcslen(parts[i]);
                    memcpy(p, parts[i], l * sizeof(WCHAR));
                    p += l;
                    if (i + 1 < count) { *p++ = ';'; *p++ = ' '; }
                }
                *p = 0;
                *display = buf;
                hr = buf[0] ? S_OK : S_FALSE;
            }
        }

        for (i = 0; i < count; i++)
            CoTaskMemFree(parts[i]);
        free(parts);
        return hr;
    }

    switch (propvar->vt)
    {
    case VT_LPWSTR:
        *display = alloc_sanitized_wide(propvar->pwszVal);
        if (!*display) return E_OUTOFMEMORY;
        return (*display)[0] ? S_OK : S_FALSE;

    case VT_BSTR:
        *display = alloc_sanitized_wide(propvar->bstrVal);
        if (!*display) return E_OUTOFMEMORY;
        return (*display)[0] ? S_OK : S_FALSE;

    case VT_LPSTR:
    {
        WCHAR *wide = NULL;
        hr = PropVariantToStringAlloc(propvar, &wide);
        if (FAILED(hr)) return hr;
        *display = alloc_sanitized_wide(wide);
        CoTaskMemFree(wide);
        if (!*display) return E_OUTOFMEMORY;
        return (*display)[0] ? S_OK : S_FALSE;
    }

    case VT_BOOL:
    {
        const WCHAR *s = (propvar->boolVal != VARIANT_FALSE) ? L"Yes" : L"No";
        *display = CoTaskMemAlloc((wcslen(s) + 1) * sizeof(WCHAR));
        if (!*display) return E_OUTOFMEMORY;
        wcscpy(*display, s);
        return S_OK;
    }

    case VT_FILETIME:
        return format_filetime_display(&propvar->filetime, flags, display);

    case VT_DATE:
    {
        FILETIME ft;
        hr = PropVariantToFileTime(propvar, PSTF_UTC, &ft);
        if (FAILED(hr)) return hr;
        return format_filetime_display(&ft, flags, display);
    }

    default:
        hr = PropVariantToStringAlloc(propvar, display);
        if (SUCCEEDED(hr) && (!*display || !(*display)[0]))
            return S_FALSE;
        return hr;
    }
}

static BOOL is_whitespace_only_w(const WCHAR *s)
{
    if (!s || !*s) return FALSE;
    while (*s)
    {
        if (!IsCharSpaceW(*s))
            return FALSE;
        s++;
    }
    return TRUE;
}

HRESULT propsys_coerce_value(VARTYPE target_vt, PROPVARIANT *propvar)
{
    PROPVARIANT tmp;
    HRESULT hr;

    if (!propvar)
        return E_INVALIDARG;

    if (propvar->vt == VT_EMPTY)
        return S_OK;

    if (propvar->vt == VT_NULL)
    {
        propvar->vt = VT_EMPTY;
        return S_OK;
    }

    if ((propvar->vt & (VT_VECTOR | VT_ARRAY)) && PropVariantGetElementCount(propvar) == 0)
    {
        PropVariantClear(propvar);
        return S_OK;
    }

    /* Empty / whitespace-only string check */
    if (propvar->vt == VT_LPWSTR || propvar->vt == VT_BSTR || propvar->vt == VT_LPSTR)
    {
        WCHAR *wide = NULL;
        const WCHAR *s;

        if (propvar->vt == VT_LPWSTR)
            s = propvar->pwszVal;
        else if (propvar->vt == VT_BSTR)
            s = propvar->bstrVal;
        else
        {
            if (!propvar->pszVal)
                s = NULL;
            else
            {
                hr = PropVariantToStringAlloc(propvar, &wide);
                if (FAILED(hr))
                {
                    PropVariantClear(propvar);
                    return TYPE_E_TYPEMISMATCH;
                }
                s = wide;
            }
        }

        if (!s || !*s)
        {
            CoTaskMemFree(wide);
            PropVariantClear(propvar);
            return S_OK;
        }
        if (is_whitespace_only_w(s))
        {
            CoTaskMemFree(wide);
            PropVariantClear(propvar);
            return INPLACE_S_TRUNCATED;
        }
        CoTaskMemFree(wide);
    }

    /* Minimum canonical FILETIME check */
    if (propvar->vt == VT_FILETIME)
    {
        ULARGE_INTEGER uli;
        uli.LowPart = propvar->filetime.dwLowDateTime;
        uli.HighPart = propvar->filetime.dwHighDateTime;
        if (uli.QuadPart < MIN_CANONICAL_FILETIME)
        {
            PropVariantClear(propvar);
            return INPLACE_S_TRUNCATED;
        }
    }

    /* Structural string/vector coercion */
    if (target_vt == VT_LPWSTR && (propvar->vt == (VT_VECTOR | VT_LPWSTR) || propvar->vt == (VT_VECTOR | VT_BSTR)))
    {
        WCHAR *joined = NULL;
        hr = PropVariantToStringAlloc(propvar, &joined);
        if (FAILED(hr))
        {
            PropVariantClear(propvar);
            return TYPE_E_TYPEMISMATCH;
        }
        PropVariantClear(propvar);
        propvar->vt = VT_LPWSTR;
        propvar->pwszVal = joined;
        return S_OK;
    }

    if (target_vt == (VT_VECTOR | VT_LPWSTR) &&
        (propvar->vt == VT_LPWSTR || propvar->vt == VT_BSTR || propvar->vt == VT_LPSTR))
    {
        WCHAR *wide = NULL;
        hr = PropVariantToStringAlloc(propvar, &wide);
        if (SUCCEEDED(hr))
        {
            hr = InitPropVariantFromStringAsVector(wide, &tmp);
            CoTaskMemFree(wide);
        }
        if (FAILED(hr))
        {
            PropVariantClear(propvar);
            return TYPE_E_TYPEMISMATCH;
        }
        PropVariantClear(propvar);
        if (tmp.vt == (VT_VECTOR | VT_LPWSTR) && tmp.calpwstr.cElems == 0)
        {
            PropVariantClear(&tmp);
            return INPLACE_S_TRUNCATED;
        }
        *propvar = tmp;
        return S_OK;
    }

    /* General type coercion */
    if (target_vt != VT_NULL && target_vt != VT_EMPTY && propvar->vt != target_vt)
    {
        hr = PropVariantChangeType(&tmp, propvar, 0, target_vt);
        if (FAILED(hr))
        {
            PropVariantClear(propvar);
            return (hr == E_INVALIDARG) ? E_INVALIDARG : TYPE_E_TYPEMISMATCH;
        }
        PropVariantClear(propvar);
        *propvar = tmp;

        if (propvar->vt == VT_FILETIME)
        {
            ULARGE_INTEGER uli;
            uli.LowPart = propvar->filetime.dwLowDateTime;
            uli.HighPart = propvar->filetime.dwHighDateTime;
            if (uli.QuadPart < MIN_CANONICAL_FILETIME)
            {
                PropVariantClear(propvar);
                return INPLACE_S_TRUNCATED;
            }
        }
    }

    return S_OK;
}

HRESULT propsys_is_value_canonical(VARTYPE target_vt, REFPROPVARIANT propvar)
{
    if (!propvar || !propvar_is_valid(propvar))
        return S_FALSE;

    if (propvar->vt == VT_EMPTY)
        return S_OK;

    if (propvar->vt == VT_NULL)
        return S_FALSE;

    if ((propvar->vt & (VT_VECTOR | VT_ARRAY)) && PropVariantGetElementCount(propvar) == 0)
        return S_FALSE;

    if (target_vt != VT_NULL && target_vt != VT_EMPTY && propvar->vt != target_vt)
        return S_FALSE;

    if (propvar->vt == VT_LPWSTR)
    {
        if (!propvar->pwszVal || !propvar->pwszVal[0] || is_whitespace_only_w(propvar->pwszVal))
            return S_FALSE;
    }
    else if (propvar->vt == VT_BSTR)
    {
        if (!propvar->bstrVal || !propvar->bstrVal[0] || is_whitespace_only_w(propvar->bstrVal))
            return S_FALSE;
    }
    else if (propvar->vt == VT_FILETIME)
    {
        ULARGE_INTEGER uli;
        uli.LowPart = propvar->filetime.dwLowDateTime;
        uli.HighPart = propvar->filetime.dwHighDateTime;
        if (uli.QuadPart < MIN_CANONICAL_FILETIME)
            return S_FALSE;
    }

    return S_OK;
}

/* =========================================================================
 * IPropertySystem implementation
 * ========================================================================= */

static HRESULT propdesc_get_by_name(const WCHAR *name, IPropertyDescription **desc);

static HRESULT WINAPI propsys_QueryInterface(IPropertySystem *iface, REFIID riid, void **obj)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), obj);
    if (!obj) return E_POINTER;
    *obj = NULL;

    if (IsEqualIID(riid, &IID_IPropertySystem) || IsEqualIID(riid, &IID_IUnknown))
    {
        *obj = iface;
        IPropertySystem_AddRef(iface);
        return S_OK;
    }

    FIXME("%s\n", debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI propsys_AddRef(IPropertySystem *iface)
{
    return 2;
}

static ULONG WINAPI propsys_Release(IPropertySystem *iface)
{
    return 1;
}

static HRESULT WINAPI propsys_GetPropertyDescription(IPropertySystem *iface,
    REFPROPERTYKEY propkey, REFIID riid, void **ppv)
{
    HRESULT hr;
    IPropertyDescription *desc;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_propkey(propkey), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    hr = propsys_get_property_description_by_key(propkey, &desc);
    if (FAILED(hr))
    {
        FIXME("propkey not found %s\n", debugstr_propkey(propkey));
        return hr;
    }

    hr = IPropertyDescription_QueryInterface(desc, riid, ppv);
    IPropertyDescription_Release(desc);
    return hr;
}

static HRESULT WINAPI propsys_GetPropertyDescriptionByName(IPropertySystem *iface,
    LPCWSTR canonical_name, REFIID riid, void **ppv)
{
    HRESULT hr;
    IPropertyDescription *desc;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_w(canonical_name), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    if (!canonical_name)
        return E_INVALIDARG;

    hr = propdesc_get_by_name(canonical_name, &desc);
    if (FAILED(hr))
    {
        FIXME("canonical_name not found %s\n", debugstr_w(canonical_name));
        return hr;
    }
    hr = IPropertyDescription_QueryInterface(desc, riid, ppv);
    IPropertyDescription_Release(desc);
    return hr;
}

static HRESULT WINAPI propsys_GetPropertyDescriptionListFromString(IPropertySystem *iface,
    LPCWSTR proplist, REFIID riid, void **ppv)
{
    return PSGetPropertyDescriptionListFromString(proplist, riid, ppv);
}

static HRESULT WINAPI propsys_EnumeratePropertyDescriptions(IPropertySystem *iface,
    PROPDESC_ENUMFILTER filter, REFIID riid, void **ppv)
{
    FIXME("%d %s %p: stub\n", filter, debugstr_guid(riid), ppv);
    return E_NOTIMPL;
}

static HRESULT WINAPI propsys_FormatForDisplayAlloc(IPropertySystem *iface,
    REFPROPERTYKEY key, REFPROPVARIANT propvar, PROPDESC_FORMAT_FLAGS flags,
    LPWSTR *text)
{
    IPropertyDescription *desc = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %#x, %p)\n", iface, debugstr_propkey(key), propvar, flags, text);

    if (!text)
        return E_POINTER;
    *text = NULL;

    if (!propvar || !propvar_is_valid(propvar))
        return E_INVALIDARG;

    if (key && SUCCEEDED(propsys_get_property_description_by_key(key, &desc)))
    {
        hr = IPropertyDescription_FormatForDisplay(desc, propvar, flags, text);
        IPropertyDescription_Release(desc);
        return hr;
    }

    return propsys_format_generic(propvar, flags, text);
}

static HRESULT WINAPI propsys_FormatForDisplay(IPropertySystem *iface,
    REFPROPERTYKEY key, REFPROPVARIANT propvar, PROPDESC_FORMAT_FLAGS flags,
    LPWSTR dest, DWORD destlen)
{
    LPWSTR alloc = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %#x, %p, %lu)\n", iface, debugstr_propkey(key), propvar, flags, dest, destlen);

    if (!dest)
        return E_POINTER;
    if (destlen == 0 || destlen > 0x7fffffff)
    {
        if (destlen != 0) dest[0] = 0;
        return E_INVALIDARG;
    }

    dest[0] = 0;
    hr = propsys_FormatForDisplayAlloc(iface, key, propvar, flags, &alloc);
    if (FAILED(hr))
        return hr;

    if (wcslen(alloc) >= destlen)
    {
        dest[0] = 0;
        CoTaskMemFree(alloc);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    wcscpy(dest, alloc);
    CoTaskMemFree(alloc);
    return hr;
}

static HRESULT WINAPI propsys_RegisterPropertySchema(IPropertySystem *iface, LPCWSTR path)
{
    return PSRegisterPropertySchema(path);
}

static HRESULT WINAPI propsys_UnregisterPropertySchema(IPropertySystem *iface, LPCWSTR path)
{
    return PSUnregisterPropertySchema(path);
}

static HRESULT WINAPI propsys_RefreshPropertySchema(IPropertySystem *iface)
{
    TRACE("(%p)\n", iface);
    return S_OK;
}

static const IPropertySystemVtbl propsysvtbl =
{
    propsys_QueryInterface,
    propsys_AddRef,
    propsys_Release,
    propsys_GetPropertyDescription,
    propsys_GetPropertyDescriptionByName,
    propsys_GetPropertyDescriptionListFromString,
    propsys_EnumeratePropertyDescriptions,
    propsys_FormatForDisplay,
    propsys_FormatForDisplayAlloc,
    propsys_RegisterPropertySchema,
    propsys_UnregisterPropertySchema,
    propsys_RefreshPropertySchema
};

static IPropertySystem propsys = { &propsysvtbl };

/* =========================================================================
 * Exported PS* API functions
 * ========================================================================= */

HRESULT WINAPI PSGetPropertySystem(REFIID riid, void **obj)
{
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_guid(riid), obj);

    if (!obj)
        return E_POINTER;
    *obj = NULL;

    hr = check_com_initialized();
    if (FAILED(hr))
        return CO_E_NOTINITIALIZED;

    return IPropertySystem_QueryInterface(&propsys, riid, obj);
}

HRESULT WINAPI PSRegisterPropertySchema(PCWSTR path)
{
    FIXME("%s stub\n", debugstr_w(path));
    return S_OK;
}

HRESULT WINAPI PSUnregisterPropertySchema(PCWSTR path)
{
    FIXME("%s stub\n", debugstr_w(path));
    return E_NOTIMPL;
}

HRESULT WINAPI PSGetPropertyDescription(REFPROPERTYKEY propkey, REFIID riid, void **ppv)
{
    HRESULT hr;
    IPropertySystem *system;

    TRACE("%p, %p, %p\n", propkey, riid, ppv);
    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (SUCCEEDED(hr))
    {
        hr = IPropertySystem_GetPropertyDescription(system, propkey, riid, ppv);
        IPropertySystem_Release(system);
    }
    return hr;
}

HRESULT WINAPI PSGetPropertyDescriptionByName(LPCWSTR pszCanonicalName, REFIID riid, void **ppv)
{
    HRESULT hr;
    IPropertySystem *system;

    TRACE("(%s, %s, %p)\n", debugstr_w(pszCanonicalName), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (SUCCEEDED(hr))
    {
        hr = IPropertySystem_GetPropertyDescriptionByName(system, pszCanonicalName, riid, ppv);
        IPropertySystem_Release(system);
    }
    return hr;
}

HRESULT WINAPI PSGetPropertyDescriptionListFromString(LPCWSTR proplist, REFIID riid, void **ppv)
{
    FIXME("%s, %p, %p\n", debugstr_w(proplist), riid, ppv);
    return E_NOTIMPL;
}

HRESULT WINAPI PSGetNameFromPropertyKey(REFPROPERTYKEY key, LPWSTR *name)
{
    HRESULT hr;
    IPropertySystem *system;

    TRACE("(%s, %p)\n", debugstr_propkey(key), name);
    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (SUCCEEDED(hr))
    {
        IPropertyDescription *desc;

        hr = IPropertySystem_GetPropertyDescription(system, key, &IID_IPropertyDescription, (void **)&desc);
        if (SUCCEEDED(hr))
        {
            hr = IPropertyDescription_GetCanonicalName(desc, name);
            IPropertyDescription_Release(desc);
        }
        IPropertySystem_Release(system);
    }

    return hr;
}

HRESULT WINAPI PSGetPropertyKeyFromName(PCWSTR name, PROPERTYKEY *key)
{
    HRESULT hr;
    IPropertySystem *system;

    TRACE("%s, %p\n", debugstr_w(name), debugstr_propkey(key));
    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (SUCCEEDED(hr))
    {
        IPropertyDescription *desc;
        hr = IPropertySystem_GetPropertyDescriptionByName(system, name, &IID_IPropertyDescription, (void **)&desc);
        if (SUCCEEDED(hr))
        {
            hr = IPropertyDescription_GetPropertyKey(desc, key);
            IPropertyDescription_Release(desc);
        }
        IPropertySystem_Release(system);
    }

    return hr;
}

HRESULT WINAPI PSRefreshPropertySchema(void)
{
    IPropertySystem *system;
    HRESULT hr;

    TRACE("()\n");

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (FAILED(hr))
        return hr;

    hr = IPropertySystem_RefreshPropertySchema(system);
    IPropertySystem_Release(system);
    return hr;
}

HRESULT WINAPI PSFormatForDisplay(REFPROPERTYKEY propkey, REFPROPVARIANT propvar,
                                  PROPDESC_FORMAT_FLAGS pdfFlags, LPWSTR pwszText, DWORD cchText)
{
    IPropertySystem *system;
    HRESULT hr;

    TRACE("(%s, %p, %#x, %p, %lu)\n", debugstr_propkey(propkey), propvar, pdfFlags, pwszText, cchText);

    if (!pwszText)
        return E_POINTER;
    if (cchText == 0 || cchText > 0x7fffffff)
    {
        if (cchText != 0) pwszText[0] = 0;
        return E_INVALIDARG;
    }
    pwszText[0] = 0;

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (FAILED(hr))
        return hr;

    hr = IPropertySystem_FormatForDisplay(system, propkey, propvar, pdfFlags, pwszText, cchText);
    IPropertySystem_Release(system);
    return hr;
}

HRESULT WINAPI PSFormatForDisplayAlloc(REFPROPERTYKEY key, REFPROPVARIANT propvar,
                                       PROPDESC_FORMAT_FLAGS pdff, PWSTR *ppszDisplay)
{
    IPropertySystem *system;
    HRESULT hr;

    TRACE("(%s, %p, %#x, %p)\n", debugstr_propkey(key), propvar, pdff, ppszDisplay);

    if (!ppszDisplay)
        return E_POINTER;
    *ppszDisplay = NULL;

    hr = PSGetPropertySystem(&IID_IPropertySystem, (void **)&system);
    if (FAILED(hr))
        return hr;

    hr = IPropertySystem_FormatForDisplayAlloc(system, key, propvar, pdff, ppszDisplay);
    IPropertySystem_Release(system);
    return hr;
}

HRESULT WINAPI PSGetPropertyValue(IPropertyStore *pps, IPropertyDescription *ppd, PROPVARIANT *ppropvar)
{
    PROPERTYKEY pkey;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", pps, ppd, ppropvar);

    if (!ppropvar)
        return E_POINTER;
    PropVariantInit(ppropvar);

    if (!pps || !ppd)
        return E_INVALIDARG;

    hr = IPropertyDescription_GetPropertyKey(ppd, &pkey);
    if (SUCCEEDED(hr))
        hr = IPropertyStore_GetValue(pps, &pkey, ppropvar);
    return hr;
}

HRESULT WINAPI PSSetPropertyValue(IPropertyStore *pps, IPropertyDescription *ppd, REFPROPVARIANT propvar)
{
    PROPERTYKEY pkey;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", pps, ppd, propvar);

    if (!pps || !ppd || !propvar)
        return E_INVALIDARG;

    hr = IPropertyDescription_GetPropertyKey(ppd, &pkey);
    if (SUCCEEDED(hr))
        hr = IPropertyStore_SetValue(pps, &pkey, propvar);
    return hr;
}

HRESULT WINAPI PSFormatPropertyValue(IPropertyStore *pps, IPropertyDescription *ppd,
                                     PROPDESC_FORMAT_FLAGS pdff, LPWSTR *ppszDisplay)
{
    PROPVARIANT pv;
    HRESULT hr;

    TRACE("(%p, %p, %#x, %p)\n", pps, ppd, pdff, ppszDisplay);

    if (!ppszDisplay)
        return E_POINTER;
    *ppszDisplay = NULL;

    if (!pps || !ppd)
        return E_INVALIDARG;

    hr = PSGetPropertyValue(pps, ppd, &pv);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyDescription_FormatForDisplay(ppd, &pv, pdff, ppszDisplay);
        PropVariantClear(&pv);
    }
    return hr;
}

HRESULT WINAPI PSCoerceToCanonicalValue(REFPROPERTYKEY key, PROPVARIANT *ppropvar)
{
    IPropertyDescription *desc = NULL;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_propkey(key), ppropvar);

    if (!key || !ppropvar)
        return E_INVALIDARG;

    hr = propsys_get_property_description_by_key(key, &desc);
    if (FAILED(hr))
        return S_FALSE;

    hr = IPropertyDescription_CoerceToCanonicalValue(desc, ppropvar);
    IPropertyDescription_Release(desc);
    return hr;
}

HRESULT WINAPI PSGetImageReferenceForValue(REFPROPERTYKEY propkey, REFPROPVARIANT propvar, PWSTR *ppszImageRes)
{
    IPropertyDescription *desc = NULL;
    IPropertyDescription2 *desc2 = NULL;
    HRESULT hr;

    TRACE("(%s, %p, %p)\n", debugstr_propkey(propkey), propvar, ppszImageRes);

    if (!ppszImageRes)
        return E_POINTER;
    *ppszImageRes = NULL;

    if (!propkey || !propvar)
        return E_INVALIDARG;

    hr = propsys_get_property_description_by_key(propkey, &desc);
    if (FAILED(hr))
        return hr;

    hr = IPropertyDescription_QueryInterface(desc, &IID_IPropertyDescription2, (void **)&desc2);
    IPropertyDescription_Release(desc);
    if (FAILED(hr))
        return hr;

    hr = IPropertyDescription2_GetImageReferenceForValue(desc2, propvar, ppszImageRes);
    IPropertyDescription2_Release(desc2);
    return hr;
}

HRESULT WINAPI PSStringFromPropertyKey(REFPROPERTYKEY pkey, LPWSTR psz, UINT cch)
{
    WCHAR pidW[PKEY_PIDSTR_MAX + 1];
    LPWSTR p = psz;
    int len;

    TRACE("(%p, %p, %u)\n", pkey, psz, cch);

    if (!psz)
        return E_POINTER;

    /* GUIDSTRING_MAX accounts for null terminator, +1 for space character. */
    if (cch <= GUIDSTRING_MAX + 1)
        return E_NOT_SUFFICIENT_BUFFER;

    if (!pkey)
    {
        psz[0] = '\0';
        return E_NOT_SUFFICIENT_BUFFER;
    }

    swprintf(psz, cch, L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", pkey->fmtid.Data1,
             pkey->fmtid.Data2, pkey->fmtid.Data3, pkey->fmtid.Data4[0], pkey->fmtid.Data4[1],
             pkey->fmtid.Data4[2], pkey->fmtid.Data4[3], pkey->fmtid.Data4[4],
             pkey->fmtid.Data4[5], pkey->fmtid.Data4[6], pkey->fmtid.Data4[7]);

    /* Overwrite the null terminator with the space character. */
    p += GUIDSTRING_MAX - 1;
    *p++ = ' ';
    cch -= GUIDSTRING_MAX - 1 + 1;

    len = swprintf(pidW, ARRAY_SIZE(pidW), L"%u", pkey->pid);

    if (cch >= len + 1)
    {
        lstrcpyW(p, pidW);
        return S_OK;
    }
    else
    {
        WCHAR *ptr = pidW + len - 1;

        psz[0] = '\0';
        *p++ = '\0';
        cch--;

        /* Replicate a quirk of the native implementation where the contents
         * of the property ID string are written backwards to the output
         * buffer, skipping the rightmost digit. */
        if (cch)
        {
            ptr--;
            while (cch--)
                *p++ = *ptr--;
        }

        return E_NOT_SUFFICIENT_BUFFER;
    }
}

static const BYTE hex2bin[] =
{
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,        /* 0x00 */
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,        /* 0x10 */
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,        /* 0x20 */
    0,1,2,3,4,5,6,7,8,9,0,0,0,0,0,0,        /* 0x30 */
    0,10,11,12,13,14,15,0,0,0,0,0,0,0,0,0,  /* 0x40 */
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,        /* 0x50 */
    0,10,11,12,13,14,15                     /* 0x60 */
};

static BOOL validate_indices(LPCWSTR s, int min, int max)
{
    int i;

    for (i = min; i <= max; i++)
    {
        if (!s[i])
            return FALSE;

        if (i == 0)
        {
            if (s[i] != '{')
                return FALSE;
        }
        else if (i == 9 || i == 14 || i == 19 || i == 24)
        {
            if (s[i] != '-')
                return FALSE;
        }
        else if (i == 37)
        {
            if (s[i] != '}')
                return FALSE;
        }
        else
        {
            if (s[i] > 'f' || (!hex2bin[s[i]] && s[i] != '0'))
                return FALSE;
        }
    }

    return TRUE;
}

static BOOL string_to_guid(LPCWSTR s, LPGUID id)
{
    if (!validate_indices(s, 0, 8)) return FALSE;
    id->Data1 = (hex2bin[s[1]] << 28 | hex2bin[s[2]] << 24 | hex2bin[s[3]] << 20 | hex2bin[s[4]] << 16 |
                 hex2bin[s[5]] << 12 | hex2bin[s[6]] << 8  | hex2bin[s[7]] << 4  | hex2bin[s[8]]);
    if (!validate_indices(s, 9, 14)) return FALSE;
    id->Data2 = hex2bin[s[10]] << 12 | hex2bin[s[11]] << 8 | hex2bin[s[12]] << 4 | hex2bin[s[13]];
    if (!validate_indices(s, 15, 19)) return FALSE;
    id->Data3 = hex2bin[s[15]] << 12 | hex2bin[s[16]] << 8 | hex2bin[s[17]] << 4 | hex2bin[s[18]];

    if (!validate_indices(s, 20, 21)) return FALSE;
    id->Data4[0] = hex2bin[s[20]] << 4 | hex2bin[s[21]];
    if (!validate_indices(s, 22, 24)) return FALSE;
    id->Data4[1] = hex2bin[s[22]] << 4 | hex2bin[s[23]];

    if (!validate_indices(s, 25, 26)) return FALSE;
    id->Data4[2] = hex2bin[s[25]] << 4 | hex2bin[s[26]];
    if (!validate_indices(s, 27, 28)) return FALSE;
    id->Data4[3] = hex2bin[s[27]] << 4 | hex2bin[s[28]];
    if (!validate_indices(s, 29, 30)) return FALSE;
    id->Data4[4] = hex2bin[s[29]] << 4 | hex2bin[s[30]];
    if (!validate_indices(s, 31, 32)) return FALSE;
    id->Data4[5] = hex2bin[s[31]] << 4 | hex2bin[s[32]];
    if (!validate_indices(s, 33, 34)) return FALSE;
    id->Data4[6] = hex2bin[s[33]] << 4 | hex2bin[s[34]];
    if (!validate_indices(s, 35, 37)) return FALSE;
    id->Data4[7] = hex2bin[s[35]] << 4 | hex2bin[s[36]];

    return TRUE;
}

HRESULT WINAPI PSPropertyKeyFromString(LPCWSTR pszString, PROPERTYKEY *pkey)
{
    BOOL has_minus = FALSE, has_comma = FALSE;

    TRACE("(%s, %p)\n", debugstr_w(pszString), pkey);

    if (!pszString || !pkey)
        return E_POINTER;

    memset(pkey, 0, sizeof(PROPERTYKEY));

    if (!string_to_guid(pszString, &pkey->fmtid))
        return E_INVALIDARG;

    pszString += GUIDSTRING_MAX - 1;

    if (!*pszString)
        return E_INVALIDARG;

    while (*pszString == ' ' || *pszString == ',')
    {
        if (*pszString == ',')
        {
            if (has_comma)
                return S_OK;
            else
                has_comma = TRUE;
        }
        pszString++;
    }

    if (!*pszString)
        return E_INVALIDARG;

    if (has_comma)
    {
        if (*pszString == '-')
        {
            has_minus = TRUE;
            pszString++;
        }
    }
    else
    {
        if (*pszString == '-')
            pszString++;

        while (*pszString == ' ')
            pszString++;

        if (*pszString == '-')
        {
            has_minus = TRUE;
            pszString++;
        }

        while (*pszString == ' ')
            pszString++;
    }

    while ('0' <= *pszString && *pszString <= '9')
    {
        pkey->pid *= 10;
        pkey->pid += (*pszString - '0');
        pszString++;
    }

    if (has_minus)
        pkey->pid = ~pkey->pid + 1;

    return S_OK;
}

HRESULT WINAPI PSCreateMemoryPropertyStore(REFIID riid, void **ppv)
{
    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);
    return PropertyStore_CreateInstance(NULL, riid, ppv);
}

/* =========================================================================
 * IPropertyDescription2 / IPropertyDescription implementation
 * ========================================================================= */

struct property_description
{
    IPropertyDescription2 IPropertyDescription2_iface;
    LONG ref;

    PROPERTYKEY key;
    VARTYPE type;
    PROPDESC_TYPE_FLAGS type_flags;
    WCHAR *canonical_name;
    WCHAR *display_name;
    BOOL is_size;
};

static inline struct property_description *
impl_from_IPropertyDescription2(IPropertyDescription2 *iface)
{
    return CONTAINING_RECORD(iface, struct property_description, IPropertyDescription2_iface);
}

static HRESULT WINAPI propdesc_QueryInterface(IPropertyDescription2 *iface, REFIID iid, void **out)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(&IID_IUnknown, iid) ||
        IsEqualGUID(&IID_IPropertyDescription, iid) ||
        IsEqualGUID(&IID_IPropertyDescription2, iid))
    {
        *out = iface;
        IPropertyDescription2_AddRef(iface);
        return S_OK;
    }

    FIXME("%s not implemented\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI propdesc_AddRef(IPropertyDescription2 *iface)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p)\n", iface);
    return InterlockedIncrement(&propdesc->ref);
}

static ULONG WINAPI propdesc_Release(IPropertyDescription2 *iface)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    ULONG ref;

    TRACE("(%p)\n", iface);
    ref = InterlockedDecrement(&propdesc->ref);
    if (!ref)
    {
        free(propdesc->canonical_name);
        free(propdesc->display_name);
        free(propdesc);
    }

    return ref;
}

static HRESULT WINAPI propdesc_GetPropertyKey(IPropertyDescription2 *iface, PROPERTYKEY *pkey)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %p)\n", iface, pkey);
    *pkey = propdesc->key;
    return S_OK;
}

static HRESULT WINAPI propdesc_GetCanonicalName(IPropertyDescription2 *iface, LPWSTR *name)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %p)\n", iface, name);
    *name = CoTaskMemAlloc((wcslen(propdesc->canonical_name) + 1) * sizeof(WCHAR));
    if (!*name)
        return E_OUTOFMEMORY;
    wcscpy(*name, propdesc->canonical_name);
    return S_OK;
}

static HRESULT WINAPI propdesc_GetPropertyType(IPropertyDescription2 *iface, VARTYPE *vt)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %p)\n", iface, vt);
    *vt = propdesc->type;
    return S_OK;
}

static HRESULT WINAPI propdesc_GetDisplayName(IPropertyDescription2 *iface, LPWSTR *name)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    const WCHAR *src = propdesc->display_name ? propdesc->display_name : propdesc->canonical_name;

    TRACE("(%p, %p)\n", iface, name);
    *name = CoTaskMemAlloc((wcslen(src) + 1) * sizeof(WCHAR));
    if (!*name)
        return E_OUTOFMEMORY;
    wcscpy(*name, src);
    return S_OK;
}

static HRESULT WINAPI propdesc_GetEditInvitation(IPropertyDescription2 *iface, LPWSTR *invite)
{
    FIXME("(%p, %p) stub!\n", iface, invite);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetTypeFlags(IPropertyDescription2 *iface, PROPDESC_TYPE_FLAGS mask,
                                            PROPDESC_TYPE_FLAGS *flags)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %#x, %p)\n", iface, mask, flags);
    *flags = mask & propdesc->type_flags;
    return S_OK;
}

static HRESULT WINAPI propdesc_GetViewFlags(IPropertyDescription2 *iface, PROPDESC_VIEW_FLAGS *flags)
{
    FIXME("(%p, %p) stub!\n", iface, flags);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetDefaultColumnWidth(IPropertyDescription2 *iface, UINT *chars)
{
    FIXME("(%p, %p) stub!\n", iface, chars);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetDisplayType(IPropertyDescription2 *iface, PROPDESC_DISPLAYTYPE *type)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    VARTYPE base = propdesc->type & VT_TYPEMASK;
    if (!type) return E_POINTER;
    switch (base)
    {
    case VT_BOOL: *type = PDDT_BOOLEAN; break;
    case VT_FILETIME: case VT_DATE: *type = PDDT_DATETIME; break;
    case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
    case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
    case VT_R4: case VT_R8: *type = PDDT_NUMBER; break;
    default: *type = PDDT_STRING; break;
    }
    return S_OK;
}

static HRESULT WINAPI propdesc_GetColumnState(IPropertyDescription2 *iface, SHCOLSTATEF *flags)
{
    FIXME("(%p, %p) stub!\n", iface, flags);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetGroupingRange(IPropertyDescription2 *iface, PROPDESC_GROUPING_RANGE *range)
{
    FIXME("(%p, %p) stub!\n", iface, range);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetRelativeDescriptionType(IPropertyDescription2 *iface,
                                                          PROPDESC_RELATIVEDESCRIPTION_TYPE *type)
{
    FIXME("(%p, %p) stub!\n", iface, type);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetRelativeDescription(IPropertyDescription2 *iface, REFPROPVARIANT propvar1,
                                                      REFPROPVARIANT propvar2, LPWSTR *desc1, LPWSTR *desc2)
{
    FIXME("(%p, %p, %p, %p, %p) stub!\n", iface, propvar1, propvar2, desc1, desc2);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetSortDescription(IPropertyDescription2 *iface, PROPDESC_SORTDESCRIPTION *psd)
{
    FIXME("(%p, %p) stub!\n", iface, psd);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetSortDescriptionLabel(IPropertyDescription2 *iface, BOOL descending, LPWSTR *desc)
{
    FIXME("(%p, %d, %p) stub!\n", iface, descending, desc);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetAggregationType(IPropertyDescription2 *iface, PROPDESC_AGGREGATION_TYPE *type)
{
    FIXME("(%p, %p) stub!\n", iface, type);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetConditionType(IPropertyDescription2 *iface, PROPDESC_CONDITION_TYPE *cond_type,
                                                CONDITION_OPERATION *op_default)
{
    FIXME("(%p, %p, %p) stub!\n", iface, cond_type, op_default);
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_GetEnumTypeList(IPropertyDescription2 *iface, REFIID riid, void **out)
{
    FIXME("(%p, %s, %p) stub!\n", iface, debugstr_guid(riid), out);
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI propdesc_CoerceToCanonicalValue(IPropertyDescription2 *iface, PROPVARIANT *propvar)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %p)\n", iface, propvar);
    return propsys_coerce_value(propdesc->type, propvar);
}

static HRESULT WINAPI propdesc_FormatForDisplay(IPropertyDescription2 *iface, REFPROPVARIANT propvar,
                                                PROPDESC_FORMAT_FLAGS flags, LPWSTR *display)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    LPWSTR val_str = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %#x, %p)\n", iface, propvar, flags, display);

    if (!display)
        return E_POINTER;
    *display = NULL;

    if (!propvar || !propvar_is_valid(propvar))
        return E_INVALIDARG;

    if (propdesc->is_size && (flags & PDFF_ALWAYSKB) && propvar->vt != VT_EMPTY && propvar->vt != VT_NULL)
    {
        ULONGLONG bytes = 0;
        if (SUCCEEDED(PropVariantToUInt64(propvar, &bytes)))
        {
            WCHAR buf[64];
            if (StrFormatKBSizeW(bytes, buf, ARRAY_SIZE(buf)))
            {
                val_str = CoTaskMemAlloc((wcslen(buf) + 1) * sizeof(WCHAR));
                if (!val_str) return E_OUTOFMEMORY;
                wcscpy(val_str, buf);
                hr = S_OK;
            }
            else
                hr = propsys_format_generic(propvar, flags, &val_str);
        }
        else
            hr = propsys_format_generic(propvar, flags, &val_str);
    }
    else
    {
        hr = propsys_format_generic(propvar, flags, &val_str);
    }

    if (FAILED(hr))
        return hr;

    if (hr == S_OK && (flags & PDFF_PREFIXNAME))
    {
        const WCHAR *name = propdesc->display_name ? propdesc->display_name : propdesc->canonical_name;
        SIZE_T total = wcslen(name) + 2 + wcslen(val_str) + 1;
        WCHAR *prefixed = CoTaskMemAlloc(total * sizeof(WCHAR));
        if (!prefixed)
        {
            CoTaskMemFree(val_str);
            return E_OUTOFMEMORY;
        }
        swprintf(prefixed, total, L"%s: %s", name, val_str);
        CoTaskMemFree(val_str);
        *display = prefixed;
        return S_OK;
    }

    *display = val_str;
    return hr;
}

static HRESULT WINAPI propdesc_IsValueCanonical(IPropertyDescription2 *iface, REFPROPVARIANT propvar)
{
    struct property_description *propdesc = impl_from_IPropertyDescription2(iface);
    TRACE("(%p, %p)\n", iface, propvar);
    return propsys_is_value_canonical(propdesc->type, propvar);
}

static HRESULT WINAPI propdesc_GetImageReferenceForValue(IPropertyDescription2 *iface, REFPROPVARIANT propvar,
                                                         LPWSTR *ppszImageRes)
{
    TRACE("(%p, %p, %p)\n", iface, propvar, ppszImageRes);
    if (!ppszImageRes) return E_POINTER;
    *ppszImageRes = NULL;
    return E_FAIL;
}

static const IPropertyDescription2Vtbl property_description_vtbl =
{
    /* IUnknown */
    propdesc_QueryInterface,
    propdesc_AddRef,
    propdesc_Release,
    /* IPropertyDescription */
    propdesc_GetPropertyKey,
    propdesc_GetCanonicalName,
    propdesc_GetPropertyType,
    propdesc_GetDisplayName,
    propdesc_GetEditInvitation,
    propdesc_GetTypeFlags,
    propdesc_GetViewFlags,
    propdesc_GetDefaultColumnWidth,
    propdesc_GetDisplayType,
    propdesc_GetColumnState,
    propdesc_GetGroupingRange,
    propdesc_GetRelativeDescriptionType,
    propdesc_GetRelativeDescription,
    propdesc_GetSortDescription,
    propdesc_GetSortDescriptionLabel,
    propdesc_GetAggregationType,
    propdesc_GetConditionType,
    propdesc_GetEnumTypeList,
    propdesc_CoerceToCanonicalValue,
    propdesc_FormatForDisplay,
    propdesc_IsValueCanonical,
    /* IPropertyDescription2 */
    propdesc_GetImageReferenceForValue
};

struct system_property_description
{
    const WCHAR *canonical_name;
    const WCHAR *display_name;
    const PROPERTYKEY *key;
    VARTYPE type;
    BOOL is_size;
};

static const struct system_property_description system_properties[] =
{
    {L"System.Devices.ContainerId", NULL, &PKEY_Devices_ContainerId, VT_CLSID},
    {L"System.Devices.InterfaceClassGuid", NULL, &PKEY_Devices_InterfaceClassGuid, VT_CLSID},
    {L"System.Devices.DeviceInstanceId", NULL, &PKEY_Devices_DeviceInstanceId, VT_LPWSTR},
    {L"System.Devices.InterfaceEnabled", NULL, &PKEY_Devices_InterfaceEnabled, VT_BOOL},
    {L"System.Devices.ClassGuid", NULL, &PKEY_Devices_ClassGuid, VT_CLSID},
    {L"System.Devices.CompatibleIds", NULL, &PKEY_Devices_CompatibleIds, VT_VECTOR | VT_LPWSTR},
    {L"System.Devices.DeviceCapabilities", NULL, &PKEY_Devices_DeviceCapabilities, VT_UI2},
    {L"System.Devices.DeviceHasProblem", NULL, &PKEY_Devices_DeviceHasProblem, VT_BOOL},
    {L"System.Devices.DeviceManufacturer", NULL, &PKEY_Devices_DeviceManufacturer, VT_LPWSTR},
    {L"System.Devices.HardwareIds", NULL, &PKEY_Devices_HardwareIds, VT_VECTOR | VT_LPWSTR},
    {L"System.Devices.Parent", NULL, &PKEY_Devices_Parent, VT_LPWSTR},
    {L"System.ItemNameDisplay", L"Name", &PKEY_ItemNameDisplay, VT_LPWSTR},
    {L"System.Devices.Category", NULL, &PKEY_Devices_Category, VT_VECTOR | VT_LPWSTR},
    {L"System.Devices.CategoryIds", NULL, &PKEY_Devices_CategoryIds, VT_VECTOR | VT_LPWSTR},
    {L"System.Devices.CategoryPlural", NULL, &PKEY_Devices_CategoryPlural, VT_VECTOR | VT_LPWSTR},
    {L"System.Devices.Connected", NULL, &PKEY_Devices_Connected, VT_BOOL},
    {L"System.Devices.GlyphIcon", NULL, &PKEY_Devices_GlyphIcon, VT_LPWSTR},
    {L"System.Devices.DevObjectType", NULL, &PKEY_Devices_DevObjectType, VT_UI4},
    {L"System.DeviceInterface.Bluetooth.DeviceAddress", NULL, &PKEY_DeviceInterface_Bluetooth_DeviceAddress, VT_LPWSTR},
    {L"System.Devices.Aep.AepId", NULL, &PKEY_Devices_Aep_AepId, VT_LPWSTR},
    {L"System.Devices.Aep.ProtocolId", NULL, &PKEY_Devices_Aep_ProtocolId, VT_CLSID},
    {L"System.Devices.Aep.IsPaired", NULL, &PKEY_Devices_Aep_IsPaired, VT_BOOL},
    {L"System.Devices.Aep.IsConnected", NULL, &PKEY_Devices_Aep_IsConnected, VT_BOOL},
    {L"System.Devices.Aep.Bluetooth.Le.AddressType", NULL, &PKEY_Devices_Aep_Bluetooth_Le_AddressType, VT_UI1},
    {L"System.Devices.Aep.DeviceAddress", NULL, &PKEY_Devices_Aep_DeviceAddress, VT_LPWSTR},
    {L"System.Devices.AepContainer.IsPaired", NULL, &PKEY_Devices_AepContainer_IsPaired, VT_BOOL},
    {L"System.Devices.AepService.ProtocolId", NULL, &PKEY_Devices_AepService_ProtocolId, VT_CLSID},
    {L"System.Devices.ModelName", NULL, &PKEY_Devices_ModelName, VT_LPWSTR},
    {L"System.Devices.Manufacturer", NULL, &PKEY_Devices_Manufacturer, VT_LPWSTR},
    {L"System.Title", L"Title", &PKEY_Title, VT_LPWSTR},
    {L"System.Subject", L"Subject", &PKEY_Subject, VT_LPWSTR},
    {L"System.Author", L"Authors", &PKEY_Author, VT_VECTOR | VT_LPWSTR},
    {L"System.Comment", L"Comments", &PKEY_Comment, VT_LPWSTR},
    {L"System.Keywords", L"Tags", &PKEY_Keywords, VT_VECTOR | VT_LPWSTR},
    {L"System.Size", L"Size", &PKEY_Size, VT_UI8, TRUE},
    {L"System.DateModified", L"Date modified", &PKEY_DateModified, VT_FILETIME},
    {L"System.DateCreated", L"Date created", &PKEY_DateCreated, VT_FILETIME},
    {L"System.FileName", L"Filename", &PKEY_FileName, VT_LPWSTR},
    {L"System.ItemName", L"Name", &PKEY_ItemName, VT_LPWSTR},
    {L"System.ItemType", L"Item type", &PKEY_ItemType, VT_LPWSTR},
    {L"System.ItemTypeText", L"Type", &PKEY_ItemTypeText, VT_LPWSTR},
    {L"System.AppUserModel.ID", L"AppUserModelID", &PKEY_AppUserModel_ID, VT_LPWSTR},
    {L"System.AppUserModel.PreventPinning", L"PreventPinning", &PKEY_AppUserModel_PreventPinning, VT_BOOL},
    {L"System.AppUserModel.RelaunchCommand", L"RelaunchCommand", &PKEY_AppUserModel_RelaunchCommand, VT_LPWSTR},
    {L"System.AppUserModel.RelaunchDisplayNameResource", L"RelaunchDisplayNameResource", &PKEY_AppUserModel_RelaunchDisplayNameResource, VT_LPWSTR},
    {L"System.AppUserModel.RelaunchIconResource", L"RelaunchIconResource", &PKEY_AppUserModel_RelaunchIconResource, VT_LPWSTR},
};

static HRESULT propdesc_from_system_property(const struct system_property_description *desc, IPropertyDescription **out)
{
    struct property_description *propdesc;

    propdesc = calloc(1, sizeof(*propdesc));
    if (!propdesc)
        return E_OUTOFMEMORY;

    propdesc->IPropertyDescription2_iface.lpVtbl = &property_description_vtbl;
    if (!(propdesc->canonical_name = wcsdup(desc->canonical_name)))
    {
        free(propdesc);
        return E_OUTOFMEMORY;
    }
    if (desc->display_name && !(propdesc->display_name = wcsdup(desc->display_name)))
    {
        free(propdesc->canonical_name);
        free(propdesc);
        return E_OUTOFMEMORY;
    }
    propdesc->key = *desc->key;
    propdesc->type = desc->type;
    propdesc->is_size = desc->is_size;
    propdesc->type_flags = PDTF_ISINNATE | PDTF_ISSYSTEMPROPERTY;
    if (propdesc->type & VT_VECTOR)
        propdesc->type_flags |= PDTF_MULTIPLEVALUES;
    propdesc->ref = 1;

    *out = (IPropertyDescription *)&propdesc->IPropertyDescription2_iface;
    return S_OK;
}

#define SYSPROP_HT_SIZE 128

static INIT_ONCE sysprop_ht_once = INIT_ONCE_STATIC_INIT;
static unsigned short sysprop_name_ht[SYSPROP_HT_SIZE];
static unsigned short sysprop_key_ht[SYSPROP_HT_SIZE];

static DWORD sysprop_hash_name_ci(const WCHAR *name)
{
    DWORD hash = 2166136261u;
    while (*name)
    {
        WCHAR ch = *name++;
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        hash ^= (DWORD)ch;
        hash *= 16777619u;
    }
    return hash;
}

static DWORD sysprop_hash_key(const PROPERTYKEY *key)
{
    DWORD parts[4];
    DWORD h;
    memcpy(parts, &key->fmtid, sizeof(parts));
    h = parts[0] ^ (parts[1] * 0x9e3779b1u) ^ (parts[2] * 0x85ebca77u) ^ (parts[3] * 0xc2b2ae3du) ^ (key->pid * 0x27d4eb2du);
    h ^= h >> 16;
    h *= 0x45d9f3bu;
    h ^= h >> 16;
    return h;
}

static BOOL CALLBACK init_sysprop_hts(INIT_ONCE *once, void *param, void **ctx)
{
    SIZE_T i;

    for (i = 0; i < ARRAY_SIZE(system_properties); i++)
    {
        DWORD slot = sysprop_hash_name_ci(system_properties[i].canonical_name) & (SYSPROP_HT_SIZE - 1);
        while (sysprop_name_ht[slot]) slot = (slot + 1) & (SYSPROP_HT_SIZE - 1);
        sysprop_name_ht[slot] = (unsigned short)(i + 1);

        slot = sysprop_hash_key(system_properties[i].key) & (SYSPROP_HT_SIZE - 1);
        while (sysprop_key_ht[slot]) slot = (slot + 1) & (SYSPROP_HT_SIZE - 1);
        sysprop_key_ht[slot] = (unsigned short)(i + 1);
    }
    return TRUE;
}

static HRESULT propdesc_get_by_name(const WCHAR *name, IPropertyDescription **desc)
{
    DWORD slot;

    InitOnceExecuteOnce(&sysprop_ht_once, init_sysprop_hts, NULL, NULL);
    slot = sysprop_hash_name_ci(name) & (SYSPROP_HT_SIZE - 1);
    while (sysprop_name_ht[slot])
    {
        SIZE_T idx = sysprop_name_ht[slot] - 1;
        if (!wcsicmp(name, system_properties[idx].canonical_name))
            return propdesc_from_system_property(&system_properties[idx], desc);
        slot = (slot + 1) & (SYSPROP_HT_SIZE - 1);
    }

    return TYPE_E_ELEMENTNOTFOUND;
}

HRESULT propsys_get_property_description_by_key(const PROPERTYKEY *key, IPropertyDescription **desc)
{
    DWORD slot;

    InitOnceExecuteOnce(&sysprop_ht_once, init_sysprop_hts, NULL, NULL);
    slot = sysprop_hash_key(key) & (SYSPROP_HT_SIZE - 1);
    while (sysprop_key_ht[slot])
    {
        SIZE_T idx = sysprop_key_ht[slot] - 1;
        if (!memcmp(key, system_properties[idx].key, sizeof(*key)))
            return propdesc_from_system_property(&system_properties[idx], desc);
        slot = (slot + 1) & (SYSPROP_HT_SIZE - 1);
    }

    return TYPE_E_ELEMENTNOTFOUND;
}

HRESULT CALLBACK IPropertyDescription_CoerceToCanonicalValue_Proxy(IPropertyDescription *This, PROPVARIANT *propvar)
{
    PROPVARIANT out;
    HRESULT hr;

    PropVariantInit(&out);
    hr = IPropertyDescription_RemoteCoerceToCanonicalValue_Proxy(This, propvar, &out);
    if (SUCCEEDED(hr))
    {
        PropVariantClear(propvar);
        *propvar = out;
    }
    return hr;
}

HRESULT __RPC_STUB IPropertyDescription_CoerceToCanonicalValue_Stub(IPropertyDescription *This,
                REFPROPVARIANT propvar, PROPVARIANT *ppropvar)
{
    HRESULT hr;

    hr = PropVariantCopy(ppropvar, propvar);
    if (SUCCEEDED(hr))
        hr = IPropertyDescription_CoerceToCanonicalValue(This, ppropvar);
    return hr;
}

/* Simple IPropertyChange implementation */
typedef struct
{
    IPropertyChange IPropertyChange_iface;
    LONG ref;
    PKA_FLAGS flags;
    PROPERTYKEY key;
    PROPVARIANT value;
} simple_propchange;

static inline simple_propchange *impl_from_IPropertyChange(IPropertyChange *iface)
{
    return CONTAINING_RECORD(iface, simple_propchange, IPropertyChange_iface);
}

static HRESULT WINAPI propchange_QueryInterface(IPropertyChange *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IObjectWithPropertyKey) ||
        IsEqualIID(riid, &IID_IPropertyChange))
    {
        *ppv = iface;
        IPropertyChange_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI propchange_AddRef(IPropertyChange *iface)
{
    simple_propchange *This = impl_from_IPropertyChange(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI propchange_Release(IPropertyChange *iface)
{
    simple_propchange *This = impl_from_IPropertyChange(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        PropVariantClear(&This->value);
        HeapFree(GetProcessHeap(), 0, This);
    }
    return ref;
}

static HRESULT WINAPI propchange_SetPropertyKey(IPropertyChange *iface, REFPROPERTYKEY key)
{
    simple_propchange *This = impl_from_IPropertyChange(iface);
    if (!key) return E_INVALIDARG;
    This->key = *key;
    return S_OK;
}

static HRESULT WINAPI propchange_GetPropertyKey(IPropertyChange *iface, PROPERTYKEY *key)
{
    simple_propchange *This = impl_from_IPropertyChange(iface);
    if (!key) return E_POINTER;
    *key = This->key;
    return S_OK;
}

static HRESULT WINAPI propchange_ApplyToPropVariant(IPropertyChange *iface, REFPROPVARIANT in, PROPVARIANT *out)
{
    simple_propchange *This = impl_from_IPropertyChange(iface);
    if (!out) return E_POINTER;
    PropVariantInit(out);
    switch (This->flags)
    {
    case PKA_SET:
        return PropVariantCopy(out, &This->value);
    case PKA_APPEND:
    case PKA_DELETE:
    default:
        return in ? PropVariantCopy(out, in) : S_OK;
    }
}

static const IPropertyChangeVtbl propchange_vtbl =
{
    propchange_QueryInterface,
    propchange_AddRef,
    propchange_Release,
    propchange_SetPropertyKey,
    propchange_GetPropertyKey,
    propchange_ApplyToPropVariant
};

HRESULT WINAPI PSCreateSimplePropertyChange(PKA_FLAGS flags, REFPROPERTYKEY key, REFPROPVARIANT propvar,
                                            REFIID riid, void **ppv)
{
    simple_propchange *obj;
    HRESULT hr;

    TRACE("(%d, %p, %p, %s, %p)\n", flags, key, propvar, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!key || !propvar) return E_INVALIDARG;

    obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj) return E_OUTOFMEMORY;

    obj->IPropertyChange_iface.lpVtbl = &propchange_vtbl;
    obj->ref = 1;
    obj->flags = flags;
    obj->key = *key;
    PropVariantInit(&obj->value);
    hr = PropVariantCopy(&obj->value, propvar);
    if (SUCCEEDED(hr))
        hr = IPropertyChange_QueryInterface(&obj->IPropertyChange_iface, riid, ppv);
    IPropertyChange_Release(&obj->IPropertyChange_iface);
    return hr;
}

/* IPropertyChangeArray implementation */
typedef struct
{
    IPropertyChangeArray IPropertyChangeArray_iface;
    LONG ref;
    IPropertyChange **items;
    UINT count;
    UINT capacity;
} propchange_array;

static inline propchange_array *impl_from_IPropertyChangeArray(IPropertyChangeArray *iface)
{
    return CONTAINING_RECORD(iface, propchange_array, IPropertyChangeArray_iface);
}

static HRESULT WINAPI propchangearray_QueryInterface(IPropertyChangeArray *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPropertyChangeArray))
    {
        *ppv = iface;
        IPropertyChangeArray_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI propchangearray_AddRef(IPropertyChangeArray *iface)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI propchangearray_Release(IPropertyChangeArray *iface)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        UINT i;
        for (i = 0; i < This->count; i++)
            IPropertyChange_Release(This->items[i]);
        HeapFree(GetProcessHeap(), 0, This->items);
        HeapFree(GetProcessHeap(), 0, This);
    }
    return ref;
}

static HRESULT WINAPI propchangearray_GetCount(IPropertyChangeArray *iface, UINT *count)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    if (!count) return E_POINTER;
    *count = This->count;
    return S_OK;
}

static HRESULT WINAPI propchangearray_GetAt(IPropertyChangeArray *iface, UINT idx, REFIID riid, void **ppv)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (idx >= This->count) return E_INVALIDARG;
    return IPropertyChange_QueryInterface(This->items[idx], riid, ppv);
}

static HRESULT WINAPI propchangearray_InsertAt(IPropertyChangeArray *iface, UINT idx, IPropertyChange *change)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    if (!change || idx > This->count) return E_INVALIDARG;
    if (This->count == This->capacity)
    {
        UINT new_cap = This->capacity ? This->capacity * 2 : 8;
        IPropertyChange **new_items = This->items
            ? HeapReAlloc(GetProcessHeap(), 0, This->items, new_cap * sizeof(*new_items))
            : HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(*new_items));
        if (!new_items) return E_OUTOFMEMORY;
        This->items = new_items;
        This->capacity = new_cap;
    }
    if (idx < This->count)
        memmove(&This->items[idx + 1], &This->items[idx], (This->count - idx) * sizeof(*This->items));
    This->items[idx] = change;
    IPropertyChange_AddRef(change);
    This->count++;
    return S_OK;
}

static HRESULT WINAPI propchangearray_Append(IPropertyChangeArray *iface, IPropertyChange *change)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    return propchangearray_InsertAt(iface, This->count, change);
}

static HRESULT WINAPI propchangearray_AppendOrReplace(IPropertyChangeArray *iface, IPropertyChange *change)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    PROPERTYKEY key, cur;
    UINT i;

    if (!change) return E_INVALIDARG;
    if (SUCCEEDED(IPropertyChange_GetPropertyKey(change, &key)))
    {
        for (i = 0; i < This->count; i++)
        {
            if (SUCCEEDED(IPropertyChange_GetPropertyKey(This->items[i], &cur)) && IsEqualPropertyKey(cur, key))
            {
                IPropertyChange_AddRef(change);
                IPropertyChange_Release(This->items[i]);
                This->items[i] = change;
                return S_OK;
            }
        }
    }
    return propchangearray_Append(iface, change);
}

static HRESULT WINAPI propchangearray_RemoveAt(IPropertyChangeArray *iface, UINT idx)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    if (idx >= This->count) return E_INVALIDARG;
    IPropertyChange_Release(This->items[idx]);
    if (idx + 1 < This->count)
        memmove(&This->items[idx], &This->items[idx + 1], (This->count - idx - 1) * sizeof(*This->items));
    This->count--;
    return S_OK;
}

static HRESULT WINAPI propchangearray_IsKeyInArray(IPropertyChangeArray *iface, REFPROPERTYKEY key)
{
    propchange_array *This = impl_from_IPropertyChangeArray(iface);
    PROPERTYKEY cur;
    UINT i;

    if (!key) return E_INVALIDARG;
    for (i = 0; i < This->count; i++)
    {
        if (SUCCEEDED(IPropertyChange_GetPropertyKey(This->items[i], &cur)) && IsEqualPropertyKey(cur, *key))
            return S_OK;
    }
    return S_FALSE;
}

static const IPropertyChangeArrayVtbl propchangearray_vtbl =
{
    propchangearray_QueryInterface,
    propchangearray_AddRef,
    propchangearray_Release,
    propchangearray_GetCount,
    propchangearray_GetAt,
    propchangearray_InsertAt,
    propchangearray_Append,
    propchangearray_AppendOrReplace,
    propchangearray_RemoveAt,
    propchangearray_IsKeyInArray
};

HRESULT WINAPI PSCreatePropertyChangeArray(const PROPERTYKEY *keys, const PKA_FLAGS *flags,
                                           const PROPVARIANT *vars, UINT count, REFIID riid, void **ppv)
{
    propchange_array *arr;
    HRESULT hr = S_OK;
    UINT i;

    TRACE("(%p, %p, %p, %u, %s, %p)\n", keys, flags, vars, count, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (count && (!keys || !flags || !vars)) return E_INVALIDARG;

    arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*arr));
    if (!arr) return E_OUTOFMEMORY;

    arr->IPropertyChangeArray_iface.lpVtbl = &propchangearray_vtbl;
    arr->ref = 1;

    for (i = 0; i < count; i++)
    {
        IPropertyChange *change = NULL;
        hr = PSCreateSimplePropertyChange(flags[i], &keys[i], &vars[i], &IID_IPropertyChange, (void **)&change);
        if (FAILED(hr)) break;
        hr = propchangearray_Append(&arr->IPropertyChangeArray_iface, change);
        IPropertyChange_Release(change);
        if (FAILED(hr)) break;
    }

    if (SUCCEEDED(hr))
        hr = IPropertyChangeArray_QueryInterface(&arr->IPropertyChangeArray_iface, riid, ppv);
    IPropertyChangeArray_Release(&arr->IPropertyChangeArray_iface);
    return hr;
}

/* Multiplex IPropertyStore */
typedef struct
{
    IPropertyStore IPropertyStore_iface;
    LONG ref;
    IPropertyStore **stores;
    DWORD count;
} multiplex_propstore;

static inline multiplex_propstore *impl_from_multiplex_IPropertyStore(IPropertyStore *iface)
{
    return CONTAINING_RECORD(iface, multiplex_propstore, IPropertyStore_iface);
}

static HRESULT WINAPI multiplex_QueryInterface(IPropertyStore *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPropertyStore))
    {
        *ppv = iface;
        IPropertyStore_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI multiplex_AddRef(IPropertyStore *iface)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI multiplex_Release(IPropertyStore *iface)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        DWORD i;
        for (i = 0; i < This->count; i++)
            IPropertyStore_Release(This->stores[i]);
        HeapFree(GetProcessHeap(), 0, This->stores);
        HeapFree(GetProcessHeap(), 0, This);
    }
    return ref;
}

static HRESULT WINAPI multiplex_GetCount(IPropertyStore *iface, DWORD *cProps)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    DWORD total = 0, i;

    if (!cProps) return E_POINTER;
    for (i = 0; i < This->count; i++)
    {
        DWORD cnt = 0;
        if (SUCCEEDED(IPropertyStore_GetCount(This->stores[i], &cnt)))
            total += cnt;
    }
    *cProps = total;
    return S_OK;
}

static HRESULT WINAPI multiplex_GetAt(IPropertyStore *iface, DWORD idx, PROPERTYKEY *pkey)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    DWORD i;

    if (!pkey) return E_POINTER;
    for (i = 0; i < This->count; i++)
    {
        DWORD cnt = 0;
        if (SUCCEEDED(IPropertyStore_GetCount(This->stores[i], &cnt)))
        {
            if (idx < cnt)
                return IPropertyStore_GetAt(This->stores[i], idx, pkey);
            idx -= cnt;
        }
    }
    return E_INVALIDARG;
}

static HRESULT WINAPI multiplex_GetValue(IPropertyStore *iface, REFPROPERTYKEY key, PROPVARIANT *pv)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    DWORD i;

    if (!key || !pv) return E_POINTER;
    PropVariantInit(pv);
    for (i = 0; i < This->count; i++)
    {
        HRESULT hr = IPropertyStore_GetValue(This->stores[i], key, pv);
        if (SUCCEEDED(hr) && pv->vt != VT_EMPTY)
            return hr;
    }
    return S_OK;
}

static HRESULT WINAPI multiplex_SetValue(IPropertyStore *iface, REFPROPERTYKEY key, REFPROPVARIANT pv)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    if (!This->count) return STG_E_ACCESSDENIED;
    return IPropertyStore_SetValue(This->stores[0], key, pv);
}

static HRESULT WINAPI multiplex_Commit(IPropertyStore *iface)
{
    multiplex_propstore *This = impl_from_multiplex_IPropertyStore(iface);
    HRESULT hr = S_OK;
    DWORD i;
    for (i = 0; i < This->count; i++)
    {
        HRESULT r = IPropertyStore_Commit(This->stores[i]);
        if (FAILED(r) && SUCCEEDED(hr))
            hr = r;
    }
    return hr;
}

static const IPropertyStoreVtbl multiplex_vtbl =
{
    multiplex_QueryInterface,
    multiplex_AddRef,
    multiplex_Release,
    multiplex_GetCount,
    multiplex_GetAt,
    multiplex_GetValue,
    multiplex_SetValue,
    multiplex_Commit
};

HRESULT WINAPI PSCreateMultiplexPropertyStore(IUnknown **stores, DWORD count, REFIID riid, void **ppv)
{
    multiplex_propstore *obj;
    HRESULT hr;
    DWORD i;

    TRACE("(%p, %lu, %s, %p)\n", stores, count, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (count && !stores) return E_INVALIDARG;

    obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj) return E_OUTOFMEMORY;

    obj->IPropertyStore_iface.lpVtbl = &multiplex_vtbl;
    obj->ref = 1;
    if (count)
    {
        obj->stores = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*obj->stores));
        if (!obj->stores)
        {
            HeapFree(GetProcessHeap(), 0, obj);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            if (stores[i] && SUCCEEDED(IUnknown_QueryInterface(stores[i], &IID_IPropertyStore, (void **)&obj->stores[obj->count])))
                obj->count++;
        }
    }

    hr = IPropertyStore_QueryInterface(&obj->IPropertyStore_iface, riid, ppv);
    IPropertyStore_Release(&obj->IPropertyStore_iface);
    return hr;
}

HRESULT WINAPI PSCreateDelayedMultiplexPropertyStore(GETPROPERTYSTOREFLAGS flags,
                                                     IDelayedPropertyStoreFactory *factory,
                                                     const DWORD *store_ids, DWORD count,
                                                     REFIID riid, void **ppv)
{
    IUnknown **stores = NULL;
    DWORD i, valid = 0;
    HRESULT hr;

    TRACE("(%#x, %p, %p, %lu, %s, %p)\n", flags, factory, store_ids, count, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!factory || (count && !store_ids)) return E_INVALIDARG;

    if (count)
    {
        stores = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*stores));
        if (!stores) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            IPropertyStore *ps = NULL;
            if (SUCCEEDED(IDelayedPropertyStoreFactory_GetDelayedPropertyStore(factory, flags, store_ids[i], &IID_IPropertyStore, (void **)&ps)))
                stores[valid++] = (IUnknown *)ps;
        }
    }

    hr = PSCreateMultiplexPropertyStore(stores, valid, riid, ppv);
    for (i = 0; i < valid; i++)
        IUnknown_Release(stores[i]);
    HeapFree(GetProcessHeap(), 0, stores);
    return hr;
}

HRESULT WINAPI PSCreateAdapterFromPropertyStore(IPropertyStore *pps, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", pps, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!pps) return E_INVALIDARG;
    return IPropertyStore_QueryInterface(pps, riid, ppv);
}

HRESULT WINAPI PSLookupPropertyHandlerCLSID(PCWSTR file_path, CLSID *clsid)
{
    WCHAR key_path[MAX_PATH], clsid_str[64];
    const WCHAR *ext;
    DWORD size = sizeof(clsid_str);

    TRACE("(%s, %p)\n", debugstr_w(file_path), clsid);

    if (!file_path || !clsid)
        return E_INVALIDARG;

    *clsid = CLSID_NULL;
    ext = PathFindExtensionW(file_path);
    if (!ext || !*ext)
        return REGDB_E_CLASSNOTREG;

    swprintf(key_path, ARRAY_SIZE(key_path),
             L"Software\\Microsoft\\Windows\\CurrentVersion\\PropertySystem\\PropertyHandlers\\%s", ext);
    if (SHGetValueW(HKEY_LOCAL_MACHINE, key_path, NULL, NULL, clsid_str, &size) != ERROR_SUCCESS)
        return REGDB_E_CLASSNOTREG;

    return CLSIDFromString(clsid_str, clsid);
}

HRESULT WINAPI PSGetItemPropertyHandler(IUnknown *item, BOOL read_write, REFIID riid, void **ppv)
{
    TRACE("(%p, %d, %s, %p)\n", item, read_write, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!item) return E_INVALIDARG;
    return PSCreateMemoryPropertyStore(riid, ppv);
}

HRESULT WINAPI PSGetItemPropertyHandlerWithCreateObject(IUnknown *item, BOOL read_write,
                                                        IUnknown *create_object, REFIID riid, void **ppv)
{
    TRACE("(%p, %d, %p, %s, %p)\n", item, read_write, create_object, debugstr_guid(riid), ppv);
    return PSGetItemPropertyHandler(item, read_write, riid, ppv);
}

/* Empty IPropertyDescriptionList for PSEnumeratePropertyDescriptions */
typedef struct
{
    IPropertyDescriptionList IPropertyDescriptionList_iface;
    LONG ref;
} empty_propdesc_list;

static inline empty_propdesc_list *impl_from_IPropertyDescriptionList(IPropertyDescriptionList *iface)
{
    return CONTAINING_RECORD(iface, empty_propdesc_list, IPropertyDescriptionList_iface);
}

static HRESULT WINAPI propdesclist_QueryInterface(IPropertyDescriptionList *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IPropertyDescriptionList))
    {
        *ppv = iface;
        IPropertyDescriptionList_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI propdesclist_AddRef(IPropertyDescriptionList *iface)
{
    empty_propdesc_list *This = impl_from_IPropertyDescriptionList(iface);
    return InterlockedIncrement(&This->ref);
}

static ULONG WINAPI propdesclist_Release(IPropertyDescriptionList *iface)
{
    empty_propdesc_list *This = impl_from_IPropertyDescriptionList(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref) HeapFree(GetProcessHeap(), 0, This);
    return ref;
}

static HRESULT WINAPI propdesclist_GetCount(IPropertyDescriptionList *iface, UINT *count)
{
    if (!count) return E_POINTER;
    *count = 0;
    return S_OK;
}

static HRESULT WINAPI propdesclist_GetAt(IPropertyDescriptionList *iface, UINT idx, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return E_INVALIDARG;
}

static const IPropertyDescriptionListVtbl propdesclist_vtbl =
{
    propdesclist_QueryInterface,
    propdesclist_AddRef,
    propdesclist_Release,
    propdesclist_GetCount,
    propdesclist_GetAt
};

HRESULT WINAPI PSEnumeratePropertyDescriptions(PROPDESC_ENUMFILTER filter, REFIID riid, void **ppv)
{
    empty_propdesc_list *list;
    HRESULT hr;

    TRACE("(%d, %s, %p)\n", filter, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;

    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    if (!list) return E_OUTOFMEMORY;

    list->IPropertyDescriptionList_iface.lpVtbl = &propdesclist_vtbl;
    list->ref = 1;

    hr = IPropertyDescriptionList_QueryInterface(&list->IPropertyDescriptionList_iface, riid, ppv);
    IPropertyDescriptionList_Release(&list->IPropertyDescriptionList_iface);
    return hr;
}

HRESULT WINAPI PropVariantToWinRTPropertyValue(REFPROPVARIANT propvar, REFIID riid, void **ppv)
{
    FIXME("(%p, %s, %p) stub\n", propvar, debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!propvar) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WinRTPropertyValueToPropVariant(IUnknown *punk, PROPVARIANT *propvar)
{
    FIXME("(%p, %p) stub\n", punk, propvar);
    if (!propvar) return E_POINTER;
    PropVariantInit(propvar);
    if (!punk) return S_OK;
    return E_NOTIMPL;
}
