/*
 * LDAP RnR Namespace Provider (winrnr.dll)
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

#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winsock2.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winrnr);

typedef INT (WINAPI *LPNSPCLEANUP)(LPGUID);
typedef INT (WINAPI *LPNSPLOOKUPSERVICEBEGIN)(LPGUID, LPWSAQUERYSETW, LPWSASERVICECLASSINFOW, DWORD, LPHANDLE);
typedef INT (WINAPI *LPNSPLOOKUPSERVICENEXT)(HANDLE, DWORD, LPDWORD, LPWSAQUERYSETW);
typedef INT (WINAPI *LPNSPLOOKUPSERVICEEND)(HANDLE);
typedef INT (WINAPI *LPNSPSETSERVICE)(LPGUID, LPWSASERVICECLASSINFOW, LPWSAQUERYSETW, WSAESETSERVICEOP, DWORD);
typedef INT (WINAPI *LPNSPINSTALLSERVICECLASS)(LPGUID, LPWSASERVICECLASSINFOW);
typedef INT (WINAPI *LPNSPREMOVESERVICECLASS)(LPGUID, LPGUID);
typedef INT (WINAPI *LPNSPGETSERVICECLASSINFO)(LPGUID, LPDWORD, LPWSASERVICECLASSINFOW);
typedef INT (WINAPI *LPNSPIOCTL)(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPWSACOMPLETION, void *);

typedef struct _NSP_ROUTINE
{
    DWORD                    cbSize;
    DWORD                    dwMajorVersion;
    DWORD                    dwMinorVersion;
    LPNSPCLEANUP             NSPCleanup;
    LPNSPLOOKUPSERVICEBEGIN  NSPLookupServiceBegin;
    LPNSPLOOKUPSERVICENEXT   NSPLookupServiceNext;
    LPNSPLOOKUPSERVICEEND    NSPLookupServiceEnd;
    LPNSPSETSERVICE          NSPSetService;
    LPNSPINSTALLSERVICECLASS NSPInstallServiceClass;
    LPNSPREMOVESERVICECLASS  NSPRemoveServiceClass;
    LPNSPGETSERVICECLASSINFO NSPGetServiceClassInfo;
    LPNSPIOCTL               NSPIoctl;
} NSP_ROUTINE, *LPNSP_ROUTINE;

static INT WINAPI rnr_nsp_cleanup(LPGUID provider_id)
{
    TRACE("(%s)\n", debugstr_guid(provider_id));
    return NO_ERROR;
}

static INT WINAPI rnr_nsp_lookup_service_begin(LPGUID provider_id, LPWSAQUERYSETW restrictions,
        LPWSASERVICECLASSINFOW service_class_info, DWORD control_flags, LPHANDLE lookup)
{
    FIXME("(%s, %p, %p, %#lx, %p) stub\n", debugstr_guid(provider_id), restrictions,
          service_class_info, control_flags, lookup);
    WSASetLastError(WSASERVICE_NOT_FOUND);
    return SOCKET_ERROR;
}

static INT WINAPI rnr_nsp_lookup_service_next(HANDLE lookup, DWORD control_flags,
        LPDWORD buffer_len, LPWSAQUERYSETW results)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", lookup, control_flags, buffer_len, results);
    WSASetLastError(WSA_E_NO_MORE);
    return SOCKET_ERROR;
}

static INT WINAPI rnr_nsp_lookup_service_end(HANDLE lookup)
{
    TRACE("(%p)\n", lookup);
    return NO_ERROR;
}

static INT WINAPI rnr_nsp_set_service(LPGUID provider_id, LPWSASERVICECLASSINFOW service_class_info,
        LPWSAQUERYSETW reg_info, WSAESETSERVICEOP operation, DWORD control_flags)
{
    FIXME("(%s, %p, %p, %u, %#lx) stub\n", debugstr_guid(provider_id), service_class_info,
          reg_info, operation, control_flags);
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI rnr_nsp_install_service_class(LPGUID provider_id, LPWSASERVICECLASSINFOW info)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(provider_id), info);
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI rnr_nsp_remove_service_class(LPGUID provider_id, LPGUID service_class_id)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(provider_id), debugstr_guid(service_class_id));
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

static INT WINAPI rnr_nsp_get_service_class_info(LPGUID provider_id, LPDWORD buf_size,
        LPWSASERVICECLASSINFOW info)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(provider_id), buf_size, info);
    WSASetLastError(WSASERVICE_NOT_FOUND);
    return SOCKET_ERROR;
}

INT WINAPI NSPStartup(LPGUID provider_id, LPNSP_ROUTINE routines)
{
    TRACE("(%s, %p)\n", debugstr_guid(provider_id), routines);
    if (!provider_id || !routines)
    {
        WSASetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }
    if (routines->cbSize < FIELD_OFFSET(NSP_ROUTINE, NSPIoctl))
    {
        WSASetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }

    routines->dwMajorVersion = 1;
    routines->dwMinorVersion = 1;
    routines->NSPCleanup = rnr_nsp_cleanup;
    routines->NSPLookupServiceBegin = rnr_nsp_lookup_service_begin;
    routines->NSPLookupServiceNext = rnr_nsp_lookup_service_next;
    routines->NSPLookupServiceEnd = rnr_nsp_lookup_service_end;
    routines->NSPSetService = rnr_nsp_set_service;
    routines->NSPInstallServiceClass = rnr_nsp_install_service_class;
    routines->NSPRemoveServiceClass = rnr_nsp_remove_service_class;
    routines->NSPGetServiceClassInfo = rnr_nsp_get_service_class_info;
    if (routines->cbSize >= sizeof(NSP_ROUTINE))
        routines->NSPIoctl = NULL;
    return NO_ERROR;
}

DWORD WINAPI InstallNTDSProvider(const GUID *provider_id, const WCHAR *dll_path, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_guid(provider_id), debugstr_w(dll_path), flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI RemoveNTDSProvider(const GUID *provider_id)
{
    FIXME("(%s) stub\n", debugstr_guid(provider_id));
    return ERROR_SUCCESS;
}
