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

#include "initguid.h"
#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

HINSTANCE windows_ui_hinst;

HRESULT CDECL CreateControlInput( REFIID riid, void **out )
{
    FIXME( "riid %s, out %p stub!\n", debugstr_guid(riid), out );

    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT CDECL CreateControlInputEx( IUnknown *parent, REFIID riid, void **out )
{
    FIXME( "parent %p, riid %s, out %p stub!\n", parent, debugstr_guid(riid), out );

    if (!parent || !out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetWindowFromWindowId( WindowId window_id, HWND *hwnd )
{
    TRACE( "window_id %I64x, hwnd %p.\n", window_id.Value, hwnd );

    if (!hwnd) return E_POINTER;
    *hwnd = (HWND)(INT_PTR)(INT32)window_id.Value;
    return S_OK;
}

HRESULT WINAPI GetWindowIdFromWindow( HWND hwnd, WindowId *window_id )
{
    TRACE( "hwnd %p, window_id %p.\n", hwnd, window_id );

    if (!window_id) return E_POINTER;
    window_id->Value = (UINT64)(INT64)(INT32)(INT_PTR)hwnd;
    return S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_AccessibilitySettings ))
        IActivationFactory_QueryInterface( accessibilitysettings_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_UISettings ))
        IActivationFactory_QueryInterface( uisettings_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_UIViewSettings ))
        IActivationFactory_QueryInterface( uiviewsettings_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_ViewManagement_InputPane ))
        IActivationFactory_QueryInterface( inputpane_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_Core_CoreWindow ))
        IActivationFactory_QueryInterface( corewindow_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_UI_Core_CoreCursor ))
        IActivationFactory_QueryInterface( corecursor_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Input_MouseCapabilities ))
        IActivationFactory_QueryInterface( mouse_capabilities_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Input_KeyboardCapabilities ))
        IActivationFactory_QueryInterface( keyboard_capabilities_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Input_TouchCapabilities ))
        IActivationFactory_QueryInterface( touch_capabilities_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Input_PointerDevice ))
        IActivationFactory_QueryInterface( pointer_device_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Input_MouseDevice ))
        IActivationFactory_QueryInterface( mouse_device_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        windows_ui_hinst = hinst;
        if (!corewindow_tls_init()) return FALSE;
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved) corewindow_tls_free();
        break;
    }
    return TRUE;
}
