/*
 * WinRT Windows.Foundation.Diagnostics (WinRtTracing.dll)
 *
 * Copyright 2026 Wine contributors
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
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "objbase.h"
#include "initguid.h"
#include "activation.h"
#include "roapi.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(winrttracing);

HRESULT tracing_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out )
{
    IUnknown *marshaler = ReadPointerAcquire( (void *volatile *)ftm );
    if (!marshaler)
    {
        HRESULT hr = CoCreateFreeThreadedMarshaler( outer, &marshaler );
        if (FAILED(hr)) return hr;
        if (InterlockedCompareExchangePointer( (void *volatile *)ftm, marshaler, NULL ))
        {
            IUnknown_Release( marshaler );
            marshaler = ReadPointerAcquire( (void *volatile *)ftm );
        }
    }
    return IUnknown_QueryInterface( marshaler, iid, out );
}

HRESULT tracing_copy_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids )
{
    IID *copy;
    if (!out_count || !out_iids) return E_POINTER;
    copy = CoTaskMemAlloc( count * sizeof(*copy) );
    if (!copy) return E_OUTOFMEMORY;
    memcpy( copy, list, count * sizeof(*copy) );
    *out_count = count;
    *out_iids = copy;
    return S_OK;
}

HRESULT tracing_make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_POINTER;
    return WindowsCreateString( str, str ? wcslen( str ) : 0, out );
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;

    TRACE( "(%s, %p)\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannel ))
        *factory = logging_channel_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannelOptions ))
        *factory = logging_channel_options_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingFields ))
        *factory = logging_fields_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingOptions ))
        *factory = logging_options_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingActivity ))
        *factory = logging_activity_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_FileLoggingSession ))
        *factory = file_logging_session_factory;
    else if (!wcscmp( name, RuntimeClass_Windows_Foundation_Diagnostics_LoggingSession ))
        *factory = logging_session_factory;

    if (*factory)
    {
        IActivationFactory_AddRef( *factory );
        return S_OK;
    }

    WARN( "class %s not found.\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}
