/* WinRT Windows.AccountsControl.dll Implementation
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

#ifndef __WINE_WINDOWS_ACCOUNTSCONTROL_PRIVATE_H
#define __WINE_WINDOWS_ACCOUNTSCONTROL_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI_Popups
#define WIDL_using_Windows_UI_ApplicationSettings
#include "windows.foundation.h"
#include "windows.security.credentials.h"
#include "windows.system.h"
#include "windows.ui.popups.h"
#include "windows.ui.applicationsettings.h"

/* NativeAOT / XAML IReferenceTracker IID - MUST return E_NOINTERFACE */
static const GUID IID_IReferenceTracker_ac =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

/* COM Desktop Interop IAccountsSettingsPaneInterop {d3ee12ad-3865-4362-9746-b75a682df0e6} */
DEFINE_GUID( IID_IAccountsSettingsPaneInterop, 0xd3ee12ad, 0x3865, 0x4362, 0x97, 0x46, 0xb7, 0x5a, 0x68, 0x2d, 0xf0, 0xe6 );

typedef struct IAccountsSettingsPaneInterop IAccountsSettingsPaneInterop;

typedef struct IAccountsSettingsPaneInteropVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAccountsSettingsPaneInterop *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAccountsSettingsPaneInterop *This );
    ULONG (STDMETHODCALLTYPE *Release)( IAccountsSettingsPaneInterop *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAccountsSettingsPaneInterop *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAccountsSettingsPaneInterop *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAccountsSettingsPaneInterop *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *GetForWindow)( IAccountsSettingsPaneInterop *This, HWND appWindow, REFIID riid, void **accountsSettingsPane );
    HRESULT (STDMETHODCALLTYPE *ShowManageAccountsForWindowAsync)( IAccountsSettingsPaneInterop *This, HWND appWindow, REFIID riid, void **asyncAction );
    HRESULT (STDMETHODCALLTYPE *ShowAddAccountForWindowAsync)( IAccountsSettingsPaneInterop *This, HWND appWindow, REFIID riid, void **asyncAction );
} IAccountsSettingsPaneInteropVtbl;

struct IAccountsSettingsPaneInterop
{
    const IAccountsSettingsPaneInteropVtbl *lpVtbl;
};

extern IActivationFactory *accounts_settings_pane_factory;
extern IActivationFactory *web_account_command_factory;
extern IActivationFactory *web_account_provider_command_factory;
extern IActivationFactory *credential_command_factory;
extern IActivationFactory *settings_command_factory;
extern IActivationFactory *settings_pane_factory;

BOOL accounts_pane_tls_init( void );
void accounts_pane_tls_free( void );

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
