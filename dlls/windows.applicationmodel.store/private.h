/*
 * WinRT Windows.ApplicationModel.Store Implementation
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

#ifndef __WINE_WINDOWS_APPLICATIONMODEL_STORE_PRIVATE_H
#define __WINE_WINDOWS_APPLICATIONMODEL_STORE_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "appmodel.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#include "robuffer.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_ApplicationModel
#include "windows.applicationmodel.h"
#define WIDL_using_Windows_ApplicationModel_Store
#define WIDL_using_Windows_ApplicationModel_Store_LicenseManagement
#define WIDL_using_Windows_ApplicationModel_Store_Preview
#include "windows.applicationmodel.store.h"
#define WIDL_using_Windows_Services_Store
#include "windows.services.store.h"

/* Clipc.dll imports */
HRESULT WINAPI ClipOpen(HANDLE *handle);
HRESULT WINAPI ClipClose(HANDLE handle);
HRESULT WINAPI ClipInstallLicense(HANDLE handle, const BYTE *license, DWORD size, void *arg4, void *arg5);
HRESULT WINAPI ClipGetQueryResults(HANDLE handle, LPCWSTR content_id, DWORD *satisfied, void *arg4);
HRESULT WINAPI ClipGetIsAppLicensed(LPCWSTR pfn, void *arg2, void *arg3, void *arg4,
        void *arg5, BOOL *is_licensed, void *arg7);
HRESULT WINAPI ClipRefreshLicense(HANDLE handle, void *arg2);

/* LicenseManagerApi.dll imports */
HRESULT WINAPI Reset(void);
HRESULT WINAPI EnsureStoreLicenseForOptionalPackageUsage(LPCWSTR main_pfn, LPCWSTR optional_pfn, void *arg3);
HRESULT WINAPI OptionalPackageRundownNotificationForStoreLicense(LPCWSTR main_pfn, LPCWSTR optional_pfn);

extern LONG store_module_ref;

/* Activation factories */
extern IActivationFactory *store_configuration_factory;
extern IActivationFactory *web_auth_helper_factory;
extern IActivationFactory *license_manager_factory;
extern IActivationFactory *store_context_factory;
extern IActivationFactory *store_purchase_properties_factory;
extern IActivationFactory *store_package_install_options_factory;
extern IActivationFactory *store_product_options_factory;
extern IActivationFactory *store_request_helper_factory;
extern IActivationFactory *current_app_factory;
extern IActivationFactory *product_purchase_display_properties_factory;
extern IActivationFactory *store_preview_factory;

/* Common helpers in main.c */
HRESULT store_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);
HRESULT store_create_hstring_from_wstr(const WCHAR *str, HSTRING *out);
HRESULT store_dup_hstring(HSTRING src, HSTRING *out);
HRESULT store_get_current_pfn(WCHAR *buf, UINT32 *len);

/* Async helpers in async.c */
HRESULT store_async_action_create(HRESULT hr_res, IAsyncAction **out);
HRESULT store_async_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out);
HRESULT store_async_hstring_create(HRESULT hr_res, HSTRING result, IAsyncOperation_HSTRING **out);
HRESULT store_async_bool_create(HRESULT hr_res, boolean result, IAsyncOperation_boolean **out);
HRESULT store_async_uint32_create(REFIID iid_op, HRESULT hr_res, UINT32 result, void **out);
HRESULT store_async_progress_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out);

/* Collection & reference helpers in async.c */
HRESULT store_ref_uint32_create(UINT32 value, IReference_UINT32 **out);

HRESULT store_vector_view_obj_create(REFIID iid_vec, REFIID iid_iter, REFIID iid_it,
        IUnknown * const *items, UINT32 count, void **out);
HRESULT store_vector_view_uint32_create(REFIID iid_vec, REFIID iid_iter, REFIID iid_it,
        const UINT32 *items, UINT32 count, void **out);
HRESULT store_vector_view_hstring_create(const HSTRING *items, UINT32 count, IVectorView_HSTRING **out);
HRESULT store_vector_hstring_create(IVector_HSTRING **out);
HRESULT store_vector_view_update_status_create(const StorePackageUpdateStatus *items, UINT32 count,
        IVectorView_StorePackageUpdateStatus **out);

struct store_map_entry
{
    HSTRING key;
    IUnknown *value;
};

HRESULT store_map_view_obj_create(REFIID iid_map, REFIID iid_iter, REFIID iid_it, REFIID iid_kvp,
        const struct store_map_entry *entries, UINT32 count, void **out);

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
