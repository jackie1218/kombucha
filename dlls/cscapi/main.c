/*
 * Offline Files / Client-Side Caching API (cscapi.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(cscapi);

DWORD WINAPI CscNetApiGetInterface(ULONG *version, ULONG *reserved, void **iface, DWORD *flags)
{
    FIXME("(%p, %p, %p, %p) stub\n", version, reserved, iface, flags);
    if (iface) *iface = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI CscSearchApiGetInterface(ULONG version, ULONG reserved, void **iface)
{
    FIXME("(%lu, %lu, %p) stub\n", version, reserved, iface);
    if (!iface) return ERROR_INVALID_PARAMETER;
    *iface = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI OfflineFilesEnable(BOOL enable, BOOL *reboot_required)
{
    FIXME("(%d, %p) stub\n", enable, reboot_required);
    if (reboot_required) *reboot_required = FALSE;
    return ERROR_SERVICE_DISABLED;
}

DWORD WINAPI OfflineFilesGetShareCachingMode(const WCHAR *path, DWORD *caching_mode)
{
    FIXME("(%s, %p) stub\n", debugstr_w(path), caching_mode);
    if (!path || !caching_mode) return ERROR_INVALID_PARAMETER;
    *caching_mode = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OfflineFilesQueryStatus(BOOL *active, BOOL *enabled)
{
    TRACE("(%p, %p)\n", active, enabled);
    if (active) *active = FALSE;
    if (enabled) *enabled = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI OfflineFilesQueryStatusEx(BOOL *active, BOOL *enabled, BOOL *available)
{
    TRACE("(%p, %p, %p)\n", active, enabled, available);
    if (active) *active = FALSE;
    if (enabled) *enabled = FALSE;
    if (available) *available = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI OfflineFilesStart(void)
{
    FIXME("() stub\n");
    return ERROR_SERVICE_DISABLED;
}
