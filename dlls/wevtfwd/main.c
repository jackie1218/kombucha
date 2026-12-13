/*
 * Windows Event Forwarding WSMan plugin (wevtfwd.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(wevtfwd);

#define WEVTFWD_PLUGIN_MAGIC 0x57455654u /* 'WEVT' */

struct wevtfwd_plugin_context
{
    DWORD magic;
    DWORD flags;
};

DWORD WINAPI WSManPluginStartup(DWORD flags, PCWSTR application_id, PCWSTR extra_info, PVOID *plugin_context)
{
    struct wevtfwd_plugin_context *ctx;

    TRACE("(%#lx, %s, %s, %p)\n", flags, debugstr_w(application_id), debugstr_w(extra_info), plugin_context);

    if (!plugin_context)
        return ERROR_INVALID_PARAMETER;

    *plugin_context = NULL;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return ERROR_OUTOFMEMORY;

    ctx->magic = WEVTFWD_PLUGIN_MAGIC;
    ctx->flags = flags;
    *plugin_context = ctx;
    return NO_ERROR;
}

DWORD WINAPI WSManPluginShutdown(PVOID plugin_context, DWORD flags, DWORD reason)
{
    struct wevtfwd_plugin_context *ctx = plugin_context;

    TRACE("(%p, %#lx, %#lx)\n", plugin_context, flags, reason);

    if (ctx && ctx->magic == WEVTFWD_PLUGIN_MAGIC)
    {
        ctx->magic = 0;
        HeapFree(GetProcessHeap(), 0, ctx);
    }

    return NO_ERROR;
}

BOOL WINAPI WSManProvPullEvents(DWORD flags, PVOID context, PVOID request_details, PVOID extra)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", flags, context, request_details, extra);

    if (!context || !request_details)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WSManProvSubscribe(DWORD flags, PVOID context, PVOID request_details, PVOID resource_uri,
                               PVOID filter, PVOID bookmark, PVOID option_set, PVOID delivery_mode,
                               PVOID reserved, PVOID subscription_context)
{
    FIXME("(%#lx, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          flags, context, request_details, resource_uri, filter, bookmark,
          option_set, delivery_mode, reserved, subscription_context);

    if (!context || !request_details)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WSManProvUnsubscribe(DWORD flags, PVOID context, PVOID request_details)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, context, request_details);

    if (!context || !request_details)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
