/*
 * Web Account Manager Service (TokenBroker.dll)
 *
 * Copyright (C) 2026 Kombucha Contributors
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
#include <stdlib.h>

#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winsvc.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tokenbroker);

static SERVICE_STATUS_HANDLE service_handle;
static HANDLE stop_event;

/* =====================================================================
 * Out-of-process WinRT activation factory for TokenBroker internal classes
 * ===================================================================== */
struct tb_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    const WCHAR *class_name;
};

static inline struct tb_factory *tb_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct tb_factory, IActivationFactory_iface );
}

static HRESULT WINAPI tb_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct tb_factory *impl = tb_from_af( iface );
    TRACE( "iface %p (%s), iid %s, out %p.\n", iface, debugstr_w( impl->class_name ), debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s: %s not implemented, returning E_NOINTERFACE.\n",
           debugstr_w( impl->class_name ), debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tb_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &tb_from_af( iface )->ref );
}

static ULONG WINAPI tb_factory_Release( IActivationFactory *iface )
{
    struct tb_factory *impl = tb_from_af( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI tb_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    IID *buf;
    if (!count || !iids) return E_INVALIDARG;
    if (!(buf = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    buf[0] = IID_IActivationFactory;
    *count = 1;
    *iids = buf;
    return S_OK;
}

static HRESULT WINAPI tb_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (name) *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI tb_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI tb_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct tb_factory *impl = tb_from_af( iface );
    FIXME( "%s ActivateInstance stub!\n", debugstr_w( impl->class_name ) );
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl tb_factory_vtbl =
{
    tb_factory_QueryInterface,
    tb_factory_AddRef,
    tb_factory_Release,
    tb_factory_GetIids,
    tb_factory_GetRuntimeClassName,
    tb_factory_GetTrustLevel,
    tb_factory_ActivateInstance,
};

static const WCHAR * const tokenbroker_classes[] =
{
    L"Windows.Internal.Security.Authentication.Web.TBAccountManagerInternal",
    L"Windows.Internal.Security.Authentication.Web.TokenBrokerInternal",
    L"Windows.Internal.Security.Authentication.Web.WamObjectStoreManager",
    L"Windows.Internal.Security.Authentication.Web.WamProviderRegistration",
    L"Windows.Internal.Security.Authentication.Web.WamProviderRegistrationInformation",
    L"Windows.Internal.Security.Authentication.Web.WamProviderUtilities",
};

static HRESULT WINAPI tokenbroker_get_activation_factory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;
    struct tb_factory *impl;
    unsigned int i;

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (WindowsIsStringEmpty( classid )) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer( classid, NULL );
    for (i = 0; i < ARRAY_SIZE(tokenbroker_classes); i++)
    {
        if (!wcscmp( name, tokenbroker_classes[i] ))
        {
            if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
            impl->IActivationFactory_iface.lpVtbl = &tb_factory_vtbl;
            impl->ref = 1;
            impl->class_name = tokenbroker_classes[i];
            *factory = &impl->IActivationFactory_iface;
            return S_OK;
        }
    }

    return CLASS_E_CLASSNOTAVAILABLE;
}

/* =====================================================================
 * SCM Service Handler & ServiceMain
 * ===================================================================== */
static DWORD WINAPI service_handler( DWORD ctrl, DWORD event_type, void *event_data, void *context )
{
    SERVICE_STATUS status;

    status.dwServiceType             = SERVICE_WIN32_OWN_PROCESS;
    status.dwControlsAccepted        = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    status.dwWin32ExitCode           = 0;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint              = 0;
    status.dwWaitHint                = 0;

    switch (ctrl)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        TRACE( "shutting down TokenBroker service.\n" );
        status.dwCurrentState     = SERVICE_STOP_PENDING;
        status.dwControlsAccepted = 0;
        SetServiceStatus( service_handle, &status );
        if (stop_event) SetEvent( stop_event );
        return NO_ERROR;
    case SERVICE_CONTROL_INTERROGATE:
        status.dwCurrentState = SERVICE_RUNNING;
        SetServiceStatus( service_handle, &status );
        return NO_ERROR;
    default:
        FIXME( "unhandled service ctrl %#lx.\n", ctrl );
        status.dwCurrentState = SERVICE_RUNNING;
        SetServiceStatus( service_handle, &status );
        return NO_ERROR;
    }
}

/***********************************************************************
 *      ServiceMain (tokenbroker.@)
 */
void WINAPI ServiceMain( DWORD argc, LPWSTR *argv )
{
    HSTRING hclasses[ARRAY_SIZE(tokenbroker_classes)] = { 0 };
    PFNGETACTIVATIONFACTORY callbacks[ARRAY_SIZE(tokenbroker_classes)];
    RO_REGISTRATION_COOKIE cookie = NULL;
    SERVICE_STATUS status;
    HRESULT ro_hr, reg_hr = E_FAIL;
    unsigned int i;

    TRACE( "starting TokenBroker service (argc %lu).\n", argc );

    stop_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    if (!stop_event) return;

    service_handle = RegisterServiceCtrlHandlerExW( L"TokenBroker", service_handler, NULL );
    if (!service_handle)
    {
        CloseHandle( stop_event );
        stop_event = NULL;
        return;
    }

    status.dwServiceType             = SERVICE_WIN32_OWN_PROCESS;
    status.dwCurrentState            = SERVICE_START_PENDING;
    status.dwControlsAccepted        = 0;
    status.dwWin32ExitCode           = 0;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint              = 1;
    status.dwWaitHint                = 5000;
    SetServiceStatus( service_handle, &status );

    ro_hr = RoInitialize( RO_INIT_MULTITHREADED );
    if (SUCCEEDED(ro_hr))
    {
        BOOL ok = TRUE;
        for (i = 0; i < ARRAY_SIZE(tokenbroker_classes); i++)
        {
            if (FAILED(WindowsCreateString( tokenbroker_classes[i], wcslen( tokenbroker_classes[i] ), &hclasses[i] )))
            {
                ok = FALSE;
                break;
            }
            callbacks[i] = tokenbroker_get_activation_factory;
        }
        if (ok)
        {
            reg_hr = RoRegisterActivationFactories( hclasses, callbacks, ARRAY_SIZE(tokenbroker_classes), &cookie );
            if (FAILED(reg_hr))
                WARN( "RoRegisterActivationFactories failed: %#lx.\n", reg_hr );
        }
        for (i = 0; i < ARRAY_SIZE(tokenbroker_classes); i++)
            WindowsDeleteString( hclasses[i] );
    }

    status.dwCurrentState     = SERVICE_RUNNING;
    status.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    status.dwCheckPoint       = 0;
    status.dwWaitHint         = 0;
    SetServiceStatus( service_handle, &status );

    WaitForSingleObject( stop_event, INFINITE );

    if (SUCCEEDED(reg_hr) && cookie)
        RoRevokeActivationFactories( cookie );
    if (SUCCEEDED(ro_hr))
        RoUninitialize();

    CloseHandle( stop_event );
    stop_event = NULL;

    status.dwCurrentState     = SERVICE_STOPPED;
    status.dwControlsAccepted = 0;
    SetServiceStatus( service_handle, &status );
    TRACE( "TokenBroker service stopped.\n" );
}
