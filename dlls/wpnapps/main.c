/*
 * Copyright 2026 Vibhav Pant for CodeWeavers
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

#include <initguid.h>
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wpnapps);

/* IReferenceTracker {11d3b13a-180e-4789-a8be-7712882893e6} - must always return E_NOINTERFACE */
const IID wpnapps_iid_IReferenceTracker =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

static LONG next_async_id = 0;

HRESULT wpnapps_alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc( count * sizeof(IID) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, src, count * sizeof(IID) );
    return S_OK;
}

HRESULT wpnapps_hstring_replace( HSTRING *slot, HSTRING value )
{
    HSTRING copy = NULL;
    HRESULT hr;

    if (value)
    {
        hr = WindowsDuplicateString( value, &copy );
        if (FAILED(hr)) return hr;
    }
    if (*slot) WindowsDeleteString( *slot );
    *slot = copy;
    return S_OK;
}

HRESULT wpnapps_create_xml_document( const WCHAR *xml, IXmlDocument **out )
{
    static const WCHAR xml_doc_class[] = L"Windows.Data.Xml.Dom.XmlDocument";
    IInspectable *insp = NULL;
    IXmlDocument *doc = NULL;
    IXmlDocumentIO *doc_io = NULL;
    HSTRING class_str = NULL, xml_str = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    hr = WindowsCreateString( xml_doc_class, ARRAY_SIZE(xml_doc_class) - 1, &class_str );
    if (FAILED(hr)) return hr;

    hr = RoActivateInstance( class_str, &insp );
    WindowsDeleteString( class_str );
    if (FAILED(hr)) return hr;

    hr = IInspectable_QueryInterface( insp, &IID_IXmlDocument, (void **)&doc );
    IInspectable_Release( insp );
    if (FAILED(hr)) return hr;

    if (xml && xml[0])
    {
        hr = IXmlDocument_QueryInterface( doc, &IID_IXmlDocumentIO, (void **)&doc_io );
        if (SUCCEEDED(hr))
        {
            hr = WindowsCreateString( xml, (UINT32)wcslen( xml ), &xml_str );
            if (SUCCEEDED(hr))
            {
                hr = IXmlDocumentIO_LoadXml( doc_io, xml_str );
                WindowsDeleteString( xml_str );
            }
            IXmlDocumentIO_Release( doc_io );
        }
        if (FAILED(hr))
        {
            IXmlDocument_Release( doc );
            return hr;
        }
    }

    *out = doc;
    return S_OK;
}

/*
 * Generic Completed IAsyncOperation<T> (boolean or interface pointer)
 */
typedef struct IGenericCompletedHandler IGenericCompletedHandler;
typedef struct IGenericCompletedHandlerVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericCompletedHandler *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericCompletedHandler *iface );
    ULONG (WINAPI *Release)( IGenericCompletedHandler *iface );
    HRESULT (WINAPI *Invoke)( IGenericCompletedHandler *iface, IInspectable *async_info, AsyncStatus status );
} IGenericCompletedHandlerVtbl;
struct IGenericCompletedHandler { const IGenericCompletedHandlerVtbl *lpVtbl; };

typedef struct IGenericAsyncOp IGenericAsyncOp;
typedef struct IGenericAsyncOpVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericAsyncOp *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericAsyncOp *iface );
    ULONG (WINAPI *Release)( IGenericAsyncOp *iface );
    HRESULT (WINAPI *GetIids)( IGenericAsyncOp *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericAsyncOp *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericAsyncOp *iface, TrustLevel *level );
    HRESULT (WINAPI *put_Completed)( IGenericAsyncOp *iface, IGenericCompletedHandler *handler );
    HRESULT (WINAPI *get_Completed)( IGenericAsyncOp *iface, IGenericCompletedHandler **handler );
    HRESULT (WINAPI *GetResults)( IGenericAsyncOp *iface, void *results );
} IGenericAsyncOpVtbl;
struct IGenericAsyncOp { const IGenericAsyncOpVtbl *lpVtbl; };

struct wpnapps_async_op
{
    IGenericAsyncOp main_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;

    IID op_iid;
    const WCHAR *class_name;
    UINT32 id;
    BOOL is_bool;
    HRESULT hr;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IGenericCompletedHandler *handler;
    CRITICAL_SECTION cs;

    boolean bool_val;
    IUnknown *iface_val;
};

static inline struct wpnapps_async_op *async_from_main( IGenericAsyncOp *iface )
{
    return CONTAINING_RECORD( iface, struct wpnapps_async_op, main_iface );
}

static inline struct wpnapps_async_op *async_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct wpnapps_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI wpnapps_async_QueryInterface( IGenericAsyncOp *iface, REFIID iid, void **out )
{
    struct wpnapps_async_op *impl = async_from_main( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->op_iid ))
    {
        *out = &impl->main_iface;
        impl->main_iface.lpVtbl->AddRef( &impl->main_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        impl->main_iface.lpVtbl->AddRef( &impl->main_iface );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wpnapps_async_AddRef( IGenericAsyncOp *iface )
{
    struct wpnapps_async_op *impl = async_from_main( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI wpnapps_async_Release( IGenericAsyncOp *iface )
{
    struct wpnapps_async_op *impl = async_from_main( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) impl->handler->lpVtbl->Release( impl->handler );
        if (impl->iface_val) IUnknown_Release( impl->iface_val );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wpnapps_async_GetIids( IGenericAsyncOp *iface, ULONG *count, IID **iids )
{
    struct wpnapps_async_op *impl = async_from_main( iface );
    IID list[2];
    list[0] = impl->op_iid;
    list[1] = IID_IAsyncInfo;
    return wpnapps_alloc_iids( list, 2, count, iids );
}

static HRESULT WINAPI wpnapps_async_GetRuntimeClassName( IGenericAsyncOp *iface, HSTRING *name )
{
    struct wpnapps_async_op *impl = async_from_main( iface );
    if (!name) return E_POINTER;
    return WindowsCreateString( impl->class_name, (UINT32)wcslen( impl->class_name ), name );
}

static HRESULT WINAPI wpnapps_async_GetTrustLevel( IGenericAsyncOp *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_put_Completed( IGenericAsyncOp *iface, IGenericCompletedHandler *handler )
{
    struct wpnapps_async_op *impl = async_from_main( iface );
    AsyncStatus status;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) handler->lpVtbl->AddRef( handler );
    status = impl->status;
    LeaveCriticalSection( &impl->cs );

    if (handler)
        handler->lpVtbl->Invoke( handler, (IInspectable *)&impl->main_iface, status );
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_get_Completed( IGenericAsyncOp *iface, IGenericCompletedHandler **handler )
{
    struct wpnapps_async_op *impl = async_from_main( iface );

    if (!handler) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_GetResults( IGenericAsyncOp *iface, void *results )
{
    struct wpnapps_async_op *impl = async_from_main( iface );

    if (!results) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (FAILED(impl->hr))
    {
        HRESULT hr = impl->hr;
        LeaveCriticalSection( &impl->cs );
        return hr;
    }
    if (impl->is_bool)
    {
        *(boolean *)results = impl->bool_val;
    }
    else
    {
        *(IUnknown **)results = impl->iface_val;
        if (impl->iface_val) IUnknown_AddRef( impl->iface_val );
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IGenericAsyncOpVtbl wpnapps_async_op_vtbl =
{
    wpnapps_async_QueryInterface,
    wpnapps_async_AddRef,
    wpnapps_async_Release,
    wpnapps_async_GetIids,
    wpnapps_async_GetRuntimeClassName,
    wpnapps_async_GetTrustLevel,
    wpnapps_async_put_Completed,
    wpnapps_async_get_Completed,
    wpnapps_async_GetResults,
};

static HRESULT WINAPI wpnapps_async_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return wpnapps_async_QueryInterface( &async_from_info( iface )->main_iface, iid, out );
}

static ULONG WINAPI wpnapps_async_info_AddRef( IAsyncInfo *iface )
{
    return wpnapps_async_AddRef( &async_from_info( iface )->main_iface );
}

static ULONG WINAPI wpnapps_async_info_Release( IAsyncInfo *iface )
{
    return wpnapps_async_Release( &async_from_info( iface )->main_iface );
}

static HRESULT WINAPI wpnapps_async_info_GetIids( IAsyncInfo *iface, ULONG *count, IID **iids )
{
    return wpnapps_async_GetIids( &async_from_info( iface )->main_iface, count, iids );
}

static HRESULT WINAPI wpnapps_async_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return wpnapps_async_GetRuntimeClassName( &async_from_info( iface )->main_iface, name );
}

static HRESULT WINAPI wpnapps_async_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *level )
{
    return wpnapps_async_GetTrustLevel( &async_from_info( iface )->main_iface, level );
}

static HRESULT WINAPI wpnapps_async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct wpnapps_async_op *impl = async_from_info( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct wpnapps_async_op *impl = async_from_info( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *code )
{
    struct wpnapps_async_op *impl = async_from_info( iface );
    if (!code) return E_POINTER;
    *code = impl->hr;
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI wpnapps_async_info_Close( IAsyncInfo *iface )
{
    struct wpnapps_async_op *impl = async_from_info( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IAsyncInfoVtbl wpnapps_async_info_vtbl =
{
    wpnapps_async_info_QueryInterface,
    wpnapps_async_info_AddRef,
    wpnapps_async_info_Release,
    wpnapps_async_info_GetIids,
    wpnapps_async_info_GetRuntimeClassName,
    wpnapps_async_info_GetTrustLevel,
    wpnapps_async_info_get_Id,
    wpnapps_async_info_get_Status,
    wpnapps_async_info_get_ErrorCode,
    wpnapps_async_info_Cancel,
    wpnapps_async_info_Close,
};

HRESULT wpnapps_create_async_op_bool( boolean value, HRESULT status_hr, __FIAsyncOperation_1_boolean **out )
{
    struct wpnapps_async_op *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->main_iface.lpVtbl = &wpnapps_async_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &wpnapps_async_info_vtbl;
    impl->ref = 1;
    impl->op_iid = IID___FIAsyncOperation_1_boolean;
    impl->class_name = L"Windows.Foundation.IAsyncOperation`1<Boolean>";
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->is_bool = TRUE;
    impl->hr = status_hr;
    impl->status = SUCCEEDED(status_hr) ? Completed : Error;
    impl->bool_val = value;
    InitializeCriticalSection( &impl->cs );

    *out = (__FIAsyncOperation_1_boolean *)&impl->main_iface;
    return S_OK;
}

HRESULT wpnapps_create_async_op_iface( REFIID op_iid, const WCHAR *class_name, IUnknown *value,
                                       HRESULT status_hr, void **out )
{
    struct wpnapps_async_op *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->main_iface.lpVtbl = &wpnapps_async_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &wpnapps_async_info_vtbl;
    impl->ref = 1;
    impl->op_iid = *op_iid;
    impl->class_name = class_name;
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->is_bool = FALSE;
    impl->hr = status_hr;
    impl->status = SUCCEEDED(status_hr) ? Completed : Error;
    impl->iface_val = value;
    if (value) IUnknown_AddRef( value );
    InitializeCriticalSection( &impl->cs );

    *out = &impl->main_iface;
    return S_OK;
}

/*
 * Generic IVectorView<Iface*> + IIterable<Iface*> + IIterator<Iface*>
 */
typedef struct IGenericIterator IGenericIterator;
typedef struct IGenericIteratorVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericIterator *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericIterator *iface );
    ULONG (WINAPI *Release)( IGenericIterator *iface );
    HRESULT (WINAPI *GetIids)( IGenericIterator *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericIterator *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericIterator *iface, TrustLevel *level );
    HRESULT (WINAPI *get_Current)( IGenericIterator *iface, IUnknown **current );
    HRESULT (WINAPI *get_HasCurrent)( IGenericIterator *iface, boolean *has_current );
    HRESULT (WINAPI *MoveNext)( IGenericIterator *iface, boolean *has_current );
    HRESULT (WINAPI *GetMany)( IGenericIterator *iface, UINT32 cap, IUnknown **items, UINT32 *actual );
} IGenericIteratorVtbl;
struct IGenericIterator { const IGenericIteratorVtbl *lpVtbl; };

typedef struct IGenericIterable IGenericIterable;
typedef struct IGenericIterableVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericIterable *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericIterable *iface );
    ULONG (WINAPI *Release)( IGenericIterable *iface );
    HRESULT (WINAPI *GetIids)( IGenericIterable *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericIterable *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericIterable *iface, TrustLevel *level );
    HRESULT (WINAPI *First)( IGenericIterable *iface, IGenericIterator **first );
} IGenericIterableVtbl;
struct IGenericIterable { const IGenericIterableVtbl *lpVtbl; };

typedef struct IGenericVectorView IGenericVectorView;
typedef struct IGenericVectorViewVtbl
{
    HRESULT (WINAPI *QueryInterface)( IGenericVectorView *iface, REFIID riid, void **out );
    ULONG (WINAPI *AddRef)( IGenericVectorView *iface );
    ULONG (WINAPI *Release)( IGenericVectorView *iface );
    HRESULT (WINAPI *GetIids)( IGenericVectorView *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( IGenericVectorView *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( IGenericVectorView *iface, TrustLevel *level );
    HRESULT (WINAPI *GetAt)( IGenericVectorView *iface, UINT32 index, IUnknown **item );
    HRESULT (WINAPI *get_Size)( IGenericVectorView *iface, UINT32 *size );
    HRESULT (WINAPI *IndexOf)( IGenericVectorView *iface, IUnknown *value, UINT32 *index, boolean *found );
    HRESULT (WINAPI *GetMany)( IGenericVectorView *iface, UINT32 start, UINT32 cap, IUnknown **items, UINT32 *actual );
} IGenericVectorViewVtbl;
struct IGenericVectorView { const IGenericVectorViewVtbl *lpVtbl; };

struct wpnapps_vector_view
{
    IGenericVectorView view_iface;
    IGenericIterable iterable_iface;
    LONG ref;

    IID view_iid;
    IID iterable_iid;
    IID iter_iid;
    const WCHAR *class_name;
    IUnknown **items;
    UINT32 count;
};

struct wpnapps_vector_iter
{
    IGenericIterator iter_iface;
    LONG ref;
    struct wpnapps_vector_view *view;
    UINT32 index;
};

static inline struct wpnapps_vector_iter *iter_from_iface( IGenericIterator *iface )
{
    return CONTAINING_RECORD( iface, struct wpnapps_vector_iter, iter_iface );
}

static HRESULT WINAPI wpnapps_iter_QueryInterface( IGenericIterator *iface, REFIID iid, void **out )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->view->iter_iid ))
    {
        *out = &impl->iter_iface;
        impl->iter_iface.lpVtbl->AddRef( &impl->iter_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wpnapps_iter_AddRef( IGenericIterator *iface )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI wpnapps_iter_Release( IGenericIterator *iface )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        impl->view->view_iface.lpVtbl->Release( &impl->view->view_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wpnapps_iter_GetIids( IGenericIterator *iface, ULONG *count, IID **iids )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    return wpnapps_alloc_iids( &impl->view->iter_iid, 1, count, iids );
}

static HRESULT WINAPI wpnapps_iter_GetRuntimeClassName( IGenericIterator *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI wpnapps_iter_GetTrustLevel( IGenericIterator *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wpnapps_iter_get_Current( IGenericIterator *iface, IUnknown **current )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    if (!current) return E_POINTER;
    if (impl->index >= impl->view->count)
    {
        *current = NULL;
        return E_BOUNDS;
    }
    *current = impl->view->items[impl->index];
    if (*current) IUnknown_AddRef( *current );
    return S_OK;
}

static HRESULT WINAPI wpnapps_iter_get_HasCurrent( IGenericIterator *iface, boolean *has_current )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    if (!has_current) return E_POINTER;
    *has_current = impl->index < impl->view->count;
    return S_OK;
}

static HRESULT WINAPI wpnapps_iter_MoveNext( IGenericIterator *iface, boolean *has_current )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    if (!has_current) return E_POINTER;
    if (impl->index < impl->view->count) impl->index++;
    *has_current = impl->index < impl->view->count;
    return S_OK;
}

static HRESULT WINAPI wpnapps_iter_GetMany( IGenericIterator *iface, UINT32 cap, IUnknown **items, UINT32 *actual )
{
    struct wpnapps_vector_iter *impl = iter_from_iface( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->view->count)
    {
        items[n] = impl->view->items[impl->index];
        if (items[n]) IUnknown_AddRef( items[n] );
        impl->index++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IGenericIteratorVtbl wpnapps_iter_vtbl =
{
    wpnapps_iter_QueryInterface,
    wpnapps_iter_AddRef,
    wpnapps_iter_Release,
    wpnapps_iter_GetIids,
    wpnapps_iter_GetRuntimeClassName,
    wpnapps_iter_GetTrustLevel,
    wpnapps_iter_get_Current,
    wpnapps_iter_get_HasCurrent,
    wpnapps_iter_MoveNext,
    wpnapps_iter_GetMany,
};

static inline struct wpnapps_vector_view *view_from_iface( IGenericVectorView *iface )
{
    return CONTAINING_RECORD( iface, struct wpnapps_vector_view, view_iface );
}

static inline struct wpnapps_vector_view *view_from_iterable( IGenericIterable *iface )
{
    return CONTAINING_RECORD( iface, struct wpnapps_vector_view, iterable_iface );
}

static HRESULT WINAPI wpnapps_view_QueryInterface( IGenericVectorView *iface, REFIID iid, void **out )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->view_iid ))
    {
        *out = &impl->view_iface;
        impl->view_iface.lpVtbl->AddRef( &impl->view_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &impl->iterable_iid ))
    {
        *out = &impl->iterable_iface;
        impl->view_iface.lpVtbl->AddRef( &impl->view_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI wpnapps_view_AddRef( IGenericVectorView *iface )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI wpnapps_view_Release( IGenericVectorView *iface )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUnknown_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wpnapps_view_GetIids( IGenericVectorView *iface, ULONG *count, IID **iids )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    IID list[2];
    list[0] = impl->view_iid;
    list[1] = impl->iterable_iid;
    return wpnapps_alloc_iids( list, 2, count, iids );
}

static HRESULT WINAPI wpnapps_view_GetRuntimeClassName( IGenericVectorView *iface, HSTRING *name )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    if (!name) return E_POINTER;
    return WindowsCreateString( impl->class_name, (UINT32)wcslen( impl->class_name ), name );
}

static HRESULT WINAPI wpnapps_view_GetTrustLevel( IGenericVectorView *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI wpnapps_view_GetAt( IGenericVectorView *iface, UINT32 index, IUnknown **item )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    if (!item) return E_POINTER;
    if (index >= impl->count)
    {
        *item = NULL;
        return E_BOUNDS;
    }
    *item = impl->items[index];
    if (*item) IUnknown_AddRef( *item );
    return S_OK;
}

static HRESULT WINAPI wpnapps_view_get_Size( IGenericVectorView *iface, UINT32 *size )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    if (!size) return E_POINTER;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI wpnapps_view_IndexOf( IGenericVectorView *iface, IUnknown *value, UINT32 *index, boolean *found )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == value)
        {
            *index = i;
            *found = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI wpnapps_view_GetMany( IGenericVectorView *iface, UINT32 start, UINT32 cap, IUnknown **items, UINT32 *actual )
{
    struct wpnapps_vector_view *impl = view_from_iface( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        if (items[n]) IUnknown_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IGenericVectorViewVtbl wpnapps_view_vtbl =
{
    wpnapps_view_QueryInterface,
    wpnapps_view_AddRef,
    wpnapps_view_Release,
    wpnapps_view_GetIids,
    wpnapps_view_GetRuntimeClassName,
    wpnapps_view_GetTrustLevel,
    wpnapps_view_GetAt,
    wpnapps_view_get_Size,
    wpnapps_view_IndexOf,
    wpnapps_view_GetMany,
};

static HRESULT WINAPI wpnapps_iterable_QueryInterface( IGenericIterable *iface, REFIID iid, void **out )
{
    return wpnapps_view_QueryInterface( &view_from_iterable( iface )->view_iface, iid, out );
}

static ULONG WINAPI wpnapps_iterable_AddRef( IGenericIterable *iface )
{
    return wpnapps_view_AddRef( &view_from_iterable( iface )->view_iface );
}

static ULONG WINAPI wpnapps_iterable_Release( IGenericIterable *iface )
{
    return wpnapps_view_Release( &view_from_iterable( iface )->view_iface );
}

static HRESULT WINAPI wpnapps_iterable_GetIids( IGenericIterable *iface, ULONG *count, IID **iids )
{
    return wpnapps_view_GetIids( &view_from_iterable( iface )->view_iface, count, iids );
}

static HRESULT WINAPI wpnapps_iterable_GetRuntimeClassName( IGenericIterable *iface, HSTRING *name )
{
    return wpnapps_view_GetRuntimeClassName( &view_from_iterable( iface )->view_iface, name );
}

static HRESULT WINAPI wpnapps_iterable_GetTrustLevel( IGenericIterable *iface, TrustLevel *level )
{
    return wpnapps_view_GetTrustLevel( &view_from_iterable( iface )->view_iface, level );
}

static HRESULT WINAPI wpnapps_iterable_First( IGenericIterable *iface, IGenericIterator **first )
{
    struct wpnapps_vector_view *view = view_from_iterable( iface );
    struct wpnapps_vector_iter *iter;

    if (!first) return E_POINTER;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;

    iter->iter_iface.lpVtbl = &wpnapps_iter_vtbl;
    iter->ref = 1;
    iter->view = view;
    iter->index = 0;
    view->view_iface.lpVtbl->AddRef( &view->view_iface );

    *first = &iter->iter_iface;
    return S_OK;
}

static const IGenericIterableVtbl wpnapps_iterable_vtbl =
{
    wpnapps_iterable_QueryInterface,
    wpnapps_iterable_AddRef,
    wpnapps_iterable_Release,
    wpnapps_iterable_GetIids,
    wpnapps_iterable_GetRuntimeClassName,
    wpnapps_iterable_GetTrustLevel,
    wpnapps_iterable_First,
};

HRESULT wpnapps_create_vector_view_iface( REFIID view_iid, REFIID iterable_iid, REFIID iter_iid,
                                          const WCHAR *class_name, IUnknown *const *items, UINT32 count,
                                          void **out )
{
    struct wpnapps_vector_view *impl;
    UINT32 i;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->view_iface.lpVtbl = &wpnapps_view_vtbl;
    impl->iterable_iface.lpVtbl = &wpnapps_iterable_vtbl;
    impl->ref = 1;
    impl->view_iid = *view_iid;
    impl->iterable_iid = *iterable_iid;
    impl->iter_iid = *iter_iid;
    impl->class_name = class_name;
    impl->count = count;
    if (count > 0)
    {
        if (!(impl->items = calloc( count, sizeof(IUnknown *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (items[i]) IUnknown_AddRef( items[i] );
        }
    }

    *out = &impl->view_iface;
    return S_OK;
}

/*
 * Mutable IMap<HSTRING, HSTRING> + IMapView<HSTRING, HSTRING> + IIterable/IIterator/IKeyValuePair
 */
struct string_map_entry
{
    HSTRING key;
    HSTRING val;
};

struct string_kvp
{
    __FIKeyValuePair_2_HSTRING_HSTRING kvp_iface;
    LONG ref;
    HSTRING key;
    HSTRING val;
};

static inline struct string_kvp *kvp_from_iface( __FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_kvp, kvp_iface );
}

static HRESULT WINAPI string_kvp_QueryInterface( __FIKeyValuePair_2_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID___FIKeyValuePair_2_HSTRING_HSTRING ))
    {
        *out = &impl->kvp_iface;
        __FIKeyValuePair_2_HSTRING_HSTRING_AddRef( &impl->kvp_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI string_kvp_AddRef( __FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &kvp_from_iface( iface )->ref );
}

static ULONG WINAPI string_kvp_Release( __FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->key) WindowsDeleteString( impl->key );
        if (impl->val) WindowsDeleteString( impl->val );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI string_kvp_GetIids( __FIKeyValuePair_2_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID___FIKeyValuePair_2_HSTRING_HSTRING, 1, count, iids );
}

static HRESULT WINAPI string_kvp_GetRuntimeClassName( __FIKeyValuePair_2_HSTRING_HSTRING *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IKeyValuePair`2<String,String>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI string_kvp_GetTrustLevel( __FIKeyValuePair_2_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI string_kvp_get_Key( __FIKeyValuePair_2_HSTRING_HSTRING *iface, HSTRING *key )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    if (!key) return E_POINTER;
    return WindowsDuplicateString( impl->key, key );
}

static HRESULT WINAPI string_kvp_get_Value( __FIKeyValuePair_2_HSTRING_HSTRING *iface, HSTRING *val )
{
    struct string_kvp *impl = kvp_from_iface( iface );
    if (!val) return E_POINTER;
    return WindowsDuplicateString( impl->val, val );
}

static const __FIKeyValuePair_2_HSTRING_HSTRINGVtbl string_kvp_vtbl =
{
    string_kvp_QueryInterface,
    string_kvp_AddRef,
    string_kvp_Release,
    string_kvp_GetIids,
    string_kvp_GetRuntimeClassName,
    string_kvp_GetTrustLevel,
    string_kvp_get_Key,
    string_kvp_get_Value,
};

static HRESULT create_string_kvp( HSTRING key, HSTRING val, __FIKeyValuePair_2_HSTRING_HSTRING **out )
{
    struct string_kvp *impl;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->kvp_iface.lpVtbl = &string_kvp_vtbl;
    impl->ref = 1;
    if (key && FAILED(hr = WindowsDuplicateString( key, &impl->key )))
    {
        free( impl );
        return hr;
    }
    if (val && FAILED(hr = WindowsDuplicateString( val, &impl->val )))
    {
        if (impl->key) WindowsDeleteString( impl->key );
        free( impl );
        return hr;
    }
    *out = &impl->kvp_iface;
    return S_OK;
}

struct string_map_iter
{
    __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING iter_iface;
    LONG ref;
    __FIKeyValuePair_2_HSTRING_HSTRING **items;
    UINT32 count;
    UINT32 index;
};

static inline struct string_map_iter *smap_iter_from_iface( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map_iter, iter_iface );
}

static HRESULT WINAPI smap_iter_QueryInterface( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID___FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING ))
    {
        *out = &impl->iter_iface;
        __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_AddRef( &impl->iter_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI smap_iter_AddRef( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &smap_iter_from_iface( iface )->ref );
}

static ULONG WINAPI smap_iter_Release( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            __FIKeyValuePair_2_HSTRING_HSTRING_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI smap_iter_GetIids( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID___FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING, 1, count, iids );
}

static HRESULT WINAPI smap_iter_GetRuntimeClassName( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<IKeyValuePair`2<String,String>>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI smap_iter_GetTrustLevel( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI smap_iter_get_Current( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, __FIKeyValuePair_2_HSTRING_HSTRING **current )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    if (!current) return E_POINTER;
    if (impl->index >= impl->count) { *current = NULL; return E_BOUNDS; }
    *current = impl->items[impl->index];
    __FIKeyValuePair_2_HSTRING_HSTRING_AddRef( *current );
    return S_OK;
}

static HRESULT WINAPI smap_iter_get_HasCurrent( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, boolean *has_current )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    if (!has_current) return E_POINTER;
    *has_current = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI smap_iter_MoveNext( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, boolean *has_current )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    if (!has_current) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *has_current = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI smap_iter_GetMany( __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, UINT32 cap,
                                         __FIKeyValuePair_2_HSTRING_HSTRING **items, UINT32 *actual )
{
    struct string_map_iter *impl = smap_iter_from_iface( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        __FIKeyValuePair_2_HSTRING_HSTRING_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRINGVtbl smap_iter_vtbl =
{
    smap_iter_QueryInterface,
    smap_iter_AddRef,
    smap_iter_Release,
    smap_iter_GetIids,
    smap_iter_GetRuntimeClassName,
    smap_iter_GetTrustLevel,
    smap_iter_get_Current,
    smap_iter_get_HasCurrent,
    smap_iter_MoveNext,
    smap_iter_GetMany,
};

struct string_map
{
    __FIMap_2_HSTRING_HSTRING map_iface;
    __FIMapView_2_HSTRING_HSTRING view_iface;
    __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING iterable_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    struct string_map_entry *entries;
    UINT32 count;
    UINT32 cap;
};

static inline struct string_map *smap_from_map( __FIMap_2_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, map_iface );
}

static inline struct string_map *smap_from_view( __FIMapView_2_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, view_iface );
}

static inline struct string_map *smap_from_iterable( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct string_map, iterable_iface );
}

static int smap_find_index( struct string_map *impl, HSTRING key )
{
    UINT32 i;
    INT32 cmp = 0;
    for (i = 0; i < impl->count; i++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal( impl->entries[i].key, key, &cmp )) && cmp == 0)
            return (int)i;
    }
    return -1;
}

static HRESULT WINAPI smap_QueryInterface( __FIMap_2_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    struct string_map *impl = smap_from_map( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID___FIMap_2_HSTRING_HSTRING ))
    {
        *out = &impl->map_iface;
        __FIMap_2_HSTRING_HSTRING_AddRef( &impl->map_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIMapView_2_HSTRING_HSTRING ))
    {
        *out = &impl->view_iface;
        __FIMap_2_HSTRING_HSTRING_AddRef( &impl->map_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING ))
    {
        *out = &impl->iterable_iface;
        __FIMap_2_HSTRING_HSTRING_AddRef( &impl->map_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI smap_AddRef( __FIMap_2_HSTRING_HSTRING *iface )
{
    return InterlockedIncrement( &smap_from_map( iface )->ref );
}

static ULONG WINAPI smap_Release( __FIMap_2_HSTRING_HSTRING *iface )
{
    struct string_map *impl = smap_from_map( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
        {
            if (impl->entries[i].key) WindowsDeleteString( impl->entries[i].key );
            if (impl->entries[i].val) WindowsDeleteString( impl->entries[i].val );
        }
        free( impl->entries );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI smap_GetIids( __FIMap_2_HSTRING_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIMap_2_HSTRING_HSTRING,
        IID___FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI smap_GetRuntimeClassName( __FIMap_2_HSTRING_HSTRING *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IMap`2<String,String>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI smap_GetTrustLevel( __FIMap_2_HSTRING_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI smap_Lookup( __FIMap_2_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value )
{
    struct string_map *impl = smap_from_map( iface );
    int idx;
    HRESULT hr = E_BOUNDS;

    if (!value) return E_POINTER;
    *value = NULL;
    EnterCriticalSection( &impl->cs );
    idx = smap_find_index( impl, key );
    if (idx >= 0) hr = WindowsDuplicateString( impl->entries[idx].val, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI smap_get_Size( __FIMap_2_HSTRING_HSTRING *iface, UINT32 *size )
{
    struct string_map *impl = smap_from_map( iface );
    if (!size) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *size = impl->count;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI smap_HasKey( __FIMap_2_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    struct string_map *impl = smap_from_map( iface );
    if (!found) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *found = smap_find_index( impl, key ) >= 0;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI smap_GetView( __FIMap_2_HSTRING_HSTRING *iface, __FIMapView_2_HSTRING_HSTRING **view )
{
    struct string_map *impl = smap_from_map( iface );
    if (!view) return E_POINTER;
    *view = &impl->view_iface;
    __FIMap_2_HSTRING_HSTRING_AddRef( &impl->map_iface );
    return S_OK;
}

static HRESULT WINAPI smap_Insert( __FIMap_2_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced )
{
    struct string_map *impl = smap_from_map( iface );
    int idx;
    HRESULT hr = S_OK;

    if (!replaced) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    idx = smap_find_index( impl, key );
    if (idx >= 0)
    {
        hr = wpnapps_hstring_replace( &impl->entries[idx].val, value );
        *replaced = TRUE;
    }
    else
    {
        HSTRING kcopy = NULL, vcopy = NULL;
        if (impl->count == impl->cap)
        {
            UINT32 new_cap = impl->cap ? impl->cap * 2 : 8;
            struct string_map_entry *ne = realloc( impl->entries, new_cap * sizeof(*ne) );
            if (!ne)
            {
                LeaveCriticalSection( &impl->cs );
                return E_OUTOFMEMORY;
            }
            impl->entries = ne;
            impl->cap = new_cap;
        }
        if (key) hr = WindowsDuplicateString( key, &kcopy );
        if (SUCCEEDED(hr) && value) hr = WindowsDuplicateString( value, &vcopy );
        if (SUCCEEDED(hr))
        {
            impl->entries[impl->count].key = kcopy;
            impl->entries[impl->count].val = vcopy;
            impl->count++;
            *replaced = FALSE;
        }
        else
        {
            if (kcopy) WindowsDeleteString( kcopy );
            if (vcopy) WindowsDeleteString( vcopy );
        }
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI smap_Remove( __FIMap_2_HSTRING_HSTRING *iface, HSTRING key )
{
    struct string_map *impl = smap_from_map( iface );
    int idx;

    EnterCriticalSection( &impl->cs );
    idx = smap_find_index( impl, key );
    if (idx < 0)
    {
        LeaveCriticalSection( &impl->cs );
        return E_BOUNDS;
    }
    if (impl->entries[idx].key) WindowsDeleteString( impl->entries[idx].key );
    if (impl->entries[idx].val) WindowsDeleteString( impl->entries[idx].val );
    if ((UINT32)idx + 1 < impl->count)
        memmove( &impl->entries[idx], &impl->entries[idx + 1],
                 (impl->count - (UINT32)idx - 1) * sizeof(*impl->entries) );
    impl->count--;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI smap_Clear( __FIMap_2_HSTRING_HSTRING *iface )
{
    struct string_map *impl = smap_from_map( iface );
    UINT32 i;
    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (impl->entries[i].key) WindowsDeleteString( impl->entries[i].key );
        if (impl->entries[i].val) WindowsDeleteString( impl->entries[i].val );
    }
    impl->count = 0;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const __FIMap_2_HSTRING_HSTRINGVtbl smap_vtbl =
{
    smap_QueryInterface,
    smap_AddRef,
    smap_Release,
    smap_GetIids,
    smap_GetRuntimeClassName,
    smap_GetTrustLevel,
    smap_Lookup,
    smap_get_Size,
    smap_HasKey,
    smap_GetView,
    smap_Insert,
    smap_Remove,
    smap_Clear,
};

static HRESULT WINAPI smap_view_QueryInterface( __FIMapView_2_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    return smap_QueryInterface( &smap_from_view( iface )->map_iface, iid, out );
}
static ULONG WINAPI smap_view_AddRef( __FIMapView_2_HSTRING_HSTRING *iface )
{
    return smap_AddRef( &smap_from_view( iface )->map_iface );
}
static ULONG WINAPI smap_view_Release( __FIMapView_2_HSTRING_HSTRING *iface )
{
    return smap_Release( &smap_from_view( iface )->map_iface );
}
static HRESULT WINAPI smap_view_GetIids( __FIMapView_2_HSTRING_HSTRING *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID___FIMapView_2_HSTRING_HSTRING, 1, c, iids );
}
static HRESULT WINAPI smap_view_GetRuntimeClassName( __FIMapView_2_HSTRING_HSTRING *iface, HSTRING *n )
{
    return smap_GetRuntimeClassName( &smap_from_view( iface )->map_iface, n );
}
static HRESULT WINAPI smap_view_GetTrustLevel( __FIMapView_2_HSTRING_HSTRING *iface, TrustLevel *l )
{
    return smap_GetTrustLevel( &smap_from_view( iface )->map_iface, l );
}
static HRESULT WINAPI smap_view_Lookup( __FIMapView_2_HSTRING_HSTRING *iface, HSTRING key, HSTRING *val )
{
    return smap_Lookup( &smap_from_view( iface )->map_iface, key, val );
}
static HRESULT WINAPI smap_view_get_Size( __FIMapView_2_HSTRING_HSTRING *iface, UINT32 *size )
{
    return smap_get_Size( &smap_from_view( iface )->map_iface, size );
}
static HRESULT WINAPI smap_view_HasKey( __FIMapView_2_HSTRING_HSTRING *iface, HSTRING key, boolean *found )
{
    return smap_HasKey( &smap_from_view( iface )->map_iface, key, found );
}
static HRESULT WINAPI smap_view_Split( __FIMapView_2_HSTRING_HSTRING *iface,
                                       __FIMapView_2_HSTRING_HSTRING **first,
                                       __FIMapView_2_HSTRING_HSTRING **second )
{
    if (first) *first = NULL;
    if (second) *second = NULL;
    return S_OK;
}

static const __FIMapView_2_HSTRING_HSTRINGVtbl smap_view_vtbl =
{
    smap_view_QueryInterface,
    smap_view_AddRef,
    smap_view_Release,
    smap_view_GetIids,
    smap_view_GetRuntimeClassName,
    smap_view_GetTrustLevel,
    smap_view_Lookup,
    smap_view_get_Size,
    smap_view_HasKey,
    smap_view_Split,
};

static HRESULT WINAPI smap_iterable_QueryInterface( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, REFIID iid, void **out )
{
    return smap_QueryInterface( &smap_from_iterable( iface )->map_iface, iid, out );
}
static ULONG WINAPI smap_iterable_AddRef( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return smap_AddRef( &smap_from_iterable( iface )->map_iface );
}
static ULONG WINAPI smap_iterable_Release( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface )
{
    return smap_Release( &smap_from_iterable( iface )->map_iface );
}
static HRESULT WINAPI smap_iterable_GetIids( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, ULONG *c, IID **iids )
{
    return smap_GetIids( &smap_from_iterable( iface )->map_iface, c, iids );
}
static HRESULT WINAPI smap_iterable_GetRuntimeClassName( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, HSTRING *n )
{
    return smap_GetRuntimeClassName( &smap_from_iterable( iface )->map_iface, n );
}
static HRESULT WINAPI smap_iterable_GetTrustLevel( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface, TrustLevel *l )
{
    return smap_GetTrustLevel( &smap_from_iterable( iface )->map_iface, l );
}
static HRESULT WINAPI smap_iterable_First( __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRING *iface,
                                           __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING **first )
{
    struct string_map *impl = smap_from_iterable( iface );
    struct string_map_iter *iter;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!first) return E_POINTER;
    *first = NULL;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;

    iter->iter_iface.lpVtbl = &smap_iter_vtbl;
    iter->ref = 1;

    EnterCriticalSection( &impl->cs );
    if (impl->count > 0)
    {
        iter->items = calloc( impl->count, sizeof(*iter->items) );
        if (!iter->items)
        {
            LeaveCriticalSection( &impl->cs );
            free( iter );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < impl->count; i++)
        {
            hr = create_string_kvp( impl->entries[i].key, impl->entries[i].val, &iter->items[i] );
            if (FAILED(hr)) break;
            iter->count++;
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (FAILED(hr))
    {
        __FIIterator_1___FIKeyValuePair_2_HSTRING_HSTRING_Release( &iter->iter_iface );
        return hr;
    }

    *first = &iter->iter_iface;
    return S_OK;
}

static const __FIIterable_1___FIKeyValuePair_2_HSTRING_HSTRINGVtbl smap_iterable_vtbl =
{
    smap_iterable_QueryInterface,
    smap_iterable_AddRef,
    smap_iterable_Release,
    smap_iterable_GetIids,
    smap_iterable_GetRuntimeClassName,
    smap_iterable_GetTrustLevel,
    smap_iterable_First,
};

HRESULT wpnapps_create_string_map( __FIMap_2_HSTRING_HSTRING **out )
{
    struct string_map *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->map_iface.lpVtbl = &smap_vtbl;
    impl->view_iface.lpVtbl = &smap_view_vtbl;
    impl->iterable_iface.lpVtbl = &smap_iterable_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    *out = &impl->map_iface;
    return S_OK;
}

/*
 * IReference<TimeSpan>
 */
struct timespan_ref
{
    __FIReference_1_TimeSpan ref_iface;
    LONG ref;
    TimeSpan value;
};

static inline struct timespan_ref *tsref_from_iface( __FIReference_1_TimeSpan *iface )
{
    return CONTAINING_RECORD( iface, struct timespan_ref, ref_iface );
}

static HRESULT WINAPI tsref_QueryInterface( __FIReference_1_TimeSpan *iface, REFIID iid, void **out )
{
    struct timespan_ref *impl = tsref_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID___FIReference_1_TimeSpan ))
    {
        *out = &impl->ref_iface;
        __FIReference_1_TimeSpan_AddRef( &impl->ref_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tsref_AddRef( __FIReference_1_TimeSpan *iface )
{
    return InterlockedIncrement( &tsref_from_iface( iface )->ref );
}

static ULONG WINAPI tsref_Release( __FIReference_1_TimeSpan *iface )
{
    struct timespan_ref *impl = tsref_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI tsref_GetIids( __FIReference_1_TimeSpan *iface, ULONG *count, IID **iids )
{
    return wpnapps_alloc_iids( &IID___FIReference_1_TimeSpan, 1, count, iids );
}

static HRESULT WINAPI tsref_GetRuntimeClassName( __FIReference_1_TimeSpan *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.Foundation.IReference`1<Windows.Foundation.TimeSpan>";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI tsref_GetTrustLevel( __FIReference_1_TimeSpan *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI tsref_get_Value( __FIReference_1_TimeSpan *iface, TimeSpan *value )
{
    if (!value) return E_POINTER;
    *value = tsref_from_iface( iface )->value;
    return S_OK;
}

static const __FIReference_1_TimeSpanVtbl tsref_vtbl =
{
    tsref_QueryInterface,
    tsref_AddRef,
    tsref_Release,
    tsref_GetIids,
    tsref_GetRuntimeClassName,
    tsref_GetTrustLevel,
    tsref_get_Value,
};

HRESULT wpnapps_create_timespan_ref( TimeSpan value, __FIReference_1_TimeSpan **out )
{
    struct timespan_ref *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ref_iface.lpVtbl = &tsref_vtbl;
    impl->ref = 1;
    impl->value = value;
    *out = &impl->ref_iface;
    return S_OK;
}

/*
 * DLL Exports
 */
HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( const CLSID *clsid, const IID *riid, void **out )
{
    FIXME( "(%s, %s, %p): stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *nameW;

    TRACE( "(%s, %p)\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    nameW = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_ToastNotificationManager ))
        return IActivationFactory_QueryInterface( toast_manager_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_ToastNotificationManagerForUser ))
        return IActivationFactory_QueryInterface( toast_manager_for_user_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_ToastNotification ))
        return IActivationFactory_QueryInterface( toast_notification_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_ScheduledToastNotification ))
        return IActivationFactory_QueryInterface( scheduled_toast_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_NotificationData ))
        return IActivationFactory_QueryInterface( notification_data_factory, &IID_IActivationFactory, (void **)factory );

    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_BadgeUpdateManager ))
        return IActivationFactory_QueryInterface( badge_manager_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_BadgeUpdateManagerForUser ))
        return IActivationFactory_QueryInterface( badge_manager_for_user_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_BadgeNotification ))
        return IActivationFactory_QueryInterface( badge_notification_factory, &IID_IActivationFactory, (void **)factory );

    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_TileUpdateManager ))
        return IActivationFactory_QueryInterface( tile_manager_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_TileUpdateManagerForUser ))
        return IActivationFactory_QueryInterface( tile_manager_for_user_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_TileNotification ))
        return IActivationFactory_QueryInterface( tile_notification_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_Notifications_ScheduledTileNotification ))
        return IActivationFactory_QueryInterface( scheduled_tile_factory, &IID_IActivationFactory, (void **)factory );

    if (!wcscmp( nameW, RuntimeClass_Windows_UI_StartScreen_StartScreenManager ))
        return IActivationFactory_QueryInterface( start_screen_manager_factory, &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( nameW, RuntimeClass_Windows_UI_StartScreen_SecondaryTile ))
        return IActivationFactory_QueryInterface( secondary_tile_factory, &IID_IActivationFactory, (void **)factory );

    FIXME( "unsupported class %s\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}
