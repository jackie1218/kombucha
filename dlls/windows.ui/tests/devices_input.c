/*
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

#define COBJMACROS
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Devices_Input
#include "windows.foundation.h"
#include "windows.devices.input.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

static void test_capabilities(void)
{
    IInspectable *inst = NULL;
    IMouseCapabilities *mouse = NULL;
    IKeyboardCapabilities *kbd = NULL;
    ITouchCapabilities *touch = NULL;
    IUnknown *unk = NULL;
    HSTRING str;
    HRESULT hr;
    INT32 i32;
    UINT32 u32;

    hr = WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseCapabilities,
                              wcslen( RuntimeClass_Windows_Devices_Input_MouseCapabilities ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoActivateInstance MouseCapabilities failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IInspectable_QueryInterface( inst, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker should fail: %#lx\n", hr );

        hr = IInspectable_QueryInterface( inst, &IID_IMouseCapabilities, (void **)&mouse );
        ok( hr == S_OK, "QI IMouseCapabilities failed: %#lx\n", hr );
        hr = IMouseCapabilities_get_MousePresent( mouse, &i32 );
        ok( hr == S_OK, "get_MousePresent failed: %#lx\n", hr );
        hr = IMouseCapabilities_get_VerticalWheelPresent( mouse, &i32 );
        ok( hr == S_OK, "get_VerticalWheelPresent failed: %#lx\n", hr );
        hr = IMouseCapabilities_get_HorizontalWheelPresent( mouse, &i32 );
        ok( hr == S_OK, "get_HorizontalWheelPresent failed: %#lx\n", hr );
        hr = IMouseCapabilities_get_SwapButtons( mouse, &i32 );
        ok( hr == S_OK, "get_SwapButtons failed: %#lx\n", hr );
        hr = IMouseCapabilities_get_NumberOfButtons( mouse, &u32 );
        ok( hr == S_OK, "get_NumberOfButtons failed: %#lx\n", hr );

        IMouseCapabilities_Release( mouse );
        IInspectable_Release( inst );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_Devices_Input_KeyboardCapabilities,
                              wcslen( RuntimeClass_Windows_Devices_Input_KeyboardCapabilities ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoActivateInstance KeyboardCapabilities failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IInspectable_QueryInterface( inst, &IID_IKeyboardCapabilities, (void **)&kbd );
        ok( hr == S_OK, "QI IKeyboardCapabilities failed: %#lx\n", hr );
        i32 = -1;
        hr = IKeyboardCapabilities_get_KeyboardPresent( kbd, &i32 );
        ok( hr == S_OK && i32 == 1, "get_KeyboardPresent hr %#lx val %d\n", hr, i32 );
        IKeyboardCapabilities_Release( kbd );
        IInspectable_Release( inst );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_Devices_Input_TouchCapabilities,
                              wcslen( RuntimeClass_Windows_Devices_Input_TouchCapabilities ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoActivateInstance( str, &inst );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoActivateInstance TouchCapabilities failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IInspectable_QueryInterface( inst, &IID_ITouchCapabilities, (void **)&touch );
        ok( hr == S_OK, "QI ITouchCapabilities failed: %#lx\n", hr );
        hr = ITouchCapabilities_get_TouchPresent( touch, &i32 );
        ok( hr == S_OK, "get_TouchPresent failed: %#lx\n", hr );
        hr = ITouchCapabilities_get_Contacts( touch, &u32 );
        ok( hr == S_OK, "get_Contacts failed: %#lx\n", hr );
        ITouchCapabilities_Release( touch );
        IInspectable_Release( inst );
    }
}

static void test_pointer_and_mouse_device(void)
{
    IPointerDeviceStatics *pstatics = NULL;
    IVectorView_PointerDevice *devs = NULL;
    IPointerDevice *dev = NULL;
    IPointerDevice2 *dev2 = NULL;
    IVectorView_PointerDeviceUsage *usages = NULL;
    IMouseDeviceStatics *mstatics = NULL;
    IMouseDevice *mdev = NULL;
    PointerDeviceType dtype;
    UINT32 count = 0;
    Rect rc;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_Devices_Input_PointerDevice,
                              wcslen( RuntimeClass_Windows_Devices_Input_PointerDevice ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IPointerDeviceStatics, (void **)&pstatics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory PointerDevice failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IPointerDeviceStatics_GetPointerDevices( pstatics, &devs );
        ok( hr == S_OK && devs != NULL, "GetPointerDevices failed: %#lx\n", hr );
        if (devs)
        {
            hr = IVectorView_PointerDevice_get_Size( devs, &count );
            ok( hr == S_OK && count >= 1, "Size hr %#lx count %u\n", hr, count );
            hr = IVectorView_PointerDevice_GetAt( devs, 0, &dev );
            ok( hr == S_OK && dev != NULL, "GetAt failed: %#lx\n", hr );
            if (dev)
            {
                hr = IPointerDevice_get_PointerDeviceType( dev, &dtype );
                ok( hr == S_OK && dtype == PointerDeviceType_Mouse, "type %d hr %#lx\n", dtype, hr );
                hr = IPointerDevice_get_ScreenRect( dev, &rc );
                ok( hr == S_OK && rc.Width > 0 && rc.Height > 0, "ScreenRect hr %#lx\n", hr );
                hr = IPointerDevice_get_SupportedUsages( dev, &usages );
                ok( hr == S_OK && usages != NULL, "SupportedUsages hr %#lx\n", hr );
                if (usages) IVectorView_PointerDeviceUsage_Release( usages );
                hr = IPointerDevice_QueryInterface( dev, &IID_IPointerDevice2, (void **)&dev2 );
                ok( hr == S_OK && dev2 != NULL, "QI IPointerDevice2 hr %#lx\n", hr );
                if (dev2) IPointerDevice2_Release( dev2 );
                IPointerDevice_Release( dev );
            }
            IVectorView_PointerDevice_Release( devs );
        }
        IPointerDeviceStatics_Release( pstatics );
    }

    hr = WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseDevice,
                              wcslen( RuntimeClass_Windows_Devices_Input_MouseDevice ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IMouseDeviceStatics, (void **)&mstatics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory MouseDevice failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IMouseDeviceStatics_GetForCurrentView( mstatics, &mdev );
        ok( hr == S_OK && mdev != NULL, "GetForCurrentView failed: %#lx\n", hr );
        if (mdev) IMouseDevice_Release( mdev );
        IMouseDeviceStatics_Release( mstatics );
    }
}

START_TEST(devices_input)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );
    test_capabilities();
    test_pointer_and_mouse_device();
    RoUninitialize();
}
