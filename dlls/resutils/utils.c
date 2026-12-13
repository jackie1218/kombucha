/*
 * String, directory, path, and environment utilities (resutils.dll)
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

LPWSTR WINAPI ResUtilDupString(LPCWSTR pszInString)
{
    SIZE_T size;
    LPWSTR out;

    TRACE("(%s)\n", debugstr_w(pszInString));

    if (!pszInString)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    size = (lstrlenW(pszInString) + 1) * sizeof(WCHAR);
    out = LocalAlloc(LMEM_FIXED, size);
    if (!out)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    memcpy(out, pszInString, size);
    return out;
}

LPWSTR WINAPI ResUtilExpandEnvironmentStrings(LPCWSTR pszSrc)
{
    DWORD required, written;
    LPWSTR buf;

    TRACE("(%s)\n", debugstr_w(pszSrc));

    if (!pszSrc)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    required = ExpandEnvironmentStringsW(pszSrc, NULL, 0);
    if (!required)
        return NULL;

    buf = LocalAlloc(LMEM_FIXED, required * sizeof(WCHAR));
    if (!buf)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    written = ExpandEnvironmentStringsW(pszSrc, buf, required);
    if (!written || written > required)
    {
        DWORD err = GetLastError();
        LocalFree(buf);
        SetLastError(err ? err : ERROR_GEN_FAILURE);
        return NULL;
    }

    return buf;
}

BOOL WINAPI ResUtilIsPathValid(LPCWSTR pszPath)
{
    DWORD attrs;

    TRACE("(%s)\n", debugstr_w(pszPath));

    if (!pszPath || !pszPath[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    attrs = GetFileAttributesW(pszPath);
    if (attrs != INVALID_FILE_ATTRIBUTES)
        return TRUE;

    return FALSE;
}

DWORD WINAPI ResUtilCreateDirectoryTree(LPCWSTR pszPath)
{
    LPWSTR path_copy, p;
    DWORD err = ERROR_SUCCESS;
    SIZE_T len;

    TRACE("(%s)\n", debugstr_w(pszPath));

    if (!pszPath || !pszPath[0])
        return ERROR_INVALID_PARAMETER;

    path_copy = ResUtilDupString(pszPath);
    if (!path_copy)
        return ERROR_NOT_ENOUGH_MEMORY;

    len = lstrlenW(path_copy);
    while (len > 0 && (path_copy[len - 1] == '\\' || path_copy[len - 1] == '/'))
    {
        /* Keep root slash like "C:\" */
        if (len == 3 && path_copy[1] == ':')
            break;
        path_copy[--len] = 0;
    }

    p = path_copy;
    if (p[0] == '\\' && p[1] == '\\')
    {
        /* Skip \\server\share */
        p += 2;
        while (*p && *p != '\\' && *p != '/') p++;
        if (*p) p++;
        while (*p && *p != '\\' && *p != '/') p++;
    }
    else if (p[0] && p[1] == ':')
    {
        p += 2;
    }

    while (*p)
    {
        if (*p == '\\' || *p == '/')
        {
            WCHAR saved = *p;
            if (p != path_copy && *(p - 1) != ':')
            {
                *p = 0;
                if (!CreateDirectoryW(path_copy, NULL))
                {
                    err = GetLastError();
                    if (err != ERROR_ALREADY_EXISTS)
                    {
                        LocalFree(path_copy);
                        return err;
                    }
                    err = ERROR_SUCCESS;
                }
                *p = saved;
            }
        }
        p++;
    }

    if (!CreateDirectoryW(path_copy, NULL))
    {
        err = GetLastError();
        if (err == ERROR_ALREADY_EXISTS)
        {
            DWORD attrs = GetFileAttributesW(path_copy);
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
                err = ERROR_SUCCESS;
        }
    }

    LocalFree(path_copy);
    return err;
}

LPVOID WINAPI ResUtilGetEnvironmentWithNetName(HRESOURCE hResource)
{
    WCHAR netname[MAX_PATH];
    DWORD cch = ARRAY_SIZE(netname);
    PWSTR env = NULL;
    NTSTATUS status;
    UNICODE_STRING name, value;

    TRACE("(%p)\n", hResource);

    if (!hResource)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if (!GetClusterResourceNetworkName(hResource, netname, &cch))
    {
        DWORD err = GetLastError();
        if (!err) err = ERROR_DEPENDENCY_NOT_FOUND;
        SetLastError(err);
        return NULL;
    }

    status = RtlCreateEnvironment(TRUE, &env);
    if (!NT_SUCCESS(status))
    {
        SetLastError(RtlNtStatusToDosError(status));
        return NULL;
    }

    RtlInitUnicodeString(&name, L"_CLUSTER_NETWORK_NAME_");
    RtlInitUnicodeString(&value, netname);
    status = RtlSetEnvironmentVariable(&env, &name, &value);
    if (!NT_SUCCESS(status))
    {
        RtlDestroyEnvironment(env);
        SetLastError(RtlNtStatusToDosError(status));
        return NULL;
    }

    return env;
}

DWORD WINAPI ResUtilFreeEnvironment(LPVOID lpEnvironment)
{
    NTSTATUS status;

    TRACE("(%p)\n", lpEnvironment);

    if (!lpEnvironment)
        return ERROR_SUCCESS;

    status = RtlDestroyEnvironment(lpEnvironment);
    return RtlNtStatusToDosError(status);
}

static DWORD open_service_reg_key(LPCWSTR service_name, REGSAM access, HKEY *out_key)
{
    HKEY services_key;
    DWORD err;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &services_key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegOpenKeyExW(services_key, service_name, 0, access, out_key);
    RegCloseKey(services_key);
    return err;
}

DWORD WINAPI ResUtilSetResourceServiceEnvironment(LPCWSTR pszServiceName, HRESOURCE hResource,
                                                  PLOG_EVENT_ROUTINE pfnLogEvent,
                                                  RESOURCE_HANDLE hResourceHandle)
{
    LPVOID env;
    const WCHAR *p;
    DWORD cb_env, err;
    HKEY service_key;

    TRACE("(%s, %p, %p, %p)\n", debugstr_w(pszServiceName), hResource, pfnLogEvent, hResourceHandle);

    if (!pszServiceName || !hResource)
        return ERROR_INVALID_PARAMETER;

    env = ResUtilGetEnvironmentWithNetName(hResource);
    if (!env)
    {
        err = GetLastError();
        if (pfnLogEvent)
            pfnLogEvent(hResourceHandle, LOG_ERROR,
                        L"ResUtilSetResourceServiceEnvironment: Failed to get environment, error %u.\n", err);
        return err ? err : ERROR_GEN_FAILURE;
    }

    p = env;
    while (*p)
        p += lstrlenW(p) + 1;
    cb_env = (DWORD)((p - (const WCHAR *)env + 1) * sizeof(WCHAR));

    err = open_service_reg_key(pszServiceName, KEY_READ | KEY_WRITE, &service_key);
    if (err != ERROR_SUCCESS)
    {
        ResUtilFreeEnvironment(env);
        if (pfnLogEvent)
            pfnLogEvent(hResourceHandle, LOG_ERROR,
                        L"ResUtilSetResourceServiceEnvironment: Failed to open service key, error %u.\n", err);
        return err;
    }

    err = RegSetValueExW(service_key, L"Environment", 0, REG_MULTI_SZ, env, cb_env);
    RegCloseKey(service_key);
    ResUtilFreeEnvironment(env);

    if (err != ERROR_SUCCESS && pfnLogEvent)
        pfnLogEvent(hResourceHandle, LOG_ERROR,
                    L"ResUtilSetResourceServiceEnvironment: Failed to set Environment value, error %u.\n", err);

    return err;
}

DWORD WINAPI ResUtilRemoveResourceServiceEnvironment(LPCWSTR pszServiceName,
                                                     PLOG_EVENT_ROUTINE pfnLogEvent,
                                                     RESOURCE_HANDLE hResourceHandle)
{
    HKEY service_key;
    DWORD err;

    TRACE("(%s, %p, %p)\n", debugstr_w(pszServiceName), pfnLogEvent, hResourceHandle);

    if (!pszServiceName)
        return ERROR_INVALID_PARAMETER;

    err = open_service_reg_key(pszServiceName, KEY_READ | KEY_WRITE, &service_key);
    if (err != ERROR_SUCCESS)
    {
        if (pfnLogEvent)
            pfnLogEvent(hResourceHandle, LOG_ERROR,
                        L"ResUtilRemoveResourceServiceEnvironment: Failed to open service key, error %u.\n", err);
        return err;
    }

    err = RegDeleteValueW(service_key, L"Environment");
    RegCloseKey(service_key);

    if (err == ERROR_FILE_NOT_FOUND)
        err = ERROR_SUCCESS;

    if (err != ERROR_SUCCESS && pfnLogEvent)
        pfnLogEvent(hResourceHandle, LOG_ERROR,
                    L"ResUtilRemoveResourceServiceEnvironment: Failed to delete Environment value, error %u.\n", err);

    return err;
}
