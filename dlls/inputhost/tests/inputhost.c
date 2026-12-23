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
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI_WindowManagement
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_Input_Preview
#include "windows.foundation.h"
#include "windows.system.h"
#include "windows.ui.windowmanagement.h"
#include "windows.ui.input.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

static void test_input_activation_listener(void)
{
    IInputActivationListenerPreviewStatics *preview = NULL;
    IInputActivationListener *listener = NULL;
    IAttachableInputObject *attachable = NULL;
    IClosable *closable = NULL;
    IUnknown *unk = NULL;
    InputActivationState state;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Input_Preview_InputActivationListenerPreview,
                              wcslen( RuntimeClass_Windows_UI_Input_Preview_InputActivationListenerPreview ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IInputActivationListenerPreviewStatics, (void **)&preview );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory InputActivationListenerPreview failed: %#lx\n", hr );
    if (FAILED(hr)) return;

    hr = IInputActivationListenerPreviewStatics_CreateForApplicationWindow( preview, NULL, &listener );
    ok( hr == S_OK && listener != NULL, "CreateForApplicationWindow failed: %#lx\n", hr );
    if (listener)
    {
        hr = IInputActivationListener_QueryInterface( listener, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker should return E_NOINTERFACE, got %#lx\n", hr );

        hr = IInputActivationListener_QueryInterface( listener, &IID_IAttachableInputObject, (void **)&attachable );
        ok( hr == S_OK && attachable != NULL, "QI IAttachableInputObject failed: %#lx\n", hr );
        if (attachable) IAttachableInputObject_Release( attachable );

        state = InputActivationState_None;
        hr = IInputActivationListener_get_State( listener, &state );
        ok( hr == S_OK && state == InputActivationState_ActivatedInForeground, "state %d hr %#lx\n", state, hr );

        hr = IInputActivationListener_QueryInterface( listener, &IID_IClosable, (void **)&closable );
        ok( hr == S_OK && closable != NULL, "QI IClosable failed: %#lx\n", hr );
        if (closable)
        {
            hr = IClosable_Close( closable );
            ok( hr == S_OK, "Close failed: %#lx\n", hr );
            IClosable_Release( closable );
        }

        hr = IInputActivationListener_get_State( listener, &state );
        ok( hr == S_OK && state == InputActivationState_Deactivated, "closed state %d hr %#lx\n", state, hr );

        IInputActivationListener_Release( listener );
    }

    IInputActivationListenerPreviewStatics_Release( preview );
}

static void test_system_button_controller(void)
{
    ISystemButtonEventControllerStatics *statics = NULL;
    ISystemButtonEventController *ctrl = NULL;
    IAttachableInputObject *attachable = NULL;
    IClosable *closable = NULL;
    IUnknown *unk = NULL;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Input_SystemButtonEventController,
                              wcslen( RuntimeClass_Windows_UI_Input_SystemButtonEventController ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_ISystemButtonEventControllerStatics, (void **)&statics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "RoGetActivationFactory SystemButtonEventController failed: %#lx\n", hr );
    if (FAILED(hr)) return;

    hr = ISystemButtonEventControllerStatics_CreateForDispatcherQueue( statics, NULL, &ctrl );
    ok( hr == S_OK && ctrl != NULL, "CreateForDispatcherQueue failed: %#lx\n", hr );
    if (ctrl)
    {
        hr = ISystemButtonEventController_QueryInterface( ctrl, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker should return E_NOINTERFACE, got %#lx\n", hr );

        hr = ISystemButtonEventController_QueryInterface( ctrl, &IID_IAttachableInputObject, (void **)&attachable );
        ok( hr == S_OK && attachable != NULL, "QI IAttachableInputObject failed: %#lx\n", hr );
        if (attachable) IAttachableInputObject_Release( attachable );

        hr = ISystemButtonEventController_QueryInterface( ctrl, &IID_IClosable, (void **)&closable );
        ok( hr == S_OK && closable != NULL, "QI IClosable failed: %#lx\n", hr );
        if (closable)
        {
            hr = IClosable_Close( closable );
            ok( hr == S_OK, "Close failed: %#lx\n", hr );
            IClosable_Release( closable );
        }

        ISystemButtonEventController_Release( ctrl );
    }

    ISystemButtonEventControllerStatics_Release( statics );
}

START_TEST(inputhost)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );
    test_input_activation_listener();
    test_system_button_controller();
    RoUninitialize();
}
