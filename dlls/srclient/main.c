/*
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(srclient);

DWORD WINAPI SysprepCleanup(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI SysprepGeneralize(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI DisableSR(LPCWSTR drive)
{
    FIXME("(%s): stub\n", debugstr_w(drive));
    return ERROR_SUCCESS;
}

DWORD WINAPI DisableSRInternal(LPCWSTR drive, BOOL wait)
{
    FIXME("(%s, %d): stub\n", debugstr_w(drive), wait);
    return ERROR_SUCCESS;
}

DWORD WINAPI EnableSR(LPCWSTR drive)
{
    FIXME("(%s): stub\n", debugstr_w(drive));
    return ERROR_SUCCESS;
}

DWORD WINAPI EnableSREx(LPCWSTR drive, BOOL wait)
{
    FIXME("(%s, %d): stub\n", debugstr_w(drive), wait);
    return ERROR_SUCCESS;
}

DWORD WINAPI EnableSRInternal(LPCWSTR drive, BOOL wait)
{
    FIXME("(%s, %d): stub\n", debugstr_w(drive), wait);
    return ERROR_SUCCESS;
}

DWORD WINAPI SRNewSystemId(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI SRRemoveRestorePoint(DWORD rp_num)
{
    FIXME("(%lu): stub\n", rp_num);
    return ERROR_SUCCESS;
}

BOOL WINAPI SRSetRestorePointInternal(void *rp_spec, void *status, BOOL force)
{
    FIXME("(%p, %p, %d): stub\n", rp_spec, status, force);
    return TRUE;
}

DWORD WINAPI SetSRStateAfterSetup(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}
