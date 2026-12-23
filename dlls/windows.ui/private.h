/* WinRT Windows.UI Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#ifndef __WINE_WINDOWS_UI_PRIVATE_H
#define __WINE_WINDOWS_UI_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winstring.h"

#include "activation.h"
#include "roapi.h"
#include "weakreference.h"
#include "corewindow.h"

#include "wine/list.h"

#define WIDL_using_Windows_Devices_Input
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.foundation.h"
#include "windows.devices.input.h"
#include "windows.system.h"
#include "windows.ui.h"
#include "windows.ui.core.h"
#include "windows.ui.input.h"
#include "windows.ui.viewmanagement.h"

#include "dispatcherqueue.h"

#define WM_CW_DISPATCH_WORK (WM_APP + 10)

/* Internal COM interface on CoreWindow factory used by twinapi.appcore CoreApplication::Run */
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

extern HINSTANCE windows_ui_hinst;
extern IActivationFactory *accessibilitysettings_factory;
extern IActivationFactory *uisettings_factory;
extern IActivationFactory *uiviewsettings_factory;
extern IActivationFactory *inputpane_factory;
extern IActivationFactory *corewindow_factory;
extern IActivationFactory *corecursor_factory;
extern IActivationFactory *mouse_capabilities_factory;
extern IActivationFactory *keyboard_capabilities_factory;
extern IActivationFactory *touch_capabilities_factory;
extern IActivationFactory *pointer_device_factory;
extern IActivationFactory *mouse_device_factory;

struct core_dispatcher;

HRESULT core_dispatcher_create( DWORD owner_tid, HWND hwnd, struct core_dispatcher **out );
ICoreDispatcher *core_dispatcher_iface( struct core_dispatcher *dispatcher );
void core_dispatcher_set_hwnd( struct core_dispatcher *dispatcher, HWND hwnd );
void core_dispatcher_process_pending( struct core_dispatcher *dispatcher );
void core_dispatcher_stop( struct core_dispatcher *dispatcher );
void core_dispatcher_close( struct core_dispatcher *dispatcher );
void core_dispatcher_fire_accelerator_key( struct core_dispatcher *dispatcher,
                                           CoreAcceleratorKeyEventType type,
                                           VirtualKey key,
                                           const CorePhysicalKeyStatus *status );

HRESULT core_cursor_create( CoreCursorType type, UINT32 id, ICoreCursor **out );
HCURSOR core_cursor_get_hcursor( ICoreCursor *cursor );
HRESULT pointer_device_create( PointerDeviceType type, IPointerDevice **out );

BOOL corewindow_tls_init( void );
void corewindow_tls_free( void );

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
