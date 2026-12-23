/*
 * New Device installation API
 *
 * Copyright 2003 Ulrich Czekalla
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
#include <stdio.h>
#include <wchar.h>

#include "windef.h"
#include "winerror.h"
#include "winbase.h"
#include "winsvc.h"
#include "winnls.h"
#include "winuser.h"
#include "winreg.h"
#include "cfgmgr32.h"
#include "newdev.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(setupapi);

/***********************************************************************
 *           InstallNewDevice (NEWDEV.@)
 */
BOOL WINAPI InstallNewDevice(HWND hwndParent, LPGUID ClassGuid, PDWORD pReboot)
{
    FIXME("Stub!\n");
    return TRUE;
}

/***********************************************************************
 *           InstallSelectedDriver (NEWDEV.@)
 */
BOOL WINAPI InstallSelectedDriver(HWND parent, HDEVINFO info, const WCHAR *reserved, BOOL backup, DWORD *reboot)
{
    FIXME("Stub! %p %p %s %u %p\n", parent, info, debugstr_w(reserved), backup, reboot);
    return TRUE;
}

/***********************************************************************
 *           UpdateDriverForPlugAndPlayDevicesA (NEWDEV.@)
 */
BOOL WINAPI UpdateDriverForPlugAndPlayDevicesA(HWND parent, const char *hardware_id,
        const char *inf_path, DWORD flags, BOOL *reboot)
{
    WCHAR hardware_idW[MAX_DEVICE_ID_LEN];
    WCHAR inf_pathW[MAX_PATH];

    MultiByteToWideChar(CP_ACP, 0, hardware_id, -1, hardware_idW, ARRAY_SIZE(hardware_idW));
    MultiByteToWideChar(CP_ACP, 0, inf_path, -1, inf_pathW, ARRAY_SIZE(inf_pathW));

    return UpdateDriverForPlugAndPlayDevicesW(parent, hardware_idW, inf_pathW, flags, reboot);
}

static BOOL hardware_id_matches(const WCHAR *id, const WCHAR *device_ids)
{
    while (*device_ids)
    {
        if (!wcscmp(id, device_ids))
            return TRUE;
        device_ids += lstrlenW(device_ids) + 1;
    }
    return FALSE;
}

/***********************************************************************
 *           UpdateDriverForPlugAndPlayDevicesW (NEWDEV.@)
 */
BOOL WINAPI UpdateDriverForPlugAndPlayDevicesW(HWND parent, const WCHAR *hardware_id,
        const WCHAR *inf_path, DWORD flags, BOOL *reboot)
{
    SP_DEVINSTALL_PARAMS_W params = {sizeof(params)};
    SP_DEVINFO_DATA device = {sizeof(device)};
    WCHAR *device_ids = NULL;
    DWORD size = 0, i, j;
    HDEVINFO set;

    static const DWORD dif_list[] =
    {
        DIF_SELECTBESTCOMPATDRV,
        DIF_ALLOW_INSTALL,
        DIF_INSTALLDEVICEFILES,
        DIF_REGISTER_COINSTALLERS,
        DIF_INSTALLINTERFACES,
        DIF_INSTALLDEVICE,
        DIF_NEWDEVICEWIZARD_FINISHINSTALL,
    };

    TRACE("parent %p, hardware_id %s, inf_path %s, flags %#lx, reboot %p.\n",
            parent, debugstr_w(hardware_id), debugstr_w(inf_path), flags, reboot);

    if (flags)
        FIXME("Unhandled flags %#lx.\n", flags);

    if (reboot) *reboot = FALSE;

    if ((set = SetupDiGetClassDevsW(NULL, NULL, 0, DIGCF_ALLCLASSES)) == INVALID_HANDLE_VALUE)
        return FALSE;

    for (i = 0; SetupDiEnumDeviceInfo(set, i, &device); ++i)
    {
        if (!SetupDiGetDeviceRegistryPropertyW(set, &device, SPDRP_HARDWAREID, NULL, (BYTE *)device_ids, size, &size))
        {
            if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
                continue;
            device_ids = realloc(device_ids, size);
            SetupDiGetDeviceRegistryPropertyW(set, &device, SPDRP_HARDWAREID, NULL, (BYTE *)device_ids, size, NULL);
        }

        if (!hardware_id_matches(hardware_id, device_ids))
            continue;

        if (!SetupDiGetDeviceInstallParamsW(set, &device, &params))
            continue;

        lstrcpyW(params.DriverPath, inf_path);
        params.Flags |= DI_ENUMSINGLEINF;
        if (!SetupDiSetDeviceInstallParamsW(set, &device, &params))
            continue;

        if (!SetupDiBuildDriverInfoList(set, &device, SPDIT_COMPATDRIVER))
            continue;

        for (j = 0; j < ARRAY_SIZE(dif_list); ++j)
        {
            if (!SetupDiCallClassInstaller(dif_list[j], set, &device) && GetLastError() != ERROR_DI_DO_DEFAULT)
                break;
        }
    }

    SetupDiDestroyDeviceInfoList(set);
    free(device_ids);
    return TRUE;
}


/***********************************************************************
 *           DiInstallDriverA (NEWDEV.@)
 */
BOOL WINAPI DiInstallDriverA(HWND parent, const char *inf_path, DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, inf_path %s, flags %#lx, reboot %p, stub!\n", parent, debugstr_a(inf_path), flags, reboot);
    return TRUE;
}

/***********************************************************************
 *           DiInstallDriverW (NEWDEV.@)
 */
BOOL WINAPI DiInstallDriverW(HWND parent, const WCHAR *inf_path, DWORD flags, BOOL *reboot)
{
    const WCHAR *base;

    FIXME("parent %p, inf_path %s, flags %#lx, reboot %p, semi-stub!\n", parent, debugstr_w(inf_path), flags, reboot);

    if (reboot)
        *reboot = FALSE;

    if (!inf_path || !inf_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    base = wcsrchr(inf_path, '\\');
    if (!base) base = wcsrchr(inf_path, '/');
    base = base ? base + 1 : inf_path;

    /* For gameflt.inf, register the gameflt filesystem filter service backed by
     * Wine's builtin fltmgr.sys so GamingServices can start it cleanly. */
    if (!wcsicmp(base, L"gameflt.inf"))
    {
        SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CREATE_SERVICE | SC_MANAGER_CONNECT);
        if (scm)
        {
            WCHAR sysdir[MAX_PATH], bin_path[MAX_PATH + 32];
            SC_HANDLE hsvc;

            if (!GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir)))
                wcscpy(sysdir, L"C:\\windows\\system32");
            swprintf(bin_path, ARRAY_SIZE(bin_path), L"%s\\drivers\\fltmgr.sys", sysdir);

            hsvc = CreateServiceW(scm, L"gameflt", L"Game mini-filter driver",
                                  SERVICE_ALL_ACCESS, SERVICE_FILE_SYSTEM_DRIVER,
                                  SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                                  bin_path, L"FSFilter Activity Monitor", NULL, NULL, NULL, NULL);
            if (hsvc)
                CloseServiceHandle(hsvc);
            CloseServiceHandle(scm);
        }
    }

    return TRUE;
}

/***********************************************************************
 *           DiInstallDevice (NEWDEV.@)
 */
BOOL WINAPI DiInstallDevice(HWND parent, HDEVINFO devinfo, SP_DEVINFO_DATA *devdata,
        SP_DRVINFO_DATA_W *drvdata, DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, devinfo %p, devdata %p, drvdata %p, flags %#lx, reboot %p, stub!\n",
            parent, devinfo, devdata, drvdata, flags, reboot);

    if (!devinfo || devinfo == INVALID_HANDLE_VALUE || !devdata || devdata->cbSize != sizeof(*devdata))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (flags & ~DIIDFLAG_BITS)
    {
        SetLastError(ERROR_INVALID_FLAGS);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    return TRUE;
}

/***********************************************************************
 *           DiRollbackDriver (NEWDEV.@)
 */
BOOL WINAPI DiRollbackDriver(HDEVINFO devinfo, SP_DEVINFO_DATA *devdata, HWND parent,
        DWORD flags, BOOL *reboot)
{
    FIXME("devinfo %p, devdata %p, parent %p, flags %#lx, reboot %p, stub!\n",
            devinfo, devdata, parent, flags, reboot);

    if (!devinfo || devinfo == INVALID_HANDLE_VALUE || !devdata || devdata->cbSize != sizeof(*devdata))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (flags & ~ROLLBACK_BITS)
    {
        SetLastError(ERROR_INVALID_FLAGS);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/***********************************************************************
 *           DiShowUpdateDevice (NEWDEV.@)
 */
BOOL WINAPI DiShowUpdateDevice(HWND parent, HDEVINFO devinfo, SP_DEVINFO_DATA *devdata,
        DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, devinfo %p, devdata %p, flags %#lx, reboot %p, stub!\n",
            parent, devinfo, devdata, flags, reboot);

    if (!devinfo || devinfo == INVALID_HANDLE_VALUE || !devdata || devdata->cbSize != sizeof(*devdata))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_CANCELLED);
    return FALSE;
}

/***********************************************************************
 *           DiShowUpdateDriver (NEWDEV.@)
 */
BOOL WINAPI DiShowUpdateDriver(HWND parent, const WCHAR *file_path, DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, file_path %s, flags %#lx, reboot %p, stub!\n",
            parent, debugstr_w(file_path), flags, reboot);

    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_CANCELLED);
    return FALSE;
}

/***********************************************************************
 *           DiUninstallDevice (NEWDEV.@)
 */
BOOL WINAPI DiUninstallDevice(HWND parent, HDEVINFO devinfo, SP_DEVINFO_DATA *devdata,
        DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, devinfo %p, devdata %p, flags %#lx, reboot %p, stub!\n",
            parent, devinfo, devdata, flags, reboot);

    if (!devinfo || devinfo == INVALID_HANDLE_VALUE || !devdata || devdata->cbSize != sizeof(*devdata))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (flags)
    {
        SetLastError(ERROR_INVALID_FLAGS);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    return SetupDiCallClassInstaller(DIF_REMOVE, devinfo, devdata);
}

/***********************************************************************
 *           DiUninstallDriverW (NEWDEV.@)
 */
BOOL WINAPI DiUninstallDriverW(HWND parent, const WCHAR *inf_path, DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, inf_path %s, flags %#lx, reboot %p, stub!\n",
            parent, debugstr_w(inf_path), flags, reboot);

    if (!inf_path || !inf_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (flags & ~DIURFLAG_VALID)
    {
        SetLastError(ERROR_INVALID_FLAGS);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    return TRUE;
}

/***********************************************************************
 *           DiUninstallDriverA (NEWDEV.@)
 */
BOOL WINAPI DiUninstallDriverA(HWND parent, const char *inf_path, DWORD flags, BOOL *reboot)
{
    WCHAR inf_pathW[MAX_PATH];

    TRACE("parent %p, inf_path %s, flags %#lx, reboot %p.\n",
            parent, debugstr_a(inf_path), flags, reboot);

    if (!inf_path || !inf_path[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!MultiByteToWideChar(CP_ACP, 0, inf_path, -1, inf_pathW, ARRAY_SIZE(inf_pathW)))
        return FALSE;
    return DiUninstallDriverW(parent, inf_pathW, flags, reboot);
}

/***********************************************************************
 *           DeviceInternetSettingUiW (NEWDEV.@)
 */
BOOL WINAPI DeviceInternetSettingUiW(HWND hwnd, HINSTANCE hinst, const WCHAR *cmdline, int show)
{
    FIXME("hwnd %p, hinst %p, cmdline %s, show %d, stub!\n",
            hwnd, hinst, debugstr_w(cmdline), show);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           GetInternetPolicies (NEWDEV.@)
 */
BOOL WINAPI GetInternetPolicies(DWORD *search_wu, DWORD *install_drivers, DWORD *wu_policy, DWORD *flags)
{
    FIXME("(%p, %p, %p, %p) stub!\n", search_wu, install_drivers, wu_policy, flags);
    if (search_wu) *search_wu = 0;
    if (install_drivers) *install_drivers = 0;
    if (wu_policy) *wu_policy = 0;
    if (flags) *flags = 0;
    return TRUE;
}

/***********************************************************************
 *           SetInternetPolicies (NEWDEV.@)
 */
BOOL WINAPI SetInternetPolicies(DWORD search_wu, DWORD install_drivers)
{
    FIXME("(%#lx, %#lx) stub!\n", search_wu, install_drivers);
    return TRUE;
}

/***********************************************************************
 *           InstallLegacyDeviceDriver (NEWDEV.@)
 */
BOOL WINAPI InstallLegacyDeviceDriver(HWND parent, const WCHAR *inf_path, const WCHAR *hw_id,
        DWORD flags, BOOL *reboot, void *arg6, void *arg7, void *arg8)
{
    FIXME("parent %p, inf_path %s, hw_id %s, flags %#lx, reboot %p, %p, %p, %p, stub!\n",
            parent, debugstr_w(inf_path), debugstr_w(hw_id), flags, reboot, arg6, arg7, arg8);
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           InstallWindowsUpdateDriver (NEWDEV.@)
 */
BOOL WINAPI InstallWindowsUpdateDriver(HWND parent, const WCHAR *hw_id, DWORD flags,
        BOOL *reboot, void *arg5, void *arg6, void *arg7)
{
    FIXME("parent %p, hw_id %s, flags %#lx, reboot %p, %p, %p, %p, stub!\n",
            parent, debugstr_w(hw_id), flags, reboot, arg5, arg6, arg7);
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           InstallWindowsUpdateDriverEx (NEWDEV.@)
 */
BOOL WINAPI InstallWindowsUpdateDriverEx(HWND parent, const WCHAR *hw_id, DWORD flags,
        BOOL *reboot, void *arg5, void *arg6, const WCHAR *arg7, void *arg8, void *arg9)
{
    FIXME("parent %p, hw_id %s, flags %#lx, reboot %p, %p, %p, %s, %p, %p, stub!\n",
            parent, debugstr_w(hw_id), flags, reboot, arg5, arg6, debugstr_w(arg7), arg8, arg9);
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           InstallWindowsUpdateDrivers (NEWDEV.@)
 */
BOOL WINAPI InstallWindowsUpdateDrivers(HWND parent, void *arg2, DWORD flags, DWORD arg4,
        BOOL *reboot, void *arg6)
{
    FIXME("parent %p, %p, flags %#lx, %#lx, reboot %p, %p, stub!\n",
            parent, arg2, flags, arg4, reboot, arg6);
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           QueryWindowsUpdateDriverStatus (NEWDEV.@)
 */
BOOL WINAPI QueryWindowsUpdateDriverStatus(HWND parent, const WCHAR *instance_id, DWORD flags,
        DWORD *status, void *arg5)
{
    FIXME("parent %p, instance_id %s, flags %#lx, status %p, %p, stub!\n",
            parent, debugstr_w(instance_id), flags, status, arg5);
    if (status) *status = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           SetDriverPackageRestorePoint (NEWDEV.@)
 */
BOOL WINAPI SetDriverPackageRestorePoint(const WCHAR *description, DWORD flags, void *info)
{
    FIXME("description %s, flags %#lx, info %p, stub!\n", debugstr_w(description), flags, info);
    return TRUE;
}

/***********************************************************************
 *           pDiDoDeviceInstallAsAdmin (NEWDEV.@)
 */
BOOL WINAPI pDiDoDeviceInstallAsAdmin(HWND parent, const WCHAR *instance_id, DWORD flags, BOOL *reboot)
{
    FIXME("parent %p, instance_id %s, flags %#lx, reboot %p, stub!\n",
            parent, debugstr_w(instance_id), flags, reboot);
    if (!instance_id || !instance_id[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (reboot) *reboot = FALSE;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           pDiDoNullDriverInstall (NEWDEV.@)
 */
BOOL WINAPI pDiDoNullDriverInstall(HWND parent, const WCHAR *instance_id)
{
    FIXME("parent %p, instance_id %s, stub!\n", parent, debugstr_w(instance_id));
    if (!instance_id || !instance_id[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           pDiRunFinishInstallOperations (NEWDEV.@)
 */
BOOL WINAPI pDiRunFinishInstallOperations(void)
{
    FIXME("() stub!\n");
    return TRUE;
}
