/*
 * WLAN Group Policy Client (wlgpclnt.dll)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wlgpclnt);

DWORD WINAPI GenerateWLANPolicy(DWORD flags, BOOL *abort, WCHAR *name_space,
        void *rsop_target, void *gpo_list)
{
    FIXME("(%#lx, %p, %s, %p, %p) stub\n", flags, abort, debugstr_w(name_space),
          rsop_target, gpo_list);
    return ERROR_SUCCESS;
}

DWORD WINAPI ProcessWLANPolicyEx(DWORD flags, HANDLE user_token, HKEY root_key,
        void *deleted_gpo_list, void *changed_gpo_list, ULONG_PTR handle,
        BOOL *abort, void *status_cb, void *wbem_services, HRESULT *rsop_status)
{
    FIXME("(%#lx, %p, %p, %p, %p, %Ix, %p, %p, %p, %p) stub\n", flags, user_token,
          root_key, deleted_gpo_list, changed_gpo_list, handle, abort, status_cb,
          wbem_services, rsop_status);
    if (rsop_status) *rsop_status = S_OK;
    return ERROR_SUCCESS;
}

DWORD WINAPI WLGPAInit(void *callback_table)
{
    FIXME("(%p) stub\n", callback_table);
    return ERROR_SUCCESS;
}

DWORD WINAPI WLGPADeInit(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}
