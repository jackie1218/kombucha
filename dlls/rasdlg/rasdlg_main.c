/*
 * Implementation of the Remote Access Common Dialog API
 *
 * Copyright 2009 CodeWeavers, Aric Stewart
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
#include "rasdlg.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rasdlg);

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

DWORD WINAPI DwTerminalDlg(LPWSTR device_type, HANDLE port, HWND owner, LPWSTR title, DWORD arg5)
{
    FIXME("(%s, %p, %p, %s, %#lx) stub\n", debugstr_w(device_type), port, owner, debugstr_w(title), arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI GetRasDialOutProtocols(void)
{
    FIXME("() stub\n");
    return 0;
}

BOOL WINAPI RasAutodialQueryDlgA(HWND owner, LPCSTR address, LPCSTR entry, DWORD timeout, BOOL *auto_dial)
{
    FIXME("(%p, %s, %s, %lu, %p) stub\n", owner, debugstr_a(address), debugstr_a(entry), timeout, auto_dial);
    if (auto_dial) *auto_dial = FALSE;
    return FALSE;
}

BOOL WINAPI RasAutodialQueryDlgW(HWND owner, LPCWSTR address, LPCWSTR entry, DWORD timeout, BOOL *auto_dial)
{
    FIXME("(%p, %s, %s, %lu, %p) stub\n", owner, debugstr_w(address), debugstr_w(entry), timeout, auto_dial);
    if (auto_dial) *auto_dial = FALSE;
    return FALSE;
}

BOOL WINAPI RasDialDlgA(LPSTR phonebook, LPSTR entry, LPSTR phone_number, void *info)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_a(phonebook), debugstr_a(entry), debugstr_a(phone_number), info);
    return FALSE;
}

BOOL WINAPI RasDialDlgW(LPWSTR phonebook, LPWSTR entry, LPWSTR phone_number, void *info)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(phonebook), debugstr_w(entry), debugstr_w(phone_number), info);
    return FALSE;
}

BOOL WINAPI RasEntryDlgA(LPSTR phonebook, LPSTR entry, void *info)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_a(phonebook), debugstr_a(entry), info);
    return FALSE;
}

BOOL WINAPI RasEntryDlgW(LPWSTR phonebook, LPWSTR entry, RASENTRYDLGW *lpInfo)
{
    FIXME("(%s %s %p) stub\n", debugstr_w(phonebook), debugstr_w(entry), lpInfo);
    return FALSE;
}

DWORD WINAPI RasHandleDiagnostics(HWND owner, LPCWSTR entry, DWORD error, void *reserved)
{
    FIXME("(%p, %s, %lu, %p) stub\n", owner, debugstr_w(entry), error, reserved);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI RasPhonebookDlgA(LPSTR phonebook, LPSTR entry, void *info)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_a(phonebook), debugstr_a(entry), info);
    return FALSE;
}

BOOL WINAPI RasPhonebookDlgW(LPWSTR phonebook, LPWSTR entry, void *info)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(phonebook), debugstr_w(entry), info);
    return FALSE;
}

DWORD WINAPI RasSrvAddPropPages(void *conn, void *add_page_fn, LPARAM lparam, void *arg4, void *arg5)
{
    FIXME("(%p, %p, %Ix, %p, %p) stub\n", conn, add_page_fn, lparam, arg4, arg5);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI RasSrvAllowConnectionsConfig(BOOL *allow)
{
    FIXME("(%p) stub\n", allow);
    if (allow) *allow = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvCleanupService(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvEnumConnections(void *conns, LPDWORD size, LPDWORD count)
{
    FIXME("(%p, %p, %p) stub\n", conns, size, count);
    if (size) *size = 0;
    if (count) *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvHangupConnection(void *conn)
{
    FIXME("(%p) stub\n", conn);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI RasSrvInitializeService(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvIsConnectionConnected(void *conn, BOOL *connected)
{
    FIXME("(%p, %p) stub\n", conn, connected);
    if (connected) *connected = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvIsICConfigured(BOOL *configured)
{
    FIXME("(%p) stub\n", configured);
    if (configured) *configured = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSrvIsServiceRunning(BOOL *running)
{
    FIXME("(%p) stub\n", running);
    if (running) *running = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasUserEnableManualDial(HWND owner, BOOL logon, BOOL enable)
{
    FIXME("(%p, %d, %d) stub\n", owner, logon, enable);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI RasUserGetManualDial(HWND owner, BOOL logon, BOOL *enabled)
{
    FIXME("(%p, %d, %p) stub\n", owner, logon, enabled);
    if (enabled) *enabled = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasUserPrefsDlg(HWND owner)
{
    FIXME("(%p) stub\n", owner);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL WINAPI RouterEntryDlgA(LPSTR machine, LPSTR phonebook, LPSTR entry, void *info)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_a(machine), debugstr_a(phonebook), debugstr_a(entry), info);
    return FALSE;
}

BOOL WINAPI RouterEntryDlgW(LPWSTR machine, LPWSTR phonebook, LPWSTR entry, void *info)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(machine), debugstr_w(phonebook), debugstr_w(entry), info);
    return FALSE;
}
