/*
 * PowerShell WS-Management Plugin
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

WINE_DEFAULT_DEBUG_CHANNEL(pwrshplugin);

DWORD WINAPI GetCLRVersionForPSVersion(const WCHAR *ps_version, WCHAR *clr_version, DWORD *clr_version_len,
        void *a4, void *a5)
{
    FIXME("(%s, %p, %p, %p, %p): stub\n", debugstr_w(ps_version), clr_version, clr_version_len, a4, a5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI PerformWSManPluginReportCompletion(void)
{
    FIXME("(): stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI WSManPluginStartup(DWORD flags, const WCHAR *app_id, const WCHAR *extra_info, void **plugin_ctx)
{
    FIXME("(%#lx, %s, %s, %p): stub\n", flags, debugstr_w(app_id), debugstr_w(extra_info), plugin_ctx);
    if (plugin_ctx) *plugin_ctx = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI WSManPluginShutdown(void *plugin_ctx, DWORD flags, DWORD reason)
{
    FIXME("(%p, %#lx, %#lx): stub\n", plugin_ctx, flags, reason);
    return ERROR_SUCCESS;
}

void WINAPI WSManPluginShell(void *plugin_ctx, void *request_details, DWORD flags,
        void *startup_info, void *inbound_shell_info)
{
    FIXME("(%p, %p, %#lx, %p, %p): stub\n", plugin_ctx, request_details, flags, startup_info, inbound_shell_info);
}

void WINAPI WSManPluginReleaseShellContext(void *shell_ctx)
{
    FIXME("(%p): stub\n", shell_ctx);
}

void WINAPI WSManPluginCommand(void *plugin_ctx, void *request_details, DWORD flags,
        void *shell_ctx, const WCHAR *command_line)
{
    FIXME("(%p, %p, %#lx, %p, %s): stub\n", plugin_ctx, request_details, flags, shell_ctx, debugstr_w(command_line));
}

void WINAPI WSManPluginReleaseCommandContext(void *shell_ctx, void *command_ctx)
{
    FIXME("(%p, %p): stub\n", shell_ctx, command_ctx);
}

void WINAPI WSManPluginSend(void *plugin_ctx, void *request_details, DWORD flags,
        void *shell_ctx, void *command_ctx, const WCHAR *stream)
{
    FIXME("(%p, %p, %#lx, %p, %p, %s): stub\n", plugin_ctx, request_details, flags, shell_ctx, command_ctx, debugstr_w(stream));
}

void WINAPI WSManPluginReceive(void *plugin_ctx, void *request_details, DWORD flags,
        void *shell_ctx, void *command_ctx)
{
    FIXME("(%p, %p, %#lx, %p, %p): stub\n", plugin_ctx, request_details, flags, shell_ctx, command_ctx);
}

void WINAPI WSManPluginSignal(void *plugin_ctx, void *request_details, DWORD flags,
        void *shell_ctx, void *command_ctx)
{
    FIXME("(%p, %p, %#lx, %p, %p): stub\n", plugin_ctx, request_details, flags, shell_ctx, command_ctx);
}

void WINAPI WSManPluginConnect(void *plugin_ctx, void *request_details, DWORD flags,
        void *shell_ctx, void *command_ctx)
{
    FIXME("(%p, %p, %#lx, %p, %p): stub\n", plugin_ctx, request_details, flags, shell_ctx, command_ctx);
}
