/*
 * IUpdateSession implementation
 *
 * Copyright 2008 Hans Leidekker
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

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "wuapi.h"

#include "wine/debug.h"
#include "wuapi_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wuapi);

typedef struct _update_session
{
    IUpdateSession IUpdateSession_iface;
    LONG refs;
    BSTR client_app_id;
    IWebProxy *web_proxy;
} update_session;

static inline update_session *impl_from_IUpdateSession( IUpdateSession *iface )
{
    return CONTAINING_RECORD(iface, update_session, IUpdateSession_iface);
}

static ULONG WINAPI update_session_AddRef( IUpdateSession *iface )
{
    update_session *This = impl_from_IUpdateSession( iface );
    return InterlockedIncrement( &This->refs );
}

static ULONG WINAPI update_session_Release( IUpdateSession *iface )
{
    update_session *This = impl_from_IUpdateSession( iface );
    LONG refs = InterlockedDecrement( &This->refs );
    if (!refs)
    {
        TRACE("destroying %p\n", This);
        SysFreeString( This->client_app_id );
        if (This->web_proxy) IWebProxy_Release( This->web_proxy );
        HeapFree( GetProcessHeap(), 0, This );
    }
    return refs;
}

static HRESULT WINAPI update_session_QueryInterface( IUpdateSession *iface, REFIID riid, void **ppvObject )
{
    update_session *This = impl_from_IUpdateSession( iface );

    TRACE("%p %s %p\n", This, debugstr_guid( riid ), ppvObject );

    if (!ppvObject) return E_POINTER;

    if ( IsEqualGUID( riid, &IID_IUpdateSession ) ||
         IsEqualGUID( riid, &IID_IDispatch ) ||
         IsEqualGUID( riid, &IID_IUnknown ) )
    {
        *ppvObject = iface;
    }
    else
    {
        FIXME("interface %s not implemented\n", debugstr_guid(riid));
        *ppvObject = NULL;
        return E_NOINTERFACE;
    }
    IUpdateSession_AddRef( iface );
    return S_OK;
}

static HRESULT WINAPI update_session_GetTypeInfoCount( IUpdateSession *iface, UINT *pctinfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_session_GetTypeInfo( IUpdateSession *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_session_GetIDsOfNames( IUpdateSession *iface, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId ) { return E_NOTIMPL; }
static HRESULT WINAPI update_session_Invoke( IUpdateSession *iface, DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr ) { return E_NOTIMPL; }

static HRESULT WINAPI update_session_get_ClientApplicationID( IUpdateSession *iface, BSTR *retval )
{
    update_session *This = impl_from_IUpdateSession( iface );
    if (!retval) return E_POINTER;
    *retval = SysAllocString( This->client_app_id ? This->client_app_id : L"" );
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_session_put_ClientApplicationID( IUpdateSession *iface, BSTR value )
{
    update_session *This = impl_from_IUpdateSession( iface );
    BSTR copy = value ? SysAllocString( value ) : NULL;

    TRACE("%p, %s\n", This, debugstr_w(value));
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString( This->client_app_id );
    This->client_app_id = copy;
    return S_OK;
}

static HRESULT WINAPI update_session_get_ReadOnly( IUpdateSession *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static HRESULT WINAPI update_session_get_WebProxy( IUpdateSession *iface, IWebProxy **retval )
{
    update_session *This = impl_from_IUpdateSession( iface );
    if (!retval) return E_POINTER;
    if (!This->web_proxy)
    {
        HRESULT hr = WebProxy_create( (LPVOID *)&This->web_proxy );
        if (FAILED(hr)) return hr;
    }
    *retval = This->web_proxy;
    IWebProxy_AddRef( *retval );
    return S_OK;
}

static HRESULT WINAPI update_session_put_WebProxy( IUpdateSession *iface, IWebProxy *value )
{
    update_session *This = impl_from_IUpdateSession( iface );
    if (value) IWebProxy_AddRef( value );
    if (This->web_proxy) IWebProxy_Release( This->web_proxy );
    This->web_proxy = value;
    return S_OK;
}

static HRESULT WINAPI update_session_CreateUpdateSearcher( IUpdateSession *iface, IUpdateSearcher **retval )
{
    update_session *This = impl_from_IUpdateSession( iface );
    HRESULT hr;

    TRACE("%p\n", This);
    hr = UpdateSearcher_create( (LPVOID *)retval );
    if (SUCCEEDED(hr) && This->client_app_id)
        IUpdateSearcher_put_ClientApplicationID( *retval, This->client_app_id );
    return hr;
}

static HRESULT WINAPI update_session_CreateUpdateDownloader( IUpdateSession *iface, IUpdateDownloader **retval )
{
    update_session *This = impl_from_IUpdateSession( iface );
    HRESULT hr;

    TRACE("%p\n", This);
    hr = UpdateDownloader_create( (LPVOID *)retval );
    if (SUCCEEDED(hr) && This->client_app_id)
        IUpdateDownloader_put_ClientApplicationID( *retval, This->client_app_id );
    return hr;
}

static HRESULT WINAPI update_session_CreateUpdateInstaller( IUpdateSession *iface, IUpdateInstaller **retval )
{
    update_session *This = impl_from_IUpdateSession( iface );
    HRESULT hr;

    TRACE("%p\n", This);
    hr = UpdateInstaller_create( (LPVOID *)retval );
    if (SUCCEEDED(hr) && This->client_app_id)
        IUpdateInstaller_put_ClientApplicationID( *retval, This->client_app_id );
    return hr;
}

static const struct IUpdateSessionVtbl update_session_vtbl =
{
    update_session_QueryInterface,
    update_session_AddRef,
    update_session_Release,
    update_session_GetTypeInfoCount,
    update_session_GetTypeInfo,
    update_session_GetIDsOfNames,
    update_session_Invoke,
    update_session_get_ClientApplicationID,
    update_session_put_ClientApplicationID,
    update_session_get_ReadOnly,
    update_session_get_WebProxy,
    update_session_put_WebProxy,
    update_session_CreateUpdateSearcher,
    update_session_CreateUpdateDownloader,
    update_session_CreateUpdateInstaller
};

HRESULT UpdateSession_create( LPVOID *ppObj )
{
    update_session *session;

    TRACE("(%p)\n", ppObj);

    session = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*session) );
    if (!session) return E_OUTOFMEMORY;

    session->IUpdateSession_iface.lpVtbl = &update_session_vtbl;
    session->refs = 1;

    *ppObj = &session->IUpdateSession_iface;

    TRACE("returning iface %p\n", *ppObj);
    return S_OK;
}
