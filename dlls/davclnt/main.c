/*
 * WebDav Client
 *
 * Copyright 2015 Austin English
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
#include "davclnt.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(davclnt);

/***********************************************************************
 *          DavRegisterAuthCallback (davclnt.@)
 */
OPAQUE_HANDLE WINAPI DavRegisterAuthCallback(PFNDAVAUTHCALLBACK cb, ULONG version)
{
    FIXME("%p, %lu\n", cb, version);
    return 0xdeadbeef;
}

/***********************************************************************
 *          DavUnregisterAuthCallback (davclnt.@)
 */
VOID WINAPI DavUnregisterAuthCallback(OPAQUE_HANDLE handle)
{
    FIXME("%08lx\n", handle);
}

DWORD WINAPI DavCancelConnectionsToServer(LPCWSTR server, BOOL force)
{
    FIXME("(%s, %d): stub\n", debugstr_w(server), force);
    return ERROR_SUCCESS;
}

DWORD WINAPI DavFreeUsedDiskSpace(DWORD percent)
{
    FIXME("(%lu): stub\n", percent);
    return ERROR_SUCCESS;
}

DWORD WINAPI DavGetDiskSpaceUsage(HANDLE handle, ULARGE_INTEGER *quota,
        ULARGE_INTEGER *used, ULARGE_INTEGER *free_space)
{
    FIXME("(%p, %p, %p, %p): stub\n", handle, quota, used, free_space);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DavGetTheLockOwnerOfTheFile(LPCWSTR filename, LPWSTR owner, PULONG owner_len)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(filename), owner, owner_len);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DavInvalidateCache(LPCWSTR url)
{
    FIXME("(%s): stub\n", debugstr_w(url));
    return ERROR_SUCCESS;
}

DWORD WINAPI DavSetCookieW(LPCWSTR server, LPCWSTR path, LPCWSTR cookie)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(server), debugstr_w(path), debugstr_w(cookie));
    return ERROR_NOT_SUPPORTED;
}

HRESULT WINAPI DllGetClassObject(const GUID *clsid, const GUID *iid, void **out)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(clsid), debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

DWORD WINAPI NPAddConnection(void *net_resource, LPWSTR password, LPWSTR username)
{
    FIXME("(%p, %p, %s): stub\n", net_resource, password, debugstr_w(username));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NPAddConnection3(HWND owner, void *net_resource, LPWSTR password,
        LPWSTR username, DWORD flags)
{
    FIXME("(%p, %p, %p, %s, %#lx): stub\n", owner, net_resource, password, debugstr_w(username), flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NPCancelConnection(LPWSTR name, BOOL force)
{
    FIXME("(%s, %d): stub\n", debugstr_w(name), force);
    return ERROR_NOT_CONNECTED;
}

DWORD WINAPI NPCloseEnum(HANDLE hEnum)
{
    FIXME("(%p): stub\n", hEnum);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI NPEnumResource(HANDLE hEnum, LPDWORD count, LPVOID buffer, LPDWORD buffer_size)
{
    FIXME("(%p, %p, %p, %p): stub\n", hEnum, count, buffer, buffer_size);
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI NPFormatNetworkName(LPWSTR remote_name, LPWSTR formatted_name,
        LPDWORD length, DWORD flags, DWORD ave_char_per_line)
{
    FIXME("(%s, %p, %p, %#lx, %lu): stub\n", debugstr_w(remote_name), formatted_name,
            length, flags, ave_char_per_line);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NPGetCaps(DWORD index)
{
    TRACE("(%#lx)\n", index);
    return 0;
}

DWORD WINAPI NPGetConnection(LPWSTR local_name, LPWSTR remote_name, LPDWORD buffer_len)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(local_name), remote_name, buffer_len);
    return ERROR_NOT_CONNECTED;
}

DWORD WINAPI NPGetResourceInformation(void *net_resource, LPVOID buffer,
        LPDWORD buffer_size, LPWSTR *system)
{
    FIXME("(%p, %p, %p, %p): stub\n", net_resource, buffer, buffer_size, system);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NPGetResourceParent(void *net_resource, LPVOID buffer, LPDWORD buffer_size)
{
    FIXME("(%p, %p, %p): stub\n", net_resource, buffer, buffer_size);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NPGetUniversalName(LPCWSTR local_path, DWORD info_level,
        LPVOID buffer, LPDWORD buffer_size)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(local_path), info_level, buffer, buffer_size);
    return ERROR_NOT_CONNECTED;
}

DWORD WINAPI NPGetUser(LPWSTR name, LPWSTR username, LPDWORD username_len)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(name), username, username_len);
    return ERROR_NOT_CONNECTED;
}

DWORD WINAPI NPOpenEnum(DWORD scope, DWORD type, DWORD usage, void *net_resource, LPHANDLE hEnum)
{
    FIXME("(%#lx, %#lx, %#lx, %p, %p): stub\n", scope, type, usage, net_resource, hEnum);
    if (hEnum) *hEnum = NULL;
    return ERROR_NOT_SUPPORTED;
}
