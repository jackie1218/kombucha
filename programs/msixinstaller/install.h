/*
 * AppX / MSIX / MSIXBundle installation engine
 *
 * Copyright 2026 Kombucha Project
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

#ifndef __MSIXINSTALLER_INSTALL_H
#define __MSIXINSTALLER_INSTALL_H

#include <windows.h>
#include "manifest.h"

#define APPX_REG_PACKAGES_KEY   L"Software\\Wine\\AppX\\Packages"
#define UNINSTALL_REG_KEY       L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
#define APP_PATHS_REG_KEY       L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths"

typedef void (*msix_progress_cb)(void *ctx, const WCHAR *status, int percent);

struct msix_package_summary
{
    WCHAR  source_path[MAX_PATH];
    BOOL   is_bundle;
    BOOL   is_msix;
    BOOL   is_loose_manifest;
    BOOL   already_installed;

    WCHAR  bundle_full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR  selected_inner_name[MAX_PATH];

    WCHAR  full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR  family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    WCHAR  publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1];
    WCHAR  install_dir[MAX_PATH];
    WCHAR  primary_exe[MAX_PATH];
    WCHAR  primary_app_id[PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH];
    WCHAR  display_name[256];
    WCHAR  publisher_display_name[256];
    WCHAR  version_str[64];
    WCHAR  arch_str[32];

    struct bundle_manifest bundle;
    struct appx_manifest   manifest;
};

struct msix_installed_entry
{
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    WCHAR display_name[256];
    WCHAR version[64];
    WCHAR arch[32];
    WCHAR install_dir[MAX_PATH];
    WCHAR executable[MAX_PATH];
    BOOL  is_msix;
    BOOL  is_bundle;
};

void    msix_free_summary(struct msix_package_summary *summary);
HRESULT msix_inspect_package(const WCHAR *path, UINT32 target_arch, BOOL exact_arch,
                             struct msix_package_summary *summary);
HRESULT msix_install_package(const WCHAR *path, UINT32 target_arch, BOOL exact_arch,
                             msix_progress_cb progress_cb, void *progress_ctx,
                             struct msix_package_summary *summary_out);
HRESULT msix_uninstall_package(const WCHAR *full_name, BOOL preserve_app_data);
HRESULT msix_list_installed_packages(struct msix_installed_entry **entries_out, size_t *count_out);
HRESULT msix_launch_installed_app(const struct msix_package_summary *summary);

#endif /* __MSIXINSTALLER_INSTALL_H */
