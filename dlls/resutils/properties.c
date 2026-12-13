/*
 * Cluster property list and parameter block utilities (resutils.dll)
 *
 * Copyright 2026 Wine Project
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

#include "resutils_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(resutils);

/* ==================== Internal Property List Helpers ==================== */

static DWORD clusprop_entry_size(const CLUSPROP_VALUE *val)
{
    return sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(val->cbLength);
}

static const RESUTIL_PROPERTY_ITEM *find_table_item(const RESUTIL_PROPERTY_ITEM *table, LPCWSTR name)
{
    if (!table || !name)
        return NULL;

    while (table->Name)
    {
        if (!lstrcmpiW(table->Name, name))
            return table;
        table++;
    }
    return NULL;
}

static DWORD find_property_value(const void *prop_list, DWORD cb_list, LPCWSTR prop_name,
                                 const CLUSPROP_VALUE **out_val)
{
    const BYTE *ptr = prop_list;
    const BYTE *end;
    DWORD count, i;

    if (!prop_list || !prop_name || cb_list < sizeof(DWORD))
        return ERROR_INVALID_PARAMETER;

    end = ptr + cb_list;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_PROPERTY_NAME *name_hdr;
        const CLUSPROP_VALUE *val_hdr;
        DWORD step;
        BOOL matched;

        if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
            return ERROR_INVALID_PARAMETER;

        name_hdr = (const CLUSPROP_PROPERTY_NAME *)ptr;
        if (name_hdr->Syntax.dw != CLUSPROP_SYNTAX_NAME)
            return ERROR_INVALID_PARAMETER;

        step = clusprop_entry_size((const CLUSPROP_VALUE *)name_hdr);
        if ((SIZE_T)(end - ptr) < step)
            return ERROR_INVALID_PARAMETER;

        matched = !lstrcmpiW(name_hdr->sz, prop_name);
        ptr += step;

        if ((SIZE_T)(end - ptr) < sizeof(DWORD))
            return ERROR_INVALID_PARAMETER;

        if (matched)
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
                return ERROR_FILE_NOT_FOUND;

            if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
                return ERROR_INVALID_PARAMETER;

            val_hdr = (const CLUSPROP_VALUE *)ptr;
            step = clusprop_entry_size(val_hdr);
            if ((SIZE_T)(end - ptr) < step)
                return ERROR_INVALID_PARAMETER;

            *out_val = val_hdr;
            return ERROR_SUCCESS;
        }

        while ((SIZE_T)(end - ptr) >= sizeof(DWORD))
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
                return ERROR_INVALID_PARAMETER;
            val_hdr = (const CLUSPROP_VALUE *)ptr;
            step = clusprop_entry_size(val_hdr);
            if ((SIZE_T)(end - ptr) < step)
                return ERROR_INVALID_PARAMETER;
            ptr += step;
        }
    }

    return ERROR_FILE_NOT_FOUND;
}

static DWORD reg_type_from_clusprop_format(DWORD format)
{
    switch (format)
    {
    case CLUSPROP_FORMAT_BINARY:              return REG_BINARY;
    case CLUSPROP_FORMAT_DWORD:               return REG_DWORD;
    case CLUSPROP_FORMAT_LONG:                return REG_DWORD;
    case CLUSPROP_FORMAT_WORD:                return REG_DWORD;
    case CLUSPROP_FORMAT_SZ:                  return REG_SZ;
    case CLUSPROP_FORMAT_EXPAND_SZ:           return REG_EXPAND_SZ;
    case CLUSPROP_FORMAT_EXPANDED_SZ:         return REG_EXPAND_SZ;
    case CLUSPROP_FORMAT_MULTI_SZ:            return REG_MULTI_SZ;
    case CLUSPROP_FORMAT_ULARGE_INTEGER:      return REG_QWORD;
    case CLUSPROP_FORMAT_LARGE_INTEGER:       return REG_QWORD;
    case CLUSPROP_FORMAT_FILETIME:            return REG_BINARY;
    case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR: return REG_BINARY;
    default:                                  return REG_BINARY;
    }
}

static DWORD clusprop_format_from_reg_type(DWORD reg_type)
{
    switch (reg_type)
    {
    case REG_DWORD:     return CLUSPROP_FORMAT_DWORD;
    case REG_QWORD:     return CLUSPROP_FORMAT_ULARGE_INTEGER;
    case REG_SZ:        return CLUSPROP_FORMAT_SZ;
    case REG_EXPAND_SZ: return CLUSPROP_FORMAT_EXPAND_SZ;
    case REG_MULTI_SZ:  return CLUSPROP_FORMAT_MULTI_SZ;
    case REG_BINARY:
    default:            return CLUSPROP_FORMAT_BINARY;
    }
}

static DWORD write_prop_entry(BYTE **cursor, DWORD *remaining, LPCWSTR name,
                              DWORD format, const void *data, DWORD cb_data)
{
    DWORD name_cb = (lstrlenW(name) + 1) * sizeof(WCHAR);
    DWORD name_total = sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(name_cb);
    DWORD val_total = sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(cb_data);
    DWORD total = name_total + val_total + sizeof(DWORD);
    BYTE *p;
    CLUSPROP_VALUE *hdr;

    if (*remaining < total)
        return ERROR_MORE_DATA;

    p = *cursor;
    hdr = (CLUSPROP_VALUE *)p;
    hdr->Syntax.dw = CLUSPROP_SYNTAX_NAME;
    hdr->cbLength = name_cb;
    memset(p + sizeof(CLUSPROP_VALUE), 0, ALIGN_CLUSPROP(name_cb));
    memcpy(p + sizeof(CLUSPROP_VALUE), name, name_cb);
    p += name_total;

    hdr = (CLUSPROP_VALUE *)p;
    hdr->Syntax.dw = CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, format);
    hdr->cbLength = cb_data;
    if (ALIGN_CLUSPROP(cb_data))
        memset(p + sizeof(CLUSPROP_VALUE), 0, ALIGN_CLUSPROP(cb_data));
    if (cb_data && data)
        memcpy(p + sizeof(CLUSPROP_VALUE), data, cb_data);
    p += val_total;

    *(DWORD *)p = CLUSPROP_SYNTAX_ENDMARK;
    p += sizeof(DWORD);

    *cursor = p;
    *remaining -= total;
    return ERROR_SUCCESS;
}

static DWORD prop_entry_needed_size(LPCWSTR name, DWORD cb_data)
{
    DWORD name_cb = (lstrlenW(name) + 1) * sizeof(WCHAR);
    return sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(name_cb)
         + sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(cb_data)
         + sizeof(DWORD);
}

/* ==================== ResUtilFind*Property ==================== */

DWORD WINAPI ResUtilFindBinaryProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                       LPCWSTR pszPropertyName, LPBYTE *pbPropertyValue,
                                       LPDWORD pcbPropertyValueSize)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pbPropertyValue, pcbPropertyValueSize);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_BINARY)
        return ERROR_INVALID_PARAMETER;

    if (pbPropertyValue)
    {
        LPBYTE copy = NULL;
        if (val->cbLength)
        {
            copy = LocalAlloc(LMEM_FIXED, val->cbLength);
            if (!copy)
                return ERROR_NOT_ENOUGH_MEMORY;
            memcpy(copy, (const BYTE *)val + sizeof(CLUSPROP_VALUE), val->cbLength);
        }
        *pbPropertyValue = copy;
    }

    if (pcbPropertyValueSize)
        *pcbPropertyValueSize = val->cbLength;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindDwordProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                      LPCWSTR pszPropertyName, LPDWORD pdwPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pdwPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_DWORD || val->cbLength != sizeof(DWORD))
        return ERROR_INVALID_PARAMETER;

    if (pdwPropertyValue)
        *pdwPropertyValue = ((const CLUSPROP_DWORD *)val)->dw;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindLongProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                     LPCWSTR pszPropertyName, LPLONG plPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), plPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_LONG || val->cbLength != sizeof(LONG))
        return ERROR_INVALID_PARAMETER;

    if (plPropertyValue)
        *plPropertyValue = ((const CLUSPROP_LONG *)val)->l;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindFileTimeProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                         LPCWSTR pszPropertyName, LPFILETIME pftPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pftPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_FILETIME || val->cbLength != sizeof(FILETIME))
        return ERROR_INVALID_PARAMETER;

    if (pftPropertyValue)
        *pftPropertyValue = ((const CLUSPROP_FILETIME *)val)->ft;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindULargeIntegerProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                              LPCWSTR pszPropertyName, PULONGLONG plPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), plPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_ULARGE_INTEGER || val->cbLength != sizeof(ULONGLONG))
        return ERROR_INVALID_PARAMETER;

    if (plPropertyValue)
        *plPropertyValue = ((const CLUSPROP_ULARGE_INTEGER *)val)->li.QuadPart;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindSzProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                   LPCWSTR pszPropertyName, LPWSTR *pszPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pszPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPAND_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPANDED_SZ)
        return ERROR_INVALID_PARAMETER;

    if (pszPropertyValue)
    {
        LPWSTR copy;
        DWORD alloc_len = val->cbLength ? val->cbLength : sizeof(WCHAR);
        copy = LocalAlloc(LPTR, alloc_len + sizeof(WCHAR));
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        if (val->cbLength)
            memcpy(copy, ((const CLUSPROP_SZ *)val)->sz, val->cbLength);
        *pszPropertyValue = copy;
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindExpandSzProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                         LPCWSTR pszPropertyName, LPWSTR *pszPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pszPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPAND_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPANDED_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_SZ)
        return ERROR_INVALID_PARAMETER;

    if (pszPropertyValue)
    {
        LPWSTR copy;
        DWORD alloc_len = val->cbLength ? val->cbLength : sizeof(WCHAR);
        copy = LocalAlloc(LPTR, alloc_len + sizeof(WCHAR));
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        if (val->cbLength)
            memcpy(copy, ((const CLUSPROP_SZ *)val)->sz, val->cbLength);
        *pszPropertyValue = copy;
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindExpandedSzProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                           LPCWSTR pszPropertyName, LPWSTR *pszPropertyValue)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pszPropertyValue);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPAND_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPANDED_SZ &&
        val->Syntax.s.wFormat != CLUSPROP_FORMAT_SZ)
        return ERROR_INVALID_PARAMETER;

    if (pszPropertyValue)
    {
        LPWSTR raw = NULL, expanded;
        DWORD alloc_len = val->cbLength ? val->cbLength : sizeof(WCHAR);
        raw = LocalAlloc(LPTR, alloc_len + sizeof(WCHAR));
        if (!raw)
            return ERROR_NOT_ENOUGH_MEMORY;
        if (val->cbLength)
            memcpy(raw, ((const CLUSPROP_SZ *)val)->sz, val->cbLength);

        if (val->Syntax.s.wFormat == CLUSPROP_FORMAT_EXPAND_SZ)
        {
            expanded = ResUtilExpandEnvironmentStrings(raw);
            LocalFree(raw);
            if (!expanded)
                return GetLastError();
            *pszPropertyValue = expanded;
        }
        else
        {
            *pszPropertyValue = raw;
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindMultiSzProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                        LPCWSTR pszPropertyName, LPWSTR *pszPropertyValue,
                                        LPDWORD pcbPropertyValueSize)
{
    const CLUSPROP_VALUE *val;
    DWORD err;

    TRACE("(%p, %lu, %s, %p, %p)\n", pPropertyList, cbPropertyListSize,
          debugstr_w(pszPropertyName), pszPropertyValue, pcbPropertyValueSize);

    err = find_property_value(pPropertyList, cbPropertyListSize, pszPropertyName, &val);
    if (err != ERROR_SUCCESS)
        return err;

    if (val->Syntax.s.wFormat != CLUSPROP_FORMAT_MULTI_SZ)
        return ERROR_INVALID_PARAMETER;

    if (pszPropertyValue)
    {
        LPWSTR copy = NULL;
        if (val->cbLength)
        {
            copy = LocalAlloc(LMEM_FIXED, val->cbLength);
            if (!copy)
                return ERROR_NOT_ENOUGH_MEMORY;
            memcpy(copy, ((const CLUSPROP_SZ *)val)->sz, val->cbLength);
        }
        *pszPropertyValue = copy;
    }

    if (pcbPropertyValueSize)
        *pcbPropertyValueSize = val->cbLength;

    return ERROR_SUCCESS;
}

/* ==================== ResUtilGet*Property ==================== */

static DWORD advance_value_list(const CLUSPROP_VALUE *val, LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    DWORD step = clusprop_entry_size(val);
    if (!ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;
    if (*pcbPropertyListSize < step)
        return ERROR_INVALID_PARAMETER;
    *ppPropertyList += step;
    *pcbPropertyListSize -= step;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilGetBinaryProperty(LPBYTE *ppbOutValue, LPDWORD pcbOutValueSize,
                                      const PCLUSPROP_BINARY pValueStruct,
                                      const LPBYTE pbOldValue, DWORD cbOldValueSize,
                                      LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    DWORD step, out_size;
    const BYTE *src;
    LPBYTE copy = NULL;

    TRACE("(%p, %p, %p, %p, %lu, %p, %p)\n", ppbOutValue, pcbOutValueSize, pValueStruct,
          pbOldValue, cbOldValueSize, ppPropertyList, pcbPropertyListSize);

    if (!ppbOutValue || !pcbOutValueSize || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_VALUE) ||
        pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_BINARY)
        return ERROR_INVALID_PARAMETER;

    step = clusprop_entry_size((const CLUSPROP_VALUE *)pValueStruct);
    if (*pcbPropertyListSize < step)
        return ERROR_INVALID_PARAMETER;

    if (pValueStruct->cbLength == 0 && pbOldValue && cbOldValueSize)
    {
        src = pbOldValue;
        out_size = cbOldValueSize;
    }
    else
    {
        src = pValueStruct->rgb;
        out_size = pValueStruct->cbLength;
    }

    if (out_size)
    {
        copy = LocalAlloc(LMEM_FIXED, out_size);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        memcpy(copy, src, out_size);
    }

    LocalFree(*ppbOutValue);
    *ppbOutValue = copy;
    *pcbOutValueSize = out_size;

    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

DWORD WINAPI ResUtilGetDwordProperty(LPDWORD pdwOutValue, const PCLUSPROP_DWORD pValueStruct,
                                     DWORD dwOldValue, DWORD dwMinimum, DWORD dwMaximum,
                                     LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    DWORD val;

    TRACE("(%p, %p, %lu, %lu, %lu, %p, %p)\n", pdwOutValue, pValueStruct, dwOldValue,
          dwMinimum, dwMaximum, ppPropertyList, pcbPropertyListSize);

    if (!pdwOutValue || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_DWORD) ||
        pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_DWORD ||
        pValueStruct->cbLength != sizeof(DWORD))
        return ERROR_INVALID_PARAMETER;

    val = pValueStruct->dw;
    if ((dwMinimum || dwMaximum) && (val < dwMinimum || val > dwMaximum))
        return ERROR_INVALID_PARAMETER;

    *pdwOutValue = val;
    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

DWORD WINAPI ResUtilGetLongProperty(LPLONG plOutValue, const PCLUSPROP_LONG pValueStruct,
                                    LONG lOldValue, LONG lMinimum, LONG lMaximum,
                                    LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    LONG val;

    TRACE("(%p, %p, %ld, %ld, %ld, %p, %p)\n", plOutValue, pValueStruct, lOldValue,
          lMinimum, lMaximum, ppPropertyList, pcbPropertyListSize);

    if (!plOutValue || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_LONG) ||
        pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_LONG ||
        pValueStruct->cbLength != sizeof(LONG))
        return ERROR_INVALID_PARAMETER;

    val = pValueStruct->l;
    if ((lMinimum || lMaximum) && (val < lMinimum || val > lMaximum))
        return ERROR_INVALID_PARAMETER;

    *plOutValue = val;
    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

DWORD WINAPI ResUtilGetFileTimeProperty(LPFILETIME pftOutValue, const PCLUSPROP_FILETIME pValueStruct,
                                        FILETIME ftOldValue, FILETIME ftMinimum, FILETIME ftMaximum,
                                        LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    ULARGE_INTEGER val, min_v, max_v;

    TRACE("(%p, %p, %p, %p)\n", pftOutValue, pValueStruct, ppPropertyList, pcbPropertyListSize);

    if (!pftOutValue || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_FILETIME) ||
        pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_FILETIME ||
        pValueStruct->cbLength != sizeof(FILETIME))
        return ERROR_INVALID_PARAMETER;

    val.LowPart = pValueStruct->ft.dwLowDateTime;
    val.HighPart = pValueStruct->ft.dwHighDateTime;
    min_v.LowPart = ftMinimum.dwLowDateTime;
    min_v.HighPart = ftMinimum.dwHighDateTime;
    max_v.LowPart = ftMaximum.dwLowDateTime;
    max_v.HighPart = ftMaximum.dwHighDateTime;

    if ((min_v.QuadPart || max_v.QuadPart) && (val.QuadPart < min_v.QuadPart || val.QuadPart > max_v.QuadPart))
        return ERROR_INVALID_PARAMETER;

    *pftOutValue = pValueStruct->ft;
    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

DWORD WINAPI ResUtilGetSzProperty(LPWSTR *ppszOutValue, const PCLUSPROP_SZ pValueStruct,
                                  LPCWSTR pszOldValue, LPBYTE *ppPropertyList,
                                  LPDWORD pcbPropertyListSize)
{
    DWORD step;
    LPWSTR copy;

    TRACE("(%p, %p, %s, %p, %p)\n", ppszOutValue, pValueStruct, debugstr_w(pszOldValue),
          ppPropertyList, pcbPropertyListSize);

    if (!ppszOutValue || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_VALUE) ||
        (pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_SZ &&
         pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPAND_SZ &&
         pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_EXPANDED_SZ))
        return ERROR_INVALID_PARAMETER;

    step = clusprop_entry_size((const CLUSPROP_VALUE *)pValueStruct);
    if (*pcbPropertyListSize < step)
        return ERROR_INVALID_PARAMETER;

    if (pValueStruct->cbLength == 0 && pszOldValue)
    {
        copy = ResUtilDupString(pszOldValue);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
    }
    else
    {
        DWORD alloc_len = pValueStruct->cbLength ? pValueStruct->cbLength : sizeof(WCHAR);
        copy = LocalAlloc(LPTR, alloc_len + sizeof(WCHAR));
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        if (pValueStruct->cbLength)
            memcpy(copy, pValueStruct->sz, pValueStruct->cbLength);
    }

    LocalFree(*ppszOutValue);
    *ppszOutValue = copy;

    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

DWORD WINAPI ResUtilGetMultiSzProperty(LPWSTR *ppszOutValue, LPDWORD pcbOutValueSize,
                                       const PCLUSPROP_SZ pValueStruct,
                                       LPCWSTR pszOldValue, DWORD cbOldValueSize,
                                       LPBYTE *ppPropertyList, LPDWORD pcbPropertyListSize)
{
    DWORD step, out_size;
    const void *src;
    LPWSTR copy = NULL;

    TRACE("(%p, %p, %p, %p, %lu, %p, %p)\n", ppszOutValue, pcbOutValueSize, pValueStruct,
          pszOldValue, cbOldValueSize, ppPropertyList, pcbPropertyListSize);

    if (!ppszOutValue || !pcbOutValueSize || !pValueStruct || !ppPropertyList || !pcbPropertyListSize)
        return ERROR_INVALID_PARAMETER;

    if (*pcbPropertyListSize < sizeof(CLUSPROP_VALUE) ||
        pValueStruct->Syntax.s.wFormat != CLUSPROP_FORMAT_MULTI_SZ)
        return ERROR_INVALID_PARAMETER;

    step = clusprop_entry_size((const CLUSPROP_VALUE *)pValueStruct);
    if (*pcbPropertyListSize < step)
        return ERROR_INVALID_PARAMETER;

    if (pValueStruct->cbLength == 0 && pszOldValue && cbOldValueSize)
    {
        src = pszOldValue;
        out_size = cbOldValueSize;
    }
    else
    {
        src = pValueStruct->sz;
        out_size = pValueStruct->cbLength;
    }

    if (out_size)
    {
        copy = LocalAlloc(LMEM_FIXED, out_size);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        memcpy(copy, src, out_size);
    }

    LocalFree(*ppszOutValue);
    *ppszOutValue = copy;
    *pcbOutValueSize = out_size;

    return advance_value_list((const CLUSPROP_VALUE *)pValueStruct, ppPropertyList, pcbPropertyListSize);
}

/* ==================== Property Table Reading / Sizing / Enumeration ==================== */

static DWORD get_item_default_data(const RESUTIL_PROPERTY_ITEM *item, const void **data, DWORD *cb_data,
                                   DWORD *dword_buf, ULONGLONG *qword_buf)
{
    switch (item->Format)
    {
    case CLUSPROP_FORMAT_DWORD:
    case CLUSPROP_FORMAT_LONG:
        *dword_buf = item->u.Default;
        *data = dword_buf;
        *cb_data = sizeof(DWORD);
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_WORD:
        *dword_buf = item->u.Default & 0xffff;
        *data = dword_buf;
        *cb_data = sizeof(WORD);
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_ULARGE_INTEGER:
    case CLUSPROP_FORMAT_LARGE_INTEGER:
    case CLUSPROP_FORMAT_FILETIME:
        if (item->u.lpDefault)
            memcpy(qword_buf, item->u.lpDefault, sizeof(ULONGLONG));
        else
            *qword_buf = 0;
        *data = qword_buf;
        *cb_data = sizeof(ULONGLONG);
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_SZ:
    case CLUSPROP_FORMAT_EXPAND_SZ:
    case CLUSPROP_FORMAT_EXPANDED_SZ:
        if (item->u.lpDefault)
        {
            *data = item->u.lpDefault;
            *cb_data = (lstrlenW((LPCWSTR)item->u.lpDefault) + 1) * sizeof(WCHAR);
        }
        else
        {
            static const WCHAR empty[] = L"";
            *data = empty;
            *cb_data = sizeof(WCHAR);
        }
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_MULTI_SZ:
        if (item->u.lpDefault)
        {
            const WCHAR *p = item->u.lpDefault;
            while (*p) p += lstrlenW(p) + 1;
            *data = item->u.lpDefault;
            *cb_data = (DWORD)((p - (const WCHAR *)item->u.lpDefault + 1) * sizeof(WCHAR));
        }
        else
        {
            static const WCHAR empty_multi[2] = { 0, 0 };
            *data = empty_multi;
            *cb_data = 2 * sizeof(WCHAR);
        }
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_BINARY:
    case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
        if (item->u.lpDefault)
        {
            const RESUTIL_BINARY_DATA *bd = item->u.lpDefault;
            *data = bd->pbData;
            *cb_data = bd->cbData;
        }
        else
        {
            *data = NULL;
            *cb_data = 0;
        }
        return ERROR_SUCCESS;
    default:
        return ERROR_INVALID_PARAMETER;
    }
}

static DWORD query_item_from_reg(HKEY hkey, const RESUTIL_PROPERTY_ITEM *item,
                                 LPBYTE *alloc_buf, const void **data, DWORD *cb_data,
                                 DWORD *dword_buf, ULONGLONG *qword_buf)
{
    LPCWSTR val_name = item->KeyName ? item->KeyName : item->Name;
    DWORD type = 0, size = 0, err;

    *alloc_buf = NULL;
    if (!hkey)
        return get_item_default_data(item, data, cb_data, dword_buf, qword_buf);

    err = ClusterRegQueryValue(hkey, val_name, &type, NULL, &size);
    if (err == ERROR_FILE_NOT_FOUND)
        return get_item_default_data(item, data, cb_data, dword_buf, qword_buf);
    if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
        return err;

    *alloc_buf = LocalAlloc(LPTR, size ? size : sizeof(WCHAR));
    if (!*alloc_buf)
        return ERROR_NOT_ENOUGH_MEMORY;

    err = ClusterRegQueryValue(hkey, val_name, &type, *alloc_buf, &size);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(*alloc_buf);
        *alloc_buf = NULL;
        return err;
    }

    *data = *alloc_buf;
    *cb_data = size;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilGetPropertySize(HKEY hkeyClusterKey,
                                    const PRESUTIL_PROPERTY_ITEM pPropertyTableItem,
                                    LPDWORD pcbOutPropertyListSize, LPDWORD pnPropertyCount)
{
    LPBYTE alloc_buf = NULL;
    const void *data = NULL;
    DWORD cb_data = 0, dword_buf = 0, err;
    ULONGLONG qword_buf = 0;

    TRACE("(%p, %p, %p, %p)\n", hkeyClusterKey, pPropertyTableItem, pcbOutPropertyListSize, pnPropertyCount);

    if (!pPropertyTableItem || !pPropertyTableItem->Name || !pcbOutPropertyListSize || !pnPropertyCount)
        return ERROR_INVALID_PARAMETER;

    err = query_item_from_reg(hkeyClusterKey, pPropertyTableItem, &alloc_buf, &data, &cb_data,
                              &dword_buf, &qword_buf);
    LocalFree(alloc_buf);
    if (err != ERROR_SUCCESS)
        return err;

    *pcbOutPropertyListSize += prop_entry_needed_size(pPropertyTableItem->Name, cb_data);
    (*pnPropertyCount)++;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilGetProperty(HKEY hkeyClusterKey,
                                const PRESUTIL_PROPERTY_ITEM pPropertyTableItem,
                                PVOID *pOutPropertyItem, LPDWORD pcbOutPropertyItemSize)
{
    LPBYTE alloc_buf = NULL;
    const void *data = NULL;
    DWORD cb_data = 0, dword_buf = 0, err;
    ULONGLONG qword_buf = 0;
    BYTE *cursor;

    TRACE("(%p, %p, %p, %p)\n", hkeyClusterKey, pPropertyTableItem, pOutPropertyItem, pcbOutPropertyItemSize);

    if (!pPropertyTableItem || !pPropertyTableItem->Name || !pOutPropertyItem || !*pOutPropertyItem ||
        !pcbOutPropertyItemSize)
        return ERROR_INVALID_PARAMETER;

    err = query_item_from_reg(hkeyClusterKey, pPropertyTableItem, &alloc_buf, &data, &cb_data,
                              &dword_buf, &qword_buf);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(alloc_buf);
        return err;
    }

    cursor = *pOutPropertyItem;
    err = write_prop_entry(&cursor, pcbOutPropertyItemSize, pPropertyTableItem->Name,
                           pPropertyTableItem->Format, data, cb_data);
    LocalFree(alloc_buf);
    if (err == ERROR_SUCCESS)
        *pOutPropertyItem = cursor;

    return err;
}

DWORD WINAPI ResUtilGetProperties(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                  PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                  LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD required = sizeof(DWORD) + sizeof(DWORD);
    DWORD count = 0, remaining, err;
    BYTE *cursor;

    TRACE("(%p, %p, %p, %lu, %p, %p)\n", hkeyClusterKey, pPropertyTable, pOutPropertyList,
          cbOutPropertyListSize, pcbBytesReturned, pcbRequired);

    if (!pPropertyTable || !pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    for (item = pPropertyTable; item->Name; item++)
    {
        err = ResUtilGetPropertySize(hkeyClusterKey, (PRESUTIL_PROPERTY_ITEM)item, &required, &count);
        if (err != ERROR_SUCCESS)
            return err;
    }

    if (!pOutPropertyList || cbOutPropertyListSize < required)
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    cursor = pOutPropertyList;
    *(DWORD *)cursor = count;
    cursor += sizeof(DWORD);
    remaining = cbOutPropertyListSize - sizeof(DWORD);

    for (item = pPropertyTable; item->Name; item++)
    {
        PVOID out_ptr = cursor;
        err = ResUtilGetProperty(hkeyClusterKey, (PRESUTIL_PROPERTY_ITEM)item, &out_ptr, &remaining);
        if (err != ERROR_SUCCESS)
        {
            *pcbRequired = required;
            return err;
        }
        cursor = out_ptr;
    }

    if (remaining < sizeof(DWORD))
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    *(DWORD *)cursor = CLUSPROP_SYNTAX_ENDMARK;
    cursor += sizeof(DWORD);

    *pcbBytesReturned = (DWORD)(cursor - (BYTE *)pOutPropertyList);
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilAddUnknownProperties(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                         PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                         LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    WCHAR val_name[MAX_PATH];
    DWORD idx = 0, required, cur_len, remaining, err;
    BYTE *cursor;
    DWORD count;

    TRACE("(%p, %p, %p, %lu, %p, %p)\n", hkeyClusterKey, pPropertyTable, pOutPropertyList,
          cbOutPropertyListSize, pcbBytesReturned, pcbRequired);

    if (!pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    cur_len = *pcbBytesReturned;
    required = *pcbRequired ? *pcbRequired : (cur_len ? cur_len : sizeof(DWORD) + sizeof(DWORD));
    count = (pOutPropertyList && cur_len >= sizeof(DWORD)) ? *(DWORD *)pOutPropertyList : 0;

    if (pOutPropertyList && cur_len >= 2 * sizeof(DWORD))
    {
        /* Overwrite trailing endmark */
        cursor = (BYTE *)pOutPropertyList + cur_len - sizeof(DWORD);
        remaining = cbOutPropertyListSize - (cur_len - sizeof(DWORD));
    }
    else if (pOutPropertyList && cbOutPropertyListSize >= sizeof(DWORD))
    {
        cursor = (BYTE *)pOutPropertyList + sizeof(DWORD);
        remaining = cbOutPropertyListSize - sizeof(DWORD);
        required = 2 * sizeof(DWORD);
    }
    else
    {
        cursor = NULL;
        remaining = 0;
    }

    for (idx = 0; ; idx++)
    {
        DWORD cch_name = ARRAY_SIZE(val_name), reg_type = 0, cb_data = 0;
        LPBYTE data = NULL;
        DWORD format, entry_sz;

        err = ClusterRegEnumValue(hkeyClusterKey, idx, val_name, &cch_name, &reg_type, NULL, &cb_data);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
            return err;

        if (pPropertyTable && find_table_item(pPropertyTable, val_name))
            continue;

        format = clusprop_format_from_reg_type(reg_type);
        entry_sz = prop_entry_needed_size(val_name, cb_data);
        required += entry_sz;

        if (cursor && remaining >= entry_sz + sizeof(DWORD))
        {
            if (cb_data)
            {
                data = LocalAlloc(LMEM_FIXED, cb_data);
                if (!data)
                    return ERROR_NOT_ENOUGH_MEMORY;
                cch_name = ARRAY_SIZE(val_name);
                err = ClusterRegEnumValue(hkeyClusterKey, idx, val_name, &cch_name, &reg_type, data, &cb_data);
                if (err != ERROR_SUCCESS)
                {
                    LocalFree(data);
                    return err;
                }
            }
            write_prop_entry(&cursor, &remaining, val_name, format, data, cb_data);
            LocalFree(data);
            count++;
        }
        else
        {
            cursor = NULL;
        }
    }

    if (!cursor || remaining < sizeof(DWORD))
    {
        *pcbRequired = required;
        *pcbBytesReturned = 0;
        return ERROR_MORE_DATA;
    }

    *(DWORD *)pOutPropertyList = count;
    *(DWORD *)cursor = CLUSPROP_SYNTAX_ENDMARK;
    cursor += sizeof(DWORD);
    *pcbBytesReturned = (DWORD)(cursor - (BYTE *)pOutPropertyList);
    *pcbRequired = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilGetPrivateProperties(HKEY hkeyClusterKey, PVOID pOutPropertyList,
                                         DWORD cbOutPropertyListSize, LPDWORD pcbBytesReturned,
                                         LPDWORD pcbRequired)
{
    TRACE("(%p, %p, %lu, %p, %p)\n", hkeyClusterKey, pOutPropertyList, cbOutPropertyListSize,
          pcbBytesReturned, pcbRequired);

    if (!pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    return ResUtilAddUnknownProperties(hkeyClusterKey, NULL, pOutPropertyList, cbOutPropertyListSize,
                                       pcbBytesReturned, pcbRequired);
}

DWORD WINAPI ResUtilGetAllProperties(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                     PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                     LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    DWORD err;

    TRACE("(%p, %p, %p, %lu, %p, %p)\n", hkeyClusterKey, pPropertyTable, pOutPropertyList,
          cbOutPropertyListSize, pcbBytesReturned, pcbRequired);

    if (!pPropertyTable || !pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    err = ResUtilGetProperties(hkeyClusterKey, pPropertyTable, pOutPropertyList, cbOutPropertyListSize,
                               pcbBytesReturned, pcbRequired);
    if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
        return err;

    return ResUtilAddUnknownProperties(hkeyClusterKey, pPropertyTable,
                                       err == ERROR_SUCCESS ? pOutPropertyList : NULL,
                                       err == ERROR_SUCCESS ? cbOutPropertyListSize : 0,
                                       pcbBytesReturned, pcbRequired);
}

DWORD WINAPI ResUtilGetPropertyFormats(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                       PVOID pOutPropertyFormatList, DWORD cbPropertyFormatListSize,
                                       LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD count = 0, required = 2 * sizeof(DWORD), remaining;
    BYTE *cursor;

    TRACE("(%p, %p, %lu, %p, %p)\n", pPropertyTable, pOutPropertyFormatList,
          cbPropertyFormatListSize, pcbBytesReturned, pcbRequired);

    if (!pPropertyTable || !pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    for (item = pPropertyTable; item->Name; item++)
    {
        required += prop_entry_needed_size(item->Name, sizeof(DWORD));
        count++;
    }

    if (!pOutPropertyFormatList || cbPropertyFormatListSize < required)
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    cursor = pOutPropertyFormatList;
    *(DWORD *)cursor = count;
    cursor += sizeof(DWORD);
    remaining = cbPropertyFormatListSize - sizeof(DWORD);

    for (item = pPropertyTable; item->Name; item++)
    {
        DWORD fmt = item->Format;
        write_prop_entry(&cursor, &remaining, item->Name, CLUSPROP_FORMAT_DWORD, &fmt, sizeof(fmt));
    }

    *(DWORD *)cursor = CLUSPROP_SYNTAX_ENDMARK;
    cursor += sizeof(DWORD);

    *pcbBytesReturned = (DWORD)(cursor - (BYTE *)pOutPropertyFormatList);
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilEnumProperties(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                   LPWSTR pszOutProperties, DWORD cbOutPropertiesSize,
                                   LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD required = sizeof(WCHAR);
    LPWSTR p;

    TRACE("(%p, %p, %lu, %p, %p)\n", pPropertyTable, pszOutProperties, cbOutPropertiesSize,
          pcbBytesReturned, pcbRequired);

    if (!pPropertyTable || !pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    for (item = pPropertyTable; item->Name; item++)
        required += (lstrlenW(item->Name) + 1) * sizeof(WCHAR);

    if (!pszOutProperties || cbOutPropertiesSize < required)
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    p = pszOutProperties;
    for (item = pPropertyTable; item->Name; item++)
    {
        DWORD len = lstrlenW(item->Name) + 1;
        memcpy(p, item->Name, len * sizeof(WCHAR));
        p += len;
    }
    *p = 0;

    *pcbBytesReturned = required;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilEnumPrivateProperties(HKEY hkeyClusterKey, LPWSTR pszOutProperties,
                                          DWORD cbOutPropertiesSize, LPDWORD pcbBytesReturned,
                                          LPDWORD pcbRequired)
{
    WCHAR val_name[MAX_PATH];
    DWORD idx, required = sizeof(WCHAR), err;
    LPWSTR p;

    TRACE("(%p, %p, %lu, %p, %p)\n", hkeyClusterKey, pszOutProperties, cbOutPropertiesSize,
          pcbBytesReturned, pcbRequired);

    if (!pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    for (idx = 0; ; idx++)
    {
        DWORD cch = ARRAY_SIZE(val_name);
        err = ClusterRegEnumValue(hkeyClusterKey, idx, val_name, &cch, NULL, NULL, NULL);
        if (err == ERROR_NO_MORE_ITEMS)
            break;
        if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
            return err;
        required += (lstrlenW(val_name) + 1) * sizeof(WCHAR);
    }

    if (!pszOutProperties || cbOutPropertiesSize < required)
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    p = pszOutProperties;
    for (idx = 0; ; idx++)
    {
        DWORD cch = ARRAY_SIZE(val_name);
        DWORD len;
        err = ClusterRegEnumValue(hkeyClusterKey, idx, val_name, &cch, NULL, NULL, NULL);
        if (err == ERROR_NO_MORE_ITEMS)
            break;
        if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
            return err;
        len = lstrlenW(val_name) + 1;
        memcpy(p, val_name, len * sizeof(WCHAR));
        p += len;
    }
    *p = 0;

    *pcbBytesReturned = required;
    return ERROR_SUCCESS;
}

/* ==================== Verification and Setting ==================== */

DWORD WINAPI ResUtilVerifyPrivatePropertyList(const PVOID pInPropertyList, DWORD cbInPropertyListSize)
{
    const BYTE *ptr = pInPropertyList;
    const BYTE *end;
    DWORD count, i;

    TRACE("(%p, %lu)\n", pInPropertyList, cbInPropertyListSize);

    if (!pInPropertyList || cbInPropertyListSize < sizeof(DWORD))
        return ERROR_INVALID_PARAMETER;

    end = ptr + cbInPropertyListSize;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_VALUE *hdr;
        DWORD step;

        if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
            return ERROR_INVALID_PARAMETER;
        hdr = (const CLUSPROP_VALUE *)ptr;
        if (hdr->Syntax.dw != CLUSPROP_SYNTAX_NAME)
            return ERROR_INVALID_PARAMETER;
        step = clusprop_entry_size(hdr);
        if ((SIZE_T)(end - ptr) < step)
            return ERROR_INVALID_PARAMETER;
        ptr += step;

        while ((SIZE_T)(end - ptr) >= sizeof(DWORD))
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
                return ERROR_INVALID_PARAMETER;
            hdr = (const CLUSPROP_VALUE *)ptr;
            step = clusprop_entry_size(hdr);
            if ((SIZE_T)(end - ptr) < step)
                return ERROR_INVALID_PARAMETER;
            ptr += step;
        }
    }

    return ERROR_SUCCESS;
}

static DWORD apply_value_to_param_block(const RESUTIL_PROPERTY_ITEM *item, const CLUSPROP_VALUE *val,
                                        LPBYTE params)
{
    BYTE *dst;

    if (!params)
        return ERROR_SUCCESS;

    dst = params + item->Offset;

    switch (item->Format)
    {
    case CLUSPROP_FORMAT_DWORD:
        if (val->cbLength != sizeof(DWORD))
            return ERROR_INVALID_PARAMETER;
        *(DWORD *)dst = ((const CLUSPROP_DWORD *)val)->dw;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_LONG:
        if (val->cbLength != sizeof(LONG))
            return ERROR_INVALID_PARAMETER;
        *(LONG *)dst = ((const CLUSPROP_LONG *)val)->l;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_WORD:
        if (val->cbLength != sizeof(WORD))
            return ERROR_INVALID_PARAMETER;
        *(WORD *)dst = ((const CLUSPROP_WORD *)val)->w;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_ULARGE_INTEGER:
        if (val->cbLength != sizeof(ULONGLONG))
            return ERROR_INVALID_PARAMETER;
        *(ULONGLONG *)dst = ((const CLUSPROP_ULARGE_INTEGER *)val)->li.QuadPart;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_LARGE_INTEGER:
        if (val->cbLength != sizeof(LONGLONG))
            return ERROR_INVALID_PARAMETER;
        *(LONGLONG *)dst = ((const CLUSPROP_LARGE_INTEGER *)val)->li.QuadPart;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_FILETIME:
        if (val->cbLength != sizeof(FILETIME))
            return ERROR_INVALID_PARAMETER;
        *(FILETIME *)dst = ((const CLUSPROP_FILETIME *)val)->ft;
        return ERROR_SUCCESS;
    case CLUSPROP_FORMAT_SZ:
    case CLUSPROP_FORMAT_EXPAND_SZ:
    case CLUSPROP_FORMAT_EXPANDED_SZ:
    {
        LPWSTR copy = LocalAlloc(LPTR, val->cbLength + sizeof(WCHAR));
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        if (val->cbLength)
            memcpy(copy, ((const CLUSPROP_SZ *)val)->sz, val->cbLength);
        LocalFree(*(LPWSTR *)dst);
        *(LPWSTR *)dst = copy;
        return ERROR_SUCCESS;
    }
    case CLUSPROP_FORMAT_MULTI_SZ:
    case CLUSPROP_FORMAT_BINARY:
    case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
    {
        RESUTIL_BINARY_DATA *bd = (RESUTIL_BINARY_DATA *)dst;
        LPBYTE copy = NULL;
        if (val->cbLength)
        {
            copy = LocalAlloc(LMEM_FIXED, val->cbLength);
            if (!copy)
                return ERROR_NOT_ENOUGH_MEMORY;
            memcpy(copy, (const BYTE *)val + sizeof(CLUSPROP_VALUE), val->cbLength);
        }
        LocalFree(bd->pbData);
        bd->pbData = copy;
        bd->cbData = val->cbLength;
        return ERROR_SUCCESS;
    }
    default:
        return ERROR_INVALID_PARAMETER;
    }
}

static DWORD verify_value_against_item(const RESUTIL_PROPERTY_ITEM *item, const CLUSPROP_VALUE *val)
{
    if (item->Flags & RESUTIL_PROPITEM_READ_ONLY)
        return ERROR_INVALID_PARAMETER;

    if (val->Syntax.s.wFormat != item->Format)
    {
        BOOL ok = (item->Format == CLUSPROP_FORMAT_EXPAND_SZ && val->Syntax.s.wFormat == CLUSPROP_FORMAT_SZ) ||
                  (item->Format == CLUSPROP_FORMAT_EXPANDED_SZ && (val->Syntax.s.wFormat == CLUSPROP_FORMAT_SZ ||
                                                                   val->Syntax.s.wFormat == CLUSPROP_FORMAT_EXPAND_SZ));
        if (!ok)
            return ERROR_INVALID_PARAMETER;
    }

    if (item->Format == CLUSPROP_FORMAT_DWORD)
    {
        DWORD v;
        if (val->cbLength != sizeof(DWORD))
            return ERROR_INVALID_PARAMETER;
        v = ((const CLUSPROP_DWORD *)val)->dw;
        if (item->Flags & RESUTIL_PROPITEM_SIGNED)
        {
            if (((LONG)item->Minimum || (LONG)item->Maximum) &&
                ((LONG)v < (LONG)item->Minimum || (LONG)v > (LONG)item->Maximum))
                return ERROR_INVALID_PARAMETER;
        }
        else if ((item->Minimum || item->Maximum) && (v < item->Minimum || v > item->Maximum))
        {
            return ERROR_INVALID_PARAMETER;
        }
    }
    else if (item->Format == CLUSPROP_FORMAT_LONG)
    {
        LONG v;
        if (val->cbLength != sizeof(LONG))
            return ERROR_INVALID_PARAMETER;
        v = ((const CLUSPROP_LONG *)val)->l;
        if (((LONG)item->Minimum || (LONG)item->Maximum) &&
            (v < (LONG)item->Minimum || v > (LONG)item->Maximum))
            return ERROR_INVALID_PARAMETER;
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilVerifyPropertyTable(const PRESUTIL_PROPERTY_ITEM pPropertyTable, PVOID Reserved,
                                        BOOL bAllowUnknownProperties, const PVOID pInPropertyList,
                                        DWORD cbInPropertyListSize, LPBYTE pOutParams)
{
    const BYTE *ptr = pInPropertyList;
    const BYTE *end;
    DWORD count, i, err;

    TRACE("(%p, %p, %d, %p, %lu, %p)\n", pPropertyTable, Reserved, bAllowUnknownProperties,
          pInPropertyList, cbInPropertyListSize, pOutParams);

    if (!pPropertyTable || !pInPropertyList || cbInPropertyListSize < sizeof(DWORD))
        return ERROR_INVALID_PARAMETER;

    err = ResUtilVerifyPrivatePropertyList(pInPropertyList, cbInPropertyListSize);
    if (err != ERROR_SUCCESS)
        return err;

    end = ptr + cbInPropertyListSize;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_PROPERTY_NAME *name_hdr = (const CLUSPROP_PROPERTY_NAME *)ptr;
        const RESUTIL_PROPERTY_ITEM *item = find_table_item(pPropertyTable, name_hdr->sz);
        const CLUSPROP_VALUE *val_hdr;

        ptr += clusprop_entry_size((const CLUSPROP_VALUE *)name_hdr);

        if (!item && !bAllowUnknownProperties)
            return ERROR_INVALID_PARAMETER;

        if (*(const DWORD *)ptr != CLUSPROP_SYNTAX_ENDMARK)
        {
            val_hdr = (const CLUSPROP_VALUE *)ptr;
            if (item)
            {
                err = verify_value_against_item(item, val_hdr);
                if (err != ERROR_SUCCESS)
                    return err;
                err = apply_value_to_param_block(item, val_hdr, pOutParams);
                if (err != ERROR_SUCCESS)
                    return err;
            }
        }

        while (ptr < end)
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            ptr += clusprop_entry_size((const CLUSPROP_VALUE *)ptr);
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetPrivatePropertyList(HKEY hkeyClusterKey, const PVOID pInPropertyList,
                                           DWORD cbInPropertyListSize)
{
    const BYTE *ptr = pInPropertyList;
    const BYTE *end;
    DWORD count, i, err;

    TRACE("(%p, %p, %lu)\n", hkeyClusterKey, pInPropertyList, cbInPropertyListSize);

    err = ResUtilVerifyPrivatePropertyList(pInPropertyList, cbInPropertyListSize);
    if (err != ERROR_SUCCESS)
        return err;

    end = ptr + cbInPropertyListSize;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_PROPERTY_NAME *name_hdr = (const CLUSPROP_PROPERTY_NAME *)ptr;
        LPCWSTR prop_name = name_hdr->sz;

        ptr += clusprop_entry_size((const CLUSPROP_VALUE *)name_hdr);

        if (*(const DWORD *)ptr != CLUSPROP_SYNTAX_ENDMARK)
        {
            const CLUSPROP_VALUE *val_hdr = (const CLUSPROP_VALUE *)ptr;
            DWORD reg_type = reg_type_from_clusprop_format(val_hdr->Syntax.s.wFormat);
            err = ClusterRegSetValue(hkeyClusterKey, prop_name, reg_type,
                                     (const BYTE *)val_hdr + sizeof(CLUSPROP_VALUE),
                                     val_hdr->cbLength);
            if (err != ERROR_SUCCESS)
                return err;
        }

        while (ptr < end)
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            ptr += clusprop_entry_size((const CLUSPROP_VALUE *)ptr);
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetUnknownProperties(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                         const PVOID pInPropertyList, DWORD cbInPropertyListSize)
{
    const BYTE *ptr = pInPropertyList;
    const BYTE *end;
    DWORD count, i, err;

    TRACE("(%p, %p, %p, %lu)\n", hkeyClusterKey, pPropertyTable, pInPropertyList, cbInPropertyListSize);

    err = ResUtilVerifyPrivatePropertyList(pInPropertyList, cbInPropertyListSize);
    if (err != ERROR_SUCCESS)
        return err;

    end = ptr + cbInPropertyListSize;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_PROPERTY_NAME *name_hdr = (const CLUSPROP_PROPERTY_NAME *)ptr;
        LPCWSTR prop_name = name_hdr->sz;
        BOOL known = pPropertyTable && find_table_item(pPropertyTable, prop_name) != NULL;

        ptr += clusprop_entry_size((const CLUSPROP_VALUE *)name_hdr);

        if (!known && *(const DWORD *)ptr != CLUSPROP_SYNTAX_ENDMARK)
        {
            const CLUSPROP_VALUE *val_hdr = (const CLUSPROP_VALUE *)ptr;
            DWORD reg_type = reg_type_from_clusprop_format(val_hdr->Syntax.s.wFormat);
            err = ClusterRegSetValue(hkeyClusterKey, prop_name, reg_type,
                                     (const BYTE *)val_hdr + sizeof(CLUSPROP_VALUE),
                                     val_hdr->cbLength);
            if (err != ERROR_SUCCESS)
                return err;
        }

        while (ptr < end)
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            ptr += clusprop_entry_size((const CLUSPROP_VALUE *)ptr);
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetPropertyTableEx(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                       PVOID Reserved, BOOL bAllowUnknownProperties,
                                       const PVOID pInPropertyList, DWORD cbInPropertyListSize,
                                       BOOL bForceWrite, LPBYTE pOutParams)
{
    const BYTE *ptr = pInPropertyList;
    const BYTE *end;
    DWORD count, i, err;

    TRACE("(%p, %p, %p, %d, %p, %lu, %d, %p)\n", hkeyClusterKey, pPropertyTable, Reserved,
          bAllowUnknownProperties, pInPropertyList, cbInPropertyListSize, bForceWrite, pOutParams);

    err = ResUtilVerifyPropertyTable(pPropertyTable, Reserved, bAllowUnknownProperties,
                                     pInPropertyList, cbInPropertyListSize, pOutParams);
    if (err != ERROR_SUCCESS)
        return err;

    end = ptr + cbInPropertyListSize;
    count = *(const DWORD *)ptr;
    ptr += sizeof(DWORD);

    for (i = 0; i < count; i++)
    {
        const CLUSPROP_PROPERTY_NAME *name_hdr = (const CLUSPROP_PROPERTY_NAME *)ptr;
        const RESUTIL_PROPERTY_ITEM *item = find_table_item(pPropertyTable, name_hdr->sz);

        ptr += clusprop_entry_size((const CLUSPROP_VALUE *)name_hdr);

        if (*(const DWORD *)ptr != CLUSPROP_SYNTAX_ENDMARK)
        {
            const CLUSPROP_VALUE *val_hdr = (const CLUSPROP_VALUE *)ptr;
            if (!item || !(item->Flags & RESUTIL_PROPITEM_IN_MEMORY))
            {
                LPCWSTR key_name = (item && item->KeyName) ? item->KeyName : name_hdr->sz;
                DWORD reg_type = reg_type_from_clusprop_format(item ? item->Format : val_hdr->Syntax.s.wFormat);
                err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type,
                                         (const BYTE *)val_hdr + sizeof(CLUSPROP_VALUE),
                                         val_hdr->cbLength);
                if (err != ERROR_SUCCESS)
                    return err;
            }
        }

        while (ptr < end)
        {
            if (*(const DWORD *)ptr == CLUSPROP_SYNTAX_ENDMARK)
            {
                ptr += sizeof(DWORD);
                break;
            }
            ptr += clusprop_entry_size((const CLUSPROP_VALUE *)ptr);
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetPropertyTable(HKEY hkeyClusterKey, const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                     PVOID Reserved, BOOL bAllowUnknownProperties,
                                     const PVOID pInPropertyList, DWORD cbInPropertyListSize,
                                     LPBYTE pOutParams)
{
    return ResUtilSetPropertyTableEx(hkeyClusterKey, pPropertyTable, Reserved, bAllowUnknownProperties,
                                     pInPropertyList, cbInPropertyListSize, FALSE, pOutParams);
}

/* ==================== Parameter Block Functions ==================== */

DWORD WINAPI ResUtilFreeParameterBlock(LPBYTE pOutParams, const LPBYTE pInParams,
                                       const PRESUTIL_PROPERTY_ITEM pPropertyTable)
{
    const RESUTIL_PROPERTY_ITEM *item;

    TRACE("(%p, %p, %p)\n", pOutParams, pInParams, pPropertyTable);

    if (!pOutParams || !pPropertyTable)
        return ERROR_INVALID_PARAMETER;

    for (item = pPropertyTable; item->Name; item++)
    {
        switch (item->Format)
        {
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPWSTR *out_str = (LPWSTR *)(pOutParams + item->Offset);
            LPWSTR in_str = pInParams ? *(LPWSTR *)(pInParams + item->Offset) : NULL;
            if (*out_str && *out_str != in_str)
                LocalFree(*out_str);
            *out_str = NULL;
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
        {
            RESUTIL_BINARY_DATA *out_bd = (RESUTIL_BINARY_DATA *)(pOutParams + item->Offset);
            const RESUTIL_BINARY_DATA *in_bd = pInParams ? (const RESUTIL_BINARY_DATA *)(pInParams + item->Offset) : NULL;
            if (out_bd->pbData && (!in_bd || out_bd->pbData != in_bd->pbData))
                LocalFree(out_bd->pbData);
            out_bd->pbData = NULL;
            out_bd->cbData = 0;
            break;
        }
        default:
            break;
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilDupParameterBlock(LPBYTE pOutParams, const LPBYTE pInParams,
                                      const PRESUTIL_PROPERTY_ITEM pPropertyTable)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD err = ERROR_SUCCESS;

    TRACE("(%p, %p, %p)\n", pOutParams, pInParams, pPropertyTable);

    if (!pOutParams || !pInParams || !pPropertyTable)
        return ERROR_INVALID_PARAMETER;

    for (item = pPropertyTable; item->Name; item++)
    {
        const BYTE *src = pInParams + item->Offset;
        BYTE *dst = pOutParams + item->Offset;

        switch (item->Format)
        {
        case CLUSPROP_FORMAT_DWORD:
        case CLUSPROP_FORMAT_LONG:
            *(DWORD *)dst = *(const DWORD *)src;
            break;
        case CLUSPROP_FORMAT_WORD:
            *(WORD *)dst = *(const WORD *)src;
            break;
        case CLUSPROP_FORMAT_ULARGE_INTEGER:
        case CLUSPROP_FORMAT_LARGE_INTEGER:
        case CLUSPROP_FORMAT_FILETIME:
            *(ULONGLONG *)dst = *(const ULONGLONG *)src;
            break;
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPCWSTR s = *(const LPCWSTR *)src;
            if (s)
            {
                LPWSTR copy = ResUtilDupString(s);
                if (!copy)
                {
                    err = ERROR_NOT_ENOUGH_MEMORY;
                    goto fail;
                }
                *(LPWSTR *)dst = copy;
            }
            else
            {
                *(LPWSTR *)dst = NULL;
            }
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
        {
            const RESUTIL_BINARY_DATA *in_bd = (const RESUTIL_BINARY_DATA *)src;
            RESUTIL_BINARY_DATA *out_bd = (RESUTIL_BINARY_DATA *)dst;
            if (in_bd->pbData && in_bd->cbData)
            {
                out_bd->pbData = LocalAlloc(LMEM_FIXED, in_bd->cbData);
                if (!out_bd->pbData)
                {
                    out_bd->cbData = 0;
                    err = ERROR_NOT_ENOUGH_MEMORY;
                    goto fail;
                }
                memcpy(out_bd->pbData, in_bd->pbData, in_bd->cbData);
                out_bd->cbData = in_bd->cbData;
            }
            else
            {
                out_bd->pbData = NULL;
                out_bd->cbData = 0;
            }
            break;
        }
        default:
            break;
        }
    }

    return ERROR_SUCCESS;

fail:
    ResUtilFreeParameterBlock(pOutParams, pInParams, pPropertyTable);
    return err;
}

DWORD WINAPI ResUtilGetPropertiesToParameterBlock(HKEY hkeyClusterKey,
                                                  const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                  LPBYTE pOutParams, BOOL bCheckForRequiredProperties,
                                                  LPWSTR *pszNameOfPropInError)
{
    const RESUTIL_PROPERTY_ITEM *item;

    TRACE("(%p, %p, %p, %d, %p)\n", hkeyClusterKey, pPropertyTable, pOutParams,
          bCheckForRequiredProperties, pszNameOfPropInError);

    if (!pPropertyTable || !pOutParams)
        return ERROR_INVALID_PARAMETER;

    if (pszNameOfPropInError)
        *pszNameOfPropInError = NULL;

    for (item = pPropertyTable; item->Name; item++)
    {
        LPCWSTR val_name = item->KeyName ? item->KeyName : item->Name;
        BYTE *dst = pOutParams + item->Offset;
        DWORD type = 0, size = 0, err;

        err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, NULL, &size);
        if (err == ERROR_FILE_NOT_FOUND)
        {
            if (bCheckForRequiredProperties && (item->Flags & RESUTIL_PROPITEM_REQUIRED))
            {
                if (pszNameOfPropInError)
                    *pszNameOfPropInError = item->Name;
                return ERROR_INVALID_PARAMETER;
            }
            switch (item->Format)
            {
            case CLUSPROP_FORMAT_DWORD:
            case CLUSPROP_FORMAT_LONG:
                *(DWORD *)dst = item->u.Default;
                break;
            case CLUSPROP_FORMAT_WORD:
                *(WORD *)dst = (WORD)item->u.Default;
                break;
            case CLUSPROP_FORMAT_ULARGE_INTEGER:
            case CLUSPROP_FORMAT_LARGE_INTEGER:
            case CLUSPROP_FORMAT_FILETIME:
                if (item->u.lpDefault)
                    memcpy(dst, item->u.lpDefault, sizeof(ULONGLONG));
                else
                    memset(dst, 0, sizeof(ULONGLONG));
                break;
            case CLUSPROP_FORMAT_SZ:
            case CLUSPROP_FORMAT_EXPAND_SZ:
            case CLUSPROP_FORMAT_EXPANDED_SZ:
                LocalFree(*(LPWSTR *)dst);
                *(LPWSTR *)dst = item->u.lpDefault ? ResUtilDupString((LPCWSTR)item->u.lpDefault) : NULL;
                break;
            case CLUSPROP_FORMAT_MULTI_SZ:
            case CLUSPROP_FORMAT_BINARY:
            case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
            {
                RESUTIL_BINARY_DATA *bd = (RESUTIL_BINARY_DATA *)dst;
                LocalFree(bd->pbData);
                bd->pbData = NULL;
                bd->cbData = 0;
                break;
            }
            default:
                break;
            }
            continue;
        }
        if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
        {
            if (pszNameOfPropInError)
                *pszNameOfPropInError = item->Name;
            return err;
        }

        switch (item->Format)
        {
        case CLUSPROP_FORMAT_DWORD:
        case CLUSPROP_FORMAT_LONG:
        {
            DWORD v = 0;
            size = sizeof(v);
            err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, (LPBYTE)&v, &size);
            if (err == ERROR_SUCCESS)
                *(DWORD *)dst = v;
            break;
        }
        case CLUSPROP_FORMAT_WORD:
        {
            DWORD v = 0;
            size = sizeof(v);
            err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, (LPBYTE)&v, &size);
            if (err == ERROR_SUCCESS)
                *(WORD *)dst = (WORD)v;
            break;
        }
        case CLUSPROP_FORMAT_ULARGE_INTEGER:
        case CLUSPROP_FORMAT_LARGE_INTEGER:
        case CLUSPROP_FORMAT_FILETIME:
        {
            ULONGLONG v = 0;
            size = sizeof(v);
            err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, (LPBYTE)&v, &size);
            if (err == ERROR_SUCCESS)
                *(ULONGLONG *)dst = v;
            break;
        }
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPWSTR buf = LocalAlloc(LPTR, size + sizeof(WCHAR));
            if (!buf)
                return ERROR_NOT_ENOUGH_MEMORY;
            err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, (LPBYTE)buf, &size);
            if (err != ERROR_SUCCESS)
            {
                LocalFree(buf);
                break;
            }
            LocalFree(*(LPWSTR *)dst);
            *(LPWSTR *)dst = buf;
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
        {
            RESUTIL_BINARY_DATA *bd = (RESUTIL_BINARY_DATA *)dst;
            LPBYTE buf = LocalAlloc(LMEM_FIXED, size ? size : 1);
            if (!buf)
                return ERROR_NOT_ENOUGH_MEMORY;
            err = ClusterRegQueryValue(hkeyClusterKey, val_name, &type, buf, &size);
            if (err != ERROR_SUCCESS)
            {
                LocalFree(buf);
                break;
            }
            LocalFree(bd->pbData);
            bd->pbData = buf;
            bd->cbData = size;
            break;
        }
        default:
            err = ERROR_INVALID_PARAMETER;
            break;
        }

        if (err != ERROR_SUCCESS)
        {
            if (pszNameOfPropInError)
                *pszNameOfPropInError = item->Name;
            return err;
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilPropertyListFromParameterBlock(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                   PVOID pOutPropertyList,
                                                   LPDWORD pcbOutPropertyListSize,
                                                   const LPBYTE pInParams,
                                                   LPDWORD pcbBytesReturned, LPDWORD pcbRequired)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD required = 2 * sizeof(DWORD), count = 0, remaining;
    BYTE *cursor;

    TRACE("(%p, %p, %p, %p, %p, %p)\n", pPropertyTable, pOutPropertyList, pcbOutPropertyListSize,
          pInParams, pcbBytesReturned, pcbRequired);

    if (!pPropertyTable || !pInParams || !pcbOutPropertyListSize || !pcbBytesReturned || !pcbRequired)
        return ERROR_INVALID_PARAMETER;

    *pcbBytesReturned = 0;
    *pcbRequired = 0;

    for (item = pPropertyTable; item->Name; item++)
    {
        const BYTE *src = pInParams + item->Offset;
        DWORD cb_data = 0;

        switch (item->Format)
        {
        case CLUSPROP_FORMAT_DWORD:
        case CLUSPROP_FORMAT_LONG:
            cb_data = sizeof(DWORD);
            break;
        case CLUSPROP_FORMAT_WORD:
            cb_data = sizeof(WORD);
            break;
        case CLUSPROP_FORMAT_ULARGE_INTEGER:
        case CLUSPROP_FORMAT_LARGE_INTEGER:
        case CLUSPROP_FORMAT_FILETIME:
            cb_data = sizeof(ULONGLONG);
            break;
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPCWSTR s = *(const LPCWSTR *)src;
            cb_data = s ? (lstrlenW(s) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
            cb_data = ((const RESUTIL_BINARY_DATA *)src)->cbData;
            break;
        default:
            return ERROR_INVALID_PARAMETER;
        }
        required += prop_entry_needed_size(item->Name, cb_data);
        count++;
    }

    if (!pOutPropertyList || *pcbOutPropertyListSize < required)
    {
        *pcbRequired = required;
        return ERROR_MORE_DATA;
    }

    cursor = pOutPropertyList;
    *(DWORD *)cursor = count;
    cursor += sizeof(DWORD);
    remaining = *pcbOutPropertyListSize - sizeof(DWORD);

    for (item = pPropertyTable; item->Name; item++)
    {
        const BYTE *src = pInParams + item->Offset;
        const void *data = NULL;
        DWORD cb_data = 0;
        static const WCHAR empty[] = L"";

        switch (item->Format)
        {
        case CLUSPROP_FORMAT_DWORD:
        case CLUSPROP_FORMAT_LONG:
            data = src;
            cb_data = sizeof(DWORD);
            break;
        case CLUSPROP_FORMAT_WORD:
            data = src;
            cb_data = sizeof(WORD);
            break;
        case CLUSPROP_FORMAT_ULARGE_INTEGER:
        case CLUSPROP_FORMAT_LARGE_INTEGER:
        case CLUSPROP_FORMAT_FILETIME:
            data = src;
            cb_data = sizeof(ULONGLONG);
            break;
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPCWSTR s = *(const LPCWSTR *)src;
            data = s ? s : empty;
            cb_data = s ? (lstrlenW(s) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
            data = ((const RESUTIL_BINARY_DATA *)src)->pbData;
            cb_data = ((const RESUTIL_BINARY_DATA *)src)->cbData;
            break;
        default:
            return ERROR_INVALID_PARAMETER;
        }

        write_prop_entry(&cursor, &remaining, item->Name, item->Format, data, cb_data);
    }

    *(DWORD *)cursor = CLUSPROP_SYNTAX_ENDMARK;
    cursor += sizeof(DWORD);

    *pcbBytesReturned = (DWORD)(cursor - (BYTE *)pOutPropertyList);
    *pcbOutPropertyListSize = *pcbBytesReturned;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetPropertyParameterBlockEx(HKEY hkeyClusterKey,
                                                const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                PVOID Reserved, const LPBYTE pInParams,
                                                const PVOID pInPropertyList,
                                                DWORD cbInPropertyListSize, BOOL bForceWrite,
                                                LPBYTE pOutParams)
{
    const RESUTIL_PROPERTY_ITEM *item;
    DWORD err;

    TRACE("(%p, %p, %p, %p, %p, %lu, %d, %p)\n", hkeyClusterKey, pPropertyTable, Reserved,
          pInParams, pInPropertyList, cbInPropertyListSize, bForceWrite, pOutParams);

    if (!pPropertyTable || !pInParams)
        return ERROR_INVALID_PARAMETER;

    for (item = pPropertyTable; item->Name; item++)
    {
        const BYTE *src = pInParams + item->Offset;
        LPCWSTR key_name = item->KeyName ? item->KeyName : item->Name;
        DWORD reg_type = reg_type_from_clusprop_format(item->Format);

        if (item->Flags & (RESUTIL_PROPITEM_READ_ONLY | RESUTIL_PROPITEM_IN_MEMORY))
            continue;

        switch (item->Format)
        {
        case CLUSPROP_FORMAT_DWORD:
        case CLUSPROP_FORMAT_LONG:
            err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type, src, sizeof(DWORD));
            break;
        case CLUSPROP_FORMAT_WORD:
        {
            DWORD v = *(const WORD *)src;
            err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type, (const BYTE *)&v, sizeof(v));
            break;
        }
        case CLUSPROP_FORMAT_ULARGE_INTEGER:
        case CLUSPROP_FORMAT_LARGE_INTEGER:
        case CLUSPROP_FORMAT_FILETIME:
            err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type, src, sizeof(ULONGLONG));
            break;
        case CLUSPROP_FORMAT_SZ:
        case CLUSPROP_FORMAT_EXPAND_SZ:
        case CLUSPROP_FORMAT_EXPANDED_SZ:
        {
            LPCWSTR s = *(const LPCWSTR *)src;
            if (s)
                err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type,
                                         (const BYTE *)s, (lstrlenW(s) + 1) * sizeof(WCHAR));
            else
                err = ClusterRegDeleteValue(hkeyClusterKey, key_name);
            if (err == ERROR_FILE_NOT_FOUND)
                err = ERROR_SUCCESS;
            break;
        }
        case CLUSPROP_FORMAT_MULTI_SZ:
        case CLUSPROP_FORMAT_BINARY:
        case CLUSPROP_FORMAT_SECURITY_DESCRIPTOR:
        {
            const RESUTIL_BINARY_DATA *bd = (const RESUTIL_BINARY_DATA *)src;
            if (bd->pbData && bd->cbData)
                err = ClusterRegSetValue(hkeyClusterKey, key_name, reg_type, bd->pbData, bd->cbData);
            else
                err = ClusterRegDeleteValue(hkeyClusterKey, key_name);
            if (err == ERROR_FILE_NOT_FOUND)
                err = ERROR_SUCCESS;
            break;
        }
        default:
            err = ERROR_INVALID_PARAMETER;
            break;
        }

        if (err != ERROR_SUCCESS)
            return err;
    }

    if (pInPropertyList && cbInPropertyListSize)
    {
        err = ResUtilSetUnknownProperties(hkeyClusterKey, pPropertyTable, pInPropertyList, cbInPropertyListSize);
        if (err != ERROR_SUCCESS)
            return err;
    }

    if (pOutParams && pOutParams != pInParams)
    {
        err = ResUtilDupParameterBlock(pOutParams, pInParams, pPropertyTable);
        if (err != ERROR_SUCCESS)
            return err;
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetPropertyParameterBlock(HKEY hkeyClusterKey,
                                              const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                              PVOID Reserved, const LPBYTE pInParams,
                                              const PVOID pInPropertyList,
                                              DWORD cbInPropertyListSize, LPBYTE pOutParams)
{
    return ResUtilSetPropertyParameterBlockEx(hkeyClusterKey, pPropertyTable, Reserved, pInParams,
                                              pInPropertyList, cbInPropertyListSize, FALSE, pOutParams);
}
