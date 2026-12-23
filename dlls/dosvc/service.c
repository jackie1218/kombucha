/*
 * Delivery Optimization (DoSvc) service & DLL entry points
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

#include "dosvc_private.h"
#include "winsvc.h"
#include "rpcproxy.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dosvc);

extern BOOL WINAPI DOSVC_DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved);
extern HRESULT WINAPI DOSVC_DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv);
extern HRESULT WINAPI DOSVC_DllCanUnloadNow(void);
extern HRESULT WINAPI DOSVC_DllRegisterServer(void);
extern HRESULT WINAPI DOSVC_DllUnregisterServer(void);

LONG dosvc_module_ref = 0;

static HANDLE service_stop_event;
static SERVICE_STATUS_HANDLE service_status_handle;
static SERVICE_STATUS service_status;

static HRESULT WINAPI dosvc_cf_QueryInterface(IClassFactory *iface, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IClassFactory))
    {
        *ppv = iface;
        IClassFactory_AddRef(iface);
        return S_OK;
    }

    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dosvc_cf_AddRef(IClassFactory *iface)
{
    return 2;
}

static ULONG WINAPI dosvc_cf_Release(IClassFactory *iface)
{
    return 1;
}

static HRESULT WINAPI dosvc_cf_CreateInstance(IClassFactory *iface, IUnknown *outer,
        REFIID riid, void **ppv)
{
    TRACE("(%p, %p, %s, %p)\n", iface, outer, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;
    *ppv = NULL;

    if (outer)
        return CLASS_E_NOAGGREGATION;

    return IDOManager_QueryInterface(&global_do_manager.IDOManager_iface, riid, ppv);
}

static HRESULT WINAPI dosvc_cf_LockServer(IClassFactory *iface, BOOL lock)
{
    TRACE("(%p, %d)\n", iface, lock);

    if (lock)
        InterlockedIncrement(&dosvc_module_ref);
    else
        InterlockedDecrement(&dosvc_module_ref);

    return S_OK;
}

static const IClassFactoryVtbl dosvc_cf_vtbl =
{
    dosvc_cf_QueryInterface,
    dosvc_cf_AddRef,
    dosvc_cf_Release,
    dosvc_cf_CreateInstance,
    dosvc_cf_LockServer
};

IClassFactory dosvc_class_factory = { &dosvc_cf_vtbl };

static void update_service_status(DWORD state, DWORD exit_code, DWORD wait_hint)
{
    service_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    service_status.dwCurrentState = state;
    if (state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING)
        service_status.dwControlsAccepted = 0;
    else
        service_status.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    service_status.dwWin32ExitCode = exit_code;
    service_status.dwServiceSpecificExitCode = 0;
    service_status.dwCheckPoint = 0;
    service_status.dwWaitHint = wait_hint;

    if (!SetServiceStatus(service_status_handle, &service_status))
    {
        ERR("SetServiceStatus(%lu) failed: %lu\n", state, GetLastError());
        if (service_stop_event)
            SetEvent(service_stop_event);
    }
}

static DWORD WINAPI dosvc_ctrl_handler(DWORD ctrl, DWORD event_type, void *event_data, void *context)
{
    TRACE("(%lu, %lu, %p, %p)\n", ctrl, event_type, event_data, context);

    switch (ctrl)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        update_service_status(SERVICE_STOP_PENDING, NO_ERROR, 3000);
        if (service_stop_event)
            SetEvent(service_stop_event);
        return NO_ERROR;

    case SERVICE_CONTROL_INTERROGATE:
        SetServiceStatus(service_status_handle, &service_status);
        return NO_ERROR;

    default:
        FIXME("ignoring service control %lu\n", ctrl);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

void WINAPI SvchostPushServiceGlobals(void *globals)
{
    TRACE("(%p)\n", globals);
}

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    DWORD reg_cookie = 0;
    BOOL com_init = FALSE;
    HRESULT hr;

    TRACE("(%lu, %p)\n", argc, argv);

    service_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!service_stop_event)
    {
        ERR("CreateEventW failed: %lu\n", GetLastError());
        return;
    }

    service_status_handle = RegisterServiceCtrlHandlerExW(L"DoSvc", dosvc_ctrl_handler, NULL);
    if (!service_status_handle)
    {
        ERR("RegisterServiceCtrlHandlerExW failed: %lu\n", GetLastError());
        CloseHandle(service_stop_event);
        service_stop_event = NULL;
        return;
    }

    update_service_status(SERVICE_START_PENDING, NO_ERROR, 3000);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr))
    {
        ERR("CoInitializeEx failed: %#lx\n", hr);
        update_service_status(SERVICE_STOPPED, ERROR_SERVICE_SPECIFIC_ERROR, 0);
        CloseHandle(service_stop_event);
        service_stop_event = NULL;
        return;
    }
    com_init = TRUE;

    hr = CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_NONE,
            RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL);
    if (FAILED(hr) && hr != RPC_E_TOO_LATE)
        WARN("CoInitializeSecurity returned %#lx\n", hr);

    hr = CoRegisterClassObject(&CLSID_DeliveryOptimization, (IUnknown *)&dosvc_class_factory,
            CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &reg_cookie);
    if (FAILED(hr))
    {
        ERR("CoRegisterClassObject failed: %#lx\n", hr);
        update_service_status(SERVICE_STOPPED, ERROR_SERVICE_SPECIFIC_ERROR, 0);
        goto done;
    }

    update_service_status(SERVICE_RUNNING, NO_ERROR, 0);

    WaitForSingleObject(service_stop_event, INFINITE);

    if (reg_cookie)
        CoRevokeClassObject(reg_cookie);

    do_manager_shutdown_downloads(&global_do_manager);

    update_service_status(SERVICE_STOPPED, NO_ERROR, 0);

done:
    if (com_init)
        CoUninitialize();
    CloseHandle(service_stop_event);
    service_stop_event = NULL;
    TRACE("DoSvc stopped\n");
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        InitializeCriticalSection(&global_do_manager.cs);
        list_init(&global_do_manager.downloads);
        break;

    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            do_manager_shutdown_downloads(&global_do_manager);
            DeleteCriticalSection(&global_do_manager.cs);
        }
        break;
    }

    return DOSVC_DllMain(hinst, reason, reserved);
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (IsEqualGUID(rclsid, &CLSID_DeliveryOptimization))
        return IClassFactory_QueryInterface(&dosvc_class_factory, riid, ppv);

    return DOSVC_DllGetClassObject(rclsid, riid, ppv);
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    if (dosvc_module_ref > 0)
        return S_FALSE;
    return DOSVC_DllCanUnloadNow();
}

HRESULT WINAPI DllRegisterServer(void)
{
    return DOSVC_DllRegisterServer();
}

HRESULT WINAPI DllUnregisterServer(void)
{
    return DOSVC_DllUnregisterServer();
}
