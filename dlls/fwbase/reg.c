/*
 * Windows Firewall Base Library - registry wrappers
 *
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

#include "fwbase_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwbase);

HRESULT WINAPI FwRegOpenKey(HKEY root, const WCHAR *subkey, REGSAM sam, HKEY *out_key, BOOL *found)
{
    LONG res;

    if (out_key) *out_key = NULL;
    if (found) *found = FALSE;
    if (!root || !out_key)
        return E_INVALIDARG;

    res = RegOpenKeyExW(root, subkey, 0, sam, out_key);
    if (res == ERROR_SUCCESS)
    {
        if (found) *found = TRUE;
        return S_OK;
    }
    if (res == ERROR_FILE_NOT_FOUND || res == ERROR_PATH_NOT_FOUND)
        return S_OK;
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegCreateKey(HKEY root, const WCHAR *subkey, REGSAM sam, HKEY *out_key)
{
    LONG res;

    if (out_key) *out_key = NULL;
    if (!root || !subkey || !out_key)
        return E_INVALIDARG;

    res = RegCreateKeyExW(root, subkey, 0, NULL, REG_OPTION_NON_VOLATILE, sam, NULL, out_key, NULL);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegCloseKey(HKEY key)
{
    LONG res;

    if (!key)
        return S_OK;
    res = RegCloseKey(key);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegDeleteKey(HKEY root, const WCHAR *subkey)
{
    LONG res;

    if (!root || !subkey)
        return E_INVALIDARG;
    res = RegDeleteKeyW(root, subkey);
    if (res == ERROR_FILE_NOT_FOUND || res == ERROR_PATH_NOT_FOUND)
        return S_OK;
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegDeleteValue(HKEY root, const WCHAR *subkey, const WCHAR *value_name)
{
    HKEY key = root;
    LONG res;

    if (!root)
        return E_INVALIDARG;
    if (subkey && *subkey)
    {
        res = RegOpenKeyExW(root, subkey, 0, KEY_SET_VALUE, &key);
        if (res == ERROR_FILE_NOT_FOUND || res == ERROR_PATH_NOT_FOUND)
            return S_OK;
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }
    res = RegDeleteValueW(key, value_name);
    if (key != root)
        RegCloseKey(key);
    if (res == ERROR_FILE_NOT_FOUND)
        return S_OK;
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegDeleteAllValues(HKEY key)
{
    DWORD count = 0, max_name = 0;
    WCHAR *name_buf;
    LONG res;

    if (!key)
        return E_INVALIDARG;
    res = RegQueryInfoKeyW(key, NULL, NULL, NULL, NULL, NULL, NULL, &count, &max_name, NULL, NULL, NULL);
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);
    if (!count)
        return S_OK;
    name_buf = FwBaseAlloc((max_name + 1) * sizeof(WCHAR));
    if (!name_buf)
        return E_OUTOFMEMORY;
    while (count--)
    {
        DWORD len = max_name + 1;
        res = RegEnumValueW(key, 0, name_buf, &len, NULL, NULL, NULL, NULL);
        if (res != ERROR_SUCCESS)
            break;
        RegDeleteValueW(key, name_buf);
    }
    FwBaseFree(name_buf);
    return S_OK;
}

HRESULT WINAPI FwRegQueryDWord(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
                               DWORD *out_val, BOOL *found)
{
    HKEY key = root;
    DWORD type = 0, size = sizeof(DWORD), val = 0;
    LONG res;

    if (out_val) *out_val = 0;
    if (found) *found = FALSE;
    if (!root || !out_val)
        return E_INVALIDARG;

    if (subkey && *subkey)
    {
        res = RegOpenKeyExW(root, subkey, 0, KEY_QUERY_VALUE, &key);
        if (res == ERROR_FILE_NOT_FOUND || res == ERROR_PATH_NOT_FOUND)
            return S_OK;
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }

    res = RegQueryValueExW(key, value_name, NULL, &type, (BYTE *)&val, &size);
    if (key != root)
        RegCloseKey(key);

    if (res == ERROR_FILE_NOT_FOUND)
        return S_OK;
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);
    if (type != REG_DWORD)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATATYPE);
    *out_val = val;
    if (found) *found = TRUE;
    return S_OK;
}

HRESULT WINAPI FwRegSetDWord(HKEY root, const WCHAR *subkey, const WCHAR *value_name, DWORD val)
{
    HKEY key = root;
    LONG res;

    if (!root)
        return E_INVALIDARG;
    if (subkey && *subkey)
    {
        res = RegCreateKeyExW(root, subkey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, NULL, &key, NULL);
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }
    res = RegSetValueExW(key, value_name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
    if (key != root)
        RegCloseKey(key);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegQueryString(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
                                WCHAR **out_str, BOOL *found)
{
    HKEY key = root;
    DWORD type = 0, size = 0;
    WCHAR *buf;
    LONG res;

    if (out_str) *out_str = NULL;
    if (found) *found = FALSE;
    if (!root || !out_str)
        return E_INVALIDARG;

    if (subkey && *subkey)
    {
        res = RegOpenKeyExW(root, subkey, 0, KEY_QUERY_VALUE, &key);
        if (res == ERROR_FILE_NOT_FOUND || res == ERROR_PATH_NOT_FOUND)
            return S_OK;
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }

    res = RegQueryValueExW(key, value_name, NULL, &type, NULL, &size);
    if (res == ERROR_FILE_NOT_FOUND)
    {
        if (key != root) RegCloseKey(key);
        return S_OK;
    }
    if (res != ERROR_SUCCESS)
    {
        if (key != root) RegCloseKey(key);
        return HRESULT_FROM_WIN32(res);
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ)
    {
        if (key != root) RegCloseKey(key);
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATATYPE);
    }
    buf = FwBaseAlloc(size + sizeof(WCHAR));
    if (!buf)
    {
        if (key != root) RegCloseKey(key);
        return E_OUTOFMEMORY;
    }
    res = RegQueryValueExW(key, value_name, NULL, &type, (BYTE *)buf, &size);
    if (key != root)
        RegCloseKey(key);
    if (res != ERROR_SUCCESS)
    {
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(res);
    }
    *out_str = buf;
    if (found) *found = TRUE;
    return S_OK;
}

HRESULT WINAPI FwRegSetString(HKEY root, const WCHAR *subkey, const WCHAR *value_name, const WCHAR *val)
{
    HKEY key = root;
    LONG res;
    DWORD size;

    if (!root || !val)
        return E_INVALIDARG;
    if (subkey && *subkey)
    {
        res = RegCreateKeyExW(root, subkey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, NULL, &key, NULL);
        if (res != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32(res);
    }
    size = (DWORD)((wcslen(val) + 1) * sizeof(WCHAR));
    res = RegSetValueExW(key, value_name, 0, REG_SZ, (const BYTE *)val, size);
    if (key != root)
        RegCloseKey(key);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegQueryNumKeys(HKEY key, DWORD *count)
{
    LONG res;

    if (!key || !count)
        return E_INVALIDARG;
    *count = 0;
    res = RegQueryInfoKeyW(key, NULL, NULL, NULL, count, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegQueryNumValues(HKEY key, DWORD *count)
{
    LONG res;

    if (!key || !count)
        return E_INVALIDARG;
    *count = 0;
    res = RegQueryInfoKeyW(key, NULL, NULL, NULL, NULL, NULL, NULL, count, NULL, NULL, NULL, NULL);
    return HRESULT_FROM_WIN32(res);
}

HRESULT WINAPI FwRegEnumValueNameAndValueData(HKEY key, DWORD index, WCHAR **name, void **data,
                                              DWORD *data_size, DWORD *type, BOOL *found)
{
    DWORD max_name = 0, max_data = 0, name_len, data_len, val_type = 0;
    WCHAR *nbuf = NULL;
    BYTE *dbuf = NULL;
    LONG res;

    if (name) *name = NULL;
    if (data) *data = NULL;
    if (data_size) *data_size = 0;
    if (type) *type = 0;
    if (found) *found = FALSE;
    if (!key)
        return E_INVALIDARG;

    res = RegQueryInfoKeyW(key, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &max_name, &max_data, NULL, NULL);
    if (res != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(res);

    name_len = max_name + 1;
    data_len = max_data + sizeof(WCHAR);
    nbuf = FwBaseAlloc(name_len * sizeof(WCHAR));
    dbuf = FwBaseAlloc(data_len);
    if (!nbuf || !dbuf)
    {
        FwBaseFree(nbuf);
        FwBaseFree(dbuf);
        return E_OUTOFMEMORY;
    }

    res = RegEnumValueW(key, index, nbuf, &name_len, NULL, &val_type, dbuf, &data_len);
    if (res == ERROR_NO_MORE_ITEMS)
    {
        FwBaseFree(nbuf);
        FwBaseFree(dbuf);
        return S_OK;
    }
    if (res != ERROR_SUCCESS)
    {
        FwBaseFree(nbuf);
        FwBaseFree(dbuf);
        return HRESULT_FROM_WIN32(res);
    }

    if (name) *name = nbuf;
    else FwBaseFree(nbuf);
    if (data) *data = dbuf;
    else FwBaseFree(dbuf);
    if (data_size) *data_size = data_len;
    if (type) *type = val_type;
    if (found) *found = TRUE;
    return S_OK;
}

HRESULT WINAPI FwRegNotifyCreate(HKEY root, const WCHAR *subkey, BOOL watch_subtree,
                                 DWORD notify_filter, void *callback, void *context,
                                 DWORD flags, void **notify_handle)
{
    FIXME("(%p, %s, %d, %#lx, %p, %p, %#lx, %p) stub\n", root, debugstr_w(subkey),
          watch_subtree, notify_filter, callback, context, flags, notify_handle);
    if (!notify_handle)
        return E_INVALIDARG;
    *notify_handle = FwBaseAlloc(sizeof(DWORD));
    return *notify_handle ? S_OK : E_OUTOFMEMORY;
}

void WINAPI FwRegNotifyDestroy(void *notify_handle)
{
    FwBaseFree(notify_handle);
}
