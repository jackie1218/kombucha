/*
 * WWAN Profile Helper Library
 *
 * Copyright 2026 Wine Contributors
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
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wwanprfl);

DWORD WINAPI WwanProfileInit(PVOID context)
{
    TRACE("(%p)\n", context);
    return ERROR_SUCCESS;
}

DWORD WINAPI WwanProfileDeinit(PVOID context)
{
    TRACE("(%p)\n", context);
    return ERROR_SUCCESS;
}

DWORD WINAPI WwanProfileCleanup(PVOID profile)
{
    TRACE("(%p)\n", profile);
    return ERROR_SUCCESS;
}

DWORD WINAPI WwanProfileCopyProfile(PVOID dst, PVOID src)
{
    FIXME("(%p, %p): stub\n", dst, src);
    if (!dst || !src) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WwanProfileDecryptPassword(LPCWSTR encrypted, LPWSTR *decrypted, PDWORD size)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(encrypted), decrypted, size);
    if (!encrypted || !decrypted) return ERROR_INVALID_PARAMETER;
    *decrypted = NULL;
    if (size) *size = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WwanProfileGenerateFile(PVOID profile, LPCWSTR path, PVOID reserved, DWORD flags)
{
    FIXME("(%p, %s, %p, %#lx): stub\n", profile, debugstr_w(path), reserved, flags);
    if (!profile || !path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WwanProfileGenerateXml(PVOID profile, LPWSTR *xml, PVOID reserved, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", profile, xml, reserved, flags);
    if (!profile || !xml) return ERROR_INVALID_PARAMETER;
    *xml = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WwanProfileGetPath(PVOID interface_guid, LPCWSTR profile_name, LPWSTR path, DWORD path_len)
{
    FIXME("(%p, %s, %p, %lu): stub\n", interface_guid, debugstr_w(profile_name), path, path_len);
    if (!profile_name || !path || !path_len) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI WwanProfileGetRootPath(PVOID interface_guid, LPWSTR path, DWORD path_len)
{
    FIXME("(%p, %p, %lu): stub\n", interface_guid, path, path_len);
    if (!path || !path_len) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI WwanProfileLoadFile(LPCWSTR path, PVOID profile, PVOID reserved, PDWORD reason, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %#lx): stub\n", debugstr_w(path), profile, reserved, reason, flags);
    if (!path || !profile) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI WwanProfileLoadXml(LPCWSTR xml, PVOID profile, PVOID reserved, PVOID reserved2,
                                PDWORD reason, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %p, %#lx): stub\n", debugstr_w(xml), profile, reserved, reserved2,
          reason, flags);
    if (!xml || !profile) return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_DATA;
}

DWORD WINAPI WwanValidateApn(LPCWSTR apn)
{
    size_t len = 0;
    const WCHAR *p;

    TRACE("(%s)\n", debugstr_w(apn));

    if (!apn || !apn[0])
        return ERROR_INVALID_PARAMETER;

    for (p = apn; *p; p++, len++)
    {
        WCHAR ch = *p;
        if (len >= 100)
            return ERROR_INVALID_PARAMETER;
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '-' || ch == '.'))
            return ERROR_INVALID_PARAMETER;
    }

    if (apn[0] == '.' || apn[0] == '-' || apn[len - 1] == '.' || apn[len - 1] == '-')
        return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}
