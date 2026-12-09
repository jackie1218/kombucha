/* WinRT Windows.ApplicationModel Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#ifndef __WINE_WINDOWS_APPLICATIONMODEL_PRIVATE_H
#define __WINE_WINDOWS_APPLICATIONMODEL_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "appmodel.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_System
#include "windows.applicationmodel.h"

/* mrmcorer.dll delay-imported helper */
HRESULT WINAPI ResourceManagerQueueGetString(PCWSTR resource_ref, PCWSTR package_full_name,
                                             PCWSTR qualifier_overrides, PWSTR out_buf,
                                             SIZE_T out_buf_chars, SIZE_T *out_required_chars);

struct appmodel_package_data
{
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *publisher_id;
    WCHAR *resource_id;
    WCHAR *full_name;
    WCHAR *family_name;
    WCHAR *installed_path;
    WCHAR *display_name;
    WCHAR *publisher_display_name;
    WCHAR *description;
    WCHAR *logo_rel;
    PackageVersion version;
    ProcessorArchitecture arch;
    boolean is_framework;
    boolean is_resource_pkg;
    boolean is_bundle;
    boolean is_dev_mode;

    /* Active <Application> metadata */
    WCHAR *app_id;
    WCHAR *aumid;
    WCHAR *app_display_name;
    WCHAR *app_description;
    WCHAR *app_logo_rel;
    WCHAR **file_exts;
    UINT32 num_file_exts;
};

extern IActivationFactory *package_factory;
extern IActivationFactory *design_mode_factory;
extern IActivationFactory *app_info_factory;
extern LONG model_module_ref;

/* Shared helpers in package.c */
HRESULT appmodel_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);
void appmodel_package_data_free(struct appmodel_package_data *data);
HRESULT appmodel_load_current_package(struct appmodel_package_data *out);
HRESULT appmodel_resolve_ms_resource(const WCHAR *raw, const WCHAR *pkg_full_name, WCHAR **out);
HRESULT appmodel_create_uri_for_file(const WCHAR *pkg_root, const WCHAR *rel_path,
                                     IUriRuntimeClass **out);
HRESULT appmodel_create_logo_stream_ref(const WCHAR *pkg_root, const WCHAR *rel_path,
                                        IRandomAccessStreamReference **out);
HRESULT appmodel_create_package_from_data(const struct appmodel_package_data *data, IPackage **out);
HRESULT appmodel_create_storage_folder_for_path(const WCHAR *path, IStorageFolder **out);

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

#endif
