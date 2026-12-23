/*
 * Microsoft Store Install Service (InstallService.dll) private definitions
 *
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

#ifndef __WINE_INSTALLSERVICE_PRIVATE_H
#define __WINE_INSTALLSERVICE_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "winsvc.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Management_Deployment
#include "windows.management.deployment.h"
#define WIDL_using_Windows_ApplicationModel_Store_Preview_InstallControl
#include "windows.applicationmodel.store.preview.installcontrol.h"

#include "wine/list.h"

extern LONG installservice_module_ref;

static inline void installservice_lock_module(void)
{
    InterlockedIncrement(&installservice_module_ref);
}

static inline void installservice_unlock_module(void)
{
    InterlockedDecrement(&installservice_module_ref);
}

/* Shared COM/WinRT helpers (main.c) */
HRESULT installservice_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);

/* Service & persistent state helpers (service.c) */
void installservice_ensure_state_initialized(void);
HRESULT installservice_read_auto_update_setting(AutoUpdateSetting *value);
HRESULT installservice_write_auto_update_setting(AutoUpdateSetting value);

/* Activation factories */
extern IActivationFactory *app_install_manager_factory;
extern IActivationFactory *app_install_options_factory;
extern IActivationFactory *app_update_options_factory;

/* Async operations (async.c) */
HRESULT async_op_boolean_create(boolean value, HRESULT error_code, IAsyncOperation_boolean **out);
HRESULT async_op_item_create(IAppInstallItem *item, HRESULT error_code, IAsyncOperation_AppInstallItem **out);
HRESULT async_op_items_create(IVectorView_AppInstallItem *items, HRESULT error_code,
                              IAsyncOperation_IVectorView_AppInstallItem **out);
HRESULT async_op_entitlement_create(IGetEntitlementResult *result, HRESULT error_code,
                                    IAsyncOperation_GetEntitlementResult **out);

/* VectorView / Iterable / Iterator for AppInstallItem (vector.c) */
HRESULT item_vector_view_create(IAppInstallItem **items, UINT32 count,
                                IVectorView_AppInstallItem **out);

/* AppInstallItem, AppInstallStatus, EventArgs, GetEntitlementResult (item.c) */
struct app_install_manager;

struct app_install_item_params
{
    HSTRING product_id;
    HSTRING package_family_name;
    AppInstallType install_type;
    boolean is_user_initiated;
    IUser *user;
    IAppInstallOptions *options;
};

HRESULT app_install_status_create(AppInstallState state, UINT64 download_size, UINT64 bytes_downloaded,
                                  DOUBLE percent_complete, HRESULT error_code, IUser *user,
                                  boolean ready_for_launch, boolean is_staged,
                                  IAppInstallStatus **out);

HRESULT app_install_item_create(struct app_install_manager *owner,
                                const struct app_install_item_params *params,
                                IAppInstallItem **out);
void app_install_item_detach_owner(IAppInstallItem *item);
boolean app_install_item_matches_product(IAppInstallItem *item, HSTRING product_id);
void app_install_item_get_product_id_copy(IAppInstallItem *item, WCHAR *buf, size_t cap);
void app_install_item_set_package_family_name(IAppInstallItem *item, const WCHAR *pfn);
boolean app_install_item_update_progress(IAppInstallItem *item, AppInstallState state,
                                         UINT64 dl_size, UINT64 bytes_dl, DOUBLE pct,
                                         HRESULT error_code, boolean ready_for_launch,
                                         boolean also_completed);
AppInstallState app_install_item_get_state(IAppInstallItem *item);
boolean app_install_item_wait_if_paused(IAppInstallItem *item, DWORD delay_ms);
void app_install_item_set_abort_handle(IAppInstallItem *item, void *handle);
boolean app_install_item_take_abort_handle(IAppInstallItem *item, void *handle);
void app_install_item_attach_worker(IAppInstallItem *item, HANDLE thread, DWORD tid);
void app_install_item_clear_worker(IAppInstallItem *item, DWORD tid);

/* Background download & MSIX install worker (worker.c) */
void app_install_item_start_worker(IAppInstallItem *item);

HRESULT app_install_manager_item_event_args_create(IAppInstallItem *item,
                                                   IAppInstallManagerItemEventArgs **out);

HRESULT get_entitlement_result_create(GetEntitlementStatus status, boolean is_already_owned,
                                      const WCHAR *order_id, const WCHAR *sku_id,
                                      const WCHAR *availability_id,
                                      IGetEntitlementResult **out);

/* Manager internal notifications (manager.c) */
void app_install_manager_notify_item_status_changed(struct app_install_manager *manager,
                                                    IAppInstallItem *item);
void app_install_manager_notify_item_completed(struct app_install_manager *manager,
                                               IAppInstallItem *item);

/* Standard IInspectable forwarding macro (matching dlls/windows.applicationmodel/private.h) */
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

#endif /* __WINE_INSTALLSERVICE_PRIVATE_H */
