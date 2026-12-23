/*
 * Copyright 2026 Vibhav Pant for CodeWeavers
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

#ifndef __WPNAPPS_PRIVATE_H
#define __WPNAPPS_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#define WINDOWS_FOUNDATION_UNIVERSALAPICONTRACT_VERSION 0xf0000

#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <objbase.h>
#include <roapi.h>
#include <winstring.h>
#include <activation.h>

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Data_Xml_Dom
#define WIDL_using_Windows_System
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Popups
#define WIDL_using_Windows_UI_Notifications
#define WIDL_using_Windows_UI_StartScreen
#include <windows.foundation.h>
#include <windows.data.xml.dom.h>
#include <windows.system.h>
#include <windows.applicationmodel.core.h>
#include <windows.ui.h>
#include <windows.ui.popups.h>
#include <windows.ui.notifications.h>
#include <windows.ui.startscreen.h>

#include <wine/debug.h>

extern const IID wpnapps_iid_IReferenceTracker;

extern IActivationFactory *toast_manager_factory;
extern IActivationFactory *toast_manager_for_user_factory;
extern IActivationFactory *toast_notification_factory;
extern IActivationFactory *scheduled_toast_factory;
extern IActivationFactory *notification_data_factory;

extern IActivationFactory *badge_manager_factory;
extern IActivationFactory *badge_manager_for_user_factory;
extern IActivationFactory *badge_notification_factory;
extern IActivationFactory *tile_manager_factory;
extern IActivationFactory *tile_manager_for_user_factory;
extern IActivationFactory *tile_notification_factory;
extern IActivationFactory *scheduled_tile_factory;

extern IActivationFactory *start_screen_manager_factory;
extern IActivationFactory *secondary_tile_factory;

HRESULT wpnapps_alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids );
HRESULT wpnapps_create_xml_document( const WCHAR *xml, IXmlDocument **out );
HRESULT wpnapps_create_async_op_bool( boolean value, HRESULT status_hr, __FIAsyncOperation_1_boolean **out );
HRESULT wpnapps_create_async_op_iface( REFIID op_iid, const WCHAR *class_name, IUnknown *value,
                                       HRESULT status_hr, void **out );
HRESULT wpnapps_create_vector_view_iface( REFIID view_iid, REFIID iterable_iid, REFIID iter_iid,
                                          const WCHAR *class_name, IUnknown *const *items, UINT32 count,
                                          void **out );
HRESULT wpnapps_create_string_map( __FIMap_2_HSTRING_HSTRING **out );
HRESULT wpnapps_create_timespan_ref( TimeSpan value, __FIReference_1_TimeSpan **out );
HRESULT wpnapps_hstring_replace( HSTRING *slot, HSTRING value );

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

#endif /* __WPNAPPS_PRIVATE_H */
