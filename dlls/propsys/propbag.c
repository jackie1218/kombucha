/*
 * PSPropertyBag_* helper functions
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
#include "objbase.h"
#include "oleauto.h"
#include "shlwapi.h"
#include "strsafe.h"
#include "propsys.h"
#include "propkey.h"
#include "propvarutil.h"
#include "wine/debug.h"

#include "propsys_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(propsys);

HRESULT WINAPI PSPropertyBag_ReadType(IPropertyBag *propBag, LPCWSTR propName, VARIANT *var, VARTYPE type)
{
    HRESULT hr;

    TRACE("(%p, %s, %p, %#x)\n", propBag, debugstr_w(propName), var, type);

    if (!propBag || !propName || !var)
        return E_INVALIDARG;

    VariantInit(var);
    V_VT(var) = type;

    hr = IPropertyBag_Read(propBag, propName, var, NULL);
    if (FAILED(hr))
    {
        VariantInit(var);
        return hr;
    }

    if (type == VT_EMPTY || V_VT(var) == type)
        return S_OK;

    {
        VARIANT tmp = *var;

        if (V_VT(&tmp) == VT_BSTR && V_BSTR(&tmp))
        {
            BOOL is_signed = (type == VT_I1 || type == VT_I2 || type == VT_I4 || type == VT_INT);
            BOOL is_unsigned = (type == VT_UI1 || type == VT_UI2 || type == VT_UI4 || type == VT_UINT);

            if (is_signed || is_unsigned)
            {
                int ival = 0;
                if (StrToIntExW(V_BSTR(&tmp), STIF_SUPPORT_HEX, &ival))
                {
                    VariantClear(&tmp);
                    if (is_signed)
                    {
                        V_VT(&tmp) = VT_INT;
                        V_INT(&tmp) = ival;
                    }
                    else
                    {
                        V_VT(&tmp) = VT_UINT;
                        V_UINT(&tmp) = (UINT)ival;
                    }
                }
            }
        }

        VariantInit(var);
        hr = VariantChangeType(var, &tmp, 0, type);
        VariantClear(&tmp);
    }

    return hr;
}

HRESULT WINAPI PSPropertyBag_Delete(IPropertyBag *propBag, LPCWSTR propName)
{
    VARIANT var;

    TRACE("(%p, %s)\n", propBag, debugstr_w(propName));

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadBOOL(IPropertyBag *propBag, LPCWSTR propName, BOOL *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_BOOL);
    if (SUCCEEDED(hr))
        *value = (V_BOOL(&var) != VARIANT_FALSE);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteBOOL(IPropertyBag *propBag, LPCWSTR propName, BOOL value)
{
    VARIANT var;

    TRACE("(%p, %s, %d)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_BOOL;
    V_BOOL(&var) = value ? VARIANT_TRUE : VARIANT_FALSE;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadSHORT(IPropertyBag *propBag, LPCWSTR propName, SHORT *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    /* Native quirk: SHORT uses VT_UI2 rather than VT_I2 */
    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_UI2);
    if (SUCCEEDED(hr))
        *value = (SHORT)V_UI2(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteSHORT(IPropertyBag *propBag, LPCWSTR propName, SHORT value)
{
    VARIANT var;

    TRACE("(%p, %s, %d)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName)
        return E_INVALIDARG;

    /* Native quirk: SHORT uses VT_UI2 rather than VT_I2 */
    VariantInit(&var);
    V_VT(&var) = VT_UI2;
    V_UI2(&var) = (USHORT)value;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadLONG(IPropertyBag *propBag, LPCWSTR propName, LONG *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_I4);
    if (SUCCEEDED(hr))
        *value = V_I4(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteLONG(IPropertyBag *propBag, LPCWSTR propName, LONG value)
{
    VARIANT var;

    TRACE("(%p, %s, %ld)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_I4;
    V_I4(&var) = value;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadInt(IPropertyBag *propBag, LPCWSTR propName, INT *value)
{
    return PSPropertyBag_ReadLONG(propBag, propName, (LONG *)value);
}

HRESULT WINAPI PSPropertyBag_WriteInt(IPropertyBag *propBag, LPCWSTR propName, INT value)
{
    return PSPropertyBag_WriteLONG(propBag, propName, (LONG)value);
}

HRESULT WINAPI PSPropertyBag_ReadDWORD(IPropertyBag *propBag, LPCWSTR propName, DWORD *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_UI4);
    if (SUCCEEDED(hr))
        *value = V_UI4(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteDWORD(IPropertyBag *propBag, LPCWSTR propName, DWORD value)
{
    VARIANT var;

    TRACE("(%p, %s, %#lx)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_UI4;
    V_UI4(&var) = value;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadULONGLONG(IPropertyBag *propBag, LPCWSTR propName, ULONGLONG *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_UI8);
    if (SUCCEEDED(hr))
        *value = V_UI8(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteULONGLONG(IPropertyBag *propBag, LPCWSTR propName, ULONGLONG value)
{
    VARIANT var;

    TRACE("(%p, %s, %s)\n", propBag, debugstr_w(propName), wine_dbgstr_longlong(value));

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_UI8;
    V_UI8(&var) = value;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadBSTR(IPropertyBag *propBag, LPCWSTR propName, BSTR *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!value)
        return E_INVALIDARG;
    *value = NULL;

    if (!propBag || !propName)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_BSTR);
    if (SUCCEEDED(hr))
        *value = V_BSTR(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteBSTR(IPropertyBag *propBag, LPCWSTR propName, BSTR value)
{
    VARIANT var;

    TRACE("(%p, %s, %s)\n", propBag, debugstr_w(propName), debugstr_w(value));

    if (!propBag || !propName)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = value;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_ReadStr(IPropertyBag *propBag, LPCWSTR propName, LPWSTR value, int characterCount)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p, %d)\n", propBag, debugstr_w(propName), value, characterCount);

    if (value && characterCount > 0)
        value[0] = 0;

    if (!propBag || !propName || !value || characterCount <= 0)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_BSTR);
    if (FAILED(hr))
        return E_FAIL;

    lstrcpynW(value, V_BSTR(&var) ? V_BSTR(&var) : L"", characterCount);
    VariantClear(&var);
    return S_OK;
}

HRESULT WINAPI PSPropertyBag_WriteStr(IPropertyBag *propBag, LPCWSTR propName, LPCWSTR value)
{
    BSTR bstr;
    HRESULT hr;

    TRACE("(%p, %s, %s)\n", propBag, debugstr_w(propName), debugstr_w(value));

    if (!value)
        return E_INVALIDARG;

    bstr = SysAllocString(value);
    if (!bstr)
        return E_OUTOFMEMORY;

    hr = PSPropertyBag_WriteBSTR(propBag, propName, bstr);
    SysFreeString(bstr);
    return hr;
}

HRESULT WINAPI PSPropertyBag_ReadStrAlloc(IPropertyBag *propBag, LPCWSTR propName, PWSTR *value)
{
    BSTR bstr = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!value)
        return E_INVALIDARG;
    *value = NULL;

    hr = PSPropertyBag_ReadBSTR(propBag, propName, &bstr);
    if (SUCCEEDED(hr))
    {
        hr = SHStrDupW(bstr ? bstr : L"", value);
        SysFreeString(bstr);
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_ReadGUID(IPropertyBag *propBag, LPCWSTR propName, GUID *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_EMPTY);
    if (FAILED(hr))
        return hr;

    if (V_VT(&var) == VT_BSTR)
    {
        hr = propvar_parse_guid_w(V_BSTR(&var), SysStringLen(V_BSTR(&var)), value);
        if (FAILED(hr))
            hr = E_FAIL;
    }
    else
    {
        hr = VariantToBuffer(&var, value, sizeof(GUID));
    }

    VariantClear(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteGUID(IPropertyBag *propBag, LPCWSTR propName, const GUID *value)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %s)\n", propBag, debugstr_w(propName), debugstr_guid(value));

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = InitVariantFromGUIDAsString(value, &var);
    if (FAILED(hr))
        return hr;

    hr = IPropertyBag_Write(propBag, propName, &var);
    VariantClear(&var);
    return hr;
}

HRESULT WINAPI PSPropertyBag_ReadUnknown(IPropertyBag *propBag, LPCWSTR propName, REFIID riid, void **ppv)
{
    VARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p)\n", propBag, debugstr_w(propName), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;

    if (!propBag || !propName)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadType(propBag, propName, &var, VT_UNKNOWN);
    if (SUCCEEDED(hr))
    {
        if (!V_UNKNOWN(&var))
            hr = E_NOINTERFACE;
        else
            hr = IUnknown_QueryInterface(V_UNKNOWN(&var), riid, ppv);
        VariantClear(&var);
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_ReadStream(IPropertyBag *propBag, LPCWSTR propName, IStream **value)
{
    return PSPropertyBag_ReadUnknown(propBag, propName, &IID_IStream, (void **)value);
}

HRESULT WINAPI PSPropertyBag_WriteUnknown(IPropertyBag *propBag, LPCWSTR propName, IUnknown *punk)
{
    VARIANT var;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), punk);

    if (!propBag || !propName || !punk)
        return E_INVALIDARG;

    VariantInit(&var);
    V_VT(&var) = VT_UNKNOWN;
    V_UNKNOWN(&var) = punk;
    return IPropertyBag_Write(propBag, propName, &var);
}

HRESULT WINAPI PSPropertyBag_WriteStream(IPropertyBag *propBag, LPCWSTR propName, IStream *value)
{
    return PSPropertyBag_WriteUnknown(propBag, propName, (IUnknown *)value);
}

HRESULT WINAPI PSPropertyBag_ReadPOINTL(IPropertyBag *propBag, LPCWSTR propName, POINTL *value)
{
    WCHAR buf[MAX_PATH];
    SIZE_T len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    len = wcslen(propName);
    if (len > MAX_PATH - 3)
        return E_FAIL;

    memcpy(buf, propName, len * sizeof(WCHAR));
    wcscpy(buf + len, L".x");
    hr = PSPropertyBag_ReadLONG(propBag, buf, &value->x);
    if (SUCCEEDED(hr))
    {
        wcscpy(buf + len, L".y");
        hr = PSPropertyBag_ReadLONG(propBag, buf, &value->y);
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_WritePOINTL(IPropertyBag *propBag, LPCWSTR propName, const POINTL *value)
{
    WCHAR buf[MAX_PATH];
    SIZE_T len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    len = wcslen(propName);
    if (len > MAX_PATH - 3)
        return E_FAIL;

    memcpy(buf, propName, len * sizeof(WCHAR));
    wcscpy(buf + len, L".x");
    hr = PSPropertyBag_WriteLONG(propBag, buf, value->x);
    if (SUCCEEDED(hr))
    {
        wcscpy(buf + len, L".y");
        hr = PSPropertyBag_WriteLONG(propBag, buf, value->y);
        if (FAILED(hr))
        {
            wcscpy(buf + len, L".x");
            hr = PSPropertyBag_Delete(propBag, buf);
        }
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_ReadPOINTS(IPropertyBag *propBag, LPCWSTR propName, POINTS *value)
{
    POINTL ptl;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = PSPropertyBag_ReadPOINTL(propBag, propName, &ptl);
    if (SUCCEEDED(hr))
    {
        value->x = (SHORT)ptl.x;
        value->y = (SHORT)ptl.y;
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_WritePOINTS(IPropertyBag *propBag, LPCWSTR propName, const POINTS *value)
{
    POINTL ptl;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    ptl.x = value->x;
    ptl.y = value->y;
    return PSPropertyBag_WritePOINTL(propBag, propName, &ptl);
}

HRESULT WINAPI PSPropertyBag_ReadRECTL(IPropertyBag *propBag, LPCWSTR propName, RECTL *value)
{
    WCHAR buf[MAX_PATH];
    SIZE_T len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    len = wcslen(propName);
    if (len > MAX_PATH - 8)
        return E_FAIL;

    memcpy(buf, propName, len * sizeof(WCHAR));
    wcscpy(buf + len, L".left");
    hr = PSPropertyBag_ReadLONG(propBag, buf, &value->left);
    if (SUCCEEDED(hr))
    {
        wcscpy(buf + len, L".top");
        hr = PSPropertyBag_ReadLONG(propBag, buf, &value->top);
    }
    if (SUCCEEDED(hr))
    {
        wcscpy(buf + len, L".right");
        hr = PSPropertyBag_ReadLONG(propBag, buf, &value->right);
    }
    if (SUCCEEDED(hr))
    {
        wcscpy(buf + len, L".bottom");
        hr = PSPropertyBag_ReadLONG(propBag, buf, &value->bottom);
    }
    return hr;
}

HRESULT WINAPI PSPropertyBag_WriteRECTL(IPropertyBag *propBag, LPCWSTR propName, const RECTL *value)
{
    WCHAR buf[MAX_PATH];
    SIZE_T len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    len = wcslen(propName);
    if (len > MAX_PATH - 8)
        return E_FAIL;

    memcpy(buf, propName, len * sizeof(WCHAR));
    wcscpy(buf + len, L".left");
    hr = PSPropertyBag_WriteLONG(propBag, buf, value->left);
    if (FAILED(hr))
        return hr;

    wcscpy(buf + len, L".top");
    hr = PSPropertyBag_WriteLONG(propBag, buf, value->top);
    if (FAILED(hr))
    {
        wcscpy(buf + len, L".left");
        PSPropertyBag_Delete(propBag, buf);
        return hr;
    }

    wcscpy(buf + len, L".right");
    hr = PSPropertyBag_WriteLONG(propBag, buf, value->right);
    if (FAILED(hr))
    {
        wcscpy(buf + len, L".top");
        PSPropertyBag_Delete(propBag, buf);
        wcscpy(buf + len, L".left");
        PSPropertyBag_Delete(propBag, buf);
        return hr;
    }

    wcscpy(buf + len, L".bottom");
    hr = PSPropertyBag_WriteLONG(propBag, buf, value->bottom);
    if (FAILED(hr))
    {
        wcscpy(buf + len, L".right");
        PSPropertyBag_Delete(propBag, buf);
        wcscpy(buf + len, L".top");
        PSPropertyBag_Delete(propBag, buf);
        wcscpy(buf + len, L".left");
        PSPropertyBag_Delete(propBag, buf);
        return hr;
    }

    return S_OK;
}

HRESULT WINAPI PSPropertyBag_ReadPropertyKey(IPropertyBag *propBag, LPCWSTR propName, PROPERTYKEY *value)
{
    WCHAR buf[MAX_PATH];
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", propBag, debugstr_w(propName), value);

    if (!value)
        return E_INVALIDARG;
    *value = PKEY_Null;

    if (!propBag || !propName)
        return E_INVALIDARG;

    hr = StringCchPrintfW(buf, ARRAY_SIZE(buf), L"%s:FMTID", propName);
    if (SUCCEEDED(hr))
        hr = PSPropertyBag_ReadGUID(propBag, buf, &value->fmtid);
    if (SUCCEEDED(hr))
        hr = StringCchPrintfW(buf, ARRAY_SIZE(buf), L"%s:PID", propName);
    if (SUCCEEDED(hr))
        hr = PSPropertyBag_ReadDWORD(propBag, buf, &value->pid);

    if (FAILED(hr))
        *value = PKEY_Null;
    return hr;
}

HRESULT WINAPI PSPropertyBag_WritePropertyKey(IPropertyBag *propBag, LPCWSTR propName, REFPROPERTYKEY value)
{
    WCHAR buf[MAX_PATH];
    HRESULT hr;

    TRACE("(%p, %s, %s)\n", propBag, debugstr_w(propName), debugstr_propkey(value));

    if (!propBag || !propName || !value)
        return E_INVALIDARG;

    hr = StringCchPrintfW(buf, ARRAY_SIZE(buf), L"%s:FMTID", propName);
    if (SUCCEEDED(hr))
        hr = PSPropertyBag_WriteGUID(propBag, buf, &value->fmtid);
    if (SUCCEEDED(hr))
        hr = StringCchPrintfW(buf, ARRAY_SIZE(buf), L"%s:PID", propName);
    if (SUCCEEDED(hr))
        hr = PSPropertyBag_WriteDWORD(propBag, buf, value->pid);

    return hr;
}
