/*
 * Copyright 2021 Louis Lenders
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msctfmonitor);

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub!\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_INVALIDARG;

    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DoMsCtfMonitor(DWORD flags, HANDLE event)
{
    FIXME("(%#lx, %p) stub!\n", flags, event);
    return FALSE;
}

HRESULT WINAPI InitLocalMsCtfMonitor(DWORD flags)
{
    FIXME("%ld stub!\n", flags);
    return E_FAIL;
}

HRESULT WINAPI UninitLocalMsCtfMonitor(void)
{
    TRACE("()\n");
    return S_OK;
}
