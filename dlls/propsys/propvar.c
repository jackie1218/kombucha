/*
 * PropVariant and Variant utility implementation
 *
 * Copyright 2008 James Hawkins for CodeWeavers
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

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winuser.h"
#include "winnls.h"
#include "shlobj.h"
#include "shlwapi.h"
#include "propvarutil.h"
#include "strsafe.h"

#include "wine/debug.h"
#include "propsys_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(propsys);

#define GUID_STR_LEN 38
#define OLE_EPOCH_FT 0x01a8e79fe1d58000ULL

static BOOL is_valid_propvar_vt(VARTYPE vt)
{
    VARTYPE mod = vt & ~VT_TYPEMASK;
    VARTYPE base = vt & VT_TYPEMASK;

    if (mod & VT_RESERVED)
        return FALSE;

    if (mod != 0 && mod != VT_VECTOR && mod != VT_ARRAY && mod != VT_BYREF)
        return FALSE;

    if (mod == VT_VECTOR)
    {
        switch (base)
        {
        case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
        case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
        case VT_R4: case VT_R8: case VT_CY: case VT_DATE:
        case VT_BSTR: case VT_ERROR: case VT_BOOL: case VT_VARIANT:
        case VT_LPSTR: case VT_LPWSTR: case VT_FILETIME:
        case VT_CF: case VT_CLSID: case VT_BSTR_BLOB:
            return TRUE;
        default:
            return FALSE;
        }
    }

    if (mod == VT_ARRAY || mod == VT_BYREF)
    {
        switch (base)
        {
        case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
        case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
        case VT_R4: case VT_R8: case VT_CY: case VT_DATE:
        case VT_BSTR: case VT_DISPATCH: case VT_ERROR: case VT_BOOL:
        case VT_VARIANT: case VT_UNKNOWN: case VT_DECIMAL:
        case VT_INT: case VT_UINT:
            return TRUE;
        default:
            return FALSE;
        }
    }

    switch (base)
    {
    case VT_EMPTY: case VT_NULL:
    case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
    case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
    case VT_INT: case VT_UINT:
    case VT_R4: case VT_R8: case VT_CY: case VT_DATE:
    case VT_BSTR: case VT_DISPATCH: case VT_ERROR: case VT_BOOL:
    case VT_VARIANT: case VT_UNKNOWN: case VT_DECIMAL:
    case VT_LPSTR: case VT_LPWSTR:
    case VT_FILETIME: case VT_BLOB: case VT_STREAM: case VT_STORAGE:
    case VT_STREAMED_OBJECT: case VT_STORED_OBJECT: case VT_BLOB_OBJECT:
    case VT_CF: case VT_CLSID: case VT_VERSIONED_STREAM: case VT_BSTR_BLOB:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL propvar_is_valid(REFPROPVARIANT propvar)
{
    if (!propvar || !is_valid_propvar_vt(propvar->vt))
        return FALSE;

    if (propvar->vt & VT_VECTOR)
    {
        if (propvar->caub.cElems > 0 && !propvar->caub.pElems)
            return FALSE;
        return TRUE;
    }

    if (propvar->vt & VT_ARRAY)
    {
        if (!propvar->parray || SafeArrayGetDim(propvar->parray) != 1)
            return FALSE;
        return TRUE;
    }

    if (propvar->vt & VT_BYREF)
        return propvar->pvarVal != NULL;

    switch (propvar->vt)
    {
    case VT_CLSID:
        return propvar->puuid != NULL;
    case VT_CF:
        return propvar->pclipdata != NULL;
    case VT_BLOB:
    case VT_BLOB_OBJECT:
        return propvar->blob.cbSize == 0 || propvar->blob.pBlobData != NULL;
    default:
        return TRUE;
    }
}

static BOOL variant_is_valid(REFVARIANT var)
{
    VARTYPE mod, base;

    if (!var)
        return FALSE;

    mod = V_VT(var) & ~VT_TYPEMASK;
    base = V_VT(var) & VT_TYPEMASK;

    if (mod & (VT_VECTOR | VT_RESERVED))
        return FALSE;

    if (mod == (VT_ARRAY | VT_BYREF))
        return V_ARRAYREF(var) != NULL;

    if (mod == VT_ARRAY)
        return V_ARRAY(var) != NULL && SafeArrayGetDim(V_ARRAY(var)) == 1;

    if (mod == VT_BYREF)
        return V_BYREF(var) != NULL;

    if (base < VT_VOID && base != 15)
        return TRUE;

    return base == VT_RECORD;
}

static HRESULT safearray_get_1d_count(SAFEARRAY *psa, ULONG *count, LONG *lbound_out)
{
    LONG lb, ub;
    HRESULT hr;

    if (!psa || SafeArrayGetDim(psa) != 1)
        return E_INVALIDARG;

    hr = SafeArrayGetLBound(psa, 1, &lb);
    if (FAILED(hr)) return hr;
    hr = SafeArrayGetUBound(psa, 1, &ub);
    if (FAILED(hr)) return hr;

    if (ub < lb)
        *count = 0;
    else
        *count = (ULONG)(ub - lb + 1);

    if (lbound_out)
        *lbound_out = lb;
    return S_OK;
}

static WCHAR *cotask_strdup(const WCHAR *str)
{
    SIZE_T size = (wcslen(str) + 1) * sizeof(WCHAR);
    WCHAR *ret = CoTaskMemAlloc(size);
    if (ret) memcpy(ret, str, size);
    return ret;
}

static HRESULT ansi_to_wide_cotask(const char *str, WCHAR **out)
{
    int len;
    WCHAR *buf;

    if (!str)
    {
        *out = cotask_strdup(L"");
        return *out ? S_OK : E_OUTOFMEMORY;
    }

    len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    if (len <= 0)
        return E_FAIL;

    buf = CoTaskMemAlloc(len * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    MultiByteToWideChar(CP_ACP, 0, str, -1, buf, len);
    *out = buf;
    return S_OK;
}

static HRESULT wide_to_ansi_cotask(const WCHAR *str, char **out)
{
    int len;
    char *buf;

    if (!str) str = L"";
    len = WideCharToMultiByte(CP_ACP, 0, str, -1, NULL, 0, NULL, NULL);
    if (len <= 0)
        return E_FAIL;

    buf = CoTaskMemAlloc(len);
    if (!buf)
        return E_OUTOFMEMORY;

    WideCharToMultiByte(CP_ACP, 0, str, -1, buf, len, NULL, NULL);
    *out = buf;
    return S_OK;
}

static inline DWORD PROPVAR_HexToNum(const WCHAR *hex)
{
    DWORD ret;

    if (hex[0] >= '0' && hex[0] <= '9')
        ret = hex[0] - '0';
    else if (hex[0] >= 'a' && hex[0] <= 'f')
        ret = hex[0] - 'a' + 10;
    else if (hex[0] >= 'A' && hex[0] <= 'F')
        ret = hex[0] - 'A' + 10;
    else
        return -1;

    ret <<= 4;
    if (hex[1] >= '0' && hex[1] <= '9')
        return ret + hex[1] - '0';
    else if (hex[1] >= 'a' && hex[1] <= 'f')
        return ret + hex[1] - 'a' + 10;
    else if (hex[1] >= 'A' && hex[1] <= 'F')
        return ret + hex[1] - 'A' + 10;
    else
        return -1;
}

HRESULT propvar_parse_guid_w(const WCHAR *str, int len, GUID *guid)
{
    DWORD i, val = 0;
    const WCHAR *p;

    memset(guid, 0, sizeof(GUID));

    if (!str || len != GUID_STR_LEN || str[0] != '{' || str[9] != '-' || str[14] != '-'
            || str[19] != '-' || str[24] != '-' || str[37] != '}')
    {
        WARN("Error parsing %s\n", debugstr_w(str));
        return E_INVALIDARG;
    }

    p = str + 1;
    for (i = 0; i < 4 && val != (DWORD)-1; i++)
    {
        val = PROPVAR_HexToNum(p);
        guid->Data1 = (guid->Data1 << 8) + val;
        p += 2;
    }
    p++;
    for (i = 0; i < 2 && val != (DWORD)-1; i++)
    {
        val = PROPVAR_HexToNum(p);
        guid->Data2 = (guid->Data2 << 8) + val;
        p += 2;
    }
    p++;
    for (i = 0; i < 2 && val != (DWORD)-1; i++)
    {
        val = PROPVAR_HexToNum(p);
        guid->Data3 = (guid->Data3 << 8) + val;
        p += 2;
    }
    p++;
    for (i = 0; i < 8 && val != (DWORD)-1; i++)
    {
        if (i == 2)
            p++;
        val = guid->Data4[i] = PROPVAR_HexToNum(p);
        p += 2;
    }

    if (val == (DWORD)-1)
    {
        WARN("Error parsing %s\n", debugstr_w(str));
        memset(guid, 0, sizeof(GUID));
        return E_INVALIDARG;
    }
    return S_OK;
}

/* =========================================================================
 * Array clear helpers
 * ========================================================================= */

void WINAPI ClearPropVariantArray(PROPVARIANT *rgPropVar, UINT cVars)
{
    UINT i;

    TRACE("(%p, %u)\n", rgPropVar, cVars);

    for (i = 0; i < cVars; i++)
        PropVariantClear(&rgPropVar[i]);
}

void WINAPI ClearVariantArray(VARIANT *pvars, UINT cvars)
{
    UINT i;

    TRACE("(%p, %u)\n", pvars, cvars);

    for (i = 0; i < cvars; i++)
        VariantClear(&pvars[i]);
}

/* =========================================================================
 * FILETIME / DATE / String helpers
 * ========================================================================= */

static HRESULT filetime_to_date(const FILETIME *ft, DOUBLE *date_out, HRESULT invalid_hr)
{
    SYSTEMTIME st;
    FILETIME local_ft;
    ULARGE_INTEGER uli;

    if (ft->dwLowDateTime == 0 && ft->dwHighDateTime == 0)
    {
        *date_out = 0.0;
        return S_OK;
    }

    if (FileTimeToLocalFileTime(ft, &local_ft))
    {
        uli.LowPart = local_ft.dwLowDateTime;
        uli.HighPart = local_ft.dwHighDateTime;
        if (uli.QuadPart == OLE_EPOCH_FT)
        {
            *date_out = 0.0;
            return S_OK;
        }
    }

    if (!FileTimeToSystemTime(ft, &st))
        return invalid_hr;
    if (!SystemTimeToVariantTime(&st, date_out))
        return invalid_hr;
    return S_OK;
}

static HRESULT date_to_filetime(DOUBLE date, FILETIME *ft_out)
{
    SYSTEMTIME st;

    if (!VariantTimeToSystemTime(date, &st))
        return E_FAIL;
    if (!SystemTimeToFileTime(&st, ft_out))
        return E_FAIL;
    return S_OK;
}

static HRESULT filetime_to_wide(const FILETIME *ft, WCHAR *buf, SIZE_T cch)
{
    SYSTEMTIME st;

    if (!FileTimeToSystemTime(ft, &st))
        return E_FAIL;

    swprintf(buf, cch, L"%04u/%02u/%02u:%02u:%02u:%02u.%03u",
             st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return S_OK;
}

static BOOL parse_uint_digits(const WCHAR **pp, int ndigits, WORD *out)
{
    WORD val = 0;
    int i;
    const WCHAR *p = *pp;

    for (i = 0; i < ndigits; i++)
    {
        if (p[i] < '0' || p[i] > '9')
            return FALSE;
        val = val * 10 + (p[i] - '0');
    }
    *pp = p + ndigits;
    *out = val;
    return TRUE;
}

static HRESULT string_to_filetime(const WCHAR *str, FILETIME *ft_out)
{
    SYSTEMTIME st;
    int consumed = 0;
    SIZE_T len;

    if (!str || !*str)
        return TYPE_E_TYPEMISMATCH;

    len = wcslen(str);
    memset(&st, 0, sizeof(st));

    /* Format 1: YYYY/MM/DD:HH:MM:SS.mmm */
    if (swscanf(str, L"%hu/%hu/%hu:%hu:%hu:%hu.%hu%n",
                &st.wYear, &st.wMonth, &st.wDay,
                &st.wHour, &st.wMinute, &st.wSecond, &st.wMilliseconds, &consumed) == 7
        && (SIZE_T)consumed == len)
    {
        if (SystemTimeToFileTime(&st, ft_out))
            return S_OK;
        return TYPE_E_TYPEMISMATCH;
    }

    /* Format 2: ISO-8601 YYYY-MM-DD[THH:MM:SS[.fff][Z|+-HH:MM]] */
    {
        const WCHAR *p = str;
        LONGLONG tz_offset_100ns = 0;
        ULARGE_INTEGER uli;

        memset(&st, 0, sizeof(st));
        if (parse_uint_digits(&p, 4, &st.wYear) && *p == '-' && (p++, TRUE)
            && parse_uint_digits(&p, 2, &st.wMonth) && *p == '-' && (p++, TRUE)
            && parse_uint_digits(&p, 2, &st.wDay))
        {
            if (*p == 'T' || *p == 't' || *p == ' ')
            {
                p++;
                if (!parse_uint_digits(&p, 2, &st.wHour) || *p != ':')
                    return TYPE_E_TYPEMISMATCH;
                p++;
                if (!parse_uint_digits(&p, 2, &st.wMinute))
                    return TYPE_E_TYPEMISMATCH;
                if (*p == ':')
                {
                    p++;
                    if (!parse_uint_digits(&p, 2, &st.wSecond))
                        return TYPE_E_TYPEMISMATCH;
                    if (*p == '.')
                    {
                        int scale = 100;
                        p++;
                        if (*p < '0' || *p > '9')
                            return TYPE_E_TYPEMISMATCH;
                        while (*p >= '0' && *p <= '9')
                        {
                            if (scale > 0)
                            {
                                st.wMilliseconds += (*p - '0') * scale;
                                scale /= 10;
                            }
                            p++;
                        }
                    }
                }
                if (*p == 'Z' || *p == 'z')
                {
                    p++;
                }
                else if (*p == '+' || *p == '-')
                {
                    int sign = (*p == '+') ? 1 : -1;
                    WORD tzh = 0, tzm = 0;
                    p++;
                    if (!parse_uint_digits(&p, 2, &tzh))
                        return TYPE_E_TYPEMISMATCH;
                    if (*p == ':') p++;
                    if (!parse_uint_digits(&p, 2, &tzm))
                        return TYPE_E_TYPEMISMATCH;
                    /* Local = UTC + offset => UTC = Local - offset */
                    tz_offset_100ns = (LONGLONG)sign * ((LONGLONG)tzh * 3600 + (LONGLONG)tzm * 60) * 10000000LL;
                }
            }
            if (*p == 0 && SystemTimeToFileTime(&st, ft_out))
            {
                if (tz_offset_100ns != 0)
                {
                    uli.LowPart = ft_out->dwLowDateTime;
                    uli.HighPart = ft_out->dwHighDateTime;
                    uli.QuadPart -= tz_offset_100ns;
                    ft_out->dwLowDateTime = uli.LowPart;
                    ft_out->dwHighDateTime = uli.HighPart;
                }
                return S_OK;
            }
        }
    }

    return TYPE_E_TYPEMISMATCH;
}

static HRESULT filetime_utc_to_local(const FILETIME *utc, FILETIME *local)
{
    SYSTEMTIME st_utc, st_local;

    if (!FileTimeToSystemTime(utc, &st_utc))
        return E_FAIL;
    if (!SystemTimeToTzSpecificLocalTime(NULL, &st_utc, &st_local))
        return E_FAIL;
    if (!SystemTimeToFileTime(&st_local, local))
        return E_FAIL;
    return S_OK;
}

/* =========================================================================
 * Numeric / String parsing & formatting helpers
 * ========================================================================= */

static HRESULT parse_wide_to_uint64(const WCHAR *str, PROPVAR_CHANGE_FLAGS flags, ULONGLONG *out)
{
    const WCHAR *p = str;
    WCHAR *end = NULL;
    ULONGLONG val;

    if (!p)
        return TYPE_E_TYPEMISMATCH;

    while (*p && IsCharSpaceW(*p))
        p++;

    if (!*p || *p == '-')
        return TYPE_E_TYPEMISMATCH;

    errno = 0;
    val = _wcstoui64(p, &end, (flags & PVCHF_NOHEXSTRING) ? 10 : 0);
    if (end == p || *end != 0)
        return TYPE_E_TYPEMISMATCH;
    if (errno == ERANGE)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    *out = val;
    return S_OK;
}

static HRESULT parse_wide_to_int64(const WCHAR *str, PROPVAR_CHANGE_FLAGS flags, LONGLONG *out)
{
    const WCHAR *p = str;
    WCHAR *end = NULL;
    LONGLONG val;

    if (!p)
        return TYPE_E_TYPEMISMATCH;

    while (*p && IsCharSpaceW(*p))
        p++;

    if (!*p)
        return TYPE_E_TYPEMISMATCH;

    errno = 0;
    val = _wcstoi64(p, &end, (flags & PVCHF_NOHEXSTRING) ? 10 : 0);
    if (end == p || *end != 0)
        return TYPE_E_TYPEMISMATCH;
    if (errno == ERANGE)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    *out = val;
    return S_OK;
}

static HRESULT parse_wide_to_double(const WCHAR *str, DOUBLE *out)
{
    const WCHAR *p = str;
    WCHAR *end = NULL;
    DOUBLE val;

    if (!p)
        return TYPE_E_TYPEMISMATCH;

    while (*p && IsCharSpaceW(*p))
        p++;

    if (!*p)
        return TYPE_E_TYPEMISMATCH;

    errno = 0;
    val = wcstod(p, &end);
    if (end == p || *end != 0)
        return TYPE_E_TYPEMISMATCH;
    if (errno == ERANGE)
        return DISP_E_OVERFLOW;

    *out = val;
    return S_OK;
}

static ULONG map_pvchf_to_ole_flags(PROPVAR_CHANGE_FLAGS flags)
{
    ULONG ole_flags = 0;
    if (flags & PVCHF_NOUSEROVERRIDE)
        ole_flags |= LOCALE_NOUSEROVERRIDE;
    if (flags & PVCHF_LOCALBOOL)
        ole_flags |= VARIANT_LOCALBOOL;
    return ole_flags;
}

static HRESULT format_double_to_wide(DOUBLE val, PROPVAR_CHANGE_FLAGS flags, WCHAR **out)
{
    BSTR bstr = NULL;
    HRESULT hr;
    DOUBLE rt = 0.0;

    hr = VarBstrFromR8(val, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), &bstr);
    if (SUCCEEDED(hr) && bstr)
    {
        if (SUCCEEDED(VarR8FromStr(bstr, LOCALE_INVARIANT, 0, &rt)) && rt == val)
        {
            *out = cotask_strdup(bstr);
            SysFreeString(bstr);
            return *out ? S_OK : E_OUTOFMEMORY;
        }
        SysFreeString(bstr);
    }

    {
        WCHAR buf[64];
        swprintf(buf, ARRAY_SIZE(buf), L"%.18g", val);
        *out = cotask_strdup(buf);
        return *out ? S_OK : E_OUTOFMEMORY;
    }
}

static HRESULT convert_int_to_wide(REFPROPVARIANT var, WCHAR **out)
{
    WCHAR buffer[64], *p = buffer + ARRAY_SIZE(buffer) - 1;
    BOOL negative = FALSE;
    ULONGLONG value;

    switch (var->vt)
    {
    case VT_I1:
        value = (negative = var->cVal < 0) ? (ULONGLONG)(-(LONGLONG)var->cVal) : (ULONGLONG)var->cVal;
        break;
    case VT_I2:
        value = (negative = var->iVal < 0) ? (ULONGLONG)(-(LONGLONG)var->iVal) : (ULONGLONG)var->iVal;
        break;
    case VT_I4:
    case VT_INT:
    case VT_ERROR:
        value = (negative = var->lVal < 0) ? (ULONGLONG)(-(LONGLONG)var->lVal) : (ULONGLONG)var->lVal;
        break;
    case VT_I8:
        if (var->hVal.QuadPart < 0)
        {
            negative = TRUE;
            value = (ULONGLONG)(-(var->hVal.QuadPart + 1)) + 1;
        }
        else
            value = (ULONGLONG)var->hVal.QuadPart;
        break;
    case VT_UI1:
        value = var->bVal;
        break;
    case VT_UI2:
        value = var->uiVal;
        break;
    case VT_UI4:
    case VT_UINT:
        value = var->ulVal;
        break;
    case VT_UI8:
        value = var->uhVal.QuadPart;
        break;
    default:
        return E_UNEXPECTED;
    }

    *p-- = 0;
    do
    {
        *p-- = '0' + (WCHAR)(value % 10);
        value /= 10;
    } while (value);
    p++;
    if (negative)
        *--p = '-';

    *out = cotask_strdup(p);
    return *out ? S_OK : E_OUTOFMEMORY;
}

static HRESULT narrow_signed(LONGLONG val, int bits, LONGLONG *out)
{
    if (bits < 64)
    {
        LONGLONG min_val = -(1LL << (bits - 1));
        LONGLONG max_val = (1LL << (bits - 1)) - 1;
        if (val < min_val || val > max_val)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    }
    *out = val;
    return S_OK;
}

static HRESULT narrow_unsigned(ULONGLONG val, int bits, ULONGLONG *out)
{
    if (bits < 64)
    {
        ULONGLONG max_val = (1ULL << bits) - 1;
        if (val > max_val)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    }
    *out = val;
    return S_OK;
}

static HRESULT get_wide_string_from_src(REFPROPVARIANT src, const WCHAR **str_out, WCHAR **alloc_out)
{
    *alloc_out = NULL;
    switch (src->vt)
    {
    case VT_LPWSTR:
        *str_out = src->pwszVal ? src->pwszVal : L"";
        return S_OK;
    case VT_BSTR:
        *str_out = src->bstrVal ? src->bstrVal : L"";
        return S_OK;
    case VT_LPSTR:
        if (!src->pszVal)
        {
            *str_out = L"";
            return S_OK;
        }
        {
            HRESULT hr = ansi_to_wide_cotask(src->pszVal, alloc_out);
            if (FAILED(hr)) return hr;
            *str_out = *alloc_out;
            return S_OK;
        }
    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

static HRESULT scalar_coerce_to_signed(REFPROPVARIANT src, PROPVAR_CHANGE_FLAGS flags,
                                       int bits, LONGLONG *out)
{
    LONGLONG val = 0;

    switch (src->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        *out = 0;
        return S_OK;
    case VT_I1:   val = src->cVal; break;
    case VT_I2:   val = src->iVal; break;
    case VT_I4:
    case VT_INT:
    case VT_ERROR: val = src->lVal; break;
    case VT_I8:   val = src->hVal.QuadPart; break;
    case VT_BOOL: val = src->boolVal; break;
    case VT_UI1:  val = src->bVal; break;
    case VT_UI2:  val = src->uiVal; break;
    case VT_UI4:
    case VT_UINT: val = src->ulVal; break;
    case VT_UI8:
        if (src->uhVal.QuadPart > (ULONGLONG)LLONG_MAX)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (LONGLONG)src->uhVal.QuadPart;
        break;
    case VT_R4:
    case VT_R8:
    {
        DOUBLE d = (src->vt == VT_R4) ? (DOUBLE)src->fltVal : src->dblVal;
        HRESULT hr;
        switch (bits)
        {
        case 8:  { CHAR v;        hr = VarI1FromR8(d, &v); val = (signed char)v; break; }
        case 16: { SHORT v;       hr = VarI2FromR8(d, &v); val = v; break; }
        case 32: { LONG v;        hr = VarI4FromR8(d, &v); val = v; break; }
        case 64: { LONGLONG v;    hr = VarI8FromR8(d, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_CY:
    {
        HRESULT hr;
        switch (bits)
        {
        case 8:  { CHAR v;        hr = VarI1FromCy(src->cyVal, &v); val = (signed char)v; break; }
        case 16: { SHORT v;       hr = VarI2FromCy(src->cyVal, &v); val = v; break; }
        case 32: { LONG v;        hr = VarI4FromCy(src->cyVal, &v); val = v; break; }
        case 64: { LONGLONG v;    hr = VarI8FromCy(src->cyVal, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_DECIMAL:
    {
        HRESULT hr;
        DECIMAL dec = V_DECIMAL((const VARIANT *)src);
        switch (bits)
        {
        case 8:  { CHAR v;        hr = VarI1FromDec(&dec, &v); val = (signed char)v; break; }
        case 16: { SHORT v;       hr = VarI2FromDec(&dec, &v); val = v; break; }
        case 32: { LONG v;        hr = VarI4FromDec(&dec, &v); val = v; break; }
        case 64: { LONGLONG v;    hr = VarI8FromDec(&dec, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_LPWSTR:
    case VT_BSTR:
    case VT_LPSTR:
    {
        const WCHAR *s;
        WCHAR *alloc = NULL;
        HRESULT hr = get_wide_string_from_src(src, &s, &alloc);
        if (FAILED(hr)) return hr;
        hr = parse_wide_to_int64(s, flags, &val);
        CoTaskMemFree(alloc);
        if (FAILED(hr)) return hr;
        break;
    }
    default:
        return TYPE_E_TYPEMISMATCH;
    }

    return narrow_signed(val, bits, out);
}

static HRESULT scalar_coerce_to_unsigned(REFPROPVARIANT src, PROPVAR_CHANGE_FLAGS flags,
                                         int bits, ULONGLONG *out)
{
    ULONGLONG val = 0;

    switch (src->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        *out = 0;
        return S_OK;
    case VT_I1:
        if (src->cVal < 0) return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (ULONGLONG)src->cVal;
        break;
    case VT_I2:
        if (src->iVal < 0) return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (ULONGLONG)src->iVal;
        break;
    case VT_I4:
    case VT_INT:
    case VT_ERROR:
        if (src->lVal < 0) return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (ULONGLONG)src->lVal;
        break;
    case VT_I8:
        if (src->hVal.QuadPart < 0) return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (ULONGLONG)src->hVal.QuadPart;
        break;
    case VT_BOOL:
        if (src->boolVal < 0) return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        val = (ULONGLONG)src->boolVal;
        break;
    case VT_UI1:  val = src->bVal; break;
    case VT_UI2:  val = src->uiVal; break;
    case VT_UI4:
    case VT_UINT: val = src->ulVal; break;
    case VT_UI8:  val = src->uhVal.QuadPart; break;
    case VT_R4:
    case VT_R8:
    {
        DOUBLE d = (src->vt == VT_R4) ? (DOUBLE)src->fltVal : src->dblVal;
        HRESULT hr;
        switch (bits)
        {
        case 8:  { BYTE v;      hr = VarUI1FromR8(d, &v); val = v; break; }
        case 16: { USHORT v;    hr = VarUI2FromR8(d, &v); val = v; break; }
        case 32: { ULONG v;     hr = VarUI4FromR8(d, &v); val = v; break; }
        case 64: { ULONGLONG v; hr = VarUI8FromR8(d, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_CY:
    {
        HRESULT hr;
        switch (bits)
        {
        case 8:  { BYTE v;      hr = VarUI1FromCy(src->cyVal, &v); val = v; break; }
        case 16: { USHORT v;    hr = VarUI2FromCy(src->cyVal, &v); val = v; break; }
        case 32: { ULONG v;     hr = VarUI4FromCy(src->cyVal, &v); val = v; break; }
        case 64: { ULONGLONG v; hr = VarUI8FromCy(src->cyVal, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_DECIMAL:
    {
        HRESULT hr;
        DECIMAL dec = V_DECIMAL((const VARIANT *)src);
        switch (bits)
        {
        case 8:  { BYTE v;      hr = VarUI1FromDec(&dec, &v); val = v; break; }
        case 16: { USHORT v;    hr = VarUI2FromDec(&dec, &v); val = v; break; }
        case 32: { ULONG v;     hr = VarUI4FromDec(&dec, &v); val = v; break; }
        case 64: { ULONGLONG v; hr = VarUI8FromDec(&dec, &v); val = v; break; }
        default: return E_UNEXPECTED;
        }
        if (SUCCEEDED(hr)) *out = val;
        return hr;
    }
    case VT_LPWSTR:
    case VT_BSTR:
    case VT_LPSTR:
    {
        const WCHAR *s;
        WCHAR *alloc = NULL;
        HRESULT hr = get_wide_string_from_src(src, &s, &alloc);
        if (FAILED(hr)) return hr;
        hr = parse_wide_to_uint64(s, flags, &val);
        CoTaskMemFree(alloc);
        if (FAILED(hr)) return hr;
        break;
    }
    default:
        return TYPE_E_TYPEMISMATCH;
    }

    return narrow_unsigned(val, bits, out);
}

static HRESULT scalar_coerce_to_double(REFPROPVARIANT src, DOUBLE *out)
{
    switch (src->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        *out = 0.0;
        return S_OK;
    case VT_R8:   *out = src->dblVal; return S_OK;
    case VT_R4:   *out = (DOUBLE)src->fltVal; return S_OK;
    case VT_I1:   *out = (DOUBLE)src->cVal; return S_OK;
    case VT_UI1:  *out = (DOUBLE)src->bVal; return S_OK;
    case VT_I2:   *out = (DOUBLE)src->iVal; return S_OK;
    case VT_UI2:  *out = (DOUBLE)src->uiVal; return S_OK;
    case VT_I4:
    case VT_INT:
    case VT_ERROR: *out = (DOUBLE)src->lVal; return S_OK;
    case VT_UI4:
    case VT_UINT: *out = (DOUBLE)src->ulVal; return S_OK;
    case VT_I8:   *out = (DOUBLE)src->hVal.QuadPart; return S_OK;
    case VT_UI8:  *out = (DOUBLE)src->uhVal.QuadPart; return S_OK;
    case VT_BOOL: *out = (DOUBLE)src->boolVal; return S_OK;
    case VT_DATE: *out = src->date; return S_OK;
    case VT_CY:   return VarR8FromCy(src->cyVal, out);
    case VT_DECIMAL:
    {
        DECIMAL dec = V_DECIMAL((const VARIANT *)src);
        return VarR8FromDec(&dec, out);
    }
    case VT_LPWSTR:
    case VT_BSTR:
    case VT_LPSTR:
    {
        const WCHAR *s;
        WCHAR *alloc = NULL;
        HRESULT hr = get_wide_string_from_src(src, &s, &alloc);
        if (FAILED(hr)) return hr;
        hr = parse_wide_to_double(s, out);
        CoTaskMemFree(alloc);
        return hr;
    }
    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

static HRESULT scalar_coerce_to_bool(REFPROPVARIANT src, PROPVAR_CHANGE_FLAGS flags, VARIANT_BOOL *out)
{
    switch (src->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        *out = VARIANT_FALSE;
        return S_OK;
    case VT_BOOL:
        *out = src->boolVal ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
    case VT_I1:   *out = src->cVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_UI1:  *out = src->bVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_I2:   *out = src->iVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_UI2:  *out = src->uiVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_I4:
    case VT_INT:
    case VT_ERROR: *out = src->lVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_UI4:
    case VT_UINT: *out = src->ulVal ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_I8:   *out = src->hVal.QuadPart ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_UI8:  *out = src->uhVal.QuadPart ? VARIANT_TRUE : VARIANT_FALSE; return S_OK;
    case VT_R4:   return VarBoolFromR4(src->fltVal, out);
    case VT_R8:   return VarBoolFromR8(src->dblVal, out);
    case VT_CY:   return VarBoolFromCy(src->cyVal, out);
    case VT_DECIMAL:
    {
        DECIMAL dec = V_DECIMAL((const VARIANT *)src);
        return VarBoolFromDec(&dec, out);
    }
    case VT_LPWSTR:
    case VT_BSTR:
    case VT_LPSTR:
    {
        const WCHAR *s;
        WCHAR *alloc = NULL;
        HRESULT hr = get_wide_string_from_src(src, &s, &alloc);
        if (FAILED(hr)) return hr;
        hr = VarBoolFromStr(s, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), out);
        CoTaskMemFree(alloc);
        return hr;
    }
    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

static HRESULT scalar_coerce_to_wide(REFPROPVARIANT src, PROPVAR_CHANGE_FLAGS flags, WCHAR **out)
{
    WCHAR buf[64];
    BSTR bstr = NULL;
    HRESULT hr;

    *out = NULL;

    switch (src->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        *out = cotask_strdup(L"");
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_LPWSTR:
        *out = cotask_strdup(src->pwszVal ? src->pwszVal : L"");
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_BSTR:
        *out = cotask_strdup(src->bstrVal ? src->bstrVal : L"");
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_LPSTR:
        return ansi_to_wide_cotask(src->pszVal, out);

    case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
    case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
    case VT_INT: case VT_UINT: case VT_ERROR:
        return convert_int_to_wide(src, out);

    case VT_BOOL:
        if (flags & PVCHF_ALPHABOOL)
            hr = VarBstrFromBool(src->boolVal, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), &bstr);
        else
            hr = VarBstrFromI2(src->boolVal, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), &bstr);
        if (FAILED(hr)) return hr;
        *out = cotask_strdup(bstr ? bstr : L"");
        SysFreeString(bstr);
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_R4:
        return format_double_to_wide((DOUBLE)src->fltVal, flags, out);

    case VT_R8:
        return format_double_to_wide(src->dblVal, flags, out);

    case VT_CY:
        hr = VarBstrFromCy(src->cyVal, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), &bstr);
        if (FAILED(hr)) return hr;
        *out = cotask_strdup(bstr ? bstr : L"");
        SysFreeString(bstr);
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_DECIMAL:
    {
        DECIMAL dec = V_DECIMAL((const VARIANT *)src);
        hr = VarBstrFromDec(&dec, LOCALE_INVARIANT, map_pvchf_to_ole_flags(flags), &bstr);
        if (FAILED(hr)) return hr;
        *out = cotask_strdup(bstr ? bstr : L"");
        SysFreeString(bstr);
        return *out ? S_OK : E_OUTOFMEMORY;
    }

    case VT_FILETIME:
        hr = filetime_to_wide(&src->filetime, buf, ARRAY_SIZE(buf));
        if (FAILED(hr)) return hr;
        *out = cotask_strdup(buf);
        return *out ? S_OK : E_OUTOFMEMORY;

    case VT_DATE:
    {
        FILETIME ft;
        hr = date_to_filetime(src->date, &ft);
        if (FAILED(hr)) return hr;
        hr = filetime_to_wide(&ft, buf, ARRAY_SIZE(buf));
        if (FAILED(hr)) return hr;
        *out = cotask_strdup(buf);
        return *out ? S_OK : E_OUTOFMEMORY;
    }

    case VT_CLSID:
        if (!src->puuid)
            return E_INVALIDARG;
        StringFromGUID2(src->puuid, buf, GUID_STR_LEN + 1);
        *out = cotask_strdup(buf);
        return *out ? S_OK : E_OUTOFMEMORY;

    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

/* Extract a shallow (non-owning) PROPVARIANT for element iElem of a VT_VECTOR. */
static HRESULT vector_get_shallow_elem(REFPROPVARIANT src, ULONG iElem, PROPVARIANT *elem)
{
    VARTYPE base = src->vt & ~VT_VECTOR;

    memset(elem, 0, sizeof(*elem));
    if (iElem >= src->caub.cElems || !src->caub.pElems)
        return E_INVALIDARG;

    elem->vt = base;
    switch (base)
    {
    case VT_I1:       elem->cVal = src->cac.pElems[iElem]; break;
    case VT_UI1:      elem->bVal = src->caub.pElems[iElem]; break;
    case VT_I2:       elem->iVal = src->cai.pElems[iElem]; break;
    case VT_UI2:      elem->uiVal = src->caui.pElems[iElem]; break;
    case VT_I4:       elem->lVal = src->cal.pElems[iElem]; break;
    case VT_UI4:      elem->ulVal = src->caul.pElems[iElem]; break;
    case VT_I8:       elem->hVal = src->cah.pElems[iElem]; break;
    case VT_UI8:      elem->uhVal = src->cauh.pElems[iElem]; break;
    case VT_R4:       elem->fltVal = src->caflt.pElems[iElem]; break;
    case VT_R8:       elem->dblVal = src->cadbl.pElems[iElem]; break;
    case VT_CY:       elem->cyVal = src->cacy.pElems[iElem]; break;
    case VT_DATE:     elem->date = src->cadate.pElems[iElem]; break;
    case VT_BOOL:     elem->boolVal = src->cabool.pElems[iElem]; break;
    case VT_ERROR:    elem->scode = src->cascode.pElems[iElem]; break;
    case VT_FILETIME: elem->filetime = src->cafiletime.pElems[iElem]; break;
    case VT_CLSID:    elem->puuid = &src->cauuid.pElems[iElem]; break;
    case VT_CF:       elem->pclipdata = &src->caclipdata.pElems[iElem]; break;
    case VT_BSTR:     elem->bstrVal = src->cabstr.pElems[iElem]; break;
    case VT_LPSTR:    elem->pszVal = src->calpstr.pElems[iElem]; break;
    case VT_LPWSTR:   elem->pwszVal = src->calpwstr.pElems[iElem]; break;
    case VT_VARIANT:  *elem = src->capropvar.pElems[iElem]; break;
    default:          return TYPE_E_TYPEMISMATCH;
    }
    return S_OK;
}

static size_t vector_base_elemsize(VARTYPE base)
{
    switch (base)
    {
    case VT_I1: case VT_UI1: return 1;
    case VT_I2: case VT_UI2: case VT_BOOL: return 2;
    case VT_I4: case VT_UI4: case VT_R4: case VT_ERROR: return 4;
    case VT_I8: case VT_UI8: case VT_R8: case VT_CY: case VT_DATE: case VT_FILETIME: return 8;
    case VT_CLSID: return sizeof(CLSID);
    case VT_CF: return sizeof(CLIPDATA);
    case VT_BSTR: return sizeof(BSTR);
    case VT_LPSTR: return sizeof(LPSTR);
    case VT_LPWSTR: return sizeof(LPWSTR);
    case VT_VARIANT: return sizeof(PROPVARIANT);
    default: return 0;
    }
}

static HRESULT scalar_propvariant_change_type(PROPVARIANT *dest, REFPROPVARIANT src,
                                              PROPVAR_CHANGE_FLAGS flags, VARTYPE vt)
{
    HRESULT hr;

    switch (vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        dest->vt = vt;
        return S_OK;

    case VT_I1:
    {
        LONGLONG v;
        hr = scalar_coerce_to_signed(src, flags, 8, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_I1; dest->cVal = (CHAR)v; }
        return hr;
    }
    case VT_UI1:
    {
        ULONGLONG v;
        hr = scalar_coerce_to_unsigned(src, flags, 8, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_UI1; dest->bVal = (UCHAR)v; }
        return hr;
    }
    case VT_I2:
    {
        LONGLONG v;
        hr = scalar_coerce_to_signed(src, flags, 16, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_I2; dest->iVal = (SHORT)v; }
        return hr;
    }
    case VT_UI2:
    {
        ULONGLONG v;
        hr = scalar_coerce_to_unsigned(src, flags, 16, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_UI2; dest->uiVal = (USHORT)v; }
        return hr;
    }
    case VT_I4:
    case VT_INT:
    case VT_ERROR:
    {
        LONGLONG v;
        hr = scalar_coerce_to_signed(src, flags, 32, &v);
        if (SUCCEEDED(hr)) { dest->vt = vt; dest->lVal = (LONG)v; }
        return hr;
    }
    case VT_UI4:
    case VT_UINT:
    {
        ULONGLONG v;
        hr = scalar_coerce_to_unsigned(src, flags, 32, &v);
        if (SUCCEEDED(hr)) { dest->vt = vt; dest->ulVal = (ULONG)v; }
        return hr;
    }
    case VT_I8:
    {
        LONGLONG v;
        hr = scalar_coerce_to_signed(src, flags, 64, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_I8; dest->hVal.QuadPart = v; }
        return hr;
    }
    case VT_UI8:
    {
        ULONGLONG v;
        hr = scalar_coerce_to_unsigned(src, flags, 64, &v);
        if (SUCCEEDED(hr)) { dest->vt = VT_UI8; dest->uhVal.QuadPart = v; }
        return hr;
    }
    case VT_R4:
    {
        DOUBLE d;
        hr = scalar_coerce_to_double(src, &d);
        if (SUCCEEDED(hr)) { dest->vt = VT_R4; dest->fltVal = (FLOAT)d; }
        return hr;
    }
    case VT_R8:
    {
        DOUBLE d;
        hr = scalar_coerce_to_double(src, &d);
        if (SUCCEEDED(hr)) { dest->vt = VT_R8; dest->dblVal = d; }
        return hr;
    }
    case VT_CY:
    {
        DOUBLE d;
        if (src->vt == VT_EMPTY || src->vt == VT_NULL)
        {
            dest->vt = VT_CY;
            dest->cyVal.int64 = 0;
            return S_OK;
        }
        hr = scalar_coerce_to_double(src, &d);
        if (SUCCEEDED(hr)) hr = VarCyFromR8(d, &dest->cyVal);
        if (SUCCEEDED(hr)) dest->vt = VT_CY;
        return hr;
    }
    case VT_DECIMAL:
    {
        DOUBLE d;
        if (src->vt == VT_EMPTY || src->vt == VT_NULL)
        {
            dest->vt = VT_DECIMAL;
            return S_OK;
        }
        hr = scalar_coerce_to_double(src, &d);
        if (SUCCEEDED(hr)) hr = VarDecFromR8(d, &V_DECIMAL((VARIANT *)dest));
        if (SUCCEEDED(hr)) dest->vt = VT_DECIMAL;
        return hr;
    }
    case VT_BOOL:
    {
        VARIANT_BOOL b;
        hr = scalar_coerce_to_bool(src, flags, &b);
        if (SUCCEEDED(hr)) { dest->vt = VT_BOOL; dest->boolVal = b; }
        return hr;
    }
    case VT_LPWSTR:
    {
        WCHAR *s;
        hr = scalar_coerce_to_wide(src, flags, &s);
        if (SUCCEEDED(hr)) { dest->vt = VT_LPWSTR; dest->pwszVal = s; }
        return hr;
    }
    case VT_BSTR:
    {
        WCHAR *s;
        hr = scalar_coerce_to_wide(src, flags, &s);
        if (SUCCEEDED(hr))
        {
            BSTR b = SysAllocString(s);
            CoTaskMemFree(s);
            if (!b) return E_OUTOFMEMORY;
            dest->vt = VT_BSTR;
            dest->bstrVal = b;
        }
        return hr;
    }
    case VT_LPSTR:
    {
        WCHAR *s;
        hr = scalar_coerce_to_wide(src, flags, &s);
        if (SUCCEEDED(hr))
        {
            char *a;
            hr = wide_to_ansi_cotask(s, &a);
            CoTaskMemFree(s);
            if (SUCCEEDED(hr)) { dest->vt = VT_LPSTR; dest->pszVal = a; }
        }
        return hr;
    }
    case VT_FILETIME:
        if (src->vt == VT_DATE)
        {
            hr = date_to_filetime(src->date, &dest->filetime);
            if (SUCCEEDED(hr)) dest->vt = VT_FILETIME;
            return hr;
        }
        if (src->vt == VT_LPWSTR || src->vt == VT_BSTR || src->vt == VT_LPSTR)
        {
            const WCHAR *s;
            WCHAR *alloc = NULL;
            hr = get_wide_string_from_src(src, &s, &alloc);
            if (FAILED(hr)) return hr;
            hr = string_to_filetime(s, &dest->filetime);
            CoTaskMemFree(alloc);
            if (SUCCEEDED(hr)) dest->vt = VT_FILETIME;
            return hr;
        }
        return TYPE_E_TYPEMISMATCH;

    case VT_DATE:
        if (src->vt == VT_FILETIME)
        {
            hr = filetime_to_date(&src->filetime, &dest->date, E_FAIL);
            if (SUCCEEDED(hr)) dest->vt = VT_DATE;
            return hr;
        }
        if (src->vt == VT_LPWSTR || src->vt == VT_BSTR || src->vt == VT_LPSTR)
        {
            const WCHAR *s;
            WCHAR *alloc = NULL;
            FILETIME ft;
            hr = get_wide_string_from_src(src, &s, &alloc);
            if (FAILED(hr)) return hr;
            hr = string_to_filetime(s, &ft);
            if (SUCCEEDED(hr))
                hr = filetime_to_date(&ft, &dest->date, E_FAIL);
            else
            {
                hr = VarDateFromStr(s, LOCALE_INVARIANT, 0, &dest->date);
                if (FAILED(hr)) hr = TYPE_E_TYPEMISMATCH;
            }
            CoTaskMemFree(alloc);
            if (SUCCEEDED(hr)) dest->vt = VT_DATE;
            return hr;
        }
        return TYPE_E_TYPEMISMATCH;

    case VT_CLSID:
        if (src->vt == VT_EMPTY || src->vt == VT_NULL)
            return InitPropVariantFromCLSID(&GUID_NULL, dest);
        if (src->vt == VT_LPWSTR || src->vt == VT_BSTR || src->vt == VT_LPSTR)
        {
            GUID guid;
            hr = PropVariantToGUID(src, &guid);
            if (SUCCEEDED(hr))
                hr = InitPropVariantFromCLSID(&guid, dest);
            return hr;
        }
        return TYPE_E_TYPEMISMATCH;

    default:
        return TYPE_E_TYPEMISMATCH;
    }
}

/******************************************************************
 *  PropVariantChangeType   (PROPSYS.@)
 */
HRESULT WINAPI PropVariantChangeType(PROPVARIANT *ppropvarDest, REFPROPVARIANT propvarSrc,
                                     PROPVAR_CHANGE_FLAGS flags, VARTYPE vt)
{
    PROPVARIANT eff_src;
    HRESULT hr;

    TRACE("(%p, %p, %#x, %#x, %#x)\n", ppropvarDest, propvarSrc,
          propvarSrc ? propvarSrc->vt : 0, flags, vt);

    if (!ppropvarDest)
        return E_INVALIDARG;

    /* Unconditional full zeroing on entry */
    memset(ppropvarDest, 0, sizeof(*ppropvarDest));

    if (!is_valid_propvar_vt(vt))
        return E_INVALIDARG;

    if (!propvarSrc)
        return E_INVALIDARG;

    eff_src = *propvarSrc;
    if (eff_src.vt == VT_LPWSTR && !eff_src.pwszVal)
        eff_src.pwszVal = (LPWSTR)L"";

    if (!propvar_is_valid(&eff_src))
        return E_INVALIDARG;

    if (vt == VT_EMPTY || vt == VT_NULL)
    {
        ppropvarDest->vt = vt;
        return S_OK;
    }

    if (eff_src.vt == vt)
        return PropVariantCopy(ppropvarDest, &eff_src);

    /* 16-byte binary vector or SAFEARRAY -> VT_CLSID */
    if (vt == VT_CLSID && (eff_src.vt == (VT_VECTOR | VT_UI1) || eff_src.vt == (VT_ARRAY | VT_UI1)))
    {
        ULONG count = PropVariantGetElementCount(&eff_src);
        if (count != sizeof(CLSID))
            return TYPE_E_TYPEMISMATCH;
        {
            CLSID clsid;
            hr = PropVariantToBuffer(&eff_src, &clsid, sizeof(clsid));
            if (FAILED(hr)) return hr;
            return InitPropVariantFromCLSID(&clsid, ppropvarDest);
        }
    }

    /* Target is VT_VECTOR | T */
    if (vt & VT_VECTOR)
    {
        VARTYPE dst_base = vt & ~VT_VECTOR;
        size_t elemsize = vector_base_elemsize(dst_base);
        ULONG count, i;

        if (!elemsize)
            return TYPE_E_TYPEMISMATCH;

        count = PropVariantGetElementCount(&eff_src);
        if (count == 0)
        {
            ppropvarDest->vt = vt;
            ppropvarDest->caub.cElems = 0;
            ppropvarDest->caub.pElems = NULL;
            return S_OK;
        }

        if (count > ((ULONG)-1) / elemsize)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

        ppropvarDest->caub.pElems = CoTaskMemAlloc(count * elemsize);
        if (!ppropvarDest->caub.pElems)
            return E_OUTOFMEMORY;
        memset(ppropvarDest->caub.pElems, 0, count * elemsize);
        ppropvarDest->vt = vt;
        ppropvarDest->caub.cElems = 0;

        for (i = 0; i < count; i++)
        {
            PROPVARIANT src_elem, dst_elem;
            hr = InitPropVariantFromPropVariantVectorElem(&eff_src, i, &src_elem);
            if (SUCCEEDED(hr))
            {
                if (dst_base == VT_VARIANT)
                    dst_elem = src_elem;
                else
                {
                    hr = PropVariantChangeType(&dst_elem, &src_elem, flags, dst_base);
                    PropVariantClear(&src_elem);
                }
            }
            if (FAILED(hr))
            {
                PropVariantClear(ppropvarDest);
                memset(ppropvarDest, 0, sizeof(*ppropvarDest));
                return hr;
            }
            if (dst_base == VT_CLSID)
            {
                if (!dst_elem.puuid)
                {
                    PropVariantClear(ppropvarDest);
                    memset(ppropvarDest, 0, sizeof(*ppropvarDest));
                    return E_INVALIDARG;
                }
                ppropvarDest->cauuid.pElems[i] = *dst_elem.puuid;
                CoTaskMemFree(dst_elem.puuid);
            }
            else if (dst_base == VT_CF)
            {
                if (!dst_elem.pclipdata)
                {
                    PropVariantClear(ppropvarDest);
                    memset(ppropvarDest, 0, sizeof(*ppropvarDest));
                    return E_INVALIDARG;
                }
                ppropvarDest->caclipdata.pElems[i] = *dst_elem.pclipdata;
                CoTaskMemFree(dst_elem.pclipdata);
            }
            else if (dst_base == VT_VARIANT)
                ppropvarDest->capropvar.pElems[i] = dst_elem;
            else
                memcpy((BYTE *)ppropvarDest->caub.pElems + i * elemsize, &dst_elem.lVal, elemsize);
            ppropvarDest->caub.cElems++;
        }
        return S_OK;
    }

    /* Target is VT_ARRAY | T */
    if (vt & VT_ARRAY)
    {
        VARTYPE dst_base = vt & ~VT_ARRAY;
        ULONG count = PropVariantGetElementCount(&eff_src);
        SAFEARRAY *psa;
        ULONG i;

        psa = SafeArrayCreateVector(dst_base, 0, count);
        if (!psa)
            return E_OUTOFMEMORY;

        for (i = 0; i < count; i++)
        {
            PROPVARIANT src_elem, dst_elem;
            VARIANT var_elem;
            LONG idx = (LONG)i;

            hr = InitPropVariantFromPropVariantVectorElem(&eff_src, i, &src_elem);
            if (SUCCEEDED(hr))
            {
                if (dst_base == VT_VARIANT)
                    hr = PropVariantToVariant(&src_elem, &var_elem);
                else
                {
                    hr = PropVariantChangeType(&dst_elem, &src_elem, flags, dst_base);
                    if (SUCCEEDED(hr))
                    {
                        hr = PropVariantToVariant(&dst_elem, &var_elem);
                        PropVariantClear(&dst_elem);
                    }
                }
                PropVariantClear(&src_elem);
            }
            if (SUCCEEDED(hr))
            {
                void *ptr = (dst_base == VT_BSTR || dst_base == VT_UNKNOWN || dst_base == VT_DISPATCH)
                            ? (void *)V_BSTR(&var_elem)
                            : (dst_base == VT_VARIANT ? (void *)&var_elem
                               : (dst_base == VT_DECIMAL ? (void *)&V_DECIMAL(&var_elem)
                                  : (void *)&V_I4(&var_elem)));
                hr = SafeArrayPutElement(psa, &idx, ptr);
                VariantClear(&var_elem);
            }
            if (FAILED(hr))
            {
                SafeArrayDestroy(psa);
                return hr;
            }
        }
        ppropvarDest->vt = vt;
        ppropvarDest->parray = psa;
        return S_OK;
    }

    /* Source is VT_VECTOR or VT_ARRAY, target is scalar */
    if (eff_src.vt & (VT_VECTOR | VT_ARRAY))
    {
        ULONG count = PropVariantGetElementCount(&eff_src);
        if (count == 0)
        {
            PROPVARIANT empty_pv;
            PropVariantInit(&empty_pv);
            return scalar_propvariant_change_type(ppropvarDest, &empty_pv, flags, vt);
        }
        if (count == 1)
        {
            PROPVARIANT elem;
            hr = InitPropVariantFromPropVariantVectorElem(&eff_src, 0, &elem);
            if (FAILED(hr)) return hr;
            hr = PropVariantChangeType(ppropvarDest, &elem, flags, vt);
            PropVariantClear(&elem);
            return hr;
        }
        return TYPE_E_TYPEMISMATCH;
    }

    return scalar_propvariant_change_type(ppropvarDest, &eff_src, flags, vt);
}

/* =========================================================================
 * PropVariantTo* scalar conversions
 * ========================================================================= */

HRESULT WINAPI PropVariantToBoolean(REFPROPVARIANT propvarIn, BOOL *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    *ret = FALSE;

    if (propvarIn->vt == VT_BOOL)
    {
        *ret = (propvarIn->boolVal == VARIANT_TRUE);
        return S_OK;
    }

    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_BOOL);
    if (SUCCEEDED(hr))
        *ret = (tmp.boolVal == VARIANT_TRUE);
    return hr;
}

HRESULT WINAPI PropVariantToInt16(REFPROPVARIANT propvarIn, SHORT *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    if (propvarIn->vt == VT_I2) { *ret = propvarIn->iVal; return S_OK; }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_I2);
    if (SUCCEEDED(hr)) *ret = tmp.iVal;
    return hr;
}

HRESULT WINAPI PropVariantToUInt16(REFPROPVARIANT propvarIn, USHORT *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    if (propvarIn->vt == VT_UI2) { *ret = propvarIn->uiVal; return S_OK; }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_UI2);
    if (SUCCEEDED(hr)) *ret = tmp.uiVal;
    return hr;
}

HRESULT WINAPI PropVariantToInt32(REFPROPVARIANT propvarIn, LONG *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    if (propvarIn->vt == VT_I4)  { *ret = propvarIn->lVal; return S_OK; }
    if (propvarIn->vt == VT_I2)  { *ret = propvarIn->iVal; return S_OK; }
    if (propvarIn->vt == VT_UI2) { *ret = propvarIn->uiVal; return S_OK; }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_I4);
    if (SUCCEEDED(hr)) *ret = tmp.lVal;
    return hr;
}

HRESULT WINAPI PropVariantToUInt32(REFPROPVARIANT propvarIn, ULONG *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    if (propvarIn->vt == VT_UI4) { *ret = propvarIn->ulVal; return S_OK; }
    if (propvarIn->vt == VT_UI2) { *ret = propvarIn->uiVal; return S_OK; }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_UI4);
    if (SUCCEEDED(hr)) *ret = tmp.ulVal;
    return hr;
}

HRESULT WINAPI PropVariantToInt64(REFPROPVARIANT propvarIn, LONGLONG *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    switch (propvarIn->vt)
    {
    case VT_I8:  *ret = propvarIn->hVal.QuadPart; return S_OK;
    case VT_I4:  *ret = propvarIn->lVal; return S_OK;
    case VT_UI4: *ret = propvarIn->ulVal; return S_OK;
    case VT_I2:  *ret = propvarIn->iVal; return S_OK;
    case VT_UI2: *ret = propvarIn->uiVal; return S_OK;
    }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_I8);
    if (SUCCEEDED(hr)) *ret = tmp.hVal.QuadPart;
    return hr;
}

HRESULT WINAPI PropVariantToUInt64(REFPROPVARIANT propvarIn, ULONGLONG *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    switch (propvarIn->vt)
    {
    case VT_UI8: *ret = propvarIn->uhVal.QuadPart; return S_OK;
    case VT_UI4: *ret = propvarIn->ulVal; return S_OK;
    case VT_UI2: *ret = propvarIn->uiVal; return S_OK;
    }
    *ret = 0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_UI8);
    if (SUCCEEDED(hr)) *ret = tmp.uhVal.QuadPart;
    return hr;
}

HRESULT WINAPI PropVariantToDouble(REFPROPVARIANT propvarIn, double *ret)
{
    PROPVARIANT tmp;
    HRESULT hr;

    TRACE("(%p, %p)\n", propvarIn, ret);

    if (propvarIn->vt == VT_R8) { *ret = propvarIn->dblVal; return S_OK; }
    if (propvarIn->vt == VT_R4) { *ret = (DOUBLE)propvarIn->fltVal; return S_OK; }
    *ret = 0.0;
    hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_R8);
    if (SUCCEEDED(hr)) *ret = tmp.dblVal;
    return hr;
}

static BOOL vector_type_supports_string_join(VARTYPE base)
{
    switch (base)
    {
    case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
    case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
    case VT_R4: case VT_R8: case VT_DATE: case VT_FILETIME:
    case VT_BOOL: case VT_BSTR: case VT_LPSTR: case VT_LPWSTR:
    case VT_VARIANT:
        return TRUE;
    default:
        return FALSE;
    }
}

static HRESULT join_wide_strings(WCHAR **parts, ULONG count, WCHAR **out)
{
    SIZE_T total_len = 0;
    ULONG i;
    WCHAR *buf, *p;

    if (count == 0)
    {
        *out = cotask_strdup(L"");
        return *out ? S_OK : E_OUTOFMEMORY;
    }

    for (i = 0; i < count; i++)
    {
        total_len += wcslen(parts[i]);
        if (i + 1 < count) total_len += 2; /* "; " */
    }

    buf = CoTaskMemAlloc((total_len + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;

    p = buf;
    for (i = 0; i < count; i++)
    {
        SIZE_T len = wcslen(parts[i]);
        memcpy(p, parts[i], len * sizeof(WCHAR));
        p += len;
        if (i + 1 < count)
        {
            *p++ = ';';
            *p++ = ' ';
        }
    }
    *p = 0;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI PropVariantToStringAlloc(REFPROPVARIANT propvarIn, WCHAR **ret)
{
    HRESULT hr;

    TRACE("(%p, %p) vt=%#x\n", propvarIn, ret, propvarIn ? propvarIn->vt : 0);

    *ret = NULL;

    if (propvarIn->vt == VT_EMPTY || propvarIn->vt == VT_NULL)
    {
        *ret = cotask_strdup(L"");
        return *ret ? S_OK : E_OUTOFMEMORY;
    }

    if (propvarIn->vt == VT_LPWSTR)
    {
        *ret = cotask_strdup(propvarIn->pwszVal ? propvarIn->pwszVal : L"");
        return *ret ? S_OK : E_OUTOFMEMORY;
    }

    if (propvarIn->vt == VT_BSTR)
    {
        *ret = cotask_strdup(propvarIn->bstrVal ? propvarIn->bstrVal : L"");
        return *ret ? S_OK : E_OUTOFMEMORY;
    }

    if (propvarIn->vt & VT_VECTOR)
    {
        VARTYPE base = propvarIn->vt & ~VT_VECTOR;
        ULONG count = propvarIn->caub.cElems;
        WCHAR **parts;
        ULONG i;

        if (!vector_type_supports_string_join(base))
            return TYPE_E_TYPEMISMATCH;

        if (count == 0)
        {
            *ret = cotask_strdup(L"");
            return *ret ? S_OK : E_OUTOFMEMORY;
        }

        if (!propvarIn->caub.pElems)
            return E_INVALIDARG;

        parts = calloc(count, sizeof(WCHAR *));
        if (!parts)
            return E_OUTOFMEMORY;

        hr = S_OK;
        for (i = 0; i < count; i++)
        {
            PROPVARIANT elem;
            hr = vector_get_shallow_elem(propvarIn, i, &elem);
            if (SUCCEEDED(hr))
                hr = PropVariantToStringAlloc(&elem, &parts[i]);
            if (FAILED(hr))
                break;
        }

        if (SUCCEEDED(hr))
            hr = join_wide_strings(parts, count, ret);

        for (i = 0; i < count; i++)
            CoTaskMemFree(parts[i]);
        free(parts);
        return hr;
    }

    if (propvarIn->vt & VT_ARRAY)
    {
        VARIANT var;
        hr = PropVariantToVariant(propvarIn, &var);
        if (FAILED(hr)) return hr;
        hr = VariantToStringAlloc(&var, ret);
        VariantClear(&var);
        return hr;
    }

    {
        PROPVARIANT tmp;
        hr = PropVariantChangeType(&tmp, propvarIn, 0, VT_LPWSTR);
        if (SUCCEEDED(hr))
            *ret = tmp.pwszVal;
        return hr;
    }
}

HRESULT WINAPI PropVariantToBSTR(REFPROPVARIANT propvar, BSTR *bstr)
{
    WCHAR *str;
    HRESULT hr;

    TRACE("(%p, %p) vt=%#x\n", propvar, bstr, propvar ? propvar->vt : 0);

    *bstr = NULL;
    hr = PropVariantToStringAlloc(propvar, &str);
    if (FAILED(hr))
        return hr;

    *bstr = SysAllocString(str);
    CoTaskMemFree(str);
    return *bstr ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI PropVariantToString(REFPROPVARIANT propvarIn, PWSTR ret, UINT cch)
{
    HRESULT hr;
    WCHAR *stringW = NULL;

    TRACE("(%p, %p, %u)\n", propvarIn, ret, cch);

    ret[0] = '\0';

    if (!cch || cch > 0x7fffffff)
        return E_INVALIDARG;

    hr = PropVariantToStringAlloc(propvarIn, &stringW);
    if (SUCCEEDED(hr))
    {
        if (wcslen(stringW) >= cch)
            hr = STRSAFE_E_INSUFFICIENT_BUFFER;
        lstrcpynW(ret, stringW, cch);
        CoTaskMemFree(stringW);
    }

    return hr;
}

HRESULT WINAPI VariantToBuffer(REFVARIANT varIn, void *pv, UINT cb)
{
    SAFEARRAY *psa;
    ULONG count;
    void *data;
    HRESULT hr;

    TRACE("(%p, %p, %u)\n", varIn, pv, cb);

    if (V_VT(varIn) != (VT_ARRAY | VT_UI1))
        return E_INVALIDARG;

    psa = V_ARRAY(varIn);
    if (!psa || SafeArrayGetDim(psa) != 1)
        return E_FAIL;

    hr = safearray_get_1d_count(psa, &count, NULL);
    if (FAILED(hr))
        return E_FAIL;

    if (cb > count)
        return E_FAIL;

    if (cb == 0)
        return S_OK;

    hr = SafeArrayAccessData(psa, &data);
    if (FAILED(hr))
        return hr;

    memcpy(pv, data, cb);
    SafeArrayUnaccessData(psa);
    return S_OK;
}

HRESULT WINAPI PropVariantToBuffer(REFPROPVARIANT propvarIn, void *ret, UINT cb)
{
    TRACE("(%p, %p, %u)\n", propvarIn, ret, cb);

    switch (propvarIn->vt)
    {
    case VT_VECTOR | VT_UI1:
        if (cb > propvarIn->caub.cElems)
            return E_FAIL;
        if (cb > 0)
            memcpy(ret, propvarIn->caub.pElems, cb);
        return S_OK;

    case VT_ARRAY | VT_UI1:
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_UI1;
        V_ARRAY(&var) = propvarIn->parray;
        return VariantToBuffer(&var, ret, cb);
    }

    default:
        WARN("Unexpected type: %#x\n", propvarIn->vt);
        return E_INVALIDARG;
    }
}

HRESULT WINAPI VariantToGUID(REFVARIANT varIn, GUID *pguid)
{
    TRACE("(%p, %p)\n", varIn, pguid);

    memset(pguid, 0, sizeof(*pguid));

    switch (V_VT(varIn))
    {
    case VT_BSTR:
    {
        HRESULT hr = propvar_parse_guid_w(V_BSTR(varIn), SysStringLen(V_BSTR(varIn)), pguid);
        return FAILED(hr) ? E_FAIL : S_OK;
    }
    case VT_ARRAY | VT_UI1:
        return VariantToBuffer(varIn, pguid, sizeof(GUID));
    default:
        return E_FAIL;
    }
}

HRESULT WINAPI PropVariantToGUID(REFPROPVARIANT ppropvar, GUID *guid)
{
    TRACE("(%p, %p)\n", ppropvar, guid);

    memset(guid, 0, sizeof(*guid));

    switch (ppropvar->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        return S_OK;

    case VT_CLSID:
        if (!ppropvar->puuid)
            return E_INVALIDARG;
        *guid = *ppropvar->puuid;
        return S_OK;

    case VT_BSTR:
        return propvar_parse_guid_w(ppropvar->bstrVal, SysStringLen(ppropvar->bstrVal), guid);

    case VT_LPWSTR:
        if (!ppropvar->pwszVal)
            return E_INVALIDARG;
        return propvar_parse_guid_w(ppropvar->pwszVal, wcslen(ppropvar->pwszVal), guid);

    case VT_LPSTR:
    {
        WCHAR buf[GUID_STR_LEN + 2];
        int len;
        if (!ppropvar->pszVal)
            return E_INVALIDARG;
        len = MultiByteToWideChar(CP_ACP, 0, ppropvar->pszVal, -1, buf, ARRAY_SIZE(buf));
        if (len <= 0)
            return E_INVALIDARG;
        return propvar_parse_guid_w(buf, len - 1, guid);
    }

    case VT_VECTOR | VT_UI1:
        return PropVariantToBuffer(ppropvar, guid, sizeof(GUID));

    case VT_ARRAY | VT_UI1:
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_UI1;
        V_ARRAY(&var) = ppropvar->parray;
        return VariantToGUID(&var, guid);
    }

    default:
        return E_INVALIDARG;
    }
}

HRESULT WINAPI PropVariantToFileTime(REFPROPVARIANT propvar, PSTIME_FLAGS flags, FILETIME *out)
{
    FILETIME utc;
    HRESULT hr;

    TRACE("(%p, %#x, %p)\n", propvar, flags, out);

    switch (propvar->vt)
    {
    case VT_FILETIME:
        utc = propvar->filetime;
        hr = S_OK;
        break;
    case VT_DATE:
        hr = date_to_filetime(propvar->date, &utc);
        break;
    case VT_BSTR:
    case VT_LPSTR:
    case VT_LPWSTR:
    {
        PROPVARIANT tmp;
        hr = PropVariantChangeType(&tmp, propvar, 0, VT_FILETIME);
        if (SUCCEEDED(hr)) utc = tmp.filetime;
        break;
    }
    default:
        return E_INVALIDARG;
    }

    if (FAILED(hr))
    {
        memset(out, 0, sizeof(*out));
        return hr;
    }

    if (flags & PSTF_LOCAL)
    {
        hr = filetime_utc_to_local(&utc, out);
        if (FAILED(hr))
            memset(out, 0, sizeof(*out));
        return hr;
    }

    *out = utc;
    return S_OK;
}

HRESULT WINAPI VariantToFileTime(REFVARIANT varIn, PSTIME_FLAGS stfOut, FILETIME *pftOut)
{
    PROPVARIANT pv;
    HRESULT hr;

    TRACE("(%p, %#x, %p)\n", varIn, stfOut, pftOut);

    if (V_VT(varIn) != VT_DATE && V_VT(varIn) != VT_BSTR)
        return E_INVALIDARG;

    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr))
        return hr;

    hr = PropVariantToFileTime(&pv, stfOut, pftOut);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToDosDateTime(REFVARIANT varIn, WORD *pwDate, WORD *pwTime)
{
    TRACE("(%p, %p, %p)\n", varIn, pwDate, pwTime);

    *pwDate = 0;
    *pwTime = 0;

    if (V_VT(varIn) == VT_DATE)
        return VariantTimeToDosDateTime(V_DATE(varIn), pwDate, pwTime) ? S_OK : E_INVALIDARG;

    if (V_VT(varIn) == VT_BSTR)
    {
        FILETIME ft;
        PROPVARIANT pv;
        VARIANT dateVar;
        HRESULT hr;

        hr = VariantToFileTime(varIn, PSTF_UTC, &ft);
        if (FAILED(hr)) return hr;

        pv.vt = VT_FILETIME;
        pv.filetime = ft;
        hr = PropVariantToVariant(&pv, &dateVar);
        if (FAILED(hr)) return hr;

        hr = VariantTimeToDosDateTime(V_DATE(&dateVar), pwDate, pwTime) ? S_OK : E_INVALIDARG;
        VariantClear(&dateVar);
        return hr;
    }

    return E_INVALIDARG;
}

HRESULT WINAPI PropVariantToStrRet(REFPROPVARIANT propvar, STRRET *pstrret)
{
    HRESULT hr;

    TRACE("(%p, %p)\n", propvar, pstrret);

    if (propvar->vt == VT_LPWSTR)
    {
        pstrret->uType = STRRET_WSTR;
        return SHStrDupW(propvar->pwszVal ? propvar->pwszVal : L"", &pstrret->pOleStr);
    }

    if (propvar->vt == VT_BSTR)
    {
        pstrret->uType = STRRET_WSTR;
        return SHStrDupW(propvar->bstrVal ? propvar->bstrVal : L"", &pstrret->pOleStr);
    }

    {
        BSTR bstr = NULL;
        hr = PropVariantToBSTR(propvar, &bstr);
        if (FAILED(hr)) return hr;
        pstrret->uType = STRRET_WSTR;
        hr = SHStrDupW(bstr ? bstr : L"", &pstrret->pOleStr);
        SysFreeString(bstr);
        return hr;
    }
}

HRESULT WINAPI VariantToStrRet(REFVARIANT varIn, STRRET *pstrret)
{
    TRACE("(%p, %p)\n", varIn, pstrret);

    if (V_VT(varIn) != VT_BSTR)
        return E_INVALIDARG;

    pstrret->uType = STRRET_WSTR;
    return SHStrDupW(V_BSTR(varIn) ? V_BSTR(varIn) : L"", &pstrret->pOleStr);
}

/* =========================================================================
 * VariantTo* scalar conversions
 * ========================================================================= */

HRESULT WINAPI VariantToBoolean(REFVARIANT varIn, BOOL *pfRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    TRACE("(%p, %p)\n", varIn, pfRet);

    *pfRet = FALSE;
    if (V_VT(varIn) == VT_BOOL)
    {
        *pfRet = (V_BOOL(varIn) == VARIANT_TRUE);
        return S_OK;
    }

    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToBoolean(&pv, pfRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToInt16(REFVARIANT varIn, SHORT *piRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    if (V_VT(varIn) == VT_I2) { *piRet = V_I2(varIn); return S_OK; }
    *piRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToInt16(&pv, piRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToUInt16(REFVARIANT varIn, USHORT *puiRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    if (V_VT(varIn) == VT_UI2) { *puiRet = V_UI2(varIn); return S_OK; }
    *puiRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToUInt16(&pv, puiRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToInt32(REFVARIANT varIn, LONG *plRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    if (V_VT(varIn) == VT_I4)  { *plRet = V_I4(varIn); return S_OK; }
    if (V_VT(varIn) == VT_I2)  { *plRet = V_I2(varIn); return S_OK; }
    if (V_VT(varIn) == VT_UI2) { *plRet = V_UI2(varIn); return S_OK; }
    *plRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToInt32(&pv, plRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToUInt32(REFVARIANT varIn, ULONG *pulRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    if (V_VT(varIn) == VT_UI4) { *pulRet = V_UI4(varIn); return S_OK; }
    if (V_VT(varIn) == VT_UI2) { *pulRet = V_UI2(varIn); return S_OK; }
    *pulRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToUInt32(&pv, pulRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToInt64(REFVARIANT varIn, LONGLONG *pllRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    switch (V_VT(varIn))
    {
    case VT_I8:  *pllRet = V_I8(varIn); return S_OK;
    case VT_I4:  *pllRet = V_I4(varIn); return S_OK;
    case VT_UI4: *pllRet = V_UI4(varIn); return S_OK;
    case VT_I2:  *pllRet = V_I2(varIn); return S_OK;
    case VT_UI2: *pllRet = V_UI2(varIn); return S_OK;
    }
    *pllRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToInt64(&pv, pllRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToUInt64(REFVARIANT varIn, ULONGLONG *pullRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    switch (V_VT(varIn))
    {
    case VT_UI8: *pullRet = V_UI8(varIn); return S_OK;
    case VT_UI4: *pullRet = V_UI4(varIn); return S_OK;
    case VT_UI2: *pullRet = V_UI2(varIn); return S_OK;
    }
    *pullRet = 0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToUInt64(&pv, pullRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToDouble(REFVARIANT varIn, DOUBLE *pdblRet)
{
    PROPVARIANT pv;
    HRESULT hr;

    if (V_VT(varIn) == VT_R8) { *pdblRet = V_R8(varIn); return S_OK; }
    if (V_VT(varIn) == VT_R4) { *pdblRet = (DOUBLE)V_R4(varIn); return S_OK; }
    *pdblRet = 0.0;
    hr = VariantToPropVariant(varIn, &pv);
    if (FAILED(hr)) return hr;
    hr = PropVariantToDouble(&pv, pdblRet);
    PropVariantClear(&pv);
    return hr;
}

HRESULT WINAPI VariantToStringAlloc(REFVARIANT varIn, PWSTR *ppszBuf)
{
    HRESULT hr;

    TRACE("(%p, %p) vt=%#x\n", varIn, ppszBuf, varIn ? V_VT(varIn) : 0);

    *ppszBuf = NULL;

    if (V_VT(varIn) == VT_EMPTY || V_VT(varIn) == VT_NULL)
    {
        *ppszBuf = cotask_strdup(L"");
        return *ppszBuf ? S_OK : E_OUTOFMEMORY;
    }

    if (V_VT(varIn) == VT_BSTR)
    {
        *ppszBuf = cotask_strdup(V_BSTR(varIn) ? V_BSTR(varIn) : L"");
        return *ppszBuf ? S_OK : E_OUTOFMEMORY;
    }

    if (V_VT(varIn) & VT_ARRAY)
    {
        SAFEARRAY *psa = V_ARRAY(varIn);
        VARTYPE base = V_VT(varIn) & ~VT_ARRAY;
        ULONG count = 0, i;
        WCHAR **parts;

        if (!vector_type_supports_string_join(base))
            return TYPE_E_TYPEMISMATCH;

        hr = safearray_get_1d_count(psa, &count, NULL);
        if (FAILED(hr)) return hr;

        if (count == 0)
        {
            *ppszBuf = cotask_strdup(L"");
            return *ppszBuf ? S_OK : E_OUTOFMEMORY;
        }

        parts = calloc(count, sizeof(WCHAR *));
        if (!parts)
            return E_OUTOFMEMORY;

        for (i = 0; i < count; i++)
        {
            VARIANT elem;
            hr = InitVariantFromVariantArrayElem(varIn, i, &elem);
            if (SUCCEEDED(hr))
            {
                hr = VariantToStringAlloc(&elem, &parts[i]);
                VariantClear(&elem);
            }
            if (FAILED(hr))
                break;
        }

        if (SUCCEEDED(hr))
            hr = join_wide_strings(parts, count, ppszBuf);

        for (i = 0; i < count; i++)
            CoTaskMemFree(parts[i]);
        free(parts);
        return hr;
    }

    {
        PROPVARIANT pv;
        hr = VariantToPropVariant(varIn, &pv);
        if (FAILED(hr)) return hr;
        hr = PropVariantToStringAlloc(&pv, ppszBuf);
        PropVariantClear(&pv);
        return hr;
    }
}

HRESULT WINAPI VariantToString(REFVARIANT var, PWSTR ret, UINT cch)
{
    WCHAR *str = NULL;
    HRESULT hr;

    TRACE("(%p, %p, %u)\n", var, ret, cch);

    *ret = 0;

    if (!cch || cch > 0x7fffffff)
        return E_INVALIDARG;

    hr = VariantToStringAlloc(var, &str);
    if (SUCCEEDED(hr))
    {
        if (wcslen(str) >= cch)
            hr = STRSAFE_E_INSUFFICIENT_BUFFER;
        lstrcpynW(ret, str, cch);
        CoTaskMemFree(str);
    }

    return hr;
}

/* =========================================================================
 * *WithDefault helpers
 * ========================================================================= */

BOOL WINAPI PropVariantToBooleanWithDefault(REFPROPVARIANT propvarIn, BOOL fDefault)
{
    BOOL ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToBoolean(propvarIn, &ret)))
        return ret;
    return fDefault;
}

SHORT WINAPI PropVariantToInt16WithDefault(REFPROPVARIANT propvarIn, SHORT iDefault)
{
    SHORT ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToInt16(propvarIn, &ret)))
        return ret;
    return iDefault;
}

USHORT WINAPI PropVariantToUInt16WithDefault(REFPROPVARIANT propvarIn, USHORT uiDefault)
{
    USHORT ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToUInt16(propvarIn, &ret)))
        return ret;
    return uiDefault;
}

LONG WINAPI PropVariantToInt32WithDefault(REFPROPVARIANT propvarIn, LONG lDefault)
{
    LONG ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToInt32(propvarIn, &ret)))
        return ret;
    return lDefault;
}

ULONG WINAPI PropVariantToUInt32WithDefault(REFPROPVARIANT propvarIn, ULONG ulDefault)
{
    ULONG ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToUInt32(propvarIn, &ret)))
        return ret;
    return ulDefault;
}

LONGLONG WINAPI PropVariantToInt64WithDefault(REFPROPVARIANT propvarIn, LONGLONG llDefault)
{
    LONGLONG ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToInt64(propvarIn, &ret)))
        return ret;
    return llDefault;
}

ULONGLONG WINAPI PropVariantToUInt64WithDefault(REFPROPVARIANT propvarIn, ULONGLONG ullDefault)
{
    ULONGLONG ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToUInt64(propvarIn, &ret)))
        return ret;
    return ullDefault;
}

DOUBLE WINAPI PropVariantToDoubleWithDefault(REFPROPVARIANT propvarIn, DOUBLE dblDefault)
{
    DOUBLE ret;
    if (propvarIn->vt != VT_EMPTY && SUCCEEDED(PropVariantToDouble(propvarIn, &ret)))
        return ret;
    return dblDefault;
}

PCWSTR WINAPI PropVariantToStringWithDefault(REFPROPVARIANT propvarIn, LPCWSTR pszDefault)
{
    if (propvarIn->vt == VT_LPWSTR)
        return propvarIn->pwszVal ? propvarIn->pwszVal : pszDefault;

    if (propvarIn->vt == VT_BSTR)
        return propvarIn->bstrVal ? propvarIn->bstrVal : L"";

    if (propvarIn->vt == (VT_BYREF | VT_BSTR))
        return (propvarIn->pbstrVal && *propvarIn->pbstrVal) ? *propvarIn->pbstrVal : L"";

    if (propvarIn->vt == (VT_BYREF | VT_VARIANT))
    {
        if (!propvarIn->pvarVal) return pszDefault;
        return VariantToStringWithDefault((const VARIANT *)propvarIn->pvarVal, pszDefault);
    }

    return pszDefault;
}

BOOL WINAPI VariantToBooleanWithDefault(REFVARIANT varIn, BOOL fDefault)
{
    BOOL ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToBoolean(varIn, &ret)))
        return ret;
    return fDefault;
}

SHORT WINAPI VariantToInt16WithDefault(REFVARIANT varIn, SHORT iDefault)
{
    SHORT ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToInt16(varIn, &ret)))
        return ret;
    return iDefault;
}

USHORT WINAPI VariantToUInt16WithDefault(REFVARIANT varIn, USHORT uiDefault)
{
    USHORT ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToUInt16(varIn, &ret)))
        return ret;
    return uiDefault;
}

LONG WINAPI VariantToInt32WithDefault(REFVARIANT varIn, LONG lDefault)
{
    LONG ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToInt32(varIn, &ret)))
        return ret;
    return lDefault;
}

ULONG WINAPI VariantToUInt32WithDefault(REFVARIANT varIn, ULONG ulDefault)
{
    ULONG ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToUInt32(varIn, &ret)))
        return ret;
    return ulDefault;
}

LONGLONG WINAPI VariantToInt64WithDefault(REFVARIANT varIn, LONGLONG llDefault)
{
    LONGLONG ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToInt64(varIn, &ret)))
        return ret;
    return llDefault;
}

ULONGLONG WINAPI VariantToUInt64WithDefault(REFVARIANT varIn, ULONGLONG ullDefault)
{
    ULONGLONG ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToUInt64(varIn, &ret)))
        return ret;
    return ullDefault;
}

DOUBLE WINAPI VariantToDoubleWithDefault(REFVARIANT varIn, DOUBLE dblDefault)
{
    DOUBLE ret;
    if (V_VT(varIn) != VT_EMPTY && SUCCEEDED(VariantToDouble(varIn, &ret)))
        return ret;
    return dblDefault;
}

PCWSTR WINAPI VariantToStringWithDefault(REFVARIANT pvar, LPCWSTR default_value)
{
    const VARIANT *var = pvar;

    TRACE("%s, %s.\n", debugstr_variant(var), debugstr_w(default_value));

    if (V_VT(var) == (VT_BYREF | VT_VARIANT))
    {
        if (!V_VARIANTREF(var)) return default_value;
        var = V_VARIANTREF(var);
    }
    if (V_VT(var) == (VT_BYREF | VT_BSTR) || V_VT(var) == VT_BSTR)
    {
        BSTR ret = V_ISBYREF(var) ? (V_BSTRREF(var) ? *V_BSTRREF(var) : NULL) : V_BSTR(var);
        return ret ? ret : L"";
    }

    return default_value;
}

/* =========================================================================
 * InitPropVariantFrom* (all 19 exports)
 * ========================================================================= */

HRESULT WINAPI InitPropVariantFromFileTime(const FILETIME *pftIn, PROPVARIANT *ppropvar)
{
    TRACE("(%p, %p)\n", pftIn, ppropvar);

    ppropvar->vt = VT_FILETIME;
    ppropvar->filetime = *pftIn;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromCLSID(REFCLSID clsid, PROPVARIANT *ppropvar)
{
    TRACE("(%s, %p)\n", debugstr_guid(clsid), ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    ppropvar->puuid = CoTaskMemAlloc(sizeof(*ppropvar->puuid));
    if (!ppropvar->puuid)
        return E_OUTOFMEMORY;

    ppropvar->vt = VT_CLSID;
    *ppropvar->puuid = *clsid;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromBuffer(const VOID *pv, UINT cb, PROPVARIANT *ppropvar)
{
    TRACE("(%p, %u, %p)\n", pv, cb, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    ppropvar->caub.pElems = CoTaskMemAlloc(cb);
    if (!ppropvar->caub.pElems)
        return E_OUTOFMEMORY;

    if (cb > 0)
    {
        if (pv)
            memcpy(ppropvar->caub.pElems, pv, cb);
        else
            memset(ppropvar->caub.pElems, 0, cb);
    }
    ppropvar->vt = VT_VECTOR | VT_UI1;
    ppropvar->caub.cElems = cb;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromGUIDAsString(REFGUID guid, PROPVARIANT *ppropvar)
{
    TRACE("(%p, %p)\n", guid, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    if (!guid)
        return E_FAIL;

    ppropvar->pwszVal = CoTaskMemAlloc((GUID_STR_LEN + 1) * sizeof(WCHAR));
    if (!ppropvar->pwszVal)
        return E_OUTOFMEMORY;

    if (!StringFromGUID2(guid, ppropvar->pwszVal, GUID_STR_LEN + 1))
    {
        CoTaskMemFree(ppropvar->pwszVal);
        ppropvar->pwszVal = NULL;
        return E_FAIL;
    }
    ppropvar->vt = VT_LPWSTR;
    return S_OK;
}

static HRESULT init_propvar_numeric_vector(const void *src, ULONG count, size_t elemsize,
                                           VARTYPE base_vt, PROPVARIANT *ppropvar)
{
    SIZE_T cb;
    void *buf;

    memset(ppropvar, 0, sizeof(*ppropvar));
    if (count > ((ULONG)-1) / elemsize)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    cb = (SIZE_T)count * elemsize;
    buf = CoTaskMemAlloc(cb);
    if (!buf)
        return E_OUTOFMEMORY;

    if (cb > 0)
    {
        if (src)
            memcpy(buf, src, cb);
        else
            memset(buf, 0, cb);
    }

    ppropvar->vt = VT_VECTOR | base_vt;
    ppropvar->caub.cElems = count;
    ppropvar->caub.pElems = buf;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromBooleanVector(const BOOL *prgf, ULONG cElems, PROPVARIANT *ppropvar)
{
    VARIANT_BOOL *buf;
    ULONG i;

    TRACE("(%p, %lu, %p)\n", prgf, cElems, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    if (cElems > ((ULONG)-1) / sizeof(VARIANT_BOOL))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    buf = CoTaskMemAlloc(cElems * sizeof(VARIANT_BOOL));
    if (!buf)
        return E_OUTOFMEMORY;

    for (i = 0; i < cElems; i++)
        buf[i] = (prgf && prgf[i]) ? VARIANT_TRUE : VARIANT_FALSE;

    ppropvar->vt = VT_VECTOR | VT_BOOL;
    ppropvar->cabool.cElems = cElems;
    ppropvar->cabool.pElems = buf;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromInt16Vector(const SHORT *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(SHORT), VT_I2, ppropvar);
}

HRESULT WINAPI InitPropVariantFromUInt16Vector(const USHORT *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(USHORT), VT_UI2, ppropvar);
}

HRESULT WINAPI InitPropVariantFromInt32Vector(const LONG *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(LONG), VT_I4, ppropvar);
}

HRESULT WINAPI InitPropVariantFromUInt32Vector(const ULONG *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(ULONG), VT_UI4, ppropvar);
}

HRESULT WINAPI InitPropVariantFromInt64Vector(const LONGLONG *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(LONGLONG), VT_I8, ppropvar);
}

HRESULT WINAPI InitPropVariantFromUInt64Vector(const ULONGLONG *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(ULONGLONG), VT_UI8, ppropvar);
}

HRESULT WINAPI InitPropVariantFromDoubleVector(const DOUBLE *prgn, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgn, cElems, sizeof(DOUBLE), VT_R8, ppropvar);
}

HRESULT WINAPI InitPropVariantFromFileTimeVector(const FILETIME *prgft, ULONG cElems, PROPVARIANT *ppropvar)
{
    return init_propvar_numeric_vector(prgft, cElems, sizeof(FILETIME), VT_FILETIME, ppropvar);
}

HRESULT WINAPI InitPropVariantFromStringVector(PCWSTR *strs, ULONG count, PROPVARIANT *ppropvar)
{
    ULONG i;

    TRACE("(%p, %lu, %p)\n", strs, count, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    if (count > ((ULONG)-1) / sizeof(LPWSTR))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    ppropvar->calpwstr.pElems = CoTaskMemAlloc(count * sizeof(LPWSTR));
    if (!ppropvar->calpwstr.pElems)
        return E_OUTOFMEMORY;

    if (count)
        memset(ppropvar->calpwstr.pElems, 0, count * sizeof(LPWSTR));

    ppropvar->vt = VT_LPWSTR | VT_VECTOR;
    ppropvar->calpwstr.cElems = 0;

    if (strs)
    {
        for (i = 0; i < count; ++i)
        {
            if (!strs[i])
            {
                PropVariantClear(ppropvar);
                memset(ppropvar, 0, sizeof(*ppropvar));
                return E_INVALIDARG;
            }
            ppropvar->calpwstr.pElems[i] = cotask_strdup(strs[i]);
            if (!ppropvar->calpwstr.pElems[i])
            {
                PropVariantClear(ppropvar);
                memset(ppropvar, 0, sizeof(*ppropvar));
                return E_OUTOFMEMORY;
            }
            ppropvar->calpwstr.cElems++;
        }
    }
    else
    {
        ppropvar->calpwstr.cElems = count;
    }

    return S_OK;
}

HRESULT WINAPI InitPropVariantFromStringAsVector(PCWSTR psz, PROPVARIANT *ppropvar)
{
    WCHAR *copy, *tok, *next;
    WCHAR **items = NULL;
    ULONG count = 0, cap = 0, i;
    HRESULT hr = S_OK;

    TRACE("(%s, %p)\n", debugstr_w(psz), ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    if (!psz)
        return S_OK;

    copy = wcsdup(psz);
    if (!copy)
        return E_OUTOFMEMORY;

    tok = copy;
    while (tok)
    {
        next = wcschr(tok, ';');
        if (next)
            *next++ = 0;

        StrTrimW(tok, L" ");
        if (*tok)
        {
            if (count == cap)
            {
                ULONG new_cap = cap ? cap * 2 : 4;
                WCHAR **new_items = realloc(items, new_cap * sizeof(WCHAR *));
                if (!new_items)
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                items = new_items;
                cap = new_cap;
            }
            items[count] = cotask_strdup(tok);
            if (!items[count])
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            count++;
        }
        tok = next;
    }

    free(copy);

    if (FAILED(hr))
    {
        for (i = 0; i < count; i++)
            CoTaskMemFree(items[i]);
        free(items);
        return hr;
    }

    ppropvar->vt = VT_VECTOR | VT_LPWSTR;
    ppropvar->calpwstr.cElems = count;
    if (count == 0)
    {
        ppropvar->calpwstr.pElems = NULL;
        free(items);
        return S_OK;
    }

    ppropvar->calpwstr.pElems = CoTaskMemAlloc(count * sizeof(LPWSTR));
    if (!ppropvar->calpwstr.pElems)
    {
        for (i = 0; i < count; i++)
            CoTaskMemFree(items[i]);
        free(items);
        memset(ppropvar, 0, sizeof(*ppropvar));
        return E_OUTOFMEMORY;
    }
    memcpy(ppropvar->calpwstr.pElems, items, count * sizeof(LPWSTR));
    free(items);
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromResource(HINSTANCE hinst, UINT id, PROPVARIANT *ppropvar)
{
    WCHAR buf[1024];
    int len;

    TRACE("(%p, %u, %p)\n", hinst, id, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    buf[0] = 0;
    len = LoadStringW(hinst, id, buf, ARRAY_SIZE(buf));
    if (len <= 0)
        buf[0] = 0;

    ppropvar->pwszVal = cotask_strdup(buf);
    if (!ppropvar->pwszVal)
        return E_OUTOFMEMORY;
    ppropvar->vt = VT_LPWSTR;
    return S_OK;
}

HRESULT WINAPI InitPropVariantFromStrRet(STRRET *pstrret, PCUITEMID_CHILD pidl, PROPVARIANT *ppropvar)
{
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", pstrret, pidl, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));
    hr = StrRetToStrW(pstrret, pidl, &ppropvar->pwszVal);
    if (SUCCEEDED(hr))
        ppropvar->vt = VT_LPWSTR;
    return hr;
}

HRESULT WINAPI InitPropVariantFromPropVariantVectorElem(REFPROPVARIANT propvarIn, ULONG iElem,
                                                        PROPVARIANT *ppropvar)
{
    ULONG count;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", propvarIn, iElem, ppropvar);

    memset(ppropvar, 0, sizeof(*ppropvar));

    if (!propvar_is_valid(propvarIn))
        return E_INVALIDARG;

    count = PropVariantGetElementCount(propvarIn);
    if (iElem >= count)
        return E_INVALIDARG;

    if (propvarIn->vt & VT_VECTOR)
    {
        PROPVARIANT elem;
        VARTYPE base = propvarIn->vt & ~VT_VECTOR;

        hr = vector_get_shallow_elem(propvarIn, iElem, &elem);
        if (FAILED(hr)) return hr;

        switch (base)
        {
        case VT_LPWSTR:
        case VT_BSTR:
            ppropvar->pwszVal = cotask_strdup(elem.pwszVal ? elem.pwszVal : L"");
            if (!ppropvar->pwszVal) return E_OUTOFMEMORY;
            ppropvar->vt = VT_LPWSTR;
            return S_OK;
        case VT_LPSTR:
            return PropVariantChangeType(ppropvar, &elem, 0, VT_LPWSTR);
        case VT_CLSID:
            return InitPropVariantFromCLSID(elem.puuid, ppropvar);
        case VT_VARIANT:
            return PropVariantCopy(ppropvar, &elem);
        case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
        case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
        case VT_R4: case VT_R8: case VT_DATE: case VT_BOOL:
        case VT_FILETIME: case VT_CY: case VT_ERROR:
            *ppropvar = elem;
            return S_OK;
        default:
            return E_INVALIDARG;
        }
    }

    if (propvarIn->vt & VT_ARRAY)
    {
        VARIANT src_var, elem_var;
        hr = PropVariantToVariant(propvarIn, &src_var);
        if (FAILED(hr)) return hr;
        hr = InitVariantFromVariantArrayElem(&src_var, iElem, &elem_var);
        VariantClear(&src_var);
        if (FAILED(hr)) return hr;
        if (V_VT(&elem_var) == VT_BSTR)
        {
            ppropvar->pwszVal = cotask_strdup(V_BSTR(&elem_var) ? V_BSTR(&elem_var) : L"");
            VariantClear(&elem_var);
            if (!ppropvar->pwszVal) return E_OUTOFMEMORY;
            ppropvar->vt = VT_LPWSTR;
            return S_OK;
        }
        hr = VariantToPropVariant(&elem_var, ppropvar);
        VariantClear(&elem_var);
        return hr;
    }

    /* Scalar (iElem == 0) */
    if (propvarIn->vt == VT_BSTR || propvarIn->vt == VT_LPSTR)
        return PropVariantChangeType(ppropvar, propvarIn, 0, VT_LPWSTR);

    return PropVariantCopy(ppropvar, propvarIn);
}

HRESULT WINAPI InitPropVariantVectorFromPropVariant(REFPROPVARIANT propvarSingle,
                                                    PROPVARIANT *ppropvarVector)
{
    TRACE("(%p, %p)\n", propvarSingle, ppropvarVector);

    memset(ppropvarVector, 0, sizeof(*ppropvarVector));

    switch (propvarSingle->vt)
    {
    case VT_I2:       return InitPropVariantFromInt16Vector(&propvarSingle->iVal, 1, ppropvarVector);
    case VT_UI2:      return InitPropVariantFromUInt16Vector(&propvarSingle->uiVal, 1, ppropvarVector);
    case VT_I4:       return InitPropVariantFromInt32Vector(&propvarSingle->lVal, 1, ppropvarVector);
    case VT_UI4:      return InitPropVariantFromUInt32Vector(&propvarSingle->ulVal, 1, ppropvarVector);
    case VT_I8:       return InitPropVariantFromInt64Vector(&propvarSingle->hVal.QuadPart, 1, ppropvarVector);
    case VT_UI8:      return InitPropVariantFromUInt64Vector(&propvarSingle->uhVal.QuadPart, 1, ppropvarVector);
    case VT_R8:       return InitPropVariantFromDoubleVector(&propvarSingle->dblVal, 1, ppropvarVector);
    case VT_DATE:     return init_propvar_numeric_vector(&propvarSingle->date, 1, sizeof(DATE), VT_DATE, ppropvarVector);
    case VT_FILETIME: return InitPropVariantFromFileTimeVector(&propvarSingle->filetime, 1, ppropvarVector);
    case VT_BOOL:
    {
        BOOL b = (propvarSingle->boolVal != VARIANT_FALSE);
        return InitPropVariantFromBooleanVector(&b, 1, ppropvarVector);
    }
    case VT_BSTR:
    case VT_LPWSTR:
        return InitPropVariantFromStringAsVector(propvarSingle->pwszVal, ppropvarVector);
    default:
        return E_FAIL;
    }
}

/* =========================================================================
 * InitVariantFrom* (all 16 exports)
 * ========================================================================= */

HRESULT WINAPI InitVariantFromBuffer(const VOID *pv, UINT cb, VARIANT *pvar)
{
    SAFEARRAY *arr;
    void *data;
    HRESULT hres;

    TRACE("(%p, %u, %p)\n", pv, cb, pvar);

    VariantInit(pvar);
    arr = SafeArrayCreateVector(VT_UI1, 0, cb);
    if (!arr)
        return E_OUTOFMEMORY;

    if (cb > 0 && pv)
    {
        hres = SafeArrayAccessData(arr, &data);
        if (FAILED(hres))
        {
            SafeArrayDestroy(arr);
            return hres;
        }
        memcpy(data, pv, cb);
        hres = SafeArrayUnaccessData(arr);
        if (FAILED(hres))
        {
            SafeArrayDestroy(arr);
            return hres;
        }
    }

    V_VT(pvar) = VT_ARRAY | VT_UI1;
    V_ARRAY(pvar) = arr;
    return S_OK;
}

HRESULT WINAPI InitVariantFromFileTime(const FILETIME *ft, VARIANT *var)
{
    DOUBLE date;
    HRESULT hr;

    TRACE("(%p, %p)\n", ft, var);

    VariantInit(var);
    hr = filetime_to_date(ft, &date, E_INVALIDARG);
    if (FAILED(hr))
        return hr;

    V_VT(var) = VT_DATE;
    V_DATE(var) = date;
    return S_OK;
}

HRESULT WINAPI InitVariantFromGUIDAsString(REFGUID guid, VARIANT *pvar)
{
    TRACE("(%p, %p)\n", guid, pvar);

    VariantInit(pvar);
    if (!guid)
        return E_FAIL;

    V_BSTR(pvar) = SysAllocStringLen(NULL, GUID_STR_LEN);
    if (!V_BSTR(pvar))
        return E_OUTOFMEMORY;

    StringFromGUID2(guid, V_BSTR(pvar), GUID_STR_LEN + 1);
    V_VT(pvar) = VT_BSTR;
    return S_OK;
}

static HRESULT init_variant_numeric_array(const void *src, ULONG count, size_t elemsize,
                                          VARTYPE elem_vt, VARIANT *pvar)
{
    SAFEARRAY *psa;
    ULONG i;
    HRESULT hr;

    VariantInit(pvar);
    psa = SafeArrayCreateVector(elem_vt, 0, count);
    if (!psa)
        return E_OUTOFMEMORY;

    if (src)
    {
        for (i = 0; i < count; i++)
        {
            LONG idx = (LONG)i;
            hr = SafeArrayPutElement(psa, &idx, (BYTE *)src + i * elemsize);
            if (FAILED(hr))
            {
                SafeArrayDestroy(psa);
                return hr;
            }
        }
    }

    V_VT(pvar) = VT_ARRAY | elem_vt;
    V_ARRAY(pvar) = psa;
    return S_OK;
}

HRESULT WINAPI InitVariantFromBooleanArray(const BOOL *prgf, ULONG cElems, VARIANT *pvar)
{
    SAFEARRAY *psa;
    ULONG i;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", prgf, cElems, pvar);

    VariantInit(pvar);
    psa = SafeArrayCreateVector(VT_BOOL, 0, cElems);
    if (!psa)
        return E_OUTOFMEMORY;

    if (prgf)
    {
        for (i = 0; i < cElems; i++)
        {
            LONG idx = (LONG)i;
            VARIANT_BOOL vb = prgf[i] ? VARIANT_TRUE : VARIANT_FALSE;
            hr = SafeArrayPutElement(psa, &idx, &vb);
            if (FAILED(hr))
            {
                SafeArrayDestroy(psa);
                return hr;
            }
        }
    }

    V_VT(pvar) = VT_ARRAY | VT_BOOL;
    V_ARRAY(pvar) = psa;
    return S_OK;
}

HRESULT WINAPI InitVariantFromInt16Array(const SHORT *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(SHORT), VT_I2, pvar);
}

HRESULT WINAPI InitVariantFromUInt16Array(const USHORT *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(USHORT), VT_UI2, pvar);
}

HRESULT WINAPI InitVariantFromInt32Array(const LONG *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(LONG), VT_I4, pvar);
}

HRESULT WINAPI InitVariantFromUInt32Array(const ULONG *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(ULONG), VT_UI4, pvar);
}

HRESULT WINAPI InitVariantFromInt64Array(const LONGLONG *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(LONGLONG), VT_I8, pvar);
}

HRESULT WINAPI InitVariantFromUInt64Array(const ULONGLONG *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(ULONGLONG), VT_UI8, pvar);
}

HRESULT WINAPI InitVariantFromDoubleArray(const DOUBLE *prgn, ULONG cElems, VARIANT *pvar)
{
    return init_variant_numeric_array(prgn, cElems, sizeof(DOUBLE), VT_R8, pvar);
}

HRESULT WINAPI InitVariantFromFileTimeArray(const FILETIME *prgft, ULONG cElems, VARIANT *pvar)
{
    SAFEARRAY *psa;
    ULONG i;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", prgft, cElems, pvar);

    VariantInit(pvar);
    psa = SafeArrayCreateVector(VT_DATE, 0, cElems);
    if (!psa)
        return E_OUTOFMEMORY;

    if (prgft)
    {
        for (i = 0; i < cElems; i++)
        {
            LONG idx = (LONG)i;
            DOUBLE date;
            hr = filetime_to_date(&prgft[i], &date, E_INVALIDARG);
            if (SUCCEEDED(hr))
                hr = SafeArrayPutElement(psa, &idx, &date);
            if (FAILED(hr))
            {
                SafeArrayDestroy(psa);
                return hr;
            }
        }
    }

    V_VT(pvar) = VT_ARRAY | VT_DATE;
    V_ARRAY(pvar) = psa;
    return S_OK;
}

HRESULT WINAPI InitVariantFromStringArray(PCWSTR *prgsz, ULONG cElems, VARIANT *pvar)
{
    SAFEARRAY *psa;
    ULONG i;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", prgsz, cElems, pvar);

    VariantInit(pvar);
    psa = SafeArrayCreateVector(VT_BSTR, 0, cElems);
    if (!psa)
        return E_OUTOFMEMORY;

    for (i = 0; i < cElems; i++)
    {
        LONG idx = (LONG)i;
        const WCHAR *s = (prgsz && prgsz[i]) ? prgsz[i] : L"";
        BSTR bstr = SysAllocString(s);
        if (!bstr)
        {
            SafeArrayDestroy(psa);
            return E_OUTOFMEMORY;
        }
        hr = SafeArrayPutElement(psa, &idx, bstr);
        SysFreeString(bstr);
        if (FAILED(hr))
        {
            SafeArrayDestroy(psa);
            return hr;
        }
    }

    V_VT(pvar) = VT_ARRAY | VT_BSTR;
    V_ARRAY(pvar) = psa;
    return S_OK;
}

HRESULT WINAPI InitVariantFromResource(HINSTANCE hinst, UINT id, VARIANT *pvar)
{
    HRSRC hrsrc;
    HGLOBAL hglob;
    const WCHAR *ptr;
    DWORD size;
    UINT idx, i;

    TRACE("(%p, %u, %p)\n", hinst, id, pvar);

    VariantInit(pvar);

    hrsrc = FindResourceExW(hinst, (LPCWSTR)RT_STRING, MAKEINTRESOURCEW((id >> 4) + 1), 0);
    if (!hrsrc)
        return HRESULT_FROM_WIN32(GetLastError());

    hglob = LoadResource(hinst, hrsrc);
    if (!hglob)
        return HRESULT_FROM_WIN32(GetLastError());

    ptr = LockResource(hglob);
    size = SizeofResource(hinst, hrsrc);
    if (!ptr || size < 2)
        return E_FAIL;

    idx = id & 0xf;
    for (i = 0; i < idx; i++)
    {
        WORD slen;
        if (size < sizeof(WORD))
            return E_FAIL;
        slen = *ptr++;
        size -= sizeof(WORD);
        if (size < (DWORD)slen * sizeof(WCHAR))
            return E_FAIL;
        ptr += slen;
        size -= slen * sizeof(WCHAR);
    }

    if (size < sizeof(WORD))
        return E_FAIL;
    {
        WORD slen = *ptr++;
        size -= sizeof(WORD);
        if (size < (DWORD)slen * sizeof(WCHAR))
            return E_FAIL;
        if (slen == 0)
            return E_FAIL;
        V_BSTR(pvar) = SysAllocStringLen(ptr, slen);
        if (!V_BSTR(pvar))
            return E_OUTOFMEMORY;
        V_VT(pvar) = VT_BSTR;
    }
    return S_OK;
}

HRESULT WINAPI InitVariantFromStrRet(STRRET *pstrret, PCUITEMID_CHILD pidl, VARIANT *pvar)
{
    WCHAR buf[1024];
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", pstrret, pidl, pvar);

    VariantInit(pvar);
    hr = StrRetToBufW(pstrret, pidl, buf, ARRAY_SIZE(buf));
    if (FAILED(hr))
        return hr;

    V_BSTR(pvar) = SysAllocString(buf);
    if (!V_BSTR(pvar))
        return E_OUTOFMEMORY;
    V_VT(pvar) = VT_BSTR;
    return S_OK;
}

HRESULT WINAPI InitVariantFromVariantArrayElem(REFVARIANT varIn, ULONG iElem, VARIANT *pvar)
{
    ULONG count;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", varIn, iElem, pvar);

    VariantInit(pvar);
    if (!variant_is_valid(varIn))
        return E_INVALIDARG;

    count = VariantGetElementCount(varIn);
    if (iElem >= count)
        return E_INVALIDARG;

    if ((V_VT(varIn) & 0xf000) == 0)
        return VariantCopy(pvar, varIn);

    if (V_VT(varIn) & VT_ARRAY)
    {
        SAFEARRAY *psa = V_ARRAY(varIn);
        VARTYPE base = V_VT(varIn) & ~VT_ARRAY;
        LONG lbound = 0, idx;

        hr = safearray_get_1d_count(psa, &count, &lbound);
        if (FAILED(hr)) return E_INVALIDARG;
        idx = lbound + (LONG)iElem;

        switch (base)
        {
        case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
        case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
        case VT_R4: case VT_R8: case VT_DATE: case VT_BOOL:
            hr = SafeArrayGetElement(psa, &idx, &V_I4(pvar));
            if (SUCCEEDED(hr)) V_VT(pvar) = base;
            return hr;
        case VT_BSTR:
        {
            BSTR bstr = NULL;
            hr = SafeArrayGetElement(psa, &idx, &bstr);
            if (FAILED(hr)) return hr;
            V_VT(pvar) = VT_BSTR;
            V_BSTR(pvar) = bstr;
            return S_OK;
        }
        case VT_VARIANT:
            return SafeArrayGetElement(psa, &idx, pvar);
        default:
            return E_INVALIDARG;
        }
    }

    return E_INVALIDARG;
}

/* =========================================================================
 * PropVariantGet* (11 exports) & VariantGet* (10 exports)
 * ========================================================================= */

ULONG WINAPI PropVariantGetElementCount(REFPROPVARIANT propvar)
{
    ULONG count = 0;

    if (!propvar || !is_valid_propvar_vt(propvar->vt))
        return 0;

    if (propvar->vt == VT_EMPTY || propvar->vt == VT_NULL)
        return 0;

    if (propvar->vt & VT_VECTOR)
        return propvar->caub.cElems;

    if (propvar->vt & VT_ARRAY)
    {
        if (SUCCEEDED(safearray_get_1d_count(propvar->parray, &count, NULL)))
            return count;
        return 0;
    }

    return 1;
}

ULONG WINAPI VariantGetElementCount(REFVARIANT varIn)
{
    ULONG count = 0;

    if (!variant_is_valid(varIn))
        return 0;

    if (V_VT(varIn) == VT_EMPTY || V_VT(varIn) == VT_NULL)
        return 0;

    if (V_VT(varIn) & VT_ARRAY)
    {
        if (SUCCEEDED(safearray_get_1d_count(V_ARRAY(varIn), &count, NULL)))
            return count;
        return 0;
    }

    return 1;
}

static HRESULT variant_get_fixed_elem(REFVARIANT var, ULONG iElem, VARTYPE target_vt, void *out)
{
    if (V_VT(var) == target_vt)
    {
        if (iElem != 0) return E_INVALIDARG;
        switch (target_vt)
        {
        case VT_BOOL: *(VARIANT_BOOL *)out = V_BOOL(var); return S_OK;
        case VT_I2:   *(SHORT *)out = V_I2(var); return S_OK;
        case VT_UI2:  *(USHORT *)out = V_UI2(var); return S_OK;
        case VT_I4:   *(LONG *)out = V_I4(var); return S_OK;
        case VT_UI4:  *(ULONG *)out = V_UI4(var); return S_OK;
        case VT_I8:   *(LONGLONG *)out = V_I8(var); return S_OK;
        case VT_UI8:  *(ULONGLONG *)out = V_UI8(var); return S_OK;
        case VT_R8:   *(DOUBLE *)out = V_R8(var); return S_OK;
        default:      return E_INVALIDARG;
        }
    }

    if (V_VT(var) == (VT_ARRAY | target_vt))
    {
        LONG idx = (LONG)iElem;
        if (!V_ARRAY(var) || SafeArrayGetDim(V_ARRAY(var)) != 1)
            return E_INVALIDARG;
        if (iElem >= V_ARRAY(var)->rgsabound[0].cElements)
            return E_INVALIDARG;
        return SafeArrayGetElement(V_ARRAY(var), &idx, out);
    }

    return E_INVALIDARG;
}

static HRESULT propvar_get_fixed_elem(REFPROPVARIANT propvar, ULONG iElem, VARTYPE target_vt,
                                      size_t elemsize, void *out)
{
    if (propvar->vt == target_vt)
    {
        if (iElem != 0) return E_INVALIDARG;
        memcpy(out, &propvar->lVal, elemsize);
        return S_OK;
    }

    if (propvar->vt == (VT_VECTOR | target_vt))
    {
        if (iElem >= propvar->caub.cElems || !propvar->caub.pElems)
            return E_INVALIDARG;
        memcpy(out, (const BYTE *)propvar->caub.pElems + iElem * elemsize, elemsize);
        return S_OK;
    }

    if (propvar->vt == (VT_ARRAY | target_vt) && target_vt != VT_FILETIME)
    {
        VARIANT var;
        V_VT(&var) = propvar->vt;
        V_ARRAY(&var) = propvar->parray;
        return variant_get_fixed_elem(&var, iElem, target_vt, out);
    }

    return E_INVALIDARG;
}

HRESULT WINAPI PropVariantGetBooleanElem(REFPROPVARIANT propvar, ULONG iElem, BOOL *pfVal)
{
    VARIANT_BOOL vb = VARIANT_FALSE;
    HRESULT hr = propvar_get_fixed_elem(propvar, iElem, VT_BOOL, sizeof(VARIANT_BOOL), &vb);
    if (SUCCEEDED(hr)) *pfVal = (vb != 0);
    return hr;
}

HRESULT WINAPI PropVariantGetInt16Elem(REFPROPVARIANT propvar, ULONG iElem, SHORT *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_I2, sizeof(SHORT), pnVal);
}

HRESULT WINAPI PropVariantGetUInt16Elem(REFPROPVARIANT propvar, ULONG iElem, USHORT *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_UI2, sizeof(USHORT), pnVal);
}

HRESULT WINAPI PropVariantGetInt32Elem(REFPROPVARIANT propvar, ULONG iElem, LONG *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_I4, sizeof(LONG), pnVal);
}

HRESULT WINAPI PropVariantGetUInt32Elem(REFPROPVARIANT propvar, ULONG iElem, ULONG *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_UI4, sizeof(ULONG), pnVal);
}

HRESULT WINAPI PropVariantGetInt64Elem(REFPROPVARIANT propvar, ULONG iElem, LONGLONG *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_I8, sizeof(LONGLONG), pnVal);
}

HRESULT WINAPI PropVariantGetUInt64Elem(REFPROPVARIANT propvar, ULONG iElem, ULONGLONG *pnVal)
{
    *pnVal = 0;
    return propvar_get_fixed_elem(propvar, iElem, VT_UI8, sizeof(ULONGLONG), pnVal);
}

HRESULT WINAPI PropVariantGetDoubleElem(REFPROPVARIANT propvar, ULONG iElem, DOUBLE *pnVal)
{
    *pnVal = 0.0;
    return propvar_get_fixed_elem(propvar, iElem, VT_R8, sizeof(DOUBLE), pnVal);
}

HRESULT WINAPI PropVariantGetFileTimeElem(REFPROPVARIANT propvar, ULONG iElem, FILETIME *pftVal)
{
    memset(pftVal, 0, sizeof(*pftVal));
    return propvar_get_fixed_elem(propvar, iElem, VT_FILETIME, sizeof(FILETIME), pftVal);
}

HRESULT WINAPI PropVariantGetStringElem(REFPROPVARIANT propvar, ULONG idx, WCHAR **ret)
{
    const WCHAR *wstr = NULL;
    BSTR bstr_alloc = NULL;

    TRACE("propvar %p, idx %lu, ret %p, propvar->vt %#x.\n", propvar, idx, ret, propvar ? propvar->vt : 0);

    *ret = NULL;
    switch (propvar->vt)
    {
    case VT_BSTR:
        if (idx != 0) return E_INVALIDARG;
        wstr = propvar->bstrVal;
        break;
    case VT_LPWSTR:
        if (idx != 0) return E_INVALIDARG;
        wstr = propvar->pwszVal;
        break;
    case VT_BSTR | VT_VECTOR:
        if (idx >= propvar->cabstr.cElems || !propvar->cabstr.pElems) return E_INVALIDARG;
        wstr = propvar->cabstr.pElems[idx];
        break;
    case VT_LPWSTR | VT_VECTOR:
        if (idx >= propvar->calpwstr.cElems || !propvar->calpwstr.pElems) return E_INVALIDARG;
        wstr = propvar->calpwstr.pElems[idx];
        break;
    case VT_BSTR | VT_ARRAY:
    {
        LONG l = idx;
        HRESULT hr;

        if (!propvar->parray || SafeArrayGetDim(propvar->parray) != 1) return E_INVALIDARG;
        /* native ignores lower-bound when checking upper bound */
        if (idx >= propvar->parray->rgsabound[0].cElements) return E_INVALIDARG;
        hr = SafeArrayGetElement(propvar->parray, &l, &bstr_alloc);
        if (FAILED(hr)) return hr;
        wstr = bstr_alloc;
        break;
    }
    default:
        return E_INVALIDARG;
    }

    if (!wstr) wstr = L"";
    *ret = cotask_strdup(wstr);
    SysFreeString(bstr_alloc);
    return *ret ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI VariantGetBooleanElem(REFVARIANT var, ULONG iElem, BOOL *pfVal)
{
    VARIANT_BOOL vb = VARIANT_FALSE;
    HRESULT hr = variant_get_fixed_elem(var, iElem, VT_BOOL, &vb);
    if (SUCCEEDED(hr)) *pfVal = (vb != 0);
    return hr;
}

HRESULT WINAPI VariantGetInt16Elem(REFVARIANT var, ULONG iElem, SHORT *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_I2, pnVal);
}

HRESULT WINAPI VariantGetUInt16Elem(REFVARIANT var, ULONG iElem, USHORT *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_UI2, pnVal);
}

HRESULT WINAPI VariantGetInt32Elem(REFVARIANT var, ULONG iElem, LONG *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_I4, pnVal);
}

HRESULT WINAPI VariantGetUInt32Elem(REFVARIANT var, ULONG iElem, ULONG *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_UI4, pnVal);
}

HRESULT WINAPI VariantGetInt64Elem(REFVARIANT var, ULONG iElem, LONGLONG *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_I8, pnVal);
}

HRESULT WINAPI VariantGetUInt64Elem(REFVARIANT var, ULONG iElem, ULONGLONG *pnVal)
{
    *pnVal = 0;
    return variant_get_fixed_elem(var, iElem, VT_UI8, pnVal);
}

HRESULT WINAPI VariantGetDoubleElem(REFVARIANT var, ULONG iElem, DOUBLE *pnVal)
{
    *pnVal = 0.0;
    return variant_get_fixed_elem(var, iElem, VT_R8, pnVal);
}

HRESULT WINAPI VariantGetStringElem(REFVARIANT var, ULONG iElem, PWSTR *ppszVal)
{
    const WCHAR *wstr = NULL;
    BSTR bstr_alloc = NULL;

    *ppszVal = NULL;
    switch (V_VT(var))
    {
    case VT_BSTR:
        if (iElem != 0) return E_INVALIDARG;
        wstr = V_BSTR(var);
        break;
    case VT_BSTR | VT_ARRAY:
    {
        LONG l = (LONG)iElem;
        HRESULT hr;
        if (!V_ARRAY(var) || SafeArrayGetDim(V_ARRAY(var)) != 1) return E_INVALIDARG;
        if (iElem >= V_ARRAY(var)->rgsabound[0].cElements) return E_INVALIDARG;
        hr = SafeArrayGetElement(V_ARRAY(var), &l, &bstr_alloc);
        if (FAILED(hr)) return hr;
        wstr = bstr_alloc;
        break;
    }
    default:
        return E_INVALIDARG;
    }

    *ppszVal = cotask_strdup(wstr ? wstr : L"");
    SysFreeString(bstr_alloc);
    return *ppszVal ? S_OK : E_OUTOFMEMORY;
}

/* =========================================================================
 * Vector & Array extraction helpers (*Vector, *VectorAlloc, *Array, *ArrayAlloc)
 * ========================================================================= */

static HRESULT variant_to_fixed_array(REFVARIANT var, VARTYPE elem_vt, void *buf, ULONG max_elems,
                                      size_t elemsize, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count, i;
    LONG lbound = 0;
    HRESULT hr;

    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | elem_vt))
        return E_INVALIDARG;

    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1)
        return TYPE_E_TYPEMISMATCH;

    hr = safearray_get_1d_count(psa, &count, &lbound);
    if (FAILED(hr)) return hr;

    if (max_elems < count)
        return TYPE_E_BUFFERTOOSMALL;

    for (i = 0; i < count; i++)
    {
        LONG idx = lbound + (LONG)i;
        hr = SafeArrayGetElement(psa, &idx, (BYTE *)buf + i * elemsize);
        if (FAILED(hr)) return hr;
    }

    *pcElem = count;
    return S_OK;
}

static HRESULT variant_to_fixed_array_alloc(REFVARIANT var, VARTYPE elem_vt, size_t elemsize,
                                            void **ppbuf, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count, i;
    LONG lbound = 0;
    void *buf;
    HRESULT hr;

    *ppbuf = NULL;
    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | elem_vt))
        return E_INVALIDARG;

    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1)
        return TYPE_E_TYPEMISMATCH;

    hr = safearray_get_1d_count(psa, &count, &lbound);
    if (FAILED(hr)) return hr;

    if (count > ((ULONG)-1) / elemsize)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    buf = CoTaskMemAlloc(count * elemsize);
    if (!buf)
        return E_OUTOFMEMORY;

    for (i = 0; i < count; i++)
    {
        LONG idx = lbound + (LONG)i;
        hr = SafeArrayGetElement(psa, &idx, (BYTE *)buf + i * elemsize);
        if (FAILED(hr))
        {
            CoTaskMemFree(buf);
            return hr;
        }
    }

    *ppbuf = buf;
    *pcElem = count;
    return S_OK;
}

static HRESULT propvar_to_fixed_vector(REFPROPVARIANT propvar, VARTYPE elem_vt, void *buf,
                                       ULONG max_elems, size_t elemsize, ULONG *pcElem)
{
    *pcElem = 0;

    if (propvar->vt == (VT_VECTOR | elem_vt))
    {
        ULONG count = propvar->caub.cElems;
        if (max_elems < count)
            return TYPE_E_BUFFERTOOSMALL;
        if (count > 0)
        {
            if (!propvar->caub.pElems) return E_INVALIDARG;
            memcpy(buf, propvar->caub.pElems, count * elemsize);
        }
        *pcElem = count;
        return S_OK;
    }

    if (propvar->vt == (VT_ARRAY | elem_vt) && elem_vt != VT_FILETIME)
    {
        VARIANT var;
        V_VT(&var) = propvar->vt;
        V_ARRAY(&var) = propvar->parray;
        return variant_to_fixed_array(&var, elem_vt, buf, max_elems, elemsize, pcElem);
    }

    return E_INVALIDARG;
}

static HRESULT propvar_to_fixed_vector_alloc(REFPROPVARIANT propvar, VARTYPE elem_vt,
                                             size_t elemsize, void **ppbuf, ULONG *pcElem)
{
    *ppbuf = NULL;
    *pcElem = 0;

    if (propvar->vt == (VT_VECTOR | elem_vt))
    {
        ULONG count = propvar->caub.cElems;
        void *buf;

        if (count > ((ULONG)-1) / elemsize)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

        buf = CoTaskMemAlloc(count * elemsize);
        if (!buf)
            return E_OUTOFMEMORY;

        if (count > 0)
        {
            if (!propvar->caub.pElems)
            {
                CoTaskMemFree(buf);
                return E_INVALIDARG;
            }
            memcpy(buf, propvar->caub.pElems, count * elemsize);
        }
        *ppbuf = buf;
        *pcElem = count;
        return S_OK;
    }

    if (propvar->vt == (VT_ARRAY | elem_vt) && elem_vt != VT_FILETIME)
    {
        VARIANT var;
        V_VT(&var) = propvar->vt;
        V_ARRAY(&var) = propvar->parray;
        return variant_to_fixed_array_alloc(&var, elem_vt, elemsize, ppbuf, pcElem);
    }

    return E_INVALIDARG;
}

HRESULT WINAPI VariantToBooleanArray(REFVARIANT var, BOOL *prgf, ULONG crgf, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count, i;
    LONG lbound = 0;
    HRESULT hr;

    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | VT_BOOL))
        return E_INVALIDARG;
    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1) return TYPE_E_TYPEMISMATCH;
    hr = safearray_get_1d_count(psa, &count, &lbound);
    if (FAILED(hr)) return hr;
    if (crgf < count) return TYPE_E_BUFFERTOOSMALL;

    for (i = 0; i < count; i++)
    {
        LONG idx = lbound + (LONG)i;
        VARIANT_BOOL vb = 0;
        hr = SafeArrayGetElement(psa, &idx, &vb);
        if (FAILED(hr)) return hr;
        prgf[i] = (vb != 0);
    }
    *pcElem = count;
    return S_OK;
}

HRESULT WINAPI VariantToBooleanArrayAlloc(REFVARIANT var, BOOL **pprgf, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count, i;
    LONG lbound = 0;
    BOOL *buf;
    HRESULT hr;

    *pprgf = NULL;
    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | VT_BOOL))
        return E_INVALIDARG;
    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1) return TYPE_E_TYPEMISMATCH;
    hr = safearray_get_1d_count(psa, &count, &lbound);
    if (FAILED(hr)) return hr;
    if (count > ((ULONG)-1) / sizeof(BOOL))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    buf = CoTaskMemAlloc(count * sizeof(BOOL));
    if (!buf) return E_OUTOFMEMORY;

    for (i = 0; i < count; i++)
    {
        LONG idx = lbound + (LONG)i;
        VARIANT_BOOL vb = 0;
        hr = SafeArrayGetElement(psa, &idx, &vb);
        if (FAILED(hr))
        {
            CoTaskMemFree(buf);
            return hr;
        }
        buf[i] = (vb != 0);
    }
    *pprgf = buf;
    *pcElem = count;
    return S_OK;
}

HRESULT WINAPI PropVariantToBooleanVector(REFPROPVARIANT propvar, BOOL *prgf, ULONG crgf, ULONG *pcElem)
{
    *pcElem = 0;
    if (propvar->vt == (VT_VECTOR | VT_BOOL))
    {
        ULONG count = propvar->cabool.cElems, i;
        if (count > 0 && !propvar->cabool.pElems) return E_INVALIDARG;
        if (crgf < count) return TYPE_E_BUFFERTOOSMALL;
        for (i = 0; i < count; i++)
            prgf[i] = (propvar->cabool.pElems[i] != 0);
        *pcElem = count;
        return S_OK;
    }
    if (propvar->vt == (VT_ARRAY | VT_BOOL))
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_BOOL;
        V_ARRAY(&var) = propvar->parray;
        return VariantToBooleanArray(&var, prgf, crgf, pcElem);
    }
    return E_INVALIDARG;
}

HRESULT WINAPI PropVariantToBooleanVectorAlloc(REFPROPVARIANT propvar, BOOL **pprgf, ULONG *pcElem)
{
    *pprgf = NULL;
    *pcElem = 0;
    if (propvar->vt == (VT_VECTOR | VT_BOOL))
    {
        ULONG count = propvar->cabool.cElems, i;
        BOOL *buf;
        if (count > 0 && !propvar->cabool.pElems) return E_INVALIDARG;
        if (count > ((ULONG)-1) / sizeof(BOOL))
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        buf = CoTaskMemAlloc(count * sizeof(BOOL));
        if (!buf) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
            buf[i] = (propvar->cabool.pElems[i] != 0);
        *pprgf = buf;
        *pcElem = count;
        return S_OK;
    }
    if (propvar->vt == (VT_ARRAY | VT_BOOL))
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_BOOL;
        V_ARRAY(&var) = propvar->parray;
        return VariantToBooleanArrayAlloc(&var, pprgf, pcElem);
    }
    return E_INVALIDARG;
}

HRESULT WINAPI PropVariantToInt16Vector(REFPROPVARIANT pv, SHORT *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_I2, prgn, crgn, sizeof(SHORT), pcElem); }
HRESULT WINAPI PropVariantToInt16VectorAlloc(REFPROPVARIANT pv, SHORT **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_I2, sizeof(SHORT), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToUInt16Vector(REFPROPVARIANT pv, USHORT *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_UI2, prgn, crgn, sizeof(USHORT), pcElem); }
HRESULT WINAPI PropVariantToUInt16VectorAlloc(REFPROPVARIANT pv, USHORT **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_UI2, sizeof(USHORT), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToInt32Vector(REFPROPVARIANT pv, LONG *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_I4, prgn, crgn, sizeof(LONG), pcElem); }
HRESULT WINAPI PropVariantToInt32VectorAlloc(REFPROPVARIANT pv, LONG **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_I4, sizeof(LONG), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToUInt32Vector(REFPROPVARIANT pv, ULONG *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_UI4, prgn, crgn, sizeof(ULONG), pcElem); }
HRESULT WINAPI PropVariantToUInt32VectorAlloc(REFPROPVARIANT pv, ULONG **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_UI4, sizeof(ULONG), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToInt64Vector(REFPROPVARIANT pv, LONGLONG *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_I8, prgn, crgn, sizeof(LONGLONG), pcElem); }
HRESULT WINAPI PropVariantToInt64VectorAlloc(REFPROPVARIANT pv, LONGLONG **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_I8, sizeof(LONGLONG), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToUInt64Vector(REFPROPVARIANT pv, ULONGLONG *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_UI8, prgn, crgn, sizeof(ULONGLONG), pcElem); }
HRESULT WINAPI PropVariantToUInt64VectorAlloc(REFPROPVARIANT pv, ULONGLONG **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_UI8, sizeof(ULONGLONG), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToDoubleVector(REFPROPVARIANT pv, DOUBLE *prgn, ULONG crgn, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_R8, prgn, crgn, sizeof(DOUBLE), pcElem); }
HRESULT WINAPI PropVariantToDoubleVectorAlloc(REFPROPVARIANT pv, DOUBLE **pprgn, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_R8, sizeof(DOUBLE), (void **)pprgn, pcElem); }

HRESULT WINAPI PropVariantToFileTimeVector(REFPROPVARIANT pv, FILETIME *prgft, ULONG crgft, ULONG *pcElem)
{ return propvar_to_fixed_vector(pv, VT_FILETIME, prgft, crgft, sizeof(FILETIME), pcElem); }
HRESULT WINAPI PropVariantToFileTimeVectorAlloc(REFPROPVARIANT pv, FILETIME **pprgft, ULONG *pcElem)
{ return propvar_to_fixed_vector_alloc(pv, VT_FILETIME, sizeof(FILETIME), (void **)pprgft, pcElem); }

HRESULT WINAPI VariantToInt16Array(REFVARIANT var, SHORT *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_I2, prgn, crgn, sizeof(SHORT), pcElem); }
HRESULT WINAPI VariantToInt16ArrayAlloc(REFVARIANT var, SHORT **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_I2, sizeof(SHORT), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToUInt16Array(REFVARIANT var, USHORT *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_UI2, prgn, crgn, sizeof(USHORT), pcElem); }
HRESULT WINAPI VariantToUInt16ArrayAlloc(REFVARIANT var, USHORT **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_UI2, sizeof(USHORT), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToInt32Array(REFVARIANT var, LONG *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_I4, prgn, crgn, sizeof(LONG), pcElem); }
HRESULT WINAPI VariantToInt32ArrayAlloc(REFVARIANT var, LONG **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_I4, sizeof(LONG), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToUInt32Array(REFVARIANT var, ULONG *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_UI4, prgn, crgn, sizeof(ULONG), pcElem); }
HRESULT WINAPI VariantToUInt32ArrayAlloc(REFVARIANT var, ULONG **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_UI4, sizeof(ULONG), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToInt64Array(REFVARIANT var, LONGLONG *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_I8, prgn, crgn, sizeof(LONGLONG), pcElem); }
HRESULT WINAPI VariantToInt64ArrayAlloc(REFVARIANT var, LONGLONG **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_I8, sizeof(LONGLONG), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToUInt64Array(REFVARIANT var, ULONGLONG *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_UI8, prgn, crgn, sizeof(ULONGLONG), pcElem); }
HRESULT WINAPI VariantToUInt64ArrayAlloc(REFVARIANT var, ULONGLONG **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_UI8, sizeof(ULONGLONG), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToDoubleArray(REFVARIANT var, DOUBLE *prgn, ULONG crgn, ULONG *pcElem)
{ return variant_to_fixed_array(var, VT_R8, prgn, crgn, sizeof(DOUBLE), pcElem); }
HRESULT WINAPI VariantToDoubleArrayAlloc(REFVARIANT var, DOUBLE **pprgn, ULONG *pcElem)
{ return variant_to_fixed_array_alloc(var, VT_R8, sizeof(DOUBLE), (void **)pprgn, pcElem); }

HRESULT WINAPI VariantToStringArray(REFVARIANT var, PWSTR *prgsz, ULONG crgsz, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count, i, j;
    LONG lbound = 0;
    HRESULT hr;

    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | VT_BSTR))
        return E_INVALIDARG;

    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1) return TYPE_E_TYPEMISMATCH;

    hr = safearray_get_1d_count(psa, &count, &lbound);
    if (FAILED(hr)) return hr;
    if (crgsz < count) return TYPE_E_BUFFERTOOSMALL;

    for (i = 0; i < count; i++)
    {
        LONG idx = lbound + (LONG)i;
        BSTR bstr = NULL;
        hr = SafeArrayGetElement(psa, &idx, &bstr);
        if (SUCCEEDED(hr))
        {
            prgsz[i] = cotask_strdup(bstr ? bstr : L"");
            SysFreeString(bstr);
            if (!prgsz[i]) hr = E_OUTOFMEMORY;
        }
        if (FAILED(hr))
        {
            for (j = 0; j < i; j++)
            {
                CoTaskMemFree(prgsz[j]);
                prgsz[j] = NULL;
            }
            return hr;
        }
    }

    *pcElem = count;
    return S_OK;
}

HRESULT WINAPI VariantToStringArrayAlloc(REFVARIANT var, PWSTR **pprgsz, ULONG *pcElem)
{
    SAFEARRAY *psa;
    ULONG count;
    PWSTR *arr;
    HRESULT hr;

    *pprgsz = NULL;
    *pcElem = 0;
    if (V_VT(var) != (VT_ARRAY | VT_BSTR))
        return E_INVALIDARG;

    psa = V_ARRAY(var);
    if (!psa) return E_INVALIDARG;
    if (SafeArrayGetDim(psa) != 1) return TYPE_E_TYPEMISMATCH;

    hr = safearray_get_1d_count(psa, &count, NULL);
    if (FAILED(hr)) return hr;
    if (count > ((ULONG)-1) / sizeof(PWSTR))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    arr = CoTaskMemAlloc(count * sizeof(PWSTR));
    if (!arr) return E_OUTOFMEMORY;

    hr = VariantToStringArray(var, arr, count, pcElem);
    if (FAILED(hr))
    {
        CoTaskMemFree(arr);
        return hr;
    }

    *pprgsz = arr;
    return S_OK;
}

HRESULT WINAPI PropVariantToStringVector(REFPROPVARIANT propvar, PWSTR *prgsz, ULONG crgsz, ULONG *pcElem)
{
    ULONG count, i, j;

    *pcElem = 0;
    if (prgsz && crgsz)
        memset(prgsz, 0, crgsz * sizeof(PWSTR));

    if (propvar->vt == (VT_VECTOR | VT_LPWSTR) || propvar->vt == (VT_VECTOR | VT_BSTR))
    {
        count = propvar->calpwstr.cElems;
        if (count > 0 && !propvar->calpwstr.pElems)
            return E_INVALIDARG;
        if (crgsz < count)
            return TYPE_E_BUFFERTOOSMALL;

        for (i = 0; i < count; i++)
        {
            const WCHAR *s = (propvar->vt == (VT_VECTOR | VT_LPWSTR))
                             ? propvar->calpwstr.pElems[i]
                             : propvar->cabstr.pElems[i];
            prgsz[i] = cotask_strdup(s ? s : L"");
            if (!prgsz[i])
            {
                for (j = 0; j < i; j++)
                {
                    CoTaskMemFree(prgsz[j]);
                    prgsz[j] = NULL;
                }
                return E_OUTOFMEMORY;
            }
        }
        *pcElem = count;
        return S_OK;
    }

    if (propvar->vt == (VT_ARRAY | VT_BSTR))
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_BSTR;
        V_ARRAY(&var) = propvar->parray;
        return VariantToStringArray(&var, prgsz, crgsz, pcElem);
    }

    return E_INVALIDARG;
}

HRESULT WINAPI PropVariantToStringVectorAlloc(REFPROPVARIANT propvar, PWSTR **pprgsz, ULONG *pcElem)
{
    PWSTR *arr;
    HRESULT hr;

    *pprgsz = NULL;
    *pcElem = 0;

    /* Scalar string special case: produces 1-element array */
    if (propvar->vt == VT_LPWSTR || propvar->vt == VT_BSTR)
    {
        const WCHAR *s = (propvar->vt == VT_LPWSTR) ? propvar->pwszVal : propvar->bstrVal;
        arr = CoTaskMemAlloc(sizeof(PWSTR));
        if (!arr) return E_OUTOFMEMORY;
        arr[0] = cotask_strdup(s ? s : L"");
        if (!arr[0])
        {
            CoTaskMemFree(arr);
            return E_OUTOFMEMORY;
        }
        *pprgsz = arr;
        *pcElem = 1;
        return S_OK;
    }

    if (propvar->vt == (VT_VECTOR | VT_LPWSTR) || propvar->vt == (VT_VECTOR | VT_BSTR))
    {
        ULONG count = propvar->calpwstr.cElems;
        if (count > ((ULONG)-1) / sizeof(PWSTR))
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        arr = CoTaskMemAlloc(count * sizeof(PWSTR));
        if (!arr) return E_OUTOFMEMORY;
        hr = PropVariantToStringVector(propvar, arr, count, pcElem);
        if (FAILED(hr))
        {
            CoTaskMemFree(arr);
            return hr;
        }
        *pprgsz = arr;
        return S_OK;
    }

    if (propvar->vt == (VT_ARRAY | VT_BSTR))
    {
        VARIANT var;
        V_VT(&var) = VT_ARRAY | VT_BSTR;
        V_ARRAY(&var) = propvar->parray;
        return VariantToStringArrayAlloc(&var, pprgsz, pcElem);
    }

    return E_INVALIDARG;
}

/* =========================================================================
 * PropVariantCompareEx & VariantCompare
 * ========================================================================= */

static BOOL isemptyornull(const PROPVARIANT *propvar)
{
    if (propvar->vt == VT_EMPTY || propvar->vt == VT_NULL)
        return TRUE;
    if ((propvar->vt & VT_ARRAY) == VT_ARRAY)
    {
        int i;
        if (!propvar->parray) return TRUE;
        for (i = 0; i < propvar->parray->cDims; i++)
        {
            if (propvar->parray->rgsabound[i].cElements != 0)
                break;
        }
        return i == propvar->parray->cDims;
    }
    if (propvar->vt == VT_CLSID)
        return !propvar->puuid;

    if (propvar->vt & VT_VECTOR)
        return !propvar->caub.cElems;

    return FALSE;
}

static INT compare_wide_strings(const WCHAR *s1, const WCHAR *s2, PROPVAR_COMPARE_FLAGS flags)
{
    INT res;

    if (!s1) s1 = L"";
    if (!s2) s2 = L"";

    if (flags & PVCF_USESTRCMP)
        res = StrCmpW(s1, s2);
    else if (flags & PVCF_USESTRCMPC)
        res = wcscmp(s1, s2);
    else if (flags & PVCF_USESTRCMPI)
        res = StrCmpIW(s1, s2);
    else if (flags & PVCF_USESTRCMPIC)
        res = CompareStringOrdinal(s1, -1, s2, -1, TRUE) - CSTR_EQUAL;
    else if (flags & PVCF_DIGITSASNUMBERS_CASESENSITIVE)
        res = CompareStringEx(LOCALE_NAME_USER_DEFAULT, SORT_DIGITSASNUMBERS, s1, -1, s2, -1, NULL, NULL, 0) - CSTR_EQUAL;
    else
        res = StrCmpLogicalW(s1, s2);

    return res < 0 ? -1 : (res > 0 ? 1 : 0);
}

static INT compare_filetimes(const FILETIME *ft1, const FILETIME *ft2, PROPVAR_COMPARE_UNIT unit)
{
    FILETIME lft1, lft2;
    SYSTEMTIME st1, st2;
    INT diff;

    if (unit == PVCU_DEFAULT)
        return CompareFileTime(ft1, ft2);

    if (!FileTimeToLocalFileTime(ft1, &lft1) || !FileTimeToSystemTime(&lft1, &st1) ||
        !FileTimeToLocalFileTime(ft2, &lft2) || !FileTimeToSystemTime(&lft2, &st2))
        return CompareFileTime(ft1, ft2);

    diff = (INT)st1.wYear - (INT)st2.wYear;
    if (diff || unit == PVCU_YEAR) return diff < 0 ? -1 : (diff > 0 ? 1 : 0);

    diff = (INT)st1.wMonth - (INT)st2.wMonth;
    if (diff || unit == PVCU_MONTH) return diff < 0 ? -1 : (diff > 0 ? 1 : 0);

    diff = (INT)st1.wDay - (INT)st2.wDay;
    if (diff || unit == PVCU_DAY) return diff < 0 ? -1 : (diff > 0 ? 1 : 0);

    diff = (INT)st1.wHour - (INT)st2.wHour;
    if (diff || unit == PVCU_HOUR) return diff < 0 ? -1 : (diff > 0 ? 1 : 0);

    diff = (INT)st1.wMinute - (INT)st2.wMinute;
    if (diff || unit == PVCU_MINUTE) return diff < 0 ? -1 : (diff > 0 ? 1 : 0);

    diff = (INT)st1.wSecond - (INT)st2.wSecond;
    return diff < 0 ? -1 : (diff > 0 ? 1 : 0);
}

INT WINAPI PropVariantCompareEx(REFPROPVARIANT propvar1, REFPROPVARIANT propvar2,
    PROPVAR_COMPARE_UNIT unit, PROPVAR_COMPARE_FLAGS flags)
{
    const PROPVARIANT *propvar2_converted;
    PROPVARIANT propvar2_static;
    HRESULT hr;
    INT res = 0;

    TRACE("%p, %p, %x, %x\n", propvar1, propvar2, unit, flags);

    if (isemptyornull(propvar1))
    {
        if (isemptyornull(propvar2))
            return 0;
        return (flags & PVCF_TREATEMPTYASGREATERTHAN) ? 1 : -1;
    }

    if (isemptyornull(propvar2))
        return (flags & PVCF_TREATEMPTYASGREATERTHAN) ? -1 : 1;

    /* String equivalence: VT_BSTR and VT_LPWSTR compare directly */
    if ((propvar1->vt == VT_BSTR || propvar1->vt == VT_LPWSTR) &&
        (propvar2->vt == VT_BSTR || propvar2->vt == VT_LPWSTR))
    {
        const WCHAR *s1 = (propvar1->vt == VT_BSTR) ? propvar1->bstrVal : propvar1->pwszVal;
        const WCHAR *s2 = (propvar2->vt == VT_BSTR) ? propvar2->bstrVal : propvar2->pwszVal;
        return compare_wide_strings(s1, s2, flags);
    }

    /* VT_FILETIME vs VT_DATE harmonization */
    if ((propvar1->vt == VT_FILETIME && propvar2->vt == VT_DATE) ||
        (propvar1->vt == VT_DATE && propvar2->vt == VT_FILETIME))
    {
        FILETIME ft1, ft2;
        if (propvar1->vt == VT_FILETIME)
        {
            ft1 = propvar1->filetime;
            if (FAILED(date_to_filetime(propvar2->date, &ft2)))
                return (INT)propvar1->vt - (INT)propvar2->vt;
        }
        else
        {
            if (FAILED(date_to_filetime(propvar1->date, &ft1)))
                return (INT)propvar1->vt - (INT)propvar2->vt;
            ft2 = propvar2->filetime;
        }
        return compare_filetimes(&ft1, &ft2, unit);
    }

    if (propvar1->vt != propvar2->vt)
    {
        hr = PropVariantChangeType(&propvar2_static, propvar2, 0, propvar1->vt);
        if (FAILED(hr))
            return (INT)propvar1->vt - (INT)propvar2->vt;

        propvar2_converted = &propvar2_static;
    }
    else
        propvar2_converted = propvar2;

    if (propvar1->vt & (VT_VECTOR | VT_ARRAY))
    {
        ULONG c1 = PropVariantGetElementCount(propvar1);
        ULONG c2 = PropVariantGetElementCount(propvar2_converted);
        ULONG n = min(c1, c2), i;

        for (i = 0; i < n; i++)
        {
            PROPVARIANT e1, e2;
            if (FAILED(InitPropVariantFromPropVariantVectorElem(propvar1, i, &e1)))
                break;
            if (FAILED(InitPropVariantFromPropVariantVectorElem(propvar2_converted, i, &e2)))
            {
                PropVariantClear(&e1);
                break;
            }
            res = PropVariantCompareEx(&e1, &e2, unit, flags);
            PropVariantClear(&e1);
            PropVariantClear(&e2);
            if (res != 0)
                break;
        }
        if (res == 0 && c1 != c2)
            res = (c1 < c2) ? -1 : 1;

        if (propvar2_converted == &propvar2_static)
            PropVariantClear(&propvar2_static);
        return res;
    }

#define CMP_NUM_VALUE(var) do { \
    if (propvar1->var > propvar2_converted->var) \
        res = 1; \
    else if (propvar1->var < propvar2_converted->var) \
        res = -1; \
    else \
        res = 0; \
    } while (0)

    switch (propvar1->vt)
    {
    case VT_I1:
        CMP_NUM_VALUE(cVal);
        break;
    case VT_UI1:
        CMP_NUM_VALUE(bVal);
        break;
    case VT_I2:
        CMP_NUM_VALUE(iVal);
        break;
    case VT_UI2:
        CMP_NUM_VALUE(uiVal);
        break;
    case VT_I4:
    case VT_INT:
    case VT_ERROR:
        CMP_NUM_VALUE(lVal);
        break;
    case VT_UI4:
    case VT_UINT:
        CMP_NUM_VALUE(ulVal);
        break;
    case VT_I8:
        CMP_NUM_VALUE(hVal.QuadPart);
        break;
    case VT_UI8:
        CMP_NUM_VALUE(uhVal.QuadPart);
        break;
    case VT_R4:
        CMP_NUM_VALUE(fltVal);
        break;
    case VT_R8:
        CMP_NUM_VALUE(dblVal);
        break;
    case VT_CY:
        CMP_NUM_VALUE(cyVal.int64);
        break;
    case VT_DECIMAL:
        res = VarDecCmp(&V_DECIMAL((VARIANT *)propvar1), &V_DECIMAL((VARIANT *)propvar2_converted)) - VARCMP_EQ;
        break;
    case VT_BOOL:
        CMP_NUM_VALUE(boolVal);
        break;
    case VT_FILETIME:
        res = compare_filetimes(&propvar1->filetime, &propvar2_converted->filetime, unit);
        break;
    case VT_DATE:
        if (unit != PVCU_DEFAULT)
        {
            FILETIME ft1, ft2;
            if (SUCCEEDED(date_to_filetime(propvar1->date, &ft1)) &&
                SUCCEEDED(date_to_filetime(propvar2_converted->date, &ft2)))
            {
                res = compare_filetimes(&ft1, &ft2, unit);
                break;
            }
        }
        CMP_NUM_VALUE(date);
        break;
    case VT_BSTR:
    case VT_LPWSTR:
        res = compare_wide_strings(propvar1->pwszVal, propvar2_converted->pwszVal, flags);
        break;
    case VT_LPSTR:
    {
        WCHAR *w1 = NULL, *w2 = NULL;
        if (SUCCEEDED(ansi_to_wide_cotask(propvar1->pszVal, &w1)) &&
            SUCCEEDED(ansi_to_wide_cotask(propvar2_converted->pszVal, &w2)))
            res = compare_wide_strings(w1, w2, flags);
        CoTaskMemFree(w1);
        CoTaskMemFree(w2);
        break;
    }
    case VT_CLSID:
        res = memcmp(propvar1->puuid, propvar2_converted->puuid, sizeof(*propvar1->puuid));
        if (res) res = res > 0 ? 1 : -1;
        break;
    case VT_BLOB:
    {
        ULONG n = min(propvar1->blob.cbSize, propvar2_converted->blob.cbSize);
        res = n ? memcmp(propvar1->blob.pBlobData, propvar2_converted->blob.pBlobData, n) : 0;
        if (res) res = res > 0 ? 1 : -1;
        else if (propvar1->blob.cbSize != propvar2_converted->blob.cbSize)
            res = propvar1->blob.cbSize > propvar2_converted->blob.cbSize ? 1 : -1;
        break;
    }
    default:
        FIXME("vartype %#x not handled\n", propvar1->vt);
        res = -1;
        break;
    }
#undef CMP_NUM_VALUE

    if (propvar2_converted == &propvar2_static)
        PropVariantClear(&propvar2_static);

    return res;
}

static inline BOOL is_variant_empty(REFVARIANT var)
{
    return var->vt == VT_EMPTY || var->vt == VT_NULL;
}

static void convert_variant_int(const VARIANT *src, VARIANT *dest)
{
    switch (src->vt)
    {
    case VT_I2:
        V_VT(dest) = VT_I8;
        V_I8(dest) = V_I2(src);
        return;
    case VT_I4:
        V_VT(dest) = VT_I8;
        V_I8(dest) = V_I4(src);
        return;
    case VT_UI1:
        V_VT(dest) = VT_UI8;
        V_UI8(dest) = V_UI1(src);
        return;
    case VT_UI2:
        V_VT(dest) = VT_UI8;
        V_UI8(dest) = V_UI2(src);
        return;
    case VT_UI4:
        V_VT(dest) = VT_UI8;
        V_UI8(dest) = V_UI4(src);
        return;
    default:
        *dest = *src;
        return;
    }
}

INT WINAPI VariantCompare(REFVARIANT var1, REFVARIANT var2)
{
    HRESULT ret;
    DWORD xmask;

    TRACE("(%s, %s)\n", debugstr_variant(var1), debugstr_variant(var2));

    if (is_variant_empty(var1))
        return is_variant_empty(var2) ? 0 : -1;
    if (is_variant_empty(var2)) return 1;

    xmask = 1 << (V_VT(var1) & VT_TYPEMASK);
    xmask |= 1 << (V_VT(var2) & VT_TYPEMASK);
    if (xmask & (VTBIT_I1 | VTBIT_UI2 | VTBIT_UI4 | VTBIT_UI8))
    {
        VARIANT v1, v2;
        INT r = 1;

        convert_variant_int(var1, &v1);
        convert_variant_int(var2, &v2);
        if (V_VT(&v1) != VT_I1 && V_VT(&v1) != VT_UI8)
        {
            VARIANT v = v1;
            v1 = v2;
            v2 = v;
            r = -1;
        }

#define SPACESHIP_CMP(a, b) ((a) == (b) ? 0 : ((a) < (b) ? -1 : 1))
        if (V_VT(&v1) == VT_I1)
        {
            if (V_VT(&v2) == VT_I1)
                return r * SPACESHIP_CMP(V_I1(&v1), V_I1(&v2));
        }
        else
        {
            switch (V_VT(&v2))
            {
            case VT_I8:
                if (V_I8(&v2) < 0) return r;
                return r * SPACESHIP_CMP(V_UI8(&v1), (ULONGLONG)V_I8(&v2));
            case VT_UI8:
                return r * SPACESHIP_CMP(V_UI8(&v1), V_UI8(&v2));
            case VT_R8:
                return r * SPACESHIP_CMP((double)V_UI8(&v1), V_R8(&v2));
            }
        }
#undef SPACESHIP_CMP

        FIXME("Case not handled %s <=> %s\n", debugstr_variant(var1), debugstr_variant(var2));
        return 0;
    }

    ret = VarCmp((VARIANT *)var1, (VARIANT *)var2, GetUserDefaultLCID(), 0);
    if (ret == VARCMP_LT) return -1;
    if (ret == VARCMP_GT) return 1;
    return 0;
}

/* =========================================================================
 * VariantToPropVariant & PropVariantToVariant
 * ========================================================================= */

HRESULT WINAPI VariantToPropVariant(const VARIANT *var, PROPVARIANT *propvar)
{
    VARTYPE vt;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_variant(var), propvar);

    if (!var || !propvar)
        return E_INVALIDARG;

    memset(propvar, 0, sizeof(*propvar));

    vt = V_VT(var);

    /* Reject VT_ARRAY|VT_BYREF combinations (including VT_ILLEGAL == 0xFFFF) */
    if ((vt & (VT_ARRAY | VT_BYREF)) == (VT_ARRAY | VT_BYREF))
        return TYPE_E_TYPEMISMATCH;

    if (vt == (VT_BYREF | VT_DATE) || vt == (VT_BYREF | VT_BSTR) || vt == (VT_BYREF | VT_UNKNOWN))
        return TYPE_E_TYPEMISMATCH;

    if (vt == (VT_BYREF | VT_VARIANT))
    {
        PROPVARIANT *child;
        if (!V_VARIANTREF(var))
            return E_INVALIDARG;
        child = CoTaskMemAlloc(sizeof(PROPVARIANT));
        if (!child)
            return E_OUTOFMEMORY;
        hr = VariantToPropVariant(V_VARIANTREF(var), child);
        if (FAILED(hr))
        {
            CoTaskMemFree(child);
            return hr;
        }
        propvar->vt = VT_BYREF | VT_VARIANT;
        propvar->pvarVal = child;
        return S_OK;
    }

    return VariantCopy((VARIANT *)propvar, var);
}

static HRESULT propvar_vector_to_safearray(const PROPVARIANT *propvar, VARIANT *var)
{
    VARTYPE src_base = propvar->vt & ~VT_VECTOR;
    VARTYPE dst_base;
    SAFEARRAYBOUND bound;
    SAFEARRAY *psa;
    ULONG count = propvar->caub.cElems;
    ULONG i;
    HRESULT hr;

    switch (src_base)
    {
    case VT_LPWSTR:
    case VT_LPSTR:
    case VT_CLSID:
        dst_base = VT_BSTR;
        break;
    case VT_FILETIME:
        dst_base = VT_DATE;
        break;
    default:
        dst_base = src_base;
        break;
    }

    bound.lLbound = 0;
    bound.cElements = count;
    psa = SafeArrayCreate(dst_base, 1, &bound);
    if (!psa)
        return E_OUTOFMEMORY;

    for (i = 0; i < count; i++)
    {
        PROPVARIANT elem;
        VARIANT elem_var;
        LONG idx = (LONG)i;

        hr = vector_get_shallow_elem(propvar, i, &elem);
        if (SUCCEEDED(hr))
            hr = PropVariantToVariant(&elem, &elem_var);
        if (SUCCEEDED(hr))
        {
            void *ptr = (dst_base == VT_BSTR || dst_base == VT_UNKNOWN || dst_base == VT_DISPATCH)
                        ? (void *)V_BSTR(&elem_var)
                        : (dst_base == VT_VARIANT ? (void *)&elem_var
                           : (dst_base == VT_DECIMAL ? (void *)&V_DECIMAL(&elem_var)
                              : (void *)&V_I4(&elem_var)));
            hr = SafeArrayPutElement(psa, &idx, ptr);
            VariantClear(&elem_var);
        }
        if (FAILED(hr))
        {
            SafeArrayDestroy(psa);
            return hr;
        }
    }

    V_VT(var) = VT_ARRAY | dst_base;
    V_ARRAY(var) = psa;
    return S_OK;
}

HRESULT WINAPI PropVariantToVariant(const PROPVARIANT *propvar, VARIANT *var)
{
    HRESULT hr;

    TRACE("propvar %p, var %p, propvar->vt %#x.\n", propvar, var, propvar ? propvar->vt : 0);

    if (!var || !propvar)
        return E_INVALIDARG;

    VariantInit(var);

    switch (propvar->vt)
    {
    case VT_LPWSTR:
        V_BSTR(var) = SysAllocString(propvar->pwszVal ? propvar->pwszVal : L"");
        if (!V_BSTR(var)) return E_OUTOFMEMORY;
        V_VT(var) = VT_BSTR;
        return S_OK;

    case VT_LPSTR:
    {
        WCHAR *wstr = NULL;
        hr = ansi_to_wide_cotask(propvar->pszVal, &wstr);
        if (FAILED(hr)) return hr;
        V_BSTR(var) = SysAllocString(wstr);
        CoTaskMemFree(wstr);
        if (!V_BSTR(var)) return E_OUTOFMEMORY;
        V_VT(var) = VT_BSTR;
        return S_OK;
    }

    case VT_FILETIME:
    {
        SYSTEMTIME st;
        if (!FileTimeToSystemTime(&propvar->filetime, &st) ||
            !SystemTimeToVariantTime(&st, &V_DATE(var)))
            return TYPE_E_TYPEMISMATCH;
        V_VT(var) = VT_DATE;
        return S_OK;
    }

    case VT_BLOB:
    {
        HGLOBAL hglob;
        IStream *stm = NULL;
        ULONG written = 0;
        LARGE_INTEGER zero = {{0}};

        hglob = GlobalAlloc(GMEM_MOVEABLE, 0);
        if (!hglob) return E_OUTOFMEMORY;
        hr = CreateStreamOnHGlobal(hglob, TRUE, &stm);
        if (FAILED(hr))
        {
            GlobalFree(hglob);
            return hr;
        }
        if (propvar->blob.cbSize > 0)
            hr = IStream_Write(stm, propvar->blob.pBlobData, propvar->blob.cbSize, &written);
        if (SUCCEEDED(hr))
            hr = IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
        if (SUCCEEDED(hr))
            hr = IStream_QueryInterface(stm, &IID_IUnknown, (void **)&V_UNKNOWN(var));
        IStream_Release(stm);
        if (SUCCEEDED(hr))
            V_VT(var) = VT_UNKNOWN;
        return hr;
    }

    case VT_STREAM:
        if (!propvar->pStream)
            return E_INVALIDARG;
        hr = IStream_QueryInterface(propvar->pStream, &IID_IUnknown, (void **)&V_UNKNOWN(var));
        if (SUCCEEDED(hr))
            V_VT(var) = VT_UNKNOWN;
        return hr;

    case VT_CLSID:
    {
        WCHAR buf[GUID_STR_LEN + 1];
        int n;
        if (!propvar->puuid)
            return E_INVALIDARG;
        n = StringFromGUID2(propvar->puuid, buf, ARRAY_SIZE(buf));
        if (n < 0) return n;
        V_BSTR(var) = SysAllocString(buf);
        if (!V_BSTR(var)) return E_OUTOFMEMORY;
        V_VT(var) = VT_BSTR;
        /* Native returns StringFromGUID2's positive character count (39) */
        return n;
    }

    case VT_BYREF | VT_VARIANT:
    {
        VARIANT *child;
        if (!propvar->pvarVal) return E_INVALIDARG;
        child = CoTaskMemAlloc(sizeof(VARIANT));
        if (!child) return E_OUTOFMEMORY;
        hr = PropVariantToVariant(propvar->pvarVal, child);
        if (FAILED(hr))
        {
            CoTaskMemFree(child);
            return hr;
        }
        V_VT(var) = VT_BYREF | VT_VARIANT;
        V_VARIANTREF(var) = child;
        return S_OK;
    }

    case VT_STORAGE:
    case VT_STREAMED_OBJECT:
    case VT_STORED_OBJECT:
    case VT_BLOB_OBJECT:
    case VT_CF:
    case VT_VECTOR | VT_CF:
        return TYPE_E_TYPEMISMATCH;

    default:
        if (propvar->vt & VT_VECTOR)
            return propvar_vector_to_safearray(propvar, var);
        return VariantCopy(var, (const VARIANT *)propvar);
    }
}

/* =========================================================================
 * StgSerializePropVariant & StgDeserializePropVariant ([MS-OLEPS] CP_UNICODE)
 * ========================================================================= */

struct ser_buf
{
    BYTE *data;
    ULONG size;
    ULONG cap;
};

static HRESULT ser_ensure(struct ser_buf *b, ULONG add)
{
    if (add > ((ULONG)-1) - b->size)
        return E_OUTOFMEMORY;
    if (b->size + add <= b->cap)
        return S_OK;
    {
        ULONG new_cap = b->cap ? b->cap * 2 : 64;
        BYTE *new_data;
        while (new_cap < b->size + add)
        {
            if (new_cap > 0x40000000) { new_cap = b->size + add; break; }
            new_cap *= 2;
        }
        new_data = CoTaskMemRealloc(b->data, new_cap);
        if (!new_data)
            return E_OUTOFMEMORY;
        b->data = new_data;
        b->cap = new_cap;
    }
    return S_OK;
}

static HRESULT ser_append(struct ser_buf *b, const void *src, ULONG len)
{
    HRESULT hr;
    if (len == 0) return S_OK;
    hr = ser_ensure(b, len);
    if (FAILED(hr)) return hr;
    memcpy(b->data + b->size, src, len);
    b->size += len;
    return S_OK;
}

static HRESULT ser_append_dword(struct ser_buf *b, DWORD v)
{
    return ser_append(b, &v, sizeof(v));
}

static HRESULT ser_pad4(struct ser_buf *b)
{
    static const BYTE zeros[3] = {0, 0, 0};
    ULONG rem = b->size & 3;
    if (!rem) return S_OK;
    return ser_append(b, zeros, 4 - rem);
}

static BOOL is_serializable_safearray_scalar(VARTYPE vt)
{
    switch (vt)
    {
    case VT_I1: case VT_UI1: case VT_I2: case VT_UI2:
    case VT_I4: case VT_UI4: case VT_I8: case VT_UI8:
    case VT_R4: case VT_R8: case VT_CY: case VT_DATE:
    case VT_BOOL: case VT_ERROR: case VT_DECIMAL:
    case VT_INT: case VT_UINT:
        return TRUE;
    default:
        return FALSE;
    }
}

static HRESULT ser_propvar_payload(struct ser_buf *b, const PROPVARIANT *pv, BOOL in_vector, int depth);

static HRESULT ser_propvar_typed(struct ser_buf *b, const PROPVARIANT *pv, int depth)
{
    HRESULT hr;
    DWORD vt = pv->vt;

    if (depth > 32)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    hr = ser_append_dword(b, vt);
    if (FAILED(hr)) return hr;
    hr = ser_propvar_payload(b, pv, FALSE, depth);
    if (FAILED(hr)) return hr;
    return ser_pad4(b);
}

static HRESULT ser_propvar_payload(struct ser_buf *b, const PROPVARIANT *pv, BOOL in_vector, int depth)
{
    HRESULT hr;

    if (depth > 32)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    if (pv->vt & VT_VECTOR)
    {
        VARTYPE base = pv->vt & ~VT_VECTOR;
        ULONG count = pv->caub.cElems, i;

        if (count > 0 && !pv->caub.pElems)
            return E_INVALIDARG;

        hr = ser_append_dword(b, count);
        if (FAILED(hr)) return hr;

        for (i = 0; i < count; i++)
        {
            PROPVARIANT elem;
            hr = vector_get_shallow_elem(pv, i, &elem);
            if (FAILED(hr)) return hr;
            if (base == VT_VARIANT)
                hr = ser_propvar_typed(b, &elem, depth + 1);
            else
                hr = ser_propvar_payload(b, &elem, TRUE, depth + 1);
            if (FAILED(hr)) return hr;
        }
        return ser_pad4(b);
    }

    if (pv->vt & VT_ARRAY)
    {
        SAFEARRAY *psa = pv->parray;
        VARTYPE base = pv->vt & ~VT_ARRAY;
        ULONG total = 1, i;
        USHORT d;
        void *data;

        if (!psa || psa->cDims == 0)
            return E_INVALIDARG;

        if (base != VT_BSTR && base != VT_VARIANT && !is_serializable_safearray_scalar(base))
            return E_NOTIMPL;

        hr = ser_append_dword(b, base);
        if (SUCCEEDED(hr)) hr = ser_append_dword(b, psa->cDims);
        if (SUCCEEDED(hr)) hr = ser_append_dword(b, psa->fFeatures);
        if (SUCCEEDED(hr)) hr = ser_append_dword(b, psa->cbElements);
        if (FAILED(hr)) return hr;

        for (d = 0; d < psa->cDims; d++)
        {
            SAFEARRAYBOUND sb = psa->rgsabound[d];
            hr = ser_append_dword(b, sb.cElements);
            if (SUCCEEDED(hr)) hr = ser_append_dword(b, (DWORD)sb.lLbound);
            if (FAILED(hr)) return hr;
            if (sb.cElements && total > ((ULONG)-1) / sb.cElements)
                return E_OUTOFMEMORY;
            total *= sb.cElements;
        }

        hr = SafeArrayAccessData(psa, &data);
        if (FAILED(hr)) return hr;

        if (base == VT_BSTR)
        {
            BSTR *bstrs = (BSTR *)data;
            for (i = 0; i < total && SUCCEEDED(hr); i++)
            {
                PROPVARIANT elem;
                elem.vt = VT_BSTR;
                elem.bstrVal = bstrs[i];
                hr = ser_propvar_payload(b, &elem, TRUE, depth + 1);
            }
        }
        else if (base == VT_VARIANT)
        {
            VARIANT *vars = (VARIANT *)data;
            for (i = 0; i < total && SUCCEEDED(hr); i++)
            {
                PROPVARIANT elem;
                hr = VariantToPropVariant(&vars[i], &elem);
                if (SUCCEEDED(hr))
                {
                    hr = ser_propvar_typed(b, &elem, depth + 1);
                    PropVariantClear(&elem);
                }
            }
        }
        else
        {
            if (total > ((ULONG)-1) / psa->cbElements)
                hr = E_OUTOFMEMORY;
            else
                hr = ser_append(b, data, total * psa->cbElements);
        }

        SafeArrayUnaccessData(psa);
        if (FAILED(hr)) return hr;
        return ser_pad4(b);
    }

    switch (pv->vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        return S_OK;
    case VT_I1:
    case VT_UI1:
        hr = ser_append(b, &pv->bVal, 1);
        return (SUCCEEDED(hr) && !in_vector) ? ser_pad4(b) : hr;
    case VT_I2:
    case VT_UI2:
    case VT_BOOL:
        hr = ser_append(b, &pv->iVal, 2);
        return (SUCCEEDED(hr) && !in_vector) ? ser_pad4(b) : hr;
    case VT_I4:
    case VT_UI4:
    case VT_R4:
    case VT_ERROR:
    case VT_INT:
    case VT_UINT:
        return ser_append(b, &pv->lVal, 4);
    case VT_I8:
    case VT_UI8:
    case VT_R8:
    case VT_CY:
    case VT_DATE:
    case VT_FILETIME:
        return ser_append(b, &pv->uhVal, 8);
    case VT_DECIMAL:
        return ser_append(b, &V_DECIMAL((const VARIANT *)pv), sizeof(DECIMAL));
    case VT_CLSID:
        if (!pv->puuid) return E_INVALIDARG;
        return ser_append(b, pv->puuid, sizeof(CLSID));
    case VT_LPSTR:
    {
        DWORD cb = pv->pszVal ? (DWORD)(strlen(pv->pszVal) + 1) : 0;
        hr = ser_append_dword(b, cb);
        if (SUCCEEDED(hr) && cb > 0)
            hr = ser_append(b, pv->pszVal, cb);
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    }
    case VT_LPWSTR:
    {
        DWORD cch = pv->pwszVal ? (DWORD)(wcslen(pv->pwszVal) + 1) : 0;
        hr = ser_append_dword(b, cch);
        if (SUCCEEDED(hr) && cch > 0)
            hr = ser_append(b, pv->pwszVal, cch * sizeof(WCHAR));
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    }
    case VT_BSTR:
    {
        DWORD cb = pv->bstrVal ? (DWORD)((SysStringLen(pv->bstrVal) + 1) * sizeof(WCHAR)) : 0;
        hr = ser_append_dword(b, cb);
        if (SUCCEEDED(hr) && cb > 0)
            hr = ser_append(b, pv->bstrVal, cb);
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    }
    case VT_BLOB:
        hr = ser_append_dword(b, pv->blob.cbSize);
        if (SUCCEEDED(hr) && pv->blob.cbSize > 0)
        {
            if (!pv->blob.pBlobData) return E_INVALIDARG;
            hr = ser_append(b, pv->blob.pBlobData, pv->blob.cbSize);
        }
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    case VT_CF:
        if (!pv->pclipdata || pv->pclipdata->cbSize < sizeof(DWORD))
            return E_INVALIDARG;
        hr = ser_append_dword(b, pv->pclipdata->cbSize);
        if (SUCCEEDED(hr))
            hr = ser_append_dword(b, pv->pclipdata->ulClipFmt);
        if (SUCCEEDED(hr) && pv->pclipdata->cbSize > sizeof(DWORD))
            hr = ser_append(b, pv->pclipdata->pClipData, pv->pclipdata->cbSize - sizeof(DWORD));
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    case VT_STREAM:
    {
        STATSTG stat;
        LARGE_INTEGER zero = {{0}}, cur = {{0}};
        ULONG cb, rd = 0;
        BYTE *tmp = NULL;

        if (!pv->pStream) return E_INVALIDARG;
        hr = IStream_Stat(pv->pStream, &stat, STATFLAG_NONAME);
        if (FAILED(hr)) return hr;
        if (stat.cbSize.QuadPart > 0x08000000) return E_OUTOFMEMORY;
        cb = (ULONG)stat.cbSize.QuadPart;

        IStream_Seek(pv->pStream, zero, STREAM_SEEK_CUR, (ULARGE_INTEGER *)&cur);
        IStream_Seek(pv->pStream, zero, STREAM_SEEK_SET, NULL);
        if (cb > 0)
        {
            tmp = malloc(cb);
            if (!tmp) return E_OUTOFMEMORY;
            hr = IStream_Read(pv->pStream, tmp, cb, &rd);
        }
        IStream_Seek(pv->pStream, cur, STREAM_SEEK_SET, NULL);

        if (SUCCEEDED(hr))
            hr = ser_append_dword(b, rd);
        if (SUCCEEDED(hr) && rd > 0)
            hr = ser_append(b, tmp, rd);
        free(tmp);
        if (SUCCEEDED(hr))
            hr = ser_pad4(b);
        return hr;
    }
    default:
        return E_NOTIMPL;
    }
}

HRESULT WINAPI StgSerializePropVariant(const PROPVARIANT *ppropvar,
                                       SERIALIZEDPROPERTYVALUE **ppprop, ULONG *pcb)
{
    struct ser_buf b = {0};
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", ppropvar, ppprop, pcb);

    if (!ppprop || !pcb)
        return E_INVALIDARG;

    *ppprop = NULL;
    *pcb = 0;

    if (!ppropvar || !propvar_is_valid(ppropvar))
        return E_INVALIDARG;

    hr = ser_propvar_typed(&b, ppropvar, 0);
    if (FAILED(hr))
    {
        CoTaskMemFree(b.data);
        return hr;
    }

    *ppprop = (SERIALIZEDPROPERTYVALUE *)b.data;
    *pcb = b.size;
    return S_OK;
}

struct deser_buf
{
    const BYTE *data;
    ULONG size;
    ULONG pos;
};

static HRESULT deser_read(struct deser_buf *b, void *dst, ULONG len)
{
    if (len > b->size - b->pos)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (len > 0)
    {
        memcpy(dst, b->data + b->pos, len);
        b->pos += len;
    }
    return S_OK;
}

static HRESULT deser_dword(struct deser_buf *b, DWORD *out)
{
    return deser_read(b, out, sizeof(DWORD));
}

static HRESULT deser_skip_pad4(struct deser_buf *b)
{
    ULONG rem = b->pos & 3;
    if (!rem) return S_OK;
    if (4 - rem > b->size - b->pos)
    {
        b->pos = b->size;
        return S_OK;
    }
    b->pos += 4 - rem;
    return S_OK;
}

static HRESULT deser_propvar_payload(struct deser_buf *b, PROPVARIANT *pv, VARTYPE vt, BOOL in_vector, int depth);

static HRESULT deser_propvar_typed(struct deser_buf *b, PROPVARIANT *pv, int depth)
{
    DWORD vt;
    HRESULT hr;

    memset(pv, 0, sizeof(*pv));
    if (depth > 32)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    hr = deser_dword(b, &vt);
    if (FAILED(hr)) return hr;
    if (vt > 0xffff || !is_valid_propvar_vt((VARTYPE)vt))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    hr = deser_propvar_payload(b, pv, (VARTYPE)vt, FALSE, depth);
    if (FAILED(hr))
    {
        PropVariantClear(pv);
        memset(pv, 0, sizeof(*pv));
        return hr;
    }
    deser_skip_pad4(b);
    return S_OK;
}

static HRESULT deser_propvar_payload(struct deser_buf *b, PROPVARIANT *pv, VARTYPE vt, BOOL in_vector, int depth)
{
    HRESULT hr;

    if (depth > 32)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    if (vt & VT_VECTOR)
    {
        VARTYPE base = vt & ~VT_VECTOR;
        size_t elemsize = vector_base_elemsize(base);
        DWORD count, i;

        if (!elemsize)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        hr = deser_dword(b, &count);
        if (FAILED(hr)) return hr;

        if (count > 0 && count > (b->size - b->pos))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if (count > ((ULONG)-1) / elemsize)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        pv->vt = vt;
        pv->caub.cElems = 0;
        pv->caub.pElems = CoTaskMemAlloc(count * elemsize);
        if (!pv->caub.pElems)
            return E_OUTOFMEMORY;
        if (count)
            memset(pv->caub.pElems, 0, count * elemsize);

        for (i = 0; i < count; i++)
        {
            PROPVARIANT elem;
            memset(&elem, 0, sizeof(elem));
            if (base == VT_VARIANT)
                hr = deser_propvar_typed(b, &elem, depth + 1);
            else
                hr = deser_propvar_payload(b, &elem, base, TRUE, depth + 1);
            if (FAILED(hr))
            {
                PropVariantClear(&elem);
                return hr;
            }

            if (base == VT_CLSID)
            {
                pv->cauuid.pElems[i] = *elem.puuid;
                CoTaskMemFree(elem.puuid);
            }
            else if (base == VT_CF)
            {
                pv->caclipdata.pElems[i] = *elem.pclipdata;
                CoTaskMemFree(elem.pclipdata);
            }
            else if (base == VT_VARIANT)
                pv->capropvar.pElems[i] = elem;
            else
                memcpy((BYTE *)pv->caub.pElems + i * elemsize, &elem.lVal, elemsize);
            pv->caub.cElems++;
        }
        deser_skip_pad4(b);
        return S_OK;
    }

    if (vt & VT_ARRAY)
    {
        DWORD elem_vt, cdims, features, cb_elem, total = 1, i;
        SAFEARRAYBOUND *bounds;
        SAFEARRAY *psa;
        void *data;

        hr = deser_dword(b, &elem_vt);
        if (SUCCEEDED(hr)) hr = deser_dword(b, &cdims);
        if (SUCCEEDED(hr)) hr = deser_dword(b, &features);
        if (SUCCEEDED(hr)) hr = deser_dword(b, &cb_elem);
        if (FAILED(hr)) return hr;

        if (elem_vt != (vt & ~VT_ARRAY) || cdims == 0 || cdims > 64)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if (elem_vt != VT_BSTR && elem_vt != VT_VARIANT &&
            !is_serializable_safearray_scalar((VARTYPE)elem_vt))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        bounds = calloc(cdims, sizeof(SAFEARRAYBOUND));
        if (!bounds) return E_OUTOFMEMORY;

        for (i = 0; i < cdims; i++)
        {
            DWORD c_el = 0, lb = 0;
            hr = deser_dword(b, &c_el);
            if (SUCCEEDED(hr)) hr = deser_dword(b, &lb);
            if (FAILED(hr)) { free(bounds); return hr; }
            bounds[i].cElements = c_el;
            bounds[i].lLbound = (LONG)lb;
            if (c_el && total > ((ULONG)-1) / c_el) { free(bounds); return HRESULT_FROM_WIN32(ERROR_INVALID_DATA); }
            total *= c_el;
        }

        if (total > b->size - b->pos)
        {
            free(bounds);
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        }

        psa = SafeArrayCreate((VARTYPE)elem_vt, cdims, bounds);
        free(bounds);
        if (!psa) return E_OUTOFMEMORY;

        hr = SafeArrayAccessData(psa, &data);
        if (FAILED(hr)) { SafeArrayDestroy(psa); return hr; }

        if (elem_vt == VT_BSTR)
        {
            BSTR *bstrs = (BSTR *)data;
            for (i = 0; i < total && SUCCEEDED(hr); i++)
            {
                PROPVARIANT elem;
                memset(&elem, 0, sizeof(elem));
                hr = deser_propvar_payload(b, &elem, VT_BSTR, TRUE, depth + 1);
                if (SUCCEEDED(hr)) bstrs[i] = elem.bstrVal;
                else PropVariantClear(&elem);
            }
        }
        else if (elem_vt == VT_VARIANT)
        {
            VARIANT *vars = (VARIANT *)data;
            for (i = 0; i < total && SUCCEEDED(hr); i++)
            {
                PROPVARIANT elem;
                hr = deser_propvar_typed(b, &elem, depth + 1);
                if (SUCCEEDED(hr))
                {
                    hr = PropVariantToVariant(&elem, &vars[i]);
                    PropVariantClear(&elem);
                }
            }
        }
        else
        {
            if (psa->cbElements == 0 || cb_elem != psa->cbElements || total > ((ULONG)-1) / psa->cbElements)
                hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            else
                hr = deser_read(b, data, total * psa->cbElements);
        }

        SafeArrayUnaccessData(psa);
        if (FAILED(hr)) { SafeArrayDestroy(psa); return hr; }
        deser_skip_pad4(b);
        pv->vt = vt;
        pv->parray = psa;
        return S_OK;
    }

    pv->vt = vt;
    switch (vt)
    {
    case VT_EMPTY:
    case VT_NULL:
        return S_OK;
    case VT_I1:
    case VT_UI1:
        hr = deser_read(b, &pv->bVal, 1);
        if (SUCCEEDED(hr) && !in_vector) deser_skip_pad4(b);
        return hr;
    case VT_I2:
    case VT_UI2:
    case VT_BOOL:
        hr = deser_read(b, &pv->iVal, 2);
        if (SUCCEEDED(hr) && !in_vector) deser_skip_pad4(b);
        return hr;
    case VT_I4:
    case VT_UI4:
    case VT_R4:
    case VT_ERROR:
    case VT_INT:
    case VT_UINT:
        return deser_read(b, &pv->lVal, 4);
    case VT_I8:
    case VT_UI8:
    case VT_R8:
    case VT_CY:
    case VT_DATE:
    case VT_FILETIME:
        return deser_read(b, &pv->uhVal, 8);
    case VT_DECIMAL:
        return deser_read(b, &V_DECIMAL((VARIANT *)pv), sizeof(DECIMAL));
    case VT_CLSID:
        pv->puuid = CoTaskMemAlloc(sizeof(CLSID));
        if (!pv->puuid) return E_OUTOFMEMORY;
        return deser_read(b, pv->puuid, sizeof(CLSID));
    case VT_LPSTR:
    {
        DWORD cb = 0;
        hr = deser_dword(b, &cb);
        if (FAILED(hr)) return hr;
        if (cb == 0) { pv->pszVal = NULL; return S_OK; }
        if (cb > b->size - b->pos) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        pv->pszVal = CoTaskMemAlloc(cb);
        if (!pv->pszVal) return E_OUTOFMEMORY;
        hr = deser_read(b, pv->pszVal, cb);
        if (SUCCEEDED(hr)) { pv->pszVal[cb - 1] = 0; deser_skip_pad4(b); }
        return hr;
    }
    case VT_LPWSTR:
    {
        DWORD cch = 0;
        hr = deser_dword(b, &cch);
        if (FAILED(hr)) return hr;
        if (cch == 0) { pv->pwszVal = NULL; return S_OK; }
        if (cch > (b->size - b->pos) / sizeof(WCHAR)) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        pv->pwszVal = CoTaskMemAlloc(cch * sizeof(WCHAR));
        if (!pv->pwszVal) return E_OUTOFMEMORY;
        hr = deser_read(b, pv->pwszVal, cch * sizeof(WCHAR));
        if (SUCCEEDED(hr)) { pv->pwszVal[cch - 1] = 0; deser_skip_pad4(b); }
        return hr;
    }
    case VT_BSTR:
    {
        DWORD cb = 0;
        hr = deser_dword(b, &cb);
        if (FAILED(hr)) return hr;
        if (cb == 0) { pv->bstrVal = NULL; return S_OK; }
        if ((cb & 1) || cb > b->size - b->pos) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        {
            DWORD wlen = cb / sizeof(WCHAR);
            pv->bstrVal = SysAllocStringLen(NULL, wlen > 0 ? wlen - 1 : 0);
            if (!pv->bstrVal) return E_OUTOFMEMORY;
            hr = deser_read(b, pv->bstrVal, cb);
            if (SUCCEEDED(hr)) { pv->bstrVal[wlen - 1] = 0; deser_skip_pad4(b); }
        }
        return hr;
    }
    case VT_BLOB:
    {
        DWORD cb = 0;
        hr = deser_dword(b, &cb);
        if (FAILED(hr)) return hr;
        if (cb > b->size - b->pos) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        pv->blob.cbSize = cb;
        if (cb > 0)
        {
            pv->blob.pBlobData = CoTaskMemAlloc(cb);
            if (!pv->blob.pBlobData) return E_OUTOFMEMORY;
            hr = deser_read(b, pv->blob.pBlobData, cb);
            if (SUCCEEDED(hr)) deser_skip_pad4(b);
        }
        return hr;
    }
    case VT_CF:
    {
        DWORD cb = 0, fmt = 0;
        hr = deser_dword(b, &cb);
        if (SUCCEEDED(hr)) hr = deser_dword(b, &fmt);
        if (FAILED(hr)) return hr;
        if (cb < sizeof(DWORD) || (cb - sizeof(DWORD)) > b->size - b->pos)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        pv->pclipdata = CoTaskMemAlloc(sizeof(CLIPDATA));
        if (!pv->pclipdata) return E_OUTOFMEMORY;
        pv->pclipdata->cbSize = cb;
        pv->pclipdata->ulClipFmt = fmt;
        pv->pclipdata->pClipData = NULL;
        if (cb > sizeof(DWORD))
        {
            pv->pclipdata->pClipData = CoTaskMemAlloc(cb - sizeof(DWORD));
            if (!pv->pclipdata->pClipData) return E_OUTOFMEMORY;
            hr = deser_read(b, pv->pclipdata->pClipData, cb - sizeof(DWORD));
            if (SUCCEEDED(hr)) deser_skip_pad4(b);
        }
        return hr;
    }
    case VT_STREAM:
    {
        DWORD cb = 0;
        HGLOBAL hglob;
        IStream *stm = NULL;
        LARGE_INTEGER zero = {{0}};

        hr = deser_dword(b, &cb);
        if (FAILED(hr)) return hr;
        if (cb > b->size - b->pos) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

        hglob = GlobalAlloc(GMEM_MOVEABLE, 0);
        if (!hglob) return E_OUTOFMEMORY;
        hr = CreateStreamOnHGlobal(hglob, TRUE, &stm);
        if (FAILED(hr)) { GlobalFree(hglob); return hr; }
        if (cb > 0)
        {
            ULONG wr = 0;
            hr = IStream_Write(stm, b->data + b->pos, cb, &wr);
            if (SUCCEEDED(hr)) { b->pos += cb; deser_skip_pad4(b); }
        }
        if (SUCCEEDED(hr))
            hr = IStream_Seek(stm, zero, STREAM_SEEK_SET, NULL);
        if (FAILED(hr)) { IStream_Release(stm); return hr; }
        pv->pStream = stm;
        return S_OK;
    }
    default:
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    }
}

HRESULT WINAPI StgDeserializePropVariant(const SERIALIZEDPROPERTYVALUE *pprop,
                                         ULONG cbmax, PROPVARIANT *ppropvar)
{
    struct deser_buf b;
    HRESULT hr;

    TRACE("(%p, %lu, %p)\n", pprop, cbmax, ppropvar);

    if (!ppropvar)
        return E_INVALIDARG;

    memset(ppropvar, 0, sizeof(*ppropvar));

    if (!pprop)
        return E_INVALIDARG;

    if (cbmax < sizeof(DWORD))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    b.data = (const BYTE *)pprop;
    b.size = cbmax;
    b.pos = 0;

    hr = deser_propvar_typed(&b, ppropvar, 0);
    if (FAILED(hr))
    {
        PropVariantClear(ppropvar);
        memset(ppropvar, 0, sizeof(*ppropvar));
        return hr;
    }

    if (!propvar_is_valid(ppropvar))
    {
        PropVariantClear(ppropvar);
        memset(ppropvar, 0, sizeof(*ppropvar));
        return E_FAIL;
    }

    return S_OK;
}
