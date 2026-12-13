/*
 * Microsoft Serial Controller Driver API implementation
 *
 * Copyright 2025 Stefan Brüns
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
#include "winreg.h"
#include "winuser.h"
#include "setupapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msports);

DECLARE_HANDLE(HCOMDB);

LONG WINAPI ComDBClose(HCOMDB hComDB)
{
    FIXME("stub\n");
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI ComDBOpen(HCOMDB *phComDB)
{
    FIXME("stub\n");
    *phComDB = INVALID_HANDLE_VALUE;
    return ERROR_ACCESS_DENIED;
}

LONG WINAPI ComDBClaimNextFreePort(HCOMDB hComDB, LPDWORD com_number)
{
    FIXME("(%p, %p): stub\n", hComDB, com_number);
    if (!com_number) return ERROR_INVALID_PARAMETER;
    *com_number = 0;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI ComDBClaimPort(HCOMDB hComDB, DWORD com_number, BOOL force_claim, PBOOL forced)
{
    FIXME("(%p, %lu, %d, %p): stub\n", hComDB, com_number, force_claim, forced);
    if (forced) *forced = FALSE;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI ComDBGetCurrentPortUsage(HCOMDB hComDB, PBYTE buffer, DWORD buffer_size,
        ULONG report_type, LPDWORD max_ports_reported)
{
    FIXME("(%p, %p, %lu, %lu, %p): stub\n", hComDB, buffer, buffer_size, report_type, max_ports_reported);
    if (max_ports_reported) *max_ports_reported = 0;
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI ComDBReleasePort(HCOMDB hComDB, DWORD com_number)
{
    FIXME("(%p, %lu): stub\n", hComDB, com_number);
    return ERROR_INVALID_PARAMETER;
}

LONG WINAPI ComDBResizeDatabase(HCOMDB hComDB, DWORD new_size)
{
    FIXME("(%p, %lu): stub\n", hComDB, new_size);
    return ERROR_INVALID_PARAMETER;
}

BOOL WINAPI ParallelPortPropPageProvider(void *info, void *add_prop_sheet_page_proc, LPARAM lparam)
{
    FIXME("(%p, %p, %Ix): stub\n", info, add_prop_sheet_page_proc, lparam);
    return FALSE;
}

DWORD WINAPI PortsClassInstaller(UINT install_function, void *dev_info_set, void *dev_info_data)
{
    FIXME("(%u, %p, %p): stub\n", install_function, dev_info_set, dev_info_data);
    return ERROR_DI_DO_DEFAULT;
}

LONG WINAPI SerialDisplayAdvancedSettings(HWND parent, void *dev_info_set, void *dev_info_data)
{
    FIXME("(%p, %p, %p): stub\n", parent, dev_info_set, dev_info_data);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI SerialPortPropPageProvider(void *info, void *add_prop_sheet_page_proc, LPARAM lparam)
{
    FIXME("(%p, %p, %Ix): stub\n", info, add_prop_sheet_page_proc, lparam);
    return FALSE;
}
