/*
 * Clean-room Win11 SetupAPI compatibility implementations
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winreg.h"
#include "winsvc.h"
#include "winnls.h"
#include "cfgmgr32.h"
#include "setupapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(setupapi);

typedef DWORD64 SP_LOG_TOKEN;

static DWORD g_log_token_tls = TLS_OUT_OF_INDEXES;
static DWORD g_setup_global_flags = 0;
static void *g_runonce_node_list = NULL;

static DWORD get_log_token_tls(void)
{
    if (g_log_token_tls == TLS_OUT_OF_INDEXES)
    {
        DWORD idx = TlsAlloc();
        if (idx != TLS_OUT_OF_INDEXES)
        {
            if (InterlockedCompareExchange((LONG *)&g_log_token_tls, (LONG)idx,
                    (LONG)TLS_OUT_OF_INDEXES) != (LONG)TLS_OUT_OF_INDEXES)
                TlsFree(idx);
        }
    }
    return g_log_token_tls;
}

/* Text log and event group APIs */

SP_LOG_TOKEN WINAPI SetupGetThreadLogToken(void)
{
    DWORD tls = get_log_token_tls();
    if (tls == TLS_OUT_OF_INDEXES) return 0;
    return (SP_LOG_TOKEN)(ULONG_PTR)TlsGetValue(tls);
}

void WINAPI SetupSetThreadLogToken(SP_LOG_TOKEN token)
{
    DWORD tls = get_log_token_tls();
    if (tls != TLS_OUT_OF_INDEXES)
        TlsSetValue(tls, (void *)(ULONG_PTR)token);
}

void WINAPIV SetupWriteTextLog(SP_LOG_TOKEN token, DWORD category, DWORD flags, const char *fmt, ...)
{
    TRACE("(%I64x, %#lx, %#lx, %s)\n", token, category, flags, debugstr_a(fmt));
}

void WINAPIV SetupWriteTextLogError(SP_LOG_TOKEN token, DWORD category, DWORD flags, DWORD error, const char *fmt, ...)
{
    TRACE("(%I64x, %#lx, %#lx, %lu, %s)\n", token, category, flags, error, debugstr_a(fmt));
}

void WINAPI SetupWriteTextLogInfLine(SP_LOG_TOKEN token, DWORD flags, HINF inf, PINFCONTEXT context)
{
    TRACE("(%I64x, %#lx, %p, %p)\n", token, flags, inf, context);
}

BOOL WINAPI SetupInstallLogCreateEventGroup(SP_LOG_TOKEN token, BYTE level, const GUID *activity_id, void *reserved)
{
    FIXME("(%I64x, %u, %s, %p) stub\n", token, level, debugstr_guid(activity_id), reserved);
    return TRUE;
}

BOOL WINAPI SetupInstallLogCloseEventGroup(SP_LOG_TOKEN token, DWORD flags)
{
    FIXME("(%I64x, %#lx) stub\n", token, flags);
    return TRUE;
}

BOOL WINAPI pSetupCreateTextLogSectionA(const char *title, DWORD flags, DWORD reserved, SP_LOG_TOKEN *token)
{
    FIXME("(%s, %#lx, %#lx, %p) stub\n", debugstr_a(title), flags, reserved, token);
    if (token) *token = 1;
    return TRUE;
}

BOOL WINAPI pSetupCreateTextLogSectionW(const WCHAR *title, DWORD flags, DWORD reserved, SP_LOG_TOKEN *token)
{
    FIXME("(%s, %#lx, %#lx, %p) stub\n", debugstr_w(title), flags, reserved, token);
    if (token) *token = 1;
    return TRUE;
}

BOOL WINAPI pSetupCloseTextLogSection(SP_LOG_TOKEN token, DWORD status)
{
    FIXME("(%I64x, %lu) stub\n", token, status);
    return TRUE;
}

BOOL WINAPIV pSetupWriteLogEntry(void *log_ctx, DWORD level, DWORD msg_id, const WCHAR *fmt, ...)
{
    TRACE("(%p, %#lx, %#lx, %s)\n", log_ctx, level, msg_id, debugstr_w(fmt));
    return FALSE;
}

void WINAPI pSetupWriteLogError(DWORD level, DWORD msg_id, DWORD error)
{
    TRACE("(%#lx, %#lx, %lu)\n", level, msg_id, error);
}

/* Driver store & PnP file helpers */

BOOL WINAPI DriverStoreEnumDriverPackageA(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    if (!callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI DriverStoreEnumDriverPackageW(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    if (!callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupEnumPublishedInfA(void *callback, void *context)
{
    return DriverStoreEnumDriverPackageA(callback, context);
}

BOOL WINAPI SetupEnumPublishedInfW(void *callback, void *context)
{
    return DriverStoreEnumDriverPackageW(callback, context);
}

BOOL WINAPI PnpEnumDrpFile(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    if (!callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI PnpIsFileAclIntact(const WCHAR *filename, BOOL *intact)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), intact);
    if (!filename || !intact)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *intact = TRUE;
    return TRUE;
}

BOOL WINAPI PnpIsFileContentIntact(const WCHAR *filename, BOOL *intact)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), intact);
    if (!filename || !intact)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *intact = TRUE;
    return TRUE;
}

BOOL WINAPI PnpIsFilePnpDriver(const WCHAR *filename, BOOL *is_driver)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), is_driver);
    if (!filename || !is_driver)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *is_driver = FALSE;
    return TRUE;
}

BOOL WINAPI PnpRepairWindowsProtectedDriver(const WCHAR *filename)
{
    FIXME("(%s) stub\n", debugstr_w(filename));
    if (!filename)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/* Disk space list APIs */

BOOL WINAPI SetupAddInstallSectionToDiskSpaceListW(HDSKSPC disk_space, HINF inf_handle,
        HINF layout_inf, PCWSTR section_name, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %p, %u) stub\n", disk_space, inf_handle, layout_inf,
          debugstr_w(section_name), reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupAddSectionToDiskSpaceListA(HDSKSPC disk_space, HINF inf_handle, HINF list_inf,
        PCSTR section_name, UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %u, %p, %u) stub\n", disk_space, inf_handle, list_inf,
          debugstr_a(section_name), operation, reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupAddSectionToDiskSpaceListW(HDSKSPC disk_space, HINF inf_handle, HINF list_inf,
        PCWSTR section_name, UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %u, %p, %u) stub\n", disk_space, inf_handle, list_inf,
          debugstr_w(section_name), operation, reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupAdjustDiskSpaceListA(HDSKSPC disk_space, LPCSTR drive_root, LONGLONG amount,
        PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %s, %I64d, %p, %u) stub\n", disk_space, debugstr_a(drive_root), amount, reserved1, reserved2);
    if (!disk_space || !drive_root)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupAdjustDiskSpaceListW(HDSKSPC disk_space, LPCWSTR drive_root, LONGLONG amount,
        PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %s, %I64d, %p, %u) stub\n", disk_space, debugstr_w(drive_root), amount, reserved1, reserved2);
    if (!disk_space || !drive_root)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveFromDiskSpaceListA(HDSKSPC disk_space, PCSTR target_filespec,
        UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %s, %u, %p, %u) stub\n", disk_space, debugstr_a(target_filespec), operation, reserved1, reserved2);
    if (!disk_space || !target_filespec)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveFromDiskSpaceListW(HDSKSPC disk_space, PCWSTR target_filespec,
        UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %s, %u, %p, %u) stub\n", disk_space, debugstr_w(target_filespec), operation, reserved1, reserved2);
    if (!disk_space || !target_filespec)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveInstallSectionFromDiskSpaceListA(HDSKSPC disk_space, HINF inf_handle,
        HINF layout_inf, PCSTR section_name, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %p, %u) stub\n", disk_space, inf_handle, layout_inf,
          debugstr_a(section_name), reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveInstallSectionFromDiskSpaceListW(HDSKSPC disk_space, HINF inf_handle,
        HINF layout_inf, PCWSTR section_name, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %p, %u) stub\n", disk_space, inf_handle, layout_inf,
          debugstr_w(section_name), reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveSectionFromDiskSpaceListA(HDSKSPC disk_space, HINF inf_handle,
        HINF list_inf, PCSTR section_name, UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %u, %p, %u) stub\n", disk_space, inf_handle, list_inf,
          debugstr_a(section_name), operation, reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupRemoveSectionFromDiskSpaceListW(HDSKSPC disk_space, HINF inf_handle,
        HINF list_inf, PCWSTR section_name, UINT operation, PVOID reserved1, UINT reserved2)
{
    FIXME("(%p, %p, %p, %s, %u, %p, %u) stub\n", disk_space, inf_handle, list_inf,
          debugstr_w(section_name), operation, reserved1, reserved2);
    if (!disk_space || !inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/* Source list, backup, file log, INF, and UI helpers */

BOOL WINAPI ExtensionPropSheetPageProc(void *prop_sheet_request, void *add_prop_sheet_page, LPARAM lparam)
{
    FIXME("(%p, %p, %Ix) stub\n", prop_sheet_request, add_prop_sheet_page, lparam);
    return FALSE;
}

UINT WINAPI SetupBackupErrorA(HWND hwnd_parent, PCSTR dialog_title, PCSTR source_file,
        PCSTR target_file, UINT win32_error, DWORD style)
{
    FIXME("(%p, %s, %s, %s, %u, %#lx) stub\n", hwnd_parent, debugstr_a(dialog_title),
          debugstr_a(source_file), debugstr_a(target_file), win32_error, style);
    return DPROMPT_CANCEL;
}

UINT WINAPI SetupBackupErrorW(HWND hwnd_parent, PCWSTR dialog_title, PCWSTR source_file,
        PCWSTR target_file, UINT win32_error, DWORD style)
{
    FIXME("(%p, %s, %s, %s, %u, %#lx) stub\n", hwnd_parent, debugstr_w(dialog_title),
          debugstr_w(source_file), debugstr_w(target_file), win32_error, style);
    return DPROMPT_CANCEL;
}

BOOL WINAPI SetupCancelTemporarySourceList(void)
{
    FIXME("() stub\n");
    return TRUE;
}

BOOL WINAPI SetupConfigureWmiFromInfSectionA(HINF inf_handle, PCSTR section_name, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", inf_handle, debugstr_a(section_name), flags);
    if (!inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupConfigureWmiFromInfSectionW(HINF inf_handle, PCWSTR section_name, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", inf_handle, debugstr_w(section_name), flags);
    if (!inf_handle || !section_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupFreeSourceListA(PCSTR **list, UINT count)
{
    UINT i;
    TRACE("(%p, %u)\n", list, count);
    if (!list) return FALSE;
    if (*list)
    {
        for (i = 0; i < count; i++)
            HeapFree(GetProcessHeap(), 0, (void *)(*list)[i]);
        HeapFree(GetProcessHeap(), 0, *list);
        *list = NULL;
    }
    return TRUE;
}

BOOL WINAPI SetupFreeSourceListW(PCWSTR **list, UINT count)
{
    UINT i;
    TRACE("(%p, %u)\n", list, count);
    if (!list) return FALSE;
    if (*list)
    {
        for (i = 0; i < count; i++)
            HeapFree(GetProcessHeap(), 0, (void *)(*list)[i]);
        HeapFree(GetProcessHeap(), 0, *list);
        *list = NULL;
    }
    return TRUE;
}

BOOL WINAPI SetupQuerySourceListA(DWORD flags, PCSTR **list, PUINT count)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, list, count);
    if (!list || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *list = NULL;
    *count = 0;
    return TRUE;
}

BOOL WINAPI SetupQuerySourceListW(DWORD flags, PCWSTR **list, PUINT count)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, list, count);
    if (!list || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *list = NULL;
    *count = 0;
    return TRUE;
}

BOOL WINAPI SetupRemoveFromSourceListA(DWORD flags, PCSTR source)
{
    FIXME("(%#lx, %s) stub\n", flags, debugstr_a(source));
    return TRUE;
}

BOOL WINAPI SetupRemoveFromSourceListW(DWORD flags, PCWSTR source)
{
    FIXME("(%#lx, %s) stub\n", flags, debugstr_w(source));
    return TRUE;
}

BOOL WINAPI SetupGetBackupInformationA(HSPFILEQ queue_handle, PSP_BACKUP_QUEUE_PARAMS_A backup_params)
{
    FIXME("(%p, %p) stub\n", queue_handle, backup_params);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupGetBackupInformationW(HSPFILEQ queue_handle, PSP_BACKUP_QUEUE_PARAMS_W backup_params)
{
    FIXME("(%p, %p) stub\n", queue_handle, backup_params);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupPrepareQueueForRestoreA(HSPFILEQ queue_handle, PCSTR backup_path, DWORD restore_flags)
{
    FIXME("(%p, %s, %#lx) stub\n", queue_handle, debugstr_a(backup_path), restore_flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupPrepareQueueForRestoreW(HSPFILEQ queue_handle, PCWSTR backup_path, DWORD restore_flags)
{
    FIXME("(%p, %s, %#lx) stub\n", queue_handle, debugstr_w(backup_path), restore_flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupGetInfDriverStoreLocationA(PCSTR filename, PSP_ALTPLATFORM_INFO alt_platform,
        PCSTR locale_name, PSTR return_buf, DWORD return_buf_size, PDWORD required_size)
{
    FIXME("(%s, %p, %s, %p, %lu, %p) stub\n", debugstr_a(filename), alt_platform,
          debugstr_a(locale_name), return_buf, return_buf_size, required_size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupGetInfPublishedNameA(PCSTR driver_store_loc, PSTR return_buf,
        DWORD return_buf_size, PDWORD required_size)
{
    FIXME("(%s, %p, %lu, %p) stub\n", debugstr_a(driver_store_loc), return_buf, return_buf_size, required_size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetupGetInfPublishedNameW(PCWSTR driver_store_loc, PWSTR return_buf,
        DWORD return_buf_size, PDWORD required_size)
{
    FIXME("(%s, %p, %lu, %p) stub\n", debugstr_w(driver_store_loc), return_buf, return_buf_size, required_size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetupGetInfSections(HINF inf_handle, WCHAR *buffer, UINT size, UINT *required)
{
    FIXME("(%p, %p, %u, %p) stub\n", inf_handle, buffer, size, required);
    if (required) *required = 1;
    if (buffer && size > 0) buffer[0] = 0;
    return TRUE;
}

BOOL WINAPI SetupGetSourceFileSizeA(HINF inf_handle, PINFCONTEXT inf_context, PCSTR filename,
        PCSTR section, PDWORD file_size, UINT rounding_factor)
{
    FIXME("(%p, %p, %s, %s, %p, %u) stub\n", inf_handle, inf_context, debugstr_a(filename),
          debugstr_a(section), file_size, rounding_factor);
    if (!file_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *file_size = 0;
    return TRUE;
}

BOOL WINAPI SetupGetSourceFileSizeW(HINF inf_handle, PINFCONTEXT inf_context, PCWSTR filename,
        PCWSTR section, PDWORD file_size, UINT rounding_factor)
{
    FIXME("(%p, %p, %s, %s, %p, %u) stub\n", inf_handle, inf_context, debugstr_w(filename),
          debugstr_w(section), file_size, rounding_factor);
    if (!file_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *file_size = 0;
    return TRUE;
}

BOOL WINAPI SetupInstallServicesFromInfSectionExA(HINF inf_handle, PCSTR section_name, DWORD flags,
        HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data, PVOID reserved1, PVOID reserved2)
{
    TRACE("(%p, %s, %#lx, %p, %p, %p, %p)\n", inf_handle, debugstr_a(section_name), flags,
          dev_info_set, dev_info_data, reserved1, reserved2);
    return SetupInstallServicesFromInfSectionA(inf_handle, section_name, flags);
}

BOOL WINAPI SetupInstallServicesFromInfSectionExW(HINF inf_handle, PCWSTR section_name, DWORD flags,
        HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data, PVOID reserved1, PVOID reserved2)
{
    TRACE("(%p, %s, %#lx, %p, %p, %p, %p)\n", inf_handle, debugstr_w(section_name), flags,
          dev_info_set, dev_info_data, reserved1, reserved2);
    return SetupInstallServicesFromInfSectionW(inf_handle, section_name, flags);
}

BOOL WINAPI SetupQueryFileLogA(HSPFILELOG file_log_handle, PCSTR log_section_name, PCSTR target_filename,
        SetupFileLogInfo desired_info, PSTR data_out, DWORD return_buf_size, PDWORD required_size)
{
    FIXME("(%p, %s, %s, %d, %p, %lu, %p) stub\n", file_log_handle, debugstr_a(log_section_name),
          debugstr_a(target_filename), desired_info, data_out, return_buf_size, required_size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetupQueryFileLogW(HSPFILELOG file_log_handle, PCWSTR log_section_name, PCWSTR target_filename,
        SetupFileLogInfo desired_info, PWSTR data_out, DWORD return_buf_size, PDWORD required_size)
{
    FIXME("(%p, %s, %s, %d, %p, %lu, %p) stub\n", file_log_handle, debugstr_w(log_section_name),
          debugstr_w(target_filename), desired_info, data_out, return_buf_size, required_size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetupRemoveFileLogEntryA(HSPFILELOG file_log_handle, PCSTR log_section_name, PCSTR target_filename)
{
    FIXME("(%p, %s, %s) stub\n", file_log_handle, debugstr_a(log_section_name), debugstr_a(target_filename));
    return TRUE;
}

BOOL WINAPI SetupRemoveFileLogEntryW(HSPFILELOG file_log_handle, PCWSTR log_section_name, PCWSTR target_filename)
{
    FIXME("(%p, %s, %s) stub\n", file_log_handle, debugstr_w(log_section_name), debugstr_w(target_filename));
    return TRUE;
}

BOOL WINAPI SetupSetDirectoryIdExA(HINF inf_handle, DWORD id, PCSTR directory,
        DWORD flags, DWORD reserved1, PVOID reserved2)
{
    TRACE("(%p, %lu, %s, %#lx, %#lx, %p)\n", inf_handle, id, debugstr_a(directory), flags, reserved1, reserved2);
    return SetupSetDirectoryIdA(inf_handle, id, directory);
}

BOOL WINAPI SetupSetDirectoryIdExW(HINF inf_handle, DWORD id, PCWSTR directory,
        DWORD flags, DWORD reserved1, PVOID reserved2)
{
    TRACE("(%p, %lu, %s, %#lx, %#lx, %p)\n", inf_handle, id, debugstr_w(directory), flags, reserved1, reserved2);
    return SetupSetDirectoryIdW(inf_handle, id, directory);
}

BOOL WINAPI SetupSetPlatformPathOverrideA(PCSTR override_path)
{
    FIXME("(%s) stub\n", debugstr_a(override_path));
    return TRUE;
}

BOOL WINAPI SetupSetPlatformPathOverrideW(PCWSTR override_path)
{
    FIXME("(%s) stub\n", debugstr_w(override_path));
    return TRUE;
}

BOOL WINAPI SetupUninstallNewlyCopiedInfs(HSPFILEQ file_queue, DWORD flags, PVOID reserved)
{
    FIXME("(%p, %#lx, %p) stub\n", file_queue, flags, reserved);
    return TRUE;
}

BOOL WINAPI SetupVerifyInfFileA(PCSTR inf_name, PSP_ALTPLATFORM_INFO alt_platform,
        PSP_INF_SIGNER_INFO_A signer_info)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_a(inf_name), alt_platform, signer_info);
    if (!inf_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupVerifyInfFileW(PCWSTR inf_name, PSP_ALTPLATFORM_INFO alt_platform,
        PSP_INF_SIGNER_INFO_W signer_info)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(inf_name), alt_platform, signer_info);
    if (!inf_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI VerifyCatalogFile(const WCHAR *catalog_full_path)
{
    FIXME("(%s) stub\n", debugstr_w(catalog_full_path));
    if (!catalog_full_path) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/* SetupDi APIs */

BOOL WINAPI SetupDiApplyPowerScheme(void)
{
    FIXME("() stub\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SetupDiAskForOEMDisk(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p) stub\n", dev_info_set, dev_info_data);
    SetLastError(ERROR_CANCELLED);
    return FALSE;
}

BOOL WINAPI SetupDiCancelDriverInfoSearch(HDEVINFO dev_info_set)
{
    FIXME("(%p) stub\n", dev_info_set);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiChangeState(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p) stub\n", dev_info_set, dev_info_data);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE || !dev_info_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiGetActualModelsSectionA(PINFCONTEXT context, PSP_ALTPLATFORM_INFO alt_platform,
        PSTR decorated_models, DWORD decorated_models_size, PDWORD required_size, PVOID reserved)
{
    DWORD len = 0;
    FIXME("(%p, %p, %p, %lu, %p, %p) stub\n", context, alt_platform, decorated_models,
          decorated_models_size, required_size, reserved);
    if (!context)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!SetupGetStringFieldA(context, 1, decorated_models, decorated_models_size, &len))
    {
        if (required_size) *required_size = len;
        return FALSE;
    }
    if (required_size) *required_size = len;
    return TRUE;
}

BOOL WINAPI SetupDiGetActualModelsSectionW(PINFCONTEXT context, PSP_ALTPLATFORM_INFO alt_platform,
        PWSTR decorated_models, DWORD decorated_models_size, PDWORD required_size, PVOID reserved)
{
    DWORD len = 0;
    FIXME("(%p, %p, %p, %lu, %p, %p) stub\n", context, alt_platform, decorated_models,
          decorated_models_size, required_size, reserved);
    if (!context)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!SetupGetStringFieldW(context, 1, decorated_models, decorated_models_size, &len))
    {
        if (required_size) *required_size = len;
        return FALSE;
    }
    if (required_size) *required_size = len;
    return TRUE;
}

BOOL WINAPI SetupDiGetClassDevPropertySheetsA(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        LPPROPSHEETHEADERA prop_sheet_header, DWORD prop_sheet_header_page_list_size,
        PDWORD required_size, DWORD prop_sheet_type)
{
    FIXME("(%p, %p, %p, %lu, %p, %#lx) stub\n", dev_info_set, dev_info_data, prop_sheet_header,
          prop_sheet_header_page_list_size, required_size, prop_sheet_type);
    if (required_size) *required_size = 0;
    return TRUE;
}

BOOL WINAPI SetupDiGetClassDevPropertySheetsW(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        LPPROPSHEETHEADERW prop_sheet_header, DWORD prop_sheet_header_page_list_size,
        PDWORD required_size, DWORD prop_sheet_type)
{
    FIXME("(%p, %p, %p, %lu, %p, %#lx) stub\n", dev_info_set, dev_info_data, prop_sheet_header,
          prop_sheet_header_page_list_size, required_size, prop_sheet_type);
    if (required_size) *required_size = 0;
    return TRUE;
}

BOOL WINAPI SetupDiGetClassImageListExA(PSP_CLASSIMAGELIST_DATA image_list_data,
        PCSTR machine_name, PVOID reserved)
{
    TRACE("(%p, %s, %p)\n", image_list_data, debugstr_a(machine_name), reserved);
    if (machine_name && *machine_name)
    {
        SetLastError(ERROR_INVALID_MACHINENAME);
        return FALSE;
    }
    return SetupDiGetClassImageList(image_list_data);
}

BOOL WINAPI SetupDiGetClassImageListExW(PSP_CLASSIMAGELIST_DATA image_list_data,
        PCWSTR machine_name, PVOID reserved)
{
    TRACE("(%p, %s, %p)\n", image_list_data, debugstr_w(machine_name), reserved);
    if (machine_name && *machine_name)
    {
        SetLastError(ERROR_INVALID_MACHINENAME);
        return FALSE;
    }
    return SetupDiGetClassImageList(image_list_data);
}

HPROPSHEETPAGE WINAPI SetupDiGetWizardPage(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_INSTALLWIZARD_DATA install_wizard_data, DWORD page_type, DWORD flags)
{
    FIXME("(%p, %p, %p, %lu, %#lx) stub\n", dev_info_set, dev_info_data, install_wizard_data, page_type, flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI SetupDiInstallClassExA(HWND hwnd_parent, PCSTR inf_filename, DWORD flags,
        HSPFILEQ file_queue, const GUID *interface_class_guid, PVOID reserved1, PVOID reserved2)
{
    TRACE("(%p, %s, %#lx, %p, %s, %p, %p)\n", hwnd_parent, debugstr_a(inf_filename), flags,
          file_queue, debugstr_guid(interface_class_guid), reserved1, reserved2);
    return SetupDiInstallClassA(hwnd_parent, inf_filename, flags, file_queue);
}

BOOL WINAPI SetupDiInstallClassExW(HWND hwnd_parent, PCWSTR inf_filename, DWORD flags,
        HSPFILEQ file_queue, const GUID *interface_class_guid, PVOID reserved1, PVOID reserved2)
{
    TRACE("(%p, %s, %#lx, %p, %s, %p, %p)\n", hwnd_parent, debugstr_w(inf_filename), flags,
          file_queue, debugstr_guid(interface_class_guid), reserved1, reserved2);
    return SetupDiInstallClassW(hwnd_parent, inf_filename, flags, file_queue);
}

BOOL WINAPI SetupDiLoadDeviceIcon(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        UINT cx_icon, UINT cy_icon, DWORD flags, HICON *icon)
{
    FIXME("(%p, %p, %u, %u, %#lx, %p) stub\n", dev_info_set, dev_info_data, cx_icon, cy_icon, flags, icon);
    if (!dev_info_set || !dev_info_data || !icon)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return SetupDiLoadClassIcon(&dev_info_data->ClassGuid, icon, NULL);
}

BOOL WINAPI SetupDiMoveDuplicateDevice(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p) stub\n", dev_info_set, dev_info_data);
    if (!dev_info_set || !dev_info_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiReportAdditionalSoftwareRequested(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", dev_info_set, dev_info_data, flags);
    return FALSE;
}

BOOL WINAPI SetupDiReportDeviceInstallError(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD error, const WCHAR *inf_name, const WCHAR *section_name, DWORD flags)
{
    TRACE("(%p, %p, %lu, %s, %s, %#lx)\n", dev_info_set, dev_info_data, error,
          debugstr_w(inf_name), debugstr_w(section_name), flags);
    return FALSE;
}

BOOL WINAPI SetupDiReportDriverNotFoundError(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", dev_info_set, dev_info_data, flags);
    return FALSE;
}

BOOL WINAPI SetupDiReportDriverPackageImportationError(const WCHAR *inf_path, DWORD error, DWORD flags)
{
    TRACE("(%s, %lu, %#lx)\n", debugstr_w(inf_path), error, flags);
    return FALSE;
}

BOOL WINAPI SetupDiReportGenericDriverInstalled(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", dev_info_set, dev_info_data, flags);
    return FALSE;
}

BOOL WINAPI SetupDiReportPnPDeviceProblem(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD problem_code, DWORD flags)
{
    TRACE("(%p, %p, %lu, %#lx)\n", dev_info_set, dev_info_data, problem_code, flags);
    return FALSE;
}

BOOL WINAPI SetupDiRestartDevices(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p) stub\n", dev_info_set, dev_info_data);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE || !dev_info_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiSelectOEMDrv(HWND hwnd_parent, HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p, %p) stub\n", hwnd_parent, dev_info_set, dev_info_data);
    SetLastError(ERROR_CANCELLED);
    return FALSE;
}

BOOL WINAPI SetupDiSetDeviceInterfaceDefault(HDEVINFO dev_info_set, PSP_DEVICE_INTERFACE_DATA iface_data,
        DWORD flags, PVOID reserved)
{
    FIXME("(%p, %p, %#lx, %p) stub\n", dev_info_set, iface_data, flags, reserved);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE || !iface_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiSetSelectedDriverA(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_DRVINFO_DATA_A drv_info_data)
{
    FIXME("(%p, %p, %p) stub\n", dev_info_set, dev_info_data, drv_info_data);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiSetSelectedDriverW(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_DRVINFO_DATA_W drv_info_data)
{
    FIXME("(%p, %p, %p) stub\n", dev_info_set, dev_info_data, drv_info_data);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetupDiUnremoveDevice(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data)
{
    FIXME("(%p, %p) stub\n", dev_info_set, dev_info_data);
    if (!dev_info_set || dev_info_set == INVALID_HANDLE_VALUE || !dev_info_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/* StringTableEnum */

BOOL WINAPI StringTableEnum(void *table, void *extra_data_buf, DWORD extra_data_size,
        void *callback, LPARAM lparam)
{
    FIXME("(%p, %p, %lu, %p, %Ix) stub\n", table, extra_data_buf, extra_data_size, callback, lparam);
    if (!table || !callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/* pSetup* internal/undocumented SetupAPI helpers */

BOOL WINAPI pGetDriverPackageHash(const WCHAR *inf_path, WCHAR *hash_buf)
{
    FIXME("(%s, %p) stub\n", debugstr_w(inf_path), hash_buf);
    if (!inf_path || !hash_buf)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

void *WINAPI pSetupAccessRunOnceNodeList(void)
{
    TRACE("()\n");
    return g_runonce_node_list;
}

void WINAPI pSetupDestroyRunOnceNodeList(void)
{
    TRACE("()\n");
    g_runonce_node_list = NULL;
}

INT WINAPI pSetupAddMiniIconToList(HBITMAP image, HBITMAP mask)
{
    FIXME("(%p, %p) stub\n", image, mask);
    return -1;
}

DWORD WINAPI pSetupAddTagToGroupOrderListEntry(const WCHAR *group, DWORD tag, BOOL append)
{
    FIXME("(%s, %lu, %d) stub\n", debugstr_w(group), tag, append);
    return ERROR_SUCCESS;
}

BOOL WINAPI pSetupAppendPath(WCHAR *target, const WCHAR *suffix, DWORD *required_size)
{
    size_t len1, len2;
    TRACE("(%s, %s, %p)\n", debugstr_w(target), debugstr_w(suffix), required_size);
    if (!target || !suffix)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    len1 = lstrlenW(target);
    len2 = lstrlenW(suffix);
    if (required_size) *required_size = (DWORD)(len1 + len2 + 2);
    return TRUE;
}

DWORD WINAPI pSetupCaptureAndConvertAnsiArg(const char *src, WCHAR **dst)
{
    int len;
    WCHAR *out;
    TRACE("(%s, %p)\n", debugstr_a(src), dst);
    if (!dst) return ERROR_INVALID_PARAMETER;
    *dst = NULL;
    if (!src) return ERROR_INVALID_PARAMETER;
    len = MultiByteToWideChar(CP_ACP, 0, src, -1, NULL, 0);
    if (len <= 0) return GetLastError();
    out = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (!out) return ERROR_NOT_ENOUGH_MEMORY;
    MultiByteToWideChar(CP_ACP, 0, src, -1, out, len);
    *dst = out;
    return ERROR_SUCCESS;
}

void WINAPI pSetupCenterWindowRelativeToParent(HWND hwnd)
{
    HWND parent;
    RECT rc, prc;
    TRACE("(%p)\n", hwnd);
    if (!hwnd) return;
    parent = GetParent(hwnd);
    if (!parent) parent = GetDesktopWindow();
    if (GetWindowRect(hwnd, &rc) && GetWindowRect(parent, &prc))
    {
        int x = prc.left + ((prc.right - prc.left) - (rc.right - rc.left)) / 2;
        int y = prc.top + ((prc.bottom - prc.top) - (rc.bottom - rc.top)) / 2;
        SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

BOOL WINAPI pSetupDiBuildInfoDataFromStrongName(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        const WCHAR *strong_name, DWORD flags)
{
    FIXME("(%p, %p, %s, %#lx) stub\n", dev_info_set, dev_info_data, debugstr_w(strong_name), flags);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI pSetupDiCrimsonLogDeviceInstall(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        const WCHAR *inf_name, const WCHAR *section, DWORD status, DWORD flags, void *reserved)
{
    TRACE("(%p, %p, %s, %s, %lu, %#lx, %p)\n", dev_info_set, dev_info_data,
          debugstr_w(inf_name), debugstr_w(section), status, flags, reserved);
    return TRUE;
}

BOOL WINAPI pSetupDiEnumSelectedDrivers(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        DWORD driver_type, DWORD index, PSP_DRVINFO_DATA_W drv_info_data)
{
    FIXME("(%p, %p, %lu, %lu, %p) stub\n", dev_info_set, dev_info_data, driver_type, index, drv_info_data);
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

BOOL WINAPI pSetupDiGetDriverInfoExtensionId(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_DRVINFO_DATA_W drv_info_data, GUID *extension_id)
{
    FIXME("(%p, %p, %p, %p) stub\n", dev_info_set, dev_info_data, drv_info_data, extension_id);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI pSetupDiGetStrongNameForDriverNode(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_DRVINFO_DATA_W drv_info_data, WCHAR *buf, DWORD buf_len, DWORD *required)
{
    FIXME("(%p, %p, %p, %p, %lu, %p) stub\n", dev_info_set, dev_info_data, drv_info_data, buf, buf_len, required);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI pSetupDiInvalidateHelperModules(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", dev_info_set, dev_info_data, flags);
    return TRUE;
}

BOOL WINAPI pSetupDoLastKnownGoodBackup(const WCHAR *filename, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(filename), flags);
    return TRUE;
}

BOOL WINAPI pSetupDoesUserHavePrivilege(const WCHAR *privilege_name)
{
    FIXME("(%s) stub\n", debugstr_w(privilege_name));
    return TRUE;
}

BOOL WINAPI pSetupEnablePrivilege(const WCHAR *privilege_name, BOOL enable)
{
    HANDLE token;
    TOKEN_PRIVILEGES tp;
    BOOL ret = FALSE;
    TRACE("(%s, %d)\n", debugstr_w(privilege_name), enable);
    if (!privilege_name) return FALSE;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        return FALSE;
    if (LookupPrivilegeValueW(NULL, privilege_name, &tp.Privileges[0].Luid))
    {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = enable ? SE_PRIVILEGE_ENABLED : 0;
        ret = AdjustTokenPrivileges(token, FALSE, &tp, 0, NULL, NULL) && GetLastError() == ERROR_SUCCESS;
    }
    CloseHandle(token);
    return ret;
}

BYTE WINAPI pSetupGetCurrentDriverSigningPolicy(BOOL non_interactive)
{
    TRACE("(%d)\n", non_interactive);
    return 0; /* DRIVERSIGN_NONE */
}

BOOL WINAPI pSetupGetDriverDate(HINF inf_handle, const WCHAR *section, FILETIME *driver_date)
{
    FIXME("(%p, %s, %p) stub\n", inf_handle, debugstr_w(section), driver_date);
    if (!driver_date) return FALSE;
    memset(driver_date, 0, sizeof(*driver_date));
    return FALSE;
}

BOOL WINAPI pSetupGetDriverVersion(HINF inf_handle, const WCHAR *section, DWORDLONG *driver_version)
{
    FIXME("(%p, %s, %p) stub\n", inf_handle, debugstr_w(section), driver_version);
    if (!driver_version) return FALSE;
    *driver_version = 0;
    return FALSE;
}

BOOL WINAPI pSetupGetIndirectStringsFromDriverInfo(HDEVINFO dev_info_set, PSP_DEVINFO_DATA dev_info_data,
        PSP_DRVINFO_DATA_W drv_info_data, WCHAR *buf1, DWORD len1, WCHAR *buf2, DWORD len2)
{
    FIXME("(%p, %p, %p, %p, %lu, %p, %lu) stub\n", dev_info_set, dev_info_data, drv_info_data,
          buf1, len1, buf2, len2);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI pSetupGetRealSystemTime(SYSTEMTIME *st)
{
    TRACE("(%p)\n", st);
    if (!st) return FALSE;
    GetSystemTime(st);
    return TRUE;
}

const WCHAR *WINAPI pSetupGetSourceInfFilename(HINF inf_handle)
{
    FIXME("(%p) stub\n", inf_handle);
    return NULL;
}

BOOL WINAPI pSetupGetUniqueServiceName(SC_HANDLE scm, const WCHAR *base_name, WCHAR *out_name, DWORD out_len)
{
    FIXME("(%p, %s, %p, %lu) stub\n", scm, debugstr_w(base_name), out_name, out_len);
    if (!base_name || !out_name || !out_len)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    lstrcpynW(out_name, base_name, out_len);
    return TRUE;
}

DWORD WINAPI pSetupHandleFailedVerification(HWND hwnd, DWORD policy, const WCHAR *file, const WCHAR *catalog,
        DWORD error, DWORD flags, const WCHAR *device_desc, const WCHAR *driver_desc, void *p9, void *p10)
{
    TRACE("(%p, %lu, %s, %s, %lu, %#lx)\n", hwnd, policy, debugstr_w(file), debugstr_w(catalog), error, flags);
    return ERROR_SUCCESS;
}

BOOL WINAPI pSetupInfGetDigitalSignatureInfo(HINF inf_handle, const WCHAR *inf_path,
        const WCHAR *catalog_path, WCHAR *signer_buf, DWORD *signer_len)
{
    FIXME("(%p, %s, %s, %p, %p) stub\n", inf_handle, debugstr_w(inf_path), debugstr_w(catalog_path),
          signer_buf, signer_len);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI pSetupInfIsInbox(const WCHAR *inf_path, BOOL *is_inbox)
{
    FIXME("(%s, %p) stub\n", debugstr_w(inf_path), is_inbox);
    if (!inf_path || !is_inbox)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *is_inbox = FALSE;
    return TRUE;
}

BOOL WINAPI pSetupInfSetDigitalSignatureInfo(HINF inf_handle, const WCHAR *catalog_path, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", inf_handle, debugstr_w(catalog_path), flags);
    return TRUE;
}

BOOL WINAPI pSetupIsBiDiLocalizedSystemEx(LANGID *lang_id)
{
    TRACE("(%p)\n", lang_id);
    if (lang_id) *lang_id = GetUserDefaultUILanguage();
    return FALSE;
}

BOOL WINAPI pSetupIsLocalSystem(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI pSetupIsUserTrustedInstaller(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI pSetupLoadIndirectString(const WCHAR *source, WCHAR *out_buf, UINT out_len, void **reserved)
{
    FIXME("(%s, %p, %u, %p) stub\n", debugstr_w(source), out_buf, out_len, reserved);
    if (!source || !out_buf || !out_len) return E_INVALIDARG;
    lstrcpynW(out_buf, source, out_len);
    return S_OK;
}

void WINAPI pSetupModifyGlobalFlags(DWORD mask, DWORD values)
{
    TRACE("(%#lx, %#lx)\n", mask, values);
    g_setup_global_flags = (g_setup_global_flags & ~mask) | (values & mask);
}

DWORD WINAPI pSetupOpenAndMapFileForRead(const WCHAR *filename, DWORD *file_size,
        HANDLE *file_handle, HANDLE *mapping_handle, void **base_address)
{
    HANDLE hf, hm;
    void *base;
    DWORD size;
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(filename), file_size, file_handle, mapping_handle, base_address);
    if (!filename || !file_size || !file_handle || !mapping_handle || !base_address)
        return ERROR_INVALID_PARAMETER;
    hf = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return GetLastError();
    size = GetFileSize(hf, NULL);
    if (size == INVALID_FILE_SIZE)
    {
        DWORD err = GetLastError();
        CloseHandle(hf);
        return err;
    }
    hm = CreateFileMappingW(hf, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hm)
    {
        DWORD err = GetLastError();
        CloseHandle(hf);
        return err;
    }
    base = MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 0);
    if (!base)
    {
        DWORD err = GetLastError();
        CloseHandle(hm);
        CloseHandle(hf);
        return err;
    }
    *file_size = size;
    *file_handle = hf;
    *mapping_handle = hm;
    *base_address = base;
    return ERROR_SUCCESS;
}

BOOL WINAPI pSetupUnmapAndCloseFile(HANDLE file_handle, HANDLE mapping_handle, void *base_address)
{
    BOOL ok = TRUE;
    TRACE("(%p, %p, %p)\n", file_handle, mapping_handle, base_address);
    if (base_address) ok &= UnmapViewOfFile(base_address);
    if (mapping_handle) ok &= CloseHandle(mapping_handle);
    if (file_handle && file_handle != INVALID_HANDLE_VALUE) ok &= CloseHandle(file_handle);
    return ok;
}

void WINAPI pSetupOutOfMemory(HWND owner)
{
    FIXME("(%p) stub\n", owner);
}

DWORD WINAPI pSetupQueryMultiSzValueToArray(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        WCHAR ***array, DWORD *count, BOOL fail_if_missing)
{
    FIXME("(%p, %s, %s, %p, %p, %d) stub\n", root, debugstr_w(subkey), debugstr_w(value_name),
          array, count, fail_if_missing);
    if (array) *array = NULL;
    if (count) *count = 0;
    return fail_if_missing ? ERROR_FILE_NOT_FOUND : ERROR_SUCCESS;
}

DWORD WINAPI pSetupSetArrayToMultiSzValue(HKEY root, const WCHAR *subkey, const WCHAR *value_name,
        const WCHAR **array, DWORD count)
{
    FIXME("(%p, %s, %s, %p, %lu) stub\n", root, debugstr_w(subkey), debugstr_w(value_name), array, count);
    return ERROR_SUCCESS;
}

DWORD WINAPI pSetupRegistryDelnode(HKEY root, const WCHAR *subkey)
{
    TRACE("(%p, %s)\n", root, debugstr_w(subkey));
    if (!subkey) return ERROR_INVALID_PARAMETER;
    return RegDeleteTreeW(root, subkey);
}

DWORD WINAPI pSetupRetrieveServiceConfig(SC_HANDLE service, QUERY_SERVICE_CONFIGW **config)
{
    DWORD needed = 0;
    QUERY_SERVICE_CONFIGW *buf;
    TRACE("(%p, %p)\n", service, config);
    if (!service || !config) return ERROR_INVALID_PARAMETER;
    *config = NULL;
    QueryServiceConfigW(service, NULL, 0, &needed);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return GetLastError();
    buf = HeapAlloc(GetProcessHeap(), 0, needed);
    if (!buf) return ERROR_NOT_ENOUGH_MEMORY;
    if (!QueryServiceConfigW(service, buf, needed, &needed))
    {
        DWORD err = GetLastError();
        HeapFree(GetProcessHeap(), 0, buf);
        return err;
    }
    *config = buf;
    return ERROR_SUCCESS;
}

BOOL WINAPI pSetupScanFileQueue(HSPFILEQ handle, DWORD flags, HWND window, PSP_FILE_CALLBACK_W callback,
        void *context, DWORD *result, DWORD p7, void *p8, void *p9)
{
    TRACE("(%p, %#lx, %p, %p, %p, %p)\n", handle, flags, window, callback, context, result);
    return SetupScanFileQueueW(handle, flags, window, callback, context, result);
}

BOOL WINAPI pSetupShouldDeviceBeExcluded(const WCHAR *device_id, const WCHAR *compat_ids, void *reserved)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(device_id), debugstr_w(compat_ids), reserved);
    return FALSE;
}

DWORD WINAPI pSetupUninstallCatalog(const WCHAR *catalog_name)
{
    FIXME("(%s) stub\n", debugstr_w(catalog_name));
    if (!catalog_name) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

BOOL WINAPI pSetupVerifyQueuedCatalogs(HSPFILEQ queue_handle)
{
    FIXME("(%p) stub\n", queue_handle);
    return TRUE;
}
