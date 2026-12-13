/*
 * Cluster registry value and key helpers (resutils.dll)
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

DWORD WINAPI ResUtilGetBinaryValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                   LPBYTE *ppbOutValue, LPDWORD pcbOutValueSize)
{
    DWORD type = 0, size = 0, err;
    LPBYTE buf;

    TRACE("(%p, %s, %p, %p)\n", hkeyClusterKey, debugstr_w(pszValueName), ppbOutValue, pcbOutValueSize);

    if (!ppbOutValue || !pcbOutValueSize)
        return ERROR_INVALID_PARAMETER;

    *ppbOutValue = NULL;
    *pcbOutValueSize = 0;

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, NULL, &size);
    if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
        return err;

    buf = LocalAlloc(LMEM_FIXED, size ? size : 1);
    if (!buf)
        return ERROR_NOT_ENOUGH_MEMORY;

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, buf, &size);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(buf);
        return err;
    }

    *ppbOutValue = buf;
    *pcbOutValueSize = size;
    return ERROR_SUCCESS;
}

LPWSTR WINAPI ResUtilGetSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName)
{
    DWORD type = 0, size = 0, err;
    LPWSTR buf;

    TRACE("(%p, %s)\n", hkeyClusterKey, debugstr_w(pszValueName));

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, NULL, &size);
    if (err != ERROR_SUCCESS && err != ERROR_MORE_DATA)
    {
        SetLastError(err);
        return NULL;
    }

    if (type != REG_SZ && type != REG_EXPAND_SZ)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    buf = LocalAlloc(LPTR, size + sizeof(WCHAR));
    if (!buf)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, (LPBYTE)buf, &size);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(buf);
        SetLastError(err);
        return NULL;
    }

    return buf;
}

DWORD WINAPI ResUtilGetDwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  LPDWORD pdwOutValue, DWORD dwDefaultValue)
{
    DWORD type = 0, val = 0, size = sizeof(val), err;

    TRACE("(%p, %s, %p, %lu)\n", hkeyClusterKey, debugstr_w(pszValueName), pdwOutValue, dwDefaultValue);

    if (!pdwOutValue)
        return ERROR_INVALID_PARAMETER;

    *pdwOutValue = 0;

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, (LPBYTE)&val, &size);
    if (err == ERROR_FILE_NOT_FOUND)
    {
        *pdwOutValue = dwDefaultValue;
        return ERROR_SUCCESS;
    }
    if (err != ERROR_SUCCESS)
        return err;

    if (type != REG_DWORD)
        return ERROR_INVALID_PARAMETER;

    *pdwOutValue = val;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilGetQwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  PULONGLONG pqwOutValue, ULONGLONG qwDefaultValue)
{
    DWORD type = 0, size = sizeof(ULONGLONG), err;
    ULONGLONG val = 0;

    TRACE("(%p, %s, %p, %s)\n", hkeyClusterKey, debugstr_w(pszValueName), pqwOutValue,
          wine_dbgstr_longlong(qwDefaultValue));

    if (!pqwOutValue)
        return ERROR_INVALID_PARAMETER;

    *pqwOutValue = 0;

    err = ClusterRegQueryValue(hkeyClusterKey, pszValueName, &type, (LPBYTE)&val, &size);
    if (err == ERROR_FILE_NOT_FOUND)
    {
        *pqwOutValue = qwDefaultValue;
        return ERROR_SUCCESS;
    }
    if (err != ERROR_SUCCESS)
        return err;

    if (type != REG_QWORD)
        return ERROR_INVALID_PARAMETER;

    *pqwOutValue = val;
    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetBinaryValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                   const LPBYTE pbNewValue, DWORD cbNewValueSize,
                                   LPBYTE *ppbOutValue, LPDWORD pcbOutValueSize)
{
    LPBYTE copy = NULL;
    DWORD err;

    TRACE("(%p, %s, %p, %lu, %p, %p)\n", hkeyClusterKey, debugstr_w(pszValueName),
          pbNewValue, cbNewValueSize, ppbOutValue, pcbOutValueSize);

    if (ppbOutValue)
    {
        if (cbNewValueSize && pbNewValue)
        {
            copy = LocalAlloc(LMEM_FIXED, cbNewValueSize);
            if (!copy)
                return ERROR_NOT_ENOUGH_MEMORY;
            memcpy(copy, pbNewValue, cbNewValueSize);
        }
    }

    err = ClusterRegSetValue(hkeyClusterKey, pszValueName, REG_BINARY, pbNewValue, cbNewValueSize);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(copy);
        return err;
    }

    if (ppbOutValue)
    {
        LocalFree(*ppbOutValue);
        *ppbOutValue = copy;
    }
    if (pcbOutValueSize)
        *pcbOutValueSize = cbNewValueSize;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetDwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  DWORD dwNewValue, LPDWORD pdwOutValue)
{
    DWORD err;

    TRACE("(%p, %s, %lu, %p)\n", hkeyClusterKey, debugstr_w(pszValueName), dwNewValue, pdwOutValue);

    err = ClusterRegSetValue(hkeyClusterKey, pszValueName, REG_DWORD,
                             (const BYTE *)&dwNewValue, sizeof(dwNewValue));
    if (err == ERROR_SUCCESS && pdwOutValue)
        *pdwOutValue = dwNewValue;

    return err;
}

DWORD WINAPI ResUtilSetQwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  ULONGLONG qwNewValue, PULONGLONG pqwOutValue)
{
    DWORD err;

    TRACE("(%p, %s, %s, %p)\n", hkeyClusterKey, debugstr_w(pszValueName),
          wine_dbgstr_longlong(qwNewValue), pqwOutValue);

    err = ClusterRegSetValue(hkeyClusterKey, pszValueName, REG_QWORD,
                             (const BYTE *)&qwNewValue, sizeof(qwNewValue));
    if (err == ERROR_SUCCESS && pqwOutValue)
        *pqwOutValue = qwNewValue;

    return err;
}

static DWORD set_string_value(HKEY hkeyClusterKey, LPCWSTR pszValueName, DWORD reg_type,
                              LPCWSTR pszNewValue, LPWSTR *ppszOutString)
{
    LPWSTR copy = NULL;
    DWORD cb_data, err;

    if (!pszNewValue)
        return ERROR_INVALID_PARAMETER;

    cb_data = (lstrlenW(pszNewValue) + 1) * sizeof(WCHAR);

    if (ppszOutString)
    {
        copy = ResUtilDupString(pszNewValue);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = ClusterRegSetValue(hkeyClusterKey, pszValueName, reg_type, (const BYTE *)pszNewValue, cb_data);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(copy);
        return err;
    }

    if (ppszOutString)
    {
        LocalFree(*ppszOutString);
        *ppszOutString = copy;
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                               LPCWSTR pszNewValue, LPWSTR *ppszOutString)
{
    TRACE("(%p, %s, %s, %p)\n", hkeyClusterKey, debugstr_w(pszValueName),
          debugstr_w(pszNewValue), ppszOutString);

    return set_string_value(hkeyClusterKey, pszValueName, REG_SZ, pszNewValue, ppszOutString);
}

DWORD WINAPI ResUtilSetExpandSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                     LPCWSTR pszNewValue, LPWSTR *ppszOutString)
{
    TRACE("(%p, %s, %s, %p)\n", hkeyClusterKey, debugstr_w(pszValueName),
          debugstr_w(pszNewValue), ppszOutString);

    return set_string_value(hkeyClusterKey, pszValueName, REG_EXPAND_SZ, pszNewValue, ppszOutString);
}

DWORD WINAPI ResUtilSetMultiSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                    LPCWSTR pszNewValue, DWORD cbNewValueSize,
                                    LPWSTR *ppszOutValue, LPDWORD pcbOutValueSize)
{
    LPWSTR copy = NULL;
    DWORD err;

    TRACE("(%p, %s, %p, %lu, %p, %p)\n", hkeyClusterKey, debugstr_w(pszValueName),
          pszNewValue, cbNewValueSize, ppszOutValue, pcbOutValueSize);

    if (ppszOutValue && cbNewValueSize && pszNewValue)
    {
        copy = LocalAlloc(LMEM_FIXED, cbNewValueSize);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        memcpy(copy, pszNewValue, cbNewValueSize);
    }

    err = ClusterRegSetValue(hkeyClusterKey, pszValueName, REG_MULTI_SZ,
                             (const BYTE *)pszNewValue, cbNewValueSize);
    if (err != ERROR_SUCCESS)
    {
        LocalFree(copy);
        return err;
    }

    if (ppszOutValue)
    {
        LocalFree(*ppszOutValue);
        *ppszOutValue = copy;
    }
    if (pcbOutValueSize)
        *pcbOutValueSize = cbNewValueSize;

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilSetValueEx(HKEY hkeyClusterKey, LPCWSTR valueName, DWORD valueType,
                               const LPBYTE valueData, DWORD valueSize, DWORD flags)
{
    HREGBATCH batch = NULL;
    INT failed_cmd = 0;
    DWORD err;

    TRACE("(%p, %s, %lu, %p, %lu, %#lx)\n", hkeyClusterKey, debugstr_w(valueName),
          valueType, valueData, valueSize, flags);

    err = ClusterRegCreateBatch(hkeyClusterKey, &batch);
    if (err != ERROR_SUCCESS)
        return err;

    err = ClusterRegBatchAddCommand(batch, CLUSREG_SET_VALUE, valueName, valueType, valueData, valueSize);
    if (err != ERROR_SUCCESS)
    {
        ClusterRegCloseBatch(batch, FALSE, &failed_cmd);
        return err;
    }

    return ClusterRegCloseBatchEx(batch, flags, &failed_cmd);
}

DWORD WINAPI ResUtilsDeleteKeyTree(HKEY key, LPCWSTR keyName, BOOL renderKeyNameOptional)
{
    HKEY subkey = NULL;
    WCHAR child_name[MAX_PATH];
    DWORD cch, err;

    TRACE("(%p, %s, %d)\n", key, debugstr_w(keyName), renderKeyNameOptional);

    err = ClusterRegOpenKey(key, keyName, KEY_ALL_ACCESS, &subkey);
    if (err == ERROR_FILE_NOT_FOUND)
        return renderKeyNameOptional ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    if (err != ERROR_SUCCESS)
        return err;

    for (;;)
    {
        cch = ARRAY_SIZE(child_name);
        err = ClusterRegEnumKey(subkey, 0, child_name, &cch, NULL);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        err = ResUtilsDeleteKeyTree(subkey, child_name, TRUE);
        if (err != ERROR_SUCCESS)
            break;
    }

    ClusterRegCloseKey(subkey);

    if (err == ERROR_SUCCESS && keyName && keyName[0])
        err = ClusterRegDeleteKey(key, keyName);

    return err;
}
