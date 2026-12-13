/* WinRT Windows.Storage.ApplicationData Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
 * Copyright 2026 Wine Project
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

WINE_DEFAULT_DEBUG_CHANNEL(data);

LONG appdata_module_objects = 0;

HRESULT appdata_query_ftm( IUnknown *outer, IUnknown **ftm_slot, REFIID iid, void **out )
{
    IUnknown *ftm = InterlockedCompareExchangePointer( (void * volatile *)ftm_slot, NULL, NULL );

    if (!ftm)
    {
        IUnknown *created = NULL;
        HRESULT hr = CoCreateFreeThreadedMarshaler( outer, &created );
        if (FAILED(hr))
        {
            *out = NULL;
            return hr;
        }
        if ((ftm = InterlockedCompareExchangePointer( (void * volatile *)ftm_slot, created, NULL )))
            IUnknown_Release( created );
        else
            ftm = created;
    }
    return IUnknown_QueryInterface( ftm, iid, out );
}

HRESULT appdata_copy_iids( const IID *src, ULONG count, ULONG *out_count, IID **out_iids )
{
    IID *buf;

    if (!out_count || !out_iids) return E_INVALIDARG;
    *out_count = 0;
    *out_iids = NULL;
    if (!count) return S_OK;
    if (!(buf = CoTaskMemAlloc( count * sizeof(IID) ))) return E_OUTOFMEMORY;
    memcpy( buf, src, count * sizeof(IID) );
    *out_count = count;
    *out_iids = buf;
    return S_OK;
}

HRESULT appdata_make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString( str, wcslen( str ), out );
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    TRACE( "clsid %s, riid %s, out %p.\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer;
    UINT32 len = 0;
    BOOL has_null = FALSE;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull( classid, &has_null )) || has_null) return E_INVALIDARG;
    buffer = WindowsGetStringRawBuffer( classid, &len );
    if (!buffer || !len) return E_INVALIDARG;

    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_ApplicationData ))
        return IActivationFactory_QueryInterface( application_data_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_Storage_ApplicationDataCompositeValue ))
        return IActivationFactory_QueryInterface( composite_value_factory, &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return appdata_module_objects == 0 ? S_OK : S_FALSE;
}

HRESULT WINAPI CleanupTemporaryState( void )
{
    TRACE( "()\n" );
    return S_OK;
}
