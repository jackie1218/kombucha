/*
 * Windows Recovery Environment Agent (reagent.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(reagent);

#define WINRE_MAX_SETTINGS 16

typedef struct _WINRE_SETTING_VALUE
{
    DWORD data[151]; /* 604 bytes */
} WINRE_SETTING_VALUE;

C_ASSERT(sizeof(WINRE_SETTING_VALUE) == 604);

struct winre_setting_slot
{
    BOOL in_use;
    DWORD setting_id;
    WINRE_SETTING_VALUE value;
};

static CRITICAL_SECTION winre_cs;
static CRITICAL_SECTION_DEBUG winre_cs_debug =
{
    0, 0, &winre_cs,
    { &winre_cs_debug.ProcessLocksList, &winre_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": winre_cs") }
};
static CRITICAL_SECTION winre_cs = { &winre_cs_debug, -1, 0, 0, 0, 0 };

static DWORD winre_last_error;
static struct winre_setting_slot winre_settings[WINRE_MAX_SETTINGS];

static BOOL winre_unsupported(void)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

DWORD WINAPI WinRE_Specialize(void *context)
{
    TRACE("(%p)\n", context);
    return ERROR_SUCCESS;
}

DWORD WINAPI WinRE_Specialize_Offline(void *context)
{
    TRACE("(%p)\n", context);
    return ERROR_SUCCESS;
}

BOOL WINAPI WinReClearOemImagePath(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReInstallTarget(LPCWSTR target_os, LPCWSTR wim_path, DWORD flags)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_w(target_os), debugstr_w(wim_path), flags);
    return winre_unsupported();
}

BOOL WINAPI WinReRegisterRecoveryBoot(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReRestoreConfigAfterPBR(LPCWSTR os_dir, LPCWSTR config_path)
{
    TRACE("(%s, %s)\n", debugstr_w(os_dir), debugstr_w(config_path));
    return winre_unsupported();
}

BOOL WINAPI WinRECheckGuid(const GUID *guid)
{
    TRACE("(%s)\n", debugstr_guid(guid));

    if (!guid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinREUpdateWinREHash(LPCWSTR os_dir, LPCWSTR wim_path)
{
    TRACE("(%s, %s)\n", debugstr_w(os_dir), debugstr_w(wim_path));
    return winre_unsupported();
}

BOOL WINAPI WinREUseNewPBRImage(LPCWSTR image_path)
{
    TRACE("(%s)\n", debugstr_w(image_path));
    return winre_unsupported();
}

DWORD WINAPI WinRE_Generalize(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

BOOL WINAPI WinReAddTrustedBootApp(LPCWSTR os_dir, LPCWSTR app_path, DWORD flags)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_w(os_dir), debugstr_w(app_path), flags);

    if (!app_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReClearAllSettings(void)
{
    TRACE("()\n");

    EnterCriticalSection(&winre_cs);
    memset(winre_settings, 0, sizeof(winre_settings));
    LeaveCriticalSection(&winre_cs);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReClearBootApp(LPCWSTR os_dir)
{
    TRACE("(%s)\n", debugstr_w(os_dir));
    return winre_unsupported();
}

void WINAPI WinReClearError(void)
{
    DWORD prev = (DWORD)InterlockedExchange((LONG *)&winre_last_error, 0);
    TRACE("() cleared=%lu\n", prev);
}

BOOL WINAPI WinReClearRecoveryTestMode(LPCWSTR os_dir)
{
    TRACE("(%s)\n", debugstr_w(os_dir));
    return winre_unsupported();
}

BOOL WINAPI WinReClearSetting(DWORD setting_id)
{
    unsigned int i;

    TRACE("(%lu)\n", setting_id);

    EnterCriticalSection(&winre_cs);
    for (i = 0; i < ARRAY_SIZE(winre_settings); i++)
    {
        if (winre_settings[i].in_use && winre_settings[i].setting_id == setting_id)
            winre_settings[i].in_use = FALSE;
    }
    LeaveCriticalSection(&winre_cs);

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReClearSettingEx(DWORD setting_id, BOOL persist)
{
    TRACE("(%lu, %d)\n", setting_id, persist);
    return WinReClearSetting(setting_id);
}

BOOL WINAPI WinReConfigureTask(LPCWSTR task_name, DWORD action, DWORD flags)
{
    TRACE("(%s, %lu, %#lx)\n", debugstr_w(task_name), action, flags);
    return winre_unsupported();
}

BOOL WINAPI WinReConstructWinRe(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, LPCWSTR p4, LPCWSTR p5,
                                DWORD flags, DWORD reserved)
{
    TRACE("(%s, %s, %s, %s, %s, %#lx, %#lx)\n",
          debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), debugstr_w(p4), debugstr_w(p5),
          flags, reserved);
    return winre_unsupported();
}

BOOL WINAPI WinReCopyDiagnosticFiles(LPCWSTR src, LPCWSTR dst)
{
    TRACE("(%s, %s)\n", debugstr_w(src), debugstr_w(dst));

    if (!src || !dst)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReCopyLogFilesToRamdisk(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReCreateLogInstance(LPCWSTR log_path)
{
    TRACE("(%s)\n", debugstr_w(log_path));
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReCreateLogInstanceEx(LPCWSTR log_path, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(log_path), flags);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReDeleteLogFiles(void)
{
    TRACE("()\n");
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReDumpSettings(void *p1, void *p2)
{
    TRACE("(%p, %p)\n", p1, p2);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReGetConfig(LPCWSTR os_dir, void *config)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), config);

    if (!config)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetCustomization(LPCWSTR os_dir, void *customization, void *reserved)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(os_dir), customization, reserved);

    if (!customization)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

DWORD WINAPI WinReGetError(void)
{
    DWORD err = (DWORD)InterlockedCompareExchange((LONG *)&winre_last_error, 0, 0);
    TRACE("() -> %lu\n", err);
    return err;
}

BOOL WINAPI WinReGetLogDirPath(void *path_out)
{
    TRACE("(%p)\n", path_out);

    if (!path_out)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetManagedSetting(DWORD setting_id, WINRE_SETTING_VALUE *value)
{
    TRACE("(%lu, %p)\n", setting_id, value);

    if (!value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    memset(value, 0, sizeof(*value));
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetRecoveryTestMode(LPCWSTR os_dir, void *p2, void *p3, void *p4, void *p5)
{
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(os_dir), p2, p3, p4, p5);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetSetting(DWORD setting_id, WINRE_SETTING_VALUE *value)
{
    unsigned int i;
    BOOL found = FALSE;

    TRACE("(%lu, %p)\n", setting_id, value);

    if (!value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&winre_cs);
    for (i = 0; i < ARRAY_SIZE(winre_settings); i++)
    {
        if (winre_settings[i].in_use && winre_settings[i].setting_id == setting_id)
        {
            *value = winre_settings[i].value;
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&winre_cs);

    if (!found)
    {
        memset(value, 0, sizeof(*value));
        SetLastError(ERROR_NOT_FOUND);
        return FALSE;
    }

    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReGetTrustedBootApps(LPCWSTR os_dir, void *apps, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(os_dir), apps, count);

    if (count)
        *count = 0;

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetWIMInfo(void *wim_info)
{
    TRACE("(%p)\n", wim_info);

    if (!wim_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReGetWimVersion(LPCWSTR wim_path, DWORD *major, DWORD *minor, DWORD *build, DWORD *rev)
{
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(wim_path), major, minor, build, rev);

    if (!wim_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (major) *major = 0;
    if (minor) *minor = 0;
    if (build) *build = 0;
    if (rev) *rev = 0;

    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReHashBootApp(LPCWSTR app_path, void *hash_out)
{
    TRACE("(%s, %p)\n", debugstr_w(app_path), hash_out);

    if (!app_path || !hash_out)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReHashWimFile(LPCWSTR wim_path, void *hash_out)
{
    TRACE("(%s, %p)\n", debugstr_w(wim_path), hash_out);

    if (!wim_path || !hash_out)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReInitiateOfflineScanning(LPCWSTR os_dir, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(os_dir), flags);
    return winre_unsupported();
}

BOOL WINAPI WinReInstall(LPCWSTR wim_path, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(wim_path), flags);
    return winre_unsupported();
}

BOOL WINAPI WinReInstallOnTargetOS(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, LPCWSTR p4,
                                   DWORD p5, DWORD p6, DWORD p7)
{
    TRACE("(%s, %s, %s, %s, %#lx, %#lx, %#lx)\n",
          debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), debugstr_w(p4), p5, p6, p7);
    return winre_unsupported();
}

BOOL WINAPI WinReInstallOnTargetOSEx(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, LPCWSTR p4,
                                     DWORD p5, DWORD p6, DWORD p7, void *p8, void *p9)
{
    TRACE("(%s, %s, %s, %s, %#lx, %#lx, %#lx, %p, %p)\n",
          debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), debugstr_w(p4), p5, p6, p7, p8, p9);
    return winre_unsupported();
}

BOOL WINAPI WinReIsInstalledOnSystemPartition(LPCWSTR os_dir, BOOL *installed)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), installed);

    if (!installed)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *installed = FALSE;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReIsSettingManaged(DWORD setting_id, BOOL *managed)
{
    TRACE("(%lu, %p)\n", setting_id, managed);

    if (!managed)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *managed = FALSE;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReIsWimBootEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);

    if (!enabled)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *enabled = FALSE;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReIsWinPE(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI WinReOobeInstall(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReOpenLogInstance(LPCWSTR log_path)
{
    TRACE("(%s)\n", debugstr_w(log_path));
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinRePostBCDRepair(LPCWSTR os_dir, LPCWSTR bcd_path)
{
    TRACE("(%s, %s)\n", debugstr_w(os_dir), debugstr_w(bcd_path));
    return winre_unsupported();
}

BOOL WINAPI WinReQueueRecoveryBoot(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReReinstall(LPCWSTR wim_path)
{
    TRACE("(%s)\n", debugstr_w(wim_path));
    return winre_unsupported();
}

BOOL WINAPI WinReRemoveTrustedBootApp(LPCWSTR os_dir, LPCWSTR app_path)
{
    TRACE("(%s, %s)\n", debugstr_w(os_dir), debugstr_w(app_path));

    if (!app_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReRepair(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReRepairEx(LPCWSTR os_dir, LPCWSTR wim_path, DWORD flags, DWORD reserved)
{
    TRACE("(%s, %s, %#lx, %#lx)\n", debugstr_w(os_dir), debugstr_w(wim_path), flags, reserved);
    return winre_unsupported();
}

BOOL WINAPI WinReRestoreLogFiles(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReSetBootApp(LPCWSTR os_dir, void *app_info)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), app_info);

    if (!app_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReSetConfig(LPCWSTR os_dir, void *config)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), config);

    if (!config)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReSetCustomization(LPCWSTR os_dir, void *customization)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), customization);

    if (!customization)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

void WINAPI WinReSetError(DWORD error_code)
{
    TRACE("(%lu)\n", error_code);
    InterlockedCompareExchange((LONG *)&winre_last_error, (LONG)error_code, 0);
}

BOOL WINAPI WinReSetNarratorScheduled(LPCWSTR os_dir, BOOL scheduled)
{
    TRACE("(%s, %d)\n", debugstr_w(os_dir), scheduled);
    return winre_unsupported();
}

BOOL WINAPI WinReSetRecoveryAction(LPCWSTR os_dir, DWORD action, LPCWSTR param1, LPCWSTR param2)
{
    TRACE("(%s, %lu, %s, %s)\n", debugstr_w(os_dir), action, debugstr_w(param1), debugstr_w(param2));
    return winre_unsupported();
}

BOOL WINAPI WinReSetRecoveryTestMode(void *config)
{
    TRACE("(%p)\n", config);

    if (!config)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

static BOOL store_winre_setting(DWORD setting_id, const WINRE_SETTING_VALUE *value)
{
    unsigned int i, free_idx = ARRAY_SIZE(winre_settings);

    EnterCriticalSection(&winre_cs);
    for (i = 0; i < ARRAY_SIZE(winre_settings); i++)
    {
        if (winre_settings[i].in_use && winre_settings[i].setting_id == setting_id)
        {
            winre_settings[i].value = *value;
            LeaveCriticalSection(&winre_cs);
            SetLastError(ERROR_SUCCESS);
            return TRUE;
        }
        if (!winre_settings[i].in_use && free_idx == ARRAY_SIZE(winre_settings))
            free_idx = i;
    }

    if (free_idx < ARRAY_SIZE(winre_settings))
    {
        winre_settings[free_idx].in_use = TRUE;
        winre_settings[free_idx].setting_id = setting_id;
        winre_settings[free_idx].value = *value;
        LeaveCriticalSection(&winre_cs);
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    }

    LeaveCriticalSection(&winre_cs);
    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
}

#ifdef __i386__
BOOL WINAPI WinReSetSetting(DWORD setting_id, WINRE_SETTING_VALUE value) __asm__("_winre_set_setting_32");
BOOL WINAPI WinReSetSettingEx(DWORD setting_id, WINRE_SETTING_VALUE value, BOOL persist) __asm__("_winre_set_setting_ex_32");
#endif

BOOL WINAPI WinReSetSetting(DWORD setting_id, WINRE_SETTING_VALUE value)
{
    TRACE("(%lu, ...)\n", setting_id);
    return store_winre_setting(setting_id, &value);
}

BOOL WINAPI WinReSetSettingEx(DWORD setting_id, WINRE_SETTING_VALUE value, BOOL persist)
{
    TRACE("(%lu, ..., %d)\n", setting_id, persist);
    return store_winre_setting(setting_id, &value);
}

BOOL WINAPI WinReSetSettings(void *settings)
{
    TRACE("(%p)\n", settings);

    if (!settings)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return winre_unsupported();
}

BOOL WINAPI WinReSetTriggerFile(LPCWSTR os_dir, BOOL enable)
{
    TRACE("(%s, %d)\n", debugstr_w(os_dir), enable);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupBackupWinRE(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, DWORD flags, void *p5)
{
    TRACE("(%s, %s, %s, %#lx, %p)\n", debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), flags, p5);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupCheckWinRE(LPCWSTR os_dir, void *status)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), status);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupInstall(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, DWORD p4, DWORD p5)
{
    TRACE("(%s, %s, %s, %#lx, %#lx)\n", debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), p4, p5);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupMigrateData(LPCWSTR p1, LPCWSTR p2, LPCWSTR p3, LPCWSTR p4,
                                  DWORD p5, DWORD p6, DWORD p7)
{
    TRACE("(%s, %s, %s, %s, %#lx, %#lx, %#lx)\n",
          debugstr_w(p1), debugstr_w(p2), debugstr_w(p3), debugstr_w(p4), p5, p6, p7);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupMigrateOEMTools(LPCWSTR src, LPCWSTR dst)
{
    TRACE("(%s, %s)\n", debugstr_w(src), debugstr_w(dst));
    return winre_unsupported();
}

BOOL WINAPI WinReSetupRemoveWinRE(LPCWSTR os_dir)
{
    TRACE("(%s)\n", debugstr_w(os_dir));
    return winre_unsupported();
}

BOOL WINAPI WinReSetupRestoreWinREEx(LPCWSTR os_dir, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(os_dir), flags);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupSaveWinREPartitionInfo(LPCWSTR os_dir, void *info)
{
    TRACE("(%s, %p)\n", debugstr_w(os_dir), info);
    return winre_unsupported();
}

BOOL WINAPI WinReSetupSetImage(LPCWSTR os_dir, LPCWSTR wim_path, DWORD index, DWORD flags)
{
    TRACE("(%s, %s, %lu, %#lx)\n", debugstr_w(os_dir), debugstr_w(wim_path), index, flags);
    return winre_unsupported();
}

BOOL WINAPI WinReUnInstall(void)
{
    TRACE("()\n");
    return winre_unsupported();
}

BOOL WINAPI WinReUpdateLogInstance(LPCWSTR log_path, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(log_path), flags);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI WinReValidateRecoveryWim(void)
{
    TRACE("()\n");
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WinReValidateWimFile(LPCWSTR wim_path, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(wim_path), flags);

    if (!wim_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI winreFindInstallMedia(LPCWSTR os_dir, LPWSTR media_path, DWORD cch_media_path)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(os_dir), media_path, cch_media_path);

    if (!media_path || !cch_media_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    media_path[0] = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI winreGetBinaryArch(LPCWSTR file_path, WORD *arch, void *p3, void *p4)
{
    HANDLE file;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    DWORD read = 0;

    TRACE("(%s, %p, %p, %p)\n", debugstr_w(file_path), arch, p3, p4);

    if (!file_path || !arch)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *arch = 0;

    file = CreateFileW(file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!ReadFile(file, &dos, sizeof(dos), &read, NULL) || read != sizeof(dos) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE)
    {
        CloseHandle(file);
        SetLastError(ERROR_BAD_EXE_FORMAT);
        return FALSE;
    }

    if (SetFilePointer(file, dos.e_lfanew, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
        !ReadFile(file, &nt, sizeof(nt), &read, NULL) || read < sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) ||
        nt.Signature != IMAGE_NT_SIGNATURE)
    {
        CloseHandle(file);
        SetLastError(ERROR_BAD_EXE_FORMAT);
        return FALSE;
    }

    CloseHandle(file);
    *arch = nt.FileHeader.Machine;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);

    return TRUE;
}
