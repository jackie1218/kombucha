/*
 * AppX / MSIX / Bundle XML manifest parser for msixinstaller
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

#ifndef __MSIXINSTALLER_MANIFEST_H
#define __MSIXINSTALLER_MANIFEST_H

#include <stdint.h>
#include <windows.h>
#include <appmodel.h>

#define MSIX_MAX_BUNDLE_PACKAGES 128
#define MSIX_MAX_APPLICATIONS    64
#define MSIX_MAX_DEPENDENCIES    64
#define MSIX_MAX_PROTOCOLS       64
#define MSIX_MAX_FILE_TYPES      64
#define MSIX_MAX_ALIASES         32
#define MSIX_MAX_COM_CLASSES     128
#define MSIX_MAX_PROXY_STUBS     64
#define MSIX_MAX_PROXY_IFACES    256
#define MSIX_MAX_SERVICES        32

struct bundle_package_item
{
    WCHAR   *type;          /* "application", "resource", etc. */
    WCHAR   *version;
    WCHAR   *arch_str;      /* "x64", "x86", "arm64", "arm", "neutral" */
    UINT32   arch;          /* PROCESSOR_ARCHITECTURE_* */
    WCHAR   *filename;      /* Inner .msix/.appx entry name in bundle */
    WCHAR   *resource_id;
    uint64_t offset;
    uint64_t size;
    WCHAR   *first_language; /* First <Resource Language="..."/> if resource package */
    BOOL     has_en_us;
    BOOL     has_scale;
};

struct bundle_manifest
{
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *version;
    struct bundle_package_item *packages;
    size_t package_count;
};

struct appx_application
{
    WCHAR *id;
    WCHAR *executable;
    WCHAR *entry_point;
    WCHAR *display_name;
    WCHAR *description;
    WCHAR *logo;
    BOOL   hide_in_app_list;
    WCHAR *protocols[MSIX_MAX_PROTOCOLS];
    size_t protocol_count;
    WCHAR *file_types[MSIX_MAX_FILE_TYPES];
    size_t file_type_count;
    WCHAR *aliases[MSIX_MAX_ALIASES];
    size_t alias_count;
};

struct appx_dependency
{
    WCHAR *name;
    WCHAR *min_version;
    WCHAR *publisher;
};

struct appx_com_class
{
    WCHAR *clsid;
    WCHAR *executable;
    WCHAR *arguments;
    WCHAR *display_name;
};

struct appx_proxy_stub
{
    WCHAR *clsid;
    WCHAR *path;
};

struct appx_proxy_iface
{
    WCHAR *iid;
    WCHAR *clsid;
    WCHAR *name;
};

struct appx_service
{
    WCHAR *name;
    WCHAR *executable;
    WCHAR *arguments;
    WCHAR *startup_type;
    WCHAR *start_account;
    WCHAR *display_name;
};

struct appx_manifest
{
    WCHAR          *name;
    WCHAR          *publisher;
    WCHAR          *version_str;
    PACKAGE_VERSION version;
    WCHAR          *arch_str;
    UINT32          arch;
    WCHAR          *resource_id;

    WCHAR          *display_name;
    WCHAR          *publisher_display_name;
    WCHAR          *description;
    WCHAR          *logo;
    BOOL            is_framework;
    BOOL            is_resource_package;

    struct appx_application apps[MSIX_MAX_APPLICATIONS];
    size_t          app_count;

    struct appx_dependency deps[MSIX_MAX_DEPENDENCIES];
    size_t          dep_count;

    struct appx_com_class com_classes[MSIX_MAX_COM_CLASSES];
    size_t          com_class_count;

    struct appx_proxy_stub proxy_stubs[MSIX_MAX_PROXY_STUBS];
    size_t          proxy_stub_count;

    struct appx_proxy_iface proxy_ifaces[MSIX_MAX_PROXY_IFACES];
    size_t          proxy_iface_count;

    struct appx_service services[MSIX_MAX_SERVICES];
    size_t          service_count;
};

UINT32       msix_arch_from_string(const WCHAR *str);
const WCHAR *msix_arch_to_string(UINT32 arch);
UINT32       msix_get_native_arch(void);
BOOL         msix_parse_version(const WCHAR *str, PACKAGE_VERSION *ver);

HRESULT msix_parse_bundle_manifest(const BYTE *raw, size_t raw_size, struct bundle_manifest *out);
void    msix_free_bundle_manifest(struct bundle_manifest *bm);

HRESULT msix_parse_appx_manifest(const BYTE *raw, size_t raw_size, struct appx_manifest *out);
void    msix_free_appx_manifest(struct appx_manifest *am);

/* Returns index into bm->packages or -1 if no compatible application package exists. */
int msix_select_bundle_app(const struct bundle_manifest *bm, UINT32 target_arch, BOOL exact_arch);

#endif /* __MSIXINSTALLER_MANIFEST_H */
