/*
 * Network Location Awareness API (nlaapi.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(nlaapi);

DWORD WINAPI NlaGetCaptivePortalHosts(const GUID *network_id, void **hosts)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(network_id), hosts);
    if (!network_id || !hosts) return ERROR_INVALID_PARAMETER;
    *hosts = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NlaIndicateReprobe(const GUID *network_id)
{
    FIXME("(%s) stub\n", debugstr_guid(network_id));
    if (!network_id) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}
