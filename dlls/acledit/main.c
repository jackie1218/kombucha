/*
 * Implementation of the AclEdit Interface
 *
 * Copyright 2006 Eric Pouech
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
#include "winuser.h"
#include "wfext.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(acledit);

/***********************************************************************
 *  FMExtensionProcW (acledit.@)
 *
 */

LONG WINAPI FMExtensionProcW(HWND hWnd, WPARAM wEvent, LPARAM lParam)
{
    FIXME("(%p, %Iu, 0x%Ix) stub\n", hWnd, wEvent, lParam);
    return 0;

}

DWORD WINAPI EditAuditInfo(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI EditOwnerInfo(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI EditPermissionInfo(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SedDiscretionaryAclEditor(HWND owner, HANDLE instance, LPWSTR server,
        void *object_type, void *app_accesses, LPWSTR object_name, void *callback,
        ULONG_PTR callback_ctx, PSECURITY_DESCRIPTOR sd, BOOLEAN couldnt_read,
        BOOLEAN cant_write, LPDWORD sed_status, DWORD flags)
{
    FIXME("(%p, %p, %s, %p, %p, %s, %p, %Ix, %p, %u, %u, %p, %#lx) stub\n",
            owner, instance, debugstr_w(server), object_type, app_accesses,
            debugstr_w(object_name), callback, callback_ctx, sd, couldnt_read,
            cant_write, sed_status, flags);
    if (sed_status) *sed_status = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SedSystemAclEditor(HWND owner, HANDLE instance, LPWSTR server,
        void *object_type, void *app_accesses, LPWSTR object_name, void *callback,
        ULONG_PTR callback_ctx, PSECURITY_DESCRIPTOR sd, BOOLEAN cant_write,
        LPDWORD sed_status, DWORD flags)
{
    FIXME("(%p, %p, %s, %p, %p, %s, %p, %Ix, %p, %u, %p, %#lx) stub\n",
            owner, instance, debugstr_w(server), object_type, app_accesses,
            debugstr_w(object_name), callback, callback_ctx, sd, cant_write,
            sed_status, flags);
    if (sed_status) *sed_status = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI SedTakeOwnership(HWND owner, HANDLE instance, LPWSTR server,
        LPWSTR object_type_name, LPWSTR object_name, UINT count, void *callback,
        ULONG_PTR callback_ctx, PSECURITY_DESCRIPTOR sd, BOOLEAN couldnt_read,
        BOOLEAN cant_write, LPDWORD sed_status, void *help_info, DWORD flags)
{
    FIXME("(%p, %p, %s, %s, %s, %u, %p, %Ix, %p, %u, %u, %p, %p, %#lx) stub\n",
            owner, instance, debugstr_w(server), debugstr_w(object_type_name),
            debugstr_w(object_name), count, callback, callback_ctx, sd,
            couldnt_read, cant_write, sed_status, help_info, flags);
    if (sed_status) *sed_status = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
