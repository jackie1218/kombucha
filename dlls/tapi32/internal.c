/*
 * TAPI32 internal, MMC management, and UI helper functions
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
#include "wingdi.h"
#include "winuser.h"
#include "tapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tapi);

LONG WINAPI MMCInitialize(LPCWSTR server_name, void **context, DWORD *num_providers, void *callback)
{
    FIXME("(%s, %p, %p, %p): stub\n", debugstr_w(server_name), context, num_providers, callback);
    if (!context) return LINEERR_INVALPOINTER;
    *context = NULL;
    if (num_providers) *num_providers = 0;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCShutdown(void *context)
{
    FIXME("(%p): stub\n", context);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return 0;
}

LONG WINAPI MMCAddProvider(void *context, HWND hwnd, LPCWSTR filename, DWORD *provider_id)
{
    FIXME("(%p, %p, %s, %p): stub\n", context, hwnd, debugstr_w(filename), provider_id);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCConfigProvider(void *context, HWND hwnd, DWORD provider_id)
{
    FIXME("(%p, %p, %lu): stub\n", context, hwnd, provider_id);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCRemoveProvider(void *context, HWND hwnd, DWORD provider_id)
{
    FIXME("(%p, %p, %lu): stub\n", context, hwnd, provider_id);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetAvailableProviders(void *context, void *provider_list)
{
    FIXME("(%p, %p): stub\n", context, provider_list);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetProviderList(void *context, void *provider_list)
{
    FIXME("(%p, %p): stub\n", context, provider_list);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetDeviceFlags(void *context, BOOL is_line, DWORD provider_id, DWORD permanent_id,
                              DWORD *flags, DWORD *device_id)
{
    FIXME("(%p, %d, %lu, %lu, %p, %p): stub\n", context, is_line, provider_id, permanent_id, flags, device_id);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetLineInfo(void *context, void *line_info)
{
    FIXME("(%p, %p): stub\n", context, line_info);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCSetLineInfo(void *context, void *line_info)
{
    FIXME("(%p, %p): stub\n", context, line_info);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetLineStatus(void *context, HWND hwnd, DWORD status_type, DWORD provider_id,
                             DWORD permanent_id, void *status)
{
    FIXME("(%p, %p, %lu, %lu, %lu, %p): stub\n", context, hwnd, status_type, provider_id, permanent_id, status);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetPhoneInfo(void *context, void *phone_info)
{
    FIXME("(%p, %p): stub\n", context, phone_info);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCSetPhoneInfo(void *context, void *phone_info)
{
    FIXME("(%p, %p): stub\n", context, phone_info);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetPhoneStatus(void *context, HWND hwnd, DWORD status_type, DWORD provider_id,
                              DWORD permanent_id, void *status)
{
    FIXME("(%p, %p, %lu, %lu, %lu, %p): stub\n", context, hwnd, status_type, provider_id, permanent_id, status);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCGetServerConfig(void *context, void *config)
{
    FIXME("(%p, %p): stub\n", context, config);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI MMCSetServerConfig(void *context, void *config)
{
    FIXME("(%p, %p): stub\n", context, config);
    if (!context) return LINEERR_INVALAPPHANDLE;
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI internalConfig(HWND hwnd, LPCWSTR filename, DWORD provider_id, DWORD flags)
{
    FIXME("(%p, %s, %lu, %#lx): stub\n", hwnd, debugstr_w(filename), provider_id, flags);
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI internalCreateDefLocation(DWORD flags)
{
    FIXME("(%#lx): stub\n", flags);
    return 0;
}

LONG WINAPI internalNewLocationW(LPCWSTR location_name)
{
    FIXME("(%s): stub\n", debugstr_w(location_name));
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI internalPerformance(void *perf_block)
{
    FIXME("(%p): stub\n", perf_block);
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI internalRemoveLocation(DWORD location_id)
{
    FIXME("(%lu): stub\n", location_id);
    return LINEERR_OPERATIONFAILED;
}

LONG WINAPI internalRenameLocationW(LPCWSTR old_name, LPCWSTR new_name)
{
    FIXME("(%s, %s): stub\n", debugstr_w(old_name), debugstr_w(new_name));
    return LINEERR_OPERATIONFAILED;
}

BOOL WINAPI GetTapi16CallbackMsg(void *init_context, void *msg)
{
    FIXME("(%p, %p): stub\n", init_context, msg);
    return FALSE;
}

BOOL WINAPI LAddrParamsInited(void *params)
{
    FIXME("(%p): stub\n", params);
    return FALSE;
}

LONG WINAPI LOpenDialAsst(HWND hwnd, LPCWSTR address, LPCWSTR app_name, DWORD flags)
{
    FIXME("(%p, %s, %s, %#lx): stub\n", hwnd, debugstr_w(address), debugstr_w(app_name), flags);
    return TAPIERR_REQUESTFAILED;
}

INT_PTR WINAPI LocWizardDlgProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    FIXME("(%p, %#x, %Ix, %Ix): stub\n", hwnd, msg, wparam, lparam);
    return FALSE;
}

void WINAPI NonAsyncEventThread(void)
{
    FIXME("(): stub\n");
}

LRESULT WINAPI TAPIWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    FIXME("(%p, %#x, %Ix, %Ix): stub\n", hwnd, msg, wparam, lparam);
    return 0;
}

LONG WINAPI TUISPIDLLCallback(DWORD_PTR object, DWORD object_type, void *params, DWORD params_size)
{
    FIXME("(%Ix, %lu, %p, %lu): stub\n", object, object_type, params, params_size);
    return LINEERR_OPERATIONFAILED;
}
