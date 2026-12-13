/*
 * Performance Logs & Alerts (pla.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(pla);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI PlaDeleteReport(LPCWSTR report_path)
{
    FIXME("(%s) stub\n", debugstr_w(report_path));
    if (!report_path)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PlaExpandTaskArguments(LPCWSTR name, LPCWSTR args, LPCWSTR user_text, void *p4, void **expanded)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(name), debugstr_w(args), debugstr_w(user_text), p4, expanded);
    if (expanded)
        *expanded = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI PlaExtractCabinet(LPCWSTR cab_path, LPCWSTR dest_dir, DWORD flags, void *callback)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(cab_path), debugstr_w(dest_dir), flags, callback);
    if (!cab_path || !dest_dir)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PlaGetLegacyAlertActionsFlagsFromString(LPCWSTR actions, DWORD *flags)
{
    FIXME("(%s, %p) stub\n", debugstr_w(actions), flags);
    if (!flags)
        return E_POINTER;
    *flags = 0;
    if (!actions)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PlaGetLegacyAlertActionsStringFromFlags(DWORD flags, LPWSTR *actions)
{
    FIXME("(%#lx, %p) stub\n", flags, actions);
    if (!actions)
        return E_POINTER;
    *actions = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI PlaGetServerCapabilities(LPCWSTR server, DWORD *caps)
{
    FIXME("(%s, %p) stub\n", debugstr_w(server), caps);
    if (!caps)
        return E_POINTER;
    *caps = 0;
    return S_OK;
}

void WINAPI PlaHost(HWND hwnd, HINSTANCE hinst, LPWSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI PlaServer(HWND hwnd, HINSTANCE hinst, LPWSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_w(cmdline), show);
}

void WINAPI PlaUpgrade(HWND hwnd, HINSTANCE hinst, LPWSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d) stub\n", hwnd, hinst, debugstr_w(cmdline), show);
}
