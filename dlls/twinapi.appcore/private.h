/*
 * Copyright 2023 Rémi Bernon for CodeWeavers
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
#include <stddef.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"

#define COBJMACROS
#include "winstring.h"
#include "appnotify.h"
#include "activation.h"
#include "roapi.h"
#include "weakreference.h"
#include "shlobj.h"
#include "corewindow.h"

#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Security_ExchangeActiveSyncProvisioning
#define WIDL_using_Windows_System_Profile
#define WIDL_using_Windows_System_UserProfile
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_ViewManagement
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_ApplicationModel_DataTransfer
#define WIDL_using_Windows_ApplicationModel_Preview_Holographic
#define WIDL_using_Windows_ApplicationModel_UserActivities
#include "windows.foundation.h"
#include "windows.security.credentials.h"
#include "windows.storage.streams.h"
#include "windows.system.h"
#include "windows.security.exchangeactivesyncprovisioning.h"
#include "windows.system.profile.h"
#include "windows.system.userprofile.h"
#include "windows.ui.h"
#include "windows.ui.core.h"
#include "windows.ui.viewmanagement.h"
#include "windows.applicationmodel.activation.h"
#include "windows.applicationmodel.core.h"
#include "windows.applicationmodel.datatransfer.h"
#include "windows.applicationmodel.preview.holographic.h"
#include "windows.applicationmodel.useractivities.h"

#include "dispatcherqueue.h"
#include "wine/debug.h"

/* Internal COM interface on Windows.UI.Core.CoreWindow factory */
DEFINE_GUID(IID_IWineCoreWindowFactory, 0xc5b7d210, 0x9f4e, 0x4b3a, 0x8c, 0x21, 0x6e, 0x9a, 0x4f, 0x7d, 0x3e, 0x11);

typedef struct IWineCoreWindowFactory IWineCoreWindowFactory;
typedef struct IWineCoreWindowFactoryVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IWineCoreWindowFactory *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IWineCoreWindowFactory *This );
    ULONG (STDMETHODCALLTYPE *Release)( IWineCoreWindowFactory *This );
    HRESULT (STDMETHODCALLTYPE *CreateForCurrentThread)( IWineCoreWindowFactory *This, INT32 width, INT32 height, ICoreWindow **window );
} IWineCoreWindowFactoryVtbl;

struct IWineCoreWindowFactory
{
    const IWineCoreWindowFactoryVtbl *lpVtbl;
};

/* Windows.ApplicationModel.Activation.ILaunchActivatedEventArgs */
DEFINE_GUID(IID_ILaunchActivatedEventArgs_local, 0xfbc93e26, 0xa14a, 0x4b4f, 0x82, 0xb0, 0x33, 0xbe, 0xd9, 0x20, 0xaf, 0x52);

typedef struct ILaunchActivatedEventArgs_local ILaunchActivatedEventArgs_local;
typedef struct ILaunchActivatedEventArgs_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ILaunchActivatedEventArgs_local *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( ILaunchActivatedEventArgs_local *This );
    ULONG (STDMETHODCALLTYPE *Release)( ILaunchActivatedEventArgs_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ILaunchActivatedEventArgs_local *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ILaunchActivatedEventArgs_local *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ILaunchActivatedEventArgs_local *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *get_Arguments)( ILaunchActivatedEventArgs_local *This, HSTRING *value );
    HRESULT (STDMETHODCALLTYPE *get_TileId)( ILaunchActivatedEventArgs_local *This, HSTRING *value );
} ILaunchActivatedEventArgs_localVtbl;

struct ILaunchActivatedEventArgs_local
{
    const ILaunchActivatedEventArgs_localVtbl *lpVtbl;
};

extern IActivationFactory *application_view_factory;
extern IActivationFactory *application_view_switcher_factory;
extern IActivationFactory *client_device_information_factory;
extern IActivationFactory *analytics_info_factory;
extern IActivationFactory *advertising_manager_factory;
extern IActivationFactory *core_application_factory;
extern IActivationFactory *data_transfer_manager_statics_factory;
extern IActivationFactory *share_ui_options_factory;
extern IActivationFactory *share_provider_factory;
extern IActivationFactory *user_activity_channel_factory;
extern IActivationFactory *user_activity_request_manager_factory;
extern IActivationFactory *holographic_application_preview_factory;
extern IActivationFactory *jumplist_factory;
extern IActivationFactory *jumplist_item_factory;

BOOL core_application_tls_init( void );
void core_application_tls_free( void );
void application_view_get_launch_prefs( ApplicationViewWindowingMode *mode, Size *size );
HRESULT twinapi_create_completed_async_bool( boolean value, IAsyncOperation_boolean **out );
HRESULT twinapi_create_completed_async_action( HRESULT hr_result, IAsyncAction **out );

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

struct twinapi_weak_ref;
HRESULT twinapi_weak_ref_get( struct twinapi_weak_ref **slot, IUnknown *target, IWeakReference **out );
void twinapi_weak_ref_invalidate( struct twinapi_weak_ref **slot );
