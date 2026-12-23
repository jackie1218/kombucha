/*
 * WinRT Windows.Security.Authentication.Web.Core Implementation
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

#include "initguid.h"
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webcore);

LONG webcore_module_ref = 0;

HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "()\n" );
    return webcore_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (WindowsIsStringEmpty( classid )) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( buffer, RuntimeClass_Windows_Security_Authentication_Web_Core_WebAuthenticationCoreManager ))
        return IActivationFactory_QueryInterface( web_auth_core_manager_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Security_Authentication_Web_Core_WebTokenRequest ))
        return IActivationFactory_QueryInterface( web_token_request_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Security_Authentication_Web_Core_WebTokenResponse ))
        return IActivationFactory_QueryInterface( web_token_response_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Security_Authentication_Web_Core_WebProviderError ))
        return IActivationFactory_QueryInterface( web_provider_error_factory, &IID_IActivationFactory, (void **)factory );

    WARN( "unknown class %s\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI GetIdentityProviderCookies( const WCHAR *uri, DWORD *count, void **cookies )
{
    FIXME( "uri %s, count %p, cookies %p stub!\n", debugstr_w( uri ), count, cookies );
    if (!count || !cookies) return E_INVALIDARG;
    *count = 0;
    *cookies = NULL;
    return S_OK;
}

void WINAPI FreeIdentityProviderCookies( void *cookies )
{
    TRACE( "cookies %p.\n", cookies );
    CoTaskMemFree( cookies );
}
