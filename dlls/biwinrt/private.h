/*
 * Background Infrastructure WinRT Client - Private Header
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

#ifndef __WINE_BIWINRT_PRIVATE_H
#define __WINE_BIWINRT_PRIVATE_H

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

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Background
#include "windows.foundation.h"
#include "windows.applicationmodel.activation.h"
#include "windows.applicationmodel.background.h"

extern LONG biwinrt_module_ref;

extern IActivationFactory *background_task_builder_factory;
extern IActivationFactory *background_task_registration_factory;
extern IActivationFactory *background_task_registration_group_factory;
extern IActivationFactory *push_notification_trigger_factory;

HRESULT biwinrt_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);
HRESULT biwinrt_create_hstring(const WCHAR *str, HSTRING *out);
HRESULT biwinrt_dup_hstring(HSTRING src, HSTRING *out);

struct biwinrt_guid_map_entry
{
    GUID key;
    IBackgroundTaskRegistration *value;
};

HRESULT biwinrt_guid_map_view_create(REFIID iid_map, REFIID iid_iter, REFIID iid_it, REFIID iid_kvp,
        const struct biwinrt_guid_map_entry *entries, UINT32 count, void **out);

struct biwinrt_hstring_map_entry
{
    HSTRING key;
    IBackgroundTaskRegistrationGroup *value;
};

HRESULT biwinrt_hstring_map_view_create(const struct biwinrt_hstring_map_entry *entries,
        UINT32 count, IMapView_HSTRING_BackgroundTaskRegistrationGroup **out);

HRESULT biwinrt_deferral_create(IBackgroundTaskDeferral **out);
HRESULT biwinrt_completed_args_create(const GUID *instance_id, HRESULT result,
        IBackgroundTaskCompletedEventArgs **out);
HRESULT biwinrt_progress_args_create(const GUID *instance_id, UINT32 progress,
        IBackgroundTaskProgressEventArgs **out);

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
