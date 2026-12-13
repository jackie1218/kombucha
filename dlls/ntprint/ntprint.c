/*
 * Implementation of the Spooler Setup API (Printing)
 *
 * Copyright 2007 Detlef Riekenberg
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wingdi.h"
#include "winnls.h"
#include "winver.h"
#include "winspool.h"
#include "winreg.h"
#include "winuser.h"
#include "prsht.h"
#include "setupapi.h"
#include "initguid.h"
#include "devguid.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntprint);

typedef struct {
  LPMONITOR_INFO_2W mi2;    /* Buffer for installed Monitors */
  DWORD installed;          /* Number of installed Monitors */
} monitorinfo_t;

typedef struct _PSETUP_DRV_FIELD {
    DWORD type;
    void *data;
} PSETUP_DRV_FIELD;

enum ntprint_platform {
    NTPRINT_PLATFORM_ALPHA = 0,
    NTPRINT_PLATFORM_X86   = 1,
    NTPRINT_PLATFORM_MIPS  = 2,
    NTPRINT_PLATFORM_PPC   = 3,
    NTPRINT_PLATFORM_WIN95 = 4,
    NTPRINT_PLATFORM_IA64  = 5,
    NTPRINT_PLATFORM_ALPHA64 = 6,
    NTPRINT_PLATFORM_X64   = 7,
    NTPRINT_PLATFORM_ARM   = 8,
    NTPRINT_PLATFORM_ARM64 = 9,
};

/*****************************************************
 *  PSetupCreateMonitorInfo  [NTPRINT.@]
 *
 *
 */

HANDLE WINAPI PSetupCreateMonitorInfo(DWORD unknown1, WCHAR *server)
{
    monitorinfo_t * mi=NULL;
    DWORD needed;
    DWORD res;

    TRACE("(%ld, %s)\n", unknown1, debugstr_w(server));

    mi = HeapAlloc(GetProcessHeap(), 0, sizeof(monitorinfo_t));
    if (!mi) {
        /* FIXME: SetLastError() needed? */
        return NULL;
    }

    /* Get the needed size for all Monitors */
    res = EnumMonitorsW(server, 2, NULL, 0, &needed, &mi->installed);
    if (!res && (GetLastError() == ERROR_INSUFFICIENT_BUFFER)) {
        mi->mi2 = HeapAlloc(GetProcessHeap(), 0, needed);
        res = EnumMonitorsW(server, 2, (LPBYTE) mi->mi2, needed, &needed, &mi->installed);
    }

    if (!res) {
        HeapFree(GetProcessHeap(), 0, mi);
        return NULL;
    }

    TRACE("=> %p (%lu monitors installed)\n", mi, mi->installed);
    return mi;
}

/*****************************************************
 *  PSetupDestroyMonitorInfo  [NTPRINT.@]
 *
 */

VOID WINAPI PSetupDestroyMonitorInfo(HANDLE monitorinfo)
{
    monitorinfo_t * mi = monitorinfo;

    TRACE("(%p)\n", mi);
    if (mi) {
        if (mi->installed) HeapFree(GetProcessHeap(), 0, mi->mi2);
        HeapFree(GetProcessHeap(), 0, mi);
    }
}

/*****************************************************
 *  PSetupEnumMonitor  [NTPRINT.@]
 *
 * Copy the selected Monitorname to a buffer
 *
 * PARAMS
 *  monitorinfo [I]  HANDLE from PSetupCreateMonitorInfo
 *  index       [I]  Nr. of the Monitorname to copy
 *  buffer      [I]  Target, that receive the Monitorname
 *  psize       [IO] PTR to a DWORD that hold the size of the buffer and receive
 *                   the needed size, when the buffer is too small
 *
 * RETURNS
 *  Success:  TRUE
 *  Failure:  FALSE
 *
 * NOTES
 *   size is in Bytes on w2k and WCHAR on XP
 *
 */

BOOL WINAPI PSetupEnumMonitor(HANDLE monitorinfo, DWORD index, LPWSTR buffer, LPDWORD psize)
{
    monitorinfo_t * mi = monitorinfo;
    LPWSTR  nameW;
    DWORD   len;

    TRACE("(%p, %lu, %p, %p) => %ld\n", mi, index, buffer, psize, psize ? *psize : 0);

    if (index < mi->installed) {
        nameW = mi->mi2[index].pName;
        len = lstrlenW(nameW) + 1;
        if (len <= *psize) {
            memcpy(buffer, nameW, len * sizeof(WCHAR));
            TRACE("#%lu: %s\n", index, debugstr_w(buffer));
            return TRUE;
        }
        *psize = len;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/*****************************************************
 *  PSetupThisPlatform  [NTPRINT.@]
 */
DWORD WINAPI PSetupThisPlatform(void)
{
    SYSTEM_INFO si;

    TRACE("()\n");

    GetNativeSystemInfo(&si);
    switch (si.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_IA64:
        return NTPRINT_PLATFORM_IA64;
    case PROCESSOR_ARCHITECTURE_AMD64:
        return NTPRINT_PLATFORM_X64;
    case PROCESSOR_ARCHITECTURE_ARM:
        return NTPRINT_PLATFORM_ARM;
    case PROCESSOR_ARCHITECTURE_ARM64:
        return NTPRINT_PLATFORM_ARM64;
    default:
        return NTPRINT_PLATFORM_X86;
    }
}

/*****************************************************
 *  PSetupFreeMem  [NTPRINT.@]
 */
void WINAPI PSetupFreeMem(void *ptr)
{
    TRACE("(%p)\n", ptr);
    LocalFree(ptr);
}

/*****************************************************
 *  PSetupDestroyDriverInfo3  [NTPRINT.@]
 */
void WINAPI PSetupDestroyDriverInfo3(DRIVER_INFO_3W *info)
{
    TRACE("(%p)\n", info);
    LocalFree(info);
}

/*****************************************************
 *  PSetupFreeDrvField  [NTPRINT.@]
 */
void WINAPI PSetupFreeDrvField(PSETUP_DRV_FIELD *field)
{
    TRACE("(%p)\n", field);
    if (field)
    {
        LocalFree(field->data);
        field->data = NULL;
    }
}

/*****************************************************
 *  PSetupDestroySelectedDriverInfo  [NTPRINT.@]
 */
BOOL WINAPI PSetupDestroySelectedDriverInfo(void *info)
{
    TRACE("(%p)\n", info);
    LocalFree(info);
    return TRUE;
}

/*****************************************************
 *  PSetupSetNonInteractiveMode  [NTPRINT.@]
 */
BOOL WINAPI PSetupSetNonInteractiveMode(BOOL non_interactive)
{
    TRACE("(%d)\n", non_interactive);
    return SetupSetNonInteractiveMode(non_interactive);
}

/*****************************************************
 *  PSetupCreatePrinterDeviceInfoList  [NTPRINT.@]
 */
HDEVINFO WINAPI PSetupCreatePrinterDeviceInfoList(HWND hwnd)
{
    TRACE("(%p)\n", hwnd);
    return SetupDiCreateDeviceInfoList(&GUID_DEVCLASS_PRINTER, hwnd);
}

/*****************************************************
 *  PSetupDestroyPrinterDeviceInfoList  [NTPRINT.@]
 */
void WINAPI PSetupDestroyPrinterDeviceInfoList(HDEVINFO devinfo)
{
    TRACE("(%p)\n", devinfo);
    if (devinfo && devinfo != INVALID_HANDLE_VALUE)
        SetupDiDestroyDeviceInfoList(devinfo);
}

/*****************************************************
 *  ClassInstall32  [NTPRINT.@]
 */
DWORD WINAPI ClassInstall32(DI_FUNCTION function, HDEVINFO devinfo, PSP_DEVINFO_DATA devdata)
{
    FIXME("(%#x, %p, %p): stub\n", function, devinfo, devdata);
    return ERROR_DI_DO_DEFAULT;
}

/*****************************************************
 *  PSetupAssociateICMProfiles  [NTPRINT.@]
 */
BOOL WINAPI PSetupAssociateICMProfiles(LPCWSTR profiles, LPCWSTR printer)
{
    FIXME("(%s, %s): stub\n", debugstr_w(profiles), debugstr_w(printer));
    if (!profiles || !printer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupBuildDriverList  [NTPRINT.@]
 */
HRESULT WINAPI PSetupBuildDriverList(HDEVINFO devinfo)
{
    FIXME("(%p): stub\n", devinfo);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupBuildDriversFromPath  [NTPRINT.@]
 */
BOOL WINAPI PSetupBuildDriversFromPath(HDEVINFO devinfo, LPCWSTR path, BOOL recursive)
{
    FIXME("(%p, %s, %d): stub\n", devinfo, debugstr_w(path), recursive);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupCheckForDriversInDriverStore  [NTPRINT.@]
 */
BOOL WINAPI PSetupCheckForDriversInDriverStore(void *arg1, void *arg2, void *arg3,
        DWORD arg4, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %#lx, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupCopyDriverPackageFiles  [NTPRINT.@]
 */
HRESULT WINAPI PSetupCopyDriverPackageFiles(LPCWSTR inf_path, LPCWSTR section, LPCWSTR dest_dir,
        DWORD flags, void *reserved)
{
    FIXME("(%s, %s, %s, %#lx, %p): stub\n", debugstr_w(inf_path), debugstr_w(section),
          debugstr_w(dest_dir), flags, reserved);
    if (!inf_path || !dest_dir)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupCreateDrvSetupPage  [NTPRINT.@]
 */
HPROPSHEETPAGE WINAPI PSetupCreateDrvSetupPage(void *drv_setup_page, HWND parent)
{
    FIXME("(%p, %p): stub\n", drv_setup_page, parent);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  PSetupDisassociateICMProfiles  [NTPRINT.@]
 */
BOOL WINAPI PSetupDisassociateICMProfiles(LPCWSTR printer)
{
    FIXME("(%s): stub\n", debugstr_w(printer));
    if (!printer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupDownloadAndInstallLegacyDriverW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupDownloadAndInstallLegacyDriverW(HWND hwnd, LPCWSTR server, LPCWSTR driver_name)
{
    FIXME("(%p, %s, %s): stub\n", hwnd, debugstr_w(server), debugstr_w(driver_name));
    if (!driver_name)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupDriverInfoFromDeviceID  [NTPRINT.@]
 */
void *WINAPI PSetupDriverInfoFromDeviceID(HDEVINFO devinfo, LPCWSTR device_id, LPCWSTR server,
        DWORD flags, void *reserved)
{
    FIXME("(%p, %s, %s, %#lx, %p): stub\n", devinfo, debugstr_w(device_id),
          debugstr_w(server), flags, reserved);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  PSetupDriverInfoFromName  [NTPRINT.@]
 */
void *WINAPI PSetupDriverInfoFromName(HDEVINFO devinfo, LPCWSTR driver_name, DWORD platform)
{
    FIXME("(%p, %s, %lu): stub\n", devinfo, debugstr_w(driver_name), platform);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  PSetupDriverStoreAddDriverPackage  [NTPRINT.@]
 */
HRESULT WINAPI PSetupDriverStoreAddDriverPackage(LPCWSTR inf_path, DWORD flags,
        LPCWSTR architecture, void *reserved)
{
    FIXME("(%s, %#lx, %s, %p): stub\n", debugstr_w(inf_path), flags,
          debugstr_w(architecture), reserved);
    if (!inf_path)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupDriverStoreFindDriverPackageW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupDriverStoreFindDriverPackageW(LPCWSTR inf_path, DWORD flags,
        LPWSTR dest_path, LPDWORD dest_size)
{
    FIXME("(%s, %#lx, %p, %p): stub\n", debugstr_w(inf_path), flags, dest_path, dest_size);
    if (!dest_path || !dest_size || *dest_size < MAX_PATH)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevateAndCallDriverStoreAddDriverPackage  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevateAndCallDriverStoreAddDriverPackage(HWND hwnd, LPCWSTR inf_path,
        DWORD flags, LPCWSTR architecture, LPWSTR dest_path, LPDWORD dest_size)
{
    FIXME("(%p, %s, %#lx, %s, %p, %p): stub\n", hwnd, debugstr_w(inf_path), flags,
          debugstr_w(architecture), dest_path, dest_size);
    if (!inf_path)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevatedDriverStoreAddDriverPackageW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevatedDriverStoreAddDriverPackageW(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevatedInstallDownloadedLegacyDriverW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevatedInstallDownloadedLegacyDriverW(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevatedInstallDriverPackageFromConnectionW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevatedInstallDriverPackageFromConnectionW(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevatedInstallPrinterDriverFromTheWebW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevatedInstallPrinterDriverFromTheWebW(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupElevatedLegacyPrintDriverInstallW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupElevatedLegacyPrintDriverInstallW(HWND hwnd, HINSTANCE hinst,
        LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupFindCompatibleDriverFromName  [NTPRINT.@]
 */
BOOL WINAPI PSetupFindCompatibleDriverFromName(HDEVINFO devinfo, LPCWSTR driver_name,
        DWORD platform, void *arg4, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p): stub\n", devinfo, debugstr_w(driver_name),
          platform, arg4, arg5, arg6, arg7);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupGetActualInstallSection  [NTPRINT.@]
 */
BOOL WINAPI PSetupGetActualInstallSection(HINF hinf, LPCWSTR section, DWORD platform,
        LPWSTR actual_section, DWORD actual_len, LPDWORD required_len)
{
    FIXME("(%p, %s, %lu, %p, %lu, %p): stub\n", hinf, debugstr_w(section), platform,
          actual_section, actual_len, required_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupGetCatalogNameFromInfW  [NTPRINT.@]
 */
HRESULT WINAPI PSetupGetCatalogNameFromInfW(LPCWSTR inf_path, LPCWSTR section,
        LPWSTR catalog_name, DWORD catalog_len)
{
    FIXME("(%s, %s, %p, %lu): stub\n", debugstr_w(inf_path), debugstr_w(section),
          catalog_name, catalog_len);
    if (!inf_path || !catalog_name || !catalog_len)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupGetDriverInfo3  [NTPRINT.@]
 */
DRIVER_INFO_3W *WINAPI PSetupGetDriverInfo3(void *drv_info)
{
    FIXME("(%p): stub\n", drv_info);
    if (!drv_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  PSetupGetInfDriverStoreLocation  [NTPRINT.@]
 */
HRESULT WINAPI PSetupGetInfDriverStoreLocation(WORD arch, LPCWSTR inf_path,
        LPWSTR dest_path, DWORD dest_len)
{
    FIXME("(%u, %s, %p, %lu): stub\n", arch, debugstr_w(inf_path), dest_path, dest_len);
    if (!inf_path || !dest_path || dest_len < MAX_PATH)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupGetLocalDataField  [NTPRINT.@]
 */
BOOL WINAPI PSetupGetLocalDataField(void *drv_info, DWORD field_id, PSETUP_DRV_FIELD *field)
{
    FIXME("(%p, %lu, %p): stub\n", drv_info, field_id, field);
    if (!drv_info || !field)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupGetPathToSearch  [NTPRINT.@]
 */
BOOL WINAPI PSetupGetPathToSearch(HWND hwnd, LPCWSTR title, LPCWSTR file_name,
        DWORD flags, DWORD platform, LPWSTR path_out)
{
    FIXME("(%p, %s, %s, %#lx, %lu, %p): stub\n", hwnd, debugstr_w(title),
          debugstr_w(file_name), flags, platform, path_out);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupGetSelectedDriverInfo  [NTPRINT.@]
 */
void *WINAPI PSetupGetSelectedDriverInfo(HDEVINFO devinfo, void *reserved)
{
    FIXME("(%p, %p): stub\n", devinfo, reserved);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/*****************************************************
 *  PSetupInstallDriverPackageFromConnection  [NTPRINT.@]
 */
HRESULT WINAPI PSetupInstallDriverPackageFromConnection(LPCWSTR connection, DWORD flags)
{
    FIXME("(%s, %#lx): stub\n", debugstr_w(connection), flags);
    if (!connection)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupInstallICMProfiles  [NTPRINT.@]
 */
BOOL WINAPI PSetupInstallICMProfiles(LPCWSTR server, LPCWSTR profiles)
{
    FIXME("(%s, %s): stub\n", debugstr_w(server), debugstr_w(profiles));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupInstallInboxDriverSilently  [NTPRINT.@]
 */
BOOL WINAPI PSetupInstallInboxDriverSilently(LPCWSTR driver_name)
{
    FIXME("(%s): stub\n", debugstr_w(driver_name));
    if (!driver_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupInstallMonitor  [NTPRINT.@]
 */
BOOL WINAPI PSetupInstallMonitor(HWND hwnd)
{
    FIXME("(%p): stub\n", hwnd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupInstallPrinterDriver  [NTPRINT.@]
 */
DWORD WINAPI PSetupInstallPrinterDriver(HDEVINFO devinfo, void *drv_info, LPCWSTR server,
        DWORD platform, DWORD version, void *arg6, void *arg7, void *arg8,
        LPCWSTR source_path, DWORD flags, void *arg11)
{
    FIXME("(%p, %p, %s, %lu, %lu, %p, %p, %p, %s, %#lx, %p): stub\n",
          devinfo, drv_info, debugstr_w(server), platform, version,
          arg6, arg7, arg8, debugstr_w(source_path), flags, arg11);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/*****************************************************
 *  PSetupIsCompatibleDriver  [NTPRINT.@]
 */
BOOL WINAPI PSetupIsCompatibleDriver(HDEVINFO devinfo, LPCWSTR inf_path, LPCWSTR driver_name,
        DWORD platform, void *arg5, DWORD flags, void *arg7)
{
    FIXME("(%p, %s, %s, %lu, %p, %#lx, %p): stub\n", devinfo, debugstr_w(inf_path),
          debugstr_w(driver_name), platform, arg5, flags, arg7);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupIsDriverInstalled  [NTPRINT.@]
 */
BOOL WINAPI PSetupIsDriverInstalled(LPCWSTR server, LPCWSTR driver_name, DWORD platform,
        DWORD version, void *reserved)
{
    DRIVER_INFO_1W *drivers = NULL;
    DWORD needed = 0, returned = 0, i;
    BOOL found = FALSE;

    TRACE("(%s, %s, %lu, %lu, %p)\n", debugstr_w(server), debugstr_w(driver_name),
          platform, version, reserved);

    if (!driver_name || !driver_name[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!EnumPrinterDriversW((LPWSTR)server, NULL, 1, NULL, 0, &needed, &returned) &&
        GetLastError() == ERROR_INSUFFICIENT_BUFFER && needed)
    {
        drivers = HeapAlloc(GetProcessHeap(), 0, needed);
        if (drivers && EnumPrinterDriversW((LPWSTR)server, NULL, 1, (BYTE *)drivers,
                                           needed, &needed, &returned))
        {
            for (i = 0; i < returned; i++)
            {
                if (drivers[i].pName && !wcsicmp(drivers[i].pName, driver_name))
                {
                    found = TRUE;
                    break;
                }
            }
        }
        HeapFree(GetProcessHeap(), 0, drivers);
    }

    return found;
}

/*****************************************************
 *  PSetupIsTheDriverFoundInInfInstalled  [NTPRINT.@]
 */
BOOL WINAPI PSetupIsTheDriverFoundInInfInstalled(LPCWSTR server, void *drv_info,
        DWORD platform, DWORD version)
{
    FIXME("(%s, %p, %lu, %lu): stub\n", debugstr_w(server), drv_info, platform, version);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupParseInfAndCommitFileQueue  [NTPRINT.@]
 */
BOOL WINAPI PSetupParseInfAndCommitFileQueue(HWND hwnd, LPCWSTR inf_path, LPCWSTR section,
        LPCWSTR source_path, void *reserved, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %p, %#lx): stub\n", hwnd, debugstr_w(inf_path),
          debugstr_w(section), debugstr_w(source_path), reserved, flags);
    if (!section || !source_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupPreSelectDriver  [NTPRINT.@]
 */
BOOL WINAPI PSetupPreSelectDriver(HDEVINFO devinfo, LPCWSTR manufacturer, LPCWSTR model)
{
    FIXME("(%p, %s, %s): stub\n", devinfo, debugstr_w(manufacturer), debugstr_w(model));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupProcessPrinterAdded  [NTPRINT.@]
 */
BOOL WINAPI PSetupProcessPrinterAdded(HDEVINFO devinfo, LPCWSTR server, LPCWSTR printer_name,
        LPCWSTR driver_name, DWORD flags, void *reserved)
{
    FIXME("(%p, %s, %s, %s, %#lx, %p): stub\n", devinfo, debugstr_w(server),
          debugstr_w(printer_name), debugstr_w(driver_name), flags, reserved);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupSelectDeviceButtons  [NTPRINT.@]
 */
BOOL WINAPI PSetupSelectDeviceButtons(HDEVINFO devinfo, DWORD set_flags, DWORD clear_flags)
{
    FIXME("(%p, %#lx, %#lx): stub\n", devinfo, set_flags, clear_flags);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupSelectDriver  [NTPRINT.@]
 */
BOOL WINAPI PSetupSelectDriver(HDEVINFO devinfo)
{
    FIXME("(%p): stub\n", devinfo);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupSetCoreInboxDriverPath  [NTPRINT.@]
 */
HRESULT WINAPI PSetupSetCoreInboxDriverPath(HDEVINFO devinfo, LPCWSTR path)
{
    FIXME("(%p, %s): stub\n", devinfo, debugstr_w(path));
    if (!devinfo || !path)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  PSetupSetDriverPlatform  [NTPRINT.@]
 */
BOOL WINAPI PSetupSetDriverPlatform(HDEVINFO devinfo, DWORD platform, DWORD flags,
        void *arg4, LPCWSTR server, void *arg6)
{
    FIXME("(%p, %lu, %#lx, %p, %s, %p): stub\n", devinfo, platform, flags,
          arg4, debugstr_w(server), arg6);
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupSetSelectDevTitleAndInstructions  [NTPRINT.@]
 */
BOOL WINAPI PSetupSetSelectDevTitleAndInstructions(HDEVINFO devinfo, LPCWSTR title,
        LPCWSTR instructions, LPCWSTR list_label)
{
    FIXME("(%p, %s, %s, %s): stub\n", devinfo, debugstr_w(title),
          debugstr_w(instructions), debugstr_w(list_label));
    if (!devinfo || devinfo == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupShowBlockedDriverUI  [NTPRINT.@]
 */
BOOL WINAPI PSetupShowBlockedDriverUI(HWND hwnd, LPCWSTR driver_name, LPCWSTR reason, DWORD flags)
{
    FIXME("(%p, %s, %s, %#lx): stub\n", hwnd, debugstr_w(driver_name), debugstr_w(reason), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/*****************************************************
 *  PSetupWebPnpGenerateDownLevelInfForInboxDriver  [NTPRINT.@]
 */
HRESULT WINAPI PSetupWebPnpGenerateDownLevelInfForInboxDriver(LPCWSTR inf_path, LPCWSTR model,
        LPCWSTR dest_dir, DWORD platform, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%s, %s, %s, %lu, %p, %p, %p): stub\n", debugstr_w(inf_path), debugstr_w(model),
          debugstr_w(dest_dir), platform, arg5, arg6, arg7);
    if (!inf_path || !model || !dest_dir || !arg5)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

/*****************************************************
 *  ServerInstallW  [NTPRINT.@]
 */
void WINAPI ServerInstallW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int cmdshow)
{
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
}
