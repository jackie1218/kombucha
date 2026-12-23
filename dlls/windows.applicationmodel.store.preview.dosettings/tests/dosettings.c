/*
 * Unit tests for Windows.ApplicationModel.Store.Preview.DOSettings.dll
 *
 * Copyright 2026 Kombucha contributors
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

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"

#define WIDL_using_Windows_ApplicationModel_Store_Preview
#include "windows.applicationmodel.store.preview.dosettings.h"

#include "wine/test.h"

START_TEST(dosettings)
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Store.Preview.DeliveryOptimizationSettings";
    IDeliveryOptimizationSettingsStatics *statics = NULL;
    IDeliveryOptimizationSettings *settings = NULL;
    IAgileObject *agile = NULL;
    DeliveryOptimizationDownloadMode mode = (DeliveryOptimizationDownloadMode)-1;
    DeliveryOptimizationDownloadModeSource source = (DeliveryOptimizationDownloadModeSource)-1;
    HSTRING hstr = NULL, rcn = NULL;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize failed: %#lx\n", hr);

    hr = WindowsCreateString(class_name, wcslen(class_name), &hstr);
    ok(hr == S_OK, "WindowsCreateString failed: %#lx\n", hr);

    hr = RoGetActivationFactory(hstr, &IID_IDeliveryOptimizationSettingsStatics, (void **)&statics);
    WindowsDeleteString(hstr);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("DeliveryOptimizationSettings not registered\n");
        RoUninitialize();
        return;
    }
    ok(hr == S_OK && statics != NULL, "RoGetActivationFactory failed: %#lx\n", hr);

    hr = IDeliveryOptimizationSettingsStatics_QueryInterface(statics, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK && agile != NULL, "factory not agile: %#lx\n", hr);
    if (agile) IAgileObject_Release(agile);

    hr = IDeliveryOptimizationSettingsStatics_GetCurrentSettings(statics, &settings);
    ok(hr == S_OK && settings != NULL, "GetCurrentSettings failed: %#lx\n", hr);

    hr = IDeliveryOptimizationSettings_get_DownloadMode(settings, &mode);
    ok(hr == S_OK, "get_DownloadMode failed: %#lx\n", hr);
    ok(mode >= DeliveryOptimizationDownloadMode_Simple && mode <= DeliveryOptimizationDownloadMode_Bypass,
            "unexpected mode %d\n", mode);

    hr = IDeliveryOptimizationSettings_get_DownloadModeSource(settings, &source);
    ok(hr == S_OK, "get_DownloadModeSource failed: %#lx\n", hr);
    ok(source == DeliveryOptimizationDownloadModeSource_Default ||
       source == DeliveryOptimizationDownloadModeSource_Policy,
            "unexpected source %d\n", source);

    hr = IDeliveryOptimizationSettings_GetRuntimeClassName(settings, &rcn);
    ok(hr == S_OK && rcn != NULL, "GetRuntimeClassName failed: %#lx\n", hr);
    if (rcn)
    {
        ok(!wcscmp(WindowsGetStringRawBuffer(rcn, NULL), class_name), "unexpected class name\n");
        WindowsDeleteString(rcn);
    }

    IDeliveryOptimizationSettings_Release(settings);
    IDeliveryOptimizationSettingsStatics_Release(statics);
    RoUninitialize();
}
