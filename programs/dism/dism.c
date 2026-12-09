/*
 * Deployment Image Servicing and Management (DISM.exe) CLI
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

#define WIN32_LEAN_AND_MEAN

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "dismapi.h"

enum dism_command
{
    CMD_NONE = 0,
    CMD_GET_FEATURES,
    CMD_GET_FEATURE_INFO,
    CMD_ENABLE_FEATURE,
    CMD_DISABLE_FEATURE,
    CMD_GET_PACKAGES,
    CMD_GET_PACKAGE_INFO,
    CMD_ADD_PACKAGE,
    CMD_REMOVE_PACKAGE,
    CMD_GET_CAPABILITIES,
    CMD_GET_CAPABILITY_INFO,
    CMD_ADD_CAPABILITY,
    CMD_REMOVE_CAPABILITY,
};

struct str_list
{
    const WCHAR **items;
    UINT count;
};

static BOOL str_list_add(struct str_list *list, const WCHAR *val)
{
    const WCHAR **tmp = realloc(list->items, (list->count + 1) * sizeof(*tmp));
    if (!tmp) return FALSE;
    list->items = tmp;
    list->items[list->count++] = val;
    return TRUE;
}

static const WCHAR *feature_state_str(DismPackageFeatureState st)
{
    switch (st)
    {
    case DismStateNotPresent:        return L"Not Present";
    case DismStateUninstallPending:  return L"Disable Pending";
    case DismStateStaged:            return L"Disabled";
    case DismStateRemoved:           return L"Disabled with Payload Removed";
    case DismStateInstalled:         return L"Enabled";
    case DismStateInstallPending:    return L"Enable Pending";
    case DismStateSuperseded:        return L"Superseded";
    case DismStatePartiallyInstalled:return L"Partially Installed";
    default:                         return L"Unknown";
    }
}

static const WCHAR *package_state_str(DismPackageFeatureState st)
{
    switch (st)
    {
    case DismStateNotPresent:        return L"Not Present";
    case DismStateUninstallPending:  return L"Uninstall Pending";
    case DismStateStaged:            return L"Staged";
    case DismStateRemoved:           return L"Removed";
    case DismStateInstalled:         return L"Installed";
    case DismStateInstallPending:    return L"Install Pending";
    case DismStateSuperseded:        return L"Superseded";
    case DismStatePartiallyInstalled:return L"Partially Installed";
    default:                         return L"Unknown";
    }
}

static const WCHAR *restart_str(DismRestartType rt)
{
    switch (rt)
    {
    case DismRestartNo:       return L"No";
    case DismRestartPossible: return L"Possible";
    case DismRestartRequired: return L"Required";
    default:                  return L"Possible";
    }
}

static const WCHAR *release_type_str(DismReleaseType rt)
{
    switch (rt)
    {
    case DismReleaseTypeCriticalUpdate: return L"Critical Update";
    case DismReleaseTypeDriver:         return L"Driver";
    case DismReleaseTypeFeaturePack:    return L"Feature Pack";
    case DismReleaseTypeHotfix:         return L"Hotfix";
    case DismReleaseTypeSecurityUpdate: return L"Security Update";
    case DismReleaseTypeSoftwareUpdate: return L"Software Update";
    case DismReleaseTypeUpdate:         return L"Update";
    case DismReleaseTypeUpdateRollup:   return L"Update Rollup";
    case DismReleaseTypeLanguagePack:   return L"Language Pack";
    case DismReleaseTypeFoundation:     return L"Foundation";
    case DismReleaseTypeServicePack:    return L"Service Pack";
    case DismReleaseTypeProduct:        return L"Product";
    case DismReleaseTypeLocalPack:      return L"Local Pack";
    case DismReleaseTypeOnDemandPack:   return L"OnDemand Pack";
    default:                            return L"Other";
    }
}

static void print_usage(void)
{
    wprintf(L"Deployment Image Servicing and Management tool\n"
            L"Version: 10.0.19045.5796\n\n"
            L"DISM.exe [dism_options] {Imaging_command} [<Imaging_arguments>]\n\n"
            L"  /Online                   Targets the running operating system.\n"
            L"  /Image:<path>             Targets an offline Windows image.\n"
            L"  /Get-Features             Displays information about all features in a package.\n"
            L"  /Get-FeatureInfo          Displays detailed information about a feature.\n"
            L"  /Enable-Feature           Enables a specific feature in the image.\n"
            L"  /Disable-Feature          Disables a specific feature in the image.\n"
            L"  /Get-Packages             Displays information about all packages in the image.\n"
            L"  /Get-PackageInfo          Displays detailed information about a package.\n"
            L"  /Add-Package              Adds packages to the image.\n"
            L"  /Remove-Package           Removes packages from the image.\n"
            L"  /Get-Capabilities         Displays capabilities in the image.\n"
            L"  /Get-CapabilityInfo       Displays information about a capability.\n"
            L"  /Add-Capability           Adds a capability to the image.\n"
            L"  /Remove-Capability        Removes a capability from the image.\n");
}

static int map_hr_to_exit_code(HRESULT hr)
{
    if (hr == S_OK) return 0;
    if (hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED)) return ERROR_SUCCESS_REBOOT_REQUIRED;
    if (HRESULT_FACILITY(hr) == FACILITY_WIN32 && FAILED(hr))
        return HRESULT_CODE(hr);
    return (int)hr;
}

static BOOL match_switch(const WCHAR *arg, const WCHAR *name, const WCHAR **out_val)
{
    SIZE_T nlen = wcslen(name);
    if (arg[0] != '/') return FALSE;
    if (wcsnicmp(arg + 1, name, nlen)) return FALSE;
    if (arg[1 + nlen] == 0)
    {
        if (out_val) *out_val = NULL;
        return TRUE;
    }
    if (arg[1 + nlen] == ':')
    {
        if (out_val) *out_val = arg + 1 + nlen + 1;
        return TRUE;
    }
    return FALSE;
}

int __cdecl wmain(int argc, WCHAR *argv[])
{
    BOOL online = FALSE, quiet = FALSE, norestart = FALSE, enable_all = FALSE;
    BOOL limit_access = FALSE, remove_payload = FALSE, ignore_check = FALSE, prevent_pending = FALSE;
    BOOL format_table = FALSE, has_inline_feature = FALSE, has_inline_package = FALSE;
    const WCHAR *image_path = NULL, *win_dir = NULL, *sys_drive = NULL;
    const WCHAR *log_path = NULL, *scratch_dir = NULL;
    const WCHAR *package_name = NULL, *capability_name = NULL;
    DismLogLevel log_level = DismLogErrorsWarningsInfo;
    enum dism_command cmd = CMD_NONE;
    struct str_list feature_names = { 0 }, package_paths = { 0 }, sources = { 0 };
    DismSession session = DISM_SESSION_DEFAULT;
    HRESULT hr = S_OK;
    int i, exit_code = 0;

    if (argc <= 1)
    {
        print_usage();
        return 0;
    }

    for (i = 1; i < argc; i++)
    {
        const WCHAR *arg = argv[i], *val = NULL;

        if (!wcscmp(arg, L"/?") || !wcsicmp(arg, L"/help"))
        {
            print_usage();
            goto cleanup;
        }
        else if (match_switch(arg, L"Online", &val) && !val)
            online = TRUE;
        else if (match_switch(arg, L"Image", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            image_path = val;
        }
        else if (match_switch(arg, L"WinDir", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            win_dir = val;
        }
        else if (match_switch(arg, L"SysDriveDir", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            sys_drive = val;
        }
        else if (match_switch(arg, L"LogPath", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            log_path = val;
        }
        else if (match_switch(arg, L"LogLevel", &val))
        {
            unsigned long lvl;
            WCHAR *end = NULL;
            if (!val || !val[0] || val[0] < '0' || val[0] > '9')
            {
                exit_code = ERROR_INVALID_PARAMETER;
                goto cleanup;
            }
            lvl = wcstoul(val, &end, 10);
            if (!end || *end != 0 || lvl < 1 || lvl > 4)
            {
                exit_code = ERROR_INVALID_PARAMETER;
                goto cleanup;
            }
            log_level = (lvl == 1) ? DismLogErrors : (lvl == 2) ? DismLogErrorsWarnings : DismLogErrorsWarningsInfo;
        }
        else if (match_switch(arg, L"ScratchDir", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            scratch_dir = val;
        }
        else if (match_switch(arg, L"Quiet", &val) && !val)
            quiet = TRUE;
        else if (match_switch(arg, L"NoRestart", &val) && !val)
            norestart = TRUE;
        else if (match_switch(arg, L"English", &val) && !val)
            ;
        else if (match_switch(arg, L"Format", &val))
        {
            if (!val) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            if (!wcsicmp(val, L"Table")) format_table = TRUE;
            else if (!wcsicmp(val, L"List")) format_table = FALSE;
            else { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
        }
        else if (match_switch(arg, L"All", &val) && !val)
            enable_all = TRUE;
        else if (match_switch(arg, L"LimitAccess", &val) && !val)
            limit_access = TRUE;
        else if (match_switch(arg, L"Remove", &val) && !val)
            remove_payload = TRUE;
        else if (match_switch(arg, L"IgnoreCheck", &val) && !val)
            ignore_check = TRUE;
        else if (match_switch(arg, L"PreventPending", &val) && !val)
            prevent_pending = TRUE;
        else if (match_switch(arg, L"FeatureName", &val))
        {
            if (!val || !val[0] || has_inline_feature) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            if (!str_list_add(&feature_names, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
        }
        else if (match_switch(arg, L"PackageName", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            package_name = val;
        }
        else if (match_switch(arg, L"PackagePath", &val))
        {
            if (!val || !val[0] || has_inline_package) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            if (!str_list_add(&package_paths, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
        }
        else if (match_switch(arg, L"Source", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            if (!str_list_add(&sources, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
        }
        else if (match_switch(arg, L"CapabilityName", &val))
        {
            if (!val || !val[0]) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            capability_name = val;
        }
        else if (match_switch(arg, L"Get-Features", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_FEATURES;
        }
        else if (match_switch(arg, L"Get-FeatureInfo", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_FEATURE_INFO;
        }
        else if (match_switch(arg, L"Enable-Feature", &val))
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_ENABLE_FEATURE;
            if (val)
            {
                if (!val[0] || feature_names.count) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
                has_inline_feature = TRUE;
                if (!str_list_add(&feature_names, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
            }
        }
        else if (match_switch(arg, L"Disable-Feature", &val))
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_DISABLE_FEATURE;
            if (val)
            {
                if (!val[0] || feature_names.count) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
                has_inline_feature = TRUE;
                if (!str_list_add(&feature_names, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
            }
        }
        else if (match_switch(arg, L"Get-Packages", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_PACKAGES;
        }
        else if (match_switch(arg, L"Get-PackageInfo", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_PACKAGE_INFO;
        }
        else if (match_switch(arg, L"Add-Package", &val))
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_ADD_PACKAGE;
            if (val)
            {
                if (!val[0] || package_paths.count) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
                has_inline_package = TRUE;
                if (!str_list_add(&package_paths, val)) { exit_code = ERROR_OUTOFMEMORY; goto cleanup; }
            }
        }
        else if (match_switch(arg, L"Remove-Package", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_REMOVE_PACKAGE;
        }
        else if (match_switch(arg, L"Get-Capabilities", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_CAPABILITIES;
        }
        else if (match_switch(arg, L"Get-CapabilityInfo", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_GET_CAPABILITY_INFO;
        }
        else if (match_switch(arg, L"Add-Capability", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_ADD_CAPABILITY;
        }
        else if (match_switch(arg, L"Remove-Capability", &val) && !val)
        {
            if (cmd != CMD_NONE) { exit_code = ERROR_INVALID_PARAMETER; goto cleanup; }
            cmd = CMD_REMOVE_CAPABILITY;
        }
        else
        {
            if (!quiet) fwprintf(stderr, L"Error: 87\n\nThe %s option is unknown.\n", arg);
            exit_code = ERROR_INVALID_PARAMETER;
            goto cleanup;
        }
    }

    if (cmd == CMD_NONE)
    {
        if (!quiet) fwprintf(stderr, L"Error: 87\n\nNo servicing command specified.\n");
        exit_code = ERROR_INVALID_PARAMETER;
        goto cleanup;
    }

    if ((online && image_path) || (!online && !image_path))
    {
        if (!quiet) fwprintf(stderr, L"Error: 87\n\nSpecify either /Online or /Image:<path>.\n");
        exit_code = ERROR_INVALID_PARAMETER;
        goto cleanup;
    }

    if (online && (win_dir || sys_drive))
    {
        if (!quiet) fwprintf(stderr, L"Error: 87\n\n/WinDir and /SysDriveDir cannot be used with /Online.\n");
        exit_code = ERROR_INVALID_PARAMETER;
        goto cleanup;
    }

    if (package_name && package_paths.count)
    {
        if (!quiet) fwprintf(stderr, L"Error: 87\n\nSpecify either /PackageName or /PackagePath, not both.\n");
        exit_code = ERROR_INVALID_PARAMETER;
        goto cleanup;
    }

    hr = DismInitialize(log_level, log_path, scratch_dir);
    if (FAILED(hr))
    {
        exit_code = map_hr_to_exit_code(hr);
        goto cleanup;
    }

    hr = DismOpenSession(online ? DISM_ONLINE_IMAGE : image_path, win_dir, sys_drive, &session);
    if (FAILED(hr))
    {
        exit_code = map_hr_to_exit_code(hr);
        DismShutdown();
        goto cleanup;
    }

    switch (cmd)
    {
    case CMD_GET_FEATURES:
    {
        DismFeature *feats = NULL;
        UINT count = 0, j;
        PCWSTR id = package_name ? package_name : (package_paths.count ? package_paths.items[0] : NULL);
        DismPackageIdentifier id_type = package_name ? DismPackageName :
                                        (package_paths.count ? DismPackagePath : DismPackageNone);
        hr = DismGetFeatures(session, id, id_type, &feats, &count);
        if (SUCCEEDED(hr) && !quiet)
        {
            if (format_table)
                wprintf(L"Feature Name | State\n--------------------\n");
            for (j = 0; j < count; j++)
            {
                if (format_table)
                    wprintf(L"%s | %s\n", feats[j].FeatureName, feature_state_str(feats[j].State));
                else
                    wprintf(L"Feature Name : %s\nState : %s\n\n",
                            feats[j].FeatureName, feature_state_str(feats[j].State));
            }
        }
        DismDelete(feats);
        break;
    }
    case CMD_GET_FEATURE_INFO:
    {
        DismFeatureInfo *info = NULL;
        PCWSTR id = package_name ? package_name : (package_paths.count ? package_paths.items[0] : NULL);
        DismPackageIdentifier id_type = package_name ? DismPackageName :
                                        (package_paths.count ? DismPackagePath : DismPackageNone);
        if (!feature_names.count) { hr = E_INVALIDARG; break; }
        hr = DismGetFeatureInfo(session, feature_names.items[0], id, id_type, &info);
        if (SUCCEEDED(hr) && info && !quiet)
        {
            wprintf(L"Feature Name : %s\nDisplay Name : %s\nDescription : %s\n"
                    L"Restart Required : %s\nState : %s\n",
                    info->FeatureName, info->DisplayName, info->Description,
                    restart_str(info->RestartRequired), feature_state_str(info->FeatureState));
        }
        DismDelete(info);
        break;
    }
    case CMD_ENABLE_FEATURE:
    {
        UINT j;
        BOOL reboot_req = FALSE;
        PCWSTR id = package_name ? package_name : (package_paths.count ? package_paths.items[0] : NULL);
        DismPackageIdentifier id_type = package_name ? DismPackageName :
                                        (package_paths.count ? DismPackagePath : DismPackageNone);
        if (!feature_names.count) { hr = E_INVALIDARG; break; }
        for (j = 0; j < feature_names.count; j++)
        {
            hr = DismEnableFeature(session, feature_names.items[j], id, id_type, limit_access,
                                   sources.items, sources.count, enable_all, NULL, NULL, NULL);
            if (hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED))
                reboot_req = TRUE;
            else if (FAILED(hr))
                break;
        }
        if (SUCCEEDED(hr) && reboot_req)
            hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);
        if ((SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED)) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    }
    case CMD_DISABLE_FEATURE:
    {
        UINT j;
        BOOL reboot_req = FALSE;
        DismPackageInfo *pkg_info = NULL;
        PCWSTR resolved_pkg_name = package_name;

        if (!feature_names.count) { hr = E_INVALIDARG; break; }
        if (!resolved_pkg_name && package_paths.count)
        {
            hr = DismGetPackageInfo(session, package_paths.items[0], DismPackagePath, &pkg_info);
            if (FAILED(hr)) break;
            resolved_pkg_name = pkg_info ? pkg_info->PackageName : NULL;
        }
        for (j = 0; j < feature_names.count; j++)
        {
            hr = DismDisableFeature(session, feature_names.items[j], resolved_pkg_name,
                                    remove_payload, NULL, NULL, NULL);
            if (hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED))
                reboot_req = TRUE;
            else if (FAILED(hr))
                break;
        }
        DismDelete(pkg_info);
        if (SUCCEEDED(hr) && reboot_req)
            hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);
        if ((SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED)) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    }
    case CMD_GET_PACKAGES:
    {
        DismPackage *pkgs = NULL;
        UINT count = 0, j;
        hr = DismGetPackages(session, &pkgs, &count);
        if (SUCCEEDED(hr) && !quiet)
        {
            for (j = 0; j < count; j++)
            {
                wprintf(L"Package Identity : %s\nState : %s\nRelease Type : %s\n\n",
                        pkgs[j].PackageName, package_state_str(pkgs[j].PackageState),
                        release_type_str(pkgs[j].ReleaseType));
            }
        }
        DismDelete(pkgs);
        break;
    }
    case CMD_GET_PACKAGE_INFO:
    {
        DismPackageInfo *info = NULL;
        PCWSTR id = package_name ? package_name : (package_paths.count ? package_paths.items[0] : NULL);
        DismPackageIdentifier id_type = package_name ? DismPackageName :
                                        (package_paths.count ? DismPackagePath : DismPackageNone);
        if (!id) { hr = E_INVALIDARG; break; }
        hr = DismGetPackageInfo(session, id, id_type, &info);
        if (SUCCEEDED(hr) && info && !quiet)
        {
            wprintf(L"Package Identity : %s\nApplicable : %s\nRelease Type : %s\nState : %s\n",
                    info->PackageName, info->Applicable ? L"Yes" : L"No",
                    release_type_str(info->ReleaseType), package_state_str(info->PackageState));
        }
        DismDelete(info);
        break;
    }
    case CMD_ADD_PACKAGE:
    {
        UINT j;
        BOOL reboot_req = FALSE;
        if (!package_paths.count) { hr = E_INVALIDARG; break; }
        for (j = 0; j < package_paths.count; j++)
        {
            hr = DismAddPackage(session, package_paths.items[j], ignore_check,
                                prevent_pending, NULL, NULL, NULL);
            if (hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED))
                reboot_req = TRUE;
            else if (FAILED(hr))
                break;
        }
        if (SUCCEEDED(hr) && reboot_req)
            hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);
        if ((SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED)) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    }
    case CMD_REMOVE_PACKAGE:
    {
        PCWSTR id = package_name ? package_name : (package_paths.count ? package_paths.items[0] : NULL);
        DismPackageIdentifier id_type = package_name ? DismPackageName :
                                        (package_paths.count ? DismPackagePath : DismPackageNone);
        if (!id) { hr = E_INVALIDARG; break; }
        hr = DismRemovePackage(session, id, id_type, NULL, NULL, NULL);
        if (SUCCEEDED(hr) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    }
    case CMD_GET_CAPABILITIES:
    {
        DismCapability *caps = NULL;
        UINT count = 0, j;
        hr = DismGetCapabilities(session, &caps, &count);
        if (SUCCEEDED(hr) && !quiet)
        {
            for (j = 0; j < count; j++)
                wprintf(L"Capability Identity : %s\nState : %s\n\n",
                        caps[j].Name, package_state_str(caps[j].State));
        }
        DismDelete(caps);
        break;
    }
    case CMD_GET_CAPABILITY_INFO:
    {
        DismCapabilityInfo *info = NULL;
        if (!capability_name) { hr = E_INVALIDARG; break; }
        hr = DismGetCapabilityInfo(session, capability_name, &info);
        if (SUCCEEDED(hr) && info && !quiet)
        {
            wprintf(L"Capability Identity : %s\nName : %s\nState : %s\nDisplay Name : %s\nDescription : %s\n",
                    info->Name, info->Name, package_state_str(info->State),
                    info->DisplayName, info->Description);
        }
        DismDelete(info);
        break;
    }
    case CMD_ADD_CAPABILITY:
        if (!capability_name) { hr = E_INVALIDARG; break; }
        hr = DismAddCapability(session, capability_name, limit_access,
                               sources.items, sources.count, NULL, NULL, NULL);
        if (SUCCEEDED(hr) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    case CMD_REMOVE_CAPABILITY:
        if (!capability_name) { hr = E_INVALIDARG; break; }
        hr = DismRemoveCapability(session, capability_name, NULL, NULL, NULL);
        if (SUCCEEDED(hr) && !quiet)
            wprintf(L"The operation completed successfully.\n");
        break;
    default:
        hr = E_INVALIDARG;
        break;
    }

    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED) && !quiet)
    {
        DismString *err_msg = NULL;
        if (DismGetLastErrorMessage(&err_msg) == S_OK && err_msg && err_msg->Value)
            fwprintf(stderr, L"Error: %#lx\n%s\n", (unsigned long)hr, err_msg->Value);
        else
            fwprintf(stderr, L"Error: %#lx\n", (unsigned long)hr);
        DismDelete(err_msg);
    }

    (void)norestart;
    exit_code = map_hr_to_exit_code(hr);
    DismCloseSession(session);
    DismShutdown();

cleanup:
    free(feature_names.items);
    free(package_paths.items);
    free(sources.items);
    return exit_code;
}
