/*
 * Additional AppX / MSIX Deployment Client APIs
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
#include "winreg.h"
#include "winerror.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appx);

static BOOL query_installed_package_path(PCWSTR package_full_name, WCHAR *buf, DWORD buf_chars)
{
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    WCHAR key_path[512];
    int r;

    if (!package_full_name || !package_full_name[0]) return FALSE;
    if (wcslen(package_full_name) > 256) return FALSE;
    swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Wine\\AppX\\Packages\\%s", package_full_name);

    for (r = 0; r < 2; r++)
    {
        HKEY hk = NULL;
        DWORD type = 0, cb;
        if (RegOpenKeyExW(roots[r], key_path, 0, KEY_READ, &hk) != ERROR_SUCCESS)
            continue;

        cb = buf_chars * sizeof(WCHAR);
        if (RegQueryValueExW(hk, L"InstallLocation", NULL, &type, (BYTE *)buf, &cb) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ) && buf[0])
        {
            buf[buf_chars - 1] = 0;
            RegCloseKey(hk);
            return GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES;
        }
        cb = buf_chars * sizeof(WCHAR);
        if (RegQueryValueExW(hk, L"Path", NULL, &type, (BYTE *)buf, &cb) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ) && buf[0])
        {
            buf[buf_chars - 1] = 0;
            RegCloseKey(hk);
            return GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES;
        }
        RegCloseKey(hk);
    }
    return FALSE;
}

HRESULT WINAPI AppInstallerUpdateAllTask(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxAddPackageToAllUserStoreForPbr(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxCleanupOrphanPackages(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxCleanupSystemAppsMigratedToFOD(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxCleanupWCIReparsePoints(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxCreateSharedLocalFolder(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxCreateSharedLocalFolderForFamilyName(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxDeletePackageFiles(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxDestagePackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxDoesSharedLocalFolderExistForFamilyName(PCWSTR family_name, BOOL *exists)
{
    TRACE("(%s, %p)\n", debugstr_w(family_name), exists);
    if (!family_name || !exists) return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI AppxGetPackageInstalledLocation(PCWSTR package_full_name, PWSTR *location)
{
    WCHAR path[MAX_PATH];
    size_t len;

    TRACE("(%s, %p)\n", debugstr_w(package_full_name), location);
    if (!package_full_name || !location) return E_INVALIDARG;
    *location = NULL;

    if (!query_installed_package_path(package_full_name, path, ARRAY_SIZE(path)))
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    len = wcslen(path) + 1;
    *location = CoTaskMemAlloc(len * sizeof(WCHAR));
    if (!*location) return E_OUTOFMEMORY;
    memcpy(*location, path, len * sizeof(WCHAR));
    return S_OK;
}

HRESULT WINAPI AppxGetStagedPackageFullNameFromFamilyName(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxIsStagedPackageStoreSigned(PCWSTR package_full_name, BOOL *signed_flag)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), signed_flag);
    if (!package_full_name || !signed_flag) return E_INVALIDARG;
    *signed_flag = FALSE;
    return S_OK;
}

HRESULT WINAPI AppxPackageRepositoryRecoverStagedPackages(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxPackageRepositoryRecoverUserInstalls(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxPreRegisterAllInboxPackages(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxPreRegisterPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxPreStageCleanupRunTask(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRecoverUserInstallsForUpgrade(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRegisterPackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRemoveAllPackagesForUserSid(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRemovePackageForAllUsers(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRemovePackageForUserSid(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxRequestRemovePackageForUser(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxStagePackage(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxValidatePackages(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxValidatePackagesWithOptions(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CheckAppInstallerUpdateAvailability(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CheckComCallerHasCapabilities(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CheckForUpdatesAndWaitForInstallerIfNeeded(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CleanupProfileForUser(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI ClientDeleteAllPackagesFromMainPackageArray(UINT32 count, void *array)
{
    TRACE("(%u, %p)\n", count, array);
    if (array) CoTaskMemFree(array);
}

HRESULT WINAPI ClientGetAllPackagesToBeInstalledForUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateCanonicalPriFile(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI DeleteApplicabilityInfoArray(UINT32 count, void *array)
{
    TRACE("(%u, %p)\n", count, array);
    if (array) CoTaskMemFree(array);
}

HRESULT WINAPI EnsurePackageFamilyIsRegisteredBeforeActivation(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI FixJunctionsForAppsIfNecessary(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GeneratePreInstalledPriFiles(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetApplicability(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetApplicability2(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetApplicability4(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetApplicability5(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetBundleApplicablePackages(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetMetadataRootForPackage(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetNotificationPayload(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetNotificationPayloadForUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetPackageRegistrationStatusForUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetPackageRegistrationStatusForUserAndDefaultAccount(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI HasPackageFamilyBeenRegisteredForUser(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI IsPackageInstalled(PCWSTR package_full_name, BOOL *installed)
{
    WCHAR path[MAX_PATH];

    TRACE("(%s, %p)\n", debugstr_w(package_full_name), installed);
    if (!package_full_name || !installed) return E_INVALIDARG;
    *installed = query_installed_package_path(package_full_name, path, ARRAY_SIZE(path));
    return S_OK;
}

HRESULT WINAPI IsPackageMetadataUnderSystemMetadata(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI IsSharedAppsEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI NotifyPackageStatusChanged(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI PopulateProtocolAndFTA(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RDSRecoverRequests(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ReArmAppxPreStageCleanupTask(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterNotification(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterNotificationForUser(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RepairPackageFileAcls(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RequestContentGroups(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RequestContentGroupsForFullTrust(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UnregisterNotification(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UnregisterNotificationForUser(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAgentCancelAllDownloads(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAgentCreateDownload(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI UpdateAgentFreeDownloadRanges(void *ranges)
{
    TRACE("(%p)\n", ranges);
    if (ranges) CoTaskMemFree(ranges);
}

HRESULT WINAPI UpdateAgentGetDownloadRanges(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAgentGetDownloadingPackageCount(UINT32 *count)
{
    TRACE("(%p)\n", count);
    if (!count) return E_INVALIDARG;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI UpdateDataSourceAddRange(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateDataSourceCancelRun(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateDataSourceRegister(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateDataSourceRun(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI VerifyPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxResetPackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxStagePackage2(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AppxSvcPrepareForSysprepGeneralize(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ClientExistsAnyPackageToBeInstalledForUser(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DeleteAutoUpdateSettings(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ExistPackagesPendingDeferredRemovalForUser(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI FreeApplicationSecret(void *secret)
{
    TRACE("(%p)\n", secret);
    if (secret) CoTaskMemFree(secret);
}

HRESULT WINAPI GetApplicationSecret(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MSIXForceReRegisterPackage(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixAppxAllUserStoreIsInboxPackage(PCWSTR package_full_name, BOOL *is_inbox)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), is_inbox);
    if (!package_full_name || !is_inbox) return E_INVALIDARG;
    *is_inbox = FALSE;
    return S_OK;
}

HRESULT WINAPI MsixEnsurePackageIsRegistered(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixGetOutdatedPackagesForUser(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI MsixIsPackageFeatureSupported(DWORD feature)
{
    TRACE("(%#lx)\n", feature);
    return FALSE;
}

HRESULT WINAPI MsixIsPackageRegisteredOrNewerAvailable(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixIsPackageRegistrationPending(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixIsPayloadFileStaged(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixPackageVolumeIsRepairNeeded(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixPackageVolumeRepair(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixPreRegisterPackagesIfNeeded(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixPreRegisterUupProducts(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixRemovePackageByUriAsync(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixRepairPackageAsync(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MsixResetPackageAsync(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI PauseAutoUpdateSettings(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RemoveDeferredPackages(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ResetApplicationSecrets(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ScheduleAppInstallerBackgroundUpdate(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SetApplicationSecret(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAgentCancelDownload(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAgentGetDownloadPackageReturnValue(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateAppInstallerSettings(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13, void *a14, void *a15)
{
    TRACE("()\n");
    return E_NOTIMPL;
}
