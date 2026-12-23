/*
 * Microsoft Store Install Service (InstallService.dll) - SCM service lifecycle & state persistence
 *
 * Copyright (C) 2026 Wine contributors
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

static const WCHAR service_nameW[] = L"InstallService";
static const WCHAR reg_rootW[]     = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService";
static const WCHAR reg_stateW[]    = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService\\State";
static const WCHAR reg_settingsW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService\\Settings";
static const WCHAR reg_configW[]   = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService\\Configuration";
static const WCHAR reg_catcacheW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService\\State\\CategoryCache";
static const WCHAR reg_presearchW[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\InstallService\\State\\StorePreSearchTimes";
static const WCHAR val_autoupdateW[] = L"AutoUpdateSetting";

static SERVICE_STATUS_HANDLE service_status_handle;
static HANDLE service_stop_event;

static void create_directory_tree(WCHAR *path)
{
    WCHAR *p;

    if (!path || !path[0]) return;

    for (p = path; *p; p++)
    {
        if (*p == '\\' || *p == '/')
        {
            WCHAR saved = *p;
            if (p > path && p[-1] != ':')
            {
                *p = 0;
                CreateDirectoryW(path, NULL);
                *p = saved;
            }
        }
    }
    CreateDirectoryW(path, NULL);
}

static void ensure_reg_key(HKEY root, const WCHAR *subkey)
{
    HKEY hkey = NULL;
    LONG ret;

    ret = RegCreateKeyExW(root, subkey, 0, NULL, REG_OPTION_NON_VOLATILE,
                          KEY_READ | KEY_WRITE, NULL, &hkey, NULL);
    if (ret == ERROR_SUCCESS)
        RegCloseKey(hkey);
    else if (ret != ERROR_ACCESS_DENIED)
        WARN("RegCreateKeyExW(%s) failed: %ld\n", debugstr_w(subkey), ret);
}

void installservice_ensure_state_initialized(void)
{
    WCHAR win_dir[MAX_PATH];
    WCHAR checkpoint_dir[MAX_PATH * 2];
    UINT len;

    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_rootW);
    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_configW);
    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_settingsW);
    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_stateW);
    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_catcacheW);
    ensure_reg_key(HKEY_LOCAL_MACHINE, reg_presearchW);

    len = GetSystemWindowsDirectoryW(win_dir, ARRAY_SIZE(win_dir));
    if (len > 0 && len < ARRAY_SIZE(win_dir))
    {
        if (win_dir[len - 1] == '\\') win_dir[len - 1] = 0;
        swprintf(checkpoint_dir, ARRAY_SIZE(checkpoint_dir),
                 L"%s\\System32\\config\\systemprofile\\AppData\\Local\\Microsoft\\InstallService",
                 win_dir);
        create_directory_tree(checkpoint_dir);
    }
}

static BOOL read_dword_from_key(HKEY root, const WCHAR *subkey, const WCHAR *value_name, DWORD *out)
{
    HKEY hkey = NULL;
    DWORD type = 0, size = sizeof(DWORD), val = 0;
    LONG ret;

    ret = RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey);
    if (ret != ERROR_SUCCESS) return FALSE;

    ret = RegQueryValueExW(hkey, value_name, NULL, &type, (BYTE *)&val, &size);
    RegCloseKey(hkey);
    if (ret == ERROR_SUCCESS && type == REG_DWORD && size == sizeof(DWORD))
    {
        *out = val;
        return TRUE;
    }
    return FALSE;
}

HRESULT installservice_read_auto_update_setting(AutoUpdateSetting *value)
{
    DWORD raw = AutoUpdateSetting_Enabled;

    if (!value) return E_POINTER;

    if (!read_dword_from_key(HKEY_LOCAL_MACHINE, reg_stateW, val_autoupdateW, &raw) &&
        !read_dword_from_key(HKEY_CURRENT_USER, reg_stateW, val_autoupdateW, &raw) &&
        !read_dword_from_key(HKEY_LOCAL_MACHINE, reg_settingsW, val_autoupdateW, &raw))
    {
        raw = AutoUpdateSetting_Enabled;
    }

    if (raw > AutoUpdateSetting_EnabledByPolicy)
        raw = AutoUpdateSetting_Enabled;

    *value = (AutoUpdateSetting)raw;
    return S_OK;
}

HRESULT installservice_write_auto_update_setting(AutoUpdateSetting value)
{
    HKEY hkey = NULL;
    DWORD raw = (DWORD)value;
    LONG ret;

    if (value < AutoUpdateSetting_Disabled || value > AutoUpdateSetting_EnabledByPolicy)
        return E_INVALIDARG;

    ret = RegCreateKeyExW(HKEY_LOCAL_MACHINE, reg_stateW, 0, NULL, REG_OPTION_NON_VOLATILE,
                          KEY_SET_VALUE, NULL, &hkey, NULL);
    if (ret == ERROR_SUCCESS)
    {
        ret = RegSetValueExW(hkey, val_autoupdateW, 0, REG_DWORD, (const BYTE *)&raw, sizeof(raw));
        RegCloseKey(hkey);
        if (ret == ERROR_SUCCESS) return S_OK;
    }

    if (ret == ERROR_ACCESS_DENIED)
    {
        ret = RegCreateKeyExW(HKEY_CURRENT_USER, reg_stateW, 0, NULL, REG_OPTION_NON_VOLATILE,
                              KEY_SET_VALUE, NULL, &hkey, NULL);
        if (ret == ERROR_SUCCESS)
        {
            ret = RegSetValueExW(hkey, val_autoupdateW, 0, REG_DWORD, (const BYTE *)&raw, sizeof(raw));
            RegCloseKey(hkey);
            if (ret == ERROR_SUCCESS) return S_OK;
        }
    }

    WARN("Failed to persist AutoUpdateSetting=%lu: %ld\n", raw, ret);
    return HRESULT_FROM_WIN32(ret);
}

static void report_service_status(DWORD state, DWORD controls, DWORD win32_exit, DWORD wait_hint)
{
    SERVICE_STATUS status;

    if (!service_status_handle) return;

    status.dwServiceType             = SERVICE_WIN32_OWN_PROCESS;
    status.dwCurrentState            = state;
    status.dwControlsAccepted        = controls;
    status.dwWin32ExitCode           = win32_exit;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint              = (state == SERVICE_RUNNING || state == SERVICE_STOPPED) ? 0 : 1;
    status.dwWaitHint                = wait_hint;

    SetServiceStatus(service_status_handle, &status);
}

static DWORD WINAPI service_ctrl_handler(DWORD ctrl, DWORD event_type, void *event_data, void *context)
{
    TRACE("ctrl %lu, event_type %lu, event_data %p, context %p.\n",
          ctrl, event_type, event_data, context);

    switch (ctrl)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        TRACE("stopping InstallService.\n");
        report_service_status(SERVICE_STOP_PENDING, 0, NO_ERROR, 5000);
        if (service_stop_event) SetEvent(service_stop_event);
        return NO_ERROR;
    case SERVICE_CONTROL_INTERROGATE:
        report_service_status(SERVICE_RUNNING, SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN, NO_ERROR, 0);
        return NO_ERROR;
    default:
        FIXME("unhandled service control %lu.\n", ctrl);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

/***********************************************************************
 *      ServiceMain (installservice.1)
 */
void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    TRACE("argc %lu, argv %p.\n", argc, argv);

    service_status_handle = RegisterServiceCtrlHandlerExW(service_nameW, service_ctrl_handler, NULL);
    if (!service_status_handle)
    {
        WARN("RegisterServiceCtrlHandlerExW failed: %lu\n", GetLastError());
        return;
    }

    report_service_status(SERVICE_START_PENDING, 0, NO_ERROR, 10000);

    service_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!service_stop_event)
    {
        report_service_status(SERVICE_STOPPED, 0, GetLastError(), 0);
        service_status_handle = NULL;
        return;
    }

    installservice_ensure_state_initialized();

    report_service_status(SERVICE_RUNNING, SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN, NO_ERROR, 0);
    TRACE("InstallService running.\n");

    WaitForSingleObject(service_stop_event, INFINITE);

    CloseHandle(service_stop_event);
    service_stop_event = NULL;

    report_service_status(SERVICE_STOPPED, 0, NO_ERROR, 0);
    service_status_handle = NULL;
    TRACE("InstallService stopped.\n");
}
