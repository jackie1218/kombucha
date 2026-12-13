/*
 * AppX All-User Store (appxalluserstore.dll)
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(appxstore);

struct marked_package
{
    struct list entry;
    WCHAR *name;
    DWORD value;
};

static CRITICAL_SECTION store_cs;
static CRITICAL_SECTION_DEBUG store_cs_debug =
{
    0, 0, &store_cs,
    { &store_cs_debug.ProcessLocksList, &store_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": store_cs") }
};
static CRITICAL_SECTION store_cs = { &store_cs_debug, -1, 0, 0, 0, 0 };

static struct list pinned_list = LIST_INIT(pinned_list);
static struct list eol_list = LIST_INIT(eol_list);
static struct list deprov_list = LIST_INIT(deprov_list);
static struct list phase_override_list = LIST_INIT(phase_override_list);
static WCHAR *test_store_path;

static WCHAR *dup_wstr(LPCWSTR str)
{
    size_t len;
    WCHAR *copy;

    if (!str)
        return NULL;
    len = wcslen(str) + 1;
    copy = malloc(len * sizeof(WCHAR));
    if (copy)
        memcpy(copy, str, len * sizeof(WCHAR));
    return copy;
}

static HRESULT list_mark_add(struct list *head, LPCWSTR name, DWORD value)
{
    struct marked_package *item;

    if (!name || !name[0])
        return E_INVALIDARG;

    EnterCriticalSection(&store_cs);
    LIST_FOR_EACH_ENTRY(item, head, struct marked_package, entry)
    {
        if (!_wcsicmp(item->name, name))
        {
            item->value = value;
            LeaveCriticalSection(&store_cs);
            return S_OK;
        }
    }

    item = calloc(1, sizeof(*item));
    if (!item)
    {
        LeaveCriticalSection(&store_cs);
        return E_OUTOFMEMORY;
    }

    item->name = dup_wstr(name);
    if (!item->name)
    {
        free(item);
        LeaveCriticalSection(&store_cs);
        return E_OUTOFMEMORY;
    }
    item->value = value;
    list_add_tail(head, &item->entry);
    LeaveCriticalSection(&store_cs);
    return S_OK;
}

static HRESULT list_mark_remove(struct list *head, LPCWSTR name)
{
    struct marked_package *item, *next;

    if (!name || !name[0])
        return E_INVALIDARG;

    EnterCriticalSection(&store_cs);
    LIST_FOR_EACH_ENTRY_SAFE(item, next, head, struct marked_package, entry)
    {
        if (!_wcsicmp(item->name, name))
        {
            list_remove(&item->entry);
            free(item->name);
            free(item);
        }
    }
    LeaveCriticalSection(&store_cs);
    return S_OK;
}

static BOOL list_mark_find(struct list *head, LPCWSTR name, DWORD *value_out)
{
    struct marked_package *item;
    BOOL found = FALSE;

    if (!name || !name[0])
        return FALSE;

    EnterCriticalSection(&store_cs);
    LIST_FOR_EACH_ENTRY(item, head, struct marked_package, entry)
    {
        if (!_wcsicmp(item->name, name))
        {
            if (value_out)
                *value_out = item->value;
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&store_cs);
    return found;
}

static void free_mark_list(struct list *head)
{
    struct marked_package *item, *next;

    LIST_FOR_EACH_ENTRY_SAFE(item, next, head, struct marked_package, entry)
    {
        list_remove(&item->entry);
        free(item->name);
        free(item);
    }
}

static void cleanup_store_state(void)
{
    EnterCriticalSection(&store_cs);
    free_mark_list(&pinned_list);
    free_mark_list(&eol_list);
    free_mark_list(&deprov_list);
    free_mark_list(&phase_override_list);
    free(test_store_path);
    test_store_path = NULL;
    LeaveCriticalSection(&store_cs);
}

HRESULT WINAPI AddDeprovisionedPackageMarking(LPCWSTR package_family_name, LPCWSTR user_sid)
{
    TRACE("(%s, %s)\n", debugstr_w(package_family_name), debugstr_w(user_sid));
    return list_mark_add(&deprov_list, package_family_name, 1);
}

HRESULT WINAPI AddDeprovisionedSharedPackageContainerMarking(LPCWSTR container_name, LPCWSTR user_sid)
{
    TRACE("(%s, %s)\n", debugstr_w(container_name), debugstr_w(user_sid));
    if (!container_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI AddDownlevelInstalledPackageToRegistryStore(DWORD flags, void *package_info, void *reserved)
{
    TRACE("(%#lx, %p, %p)\n", flags, package_info, reserved);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddEndOfLifePackageMarking(LPCWSTR user_sid, LPCWSTR package_full_name)
{
    TRACE("(%s, %s)\n", debugstr_w(user_sid), debugstr_w(package_full_name));
    return list_mark_add(&eol_list, package_full_name, 1);
}

HRESULT WINAPI AddEndOfLifePackageMarkingForAllUsers(LPCWSTR package_full_name)
{
    TRACE("(%s)\n", debugstr_w(package_full_name));
    return list_mark_add(&eol_list, package_full_name, 1);
}

HRESULT WINAPI AddPackageToPinnedList(LPCWSTR user_sid, LPCWSTR package_full_name)
{
    TRACE("(%s, %s)\n", debugstr_w(user_sid), debugstr_w(package_full_name));
    return list_mark_add(&pinned_list, package_full_name, 1);
}

HRESULT WINAPI AddPackageToPreinstalledAppsVolume(void *package_info)
{
    TRACE("(%p)\n", package_info);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddPackageToRegistryStore2(void *main_package, void *dependencies, void *options)
{
    TRACE("(%p, %p, %p)\n", main_package, dependencies, options);
    if (!main_package || !dependencies)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddPackageToRegistryStore(void *main_package, void *dependencies)
{
    TRACE("(%p, %p)\n", main_package, dependencies);
    return AddPackageToRegistryStore2(main_package, dependencies, NULL);
}

HRESULT WINAPI AddSharedPackageContainerToRegistryStore(void *container_info, void *options)
{
    TRACE("(%p, %p)\n", container_info, options);
    if (!container_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddStagedPackageToPreinstalledAppsVolume(void *package_info)
{
    TRACE("(%p)\n", package_info);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddStagedPackageToRegistryStore(void *package_info, void *options)
{
    TRACE("(%p, %p)\n", package_info, options);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddUpgradePackageAndStubPreferenceToPreinstalledVolume(void *package_info, LPCWSTR path,
                                                                      DWORD stub_pref, DWORD flags)
{
    TRACE("(%p, %s, %lu, %#lx)\n", package_info, debugstr_w(path), stub_pref, flags);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddUpgradePackageToPreinstalledVolume(void *package_info, LPCWSTR path, DWORD flags)
{
    TRACE("(%p, %s, %#lx)\n", package_info, debugstr_w(path), flags);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI AddUpgradePackageToRegistryStore(DWORD flags, void *package_info, void *reserved)
{
    TRACE("(%#lx, %p, %p)\n", flags, package_info, reserved);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ApplyFrameworkPackageRootFolderACLs(LPCWSTR folder_path, void *reserved)
{
    TRACE("(%s, %p)\n", debugstr_w(folder_path), reserved);
    if (!folder_path)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI ApplyPackageRootFolderACLs(LPCWSTR folder_path, LPCWSTR sid, DWORD p3, DWORD p4,
                                          DWORD p5, void *p6)
{
    TRACE("(%s, %s, %#lx, %#lx, %#lx, %p)\n", debugstr_w(folder_path), debugstr_w(sid), p3, p4, p5, p6);
    if (!folder_path)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI ApplySharedFileACLs(LPCWSTR file_path, LPCWSTR sid, DWORD flags, void *reserved)
{
    TRACE("(%s, %s, %#lx, %p)\n", debugstr_w(file_path), debugstr_w(sid), flags, reserved);
    if (!file_path)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI CheckPackagePreinstallPolicy(LPCWSTR package_name, LPCWSTR user_sid, BOOL *allowed, void *reserved)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(package_name), debugstr_w(user_sid), allowed, reserved);
    if (!package_name || !allowed)
        return E_INVALIDARG;
    *allowed = FALSE;
    return S_OK;
}

HRESULT WINAPI CleanupPreinstalledPackageForRemoval(LPCWSTR package_full_name)
{
    TRACE("(%s)\n", debugstr_w(package_full_name));
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

void WINAPI CommitTakeOwnershipSession(void *session)
{
    TRACE("(%p)\n", session);
}

HRESULT WINAPI DeleteAllContainersFromContainerArray(ULONG count, void **containers)
{
    TRACE("(%lu, %p)\n", count, containers);
    if (!containers)
        return E_INVALIDARG;
    if (*containers)
    {
        CoTaskMemFree(*containers);
        *containers = NULL;
    }
    return S_OK;
}

HRESULT WINAPI DeleteAllPackagesFromMainPackageArray(ULONG count, void **packages)
{
    TRACE("(%lu, %p)\n", count, packages);
    if (!packages)
        return E_INVALIDARG;
    if (*packages)
    {
        CoTaskMemFree(*packages);
        *packages = NULL;
    }
    return S_OK;
}

HRESULT WINAPI DeleteAllPackagesFromPackageArray(ULONG count, void **packages)
{
    TRACE("(%lu, %p)\n", count, packages);
    if (!packages)
        return E_INVALIDARG;
    if (*packages)
    {
        CoTaskMemFree(*packages);
        *packages = NULL;
    }
    return S_OK;
}

HRESULT WINAPI DeletePackageFamiliesArray(ULONG count, void **families)
{
    TRACE("(%lu, %p)\n", count, families);
    if (!families)
        return E_INVALIDARG;
    if (*families)
    {
        CoTaskMemFree(*families);
        *families = NULL;
    }
    return S_OK;
}

HRESULT WINAPI DeletePackageInfo(void **package_info)
{
    TRACE("(%p)\n", package_info);
    if (!package_info)
        return E_INVALIDARG;
    if (*package_info)
    {
        CoTaskMemFree(*package_info);
        *package_info = NULL;
    }
    return S_OK;
}

HRESULT WINAPI DeleteUpdatedPackageKey(LPCWSTR package_name)
{
    TRACE("(%s)\n", debugstr_w(package_name));
    if (!package_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI DeleteUserRegistryKeyFromAllUserStore(LPCWSTR user_sid)
{
    TRACE("(%s)\n", debugstr_w(user_sid));
    if (!user_sid)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI DidAppSurviveOSUpgradeForUser(LPCWSTR user_sid, LPCWSTR package_family, BOOL *survived)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(user_sid), debugstr_w(package_family), survived);
    if (!survived)
        return E_INVALIDARG;
    *survived = FALSE;
    return S_OK;
}

HRESULT WINAPI DoesPerUserStoreExist(LPCWSTR user_sid, BOOL *exists)
{
    TRACE("(%s, %p)\n", debugstr_w(user_sid), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI DoesUserRegistryKeyExist(LPCWSTR user_sid, BOOL *exists)
{
    TRACE("(%s, %p)\n", debugstr_w(user_sid), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI FamilyMonikerStringToSid(LPCWSTR moniker, void **sid_out, DWORD *sid_size)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(moniker), sid_out, sid_size);
    if (!moniker || !sid_out)
        return E_INVALIDARG;
    *sid_out = NULL;
    if (sid_size)
        *sid_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI FindExistingVersionInRegistryStore(DWORD flags, LPCWSTR package_family, void *p3, void *p4, void *p5)
{
    TRACE("(%#lx, %s, %p, %p, %p)\n", flags, debugstr_w(package_family), p3, p4, p5);
    if (!package_family)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FindFullNameForFamilyNameInAppxAllUserStore(LPCWSTR user_sid, LPCWSTR family_name,
                                                           LPWSTR *full_name, BOOL *found)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(user_sid), debugstr_w(family_name), full_name, found);
    if (!family_name)
        return E_INVALIDARG;
    if (full_name)
        *full_name = NULL;
    if (found)
        *found = FALSE;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FixPreInstalledAppxAllUserStoreIntegrity(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI GetAllInboxPackages(ULONG *count, void **packages)
{
    TRACE("(%p, %p)\n", count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllNonInboxPackagesFromRegistryStore(DWORD flags, ULONG *count, void **packages)
{
    TRACE("(%#lx, %p, %p)\n", flags, count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllPackagesToBeInstalledForSetupPhase(DWORD phase, LPCWSTR user_sid, DWORD flags,
                                                        ULONG *count, void **packages)
{
    TRACE("(%lu, %s, %#lx, %p, %p)\n", phase, debugstr_w(user_sid), flags, count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllPackagesToBeInstalledForUser(LPCWSTR user_sid, DWORD flags, ULONG *count, void **packages)
{
    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(user_sid), flags, count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllPinnedPackages(LPCWSTR user_sid, ULONG *count, void **packages)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(user_sid), count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllStagedPackagesForMainPackageFromRegistryStore(DWORD flags, LPCWSTR main_package,
                                                                   ULONG *count, void **packages)
{
    TRACE("(%#lx, %s, %p, %p)\n", flags, debugstr_w(main_package), count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAllUpdatedPackages(ULONG *count, void **packages)
{
    TRACE("(%p, %p)\n", count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetAppxProvisionFactory(void **factory)
{
    TRACE("(%p)\n", factory);
    if (!factory)
        return E_INVALIDARG;
    *factory = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetFoldersToKeepForPBR(DWORD flags, ULONG *count, void **folders)
{
    TRACE("(%#lx, %p, %p)\n", flags, count, folders);
    if (!count || !folders)
        return E_INVALIDARG;
    *count = 0;
    *folders = NULL;
    return S_OK;
}

HRESULT WINAPI GetOptionalPackageInfoForPackage(LPCWSTR user_sid, LPCWSTR package_name, DWORD flags,
                                                ULONG *count, void **packages)
{
    TRACE("(%s, %s, %#lx, %p, %p)\n", debugstr_w(user_sid), debugstr_w(package_name), flags, count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetPackageOverrideSetupPhase(LPCWSTR package_name, DWORD *phase)
{
    DWORD stored = 0;

    TRACE("(%s, %p)\n", debugstr_w(package_name), phase);
    if (!package_name || !phase)
        return E_INVALIDARG;

    if (list_mark_find(&phase_override_list, package_name, &stored))
    {
        *phase = stored;
        return S_OK;
    }

    *phase = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI GetPackageSetupPhase(LPCWSTR package_name, DWORD *phase)
{
    TRACE("(%s, %p)\n", debugstr_w(package_name), phase);
    if (!package_name || !phase)
        return E_INVALIDARG;
    *phase = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI GetPackagesThatMayNeedPreinstallPackageStatusMarked(LPCWSTR user_sid, DWORD flags,
                                                                   ULONG *count, void **packages)
{
    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(user_sid), flags, count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetProvisionedSharedPackageContainersFromRegistryStore(DWORD flags, ULONG *count, void **containers)
{
    TRACE("(%#lx, %p, %p)\n", flags, count, containers);
    if (!count || !containers)
        return E_INVALIDARG;
    *count = 0;
    *containers = NULL;
    return S_OK;
}

HRESULT WINAPI GetRegionExcludedPreinstalledPackages(ULONG *count, void **packages)
{
    TRACE("(%p, %p)\n", count, packages);
    if (!count || !packages)
        return E_INVALIDARG;
    *count = 0;
    *packages = NULL;
    return S_OK;
}

HRESULT WINAPI GetStatusOfPackageFamilyForUser(LPCWSTR user_sid, LPCWSTR package_family, DWORD *status, void *reserved)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(user_sid), debugstr_w(package_family), status, reserved);
    if (!package_family || !status)
        return E_INVALIDARG;
    *status = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI GetUpgradePackageVolumeKey(LPCWSTR package_name, DWORD *volume_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_name), volume_key);
    if (!package_name || !volume_key)
        return E_INVALIDARG;
    *volume_key = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI HasCentennial(LPCWSTR user_sid, LPCWSTR package_name, BOOL *has_centennial)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(user_sid), debugstr_w(package_name), has_centennial);
    if (!has_centennial)
        return E_INVALIDARG;
    *has_centennial = FALSE;
    return S_OK;
}

HRESULT WINAPI HasStagedPackages(LPCWSTR user_sid, LPCWSTR package_name, BOOL *has_staged)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(user_sid), debugstr_w(package_name), has_staged);
    if (!has_staged)
        return E_INVALIDARG;
    *has_staged = FALSE;
    return S_OK;
}

HRESULT WINAPI IsCleanupTaskComplete(BOOL *complete)
{
    TRACE("(%p)\n", complete);
    if (!complete)
        return E_INVALIDARG;
    *complete = TRUE;
    return S_OK;
}

HRESULT WINAPI IsEnterprisePolicyEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled)
        return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI IsInboxPackage(LPCWSTR package_full_name, BOOL *is_inbox)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), is_inbox);
    if (!package_full_name || !is_inbox)
        return E_INVALIDARG;
    *is_inbox = FALSE;
    return S_OK;
}

HRESULT WINAPI IsInboxPackageAndPath(LPCWSTR package_full_name, BOOL *is_inbox, LPWSTR *path)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(package_full_name), is_inbox, path);
    if (!package_full_name || !is_inbox)
        return E_INVALIDARG;
    *is_inbox = FALSE;
    if (path)
        *path = NULL;
    return S_OK;
}

HRESULT WINAPI IsNonInboxAllUserPackage(LPCWSTR package_full_name, BOOL *result)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), result);
    if (!package_full_name || !result)
        return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

HRESULT WINAPI IsNonInboxAllUserPackageSpecificPackage(LPCWSTR package_full_name, BOOL *result)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), result);
    if (!package_full_name || !result)
        return E_INVALIDARG;
    *result = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageEndOfLife(LPCWSTR user_sid, LPCWSTR package_full_name, BOOL *is_eol)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(user_sid), debugstr_w(package_full_name), is_eol);
    if (!package_full_name || !is_eol)
        return E_INVALIDARG;
    *is_eol = list_mark_find(&eol_list, package_full_name, NULL);
    return S_OK;
}

HRESULT WINAPI IsPackageFamilyInUninstallBlocklist(LPCWSTR package_family, BOOL *in_blocklist)
{
    TRACE("(%s, %p)\n", debugstr_w(package_family), in_blocklist);
    if (!package_family || !in_blocklist)
        return E_INVALIDARG;
    *in_blocklist = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageFamilyInUninstallBlocklistByPackageFullName(LPCWSTR package_full_name, BOOL *in_blocklist)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_blocklist);
    if (!package_full_name || !in_blocklist)
        return E_INVALIDARG;
    *in_blocklist = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageFamilyOnPreInstalledDeletedKey(LPCWSTR package_family, BOOL *on_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_family), on_key);
    if (!package_family || !on_key)
        return E_INVALIDARG;
    *on_key = list_mark_find(&deprov_list, package_family, NULL);
    return S_OK;
}

HRESULT WINAPI IsPackageInDownlevelInstalledKey(LPCWSTR package_full_name, BOOL *in_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageInEndOfLifeKey(LPCWSTR package_full_name, BOOL *in_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = list_mark_find(&eol_list, package_full_name, NULL);
    return S_OK;
}

HRESULT WINAPI IsPackageInStagedKey(LPCWSTR package_full_name, BOOL *in_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageInUpdatedApplicationsKey(LPCWSTR package_full_name, BOOL *in_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageInUpgradeKey(LPCWSTR package_full_name, BOOL *in_key)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageInUsersUpgradeKey(LPCWSTR user_sid, LPCWSTR package_full_name, DWORD flags, BOOL *in_key)
{
    TRACE("(%s, %s, %#lx, %p)\n", debugstr_w(user_sid), debugstr_w(package_full_name), flags, in_key);
    if (!package_full_name || !in_key)
        return E_INVALIDARG;
    *in_key = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageNeedingPreregister(LPCWSTR package_full_name, BOOL *needs_prereg)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), needs_prereg);
    if (!package_full_name || !needs_prereg)
        return E_INVALIDARG;
    *needs_prereg = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackageOnPreinstalledVolume(LPCWSTR package_full_name, LPCWSTR volume_path, BOOL *on_volume)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(package_full_name), debugstr_w(volume_path), on_volume);
    if (!package_full_name || !on_volume)
        return E_INVALIDARG;
    *on_volume = FALSE;
    return S_OK;
}

HRESULT WINAPI IsPackagePinned(LPCWSTR package_full_name, BOOL *pinned)
{
    TRACE("(%s, %p)\n", debugstr_w(package_full_name), pinned);
    if (!package_full_name || !pinned)
        return E_INVALIDARG;
    *pinned = list_mark_find(&pinned_list, package_full_name, NULL);
    return S_OK;
}

HRESULT WINAPI IsSystemInAuditBoot(BOOL *in_audit)
{
    TRACE("(%p)\n", in_audit);
    if (!in_audit)
        return E_INVALIDARG;
    *in_audit = FALSE;
    return S_OK;
}

HRESULT WINAPI MarkPackageAsRequiringAllUserStoreRefresh(LPCWSTR package_full_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(package_full_name), flags);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI MarkStatusOfMainPackageForUser(LPCWSTR user_sid, LPCWSTR package_full_name, DWORD status, DWORD flags)
{
    TRACE("(%s, %s, %#lx, %#lx)\n", debugstr_w(user_sid), debugstr_w(package_full_name), status, flags);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI MoveEndOfLifePackageToDeletedStoreExternal(LPCWSTR user_sid, LPCWSTR package_full_name)
{
    TRACE("(%s, %s)\n", debugstr_w(user_sid), debugstr_w(package_full_name));
    if (!package_full_name)
        return E_INVALIDARG;
    list_mark_remove(&eol_list, package_full_name);
    return S_OK;
}

HRESULT WINAPI PackageFamilyNameFromId(const void *package_id, UINT32 *length, LPWSTR family_name)
{
    TRACE("(%p, %p, %p)\n", package_id, length, family_name);
    if (!package_id || !length)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PackageIdBasicFromFullName(LPCWSTR full_name, UINT32 flags, UINT32 *buffer_len, BYTE *buffer)
{
    TRACE("(%s, %#x, %p, %p)\n", debugstr_w(full_name), flags, buffer_len, buffer);
    if (!full_name || !buffer_len)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PackageSidToPackageCapabilitySid(void *package_sid, void *capability_sid, void **out_sid)
{
    TRACE("(%p, %p, %p)\n", package_sid, capability_sid, out_sid);
    if (!package_sid || !out_sid)
        return E_INVALIDARG;
    *out_sid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RemoveDeprovisionedPackageMarking(LPCWSTR package_family_name, LPCWSTR user_sid)
{
    TRACE("(%s, %s)\n", debugstr_w(package_family_name), debugstr_w(user_sid));
    return list_mark_remove(&deprov_list, package_family_name);
}

HRESULT WINAPI RemoveDeprovisionedSharedPackageContainerMarking(LPCWSTR container_name, LPCWSTR user_sid)
{
    TRACE("(%s, %s)\n", debugstr_w(container_name), debugstr_w(user_sid));
    if (!container_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveDownlevelInstalledPackagesFromRegistryStore(DWORD flags, LPCWSTR package_name,
                                                                 DWORD p3, void *p4)
{
    TRACE("(%#lx, %s, %#lx, %p)\n", flags, debugstr_w(package_name), p3, p4);
    if (!package_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveEndOfLifePackageMarkingForAllUsers(LPCWSTR package_full_name)
{
    TRACE("(%s)\n", debugstr_w(package_full_name));
    return list_mark_remove(&eol_list, package_full_name);
}

HRESULT WINAPI RemoveInboxInstalledStatusOfPackageForUser(LPCWSTR user_sid, LPCWSTR package_full_name)
{
    TRACE("(%s, %s)\n", debugstr_w(user_sid), debugstr_w(package_full_name));
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemovePackageFromPinnedList(LPCWSTR user_sid, LPCWSTR package_full_name)
{
    TRACE("(%s, %s)\n", debugstr_w(user_sid), debugstr_w(package_full_name));
    return list_mark_remove(&pinned_list, package_full_name);
}

HRESULT WINAPI RemovePackageFromRegistryStore(DWORD flags, LPCWSTR package_full_name, DWORD p3, void *p4)
{
    TRACE("(%#lx, %s, %#lx, %p)\n", flags, debugstr_w(package_full_name), p3, p4);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemovePackageFromRegistryStoreConfigIfExists(DWORD flags, LPCWSTR package_full_name)
{
    TRACE("(%#lx, %s)\n", flags, debugstr_w(package_full_name));
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveSharedPackageContainerFromRegistryStore(DWORD flags, LPCWSTR container_name)
{
    TRACE("(%#lx, %s)\n", flags, debugstr_w(container_name));
    if (!container_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveStagedPackageFromRegistryStore(DWORD flags, LPCWSTR package_full_name, DWORD p3)
{
    TRACE("(%#lx, %s, %#lx)\n", flags, debugstr_w(package_full_name), p3);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveStatusOfMainPackageForAllUsers(LPCWSTR package_full_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(package_full_name), flags);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RemoveUpgradePackagesFromRegistryStore(DWORD flags, LPCWSTR package_full_name, DWORD p3)
{
    TRACE("(%#lx, %s, %#lx)\n", flags, debugstr_w(package_full_name), p3);
    if (!package_full_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI RestoreDownlevelAllUserStore(LPCWSTR p1, LPCWSTR p2, DWORD flags)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_w(p1), debugstr_w(p2), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI RollbackTakeOwnershipSession(void *session)
{
    TRACE("(%p)\n", session);
    if (!session)
        return E_INVALIDARG;
    return S_OK;
}

void WINAPI SetAllUserStorePathForTest(LPCWSTR path)
{
    WCHAR *copy;

    TRACE("(%s)\n", debugstr_w(path));

    copy = dup_wstr(path);
    EnterCriticalSection(&store_cs);
    free(test_store_path);
    test_store_path = copy;
    LeaveCriticalSection(&store_cs);
}

HRESULT WINAPI SetPackageOverrideSetupPhase(LPCWSTR package_name, DWORD phase)
{
    TRACE("(%s, %lu)\n", debugstr_w(package_name), phase);
    return list_mark_add(&phase_override_list, package_name, phase);
}

HRESULT WINAPI SetPreinstalledRegionPolicyChecked(BOOL checked)
{
    TRACE("(%d)\n", checked);
    return S_OK;
}

HRESULT WINAPI SetTargetOsVersionOnPreinstalledVolume(LPCWSTR os_version)
{
    TRACE("(%s)\n", debugstr_w(os_version));
    if (!os_version)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI TakeOwnershipOnFolder(LPCWSTR folder_path, DWORD flags, void **session)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(folder_path), flags, session);
    if (!folder_path)
        return E_INVALIDARG;
    if (session)
        *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI TryGetDownlevelInstalledPackageFullName(LPCWSTR user_sid, LPCWSTR family_name,
                                                       LPWSTR *full_name, BOOL *found, void *reserved)
{
    TRACE("(%s, %s, %p, %p, %p)\n", debugstr_w(user_sid), debugstr_w(family_name), full_name, found, reserved);
    if (!family_name)
        return E_INVALIDARG;
    if (full_name)
        *full_name = NULL;
    if (found)
        *found = FALSE;
    return S_OK;
}

HRESULT WINAPI TryGetEndOfLifePackageFullName(LPCWSTR user_sid, LPCWSTR family_name,
                                              LPWSTR *full_name, BOOL *found, void *reserved)
{
    TRACE("(%s, %s, %p, %p, %p)\n", debugstr_w(user_sid), debugstr_w(family_name), full_name, found, reserved);
    if (!family_name)
        return E_INVALIDARG;
    if (full_name)
        *full_name = NULL;
    if (found)
        *found = FALSE;
    return S_OK;
}

HRESULT WINAPI TryGetExternalLocationForFullNameInAppxAllUserStore(LPCWSTR user_sid, LPCWSTR full_name,
                                                                   DWORD flags, LPWSTR *location, BOOL *found)
{
    TRACE("(%s, %s, %#lx, %p, %p)\n", debugstr_w(user_sid), debugstr_w(full_name), flags, location, found);
    if (!full_name)
        return E_INVALIDARG;
    if (location)
        *location = NULL;
    if (found)
        *found = FALSE;
    return S_OK;
}

HRESULT WINAPI UpdateFrameworkPackageInRegistryStore(DWORD flags, void *package_info, DWORD p3, void *p4)
{
    TRACE("(%#lx, %p, %#lx, %p)\n", flags, package_info, p3, p4);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI UpdatePackageInRegistryStore2(DWORD flags, void *package_info, void *options)
{
    TRACE("(%#lx, %p, %p)\n", flags, package_info, options);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI UpdatePackageInRegistryStore(DWORD flags, void *package_info)
{
    TRACE("(%#lx, %p)\n", flags, package_info);
    return UpdatePackageInRegistryStore2(flags, package_info, NULL);
}

HRESULT WINAPI UpdatePackageSetupPhase(LPCWSTR package_name, DWORD phase, DWORD flags)
{
    TRACE("(%s, %lu, %#lx)\n", debugstr_w(package_name), phase, flags);
    if (!package_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI UpdateUpgradePackageInRegistryStore(DWORD flags, void *package_info)
{
    TRACE("(%#lx, %p)\n", flags, package_info);
    if (!package_info)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            cleanup_store_state();
        break;
    }
    return TRUE;
}
