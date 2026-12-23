/*
 * WinRT Windows.Data.Xml.Dom implementation (msxml6.dll)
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

#define COBJMACROS
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "oleauto.h"
#include "msxml6.h"
#include "initguid.h"
#include "roapi.h"
#include "activation.h"
#include "wine/debug.h"

DEFINE_GUID(CLSID_DOMDocument60, 0x88d96a05, 0xf192, 0x11d4, 0xa6, 0x5f, 0x00, 0x40, 0x96, 0x32, 0x51, 0xe5);
DEFINE_GUID(IID_IXMLDOMDocument2, 0x2933bf95, 0x7b36, 0x11d2, 0xb2, 0x0e, 0x00, 0xc0, 0x4f, 0x98, 0x3e, 0x60);

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Data_Xml_Dom
#include "windows.data.xml.dom.h"
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(msxml);

static LONG next_async_id = 0;

/***********************************************************************
 *      Common WinRT helpers
 */
static HRESULT xml_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out )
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

static HRESULT xml_copy_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids )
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

static HRESULT xml_hstring_from_wstr( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_POINTER;
    return WindowsCreateString( str ? str : L"", str ? wcslen( str ) : 0, out );
}

static HRESULT xml_hstring_from_bstr( BSTR bstr, HSTRING *out )
{
    if (!out) return E_POINTER;
    if (!bstr) return WindowsCreateString( L"", 0, out );
    return WindowsCreateString( bstr, SysStringLen( bstr ), out );
}

static BSTR xml_bstr_from_hstring( HSTRING hstr )
{
    UINT32 len = 0;
    const WCHAR *buf;
    if (!hstr) return SysAllocStringLen( L"", 0 );
    buf = WindowsGetStringRawBuffer( hstr, &len );
    return SysAllocStringLen( buf, len );
}

static HRESULT xml_box_bstr( BSTR bstr, IInspectable **out )
{
    IPropertyValueStatics *statics = NULL;
    HSTRING hclass = NULL, hval = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!bstr) return S_OK;

    if (FAILED(hr = xml_hstring_from_wstr( RuntimeClass_Windows_Foundation_PropertyValue, &hclass )))
        return hr;
    hr = RoGetActivationFactory( hclass, &IID_IPropertyValueStatics, (void **)&statics );
    WindowsDeleteString( hclass );
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(hr = xml_hstring_from_bstr( bstr, &hval )))
    {
        hr = IPropertyValueStatics_CreateString( statics, hval, out );
        WindowsDeleteString( hval );
    }
    IPropertyValueStatics_Release( statics );
    return hr;
}

static HRESULT xml_unbox_to_bstr( IInspectable *value, BSTR *out )
{
    IPropertyValue *pv = NULL;
    HSTRING hstr = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!value) return S_OK;

    hr = IInspectable_QueryInterface( value, &IID_IPropertyValue, (void **)&pv );
    if (FAILED(hr)) return E_INVALIDARG;

    hr = IPropertyValue_GetString( pv, &hstr );
    IPropertyValue_Release( pv );
    if (FAILED(hr)) return hr;

    *out = xml_bstr_from_hstring( hstr );
    WindowsDeleteString( hstr );
    return *out ? S_OK : E_OUTOFMEMORY;
}

static HRESULT xml_decode_bytes_to_hstring( const BYTE *data, UINT32 len, HSTRING *out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!len) return WindowsCreateString( L"", 0, out );
    if (!data) return E_INVALIDARG;

    /* UTF-16LE BOM */
    if (len >= 2 && data[0] == 0xff && data[1] == 0xfe)
    {
        UINT32 wchars = (len - 2) / 2;
        return WindowsCreateString( (const WCHAR *)(data + 2), wchars, out );
    }
    /* UTF-16BE BOM */
    if (len >= 2 && data[0] == 0xfe && data[1] == 0xff)
    {
        UINT32 wchars = (len - 2) / 2, i;
        WCHAR *buf = malloc( (wchars + 1) * sizeof(WCHAR) );
        HRESULT hr;
        if (!buf) return E_OUTOFMEMORY;
        for (i = 0; i < wchars; i++)
            buf[i] = (WCHAR)(((UINT16)data[2 + i * 2] << 8) | data[2 + i * 2 + 1]);
        buf[wchars] = 0;
        hr = WindowsCreateString( buf, wchars, out );
        free( buf );
        return hr;
    }
    /* UTF-8 (with optional BOM) */
    if (len >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf)
    {
        data += 3;
        len -= 3;
    }
    if (!len) return WindowsCreateString( L"", 0, out );
    {
        int wlen = MultiByteToWideChar( CP_UTF8, 0, (const char *)data, (int)len, NULL, 0 );
        WCHAR *wbuf;
        HRESULT hr;
        if (wlen <= 0) return HRESULT_FROM_WIN32( GetLastError() );
        wbuf = malloc( (wlen + 1) * sizeof(WCHAR) );
        if (!wbuf) return E_OUTOFMEMORY;
        MultiByteToWideChar( CP_UTF8, 0, (const char *)data, (int)len, wbuf, wlen );
        wbuf[wlen] = 0;
        hr = WindowsCreateString( wbuf, (UINT32)wlen, out );
        free( wbuf );
        return hr;
    }
}

/***********************************************************************
 *      Forward declarations
 */
static HRESULT xml_node_wrap( IXMLDOMNode *dom_node, IXmlNode **out );
static HRESULT xml_node_wrap_as( IXMLDOMNode *dom_node, REFIID iid, void **out );
static IXMLDOMNode *xml_node_unwrap( IUnknown *unk );
static HRESULT xml_node_list_create( IXMLDOMNodeList *dom_list, IXmlNodeList **out );
static HRESULT xml_named_node_map_create( IXMLDOMNamedNodeMap *dom_map, IXmlNamedNodeMap **out );
static HRESULT xml_dom_impl_create( IXMLDOMImplementation *dom_impl, IXmlDomImplementation **out );
static HRESULT xml_document_create( IXmlDocument **out );

/***********************************************************************
 *      Completed IAsyncAction & IAsyncOperation<XmlDocument *>
 */
struct xml_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_hr;
    BOOL closed;
    BOOL handler_set;
};

static inline struct xml_async_action *impl_from_action( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct xml_async_action, IAsyncAction_iface );
}
static inline struct xml_async_action *impl_from_action_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct xml_async_action, IAsyncInfo_iface );
}

static HRESULT WINAPI xml_action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct xml_async_action *impl = impl_from_action( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        IAsyncAction_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncAction_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI xml_action_AddRef( IAsyncAction *iface )
{
    return InterlockedIncrement( &impl_from_action( iface )->ref );
}
static ULONG WINAPI xml_action_Release( IAsyncAction *iface )
{
    struct xml_async_action *impl = impl_from_action( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xml_action_GetIids( IAsyncAction *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xml_action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( L"Windows.Foundation.IAsyncAction", n );
}
static HRESULT WINAPI xml_action_GetTrustLevel( IAsyncAction *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xml_action_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct xml_async_action *impl = impl_from_action( iface );
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncActionCompletedHandler_AddRef( handler );
        IAsyncAction_AddRef( iface );
        IAsyncActionCompletedHandler_Invoke( handler, iface, status );
        IAsyncActionCompletedHandler_Release( handler );
        IAsyncAction_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI xml_action_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct xml_async_action *impl = impl_from_action( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xml_action_GetResults( IAsyncAction *iface )
{
    struct xml_async_action *impl = impl_from_action( iface );
    HRESULT hr;
    AcquireSRWLockShared( &impl->lock );
    hr = impl->closed ? E_ILLEGAL_METHOD_CALL : impl->error_hr;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncActionVtbl xml_action_vtbl =
{
    xml_action_QueryInterface,
    xml_action_AddRef,
    xml_action_Release,
    xml_action_GetIids,
    xml_action_GetRuntimeClassName,
    xml_action_GetTrustLevel,
    xml_action_put_Completed,
    xml_action_get_Completed,
    xml_action_GetResults,
};

static HRESULT WINAPI xml_action_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return xml_action_QueryInterface( &impl_from_action_info( iface )->IAsyncAction_iface, iid, out );
}
static ULONG WINAPI xml_action_info_AddRef( IAsyncInfo *iface )
{
    return xml_action_AddRef( &impl_from_action_info( iface )->IAsyncAction_iface );
}
static ULONG WINAPI xml_action_info_Release( IAsyncInfo *iface )
{
    return xml_action_Release( &impl_from_action_info( iface )->IAsyncAction_iface );
}
static HRESULT WINAPI xml_action_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **i )
{
    return xml_action_GetIids( &impl_from_action_info( iface )->IAsyncAction_iface, c, i );
}
static HRESULT WINAPI xml_action_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *n )
{
    return xml_action_GetRuntimeClassName( &impl_from_action_info( iface )->IAsyncAction_iface, n );
}
static HRESULT WINAPI xml_action_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *t )
{
    return xml_action_GetTrustLevel( &impl_from_action_info( iface )->IAsyncAction_iface, t );
}
static HRESULT WINAPI xml_action_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct xml_async_action *impl = impl_from_action_info( iface );
    if (!id) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    return S_OK;
}
static HRESULT WINAPI xml_action_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct xml_async_action *impl = impl_from_action_info( iface );
    if (!status) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *status = impl->status;
    return S_OK;
}
static HRESULT WINAPI xml_action_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *hr )
{
    struct xml_async_action *impl = impl_from_action_info( iface );
    if (!hr) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *hr = impl->error_hr;
    return S_OK;
}
static HRESULT WINAPI xml_action_info_Cancel( IAsyncInfo *iface )
{
    return impl_from_action_info( iface )->closed ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI xml_action_info_Close( IAsyncInfo *iface )
{
    struct xml_async_action *impl = impl_from_action_info( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl xml_action_info_vtbl =
{
    xml_action_info_QueryInterface,
    xml_action_info_AddRef,
    xml_action_info_Release,
    xml_action_info_GetIids,
    xml_action_info_GetRuntimeClassName,
    xml_action_info_GetTrustLevel,
    xml_action_info_get_Id,
    xml_action_info_get_Status,
    xml_action_info_get_ErrorCode,
    xml_action_info_Cancel,
    xml_action_info_Close,
};

static HRESULT xml_completed_action_create( HRESULT error_hr, IAsyncAction **out )
{
    struct xml_async_action *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &xml_action_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &xml_action_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->status = FAILED(error_hr) ? Error : Completed;
    impl->error_hr = error_hr;
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

struct xml_async_doc_op
{
    IAsyncOperation_XmlDocument IAsyncOperation_XmlDocument_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_hr;
    BOOL closed;
    BOOL handler_set;
    IXmlDocument *result;
};

static inline struct xml_async_doc_op *impl_from_doc_op( IAsyncOperation_XmlDocument *iface )
{
    return CONTAINING_RECORD( iface, struct xml_async_doc_op, IAsyncOperation_XmlDocument_iface );
}
static inline struct xml_async_doc_op *impl_from_doc_op_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct xml_async_doc_op, IAsyncInfo_iface );
}

static HRESULT WINAPI xml_doc_op_QueryInterface( IAsyncOperation_XmlDocument *iface, REFIID iid, void **out )
{
    struct xml_async_doc_op *impl = impl_from_doc_op( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_XmlDocument ))
    {
        *out = &impl->IAsyncOperation_XmlDocument_iface;
        IAsyncOperation_XmlDocument_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncOperation_XmlDocument_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xml_doc_op_AddRef( IAsyncOperation_XmlDocument *iface )
{
    return InterlockedIncrement( &impl_from_doc_op( iface )->ref );
}
static ULONG WINAPI xml_doc_op_Release( IAsyncOperation_XmlDocument *iface )
{
    struct xml_async_doc_op *impl = impl_from_doc_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IXmlDocument_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xml_doc_op_GetIids( IAsyncOperation_XmlDocument *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IAsyncOperation_XmlDocument, IID_IAsyncInfo };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xml_doc_op_GetRuntimeClassName( IAsyncOperation_XmlDocument *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( L"Windows.Foundation.IAsyncOperation`1<Windows.Data.Xml.Dom.XmlDocument>", n );
}
static HRESULT WINAPI xml_doc_op_GetTrustLevel( IAsyncOperation_XmlDocument *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_put_Completed( IAsyncOperation_XmlDocument *iface,
                                                IAsyncOperationCompletedHandler_XmlDocument *handler )
{
    struct xml_async_doc_op *impl = impl_from_doc_op( iface );
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_METHOD_CALL; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncOperationCompletedHandler_XmlDocument_AddRef( handler );
        IAsyncOperation_XmlDocument_AddRef( iface );
        IAsyncOperationCompletedHandler_XmlDocument_Invoke( handler, iface, status );
        IAsyncOperationCompletedHandler_XmlDocument_Release( handler );
        IAsyncOperation_XmlDocument_Release( iface );
    }
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_get_Completed( IAsyncOperation_XmlDocument *iface,
                                                IAsyncOperationCompletedHandler_XmlDocument **handler )
{
    struct xml_async_doc_op *impl = impl_from_doc_op( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_GetResults( IAsyncOperation_XmlDocument *iface, IXmlDocument **results )
{
    struct xml_async_doc_op *impl = impl_from_doc_op( iface );
    HRESULT hr;

    if (!results) return E_POINTER;
    *results = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Error) hr = impl->error_hr;
    else
    {
        *results = impl->result;
        if (*results) IXmlDocument_AddRef( *results );
        hr = S_OK;
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncOperation_XmlDocumentVtbl xml_doc_op_vtbl =
{
    xml_doc_op_QueryInterface,
    xml_doc_op_AddRef,
    xml_doc_op_Release,
    xml_doc_op_GetIids,
    xml_doc_op_GetRuntimeClassName,
    xml_doc_op_GetTrustLevel,
    xml_doc_op_put_Completed,
    xml_doc_op_get_Completed,
    xml_doc_op_GetResults,
};

static HRESULT WINAPI xml_doc_op_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return xml_doc_op_QueryInterface( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface, iid, out );
}
static ULONG WINAPI xml_doc_op_info_AddRef( IAsyncInfo *iface )
{
    return xml_doc_op_AddRef( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface );
}
static ULONG WINAPI xml_doc_op_info_Release( IAsyncInfo *iface )
{
    return xml_doc_op_Release( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface );
}
static HRESULT WINAPI xml_doc_op_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **i )
{
    return xml_doc_op_GetIids( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface, c, i );
}
static HRESULT WINAPI xml_doc_op_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *n )
{
    return xml_doc_op_GetRuntimeClassName( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface, n );
}
static HRESULT WINAPI xml_doc_op_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *t )
{
    return xml_doc_op_GetTrustLevel( &impl_from_doc_op_info( iface )->IAsyncOperation_XmlDocument_iface, t );
}
static HRESULT WINAPI xml_doc_op_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct xml_async_doc_op *impl = impl_from_doc_op_info( iface );
    if (!id) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct xml_async_doc_op *impl = impl_from_doc_op_info( iface );
    if (!status) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *status = impl->status;
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *hr )
{
    struct xml_async_doc_op *impl = impl_from_doc_op_info( iface );
    if (!hr) return E_POINTER;
    if (impl->closed) return E_ILLEGAL_METHOD_CALL;
    *hr = impl->error_hr;
    return S_OK;
}
static HRESULT WINAPI xml_doc_op_info_Cancel( IAsyncInfo *iface )
{
    return impl_from_doc_op_info( iface )->closed ? E_ILLEGAL_METHOD_CALL : S_OK;
}
static HRESULT WINAPI xml_doc_op_info_Close( IAsyncInfo *iface )
{
    struct xml_async_doc_op *impl = impl_from_doc_op_info( iface );
    IXmlDocument *old = NULL;
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->result;
    impl->result = NULL;
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IXmlDocument_Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl xml_doc_op_info_vtbl =
{
    xml_doc_op_info_QueryInterface,
    xml_doc_op_info_AddRef,
    xml_doc_op_info_Release,
    xml_doc_op_info_GetIids,
    xml_doc_op_info_GetRuntimeClassName,
    xml_doc_op_info_GetTrustLevel,
    xml_doc_op_info_get_Id,
    xml_doc_op_info_get_Status,
    xml_doc_op_info_get_ErrorCode,
    xml_doc_op_info_Cancel,
    xml_doc_op_info_Close,
};

static HRESULT xml_completed_doc_op_create( IXmlDocument *doc, HRESULT error_hr,
                                            IAsyncOperation_XmlDocument **out )
{
    struct xml_async_doc_op *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IAsyncOperation_XmlDocument_iface.lpVtbl = &xml_doc_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &xml_doc_op_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->status = FAILED(error_hr) ? Error : Completed;
    impl->error_hr = error_hr;
    impl->result = doc;
    if (doc) IXmlDocument_AddRef( doc );
    *out = &impl->IAsyncOperation_XmlDocument_iface;
    return S_OK;
}

/***********************************************************************
 *      Windows.Data.Xml.Dom.XmlLoadSettings
 */
struct xml_load_settings
{
    IXmlLoadSettings IXmlLoadSettings_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    UINT32 max_element_depth;
    boolean prohibit_dtd;
    boolean resolve_externals;
    boolean validate_on_parse;
    boolean element_content_whitespace;
};

static inline struct xml_load_settings *impl_from_IXmlLoadSettings( IXmlLoadSettings *iface )
{
    return CONTAINING_RECORD( iface, struct xml_load_settings, IXmlLoadSettings_iface );
}

static HRESULT WINAPI xls_QueryInterface( IXmlLoadSettings *iface, REFIID iid, void **out )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IXmlLoadSettings ))
    {
        *out = iface;
        IXmlLoadSettings_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xls_AddRef( IXmlLoadSettings *iface )
{
    return InterlockedIncrement( &impl_from_IXmlLoadSettings( iface )->ref );
}
static ULONG WINAPI xls_Release( IXmlLoadSettings *iface )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xls_GetIids( IXmlLoadSettings *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IXmlLoadSettings };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xls_GetRuntimeClassName( IXmlLoadSettings *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlLoadSettings, n );
}
static HRESULT WINAPI xls_GetTrustLevel( IXmlLoadSettings *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xls_get_MaxElementDepth( IXmlLoadSettings *iface, UINT32 *value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->max_element_depth;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_put_MaxElementDepth( IXmlLoadSettings *iface, UINT32 value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->max_element_depth = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_get_ProhibitDtd( IXmlLoadSettings *iface, boolean *value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->prohibit_dtd;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_put_ProhibitDtd( IXmlLoadSettings *iface, boolean value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->prohibit_dtd = value ? TRUE : FALSE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_get_ResolveExternals( IXmlLoadSettings *iface, boolean *value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->resolve_externals;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_put_ResolveExternals( IXmlLoadSettings *iface, boolean value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->resolve_externals = value ? TRUE : FALSE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_get_ValidateOnParse( IXmlLoadSettings *iface, boolean *value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->validate_on_parse;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_put_ValidateOnParse( IXmlLoadSettings *iface, boolean value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->validate_on_parse = value ? TRUE : FALSE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_get_ElementContentWhiteSpace( IXmlLoadSettings *iface, boolean *value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->element_content_whitespace;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI xls_put_ElementContentWhiteSpace( IXmlLoadSettings *iface, boolean value )
{
    struct xml_load_settings *impl = impl_from_IXmlLoadSettings( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->element_content_whitespace = value ? TRUE : FALSE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IXmlLoadSettingsVtbl xls_vtbl =
{
    xls_QueryInterface,
    xls_AddRef,
    xls_Release,
    xls_GetIids,
    xls_GetRuntimeClassName,
    xls_GetTrustLevel,
    xls_get_MaxElementDepth,
    xls_put_MaxElementDepth,
    xls_get_ProhibitDtd,
    xls_put_ProhibitDtd,
    xls_get_ResolveExternals,
    xls_put_ResolveExternals,
    xls_get_ValidateOnParse,
    xls_put_ValidateOnParse,
    xls_get_ElementContentWhiteSpace,
    xls_put_ElementContentWhiteSpace,
};

static HRESULT xml_load_settings_create( IXmlLoadSettings **out )
{
    struct xml_load_settings *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IXmlLoadSettings_iface.lpVtbl = &xls_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->max_element_depth = 256;
    impl->prohibit_dtd = TRUE;
    impl->resolve_externals = FALSE;
    impl->validate_on_parse = FALSE;
    impl->element_content_whitespace = TRUE;
    *out = &impl->IXmlLoadSettings_iface;
    return S_OK;
}

static HRESULT WINAPI xls_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI xls_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI xls_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI xls_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xls_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlLoadSettings, n );
}
static HRESULT WINAPI xls_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xls_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IXmlLoadSettings *settings = NULL;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    hr = xml_load_settings_create( &settings );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)settings;
    return hr;
}

static const IActivationFactoryVtbl xls_factory_vtbl =
{
    xls_factory_QueryInterface,
    xls_factory_AddRef,
    xls_factory_Release,
    xls_factory_GetIids,
    xls_factory_GetRuntimeClassName,
    xls_factory_GetTrustLevel,
    xls_factory_ActivateInstance,
};

static IActivationFactory xls_factory_obj = { &xls_factory_vtbl };

/***********************************************************************
 *      Windows.Data.Xml.Dom.XmlDomImplementation
 */
struct xml_dom_impl
{
    IXmlDomImplementation IXmlDomImplementation_iface;
    LONG ref;
    IUnknown *ftm;
    IXMLDOMImplementation *dom_impl;
};

static inline struct xml_dom_impl *impl_from_IXmlDomImplementation( IXmlDomImplementation *iface )
{
    return CONTAINING_RECORD( iface, struct xml_dom_impl, IXmlDomImplementation_iface );
}

static HRESULT WINAPI xdi_QueryInterface( IXmlDomImplementation *iface, REFIID iid, void **out )
{
    struct xml_dom_impl *impl = impl_from_IXmlDomImplementation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IXmlDomImplementation ))
    {
        *out = iface;
        IXmlDomImplementation_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xdi_AddRef( IXmlDomImplementation *iface )
{
    return InterlockedIncrement( &impl_from_IXmlDomImplementation( iface )->ref );
}
static ULONG WINAPI xdi_Release( IXmlDomImplementation *iface )
{
    struct xml_dom_impl *impl = impl_from_IXmlDomImplementation( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dom_impl) IXMLDOMImplementation_Release( impl->dom_impl );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xdi_GetIids( IXmlDomImplementation *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IXmlDomImplementation };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xdi_GetRuntimeClassName( IXmlDomImplementation *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlDomImplementation, n );
}
static HRESULT WINAPI xdi_GetTrustLevel( IXmlDomImplementation *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xdi_HasFeature( IXmlDomImplementation *iface, HSTRING feature, IInspectable *version,
                                      boolean *feature_supported )
{
    struct xml_dom_impl *impl = impl_from_IXmlDomImplementation( iface );
    BSTR bfeat, bver = NULL;
    VARIANT_BOOL supported = VARIANT_FALSE;
    HRESULT hr;

    if (!feature_supported) return E_POINTER;
    *feature_supported = FALSE;

    bfeat = xml_bstr_from_hstring( feature );
    if (version && FAILED(hr = xml_unbox_to_bstr( version, &bver )))
    {
        SysFreeString( bfeat );
        return hr;
    }
    hr = IXMLDOMImplementation_hasFeature( impl->dom_impl, bfeat, bver, &supported );
    SysFreeString( bfeat );
    SysFreeString( bver );
    if (SUCCEEDED(hr)) *feature_supported = (supported != VARIANT_FALSE);
    return hr;
}

static const IXmlDomImplementationVtbl xdi_vtbl =
{
    xdi_QueryInterface,
    xdi_AddRef,
    xdi_Release,
    xdi_GetIids,
    xdi_GetRuntimeClassName,
    xdi_GetTrustLevel,
    xdi_HasFeature,
};

static HRESULT xml_dom_impl_create( IXMLDOMImplementation *dom_impl, IXmlDomImplementation **out )
{
    struct xml_dom_impl *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!dom_impl) return S_OK;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IXmlDomImplementation_iface.lpVtbl = &xdi_vtbl;
    impl->ref = 1;
    impl->dom_impl = dom_impl;
    IXMLDOMImplementation_AddRef( dom_impl );
    *out = &impl->IXmlDomImplementation_iface;
    return S_OK;
}

/***********************************************************************
 *      IIterator<IXmlNode *> (shared by XmlNodeList & XmlNamedNodeMap)
 */
struct xml_node_iterator
{
    IIterator_IXmlNode IIterator_IXmlNode_iface;
    LONG ref;
    IUnknown *ftm;
    IVectorView_IXmlNode *view;
    UINT32 index;
    UINT32 size;
};

static inline struct xml_node_iterator *impl_from_IIterator_IXmlNode( IIterator_IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_node_iterator, IIterator_IXmlNode_iface );
}

static HRESULT WINAPI xni_QueryInterface( IIterator_IXmlNode *iface, REFIID iid, void **out )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IIterator_IXmlNode ))
    {
        *out = iface;
        IIterator_IXmlNode_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xni_AddRef( IIterator_IXmlNode *iface )
{
    return InterlockedIncrement( &impl_from_IIterator_IXmlNode( iface )->ref );
}
static ULONG WINAPI xni_Release( IIterator_IXmlNode *iface )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVectorView_IXmlNode_Release( impl->view );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xni_GetIids( IIterator_IXmlNode *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IIterator_IXmlNode };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xni_GetRuntimeClassName( IIterator_IXmlNode *iface, HSTRING *n )
{
    if (!n) return E_POINTER;
    *n = NULL;
    return S_OK;
}
static HRESULT WINAPI xni_GetTrustLevel( IIterator_IXmlNode *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xni_get_Current( IIterator_IXmlNode *iface, IXmlNode **value )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (impl->index >= impl->size) return E_BOUNDS;
    return IVectorView_IXmlNode_GetAt( impl->view, impl->index, value );
}
static HRESULT WINAPI xni_get_HasCurrent( IIterator_IXmlNode *iface, boolean *value )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    if (!value) return E_POINTER;
    *value = impl->index < impl->size;
    return S_OK;
}
static HRESULT WINAPI xni_MoveNext( IIterator_IXmlNode *iface, boolean *value )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    if (!value) return E_POINTER;
    if (impl->index < impl->size) impl->index++;
    *value = impl->index < impl->size;
    return S_OK;
}
static HRESULT WINAPI xni_GetMany( IIterator_IXmlNode *iface, UINT32 items_size, IXmlNode **items, UINT32 *count )
{
    struct xml_node_iterator *impl = impl_from_IIterator_IXmlNode( iface );
    UINT32 i = 0;
    HRESULT hr = S_OK;

    if (!count) return E_POINTER;
    *count = 0;
    if (items_size && !items) return E_INVALIDARG;

    for (i = 0; i < items_size && impl->index < impl->size; i++, impl->index++)
    {
        if (FAILED(hr = IVectorView_IXmlNode_GetAt( impl->view, impl->index, &items[i] )))
        {
            while (i--) IXmlNode_Release( items[i] );
            return hr;
        }
    }
    *count = i;
    return S_OK;
}

static const IIterator_IXmlNodeVtbl xni_vtbl =
{
    xni_QueryInterface,
    xni_AddRef,
    xni_Release,
    xni_GetIids,
    xni_GetRuntimeClassName,
    xni_GetTrustLevel,
    xni_get_Current,
    xni_get_HasCurrent,
    xni_MoveNext,
    xni_GetMany,
};

static HRESULT xml_node_iterator_create( IVectorView_IXmlNode *view, IIterator_IXmlNode **out )
{
    struct xml_node_iterator *impl;
    UINT32 size = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = IVectorView_IXmlNode_get_Size( view, &size ))) return hr;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IIterator_IXmlNode_iface.lpVtbl = &xni_vtbl;
    impl->ref = 1;
    impl->view = view;
    IVectorView_IXmlNode_AddRef( view );
    impl->size = size;
    *out = &impl->IIterator_IXmlNode_iface;
    return S_OK;
}

/***********************************************************************
 *      Windows.Data.Xml.Dom.XmlNodeList
 */
struct xml_node_list
{
    IXmlNodeList IXmlNodeList_iface;
    IVectorView_IXmlNode IVectorView_IXmlNode_iface;
    IIterable_IXmlNode IIterable_IXmlNode_iface;
    LONG ref;
    IUnknown *ftm;
    IXMLDOMNodeList *dom_list;
};

static inline struct xml_node_list *impl_from_IXmlNodeList( IXmlNodeList *iface )
{
    return CONTAINING_RECORD( iface, struct xml_node_list, IXmlNodeList_iface );
}
static inline struct xml_node_list *impl_from_xnl_IVectorView( IVectorView_IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_node_list, IVectorView_IXmlNode_iface );
}
static inline struct xml_node_list *impl_from_xnl_IIterable( IIterable_IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_node_list, IIterable_IXmlNode_iface );
}

static HRESULT WINAPI xnl_QueryInterface( IXmlNodeList *iface, REFIID iid, void **out )
{
    struct xml_node_list *impl = impl_from_IXmlNodeList( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IXmlNodeList ))
    {
        *out = &impl->IXmlNodeList_iface;
        IXmlNodeList_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IVectorView_IXmlNode ))
    {
        *out = &impl->IVectorView_IXmlNode_iface;
        IXmlNodeList_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IXmlNode ))
    {
        *out = &impl->IIterable_IXmlNode_iface;
        IXmlNodeList_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xnl_AddRef( IXmlNodeList *iface )
{
    return InterlockedIncrement( &impl_from_IXmlNodeList( iface )->ref );
}
static ULONG WINAPI xnl_Release( IXmlNodeList *iface )
{
    struct xml_node_list *impl = impl_from_IXmlNodeList( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dom_list) IXMLDOMNodeList_Release( impl->dom_list );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xnl_GetIids( IXmlNodeList *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IXmlNodeList, IID_IVectorView_IXmlNode, IID_IIterable_IXmlNode };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xnl_GetRuntimeClassName( IXmlNodeList *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlNodeList, n );
}
static HRESULT WINAPI xnl_GetTrustLevel( IXmlNodeList *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xnl_get_Length( IXmlNodeList *iface, UINT32 *value )
{
    struct xml_node_list *impl = impl_from_IXmlNodeList( iface );
    LONG len = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    if (!impl->dom_list) return S_OK;
    hr = IXMLDOMNodeList_get_length( impl->dom_list, &len );
    if (SUCCEEDED(hr)) *value = len > 0 ? (UINT32)len : 0;
    return hr;
}
static HRESULT WINAPI xnl_Item( IXmlNodeList *iface, UINT32 index, IXmlNode **node )
{
    struct xml_node_list *impl = impl_from_IXmlNodeList( iface );
    IXMLDOMNode *dom_node = NULL;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!impl->dom_list) return S_OK;

    hr = IXMLDOMNodeList_get_item( impl->dom_list, (LONG)index, &dom_node );
    if (FAILED(hr) || !dom_node) return S_OK;
    hr = xml_node_wrap( dom_node, node );
    IXMLDOMNode_Release( dom_node );
    return hr;
}

static const IXmlNodeListVtbl xnl_vtbl =
{
    xnl_QueryInterface,
    xnl_AddRef,
    xnl_Release,
    xnl_GetIids,
    xnl_GetRuntimeClassName,
    xnl_GetTrustLevel,
    xnl_get_Length,
    xnl_Item,
};

static HRESULT WINAPI xnl_vv_QueryInterface( IVectorView_IXmlNode *iface, REFIID iid, void **out )
{
    return xnl_QueryInterface( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface, iid, out );
}
static ULONG WINAPI xnl_vv_AddRef( IVectorView_IXmlNode *iface )
{
    return xnl_AddRef( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface );
}
static ULONG WINAPI xnl_vv_Release( IVectorView_IXmlNode *iface )
{
    return xnl_Release( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface );
}
static HRESULT WINAPI xnl_vv_GetIids( IVectorView_IXmlNode *iface, ULONG *c, IID **i )
{
    return xnl_GetIids( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface, c, i );
}
static HRESULT WINAPI xnl_vv_GetRuntimeClassName( IVectorView_IXmlNode *iface, HSTRING *n )
{
    return xnl_GetRuntimeClassName( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface, n );
}
static HRESULT WINAPI xnl_vv_GetTrustLevel( IVectorView_IXmlNode *iface, TrustLevel *t )
{
    return xnl_GetTrustLevel( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface, t );
}
static HRESULT WINAPI xnl_vv_GetAt( IVectorView_IXmlNode *iface, UINT32 index, IXmlNode **value )
{
    struct xml_node_list *impl = impl_from_xnl_IVectorView( iface );
    UINT32 len = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = xnl_get_Length( &impl->IXmlNodeList_iface, &len ))) return hr;
    if (index >= len) return E_BOUNDS;
    return xnl_Item( &impl->IXmlNodeList_iface, index, value );
}
static HRESULT WINAPI xnl_vv_get_Size( IVectorView_IXmlNode *iface, UINT32 *value )
{
    return xnl_get_Length( &impl_from_xnl_IVectorView( iface )->IXmlNodeList_iface, value );
}
static HRESULT WINAPI xnl_vv_IndexOf( IVectorView_IXmlNode *iface, IXmlNode *element, UINT32 *index, boolean *found )
{
    struct xml_node_list *impl = impl_from_xnl_IVectorView( iface );
    IXMLDOMNode *target;
    UINT32 len = 0, i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    target = xml_node_unwrap( (IUnknown *)element );
    if (!target || !impl->dom_list) return S_OK;

    xnl_get_Length( &impl->IXmlNodeList_iface, &len );
    for (i = 0; i < len; i++)
    {
        IXMLDOMNode *item = NULL;
        if (SUCCEEDED(IXMLDOMNodeList_get_item( impl->dom_list, (LONG)i, &item )) && item)
        {
            IUnknown *u1 = NULL, *u2 = NULL;
            BOOL eq = FALSE;
            if (SUCCEEDED(IXMLDOMNode_QueryInterface( target, &IID_IUnknown, (void **)&u1 )) &&
                SUCCEEDED(IXMLDOMNode_QueryInterface( item, &IID_IUnknown, (void **)&u2 )))
                eq = (u1 == u2);
            if (u1) IUnknown_Release( u1 );
            if (u2) IUnknown_Release( u2 );
            IXMLDOMNode_Release( item );
            if (eq)
            {
                *index = i;
                *found = TRUE;
                return S_OK;
            }
        }
    }
    return S_OK;
}
static HRESULT WINAPI xnl_vv_GetMany( IVectorView_IXmlNode *iface, UINT32 start_index,
                                      UINT32 items_size, IXmlNode **items, UINT32 *count )
{
    struct xml_node_list *impl = impl_from_xnl_IVectorView( iface );
    UINT32 len = 0, i = 0;
    HRESULT hr = S_OK;

    if (!count) return E_POINTER;
    *count = 0;
    if (items_size && !items) return E_INVALIDARG;
    if (FAILED(hr = xnl_get_Length( &impl->IXmlNodeList_iface, &len ))) return hr;
    if (start_index > len) return E_BOUNDS;

    for (i = 0; i < items_size && start_index + i < len; i++)
    {
        if (FAILED(hr = xnl_Item( &impl->IXmlNodeList_iface, start_index + i, &items[i] )))
        {
            while (i--) IXmlNode_Release( items[i] );
            return hr;
        }
    }
    *count = i;
    return S_OK;
}

static const IVectorView_IXmlNodeVtbl xnl_vv_vtbl =
{
    xnl_vv_QueryInterface,
    xnl_vv_AddRef,
    xnl_vv_Release,
    xnl_vv_GetIids,
    xnl_vv_GetRuntimeClassName,
    xnl_vv_GetTrustLevel,
    xnl_vv_GetAt,
    xnl_vv_get_Size,
    xnl_vv_IndexOf,
    xnl_vv_GetMany,
};

static HRESULT WINAPI xnl_it_QueryInterface( IIterable_IXmlNode *iface, REFIID iid, void **out )
{
    return xnl_QueryInterface( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface, iid, out );
}
static ULONG WINAPI xnl_it_AddRef( IIterable_IXmlNode *iface )
{
    return xnl_AddRef( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface );
}
static ULONG WINAPI xnl_it_Release( IIterable_IXmlNode *iface )
{
    return xnl_Release( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface );
}
static HRESULT WINAPI xnl_it_GetIids( IIterable_IXmlNode *iface, ULONG *c, IID **i )
{
    return xnl_GetIids( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface, c, i );
}
static HRESULT WINAPI xnl_it_GetRuntimeClassName( IIterable_IXmlNode *iface, HSTRING *n )
{
    return xnl_GetRuntimeClassName( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface, n );
}
static HRESULT WINAPI xnl_it_GetTrustLevel( IIterable_IXmlNode *iface, TrustLevel *t )
{
    return xnl_GetTrustLevel( &impl_from_xnl_IIterable( iface )->IXmlNodeList_iface, t );
}
static HRESULT WINAPI xnl_it_First( IIterable_IXmlNode *iface, IIterator_IXmlNode **value )
{
    struct xml_node_list *impl = impl_from_xnl_IIterable( iface );
    return xml_node_iterator_create( &impl->IVectorView_IXmlNode_iface, value );
}

static const IIterable_IXmlNodeVtbl xnl_it_vtbl =
{
    xnl_it_QueryInterface,
    xnl_it_AddRef,
    xnl_it_Release,
    xnl_it_GetIids,
    xnl_it_GetRuntimeClassName,
    xnl_it_GetTrustLevel,
    xnl_it_First,
};

static HRESULT xml_node_list_create( IXMLDOMNodeList *dom_list, IXmlNodeList **out )
{
    struct xml_node_list *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IXmlNodeList_iface.lpVtbl = &xnl_vtbl;
    impl->IVectorView_IXmlNode_iface.lpVtbl = &xnl_vv_vtbl;
    impl->IIterable_IXmlNode_iface.lpVtbl = &xnl_it_vtbl;
    impl->ref = 1;
    impl->dom_list = dom_list;
    if (dom_list) IXMLDOMNodeList_AddRef( dom_list );
    *out = &impl->IXmlNodeList_iface;
    return S_OK;
}

/***********************************************************************
 *      Windows.Data.Xml.Dom.XmlNamedNodeMap
 */
struct xml_named_node_map
{
    IXmlNamedNodeMap IXmlNamedNodeMap_iface;
    IVectorView_IXmlNode IVectorView_IXmlNode_iface;
    IIterable_IXmlNode IIterable_IXmlNode_iface;
    LONG ref;
    IUnknown *ftm;
    IXMLDOMNamedNodeMap *dom_map;
};

static inline struct xml_named_node_map *impl_from_IXmlNamedNodeMap( IXmlNamedNodeMap *iface )
{
    return CONTAINING_RECORD( iface, struct xml_named_node_map, IXmlNamedNodeMap_iface );
}
static inline struct xml_named_node_map *impl_from_xnm_IVectorView( IVectorView_IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_named_node_map, IVectorView_IXmlNode_iface );
}
static inline struct xml_named_node_map *impl_from_xnm_IIterable( IIterable_IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_named_node_map, IIterable_IXmlNode_iface );
}

static HRESULT WINAPI xnm_QueryInterface( IXmlNamedNodeMap *iface, REFIID iid, void **out )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IXmlNamedNodeMap ))
    {
        *out = &impl->IXmlNamedNodeMap_iface;
        IXmlNamedNodeMap_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IVectorView_IXmlNode ))
    {
        *out = &impl->IVectorView_IXmlNode_iface;
        IXmlNamedNodeMap_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_IXmlNode ))
    {
        *out = &impl->IIterable_IXmlNode_iface;
        IXmlNamedNodeMap_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xnm_AddRef( IXmlNamedNodeMap *iface )
{
    return InterlockedIncrement( &impl_from_IXmlNamedNodeMap( iface )->ref );
}
static ULONG WINAPI xnm_Release( IXmlNamedNodeMap *iface )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dom_map) IXMLDOMNamedNodeMap_Release( impl->dom_map );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI xnm_GetIids( IXmlNamedNodeMap *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IXmlNamedNodeMap, IID_IVectorView_IXmlNode, IID_IIterable_IXmlNode };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xnm_GetRuntimeClassName( IXmlNamedNodeMap *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlNamedNodeMap, n );
}
static HRESULT WINAPI xnm_GetTrustLevel( IXmlNamedNodeMap *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xnm_get_Length( IXmlNamedNodeMap *iface, UINT32 *value )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    LONG len = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = 0;
    if (!impl->dom_map) return S_OK;
    hr = IXMLDOMNamedNodeMap_get_length( impl->dom_map, &len );
    if (SUCCEEDED(hr)) *value = len > 0 ? (UINT32)len : 0;
    return hr;
}
static HRESULT WINAPI xnm_Item( IXmlNamedNodeMap *iface, UINT32 index, IXmlNode **node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *dom_node = NULL;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!impl->dom_map) return S_OK;

    hr = IXMLDOMNamedNodeMap_get_item( impl->dom_map, (LONG)index, &dom_node );
    if (FAILED(hr) || !dom_node) return S_OK;
    hr = xml_node_wrap( dom_node, node );
    IXMLDOMNode_Release( dom_node );
    return hr;
}
static HRESULT WINAPI xnm_GetNamedItem( IXmlNamedNodeMap *iface, HSTRING name, IXmlNode **node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *dom_node = NULL;
    BSTR bname;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!name) return E_INVALIDARG;
    if (!impl->dom_map) return S_OK;

    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMNamedNodeMap_getNamedItem( impl->dom_map, bname, &dom_node );
    SysFreeString( bname );
    if (FAILED(hr)) return hr;
    if (!dom_node) return S_OK;
    hr = xml_node_wrap( dom_node, node );
    IXMLDOMNode_Release( dom_node );
    return hr;
}
static HRESULT WINAPI xnm_SetNamedItem( IXmlNamedNodeMap *iface, IXmlNode *node, IXmlNode **previous_node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *in_dom, *out_dom = NULL;
    HRESULT hr;

    if (!previous_node) return E_POINTER;
    *previous_node = NULL;
    if (!node || !impl->dom_map) return E_INVALIDARG;
    in_dom = xml_node_unwrap( (IUnknown *)node );
    if (!in_dom) return E_INVALIDARG;

    hr = IXMLDOMNamedNodeMap_setNamedItem( impl->dom_map, in_dom, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, previous_node );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}
static HRESULT WINAPI xnm_RemoveNamedItem( IXmlNamedNodeMap *iface, HSTRING name, IXmlNode **previous_node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *out_dom = NULL;
    BSTR bname;
    HRESULT hr;

    if (!previous_node) return E_POINTER;
    *previous_node = NULL;
    if (!name || !impl->dom_map) return E_INVALIDARG;

    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMNamedNodeMap_removeNamedItem( impl->dom_map, bname, &out_dom );
    SysFreeString( bname );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, previous_node );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}
static HRESULT WINAPI xnm_GetNamedItemNS( IXmlNamedNodeMap *iface, IInspectable *namespace_uri,
                                          HSTRING name, IXmlNode **node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *dom_node = NULL;
    BSTR bname, bns = NULL;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!name) return E_INVALIDARG;
    if (!impl->dom_map) return S_OK;
    if (namespace_uri && FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;

    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMNamedNodeMap_getQualifiedItem( impl->dom_map, bname, bns, &dom_node );
    SysFreeString( bname );
    SysFreeString( bns );
    if (FAILED(hr)) return hr;
    if (!dom_node) return S_OK;
    hr = xml_node_wrap( dom_node, node );
    IXMLDOMNode_Release( dom_node );
    return hr;
}
static HRESULT WINAPI xnm_RemoveNamedItemNS( IXmlNamedNodeMap *iface, IInspectable *namespace_uri,
                                             HSTRING name, IXmlNode **previous_node )
{
    struct xml_named_node_map *impl = impl_from_IXmlNamedNodeMap( iface );
    IXMLDOMNode *out_dom = NULL;
    BSTR bname, bns = NULL;
    HRESULT hr;

    if (!previous_node) return E_POINTER;
    *previous_node = NULL;
    if (!name || !impl->dom_map) return E_INVALIDARG;
    if (namespace_uri && FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;

    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMNamedNodeMap_removeQualifiedItem( impl->dom_map, bname, bns, &out_dom );
    SysFreeString( bname );
    SysFreeString( bns );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, previous_node );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}
static HRESULT WINAPI xnm_SetNamedItemNS( IXmlNamedNodeMap *iface, IXmlNode *node, IXmlNode **previous_node )
{
    return xnm_SetNamedItem( iface, node, previous_node );
}

static const IXmlNamedNodeMapVtbl xnm_vtbl =
{
    xnm_QueryInterface,
    xnm_AddRef,
    xnm_Release,
    xnm_GetIids,
    xnm_GetRuntimeClassName,
    xnm_GetTrustLevel,
    xnm_get_Length,
    xnm_Item,
    xnm_GetNamedItem,
    xnm_SetNamedItem,
    xnm_RemoveNamedItem,
    xnm_GetNamedItemNS,
    xnm_RemoveNamedItemNS,
    xnm_SetNamedItemNS,
};

static HRESULT WINAPI xnm_vv_QueryInterface( IVectorView_IXmlNode *iface, REFIID iid, void **out )
{
    return xnm_QueryInterface( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface, iid, out );
}
static ULONG WINAPI xnm_vv_AddRef( IVectorView_IXmlNode *iface )
{
    return xnm_AddRef( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface );
}
static ULONG WINAPI xnm_vv_Release( IVectorView_IXmlNode *iface )
{
    return xnm_Release( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface );
}
static HRESULT WINAPI xnm_vv_GetIids( IVectorView_IXmlNode *iface, ULONG *c, IID **i )
{
    return xnm_GetIids( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface, c, i );
}
static HRESULT WINAPI xnm_vv_GetRuntimeClassName( IVectorView_IXmlNode *iface, HSTRING *n )
{
    return xnm_GetRuntimeClassName( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface, n );
}
static HRESULT WINAPI xnm_vv_GetTrustLevel( IVectorView_IXmlNode *iface, TrustLevel *t )
{
    return xnm_GetTrustLevel( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface, t );
}
static HRESULT WINAPI xnm_vv_GetAt( IVectorView_IXmlNode *iface, UINT32 index, IXmlNode **value )
{
    struct xml_named_node_map *impl = impl_from_xnm_IVectorView( iface );
    UINT32 len = 0;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = xnm_get_Length( &impl->IXmlNamedNodeMap_iface, &len ))) return hr;
    if (index >= len) return E_BOUNDS;
    return xnm_Item( &impl->IXmlNamedNodeMap_iface, index, value );
}
static HRESULT WINAPI xnm_vv_get_Size( IVectorView_IXmlNode *iface, UINT32 *value )
{
    return xnm_get_Length( &impl_from_xnm_IVectorView( iface )->IXmlNamedNodeMap_iface, value );
}
static HRESULT WINAPI xnm_vv_IndexOf( IVectorView_IXmlNode *iface, IXmlNode *element, UINT32 *index, boolean *found )
{
    struct xml_named_node_map *impl = impl_from_xnm_IVectorView( iface );
    IXMLDOMNode *target;
    UINT32 len = 0, i;

    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    target = xml_node_unwrap( (IUnknown *)element );
    if (!target || !impl->dom_map) return S_OK;

    xnm_get_Length( &impl->IXmlNamedNodeMap_iface, &len );
    for (i = 0; i < len; i++)
    {
        IXMLDOMNode *item = NULL;
        if (SUCCEEDED(IXMLDOMNamedNodeMap_get_item( impl->dom_map, (LONG)i, &item )) && item)
        {
            IUnknown *u1 = NULL, *u2 = NULL;
            BOOL eq = FALSE;
            if (SUCCEEDED(IXMLDOMNode_QueryInterface( target, &IID_IUnknown, (void **)&u1 )) &&
                SUCCEEDED(IXMLDOMNode_QueryInterface( item, &IID_IUnknown, (void **)&u2 )))
                eq = (u1 == u2);
            if (u1) IUnknown_Release( u1 );
            if (u2) IUnknown_Release( u2 );
            IXMLDOMNode_Release( item );
            if (eq)
            {
                *index = i;
                *found = TRUE;
                return S_OK;
            }
        }
    }
    return S_OK;
}
static HRESULT WINAPI xnm_vv_GetMany( IVectorView_IXmlNode *iface, UINT32 start_index,
                                      UINT32 items_size, IXmlNode **items, UINT32 *count )
{
    struct xml_named_node_map *impl = impl_from_xnm_IVectorView( iface );
    UINT32 len = 0, i = 0;
    HRESULT hr = S_OK;

    if (!count) return E_POINTER;
    *count = 0;
    if (items_size && !items) return E_INVALIDARG;
    if (FAILED(hr = xnm_get_Length( &impl->IXmlNamedNodeMap_iface, &len ))) return hr;
    if (start_index > len) return E_BOUNDS;

    for (i = 0; i < items_size && start_index + i < len; i++)
    {
        if (FAILED(hr = xnm_Item( &impl->IXmlNamedNodeMap_iface, start_index + i, &items[i] )))
        {
            while (i--) IXmlNode_Release( items[i] );
            return hr;
        }
    }
    *count = i;
    return S_OK;
}

static const IVectorView_IXmlNodeVtbl xnm_vv_vtbl =
{
    xnm_vv_QueryInterface,
    xnm_vv_AddRef,
    xnm_vv_Release,
    xnm_vv_GetIids,
    xnm_vv_GetRuntimeClassName,
    xnm_vv_GetTrustLevel,
    xnm_vv_GetAt,
    xnm_vv_get_Size,
    xnm_vv_IndexOf,
    xnm_vv_GetMany,
};

static HRESULT WINAPI xnm_it_QueryInterface( IIterable_IXmlNode *iface, REFIID iid, void **out )
{
    return xnm_QueryInterface( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface, iid, out );
}
static ULONG WINAPI xnm_it_AddRef( IIterable_IXmlNode *iface )
{
    return xnm_AddRef( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface );
}
static ULONG WINAPI xnm_it_Release( IIterable_IXmlNode *iface )
{
    return xnm_Release( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface );
}
static HRESULT WINAPI xnm_it_GetIids( IIterable_IXmlNode *iface, ULONG *c, IID **i )
{
    return xnm_GetIids( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface, c, i );
}
static HRESULT WINAPI xnm_it_GetRuntimeClassName( IIterable_IXmlNode *iface, HSTRING *n )
{
    return xnm_GetRuntimeClassName( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface, n );
}
static HRESULT WINAPI xnm_it_GetTrustLevel( IIterable_IXmlNode *iface, TrustLevel *t )
{
    return xnm_GetTrustLevel( &impl_from_xnm_IIterable( iface )->IXmlNamedNodeMap_iface, t );
}
static HRESULT WINAPI xnm_it_First( IIterable_IXmlNode *iface, IIterator_IXmlNode **value )
{
    struct xml_named_node_map *impl = impl_from_xnm_IIterable( iface );
    return xml_node_iterator_create( &impl->IVectorView_IXmlNode_iface, value );
}

static const IIterable_IXmlNodeVtbl xnm_it_vtbl =
{
    xnm_it_QueryInterface,
    xnm_it_AddRef,
    xnm_it_Release,
    xnm_it_GetIids,
    xnm_it_GetRuntimeClassName,
    xnm_it_GetTrustLevel,
    xnm_it_First,
};

static HRESULT xml_named_node_map_create( IXMLDOMNamedNodeMap *dom_map, IXmlNamedNodeMap **out )
{
    struct xml_named_node_map *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!dom_map) return S_OK;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IXmlNamedNodeMap_iface.lpVtbl = &xnm_vtbl;
    impl->IVectorView_IXmlNode_iface.lpVtbl = &xnm_vv_vtbl;
    impl->IIterable_IXmlNode_iface.lpVtbl = &xnm_it_vtbl;
    impl->ref = 1;
    impl->dom_map = dom_map;
    IXMLDOMNamedNodeMap_AddRef( dom_map );
    *out = &impl->IXmlNamedNodeMap_iface;
    return S_OK;
}

/***********************************************************************
 *      Unified WinRT XmlNode wrapper (all 12 DOM NodeTypes)
 */
struct xml_node
{
    IXmlNode IXmlNode_iface;
    IXmlNodeSelector IXmlNodeSelector_iface;
    IXmlNodeSerializer IXmlNodeSerializer_iface;
    IXmlDocument IXmlDocument_iface;
    IXmlDocumentIO IXmlDocumentIO_iface;
    IXmlDocumentIO2 IXmlDocumentIO2_iface;
    IXmlElement IXmlElement_iface;
    IXmlAttribute IXmlAttribute_iface;
    IXmlCharacterData IXmlCharacterData_iface;
    IXmlText IXmlText_iface;
    IXmlCDataSection IXmlCDataSection_iface;
    IXmlComment IXmlComment_iface;
    IXmlDocumentFragment IXmlDocumentFragment_iface;
    IXmlDocumentType IXmlDocumentType_iface;
    IXmlProcessingInstruction IXmlProcessingInstruction_iface;
    IXmlEntityReference IXmlEntityReference_iface;
    IDtdEntity IDtdEntity_iface;
    IDtdNotation IDtdNotation_iface;

    LONG ref;
    IUnknown *ftm;
    NodeType node_type;
    IXMLDOMNode *dom_node;
    IXMLDOMDocument2 *dom_doc; /* non-NULL only for NodeType_DocumentNode */
};

static const IXmlNodeVtbl xml_node_vtbl;

static inline struct xml_node *impl_from_IXmlNode( IXmlNode *iface )
{
    return CONTAINING_RECORD( iface, struct xml_node, IXmlNode_iface );
}

#define XML_NODE_DELEGATE_IINSPECTABLE( pfx, iface_type ) \
static inline struct xml_node *impl_from_##iface_type( iface_type *iface ) \
{ \
    return CONTAINING_RECORD( iface, struct xml_node, iface_type##_iface ); \
} \
static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out ) \
{ \
    return xml_node_QueryInterface( &impl_from_##iface_type( iface )->IXmlNode_iface, iid, out ); \
} \
static ULONG WINAPI pfx##_AddRef( iface_type *iface ) \
{ \
    return xml_node_AddRef( &impl_from_##iface_type( iface )->IXmlNode_iface ); \
} \
static ULONG WINAPI pfx##_Release( iface_type *iface ) \
{ \
    return xml_node_Release( &impl_from_##iface_type( iface )->IXmlNode_iface ); \
} \
static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *c, IID **i ) \
{ \
    return xml_node_GetIids( &impl_from_##iface_type( iface )->IXmlNode_iface, c, i ); \
} \
static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *n ) \
{ \
    return xml_node_GetRuntimeClassName( &impl_from_##iface_type( iface )->IXmlNode_iface, n ); \
} \
static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *t ) \
{ \
    return xml_node_GetTrustLevel( &impl_from_##iface_type( iface )->IXmlNode_iface, t ); \
}

static IXMLDOMNode *xml_node_unwrap( IUnknown *unk )
{
    IXmlNode *node = NULL;
    IXMLDOMNode *dom = NULL;
    if (!unk) return NULL;
    if (SUCCEEDED(IUnknown_QueryInterface( unk, &IID_IXmlNode, (void **)&node )) && node)
    {
        if (node->lpVtbl == &xml_node_vtbl)
            dom = impl_from_IXmlNode( node )->dom_node;
        IXmlNode_Release( node );
    }
    return dom;
}

static HRESULT WINAPI xml_node_QueryInterface( IXmlNode *iface, REFIID iid, void **out )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IXmlNode ))
    {
        *out = &impl->IXmlNode_iface;
        IXmlNode_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IXmlNodeSelector ))
    {
        *out = &impl->IXmlNodeSelector_iface;
        IXmlNode_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IXmlNodeSerializer ))
    {
        *out = &impl->IXmlNodeSerializer_iface;
        IXmlNode_AddRef( iface );
        return S_OK;
    }

    switch (impl->node_type)
    {
    case NodeType_DocumentNode:
        if (IsEqualGUID( iid, &IID_IXmlDocument )) { *out = &impl->IXmlDocument_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlDocumentIO )) { *out = &impl->IXmlDocumentIO_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlDocumentIO2 )) { *out = &impl->IXmlDocumentIO2_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_ElementNode:
        if (IsEqualGUID( iid, &IID_IXmlElement )) { *out = &impl->IXmlElement_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_AttributeNode:
        if (IsEqualGUID( iid, &IID_IXmlAttribute )) { *out = &impl->IXmlAttribute_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_TextNode:
        if (IsEqualGUID( iid, &IID_IXmlText )) { *out = &impl->IXmlText_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlCharacterData )) { *out = &impl->IXmlCharacterData_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_DataSectionNode:
        if (IsEqualGUID( iid, &IID_IXmlCDataSection )) { *out = &impl->IXmlCDataSection_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlText )) { *out = &impl->IXmlText_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlCharacterData )) { *out = &impl->IXmlCharacterData_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_CommentNode:
        if (IsEqualGUID( iid, &IID_IXmlComment )) { *out = &impl->IXmlComment_iface; IXmlNode_AddRef( iface ); return S_OK; }
        if (IsEqualGUID( iid, &IID_IXmlCharacterData )) { *out = &impl->IXmlCharacterData_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_DocumentFragmentNode:
        if (IsEqualGUID( iid, &IID_IXmlDocumentFragment )) { *out = &impl->IXmlDocumentFragment_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_DocumentTypeNode:
        if (IsEqualGUID( iid, &IID_IXmlDocumentType )) { *out = &impl->IXmlDocumentType_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_ProcessingInstructionNode:
        if (IsEqualGUID( iid, &IID_IXmlProcessingInstruction )) { *out = &impl->IXmlProcessingInstruction_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_EntityReferenceNode:
        if (IsEqualGUID( iid, &IID_IXmlEntityReference )) { *out = &impl->IXmlEntityReference_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_EntityNode:
        if (IsEqualGUID( iid, &IID_IDtdEntity )) { *out = &impl->IDtdEntity_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    case NodeType_NotationNode:
        if (IsEqualGUID( iid, &IID_IDtdNotation )) { *out = &impl->IDtdNotation_iface; IXmlNode_AddRef( iface ); return S_OK; }
        break;
    default:
        break;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );

    WARN( "node_type=%d: %s not implemented.\n", impl->node_type, debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI xml_node_AddRef( IXmlNode *iface )
{
    return InterlockedIncrement( &impl_from_IXmlNode( iface )->ref );
}

static ULONG WINAPI xml_node_Release( IXmlNode *iface )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dom_doc) IXMLDOMDocument2_Release( impl->dom_doc );
        if (impl->dom_node) IXMLDOMNode_Release( impl->dom_node );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI xml_node_GetIids( IXmlNode *iface, ULONG *iid_count, IID **iids )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IID list[8];
    ULONG n = 0;

    switch (impl->node_type)
    {
    case NodeType_DocumentNode:
        list[n++] = IID_IXmlDocument;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        list[n++] = IID_IXmlDocumentIO;
        list[n++] = IID_IXmlDocumentIO2;
        break;
    case NodeType_ElementNode:
        list[n++] = IID_IXmlElement;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    case NodeType_AttributeNode:
        list[n++] = IID_IXmlAttribute;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    case NodeType_TextNode:
        list[n++] = IID_IXmlText;
        list[n++] = IID_IXmlCharacterData;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    case NodeType_DataSectionNode:
        list[n++] = IID_IXmlCDataSection;
        list[n++] = IID_IXmlText;
        list[n++] = IID_IXmlCharacterData;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    case NodeType_CommentNode:
        list[n++] = IID_IXmlComment;
        list[n++] = IID_IXmlCharacterData;
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    default:
        list[n++] = IID_IXmlNode;
        list[n++] = IID_IXmlNodeSerializer;
        list[n++] = IID_IXmlNodeSelector;
        break;
    }
    return xml_copy_iids( list, n, iid_count, iids );
}

static HRESULT WINAPI xml_node_GetRuntimeClassName( IXmlNode *iface, HSTRING *class_name )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    switch (impl->node_type)
    {
    case NodeType_DocumentNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlDocument, class_name );
    case NodeType_ElementNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlElement, class_name );
    case NodeType_AttributeNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlAttribute, class_name );
    case NodeType_TextNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlText, class_name );
    case NodeType_DataSectionNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlCDataSection, class_name );
    case NodeType_CommentNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlComment, class_name );
    case NodeType_DocumentFragmentNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlDocumentFragment, class_name );
    case NodeType_DocumentTypeNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlDocumentType, class_name );
    case NodeType_ProcessingInstructionNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlProcessingInstruction, class_name );
    case NodeType_EntityReferenceNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlEntityReference, class_name );
    case NodeType_EntityNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_DtdEntity, class_name );
    case NodeType_NotationNode: return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_DtdNotation, class_name );
    default: return xml_hstring_from_wstr( L"", class_name );
    }
}

static HRESULT WINAPI xml_node_GetTrustLevel( IXmlNode *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI xml_node_get_NodeValue( IXmlNode *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    VARIANT var;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    VariantInit( &var );
    hr = IXMLDOMNode_get_nodeValue( impl->dom_node, &var );
    if (FAILED(hr)) return hr;
    if (V_VT(&var) == VT_BSTR && V_BSTR(&var))
        hr = xml_box_bstr( V_BSTR(&var), value );
    else
        hr = S_OK;
    VariantClear( &var );
    return hr;
}

static HRESULT WINAPI xml_node_put_NodeValue( IXmlNode *iface, IInspectable *value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    VARIANT var;
    BSTR bstr = NULL;
    HRESULT hr;

    if (FAILED(hr = xml_unbox_to_bstr( value, &bstr ))) return hr;
    VariantInit( &var );
    if (bstr)
    {
        V_VT(&var) = VT_BSTR;
        V_BSTR(&var) = bstr;
    }
    else
        V_VT(&var) = VT_NULL;
    hr = IXMLDOMNode_put_nodeValue( impl->dom_node, var );
    VariantClear( &var );
    return hr;
}

static HRESULT WINAPI xml_node_get_NodeType( IXmlNode *iface, NodeType *value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    if (!value) return E_POINTER;
    *value = impl->node_type;
    return S_OK;
}

static HRESULT WINAPI xml_node_get_NodeName( IXmlNode *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_nodeName( impl->dom_node, &bstr );
    if (FAILED(hr)) return hr;
    hr = xml_hstring_from_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}

static HRESULT WINAPI xml_node_get_ParentNode( IXmlNode *iface, IXmlNode **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *parent = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_parentNode( impl->dom_node, &parent );
    if (FAILED(hr) || !parent) return S_OK;
    hr = xml_node_wrap( parent, value );
    IXMLDOMNode_Release( parent );
    return hr;
}

static HRESULT WINAPI xml_node_get_ChildNodes( IXmlNode *iface, IXmlNodeList **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNodeList *list = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_childNodes( impl->dom_node, &list );
    if (FAILED(hr)) return hr;
    hr = xml_node_list_create( list, value );
    if (list) IXMLDOMNodeList_Release( list );
    return hr;
}

static HRESULT WINAPI xml_node_get_FirstChild( IXmlNode *iface, IXmlNode **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *child = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_firstChild( impl->dom_node, &child );
    if (FAILED(hr) || !child) return S_OK;
    hr = xml_node_wrap( child, value );
    IXMLDOMNode_Release( child );
    return hr;
}

static HRESULT WINAPI xml_node_get_LastChild( IXmlNode *iface, IXmlNode **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *child = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_lastChild( impl->dom_node, &child );
    if (FAILED(hr) || !child) return S_OK;
    hr = xml_node_wrap( child, value );
    IXMLDOMNode_Release( child );
    return hr;
}

static HRESULT WINAPI xml_node_get_PreviousSibling( IXmlNode *iface, IXmlNode **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *sib = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_previousSibling( impl->dom_node, &sib );
    if (FAILED(hr) || !sib) return S_OK;
    hr = xml_node_wrap( sib, value );
    IXMLDOMNode_Release( sib );
    return hr;
}

static HRESULT WINAPI xml_node_get_NextSibling( IXmlNode *iface, IXmlNode **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *sib = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_nextSibling( impl->dom_node, &sib );
    if (FAILED(hr) || !sib) return S_OK;
    hr = xml_node_wrap( sib, value );
    IXMLDOMNode_Release( sib );
    return hr;
}

static HRESULT WINAPI xml_node_get_Attributes( IXmlNode *iface, IXmlNamedNodeMap **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNamedNodeMap *map = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_attributes( impl->dom_node, &map );
    if (FAILED(hr) || !map) return S_OK;
    hr = xml_named_node_map_create( map, value );
    IXMLDOMNamedNodeMap_Release( map );
    return hr;
}

static HRESULT WINAPI xml_node_HasChildNodes( IXmlNode *iface, boolean *value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    VARIANT_BOOL has = VARIANT_FALSE;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = FALSE;
    hr = IXMLDOMNode_hasChildNodes( impl->dom_node, &has );
    if (SUCCEEDED(hr)) *value = (has != VARIANT_FALSE);
    return hr;
}

static HRESULT WINAPI xml_node_get_OwnerDocument( IXmlNode *iface, IXmlDocument **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMDocument *doc = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (impl->node_type == NodeType_DocumentNode) return S_OK;
    hr = IXMLDOMNode_get_ownerDocument( impl->dom_node, &doc );
    if (FAILED(hr) || !doc) return S_OK;
    hr = xml_node_wrap_as( (IXMLDOMNode *)doc, &IID_IXmlDocument, (void **)value );
    IXMLDOMDocument_Release( doc );
    return hr;
}

static HRESULT WINAPI xml_node_InsertBefore( IXmlNode *iface, IXmlNode *new_child,
                                             IXmlNode *reference_child, IXmlNode **inserted_child )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *new_dom, *ref_dom = NULL, *out_dom = NULL;
    VARIANT ref_var;
    HRESULT hr;

    if (!inserted_child) return E_POINTER;
    *inserted_child = NULL;
    new_dom = xml_node_unwrap( (IUnknown *)new_child );
    if (!new_dom) return E_INVALIDARG;

    VariantInit( &ref_var );
    if (reference_child)
    {
        ref_dom = xml_node_unwrap( (IUnknown *)reference_child );
        if (!ref_dom) return E_INVALIDARG;
        V_VT(&ref_var) = VT_UNKNOWN;
        V_UNKNOWN(&ref_var) = (IUnknown *)ref_dom;
    }
    else
        V_VT(&ref_var) = VT_NULL;

    hr = IXMLDOMNode_insertBefore( impl->dom_node, new_dom, ref_var, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, inserted_child );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}

static HRESULT WINAPI xml_node_ReplaceChild( IXmlNode *iface, IXmlNode *new_child,
                                             IXmlNode *reference_child, IXmlNode **previous_child )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *new_dom, *ref_dom, *out_dom = NULL;
    HRESULT hr;

    if (!previous_child) return E_POINTER;
    *previous_child = NULL;
    new_dom = xml_node_unwrap( (IUnknown *)new_child );
    ref_dom = xml_node_unwrap( (IUnknown *)reference_child );
    if (!new_dom || !ref_dom) return E_INVALIDARG;

    hr = IXMLDOMNode_replaceChild( impl->dom_node, new_dom, ref_dom, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, previous_child );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}

static HRESULT WINAPI xml_node_RemoveChild( IXmlNode *iface, IXmlNode *child_node, IXmlNode **removed_child )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *child_dom, *out_dom = NULL;
    HRESULT hr;

    if (!removed_child) return E_POINTER;
    *removed_child = NULL;
    child_dom = xml_node_unwrap( (IUnknown *)child_node );
    if (!child_dom) return E_INVALIDARG;

    hr = IXMLDOMNode_removeChild( impl->dom_node, child_dom, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, removed_child );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}

static HRESULT WINAPI xml_node_AppendChild( IXmlNode *iface, IXmlNode *new_child, IXmlNode **appended_child )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *child_dom, *out_dom = NULL;
    HRESULT hr;

    if (!appended_child) return E_POINTER;
    *appended_child = NULL;
    child_dom = xml_node_unwrap( (IUnknown *)new_child );
    if (!child_dom) return E_INVALIDARG;

    hr = IXMLDOMNode_appendChild( impl->dom_node, child_dom, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, appended_child );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}

static HRESULT WINAPI xml_node_CloneNode( IXmlNode *iface, boolean deep, IXmlNode **new_node )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMNode *out_dom = NULL;
    HRESULT hr;

    if (!new_node) return E_POINTER;
    *new_node = NULL;

    hr = IXMLDOMNode_cloneNode( impl->dom_node, deep ? VARIANT_TRUE : VARIANT_FALSE, &out_dom );
    if (FAILED(hr)) return hr;
    if (out_dom)
    {
        hr = xml_node_wrap( out_dom, new_node );
        IXMLDOMNode_Release( out_dom );
    }
    return hr;
}

static HRESULT WINAPI xml_node_get_NamespaceUri( IXmlNode *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_namespaceURI( impl->dom_node, &bstr );
    if (FAILED(hr) || !bstr || !SysStringLen( bstr ))
    {
        SysFreeString( bstr );
        return S_OK;
    }
    hr = xml_box_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}

static HRESULT WINAPI xml_node_get_LocalName( IXmlNode *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_baseName( impl->dom_node, &bstr );
    if (FAILED(hr) || !bstr || !SysStringLen( bstr ))
    {
        SysFreeString( bstr );
        return S_OK;
    }
    hr = xml_box_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}

static HRESULT WINAPI xml_node_get_Prefix( IXmlNode *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_prefix( impl->dom_node, &bstr );
    if (FAILED(hr) || !bstr || !SysStringLen( bstr ))
    {
        SysFreeString( bstr );
        return S_OK;
    }
    hr = xml_box_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}

static HRESULT WINAPI xml_node_Normalize( IXmlNode *iface )
{
    struct xml_node *impl = impl_from_IXmlNode( iface );
    IXMLDOMElement *elem = NULL;
    HRESULT hr;

    if (SUCCEEDED(IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem )))
    {
        hr = IXMLDOMElement_normalize( elem );
        IXMLDOMElement_Release( elem );
        return hr;
    }
    return S_OK;
}

static HRESULT WINAPI xml_node_put_Prefix( IXmlNode *iface, IInspectable *value )
{
    FIXME( "(%p, %p) stub\n", iface, value );
    return E_NOTIMPL;
}

static const IXmlNodeVtbl xml_node_vtbl =
{
    xml_node_QueryInterface,
    xml_node_AddRef,
    xml_node_Release,
    xml_node_GetIids,
    xml_node_GetRuntimeClassName,
    xml_node_GetTrustLevel,
    xml_node_get_NodeValue,
    xml_node_put_NodeValue,
    xml_node_get_NodeType,
    xml_node_get_NodeName,
    xml_node_get_ParentNode,
    xml_node_get_ChildNodes,
    xml_node_get_FirstChild,
    xml_node_get_LastChild,
    xml_node_get_PreviousSibling,
    xml_node_get_NextSibling,
    xml_node_get_Attributes,
    xml_node_HasChildNodes,
    xml_node_get_OwnerDocument,
    xml_node_InsertBefore,
    xml_node_ReplaceChild,
    xml_node_RemoveChild,
    xml_node_AppendChild,
    xml_node_CloneNode,
    xml_node_get_NamespaceUri,
    xml_node_get_LocalName,
    xml_node_get_Prefix,
    xml_node_Normalize,
    xml_node_put_Prefix,
};

/***********************************************************************
 *      IXmlNodeSelector
 */
XML_NODE_DELEGATE_IINSPECTABLE( xnsel, IXmlNodeSelector )

static IXMLDOMDocument2 *xml_node_get_owner_doc2( struct xml_node *impl )
{
    IXMLDOMDocument *doc = NULL;
    IXMLDOMDocument2 *doc2 = NULL;
    if (impl->dom_doc)
    {
        IXMLDOMDocument2_AddRef( impl->dom_doc );
        return impl->dom_doc;
    }
    if (SUCCEEDED(IXMLDOMNode_get_ownerDocument( impl->dom_node, &doc )) && doc)
    {
        IXMLDOMDocument_QueryInterface( doc, &IID_IXMLDOMDocument2, (void **)&doc2 );
        IXMLDOMDocument_Release( doc );
    }
    return doc2;
}

static HRESULT WINAPI xnsel_SelectSingleNode( IXmlNodeSelector *iface, HSTRING xpath, IXmlNode **node )
{
    struct xml_node *impl = impl_from_IXmlNodeSelector( iface );
    IXMLDOMNode *found = NULL;
    BSTR bxpath;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!xpath) return E_INVALIDARG;

    bxpath = xml_bstr_from_hstring( xpath );
    hr = IXMLDOMNode_selectSingleNode( impl->dom_node, bxpath, &found );
    SysFreeString( bxpath );
    if (FAILED(hr)) return hr;
    if (!found) return S_OK;
    hr = xml_node_wrap( found, node );
    IXMLDOMNode_Release( found );
    return hr;
}

static HRESULT WINAPI xnsel_SelectNodes( IXmlNodeSelector *iface, HSTRING xpath, IXmlNodeList **node_list )
{
    struct xml_node *impl = impl_from_IXmlNodeSelector( iface );
    IXMLDOMNodeList *list = NULL;
    BSTR bxpath;
    HRESULT hr;

    if (!node_list) return E_POINTER;
    *node_list = NULL;
    if (!xpath) return E_INVALIDARG;

    bxpath = xml_bstr_from_hstring( xpath );
    hr = IXMLDOMNode_selectNodes( impl->dom_node, bxpath, &list );
    SysFreeString( bxpath );
    if (FAILED(hr)) return hr;
    hr = xml_node_list_create( list, node_list );
    if (list) IXMLDOMNodeList_Release( list );
    return hr;
}

static HRESULT WINAPI xnsel_SelectSingleNodeNS( IXmlNodeSelector *iface, HSTRING xpath,
                                                IInspectable *namespaces, IXmlNode **node )
{
    struct xml_node *impl = impl_from_IXmlNodeSelector( iface );
    IXMLDOMDocument2 *doc2 = NULL;
    BSTR bns = NULL, bprop = NULL;
    VARIANT prev_ns, new_ns;
    BOOL saved = FALSE;
    HRESULT hr;

    if (!node) return E_POINTER;
    *node = NULL;
    if (!xpath) return E_INVALIDARG;

    VariantInit( &prev_ns );
    VariantInit( &new_ns );

    if (namespaces)
    {
        if (FAILED(hr = xml_unbox_to_bstr( namespaces, &bns ))) return hr;
        doc2 = xml_node_get_owner_doc2( impl );
        if (doc2)
        {
            bprop = SysAllocString( L"SelectionNamespaces" );
            if (SUCCEEDED(IXMLDOMDocument2_getProperty( doc2, bprop, &prev_ns )))
                saved = TRUE;
            V_VT(&new_ns) = VT_BSTR;
            V_BSTR(&new_ns) = bns;
            bns = NULL;
            IXMLDOMDocument2_setProperty( doc2, bprop, new_ns );
        }
        SysFreeString( bns );
    }

    hr = xnsel_SelectSingleNode( iface, xpath, node );

    if (doc2)
    {
        if (saved) IXMLDOMDocument2_setProperty( doc2, bprop, prev_ns );
        SysFreeString( bprop );
        IXMLDOMDocument2_Release( doc2 );
    }
    VariantClear( &prev_ns );
    VariantClear( &new_ns );
    return hr;
}

static HRESULT WINAPI xnsel_SelectNodesNS( IXmlNodeSelector *iface, HSTRING xpath,
                                           IInspectable *namespaces, IXmlNodeList **node_list )
{
    struct xml_node *impl = impl_from_IXmlNodeSelector( iface );
    IXMLDOMDocument2 *doc2 = NULL;
    BSTR bns = NULL, bprop = NULL;
    VARIANT prev_ns, new_ns;
    BOOL saved = FALSE;
    HRESULT hr;

    if (!node_list) return E_POINTER;
    *node_list = NULL;
    if (!xpath) return E_INVALIDARG;

    VariantInit( &prev_ns );
    VariantInit( &new_ns );

    if (namespaces)
    {
        if (FAILED(hr = xml_unbox_to_bstr( namespaces, &bns ))) return hr;
        doc2 = xml_node_get_owner_doc2( impl );
        if (doc2)
        {
            bprop = SysAllocString( L"SelectionNamespaces" );
            if (SUCCEEDED(IXMLDOMDocument2_getProperty( doc2, bprop, &prev_ns )))
                saved = TRUE;
            V_VT(&new_ns) = VT_BSTR;
            V_BSTR(&new_ns) = bns;
            bns = NULL;
            IXMLDOMDocument2_setProperty( doc2, bprop, new_ns );
        }
        SysFreeString( bns );
    }

    hr = xnsel_SelectNodes( iface, xpath, node_list );

    if (doc2)
    {
        if (saved) IXMLDOMDocument2_setProperty( doc2, bprop, prev_ns );
        SysFreeString( bprop );
        IXMLDOMDocument2_Release( doc2 );
    }
    VariantClear( &prev_ns );
    VariantClear( &new_ns );
    return hr;
}

static const IXmlNodeSelectorVtbl xnsel_vtbl =
{
    xnsel_QueryInterface,
    xnsel_AddRef,
    xnsel_Release,
    xnsel_GetIids,
    xnsel_GetRuntimeClassName,
    xnsel_GetTrustLevel,
    xnsel_SelectSingleNode,
    xnsel_SelectNodes,
    xnsel_SelectSingleNodeNS,
    xnsel_SelectNodesNS,
};

/***********************************************************************
 *      IXmlNodeSerializer
 */
XML_NODE_DELEGATE_IINSPECTABLE( xnser, IXmlNodeSerializer )

static HRESULT WINAPI xnser_GetXml( IXmlNodeSerializer *iface, HSTRING *outer_xml )
{
    struct xml_node *impl = impl_from_IXmlNodeSerializer( iface );
    BSTR bxml = NULL;
    HRESULT hr;

    if (!outer_xml) return E_POINTER;
    *outer_xml = NULL;
    hr = IXMLDOMNode_get_xml( impl->dom_node, &bxml );
    if (FAILED(hr)) return hr;
    hr = xml_hstring_from_bstr( bxml, outer_xml );
    SysFreeString( bxml );
    return hr;
}

static HRESULT WINAPI xnser_get_InnerText( IXmlNodeSerializer *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlNodeSerializer( iface );
    BSTR btext = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMNode_get_text( impl->dom_node, &btext );
    if (FAILED(hr)) return hr;
    hr = xml_hstring_from_bstr( btext, value );
    SysFreeString( btext );
    return hr;
}

static HRESULT WINAPI xnser_put_InnerText( IXmlNodeSerializer *iface, HSTRING value )
{
    struct xml_node *impl = impl_from_IXmlNodeSerializer( iface );
    BSTR btext = xml_bstr_from_hstring( value );
    HRESULT hr = IXMLDOMNode_put_text( impl->dom_node, btext );
    SysFreeString( btext );
    return hr;
}

static const IXmlNodeSerializerVtbl xnser_vtbl =
{
    xnser_QueryInterface,
    xnser_AddRef,
    xnser_Release,
    xnser_GetIids,
    xnser_GetRuntimeClassName,
    xnser_GetTrustLevel,
    xnser_GetXml,
    xnser_get_InnerText,
    xnser_put_InnerText,
};

/***********************************************************************
 *      IXmlElement
 */
XML_NODE_DELEGATE_IINSPECTABLE( xelem, IXmlElement )

static HRESULT WINAPI xelem_get_TagName( IXmlElement *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;
    hr = IXMLDOMElement_get_tagName( elem, &bstr );
    IXMLDOMElement_Release( elem );
    if (SUCCEEDED(hr)) hr = xml_hstring_from_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}

static HRESULT WINAPI xelem_GetAttribute( IXmlElement *iface, HSTRING attribute_name, HSTRING *attribute_value )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    BSTR bname;
    VARIANT var;
    HRESULT hr;

    if (!attribute_value) return E_POINTER;
    *attribute_value = NULL;
    if (!attribute_name) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;

    VariantInit( &var );
    bname = xml_bstr_from_hstring( attribute_name );
    hr = IXMLDOMElement_getAttribute( elem, bname, &var );
    SysFreeString( bname );
    IXMLDOMElement_Release( elem );
    if (FAILED(hr)) return hr;
    if (V_VT(&var) == VT_BSTR)
        hr = xml_hstring_from_bstr( V_BSTR(&var), attribute_value );
    else
        hr = WindowsCreateString( L"", 0, attribute_value );
    VariantClear( &var );
    return hr;
}

static HRESULT WINAPI xelem_SetAttribute( IXmlElement *iface, HSTRING attribute_name, HSTRING attribute_value )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    BSTR bname, bval;
    VARIANT var;
    HRESULT hr;

    if (!attribute_name) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;

    bname = xml_bstr_from_hstring( attribute_name );
    bval = xml_bstr_from_hstring( attribute_value );
    VariantInit( &var );
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = bval;
    hr = IXMLDOMElement_setAttribute( elem, bname, var );
    SysFreeString( bname );
    VariantClear( &var );
    IXMLDOMElement_Release( elem );
    return hr;
}

static HRESULT WINAPI xelem_RemoveAttribute( IXmlElement *iface, HSTRING attribute_name )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    BSTR bname;
    HRESULT hr;

    if (!attribute_name) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;
    bname = xml_bstr_from_hstring( attribute_name );
    hr = IXMLDOMElement_removeAttribute( elem, bname );
    SysFreeString( bname );
    IXMLDOMElement_Release( elem );
    return hr;
}

static HRESULT WINAPI xelem_GetAttributeNode( IXmlElement *iface, HSTRING attribute_name, IXmlAttribute **attribute_node )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    IXMLDOMAttribute *attr = NULL;
    BSTR bname;
    HRESULT hr;

    if (!attribute_node) return E_POINTER;
    *attribute_node = NULL;
    if (!attribute_name) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;

    bname = xml_bstr_from_hstring( attribute_name );
    hr = IXMLDOMElement_getAttributeNode( elem, bname, &attr );
    SysFreeString( bname );
    IXMLDOMElement_Release( elem );
    if (FAILED(hr) || !attr) return S_OK;
    hr = xml_node_wrap_as( (IXMLDOMNode *)attr, &IID_IXmlAttribute, (void **)attribute_node );
    IXMLDOMAttribute_Release( attr );
    return hr;
}

static HRESULT WINAPI xelem_SetAttributeNode( IXmlElement *iface, IXmlAttribute *new_attribute, IXmlAttribute **previous_attribute )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    IXMLDOMAttribute *in_attr = NULL, *old_attr = NULL;
    IXMLDOMNode *in_dom;
    HRESULT hr;

    if (!previous_attribute) return E_POINTER;
    *previous_attribute = NULL;
    in_dom = xml_node_unwrap( (IUnknown *)new_attribute );
    if (!in_dom) return E_INVALIDARG;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( in_dom, &IID_IXMLDOMAttribute, (void **)&in_attr ))) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem )))
    {
        IXMLDOMAttribute_Release( in_attr );
        return hr;
    }
    hr = IXMLDOMElement_setAttributeNode( elem, in_attr, &old_attr );
    IXMLDOMElement_Release( elem );
    IXMLDOMAttribute_Release( in_attr );
    if (FAILED(hr)) return hr;
    if (old_attr)
    {
        hr = xml_node_wrap_as( (IXMLDOMNode *)old_attr, &IID_IXmlAttribute, (void **)previous_attribute );
        IXMLDOMAttribute_Release( old_attr );
    }
    return hr;
}

static HRESULT WINAPI xelem_RemoveAttributeNode( IXmlElement *iface, IXmlAttribute *attribute_node, IXmlAttribute **removed_attribute )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    IXMLDOMAttribute *in_attr = NULL, *out_attr = NULL;
    IXMLDOMNode *in_dom;
    HRESULT hr;

    if (!removed_attribute) return E_POINTER;
    *removed_attribute = NULL;
    in_dom = xml_node_unwrap( (IUnknown *)attribute_node );
    if (!in_dom) return E_INVALIDARG;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( in_dom, &IID_IXMLDOMAttribute, (void **)&in_attr ))) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem )))
    {
        IXMLDOMAttribute_Release( in_attr );
        return hr;
    }
    hr = IXMLDOMElement_removeAttributeNode( elem, in_attr, &out_attr );
    IXMLDOMElement_Release( elem );
    IXMLDOMAttribute_Release( in_attr );
    if (FAILED(hr)) return hr;
    if (out_attr)
    {
        hr = xml_node_wrap_as( (IXMLDOMNode *)out_attr, &IID_IXmlAttribute, (void **)removed_attribute );
        IXMLDOMAttribute_Release( out_attr );
    }
    return hr;
}

static HRESULT WINAPI xelem_GetElementsByTagName( IXmlElement *iface, HSTRING tag_name, IXmlNodeList **elements )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMElement *elem = NULL;
    IXMLDOMNodeList *list = NULL;
    BSTR btag;
    HRESULT hr;

    if (!elements) return E_POINTER;
    *elements = NULL;
    if (!tag_name) return E_INVALIDARG;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMElement, (void **)&elem ))) return hr;

    btag = xml_bstr_from_hstring( tag_name );
    hr = IXMLDOMElement_getElementsByTagName( elem, btag, &list );
    SysFreeString( btag );
    IXMLDOMElement_Release( elem );
    if (FAILED(hr)) return hr;
    hr = xml_node_list_create( list, elements );
    if (list) IXMLDOMNodeList_Release( list );
    return hr;
}

static HRESULT WINAPI xelem_SetAttributeNS( IXmlElement *iface, IInspectable *namespace_uri,
                                            HSTRING qualified_name, HSTRING value )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMDocument2 *doc2;
    IXMLDOMNode *attr_dom = NULL, *prev_dom = NULL;
    IXMLDOMNamedNodeMap *attrs = NULL;
    BSTR bqname, bns = NULL, bval;
    VARIANT type_var, val_var;
    HRESULT hr;

    if (!qualified_name) return E_INVALIDARG;
    if (!namespace_uri) return xelem_SetAttribute( iface, qualified_name, value );
    if (FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;

    doc2 = xml_node_get_owner_doc2( impl );
    if (!doc2) { SysFreeString( bns ); return E_FAIL; }

    bqname = xml_bstr_from_hstring( qualified_name );
    VariantInit( &type_var );
    V_VT(&type_var) = VT_I4;
    V_I4(&type_var) = NODE_ATTRIBUTE;
    hr = IXMLDOMDocument2_createNode( doc2, type_var, bqname, bns, &attr_dom );
    SysFreeString( bqname );
    SysFreeString( bns );
    IXMLDOMDocument2_Release( doc2 );
    if (FAILED(hr)) return hr;

    bval = xml_bstr_from_hstring( value );
    VariantInit( &val_var );
    V_VT(&val_var) = VT_BSTR;
    V_BSTR(&val_var) = bval;
    hr = IXMLDOMNode_put_nodeValue( attr_dom, val_var );
    VariantClear( &val_var );

    if (SUCCEEDED(hr))
        hr = IXMLDOMNode_get_attributes( impl->dom_node, &attrs );
    if (SUCCEEDED(hr) && attrs)
    {
        hr = IXMLDOMNamedNodeMap_setNamedItem( attrs, attr_dom, &prev_dom );
        if (prev_dom) IXMLDOMNode_Release( prev_dom );
        IXMLDOMNamedNodeMap_Release( attrs );
    }
    IXMLDOMNode_Release( attr_dom );
    return hr;
}

static HRESULT WINAPI xelem_GetAttributeNS( IXmlElement *iface, IInspectable *namespace_uri,
                                            HSTRING local_name, HSTRING *value )
{
    IXmlAttribute *attr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!local_name) return E_INVALIDARG;
    if (!namespace_uri) return xelem_GetAttribute( iface, local_name, value );

    hr = IXmlElement_GetAttributeNodeNS( iface, namespace_uri, local_name, &attr );
    if (FAILED(hr)) return hr;
    if (!attr) return WindowsCreateString( L"", 0, value );
    hr = IXmlAttribute_get_Value( attr, value );
    IXmlAttribute_Release( attr );
    return hr;
}

static HRESULT WINAPI xelem_RemoveAttributeNS( IXmlElement *iface, IInspectable *namespace_uri, HSTRING local_name )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMNamedNodeMap *attrs = NULL;
    IXMLDOMNode *removed = NULL;
    BSTR bname, bns = NULL;
    HRESULT hr;

    if (!local_name) return E_INVALIDARG;
    if (!namespace_uri) return xelem_RemoveAttribute( iface, local_name );
    if (FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;
    if (FAILED(hr = IXMLDOMNode_get_attributes( impl->dom_node, &attrs )) || !attrs)
    {
        SysFreeString( bns );
        return hr;
    }
    bname = xml_bstr_from_hstring( local_name );
    hr = IXMLDOMNamedNodeMap_removeQualifiedItem( attrs, bname, bns, &removed );
    SysFreeString( bname );
    SysFreeString( bns );
    if (removed) IXMLDOMNode_Release( removed );
    IXMLDOMNamedNodeMap_Release( attrs );
    return hr;
}

static HRESULT WINAPI xelem_SetAttributeNodeNS( IXmlElement *iface, IXmlAttribute *new_attribute, IXmlAttribute **previous_attribute )
{
    return xelem_SetAttributeNode( iface, new_attribute, previous_attribute );
}

static HRESULT WINAPI xelem_GetAttributeNodeNS( IXmlElement *iface, IInspectable *namespace_uri,
                                                HSTRING local_name, IXmlAttribute **previous_attribute )
{
    struct xml_node *impl = impl_from_IXmlElement( iface );
    IXMLDOMNamedNodeMap *attrs = NULL;
    IXMLDOMNode *found = NULL;
    BSTR bname, bns = NULL;
    HRESULT hr;

    if (!previous_attribute) return E_POINTER;
    *previous_attribute = NULL;
    if (!local_name) return E_INVALIDARG;
    if (!namespace_uri) return xelem_GetAttributeNode( iface, local_name, previous_attribute );
    if (FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;
    if (FAILED(hr = IXMLDOMNode_get_attributes( impl->dom_node, &attrs )) || !attrs)
    {
        SysFreeString( bns );
        return S_OK;
    }
    bname = xml_bstr_from_hstring( local_name );
    hr = IXMLDOMNamedNodeMap_getQualifiedItem( attrs, bname, bns, &found );
    SysFreeString( bname );
    SysFreeString( bns );
    IXMLDOMNamedNodeMap_Release( attrs );
    if (FAILED(hr) || !found) return S_OK;
    hr = xml_node_wrap_as( found, &IID_IXmlAttribute, (void **)previous_attribute );
    IXMLDOMNode_Release( found );
    return hr;
}

static const IXmlElementVtbl xelem_vtbl =
{
    xelem_QueryInterface,
    xelem_AddRef,
    xelem_Release,
    xelem_GetIids,
    xelem_GetRuntimeClassName,
    xelem_GetTrustLevel,
    xelem_get_TagName,
    xelem_GetAttribute,
    xelem_SetAttribute,
    xelem_RemoveAttribute,
    xelem_GetAttributeNode,
    xelem_SetAttributeNode,
    xelem_RemoveAttributeNode,
    xelem_GetElementsByTagName,
    xelem_SetAttributeNS,
    xelem_GetAttributeNS,
    xelem_RemoveAttributeNS,
    xelem_SetAttributeNodeNS,
    xelem_GetAttributeNodeNS,
};

/***********************************************************************
 *      IXmlAttribute
 */
XML_NODE_DELEGATE_IINSPECTABLE( xattr, IXmlAttribute )

static HRESULT WINAPI xattr_get_Name( IXmlAttribute *iface, HSTRING *value )
{
    return xml_node_get_NodeName( &impl_from_IXmlAttribute( iface )->IXmlNode_iface, value );
}
static HRESULT WINAPI xattr_get_Specified( IXmlAttribute *iface, boolean *value )
{
    struct xml_node *impl = impl_from_IXmlAttribute( iface );
    VARIANT_BOOL spec = VARIANT_TRUE;
    HRESULT hr;
    if (!value) return E_POINTER;
    hr = IXMLDOMNode_get_specified( impl->dom_node, &spec );
    *value = SUCCEEDED(hr) ? (spec != VARIANT_FALSE) : TRUE;
    return S_OK;
}
static HRESULT WINAPI xattr_get_Value( IXmlAttribute *iface, HSTRING *value )
{
    return xnser_get_InnerText( &impl_from_IXmlAttribute( iface )->IXmlNodeSerializer_iface, value );
}
static HRESULT WINAPI xattr_put_Value( IXmlAttribute *iface, HSTRING value )
{
    return xnser_put_InnerText( &impl_from_IXmlAttribute( iface )->IXmlNodeSerializer_iface, value );
}

static const IXmlAttributeVtbl xattr_vtbl =
{
    xattr_QueryInterface,
    xattr_AddRef,
    xattr_Release,
    xattr_GetIids,
    xattr_GetRuntimeClassName,
    xattr_GetTrustLevel,
    xattr_get_Name,
    xattr_get_Specified,
    xattr_get_Value,
    xattr_put_Value,
};

/***********************************************************************
 *      IXmlCharacterData, IXmlText, IXmlCDataSection, IXmlComment
 */
XML_NODE_DELEGATE_IINSPECTABLE( xcd, IXmlCharacterData )

static HRESULT WINAPI xcd_get_Data( IXmlCharacterData *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    hr = IXMLDOMCharacterData_get_data( cd, &bstr );
    IXMLDOMCharacterData_Release( cd );
    if (SUCCEEDED(hr)) hr = xml_hstring_from_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}
static HRESULT WINAPI xcd_put_Data( IXmlCharacterData *iface, HSTRING value )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    bstr = xml_bstr_from_hstring( value );
    hr = IXMLDOMCharacterData_put_data( cd, bstr );
    SysFreeString( bstr );
    IXMLDOMCharacterData_Release( cd );
    return hr;
}
static HRESULT WINAPI xcd_get_Length( IXmlCharacterData *iface, UINT32 *value )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    LONG len = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    hr = IXMLDOMCharacterData_get_length( cd, &len );
    IXMLDOMCharacterData_Release( cd );
    if (SUCCEEDED(hr)) *value = len > 0 ? (UINT32)len : 0;
    return hr;
}
static HRESULT WINAPI xcd_SubstringData( IXmlCharacterData *iface, UINT32 offset, UINT32 count, HSTRING *data )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr = NULL;
    HRESULT hr;

    if (!data) return E_POINTER;
    *data = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    hr = IXMLDOMCharacterData_substringData( cd, (LONG)offset, (LONG)count, &bstr );
    IXMLDOMCharacterData_Release( cd );
    if (SUCCEEDED(hr)) hr = xml_hstring_from_bstr( bstr, data );
    SysFreeString( bstr );
    return hr;
}
static HRESULT WINAPI xcd_AppendData( IXmlCharacterData *iface, HSTRING data )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    bstr = xml_bstr_from_hstring( data );
    hr = IXMLDOMCharacterData_appendData( cd, bstr );
    SysFreeString( bstr );
    IXMLDOMCharacterData_Release( cd );
    return hr;
}
static HRESULT WINAPI xcd_InsertData( IXmlCharacterData *iface, UINT32 offset, HSTRING data )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    bstr = xml_bstr_from_hstring( data );
    hr = IXMLDOMCharacterData_insertData( cd, (LONG)offset, bstr );
    SysFreeString( bstr );
    IXMLDOMCharacterData_Release( cd );
    return hr;
}
static HRESULT WINAPI xcd_DeleteData( IXmlCharacterData *iface, UINT32 offset, UINT32 count )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    hr = IXMLDOMCharacterData_deleteData( cd, (LONG)offset, (LONG)count );
    IXMLDOMCharacterData_Release( cd );
    return hr;
}
static HRESULT WINAPI xcd_ReplaceData( IXmlCharacterData *iface, UINT32 offset, UINT32 count, HSTRING data )
{
    struct xml_node *impl = impl_from_IXmlCharacterData( iface );
    IXMLDOMCharacterData *cd = NULL;
    BSTR bstr;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMCharacterData, (void **)&cd ))) return hr;
    bstr = xml_bstr_from_hstring( data );
    hr = IXMLDOMCharacterData_replaceData( cd, (LONG)offset, (LONG)count, bstr );
    SysFreeString( bstr );
    IXMLDOMCharacterData_Release( cd );
    return hr;
}

static const IXmlCharacterDataVtbl xcd_vtbl =
{
    xcd_QueryInterface,
    xcd_AddRef,
    xcd_Release,
    xcd_GetIids,
    xcd_GetRuntimeClassName,
    xcd_GetTrustLevel,
    xcd_get_Data,
    xcd_put_Data,
    xcd_get_Length,
    xcd_SubstringData,
    xcd_AppendData,
    xcd_InsertData,
    xcd_DeleteData,
    xcd_ReplaceData,
};

XML_NODE_DELEGATE_IINSPECTABLE( xtext, IXmlText )

static HRESULT WINAPI xtext_SplitText( IXmlText *iface, UINT32 offset, IXmlText **second_part )
{
    struct xml_node *impl = impl_from_IXmlText( iface );
    IXMLDOMText *txt = NULL, *right = NULL;
    HRESULT hr;

    if (!second_part) return E_POINTER;
    *second_part = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMText, (void **)&txt ))) return hr;
    hr = IXMLDOMText_splitText( txt, (LONG)offset, &right );
    IXMLDOMText_Release( txt );
    if (FAILED(hr) || !right) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)right, &IID_IXmlText, (void **)second_part );
    IXMLDOMText_Release( right );
    return hr;
}

static const IXmlTextVtbl xtext_vtbl =
{
    xtext_QueryInterface,
    xtext_AddRef,
    xtext_Release,
    xtext_GetIids,
    xtext_GetRuntimeClassName,
    xtext_GetTrustLevel,
    xtext_SplitText,
};

XML_NODE_DELEGATE_IINSPECTABLE( xcdata, IXmlCDataSection )
static const IXmlCDataSectionVtbl xcdata_vtbl =
{
    xcdata_QueryInterface,
    xcdata_AddRef,
    xcdata_Release,
    xcdata_GetIids,
    xcdata_GetRuntimeClassName,
    xcdata_GetTrustLevel,
};

XML_NODE_DELEGATE_IINSPECTABLE( xcomm, IXmlComment )
static const IXmlCommentVtbl xcomm_vtbl =
{
    xcomm_QueryInterface,
    xcomm_AddRef,
    xcomm_Release,
    xcomm_GetIids,
    xcomm_GetRuntimeClassName,
    xcomm_GetTrustLevel,
};

XML_NODE_DELEGATE_IINSPECTABLE( xfrag, IXmlDocumentFragment )
static const IXmlDocumentFragmentVtbl xfrag_vtbl =
{
    xfrag_QueryInterface,
    xfrag_AddRef,
    xfrag_Release,
    xfrag_GetIids,
    xfrag_GetRuntimeClassName,
    xfrag_GetTrustLevel,
};

XML_NODE_DELEGATE_IINSPECTABLE( xentref, IXmlEntityReference )
static const IXmlEntityReferenceVtbl xentref_vtbl =
{
    xentref_QueryInterface,
    xentref_AddRef,
    xentref_Release,
    xentref_GetIids,
    xentref_GetRuntimeClassName,
    xentref_GetTrustLevel,
};

/***********************************************************************
 *      IXmlDocumentType, IXmlProcessingInstruction, IDtdEntity, IDtdNotation
 */
XML_NODE_DELEGATE_IINSPECTABLE( xdt, IXmlDocumentType )

static HRESULT WINAPI xdt_get_Name( IXmlDocumentType *iface, HSTRING *value )
{
    return xml_node_get_NodeName( &impl_from_IXmlDocumentType( iface )->IXmlNode_iface, value );
}
static HRESULT WINAPI xdt_get_Entities( IXmlDocumentType *iface, IXmlNamedNodeMap **value )
{
    struct xml_node *impl = impl_from_IXmlDocumentType( iface );
    IXMLDOMDocumentType *dt = NULL;
    IXMLDOMNamedNodeMap *map = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMDocumentType, (void **)&dt ))) return hr;
    hr = IXMLDOMDocumentType_get_entities( dt, &map );
    IXMLDOMDocumentType_Release( dt );
    if (FAILED(hr) || !map) return S_OK;
    hr = xml_named_node_map_create( map, value );
    IXMLDOMNamedNodeMap_Release( map );
    return hr;
}
static HRESULT WINAPI xdt_get_Notations( IXmlDocumentType *iface, IXmlNamedNodeMap **value )
{
    struct xml_node *impl = impl_from_IXmlDocumentType( iface );
    IXMLDOMDocumentType *dt = NULL;
    IXMLDOMNamedNodeMap *map = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMDocumentType, (void **)&dt ))) return hr;
    hr = IXMLDOMDocumentType_get_notations( dt, &map );
    IXMLDOMDocumentType_Release( dt );
    if (FAILED(hr) || !map) return S_OK;
    hr = xml_named_node_map_create( map, value );
    IXMLDOMNamedNodeMap_Release( map );
    return hr;
}

static const IXmlDocumentTypeVtbl xdt_vtbl =
{
    xdt_QueryInterface,
    xdt_AddRef,
    xdt_Release,
    xdt_GetIids,
    xdt_GetRuntimeClassName,
    xdt_GetTrustLevel,
    xdt_get_Name,
    xdt_get_Entities,
    xdt_get_Notations,
};

XML_NODE_DELEGATE_IINSPECTABLE( xpi, IXmlProcessingInstruction )

static HRESULT WINAPI xpi_get_Target( IXmlProcessingInstruction *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlProcessingInstruction( iface );
    IXMLDOMProcessingInstruction *pi = NULL;
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMProcessingInstruction, (void **)&pi ))) return hr;
    hr = IXMLDOMProcessingInstruction_get_target( pi, &bstr );
    IXMLDOMProcessingInstruction_Release( pi );
    if (SUCCEEDED(hr)) hr = xml_hstring_from_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}
static HRESULT WINAPI xpi_get_Data( IXmlProcessingInstruction *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlProcessingInstruction( iface );
    IXMLDOMProcessingInstruction *pi = NULL;
    BSTR bstr = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMProcessingInstruction, (void **)&pi ))) return hr;
    hr = IXMLDOMProcessingInstruction_get_data( pi, &bstr );
    IXMLDOMProcessingInstruction_Release( pi );
    if (SUCCEEDED(hr)) hr = xml_hstring_from_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}
static HRESULT WINAPI xpi_put_Data( IXmlProcessingInstruction *iface, HSTRING value )
{
    struct xml_node *impl = impl_from_IXmlProcessingInstruction( iface );
    IXMLDOMProcessingInstruction *pi = NULL;
    BSTR bstr;
    HRESULT hr;

    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMProcessingInstruction, (void **)&pi ))) return hr;
    bstr = xml_bstr_from_hstring( value );
    hr = IXMLDOMProcessingInstruction_put_data( pi, bstr );
    SysFreeString( bstr );
    IXMLDOMProcessingInstruction_Release( pi );
    return hr;
}

static const IXmlProcessingInstructionVtbl xpi_vtbl =
{
    xpi_QueryInterface,
    xpi_AddRef,
    xpi_Release,
    xpi_GetIids,
    xpi_GetRuntimeClassName,
    xpi_GetTrustLevel,
    xpi_get_Target,
    xpi_get_Data,
    xpi_put_Data,
};

XML_NODE_DELEGATE_IINSPECTABLE( xent, IDtdEntity )
static HRESULT WINAPI xent_get_PublicId( IDtdEntity *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IDtdEntity( iface );
    IXMLDOMEntity *ent = NULL;
    VARIANT var;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMEntity, (void **)&ent ))) return hr;
    VariantInit( &var );
    hr = IXMLDOMEntity_get_publicId( ent, &var );
    IXMLDOMEntity_Release( ent );
    if (SUCCEEDED(hr) && V_VT(&var) == VT_BSTR) hr = xml_box_bstr( V_BSTR(&var), value );
    VariantClear( &var );
    return hr;
}
static HRESULT WINAPI xent_get_SystemId( IDtdEntity *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IDtdEntity( iface );
    IXMLDOMEntity *ent = NULL;
    VARIANT var;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMEntity, (void **)&ent ))) return hr;
    VariantInit( &var );
    hr = IXMLDOMEntity_get_systemId( ent, &var );
    IXMLDOMEntity_Release( ent );
    if (SUCCEEDED(hr) && V_VT(&var) == VT_BSTR) hr = xml_box_bstr( V_BSTR(&var), value );
    VariantClear( &var );
    return hr;
}
static HRESULT WINAPI xent_get_NotationName( IDtdEntity *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IDtdEntity( iface );
    IXMLDOMEntity *ent = NULL;
    BSTR bstr = NULL;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMEntity, (void **)&ent ))) return hr;
    hr = IXMLDOMEntity_get_notationName( ent, &bstr );
    IXMLDOMEntity_Release( ent );
    if (SUCCEEDED(hr) && bstr) hr = xml_box_bstr( bstr, value );
    SysFreeString( bstr );
    return hr;
}
static const IDtdEntityVtbl xent_vtbl =
{
    xent_QueryInterface,
    xent_AddRef,
    xent_Release,
    xent_GetIids,
    xent_GetRuntimeClassName,
    xent_GetTrustLevel,
    xent_get_PublicId,
    xent_get_SystemId,
    xent_get_NotationName,
};

XML_NODE_DELEGATE_IINSPECTABLE( xnot, IDtdNotation )
static HRESULT WINAPI xnot_get_PublicId( IDtdNotation *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IDtdNotation( iface );
    IXMLDOMNotation *notn = NULL;
    VARIANT var;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMNotation, (void **)&notn ))) return hr;
    VariantInit( &var );
    hr = IXMLDOMNotation_get_publicId( notn, &var );
    IXMLDOMNotation_Release( notn );
    if (SUCCEEDED(hr) && V_VT(&var) == VT_BSTR) hr = xml_box_bstr( V_BSTR(&var), value );
    VariantClear( &var );
    return hr;
}
static HRESULT WINAPI xnot_get_SystemId( IDtdNotation *iface, IInspectable **value )
{
    struct xml_node *impl = impl_from_IDtdNotation( iface );
    IXMLDOMNotation *notn = NULL;
    VARIANT var;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (FAILED(hr = IXMLDOMNode_QueryInterface( impl->dom_node, &IID_IXMLDOMNotation, (void **)&notn ))) return hr;
    VariantInit( &var );
    hr = IXMLDOMNotation_get_systemId( notn, &var );
    IXMLDOMNotation_Release( notn );
    if (SUCCEEDED(hr) && V_VT(&var) == VT_BSTR) hr = xml_box_bstr( V_BSTR(&var), value );
    VariantClear( &var );
    return hr;
}
static const IDtdNotationVtbl xnot_vtbl =
{
    xnot_QueryInterface,
    xnot_AddRef,
    xnot_Release,
    xnot_GetIids,
    xnot_GetRuntimeClassName,
    xnot_GetTrustLevel,
    xnot_get_PublicId,
    xnot_get_SystemId,
};

/***********************************************************************
 *      IXmlDocument, IXmlDocumentIO, IXmlDocumentIO2
 */
XML_NODE_DELEGATE_IINSPECTABLE( xdoc, IXmlDocument )

static HRESULT WINAPI xdoc_get_Doctype( IXmlDocument *iface, IXmlDocumentType **value )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMDocumentType *dt = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_doctype( impl->dom_doc, &dt );
    if (FAILED(hr) || !dt) return S_OK;
    hr = xml_node_wrap_as( (IXMLDOMNode *)dt, &IID_IXmlDocumentType, (void **)value );
    IXMLDOMDocumentType_Release( dt );
    return hr;
}

static HRESULT WINAPI xdoc_get_Implementation( IXmlDocument *iface, IXmlDomImplementation **value )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMImplementation *dom_impl = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_implementation( impl->dom_doc, &dom_impl );
    if (FAILED(hr) || !dom_impl) return hr;
    hr = xml_dom_impl_create( dom_impl, value );
    IXMLDOMImplementation_Release( dom_impl );
    return hr;
}

static HRESULT WINAPI xdoc_get_DocumentElement( IXmlDocument *iface, IXmlElement **value )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMElement *elem = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_documentElement( impl->dom_doc, &elem );
    if (FAILED(hr) || !elem) return S_OK;
    hr = xml_node_wrap_as( (IXMLDOMNode *)elem, &IID_IXmlElement, (void **)value );
    IXMLDOMElement_Release( elem );
    return hr;
}

static HRESULT WINAPI xdoc_CreateElement( IXmlDocument *iface, HSTRING tag_name, IXmlElement **new_element )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMElement *elem = NULL;
    BSTR btag;
    HRESULT hr;

    if (!new_element) return E_POINTER;
    *new_element = NULL;
    if (!tag_name) return E_INVALIDARG;

    btag = xml_bstr_from_hstring( tag_name );
    hr = IXMLDOMDocument2_createElement( impl->dom_doc, btag, &elem );
    SysFreeString( btag );
    if (FAILED(hr) || !elem) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)elem, &IID_IXmlElement, (void **)new_element );
    IXMLDOMElement_Release( elem );
    return hr;
}

static HRESULT WINAPI xdoc_CreateDocumentFragment( IXmlDocument *iface, IXmlDocumentFragment **new_document_fragment )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMDocumentFragment *frag = NULL;
    HRESULT hr;

    if (!new_document_fragment) return E_POINTER;
    *new_document_fragment = NULL;
    hr = IXMLDOMDocument2_createDocumentFragment( impl->dom_doc, &frag );
    if (FAILED(hr) || !frag) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)frag, &IID_IXmlDocumentFragment, (void **)new_document_fragment );
    IXMLDOMDocumentFragment_Release( frag );
    return hr;
}

static HRESULT WINAPI xdoc_CreateTextNode( IXmlDocument *iface, HSTRING data, IXmlText **new_text_node )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMText *txt = NULL;
    BSTR bdata;
    HRESULT hr;

    if (!new_text_node) return E_POINTER;
    *new_text_node = NULL;
    bdata = xml_bstr_from_hstring( data );
    hr = IXMLDOMDocument2_createTextNode( impl->dom_doc, bdata, &txt );
    SysFreeString( bdata );
    if (FAILED(hr) || !txt) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)txt, &IID_IXmlText, (void **)new_text_node );
    IXMLDOMText_Release( txt );
    return hr;
}

static HRESULT WINAPI xdoc_CreateComment( IXmlDocument *iface, HSTRING data, IXmlComment **new_comment )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMComment *comm = NULL;
    BSTR bdata;
    HRESULT hr;

    if (!new_comment) return E_POINTER;
    *new_comment = NULL;
    bdata = xml_bstr_from_hstring( data );
    hr = IXMLDOMDocument2_createComment( impl->dom_doc, bdata, &comm );
    SysFreeString( bdata );
    if (FAILED(hr) || !comm) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)comm, &IID_IXmlComment, (void **)new_comment );
    IXMLDOMComment_Release( comm );
    return hr;
}

static HRESULT WINAPI xdoc_CreateProcessingInstruction( IXmlDocument *iface, HSTRING target, HSTRING data,
                                                        IXmlProcessingInstruction **new_pi )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMProcessingInstruction *pi = NULL;
    BSTR btgt, bdata;
    HRESULT hr;

    if (!new_pi) return E_POINTER;
    *new_pi = NULL;
    if (!target) return E_INVALIDARG;
    btgt = xml_bstr_from_hstring( target );
    bdata = xml_bstr_from_hstring( data );
    hr = IXMLDOMDocument2_createProcessingInstruction( impl->dom_doc, btgt, bdata, &pi );
    SysFreeString( btgt );
    SysFreeString( bdata );
    if (FAILED(hr) || !pi) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)pi, &IID_IXmlProcessingInstruction, (void **)new_pi );
    IXMLDOMProcessingInstruction_Release( pi );
    return hr;
}

static HRESULT WINAPI xdoc_CreateAttribute( IXmlDocument *iface, HSTRING name, IXmlAttribute **new_attribute )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMAttribute *attr = NULL;
    BSTR bname;
    HRESULT hr;

    if (!new_attribute) return E_POINTER;
    *new_attribute = NULL;
    if (!name) return E_INVALIDARG;

    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMDocument2_createAttribute( impl->dom_doc, bname, &attr );
    SysFreeString( bname );
    if (FAILED(hr) || !attr) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)attr, &IID_IXmlAttribute, (void **)new_attribute );
    IXMLDOMAttribute_Release( attr );
    return hr;
}

static HRESULT WINAPI xdoc_CreateEntityReference( IXmlDocument *iface, HSTRING name, IXmlEntityReference **new_ent )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMEntityReference *ent = NULL;
    BSTR bname;
    HRESULT hr;

    if (!new_ent) return E_POINTER;
    *new_ent = NULL;
    if (!name) return E_INVALIDARG;
    bname = xml_bstr_from_hstring( name );
    hr = IXMLDOMDocument2_createEntityReference( impl->dom_doc, bname, &ent );
    SysFreeString( bname );
    if (FAILED(hr) || !ent) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)ent, &IID_IXmlEntityReference, (void **)new_ent );
    IXMLDOMEntityReference_Release( ent );
    return hr;
}

static HRESULT WINAPI xdoc_GetElementsByTagName( IXmlDocument *iface, HSTRING tag_name, IXmlNodeList **elements )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMNodeList *list = NULL;
    BSTR btag;
    HRESULT hr;

    if (!elements) return E_POINTER;
    *elements = NULL;
    if (!tag_name) return E_INVALIDARG;
    btag = xml_bstr_from_hstring( tag_name );
    hr = IXMLDOMDocument2_getElementsByTagName( impl->dom_doc, btag, &list );
    SysFreeString( btag );
    if (FAILED(hr)) return hr;
    hr = xml_node_list_create( list, elements );
    if (list) IXMLDOMNodeList_Release( list );
    return hr;
}

static HRESULT WINAPI xdoc_CreateCDataSection( IXmlDocument *iface, HSTRING data, IXmlCDataSection **new_cdata )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMCDATASection *cdata = NULL;
    BSTR bdata;
    HRESULT hr;

    if (!new_cdata) return E_POINTER;
    *new_cdata = NULL;
    bdata = xml_bstr_from_hstring( data );
    hr = IXMLDOMDocument2_createCDATASection( impl->dom_doc, bdata, &cdata );
    SysFreeString( bdata );
    if (FAILED(hr) || !cdata) return hr;
    hr = xml_node_wrap_as( (IXMLDOMNode *)cdata, &IID_IXmlCDataSection, (void **)new_cdata );
    IXMLDOMCDATASection_Release( cdata );
    return hr;
}

static HRESULT WINAPI xdoc_get_DocumentUri( IXmlDocument *iface, HSTRING *value )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    BSTR burl = NULL;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    hr = IXMLDOMDocument2_get_url( impl->dom_doc, &burl );
    if (FAILED(hr)) return hr;
    hr = xml_hstring_from_bstr( burl, value );
    SysFreeString( burl );
    return hr;
}

static HRESULT WINAPI xdoc_CreateAttributeNS( IXmlDocument *iface, IInspectable *namespace_uri,
                                              HSTRING qualified_name, IXmlAttribute **new_attribute )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMNode *node = NULL;
    BSTR bname, bns = NULL;
    VARIANT type_var;
    HRESULT hr;

    if (!new_attribute) return E_POINTER;
    *new_attribute = NULL;
    if (!qualified_name) return E_INVALIDARG;
    if (!namespace_uri) return xdoc_CreateAttribute( iface, qualified_name, new_attribute );
    if (FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;

    bname = xml_bstr_from_hstring( qualified_name );
    VariantInit( &type_var );
    V_VT(&type_var) = VT_I4;
    V_I4(&type_var) = NODE_ATTRIBUTE;
    hr = IXMLDOMDocument2_createNode( impl->dom_doc, type_var, bname, bns, &node );
    SysFreeString( bname );
    SysFreeString( bns );
    if (FAILED(hr) || !node) return hr;
    hr = xml_node_wrap_as( node, &IID_IXmlAttribute, (void **)new_attribute );
    IXMLDOMNode_Release( node );
    return hr;
}

static HRESULT WINAPI xdoc_CreateElementNS( IXmlDocument *iface, IInspectable *namespace_uri,
                                            HSTRING qualified_name, IXmlElement **new_element )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMNode *node = NULL;
    BSTR bname, bns = NULL;
    VARIANT type_var;
    HRESULT hr;

    if (!new_element) return E_POINTER;
    *new_element = NULL;
    if (!qualified_name) return E_INVALIDARG;
    if (!namespace_uri) return xdoc_CreateElement( iface, qualified_name, new_element );
    if (FAILED(hr = xml_unbox_to_bstr( namespace_uri, &bns ))) return hr;

    bname = xml_bstr_from_hstring( qualified_name );
    VariantInit( &type_var );
    V_VT(&type_var) = VT_I4;
    V_I4(&type_var) = NODE_ELEMENT;
    hr = IXMLDOMDocument2_createNode( impl->dom_doc, type_var, bname, bns, &node );
    SysFreeString( bname );
    SysFreeString( bns );
    if (FAILED(hr) || !node) return hr;
    hr = xml_node_wrap_as( node, &IID_IXmlElement, (void **)new_element );
    IXMLDOMNode_Release( node );
    return hr;
}

static HRESULT WINAPI xdoc_GetElementById( IXmlDocument *iface, HSTRING element_id, IXmlElement **element )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMNode *node = NULL;
    BSTR bid;
    HRESULT hr;

    if (!element) return E_POINTER;
    *element = NULL;
    if (!element_id) return E_INVALIDARG;
    bid = xml_bstr_from_hstring( element_id );
    hr = IXMLDOMDocument2_nodeFromID( impl->dom_doc, bid, &node );
    SysFreeString( bid );
    if (FAILED(hr) || !node) return S_OK;
    hr = xml_node_wrap_as( node, &IID_IXmlElement, (void **)element );
    IXMLDOMNode_Release( node );
    return hr;
}

static HRESULT WINAPI xdoc_ImportNode( IXmlDocument *iface, IXmlNode *node, boolean deep, IXmlNode **new_node )
{
    struct xml_node *impl = impl_from_IXmlDocument( iface );
    IXMLDOMNode *in_dom, *cloned = NULL;
    HRESULT hr;

    if (!new_node) return E_POINTER;
    *new_node = NULL;
    in_dom = xml_node_unwrap( (IUnknown *)node );
    if (!in_dom) return E_INVALIDARG;

    /* For element/fragment/text/comment/attribute, cloneNode creates a detached copy */
    hr = IXMLDOMNode_cloneNode( in_dom, deep ? VARIANT_TRUE : VARIANT_FALSE, &cloned );
    if (FAILED(hr) || !cloned) return hr;
    /* Note: MSXML3/6 libxml2 allows adopting cloned nodes or re-parsing if cross-document */
    (void)impl;
    hr = xml_node_wrap( cloned, new_node );
    IXMLDOMNode_Release( cloned );
    return hr;
}

static const IXmlDocumentVtbl xdoc_vtbl =
{
    xdoc_QueryInterface,
    xdoc_AddRef,
    xdoc_Release,
    xdoc_GetIids,
    xdoc_GetRuntimeClassName,
    xdoc_GetTrustLevel,
    xdoc_get_Doctype,
    xdoc_get_Implementation,
    xdoc_get_DocumentElement,
    xdoc_CreateElement,
    xdoc_CreateDocumentFragment,
    xdoc_CreateTextNode,
    xdoc_CreateComment,
    xdoc_CreateProcessingInstruction,
    xdoc_CreateAttribute,
    xdoc_CreateEntityReference,
    xdoc_GetElementsByTagName,
    xdoc_CreateCDataSection,
    xdoc_get_DocumentUri,
    xdoc_CreateAttributeNS,
    xdoc_CreateElementNS,
    xdoc_GetElementById,
    xdoc_ImportNode,
};

/***********************************************************************
 *      IXmlDocumentIO & IXmlDocumentIO2
 */
XML_NODE_DELEGATE_IINSPECTABLE( xdocio, IXmlDocumentIO )

static void xml_apply_load_settings( IXMLDOMDocument2 *dom, IXmlLoadSettings *settings )
{
    UINT32 max_depth = 256;
    boolean prohibit_dtd = TRUE, resolve_ext = FALSE, validate = FALSE, preserve_ws = TRUE;
    VARIANT var;
    BSTR prop;

    if (settings)
    {
        IXmlLoadSettings_get_MaxElementDepth( settings, &max_depth );
        IXmlLoadSettings_get_ProhibitDtd( settings, &prohibit_dtd );
        IXmlLoadSettings_get_ResolveExternals( settings, &resolve_ext );
        IXmlLoadSettings_get_ValidateOnParse( settings, &validate );
        IXmlLoadSettings_get_ElementContentWhiteSpace( settings, &preserve_ws );
    }

    IXMLDOMDocument2_put_async( dom, VARIANT_FALSE );
    IXMLDOMDocument2_put_resolveExternals( dom, resolve_ext ? VARIANT_TRUE : VARIANT_FALSE );
    IXMLDOMDocument2_put_validateOnParse( dom, validate ? VARIANT_TRUE : VARIANT_FALSE );
    IXMLDOMDocument2_put_preserveWhiteSpace( dom, preserve_ws ? VARIANT_TRUE : VARIANT_FALSE );

    VariantInit( &var );
    V_VT(&var) = VT_BOOL;
    V_BOOL(&var) = prohibit_dtd ? VARIANT_TRUE : VARIANT_FALSE;
    prop = SysAllocString( L"ProhibitDTD" );
    IXMLDOMDocument2_setProperty( dom, prop, var );
    SysFreeString( prop );

    VariantInit( &var );
    V_VT(&var) = VT_I4;
    V_I4(&var) = (LONG)max_depth;
    prop = SysAllocString( L"MaxElementDepth" );
    IXMLDOMDocument2_setProperty( dom, prop, var );
    SysFreeString( prop );

    VariantInit( &var );
    V_VT(&var) = VT_BSTR;
    V_BSTR(&var) = SysAllocString( L"XPath" );
    prop = SysAllocString( L"SelectionLanguage" );
    IXMLDOMDocument2_setProperty( dom, prop, var );
    SysFreeString( prop );
    VariantClear( &var );
}

static HRESULT WINAPI xdocio_LoadXmlWithSettings( IXmlDocumentIO *iface, HSTRING xml, IXmlLoadSettings *load_settings )
{
    struct xml_node *impl = impl_from_IXmlDocumentIO( iface );
    VARIANT_BOOL ok = VARIANT_FALSE;
    BSTR bxml;
    HRESULT hr;

    TRACE( "(%p, %p, %p)\n", iface, xml, load_settings );

    if (!xml) return E_INVALIDARG;

    xml_apply_load_settings( impl->dom_doc, load_settings );

    bxml = xml_bstr_from_hstring( xml );
    hr = IXMLDOMDocument2_loadXML( impl->dom_doc, bxml, &ok );
    SysFreeString( bxml );
    if (FAILED(hr)) return hr;

    if (ok == VARIANT_FALSE)
    {
        IXMLDOMParseError *err = NULL;
        LONG err_code = 0;
        if (SUCCEEDED(IXMLDOMDocument2_get_parseError( impl->dom_doc, &err )) && err)
        {
            IXMLDOMParseError_get_errorCode( err, &err_code );
            IXMLDOMParseError_Release( err );
        }
        return err_code ? (HRESULT)err_code : E_FAIL;
    }
    return S_OK;
}

static HRESULT WINAPI xdocio_LoadXml( IXmlDocumentIO *iface, HSTRING xml )
{
    return xdocio_LoadXmlWithSettings( iface, xml, NULL );
}

static HRESULT WINAPI xdocio_SaveToFileAsync( IXmlDocumentIO *iface, IStorageFile *file, IAsyncAction **async_info )
{
    struct xml_node *impl = impl_from_IXmlDocumentIO( iface );
    IStorageItem *item = NULL;
    HSTRING hpath = NULL, hxml = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!file) return E_INVALIDARG;

    hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item );
    if (SUCCEEDED(hr))
    {
        hr = IStorageItem_get_Path( item, &hpath );
        IStorageItem_Release( item );
    }
    if (SUCCEEDED(hr))
        hr = xnser_GetXml( &impl->IXmlNodeSerializer_iface, &hxml );

    if (SUCCEEDED(hr))
    {
        UINT32 wlen = 0;
        const WCHAR *wbuf = WindowsGetStringRawBuffer( hxml, &wlen );
        int u8len = wlen ? WideCharToMultiByte( CP_UTF8, 0, wbuf, (int)wlen, NULL, 0, NULL, NULL ) : 0;
        char *u8buf = u8len > 0 ? malloc( (size_t)u8len ) : NULL;
        HANDLE hfile;
        DWORD written = 0;

        if (u8len > 0 && !u8buf)
            hr = E_OUTOFMEMORY;
        else
        {
            if (u8len > 0)
                WideCharToMultiByte( CP_UTF8, 0, wbuf, (int)wlen, u8buf, u8len, NULL, NULL );
            hfile = CreateFileW( WindowsGetStringRawBuffer( hpath, NULL ), GENERIC_WRITE, 0, NULL,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
            if (hfile == INVALID_HANDLE_VALUE)
                hr = HRESULT_FROM_WIN32( GetLastError() );
            else
            {
                if (u8len > 0 && !WriteFile( hfile, u8buf, (DWORD)u8len, &written, NULL ))
                    hr = HRESULT_FROM_WIN32( GetLastError() );
                CloseHandle( hfile );
            }
            free( u8buf );
        }
    }

    WindowsDeleteString( hxml );
    WindowsDeleteString( hpath );
    return xml_completed_action_create( hr, async_info );
}

static const IXmlDocumentIOVtbl xdocio_vtbl =
{
    xdocio_QueryInterface,
    xdocio_AddRef,
    xdocio_Release,
    xdocio_GetIids,
    xdocio_GetRuntimeClassName,
    xdocio_GetTrustLevel,
    xdocio_LoadXml,
    xdocio_LoadXmlWithSettings,
    xdocio_SaveToFileAsync,
};

XML_NODE_DELEGATE_IINSPECTABLE( xdocio2, IXmlDocumentIO2 )

static HRESULT WINAPI xdocio2_LoadXmlFromBufferWithSettings( IXmlDocumentIO2 *iface, IBuffer *buffer,
                                                             IXmlLoadSettings *load_settings )
{
    struct xml_node *impl = impl_from_IXmlDocumentIO2( iface );
    IBufferByteAccess *access = NULL;
    UINT32 len = 0;
    BYTE *data = NULL;
    HSTRING hxml = NULL;
    HRESULT hr;

    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = IBuffer_get_Length( buffer, &len ))) return hr;
    if (FAILED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access ))) return hr;
    hr = IBufferByteAccess_Buffer( access, &data );
    IBufferByteAccess_Release( access );
    if (FAILED(hr)) return hr;

    if (FAILED(hr = xml_decode_bytes_to_hstring( data, len, &hxml ))) return hr;
    hr = xdocio_LoadXmlWithSettings( &impl->IXmlDocumentIO_iface, hxml, load_settings );
    WindowsDeleteString( hxml );
    return hr;
}

static HRESULT WINAPI xdocio2_LoadXmlFromBuffer( IXmlDocumentIO2 *iface, IBuffer *buffer )
{
    return xdocio2_LoadXmlFromBufferWithSettings( iface, buffer, NULL );
}

static const IXmlDocumentIO2Vtbl xdocio2_vtbl =
{
    xdocio2_QueryInterface,
    xdocio2_AddRef,
    xdocio2_Release,
    xdocio2_GetIids,
    xdocio2_GetRuntimeClassName,
    xdocio2_GetTrustLevel,
    xdocio2_LoadXmlFromBuffer,
    xdocio2_LoadXmlFromBufferWithSettings,
};

/***********************************************************************
 *      Node wrapper constructor
 */
static HRESULT xml_node_wrap( IXMLDOMNode *dom_node, IXmlNode **out )
{
    struct xml_node *impl;
    DOMNodeType dom_type = NODE_INVALID;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!dom_node) return S_OK;

    if (FAILED(hr = IXMLDOMNode_get_nodeType( dom_node, &dom_type ))) return hr;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->IXmlNode_iface.lpVtbl = &xml_node_vtbl;
    impl->IXmlNodeSelector_iface.lpVtbl = &xnsel_vtbl;
    impl->IXmlNodeSerializer_iface.lpVtbl = &xnser_vtbl;
    impl->IXmlDocument_iface.lpVtbl = &xdoc_vtbl;
    impl->IXmlDocumentIO_iface.lpVtbl = &xdocio_vtbl;
    impl->IXmlDocumentIO2_iface.lpVtbl = &xdocio2_vtbl;
    impl->IXmlElement_iface.lpVtbl = &xelem_vtbl;
    impl->IXmlAttribute_iface.lpVtbl = &xattr_vtbl;
    impl->IXmlCharacterData_iface.lpVtbl = &xcd_vtbl;
    impl->IXmlText_iface.lpVtbl = &xtext_vtbl;
    impl->IXmlCDataSection_iface.lpVtbl = &xcdata_vtbl;
    impl->IXmlComment_iface.lpVtbl = &xcomm_vtbl;
    impl->IXmlDocumentFragment_iface.lpVtbl = &xfrag_vtbl;
    impl->IXmlDocumentType_iface.lpVtbl = &xdt_vtbl;
    impl->IXmlProcessingInstruction_iface.lpVtbl = &xpi_vtbl;
    impl->IXmlEntityReference_iface.lpVtbl = &xentref_vtbl;
    impl->IDtdEntity_iface.lpVtbl = &xent_vtbl;
    impl->IDtdNotation_iface.lpVtbl = &xnot_vtbl;

    impl->ref = 1;
    impl->node_type = (NodeType)dom_type;
    impl->dom_node = dom_node;
    IXMLDOMNode_AddRef( dom_node );

    if (impl->node_type == NodeType_DocumentNode)
    {
        if (FAILED(hr = IXMLDOMNode_QueryInterface( dom_node, &IID_IXMLDOMDocument2, (void **)&impl->dom_doc )))
        {
            IXMLDOMNode_Release( impl->dom_node );
            free( impl );
            return hr;
        }
    }

    *out = &impl->IXmlNode_iface;
    return S_OK;
}

static HRESULT xml_node_wrap_as( IXMLDOMNode *dom_node, REFIID iid, void **out )
{
    IXmlNode *node = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!dom_node) return S_OK;

    if (FAILED(hr = xml_node_wrap( dom_node, &node ))) return hr;
    hr = IXmlNode_QueryInterface( node, iid, out );
    IXmlNode_Release( node );
    return hr;
}

static HRESULT xml_document_create( IXmlDocument **out )
{
    IXMLDOMDocument2 *dom = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    hr = CoCreateInstance( &CLSID_DOMDocument60, NULL, CLSCTX_INPROC_SERVER,
                           &IID_IXMLDOMDocument2, (void **)&dom );
    if (FAILED(hr)) return hr;

    xml_apply_load_settings( dom, NULL );
    hr = xml_node_wrap_as( (IXMLDOMNode *)dom, &IID_IXmlDocument, (void **)out );
    IXMLDOMDocument2_Release( dom );
    return hr;
}

/***********************************************************************
 *      XmlDocument ActivationFactory & IXmlDocumentStatics
 */
struct xml_doc_factory
{
    IActivationFactory IActivationFactory_iface;
    IXmlDocumentStatics IXmlDocumentStatics_iface;
    IUnknown *ftm;
};

static struct xml_doc_factory xml_doc_factory_obj;

static HRESULT xml_load_document_from_local_path( const WCHAR *path, IXmlLoadSettings *settings,
                                                  IXmlDocument **out_doc )
{
    HANDLE hfile;
    LARGE_INTEGER fsize;
    BYTE *buf = NULL;
    DWORD bytes_read = 0;
    HSTRING hxml = NULL;
    IXmlDocument *doc = NULL;
    IXmlDocumentIO *doc_io = NULL;
    HRESULT hr;

    *out_doc = NULL;
    hfile = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!GetFileSizeEx( hfile, &fsize ) || fsize.QuadPart > 64 * 1024 * 1024)
    {
        CloseHandle( hfile );
        return E_FAIL;
    }

    if (fsize.QuadPart > 0)
    {
        buf = malloc( (size_t)fsize.QuadPart );
        if (!buf)
        {
            CloseHandle( hfile );
            return E_OUTOFMEMORY;
        }
        if (!ReadFile( hfile, buf, (DWORD)fsize.QuadPart, &bytes_read, NULL ))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            free( buf );
            CloseHandle( hfile );
            return hr;
        }
    }
    CloseHandle( hfile );

    hr = xml_decode_bytes_to_hstring( buf, bytes_read, &hxml );
    free( buf );
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(hr = xml_document_create( &doc )))
    {
        if (SUCCEEDED(hr = IXmlDocument_QueryInterface( doc, &IID_IXmlDocumentIO, (void **)&doc_io )))
        {
            hr = IXmlDocumentIO_LoadXmlWithSettings( doc_io, hxml, settings );
            IXmlDocumentIO_Release( doc_io );
        }
        if (FAILED(hr))
        {
            IXmlDocument_Release( doc );
            doc = NULL;
        }
    }
    WindowsDeleteString( hxml );
    *out_doc = doc;
    return hr;
}

static HRESULT WINAPI xdoc_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &xml_doc_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IXmlDocumentStatics ))
    {
        *out = &xml_doc_factory_obj.IXmlDocumentStatics_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return xml_query_ftm( &xml_doc_factory_obj.ftm, (IUnknown *)&xml_doc_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI xdoc_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI xdoc_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI xdoc_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_IXmlDocumentStatics };
    return xml_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI xdoc_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return xml_hstring_from_wstr( RuntimeClass_Windows_Data_Xml_Dom_XmlDocument, n );
}
static HRESULT WINAPI xdoc_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI xdoc_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IXmlDocument *doc = NULL;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    hr = xml_document_create( &doc );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)doc;
    return hr;
}

static const IActivationFactoryVtbl xdoc_activation_factory_vtbl =
{
    xdoc_factory_QueryInterface,
    xdoc_factory_AddRef,
    xdoc_factory_Release,
    xdoc_factory_GetIids,
    xdoc_factory_GetRuntimeClassName,
    xdoc_factory_GetTrustLevel,
    xdoc_factory_ActivateInstance,
};

static HRESULT WINAPI xdoc_stat_QueryInterface( IXmlDocumentStatics *iface, REFIID iid, void **out )
{
    return xdoc_factory_QueryInterface( &xml_doc_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI xdoc_stat_AddRef( IXmlDocumentStatics *iface ) { return 2; }
static ULONG WINAPI xdoc_stat_Release( IXmlDocumentStatics *iface ) { return 1; }
static HRESULT WINAPI xdoc_stat_GetIids( IXmlDocumentStatics *iface, ULONG *c, IID **i )
{
    return xdoc_factory_GetIids( &xml_doc_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI xdoc_stat_GetRuntimeClassName( IXmlDocumentStatics *iface, HSTRING *n )
{
    return xdoc_factory_GetRuntimeClassName( &xml_doc_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI xdoc_stat_GetTrustLevel( IXmlDocumentStatics *iface, TrustLevel *t )
{
    return xdoc_factory_GetTrustLevel( &xml_doc_factory_obj.IActivationFactory_iface, t );
}

static HRESULT WINAPI xdoc_stat_LoadFromUriWithSettingsAsync( IXmlDocumentStatics *iface, IUriRuntimeClass *uri,
                                                              IXmlLoadSettings *load_settings,
                                                              IAsyncOperation_XmlDocument **async_info )
{
    HSTRING hscheme = NULL, hpath = NULL;
    IXmlDocument *doc = NULL;
    HRESULT hr = E_NOTIMPL;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!uri) return E_INVALIDARG;

    if (SUCCEEDED(IUriRuntimeClass_get_SchemeName( uri, &hscheme )) && hscheme &&
        !_wcsicmp( WindowsGetStringRawBuffer( hscheme, NULL ), L"file" ) &&
        SUCCEEDED(IUriRuntimeClass_get_Path( uri, &hpath )) && hpath)
    {
        const WCHAR *p = WindowsGetStringRawBuffer( hpath, NULL );
        if (p[0] == '/' && p[1] && p[2] == ':') p++;
        hr = xml_load_document_from_local_path( p, load_settings, &doc );
    }
    else
    {
        FIXME( "(%p, %p) non-file URI not yet implemented\n", uri, load_settings );
    }

    WindowsDeleteString( hscheme );
    WindowsDeleteString( hpath );
    hr = xml_completed_doc_op_create( doc, hr, async_info );
    if (doc) IXmlDocument_Release( doc );
    return hr;
}

static HRESULT WINAPI xdoc_stat_LoadFromUriAsync( IXmlDocumentStatics *iface, IUriRuntimeClass *uri,
                                                  IAsyncOperation_XmlDocument **async_info )
{
    return xdoc_stat_LoadFromUriWithSettingsAsync( iface, uri, NULL, async_info );
}

static HRESULT WINAPI xdoc_stat_LoadFromFileWithSettingsAsync( IXmlDocumentStatics *iface, IStorageFile *file,
                                                               IXmlLoadSettings *load_settings,
                                                               IAsyncOperation_XmlDocument **async_info )
{
    IStorageItem *item = NULL;
    HSTRING hpath = NULL;
    IXmlDocument *doc = NULL;
    HRESULT hr;

    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if (!file) return E_INVALIDARG;

    hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item );
    if (SUCCEEDED(hr))
    {
        hr = IStorageItem_get_Path( item, &hpath );
        IStorageItem_Release( item );
    }
    if (SUCCEEDED(hr))
        hr = xml_load_document_from_local_path( WindowsGetStringRawBuffer( hpath, NULL ), load_settings, &doc );
    WindowsDeleteString( hpath );

    hr = xml_completed_doc_op_create( doc, hr, async_info );
    if (doc) IXmlDocument_Release( doc );
    return hr;
}

static HRESULT WINAPI xdoc_stat_LoadFromFileAsync( IXmlDocumentStatics *iface, IStorageFile *file,
                                                   IAsyncOperation_XmlDocument **async_info )
{
    return xdoc_stat_LoadFromFileWithSettingsAsync( iface, file, NULL, async_info );
}

static const IXmlDocumentStaticsVtbl xdoc_statics_vtbl =
{
    xdoc_stat_QueryInterface,
    xdoc_stat_AddRef,
    xdoc_stat_Release,
    xdoc_stat_GetIids,
    xdoc_stat_GetRuntimeClassName,
    xdoc_stat_GetTrustLevel,
    xdoc_stat_LoadFromUriAsync,
    xdoc_stat_LoadFromUriWithSettingsAsync,
    xdoc_stat_LoadFromFileAsync,
    xdoc_stat_LoadFromFileWithSettingsAsync,
};

static struct xml_doc_factory xml_doc_factory_obj =
{
    { &xdoc_activation_factory_vtbl },
    { &xdoc_statics_vtbl },
    NULL,
};

HRESULT msxml6_winrt_get_activation_factory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name;

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    name = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( name, RuntimeClass_Windows_Data_Xml_Dom_XmlDocument ))
        *factory = &xml_doc_factory_obj.IActivationFactory_iface;
    else if (!wcscmp( name, RuntimeClass_Windows_Data_Xml_Dom_XmlLoadSettings ))
        *factory = &xls_factory_obj;

    if (*factory)
    {
        IActivationFactory_AddRef( *factory );
        return S_OK;
    }

    WARN( "class %s not available in msxml6.\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}
